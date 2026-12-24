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
    m.bone("hull", "root", [0., 0., 0.56]);
    m.bone("abdomen", "hull", [0., 0.190, 0.585]);
    m.bone("head", "hull", [0., -0.262, 0.545]);
    m.both(|m| m.bone("jaw_*", "head", [0.060, -0.392, 0.470]));
    for (i, w) in ways(legs).iter().enumerate() {
        let i = i + 1;
        let (s, c) = w.to_radians().sin_cos();
        let d = [s, -c, 0.];
        // Longer to the front and the back, where they reach past the others.
        let k = 1. + 0.16 * (c.abs() - 0.35);
        let h = add([0.132 + 0.050 * s, -0.010 - c * 0.232, 0.545], mul(d, 0.03));
        let at = |r: f32, z: f32| [h[0] + d[0] * r * k, h[1] + d[1] * r * k, z];
        m.both(|m| {
            m.bone(&format!("coxa_{i}_*"), "hull", h);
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
    m.on("hull").of_stuff(Frame);
    let f = Fr::face([0., 0.215, 0.555], AHEAD, UP);
    let s = |w, t, b, c| sect(w, t, b, c, 3);
    m.lined(&f, &[(0., s(0.105, 0.062, 0.070, 0.04)), (0.05, s(0.150, 0.085, 0.092, 0.05)), (0.20, s(0.168, 0.092, 0.098, 0.05)), (0.36, s(0.150, 0.082, 0.088, 0.05)), (0.445, s(0.100, 0.058, 0.066, 0.04))], 0.010, &[0.10, 0.30], 0.008);
    // The plate over it, in two halves about a ridge.
    m.both(|m| {
        m.on("hull");
        let t = Fr::face([0.074, -0.004, 0.648], unit([0.42, 0., 1.]), AHEAD);
        m.of_stuff(Armor).panel(&t, &[[-0.066, -0.190], [0.040, -0.190], [0.082, -0.120], [0.090, 0.060], [0.050, 0.170], [-0.066, 0.205]], 0.022, 0.006, 0.016, 0.002);
        m.bolts(&t.go([0., 0., 0.022]), &[[-0.052, -0.176], [0.036, -0.174], [0.076, 0.052], [0.040, 0.156], [-0.052, 0.186]], 0.0055);
        m.of_stuff(Trim).panel(&t.go([0.010, -0.050, 0.020]), &corners(0.086, 0.150, [0.018, 0.018, 0.010, 0.010]), 0.010, 0.003, 0.012, -0.003);
        m.of_stuff(Frame).louvres(&t.go([0.010, -0.050, 0.026]), 0.058, 0.110, 6, 0.012);
        // Under it, where its legs are fed from.
        m.of_stuff(Armor).panel(&Fr::face([0.062, 0.000, 0.462], unit([0.30, 0., -1.]), AHEAD), &cut(0.110, 0.300, 0.030), 0.014, 0.004, 0.014, 0.001);
    });
    m.on("hull").of_stuff(Trim).shell(&Fr::face([0., 0.190, 0.672], AHEAD, UP), &[(0., sect(0.013, 0.004, 0.03, 0.004, 1)), (0.06, sect(0.017, 0.012, 0.03, 0.005, 1)), (0.30, sect(0.017, 0.012, 0.03, 0.005, 1)), (0.385, sect(0.010, 0.002, 0.03, 0.004, 1))], 0.004);
    // A dome that looks about, and its aerials.
    let t = Fr::at([0., 0.060, 0.676]);
    m.of_stuff(Frame).turned(&t, &[[0.040, 0.], [0.040, 0.014], [0.034, 0.020], [0.030, 0.020]]);
    m.of_stuff(Lens).turned(&t, &[[0.030, 0.018], [0.029, 0.028], [0.024, 0.038], [0.014, 0.045], [0., 0.047]]);
    m.both(|m| {
        m.on("hull");
        let a = [0.036, 0.135, 0.672];
        m.of_stuff(Frame).drum(&Fr::at(a), 0.010, 0.016, 0.002);
        let long = if m.right() { 0.20 } else { 0.12 };
        m.of_stuff(Steel).tube(&[a, add(a, [0.012, 0.030, long])], |t| 0.0036 - 0.0018 * t, 6);
    });
    m.on("hull").hose(&[[0.052, -0.170, 0.612], [0.046, -0.226, 0.628], [0.040, -0.270, 0.606]], 0.009);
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
    let s = |w, t, b, c| sect(w, t, b, c, 2);
    m.of_stuff(Frame).turned(&f.go([0., 0., -0.012]), &[[0.066, 0.], [0.070, 0.004], [0.070, 0.030], [0.064, 0.034]]);
    m.of_stuff(Frame).shell(&f, &[(0.010, s(0.078, 0.056, 0.056, 0.03)), (0.050, s(0.112, 0.070, 0.070, 0.04)), (0.120, s(0.110, 0.056, 0.074, 0.04)), (0.168, s(0.086, 0.030, 0.062, 0.03))], 0.007);
    // Brow over the eyes, in three plates and a ridge.
    m.of_stuff(Armor).lined(&f, &[(0.014, s(0.086, 0.066, -0.026, 0.024)), (0.055, s(0.124, 0.084, -0.024, 0.032)), (0.125, s(0.126, 0.074, -0.024, 0.030)), (0.196, s(0.104, 0.046, -0.024, 0.016))], 0.006, &[0.090], 0.006);
    let top = Fr::face(f.p([0., 0.0785, 0.086]), f.v([0., 1., 0.14]), f.v([0., 0., 1.]));
    m.of_stuff(Trim).panel(&top.go([0., 0., -0.001]), &[[-0.030, -0.052], [0.030, -0.052], [0.044, -0.018], [0.026, 0.044], [-0.026, 0.044], [-0.044, -0.018]], 0.009, 0.003, 0.009, -0.002);
    m.slots(&top.go([0., -0.020, 0.0062]), 0.040, 0.018, 5);
    let brow = Fr::face(f.p([0., 0.0600, 0.166]), f.v([0., 1., 0.40]), f.v([0., 0., 1.]));
    m.of_stuff(Frame).plate(&brow.go([0., 0., -0.003]), &cut(0.070, 0.026, 0.006), 0.008, 0.002);
    m.of_stuff(Glow).plate(&brow.go([0., 0., 0.0045]), &cut(0.044, 0.005, 0.0015), 0.0018, 0.0006);
    // The large eye in a housing of its own, and those round it.
    let e = Fr::face([0., f.o[1] - 0.186, h[2] - 0.020], unit([0., -1., -0.08]), UP);
    m.of_stuff(Frame).steps(&e.go([0., 0., -0.036]), &cut(0.100, 0.088, 0.024), &[[0.004, 0.], [0., 0.006], [0., 0.020], [0.010, 0.030]]);
    m.lens(&e, 0.035, 0.030);
    m.both(|m| {
        m.on("head");
        m.lens(&Fr::face([0.066, e.o[1] + 0.012, h[2] + 0.004], unit([0.46, -1., 0.04]), UP), 0.0190, 0.030);
        m.lens(&Fr::face([0.062, e.o[1] + 0.010, h[2] - 0.044], unit([0.42, -1., -0.16]), UP), 0.0125, 0.026);
        m.lens(&Fr::face([0.102, e.o[1] + 0.054, h[2] - 0.002], unit([1., -0.62, 0.04]), UP), 0.0140, 0.026);
        let c = Fr::face([0.108, f.o[1] - 0.076, h[2] - 0.036], unit([1., -0.08, -0.24]), UP);
        m.of_stuff(Armor).panel(&c, &corners(0.124, 0.062, [0.016, 0.010, 0.010, 0.026]), 0.013, 0.0035, 0.010, 0.001);
        m.bolts(&c.go([0., 0., 0.013]), &[[-0.048, 0.018], [0.048, 0.018]], 0.0040);
        m.slots(&c.go([0.006, -0.004, 0.014]), 0.044, 0.018, 4);
        // A jaw: an upper arm in a fork, and a toothed hook.
        let j = m.of("jaw_*");
        m.on("jaw_*").of_stuff(Frame).hub(&Fr::face(j, UP, AHEAD), 0.022, 0.052);
        let a = [j[0] + 0.040, j[1] - 0.052, j[2] - 0.012];
        let g = Fr::along(j, a, UP);
        m.of_stuff(Armor).shell(&g, &[(0.012, sect(0.015, 0.018, 0.018, 0.006, 2)), (0.040, sect(0.018, 0.020, 0.020, 0.007, 2)), (0.066, sect(0.012, 0.014, 0.014, 0.005, 2))], 0.003);
        m.of_stuff(Steel).drum(&Fr::face([a[0], a[1], a[2] - 0.019], UP, AHEAD), 0.0125, 0.038, 0.002);
        let hook: [V3; 6] = [[0., 0., 0.], [0.016, -0.036, -0.004], [0.010, -0.074, -0.010], [-0.014, -0.104, -0.016], [-0.036, -0.120, -0.020], [-0.050, -0.126, -0.022]];
        let line = crate::forge::loft::curve(&hook, if m.small() { 3 } else { 1 });
        let (last, n) = (line.len() - 1, if m.small() { 10 } else { 6 });
        let rings: Vec<Vec<V3>> = line.iter().enumerate().map(|(i, p)| {
            let t = i as f32 / last as f32;
            let w = unit(sub(line[(i + 1).min(last)], line[i.saturating_sub(1)]));
            let fr = Fr::face(add(a, *p), w, UP);
            // Thick at its back, thin where it cuts.
            let (r, d) = (0.0130 * (1. - 0.82 * t), 0.0150 * (1. - 0.80 * t));
            ring(1., n).into_iter().map(|[x, y]| fr.p([x * r * if x < 0. { 1.25 } else { 0.95 }, y * d * if x < 0. { 1. + 0.55 * x } else { 1. }, 0.])).collect()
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
    // Tilted up a little to its end; eight-sided, so that flat plates lie on it.
    let f = Fr::face([0., p[1] + 0.045, p[2]], unit([0., 1., 0.17]), UP);
    let form = [(0.0f32, 0.090f32, 0.070f32, 0.070f32), (0.10, 0.176, 0.132, 0.104), (0.25, 0.214, 0.172, 0.120), (0.41, 0.196, 0.160, 0.112), (0.53, 0.142, 0.112, 0.084), (0.61, 0.086, 0.064, 0.054)];
    let at = |z: f32| { let k = form.partition_point(|x| x.0 <= z).clamp(1, 5); let (a, b) = (form[k - 1], form[k]); let t = (z - a.0) / (b.0 - a.0); [a.1 + (b.1 - a.1) * t, a.2 + (b.2 - a.2) * t, a.3 + (b.3 - a.3) * t] };
    // Round it from low on its left over the top: seven corners of one section, `up` metres out.
    let around = |z: f32, up: f32| -> [V3; 6] {
        let [w, t, _] = at(z);
        let (w, t) = (w + up, t + up);
        [[w * 0.90, -0.052], [w, 0.006], [w * 0.62, t * 0.80], [w * 0.22, t], [-w * 0.22, t], [-w * 0.62, t * 0.80]].map(|[x, y]: P2| f.p([x, y, z]))
    };
    m.shell(&f, &form.map(|(z, w, t, b)| (z, sect(w * 0.80, t * 0.80, b, w * 0.40, 2))), 0.012);
    m.on("abdomen").of_stuff(Dark).shell(&f, &[(0.05, sect(0.10, 0.075, 0.08, 0.05, 2)), (0.06, sect(0.11, 0.08, 0.08, 0.05, 2))], 0.002);
    // Four rows of plates, each row a little over the next, with light in the gaps between them.
    let rows = [(0.022f32, 0.150f32), (0.166, 0.302), (0.319, 0.442), (0.458, 0.566)];
    for (i, (z0, z1)) in rows.into_iter().enumerate() {
        let (a, b) = (around(z0, 0.004), around(z1, 0.013));
        let back = f.v([0., 0., -1.]);
        // The top one, its middle let in.
        let (t, o) = Works::quad([a[3], b[3], b[4], a[4]].map(|p| p), back, 0.003);
        m.on("abdomen").of_stuff(if i == 1 { Trim } else { Armor }).panel(&t, &o, 0.020, 0.006, 0.014, if i == 1 { -0.003 } else { 0.002 });
        match i {
            0 => m.slots(&t.go([0., 0., 0.022]), 0.030, 0.034, 3),
            1 => m.letters(&t.go([0., 0.002, 0.017]), number, 0.046),
            2 => m.stripes(&t.go([-0.004, 0., 0.022]), 0.050, 0.020, 3),
            _ => m.bolts(&t.go([0., 0., 0.022]), &[[0., -0.028], [0., 0.028]], 0.0046),
        }
        m.both(|m| {
            m.on("abdomen");
            // Shoulder.
            let (q, o) = Works::quad([a[2], b[2], b[3], a[3]], back, 0.004);
            m.of_stuff(Armor).panel(&q, &o, 0.022, 0.007, 0.014, 0.002);
            let (w, h) = (o.iter().fold(0f32, |a, p| a.max(p[0].abs())), o.iter().fold(0f32, |a, p| a.max(p[1].abs())));
            m.bolts(&q.go([0., 0., 0.022]), &[[-w * 0.62, -h * 0.66], [w * 0.62, -h * 0.66], [w * 0.62, h * 0.66], [-w * 0.62, h * 0.66]].map(|[x, y]: P2| [x * 0.9, y]), 0.0040);
            if i == 1 { m.of_stuff(Frame).louvres(&q.go([0., 0., 0.016]), w * 1.0, h * 1.0, 5, 0.014) }
            if i == 2 { m.of_stuff(Armor).hatch(&q.go([0., 0., 0.023]), w * 0.9, h * 0.9) }
            // Side: hung lower, cut away toward the ground.
            let (q, o) = Works::quad([a[0], b[0], b[1], a[1]], back, 0.003);
            m.of_stuff(Trim).plate(&q.go([0., 0., -0.004]), &o, 0.014, 0.004);
            let (q, mut o) = Works::quad([a[1], b[1], b[2], a[2]], back, 0.004);
            if i == 3 { o = inset(&o, 0.002) }
            m.of_stuff(Armor).panel(&q, &o, 0.024, 0.007, 0.015, -0.003);
            let w = o.iter().fold(0f32, |a, p| a.max(p[0].abs()));
            if i == 0 || i == 2 { m.slots(&q.go([0., 0.010, 0.0225]), w * 0.8, 0.040, 5) }
            if i == 1 { m.print(&q.go([0., 0., 0.0225]).turn(2, 90.), "HV 400", 0.016) }
        });
        if i < 3 {
            let z = (z1 + rows[i + 1].0) / 2.;
            let [w, t, _] = at(z);
            m.on("abdomen").of_stuff(Glow).shell(&f, &[(z - 0.004, sect(w * 0.60, t * 0.985, 0., w * 0.40, 2)), (z + 0.004, sect(w * 0.60, t * 0.985, 0., w * 0.40, 2))], 0.001);
        }
    }
    m.on("abdomen").of_stuff(Armor);
    let u = Fr::face(f.p([0., -0.106, 0.27]), f.v([0., -1., 0.]), f.v([0., 0., -1.]));
    m.panel(&u, &corners(0.200, 0.300, [0.05, 0.05, 0.05, 0.05]), 0.020, 0.006, 0.018, 0.002);
    // What drives it: an outlet between fins at the end.
    let e = f.go([0., 0.004, 0.590]);
    m.of_stuff(Frame).turned(&e, &[[0.060, -0.02], [0.066, 0.], [0.066, 0.014], [0.058, 0.020], [0.058, 0.032], [0.052, 0.060], [0.046, 0.060], [0.040, 0.030]]);
    m.of_stuff(Glow).turned(&e, &[[0.041, 0.030], [0.030, 0.034], [0., 0.036]]);
    m.both(|m| {
        m.on("abdomen");
        let g = f.go([0.090, 0.050, 0.520]).turn(2, -38.);
        m.of_stuff(Trim).plate(&g.side([0., -1., 0.], [0., 0.004, 0.05]), &[[-0.012, -0.055], [0.060, -0.010], [0.060, 0.050], [0.020, 0.066], [-0.012, 0.050]], 0.009, 0.003);
        let (b, a) = (m.of("hull"), m.of("abdomen"));
        m.ram("piston_back_*", ("hull", add(b, [0.108, 0.150, 0.034])), ("abdomen", add(a, [0.128, 0.118, 0.040])), 0.0115);
    });
}

fn leg(m: &mut Works, i: usize) {
    let [c, f, t, a] = ["coxa", "femur", "tibia", "foot"].map(|n| m.of(&format!("{n}_{i}_*")));
    let on = |n: &str| format!("{n}_{i}_*");
    // Its plane stands upright; the hinges go across it.
    let d = unit([f[0] - c[0], f[1] - c[1], 0.]);
    let across = relay_mesh::math::cross(UP, d);
    // ---- what holds it to the hull, and the hip that turns it
    m.on("hull").of_stuff(Frame).tube(&[[c[0] * 0.40, c[1] * 0.86, c[2] - 0.004], [c[0], c[1], c[2]]], |_| 0.032, 8);
    m.on(&on("coxa")).of_stuff(Frame).hub(&Fr::at(c), 0.050, 0.136);
    let g = Fr::along(c, f, UP);
    m.of_stuff(Armor).shell(&g, &[(0.030, sect(0.0429, 0.0482, 0.0509, 0.0161, 2)), (0.070, sect(0.0482, 0.0536, 0.0563, 0.0188, 2)), (0.094, sect(0.0402, 0.0429, 0.0456, 0.0134, 2))], 0.005);
    for s in [-1f32, 1.] { m.of_stuff(Frame).plate(&Fr::face(add(f, mul(across, s * 0.036)), mul(across, s), UP), &cut(0.086, 0.080, 0.022), 0.014, 0.004) }
    // ---- up to the knee
    m.on(&on("femur"));
    m.of_stuff(Frame).hub(&Fr::face(f, across, UP), 0.038, 0.068);
    let g = Fr::along(f, t, UP);
    let l = len(sub(t, f));
    m.of_stuff(Frame).shell(&g, &[(0.014, sect(0.0241, 0.0322, 0.0322, 0.0107, 2)), (l * 0.5, sect(0.0281, 0.0348, 0.0348, 0.0121, 2)), (l - 0.016, sect(0.0228, 0.0295, 0.0295, 0.0094, 2))], 0.004);
    let sh = vec![(0.044, sect(0.0402, 0.0509, 0.0268, 0.0174, 3)), (0.090, sect(0.0509, 0.0697, 0.0295, 0.0228, 3)), (l * 0.60, sect(0.0482, 0.0670, 0.0295, 0.0214, 3)), (l * 0.86, sect(0.0362, 0.0456, 0.0241, 0.0161, 3))];
    m.of_stuff(Armor).lined(&g, &sh, 0.005, &[l * 0.68], 0.0045);
    if m.small() {
        let c = m.of_stuff(Armor).clad(&g, &sh, (0.062, l * 0.63), (50., 130.), 0.007, 0.0024);
        m.slots(&c.go([0., 0.020, 0.0004]), 0.040, 0.026, 5);
        m.bolts(&c, &[[-0.020, -0.052], [0.020, -0.052]], 0.0036);
        m.of_stuff(Frame).clad(&g, &sh, (0.060, l * 0.62), (222., 318.), 0.005, 0.002);
    }
    for s in [-1f32, 1.] {
        let q = g.side([s, 0., 0.], [s * 0.0495, 0.018, l * 0.42]);
        m.of_stuff(Trim).panel(&q, &corners(0.064, 0.150, [0.016, 0.018, 0.018, 0.016]), 0.010, 0.003, 0.010, -0.002);
        m.bolts(&q.go([0., 0., 0.010]), &[[0., -0.062], [0., 0.062]], 0.0044);
    }
    // ---- down to the foot
    m.on(&on("tibia"));
    m.of_stuff(Frame).hub(&Fr::face(t, across, UP), 0.047, 0.098);
    let h = Fr::along(t, a, d);
    let n = len(sub(a, t));
    m.of_stuff(Frame).shell(&h, &[(0.010, sect(0.0268, 0.0348, 0.0348, 0.0107, 2)), (n * 0.4, sect(0.0268, 0.0322, 0.0322, 0.0107, 2)), (n - 0.010, sect(0.0174, 0.0214, 0.0214, 0.0067, 2))], 0.004);
    let sh = vec![(0.030, sect(0.0402, 0.0563, 0.0134, 0.0174, 3)), (0.085, sect(0.0482, 0.0750, 0.0214, 0.0214, 3)), (n * 0.44, sect(0.0402, 0.0590, 0.0214, 0.0188, 3)), (n * 0.76, sect(0.0268, 0.0362, 0.0174, 0.0121, 3))];
    m.of_stuff(Armor).lined(&h, &sh, 0.005, &[n * 0.30, n * 0.56], 0.0045);
    if m.small() {
        // Shin: a plate down either side, one below them round its front, and rings where the lower leg slides in.
        for a in [(-20f32, 56f32), (124., 200.)] {
            let c = m.of_stuff(Armor).clad(&h, &sh, (0.075, n * 0.42), a, 0.006, 0.0022);
            m.bolts(&c, &[[0., -0.060], [0., 0.060]], 0.0036);
        }
        let c = m.of_stuff(Armor).clad(&h, &sh, (n * 0.45, n * 0.545), (30., 150.), 0.006, 0.0022);
        m.slots(&c, 0.034, 0.018, 4);
        m.of_stuff(Trim).clad(&h, &sh, (n * 0.60, n * 0.70), (20., 160.), 0.004, 0.0015);
        for z in [0.79f32, 0.835] { m.of_stuff(Steel).pipe(&h.go([0., 0., n * z]), 0.0285, 0.018, 0.012, 0.003) }
    }
    let q = h.side([0., 1., 0.], [0., 0.0745, n * 0.17]);
    m.of_stuff(Trim).panel(&q.go([0., -0.030, -0.006]), &corners(0.050, 0.118, [0.012, 0.016, 0.016, 0.012]), 0.012, 0.004, 0.007, -0.002);
    m.of_stuff(Glow).plate(&q.go([0., -0.030, 0.003]), &cut(0.008, 0.052, 0.003), 0.0035, 0.001);
    // A guard over the knee, and a fin behind the shin.
    let kn = Fr::face(add(t, add(mul(d, 0.040), [0., 0., 0.034])), unit(add(mul(d, 1.), [0., 0., 0.8])), UP);
    m.of_stuff(Armor).panel(&kn, &[[-0.026, -0.052], [0.026, -0.052], [0.042, -0.014], [0.036, 0.034], [0.018, 0.052], [-0.018, 0.052], [-0.036, 0.034], [-0.042, -0.014]], 0.016, 0.005, 0.010, 0.002);
    m.bolts(&kn.go([0., 0., 0.018]), &[[0., -0.034], [0., 0.032]], 0.0044);
    m.ram(&format!("piston_lift_{i}_*"), (&on("coxa"), add(c, add(mul(d, 0.074), [0., 0., -0.064]))), (&on("femur"), g.p([0., -0.040, l * 0.40])), 0.0135);
    m.ram(&format!("piston_knee_{i}_*"), (&on("femur"), g.p([0., -0.046, l * 0.10])), (&on("tibia"), h.p([0., -0.040, n * 0.115])), 0.0125);
    m.on(&on("tibia")).cable(&[h.p([0.019, -0.030, n * 0.10]), h.p([0.023, -0.040, n * 0.35]), h.p([0.020, -0.032, n * 0.62]), h.p([0.010, -0.010, n * 0.84])], 0.0045);
    m.cable(&[h.p([-0.019, -0.030, n * 0.10]), h.p([-0.023, -0.040, n * 0.35]), h.p([-0.020, -0.032, n * 0.62]), h.p([-0.010, -0.010, n * 0.84])], 0.0045);
    // ---- the foot: a spike with a grip on it, and two spurs
    m.on(&on("foot"));
    m.of_stuff(Frame).hub(&Fr::face(a, across, UP), 0.026, 0.058);
    let tip = add(a, add(mul(d, 0.036), [0., 0., -a[2]]));
    let k = Fr::along(a, tip, d);
    let n = len(sub(tip, a));
    m.of_stuff(Armor).lined(&k, &[(0.016, sect(0.0228, 0.0295, 0.0241, 0.0094, 2)), (0.060, sect(0.0295, 0.0429, 0.0295, 0.0121, 2)), (n * 0.62, sect(0.0214, 0.0268, 0.0214, 0.0094, 2))], 0.004, &[0.046], 0.004);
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
