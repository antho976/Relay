//! A square rigged ship with three masts: a planked hull with its wales and ports, decks, a stern with windows, yards that
//! are braced round with their sails, shrouds with ratlines, a helm, a rudder, anchors.

use super::hull::*;
use super::rig::{Rig, M};
use super::shell::*;
use std::f64::consts::{PI, TAU};

pub fn hull() -> Hull {
    Hull {
        half: vec![[0., 0.14], [0.05, 1.45], [0.13, 2.75], [0.28, 3.72], [0.5, 4.00], [0.7, 3.86], [0.86, 3.40], [1., 2.72]],
        keel: vec![[0., 0.92], [0.06, 0.52], [0.16, 0.40], [0.35, 0.36], [0.72, 0.36], [0.86, 0.95], [0.95, 2.60], [1., 3.55]],
        rail: vec![[0., 7.95], [0.15, 7.25], [0.32, 6.80], [0.5, 6.62], [0.7, 6.82], [0.85, 7.35], [1., 8.05]],
        vee: vec![[0., 1.], [0.08, 0.72], [0.22, 0.26], [0.45, 0.10], [0.7, 0.16], [0.88, 0.45], [1., 0.22]],
        bow: vec![[0., -10.6], [1.2, -11.9], [3., -13.05], [5.5, -13.75], [8., -14.05], [10., -14.2]],
        stern: vec![[0., 12.35], [3.55, 12.90], [10., 14.52]],
        full: 2.9,
        lean: 0.13,
    }
}

const STRAKES: usize = 20;
/// Where the high decks begin and end, along it.
const AFT: f64 = 0.70;
const FORE: f64 = 0.165;
const UP: f64 = 1.20;
const FORE_TOP: f64 = 1.13;

struct Mast { y: f64, top: [f64; 3], r: f64, name: &'static str, /** Each yard's height and half its length. */ yards: Vec<Q>, foot: f64, course: bool }

fn masts() -> [Mast; 3] {
    [
        Mast { y: -7.9, top: [17.2, 24.6, 30.2], r: 0.33, name: "fore", yards: vec![[14.4, 6.7], [21.6, 5.0], [27.0, 3.3]], foot: 9.5, course: true },
        Mast { y: 0.5, top: [18.6, 27.0, 33.4], r: 0.37, name: "main", yards: vec![[15.6, 7.5], [23.6, 5.6], [29.8, 3.7]], foot: 8.7, course: true },
        Mast { y: 8.4, top: [16.4, 22.2, 26.4], r: 0.27, name: "mizzen", yards: vec![[14.2, 5.0], [19.6, 3.9], [23.8, 2.6]], foot: 0., course: false },
    ]
}

fn deck_z(y: f64) -> f64 { through(&[[-13.5, 6.62], [-8., 5.95], [0., 5.50], [6., 5.62], [13., 6.2]], y) }

/// Boards side by side from y to y, as wide as the hull is there, and a broad one round their edge.
fn deck(b: &mut Rig, h: &Hull, y: [f64; 2], z: &dyn Fn(f64) -> f64, inn: f64, holes: &[[f64; 4]]) {
    let c = "hull";
    let wide = 0.24;
    let camber = |x: f64| -0.007 * x * x;
    let n = b.sides(14, 1);
    for i in -17i32..=17 {
        let x = i as f64 * wide;
        let ys: Vec<f64> = (0..=80).map(|k| mix(y[0], y[1], k as f64 / 80.)).filter(|y| h.reach(*y, z(*y)) - inn > x.abs() - 0.05).collect();
        if ys.len() < 3 { continue }
        // Butted here and there, and stopped at what is let into the deck.
        let mut parts = vec![[ys[0], ys[ys.len() - 1]]];
        for o in holes { if x.abs() < o[2] { parts = parts.into_iter().flat_map(|p| [[p[0], p[1].min(o[0])], [p[0].max(o[1]), p[1]]]).filter(|p| p[1] - p[0] > 0.05).collect() } }
        let cut = 2.4 + ((i * 7 + 3).rem_euclid(5)) as f64 * 0.8;
        for p in parts {
            let mut a = p[0];
            let mut e = y[0] + cut;
            while e < a + 0.4 { e += 4.6 }
            while a < p[1] - 1e-6 {
                let to = if e + 0.4 > p[1] { p[1] } else { e };
                let m = ((to - a) / (y[1] - y[0]) * n as f64).ceil().max(1.) as usize;
                let w = wide / 2. - 0.006;
                let rings: Vec<Vec<P>> = (0..=m).map(|k| { let y = mix(a + 0.004, to - 0.004, k as f64 / m as f64); [[w, -0.03], [w, -0.008], [w - 0.010, 0.], [-w + 0.010, 0.], [-w, -0.008], [-w, -0.03]].iter().rev().map(|q| [x + q[0], y, z(y) + camber(x) + q[1]]).collect() }).collect();
                b.on(c, M::Deck).loft(&rings, false, [true; 2]);
                a = to;
                e += 4.6;
            }
        }
    }
    let n = b.sides(30, 1);
    let edge: Vec<(P, P)> = (0..=n).map(|k| { let y = mix(y[0], y[1], k as f64 / n as f64); let r = h.reach(y, z(y)) - inn; ([r - 0.14, y, z(y) + camber(r) + 0.02], [0., 0., 1.]) }).collect();
    b.pair(|b| ribbon(b.on(c, M::Wood), &edge, &boxed(-0.20, -0.05, 0.20, 0.03, 0.012), false));
}

/// A rail on turned posts.
fn balusters(b: &mut Rig, l: &[P], tall: f64, apart: f64) {
    let c = "hull";
    let l = super::armour::walked3(l, apart);
    let n = b.sides(8, 2);
    for p in &l { b.on(c, M::Wood).turned(&Frame::at(*p), &[[0.045, 0.], [0.045, 0.08], [0.022, 0.11], [0.042, tall * 0.42], [0.020, tall * 0.70], [0.036, tall * 0.82], [0.036, tall]], n) }
    b.on(c, M::Wood).swept(&l.iter().map(|p| add(*p, [0., 0., tall + 0.03])).collect::<Vec<_>>(), &|_| boxed(-0.075, -0.04, 0.075, 0.045, 0.018), [0., 0., 1.], false);
}

fn rope(b: &mut Rig, bone: &str, a: P, e: P, r: f64, sag: f64) {
    let n = if sag > 0. { 6 } else { 1 };
    let l: Vec<P> = (0..=n).map(|i| { let t = i as f64 / n as f64; add(lerp(a, e, t), [0., 0., -4. * sag * t * (1. - t)]) }).collect();
    let k = b.sides(5, 1).max(3);
    b.on(bone, M::Rope).tube(&l, &|_| r, k);
}

pub fn sailing(b: &mut Rig) {
    let h = hull();
    let c = "hull";
    b.bone(c, "root", [0., 0., 4.2], [0., 0., 1.]);
    let n = b.sides(44, 1);
    let (up_aft, up_fore) = (UP, FORE_TOP);
    // ---- the skin, plank by plank: pale under water, dark wales, a band of colour with the ports in it
    b.pair(|b| {
        for i in 0..STRAKES {
            let (v0, v1) = (i as f64 / STRAKES as f64, (i + 1) as f64 / STRAKES as f64);
            let (m, thick) = match i { 0..=10 => (M::Second, 0.045), 11 | 12 | 18 => (M::Trim, 0.115), 13 | 17 | 19 => (M::Wood, 0.050), _ => (M::Paint, 0.050) };
            let mut a = 0.006;
            let mut e = 0.10 + 0.055 * ((i * 3) % 5) as f64;
            while a < 0.999 {
                let to = if e > 0.93 { 1. } else { e };
                let k = ((to - a) * n as f64).ceil().max(2.) as usize;
                h.plank(b.on(c, m), None, &|_| v0 + 0.0008, &|_| v1 - 0.0008, [a, to], k, [0.; 2], [thick; 2], 0.012);
                a = to;
                e += 0.27;
            }
        }
        // Inside of the bulwark, and those that stand on it at both ends.
        let k = b.sides(24, 1);
        for i in 0..4 {
            let v = |i: usize| move |_: f64| 0.80 + 0.05 * i as f64;
            b.on(c, M::Wood).loft(&(0..=k).map(|j| { let t = mix(FORE - 0.02, AFT + 0.02, j as f64 / k as f64); vec![h.off(t, v(i)(t), -0.12), h.off(t, v(i + 1)(t), -0.12)] }).collect::<Vec<_>>(), false, [false; 2]);
        }
        for (t, top, m) in [([AFT, 1.0], up_aft, 4), ([0.012, FORE], up_fore, 3)] {
            let n = b.sides(14, 1);
            for i in 0..m {
                let v = |i: usize| mix(1.002, top, i as f64 / m as f64);
                let mut inner = Shell::default();
                h.plank(b.on(c, if i + 1 == m { M::Trim } else if i == 0 { M::Wood } else { M::Paint }), Some(&mut inner), &|_| v(i), &|_| v(i + 1) - 0.0008, t, n, [-0.10; 2], [if i + 1 == m { 0.075 } else { 0.05 }; 2], 0.012);
                b.on(c, M::Wood).add(&inner);
            }
        }
        // Caps along the rails.
        for (t, v) in [([FORE, AFT], 1.0), ([AFT - 0.003, 1.002], up_aft), ([0.008, FORE + 0.004], up_fore)] {
            let l: Vec<(P, P)> = h.line(v, t, b.sides(30, 1), -0.025).into_iter().map(|q| (q.0, [0., 0., 1.])).collect();
            ribbon(b.on(c, M::Wood), &l, &boxed(-0.16, -0.02, 0.16, 0.075, 0.025), false);
        }
        for t in [AFT, FORE] { let (v, s) = if t == AFT { (up_aft, 1.) } else { (up_fore, -1.) }; let p = [h.at(t, 1.), h.at(t, v)]; b.on(c, M::Trim).swept(&[add(p[0], [0.02, s * 0.03, 0.]), add(p[1], [0.02, s * 0.03, 0.])], &|_| boxed(-0.11, -0.10, 0.11, 0.10, 0.02), [1., 0., 0.], false) }
        // Timbers inside it.
        for i in 0..22 { let t = mix(FORE + 0.01, AFT - 0.01, i as f64 / 21.); h.rib(b.on(c, M::Wood), t, [0.80, 1.0], 4, 0.15, 0.10, -0.12) }
        // ---- ports, each with a lid on hinges
        for i in 0..7 {
            let t = 0.235 + 0.092 * i as f64;
            let p = h.off(t, 0.775, 0.);
            let f = Frame::along(p, h.out(t, 0.775), [0., 1., 0.]);
            // Cut through the planks; behind it the gun on its carriage between the timbers.
            let beside = |p: P| { let d = sub(p, f.o); if dot(d, f.z).abs() > 0.35 { 1. } else { (dot(d, f.x).abs() - 0.355).max(dot(d, f.y).abs() - 0.325) } };
            for m in [M::Paint, M::Wood] {
                let s = b.on(c, m);
                super::wreck::finer(s, 0.20, &|p| beside(p).abs() < 0.12);
                super::wreck::clip(s, 0., &beside);
            }
            let row = |z: f64| -> Vec<P> { boxed(-0.362, -0.332, 0.362, 0.332, 0.).iter().rev().map(|q| f.of([q[0], q[1], z])).collect() };
            b.on(c, M::Wood).loft(&[row(-1.45), row(0.03)], true, [false; 2]);
            b.on(c, M::Cabin).block(&f, [-0.37, -0.34, -1.47], [0.37, 0.34, -1.44], 0.);
            let g = f.move_([0., -0.02, 0.]);
            let gun = format!("gun_{}_l", i + 1);
            b.bone(&gun, c, g.of([0., 0., -0.72]), f.x);
            b.on(&gun, M::Steel).turned(&g, &[[0., -1.40], [0.035, -1.38], [0.04, -1.33], [0.12, -1.29], [0.155, -1.20], [0.150, -0.95], [0.160, -0.94], [0.160, -0.90], [0.140, -0.89], [0.128, -0.50], [0.136, -0.49], [0.136, -0.45], [0.118, -0.44], [0.100, -0.10], [0.122, -0.04], [0.126, 0.], [0.112, 0.012], [0.070, 0.012], [0.064, -0.02], [0.064, -0.22], [0., -0.22]], 14);
            for x in [-1., 1.] { b.on(&gun, M::Wood).block(&g, [(x * 0.16f64).min(x * 0.23), -0.29, -1.25], [(x * 0.16f64).max(x * 0.23), -0.06, -0.38], 0.012); b.on(&gun, M::Steel).rod(g.of([x * 0.13, -0.03, -0.72]), g.of([x * 0.25, -0.03, -0.72]), 0.035, 8) }
            b.on(c, M::Rope).tube(&curve(&[g.of([-0.34, -0.10, -0.12]), g.of([-0.26, -0.12, -0.75]), g.of([0., -0.02, -1.36]), g.of([0.26, -0.12, -0.75]), g.of([0.34, -0.10, -0.12])], 5), &|_| 0.022, 6);
            for (lo, hi) in [([-0.43, -0.40], [0.43, -0.33]), ([-0.43, 0.33], [0.43, 0.40]), ([-0.43, -0.33], [-0.36, 0.33]), ([0.36, -0.33], [0.43, 0.33])] { b.on(c, M::Trim).block(&f, [lo[0], lo[1], 0.02], [hi[0], hi[1], 0.095], 0.012) }
            let bone = format!("port_{}_l", i + 1);
            b.bone(&bone, c, f.of([0., 0.345, 0.11]), f.x);
            b.on(&bone, M::Second).block(&f, [-0.35, -0.32, 0.060], [0.35, 0.32, 0.115], 0.014);
            let s = b.on(&bone, M::Steel);
            for x in [-0.19, 0.19] { s.block(&f, [x - 0.032, -0.26, 0.112], [x + 0.032, 0.36, 0.128], 0.004); s.rod(f.of([x - 0.045, 0.362, 0.118]), f.of([x + 0.045, 0.362, 0.118]), 0.022, 8) }
            s.tube(&(0..=8).map(|k| { let a = PI * k as f64 / 8.; f.of([0.045 * a.cos(), -0.23, 0.115 + 0.05 * a.sin()]) }).collect::<Vec<_>>(), &|_| 0.010, 6);
        }
        // ---- an anchor at the bow, hung from its beam
        let f = h.off(0.055, up_fore, 0.);
        let head = [f[0] + 1.15, f[1] - 0.22, f[2] + 0.02];
        b.on(c, M::Wood).swept(&[[0.55, f[1] + 0.55, f[2] - 0.32], head], &|_| boxed(-0.13, -0.14, 0.13, 0.14, 0.03), [0., 0., 1.], false);
        b.on(c, M::Metal).block(&Frame::along(add(head, [0.01, 0., 0.]), sub(head, [0.55, f[1] + 0.55, f[2] - 0.32]), [0., 0., 1.]), [-0.10, -0.10, 0.], [0.10, 0.10, 0.03], 0.012);
        anchor(b, c, add(head, [0.02, 0.02, -0.16]));
        // Its cable, out of a hole with a lead lip.
        let (p, n) = (h.off(0.060, 0.80, 0.), h.out(0.060, 0.80));
        b.on(c, M::Steel).hoop(&Frame::along(p, n, [0., 0., 1.]), &[[0.10, -0.05], [0.10, 0.03], [0.14, 0.055], [0.20, 0.035], [0.21, -0.02]], 20);
        b.on(c, M::Cabin).turned(&Frame::along(p, n, [0., 0., 1.]), &[[0.105, 0.012], [0., 0.012]], 16);
        let ring = add(head, [0.02, 0.02, -0.22]);
        b.on(c, M::Rope).tube(&curve(&[p, mad(p, n, 0.16), add(mad(p, n, 0.42), [0., 0.05, -0.34]), { let q = lerp(p, ring, 0.52); [q[0] + 0.16, q[1] + 0.30, p[2] - 0.86] }, { let q = lerp(p, ring, 0.85); [q[0] + 0.14, q[1] + 0.32, mix(p[2] - 0.86, ring[2], 0.38)] }, add(ring, [0.03, 0.10, -0.24]), add(ring, [0.01, 0.02, -0.03])], 6), &|_| 0.062, 8);
    });
    // ---- keel, stem, the fin before the rudder, the head with its scroll
    let wall = Frame { o: [0.; 3], x: [0., 1., 0.], y: [0., 0., 1.], z: [1., 0., 0.] };
    let stem = |z: f64| through(&h.bow, z);
    let mut o: Vec<Q> = (0..=10).map(|i| { let z = mix(0.35, 9.0, i as f64 / 10.); [stem(z) + 0.25, z] }).collect();
    let mut front: Vec<Q> = vec![[-15.05, 9.25], [-15.35, 8.75], [-15.05, 8.20], [-14.75, 7.2], [-14.45, 5.6], [-13.65, 3.0], [-12.45, 1.1], [-11.3, 0.12], [-10.95, 0.0]];
    // Sawn to a fair sweep from the scroll down into the keel.
    front = curve(&front.iter().map(|q| [q[0], q[1], 0.]).collect::<Vec<P>>(), 5).iter().map(|p| [p[0], p[1]]).collect();
    o.append(&mut front);
    b.on(c, M::Wood).plate(&wall.move_([0., 0., 0.16]), &o, &[], 0.32, 0.03);
    // Solid timber fills what is between the keel and the first planks, fore and aft.
    let mut o: Vec<Q> = (0..=12).map(|i| { let p = h.at(0.30 * i as f64 / 12., 0.012); [p[1], p[2] + 0.10] }).collect();
    o.extend([[o[12][0], 0.30], [-11.1, 0.30], [-11.7, 0.75]]);
    b.on(c, M::Wood).plate(&wall.move_([0., 0., 0.14]), &o.into_iter().rev().collect::<Vec<_>>(), &[], 0.28, 0.02);
    b.on(c, M::Wood).block(&Frame::HERE, [-0.18, -11.15, 0.], [0.18, 12.50, 0.46], 0.03);
    // Aft its upper edge runs a little inside the planks, as they turn up to the stern.
    let mut o: Vec<Q> = vec![[7.0, 0.36], [12.50, 0.36], [12.97, 3.9]];
    o.extend((0..=16).rev().map(|i| { let p = h.at(mix(0.70, 0.985, i as f64 / 16.), 0.015); [p[1], p[2] + 0.12] }).filter(|q| q[0] > 7.05 && q[1] > 0.42));
    b.on(c, M::Wood).plate(&wall.move_([0., 0., 0.15]), &super::car::dedup(o), &[], 0.30, 0.03);
    figure(b);
    b.pair(|b| head(b, &h));
    stern(b, &h);
    decks(b, &h);
    // ---- the rudder with the iron that hangs it
    let (r0, r1) = ([0., 12.52, 0.10], [0., 13.12, 4.6]);
    let axis = unit(sub(r1, r0));
    b.bone("rudder", c, r1, axis);
    let g = Frame { o: r0, x: cross(axis, [1., 0., 0.]).map(|v| -v), y: axis, z: [1., 0., 0.] };
    let g = if g.x[1] < 0. { Frame { x: g.x.map(|v| -v), ..g } } else { g };
    let g = Frame { z: cross(g.x, g.y), ..g };
    b.on("rudder", M::Wood).plate(&g.move_([0., 0., 0.13]), &[[0.035, 0.10], [1.35, 0.14], [1.28, 1.3], [0.86, 2.6], [0.62, 3.3], [0.52, 4.75], [0.035, 4.75]], &[], 0.26, 0.03);
    for y in [0.7, 1.8, 2.9, 3.9] { b.on("rudder", M::Steel).block(&g.move_([0., y, 0.]), [-0.045, -0.055, -0.155], [1.15 - y * 0.13, 0.055, 0.155], 0.012); b.on(c, M::Steel).block(&g.move_([0., y - 0.13, 0.]), [-0.75, -0.05, -0.18], [0.045, 0.05, 0.18], 0.012);
        // Its pin hangs in the eye of the strap below.
        b.on("rudder", M::Steel).rod(g.of([0., y - 0.24, 0.]), g.of([0., y + 0.07, 0.]), 0.042, 10); }
    // ---- masts, sails and what holds them
    for m in masts() { mast(b, &h, &m) }
    let (sp0, sp1) = ([0., -12.6, 8.35], [0., -21.6, 12.1]);
    let at = |t: f64| lerp(sp0, sp1, t);
    let k = b.sides(12, 2);
    b.on(c, M::Wood).tube(&[at(0.), at(0.45), at(0.62)], &|t| 0.30 - 0.07 * t, k);
    b.on(c, M::Wood).tube(&[add(at(0.42), [0., 0., 0.30]), add(at(1.0), [0., 0., 0.30])], &|t| 0.16 - 0.07 * t, k);
    for t in [0.44, 0.60] { b.on(c, M::Steel).block(&Frame::along(add(at(t), [0., 0., 0.14]), sub(sp1, sp0), [1., 0., 0.]), [-0.30, -0.30, -0.05], [0.30, 0.42, 0.05], 0.03) }
    let fm = &masts()[0];
    // Each held by a ring in an eye on a plate, the rope turned back on itself and whipped above it.
    let held = |b: &mut Rig, a: P, p: P, n: P| {
        b.on(c, M::Steel).block(&Frame::along(p, n, [0., 0., 1.]), [-0.09, -0.20, -0.03], [0.09, 0.20, 0.022], 0.012);
        let e = mad(p, n, 0.10);
        let way = unit(sub(a, e));
        b.on(c, M::Steel).tube(&[p, mad(p, n, 0.05), e], &|_| 0.030, 8);
        let g = Frame::along(mad(e, way, 0.09), unit(cross(way, n)), way);
        b.on(c, M::Steel).tube(&(0..=16).map(|i| { let a = TAU * i as f64 / 16.; g.of([0.10 * a.cos(), 0.10 * a.sin(), 0.]) }).collect::<Vec<_>>(), &|_| 0.022, 7);
        rope(b, c, a, mad(e, way, 0.20), 0.032, 0.);
        b.on(c, M::Rope).tube(&[mad(e, way, 0.18), mad(e, way, 0.30), mad(e, way, 0.95), mad(e, way, 1.05)], &|t| if t < 0.1 || t > 0.95 { 0.034 } else { 0.052 }, 8);
    };
    held(b, add(at(0.58), [0., 0., -0.2]), [0., stem(3.6) - 0.56, 3.6], [0., -0.94, 0.34]);
    for s in [-1., 1.] { let (p, n) = (h.off(0.07, 0.86, 0.085), h.out(0.07, 0.86)); held(b, at(0.58), [s * p[0], p[1], p[2]], [s * n[0], n[1], n[2]]) }
    // Sails on the stays before the foremast.
    for (i, (t, z)) in [(0.60, fm.top[0] - 1.2), (0.82, fm.top[1] - 1.0), (1.0, fm.top[2] - 1.2)].into_iter().enumerate() {
        let (a, e) = (add(at(t), [0., 0., if i > 0 { 0.36 } else { 0.25 }]), [0., fm.y - 0.45, z]);
        rope(b, c, a, e, 0.028, 0.);
        let (tack, head) = (lerp(a, e, 0.05), lerp(a, e, [0.80, 0.74, 0.70][i]));
        let clew = [0.75, fm.y - [1.3, 3.1, 5.6][i], [9.6, 10.6, 12.0][i]];
        let bone = format!("jib_{}", i + 1);
        b.bone(&bone, c, tack, unit(sub(head, tack)));
        let s = move |u: f64, v: f64| { let l = lerp(tack, head, v); let r = lerp(clew, head, v); let q = lerp(l, r, u); let k = (PI * u.powf(0.8)).sin() * (1. - v) * (0.35 + 0.65 * ease(0., 0.25, v)); add(q, [k * 0.95, 0., -0.35 * (PI * u).sin() * (1. - v).powi(4)]) };
        sail(b, &bone, &s, [10, 14], &[]);
        rope(b, &bone, clew, { let p = h.at(0.20, 1.); [p[0] - 0.2, p[1], p[2] + 0.2] }, 0.018, 0.1);
    }
    // The spanker behind the last mast, between its gaff and its boom.
    let mz = &masts()[2];
    b.bone("spanker", c, [0., mz.y, 11.], [0., 0., 1.]);
    let (g0, g1, b0, b1) = ([0., mz.y + 0.30, 13.9], [0., 14.1, 16.9], [0., mz.y + 0.32, 10.35], [0., 16.2, 10.95]);
    b.on("spanker", M::Wood).tube(&[g0, lerp(g0, g1, 0.4), g1], &|t| 0.12 - 0.05 * t, k);
    b.on("spanker", M::Wood).tube(&[b0, lerp(b0, b1, 0.4), b1], &|t| 0.14 - 0.05 * t, k);
    for p in [g0, b0] { b.on("spanker", M::Steel).hoop(&Frame::at([0., mz.y, p[2]]), &[[0.27, -0.06], [0.33, -0.05], [0.33, 0.05], [0.27, 0.06]], 16) }
    let s = move |u: f64, v: f64| { let lo = lerp(add(b0, [0., 0.05, 0.25]), add(b1, [0., -0.6, 0.2]), u); let hi = lerp(add(g0, [0., 0.05, -0.12]), add(g1, [0., -0.35, -0.14]), u); let q = lerp(lo, hi, v); add(q, [0.95 * (PI * u.powf(0.75)).sin() * (PI * mix(0.12, 0.94, v)).sin(), 0., 0.]) };
    sail(b, "spanker", &s, [14, 12], &[0.18, 0.36]);
    // Flags.
    flag(b, c, [0., 0.5, masts()[1].top[2] + 0.05], 3.4, 0.55, 0.12, M::Paint);
    flag(b, "spanker", [0., 14.22, 16.75], 2.3, 1.35, 1.0, M::Paint);
    b.on("spanker", M::Rope).tube(&[[0., 14.12, 16.92], [0., 14.26, 16.72], [0., 14.27, 15.38], [0., 16.05, 11.05]], &|_| 0.016, 5);
    b.point("waterline", c, [0., 0., 3.55], [0.; 3]);
}

/// Cloth over a surface, seen from both sides, with a rope sewn round it and bands to reef it by at heights of it.
fn sail(b: &mut Rig, bone: &str, s: &dyn Fn(f64, f64) -> P, n: [usize; 2], reefs: &[f64]) {
    let n = [b.sides(n[0], 1), b.sides(n[1], 1)];
    let k = b.on(bone, M::Sail);
    let e = |u: f64, v: f64| { let d = 1e-3; let (a, c) = ((u - d).max(0.), (u + d).min(1.)); let (f, g) = ((v - d).max(0.), (v + d).min(1.)); let n = cross(sub(s(c, v), s(a, v)), sub(s(u, g), s(u, f))); if len(n) > 1e-12 { unit(n) } else { [0.; 3] } };
    k.grid(&|u, v| mad(s(u, v), e(u, v), 0.006), n[0], n[1], true);
    k.grid(&|u, v| mad(s(1. - u, v), e(1. - u, v), -0.006), n[0], n[1], true);
    let mut l: Vec<P> = Vec::new();
    for i in 0..n[0] { l.push(s(i as f64 / n[0] as f64, 0.)) }
    for i in 0..n[1] { l.push(s(1., i as f64 / n[1] as f64)) }
    for i in 0..n[0] { l.push(s(1. - i as f64 / n[0] as f64, 1.)) }
    for i in 0..n[1] { l.push(s(0., 1. - i as f64 / n[1] as f64)) }
    l.dedup_by(|a, b| len(sub(*a, *b)) < 1e-3);
    if len(sub(l[0], l[l.len() - 1])) < 1e-3 { l.pop(); }
    b.on(bone, M::Rope).swept(&l, &|_| disc(0., 0., 0.028, 4), [0., 1., 0.], true);
    for r in reefs {
        for side in [1., -1.] {
            let at = |u: f64, v: f64| { let u = if side > 0. { u } else { 1. - u }; let v = r + (v - 0.5) * 0.024; mad(s(u, v), e(u, v), 0.012 * side) };
            b.on(bone, M::Sail).grid(&at, n[0], 1, true);
            // From an eye in the band each point hangs down along the cloth, whipped at its end.
            let tall = len(sub(s(0.5, 1.), s(0.5, 0.)));
            for i in 1..14 {
                let u = i as f64 / 14.;
                let on = |d: f64, o: f64| { let v = (r - d / tall).max(0.); mad(s(u, v), e(u, v), o * side) };
                let long = 0.50 + 0.07 * ((i * 5) % 3) as f64;
                b.on(bone, M::Metal).stud(on(0., 0.013), mul(e(u, *r), side), 0.030, 8);
                b.on(bone, M::Rope).tube(&[on(0., 0.022), on(long * 0.35, 0.030), on(long * 0.7, 0.024), on(long, 0.026)], &|_| 0.0125, 5);
                b.on(bone, M::Rope).stud(on(long, 0.018), mul(e(u, *r), side), 0.026, 7);
            }
        }
    }
}

fn flag(b: &mut Rig, bone: &str, at: P, long: f64, tall: f64, end: f64, m: M) {
    let s = move |u: f64, v: f64| { let w = 0.16 * u.sqrt(); add(at, [w * (u * 7.5 + v * 0.8).sin(), 0.05 + u * long, (v - 1.) * tall * mix(1., end, u) - (1. - end) * tall * 0.5 * u - 0.10 * u * u * long * 0.5]) };
    // What it flies in: a wave that runs out along it, as two shapes a quarter of a wave apart.
    for (name, o) in [("flags_1", 0.), ("flags_2", 0.25)] {
        let k = (long / 0.28).ceil() as usize;
        for i in 1..=k { let u = i as f64 / k as f64; for v in [0.15, 0.85] { b.pulls.push((name.into(), s(u, v), 0.62 * tall.max(0.8), [0.17 * u.sqrt() * ((o - u * 1.25) * TAU).sin() * tall.max(0.8), 0., 0.])) } }
    }
    let n = b.sides(18, 1);
    b.on(bone, m).grid(&s, n, 4, true);
    b.on(bone, m).grid(&|u, v| add(s(1. - u, v), [-0.008, 0., 0.]), n, 4, true);
}

fn anchor(b: &mut Rig, parent: &str, at: P) {
    let n = "anchor_l";
    b.bone(n, parent, at, [0., 1., 0.]);
    let k = b.sides(10, 2);
    let low = at[2] - 2.55;
    b.on(n, M::Steel).tube(&[[at[0], at[1], at[2] - 0.12], [at[0], at[1], low]], &|t| 0.062 + 0.03 * t, k);
    b.on(n, M::Steel).tube(&(0..=16).map(|i| { let a = TAU * i as f64 / 16.; [at[0], at[1] + 0.13 * a.sin(), at[2] - 0.02 + 0.13 * a.cos()] }).collect::<Vec<_>>(), &|_| 0.030, 8);
    b.on(n, M::Wood).swept(&[[at[0] - 0.95, at[1], at[2] - 0.40], [at[0], at[1], at[2] - 0.36], [at[0] + 0.95, at[1], at[2] - 0.40]], &|t| { let r = 0.11 - 0.10 * (t - 0.5).abs(); boxed(-r, -r, r, r, 0.02) }, [0., 0., 1.], false);
    let arm = |s: f64| (0..=8).map(|i| { let a = (i as f64 / 8.) * 1.12; [at[0], at[1] + s * 1.02 * a.sin(), low + 1.02 - 1.02 * a.cos()] }).collect::<Vec<P>>();
    for s in [-1., 1.] {
        let l = arm(s);
        b.on(n, M::Steel).tube(&l, &|t| 0.092 - 0.045 * t, k);
        let (p, q) = (l[7], l[8]);
        let f = Frame::along(p, cross([1., 0., 0.], mul(sub(q, l[5]), s)), [1., 0., 0.]);
        b.on(n, M::Steel).slab(&f, &[[-0.20, -0.17 * s], [0.20, -0.17 * s], [0., 0.24 * s]], -0.02, 0.02, 0.008);
    }
}

/// A carved leaf that lies along a line, broad before its middle, with a rib down it.
fn leaf(s: &mut Shell, line: &[P], wide: f64, thick: f64, out: P) {
    let l = curve(line, 4);
    s.swept(&l, &|t| { let w = wide * ((PI * t.powf(0.7)).sin().max(0.) * 0.94 + 0.06); let k = thick * (0.35 + 0.65 * (PI * t.powf(0.8)).sin().max(0.)); vec![[-w, -k * 0.4], [w, -k * 0.4], [w * 0.80, k * 0.55], [w * 0.22, k * 0.45], [0., k], [-w * 0.22, k * 0.45], [-w * 0.80, k * 0.55]] }, out, false)
}

/// On the head of the post a broad scroll with gilded edges, a flower at its eye, leaves that run down the post under it.
fn figure(b: &mut Rig) {
    let c = "hull";
    let eye = [0., -15.30, 9.42];
    let at = |t: f64, x: f64, more: f64| { let a = 0.62 * PI + t * 1.55 * TAU; let r = (0.56 + more) * (1. - 0.74 * t); [x, eye[1] - r * a.cos(), eye[2] + r * a.sin()] };
    let n = b.sides(44, 14);
    let line: Vec<P> = (0..=n).map(|i| at(i as f64 / n as f64, 0., 0.)).collect();
    // Turned round its eye, its section keeps one side to it.
    b.on(c, M::Wood).swept(&line, &|t| { let (w, k) = (0.20 - 0.03 * t, 0.115 - 0.060 * t); vec![[-w, -k], [w, -k], [w, k * 0.5], [w * 0.80, k], [w * 0.62, k * 0.55], [-w * 0.62, k * 0.55], [-w * 0.80, k], [-w, k * 0.5]] }, sub(at(0., 0., 1.), at(0., 0., 0.)), false);
    b.on(c, M::Metal).turned(&Frame { o: [-0.26, eye[1], eye[2]], x: [0., 1., 0.], y: [0., 0., 1.], z: [1., 0., 0.] }, &[[0., 0.], [0.05, 0.01], [0.085, 0.04], [0.09, 0.07], [0.09, 0.45], [0.085, 0.48], [0.05, 0.51], [0., 0.52]], 14);
    b.pair(|b| {
        let s = b.on(c, M::Metal);
        s.tube(&(0..=n).map(|i| at(i as f64 / n as f64, 0.195, 0.05 * (1. - i as f64 / n as f64))).collect::<Vec<_>>(), &|t| 0.036 - 0.016 * t, 6);
        for i in 0..8 { let a = TAU * i as f64 / 8.; let p = |r: f64, x: f64| [x, eye[1] + r * a.cos(), eye[2] + r * a.sin()]; leaf(s, &[p(0.06, 0.20), p(0.12, 0.235), p(0.185, 0.215)], 0.034, 0.030, [1., 0., 0.]) }
        // Three leaves, each out of the last, curled at their tips.
        for (i, (y, z)) in [(-14.98, 8.86), (-14.86, 8.20), (-14.70, 7.52)].into_iter().enumerate() {
            let k = 1. - 0.10 * i as f64;
            leaf(s, &[[0.165, y, z], [0.195, y - 0.02 * k, z - 0.30 * k], [0.20, y + 0.07 * k, z - 0.58 * k], [0.185, y + 0.23 * k, z - 0.70 * k]], 0.125 * k, 0.055, [1., 0., 0.]);
            leaf(s, &[[0.165, y + 0.02, z - 0.02], [0.20, y + 0.17 * k, z - 0.16 * k], [0.19, y + 0.29 * k, z - 0.13 * k], [0.18, y + 0.30 * k, z - 0.03 * k]], 0.065 * k, 0.042, [1., 0., 0.]);
        }
    });
}

/// The head: moulded rails from the scroll back to the bow, the timbers under them, the cheeks that hold the post with a carved
/// board between them, panels along the wall of the high deck.
fn head(b: &mut Rig, h: &Hull) {
    let c = "hull";
    let sect = |w: f64, k: f64| vec![[-w * 0.6, -k], [w * 0.6, -k], [w, -k * 0.72], [w * 0.55, -k * 0.50], [w * 0.55, k * 0.50], [w, k * 0.72], [w * 0.6, k], [-w * 0.6, k], [-w, k * 0.72], [-w * 0.55, k * 0.50], [-w * 0.55, -k * 0.50], [-w, -k * 0.72]];
    let lines: Vec<Vec<P>> = [(8.62, 0., 0.99), (7.72, 0.33, 0.895)].iter().map(|(z, d, v)| {
        let e = h.off(0.050, *v, 0.13);
        curve(&[[0.14, -15.02 + d, z + 0.24], [0.30, -14.68 + d * 0.5, z - 0.10], [0.66, -14.14, z - 0.27], [e[0] - 0.24, e[1] - 0.44, e[2] - 0.13], e], 6)
    }).collect();
    let n = h.out(0.050, 0.94);
    for l in &lines {
        // Flat, tall toward the bow, with a gilded bead in its hollow.
        b.on(c, M::Trim).swept(l, &|t| sect(0.062, 0.085 + 0.075 * t), [0., 0., 1.], false);
        let side: Vec<P> = (0..l.len()).map(|i| { let d = unit(sub(l[(i + 1).min(l.len() - 1)], l[i.saturating_sub(1)])); mad(l[i], unit(cross(d, [0., 0., 1.])), 0.040) }).collect();
        b.on(c, M::Metal).tube(&side, &|t| 0.026 + 0.012 * t, 6);
        // It ends in a flat scroll that lies on the planks.
        let e = l[l.len() - 1];
        let d = unit(sub(e, l[l.len() - 2]));
        let d = unit(mad(d, n, -dot(d, n)));
        let g = Frame::along(mad(e, n, -0.05), n, d);
        let r0 = 0.27;
        let curl: Vec<P> = (0..=26).map(|i| { let t = i as f64 / 26.; let a = -0.5 * PI + t * 1.45 * TAU; let r = r0 * (1. - 0.74 * t); g.of([r * a.cos(), r0 + r * a.sin(), 0.]) }).collect();
        b.on(c, M::Trim).swept(&curl, &|t| { let (w, k) = (0.150 - 0.112 * t, 0.075); vec![[-w, -k], [w, -k], [w, k * 0.6], [w * 0.8, k], [-w * 0.8, k], [-w, k * 0.6]] }, n, false);
        b.on(c, M::Metal).tube(&curl.iter().map(|p| mad(*p, n, 0.074)).collect::<Vec<_>>(), &|t| 0.036 - 0.018 * t, 6);
        b.on(c, M::Metal).turned(&Frame::along(g.of([0., r0, 0.]), n, d), &[[0.075, -0.05], [0.075, 0.075], [0.055, 0.105], [0., 0.118]], 12);
        // A leaf springs from under it and runs on along the wall.
        leaf(b.on(c, M::Metal), &[g.of([0.05, -0.10, 0.055]), g.of([0.30, -0.02, 0.075]), g.of([0.52, 0.10, 0.045]), g.of([0.66, 0.06, 0.02])], 0.085, 0.05, n);
    }
    // Timbers: from the upper rail out to the lower and in under it to the post, each broader at its foot.
    for i in [4usize, 8, 12, 16] {
        let (p, q) = (lines[0][i], lines[1][i]);
        let foot = [0.12, q[1] + 0.10, q[2] - 0.95];
        let m = lerp(p, q, 0.5);
        b.on(c, M::Wood).swept(&curve(&[add(p, [-0.05, 0., 0.02]), [m[0] - 0.10, m[1], m[2]], add(q, [-0.05, 0., 0.]), lerp(q, foot, 0.45), add(foot, [0.05, 0., 0.10]), foot], 4), &|t| { let w = 0.060; let k = 0.065 + 0.075 * t; vec![[-w, -k], [w, -k], [w, k * 0.7], [w * 0.6, k], [-w * 0.6, k], [-w, k * 0.7]] }, [0., -1., 0.], false);
    }
    // Two cheeks against the post and the bow, a board between them with a vine on it.
    let cheek: Vec<Vec<P>> = [(6.62, 0.800), (5.70, 0.700)].iter().map(|(z, v)| {
        let (e, f) = (h.off(0.042, *v, 0.10), h.off(0.012, v - 0.012, 0.10));
        curve(&[[0.17, -14.66 + 0.18 * (6.62 - z), z + 0.16], [0.24, -14.30 + 0.10 * (6.62 - z), z - 0.02], f, h.off(0.026, v - 0.006, 0.12), e], 5)
    }).collect();
    for l in &cheek {
        b.on(c, M::Wood).swept(l, &|t| { let mut o = sect(0.115 - 0.055 * t, 0.115 - 0.055 * t); for q in &mut o { q[1] *= 0.9 } o }, [0., 0., 1.], false);
        let e = l[l.len() - 1];
        b.on(c, M::Metal).turned(&Frame::along(mad(e, n, -0.06), n, [0., 0., 1.]), &[[0.10, 0.], [0.10, 0.08], [0.07, 0.115], [0., 0.13]], 12);
    }
    let k = cheek[0].len();
    let mid = |i: usize, v: f64, o: f64| { let p = lerp(cheek[1][i], cheek[0][i], v); let d = unit(sub(cheek[0][(i + 1).min(k - 1)], cheek[0][i.saturating_sub(1)])); mad(p, unit(cross(d, [0., 0., 1.])), o) };
    b.on(c, M::Trim).loft(&(1..k).map(|i| vec![mid(i, 0.04, -0.06), mid(i, 0.04, 0.02), mid(i, 0.96, 0.02), mid(i, 0.96, -0.06)]).collect::<Vec<_>>(), true, [true; 2]);
    let last = (k - 1) as f64;
    let vine = |t: f64, off: f64| { let u = 1.5 + t * (last - 2.5); let i = u as usize; let v = 0.5 + 0.20 * (t * 2.5 * TAU).sin() + off; lerp(mid(i, v, 0.045), mid((i + 1).min(k - 1), v, 0.045), u - i as f64) };
    b.on(c, M::Metal).tube(&(0..=30).map(|i| vine(i as f64 / 30., 0.)).collect::<Vec<_>>(), &|t| 0.030 - 0.012 * t, 6);
    for i in 0..5 {
        let t = 0.10 + 0.20 * i as f64;
        let s = if i % 2 == 0 { -1. } else { 1. };
        leaf(b.on(c, M::Metal), &[vine(t, 0.), vine(t + 0.05, s * 0.13), vine(t + 0.115, s * 0.22)], 0.060, 0.045, n);
    }
    // The wall of the high deck: framed panels between a rail under them and the cap over them.
    let top = FORE_TOP;
    let bead = h.line(1.006, [0.016, FORE - 0.003], b.sides(16, 2), 0.108);
    let rail = h.line(1.006, [0.016, FORE - 0.003], b.sides(16, 2), 0.055);
    ribbon(b.on(c, M::Trim), &rail, &[[-0.085, -0.02], [0.085, -0.02], [0.085, 0.035], [0.045, 0.060], [-0.045, 0.060], [-0.085, 0.035]], false);
    ribbon(b.on(c, M::Metal), &bead, &[[-0.026, -0.01], [0.026, -0.01], [0.018, 0.022], [-0.018, 0.022]], false);
    let ends = [0.022, 0.052, 0.086, 0.122, 0.160];
    for w in ends.windows(2) {
        let (t0, t1) = (w[0] + 0.0035, w[1] - 0.0035);
        let (v0, v1) = (mix(1., top, 0.20), mix(1., top, 0.70));
        let mut l: Vec<(P, P)> = vec![];
        for (a, z) in [([t0, v0], [t1, v0]), ([t1, v0], [t1, v1]), ([t1, v1], [t0, v1]), ([t0, v1], [t0, v0])] {
            for i in 0..5 { let k = i as f64 / 5.; let k = if i == 0 { 0.02 } else { k }; let q = [mix(a[0], z[0], k), mix(a[1], z[1], k)]; l.push((h.off(q[0], q[1], 0.052), h.out(q[0], q[1]))) }
        }
        ribbon(b.on(c, M::Metal), &l, &[[-0.035, -0.01], [0.035, -0.01], [0.022, 0.030], [-0.022, 0.030]], true);
        let s = |q: Q| h.off(q[0], q[1], 0.052);
        let e = 0.0022;
        b.on(c, M::Trim).loft(&(0..=4).map(|i| { let t = mix(t0 + e, t1 - e, i as f64 / 4.); vec![s([t, v0 + 0.006]), mad(s([t, v0 + 0.006]), h.out(t, v0), 0.012), mad(s([t, v1 - 0.006]), h.out(t, v1), 0.012), s([t, v1 - 0.006])] }).collect::<Vec<_>>(), true, [true; 2]);
    }
}

/// The flat stern: windows in gilded frames, a rail with lanterns over it.
fn stern(b: &mut Rig, h: &Hull) {
    let c = "hull";
    let up = unit([0., (14.52 - 12.90) / (10. - 3.55), 1.]);
    let f = Frame { o: h.at(1., 0.), x: [-1., 0., 0.], y: up, z: cross([-1., 0., 0.], up) };
    let f = Frame { o: [0., f.o[1], f.o[2]], ..f };
    let on = |p: P| { let d = sub(p, f.o); [dot(d, f.x), dot(d, f.y)] };
    let k = 22;
    let half: Vec<Q> = (0..=k).map(|i| on(h.off(1., UP * i as f64 / k as f64, 0.05))).collect();
    let top = half[k];
    let mut o: Vec<Q> = half.iter().map(|q| [-q[0], q[1]]).collect();
    o[0] = [0., half[0][1] - 0.05];
    // The crown over it.
    for i in 1..16 { let u = 1. - 2. * i as f64 / 16.; o.push([top[0].abs() * u, top[1] + 0.62 * (1. - u * u).powf(0.8)]) }
    o.extend(half[1..].iter().rev());
    let o = super::car::dedup(o);
    let row = |z: f64| (z - f.o[2]) / f.y[2];
    let (w0, w1) = (row(6.72), row(7.92));
    let mut wins = Vec::new();
    for i in -2i32..=2 { let x = i as f64 * 0.92; let lean = |x: f64| x * 0.965; wins.push(round(&[(x - 0.33, w0, 0.02), (x + 0.33, w0, 0.02), (lean(x + 0.33), w1, 0.16), (lean(x - 0.33), w1, 0.16)], 4)) }
    b.on(c, M::Wood).plate(&f.move_([0., 0., 0.05]), &o, &wins, 0.14, 0.015);
    let wide = |y: f64| half.windows(2).find(|w| w[0][1] <= y && w[1][1] > y).map_or(top[0].abs(), |w| mix(w[0][0], w[1][0], (y - w[0][1]) / (w[1][1] - w[0][1])).abs());
    let (b0, b1) = (w0 - 0.24, w1 + 0.20);
    b.on(c, M::Trim).plate(&f.move_([0., 0., 0.066]), &[[-wide(b0) + 0.03, b0], [wide(b0) - 0.03, b0], [wide(b1) - 0.03, b1], [-wide(b1) + 0.03, b1]], &wins, 0.03, 0.006);
    for w in &wins {
        let m = [w.iter().map(|q| q[0]).sum::<f64>() / w.len() as f64, w.iter().map(|q| q[1]).sum::<f64>() / w.len() as f64];
        let l: Vec<P> = walked(w, 0.2).iter().map(|q| f.of([m[0] + (q[0] - m[0]) * 1.07, m[1] + (q[1] - m[1]) * 1.05, 0.07])).collect();
        b.on(c, M::Metal).swept(&l, &|_| boxed(-0.035, -0.04, 0.035, 0.05, 0.015), f.z, true);
        b.on(c, M::Glass).slab(&f, w, 0.005, 0.015, 0.);
        for x in [-0.11, 0.11] { b.on(c, M::Metal).block(&f, [m[0] * 0.985 + x - 0.012, w0, 0.], [m[0] * 0.985 + x + 0.012, w1, 0.035], 0.004) }
        for t in [0.25, 0.5, 0.75] { b.on(c, M::Metal).block(&f, [m[0] - 0.33, mix(w0, w1, t) - 0.012, 0.], [m[0] + 0.33, mix(w0, w1, t) + 0.012, 0.035], 0.004) }
    }
    b.on(c, M::Cabin).slab(&f, &boxed(-2.35, w0 - 0.1, 2.35, w1 + 0.1, 0.), -0.62, -0.60, 0.);
    // Mouldings across, following the crown, and turned pillars between the windows.
    for (z, r, m) in [(w1 + 0.20, 0.060, M::Metal), (w1 + 0.33, 0.045, M::Wood), (w0 - 1.05, 0.10, M::Trim), (w0 - 1.75, 0.10, M::Trim), (top[1] - 0.52, 0.035, M::Metal)] {
        let w = wide(z) + 0.02;
        b.on(c, m).swept(&(0..=12).map(|i| { let u = i as f64 / 6. - 1.; f.of([u * w, z + 0.05 * (1. - u * u), 0.06]) }).collect::<Vec<_>>(), &|_| boxed(-r, -0.02, r, r, r * 0.4), f.z, false);
    }
    // Under the windows a ledge stands out on carved brackets, a gilt bead along its edge; gilt pilasters up both corners.
    let ledge = |y: f64, z: f64, w: f64| -> Vec<P> { (0..=12).map(|i| { let u = i as f64 / 6. - 1.; f.of([u * w, y + 0.05 * (1. - u * u), z]) }).collect() };
    let w = wide(w0 - 0.22) + 0.06;
    b.on(c, M::Wood).swept(&ledge(w0 - 0.24, 0.05, w), &|_| boxed(-0.050, 0., 0.050, 0.36, 0.02), f.z, false);
    b.on(c, M::Wood).swept(&ledge(w0 - 0.33, 0.05, w - 0.02), &|_| boxed(-0.045, 0., 0.045, 0.24, 0.02), f.z, false);
    b.on(c, M::Metal).swept(&ledge(w0 - 0.24, 0.41, w + 0.01), &|_| boxed(-0.032, -0.012, 0.032, 0.024, 0.012), f.z, false);
    for i in 0..6 {
        let x = (i as f64 - 2.5) * 0.92 * 0.985;
        let y = w0 - 0.37 + 0.05 * (1. - (x / w).powi(2));
        let side = Frame { o: f.of([x, y, 0.05]), x: f.z, y: f.y, z: f.x };
        let o = curve(&[[0.24, 0., 0.], [0.25, -0.07, 0.], [0.17, -0.17, 0.], [0.16, -0.30, 0.], [0.09, -0.40, 0.], [0.07, -0.52, 0.], [0., -0.64, 0.]], 3).iter().map(|p| [p[0], p[1]]).chain([[0., 0.]]).collect::<Vec<Q>>();
        b.on(c, M::Metal).slab(&side, &o.into_iter().rev().collect::<Vec<_>>(), -0.065, 0.065, 0.014);
        b.on(c, M::Metal).turned(&Frame { o: side.of([0.205, -0.075, -0.085]), x: f.z, y: f.y, z: f.x }, &[[0., 0.], [0.052, 0.004], [0.060, 0.02], [0.060, 0.15], [0.052, 0.166], [0., 0.17]], 12);
    }
    for s in [-1., 1.] {
        let l: Vec<P> = (0..=8).map(|i| { let y = mix(w0 - 0.18, top[1] + 0.02, i as f64 / 8.); f.of([s * (wide(y) - 0.10), y, 0.05]) }).collect();
        b.on(c, M::Metal).swept(&l, &|t| { let k = 0.085 - 0.02 * t; boxed(-k, -0.02, k, 0.085, 0.03) }, f.z, false);
        for y in [w0 - 0.10, w1 + 0.20, top[1] - 0.08] { b.on(c, M::Metal).block(&Frame { o: f.of([s * (wide(y) - 0.10), y, 0.05]), ..f }, [-0.13, -0.06, 0.], [0.13, 0.06, 0.13], 0.02) }
        // Two ports low in the stern, their lids shut.
        let p = Frame { o: f.of([s * 1.25, w0 - 1.40, 0.055]), ..f };
        b.on(c, M::Trim).block(&p, [-0.40, -0.31, 0.], [0.40, 0.31, 0.035], 0.012);
        b.on(c, M::Second).block(&p, [-0.33, -0.25, 0.03], [0.33, 0.25, 0.065], 0.012);
        for x in [-0.18, 0.18] { b.on(c, M::Steel).block(&p, [x - 0.03, -0.20, 0.062], [x + 0.03, 0.30, 0.078], 0.004) }
        // Swags of leaves on the crown, from the middle out.
        let l: Vec<P> = (0..=20).map(|i| { let t = i as f64 / 20.; let x = s * mix(0.36, 2.35, t); let u = x / (top[0].abs() + 0.02); f.of([x, top[1] + 0.62 * (1. - u * u).max(0.).powf(0.8) - 0.20 - 0.10 * (t * 2. * PI).sin().abs(), 0.055]) }).collect();
        b.on(c, M::Metal).tube(&l, &|t| 0.036 - 0.012 * t, 6);
        for i in (1..20).step_by(2) { let (p, q) = (l[i], l[i + 1]); let along = unit(sub(q, p)); for d in [-1., 1.] { let w = unit(add(mul(along, 0.7), mul(cross(f.z, along), d))); b.on(c, M::Metal).slab(&Frame { o: p, x: w, y: cross(f.z, w), z: f.z }, &[[0., -0.012], [0.07, -0.034], [0.15, 0.], [0.07, 0.034], [0., 0.012]], 0., 0.030, 0.008) } }
    }
    // A sun in the middle of the crown.
    let m = f.of([0., top[1] + 0.33, 0.055]);
    let sun = Frame { o: m, ..f };
    b.on(c, M::Metal).turned(&sun, &[[0.15, 0.], [0.145, 0.035], [0.10, 0.065], [0.05, 0.080], [0., 0.085]], 20);
    for i in 0..16 { let a = TAU * i as f64 / 16.; let r = if i % 2 == 0 { 0.27 } else { 0.22 }; b.on(c, M::Metal).slab(&Frame { o: m, x: add(mul(f.x, a.cos()), mul(f.y, a.sin())), y: add(mul(f.x, -a.sin()), mul(f.y, a.cos())), z: f.z }, &[[0.13, -0.030], [r, 0.], [0.13, 0.030]], 0., 0.030, 0.006) }
    for s in [-1., 1.] { gallery(b, h, s, &f, (w0, w1)) }
    let crown: Vec<P> = (0..=20).map(|i| { let u = i as f64 / 10. - 1.; f.of([u * (top[0].abs() + 0.02), top[1] + 0.62 * (1. - u * u).max(0.).powf(0.8), 0.0]) }).collect();
    b.on(c, M::Metal).swept(&crown, &|_| boxed(-0.13, -0.05, 0.13, 0.07, 0.03), [0., 0., 1.], false);
    let n = b.sides(10, 2);
    for i in 0..6 { let x = (i as f64 - 2.5) * 0.92; b.on(c, M::Metal).turned(&Frame { o: f.of([x * 0.985, w0 - 0.14, 0.07]), x: f.x, y: f.z.map(|v| -v), z: f.y }, &[[0.06, 0.], [0.06, 0.08], [0.030, 0.13], [0.045, 0.55], [0.028, 1.05], [0.055, 1.14], [0.055, 1.24]], n) }
    // The board with her name, and scrolls beside it.
    let y = top[1] - 0.22;
    b.on(c, M::Trim).slab(&f, &round(&[(-1.25, y - 0.17, 0.10), (1.25, y - 0.17, 0.10), (1.25, y + 0.17, 0.10), (-1.25, y + 0.17, 0.10)], 3), 0.05, 0.10, 0.015);
    super::gear::letters(b.on(c, M::Ink), &Frame { o: f.of([0., y, 0.10]), ..f }, "RELAY", 0.27, 0.014);
    for s in [-1., 1.] { b.on(c, M::Metal).tube(&(0..=26).map(|i| { let t = i as f64 / 26.; let a = t * 1.7 * TAU; let r = 0.30 * (1. - 0.85 * t); f.of([s * (1.75 - r * a.cos()), y + r * a.sin(), 0.075]) }).collect::<Vec<_>>(), &|t| 0.05 - 0.02 * t, 6) }
    // Lanterns.
    for x in [-1.35, 0., 1.35] {
        let u: f64 = x / (top[0].abs() + 0.02);
        let p = f.of([x, top[1] + 0.62 * (1. - u * u).powf(0.8), 0.05]);
        lantern(b, add(p, [0., 0.22, 0.42]));
        b.on(c, M::Metal).tube(&curve(&[p, add(p, [0., 0.18, 0.05]), add(p, [0., 0.22, 0.42])], 4), &|_| 0.026, 7);
    }
}

/// A bay on her side beside the stern: three windows in a wall that stands out, a roof in steps, a carved foot under it.
fn gallery(b: &mut Rig, h: &Hull, s: f64, f: &Frame, (w0, w1): (f64, f64)) {
    let c = "hull";
    let z = |y: f64| f.o[2] + y * f.y[2];
    let aft = |z: f64| f.o[1] + (z - f.o[2]) * f.y[1] / f.y[2] - 0.02;
    // Along her side, how far out, seen from above; level by level from its foot up.
    let plan: [Q; 4] = [[-2.15, 0.], [-1.75, 0.56], [-0.42, 0.62], [0., 0.10]];
    let row = |zz: f64, k: f64, more: f64| -> Vec<P> { plan.iter().map(|q| { let y = aft(zz) + (q[0] + 1.05) * (0.35 + 0.65 * k) - 1.05; [s * (h.reach(y.min(aft(zz) - 0.05), zz) - 0.06 + (q[1] + more) * k), y, zz] }).collect() };
    let turn = |l: Vec<Vec<P>>| -> Vec<Vec<P>> { if s > 0. { l } else { l.into_iter().map(|r| r.into_iter().rev().collect()).collect() } };
    let (lo, hi) = (z(w0) - 0.16, z(w1) + 0.10);
    b.on(c, M::Trim).loft(&turn(vec![row(lo, 1., 0.), row(hi, 0.98, 0.)]), false, [false; 2]);
    // The foot: in swellings down to a drop. The roof: in steps up to a knob.
    b.on(c, M::Wood).loft(&turn(vec![row(lo - 1.05, 0.10, 0.), row(lo - 0.95, 0.30, 0.), row(lo - 0.70, 0.42, 0.), row(lo - 0.45, 0.72, 0.), row(lo - 0.22, 0.90, 0.), row(lo - 0.10, 0.96, 0.)]), false, [true, false]);
    b.on(c, M::Wood).loft(&turn(vec![row(hi + 0.08, 0.98, 0.), row(hi + 0.22, 0.86, 0.), row(hi + 0.30, 0.70, 0.), row(hi + 0.48, 0.52, 0.), row(hi + 0.66, 0.22, 0.), row(hi + 0.74, 0.08, 0.)]), false, [false, true]);
    for (zz, k, m, t) in [(lo - 0.05, 1., M::Metal, 0.055), (hi + 0.04, 1., M::Metal, 0.050), (lo - 0.45, 0.74, M::Metal, 0.032), (hi + 0.30, 0.72, M::Metal, 0.030)] { b.on(c, m).swept(&row(zz, k, 0.02), &|_| boxed(-t, -t, t, t, t * 0.4), [0., 0., 1.], false) }
    let p = row(lo - 1.05, 0.10, 0.);
    b.on(c, M::Metal).turned(&Frame::at(add(lerp(p[1], p[2], 0.5), [0., 0., -0.16])), &[[0., -0.10], [0.05, -0.07], [0.075, 0.], [0.05, 0.06], [0.09, 0.10], [0.09, 0.16]], 12);
    let p = row(hi + 0.74, 0.08, 0.);
    b.on(c, M::Metal).turned(&Frame::at(lerp(p[1], p[2], 0.5)), &[[0.07, 0.], [0.035, 0.05], [0.06, 0.10], [0.035, 0.16], [0., 0.18]], 12);
    // Its windows, a pillar at each corner.
    let (a, e) = (row(lo, 1., 0.), row(hi, 0.98, 0.));
    for i in 0..4 { b.on(c, M::Metal).tube(&[a[i], lerp(a[i], e[i], 0.1), lerp(a[i], e[i], 0.5), lerp(a[i], e[i], 0.9), e[i]], &|t| 0.050 - 0.018 * (PI * t).sin(), 8) }
    for i in 0..3 {
        let x = unit(sub(a[i + 1], a[i]));
        let up = unit(sub(lerp(e[i], e[i + 1], 0.5), lerp(a[i], a[i + 1], 0.5)));
        let out = mul(unit(cross(x, up)), if s > 0. { 1. } else { -1. });
        let out = if out[0] * s < 0. && i == 1 { mul(out, -1.) } else { out };
        let g = Frame { o: lerp(lerp(a[i], a[i + 1], 0.5), lerp(e[i], e[i + 1], 0.5), 0.5), x: cross(up, out), y: up, z: out };
        let (w, t) = (len(sub(a[i + 1], a[i])) / 2. - 0.10, len(sub(e[i], a[i])) / 2. - 0.12);
        if w < 0.12 { continue }
        let n = if w > 0.45 { 2 } else { 1 };
        for k in 0..n {
            let (x0, x1) = (mix(-w, w, k as f64 / n as f64) + 0.02 * k as f64, mix(-w, w, (k + 1) as f64 / n as f64) - if k + 1 < n { 0.02 } else { 0. });
            let o = round(&[(x0, -t, 0.02), (x1, -t, 0.02), (x1, t, 0.10), (x0, t, 0.10)], 3);
            b.on(c, M::Cabin).slab(&g, &o, 0.001, 0.004, 0.);
            b.on(c, M::Glass).slab(&g, &o, 0.006, 0.010, 0.);
            b.on(c, M::Metal).swept(&o.iter().map(|q| g.of([q[0], q[1], 0.012])).collect::<Vec<_>>(), &|_| boxed(-0.026, -0.012, 0.026, 0.028, 0.008), g.z, true);
            b.on(c, M::Metal).block(&g, [(x0 + x1) / 2. - 0.010, -t, 0.006], [(x0 + x1) / 2. + 0.010, t, 0.024], 0.003);
            for v in [-0.5, 0., 0.5] { b.on(c, M::Metal).block(&g, [x0, v * t - 0.010, 0.006], [x1, v * t + 0.010, 0.024], 0.003) }
        }
    }
}

fn lantern(b: &mut Rig, at: P) {
    let f = Frame::at(at);
    let k = b.sides(12, 6);
    let s = b.on("hull", M::Metal);
    s.turned(&f, &[[0.05, -0.04], [0.15, 0.02], [0.17, 0.05], [0.12, 0.06]], k);
    s.turned(&f, &[[0.12, 0.49], [0.23, 0.50], [0.23, 0.53], [0.12, 0.62], [0.09, 0.68], [0.035, 0.72], [0.05, 0.77], [0., 0.82]], k);
    for i in 0..6 { let a = TAU * i as f64 / 6.; s.rod(f.of([0.142 * a.cos(), 0.142 * a.sin(), 0.05]), f.of([0.200 * a.cos(), 0.200 * a.sin(), 0.50]), 0.012, 5) }
    b.on("hull", M::Glass).hoop(&f, &[[0.136, 0.055], [0.194, 0.495]], k);
    // A burner with a small flame behind the glass.
    b.on("hull", M::Metal).turned(&f, &[[0.075, 0.055], [0.080, 0.075], [0.075, 0.120], [0.035, 0.140], [0.028, 0.175], [0., 0.176]], k);
    b.on("hull", M::Lamp).turned(&f, &[[0.010, 0.172], [0.024, 0.198], [0.020, 0.235], [0.008, 0.275], [0., 0.290]], 8);
}

fn decks(b: &mut Rig, h: &Hull) {
    let c = "hull";
    let (hatch, small) = ([-3.9, -1.7, 1.15, 0.], [3.0, 4.2, 0.72, 0.]);
    deck(b, h, [-11.6, 7.0], &deck_z, 0.12, &[hatch, small]);
    let ya = h.at(AFT, 1.)[1];
    let yf = h.at(FORE, 1.)[1];
    let aft = |y: f64| through(&[[ya, 7.42], [14.2, 8.45]], y);
    let fore = |y: f64| through(&[[-13.8, 8.18], [yf, 7.62]], y);
    deck(b, h, [ya, 13.95], &aft, 0.02, &[]);
    deck(b, h, [-13.45, yf], &fore, 0.02, &[]);
    // Gratings over the holds.
    for o in [hatch, small] {
        let z = deck_z((o[0] + o[1]) / 2.);
        for (lo, hi) in [([-o[2] - 0.12, o[0] - 0.12], [o[2] + 0.12, o[0]]), ([-o[2] - 0.12, o[1]], [o[2] + 0.12, o[1] + 0.12]), ([-o[2] - 0.12, o[0]], [-o[2], o[1]]), ([o[2], o[0]], [o[2] + 0.12, o[1]])] { b.on(c, M::Wood).block(&Frame::HERE, [lo[0], lo[1], z - 0.10], [hi[0], hi[1], z + 0.26], 0.02) }
        b.on(c, M::Cabin).block(&Frame::HERE, [-o[2], o[0], z - 0.12], [o[2], o[1], z - 0.05], 0.);
        let m = (o[2] * 2. / 0.17).round() as usize;
        for i in 1..m { let x = mix(-o[2], o[2], i as f64 / m as f64); b.on(c, M::Wood).block(&Frame::HERE, [x - 0.03, o[0], z + 0.155], [x + 0.03, o[1], z + 0.225], 0.006) }
        let m = ((o[1] - o[0]) / 0.17).round() as usize;
        for i in 1..m { let y = mix(o[0], o[1], i as f64 / m as f64); b.on(c, M::Wood).block(&Frame::HERE, [-o[2], y - 0.03, z + 0.15], [o[2], y + 0.03, z + 0.215], 0.006) }
    }
    // The walls under the high decks: doors in the after one that open.
    for (y, top, face, holes) in [(ya, aft(ya), -1., true), (yf, fore(yf), 1., false)] {
        let z0 = deck_z(y);
        let f = Frame { o: [0., y, 0.], x: [-face, 0., 0.], y: [0., 0., 1.], z: [0., face, 0.] };
        let w = |z: f64| h.reach(y, z.min(6.8)) - 0.05;
        let o = vec![[-w(z0), z0 - 0.05], [w(z0), z0 - 0.05], [w(6.8), top - 0.03], [-w(6.8), top - 0.03]];
        let doors: Vec<Vec<Q>> = [-1.15, 1.15].iter().map(|x| boxed(x - 0.42, z0 + 0.10, x + 0.42, z0 + 1.58, 0.02)).collect();
        b.on(c, M::Wood).plate(&f, &o, &doors, 0.08, 0.012);
        // A room behind them: boards all round it, beams, a table with a chart, chests, a bunk, a lamp that burns.
        {
            let (deep, roof) = (2.3, top - 0.14);
            let wide = (h.reach(y - face * deep, 6.0) - 0.30).clamp(0.9, 2.1);
            let row = |z: f64| -> Vec<P> { [[-wide, z0], [wide, z0], [wide, roof], [-wide, roof]].iter().rev().map(|q| f.of([q[0], q[1], z])).collect() };
            b.on(c, M::Wood).loft(&[row(-deep), row(-0.09)], true, [false; 2]);
            b.on(c, M::Wood).block(&f, [-wide, z0, -deep - 0.02], [wide, roof, -deep], 0.);
            b.on(c, M::Cabin).slab(&f, &boxed(-wide - 0.1, z0 - 0.03, wide + 0.1, top - 0.06, 0.), -deep - 0.06, -deep - 0.03, 0.);
            for i in 0..12 { let x = mix(-wide, wide, (i as f64 + 0.5) / 12.); b.on(c, M::Deck).block(&f, [x - wide / 12. + 0.006, z0, -deep], [x + wide / 12. - 0.006, z0 + 0.012, -0.10], 0.) }
            for i in 0..4 { let z = mix(-deep + 0.2, -0.3, i as f64 / 3.); b.on(c, M::Wood).block(&f, [-wide, roof - 0.11, z - 0.05], [wide, roof, z + 0.05], 0.008) }
            for i in 0..5 { let x = mix(-wide, wide, i as f64 / 4.); b.on(c, M::Wood).block(&f, [x - 0.035, z0, -deep], [x + 0.035, roof, -deep + 0.03], 0.004) }
            b.on(c, M::Wood).block(&f, [-0.50, z0 + 0.66, -1.75], [0.50, z0 + 0.71, -1.15], 0.008);
            for x in [-0.42, 0.42] { for z in [-1.68, -1.22] { b.on(c, M::Wood).block(&f, [x - 0.03, z0, z - 0.03], [x + 0.03, z0 + 0.66, z + 0.03], 0.004) } }
            b.on(c, M::Sail).block(&f, [-0.34, z0 + 0.71, -1.66], [0.30, z0 + 0.714, -1.26], 0.);
            for (x, w, t) in [(-wide + 0.34, 0.30, 0.34), (wide - 0.36, 0.32, 0.42)] {
                b.on(c, M::Wood).block(&f, [x - w, z0, -deep + 0.06], [x + w, z0 + t, -deep + 0.66], 0.015);
                for d in [-0.6, 0.6] { b.on(c, M::Trim).block(&f, [x + d * w - 0.025, z0, -deep + 0.055], [x + d * w + 0.025, z0 + t + 0.004, -deep + 0.668], 0.002) }
            }
            super::gear::cushion(b.on(c, M::Sail), &Frame { o: f.of([wide - 0.36, z0 + 0.49, -deep + 0.36]), x: f.x, y: f.z, z: f.y }, [0.60, 0.54, 0.12], 4., 12);
            b.on(c, M::Metal).rod(f.of([0., roof - 0.26, -1.4]), f.of([0., roof, -1.4]), 0.008, 6);
            b.on(c, M::Metal).turned(&Frame::at(f.of([0., roof - 0.46, -1.4])), &[[0.07, 0.], [0.07, 0.02], [0.05, 0.03]], 10);
            b.on(c, M::Lamp).turned(&Frame::at(f.of([0., roof - 0.43, -1.4])), &[[0.045, 0.], [0.055, 0.06], [0.04, 0.12], [0., 0.13]], 10);
            b.on(c, M::Metal).turned(&Frame::at(f.of([0., roof - 0.31, -1.4])), &[[0.075, 0.], [0.06, 0.03], [0.02, 0.06], [0., 0.06]], 10);
        }
        b.on(c, M::Wood).swept(&(0..=10).map(|i| { let x = mix(-w(6.8) - 0.1, w(6.8) + 0.1, i as f64 / 10.); [x, y + face * 0.05, top - 0.007 * x * x + 0.02] }).collect::<Vec<_>>(), &|_| boxed(-0.10, -0.13, 0.10, 0.05, 0.02), [0., 0., 1.], false);
        for x in [-2.5, -0.55, 0.55, 2.5] { b.on(c, M::Trim).block(&f, [x - 0.07, z0, 0.], [x + 0.07, top - 0.05, 0.05], 0.015) }
        for (i, x) in [-1.15, 1.15].iter().enumerate() {
            let left = f.of([*x, 0., 0.])[0] > 0.;
            let n = format!("{}_{}", if holes { "cabin_door" } else { "fore_door" }, if left { "l" } else { "r" });
            let edge = if *x > 0. { x + 0.41 } else { x - 0.41 };
            b.bone(&n, c, f.of([edge, z0 + 0.1, 0.]), [0., 0., 1.]);
            let o = &doors[i];
            b.on(&n, M::Paint).plate(&f.move_([0., 0., -0.004]), &super::car::drawn_in(&|q| [q[0], q[1], 0.], o, 0.008), &[], 0.05, 0.006);
            for (a, e) in [(0.18, 0.72), (0.82, 1.44)] { b.on(&n, M::Trim).plate(&f.move_([0., 0., 0.008]), &boxed(x - 0.28, z0 + a, x + 0.28, z0 + e, 0.02), &[boxed(x - 0.24, z0 + a + 0.04, x + 0.24, z0 + e - 0.04, 0.02)], 0.012, 0.004) }
            b.on(&n, M::Metal).stud(f.of([x - (edge - x).signum() * 0.33, z0 + 0.80, 0.004]), f.z, 0.035, 10);
        }
        // A stair on each side of the after wall, one amidships forward.
        for x in if holes { vec![-2.75, 2.75] } else { vec![0.] } {
            let wide = 0.36;
            let (foot, head) = ([x, y + face * 1.05, z0], [x, y + face * 0.08, top]);
            for s in [-1., 1.] { b.on(c, M::Wood).swept(&[add(foot, [s * wide, 0., 0.02]), add(head, [s * wide, 0., 0.])], &|_| boxed(-0.03, -0.11, 0.03, 0.11, 0.008), [0., 0., 1.], false) }
            for i in 1..=6 { let p = lerp(foot, head, i as f64 / 7.); b.on(c, M::Wood).block(&Frame::at(p), [-wide, -0.13, -0.02], [wide, 0.13, 0.02], 0.006) }
        }
        let w = w(6.8);
        let gaps = if holes { vec![[-2.30, 2.30]] } else { vec![[-w + 0.1, -0.45], [0.45, w - 0.1]] };
        for g in gaps { balusters(b, &[[g[0], y - face * 0.12, top + 0.02], [g[1], y - face * 0.12, top + 0.02]], 0.78, 0.30) }
    }
    // ---- the helm: a wheel on its bone, a stand for the compass, a bell
    let y = 11.1;
    let z = aft(y);
    b.bone("helm", c, [0., y, z + 1.02], [0., 1., 0.]);
    for d in [-0.34, 0.34] { b.on(c, M::Wood).slab(&Frame { o: [0., y + d - 0.05, 0.], x: [1., 0., 0.], y: [0., 0., 1.], z: [0., -1., 0.] }, &round(&[(-0.30, z, 0.02), (0.30, z, 0.02), (0.14, z + 1.12, 0.08), (-0.14, z + 1.12, 0.08)], 3), -0.10, 0., 0.02) }
    wheel(b, &Frame { o: [0., y - 0.52, z + 1.02], x: [1., 0., 0.], y: [0., 0., 1.], z: [0., -1., 0.] });
    b.on("helm", M::Wood).rod([0., y - 0.56, z + 1.02], [0., y + 0.40, z + 1.02], 0.12, 14);
    b.on("helm", M::Rope).hoop(&Frame::along([0., y - 0.2, z + 1.02], [0., 1., 0.], [1., 0., 0.]), &(0..=20).map(|i| [0.135 + 0.018 * (i as f64 * PI / 2.).sin().abs(), i as f64 * 0.018]).collect::<Vec<_>>(), 14);
    let n = b.sides(18, 2);
    // The compass in its stand: a cupboard, a bowl of brass in two rings under glass, a card with its marks, a lamp at its side.
    let y = y - 1.55;
    let z = aft(y);
    b.on(c, M::Wood).block(&Frame::at([0., y, z - 0.02]), [-0.27, -0.22, 0.], [0.27, 0.22, 0.10], 0.02);
    b.on(c, M::Wood).turned(&Frame::at([0., y, z + 0.08]), &[[0.20, 0.], [0.20, 0.03], [0.16, 0.06], [0.155, 0.55], [0.19, 0.62], [0.24, 0.66], [0.24, 0.72], [0.20, 0.74]], 8);
    for a in 0..8 { let a = TAU * (a as f64 + 0.5) / 8.; b.on(c, M::Trim).block(&Frame::along([0.150 * a.cos(), y + 0.150 * a.sin(), z + 0.40], [a.cos(), a.sin(), 0.], [0., 0., 1.]), [-0.19, -0.038, -0.006], [0.19, 0.038, 0.010], 0.005) }
    let g = Frame::at([0., y, z + 0.80]);
    b.on(c, M::Metal).turned(&g, &[[0.06, -0.06], [0.14, -0.045], [0.185, 0.02], [0.195, 0.09], [0.205, 0.095], [0.205, 0.115], [0.180, 0.120], [0.172, 0.095]], n);
    super::gear::dial(b, c, &Frame { o: g.of([0., 0., 0.085]), x: [-1., 0., 0.], y: [0., -1., 0.], z: [0., 0., 1.] }, 0.165, 0.35);
    b.on(c, M::Glass).turned(&g, &[[0.178, 0.108], [0.13, 0.135], [0.06, 0.150], [0., 0.154]], n);
    for s in [-1., 1.] { b.on(c, M::Metal).turned(&Frame::axle([s * 0.215, y, z + 0.875]), &[[0.018, -0.02], [0.018, 0.02]], 10); b.on(c, M::Steel).turned(&Frame::at([s * 0.33, y, z + 0.70]), &(0..=8).map(|i| { let a = PI * i as f64 / 8.; [0.075 * a.sin(), -0.075 * a.cos()] }).collect::<Vec<_>>(), 14); b.on(c, M::Metal).block(&Frame::HERE, [(s * 0.22).min(s * 0.30), y - 0.02, z + 0.685], [(s * 0.22).max(s * 0.30), y + 0.02, z + 0.715], 0.006) }
    // A skylight and a grating to stand on, cleats along the rails, coils made up on their pins.
    let z = aft(12.3);
    for (lo, hi) in [([-0.62, 11.72], [0.62, 11.80]), ([-0.62, 12.80], [0.62, 12.88]), ([-0.62, 11.80], [-0.54, 12.80]), ([0.54, 11.80], [0.62, 12.80])] { b.on(c, M::Wood).block(&Frame::HERE, [lo[0], lo[1], z - 0.05], [hi[0], hi[1], z + 0.30], 0.02) }
    for s in [-1., 1.] {
        let f = Frame { o: [s * 0.29, 12.30, z + 0.42], x: [0., 1., 0.], y: unit([-s * 0.58, 0., 0.24]), z: unit([s * 0.24, 0., 0.58]) };
        b.on(c, M::Glass).slab(&f, &boxed(-0.50, -0.29, 0.50, 0.29, 0.), -0.01, 0.0, 0.);
        for i in 0..6 { let x = mix(-0.52, 0.52, i as f64 / 5.); b.on(c, M::Wood).block(&f, [x - 0.02, -0.33, -0.02], [x + 0.02, 0.33, 0.03], 0.006) }
        for v in [-0.33, 0.31] { b.on(c, M::Wood).block(&f, [-0.56, v - 0.025, -0.02], [0.56, v + 0.025, 0.035], 0.008) }
    }
    let z = aft(10.1);
    for i in 0..9 { let x = mix(-0.60, 0.60, i as f64 / 8.); b.on(c, M::Wood).block(&Frame::HERE, [x - 0.025, 9.98, z], [x + 0.025, 10.62, z + 0.055], 0.006) }
    for i in 0..6 { let y = mix(10.00, 10.60, i as f64 / 5.); b.on(c, M::Wood).block(&Frame::HERE, [-0.63, y - 0.022, z + 0.02], [0.63, y + 0.022, z + 0.062], 0.006) }
    b.pair(|b| for (y, up) in [(8.6, 0.55), (10.4, 0.55), (12.2, 0.55), (-0.6, 0.45), (2.6, 0.45), (-4.4, 0.45)] {
        let z = if y > ya { aft(y) } else { deck_z(y) } + up;
        // Clear of the planks along all that hangs.
        let x = [-0.2, 0.2].iter().flat_map(|d| [0., 0.3, 0.6].map(|l| h.reach(y + d, (z - l).min(7.0)))).fold(f64::MAX, f64::min) - if y > ya { 0.34 } else { 0.16 };
        let f = Frame { o: [x, y, z], x: [0., 1., 0.], y: [0., 0., 1.], z: [-1., 0., 0.] };
        b.on(c, M::Wood).swept(&curve(&[f.of([-0.20, 0.02, 0.07]), f.of([-0.10, 0., 0.075]), f.of([0.10, 0., 0.075]), f.of([0.20, 0.02, 0.07])], 3), &|t| { let r = 0.034 - 0.018 * (2. * t - 1f64).abs(); disc(0., 0., r, 8) }, f.z, false);
        b.on(c, M::Wood).block(&f, [-0.07, -0.03, if y > ya { -0.34 } else { -0.12 }], [0.07, 0.03, 0.07], 0.01);
        // The rope belayed on it, its rest hung in loops.
        for k in 0..3 { let o = 0.018 * k as f64; b.on(c, M::Rope).tube(&curve(&[f.of([-0.03 + o, 0.03, 0.105]), f.of([-0.11 - o, -0.22, 0.09]), f.of([-0.05, -0.52 - o * 1.5, 0.08]), f.of([0.06, -0.50 - o, 0.09]), f.of([0.11 + o, -0.20, 0.10]), f.of([0.03 - o, 0.03, 0.115])], 4), &|_| 0.016, 6) }
        b.on(c, M::Rope).tube(&curve(&[f.of([-0.13, 0.035, 0.09]), f.of([0., -0.03, 0.12]), f.of([0.13, 0.035, 0.09]), f.of([0.13, -0.035, 0.09]), f.of([0., 0.03, 0.125]), f.of([-0.13, -0.035, 0.09])], 4), &|_| 0.016, 6);
    });
    let by = [0., yf + 0.25, fore(yf) + 0.80];
    b.on(c, M::Metal).turned(&Frame::at(by), &[[0.20, -0.02], [0.205, 0.], [0.15, 0.06], [0.115, 0.18], [0.10, 0.28], [0.05, 0.33], [0., 0.34]], n);
    for s in [-1., 1.] { b.on(c, M::Wood).tube(&curve(&[[s * 0.34, by[1], fore(yf)], [s * 0.34, by[1], by[2] + 0.15], [s * 0.20, by[1], by[2] + 0.42], [0., by[1], by[2] + 0.50]], 4), &|_| 0.045, 8) }
    // The capstan with its bars, casks and coils.
    let p = [0., 5.05, deck_z(5.05)];
    b.bone("capstan", c, p, [0., 0., 1.]);
    let k = b.sides(16, 8);
    b.on("capstan", M::Wood).turned(&Frame::at(p), &[[0.52, 0.], [0.52, 0.10], [0.26, 0.18], [0.22, 0.45], [0.30, 0.72], [0.46, 0.78], [0.46, 1.00], [0.40, 1.05], [0., 1.07]], k);
    for i in 0..8 { let a = TAU * i as f64 / 8.; let (s, q) = a.sin_cos(); b.on("capstan", M::Wood).swept(&[add(p, [q * 0.24, s * 0.24, 0.10]), add(p, [q * 0.29, s * 0.29, 0.74])], &|_| boxed(-0.03, -0.05, 0.03, 0.05, 0.01), [q, s, 0.], false); b.on("capstan", M::Trim).block(&Frame::along(add(p, [q * 0.44, s * 0.44, 0.89]), [q, s, 0.], [0., 0., 1.]), [-0.045, -0.045, 0.], [0.045, 0.045, 0.024], 0.) }
    for (x, y, r) in [(2.55, -5.2, 0.36), (2.60, -4.38, 0.33), (-2.70, 4.2, 0.36)] { cask(b, [x, y, deck_z(y) - 0.04], r) }
    for (i, (x, y)) in [(1.2, 1.0), (-1.2, 1.1), (1.3, -7.3), (-1.3, -7.2), (-2.9, -2.6), (3.0, 2.2)].into_iter().enumerate() { coil(b.on(c, M::Rope), [x, y, if y < yf { fore(y) } else { deck_z(y) } - 0.01], 0.34, 0.027, 6, i as f64) }
}

fn cask(b: &mut Rig, at: P, r: f64) {
    let f = Frame::at(at);
    let k = b.sides(18, 6);
    let bulge = |t: f64| r * (1. - 0.18 * (2. * t - 1.).powi(2));
    let tall = r * 2.5;
    let mut o: Vec<Q> = (0..=8).map(|i| [bulge(i as f64 / 8.), tall * i as f64 / 8.]).collect();
    o.extend([[bulge(1.) - 0.03, tall], [bulge(1.) - 0.035, tall - 0.04], [0., tall - 0.04]]);
    b.on("hull", M::Wood).turned(&f, &o, k);
    for t in [0.06, 0.28, 0.72, 0.94] { b.on("hull", M::Steel).hoop(&f, &[[bulge(t - 0.035) + 0.001, tall * (t - 0.035)], [bulge(t - 0.035) + 0.008, tall * (t - 0.033)], [bulge(t + 0.035) + 0.008, tall * (t + 0.033)], [bulge(t + 0.035) + 0.001, tall * (t + 0.035)]], k) }
}

/// The wheel she is steered by, looking along a frame's z.
fn wheel(b: &mut Rig, f: &Frame) {
    let n = b.sides(32, 8);
    let w = b.on("helm", M::Wood);
    w.hoop(f, &[[0.52, -0.045], [0.64, -0.045], [0.66, -0.03], [0.66, 0.03], [0.64, 0.045], [0.52, 0.045], [0.505, 0.03], [0.505, -0.03], [0.52, -0.045]], n);
    w.turned(f, &[[0.17, -0.08], [0.18, -0.06], [0.18, 0.06], [0.15, 0.08]], 16);
    for i in 0..8 {
        let a = TAU * i as f64 / 8. + 0.2;
        let d = add(mul(f.x, a.cos()), mul(f.y, a.sin()));
        w.turned(&Frame::along(f.o, d, f.z), &[[0.032, 0.15], [0.032, 0.19], [0.020, 0.22], [0.030, 0.34], [0.020, 0.46], [0.030, 0.50], [0.030, 0.68], [0.018, 0.70], [0.030, 0.79], [0.024, 0.88], [0.010, 0.91]], 8);
    }
    let m = b.on("helm", M::Metal);
    m.hoop(f, &[[0.555, 0.045], [0.556, 0.052], [0.604, 0.052], [0.605, 0.045]].iter().rev().copied().collect::<Vec<_>>(), n);
    m.turned(f, &[[0.11, 0.08], [0.105, 0.10], [0.05, 0.12], [0., 0.125]], 16);
}

fn mast(b: &mut Rig, h: &Hull, m: &Mast) {
    let c = "hull";
    let k = b.sides(14, 2);
    let y = m.y;
    let foot = 5.4;
    let [t0, t1, t2] = m.top;
    let r = m.r;
    b.on(c, M::Wood).turned(&Frame::at([0., y, 0.]), &[[r * 1.05, foot], [r, mix(foot, t0, 0.4)], [r * 0.80, t0]], k);
    for i in 0..5 { let z = mix(9.6, t0 - 2.4, i as f64 / 4.); let q = r * mix(1., 0.82, (z - foot) / (t0 - foot)); b.on(c, M::Trim).hoop(&Frame::at([0., y, z]), &[[q - 0.01, -0.09], [q + 0.022, -0.08], [q + 0.022, 0.08], [q - 0.01, 0.09]], k) }
    let up = [0., y - r * 1.9, 0.];
    b.on(c, M::Wood).turned(&Frame::at(up), &[[r * 0.55, t0 - 2.1], [r * 0.62, t0 - 1.9], [r * 0.58, t0], [r * 0.42, t1]], k);
    b.on(c, M::Wood).turned(&Frame::at([0., y - r * 1.0, 0.]), &[[r * 0.36, t1 - 1.1], [r * 0.36, t1], [r * 0.18, t2 - 0.1], [r * 0.30, t2 - 0.06], [r * 0.30, t2 + 0.02], [0., t2 + 0.08]], k);
    for (z, a, e) in [(t0 - 0.06, y + r, y - r * 2.7), (t1 - 0.05, y - r * 2.5, y - r * 0.5)] { b.on(c, M::Trim).block(&Frame::HERE, [-r * 1.05, a.min(e), z - 0.12], [r * 1.05, a.max(e), z + 0.10], 0.03) }
    // The platform round its head.
    let z = t0 - 2.05;
    let w = r * 5.2;
    let o = round(&[(-w, y + w * 0.62, 0.06), (-w, y - w * 0.35, w * 0.5), (-w * 0.45, y - w * 0.92, w * 0.5), (w * 0.45, y - w * 0.92, w * 0.5), (w, y - w * 0.35, w * 0.5), (w, y + w * 0.62, 0.06)], 5);
    b.on(c, M::Wood).slab(&Frame::at([0., 0., z]), &o, 0., 0.09, 0.015);
    b.on(c, M::Trim).swept(&walked(&o, 0.5).iter().map(|q| [q[0], q[1], z + 0.10]).collect::<Vec<_>>(), &|_| boxed(-0.03, -0.05, 0.03, 0.07, 0.01), [0., 0., 1.], true);
    for x in [-r * 1.4, r * 1.4] { b.on(c, M::Wood).block(&Frame::HERE, [x - 0.06, y - w * 0.85, z - 0.16], [x + 0.06, y + w * 0.55, z], 0.015) }
    // Rope ladders to both platforms from boards on the hull's side.
    let ty = h.seen(y, 6.6)[0];
    let count = if m.name == "mizzen" { 4 } else { 6 };
    b.pair(|b| {
        let at = |i: usize| { let t = ty + 0.012 + i as f64 * 0.0265; let v = if t > AFT { UP - 0.045 } else if t < FORE { 0.99 } else { 0.965 }; (t, v) };
        let (a, e) = (at(0), at(count - 1));
        let l: Vec<(P, P)> = (0..=8).map(|i| { let t = mix(a.0 - 0.012, e.0 + 0.012, i as f64 / 8.); let o = h.out(t, 0.95); (h.off(t, a.1, 0.), unit([o[0], o[1], 0.])) }).collect();
        ribbon(b.on(c, M::Trim), &l, &boxed(-0.05, 0., 0.05, 0.52, 0.015), false);
        let head = [r * 0.6, y, t0 - 2.0];
        let lines: Vec<(P, P)> = (0..count).map(|i| { let (t, v) = at(i); let _ = v; let o = h.out(t, 0.95); (add(mad(h.at(t, a.1), unit([o[0], o[1], 0.]), 0.44), [0., 0., 0.10]), add(head, [0., -0.1 + 0.05 * i as f64, 0.])) }).collect();
        for (p, q) in &lines {
            let d = unit(sub(*q, *p));
            for s in [0.10, 0.62] { b.on(c, M::Trim).turned(&Frame::along(add(mad(*p, d, s), [-0.045, 0., 0.]), [1., 0., 0.], [0., 1., 0.]), &[[0.05, 0.], [0.105, 0.02], [0.115, 0.045], [0.105, 0.07], [0.05, 0.09]], 8) }
            for x in [-0.05, 0., 0.05] { let s = [0., x, 0.]; rope(b, c, add(mad(*p, d, 0.12), s), add(mad(*p, d, 0.60), s), 0.012, 0.) }
            b.on(c, M::Steel).tube(&[mad(*p, d, 0.05), { let q = h.seen(p[1], p[2] - 0.95); h.off(q[0], q[1], 0.10) }], &|_| 0.022, 5);
            rope(b, c, mad(*p, d, 0.66), *q, 0.026, 0.);
        }
        rungs(b, &lines, 0.09, 0.95, 0.42);
        // From the platform's edge to the next head.
        let lines: Vec<(P, P)> = (0..3).map(|i| ([w * 0.97, y - w * 0.10 + w * 0.30 * i as f64, z + 0.12], [r * 0.4, up[1], t1 - 0.9])).collect();
        for (p, q) in &lines { rope(b, c, *p, *q, 0.018, 0.); rope(b, c, add(*p, [0., 0., -0.1]), [r * 0.9, y, z - 1.5], 0.018, 0.) }
        rungs(b, &lines, 0.06, 0.93, 0.42);
        // Stays aft.
        let t = (ty + 0.03 + count as f64 * 0.0275).min(0.99);
        let p = if t > AFT { sub(h.at(t, UP), [0.1, 0., 0.08]) } else { h.at(t, 1.0) };
        rope(b, c, add(p, [0.1, 0., 0.1]), [0.05, up[1], t1 - 0.7], 0.024, 0.);
        rope(b, c, add(p, [0.1, 0.25, 0.1]), [0.05, y - r, t2 - 0.7], 0.018, 0.);
    });
    // Stays forward.
    if m.name != "fore" {
        let fwd = if m.name == "main" { &masts()[0] } else { &masts()[1] };
        rope(b, c, [0., y - r, t0 - 1.9], [0., fwd.y + 0.6, if m.name == "main" { 6.2 } else { 6.0 }], 0.040, 0.);
        rope(b, c, [0., y - r * 2., t1 - 0.8], [0., fwd.y, fwd.top[0] - 1.9], 0.028, 0.);
        rope(b, c, [0., y - r, t2 - 0.7], [0., fwd.y, fwd.top[1] - 0.8], 0.020, 0.);
    }
    // ---- yards, each with its sail on one bone
    let names = ["lower", "top", "topgallant"];
    for (i, q) in m.yards.iter().enumerate() {
        let bone = format!("yard_{}_{}", m.name, names[i]);
        let at = [0., y - r * [1.0, 1.9, 1.0][i] - [0.52, 0.42, 0.30][i], q[0]];
        b.bone(&bone, c, [0., y, q[0]], [0., 0., 1.]);
        let n = b.sides(12, 2);
        let thick = q[1] * 0.031;
        b.on(&bone, M::Wood).tube(&(0..=8).map(|k| add(at, [mix(-q[1], q[1], k as f64 / 8.), 0., 0.])).collect::<Vec<_>>(), &|t| thick * (1. - 0.55 * (2. * t - 1.).abs().powf(1.6)), n);
        for x in [-0.30, 0.30] { b.on(&bone, M::Trim).hoop(&Frame::axle(add(at, [x * q[1] - 0.05, 0., 0.])), &[[thick * 0.8, 0.], [thick * 1.02, 0.01], [thick * 1.02, 0.09], [thick * 0.8, 0.10]], n) }
        // What holds it to the mast, the ropes that hold its ends up, and one to stand on under it.
        b.on(&bone, M::Steel).tube(&[add(at, [0., 0., 0.]), [0., y - r * [0.6, 1.9, 1.0][i], q[0] + 0.05]], &|_| 0.05, 6);
        let hold = [m.top[0] - 0.2, m.top[1] - 0.2, m.top[2] - 0.3][i];
        for s in [-1., 1.] {
            rope(b, &bone, add(at, [s * q[1] * 0.96, 0., thick * 0.4]), [0., at[1] + 0.2, hold], 0.016, 0.);
            // What it is braced by: a block at its end, the rope from there in to the mast behind the sail and down along it.
            let e = add(at, [s * q[1] * 0.95, 0.42, -0.10]);
            b.on(&bone, M::Wood).turned(&Frame::along(e, [0., 0., 1.], [1., 0., 0.]), &[[0.03, -0.12], [0.07, -0.09], [0.075, 0.], [0.07, 0.09], [0.03, 0.12]], 8);
            b.on(&bone, M::Rope).tube(&[add(at, [s * q[1] * 0.95, thick * 0.5, 0.]), add(e, [0., -0.05, 0.02])], &|_| 0.018, 5);
            for d in [0., 0.09] { rope(b, &bone, add(e, [0., 0.04, d - 0.05]), [s * r * 1.3, y + r * 1.1, q[0] - 2.6 + d], 0.014, 0.12) }
            for k in 0..3 { let (a, e) = (mix(0.06, 0.94, k as f64 / 3.), mix(0.06, 0.94, (k + 1) as f64 / 3.)); rope(b, &bone, add(at, [s * q[1] * a, 0.10, -thick]), add(at, [s * q[1] * e, 0.10, -thick]), 0.013, 0.42) }
        }
        if i == 0 && !m.course { continue }
        // Its cloth: bellied forward, its foot drawn out to the yard under it.
        let (low, wide) = if i == 0 { (m.foot, q[1] * 0.93) } else { (m.yards[i - 1][0] + 0.42, m.yards[i - 1][1] * 0.90) };
        let head = q[1] * 0.90;
        let foot_y = if i == 0 { at[1] - 0.55 } else { at[1] - 0.12 };
        let top = q[0] - thick * 1.1;
        let tall = top - low;
        let belly = 0.24 * tall.min(6.5);
        let cloth = move |u: f64, v: f64| {
            let x = 2. * u - 1.;
            let w = mix(wide, head, v) * (1. - 0.055 * (PI * v).sin());
            let round = (1. - x * x).max(0.);
            let fill = round.powf(0.62) * (v.powf(0.9) * PI * 0.985 + 0.05).sin().max(0.).powf(0.62) * mix(1.12, 0.86, v);
            // Drawn into folds toward its lower corners.
            let pull = 0.055 * (1. - v).powi(2) * (x.abs() * 9. + v * 7.).sin() * x.abs().powi(2) * round.sqrt();
            [x * w, mix(foot_y, at[1] - thick * 0.6, v) - belly * fill + pull, low + tall * v + 0.13 * tall * round * (1. - v).powi(5)]
        };
        // Outward is forward: seen from ahead its left is the picture's right.
        sail(b, &bone, &|u, v| cloth(u, v), [20, 16], if i == 1 { &[0.62, 0.76, 0.88] } else if i == 0 { &[0.86] } else { &[] });
        // Where the wind lets go of it: drawn back toward the mast, most in its middle.
        for a in 0..7 { for e in 0..5 {
            let (u, v) = (mix(0.10, 0.90, a as f64 / 6.), mix(0.10, 0.88, e as f64 / 4.));
            let p = cloth(u, v);
            let much = (PI * u).sin().powf(0.8) * (PI * v).sin().powf(0.6);
            b.pulls.push(("sails_slack".into(), add(p, [0., -0.35, 0.]), 0.35 + 0.26 * wide.max(tall * 0.7), [0., 0.30 * belly * much, 0.05 * much]));
        } }
        for s in [-1., 1.] { let p = cloth(if s > 0. { 1. } else { 0. }, 0.); if i == 0 { rope(b, &bone, p, [s * (wide * 0.62), y + 4.2, 7.2], 0.022, 0.1) } else { rope(b, &bone, p, [s * m.yards[i - 1][1] * 0.95, at[1], m.yards[i - 1][0] + 0.12], 0.018, 0.) } }
        // Lashed to it all along.
        for k in 0..=16 { let u = k as f64 / 16.; let p = cloth(u, 1.); b.on(&bone, M::Rope).hoop(&Frame::axle([p[0], at[1], q[0]]), &{ let t = thick * (1. - 0.55 * (2. * u - 1f64).abs().powf(1.6)); [[t, 0.], [t + 0.016, 0.012], [t, 0.030]] }, 8) }
    }
}

/// The steps of a rope ladder across its lines.
fn rungs(b: &mut Rig, l: &[(P, P)], from: f64, to: f64, apart: f64) {
    let long = len(sub(l[0].1, l[0].0));
    let n = ((to - from) * long / apart / b.coarse.sqrt()) as usize;
    for i in 0..=n { let t = mix(from, to, i as f64 / n as f64); for w in l.windows(2) { b.on("hull", M::Rope).tube(&[lerp(w[0].0, w[0].1, t), lerp(w[1].0, w[1].1, t)], &|_| 0.011, 3) } }
}

/// Which strake of its side a place is on.
pub fn strake(h: &Hull, p: P) -> i64 { (h.seen(p[1], p[2])[1] * STRAKES as f64).floor() as i64 }

/// Its inside where planks are gone: timbers side by side, a deck with its beams, the dark of the hold far behind.
pub fn liner(b: &mut Rig) {
    let h = hull();
    let n = b.sides(30, 1);
    b.pair(|b| {
        b.on("hull", M::Trim).loft(&(0..=n).map(|i| { let t = mix(0.07, 0.95, i as f64 / n as f64); (0..=14).rev().map(|k| { let p = h.off(t, 0.10 + 0.88 * k as f64 / 14., -1.7); [p[0].max(0.02), p[1], p[2]] }).collect::<Vec<P>>() }).collect::<Vec<_>>(), false, [false; 2]);
        for i in 0..46 { h.rib(b.on("hull", M::Deck), 0.05 + 0.92 * i as f64 / 45., [0.05, 0.98], 12, 0.15, 0.17, -0.02) }
        for z in [3.05, 4.55] {
            let at = |y: f64| h.reach(y, z);
            b.on("hull", M::Deck).loft(&[-0.05, 0.05].map(|d| (0..=n).map(|i| { let y = mix(-10., 11., i as f64 / n as f64); [(at(y) - 0.16).max(0.05), y, z + d] }).collect::<Vec<P>>()), false, [false; 2]);
            for d in [-0.05, 0.05] { b.on("hull", M::Deck).loft(&{ let mut l = [0.16, 1.8].map(|inn| (0..=n).map(|i| { let y = mix(-10., 11., i as f64 / n as f64); [(at(y) - inn).max(0.04), y, z + d] }).collect::<Vec<P>>()); if d < 0. { l.reverse() } l }, false, [false; 2]) }
            for i in 0..26 { let y = mix(-9.5, 10.5, i as f64 / 25.); let x = at(y) - 0.2; b.on("hull", M::Deck).block(&Frame::HERE, [(x - 1.6).max(0.04), y - 0.09, z - 0.27], [x, y + 0.09, z - 0.05], 0.015) }
        }
    });
}
