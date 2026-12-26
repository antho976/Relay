//! What a panel has on it: dials with their numbers, knobs with the scale they are turned over, switches. What is written
//! is put where nothing covers it. All look to -Y from a panel at y = 0, their middle at the origin.

use super::fit::{plate, round, slab, steps, Way};
use super::loft::{Edge, Skin};
use crate::model::text;
use relay_mesh::math::{mul, V3};
use serde::Serialize;
use std::f32::consts::{PI, TAU};

pub const KNOBS: &[&str] = &["fluted", "knurled", "pointer", "wing"];

#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Scale {
    pub from: f64,
    pub to: f64,
    /// Between two that have a number, and how many strokes between those.
    pub every: f64,
    pub minor: u32,
    /// Where the needle or the knob stands.
    pub reads: f64,
    /// Degrees from the first to the last, over the top.
    pub sweep: f64,
}

#[derive(Debug, Clone, PartialEq, Serialize)]
#[serde(rename_all = "lowercase")]
pub enum Gauge {
    Dial { r: f64, deep: f64, scale: Scale, name: String, font: String },
    /// `hour` 0 to 12, with its minutes as a share of the next.
    Clock { r: f64, deep: f64, hour: f64, roman: bool, name: String, font: String },
    Knob { r: f64, high: f64, kind: String, scale: Option<Scale>, name: String, font: String },
    Switch { r: f64, up: bool, name: String, font: String },
    Plate { wide: f64, tall: f64, size: f64, lines: Vec<String>, head: String, font: String },
}

/// How large the rivets of a plate with writing on it are.
pub fn rivet_of(wide: f32, tall: f32) -> f32 { (wide * 0.022).min(tall * 0.1).clamp(0.0007, 0.004) }

/// So much over what it is printed on, metres.
const INK: f32 = 0.00012;

/// Printed: a line of text about `at`, no wider than `most`.
#[allow(clippy::too_many_arguments)]
fn print(m: &mut Skin, w: &Way, at: [f32; 2], h: f32, what: &str, size: f32, most: f32, font: &str) {
    if what.trim().is_empty() { return }
    let Ok(mut l) = text::text(what, f64::from(size), font, 1., 0.5, 0.11) else { return };
    let wide = |l: &[text::Letter]| l.iter().flat_map(|x| &x.0).fold((f64::MAX, f64::MIN), |(a, b), p| (a.min(p[0]), b.max(p[0])));
    let (a, b) = wide(&l);
    if b - a > f64::from(most) { if let Ok(x) = text::text(what, f64::from(size) * f64::from(most) / (b - a), font, 1., 0.5, 0.11) { l = x } }
    let (a, b) = wide(&l);
    let tall = l.iter().flat_map(|x| &x.0).fold((f64::MAX, f64::MIN), |(a, b), p| (a.min(p[1]), b.max(p[1])));
    let mid = [(a + b) / 2., (tall.0 + tall.1) / 2.];
    for (rim, holes) in &l {
        let to = |p: &[f64; 2]| [at[0] + (p[0] - mid[0]) as f32, at[1] + (p[1] - mid[1]) as f32];
        let pts: Vec<[f32; 2]> = rim.iter().chain(holes.iter().flatten()).map(to).collect();
        let (mut starts, mut n) = (Vec::new(), rim.len());
        for x in holes { starts.push(n); n += x.len() }
        flat(m, w, &pts, &starts, h);
    }
}

fn flat(m: &mut Skin, w: &Way, pts: &[[f32; 2]], holes: &[usize], h: f32) {
    let up = relay_mesh::math::cross(w.x, w.y);
    let tris = relay_mesh::tri::polygon(&pts.iter().map(|p| [f64::from(p[0]), f64::from(p[1])]).collect::<Vec<_>>(), holes);
    m.flat(&pts.iter().map(|p| w.put(*p, h)).collect::<Vec<_>>(), pts, &tris, up, false);
}

/// How a number is written: with no more behind the point than its step has.
fn said(v: f64, every: f64) -> String {
    let n = (0..4).find(|n| { let k = 10f64.powi(*n); ((every * k).round() - every * k).abs() < 1e-6 }).unwrap_or(3) as usize;
    let s = format!("{v:.n$}");
    if s.trim_start_matches('-').chars().all(|c| c == '0' || c == '.') { s.trim_start_matches('-').into() } else { s }
}

impl Scale {
    pub fn many(&self) -> usize { ((self.to - self.from) / self.every).round().max(1.) as usize }

    /// Where a number stands: the angle from the right, over the top.
    fn at(&self, v: f64) -> f32 { let k = ((v - self.from) / (self.to - self.from)).clamp(-0.02, 1.02); ((90. + self.sweep / 2. - self.sweep * k) as f32).to_radians() }

    /// Its strokes between two radii, and its numbers outside or inside of them.
    #[allow(clippy::too_many_arguments)]
    fn print(&self, m: &mut Skin, w: &Way, h: f32, r0: f32, r1: f32, num: f32, size: f32, font: &str) {
        let n = self.many();
        let all = n * self.minor.max(1) as usize;
        for i in 0..=all {
            let great = i.is_multiple_of(self.minor.max(1) as usize);
            let half = self.minor.is_multiple_of(2) && self.minor > 2 && i.is_multiple_of(self.minor as usize / 2);
            let a = self.at(self.from + (self.to - self.from) * i as f64 / all as f64);
            let (s, c) = a.sin_cos();
            let from = if great { r0 } else if half { r0 + (r1 - r0) * 0.28 } else { r0 + (r1 - r0) * 0.45 };
            let t = (r1 - r0) * if great { 0.095 } else { 0.05 };
            let p = |r: f32, k: f32| [c * r - s * k, s * r + c * k];
            flat(m, w, &[p(from, -t), p(r1, -t), p(r1, t), p(from, t)], &[], h);
        }
        // Every one of them, or every second, as there is room.
        let gap = (self.sweep.to_radians() as f32 * num / n as f32).max(1e-6);
        let long = (0..=n).map(|i| said(self.from + self.every * i as f64, self.every).len()).max().unwrap_or(1) as f32 * size * 0.78;
        let skip = [1usize, 2, 5, 10, 20, 50].into_iter().find(|k| gap * *k as f32 > long.min(size * 2.2) * 1.12).unwrap_or(100);
        for i in (0..=n).step_by(skip) {
            let v = self.from + self.every * i as f64;
            let (s, c) = self.at(v).sin_cos();
            print(m, w, [c * num, s * num], h, &said(v, self.every), size, size * 4., font);
        }
    }
}

/// The side of a knob, one ring of it: `cut` of its radius taken out `n` times round.
fn fluted(w: &Way, r: f32, h: f32, n: usize, cut: f32, sharp: bool) -> Vec<V3> {
    let each = if sharp { 4 } else { 10 };
    let all = n * each;
    (0..all).map(|i| {
        let t = (i % each) as f32 / each as f32;
        let k = if sharp { 1. - cut * (2. * (t - 0.5).abs()) } else { 1. - cut * (1. - (2. * t - 1.).powi(2)).max(0.).powf(0.8) };
        let (s, c) = (i as f32 / all as f32 * TAU).sin_cos();
        w.put([c * r * k, s * r * k], h)
    }).collect()
}

impl Gauge {
    pub fn mats(&self) -> &'static [&'static str] {
        match self { Gauge::Dial { .. } => &["Case", "Face", "Ink", "Needle", "Glass"], Gauge::Clock { .. } => &["Brass", "Face", "Ink", "Needle", "Glass"], Gauge::Knob { .. } => &["Knob", "White"], Gauge::Switch { name, .. } => if name.is_empty() { &["Steel"] } else { &["Steel", "White"] }, Gauge::Plate { .. } => &["Brass", "Ink"] }
    }

    pub fn parts(&self) -> Vec<Skin> {
        let w = Way::WALL;
        let up: V3 = [0., -1., 0.];
        let x: V3 = [1., 0., 0.];
        match self {
            Gauge::Dial { r, deep, scale, name, font } => {
                let (r, d) = (*r as f32, *deep as f32);
                let (mut case, mut face, mut ink, mut needle, mut glass): (Skin, Skin, Skin, Skin, Skin) = Default::default();
                let n = steps(r).max(72);
                let inner = r * 0.90;
                // A flange on the panel, a wall, a rolled lip that comes in over the glass and down to the face.
                case.turned([0.; 3], up, x, &[[r * 1.12, 0.], [r * 1.12, d * 0.14], [r * 1.10, d * 0.20], [r * 1.035, d * 0.22], [r * 1.01, d * 0.28], [r, d * 0.80], [r * 0.985, d * 0.93], [r * 0.955, d], [r * 0.925, d * 0.97], [inner, d * 0.86], [inner, d * 0.12]].map(|p| [p[0], p[1]]), n, 1., Edge::Plain);
                for i in 0..3 { let a = PI / 2. + i as f32 * TAU / 3. + PI / 3.; super::fit::head(&mut case, w.put([a.cos() * r * 1.068, a.sin() * r * 1.068], d * 0.2), up, [a.sin(), 0., a.cos()], r * 0.022, "slot") }
                let f = d * 0.30;
                plate(&mut face, &Way { at: mul(up, f - d * 0.1), ..w }, &round([0., 0.], inner * 1.004, n), &[], d * 0.1, r * 0.001, |_| 0.);
                scale.print(&mut ink, &w, f + INK, r * 0.72, r * 0.85, r * 0.57, r * 0.125, font);
                // Its name in the gap below, or under the hub where the scale goes all the way round.
                let (low, most) = if scale.sweep > 290. { (0.26, 0.62) } else { (0.63, 0.80) };
                print(&mut ink, &w, [0., -r * low], f + INK, name, r * 0.092, r * most, font);
                // The needle: long to its point, short behind, on a hub.
                let a = scale.at(scale.reads);
                let own = Way { at: mul(up, f + d * 0.17), x: [a.cos(), 0., a.sin()], y: [-a.sin(), 0., a.cos()] };
                plate(&mut needle, &own, &[[-r * 0.20, -r * 0.026], [r * 0.02, -r * 0.019], [r * 0.66, -r * 0.008], [r * 0.79, 0.], [r * 0.66, r * 0.008], [r * 0.02, r * 0.019], [-r * 0.20, r * 0.026]], &[], (d * 0.03).max(0.0003), 0.0001, |_| 0.);
                needle.turned(mul(up, f), up, x, &[[r * 0.075, 0.], [r * 0.075, d * 0.22], [r * 0.055, d * 0.30], [0., d * 0.32]], 32, 1., Edge::Plain);
                // A pane a little domed, seen from both sides.
                let g = d * 0.82;
                let t = (r * 0.02).clamp(0.0006, 0.003);
                let dome = |k: f32| (1. - k * k) * r * 0.13;
                let ks = [0f32, 0.12, 0.25, 0.37, 0.5, 0.6, 0.7, 0.78, 0.86, 0.93, 1.];
                let mut line: Vec<[f32; 2]> = ks.iter().map(|k| [k * inner * 1.004, g - t + dome(*k)]).collect();
                line.extend(ks.iter().rev().map(|k| [k * inner * 1.004, g + dome(*k)]));
                glass.turned([0.; 3], up, x, &line, n, 1., Edge::Plain);
                vec![case, face, ink, needle, glass]
            }
            Gauge::Clock { r, deep, hour, roman, name, font } => {
                let (r, d) = (*r as f32, *deep as f32);
                let (mut case, mut face, mut ink, mut needle, mut glass): (Skin, Skin, Skin, Skin, Skin) = Default::default();
                let n = steps(r).max(96);
                // A bezel cast with a bead, a hollow and a round lip, that comes down inside to the dial.
                let inner = r * 0.86;
                let hollow = (0..=8).map(|i| { let a = PI / 2. * i as f32 / 8.; [r * (0.995 - 0.060 * a.sin()), d * (0.50 + 0.36 * (1. - a.cos()))] });
                let l: Vec<[f32; 2]> = [[r * 1.04, -d * 0.1], [r * 1.04, d * 0.14], [r * 1.035, d * 0.24], [r * 1.018, d * 0.30], [r * 1.005, d * 0.32], [r * 1.005, d * 0.40], [r * 0.995, d * 0.50]].into_iter().chain(hollow)
                    .chain((0..=8).map(|i| { let a = PI * i as f32 / 8.; [r * (0.910 + 0.022 * a.cos()), d * (0.88 + 0.12 * a.sin())] })).chain([[inner, d * 0.70], [inner, d * 0.05]]).collect();
                case.turned([0.; 3], up, x, &l, n, 1., Edge::Plain);
                // A dial with a sunk middle, and a ring for the hours that lies on it, a fine edge at both its sides.
                let f = d * 0.16;
                face.turned([0.; 3], up, x, &[[inner * 1.004, f - d * 0.12], [inner * 1.004, f], [r * 0.500, f], [r * 0.492, f - r * 0.004], [0., f - r * 0.004]], n, 1., Edge::Plain);
                let hoop = |m: &mut Skin, a: f32, b: f32| for i in 0..n { let (s0, c0) = (i as f32 / n as f32 * TAU).sin_cos(); let (s1, c1) = ((i + 1) as f32 / n as f32 * TAU).sin_cos(); flat(m, &w, &[[c0 * a, s0 * a], [c0 * b, s0 * b], [c1 * b, s1 * b], [c1 * a, s1 * a]], &[], f + INK) };
                for (a, b) in [(0.505, 0.512), (0.752, 0.757), (0.800, 0.805), (0.520, 0.523)] { hoop(&mut ink, r * a, r * b) }
                for i in 0..60 {
                    let (s, c) = (PI / 2. - i as f32 * TAU / 60.).sin_cos();
                    let (a, t) = if i % 5 == 0 { (0.752, 0.0085) } else { (0.757, 0.0032) };
                    let p = |k: f32, t: f32| [(c * k - s * t) * r, (s * k + c * t) * r];
                    flat(&mut ink, &w, &[p(a, -t), p(0.803, -t), p(0.803, t), p(a, t)], &[], f + INK);
                }
                // Its numbers stand round it with their feet to the middle, as they do on a dial of its kind; plain ones stand upright.
                const ROMAN: [&str; 12] = ["XII", "I", "II", "III", "IIII", "V", "VI", "VII", "VIII", "IX", "X", "XI"];
                for i in 0..12 {
                    let a = PI / 2. - i as f32 * TAU / 12.;
                    let (s, c) = a.sin_cos();
                    if *roman {
                        let own = Way { at: [c * r * 0.632, 0., s * r * 0.632], x: [s, 0., -c], y: [c, 0., s] };
                        print(&mut ink, &own, [0., 0.], f + INK, ROMAN[i], r * 0.150, r * 0.27, font);
                    } else { print(&mut ink, &w, [c * r * 0.632, s * r * 0.632], f + INK, &if i == 0 { 12 } else { i }.to_string(), r * 0.150, r * 0.3, font) }
                }
                print(&mut ink, &w, [0., r * 0.25], f - r * 0.004 + INK, name, r * 0.060, r * 0.56, font);
                // The hands: a spade each, the hour's the shorter and broader, blued, one over the other on a post with a brass cap.
                let hand = |m: &mut Skin, turn: f32, long: f32, broad: f32, high: f32| {
                    let a = PI / 2. - turn * TAU;
                    let own = Way { at: mul(up, high), x: [a.sin(), 0., -a.cos()], y: [a.cos(), 0., a.sin()] };
                    let (l, b) = (r * long, r * broad);
                    let right = [[b * 0.32, -r * 0.030], [b * 0.28, l * 0.10], [b * 0.22, l * 0.56], [b * 0.34, l * 0.585], [b * 0.24, l * 0.61], [b * 0.62, l * 0.645], [b * 0.96, l * 0.690], [b, l * 0.725], [b * 0.84, l * 0.765], [b * 0.46, l * 0.81], [b * 0.20, l * 0.86], [b * 0.10, l * 0.94], [b * 0.03, l]];
                    let outline: Vec<[f32; 2]> = right.iter().copied().chain(right.iter().rev().map(|p| [-p[0], p[1]])).collect();
                    let t = (r * 0.009).max(0.0003);
                    plate(m, &own, &outline, &[], t, t * 0.3, |_| 0.);
                    plate(m, &own, &round([0., 0.], b.max(r * 0.045) * 0.95, 32), &[], t * 1.2, t * 0.3, |_| 0.);
                };
                let turn = (*hour as f32 / 12.).rem_euclid(1.);
                hand(&mut needle, turn, 0.50, 0.050, f + d * 0.13);
                hand(&mut needle, (*hour as f32).rem_euclid(1.), 0.74, 0.036, f + d * 0.25);
                case.turned(mul(up, f), up, x, &[[r * 0.022, 0.], [r * 0.022, d * 0.33], [r * 0.034, d * 0.335], [r * 0.033, d * 0.38], [r * 0.022, d * 0.42], [0., d * 0.43]], 32, 1., Edge::Plain);
                // Two holes to wind it by, each in a brass eye.
                for s in [-1f32, 1.] { let at = w.put([s * r * 0.24, -r * 0.20], f - r * 0.004); case.turned(at, up, x, &[[r * 0.040, -r * 0.001], [r * 0.040, r * 0.022], [r * 0.033, r * 0.026], [r * 0.026, r * 0.021], [r * 0.026, -r * 0.002]], 32, 1., Edge::Plain); ink.turned(at, up, x, &[[r * 0.027, INK], [0., INK]], 24, 1., Edge::Plain) }
                // The pane, domed, well over the hands.
                let (g, t) = (d * 0.80, (r * 0.014).clamp(0.0006, 0.003));
                let dome = |k: f32| (1. - k * k) * r * 0.13;
                let ks: Vec<f32> = (0..=14).map(|i| (i as f32 / 14.).powf(0.8)).collect();
                let line: Vec<[f32; 2]> = ks.iter().map(|k| [k * inner * 1.004, g - t + dome(*k)]).chain(ks.iter().rev().map(|k| [k * inner * 1.004, g + dome(*k)])).collect();
                glass.turned([0.; 3], up, x, &line, n, 1., Edge::Plain);
                vec![case, face, ink, needle, glass]
            }
            Gauge::Knob { r, high, kind, scale, name, font } => {
                let (r, h) = (*r as f32, *high as f32);
                let (mut knob, mut mark): (Skin, Skin) = Default::default();
                let a = scale.as_ref().map_or(PI / 2., |s| s.at(s.reads));
                let own = Way { at: [0.; 3], x: [a.sin(), 0., -a.cos()], y: [a.cos(), 0., a.sin()] };
                let sides = steps(r).max(64);
                let foot = h * 0.16;
                knob.touched(0.55);
                match kind.as_str() {
                    "pointer" | "wing" => {
                        // A round foot with a bar over it, one end of it drawn to a point.
                        // A skirt goes out under that, down on the panel, and carries the line one reads: a scale read against the bar's
                        // top is another number from every side.
                        // One piece with the foot: a thin ring by itself would be taken into the panel's own pictures.
                        let foot: Vec<[f32; 2]> = if kind == "pointer" { vec![[r * 1.22, 0.0003], [r * 1.22, h * 0.05], [r * 1.18, h * 0.09], [r, h * 0.12]] } else { vec![[r, 0.0003]] };
                        knob.turned([0.; 3], up, x, &foot.into_iter().chain([[r, h * 0.30], [r * 0.96, h * 0.38], [r * 0.4, h * 0.42]]).collect::<Vec<_>>(), sides, 1., Edge::Plain);
                        let (b, tip) = (r * if kind == "wing" { 0.27 } else { 0.34 }, r * if kind == "wing" { 1.02 } else { 1.0 });
                        let mut l: Vec<[f32; 2]> = (0..=14).map(|i| { let t = PI + PI * i as f32 / 14.; [b * t.cos(), -(r * 0.80 - b) + b * t.sin()] }).collect();
                        l.extend(if kind == "wing" { (0..=14).map(|i| { let t = PI * i as f32 / 14.; [b * t.cos(), r * 0.80 - b + b * t.sin()] }).collect::<Vec<_>>() } else { vec![[b, r * 0.4], [r * 0.08, tip], [-r * 0.08, tip], [-b, r * 0.4]] });
                        plate(&mut knob, &own, &l, &[], h, (r * 0.09).min(h * 0.2), |_| 0.);
                    }
                    _ => {
                        let sharp = kind == "knurled";
                        let n = if sharp { ((TAU * r / 0.0013) as usize).clamp(24, 90) } else { ((TAU * r / 0.0065).round() as usize).clamp(8, 24) };
                        let cut = if sharp { (0.0006 / r).min(0.08) } else { 0.085 };
                        knob.turned([0.; 3], up, x, &[[r * 1.16, 0.0003], [r * 1.16, foot * 0.7], [r * 1.12, foot], [r * 0.98, foot * 1.12]], sides, 1., Edge::Plain);
                        let ring = |k: f32, y: f32| fluted(&own, r * k, y, n, cut, sharp);
                        let rings = [ring(0.98, foot * 0.9), ring(1.0, foot * 1.2), ring(0.955, h * 0.93), ring(0.93, h * 0.975)];
                        knob.rings(&rings, true, false, Edge::Plain);
                        // Its top is round, dished a little, with the flutes run out under it.
                        let last = fluted(&own, r * 0.865, h, n, 0., false);
                        let one = if sharp { (0..n * 4).map(|i| { let (s, c) = (i as f32 / (n * 4) as f32 * TAU).sin_cos(); own.put([c * r * 0.865, s * r * 0.865], h) }).collect() } else { last };
                        knob.rings(&[rings[3].clone(), one], true, false, Edge::Plain);
                        let top = |k: f32, y: f32| -> Vec<V3> { (0..sides).map(|i| { let (s, c) = (i as f32 / sides as f32 * TAU).sin_cos(); own.put([c * r * k, s * r * k], y) }).collect() };
                        let dish = [top(0.866, h), top(0.80, h), top(0.75, h * 0.968), top(0.70, h * 0.955)];
                        knob.rings(&dish, true, false, Edge::Plain);
                        knob.cap(&dish[3], up, Edge::Plain);
                    }
                }
                // The white line one reads it by, over its top and down its side.
                let t = (r * 0.045).max(0.0004);
                let top = if matches!(kind.as_str(), "pointer" | "wing") { h + INK } else { h * 0.955 + INK };
                let (y0, y1) = match kind.as_str() { "pointer" => (r * 0.30, r * 0.92), "wing" => (r * 0.20, r * 0.86), _ => (r * 0.24, r * 0.68) };
                flat(&mut mark, &own, &slab(t * 2., y1 - y0, t * 0.8).iter().map(|p| [p[0], p[1] + (y0 + y1) / 2.]).collect::<Vec<_>>(), &[], top);
                if !matches!(kind.as_str(), "pointer" | "wing") {
                    flat(&mut mark, &own, &[[-t, r * 1.02], [t, r * 1.02], [t, r * 1.145], [-t, r * 1.145]], &[], foot * 1.02 + INK);
                }
                if kind == "pointer" { flat(&mut mark, &own, &[[-t, r * 1.02], [t, r * 1.02], [t, r * 1.175], [-t, r * 1.175]], &[], h * 0.12 + INK) }
                // Its scale and its name on the panel, clear of all of it.
                let out = r * match kind.as_str() { "pointer" => 1.30, "wing" => 1.12, _ => 1.24 };
                let size = (r * 0.26).max(0.0021);
                let mut low = out;
                if let Some(s) = scale {
                    let r1 = out + r * 0.24;
                    // The long strokes reach out to their numbers.
                    s.print(&mut mark, &w, INK, r1, out, r1 + size * 0.95, size, font);
                    let end = s.at(s.from).sin().min(0.);
                    low = (r1 + size * 1.5) * end.abs().max(0.72);
                }
                // One looks down on a panel, and there a knob stands before what is under it: over it, or as far below as it hides.
                let at = if scale.is_none() { out + size } else { -(low.max(out + h * 0.36) + size) };
                print(&mut mark, &w, [0., at], INK, name, size * 1.06, r * 4.2, font);
                vec![knob, mark]
            }
            Gauge::Switch { r, up: on, name, font } => {
                let r = *r as f32;
                let (mut m, mut ink): (Skin, Skin) = Default::default();
                // A washer, a nut, a collar, and the lever in it.
                m.turned([0.; 3], up, x, &[[r * 1.5, 0.], [r * 1.5, r * 0.12], [r * 1.42, r * 0.18], [r * 0.7, r * 0.18]], 48, 1., Edge::Plain);
                plate(&mut m, &Way { at: mul(up, r * 0.18), ..w }, &round([0., 0.], r * 1.22, 6), &[], r * 0.55, r * 0.10, |_| 0.);
                m.turned(mul(up, r * 0.6), up, x, &[[r * 0.72, 0.], [r * 0.72, r * 0.62], [r * 0.64, r * 0.74], [r * 0.46, r * 0.74], [r * 0.40, r * 0.55], [0., r * 0.5]], 36, 1., Edge::Plain);
                m.touched(0.8);
                let t = 22f32.to_radians() * if *on { 1. } else { -1. };
                let way = [0., -t.cos(), t.sin()];
                m.turned(mul(up, r * 0.95), way, x, &[[r * 0.26, 0.], [r * 0.26, r * 0.5], [r * 0.40, r * 2.3], [r * 0.40, r * 2.55], [r * 0.28, r * 2.78], [0., r * 2.86]], 28, 1., Edge::Smooth);
                // Over it: one looks down on a panel, and there the lever stands before what is under it.
                print(&mut ink, &w, [0., r * 2.5], INK, name, (r * 0.62).max(0.0021), r * 5.2, font);
                vec![m, ink]
            }
            Gauge::Plate { wide, tall, size, lines, head, font } => {
                let (wide, tall, size) = (*wide as f32, *tall as f32, *size as f32);
                let (mut m, mut ink): (Skin, Skin) = Default::default();
                let t = (tall * 0.06).clamp(0.0006, 0.002);
                plate(&mut m, &w, &slab(wide, tall, tall * 0.12), &[], t, t * 0.35, |_| 0.);
                let r = rivet_of(wide, tall);
                for s in [-1f32, 1.] { super::fit::head(&mut m, w.put([s * (wide / 2. - r * 2.4), 0.], t), up, [0.8, 0., 0.6], r, head) }
                // A line printed along its edge, broken by nothing, and what it says between its two rivets.
                let (rim, line) = (tall * 0.075, (tall * 0.018).max(0.00022));
                let ring = |d: f32| slab(wide - 2. * d, tall - 2. * d, tall * 0.12 - d * 0.6);
                let (a, b) = (ring(rim), ring(rim + line));
                let n = a.len().min(b.len());
                for i in 0..n { let j = (i + 1) % n; flat(&mut ink, &w, &[a[i], a[j], b[j], b[i]], &[], t + INK) }
                let step = size * 1.62;
                for (i, l) in lines.iter().enumerate() { print(&mut ink, &w, [0., ((lines.len() - 1) as f32 / 2. - i as f32) * step], t + INK, l, size, wide - r * 8.4, font) }
                vec![m, ink]
            }
        }
    }
}
