//! The skin of a figure as something to draw on: places found on it, lines walked over it, and
//! the way its creases run at each, which is across the limb or round the feature it is on.

use super::marks::{chance, ease, flat, on};
use crate::rig::human::head::Face;
use crate::rig::{globals, Figure};
use rayon::prelude::*;
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{add, cross, dot, len, lerp, mul, sub, unit, V3};
use relay_mesh::Mesh;
use std::collections::BTreeMap;

pub struct Ground<'a> {
    pub mesh: &'a Mesh,
    /// The faces of skin, in the order the tree has them.
    faces: Vec<u32>,
    tree: Bvh,
    normals: Vec<V3>,
    /// The areas of the faces, summed as they go.
    sums: Vec<f32>,
    pub bones: BTreeMap<String, Bone>,
    /// The bones of the joints' numbers, for what a point hangs on.
    names: Vec<String>,
    hangs: &'a [crate::rig::Hang],
    pub face: Option<Face>,
    /// How large it is beside a man of 1.8 m.
    pub s: f32,
}

#[derive(Debug, Clone, Copy, PartialEq)]
pub struct Bone {
    pub at: V3,
    /// Where it goes on to, and the way there.
    pub to: V3,
    pub axis: V3,
}

/// A place on the skin.
#[derive(Debug, Clone, Copy)]
pub struct Foot {
    pub at: V3,
    pub up: V3,
    pub face: u32,
}

impl<'a> Ground<'a> {
    /// `is` says which faces are skin; `hangs` are what each point of `mesh` hangs on, when that is known.
    pub fn new(f: &Figure, mesh: &'a Mesh, hangs: &'a [crate::rig::Hang], face: Option<Face>, is: impl Fn(usize) -> bool) -> Ground<'a> {
        let faces: Vec<u32> = (0..mesh.faces()).filter(|i| is(*i)).map(|i| i as u32).collect();
        let tri = |i: u32| -> [u32; 3] { std::array::from_fn(|k| mesh.corner_verts[i as usize * 3 + k]) };
        let tris: Vec<[V3; 3]> = faces.iter().map(|i| tri(*i).map(|v| mesh.positions[v as usize])).collect();
        let mut normals = vec![[0f32; 3]; mesh.positions.len()];
        let mut sums = Vec::with_capacity(faces.len());
        let mut sum = 0.;
        for (i, t) in faces.iter().zip(&tris) {
            let n = cross(sub(t[1], t[0]), sub(t[2], t[0]));
            tri(*i).into_iter().for_each(|v| normals[v as usize] = add(normals[v as usize], n));
            sum += len(n) / 2.;
            sums.push(sum);
        }
        normals.iter_mut().for_each(|n| *n = unit(*n));
        let g = globals(&f.joints, &f.rest());
        let mut bones = BTreeMap::new();
        for (i, j) in f.joints.iter().enumerate() {
            // On to the farthest that hangs on it, in the middle of the body to the next in the middle; twists and helpers do not count.
            let at = g[i].t;
            let mid = |p: V3| p[0].abs() < 1e-3;
            let mut next: Vec<V3> = f.joints.iter().enumerate().filter(|(_, c)| c.parent == Some(i) && !c.name.contains("twist") && !c.name.starts_with("ik_") && !c.name.contains("eye")).map(|(k, _)| g[k].t).filter(|p| len(sub(*p, at)) > 1e-4).collect();
            if mid(at) && next.iter().any(|p| mid(*p)) { next.retain(|p| mid(*p)) }
            let far = |p: &V3| len(sub(*p, at));
            let to = next.into_iter().max_by(|a, b| far(a).total_cmp(&far(b))).unwrap_or_else(|| match j.parent {
                Some(p) if !mid(at) => add(at, mul(sub(at, g[p].t), 0.8)),
                _ => add(at, [0., 0., 0.1]),
            });
            bones.insert(j.name.clone(), Bone { at, to, axis: unit(sub(to, at)) });
        }
        let tall = mesh.positions.iter().fold([f32::MAX, f32::MIN], |b, p| [b[0].min(p[2]), b[1].max(p[2])]);
        let s = bones.get("thigh_l").zip(bones.get("foot_l")).map_or((tall[1] - tall[0]) / 1.8, |(t, f)| ((t.at[2] - f.at[2]) / 0.86).max((tall[1] - tall[0]) / 1.8 * 0.6)).clamp(0.02, 20.);
        Ground { mesh, tree: Bvh::new(tris), faces, normals, sums, bones, names: f.joints.iter().map(|j| j.name.clone()).collect(), hangs, face, s }
    }

    /// The corners of each face of skin.
    pub fn tris(&self) -> impl Iterator<Item = [u32; 3]> + '_ {
        self.faces.iter().map(|f| self.corners(*f).map(|v| v as u32))
    }

    pub fn is_empty(&self) -> bool {
        self.faces.is_empty()
    }

    pub fn area(&self) -> f32 {
        self.sums.last().copied().unwrap_or(0.)
    }

    fn corners(&self, face: u32) -> [usize; 3] {
        std::array::from_fn(|k| self.mesh.corner_verts[face as usize * 3 + k] as usize)
    }

    /// How much of each corner a place on a face is of.
    fn shares(&self, face: u32, p: V3) -> V3 {
        let [a, b, c] = self.corners(face).map(|v| self.mesh.positions[v]);
        let n = cross(sub(b, a), sub(c, a));
        let l = dot(n, n).max(1e-24);
        let u = dot(cross(sub(c, b), sub(p, b)), n) / l;
        let v = dot(cross(sub(a, c), sub(p, c)), n) / l;
        [u.clamp(0., 1.), v.clamp(0., 1.), (1. - u - v).clamp(0., 1.)]
    }

    fn foot(&self, tri: u32, at: V3) -> Foot {
        let face = self.faces[tri as usize];
        let k = self.shares(face, at);
        let c = self.corners(face);
        Foot { at, up: unit((0..3).fold([0.; 3], |s, i| add(s, mul(self.normals[c[i]], k[i])))), face }
    }

    /// Something of every point of the skin, worked out once: places between them have it of their corners.
    pub fn each<T: Send + Sync + Clone>(&self, none: T, f: impl Fn(&Foot) -> T + Sync) -> Vec<T> {
        let mut on = vec![u32::MAX; self.mesh.positions.len()];
        for (i, f) in self.faces.iter().enumerate() { for v in self.corners(*f) { if on[v] == u32::MAX { on[v] = i as u32 } } }
        on.into_par_iter().enumerate().map(|(v, i)| if i == u32::MAX { none.clone() } else { f(&self.foot(i, self.mesh.positions[v])) }).collect()
    }

    /// Of which points a place is, and how much of each.
    pub fn between(&self, f: &Foot) -> [(usize, f32); 3] {
        let (c, k) = (self.corners(f.face), self.shares(f.face, f.at));
        std::array::from_fn(|i| (c[i], k[i]))
    }

    /// The skin's nearest place, no farther than `most`.
    pub fn near(&self, p: V3, most: f32) -> Option<Foot> {
        self.tree.nearest(p, most).map(|(_, at, t)| self.foot(t, at))
    }

    /// Out of the body from a place inside it, to the skin.
    pub fn out(&self, from: V3, way: V3, most: f32) -> Option<Foot> {
        let mut o = from;
        let mut left = most;
        // The first skin seen from within; what is seen from without on the way is another part of the body.
        for _ in 0..6 {
            let h = self.tree.ray(o, way, left)?;
            let f = self.foot(h.tri, add(o, mul(way, h.t)));
            if dot(f.up, way) > 0. { return Some(f) }
            o = add(f.at, mul(way, 1e-4));
            left -= h.t + 1e-4;
        }
        None
    }

    /// The middle of a hole in the skin that a way out of the body goes through, by its edge all round.
    /// And how far that is off its middle.
    pub fn hole(&self, from: V3, way: V3) -> Option<(Foot, f32)> {
        let a = unit(cross(way, if way[2].abs() < 0.9 { [0., 0., 1.] } else { [1., 0., 0.] }));
        let b = cross(way, a);
        let edge: Vec<Foot> = (0..24).filter_map(|k| {
            let (s, c) = (k as f32 / 24. * std::f32::consts::TAU).sin_cos();
            let side = add(mul(a, c), mul(b, s));
            (1..16).find_map(|j| { let (s, c) = (j as f32 * 0.1).sin_cos(); self.out(from, add(mul(way, c), mul(side, s)), 1.5 * self.s) })
        }).collect();
        if edge.len() < 14 { return None }
        let k = 1. / edge.len() as f32;
        let at = edge.iter().fold([0.; 3], |s, f| add(s, mul(f.at, k)));
        let wide = edge.iter().map(|f| len(sub(f.at, at))).sum::<f32>() * k;
        Some((Foot { at, up: unit(edge.iter().fold(way, |s, f| add(s, mul(f.up, k)))), face: edge[0].face }, wide))
    }

    /// A step over the skin; none where it ends or turns a corner.
    pub fn step(&self, f: &Foot, way: V3, by: f32) -> Option<Foot> {
        let to = self.near(on(f.at, flat(way, f.up), by), by * 0.9 + 1e-4)?;
        (dot(to.up, f.up) > 0.1).then_some(to)
    }

    /// A line laid onto the skin, with a place for each of its own that finds some.
    pub fn lay(&self, line: &[V3], most: f32) -> Vec<V3> {
        line.iter().filter_map(|p| self.near(*p, most)).map(|f| f.at).collect()
    }

    /// `k`th of many places evenly likely all over it.
    pub fn any(&self, seed: u32, k: u32) -> Foot {
        let x = chance(seed, k * 3) * self.area();
        let i = self.sums.partition_point(|s| *s < x).min(self.faces.len() - 1);
        let (u, v) = (chance(seed, k * 3 + 1).sqrt(), chance(seed, k * 3 + 2));
        let [a, b, c] = self.corners(self.faces[i]).map(|v| self.mesh.positions[v]);
        self.foot(i as u32, add(mul(a, 1. - u), add(mul(b, u * (1. - v)), mul(c, u * v))))
    }

    /// The bones a place hangs on and how much; the nearest ones where that is not known.
    pub fn hang(&self, f: &Foot) -> Vec<(&str, f32)> {
        let mut all: Vec<(&str, f32)> = Vec::new();
        let k = self.shares(f.face, f.at);
        for (v, k) in self.corners(f.face).into_iter().zip(k) {
            for (j, w) in self.hangs.get(v).into_iter().flatten().filter(|h| h.1 > 0.) {
                let n = self.names[*j as usize].as_str();
                match all.iter_mut().find(|a| a.0 == n) { Some(a) => a.1 += w * k, None => all.push((n, w * k)) }
            }
        }
        all
    }

    /// The same by the joints' numbers.
    pub fn held(&self, f: &Foot) -> Vec<(u16, f32)> {
        let mut all: Vec<(u16, f32)> = Vec::new();
        let k = self.shares(f.face, f.at);
        for (v, k) in self.corners(f.face).into_iter().zip(k) {
            for (j, w) in self.hangs.get(v).into_iter().flatten().filter(|h| h.1 > 0.) {
                match all.iter_mut().find(|a| a.0 == *j) { Some(a) => a.1 += w * k, None => all.push((*j, w * k)) }
            }
        }
        all
    }

    pub fn bone(&self, n: &str) -> Option<&Bone> {
        self.bones.get(n)
    }

    /// Across the limb a place is on: the way its skin creases when it bends.
    pub fn across(&self, f: &Foot) -> V3 {
        let mut sum = [0f32; 3];
        for (n, w) in self.hang(f) {
            let n = n.split("_twist").next().unwrap_or(n);
            let Some(b) = self.bones.get(n).or_else(|| self.bones.get(&format!("{n}{}", if f.at[0] < 0. { "_r" } else { "_l" }))) else { continue };
            // The head and the trunk stand up, whatever way their bones go on.
            let axis = if b.at[0].abs() < 1e-3 { [0., 0., 1.] } else { b.axis };
            let a = cross(axis, f.up);
            let a = if dot(a, sum) < 0. { mul(a, -1.) } else { a };
            sum = add(sum, mul(a, w));
        }
        let d = flat(sum, f.up);
        if len(d) > 0.5 { d } else { flat(if f.up[0].abs() < 0.9 { [1., 0., 0.] } else { [0., 1., 0.] }, f.up) }
    }

    /// How a face's skin creases at a place of it, and how early and how deep: 0 where it never does.
    pub fn on_face(&self, p: V3, up: V3) -> Option<(V3, f32)> {
        let f = self.face.as_ref()?;
        let side = if p[0] < 0. { -1. } else { 1. };
        let l = f.cm_of([p[0].abs(), p[1], p[2]]);
        let chin = f.cm_of(f.chin)[2];
        if l[2] < chin - 1.5 || l[1] > 1.5 || len(l) > 14. { return None }
        let turned = |d: V3| [d[0] * side, d[1], d[2]];
        let eye = f.cm_of(f.eye);
        let mouth = f.cm_of(f.mouth[1]);
        let mut sum = [0f32; 3];
        let mut deep = 0f32;
        let mut put = |d: V3, w: f32, strong: f32| {
            let d = if dot(d, sum) < 0. { mul(d, -1.) } else { d };
            sum = add(sum, mul(d, w));
            deep = deep.max(w.min(1.) * strong);
        };
        // The brow lies in lines from side to side, the frown between the brows stands.
        let high = ease((l[2] - 2.2) / 1.2);
        put([1., 0., -0.12 * l[0] / 5.], high * ease((6.5 - l[0]) / 2.), 0.9);
        put([0.12, 0., 1.], ease((1.5 - l[0]) / 0.8) * ease((l[2] - 0.6) / 0.8) * ease((3.4 - l[2]) / 1.2), 0.9);
        // Out from the corner of the eye like a fan, and along the lower lid under it.
        let e = [l[0] - eye[0], l[2] - eye[2]];
        let out = [e[0] - 1.0, e[1]];
        let far = out[0].hypot(out[1]);
        put([out[0], 0., out[1]], ease((e[0] - 0.9) / 0.6) * ease((3.6 - far) / 1.6) * 1.4, 1.2);
        put([1., 0., 0.35 * e[0] / 1.5], ease((-0.55 - e[1]) / 0.4) * ease((e[1] + 2.6) / 1.0) * ease((2.4 - e[0].abs()) / 0.8), 0.9);
        put([1., 0., 0.2 * e[0]], ease((e[1] - 0.6) / 0.3) * ease((1.9 - e[1]) / 0.5) * ease((2.4 - e[0].abs()) / 0.8), 0.6);
        // Out from the lips all round, and beyond that round the mouth, as the cheek is drawn up.
        let m = [l[0], l[2] - mouth[2]];
        let half = f.mouth[0][0] / f.cm;
        let near = [(m[0] - m[0].clamp(-half * 0.8, half * 0.8)), m[1]];
        let off = near[0].hypot(near[1]);
        put([near[0] * 0.8, 0., near[1]], ease((off - 0.5) / 0.3) * ease((1.9 - off) / 0.7) * 1.2, 0.8);
        let round = ease((m[0].hypot(m[1]) - 2.6) / 1.) * ease((1.2 - l[2] - 0.6) / 1.2);
        put([-m[1] + 1.6, 0., m[0]], round, 0.7);
        // The nose has none but over its root.
        let nose = ease((1.7 - l[0]) / 0.5) * ease((1.4 - l[2]) / 0.6) * ease((l[2] - mouth[2] - 1.6) / 0.6);
        let d = flat(turned(sum), up);
        (len(d) > 0.5).then_some((d, deep * (1. - 0.85 * nose)))
    }
}

/// Between 0 and 1 by how much of a place hangs on bones whose names begin so.
pub fn of(hang: &[(&str, f32)], names: &[&str]) -> f32 {
    hang.iter().filter(|(n, _)| names.iter().any(|m| n.starts_with(m))).map(|h| h.1).sum()
}

/// A point a share along a bone.
pub fn along(b: &Bone, t: f32) -> V3 {
    lerp(b.at, b.to, t)
}
