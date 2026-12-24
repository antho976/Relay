//! Metal that sweeps out of what it is on: horns, thorns, leaves, flames and wings, each a blade with a keel, a raised rim and a
//! sharp edge drawn along a line that bends; and the crests, clasps and wings such blades are put together into, round a gem.
//! Its own axes: x right, y up, z out of what it is mounted on.

use super::loft::{Edge, Skin};
use relay_mesh::math::{add, cross, mul, sub, unit, V3};
use serde::Serialize;

pub const BLADES: &[&str] = &["horn", "thorn", "leaf", "flame", "sickle", "feather", "crescent", "spike"];
pub const KINDS: &[&str] = &["crest", "wings", "wing", "horns", "pauldron", "clasp", "thorns", "flames", "star", "crescent"];
pub const GEMS: &[&str] = &["oval", "round", "drop", "kite", "none"];
pub const MATS: &[&str] = &["Metal", "Gem"];

/// One blade: how it goes, how broad it is on either side of its keel, and how high that stands.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Blade {
    pub kind: String,
    pub long: f64,
    pub wide: f64,
    /// How high its keel stands.
    pub high: f64,
    /// Degrees: the way it starts (0 up, 90 to the right), how far it turns on its way, how far out of the plane it starts and ends.
    pub turn: f64,
    pub bend: f64,
    pub lift: [f64; 2],
    pub twist: f64,
    /// How far it is turned about its own line all along.
    pub roll: f64,
    pub barbs: u32,
    pub at: [f64; 3],
    /// Its line and its outline, when they are drawn.
    pub spine: Vec<[f64; 3]>,
    pub outline: Vec<[f64; 2]>,
    pub mirror: bool,
    pub fine: f64,
}

/// Blades round a gem.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Cluster {
    pub kind: String,
    /// Across, or how tall when that is more.
    pub size: f64,
    pub gem: String,
    pub many: u32,
    /// How far its tips stand off, degrees more or less than usual.
    pub lift: f64,
    pub high: f64,
    pub fine: f64,
}

/// How broad each kind is along its way, 0 its root and 1 its tip.
fn broad(kind: &str, t: f32) -> f32 {
    let tip = |p: f32| (1. - t).max(0.).powf(p);
    match kind {
        "horn" => tip(0.72),
        "thorn" => tip(1.05),
        "spike" => (0.62 + 0.9 * t).min(1.) * ((1. - t) / 0.72).clamp(0., 1.).powf(0.9),
        "leaf" => (0.34 + 0.66 * (t / 0.36).clamp(0., 1.).powf(0.8)) * ((1. - t) / 0.64).clamp(0., 1.).powf(0.85),
        "flame" => (0.4 + 0.6 * (t / 0.3).clamp(0., 1.)) * ((1. - t) / 0.7).clamp(0., 1.).powf(0.8),
        "sickle" => (0.6 + 0.4 * (t / 0.45).clamp(0., 1.)) * (1. - ((t - 0.45) / 0.55).max(0.).powf(1.7)).max(0.),
        "feather" => (0.5 + 0.5 * (t / 0.3).clamp(0., 1.)) * (1. - ((t - 0.6) / 0.4).max(0.).powf(2.6)).max(0.).powf(0.6),
        _ => (t * std::f32::consts::PI).sin().max(0.).powf(0.8),
    }
}

/// What a kind is when nothing else is said: how broad and how high for its length, how far it bends, how it lifts, and how much of its breadth is before its keel.
fn usual(kind: &str) -> (f64, f64, f64, [f64; 2], f32) {
    match kind {
        "horn" => (0.24, 0.1, 55., [10., 45.], 0.5),
        "thorn" => (0.26, 0.11, 12., [15., 30.], 0.5),
        "spike" => (0.17, 0.07, 0., [8., 14.], 0.5),
        "leaf" => (0.34, 0.075, 18., [14., 34.], 0.5),
        "flame" => (0.28, 0.08, 46., [12., 36.], 0.5),
        "sickle" => (0.2, 0.055, 42., [12., 34.], 0.36),
        "feather" => (0.19, 0.03, 16., [8., 16.], 0.38),
        _ => (0.13, 0.05, 250., [0., 0.], 0.5),
    }
}

impl Blade {
    pub fn new(kind: &str, long: f64) -> Blade {
        let (w, h, bend, lift, _) = usual(kind);
        Blade { kind: kind.into(), long, wide: w * long, high: h * long, turn: 0., bend, lift, twist: 0., roll: 0., barbs: 0, at: [0.; 3], spine: Vec::new(), outline: Vec::new(), mirror: false, fine: 1. }
    }

    /// Its line with the way out at each place, evenly spaced: from its root to its tip.
    fn line(&self, n: usize) -> Vec<(V3, V3)> {
        let at = self.at.map(|x| x as f32);
        if self.spine.len() > 1 {
            let p: Vec<V3> = self.spine.iter().map(|p| p.map(|x| x as f32)).collect();
            let p = super::loft::even(&super::loft::curve(&p, 12), n);
            return (0..n).map(|i| {
                let w = unit(sub(p[(i + 1).min(n - 1)], p[i.saturating_sub(1)]));
                (add(at, p[i]), unit(sub([0., 0., 1.], mul(w, w[2]))))
            }).collect();
        }
        let step = self.long as f32 / (n - 1) as f32;
        let mut p = at;
        (0..n).map(|i| {
            let t = i as f32 / (n - 1) as f32;
            // A flame turns the one way and then the other; the others more and more towards their tips.
            let turned = match self.kind.as_str() { "flame" => (t * 5.4).sin() * 0.75 + t * 0.35, "crescent" => t - 0.5, _ => t * 0.55 + t * t * 0.45 };
            let a = (self.turn + self.bend * turned as f64).to_radians() as f32;
            let e = (self.lift[0] + (self.lift[1] - self.lift[0]) * t as f64).to_radians() as f32;
            let flat = [a.sin(), a.cos(), 0.];
            let w = add(mul(flat, e.cos()), [0., 0., e.sin()]);
            let out = add(mul(flat, -e.sin()), [0., 0., e.cos()]);
            let here = p;
            p = add(p, mul(w, step));
            (here, out)
        }).collect()
    }

    /// Half its breadth to either side of its keel at each of its places: left of the way it goes, and right.
    fn sides(&self, ts: &[f32], line: &[(V3, V3)]) -> Vec<[f32; 2]> {
        if self.outline.len() > 2 {
            let o: Vec<[f32; 2]> = self.outline.iter().map(|p| p.map(|x| x as f32)).collect();
            let n = line.len();
            return (0..n).map(|i| {
                let (p, w) = (line[i].0, unit(sub(line[(i + 1).min(n - 1)].0, line[i.saturating_sub(1)].0)));
                let s = { let l = w[0].hypot(w[1]).max(1e-6); [w[1] / l, -w[0] / l] };
                [-1f32, 1.].map(|k| (0..o.len()).filter_map(|j| {
                    let (a, b) = (o[j], o[(j + 1) % o.len()]);
                    let (d, e) = ([s[0] * k, s[1] * k], [b[0] - a[0], b[1] - a[1]]);
                    let den = d[0] * e[1] - d[1] * e[0];
                    if den.abs() < 1e-9 { return None }
                    let r = [a[0] - p[0], a[1] - p[1]];
                    let (t, u) = ((r[0] * e[1] - r[1] * e[0]) / den, (r[0] * d[1] - r[1] * d[0]) / den);
                    (t > 0. && (0. ..=1.).contains(&u)).then_some(t)
                }).reduce(f32::min).unwrap_or(0.))
            }).collect();
        }
        let fore = usual(&self.kind).4;
        ts.iter().map(|t| { let w = broad(&self.kind, *t) * self.wide as f32; [w * (1. - fore), w * fore] }).collect()
    }

    /// Its skin put into `to`, its mirror image too if it has one.
    pub fn onto(&self, to: &mut Skin) {
        let mut one = Skin::default();
        one.rub = to.rub;
        self.drawn(&mut one);
        to.add(&one, |p| p);
        if self.mirror { to.add(&mirrored(&one), |p| p) }
    }

    fn drawn(&self, to: &mut Skin) {
        let bent = (self.bend.abs() + (self.lift[1] - self.lift[0]).abs() + self.twist.abs()) as f32;
        let n = (((12. + bent / 9.) * self.fine as f32).round() as usize).clamp(6, 96) + if self.outline.len() > 2 { self.outline.len() * 6 } else { 0 };
        // Closer together where its outline turns: at a round tip, at the shoulder of a leaf.
        const FINE: usize = 160;
        let dense = self.line(FINE + 1);
        let own = |i: usize| if self.outline.len() > 2 { 0. } else { broad(&self.kind, i as f32 / FINE as f32) };
        let mut far = vec![0f32];
        for i in 0..FINE { far.push(far[i] + 1. / FINE as f32 + 0.55 * (own(i + 1) - own(i)).abs()) }
        let mut ts: Vec<f32> = (0..n).map(|i| {
            let x = far[FINE] * i as f32 / (n - 1) as f32;
            let k = far.partition_point(|f| *f < x).clamp(1, FINE);
            ((k - 1) as f32 + ((x - far[k - 1]) / (far[k] - far[k - 1])).clamp(0., 1.)) / FINE as f32
        }).collect();
        // A corner somebody drew is a corner: a place just before it and one just after, for it may be a step.
        if self.outline.len() > 2 {
            for q in &self.outline {
                let q = [q[0] as f32, q[1] as f32];
                let near = (0..FINE).map(|i| {
                    let (a, b) = (dense[i].0, dense[i + 1].0);
                    let d = [b[0] - a[0], b[1] - a[1]];
                    let k = (((q[0] - a[0]) * d[0] + (q[1] - a[1]) * d[1]) / (d[0] * d[0] + d[1] * d[1]).max(1e-12)).clamp(0., 1.);
                    ((a[0] + d[0] * k - q[0]).hypot(a[1] + d[1] * k - q[1]), (i as f32 + k) / FINE as f32)
                }).min_by(|a, b| a.0.total_cmp(&b.0)).map_or(0., |x| x.1);
                ts.extend([near - 0.002, near + 0.002].into_iter().filter(|t| (0.002..0.998).contains(t)));
            }
            ts.sort_by(f32::total_cmp);
            ts.dedup_by(|a, b| *a - *b < 1e-3);
        }
        let n = ts.len();
        let line: Vec<(V3, V3)> = ts.iter().map(|t| {
            let x = t * FINE as f32;
            let i = (x as usize).min(FINE - 1);
            let ((a, u), (b, w), k) = (dense[i], dense[i + 1], x - i as f32);
            (add(mul(a, 1. - k), mul(b, k)), unit(add(mul(u, 1. - k), mul(w, k))))
        }).collect();
        let sides = self.sides(&ts, &line);
        let most = sides.iter().map(|s| s[0] + s[1]).fold(1e-6, f32::max);
        let high = self.high as f32;
        // Its rim is as broad all along, but where it runs out into the tip.
        let rim = (most * 0.11).min(self.long as f32 * 0.03);
        let feather = self.kind == "feather";
        let rings: Vec<Vec<V3>> = (0..n).map(|i| {
            let (p, out) = line[i];
            let w = unit(sub(line[(i + 1).min(n - 1)].0, line[i.saturating_sub(1)].0));
            let (sn, cs) = ((self.twist as f32 * ts[i] + self.roll as f32).to_radians()).sin_cos();
            let (u0, s0) = (out, cross(out, w));
            let (u, s) = (add(mul(u0, cs), mul(s0, sn)), sub(mul(s0, cs), mul(u0, sn)));
            let [r, l] = sides[i];
            let share = ((r + l) / most).min(1.);
            // The root is rounded off: it goes into what it stands on.
            let root = if self.spine.len() > 1 || self.kind == "crescent" { 1. } else { (ts[i] / 0.06).min(1.).sqrt() };
            let h = high * share.powf(0.75) * root;
            let half = |side: f32, w: f32| -> Vec<V3> {
                let edge = (rim.min(w * 0.4) / w.max(1e-6)).min(0.4);
                let lip = if feather { 0.16 } else { 0.3 };
                let at = |x: f32, y: f32| add(p, add(mul(s, side * w * root * (1. - x)), mul(u, h * y)));
                let mut v = vec![at(0., 0.03), at(edge * 0.42, lip), at(edge, lip * 1.02), at(edge * 1.4, lip * 0.55)];
                for (x, y) in [(0.3f32, 0.13f32), (0.62, 0.36), (0.86, 0.7)] { v.push(at(edge * 1.4 + (1. - edge * 1.4) * x, lip * 0.55 + (1. - lip * 0.55) * y)) }
                v
            };
            let mut ring = half(1., r);
            ring.push(add(p, mul(u, h)));
            ring.extend(half(-1., l).into_iter().rev());
            // Its back is a shallow bow.
            for x in [-0.86f32, -0.4, 0.4, 0.86] { ring.push(add(p, sub(mul(s, x * root * if x < 0. { l } else { r }), mul(u, h * 0.22 * (1. - x * x).max(0.) + h * 0.04)))) }
            ring
        }).collect();
        let mut all = Vec::with_capacity(n + 1);
        // Shut behind its root, whatever way it goes.
        let first = &rings[0];
        let mid = mul(first.iter().fold([0.; 3], |s, p| add(s, *p)), 1. / first.len() as f32);
        all.push(vec![mid; first.len()]);
        all.extend(rings);
        if let Some(last) = all.last_mut() { let p = line[n - 1].0; last.iter_mut().for_each(|q| *q = p) }
        to.rings(&all, true, false, Edge::Plain);
        for k in 0..self.barbs {
            // Thorns out of its outer edge, each lying along it and turning away.
            let t = 0.24 + 0.5 * (k as f32 + 0.5) / self.barbs as f32;
            let i = (t * (n - 1) as f32) as usize;
            let (p, out) = line[i];
            let w = unit(sub(line[i + 1].0, line[i].0));
            let s = cross(out, w);
            // The outer side is the one it bends away from.
            let side = if self.bend >= 0. { -1. } else { 1. };
            let [r, l] = sides[i];
            let long = self.long as f32 * 0.24 * (1. - 0.45 * t);
            let from = add(p, mul(s, side * 0.45 * if side > 0. { r } else { l }));
            let toward = unit(add(w, mul(s, side * 0.55)));
            let spine: Vec<[f64; 3]> = (0..5).map(|j| { let x = j as f32 / 4.; add(from, add(mul(toward, long * x), add(mul(s, side * long * 0.32 * x * x), mul(out, long * 0.12 * x)))).map(f64::from) }).collect();
            Blade { spine, wide: long as f64 * 0.34, high: self.high * 0.55, barbs: 0, kind: "thorn".into(), long: long as f64, mirror: false, outline: Vec::new(), twist: 0., at: [0.; 3], ..self.clone() }.drawn(to);
        }
    }
}

/// The other side of a skin, its faces turned to look out again.
fn mirrored(s: &Skin) -> Skin { s.flipped(|p| [-p[0], p[1], p[2]]) }

/// A stone in its bezel: how far it reaches right and up.
pub fn gem(kind: &str, r: f32, at: V3, metal: &mut Skin, stone: &mut Skin, fine: f32) {
    let n = ((22. * fine) as usize).clamp(12, 64);
    let around = |k: f32| -> Vec<[f32; 2]> {
        (0..n).map(|i| {
            let (s, c) = ((i as f32 + 0.5) / n as f32 * std::f32::consts::TAU).sin_cos();
            match kind {
                "round" => [c * r * k, s * r * k],
                // A drop points up, a kite up and down.
                "drop" => { let p = s.max(0.).powi(4); [c * r * 0.78 * k * (1. - 0.45 * p), s * r * k * (1. + 0.42 * p)] }
                "kite" => { let l = (c.abs() / 0.68 + s.abs() / 1.35).recip(); let round = 0.86; let q = l * round + (1. - round); [c * r * k * q, s * r * k * q] }
                _ => [c * r * 0.76 * k, s * r * 1.12 * k],
            }
        }).collect()
    };
    let ring = |k: f32, z: f32| -> Vec<V3> { around(k).iter().map(|p| add(at, [p[0], p[1], z * r])).collect() };
    // The bezel: up its outside, over a rolled lip, down to the stone.
    metal.rings(&[ring(1.42, -0.12), ring(1.4, 0.1), ring(1.27, 0.2), ring(1.24, 0.34), ring(1.17, 0.43), ring(1.06, 0.42), ring(0.99, 0.3), ring(0.97, 0.12)], true, false, Edge::Plain);
    // The stone: a girdle, a crown of facets, a table that bows a little.
    let hard = Edge::Smooth;
    let mut all = vec![ring(1., 0.12), ring(0.985, 0.36)];
    for (k, z) in [(0.9f32, 0.52f32), (0.76, 0.64), (0.58, 0.74), (0.38, 0.8), (0.18, 0.83)] { all.push(ring(k, z)) }
    stone.rings(&all, true, false, hard);
    stone.cap(&ring(0.18, 0.83), [0., 0., 1.], hard);
}

impl Cluster {
    /// Its blades, from the hindmost to the foremost, all of a size of 1.
    fn blades(&self) -> Vec<Blade> {
        let mut all: Vec<Blade> = Vec::new();
        let many = |usual: u32| if self.many > 0 { self.many } else { usual };
        let mut put = |kind: &str, long: f64, turn: f64, bend: f64, at: [f64; 3], f: &dyn Fn(&mut Blade)| {
            let mut b = Blade { turn, bend, at, mirror: at[0].abs() > 1e-9 || (turn.abs() > 1e-9 && (turn - 180.).abs() > 1e-9), ..Blade::new(kind, long) };
            f(&mut b);
            all.push(b);
        };
        let plain = |_: &mut Blade| {};
        match self.kind.as_str() {
            "crest" => {
                let n = many(4);
                for i in (0..n).rev() {
                    let x = (i as f64 + 1.) / n as f64;
                    put(if i % 2 == 0 { "sickle" } else { "horn" }, 0.74 - 0.34 * x, 14. + 72. * x, -34. - 18. * x, [0.03 + 0.07 * x, 0.02 - 0.05 * x, 0.02 * (1. - x)], &|b: &mut Blade| { b.wide *= 1.15; if i % 2 == 0 { b.barbs = 1 } });
                }
                put("leaf", 0.3, 148., 40., [0.03, -0.04, 0.012], &plain);
                put("leaf", 0.36, 180., 0., [0., -0.03, 0.02], &plain);
                put("spike", 0.92, 0., 0., [0., 0., 0.03], &|b: &mut Blade| { b.lift = [4., 10.]; b.wide = 0.15; });
            }
            "wings" | "wing" => {
                let n = many(6);
                for row in 0..2u32 {
                    let k = if row == 0 { n } else { n.div_ceil(2) + 1 };
                    for i in (0..k).rev() {
                        let x = i as f64 / (k.max(2) - 1) as f64;
                        let long = (if row == 0 { 0.62 } else { 0.34 }) * (0.62 + 0.38 * (x * 2.6 + 0.35).sin().abs());
                        put("sickle", long, 34. + 82. * x, -38. + 10. * x, [0.05 + 0.05 * (1. - x), 0.05 - 0.12 * x, 0.012 + 0.016 * row as f64 + 0.012 * (1. - x)], &|b: &mut Blade| { b.wide *= 1.12; b.lift = [10., 26. + 10. * (1. - x)]; });
                    }
                }
                put("horn", 0.7, 26., -46., [0.05, 0.05, 0.036], &|b: &mut Blade| { b.wide *= 0.72; b.high *= 1.2; });
                if self.kind == "wings" { put("leaf", 0.42, 180., 0., [0., -0.03, 0.03], &plain); put("thorn", 0.2, 152., 24., [0.03, -0.05, 0.02], &plain); }
            }
            "horns" => {
                put("sickle", 0.4, 98., -40., [0.06, 0., 0.008], &plain);
                put("horn", 0.86, 62., -118., [0.05, 0.02, 0.02], &|b: &mut Blade| { b.wide *= 0.86; b.lift = [14., 34.]; b.barbs = many(3).min(6); });
                put("thorn", 0.24, 24., -20., [0.04, 0.06, 0.03], &plain);
                put("leaf", 0.26, 140., 34., [0.04, -0.04, 0.02], &plain);
                put("leaf", 0.4, 180., 0., [0., -0.03, 0.03], &plain);
            }
            "pauldron" => {
                let n = many(5);
                for i in (0..n).rev() {
                    let x = i as f64 / (n.max(2) - 1) as f64;
                    put("sickle", 0.78 - 0.3 * x, 38. + 96. * x, -40. - 14. * x, [0.02, 0.04 - 0.1 * x, 0.012 + 0.02 * (1. - x)], &|b: &mut Blade| { b.wide *= 1.3; b.lift = [16., 44.]; if i % 2 == 0 { b.barbs = 1 } });
                }
                put("horn", 0.56, 8., 40., [-0.02, 0.06, 0.034], &|b: &mut Blade| b.lift = [22., 60.]);
                put("leaf", 0.3, -100., 30., [-0.05, -0.02, 0.02], &plain);
                put("leaf", 0.36, 186., 14., [0., -0.05, 0.026], &plain);
            }
            "clasp" => {
                let n = many(3);
                for i in (0..n).rev() {
                    let x = i as f64 / (n.max(2) - 1) as f64;
                    put("sickle", 0.5 - 0.12 * x, 72. + 40. * x, if i % 2 == 0 { -44. } else { 40. }, [0.05, 0.03 - 0.06 * x, 0.012 + 0.012 * (1. - x)], &|b: &mut Blade| b.wide *= 1.2);
                }
                put("flame", 0.3, 24., -30., [0.03, 0.05, 0.03], &plain);
                put("leaf", 0.32, 152., 26., [0.04, -0.05, 0.022], &plain);
                put("spike", 0.62, 180., 0., [0., -0.04, 0.03], &|b: &mut Blade| b.wide = 0.14);
                put("spike", 0.3, 0., 0., [0., 0.04, 0.034], &|b: &mut Blade| b.wide = 0.1);
            }
            "thorns" => {
                let n = many(5);
                for i in 0..n {
                    let x = i as f64 / (n.max(2) - 1) as f64;
                    put("thorn", 0.5 - 0.2 * (x * 7.).sin().abs(), 18. + 150. * x, if i % 2 == 0 { -40. } else { 24. }, [0.05, 0.05 - 0.1 * x, 0.01 + 0.006 * (i % 2) as f64], &|b: &mut Blade| b.lift = [18., 46.]);
                }
                put("spike", 0.56, 0., 0., [0., 0.03, 0.02], &plain);
                put("spike", 0.44, 180., 0., [0., -0.03, 0.02], &plain);
            }
            "flames" => {
                let n = many(4);
                for i in (0..n).rev() {
                    let x = (i as f64 + 0.5) / n as f64;
                    put("flame", 0.66 - 0.28 * x, 10. + 104. * x, if i % 2 == 0 { -52. } else { 44. }, [0.04, 0.03 - 0.08 * x, 0.02 * (1. - x)], &plain);
                }
                put("flame", 0.8, 0., 0., [0., 0.02, 0.03], &|b: &mut Blade| b.bend = 26.);
                put("leaf", 0.3, 180., 0., [0., -0.03, 0.02], &plain);
            }
            "crescent" => {
                put("crescent", 1.35, 90., 236., [-0.36, -0.12, 0.], &|b: &mut Blade| { b.wide = 0.15; b.high = 0.05; b.mirror = false; });
                put("spike", 0.4, 0., 0., [0., 0.02, 0.02], &plain);
                put("spike", 0.4, 180., 0., [0., -0.02, 0.02], &plain);
                put("spike", 0.3, 90., 0., [0.02, 0., 0.02], &plain);
            }
            _ => {
                let n = many(8).max(3);
                for i in 0..n {
                    let long = if i % 2 == 0 { 0.5 } else { 0.3 };
                    put("spike", long, 360. * i as f64 / n as f64, 0., [0., 0., 0.004 * ((i + 1) % 2) as f64], &|b: &mut Blade| { b.wide = 0.36 * long; b.mirror = false; b.lift = [4., 6.]; });
                }
            }
        }
        if self.kind == "wing" || self.kind == "pauldron" { all.iter_mut().for_each(|b| b.mirror = false) }
        all
    }

    pub fn parts(&self) -> [Skin; 2] {
        let (mut metal, mut stone) = (Skin::default(), Skin::default());
        let k = self.size;
        let mut blades = self.blades();
        for b in &mut blades {
            b.long *= k; b.wide *= k; b.high *= k * self.high;
            b.at = b.at.map(|x| x * k);
            b.lift = [b.lift[0], b.lift[1] + self.lift];
            b.fine = self.fine;
            b.onto(&mut metal);
        }
        // What they all come out of.
        let r = 0.075 * k as f32;
        let n = ((20. * self.fine) as usize).clamp(12, 64);
        let has = self.gem != "none" && self.kind != "crescent";
        let boss: Vec<[f32; 2]> = [[1.75f32, -0.1], [1.7, 0.2], [1.45, 0.46], [1.1, 0.6]].into_iter().chain((!has).then_some([[0.7, 0.72], [0.3, 0.8], [0., 0.82]]).into_iter().flatten()).map(|p| p.map(|x| x * r)).collect();
        if self.kind != "crescent" && self.kind != "star" { metal.turned([0., 0., 0.], [0., 0., 1.], [1., 0., 0.], &boss, n, 1.12, Edge::Plain) }
        if has { gem(&self.gem, r * 1.02, [0., 0., r * if self.kind == "star" { 0.5 } else { 0.5 }], &mut metal, &mut stone, self.fine as f32) }
        [metal, stone]
    }

    pub fn mats(&self) -> &'static [&'static str] { if self.gem == "none" || self.kind == "crescent" { &MATS[..1] } else { MATS } }
}

/// A wing, feather by feather: the long ones off its arm in a fan, shorter rows over their roots.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Wing {
    /// From its root to the end of its longest feather.
    pub long: f64,
    pub many: u32,
    pub rows: u32,
    /// 1 spread, 0 folded.
    pub open: f64,
    /// "feather" or "sickle".
    pub of: String,
    pub pair: bool,
    pub high: f64,
    pub fine: f64,
}

impl Wing {
    pub fn parts(&self) -> [Skin; 1] {
        let mut one = Skin::default();
        let k = self.long / 1.08;
        let mix = |a: f64, b: f64, t: f64| a + (b - a) * t;
        // Up from its root to the wrist, and out along the hand; folded, the wrist is high and the hand hangs.
        let o = self.open;
        let arm: Vec<[f64; 3]> = [[0., 0., 0.], [mix(0.1, 0.2, o), mix(0.24, 0.17, o), 0.03], [mix(0.2, 0.42, o), mix(0.36, 0.3, o), 0.035], [mix(0.25, 0.56, o), mix(0.2, 0.33, o), 0.015]].map(|p| p.map(|x| x * k)).to_vec();
        let line = super::loft::even(&super::loft::curve(&arm.iter().map(|p| p.map(|x| x as f32)).collect::<Vec<_>>(), 12), 65);
        let on = |s: f64| line[(s * 64.).round() as usize].map(f64::from);
        let n = self.many as f64;
        for row in 0..self.rows {
            let count = if row == 0 { self.many } else { ((n * (0.92 - 0.1 * row as f64)) as u32).max(3) };
            for i in 0..count {
                // 0 by the body, 1 the outermost.
                let x = i as f64 / (count - 1).max(1) as f64;
                let s = 0.06 + 0.9 * x.powf(0.92);
                let hand = ((x - 0.45) / 0.55).max(0.);
                let long = (0.34 + 0.34 * (x * 1.35).min(1.).powf(1.4) - 0.06 * hand * hand) * [1., 0.52, 0.32, 0.22][row.min(3) as usize];
                let turn = mix(188. - 22. * x, 172. - 34. * (x / 0.45).min(1.) - 72. * hand.powf(0.9), o);
                let p = on(s);
                let z = 0.006 * row as f64 + 0.004 * (1. - x);
                let b = Blade {
                    turn, bend: if self.of == "feather" { mix(6., 16., hand) } else { 30. }, lift: [4. + 3. * row as f64, -4. + 2. * row as f64], roll: -9., at: [p[0], p[1] - 0.004 * k, p[2] + z * k], fine: self.fine * if row > 1 { 0.6 } else { 0.8 },
                    wide: k * 0.115 * [1., 0.86, 0.72, 0.6][row.min(3) as usize] * (8. / n).clamp(0.45, 1.25), high: k * 0.013 * self.high, ..Blade::new(&self.of, long * k)
                };
                b.onto(&mut one);
            }
        }
        // The arm they stand on.
        Blade { spine: arm, wide: k * 0.075, high: k * 0.034 * self.high, long: k * 0.7, fine: self.fine, at: [0., 0., 0.02 * k], ..Blade::new("horn", k * 0.7) }.onto(&mut one);
        if self.pair { let m = mirrored(&one); one.add(&m, |p| p) }
        [one]
    }
}

impl Blade {
    pub fn parts(&self) -> [Skin; 1] { let mut s = Skin::default(); self.onto(&mut s); [s] }
}

#[cfg(test)]
mod tests {
    use super::*;
    use relay_mesh::math::dot;

    #[test]
    fn every_blade_is_closed_and_looks_outward() {
        for kind in BLADES {
            let m = Blade { barbs: 2, mirror: true, ..Blade::new(kind, 0.2) }.parts()[0].clone().mesh();
            let vol: f64 = m.tris().map(|t| { let [a, b, c] = t.map(|v| m.positions[v as usize]); dot(a, cross(b, c)) as f64 / 6. }).sum();
            assert!(vol > 0., "{kind} is inside out: {vol}");
            let mut sides: std::collections::HashMap<[u32; 2], i32> = Default::default();
            m.tris().for_each(|t| (0..3).for_each(|i| { let (a, b) = (t[i], t[(i + 1) % 3]); *sides.entry([a.min(b), a.max(b)]).or_default() += if a < b { 1 } else { -1 } }));
            assert!(sides.values().all(|n| *n == 0), "{kind} has open edges");
        }
    }

    #[test]
    fn an_outline_drawn_is_the_outline_there_is() {
        let outline = vec![[-0.02, 0.], [0.02, 0.], [0.05, 0.1], [0.03, 0.1], [0., 0.2], [-0.03, 0.08]];
        let b = Blade { outline, spine: vec![[0., 0., 0.], [0., 0.1, 0.], [0., 0.2, 0.]], ..Blade::new("leaf", 0.2) };
        let m = b.parts()[0].clone().mesh();
        let most = m.positions.iter().map(|p| p[0]).fold(0f32, f32::max);
        assert!((most - 0.05).abs() < 0.004, "{most}");
    }
}
