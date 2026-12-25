//! Swords and knives, and the scabbards they stand in. A sword's origin is where its blade leaves the guard: point
//! up +Z, its flats to -Y and +Y, its grip below.

use super::join;
use super::loft::{curve, even, Edge, Skin};
use relay_mesh::math::{add, cross, len, lerp, mul, sub, unit, V3};
use serde::Serialize;
use std::f32::consts::{PI, TAU};

/// What a blade is cut across.
pub const SECTIONS: &[&str] = &["diamond", "fuller", "hollow", "lens", "single"];
pub const GUARDS: &[&str] = &["cross", "flared", "ring", "disc", "none"];
pub const WRAPS: &[&str] = &["wire", "leather", "cord", "wood"];
pub const POMMELS: &[&str] = &["wheel", "pear", "ball", "disc", "lobed", "cap"];
pub const HANGS: &[&str] = &["hanger", "frog", "none"];

/// A sword, all in metres.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Sword {
    pub long: f64,
    pub wide: f64,
    pub thick: f64,
    pub section: String,
    /// How much of its breadth it still has where its point begins, and how long that point is.
    pub taper: f64,
    pub point: f64,
    /// How far down the blade its fuller runs, 0 to 1.
    pub fuller: f64,
    /// How far its point stands to the side of its line.
    pub curve: f64,
    /// How broad the ground edge is.
    pub ground: f64,
    pub guard: String,
    /// How far across the guard goes, and how far its ends lean to the blade.
    pub across: f64,
    pub lean: f64,
    pub grip: f64,
    pub wrap: String,
    pub pommel: String,
    /// The pommel's radius.
    pub knob: f64,
}

/// The names `sword()` knows and what they are.
pub const KINDS: &[(&str, &[&str])] = &[("arming", &["sword", "knight"]), ("longsword", &["bastard"]), ("greatsword", &["zweihander", "claymore"]), ("falchion", &["cleaver"]), ("sabre", &["saber", "cutlass"]), ("rapier", &["smallsword"]), ("dagger", &["knife", "dirk"]), ("seax", &["machete"])];

pub fn kind(name: &str) -> Option<Sword> {
    let n = KINDS.iter().find(|k| k.0 == name || k.1.contains(&name))?.0;
    let s = |long, wide, thick, section: &str, taper, point, fuller, curve, guard: &str, across, lean, grip, wrap: &str, pommel: &str, knob| Sword {
        long, wide, thick, section: section.into(), taper, point, fuller, curve, ground: 0.0042, guard: guard.into(), across, lean, grip, wrap: wrap.into(), pommel: pommel.into(), knob,
    };
    Some(match n {
        "arming" => s(0.78, 0.052, 0.0056, "fuller", 0.62, 0.085, 0.62, 0., "cross", 0.185, 0.008, 0.098, "leather", "wheel", 0.0265),
        "longsword" => s(0.92, 0.05, 0.0062, "diamond", 0.52, 0.10, 0., 0., "flared", 0.225, 0.012, 0.205, "wire", "pear", 0.022),
        "greatsword" => s(1.18, 0.056, 0.0068, "fuller", 0.62, 0.11, 0.34, 0., "ring", 0.33, 0.02, 0.33, "leather", "pear", 0.026),
        "falchion" => s(0.70, 0.058, 0.0054, "single", 1.22, 0.13, 0.7, 0.03, "cross", 0.165, 0.01, 0.10, "leather", "wheel", 0.025),
        "sabre" => s(0.82, 0.034, 0.0064, "single", 0.8, 0.13, 0.78, 0.085, "flared", 0.14, 0.004, 0.11, "wire", "cap", 0.02),
        "rapier" => s(1.02, 0.023, 0.0056, "diamond", 0.42, 0.07, 0., 0., "ring", 0.21, 0.004, 0.088, "wire", "ball", 0.0205),
        "dagger" => s(0.30, 0.034, 0.0062, "hollow", 0.5, 0.06, 0., 0., "cross", 0.105, 0.006, 0.092, "wire", "disc", 0.021),
        _ => s(0.42, 0.040, 0.0052, "single", 0.98, 0.10, 0.5, 0., "none", 0.05, 0., 0.11, "wood", "cap", 0.017),
    })
}

fn ease(x: f32) -> f32 { let x = x.clamp(0., 1.); x * x * (3. - 2. * x) }

impl Sword {
    fn single(&self) -> bool { self.section == "single" }

    /// Half its breadth to each side at a place along it: to the back and to the edge.
    fn half(&self, z: f32) -> [f32; 2] {
        let (long, w, point) = (self.long as f32, self.wide as f32 / 2., self.point as f32);
        let k = (z / (long - point)).clamp(0., 1.);
        let taper = self.taper as f32;
        let body = w * (1. + (taper - 1.) * if taper > 1. { k * k * k } else { k.powf(1.25) });
        let u = ((z - (long - point)) / point).clamp(0., 1.);
        if self.single() {
            // Its back runs on and is clipped; its edge sweeps up to it.
            [body * (1. - 0.42 * u.powf(1.3)), body * (1.58 * (1. - u.powf(2.2)) - 0.58)]
        } else {
            // Two bows that meet in the point, not a round end.
            let bow = (1. - u.powf(1.85)).max(0.);
            [body * bow, body * bow]
        }
    }

    fn thick_at(&self, z: f32) -> f32 {
        let k = (z / self.long as f32).clamp(0., 1.);
        let u = ((z - (self.long - self.point) as f32) / self.point as f32).clamp(0., 1.);
        self.thick as f32 * (1. - 0.42 * k) * (1. - 0.72 * u.powi(3))
    }

    /// How far it stands to the side there.
    pub fn bow(&self, z: f32) -> f32 { -(self.curve as f32) * (z / self.long as f32).max(0.).powi(2) }

    /// Its section at a place as places across (-1 its back, 1 its edge) and half thicknesses there.
    fn section(&self, z: f32) -> Vec<[f32; 2]> {
        let [a, b] = self.half(z);
        let t = self.thick_at(z) / 2.;
        let land = 0.00009f32;
        let g = (self.ground as f32).min(if self.single() { (a + b) * 0.3 } else { b * 0.55 });
        let full = self.fuller as f32 * self.long as f32;
        // The groove runs out in a round end, and begins under the guard.
        let deep = |half: f32| -> f32 { if self.fuller <= 0. { 0. } else { ease((full - z) / (half * 2.6)) } };
        let mut p: Vec<[f32; 2]> = Vec::new();
        let steps = 9;
        match self.section.as_str() {
            "single" => {
                // A flat back, a groove under it, then the long flat that is ground to the edge.
                let whole = a + b;
                let at = |x: f32| -a + whole * x;
                let k = deep(whole * 0.16);
                p.push([at(0.), t * 0.93]);
                p.push([at(0.012), t]);
                p.push([at(0.07), t * 1.0]);
                for i in 0..=steps { let x = i as f32 / steps as f32; p.push([at(0.09 + 0.33 * x), t * (0.985 - 0.02 * x) - k * t * 0.62 * (1. - (x * 2. - 1.).powi(2)).max(0.).sqrt()]) }
                p.push([at(0.45), t * 0.95]);
                let e = 1. - g / whole.max(1e-6);
                for i in 1..=4 { let x = i as f32 / 4.; p.push([at(0.45 + (e - 0.45) * x), t * (0.95 - 0.55 * x)]) }
                p.push([at(1.), land]);
            }
            s => {
                let half: Vec<[f32; 2]> = {
                    let e = b - g;
                    let edge = match s { "hollow" => 0.30, "lens" => 0.42, "diamond" => 0.36, _ => 0.44 } * t;
                    let mut h = Vec::new();
                    match s {
                        "fuller" => {
                            let f = (b * 0.36).min(0.0095);
                            let k = deep(f);
                            for i in 0..=steps { let x = i as f32 / steps as f32; h.push([f * x, t - k * t * 0.58 * (1. - x * x).max(0.).sqrt()]) }
                            for i in 1..=5 { let x = i as f32 / 5.; h.push([f + (e - f) * x, t + (edge - t) * x.powf(1.35)]) }
                        }
                        "hollow" => {
                            h.push([0., t]);
                            let r = 0.0009f32.min(b * 0.1);
                            for i in 0..=7 { let x = i as f32 / 7.; let l = t * 0.9 + (edge - t * 0.9) * x; h.push([r + (e - r) * x, l - t * 0.30 * (PI * x.powf(0.8)).sin()]) }
                        }
                        "lens" => for i in 0..=8 { let x = i as f32 / 8.; h.push([e * x, t + (edge - t) * x * x]) },
                        _ => for i in 0..=4 { let x = i as f32 / 4.; h.push([e * x, t + (edge - t) * x]) },
                    }
                    h.push([b, land]);
                    h
                };
                p.extend(half.iter().skip(1).rev().map(|q| [-q[0] * a / b.max(1e-9), q[1]]));
                p.extend(half);
            }
        }
        p
    }

    /// Its blade alone, from `from` metres below the guard.
    fn blade(&self, out: &mut Skin, from: f32) {
        let (long, point) = (self.long as f32, self.point as f32);
        let mut z = vec![-from, 0.];
        let body = long - point;
        let n = (body / if self.curve != 0. { 0.012 } else { 0.03 }).ceil() as usize;
        z.extend((1..=n).map(|i| body * i as f32 / n as f32));
        // Closer where its groove ends and where it comes to its point.
        if self.fuller > 0. { let f = self.fuller as f32 * long; z.extend((0..=16).map(|i| f - 0.045 * (1. - i as f32 / 16.)).filter(|x| *x > 0.01 && *x < body)) }
        z.extend((1..=22).map(|i| { let x = i as f32 / 22.; body + point * (1. - (1. - x).powf(1.6)) * 0.9992 }));
        z.sort_by(f32::total_cmp);
        z.dedup_by(|a, b| (*a - *b).abs() < 0.0006);
        let mut sections: Vec<Vec<[f32; 2]>> = z.iter().map(|z| self.section(z.max(0.))).collect();
        // All of it runs to one point.
        let end = sections[0].len();
        let last = sections[sections.len() - 1].iter().fold(0., |s, q| s + q[0]) / end as f32;
        z.push(long);
        sections.push(vec![[last, 0.]; end]);
        let place = |z: f32, x: f32, y: f32| -> V3 { [x + self.bow(z.max(0.)), y, z] };
        // Two flats an ornament may fit, each turned the way it looks.
        for side in [-1f32, 1.] {
            let rings: Vec<Vec<V3>> = z.iter().zip(&sections).map(|(z, s)| { let r = s.iter().map(|q| place(*z, q[0], q[1] * side)); if side < 0. { r.collect() } else { r.rev().collect() } }).collect();
            // What is put on a blade with a groove goes down the groove, and ends where that ends: the flats beside it are ground.
            let n = sections[0].len();
            let deep = (n - 1) / 2;
            let grooved = if self.section == "fuller" && self.fuller > 0. { Some([deep - 9, deep + 9]) } else { None };
            let full = self.fuller as f32 * long;
            match grooved {
                Some([a, b]) => {
                    let last = z.iter().rposition(|z| *z <= full + 1e-6).unwrap_or(0);
                    let of = |rows: std::ops::RangeInclusive<usize>, from: usize, to: usize| -> Vec<Vec<V3>> { rings[rows].iter().map(|r| r[from..=to].to_vec()).collect() };
                    out.rings(&of(0..=last, 0, a), false, false, Edge::Hard);
                    out.rings(&of(0..=last, a, b), false, true, Edge::Smooth);
                    out.rings(&of(0..=last, b, n - 1), false, false, Edge::Hard);
                    out.rings(&of(last..=z.len() - 1, 0, n - 1), false, false, Edge::Hard);
                }
                None => out.rings(&rings, false, true, Edge::Hard),
            }
        }
        // Its edge, and its back.
        for (end, turn) in [(true, false), (false, true)] {
            let rings: Vec<Vec<V3>> = z.iter().zip(&sections).map(|(z, s)| {
                let q = if end { s[s.len() - 1] } else { s[0] };
                let (a, b) = (place(*z, q[0], -q[1]), place(*z, q[0], q[1]));
                if turn { vec![b, a] } else { vec![a, b] }
            }).collect();
            out.rub = 0.6;
            out.rings(&rings, false, false, Edge::Hard);
            out.rub = 0.;
        }
    }

    /// The size of its section, for what holds it: halves across and through, evened to an oval.
    pub fn oval(&self, z: f32) -> [f32; 3] {
        let [a, b] = self.half(z);
        [(a + b) / 2., self.thick_at(z) / 2., self.bow(z) + (b - a) / 2.]
    }

    /// The parts it is of, by stuff: its blade, its guard and pommel, its grip and what is wound round that, and small fittings.
    pub fn parts(&self) -> [Skin; 5] {
        let mut o: [Skin; 5] = Default::default();
        let [blade, steel, grip, wire, trim] = &mut o;
        self.blade(blade, 0.004);
        let (w, t) = (self.wide as f32 / 2., self.thick as f32 / 2.);
        [&mut *steel, &mut *trim].into_iter().for_each(|k| k.touched(0.35));
        // ---- its guard
        let deep = match self.guard.as_str() { "none" => 0.010, "disc" => 0.007, _ => 0.0155f32 };
        let q = self.across as f32 / 2.;
        let lean = self.lean as f32;
        match self.guard.as_str() {
            "disc" => {
                steel.turned([0., 0., -deep], [0., 0., 1.], [1., 0., 0.], &[[0., 0.], [q * 0.55, 0.], [q - 0.003, deep * 0.24], [q, deep * 0.44], [q, deep * 0.62], [q - 0.0012, deep * 0.8], [q - 0.005, deep * 0.72], [w + 0.006, deep * 0.9], [0., deep]], 72, 0.86, Edge::Plain);
            }
            "none" => {
                steel.turned([0., 0., -deep], [0., 0., 1.], [1., 0., 0.], &[[0., 0.], [w * 0.86, 0.], [w * 0.94, 0.0012], [w * 0.95, deep - 0.0014], [w * 0.88, deep], [0., deep]], 48, 0.62, Edge::Plain);
            }
            g => {
                // A forged bar: a block at the blade, from there a ridge along each face between two hollows, a filed bead where it
                // leaves the block, and ends that are rounded over. No face of it is flat, so none of it lights up all at once.
                let flared = g == "flared";
                let round = if flared { 0.0042f32 } else { 0.0012 };
                let body = q - round;
                let beads: Vec<f32> = [Some((w + 0.0075).min(body * 0.6)), flared.then_some(body - (body * 0.2).min(0.017))].into_iter().flatten().collect();
                let mut from: Vec<f32> = (0..=(body / 0.0032).ceil() as usize).map(|i| i as f32 / (body / 0.0032).ceil()).map(|k| k * body).collect();
                beads.iter().for_each(|b| from.extend((-9..=9).map(|i| b + i as f32 * 0.0005)));
                from.retain(|d| (0.0..=body).contains(d));
                from.sort_unstable_by(f32::total_cmp);
                from.dedup_by(|a, b| (*a - *b).abs() < 0.00022);
                // Half of it, from the middle to beyond its end: how far along, how far past the body, and how much of its section is left.
                let mut half: Vec<(f32, f32, f32)> = from.iter().map(|d| (*d, 0., 1.)).collect();
                half.extend((1..=7).map(|i| { let a = PI / 2. * i as f32 / 7.4; (body, round * a.sin(), a.cos().powf(if flared { 0.62 } else { 0.4 })) }));
                let ring = |s: f32, (d, past, left): (f32, f32, f32)| -> Vec<V3> {
                    let k = (d / q).min(1.);
                    // Both run into the bar with no kink the light would show.
                    let mid = (1. - (d / (w * 1.9 + 0.006)).min(1.).powi(2)).powi(3);
                    let end = if flared { k.powi(5) } else { 0. };
                    let bead: f32 = beads.iter().map(|b| { let u = (d - b).abs(); (-(u / 0.0011).powi(2)).exp() - 0.55 * (-((u - 0.0023) / 0.0009).powi(2)).exp() }).sum::<f32>() * 0.0008;
                    let up = (0.0044 + 0.0034 * mid + 0.0056 * end + 0.0010 * (1. - k) + bead) * left;
                    let out = ((0.0050 + 0.0011 * (1. - k)) * (1. - 0.22 * end) + (t + 0.0006) * mid + bead) * left;
                    let turn = (3. * lean * k * k / q).atan();
                    let c = [s * (d + past * turn.cos()), 0., -deep / 2. + lean * k * k * k + past * turn.sin()];
                    let a = turn * s;
                    // From its edge to its ridge; at the block, where the blade goes in, and at its very end it is nearly square.
                    let side: Vec<[f32; 2]> = [[0.36, 0.76, 1.], [0.70, 0.93, 0.82], [0.725, 0.965, 0.62], [0.775, 0.985, 0.40], [0.865, 0.997, 0.19], [0.985, 1., 0.035]].iter().map(|[y, block, z]| [(y + (block - y) * mid.max((1. - left) * 1.3).min(1.)) * out, z * up]).collect();
                    let quarter = |y: f32, z: f32, back: bool| -> Vec<[f32; 2]> { let mut v: Vec<[f32; 2]> = side.iter().map(|p| [p[0] * y, p[1] * z]).collect(); if back { v.reverse() } v };
                    [quarter(1., -1., false), quarter(1., 1., true), quarter(-1., 1., false), quarter(-1., -1., true)].concat().iter().map(|[y, z]| [c[0] - z * a.sin(), y + c[1], c[2] + z * a.cos()]).collect()
                };
                let rings: Vec<Vec<V3>> = half.iter().skip(1).rev().map(|h| ring(-1., *h)).chain(half.iter().map(|h| ring(1., *h))).collect();
                let n = rings.len();
                // Its two faces are each a panel by itself, for one who engraves it; what lies between them is not looked at.
                let side = |from: usize, to: usize| -> Vec<Vec<V3>> { rings.iter().map(|r| (from..=to).map(|i| r[i % r.len()]).collect()).collect() };
                let h = rings[0].len() / 2;
                for (from, to, fits) in [(0, h - 1, true), (h - 1, h, false), (h, 2 * h - 1, true), (2 * h - 1, 2 * h, false)] { steel.rings(&side(from, to), false, fits, Edge::Plain) }
                steel.cap(&rings[0], [-1., 0., 0.], Edge::Plain);
                steel.cap(&rings[n - 1], [1., 0., 0.], Edge::Plain);
                // Its ends: a ball on a collar, or no more than that.
                if !flared {
                    for s in [-1f32, 1.] {
                        let a = (3. * lean / q).atan() * s;
                        let up = [s * a.cos(), 0., s * a.sin()];
                        let r = 0.0071f32;
                        let at = [s * q, 0., -deep / 2. + lean];
                        let mut prof = vec![[0.0046, -0.0022], [0.0060, -0.0016], [0.0064, -0.0004], [0.0060, 0.0008], [0.0044, 0.0014]];
                        prof.extend((0..=9).map(|i| { let a = 0.62 + (PI - 0.62) * i as f32 / 9.; [r * a.sin(), 0.0014 + r * 0.81 - r * a.cos()] }));
                        let last = prof.len() - 1; prof[last][0] = 0.;
                        trim.turned(at, up, [0., 1., 0.], &prof, 28, 1., Edge::Plain);
                    }
                }
                // A side ring that keeps the fingers.
                if g == "ring" {
                    for s in [-1f32, 1.] {
                        let r = (w + 0.009).max(0.021);
                        let line: Vec<V3> = (0..=28).map(|i| { let a = PI * i as f32 / 28.; [r * a.cos(), s * (0.004 + r * 0.92 * a.sin()), -deep / 2.] }).collect();
                        steel.bar(&line, |k| 0.0026 + 0.0016 * (PI * k).sin(), 14);
                    }
                }
                // Where the blade goes in: a lip round it.
                let lip: Vec<V3> = (0..40).map(|i| { let (s, c) = (i as f32 / 40. * TAU).sin_cos(); [(w + 0.0012) * c.signum() * c.abs().powf(0.7), (t + 0.0022) * s.signum() * s.abs().powf(0.8), -0.0002] }).collect();
                steel.hoop(&lip, [0., 0., 1.], &[[-0.0014, -0.0010], [0.0012, -0.0010], [0.0010, 0.0004], [0.0002, 0.0011], [-0.0008, 0.0010]], Edge::Smooth);
            }
        }
        [&mut *steel, &mut *trim, &mut *grip, &mut *wire].into_iter().for_each(|k| k.touched(0.8));
        // ---- its grip: an oval, fuller toward its middle, thinner to the pommel
        let (g, long) = (self.grip as f32, self.grip as f32 > 0.15);
        let top = -deep;
        [&mut *grip, &mut *wire].into_iter().for_each(|k| k.hold([0., 0., top], [0., 0., top - g]));
        let (ax, ay) = ((w * 0.62).clamp(0.0118, 0.0165), 0.0108f32);
        let slim = |k: f32| -> f32 { (1.0 + 0.10 * (PI * (k * if long { 1.7 } else { 1.05 }).min(1.)).sin() - 0.22 * k.powf(1.4)) * if self.guard == "none" { 1.05 } else { 1. } };
        let ring = |k: f32, r: f32, n: usize| -> Vec<V3> { let m = slim(k); (0..n).map(|i| { let (s, c) = (i as f32 / n as f32 * TAU).sin_cos(); [c * (ax * m + r), s * (ay * m + r), top - g * k] }).collect() };
        // Ferrules and, on a long one, a riser where the hands part.
        let mut bands = vec![(0.0065 / g / 2., 0.0065f32), (1. - 0.006 / g / 2., 0.006)];
        if long { bands.push((0.56, 0.007)) }
        for (k, high) in &bands {
            let shape: Vec<[f32; 2]> = [[0.0004, -0.5], [0.0012, -0.5], [0.0016, -0.44], [0.0016, -0.34], [0.0009, -0.29], [0.0009, -0.2], [0.0021, -0.12], [0.0024, 0.], [0.0021, 0.12], [0.0009, 0.2], [0.0009, 0.29], [0.0016, 0.34], [0.0016, 0.44], [0.0012, 0.5], [0.0004, 0.5]].map(|[r, z]| [r, z * high]).to_vec();
            let mut rings: Vec<Vec<V3>> = shape.iter().map(|[r, z]| ring(k - z / g, *r, 56).into_iter().collect()).collect();
            rings.dedup();
            trim.rings(&rings, true, false, Edge::Plain);
        }
        let spans: Vec<[f32; 2]> = if long { vec![[0.0065 / g, 0.56 - 0.0035 / g], [0.56 + 0.0035 / g, 1. - 0.006 / g]] } else { vec![[0.0065 / g, 1. - 0.006 / g]] };
        let core = |out: &mut Skin, r: f32| {
            let rings: Vec<Vec<V3>> = (0..=40).rev().map(|i| ring(i as f32 / 40., r, 48)).collect();
            out.rings(&rings, true, false, Edge::Smooth);
        };
        match self.wrap.as_str() {
            "wire" => {
                core(grip, -0.0002);
                // A thick wire and a thin one beside it, wound so tight that nothing is seen between them, and tucked in under the ferrules.
                for [a, b] in spans {
                    let (r0, r1) = (0.00062f32, 0.00036f32);
                    let pitch = (r0 + r1) * 1.86;
                    let turns = ((b - a) * g / pitch).floor();
                    let per = 20;
                    let n = (turns * per as f32) as usize;
                    // A corner of each lies where it touches the next, or there would be a gap between them.
                    for (r, off, round) in [(r0, 0f32, &[-0.5, 0., 0.9, PI - 0.9, PI, PI + 0.5][..]), (r1, pitch / 2., &[-0.5, 0., PI / 2., PI, PI + 0.5])] {
                        let rings: Vec<Vec<V3>> = (0..=n).map(|i| {
                            let u = i as f32 / per as f32 * TAU;
                            let z = top - g * a - r0 - off - pitch * i as f32 / per as f32;
                            let k = (top - z) / g;
                            let m = slim(k);
                            let (s, c) = u.sin_cos();
                            let way = unit([c * ay, s * ax, 0.]);
                            // Only its outer half is ever seen.
                            round.iter().map(|q: &f32| {
                                let p = [c * (ax * m + r * 0.6), s * (ay * m + r * 0.6), z];
                                add(p, add(mul(way, q.sin() * r), [0., 0., q.cos() * r]))
                            }).collect()
                        }).collect();
                        wire.rings(&rings, false, false, Edge::Smooth);
                    }
                }
            }
            "wood" => {
                core(grip, 0.0014);
                // Two pins through it, peened.
                for k in [0.28f32, 0.72] { for s in [-1f32, 1.] {
                    let y = ay * slim(k) + 0.0014;
                    trim.turned([0., s * (y - 0.0006), top - g * k], [0., s, 0.], [1., 0., 0.], &[[0.0030, -0.001], [0.0030, 0.0005], [0.0025, 0.0011], [0.0012, 0.0014], [0., 0.0015]], 20, 1., Edge::Plain);
                } }
            }
            w => {
                // A strip wound round it on cord, each turn's edge over the last; or the cord alone.
                for [a, b] in spans {
                    let (pitch, high) = if w == "cord" { (0.0026f32, 0.0009f32) } else { (0.0125, 0.0007) };
                    let rows = ((b - a) * g / if w == "cord" { 0.00052 } else { 0.0011 }).ceil() as usize;
                    let n = 48;
                    let rings: Vec<Vec<V3>> = (0..=rows).rev().map(|j| {
                        let k = a + (b - a) * j as f32 / rows as f32;
                        let ends = ease((k - a) * g / 0.004).min(ease((b - k) * g / 0.004));
                        let m = slim(k);
                        (0..n).map(|i| {
                            let u = i as f32 / n as f32;
                            let x = ((k * g / pitch) - u).rem_euclid(1.);
                            let r = if w == "cord" { high * (PI * x).sin().max(0.).sqrt() } else {
                                // Under the leather its cord shows as low ridges between the strip's edges.
                                let c = ((k * g / pitch * 3.) - u * 3.).rem_euclid(1.);
                                high * (0.35 + 0.65 * ease(x / 0.12) * (1. - 0.6 * x)) + 0.0003 * (PI * c).sin()
                            } * ends;
                            let (s, c) = (u * TAU).sin_cos();
                            [c * (ax * m + r), s * (ay * m + r), top - g * k]
                        }).collect()
                    }).collect();
                    grip.rings(&rings, true, false, Edge::Smooth);
                }
            }
        }
        [&mut *steel, &mut *trim].into_iter().for_each(|k| k.touched(0.6));
        // ---- its pommel, with the blade's end peened over it
        let (r, low) = (self.knob as f32, top - g);
        let up = [0., 0., -1.];
        let x = [1., 0., 0.];
        let end = match self.pommel.as_str() {
            "wheel" => {
                // It stands in line with the blade: a neck, then a wheel with a sunk face on each side.
                let c = [0., 0., low - r * 0.94];
                let h = 0.0118f32;
                let f = [[0., -h * 0.80], [r * 0.40, -h * 0.80], [r * 0.47, -h * 0.96], [r * 0.56, -h], [r * 0.64, -h * 0.93], [r * 0.90, -h * 0.62], [r * 0.985, -h * 0.5], [r, -h * 0.4], [r, h * 0.4], [r * 0.985, h * 0.5], [r * 0.90, h * 0.62], [r * 0.64, h * 0.93], [r * 0.56, h], [r * 0.47, h * 0.96], [r * 0.40, h * 0.80], [0., h * 0.80]];
                steel.turned(c, [0., 1., 0.], x, &f, 72, 1., Edge::Plain);
                steel.turned([0., 0., low + 0.0005], up, x, &[[0.0088, 0.], [0.0094, 0.0010], [0.0088, r * 0.3]], 36, 0.86, Edge::Plain);
                r * 1.94
            }
            "disc" => {
                steel.turned([0., 0., low], up, x, &[[0.0085, 0.], [0.0096, 0.001], [r * 0.62, 0.0032], [r * 0.96, 0.0040], [r, 0.0050], [r, 0.0066], [r * 0.95, 0.0078], [r * 0.55, 0.0098], [0.005, 0.0108], [0., 0.0108]], 56, 0.9, Edge::Plain);
                0.0108
            }
            "ball" => {
                let mut p = vec![[0.0072, 0.], [0.0086, 0.0008], [0.0086, 0.0024], [0.0066, 0.0034]];
                p.extend((0..=16).map(|i| { let a = 0.33 + (PI - 0.33) * i as f32 / 16.; [r * a.sin(), 0.0034 + r * 0.945 - r * a.cos()] }));
                let last = p.len() - 1; p[last][0] = 0.;
                steel.turned([0., 0., low], up, x, &p, 56, 0.94, Edge::Plain);
                0.0034 + r * 1.945
            }
            "cap" => {
                steel.turned([0., 0., low + 0.003], up, x, &[[ax * 0.86, 0.], [ax * 0.92, 0.001], [r * 0.92, 0.010], [r * 0.96, 0.013], [r * 0.90, 0.0155], [r * 0.55, 0.0182], [0., 0.0192]], 52, 0.76, Edge::Plain);
                0.0162
            }
            "lobed" => {
                steel.turned([0., 0., low], up, x, &[[0.0084, 0.], [r * 1.05, 0.0008], [r * 1.12, 0.0022], [r * 1.12, 0.0052], [r * 1.04, 0.0066], [0., 0.0066]], 60, 0.55, Edge::Plain);
                for (i, h) in [(-1f32, 0.78f32), (0., 1.), (1., 0.78)] {
                    let rr = r * 0.52 * h;
                    let p: Vec<[f32; 2]> = (0..=12).map(|k| { let a = 0.5 + (PI - 0.5) * k as f32 / 12.; [if k == 12 { 0. } else { rr * a.sin() }, rr * 0.878 - rr * a.cos()] }).collect();
                    steel.turned([i * r * 0.68, 0., low - 0.0064], up, x, &p, 36, 0.74, Edge::Smooth);
                }
                0.0064 + r * 0.976
            }
            _ => {
                // A stopper: narrow at the grip, broad below, eight flats filed on it.
                let h = r * 2.35;
                let f = [[0.36, 0.], [0.42, 0.02], [0.43, 0.07], [0.37, 0.11], [0.42, 0.16], [0.62, 0.34], [0.86, 0.56], [0.99, 0.74], [1.0, 0.82], [0.92, 0.91], [0.72, 0.965], [0.42, 0.995], [0., 1.]];
                let n = 48;
                let rings: Vec<Vec<V3>> = f.iter().rev().map(|[a, b]| (0..n).map(|i| {
                    let u = i as f32 / n as f32 * TAU;
                    let flat = { let s = (u.rem_euclid(PI / 4.) - PI / 8.).cos(); (PI / 8.).cos() / s };
                    let k = ease((b - 0.14) / 0.12) * ease((0.985 - b) / 0.05);
                    let rr = (r * a).max(if *b < 0.15 { 0.0068 * a / 0.4 } else { 0. }) * (1. + (flat - 1.) * k);
                    [u.cos() * rr, u.sin() * rr * 0.86, low - h * b]
                }).collect()).collect();
                steel.rings(&rings, true, false, Edge::Plain);
                h
            }
        };
        trim.turned([0., 0., low - end + 0.0004], up, x, &[[0.0046, 0.], [0.0050, 0.0008], [0.0050, 0.0020], [0.0044, 0.0027], [0.0031, 0.0029], [0.0029, 0.0036], [0.0020, 0.0046], [0., 0.0050]], 28, 1., Edge::Plain);
        o
    }
}

/// What a sword stands in, and what that hangs from.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Scabbard {
    pub sword: Sword,
    /// hanger, frog or none; and how far from straight down it hangs, degrees.
    pub hang: String,
    pub tilt: f64,
    /// The breadth of the belt it hangs from, and how far below that its mouth is.
    pub belt: f64,
    pub drop: f64,
    /// Whether the sword is in it.
    pub holds: bool,
}

impl Scabbard {
    /// Its outline there: halves across and through, and how far to the side its middle stands.
    fn oval(&self, z: f32, more: f32) -> [f32; 3] {
        let s = &self.sword;
        let long = s.long as f32;
        let [a, b, x] = s.oval(z.clamp(0., long - s.point as f32 * 0.55));
        let end = ease((z - (long - s.point as f32 * 0.55)) / (s.point as f32 * 0.55 + 0.014));
        [(a + 0.0042) * (1. - 0.72 * end) + more, (b + 0.0040) * (1. - 0.35 * end) + more, x + (s.bow(z) - s.bow(z.min(long - s.point as f32 * 0.55)))]
    }

    fn ring(&self, z: f32, more: f32) -> Vec<V3> {
        let [a, b, x] = self.oval(z, more);
        // Flat sided, its two edges round.
        (0..40).map(|i| { let (s, c) = (i as f32 / 40. * TAU).sin_cos(); [x + a * c.signum() * c.abs().powf(0.86), b * s.signum() * s.abs().powf(0.62), z] }).collect()
    }

    /// A band of metal round it: its edges rolled, a line cut beside each.
    fn sleeve(&self, m: &mut Skin, a: f32, b: f32, lips: [f32; 2], more: f32, to: &dyn Fn(V3) -> V3) {
        let zs = |a: f32, b: f32, fine: f32| -> Vec<f32> { let n = ((b - a) / fine).ceil().max(1.) as usize; (0..=n).map(|i| a + (b - a) * i as f32 / n as f32).collect() };
        let l = b - a;
        let mut p: Vec<[f32; 2]> = vec![[0., 0.0002], [0., more]];
        if lips[0] > 0. { p.extend([[0.0002, more + lips[0] * 0.7], [0.0011, more + lips[0]], [0.0021, more + lips[0] * 0.7], [0.0025, more]]) }
        p.extend([[0.0044, more], [0.0048, more - 0.0004], [0.0054, more - 0.0004], [0.0058, more]]);
        for z in zs(0.009, l - 0.009, 0.008) { p.push([z, more]) }
        p.extend([[l - 0.0058, more], [l - 0.0054, more - 0.0004], [l - 0.0048, more - 0.0004], [l - 0.0044, more]]);
        if lips[1] > 0. { p.extend([[l - 0.0025, more], [l - 0.0021, more + lips[1] * 0.7], [l - 0.0011, more + lips[1]], [l - 0.0002, more + lips[1] * 0.7]]) }
        p.extend([[l, more], [l, 0.0002]]);
        let rings: Vec<Vec<V3>> = p.iter().map(|[z, m]| self.ring(a + z, *m).into_iter().map(to).collect()).collect();
        m.rings(&rings, true, false, Edge::Plain);
    }

    /// By stuff: leather, metal fittings, straps and their thread; then the sword's own five.
    pub fn parts(&self) -> Vec<Skin> {
        let mut leather = Skin::default();
        let mut metal = Skin::default();
        let mut strap = Skin::default();
        let long = self.sword.long as f32;
        let end = long + 0.012;
        // Its own axis runs as the sword's does: the mouth at the guard, the chape at the point.
        let zs = |a: f32, b: f32, fine: f32| -> Vec<f32> { let n = ((b - a) / fine).ceil().max(1.) as usize; (0..=n).map(|i| a + (b - a) * i as f32 / n as f32).collect() };
        let body: Vec<Vec<V3>> = zs(0.004, end - 0.02, 0.02).into_iter().map(|z| self.ring(z, 0.)).collect();
        leather.rings(&body, true, false, Edge::Smooth);
        // Its seam runs down the back, a raised line with stitches.
        let back: Vec<V3> = zs(0.05, long * 0.86, 0.02).into_iter().map(|z| { let [_, b, x] = self.oval(z, 0.); [x, b + 0.0001, z] }).collect();
        leather.bar(&back, |_| 0.0011, 8);
        metal.touched(0.45);
        // The throat, whose lip the guard rests on.
        self.sleeve(&mut metal, 0.0006, 0.058, [0.0009, 0.0008], 0.0011, &|p| p);
        let lip: Vec<V3> = self.ring(0.0006, 0.0002);
        let inner: Vec<V3> = { let [a, b, x] = self.oval(0., 0.); lip.iter().map(|p| [x + (p[0] - x) * (1. - 0.0026 / a), p[1] * (1. - 0.0026 / b), 0.0006]).collect() };
        let deep: Vec<V3> = inner.iter().map(|p| [p[0], p[1], 0.02]).collect();
        metal.rings(&[deep, inner, lip], true, false, Edge::Plain);
        metal.touched(0.85);
        // The chape, closed at its foot in a knob.
        let foot = (long * 0.16).clamp(0.06, 0.15);
        self.sleeve(&mut metal, end - foot, end - 0.016, [0.0009, 0.], 0.0011, &|p| p);
        let mut tip: Vec<Vec<V3>> = (0..=10).map(|i| { let u = i as f32 / 10.; let z = end - 0.016 + 0.022 * u - if i == 0 { 0.0008 } else { 0. }; let r = self.ring(end - 0.016 + 0.012 * u, if i == 0 { 0.0007 } else { 0.0011 }); let [_, _, x] = self.oval(z, 0.); let k = (1. - u.powf(2.4)).max(0.02).powf(0.6); r.into_iter().map(|p| [x + (p[0] - x) * k, p[1] * (0.35 + 0.65 * k), z]).collect() }).collect();
        tip.dedup();
        metal.rings(&tip, true, false, Edge::Smooth);
        let [_, _, x] = self.oval(end, 0.);
        let p: Vec<[f32; 2]> = std::iter::once([0.0030, -0.003]).chain((0..=9).map(|i| { let a = 0.5 + (PI - 0.5) * i as f32 / 9.; [if i == 9 { 0. } else { 0.0062 * a.sin() }, 0.0052 - 0.0062 * a.cos()] })).collect();
        metal.turned([x, 0., end + 0.0045], [0., 0., 1.], [1., 0., 0.], &p, 28, 1., Edge::Plain);
        // ---- what it hangs by
        let tilt = (self.tilt as f32).to_radians();
        let (st, ct) = tilt.sin_cos();
        let drop = self.drop as f32;
        // Hung as it is worn: its mouth below the belt, its point down and behind, its edge below.
        // On a hanger the hilt also comes in before the body, clear of the arm that hangs beside it.
        let (sy, cy) = if self.hang == "hanger" { 12f32.to_radians().sin_cos() } else { (0., 1.) };
        let worn = |p: V3| -> V3 { let (x, z) = (-p[0], -p[2]); let (x, y, z) = (x * ct - z * st, p[1], x * st + z * ct - drop); [x * cy + y * sy, y * cy - x * sy - self.off(), z] };
        let hung = self.hang != "none";
        let turn = |s: &Skin| -> Skin { let mut o = Skin::default(); if hung { o.add(s, worn) } else { o.add(s, |p| p) } o };
        let mut out = vec![turn(&leather), turn(&metal)];
        // What the hanger makes is where it is worn already.
        let mut thread = Skin::default();
        if hung { self.hanger(&mut strap, &mut out[1], &mut thread, &worn) }
        out.extend([strap, thread]);
        if self.holds { out.extend(self.sword.parts().iter().map(turn)) }
        out
    }

    /// How far off the belt its middle hangs.
    fn off(&self) -> f32 { self.oval(0.03, 0.)[1] + 0.009 }

    fn hanger(&self, strap: &mut Skin, metal: &mut Skin, thread: &mut Skin, worn: &dyn Fn(V3) -> V3) {
        let (belt, t) = (self.belt as f32, 0.0026f32);
        let long = self.sword.long as f32;
        let sleeve = |s: &mut Skin, a: f32, b: f32, more: f32| { let rings: Vec<Vec<V3>> = [(a, 0.0002), (a, more), (a + 0.0012, more + 0.0006), (b - 0.0012, more + 0.0006), (b, more), (b, 0.0002)].iter().map(|(z, m)| self.ring(*z, *m).into_iter().map(worn).collect()).collect(); s.rings(&rings, true, false, Edge::Plain) };
        if self.hang == "frog" {
            // A broad loop sewn to a sleeve the scabbard is pushed into, a strap drawn round that.
            sleeve(strap, 0.062, 0.150, 0.0024);
            for x in [-0.016f32, 0.016] { join::round_belt(strap, x, belt, 0.006, 0.024, t) }
            // Down behind the guard to the back of the sleeve, where they are riveted.
            for x in [-1f32, 1.] {
                let [_, b, c] = self.oval(0.09, 0.0024);
                let to = worn([c - x * 0.012, b + t * 0.4, 0.120]);
                let l = curve(&[[x * 0.016, -t, -belt / 2. - 0.002], [x * 0.016, -t * 1.1, -belt / 2. - 0.012], lerp([x * 0.016, -t, -belt / 2.], to, 0.6), to], 8);
                strap.band(&l, &vec![[0., -1., 0.]; l.len()], |_| 0.024, t, true);
                let [a, _, c] = self.oval(0.075, 0.0030);
                let _ = a;
                join::rivet(metal, worn([c + x * 0.013, -b, 0.075]), [0., -1., 0.], 0.0024, true);
            }
            let ring: Vec<V3> = self.ring(0.118, 0.0034).into_iter().map(worn).collect();
            let mid = mul(ring.iter().fold([0.; 3], |s, p| add(s, *p)), 1. / ring.len() as f32);
            let mut l = ring.clone();
            l.rotate_left(12);
            l.push(l[0]);
            let up: Vec<V3> = l.iter().map(|p| unit(sub(*p, mid))).collect();
            join::strap(&join::Strap { line: &l, up: &up, wide: 0.014, thick: 0.002, buckle: Some(0.5), rivets: false, sewn: false, on: [&[]; 2] }, strap, metal, thread);
            return;
        }
        // Two lockets on the scabbard, each with a ring on its upper edge; a strap goes from each to a loop on the belt.
        let second = (long * 0.30).min(0.26);
        for (i, z) in [0.034f32, second].into_iter().enumerate() {
            let [a, _, x] = self.oval(z, 0.0011);
            if i == 1 { self.sleeve(metal, z - 0.011, z + 0.011, [0.0008, 0.0008], 0.0011, worn) }
            // A lug, its eye, the ring in that.
            let foot = worn([x - a + 0.001, 0., z]);
            let head = worn([x - a - 0.0075, 0., z]);
            let out = unit(sub(head, foot));
            metal.bar(&[foot, lerp(foot, head, 0.5), sub(head, mul(out, 0.0035))], |k| 0.0030 - 0.0012 * k, 12);
            let eye: Vec<V3> = { let c = add(head, mul(out, 0.0002)); let y = [0., 1., 0.]; let s = unit(cross(out, y)); (0..20).map(|i| { let (a, b) = (i as f32 / 20. * TAU).sin_cos(); add(c, add(mul(out, b * 0.0038), mul(s, a * 0.0038))) }).collect() };
            metal.hoop(&eye, [0., 1., 0.], &join::wire(0.0013, 8), Edge::Smooth);
            // The strap hangs straight from the belt to it.
            let r = 0.0088f32;
            let c = add(head, mul(out, 0.0002));
            // Both near each other on the belt, which goes round the body: a loop farther back would hang in the air.
            let belt_x = if i == 0 { (c[0] - (c[2] + belt / 2.) * 0.10).clamp(-0.05, 0.02) } else { (c[0] + (c[2] + belt / 2.) * 0.06).min(0.055) };
            let from: V3 = [belt_x, -t * 0.5, -belt / 2. - 0.004];
            let pull = unit(sub(from, c));
            let low = add(c, mul(pull, r - 0.0012));
            join::ring(metal, low, unit(cross(pull, [0., 1., 0.])), r, 0.0014);
            let end = add(low, mul(pull, r));
            join::round_belt(strap, belt_x, belt, 0.006, 0.017, t);
            // Down to the ring, through it and back up behind.
            let side = [1f32, 0., 0.];
            let o = unit(cross(pull, side));
            let o = if o[1] > 0. { mul(o, -1.) } else { o };
            let l: Vec<V3> = vec![from, lerp(from, end, 0.33), lerp(from, end, 0.66), end];
            let whole = len(sub(end, from));
            let l = even(&l.iter().map(|p| add(*p, mul(o, t * 0.8))).collect::<Vec<_>>(), 12);
            let up = vec![o; 12];
            join::strap(&join::Strap { line: &l, up: &up, wide: 0.016, thick: t, buckle: (whole > 0.07).then_some(0.45), rivets: false, sewn: true, on: [&[]; 2] }, strap, metal, thread);
            // The fold round the ring, riveted to itself.
            let f: Vec<V3> = (0..=8).map(|k| { let a = PI * k as f32 / 8.; add(end, add(mul(o, 0.0030 * a.cos() * 0.9 + 0.0004), mul(pull, -0.0034 * a.sin()))) }).collect();
            let fu: Vec<V3> = (0..=8).map(|k| { let a = PI * k as f32 / 8.; unit(add(mul(o, a.cos()), mul(pull, -a.sin()))) }).collect();
            strap.band(&f, &fu, |_| 0.016, t, true);
            let back: Vec<V3> = [0f32, 0.3, 0.6, 1.].iter().map(|k| add(add(end, mul(pull, 0.018 * k)), mul(o, -0.0024 * (1. - k) - 0.0010))).collect();
            strap.band(&back, &[o; 4], |_| 0.016, t, true);
            join::rivet(metal, add(add(end, mul(pull, 0.011)), mul(o, t * 1.8)), o, 0.0021, true);
        }
    }
}
