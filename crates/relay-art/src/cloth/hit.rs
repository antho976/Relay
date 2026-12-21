//! What cloth lies on: closed bodies and open sheets it may not go through. A point asks for the
//! nearest place once, then goes by that place's plane until it has moved enough for another to
//! be nearer, so a point at rest costs a few multiplications a step.

use super::solve::*;
use relay_mesh::bvh::Bvh;
use relay_mesh::math::V3;
use relay_mesh::Mesh;

/// How far a point near a surface moves before it asks again, in metres.
const NEAR: f64 = 0.0012;
/// Past this nothing is looked for.
const FAR: f32 = 0.25;

pub struct Wall {
    tree: Bvh,
    /// A triangle's face normal, then those of its edges ab, bc, ca and its corners a, b, c: which
    /// side a point is on is told by the feature nearest it.
    normals: Vec<[V3; 7]>,
    /// Open sheets have no inside: a point stays on the side it is on.
    pub closed: bool,
}

/// What a point knows of a wall.
#[derive(Clone, Copy)]
pub struct Near {
    at: V,
    /// How far from `at` this holds.
    good: f64,
    plane: Option<(V, V)>,
    /// How far the wall was then, so the next look need go no further than that and the way since.
    far: f32,
}

impl Near {
    pub const NEW: Near = Near { at: [0.; 3], good: -1., plane: None, far: FAR };

    /// The way out of what it touches, when it was near something last time it asked.
    pub fn way(&self) -> Option<V> {
        self.plane.map(|p| p.1)
    }
}

impl Wall {
    pub fn new(m: &Mesh) -> Wall {
        let m = m.weld(1e-6).triangulate();
        let tris: Vec<[u32; 3]> = m.tris().collect();
        let face: Vec<V3> = (0..tris.len()).map(|f| m.face_normal(f)).collect();
        let mut corner = vec![[0f32; 3]; m.vertices()];
        let mut edge: std::collections::HashMap<[u32; 2], (V3, u32)> = std::collections::HashMap::with_capacity(tris.len() * 3 / 2);
        for (t, n) in tris.iter().zip(&face) {
            for k in 0..3 {
                let [a, b, c] = [t[k], t[(k + 1) % 3], t[(k + 2) % 3]];
                let (p, q, r) = (m.positions[a as usize], m.positions[b as usize], m.positions[c as usize]);
                use relay_mesh::math::{add, dot, mul, sub, unit};
                let turn = dot(unit(sub(q, p)), unit(sub(r, p))).clamp(-1., 1.).acos();
                corner[a as usize] = add(corner[a as usize], mul(*n, turn));
                let e = edge.entry([a.min(b), a.max(b)]).or_insert(([0.; 3], 0));
                *e = (add(e.0, *n), e.1 + 1);
            }
        }
        // Closed but for slivers: a body with a pinhole still has an inside.
        let open = edge.values().filter(|e| e.1 == 1).count();
        let of = |a: u32, b: u32| relay_mesh::math::unit(edge[&[a.min(b), a.max(b)]].0);
        let up = |a: u32| relay_mesh::math::unit(corner[a as usize]);
        let normals = tris.iter().zip(&face).map(|(t, n)| [*n, of(t[0], t[1]), of(t[1], t[2]), of(t[2], t[0]), up(t[0]), up(t[1]), up(t[2])]).collect();
        Wall { tree: Bvh::of(&m), normals, closed: open * 10 < edge.len() }
    }

    pub fn bounds(&self) -> (V3, V3) {
        self.tree.bounds()
    }

    /// The nearest place to `p`: how far, below zero inside, where, and the way out from there.
    pub fn look(&self, p: V, max: f32) -> Option<(f64, V, V)> {
        let (_, q, t) = self.tree.nearest(narrow(p), max)?;
        let q = wide(q);
        let d = sub(p, q);
        let l = len(d);
        let n = wide(self.normals[t as usize][self.feature(narrow(q), t as usize)]);
        let inside = self.closed && dot(d, n) < 0.;
        let way = if l > 1e-6 { mul(d, if inside { -1. } else { 1. } / l) } else { n };
        Some((if inside { -l } else { l }, q, way))
    }

    /// Which of a triangle's normals tells the side at `q` on it.
    fn feature(&self, q: V3, t: usize) -> usize {
        use relay_mesh::math::{cross, len, sub};
        let [a, b, c] = self.tree.triangles()[t];
        let whole = len(cross(sub(b, a), sub(c, a))).max(1e-20);
        let part = [len(cross(sub(b, q), sub(c, q))), len(cross(sub(c, q), sub(a, q))), len(cross(sub(a, q), sub(b, q)))].map(|x| x / whole);
        let off: Vec<bool> = part.iter().map(|x| *x < 1e-4).collect();
        match (off[0], off[1], off[2]) {
            (false, true, true) => 4,
            (true, false, true) => 5,
            (true, true, false) => 6,
            (false, false, true) => 1,
            (true, false, false) => 2,
            (false, true, false) => 3,
            _ => 0,
        }
    }

    /// How deep `p` is in the wall's skin `gap` thick, and the way out; none when it is clear of it.
    #[inline]
    pub fn touch(&self, p: V, near: &mut Near, gap: f64) -> Option<(f64, V)> {
        let m = sub(p, near.at);
        if dot(m, m) > near.good * near.good || near.good < 0. {
            let most = if near.good < 0. { FAR } else { (near.far + len(m) as f32 * 1.001 + 1e-5).min(FAR) };
            *near = match self.look(p, most) {
                None => Near { at: p, good: FAR as f64 - gap - NEAR, plane: None, far: FAR },
                Some((d, ..)) if d > gap + 2. * NEAR => Near { at: p, good: d - gap - NEAR, plane: None, far: d as f32 },
                Some((d, q, n)) => Near { at: p, good: NEAR, plane: Some((q, n)), far: d.abs() as f32 },
            };
        }
        let (q, n) = near.plane?;
        let deep = gap - dot(sub(p, q), n);
        (deep > 0.).then_some((deep, n))
    }
}
