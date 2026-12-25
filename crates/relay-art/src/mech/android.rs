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
    m.both(|m| { let k = m.of("calf_*"); m.bone("kneecap_*", "thigh_*", k) });
    m.ribbed = false;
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
    let front = Fr::face(add(p, [0., -0.060, -0.012]), unit([0., -1., -0.12]), UP);
    m.of_stuff(Armor).panel(&front, &[[-0.028, -0.085], [0.028, -0.085], [0.062, -0.012], [0.070, 0.046], [-0.070, 0.046], [-0.062, -0.012]], 0.020, 0.005, 0.014, 0.002);
    m.of_stuff(Steel).drum(&front.go([0., 0.012, 0.018]), 0.013, 0.008, 0.002);
    m.bolts(&front.go([0., 0., 0.020]), &[[-0.052, 0.034], [0.052, 0.034]], 0.0042);
    let back = Fr::face(add(p, [0., 0.066, 0.0]), unit([0., 1., 0.05]), UP);
    m.of_stuff(Armor).panel(&back, &cut(0.15, 0.11, 0.028), 0.020, 0.005, 0.014, -0.002);
    m.of_stuff(Frame).louvres(&back.go([0., 0., 0.016]), 0.085, 0.052, 4, 0.012);
    m.of_stuff(Frame).steps(&Fr::at(add(p, [0., 0.004, 0.030])), &sect(0.105, 0.075, 0.075, 0.04, 3), &[[0.006, 0.], [0., 0.006], [0., 0.026], [0.006, 0.032]]);
    m.both(|m| {
        m.on("pelvis");
        let f = Fr::face(add(p, [0.112, 0.002, 0.030]), unit([1., 0., 0.24]), UP);
        m.of_stuff(Armor).panel(&f, &corners(0.142, 0.100, [0.034, 0.024, 0.024, 0.034]), 0.020, 0.0055, 0.013, 0.002);
        m.bolts(&f.go([0., 0., 0.020]), &[[-0.054, 0.032], [0.054, 0.032]], 0.004);
        m.of_stuff(Trim).plate(&f.go([0., -0.014, 0.0205]), &corners(0.070, 0.016, [0.005; 4]), 0.005, 0.0015);
        m.of_stuff(Frame).block(&Fr::at(add(p, [0.098, 0.004, 0.018])), [0.05, 0.09, 0.05], 0.010);
    });
}

fn waist(m: &mut Works) {
    let at: Vec<V3> = ["spine_01", "spine_02", "spine_03", "spine_04"].iter().map(|b| m.of(b)).collect();
    for i in 0..3 {
        let name = ["spine_01", "spine_02", "spine_03"][i];
        let (a, z) = (at[i], at[i + 1][2] - at[i][2]);
        let low = Fr::face([0., a[1] + 0.004, a[2] - z * 0.42], UP, AHEAD);
        m.on(name);
        let w = [0.100, 0.094, 0.100][i];
        bellows(m, &low, |_| sect(w, 0.072, 0.066, 0.05, 3), z * 1.12, 3);
        // A link of its back, and a plate before.
        m.of_stuff(Frame).block(&Fr::at([0., a[1] + 0.074, a[2]]), [0.052, 0.034, z * 0.66], 0.008);
        m.of_stuff(Steel).drum(&Fr::face([-0.034, a[1] + 0.078, a[2]], OUT, UP), 0.010, 0.068, 0.002);
        let f = Fr::face([0., a[1] - 0.066, a[2] + 0.002], unit([0., -1., 0.03]), UP);
        let wide = 0.112 - 0.006 * i as f32;
        m.of_stuff(if i == 1 { Trim } else { Armor }).panel(&f, &corners(wide, z * 0.74, [0.014, 0.010, 0.010, 0.014]), 0.016, 0.0032, 0.009, -0.0016);
        // It is held by a bracket to either side that goes in between the ribs.
        if m.small() { for s in [-1f32, 1.] { m.of_stuff(Frame).block(&f.go([s * (wide * 0.5 + 0.004), 0., 0.004]), [0.026, z * 0.30, 0.014], 0.003); m.of_stuff(Steel).bolt(&f.go([s * (wide * 0.5 + 0.0095), 0., 0.0110]), 0.0036) } }
        // And one down either flank, that laps the next.
        for s in [-1f32, 1.] { let q = Fr::face([s * (w - 0.004), a[1] + 0.006, a[2]], unit([s, -0.08, 0.10]), UP); m.of_stuff(if i == 1 { Trim } else { Armor }).plate(&q, &corners(0.062, z * 0.80, [0.012; 4]), 0.013, 0.004) }
    }
    m.both(|m| {
        let (p, c) = (m.of("pelvis"), m.of("spine_04"));
        m.ram("piston_waist_*", ("pelvis", add(p, [0.088, 0.050, 0.052])), ("spine_04", add(c, [0.108, 0.048, -0.004])), 0.0105);
        m.hose(("pelvis", add(p, [0.076, -0.050, 0.052]), [0.5, -0.5, 1.]), ("spine_04", add(c, [0.090, -0.060, -0.014]), [0.5, -0.5, -1.]), 0.10, 0.0085);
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
    let mid = Fr::face([0., -0.1015, c[2] + 0.002], unit([0., -1., 0.06]), UP);
    m.of_stuff(Trim).panel(&mid, &[[-0.022, -0.050], [0.022, -0.050], [0.036, -0.022], [0.036, 0.030], [0.022, 0.056], [-0.022, 0.056], [-0.036, 0.030], [-0.036, -0.022]], 0.024, 0.005, 0.009, -0.004);
    m.lens(&mid.go([0., 0.004, 0.020]), 0.0165, 0.012);
    let low = Fr::face([0., -0.066, c[2] - 0.080], unit([0., -1., -0.42]), UP);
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
        // The mark of its kind: a yoke that comes to a point over its heart.
        m.of_stuff(Trim).panel(&f.go([0., 0., 0.025]), &[[-0.044, -0.026], [-0.020, 0.002], [0.074, 0.006], [0.071, 0.030], [0.054, 0.054], [-0.024, 0.060], [-0.044, 0.042]], 0.0075, 0.0022, 0.0055, 0.0005);
        m.bolts(&f.go([0., 0., 0.026]), &[[0.066, -0.020], [-0.038, -0.044], [0.034, -0.056]], 0.0042);
        m.bolts(&f.go([0., 0., 0.0328]), &[[-0.034, 0.044], [0.050, 0.044]], 0.0034);
        if m.right() { m.letters(&f.go([0.014, 0.029, 0.0330]), number, 0.030) } else { m.slots(&f.go([0.012, 0.030, 0.0330]), 0.044, 0.020, 5) }
        m.seams(&f.go([0., 0., 0.0282]), &[&[[-0.010, -0.040], [-0.010, -0.024], [0.002, -0.013], [0.050, -0.013]]], 0.0020);
        // Over the shoulder.
        let t = Fr::face([0.092, 0.006, c[2] + 0.092], unit([0.50, -0.10, 1.]), AHEAD);
        m.of_stuff(Armor).panel(&t, &corners(0.098, 0.140, [0.024, 0.024, 0.018, 0.018]), 0.020, 0.005, 0.012, 0.0015);
        m.hatch(&t.go([0.004, -0.020, 0.0215]), 0.044, 0.050);
        m.slots(&t.go([0.004, 0.038, 0.0217]), 0.046, 0.018, 5);
        // Ribs, and a duct under the arm.
        let r = Fr::face([0.138, 0.006, c[2] - 0.050], unit([1., 0., -0.32]), UP);
        m.of_stuff(Armor).panel(&r, &corners(0.130, 0.070, [0.026, 0.012, 0.012, 0.026]), 0.016, 0.004, 0.011, -0.002);
        m.of_stuff(Frame).louvres(&r.go([0., -0.002, 0.012]), 0.070, 0.036, 3, 0.010);
        // Back: a pack in two halves, its outlets above.
        let k = Fr::face([0.062, 0.100, c[2] + 0.006], unit([0.16, 1., 0.04]), UP);
        m.of_stuff(Armor).panel(&k, &corners(0.098, 0.168, [0.026, 0.020, 0.026, 0.010]), 0.056, 0.008, 0.014, -0.003);
        m.of_stuff(Frame).louvres(&k.go([0., -0.024, 0.050]), 0.060, 0.078, 6, 0.016);
        m.of_stuff(Trim).plate(&k.go([0., 0.048, 0.054]), &cut(0.058, 0.024, 0.006), 0.006, 0.002);
        m.bolts(&k.go([0., 0.048, 0.060]), &[[-0.021, 0.], [0.021, 0.]], 0.0036);
        m.seams(&k.go([0., 0., 0.0532]), &[&[[-0.034, 0.030], [0.034, 0.030]]], 0.0020);
        m.bolts(&k.go([0., 0., 0.056]), &[[-0.040, -0.074], [0.032, -0.074], [-0.040, 0.062], [0.036, 0.066]], 0.0036);
        let e = Fr::face([0.066, 0.140, c[2] + 0.078], unit([0.10, 0.30, 1.]), AHEAD);
        m.of_stuff(Steel).turned(&e, &[[0.017, -0.02], [0.019, 0.], [0.019, 0.006], [0.0165, 0.008], [0.0165, 0.034], [0.019, 0.036], [0.019, 0.044], [0.0145, 0.044], [0.0145, 0.02]]);
    });
    // Where the leads to its head come out.
    let up = m.of("neck_01")[2] - 0.018;
    for x in [-0.050f32, 0.050] { m.on("spine_05").of_stuff(Frame).block(&Fr::at([x, 0.088, up]), [0.030, 0.034, 0.056], 0.006) }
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
    m.of_stuff(Visor).shell(&f, &[(0.082, s(0.068, 0.092, 0.020, 0.036)), (0.105, s(0.070, 0.098, 0.020, 0.036)), (0.130, s(0.070, 0.099, 0.020, 0.036))], 0.002);
    m.glow([0., 0.018, 0.]).clad(&f, &[(0.082, s(0.068, 0.092, 0.020, 0.036)), (0.105, s(0.070, 0.098, 0.020, 0.036)), (0.130, s(0.070, 0.099, 0.020, 0.036))], (0.1015, 0.1105), (48., 132.), 0.0014, 0.0005);
    // Jaw and cheeks.
    let round = m.rounder(&[(0.006, s(0.036, 0.070, 0.010, 0.022)), (0.030, s(0.052, 0.092, 0.010, 0.028)), (0.066, s(0.063, 0.100, 0.012, 0.034)), (0.080, s(0.066, 0.098, 0.014, 0.036))]);
    m.of_stuff(Armor).shell(&f, &round, 0.004);
    let chin = Fr::face([0., f.o[1] - 0.094, h[2] + 0.036], unit([0., -1., -0.22]), UP);
    m.of_stuff(Frame).louvres(&chin, 0.044, 0.036, 3, 0.011);
    // The back of it.
    let back = Fr::face([0., f.o[1] + 0.080, h[2] + 0.080], unit([0., 1., 0.]), UP);
    m.of_stuff(Trim).panel(&back, &cut(0.080, 0.090, 0.022), 0.018, 0.004, 0.010, -0.002);
    // A crest from its brow back over the cap, and a hood that shades what it sees through.
    let o = f.o[1];
    let crest = [[-0.108f32, 0.146f32], [-0.092, 0.180], [-0.056, 0.212], [-0.006, 0.226], [0.046, 0.216], [0.080, 0.184], [0.092, 0.146]];
    // As fine a curve as its size asks for, its width going with it.
    let crest: Vec<V3> = crest.iter().zip([0.0075f32, 0.0115, 0.0125, 0.0120, 0.0110, 0.0095, 0.0070]).map(|([y, z], w)| [w, *y, *z]).collect();
    let crest = crate::forge::loft::curve(&crest, if m.small() { 4 } else { 1 });
    let end = crest.len() - 1;
    let rings: Vec<Vec<V3>> = crest.iter().enumerate().map(|(i, [w, y, z])| {
        let w = *w;
        let (a, b) = (crest[i.saturating_sub(1)], crest[(i + 1).min(end)]);
        let (a, b) = ([a[1], a[2]], [b[1], b[2]]);
        let way = unit([0., b[0] - a[0], b[1] - a[1]]);
        let out = [0., -way[2], way[1]];
        [[w, -0.016f32], [w, 0.004], [w * 0.55, 0.0095], [-w * 0.55, 0.0095], [-w, 0.004], [-w, -0.016]].iter().rev().map(|[x, u]| add([*x, o + y, h[2] - 0.004 + z], mul(out, *u))).collect()
    }).collect();
    m.of_stuff(Trim).rings(&rings, [true, true]);
    let hood = m.rounder(&[(0.126, s(0.0755, 0.107, -0.020, 0.040)), (0.138, s(0.0760, 0.109, -0.020, 0.040)), (0.152, s(0.0755, 0.105, -0.020, 0.042))]);
    m.of_stuff(Armor).clad(&f, &hood, (0.127, 0.151), (30., 150.), 0.0045, 0.0016);
    m.both(|m| {
        m.on("head");
        let e = Fr::face([0.062, f.o[1] + 0.012, h[2] + 0.092], OUT, UP);
        m.of_stuff(Frame).turned(&e, &[[0.034, 0.], [0.034, 0.014], [0.030, 0.018], [0.026, 0.018], [0.024, 0.014], [0.018, 0.014]]);
        m.of_stuff(Steel).turned(&e, &[[0.014, 0.010], [0.014, 0.020], [0.011, 0.023]]);
        m.of_stuff(Trim).block(&e.go([-0.022, 0.030, 0.010]).turn(2, 18.), [0.016, 0.052, 0.012], 0.003);
        // Its cheek: a guard that sweeps back from the jaw to the ear.
        let g = Fr::face([0.0635, o - 0.040, h[2] + 0.050], unit([1., -0.42, -0.10]), UP);
        m.of_stuff(Armor).panel(&g, &[[-0.046, -0.020], [-0.010, -0.036], [0.024, -0.030], [0.034, -0.012], [0.020, 0.018], [-0.040, 0.022]].map(|[x, y]: P2| [-x, y]).into_iter().rev().collect::<Vec<_>>(), 0.009, 0.003, 0.006, -0.001);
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
        m.hose(("head", [0.034, f.o[1] + 0.078, h[2] + 0.044], [0.2, 1., -0.5]), ("spine_05", [0.050, 0.098, n[2] + 0.010], [0., 0.5, 1.]), 0.30, 0.0062);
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
    let round = m.rounder(&[(-0.060, g(0.012, 0.032, 0.042, 0.022)), (-0.038, g(0.012, 0.050, 0.062, 0.026)), (0.008, g(0.012, 0.054, 0.068, 0.026)), (0.078, g(0.010, 0.047, 0.058, 0.022))]);
    m.of_stuff(Armor).lined(&f, &round, 0.005, &[0.034], 0.004);
    let top = f.side([1., 0., 0.], [0.063, 0., -0.004]);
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
        m.of_stuff(Armor).clad(&g, &sh, (k * 0.62, k * 0.84), (58., 176.), 0.005, 0.002);
        m.studs(&[[0.5, 0.12], [0.5, 0.88]], 0.0032);
        m.of_stuff(Frame).clad(&g, &sh, (0.075, k * 0.66), (196., 300.), 0.004, 0.0015);
    }
    let o = g.side([1., 0., 0.], [0.049, 0., k * 0.48]);
    m.of_stuff(Trim).panel(&o, &corners(0.050, 0.100, [0.012, 0.016, 0.016, 0.012]), 0.012, 0.003, 0.008, -0.002);
    m.glow(mul(o.z, -0.014)).plate(&o.go([0., 0.0, 0.009]), &cut(0.006, 0.052, 0.002), 0.002, 0.0006);
    m.bolts(&o.go([0., 0., 0.012]), &[[-0.016, -0.036], [0.016, -0.036], [-0.013, 0.038], [0.013, 0.038]], 0.0030);
    m.of_stuff(Steel).pipe(&g.go([0., 0., k * 0.90]), 0.030, 0.018, 0.014, 0.003);
    m.ram("piston_elbow_*", ("upperarm_*", f.p([0., -0.050, l * 0.52])), ("lowerarm_*", g.p([0., -0.046, 0.052])), 0.0105);
    // Its leads go through the middle of the elbow, as those of the knee do.
    for (d, r) in [(0f32, 0.0058f32), (0.015, 0.0046)] {
        if d > 0. && !m.small() { continue }
        m.on("upperarm_*").cable(&[f.p([0.034, 0.012 - d, l * 0.73]), f.p([0.050, 0.016 - d, l * 0.82]), f.p([0.060, 0.010 - d * 0.6, l - 0.024]), f.p([0.059, 0.003 - d * 0.3, l - 0.008]), f.p([0.053, 0., l - 0.001])], r);
        m.on("lowerarm_*").cable(&[g.p([0.053, 0., 0.002]), g.p([0.060, 0.004 - d * 0.4, 0.011]), g.p([0.061, 0.012 - d, 0.030]), g.p([0.056, 0.015 - d, 0.050]), g.p([0.044, 0.014 - d, 0.070])], r);
    }
    m.on("upperarm_*").of_stuff(Steel).drum(&f.side([1., 0., 0.], [0.041, 0., l]), 0.0125, 0.014, 0.002);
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

/// What is under a limb's plates: a dark frame a good way in from `sec`, with ribs that stand out to them at `ribs`.
fn cage(m: &mut Works, fr: &Fr, sec: &[(f32, Vec<P2>)], (from, to): (f32, f32), ribs: &[f32]) {
    let mut at: Vec<(f32, f32)> = vec![(from, 0.019), (to, 0.019)];
    for r in ribs { at.extend([(r - 0.0062, 0.019), (r - 0.0045, 0.0030), (r + 0.0045, 0.0030), (r + 0.0062, 0.019)]) }
    at.sort_by(|a, b| a.0.total_cmp(&b.0));
    let all: Vec<(f32, Vec<P2>)> = at.into_iter().map(|(z, d)| (z, inset(&Works::across(sec, z), d))).collect();
    m.of_stuff(Frame).shell(fr, &all, 0.002);
}

/// A rod or a line down the gap at an angle, half as deep as the frame.
fn strung(m: &mut Works, fr: &Fr, sec: &[(f32, Vec<P2>)], (from, to): (f32, f32), deg: f32, r: f32, stuff: Stuff) {
    let line: Vec<V3> = (0..=6).map(|i| { let z = from + (to - from) * i as f32 / 6.; let [x, y] = leaves(&inset(&Works::across(sec, z), 0.0085), [0.; 2], deg); fr.p([x, y, z]) }).collect();
    m.of_stuff(stuff).tube(&line, |_| r, 8);
}

fn leg(m: &mut Works, number: &str) {
    let (h, k, a) = (m.of("thigh_*"), m.of("calf_*"), m.of("foot_*"));
    let f = Fr::along(h, k, AHEAD);
    let l = relay_mesh::math::len(sub(k, h));
    m.on("thigh_*").of_stuff(Frame);
    m.hub(&Fr::face(add(h, [0.014, 0., 0.]), OUT, UP), 0.056, 0.086);
    // A ball about the joint itself, so that the hip is shut however the leg goes; the thigh comes up round it like a cup.
    let ball: Vec<P2> = (0..=8).map(|i| { let a = (i as f32 / 8. * 150.).to_radians(); [0.0655 * a.sin(), 0.0655 * a.cos()] }).collect();
    m.of_stuff(Rubber).turned(&Fr::face(add(h, [0.004, 0., 0.]), UP, AHEAD), &ball.iter().rev().copied().collect::<Vec<_>>());
    m.of_stuff(Frame);
    m.shell(&f, &[(0.0, sect(0.036, 0.038, 0.038, 0.014, 2)), (l * 0.5, sect(0.040, 0.042, 0.042, 0.016, 2)), (l * 0.93, sect(0.030, 0.034, 0.034, 0.012, 2))], 0.006);
    let sh = m.rounder(&[(0.012, sect(0.067, 0.069, 0.067, 0.036, 3)), (0.050, sect(0.072, 0.078, 0.066, 0.036, 3)), (0.115, sect(0.072, 0.082, 0.062, 0.032, 3)), (l * 0.44, sect(0.071, 0.084, 0.062, 0.032, 3)), (l * 0.74, sect(0.056, 0.064, 0.050, 0.025, 3)), (l * 0.905, sect(0.048, 0.050, 0.038, 0.020, 3))]);
    if m.small() {
        // A shell in plates over a frame that is seen between them, with a rod and lines that run down in the gaps.
        let part = |a: f32, b: f32| [a, (a + b) / 2., b].map(|z| (z, Works::across(&sh, z))).to_vec();
        m.of_stuff(Armor).lined(&f, &part(0.012, 0.050), 0.005, &[0.040], 0.003);
        cage(m, &f, &sh, (0.040, l * 0.84), &[l * 0.24, l * 0.38, l * 0.51, l * 0.64, l * 0.75]);
        m.of_stuff(Frame).lined(&f, &part(l * 0.81, l * 0.905), 0.004, &[l * 0.855], 0.005);
        let c = m.of_stuff(Armor).clad(&f, &sh, (0.060, l * 0.505), (42., 138.), 0.008, 0.0028);
        m.print(&c.go([-0.004, -0.050, 0.0004]).turn(2, 180.), &format!("R-{number}"), 0.009);
        m.hatch(&c.go([0., 0.022, 0.]), 0.038, 0.050);
        m.studs(&[[0.09, 0.12], [0.09, 0.88], [0.91, 0.12], [0.91, 0.88]], 0.0040);
        let c = m.of_stuff(Armor).clad(&f, &sh, (l * 0.525, l * 0.79), (46., 134.), 0.007, 0.0025);
        m.slots(&c.go([0., -0.006, 0.0004]), 0.044, 0.026, 5);
        m.studs(&[[0.12, 0.12], [0.12, 0.88], [0.88, 0.12], [0.88, 0.88]], 0.0032);
        m.of_stuff(Armor).clad(&f, &sh, (0.060, l * 0.74), (-46., 26.), 0.007, 0.0025);
        let c = m.of_stuff(Armor).clad(&f, &sh, (0.060, l * 0.66), (154., 218.), 0.006, 0.0022);
        m.of_stuff(Trim).panel(&c, &corners(0.040, 0.110, [0.010; 4]), 0.007, 0.002, 0.006, -0.0012);
        m.of_stuff(Frame).clad(&f, &sh, (0.070, l * 0.72), (234., 298.), 0.004, 0.0015);
        strung(m, &f, &sh, (0.044, l * 0.83), 34., 0.0048, Steel);
        strung(m, &f, &sh, (0.044, l * 0.83), 146., 0.0052, Rubber);
        strung(m, &f, &sh, (0.044, l * 0.83), 306., 0.0046, Rubber);
    } else {
        m.of_stuff(Armor).lined(&f, &sh, 0.006, &[0.140, l * 0.66], 0.004);
    }
    let o = f.side([1., 0., 0.], [if m.small() { 0.0755 } else { 0.069 }, 0.006, l * 0.42]);
    m.of_stuff(Trim).panel(&o, &corners(0.066, 0.150, [0.018, 0.022, 0.022, 0.018]), 0.012, 0.0035, 0.010, -0.002);
    m.bolts(&o.go([0., 0., 0.012]), &[[-0.024, -0.050], [0.024, -0.050], [-0.022, 0.054], [0.022, 0.054]], 0.0040);
    if m.right() { m.stripes(&o.go([0., 0., 0.010]), 0.036, 0.020, 4) } else { m.letters(&o.go([0., 0., 0.010]).turn(2, 180.), number, 0.020) }
    // Knee.
    m.on("calf_*");
    let g = Fr::along(k, a, AHEAD);
    let n = relay_mesh::math::len(sub(a, k));
    m.of_stuff(Frame).hub(&Fr::face(k, OUT, UP), 0.043, 0.106);
    m.of_stuff(Frame).shell(&g, &[(0.010, sect(0.030, 0.034, 0.034, 0.012, 2)), (n * 0.35, sect(0.036, 0.036, 0.044, 0.014, 2)), (n * 0.93, sect(0.024, 0.028, 0.028, 0.010, 2))], 0.005);
    // Its cap goes round the front of the joint, on a bracket to either side.
    let cup = vec![(-0.066, sect(0.044, 0.048, 0.040, 0.026, 6)), (-0.030, sect(0.050, 0.060, 0.040, 0.034, 6)), (0.022, sect(0.050, 0.061, 0.040, 0.034, 6)), (0.076, sect(0.042, 0.050, 0.040, 0.026, 6))];
    // It is a part of its own: it goes half as far round as the knee does ([`super::hold`]), and so covers it however it is bent.
    m.on("kneecap_*");
    for s in [-1f32, 1.] { m.of_stuff(Frame).block(&g.go([s * 0.0545, 0.016, 0.]), [0.007, 0.056, 0.030], 0.002) }
    let q = m.of_stuff(Armor).clad(&g, &cup, (-0.060, 0.072), (24., 156.), 0.011, 0.0035);
    m.studs(&[[0.86, 0.5]], 0.0040);
    m.of_stuff(Trim).panel(&q.go([0., 0.004, -0.0015]), &corners(0.046, 0.066, [0.010, 0.012, 0.012, 0.010]), 0.0085, 0.0022, 0.0075, -0.0016);
    m.bolts(&q.go([0., 0.004, 0.0070]), &[[-0.0165, -0.0265], [0.0165, -0.0265], [-0.0160, 0.0262], [0.0160, 0.0262]], 0.0026);
    // A thin plate comes out from under it above and below as the knee bends: one on the thigh, one on the calf.
    if m.small() {
        let under = |a: f32, b: f32| [a, b].map(|z| (z, sect(0.043, 0.0385 + 0.10 * (z.abs() - 0.04).max(0.), 0.036, 0.028, 6))).to_vec();
        m.on("thigh_*").of_stuff(Frame).clad(&Fr { o: k, ..f }, &under(-0.090, -0.012), (-0.086, -0.016), (32., 148.), 0.003, 0.001);
        m.on("calf_*").of_stuff(Frame).clad(&g, &under(0.012, 0.090), (0.016, 0.080), (32., 148.), 0.003, 0.001);
        m.on("kneecap_*");
    }
    for s in [-1f32, 1.] { m.of_stuff(Steel).drum(&Fr::face(add(k, mul(OUT, s * 0.052)), mul(OUT, s), UP), 0.020, 0.010, 0.002) }
    m.on("calf_*");
    let sh = m.rounder(&[(0.052, sect(0.042, 0.042, 0.046, 0.020, 3)), (0.118, sect(0.057, 0.050, 0.080, 0.032, 3)), (n * 0.40, sect(0.057, 0.050, 0.082, 0.032, 3)), (n * 0.70, sect(0.042, 0.044, 0.052, 0.020, 3)), (n * 0.925, sect(0.035, 0.038, 0.037, 0.016, 3))]);
    if m.small() {
        let part = |a: f32, b: f32| [a, (a + b) / 2., b].map(|z| (z, Works::across(&sh, z))).to_vec();
        m.of_stuff(Frame).lined(&g, &part(0.052, 0.082), 0.004, &[0.067], 0.004);
        cage(m, &g, &sh, (0.074, n * 0.68), &[n * 0.30, n * 0.42, n * 0.54, n * 0.64]);
        m.of_stuff(Armor).lined(&g, &part(n * 0.665, n * 0.925), 0.005, &[n * 0.80], 0.0035);
        m.of_stuff(Armor).clad(&g, &sh, (0.092, n * 0.625), (30., 150.), 0.008, 0.0028);
        m.studs(&[[0.90, 0.16], [0.90, 0.84]], 0.0036);
        // Calves: a plate to either side of the back, with a line of light between them.
        m.of_stuff(Armor).clad(&g, &sh, (0.092, n * 0.61), (166., 261.), 0.008, 0.0028);
        m.of_stuff(Armor).clad(&g, &sh, (0.092, n * 0.61), (279., 374.), 0.008, 0.0028);
        m.of_stuff(Frame).clad(&g, &sh, (0.084, n * 0.62), (256., 284.), 0.0012, 0.0005);
        m.glow(g.v([0., 0.0100, 0.])).clad(&g, &sh, (0.120, n * 0.40), (267., 273.), 0.0026, 0.0006);
        m.of_stuff(Trim).clad(&g, &sh, (n * 0.69, n * 0.765), (150., 390.), 0.004, 0.0015);
        m.studs(&[[0.5, 0.36], [0.5, 0.64]], 0.0034);
        strung(m, &g, &sh, (0.076, n * 0.68), 22., 0.0044, Steel);
        strung(m, &g, &sh, (0.076, n * 0.68), 158., 0.0046, Rubber);
    } else {
        m.of_stuff(Armor).lined(&g, &sh, 0.006, &[n * 0.60], 0.004);
    }
    let out = if m.small() { 0.007 } else { 0. };
    let shin = g.side([0., 1., 0.], [0., 0.045 + out, n * 0.42]);
    m.of_stuff(Trim).panel(&shin, &corners(0.044, 0.140, [0.014, 0.016, 0.016, 0.014]), 0.016, 0.005, 0.009, 0.002);
    m.bolts(&shin.go([0., 0., 0.018]), &[[0., -0.048], [0., 0.048]], 0.0042);
    let o = g.side([1., 0., 0.], [0.054 + out, -0.010, n * 0.36]);
    m.of_stuff(Frame).louvres(&o, 0.050, 0.064, 4, 0.010);
    m.rod = 0.52;
    m.ram("piston_knee_*", ("thigh_*", f.p([0., -0.066, l * 0.28])), ("calf_*", g.p([0., -0.068, 0.066])), 0.0125);
    m.rod = 0.685;
    m.ram("piston_ankle_*", ("calf_*", g.p([0., -0.060, n * 0.66])), ("foot_*", add(a, [0., 0.056, -0.022])), 0.0090);
    // Its lines go through the middle of the knee, by a union there: one end of them stays with the thigh, one with the calf.
    let mid = add(k, mul(OUT, 0.066));
    for (d, r) in [(0f32, 0.0068f32), (0.017, 0.0054)] {
        if d > 0. && !m.small() { continue }
        // Near the line of the leg, so that they do not crowd behind the pin as it bends.
        m.on("thigh_*").cable(&[f.p([0.046, -0.010 - d, l * 0.76]), f.p([0.064, -0.016 - d, l * 0.84]), add(mid, [0.012, 0.014 + d, 0.034]), add(mid, [0.010, 0.004 + d * 0.5, 0.010]), add(mid, [0.003, 0.003, 0.002])], r);
        let y = -0.012 - d * 1.25;
        m.on("calf_*").cable(&[add(mid, [0.003, 0.003, -0.003]), add(mid, [0.011, 0.004 + d * 0.5, -0.012]), add(mid, [0.013, 0.012 + d, -0.036]), g.p([0.0765, y - 0.002, 0.066]), g.p([0.0755, y, 0.088]), g.p([0.0755, y, 0.104])], r);
        // Each goes into a sleeve that stands on the calf's plate.
        let q = Fr { o: g.p([0.0755, y, 0.084]), ..g };
        m.of_stuff(Frame).turned(&q, &[[r * 1.12, 0.0005], [r * 1.30, 0.], [r * 1.62, 0.003], [r * 1.62, 0.020], [r * 1.40, 0.024], [0., 0.024]]);
    }
    if m.small() {
        // Both on one foot, screwed down to either side of them.
        m.of_stuff(Frame).block(&Fr { o: g.p([0.0675, -0.0225, 0.0985]), ..g }, [0.013, 0.058, 0.014], 0.0025);
        for y in [0.0025f32, -0.0475] { m.of_stuff(Steel).bolt(&g.side([1., 0., 0.], [0.0738, y, 0.0985]), 0.0032) }
    }
    m.on("thigh_*").of_stuff(Steel).drum(&Fr::face(sub(mid, mul(OUT, 0.008)), OUT, UP), 0.0145, 0.014, 0.002);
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
