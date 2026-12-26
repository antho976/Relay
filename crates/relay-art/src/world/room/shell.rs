//! What a room is built of: walls, floors, ceilings, doors and windows that snap to a grid. Every piece starts at
//! x = 0 and runs to its length; a wall's face is at y = 0 and looks to -y, its body lies behind it, so that a room of
//! whole metres inside is walls put end to end. A door or a window stands at the same place as the wall it is in.

use super::seat::fielded;
use super::shop::{at, cut8, disc, rr, turned, Mover, Shop};
use super::Piece;
use crate::tex::noise;
use crate::world::kit::Cut;
use relay_mesh::math::D3;
use std::f64::consts::TAU;

pub const MADE: [&str; 7] = ["timber", "stone", "plaster", "panelled", "brick", "tile", "panel"];
pub const WALLS: [&str; 3] = ["solid", "door", "window"];
pub const FLOORS: [&str; 5] = ["planks", "flagstone", "tile", "concrete", "deck"];
pub const CEILINGS: [&str; 5] = ["beams", "stone", "plaster", "tile", "deck"];
pub const DOORS: [&str; 5] = ["plank", "bars", "flush", "glazed", "slide"];
pub const WINDOWS: [&str; 5] = ["leaded", "barred", "casement", "sash", "slit"];

/// How thick a wall is.
pub const THICK: f64 = 0.24;

/// What a piece is made of, or which door or window, in a style.
pub fn usual(what: &str, style: &str) -> &'static str {
    let i = super::STYLES.iter().position(|s| *s == style).unwrap_or(1);
    match what {
        "wall" => ["timber", "plaster", "brick", "panel"][i],
        "floor" => ["planks", "planks", "planks", "deck"][i],
        "ceiling" => ["beams", "plaster", "plaster", "deck"][i],
        "door" => ["plank", "flush", "glazed", "slide"][i],
        _ => ["leaded", "casement", "sash", "slit"][i],
    }
}

/// The hole for a door or a window: how wide it is, and from how high to how high.
pub fn hole(of: &str) -> [f64; 3] {
    match of { "leaded" => [1.00, 0.95, 1.95], "barred" => [0.70, 1.95, 2.55], "casement" => [1.50, 0.75, 2.25], "sash" => [1.00, 0.80, 2.30], "slit" => [1.40, 1.15, 2.00], _ => [1.00, 0., 2.10] }
}

type Rect = [f64; 4];

/// A wall's face without its hole: left, right, above and below it.
fn around(l: f64, h: f64, o: Option<Rect>) -> Vec<Rect> {
    let Some([x0, x1, z0, z1]) = o else { return vec![[0., l, 0., h]] };
    let mut v = vec![[0., x0, 0., h], [x1, l, 0., h], [x0, x1, z1, h]];
    if z0 > 0.01 { v.push([x0, x1, 0., z0]) }
    v
}

/// `of` cut to a band of heights.
fn band(of: &[Rect], z0: f64, z1: f64) -> Vec<Rect> { of.iter().map(|r| [r[0], r[1], r[2].max(z0), r[3].min(z1)]).filter(|r| r[3] - r[2] > 0.004).collect() }

/// A tile that did not last, `half` as big each way: chipped at a corner, or gone. Of some that are gone a piece still
/// holds, and the bed they lay in shows the ridges of the trowel.
fn broken(s: &mut Shop, half: [f64; 2], q: D3, gone: bool) {
    let [hx, hz] = half;
    let kept = if gone { s.w.cut.next() < 0.62 && hx > 0.03 } else { true };
    // What is left of it lies in one corner; the line where it broke goes from one edge to the next.
    let (sx, sz) = (if s.w.cut.next() < 0.5 { 1. } else { -1. }, if s.w.cut.next() < 0.5 { 1. } else { -1. });
    let (u, v) = if gone { (s.w.cut.from(0.45, 1.75) * hx, s.w.cut.from(0.9, 2.6) * hz) } else { (s.w.cut.from(0.10, 0.42) * hx, s.w.cut.from(0.22, 0.85) * hz) };
    if kept {
        // From (hx - u) along the edge to (hz - v) down the side, seen from its own corner at (hx, hz).
        let (from, to) = ([hx - u, hz], [hx, hz - v]);
        // A break that would leave by the far edge leaves there.
        let to = if v > 2. * hz { [hx - u * (1. - 2. * hz / v), -hz] } else { to };
        let d = [to[0] - from[0], to[1] - from[1]];
        let l = d[0].hypot(d[1]).max(1e-6);
        let n = [-d[1] / l, d[0] / l];
        let m = if s.level() > 0 { 2 } else { (l / 0.008).ceil().clamp(3., 14.) as usize };
        let bow = s.w.cut.from(-0.10, 0.10) * l;
        let line: Vec<[f64; 2]> = (0..=m).map(|i| { let t = i as f64 / m as f64; let off = if i == 0 || i == m { 0. } else { bow * 4. * t * (1. - t) + s.w.cut.from(-0.0026, 0.0026) }; let t = if i == 0 || i == m { t } else { t + s.w.cut.from(-0.22, 0.22) / m as f64 }; [(from[0] + d[0] * t + n[0] * off).clamp(-hx, hx), (from[1] + d[1] * t + n[1] * off).clamp(-hz, hz)] }).collect();
        let mut o = line.clone();
        if gone { if to[1] > -hz { o.push([hx, hz]) } else { o.push([hx, -hz]); o.push([hx, hz]) } } else {
            for c in [[hx, -hz], [-hx, -hz], [-hx, hz]] { o.push(c) }
        }
        let flip = |c: &[f64; 2]| [c[0] * sx, c[1] * sz];
        let o: Vec<[f64; 2]> = o.iter().map(flip).collect();
        s.on(turned([0., -0.0065 + q[2], 0.], [90. + q[0] * 0.6, 0., q[1] * 0.6]), |s| {
            s.plate("Glazed", &o, -0.010, 0., 0.0011, 0.);
            // The clay under the glaze shows where it broke, a little farther out than the glass.
            if s.level() > 0 { return }
            let out = if gone { -1. } else { 1. };
            let far = |by: f64, z: f64| -> Vec<D3> { line.iter().map(|c| { let k = [c[0] + n[0] * by * out, c[1] + n[1] * by * out]; [k[0].clamp(-hx, hx) * sx, k[1].clamp(-hz, hz) * sz, z] }).collect() };
            let (a, b) = (far(-0.0009, -0.0004), far(0.0030, -0.0080));
            let rows = if (sx * sz > 0.) == gone { [a, b] } else { [b, a] };
            s.sheet_of("Bed", &rows);
        });
    }
    if s.level() > 0 || !gone { return }
    // The bed: ridges drawn by a toothed trowel, broken off here and there.
    let (tilt, bow) = (s.w.cut.from(-0.10, 0.10), s.w.cut.from(-0.006, 0.006));
    let n = (2. * hz / 0.0175) as usize;
    for i in 0..n {
        let z = -hz + 0.007 + i as f64 * (2. * hz - 0.012) / n as f64;
        let mut x = -hx + 0.003;
        while x < hx - 0.02 {
            let e = (x + s.w.cut.from(0.06, 0.24)).min(hx - 0.003);
            let line: Vec<D3> = (0..=4).map(|k| { let t = f64::from(k) / 4.; let x = x + (e - x) * t; let c = x / hx; [x, -0.0008 + s.w.cut.from(-0.0004, 0.0004), (z + tilt * x + bow * (1. - c * c) + s.w.cut.from(-0.0004, 0.0004)).clamp(-hz + 0.003, hz - 0.003)] }).collect();
            let r = s.w.cut.from(0.0026, 0.0040);
            s.taper("Bed", &line, &|q| r * (0.45 + 0.55 * (std::f64::consts::PI * q).sin().max(0.).sqrt()), 6);
            x = e + s.w.cut.from(0.004, 0.030);
        }
    }
}

impl Shop {
    /// Plaster over x and z: as flat as `y` says at each place, and gone where `on` is under 0, with an edge `t` thick.
    #[allow(clippy::too_many_arguments)]
    pub fn sheet(&mut self, mat: &'static str, r: Rect, step: f64, t: f64, y: &dyn Fn(f64, f64) -> f64, on: Option<&dyn Fn(f64, f64) -> f64>) {
        let step = step * f64::from(1u32 << self.level().min(3));
        let (nx, nz) = ((((r[1] - r[0]) / step).round() as usize).max(1), (((r[3] - r[2]) / step).round() as usize).max(1));
        let p = |i: f64, j: f64| [r[0] + (r[1] - r[0]) * i / nx as f64, r[2] + (r[3] - r[2]) * j / nz as f64];
        self.skin_of(mat, |k, x| {
            let mut ids: std::collections::HashMap<(i64, i64), u32> = Default::default();
            let mut id = |k: &mut crate::model::Skin, q: [f64; 2]| *ids.entry(((q[0] * 1e5).round() as i64, (q[1] * 1e5).round() as i64)).or_insert_with(|| k.point(x([q[0], y(q[0], q[1]), q[1]])));
            for i in 0..nx {
                for j in 0..nz {
                    let c = [[i, j], [i + 1, j], [i + 1, j + 1], [i, j + 1]].map(|c| p(c[0] as f64, c[1] as f64));
                    let v = c.map(|c| on.map_or(1., |f| f(c[0], c[1])));
                    if v.iter().all(|v| *v < 0.) { continue }
                    // The cell cut where it ends.
                    let mut poly: Vec<([f64; 2], bool)> = Vec::new();
                    for a in 0..4 {
                        let b = (a + 1) % 4;
                        if v[a] >= 0. { poly.push((c[a], false)) }
                        if (v[a] >= 0.) != (v[b] >= 0.) { let t = (v[a] / (v[a] - v[b])).clamp(0.02, 0.98); poly.push(([c[a][0] + (c[b][0] - c[a][0]) * t, c[a][1] + (c[b][1] - c[a][1]) * t], v[a] >= 0.)) }
                    }
                    if poly.len() < 3 { continue }
                    let n: Vec<u32> = poly.iter().map(|q| id(k, q.0)).collect();
                    let uv = |q: [f64; 2]| q.map(|v| v as f32);
                    for a in 1..poly.len() - 1 { k.tri([n[0], n[a], n[a + 1]], [uv(poly[0].0), uv(poly[a].0), uv(poly[a + 1].0)]) }
                    // Its broken edge, back to what it was laid on.
                    for a in 0..poly.len() {
                        let b = (a + 1) % poly.len();
                        if !poly[a].1 { continue }
                        let (p, q) = (poly[a].0, poly[b].0);
                        let deep = |k: &mut crate::model::Skin, q: [f64; 2]| k.point(x([q[0], y(q[0], q[1]) + t, q[1]]));
                        let front = [p, q].map(|q| k.point(x([q[0], y(q[0], q[1]), q[1]])));
                        let back = [deep(k, p), deep(k, q)];
                        let l = (q[0] - p[0]).hypot(q[1] - p[1]) as f32;
                        k.quad([front[1], front[0], back[0], back[1]], [[l, 0.], [0., 0.], [0., t as f32], [l, t as f32]]);
                    }
                }
            }
        });
    }

    /// A thin sheet through two lines, seen from the side where the second is over the first and they run to the right.
    pub fn sheet_of(&mut self, mat: &'static str, lines: &[Vec<D3>]) {
        self.skin_of(mat, |k, x| for w in lines.windows(2) {
            let mut run = 0f32;
            for i in 0..w[0].len() - 1 {
                let l = (0..3).map(|q| (w[0][i + 1][q] - w[0][i][q]).powi(2)).sum::<f64>().sqrt() as f32;
                let up = (0..3).map(|q| (w[1][i][q] - w[0][i][q]).powi(2)).sum::<f64>().sqrt() as f32;
                let id = [w[0][i], w[0][i + 1], w[1][i + 1], w[1][i]].map(|p| k.point(x(p)));
                k.quad(id, [[run, 0.], [run + l, 0.], [run + l, up], [run, up]]);
                run += l;
            }
        });
    }

    /// A plate that stands, its corners cut off.
    #[allow(clippy::too_many_arguments)]
    pub fn cut_front(&mut self, mat: &'static str, lo: [f64; 2], hi: [f64; 2], y: f64, t: f64, c: f64, r: f64) {
        let o = cut8(hi[0] - lo[0], hi[1] - lo[1], c);
        self.on(turned([(lo[0] + hi[0]) / 2., y, (lo[1] + hi[1]) / 2.], [90., 0., 0.]), |s| s.plate(mat, &o, -t, 0., r, 0.));
    }

    /// A moulding along x at a wall: a profile of (out, up) from its foot, closed by the wall.
    pub fn mould(&mut self, mat: &'static str, x0: f64, x1: f64, z: f64, prof: &[[f64; 2]]) {
        let line = |x: f64| -> Vec<D3> { prof.iter().map(|p| [x, -p[0], z + p[1]]).collect() };
        self.skin_of(mat, |k, x| {
            let (a, b) = (line(x0), line(x1));
            let mut v = 0f32;
            for i in 0..prof.len() - 1 {
                let l = (prof[i + 1][0] - prof[i][0]).hypot(prof[i + 1][1] - prof[i][1]) as f32;
                let id = [a[i], b[i], b[i + 1], a[i + 1]].map(|p| k.point(x(p)));
                let u = (x1 - x0) as f32;
                k.quad(id, [[0., v], [u, v], [u, v + l], [0., v + l]]);
                v += l;
            }
            for (l, far) in [(&a, false), (&b, true)] {
                let id: Vec<u32> = l.iter().map(|p| k.point(x(*p))).collect();
                for i in 1..id.len() - 1 { let (q, r) = if far { (i + 1, i) } else { (i, i + 1) }; k.tri([id[0], id[q], id[r]], [0, q, r].map(|j| [prof[j][0] as f32, prof[j][1] as f32])) }
            }
        });
    }
}

fn n2(x: f64, z: f64, size: f64, seed: u32) -> f64 { noise::smooth([(x / size) as f32, (z / size) as f32, 0.37], seed, [0; 3]) as f64 - 0.5 }

/// The skirting of a wall and the rail over it.
const SKIRT: [[f64; 2]; 8] = [[0., 0.], [0.016, 0.], [0.016, 0.095], [0.012, 0.104], [0.012, 0.110], [0.006, 0.118], [0.003, 0.122], [0., 0.123]];

/// Rows of stones: how high each is. Every wall has the same, so that they meet from piece to piece.
const ROWS: [f64; 11] = [0.32, 0.26, 0.30, 0.22, 0.34, 0.27, 0.24, 0.31, 0.25, 0.28, 0.21];

/// Stones over `of`, each row reaching past the end of the piece in turns, into the next.
fn stones(s: &mut Shop, l: f64, of: &[Rect], most: f64, y: f64, t: f64, inside: bool) {
    let c = s.cut;
    let mut z = 0.;
    for (i, h) in ROWS.iter().cycle().enumerate() {
        if z >= most - 0.02 { break }
        let top = if most - z - h < 0.10 { most } else { z + h };
        let past = if inside && i % 2 == 1 { 0.17 } else { 0. };
        // Under and over a hole a course runs on from side to side, with no joint where the hole ends.
        let mut run = band(of, z, top);
        run.sort_by(|a, b| a[0].total_cmp(&b[0]));
        run.dedup_by(|b, a| { let on = (a[1] - b[0]).abs() < 1e-6 && a[2] == b[2] && a[3] == b[3]; if on { a[1] = b[1] } on });
        for r in run {
            let (a0, b0) = (r[0], r[1]);
            let (left, right) = (a0 < 1e-6, (b0 - l).abs() < 1e-6);
            // Where a row ends flush it goes a finger's breadth into what it meets, so that no light comes through a corner.
            let nick = if inside && past == 0. { 0.010 } else { 0. };
            // The lowest row stands a little in the ground, so that no gap runs along the floor.
            let sill = if r[2] < 1e-6 { -0.015 } else { r[2] + 0.004 };
            let (mut a, end) = (a0 + if left { past - nick } else { 0. }, b0 + if right { past + nick } else { 0. });
            if left && past > 0. { s.block("Rock", [a0 - 0.012, y + 0.014, sill], [a0 + past, y + t, r[3] - 0.004], &c) }
            while a < end - 1e-6 {
                let mut b = a + s.w.d.from(0.26, 0.62) * (h / 0.28).sqrt();
                if end - b < 0.17 { b = end }
                let out = s.w.d.from(-0.016, 0.012);
                // Some are dressed sharp, some worn round, some with a corner gone.
                let k = s.w.d.next();
                let c = Cut { bevel: c.bevel * (0.35 + 1.0 * k), rough: c.rough * (0.7 + 0.9 * s.w.d.next()), bulge: if k < 0.4 { 0. } else { c.bulge * k }, grain: 0, knock: (c.knock * 2.2).min(0.45) };
                s.block("Rock", [a + 0.004, y + out, sill], [b - 0.004, y + t, r[3] - 0.004], &c);
                a = b;
            }
        }
        z = top;
    }
}

fn opening(p: &Piece) -> Option<Rect> {
    if p.kind == "solid" { return None }
    let of = p.with.get(1).map_or("plank", String::as_str);
    let [w, z0, z1] = hole(of);
    let c = p.size[0] / 2.;
    Some([c - w / 2., c + w / 2., z0, z1])
}

/// What stops a body: boxes round it, for a piece of a room.
pub fn bodies(p: &Piece) -> Vec<[D3; 2]> {
    let [l, t, h] = p.size;
    match p.what.as_str() {
        "wall" => around(l, h, opening(p)).into_iter().map(|r| [[r[0], 0., r[2]], [r[1], t, r[3]]]).collect(),
        "floor" => vec![[[0., 0., -h], [l, t, 0.]]],
        "ceiling" => vec![[[0., 0., 0.], [l, t, h]]],
        "corner" => vec![[[0., 0., 0.], [l, t, h]]],
        // A frame is its sides, so that who runs into it can still go through; what never opens is one.
        "door" | "window" => {
            let made = p.with.first().map_or("", String::as_str);
            let [w, z0, z1] = hole(made);
            let (x0, x1, f) = (l / 2. - w / 2., l / 2. + w / 2., 0.06);
            if matches!(made, "barred" | "slit") { return vec![[[x0, 0., z0], [x1, THICK, z1]]] }
            let mut v = vec![[[x0, 0., z0], [x0 + f, THICK, z1]], [[x1 - f, 0., z0], [x1, THICK, z1]], [[x0 + f, 0., z1 - f], [x1 - f, THICK, z1]]];
            if z0 > 0.01 { v.push([[x0 + f, 0., z0], [x1 - f, THICK, z0 + f]]) }
            v
        }
        _ => Vec::new(),
    }
}

pub fn wall(s: &mut Shop, p: &Piece) {
    let [l, t, h] = p.size;
    let o = opening(p);
    let of = around(l, h, o);
    let made = p.with.first().map_or("plaster", String::as_str);
    let sd = (p.seed % 1000) as u32;
    let age = p.age;
    match made {
        "timber" => {
            let foot = 0.42;
            for r in band(&of, 0., foot) { s.board("Mortar", [r[0], 0.03, r[2]], [r[1], t, r[3]]) }
            stones(s, l, &of, foot, 0.0, 0.15, true);
            let wood = Cut { bevel: 0.007, rough: 0.004, bulge: 0., grain: 0, knock: 0.05 };
            let out = -0.022;
            let beam = |s: &mut Shop, lo: D3, hi: D3| { let q = s.w.d.from(-0.006, 0.004); s.block("Wood", [lo[0], out + q, lo[2]], [hi[0], 0.13, hi[2]], &wood) };
            for r in band(&of, foot, foot + 0.15) { beam(s, [r[0], 0., r[2] + 0.001], [r[1], 0., r[3]]) }
            // A post at each end runs through to the top, and the rails are let into it: two stand together at a joint,
            // and in a corner one closes on the other.
            for (a, b) in [(0.0006, 0.09), (l - 0.09, l - 0.0006)] { let post = s.w.d.from(-0.010, -0.004); s.block("Wood", [a, out + post - 0.004, foot + 0.151], [b, 0.13, h], &wood) }
            for r in band(&of, h - 0.20, h) { beam(s, [if r[0] < 1e-6 { 0.088 } else { r[0] }, 0., r[2] + 0.001], [if (r[1] - l).abs() < 1e-6 { l - 0.088 } else { r[1] }, 0., r[3]]) }
            let (lo, hi) = (foot + 0.151, h - 0.20);
            let mut bays: Vec<Rect> = Vec::new();
            match o {
                None => {
                    let m = l / 2.;
                    if l > 1.5 { beam(s, [m - 0.07, 0., lo], [m + 0.07, 0., hi]); bays.extend([[0.09, m - 0.07, lo, hi], [m + 0.07, l - 0.09, lo, hi]]) } else { bays.push([0.09, l - 0.09, lo, hi]) }
                }
                Some([a, b, z0, z1]) => {
                    beam(s, [a - 0.13, 0., lo], [a, 0., hi]);
                    beam(s, [b, 0., lo], [b + 0.13, 0., hi]);
                    beam(s, [a, 0., z1], [b, 0., z1 + 0.14]);
                    if z0 > lo { beam(s, [a, 0., z0 - 0.12], [b, 0., z0]); bays.push([a, b, lo, z0 - 0.12]) }
                    bays.extend([[0.09, a - 0.13, lo, hi], [b + 0.13, l - 0.09, lo, hi], [a, b, z1 + 0.14, hi]]);
                }
            }
            let rail = 1.66;
            for (i, b) in bays.clone().into_iter().enumerate() {
                let (w, up) = (b[1] - b[0], b[3] - b[2]);
                if up > 1.6 && w > 0.25 {
                    beam(s, [b[0], 0., rail], [b[1], 0., rail + 0.12]);
                    if w > 0.5 {
                        // A brace leans to the post.
                        let flip = (i + sd as usize).is_multiple_of(2);
                        let (x0, x1) = if flip { (b[0], b[1]) } else { (b[1], b[0]) };
                        let lean = (x1 - x0) * 0.86;
                        s.limb("Wood", &[[x0 + lean, 0.042, b[2] - 0.02], [x0 + lean * 0.42, 0.040, (b[2] + rail) * 0.55], [x0 - lean * 0.02, 0.042, rail + 0.02]], &[[0.13, 0.125]; 3], 0.10, [0., 1., 0.]);
                    }
                }
                // It bellies out in the middle of its field and has drawn back from the wood round it.
                let y = move |x: f64, z: f64| { let e = (x - b[0]).min(b[1] - x).min(z - b[2]).min(b[3] - z).min(if up > 1.6 && w > 0.25 { ((z - rail - 0.06).abs() - 0.06).abs() } else { 9. }).max(0.); 0.010 + 0.016 * (-e / 0.030).exp() - 0.010 * (1. - (-e / 0.16).exp()) + n2(x, z, 0.42, 7 + sd) * 0.012 + n2(x, z, 0.12, 9 + sd) * 0.005 };
                s.sheet("Plaster", [b[0] - 0.02, b[1] + 0.02, b[2] - 0.02, b[3] + 0.02], 0.045, 0., &y, None);
                // Pegs that hold it together.
                if s.level() == 0 { for x in [b[0] - 0.045, b[1] + 0.045].into_iter().filter(|x| *x > 0.09 && *x < l - 0.09) { for z in [lo - 0.07, hi + 0.08] { s.stud("Wood", [x, out - 0.003, z], [0., -1., 0.], 0.013, 0.006) } } }
            }
            for r in &of { s.sheet("Plaster", [r[0], r[1], r[2].max(foot), r[3]], 0.5, 0., &|_, _| 0.13, None) }
            back(s, &of, t);
        }
        "stone" => {
            for r in &of { let past = |x: f64, e: f64| if x < 1e-6 || (x - l).abs() < 1e-6 { x + e } else { x }; s.board("Mortar", [past(r[0], -0.03), 0.026, r[2]], [past(r[1], 0.03), t - 0.02, r[3]]) }
            stones(s, l, &of, h, 0., 0.10, true);
            // The sides of its hole are stones too, laid through, and a worn step under a door.
            if let Some([a, b, z0, z1]) = o {
                if z0 < 0.01 { s.block("Rock", [a - 0.02, -0.030, -0.018], [b + 0.02, t + 0.012, 0.006], &Cut { bevel: 0.006, rough: 0.003, ..s.cut }) }
                let c = s.cut;
                let mut z = z0;
                let mut k = 0;
                while z < z1 - 0.01 { let up = if z1 - z < 0.5 { z1 } else { z + 0.30 }; let deep = if k % 2 == 0 { 0.30 } else { 0.18 }; for (e, out) in [(a, -1.), (b, 1.)] { let (x0, x1) = if out < 0. { (e - deep, e) } else { (e, e + deep) }; s.block("Rock", [x0, -0.022, z + 0.004], [x1, t, up - 0.004], &c) } z = up; k += 1 }
                s.block("Rock", [a - 0.24, -0.028, z1 + 0.003], [b + 0.24, t, z1 + 0.30], &c);
                if z0 > 0.1 { s.block("Rock", [a - 0.10, -0.040, z0 - 0.15], [b + 0.10, t, z0 - 0.003], &c) }
            }
            back(s, &of, t);
        }
        "brick" => {
            // Bricks where the plaster fell off them.
            let gone = {
                move |x: f64, z: f64| {
                    let edge = [x, l - x, h - z, z + 0.10].into_iter().chain(o.map(|o| ((o[0] - x).max(x - o[1]).max(o[2] - z).max(z - o[3])) - 0.02)).fold(9f64, f64::min);
                    let low = (1. - z / 1.3).clamp(0., 1.) * 0.10;
                    let v = n2(x, z, 0.62, 31 + sd) * 1.35 + n2(x, z, 0.21, 32 + sd) * 0.50 + n2(x, z, 0.07, 33 + sd) * 0.20 + low * 1.6;
                    (0.21 - 0.27 * age) - v + ((0.16 - edge) * 2.5).max(0.)
                }
            };
            let (rh, bl) = (0.075, 0.25);
            for r in &of { s.sheet("Mortar", *r, 0.5, 0., &|_, _| 0.022, None) }
            let c = Cut { bevel: 0.0025, rough: 0.0016, bulge: 0., grain: 0, knock: 0.05 };
            if s.level() < 2 {
                for i in 0..(h / rh) as usize {
                    let z = i as f64 * rh;
                    for j in 0..=(l / bl) as usize {
                        let x = (j as f64 - if i % 2 == 1 { 0.5 } else { 0. }) * bl;
                        let q = [[x, z], [x + bl, z], [x + bl, z + rh], [x, z + rh], [x + bl / 2., z + rh / 2.]];
                        if q.iter().all(|q| gone(q[0], q[1]) > 0.10) { continue }
                        for r in band(&of, z + 0.005, z + rh - 0.005) { let (a, b) = ((x + 0.005).max(r[0]), (x + bl - 0.005).min(r[1])); if b - a > 0.02 { let y = 0.009 + s.w.d.from(-0.003, 0.003); s.block("Brick", [a, y, r[2]], [b, 0.05, r[3]], &c) } }
                    }
                }
            }
            let y = move |x: f64, z: f64| { let near = (0.05 - gone(x, z)).max(0.) * 0.10; n2(x, z, 0.5, 41 + sd) * 0.006 * (x.min(l - x) / 0.2).clamp(0., 1.) - near.min(0.004) };
            for r in &of { s.sheet("Plaster", *r, 0.05, 0.020, &y, Some(&gone)) }
            for r in band(&of, 0., 0.02) { s.mould("Skirt", r[0], r[1], 0., &SKIRT.map(|p| [p[0] * 1.2 + if p[0] > 0. { 0.002 } else { 0. }, p[1] * 1.35])) }
            back(s, &of, t);
        }
        "tile" => {
            let top = 2.10;
            let (ux, uz) = (0.20, 0.10);
            if s.level() > 1 { for r in band(&of, 0., top) { s.board("Tile", [r[0], -0.008, r[2]], [r[1], 0.05, r[3]]) } } else {
                // Each tile by itself, set by eye: none quite flat, a few of them gone from an old wall.
                for r in band(&of, 0., top) { s.sheet("Mortar", r, 0.5, 0., &|_, _| 0.001, None) }
                let c = Cut { bevel: 0.0032, rough: 0.0006, bulge: 0., grain: 0, knock: 0.02 * age };
                for j in 1..(top / uz).round() as usize {
                let z = j as f64 * uz;
                // Under and over a hole a row goes on unbroken from one side to the other.
                let mut row: Vec<Rect> = Vec::new();
                let mut parts = band(&of, z, z + uz);
                parts.sort_by(|a, b| a[0].total_cmp(&b[0]));
                for r in parts { match row.last_mut() { Some(q) if (q[1] - r[0]).abs() < 1e-6 && (q[2] - r[2]).abs() + (q[3] - r[3]).abs() < 1e-6 => q[1] = r[1], _ => row.push(r) } }
                for i in 0..=(l / ux).round() as usize {
                    let x = (i as f64 - if j % 2 == 1 { 0.5 } else { 0. }) * ux;
                    for r in &row {
                        let (a, b) = (x.max(r[0]) + 0.0015, (x + ux).min(r[1]) - 0.0015);
                        if b - a < 0.012 { continue }
                        // A whole one lies over the join, a hair before the half that the next piece begins with.
                        let over = x < l - 0.01 && x + ux > l + 0.01 && r[1] > l - 0.001;
                        let b = if over { x + ux - 0.0015 } else { b };
                        let q = if over { [0., 0., -0.0030] } else { [s.w.d.from(-0.7, 0.7), s.w.d.from(-0.5, 0.5), s.w.d.from(-0.0012, 0.0008)] };
                        let gone = !over && s.w.d.next() < 0.035 * age;
                        if gone || (!over && b - a > 0.15 && s.w.cut.next() < 0.085 * age) { s.on(at([(a + b) / 2., 0., z + uz / 2.]), |s| broken(s, [(b - a) / 2., uz / 2. - 0.0015], q, gone)); continue }
                        s.on(turned([(a + b) / 2., -0.0065 + q[2], z + uz / 2.], [q[0], 0., q[1]]), |s| {
                            let (hx, hz) = ((b - a) / 2., uz / 2. - 0.0015);
                            s.block("Glazed", [-hx, 0., -hz], [hx, 0.010, hz], &c);
                            // A few have cracked, each in its own line from one edge to another, and dirt has gone in.
                            if s.level() > 0 || s.w.cut.next() > 0.03 + 0.055 * age { return }
                            let (e, top) = (hx - 0.004, if s.w.cut.next() < 0.5 { 1. } else { -1. });
                            let from = [s.w.cut.from(-0.75, 0.75) * e, top * (hz - 0.001)];
                            let to = if s.w.cut.next() < 0.6 { [(from[0] + s.w.cut.from(-0.07, 0.07)).clamp(-e, e), -top * (hz - 0.001)] } else { [if from[0] < 0. { -hx + 0.001 } else { hx - 0.001 }, top * hz * s.w.cut.from(-0.8, 0.2)] };
                            let d = [to[0] - from[0], to[1] - from[1]];
                            let l = d[0].hypot(d[1]).max(1e-6);
                            let n = [-d[1] / l, d[0] / l];
                            let m = 6;
                            let mut rows: [Vec<D3>; 2] = [Vec::new(), Vec::new()];
                            for i in 0..=m {
                                let t = i as f64 / m as f64;
                                let off = if i == 0 || i == m { 0. } else { s.w.cut.from(-0.0032, 0.0032) };
                                let wide = s.w.cut.from(0.00022, 0.00055);
                                for (k, q) in [-1., 1.].into_iter().enumerate() { rows[k].push([from[0] + d[0] * t + n[0] * (off + q * wide), -0.00025, from[1] + d[1] * t + n[1] * (off + q * wide)]) }
                            }
                            s.sheet_of("Mortar", &rows);
                        });
                    }
                } }
            }
            for r in band(&of, top, h) { s.sheet("Plaster", r, 1., 0., &|_, _| 0., None) }
            // Trim stops behind the casing of what is in the wall, and none runs over it.
            let shy = |r: &Rect| -> [f64; 2] { let e = 0.070; o.map_or([r[0], r[1]], |o| [if (r[0] - o[1]).abs() < 1e-6 { r[0] + e } else { r[0] }, if (r[1] - o[0]).abs() < 1e-6 { r[1] - e } else { r[1] }]) };
            for r in band(&of, top - 0.01, top + 0.01) { if o.is_some_and(|o| r[0] >= o[0] - 1e-6 && r[1] <= o[1] + 1e-6) { continue } let [a, b] = shy(&r); s.mould("Trimtile", a, b, top - 0.012, &[[0.004, 0.], [0.016, 0.004], [0.020, 0.014], [0.018, 0.026], [0.010, 0.034], [0., 0.036]]) }
            for r in band(&of, 0., 0.02) { let [a, b] = if o.is_some_and(|o| o[2] < 0.01) { shy(&r) } else { [r[0], r[1]] }; s.mould("Trimtile", a, b, 0., &[[0., 0.], [0.020, 0.], [0.018, 0.10], [0.010, 0.112], [0., 0.114]]) }
            back(s, &of, t);
        }
        "panel" => hull(s, p, &of, o),
        made => {
            for r in &of { s.sheet("Plaster", *r, if s.level() == 0 { 0.5 } else { 2. }, 0., &|_, _| 0., None) }
            for r in band(&of, 0., 0.02) { s.mould("Skirt", r[0], r[1], 0., &SKIRT) }
            if made == "panelled" {
                // Frames of moulding, and a rail to lean on.
                for r in band(&of, 0.90, 0.92) { s.mould("Skirt", r[0], r[1], 0.90, &[[0., 0.], [0.010, 0.002], [0.012, 0.012], [0.024, 0.020], [0.026, 0.032], [0.018, 0.042], [0.006, 0.048], [0., 0.050]]) }
                let mut fields: Vec<Rect> = Vec::new();
                for r in of.iter().filter(|r| r[1] - r[0] > 0.3) {
                    let n = ((r[1] - r[0]) / 0.95).round().max(1.);
                    let w = (r[1] - r[0]) / n;
                    for k in 0..n as usize { let (a, b) = (r[0] + w * k as f64 + 0.08, r[0] + w * (k + 1) as f64 - 0.08); for (z0, z1) in [(0.20f64, 0.82f64), (1.04, h - 0.22)] { let (z0, z1) = (z0.max(r[2] + if r[2] > 0.1 { 0.10 } else { 0. }), z1.min(r[3] - 0.08)); if z1 - z0 > 0.18 { fields.push([a, b, z0, z1]) } } }
                }
                // Cut with a moulding plane: a bead, a hollow, a step down to the wall.
                let section = [[0., 0.], [0., 0.007], [0.004, 0.010], [0.010, 0.017], [0.017, 0.020], [0.023, 0.017], [0.026, 0.012], [0.031, 0.0095], [0.038, 0.009], [0.041, 0.005], [0.043, 0.]];
                for f in fields {
                    s.on(at([(f[0] + f[1]) / 2., 0., f[2]]), |s| super::scene::mitred(s, "Skirt", [f[1] - f[0], f[3] - f[2]], &section));
                }
            }
            back(s, &of, t);
        }
    }
}

/// The side of it nobody lives on.
fn back(s: &mut Shop, of: &[Rect], t: f64) {
    for r in of {
        s.skin_of("Plaster", |k, x| {
            let id = [[r[0], r[2]], [r[1], r[2]], [r[1], r[3]], [r[0], r[3]]].map(|q| k.point(x([q[0], t, q[1]])));
            let uv = [[r[0], r[2]], [r[1], r[2]], [r[1], r[3]], [r[0], r[3]]].map(|q| q.map(|v| v as f32));
            k.quad([id[1], id[0], id[3], id[2]], [uv[1], uv[0], uv[3], uv[2]]);
        });
    }
}

/// The wall of a ship or a station: ribs, plates that come off, lines of light, what runs along the floor.
fn hull(s: &mut Shop, p: &Piece, of: &[Rect], o: Option<Rect>) {
    let [l, t, h] = p.size;
    let sd = p.seed;
    for r in of { s.board("Dark", [r[0], 0.036, r[2]], [r[1], t - 0.02, r[3]]) }
    // A rib stands where two pieces meet.
    let rib = cut8(0.16, 0.13, 0.034);
    s.on(at([0., 0.010, 0.]), |s| s.plate("Panel", &rib, 0., h, 0.002, 0.002));
    for z in [0.16, 1.05, h - 0.30] { s.cut_front("Dark", [-0.030, z], [0.030, z + 0.10], -0.0575, 0.006, 0.010, 0.001) }
    for z in [0.62, 2.30] { for x in [-0.052, 0.052] { s.stud("Steel", [x, -0.055, z], [0., -1., 0.], 0.006, 0.003) } }
    let plate = |s: &mut Shop, mat: &'static str, lo: [f64; 2], hi: [f64; 2], y: f64| {
        s.cut_front(mat, lo, hi, y, 0.030, 0.032, 0.0035);
        if s.level() == 0 { for (x, z) in [(lo[0] + 0.045, lo[1] + 0.026), (hi[0] - 0.045, lo[1] + 0.026), (lo[0] + 0.045, hi[1] - 0.026), (hi[0] - 0.045, hi[1] - 0.026)] { s.stud("Steel", [x, y, z], [0., -1., 0.], 0.0055, 0.0015) } }
    };
    let mut cols: Vec<[f64; 2]> = Vec::new();
    match o { None => { let n = (l).round().max(1.) as usize; for k in 0..n { let (a, b) = (l * k as f64 / n as f64, l * (k + 1) as f64 / n as f64); cols.push([a + if k == 0 { 0.088 } else { 0.006 }, b - if k + 1 == n { 0.088 } else { 0.006 }]) } } Some(o) => cols.extend([[0.088, o[0] - 0.012], [o[1] + 0.012, l - 0.088]]) }
    // Its foot leans out; pipes run over it.
    let foot = [[0., 0.], [0.055, 0.], [0.055, 0.045], [0.030, 0.26], [0.012, 0.275], [0., 0.275]];
    let line = 1.98;
    for (k, c) in cols.iter().enumerate() {
        let clear = |x: f64, e: f64| match o { Some(o) if o[2] < 0.01 && (x - o[usize::from(e > 0.)]).abs() < 0.02 => x + e * 0.115, _ => x };
        let (f0, f1) = (clear(c[0], 1.), clear(c[1], -1.));
        s.mould("Dark", f0, f1, 0., &foot);
        for z in [0.075, 0.115] { s.board("Rubber", [f0 + 0.02, -0.056, z], [f1 - 0.02, -0.02, z + 0.014]) }
        let w = c[1] - c[0];
        // What has a hatch and a screen needs room beside a door.
        let which = if w < 0.55 { 0 } else { (sd as usize + k) % 3 };
        if w < 0.30 { plate(s, "Panel", [c[0], 0.300], [c[1], line - 0.02], 0.); plate(s, "Panel", [c[0], line + 0.055], [c[1], h - 0.02], 0.); continue }
        match which {
            0 => {
                plate(s, "Panel", [c[0], 0.300], [c[1], 1.08], 0.);
                plate(s, "Panel", [c[0], 1.092], [c[1], line - 0.02], 0.);
                if w > 0.55 && s.level() == 0 {
                    // Where one is, sprayed on; a line of colour under it; what may be done here, in small print.
                    // The same on every wall of one place, as a place has one name.
                    if sd.is_multiple_of(4) { super::scene::stencil(s, "Panel2", "BAY 4", [c[0] + 0.085, 1.72], -0.0006, 0.085) }
                    s.front("Lacquer", [c[0] + 0.085, 1.672], [c[0] + 0.30, 1.684], -0.0004, 0.0005, 0., 0.);
                    super::case::printed(s, "Panel2", "Panel", [c[1] - 0.25, 0.37], 0.042, -0.0004);
                }
            }
            1 => {
                plate(s, "Panel", [c[0], 0.300], [c[1], 0.78], 0.);
                // A grille over what breathes behind it.
                let (z0, z1) = (0.792, 1.30);
                s.cut_front("Dark", [c[0], z0], [c[1], z1], 0.012, 0.02, 0.032, 0.003);
                let n = 11 >> s.level().min(1);
                for i in 0..n { let z = z0 + 0.05 + (z1 - z0 - 0.10) * i as f64 / (n - 1) as f64; s.on(turned([(c[0] + c[1]) / 2., 0.004, z], [-32., 0., 0.]), |s| s.board("Steel", [-w / 2. + 0.05, -0.016, -0.0022], [w / 2. - 0.05, 0.014, 0.0022])) }
                plate(s, "Panel", [c[0], 1.312], [c[1], line - 0.02], 0.);
                if w > 0.55 && s.level() == 0 { super::case::printed(s, "Panel2", "Panel", [c[0] + 0.075, 1.385], 0.036, -0.0004); s.front("Lacquer", [c[0] + 0.075, 1.350], [c[0] + 0.115, 1.356], -0.0004, 0.0005, 0., 0.) }
            }
            _ => {
                plate(s, "Panel", [c[0], 0.300], [c[1], 1.42], 0.);
                // A hatch with a handle, and a small screen by it.
                s.cut_front("Panel", [c[0] + 0.10, 0.44], [c[1] - 0.10, 1.02], -0.010, 0.012, 0.05, 0.003);
                s.cut_front("Dark", [c[0] + w / 2. - 0.07, 0.70], [c[0] + w / 2. + 0.07, 0.76], -0.012, 0.004, 0.008, 0.001);
                s.bar("Steel", &[[c[0] + w / 2. - 0.05, -0.012, 0.73], [c[0] + w / 2. - 0.05, -0.030, 0.73], [c[0] + w / 2. + 0.05, -0.030, 0.73], [c[0] + w / 2. + 0.05, -0.012, 0.73]], 0.005, 10);
                s.cut_front("Dark", [c[0] + 0.12, 1.14], [c[0] + 0.36, 1.32], -0.012, 0.012, 0.014, 0.002);
                s.front("Screen", [c[0] + 0.132, 1.152], [c[0] + 0.348, 1.308], -0.0128, 0.002, 0.006, 0.);
                plate(s, "Panel", [c[0], 1.432], [c[1], line - 0.02], 0.);
            }
        }
        // A line of light in a groove.
        s.board("Dark", [c[0], 0.004, line - 0.014], [c[1], 0.036, line + 0.048]);
        s.board("Glow", [c[0] + 0.03, -0.001, line + 0.006], [c[1] - 0.03, 0.010, line + 0.028]);
        s.shines([(c[0] + c[1]) / 2., -0.10, line], 9., false);
        plate(s, "Panel", [c[0], line + 0.055], [c[1], h - 0.24], 0.);
        plate(s, "Lacquer", [c[0], h - 0.228], [c[1], h - 0.02], -0.014);
    }
    if let Some([a, b, ..]) = o {
        for r in band(of, 0., h).into_iter().filter(|r| (r[0] - a).abs() < 1e-6) {
            if r[3] - r[2] < 0.06 { continue }
            plate(s, "Panel", [a, if r[2] < 0.01 { 0.300 } else { r[2] + 0.012 }], [b, if r[3] > h - 0.01 { h - 0.02 } else { r[3] - 0.012 }], 0.);
            if r[2] < 0.01 { s.mould("Dark", a, b, 0., &foot) }
        }
    }
    back(s, of, t);
}

/// A floor from (0, 0) to its size, walked on at z = 0.
pub fn floor(s: &mut Shop, p: &Piece) {
    let [w, d, t] = p.size;
    let sd = (p.seed % 1000) as u32;
    let made = p.with.first().map_or("planks", String::as_str);
    let c = s.cut;
    match made {
        "flagstone" => {
            s.board("Mortar", [-0.11, -0.11, -t], [w + 0.11, d + 0.11, -0.012 - 0.0004 * f64::from(sd % 5)]);
            let n = (d / 0.42).round().max(1.) as usize;
            for i in 0..n {
                let (a, b) = (d * i as f64 / n as f64, d * (i + 1) as f64 / n as f64);
                let past = if i % 2 == 1 { 0.22 } else { 0. };
                if past > 0. { s.block("Flag", [0.005, a + 0.005, -0.05], [past - 0.005, b - 0.005, -0.006], &c) }
                let mut x = past;
                while x < w + past - 1e-6 {
                    let mut e = x + s.w.d.from(0.38, 0.78);
                    if w + past - e < 0.26 { e = w + past }
                    let up = s.w.d.from(-0.004, 0.003);
                    // Now and then two small ones where another has one.
                    if s.w.d.next() < 0.22 { let m = (a + b) / 2. + s.w.d.from(-0.04, 0.04); s.block("Flag", [x + 0.005, a + 0.005, -0.05], [e - 0.005, m - 0.005, up], &c); s.block("Flag", [x + 0.005, m + 0.005, -0.05], [e - 0.005, b - 0.005, up - 0.002], &c) } else { s.block("Flag", [x + 0.005, a + 0.005, -0.05], [e - 0.005, b - 0.005, up], &c) }
                    x = e;
                }
            }
        }
        "tile" => s.board("Tile", [0., 0., -t], [w, d, 0.]),
        "concrete" => s.sheet_flat("Concrete", w, d, 0.25, &|x, y| n2(x, y, 0.7, 3 + sd) * 0.003),
        "deck" => {
            s.board("Dark", [-0.11, -0.11, -t], [w + 0.11, d + 0.11, -0.030 - 0.0004 * f64::from(sd % 5)]);
            // Plates a metre square, one in some of them a grille.
            for i in 0..w.round() as usize { for j in 0..d.round() as usize {
                let (x, y) = (i as f64, j as f64);
                let o = cut8(0.988, 0.988, 0.045);
                let grille = (i + j * 2 + p.seed as usize).is_multiple_of(4);
                if grille {
                    for (a, b) in [([0.006, 0.006], [0.994, 0.09]), ([0.006, 0.91], [0.994, 0.994]), ([0.006, 0.09], [0.09, 0.91]), ([0.91, 0.09], [0.994, 0.91])] { s.board("Panelfloor", [x + a[0], y + a[1], -0.03], [x + b[0], y + b[1], 0.]) }
                    let n = 24 >> s.level().min(2);
                    for q in 0..n { let u = 0.09 + 0.82 * (q as f64 + 0.5) / n as f64; s.board("Steel", [x + u - 0.0035, y + 0.09, -0.026], [x + u + 0.0035, y + 0.91, -0.002]) }
                    if s.level() == 0 { for q in 1..5 { let v = 0.09 + 0.82 * q as f64 / 5.; s.board("Steel", [x + 0.09, y + v - 0.004, -0.024], [x + 0.91, y + v + 0.004, -0.008]) } }
                } else {
                    s.on(at([x + 0.5, y + 0.5, 0.]), |s| s.plate("Panelfloor", &o, -0.028, 0., 0.003, 0.));
                    // Small raised bars, so that nobody slips.
                    if s.level() == 0 && (i + j * 3 + p.seed as usize) % 4 == 1 { for a in 0..7 { for b in 0..7 { let (u, v) = (x + 0.14 + 0.12 * a as f64, y + 0.14 + 0.12 * b as f64); let turn = (a + b) % 2 == 0; let (hx, hy) = if turn { (0.022, 0.004) } else { (0.004, 0.022) }; s.block("Panelfloor", [u - hx, v - hy, -0.002], [u + hx, v + hy, 0.0022], &Cut { bevel: 0.0016, rough: 0., bulge: 0., grain: 0, knock: 0. }) } } }
                    for (a, b) in [(0.055, 0.055), (0.945, 0.055), (0.055, 0.945), (0.945, 0.945)] { s.on(at([x + a, y + b, -0.001]), |s| s.turned("Steel", &[[0.012, 0.], [0.011, 0.0022], [0.004, 0.0024], [0.0035, 0.0008], [0., 0.0008]], 12)) }
                }
            } }
        }
        _ => {
            // Boards run along x; every second one reaches into the next piece.
            let new = p.style == "modern";
            let wide = if new { 0.16 } else if p.style == "medieval" { 0.22 } else { 0.14 };
            let n = (d / wide).round().max(1.) as usize;
            s.board("Dark", [-0.11, -0.11, -t], [w + 0.11, d + 0.11, -0.030 - 0.0004 * f64::from(sd % 5)]);
            let past_of = |i: usize| [0., 0.62, 0.30, 0.86][i % 4] * if w > 1.2 { 1. } else { 0.3 };
            for i in 0..n {
                let (a, b) = (d * i as f64 / n as f64, d * (i + 1) as f64 / n as f64);
                let gap = if new { 0.0006 } else { 0.0020 + 0.0012 * p.age };
                let past = past_of(i);
                let bv = Cut { bevel: if new { 0.0012 } else { 0.0032 }, rough: if new { 0. } else { 0.0012 }, bulge: 0., grain: 0, knock: 0. };
                if past > 0. { s.block("Floor", [0., a + gap, -0.028], [past - 0.001, b - gap, -0.0015], &bv) }
                let up = if new { 0. } else { s.w.d.from(-0.0025, 0.0010) * (0.5 + p.age) };
                s.block("Floor", [past + 0.0006, a + gap, -0.028], [w + past - 0.0006, b - gap, up], &bv);
                if !new && s.level() == 0 { for x in [past + 0.035, past + w / 2., past + w - 0.035] { for q in [a + (b - a) * 0.22, a + (b - a) * 0.78] { s.on(at([x + s_j(x, q) * 0.006, q, up - 0.0012]), |s| s.turned("Iron", &[[0.0052, 0.], [0.0048, 0.0016], [0., 0.0020]], 7)) } } }
            }
        }
    }
}

fn s_j(x: f64, y: f64) -> f64 { noise::unit(noise::hash((x * 977.) as i32, (y * 991.) as i32, 5, 3)) as f64 - 0.5 }

impl Shop {
    /// A floor or a ceiling that is not quite even, over x and y.
    pub fn sheet_flat(&mut self, mat: &'static str, w: f64, d: f64, step: f64, z: &dyn Fn(f64, f64) -> f64) {
        self.on(turned([0.; 3], [-90., 0., 0.]), |s| s.sheet(mat, [0., w, 0., d], step, 0., &|x, q| -z(x, q), None));
    }

    /// The same seen from under it, gone where `on` is under 0.
    #[allow(clippy::too_many_arguments)]
    pub fn sheet_under(&mut self, mat: &'static str, w: f64, d: f64, step: f64, z: &dyn Fn(f64, f64) -> f64, t: f64, on: Option<&dyn Fn(f64, f64) -> f64>) {
        self.on(turned([0., d, 0.], [90., 0., 0.]), |s| s.sheet(mat, [0., w, 0., d], step, t, z, on));
    }
}

/// A ceiling over (0, 0) to its size, its underside at z = 0, beams hanging under that.
pub fn ceiling(s: &mut Shop, p: &Piece) {
    let [w, d, t] = p.size;
    let sd = (p.seed % 1000) as u32;
    let made = p.with.first().map_or("plaster", String::as_str);
    match made {
        "beams" => {
            let n = (d / 0.24).round() as usize;
            for i in 0..n { let (a, b) = (d * i as f64 / n as f64, d * (i + 1) as f64 / n as f64); let q = s.w.d.from(0., 0.004); s.board("Wood", [0.0005, a + 0.0025, q], [w - 0.0005, b - 0.0025, 0.03]) }
            let c = Cut { bevel: 0.009, rough: 0.006, bulge: 0., grain: 0, knock: 0.05 };
            let m = (w / 0.66).round().max(1.) as usize;
            for i in 0..m { let x = w * (i as f64 + 0.5) / m as f64; let wide = s.w.d.from(0.062, 0.072); s.block("Wood", [x - wide, 0., -0.17], [x + wide, d, 0.004], &c) }
            // What the joists lie on, held together with iron where one ends.
            s.block("Wood", [0.002, -0.11, -0.37], [w - 0.002, 0.11, -0.165], &Cut { bevel: 0.012, ..c });
            s.block("Iron", [-0.045, -0.118, -0.378], [0.045, 0.118, -0.160], &Cut { bevel: 0.002, rough: 0., bulge: 0., grain: 0, knock: 0. });
            for z in [-0.31, -0.22] { for x in [-0.024, 0.024] { s.stud("Iron", [x, 0.118, z], [0., 1., 0.], 0.009, 0.006); s.stud("Iron", [x, -0.118, z], [0., -1., 0.], 0.009, 0.006) } }
            s.board("Dark", [-0.2, -0.2, 0.03], [w + 0.2, d + 0.2, t]);
        }
        "stone" => {
            // It lies on the walls, so that no light comes in over them.
            s.board("Mortar", [-0.2, -0.2, 0.024 + 0.0004 * f64::from(sd % 5)], [w + 0.2, d + 0.2, t]);
            let c = s.cut;
            let n = (d / 0.5).round().max(1.) as usize;
            for i in 0..n { let (a, b) = (d * i as f64 / n as f64, d * (i + 1) as f64 / n as f64); let mut x = 0.; while x < w - 1e-6 { let mut e = x + s.w.d.from(0.6, 1.1); if w - e < 0.35 { e = w } let q = s.w.d.from(-0.01, 0.012); s.block("Rock", [x + 0.004, a + 0.004, q], [e - 0.004, b - 0.004, 0.06], &c); x = e } }
        }
        "tile" => {
            // Panels hung in a grid of metal, one of them a lamp.
            s.board("Dark", [-0.2, -0.2, 0.030], [w + 0.2, d + 0.2, t.max(0.12)]);
            let (nx, ny) = ((w / 0.5).round() as usize, (d / 0.5).round() as usize);
            let (ux, uy) = (w / nx as f64, d / ny as f64);
            for i in 0..nx { s.board("Skirt", [i as f64 * ux - 0.012, 0., -0.004], [i as f64 * ux + 0.012, d, 0.004]) }
            for j in 0..ny { s.board("Skirt", [0., j as f64 * uy - 0.012, -0.0035], [w, j as f64 * uy + 0.012, 0.004]) }
            for i in 0..nx { for j in 0..ny {
                let (x, y) = (i as f64 * ux, j as f64 * uy);
                let gone = p.style == "worn" && s.w.d.next() < 0.10 * p.age;
                if gone { continue }
                let tip = if p.style == "worn" && s.w.d.next() < 0.12 { [s.w.d.from(-3., 3.), s.w.d.from(-3., 3.), 0.] } else { [0.; 3] };
                s.on(turned([x + ux / 2., y + uy / 2., 0.010], tip), |s| s.board("Ceil", [-ux / 2. + 0.006, -uy / 2. + 0.006, 0.], [ux / 2. - 0.006, uy / 2. - 0.006, 0.016]));
            } }
        }
        "deck" => {
            s.board("Dark", [-0.2, -0.2, 0.05], [w + 0.2, d + 0.2, t]);
            let o = cut8(w - 0.016, d / 2. - 0.17, 0.05);
            for (y, _) in [(d * 0.25 - 0.045, 0), (d * 0.75 + 0.045, 1)] { s.on(at([w / 2., y, 0.]), |s| s.plate("Panel", &o, 0., 0.045, 0.0, 0.004)) }
            // A trough of light down its middle, pipes beside it.
            s.board("Panel", [0.004, d / 2. - 0.125, -0.030], [w - 0.004, d / 2. - 0.085, 0.045]);
            s.board("Panel", [0.004, d / 2. + 0.085, -0.030], [w - 0.004, d / 2. + 0.125, 0.045]);
            s.board("Dark", [0., d / 2. - 0.085, 0.020], [w, d / 2. + 0.085, 0.045]);
            let m = w.round().max(1.) as usize;
            for i in 0..m { let (a, b) = (w * i as f64 / m as f64 + 0.10, w * (i + 1) as f64 / m as f64 - 0.10); s.on(at([(a + b) / 2., d / 2., 0.]), |s| { let o = rr(b - a, 0.075, 0.037, 6); s.plate("Glow", &o, -0.004, 0.018, 0., 0.008) }); s.shines([(a + b) / 2., d / 2., -0.09], 42., false) }
            for y in [0.10, 0.155] { let r = 0.018; s.bar("Steel", &[[0., y, -0.024], [w / 2., y, -0.024], [w, y, -0.024]], r, 12); for i in 0..2 { let x = w * (i as f64 + 0.5) / 2.; s.board("Dark", [x - 0.012, y - 0.026, -0.030], [x + 0.012, y + 0.026, 0.004]) } }
        }
        _ => {
            s.board("Dark", [-0.2, -0.2, 0.030], [w + 0.2, d + 0.2, t.max(0.12)]);
            if p.style == "worn" {
                let age = p.age;
                let on = move |x: f64, y: f64| { let e = x.min(w - x).min(y).min(d - y); 0.50 - 0.22 * age - (n2(x, y, 0.55, 51 + sd) + n2(x, y, 0.16, 52 + sd) * 0.45 + n2(x, y, 0.06, 53 + sd) * 0.2) + ((0.14 - e) * 3.).max(0.) };
                s.sheet_under("Plaster", w, d, 0.05, &|x, y| n2(x, y, 0.4, 54) * -0.008, 0.016, Some(&on));
                // The laths it held to.
                let n = (d / 0.04) as usize;
                if s.level() == 0 { for i in 0..n { let y = i as f64 * 0.04; let near = (0..12).any(|k| on(w * (k as f64 + 0.5) / 12., y + 0.02) < 0.06); if near { let q = s.w.d.from(0., 0.003); s.board("Trim", [0., y + 0.005, 0.017 + q], [w, y + 0.035, 0.024 + q]) } } }
            } else { s.sheet_under("Plaster", w, d, 1., &|_, _| 0., 0., None) }
        }
    }
}

/// A door in its frame, for a hole a metre wide and 2.1 m high in the middle of its piece.
pub fn door(s: &mut Shop, p: &Piece) {
    let made = p.with.first().map_or("plank", String::as_str);
    let c = p.size[0] / 2.;
    let [w, _, h] = hole(made);
    let (x0, x1) = (c - w / 2., c + w / 2.);
    let t = THICK;
    match made {
        "plank" | "bars" => {
            let bars = made == "bars";
            let f = 0.07;
            let (stuff, big) = if bars { ("Iron", Cut { bevel: 0.002, rough: 0., bulge: 0., grain: 0, knock: 0. }) } else { ("Wood", Cut { bevel: 0.006, rough: 0.003, bulge: 0., grain: 0, knock: 0. }) };
            let f = if bars { 0.035 } else { f };
            let (y0, y1) = if bars { (0.02, 0.06) } else { (-0.035, t * 0.75) };
            s.block(stuff, [x0, y0, 0.], [x0 + f, y1, h - f], &big);
            s.block(stuff, [x1 - f, y0, 0.], [x1, y1, h - f], &big);
            s.block(stuff, [x0, y0, h - f], [x1, y1, h], &big);
            if !bars { s.block("Rock", [x0, -0.02, -0.02], [x1, t, 0.012], &Cut { bevel: 0.008, rough: 0.004, bulge: 0., grain: 0, knock: 0. }) }
            let (a, b, z0, z1) = (x0 + f + 0.004, x1 - f - 0.004, 0.018, h - f - 0.005);
            let y = if bars { 0.024 } else { -0.012 };
            let m = Mover { name: "Door".into(), at: [a, y, 0.], axis: [0., 0., -1.], slides: false, most: 100. };
            s.moves(m, |s| if bars {
                s.framed("Iron", [a, z0], [b, z1], y, 0.030, 0.045);
                let n = 7;
                for k in 0..n { let x = a + 0.045 + (b - a - 0.09) * (k as f64 + 0.5) / n as f64; s.bar("Iron", &[[x, y + 0.015, z0 + 0.03], [x, y + 0.015, z1 - 0.03]], 0.011, 12) }
                for z in [z0 + (z1 - z0) * 0.34, z0 + (z1 - z0) * 0.68] { s.board("Iron", [a + 0.02, y + 0.001, z - 0.022], [b - 0.02, y + 0.029, z + 0.022]); for k in 0..n { let x = a + 0.045 + (b - a - 0.09) * (k as f64 + 0.5) / n as f64; s.stud("Iron", [x, y + 0.001, z], [0., -1., 0.], 0.008, 0.004) } }
                // Its lock.
                s.soft_box("Iron", [b - 0.17, y - 0.022, 0.92], [b - 0.005, y + 0.05, 1.10], 0.004, 0.003);
                s.front("Steel", [b - 0.115, 0.965], [b - 0.065, 1.055], y - 0.022, 0.003, 0.010, 0.001);
                s.on(turned([b - 0.09, y - 0.0252, 1.022], [90., 0., 0.]), |s| s.plate("Dark", &disc(0.008, 14), 0., 0.0006, 0., 0.));
                s.board("Dark", [b - 0.0935, y - 0.0258, 0.992], [b - 0.0865, y - 0.024, 1.018]);
            } else {
                s.boards("Wood", [a, y, z0], [b, y + 0.042, z1], 0, 5, 0.0035, 0.006);
                for z in [0.32, 1.02, 1.74] { s.board("Wood", [a + 0.03, y + 0.042, z - 0.07], [b - 0.03, y + 0.072, z + 0.07]) }
                let wide = b - a;
                for z in [0.32, 1.74] {
                    // Long straps that end in a leaf.
                    let l = wide * 0.86;
                    let half = [(0., 0.026), (0.62, 0.017), (0.80, 0.013), (0.83, 0.030), (0.90, 0.036), (0.95, 0.024), (1., 0.0015)];
                    let mut o: Vec<[f64; 2]> = half.iter().map(|q| [a - 0.012 + l * q.0, -q.1]).collect();
                    o.extend(half.iter().rev().map(|q| [a - 0.012 + l * q.0, q.1]));
                    s.on(turned([0., y, z], [90., 0., 0.]), |s| s.plate("Iron", &o, 0., 0.006, 0.0015, 0.));
                    for u in [0.07, 0.24, 0.42, 0.60, 0.76, 0.90] { s.stud("Iron", [a - 0.012 + l * u, y - 0.006, z], [0., -1., 0.], 0.010, 0.007) }
                    s.on(at([a - 0.008, y - 0.006, z - 0.04]), |s| s.turned("Iron", &[[0.012, 0.], [0.0135, 0.004], [0.0135, 0.076], [0.012, 0.080]], 14));
                }
                // Rows of nails into the ledge between.
                if s.level() == 0 { for k in 0..10 { let x = a + wide * (k as f64 + 0.5) / 10.; for z in [1.00, 1.04] { s.stud("Iron", [x, y, z], [0., -1., 0.], 0.0065, 0.004) } } }
                let gx = b - 0.10;
                s.on(turned([gx, y, 1.16], [90., 0., 0.]), |s| s.turned("Iron", &[[0.038, 0.], [0.036, 0.004], [0.020, 0.006], [0.012, 0.018], [0., 0.022]], 22));
                let ring: Vec<D3> = (0..18).map(|k| { let q = TAU * k as f64 / 18.; [gx + 0.048 * q.sin(), y - 0.020 - 0.004 * q.cos(), 1.112 + 0.050 * q.cos()] }).collect();
                s.hoop("Iron", &ring, 0.0062, 10);
                s.front("Iron", [gx - 0.034, 0.80], [gx + 0.034, 0.96], y, 0.004, 0.014, 0.001);
                s.on(turned([gx, y - 0.0042, 0.895], [90., 0., 0.]), |s| s.plate("Dark", &disc(0.007, 14), 0., 0.0006, 0., 0.));
                s.board("Dark", [gx - 0.003, y - 0.0048, 0.865], [gx + 0.003, y - 0.003, 0.892]);
            });
        }
        "slide" => {
            let f = 0.075;
            // A heavy frame with a line of light in it.
            for (sx, e) in [(-1., x0), (1., x1)] {
                let (a, b) = if sx < 0. { (e - 0.09, e + f) } else { (e - f, e + 0.09) };
                let o = cut8(b - a, t + 0.05, 0.030);
                s.on(at([(a + b) / 2., t / 2. - 0.025, 0.]), |s| s.plate("Lacquer", &o, 0., h + 0.085, 0.003, 0.003));
                let g = (a + b) / 2. - sx * 0.012;
                s.cut_front("Dark", [g - 0.013, 0.30], [g + 0.013, 1.86], -0.0508, 0.002, 0.006, 0.);
                s.front("Glow", [g - 0.005, 0.32], [g + 0.005, 1.84], -0.0525, 0.002, 0.004, 0.);
            }
            s.cut_front("Lacquer", [x0 - 0.12, h - f], [x1 + 0.12, h + 0.12], -0.062, 0.18, 0.05, 0.004);
            s.cut_front("Dark", [c - 0.22, h - 0.028], [c + 0.22, h + 0.072], -0.064, 0.003, 0.014, 0.001);
            s.front("Screen", [c - 0.205, h - 0.016], [c + 0.205, h + 0.060], -0.0652, 0.002, 0.008, 0.);
            s.board("Steel", [x0, 0.03, -0.004], [x1, t - 0.03, 0.006]);
            // What it is opened with.
            s.cut_front("Panel", [x1 + 0.13, 1.02], [x1 + 0.25, 1.26], -0.038, 0.04, 0.016, 0.003);
            s.front("Screen", [x1 + 0.142, 1.13], [x1 + 0.238, 1.245], -0.0392, 0.002, 0.004, 0.);
            for k in 0..6 { let (i, j) = (k % 3, k / 3); s.front("Rubber", [x1 + 0.146 + 0.031 * i as f64, 1.040 + 0.040 * j as f64], [x1 + 0.170 + 0.031 * i as f64, 1.072 + 0.040 * j as f64], -0.042, 0.004, 0.003, 0.001) }
            for (k, sx) in [-1f64, 1.].into_iter().enumerate() {
                let (a, b) = if sx < 0. { (x0 + f - 0.02, c) } else { (c, x1 - f + 0.02) };
                let m = Mover { name: ["Left", "Right"][k].into(), at: [c, 0.09, 0.], axis: [sx, 0., 0.], slides: true, most: w / 2. - f };
                s.moves(m, |s| {
                    let z1 = h - f + 0.02;
                    s.board("Dark", [a + 0.004, 0.070, 0.008], [b - 0.004, 0.125, z1]);
                    let far = |z: f64| if sx < 0. { (a + 0.02, c - z) } else { (c + z, b - 0.02) };
                    // Plates over it that lock into each other.
                    for (z0, z1, g, mat) in [(0.02, 0.60, 0.010, "Panel"), (0.612, 1.05, 0.010, "Panel"), (1.062, 1.30, 0.010, "Lacquer"), (1.312, 2.02, 0.010, "Panel")] { let (p, q) = far(g); s.cut_front(mat, [p, z0], [q, z1], 0.052, 0.022, 0.028, 0.003) }
                    let (p, q) = far(0.10);
                    s.cut_front("Gloss", [p + 0.05, 1.44], [q - if sx < 0. { 0. } else { 0.05 }, 1.86], 0.050, 0.004, 0.03, 0.002);
                    s.cut_front("Glow", [p + 0.065, 1.456], [q - if sx < 0. { 0.015 } else { 0.065 }, 1.468], 0.0492, 0.002, 0.002, 0.);
                    let (p, q) = far(0.018);
                    s.cut_front("Steel", [if sx < 0. { q - 0.05 } else { p }, 1.10], [if sx < 0. { q } else { p + 0.05 }, 1.26], 0.040, 0.014, 0.008, 0.002);
                });
            }
        }
        glazed => {
            let glazed = glazed == "glazed";
            let j = 0.035;
            for (a, b) in [([x0, 0.], [x0 + j, h]), ([x1 - j, 0.], [x1, h]), ([x0 + j, h - j], [x1 - j, h])] { s.board("Skirt", [a[0], -0.002, a[1]], [b[0], t, b[1]]) }
            // Architraves, stepped as they are planed.
            let e = 0.085;
            for (d0, d1, out) in [(0.004, e, 0.014), (0.018, e - 0.022, 0.021)] {
                s.board("Skirt", [x0 + 0.012 - d1, -out, 0.], [x0 + 0.012 - d0, 0., h - 0.012 + d1]);
                s.board("Skirt", [x1 - 0.012 + d0, -out, 0.], [x1 - 0.012 + d1, 0., h - 0.012 + d1]);
                s.board("Skirt", [x0 + 0.012 - d0, -out, h - 0.012 + d0], [x1 - 0.012 + d0, 0., h - 0.012 + d1]);
            }
            for (a, b) in [([x0 + j, 0.], [x0 + j + 0.014, h - j]), ([x1 - j - 0.014, 0.], [x1 - j, h - j]), ([x0 + j, h - j - 0.014], [x1 - j, h - j])] { s.board("Skirt", [a[0], 0.046, a[1]], [b[0], 0.075, b[1]]) }
            let (a, b, z0, z1) = (x0 + j + 0.003, x1 - j - 0.003, 0.008, h - j - 0.003);
            let m = Mover { name: "Door".into(), at: [a, 0., 0.], axis: [0., 0., -1.], slides: false, most: 100. };
            s.moves(m, |s| {
                let y = 0.002;
                let main = if glazed { "Painted" } else { "Lacquer" };
                if glazed {
                    let r = 0.115;
                    s.framed(main, [a, z0], [b, z1], y, 0.040, r);
                    s.board(main, [a + r, y + 0.0005, 0.86], [b - r, y + 0.0395, 1.02]);
                    let mid = (a + b) / 2.;
                    s.board(main, [mid - 0.05, y + 0.0005, z0 + r], [mid + 0.05, y + 0.0395, 0.86]);
                    fielded(s, main, [a + r, z0 + r], [mid - 0.05, 0.86], y + 0.014, 0.012);
                    fielded(s, main, [mid + 0.05, z0 + r], [b - r, 0.86], y + 0.014, 0.012);
                    s.board("Frosted", [a + r, y + 0.016, 1.02], [b - r, y + 0.021, z1 - r]);
                    for (lo, hi) in [([a + r, 1.02], [b - r, 1.032]), ([a + r, z1 - r - 0.012], [b - r, z1 - r]), ([a + r, 1.032], [a + r + 0.012, z1 - r - 0.012]), ([b - r - 0.012, 1.032], [b - r, z1 - r - 0.012])] { s.board(main, [lo[0], y + 0.006, lo[1]], [hi[0], y + 0.016, hi[1]]) }
                    s.front("Brass", [a + 0.025, 0.030], [b - 0.025, 0.112], y - 0.0035, 0.002, 0.002, 0.0005);
                    for x in [a + 0.045, (a + b) / 2., b - 0.045] { for z in [0.044, 0.098] { s.stud("Brass", [x, y - 0.0035, z], [0., -1., 0.], 0.004, 0.0015) } }
                } else if p.style == "modern" {
                    // Two sunk panels, a bead round each.
                    let r = 0.125;
                    s.framed(main, [a, z0], [b, z1], y, 0.040, r);
                    s.board(main, [a + r, y + 0.0004, 0.90], [b - r, y + 0.0396, 1.02]);
                    for (lo, hi) in [(z0 + r, 0.90), (1.02, z1 - r)] {
                        s.board(main, [a + r, y + 0.012, lo], [b - r, y + 0.028, hi]);
                        for (u, v) in [([a + r, lo], [b - r, lo + 0.011]), ([a + r, hi - 0.011], [b - r, hi]), ([a + r, lo + 0.011], [a + r + 0.011, hi - 0.011]), ([b - r - 0.011, lo + 0.011], [b - r, hi - 0.011])] { s.board(main, [u[0], y + 0.005, u[1]], [v[0], y + 0.013, v[1]]) }
                    }
                } else {
                    s.board(main, [a, y, z0], [b, y + 0.040, z1]);
                    // A slot to look through, and steel where feet push it.
                    let x = b - 0.215;
                    s.front("Steel", [x - 0.012, 1.238], [x + 0.112, 1.832], y, 0.004, 0.016, 0.001);
                    s.front("Gloss", [x, 1.25], [x + 0.10, 1.82], y - 0.004, 0.0015, 0.010, 0.);
                    s.front(if p.style == "worn" { "Iron" } else { "Steel" }, [a + 0.02, z0 + 0.015], [b - 0.02, z0 + 0.215], y, 0.002, 0.004, 0.0005);
                }
                let gx = b - 0.06;
                if glazed {
                    s.front("Brass", [gx - 0.026, 0.90], [gx + 0.026, 1.10], y, 0.003, 0.006, 0.001);
                    s.on(turned([gx, y - 0.003, 1.03], [90., 0., 0.]), |s| s.turned("Brass", &[[0.018, 0.], [0.017, 0.005], [0.009, 0.010], [0.008, 0.026], [0.014, 0.031], [0.0255, 0.040], [0.0275, 0.050], [0.024, 0.060], [0.012, 0.066], [0., 0.067]], 26));
                    s.on(turned([gx, y - 0.0032, 0.945], [90., 0., 0.]), |s| s.plate("Dark", &disc(0.0045, 12), 0., 0.0005, 0., 0.));
                } else {
                    s.on(turned([gx, y, 1.04], [90., 0., 0.]), |s| s.turned("Steel", &[[0.0255, 0.], [0.0255, 0.005], [0.024, 0.0065], [0.010, 0.007], [0.0095, 0.040]], 28));
                    s.limb("Steel", &[[gx, y - 0.036, 1.04], [gx - 0.02, y - 0.048, 1.04], [gx - 0.05, y - 0.050, 1.04], [gx - 0.125, y - 0.050, 1.04]], &[[0.018, 0.018], [0.017, 0.017], [0.012, 0.018], [0.011, 0.018]], 0.95, [0., 0., 1.]);
                    s.on(turned([gx, y, 0.965], [90., 0., 0.]), |s| s.turned("Steel", &[[0.0255, 0.], [0.0255, 0.005], [0.024, 0.0065], [0., 0.0065]], 28));
                    s.on(turned([gx, y - 0.0066, 0.965], [90., 0., 0.]), |s| s.plate("Dark", &rr(0.004, 0.014, 0.002, 3), 0., 0.0004, 0., 0.));
                }
                for z in [0.24, 1.05, 1.86] { s.on(at([a - 0.002, y - 0.005, z]), |s| s.turned(if glazed { "Brass" } else { "Steel" }, &[[0.0058, 0.], [0.0065, 0.002], [0.0065, 0.088], [0.0058, 0.090]], 12)) }
            });
        }
    }
}

/// A window in its hole, in the middle of its piece.
pub fn window(s: &mut Shop, p: &Piece) {
    let made = p.with.first().map_or("casement", String::as_str);
    let c = p.size[0] / 2.;
    let [w, z0, z1] = hole(made);
    let (x0, x1) = (c - w / 2., c + w / 2.);
    let t = THICK;
    let round = |s: &mut Shop, mat: &'static str, f: f64, y0: f64, y1: f64| { s.board(mat, [x0, y0, z0], [x0 + f, y1, z1]); s.board(mat, [x1 - f, y0, z0], [x1, y1, z1]); s.board(mat, [x0 + f, y0, z1 - f], [x1 - f, y1, z1]); s.board(mat, [x0 + f, y0, z0], [x1 - f, y1, z0 + f]) };
    match made {
        "barred" => {
            for k in 0..4 { let x = x0 + w * (k as f64 + 0.5) / 4.; s.bar("Iron", &[[x, 0.13, z0 - 0.02], [x, 0.13, z1 + 0.02]], 0.0125, 12) }
            for z in [z0 + 0.20, z1 - 0.18] { s.board("Iron", [x0 - 0.02, 0.112, z - 0.016], [x1 + 0.02, 0.148, z + 0.016]) }
            s.block("Rock", [x0, 0.02, z0 - 0.01], [x1, t, z0 + 0.018], &Cut { bevel: 0.006, rough: 0.004, bulge: 0., grain: 0, knock: 0. });
        }
        "leaded" => {
            round(s, "Wood", 0.055, 0.0, t);
            s.board("Wood", [c - 0.030, 0.04, z0 + 0.055], [c + 0.030, 0.17, z1 - 0.055]);
            s.block("Wood", [x0 - 0.08, -0.075, z0 - 0.045], [x1 + 0.08, 0.05, z0 + 0.004], &Cut { bevel: 0.006, rough: 0.003, bulge: 0., grain: 0, knock: 0.1 });
            for (k, sx) in [-1f64, 1.].into_iter().enumerate() {
                let (a, b) = if sx < 0. { (x0 + 0.057, c - 0.032) } else { (c + 0.032, x1 - 0.057) };
                let hinge = if sx < 0. { a } else { b };
                let m = Mover { name: format!("Casement{}", k + 1), at: [hinge, 0.07, z0], axis: [0., 0., sx], slides: false, most: 95. };
                s.moves(m, |s| {
                    let (lo, hi) = ([a, z0 + 0.057], [b, z1 - 0.057]);
                    s.framed("Iron", lo, hi, 0.070, 0.020, 0.020);
                    s.board("Glass", [lo[0] + 0.015, 0.0795, lo[1] + 0.015], [hi[0] - 0.015, 0.0825, hi[1] - 0.015]);
                    // Lead in lozenges.
                    let (gw, gh) = (hi[0] - lo[0] - 0.04, hi[1] - lo[1] - 0.04);
                    let (nx, nz) = (3f64, 6f64);
                    let (ux, uz) = (gw / nx, gh / nz);
                    let base = [lo[0] + 0.02, lo[1] + 0.02];
                    for way in [1., -1.] { for i in -(nz as i32)..=(nx as i32 + nz as i32) {
                        // x/ux - way z/uz = i, clipped to the light.
                        let f = |z: f64| (i as f64 + way * z / uz) * ux;
                        let (mut a, mut b) = ([f(0.), 0.], [f(gh), gh]);
                        let clip = |p: [f64; 2], q: [f64; 2]| -> [f64; 2] { let x = p[0].clamp(0., gw); if (q[0] - p[0]).abs() < 1e-9 { return p } let t = (x - p[0]) / (q[0] - p[0]); [x, p[1] + (q[1] - p[1]) * t] };
                        if a[0].max(b[0]) < 1e-6 || a[0].min(b[0]) > gw - 1e-6 { continue }
                        (a, b) = (clip(a, b), clip(b, a));
                        if (a[0] - b[0]).hypot(a[1] - b[1]) < 0.01 { continue }
                        s.limb("Lead", &[[base[0] + a[0], 0.081, base[1] + a[1]], [base[0] + b[0], 0.081, base[1] + b[1]]], &[[0.0075, 0.008]; 2], 0.6, [0., 1., 0.]);
                    } }
                    let e = if sx < 0. { b - 0.012 } else { a + 0.012 };
                    s.bar("Iron", &[[e, 0.068, (z0 + z1) / 2.], [e, 0.050, (z0 + z1) / 2.], [e - sx * -0.030, 0.046, (z0 + z1) / 2. - 0.02], [e - sx * -0.050, 0.050, (z0 + z1) / 2. - 0.055]], 0.0042, 8);
                });
            }
        }
        "slit" => {
            // A thick pane behind a frame bolted on.
            let o = cut8(w + 0.16, z1 - z0 + 0.16, 0.12);
            let i = cut8(w - 0.10, z1 - z0 - 0.10, 0.10);
            s.on(turned([c, -0.045, (z0 + z1) / 2.], [90., 0., 0.]), |s| { s.tube_flat("Lacquer", &o, &i, -(t + 0.02), 0.) });
            let g = cut8(w - 0.09, z1 - z0 - 0.09, 0.10);
            s.on(turned([c, 0.06, (z0 + z1) / 2.], [90., 0., 0.]), |s| s.plate("Glass", &g, -0.02, 0., 0., 0.));
            s.on(turned([c, 0.040, (z0 + z1) / 2.], [90., 0., 0.]), |s| { let q = cut8(w - 0.17, z1 - z0 - 0.17, 0.085); s.tube_flat("Rubber", &i, &q, -0.018, 0.) });
            for k in 0..12 { let a = TAU * (k as f64 + 0.5) / 12.; let (x, z) = ((a.cos() * 9.).clamp(-1., 1.) * (w / 2. + 0.014), (a.sin() * 1.6).clamp(-1., 1.) * ((z1 - z0) / 2. + 0.014)); let (x, z) = if a.cos().abs() > 0.75 { (x, z * 0.62) } else { (a.cos() / 0.72 * (w / 2. - 0.12), z.signum() * ((z1 - z0) / 2. + 0.014)) }; s.on(turned([c + x, -0.045, (z0 + z1) / 2. + z], [90., 0., 0.]), |s| s.turned("Steel", &[[0.0115, 0.], [0.011, 0.0045], [0.006, 0.005], [0.0055, 0.002], [0., 0.002]], 12)) }
        }
        kind => {
            let sash = kind == "sash";
            let f = 0.045;
            round(s, "Skirt", f, 0.02, t);
            let e = 0.080;
            for (d0, d1, out) in [(0., e, 0.014), (0.016, e - 0.020, 0.020)] {
                if !sash && d0 > 0. { continue }
                s.board("Skirt", [x0 - d1, -out, z0], [x0 + 0.010 - d0, 0.02, z1 + d1]);
                s.board("Skirt", [x1 - 0.010 + d0, -out, z0], [x1 + d1, 0.02, z1 + d1]);
                s.board("Skirt", [x0 + 0.010 - d0, -out, z1 - 0.010 + d0], [x1 - 0.010 + d0, 0.02, z1 + d1]);
            }
            s.soft_box("Skirt", [x0 - e - 0.03, -0.085, z0 - 0.028], [x1 + e + 0.03, 0.03, z0 + 0.002], 0.006, 0.008);
            if sash { s.mould("Skirt", x0 - e, x1 + e, z0 - 0.098, &[[0., 0.], [0.010, 0.004], [0.014, 0.060], [0.024, 0.070], [0., 0.0702]]) }
            let pane = |s: &mut Shop, lo: [f64; 2], hi: [f64; 2], y: f64, r: f64, bars: usize| {
                s.framed("Skirt", lo, hi, y, 0.034, r);
                s.board("Glass", [lo[0] + r - 0.004, y + 0.015, lo[1] + r - 0.004], [hi[0] - r + 0.004, y + 0.019, hi[1] - r + 0.004]);
                for k in 1..=bars { let x = lo[0] + r + (hi[0] - lo[0] - 2. * r) * k as f64 / (bars + 1) as f64; s.board("Skirt", [x - 0.010, y + 0.004, lo[1] + r], [x + 0.010, y + 0.030, hi[1] - r]) }
            };
            let (a, b, lo, hi) = (x0 + f, x1 - f, z0 + f, z1 - f);
            if sash {
                let m = (lo + hi) / 2.;
                pane(s, [a, m - 0.018], [b, hi], 0.118, 0.042, 1);
                let mv = Mover { name: "Sash".into(), at: [c, 0.08, lo], axis: [0., 0., 1.], slides: true, most: (hi - lo) * 0.42 };
                s.moves(mv, |s| {
                    pane(s, [a, lo], [b, m + 0.018], 0.080, 0.042, 1);
                    s.on(at([c, 0.080, m + 0.018]), |s| { s.turned("Brass", &[[0.020, 0.], [0.020, 0.004], [0.010, 0.006], [0.009, 0.014], [0., 0.016]], 18); s.board("Brass", [-0.005, -0.004, 0.006], [0.042, 0.008, 0.011]) });
                    for x in [a + 0.20, b - 0.20] { s.bar("Brass", &[[x - 0.035, 0.080, lo + 0.022], [x - 0.032, 0.064, lo + 0.020], [x + 0.032, 0.064, lo + 0.020], [x + 0.035, 0.080, lo + 0.022]], 0.0042, 10) }
                });
            } else {
                let m = c + 0.06;
                s.board("Skirt", [m - 0.022, 0.04, lo], [m + 0.022, 0.14, hi]);
                pane(s, [m + 0.022, lo], [b, hi], 0.070, 0.048, 0);
                let mv = Mover { name: "Casement".into(), at: [a, 0.056, lo], axis: [0., 0., -1.], slides: false, most: 90. };
                s.moves(mv, |s| {
                    pane(s, [a + 0.002, lo + 0.002], [m - 0.024, hi - 0.002], 0.056, 0.052, 0);
                    let (gx, gz) = (m - 0.050, (lo + hi) / 2.);
                    s.front("Steel", [gx - 0.013, gz - 0.034], [gx + 0.013, gz + 0.034], 0.056, 0.006, 0.006, 0.0015);
                    s.limb("Steel", &[[gx, 0.052, gz], [gx, 0.026, gz], [gx, 0.018, gz - 0.02], [gx, 0.018, gz - 0.105]], &[[0.013, 0.013], [0.014, 0.014], [0.018, 0.010], [0.015, 0.009]], 0.9, [0., 1., 0.]);
                });
            }
        }
    }
}

impl Shop {
    /// A flat ring between two outlines of as many points, from `z0` to `z1`, its rims broken.
    pub fn tube_flat(&mut self, mat: &'static str, o: &[[f64; 2]], i: &[[f64; 2]], z0: f64, z1: f64) {
        let e = 0.0035f64.min((z1 - z0) / 3.);
        let toward = |a: &[[f64; 2]], b: &[[f64; 2]], by: f64| -> Vec<[f64; 2]> { a.iter().zip(b).map(|(p, q)| { let d = [q[0] - p[0], q[1] - p[1]]; let l = d[0].hypot(d[1]).max(1e-9); [p[0] + d[0] / l * by, p[1] + d[1] / l * by] }).collect() };
        let line = |a: &[[f64; 2]], z: f64| -> Vec<D3> { a.iter().map(|p| [p[0], p[1], z]).collect() };
        let (oo, ii) = (toward(o, i, e), toward(i, o, e));
        self.tube_of(mat, &[line(o, z0), line(o, z1 - e), line(&oo, z1), line(&ii, z1), line(i, z1 - e), line(i, z0)]);
    }
}

/// What fills the corner outside, where two walls meet.
pub fn corner(s: &mut Shop, p: &Piece) {
    let [_, t, h] = p.size;
    let made = p.with.first().map_or("plaster", String::as_str);
    match made {
        "timber" => { stones(s, t, &[[0., t, 0., 0.42]], 0.42, 0., t, false); s.block("Wood", [0., 0., 0.42], [t, t, h], &Cut { bevel: 0.010, rough: 0.005, bulge: 0., grain: 2, knock: 0. }) }
        "stone" => stones(s, t, &[[0., t, 0., h]], h, 0., t, false),
        "panel" => { let o = cut8(t, t, 0.05); s.on(at([t / 2., t / 2., 0.]), |s| s.plate("Panel", &o, 0., h, 0.002, 0.002)) }
        _ => s.board("Plaster", [0., 0., 0.], [t, t, h]),
    }
}
