//! The same thing in many places: a wood, a meadow, a scree. Its triangles are held once, where they
//! are in the thing itself, and each place is a few numbers; a ray is taken into the thing's own
//! space and looks there. So a hundred thousand trees take little more room than one.

use super::scene::Met;
use rayon::prelude::*;
use relay_mesh::bvh::{Boxes, Bvh, Wide};
use relay_mesh::math::{unit, Xf, V3};

/// One of a crowd: where it is (its rows, a turn with its size in it, and the place) and what its colours are times.
#[derive(Debug, Clone, Copy, PartialEq)]
pub struct Twin {
    pub xf: [[f32; 4]; 3],
    pub tint: [u8; 4],
}

impl Twin {
    pub fn of(xf: &Xf) -> Twin {
        Twin { xf: std::array::from_fn(|r| std::array::from_fn(|c| xf.0[r][c] as f32)), tint: [255; 4] }
    }

    pub fn place(&self) -> Xf {
        Xf(std::array::from_fn(|r| std::array::from_fn(|c| self.xf[r][c] as f64)))
    }
}

/// A thing that is there many times: its tree, and which of the scene's triangles is its first.
struct Kind {
    tree: Wide,
    first: u32,
    /// Which it was of those given.
    of: u32,
}

/// One of them put: from its own space to the world and from the world to its own.
struct Put {
    out: [[f32; 4]; 3],
    back: [[f32; 4]; 3],
    kind: u32,
    tint: [u8; 4],
}

#[derive(Default)]
pub struct Crowd {
    kinds: Vec<Kind>,
    put: Vec<Put>,
    /// What the tree's boxes hold: one of them, and from which node of its own tree on.
    parts: Vec<[u32; 2]>,
    tree: Boxes,
}

/// How many more boxes than things the tree may have. Where great trees stand in each other's boxes a ray looks into every one of them: the
/// greatest are therefore put in as their boughs.
const MORE: usize = 1 << 17;

/// A box round a box that was put somewhere, a hair wide: numbers are cut off on the way in and out.
#[inline]
fn round(out: &[[f32; 4]; 3], (lo, hi): (V3, V3)) -> (V3, V3) {
    let mid: V3 = std::array::from_fn(|k| (lo[k] + hi[k]) * 0.5);
    let half: V3 = std::array::from_fn(|k| (hi[k] - lo[k]) * 0.5);
    let c = point(out, mid);
    let h: V3 = std::array::from_fn(|r| (0..3).map(|k| out[r][k].abs() * half[k]).sum::<f32>() * 1.0001 + c[r].abs() * 1e-6);
    (std::array::from_fn(|k| c[k] - h[k]), std::array::from_fn(|k| c[k] + h[k]))
}

/// How much of one a ray may meet.
fn area((lo, hi): &(V3, V3)) -> f32 {
    let d: V3 = std::array::from_fn(|k| hi[k] - lo[k]);
    d[0] * d[1] + d[1] * d[2] + d[2] * d[0]
}

/// The greatest are taken apart, and of their parts the greatest again.
fn apart(kinds: &[Kind], put: &[Put], parts: &mut Vec<[u32; 2]>, boxes: &mut Vec<(V3, V3)>, more: usize) {
    use std::collections::BinaryHeap;
    if parts.len() < 2 { return }
    // Bits of a number over 0 are in the order of the numbers.
    let key = |b: &(V3, V3)| area(b).to_bits();
    let least = { let mut all: Vec<u32> = boxes.par_iter().map(key).collect(); let k = more.min(all.len() - 1); let n = all.len(); *all.select_nth_unstable(n - 1 - k).1 };
    let mut greatest: BinaryHeap<(u32, u32)> = boxes.iter().enumerate().map(|(i, b)| (key(b), i as u32)).filter(|e| e.0 >= least).collect();
    let most = parts.len() + more;
    while let Some((_, i)) = greatest.pop() {
        if parts.len() + 3 > most { break }
        let [p, node] = parts[i as usize];
        let one = &put[p as usize];
        let Some(under) = kinds[one.kind as usize].tree.under(node) else { continue };
        for (k, (node, b)) in under.enumerate() {
            let b = round(&one.out, b);
            let at = if k == 0 { i as usize } else { parts.push([p, node]); boxes.push(b); parts.len() - 1 };
            (parts[at], boxes[at]) = ([p, node], b);
            greatest.push((key(&b), at as u32));
        }
    }
}

#[inline(always)]
fn point(m: &[[f32; 4]; 3], p: V3) -> V3 {
    std::array::from_fn(|r| m[r][0] * p[0] + m[r][1] * p[1] + m[r][2] * p[2] + m[r][3])
}

#[inline(always)]
fn way(m: &[[f32; 4]; 3], d: V3) -> V3 {
    std::array::from_fn(|r| m[r][0] * d[0] + m[r][1] * d[1] + m[r][2] * d[2])
}

/// The way back of a place; none where it is flat.
fn back(m: &Xf) -> Option<Xf> {
    let d = m.determinant();
    if d.abs() < 1e-18 || !d.is_finite() {
        return None;
    }
    // The normal matrix is the turned inverse, times whatever; here with its true size.
    let a = &m.0;
    let c = |r: usize, k: usize| { let (r1, r2, k1, k2) = ((r + 1) % 3, (r + 2) % 3, (k + 1) % 3, (k + 2) % 3); (a[r1][k1] * a[r2][k2] - a[r1][k2] * a[r2][k1]) / d };
    let inv: [[f64; 3]; 3] = std::array::from_fn(|r| std::array::from_fn(|k| c(k, r)));
    Some(Xf(std::array::from_fn(|r| { let [x, y, z] = inv[r]; [x, y, z, -(x * a[0][3] + y * a[1][3] + z * a[2][3])] })))
}

/// A thing's triangles, where the first of them is among the scene's, and all its places in the world.
pub type Many<'a> = (&'a [[V3; 3]], u32, Vec<(Xf, [u8; 4])>);

impl Crowd {
    pub fn new(of: Vec<Many>) -> Crowd {
        Crowd::with(of, MORE)
    }

    fn with(of: Vec<Many>, more: usize) -> Crowd {
        let (mut kinds, mut put, mut boxes) = (Vec::new(), Vec::new(), Vec::new());
        for (of, (tris, first, places)) in of.into_iter().enumerate() {
            let tree = Bvh::new(tris.to_vec()).wide();
            let Some(whole) = tree.bounds() else { continue };
            let mut parts = vec![(0, whole)];
            for _ in 0..2 { parts = parts.into_iter().flat_map(|p: (u32, (V3, V3))| tree.under(p.0).map_or_else(|| vec![p], |u| u.collect())).collect() }
            let parts: Vec<(V3, V3)> = parts.into_iter().map(|p| p.1).collect();
            let kind = kinds.len() as u32;
            kinds.push(Kind { tree, first, of: of as u32 });
            let made: Vec<(Put, (V3, V3))> = places.into_par_iter().filter_map(|(xf, tint)| {
                let to = |x: &Xf| std::array::from_fn(|r| std::array::from_fn(|c| x.0[r][c] as f32));
                let (out, back): ([[f32; 4]; 3], _) = (to(&xf), to(&back(&xf)?));
                // Round its parts where it is turned, which is closer than round it all.
                let all = parts.iter().map(|b| round(&out, *b)).reduce(|a, b| (std::array::from_fn(|k| a.0[k].min(b.0[k])), std::array::from_fn(|k| a.1[k].max(b.1[k]))))?;
                Some((Put { out, back, kind, tint }, all))
            }).collect();
            for (p, b) in made {
                put.push(p);
                boxes.push(b);
            }
        }
        let mut parts: Vec<[u32; 2]> = (0..put.len() as u32).map(|i| [i, 0]).collect();
        apart(&kinds, &put, &mut parts, &mut boxes, more);
        let tree = Boxes::new(&boxes);
        Crowd { kinds, tree, put, parts }
    }

    pub fn is_empty(&self) -> bool {
        self.put.is_empty()
    }

    /// Asks each thing on a ray's way for what of it the ray meets.
    #[inline(always)]
    fn walk(&self, o: V3, d: V3, tmax: f32, mut look: impl FnMut((&Wide, u32), V3, V3, f32, &dyn Fn(&relay_mesh::bvh::Met) -> Met) -> f32) {
        self.tree.walk(o, d, tmax, |i, limit| {
            let [i, node] = self.parts[i as usize];
            let p = &self.put[i as usize];
            let k = &self.kinds[p.kind as usize];
            let on = |m: &relay_mesh::bvh::Met| Met { t: m.t, u: m.u, v: m.v, tri: m.tri + k.first, of: i };
            look((&k.tree, node), point(&p.back, o), way(&p.back, d), limit, &on)
        });
    }

    #[inline]
    pub fn first(&self, o: V3, d: V3, tmax: f32, mut sees: impl FnMut(&Met) -> bool) -> Option<Met> {
        let mut best = None;
        self.walk(o, d, tmax, |(tree, node), o, d, limit, on| match tree.first_under(node, o, d, limit, |m| sees(&on(m))) {
            Some(m) => {
                best = Some(on(&m));
                m.t
            }
            None => f32::MAX,
        });
        best
    }

    #[inline]
    pub fn passes(&self, o: V3, d: V3, tmax: f32, mut lets: impl FnMut(&Met) -> bool) -> bool {
        let mut free = true;
        self.walk(o, d, tmax, |(tree, node), o, d, limit, on| {
            free = tree.passes_under(node, o, d, limit, |m| lets(&on(m)));
            if free { f32::MAX } else { -1. }
        });
        free
    }

    /// Where a triangle is of one of them, from where it is in the thing.
    #[inline]
    pub fn corners(&self, of: u32, t: &[V3; 3]) -> [V3; 3] {
        let m = &self.put[of as usize].out;
        t.map(|p| point(m, p))
    }

    /// And the ways its corners face.
    #[inline]
    pub fn ways(&self, of: u32, n: &[V3; 3]) -> [V3; 3] {
        let m = &self.put[of as usize].back;
        n.map(|n| unit(std::array::from_fn(|c| m[0][c] * n[0] + m[1][c] * n[1] + m[2][c] * n[2])))
    }

    #[inline]
    pub fn tint(&self, of: u32) -> [u8; 4] {
        self.put[of as usize].tint
    }

    /// Of each of them, which thing it is and where.
    pub fn places(&self) -> impl Iterator<Item = (u32, &[[f32; 4]; 3])> {
        self.put.iter().map(|p| (self.kinds[p.kind as usize].of, &p.out))
    }

    pub fn bytes(&self) -> usize {
        self.kinds.iter().map(|k| k.tree.bytes()).sum::<usize>() + self.put.len() * std::mem::size_of::<Put>() + self.parts.len() * 8 + self.tree.bytes()
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_ray_meets_the_same_whether_great_ones_are_taken_apart_or_not() {
        let mut seed = 5u32;
        let mut r = || {
            seed = seed.wrapping_mul(1_664_525).wrapping_add(1_013_904_223);
            (seed >> 8) as f32 / (1u32 << 24) as f32
        };
        let tris: Vec<[V3; 3]> = (0..900).map(|_| { let p = [r() * 8. - 4., r() * 8. - 4., r() * 9.]; std::array::from_fn(|_| std::array::from_fn(|k| p[k] + r() * 0.6)) }).collect();
        let places: Vec<(Xf, [u8; 4])> = (0..40).map(|_| (Xf::at_rot([(r() * 30.) as f64, (r() * 30.) as f64, 0.], [0., 0., (r() * 360.) as f64]).then_after(&Xf::scale([0.5 + r() as f64; 3])), [255; 4])).collect();
        let (whole, apart) = (Crowd::with(vec![(&tris, 7, places.clone())], 0), Crowd::with(vec![(&tris, 7, places)], 500));
        assert!(whole.parts.len() == 40 && (300..=540).contains(&apart.parts.len()), "{} {}", whole.parts.len(), apart.parts.len());
        let mut met = 0;
        for _ in 0..600 {
            let (o, d) = ([r() * 30., r() * 30., r() * 9.], unit([r() - 0.5, r() - 0.5, r() - 0.5]));
            let (a, b) = (whole.first(o, d, 40., |_| true), apart.first(o, d, 40., |_| true));
            assert_eq!(a.map(|m| (m.t, m.tri, m.of)), b.map(|m| (m.t, m.tri, m.of)));
            let count = |c: &Crowd| { let mut n = 0; assert!(c.passes(o, d, 40., |_| { n += 1; true })); n };
            assert_eq!(count(&whole), count(&apart), "none is met twice");
            met += a.is_some() as u32;
        }
        assert!(met > 200, "{met}");
    }

    #[test]
    fn a_place_and_its_way_back_undo_each_other() {
        let x = Xf::at_rot([3., -40., 700.], [20., -70., 130.]).then_after(&Xf::scale([0.5, 2., 3.]));
        let b = back(&x).unwrap();
        for p in [[1f32, 2., 3.], [-9., 0., 0.4]] {
            let q = b.point(x.point(p));
            assert!((0..3).all(|k| (q[k] - p[k]).abs() < 1e-3), "{p:?} {q:?}");
        }
        assert!(back(&Xf::scale([1., 0., 1.])).is_none(), "one squashed flat has no way back");
    }
}
