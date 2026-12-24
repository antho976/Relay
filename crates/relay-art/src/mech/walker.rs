//! A walking machine as tall as a house: a hull with a cockpit that turns on its hips, legs that bend back at the hock
//! as a bird's do, a gun for each arm and rockets on its shoulders.

use super::kit::*;
use super::kit::Stuff::*;
use relay_mesh::math::{add, len, mul, sub, unit, V3};

const AHEAD: V3 = [0., -1., 0.];
const UP: V3 = [0., 0., 1.];
const OUT: V3 = [1., 0., 0.];

/// Where each arm's barrel turns or slides, and which way.
pub fn build(m: &mut Works, number: &str) {
    m.bone("root", "", [0.; 3]);
    m.bone("pelvis", "root", [0., 0.15, 4.10]);
    m.bone("torso", "pelvis", [0., 0.10, 4.66]);
    m.bone("cockpit", "torso", [0., -0.86, 6.36]);
    m.bone("turret", "torso", [0., -1.62, 4.92]);
    m.both(|m| {
        m.bone("thigh_*", "pelvis", [0.92, 0.18, 4.08]);
        m.bone("calf_*", "thigh_*", [1.06, -0.62, 2.98]);
        m.bone("shank_*", "calf_*", [1.10, 0.86, 1.86]);
        m.bone("foot_*", "shank_*", [1.12, -0.10, 0.52]);
        m.bone("toe_in_*", "foot_*", [0.92, -0.46, 0.26]);
        m.bone("toe_out_*", "foot_*", [1.36, -0.44, 0.26]);
        m.bone("toe_back_*", "foot_*", [1.12, 0.30, 0.26]);
        m.bone("arm_*", "torso", [1.62, 0.16, 5.98]);
        m.bone("gun_*", "arm_*", [2.06, 0.30, 4.98]);
        m.bone("barrel_*", "gun_*", [2.06, -1.18, 4.92]);
        m.bone("pod_*", "torso", [1.06, 0.62, 6.72]);
        m.bone("hatch_*", "pod_*", [1.06, -0.08, 7.50]);
    });
    hips(m);
    hull(m, number);
    cockpit(m);
    turret(m);
    m.both(|m| { leg(m); foot(m); arm(m, number); if m.right() { rotary(m) } else { cannon(m) } pod(m) });
}

fn hips(m: &mut Works) {
    let p = m.of("pelvis");
    m.on("pelvis").of_stuff(Frame);
    let f = Fr::face([0., 0.72, 4.06], AHEAD, UP);
    m.lined(&f, &[(0., sect(0.42, 0.22, 0.26, 0.10, 2)), (0.20, sect(0.60, 0.30, 0.36, 0.14, 2)), (0.95, sect(0.60, 0.30, 0.36, 0.14, 2)), (1.18, sect(0.40, 0.20, 0.26, 0.10, 2))], 0.04, &[0.34, 0.80], 0.03);
    // The ring its hull turns on.
    let r = Fr::at([0., 0.10, 4.30]);
    m.turned(&r, &[[0.66, 0.], [0.72, 0.04], [0.72, 0.13], [0.62, 0.15], [0.62, 0.20], [0.70, 0.22], [0.70, 0.30], [0.64, 0.33]]);
    if m.small() { for i in 0..16 { let (s, c) = (i as f32 / 16. * std::f32::consts::TAU).sin_cos(); m.bolt(&Fr::face([0.72 * c, 0.10 + 0.72 * s, 4.385], [c, s, 0.], UP), 0.026) } }
    let front = Fr::face([0., -0.44, 4.03], unit([0., -1., -0.10]), UP);
    m.of_stuff(Armor).panel(&front, &[[-0.20, -0.46], [0.20, -0.46], [0.40, -0.12], [0.44, 0.22], [-0.44, 0.22], [-0.40, -0.12]], 0.13, 0.035, 0.085, 0.012);
    m.stripes(&front.go([0., 0.085, 0.142]), 0.46, 0.10, 5);
    m.bolts(&front.go([0., 0., 0.13]), &[[-0.385, 0.175], [0.385, 0.175], [-0.165, -0.415], [0.165, -0.415]], 0.024);
    let back = Fr::face([0., 0.70, 4.04], unit([0., 1., -0.06]), UP);
    m.of_stuff(Armor).panel(&back, &cut(0.72, 0.56, 0.12), 0.11, 0.03, 0.08, -0.012);
    m.of_stuff(Frame).louvres(&back.go([0., 0., 0.085]), 0.44, 0.30, 5, 0.07);
    m.both(|m| {
        m.on("pelvis");
        let s = Fr::face([0.46, 0.15, 4.36], unit([0.55, 0., 1.]), AHEAD);
        m.of_stuff(Armor).panel(&s.go([0.06, 0., -0.04]), &corners(0.34, 0.86, [0.10, 0.10, 0.04, 0.04]), 0.07, 0.022, 0.05, 0.);
        m.hose(&[[0.30, 0.72, 4.16], [0.46, 0.96, 4.36], [0.42, 0.98, 4.72], [0.34, 0.92, 5.02]], 0.040);
        let _ = p;
    });
}

fn hull(m: &mut Works, number: &str) {
    m.on("torso").of_stuff(Frame);
    m.turned(&Fr::at([0., 0.10, 4.62]), &[[0.56, 0.], [0.62, 0.04], [0.62, 0.16], [0.54, 0.20], [0.54, 0.34]]);
    // The hull itself runs from behind to its nose.
    let f = Fr::face([0., 1.24, 5.66], AHEAD, UP);
    let s = |w, t, b, c| sect(w, t, b, c, 2);
    let form = [(0.0f32, 0.62f32, 0.44f32, 0.46f32, 0.16f32), (0.22, 0.86, 0.72, 0.70, 0.22), (0.80, 0.98, 0.86, 0.78, 0.26), (1.60, 0.98, 0.86, 0.80, 0.26), (2.10, 0.86, 0.72, 0.80, 0.24), (2.70, 0.62, 0.34, 0.74, 0.18), (3.16, 0.42, 0.04, 0.64, 0.12), (3.34, 0.32, -0.08, 0.54, 0.09)];
let core = form.map(|(z, w, t, b, c)| (z, s(w * 0.94, t - 0.05 * (0.4 + t.max(0.)), b * 0.95, c)));
    m.shell(&f, &core, 0.03);
    // Laid over it: sheets over the haunch, the flank and down the nose, each with something let into it.
    if m.small() {
        for l in [-1f32, 1.] {
            let turn = |a: f32, b: f32| if l > 0. { (a, b) } else { (180. - b, 180. - a) };
            m.of_stuff(Armor);
            let c = m.clad(&f, &core, (0.26, 0.98), turn(24., 62.), 0.045, 0.015);
            m.slots(&c.go([0., 0.10, 0.002]), 0.30, 0.13, 6);
            m.bolts(&c, &[[-0.12, -0.28], [0.12, -0.28]], 0.024);
            let c = m.of_stuff(Armor).clad(&f, &core, (1.06, 1.66), turn(22., 60.), 0.045, 0.015);
            m.bolts(&c, &[[-0.08, -0.22], [0.08, -0.22], [-0.08, 0.22], [0.08, 0.22]], 0.024);
            m.of_stuff(Armor).clad(&f, &core, (2.42, 3.02), turn(-6., 30.), 0.040, 0.014);
            m.of_stuff(Trim).clad(&f, &core, (2.30, 2.38), turn(-20., 60.), 0.030, 0.010);
        }
    }
    // Plates over it, sharp-edged, with gaps between.
    m.both(|m| {
        m.on("torso");
        // Cheeks: from the shoulder down to the nose.
        let a = Fr::face([0.79, -1.00, 5.42], unit([1., -0.40, 0.04]), UP);
        m.of_stuff(Armor).panel(&a, &[[-0.78, -0.40], [0.30, -0.56], [0.52, -0.40], [0.54, 0.34], [0.36, 0.52], [-0.20, 0.36], [-0.80, -0.04]], 0.11, 0.035, 0.08, 0.012);
        m.of_stuff(Trim).panel(&a.go([0.10, -0.06, 0.10]), &corners(0.50, 0.42, [0.05, 0.12, 0.05, 0.12]), 0.045, 0.014, 0.05, -0.012);
        m.bolts(&a.go([0., 0., 0.11]), &[[-0.70, -0.34], [0.26, -0.49], [0.46, 0.28], [0.32, 0.43]], 0.026);
        if m.right() { m.stripes(&a.go([-0.42, -0.24, 0.123]), 0.36, 0.12, 4) }
        m.letters(&a.go([0.10, -0.06, 0.134]), number, 0.26);
        m.seams(&a.go([0., 0., 0.123]), &[&[[-0.20, 0.27], [-0.20, -0.10], [-0.30, -0.20], [-0.30, -0.36]], &[[0.40, -0.30], [0.40, 0.33]]], 0.012);
        m.print(&a.go([-0.52, 0.02, 0.123]), "UNIT 4", 0.044);
        m.hatch(&a.go([-0.54, -0.18, 0.121]), 0.20, 0.18);
        // Behind the arm: an intake, and what lies over it.
        let q = Fr::face([0.955, 0.66, 5.62], unit([1., 0.12, 0.]), UP);
        m.of_stuff(Armor).panel(&q, &corners(0.86, 1.02, [0.16, 0.20, 0.10, 0.16]), 0.10, 0.03, 0.075, 0.);
        m.of_stuff(Frame).louvres(&q.go([0.02, -0.04, 0.075]), 0.52, 0.62, 7, 0.11);
        // Shoulders: a slab over the hull on either side of its spine.
        let t = Fr::face([0.50, 0.36, 6.50], unit([0.24, 0.02, 1.]), AHEAD);
        m.of_stuff(Armor).panel(&t, &corners(0.76, 1.30, [0.12, 0.18, 0.06, 0.06]), 0.11, 0.032, 0.08, 0.012);
        m.bolts(&t.go([0., 0., 0.11]), &[[-0.33, -0.60], [0.28, -0.60], [-0.33, 0.60], [0.24, 0.56]], 0.026);
        m.seams(&t.go([0., 0., 0.123]), &[&[[-0.29, -0.16], [0.10, -0.16], [0.16, -0.10], [0.28, -0.10]]], 0.012);
        m.hatch(&t.go([-0.04, 0.18, 0.121]), 0.34, 0.32);
        m.slots(&t.go([-0.04, -0.38, 0.123]), 0.34, 0.14, 7);
        m.grab(&t.go([0.20, 0.42, 0.10]).turn(2, 90.), 0.24, 0.07, 0.013);
        // Brow plates beside the canopy.
        let b = Fr::face([0.60, -0.98, 6.17], unit([0.62, -0.42, 1.]), AHEAD);
        m.of_stuff(Armor).panel(&b, &[[-0.12, -0.44], [0.22, -0.44], [0.24, 0.10], [0.02, 0.62], [-0.10, 0.62]], 0.08, 0.024, 0.055, 0.008);
        // Lamps under it.
        let l = Fr::face([0.36, -1.98, 5.36], unit([0.42, -1., -0.05]), UP);
        m.of_stuff(Frame).steps(&l, &cut(0.26, 0.30, 0.05), &[[0.012, -0.05], [0., 0.], [0., 0.09], [0.016, 0.105], [0.030, 0.07]]);
        for y in [0.062, -0.062] { m.lens(&l.go([0., y, 0.085]), 0.044, 0.04) }
        // Below: a belly in two.
        let u = Fr::face([0.36, -0.72, 4.88], unit([0.34, -0.12, -1.]), AHEAD);
        m.of_stuff(Armor).panel(&u, &corners(0.56, 1.10, [0.10, 0.10, 0.10, 0.10]), 0.08, 0.024, 0.07, 0.008);
        // Outlets behind, one over the other.
        for (z, r) in [(6.16f32, 0.150f32), (5.74, 0.120)] {
            let e = Fr::face([0.42, 1.24, z], unit([0.10, 1., 0.34]), UP);
            m.of_stuff(Steel).turned(&e, &[[r * 0.94, -0.16], [r * 1.06, -0.12], [r * 1.06, 0.02], [r * 0.90, 0.04], [r * 0.90, 0.20], [r * 1.02, 0.22], [r * 1.02, 0.30], [r * 0.84, 0.30], [r * 0.80, 0.10]]);
        }
        m.of_stuff(Trim).panel(&Fr::face([0.42, 1.21, 5.32], unit([0.12, 1., -0.05]), UP), &cut(0.44, 0.40, 0.08), 0.06, 0.02, 0.05, -0.01);
        // Rungs up its side, for whoever drives it: they say how large it is.
        for i in 0..5 {
            let z = 4.98 + 0.21 * i as f32;
            m.of_stuff(Steel).tube(&crate::forge::loft::curve(&[[0.78, -0.10, z], [1.00, -0.10, z], [1.00, 0.20, z], [0.78, 0.20, z]], 3), |_| 0.013, 6);
        }
    });
    m.on("torso");
    // Its spine, with cables on it.
    m.of_stuff(Frame).block(&Fr::at([0., 0.42, 6.52]), [0.20, 1.40, 0.14], 0.03);
    for x in [-0.055f32, 0., 0.055] { m.cable(&[[x, -0.22, 6.60], [x * 1.2, 0.20, 6.625], [x, 0.80, 6.625], [x * 0.8, 1.14, 6.50], [x * 0.8, 1.26, 6.24]], 0.022) }
    let b = Fr::face([0., 1.22, 5.56], unit([0., 1., 0.02]), UP);
    m.of_stuff(Frame).louvres(&b, 0.32, 0.86, 9, 0.10);
    // Nose: a chin plate, and an eye over it.
    let n = Fr::face([0., -2.095, 5.36], unit([0., -1., -0.24]), UP);
    m.of_stuff(Armor).panel(&n, &[[-0.13, -0.26], [0.13, -0.26], [0.24, -0.10], [0.24, 0.20], [0.16, 0.27], [-0.16, 0.27], [-0.24, 0.20], [-0.24, -0.10]], 0.09, 0.026, 0.055, -0.012);
    m.lens(&n.go([0., 0.045, 0.082]), 0.105, 0.05);
    m.of_stuff(Frame).louvres(&n.go([0., -0.155, 0.072]), 0.22, 0.10, 3, 0.04);
    // Aerials.
    for (x, l) in [(0.62f32, 1.02f32), (0.50, 0.62)] {
        m.of_stuff(Frame).drum(&Fr::at([-x, 1.02, 6.52]), 0.040, 0.10, 0.01);
        m.of_stuff(Steel).tube(&[[-x, 1.02, 6.60], [-x - 0.03, 1.10, 6.60 + l]], |t| 0.016 - 0.010 * t, 6);
    }
}

fn cockpit(m: &mut Works) {
    // Glass in a frame, over the slope of the nose; it opens on the hinge behind it.
    m.on("cockpit");
    let f = Fr::face([0., -0.62, 5.66], AHEAD, UP);
    let s = |w: f32, t: f32| sect(w, t, -(t - 0.30).max(0.05).min(t - 0.02), 0.13, 2);
    let form = [(0.10f32, 0.40f32, 0.79f32), (0.36, 0.42, 0.79), (0.78, 0.38, 0.50), (1.24, 0.29, 0.17)];
    m.of_stuff(Lens).shell(&f, &form.map(|(z, w, t)| (z, s(w, t))), 0.02);
    m.of_stuff(Trim);
    let over = |z0: f32, z1: f32| -> Vec<(f32, Vec<P2>)> {
        let at = |z: f32| { let k = form.partition_point(|x| x.0 <= z).clamp(1, 3); let (a, b) = (form[k - 1], form[k]); let t = (z - a.0) / (b.0 - a.0); s(a.1 + (b.1 - a.1) * t + 0.028, a.2 + (b.2 - a.2) * t + 0.028) };
        vec![(z0, at(z0)), (z1, at(z1))]
    };
    for (a, b) in [(0.02f32, 0.14f32), (0.35, 0.42), (0.76, 0.83), (1.18, 1.28)] { m.shell(&f, &over(a, b), 0.012) }
    // And a bar down its middle.
    let line = [[0., 0.10, 0.80], [0., 0.38, 0.80], [0., 0.80, 0.51], [0., 1.24, 0.18]].map(|[_, z, y]: [f32; 3]| f.p([0., y + 0.004, z]));
    let rings: Vec<Vec<V3>> = line.iter().map(|p| [[0.034, -0.03], [0.034, 0.012], [0.020, 0.026], [-0.020, 0.026], [-0.034, 0.012], [-0.034, -0.03]].iter().map(|[x, z]: &P2| add(*p, add(mul(f.x, *x), [0., 0., *z]))).collect()).collect();
    m.rings(&rings, [true, true]);
    m.of_stuff(Steel).drum(&Fr::face([-0.22, -0.70, 6.46], OUT, UP), 0.040, 0.44, 0.008);
}

fn turret(m: &mut Works) {
    // Two small guns under its chin.
    let t = m.of("turret");
    m.on("turret").of_stuff(Frame).turned(&Fr::at(add(t, [0., 0., -0.16])), &[[0.10, 0.], [0.17, 0.03], [0.19, 0.12], [0.19, 0.20], [0.16, 0.24]]);
    m.of_stuff(Armor).lined(&Fr::face(add(t, [0., 0.22, -0.10]), AHEAD, UP), &[(0., sect(0.14, 0.09, 0.07, 0.04, 2)), (0.12, sect(0.18, 0.11, 0.09, 0.05, 2)), (0.38, sect(0.18, 0.10, 0.09, 0.05, 2)), (0.50, sect(0.14, 0.06, 0.07, 0.03, 2))], 0.014, &[0.20], 0.014);
    m.both(|m| {
        m.on("turret");
        let f = Fr::face(add(t, [0.075, -0.24, -0.105]), AHEAD, UP);
        m.of_stuff(Steel).turned(&f, &[[0.036, 0.], [0.036, 0.16], [0.028, 0.17], [0.028, 0.42], [0.040, 0.43], [0.040, 0.52], [0.034, 0.53], [0.018, 0.53], [0.018, 0.46]]);
    });
}

fn leg(m: &mut Works) {
    let (h, k, c, a) = (m.of("thigh_*"), m.of("calf_*"), m.of("shank_*"), m.of("foot_*"));
    // ---- hip to knee
    m.on("thigh_*").of_stuff(Frame).hub(&Fr::face(add(h, [-0.05, 0., 0.]), OUT, UP), 0.40, 0.62);
    let f = Fr::along(h, k, AHEAD);
    let l = len(sub(k, h));
    let s = |w, f, b, c| sect(w, f, b, c, 2);
    m.shell(&f, &[(0.05, s(0.22, 0.26, 0.26, 0.08)), (l * 0.5, s(0.24, 0.28, 0.28, 0.09)), (l * 0.94, s(0.20, 0.22, 0.24, 0.07))], 0.03);
    let sh = vec![(0.30, s(0.30, 0.34, 0.20, 0.10)), (0.46, s(0.35, 0.42, 0.24, 0.13)), (l * 0.70, s(0.34, 0.40, 0.22, 0.12)), (l * 0.90, s(0.28, 0.32, 0.18, 0.09))];
    m.of_stuff(Armor).lined(&f, &sh, 0.03, &[l * 0.56], 0.026);
    if m.small() {
        let c = m.of_stuff(Armor).clad(&f, &sh, (0.40, l * 0.68), (50., 130.), 0.05, 0.016);
        m.hatch(&c.go([0.06, -0.02, 0.]), 0.20, 0.26);
        m.print(&c.go([-0.10, 0.17, 0.002]).turn(2, 180.), "NO STEP", 0.045);
        m.of_stuff(Armor).clad(&f, &sh, (0.38, l * 0.80), (146., 212.), 0.045, 0.015);
        m.of_stuff(Frame).clad(&f, &sh, (0.42, l * 0.80), (232., 308.), 0.035, 0.012);
    }
    let o = f.side([1., 0., 0.], [0.345, 0.05, l * 0.50]);
    m.of_stuff(Trim).panel(&o, &corners(0.46, 0.56, [0.10, 0.14, 0.14, 0.10]), 0.07, 0.022, 0.06, -0.012);
    m.bolts(&o.go([0., 0., 0.07]), &[[-0.17, -0.21], [0.17, -0.21], [-0.15, 0.21], [0.15, 0.21]], 0.026);
    // A guard that hangs over the hip.
    let g = Fr::face(add(h, [0.31, -0.02, 0.10]), unit([1., 0., 0.10]), UP);
    m.of_stuff(Armor).panel(&g, &[[-0.44, -0.10], [-0.26, -0.44], [0.26, -0.44], [0.44, -0.10], [0.40, 0.24], [0.20, 0.42], [-0.20, 0.42], [-0.40, 0.24]], 0.09, 0.028, 0.075, 0.012);
    m.of_stuff(Steel).drum(&g.go([0., -0.02, 0.09]), 0.10, 0.05, 0.012);
    m.bolts(&g.go([0., 0., 0.09]), &[[-0.35, 0.02], [0.35, 0.02], [0., 0.35], [0., -0.38]], 0.026);
    // ---- knee to hock
    m.on("calf_*").of_stuff(Frame).hub(&Fr::face(k, OUT, UP), 0.32, 0.74);
    let g = Fr::along(k, c, UP);
    let n = len(sub(c, k));
    m.shell(&g, &[(0.04, s(0.20, 0.22, 0.24, 0.07)), (n * 0.45, s(0.22, 0.24, 0.22, 0.08)), (n * 0.96, s(0.17, 0.19, 0.18, 0.06))], 0.03);
    let sh = vec![(0.24, s(0.28, 0.26, 0.28, 0.10)), (0.46, s(0.33, 0.34, 0.33, 0.13)), (n * 0.56, s(0.32, 0.33, 0.29, 0.12)), (n * 0.82, s(0.24, 0.25, 0.21, 0.09))];
    m.of_stuff(Armor).lined(&g, &sh, 0.03, &[n * 0.36, n * 0.66], 0.026);
    if m.small() {
        let c = m.of_stuff(Armor).clad(&g, &sh, (n * 0.40, n * 0.74), (56., 124.), 0.045, 0.015);
        m.slots(&c.go([0., 0.04, 0.002]), 0.26, 0.12, 6);
        m.bolts(&c, &[[-0.15, -0.13], [0.15, -0.13]], 0.024);
        m.of_stuff(Armor).clad(&g, &sh, (n * 0.22, n * 0.72), (152., 208.), 0.04, 0.014);
        let c = m.of_stuff(Frame).clad(&g, &sh, (n * 0.26, n * 0.70), (232., 308.), 0.04, 0.014);
        m.of_stuff(Frame).louvres(&c, 0.30, 0.44, 5, 0.05);
    }
    let cap = Fr::face(add(k, [0., -0.24, 0.04]), unit([0., -1., 0.16]), UP);
    m.of_stuff(Armor).panel(&cap, &[[-0.16, -0.42], [0.16, -0.42], [0.31, -0.20], [0.33, 0.16], [0.20, 0.38], [-0.20, 0.38], [-0.33, 0.16], [-0.31, -0.20]], 0.14, 0.045, 0.08, 0.014);
    m.bolts(&cap.go([0., 0., 0.14]), &[[-0.24, 0.12], [0.24, 0.12], [0., -0.34]], 0.028);
    let o = g.side([1., 0., 0.], [0.322, 0.02, n * 0.46]);
    m.of_stuff(Trim).panel(&o, &corners(0.36, 0.78, [0.08, 0.10, 0.10, 0.08]), 0.06, 0.02, 0.055, -0.012);
    m.of_stuff(Frame).louvres(&o.go([0., 0.06, 0.044]), 0.20, 0.42, 6, 0.05);
    // ---- hock to ankle
    m.on("shank_*").of_stuff(Frame).hub(&Fr::face(c, OUT, UP), 0.27, 0.62);
    let q = Fr::along(c, a, AHEAD);
    let u = len(sub(a, c));
    for x in [-0.15f32, 0.15] { m.of_stuff(Frame).shell(&q.go([x, 0., 0.]), &[(0.06, s(0.065, 0.15, 0.15, 0.03)), (u * 0.5, s(0.070, 0.13, 0.13, 0.03)), (u * 0.96, s(0.060, 0.12, 0.12, 0.03))], 0.018) }
    let sh = vec![(0.26, s(0.27, 0.26, -0.04, 0.09)), (0.46, s(0.31, 0.32, -0.02, 0.11)), (u * 0.62, s(0.28, 0.28, -0.03, 0.10)), (u * 0.84, s(0.22, 0.22, -0.04, 0.08))];
    m.of_stuff(Armor).lined(&q, &sh, 0.028, &[u * 0.46], 0.024);
    if m.small() {
        for a in [(-22f32, 48f32), (132., 202.)] {
            let c = m.of_stuff(Armor).clad(&q, &sh, (0.36, u * 0.74), a, 0.035, 0.012);
            m.bolts(&c, &[[0., -0.20], [0., 0.20]], 0.022);
        }
    }
    let z = q.side([0., 1., 0.], [0., 0.315, u * 0.40]);
    m.of_stuff(Trim).panel(&z, &corners(0.28, 0.44, [0.06, 0.09, 0.09, 0.06]), 0.06, 0.02, 0.05, -0.012);
    m.stripes(&z.go([0., -0.02, 0.05]), 0.17, 0.09, 3);
    // ---- what moves them
    for (i, x) in [-0.20f32, 0.20].into_iter().enumerate() {
        let i = ["in", "out"][i];
        m.ram(&format!("piston_thigh_{i}_*"), ("thigh_*", f.p([x * 0.9, -0.30, l * 0.14])), ("calf_*", g.p([x * 0.9, 0.29, n * 0.20])), 0.075);
        m.ram(&format!("piston_hock_{i}_*"), ("calf_*", g.p([x * 0.72, -0.24, n * 0.08])), ("shank_*", q.p([x * 0.72, 0.20, u * 0.14])), 0.070);
    }
    m.ram("piston_ankle_*", ("shank_*", q.p([0., -0.13, u * 0.36])), ("foot_*", add(a, [0., 0.27, 0.02])), 0.070);
    m.on("calf_*").hose(&[f.p([0.20, -0.26, l * 0.58]), f.p([0.40, -0.34, l * 0.90]), g.p([0.42, 0.26, 0.16]), g.p([0.27, 0.28, 0.44])], 0.040);
    m.on("shank_*").hose(&[g.p([0.18, -0.16, n * 0.74]), g.p([0.32, -0.30, n * 0.96]), q.p([0.32, -0.20, 0.16]), q.p([0.18, -0.14, 0.46])], 0.034);
}

fn foot(m: &mut Works) {
    let a = m.of("foot_*");
    m.on("foot_*").of_stuff(Frame).hub(&Fr::face(a, OUT, UP), 0.22, 0.56);
    m.steps(&Fr::at([a[0], a[1] - 0.02, 0.10]), &cut(0.60, 0.84, 0.18), &[[0.05, 0.], [0., 0.05], [0., 0.20], [0.10, 0.32]]);
    m.of_stuff(Rubber).steps(&Fr::at([a[0], a[1] - 0.02, 0.]), &cut(0.54, 0.76, 0.16), &[[0.04, 0.], [0., 0.03], [0., 0.09], [0.02, 0.12]]);
    let f = Fr::face([a[0], a[1] - 0.34, 0.42], unit([0., -1., 0.9]), UP);
    m.of_stuff(Armor).panel(&f, &corners(0.52, 0.34, [0.08, 0.12, 0.12, 0.08]), 0.09, 0.028, 0.06, 0.01);
    for (name, way, long) in [("toe_in_*", unit([-0.24, -1., 0.]), 0.86f32), ("toe_out_*", unit([0.40, -1., 0.]), 0.82), ("toe_back_*", [0., 1., 0.], 0.60)] {
        let t = m.of(name);
        m.on(name);
        let across = relay_mesh::math::cross(way, UP);
        m.of_stuff(Frame).hub(&Fr::face(t, across, UP), 0.13, 0.34);
        let g = Fr::face([t[0], t[1], 0.], way, UP);
        let o = |w: f32, lo: f32, hi: f32, c: f32| sect(w, hi, -lo, c, 2);
        m.of_stuff(Frame).shell(&g, &[(0.02, o(0.15, 0.07, 0.30, 0.05)), (long * 0.6, o(0.15, 0.07, 0.22, 0.05)), (long * 0.92, o(0.10, 0.07, 0.15, 0.03))], 0.02);
        m.of_stuff(Armor).lined(&g, &[(0.10, o(0.20, 0.10, 0.40, 0.08)), (0.26, o(0.22, 0.10, 0.40, 0.09)), (long * 0.66, o(0.20, 0.10, 0.28, 0.07)), (long * 0.86, o(0.15, 0.10, 0.20, 0.04))], 0.025, &[long * 0.46], 0.022);
        m.of_stuff(Rubber).steps(&Fr { o: g.p([0., 0., long * 0.44]), x: mul(across, 1.), y: way, z: UP }, &corners(0.36, long * 0.82, [0.04, 0.10, 0.10, 0.04]), &[[0.025, 0.], [0., 0.025], [0., 0.08], [0.02, 0.10]]);
        m.rub = 0.8;
        m.of_stuff(Steel).shell(&g, &[(long * 0.78, o(0.115, 0.012, 0.165, 0.03)), (long * 0.96, o(0.095, 0.006, 0.120, 0.025)), (long * 1.10, o(0.050, 0.002, 0.045, 0.012))], 0.012);
        m.rub = 0.;
    }
}

fn arm(m: &mut Works, number: &str) {
    let (s, e) = (m.of("arm_*"), m.of("gun_*"));
    m.on("torso").of_stuff(Frame).turned(&Fr::face([0.90, s[1], s[2]], OUT, UP), &[[0.34, 0.], [0.38, 0.03], [0.38, 0.24], [0.32, 0.28], [0.32, 0.40]]);
    m.on("arm_*").of_stuff(Frame).hub(&Fr::face(s, OUT, UP), 0.36, 0.60);
    let f = Fr::along(s, e, AHEAD);
    let l = len(sub(e, s));
    let k = |w, f, b, c| sect(w, f, b, c, 2);
    m.shell(&f, &[(0.10, k(0.18, 0.22, 0.22, 0.06)), (l * 0.94, k(0.15, 0.19, 0.19, 0.05))], 0.03);
    // A shield over the shoulder, in two that lap.
    let g = Fr::face(add(s, [0.33, -0.02, 0.10]), unit([1., 0., 0.26]), UP);
    m.of_stuff(Armor).panel(&g, &[[-0.50, -0.42], [0.50, -0.42], [0.60, -0.10], [0.54, 0.30], [0.34, 0.46], [-0.34, 0.46], [-0.54, 0.30], [-0.60, -0.10]], 0.12, 0.036, 0.10, 0.014);
    m.bolts(&g.go([0., 0., 0.12]), &[[-0.44, -0.36], [0.44, -0.36], [-0.46, 0.27], [0.46, 0.27]], 0.028);
    m.letters(&g.go([0., 0.02, 0.136]), number, 0.34);
    m.seams(&g.go([0., 0., 0.135]), &[&[[-0.47, -0.21], [-0.12, -0.21], [-0.06, -0.27], [0.47, -0.27]]], 0.012);
    m.print(&g.go([0.20, -0.235, 0.135]), "CAUTION", 0.036);
    let t = Fr::face(add(s, [0.10, -0.02, 0.46]), unit([0.40, 0., 1.]), AHEAD);
    m.of_stuff(Armor).panel(&t, &corners(0.56, 1.00, [0.14, 0.14, 0.06, 0.06]), 0.10, 0.03, 0.07, 0.);
    m.of_stuff(Armor).lined(&f, &[(l * 0.40, k(0.22, 0.26, 0.24, 0.08)), (l * 0.56, k(0.25, 0.29, 0.27, 0.09)), (l * 0.80, k(0.21, 0.24, 0.23, 0.07))], 0.024, &[l * 0.68], 0.02);
    m.ram("piston_arm_*", ("arm_*", f.p([0., -0.28, l * 0.34])), ("gun_*", add(e, [0., 0.44, -0.02])), 0.062);
    m.on("arm_*").hose(&[f.p([-0.10, 0.20, l * 0.30]), f.p([-0.22, 0.38, l * 0.72]), add(e, [-0.24, -0.34, 0.24]), add(e, [-0.16, -0.52, 0.12])], 0.036);
    // What is behind the barrel on either.
    m.on("gun_*").of_stuff(Frame).hub(&Fr::face(e, OUT, UP), 0.25, 0.66);
    let b = Fr::face([e[0], e[1] + 0.52, e[2] - 0.06], AHEAD, UP);
    m.of_stuff(Frame).shell(&b, &[(0., k(0.17, 0.17, 0.17, 0.05)), (0.16, k(0.24, 0.24, 0.24, 0.07)), (1.44, k(0.24, 0.24, 0.24, 0.07)), (1.66, k(0.17, 0.17, 0.17, 0.05))], 0.03);
    let sh = vec![(0.66, k(0.30, 0.31, 0.12, 0.10)), (0.80, k(0.34, 0.35, 0.14, 0.12)), (1.40, k(0.33, 0.33, 0.13, 0.12)), (1.58, k(0.25, 0.25, 0.10, 0.08))];
    m.of_stuff(Armor).lined(&b, &sh, 0.028, &[1.20], 0.024);
    if m.small() {
        let c = m.of_stuff(Armor).clad(&b, &sh, (0.74, 1.17), (50., 130.), 0.035, 0.012);
        m.hatch(&c, 0.24, 0.26);
        let c = m.of_stuff(Armor).clad(&b, &sh, (1.23, 1.50), (40., 140.), 0.030, 0.010);
        m.slots(&c, 0.30, 0.10, 6);
    }
    let o = b.side([1., 0., 0.], [0.335, 0.04, 1.08]);
    m.of_stuff(Trim).panel(&Fr { x: mul(o.y, -1.), y: o.x, ..o }.go([0., 0., 0.]), &corners(0.40, 0.30, [0.05, 0.08, 0.08, 0.05]), 0.05, 0.016, 0.045, -0.01);
}

/// Six barrels that turn, fed from a drum.
fn rotary(m: &mut Works) {
    let b = m.of("barrel_*");
    let f = Fr::face(b, AHEAD, UP);
    m.on("gun_*").of_stuff(Frame).turned(&f.go([0., 0., -0.10]), &[[0.17, -0.16], [0.17, 0.], [0.20, 0.], [0.24, 0.03], [0.24, 0.16], [0.20, 0.19]]);
    m.of_stuff(Trim).turned(&Fr::face(add(b, [0.05, 1.50, -0.44]), OUT, UP).go([0., 0., -0.24]), &[[0.27, 0.], [0.30, 0.03], [0.30, 0.13], [0.28, 0.14], [0.28, 0.32], [0.30, 0.33], [0.30, 0.43], [0.27, 0.46]]);
    m.on("gun_*").hose(&[add(b, [-0.10, 1.36, -0.66]), add(b, [-0.12, 0.96, -0.72]), add(b, [-0.06, 0.50, -0.52]), add(b, [0., 0.28, -0.22])], 0.062);
    m.on("barrel_*").of_stuff(Steel);
    m.drum(&f, 0.055, 1.30, 0.01);
    for i in 0..6 {
        let (s, c) = (i as f32 / 6. * std::f32::consts::TAU).sin_cos();
        m.turned(&f.go([c * 0.125, s * 0.125, 0.04]), &[[0.046, 0.], [0.046, 0.46], [0.040, 0.48], [0.040, 1.58], [0.048, 1.59], [0.048, 1.70], [0.044, 1.71], [0.024, 1.71], [0.024, 1.60]]);
    }
    for z in [0.10f32, 0.66, 1.18] { m.of_stuff(Frame).drum(&f.go([0., 0., z]), 0.190, 0.07, 0.014) }
    m.of_stuff(Trim).pipe(&f.go([0., 0., 1.46]), 0.196, 0.165, 0.10, 0.012);
}

/// One long barrel in a sleeve, with a brake at its mouth.
fn cannon(m: &mut Works) {
    let b = m.of("barrel_*");
    let f = Fr::face(b, AHEAD, UP);
    m.on("gun_*").of_stuff(Frame).turned(&f.go([0., 0., -0.10]), &[[0.17, -0.26], [0.17, 0.], [0.20, 0.], [0.25, 0.04], [0.25, 0.34], [0.21, 0.38]]);
    m.of_stuff(Armor).lined(&Fr::face(add(b, [0., 1.30, -0.40]), AHEAD, UP), &[(0., sect(0.20, 0.16, 0.14, 0.05, 2)), (0.08, sect(0.24, 0.19, 0.17, 0.06, 2)), (0.62, sect(0.24, 0.19, 0.17, 0.06, 2)), (0.72, sect(0.18, 0.14, 0.13, 0.05, 2))], 0.022, &[0.24, 0.46], 0.02);
    // Its recoil is taken by two of these.
    for x in [-0.17f32, 0.17] { m.of_stuff(Steel).turned(&f.go([x, 0.17, -0.30]), &[[0.050, 0.], [0.056, 0.01], [0.056, 0.62], [0.050, 0.63], [0.030, 0.63], [0.030, 0.84], [0.044, 0.85], [0.044, 0.92], [0.034, 0.94]]) }
    m.on("barrel_*").of_stuff(Frame).turned(&f.go([0., 0., 0.]), &[[0.150, 0.], [0.170, 0.02], [0.170, 0.62], [0.150, 0.66], [0.128, 0.68]]);
    m.of_stuff(Trim).turned(&f, &[[0.171, 0.20], [0.182, 0.21], [0.182, 0.42], [0.171, 0.43]]);
    m.of_stuff(Steel).turned(&f, &[[0.110, 0.40], [0.110, 1.50], [0.098, 1.54], [0.098, 1.62]]);
    m.of_stuff(Frame).turned(&f, &[[0.120, 1.56], [0.150, 1.58], [0.150, 1.66], [0.122, 1.68], [0.122, 1.73], [0.150, 1.75], [0.150, 1.83], [0.122, 1.85], [0.122, 1.90], [0.150, 1.92], [0.150, 2.02], [0.138, 2.04], [0.074, 2.04], [0.074, 1.80]]);
}

/// Rockets on the shoulder, in tubes behind a lid.
fn pod(m: &mut Works) {
    let (p, h) = (m.of("pod_*"), m.of("hatch_*"));
    m.on("torso").of_stuff(Frame).block(&Fr::at([p[0] - 0.06, p[1], 6.64]), [0.40, 0.56, 0.26], 0.05);
    m.on("pod_*").of_stuff(Frame).hub(&Fr::face([p[0], p[1], p[2] + 0.10], OUT, UP), 0.17, 0.74);
    let f = Fr::face([p[0], 1.10, 7.16], AHEAD, UP);
    let k = |w, t, b, c| sect(w, t, b, c, 2);
    m.of_stuff(Frame).shell(&f, &[(0., k(0.27, 0.22, 0.22, 0.08)), (0.10, k(0.34, 0.29, 0.29, 0.10)), (1.12, k(0.34, 0.29, 0.29, 0.07))], 0.024);
    let sh = vec![(0.14, k(0.38, 0.33, 0.33, 0.12)), (0.24, k(0.41, 0.36, 0.36, 0.13)), (1.02, k(0.41, 0.36, 0.36, 0.11)), (1.18, k(0.39, 0.34, 0.34, 0.09))];
    m.of_stuff(Armor).lined(&f, &sh, 0.026, &[0.46, 0.86], 0.024);
    if m.small() {
        // Sheets on its roof and its flank, a hatch to load it by, and a grille behind.
        let c = m.of_stuff(Armor).clad(&f, &sh, (0.28, 0.80), (52., 128.), 0.030, 0.010);
        m.hatch(&c, 0.30, 0.26);
        let c = m.of_stuff(Armor).clad(&f, &sh, (0.92, 1.12), (46., 134.), 0.026, 0.009);
        m.bolts(&c, &[[-0.24, 0.], [0.24, 0.]], 0.022);
        m.of_stuff(Frame).clad(&f, &sh, (0.28, 1.06), (228., 312.), 0.026, 0.009);
        m.of_stuff(Frame).louvres(&Fr::face(f.p([0., 0., 0.004]), f.v([0., 0., -1.]), UP), 0.30, 0.24, 4, 0.045);
    }
    let o = f.side([1., 0., 0.], [0.412, 0., 0.66]);
    let o = Fr { x: mul(o.y, -1.), y: o.x, ..o };
    m.of_stuff(Trim).panel(&o, &corners(0.32, 0.36, [0.05, 0.05, 0.05, 0.05]), 0.045, 0.015, 0.04, -0.01);
    m.stripes(&o.go([0., 0., 0.036]), 0.20, 0.12, 3);
    // Three by three: a lip, the dark, and a nose in it.
    for i in 0..9 {
        let (x, y) = ((i % 3) as f32 - 1., (i / 3) as f32 - 1.);
        let t = f.go([x * 0.195, y * 0.180, 1.115]);
        m.of_stuff(Steel).turned(&t, &[[0.084, 0.], [0.084, 0.044], [0.078, 0.052], [0.070, 0.050], [0.068, 0.008]]);
        m.of_stuff(Dark).turned(&t, &[[0.066, 0.006], [0.066, 0.010]]);
        m.of_stuff(Mark).turned(&t, &[[0.046, 0.009], [0.043, 0.024], [0.032, 0.040], [0.016, 0.051], [0., 0.054]]);
    }
    m.on("hatch_*").of_stuff(Armor);
    let g = Fr::face([h[0], h[1] - 0.005, 7.16], AHEAD, UP);
    m.panel(&g.go([0., 0., 0.066]), &cut(0.70, 0.62, 0.08), 0.055, 0.018, 0.06, 0.008);
    m.of_stuff(Trim).panel(&g.go([0., 0., 0.12]), &cut(0.36, 0.26, 0.05), 0.022, 0.008, 0.035, -0.006);
    m.of_stuff(Steel).drum(&Fr::face([h[0] - 0.26, h[1] - 0.05, h[2] + 0.005], OUT, UP), 0.034, 0.52, 0.006);
}
