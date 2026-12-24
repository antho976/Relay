//! A tree over triangles that go about while they are looked at: where each is at several moments,
//! evenly apart, and on a straight way from each to the next. For a picture taken with the lens open for
//! a while, whose every ray has a moment of its own (`relay-art`'s shutter).
//!
//! The branches are those of a tree at the middle moment. Every box is held at every moment, and
//! between two of them it is as far between the two: what goes straight never leaves a box that does the
//! same, so a ray tests boxes as tight as if nothing moved.

use super::{walk, Bvh, Met, Node4, Tri4, EMPTY, FAR, LEAF_BIT};
use crate::math::V3;
use rayon::prelude::*;

/// The boxes of a node's four children at one moment.
#[derive(Debug, Clone, Copy)]
#[repr(C, align(16))]
struct Boxes {
    lo: [[f32; 4]; 3],
    hi: [[f32; 4]; 3],
}

/// The corners of a leaf's triangles at one moment: corner, axis, lane.
#[derive(Debug, Clone, Copy)]
#[repr(C, align(16))]
struct Corners([[[f32; 4]; 3]; 3]);

#[derive(Debug, Clone)]
pub struct Moving {
    /// How many straight pieces the way of each is made of.
    steps: usize,
    child: Vec<[u32; 4]>,
    /// Of each node, one after another, its boxes at each moment; and so the leaves.
    boxes: Vec<Boxes>,
    leaves: Vec<Corners>,
    ids: Vec<[u32; 4]>,
    /// Which leaf a triangle is in, times four, and its lane.
    place: Vec<u32>,
}

#[inline(always)]
fn between(a: f32, b: f32, t: f32) -> f32 {
    a + (b - a) * t
}

#[inline(always)]
fn four(a: &[f32; 4], b: &[f32; 4], t: f32) -> [f32; 4] {
    std::array::from_fn(|l| between(a[l], b[l], t))
}

impl Moving {
    /// `at`: the same triangles at each moment, two moments or more.
    pub fn new(at: &[Vec<[V3; 3]>]) -> Moving {
        assert!(at.len() > 1 && at.iter().all(|a| a.len() == at[0].len()), "the same triangles at two moments or more");
        let (count, many) = (at[0].len(), at.len());
        let w = Bvh::new(at[many / 2].clone()).wide();
        let mut place = vec![0u32; count];
        // How many triangles each leaf has stands with whoever leads to it.
        let mut full = vec![0u32; w.leaves.len()];
        for c in w.nodes.iter().flat_map(|n| n.child).filter(|c| *c != EMPTY && c & LEAF_BIT != 0) {
            full[(c & 0x0fff_ffff) as usize] = c >> 28 & 7;
        }
        for (i, (leaf, n)) in w.leaves.iter().zip(&full).enumerate() {
            (0..*n as usize).for_each(|l| place[leaf.ids[l] as usize] = (i * 4 + l) as u32);
        }
        let mut leaves = vec![Corners([[[0.; 4]; 3]; 3]); w.leaves.len() * many];
        leaves.par_chunks_mut(many).zip(w.leaves.par_iter().zip(&full)).for_each(|(out, (leaf, n))| {
            for (o, tris) in out.iter_mut().zip(at) {
                for l in 0..*n as usize {
                    let t = &tris[leaf.ids[l] as usize];
                    (0..9).for_each(|i| o.0[i / 3][i % 3][l] = t[i / 3][i % 3]);
                }
            }
        });
        let mut boxes = vec![Boxes { lo: [[FAR; 4]; 3], hi: [[FAR; 4]; 3] }; w.nodes.len() * many];
        // Children come after their parents.
        for i in (0..w.nodes.len()).rev() {
            for (l, c) in w.nodes[i].child.into_iter().enumerate().filter(|(_, c)| *c != EMPTY) {
                for k in 0..many {
                    let (mut lo, mut hi) = ([f32::MAX; 3], [f32::MIN; 3]);
                    if c & LEAF_BIT != 0 {
                        let leaf = &leaves[(c & 0x0fff_ffff) as usize * many + k].0;
                        for (corner, lane) in (0..3).flat_map(|a| (0..(c >> 28 & 7) as usize).map(move |l| (a, l))) {
                            (0..3).for_each(|x| (lo[x], hi[x]) = (lo[x].min(leaf[corner][x][lane]), hi[x].max(leaf[corner][x][lane])));
                        }
                    } else {
                        let b = &boxes[c as usize * many + k];
                        for lane in (0..4).filter(|l| w.nodes[c as usize].child[*l] != EMPTY) {
                            (0..3).for_each(|x| (lo[x], hi[x]) = (lo[x].min(b.lo[x][lane]), hi[x].max(b.hi[x][lane])));
                        }
                    }
                    let b = &mut boxes[i * many + k];
                    (0..3).for_each(|x| (b.lo[x][l], b.hi[x][l]) = (lo[x], hi[x]));
                }
            }
        }
        Moving { steps: many - 1, child: w.nodes.iter().map(|n| n.child).collect(), boxes, leaves, ids: w.leaves.iter().map(|l| l.ids).collect(), place }
    }

    /// The moment before `when` (0 the first, 1 the last), and how far on to the next it is.
    #[inline(always)]
    pub fn moment(&self, when: f32) -> (usize, f32) {
        let t = when.clamp(0., 1.) * self.steps as f32;
        let k = (t as usize).min(self.steps - 1);
        (k, t - k as f32)
    }

    pub fn steps(&self) -> usize {
        self.steps
    }

    /// Where a triangle is at a moment.
    #[inline]
    pub fn corners(&self, tri: u32, when: f32) -> [V3; 3] {
        let (k, t) = self.moment(when);
        let at = self.place[tri as usize] as usize;
        let i = at / 4 * (self.steps + 1) + k;
        let (a, b, l) = (&self.leaves[i].0, &self.leaves[i + 1].0, at % 4);
        std::array::from_fn(|c| std::array::from_fn(|x| between(a[c][x][l], b[c][x][l], t)))
    }

    /// [`super::Wide::first`], at a moment.
    #[inline]
    pub fn first(&self, o: V3, d: V3, tmax: f32, when: f32, mut sees: impl FnMut(&Met) -> bool) -> Option<Met> {
        let mut best = None;
        self.walk(o, d, tmax, when, |m| {
            if sees(&m) {
                best = Some(m);
                m.t
            } else {
                f32::MAX
            }
        });
        best
    }

    /// [`super::Wide::passes`], at a moment.
    #[inline]
    pub fn passes(&self, o: V3, d: V3, tmax: f32, when: f32, mut lets: impl FnMut(&Met) -> bool) -> bool {
        let mut free = true;
        self.walk(o, d, tmax, when, |m| {
            free &= lets(&m);
            if free { f32::MAX } else { -1. }
        });
        free
    }

    #[inline]
    fn walk(&self, o: V3, d: V3, tmax: f32, when: f32, met: impl FnMut(Met) -> f32) {
        if self.leaves.is_empty() {
            return;
        }
        let ((k, t), many) = (self.moment(when), self.steps + 1);
        let node = |i: u32| {
            let at = i as usize * many + k;
            let (a, b) = (&self.boxes[at], &self.boxes[at + 1]);
            Node4 { lo: std::array::from_fn(|x| four(&a.lo[x], &b.lo[x], t)), hi: std::array::from_fn(|x| four(&a.hi[x], &b.hi[x], t)), child: self.child[i as usize] }
        };
        let leaf = |i: u32| {
            let at = i as usize * many + k;
            let (a, b) = (&self.leaves[at].0, &self.leaves[at + 1].0);
            let [p, q, r]: [[[f32; 4]; 3]; 3] = std::array::from_fn(|c| std::array::from_fn(|x| four(&a[c][x], &b[c][x], t)));
            let less = |q: &[[f32; 4]; 3]| std::array::from_fn(|x| std::array::from_fn(|l| q[x][l] - p[x][l]));
            Tri4 { corner: p, edges: [less(&q), less(&r)], ids: self.ids[i as usize] }
        };
        walk(node, leaf, 0, o, d, tmax, met);
    }

    /// The triangles' box over all moments.
    pub fn bounds(&self) -> Option<(V3, V3)> {
        let kids = self.child.first()?;
        let (mut lo, mut hi) = ([f32::MAX; 3], [f32::MIN; 3]);
        for (b, l) in self.boxes[..=self.steps].iter().flat_map(|b| (0..4).map(move |l| (b, l))).filter(|(_, l)| kids[*l] != EMPTY) {
            (0..3).for_each(|x| (lo[x], hi[x]) = (lo[x].min(b.lo[x][l]), hi[x].max(b.hi[x][l])));
        }
        Some((lo, hi))
    }

    /// Bytes held.
    pub fn bytes(&self) -> usize {
        self.child.len() * 16 + self.boxes.len() * std::mem::size_of::<Boxes>() + self.leaves.len() * std::mem::size_of::<Corners>() + self.ids.len() * 16 + self.place.len() * 4
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::math::{add, mul};
    use crate::report::tests::torus;

    /// A ring that turns by a quarter and goes off to a side, at each of `n` moments.
    fn turning(n: usize) -> Vec<Vec<[V3; 3]>> {
        let m = torus(1., 0.3, 48, 20).triangulate();
        (0..n).map(|k| {
            let t = k as f32 / (n - 1) as f32;
            let (s, c) = (t * std::f32::consts::FRAC_PI_2).sin_cos();
            m.tris().map(|v| v.map(|v| { let p = m.positions[v as usize]; [p[0] * c - p[2] * s + t * 0.8, p[1], p[0] * s + p[2] * c] })).collect()
        }).collect()
    }

    /// At any moment it answers what a tree made of the triangles as they then are does.
    #[test]
    fn a_ray_meets_what_is_there_at_its_moment() {
        let at = turning(5);
        let m = Moving::new(&at);
        assert!(m.steps() == 4 && m.bytes() > 0);
        let mut met = 0;
        for when in [0., 0.1, 0.25, 0.4999, 0.73, 1.] {
            let now: Vec<[V3; 3]> = (0..at[0].len()).map(|i| m.corners(i as u32, when)).collect();
            let still = Bvh::new(now.clone()).wide();
            for i in 0..400 {
                let u = |k: f32| ((i as f32 * k + 0.31).fract() - 0.5) * 2.;
                let (o, d) = ([u(0.7548) * 2., u(0.5698) * 2., 3.], crate::math::unit([u(0.3247) * 0.3, u(0.8191) * 0.3, -1.]));
                let (a, b) = (m.first(o, d, f32::MAX, when, |_| true), still.first(o, d, f32::MAX, |_| true));
                assert_eq!(a.is_some(), b.is_some(), "ray {i} at {when}");
                assert_eq!(m.passes(o, d, f32::MAX, when, |_| false), b.is_none());
                if let (Some(a), Some(b)) = (a, b) {
                    assert!((a.t - b.t).abs() < 1e-4, "{a:?} {b:?}");
                    let [p, q, r] = now[a.tri as usize];
                    let on = add(add(mul(p, 1. - a.u - a.v), mul(q, a.u)), mul(r, a.v));
                    assert!(crate::math::len(crate::math::sub(on, add(o, mul(d, a.t)))) < 1e-4);
                    met += 1;
                }
            }
        }
        assert!(met > 300, "{met}");
        let (lo, hi) = m.bounds().unwrap();
        assert!(at.iter().flatten().flatten().all(|p| (0..3).all(|k| p[k] >= lo[k] && p[k] <= hi[k])));
        // At a moment that is held, it is where it was said to be.
        assert_eq!(m.corners(7, 0.5), at[2][7]);
    }

    #[test]
    fn few_or_none_are_no_trouble() {
        let none = Moving::new(&[Vec::new(), Vec::new()]);
        assert!(none.first([0.; 3], [0., 0., 1.], 9., 0.5, |_| true).is_none() && none.bounds().is_none());
        let t = [[-1f32, -1., 0.], [1., -1., 0.], [0., 1., 0.]];
        let one = Moving::new(&[vec![t], vec![t.map(|p| [p[0], p[1], p[2] + 2.])]]);
        for when in [0., 0.3, 1.] {
            assert!((one.first([0., 0., 5.], [0., 0., -1.], 9., when, |_| true).unwrap().t - (5. - 2. * when)).abs() < 1e-5);
        }
    }
}
