//! A tree over boxes and what each holds: the same thing put in many places. A ray is told of each
//! box it comes by, near ones first, and whoever asks looks into it with a tree of its own.

use super::{build, into_boxes, Bvh, Bx, Node4, Prims, EMPTY, FAR, LEAF_BIT};
use crate::math::{each, V3};
use rayon::prelude::*;

#[derive(Debug, Clone, Default)]
pub struct Boxes {
    nodes: Vec<Node4>,
}

impl Boxes {
    /// `of`: the least and the most corner of each.
    pub fn new(of: &[(V3, V3)]) -> Boxes {
        assert!(of.len() < LEAF_BIT as usize - 1, "fewer boxes than a number can tell");
        if of.is_empty() {
            return Boxes::default();
        }
        let four = |p: V3| [p[0], p[1], p[2], 0.];
        let prims = Prims { b: of.par_iter().map(|(lo, hi)| Bx { lo: four(*lo), hi: four(*hi) }).collect(), centre: of.par_iter().map(|(lo, hi)| four(std::array::from_fn(|k| (lo[k] + hi[k]) * 0.5))).collect() };
        let mut order: Vec<u32> = (0..of.len() as u32).collect();
        let nodes = build(&prims, &mut order, &mut vec![0; of.len()], 0, 0, None);
        let b = Bvh { nodes, order, tris: Vec::new() };
        let mut w = Boxes { nodes: Vec::with_capacity(of.len() / 2 + 1) };
        if b.nodes[0].count > 0 { w.some(of, &b.order) } else { w.node(&b, of, b.kids(0).list()) };
        w.nodes.shrink_to_fit();
        w
    }

    fn put(&mut self, at: u32, lane: usize, (lo, hi): (V3, V3), child: u32) {
        let n = &mut self.nodes[at as usize];
        (0..3).for_each(|k| (n.lo[k][lane], n.hi[k][lane]) = (lo[k], hi[k]));
        n.child[lane] = child;
    }

    fn new_node(&mut self) -> u32 {
        self.nodes.push(Node4 { lo: [[FAR; 4]; 3], hi: [[FAR; 4]; 3], child: [EMPTY; 4] });
        self.nodes.len() as u32 - 1
    }

    fn node(&mut self, b: &Bvh, of: &[(V3, V3)], kids: &[usize]) -> u32 {
        let at = self.new_node();
        for (lane, &k) in kids.iter().enumerate() {
            let n = b.nodes[k];
            let child = match &b.order[n.first as usize..][..n.count as usize] {
                [] => self.node(b, of, b.kids(k).list()),
                [one] => LEAF_BIT | one,
                some => self.some(of, some),
            };
            self.put(at, lane, (n.lo, n.hi), child);
        }
        at
    }

    /// A node over these boxes themselves, each with its own size.
    fn some(&mut self, of: &[(V3, V3)], ids: &[u32]) -> u32 {
        let at = self.new_node();
        for (lane, part) in ids.chunks(ids.len().div_ceil(4)).enumerate() {
            let child = match part { [one] => LEAF_BIT | one, some => self.some(of, some) };
            let all = part.iter().fold(([f32::MAX; 3], [f32::MIN; 3]), |a, i| { let (lo, hi) = of[*i as usize]; (std::array::from_fn(|k| a.0[k].min(lo[k])), std::array::from_fn(|k| a.1[k].max(hi[k]))) });
            self.put(at, lane, all, child);
        }
        at
    }

    /// Gives `met` each box a ray comes by before its limit, with the limit as it is then; what it answers
    /// lowers the limit, and one below 0 ends the walk.
    #[inline]
    pub fn walk(&self, o: V3, d: V3, tmax: f32, mut met: impl FnMut(u32, f32) -> f32) {
        if self.nodes.is_empty() {
            return;
        }
        let inv = each(d, |x| if x.abs() > 1e-20 { 1. / x } else { 1e20_f32.copysign(x) });
        let mut limit = tmax;
        let mut stack = [(0u32, 0f32); 192];
        let mut sp = 1;
        while sp > 0 {
            sp -= 1;
            let (c, near) = stack[sp];
            if near > limit {
                continue;
            }
            if c & LEAF_BIT != 0 {
                limit = limit.min(met(c & !LEAF_BIT, limit));
                if limit < 0. {
                    return;
                }
                continue;
            }
            // The farthest are put by first, so the nearest is looked at next.
            let (hits, n) = into_boxes(&self.nodes[c as usize], o, inv, limit);
            stack[sp..sp + n].copy_from_slice(&hits[..n]);
            sp += n;
        }
    }

    pub fn bytes(&self) -> usize {
        self.nodes.len() * std::mem::size_of::<Node4>()
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn every_box_on_the_way_is_told_of_and_none_past_the_limit() {
        let mut seed = 9u32;
        let mut r = || {
            seed = seed.wrapping_mul(1_664_525).wrapping_add(1_013_904_223);
            (seed >> 8) as f32 / (1u32 << 24) as f32
        };
        for n in [1usize, 3, 4, 5, 700] {
            let of: Vec<(V3, V3)> = (0..n).map(|_| { let p = [r() * 10., r() * 10., r() * 10.]; (p, std::array::from_fn(|k| p[k] + r() * 0.8 + if k == 0 { 0.1 } else { 0. })) }).collect();
            let tree = Boxes::new(&of);
            for _ in 0..200 {
                let (o, d) = ([r() * 10., r() * 10., r() * 10.], crate::math::unit([r() - 0.5, r() - 0.5, r() - 0.5]));
                let far = r() * 12.;
                let want: Vec<u32> = (0..n as u32).filter(|i| {
                    let (lo, hi) = of[*i as usize];
                    let (mut a, mut b) = (0f32, far);
                    (0..3).for_each(|k| { let (x, y) = ((lo[k] - o[k]) / d[k], (hi[k] - o[k]) / d[k]); (a, b) = (a.max(x.min(y)), b.min(x.max(y))); });
                    a <= b
                }).collect();
                let mut got = Vec::new();
                tree.walk(o, d, far, |i, _| { got.push(i); f32::MAX });
                got.sort_unstable();
                assert_eq!(got, want);
                let mut one = 0;
                tree.walk(o, d, far, |_, _| { one += 1; -1. });
                assert_eq!(one, want.len().min(1), "it ends when told to");
            }
        }
        Boxes::new(&[]).walk([0.; 3], [1., 0., 0.], 9., |_, _| panic!("nothing is there"));
    }
}
