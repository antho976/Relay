//! Long weapons: spears, and halberds with their kin. A socket on the pole, a blade with a ridge down its middle, and
//! what stands out beside it.

use super::body::{ease, mix, steps, Body, Kind, Plate, Side, V2, Way};
use super::haft::{band, langets, set, tassel, Haft, STUFFS, WRAPS};
use super::{Arm, Make, Sort, Table};
use relay_mesh::math::V3;
use std::f32::consts::PI;

pub static SPEAR: Table = Table {
    weapon: "spear",
    nums: &[("long", 0.6, 6.), ("blade", 0.06, 0.9), ("wide", 0.012, 0.2), ("thick", 0.014, 0.05)],
    words: &[("haft", STUFFS), ("wrap", WRAPS), ("foot", &["spike", "cap"])],
    sorts: &[
        Sort { name: "leaf", also: &["spear", "hewing"], nums: &[2.05, 0.30, 0.062, 0.029], words: &["wood", "leather", "spike"] },
        Sort { name: "winged", also: &["boar", "lugged"], nums: &[1.95, 0.34, 0.066, 0.031], words: &["wood", "cord", "cap"] },
        Sort { name: "pike", also: &["long"], nums: &[3.40, 0.17, 0.026, 0.031], words: &["wood", "none", "spike"] },
        Sort { name: "javelin", also: &["throwing"], nums: &[1.30, 0.13, 0.036, 0.020], words: &["wood", "cord", "cap"] },
        Sort { name: "trident", also: &["fork"], nums: &[1.85, 0.30, 0.200, 0.030], words: &["wood", "leather", "spike"] },
    ],
    make: spear,
};

pub static HALBERD: Table = Table {
    weapon: "halberd",
    nums: &[("long", 0.9, 3.5), ("blade", 0.1, 0.9), ("wide", 0.03, 0.4), ("spike", 0., 0.6), ("thick", 0.018, 0.05)],
    words: &[("haft", STUFFS), ("wrap", WRAPS), ("foot", &["spike", "cap"])],
    sorts: &[
        Sort { name: "halberd", also: &["swiss"], nums: &[2.05, 0.270, 0.175, 0.36, 0.033], words: &["wood", "none", "spike"] },
        Sort { name: "poleaxe", also: &["pollaxe"], nums: &[1.75, 0.190, 0.135, 0.24, 0.032], words: &["wood", "leather", "spike"] },
        Sort { name: "glaive", also: &["naginata", "guandao"], nums: &[2.10, 0.520, 0.072, 0., 0.032], words: &["wood", "leather", "cap"] },
        Sort { name: "partisan", also: &["spontoon"], nums: &[2.05, 0.420, 0.110, 0., 0.031], words: &["wood", "none", "cap"] },
        Sort { name: "bill", also: &["hook", "voulge"], nums: &[2.00, 0.330, 0.090, 0.24, 0.032], words: &["wood", "none", "spike"] },
    ],
    make: halberd,
};

/// A blade along a line of its own with a ridge down it: at each share of its length the place of the ridge, how far it goes to its
/// lower (left) and upper (right) side, and half its thickness at the ridge.
pub struct Leaf<'a> {
    pub mid: &'a dyn Fn(f32) -> V2,
    pub left: &'a dyn Fn(f32) -> f32,
    pub right: &'a dyn Fn(f32) -> f32,
    pub thick: &'a dyn Fn(f32) -> f32,
    /// Straight up from it, or square to its own line.
    pub level: bool,
    pub ground: f32,
    /// How the flat goes from the ridge to the bevel: 0 straight, 1 hollow.
    pub hollow: f32,
    /// Whether the left side is ground too, or a back as thick as this share of the ridge.
    pub back: Option<f32>,
    pub us: Vec<f32>,
    pub room: Option<V2>,
    /// As [`Plate::leaf`].
    pub leaf: f32,
    pub kin: u8,
}

impl Leaf<'_> {
    pub fn draw(&self, o: &mut Body, across: usize, to: &dyn Fn(V3) -> V3) {
        let side = |u: f32| -> V2 {
            if self.level { return [1., 0.] }
            let (a, b) = ((self.mid)((u - 0.004).max(0.)), (self.mid)((u + 0.004).min(1.)));
            let (x, z) = (b[0] - a[0], b[1] - a[1]);
            let l = x.hypot(z).max(1e-9);
            [z / l, -x / l]
        };
        for (k, s) in [(0u8, -1f32), (1, 1.)] {
            let wide = |u: f32| if s < 0. { (self.left)(u) } else { (self.right)(u) }.max(1e-5);
            let at = |u: f32, v: f32| -> V2 { let (m, d) = ((self.mid)(u), side(u)); [m[0] + d[0] * s * wide(u) * v, m[1] + d[1] * s * wide(u) * v] };
            let blunt = if s < 0. { self.back } else { None };
            let half = |u: f32, v: f32| -> f32 { let t = (self.thick)(u); let end = blunt.unwrap_or(0.40); (t * (1. - (1. - end) * v) - t * self.hollow * 0.42 * (PI * v.powf(0.8)).sin()).max(0.0002) };
            let far = Some(if blunt.is_some() { Side::eased(0.0007) } else { Side::sharp(self.ground) });
            Plate { at: &at, half: &half, us: self.us.clone(), vs: steps(0., 1., across), sides: [None, None, None, far], room: self.room, leaf: self.leaf, kin: self.kin + k }.draw(o, to);
        }
    }
}

/// Stations from a root to a point, closer to its end.
pub fn along(n: usize) -> Vec<f32> { (0..=n).map(|i| { let x = i as f32 / n as f32; 1. - (1. - x).powf(1.35) }).collect() }

/// A leaf's outline: from `root` of its breadth, broadest at `at`, to a point.
fn leaf(u: f32, root: f32, at: f32, full: f32) -> f32 {
    if u < at { mix(root, 1., ease(u / at)) } else { let x = (u - at) / (1. - at); (1. - x.powf(full)).max(0.) }
}

/// Where a round socket goes over into a blade: a tongue that starts as round as that and ends in the ridge.
fn neck(m: &mut Body, z: f32, r: f32, high: f32, thick: f32, n: usize) {
    m.sweep(&super::body::line([0., 0., z - 0.002], [0., 0., z + high], 12), [1., 0., 0.], &|k| {
        let q = ease(k);
        super::body::oval(mix(r, 0.0010, ease(k.powf(0.86))), mix(r * 0.94, thick * 0.90, q), mix(1., 1.25, q), n)
    }, Kind::Soft(0), true);
}

/// A barbed head: two halves of one forging, each from the ridge to its edge and back to a barb. `(where its barbs are cut in, its point)`.
pub fn barbed(m: &mut Body, x: f32, [root, top]: V2, wide: f32, sweep: f32, thick: f32, n: usize) {
    for s in [-1f32, 1.] {
        let w = |v: f32| wide * (1. - v).max(0.).powf(0.80);
        let at = |u: f32, v: f32| -> V2 { [x + s * w(v) * u, mix(root, top, v) - sweep * u.powf(1.25) * (1. - v).powi(2)] };
        Plate { at: &at, half: &|u, v| mix(thick, thick * 0.36, u) * mix(1., 0.35, v), us: steps(0., 1., 4), vs: steps(0., 1., n), sides: [None, Some(Side::sharp((wide * 0.24).max(0.0034))), Some(Side::eased(0.0006)), Some(Side::eased(0.0002))], room: None, leaf: 0., kin: 3 }.draw(m, &|p| p);
    }
}

/// A socket on the pole from `z` up to where a blade begins, `h` high.
fn socket(o: &mut Make, a: &Arm, h: &Haft, z: f32, high: f32, neck: f32) {
    let fine = a.fine();
    let n = a.many(48, 10);
    let q = h.rx + 0.0022;
    let m = o.of("Steel");
    m.held = 0.;
    let p = [[q - 0.0016, 0.], [q + 0.0010, 0.0006], [q + 0.0016, 0.003], [q + 0.0010, 0.0065], [q, 0.008], [mix(q, neck, 0.30), high * 0.42], [mix(q, neck, 0.72), high * 0.70], [neck, high * 0.90], [neck, high]];
    m.turned([0., 0., z], [0., 0., 1.], [1., 0., 0.], &p, n, 0.94, Kind::Angle);
    // The rivet through it.
    for s in [-1f32, 1.] { o.of(if fine == 0 { "Iron" } else { "Brass" }).dome([0., s * q * 0.95, z + high * 0.22], [0., s, 0.], 0.0042, 0.0030, a.many(12, 6)) }
    if fine > 0 {
        let b = o.of("Brass");
        let r = |t: f32| mix(q, neck, ((t - 0.05) / 0.85).clamp(0., 1.)) + 0.0004;
        for t in if fine == 1 { vec![0.92f32] } else { vec![0.44, 0.92] } {
            let r = r(t);
            b.turned([0., 0., z + high * t - 0.006], [0., 0., 1.], [1., 0., 0.], &[[r - 0.002, 0.], [r + 0.0022, 0.001], [r + 0.0036, 0.0035], [r + 0.0022, 0.006], [r + 0.0052, 0.0085], [r + 0.0022, 0.011], [r - 0.002, 0.012]], n, 0.96, Kind::Angle);
        }
    }
}

fn pole<'a>(a: &'a Arm, low: f32, high: f32, head: f32) -> Haft<'a> {
    let (long, thick) = (a.n("long"), a.n("thick"));
    let reach = (long * 0.30).min(0.48);
    let hold = if a.w("wrap") == "none" { vec![] } else if long < 1.5 { vec![[-0.06, 0.09]] } else { vec![[-reach - 0.10, -reach + 0.10], [-0.10, 0.12]] };
    Haft { hold, head, ..Haft::new(a, low, high, thick) }
}

fn spear(a: &Arm, o: &mut Make) {
    let (long, blade, wide, thick, kind, fine) = (a.n("long"), a.n("blade"), a.n("wide") / 2., a.n("thick"), a.kind.as_str(), a.fine());
    let low = -long * if long < 1.5 { 0.48 } else { 0.44 };
    let tip = low + long;
    let sock = (blade * 0.55).clamp(0.075, 0.16);
    let z0 = tip - blade;
    let foot = z0 - sock;
    let h = pole(a, low, foot + sock * 0.22, foot - if fine > 0 { 0.05 } else { 0. } - if fine > 0 && kind != "javelin" { 0.17 } else { 0. });
    h.draw(a, o);
    h.foot(a, o, if a.w("foot") == "spike" { 0.085 } else { 0. });
    let neck = (thick * 0.36).min(wide * 0.9);
    socket(o, a, &h, foot, sock, neck);
    let t = (neck * 0.80).min(0.0085);
    if !matches!(kind, "trident" | "pike") { self::neck(o.of("Steel"), z0, neck, blade * 0.24, t * 0.94, a.many(28, 10)) }
    let m = o.of("Blade");
    let id = |p: V3| p;
    let room = (fine == 2).then_some([0.12f32, 0.62]);
    let us = along(a.many(26, 8));
    let edge = |k: f32| (wide * 0.30).min(0.0085) * k;
    let (n2, zz) = (a.many(5, 3), |u: f32| -> V2 { [0., z0 - 0.004 + (blade + 0.004) * u] });
    match kind {
        "trident" => {
            // One forging: a tine up the middle, and one bar bent up on either side of it, all drawn out to barbed points.
            let w = wide - 0.012;
            let head = 0.082f32;
            let deep = 0.046f32;
            let side_top = tip - blade * 0.10;
            let r = |k: f32| -> V2 { [mix(0.0092, 0.0052, k), mix(0.0100, 0.0050, k)] };
            for s in [-1f32, 1.] {
                // A quarter of an oval out and up, then straight.
                let mut l: Vec<V3> = (0..=a.many(16, 7)).map(|i| { let g = PI / 2. * i as f32 / a.many(16, 7) as f32; [s * w * g.sin().powf(0.92), 0., z0 + 0.006 + deep * (1. - g.cos())] }).collect();
                l.extend(steps(z0 + 0.006 + deep, side_top - head * 0.62, a.many(7, 3)).into_iter().skip(1).map(|z| [s * w, 0., z]));
                m.sweep(&l, [0., 1., 0.], &|k| { let [x, y] = r(k); super::body::oval(y, x * mix(1.25, 1., ease(k / 0.35)), 0.86, a.many(16, 8)) }, Kind::Soft(0), true);
            }
            m.sweep(&super::body::line([0., 0., z0 - 0.004], [0., 0., tip - head * 1.12 * 0.62], a.many(10, 4)), [0., 1., 0.], &|k| { let [x, y] = r(k); super::body::oval(y * 1.06, x * mix(1.35, 1.04, ease(k / 0.2)), 0.86, a.many(16, 8)) }, Kind::Soft(0), true);
            for (x, top, k) in [(0f32, tip, 1.12f32), (-w, side_top, 1.), (w, side_top, 1.)] { barbed(m, x, [top - head * k * 0.72, top], 0.0175 * k, head * k * 0.28, 0.0064, a.many(14, 6)) }
            if fine > 0 { o.of("Brass").turned([0., 0., z0 + 0.004], [0., -1., 0.], [0., 0., 1.], &[[0.0140, 0.006], [0.0140, 0.0098], [0.0120, 0.0112], [0.0098, 0.0112]], a.many(24, 10), 1., Kind::Angle); o.of("Brass").turned([0., 0., z0 + 0.004], [0., 1., 0.], [0., 0., 1.], &[[0.0140, 0.006], [0.0140, 0.0098], [0.0120, 0.0112], [0.0098, 0.0112]], a.many(24, 10), 1., Kind::Angle); for s in [-1f32, 1.] { if fine == 2 { o.of("Gem").gem([0., s * 0.0100, z0 + 0.004], [0., s, 0.], [0.0096; 2], 0.0052, true) } else { o.of("Steel").dome([0., s * 0.0098, z0 + 0.004], [0., s, 0.], 0.0094, 0.0034, a.many(16, 8)) } } }
        }
        "pike" => {
            // Four-square from its shoulder to its point.
            m.sweep(&super::body::line([0., 0., z0 - 0.002], [0., 0., tip], a.many(26, 9)), [1., 0., 0.], &|k| {
                let q = if k < 0.20 { mix(neck, wide * 1.04, ease(k / 0.20)) } else { wide * 1.04 * (1. - ((k - 0.20) / 0.80).powf(1.5)).max(0.006) };
                let sq = 1. + ease((k - 0.02) / 0.16);
                (0..16).map(|i| { let (s, c) = (i as f32 / 16. * PI * 2.).sin_cos(); [q * c.signum() * c.abs().powf(sq), q * 0.94 * s.signum() * s.abs().powf(sq)] }).collect()
            }, Kind::Angle, true);
        }
        _ => {
            let (at, full, root) = match kind { "winged" => (0.20, 1.75, 0.42), "javelin" => (0.24, 1.5, 0.40), _ => (0.30, 1.9, 0.34) };
            let side = |u: f32| wide * leaf(u, root * neck / (wide * root).max(neck), at, full).max(0.);
            Leaf { mid: &zz, left: &side, right: &side, thick: &|u| mix(t, 0.0012, u.powf(1.7)), level: true, ground: edge(1.), hollow: 0.6, back: None, us, room, leaf: 0.92, kin: 0 }.draw(m, n2, &id);
        }
    }
    if kind == "winged" {
        // Two lugs on the socket that stop a boar.
        let z = foot + sock * 0.52;
        let r = h.rx;
        for s in [-1f32, 1.] {
            // Broad where they leave it, drawn out and up to a blunt point.
            let at = |u: f32, v: f32| -> V2 { let x = mix(r * 0.5, 0.060, u); let c = z + 0.020 * u.powf(1.8); let w = mix(0.026, 0.0030, u.powf(0.62)); [s * x, c + (v - 0.5) * 2. * w] };
            Plate { at: &at, half: &|u, _| mix(r * 0.62, 0.0024, u.powf(0.45)), us: steps(0., 1., a.many(14, 5)), vs: steps(0., 1., a.many(6, 2)), sides: [None, Some(Side::eased(0.0010)), Some(Side::eased(0.0022)), Some(Side::eased(0.0022))], room: None, leaf: 0., kin: 1 }.draw(o.of("Steel"), &id);
        }
    }
    if fine > 0 && kind != "javelin" {
        h.with(|s| {
            langets(o, s, a, foot + 0.006, foot - 0.16, h.rx * 0.55);
            if fine == 2 { tassel(o, s, a, foot - 0.013, 0.15); band(o.of("Brass"), s, foot - 0.176, a, 2) }
        });
    }
    o.hands((long >= 1.5).then_some(-(long * 0.30).min(0.48)));
    o.point("tip", super::ROOT, [0., 0., tip], [0.; 3]);
}

fn halberd(a: &Arm, o: &mut Make) {
    let (long, blade, wide, point, kind, fine) = (a.n("long"), a.n("blade"), a.n("wide"), a.n("spike"), a.kind.as_str(), a.fine());
    let low = -long * 0.44;
    let tip = low + long;
    let id = |p: V3| p;
    let room = (fine == 2).then_some(if kind == "bill" { [0.16f32, 0.90] } else { [0.34, 0.84] });
    let blades = matches!(kind, "glaive" | "partisan");
    let reach = if blades { blade } else { blade * 0.62 + point };
    let sock = if blades { 0.13 } else { 0.10 };
    let z0 = tip - reach;
    let foot = z0 - sock;
    let down = if fine == 0 { 0.20 } else { 0.30 };
    let h = pole(a, low, if blades { foot + sock * 0.22 } else { z0 - 0.01 }, foot - down - 0.04);
    h.draw(a, o);
    h.foot(a, o, if a.w("foot") == "spike" { 0.09 } else { 0. });
    let neck = h.rx * 0.78;
    let us = along(a.many(30, 9));
    let n5 = a.many(5, 3);
    let q = h.rx + 0.0025;
    if blades { let r = neck.min(wide * 0.45); socket(o, a, &h, foot, sock, r); self::neck(o.of("Steel"), z0, r, blade * 0.20, if kind == "glaive" { 0.0054 } else { 0.0060 }, a.many(28, 10)) } else {
        // A square block that holds the axe, the beak and the point.
        let m = o.of("Steel");
        let n = a.many(48, 10);
        m.turned([0., 0., foot], [0., 0., 1.], [1., 0., 0.], &[[q - 0.002, 0.], [q + 0.0012, 0.0006], [q + 0.0020, 0.004], [q + 0.0008, 0.008], [q, 0.010], [q, sock * 0.96]], n, 0.94, Kind::Angle);
    }
    match kind {
        "glaive" => {
            // One edge, a back that is clipped to it, and a nib behind.
            let mid = |u: f32| -> V2 { [-wide * 0.10 * ease(u / 0.14) - wide * 0.55 * u.powf(2.6), z0 - 0.005 + blade * u] };
            let w = wide;
            let right = |u: f32| w * mix(0.17, 0.86, ease(u / 0.17)) * (1. + 0.22 * ease((u - 0.3) / 0.45)) * (1. - ((u - 0.60) / 0.40).max(0.).powf(2.1)).max(0.);
            let left = |u: f32| w * mix(0.17, 0.26, ease(u / 0.12)) * (1. - ((u - 0.80) / 0.20).max(0.).powf(1.6)).max(0.);
            Leaf { mid: &mid, left: &left, right: &right, thick: &|u| mix(0.0056, 0.0018, u.powf(1.2)), level: true, ground: 0.011, hollow: 0.25, back: Some(0.62), us, room: (fine == 2).then_some([0.14, 0.66]), leaf: 0.66, kin: 0 }.draw(o.of("Blade"), n5, &id);
            let at = |u: f32, v: f32| -> V2 { let c = [-wide * (0.16 + 0.74 * u), z0 + blade * (0.150 + 0.105 * u.powf(2.2))]; let k = (blade * (0.066 * (1. - u).powf(2.6) + 0.022 * (1. - u.powf(1.5)))).max(0.0005); [c[0], c[1] + (v - 0.5) * 2. * k] };
            Plate { at: &at, half: &|u, _| mix(0.0038, 0.0014, u), us: steps(0., 1., a.many(16, 5)), vs: steps(0., 1., 2), sides: [None, Some(Side::sharp(0.004)), Some(Side::sharp(0.004)), Some(Side::sharp(0.004))], room: None, leaf: 0., kin: 2 }.draw(o.of("Blade"), &id);
        }
        "partisan" => {
            let w = wide / 2.;
            let mid = |u: f32| -> V2 { [0., z0 - 0.005 + blade * u] };
            let side = |u: f32| (w * 0.72 * mix((neck / (w * 0.72)).min(0.45), 1., ease((u - 0.02) / 0.16)) * (1. - u.powf(1.55))).max(0.);
            Leaf { mid: &mid, left: &side, right: &side, thick: &|u| mix(0.0062, 0.0014, u.powf(1.3)), level: true, ground: 0.0075, hollow: 0.6, back: None, us, room: (fine == 2).then_some([0.24, 0.74]), leaf: 0.70, kin: 0 }.draw(o.of("Blade"), n5, &id);
            // Its two wings, curling up.
            for s in [-1f32, 1.] {
                let held = Way::new(&[[s * w * 0.30, z0 + blade * 0.015], [s * w * 0.30, z0 + blade * 0.155]]);
                let edge = Way::new(&[[s * w * 1.24, z0 + blade * 0.250], [s * w * 1.26, z0 + blade * 0.255]]);
                let lo = Way::new(&[[s * w * 0.30, z0 + blade * 0.015], [s * w * 0.85, z0 + blade * 0.045], [s * w * 1.20, z0 + blade * 0.130], [s * w * 1.24, z0 + blade * 0.250]]);
                let hi = Way::new(&[[s * w * 0.30, z0 + blade * 0.155], [s * w * 0.78, z0 + blade * 0.125], [s * w * 1.06, z0 + blade * 0.165], [s * w * 1.26, z0 + blade * 0.255]]);
                let at = |u: f32, v: f32| super::body::between(&held, &edge, &lo, &hi, u, v);
                Plate { at: &at, half: &|u, _| mix(0.0042, 0.0016, u), us: steps(0., 1., a.many(26, 7)), vs: steps(0., 1., a.many(4, 2)), sides: [None, None, Some(Side::sharp(0.0065)), Some(Side::sharp(0.0065))], room: None, leaf: 0., kin: 2 }.draw(o.of("Blade"), &id);
            }
        }
        _ => {
            let pol = kind == "poleaxe";
            let c = foot + sock * 0.52;
            let e = sock * 0.42;
            let x0 = q * 0.4;
            // ---- the axe, or the bill's hooked blade
            let (held, lo, hi, edge) = if kind == "halberd" {
                (Way::new(&[[x0, c - e], [x0, c + e]]),
                 Way::by(&[(0., [x0, c - e]), (0.16, [q * 1.3, c - e]), (0.45, [wide * 0.42, c - e * 1.05]), (0.75, [wide * 0.70, c - blade * 0.30]), (1., [wide * 0.86, c - blade * 0.50])]),
                 Way::by(&[(0., [x0, c + e]), (0.16, [q * 1.3, c + e]), (0.45, [wide * 0.42, c + e * 0.98]), (0.75, [wide * 0.72, c + blade * 0.26]), (1., [wide * 1.02, c + blade * 0.50])]),
                 Way::new(&[[wide * 0.86, c - blade * 0.50], [wide * 0.87, c - blade * 0.22], [wide * 0.90, c + blade * 0.06], [wide * 0.955, c + blade * 0.30], [wide * 1.02, c + blade * 0.50]]))
            } else if pol {
                (Way::new(&[[x0, c - e], [x0, c + e]]),
                 Way::by(&[(0., [x0, c - e]), (0.16, [q * 1.3, c - e * 0.96]), (0.50, [wide * 0.46, c - e * 0.72]), (0.78, [wide * 0.74, c - blade * 0.26]), (1., [wide * 0.92, c - blade * 0.50])]),
                 Way::by(&[(0., [x0, c + e]), (0.16, [q * 1.3, c + e * 0.96]), (0.50, [wide * 0.46, c + e * 0.72]), (0.78, [wide * 0.74, c + blade * 0.26]), (1., [wide * 0.92, c + blade * 0.50])]),
                 Way::new(&[[wide * 0.92, c - blade * 0.50], [wide * 0.98, c - blade * 0.22], [wide, c], [wide * 0.98, c + blade * 0.22], [wide * 0.92, c + blade * 0.50]]))
            } else {
                // A bill: a broad cutting blade whose top bends over into a hook.
                let b = blade;
                (Way::new(&[[x0, c - e], [x0, c + e]]),
                 Way::by(&[(0., [x0, c - e]), (0.14, [q * 1.3, c - e]), (0.32, [wide * 0.72, c - e * 0.5]), (0.58, [wide * 0.92, c + b * 0.24]), (0.82, [wide * 1.16, c + b * 0.50]), (1., [wide * 1.86, c + b * 0.50])]),
                 Way::by(&[(0., [x0, c + e]), (0.14, [q * 0.9, c + e * 1.2]), (0.32, [wide * 0.10, c + b * 0.26]), (0.58, [wide * 0.20, c + b * 0.52]), (0.82, [wide * 0.92, c + b * 0.70]), (1., [wide * 1.88, c + b * 0.515])]),
                 Way::new(&[[wide * 1.86, c + b * 0.50], [wide * 1.88, c + b * 0.515]]))
            };
            let at = |u: f32, v: f32| super::body::between(&held, &edge, &lo, &hi, u, v);
            let bill = kind == "bill";
            let half = |u: f32, v: f32| -> f32 { let x = at(u, v)[0]; let k = ((x - q) / wide).clamp(0., 1.); // Drawn out of the socket: as thick as that where it leaves it.
                let root = q * 0.72 * (1. - ((x - q * 0.55) / (q * 1.5)).clamp(0., 1.)).powf(2.2);
                (root + if bill { mix(0.0058, 0.0024, u) } else { mix(0.0092, 0.0030, 1. - (1. - k).powf(2.6)) }).min(q * 0.95) };
            let sides = if bill { [None, None, Some(Side::sharp(0.010)), Some(Side::eased(0.0012))] } else { [None, Some(Side::sharp(0.013)), Some(Side::eased(0.0012)), Some(Side::eased(0.0012))] };
            Plate { at: &at, half: &half, us: steps(0., 1., a.many(40, 8)), vs: steps(0., 1., a.many(18, 4)), sides, room, leaf: 0., kin: 0 }.draw(o.of("Blade"), &id);
            // ---- behind it: a hammer, or a beak
            if pol {
                let m = o.of("Steel");
                let f = 0.024f32;
                // Out of the socket by a collar, a square neck, and a face as broad as that is.
                let rows = [(-q * 0.70, 0.80f32), (-q - 0.0015, 0.80), (-q - 0.0035, 0.86), (-q - 0.0075, 0.86), (-q - 0.0095, 0.70), (-wide * 0.42, 0.66), (-wide * 0.49, 0.80), (-wide * 0.54, 1.), (-wide * 0.635, 1.), (-wide * 0.66, 0.90)];
                let l: Vec<V3> = rows.iter().map(|r| [r.0, 0., c]).collect();
                let whole = rows[0].0 - rows[9].0;
                m.sweep(&l, [0., 1., 0.], &|k| { let x = rows[0].0 - k * whole; let s = rows.iter().min_by(|a, b| (a.0 - x).abs().total_cmp(&(b.0 - x).abs())).map_or(1., |r| r.1); super::body::boxed(f * s, f * s, f * 0.26) }, Kind::Angle, true);
                for (sy, sz) in [(1f32, 1f32), (-1., 1.), (-1., -1.), (1., -1.)] { m.turned([-wide * 0.66, sy * f * 0.44, c + sz * f * 0.44], [-1., 0., 0.], [0., 0.707, 0.707], &[[f * 0.60, -0.003], [f * 0.60, 0.], [0.0006, f * 0.62]], 4, 1., Kind::Hard) }
            } else {
                let b = if bill { wide * 0.9 } else { wide * 0.72 };
                let (zc, drop) = if bill { (c + e * 0.10, -b * 0.10) } else { (c + e * 0.18, b * 0.42) };
                let l: Vec<V3> = (0..=a.many(14, 5)).map(|i| { let x = i as f32 / a.many(14, 5) as f32; [-x0 - b * x, 0., zc - drop * x.powf(2.2)] }).collect();
                let hh = if bill { 0.017 } else { e * 0.62 };
                // As thick as the socket where it leaves it.
                o.of("Blade").sweep(&l, [0., 1., 0.], &|k| { let w = (1. - k.powf(1.25)).max(0.004); let root = (1. - (k * b / (q * 1.7)).min(1.)).powi(2); let (x, y) = (0.0068 * w + q * 0.58 * root, hh * w * (1. + 0.12 * root)); vec![[x, 0.], [0., y], [-x, 0.], [0., -y]] }, Kind::Hard, true);
            }
            // ---- the point over it
            if point > 0.02 {
                let from = z0 - 0.012;
                let s = tip - from;
                let mid = |u: f32| -> V2 { [0., from + s * u] };
                let w = if pol { 0.0125 } else { 0.0165 };
                let side = |u: f32| w * leaf(u, 0.72, 0.16, 1.35);
                let m = o.of("Blade");
                Leaf { mid: &mid, left: &side, right: &side, thick: &|u| mix(0.0105, 0.0012, u.powf(1.2)), level: true, ground: 0.0035, hollow: 0.35, back: None, us: along(a.many(20, 7)), room: None, leaf: 0., kin: 4 }.draw(m, 3, &id);
            }
            let m = o.of("Steel");
            let n = a.many(48, 10);
            m.turned([0., 0., foot + sock * 0.94], [0., 0., 1.], [1., 0., 0.], &[[q + 0.0002, -0.003], [q + 0.0030, -0.002], [q + 0.0036, 0.001], [q + 0.0020, 0.004], [q * 0.80, 0.010], [q * 0.70, 0.014]], n, 0.94, Kind::Angle);
            if fine > 0 { for z in [foot + 0.004, foot + sock * 0.94] { o.of("Brass").turned([0., 0., z - 0.003], [0., 0., 1.], [1., 0., 0.], &[[q, -0.001], [q + 0.0042, 0.], [q + 0.0056, 0.003], [q + 0.0042, 0.006], [q, 0.007]], n, 0.94, Kind::Soft(0)) } }
            for s in [-1f32, 1.] { if fine == 2 { set(o, a, [0., s * q * 0.96, c], [0., s, 0.], 0.0072, 0.010) } else { for dz in [-0.5f32, 0.5] { o.of(if fine == 0 { "Iron" } else { "Brass" }).dome([0., s * q * 0.93, c + dz * e], [0., s, 0.], 0.0046, 0.0032, a.many(14, 6)) } } }
        }
    }
    h.with(|s| {
        langets(o, s, a, foot + 0.005, foot - down, h.rx * 0.58);
        if fine > 0 { band(o.of("Brass"), s, foot - down - 0.018, a, fine) }
        if fine == 2 { tassel(o, s, a, foot - 0.014, 0.16) }
    });
    o.hands(Some(-(long * 0.30).min(0.48)));
    o.point("tip", super::ROOT, [0., 0., tip], [0.; 3]);
}
