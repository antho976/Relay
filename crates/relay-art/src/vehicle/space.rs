//! A small spaceship for one: a body of plates with gaps between them, a cockpit under a canopy that lifts, wings and
//! fins with their moving edges, two engines whose nozzles turn, legs to stand on that fold.

use super::fit::*;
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
    // Dark under the plates: 6 mm below them, or two thirds of the way in where it is thin, so that it never comes through.
    let dark = |u: f64, v: f64| { let t = len(sub(f.at(u, v, 1.), f.mid(u, v))); ((t - 0.006) / t).clamp(0.35, 0.86) };
    let core = |a: f64, e: f64, v0: f64, v1: f64| -> Vec<Vec<P>> { (0..=1).map(|k| { let u = mix(a, e, k as f64); let mut r: Vec<P> = (0..=n).map(|i| { let v = mix(v0, v1, i as f64 / n as f64); f.at(u, v, dark(u, v)) }).collect(); r.extend((0..=n).rev().map(|i| { let v = mix(v0, v1, i as f64 / n as f64); f.at(u, v, -dark(u, v)) })); r.reverse(); r }).collect() };
    let turn = |r: Vec<Vec<P>>| r;
    b.on(bone, M::Trim).loft(&turn(core(0.004, 0.996, 0.04, back)), true, [true; 2]);
    b.on(flap.0, M::Trim).loft(&turn(core(flap.1[0] + 0.006, flap.1[1] - 0.006, back + 0.015, 0.97)), true, [true; 2]);
    // The front edge, of one piece.
    let m = b.sides(8, 1);
    let rings: Vec<Vec<P>> = (0..=6).map(|k| { let u = k as f64 / 6.; let v = |i: usize| 0.052 * (1. - (i as f64 / m as f64)).powi(2); let mut r: Vec<P> = (0..=m).map(|i| f.at(u, v(i), 1.)).collect(); r.extend((0..m).rev().map(|i| f.at(u, v(i), -1.))); r }).collect();
    b.on(bone, M::Metal).loft(&rings, true, [true; 2]);
    let _ = flap.2;
}

/// Where it meets what carries it: a skirt that flares from its sides on to the skin.
fn fairing(b: &mut Rig, bone: &str, f: &Foil, wide: f64) {
    let n = b.sides(18, 2);
    let along = unit(sub(f.r[1], f.r[0]));
    let ring = |u: f64, o: f64| -> Vec<P> {
        let at = |v: f64, side: f64| { let e = (2. * v - 1.).clamp(-1., 1.); mad(mad(f.at(u, v, side), f.up(), side * o * (1. - e.powi(8)).sqrt().max(0.25)), along, o * 1.6 * e.signum() * e.abs().powi(6)) };
        let v = |i: usize| (1. - (PI * i as f64 / n as f64).cos()) / 2.;
        (0..=n).map(|i| at(v(i), 1.)).chain((0..=n).rev().map(|i| at(v(i), -1.))).rev().collect()
    };
    b.on(bone, M::Paint).loft(&[(-0.02, 1.), (0.006, 0.62), (0.018, 0.34), (0.036, 0.15), (0.060, 0.05), (0.075, -0.02)].map(|(u, k)| ring(u, wide * k)), true, [false; 2]);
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
    let (cu, c0, c1) = (us[1], vs[3], vs[6]);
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
    plates(b, c, &s, &mid, &vs, &|_, j| if (3..6).contains(&j) { None } else if j > 7 && j < 12 { Some(M::Second) } else { stuff(0, j) }, &l, 31);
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
    // In it a port to dock by: a collar with petals that guide, a ring of latches, a round door with its window and wheel.
    let n = b.sides(36, 6);
    let g = f.move_([0., 0.02, 0.]);
    b.on(c, M::Metal).hoop(&g, &[[0.34, 0.], [0.34, 0.075], [0.325, 0.095], [0.285, 0.095], [0.275, 0.080], [0.275, 0.]], n);
    b.on(c, M::Second).turned(&g, &[[0.270, 0.], [0.268, 0.030], [0.235, 0.050], [0.120, 0.062], [0.112, 0.055], [0., 0.055]], n);
    b.on(c, M::Metal).hoop(&g, &[[0.112, 0.055], [0.112, 0.070], [0.085, 0.074], [0.080, 0.056]], n / 2);
    b.on(c, M::Glass).turned(&g, &[[0.084, 0.060], [0.05, 0.068], [0., 0.071]], n / 2);
    for i in 0..3 { let q = g.turn(2, 90. + 120. * i as f64).move_([0.305, 0., 0.]); b.on(c, M::Metal).loft(&[(0.09, 0.070, 0.010), (0.17, 0.050, 0.008), (0.215, 0.030, 0.006)].map(|(z, w, t)| [[-t - 0.018 - (z - 0.09) * 0.35, -w, z], [t - 0.018 - (z - 0.09) * 0.35, -w, z], [t - 0.018 - (z - 0.09) * 0.35, w, z], [-t - 0.018 - (z - 0.09) * 0.35, w, z]].iter().map(|p| q.of(*p)).collect::<Vec<_>>()), true, [true; 2]) }
    for i in 0..12 { let q = g.turn(2, 15. + 30. * i as f64); b.on(c, M::Steel).block(&q, [0.336, -0.022, 0.012], [0.372, 0.022, 0.060], 0.006); b.on(c, M::Steel).stud(q.of([0.252, 0., 0.042]), q.z, 0.008, 6) }
    for s in [-1., 1.] { let q = g.move_([s * 0.175, 0., 0.050]); b.on(c, M::Steel).tube(&curve(&[q.of([0., -0.05, 0.]), q.of([0., -0.045, 0.030]), q.of([0., 0.045, 0.030]), q.of([0., 0.05, 0.])], 3), &|_| 0.008, 8) }
    for (x, m) in [(-1., M::Red), (1., M::Amber)] { b.on(c, M::Steel).turned(&f.move_([x * 0.44, 0.02, 0.]), &[[0.040, 0.], [0.040, 0.025], [0.032, 0.030]], 14); b.on(c, m).turned(&f.move_([x * 0.44, 0.02, 0.022]), &[[0.030, 0.], [0.026, 0.018], [0., 0.026]], 14) }
    for (x, r) in [(-0.30, 0.018), (0.30, 0.018), (-0.35, 0.012)] { b.on(c, M::Steel).tube(&curve(&[f.of([x, -0.36, 0.]), f.of([x, -0.34, 0.05]), f.of([x * 1.25, -0.10, 0.05]), f.of([x * 1.28, 0.02, 0.])], 4), &|_| r, 8) }
    // ---- the spine behind the canopy
    spine(b, &k);
    // ---- wings, fins, engines, legs
    b.pair(|b| {
        engine(b);
        let w = Foil { r: [[1.98, 0.62, 1.88], [1.98, 3.55, 1.88]], t: [[5.05, 2.55, 1.60], [5.05, 3.95, 1.60]], thick: [0.135, 0.040] };
        b.bone("flap_l", c, w.mid(0.45, 0.80), unit(sub(w.mid(0.86, 0.80), w.mid(0.08, 0.80))));
        foil(b, c, &w, &[0., 0.22, 0.46, 0.72, 1.], ("flap_l", [0.10, 0.84], 0.), 2, 51);
        fairing(b, c, &w, 0.075);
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
        let w = Foil { r: [[0.70, 1.90, 2.40], [0.70, 4.20, 2.26]], t: [[1.50, 3.95, 4.02], [1.50, 4.95, 4.02]], thick: [0.085, 0.028] };
        let w = Foil { r: w.r, t: w.t, thick: w.thick };
        b.bone("rudder_l", c, w.mid(0.45, 0.80), unit(sub(w.mid(0.86, 0.80), w.mid(0.12, 0.80))));
        foil(b, c, &w, &[0., 0.30, 0.58, 0.82, 1.], ("rudder_l", [0.14, 0.86], 0.), 2, 71);
        fairing(b, c, &w, 0.060);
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
    let floor: Vec<P> = top.iter().map(|p| [p[0] * 0.90, mix(p[1], -2.35, 0.06), 1.42]).collect();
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
    let pin = [0., s([0., v[1]])[1] + 0.13, s([0., v[1]])[2] + 0.115];
    b.bone("canopy", c, pin, [1., 0., 0.]);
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
        // The screen that stays is seen from behind once the rest is up: it has a thickness of its own.
        let glass = if bone == c { Lay { deep: 0.006, back: true, ..glass } } else { glass };
        for h in &holes { b.on(bone, M::Glass).panel(&bulge, &super::car::drawn_in(&bulge, h, -0.012), &[], &glass) }
    }
    // Two arms behind it on their pin, rams, locks along its foot, a seal on the rim.
    for x in [-1., 1.] {
        let p = bulge([x * cu * 0.42, v[1] - 0.05]);
        b.on("canopy", M::Steel).swept(&curve(&[add(p, [0., -0.06, -0.012]), add(p, [0., 0.05, 0.020]), [p[0], pin[1] - 0.05, pin[2] + 0.012], [p[0], pin[1], pin[2]]], 4), &|_| boxed(-0.026, -0.016, 0.026, 0.016, 0.006), [0., 0., 1.], false);
        b.on("canopy", M::Steel).turned(&Frame::axle([p[0], pin[1], pin[2]]), &[[0.032, -0.030], [0.032, 0.030]], 14);
        for d in [-0.046, 0.046] { b.on(c, M::Steel).slab(&Frame { o: [p[0] + d, 0., 0.], x: [0., 1., 0.], y: [0., 0., 1.], z: [1., 0., 0.] }, &round(&[(pin[1] - 0.05, pin[2] - 0.15, 0.01), (pin[1] + 0.14, pin[2] - 0.15, 0.01), (pin[1] + 0.03, pin[2] + 0.034, 0.03), (pin[1] - 0.035, pin[2] + 0.034, 0.03)], 3), -0.009, 0.009, 0.003) }
        b.on(c, M::Metal).rod([p[0] - 0.07, pin[1], pin[2]], [p[0] + 0.07, pin[1], pin[2]], 0.013, 10);
        let at = |y: f64| { let q = [x * e * 0.90, k.v(y)]; add(s(q), [0., 0., 0.]) };
        let q = at(-1.80);
        ram(b, c, "canopy", if x > 0. { "l" } else { "r" }, [q[0] * 0.92, -1.64, 1.52], [q[0] * 0.92, -1.80, q[2] + 0.035], 0.021);
        b.on("canopy", M::Steel).block(&Frame::HERE, [q[0] * 0.92 - 0.012, -1.84, q[2] + 0.02], [(q[0] * 0.92 + x * 0.10).max(q[0] * 0.92 - 0.011), -1.76, q[2] + 0.055], 0.004);
        for y in [0.2, 0.5, 0.8] { let p = bulge([x * e * 0.985, mix(cut, v[1], y)]); b.on("canopy", M::Steel).block(&Frame::at(add(p, [0., 0., 0.005])), [-0.018, -0.05, -0.03], [0.018, 0.05, 0.012], 0.005); let h = at(mix(s([0., cut])[1], s([0., v[1]])[1], y)); b.on("canopy", M::Metal).swept(&curve(&[add(h, [0., 0., 0.04]), add(h, [0., 0., -0.03]), add(h, [0., 0.03, -0.045])], 3), &|_| boxed(-0.007, -0.010, 0.007, 0.010, 0.002), [1., 0., 0.], false) }
    }
    b.on(c, M::Rubber).swept(&rim(0.012, 0.030), &|_| disc(0., 0., 0.011, 6), [0., 0., 1.], true);
    // ---- in it: a seat that can be shot out on its rails, belts, a box over the head with its handles
    let f = Frame::at([0., -2.12, 1.68]).turn(0, 8.);
    seat(b, c, &f, 0.78, true);
    let back = f.move_([0., 0.27, 0.34]).turn(0, 14.);
    b.on(c, M::Trim).slab(&Frame { o: back.of([0., 0.13, 0.]), x: back.x, y: back.z, z: mul(back.y, -1.) }, &round(&[(-0.30, -0.42, 0.04), (0.30, -0.42, 0.04), (0.30, 0.42, 0.04), (0.21, 0.66, 0.05), (-0.21, 0.66, 0.05), (-0.30, 0.42, 0.04)], 3), -0.03, 0.045, 0.010);
    b.on(c, M::Second).block(&back.move_([0., 0.09, 0.565]), [-0.19, -0.10, -0.085], [0.19, 0.05, 0.095], 0.030);
    b.on(c, M::Seat).block(&back.move_([0., -0.02, 0.50]), [-0.13, -0.035, -0.08], [0.13, 0.03, 0.09], 0.025);
    for x in [-0.085, 0.085] { let h = back.move_([x, -0.02, 0.66]); b.on(c, M::Amber).tube(&curve(&[h.of([-0.035, 0.05, 0.]), h.of([-0.036, 0., 0.030]), h.of([0.036, 0., 0.030]), h.of([0.035, 0.05, 0.])], 4), &|_| 0.0085, 8); for i in 0..4 { let t = -0.024 + 0.016 * i as f64; b.on(c, M::Trim).rod(h.of([t - 0.003, 0., 0.0305]), h.of([t + 0.003, 0., 0.0305]), 0.0092, 8) } }
    for x in [-1., 1.] {
        b.on(c, M::Metal).swept(&[back.of([x * 0.17, 0.17, -0.55]), back.of([x * 0.17, 0.17, 0.60])], &|_| vec![[-0.030, -0.02], [0.030, -0.02], [0.030, -0.01], [0.012, -0.01], [0.012, 0.02], [-0.012, 0.02], [-0.012, -0.01], [-0.030, -0.01]], back.y, false);
        // Side panels with a handle, belts over the shoulders and across the lap to one buckle.
        b.on(c, M::Trim).slab(&Frame { o: f.of([x * 0.335, 0., 0.]), x: f.y, y: f.z, z: f.x }, &round(&[(-0.27, -0.14, 0.03), (0.27, -0.14, 0.03), (0.30, 0.16, 0.04), (0.10, 0.12, 0.05), (-0.27, 0.02, 0.04)], 3), -0.016, 0.016, 0.006);
        b.on(c, M::Red).block(&f.move_([x * 0.355, -0.19, 0.035]), [-0.010, -0.045, -0.014], [0.010, 0.045, 0.014], 0.005);
        b.on(c, M::Second).swept(&curve(&[back.of([x * 0.075, -0.02, 0.40]), back.of([x * 0.095, -0.105, 0.32]), back.of([x * 0.100, -0.115, 0.08]), back.of([x * 0.060, -0.125, -0.12]), f.of([x * 0.018, -0.02, 0.125])], 4), &|_| boxed(-0.0215, -0.002, 0.0215, 0.002, 0.001), [0., -1., 0.3], false);
        b.on(c, M::Metal).block(&back.move_([x * 0.100, -0.118, 0.06]), [-0.026, -0.004, -0.018], [0.026, 0.003, 0.018], 0.002);
        b.on(c, M::Second).swept(&curve(&[f.of([x * 0.29, 0.10, 0.03]), f.of([x * 0.22, 0.04, 0.120]), f.of([x * 0.02, -0.02, 0.125])], 4), &|_| boxed(-0.0215, -0.002, 0.0215, 0.002, 0.001), [0., 0., 1.], false);
    }
    b.on(c, M::Metal).turned(&Frame::along(f.of([0., -0.02, 0.126]), [0., -0.4, 1.], [1., 0., 0.]), &[[0.034, 0.], [0.034, 0.010], [0.026, 0.016], [0., 0.017]], 16);
    b.on(c, M::Cabin).block(&Frame::HERE, [-0.24, -2.34, 1.42], [0.24, -1.86, 1.56], 0.02);
    // Behind it a wall, a deck up to the rim with black boxes on it, their handles and plugs.
    let wide = |y: f64| s([cu, k.v(y)])[0] - 0.05;
    let deck = s([0., v[1]])[2] - 0.17;
    b.on(c, M::Cabin).block(&Frame::HERE, [-wide(-1.60) * 0.94, -1.70, 1.42], [wide(-1.60) * 0.94, -1.665, deck], 0.004);
    b.on(c, M::Cabin).block(&Frame::HERE, [-wide(-1.60), -1.70, deck - 0.02], [wide(-1.60), s([0., v[1]])[1] - 0.03, deck], 0.004);
    for (x, w, h) in [(-0.33, 0.14, 0.10), (0.33, 0.14, 0.10)] { b.on(c, M::Trim).block(&Frame::HERE, [x - w, -1.66, deck], [x + w, -1.48, deck + h], 0.010); b.on(c, M::Metal).tube(&curve(&[[x - 0.06, -1.665, deck + 0.05], [x - 0.055, -1.69, deck + 0.05], [x + 0.055, -1.69, deck + 0.05], [x + 0.06, -1.665, deck + 0.05]], 3), &|_| 0.005, 6); for d in [-0.10, 0.10] { b.on(c, M::Steel).stud([x + d, -1.662, deck + 0.05], [0., -1., 0.], 0.008, 6) } }
    // Before it the panel, under a hood that runs forward to the rim, with a post for the glass one aims through.
    let py = -2.86;
    let top = s([0., k.v(py)])[2] - 0.02;
    let desk = facing([0., py, top - 0.23], 14.);
    let half = wide(py) * 0.96;
    b.on(c, M::Cabin).slab(&desk, &round(&[(-half, -0.12, 0.03), (-0.17, -0.12, 0.03), (-0.15, -0.36, 0.03), (0.15, -0.36, 0.03), (0.17, -0.12, 0.03), (half, -0.12, 0.03), (half * 0.96, 0.15, 0.06), (0.17, 0.205, 0.05), (-0.17, 0.205, 0.05), (-half * 0.96, 0.15, 0.06)], 3), -0.14, 0., 0.010);
    let n = b.sides(20, 6);
    let hood = |u: f64, v: f64| { let x = 2. * u - 1.; let y0 = s([0., k.v(-3.70)])[1]; let y = mix(y0, py + 0.12, v); let w = mix(wide(-3.70), half, v); [x * w, y, s([0.6 * cu * x, k.v(y)])[2] - 0.045 + 0.035 * ease(0.4, 1., v) * (1. - x.powi(4)) - 0.10 * x.abs().powi(6) * v] };
    b.on(c, M::Trim).grid(&hood, n, 8, true);
    b.on(c, M::Trim).swept(&(0..=n).map(|i| hood(i as f64 / n as f64, 1.)).collect::<Vec<_>>(), &|_| boxed(-0.012, -0.012, 0.012, 0.012, 0.008), [0., 0., 1.], false);
    for (x, y, w, h) in [(-half * 0.62, 0.005, 0.120, 0.095), (half * 0.62, 0.005, 0.120, 0.095), (0., 0.065, 0.110, 0.095), (0., -0.245, 0.110, 0.080)] {
        let g = desk.move_([x, y, 0.]);
        b.on(c, M::Trim).block(&g, [-w - 0.022, -h - 0.022, 0.], [w + 0.022, h + 0.022, 0.014], 0.005);
        screen(b, c, &g.move_([0., 0., 0.015]), w, h);
        for i in 0..5 { let t = -0.8 + 0.4 * i as f64; b.on(c, M::Cabin).block(&g.move_([t * w, -h - 0.012, 0.014]), [-0.010, -0.005, 0.], [0.010, 0.005, 0.005], 0.002); b.on(c, M::Cabin).block(&g.move_([t * w, h + 0.012, 0.014]), [-0.010, -0.005, 0.], [0.010, 0.005, 0.005], 0.002) }
    }
    buttons(b, c, &desk.move_([0., -0.085, 0.002]), [7, 2], [0.032, 0.024]);
    for x in [-1., 1.] { dial(b, c, &desk.move_([x * 0.185, 0.115, 0.004]), 0.030, 0.3 + 0.2 * x); knob(b, c, &desk.move_([x * 0.185, -0.085, 0.002]), 0.014) }
    let g = Frame { o: [0., py - 0.05, top + 0.02], x: [1., 0., 0.], y: unit([0., -0.45, 0.89]), z: unit([0., 0.89, 0.45]) };
    b.on(c, M::Trim).block(&Frame::at([0., py - 0.05, top - 0.01]), [-0.085, -0.10, -0.03], [0.085, 0.07, 0.035], 0.010);
    for x in [-0.092, 0.092] { b.on(c, M::Trim).swept(&[g.of([x, 0., 0.]), g.of([x, 0.17, 0.])], &|t| boxed(-0.004, -0.020 + 0.008 * t, 0.004, 0.020 - 0.008 * t, 0.001), g.z, false) }
    b.on(c, M::Glass).slab(&g, &round(&[(-0.088, 0.02, 0.01), (0.088, 0.02, 0.01), (0.088, 0.19, 0.03), (-0.088, 0.19, 0.03)], 3), -0.002, 0.003, 0.);
    // Consoles along both sides, in steps, full of what one sets by hand; ribs and wires on the walls over them.
    for x in [-1., 1.] {
        let out = |y: f64| wide(y) * 0.93;
        let (z0, z1) = (1.42, 1.86);
        b.on(c, M::Cabin).loft(&[-2.74, -2.72, -1.72, -1.70].map(|y| { let k = if y == -2.74 || y == -1.70 { 0.006 } else { 0. }; let o = [[0.375 + k, z0], [out(y), z0], [out(y), z1 - k], [0.375 + k, z1 - k]]; let l: Vec<P> = o.iter().map(|q| [x * q[0], y, q[1]]).collect(); if x > 0. { l.into_iter().rev().collect() } else { l } }), true, [true; 2]);
        let up = |y: f64, d: f64| Frame { o: [x * mix(0.375, out(y), d), y, z1], x: [-1., 0., 0.], y: [0., -1., 0.], z: [0., 0., 1.] };
        let w = (out(-2.2) - 0.375) / 2.;
        for (i, y) in [-2.62, -2.43, -1.96, -1.79].into_iter().enumerate() {
            let g = up(y, 0.5);
            b.on(c, M::Trim).block(&g, [-w * 0.86, -0.078, -0.002], [w * 0.86, 0.078, 0.006], 0.003);
            for (u, v) in [(-1., -1.), (1., -1.), (1., 1.), (-1., 1.)] { b.on(c, M::Metal).stud(g.of([u * w * 0.78, v * 0.068, 0.006]), g.z, 0.0045, 6) }
            match (i + (x > 0.) as usize) % 4 {
                0 => buttons(b, c, &g.move_([0., 0., 0.006]), [3, 4], [w * 0.42, 0.030]),
                1 => for (u, v) in [(-0.4, 0.035), (0.4, 0.035), (-0.4, -0.035), (0.4, -0.035)] { knob(b, c, &g.move_([u * w, v, 0.006]), 0.017) },
                2 => for u in 0..4 { let q = g.move_([(-0.55 + 0.37 * u as f64) * w, 0., 0.006]); b.on(c, M::Steel).turned(&q, &[[0.010, 0.], [0.010, 0.006], [0.005, 0.008]], 10); b.on(c, M::Metal).tube(&[q.of([0., 0., 0.]), q.of([0., if u % 2 == 0 { 0.012 } else { -0.012 }, 0.030])], &|t| 0.0035 + 0.002 * t, 8); b.on(c, if u == 1 { M::Red } else { M::Plate }).block(&q, [-0.012, 0.030, 0.], [0.012, 0.038, 0.001], 0.) },
                _ => { screen(b, c, &g.move_([0., 0.015, 0.008]), w * 0.70, 0.045); buttons(b, c, &g.move_([0., -0.055, 0.004]), [4, 1], [w * 0.34, 0.022]) }
            }
        }
        for i in 0..5 { let y = mix(-3.0, -1.74, i as f64 / 4.); let (a, z) = (wide(y), s([cu, k.v(y)])[2] - 0.05); b.on(c, M::Second).swept(&[[x * a * 0.945, y, z1], [x * (a + 0.004), y, z]], &|_| boxed(-0.018, -0.012, 0.018, 0.012, 0.003), [x, 0., 0.], false) }
        for (z, r) in [(1.95, 0.011), (1.985, 0.008)] { b.on(c, M::Rubber).tube(&(0..=8).map(|i| { let y = mix(-3.0, -1.72, i as f64 / 8.); [x * (wide(y) * 0.955 - 0.012), y, z + 0.008 * (i % 2) as f64] }).collect::<Vec<_>>(), &|_| r, 7) }
        // A foot's pedal.
        pedals(b, c, &facing([x * 0.13, -3.02, 1.60], -20.), &[(0., 0.050, 0.060)]);
    }
    for (n, x, y) in [("stick", -0.47, -2.20), ("throttle", 0.47, -2.20)] {
        let p = [x, y, 1.86];
        b.bone(n, c, p, [1., 0., 0.]);
        b.on(c, M::Rubber).turned(&Frame::at(p), &[[0.062, 0.], [0.058, 0.012], [0.044, 0.018], [0.040, 0.030], [0.028, 0.036], [0.014, 0.046]], 18);
        b.on(n, M::Metal).rod(p, add(p, [0., -0.01, 0.075]), 0.011, 10);
        let g = Frame::along(add(p, [0., -0.012, 0.070]), [0., -0.20, 1.], [1., 0., 0.]);
        let l = [(0.017, 0.022, 0.), (0.021, 0.028, 0.012), (0.018, 0.025, 0.045), (0.020, 0.027, 0.080), (0.027, 0.034, 0.108), (0.026, 0.032, 0.128), (0.014, 0.018, 0.140)];
        b.on(n, M::Trim).loft(&l.map(|(a, d, z)| disc(0., 0., 1., 16).iter().map(|q| g.of([q[0] * a, q[1] * d - 0.10 * (z - 0.06f64).max(0.), z])).collect::<Vec<_>>()), true, [true; 2]);
        b.on(n, M::Red).stud(g.of([0.009, -0.012, 0.136]), g.z, 0.007, 10);
        b.on(n, M::Metal).turned(&g.move_([-0.010, -0.008, 0.134]), &[[0.007, 0.], [0.005, 0.008], [0.008, 0.010], [0., 0.013]], 10);
        b.on(n, M::Metal).swept(&curve(&[g.of([0., -0.026, 0.085]), g.of([0., -0.046, 0.075]), g.of([0., -0.040, 0.050])], 3), &|_| boxed(-0.006, -0.0025, 0.006, 0.0025, 0.001), g.x, false);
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
    b.on(c, M::Paint).block(&Frame::at([1.0, 1.25, 1.86]), [-0.32, -1.25, -0.17], [-0.01, 1.75, 0.17], 0.06);
    b.on(c, M::Paint).block(&Frame::at([2.02, 2.05, 1.88]), [-0.14, -1.50, -0.115], [0.02, 1.45, 0.115], 0.05);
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
    // Deep in it a plate full of burners, each a small mouth with fire behind it, held by a cross of gutters.
    let mouths: Vec<(f64, f64, f64)> = [(0.185, 10usize, 0.022), (0.270, 15, 0.024), (0.360, 20, 0.025)].iter().flat_map(|(r, n, o)| (0..*n).map(move |i| { let a = TAU * (i as f64 + 0.5 * (*n % 2) as f64) / *n as f64; (r * a.cos(), r * a.sin(), *o) })).collect();
    let holes: Vec<Vec<Q>> = mouths.iter().map(|(x, y, r)| disc(*x, *y, *r, 10)).collect();
    b.on(p, M::Steel).plate(&g.move_([0., 0., -0.03]), &disc(0., 0., 0.445, n), &holes, 0.012, 0.002);
    b.on(p, M::Glow).turned(&g, &[[0.44, -0.085], [0.44, -0.075], [0., -0.070]], n / 2);
    for (x, y, r) in &mouths { b.on(p, M::Metal).hoop(&g.move_([*x, *y, -0.031]), &[[r * 1.30, 0.], [r * 1.22, 0.012], [r * 1.02, 0.014], [r * 0.98, -0.004]], 10) }
    b.on(p, M::Steel).turned(&g, &[[0.13, -0.05], [0.135, 0.04], [0.115, 0.15], [0.065, 0.28], [0.022, 0.36], [0., 0.37]], 24);
    for r in [0.228, 0.315] { b.on(p, M::Trim).hoop(&g, &[[r - 0.014, 0.050], [r, 0.012], [r + 0.014, 0.050], [r + 0.010, 0.052], [r, 0.022], [r - 0.010, 0.052], [r - 0.014, 0.050]], n / 2) }
    for i in 0..5 { let q = g.turn(2, 72. * i as f64 + 18.); b.on(p, M::Trim).swept(&[q.of([0.11, 0., 0.060]), q.of([0.465, 0., 0.030])], &|_| vec![[-0.012, -0.016], [0.012, -0.016], [0.004, 0.020], [-0.004, 0.020]], g.z, false) }
    // Hoops round the lining, burnt blue and brown by what passes them.
    for i in 0..4 { let z = 0.12 + 0.13 * i as f64; let r = 0.480 - 0.010 * (i * i) as f64 * 0.6; b.on(p, M::Metal).hoop(&g, &[[r, z - 0.012], [r - 0.012, z - 0.006], [r - 0.012, z + 0.006], [r, z + 0.012]], n) }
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
