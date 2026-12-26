//! What stands round an engine under a bonnet: battery, filter, tanks, fuses, struts, the wall behind with its mat, pipes and looms.

use super::rig::{Rig, M};
use super::shell::{add, boxed, curve, mad, mix, round, Frame, P};
use std::f64::consts::TAU;

/// A box with a lid that laps over it, ribbed, held down by clips.
fn lidded(b: &mut Rig, (lo, hi): (P, P), at: f64, body: M, lid: M, ribs: usize) {
    let c = "chassis";
    let z = mix(lo[2], hi[2], at);
    b.on(c, body).block(&Frame::HERE, lo, [hi[0], hi[1], z], 0.012);
    b.on(c, lid).block(&Frame::HERE, [lo[0] - 0.006, lo[1] - 0.006, z - 0.012], [hi[0] + 0.006, hi[1] + 0.006, z + 0.006], 0.004);
    b.on(c, lid).block(&Frame::HERE, [lo[0] + 0.004, lo[1] + 0.004, z], [hi[0] - 0.004, hi[1] - 0.004, hi[2]], 0.018);
    for i in 0..ribs { let y = mix(lo[1] + 0.03, hi[1] - 0.03, (i as f64 + 0.5) / ribs as f64); b.on(c, lid).block(&Frame::HERE, [lo[0] + 0.022, y - 0.004, hi[2] - 0.004], [hi[0] - 0.022, y + 0.004, hi[2] + 0.005], 0.002) }
    for (x, s) in [(lo[0] - 0.007, -1.), (hi[0] + 0.007, 1.)] { for v in [0.22, 0.78] {
        let y = mix(lo[1], hi[1], v);
        b.on(c, M::Metal).swept(&[[x, y, z - 0.035], [x + s * 0.006, y, z - 0.012], [x + s * 0.004, y, z + 0.010], [x - s * 0.008, y, z + 0.018]], &|_| boxed(-0.007, -0.0012, 0.007, 0.0012, 0.), [0., 1., 0.], false);
    } }
}

/// A hose with a clamp at each end.
fn hose(b: &mut Rig, l: &[P], r: f64) {
    let l = curve(l, 6);
    b.on("chassis", M::Rubber).tube(&l, &|_| r, 10);
    for (i, k) in [(1, 0), (l.len() - 2, l.len() - 1)] { let f = Frame::along(l[i], super::shell::sub(l[k], l[i]), [0.3, 0.8, 0.5]); b.on("chassis", M::Metal).hoop(&f, &[[r + 0.0005, -0.006], [r + 0.0030, -0.005], [r + 0.0030, 0.005], [r + 0.0005, 0.006]], 12); b.on("chassis", M::Metal).block(&f, [-0.006, r, -0.007], [0.006, r + 0.010, 0.007], 0.001) }
}

/// A cap one turns, notched round.
fn cap(b: &mut Rig, at: P, r: f64, m: M) {
    let s = b.on("chassis", m);
    s.turned(&Frame::at(at), &[[r * 0.8, -0.012], [r * 0.8, 0.], [r, 0.002], [r, 0.016], [r * 0.86, 0.021], [0., 0.021]], 16);
    for i in 0..10 { let a = TAU * i as f64 / 10.; s.block(&Frame { o: [at[0], at[1], at[2] + 0.002], x: [a.cos(), a.sin(), 0.], y: [-a.sin(), a.cos(), 0.], z: [0., 0., 1.] }, [r - 0.002, -0.004, 0.], [r + 0.003, 0.004, 0.013], 0.001) }
}

/// `y`: the radiator's front and the wall; `z`: the foot of the engine and what the bonnet leaves; `w`: half as wide as it is between
/// the wheels; `m`: the engine's middle along it, `deep`: half its length; `strut`: where a wheel's damper comes up.
pub fn fitted(b: &mut Rig, y: [f64; 2], z: [f64; 2], w: f64, (m, deep): (f64, f64), strut: P) {
    let c = "chassis";
    let h = z[1] - z[0];
    let at = |k: f64| z[0] + h * k;
    // ---- the wall: a mat pinned to it, a loom across with its clips, a duct over it
    let wall = y[1] - 0.003;
    b.on(c, M::Seat).slab(&Frame { o: [0., wall, 0.], x: [1., 0., 0.], y: [0., 0., 1.], z: [0., -1., 0.] }, &round(&[(-w * 0.94, at(0.05), 0.03), (w * 0.94, at(0.05), 0.03), (w * 0.94, at(0.86), 0.05), (w * 0.30, at(0.90), 0.05), (-w * 0.30, at(0.90), 0.05), (-w * 0.94, at(0.86), 0.05)], 3), 0., 0.022, 0.010);
    for i in 0..7 { for k in [0.16, 0.48, 0.79] { let x = mix(-w * 0.86, w * 0.86, i as f64 / 6.); b.on(c, M::Trim).stud([x, wall - 0.022, at(k)], [0., -1., 0.], 0.011, 8) } }
    for i in 0..6 { let x = mix(-w * 0.86, w * 0.86, (i as f64 + 0.5) / 6.); b.on(c, M::Trim).block(&Frame::HERE, [x - 0.003, wall - 0.025, at(0.12)], [x + 0.003, wall - 0.021, at(0.83)], 0.001) }
    let loom: Vec<P> = (0..=16).map(|i| { let t = i as f64 / 16.; [mix(-w * 1.02, w * 0.98, t), wall - 0.042, at(0.88) + 0.010 * (t * 19.).sin()] }).collect();
    b.on(c, M::Rubber).tube(&loom, &|_| 0.0125, 8);
    for i in [2, 6, 10, 14] { let f = Frame::along(loom[i], [1., 0., 0.], [0., 0., 1.]); b.on(c, M::Metal).hoop(&f, &[[0.013, -0.007], [0.0155, -0.006], [0.0155, 0.006], [0.013, 0.007]], 10); b.on(c, M::Metal).block(&Frame::at(loom[i]), [-0.007, 0., 0.012], [0.007, 0.040, 0.0155], 0.001) }
    // ---- the front: a beam painted as the body, with the catch and a sticker
    let beam = |x0: f64, x1: f64| [[x0, y[0] - 0.030, z[1] - 0.030], [x1, y[0] + 0.045, z[1] - 0.004]];
    let [lo, hi] = beam(-w * 0.86, w * 0.86);
    b.on(c, M::Trim).block(&Frame::HERE, lo, hi, 0.008);
    for i in 0..4 { let x = mix(-w * 0.76, w * 0.76, i as f64 / 3.); b.on(c, M::Metal).stud([x, y[0] + 0.020, hi[2]], [0., 0., 1.], 0.0085, 6) }
    b.on(c, M::Metal).block(&Frame::HERE, [-0.045, y[0] - 0.026, hi[2] - 0.002], [0.045, y[0] + 0.034, hi[2] + 0.006], 0.002);
    b.on(c, M::Steel).tube(&curve(&[[-0.020, y[0] - 0.012, hi[2] + 0.006], [-0.018, y[0] + 0.004, hi[2] + 0.022], [0.018, y[0] + 0.004, hi[2] + 0.022], [0.020, y[0] - 0.012, hi[2] + 0.006]], 4), &|_| 0.0042, 7);
    label(b, &Frame::at([-0.20, y[0] + 0.007, hi[2] + 0.0005]), 0.050, 0.022, 3);
    // Its top tank's ribs and the shroud round its fan.
    for i in 0..9 { let x = mix(-w * 0.62, w * 0.62, i as f64 / 8.); b.on(c, M::Trim).block(&Frame::HERE, [x - 0.004, y[0] + 0.045, z[1] - 0.070], [x + 0.004, y[0] + 0.084, z[1] - 0.026], 0.002) }
    hose(b, &[[0.20, y[0] + 0.070, at(0.82)], [0.215, y[0] + 0.125, at(0.86)], [0.205, m - deep - 0.08, at(0.80)], [0.12, m - deep + 0.02, at(0.66)]], 0.023);
    // ---- where the dampers come up: a cup in the arch, its bearing and nuts
    for s in [-1., 1.] {
        let f = Frame::at([s * strut[0], strut[1], strut[2]]);
        b.on(c, M::Trim).turned(&f, &[[0.115, -0.060], [0.098, -0.012], [0.085, 0.002], [0.052, 0.004]], 20);
        b.on(c, M::Steel).turned(&f, &[[0.055, 0.003], [0.055, 0.009], [0.030, 0.014], [0.026, 0.024], [0., 0.026]], 16);
        for i in 0..3 { let a = TAU * i as f64 / 3. + 0.4; b.on(c, M::Metal).turned(&f.move_([0.068 * a.cos(), 0.068 * a.sin(), 0.]), &[[0.013, 0.002], [0.013, 0.005], [0.0085, 0.006], [0.0085, 0.013], [0.004, 0.014], [0.004, 0.021], [0., 0.022]], 6) }
    }
    // ---- its left as one sits: the filter's box, a ribbed pipe in from the front, a pipe on to the engine
    let (lo, hi) = ([w * 0.56, m - 0.03, at(0.16)], [w * 0.93, m + 0.24, at(0.74)]);
    lidded(b, (lo, hi), 0.60, M::Trim, M::Trim, 5);
    label(b, &Frame::at([mix(lo[0], hi[0], 0.5), lo[1] + 0.055, hi[2] + 0.0055]), 0.045, 0.018, 2);
    let snout = curve(&[[w * 0.74, lo[1] + 0.02, at(0.44)], [w * 0.74, lo[1] - 0.07, at(0.50)], [w * 0.70, y[0] + 0.17, at(0.70)], [w * 0.64, y[0] + 0.05, at(0.74)]], 14);
    b.on(c, M::Rubber).tube(&snout, &|t| 0.036 + 0.0045 * (t * TAU * 11.).sin().max(-0.2), 12);
    let inlet: Vec<P> = curve(&[[w * 0.58, m + 0.19, at(0.60)], [w * 0.40, m + 0.215, at(0.72)], [0.24, m + deep + 0.14, at(0.74)], [0.02, m + deep + 0.10, at(0.64)]], 14);
    b.on(c, M::Rubber).tube(&inlet, &|t| 0.036 + if (0.12..0.55).contains(&t) { 0.0050 * (t * TAU * 22.).sin().max(-0.2) } else { 0. }, 12);
    for i in [5, 24, 38] { if i + 1 < inlet.len() { let f = Frame::along(inlet[i], super::shell::sub(inlet[i + 1], inlet[i]), [0.2, 0.3, 0.9]); b.on(c, M::Metal).hoop(&f, &[[0.037, -0.007], [0.042, -0.006], [0.042, 0.006], [0.037, 0.007]], 14) } }
    // Fuses under a lid before it, their loom out of it.
    let (lo, hi) = ([w * 0.80, m - 0.225, at(0.28)], [w * 1.0, m - 0.06, at(0.58)]);
    lidded(b, (lo, hi), 0.55, M::Trim, M::Trim, 0);
    label(b, &Frame::at([mix(lo[0], hi[0], 0.5), mix(lo[1], hi[1], 0.5), hi[2] + 0.0005]), 0.036, 0.040, 5);
    for (i, r) in [0.010, 0.007, 0.008].into_iter().enumerate() { let x = lo[0] + 0.02 + 0.022 * i as f64; b.on(c, M::Rubber).tube(&curve(&[[x, hi[1] - 0.01, at(0.36)], [x - 0.02, hi[1] + 0.03, at(0.30)], [w * 0.50 + 0.012 * i as f64, m + 0.02, at(0.30)], [0.30, m + 0.04 * i as f64, at(0.50)]], 5), &|_| r, 7) }
    // ---- its right: the battery in its tray, held down, its cables; the tank for what cools, the one for what washes
    let (lo, hi) = ([-w * 0.97, m + 0.03, at(0.14)], [-w * 0.62, m + 0.25, at(0.62)]);
    b.on(c, M::Steel).block(&Frame::HERE, [lo[0] - 0.012, lo[1] - 0.012, lo[2] - 0.012], [hi[0] + 0.012, hi[1] + 0.012, lo[2] + 0.018], 0.004);
    b.on(c, M::Trim).block(&Frame::HERE, lo, [hi[0], hi[1], hi[2] - 0.030], 0.006);
    b.on(c, M::Trim).block(&Frame::HERE, [lo[0] - 0.003, lo[1] - 0.003, hi[2] - 0.032], [hi[0] + 0.003, hi[1] + 0.003, hi[2]], 0.005);
    for i in 0..7 { let y = mix(lo[1] + 0.02, hi[1] - 0.02, i as f64 / 6.); b.on(c, M::Trim).block(&Frame::HERE, [hi[0] - 0.002, y - 0.004, lo[2] + 0.03], [hi[0] + 0.004, y + 0.004, hi[2] - 0.045], 0.001) }
    let mid = [(lo[0] + hi[0]) / 2., (lo[1] + hi[1]) / 2.];
    label(b, &Frame::at([mid[0], mid[1] + 0.055, hi[2] + 0.0005]), 0.060, 0.028, 4);
    b.on(c, M::Steel).block(&Frame::HERE, [lo[0] - 0.008, mid[1] - 0.012, hi[2]], [hi[0] + 0.008, mid[1] + 0.012, hi[2] + 0.006], 0.002);
    for x in [lo[0] - 0.004, hi[0] + 0.004] { b.on(c, M::Metal).rod([x, mid[1], lo[2]], [x, mid[1], hi[2] + 0.018], 0.0035, 6); b.on(c, M::Metal).stud([x, mid[1], hi[2] + 0.006], [0., 0., 1.], 0.009, 6) }
    for (x, m0) in [(lo[0] + 0.035, M::Trim), (hi[0] - 0.035, M::Red)] {
        let p = [x, lo[1] + 0.040, hi[2]];
        b.on(c, M::Metal).turned(&Frame::at(p), &[[0.010, 0.], [0.009, 0.020], [0., 0.021]], 10);
        b.on(c, M::Steel).block(&Frame::at(p), [-0.016, -0.026, 0.003], [0.016, 0.016, 0.015], 0.003);
        b.on(c, m0).block(&Frame::at(p), [-0.020, -0.046, 0.002], [0.020, -0.012, 0.022], 0.006);
    }
    b.on(c, M::Rubber).tube(&curve(&[[hi[0] - 0.035, lo[1] + 0.005, hi[2] + 0.012], [hi[0] - 0.030, lo[1] - 0.045, hi[2] + 0.010], [hi[0] + 0.030, lo[1] - 0.060, at(0.44)], [-0.33, m - deep * 0.3, at(0.34)]], 6), &|_| 0.0085, 8);
    b.on(c, M::Rubber).tube(&curve(&[[lo[0] + 0.035, lo[1] + 0.005, hi[2] + 0.012], [lo[0] + 0.030, lo[1] - 0.040, hi[2] - 0.010], [lo[0] - 0.02, lo[1] - 0.045, at(0.30)], [lo[0] - 0.03, lo[1] - 0.03, at(0.08)]], 6), &|_| 0.0085, 8);
    // The tank: white, in two halves with a seam, marks on its side.
    let (lo, hi) = ([-w * 0.95, m - 0.235, at(0.26)], [-w * 0.68, m - 0.055, at(0.64)]);
    let zs = mix(lo[2], hi[2], 0.52);
    b.on(c, M::Plate).block(&Frame::HERE, lo, [hi[0], hi[1], zs], 0.024);
    b.on(c, M::Plate).block(&Frame::HERE, [lo[0], lo[1], zs - 0.001], hi, 0.024);
    b.on(c, M::Plate).block(&Frame::HERE, [lo[0] - 0.005, lo[1] - 0.005, zs - 0.003], [hi[0] + 0.005, hi[1] + 0.005, zs + 0.003], 0.002);
    for k in [0.30, 0.42] { let q = mix(lo[2], hi[2], k); b.on(c, M::Trim).block(&Frame::HERE, [hi[0] - 0.001, lo[1] + 0.05, q - 0.0012], [hi[0] + 0.0012, hi[1] - 0.05, q + 0.0012], 0.) }
    cap(b, [mix(lo[0], hi[0], 0.5), mix(lo[1], hi[1], 0.42), hi[2] + 0.010], 0.030, M::Trim);
    hose(b, &[[hi[0] - 0.02, hi[1] - 0.03, hi[2] - 0.016], [hi[0] + 0.030, hi[1] - 0.01, hi[2] - 0.004], [-0.34, m - deep * 0.7, at(0.62)], [-0.24, m - deep * 0.9, at(0.52)]], 0.0095);
    hose(b, &[[-w * 0.60, y[0] + 0.070, at(0.78)], [-w * 0.62, y[0] + 0.13, at(0.80)], [-w * 0.72, lo[1] - 0.03, at(0.62)], [-w * 0.78, lo[1] + 0.012, at(0.50)]], 0.0095);
    // What fills the washers, its neck up at the front corner under a cap of its own color.
    b.on(c, M::Plate).tube(&curve(&[[w * 0.97, y[0] + 0.10, at(0.10)], [w * 0.96, y[0] + 0.11, at(0.50)], [w * 0.90, y[0] + 0.09, at(0.74)]], 5), &|_| 0.021, 12);
    cap(b, [w * 0.90, y[0] + 0.09, at(0.74) + 0.008], 0.027, M::Amber);
    // Brake fluid up on the wall on the driver's side.
    let p = [w * 0.80, wall - 0.075, at(0.80)];
    b.on(c, M::Metal).block(&Frame::at(p), [-0.030, -0.055, -0.060], [0.030, 0.060, -0.020], 0.010);
    b.on(c, M::Plate).block(&Frame::at(p), [-0.034, -0.050, -0.022], [0.034, 0.048, 0.022], 0.010);
    cap(b, add(p, [0., -0.004, 0.030]), 0.024, M::Trim);
    for d in [-0.018, 0.012] { b.on(c, M::Metal).tube(&curve(&[[p[0] - 0.030, p[1] + d, p[2] - 0.040], [p[0] - 0.060, p[1] + d, p[2] - 0.045], [p[0] - 0.09, wall - 0.03, at(0.52)], [p[0] - 0.10, wall - 0.03, at(0.10)]], 4), &|_| 0.0034, 6) }
    // The stick for the oil, with its loop.
    let p = [0.22, m - deep * 0.72, at(0.86)];
    b.on(c, M::Metal).tube(&curve(&[[0.30, m - deep * 0.7, at(0.30)], [0.27, m - deep * 0.72, at(0.62)], mad(p, [0., 0., 1.], -0.012)], 5), &|_| 0.0045, 6);
    b.on(c, M::Amber).tube(&(0..=14).map(|i| { let a = TAU * i as f64 / 14.; [p[0] + 0.012 * a.cos(), p[1], p[2] + 0.004 + 0.014 * a.sin()] }).collect::<Vec<_>>(), &|_| 0.0036, 6);
}

/// A sticker with lines printed on it.
fn label(b: &mut Rig, f: &Frame, w: f64, h: f64, lines: usize) {
    b.on("chassis", M::Plate).block(f, [-w, -h, 0.], [w, h, 0.0010], 0.);
    for i in 0..lines { let y = mix(h * 0.70, -h * 0.70, (i as f64 + 0.5) / lines as f64); let e = w * [0.82, 0.55, 0.74, 0.38, 0.66][i % 5]; b.on("chassis", M::Trim).block(f, [-w * 0.86, y - h * 0.32 / lines as f64, 0.0009], [e, y + h * 0.32 / lines as f64, 0.0016], 0.) }
}
