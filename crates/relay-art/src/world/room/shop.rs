//! The workbench of `room`: boards, limbs, turned legs, plates with round rims and upholstery, each put in as one
//! piece of its stuff, in the piece of furniture or on one of its doors and drawers.

use crate::model::curve::{bar, even, frames, small, spline};
use crate::model::Skin;
use crate::tex::noise;
use crate::world::kit::{Cut, Works, BOARD};
use relay_mesh::math::{Xf, D3, V3};
use relay_mesh::{Data, Domain, Mesh};
use std::f64::consts::{FRAC_PI_2, PI, TAU};
use std::sync::Arc;

/// Something of it that opens, turns or comes out: a part of its own in the game, its origin on its pivot.
#[derive(Debug, Clone, PartialEq)]
pub struct Mover {
    pub name: String,
    pub at: D3,
    /// The way its hinge points, or the way it slides.
    pub axis: D3,
    pub slides: bool,
    /// How far it goes: degrees, or metres.
    pub most: f64,
}

/// Which of it is wanted: all of it, only what stands still, or one thing that moves, about its own pivot.
#[derive(Debug, Clone, Copy, PartialEq, serde::Serialize)]
pub enum Only { All, Still, Mover(u8) }

struct Group { mat: &'static str, mover: Option<usize> }

pub struct Shop {
    pub(in crate::world) w: Works,
    groups: Vec<Group>,
    pub movers: Vec<Mover>,
    now: Option<usize>,
    only: Only,
    open: f64,
    /// Where what is put in next stands.
    xf: Xf,
    /// The group that goes on, when several pieces are one stuff of no grain.
    turn: usize,
    held: Vec<(&'static str, Option<usize>, usize)>,
    pub(in crate::world) cut: Cut,
    /// Where it shines from, when that is asked for: watts, and whether as a flame.
    pub lit: Option<Vec<(D3, f64, bool)>>,
    /// Where fires burn, and how wide, deep and high.
    pub fires: Vec<(D3, D3)>,
}

pub fn go(x: &Xf, p: D3) -> D3 { std::array::from_fn(|k| x.0[k][0] * p[0] + x.0[k][1] * p[1] + x.0[k][2] * p[2] + x.0[k][3]) }

/// A transform that turns by `deg` about an axis through a point.
pub fn about(at: D3, axis: D3, deg: f64) -> Xf {
    let l = (axis[0] * axis[0] + axis[1] * axis[1] + axis[2] * axis[2]).sqrt().max(1e-12);
    let [x, y, z] = axis.map(|v| v / l);
    let (s, c) = deg.to_radians().sin_cos();
    let t = 1. - c;
    let m = [[t * x * x + c, t * x * y - s * z, t * x * z + s * y], [t * x * y + s * z, t * y * y + c, t * y * z - s * x], [t * x * z - s * y, t * y * z + s * x, t * z * z + c]];
    Xf(std::array::from_fn(|k| [m[k][0], m[k][1], m[k][2], at[k] - (0..3).map(|j| m[k][j] * at[j]).sum::<f64>()]))
}

pub fn at(p: D3) -> Xf { Xf::translate(p) }

pub fn turned(p: D3, rot: D3) -> Xf { Xf::at_rot(p, rot) }

/// Stuffs with a grain: each board of them is a part of its own, so that it runs along the board.
fn grained(mat: &str) -> bool { matches!(mat, "Wood" | "Trim" | "Painted" | "Books" | "Floor") }

/// Stuffs whose pieces differ in tone.
fn several(mat: &str) -> bool { matches!(mat, "Rock" | "Brick" | "Flag" | "Ceil" | "Glazed" | "Panel") }
const HEAPS: usize = 9;

pub const MOST: usize = 255;

/// An outline with round corners, counter-clockwise, about the origin.
pub fn rr(w: f64, d: f64, r: f64, seg: usize) -> Vec<[f64; 2]> {
    let (x, y) = (w / 2., d / 2.);
    let r = r.min(x * 0.999).min(y * 0.999);
    if r < 1e-5 || seg == 0 { return vec![[-x, -y], [x, -y], [x, y], [-x, y]] }
    [(x - r, -y + r, -FRAC_PI_2), (x - r, y - r, 0.), (-x + r, y - r, FRAC_PI_2), (-x + r, -y + r, PI)].into_iter().flat_map(|(cx, cy, a0)| (0..=seg).map(move |i| { let a = a0 + FRAC_PI_2 * i as f64 / seg as f64; [cx + r * a.cos(), cy + r * a.sin()] })).collect()
}

/// A round outline.
pub fn disc(r: f64, seg: usize) -> Vec<[f64; 2]> { (0..seg).map(|i| { let a = TAU * i as f64 / seg as f64; [r * a.cos(), r * a.sin()] }).collect() }

/// A box's outline with its corners cut off, as machines are made.
pub fn cut8(w: f64, d: f64, c: f64) -> Vec<[f64; 2]> { let (x, y) = (w / 2., d / 2.); vec![[-x + c, -y], [x - c, -y], [x, -y + c], [x, y - c], [x - c, y], [-x + c, y], [-x, y - c], [-x, -y + c]] }

/// An outline drawn in by `by`, its corners kept.
pub(super) fn inset(o: &[[f64; 2]], by: f64) -> Vec<[f64; 2]> {
    let n = o.len();
    let dir = |a: [f64; 2], b: [f64; 2]| { let (x, y) = (b[0] - a[0], b[1] - a[1]); let l = x.hypot(y).max(1e-12); [x / l, y / l] };
    (0..n).map(|i| {
        let (p, q) = (dir(o[(i + n - 1) % n], o[i]), dir(o[i], o[(i + 1) % n]));
        let m = [-(p[1] + q[1]), p[0] + q[0]];
        let l = m[0].hypot(m[1]).max(1e-9);
        let m = [m[0] / l, m[1] / l];
        let k = by / (m[0] * -q[1] + m[1] * q[0]).max(0.35);
        [o[i][0] + m[0] * k, o[i][1] + m[1] * k]
    }).collect()
}

/// How a cushion is stuffed.
#[derive(Clone)]
pub struct Pad {
    /// How round its edges are.
    pub r: f64,
    /// How far its top and its sides stand out in their middle.
    pub crown: f64,
    pub bulge: f64,
    /// How far it has been sat in.
    pub sag: f64,
    /// How deep the folds are that run from its corners and seams.
    pub folds: f64,
    /// Buttons that pull it in: where on its top, metres from its middle.
    pub tufts: Vec<[f64; 2]>,
    pub deep: f64,
    /// The stuff of the cord along its seams.
    pub pipe: Option<&'static str>,
    /// How far its two sides come forward of its middle, and how far it stands out low down: a chair's back.
    pub bow: f64,
    pub lumbar: f64,
    /// How far apart lines of stitching run through it, both ways.
    pub quilt: f64,
    /// How round its corners are seen from above; 0 for what suits its edges.
    pub corner: f64,
    /// Twice as many steps round its corners: for a back that stands where its outline is seen.
    pub fine: bool,
}

impl Default for Pad { fn default() -> Pad { Pad { r: 0.03, crown: 0.02, bulge: 0.008, sag: 0., folds: 0.0035, tufts: Vec::new(), deep: 0.02, pipe: None, bow: 0., lumbar: 0., quilt: 0., corner: 0., fine: false } } }

impl Shop {
    pub fn new(seed: u64, level: u8, only: Only, open: f64, apart: f64) -> Shop {
        let mut w = Works::new(seed, 0x4007, level, MOST);
        w.apart = apart;
        Shop { w, groups: Vec::new(), movers: Vec::new(), now: None, only, open, xf: Xf::IDENTITY, turn: 0, held: Vec::new(), cut: BOARD, lit: None, fires: Vec::new() }
    }

    pub fn level(&self) -> u8 { self.w.level }

    /// How many heaps there are: something that goes on from piece to piece.
    pub fn groups_so_far(&self) -> usize { self.groups.len() }

    /// So many steps of something round, fewer from afar.
    pub fn seg(&self, n: usize) -> usize { (n >> self.w.level).max(if n >= 16 { 6 } else { 3 }) }

    /// Puts in what `f` makes at a place of its own.
    pub fn on(&mut self, x: Xf, f: impl FnOnce(&mut Shop)) {
        let was = self.xf;
        self.xf = was.then_after(&x);
        f(self);
        self.xf = was;
    }

    /// What `f` makes goes with a door, a drawer or a wheel. `at` and `axis` are as the piece stands.
    pub fn moves(&mut self, m: Mover, f: impl FnOnce(&mut Shop)) {
        self.movers.push(m);
        let was = self.now.replace(self.movers.len() - 1);
        f(self);
        self.now = was;
    }

    fn pose(&self, mover: Option<usize>) -> Xf {
        let Some(k) = mover else { return self.xf };
        let m = &self.movers[k];
        let p = match self.only {
            Only::Mover(_) => Xf::translate(m.at.map(|x| -x)),
            _ if m.slides => { let far = m.most * self.open; Xf::translate(m.axis.map(|x| x * far)) }
            _ => about(m.at, m.axis, m.most * self.open),
        };
        p.then_after(&self.xf)
    }

    fn group(&mut self, mat: &'static str) -> usize {
        // Stones are of a few tones: each goes to the next of as many heaps.
        if several(mat) {
            let mine: Vec<usize> = self.groups.iter().enumerate().filter(|(_, g)| g.mat == mat && g.mover == self.now).map(|(i, _)| i).collect();
            self.turn += 1;
            if mine.len() >= HEAPS { return mine[(self.turn * 7 + self.turn / 5) % HEAPS] }
            if self.groups.len() + 8 > MOST { if let Some(g) = mine.first() { return *g } }
        } else if mat == "Books" && self.groups.len() + 40 > MOST {
            // No room for each to be its own: it takes the colour of one there is.
            let mine: Vec<usize> = self.groups.iter().enumerate().filter(|(_, g)| g.mat == mat && g.mover == self.now).map(|(i, _)| i).collect();
            self.turn += 1;
            if !mine.is_empty() { return mine[(self.turn * 7) % mine.len()] }
        } else if !grained(mat) || self.groups.len() + 24 > MOST {
            if let Some(g) = self.held.iter().find(|h| h.0 == mat && h.1 == self.now) { return g.2 }
        }
        self.groups.push(Group { mat, mover: self.now });
        let g = (self.groups.len() - 1).min(MOST - 1);
        if !self.held.iter().any(|h| h.0 == mat && h.1 == self.now) { self.held.push((mat, self.now, g)) }
        g
    }

    /// The same for a sheet, which has no inside: `f` lays it the right way round itself.
    pub fn skin_of(&mut self, mat: &'static str, f: impl FnOnce(&mut Skin, &dyn Fn(D3) -> V3)) {
        let g = self.group(mat);
        let x = self.pose(self.now);
        f(&mut self.w.parts[g], &|p| small(go(&x, p)));
        self.w.one(g);
    }

    /// Runs `f` on the skin of a stuff and turns what it made right side out.
    fn skin(&mut self, mat: &'static str, f: impl FnOnce(&mut Skin, &dyn Fn(D3) -> V3)) {
        let g = self.group(mat);
        let x = self.pose(self.now);
        let from = self.w.parts[g].tris.len();
        f(&mut self.w.parts[g], &|p| small(go(&x, p)));
        let k = &mut self.w.parts[g];
        let mid = k.tris.get(from).map(|t| k.p[t[0] as usize]).unwrap_or_default();
        let vol: f64 = k.tris[from..].iter().map(|t| { let [a, b, c] = t.map(|i| std::array::from_fn::<f64, 3, _>(|q| (k.p[i as usize][q] - mid[q]) as f64)); a[0] * (b[1] * c[2] - b[2] * c[1]) + a[1] * (b[2] * c[0] - b[0] * c[2]) + a[2] * (b[0] * c[1] - b[1] * c[0]) }).sum();
        if vol < 0. { for i in from..k.tris.len() { k.tris[i].swap(1, 2); k.uv.swap(i * 3 + 1, i * 3 + 2) } }
        self.w.one(g);
    }

    /// A board, its edges broken as a plane leaves them.
    pub fn board(&mut self, mat: &'static str, lo: D3, hi: D3) { let c = self.cut; self.block(mat, lo, hi, &c) }

    pub(in crate::world) fn block(&mut self, mat: &'static str, lo: D3, hi: D3, c: &Cut) {
        let g = self.group(mat);
        let x = self.pose(self.now);
        let long = (0..3).max_by(|a, b| (hi[*a] - lo[*a]).total_cmp(&(hi[*b] - lo[*b]))).unwrap_or(0);
        self.w.block(g, lo, hi, &Cut { grain: long, ..*c }, &|p| go(&x, p));
    }

    /// A row of boards side by side along `across`, `n` of them, some shorter than others by up to `off`.
    #[allow(clippy::too_many_arguments)]
    pub fn boards(&mut self, mat: &'static str, lo: D3, hi: D3, across: usize, n: usize, gap: f64, off: f64) {
        let along = (0..3).filter(|k| *k != across).max_by(|a, b| (hi[*a] - lo[*a]).total_cmp(&(hi[*b] - lo[*b]))).unwrap_or(0);
        // No two of one width.
        let mut edge = vec![0.];
        for _ in 0..n { let l = edge[edge.len() - 1]; edge.push(l + self.w.d.from(0.85, 1.15)) }
        let whole = edge[n];
        for i in 0..n {
            let (mut a, mut b) = (lo, hi);
            let wide = hi[across] - lo[across];
            a[across] = lo[across] + wide * edge[i] / whole + if i > 0 { gap / 2. } else { 0. };
            b[across] = lo[across] + wide * edge[i + 1] / whole - if i + 1 < n { gap / 2. } else { 0. };
            a[along] += self.w.d.from(0., off);
            b[along] -= self.w.d.from(0., off);
            self.board(mat, a, b);
        }
    }

    /// A flat thing of any outline from `z0` to `z1`, its rims rounded by `r` above and `under` below.
    pub fn plate(&mut self, mat: &'static str, o: &[[f64; 2]], z0: f64, z1: f64, r: f64, under: f64) {
        // Drawn the other way round it would be inside out at its ends.
        let area: f64 = (0..o.len()).map(|i| { let (a, b) = (o[i], o[(i + 1) % o.len()]); a[0] * b[1] - b[0] * a[1] }).sum();
        let turned: Vec<[f64; 2]>;
        let o = if area < 0. { turned = o.iter().rev().copied().collect(); &turned[..] } else { o };
        let half = (z1 - z0) / 2.;
        let (r, under) = (r.min(half * 0.98), under.min(half * 0.98));
        let fine = match r.max(under) { x if x < 0.0025 => 1, x if x < 0.012 => 2, x if x < 0.03 => 4, _ => 6 };
        let seg = if self.w.level > 1 { 0 } else { fine >> self.w.level };
        let mut at: Vec<(f64, f64)> = Vec::new();
        let step = |r: f64, z: f64, up: f64| -> Vec<(f64, f64)> { if seg == 0 || r < 1e-5 { return vec![(0., z)] } (0..=seg).map(|j| { let a = FRAC_PI_2 * j as f64 / seg as f64; (r * (1. - a.sin()), z + up * r * (1. - a.cos())) }).collect() };
        at.extend(step(under, z0, 1.));
        at.extend(step(r, z1, -1.).into_iter().rev());
        let flat: Vec<Vec<[f64; 2]>> = at.iter().map(|(by, _)| if *by > 1e-6 { inset(o, *by) } else { o.to_vec() }).collect();
        let mut us = vec![0f32];
        for w in at.windows(2) { us.push(us[us.len() - 1] + (w[1].0 - w[0].0).hypot(w[1].1 - w[0].1) as f32) }
        let mut vs = vec![0f32];
        for i in 0..o.len() { let (a, b) = (o[i], o[(i + 1) % o.len()]); vs.push(vs[i] + (b[0] - a[0]).hypot(b[1] - a[1]) as f32) }
        self.skin(mat, |k, x| {
            let rings: Vec<Vec<V3>> = flat.iter().zip(&at).map(|(l, (_, z))| l.iter().map(|p| x([p[0], p[1], *z])).collect()).collect();
            let from = k.tris.len();
            k.rings(&rings, &us, &vs, false);
            let last = rings.len() - 1;
            k.cap(&rings[0], &flat[0], false);
            k.cap(&rings[last], &flat[last], true);
            // The rim is what hands and cloth rub.
            for w in &mut k.wear[from..] { if r > 1e-4 { *w = 0.35 } }
        });
    }

    /// A box with round corners and rims, from corner to corner.
    pub fn soft_box(&mut self, mat: &'static str, lo: D3, hi: D3, corner: f64, r: f64) {
        let mid = [(lo[0] + hi[0]) / 2., (lo[1] + hi[1]) / 2., 0.];
        let n = self.seg(if corner < 0.012 { 2 } else if corner < 0.05 { 5 } else { 9 });
        let o = rr(hi[0] - lo[0], hi[1] - lo[1], corner, n);
        self.on(at(mid), |s| s.plate(mat, &o, lo[2], hi[2], r, r));
    }

    /// A panel that stands: a rounded outline over x and z, `t` thick, its front at `y`.
    #[allow(clippy::too_many_arguments)]
    pub fn front(&mut self, mat: &'static str, lo: [f64; 2], hi: [f64; 2], y: f64, t: f64, corner: f64, r: f64) {
        let n = self.seg(if corner < 0.012 { 2 } else { 5 });
        let o = rr(hi[0] - lo[0], hi[1] - lo[1], corner, n);
        self.on(turned([(lo[0] + hi[0]) / 2., y, (lo[1] + hi[1]) / 2.], [90., 0., 0.]), |s| s.plate(mat, &o, -t, 0., r, r * 0.4));
    }

    /// A frame round a panel: four rails `w` wide with a hole between them, standing, its front at `y`.
    pub fn framed(&mut self, mat: &'static str, lo: [f64; 2], hi: [f64; 2], y: f64, t: f64, w: f64) {
        self.board(mat, [lo[0], y, lo[1]], [lo[0] + w, y + t, hi[1]]);
        self.board(mat, [hi[0] - w, y, lo[1]], [hi[0], y + t, hi[1]]);
        self.board(mat, [lo[0] + w, y, lo[1]], [hi[0] - w, y + t, lo[1] + w]);
        self.board(mat, [lo[0] + w, y, hi[1] - w], [hi[0] - w, y + t, hi[1]]);
    }

    /// The profile of something turned: each run of points is one curve, and between two runs is a sharp line. Close steps
    /// where it bends, none where it is straight.
    pub fn runs(&self, runs: &[&[[f64; 2]]]) -> Vec<[f64; 2]> {
        let near = 0.00035 * f64::from(1u32 << (2 * self.w.level.min(3)));
        let mut out: Vec<[f64; 2]> = Vec::new();
        for r in runs {
            let p: Vec<[f64; 2]> = crate::model::curve::spline(&r.iter().map(|q| [q[0], 0., q[1]]).collect::<Vec<D3>>(), false, 12).iter().map(|q| [q[0].max(0.), q[2]]).collect();
            // Of its points those stay without which the line would be off by more than `near`.
            let mut keep = vec![false; p.len()];
            let mut todo = vec![(0, p.len() - 1)];
            while let Some((a, b)) = todo.pop() {
                (keep[a], keep[b]) = (true, true);
                let e = [p[b][0] - p[a][0], p[b][1] - p[a][1]];
                let l = e[0].hypot(e[1]).max(1e-9);
                let off = |i: usize| ((p[i][0] - p[a][0]) * e[1] - (p[i][1] - p[a][1]) * e[0]).abs() / l;
                if let Some(m) = (a + 1..b).max_by(|i, j| off(*i).total_cmp(&off(*j))).filter(|m| off(*m) > near) { todo.push((a, m)); todo.push((m, b)) }
            }
            out.extend(p.iter().zip(&keep).filter(|q| *q.1).map(|q| *q.0));
        }
        out.dedup_by(|a, b| (a[0] - b[0]).hypot(a[1] - b[1]) < 1e-6);
        out
    }

    /// Turned on a lathe round z; the profile goes out and up from its foot.
    pub fn turned(&mut self, mat: &'static str, prof: &[[f64; 2]], seg: usize) {
        let g = self.group(mat);
        let x = self.pose(self.now);
        self.w.parts[g].soft = false;
        // Closed at both its ends.
        let mut p = prof.to_vec();
        if p[0][0] > 1e-6 { p.insert(0, [0., p[0][1]]) }
        let l = p[p.len() - 1];
        if l[0] > 1e-6 { p.push([0., l[1]]) }
        self.w.turned(g, &p, seg, &|_, _| 1., &|q| go(&x, q));
    }

    /// A round bar through places, `r` thick, or as `r` says of 0 to 1 along it.
    pub fn bar(&mut self, mat: &'static str, pts: &[D3], r: f64, seg: usize) { self.taper(mat, pts, &|_| r, seg) }

    pub fn taper(&mut self, mat: &'static str, pts: &[D3], r: &dyn Fn(f64) -> f64, seg: usize) {
        let seg = self.seg(seg);
        let f = frames(pts, false, None);
        if f.len() < 2 { return }
        let whole = f[f.len() - 1].run.max(1e-9);
        self.skin(mat, |k, x| {
            // Its ends a little round.
            let (a, b) = (f[0], f[f.len() - 1]);
            let (r0, r1) = (r(0.), r(1.));
            let mut fr = vec![(a.at, a.x, a.y)];
            let mut rs = vec![r0 * 0.7];
            let mut us = vec![0f32];
            let e = |q: &crate::model::curve::Frame, by: f64| std::array::from_fn(|c| q.at[c] + q.t[c] * by);
            fr.push((e(&a, r0 * 0.3), a.x, a.y)); rs.push(r0); us.push((r0 * 0.4) as f32);
            for q in &f[1..f.len() - 1] { fr.push((q.at, q.x, q.y)); rs.push(r(q.run / whole)); us.push(q.run as f32) }
            fr.push((e(&b, -r1 * 0.3), b.x, b.y)); rs.push(r1); us.push((whole - r1 * 0.3) as f32);
            fr.push((b.at, b.x, b.y)); rs.push(r1 * 0.7); us.push(whole as f32);
            let put: Vec<(D3, D3, D3)> = fr;
            let first = k.p.len();
            bar(k, &put, &rs, seg, &us, 0., true, false);
            for p in &mut k.p[first..] { *p = x(p.map(f64::from)) }
        });
    }

    /// A bent bar that keeps one thickness all round and is closed on itself.
    pub fn hoop(&mut self, mat: &'static str, pts: &[D3], r: f64, seg: usize) {
        let seg = self.seg(seg);
        let f = frames(pts, true, None);
        self.skin(mat, |k, x| {
            let put: Vec<(D3, D3, D3)> = f.iter().map(|f| (f.at, f.x, f.y)).collect();
            let us: Vec<f32> = f.iter().map(|f| f.run as f32).chain(std::iter::once(f[f.len() - 1].run as f32 + 0.05)).collect();
            let first = k.p.len();
            bar(k, &put, &vec![r; put.len()], seg, &us, 0., false, true);
            for p in &mut k.p[first..] { *p = x(p.map(f64::from)) }
        });
    }

    /// A shaped limb: a section with round corners led along a smooth line, `size` (across, up) at even places on it.
    /// `up`: which way its second size points all the way.
    pub fn limb(&mut self, mat: &'static str, pts: &[D3], size: &[[f64; 2]], round: f64, up: D3) {
        let straight = pts.len() == 2;
        let line = if straight { pts.to_vec() } else { spline(pts, false, if self.w.level > 1 { 3 } else { 8 }) };
        let n = if straight { size.len().max(2) } else { (line.len()).clamp(4, 40) >> self.w.level.min(2) };
        let line = even(&line, n.max(2), false);
        let f = frames(&line, false, Some(up));
        if f.len() < 2 { return }
        let m = f.len() - 1;
        let of = |t: f64| -> [f64; 2] { let q = t * (size.len() - 1) as f64; let i = (q as usize).min(size.len().saturating_sub(2)); let t = q - i as f64; let (a, b) = (size[i], size[(i + 1).min(size.len() - 1)]); [a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t] };
        let corner = if self.w.level > 1 { 0 } else if round > 0.6 { 4 } else { 2 } >> self.w.level;
        let shape = |s: [f64; 2], by: f64| rr((s[0] - by).max(1e-4), (s[1] - by).max(1e-4), (s[0].min(s[1]) / 2. * round).max(if corner > 0 { 2e-4 } else { 0. }), corner);
        let whole = f[m].run;
        self.skin(mat, |k, x| {
            let mut rings: Vec<Vec<V3>> = Vec::new();
            let mut us = Vec::new();
            let mut ends = Vec::new();
            for (i, q) in f.iter().enumerate() {
                let s = of(q.run / whole.max(1e-9));
                let e = (s[0].min(s[1]) * 0.12).min(0.004);
                let mut add = |by: f64, along: f64| {
                    let o = shape(s, by);
                    rings.push(o.iter().map(|p| { let w = q.put(p[0], p[1]); x(std::array::from_fn(|c| w[c] + q.t[c] * along)) }).collect());
                    us.push((q.run + along) as f32);
                    ends.push(o);
                };
                if i == 0 { add(e * 2., 0.); add(0., e) } else if i == m { add(0., -e); add(e * 2., 0.) } else { add(0., 0.) }
            }
            let o = &ends[ends.len() / 2];
            let mut vs = vec![0f32];
            for i in 0..o.len() { let (a, b) = (o[i], o[(i + 1) % o.len()]); vs.push(vs[i] + (b[0] - a[0]).hypot(b[1] - a[1]) as f32) }
            k.rings(&rings, &us, &vs, false);
            let l = rings.len() - 1;
            k.cap(&rings[0], &ends[0], false);
            k.cap(&rings[l], &ends[l], true);
        });
    }

    /// A skin over closed lines of places, one after the other, shut at both its ends: a panel's front, a cut stone.
    pub fn shell(&mut self, mat: &'static str, lines: &[Vec<D3>]) {
        self.skin(mat, |k, x| {
            let n = lines[0].len();
            let far = |a: D3, b: D3| ((a[0] - b[0]).powi(2) + (a[1] - b[1]).powi(2) + (a[2] - b[2]).powi(2)).sqrt() as f32;
            let mut us = vec![0f32];
            for w in lines.windows(2) { us.push(us[us.len() - 1] + far(w[0][0], w[1][0])) }
            let mut vs = vec![0f32];
            for i in 0..n { vs.push(vs[i] + far(lines[0][i], lines[0][(i + 1) % n])) }
            let rings: Vec<Vec<V3>> = lines.iter().map(|l| l.iter().map(|p| x(*p)).collect()).collect();
            k.rings(&rings, &us, &vs, false);
            for (l, end) in [(0, false), (lines.len() - 1, true)] {
                // Flat on the two ways it is widest.
                let q = &lines[l];
                let wide = |c: usize| q.iter().map(|p| p[c]).fold(f64::MIN, f64::max) - q.iter().map(|p| p[c]).fold(f64::MAX, f64::min);
                let thin = (0..3).min_by(|a, b| wide(*a).total_cmp(&wide(*b))).unwrap_or(2);
                let (u, v) = ((thin + 1) % 3, (thin + 2) % 3);
                let flat: Vec<[f64; 2]> = q.iter().map(|p| [p[u], p[v]]).collect();
                let area: f64 = (0..n).map(|i| flat[i][0] * flat[(i + 1) % n][1] - flat[(i + 1) % n][0] * flat[i][1]).sum();
                // Wound with the skin whichever way its line goes.
                let flat = if area < 0. { flat.iter().map(|p| [-p[0], p[1]]).collect() } else { flat };
                k.cap(&rings[l], &flat, end);
            }
        });
    }

    /// A place it gives light from.
    pub fn burns(&mut self, at: D3, size: D3) { let x = self.pose(self.now); self.fires.push((go(&x, at), size)) }

    pub fn shines(&mut self, p: D3, watts: f64, flame: bool) {
        let at = go(&self.pose(self.now), p);
        if let Some(l) = &mut self.lit { l.push((at, watts, flame)) }
    }

    /// Closed lines joined one to the next and the last to the first: a hoop, a lampshade with two sides.
    pub fn tube_of(&mut self, mat: &'static str, lines: &[Vec<D3>]) {
        self.skin(mat, |k, x| {
            let (n, m) = (lines[0].len(), lines.len());
            let far = |a: D3, b: D3| ((a[0] - b[0]).powi(2) + (a[1] - b[1]).powi(2) + (a[2] - b[2]).powi(2)).sqrt() as f32;
            let mut us = vec![0f32];
            for i in 0..m { us.push(us[i] + far(lines[i][0], lines[(i + 1) % m][0])) }
            let mut vs = vec![0f32];
            for i in 0..n { vs.push(vs[i] + far(lines[0][i], lines[0][(i + 1) % n])) }
            let rings: Vec<Vec<V3>> = lines.iter().map(|l| l.iter().map(|p| x(*p)).collect()).collect();
            k.rings(&rings, &us, &vs, true);
        });
    }

    /// A flat ring lying on z.
    pub fn ring_of(&mut self, mat: &'static str, r0: f64, r1: f64, z0: f64, z1: f64) {
        let n = self.seg(48);
        let l = |r: f64, z: f64| -> Vec<D3> { disc(r, n).iter().map(|q| [q[0], q[1], z]).collect() };
        self.tube_of(mat, &[l(r0, z0), l(r1, z0), l(r1, z1), l(r0, z1)]);
    }

    /// A flat slab of any outline with holes through it.
    pub fn holed(&mut self, mat: &'static str, outer: &[[f64; 2]], holes: &[Vec<[f64; 2]>], z0: f64, z1: f64) {
        let g = self.group(mat);
        let x = self.pose(self.now);
        let loops: Vec<Vec<[f64; 2]>> = std::iter::once(outer.to_vec()).chain(holes.iter().cloned()).collect();
        // The outline lies on x and y here, where a wall's is over x and z.
        self.w.slab(g, &loops, -z1, -z0, &|p| go(&x, [p[0], p[2], -p[1]]));
    }

    /// A trough with a round rim, its floor `deep` under it and its walls `t` thick; open above.
    #[allow(clippy::too_many_arguments)]
    pub fn basin(&mut self, mat: &'static str, w: f64, d: f64, z0: f64, z1: f64, t: f64, deep: f64, r: f64) {
        let n = self.seg(6);
        let l = |by: f64, r: f64, z: f64| -> Vec<D3> { rr(w - 2. * by, d - 2. * by, r.max(0.004), n).iter().map(|q| [q[0], q[1], z]).collect() };
        let e = (t * 0.35).min(0.012);
        let f = z1 - deep;
        self.shell(mat, &[l(e * 0.6, r, z0), l(0., r, z0 + e * 0.6), l(0., r, z1 - e), l(e * 0.3, r, z1 - e * 0.3), l(e, r, z1), l(t - e, r * 0.9, z1), l(t - e * 0.3, r * 0.9, z1 - e * 0.3), l(t, r * 0.9, z1 - e), l(t + 0.006, r * 1.2, f + 0.03), l(t + 0.012, r * 1.4, f + 0.012), l(t + 0.030, r * 1.4, f)]);
    }

    /// A chain from place to place: links of wire `r` thick and `long` long, every other one turned.
    pub fn chain(&mut self, mat: &'static str, a: D3, b: D3, r: f64, long: f64) {
        let l = crate::model::curve::long(crate::model::curve::minus(b, a));
        if self.w.level > 1 { self.bar(mat, &[a, crate::model::curve::between(a, b, 0.5), b], r, 6); return }
        let step = long - 2.6 * r;
        let n = (l / step).round().max(1.) as usize;
        let t = crate::model::curve::way(crate::model::curve::minus(b, a));
        let y = crate::model::curve::upright(t);
        let x = crate::model::curve::outer(y, t);
        for k in 0..n {
            let c = crate::model::curve::between(a, b, (k as f64 + 0.5) / n as f64);
            let side = if k % 2 == 0 { x } else { y };
            let half = long / 2. - r * 1.7;
            let m = if self.w.level > 0 { 8 } else { 14 };
            let pts: Vec<D3> = (0..m).map(|i| { let q = TAU * (i as f64 + 0.5) / m as f64; let (s, c0) = q.sin_cos(); std::array::from_fn(|j| c[j] + t[j] * (c0.signum() * half + r * 1.7 * c0) + side[j] * r * 1.8 * s) }).collect();
            self.hoop(mat, &pts, r, 6);
        }
    }

    /// A sheet of cloth laid over a net of places, `t` thick, its rim closed: the first `rim` places go round it.
    pub fn cloth_of(&mut self, mat: &'static str, pts: &[[f64; 2]], faces: &[[usize; 3]], rim: usize, t: f64, wave: &dyn Fn([f64; 2]) -> f64) {
        self.skin(mat, |k, x| {
            let n = pts.len();
            let mut id = Vec::with_capacity(2 * n);
            for up in [t, 0.] { for (i, q) in pts.iter().enumerate() { let edge = if i < rim && up > 0. { t * 0.35 } else { 0. }; id.push(k.point(x([q[0], q[1], wave(*q) + up - edge]))) } }
            k.soft = true;
            for f in faces {
                let uv = f.map(|i| pts[i].map(|v| v as f32));
                let [a, b, c] = *f;
                let ccw = (pts[b][0] - pts[a][0]) * (pts[c][1] - pts[a][1]) - (pts[c][0] - pts[a][0]) * (pts[b][1] - pts[a][1]) > 0.;
                let (f, uv) = if ccw { (*f, uv) } else { ([a, c, b], [uv[0], uv[2], uv[1]]) };
                k.tri(f.map(|i| id[i]), uv);
                k.tri([f[0], f[2], f[1]].map(|i| id[i + n]), [uv[0], uv[2], uv[1]]);
            }
            k.soft = false;
            // Its rim, wherever a face has a side of its own.
            let mut sides: std::collections::BTreeMap<(usize, usize), usize> = Default::default();
            let turn = |f: &[usize; 3]| { let [a, b, c] = *f; if (pts[b][0] - pts[a][0]) * (pts[c][1] - pts[a][1]) - (pts[c][0] - pts[a][0]) * (pts[b][1] - pts[a][1]) > 0. { *f } else { [a, c, b] } };
            for f in faces { let f = turn(f); for i in 0..3 { *sides.entry((f[i], f[(i + 1) % 3])).or_default() += 1 } }
            for (a, b) in sides.keys().filter(|(a, b)| !sides.contains_key(&(*b, *a))) {
                let l = ((pts[*b][0] - pts[*a][0]).hypot(pts[*b][1] - pts[*a][1])) as f32;
                k.quad([id[a + n], id[b + n], id[*b], id[*a]], [[0., 0.], [l, 0.], [l, t as f32], [0., t as f32]]);
            }
        });
    }

    /// The round head of a nail or a peg standing out of a face that looks to `way`.
    pub fn stud(&mut self, mat: &'static str, p: D3, way: D3, r: f64, high: f64) {
        if self.w.level > 0 { return }
        let y = crate::model::curve::upright(way);
        let x = crate::model::curve::outer(y, way);
        let m = Xf(std::array::from_fn(|k| [x[k], y[k], way[k], p[k]]));
        self.on(m, |s| s.turned(mat, &[[r, -high * 0.4], [r, high * 0.15], [r * 0.72, high * 0.72], [r * 0.3, high]], 8));
    }

    /// Studs in a row from place to place, about `every` apart.
    pub fn studs(&mut self, mat: &'static str, line: &[D3], every: f64, way: D3, r: f64) {
        if self.w.level > 0 { return }
        let l = crate::model::curve::length(line, false);
        for p in even(line, ((l / every).round() as usize).max(1) + 1, false) { self.stud(mat, p, way, r, r * 0.55) }
    }

    /// A cushion from corner to corner, its seams corded when it says so.
    pub fn pad(&mut self, mat: &'static str, lo: D3, hi: D3, o: &Pad) {
        let h: D3 = std::array::from_fn(|k| (hi[k] - lo[k]) / 2.);
        let mid: D3 = std::array::from_fn(|k| (hi[k] + lo[k]) / 2.);
        let r = o.r.min(h[0] * 0.95).min(h[1] * 0.95).min(h[2] * 0.95);
        let round = if o.corner > 0. { o.corner } else { (r * 1.9).max(0.030) }.min(h[0] * 0.8).min(h[1] * 0.8).max(r);
        // Buttons and what runs between them ask for a closer net.
        let (cell, most) = if o.tufts.is_empty() && o.quilt <= 0. { (0.044, 28) } else { (0.0245, 84) };
        let cell = cell * f64::from(1u32 << self.w.level.min(3));
        let n: [usize; 3] = std::array::from_fn(|k| ((2. * h[k] / cell).ceil() as usize).clamp(if k == 2 { 4 } else { 6 }, if k == 2 { 5 } else { most }));
        // The creases that run from button to button.
        let mut creases: Vec<([f64; 2], [f64; 2])> = Vec::new();
        for (i, a) in o.tufts.iter().enumerate() { for b in &o.tufts[..i] { let l = (a[0] - b[0]).hypot(a[1] - b[1]); if l > 0.05 && (a[1] - b[1]).abs() > 0.03 && l < 0.21 { creases.push((*a, *b)) } } }
        let seed = (self.w.cut.next() * 1e6) as u32;
        // Even over the flats and close together over the round of each edge.
        let steps_of = (if o.fine { [6usize, 6, 3] } else { [3, 3, 2] }).map(|q| (q >> self.w.level.min(2)).max(1));
        let n: [usize; 3] = std::array::from_fn(|k| (n[k].saturating_sub(steps_of[k])).max(if k == 2 { 1 } else { 3 }) + 2 * steps_of[k]);
        let run = |k: usize, i: usize| -> f64 {
            let steps = steps_of[k];
            // Of what is round, both the edge and, seen from above, the corner.
            let e = if k == 2 { r } else { (r * 1.15).max(round * 0.72).min(h[k] * 0.7) };
            let flat = (n[k] - 2 * steps) as f64;
            let at = |j: usize| e * (1. - (FRAC_PI_2 * j as f64 / steps as f64).cos());
            if i <= steps { -h[k] + at(i) } else if n[k] - i <= steps { h[k] - at(n[k] - i) } else { -h[k] + e + (2. * h[k] - 2. * e) * (i - steps) as f64 / flat }
        };
        // Seen from above it is rings, each with round corners; its edge is round from the outermost of them up.
        let bend = |q: D3| -> (D3, D3) {
            let far = |k: usize| (q[k].abs() - h[k] + r).max(0.);
            let (flat, up) = (far(0).max(far(1)), far(2));
            let l = flat.hypot(up);
            let (f2, u2) = if l > 1e-9 { (flat / l * r, up / l * r) } else { (0., 0.) };
            let mut p = q;
            for k in 0..2 { p[k] = q[k] * (h[k] - r + f2) / (h[k] - r + flat).max(1e-9) }
            p[2] = q[2].signum() * (q[2].abs().min(h[2] - r) + u2);
            let (g, c) = ([h[0] - r + f2, h[1] - r + f2], (round - r + f2).max(1e-6));
            let (a, b) = ((p[0].abs() - g[0] + c) / c, (p[1].abs() - g[1] + c) / c);
            let mut way = [0.; 3];
            if a > 0. && b > 0. {
                let k = a.max(b) / a.hypot(b);
                (p[0], p[1]) = (p[0].signum() * (g[0] - c + a * k * c), p[1].signum() * (g[1] - c + b * k * c));
                let e = a.hypot(b);
                (way[0], way[1]) = (p[0].signum() * a / e * f2, p[1].signum() * b / e * f2);
            } else if far(0) >= far(1) { way[0] = q[0].signum() * f2 } else { way[1] = q[1].signum() * f2 }
            way[2] = q[2].signum() * u2;
            (p, way)
        };
        let top = h[2];
        let shape = |q: D3| -> D3 {
            let (mut p, d) = bend(q);
            let l = (d[0] * d[0] + d[1] * d[1] + d[2] * d[2]).sqrt();
            let [u, v, w] = [p[0] / h[0], p[1] / h[1], p[2] / h[2]];
            let dome = |a: f64, b: f64| (1. - a.abs().powf(2.6)).max(0.) * (1. - b.abs().powf(2.6)).max(0.);
            let up = dome(u, v);
            let side = w.signum() * w.abs().powf(1.5);
            p[2] += side * o.crown * up;
            p[0] += u.signum() * u.abs().powi(3) * o.bulge * dome(v, w * 0.92);
            p[1] += v.signum() * v.abs().powi(3) * o.bulge * dome(u, w * 0.92);
            if w > 0. && o.sag > 0. { let s = (1. - u * u).max(0.) * (1. - (v * 0.9 + 0.1).powi(2)).max(0.); p[2] -= o.sag * s.powf(1.3) * w }
            // Folds: out from the corners, and short ones off the seams.
            if o.folds > 0. {
                let (cx, cy) = ((h[0] - p[0].abs()).max(0.), (h[1] - p[1].abs()).max(0.));
                let far = cx.hypot(cy);
                let a = cy.atan2(cx);
                let ray = (noise::smooth([(a * 5.5) as f32, (far * 6.) as f32, (u.signum() * 3. + v.signum()) as f32 + 0.5], seed, [0; 3]) as f64 - 0.5) * 2. * (-far / (0.45 * h[0].min(h[1])).max(0.05)).exp();
                // How far in from the seam: from the round of a corner, not from where its two sides would have met. A cushion
                // made with care has no fold at the seam itself, or its cord would step in and out on its way round.
                let inside = if o.fine && cx < round && cy < round { (round - (round - cx).hypot(round - cy)).max(0.) } else { cx.min(cy) };
                let ray = if o.fine { ray * (1. - (-inside / 0.012).exp()) } else { ray };
                let e = inside.min((h[2] - p[2].abs()).max(0.) + 0.01);
                // Measured on round a corner, or the folds of its two sides would meet there in a step.
                let along = if o.fine { p[0] - p[1] * (u * v).signum() } else if cx < cy { p[1] } else { p[0] };
                let short = (noise::smooth([(along * 38.) as f32, (e * 9.) as f32, 0.3 + (u.signum() + v.signum() * 2.) as f32], seed ^ 77, [0; 3]) as f64 - 0.5) * 2. * (-e / 0.035).exp() * (1. - (-e / 0.006).exp());
                let broad = (noise::smooth([(p[0] * 7.) as f32, (p[1] * 7.) as f32, (p[2] * 4.) as f32], seed ^ 31, [0; 3]) as f64 - 0.5) * 2.;
                let by = o.folds * (ray * 1.2 + short * 1.1 + broad * 0.8);
                let nrm: D3 = if l > 1e-9 { std::array::from_fn(|k| d[k] / l) } else { let f = [u.abs(), v.abs(), w.abs()]; let m = (0..3).max_by(|a, b| f[*a].total_cmp(&f[*b])).unwrap_or(2); std::array::from_fn(|k| if k == m { q[k].signum() } else { 0. }) };
                for k in 0..3 { p[k] += nrm[k] * by }
            }
            if p[2] > 0. { for t in &o.tufts {
                let (dx, dy) = (p[0] - t[0], p[1] - t[1]);
                let far = dx.hypot(dy);
                let a = dy.atan2(dx);
                let star = 1. + 0.22 * (4. * a).cos();
                p[2] -= o.deep * ((-(far / (0.035 * star)).powi(2)).exp() * 0.72 + (-far / 0.07).exp() * 0.28);
            }
            let mut in_ = 0f64;
            for (a, b) in &creases {
                let (e, q) = ([b[0] - a[0], b[1] - a[1]], [p[0] - a[0], p[1] - a[1]]);
                let t = ((q[0] * e[0] + q[1] * e[1]) / (e[0] * e[0] + e[1] * e[1])).clamp(0., 1.);
                let off = (q[0] - e[0] * t).hypot(q[1] - e[1] * t);
                in_ = in_.max((-off / 0.013).exp() * (1. - 0.45 * (PI * t).sin()));
            }
            p[2] -= o.deep * 0.42 * in_;
            }
            if o.quilt > 0. && w > 0. {
                let off = |v: f64, h: f64| { let n = (2. * h / o.quilt).round().max(1.); let q = 2. * h / n; let t = (v + h) / q; (t - t.round()).abs() * q };
                let edge = ((h[0] - p[0].abs()).min(h[1] - p[1].abs()) / 0.03).clamp(0., 1.);
                let d = off(p[0], h[0]).min(off(p[1], h[1]));
                p[2] -= o.deep * edge * (-d / 0.016).exp();
            }
            if o.bow != 0. || o.lumbar != 0. { let [u, v] = [q[0] / h[0], q[1] / h[1]]; p[2] += o.bow * (u * u - 0.35) + o.lumbar * (-((v + 0.42) / 0.36).powi(2)).exp() * (1. - 0.5 * u * u) }
            p
        };
        self.on(at(mid), |s| {
            s.skin(mat, |k, x| {
                k.soft = true;
                for a in 0..3 {
                    let (u, v) = ((a + 1) % 3, (a + 2) % 3);
                    for side in [-1., 1.] {
                        let id: Vec<(u32, [f32; 2])> = (0..=n[v]).flat_map(|j| (0..=n[u]).map(move |i| (i, j))).map(|(i, j)| {
                            let mut q = [0.; 3];
                            (q[a], q[u], q[v]) = (side * h[a], run(u, i), run(v, j));
                            (k.point(x(shape(q))), [(q[u] + side * a as f64) as f32, q[v] as f32])
                        }).collect();
                        let w = n[u] + 1;
                        for j in 0..n[v] { for i in 0..n[u] {
                            let c = [j * w + i, j * w + i + 1, (j + 1) * w + i + 1, (j + 1) * w + i].map(|i| id[i]);
                            let c = if side > 0. { c } else { [c[0], c[3], c[2], c[1]] };
                            k.quad(c.map(|c| c.0), c.map(|c| c.1));
                        } }
                    }
                }
                k.soft = false;
            });
            if let Some(pipe) = o.pipe.filter(|_| s.w.level < 2) {
                for z in [1., -1.] {
                    // Close steps round each corner, longer ones between them.
                    let g = [h[0] - round, h[1] - round];
                    let f: &[f64] = if o.fine { &[0., 0.1317, 0.2679, 0.4142, 0.5774, 0.7673, 1.] } else { &[0., 0.2679, 0.5774, 1.] };
                    let o: Vec<[f64; 2]> = [(1., -1.), (1., 1.), (-1., 1.), (-1., -1.)].into_iter().flat_map(|(sx, sy)| {
                        let half = |m: usize| if (m == 0) == (sx * sy < 0.) { f.iter().map(|q| [q * round, round]).collect::<Vec<_>>() } else { f.iter().map(|q| [round, q * round]).collect() };
                        half(0).into_iter().chain(half(1).into_iter().rev().skip(1)).map(move |c: [f64; 2]| [sx * (g[0] + c[0]), sy * (g[1] + c[1])]).collect::<Vec<_>>()
                    }).collect();
                    let o: Vec<[f64; 2]> = (0..o.len()).flat_map(|i| { let (a, b) = (o[i], o[(i + 1) % o.len()]); let m = ((a[0] - b[0]).hypot(a[1] - b[1]) / 0.048).ceil().max(1.) as usize; (0..m).map(move |j| { let t = j as f64 / m as f64; [a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t] }) }).collect();
                    let ring: Vec<D3> = o.iter().map(|p| { let mut q = shape([p[0], p[1], z * (top - r)]); q[2] = z * (top - r * 0.45) + (q[2] - z * (top - r)); let l = p[0].hypot(p[1]).max(1e-9); [q[0] - p[0] / l * r * 0.16, q[1] - p[1] / l * r * 0.16, q[2]] }).collect();
                    s.hoop(pipe, &ring, 0.0042, 6);
                }
            }
        });
    }

    /// A pillow that lies with its middle at its origin: two sheets sewn along an edge, full in the middle, its corners
    /// drawn out, a hollow where a head was. `a` and `b` are half its sides, `t` how high it stands.
    pub fn pillow(&mut self, mat: &'static str, a: f64, b: f64, t: f64) {
        let n = (26usize >> self.w.level.min(3)).max(6);
        let seed = (self.w.cut.next() * 1e6) as u32;
        let hollow = [self.w.d.from(-0.18, 0.18) * a, self.w.d.from(-0.2, 0.1) * b];
        let small = |x: f64, y: f64, z: f64, s: u32| (f64::from(noise::smooth([x as f32, y as f32, z as f32], seed ^ s, [0; 3])) - 0.5) * 2.;
        let place = |u: f64, v: f64, side: f64| -> D3 {
            let x = a * u * (1. - 0.085 * (1. - v * v) * u.abs()) * (1. + 0.03 * v * v * u.abs());
            let y = b * v * (1. - 0.105 * (1. - u * u) * v.abs()) * (1. + 0.04 * u * u * v.abs());
            let full = ((1. - u.abs().powf(2.4)).max(0.) * (1. - v.abs().powf(2.4)).max(0.)).powf(0.46);
            let seam = -0.30 * t * u.abs().max(v.abs()).powi(4) - 0.10 * t * (u * v).abs().powi(3);
            let (ex, ey) = (a * (1. - u.abs()), b * (1. - v.abs()));
            let e = ex.min(ey);
            let hold = 1. - (-e / 0.022).exp();
            // Gathers run in from the seam, and creases out of the corners.
            let gather = small(x * 30. + 5. * small(x * 6., y * 6., 0.7, 5), y * 5., 0.2, 1) * (-ey / 0.075).exp() + small(x * 5., y * 30. + 5. * small(x * 6., y * 6., 1.7, 6), 3.2, 2) * (-ex / 0.075).exp();
            let turn = ey.atan2(ex);
            let far = ex.hypot(ey);
            let ray = small(turn * 5., far * 5., u.signum() * 3. + v.signum() + 7.5, 3) * (-far / 0.16).exp();
            let broad = small(x * 6.5, y * 6.5, side * 2., 4);
            let creased = hold * (0.0065 * gather + 0.012 * ray + 0.007 * broad);
            let d = ((x - hollow[0]) / (0.42 * a)).powi(2) + ((y - hollow[1]) / (0.50 * b)).powi(2);
            let z = if side > 0. { t * 0.62 * full * (1. - 0.24 * (-d).exp()) + creased } else { -t * 0.38 * full + creased * 0.5 };
            [x, y, seam + z]
        };
        let run = |i: usize| { let s = 2. * i as f64 / n as f64 - 1.; (s * FRAC_PI_2).sin() * 0.72 + s * 0.28 };
        self.skin(mat, |k, x| {
            k.soft = true;
            for side in [1., -1.] {
                let id: Vec<(u32, [f32; 2])> = (0..=n).flat_map(|j| (0..=n).map(move |i| (i, j))).map(|(i, j)| { let (u, v) = (run(i), run(j)); (k.point(x(place(u, v, side))), [(a * u + (side + 1.) * a * 1.1) as f32, (b * v) as f32]) }).collect();
                let w = n + 1;
                for j in 0..n { for i in 0..n {
                    let c = [j * w + i, j * w + i + 1, (j + 1) * w + i + 1, (j + 1) * w + i].map(|i| id[i]);
                    let c = if side > 0. { c } else { [c[0], c[3], c[2], c[1]] };
                    k.quad(c.map(|c| c.0), c.map(|c| c.1));
                } }
            }
            k.soft = false;
        });
        if self.w.level < 2 {
            let m = 4 * n;
            let ring: Vec<D3> = (0..m).map(|i| { let (e, s) = (i / n, run(i % n)); let (u, v) = match e { 0 => (s, -1.), 1 => (1., s), 2 => (-s, 1.), _ => (-1., -s) }; place(u, v, 1.) }).collect();
            let ring = even(&ring, m, true);
            self.hoop(mat, &ring, 0.0036, 5);
        }
    }

    /// Books that stand on a shelf from `x0` to `x1`, their backs to -y at `y`, no taller than `most`.
    #[allow(clippy::too_many_arguments)]
    pub fn books(&mut self, x0: f64, x1: f64, y: f64, z: f64, most: f64, deep: f64, full: f64) {
        if self.w.level > 2 { return }
        let mut x = x0;
        let end = x0 + (x1 - x0) * full;
        let mut last = 0f64;
        while x < end - 0.03 {
            let t = self.w.d.from(0.018, 0.052).min(end - x);
            let h = (most * self.w.d.from(0.66, 0.97)).max(0.12).min(most * 0.98);
            let d = (h * self.w.d.from(0.66, 0.80)).min(deep * 0.95);
            let back = self.w.d.from(0., 0.012);
            // The last of a row that is not full leans on the one before: its top corner on that one's side, or its side
            // on that one's top.
            let tip = if full < 0.97 && last > 0. && x + t + 0.05 > end { self.w.d.from(8., 14.) } else { 0. };
            let a = f64::to_radians(tip);
            let foot = if tip > 0. { (h * a.sin()).min(last * a.tan()) + 0.001 } else { 0. };
            if x + foot + t > x1 { break }
            self.on(turned([x + foot, y + back, z + 0.0004], [0., -tip, 0.]), |s| s.book(t, d, h));
            x += t + 0.0008;
            last = h;
            if tip > 0. { break }
            if self.w.d.next() < 0.05 * (1.2 - full) { x += self.w.d.from(0.03, 0.10); last = 0. }
        }
    }

    /// One book that stands, its back to -y: covers with a round back, and its leaves within them.
    pub fn book(&mut self, t: f64, d: f64, h: f64) {
        let c = 0.0022f64.min(t * 0.12);
        if self.w.level > 1 { self.block("Books", [0., 0., 0.], [t, d, h], &Cut { bevel: 0., rough: 0., bulge: 0., grain: 2, knock: 0. }); return }
        let round = (t * 0.22).min(0.008);
        let arc = |r0: f64, inn: f64| -> Vec<[f64; 2]> { (0..=6).map(|i| { let a = PI * i as f64 / 6.; [t / 2. - (t / 2. - inn) * a.cos(), r0 - (round - inn * 0.5) * a.sin()] }).collect() };
        // Its cover as one sheet bent round the leaves.
        let mut o = vec![[0., d]];
        o.extend(arc(round, 0.));
        o.push([t, d]);
        o.push([t - c, d]);
        o.extend(arc(round + c, c).into_iter().rev());
        o.push([c, d]);
        o.dedup_by(|a, b| (a[0] - b[0]).abs() + (a[1] - b[1]).abs() < 1e-9);
        self.plate("Books", &o, 0., h, 0., 0.);
        let e = (h * 0.018).min(0.004);
        self.block("Paper", [c, round + c * 0.4, e], [t - c, d - e, h - e], &Cut { bevel: 0.0004, rough: 0., bulge: 0., grain: 2, knock: 0. });
        if self.w.level == 0 && t > 0.022 {
            // Bands across its back.
            let n = 4;
            let lay = self.w.d.next() < 0.55;
            if lay { for i in 0..n { let z = h * (0.16 + 0.68 * i as f64 / (n - 1) as f64); self.plate_y("Brassleaf", &arc(round - 0.0002, 0.0006), z - 0.0022, z + 0.0022, 0.0014) } }
        }
    }

    /// A band that stands out of a curved back.
    fn plate_y(&mut self, mat: &'static str, line: &[[f64; 2]], z0: f64, z1: f64, by: f64) {
        let out: Vec<[f64; 2]> = line.iter().map(|p| [p[0], p[1] - by]).collect();
        let mut o = out;
        o.extend(line.iter().rev().map(|p| [p[0], p[1] + 0.001]));
        self.plate(mat, &o, z0, z1, by * 0.5, by * 0.5);
    }

    /// What there is of it, each stuff's boards in their order: its name and whether what moves it is wanted.
    pub fn names(&self) -> Vec<(u8, &'static str)> {
        self.groups.iter().take(MOST).enumerate().filter(|(i, g)| !self.w.parts[*i].tris.is_empty() && match self.only { Only::All => true, Only::Still => g.mover.is_none(), Only::Mover(k) => g.mover == Some(k as usize) }).map(|(i, g)| (i as u8, g.mat)).collect()
    }

    /// The same with what moves each.
    pub fn moved(&self) -> Vec<(u8, &'static str, Option<u8>)> { self.names().into_iter().map(|(i, n)| (i, n, self.groups[i as usize].mover.map(|m| m as u8))).collect() }

    /// The corners of what one part of it takes up.
    pub fn lies(&self, part: u8) -> [D3; 2] {
        self.w.parts[part as usize].p.iter().fold([[f64::MAX; 3], [f64::MIN; 3]], |b, p| [std::array::from_fn(|k| b[0][k].min(p[k] as f64)), std::array::from_fn(|k| b[1][k].max(p[k] as f64))])
    }

    pub fn mesh(mut self, part: u8) -> Mesh { self.lent(part) }

    /// One part of it, taken out.
    pub fn lent(&mut self, part: u8) -> Mesh {
        let mut m = self.w.lent(part as usize);
        if self.groups[part as usize].mat == "Fire" {
            // How far inside a fire each place is: 1 over the middle of its bed, 0 where none of it goes.
            let inside = |p: D3| self.fires.iter().map(|(at, size)| {
                let [u, v, t] = [2. * (p[0] - at[0]) / size[0], 2. * (p[1] - at[1]) / size[1], (p[2] - at[2]) / size[2]];
                (1. - 0.95 * (u * u + 0.45 * v * v) - 0.95 * t.max(0.)) * ((t + 0.16) / 0.16).clamp(0., 1.)
            }).fold(0f64, f64::max);
            let of: Vec<f32> = m.positions.iter().map(|p| inside(std::array::from_fn(|k| p[k] as f64)) as f32).collect();
            m.set_layer("mark:fire", Domain::Point, Data::F32(Arc::new(of)));
        }
        m
    }
}
