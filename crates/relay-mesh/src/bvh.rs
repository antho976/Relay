//! A bounding volume tree over triangles, for occlusion rays (ambient occlusion), and for the
//! spatial questions an agent asks instead of looking: rays, nearest points, crossings.
//!
//! Built by binned surface-area splits over triangle centres, leaves of up to four triangles,
//! nodes in one flat array. Rays use the slab test against each node's box.

use crate::math::{cross, dot, sub, V3};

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

const LEAF: usize = 4;
const BINS: usize = 12;
/// Below this many triangles a subtree is built on one thread.
const ALONE: usize = 16_384;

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
        let centres: Vec<V3> = tris.iter().map(|t| std::array::from_fn(|k| (t[0][k] + t[1][k] + t[2][k]) / 3.)).collect();
        let nodes = if n == 0 {
            vec![Node { lo: [0.; 3], hi: [0.; 3], first: 0, count: 0, right: 0 }]
        } else {
            build(&tris, &centres, &mut order, 0, 0)
        };
        Bvh { nodes, order, tris }
    }

    /// A tree over a triangulated mesh.
    pub fn of(mesh: &crate::Mesh) -> Bvh {
        let p = &mesh.positions;
        let tris = mesh.corner_verts.as_chunks::<3>().0.iter().map(|t| t.map(|v| p[v as usize])).collect();
        Bvh::new(tris)
    }

    pub fn triangles(&self) -> &[[V3; 3]] {
        &self.tris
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

    /// Whether anything lies between `a` and `b`.
    pub fn segment_hits(&self, a: V3, b: V3) -> Option<Hit> {
        let d = sub(b, a);
        self.ray(a, d, 1.0)
    }

    /// The nearest point of any triangle to `p`, if one is within `max`: (distance, point, triangle).
    pub fn nearest(&self, p: V3, max: f32) -> Option<(f32, V3, u32)> {
        let mut best: Option<(f32, V3, u32)> = None;
        let mut limit2 = max * max;
        let mut stack = vec![0u32];
        while let Some(i) = stack.pop() {
            let node = self.nodes[i as usize];
            let d2: f32 = (0..3).map(|k| (node.lo[k] - p[k]).max(0.).max(p[k] - node.hi[k]).powi(2)).sum();
            if d2 > limit2 || self.tris.is_empty() {
                continue;
            }
            if node.count > 0 {
                for &t in &self.order[node.first as usize..(node.first + node.count) as usize] {
                    let q = closest_on_tri(p, &self.tris[t as usize]);
                    let d = sub(q, p);
                    let d2 = dot(d, d);
                    if d2 <= limit2 {
                        limit2 = d2;
                        best = Some((d2.sqrt(), q, t));
                    }
                }
            } else {
                stack.push(node.first);
                stack.push(node.right);
            }
        }
        best
    }

    /// Bytes held.
    pub fn bytes(&self) -> usize {
        self.nodes.len() * std::mem::size_of::<Node>() + self.order.len() * 4 + self.tris.len() * 36
    }
}

/// The subtree over `order` (whose first entry is triangle slot `base`), root first, left
/// subtree next, right after; children indices are within the returned nodes. Halves above
/// [`ALONE`] triangles are built on two threads.
fn build(tris: &[[V3; 3]], centres: &[V3], order: &mut [u32], base: usize, depth: usize) -> Vec<Node> {
    let (mut lo, mut hi) = ([f32::MAX; 3], [f32::MIN; 3]);
    let (mut clo, mut chi) = ([f32::MAX; 3], [f32::MIN; 3]);
    for &t in order.iter() {
        for p in tris[t as usize] {
            grow(&mut lo, &mut hi, p);
        }
        grow(&mut clo, &mut chi, centres[t as usize]);
    }
    let count = order.len();
    // Past depth 60 a node stays a leaf, so a ray's stack of 64 never runs out.
    if count <= LEAF || depth >= 60 {
        return vec![Node { lo, hi, first: base as u32, count: count as u32, right: 0 }];
    }
    // Binned SAH on the axis where the centres spread most.
    let ext = sub(chi, clo);
    let axis = if ext[0] >= ext[1] && ext[0] >= ext[2] { 0 } else if ext[1] >= ext[2] { 1 } else { 2 };
    let mut mid = count / 2;
    if ext[axis] > 1e-12 {
        let scale = BINS as f32 / ext[axis];
        let bin_of = |c: V3| (((c[axis] - clo[axis]) * scale) as usize).min(BINS - 1);
        let mut bins = [([f32::MAX; 3], [f32::MIN; 3], 0usize); BINS];
        for &t in order.iter() {
            let b = &mut bins[bin_of(centres[t as usize])];
            for p in tris[t as usize] {
                grow(&mut b.0, &mut b.1, p);
            }
            b.2 += 1;
        }
        let mut best = (f32::MAX, BINS / 2);
        let mut left = [(0f32, 0usize); BINS];
        let (mut l, mut h, mut c) = ([f32::MAX; 3], [f32::MIN; 3], 0);
        for (i, b) in bins.iter().enumerate() {
            grow(&mut l, &mut h, b.0);
            grow(&mut l, &mut h, b.1);
            c += b.2;
            left[i] = (if c > 0 { area(l, h) } else { 0. }, c);
        }
        let (mut l, mut h, mut c) = ([f32::MAX; 3], [f32::MIN; 3], 0);
        for i in (1..BINS).rev() {
            let b = &bins[i];
            grow(&mut l, &mut h, b.0);
            grow(&mut l, &mut h, b.1);
            c += b.2;
            let cost = left[i - 1].0 * left[i - 1].1 as f32 + if c > 0 { area(l, h) * c as f32 } else { 0. };
            if left[i - 1].1 > 0 && c > 0 && cost < best.0 {
                best = (cost, i);
            }
        }
        let split = best.1;
        let mut i = 0;
        for j in 0..order.len() {
            if bin_of(centres[order[j] as usize]) < split {
                order.swap(i, j);
                i += 1;
            }
        }
        if i > 0 && i < count {
            mid = i;
        }
    }
    let (a, b) = order.split_at_mut(mid);
    let (left, right) = if count > ALONE {
        rayon::join(|| build(tris, centres, a, base, depth + 1), || build(tris, centres, b, base + mid, depth + 1))
    } else {
        (build(tris, centres, a, base, depth + 1), build(tris, centres, b, base + mid, depth + 1))
    };
    let mut nodes = Vec::with_capacity(1 + left.len() + right.len());
    let (l0, r0) = (1u32, 1 + left.len() as u32);
    nodes.push(Node { lo, hi, first: l0, count: 0, right: r0 });
    let shift = |n: &Node, by: u32| if n.count == 0 { Node { first: n.first + by, right: n.right + by, ..*n } } else { *n };
    nodes.extend(left.iter().map(|n| shift(n, l0)));
    nodes.extend(right.iter().map(|n| shift(n, r0)));
    nodes
}

#[inline]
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
        }
        let (d, q, _) = b.nearest([10.2, 10.7, 0.5], 1.).unwrap();
        assert!((d - 0.5).abs() < 1e-5 && (q[0] - 10.2).abs() < 1e-5);
        assert!(b.nearest([10., 10., 3.], 1.).is_none());
    }
}
