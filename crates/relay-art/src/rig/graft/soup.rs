//! A body's skin taken apart to be cut and sewn: points that know what they hang on, made finer
//! where something is to be put, cut along a line, and put back into the figure they came from.

use crate::rig::{hang_on, Figure};
use crate::tex::visage::LAYERS;
use relay_mesh::math::{add, cross, dot, len, lerp, mul, sub, unit, V3};
use relay_mesh::{Data, Domain, Mesh};
use std::collections::{BTreeMap, HashMap};
use std::sync::Arc;

#[derive(Debug, Clone, Default)]
pub struct Point {
    pub at: V3,
    pub up: V3,
    pub hang: Vec<(u16, f32)>,
    /// How each of the figure's shapes moves it.
    pub moves: Vec<(u16, V3)>,
    /// What its paint is told, 0 to 1 each: how far down a throat or up a tooth, and how far round it;
    /// on an eye, where from its front.
    pub mark: [f32; 2],
    /// On skin: how much of it is crust, and a number of the plate it is of.
    pub crust: [f32; 2],
    /// On a person's head: where on the usual face it is ([`LAYERS`]). The paint of a face goes by that.
    pub face: Option<[f32; 6]>,
}

#[derive(Debug, Clone, Copy)]
pub struct Tri {
    pub v: [u32; 3],
    pub mat: u32,
    pub part: u32,
    pub uv: [[f32; 2]; 3],
    pub color: [[u8; 4]; 3],
}

#[derive(Debug, Clone, Default)]
pub struct Soup {
    pub p: Vec<Point>,
    pub t: Vec<Tri>,
    /// Points whose place or neighbours changed: they face anew.
    pub touched: Vec<bool>,
}

/// The layers that tell a graft's paint where on it a place is.
pub const MARKS: [&str; 4] = ["mark:grown", "mark:round", "mark:crust", "mark:plate"];

pub(super) fn mixed(a: &[(u16, f32)], b: &[(u16, f32)], t: f32) -> Vec<(u16, f32)> {
    let mut out: Vec<(u16, f32)> = a.iter().map(|x| (x.0, x.1 * (1. - t))).collect();
    for x in b { match out.iter_mut().find(|y| y.0 == x.0) { Some(y) => y.1 += x.1 * t, None => out.push((x.0, x.1 * t)) } }
    out
}

/// What a point that is on no face says of where on one it is.
const OFF: [f32; 6] = crate::rig::human::figure::OFF;

impl Point {
    pub fn between(a: &Point, b: &Point, t: f32) -> Point {
        let mut moves: Vec<(u16, V3)> = a.moves.iter().map(|m| (m.0, mul(m.1, 1. - t))).collect();
        for m in &b.moves { match moves.iter_mut().find(|x| x.0 == m.0) { Some(x) => x.1 = add(x.1, mul(m.1, t)), None => moves.push((m.0, mul(m.1, t))) } }
        // On the curve that both their ways out stand on, not on the straight between them.
        let d = sub(b.at, a.at);
        let bend = (1. - t) * t * 0.5;
        let at = add(lerp(a.at, b.at, t), add(mul(a.up, -bend * dot(d, a.up)), mul(b.up, bend * dot(d, b.up))));
        Point { at, up: unit(lerp(a.up, b.up, t)), hang: mixed(&a.hang, &b.hang, t), moves, mark: std::array::from_fn(|k| a.mark[k] + (b.mark[k] - a.mark[k]) * t), crust: std::array::from_fn(|k| a.crust[k] + (b.crust[k] - a.crust[k]) * t),
            face: a.face.zip(b.face).map(|(a, b)| std::array::from_fn(|k| a[k] + (b[k] - a[k]) * t)).or(a.face).or(b.face) }
    }
}

impl Tri {
    /// The same with one corner moved toward another.
    fn corner(&self, a: usize, b: usize, t: f32) -> ([f32; 2], [u8; 4]) {
        let uv = std::array::from_fn(|k| self.uv[a][k] + (self.uv[b][k] - self.uv[a][k]) * t);
        let c = std::array::from_fn(|k| (self.color[a][k] as f32 + (self.color[b][k] as f32 - self.color[a][k] as f32) * t).round() as u8);
        (uv, c)
    }
}

impl Soup {
    /// The faces `is` says, out of a figure; the rest stay in it.
    pub fn of(f: &mut Figure, is: &dyn Fn(usize) -> bool) -> Soup {
        let m = &f.mesh;
        let (mat, part) = (m.u32s("mat").unwrap_or_default(), m.u32s("part").unwrap_or_default());
        let (uv, color, normal) = (m.v2s("uv"), m.rgba8s("color"), m.v3s("normal"));
        let mut moves: HashMap<u32, Vec<(u16, V3)>> = HashMap::new();
        for (k, s) in f.morphs.iter().enumerate() { for (v, d) in &s.moves { moves.entry(*v).or_default().push((k as u16, *d)) } }
        let marks = MARKS.map(|n| m.layer(n).and_then(|l| match &l.data { Data::F32(v) if l.domain == Domain::Point => Some(v.clone()), _ => None }));
        let face = LAYERS.map(|n| m.f32s(n));
        let mut s = Soup::default();
        // Points in one place that hang alike are one, as a file may have them apart along a seam.
        let mut there: HashMap<([u32; 3], u16), u32> = HashMap::new();
        let mut to = vec![u32::MAX; m.vertices()];
        for (i, t) in m.tris().enumerate().filter(|(i, _)| is(*i)) {
            let v = t.map(|v| {
                let v = v as usize;
                if to[v] == u32::MAX {
                    let key = (m.positions[v].map(f32::to_bits), f.skin[v][0].0);
                    to[v] = *there.entry(key).or_insert_with(|| {
                        s.p.push(Point { at: m.positions[v], up: [0.; 3], hang: f.skin[v].iter().filter(|h| h.1 > 0.).copied().collect(), moves: moves.get(&(v as u32)).cloned().unwrap_or_default(), mark: [0, 1].map(|k| marks[k].as_ref().map_or(0., |m| m[v])), crust: [2, 3].map(|k| marks[k].as_ref().map_or(0., |m| m[v])), face: face.iter().all(Option::is_some).then(|| face.map(|l| l.map_or(0., |l| l[v]))) });
                        s.p.len() as u32 - 1
                    });
                }
                to[v]
            });
            if v[0] == v[1] || v[1] == v[2] || v[0] == v[2] { continue }
            for k in 0..3 { if let Some(n) = normal { let p = &mut s.p[v[k] as usize]; p.up = add(p.up, n[i * 3 + k]) } }
            s.t.push(Tri { v, mat: mat.get(i).copied().unwrap_or(0), part: part.get(i).copied().unwrap_or(0), uv: std::array::from_fn(|k| uv.map_or([0.; 2], |u| u[i * 3 + k])), color: std::array::from_fn(|k| color.map_or([255; 4], |c| c[i * 3 + k])) });
        }
        s.p.iter_mut().for_each(|p| p.up = unit(p.up));
        s.touched = vec![false; s.p.len()];
        *f = std::mem::take(f).with_faces(|i| !is(i));
        s
    }

    pub fn push(&mut self, p: Point) -> u32 {
        self.p.push(p);
        self.touched.push(true);
        self.p.len() as u32 - 1
    }

    /// Edges longer than `size` at their middle are cut in two, over and over, where `size` says anything.
    pub fn finer(&mut self, size: &dyn Fn(V3) -> f32) {
        for _ in 0..7 {
            let mut cut: BTreeMap<(u32, u32), u32> = BTreeMap::new();
            for i in 0..self.t.len() {
                let v = self.t[i].v;
                for k in 0..3 {
                    let e = (v[k].min(v[(k + 1) % 3]), v[k].max(v[(k + 1) % 3]));
                    let (a, b) = (&self.p[e.0 as usize], &self.p[e.1 as usize]);
                    if !cut.contains_key(&e) && len(sub(a.at, b.at)) > 1.35 * size(mul(add(a.at, b.at), 0.5)) {
                        let p = Point::between(a, b, 0.5);
                        let n = self.push(p);
                        cut.insert(e, n);
                    }
                }
            }
            if cut.is_empty() { break }
            let mut out = Vec::with_capacity(self.t.len() + cut.len() * 2);
            for t in &self.t {
                let mid = [0, 1, 2].map(|k| cut.get(&(t.v[k].min(t.v[(k + 1) % 3]), t.v[k].max(t.v[(k + 1) % 3]))).copied());
                // Six corners: its own three and the middles, those that are there.
                let own = |k: usize| (t.v[k], t.uv[k], t.color[k]);
                let half = |k: usize| { let (u, c) = t.corner(k, (k + 1) % 3, 0.5); (mid[k].unwrap_or(0), u, c) };
                let mut tri = |a: (u32, [f32; 2], [u8; 4]), b: (u32, [f32; 2], [u8; 4]), c: (u32, [f32; 2], [u8; 4])| out.push(Tri { v: [a.0, b.0, c.0], uv: [a.1, b.1, c.1], color: [a.2, b.2, c.2], ..*t });
                match mid.iter().flatten().count() {
                    0 => out.push(*t),
                    1 => { let k = mid.iter().position(Option::is_some).unwrap_or(0); tri(own(k), half(k), own((k + 2) % 3)); tri(half(k), own((k + 1) % 3), own((k + 2) % 3)) }
                    2 => {
                        // The corner between the two cut edges, then what is left by its shorter way across.
                        let k = mid.iter().position(Option::is_none).unwrap_or(0);
                        let (a, b, c) = (k, (k + 1) % 3, (k + 2) % 3);
                        tri(half(b), own(c), half(c));
                        let at = |x: u32| self.p[x as usize].at;
                        if len(sub(at(t.v[a]), at(half(b).0))) < len(sub(at(t.v[b]), at(half(c).0))) { tri(own(a), own(b), half(b)); tri(own(a), half(b), half(c)) } else { tri(own(a), own(b), half(c)); tri(own(b), half(b), half(c)) }
                    }
                    _ => { tri(half(0), half(1), half(2)); for k in 0..3 { tri(own(k), half(k), half((k + 2) % 3)) } }
                }
            }
            self.t = out;
        }
    }

    /// Triangles where `near` made rounder: each two that share an edge take the shorter way across.
    pub fn flip(&mut self, near: &dyn Fn(V3) -> bool) {
        for _ in 0..3 {
            let mut edge: BTreeMap<(u32, u32), Vec<usize>> = BTreeMap::new();
            for (i, t) in self.t.iter().enumerate().filter(|(_, t)| near(self.p[t.v[0] as usize].at)) {
                for k in 0..3 { edge.entry((t.v[k].min(t.v[(k + 1) % 3]), t.v[k].max(t.v[(k + 1) % 3]))).or_default().push(i) }
            }
            let mut done = vec![false; self.t.len()];
            let mut any = false;
            for ((a, b), of) in edge {
                let [i, j] = of[..] else { continue };
                if done[i] || done[j] || self.t[i].mat != self.t[j].mat || self.t[i].part != self.t[j].part { continue }
                let other = |t: &Tri| (0..3).find(|k| t.v[*k] != a && t.v[*k] != b);
                let (Some(ci), Some(cj)) = (other(&self.t[i]), other(&self.t[j])) else { continue };
                let (ti, tj) = (self.t[i], self.t[j]);
                let (c, d) = (ti.v[ci], tj.v[cj]);
                let at = |v: u32| self.p[v as usize].at;
                if c == d || len(sub(at(c), at(d))) > 0.92 * len(sub(at(a), at(b))) { continue }
                // Corners in turn: c, then the edge's own two as this one has them, and d opposite.
                let (x, y) = ((ci + 1) % 3, (ci + 2) % 3);
                let n = |p: V3, q: V3, r: V3| cross(sub(q, p), sub(r, p));
                let (n1, n2) = (n(at(c), at(ti.v[x]), at(d)), n(at(c), at(d), at(ti.v[y])));
                let was = add(n(at(ti.v[0]), at(ti.v[1]), at(ti.v[2])), n(at(tj.v[0]), at(tj.v[1]), at(tj.v[2])));
                if dot(n1, was) <= 0. || dot(n2, was) <= 0. || dot(unit(n1), unit(n2)) < 0.7 { continue }
                self.t[i] = Tri { v: [c, ti.v[x], d], uv: [ti.uv[ci], ti.uv[x], tj.uv[cj]], color: [ti.color[ci], ti.color[x], tj.color[cj]], ..ti };
                self.t[j] = Tri { v: [c, d, ti.v[y]], uv: [ti.uv[ci], tj.uv[cj], ti.uv[y]], color: [ti.color[ci], tj.color[cj], ti.color[y]], ..ti };
                (done[i], done[j], any) = (true, true, true);
            }
            if !any { break }
        }
    }

    /// Cut along where `inside` is 0 and what is over 0 left out. Gives the edge of the hole: its
    /// points in turn, the skin on their left as one looks at it from outside.
    pub fn carve(&mut self, inside: &dyn Fn(&Point) -> f32) -> Vec<Vec<u32>> {
        let mut g: Vec<f32> = self.p.iter().map(inside).collect();
        // A point as good as on the line is put on it, or there would be slivers.
        let mut short = vec![f32::MAX; self.p.len()];
        for t in &self.t { for k in 0..3 { let (a, b) = (t.v[k] as usize, t.v[(k + 1) % 3] as usize); let l = (g[a] - g[b]).abs(); if g[a] * g[b] < 0. { short[a] = short[a].min(l); short[b] = short[b].min(l) } } }
        g.iter_mut().zip(&short).for_each(|(g, l)| if *l < f32::MAX && g.abs() < 0.22 * l { *g = 0. });
        let mut cut: BTreeMap<(u32, u32), u32> = BTreeMap::new();
        let mut out = Vec::with_capacity(self.t.len());
        for t in std::mem::take(&mut self.t) {
            let at = t.v.map(|v| g[v as usize]);
            if at.iter().all(|x| *x <= 0.) { out.push(t); continue }
            if at.iter().all(|x| *x >= 0.) { continue }
            // Its corners outside and the crossings, in turn: three or four.
            let mut left: Vec<(u32, [f32; 2], [u8; 4])> = Vec::with_capacity(4);
            for k in 0..3 {
                let (a, b) = (k, (k + 1) % 3);
                if at[a] <= 0. { left.push((t.v[a], t.uv[a], t.color[a])) }
                if at[a] * at[b] < 0. {
                    let e = (t.v[a].min(t.v[b]), t.v[a].max(t.v[b]));
                    let v = match cut.get(&e) { Some(v) => *v, None => {
                        let (ga, gb) = (g[e.0 as usize], g[e.1 as usize]);
                        let p = Point::between(&self.p[e.0 as usize], &self.p[e.1 as usize], ga / (ga - gb));
                        let v = self.push(p);
                        g.push(0.);
                        cut.insert(e, v);
                        v
                    } };
                    let (u, c) = t.corner(a, b, at[a] / (at[a] - at[b]));
                    left.push((v, u, c));
                }
            }
            for k in 1..left.len().saturating_sub(1) {
                let (a, b, c) = (left[0], left[k], left[k + 1]);
                out.push(Tri { v: [a.0, b.0, c.0], uv: [a.1, b.1, c.1], color: [a.2, b.2, c.2], ..t });
            }
        }
        self.t = out;
        // The edges only one face has, between points on the line.
        let mut once: BTreeMap<(u32, u32), i32> = BTreeMap::new();
        for t in &self.t { for k in 0..3 { let (a, b) = (t.v[k], t.v[(k + 1) % 3]); if g[a as usize] == 0. && g[b as usize] == 0. { *once.entry((a, b)).or_default() += 1; *once.entry((b, a)).or_default() -= 1 } } }
        let mut next: BTreeMap<u32, u32> = once.into_iter().filter(|(_, n)| *n > 0).map(|(e, _)| e).collect();
        let mut loops = Vec::new();
        while let Some((&from, _)) = next.iter().next() {
            let mut l = vec![from];
            let mut at = from;
            while let Some(n) = next.remove(&at) {
                if n == from { break }
                l.push(n);
                at = n;
            }
            if l.len() > 2 { loops.push(l) }
        }
        loops.sort_by_key(|l| std::cmp::Reverse(l.len()));
        loops
    }

    /// A band of faces between two rings of as many points, the first one's skin being on their left.
    pub fn band(&mut self, a: &[u32], b: &[u32], mat: u32, part: u32) {
        let n = a.len();
        for i in 0..n {
            let j = (i + 1) % n;
            let at = |v: u32| self.p[v as usize].at;
            let quad = [a[j], a[i], b[i], b[j]];
            // The shorter way across.
            let two = if len(sub(at(quad[0]), at(quad[2]))) <= len(sub(at(quad[1]), at(quad[3]))) { [[0, 1, 2], [0, 2, 3]] } else { [[0, 1, 3], [1, 2, 3]] };
            for t in two { self.face(t.map(|k| quad[k]), mat, part) }
        }
        self.touched.resize(self.p.len(), true);
        a.iter().chain(b).for_each(|v| self.touched[*v as usize] = true);
    }

    pub fn face(&mut self, v: [u32; 3], mat: u32, part: u32) {
        let uv = v.map(|v| { let p = self.p[v as usize].at; [p[0], p[2]] });
        self.t.push(Tri { v, mat, part, uv, color: [[255; 4]; 3] });
    }

    /// Which way the points that changed face, by their faces round them.
    pub fn face_anew(&mut self) {
        let mut n = vec![[0f32; 3]; self.p.len()];
        for t in &self.t {
            let at = t.v.map(|v| self.p[v as usize].at);
            for k in 0..3 {
                let (a, b) = (sub(at[(k + 1) % 3], at[k]), sub(at[(k + 2) % 3], at[k]));
                let turn = (dot(a, b) / (len(a) * len(b)).max(1e-20)).clamp(-1., 1.).acos();
                n[t.v[k] as usize] = add(n[t.v[k] as usize], mul(unit(cross(a, b)), turn));
            }
        }
        for (i, p) in self.p.iter_mut().enumerate() { if self.touched[i] || p.up == [0.; 3] { p.up = unit(n[i]) } }
    }

    /// Back into the figure, after what is left of it. `boxed`: its skin has no UVs of its own to keep.
    pub fn onto(mut self, f: &mut Figure, boxed: bool) {
        self.face_anew();
        let mut m = Mesh::from_triangles(self.p.iter().map(|p| p.at).collect(), &self.t.iter().map(|t| t.v).collect::<Vec<_>>());
        if boxed { crate::shapes::lay_box_uv(&mut m, 0, 1., (0., 0.)) } else { m.set_layer("uv", Domain::Corner, Data::V2(Arc::new(self.t.iter().flat_map(|t| t.uv).collect()))) }
        m.set_layer("normal", Domain::Corner, Data::V3(Arc::new(self.t.iter().flat_map(|t| t.v.map(|v| self.p[v as usize].up)).collect())));
        m.set_layer("color", Domain::Corner, Data::Rgba8(Arc::new(self.t.iter().flat_map(|t| t.color).collect())));
        m.set_layer("mat", Domain::Face, Data::U32(Arc::new(self.t.iter().map(|t| t.mat).collect())));
        m.set_layer("part", Domain::Face, Data::U32(Arc::new(self.t.iter().map(|t| t.part).collect())));
        for (k, n) in MARKS.iter().enumerate() {
            if k > 1 && self.p.iter().all(|p| p.crust == [0.; 2]) { continue }
            m.set_layer(n, Domain::Point, Data::F32(Arc::new(self.p.iter().map(|p| if k < 2 { p.mark[k] } else { p.crust[k - 2] }).collect())))
        }
        if self.p.iter().any(|p| p.face.is_some()) {
            for (k, n) in LAYERS.iter().enumerate() { m.set_layer(n, Domain::Point, Data::F32(Arc::new(self.p.iter().map(|p| p.face.unwrap_or(OFF)[k]).collect()))) }
        }
        // The skin first, as it was: what is worn counts on from it.
        let first = m.vertices() as u32;
        let own: Vec<_> = self.p.iter().map(|p| hang_on(p.hang.clone(), 4)).collect();
        m.append(&f.mesh);
        f.skin.splice(0..0, own);
        for (k, s) in f.morphs.iter_mut().enumerate() {
            s.moves.iter_mut().for_each(|x| x.0 += first);
            let own: Vec<(u32, V3)> = self.p.iter().enumerate().filter_map(|(v, p)| p.moves.iter().find(|m| m.0 as usize == k).map(|m| (v as u32, m.1))).filter(|m| len(m.1) > 1e-6).collect();
            s.moves.splice(0..0, own);
        }
        f.mesh = m;
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    /// A flat square of skin, two triangles.
    fn square() -> Soup {
        let p = [[-1f32, -1., 0.], [1., -1., 0.], [1., 1., 0.], [-1., 1., 0.]].map(|at| Point { at, up: [0., 0., 1.], hang: vec![(0, 1.)], ..Default::default() }).to_vec();
        let mut s = Soup { touched: vec![false; 4], p, t: Vec::new() };
        s.face([0, 1, 2], 0, 0);
        s.face([0, 2, 3], 0, 0);
        s
    }

    fn area(s: &Soup) -> f32 {
        s.t.iter().map(|t| { let [a, b, c] = t.v.map(|v| s.p[v as usize].at); cross(sub(b, a), sub(c, a))[2] / 2. }).sum()
    }

    #[test]
    fn a_hole_is_round_and_its_edge_one_ring() {
        let mut s = square();
        s.finer(&|_| 0.1);
        assert!((area(&s) - 4.).abs() < 1e-4 && s.t.len() > 700);
        let l = s.carve(&|p| 0.5 - p.at[0].hypot(p.at[1]));
        assert_eq!(l.len(), 1);
        assert!(l[0].iter().all(|v| (len(s.p[*v as usize].at) - 0.5).abs() < 0.02));
        assert!((area(&s) - (4. - std::f32::consts::PI * 0.25)).abs() < 0.02, "{}", area(&s));
        // Its points go round with the skin on their left: seen from above, clockwise round the hole.
        let turn: f32 = (0..l[0].len()).map(|i| { let (a, b) = (s.p[l[0][i] as usize].at, s.p[l[0][(i + 1) % l[0].len()] as usize].at); a[0] * b[1] - a[1] * b[0] }).sum();
        assert!(turn < 0.);
        // A band from it goes on facing the way the skin does.
        let ring: Vec<u32> = l[0].iter().map(|v| { let p = s.p[*v as usize].clone(); s.push(Point { at: mul(p.at, 0.5), ..p }) }).collect();
        let was = area(&s);
        s.band(&l[0], &ring, 1, 1);
        assert!(area(&s) > was + 0.5);
    }
}
