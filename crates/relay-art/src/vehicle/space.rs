//! A small spaceship for one: a body of plates with gaps between them, a cockpit under a canopy that lifts, wings and
//! fins with their moving edges, two engines whose nozzles turn, legs to stand on that fold.

use super::gear::*;
use super::rig::{Rig, M};
use super::shell::*;
use std::f64::consts::{PI, TAU};

/// The same at every making: a number from 0 to 1 for a place.
fn dice(a: usize, b: usize, c: usize) -> f64 {
    let mut h = (a as u64).wrapping_mul(0x9E37_79B9_7F4A_7C15) ^ (b as u64).wrapping_mul(0xC2B2_AE3D_27D4_EB4F) ^ (c as u64).wrapping_mul(0x1656_67B1_9E37_79F9);
    h ^= h >> 31; h = h.wrapping_mul(0x9FB2_1C65_1E98_DF25); h ^= h >> 28;
    (h >> 11) as f64 / (1u64 << 53) as f64
}

struct Body { w: Wrap }

impl Body {
    fn new() -> Body {
        // (y, half its breadth, top, bottom, how square)
        let l = [(-6.35, 0.02, 1.70, 1.66, 2.), (-6.15, 0.10, 1.77, 1.60, 2.), (-5.6, 0.27, 1.90, 1.49, 2.2), (-4.6, 0.52, 2.08, 1.35, 2.4), (-3.4, 0.75, 2.26, 1.24, 2.7), (-2.1, 0.92, 2.42, 1.17, 3.0), (-0.6, 1.04, 2.58, 1.14, 3.2), (0.9, 1.08, 2.62, 1.14, 3.2), (2.4, 1.02, 2.54, 1.20, 3.2), (3.7, 0.88, 2.38, 1.32, 3.), (4.6, 0.72, 2.22, 1.46, 3.), (4.9, 0.66, 2.17, 1.51, 3.)];
        let rows = l.iter().map(|(y, w, zt, zb, n)| {
            let zm = mix(*zb, *zt, 0.40);
            (0..=14).map(|i| {
                let a = PI * i as f64 / 14.;
                let (s, c) = (a.sin().max(0.), a.cos());
                let e = 2. / n;
                let z = if c >= 0. { zm + (zt - zm) * c.powf(e) } else { zm - (zm - zb) * (-c).powf(e) };
                [if i == 0 || i == 14 { 0. } else { w * s.powf(e) }, *y, z]
            }).collect()
        }).collect();
        Body { w: Wrap::new(Net::new(rows, [true, true]), 7., 6.) }
    }
    fn at(&self, q: Q) -> P {
        let l = self.w.long();
        let (u, k) = if q[0] < 0. { (-q[0], -1.) } else if q[0] > l { (2. * l - q[0], -1.) } else { (q[0], 1.) };
        let p = self.w.at([u, q[1]]);
        [p[0] * k, p[1], p[2]]
    }
    /// How far along it a place `y` is.
    fn v(&self, y: f64) -> f64 { let (mut a, mut b) = (0., self.w.high()); for _ in 0..40 { let m = (a + b) / 2.; if self.w.at([self.w.long() * 0.5, m])[1] < y { a = m } else { b = m } } (a + b) / 2. }
}

/// Plates over a surface between lines of it, some joined to the next, each of its own stuff; `keep` says where none is.
#[allow(clippy::too_many_arguments)]
fn plates(b: &mut Rig, bone: &str, s: &dyn Fn(Q) -> P, us: &[f64], vs: &[f64], stuff: &dyn Fn(usize, usize) -> Option<M>, l: &Lay, seed: usize) {
    for i in 0..us.len() - 1 {
        let mut j = 0;
        while j < vs.len() - 1 {
            let Some(m) = stuff(i, j) else { j += 1; continue };
            let mut e = j + 1;
            if e < vs.len() - 1 && dice(seed, i, j) > 0.62 && stuff(i, e) == Some(m) { e += 1 }
            let (u0, u1, v0, v1) = (us[i], us[i + 1], vs[j], vs[e]);
            // Lines are not all in step: one side of a plate is notched now and then.
            let o = boxed(u0, v0, u1, v1, 0.02);
            let (w, h) = (u1 - u0, v1 - v0);
            let d = dice(seed + 7, i, j);
            if w > 0.32 && h > 0.40 && d < 0.42 {
                // A lid in it with its screws, or a vent.
                let (cx, cy) = (mix(u0, u1, 0.36 + 0.28 * dice(seed + 1, i, j)), mix(v0, v1, 0.36 + 0.28 * dice(seed + 2, i, j)));
                let (a, c) = ((w * 0.20).min(0.13), (h * 0.22).min(0.16));
                let lid = boxed(cx - a, cy - c, cx + a, cy + c, 0.025);
                b.on(bone, m).panel(s, &o, std::slice::from_ref(&lid), l);
                if d < 0.22 {
                    b.on(bone, m).panel(s, &lid, &[], &Lay { step: l.step * 0.7, ..*l });
                    for (x, y) in [(-1., -1.), (1., -1.), (1., 1.), (-1., 1.)] { let q = [cx + x * (a - 0.028), cy + y * (c - 0.028)]; let k = if l.flip { -1. } else { 1. }; let n = mul(way(s, q), k); b.on(bone, M::Steel).stud(mad(s(q), n, -0.0015), n, 0.0075, 8) }
                } else {
                    let k = if l.flip { -1. } else { 1. };
                    b.on(bone, M::Trim).panel(s, &lid, &[], &Lay { gap: 0., r: 0., deep: 0., out: -0.03, ..*l });
                    let n = ((c * 2. / 0.045) as usize).max(3);
                    for t in 0..n { let q = [cx, cy - c + 2. * c * (t as f64 + 0.5) / n as f64]; let w = mul(way(s, q), k); let x = unit(sub(s([cx + 0.02, q[1]]), s([cx - 0.02, q[1]]))); let f = Frame::along(mad(s(q), w, -0.008), w, x).turn(0, 32.); b.on(bone, m).block(&f, [-a + 0.003, -0.016, -0.003], [a - 0.003, 0.016, 0.003], 0.001) }
                }
            } else {
                b.on(bone, m).panel(s, &o, &[], l);
            }
            j = e;
        }
    }
}

/// A wing or a fin: its root's front and back, its tip's front and back, half its thickness at both.
struct Foil { r: [P; 2], t: [P; 2], thick: Q }

impl Foil {
    fn mid(&self, u: f64, v: f64) -> P { lerp(lerp(self.r[0], self.t[0], u), lerp(self.r[1], self.t[1], u), v) }
    fn up(&self) -> P { unit(cross(sub(self.mid(1., 0.5), self.mid(0., 0.5)), sub(self.r[1], self.r[0]))) }
    fn at(&self, u: f64, v: f64, side: f64) -> P {
        let k = (v.max(0.).powf(0.55) * (1. - v).max(0.).powf(0.85)) / 0.4176 * 0.93 + 0.07 * ease(0., 0.05, v);
        mad(self.mid(u, v), self.up(), side * mix(self.thick[0], self.thick[1], u) * k)
    }
    fn span(&self) -> f64 { len(sub(self.mid(1., 0.5), self.mid(0., 0.5))) }
    fn chord(&self) -> f64 { len(sub(self.mid(0.5, 1.), self.mid(0.5, 0.))) }
}

/// It with its plates on both sides, and an edge at its back on a bone of its own between two shares of its length.
fn foil(b: &mut Rig, bone: &str, f: &Foil, cuts: &[f64], flap: (&str, Q, f64), stripe: usize, seed: usize) {
    let (w, h) = (f.span(), f.chord());
    let back = 0.80;
    let l = Lay { gap: 0.0035, r: 0.004, deep: 0.014, ..b.lay(0.24) };
    let us: Vec<f64> = cuts.iter().map(|c| c * w).collect();
    for side in [1., -1.] {
        let s = |q: Q| f.at(q[0] / w, q[1] / h, side);
        let l = Lay { flip: side < 0., ..l };
        let vs: Vec<f64> = [0.055, 0.27, 0.52, back].iter().map(|v| v * h).collect();
        plates(b, bone, &s, &us, &vs, &|i, j| Some(if i == stripe && j < 3 { M::Second } else { M::Paint }), &l, seed + (side > 0.) as usize);
        // What does not move beside the flap.
        for (a, e) in [(0., flap.1[0]), (flap.1[1], 1.)] { if e - a > 0.02 { b.on(bone, M::Paint).panel(&s, &boxed(a * w, back * h, e * w, h * 0.995, 0.005), &[], &l) } }
        b.on(flap.0, M::Paint).panel(&s, &boxed(flap.1[0] * w, (back + 0.012) * h, flap.1[1] * w, h * 0.995, 0.01), &[], &Lay { gap: 0.006, ..l });
    }
    let n = b.sides(10, 1);
    let core = |a: f64, e: f64, v0: f64, v1: f64| -> Vec<Vec<P>> { (0..=1).map(|k| { let u = mix(a, e, k as f64); let mut r: Vec<P> = (0..=n).map(|i| f.at(u, mix(v0, v1, i as f64 / n as f64), 0.86)).collect(); r.extend((0..=n).rev().map(|i| f.at(u, mix(v0, v1, i as f64 / n as f64), -0.86))); r.reverse(); r }).collect() };
    let turn = |r: Vec<Vec<P>>| r;
    b.on(bone, M::Trim).loft(&turn(core(0.004, 0.996, 0.04, back)), true, [true; 2]);
    b.on(flap.0, M::Trim).loft(&turn(core(flap.1[0] + 0.006, flap.1[1] - 0.006, back + 0.015, 0.992)), true, [true; 2]);
    // The front edge, of one piece.
    let m = b.sides(8, 1);
    let rings: Vec<Vec<P>> = (0..=6).map(|k| { let u = k as f64 / 6.; let v = |i: usize| 0.052 * (1. - (i as f64 / m as f64)).powi(2); let mut r: Vec<P> = (0..=m).map(|i| f.at(u, v(i), 1.)).collect(); r.extend((0..m).rev().map(|i| f.at(u, v(i), -1.))); r }).collect();
    b.on(bone, M::Metal).loft(&rings, true, [true; 2]);
    let _ = flap.2;
}

pub fn spaceship(b: &mut Rig) {
    let c = "hull";
    b.bone(c, "root", [0., 0., 1.85], [0., 0., 1.]);
    let k = Body::new();
    let s = |q: Q| k.at(q);
    let long = k.w.long();
    let l = Lay { gap: 0.004, r: 0.005, deep: 0.022, back: false, ..b.lay(0.16) };
    // ---- the body's plates; the canopy's place is left open
    let us: Vec<f64> = [0., 0.235, 0.46, 0.66, 0.83, 1.].iter().map(|u| u * long).collect();
    let vs: Vec<f64> = [-5.95, -5.25, -4.55, -3.85, -3.05, -2.25, -1.45, -0.75, 0.05, 0.85, 1.65, 2.45, 3.25, 4.05, 4.80].iter().map(|y| k.v(*y)).collect();
    let (cu, c0, c1) = (us[1], vs[3], vs[7]);
    let stuff = |i: usize, j: usize| -> Option<M> { Some(if j == 0 || (i == 3 && (2..7).contains(&j)) { M::Second } else if j == 13 || (i == 4 && j % 5 == 2) { M::Metal } else { M::Paint }) };
    b.pair(|b| {
        plates(b, c, &s, &us[1..], &vs, &|i, j| stuff(i + 1, j), &l, 11);
        // Nose thrusters: two small mouths let into a dark plate.
        for (u, y) in [(0.40, -4.95), (0.40, -4.72)] { let q = [u * long, k.v(y)]; let n = way(&s, q); mouth(b, c, &Frame::along(mad(s(q), n, 0.012), n, [0., 1., 0.]), 0.055, 0.09) }
        // A step to climb by, hung from the rim.
        for y in [-2.0, -1.72] { let q = [0.45 * long, k.v(y)]; let n = way(&s, q); let f = Frame::along(s(q), n, [0., 1., 0.]); b.on(c, M::Trim).block(&f, [-0.085, -0.035, 0.001], [0.085, 0.035, 0.004], 0.001); b.on(c, M::Steel).tube(&curve(&[f.of([-0.07, 0., 0.]), f.of([-0.065, 0., 0.035]), f.of([0.065, 0., 0.035]), f.of([0.07, 0., 0.])], 3), &|_| 0.008, 6) }
    });
    // Those on the middle line, above and below.
    let mid: Vec<f64> = vec![-us[1], us[1]];
    plates(b, c, &s, &mid, &vs, &|_, j| if (3..7).contains(&j) { None } else if j > 7 && j < 12 { Some(M::Second) } else { stuff(0, j) }, &l, 31);
    let tip = [vec![[-long, 0.004]], vec![[long, 0.004], [long, vs[0]], [-long, vs[0]]]].concat();
    b.on(c, M::Metal).panel(&s, &tip, &[], &Lay { gap: 0.002, ..l });
    b.on(c, M::Metal).turned(&Frame::along(s([0., 0.002]), [0., -1., -0.02], [1., 0., 0.]), &[[0.030, -0.05], [0.020, 0.10], [0.010, 0.30], [0.007, 0.62], [0., 0.64]], 10);
    // Dark under the plates, so that a gap reads as one.
    let hole = boxed(-cu, c0, cu, c1, 0.02);
    let whole = vec![[-long + 0.0, vs[0] - 0.05], [long, vs[0] - 0.05], [long, vs[14]], [-long, vs[14]]];
    let under = Lay { gap: 0., r: 0., deep: 0., out: -0.020, ..b.lay(0.30) };
    b.on(c, M::Trim).panel(&s, &whole, std::slice::from_ref(&hole), &under);
    cockpit(b, &k, cu, [c0, c1], vs[4]);
    // ---- the back of the body: a dark wall with pipes
    let ring: Vec<P> = (0..40).map(|i| s([2. * long * i as f64 / 40. - long, vs[14] - 0.02])).collect();
    let o: Vec<Q> = ring.iter().map(|p| [-p[0] * 0.97, (p[2] - 1.84) * 0.97]).collect();
    let y = ring[0][1];
    let f = Frame { o: [0., y - 0.06, 1.84], x: [-1., 0., 0.], y: [0., 0., 1.], z: [0., 1., 0.] };
    b.on(c, M::Trim).slab(&f, &o, -0.05, 0., 0.01);
    for i in 0..3 { let z = -0.17 + 0.16 * i as f64; b.on(c, M::Steel).tube(&curve(&[f.of([-0.42, z, 0.0]), f.of([-0.36, z, 0.06]), f.of([0.36, z, 0.06]), f.of([0.42, z, 0.0])], 4), &|_| 0.028, 8) }
    b.on(c, M::Metal).turned(&f.move_([0., 0.02, 0.]), &[[0.20, 0.], [0.20, 0.09], [0.17, 0.11], [0.12, 0.06], [0., 0.05]], 20);
    // ---- the spine behind the canopy
    spine(b, &k);
    // ---- wings, fins, engines, legs
    b.pair(|b| {
        engine(b);
        let w = Foil { r: [[1.98, -0.95, 1.88], [1.98, 3.55, 1.88]], t: [[5.05, 2.55, 1.60], [5.05, 3.95, 1.60]], thick: [0.135, 0.040] };
        b.bone("flap_l", c, w.mid(0.45, 0.80), unit(sub(w.mid(0.86, 0.80), w.mid(0.08, 0.80))));
        foil(b, c, &w, &[0., 0.22, 0.46, 0.72, 1.], ("flap_l", [0.08, 0.84], 0.), 2, 51);
        // The tip: a rod with a lamp, and a pod.
        let t = w.mid(1.0, 0.5);
        let f = Frame::along([t[0] + 0.035, 1.9, t[2]], [0., 1., 0.], [1., 0., 0.]);
        let n = b.sides(18, 2);
        b.on(c, M::Metal).turned(&f, &[[0., -0.72], [0.012, -0.70], [0.014, -0.10], [0.050, 0.], [0.082, 0.16], [0.085, 0.62], [0.092, 0.63], [0.092, 0.75], [0.085, 0.76], [0.085, 1.75], [0.060, 2.05], [0.045, 2.10]], n);
        b.on(c, M::Red).turned(&f.move_([0.075, 0., 0.45]), &[[0.030, -0.09], [0.034, -0.05], [0.034, 0.05], [0.030, 0.09]], 10);
        // A rail under it with something slung: a long tank.
        let p = w.at(0.30, 0.42, -1.);
        b.on(c, M::Trim).slab(&Frame { o: p, x: [0., 1., 0.], y: [0., 0., 1.], z: [1., 0., 0.] }, &[[-0.55, 0.03], [-0.40, -0.20], [0.55, -0.20], [0.75, 0.03]], -0.03, 0.03, 0.01);
        let f = Frame::along([p[0], p[1] + 0.1, p[2] - 0.34], [0., 1., 0.], [1., 0., 0.]);
        let n = b.sides(22, 2);
        b.on(c, M::Second).turned(&f, &[[0., -1.32], [0.045, -1.27], [0.105, -1.08], [0.150, -0.80], [0.162, -0.50], [0.162, 0.50], [0.145, 0.85], [0.085, 1.18], [0.035, 1.30], [0., 1.31]], n);
        for z in [-0.52, 0.48] { b.on(c, M::Metal).hoop(&f, &[[0.160, z], [0.167, z + 0.004], [0.167, z + 0.046], [0.160, z + 0.05]], n) }
        for a in [45f64, 135., 225., 315.] { let (s, q) = a.to_radians().sin_cos(); b.on(c, M::Paint).slab(&Frame { o: f.o, x: f.z, y: add(mul(f.x, q), mul(f.y, s)), z: add(mul(f.x, s), mul(f.y, -q)) }, &[[0.80, 0.10], [1.22, 0.05], [1.30, 0.24], [1.10, 0.24]], -0.006, 0.006, 0.002) }
        let w = Foil { r: [[0.80, 2.35, 2.36], [0.80, 4.70, 2.22]], t: [[1.62, 4.25, 4.02], [1.62, 5.25, 4.02]], thick: [0.085, 0.028] };
        let w = Foil { r: w.r, t: w.t, thick: w.thick };
        b.bone("rudder_l", c, w.mid(0.45, 0.80), unit(sub(w.mid(0.86, 0.80), w.mid(0.12, 0.80))));
        foil(b, c, &w, &[0., 0.30, 0.58, 0.82, 1.], ("rudder_l", [0.12, 0.86], 0.), 2, 71);
        b.on(c, M::Trim).swept(&[w.mid(1.0, -0.02), w.mid(1.0, 0.5), w.mid(1.0, 1.03)], &|_| boxed(-0.035, -0.03, 0.035, 0.05, 0.015), w.up(), false);
        leg(b, "gear_l", [1.55, 1.95, 1.42], 0.10, c);
    });
    leg(b, "gear_front", [0., -3.35, 1.34], 0.0, c);
    b.point("pilot", c, [0., -2.35, 1.75], [0.; 3]);
}

fn cockpit(b: &mut Rig, k: &Body, cu: f64, v: Q, split: f64) {
    let c = "hull";
    let s = |q: Q| k.at(q);
    // The rim, and the tub that hangs from it.
    let o = boxed(-cu, v[0], cu, v[1], 0.05);
    let o = walked(&o, 0.12);
    let n = o.len();
    let rim = |inn: f64, z: f64| -> Vec<P> { let i = super::car::drawn_in(&s, &o, inn); (0..n).map(|j| add(s(i[j]), [0., 0., z])).collect() };
    b.on(c, M::Second).loft(&[rim(0.0, -0.010), rim(0.0, 0.022), rim(0.022, 0.026), rim(0.030, 0.020), rim(0.034, -0.05)], true, [false; 2]);
    let top = rim(0.034, -0.05);
    let floor: Vec<P> = top.iter().map(|p| [p[0] * 0.86, mix(p[1], -2.35, 0.10), 1.42]).collect();
    b.on(c, M::Cabin).loft(&[top, floor.clone()], true, [false, false]);
    let y = floor.iter().fold((f64::MAX, f64::MIN), |a, p| (a.0.min(p[1]), a.1.max(p[1])));
    b.on(c, M::Cabin).block(&Frame::HERE, [-0.52, y.0 - 0.02, 1.38], [0.52, y.1 + 0.02, 1.425], 0.);
    // A bubble over it: the screen before stays, what is behind lifts with its frame.
    let bulge = |q: Q| {
        let t = ((q[1] - v[0]) / (v[1] - v[0])).clamp(0., 1.);
        let u = (q[0] / cu).clamp(-1., 1.);
        let h = 0.56 * (t.powf(0.80) * (1. - t).powf(0.62)) / 0.4135 * (1. - u * u).max(0.).powf(0.60);
        let p = s(q);
        [p[0] * (1. + 0.10 * h * (1. - u.abs())), p[1], p[2] + 0.026 + h]
    };
    let cut = split + 0.04;
    b.bone("canopy", c, [0., s([0., v[1]])[1] - 0.02, s([0., v[1]])[2] + 0.03], [1., 0., 0.]);
    let fine = Lay { gap: 0.002, r: 0.004, deep: 0.022, back: true, ..b.lay(0.075) };
    let glass = Lay { gap: 0., r: 0., deep: 0., out: -0.007, ..b.lay(0.075) };
    let e = 0.975 * cu;
    for (bone, a, z, bars) in [(c, v[0] + 0.02, cut, vec![]), ("canopy", cut, v[1] - 0.02, vec![mix(cut, v[1], 0.56)])] {
        let o = vec![[-e, a], [e, a], [e, z], [-e, z]];
        let mut from = a;
        let mut holes = Vec::new();
        for y in bars.iter().copied().chain([z]) { holes.push(boxed(-e + 0.05, from + if from == a { 0.045 } else { 0.025 }, e - 0.05, y - if y == z { 0.045 } else { 0.025 }, 0.05)); from = y }
        b.on(bone, M::Second).panel(&bulge, &o, &holes, &fine);
        // Its foot, down to the rim it shuts on.
        let n = b.sides(14, 4);
        for side in [-1., 1.] { for inn in [0., 0.014] {
            let foot = |u: f64, v: f64| {
                let y = mix(a + 0.003, z - 0.003, if (side > 0.) == (inn == 0.) { u } else { 1. - u });
                let (p, q) = (s([side * e, y]), bulge([side * e, y]));
                let k = lerp([p[0], p[1], p[2] + 0.024], [q[0], q[1], q[2] - 0.004], v);
                [k[0] - side * (0.004 + inn), k[1], k[2]]
            };
            b.on(bone, M::Second).grid(&foot, n, 2, true);
        } }
        for h in &holes { b.on(bone, M::Glass).panel(&bulge, &super::car::drawn_in(&bulge, h, -0.012), &[], &glass) }
    }
    for y in [0.25, 0.75] { let q = [0., mix(cut, v[1], y)]; let _ = q; for x in [-1., 1.] { let p = bulge([x * e * 0.985, mix(cut, v[1], y)]); b.on("canopy", M::Steel).block(&Frame::at(add(p, [0., 0., 0.005])), [-0.018, -0.05, -0.03], [0.018, 0.05, 0.012], 0.005) } }
    // ---- in it
    seat(b, c, &Frame::at([0., -2.12, 1.66]).turn(0, 8.), 0.74, true);
    b.on(c, M::Cabin).block(&Frame::HERE, [-0.24, -2.34, 1.42], [0.24, -1.86, 1.58], 0.03);
    b.on(c, M::Cabin).block(&Frame::at([0., -1.62, 1.98]).turn(0, 12.), [-0.24, -0.02, -0.55], [0.24, 0.08, 0.42], 0.03);
    for x in [-0.17, 0.17] { b.on(c, M::Metal).rod([x, -1.58, 1.5], [x, -1.50, 2.42], 0.018, 8); }
    for x in [-0.055, 0.055] { b.on(c, M::Second).swept(&curve(&[[x * 1.4, -1.73, 2.18], [x * 1.9, -1.92, 2.06], [x * 1.8, -2.00, 1.86], [x, -2.05, 1.74]], 4), &|_| boxed(-0.018, -0.003, 0.018, 0.003, 0.001), [0., -1., 0.2], false) }
    let g = s([0., mix(v[0], split, 0.55)]);
    let desk = Frame { o: [0., g[1] + 0.05, g[2] - 0.07], x: [1., 0., 0.], y: unit([0., -0.42, 0.90]), z: unit([0., 0.90, 0.42]) };
    b.on(c, M::Cabin).slab(&desk, &round(&[(-0.40, -0.34, 0.05), (0.40, -0.34, 0.05), (0.36, 0.05, 0.08), (0.14, 0.11, 0.08), (-0.14, 0.11, 0.08), (-0.36, 0.05, 0.08)], 3), -0.16, 0., 0.012);
    for (x, y, w, h) in [(-0.215, -0.10, 0.105, 0.080), (0.215, -0.10, 0.105, 0.080), (0., -0.05, 0.085, 0.100), (0., -0.24, 0.150, 0.055)] { b.on(c, M::Trim).block(&desk, [x - w - 0.01, y - h - 0.01, 0.], [x + w + 0.01, y + h + 0.01, 0.010], 0.004); screen(b, c, &Frame { o: desk.of([x, y, 0.011]), x: [-1., 0., 0.], ..desk }, w, h) }
    b.on(c, M::Glass).slab(&Frame { o: add(desk.of([0., 0.18, -0.02]), [0.; 3]), x: [1., 0., 0.], y: unit([0., -0.55, 0.84]), z: unit([0., 0.84, 0.55]) }, &round(&[(-0.10, -0.07, 0.02), (0.10, -0.07, 0.02), (0.10, 0.10, 0.02), (-0.10, 0.10, 0.02)], 3), 0., 0.005, 0.);
    for x in [-1., 1.] {
        b.on(c, M::Cabin).slab(&Frame { o: [x * 0.375, 0., 0.], x: [0., 1., 0.], y: [0., 0., 1.], z: [1., 0., 0.] }, &[[-2.75, 1.42], [-1.80, 1.42], [-1.80, 1.80], [-2.40, 1.80], [-2.75, 1.86]], -0.085, 0.085, 0.015);
        for i in 0..5 { let y = -2.52 + 0.12 * i as f64; let m = [M::Amber, M::Glow, M::Red, M::Glow, M::Amber][i]; b.on(c, m).block(&Frame::at([x * 0.40, y, 1.803]), [-0.018, -0.016, 0.], [0.018, 0.016, 0.010], 0.003); b.on(c, M::Metal).rod([x * 0.345, y, 1.80], [x * 0.345, y - 0.006, 1.826], 0.005, 6) }
    }
    for (n, x) in [("stick", 0.34), ("throttle", -0.34)] {
        let p = [x, -2.30, 1.80];
        b.bone(n, c, p, [1., 0., 0.]);
        b.on(n, M::Steel).rod(p, add(p, [0., -0.01, 0.06]), 0.010, 8);
        b.on(n, M::Trim).turned(&Frame::along(add(p, [0., -0.01, 0.05]), [0., -0.18, 1.], [1., 0., 0.]), &[[0.018, 0.], [0.023, 0.02], [0.019, 0.05], [0.024, 0.09], [0.026, 0.115], [0.015, 0.128], [0., 0.13]], 12);
        b.on(n, M::Red).stud(add(p, [0., -0.050, 0.155]), [0., -0.9, 0.4], 0.008, 8);
    }
}

/// A raised back with vents, pipes, an antenna.
fn spine(b: &mut Rig, k: &Body) {
    let c = "hull";
    let z = |y: f64| k.at([0., k.v(y)])[2];
    let m = 10;
    let l = |y: f64| ease(-0.72, 0.1, y) * ease(4.3, 2.6, y);
    let rings: Vec<Vec<P>> = (0..=m).map(|i| { let y = mix(-0.70, 4.25, i as f64 / m as f64); let h = 0.03 + 0.15 * l(y); let w = 0.19 + 0.05 * l(y); [[-w - 0.05, -0.06], [w + 0.05, -0.06], [w, h * 0.7], [w * 0.7, h], [-w * 0.7, h], [-w, h * 0.7]].iter().map(|q| [q[0], y, z(y) + q[1]]).rev().collect() }).collect();
    b.on(c, M::Paint).loft(&rings, true, [true; 2]);
    let top = |y: f64| z(y) + 0.03 + 0.15 * l(y);
    for j in 0..3 {
        let y = 0.25 + 0.85 * j as f64;
        b.on(c, M::Trim).block(&Frame::at([0., y, top(y)]), [-0.125, -0.26, -0.01], [0.125, 0.26, 0.006], 0.003);
        for i in 0..6 { let yy = y - 0.20 + 0.08 * i as f64; b.on(c, M::Metal).block(&Frame::at([0., yy, top(yy) + 0.012]).turn(0, -35.), [-0.115, -0.026, -0.003], [0.115, 0.026, 0.004], 0.0015) }
    }
    for x in [-1., 1.] {
        for (o, r) in [(0.285, 0.020), (0.335, 0.014)] {
            let line: Vec<P> = (0..=16).map(|i| { let y = mix(-0.25, 3.7, i as f64 / 16.); let p = k.at([x * (o + 0.02 * (y * 1.7).sin().max(0.)), k.v(y)]); add(p, [0., 0., r * 0.9]) }).collect();
            b.on(c, M::Steel).tube(&line, &|_| r, 8);
        }
        for i in 0..5 { let y = 0.1 + 0.8 * i as f64; let p = k.at([x * 0.31, k.v(y)]); b.on(c, M::Metal).block(&Frame::at(p), [-0.065, -0.022, -0.01], [0.065, 0.022, 0.044], 0.006) }
    }
    let y = 3.05;
    b.on(c, M::Trim).slab(&Frame { o: [0., y, top(y)], x: [0., 1., 0.], y: [0., 0., 1.], z: [1., 0., 0.] }, &[[-0.10, -0.02], [0.24, -0.02], [0.27, 0.36], [0.19, 0.36]], -0.012, 0.012, 0.004);
    b.on(c, M::Red).turned(&Frame::at([0., -0.35, top(-0.35) - 0.01]), &[[0.04, 0.], [0.042, 0.02], [0.03, 0.045], [0., 0.055]], 14);
}

/// An engine on the left: a round mouth with its fan, a long case in rings, a nozzle of leaves with fire in it.
fn engine(b: &mut Rig) {
    let c = "hull";
    let f = Frame::along([1.55, 1.9, 1.86], [0., 1., 0.], [1., 0., 0.]);
    let n = b.sides(40, 8);
    let case = b.on(c, M::Paint);
    // Case: rings of it with grooves between, begun at the lip.
    case.hoop(&f, &[[0.445, -2.12], [0.460, -2.28], [0.495, -2.335], [0.530, -2.31], [0.555, -2.20], [0.580, -1.78]], n);
    case.hoop(&f, &[[0.570, -1.775], [0.583, -1.765], [0.600, -0.72], [0.590, -0.71]], n);
    b.on(c, M::Second).hoop(&f, &[[0.590, -0.70], [0.604, -0.69], [0.605, -0.42], [0.592, -0.41]], n);
    b.on(c, M::Paint).hoop(&f, &[[0.590, -0.40], [0.604, -0.39], [0.590, 0.90], [0.578, 0.91]], n);
    b.on(c, M::Metal).hoop(&f, &[[0.575, 0.92], [0.588, 0.93], [0.560, 1.62], [0.548, 1.63]], n);
    b.on(c, M::Trim).hoop(&f, &[[0.565, -1.9], [0.572, -1.7], [0.588, -0.7], [0.588, -0.4], [0.574, 0.95], [0.535, 1.66], [0.50, 1.74]], n);
    // Its mouth: hollow, a cone and blades far in.
    b.on(c, M::Trim).hoop(&f, &[[0.42, -1.45], [0.435, -1.9], [0.446, -2.13]].iter().rev().copied().collect::<Vec<_>>(), n);
    b.on(c, M::Metal).turned(&f, &[[0., -2.02], [0.05, -1.96], [0.115, -1.78], [0.14, -1.60], [0.14, -1.45]], 20);
    b.on(c, M::Trim).turned(&Frame { z: mul(f.z, -1.), x: mul(f.x, -1.), ..f }, &[[0.43, 1.44], [0.43, 1.45], [0., 1.455]], n);
    for i in 0..18 { let a = TAU * i as f64 / 18.; let d = add(mul(f.x, a.cos()), mul(f.y, a.sin())); let t = cross(f.z, d); let o = f.of([0., 0., -1.66]); let q = |r: f64, w: f64, z: f64| add(mad(mad(o, d, r), t, w), [0., z, 0.]); b.on(c, M::Steel).loft(&[(0.13, 0.030, 0.05), (0.425, 0.062, 0.035)].map(|(r, w, z)| vec![q(r, -w, -z), q(r, -w + 0.006, -z - 0.002), q(r, w, z), q(r, w - 0.006, z + 0.002)]), true, [false; 2]) }
    // Boxes, pipes and bands on it, outboard and below.
    for (a, y, w, h, t) in [(205f64, -1.2, 0.13, 0.30, 0.05), (232., -0.05, 0.10, 0.42, 0.045), (150., 0.35, 0.12, 0.26, 0.05), (178., -1.25, 0.05, 0.36, 0.03), (258., -1.15, 0.12, 0.34, 0.04)] {
        let a = (180. - a).to_radians();
        let d = add(mul(f.x, a.cos()), mul(f.y, a.sin()));
        let g = Frame::along(mad(f.of([0., 0., y]), d, 0.585), d, cross(f.z, d));
        b.on(c, M::Metal).block(&g, [-w, -h, -0.03], [w, h, t], 0.016);
        b.on(c, M::Trim).block(&g, [-w * 0.6, -h * 0.75, t - 0.002], [w * 0.6, -h * 0.1, t + 0.008], 0.003);
        for (x, y) in [(-1., -1.), (1., -1.), (1., 1.), (-1., 1.)] { b.on(c, M::Steel).stud(g.of([x * (w - 0.025), y * (h - 0.03), t]), g.z, 0.008, 6) }
    }
    for (a, r) in [(118f64, 0.020), (108., 0.014), (246., 0.018)] { let a = a.to_radians(); let q = |y: f64, o: f64| { let d = add(mul(f.x, a.cos()), mul(f.y, a.sin())); mad(f.of([0., 0., y]), d, o) }; b.on(c, M::Steel).tube(&curve(&[q(-1.65, 0.57), q(-1.55, 0.605 + r), q(0.8, 0.600 + r), q(0.95, 0.56)], 5), &|_| r, 8) }
    // What ties it to the body and carries the wing.
    b.on(c, M::Paint).block(&Frame::at([1.0, 1.25, 1.86]), [-0.32, -1.55, -0.17], [0.20, 1.75, 0.17], 0.06);
    b.on(c, M::Paint).block(&Frame::at([2.02, 1.35, 1.88]), [-0.14, -2.0, -0.115], [0.06, 2.0, 0.115], 0.05);
    // ---- the nozzle
    let p = "nozzle_l";
    let at = f.of([0., 0., 1.66]);
    b.bone(p, c, at, [1., 0., 0.]);
    let g = Frame { o: at, ..f };
    b.on(p, M::Steel).hoop(&g, &[[0.50, -0.04], [0.545, -0.03], [0.548, 0.05], [0.51, 0.07]], n);
    let leaves = 16;
    for i in 0..leaves {
        let (a0, a1) = (TAU * (i as f64 + 0.04) / leaves as f64, TAU * (i as f64 + 0.96) / leaves as f64);
        let q = |a: f64, r: f64, z: f64| g.of([r * a.cos(), r * a.sin(), z]);
        let am = (a0 + a1) / 2.;
        let rings: Vec<Vec<P>> = [(0.535, 0.05, 0.028), (0.525, 0.30, 0.030), (0.470, 0.62, 0.024), (0.445, 0.74, 0.012)].iter().map(|(r, z, t)| vec![q(a0, *r, *z), q(am, r + 0.012, *z), q(a1, *r, *z), q(a1, r - t, *z), q(am, r - t - 0.004, *z), q(a0, r - t, *z)]).collect();
        b.on(p, M::Metal).loft(&rings, true, [true; 2]);
        b.on(p, M::Steel).swept(&[q(am, 0.548, 0.08), q(am, 0.542, 0.30), q(am, 0.492, 0.58)], &|_| boxed(-0.014, -0.008, 0.014, 0.012, 0.004), add(mul(g.x, am.cos()), mul(g.y, am.sin())), false);
    }
    b.on(p, M::Trim).hoop(&g, &[[0.425, 0.70], [0.473, 0.32], [0.483, 0.05], [0.44, -0.10]], n);
    b.on(p, M::Glow).turned(&g, &[[0.44, -0.11], [0.44, -0.10], [0.30, -0.02], [0.16, 0.0], [0., 0.01]], n / 2);
    b.on(p, M::Steel).turned(&g, &[[0.12, -0.05], [0.13, 0.04], [0.09, 0.20], [0.03, 0.34], [0., 0.36]], 18);
    for r in [0.22, 0.32, 0.41] { b.on(p, M::Steel).hoop(&g, &[[r - 0.012, 0.02], [r, 0.0], [r + 0.012, 0.02], [r, 0.05], [r - 0.012, 0.02]], n / 2) }
}

/// A leg with a foot of three toes, its door beside it.
fn leg(b: &mut Rig, n: &str, at: P, out: f64, c: &str) {
    b.bone(n, c, at, [1., 0., 0.]);
    let foot = [at[0] + out, at[1] - 0.10, 0.10];
    let d = sub(foot, at);
    let k = b.sides(16, 2);
    b.on(c, M::Trim).block(&Frame::at([at[0], at[1] + 0.25, at[2] - if n == "gear_front" { 0.10 } else { 0.115 }]), [-0.17, -0.42, -0.03], [0.17, 0.42, 0.02], 0.01);
    b.on(n, M::Steel).rod([at[0] - 0.14, at[1], at[2]], [at[0] + 0.14, at[1], at[2]], 0.045, 12);
    b.on(n, M::Second).rod(at, mad(at, d, 0.56), 0.062, k);
    b.on(n, M::Steel).rod(mad(at, d, 0.50), mad(at, d, 0.60), 0.074, k);
    b.on(n, M::Metal).rod(mad(at, d, 0.55), mad(at, d, 0.97), 0.040, k);
    // A drag stay, a pair of links before, a hose.
    let (p, q) = (mad(at, d, 0.52), [at[0], at[1] + 0.52, at[2] - 0.05]);
    b.on(n, M::Steel).rod(p, q, 0.026, 10);
    for x in [-0.030, 0.030] { let o = |t: f64, y: f64| add(mad(at, d, t), [x, y, 0.]); b.on(n, M::Steel).tube(&[o(0.58, -0.07), o(0.735, -0.20), o(0.90, -0.05)], &|_| 0.013, 7) }
    b.on(n, M::Trim).tube(&curve(&[add(mad(at, d, 0.05), [0.07, 0., 0.]), add(mad(at, d, 0.35), [0.085, 0.02, 0.]), add(mad(at, d, 0.60), [0.10, 0.05, 0.]), add(mad(at, d, 0.92), [0.05, 0.03, 0.])], 5), &|_| 0.011, 7);
    // The foot.
    b.on(n, M::Steel).turned(&Frame::at([foot[0], foot[1], 0.045]), &[[0.13, 0.], [0.13, 0.03], [0.085, 0.07], [0.06, 0.12], [0., 0.125]], k);
    for a in [-90f64, 38., 142.] {
        let (s, q) = a.to_radians().sin_cos();
        let f = Frame { o: [foot[0], foot[1], 0.], x: [q, s, 0.], y: [-s, q, 0.], z: [0., 0., 1.] };
        b.on(n, M::Metal).slab(&Frame { o: f.o, x: f.x, y: f.z, z: mul(f.y, -1.) }, &[[0.04, 0.03], [0.36, 0.012], [0.40, 0.035], [0.34, 0.060], [0.10, 0.115], [0.04, 0.115]], -0.055, 0.055, 0.012);
        b.on(n, M::Rubber).block(&f, [0.13, -0.068, 0.], [0.39, 0.068, 0.022], 0.008);
    }
    // The door hangs open on its own hinge.
    let door = format!("{}_door{}", n.trim_end_matches("_l"), if n.ends_with("_l") { "_l" } else { "" });
    let x = at[0] + 0.185;
    let z = at[2] - 0.12;
    b.bone(&door, c, [x, at[1] + 0.2, z], [0., 1., 0.]);
    let f = Frame { o: [x, 0., z], x: [0., 1., 0.], y: unit([0.30, 0., -1.]), z: unit([1., 0., 0.30]) };
    b.on(&door, M::Paint).slab(&f, &round(&[(at[1] - 0.20, 0., 0.01), (at[1] + 0.68, 0., 0.01), (at[1] + 0.60, 0.34, 0.06), (at[1] - 0.10, 0.34, 0.06)], 3), 0., 0.022, 0.006);
    b.on(&door, M::Trim).slab(&f, &round(&[(at[1] - 0.12, 0.05, 0.01), (at[1] + 0.58, 0.05, 0.01), (at[1] + 0.53, 0.29, 0.05), (at[1] - 0.05, 0.29, 0.05)], 3), -0.012, 0.004, 0.004);
    b.on(&door, M::Steel).rod(f.of([at[1] + 0.1, 0.16, -0.01]), [at[0] + 0.05, at[1] + 0.12, at[2] - 0.06], 0.012, 7);
}
