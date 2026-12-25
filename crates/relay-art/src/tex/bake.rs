//! What a picture has to know of the model before it is painted: which face each pixel is on,
//! which way a detailed model faces there, and what rays find round it (shade, edges, corners).

use super::field::{Field, Probes, Small};
use super::uv::Layout;
use rayon::prelude::*;
use relay_mesh::bvh::{Bvh, Wide};
use relay_mesh::math::{add, cross, dot, len, mul, sub, unit, V3};
use relay_mesh::{Data, Mesh};
use std::sync::Arc;

pub const NONE: u32 = u32::MAX;
/// The face layer that says which lame of its part a face is of: none of them is the same thing as the one it lies on.
pub const LEAF: &str = "leaf";
type V2 = [f32; 2];

/// A light mesh with its places in the picture, and what a normal map is read by.
pub struct Model<'a> {
    pub mesh: &'a Mesh,
    pub layout: &'a Layout,
    pub tangent: &'a [[f32; 4]],
    /// Each point's direction with all its faces in it: rays sent along these leave no gap at an edge.
    out: Vec<V3>,
    /// The mesh's layers a pixel reads, found once: looked up by name, they cost a search a ray.
    normal: Option<&'a [V3]>,
    part: Option<&'a [u32]>,
    leaf: Option<&'a [u32]>,
    mat: Option<&'a [u32]>,
}

/// Tangents to the byte as every engine makes them (MikkTSpace), for UVs with v up.
pub fn tangents(m: &Mesh, uv: &[V2]) -> Vec<[f32; 4]> {
    struct G<'a>(&'a Mesh, &'a [V3], &'a [V2], Vec<[f32; 4]>);
    impl bevy_mikktspace::Geometry for G<'_> {
        fn num_faces(&self) -> usize { self.0.faces() }
        fn num_vertices_of_face(&self, _: usize) -> usize { 3 }
        fn position(&self, f: usize, k: usize) -> [f32; 3] { self.0.positions[self.0.corner_verts[f * 3 + k] as usize] }
        fn normal(&self, f: usize, k: usize) -> [f32; 3] { self.1[f * 3 + k] }
        fn tex_coord(&self, f: usize, k: usize) -> [f32; 2] { self.2[f * 3 + k] }
        fn set_tangent(&mut self, t: Option<bevy_mikktspace::TangentSpace>, f: usize, k: usize) {
            self.3[f * 3 + k] = t.map_or([1., 0., 0., 1.], |t| t.tangent_encoded());
        }
    }
    let own: Vec<V3>;
    let n = match m.v3s("normal") {
        Some(n) => n,
        None => { own = (0..m.corners()).map(|c| m.face_normal(c / 3)).collect(); &own }
    };
    let mut g = G(m, n, uv, vec![[1., 0., 0., 1.]; m.corners()]);
    let _ = bevy_mikktspace::generate_tangents(&mut g);
    g.3
}

/// Where a pixel is on its face: the shares of its three corners, past them outside it.
#[inline]
fn shares(uv: &[V2], face: u32, side: f32, x: f32, y: f32) -> V3 {
    let f = face as usize * 3;
    let [a, b, c] = [uv[f], uv[f + 1], uv[f + 2]].map(|u| [u[0] * side, (1. - u[1]) * side]);
    let d = (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]);
    if d.abs() < 1e-12 {
        return [1., 0., 0.];
    }
    let v = ((x - a[0]) * (c[1] - a[1]) - (y - a[1]) * (c[0] - a[0])) / d;
    let w = ((b[0] - a[0]) * (y - a[1]) - (b[1] - a[1]) * (x - a[0])) / d;
    [1. - v - w, v, w]
}

/// The shares of the place on the face that is nearest to a pixel. (Those of a pixel beside a face as thin as a hair are
/// large; cut off at 0 they would be a place far along it.)
fn nearest(uv: &[V2], face: u32, side: f32, x: f32, y: f32) -> V3 {
    let s = shares(uv, face, side, x, y);
    if s.iter().all(|x| *x >= 0.) { return s }
    let f = face as usize * 3;
    let p = [uv[f], uv[f + 1], uv[f + 2]].map(|u| [u[0] * side, (1. - u[1]) * side]);
    let mut best = (f32::MAX, [1., 0., 0.]);
    for k in 0..3 {
        let j = (k + 1) % 3;
        let (e, g) = ([p[j][0] - p[k][0], p[j][1] - p[k][1]], [x - p[k][0], y - p[k][1]]);
        let t = ((e[0] * g[0] + e[1] * g[1]) / (e[0] * e[0] + e[1] * e[1]).max(1e-20)).clamp(0., 1.);
        let far = (e[0] * t - g[0]).powi(2) + (e[1] * t - g[1]).powi(2);
        if far < best.0 {
            let mut s = [0.; 3];
            (s[k], s[j]) = (1. - t, t);
            best = (far, s);
        }
    }
    best.1
}

/// Shares cut off at 0, and one again on the whole.
fn held(s: V3) -> V3 {
    let s = s.map(|x| x.max(0.));
    let l = s[0] + s[1] + s[2];
    s.map(|x| x / l)
}

/// Which face each pixel of a square is on, `ring` pixels past its pieces' edges too, and how
/// many pixels more than one face lies on.
pub fn raster(layout: &Layout, side: usize, ring: usize) -> (Vec<u32>, usize) {
    const BAND: usize = 32;
    let n = side as f32;
    let corner = |f: usize| [0, 1, 2].map(|k| { let u = layout.uv[f * 3 + k]; [u[0] * n, (1. - u[1]) * n] });
    let mut bands: Vec<Vec<u32>> = vec![Vec::new(); side.div_ceil(BAND)];
    for f in (0..layout.piece.len()).filter(|f| layout.piece[*f] != NONE) {
        let p = corner(f);
        let (lo, hi) = (p[0][1].min(p[1][1]).min(p[2][1]), p[0][1].max(p[1][1]).max(p[2][1]));
        if hi <= 0. || lo >= n {
            continue;
        }
        for b in &mut bands[lo.max(0.) as usize / BAND..=(hi as usize).min(side - 1) / BAND] {
            b.push(f as u32);
        }
    }
    let mut out = vec![NONE; side * side];
    let twice: usize = out.par_chunks_mut(BAND * side).zip(&bands).enumerate().map(|(b, (rows, faces))| {
        let mut twice = 0;
        for &f in faces {
            let p = corner(f as usize);
            let (lo, hi) = (p[0][1].min(p[1][1]).min(p[2][1]), p[0][1].max(p[1][1]).max(p[2][1]));
            let first = ((lo - 0.5).ceil().max(0.) as usize).max(b * BAND);
            let last = ((hi - 0.5).ceil().max(0.) as usize).min(b * BAND + rows.len() / side);
            for y in first..last {
                let at = y as f32 + 0.5;
                let (mut left, mut right) = (f32::MAX, f32::MIN);
                for k in 0..3 {
                    // Either face of an edge works it out the same way, so no pixel falls between them.
                    let (a, b) = (p[k], p[(k + 1) % 3]);
                    let (a, b) = if (a[1], a[0]) <= (b[1], b[0]) { (a, b) } else { (b, a) };
                    if a[1] <= at && at < b[1] {
                        let x = a[0] + (at - a[1]) * ((b[0] - a[0]) / (b[1] - a[1]));
                        (left, right) = (left.min(x), right.max(x));
                    }
                }
                let (from, to) = ((left - 0.5).ceil().max(0.) as usize, ((right - 0.5).ceil().max(0.) as usize).min(side));
                if from < to {
                    for p in &mut rows[(y - b * BAND) * side + from..(y - b * BAND) * side + to] {
                        twice += usize::from(*p != NONE);
                        *p = f;
                    }
                }
            }
        }
        twice
    }).sum();
    for _ in 0..ring {
        let had = out.clone();
        out.par_chunks_mut(side).enumerate().for_each(|(y, row)| {
            for (x, p) in row.iter_mut().enumerate() {
                if *p != NONE {
                    continue;
                }
                'near: for dy in [0i32, -1, 1] {
                    for dx in [0i32, -1, 1] {
                        let (i, j) = (x as i32 + dx, y as i32 + dy);
                        if i >= 0 && j >= 0 && (i as usize) < side && (j as usize) < side && had[j as usize * side + i as usize] != NONE {
                            *p = had[j as usize * side + i as usize];
                            break 'near;
                        }
                    }
                }
            }
        });
    }
    (out, twice)
}

/// A place of the surface.
#[derive(Clone, Copy, Default)]
pub struct Spot {
    pub p: V3,
    pub n: V3,
    pub flat: V2,
    pub part: u32,
    pub leaf: u32,
    pub mat: u32,
}

impl<'a> Model<'a> {
    pub fn new(mesh: &'a Mesh, layout: &'a Layout, tangent: &'a [[f32; 4]]) -> Model<'a> {
        let mut out = vec![[0f32; 3]; mesh.vertices()];
        for f in 0..mesh.faces() {
            let v = mesh.face_verts(f);
            let n = mesh.face_normal(f);
            for k in 0..3 {
                // By its angle there, so a face cut in two counts once.
                let (a, b, c) = (mesh.positions[v[k] as usize], mesh.positions[v[(k + 1) % 3] as usize], mesh.positions[v[(k + 2) % 3] as usize]);
                let w = dot(unit(sub(b, a)), unit(sub(c, a))).clamp(-1., 1.).acos();
                out[v[k] as usize] = add(out[v[k] as usize], mul(n, w));
            }
        }
        out.iter_mut().for_each(|n| *n = unit(*n));
        Model { mesh, layout, tangent, out, normal: mesh.v3s("normal"), part: mesh.u32s("part"), leaf: mesh.u32s(LEAF), mat: mesh.u32s("mat") }
    }

    /// The surface under the pixel at `x`, `y` of a square `side` wide. `on`: never past its face's edge.
    pub fn spot(&self, face: u32, side: usize, x: f32, y: f32, on: bool) -> (Spot, V3) {
        let h = nearest(&self.layout.uv, face, side as f32, x, y);
        // On its very edge a ray could as well meet the wall below it: a hair further in it is this face's own. Past the
        // edge the surface goes on as it was, but no further than three times the face.
        let s = if on { if h.contains(&0.) { h.map(|x| x * (1. - 2e-4) + 2e-4 / 3.) } else { h } } else {
            let s = shares(&self.layout.uv, face, side as f32, x, y);
            let t = (3. / (0..3).map(|k| (s[k] - h[k]).abs()).fold(0., f32::max).max(1e-12)).min(1.);
            std::array::from_fn(|k| h[k] + (s[k] - h[k]) * t)
        };
        let f = face as usize;
        let m = self.mesh;
        let v = m.face_verts(f);
        let blend = |a: V3, b: V3, c: V3| -> V3 { std::array::from_fn(|k| a[k] * s[0] + b[k] * s[1] + c[k] * s[2]) };
        let p = blend(m.positions[v[0] as usize], m.positions[v[1] as usize], m.positions[v[2] as usize]);
        let n = self.normal.map_or_else(|| m.face_normal(f), |n| std::array::from_fn(|k| n[f * 3][k] * h[0] + n[f * 3 + 1][k] * h[1] + n[f * 3 + 2][k] * h[2]));
        let fl = &self.layout.flat;
        let flat = std::array::from_fn(|k| fl[f * 3][k] * s[0] + fl[f * 3 + 1][k] * s[1] + fl[f * 3 + 2][k] * s[2]);
        let out = std::array::from_fn(|k| self.out[v[0] as usize][k] * h[0] + self.out[v[1] as usize][k] * h[1] + self.out[v[2] as usize][k] * h[2]);
        (Spot { p, n: unit(n), flat, part: self.part.map_or(0, |p| p[f]), leaf: self.leaf.map_or(0, |p| p[f]), mat: self.mat.map_or(0, |p| p[f]) }, unit(out))
    }

    /// The points of the face under a pixel, and its share of each.
    pub fn points(&self, face: u32, side: usize, x: f32, y: f32) -> ([u32; 3], V3) {
        let v = self.mesh.face_verts(face as usize);
        ([v[0], v[1], v[2]], nearest(&self.layout.uv, face, side as f32, x, y))
    }

    /// The three ways a normal map is read by at a pixel, as an engine has them: none made one long.
    pub fn frame(&self, face: u32, side: usize, x: f32, y: f32) -> [V3; 3] {
        let s = nearest(&self.layout.uv, face, side as f32, x, y);
        let f = face as usize * 3;
        let normal = self.normal;
        let own = |c: usize| normal.map_or_else(|| self.mesh.face_normal(face as usize), |n| n[c]);
        let (a, b, c) = (own(f), own(f + 1), own(f + 2));
        let n: V3 = std::array::from_fn(|k| a[k] * s[0] + b[k] * s[1] + c[k] * s[2]);
        let t: V3 = std::array::from_fn(|k| self.tangent[f][k] * s[0] + self.tangent[f + 1][k] * s[1] + self.tangent[f + 2][k] * s[2]);
        [t, mul(cross(n, t), self.tangent[f][3]), n]
    }
}

/// A direction as a normal map holds it: along the tangent, up the picture, and out.
pub fn into_frame([t, b, n]: [V3; 3], way: V3) -> V3 {
    let (r0, r1, r2) = (cross(b, n), cross(n, t), cross(t, b));
    let sign = if dot(t, r0) < 0. { -1. } else { 1. };
    let v = unit([dot(way, r0) * sign, dot(way, r1) * sign, dot(way, r2) * sign]);
    if len(v) > 0.5 { v } else { [0., 0., 1.] }
}

// ------------------------------------------------------------------ a detailed model

struct Tree {
    wide: Wide,
    face: Vec<u32>,
    /// Which way each of its triangles faces.
    way: Vec<V3>,
    /// It is cloth in folds: a ray may meet the back or the next fold of it before the one it is for.
    folds: bool,
}

impl Tree {
    fn of(m: &Mesh, face: Vec<u32>) -> Tree {
        let tris = face.iter().map(|f| { let v = m.face_verts(*f as usize); [0, 1, 2].map(|k| m.positions[v[k] as usize]) }).collect();
        let way = face.iter().map(|f| m.face_normal(*f as usize)).collect();
        let folds = m.f32s(super::sewn::SEWN).is_some_and(|s| face.first().is_some_and(|f| s[*f as usize] >= super::sewn::SHEET));
        Tree { wide: Bvh::new(tris).wide(), face, way, folds }
    }

    /// How far down a ray it is met, and by which of its triangles: first of all, or of cloth what faces the ray and lies nearest to `at` along it.
    fn met(&self, from: V3, way: V3, at: f32) -> Option<(f32, u32)> {
        if !self.folds { return self.wide.ray(from, way, at * 2.).map(|h| (h.t, h.tri)) }
        self.closest(from, way, at)
    }

    /// [`Tree::closest`], by its face.
    fn nearest(&self, from: V3, way: V3, at: f32) -> Option<(f32, u32)> { self.closest(from, way, at).map(|h| (h.0, self.face[h.1 as usize])) }

    /// Of all that faces a ray, what it meets nearest to `at` along it.
    fn closest(&self, from: V3, way: V3, at: f32) -> Option<(f32, u32)> {
        let (mut gone, mut best) = (0., None::<(f32, u32)>);
        for _ in 0..8 {
            let Some(h) = self.wide.ray(add(from, mul(way, gone)), way, at * 2. - gone) else { break };
            let t = gone + h.t;
            if dot(self.way[h.tri as usize], way) < -0.17 && best.is_none_or(|b| (t - at).abs() < (b.0 - at).abs()) { best = Some((t, h.tri)) }
            if t >= at { break }
            gone = t + 2e-5;
        }
        best
    }
}

/// The parts of a mesh, and each lame of one that has lames, with a tree of its own.
struct Kin {
    trees: Vec<Tree>,
    /// By part and lame, which tree.
    at: Vec<u32>,
    leaves: u32,
}

impl Kin {
    /// Of the parts numbered less than `below`.
    fn of(m: &Mesh, below: u32) -> Kin {
        let (part, leaf) = (m.u32s("part"), m.u32s(LEAF));
        let leaves = leaf.and_then(|l| l.iter().max()).map_or(1, |x| x + 1);
        let mut all: std::collections::BTreeMap<u32, Vec<u32>> = std::collections::BTreeMap::new();
        for f in 0..m.faces() {
            let p = part.map_or(0, |p| p[f]);
            if p < below { all.entry(p * leaves + leaf.map_or(0, |l| l[f])).or_default().push(f as u32) }
        }
        let mut at = vec![NONE; all.last_key_value().map_or(0, |x| *x.0 as usize + 1)];
        all.keys().enumerate().for_each(|(i, k)| at[*k as usize] = i as u32);
        Kin { trees: all.into_values().collect::<Vec<_>>().into_par_iter().map(|f| Tree::of(m, f)).collect(), at, leaves }
    }

    fn get(&self, s: &Spot) -> Option<&Tree> {
        if s.leaf >= self.leaves { return None }
        self.trees.get(*self.at.get((s.part * self.leaves + s.leaf) as usize)? as usize)
    }
}

/// A detailed model over the light one: the same parts with their bevels, and more laid on them.
pub struct High {
    pub mesh: Mesh,
    parts: Kin,
    more: Option<Tree>,
    /// The light mesh's own, to tell where one sheet of a part hangs over another.
    light: Kin,
    /// How far out of the light surface rays start, and how far in they go.
    pub cage: f32,
    /// Its layers a hit reads, found once.
    normal: Option<Arc<Vec<V3>>>,
    part: Option<Arc<Vec<u32>>>,
    leaf: Option<Arc<Vec<u32>>>,
    mat: Option<Arc<Vec<u32>>>,
}

impl High {
    /// Parts from `own` on are laid over whatever they touch.
    pub fn new(mesh: Mesh, own: u32, low: &Mesh, cage: Option<f32>) -> High {
        let part = mesh.u32s("part").map(<[u32]>::to_vec).unwrap_or_else(|| vec![0; mesh.faces()]);
        let (lo, hi) = low.bounds().unwrap_or_default();
        let most = len(sub(hi, lo)) * 0.1;
        let cage = cage.unwrap_or_else(|| {
            // As far as any of it lies from the light mesh, and a little more.
            let tree = Bvh::of(low);
            let every = (mesh.vertices() / 6000).max(1);
            let far = (0..mesh.vertices()).into_par_iter().step_by(every).filter_map(|v| tree.nearest(mesh.positions[v], most).map(|h| h.0)).reduce(|| 0., f32::max);
            far * 1.25 + most * 0.005
        });
        let more = part.iter().any(|p| *p >= own).then(|| Tree::of(&mesh, (0..mesh.faces() as u32).filter(|f| part[*f as usize] >= own).collect()));
        let v3 = |n: &str| match mesh.layer(n).map(|l| &l.data) { Some(Data::V3(v)) => Some(v.clone()), _ => None };
        let u32s = |n: &str| match mesh.layer(n).map(|l| &l.data) { Some(Data::U32(v)) => Some(v.clone()), _ => None };
        let (normal, part, leaf, mat) = (v3("normal"), u32s("part"), u32s(LEAF), u32s("mat"));
        High { parts: Kin::of(&mesh, own), light: Kin::of(low, own), more, mesh, cage, normal, part, leaf, mat }
    }

    /// What it holds: its mesh, and for each face a triangle, its way, its name and its share of the tree.
    pub fn bytes(&self) -> usize {
        self.mesh.bytes() + self.mesh.faces() * 130
    }

    /// What of it is over or under a place of the light surface, and how far down from the cage.
    pub fn hit(&self, s: &Spot, out: V3) -> Option<(f32, Hit)> {
        let (from, way) = (add(s.p, mul(out, self.cage)), mul(out, -1.));
        let hit = |t: &Tree| t.met(from, way, self.cage).map(|h| (h.0, t.face[h.1 as usize]));
        // A ray that starts within something of the same part, as one from a thigh does in the other, leaves that
        // first: what it finds after is what it is of, if there is anything.
        let own = |t: &Tree| {
            if t.folds { return hit(t) }
            // Under a chin or between two fingers it starts within the other, whose far side, or the inside of a mouth in
            // it, may face the ray too: there what lies nearest to the light surface is what it is of.
            if self.light.get(s).is_some_and(|l| l.wide.ray(add(s.p, mul(out, self.cage * 1e-3 + 1e-6)), out, self.cage).is_some_and(|h| dot(l.way[h.tri as usize], out) < 0.)) {
                if let Some(h) = t.nearest(from, way, self.cage) { return Some(h) }
            }
            let first = t.wide.ray(from, way, self.cage * 2.)?;
            let mut h = first;
            let mut on = first.t;
            for _ in 0..4 {
                if dot(t.way[h.tri as usize], out) >= 0. { return Some((on, t.face[h.tri as usize])) }
                let step = on + self.cage * 1e-3 + 1e-6;
                let Some(next) = t.wide.ray(add(from, mul(way, step)), way, self.cage * 2. - step) else { break };
                (h, on) = (next, step + next.t);
            }
            Some((first.t, t.face[first.tri as usize]))
        };
        let (t, face) = self.more.as_ref().and_then(hit).or_else(|| self.parts.get(s).and_then(own))?;
        Some((t, self.on(face, add(from, mul(way, t)))))
    }

    /// The points of one of its faces, and the share of each at a place on it.
    pub fn points(&self, face: u32, p: V3) -> ([u32; 3], V3) {
        let v = self.mesh.face_verts(face as usize);
        let [a, b, c] = [0, 1, 2].map(|k| self.mesh.positions[v[k] as usize]);
        let n = cross(sub(b, a), sub(c, a));
        let l = dot(n, n).max(1e-30);
        let (v1, w1) = (dot(cross(sub(p, a), sub(c, a)), n) / l, dot(cross(sub(b, a), sub(p, a)), n) / l);
        ([v[0], v[1], v[2]], held([1. - v1 - w1, v1, w1]))
    }

    fn on(&self, face: u32, p: V3) -> Hit {
        let f = face as usize;
        let ([a, b, c], k) = self.points(face, p);
        let [a, b, c] = [a, b, c].map(|v| self.mesh.positions[v as usize]);
        let n = cross(sub(b, a), sub(c, a));
        let n = self.normal.as_deref().map_or(unit(n), |x| unit(std::array::from_fn(|i| x[f * 3][i] * k[0] + x[f * 3 + 1][i] * k[1] + x[f * 3 + 2][i] * k[2])));
        Hit { face, n }
    }

    /// A place of the light surface moved onto the detailed one its ray found.
    pub fn moved(&self, s: Spot, out: V3, u: &Under) -> Spot {
        if u.face == NONE {
            return s;
        }
        let p = add(s.p, mul(out, self.cage - u.t));
        let f = u.face as usize;
        Spot { p, n: self.on(u.face, p).n, flat: s.flat, part: self.part.as_deref().map_or(0, |p| p[f]), leaf: self.leaf.as_deref().map_or(0, |p| p[f]), mat: self.mat.as_deref().map_or(0, |p| p[f]) }
    }
}

/// A face of the detailed model where a ray met it, and the way it faces there.
pub struct Hit {
    pub face: u32,
    pub n: V3,
}

/// What a pixel took from the detailed model: how far down its ray, which face, and the way that
/// faces as the normal map holds it (along and up; out is what is left of one).
#[derive(Clone, Copy, serde::Serialize, serde::Deserialize)]
pub struct Under {
    pub t: f32,
    /// `u32::MAX`: the ray found nothing, so the light surface stands for itself.
    pub face: u32,
    pub n: [f32; 2],
}

pub(super) const MISS: Under = Under { t: 0., face: NONE, n: [0., 0.] };

/// Reads the detailed model onto each pixel, its direction from four rays; and the share of
/// pixels on the model that found nothing.
pub fn under(model: &Model, high: &High, faces: &[u32], side: usize) -> (Vec<Under>, f32) {
    let mut out = vec![MISS; side * side];
    let counts: Vec<(usize, usize)> = out.par_chunks_mut(side).enumerate().map(|(y, row)| {
        let (mut all, mut lost) = (0, 0);
        for (x, o) in row.iter_mut().enumerate() {
            let face = faces[y * side + x];
            if face == NONE {
                continue;
            }
            let (px, py) = (x as f32 + 0.5, y as f32 + 0.5);
            let (s, way) = model.spot(face, side, px, py, true);
            all += 1;
            let Some((t, hit)) = high.hit(&s, way) else { lost += 1; continue };
            let mut n = [0f32; 3];
            for (dx, dy) in [(-0.125, -0.375), (0.375, -0.125), (0.125, 0.375), (-0.375, 0.125)] {
                let (s, way) = model.spot(face, side, px + dx, py + dy, true);
                if let Some((_, h)) = high.hit(&s, way) {
                    n = add(n, into_frame(model.frame(face, side, px + dx, py + dy), h.n));
                }
            }
            // Never quite flat along the surface: such a place has no light of its own.
            let n = unit([n[0], n[1], n[2].max(len(n) * 0.05)]);
            *o = Under { t, face: hit.face, n: [n[0], n[1]] };
        }
        (all, lost)
    }).collect();
    let (all, lost) = counts.iter().fold((0, 0), |a, b| (a.0 + b.0, a.1 + b.1));
    (out, lost as f32 / all.max(1) as f32)
}

// ------------------------------------------------------------------ rays round a place

/// A number of each pixel's own that is spread evenly over any few neighbours.
fn scatter(x: usize, y: usize) -> f32 {
    (52.982_918 * (0.067_110_56 * x as f32 + 0.005_837_15 * y as f32).fract()).fract()
}

/// Where in itself a pixel reads the detailed model: any three by three together read nine even places. All in their middles would beat
/// with wire or mail as fine as the pixels, in dark bands across it.
fn within(x: usize, y: usize) -> [f32; 2] {
    let k = x % 3 + 3 * (y % 3);
    [(k * 4 % 9) as f32 / 9. - 4. / 9., k as f32 / 9. - 4. / 9.]
}

/// Rays a pixel: its eight neighbours sent theirs other ways, and are averaged with it.
const OUT: usize = 16;
const IN: usize = 18;
const DOWN: usize = 14;

/// The rays round a place that some fields ask for: what they meet, and how each field reads that.
pub struct Round<'a> {
    wanted: &'a [Field],
    /// For each that asks what metal is near: its faces.
    metal: Vec<Option<Bvh>>,
    lift: f32,
    far: [f32; 2],
    whole: Option<Wide>,
    /// The part and the lame of each face, where it has lames: one slides over the next, and where it lay it leaves no shadow.
    lames: Option<Vec<[u32; 2]>>,
    parts: Option<Kin>,
    outs: [V3; OUT],
    ins: [V3; IN],
    /// Down from a little over the surface, all round: they miss it where it falls away.
    downs: [V3; DOWN],
}

/// Set on the points of what is printed.
pub const PRINT: &str = "mark:print";

impl<'a> Round<'a> {
    fn reach(f: &Field) -> f32 {
        match f { Field::Ao(r) | Field::Cavity(r) | Field::Edge(r) | Field::Thin(r) | Field::Proud(r) | Field::Beside { r, .. } => *r as f32, _ => 0. }
    }

    fn outer(f: &Field) -> bool {
        matches!(f, Field::Ao(_) | Field::Cavity(_) | Field::Proud(_))
    }

    pub fn new(body: &Mesh, wanted: &'a [Field]) -> Round<'a> {
        let (lo, hi) = body.bounds().unwrap_or_default();
        let far = [true, false].map(|o| wanted.iter().filter(|f| Self::outer(f) == o && !matches!(f, Field::Beside { .. })).map(Self::reach).fold(0., f32::max));
        // Faces of the metals each of those asks for.
        let slot = body.u32s("mat");
        let metal = wanted.iter().map(|f| match f {
            Field::Beside { of, .. } if !of.is_empty() => {
                let t: Vec<[V3; 3]> = (0..body.faces()).filter(|f| slot.is_some_and(|s| of.contains(&s[*f]))).map(|f| { let v = body.face_verts(f); [0, 1, 2].map(|k| body.positions[v[k] as usize]) }).collect();
                (!t.is_empty()).then(|| Bvh::new(t))
            }
            _ => None,
        }).collect();
        Round {
            wanted,
            metal,
            lift: len(sub(hi, lo)) * 3e-5 + 2e-5,
            far,
            whole: (far[0] > 0.).then(|| {
                // What is printed on a thing is as thin as its ink: no dirt gathers under a letter.
                let Some(ink) = body.f32s(PRINT).filter(|p| p.iter().any(|p| *p > 0.5)) else { return Bvh::of(body).wide() };
                Bvh::new((0..body.faces()).map(|f| { let v = body.face_verts(f); if v.iter().all(|v| ink[*v as usize] > 0.5) { [body.positions[v[0] as usize]; 3] } else { [0, 1, 2].map(|k| body.positions[v[k] as usize]) } }).collect()).wide()
            }),
            lames: body.u32s(LEAF).filter(|l| l.iter().any(|l| *l > 1)).map(|l| { let part = body.u32s("part"); l.iter().enumerate().map(|(f, l)| [part.map_or(0, |p| p[f]), *l]).collect() }),
            parts: (far[1] > 0.).then(|| Kin::of(body, u32::MAX)),
            // Out: spread as light falls. In: two cones close under the surface, that leave by a near edge
            // soon, and a few straight in for how thick it is.
            outs: std::array::from_fn(|i| { let u = (i as f32 + 0.5) / OUT as f32; let a = 2.399_963 * i as f32; [a.cos() * u.sqrt(), a.sin() * u.sqrt(), (1. - u).sqrt()] }),
            ins: std::array::from_fn(|i| {
                let (down, k, n) = if i < 8 { (14f32, i, 8) } else if i < 14 { (38., i - 8, 6) } else { (70., i - 14, 4) };
                let (a, (s, c)) = (k as f32 * std::f32::consts::TAU / n as f32 + down, down.to_radians().sin_cos());
                [a.cos() * c, a.sin() * c, -s]
            }),
            downs: std::array::from_fn(|i| { let down = 0.5 + 0.42 * (i as f32 + 0.5) / DOWN as f32; let (a, c) = (2.399_963 * i as f32, (1. - down * down).sqrt()); [a.cos() * c, a.sin() * c, -down] }),
        }
    }

    /// Adds what the rays from a place say to a number for each field. `a`: how far round they are turned.
    pub fn look(&self, s: &Spot, a: f32, near: &mut Vec<u32>, got: &mut [f32]) {
        let wanted = self.wanted;
        let (edges, thins) = (wanted.iter().any(|f| matches!(f, Field::Edge(_))), wanted.iter().any(|f| matches!(f, Field::Thin(_))));
        let side_way = unit(if s.n[2].abs() < 0.9 { cross([0., 0., 1.], s.n) } else { cross([1., 0., 0.], s.n) });
        let up = cross(s.n, side_way);
        let (sin, cos) = a.sin_cos();
        let (t, b) = (add(mul(side_way, cos), mul(up, sin)), sub(mul(up, cos), mul(side_way, sin)));
        let way = |d: &V3| add(add(mul(t, d[0]), mul(b, d[1])), mul(s.n, d[2]));
        let [far_out, far_in] = self.far;
        for ((g, f), m) in got.iter_mut().zip(wanted).zip(&self.metal) {
            if let Some((d, ..)) = m.as_ref().and_then(|m| m.nearest(s.p, Self::reach(f))) { *g += (1. - d / Self::reach(f)).max(0.) }
        }
        if let Some(w) = &self.whole {
            let from = add(s.p, mul(s.n, self.lift));
            let ways = self.outs.each_ref().map(way);
            let ts = match self.lames.as_ref().filter(|_| s.leaf > 0 && s.leaf != NONE) {
                Some(of) => ways.map(|d| w.ray(from, d, far_out).filter(|h| { let [p, l] = of[h.tri as usize]; p != s.part || l == 0 || l == s.leaf }).map_or(f32::MAX, |h| h.t)),
                // All at once where little lies near, else one by one: the same answers.
                None => w.fan(from, s.n, &ways, far_out, 48, near).unwrap_or_else(|| ways.map(|d| w.ray(from, d, far_out).map_or(f32::MAX, |h| h.t))),
            };
            for t in ts {
                for (g, f) in got.iter_mut().zip(wanted).filter(|(_, f)| Self::outer(f) && !matches!(f, Field::Proud(_))) {
                    *g += (1. - t / Self::reach(f)).max(0.) / OUT as f32;
                }
            }
        }
        if let Some(w) = self.whole.as_ref() {
            for (g, r) in got.iter_mut().zip(wanted).filter_map(|(g, f)| match f { Field::Proud(r) => Some((g, *r as f32)), _ => None }) {
                let from = add(s.p, mul(s.n, r * 0.25 + self.lift));
                *g += self.downs.iter().filter(|d| w.ray(from, way(d), r * 1.6).is_none()).count() as f32 / DOWN as f32;
            }
        }
        if let Some(tree) = self.parts.as_ref().and_then(|p| p.get(s)) {
            let from = sub(s.p, mul(s.n, self.lift));
            for (i, d) in self.ins.iter().enumerate().filter(|(i, _)| if *i < 8 { edges } else if *i < 14 { edges || thins } else { thins }) {
                let d = way(d);
                let Some(h) = tree.wide.ray(from, d, far_in) else { continue };
                let g = tree.way[h.tri as usize];
                // The far side of a thin sheet is no edge; what turns away from here is.
                let turned = ((dot(g, s.n) + 0.985) / 0.12).clamp(0., 1.);
                for (g, f) in got.iter_mut().zip(wanted) {
                    let near = (1. - h.t / Self::reach(f)).max(0.);
                    match f {
                        Field::Edge(_) if i < 14 => *g += near * turned / 14.,
                        Field::Thin(_) if i >= 8 => *g += near / 10.,
                        _ => {}
                    }
                }
            }
        }
    }

    /// What a field says of what its rays met, averaged over a few neighbours.
    pub fn told(f: &Field, got: f32) -> f32 {
        match f {
            Field::Ao(_) => 1. - got,
            // A square edge's rays are half of them soon out, a corner's more.
            Field::Edge(_) => (got * 2.2).min(1.),
            Field::Cavity(_) => (got * 2.4).min(1.),
            // All meet a flat side, nearly all the walls and floor of a slot; on the round of a square corner a third miss, beside it half.
            Field::Proud(_) => ((got - 0.12) / 0.34).clamp(0., 1.),
            _ => got.min(1.),
        }
    }
}

/// From so wide on, rays are sent from every other pixel.
const SPARSE: usize = 1024;

/// Works out every field that asks for rays, on a square `side` wide.
pub fn probes(model: &Model, high: Option<&High>, wanted: &[Field], side: usize) -> Probes {
    if wanted.is_empty() {
        return Vec::new();
    }
    let (faces, _) = raster(model.layout, side, 1);
    let round = Round::new(high.map_or(model.mesh, |h| &h.mesh), wanted);
    // On a large picture the averaging below has rays enough from every other pixel, as on a chess board: each has four beside it
    // that were worked out. One that is alone in its piece is worked out whichever it is.
    let one = |x: usize, y: usize| match faces[y * side + x] { NONE => NONE, f => model.layout.piece[f as usize] };
    let left_out = |x: usize, y: usize| side >= SPARSE && (x + y) % 2 == 1 && {
        let own = one(x, y);
        x > 0 && one(x - 1, y) == own || y > 0 && one(x, y - 1) == own || x + 1 < side && one(x + 1, y) == own || y + 1 < side && one(x, y + 1) == own
    };
    let mut found = vec![0f32; side * side * wanted.len()];
    let n = wanted.len();
    found.par_chunks_mut(side * n).enumerate().for_each_init(Vec::new, |near, (y, row)| {
        for x in 0..side {
            let face = faces[y * side + x];
            if face == NONE || left_out(x, y) {
                continue;
            }
            let [dx, dy] = if high.is_some() { within(x, y) } else { [0.; 2] };
            let (mut s, out) = model.spot(face, side, x as f32 + 0.5 + dx, y as f32 + 0.5 + dy, true);
            if let Some((h, (t, hit))) = high.and_then(|h| h.hit(&s, out).map(|x| (h, x))) {
                s = h.moved(s, out, &Under { t, face: hit.face, n: [0.; 2] });
            }
            round.look(&s, scatter(x, y) * std::f32::consts::TAU, near, &mut row[x * n..x * n + n]);
        }
    });
    wanted.iter().enumerate().map(|(k, f)| {
        // Neighbours of the same piece, which sent their rays other ways, are averaged.
        let mut v = vec![0f32; side * side];
        v.par_chunks_mut(side).enumerate().for_each(|(y, row)| {
            for (x, out) in row.iter_mut().enumerate() {
                let face = faces[y * side + x];
                let (mut sum, mut all) = (0., 0.);
                for j in y.saturating_sub(1)..=(y + 1).min(side - 1) {
                    for i in x.saturating_sub(1)..=(x + 1).min(side - 1) {
                        let g = faces[j * side + i];
                        // An empty pixel takes from any beside it, for what is read between two.
                        if g != NONE && !left_out(i, j) && (face == NONE || model.layout.piece[g as usize] == model.layout.piece[face as usize]) {
                            sum += found[(j * side + i) * n + k];
                            all += 1.;
                        }
                    }
                }
                *out = Round::told(f, if all > 0. { sum / all } else { 0. });
            }
        });
        (f.clone(), Small { side, v })
    }).collect()
}

#[cfg(test)]
mod tests {
    use super::*;

    /// A block 60 mm long with a slot 4 mm wide and 5 deep along the middle of its top.
    fn proud(p: V3, n: V3) -> f32 {
        use crate::forge::gun_bench::{cut, Bench};
        let b = Bench::new("game");
        let s = cut(b.block([-30., -20., 0.], [30., 20., 20.], 0.), vec![b.block([-20., -2., 15.], [20., 2., 25.], 0.)]);
        let m = crate::shapes::shape_mesh(&s, &Default::default()).unwrap().triangulate();
        let wanted = [Field::Proud(0.012)];
        let round = Round::new(&m, &wanted);
        let mut got = [0f32];
        for i in 0..32 { round.look(&Spot { p, n: unit(n), ..Spot::default() }, i as f32 * 0.196, &mut Vec::new(), &mut got) }
        Round::told(&wanted[0], got[0] / 32.)
    }

    #[test]
    fn a_hand_meets_outer_corners_and_neither_flats_nor_slots() {
        let up = [0., 0., 1.];
        assert!(proud([0.010, 0.0199, 0.020], up) > 0.5, "beside an outer edge: {}", proud([0.010, 0.0199, 0.020], up));
        // Reckoned apart from this code: 0.346 of the rays miss there, which is told as 0.665.
        let round = proud([0.010, 0.020, 0.020], [0., 1., 1.]);
        assert!((round - 0.665).abs() < 0.08, "on the round of one: {round}");
        assert_eq!(proud([0.010, 0.011, 0.020], up), 0., "on the flat");
        assert!(proud([0., 0.0021, 0.020], up) < 0.1, "at the lip of a slot: {}", proud([0., 0.0021, 0.020], up));
        assert_eq!(proud([0., 0., 0.015], up), 0., "on the floor of it");
    }

    /// Rays for the skin of a throat start within the chin over it, over the mouth: what they are for is the throat.
    #[test]
    fn what_hangs_over_a_place_is_not_baked_on_it() {
        let quad = |z: f32, up: bool| { let q = [[-1., -1., z], [1., -1., z], [1., 1., z], [-1., 1., z]]; if up { q } else { [q[3], q[2], q[1], q[0]] } };
        let of = |sheets: &[(f32, bool)]| {
            let tris: Vec<[u32; 3]> = (0..sheets.len() as u32).flat_map(|i| [[i * 4, i * 4 + 1, i * 4 + 2], [i * 4, i * 4 + 2, i * 4 + 3]]).collect();
            Mesh::from_triangles(sheets.iter().flat_map(|s| quad(s.0, s.1)).collect(), &tris)
        };
        // The throat, the chin's two sides, and the mouth in it.
        let whole = of(&[(0., true), (0.02, false), (0.06, true), (0.035, true), (0.045, false)]);
        let high = High::new(whole.clone(), 1, &whole, Some(0.05));
        let hit = |z: f32, up: f32| high.hit(&Spot { p: [0.1, 0.2, z], n: [0., 0., up], ..Spot::default() }, [0., 0., up]).map(|h| h.0);
        assert!((hit(0., 1.).unwrap() - 0.05).abs() < 1e-4, "the throat: {:?}", hit(0., 1.));
        assert!((hit(0.02, -1.).unwrap() - 0.05).abs() < 1e-4, "under the chin: {:?}", hit(0.02, -1.));
        assert!((hit(0.06, 1.).unwrap() - 0.05).abs() < 1e-4, "on it: {:?}", hit(0.06, 1.));
    }
}
