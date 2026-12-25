//! Pieces buildings are put together from: walls with their doors and windows, arches, columns, stairs,
//! roofs, floors and fences. Each is laid stone by stone and board by board, as large as it is asked
//! for to the millimetre and flush at its ends, so the next piece stands beside it. `age` takes stones
//! off its top, knocks corners and leaves what fell at its foot.

use crate::model::curve::{inner, minus, outer, small};
use crate::model::{Dice, Skin};
use crate::tex::noise;
use relay_mesh::math::{D3, V3};
use relay_mesh::{Data, Domain, Mesh};
use serde::Serialize;
use std::f64::consts::{FRAC_PI_2, PI, TAU};
use std::sync::Arc;

#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Kit {
    /// `wall`, `arch`, .. and which make of it.
    pub what: String,
    pub kind: String,
    /// Along x, y and z.
    pub size: D3,
    pub seed: u64,
    pub age: f64,
    /// Steps, flutes, rails: how many of what it is made of; 0 for its own number.
    pub n: u32,
    /// Doors and windows: the middle along x, how wide, how high and how far up it starts.
    #[serde(skip_serializing_if = "Vec::is_empty")]
    pub open: Vec<[f64; 4]>,
    /// Round over its doors and windows, rather than a lintel.
    pub round: bool,
    /// How high a wall's middle stands over its corners, to meet a roof.
    #[serde(skip_serializing_if = "flat")]
    pub gable: f64,
    /// A fence with a post at its far end too.
    pub end: bool,
    /// How dirty years in a street made a wall, and whether it stands on the ground: [`super::grime`].
    #[serde(skip_serializing_if = "flat")]
    pub grime: f64,
    #[serde(skip_serializing_if = "std::ops::Not::not")]
    pub foot: bool,
}

fn flat(x: &f64) -> bool { *x == 0. }

impl Kit {
    /// How high a wall may stand there.
    fn peak(&self, x: f64) -> f64 {
        self.size[2] - self.gable * (2. * x / self.size[0] - 1.).abs()
    }
}

pub const WALLS: [&str; 6] = ["ashlar", "rubble", "brick", "timber", "planks", "plaster"];
pub const COLUMNS: [&str; 4] = ["doric", "tuscan", "square", "twisted"];
pub const STAIRS: [&str; 3] = ["stone", "wood", "spiral"];
pub const ROOFS: [&str; 3] = ["slate", "shingle", "clay"];
pub const FLOORS: [&str; 3] = ["flagstone", "cobble", "planks"];
pub const FENCES: [&str; 3] = ["picket", "rail", "iron"];

/// The materials of a piece, in the order of its parts.
pub fn mats(what: &str, kind: &str) -> &'static [&'static str] {
    match (what, kind) {
        ("wall", "timber") => &["Plaster", "Wood"],
        ("wall", "planks") => &["Wood"],
        ("wall", "plaster") => &["Plaster", "Stone"],
        ("wall", "brick") => &["Brick", "Mortar", "Stone"],
        ("wall", _) => &["Stone", "Mortar"],
        ("stairs", "wood") | ("floor", "planks") | ("fence", "picket" | "rail") => &["Wood"],
        ("floor", _) => &["Stone", "Mortar"],
        ("roof", "slate") => &["Slate", "Wood"],
        ("roof", "clay") => &["Clay", "Wood"],
        ("roof", _) => &["Wood", "Beams"],
        ("fence", _) => &["Iron"],
        _ => &["Stone"],
    }
}

/// How one stone or board is cut.
#[derive(Clone, Copy)]
pub(super) struct Cut {
    pub bevel: f64,
    /// How far its corners are off, and how far its faces stand out in their middle.
    pub rough: f64,
    pub bulge: f64,
    /// The axis its grain runs along.
    pub grain: usize,
    /// How likely a corner of it is to be broken off.
    pub knock: f64,
}

pub(super) const BOARD: Cut = Cut { bevel: 0.004, rough: 0.0015, bulge: 0., grain: 0, knock: 0.02 };

/// Triangles over an outline that leave out none of its points: one that lies on a line between two others is dropped by the
/// cutting, and the side wall that still has it no longer meets the face. Moved by next to nothing, none does.
fn whole(points: &[[f64; 2]], holes: &[usize]) -> Vec<[u32; 3]> {
    let flat = relay_mesh::tri::polygon(points, holes);
    let all = points.len() + 2 * holes.len() - 2;
    if flat.len() >= all { return flat }
    let far = points.iter().flatten().fold(0f64, |a, x| a.max(x.abs()));
    let mut d = Dice::new(points.len() as u64, 0xF1A7);
    let moved: Vec<[f64; 2]> = points.iter().map(|p| p.map(|x| x + far * d.from(-1e-7, 1e-7))).collect();
    let new = relay_mesh::tri::polygon(&moved, holes);
    if new.len() > flat.len() { new } else { flat }
}

/// What is being built, a skin for each material.
pub(super) struct Works {
    /// Where things are, the same from any distance, and how each is cut.
    pub d: Dice,
    pub cut: Dice,
    pub parts: Vec<Skin>,
    own: Vec<Vec<f32>>,
    pub level: u8,
    /// How far each piece is moved so that it shares no edge with the next, and how many points had been.
    pub apart: f64,
    seen: Vec<usize>,
}

pub(super) type Map<'a> = &'a dyn Fn(D3) -> D3;

impl Works {
    pub fn new(seed: u64, k: u64, level: u8, parts: usize) -> Works {
        Works { d: Dice::new(seed, k), cut: Dice::new(seed, k ^ 0xC07), parts: vec![Skin::default(); parts], own: vec![Vec::new(); parts], level, apart: 0., seen: vec![0; parts] }
    }

    /// What was put in part `p` since is of one piece: a number of its own for the paint.
    pub fn one(&mut self, p: usize) {
        let x = self.cut.next() as f32;
        let n = self.parts[p].tris.len();
        self.own[p].resize(n, x);
        if self.apart > 0. {
            let by: V3 = std::array::from_fn(|_| ((self.cut.next() - 0.5) * 2. * self.apart) as f32);
            let from = self.seen[p];
            for q in &mut self.parts[p].p[from..] { (0..3).for_each(|k| q[k] += by[k]) }
            self.seen[p] = self.parts[p].p.len();
        }
    }

    /// Turned right side out, when where it was put is a mirror's; and made one piece.
    fn settle(&mut self, part: usize, from: usize, about: D3, at: Map) {
        let e = 1e-4;
        let o = at(about);
        let [x, y, z] = [0, 1, 2].map(|k| { let mut p = about; p[k] += e; minus(at(p), o) });
        if inner(outer(x, y), z) < 0. {
            let k = &mut self.parts[part];
            for i in from..k.tris.len() { k.tris[i].swap(1, 2); k.uv.swap(i * 3 + 1, i * 3 + 2) }
        }
        self.one(part);
    }

    /// A pane at `y`, from `lo` to `hi` over x and z: one sheet, seen from both sides.
    pub fn pane(&mut self, part: usize, lo: [f64; 2], hi: [f64; 2], y: f64, at: Map) {
        let k = &mut self.parts[part];
        let id = [[lo[0], lo[1]], [hi[0], lo[1]], [hi[0], hi[1]], [lo[0], hi[1]]].map(|p| (k.point(small(at([p[0], y, p[1]]))), [p[0] as f32, p[1] as f32]));
        k.quad(id.map(|i| i.0), id.map(|i| i.1));
        self.one(part);
    }

    /// A stone or a board from `lo` to `hi`, put where `at` says.
    pub fn block(&mut self, part: usize, lo: D3, hi: D3, c: &Cut, at: Map) {
        let h: D3 = std::array::from_fn(|k| (hi[k] - lo[k]) / 2.);
        if h.iter().any(|x| *x <= 1e-5) { return }
        let mid: D3 = std::array::from_fn(|k| (hi[k] + lo[k]) / 2.);
        let least = h.iter().copied().fold(f64::MAX, f64::min);
        let bevel = c.bevel.min(least * 0.45);
        let rough = c.rough.min(least * 0.35) * if self.level > 0 { 0.5 } else { 1. };
        let shift = [self.cut.next() * 7., self.cut.next() * 7.];
        // Its corners, and how much is off each.
        let mut corner = [[0f64; 3]; 8];
        let mut off = [bevel; 8];
        for i in 0..8 {
            for k in 0..3 { corner[i][k] = (if i >> k & 1 == 1 { h[k] } else { -h[k] }) + self.cut.from(-rough, rough) }
            off[i] = bevel * self.cut.from(0.7, 1.3);
            if self.cut.next() < c.knock { off[i] = (least * self.cut.from(0.15, 0.30 + c.knock)).max(bevel) }
        }
        let bulge = c.bulge * self.cut.from(0.5, 1.3);
        let k = &mut self.parts[part];
        let from = k.tris.len();
        let grain = c.grain;
        let mut put = |poly: &[D3], worn: bool, face: D3| {
            // Which way it looks before it is put in its place lays its UVs.
            let n = outer(minus(poly[1], poly[0]), minus(poly[2], poly[0]));
            let poly: Vec<D3> = if inner(n, face) < 0. { poly.iter().rev().copied().collect() } else { poly.to_vec() };
            let ax = (0..3).max_by(|a, b| face[*a].abs().total_cmp(&face[*b].abs())).unwrap_or(2);
            let u = if ax == grain { (ax + 1) % 3 } else { grain };
            let v = 3 - ax - u;
            let uv = |p: &D3| [(p[u] + shift[0]) as f32, (p[v] + shift[1]) as f32];
            let id: Vec<u32> = poly.iter().map(|p| k.point(small(at(std::array::from_fn(|q| p[q] + mid[q]))))).collect();
            for i in 1..poly.len() - 1 {
                k.tri([id[0], id[i], id[i + 1]], [uv(&poly[0]), uv(&poly[i]), uv(&poly[i + 1])]);
                if worn { if let Some(w) = k.wear.last_mut() { *w = 1. } }
            }
        };
        let sign = |i: usize, a: usize| if i >> a & 1 == 1 { 1. } else { -1. };
        if self.level > 0 || bevel < 1e-5 {
            for a in 0..3 { for s in 0..2 {
                let (u, v) = ((a + 1) % 3, (a + 2) % 3);
                let q = [[0, 0], [1, 0], [1, 1], [0, 1]].map(|[x, y]| corner[s << a | x << u | y << v]);
                let mut face = [0.; 3];
                face[a] = if s == 1 { 1. } else { -1. };
                put(&q, false, face);
            } }
        } else {
            // The point of a corner on the face across `a`.
            let on = |i: usize, a: usize| -> D3 { std::array::from_fn(|k| corner[i][k] - if k == a { 0. } else { sign(i, k) * off[i] }) };
            for a in 0..3 {
                let (u, v) = ((a + 1) % 3, (a + 2) % 3);
                for s in 0..2usize {
                    let q = [[0, 0], [1, 0], [1, 1], [0, 1]].map(|[x, y]: [usize; 2]| on(s << a | x << u | y << v, a));
                    let mut face = [0.; 3];
                    face[a] = if s == 1 { 1. } else { -1. };
                    if bulge > 0. {
                        let mut m: D3 = std::array::from_fn(|k| (q[0][k] + q[1][k] + q[2][k] + q[3][k]) / 4.);
                        m[a] += face[a] * bulge;
                        for i in 0..4 { put(&[q[i], q[(i + 1) % 4], m], false, face) }
                    } else { put(&q, false, face) }
                }
                // The four edges that run along it.
                for (x, y) in [(0usize, 0usize), (1, 0), (0, 1), (1, 1)] {
                    let i = x << u | y << v;
                    let j = i | 1 << a;
                    let mut face = [0.; 3];
                    face[u] = sign(i, u) * 1.01;
                    face[v] = sign(i, v);
                    put(&[on(i, u), on(j, u), on(j, v), on(i, v)], true, face);
                }
            }
            for i in 0..8 { put(&[on(i, 0), on(i, 1), on(i, 2)], true, [sign(i, 0), sign(i, 1), sign(i, 2) * 1.01]) }
        }
        self.settle(part, from, mid, at);
    }

    /// A flat outline with its holes, from `y0` to `y1`: x and z are the outline's.
    pub fn slab(&mut self, part: usize, loops: &[Vec<[f64; 2]>], y0: f64, y1: f64, at: Map) {
        let points: Vec<[f64; 2]> = loops.concat();
        let mut holes = Vec::new();
        let mut n = 0;
        for l in loops { if n > 0 { holes.push(n) } n += l.len() }
        let flat = whole(&points, &holes);
        let k = &mut self.parts[part];
        let from = k.tris.len();
        // All of them go one way round; a sliver alone cannot say which.
        let ccw = flat.iter().map(|t| { let [a, b, c] = t.map(|i| points[i as usize]); (b[0] - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (b[1] - a[1]) }).sum::<f64>() > 0.;
        for (y, front) in [(y0, true), (y1, false)] {
            let id: Vec<u32> = points.iter().map(|p| k.point(small(at([p[0], y, p[1]])))).collect();
            for t in &flat {
                let t = if ccw == front { *t } else { [t[0], t[2], t[1]] };
                k.tri(t.map(|i| id[i as usize]), t.map(|i| points[i as usize].map(|x| x as f32)));
            }
        }
        for (li, l) in loops.iter().enumerate() {
            let area: f64 = (0..l.len()).map(|i| { let (a, b) = (l[i], l[(i + 1) % l.len()]); a[0] * b[1] - b[0] * a[1] }).sum();
            let mut run = 0.;
            for i in 0..l.len() {
                let (a, b) = (l[i], l[(i + 1) % l.len()]);
                let far = (b[0] - a[0]).hypot(b[1] - a[1]);
                let id = [[a[0], y0, a[1]], [b[0], y0, b[1]], [b[0], y1, b[1]], [a[0], y1, a[1]]].map(|p| k.point(small(at(p))));
                let uv = [[run, y0], [run + far, y0], [run + far, y1], [run, y1]].map(|p| p.map(|x| x as f32));
                if (area > 0.) != (li == 0) { k.quad(id, uv) } else { k.quad([id[0], id[3], id[2], id[1]], [uv[0], uv[3], uv[2], uv[1]]) }
                run += far;
            }
        }
        let p = points.first().copied().unwrap_or_default();
        self.settle(part, from, [p[0], (y0 + y1) / 2., p[1]], at);
    }

    /// A strap: a four-cornered section led along a line of them, closed at both ends.
    pub fn strap(&mut self, part: usize, at: &[[D3; 4]], u: &[f64]) {
        let rings: Vec<Vec<V3>> = at.iter().map(|q| q.iter().map(|p| small(*p)).collect()).collect();
        let far = |a: D3, b: D3| inner(minus(b, a), minus(b, a)).sqrt() as f32;
        let mut vs = vec![0f32];
        for i in 0..4 { vs.push(vs[i] + far(at[0][i], at[0][(i + 1) % 4])) }
        let k = &mut self.parts[part];
        let from = k.tris.len();
        k.rings(&rings, &u.iter().map(|x| *x as f32).collect::<Vec<_>>(), &vs, false);
        let square = [[0., 0.], [0.01, 0.], [0.01, 0.01], [0., 0.01]];
        for (at, end) in [(0, false), (rings.len() - 1, true)] { k.cap(&rings[at], &square, end) }
        // Whichever way round it was drawn, it is right side out.
        let mid: D3 = std::array::from_fn(|c| at[0].iter().map(|p| p[c]).sum::<f64>() / 4.);
        let on: D3 = std::array::from_fn(|c| at[1].iter().map(|p| p[c]).sum::<f64>() / 4.);
        let turn = inner(outer(minus(at[0][1], at[0][0]), minus(at[0][2], at[0][0])), minus(on, mid));
        if turn > 0. { for i in from..k.tris.len() { k.tris[i].swap(1, 2); k.uv.swap(i * 3 + 1, i * 3 + 2) } }
        self.one(part);
    }

    /// A profile turned round z: `seg` sides, each row's points put out by `out(angle, row)` times.
    pub fn turned(&mut self, part: usize, prof: &[[f64; 2]], seg: usize, out: &dyn Fn(f64, usize) -> f64, at: Map) {
        let seg = (seg >> self.level).max(6);
        let rings: Vec<Vec<V3>> = prof.iter().enumerate().map(|(i, [r, z])| if *r < 1e-6 { vec![small(at([0., 0., *z]))] } else { (0..seg).map(|j| { let a = -TAU * j as f64 / seg as f64; let r = r * out(a, i); small(at([r * a.cos(), r * a.sin(), *z])) }).collect() }).collect();
        let most = prof.iter().map(|p| p[0]).fold(0., f64::max);
        let mut us = vec![0f32];
        for w in prof.windows(2) { us.push(us[us.len() - 1] + (w[1][0] - w[0][0]).hypot(w[1][1] - w[0][1]) as f32) }
        let vs: Vec<f32> = (0..=seg).map(|j| (TAU * most * j as f64 / seg as f64) as f32).collect();
        let from = self.parts[part].tris.len();
        self.parts[part].rings(&rings, &us, &vs, false);
        self.settle(part, from, [most * 0.1, 0., prof[0][1]], at);
    }

    pub fn mesh(mut self, part: usize) -> Mesh { self.lent(part) }

    /// The mesh of a part, which is empty after.
    pub fn lent(&mut self, part: usize) -> Mesh {
        let k = std::mem::take(&mut self.parts[part]);
        let mut own = std::mem::take(&mut self.own[part]);
        own.resize(k.tris.len(), 0.5);
        // The number of a piece goes with its faces, which `Skin::mesh` welds.
        let mut m = Mesh::from_triangles(k.p, &k.tris);
        m.set_layer("uv", Domain::Corner, Data::V2(Arc::new(k.uv)));
        m.set_layer("wear", Domain::Face, Data::F32(Arc::new(k.wear)));
        if k.softs.iter().any(|s| *s != 0.) { m.set_layer("soft", Domain::Face, Data::F32(Arc::new(k.softs))) }
        m.set_layer("phase", Domain::Face, Data::F32(Arc::new(own)));
        m.weld(1e-7)
    }
}

/// A hole in a wall, with how far its frame reaches round it.
struct Open { x: f64, w: f64, z: f64, h: f64, round: bool, ring: f64 }

impl Open {
    fn spring(&self) -> f64 { if self.round { self.z + self.h - self.w / 2. } else { self.z + self.h } }

    /// What it takes of a course from `z0` to `z1`.
    fn takes(&self, z0: f64, z1: f64) -> Option<[f64; 2]> {
        let half = self.w / 2.;
        if z1 <= self.z + 1e-6 { return None }
        if !self.round { return (z0 < self.z + self.h - 1e-6).then_some([self.x - half, self.x + half]) }
        let up = z0 - self.spring();
        let r = half + self.ring * 0.6;
        if up <= 0. { return Some([self.x - half, self.x + half]) }
        (up < r).then(|| { let w = (r * r - up * up).sqrt(); [self.x - w, self.x + w] })
    }

    fn outline(&self, more: f64, seg: usize) -> Vec<[f64; 2]> {
        let (a, b, z) = (self.x - self.w / 2. - more, self.x + self.w / 2. + more, self.z);
        let top = self.z + self.h + more;
        if !self.round { return vec![[a, z], [b, z], [b, top], [a, top]] }
        let (r, s) = (self.w / 2. + more, self.spring());
        let mut v = vec![[a, z], [b, z]];
        v.extend((0..=seg).map(|i| { let t = PI * i as f64 / seg as f64; [self.x + r * t.cos(), s + r * t.sin()] }));
        v
    }
}

/// What is left of a wall's height over each place, after its years.
fn left(k: &Kit, x: f64) -> f64 {
    if k.age < 0.3 { return k.size[2] + 1. }
    let t = (k.age - 0.3) / 0.7;
    let n = |f: f64, s: u32| noise::smooth([(x * f) as f32, 0.37, 0.], k.seed as u32 ^ s, [0; 3]) as f64;
    k.size[2] * (1.06 - t * (0.42 + 0.75 * n(0.55, 3) + 0.25 * n(1.9, 4))).max(0.12)
}

fn cut_of(kind: &str, age: f64) -> Cut {
    let a = age.clamp(0., 1.);
    match kind {
        "rubble" => Cut { bevel: 0.026 + 0.012 * a, rough: 0.020, bulge: 0.020, grain: 0, knock: 0.12 + 0.3 * a },
        "brick" => Cut { bevel: 0.004 + 0.004 * a, rough: 0.0022 + 0.003 * a, bulge: 0., grain: 0, knock: 0.03 + 0.25 * a },
        _ => Cut { bevel: 0.009 + 0.012 * a, rough: 0.003 + 0.006 * a, bulge: 0.004, grain: 0, knock: 0.03 + 0.30 * a },
    }
}

fn wall(w: &mut Works, k: &Kit) {
    let [lx, ly, lz] = k.size;
    let brick = k.kind == "brick";
    let ring = if brick { 0.22 } else { (0.16 + 0.05 * lz).min(0.34) };
    let opens: Vec<Open> = k.open.iter().map(|[x, ow, h, z]| Open { x: *x, w: *ow, z: *z, h: *h, round: k.round, ring }).collect();
    let flat = |p: D3| p;
    if matches!(k.kind.as_str(), "timber" | "planks") { return framed(w, k, &opens) }
    let seg = [16, 10, 6, 4][w.level.min(3) as usize];
    let stone = cut_of(if brick { "ashlar" } else { &k.kind }, k.age);
    // Its middle, a little behind the faces of its stones: what holds them, and all there is of it from afar.
    let bare = w.level >= 2 || k.kind == "plaster";
    let back = if bare { 0. } else if k.kind == "rubble" { 0.022 } else { 0.010 } * if w.level > 0 { 2. } else { 1. };
    let (core, trim) = match k.kind.as_str() { "plaster" => (0, 1), "brick" => (1, 2), _ => (1, 0) };
    let core = if bare && k.kind != "plaster" { 0 } else { core };
    let courses = courses(w, k);
    // Flush where the next piece stands, however rough its stones.
    let under = |p: D3| { let x = p[0].clamp(0., lx); [x, p[1], p[2].clamp(0., k.peak(x))] };
    let mut tops: Vec<(f64, f64, f64)> = Vec::new();
    let mut laid = Vec::new();
    for (z0, z1, row) in &courses {
        for (x0, x1) in row {
            if left(k, (x0 + x1) / 2.) < (z0 + z1) / 2. { continue }
            tops.push((*x0, *x1, *z1));
            // What its doors, lintels and sills leave of it.
            let mut parts = vec![[*x0, *x1]];
            // As far as the slope of its gable leaves it a hand's height.
            if k.gable > 0. {
                let reach = lx / 2. * (1. - (z0 + 0.05 - (lz - k.gable)).max(0.) / k.gable);
                parts = parts.into_iter().map(|[p, q]| [p.max(lx / 2. - reach), q.min(lx / 2. + reach)]).filter(|[p, q]| q - p > 0.05).collect();
            }
            for o in &opens {
                let mut takes: Vec<[f64; 2]> = o.takes(*z0, *z1).into_iter().collect();
                if !o.round && *z1 > o.z + o.h + 1e-6 && *z0 < o.z + o.h + ring - 1e-6 { 
                    let (a, b, low, high) = (o.x - o.w / 2. - ring * 0.8, o.x + o.w / 2. + ring * 0.8, o.z + o.h, o.z + o.h + ring);
                    // The course goes on below its ends, and over it.
                    let (p, q) = (x0.max(a), x1.min(b));
                    if low - z0 > 0.03 { for (p, q) in [(p, q.min(o.x - o.w / 2.)), (p.max(o.x + o.w / 2.), q)] { if q - p > 0.035 { laid.push((p, q, *z0, low)) } } }
                    if z1 - high > 0.03 && q - p > 0.035 { laid.push((p, q, high, *z1)) }
                    takes.push([a, b]);
                }
                for [a, b] in takes {
                    parts = parts.into_iter().flat_map(|[p, q]| [[p, q.min(a)], [p.max(b), q]]).filter(|[p, q]| q - p > 0.035).collect();
                }
            }
            laid.extend(parts.into_iter().map(|[a, b]| (a, b, *z0, *z1)));
        }
    }
    // The outline of what stands: along its foot, and back over the tops of its stones.
    let n = ((lx / 0.12).ceil() as usize).clamp(8, 400);
    let mut top: Vec<[f64; 2]> = Vec::new();
    if k.age < 0.3 || k.kind == "plaster" && w.level > 1 { top.extend([[lx, lz - k.gable], [lx / 2., lz], [0., lz - k.gable]]);
        if k.gable <= 0. { top.remove(1); }
    } else {
        for i in (0..n).rev() {
            let x = lx * (i as f64 + 0.5) / n as f64;
            let z = tops.iter().filter(|(a, b, _)| *a <= x && x <= *b).map(|t| t.2).fold(0.05, f64::max).min(k.peak(x) - if k.gable > 0. { 0.06 } else { 0. }).max(0.05) - if bare { 0. } else { 0.03 };
            let (a, b) = (lx * (i + 1) as f64 / n as f64, lx * i as f64 / n as f64);
            match top.last_mut() { Some(p) if (p[1] - z).abs() < 1e-6 => *p = [b, z], _ => top.extend([[a, z], [b, z]]) }
        }
    }
    // Doors cut its foot; windows are holes in it.
    let mut foot: Vec<[f64; 2]> = vec![[0., 0.]];
    let mut holes = Vec::new();
    let mut doors: Vec<&Open> = opens.iter().filter(|o| o.z < 0.02).collect();
    doors.sort_by(|a, b| a.x.total_cmp(&b.x));
    let whole = |o: &Open| k.age < 0.3 || (0..=8).all(|i| left(k, o.x + o.w * (i as f64 / 8. - 0.5)) > o.z + o.h + ring + 0.1);
    for o in doors {
        let v = o.outline(-back, seg);
        if whole(o) { foot.push([v[0][0], 0.]); foot.extend(v[2..].iter().rev()); foot.push([v[1][0], 0.]) } else {
            // Its top has fallen: only its sides stand.
            foot.extend([[v[0][0], 0.], [v[0][0], 0.05], [v[1][0], 0.05], [v[1][0], 0.]]);
        }
    }
    for o in opens.iter().filter(|o| o.z >= 0.02 && whole(o)) { holes.push(o.outline(-back, seg)) }
    foot.push([lx, 0.]);
    let mut outline = foot;
    outline.extend(top);
    outline.dedup_by(|a, b| (a[0] - b[0]).abs() < 1e-9 && (a[1] - b[1]).abs() < 1e-9);
    // A fallen door leaves the wall in two: each side of it alone.
    let fallen: Vec<[f64; 2]> = opens.iter().filter(|o| !whole(o)).map(|o| [o.x - o.w / 2., o.x + o.w / 2.]).collect();
    let y = ly / 2. - back;
    if fallen.is_empty() { w.slab(core, &std::iter::once(outline).chain(holes).collect::<Vec<_>>(), -y, y, &flat) } else {
        let mut cuts: Vec<f64> = fallen.iter().flatten().copied().chain([0., lx]).collect();
        cuts.sort_by(f64::total_cmp);
        for c in cuts.as_chunks::<2>().0.iter().filter(|c| c[1] - c[0] > 0.05) {
            let m = (((c[1] - c[0]) / 0.12).ceil() as usize).max(2);
            let mut v = vec![[c[0], 0.], [c[1], 0.]];
            for i in (0..m).rev() {
                let (a, b) = (c[0] + (c[1] - c[0]) * (i + 1) as f64 / m as f64, c[0] + (c[1] - c[0]) * i as f64 / m as f64);
                let x = (a + b) / 2.;
                let z = laid.iter().filter(|t| t.0 <= x && x <= t.1).map(|t| t.3).fold(0.05, f64::max).min(k.peak(x)).max(0.05) - 0.03;
                v.extend([[a, z], [b, z]]);
            }
            v.dedup_by(|a, b| (a[0] - b[0]).abs() < 1e-9 && (a[1] - b[1]).abs() < 1e-9);
            w.slab(core, &[v], -y, y, &flat);
        }
    }
    if !bare {
        let c = cut_of(&k.kind, k.age);
        let out = match k.kind.as_str() { "rubble" => 0.022, "brick" => 0.0025, _ => 0.006 };
        let joint = match k.kind.as_str() { "rubble" => 0.007, "brick" => 0.005, _ => 0.003 };
        for (a, b, z0, z1) in laid {
            let (f, g) = (w.d.from(-out, out), w.d.from(-out, out));
            // Flush with the next piece at its ends.
            let (a, b) = (if a < 1e-6 { 0. } else { a + joint }, if b > lx - 1e-6 { lx } else { b - joint });
            w.block(0, [a, -ly / 2. + f, z0 + joint], [b, ly / 2. + g, z1 - joint], &c, &under);
        }
    }
    // What goes round its doors and windows.
    for o in opens.iter().filter(|o| whole(o)) {
        let proud = 0.022;
        let (y0, y1) = (-ly / 2. - proud, ly / 2. + proud);
        if o.round {
            let r = o.w / 2.;
            let n = (((PI * (r + ring / 2.) / if brick { 0.085 } else { 0.27 }).round() as usize) | 1).max(5);
            let s = o.spring();
            for i in 0..n {
                let key = i == n / 2 && !brick;
                let (a, b) = (PI * i as f64 / n as f64, PI * (i + 1) as f64 / n as f64);
                let more = if key { 0.05 } else if brick { 0. } else { w.d.from(0., 0.02) };
                let map = |p: D3| { let t = p[0] / (r + ring / 2.); [o.x + p[2] * t.cos(), p[1], s + p[2] * t.sin()] };
                let at = r + ring / 2.;
                let part = if brick { 0 } else { trim };
                w.block(part, [a * at + 0.003, y0 - more * 0.4, r], [b * at - 0.003, y1 + more * 0.4, r + ring + more], &Cut { grain: 2, ..if brick { cut_of("brick", k.age) } else { stone } }, &map);
            }
        } else {
            w.block(trim, [o.x - o.w / 2. - ring * 0.8, y0, o.z + o.h], [o.x + o.w / 2. + ring * 0.8, y1, (o.z + o.h + ring).min(lz)], &stone, &flat);
        }
        if o.z >= 0.02 { w.block(trim, [o.x - o.w / 2. - 0.09, y0 - 0.04, o.z - 0.10], [o.x + o.w / 2. + 0.09, y1 + 0.04, o.z], &stone, &flat) }
    }
    if k.age > 0.45 && w.level < 2 && k.kind != "plaster" { fell(w, 0, [0., -ly / 2.], [lx, ly / 2.], (lx * (k.age - 0.4) * 9.) as usize, if brick { [0.21, 0.10, 0.065] } else { [0.36, 0.28, 0.2] }, &cut_of(&k.kind, k.age)) }
}

/// What lies at the foot of a ruin.
fn fell(w: &mut Works, part: usize, lo: [f64; 2], hi: [f64; 2], n: usize, size: D3, c: &Cut) {
    let mut down: Vec<([f64; 2], f64)> = Vec::new();
    for _ in 0..n.min(60) {
        let s = w.d.from(0.35, 1.);
        let h: D3 = size.map(|x| x / 2. * s * w.d.from(0.7, 1.1));
        let r = h[0].hypot(h[1]);
        let mut at = [0.; 2];
        let mut free = false;
        for _ in 0..12 {
            let side = if w.d.next() < 0.6 { -1. } else { 1. };
            let far = r * 1.05 + w.d.next().powi(2) * 0.9;
            at = [w.d.from(lo[0] + r, (hi[0] - r).max(lo[0] + r)), if side < 0. { lo[1] - far } else { hi[1] + far }];
            free = down.iter().all(|(p, q)| (p[0] - at[0]).hypot(p[1] - at[1]) > (q + r) * 0.9);
            if free { break }
        }
        if !free { continue }
        down.push((at, r));
        let (yaw, tip) = (w.d.from(0., TAU), w.d.from(-0.22, 0.22));
        let (sy, cy) = yaw.sin_cos();
        let (st, ct) = tip.sin_cos();
        // Sunk by as much as it is tipped, so that it lies on the ground.
        let up = h[2] * ct.abs() + h[0] * st.abs() - 0.02 * s;
        let map = move |p: D3| { let (x, z) = (p[0] * ct - p[2] * st, p[0] * st + p[2] * ct); [at[0] + x * cy - p[1] * sy, at[1] + x * sy + p[1] * cy, (z + up).max(0.)] };
        w.block(part, h.map(|x| -x), h, &Cut { knock: 0.35, ..*c }, &map);
    }
}

/// A course: from where up to where, and its stones.
type Course = (f64, f64, Vec<(f64, f64)>);

fn courses(w: &mut Works, k: &Kit) -> Vec<Course> {
    let [lx, _, lz] = k.size;
    // Never more than some thousands, however large the wall.
    let many = ((lx * lz) / 220.).max(1.).sqrt();
    let mut out = Vec::new();
    let (high, wide) = match k.kind.as_str() { "brick" => (0.075, [0.225, 0.225]), "rubble" => (0.21, [0.16, 0.46]), _ => (0.31, [0.42, 0.82]) };
    let (high, wide) = if k.kind == "brick" { let m = ((lx * lz) / 60.).max(1.).sqrt(); (high * m, wide.map(|x| x * m)) } else { (high * many, wide.map(|x| x * many)) };
    let n = (lz / high).round().max(1.) as usize;
    let mut zs: Vec<f64> = vec![0.];
    for _ in 0..n { let z = zs[zs.len() - 1]; zs.push(z + if k.kind == "rubble" { w.d.from(0.62, 1.4) } else if k.kind == "brick" { 1. } else { w.d.from(0.92, 1.08) }) }
    let all = zs[n];
    zs.iter_mut().for_each(|z| *z *= lz / all);
    for (i, z) in zs.windows(2).enumerate() {
        let mut xs = vec![0.];
        if k.kind == "brick" {
            let m = (lx / wide[0]).round().max(1.);
            let b = lx / m;
            if i % 2 == 1 { xs.push(b / 2.) }
            while xs[xs.len() - 1] < lx - b * 0.75 { xs.push(xs[xs.len() - 1] + b) }
        } else {
            if i % 2 == 1 { xs.push(wide[0] * w.d.from(0.45, 0.75)) }
            while lx - xs[xs.len() - 1] > wide[1] * 1.25 { let l = w.d.from(wide[0], wide[1]); xs.push(xs[xs.len() - 1] + l) }
            if lx - xs[xs.len() - 1] > wide[1] { let a = xs[xs.len() - 1]; xs.push((a + lx) / 2.) }
        }
        if xs.last().is_some_and(|x| *x < lx - 1e-6) { xs.push(lx) }
        out.push((z[0], z[1], xs.windows(2).map(|x| (x[0], x[1])).filter(|x| x.1 - x.0 > 1e-6).collect()));
    }
    out
}

/// A frame of beams filled with plaster, or boards side by side.
fn framed(w: &mut Works, k: &Kit, opens: &[Open]) {
    let [lx, ly, top] = k.size;
    let lz = top - k.gable;
    let flat = |p: D3| p;
    let under = |p: D3| [p[0], p[1], p[2].min(k.peak(p[0].clamp(0., lx)))];
    let old = k.age;
    if k.kind == "planks" {
        let n = (lx / 0.17).round().max(1.) as usize;
        let t = (ly * 0.45).min(0.03);
        for i in 0..n {
            let (a, b) = (lx * i as f64 / n as f64, lx * (i + 1) as f64 / n as f64);
            let gap = 0.002 + 0.004 * old;
            let mut runs = vec![[0., k.peak(a).max(k.peak(b)) - w.d.next() * 0.03 * (1. + 6. * old)]];
            for o in opens { if a < o.x + o.w / 2. - 0.01 && b > o.x - o.w / 2. + 0.01 { runs = runs.into_iter().flat_map(|[p, q]| [[p, q.min(o.z)], [p.max(o.z + o.h), q]]).filter(|[p, q]| q - p > 0.03).collect() } }
            if w.d.next() < old * 0.18 { continue }
            for [p, q] in runs { let f = w.d.from(-0.004, 0.004); w.block(0, [a + gap, -ly / 2. + f, p], [b - gap, -ly / 2. + t + f, q], &Cut { grain: 2, knock: 0.05 + 0.3 * old, ..BOARD }, &under) }
        }
        // The rails that hold them, broken where a door goes through.
        for z in [lz * 0.14, lz * 0.86] {
            let mut runs = vec![[0., lx]];
            for o in opens { if z + 0.05 > o.z && z - 0.05 < o.z + o.h { runs = runs.into_iter().flat_map(|[p, q]| [[p, q.min(o.x - o.w / 2.)], [p.max(o.x + o.w / 2.), q]]).filter(|[p, q]| q - p > 0.03).collect() } }
            for [p, q] in runs { w.block(0, [p, -ly / 2. + t, z - 0.055], [q, ly / 2., z + 0.055], &BOARD, &flat) }
        }
        return;
    }
    let b = (lz * 0.055).clamp(0.10, 0.22);
    let beam = Cut { bevel: 0.008 + 0.01 * old, rough: 0.005, bulge: 0., grain: 0, knock: 0.04 + 0.15 * old };
    // The fill, behind the faces of the beams.
    let y = ly / 2. - 0.02;
    let mut foot = vec![[0., 0.]];
    let mut holes = Vec::new();
    let mut by: Vec<&Open> = opens.iter().collect();
    by.sort_by(|a, b| a.x.total_cmp(&b.x));
    for o in by { let v = Open { round: false, ..*o }.outline(0., 1); if o.z < 0.02 { foot.extend([[v[0][0], 0.], v[3], v[2], [v[1][0], 0.]]) } else { holes.push(v) } }
    foot.extend([[lx, 0.], [lx, lz]]);
    if k.gable > 0. { foot.push([lx / 2., top]) }
    foot.push([0., lz]);
    w.slab(0, &std::iter::once(foot).chain(holes).collect::<Vec<_>>(), -y, y, &flat);
    let up = Cut { grain: 2, ..beam };
    // Posts: at its ends, beside each opening, and between them no farther apart than a man's reach.
    let mut posts = vec![b / 2., lx - b / 2.];
    for o in opens { posts.extend([o.x - o.w / 2. - b / 2., o.x + o.w / 2. + b / 2.]) }
    posts.retain(|x| *x > 0. && *x < lx);
    posts.sort_by(f64::total_cmp);
    posts.dedup_by(|a, c| (*a - *c).abs() < b);
    let mut more = Vec::new();
    for g in posts.windows(2) {
        if opens.iter().any(|o| o.x > g[0] && o.x < g[1]) { continue }
        let n = ((g[1] - g[0]) / 1.25).ceil() as usize;
        more.extend((1..n).map(|i| g[0] + (g[1] - g[0]) * i as f64 / n as f64));
    }
    posts.extend(more);
    posts.sort_by(f64::total_cmp);
    let doorway = |x0: f64, x1: f64| opens.iter().any(|o| o.z < 0.02 && x0 < o.x && x1 > o.x);
    for x in &posts { let j = w.d.from(-0.006, 0.006); w.block(1, [x - b / 2., -ly / 2. + j, b * 0.9], [x + b / 2., ly / 2. + j, lz - b * 0.9], &up, &flat) }
    // Sill and head beams, the sill broken at a doorway.
    let mut runs = vec![[0., lx]];
    for o in opens.iter().filter(|o| o.z < 0.02) { runs = runs.into_iter().flat_map(|[p, q]| [[p, q.min(o.x - o.w / 2.)], [p.max(o.x + o.w / 2.), q]]).filter(|[p, q]| q - p > 0.05).collect() }
    for [p, q] in runs { w.block(1, [p, -ly / 2. - 0.008, 0.], [q, ly / 2. + 0.008, b], &beam, &flat) }
    w.block(1, [0., -ly / 2. - 0.008, lz - b], [lx, ly / 2. + 0.008, lz], &beam, &flat);
    for o in opens {
        for z in [o.z + o.h + b / 2., o.z - b / 2.] { if z > b && z < lz - b { w.block(1, [o.x - o.w / 2., -ly / 2., z - b / 2.], [o.x + o.w / 2., ly / 2., z + b / 2.], &beam, &flat) } }
    }
    // Under a roof: two beams up its slope and the posts that carry them.
    if k.gable > 0. {
        let l = (lx / 2.).hypot(k.gable);
        let (ux, uz) = (lx / 2. / l, k.gable / l);
        for s in [-1., 1.] {
            let map = move |p: D3| { let x = ux * p[0] - uz * p[2]; [if s < 0. { x } else { lx - x }, p[1], lz + uz * p[0] + ux * p[2]] };
            w.block(1, [0., -ly / 2. - 0.004, -b * 0.85], [l, ly / 2. + 0.004, 0.], &beam, &map);
        }
        for x in [0.25, 0.5, 0.75] { if k.gable > 0.8 || x == 0.5 { w.block(1, [lx * x - b / 2., -ly / 2., lz], [lx * x + b / 2., ly / 2., k.peak(lx * x) - b * 0.7], &up, &flat) } }
    }
    // Rails half way up, and a brace in every other bay, each leaning the other way.
    for (i, g) in posts.windows(2).enumerate() {
        let (a, c) = (g[0] + b / 2., g[1] - b / 2.);
        if c - a < 0.25 || doorway(g[0], g[1]) || opens.iter().any(|o| o.x > g[0] && o.x < g[1]) { continue }
        let mid = lz * 0.5;
        w.block(1, [a, -ly / 2. + 0.004, mid - b * 0.4], [c, ly / 2. - 0.004, mid + b * 0.4], &beam, &flat);
        let (z0, z1) = (b, mid - b * 0.4);
        let (p, q) = if i % 2 == 0 { ([a, z0], [c, z1]) } else { ([c, z0], [a, z1]) };
        let l = (q[0] - p[0]).hypot(q[1] - p[1]);
        let (ux, uz) = ((q[0] - p[0]) / l, (q[1] - p[1]) / l);
        // Its ends run in behind the posts.
        let map = move |v: D3| [p[0] + ux * v[0] - uz * v[2], v[1], p[1] + uz * v[0] + ux * v[2]];
        let s = b * 0.36;
        w.block(1, [s * 0.6, -ly / 2. + 0.008, -s], [l - s * 0.6, ly / 2. - 0.008, s], &beam, &map);
    }
}

fn arch(w: &mut Works, k: &Kit) {
    let [lx, ly, lz] = k.size;
    let c = cut_of("ashlar", k.age);
    let pier = (lx * 0.16).clamp(0.12, 1.2);
    let r = (lx / 2. - pier).max(0.05);
    let ring = (pier * 0.85).min(lz * 0.3);
    let spring = (lz - r - ring).max(lz * 0.1);
    let squash = ((lz - spring - ring) / r).clamp(0.2, 1.6);
    let mid = lx / 2.;
    let flat = |p: D3| p;
    let fallen = k.age > 0.75;
    for s in [-1., 1.] {
        let n = (spring / 0.34).round().max(1.) as usize;
        for i in 0..n {
            let (z0, z1) = (spring * i as f64 / n as f64, spring * (i + 1) as f64 / n as f64);
            if fallen && s > 0. && i > n / 2 { continue }
            // A wider foot, and a band the arch springs from.
            let out = if i == 0 { 0.05 } else if i + 1 == n { 0.035 } else { 0. };
            let split = i % 2 == 0 && pier > 0.3;
            let (a, b) = if s < 0. { (0., pier) } else { (lx - pier, lx) };
            let j = w.d.from(-0.004, 0.004);
            if split { let m = a + (b - a) * w.d.from(0.4, 0.6); w.block(0, [a - out, -ly / 2. - out + j, z0 + 0.003], [m - 0.002, ly / 2. + out + j, z1 - 0.003], &c, &flat); w.block(0, [m + 0.002, -ly / 2. - out - j, z0 + 0.003], [b + out, ly / 2. + out - j, z1 - 0.003], &c, &flat) } else { w.block(0, [a - out, -ly / 2. - out + j, z0 + 0.003], [b + out, ly / 2. + out + j, z1 - 0.003], &c, &flat) }
        }
    }
    let n = ((PI * (r + ring / 2.) / 0.32).round() as usize | 1).max(5);
    let at = r + ring / 2.;
    for i in 0..n {
        if fallen && i < n * 2 / 3 { continue }
        let key = i == n / 2;
        let more = if key { ring * 0.4 } else { 0. };
        let map = |p: D3| { let t = p[0] / at; [mid + p[2] * t.cos(), p[1], spring + p[2] * t.sin() * if p[2] > r + ring * 0.5 { (lz - spring) / (r + ring) } else { squash }] };
        w.block(0, [PI * i as f64 / n as f64 * at + 0.003, -ly / 2. - more * 0.3, r], [PI * (i + 1) as f64 / n as f64 * at - 0.003, ly / 2. + more * 0.3, r + ring], &Cut { grain: 2, ..c }, &map);
    }
    if fallen && w.level < 2 { fell(w, 0, [r, -ly / 2.], [lx, ly / 2.], 9, [0.42, 0.34, 0.3], &c) }
}

fn column(w: &mut Works, k: &Kit) {
    let [lx, _, lz] = k.size;
    let r = lx / 2.;
    let c = cut_of("ashlar", k.age);
    let flat = |p: D3| p;
    // Its parts are shares of how thick it is, as the orders have them.
    let (foot, head) = ((r * 0.55).min(lz * 0.12), (r * 0.75).min(lz * 0.14));
    let shaft = r * 0.78;
    let (z0, z1) = (foot, lz - head);
    let broken = k.age > 0.55;
    let top = if broken { z0 + (z1 - z0) * (1.25 - k.age * 0.9).clamp(0.2, 1.) } else { z1 };
    // Swelling a little a third of the way up, thinner at its neck.
    let wide = |z: f64| { let t = (z - z0) / (z1 - z0); shaft * (1. - 0.17 * t.powf(1.6) + 0.02 * (PI * t).sin()) };
    let plinth = foot * 0.45;
    w.block(0, [-r, -r, 0.], [r, r, plinth], &c, &flat);
    if k.kind == "square" {
        let n = ((z1 - z0) / (r * 1.1)).round().max(1.) as usize;
        for (a, b, o) in [(plinth, foot, 0.90), (z1, z1 + head * 0.4, 0.86), (z1 + head * 0.4, lz, 1.)] { if a < top { w.block(0, [-r * o, -r * o, a], [r * o, r * o, b], &c, &flat) } }
        for i in 0..n {
            let (a, b) = (z0 + (z1 - z0) * i as f64 / n as f64, z0 + (z1 - z0) * (i + 1) as f64 / n as f64);
            if a > top { break }
            let j = w.d.from(-0.004, 0.004);
            w.block(0, [-shaft + j, -shaft - j, a + 0.002], [shaft + j, shaft - j, b - 0.002], &c, &flat);
        }
        if broken { fell(w, 0, [-r, -r], [r, r], 5, [shaft * 1.6, shaft * 1.4, r], &c) }
        return;
    }
    let seg = 96;
    let one = |_: f64, _: usize| 1.;
    // Base: a round moulding, a hollow and a smaller one.
    let mut prof = vec![[0., plinth]];
    let torus = |v: &mut Vec<[f64; 2]>, r: f64, z0: f64, z1: f64| { let h = (z1 - z0) / 2.; for i in 0..=8 { let a = -FRAC_PI_2 + PI * i as f64 / 8.; v.push([r - h + h * a.cos(), z0 + h + h * a.sin()]) } };
    let f = foot - plinth;
    torus(&mut prof, r * 0.99, plinth, plinth + f * 0.45);
    prof.extend([[r * 0.87, plinth + f * 0.52], [r * 0.85, plinth + f * 0.62], [r * 0.88, plinth + f * 0.70]]);
    torus(&mut prof, r * 0.92, plinth + f * 0.70, foot);
    prof.push([0., foot]);
    w.parts[0].soft = false;
    w.turned(0, &prof, seg, &one, &flat);
    // The shaft, in drums.
    let n = ((z1 - z0) / (r * 2.6)).round().max(1.) as usize;
    let flutes = if k.kind == "tuscan" { 0 } else if k.n > 0 { k.n as usize } else { 20 };
    for i in 0..n {
        let (a, b) = (z0 + (z1 - z0) * i as f64 / n as f64 + 0.0012, (z0 + (z1 - z0) * (i + 1) as f64 / n as f64).min(top) - 0.0012);
        if b - a < 0.02 { break }
        let last = broken && b >= top - 1e-3;
        // Their edges have gone round, more with age: the joint between two drums is seen from afar.
        let e = (r * (0.012 + 0.030 * k.age)).max(0.002);
        let rows = 6;
        let mut p = vec![[0., a], [wide(a) - e, a]];
        for j in 0..=rows { let z = a + e + (b - a - 2. * e) * j as f64 / rows as f64; p.push([wide(z), z]) }
        p.extend([[wide(b) - e, b], [0., b]]);
        let rowsn = p.len();
        let turn: f64 = if last || k.age > 0.4 { w.d.from(-0.06, 0.06) } else { 0. };
        let (seed, twist) = (k.seed as u32, k.kind == "twisted");
        let zs: Vec<f64> = p.iter().map(|q| q[1]).collect();
        let flute = |t: f64, row: usize| {
            if flutes == 0 || row == 0 || row + 1 == rowsn { return 1. }
            if twist { return 1. + 0.10 * ((t + zs[row] / r * 0.9) * 3.).cos() }
            // Hollows that meet in sharp edges.
            let x = (t / TAU * flutes as f64).rem_euclid(1.) * 2. - 1.;
            1. - 0.045 * (1. - x * x).max(0.).sqrt() * (20. / flutes as f64).min(2.)
        };
        // Where it broke it is not level.
        let map = |p: D3| { let z = if last && p[2] > a + (b - a) * 0.5 { let t = (p[2] - a - (b - a) * 0.5) / ((b - a) * 0.5); p[2] + t * (b - a).min(r) * 0.4 * noise::smooth([(p[0] / r * 1.7) as f32, (p[1] / r * 1.7) as f32, 0.4], seed ^ 7, [0; 3]) as f64 } else { p[2] }; let (s, c) = turn.sin_cos(); [p[0] * c - p[1] * s, p[0] * s + p[1] * c, z] };
        let around = if twist { 60 } else { (flutes * 6).max(48) };
        w.turned(0, &p, around, &flute, &map);
    }
    if broken { fell(w, 0, [-r, -r], [r, r], 6, [shaft * 1.5, shaft * 1.3, r * 0.9], &c); return }
    // Head: a cushion and a square slab.
    let n = wide(z1);
    let mut prof = vec![[0., z1], [n, z1], [n * 1.05, z1 + head * 0.06], [n * 1.05, z1 + head * 0.14], [n, z1 + head * 0.18], [n * 1.01, z1 + head * 0.26]];
    for i in 0..=6 { let t = i as f64 / 6.; prof.push([n * 1.01 + (r * 0.97 - n) * (t * FRAC_PI_2).sin(), z1 + head * (0.28 + 0.34 * t)]) }
    prof.push([0., z1 + head * 0.62]);
    w.turned(0, &prof, seg, &one, &flat);
    w.block(0, [-r, -r, z1 + head * 0.62], [r, r, lz], &c, &flat);
}

fn stairs(w: &mut Works, k: &Kit) {
    let [lx, ly, lz] = k.size;
    let n = if k.n > 0 { k.n as usize } else { (lz / 0.175).round().max(1.) as usize };
    let (rise, run) = (lz / n as f64, ly / n as f64);
    let c = Cut { bevel: 0.008 + 0.018 * k.age, ..cut_of("ashlar", k.age) };
    let flat = |p: D3| p;
    match k.kind.as_str() {
        "spiral" => {
            let r = lx / 2.;
            let post = (r * 0.13).max(0.05);
            let per = (TAU * r * 0.62 / 0.27).round().clamp(8., 18.);
            for i in 0..n {
                let a = TAU * i as f64 / per;
                let wide = TAU / per * 1.14;
                let at = r * 0.75;
                // A wedge: narrow at the post, wide at the rim.
                let map = |p: D3| { let t = a + p[0] / at; [p[1] * t.cos(), p[1] * t.sin(), p[2]] };
                let half = wide / 2. * at;
                let rows = if w.level == 0 { 2 } else { 1 };
                for q in 0..rows {
                    let (u, v) = (-half + 2. * half * q as f64 / rows as f64, -half + 2. * half * (q + 1) as f64 / rows as f64);
                    w.block(0, [u, post * 0.9, rise * (i + 1) as f64 - rise * 0.62], [v, r, rise * (i + 1) as f64], &Cut { bevel: if rows > 1 { 0.003 } else { c.bevel }, knock: 0., rough: 0., bulge: 0., ..c }, &map);
                }
                w.turned(0, &[[0., rise * i as f64], [post, rise * i as f64 + 0.002], [post, rise * (i + 1) as f64 - 0.002], [0., rise * (i + 1) as f64]], 32, &|_, _| 1., &flat);
            }
        }
        "wood" => {
            let t = 0.038f64.min(rise * 0.4);
            let side = 0.05f64.min(lx * 0.1);
            for i in 0..n {
                let z = rise * (i + 1) as f64;
                if w.d.next() < (k.age - 0.5) * 0.35 { continue }
                w.block(0, [side * 0.4, run * i as f64 - 0.03, z - t], [lx - side * 0.4, run * (i + 1) as f64 + 0.01, z], &Cut { knock: 0.05 + 0.2 * k.age, ..BOARD }, &flat);
            }
            // The two boards that carry them, cut level at the foot and upright at the top.
            for x in [0., lx - side] {
                let d = rise * 1.35;
                let v = vec![[-0.0, 0.], [run * 1.2, 0.], [ly, lz - t - d], [ly, lz - t], [0., rise - t]];
                let map = move |p: D3| [x + p[1], p[0], p[2]];
                w.slab(0, &[v], 0., side, &map);
            }
        }
        _ => {
            for i in 0..n {
                let m = if lx > 1.1 { 1 + (i % 2) + (lx / 1.8) as usize } else { 1 };
                let mut xs = vec![0.];
                for j in 1..m { xs.push(lx * (j as f64 + w.d.from(-0.12, 0.12)) / m as f64) }
                xs.push(lx);
                for x in xs.windows(2) {
                    let j = w.d.from(-0.004, 0.004) * (1. + 2. * k.age);
                    let (a, b) = (if x[0] < 1e-9 { 0. } else { x[0] + 0.0025 }, if x[1] > lx - 1e-9 { lx } else { x[1] - 0.0025 });
                    // Its nose stands out over the one below.
                    w.block(0, [a, run * i as f64 - 0.018 + j, rise * i as f64 + 0.001], [b, if i + 1 == n { ly } else { run * (i + 1) as f64 + run * 0.35 }, rise * (i + 1) as f64 + j * 0.3], &c, &flat);
                }
            }
            // What they lie on.
            if n > 1 {
                let mut v = vec![[run * 0.5, 0.], [ly, 0.], [ly, lz - rise * 0.5]];
                for i in (1..n).rev() { let y = run * i as f64 + run * 0.12; v.extend([[y, rise * i as f64 + rise * 0.5], [y, rise * i as f64 - rise * 0.5]]) }
                v.dedup_by(|a, b| (a[0] - b[0]).abs() < 1e-9 && (a[1] - b[1]).abs() < 1e-9);
                let map = |p: D3| [p[1], p[0], p[2]];
                w.slab(0, &[v], 0.012, lx - 0.012, &map);
            }
        }
    }
}

fn roof(w: &mut Works, k: &Kit) {
    let [lx, ly, lz] = k.size;
    // Its two sides, from the ridge down past the wall.
    let tilt = lz.atan2(ly / 2.);
    let (st, ct) = tilt.sin_cos();
    let eave = 0.28f64.min(ly * 0.12);
    let long = (ly / 2. + eave) / ct;
    let (step, wide, thick) = match k.kind.as_str() { "clay" => (0.30, 0.21, 0.016), "slate" => (0.19, 0.24, 0.009), _ => (0.17, 0.15, 0.014) };
    let big = ((lx * long) / 40.).max(1.).sqrt();
    let (step, wide) = (step * big, wide * big);
    let rows = (long / step).round().max(1.) as usize;
    let step = long / rows as f64;
    let cols = (lx / wide).round().max(1.) as usize;
    let wide = lx / cols as f64;
    let deck = 0.03;
    for s in [-1., 1.] {
        // Along x, down the slope, and out of it.
        let on = move |x: f64, d: f64, up: f64| -> D3 { [x, s * (d * ct + up * st), lz - d * st + up * ct] };
        let on: &dyn Fn(f64, f64, f64) -> D3 = &on;
        // Mirrored for one side: what is put through it must be turned over.
        let map = |p: D3| on(if s > 0. { p[0] } else { lx - p[0] }, p[1], p[2]);
        let grain = Cut { grain: 0, ..BOARD };
        w.block(1, [0., 0., -deck], [lx, long, 0.], &grain, &map);
        if w.level < 2 {
            let n = (lx / 0.7).round().max(1.) as usize;
            for i in 0..=n { let x = (lx - 0.07) * i as f64 / n as f64; w.block(1, [x, 0.02, -deck - 0.12], [x + 0.07, long - 0.03, -deck], &Cut { grain: 1, ..BOARD }, &map) }
        }
        if w.level >= 2 { w.block(0, [0., 0., 0.], [lx, long, thick * 2.], &Cut { bevel: 0., ..grain }, &map); continue }
        for r in 0..rows {
            // From the eave up, each row over the one below it.
            let d1 = long - step * r as f64;
            let d0 = (d1 - step * 1.55).max(0.);
            let half = r % 2 == 1 && k.kind != "clay";
            for c in 0..cols + half as usize {
                let (a, b) = if half { ((wide * (c as f64 - 0.5)).max(0.), (wide * (c as f64 + 0.5)).min(lx)) } else { (wide * c as f64, wide * (c + 1) as f64) };
                if b - a < 0.02 || w.d.next() < (k.age - 0.25).max(0.) * 0.22 { continue }
                let slip = if w.d.next() < k.age * 0.12 { w.d.from(0.02, step * 0.4) } else { w.d.from(-0.006, 0.006) };
                let turn = w.d.from(-0.012, 0.012) * (1. + 5. * k.age);
                let m = (a + b) / 2.;
                let lift = |d: f64| ((d - d0) / (d1 - d0)).clamp(0., 1.5) * thick * 1.6 + 0.001;
                let own = |p: D3| { let (x, d) = (p[0] - m, p[1] - d0); map([m + x - d * turn, d0 + d + x * turn + slip, p[2] + lift(p[1])]) };
                if k.kind == "clay" {
                    // A cover over two troughs: half a pipe, a little narrower at its top end.
                    let seg = if w.level == 0 { 7 } else { 4 };
                    let hw = wide * 0.5;
                    let skin = &mut w.parts[0];
                    skin.soft = true;
                    for (cx, up, hollow) in [(m, wide * 0.02, false), (b, 0., true)] {
                        let ring = |d: f64, t: f64, inner_: f64| -> Vec<V3> { (0..=seg).map(|i| { let q = PI * i as f64 / seg as f64; let rr = hw * 0.62 * t - inner_; let z = if hollow { hw * 0.34 - q.sin() * rr * 0.55 } else { up + hw * 0.30 + q.sin() * rr * 0.75 }; small(own([(cx - q.cos() * rr).clamp(0., lx), d, z.max(0.001)])) }).collect() };
                        let (o0, o1) = (ring(d0, 0.86, 0.), ring(d1, 1., 0.));
                        let (i0, i1) = (ring(d0, 0.86, thick * 0.7), ring(d1, 1., thick * 0.7));
                        let id = [&o0, &o1, &i0, &i1].map(|r| r.iter().map(|p| skin.point(*p)).collect::<Vec<u32>>());
                        let uv = |i: usize, d: f64| [(d - d0) as f32, (i as f64 / seg as f64 * wide * 1.4) as f32];
                        for i in 0..seg {
                            let flip = hollow;
                            let mut q = |v: [u32; 4], t: [[f32; 2]; 4]| if flip { skin.quad([v[0], v[3], v[2], v[1]], [t[0], t[3], t[2], t[1]]) } else { skin.quad(v, t) };
                            q([id[0][i], id[1][i], id[1][i + 1], id[0][i + 1]], [uv(i, d0), uv(i, d1), uv(i + 1, d1), uv(i + 1, d0)]);
                            q([id[1][i], id[3][i], id[3][i + 1], id[1][i + 1]], [uv(i, d1), uv(i, d1 + thick), uv(i + 1, d1 + thick), uv(i + 1, d1)]);
                            if w.level == 0 { q([id[2][i + 1], id[3][i + 1], id[3][i], id[2][i]], [uv(i + 1, d0), uv(i + 1, d1), uv(i, d1), uv(i, d0)]) }
                        }
                    }
                    skin.soft = false;
                    w.one(0);
                } else {
                    let g = 0.0025;
                    let (slate, foot) = (k.kind == "slate", d1 + w.d.from(-0.008, 0.008));
                    w.block(0, [a + if a < 1e-9 { 0. } else { g }, d0, 0.], [b - if b > lx - 1e-9 { 0. } else { g }, foot, thick], &Cut { bevel: if slate { 0.003 } else { 0.004 }, rough: 0.002, bulge: 0., grain: if slate { 0 } else { 1 }, knock: 0.06 + 0.3 * k.age }, &own);
                }
            }
        }
    }
    // Over the ridge.
    let n = (lx / 0.38).round().max(1.) as usize;
    let part = if k.kind == "shingle" { 1 } else { 0 };
    for i in 0..n {
        let (a, b) = (lx * i as f64 / n as f64, lx * (i + 1) as f64 / n as f64);
        for s in [-1., 1.] {
            if w.d.next() < (k.age - 0.4).max(0.) * 0.4 { continue }
            let map = move |p: D3| { let x = if s > 0. { p[0] } else { a + b - p[0] }; [x, s * (p[1] * ct + p[2] * st), lz + 0.022 + thick - p[1] * st + p[2] * ct] };
            w.block(part, [a + 0.002, -0.004, 0.], [b - 0.002, 0.13, 0.018], &Cut { bevel: 0.005, rough: 0.002, ..BOARD }, &map);
        }
    }
}

fn floor(w: &mut Works, k: &Kit) {
    let [lx, ly, t] = k.size;
    let flat = |p: D3| p;
    match k.kind.as_str() {
        "planks" => {
            let n = (ly / 0.16).round().max(1.) as usize;
            for i in 0..n {
                let (a, b) = (ly * i as f64 / n as f64, ly * (i + 1) as f64 / n as f64);
                let mut x = 0.;
                let mut first = true;
                while x < lx - 1e-6 {
                    let l = if first { w.d.from(0.5, 2.2) } else { w.d.from(1.4, 2.8) };
                    first = false;
                    let e = if lx - x - l < 0.4 { lx } else { x + l };
                    let z = w.d.from(-0.0015, 0.0015) * (1. + 4. * k.age);
                    if w.d.next() >= (k.age - 0.4) * 0.3 { w.block(0, [x + if x < 1e-9 { 0. } else { 0.0012 }, a + 0.002, 0.], [e - if e > lx - 1e-9 { 0. } else { 0.0012 }, b - 0.002, t + z], &Cut { bevel: 0.004 + 0.004 * k.age, rough: 0.001, ..BOARD }, &flat) }
                    x = e;
                }
            }
        }
        "cobble" => {
            let s = 0.13 * ((lx * ly) / 9.).max(1.).sqrt();
            let (nx, ny) = ((lx / s).round().max(1.) as usize, (ly / (s * 0.9)).round().max(1.) as usize);
            let (sx, sy) = (lx / nx as f64, ly / ny as f64);
            w.block(1, [0., 0., 0.], [lx, ly, t * 0.72], &Cut { bevel: 0., rough: 0., bulge: 0., grain: 0, knock: 0. }, &flat);
            if w.level >= 2 { return }
            for j in 0..ny {
                let half = j % 2 == 1;
                for i in 0..nx + half as usize {
                    let (a, b) = if half { ((sx * (i as f64 - 0.5)).max(0.), (sx * (i as f64 + 0.5)).min(lx)) } else { (sx * i as f64, sx * (i + 1) as f64) };
                    let (c, d) = (sy * j as f64, sy * (j + 1) as f64);
                    let g = 0.005;
                    let z = t - w.d.next() * 0.012 * (1. + k.age);
                    let turn = w.d.from(-0.10, 0.10);
                    let m = [(a + b) / 2., (c + d) / 2.];
                    let map = move |p: D3| { let (x, y) = (p[0] - m[0], p[1] - m[1]); [(m[0] + x - y * turn).clamp(0., lx), (m[1] + y + x * turn).clamp(0., ly), p[2]] };
                    w.block(0, [a + g, c + g, t * 0.4], [b - g, d - g, z], &Cut { bevel: 0.022 * (s / 0.13), rough: 0.008, bulge: 0.012, grain: 0, knock: 0.05 }, &map);
                }
            }
        }
        _ => {
            let c = Cut { bevel: 0.007 + 0.010 * k.age, rough: 0.004 + 0.008 * k.age, bulge: 0.002, grain: 0, knock: 0.05 + 0.3 * k.age };
            w.block(1, [0., 0., 0.], [lx, ly, t * 0.8], &Cut { bevel: 0., rough: 0., bulge: 0., grain: 0, knock: 0. }, &flat);
            if w.level >= 2 { return }
            let plan = Kit { kind: "ashlar".into(), size: [lx, 1., ly], ..k.clone() };
            let big = Kit { size: [lx / 1.5, 1., ly / 1.5], ..plan };
            for (y0, y1, row) in courses(w, &big) {
                for (x0, x1) in row {
                    let [x0, x1, y0, y1] = [x0, x1, y0, y1].map(|v| v * 1.5);
                    let g = 0.004;
                    let (tip, z) = (w.d.from(-0.004, 0.004) * (1. + 3. * k.age), t - w.d.next() * 0.004 * (1. + 4. * k.age));
                    let m = (x0 + x1) / 2.;
                    let map = move |p: D3| [p[0], p[1], if p[2] > t * 0.5 { p[2] + (p[0] - m) * tip } else { p[2] }];
                    w.block(0, [x0 + if x0 < 1e-9 { 0. } else { g }, y0 + if y0 < 1e-9 { 0. } else { g }, t * 0.3], [x1 - if x1 > lx - 1e-9 { 0. } else { g }, y1 - if y1 > ly - 1e-9 { 0. } else { g }, z], &c, &map);
                }
            }
        }
    }
}

fn fence(w: &mut Works, k: &Kit) {
    let [lx, ly, lz] = k.size;
    let bays = (lx / 2.2).round().max(1.) as usize;
    let flat = |p: D3| p;
    let lean = |w: &mut Works| { let a = w.d.from(-0.05, 0.05) * k.age * 2.5; move |p: D3| [p[0] + p[2] * a, p[1] + p[2] * a * 0.6, p[2]] };
    let old = Cut { knock: 0.05 + 0.3 * k.age, ..BOARD };
    if k.kind == "iron" {
        let bar = (ly * 0.35).clamp(0.008, 0.03);
        let own = Cut { bevel: bar * 0.12, rough: 0., bulge: 0., grain: 2, knock: 0. };
        for i in 0..=bays {
            if i == bays && !k.end { continue }
            let x = lx * i as f64 / bays as f64;
            w.block(0, [x - ly / 2., -ly / 2., 0.], [x + ly / 2., ly / 2., lz * 1.02], &own, &flat);
            w.turned(0, &[[0., lz * 1.02], [ly * 0.62, lz * 1.02 + 0.002], [ly * 0.62, lz * 1.02 + ly * 0.2], [ly * 0.3, lz * 1.02 + ly * 0.3], [ly * 0.52, lz * 1.02 + ly * 0.75], [ly * 0.30, lz * 1.02 + ly * 1.15], [0., lz * 1.02 + ly * 1.3]], 20, &|_, _| 1., &move |p: D3| [p[0] + x, p[1], p[2]]);
        }
        let n = (lx / 0.125).round().max(2.) as usize;
        for z in [lz * 0.12, lz * 0.80] { w.block(0, [0., -bar * 0.9, z - bar * 0.6], [lx, bar * 0.9, z + bar * 0.6], &Cut { grain: 0, ..own }, &flat) }
        for i in 1..n {
            let x = lx * i as f64 / n as f64;
            if (0..=bays).any(|b| (lx * b as f64 / bays as f64 - x).abs() < ly * 0.8) || w.d.next() < (k.age - 0.4) * 0.25 { continue }
            let bent = lean(w);
            let r = bar * 0.5;
            let top = lz * w.d.from(0.985, 1.);
            w.turned(0, &[[0., lz * 0.05], [r, lz * 0.05], [r, top - bar * 4.5], [r * 1.9, top - bar * 4.4], [r * 1.9, top - bar * 3.9], [r, top - bar * 3.8], [r * 2.3, top - bar * 2.5], [0., top]], 10, &|_, _| 1., &|p: D3| { let q = bent([p[0], p[1], p[2]]); [q[0] + x, q[1], q[2]] });
        }
        return;
    }
    let post = (ly * 0.8).clamp(0.04, 0.2);
    for i in 0..=bays {
        if i == bays && !k.end { continue }
        let x = lx * i as f64 / bays as f64;
        let bent = lean(w);
        let top = lz * if k.kind == "picket" { 1.06 } else { 1. };
        w.block(0, [-post / 2., -post / 2., 0.], [post / 2., post / 2., top], &Cut { bevel: 0.012, rough: 0.004, grain: 2, ..old }, &|p: D3| { let q = bent(p); [q[0] + x, q[1], q[2]] });
        if k.kind == "picket" { w.block(0, [-post * 0.62, -post * 0.62, top], [post * 0.62, post * 0.62, top + 0.025], &old, &|p: D3| { let q = bent(p); [q[0] + x, q[1], q[2]] }) }
    }
    if k.kind == "rail" {
        // Split rails, no two of a thickness, run past each post.
        let rails = if k.n > 0 { k.n as usize } else { 3 };
        for b in 0..bays { for r in 0..rails {
            if w.d.next() < (k.age - 0.4) * 0.4 { continue }
            let (x0, x1) = (lx * b as f64 / bays as f64, lx * (b + 1) as f64 / bays as f64);
            let z = lz * (0.28 + 0.62 * r as f64 / (rails - 1).max(1) as f64);
            let (dz, t) = (w.d.from(-0.02, 0.02) - if w.d.next() < k.age * 0.3 { z * 0.6 } else { 0. }, w.d.from(0.035, 0.05));
            let side = if (b + r) % 2 == 0 { -1. } else { 1. };
            let l = x1 - x0;
            let wild = w.d.from(0., 50.);
            let map = move |p: D3| { let u = p[0] / l; [x0 + p[0], p[1] + side * post * 0.55, z + dz * u + p[2] + 0.012 * (u * 5. + wild).sin()] };
            let m = if w.level == 0 { 4 } else { 1 };
            for q in 0..m { w.block(0, [l * q as f64 / m as f64 - if q == 0 { 0.06 } else { 0.004 }, -t * 0.7, -t], [l * (q + 1) as f64 / m as f64 + if q + 1 == m { 0.06 } else { 0.004 }, t * 0.7, t], &Cut { bevel: 0.014, rough: 0.004, bulge: 0., grain: 0, knock: 0. }, &map) }
        } }
        return;
    }
    for z in [lz * 0.22, lz * 0.74] { w.block(0, [0., -0.005, z - 0.04], [lx, 0.03, z + 0.04], &old, &flat) }
    let n = (lx / 0.135).round().max(2.) as usize;
    let wide = lx / n as f64;
    for i in 0..n {
        let x = wide * (i as f64 + 0.5);
        if (0..=bays).any(|b| (lx * b as f64 / bays as f64 - x).abs() < post * 0.5 + wide * 0.2) || w.d.next() < (k.age - 0.3) * 0.35 { continue }
        let hw = wide * 0.36;
        let top = lz * w.d.from(0.985, 1.01);
        let bent = lean(w);
        let (tip, foot) = (hw * 1.1, lz * 0.05);
        // Sawn to a point.
        let own = |p: D3| { let q = bent([p[0], p[1] - 0.018, p[2]]); [q[0] + x, q[1], q[2]] };
        w.slab(0, &[vec![[-hw, foot], [hw, foot], [hw, top - tip], [0., top], [-hw, top - tip]]], -0.0095, 0.0095, &own);
    }
}

pub fn kit(k: &Kit, part: u8, level: u8) -> Result<Mesh, String> {
    let mut w = Works::new(k.seed, 0x4B17, level, mats(&k.what, &k.kind).len());
    match k.what.as_str() {
        "wall" => wall(&mut w, k),
        "arch" => arch(&mut w, k),
        "column" => column(&mut w, k),
        "stairs" => stairs(&mut w, k),
        "roof" => roof(&mut w, k),
        "floor" => floor(&mut w, k),
        _ => fence(&mut w, k),
    }
    Ok(super::grime::lay(w.mesh(part as usize), k, part, level))
}
