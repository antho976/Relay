//! A machine of a person's build: Unreal's mannequin bones, so every clip made for a person goes on it.

use super::kit::*;
use super::kit::Stuff::*;
use relay_mesh::math::{add, mul, sub, unit, V3};

const AHEAD: V3 = [0., -1., 0.];
const UP: V3 = [0., 0., 1.];
const OUT: V3 = [1., 0., 0.];

pub fn build(m: &mut Works, number: &str) {
    let b = crate::rig::skeleton::Build { height: 1.8, legs: 1.03, arms: 1.04, width: 1.16, head: 0.92, neck: 0.8, length: 1., fingers: true, tail: 0 };
    for (name, parent, at) in crate::rig::skeleton::template("biped", &b).expect("a template") { m.bone(&name, parent.as_deref().unwrap_or(""), at) }
    hips(m);
    waist(m);
    chest(m, number);
    head(m);
    m.both(|m| { arm(m, number); hand(m); leg(m, number); foot(m) });
}

/// A stack of ribs, round as `o` is, from the one height to the other.
fn bellows(m: &mut Works, fr: &Fr, o: impl Fn(f32) -> Vec<P2>, long: f32, ribs: usize) {
    let mut s = Vec::new();
    let ribs = if m.fine < 0.6 { ribs.div_ceil(2) } else { ribs };
    for i in 0..ribs {
        for (k, d) in [(0.08, 0.12), (0.3, 0.), (0.6, 0.), (0.84, 0.12)] {
            let t = (i as f32 + k) / ribs as f32;
            let p = o(t);
            let r = p.iter().fold(0f32, |a, p| a.max(p[0].hypot(p[1])));
            s.push((t * long, inset(&p, d * r)));
        }
    }
    m.of_stuff(Rubber).shell(fr, &s, 0.001);
}

fn hips(m: &mut Works) {
    let p = m.of("pelvis");
    m.on("pelvis").of_stuff(Frame);
    m.block(&Fr::at(add(p, [0., 0.005, -0.01])), [0.19, 0.13, 0.10], 0.022);
    m.block(&Fr::at(add(p, [0., 0.004, -0.065])), [0.09, 0.10, 0.05], 0.018);
    // What shields the front, the back and the sides.
    let front = Fr::face(add(p, [0., -0.064, -0.012]), unit([0., -1., -0.12]), UP);
    m.of_stuff(Armor).panel(&front, &[[-0.028, -0.085], [0.028, -0.085], [0.062, -0.012], [0.070, 0.046], [-0.070, 0.046], [-0.062, -0.012]], 0.020, 0.005, 0.014, 0.002);
    m.of_stuff(Steel).drum(&front.go([0., 0.012, 0.018]), 0.013, 0.008, 0.002);
    m.bolts(&front.go([0., 0., 0.020]), &[[-0.052, 0.034], [0.052, 0.034]], 0.0042);
    let back = Fr::face(add(p, [0., 0.066, 0.0]), unit([0., 1., 0.05]), UP);
    m.of_stuff(Armor).panel(&back, &cut(0.15, 0.11, 0.028), 0.020, 0.005, 0.014, -0.002);
    m.of_stuff(Frame).louvres(&back.go([0., 0., 0.016]), 0.085, 0.052, 4, 0.012);
    m.of_stuff(Frame).steps(&Fr::at(add(p, [0., 0.004, 0.030])), &sect(0.105, 0.075, 0.075, 0.04, 3), &[[0.006, 0.], [0., 0.006], [0., 0.026], [0.006, 0.032]]);
    m.both(|m| {
        m.on("pelvis");
        let f = Fr::face(add(p, [0.098, 0.002, 0.028]), unit([0.9, 0., 0.42]), UP);
        m.of_stuff(Armor).panel(&f, &corners(0.13, 0.082, [0.03, 0.02, 0.02, 0.03]), 0.018, 0.005, 0.012, 0.002);
        m.bolts(&f.go([0., 0., 0.018]), &[[-0.050, 0.026], [0.050, 0.026]], 0.004);
    });
}

fn waist(m: &mut Works) {
    let at: Vec<V3> = ["spine_01", "spine_02", "spine_03", "spine_04"].iter().map(|b| m.of(b)).collect();
    for i in 0..3 {
        let name = ["spine_01", "spine_02", "spine_03"][i];
        let (a, z) = (at[i], at[i + 1][2] - at[i][2]);
        let low = Fr::face([0., a[1] + 0.004, a[2] - z * 0.42], UP, AHEAD);
        m.on(name);
        let w = [0.088, 0.082, 0.090][i];
        bellows(m, &low, |_| sect(w, 0.068, 0.062, 0.05, 3), z * 1.12, 3);
        // A link of its back, and a plate before.
        m.of_stuff(Frame).block(&Fr::at([0., a[1] + 0.074, a[2]]), [0.052, 0.034, z * 0.66], 0.008);
        m.of_stuff(Steel).drum(&Fr::face([-0.034, a[1] + 0.078, a[2]], OUT, UP), 0.010, 0.068, 0.002);
        let f = Fr::face([0., a[1] - 0.062, a[2] + 0.002], unit([0., -1., 0.03]), UP);
        m.of_stuff(if i == 1 { Trim } else { Armor }).plate(&f, &corners(0.105 - 0.006 * i as f32, z * 0.74, [0.014, 0.010, 0.010, 0.014]), 0.016, 0.005);
    }
    m.both(|m| {
        let (p, c) = (m.of("pelvis"), m.of("spine_04"));
        m.ram("piston_waist_*", ("pelvis", add(p, [0.088, 0.050, 0.052])), ("spine_04", add(c, [0.108, 0.048, -0.004])), 0.0105);
        m.on("spine_02").hose(&[add(p, [0.072, -0.052, 0.045]), add(p, [0.100, -0.058, 0.10]), add(c, [0.104, -0.055, -0.07]), add(c, [0.088, -0.062, 0.0])], 0.0085);
    });
}

fn chest(m: &mut Works, number: &str) {
    let c = m.of("spine_05");
    let z0 = m.of("spine_04")[2] - 0.028;
    m.on("spine_04").of_stuff(Frame);
    m.steps(&Fr::face([0., 0.012, z0], UP, AHEAD), &sect(0.112, 0.078, 0.078, 0.045, 3), &[[0.010, 0.], [0., 0.010], [0., 0.040], [0.010, 0.050]]);
    m.on("spine_05");
    // The frame everything is hung on.
    let up = Fr::face([0., 0.010, z0 + 0.030], UP, AHEAD);
    let s = |w, f, b, c| sect(w, f, b, c, 3);
    m.of_stuff(Frame).shell(&up, &[(0., s(0.108, 0.072, 0.080, 0.04)), (0.05, s(0.142, 0.098, 0.098, 0.05)), (0.11, s(0.165, 0.112, 0.104, 0.05)), (0.165, s(0.150, 0.092, 0.096, 0.05)), (0.205, s(0.085, 0.060, 0.070, 0.04))], 0.006);
    // The middle of it: a housing with the light of its core, and what it breathes through.
    let mid = Fr::face([0., -0.104, c[2] + 0.002], unit([0., -1., 0.06]), UP);
    m.of_stuff(Trim).panel(&mid, &[[-0.022, -0.050], [0.022, -0.050], [0.036, -0.022], [0.036, 0.030], [0.022, 0.056], [-0.022, 0.056], [-0.036, 0.030], [-0.036, -0.022]], 0.024, 0.005, 0.009, -0.004);
    m.lens(&mid.go([0., 0.004, 0.020]), 0.0165, 0.012);
    let low = Fr::face([0., -0.072, c[2] - 0.080], unit([0., -1., -0.42]), UP);
    m.of_stuff(Frame).louvres(&low, 0.125, 0.046, 4, 0.018);
    // Leads from under the collar to the breast.
    for x in [-1f32, 1.] { m.cable(&[[x * 0.050, -0.046, c[2] + 0.100], [x * 0.072, -0.078, c[2] + 0.092], [x * 0.076, -0.104, c[2] + 0.068], [x * 0.070, -0.106, c[2] + 0.040]], 0.0052) }
    let collar = Fr::face([0., 0.006, c[2] + 0.088], UP, AHEAD);
    m.of_stuff(Trim).pipe(&collar, 0.066, 0.050, 0.022, 0.004);
    m.both(|m| {
        m.on("spine_05");
        // Breast: a large plate that turns round the side, a smaller one let into it.
        let f = Fr::face([0.086, -0.094, c[2] + 0.010], unit([0.42, -1., 0.10]), UP);
        m.of_stuff(Armor).panel(&f, &[[-0.050, -0.052], [0.040, -0.066], [0.074, -0.030], [0.080, 0.022], [0.058, 0.060], [-0.026, 0.066], [-0.050, 0.044]], 0.026, 0.0065, 0.013, 0.002);
        m.of_stuff(Trim).plate(&f.go([0.020, -0.030, 0.026]), &corners(0.056, 0.016, [0.006, 0.006, 0.006, 0.006]), 0.005, 0.0015);
        m.bolts(&f.go([0., 0., 0.026]), &[[-0.040, 0.044], [0.050, 0.050], [0.068, -0.018], [-0.040, -0.044]], 0.0042);
        if m.right() { m.letters(&f.go([0.014, 0.022, 0.028]), number, 0.030) } else { m.slots(&f.go([0.016, 0.026, 0.0282]), 0.044, 0.020, 5) }
        m.seams(&f.go([0., 0., 0.0282]), &[&[[-0.036, -0.012], [0.026, -0.012], [0.036, -0.002], [0.066, -0.002]]], 0.0020);
        m.print(&f.go([0.040, -0.052, 0.0282]), "S2", 0.0070);
        // Over the shoulder.
        let t = Fr::face([0.092, 0.006, c[2] + 0.092], unit([0.50, -0.10, 1.]), AHEAD);
        m.of_stuff(Armor).panel(&t, &corners(0.098, 0.140, [0.024, 0.024, 0.018, 0.018]), 0.020, 0.005, 0.012, 0.0015);
        m.hatch(&t.go([0.004, -0.020, 0.0215]), 0.044, 0.050);
        m.slots(&t.go([0.004, 0.038, 0.0217]), 0.046, 0.018, 5);
        // Ribs, and a duct under the arm.
        let r = Fr::face([0.146, 0.006, c[2] - 0.050], unit([1., 0., -0.32]), UP);
        m.of_stuff(Armor).panel(&r, &corners(0.130, 0.070, [0.026, 0.012, 0.012, 0.026]), 0.016, 0.004, 0.011, -0.002);
        m.of_stuff(Frame).louvres(&r.go([0., -0.002, 0.012]), 0.070, 0.036, 3, 0.010);
        // Back: a pack in two halves, its outlets above.
        let k = Fr::face([0.062, 0.100, c[2] + 0.006], unit([0.16, 1., 0.04]), UP);
        m.of_stuff(Armor).panel(&k, &corners(0.098, 0.168, [0.026, 0.020, 0.026, 0.010]), 0.056, 0.008, 0.014, -0.003);
        m.of_stuff(Frame).louvres(&k.go([0., -0.024, 0.050]), 0.060, 0.078, 6, 0.016);
        m.of_stuff(Trim).plate(&k.go([0., 0.048, 0.054]), &cut(0.058, 0.024, 0.006), 0.006, 0.002);
        m.bolts(&k.go([0., 0.048, 0.060]), &[[-0.021, 0.], [0.021, 0.]], 0.0036);
        m.seams(&k.go([0., 0., 0.0532]), &[&[[-0.034, 0.030], [0.034, 0.030]]], 0.0020);
        m.bolts(&k.go([0., 0., 0.056]), &[[-0.040, -0.074], [0.032, -0.074], [-0.040, 0.074], [0.032, 0.074]], 0.0036);
        let e = Fr::face([0.066, 0.140, c[2] + 0.078], unit([0.10, 0.30, 1.]), AHEAD);
        m.of_stuff(Steel).turned(&e, &[[0.017, -0.02], [0.019, 0.], [0.019, 0.006], [0.0165, 0.008], [0.0165, 0.034], [0.019, 0.036], [0.019, 0.044], [0.0145, 0.044], [0.0145, 0.02]]);
    });
    m.on("spine_05").of_stuff(Frame).block(&Fr::at([0., 0.128, c[2] - 0.004]), [0.030, 0.050, 0.150], 0.008);
    m.of_stuff(Steel).cable(&[[-0.012, 0.158, c[2] + 0.06], [-0.012, 0.166, c[2]], [-0.012, 0.150, c[2] - 0.08]], 0.005);
    m.cable(&[[0.012, 0.158, c[2] + 0.06], [0.012, 0.166, c[2]], [0.012, 0.150, c[2] - 0.08]], 0.005);
}

fn head(m: &mut Works) {
    let (n, n2, h) = (m.of("neck_01"), m.of("neck_02"), m.of("head"));
    m.on("neck_01");
    bellows(m, &Fr::face(sub(n, [0., 0., 0.018]), sub(n2, n), AHEAD), |_| ring(0.043, 16), n2[2] - n[2] + 0.020, 3);
    m.on("neck_02");
    bellows(m, &Fr::face(n2, sub(h, n2), AHEAD), |_| ring(0.040, 16), h[2] - n2[2] + 0.012, 2);
    m.on("head");
    let f = Fr::face([0., h[1] + 0.004, h[2] - 0.004], UP, AHEAD);
    let s = |w, f, b, c| sect(w, f, b, c, 6);
    // The skull under its plates.
    m.of_stuff(Frame).shell(&f, &[(0., s(0.040, 0.050, 0.046, 0.03)), (0.03, s(0.054, 0.076, 0.066, 0.035)), (0.09, s(0.066, 0.086, 0.084, 0.04)), (0.16, s(0.062, 0.076, 0.084, 0.04)), (0.20, s(0.036, 0.040, 0.056, 0.03))], 0.004);
    // Cap, over brow and back.
    let round = m.rounder(&[(0.128, s(0.075, 0.106, 0.094, 0.040)), (0.150, s(0.075, 0.104, 0.096, 0.042)), (0.178, s(0.068, 0.088, 0.090, 0.042)), (0.203, s(0.050, 0.058, 0.070, 0.036)), (0.216, s(0.026, 0.026, 0.040, 0.02))]);
    m.of_stuff(Armor).lined(&f, &round, 0.004, &[0.164], 0.0035);
    // The band it sees through, and the light in it.
    m.of_stuff(Lens).shell(&f, &[(0.082, s(0.068, 0.092, 0.020, 0.036)), (0.105, s(0.070, 0.098, 0.020, 0.036)), (0.130, s(0.070, 0.099, 0.020, 0.036))], 0.002);
    m.of_stuff(Glow).shell(&f, &[(0.102, s(0.0705, 0.0990, 0.0, 0.0365)), (0.110, s(0.0708, 0.0995, 0.0, 0.0365))], 0.0008);
    // Jaw and cheeks.
    let round = m.rounder(&[(0.006, s(0.036, 0.070, 0.010, 0.022)), (0.030, s(0.052, 0.092, 0.010, 0.028)), (0.066, s(0.063, 0.100, 0.012, 0.034)), (0.080, s(0.066, 0.098, 0.014, 0.036))]);
    m.of_stuff(Armor).shell(&f, &round, 0.004);
    let chin = Fr::face([0., f.o[1] - 0.094, h[2] + 0.036], unit([0., -1., -0.22]), UP);
    m.of_stuff(Frame).louvres(&chin, 0.044, 0.036, 3, 0.011);
    // The back of it.
    let back = Fr::face([0., f.o[1] + 0.080, h[2] + 0.080], unit([0., 1., 0.]), UP);
    m.of_stuff(Trim).panel(&back, &cut(0.080, 0.090, 0.022), 0.018, 0.004, 0.010, -0.002);
    let brow = Fr::face([0., f.o[1] - 0.084, h[2] + 0.168], unit([0., -1., 0.72]), UP);
    m.of_stuff(Trim).plate(&brow, &corners(0.030, 0.050, [0.006, 0.008, 0.008, 0.006]), 0.008, 0.002);
    m.both(|m| {
        m.on("head");
        let e = Fr::face([0.062, f.o[1] + 0.012, h[2] + 0.092], OUT, UP);
        m.of_stuff(Frame).turned(&e, &[[0.034, 0.], [0.034, 0.014], [0.030, 0.018], [0.026, 0.018], [0.024, 0.014], [0.018, 0.014]]);
        m.of_stuff(Steel).turned(&e, &[[0.014, 0.010], [0.014, 0.020], [0.011, 0.023]]);
        m.of_stuff(Trim).block(&e.go([-0.022, 0.030, 0.010]).turn(2, 18.), [0.016, 0.052, 0.012], 0.003);
        // Round its cap: a rail with a screw at either end, and a sensor at the temple of one side.
        let q = Fr::face([0.071, f.o[1] + 0.006, h[2] + 0.152], unit([1., 0., 0.12]), UP);
        m.of_stuff(Frame).plate(&q, &corners(0.090, 0.018, [0.004, 0.006, 0.006, 0.004]), 0.007, 0.002);
        m.bolts(&q.go([0., 0., 0.007]), &[[-0.036, 0.], [0.036, 0.]], 0.0030);
        m.slots(&q.go([0., 0., 0.0072]), 0.044, 0.007, 6);
        let u = Fr::face([0.0600, f.o[1] - 0.058, h[2] + 0.042], unit([0.72, -1., -0.1]), UP);
        m.of_stuff(Frame).turned(&u, &[[0.0125, -0.006], [0.0125, 0.005], [0.0110, 0.0065], [0.0085, 0.0065], [0.0080, 0.003]]);
        m.of_stuff(Dark).turned(&u, &[[0.0082, 0.002], [0.0082, 0.0042], [0., 0.0042]]);
        let long = if m.right() { 0.100 } else { 0.042 };
        let a = e.go([-0.028, 0.050, 0.010]);
        m.of_stuff(Steel).tube(&[a.o, a.p([-0.010, long, 0.])], |t| 0.0028 - 0.0012 * t, 6);
        m.hose(&[[0.034, f.o[1] + 0.074, h[2] + 0.050], [0.044, f.o[1] + 0.100, h[2] - 0.020], [0.050, 0.094, n[2] + 0.012]], 0.0062);
    });
}

fn arm(m: &mut Works, number: &str) {
    let (c, s, e, w) = (m.of("clavicle_*"), m.of("upperarm_*"), m.of("lowerarm_*"), m.of("hand_*"));
    m.on("clavicle_*").of_stuff(Frame);
    m.tube(&[add(c, [0.05, 0.01, -0.01]), sub(s, [0.02, 0., 0.])], |_| 0.036, 12);
    m.hub(&Fr::face(s, AHEAD, UP), 0.050, 0.112);
    let f = Fr::along(s, e, AHEAD);
    let l = relay_mesh::math::len(sub(e, s));
    m.on("upperarm_*").of_stuff(Frame);
    m.shell(&f, &[(-0.030, sect(0.030, 0.034, 0.034, 0.012, 2)), (l * 0.3, sect(0.032, 0.034, 0.034, 0.012, 2)), (l * 0.90, sect(0.026, 0.028, 0.028, 0.010, 2))], 0.005);
    // The shoulder's guard, in two that lap.
    let g = |x: f32, w: f32, d: f32, c: f32| -> Vec<P2> { sect(w, d, d, c, 5).into_iter().map(|p| [p[0] + x, p[1]]).collect() };
    let round = m.rounder(&[(-0.066, g(0.018, 0.036, 0.046, 0.024)), (-0.040, g(0.018, 0.058, 0.070, 0.030)), (0.010, g(0.018, 0.062, 0.076, 0.030)), (0.072, g(0.014, 0.054, 0.066, 0.026))]);
    m.of_stuff(Armor).lined(&f, &round, 0.005, &[0.034], 0.004);
    let top = f.side([1., 0., 0.], [0.077, 0., -0.008]);
    m.of_stuff(Trim).panel(&top, &[[-0.044, -0.040], [0.044, -0.040], [0.044, 0.020], [0.024, 0.044], [-0.024, 0.044], [-0.044, 0.020]], 0.010, 0.003, 0.008, -0.002);
    m.bolts(&top.go([0., 0., 0.010]), &[[-0.035, -0.032], [0.035, -0.032]], 0.0036);
    if !m.right() { m.letters(&top.go([0., 0., 0.008]).turn(2, 180.), number, 0.034) }
    let sh = vec![(0.094, sect(0.044, 0.046, 0.042, 0.016, 3)), (l * 0.6, sect(0.046, 0.048, 0.044, 0.016, 3)), (l * 0.80, sect(0.037, 0.039, 0.036, 0.014, 3))];
    m.of_stuff(Armor).lined(&f, &sh, 0.004, &[l * 0.70], 0.0035);
    if m.small() {
        let c = m.of_stuff(Armor).clad(&f, &sh, (0.104, l * 0.68), (-38., 62.), 0.007, 0.0022);
        m.slots(&c.go([0., -0.004, 0.0004]), 0.030, 0.022, 4);
        m.of_stuff(Trim).clad(&f, &sh, (0.112, l * 0.72), (76., 150.), 0.005, 0.0018);
    }
    // Elbow.
    m.on("lowerarm_*");
    let g = Fr::along(e, w, AHEAD);
    let k = relay_mesh::math::len(sub(w, e));
    m.of_stuff(Frame).hub(&f.go([0., 0., l]).side([1., 0., 0.], [0., 0., 0.]), 0.034, 0.084);
    m.of_stuff(Frame).shell(&g, &[(0.010, sect(0.024, 0.028, 0.028, 0.010, 2)), (k * 0.5, sect(0.030, 0.032, 0.032, 0.012, 2)), (k * 0.96, sect(0.021, 0.024, 0.024, 0.010, 2))], 0.004);
    let sh = vec![(0.042, sect(0.040, 0.036, 0.040, 0.014, 3)), (0.085, sect(0.050, 0.046, 0.050, 0.018, 3)), (k * 0.62, sect(0.047, 0.044, 0.046, 0.017, 3)), (k * 0.88, sect(0.034, 0.034, 0.034, 0.013, 3))];
    m.of_stuff(Armor).lined(&g, &sh, 0.005, &[k * 0.74], 0.0035);
    if m.small() {
        m.of_stuff(Armor).clad(&g, &sh, (0.060, k * 0.60), (66., 168.), 0.007, 0.0022);
        let c = m.of_stuff(Armor).clad(&g, &sh, (k * 0.62, k * 0.84), (58., 176.), 0.005, 0.002);
        m.bolts(&c, &[[-0.014, 0.], [0.014, 0.]], 0.0032);
        m.of_stuff(Frame).clad(&g, &sh, (0.075, k * 0.66), (196., 300.), 0.004, 0.0015);
    }
    let o = g.side([1., 0., 0.], [0.049, 0., k * 0.48]);
    m.of_stuff(Trim).panel(&o, &corners(0.050, 0.100, [0.012, 0.016, 0.016, 0.012]), 0.012, 0.003, 0.008, -0.002);
    m.of_stuff(Glow).plate(&o.go([0., 0.0, 0.009]), &cut(0.006, 0.052, 0.002), 0.002, 0.0006);
    m.bolts(&o.go([0., 0., 0.012]), &[[-0.016, -0.036], [0.016, -0.036], [-0.013, 0.038], [0.013, 0.038]], 0.0030);
    m.of_stuff(Steel).pipe(&g.go([0., 0., k * 0.90]), 0.030, 0.018, 0.014, 0.003);
    m.ram("piston_elbow_*", ("upperarm_*", f.p([0., -0.050, l * 0.52])), ("lowerarm_*", g.p([0., -0.046, 0.052])), 0.0105);
    m.on("lowerarm_*").hose(&[f.p([0.028, 0.040, l * 0.66]), f.p([0.050, 0.044, l * 0.94]), g.p([0.052, 0.040, 0.030]), g.p([0.034, 0.038, k * 0.34])], 0.0068);
}

fn hand(m: &mut Works) {
    let (h, k) = (m.of("hand_*"), m.of("middle_01_*"));
    let f = Fr::along(h, k, AHEAD);
    let l = relay_mesh::math::len(sub(k, h));
    m.on("hand_*").of_stuff(Frame);
    m.drum(&f.go([0., 0., -0.012]), 0.021, 0.022, 0.003);
    m.shell(&f, &[(0.004, sect(0.014, 0.026, 0.026, 0.008, 2)), (l * 0.4, sect(0.016, 0.042, 0.042, 0.010, 2)), (l * 0.98, sect(0.013, 0.044, 0.044, 0.008, 2))], 0.003);
    m.of_stuff(Armor).panel(&f.side([1., 0., 0.], [0.014, 0., l * 0.54]), &corners(0.066, l * 0.78, [0.008, 0.016, 0.016, 0.008]), 0.009, 0.003, 0.008, 0.001);
    m.of_stuff(Rubber).plate(&f.side([-1., 0., 0.], [-0.014, 0., l * 0.56]), &cut(0.062, l * 0.66, 0.012), 0.006, 0.002);
    for d in ["thumb", "index", "middle", "ring", "pinky"] {
        let at: Vec<V3> = (1..=3).map(|i| m.of(&format!("{d}_{i:02}_*"))).collect();
        let tip = add(at[2], mul(unit(sub(at[2], at[1])), 0.024));
        let r = match d { "thumb" => 0.0112, "pinky" => 0.0088, _ => 0.0100 };
        for i in 0..3 {
            let (a, b) = (at[i], if i < 2 { at[i + 1] } else { tip });
            let g = Fr::along(a, b, AHEAD);
            let l = relay_mesh::math::len(sub(b, a));
            m.on(&format!("{d}_{:02}_*", i + 1));
            let r = r * (1. - 0.07 * i as f32);
            let n = if m.small() { 10 } else { 6 };
            m.of_stuff(Steel).turned_by(&g.side([0., 1., 0.], [0., -r * 0.98, 0.]), &[[r * 0.72, 0.], [r * 0.80, r * 0.1], [r * 0.80, r * 1.86], [r * 0.72, r * 1.96]], n);
            let s = |k: f32| sect(r * k, r * k * 0.94, r * k * 0.94, r * 0.34, 1);
            m.of_stuff(if i == 2 { Rubber } else { Frame }).shell(&g, &[(r * 0.45, s(0.74)), (l * 0.42, s(0.92)), (l * if i == 2 { 0.7 } else { 0.86 }, s(0.86)), (l * if i == 2 { 1.12 } else { 0.97 }, s(if i == 2 { 0.5 } else { 0.74 }))], r * 0.10);
            if i < 2 { m.of_stuff(Armor).plate(&g.side([1., 0., 0.], [r * 0.80, 0., l * 0.50]), &cut(r * 1.35, l * 0.62, r * 0.3), r * 0.34, r * 0.14) }
        }
    }
}

fn leg(m: &mut Works, number: &str) {
    let (h, k, a) = (m.of("thigh_*"), m.of("calf_*"), m.of("foot_*"));
    let f = Fr::along(h, k, AHEAD);
    let l = relay_mesh::math::len(sub(k, h));
    m.on("thigh_*").of_stuff(Frame);
    m.hub(&Fr::face(add(h, [0.014, 0., 0.]), OUT, UP), 0.056, 0.086);
    m.shell(&f, &[(0.0, sect(0.036, 0.038, 0.038, 0.014, 2)), (l * 0.5, sect(0.040, 0.042, 0.042, 0.016, 2)), (l * 0.93, sect(0.030, 0.034, 0.034, 0.012, 2))], 0.006);
    let sh = vec![(0.072, sect(0.056, 0.058, 0.044, 0.022, 3)), (0.115, sect(0.071, 0.078, 0.056, 0.028, 3)), (l * 0.52, sect(0.068, 0.076, 0.054, 0.027, 3)), (l * 0.80, sect(0.052, 0.058, 0.042, 0.021, 3))];
    m.of_stuff(Armor).lined(&f, &sh, 0.006, &[0.140, l * 0.66], 0.004);
    if m.small() {
        // Laid over its front in two, and round its back.
        let c = m.of_stuff(Armor).clad(&f, &sh, (0.096, l * 0.50), (52., 148.), 0.009, 0.003);
        m.print(&c.go([-0.004, -0.050, 0.0004]).turn(2, 180.), "R-19", 0.009);
        m.bolts(&c, &[[-0.034, 0.052], [0.030, 0.052]], 0.0040);
        let c = m.of_stuff(Armor).clad(&f, &sh, (l * 0.525, l * 0.76), (58., 142.), 0.007, 0.0025);
        m.slots(&c.go([0., -0.006, 0.0004]), 0.044, 0.026, 5);
        m.of_stuff(Trim).clad(&f, &sh, (0.130, l * 0.60), (166., 206.), 0.006, 0.002);
        m.of_stuff(Frame).clad(&f, &sh, (0.110, l * 0.70), (226., 314.), 0.005, 0.002);
    }
    let o = f.side([1., 0., 0.], [0.069, 0.006, l * 0.42]);
    m.of_stuff(Trim).panel(&o, &corners(0.066, 0.150, [0.018, 0.022, 0.022, 0.018]), 0.012, 0.0035, 0.010, -0.002);
    m.bolts(&o.go([0., 0., 0.012]), &[[-0.024, -0.050], [0.024, -0.050], [-0.022, 0.054], [0.022, 0.054]], 0.0040);
    if m.right() { m.stripes(&o.go([0., 0., 0.010]), 0.036, 0.020, 4) } else { m.letters(&o.go([0., 0., 0.010]).turn(2, 180.), number, 0.028) }
    // Knee.
    m.on("calf_*");
    let g = Fr::along(k, a, AHEAD);
    let n = relay_mesh::math::len(sub(a, k));
    m.of_stuff(Frame).hub(&Fr::face(k, OUT, UP), 0.043, 0.106);
    m.of_stuff(Frame).shell(&g, &[(0.010, sect(0.030, 0.034, 0.034, 0.012, 2)), (n * 0.35, sect(0.036, 0.036, 0.044, 0.014, 2)), (n * 0.93, sect(0.024, 0.028, 0.028, 0.010, 2))], 0.005);
    let cap = g.side([0., 1., 0.], [0., 0.046, 0.004]);
    m.of_stuff(Armor).panel(&cap, &[[-0.030, 0.058], [-0.044, 0.018], [-0.040, -0.036], [-0.020, -0.056], [0.020, -0.056], [0.040, -0.036], [0.044, 0.018], [0.030, 0.058]].map(|[x, y]: P2| [-x, y]), 0.020, 0.007, 0.012, 0.003);
    m.bolts(&cap.go([0., 0., 0.022]), &[[0., -0.044], [0.032, 0.012], [-0.032, 0.012]], 0.0038);
    m.seams(&cap.go([0., 0., 0.0222]), &[&[[-0.024, -0.012], [-0.012, -0.020], [0.012, -0.020], [0.024, -0.012]]], 0.0022);
    let sh = vec![(0.070, sect(0.046, 0.044, 0.056, 0.020, 3)), (0.120, sect(0.057, 0.050, 0.076, 0.026, 3)), (n * 0.46, sect(0.056, 0.048, 0.074, 0.026, 3)), (n * 0.76, sect(0.041, 0.042, 0.046, 0.018, 3)), (n * 0.86, sect(0.037, 0.040, 0.040, 0.016, 3))];
    m.of_stuff(Armor).lined(&g, &sh, 0.006, &[n * 0.60], 0.004);
    if m.small() {
        // Calves: a plate to either side of the back, with a line of light between them.
        m.of_stuff(Armor).clad(&g, &sh, (0.092, n * 0.60), (196., 262.), 0.008, 0.0028);
        m.of_stuff(Armor).clad(&g, &sh, (0.092, n * 0.60), (278., 344.), 0.008, 0.0028);
        m.of_stuff(Glow).clad(&g, &sh, (0.120, n * 0.40), (267., 273.), 0.002, 0.0006);
        let c = m.of_stuff(Trim).clad(&g, &sh, (n * 0.63, n * 0.735), (150., 390.), 0.004, 0.0015);
        m.bolts(&c, &[[-0.018, 0.], [0.018, 0.]], 0.0034);
    }
    let shin = g.side([0., 1., 0.], [0., 0.045, n * 0.50]);
    m.of_stuff(Trim).panel(&shin, &corners(0.048, 0.190, [0.014, 0.016, 0.016, 0.014]), 0.016, 0.005, 0.009, 0.002);
    m.bolts(&shin.go([0., 0., 0.018]), &[[0., -0.070], [0., 0.070]], 0.0042);
    let o = g.side([1., 0., 0.], [0.054, -0.010, n * 0.36]);
    m.of_stuff(Frame).louvres(&o, 0.050, 0.064, 4, 0.010);
    m.ram("piston_knee_*", ("thigh_*", f.p([0., -0.066, l * 0.28])), ("calf_*", g.p([0., -0.068, 0.066])), 0.0125);
    m.ram("piston_ankle_*", ("calf_*", g.p([0., -0.060, n * 0.66])), ("foot_*", add(a, [0., 0.056, -0.022])), 0.0090);
    m.on("calf_*").hose(&[f.p([0.040, -0.040, l * 0.74]), f.p([0.058, -0.052, l * 0.95]), g.p([0.056, -0.050, 0.036]), g.p([0.040, -0.048, 0.096])], 0.0075);
}

fn foot(m: &mut Works) {
    let (a, t) = (m.of("foot_*"), m.of("ball_*"));
    m.on("foot_*").of_stuff(Frame);
    m.hub(&Fr::face(a, OUT, UP), 0.031, 0.080);
    // Along the floor, heel to ball: its y is up.
    let x = (a[0] + t[0]) / 2.;
    let heel = 0.094;
    let f = Fr::face([x, heel, 0.], AHEAD, UP);
    let long = heel - t[1];
    let o = |w: f32, lo: f32, hi: f32, c: f32| -> Vec<P2> { sect(w, hi, -lo, c, 2).into_iter().collect() };
    m.of_stuff(Frame).shell(&f, &[(0.004, o(0.034, 0.012, 0.056, 0.012)), (0.06, o(0.038, 0.012, 0.070, 0.014)), (long - 0.004, o(0.044, 0.012, 0.040, 0.012))], 0.005);
    m.of_stuff(Armor).lined(&f, &[(-0.002, o(0.036, 0.020, 0.056, 0.014)), (0.026, o(0.042, 0.020, 0.062, 0.015)), (0.044, o(0.042, 0.020, 0.054, 0.014))], 0.005, &[], 0.);
    m.of_stuff(Armor).lined(&f, &[(0.092, o(0.044, 0.020, 0.078, 0.018)), (0.130, o(0.050, 0.020, 0.064, 0.018)), (long - 0.006, o(0.052, 0.020, 0.048, 0.016))], 0.005, &[0.140], 0.0035);
    m.of_stuff(Rubber).steps(&Fr::at([x, (heel + t[1]) / 2., 0.]), &corners(0.094, long + 0.004, [0.012, 0.022, 0.022, 0.012]), &[[0.004, 0.], [0., 0.004], [0., 0.013], [0.003, 0.016]]);
    m.on("ball_*");
    let g = Fr::face([x, t[1] - 0.004, 0.], AHEAD, UP);
    m.of_stuff(Armor).lined(&g, &[(0.002, o(0.052, 0.018, 0.047, 0.015)), (0.040, o(0.051, 0.018, 0.042, 0.015)), (0.078, o(0.036, 0.018, 0.030, 0.010))], 0.005, &[0.018], 0.0035);
    m.of_stuff(Rubber).steps(&Fr::at([x, t[1] - 0.045, 0.]), &corners(0.102, 0.080, [0.034, 0.008, 0.008, 0.034]), &[[0.004, 0.], [0., 0.004], [0., 0.013], [0.003, 0.016]]);
    m.of_stuff(Steel).drum(&Fr::face([x - 0.046, t[1], 0.024], OUT, UP), 0.011, 0.092, 0.002);
}
