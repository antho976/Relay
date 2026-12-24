//! A machine on four, six or eight legs: a head full of eyes, a body between the legs, and behind it a back in lapping plates.

use super::kit::*;
use super::kit::Stuff::*;
use relay_mesh::math::{add, len, mul, sub, unit, V3};

const AHEAD: V3 = [0., -1., 0.];
const UP: V3 = [0., 0., 1.];

/// Which way each leg of the left goes from the body, degrees from ahead.
pub fn ways(legs: u32) -> &'static [f32] { match legs { 4 => &[48., 134.], 6 => &[40., 90., 142.], _ => &[32., 68., 108., 148.] } }

pub fn build(m: &mut Works, number: &str, legs: u32) {
    m.bone("root", "", [0.; 3]);
    m.bone("body", "root", [0., 0., 0.56]);
    m.bone("abdomen", "body", [0., 0.190, 0.585]);
    m.bone("head", "body", [0., -0.262, 0.545]);
    m.both(|m| m.bone("jaw_*", "head", [0.052, -0.372, 0.492]));
    for (i, w) in ways(legs).iter().enumerate() {
        let i = i + 1;
        let (s, c) = w.to_radians().sin_cos();
        let d = [s, -c, 0.];
        // Longer to the front and the back, where they reach past the others.
        let k = 1. + 0.16 * (c.abs() - 0.35);
        let h = add([0.120 + 0.050 * s, -0.020 - c * 0.215, 0.545], mul(d, 0.03));
        let at = |r: f32, z: f32| [h[0] + d[0] * r * k, h[1] + d[1] * r * k, z];
        m.both(|m| {
            m.bone(&format!("coxa_{i}_*"), "body", h);
            m.bone(&format!("femur_{i}_*"), &format!("coxa_{i}_*"), at(0.120, 0.560));
            m.bone(&format!("tibia_{i}_*"), &format!("femur_{i}_*"), at(0.400, 0.850));
            m.bone(&format!("foot_{i}_*"), &format!("tibia_{i}_*"), at(0.720, 0.215));
        });
    }
    body(m);
    head(m);
    back(m, number);
    for i in 1..=ways(legs).len() { m.both(|m| leg(m, i)) }
}

fn body(m: &mut Works) {
    m.on("body").of_stuff(Frame);
    let f = Fr::face([0., 0.215, 0.555], AHEAD, UP);
    let s = |w, t, b, c| sect(w, t, b, c, 3);
    m.lined(&f, &[(0., s(0.105, 0.062, 0.070, 0.04)), (0.05, s(0.150, 0.085, 0.092, 0.05)), (0.20, s(0.168, 0.092, 0.098, 0.05)), (0.36, s(0.150, 0.082, 0.088, 0.05)), (0.445, s(0.100, 0.058, 0.066, 0.04))], 0.010, &[0.10, 0.30], 0.008);
    // The plate over it, in two halves about a ridge.
    m.both(|m| {
        m.on("body");
        let t = Fr::face([0.074, -0.004, 0.648], unit([0.42, 0., 1.]), AHEAD);
        m.of_stuff(Armor).panel(&t, &[[-0.066, -0.190], [0.040, -0.190], [0.082, -0.120], [0.090, 0.060], [0.050, 0.170], [-0.066, 0.205]], 0.022, 0.006, 0.016, 0.002);
        m.bolts(&t.go([0., 0., 0.022]), &[[-0.052, -0.176], [0.036, -0.174], [0.076, 0.052], [0.040, 0.156], [-0.052, 0.186]], 0.0055);
        m.of_stuff(Trim).panel(&t.go([0.010, -0.050, 0.020]), &corners(0.086, 0.150, [0.018, 0.018, 0.010, 0.010]), 0.010, 0.003, 0.012, -0.003);
        m.of_stuff(Frame).louvres(&t.go([0.010, -0.050, 0.026]), 0.058, 0.110, 6, 0.012);
        // Under it, where its legs are fed from.
        m.of_stuff(Armor).panel(&Fr::face([0.062, 0.000, 0.462], unit([0.30, 0., -1.]), AHEAD), &cut(0.110, 0.300, 0.030), 0.014, 0.004, 0.014, 0.001);
    });
    m.on("body").of_stuff(Trim).shell(&Fr::face([0., 0.190, 0.672], AHEAD, UP), &[(0., sect(0.013, 0.004, 0.03, 0.004, 1)), (0.06, sect(0.017, 0.012, 0.03, 0.005, 1)), (0.30, sect(0.017, 0.012, 0.03, 0.005, 1)), (0.385, sect(0.010, 0.002, 0.03, 0.004, 1))], 0.004);
    // A dome that looks about, and its aerials.
    let t = Fr::at([0., 0.060, 0.676]);
    m.of_stuff(Frame).turned(&t, &[[0.040, 0.], [0.040, 0.014], [0.034, 0.020], [0.030, 0.020]]);
    m.of_stuff(Lens).turned(&t, &[[0.030, 0.018], [0.029, 0.028], [0.024, 0.038], [0.014, 0.045], [0., 0.047]]);
    m.both(|m| {
        m.on("body");
        let a = [0.036, 0.135, 0.672];
        m.of_stuff(Frame).drum(&Fr::at(a), 0.010, 0.016, 0.002);
        let long = if m.right() { 0.20 } else { 0.12 };
        m.of_stuff(Steel).tube(&[a, add(a, [0.012, 0.030, long])], |t| 0.0036 - 0.0018 * t, 6);
    });
    m.on("body").hose(&[[0.052, -0.170, 0.612], [0.046, -0.226, 0.628], [0.040, -0.270, 0.606]], 0.009);
    m.hose(&[[-0.052, -0.170, 0.612], [-0.046, -0.226, 0.628], [-0.040, -0.270, 0.606]], 0.009);
    // The joint to the back: ribs round a hub.
    m.of_stuff(Rubber);
    let n = if m.small() { 4 } else { 2 };
    let g = Fr::face([0., 0.200, 0.575], unit([0., 1., 0.08]), UP);
    let mut p: Vec<P2> = Vec::new();
    for i in 0..n { let z = i as f32 * 0.052 / n as f32; let q = 0.052 / n as f32; p.extend([[0.062, z], [0.074, z + q * 0.3], [0.074, z + q * 0.7], [0.062, z + q]]) }
    p.dedup();
    m.turned(&g, &p);
}

fn head(m: &mut Works) {
    let h = m.of("head");
    m.on("head");
    let f = Fr::face([0., h[1] + 0.020, h[2]], AHEAD, UP);
    let s = |w, t, b, c| sect(w, t, b, c, 3);
    m.of_stuff(Frame).turned(&f.go([0., 0., -0.012]), &[[0.058, 0.], [0.062, 0.004], [0.062, 0.030], [0.058, 0.034]]);
    m.of_stuff(Frame).shell(&f, &[(0.010, s(0.070, 0.050, 0.050, 0.03)), (0.050, s(0.098, 0.066, 0.064, 0.04)), (0.105, s(0.098, 0.058, 0.066, 0.04)), (0.150, s(0.074, 0.036, 0.056, 0.03))], 0.006);
    // Brow over the eyes, cheeks beside them.
    m.of_stuff(Armor).lined(&f.go([0., 0.012, 0.]), &[(0.018, s(0.080, 0.058, -0.012, 0.03)), (0.055, s(0.106, 0.070, -0.012, 0.035)), (0.110, s(0.108, 0.062, -0.012, 0.035)), (0.158, s(0.092, 0.042, -0.012, 0.025))], 0.006, &[0.080], 0.005);
    let e = Fr::face([0., f.o[1] - 0.142, h[2] - 0.004], unit([0., -1., -0.10]), UP);
    m.lens(&e, 0.034, 0.030);
    m.both(|m| {
        m.on("head");
        m.lens(&Fr::face([0.058, e.o[1] + 0.014, h[2] + 0.018], unit([0.42, -1., 0.12]), UP), 0.0195, 0.024);
        m.lens(&Fr::face([0.056, e.o[1] + 0.012, h[2] - 0.028], unit([0.42, -1., -0.12]), UP), 0.0125, 0.020);
        m.lens(&Fr::face([0.090, e.o[1] + 0.046, h[2] + 0.010], unit([1., -0.62, 0.08]), UP), 0.0130, 0.020);
        let c = Fr::face([0.090, f.o[1] - 0.074, h[2] - 0.034], unit([1., -0.10, -0.28]), UP);
        m.of_stuff(Armor).panel(&c, &corners(0.105, 0.052, [0.014, 0.010, 0.010, 0.020]), 0.012, 0.003, 0.009, 0.001);
        m.bolts(&c.go([0., 0., 0.012]), &[[-0.040, 0.014], [0.040, 0.014]], 0.0038);
        // A jaw: an upper arm in a fork, and a toothed hook.
        let j = m.of("jaw_*");
        m.on("jaw_*").of_stuff(Frame).hub(&Fr::face(j, UP, AHEAD), 0.022, 0.052);
        let a = [j[0] + 0.040, j[1] - 0.052, j[2] - 0.012];
        let g = Fr::along(j, a, UP);
        m.of_stuff(Armor).shell(&g, &[(0.012, sect(0.015, 0.018, 0.018, 0.006, 2)), (0.040, sect(0.018, 0.020, 0.020, 0.007, 2)), (0.066, sect(0.012, 0.014, 0.014, 0.005, 2))], 0.003);
        m.of_stuff(Steel).drum(&Fr::face([a[0], a[1], a[2] - 0.019], UP, AHEAD), 0.0125, 0.038, 0.002);
        let hook: [V3; 6] = [[0., 0., 0.], [0.016, -0.036, -0.004], [0.010, -0.074, -0.010], [-0.014, -0.104, -0.016], [-0.036, -0.120, -0.020], [-0.050, -0.126, -0.022]];
        let rings: Vec<Vec<V3>> = hook.iter().enumerate().map(|(i, p)| {
            let t = i as f32 / 5.;
            let w = unit(sub(hook[(i + 1).min(5)], hook[i.saturating_sub(1)]));
            let fr = Fr::face(add(a, *p), w, UP);
            let (r, d) = (0.0125 * (1. - 0.80 * t), 0.0150 * (1. - 0.78 * t));
            [[r, 0.], [r * 0.45, d], [-r * 0.45, d], [-r * 1.15, 0.], [-r * 0.45, -d], [r * 0.45, -d]].iter().map(|[x, y]| fr.p([*x, *y, 0.])).collect()
        }).collect();
        m.rub = 0.7;
        m.of_stuff(Steel).rings(&rings, [true, true]);
        if m.small() {
            for i in 1..5 {
                let p = add(a, mul(add(hook[i], hook[i.min(4) + 1]), 0.5));
                let w = unit(sub(hook[i.min(4) + 1], hook[i]));
                let inn = unit(relay_mesh::math::cross(w, UP));
                let k = 0.010 * (1. - 0.14 * i as f32);
                m.turned_by(&Fr::face(add(p, mul(inn, -0.004)), mul(inn, if inn[0] > 0. { -1. } else { 1. }), UP), &[[k * 0.52, 0.], [k * 0.36, k * 0.8], [0., k * 1.5]], 5);
            }
        }
        m.rub = 0.;
    });
}

fn back(m: &mut Works, number: &str) {
    let p = m.of("abdomen");
    m.on("abdomen").of_stuff(Frame);
    // Tilted up a little to its end.
    let f = Fr::face([0., p[1] + 0.045, p[2]], unit([0., 1., 0.16]), UP);
    let s = |w: f32, t: f32, b: f32| sect(w, t, b, w * 0.42, 4);
    let form = [(0.0f32, 0.095f32, 0.070f32, 0.070f32), (0.10, 0.170, 0.135, 0.105), (0.24, 0.205, 0.175, 0.120), (0.40, 0.190, 0.165, 0.112), (0.52, 0.140, 0.120, 0.085), (0.60, 0.085, 0.070, 0.055)];
    m.shell(&f, &form.map(|(z, w, t, b)| (z, s(w * 0.93, t * 0.93, b))), 0.012);
    let at = |z: f32| { let k = form.partition_point(|x| x.0 <= z).clamp(1, 5); let (a, b) = (form[k - 1], form[k]); let t = (z - a.0) / (b.0 - a.0); [a.1 + (b.1 - a.1) * t, a.2 + (b.2 - a.2) * t] };
    // Four plates that lap, each a little higher at its end than where the next begins, and light between them.
    for (i, (z0, z1)) in [(0.030f32, 0.170f32), (0.160, 0.305), (0.295, 0.435), (0.425, 0.560)].into_iter().enumerate() {
        let n = 4;
        let sec: Vec<(f32, Vec<P2>)> = (0..=n).map(|k| {
            let t = k as f32 / n as f32;
            let z = z0 + (z1 - z0) * t;
            let [w, h] = at(z);
            let up = 0.004 + 0.016 * t;
            // Round over the top and down the sides, cut off level below its middle.
            let o: Vec<P2> = (0..=14).map(|j| {
                let a = (-14. + 208. * j as f32 / 14.).to_radians();
                let e = |x: f32| x.signum() * x.abs().powf(0.72);
                [(w + up) * e(a.cos()), (h + up) * e(a.sin()).max(-0.42)]
            }).collect();
            (z, o)
        }).collect();
        m.of_stuff(Armor).shell(&f, &sec, 0.006);
        if i < 3 {
            let [w, h] = at(z1 + 0.004);
            m.of_stuff(Glow).shell(&f, &[(z1 - 0.006, sect(w * 0.62, h + 0.0035, 0., w * 0.30, 4)), (z1 + 0.0010, sect(w * 0.62, h + 0.0035, 0., w * 0.30, 4))], 0.001);
        }
        let [w, h] = at((z0 + z1) / 2.);
        let top = Fr::face(f.p([0., h + 0.0155, (z0 + z1) / 2.]), f.v([0., 1., [-0.34, -0.10, 0.12, 0.38][i]]), f.v([0., 0., -1.]));
        if i == 1 { m.of_stuff(Trim).panel(&top.go([0., 0., -0.004]), &cut(0.120, 0.088, 0.020), 0.010, 0.003, 0.010, -0.002); m.letters(&top.go([0., 0., 0.004]), number, 0.052) }
        if i == 2 { m.stripes(&top.go([0., -0.005, 0.0015]), 0.110, 0.022, 6) }
        m.both(|m| {
            m.on("abdomen");
            let q = Fr::face(f.p([w + 0.0135, h * 0.16, (z0 + z1) / 2. + 0.01]), f.v([1., 0.12, [-0.32, -0.08, 0.14, 0.42][i]]), f.v([0., 1., 0.]));
            if i == 1 || i == 2 { m.of_stuff(Frame).louvres(&q.go([0., 0., -0.008]), 0.082, 0.066, 5, 0.014) }
        });
    }
    // What drives it: an outlet between fins at the end.
    let e = f.go([0., 0.004, 0.590]);
    m.of_stuff(Frame).turned(&e, &[[0.060, -0.02], [0.066, 0.], [0.066, 0.014], [0.058, 0.020], [0.058, 0.032], [0.052, 0.060], [0.046, 0.060], [0.040, 0.030]]);
    m.of_stuff(Glow).turned(&e, &[[0.041, 0.030], [0.030, 0.034], [0., 0.036]]);
    m.both(|m| {
        m.on("abdomen");
        let g = f.go([0.090, 0.050, 0.520]).turn(2, -38.);
        m.of_stuff(Trim).plate(&g.side([0., -1., 0.], [0., 0.004, 0.05]), &[[-0.012, -0.055], [0.060, -0.010], [0.060, 0.050], [0.020, 0.066], [-0.012, 0.050]], 0.009, 0.003);
        let (b, a) = (m.of("body"), m.of("abdomen"));
        m.ram("piston_back_*", ("body", add(b, [0.108, 0.150, 0.034])), ("abdomen", add(a, [0.128, 0.118, 0.040])), 0.0115);
    });
}

fn leg(m: &mut Works, i: usize) {
    let [c, f, t, a] = ["coxa", "femur", "tibia", "foot"].map(|n| m.of(&format!("{n}_{i}_*")));
    let on = |n: &str| format!("{n}_{i}_*");
    // Its plane stands upright; the hinges go across it.
    let d = unit([f[0] - c[0], f[1] - c[1], 0.]);
    let across = relay_mesh::math::cross(UP, d);
    // ---- the hip that turns it
    m.on(&on("coxa")).of_stuff(Frame).hub(&Fr::at(c), 0.042, 0.118);
    let g = Fr::along(c, f, UP);
    m.of_stuff(Armor).shell(&g, &[(0.030, sect(0.032, 0.036, 0.038, 0.012, 2)), (0.070, sect(0.036, 0.040, 0.042, 0.014, 2)), (0.094, sect(0.030, 0.032, 0.034, 0.010, 2))], 0.005);
    for s in [-1f32, 1.] { m.of_stuff(Frame).plate(&Fr::face(add(f, mul(across, s * 0.028)), mul(across, s), UP), &cut(0.066, 0.062, 0.018), 0.012, 0.003) }
    // ---- up to the knee
    m.on(&on("femur"));
    m.of_stuff(Frame).hub(&Fr::face(f, across, UP), 0.030, 0.052);
    let g = Fr::along(f, t, UP);
    let l = len(sub(t, f));
    m.of_stuff(Frame).shell(&g, &[(0.014, sect(0.018, 0.024, 0.024, 0.008, 2)), (l * 0.5, sect(0.021, 0.026, 0.026, 0.009, 2)), (l - 0.016, sect(0.017, 0.022, 0.022, 0.007, 2))], 0.004);
    m.of_stuff(Armor).lined(&g, &[(0.044, sect(0.030, 0.038, 0.020, 0.013, 3)), (0.090, sect(0.038, 0.052, 0.022, 0.017, 3)), (l * 0.60, sect(0.036, 0.050, 0.022, 0.016, 3)), (l * 0.86, sect(0.027, 0.034, 0.018, 0.012, 3))], 0.005, &[l * 0.68], 0.0045);
    for s in [-1f32, 1.] {
        let q = g.side([s, 0., 0.], [s * 0.036, 0.012, l * 0.42]);
        m.of_stuff(Trim).panel(&q, &corners(0.050, 0.130, [0.012, 0.014, 0.014, 0.012]), 0.008, 0.0025, 0.008, -0.002);
        m.bolts(&q.go([0., 0., 0.008]), &[[0., -0.050], [0., 0.050]], 0.0038);
    }
    // ---- down to the foot
    m.on(&on("tibia"));
    m.of_stuff(Frame).hub(&Fr::face(t, across, UP), 0.037, 0.074);
    let h = Fr::along(t, a, d);
    let n = len(sub(a, t));
    m.of_stuff(Frame).shell(&h, &[(0.010, sect(0.020, 0.026, 0.026, 0.008, 2)), (n * 0.4, sect(0.020, 0.024, 0.024, 0.008, 2)), (n - 0.010, sect(0.013, 0.016, 0.016, 0.005, 2))], 0.004);
    m.of_stuff(Armor).lined(&h, &[(0.030, sect(0.030, 0.042, 0.010, 0.013, 3)), (0.085, sect(0.036, 0.056, 0.016, 0.016, 3)), (n * 0.44, sect(0.030, 0.044, 0.016, 0.014, 3)), (n * 0.76, sect(0.020, 0.027, 0.013, 0.009, 3))], 0.005, &[n * 0.30, n * 0.56], 0.0045);
    let q = h.side([0., 1., 0.], [0., 0.054, n * 0.17]);
    m.of_stuff(Trim).panel(&q.go([0., -0.030, -0.006]), &corners(0.038, 0.100, [0.010, 0.012, 0.012, 0.010]), 0.012, 0.004, 0.007, -0.002);
    m.of_stuff(Glow).plate(&q.go([0., -0.030, 0.003]), &cut(0.008, 0.052, 0.003), 0.0035, 0.001);
    m.ram(&format!("piston_lift_{i}_*"), (&on("coxa"), add(c, add(mul(d, 0.072), [0., 0., -0.052]))), (&on("femur"), g.p([0., -0.032, l * 0.40])), 0.0105);
    m.ram(&format!("piston_knee_{i}_*"), (&on("femur"), g.p([0., -0.030, l * 0.52])), (&on("tibia"), h.p([0., -0.028, n * 0.22])), 0.0100);
    m.on(&on("tibia")).cable(&[h.p([0.014, -0.022, n * 0.10]), h.p([0.017, -0.030, n * 0.35]), h.p([0.015, -0.024, n * 0.62]), h.p([0.010, -0.010, n * 0.84])], 0.0045);
    m.cable(&[h.p([-0.014, -0.022, n * 0.10]), h.p([-0.017, -0.030, n * 0.35]), h.p([-0.015, -0.024, n * 0.62]), h.p([-0.010, -0.010, n * 0.84])], 0.0045);
    // ---- the foot: a spike with a grip on it, and two spurs
    m.on(&on("foot"));
    m.of_stuff(Frame).hub(&Fr::face(a, across, UP), 0.020, 0.044);
    let tip = add(a, add(mul(d, 0.036), [0., 0., -a[2]]));
    let k = Fr::along(a, tip, d);
    let n = len(sub(tip, a));
    m.of_stuff(Armor).lined(&k, &[(0.016, sect(0.017, 0.022, 0.018, 0.007, 2)), (0.060, sect(0.022, 0.032, 0.022, 0.009, 2)), (n * 0.62, sect(0.016, 0.020, 0.016, 0.007, 2))], 0.004, &[0.046], 0.004);
    let end = Fr { o: [tip[0], tip[1], 0.], ..Fr::at([0.; 3]) };
    m.rub = 0.6;
    let lean = |z: f32| mul(d, -0.036 * z / a[2]);
    let r = |r: f32, z: f32| -> Vec<V3> { ring(r, 8).into_iter().map(|[x, y]| add(end.p([x, y, z]), lean(z))).collect() };
    m.of_stuff(Steel).rings(&[r(0.010, 0.022), r(0.017, 0.030), r(0.013, 0.095)], [true, true]);
    m.rub = 0.;
    m.of_stuff(Rubber).rings(&[r(0.010, 0.), r(0.015, 0.005), r(0.0155, 0.022), r(0.0125, 0.030)], [true, true]);
    for s in [-1f32, 1.] {
        let q = Fr::along(add(end.o, add(mul(across, s * 0.012), add(lean(0.075), [0., 0., 0.075]))), add(end.o, add(mul(across, s * 0.040), add(mul(d, 0.020), [0., 0., 0.018]))), d);
        m.of_stuff(Steel).turned_by(&q, &[[0.0085, 0.], [0.0075, 0.030], [0.0010, 0.066]], 5);
    }
}
