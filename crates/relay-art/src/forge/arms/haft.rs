//! Hafts, and what goes on them: wraps, collars, langets, a cap at the foot.

use super::body::{ease, mix, steps, Body, Kind, Lay, Stem, V2};
use super::{Arm, Make};
use relay_mesh::math::{add, mul, sub, unit, V3};
use std::f32::consts::{PI, TAU};

pub const STUFFS: &[&str] = &["wood", "iron"];
pub const WRAPS: &[&str] = &["leather", "cord", "wire", "none"];

/// A haft along z, the hand at the origin.
pub struct Haft<'a> {
    pub low: f32,
    pub high: f32,
    pub rx: f32,
    pub ry: f32,
    /// Its middle, where it is not straight.
    pub mid: &'a dyn Fn(f32) -> V2,
    /// How much thicker it is there.
    pub swell: &'a dyn Fn(f32) -> f32,
    pub stuff: &'a str,
    pub wrap: &'a str,
    /// Where it is wound.
    pub hold: Vec<V2>,
    /// Where nothing is to be put on it: under a head, from here up.
    pub head: f32,
    /// How much of its top is rounded over.
    pub dome: f32,
    /// Where branches were: how high, on which side, how broad, how far it stands out there.
    pub knots: Vec<[f32; 4]>,
}

impl<'a> Haft<'a> {
    pub fn new(a: &'a Arm, low: f32, high: f32, thick: f32) -> Haft<'a> {
        Haft { low, high, rx: thick * 0.56, ry: thick * 0.46, mid: &|_| [0., 0.], swell: &|_| 1., stuff: a.w("haft"), wrap: a.w("wrap"), hold: Vec::new(), head: high, dome: 0., knots: Vec::new() }
    }

    fn half(&self, z: f32) -> V2 {
        let over = if self.dome > 0. { ((z - self.high + self.dome) / self.dome).clamp(0., 1.) } else { 0. };
        let k = (self.swell)(z) * (1. - over.powf(2.4)).max(0.).powf(0.5); [self.rx * k, self.ry * k]
    }

    /// Its surface, for what is put round it.
    pub fn with<R>(&self, f: impl FnOnce(&Stem) -> R) -> R { f(&Stem { mid: self.mid, half: &|z| self.half(z), round: 0.92 }) }

    /// All of it: the pole, what is wound on it, its bands and its foot.
    pub fn draw(&self, a: &Arm, o: &mut Make) {
        let (fine, iron) = (a.fine(), self.stuff == "iron");
        let mat = if iron { "Iron" } else { "Wood" };
        let n = a.many(if fine == 2 { 40 } else if self.knots.is_empty() { 20 } else { 36 }, 8);
        let trim: &'static str = if fine == 0 { "Iron" } else { "Brass" };
        // Between what is wound and what is under the head there is room to carve.
        let top = self.hold.iter().map(|h| h[1]).fold(self.low, f32::max);
        let free = [top + 0.045, self.head - 0.05];
        let carved = fine == 2 && free[1] - free[0] > 0.08;
        let part = if carved { let l = free[1] - free[0]; if l > 0.75 { [free[1] - 0.42, free[1]] } else { free } } else { [0., 0.] };
        let mut zs = steps(self.low, self.high, a.many(((self.high - self.low) / 0.035) as usize, 6));
        // A bent one has no corner in its outline: closer where it turns back to its foot.
        if ((self.mid)(self.low)[0] - (self.mid)(mix(self.low, self.high, 0.5))[0]).abs() > 1e-4 && self.knots.is_empty() { let l = self.low + (self.high - self.low) * 0.42; zs.retain(|z| *z > l + 0.004); zs.extend(steps(self.low, l, a.many(((l - self.low) / 0.0085) as usize, 6))); zs.sort_by(f32::total_cmp) }
        if self.dome > 0. { zs.retain(|z| *z < self.high - self.dome - 0.002); zs.extend((0..=8).map(|i| self.high - self.dome + self.dome * (PI / 2. * i as f32 / 8.).sin() * 0.9995)) }
        if carved { zs.retain(|z| *z < part[0] - 0.004 || *z > part[1] + 0.004); zs.extend(steps(part[0], part[1], a.many(((part[1] - part[0]) / 0.0062) as usize, 10))); zs.sort_by(f32::total_cmp) }
        for k in &self.knots { let l = [k[0] - k[2] * 1.5, k[0] + k[2] * 1.5]; zs.retain(|z| *z < l[0] || *z > l[1]); zs.extend(steps(l[0], l[1], a.many(14, 5))); zs.sort_by(f32::total_cmp) }
        let turn = TAU / 0.085;
        self.with(|s| {
            let w = o.of(mat);
            w.held = 0.;
            // A knot is a low swelling with a dip in its middle.
            let knot = |z: f32, t: f32| -> f32 { self.knots.iter().map(|[h, side, r, out]| { let half = (s.half)(*h)[0]; let d = { let x = (t - side + PI).rem_euclid(TAU) - PI; (x * half).hypot((z - h) * 0.72) / r }; out * ((1. - d.min(1.).powi(2)).powi(2) - 0.42 * (1. - (d * 2.6).min(1.)).max(0.)) }).sum() };
            s.draw(w, &zs, n, &|z, t| {
                if !self.knots.is_empty() { return knot(z, t) }
                if !carved || z < part[0] || z > part[1] { return 0. }
                let k = ease((z - part[0]) / 0.018) * ease((part[1] - z) / 0.018);
                // Five rounded strands that go up round it, a groove between two.
                let x = (t * 5. / TAU + z * turn / TAU * 2.).rem_euclid(1.);
                -0.0040 * k * (1. - (PI * x).sin().max(0.).powf(0.62)) + 0.0011 * k
            });
            for h in &self.hold {
                if self.wrap == "none" { continue }
                let g = o.of(if self.wrap == "wire" { "Wire" } else { "Grip" });
                g.held = 0.75;
                s.grip(g, *h, self.wrap, a.d());
                if self.wrap == "wire" { let c = o.of("Grip"); s.collar(c, h[0], &[[-0.0002, 0.], [0.0003, 0.002], [0.0003, h[1] - h[0] - 0.002], [-0.0002, h[1] - h[0]]], n, Kind::Soft(3)) }
                // What keeps its ends: a turn of thong, a ring, a ring with pearls.
                for (z, up) in [(h[0], -1f32), (h[1], 1.)] {
                    if fine == 0 { let c = o.of("Grip"); for k in 0..2 { s.bead(c, z + up * (0.0008 - k as f32 * 0.0052), 0.0028, a.many(20, 8)) } } else {
                        band(o.of(trim), s, z, a, fine);
                    }
                }
            }
            if carved { for z in part { band(o.of(trim), s, z, a, 1) } }
        });
    }

    /// Its foot: a ferrule and a knob, a spike or only the end of the wood.
    pub fn foot(&self, a: &Arm, o: &mut Make, spike: f32) {
        let fine = a.fine();
        let n = a.many(44, 10);
        let trim: &'static str = if fine == 0 { "Iron" } else { "Brass" };
        self.with(|s| {
            let z = self.low;
            let m = o.of(trim);
            m.held = 0.5;
            let r = self.half(z);
            let flat = r[1] / r[0];
            let at = |z: f32| -> V3 { let [x, y] = (self.mid)(z); [x, y, z] };
            if spike > 0. {
                s.sleeve(m, z - 0.001, z + 0.05, 0.0016, n);
                let b = o.of(if fine == 0 { "Iron" } else { "Steel" });
                b.held = 0.7;
                let q = r[0] + 0.001;
                b.turned(at(z), [0., 0., -1.], [1., 0., 0.], &[[q, 0.], [q * 1.05, 0.003], [q * 0.8, 0.010], [q * 0.62, 0.014], [q * 0.70, 0.020], [q * 0.55, 0.020 + spike * 0.35], [0.0006, 0.020 + spike]], 8, flat, Kind::Angle);
                return;
            }
            let q = r[0];
            match fine {
                0 => s.sleeve(m, z + 0.004, z + 0.026, 0.0014, n),
                1 => { s.sleeve(m, z - 0.001, z + 0.028, 0.0016, n); m.turned(at(z), [0., 0., -1.], [1., 0., 0.], &[[q * 1.10, 0.], [q * 1.16, 0.0025], [q * 1.02, 0.007], [q * 0.62, 0.0115], [0., 0.013]], n, flat, Kind::Angle) }
                _ => {
                    s.sleeve(m, z - 0.001, z + 0.034, 0.0016, n);
                    s.pearls(m, z + 0.017, 0.0019, a.many(18, 8));
                    // What it ends in is its own kind's: a knob with a stone, an acorn, an onion, a flat wheel.
                    let own = match a.kind.as_str() { "hatchet" | "flanged" | "maul" | "leaf" | "glaive" | "gnarled" => 0, "bearded" | "morningstar" | "war" | "winged" | "club" => 1, "francisca" | "broad" | "ball" | "javelin" | "quarter" => 2, _ => 3 };
                    let down = [0f32, 0., -1.];
                    let p: Vec<V2> = match own {
                        0 => knob(q * 0.86, q * 1.85),
                        1 => vec![[1.04, 0.], [1.18, 0.03], [1.20, 0.12], [1.08, 0.17], [0.92, 0.19], [1.02, 0.30], [1.02, 0.55], [0.88, 0.90], [0.62, 1.22], [0.30, 1.42], [0.16, 1.52], [0., 1.55]],
                        2 => vec![[1.02, 0.], [1.12, 0.03], [1.10, 0.10], [0.70, 0.18], [0.62, 0.28], [0.84, 0.42], [1.10, 0.64], [1.14, 0.84], [0.96, 1.06], [0.60, 1.22], [0.30, 1.36], [0.20, 1.52], [0.12, 1.62], [0., 1.64]],
                        _ => vec![[1.02, 0.], [1.12, 0.03], [1.10, 0.10], [0.82, 0.17], [0.80, 0.24], [1.10, 0.32], [1.34, 0.46], [1.38, 0.58], [1.30, 0.72], [1.02, 0.84], [0.70, 0.90], [0.62, 0.98], [0.36, 1.10], [0., 1.13]],
                    };
                    let p: Vec<V2> = super::body::smooth(&if own == 0 { p } else { p.iter().map(|[a, b]| [a * q, b * q]).collect() }, a.many(3, 1));
                    m.turned(at(z), down, [1., 0., 0.], &p, n, 0.94, Kind::Soft(0));
                    if own == 0 { o.of("Gem").gem(add(at(z), [0., 0., -q * 1.80]), down, [q * 0.46; 2], q * 0.36, true) }
                }
            }
        });
    }
}

/// A turned knob from a neck `r` broad down to a flat end, `h` high.
pub fn knob(r: f32, h: f32) -> Vec<V2> {
    [[1., 0.], [1.12, 0.03], [1.12, 0.08], [0.86, 0.13], [0.72, 0.20], [0.80, 0.27], [1.10, 0.36], [1.30, 0.50], [1.34, 0.62], [1.22, 0.76], [0.98, 0.86], [0.74, 0.91], [0.74, 0.97], [0.62, 1.]].iter().map(|[a, b]| [a * r, b * h]).collect()
}

/// A stone in a gold setting: `y` out from a place, its wall reaching `deep` under that, so that it stands on whatever is there.
pub fn set(o: &mut Make, a: &Arm, at: V3, out: V3, r: f32, deep: f32) {
    let up = if out[2].abs() < 0.9 { [0., 0., 1.] } else { [1., 0., 0.] };
    o.of("Brass").turned(at, out, up, &[[r * 1.44, -deep], [r * 1.40, r * 0.06], [r * 1.30, r * 0.22], [r * 1.12, r * 0.28], [r * 0.98, r * 0.20], [r * 0.96, r * 0.02]], a.many(32, 14), 1., Kind::Soft(0));
    o.of("Gem").gem(add(at, mul(unit(out), r * 0.10)), out, [r; 2], r * 0.52, true);
}

/// A band round a haft: a ring between two lines, with pearls on a rich one.
pub fn band(m: &mut Body, s: &Stem, z: f32, a: &Arm, fine: usize) {
    let n = a.many(40, 10);
    m.held = 0.4;
    // From far off its three rolls are one.
    if a.detail < 0.5 { s.collar(m, z - 0.0055, &[[-0.0006, 0.], [0.0018, 0.0006], [0.0016, 0.0028], [0.0036, 0.0055], [0.0016, 0.0082], [0.0018, 0.0104], [-0.0006, 0.0110]], n, Kind::Soft(0)) } else { s.collar(m, z - 0.0055, &[[-0.0006, 0.], [0.0014, 0.0002], [0.0021, 0.0012], [0.0014, 0.0023], [0.0013, 0.0030], [0.0030, 0.0040], [0.0036, 0.0055], [0.0030, 0.0070], [0.0013, 0.0080], [0.0014, 0.0087], [0.0021, 0.0098], [0.0014, 0.0108], [-0.0006, 0.0110]], n, Kind::Soft(0)) }
    if fine == 2 { for q in [-1f32, 1.] { s.pearls(m, z + q * 0.0086, 0.0018, a.many(18, 8)) } }
}

/// A strap of steel down the side of a haft from a head, with a pointed end and its rivets, on both flats.
/// Down to `under` something hangs over it, and no rivet is there.
pub fn langets(o: &mut Make, s: &Stem, a: &Arm, from: f32, to: f32, wide: f32, under: f32) {
    let trim: &'static str = if a.fine() == 0 { "Iron" } else { "Brass" };
    let (long, t) = (from - to, 0.0019f32);
    for side in [-1f32, 1.] {
        let m = o.of("Steel");
        let (n, k) = (a.many(26, 8), 8usize);
        // A clean taper to a pointed end.
        let point = (wide * 1.5 / long).min(0.3);
        let mut xs = steps(0., 1. - point, n - 7);
        xs.extend(steps(1. - point, 1., 7).into_iter().skip(1));
        let n = xs.len() - 1;
        let rows: Vec<Vec<V3>> = (0..=n).map(|i| {
            let x = xs[i];
            let z = from - long * x;
            let w = wide * mix(1.18, 0.84, x.min(1. - point) / (1. - point)) * if x > 1. - point { (1. - ((x - 1. + point) / point).powf(1.6)).max(0.) } else { 1. };
            (0..=k).map(|j| {
                // Its bevel is as broad all the way down, or light on it would jump where it narrows.
                let edge = (0.0015f32).min(w * 0.4);
                let q = [-w, -w + edge * 0.12, -w + edge, -w * 0.35, 0., w * 0.35, w - edge, w - edge * 0.12, w][j];
                let [rx, _] = (s.half)(z);
                let c = (q / rx).clamp(-0.98, 0.98);
                let lift = if j == 0 || j == k { -0.0008 } else if j == 1 || j == k - 1 { t * 0.45 } else { t };
                s.at(z, side * (PI / 2. + c.asin()), lift * if i == n { -0.4 } else { 1. })
            }).collect()
        }).collect();
        m.patch(&rows, false, Kind::Angle, Lay::Flat([-side, 0., 0.], [0., 0., 1.]), &|_| [0., side, 0.]);
        let first = ((under + if under > 0. { 0.007 } else { 0. }) / long).max(0.12);
        if first > 0.82 { continue }
        let many = ((long * (0.94 - first) / 0.050) as usize).clamp(2, 5);
        for i in 0..many {
            let z = from - long * mix(first, 0.82, i as f32 / (many - 1) as f32);
            let p = s.at(z, side * PI / 2., t);
            o.of(trim).dome(p, [0., side, 0.], 0.0034, 0.0022, a.many(12, 6));
        }
    }
}

/// A tassel hung from a ring round the pole: threads that fall in locks, no two as long.
pub fn tassel(o: &mut Make, s: &Stem, a: &Arm, z: f32, long: f32) {
    let n = a.many(58, 16);
    let top = s.at(z, 0., 0.);
    o.lies.push(("Cloth", [0., 0., top[2]], [0., 0., -1.]));
    let c = o.of("Cloth");
    s.collar(c, z, &[[-0.0004, 0.], [0.0034, 0.001], [0.0044, 0.006], [0.0034, 0.011], [-0.0004, 0.012]], a.many(28, 10), Kind::Soft(0));
    // A thick skirt under the threads, so that nothing shows between them.
    let round = a.many(30, 10);
    let rows: Vec<Vec<V3>> = (0..=7).map(|k| { let x = k as f32 / 7.; (0..round).map(|i| { let t = i as f32 / round as f32 * TAU; let rough = ((i * 29) % 11) as f32 / 11.; let mut p = s.at(z + 0.004, t, 0.0008 + 0.0046 * (PI * (x * 1.2).min(1.)).sin() + 0.0050 * x + 0.0010 * (i % 2) as f32 * x); p[2] = z + 0.004 - long * (0.70 + 0.16 * rough) * x; p }).collect() }).collect();
    c.patch(&rows, true, Kind::Soft(0), Lay::Strip, &|p| [p[0], p[1], 0.]);
    for i in 0..n {
        let t = i as f32 / n as f32 * TAU;
        let odd = |k: usize| ((i * k) % 97) as f32 / 97.;
        let (wild, lean, part) = (odd(7919), odd(31) - 0.5, odd(57));
        let lock = ((i / 5) * 37 % 11) as f32 / 11. - 0.5;
        let (p, q) = (s.at(z + 0.004, t, 0.0012 + 0.0016 * part), s.at(z + 0.004, t, 0.012));
        let out = unit(sub(q, p));
        let side = [-out[1], out[0], 0.];
        let l = long * (0.66 + 0.36 * wild);
        let line: Vec<V3> = (0..=6).map(|k| { let x = k as f32 / 6.; let r = 0.0040 * (PI * (x * 1.3).min(1.)).sin() + 0.009 * x * part + 0.0022 * (x * 5. + 6. * wild).sin() * x; let w = 0.010 * lock * x * x + 0.004 * lean * x + 0.0018 * (x * 7. + 9. * part).sin() * x; add(add(add(p, mul(out, r)), mul(side, w)), [0., 0., -l * x]) }).collect();
        c.bar(&line, &|k| 0.00140 * (1. - 0.55 * k), 3);
    }
}
