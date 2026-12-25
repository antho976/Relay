//! What vehicles have in common: tyres and wheels, brakes and springs, seats, steering wheels, lamps, pipes.

use super::rig::{Rig, M};
use super::shell::*;
use std::f64::consts::TAU;

/// How a tyre's tread is cut.
#[derive(Clone, Copy, PartialEq)]
pub enum Tread { Road, Rough, Truck, Bike }

#[derive(Clone, Copy, PartialEq)]
pub enum Rim { Alloy, Steel, Truck, Spokes, Cast }

#[derive(Clone, Copy)]
pub struct Wheel { pub r: f64, pub wide: f64, pub rim: f64, pub tread: Tread, pub kind: Rim, pub disc: f64 }

/// A tyre about a frame's z, which goes out of the vehicle. `flat`: how much of its height has gone out of it.
fn tyre(s: &mut Shell, f: &Frame, w: &Wheel, pitches: usize, n: usize) {
    let (r, h, rim) = (w.r, w.wide / 2., w.rim);
    let bulge = h * match w.tread { Tread::Bike => 1., _ => 1.04 };
    let tall = r - rim;
    if w.tread == Tread::Bike {
        // Round across, cut by slanting grooves.
        let m = 9;
        let deep = r * 0.016;
        for side in [-1., 1.] {
            let (k, per) = (pitches, 4);
            let col: Vec<(f64, bool)> = (0..k).flat_map(|i| [0., 0.10, 0.16, 0.94].iter().enumerate().map(move |(j, c)| (((i as f64 + c) / k as f64) * TAU, j < 2 && j + 1 < per)).collect::<Vec<_>>()).collect();
            let rows: Vec<Vec<P>> = (0..=m).map(|j| {
                let t = j as f64 / m as f64;
                let a = t * 1.45;
                col.iter().map(|(c, cut)| {
                    let cutting = (*cut && t > 0.12 && t < 0.86) || j == 0;
                    let q = r - tall * 0.92 * (1. - a.cos()) - if cutting { deep } else { 0. };
                    let c = c - side * t * 0.16;
                    let a = [q * c.cos(), q * c.sin(), side * h * a.sin()];
                    f.of(a)
                }).collect()
            }).collect();
            let rows: Vec<_> = if side > 0. { rows } else { rows.into_iter().rev().collect() };
            s.loft(&rows, true, [false; 2]);
            let l = [[r - tall * 0.80, side * h * 0.985], [r - tall * 0.92, side * h * 0.90], [rim + 0.004, side * h * 0.66], [rim - 0.004, side * h * 0.58]];
            let l: Vec<Q> = if side > 0. { l.to_vec() } else { l.iter().rev().copied().collect() };
            s.hoop(f, &l, n);
        }
        return;
    }
    // Rows across the tread, from its middle out: how far out, whether that is a groove round it.
    let (rows, deep, skew, gap): (&[(f64, bool)], f64, f64, f64) = match w.tread {
        Tread::Road => (&[(0.02, false), (0.13, false), (0.15, true), (0.21, true), (0.23, false), (0.50, false), (0.52, true), (0.58, true), (0.60, false), (0.86, false)], 0.007, 0.35, 0.10),
        Tread::Rough => (&[(0.03, false), (0.22, false), (0.26, true), (0.34, true), (0.38, false), (0.60, false), (0.64, true), (0.70, true), (0.74, false), (0.96, false)], 0.013, 0.22, 0.26),
        _ => (&[(0.02, false), (0.24, false), (0.26, true), (0.31, true), (0.33, false), (0.62, false), (0.64, true), (0.69, true), (0.71, false), (0.95, false)], 0.014, 0.10, 0.12),
    };
    let crown = 0.012 * (r / 0.33);
    for side in [-1., 1.] {
        let col: Vec<(f64, bool)> = (0..pitches).flat_map(|i| [(0.02, true), (gap - 0.02, true), (gap + 0.02, false), (0.98, false)].map(|(c, cut)| ((i as f64 + c) / pitches as f64 * TAU, cut))).collect();
        let mut line: Vec<Vec<P>> = rows.iter().enumerate().map(|(j, (x, round))| {
            // Every other row of blocks stands half a block on.
            let on = if (j / 4 + (side > 0.) as usize) % 2 == 1 { 0.5 / pitches as f64 * TAU } else { 0. };
            let inner = w.tread == Tread::Road && j < 2;
            col.iter().map(|(c, cut)| {
                let q = r - crown * x * x * x - if *round || (*cut && !inner) { deep } else { 0. };
                let c = c + on - side * x * skew * TAU / pitches as f64 * 2.;
                f.of([q * c.cos(), q * c.sin(), side * x * h])
            }).collect()
        }).collect();
        // Down over the shoulder, the blocks' ends seen on it.
        let last = rows.len() - 1;
        let on = if (last / 4 + (side > 0.) as usize) % 2 == 1 { 0.5 / pitches as f64 * TAU } else { 0. };
        line.push(col.iter().map(|(c, cut)| { let q = r - crown - deep * if *cut { 1.8 } else { 1.5 }; let c = c + on - side * rows[last].0 * skew * TAU / pitches as f64 * 2.; f.of([q * c.cos(), q * c.sin(), side * h * if *cut { 0.965 } else { 1.015 }]) }).collect());
        line.push(col.iter().map(|(c, _)| { let q = r - crown - deep * 2.6; let c = c + on - side * rows[last].0 * skew * TAU / pitches as f64 * 2.; f.of([q * c.cos(), q * c.sin(), side * h * 0.97]) }).collect());
        if side < 0. { line.reverse() }
        s.loft(&line, true, [false; 2]);
        let l = [[r - crown - deep * 1.7, 0.975 * h], [r - tall * 0.24, bulge * 1.01], [r - tall * 0.30, bulge * 1.035], [r - tall * 0.52, bulge * 1.045], [r - tall * 0.56, bulge * 1.02], [r - tall * 0.80, bulge * 0.965], [r - tall * 0.86, bulge * 0.99], [rim + 0.010, bulge * 0.93], [rim + 0.002, bulge * 0.86], [rim - 0.006, h * 0.80]].map(|[a, b]| [a, side * b]);
        let l: Vec<Q> = if side > 0. { l.to_vec() } else { l.iter().rev().copied().collect() };
        s.hoop(f, &l, n);
    }
    // The band under its middle groove.
    s.hoop(f, &[[r - deep, -h * 0.05], [r - deep, h * 0.05]], n);
}

/// The wheel alone, about a frame's z.
fn rim(b: &mut Rig, bone: &str, f: &Frame, w: &Wheel) {
    let (r, h) = (w.rim, w.wide / 2.);
    let n = b.sides(44, 4);
    let bead = |z: f64, s: f64| [r + 0.006, z * s];
    match w.kind {
        Rim::Alloy | Rim::Cast => {
            let bike = w.kind == Rim::Cast;
            let face = if bike { h * 0.25 } else { h * 0.62 };
            // The well, seen from both sides, and its bright lip.
            let lip = [bead(h * 0.70, 1.), [r + 0.008, h * 0.84], [r + 0.002, h * 0.885], [r - 0.010, h * 0.88], [r - 0.018, h * 0.80], [r - 0.026, h * 0.55], [r - 0.034, 0.], [r - 0.030, -h * 0.6], [r - 0.014, -h * 0.84], [r + 0.004, -h * 0.86], [r + 0.008, -h * 0.80], bead(-h * 0.7, 1.)];
            b.on(bone, M::Metal).hoop(f, &lip, n);
            let spokes = 5;
            for i in 0..spokes {
                let a = TAU * i as f64 / spokes as f64;
                for (half, o) in if bike { [(-1., 0.10), (1., 0.10)] } else { [(-1., 0.17), (1., 0.17)] } {
                    let m = 6;
                    let at = |t: f64, a: f64, z: f64| { let q = mix(r * 0.20, r - 0.022, t); f.of([q * a.cos(), q * a.sin(), z]) };
                    let rings: Vec<Vec<P>> = (0..=m).map(|k| {
                        let t = k as f64 / m as f64;
                        let mid = a + half * o * (0.35 + 0.65 * t) * if bike { 0.9 } else { 1. };
                        let q = mix(r * 0.20, r - 0.022, t);
                        let wide = (if bike { 0.013 } else { mix(0.024, 0.0165, t) }) / q;
                        let top = face - (if bike { 0. } else { h * 0.16 * (1. - t).powi(2) }) + if bike { 0. } else { h * 0.10 * (t * 3.0).sin().max(0.) };
                        let deep = if bike { h * 0.5 } else { mix(0.050, 0.034, t) };
                        vec![at(t, mid - wide, top - deep), at(t, mid + wide * 0.8, top - deep), at(t, mid + wide, top - 0.008), at(t, mid + wide * 0.66, top), at(t, mid - wide * 0.66, top), at(t, mid - wide, top - 0.008)]
                    }).collect();
                    b.on(bone, M::Metal).loft(&rings, true, [false, false]);
                }
            }
            let c = if bike { h * 0.72 } else { face - h * 0.10 };
            b.on(bone, M::Metal).turned(f, &[[r * 0.30, c - 0.055], [r * 0.30, c - 0.012], [r * 0.27, c - 0.002], [r * 0.16, c], [r * 0.15, c - 0.008]], n / 2);
            b.on(bone, M::Trim).turned(f, &[[r * 0.148, c - 0.012], [r * 0.148, c - 0.002], [r * 0.10, c + 0.002], [0., c + 0.003]], n / 2);
            if !bike { for i in 0..5 { let a = TAU * (i as f64 + 0.5) / 5.; let o = f.move_([r * 0.225 * a.cos(), r * 0.225 * a.sin(), c - 0.004]); b.on(bone, M::Steel).turned(&o, &[[0.0135, -0.006], [0.0135, 0.001], [0.0115, 0.0035], [0.0085, 0.0035], [0.0085, 0.010], [0.007, 0.012]], 6) } }
            // Its valve.
            let v = f.move_([r - 0.026, 0., face * 0.6]);
            b.on(bone, M::Rubber).rod(v.o, v.of([-0.012, 0., 0.030]), 0.0035, 6);
        }
        Rim::Steel | Rim::Truck => {
            let truck = w.kind == Rim::Truck;
            let lip = [bead(h * 0.70, 1.), [r + 0.010, h * 0.86], [r + 0.002, h * 0.90], [r - 0.010, h * 0.88], [r - 0.020, h * 0.72], [r - 0.040, h * 0.45], [r - 0.050, 0.], [r - 0.030, -h * 0.72], [r + 0.004, -h * 0.88], bead(-h * 0.7, 1.)];
            b.on(bone, M::Metal).hoop(f, &lip, n);
            // A dished disc with holes to lift it by.
            let z = |q: f64| { let t = q / r; if truck { mix(h * 0.30, -h * 0.10, ease(0.45, 0.95, t)) + h * 0.12 * ease(0.52, 0.44, t) } else { h * (0.36 + 0.22 * ease(0.30, 0.46, t) - 0.42 * ease(0.62, 0.98, t)) } };
            let holes = if truck { 8 } else { 10 };
            let hole = |i: usize| -> Vec<Q> { let a = TAU * (i as f64 + 0.5) / holes as f64; let (q, k) = (r * 0.745, if truck { r * 0.115 } else { r * 0.072 }); (0..10).map(|j| { let t = TAU * j as f64 / 10.; let (x, y) = (q + k * t.cos(), k * 1.05 * t.sin()); [x * a.cos() - y * a.sin(), x * a.sin() + y * a.cos()] }).collect() };
            let s = |q: Q| f.of([q[0], q[1], z(q[0].hypot(q[1]))]);
            let l = Lay { step: r * 0.16 * b.coarse, gap: 0., r: 0.003, deep: 0.007, back: true, ..Lay::default() };
            let mut all: Vec<Vec<Q>> = (0..holes).map(hole).collect();
            all.push(disc(0., 0., r * 0.24, 16));
            b.on(bone, M::Metal).panel(&s, &disc(0., 0., r - if truck { 0.046 } else { 0.034 }, n), &all, &l);
            let c = z(0.);
            let hub = if truck { 0.075 * r / 0.28 } else { 0.03 };
            b.on(bone, if truck { M::Steel } else { M::Trim }).turned(f, &[[r * 0.25, c - 0.05], [r * 0.25, c + 0.004], [r * 0.225, c + hub * 0.75], [r * 0.20, c + hub * 0.95], [r * 0.12, c + hub], [0., c + hub * 1.02]], n / 2);
            let k = if truck { 10 } else { 5 };
            for i in 0..k { let a = TAU * i as f64 / k as f64; let q = r * if truck { 0.36 } else { 0.31 }; let o = f.move_([q * a.cos(), q * a.sin(), z(q)]); let s = if truck { 1.35 } else { 1. }; b.on(bone, M::Steel).turned(&o, &[[0.0155 * s, -0.004], [0.0155 * s, 0.002], [0.012 * s, 0.004], [0.012 * s, 0.018], [0.009 * s, 0.021]], 6) }
        }
        Rim::Spokes => {}
    }
}

/// A road wheel on `wheel_<name>`, which turns, on `hub_<name>`, which steers and springs. Its left: out is +x.
pub fn wheel(b: &mut Rig, name: &str, at: P, w: &Wheel, twin: bool) {
    let (hub, bone) = (format!("hub_{name}"), format!("wheel_{name}"));
    let f = Frame::axle(at);
    let pitches = b.sides(match w.tread { Tread::Road => 46, Tread::Rough => 26, Tread::Bike => 26, Tread::Truck => 40 }, 2);
    let n = b.sides(40, 4);
    tyre(b.on(&bone, M::Rubber), &f, w, pitches, n);
    rim(b, &bone, &f, w);
    if twin {
        // The one behind it, of a pair.
        let g = Frame::axle([at[0] - w.wide * 1.12, at[1], at[2]]);
        tyre(b.on(&bone, M::Rubber), &g, w, pitches, n);
        b.on(&bone, M::Metal).hoop(&g, &[[w.rim + 0.004, w.wide * 0.42], [w.rim - 0.012, w.wide * 0.40], [w.rim - 0.05, 0.], [w.rim - 0.012, -w.wide * 0.40], [w.rim + 0.004, -w.wide * 0.42]], n);
    }
    // Brake: a vented disc that turns with it, a caliper that does not.
    let d = w.disc;
    if d > 0. {
        let z = -w.wide * 0.10;
        let g = f.move_([0., 0., z]);
        let steel = b.on(&bone, M::Steel);
        steel.hoop(&g, &[[d * 0.42, 0.013], [d * 0.42, -0.013]], n / 2);
        for (a, c) in [(0.004, 0.013), (-0.013, -0.004)] { steel.hoop(&g, &[[d * 0.55, a], [d * 0.985, a], [d, a + 0.002], [d, c - 0.002], [d * 0.985, c], [d * 0.55, c], [d * 0.55, a]], n) }
        steel.turned(&g, &[[d * 0.55, -0.02], [d * 0.55, 0.030], [d * 0.50, 0.040], [d * 0.2, 0.040]], n / 2);
        let cal = b.on(&hub, M::Second);
        let o: Vec<Q> = arc(0., 0., d * 1.06, 148., 212., 7).into_iter().chain(arc(0., 0., d * 0.60, 208., 152., 6)).collect();
        cal.slab(&g, &o, -0.050, -0.018, 0.006);
        cal.slab(&g, &o, 0.018, 0.044, 0.006);
        cal.slab(&g, &arc(0., 0., d * 1.10, 150., 210., 6).into_iter().chain(arc(0., 0., d * 1.02, 210., 150., 6)).collect::<Vec<_>>(), -0.045, 0.040, 0.004);
        b.on(&hub, M::Steel).turned(&g, &[[d * 0.34, -0.11], [d * 0.34, -0.03], [d * 0.24, -0.02], [d * 0.24, 0.]], 12);
    }
}

/// A coil spring round a damper, from its foot to its head.
pub fn strut(s: &mut Shell, coil: &mut Shell, a: P, b: P, r: f64, wire: f64, turns: f64) {
    let f = Frame::along(a, sub(b, a), [1., 0., 0.]);
    let l = len(sub(b, a));
    s.turned(&f, &[[r * 0.42, 0.], [r * 0.42, l * 0.46], [r * 0.36, l * 0.48], [r * 0.16, l * 0.48], [r * 0.16, l]], 12);
    s.turned(&f, &[[r * 1.12, l * 0.20], [r * 1.16, l * 0.215], [r * 0.4, l * 0.23]], 14);
    s.turned(&f, &[[r * 0.4, l * 0.92], [r * 1.15, l * 0.935], [r * 1.12, l * 0.955], [r * 0.3, l * 0.99]], 14);
    let n = (turns * 12.) as usize;
    let line: Vec<P> = (0..=n).map(|i| { let t = i as f64 / n as f64; let a = t * turns * TAU; f.of([r * a.cos(), r * a.sin(), l * mix(0.225 + wire / l, 0.93 - wire / l, t)]) }).collect();
    coil.tube(&line, &|_| wire, 6);
}

/// Something stuffed: a block of a frame, `size` whole, rounder the more `k` (2 an egg, 6 a box).
pub fn cushion(s: &mut Shell, f: &Frame, size: P, k: f64, n: usize) {
    let e = 2. / k;
    let p = |x: f64, e: f64| x.signum() * x.abs().powf(e);
    let at = |u: f64, v: f64| {
        let (a, c) = (u * TAU, (v - 0.5) * std::f64::consts::PI);
        f.of([size[0] / 2. * p(c.cos(), e) * p(a.cos(), e), size[1] / 2. * p(c.cos(), e) * p(a.sin(), e), size[2] / 2. * p(c.sin(), e)])
    };
    // Angles closer where it is bent more.
    let even = |t: f64, m: f64| { let x = t * m; let (i, r) = (x.floor(), x.fract()); (i + 0.5 + 0.5 * (2. * r - 1.).signum() * (2. * r - 1.).abs().powf(0.75)) / m };
    s.grid(&|u, v| at(even(u, 4.), v), n, n * 3 / 4, true);
}

/// A seat that looks to -y, its cushion's middle at a frame's origin.
pub fn seat(b: &mut Rig, bone: &str, f: &Frame, w: f64, bucket: bool) {
    let (n, k) = (b.sides(24, 8), b.sides(12, 8));
    let s = b.on(bone, M::Seat);
    let low = f.move_([0., 0.02, 0.]).turn(0, -6.);
    cushion(s, &low, [w * 0.72, 0.50, 0.15], 4., n);
    let back = f.move_([0., 0.27, 0.34]).turn(0, 14.);
    cushion(s, &back, [w * 0.70, 0.13, 0.62], 4., n);
    // Sewn across in channels.
    for i in 0..5 { cushion(s, &low.move_([0., -0.185 + 0.082 * i as f64, 0.058]), [w * 0.54, 0.088, 0.060], 3.2, k) }
    for i in 0..6 { cushion(s, &back.move_([0., -0.050, -0.215 + 0.086 * i as f64]), [w * 0.52, 0.056, 0.092], 3.2, k) }
    if bucket { for x in [-1., 1.] {
        cushion(s, &f.move_([x * w * 0.40, 0.02, 0.025]).turn(0, -6.).turn(1, x * 14.), [w * 0.19, 0.50, 0.17], 3., n);
        cushion(s, &back.move_([x * w * 0.38, -0.035, -0.04]).turn(2, x * 16.), [w * 0.17, 0.16, 0.50], 3., n);
    } }
    cushion(s, &back.move_([0., 0., 0.42]), [w * 0.50, 0.10, 0.17], 3., n);
    let m = b.on(bone, M::Metal);
    for x in [-1., 1.] { m.rod(back.of([x * w * 0.13, 0., 0.28]), back.of([x * w * 0.13, 0., 0.37]), 0.006, 6) }
    let t = b.on(bone, M::Cabin);
    t.block(f, [-w * 0.36, -0.20, -0.15], [w * 0.36, 0.24, -0.06], 0.02);
    t.block(&back.move_([0., 0.055, 0.]), [-w * 0.31, 0., -0.27], [w * 0.31, 0.03, 0.27], 0.02);
}

/// The face of a clock, seen from where its frame's z points, x to its right: marks round it, a needle, a small counter that is lit.
pub fn dial(b: &mut Rig, bone: &str, f: &Frame, r: f64, says: f64) {
    let n = b.sides(28, 8);
    b.on(bone, M::Trim).turned(f, &[[r, 0.], [r * 0.97, 0.0012], [0., 0.0014]], n);
    let ray = |a: f64| { let (s, c) = a.to_radians().sin_cos(); Frame { x: add(mul(f.x, c), mul(f.y, s)), y: sub(mul(f.y, c), mul(f.x, s)), ..*f } };
    for i in 0..21 {
        let long = if i % 2 == 0 { 0.22 } else { 0.11 };
        let m = if i > 17 { M::Red } else { M::Plate };
        b.on(bone, m).block(&ray(222. - 13.2 * i as f64), [r * (0.91 - long), -r * 0.016, 0.0010], [r * 0.91, r * 0.016, 0.0021], 0.);
    }
    b.on(bone, M::Red).block(&ray(222. - 264. * says), [-r * 0.14, -r * 0.022, 0.0025], [r * 0.80, r * 0.022, 0.0036], 0.);
    b.on(bone, M::Cabin).turned(f, &[[r * 0.11, 0.001], [r * 0.10, 0.0050], [0., 0.0054]], 12);
    b.on(bone, M::Glow).block(f, [-r * 0.24, -r * 0.62, 0.0008], [r * 0.24, -r * 0.44, 0.0019], 0.);
}

/// A screen, half as wide and high as said: a dark pane, and on it lit lines, a ring, bars, a row of keys.
pub fn screen(b: &mut Rig, bone: &str, f: &Frame, w: f64, h: f64) {
    b.on(bone, M::Trim).block(f, [-w, -h, -0.004], [w, h, 0.0022], 0.0015);
    let (u, up) = (w.min(h), 0.0032);
    let s = b.on(bone, M::Glow);
    let mut bar = |x: f64, y: f64, x1: f64, y1: f64| s.block(f, [x, y, 0.0015], [x1, y1, up], 0.);
    let t = u * 0.035;
    bar(-w * 0.90, h * 0.70, w * 0.90, h * 0.70 + t);
    bar(-w * 0.90, h * 0.79, -w * 0.50, h * 0.88);
    bar(w * 0.66, h * 0.79, w * 0.90, h * 0.88);
    for i in 0..5 { let x = w * (-0.84 + 0.36 * i as f64); bar(x, -h * 0.90, x + w * 0.24, -h * 0.78) }
    // Bars at one side, a list at the other when it is a wide one.
    for i in 0..6 { let x = w * 0.42 + w * 0.085 * i as f64; bar(x, -h * 0.58, x + w * 0.05, -h * 0.58 + h * [0.35, 0.62, 0.50, 0.95, 0.74, 0.44][i]) }
    if w > h * 1.3 { for i in 0..4 { let y = h * (0.42 - 0.26 * i as f64); bar(-w * 0.90, y, -w * [0.52, 0.60, 0.46, 0.64][i], y + h * 0.09) } }
    let o = f.of([w * if w > h * 1.3 { 0. } else { -0.30 }, h * 0.04, 0.]);
    let ring = Frame { o, ..*f };
    for (r, a, e) in [(0.50, -30., 250.), (0.36, 60., 330.)] { s.part_turned(&ring, &[[u * r, 0.0015], [u * r, up], [u * (r - 0.05), up]], 20, a, e) }
}

/// A steering wheel on a bone of its own that it turns about: its face looks along a frame's z.
pub fn steering(b: &mut Rig, bone: &str, f: &Frame, r: f64) {
    let (n, k) = (b.sides(56, 8), b.sides(10, 2));
    let s = b.on(bone, M::Seat);
    s.hoop(f, &(0..=k).map(|i| { let a = TAU * i as f64 / k as f64 - 1.; [r + 0.0145 * a.cos(), 0.0165 * a.sin()] }).collect::<Vec<_>>(), n);
    let c = b.on(bone, M::Cabin);
    cushion(c, &f.move_([0., 0., -0.012]), [r * 0.72, r * 0.62, 0.055], 3.2, 16);
    for a in [180f64, 0., 270.] {
        let (sn, cs) = a.to_radians().sin_cos();
        let g = Frame { x: add(mul(f.x, cs), mul(f.y, sn)), y: sub(mul(f.y, cs), mul(f.x, sn)), ..*f };
        let wide = if a == 270. { 0.026 } else { 0.021 };
        let rings: Vec<Vec<P>> = [(0.24, -0.022, 1.2), (0.6, -0.016, 1.), (0.95, -0.002, 0.8)].iter().map(|(t, z, w)| [[-wide * w, -0.007], [wide * w, -0.007], [wide * w, 0.005], [wide * w * 0.7, 0.008], [-wide * w * 0.7, 0.008], [-wide * w, 0.005]].map(|q| g.of([r * t, q[0], z + q[1]])).to_vec()).collect();
        c.loft(&rings.iter().map(|r| r.iter().rev().copied().collect::<Vec<_>>()).collect::<Vec<_>>().into_iter().rev().collect::<Vec<_>>(), true, [false; 2]);
    }
    b.on(bone, M::Metal).turned(&f.move_([0., 0., 0.0145]), &[[0.026, 0.], [0.026, 0.002], [0.022, 0.0035], [0., 0.004]], 16);
}

/// Round lamps behind a cover: a bright bowl with its lens, looking along a frame's z.
pub fn bowl(b: &mut Rig, bone: &str, f: &Frame, r: f64, lit: M) {
    let n = b.sides(24, 4);
    // Hollow: seen from in front.
    let prof: Vec<Q> = (0..=6).map(|i| { let t = i as f64 / 6.; [mix(r * 0.18, r, t.sqrt()), r * (-0.75 + 0.75 * t)] }).collect();
    b.on(bone, M::Metal).hoop(f, &prof.iter().rev().copied().collect::<Vec<_>>(), n);
    b.on(bone, lit).turned(f, &[[r * 0.42, -r * 0.62], [r * 0.42, -r * 0.40], [r * 0.34, -r * 0.24], [r * 0.18, -r * 0.14], [0., -r * 0.11]], n / 2);
    b.on(bone, M::Trim).hoop(f, &[[r * 1.00, -0.012], [r * 1.09, -0.012], [r * 1.10, 0.002], [r * 1.04, 0.006], [r * 0.99, 0.001], [r * 0.985, -0.012]], n);
}

/// A pipe's mouth: hollow, dark inside.
pub fn mouth(b: &mut Rig, bone: &str, f: &Frame, r: f64, long: f64) {
    let n = b.sides(20, 4);
    b.on(bone, M::Metal).hoop(f, &[[r, -long], [r, -0.004], [r * 0.985, 0.], [r * 0.93, 0.], [r * 0.915, -0.004], [r * 0.90, -long * 0.8]], n);
    b.on(bone, M::Trim).turned(f, &[[r * 0.905, -long * 0.8 - 0.004], [r * 0.905, -long * 0.8], [0., -long * 0.8 + 0.0005]], n);
}

/// A door mirror to the left: its housing on a stalk from `at` out.
pub fn mirror(b: &mut Rig, bone: &str, at: P, s: f64, m: M) {
    let n = b.sides(20, 4);
    b.on(bone, M::Trim).swept(&curve(&[at, add(at, [0.05 * s, -0.005, 0.012 * s]), add(at, [0.10 * s, 0., 0.035 * s])], 3), &|t| boxed(-0.030 * s * (1. - 0.3 * t), -0.011 * s, 0.030 * s * (1. - 0.3 * t), 0.011 * s, 0.006 * s), [0., 0., 1.], false);
    let f = Frame::at(add(at, [0.165 * s, -0.012, 0.075 * s])).turn(2, -8.);
    let k = b.on(bone, m);
    // Its front round, its back open round the glass.
    let e = |x: f64, p: f64| x.signum() * x.abs().powf(p);
    k.grid(&|u, v| { let a = u * TAU; let t = v; let q = (1. - (1. - t).powi(2)).sqrt(); f.of([0.115 * s * q * e(a.cos(), 0.62), -0.075 * s * (1. - t) + 0.018 * s, -0.080 * s * q * e(a.sin(), 0.66)]) }, n, 6, true);
    let ring = |r: f64, y: f64| -> Vec<P> { (0..n).map(|i| { let a = TAU * i as f64 / n as f64; f.of([0.115 * s * r * e(a.cos(), 0.62), y * s, -0.080 * s * r * e(a.sin(), 0.66)]) }).collect() };
    k.loft(&[ring(1., 0.018), ring(1., 0.028), ring(0.955, 0.033), ring(0.93, 0.031), ring(0.90, 0.020)], true, [false; 2]);
    b.on(bone, M::Metal).loft(&[ring(0.91, 0.0195), ring(0.90, 0.0205)], true, [false, true]);
}
