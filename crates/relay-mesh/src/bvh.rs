//! A bounding volume tree over triangles, for occlusion rays (ambient occlusion), and for the
//! spatial questions an agent asks instead of looking: rays, nearest points, crossings.
//!
//! Built by binned surface-area splits over triangle centres, leaves of up to four triangles,
//! nodes in one flat array. Rays use the slab test against each node's box.

use crate::math::{cross, dot, each, sub, V3};
use rayon::prelude::*;
use std::borrow::Borrow;

mod boxes;
mod moving;
pub use boxes::Boxes;
pub use moving::Moving;

#[derive(Debug, Clone, Copy)]
struct Node {
    lo: V3,
    hi: V3,
    /// A leaf's first triangle (into `order`), or an inner node's left child.
    first: u32,
    /// Triangles in a leaf; 0 for an inner node.
    count: u32,
    /// An inner node's right child.
    right: u32,
}

/// A tree over a mesh's triangles. Holds its own copy of their corners.
#[derive(Debug, Clone)]
pub struct Bvh {
    nodes: Vec<Node>,
    order: Vec<u32>,
    tris: Vec<[V3; 3]>,
}

/// Where a ray met a triangle.
#[derive(Debug, Clone, Copy, PartialEq)]
pub struct Hit {
    pub t: f32,
    pub tri: u32,
}

/// Where a ray met a triangle, and where on it: `u` towards its second corner, `v` its third.
#[derive(Debug, Clone, Copy, PartialEq)]
pub struct Met {
    pub t: f32,
    pub u: f32,
    pub v: f32,
    pub tri: u32,
}

const LEAF: usize = 4;
const BINS: usize = 12;
/// Below this many triangles a subtree is built on one thread.
const ALONE: usize = 4_096;
/// Above this many, a split's passes over its triangles are shared out between threads.
const WIDE_PASS: usize = 65_536;

fn grow(lo: &mut V3, hi: &mut V3, p: V3) {
    for k in 0..3 {
        lo[k] = lo[k].min(p[k]);
        hi[k] = hi[k].max(p[k]);
    }
}

fn area(lo: V3, hi: V3) -> f32 {
    let d = sub(hi, lo);
    if d[0] < 0. { 0. } else { 2. * (d[0] * d[1] + d[1] * d[2] + d[2] * d[0]) }
}

impl Bvh {
    pub fn new(tris: Vec<[V3; 3]>) -> Bvh {
        let n = tris.len();
        let mut order: Vec<u32> = (0..n as u32).collect();
        let nodes = if n == 0 {
            vec![Node { lo: [0.; 3], hi: [0.; 3], first: 0, count: 0, right: 0 }]
        } else {
            let boxed = |t: &[V3; 3]| {
                let (mut lo, mut hi) = (t[0], t[0]);
                grow(&mut lo, &mut hi, t[1]);
                grow(&mut lo, &mut hi, t[2]);
                (lo, hi)
            };
            let centre = |t: &[V3; 3]| -> [f32; 4] {
                let c: V3 = std::array::from_fn(|k| (t[0][k] + t[1][k] + t[2][k]) / 3.);
                [c[0], c[1], c[2], 0.]
            };
            let four = |(lo, hi): (V3, V3)| Bx { lo: [lo[0], lo[1], lo[2], 0.], hi: [hi[0], hi[1], hi[2], 0.] };
            let prims = if n > WIDE_PASS {
                Prims { b: tris.par_iter().map(|t| four(boxed(t))).collect(), centre: tris.par_iter().map(centre).collect() }
            } else {
                Prims { b: tris.iter().map(|t| four(boxed(t))).collect(), centre: tris.iter().map(centre).collect() }
            };
            build(&prims, &mut order, &mut vec![0; n], 0, 0, None)
        };
        Bvh { nodes, order, tris }
    }

    /// A tree over a triangulated mesh.
    pub fn of(mesh: &crate::Mesh) -> Bvh {
        let p = &mesh.positions;
        let corners = mesh.corner_verts.as_chunks::<3>().0;
        let tri = |t: &[u32; 3]| t.map(|v| p[v as usize]);
        let tris = if corners.len() > WIDE_PASS { corners.par_iter().map(tri).collect() } else { corners.iter().map(tri).collect() };
        Bvh::new(tris)
    }

    pub fn triangles(&self) -> &[[V3; 3]] {
        &self.tris
    }

    /// The same triangles in other places: the tree keeps its branches and only its boxes are made
    /// again, with no sorting, so in a small part of the time of a new one. For what bends and goes about (a body in a
    /// clip); the answers are a new tree's, but for which of several exactly as near is named.
    pub fn moved(&mut self, to: impl Fn(usize) -> [V3; 3]) {
        self.tris.iter_mut().enumerate().for_each(|(i, t)| *t = to(i));
        // Children come after their parents.
        for i in (0..self.nodes.len()).rev() {
            let n = self.nodes[i];
            let (lo, hi) = if n.count > 0 {
                let mut b = ([f32::MAX; 3], [f32::MIN; 3]);
                for t in &self.order[n.first as usize..(n.first + n.count) as usize] {
                    self.tris[*t as usize].iter().for_each(|p| grow(&mut b.0, &mut b.1, *p));
                }
                b
            } else if self.tris.is_empty() {
                (n.lo, n.hi)
            } else {
                let (a, b) = (self.nodes[n.first as usize], self.nodes[n.right as usize]);
                (std::array::from_fn(|k| a.lo[k].min(b.lo[k])), std::array::from_fn(|k| a.hi[k].max(b.hi[k])))
            };
            (self.nodes[i].lo, self.nodes[i].hi) = (lo, hi);
        }
    }

    pub fn bounds(&self) -> (V3, V3) {
        (self.nodes[0].lo, self.nodes[0].hi)
    }

    /// The nearest triangle a ray from `o` along `d` meets before `tmax`.
    pub fn ray(&self, o: V3, d: V3, tmax: f32) -> Option<Hit> {
        if self.tris.is_empty() {
            return None;
        }
        let inv = d.map(|x| if x.abs() > 1e-30 { 1. / x } else { 1e30_f32.copysign(x) });
        let mut best: Option<Hit> = None;
        let mut limit = tmax;
        let mut stack = [0u32; 64];
        let mut sp = 1;
        while sp > 0 {
            sp -= 1;
            let node = self.nodes[stack[sp] as usize];
            if slab(&node, o, inv) > limit {
                continue;
            }
            if node.count > 0 {
                for &t in &self.order[node.first as usize..(node.first + node.count) as usize] {
                    if let Some(h) = tri_ray(&self.tris[t as usize], o, d) {
                        if h < limit {
                            limit = h;
                            best = Some(Hit { t: h, tri: t });
                        }
                    }
                }
            } else {
                let (a, b) = (node.first, node.right);
                let (da, db) = (slab(&self.nodes[a as usize], o, inv), slab(&self.nodes[b as usize], o, inv));
                // Only children the ray reaches before its limit; the nearer popped first.
                let (near, far, dn, df) = if da <= db { (a, b, da, db) } else { (b, a, db, da) };
                if df <= limit {
                    stack[sp] = far;
                    sp += 1;
                }
                if dn <= limit {
                    stack[sp] = near;
                    sp += 1;
                }
            }
        }
        best
    }

    /// Whether [`Bvh::ray`] meets anything at all: done at the first there is, however far the nearest.
    pub fn meets(&self, o: V3, d: V3, tmax: f32) -> bool {
        if self.tris.is_empty() {
            return false;
        }
        let inv = d.map(|x| if x.abs() > 1e-30 { 1. / x } else { 1e30_f32.copysign(x) });
        if slab(&self.nodes[0], o, inv) > tmax {
            return false;
        }
        let mut stack = [0u32; 64];
        let mut sp = 1;
        while sp > 0 {
            sp -= 1;
            let node = self.nodes[stack[sp] as usize];
            if node.count > 0 {
                let own = &self.order[node.first as usize..(node.first + node.count) as usize];
                if own.iter().any(|t| tri_ray(&self.tris[*t as usize], o, d).is_some_and(|h| h < tmax)) {
                    return true;
                }
                continue;
            }
            let (a, b) = (node.first, node.right);
            let (da, db) = (slab(&self.nodes[a as usize], o, inv), slab(&self.nodes[b as usize], o, inv));
            for (i, d) in if da <= db { [(b, db), (a, da)] } else { [(a, da), (b, db)] } {
                if d <= tmax {
                    stack[sp] = i;
                    sp += 1;
                }
            }
        }
        false
    }

    /// Whether anything lies between `a` and `b`.
    pub fn segment_hits(&self, a: V3, b: V3) -> Option<Hit> {
        let d = sub(b, a);
        self.ray(a, d, 1.0)
    }

    /// The nearest point of any triangle to `p`, if one is within `max`: (distance, point, triangle).
    pub fn nearest(&self, p: V3, max: f32) -> Option<(f32, V3, u32)> {
        if self.tris.is_empty() {
            return None;
        }
        let gap2 = |n: &Node| -> f32 { (0..3).map(|k| (n.lo[k] - p[k]).max(0.).max(p[k] - n.hi[k]).powi(2)).sum() };
        // Of triangles exactly as near, the one a walk of right halves first would have met last:
        // the leftmost leaf, and in it the last. The nearer half is walked first here, so ties are
        // settled by place instead of by the order they are met in; the answers stay the same.
        let mut best: Option<(f32, V3, u32, u32, u32)> = None;
        let mut limit2 = max * max;
        // Each level pushes two and pops one; there are at most 61.
        let mut stack = [(0u32, 0f32); 128];
        stack[0] = (0, gap2(&self.nodes[0]));
        let mut sp = 1;
        while sp > 0 {
            sp -= 1;
            let (i, d2) = stack[sp];
            if d2 > limit2 {
                continue;
            }
            let node = self.nodes[i as usize];
            if node.count > 0 {
                for at in node.first..node.first + node.count {
                    let t = self.order[at as usize];
                    let q = closest_on_tri(p, &self.tris[t as usize]);
                    let d = sub(q, p);
                    let d2 = dot(d, d);
                    let wins = d2 < limit2
                        || d2 == limit2 && best.is_none_or(|(_, _, _, leaf, at_was)| node.first < leaf || node.first == leaf && at > at_was);
                    if wins {
                        limit2 = d2;
                        best = Some((d2.sqrt(), q, t, node.first, at));
                    }
                }
            } else {
                let (a, b) = (node.first, node.right);
                let (da, db) = (gap2(&self.nodes[a as usize]), gap2(&self.nodes[b as usize]));
                // Farther pushed first, so the nearer is walked first.
                let (far, near) = if da <= db { ((b, db), (a, da)) } else { ((a, da), (b, db)) };
                for e in [far, near] {
                    if e.1 <= limit2 {
                        stack[sp] = e;
                        sp += 1;
                    }
                }
            }
        }
        best.map(|(d, q, t, _, _)| (d, q, t))
    }

    /// Bytes held.
    pub fn bytes(&self) -> usize {
        self.nodes.len() * std::mem::size_of::<Node>() + self.order.len() * 4 + self.tris.len() * 36
    }
}

/// Per triangle, what the build reads: its box and its centre, so a split scans one box a
/// triangle instead of three corners. Four lanes each, the last unused, so a box grows by
/// whole lanes at once.
struct Prims {
    b: Vec<Bx>,
    centre: Vec<[f32; 4]>,
}

/// A box of four lanes, the last unused.
#[derive(Clone, Copy)]
struct Bx {
    lo: [f32; 4],
    hi: [f32; 4],
}

const NO_BOX: Bx = Bx { lo: [f32::MAX; 4], hi: [f32::MIN; 4] };

impl Bx {
    /// Grown by a box that holds something (its lo not past its hi).
    fn add(&mut self, lo: &[f32; 4], hi: &[f32; 4]) {
        for k in 0..4 {
            self.lo[k] = if lo[k] < self.lo[k] { lo[k] } else { self.lo[k] };
            self.hi[k] = if hi[k] > self.hi[k] { hi[k] } else { self.hi[k] };
        }
    }

    fn lo(&self) -> V3 {
        [self.lo[0], self.lo[1], self.lo[2]]
    }

    fn hi(&self) -> V3 {
        [self.hi[0], self.hi[1], self.hi[2]]
    }
}

/// A box over triangles and the box over their centres.
type Bounds = (Bx, Bx);

const NONE: Bounds = (NO_BOX, NO_BOX);

/// Where a node is split, and each half's bounds when the split already knows them.
type Halves = (usize, Option<Bounds>, Option<Bounds>);

fn join(a: &mut Bounds, b: &Bounds) {
    a.0.add(&b.0.lo, &b.0.hi);
    a.1.add(&b.1.lo, &b.1.hi);
}

/// The subtree over `order` (whose first entry is triangle slot `base`), root first, left
/// subtree next, right after; children indices are within the returned nodes. Halves above
/// [`ALONE`] triangles are built on two threads, and smaller subtrees straight into one array.
/// `known` is the bounds of `order` when its parent's split already gave them.
fn build(prims: &Prims, order: &mut [u32], bin: &mut [u8], base: usize, depth: usize, known: Option<Bounds>) -> Vec<Node> {
    if order.len() <= ALONE {
        let mut nodes = Vec::with_capacity(2 * order.len() / LEAF + 1);
        build_into(prims, order, bin, base, depth, known, &mut nodes);
        return nodes;
    }
    let (node, mid) = split(prims, order, bin, base, depth, known);
    let Some((mid, kl, kr)) = mid else { return vec![node] };
    let (a, b) = order.split_at_mut(mid);
    let (ba, bb) = bin.split_at_mut(mid);
    let (left, right) = rayon::join(|| build(prims, a, ba, base, depth + 1, kl), || build(prims, b, bb, base + mid, depth + 1, kr));
    let mut nodes = Vec::with_capacity(1 + left.len() + right.len());
    let (l0, r0) = (1u32, 1 + left.len() as u32);
    nodes.push(Node { first: l0, count: 0, right: r0, ..node });
    let shift = |n: &Node, by: u32| if n.count == 0 { Node { first: n.first + by, right: n.right + by, ..*n } } else { *n };
    nodes.extend(left.iter().map(|n| shift(n, l0)));
    nodes.extend(right.iter().map(|n| shift(n, r0)));
    nodes
}

/// The same subtree on this thread, appended to `out` with indices into `out`.
fn build_into(prims: &Prims, order: &mut [u32], bin: &mut [u8], base: usize, depth: usize, known: Option<Bounds>, out: &mut Vec<Node>) {
    let (node, mid) = split(prims, order, bin, base, depth, known);
    let at = out.len();
    out.push(node);
    if let Some((mid, kl, kr)) = mid {
        let (a, b) = order.split_at_mut(mid);
        let (ba, bb) = bin.split_at_mut(mid);
        build_into(prims, a, ba, base, depth + 1, kl, out);
        let right = out.len() as u32;
        build_into(prims, b, bb, base + mid, depth + 1, kr, out);
        out[at] = Node { first: at as u32 + 1, count: 0, right, ..node };
    }
}

/// The box over `order`, and where to split it (with `order` partitioned) with the bounds of
/// each half when the bins already hold them, or a leaf. Bounds are mins and maxes, so the same
/// whichever pass makes them: the tree is the same as with a pass over each half.
fn split(prims: &Prims, order: &mut [u32], bin: &mut [u8], base: usize, depth: usize, known: Option<Bounds>) -> (Node, Option<Halves>) {
    let boxes = |part: &[u32]| {
        let mut b = NONE;
        for &t in part {
            let t = t as usize;
            let p = &prims.b[t];
            b.0.add(&p.lo, &p.hi);
            b.1.add(&prims.centre[t], &prims.centre[t]);
        }
        b
    };
    // The top splits see every triangle: those passes go on all threads, in chunks whose boxes
    // are joined after (a min and a max, so the same box in any order).
    let (bx, cbx) = match known {
        Some(k) => k,
        None if order.len() > WIDE_PASS => order.par_chunks(WIDE_PASS / 4).map(boxes).reduce(|| NONE, |mut a, b| {
            join(&mut a, &b);
            a
        }),
        None => boxes(order),
    };
    let (lo, hi, clo, chi) = (bx.lo(), bx.hi(), cbx.lo(), cbx.hi());
    let count = order.len();
    let leaf = Node { lo, hi, first: base as u32, count: count as u32, right: 0 };
    // Past depth 60 a node stays a leaf, so a ray's stack of 64 never runs out.
    if count <= LEAF || depth >= 60 {
        return (leaf, None);
    }
    // Binned SAH on the axis where the centres spread most.
    let ext = sub(chi, clo);
    let axis = if ext[0] >= ext[1] && ext[0] >= ext[2] { 0 } else if ext[1] >= ext[2] { 1 } else { 2 };
    let mid = count / 2;
    if ext[axis] > 1e-12 {
        let scale = BINS as f32 / ext[axis];
        let bin_of = |c: &[f32; 4]| (((c[axis] - clo[axis]) * scale) as usize).min(BINS - 1);
        // Each triangle's bin is kept, for the partition after to read in order.
        let fill = |(part, put): (&[u32], &mut [u8])| {
            let mut bins = [(NONE, 0usize); BINS];
            for (&t, put) in part.iter().zip(put) {
                let t = t as usize;
                let c = &prims.centre[t];
                let k = bin_of(c);
                *put = k as u8;
                let b = &mut bins[k];
                let p = &prims.b[t];
                b.0 .0.add(&p.lo, &p.hi);
                b.0 .1.add(c, c);
                b.1 += 1;
            }
            bins
        };
        let bins = if order.len() > WIDE_PASS {
            order.par_chunks(WIDE_PASS / 4).zip(bin.par_chunks_mut(WIDE_PASS / 4)).map(fill).reduce(
                || [(NONE, 0usize); BINS],
                |mut a, b| {
                    for (a, b) in a.iter_mut().zip(b) {
                        if b.1 > 0 {
                            join(&mut a.0, &b.0);
                        }
                        a.1 += b.1;
                    }
                    a
                },
            )
        } else {
            fill((order, bin))
        };
        // Empty bins add nothing to either side's box: grown by one's empty box, a side would be all
        // of space and every split through it too dear, so the middle bin was taken.
        let mut best = (f32::MAX, BINS / 2);
        let mut left = [(0f32, 0usize); BINS];
        let (mut acc, mut c) = (NO_BOX, 0);
        for (i, b) in bins.iter().enumerate() {
            if b.1 > 0 {
                acc.add(&b.0 .0.lo, &b.0 .0.hi);
            }
            c += b.1;
            left[i] = (if c > 0 { area(acc.lo(), acc.hi()) } else { 0. }, c);
        }
        let (mut acc, mut c) = (NO_BOX, 0);
        for i in (1..BINS).rev() {
            let b = &bins[i];
            if b.1 > 0 {
                acc.add(&b.0 .0.lo, &b.0 .0.hi);
            }
            c += b.1;
            let cost = left[i - 1].0 * left[i - 1].1 as f32 + if c > 0 { area(acc.lo(), acc.hi()) * c as f32 } else { 0. };
            if left[i - 1].1 > 0 && c > 0 && cost < best.0 {
                best = (cost, i);
            }
        }
        let split = best.1;
        let mut i = 0;
        let split8 = split as u8;
        for (j, &b) in bin.iter().enumerate() {
            if b < split8 {
                order.swap(i, j);
                i += 1;
            }
        }
        if i > 0 && i < count {
            // Each half's bounds are its bins' that hold anything.
            let (mut a, mut b) = (NONE, NONE);
            bins[..split].iter().filter(|x| x.1 > 0).for_each(|x| join(&mut a, &x.0));
            bins[split..].iter().filter(|x| x.1 > 0).for_each(|x| join(&mut b, &x.0));
            return (leaf, Some((i, Some(a), Some(b))));
        }
    }
    (leaf, Some((mid, None, None)))
}

fn slab(n: &Node, o: V3, inv: V3) -> f32 {
    let mut t0 = 0f32;
    let mut t1 = f32::MAX;
    for k in 0..3 {
        let a = (n.lo[k] - o[k]) * inv[k];
        let b = (n.hi[k] - o[k]) * inv[k];
        t0 = t0.max(a.min(b));
        t1 = t1.min(a.max(b));
    }
    if t0 <= t1 { t0 } else { f32::MAX }
}

/// Möller–Trumbore, both sides.
#[inline]
fn tri_ray(t: &[V3; 3], o: V3, d: V3) -> Option<f32> {
    let e1 = sub(t[1], t[0]);
    let e2 = sub(t[2], t[0]);
    let p = cross(d, e2);
    let det = dot(e1, p);
    if det.abs() < 1e-14 {
        return None;
    }
    let inv = 1. / det;
    let s = sub(o, t[0]);
    let u = dot(s, p) * inv;
    if !(0. ..=1.).contains(&u) {
        return None;
    }
    let q = cross(s, e1);
    let v = dot(d, q) * inv;
    if v < 0. || u + v > 1. {
        return None;
    }
    let h = dot(e2, q) * inv;
    (h > 0.).then_some(h)
}

/// The point of triangle `t` nearest `p` (Ericson, Real-Time Collision Detection 5.1.5).
pub fn closest_on_tri(p: V3, t: &[V3; 3]) -> V3 {
    let [a, b, c] = *t;
    let ab = sub(b, a);
    let ac = sub(c, a);
    let ap = sub(p, a);
    let d1 = dot(ab, ap);
    let d2 = dot(ac, ap);
    if d1 <= 0. && d2 <= 0. {
        return a;
    }
    let bp = sub(p, b);
    let d3 = dot(ab, bp);
    let d4 = dot(ac, bp);
    if d3 >= 0. && d4 <= d3 {
        return b;
    }
    let vc = d1 * d4 - d3 * d2;
    if vc <= 0. && d1 >= 0. && d3 <= 0. {
        let v = d1 / (d1 - d3);
        return crate::math::add(a, crate::math::mul(ab, v));
    }
    let cp = sub(p, c);
    let d5 = dot(ab, cp);
    let d6 = dot(ac, cp);
    if d6 >= 0. && d5 <= d6 {
        return c;
    }
    let vb = d5 * d2 - d1 * d6;
    if vb <= 0. && d2 >= 0. && d6 <= 0. {
        let w = d2 / (d2 - d6);
        return crate::math::add(a, crate::math::mul(ac, w));
    }
    let va = d3 * d6 - d5 * d4;
    if va <= 0. && (d4 - d3) >= 0. && (d5 - d6) >= 0. {
        let w = (d4 - d3) / ((d4 - d3) + (d5 - d6));
        return crate::math::add(b, crate::math::mul(sub(c, b), w));
    }
    let denom = 1. / (va + vb + vc);
    let v = vb * denom;
    let w = vc * denom;
    crate::math::add(a, crate::math::add(crate::math::mul(ab, v), crate::math::mul(ac, w)))
}

/// The same tree as [`Bvh`] with four children to a node, their boxes tested together, and the
/// triangles kept in leaf order as a corner and two edges, a leaf's tested together too: for rays
/// fired in bulk (ambient occlusion, pictures), where the binary tree's one-box-at-a-time walk and
/// scattered triangles cost most.
#[derive(Debug, Clone)]
pub struct Wide {
    nodes: Vec<Node4>,
    leaves: Vec<Tri4>,
}

/// The triangles of one leaf, lane by lane: a corner, two edges and the index each had in the mesh.
/// A lane with none is all 0, which no ray meets.
#[derive(Debug, Clone, Copy, PartialEq)]
#[repr(C, align(16))]
struct Tri4 {
    corner: [[f32; 4]; 3],
    edges: [[[f32; 4]; 3]; 2],
    ids: [u32; 4],
}

impl Tri4 {
    const NONE: Tri4 = Tri4 { corner: [[0.; 4]; 3], edges: [[[0.; 4]; 3]; 2], ids: [0; 4] };

    fn put(&mut self, lane: usize, [a, p, q]: [V3; 3], id: u32) {
        let (e1, e2) = (sub(p, a), sub(q, a));
        for k in 0..3 {
            self.corner[k][lane] = a[k];
            self.edges[0][k][lane] = e1[k];
            self.edges[1][k][lane] = e2[k];
        }
        self.ids[lane] = id;
    }

    /// One of them, as a corner and two edges.
    #[inline]
    fn one(&self, lane: usize) -> [V3; 3] {
        [self.corner.map(|x| x[lane]), self.edges[0].map(|x| x[lane]), self.edges[1].map(|x| x[lane])]
    }

    /// Möller–Trumbore on all four at once: what the ray's way and each triangle span, how far along
    /// the ray each one's plane is, and where on it.
    #[inline(always)]
    fn meet(&self, o: V3, d: V3) -> [[f32; 4]; 4] {
        use four::{all, lanes, less, of, over, plus, times};
        let (a, [e, f]) = (&self.corner, &self.edges);
        let (e, f, d) = (e.each_ref().map(of), f.each_ref().map(of), d.map(all));
        let cross = |a: &[four::F4; 3], b: &[four::F4; 3]| [less(times(a[1], b[2]), times(a[2], b[1])), less(times(a[2], b[0]), times(a[0], b[2])), less(times(a[0], b[1]), times(a[1], b[0]))];
        let dot = |a: &[four::F4; 3], b: &[four::F4; 3]| plus(plus(times(a[0], b[0]), times(a[1], b[1])), times(a[2], b[2]));
        let p = cross(&d, &f);
        let det = dot(&e, &p);
        let inv = over(all(1.), det);
        let s = [less(all(o[0]), of(&a[0])), less(all(o[1]), of(&a[1])), less(all(o[2]), of(&a[2]))];
        let q = cross(&s, &e);
        [lanes(det), lanes(times(dot(&f, &q), inv)), lanes(times(dot(&s, &p), inv)), lanes(times(dot(&d, &q), inv))]
    }
}

/// Four child boxes, lane by lane, so the slab test of all four runs as one vector loop.
#[derive(Debug, Clone, Copy, PartialEq)]
#[repr(C, align(16))]
struct Node4 {
    lo: [[f32; 4]; 3],
    hi: [[f32; 4]; 3],
    /// A child node's index, or a leaf ([`LEAF_BIT`] set: which one in the low 28 bits, how many
    /// triangles it has in the three above), or [`EMPTY`].
    child: [u32; 4],
}

/// Four numbers worked on at once. Written out for the one processor family where the compiler, left
/// to itself, takes a box test apart into single numbers; the same answers, to the bit, on any other.
#[cfg(target_arch = "x86_64")]
mod four {
    // SAFETY, for every `unsafe` here: these take and give plain numbers and need only SSE, which each
    // x86-64 processor has.
    use std::arch::x86_64::*;

    pub type F4 = __m128;

    #[inline(always)]
    pub fn all(x: f32) -> F4 {
        unsafe { _mm_set1_ps(x) }
    }

    #[inline(always)]
    pub fn of(x: &[f32; 4]) -> F4 {
        unsafe { _mm_setr_ps(x[0], x[1], x[2], x[3]) }
    }

    #[inline(always)]
    pub fn plus(a: F4, b: F4) -> F4 {
        unsafe { _mm_add_ps(a, b) }
    }

    #[inline(always)]
    pub fn less(a: F4, b: F4) -> F4 {
        unsafe { _mm_sub_ps(a, b) }
    }

    #[inline(always)]
    pub fn over(a: F4, b: F4) -> F4 {
        unsafe { _mm_div_ps(a, b) }
    }

    /// How far along a ray each plane at `x` is.
    #[inline(always)]
    pub fn along(x: &[f32; 4], from: F4, per: F4) -> F4 {
        unsafe { _mm_mul_ps(_mm_sub_ps(_mm_setr_ps(x[0], x[1], x[2], x[3]), from), per) }
    }

    #[inline(always)]
    pub fn times(a: F4, b: F4) -> F4 {
        unsafe { _mm_mul_ps(a, b) }
    }

    /// The larger; `b` where either is no number.
    #[inline(always)]
    pub fn most(a: F4, b: F4) -> F4 {
        unsafe { _mm_max_ps(a, b) }
    }

    #[inline(always)]
    pub fn least(a: F4, b: F4) -> F4 {
        unsafe { _mm_min_ps(a, b) }
    }

    /// A bit for each lane where `a` is no more than `b`.
    #[inline(always)]
    pub fn up_to(a: F4, b: F4) -> u32 {
        unsafe { _mm_movemask_ps(_mm_cmple_ps(a, b)) as u32 }
    }

    #[inline(always)]
    pub fn lanes(a: F4) -> [f32; 4] {
        unsafe { [_mm_cvtss_f32(a), _mm_cvtss_f32(_mm_shuffle_ps::<1>(a, a)), _mm_cvtss_f32(_mm_shuffle_ps::<2>(a, a)), _mm_cvtss_f32(_mm_shuffle_ps::<3>(a, a))] }
    }
}

#[cfg(not(target_arch = "x86_64"))]
mod four {
    pub type F4 = [f32; 4];

    #[inline(always)]
    pub fn all(x: f32) -> F4 {
        [x; 4]
    }

    #[inline(always)]
    pub fn of(x: &[f32; 4]) -> F4 {
        *x
    }

    #[inline(always)]
    pub fn plus(a: F4, b: F4) -> F4 {
        std::array::from_fn(|l| a[l] + b[l])
    }

    #[inline(always)]
    pub fn less(a: F4, b: F4) -> F4 {
        std::array::from_fn(|l| a[l] - b[l])
    }

    #[inline(always)]
    pub fn over(a: F4, b: F4) -> F4 {
        std::array::from_fn(|l| a[l] / b[l])
    }

    #[inline(always)]
    pub fn along(x: &[f32; 4], from: F4, per: F4) -> F4 {
        std::array::from_fn(|l| (x[l] - from[l]) * per[l])
    }

    #[inline(always)]
    pub fn times(a: F4, b: F4) -> F4 {
        std::array::from_fn(|l| a[l] * b[l])
    }

    #[inline(always)]
    pub fn most(a: F4, b: F4) -> F4 {
        std::array::from_fn(|l| if a[l] > b[l] { a[l] } else { b[l] })
    }

    #[inline(always)]
    pub fn least(a: F4, b: F4) -> F4 {
        std::array::from_fn(|l| if a[l] < b[l] { a[l] } else { b[l] })
    }

    #[inline(always)]
    pub fn up_to(a: F4, b: F4) -> u32 {
        (0..4).map(|l| ((a[l] <= b[l]) as u32) << l).sum()
    }

    #[inline(always)]
    pub fn lanes(a: F4) -> [f32; 4] {
        a
    }
}

/// Which of a node's boxes a ray comes into before its limit, the farthest first, and where it does.
#[inline(always)]
fn into_boxes(node: &Node4, o: V3, inv: V3, limit: f32) -> ([(u32, f32); 4], usize) {
    let (mut t0, mut t1) = (four::all(0.), four::all(limit));
    for k in 0..3 {
        // Which side of the box comes first is the same for all four.
        let (a, b) = if inv[k] < 0. { (&node.hi[k], &node.lo[k]) } else { (&node.lo[k], &node.hi[k]) };
        let (from, per) = (four::all(o[k]), four::all(inv[k]));
        t0 = four::most(four::along(a, from, per), t0);
        t1 = four::least(four::along(b, from, per), t1);
    }
    // A hair wide, so a ray along an edge two boxes share misses neither.
    let mut in_box = four::up_to(t0, four::times(t1, four::all(1.000_000_5)));
    let t0 = four::lanes(t0);
    let mut hits = [(0u32, 0f32); 4];
    let mut n = 0;
    while in_box != 0 {
        let l = in_box.trailing_zeros() as usize;
        in_box &= in_box - 1;
        if node.child[l] != EMPTY {
            let mut j = n;
            while j > 0 && hits[j - 1].1 < t0[l] {
                hits[j] = hits[j - 1];
                j -= 1;
            }
            hits[j] = (node.child[l], t0[l]);
            n += 1;
        }
    }
    (hits, n)
}

/// The walk of a ray down a tree of fours, whichever way its nodes and leaves are come by: read as they
/// lie ([`Wide`]), or made for one moment between two ([`Moving`]).
#[inline(always)]
fn walk<N: Borrow<Node4>, L: Borrow<Tri4>>(node: impl Fn(u32) -> N, leaf: impl Fn(u32) -> L, from: u32, o: V3, d: V3, tmax: f32, mut met: impl FnMut(Met) -> f32) {
    let inv = each(d, |x| if x.abs() > 1e-20 { 1. / x } else { 1e20_f32.copysign(x) });
    let mut limit = tmax;
    let mut stack = [(0u32, 0f32); 192];
    stack[0].0 = from;
    let mut sp = 1;
    while sp > 0 {
        sp -= 1;
        let (i, near) = stack[sp];
        if near > limit {
            continue;
        }
        let (hits, n) = into_boxes(node(i).borrow(), o, inv, limit);
        // Farthest first in `hits`: leaves are tried nearest first, the rest pushed as they lie.
        let mut leaves = false;
        for &(c, near) in hits[..n].iter().rev() {
            if c & LEAF_BIT == 0 || near > limit {
                continue;
            }
            leaves = true;
            let leaf = leaf(c & 0x0fff_ffff);
            let leaf: &Tri4 = leaf.borrow();
            let [_, t, u, v] = leaf.meet(o, d);
            // A hair wide, so a ray at an edge two triangles share is not let through between them.
            // One the ray runs along, or an empty lane, has no number here and says no.
            let mut on = 0u32;
            for l in 0..4 {
                on |= ((u[l] >= -WIDE) as u32 & (v[l] >= -WIDE) as u32 & (u[l] + v[l] <= 1. + WIDE) as u32 & (t[l] > 0.) as u32 & (t[l] < limit) as u32) << l;
            }
            while on != 0 {
                let l = on.trailing_zeros() as usize;
                on &= on - 1;
                if t[l] < limit {
                    limit = limit.min(met(Met { t: t[l], u: u[l], v: v[l], tri: leaf.ids[l] }));
                    if limit < 0. {
                        return;
                    }
                }
            }
        }
        for &(c, near) in &hits[..n] {
            if c & LEAF_BIT == 0 && !(leaves && near > limit) {
                stack[sp] = (c, near);
                sp += 1;
            }
        }
    }
}

/// The most rays [`Wide::fan`] fires from one point.
pub const FAN: usize = 16;
/// How far outside a triangle still counts as on it, as a share of its edges.
const WIDE: f32 = 1e-6;
const LEAF_BIT: u32 = 1 << 31;
const EMPTY: u32 = u32::MAX;
/// An empty lane's box: a point so far off that no ray reaches it before its limit.
const FAR: f32 = 1e30;

impl Bvh {
    /// This tree with every node's grandchildren folded in, up to four children a node.
    pub fn wide(&self) -> Wide {
        let mut w = Wide { nodes: Vec::with_capacity(self.nodes.len() / 2 + 1), leaves: Vec::with_capacity(self.tris.len() / 2 + 1) };
        if !self.tris.is_empty() {
            let kids = if self.nodes[0].count > 0 { Kids { at: [0; 4], n: 1 } } else { self.kids(0) };
            w.node(self, kids.list(), 0);
            w.nodes.shrink_to_fit();
            w.leaves.shrink_to_fit();
        }
        w
    }

    /// Up to four descendants of inner node `i` that cover it, opening the largest inner one
    /// until there are four or only leaves are left.
    fn kids(&self, i: usize) -> Kids {
        let n = &self.nodes[i];
        let mut kids = Kids { at: [n.first as usize, n.right as usize, 0, 0], n: 2 };
        while kids.n < 4 {
            let open = kids
                .list()
                .iter()
                .enumerate()
                .filter(|(_, &k)| self.nodes[k].count == 0)
                .max_by(|a, b| area(self.nodes[*a.1].lo, self.nodes[*a.1].hi).total_cmp(&area(self.nodes[*b.1].lo, self.nodes[*b.1].hi)));
            let Some((at, &k)) = open else { break };
            // As `Vec::swap_remove` and two pushes.
            kids.at[at] = kids.at[kids.n - 1];
            kids.at[kids.n - 1] = self.nodes[k].first as usize;
            kids.at[kids.n] = self.nodes[k].right as usize;
            kids.n += 1;
        }
        kids
    }
}

/// Up to four binary nodes under one wide node, in lane order.
#[derive(Clone, Copy)]
struct Kids {
    at: [usize; 4],
    n: usize,
}

impl Kids {
    fn list(&self) -> &[usize] {
        &self.at[..self.n]
    }
}

/// Wide nodes this shallow have their subtrees laid out on threads of their own, then joined in
/// lane order: the same arrays as one thread makes, since a subtree's nodes and leaves follow
/// each other without a gap.
const WIDE_SPLIT_DEPTH: usize = 2;

impl Wide {
    /// Adds a node over binary nodes `kids`, and everything under them; returns its index.
    fn node(&mut self, b: &Bvh, kids: &[usize], depth: usize) -> u32 {
        let at = self.nodes.len();
        self.nodes.push(Node4 { lo: [[FAR; 4]; 3], hi: [[FAR; 4]; 3], child: [EMPTY; 4] });
        // Near the top, the inner children's subtrees are built side by side, each on its own.
        let mut apart: [Option<Wide>; 4] = [None, None, None, None];
        if depth < WIDE_SPLIT_DEPTH && b.tris.len() > WIDE_PASS {
            let made: Vec<(usize, Wide)> = kids
                .par_iter()
                .enumerate()
                .filter(|(_, &k)| b.nodes[k].count == 0)
                .map(|(lane, &k)| {
                    let mut w = Wide { nodes: Vec::new(), leaves: Vec::new() };
                    w.node(b, b.kids(k).list(), depth + 1);
                    (lane, w)
                })
                .collect();
            for (lane, w) in made {
                apart[lane] = Some(w);
            }
        }
        for (lane, &k) in kids.iter().enumerate() {
            let n = b.nodes[k];
            let code = if n.count > 0 {
                self.leaf(b, &b.order[n.first as usize..(n.first + n.count) as usize], &n)
            } else if let Some(w) = apart[lane].take() {
                self.join(w)
            } else {
                let grand = b.kids(k);
                self.node(b, grand.list(), depth + 1)
            };
            let node = &mut self.nodes[at];
            for d in 0..3 {
                node.lo[d][lane] = n.lo[d];
                node.hi[d][lane] = n.hi[d];
            }
            node.child[lane] = code;
        }
        at as u32
    }

    /// Appends a subtree built on its own (its root first), its indices moved past what is here;
    /// returns its root's index.
    fn join(&mut self, w: Wide) -> u32 {
        let (nodes, leaves) = (self.nodes.len() as u32, self.leaves.len() as u32);
        self.nodes.extend(w.nodes.into_iter().map(|mut n| {
            for c in &mut n.child {
                *c = match *c {
                    EMPTY => EMPTY,
                    c if c & LEAF_BIT != 0 => (c & !0x0fff_ffff) | ((c & 0x0fff_ffff) + leaves),
                    c => c + nodes,
                };
            }
            n
        }));
        self.leaves.extend(w.leaves);
        nodes
    }

    /// Adds a leaf of these triangles; more than four (a tree as deep as it may go) are a node of
    /// leaves, each as large as `n`.
    fn leaf(&mut self, b: &Bvh, tris: &[u32], n: &Node) -> u32 {
        if tris.len() > LEAF {
            let at = self.nodes.len();
            self.nodes.push(Node4 { lo: [[FAR; 4]; 3], hi: [[FAR; 4]; 3], child: [EMPTY; 4] });
            for (lane, some) in tris.chunks(tris.len().div_ceil(4)).enumerate() {
                let code = self.leaf(b, some, n);
                let node = &mut self.nodes[at];
                for d in 0..3 {
                    node.lo[d][lane] = n.lo[d];
                    node.hi[d][lane] = n.hi[d];
                }
                node.child[lane] = code;
            }
            return at as u32;
        }
        let mut leaf = Tri4::NONE;
        for (lane, &t) in tris.iter().enumerate() {
            leaf.put(lane, b.tris[t as usize], t);
        }
        self.leaves.push(leaf);
        LEAF_BIT | ((tris.len() as u32) << 28) | (self.leaves.len() - 1) as u32
    }

    /// The nearest triangle a ray from `o` along `d` meets before `tmax`, as [`Bvh::ray`].
    pub fn ray(&self, o: V3, d: V3, tmax: f32) -> Option<Hit> {
        if self.leaves.is_empty() {
            return None;
        }
        let inv = d.map(|x| if x.abs() > 1e-30 { 1. / x } else { 1e30_f32.copysign(x) });
        let oi: V3 = std::array::from_fn(|k| o[k] * inv[k]);
        let mut best: Option<Hit> = None;
        let mut limit = tmax;
        // Each level pushes at most three more than it pops, and there are at most 61 levels.
        let mut stack = [(0u32, 0f32); 192];
        let mut sp = 1;
        while sp > 0 {
            sp -= 1;
            let (i, near) = stack[sp];
            if near > limit {
                continue;
            }
            let node = &self.nodes[i as usize];
            let (mut t0, mut t1) = (four::all(0.), four::all(limit));
            for k in 0..3 {
                let (per, from) = (four::all(inv[k]), four::all(oi[k]));
                let (a, b) = (four::less(four::times(four::of(&node.lo[k]), per), from), four::less(four::times(four::of(&node.hi[k]), per), from));
                t0 = four::most(four::least(a, b), t0);
                t1 = four::least(four::most(a, b), t1);
            }
            let (in_box, t0) = (four::up_to(t0, t1), four::lanes(t0));
            // The children the ray reaches, nearest first.
            let mut hits = [(0u32, 0f32); 4];
            let mut n = 0;
            for l in 0..4 {
                if in_box >> l & 1 == 1 && node.child[l] != EMPTY {
                    let mut j = n;
                    while j > 0 && hits[j - 1].1 > t0[l] {
                        hits[j] = hits[j - 1];
                        j -= 1;
                    }
                    hits[j] = (node.child[l], t0[l]);
                    n += 1;
                }
            }
            // Leaves now, in order, so the limit shrinks before inner children are pushed.
            let mut inner = [(0u32, 0f32); 4];
            let mut m = 0;
            for &(c, near) in &hits[..n] {
                if near > limit {
                    break;
                }
                if c & LEAF_BIT != 0 {
                    let leaf = &self.leaves[(c & 0x0fff_ffff) as usize];
                    let [det, t, u, v] = leaf.meet(o, d);
                    // Most are missed: asked all at once, without a guess at each.
                    let mut on = 0u32;
                    for l in 0..4 {
                        on |= ((det[l].abs() >= 1e-14) as u32 & (u[l] >= 0.) as u32 & (v[l] >= 0.) as u32 & (u[l] + v[l] <= 1.) as u32 & (t[l] > 0.) as u32 & (t[l] < limit) as u32) << l;
                    }
                    while on != 0 {
                        let l = on.trailing_zeros() as usize;
                        on &= on - 1;
                        if t[l] < limit {
                            limit = t[l];
                            best = Some(Hit { t: t[l], tri: leaf.ids[l] });
                        }
                    }
                } else {
                    inner[m] = (c, near);
                    m += 1;
                }
            }
            // Farthest pushed first, so the nearest is walked first.
            for &e in inner[..m].iter().rev() {
                stack[sp] = e;
                sp += 1;
            }
        }
        best
    }

    /// The nearest triangle a ray meets before `tmax` that `sees` says yes to, with where on it:
    /// for a picture's rays, which pass what is cut out of a surface.
    #[inline]
    pub fn first(&self, o: V3, d: V3, tmax: f32, mut sees: impl FnMut(&Met) -> bool) -> Option<Met> {
        let mut best = None;
        self.walk(o, d, tmax, |m| {
            if sees(&m) {
                best = Some(m);
                m.t
            } else {
                f32::MAX
            }
        });
        best
    }

    /// Whether a ray gets from `o` to `tmax`: `lets` is asked about each triangle on the way, in no
    /// order, until it says no.
    #[inline]
    pub fn passes(&self, o: V3, d: V3, tmax: f32, mut lets: impl FnMut(&Met) -> bool) -> bool {
        let mut free = true;
        self.walk(o, d, tmax, |m| {
            free &= lets(&m);
            if free { f32::MAX } else { -1. }
        });
        free
    }

    /// Gives `met` each triangle a ray meets before its limit; what it answers lowers the limit,
    /// and one below 0 ends the walk.
    #[inline]
    fn walk(&self, o: V3, d: V3, tmax: f32, met: impl FnMut(Met) -> f32) {
        if !self.leaves.is_empty() {
            walk(|i| &self.nodes[i as usize], |i| &self.leaves[i as usize], 0, o, d, tmax, met);
        }
    }

    /// [`Wide::first`] in only that part of the tree which hangs under one of its nodes ([`Wide::under`]); 0 is all of it.
    #[inline]
    pub fn first_under(&self, from: u32, o: V3, d: V3, tmax: f32, mut sees: impl FnMut(&Met) -> bool) -> Option<Met> {
        let mut best = None;
        walk(|i| &self.nodes[i as usize], |i| &self.leaves[i as usize], from, o, d, tmax, |m| {
            if sees(&m) {
                best = Some(m);
                m.t
            } else {
                f32::MAX
            }
        });
        best
    }

    /// [`Wide::passes`] in only that part of the tree.
    #[inline]
    pub fn passes_under(&self, from: u32, o: V3, d: V3, tmax: f32, mut lets: impl FnMut(&Met) -> bool) -> bool {
        let mut free = true;
        walk(|i| &self.nodes[i as usize], |i| &self.leaves[i as usize], from, o, d, tmax, |m| {
            free &= lets(&m);
            if free { f32::MAX } else { -1. }
        });
        free
    }

    /// The nodes that hang under one, each with its box: together they hold all that it holds. None where a leaf hangs there too.
    pub fn under(&self, node: u32) -> Option<impl Iterator<Item = (u32, (V3, V3))> + '_> {
        let n = self.nodes.get(node as usize)?;
        let there = |l: &usize| n.child[*l] != EMPTY;
        (0..4).filter(there).all(|l| n.child[l] & LEAF_BIT == 0).then(|| (0..4).filter(there).map(|l| (n.child[l], (n.lo.map(|x| x[l]), n.hi.map(|x| x[l])))).collect::<Vec<_>>().into_iter())
    }

    pub fn bounds(&self) -> Option<(V3, V3)> {
        let n = self.nodes.first()?;
        let (mut lo, mut hi) = ([f32::MAX; 3], [f32::MIN; 3]);
        for l in (0..4).filter(|l| n.child[*l] != EMPTY) {
            for k in 0..3 {
                lo[k] = lo[k].min(n.lo[k][l]);
                hi[k] = hi[k].max(n.hi[k][l]);
            }
        }
        Some((lo, hi))
    }

    /// The nearest hit along each of up to [`FAN`] rays that leave `o` into the half-space above
    /// `up` (every `dirs[i]` has `dirs[i] . up > 0`), before `reach`; `f32::MAX` where none.
    ///
    /// For ambient occlusion: the triangles near `o` and above its plane are gathered with one
    /// walk of the tree, then every ray is tested against each of them together, lane by lane,
    /// instead of one walk a ray. `near` is scratch kept between calls. Where more than `most`
    /// triangles lie near, one walk a ray costs less: `None`, and the caller fires them one by one.
    pub fn fan(&self, o: V3, up: V3, dirs: &[V3], reach: f32, most: usize, near: &mut Vec<u32>) -> Option<[f32; FAN]> {
        assert!(dirs.len() <= FAN, "at most {FAN} rays a fan");
        let mut best = [f32::MAX; FAN];
        if self.leaves.is_empty() {
            return Some(best);
        }
        near.clear();
        let (lo, hi): (V3, V3) = (std::array::from_fn(|k| o[k] - reach), std::array::from_fn(|k| o[k] + reach));
        let above = |l: V3, h: V3| -> bool { (0..3).map(|k| (up[k] * (l[k] - o[k])).max(up[k] * (h[k] - o[k]))).sum::<f32>() > 0. };
        let mut stack = [0u32; 192];
        let mut sp = 1;
        while sp > 0 {
            sp -= 1;
            let node = &self.nodes[stack[sp] as usize];
            for l in 0..4 {
                let c = node.child[l];
                if c == EMPTY {
                    continue;
                }
                let (bl, bh): (V3, V3) = (std::array::from_fn(|k| node.lo[k][l]), std::array::from_fn(|k| node.hi[k][l]));
                if (0..3).any(|k| bl[k] > hi[k] || bh[k] < lo[k]) || !above(bl, bh) {
                    continue;
                }
                if c & LEAF_BIT != 0 {
                    let first = (c & 0x0fff_ffff) * 4;
                    near.extend(first..first + ((c >> 28) & 7));
                    if near.len() > most {
                        return None;
                    }
                } else {
                    stack[sp] = c;
                    sp += 1;
                }
            }
        }
        // The rays lane by lane; missing lanes stay zero and never hit (their determinant is 0).
        let mut d = [[0f32; FAN]; 3];
        for (i, r) in dirs.iter().enumerate() {
            for k in 0..3 {
                d[k][i] = r[k];
            }
        }
        for &i in near.iter() {
            let [a, e1, e2] = self.leaves[i as usize / 4].one(i as usize % 4);
            let s = sub(o, a);
            if dot(s, up) >= 0. && dot(sub(s, e1), up) >= 0. && dot(sub(s, e2), up) >= 0. {
                continue; // all three corners on or below the plane: no ray reaches it
            }
            let q = cross(s, e1);
            let tq = dot(e2, q);
            for l in 0..FAN {
                let p = [d[1][l] * e2[2] - d[2][l] * e2[1], d[2][l] * e2[0] - d[0][l] * e2[2], d[0][l] * e2[1] - d[1][l] * e2[0]];
                let det = e1[0] * p[0] + e1[1] * p[1] + e1[2] * p[2];
                let inv = 1. / det;
                let u = (s[0] * p[0] + s[1] * p[1] + s[2] * p[2]) * inv;
                let v = (d[0][l] * q[0] + d[1][l] * q[1] + d[2][l] * q[2]) * inv;
                let t = tq * inv;
                let hit = det.abs() >= 1e-14 && (0. ..=1.).contains(&u) && v >= 0. && u + v <= 1. && t > 0. && t < reach;
                best[l] = if hit { best[l].min(t) } else { best[l] };
            }
        }
        Some(best)
    }

    /// Bytes held.
    pub fn bytes(&self) -> usize {
        self.nodes.len() * std::mem::size_of::<Node4>() + self.leaves.len() * std::mem::size_of::<Tri4>()
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::report::tests::{cube, grid};

    #[test]
    fn rays_hit_the_nearest_face() {
        let m = cube([0.; 3], [1.; 3]).triangulate();
        let b = Bvh::of(&m);
        let h = b.ray([0.5, 0.5, -1.], [0., 0., 1.], 10.).unwrap();
        assert!((h.t - 1.).abs() < 1e-5);
        assert!(b.ray([0.5, 0.5, -1.], [0., 0., -1.], 10.).is_none());
        assert!(b.ray([0.5, 0.5, -1.], [0., 0., 1.], 0.5).is_none());
    }

    #[test]
    fn many_triangles_agree_with_brute_force() {
        let m = grid(40);
        let b = Bvh::of(&m);
        for i in 0..200 {
            let o = [(i % 37) as f32 + 0.3, (i % 23) as f32 + 0.6, 1.];
            let h = b.ray(o, [0.01, -0.02, -1.], 5.).unwrap();
            assert!((h.t - 1.).abs() < 1e-3);
            // Whether there is anything is the same question, asked faster.
            for (d, far) in [([0.01, -0.02, -1.], 5.), ([0.01, -0.02, -1.], 0.9), ([0.4, 0.1, 0.2], 50.), ([(i as f32).sin(), (i as f32).cos(), -0.1], 9.)] {
                assert_eq!(b.meets(o, d, far), b.ray(o, d, far).is_some(), "{o:?} {d:?} {far}");
            }
        }
        let (d, q, _) = b.nearest([10.2, 10.7, 0.5], 1.).unwrap();
        assert!((d - 0.5).abs() < 1e-5 && (q[0] - 10.2).abs() < 1e-5);
        assert!(b.nearest([10., 10., 3.], 1.).is_none());
    }

    #[test]
    fn a_tree_that_moved_finds_what_a_new_one_does() {
        let m = crate::report::tests::torus(1., 0.3, 48, 24).triangulate();
        let mut b = Bvh::of(&m);
        let at: Vec<[V3; 3]> = b.triangles().iter().map(|t| t.map(|p| [p[0] * 1.3 + p[2], p[1] - 0.4 * p[0] * p[0], p[2] * 0.7 + 2.])).collect();
        b.moved(|i| at[i]);
        let new = Bvh::new(at.clone());
        assert_eq!(b.bounds(), new.bounds());
        for i in 0..400 {
            let p = [(i % 17) as f32 * 0.2 - 1.6, (i % 23) as f32 * 0.15 - 1.7, 1.5 + (i % 11) as f32 * 0.1];
            assert_eq!(b.nearest(p, 0.5).map(|x| x.0), new.nearest(p, 0.5).map(|x| x.0));
            assert_eq!(b.ray(p, [0.2, 0.1, -1.], 9.).map(|h| h.t), new.ray(p, [0.2, 0.1, -1.], 9.).map(|h| h.t));
        }
        let mut none = Bvh::new(Vec::new());
        none.moved(|_| unreachable!());
        assert!(none.nearest([0.; 3], 1.).is_none());
    }

    #[test]
    fn the_wide_tree_finds_what_the_binary_one_does() {
        let m = crate::report::tests::torus(1., 0.3, 48, 24).triangulate();
        let (b, w) = (Bvh::of(&m), Bvh::of(&m).wide());
        let mut seed = 1u32;
        let mut r = || {
            seed = seed.wrapping_mul(1_664_525).wrapping_add(1_013_904_223);
            (seed >> 8) as f32 / (1u32 << 24) as f32 * 2. - 1.
        };
        let mut hits = 0;
        for _ in 0..4000 {
            let o = [r() * 1.5, r() * 1.5, r() * 0.5];
            let d = crate::math::unit([r(), r(), r()]);
            let (x, y) = (b.ray(o, d, 0.8), w.ray(o, d, 0.8));
            assert_eq!(x.is_some(), y.is_some(), "{o:?} {d:?}");
            if let (Some(x), Some(y)) = (x, y) {
                assert!((x.t - y.t).abs() < 1e-4);
                hits += 1;
            }
        }
        assert!(hits > 500, "{hits}");
        // What a picture's rays ask: the same nearest one, where on it, and what lies behind it.
        for _ in 0..4000 {
            let o = [r() * 1.5, r() * 1.5, r() * 0.5];
            let d = crate::math::unit([r(), r(), r()]);
            let (x, y) = (w.ray(o, d, 9.), w.first(o, d, 9., |_| true));
            assert_eq!(x.is_some(), y.is_some(), "{o:?} {d:?}");
            assert_eq!(w.passes(o, d, 9., |_| false), x.is_none());
            let Some(m) = y else { continue };
            assert!((x.unwrap().t - m.t).abs() < 1e-4);
            let [a, p, q] = b.triangles()[m.tri as usize];
            for k in 0..3 {
                assert!((a[k] + (p[k] - a[k]) * m.u + (q[k] - a[k]) * m.v - o[k] - d[k] * m.t).abs() < 1e-4);
            }
            let mut all = 0;
            assert!(w.passes(o, d, 9., |_| { all += 1; true }) && all >= 1);
            let next = w.first(o, d, 9., |n| n.tri != m.tri);
            assert!(next.is_none_or(|n| n.t >= m.t));
        }
        let one = Bvh::new(vec![[[0., 0., 0.], [1., 0., 0.], [0., 1., 0.]]]).wide();
        assert!(one.ray([0.2, 0.2, 1.], [0., 0., -1.], 2.).is_some());
        assert!(Bvh::new(vec![]).wide().ray([0.; 3], [0., 0., 1.], 1.).is_none());
        // A leaf of more than four, as a tree that may go no deeper ends in: every one is still met.
        let many: Vec<[V3; 3]> = (0..23).map(|i| [[0., 0., i as f32], [1., 0., i as f32], [0., 1., i as f32]]).collect();
        let node = Node { lo: [0.; 3], hi: [1., 1., 22.], first: 0, count: 23, right: 0 };
        let deep = Bvh { nodes: vec![node], order: (0..23).collect(), tris: many }.wide();
        let mut met = Vec::new();
        assert!(deep.passes([0.2, 0.2, -1.], [0., 0., 1.], 99., |m| { met.push(m.tri); true }));
        met.sort();
        assert_eq!(met, (0..23).collect::<Vec<_>>());
    }

    /// The walk `nearest` had before it went nearer half first: right halves first, the last met wins.
    fn nearest_before(b: &Bvh, p: V3, max: f32) -> Option<(f32, V3, u32)> {
        let mut best: Option<(f32, V3, u32)> = None;
        let mut limit2 = max * max;
        let mut stack = vec![0u32];
        while let Some(i) = stack.pop() {
            let node = b.nodes[i as usize];
            let d2: f32 = (0..3).map(|k| (node.lo[k] - p[k]).max(0.).max(p[k] - node.hi[k]).powi(2)).sum();
            if d2 > limit2 {
                continue;
            }
            if node.count > 0 {
                for &t in &b.order[node.first as usize..(node.first + node.count) as usize] {
                    let q = closest_on_tri(p, &b.tris[t as usize]);
                    let d = sub(q, p);
                    if dot(d, d) <= limit2 {
                        limit2 = dot(d, d);
                        best = Some((limit2.sqrt(), q, t));
                    }
                }
            } else {
                stack.push(node.first);
                stack.push(node.right);
            }
        }
        best
    }

    #[test]
    fn the_nearest_is_what_it_was() {
        // A torus, and a grid whose shared edges and corners make many exact ties.
        let m = crate::report::tests::torus(1., 0.3, 64, 32).triangulate();
        let mut tris: Vec<[V3; 3]> = m.corner_verts.as_chunks::<3>().0.iter().map(|t| t.map(|v| m.positions[v as usize])).collect();
        for i in 0..19u32 {
            for j in 0..19u32 {
                let at = |a: u32, b: u32| [a as f32 * 0.1 - 1., b as f32 * 0.1 - 1., -0.5];
                tris.push([at(i, j), at(i + 1, j), at(i + 1, j + 1)]);
                tris.push([at(i, j), at(i + 1, j + 1), at(i, j + 1)]);
            }
        }
        let b = Bvh::new(tris);
        let mut k = 0u32;
        for x in -12..=12 {
            for y in -12..=12 {
                for z in [-0.7f32, -0.5, -0.2, 0., 0.25] {
                    k += 1;
                    let p = [x as f32 * 0.1, y as f32 * 0.1, z];
                    for max in [0.05f32, 0.3, 5.] {
                        let (a, w) = (b.nearest(p, max), nearest_before(&b, p, max));
                        assert_eq!(a.map(|h| (h.0.to_bits(), h.1.map(f32::to_bits), h.2)), w.map(|h| (h.0.to_bits(), h.1.map(f32::to_bits), h.2)), "{p:?} {max}");
                    }
                }
            }
        }
        assert!(k > 3000);
        assert!(Bvh::new(vec![]).nearest([0.; 3], 1.).is_none());
    }

    #[test]
    fn the_wide_tree_is_the_same_on_threads() {
        // Over the size that builds its top on threads.
        let m = crate::report::tests::torus(1., 0.3, 400, 200).triangulate();
        assert!(m.faces() > WIDE_PASS);
        let b = Bvh::of(&m);
        let mut one = Wide { nodes: Vec::new(), leaves: Vec::new() };
        one.node(&b, b.kids(0).list(), WIDE_SPLIT_DEPTH);
        let many = b.wide();
        assert!(one.nodes == many.nodes && one.leaves == many.leaves, "{} and {} nodes", one.nodes.len(), many.nodes.len());
    }

    #[test]
    fn a_fan_matches_one_ray_at_a_time() {
        let m = crate::report::tests::torus(1., 0.3, 48, 24).triangulate();
        let w = Bvh::of(&m).wide();
        let mut near = Vec::new();
        let mut hits = 0;
        for (v, &p) in m.positions.iter().enumerate().step_by(7) {
            // The outward normal of a torus point: away from the ring's centre line.
            let ring = crate::math::mul(crate::math::unit([p[0], p[1], 0.]), 1.);
            let up = crate::math::unit(sub(p, ring));
            let o = crate::math::add(p, crate::math::mul(up, 4e-4));
            let dirs: Vec<V3> = (0..14)
                .map(|i| {
                    let a = i as f32 * 2.399 + v as f32;
                    crate::math::unit(crate::math::add(up, [a.cos() * 0.9, a.sin() * 0.9, (a * 0.7).cos() * 0.9]))
                })
                .filter(|d| dot(*d, up) > 0.05)
                .collect();
            let Some(fan) = w.fan(o, up, &dirs, 1.6, usize::MAX, &mut near) else { unreachable!() };
            assert!(w.fan(o, up, &dirs, 1.6, 0, &mut near).is_none() || near.is_empty());
            for (i, d) in dirs.iter().enumerate() {
                let one = w.ray(o, *d, 1.6).map_or(f32::MAX, |h| h.t);
                assert!((one - fan[i]).abs() < 1e-4 || (one == f32::MAX) == (fan[i] == f32::MAX) && one == fan[i], "{v} {i}: {one} vs {}", fan[i]);
                hits += (one < f32::MAX) as u32;
            }
        }
        assert!(hits > 60, "{hits}");
    }
}
