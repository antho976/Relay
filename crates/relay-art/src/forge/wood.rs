//! What a joiner makes of boards. Each is sawn from a tree of its own and is a part of its own, so its grain runs along it and shows
//! its end only where it was cut across; its corners are worn unevenly, and where it broke it has splinters and one sees its inside.

use super::fit::{head, Fitting};
use super::loft::{Edge, Skin};
use crate::tex::noise::{hash, smooth, unit as share};
use relay_mesh::math::{add, cross, dot, mul, sub, unit, V3};
use serde::Serialize;
use std::f32::consts::PI;

pub const LOCKS: &[&str] = &["padlock", "key", "pin", "none"];
pub const LIDS: &[&str] = &["round", "flat"];
/// Which of a chest is made.
pub const PARTS: &[&str] = &["all", "body", "lid"];
/// Boards of one thing.
pub const MOST: usize = 120;

#[derive(Debug, Clone, PartialEq, Serialize)]
#[serde(rename_all = "lowercase")]
pub enum Wood {
    /// Boards side by side, their faces to -Y, on their lower edge: a door, a wall of a crate, a table's top.
    Boards { wide: f64, tall: f64, thick: f64, many: u32, upright: bool, gap: f64, worn: f64, broken: f64, battens: u32, head: String, seed: u32 },
    Chest { wide: f64, deep: f64, tall: f64, thick: f64, rows: u32, lid: String, rise: f64, bands: u32, lock: String, handles: bool, open: f64, only: String, worn: f64, broken: f64, head: String, seed: u32 },
}

/// One board, about its middle: along `x`, across `y`, out from its face by their cross.
#[derive(Clone, Copy)]
struct Board {
    at: V3,
    x: V3,
    y: V3,
    long: f32,
    wide: f32,
    thick: f32,
    /// How much narrower it is at its back, each side: a barrel's stave.
    cant: f32,
    /// Its face is of a round so large: a stave's, dressed after it was joined.
    crown: Option<f32>,
    /// Its upper edge is of a round so large, whose middle is so far below its own.
    round: Option<[f32; 2]>,
    worn: f32,
    /// Where a piece is gone from it, from and to along it, metres from its middle.
    gone: Option<[f32; 2]>,
    seed: u32,
}

impl Board {
    fn new(at: V3, x: V3, y: V3, [long, wide, thick]: [f32; 3], worn: f32, seed: u32) -> Board { Board { at, x, y, long, wide, thick, cant: 0., crown: None, round: None, worn, gone: None, seed } }

    fn out(&self) -> V3 { cross(self.x, self.y) }

    fn at(&self, u: f32, y: f32, z: f32) -> V3 { add(self.at, add(mul(self.x, u), add(mul(self.y, y), mul(self.out(), z)))) }

    /// Its lower and its upper edge there.
    fn span(&self, u: f32) -> [f32; 2] {
        let h = self.wide / 2.;
        [-h, self.round.map_or(h, |[r, low]| ((r * r - u * u).max(0.).sqrt() - low).min(h))]
    }

    /// How far its face rises there: it was planed by hand and has moved since.
    fn rise(&self, u: f32, y: f32) -> f32 {
        let s = self.seed;
        let far = share(hash(3, 1, 4, s)) - 0.5;
        let way = self.thick.min(0.03) * 0.03;
        let crown = self.crown.map_or(0., |r| { let h = self.wide / 2.; (r * r - y * y).max(0.).sqrt() - (r * r - h * h).max(0.).sqrt() });
        crown + smooth([u / 0.11, y / 0.05, 7.], s, [0; 3]) * 0.00018 + (share(hash(1, 5, 9, s)) - 0.5) * way * (2. * y / self.wide).powi(2) + far * way * (2. * y / self.wide) * (2. * u / self.long)
    }

    /// Its outline there, turning from its upper edge to its face.
    fn ring(&self, u: f32, less: f32) -> Vec<V3> {
        let s = self.seed;
        let [lo, hi] = self.span(u);
        let t = self.thick / 2.;
        let edge = |k: i32| -> f32 {
            let n = |per: f32, k2: i32| smooth([u / per, (k * 7 + k2) as f32 * 3.7, 1.5], s ^ 77, [0; 3]);
            // Rubbed round, more here than there; and a chip now and then.
            let r = 0.0010 + 0.0036 * self.worn * (0.55 + 0.95 * n(0.09, 0) + 0.30 * n(0.014, 1)).max(0.);
            // More of them toward its ends, where a board is knocked and splits.
            let end = 1. - ((self.long / 2. - u.abs()) / 0.05).clamp(0., 1.);
            (r + self.worn * (0.034 * (n(0.022, 2) - 0.44).max(0.) + 0.0045 * end * (0.5 + n(0.017, 3)).max(0.))).clamp(0.0005, t * 0.8).min((hi - lo) * 0.4)
        };
        let mut p = Vec::with_capacity(44);
        let sway = [0i32, 1].map(|k| smooth([u / 0.19, k as f32 * 9., 4.], s ^ 5, [0; 3]) * 0.0005);
        for (k, (sy, sz)) in [(1f32, -1f32), (1., 1.), (-1., 1.), (-1., -1.)].into_iter().enumerate() {
            let r = edge(k as i32);
            let side = if sy > 0. { hi + sway[1] } else { lo + sway[0] } - sy * less;
            let (cy, cz) = (side - sy * r, sz * (t - less - r));
            for i in 0..=4 {
                let a = (k as f32 - 1. + i as f32 / 4.) * PI / 2.;
                p.push([cy + a.cos() * r, cz + a.sin() * r]);
            }
            // Across its face and its back, so that these are not dead flat.
            if k == 1 || k == 3 {
                let r = edge((k as i32 + 1) % 4);
                let to = if sy > 0. { lo + sway[0] + r + less } else { hi + sway[1] - r - less };
                p.extend((1..=9).map(|i| [cy + (to - cy) * i as f32 / 10., sz * (t - less)]));
            }
        }
        p.into_iter().map(|[y, z]| self.at(u, y - y.signum() * self.cant * (0.5 - z / self.thick), z + self.rise(u, y))).collect()
    }

    /// From here to there along it, whole; its ends sawn.
    fn sawn(&self, m: &mut Skin, a: f32, b: f32) {
        let n = ((b - a) / 0.007).ceil().clamp(4., 400.) as usize;
        let mut us: Vec<(f32, f32)> = vec![(0., 0.0011), (0.0004, 0.0004), (0.0012, 0.)];
        us.extend((1..n).map(|i| ((b - a) * i as f32 / n as f32, 0.)).filter(|x| x.0 > 0.004 && x.0 < b - a - 0.004));
        us.extend([(b - a - 0.0012, 0.), (b - a - 0.0004, 0.0004), (b - a, 0.0011)]);
        let rings: Vec<Vec<V3>> = us.iter().map(|(u, less)| self.ring(a + u, *less)).collect();
        m.rings(&rings, true, false, Edge::Plain);
        m.cap(&rings[0], mul(self.x, -1.), Edge::Plain);
        m.cap(&rings[rings.len() - 1], self.x, Edge::Plain);
    }

    /// How far its fibres go there before they gave, 0 to 1.
    fn rip(&self, y: f32, z: f32, s: u32) -> f32 {
        let strand = |w: f32, salt: i32| -> [f32; 2] {
            let q = y / w + 0.35 * smooth([z / 0.006, y / 0.03, salt as f32], s, [0; 3]);
            let i = q.floor();
            [share(hash(i as i32, (z / self.thick * 2.99 + 9.) as i32 * i32::from(w > 0.004), salt, s)), 1. - (2. * (q - i) - 1.).abs()]
        };
        let ([a, ta], [b, tb]) = (strand(0.0085, 1), strand(0.0028, 2));
        let broad = 0.5 + 0.5 * smooth([y / 0.045, z / 0.03, 2.5], s, [0; 3]);
        (0.10 + 0.34 * broad + 0.40 * a * a * (0.25 + 0.75 * ta) + 0.16 * b * tb).clamp(0.04, 1.)
    }

    /// Its splintered end: from `from`, a little inside of what is whole, by about `far` toward `way`.
    fn torn(&self, m: &mut Skin, from: f32, far: f32, way: f32) {
        let s = self.seed ^ if way > 0. { 0x51 } else { 0x9d };
        let [lo, hi] = self.span(from);
        let (w, t) = (hi - lo - 0.0004, self.thick - 0.0004);
        let (ny, nz) = (((w / 0.0013).round() as usize).clamp(8, 260), ((t / 0.0016).round() as usize).clamp(5, 40));
        // Where on its section, a hair off square at its corners.
        let on = |i: usize, j: usize| -> [f32; 2] {
            let (a, b) = (i as f32 / ny as f32 * 2. - 1., j as f32 / nz as f32 * 2. - 1.);
            let corner = |x: f32, half: f32| ((x.abs() * half - half + 0.004).max(0.) / 0.004).powi(3);
            let k = corner(a, w / 2.) * corner(b, t / 2.) * 0.0014 * (0.4 + self.worn);
            [(lo + hi) / 2. + a * (w / 2.) - a.signum() * k, b * (t / 2.) - b.signum() * k]
        };
        let put = |u: f32, [y, z]: [f32; 2]| self.at(u, y - y.signum() * self.cant * (0.5 - z / self.thick), z + self.rise(u, y));
        let end = |i: usize, j: usize| { let p = on(i, j); from + way * (0.004 + far * self.rip(p[0], p[1], s)) };
        // Round it, so that the inside is on the left as one goes the way it broke.
        let mut round: Vec<(usize, usize)> = (0..ny).map(|i| (i, 0)).chain((0..nz).map(|j| (ny, j))).chain((0..ny).map(|i| (ny - i, nz))).chain((0..nz).map(|j| (0, nz - j))).collect();
        if way < 0. { round.reverse() }
        const ROWS: usize = 5;
        let rings: Vec<Vec<V3>> = (0..=ROWS).map(|r| { let k = 1. - (1. - r as f32 / ROWS as f32).powi(2); round.iter().map(|(i, j)| put(from + (end(*i, *j) - from) * k, on(*i, *j))).collect() }).collect();
        let first = m.pts.len();
        m.rings(&rings, true, false, Edge::Plain);
        m.broken(first + rings[0].len() * ROWS);
        let up = mul(self.x, way);
        let (pts, flat): (Vec<V3>, Vec<[f32; 2]>) = (0..=nz).flat_map(|j| (0..=ny).map(move |i| (i, j))).map(|(i, j)| (put(end(i, j), on(i, j)), on(i, j))).unzip();
        let v = |i: usize, j: usize| (j * (ny + 1) + i) as u32;
        let tris: Vec<[u32; 3]> = (0..nz).flat_map(|j| (0..ny).flat_map(move |i| [[v(i, j), v(i + 1, j), v(i + 1, j + 1)], [v(i, j), v(i + 1, j + 1), v(i, j + 1)]])).collect();
        m.flat(&pts, &flat, &tris, up, false);
        m.whole();
        m.cap(&rings[0], mul(up, -1.), Edge::Plain);
    }

    fn work(&self) -> Skin {
        let mut m = Skin::default();
        let h = self.long / 2.;
        let Some([a, b]) = self.gone else { self.sawn(&mut m, -h, h); return m };
        let far = |k: i32| 0.030 + 0.055 * share(hash(k, 8, 2, self.seed));
        // Each end of what is left splinters into the gap.
        if a > -h + 0.01 { self.sawn(&mut m, -h, a); self.torn(&mut m, a - 0.002, far(1), 1.) }
        if b < h - 0.01 { self.sawn(&mut m, b, h); self.torn(&mut m, b + 0.002, far(2), -1.) }
        m
    }
}

/// Everything of a thing of wood before it is made: its boards, and its iron and brass.
struct Joined { boards: Vec<Board>, iron: Skin, brass: Skin }

/// Breaks so many of them, never two beside each other, somewhere in their middle.
fn hurt(boards: &mut [Board], much: f32, seed: u32) {
    if much <= 0. { return }
    let n = boards.len();
    let many = ((n as f32 * much).round() as usize).clamp(1, n.div_ceil(2));
    let mut by: Vec<usize> = (0..n).collect();
    by.sort_by_key(|i| hash(*i as i32, 6, 6, seed));
    let mut took: Vec<usize> = Vec::new();
    for i in by {
        if took.len() == many { break }
        if took.iter().any(|t| t.abs_diff(i) == 1) { continue }
        let b = &mut boards[i];
        let u = |k: i32| share(hash(i as i32, k, 17, seed));
        let wide = (b.long * (0.10 + 0.22 * u(1))).max(0.09);
        let mid = (u(2) - 0.5) * (b.long - wide) * 0.75;
        b.gone = Some([mid - wide / 2., mid + wide / 2.]);
        took.push(i);
    }
}

/// So many boards that fill a height, no two quite as wide: each its middle and its width.
fn rows(tall: f32, many: usize, gap: f32, seed: u32) -> Vec<[f32; 2]> {
    let w: Vec<f32> = (0..many).map(|i| 1. + 0.62 * (share(hash(i as i32, 2, 3, seed)) - 0.5)).collect();
    let k = (tall - gap * (many - 1) as f32) / w.iter().sum::<f32>();
    w.iter().scan(0f32, |z, w| { let (lo, w) = (*z, w * k); *z += w + gap; Some([lo + w / 2., w]) }).collect()
}

/// A band of iron along a line with a nail at each of these places of it, each a point and its way out.
fn band(iron: &mut Skin, line: &[(V3, V3)], wide: f32, thick: f32, nails: &[(V3, V3)], kind: &str) {
    let mid: Vec<V3> = line.iter().map(|(p, n)| add(*p, mul(*n, thick / 2.))).collect();
    let up: Vec<V3> = line.iter().map(|l| l.1).collect();
    iron.band(&mid, &up, |_| wide, thick, true);
    for (i, (p, n)) in nails.iter().enumerate() {
        let side = if n[2].abs() < 0.9 { [0., 0., 1.] } else { [1., 0., 0.] };
        let a = share(hash(i as i32, (p[0] * 1e3) as i32, (p[2] * 1e3) as i32, 3)) * 0.9;
        let x = unit(cross(side, *n));
        let x = add(mul(x, a.cos()), mul(cross(*n, x), a.sin()));
        head(iron, add(*p, mul(*n, thick)), *n, x, (wide * 0.17).clamp(0.003, 0.009) * (0.94 + 0.12 * share(hash((p[1] * 1e3) as i32, i as i32, 5, 8))), kind);
    }
}

fn fitted(o: &mut Joined, f: &Fitting, to: impl Fn(V3) -> V3) { let [i, b] = f.parts(); o.iron.add(&i, &to); o.brass.add(&b, &to) }

impl Wood {
    fn made(&self) -> Joined {
        let mut o = Joined { boards: Vec::new(), iron: Skin::default(), brass: Skin::default() };
        match self {
            Wood::Boards { wide, tall, thick, many, upright, gap, worn, broken, battens, head: nail, seed } => {
                let (w, h, t, s) = (*wide as f32, *tall as f32, *thick as f32, *seed);
                let (long, across) = if *upright { (h, w) } else { (w, h) };
                let list = rows(across, *many as usize, *gap as f32, s);
                for (i, [m, b]) in list.iter().enumerate() {
                    let j = share(hash(i as i32, 4, 4, s)) - 0.5;
                    let (x, y, at) = if *upright { ([0., 0., 1.], [1., 0., 0.], [m - w / 2., t / 2. + j * 0.0012, h / 2.]) } else { ([1., 0., 0.], [0., 0., 1.], [0., t / 2. + j * 0.0012, *m]) };
                    // Its face looks to -Y, whichever way it runs.
                    let x = if cross(x, y)[1] > 0. { mul(x, -1.) } else { x };
                    o.boards.push(Board::new(at, x, y, [long - 0.003 * share(hash(i as i32, 5, 4, s)), *b, t], *worn as f32, hash(i as i32, 1, 1, s)));
                }
                hurt(&mut o.boards, *broken as f32, s);
                // What holds them together lies across their backs, with a nail through each.
                for k in 0..*battens {
                    let n = *battens as f32;
                    let u = if *battens == 1 { 0. } else { (k as f32 / (n - 1.) - 0.5) * long * (1. - 0.30 / n.max(2.)) * 0.92 };
                    let (at, x, y) = if *upright { ([0., t * 1.5 + 0.0008, h / 2. + u], [-1., 0., 0.], [0., 0., 1.]) } else { ([u, t * 1.5 + 0.0008, h / 2.], [0., 0., 1.], [1., 0., 0.]) };
                    let wide = (across * 0.14).clamp(0.05, 0.11).min(long / n * 0.6);
                    let mut b = Board::new(at, x, y, [across * 0.97, wide, t], *worn as f32, hash(k as i32, 1, 2, s));
                    if b.out()[1] < 0. { b.x = mul(b.x, -1.) }
                    for (i, [m, _]) in list.iter().enumerate() {
                        for q in [-0.26f32, 0.26] {
                            let v = u + q * wide + 0.004 * (share(hash(i as i32, k as i32, (q * 10.) as i32, s)) - 0.5);
                            if o.boards[i].gone.is_some_and(|[a, b]| { let v = if o.boards[i].x[2] < 0. || o.boards[i].x[0] < 0. { -v } else { v }; v > a - 0.01 && v < b + 0.01 }) { continue }
                            let p = if *upright { [m - w / 2., -0.0004, h / 2. + v] } else { [v, -0.0004, *m] };
                            head(&mut o.iron, p, [0., -1., 0.], [q.signum(), 0., 0.8], (t * 0.2).clamp(0.0028, 0.007), nail);
                        }
                    }
                    o.boards.push(b);
                }
            }
            Wood::Chest { .. } => self.chest(&mut o),
        }
        o
    }

    fn chest(&self, o: &mut Joined) {
        let Wood::Chest { wide, deep, tall, thick, rows: many, lid, rise, bands, lock, handles, open, only, worn, broken, head: nail, seed } = self else { return };
        let (w, d, h, t, worn, s) = (*wide as f32, *deep as f32, *tall as f32, *thick as f32, *worn as f32, *seed);
        let (body, top) = (only != "lid", only != "body");
        let foot = 0.028f32;
        const GAP: f32 = 0.0012;
        let j = |a: i32, b: i32| (share(hash(a, b, 21, s)) - 0.5) * 0.0012;
        let list = rows(h, *many as usize, GAP, s);
        let of = |k: i32| hash(k, 7, 7, s);
        let iron = (0.0022 + 0.0012 * w).clamp(0.002, 0.004);
        let strap = (w * 0.055).clamp(0.02, 0.06);
        // Where the bands go: one near each end, the others evenly between.
        let at: Vec<f32> = match *bands { 0 => Vec::new(), 1 => vec![0.], n => (0..n).map(|i| (i as f32 / (n - 1) as f32 * 2. - 1.) * (w / 2. - strap * 0.75 - if n > 2 { 0. } else { w * 0.16 })).collect() };
        let rim = foot + h;
        // What shuts it covers the band it hangs on, so that no nail of that band is under it.
        let rail = (h * 0.19).clamp(0.03, 0.09);
        let hung = if lid == "round" { rail * 1.25 } else { (h * 0.30).clamp(0.04, 0.14) * 0.92 };
        let covered = |[x, y, z]: V3| lock != "none" && lock != "key" && *open <= 0. && y < 0. && x.abs() < hung * 0.3 && z > rim - hung * 1.05 && z < rim + hung * 1.02;
        if body {
            let mut walls = Vec::new();
            for (i, [m, b]) in list.iter().enumerate() {
                // Row by row the one wall goes past the other's end, then the other past the one's: that is what holds a corner.
                let (a, c) = if i % 2 == 0 { (w, d - 2. * t - 0.0008) } else { (w - 2. * t - 0.0008, d) };
                for (k, side) in [-1f32, 1.].into_iter().enumerate() {
                    let k = k as i32;
                    walls.push((k, Board::new([0., side * (d / 2. - t / 2.) + j(i as i32, k), foot + m], [-side, 0., 0.], [0., 0., 1.], [a - 0.0022 * share(hash(i as i32, k, 31, s)), *b, t], worn, of(i as i32 * 4 + k))));
                    walls.push((k + 2, Board::new([side * (w / 2. - t / 2.) + j(i as i32, k + 2), 0., foot + m], [0., side, 0.], [0., 0., 1.], [c, *b, t], worn, of(i as i32 * 4 + k + 2))));
                }
            }
            walls.sort_by_key(|x| x.0);
            let mut walls: Vec<Board> = walls.into_iter().map(|x| x.1).collect();
            walls.iter_mut().for_each(|b| if b.out()[0] * b.at[0] + b.out()[1] * b.at[1] < 0. { b.x = mul(b.x, -1.) });
            hurt(&mut walls, *broken as f32, s);
            o.boards.extend(walls);
            // Its floor, and the two it stands on.
            let n = ((d / 0.14).round() as usize).clamp(2, 8);
            for (i, [m, b]) in rows(d - 2. * t - 0.002, n, GAP, s ^ 9).iter().enumerate() {
                o.boards.push(Board::new([0., m - (d - 2. * t - 0.002) / 2., foot + 0.0085], [1., 0., 0.], [0., 1., 0.], [w - 2. * t - 0.002, *b, 0.016], worn * 0.4, of(200 + i as i32)));
            }
            for side in [-1f32, 1.] { o.boards.push(Board::new([side * (w / 2. - 0.06 - w * 0.03), 0., foot / 2. - 0.0002], [0., 1., 0.], [-1., 0., 0.], [d - 0.012, (w * 0.08).clamp(0.03, 0.09), foot - 0.0006], worn, of(300 + side as i32))) }
            let out = 0.0009f32;
            for x in &at {
                for side in [-1f32, 1.] {
                    let n: V3 = [0., side, 0.];
                    let p = |z: f32| ([*x, side * (d / 2. + out), z], n);
                    let nails: Vec<(V3, V3)> = list.iter().map(|[m, _]| p(foot + m)).filter(|n| !covered(n.0)).collect();
                    band(&mut o.iron, &(0..=24).map(|i| p(foot + 0.003 + (h - 0.006) * i as f32 / 24.)).collect::<Vec<_>>(), strap, iron, &nails, nail);
                }
            }
            // An angle of iron round each corner, low and high.
            let (leg, tall) = (((w.min(d)) * 0.17).clamp(0.03, 0.12), strap * 0.86);
            for (sx, sy) in [(-1f32, -1f32), (1., -1.), (1., 1.), (-1., 1.)] {
                for z in [foot + tall * 0.62, rim - tall * 0.62] {
                    let (cx, cy) = (w / 2. + out, d / 2. + out);
                    let lift = if *bands > 0 { iron * 1.02 } else { 0. };
                    let r = 0.003;
                    let mut line: Vec<(V3, V3)> = Vec::new();
                    let mut nails = Vec::new();
                    line.extend((0..=8).map(|i| ([sx * (cx - r - leg * (1. - i as f32 / 8.)), sy * (cy + lift), z], [0., sy, 0.])));
                    line.extend((1..6).map(|i| { let a = i as f32 / 6. * PI / 2.; ([sx * (cx - r + (r + lift) * a.sin()), sy * (cy - r + (r + lift) * a.cos()), z], [sx * a.sin(), sy * a.cos(), 0.]) }));
                    line.extend((0..=8).map(|i| ([sx * (cx + lift), sy * (cy - r - leg * i as f32 / 8.), z], [sx, 0., 0.])));
                    for k in [0.32f32, 0.80] {
                        nails.push(([sx * (cx - leg * k), sy * (cy + lift), z], [0., sy, 0.]));
                        nails.push(([sx * (cx + lift), sy * (cy - leg * k), z], [sx, 0., 0.]));
                    }
                    if sx * sy > 0. { line.reverse() }
                    band(&mut o.iron, &line, tall, iron, &nails, nail);
                }
            }
            if *handles {
                let long = (d * 0.30).clamp(0.05, 0.16);
                let f = Fitting::Handle { kind: "drop".into(), wide: long as f64, bar: (long * 0.045) as f64, open: 4., head: nail.clone() };
                for side in [-1f32, 1.] { fitted(o, &f, |p| [-side * p[1] + side * (w / 2. + out), side * p[0], p[2] + foot + h * 0.66]) }
            }
        }
        // ---- its lid
        let mut l = Joined { boards: Vec::new(), iron: Skin::default(), brass: Skin::default() };
        let low = rim + 0.0022;
        let out = 0.0009f32;
        // Under its round a lid has a rail all round, as high as what hangs and shuts it.
        let over = if lid == "round" {
            for side in [-1f32, 1.] {
                let k = side as i32;
                let mut a = Board::new([0., side * (d / 2. - t / 2.) + j(60, k), low + rail / 2.], [-side, 0., 0.], [0., 0., 1.], [w, rail - 0.001, t], worn, of(600 + k));
                let mut b = Board::new([side * (w / 2. - t / 2.) + j(61, k), 0., low + rail / 2.], [0., side, 0.], [0., 0., 1.], [d - 2. * t - 0.0008, rail - 0.001, t], worn, of(610 + k));
                if a.out()[1] * side < 0. { a.x = mul(a.x, -1.) }
                if b.out()[0] * side < 0. { b.x = mul(b.x, -1.) }
                l.boards.extend([a, b]);
            }
            let low = low + rail;
            let up = (*rise as f32).min(d / 2.);
            let r = (d * d / 4. + up * up) / (2. * up);
            let half = (d / 2. / r).asin();
            let half = if up > r { PI - half } else { half };
            let n = ((2. * half * r / 0.075).round() as usize).clamp(5, 18) | 1;
            let mid = low + up - r;
            let turn = 2. * half / n as f32;
            // Its line over the staves, front to back, flat on each.
            let edge = |y: f32, z: f32| ([0., y * (d / 2. + out), z], [0., y, 0.]);
            let mut line = vec![edge(-1., low - rail + 0.003), edge(-1., low - rail * 0.5), edge(-1., low - 0.004)];
            let mut nails = vec![edge(-1., low - rail * 0.55), edge(1., low - rail * 0.55)];
            for i in 0..n {
                let a = -half + turn * (i as f32 + 0.5);
                let (c, v): (V3, V3) = ([0., a.sin(), a.cos()], [0., a.cos(), -a.sin()]);
                // The corners of its face lie on the round.
                let (flat, w0) = (r * (turn / 2.).cos(), 2. * r * (turn / 2.).sin());
                let mut b = Board::new(add([0., 0., mid], mul(c, flat - t / 2. + j(i as i32, 50))), [1., 0., 0.], mul(v, 1.), [w + 0.007 * share(hash(i as i32, 9, 9, s)), w0 - 0.0008, t], worn, of(400 + i as i32));
                if dot(b.out(), c) < 0. { b.x = mul(b.x, -1.) }
                b.cant = t * (turn / 2.).tan();
                b.crown = Some(r);
                l.boards.push(b);
                line.extend([-0.45f32, -0.3, -0.15, 0., 0.15, 0.3, 0.45].map(|k| { let (s, c) = (a + turn * k).sin_cos(); (add([0., 0., mid], mul([0., s, c], r + out)), [0., s, c]) }));
                if i % 2 == 0 || n < 8 { nails.push((add([0., 0., mid], mul(c, r + out)), c)) }
            }
            line.extend([edge(1., low - 0.004), edge(1., low - rail * 0.5), edge(1., low - rail + 0.003)]);
            hurt(&mut l.boards[4..], *broken as f32 * 0.6, s ^ 4);
            // Its ends: boards that lie, sawn round to what the staves leave them.
            let inner = r * (turn / 2.).cos() - t - 0.001;
            let (n, tall) = (((up - t) / 0.11).ceil().clamp(1., 4.) as usize, inner - (r - up));
            for (i, [m, b]) in rows(tall, n, GAP, s ^ 6).iter().enumerate() {
                let floor = low + m - b / 2.;
                let long = 2. * (inner * inner - (floor + 0.004 - mid).powi(2)).max(0.).sqrt();
                for side in [-1f32, 1.] {
                    let mut b = Board::new([side * (w / 2. - t / 2. - 0.004), 0., low + m], [0., side, 0.], [0., 0., 1.], [long, *b, t], worn, of(500 + i as i32 * 2 + side as i32));
                    b.round = Some([inner, low + m - mid]);
                    if b.out()[0] * side < 0. { b.x = mul(b.x, -1.) }
                    l.boards.push(b);
                }
            }
            for x in &at { let to = |(p, n): &(V3, V3)| ([*x, p[1], p[2]], *n); band(&mut l.iron, &line.iter().map(to).collect::<Vec<_>>(), strap, iron, &nails.iter().map(to).filter(|n| !covered(n.0)).collect::<Vec<_>>(), nail) }
            d / 2. + out
        } else {
            let n = ((d / 0.13).round() as usize).clamp(2, 10);
            let (past, list) = (0.012f32, rows(d + 0.024, n, GAP, s ^ 6));
            for (i, [m, b]) in list.iter().enumerate() { l.boards.push(Board::new([0., m - d / 2. - past, low + t / 2. + j(i as i32, 50)], [1., 0., 0.], [0., 1., 0.], [w + 2. * past, *b, t], worn, of(400 + i as i32))) }
            hurt(&mut l.boards, *broken as f32 * 0.6, s ^ 4);
            for x in &at {
                // Over it, and down over its front and its back edge.
                let (z, y, r) = (low + t + out, d / 2. + past + out, 0.003f32);
                let mut line: Vec<(V3, V3)> = vec![([*x, -y, low + 0.003], [0., -1., 0.]), ([*x, -y, z - r], [0., -1., 0.])];
                line.extend((1..6).map(|i| { let a = i as f32 / 6. * PI / 2.; ([*x, -y + r - r * a.cos(), z - r + r * a.sin()], [0., -a.cos(), a.sin()]) }));
                line.extend((0..=20).map(|i| ([*x, (-y + r) * (1. - i as f32 / 10.), z], [0., 0., 1.])));
                line.extend((1..6).map(|i| { let a = i as f32 / 6. * PI / 2.; ([*x, y - r + r * a.sin(), z - r + r * a.cos()], [0., a.sin(), a.cos()]) }));
                line.extend([([*x, y, z - r], [0., 1., 0.]), ([*x, y, low + 0.003], [0., 1., 0.])]);
                band(&mut l.iron, &line, strap, iron, &list.iter().map(|[m, _]| ([*x, m - d / 2. - past, z], [0., 0., 1.])).collect::<Vec<_>>(), nail);
            }
            d / 2. + past + out
        };
        let turned = |p: V3| -> V3 { let (a, c) = ((*open as f32).to_radians(), [0., d / 2., low]); let q = sub(p, c); let (si, co) = (-a).sin_cos(); add(c, [q[0], q[1] * co - q[2] * si, q[1] * si + q[2] * co]) };
        if top {
            for b in l.boards {
                let o0 = turned([0.; 3]);
                o.boards.push(Board { at: turned(b.at), x: sub(turned(b.x), o0), y: sub(turned(b.y), o0), ..b });
            }
            o.iron.add(&l.iron, turned);
            o.brass.add(&l.brass, turned);
        }
        // ---- what shuts it, and what it turns on
        let front = d / 2. + out;
        if lock != "none" {
            let size = (h * 0.30).clamp(0.04, 0.14);
            let plate = Fitting::Keyhole { wide: size as f64 * 0.72, tall: size as f64 * 1.05, thick: 0.0024, head: nail.clone() };
            if lock == "key" {
                if body {
                    fitted(o, &plate, |p| [p[0], p[1] - front, p[2] + rim - size * 0.78]);
                    // Dark behind the hole.
                    let k = size * 0.72 * 0.2;
                    o.iron.turned([0., -front + 0.0002, rim - size * 0.78], [0., -1., 0.], [1., 0., 0.], &[[k, 0.], [k, 0.0004]], 24, 1., Edge::Plain);
                }
            } else if body && top && *open <= 0. {
                let long = hung;
                let f = Fitting::Hasp { long: long as f64, wide: (long * 0.46) as f64, thick: 0.0026, open: 0., lock: lock.clone(), head: nail.clone() };
                fitted(o, &f, |p| [p[0], p[1] - front.max(over) - if *bands % 2 == 1 || lid == "flat" { iron } else { 0. }, p[2] + rim - long * 0.62]);
            }
        }
        if body && top {
            let long = rail * 0.86;
            let f = Fitting::Hinge { kind: "leaf".into(), long: long as f64, wide: (long * 0.80) as f64, thick: 0.0026, open: 0., knuckles: 5, head: nail.clone() };
            if *open <= 0. && lid == "round" { for side in [-1f32, 1.] { let x = side * w * 0.24; fitted(o, &f, |p| [x - p[0], front - p[1], p[2] + low - 0.0012]) } }
        }
    }

    /// Its stuffs: each board by itself, then its iron and its brass.
    pub fn mats(&self) -> Vec<(u8, &'static str)> {
        let o = self.made();
        let n = o.boards.len();
        (0..n).map(|i| (i as u8, "Wood")).chain((!o.iron.is_empty()).then_some((n as u8, "Iron"))).chain((!o.brass.is_empty()).then_some((n as u8 + 1, "Brass"))).collect()
    }

    pub fn part(&self, i: usize) -> Skin {
        let o = self.made();
        let n = o.boards.len();
        if i < n { o.boards[i].work() } else if i == n { o.iron } else { o.brass }
    }
}
