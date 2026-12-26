//! Carving in wood: acanthus, scrolls, a shell, cut in relief out of the board they are on. One skin of heights over a plane, with a
//! rim that stands steep and is drawn in under its edge, so a shadow lies all round it: nothing of it is stuck on, and nothing ends in
//! a blade. It looks to -Y from a board at y = 0, its middle at the origin.

use super::loft::{Edge, Skin};
use relay_mesh::math::V3;
use serde::Serialize;
use std::collections::HashMap;
use std::f32::consts::{PI, TAU};

pub const KINDS: &[&str] = &["panel", "crest", "rosette", "drop", "frieze", "leaf", "corner"];

#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Carving {
    pub kind: String,
    /// How broad it is, how far it stands out of the board, and how thick it is behind that, metres.
    pub size: f64,
    pub high: f64,
    pub back: f64,
    pub fine: f64,
}

type P = [f32; 2];

fn sub(a: P, b: P) -> P { [a[0] - b[0], a[1] - b[1]] }
fn dot(a: P, b: P) -> f32 { a[0] * b[0] + a[1] * b[1] }
fn step(a: f32, b: f32, x: f32) -> f32 { let t = ((x - a) / (b - a)).clamp(0., 1.); t * t * (3. - 2. * t) }
fn bell(x: f32, w: f32) -> f32 { (-(x / w) * (x / w)).exp() }

/// A line drawn smoothly through places, close enough that its corners are none.
fn line(p: &[P]) -> Vec<P> {
    super::loft::curve(&p.iter().map(|p| [p[0], p[1], 0.]).collect::<Vec<_>>(), 14).iter().map(|p| [p[0], p[1]]).collect()
}

/// One thing of it. Sizes are shares of its breadth, heights of its relief.
enum Of {
    /// A leaf along a line: half as wide, so many lobes a side, how high at its foot and toward its tip.
    Leaf { way: Vec<P>, wide: f32, lobes: f32, high: P },
    /// A stem or a scroll: half-round between two fine lines, from one half breadth to another.
    Stem { way: Vec<P>, r: P, high: P },
    /// A round one: petals round a boss, or with none a plain bead.
    Round { at: P, r: f32, petals: f32, turn: f32, high: f32 },
}

/// Where on a line a place is nearest: how far along (0 to 1), and how far to its left.
fn near(way: &[P], p: P) -> (f32, f32) {
    let mut best = (f32::MAX, 0., 0.);
    let (mut far, mut all) = (0., 0.);
    for w in way.windows(2) {
        let (d, q) = (sub(w[1], w[0]), sub(p, w[0]));
        let l2 = dot(d, d).max(1e-12);
        let t = (dot(q, d) / l2).clamp(0., 1.);
        let o = [q[0] - d[0] * t, q[1] - d[1] * t];
        let (l, k) = (l2.sqrt(), dot(o, o).sqrt());
        if k < best.0 { best = (k, far + t * l, if d[0] * q[1] - d[1] * q[0] < 0. { -k } else { k }) }
        far += l;
        all = far;
    }
    (best.1 / f32::max(all, 1e-9), best.2)
}

impl Of {
    /// How far inside its outline a place is (below zero: outside), and how high it stands there.
    fn at(&self, p: P) -> (f32, f32) {
        match self {
            Of::Leaf { way, wide, lobes, high } => {
                let (s, t) = near(way, p);
                let side = t.abs();
                // Broadest a little below its middle, drawn to a round tip.
                let w = wide * (1. - s).max(0.).powf(0.55) * (0.42 + 1.05 * s) * 1.16;
                let u = side / w.max(1e-5);
                // Its lobes lie forward, each a round one that hides the foot of the next.
                let f = lobes * (s + 0.02 - 0.16 * u.min(1.4)) + 0.35;
                let f = f - f.floor();
                let g = f.powf(0.78);
                let lobe = (1. - (2. * g - 1.).powi(2)).max(0.).sqrt();
                let edge = 0.56 + 0.44 * lobe;
                let c = (u / edge).min(1.);
                // Up from its foot, over, and rolled forward at its tip.
                let along = high[0] + (high[1] - high[0]) * step(0., 0.7, s) + 0.22 * bell(s - 0.86, 0.09);
                let hollow = 0.10 * bell(u - 0.30, 0.16);
                let round = 0.40 + 0.60 * (1. - c * c * c);
                let flute = 0.17 * lobe * step(0.12, 0.65, u) * (1. - 0.5 * c);
                let toes = 0.035 * (TAU * 3. * g).cos() * step(0.35, 0.9, u);
                let rib = 0.13 * bell(u, 0.085) - 0.12 * bell(u - 0.17, 0.05);
                let vein = -0.07 * bell(g - 0.5, 0.055) * step(0.22, 0.4, u) * (1. - step(0.72, 0.98, c));
                // The hole a gouge is turned in, where two lobes part.
                let eye = -0.34 * bell(f.min(1. - f), 0.075) * bell(u - 0.50, 0.10);
                (w * edge - side, along * (round - hollow + flute + toes + (rib + vein) * (1. - step(0.86, 1., s)) + eye).max(0.16))
            }
            Of::Stem { way, r, high } => {
                let (s, t) = near(way, p);
                let w = r[0] + (r[1] - r[0]) * s;
                let u = (t.abs() / w).min(1.2);
                let c = u.min(1.);
                let d = w - t.abs();
                (d, (high[0] + (high[1] - high[0]) * s) * (0.34 + 0.66 * (1. - c * c).max(0.).sqrt() - 0.16 * bell(u - 0.62, 0.07)).max(0.2))
            }
            Of::Round { at, r, petals, turn, high } => {
                let q = sub(p, *at);
                let l = dot(q, q).sqrt();
                let k = l / r;
                if *petals < 1. { let c = k.min(1.); return (r - l, high * (0.30 + 0.70 * (1. - c * c).max(0.).sqrt())) }
                let a = (q[1].atan2(q[0]) / TAU + 1. + turn) * petals;
                let f = a - a.floor();
                let lobe = (1. - (2. * f - 1.).powi(2)).max(0.).sqrt();
                let edge = 0.74 + 0.26 * lobe;
                let c = (k / edge).min(1.);
                // Cupped petals, and a seeded boss in a ring.
                let cup = 0.34 + 0.40 * step(0.30, 0.78, k) * (1. - step(0.86, 1., c) * 0.75) + 0.20 * lobe * step(0.25, 0.6, k) - 0.10 * bell(f - 0.5, 0.05) * step(0.35, 0.5, k);
                let boss = if k < 0.30 { 0.42 + 0.62 * (1. - (k / 0.30).powi(2)).max(0.).sqrt() } else { 0. };
                (r * edge - l, high * cup.max(boss) - high * 0.26 * bell(k - 0.33, 0.03))
            }
        }
    }

    fn mirrored(&self) -> Of {
        let m = |w: &[P]| w.iter().map(|p| [-p[0], p[1]]).collect::<Vec<P>>();
        match self {
            Of::Leaf { way, wide, lobes, high } => Of::Leaf { way: m(way), wide: *wide, lobes: *lobes, high: *high },
            Of::Stem { way, r, high } => Of::Stem { way: m(way), r: *r, high: *high },
            Of::Round { at, r, petals, turn, high } => Of::Round { at: [-at[0], at[1]], r: *r, petals: *petals, turn: *turn, high: *high },
        }
    }

    fn reach(&self) -> [P; 2] {
        let (w, l): (f32, &[P]) = match self { Of::Leaf { way, wide, .. } => (wide * 1.3, way), Of::Stem { way, r, .. } => (r[0].max(r[1]), way), Of::Round { at, r, .. } => (*r, std::slice::from_ref(at)) };
        [[0, 1].map(|k| l.iter().fold(f32::MAX, |m, p| m.min(p[k])) - w), [0, 1].map(|k| l.iter().fold(f32::MIN, |m, p| m.max(p[k])) + w)]
    }
}

/// A line that winds in on itself: from `at` with `r` about it, `turns` round, to a bead in its eye.
fn volute(at: P, r: f32, from: f32, turns: f32) -> Vec<P> {
    let n = (turns.abs() * 40.) as usize;
    (0..=n).map(|i| { let t = i as f32 / n as f32; let (s, c) = (from + turns * TAU * t).sin_cos(); let r = r * (1. - 0.80 * t); [at[0] + c * r, at[1] + s * r] }).collect()
}

fn drawn(kind: &str) -> Vec<Of> {
    let leaf = |p: &[P], wide: f32, lobes: f32, a: f32, b: f32| Of::Leaf { way: line(p), wide, lobes, high: [a, b] };
    let ball = |x: f32, y: f32, r: f32, high: f32| Of::Round { at: [x, y], r, petals: 0., turn: 0., high };
    let both = |l: Vec<Of>| -> Vec<Of> { let m: Vec<Of> = l.iter().map(Of::mirrored).collect(); l.into_iter().chain(m).collect() };
    match kind {
        // A flower in its heart, on each side a scroll with leaves that grow off it, a leaf up and a leaf down.
        "panel" => {
            let mut scroll = line(&[[0.02, -0.04], [0.10, -0.095], [0.20, -0.09], [0.275, -0.03]]);
            scroll.pop();
            scroll.extend(volute([0.205, 0.015], 0.082, -0.55, 1.45));
            let mut l = both(vec![
                Of::Stem { way: scroll, r: [0.017, 0.010], high: [0.50, 0.62] }, ball(0.207, 0.017, 0.021, 0.78),
                leaf(&[[0.06, -0.075], [0.19, -0.125], [0.33, -0.10], [0.44, -0.01], [0.455, 0.085], [0.40, 0.125]], 0.066, 6., 0.45, 0.88),
                leaf(&[[0.09, -0.09], [0.17, -0.165], [0.27, -0.195], [0.36, -0.175]], 0.042, 4., 0.36, 0.66),
                leaf(&[[0.03, 0.0], [0.085, 0.07], [0.10, 0.145], [0.15, 0.185], [0.205, 0.165]], 0.045, 4., 0.42, 0.78),
            ]);
            l.extend([leaf(&[[0., 0.02], [0., 0.12], [0., 0.235]], 0.060, 4., 0.5, 0.86), leaf(&[[0., -0.05], [0., -0.14], [0., -0.255]], 0.052, 4., 0.5, 0.74), Of::Round { at: [0., -0.01], r: 0.062, petals: 6., turn: 0.25, high: 1. }]);
            l
        }
        // For the top of a thing: flat below, a shell in its middle, a scroll and a leaf falling to each side.
        "crest" => {
            let mut arm = line(&[[0.045, 0.045], [0.12, 0.125], [0.22, 0.13], [0.315, 0.075]]);
            arm.pop();
            arm.extend(volute([0.375, 0.062], 0.060, 2.9, -1.4));
            let mut l = both(vec![
                Of::Stem { way: arm, r: [0.020, 0.011], high: [0.55, 0.60] }, ball(0.374, 0.062, 0.018, 0.74),
                leaf(&[[0.07, 0.10], [0.15, 0.185], [0.25, 0.185], [0.33, 0.135], [0.40, 0.14]], 0.046, 5., 0.42, 0.72),
                leaf(&[[0.02, 0.03], [0.14, 0.038], [0.27, 0.030], [0.33, 0.022]], 0.038, 4., 0.40, 0.55),
                leaf(&[[0.40, 0.022], [0.45, 0.024], [0.495, 0.045]], 0.026, 3., 0.40, 0.55),
            ]);
            for (a, long) in [(62f32, 0.200f32), (46., 0.155)] { for s in [1f32, -1.] {
                let (y, x) = a.to_radians().sin_cos();
                l.push(leaf(&[[s * 0.012, 0.055], [s * x * long * 0.55, 0.05 + y * long * 0.6], [s * x * long * 1.08, 0.05 + y * long]], 0.034, 2.6, 0.5, 0.80 - a * 0.001));
            } }
            l.extend([leaf(&[[0., 0.05], [0., 0.16], [0., 0.285]], 0.046, 4., 0.55, 0.95), Of::Round { at: [0., 0.058], r: 0.050, petals: 5., turn: 0.45, high: 1. }, Of::Stem { way: vec![[-0.42, 0.010], [0.42, 0.010]], r: [0.014, 0.014], high: [0.42, 0.42] }]);
            l
        }
        "rosette" => {
            let mut l: Vec<Of> = (0..8).map(|i| { let (s, c) = ((i as f32 + 0.5) * TAU / 8.).sin_cos(); leaf(&[[c * 0.12, s * 0.12], [c * 0.30, s * 0.30], [c * 0.49, s * 0.49]], 0.115, 2.7, 0.34, 0.60) }).collect();
            l.push(Of::Round { at: [0., 0.], r: 0.335, petals: 8., turn: 0., high: 1. });
            l
        }
        // Husks hung one from another, each smaller than the one above.
        "drop" => {
            let mut l = Vec::new();
            let mut y = 0.86f32;
            for i in 0..4 {
                let k = 0.80f32.powi(i);
                for s in [1f32, -1.] { l.push(leaf(&[[s * 0.05 * k, y], [s * 0.26 * k, y - 0.17 * k], [s * 0.40 * k, y - 0.40 * k]], 0.15 * k, 2.6, 0.45, 0.66)) }
                l.push(leaf(&[[0., y + 0.04 * k], [0., y - 0.24 * k], [0., y - 0.54 * k]], 0.17 * k, 3.4, 0.5, 0.92));
                l.push(ball(0., y + 0.06 * k, 0.075 * k, 0.86));
                y -= 0.58 * k;
            }
            l
        }
        // A stem that waves from end to end, a leaf over each bend.
        "frieze" => {
            const N: i32 = 5;
            let w = 1. / N as f32;
            let mut l = vec![Of::Stem { way: (0..=200).map(|i| { let x = i as f32 / 200. - 0.5; [x * 0.985, 0.034 * (x * N as f32 * PI + if N % 2 == 0 { 0. } else { PI / 2. }).sin()] }).collect(), r: [0.0085, 0.0085], high: [0.5, 0.5] }];
            for i in 0..N {
                let (x, s) = ((i as f32 + 0.5) * w - 0.5, if i % 2 == 0 { 1f32 } else { -1. });
                l.push(leaf(&[[x - w * 0.46, s * 0.012], [x - w * 0.16, s * -0.012], [x + w * 0.16, s * -0.018], [x + w * 0.26, s * 0.006], [x + w * 0.12, s * 0.018]], 0.026, 5., 0.42, 0.9));
                l.push(ball(x + w * 0.40, s * 0.030, 0.0125, 0.8));
            }
            l
        }
        "corner" => {
            let one = |t: bool| -> Vec<Of> {
                let m = |p: &[P]| -> Vec<P> { p.iter().map(|p| if t { [p[1], p[0]] } else { *p }).map(|p| [p[0] - 0.5, p[1] - 0.5]).collect() };
                vec![leaf(&m(&[[0.12, 0.10], [0.38, 0.055], [0.66, 0.09], [0.86, 0.16], [0.95, 0.10]]), 0.085, 6., 0.45, 0.86), leaf(&m(&[[0.16, 0.18], [0.36, 0.24], [0.52, 0.22], [0.58, 0.31]]), 0.065, 4., 0.42, 0.72)]
            };
            let mut l = one(false);
            l.extend(one(true));
            l.extend([leaf(&[[-0.40, -0.40], [-0.22, -0.22], [0.02, 0.02]], 0.085, 4., 0.5, 0.9), Of::Round { at: [-0.385, -0.385], r: 0.105, petals: 6., turn: 0.1, high: 1. }]);
            l
        }
        _ => vec![leaf(&[[0., -0.95], [0.02, -0.35], [-0.02, 0.25], [0., 0.85]], 0.44, 6., 0.40, 0.95)],
    }
}

impl Carving {
    /// How far out it stands when nothing is said.
    pub fn usual(kind: &str, size: f64) -> f64 { size * match kind { "rosette" => 0.20, "drop" | "leaf" => 0.24, "corner" => 0.13, "frieze" => 0.022, _ => 0.095 } }

    pub fn skin(&self) -> Skin {
        let all = drawn(&self.kind);
        let bounds: Vec<[P; 2]> = all.iter().map(Of::reach).collect();
        let (size, high, back) = (self.size as f32, self.high as f32, self.back as f32);
        // Small enough for the least vein, no matter how large it is seen.
        let cell = match self.kind.as_str() { "frieze" => 0.0014, "drop" | "leaf" => 0.0062, "rosette" => 0.0042, _ => 0.0029 } / self.fine as f32;
        // What stands highest at a place; the thing it is deepest in says how far its edge is.
        let read = |p: P| -> (f32, f32) {
            let mut out = (-1f32, 0f32);
            let mut top = -1f32;
            for (o, b) in all.iter().zip(&bounds) {
                if (0..2).any(|k| p[k] < b[0][k] - cell * 2. || p[k] > b[1][k] + cell * 2.) { continue }
                let (d, h) = o.at(p);
                if d >= 0. { if h > top { top = h }; if d > out.0 { out.0 = d } } else if d > out.0 { out = (d, h) }
            }
            if top >= 0. { out.1 = top }
            out
        };
        let lo = [0, 1].map(|k| bounds.iter().fold(f32::MAX, |m, b| m.min(b[0][k])) - cell * 1.5);
        let hi = [0, 1].map(|k| bounds.iter().fold(f32::MIN, |m, b| m.max(b[1][k])) + cell * 1.5);
        let (nx, ny) = (((hi[0] - lo[0]) / cell).ceil() as usize + 1, ((hi[1] - lo[1]) / cell).ceil() as usize + 1);
        let place = |i: usize| [lo[0] + (i % nx) as f32 * cell, lo[1] + (i / nx) as f32 * cell];
        use rayon::prelude::*;
        let mut grid: Vec<(f32, f32)> = (0..nx * ny).into_par_iter().map(|i| read(place(i))).collect();
        // Where one leaf lies over another a gouge leaves a steep side, not a step from square to square.
        for _ in 0..3 {
            let was = grid.clone();
            grid.par_iter_mut().enumerate().filter(|(_, g)| g.0 >= 0.).for_each(|(i, g)| {
                let (mut sum, mut all) = (was[i].1 * 4., 4f32);
                for (o, w) in [(1isize, 2f32), (-1, 2.), (nx as isize, 2.), (-(nx as isize), 2.), (nx as isize + 1, 1.), (nx as isize - 1, 1.), (1 - nx as isize, 1.), (-1 - nx as isize, 1.)] {
                    let Some(q) = was.get((i as isize + o) as usize).filter(|q| q.0 >= 0.) else { continue };
                    sum += q.1 * w;
                    all += w;
                }
                g.1 = sum / all;
            });
        }
        // Points on the squares' corners inside, and on their sides where the outline goes through.
        let mut pts: Vec<V3> = Vec::new();
        let mut known: HashMap<(usize, usize), u32> = HashMap::new();
        let mut tris: Vec<[u32; 3]> = Vec::new();
        let mut rim: Vec<[u32; 2]> = Vec::new();
        let mut point = |a: usize, b: usize| -> u32 {
            let key = (a.min(b), a.max(b));
            if let Some(v) = known.get(&key) { return *v }
            let (p, h) = if a == b { (place(a), grid[a].1) } else {
                let (inside, off) = if grid[a].0 >= 0. { (a, b) } else { (b, a) };
                // Never right at a corner: a side that short is no side.
                let t = (grid[inside].0 / (grid[inside].0 - grid[off].0).max(1e-9)).clamp(0.06, 0.94);
                let (p, q) = (place(inside), place(off));
                ([p[0] + (q[0] - p[0]) * t, p[1] + (q[1] - p[1]) * t], grid[inside].1 + (grid[off].1.min(grid[inside].1) - grid[inside].1) * t)
            };
            pts.push([p[0] * size, -h * high, p[1] * size]);
            known.insert(key, pts.len() as u32 - 1);
            pts.len() as u32 - 1
        };
        for j in 0..ny - 1 { for i in 0..nx - 1 {
            let q = j * nx + i;
            let c = [q, q + 1, q + nx + 1, q + nx];
            if c.iter().all(|k| grid[*k].0 < 0.) { continue }
            for t in if (i + j) % 2 == 0 { [[c[0], c[1], c[2]], [c[0], c[2], c[3]]] } else { [[c[0], c[1], c[3]], [c[1], c[2], c[3]]] } {
                let is = t.map(|k| grid[k].0 >= 0.);
                match is.iter().filter(|x| **x).count() {
                    3 => tris.push(t.map(|k| point(k, k))),
                    0 => {}
                    n => {
                        // Turned so that the one that is unlike the others is the first.
                        let k = (0..3).find(|k| is[*k] == (n == 1)).unwrap_or(0);
                        let [a, b, c] = [t[k], t[(k + 1) % 3], t[(k + 2) % 3]];
                        let (p, q) = (point(a, b), point(a, c));
                        if n == 1 { tris.push([point(a, a), p, q]); rim.push([p, q]) } else { let (b, c) = (point(b, b), point(c, c)); tris.push([p, b, c]); tris.push([p, c, q]); rim.push([q, p]) }
                    }
                }
            }
        } }
        let mut skin = Skin::default();
        let on = |v: &[V3]| -> Vec<P> { v.iter().map(|p| [p[0], p[2]]).collect() };
        skin.laid(&pts, &on(&pts), &tris, Edge::Smooth);
        // Its side: down and in under the edge, then back out where it goes over into the wood it is cut from, and into that.
        let mut push: Vec<P> = vec![[0.; 2]; pts.len()];
        for [a, b] in &rim { let d = sub([pts[*b as usize][0], pts[*b as usize][2]], [pts[*a as usize][0], pts[*a as usize][2]]); let l = dot(d, d).sqrt().max(1e-9); for v in [a, b] { push[*v as usize][0] += d[1] / l; push[*v as usize][1] -= d[0] / l } }
        let rows: [(f32, f32); 5] = [(0., 1.), (-0.10, 0.62), (-0.13, 0.30), (-0.06, 0.06), (0.02, -0.02)];
        let mut at: HashMap<(u32, usize), u32> = HashMap::new();
        let (mut low, mut side): (Vec<V3>, Vec<[u32; 3]>) = Default::default();
        let mut foot = |v: u32, k: usize| *at.entry((v, k)).or_insert_with(|| {
            let (p, n) = (pts[v as usize], push[v as usize]);
            let l = dot(n, n).sqrt().max(1e-6);
            let tall = -p[1];
            let (y, out) = if k == rows.len() { (back, 0.02 * tall) } else { (-tall * rows[k].1, rows[k].0 * tall) };
            low.push([p[0] + n[0] / l * out, y, p[2] + n[1] / l * out]);
            low.len() as u32 - 1
        });
        for [a, b] in &rim { for k in 0..rows.len() { let (p, q, r, s) = (foot(*a, k), foot(*b, k), foot(*a, k + 1), foot(*b, k + 1)); side.push([p, r, s]); side.push([p, s, q]) } }
        // Shut behind, flat on the board or in it.
        let (mut behind, mut from): (Vec<V3>, HashMap<u32, u32>) = Default::default();
        let k = rows.len();
        let ends: HashMap<u32, V3> = rim.iter().flatten().map(|v| (*v, low[at[&(*v, k)] as usize])).collect();
        let shut: Vec<[u32; 3]> = tris.iter().map(|t| { let [a, b, c] = t.map(|v| *from.entry(v).or_insert_with(|| { behind.push(ends.get(&v).copied().unwrap_or([pts[v as usize][0], back, pts[v as usize][2]])); behind.len() as u32 - 1 })); [a, c, b] }).collect();
        skin.laid(&low, &on(&low), &side, Edge::Plain);
        skin.laid(&behind, &on(&behind), &shut, Edge::Plain);
        skin
    }
}
