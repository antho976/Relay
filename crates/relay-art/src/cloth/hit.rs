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
    /// Whether a place is in it by all of it, made when it is first asked: see [`Wall::look`].
    whole: std::sync::OnceLock<relay_mesh::Winding>,
    /// All of it, when what is looked for the nearest of is only the part in reach.
    all: Option<Vec<[V3; 3]>>,
    /// Where the body it is ends open, as at a neck with no head on it: the edges there.
    pub ends: Vec<Vec<V>>,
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

/// Whether a solid has an inside: closed, but for a tenth of its edges at most.
pub fn shut(m: &Mesh) -> bool {
    let m = m.weld(1e-6).triangulate();
    let mut edge: std::collections::HashMap<[u32; 2], u32> = std::collections::HashMap::with_capacity(m.faces() * 3 / 2);
    for t in m.tris() { for k in 0..3 { let (a, b) = (t[k], t[(k + 1) % 3]); *edge.entry([a.min(b), a.max(b)]).or_default() += 1 } }
    edge.values().filter(|n| **n == 1).count() * 10 < edge.len()
}

impl Wall {
    pub fn new(m: &Mesh) -> Wall {
        let m = m.weld(1e-6).triangulate();
        let tris: Vec<[u32; 3]> = m.tris().collect();
        let face: Vec<V3> = (0..tris.len()).map(|f| m.face_normal(f)).collect();
        let mut corner = vec![[0f32; 3]; m.vertices()];
        let mut edge: std::collections::HashMap<[u32; 2], (V3, u32)> = std::collections::HashMap::with_capacity(tris.len() * 3 / 2);
        // A sliver that a skin wrapped round a crease left facing in, against the faces round it, has
        // no say in which side is out: else a point by it is told it is inside when it is not.
        let thin: Vec<bool> = tris.iter().map(|t| {
            use relay_mesh::math::{cross, dot, len, sub};
            let [a, b, c] = t.map(|v| m.positions[v as usize]);
            let long = [sub(b, a), sub(c, b), sub(a, c)].iter().map(|e| dot(*e, *e)).fold(0f32, f32::max);
            len(cross(sub(b, a), sub(c, a))) < long * 0.02
        }).collect();
        let mut round = vec![[0f32; 3]; m.vertices()];
        for ((t, n), thin) in tris.iter().zip(&face).zip(&thin) {
            if !*thin {
                t.iter().for_each(|v| round[*v as usize] = relay_mesh::math::add(round[*v as usize], *n));
            }
        }
        // Clearly against them: along a smooth handle all its faces are slivers and those round them its ends, square to them.
        let sliver: Vec<bool> = tris.iter().zip(&face).zip(&thin).map(|((t, n), thin)| {
            let by = t.iter().fold([0.; 3], |s, v| relay_mesh::math::add(s, round[*v as usize]));
            *thin && relay_mesh::math::dot(*n, by) < -0.1 * relay_mesh::math::len(by)
        }).collect();
        for ((t, n), thin) in tris.iter().zip(&face).zip(&sliver) {
            for k in 0..3 {
                let [a, b, c] = [t[k], t[(k + 1) % 3], t[(k + 2) % 3]];
                let (p, q, r) = (m.positions[a as usize], m.positions[b as usize], m.positions[c as usize]);
                use relay_mesh::math::{add, dot, mul, sub, unit};
                let turn = if *thin { 0. } else { dot(unit(sub(q, p)), unit(sub(r, p))).clamp(-1., 1.).acos() };
                corner[a as usize] = add(corner[a as usize], mul(*n, turn));
                let e = edge.entry([a.min(b), a.max(b)]).or_insert(([0.; 3], 0));
                *e = (if *thin { e.0 } else { add(e.0, *n) }, e.1 + 1);
            }
        }
        // Closed but for slivers: a body with a pinhole still has an inside.
        let open = edge.values().filter(|e| e.1 == 1).count();
        let or = |v: V3, n: V3| if relay_mesh::math::dot(v, v) > 1e-20 { relay_mesh::math::unit(v) } else { n };
        let normals = tris.iter().zip(&face).zip(&sliver).map(|((t, n), thin)| {
            let up = |a: u32| or(corner[a as usize], *n);
            // A sliver goes by the corners round it.
            let n = if *thin { or(t.iter().fold([0.; 3], |s, v| relay_mesh::math::add(s, round[*v as usize])), *n) } else { *n };
            let of = |a: u32, b: u32| or(edge[&[a.min(b), a.max(b)]].0, n);
            [n, of(t[0], t[1]), of(t[1], t[2]), of(t[2], t[0]), up(t[0]), up(t[1]), up(t[2])]
        }).collect();
        Wall { tree: Bvh::of(&m), normals, closed: open * 10 < edge.len(), whole: Default::default(), all: None, ends: Vec::new() }
    }

    /// The part `near` of `m` that is in reach. What has an inside still has it, though its far side is left out.
    pub fn part(near: &Mesh, m: &Mesh) -> Wall {
        let mut w = Wall::new(near);
        w.closed = shut(m);
        if w.closed { let t = m.weld(1e-6).triangulate(); w.all = Some(t.tris().map(|t2| t2.map(|v| t.positions[v as usize])).collect()) }
        w
    }

    /// The corners of its triangles.
    pub fn points(&self) -> impl Iterator<Item = V> + '_ {
        self.tree.triangles().iter().flatten().map(|p| wide(*p))
    }

    pub fn bounds(&self) -> (V3, V3) {
        self.tree.bounds()
    }

    /// What a line from `p` meets first: how far on, and the face's normal there.
    pub fn ray(&self, p: V, d: V, max: f64) -> Option<(f64, V)> {
        self.tree.ray(narrow(p), narrow(d), max as f32).map(|h| (h.t as f64, wide(self.normals[h.tri as usize][0])))
    }

    /// Whether any of it stands between two places.
    pub fn between(&self, a: V, b: V) -> bool { self.tree.segment_hits(narrow(a), narrow(b)).is_some() }

    /// The nearest place to `p`: how far, below zero inside, where, and the way out from there.
    pub fn look(&self, p: V, max: f32) -> Option<(f64, V, V)> {
        let (_, q, t) = self.tree.nearest(narrow(p), max)?;
        let q = wide(q);
        let d = sub(p, q);
        let l = len(d);
        let n = wide(self.normals[t as usize][self.feature(narrow(q), t as usize)]);
        // By the nearest face alone a place beside a hole, as in the skin left out under armour, may be told
        // it is deep inside where there is only air: that far in, all of it must go round the place.
        let inside = self.closed && dot(d, n) < 0. && (l < 0.02 || crate::threads::once(&self.whole, || relay_mesh::Winding::new(self.all.clone().unwrap_or_else(|| self.tree.triangles().to_vec()))).inside(narrow(p)));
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
