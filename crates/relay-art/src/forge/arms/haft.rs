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
}

impl<'a> Haft<'a> {
    pub fn new(a: &'a Arm, low: f32, high: f32, thick: f32) -> Haft<'a> {
        Haft { low, high, rx: thick * 0.56, ry: thick * 0.46, mid: &|_| [0., 0.], swell: &|_| 1., stuff: a.w("haft"), wrap: a.w("wrap"), hold: Vec::new(), head: high }
    }

    fn half(&self, z: f32) -> V2 { let k = (self.swell)(z); [self.rx * k, self.ry * k] }

    /// Its surface, for what is put round it.
    pub fn with<R>(&self, f: impl FnOnce(&Stem) -> R) -> R { f(&Stem { mid: self.mid, half: &|z| self.half(z), round: 0.92 }) }

    /// All of it: the pole, what is wound on it, its bands and its foot.
    pub fn draw(&self, a: &Arm, o: &mut Make) {
        let (fine, iron) = (a.fine(), self.stuff == "iron");
        let mat = if iron { "Iron" } else { "Wood" };
        let n = a.many(if fine == 2 { 32 } else { 20 }, 8);
        let held = |z: f32| self.hold.iter().any(|h| z > h[0] - 0.012 && z < h[1] + 0.012);
        let trim: &'static str = if fine == 0 { "Iron" } else { "Brass" };
        // Between what is wound and what is under the head there is room to carve.
        let top = self.hold.iter().map(|h| h[1]).fold(self.low, f32::max);
        let free = [top + 0.045, self.head - 0.05];
        let carved = fine == 2 && free[1] - free[0] > 0.08;
        let part = if carved { let l = free[1] - free[0]; if l > 0.75 { [free[1] - 0.42, free[1]] } else { free } } else { [0., 0.] };
        let mut zs = steps(self.low, self.high, a.many(((self.high - self.low) / 0.035) as usize, 6));
        if carved { zs.retain(|z| *z < part[0] - 0.004 || *z > part[1] + 0.004); zs.extend(steps(part[0], part[1], a.many(((part[1] - part[0]) / 0.0055) as usize, 10))); zs.sort_by(f32::total_cmp) }
        let turn = TAU / 0.10;
        self.with(|s| {
            let w = o.of(mat);
            w.held = 0.;
            s.draw(w, &zs, n, &|z, t| {
                if !carved || z < part[0] || z > part[1] { return 0. }
                let k = ease((z - part[0]) / 0.018) * ease((part[1] - z) / 0.018);
                // Four rounded strands that go up round it, a groove between two.
                let x = (t * 4. / TAU + z * turn * 4. / TAU / 4.).rem_euclid(1.);
                -0.0024 * k * (1. - (PI * x).sin().powf(0.55)) + 0.0005 * k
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
        let n = a.many(28, 10);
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
                    m.turned(at(z), [0., 0., -1.], [1., 0., 0.], &knob(q * 1.05, q * 2.7), n, 0.94, Kind::Angle);
                    let g = o.of("Gem");
                    g.gem(add(at(z), [0., 0., -q * 2.62]), [0., 0., -1.], [q * 0.55; 2], q * 0.42, true);
                }
            }
        });
    }
}

/// A turned knob from a neck `r` broad down to a flat end, `h` high.
pub fn knob(r: f32, h: f32) -> Vec<V2> {
    [[1., 0.], [1.12, 0.03], [1.12, 0.08], [0.86, 0.13], [0.72, 0.20], [0.80, 0.27], [1.10, 0.36], [1.30, 0.50], [1.34, 0.62], [1.22, 0.76], [0.98, 0.86], [0.74, 0.91], [0.74, 0.97], [0.62, 1.]].iter().map(|[a, b]| [a * r, b * h]).collect()
}

/// A band round a haft: a ring between two lines, with pearls on a rich one.
pub fn band(m: &mut Body, s: &Stem, z: f32, a: &Arm, fine: usize) {
    let n = a.many(28, 10);
    m.held = 0.4;
    s.collar(m, z - 0.0055, &[[-0.0006, 0.], [0.0014, 0.0002], [0.0021, 0.0012], [0.0014, 0.0023], [0.0013, 0.0030], [0.0030, 0.0040], [0.0036, 0.0055], [0.0030, 0.0070], [0.0013, 0.0080], [0.0014, 0.0087], [0.0021, 0.0098], [0.0014, 0.0108], [-0.0006, 0.0110]], n, Kind::Soft(0));
    if fine == 2 { for q in [-1f32, 1.] { s.pearls(m, z + q * 0.0086, 0.0018, a.many(18, 8)) } }
}

/// A strap of steel down the side of a haft from a head, with a pointed end and its rivets, on both flats.
pub fn langets(o: &mut Make, s: &Stem, a: &Arm, from: f32, to: f32, wide: f32) {
    let trim: &'static str = if a.fine() == 0 { "Iron" } else { "Brass" };
    let (long, t) = (from - to, 0.0019f32);
    for side in [-1f32, 1.] {
        let m = o.of("Steel");
        let (n, k) = (a.many(16, 6), 8usize);
        let rows: Vec<Vec<V3>> = (0..=n).map(|i| {
            let x = i as f32 / n as f32;
            let z = from - long * x;
            // A waist, then a spade end.
            let left = 1. - x;
            let w = wide * if left < 0.16 { (left / 0.16).max(0.).powf(0.6) * 1.12 } else { mix(1.12, 0.80, ease((left - 0.16) / 0.16)) * mix(1.25, 1., ease(x / 0.2)) };
            (0..=k).map(|j| {
                let q = [-1f32, -0.94, -0.72, -0.35, 0., 0.35, 0.72, 0.94, 1.][j];
                let [rx, _] = (s.half)(z);
                let c = (q * w / rx).clamp(-0.98, 0.98);
                let lift = if j == 0 || j == k { -0.0008 } else if j == 1 || j == k - 1 { t * 0.72 } else { t };
                let p = s.at(z, side * (PI / 2. + c.asin()), lift * if i == n { -0.4 } else { 1. });
                p
            }).collect()
        }).collect();
        m.patch(&rows, false, Kind::Angle, Lay::Flat([-side, 0., 0.], [0., 0., 1.]), &|_| [0., side, 0.]);
        let many = ((long / 0.055) as usize).clamp(2, 5);
        for i in 0..many {
            let z = from - long * (0.16 + 0.70 * i as f32 / (many - 1) as f32);
            let p = s.at(z, side * PI / 2., t);
            o.of(trim).dome(p, [0., side, 0.], 0.0034, 0.0022, a.many(12, 6));
        }
    }
}

/// A tassel hung from a ring round the pole: threads that fall and spread.
pub fn tassel(o: &mut Make, s: &Stem, a: &Arm, z: f32, long: f32) {
    let n = a.many(40, 12);
    let c = o.of("Cloth");
    s.collar(c, z, &[[-0.0004, 0.], [0.0034, 0.001], [0.0044, 0.006], [0.0034, 0.011], [-0.0004, 0.012]], a.many(24, 10), Kind::Soft(0));
    for i in 0..n {
        let t = i as f32 / n as f32 * TAU;
        let wild = ((i * 7919) % 97) as f32 / 97.;
        let (p, q) = (s.at(z + 0.004, t, 0.002), s.at(z + 0.004, t, 0.012));
        let out = unit(sub(q, p));
        let l = long * (0.80 + 0.25 * wild);
        let line: Vec<V3> = (0..=6).map(|k| { let x = k as f32 / 6.; add(add(p, mul(out, 0.006 * (PI * (x * 1.2).min(1.)).sin() + 0.010 * x * wild)), [0.004 * x * (wild - 0.5), 0.004 * x * (0.5 - wild), -l * x]) }).collect();
        c.bar(&line, &|k| 0.0021 * (1. - 0.45 * k), 5);
    }
}
