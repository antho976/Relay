//! A small flier: a hull between four ducted fans that tilt, an eye in a gimbal under its nose, a gun to either side of
//! that, legs that fold.

use super::kit::*;
use super::kit::Stuff::*;
use relay_mesh::math::{add, mul, unit, V3};

const AHEAD: V3 = [0., -1., 0.];
const UP: V3 = [0., 0., 1.];
const OUT: V3 = [1., 0., 0.];

/// The middle of its hull over the floor as it stands.
pub const HIGH: f32 = 0.215;

pub fn build(m: &mut Works, number: &str) {
    m.bone("root", "", [0.; 3]);
    m.bone("hull", "root", [0., 0., HIGH]);
    m.bone("gimbal", "hull", [0., -0.205, HIGH - 0.052]);
    m.bone("eye", "gimbal", [0., -0.205, HIGH - 0.092]);
    m.both(|m| {
        for (n, y) in [("front", -0.205), ("rear", 0.215)] {
            m.bone(&format!("duct_{n}_*"), "hull", [0.170, y * 0.86, HIGH + 0.012]);
            m.bone(&format!("rotor_{n}_*"), &format!("duct_{n}_*"), [0.300, y, HIGH + 0.020]);
            m.bone(&format!("gear_{n}_*"), "hull", [0.074, y * 0.52, HIGH - 0.052]);
        }
        m.bone("aerial_*", "hull", [0.046, 0.190, HIGH + 0.050]);
        m.bone("gun_*", "hull", [0.069, -0.030, HIGH - 0.066]);
        m.bone("barrel_*", "gun_*", [0.069, -0.108, HIGH - 0.090]);
    });
    hull(m, number);
    eye(m);
    m.both(|m| { gun(m); for n in ["front", "rear"] { duct(m, n); gear(m, n) } });
}

fn hull(m: &mut Works, number: &str) {
    m.on("hull");
    let f = Fr::face([0., 0.265, HIGH], AHEAD, UP);
    let s = |w, t, b, c| sect(w, t, b, c, 4);
    m.of_stuff(Frame).lined(&f, &[(0., s(0.050, 0.026, 0.030, 0.022)), (0.05, s(0.082, 0.040, 0.044, 0.03)), (0.24, s(0.096, 0.046, 0.050, 0.035)), (0.42, s(0.082, 0.038, 0.046, 0.03)), (0.52, s(0.048, 0.018, 0.034, 0.018))], 0.006, &[0.150, 0.330, 0.465], 0.003);
    // The upper shell in three, and the light at its seams.
    let top = |k: &[(f32, f32, f32)]| -> Vec<(f32, Vec<P2>)> { k.iter().map(|(z, w, t)| (*z, sect(*w, *t, -0.004, 0.042f32.min(w * 0.5), 6))).collect() };
    let nose = m.rounder(&top(&[(0.330, 0.108, 0.060), (0.420, 0.096, 0.050), (0.490, 0.074, 0.034), (0.535, 0.050, 0.018)]));
    m.of_stuff(Armor).lined(&f, &[top(&[(0.250, 0.108, 0.0620)]), nose].concat(), 0.005, &[0.300, 0.445], 0.0035);
    m.of_stuff(Trim).shell(&f, &top(&[(0.165, 0.106, 0.060), (0.205, 0.107, 0.0605), (0.240, 0.107, 0.0605)]), 0.004);
    m.of_stuff(Armor).lined(&f, &top(&[(-0.006, 0.060, 0.034), (0.040, 0.090, 0.050), (0.090, 0.102, 0.058), (0.155, 0.106, 0.0615)]), 0.005, &[0.070], 0.0035);
    m.glow([0., -0.0125, 0.]).shell(&f, &top(&[(0.156, 0.1025, 0.0575), (0.164, 0.1025, 0.0575)]), 0.0006);
    m.glow([0., 0.0125, 0.]).shell(&f, &top(&[(0.241, 0.1040, 0.0580), (0.249, 0.1040, 0.0580)]), 0.0006);
    // A battery that slides out behind, with its handle; what cools it.
    let b = Fr::face([0., 0.262, HIGH - 0.004], unit([0., 1., 0.]), UP);
    m.of_stuff(Trim).panel(&b, &cut(0.078, 0.036, 0.008), 0.022, 0.003, 0.006, -0.002);
    m.of_stuff(Steel).tube(&crate::forge::loft::curve(&[b.p([-0.026, 0., 0.020]), b.p([-0.022, 0., 0.036]), b.p([0.022, 0., 0.036]), b.p([0.026, 0., 0.020])], 4), |_| 0.0032, 8);
    let v = Fr::face([0., 0.150, HIGH + 0.0585], UP, AHEAD);
    m.of_stuff(Frame).louvres(&v, 0.082, 0.056, 6, 0.010);
    let t = Fr::face([0., -0.055, HIGH + 0.0605], unit([0., -0.02, 1.]), AHEAD);
    m.of_stuff(Trim).panel(&t.go([0., -0.010, -0.003]), &corners(0.076, 0.084, [0.012, 0.022, 0.022, 0.012]), 0.007, 0.002, 0.007, -0.0015);
    m.letters(&t.go([0., -0.012, 0.0025]), number, 0.034);
    if m.small() {
        // The nose: a sheet of its own over it with what it warns of, and a spine that joins the two lids.
        let q = Fr::face([0., -0.2030, HIGH + 0.0381], unit([0., -0.20, 1.]), AHEAD);
        m.of_stuff(Armor).panel(&q, &corners(0.070, 0.036, [0.008, 0.010, 0.010, 0.008]), 0.0072, 0.0012, 0.005, -0.001);
        m.stripes(&q.go([-0.019, 0.0, 0.0064]), 0.018, 0.009, 3);
        m.letters(&q.go([0.0095, -0.0040, 0.0064]).turn(2, 180.), "CAUTION", 0.0046);
        m.letters(&q.go([0.0095, 0.0040, 0.0064]).turn(2, 180.), "ROTORS", 0.0046);
        m.bolts(&q.go([0., 0., 0.0070]), &[[-0.0430, 0.], [0.0430, 0.]], 0.0020);
        // Under it, between its lamps: a lid with a grille, and a screw to either side.
        let e = Fr::face([0., -0.2540, HIGH - 0.0140], AHEAD, UP);
        m.of_stuff(Frame).panel(&e, &cut(0.046, 0.022, 0.004), 0.0045, 0.0010, 0.0035, -0.0008);
        m.slots(&e.go([0., 0., 0.0038]), 0.026, 0.0085, 7);
        m.bolts(&e.go([0., 0., 0.0037]), &[[-0.0165, 0.], [0.0165, 0.]], 0.0016);
        let j = Fr::face([0., -0.150, HIGH + 0.0500], unit([0., -0.15, 1.]), AHEAD);
        m.of_stuff(Frame).block(&j, [0.010, 0.052, 0.006], 0.0014);
        m.bolts(&j.go([0., 0., 0.0030]), &[[0., -0.020], [0., 0.020]], 0.0017);
    }
    // Belly.
    let rear = Fr::face([0., 0.150, HIGH - 0.043], [0., 0., -1.], AHEAD);
    m.of_stuff(Armor).panel(&rear, &cut(0.110, 0.150, 0.026), 0.012, 0.003, 0.010, 0.001);
    if m.small() {
        // What one sees of it overhead: a grille and its number on the sheet behind, a hatch in the middle, a bay for its sensors.
        m.bolts(&rear.go([0., 0., 0.0125]), &[[-0.034, -0.060], [0.034, -0.060], [-0.034, 0.060], [0.034, 0.060], [-0.0465, 0.], [0.0465, 0.]], 0.0026);
        m.of_stuff(Frame).louvres(&rear.go([0., -0.034, 0.011]), 0.056, 0.030, 5, 0.007);
        m.letters(&rear.go([0., 0.014, 0.0132]), number, 0.030);
        m.stripes(&rear.go([0., 0.046, 0.0132]), 0.044, 0.010, 5);
        let mid = Fr::face([0., 0.022, HIGH - 0.0475], [0., 0., -1.], AHEAD);
        m.of_stuff(Armor).panel(&mid, &cut(0.086, 0.074, 0.012), 0.0085, 0.0016, 0.007, -0.0012);
        m.hatch(&mid.go([-0.014, 0., 0.0070]), 0.036, 0.042);
        m.slots(&mid.go([0.022, 0., 0.0075]), 0.016, 0.030, 3);
        m.bolts(&mid.go([0., 0., 0.0085]), &[[-0.033, -0.030], [0.033, -0.030], [-0.033, 0.030], [0.033, 0.030]], 0.0022);
        let bay = Fr::face([0., -0.066, HIGH - 0.0465], [0., 0., -1.], AHEAD);
        m.of_stuff(Frame).panel(&bay, &cut(0.080, 0.062, 0.010), 0.0095, 0.0016, 0.006, -0.0016);
        for x in [-0.021f32, 0.021] {
            m.of_stuff(Steel).turned(&bay.go([x, 0.006, 0.0070]), &[[0.0125, 0.], [0.0125, 0.0040], [0.0112, 0.0052], [0.0092, 0.0052], [0.0092, 0.0020]]);
            m.lens(&bay.go([x, 0.006, 0.0080]), 0.0090, 0.006);
        }
        m.of_stuff(Trim).block(&bay.go([0., 0.006, 0.0088]), [0.010, 0.022, 0.004], 0.0012);
        m.bolts(&bay.go([0., 0., 0.0095]), &[[-0.031, -0.0225], [0.031, -0.0225]], 0.0022);
        m.print(&bay.go([0., -0.019, 0.0082]), "RANGE", 0.0050);
    }
    m.of_stuff(Frame).block(&Fr::at([0., -0.180, HIGH - 0.038]), [0.080, 0.086, 0.022], 0.008);
    m.both(|m| {
        m.on("hull");
        let q = Fr::face([0.0915, 0.020, HIGH - 0.018], unit([1., 0., -0.35]), UP);
        m.of_stuff(Armor).panel(&q, &corners(0.150, 0.036, [0.012, 0.008, 0.008, 0.012]), 0.009, 0.0025, 0.007, 0.001);
        m.bolts(&q.go([0., 0., 0.009]), &[[-0.060, 0.], [0.060, 0.]], 0.0028);
        m.stripes(&q.go([0., 0., 0.0095]), 0.060, 0.012, 5);
        m.grab(&Fr::face([0.086, 0.150, HIGH + 0.046], unit([0.8, 0., 0.7]), [0., 0., 1.]).turn(2, 0.), 0.040, 0.011, 0.0018);
        // Two lids before its number, each on hinges that are half on the lid and half on the hull, with a latch at its other end.
        let w = Fr::face([0.0275, -0.146, HIGH + 0.0492], unit([0., -0.15, 1.]), AHEAD);
        m.of_stuff(Armor).panel(&w, &corners(0.036, 0.046, [0.005, 0.009, 0.005, 0.005]), 0.0066, 0.0012, 0.005, -0.001);
        if m.small() {
            for x in [-0.010f32, 0.010] { m.of_stuff(Steel).drum(&Fr::face(w.p([x - 0.004, -0.0240, 0.0054]), w.x, w.z), 0.0021, 0.008, 0.0005); m.of_stuff(Frame).block(&w.go([x, -0.0240, 0.0032]), [0.0065, 0.011, 0.0054], 0.0008) }
            m.of_stuff(Frame).block(&w.go([0., 0.0225, 0.0045]), [0.012, 0.009, 0.0056], 0.0010);
            m.of_stuff(Steel).block(&w.go([0., 0.0205, 0.0076]), [0.007, 0.007, 0.0022], 0.0006);
            m.slots(&w.go([0., 0.000, 0.0057]), 0.018, 0.012, 4);
        }
        // What shuts the battery in: a latch over either end of it, and lines where its door is.
        let e = Fr::face([0.034, 0.2685, HIGH + 0.020], unit([0., 1., 0.3]), UP);
        m.of_stuff(Frame).block(&e, [0.016, 0.022, 0.012], 0.002);
        m.of_stuff(Steel).block(&e.go([0., -0.006, 0.007]), [0.010, 0.022, 0.004], 0.0012);
        // Steps up from the band to the roof before it, and what cools the drives in its flank.
        let v = Fr::face([0.1035, 0.075, HIGH + 0.026], unit([1., 0., 0.18]), UP);
        m.of_stuff(Frame).louvres(&v, 0.056, 0.022, 4, 0.006);
        let r = Fr::face([0.052, 0.055, HIGH + 0.0605], unit([0.10, 0., 1.]), AHEAD);
        m.of_stuff(Armor).panel(&r, &corners(0.052, 0.060, [0.012, 0.006, 0.006, 0.006]), 0.006, 0.0015, 0.007, -0.001);
        m.bolts(&r.go([0., 0., 0.0060]), &[[-0.021, -0.024], [0.021, -0.024], [-0.021, 0.024], [0.016, 0.020]], 0.0019);
        if m.small() {
            // Thin sheets laid along its flank, one before the band and one behind it.
            let nose = [(0.250, 0.108f32, 0.062f32), (0.330, 0.108, 0.060), (0.420, 0.096, 0.050), (0.490, 0.074, 0.034)].map(|(z, w, t)| (z, sect(w, t, -0.004, 0.042f32.min(w * 0.5), 5)));
            let hull = Fr::face([0., 0.265, HIGH], AHEAD, UP);
            m.of_stuff(Armor).clad(&hull, &nose, (0.312, 0.432), (4., 24.), 0.0046, 0.0014);
            m.studs(&[[0.08, 0.5], [0.92, 0.5]], 0.0022);
            let r = Fr::face([0.0215, 0.2365, HIGH + 0.0452], unit([0., 0.35, 1.]), AHEAD);
            m.of_stuff(Armor).panel(&r, &corners(0.031, 0.034, [0.004, 0.004, 0.010, 0.004]), 0.0064, 0.0012, 0.0045, -0.001);
            m.bolts(&r.go([0., 0., 0.0054]), &[[-0.0075, 0.0085], [0.0075, 0.0085]], 0.0016);
        }
        // Lamps at its nose.
        let l = Fr::face([0.050, -0.244, HIGH - 0.0095], unit([0.45, -1., -0.05]), UP);
        m.of_stuff(Frame).steps(&l, &cut(0.034, 0.016, 0.005), &[[0.001, -0.012], [0., -0.011], [0., 0.008], [0.002, 0.010], [0.003, 0.006]]);
        m.glow(mul(l.z, -0.014)).plate(&l.go([0., 0., 0.006]), &cut(0.027, 0.0095, 0.003), 0.002, 0.0006);
        // Aerials that lie back.
        let a = m.of("aerial_*");
        m.on("aerial_*").of_stuff(Frame).block(&Fr::at(a), [0.012, 0.022, 0.014], 0.003);
        m.of_stuff(Steel).tube(&[a, add(a, [0.010, 0.060, 0.090])], |t| 0.0024 - 0.0010 * t, 6);
        m.of_stuff(Rubber).drum(&Fr::face(add(a, [0.010, 0.060, 0.090]), unit([0.010, 0.060, 0.090]), OUT), 0.0034, 0.010, 0.001);
    });
}

fn eye(m: &mut Works) {
    let (g, e) = (m.of("gimbal"), m.of("eye"));
    m.on("gimbal").of_stuff(Frame).turned(&Fr::at(add(g, [0., 0., -0.010])), &[[0.030, 0.], [0.036, 0.004], [0.036, 0.016], [0.032, 0.020]]);
    // A fork, and the ball in it.
    for s in [-1f32, 1.] {
        let f = Fr::face([s * 0.040, e[1], e[2] + 0.018], [s, 0., 0.], UP);
        m.of_stuff(Armor).panel(&f, &[[-0.016, -0.030], [0.016, -0.030], [0.020, -0.010], [0.018, 0.026], [-0.018, 0.026], [-0.020, -0.010]], 0.008, 0.0016, 0.0045, -0.0016);
        m.of_stuff(Trim).block(&f.go([0., 0.010, 0.0062]), [0.018, 0.010, 0.0030], 0.0008);
        m.bolts(&f.go([0., 0., 0.0080]), &[[-0.0140, 0.0220], [0.0140, 0.0220]], 0.0016);
        m.of_stuff(Steel).drum(&f.go([0., -0.018, 0.006]), 0.009, 0.005, 0.001);
    }
    m.of_stuff(Frame).block(&Fr::at(add(g, [0., 0., -0.010])), [0.086, 0.030, 0.010], 0.003);
    m.on("eye").of_stuff(Armor);
    let f = Fr::face(e, AHEAD, UP);
    let n = 10;
    let ball: Vec<P2> = (0..=n).map(|i| { let a = (-82. + 118. * i as f32 / n as f32).to_radians(); [0.0370 * a.cos(), 0.0370 * a.sin()] }).collect();
    m.turned(&f, &ball);
    m.of_stuff(Trim).turned(&f, &[[0.0372, -0.006], [0.0385, -0.004], [0.0385, 0.004], [0.0372, 0.006]]);
    m.lens(&f.go([0., 0., 0.030]), 0.0215, 0.016);
    m.both(|m| { m.on("eye"); m.lens(&Fr::face(f.p([0.0230, 0.0200, 0.0230]), f.v(unit([0.42, 0.42, 1.])), UP), 0.0052, 0.006) });
}

/// One of its two guns: it hangs on a post that comes down out of the hull, its mouth ahead of the eye.
fn gun(m: &mut Works) {
    let (g, b) = (m.of("gun_*"), m.of("barrel_*"));
    m.on("hull").of_stuff(Frame).turned(&Fr::at([g[0], g[1], HIGH - 0.062]), &[[0.013, 0.], [0.0165, 0.002], [0.0165, 0.014], [0.0145, 0.018], [0.0145, 0.040]]);
    m.on("gun_*").of_stuff(Steel).drum(&Fr::at([g[0], g[1], b[2] + 0.010]), 0.0085, 0.052, 0.001);
    let f = Fr::face([g[0], 0.048, b[2]], AHEAD, UP);
    let s = |w, t, b| sect(w, t, b, 0.005, 2);
    m.of_stuff(Frame).lined(&f, &[(0., s(0.0105, 0.012, 0.012)), (0.014, s(0.0135, 0.015, 0.015)), (0.150, s(0.0135, 0.015, 0.014)), (0.164, s(0.0105, 0.011, 0.011))], 0.002, &[0.030], 0.0022);
    m.of_stuff(Armor).shell(&f, &[(0.040, s(0.0155, 0.0170, 0.004)), (0.050, s(0.0165, 0.0185, 0.005)), (0.120, s(0.0165, 0.0185, 0.005)), (0.138, s(0.0150, 0.0150, 0.003))], 0.0018);
    m.bolts(&f.side([1., 0., 0.], [0.0160, 0.006, 0.085]), &[[0., -0.028], [0., 0.028]], 0.0019);
    // Its magazine, and the lead that fires it.
    m.of_stuff(Trim).block(&f.go([0., -0.0225, 0.058]), [0.019, 0.024, 0.044], 0.003);
    m.of_stuff(Steel).block(&f.go([0., -0.0215, 0.082]), [0.010, 0.010, 0.006], 0.0012);
    m.of_stuff(Frame).block(&f.go([0., -0.017, 0.128]), [0.012, 0.012, 0.030], 0.002);
    m.glow([0., 0., -0.010]).block(&f.go([0.0, 0.0182, 0.070]), [0.0040, 0.0020, 0.014], 0.0005);
    let a = Fr::face([b[0], b[1] + 0.012, b[2]], AHEAD, UP);
    m.on("barrel_*").of_stuff(Steel).turned(&a, &[[0.0070, 0.], [0.0070, 0.052], [0.0058, 0.054], [0.0058, 0.162]]);
    m.of_stuff(Frame).turned(&a, &[[0.0059, 0.060], [0.0082, 0.062], [0.0082, 0.104], [0.0059, 0.106]]);
    if m.small() { for i in 0..4 { m.of_stuff(Dark).turned(&a.go([0., 0., 0.066 + 0.009 * i as f32]), &[[0.0083, 0.], [0.0086, 0.001], [0.0086, 0.004], [0.0083, 0.005]]) } }
    m.of_stuff(Frame).turned(&a, &[[0.0058, 0.150], [0.0100, 0.152], [0.0100, 0.160], [0.0080, 0.162], [0.0080, 0.167], [0.0100, 0.169], [0.0100, 0.181], [0.0092, 0.183], [0.0045, 0.183], [0.0045, 0.166]]);
    m.sooty(a.p([0., 0., 0.180]), 0.020);
}

fn duct(m: &mut Works, n: &str) {
    let (d, r) = (m.of(&format!("duct_{n}_*")), m.of(&format!("rotor_{n}_*")));
    let out = unit([r[0] - d[0], r[1] - d[1], 0.]);
    m.on("hull").of_stuff(Frame);
    // Out from the hull to where it tilts.
    let from = [0.070, d[1] * 0.92, HIGH + 0.006];
    m.shell(&Fr::along(from, d, UP), &[(0., sect(0.024, 0.014, 0.016, 0.006, 2)), (0.050, sect(0.020, 0.012, 0.013, 0.005, 2)), (0.098, sect(0.015, 0.011, 0.012, 0.005, 2))], 0.003);
    // Leads along it, and a clamp round its end.
    let across = relay_mesh::math::cross(UP, unit(relay_mesh::math::sub(d, from)));
    if m.small() {
        for (x, z) in [(0.013f32, 0.014f32), (0.006, 0.0165)] {
            let at = |t: f32, up: f32| add(mid(from, d, t), add(mul(across, x), [0., 0., up]));
            m.cable(&[at(0.10, z + 0.002), at(0.35, z), at(0.62, z - 0.002), at(0.80, z - 0.003)], 0.0021);
        }
        for t in [0.45f32, 0.72] { m.of_stuff(Steel).block(&Fr::along(mid(from, d, t), d, UP), [0.040 - 0.012 * t, 0.029 - 0.002 * t, 0.006], 0.0012) }
    }
    // The joint it tilts in: a hub between two cheeks.
    m.on("hull").of_stuff(Frame).block(&Fr::face(add(d, mul(out, -0.004)), out, UP), [0.036, 0.034, 0.010], 0.003);
    m.on(&format!("duct_{n}_*")).of_stuff(Frame).hub(&Fr::face(add(d, mul(out, 0.008)), out, UP), 0.0185, 0.022);
    m.of_stuff(Steel).drum(&Fr::face(add(d, mul(out, -0.018)), out, UP), 0.0145, 0.040, 0.002);
    let (rin, rout) = (0.1080, 0.1215);
    let c = Fr::at([r[0], r[1], r[2] - 0.028]);
    let k = m.seg(rout).max(if m.fine >= 0.9 { 56 } else if m.fine >= 0.6 { 36 } else { 8 });
    // A lipped ring, darker inside.
    let wall = |m: &mut Works, s: Stuff, p: &[P2]| { let rings: Vec<Vec<V3>> = p.iter().map(|[r, z]| ring(*r, k).into_iter().map(|[x, y]| c.p([x, y, *z])).collect()).collect(); m.of_stuff(s).rings(&rings, [false, false]) };
    wall(m, Armor, &[[rin + 0.003, -0.002], [rout - 0.004, -0.002], [rout, 0.002], [rout, 0.012], [rout - 0.0015, 0.0135], [rout - 0.0015, 0.0165], [rout, 0.018], [rout + 0.001, 0.044], [rout - 0.001, 0.051], [rout - 0.006, 0.055], [rin + 0.004, 0.055], [rin + 0.001, 0.052]]);
    wall(m, Dark, &[[rin + 0.001, 0.052], [rin, 0.044], [rin, 0.004], [rin + 0.003, -0.002]]);
    m.of_stuff(Trim).plate(&Fr::face(add([r[0], r[1], r[2] - 0.002], mul(out, -rout + 0.004)), mul(out, -1.), UP), &corners(0.062, 0.040, [0.010, 0.006, 0.006, 0.010]), 0.012, 0.003);
    // Screws round its lip, and what it is, in small print.
    if m.small() {
        for i in 0..8 { let a = (i as f32 + 0.5) / 8. * std::f32::consts::TAU; m.of_stuff(Steel).bolt(&Fr::face([r[0] + a.cos() * (rout - 0.0062), r[1] + a.sin() * (rout - 0.0062), r[2] + 0.0265], UP, AHEAD), 0.0024) }
        for i in [-1f32, 1.] {
            let a = out[1].atan2(out[0]) + i * 0.75;
            let w = [a.cos(), a.sin(), 0.];
            m.of_stuff(Frame).block(&Fr::face(add([r[0], r[1], r[2] - 0.004], mul(w, rout + 0.0015)), w, UP), [0.020, 0.046, 0.006], 0.0018);
            m.bolts(&Fr::face(add([r[0], r[1], r[2] - 0.004], mul(w, rout + 0.0045)), w, UP), &[[0., -0.017], [0., 0.017]], 0.0022);
        }
    }
    // Vanes that hold the motor.
    m.of_stuff(Frame);
    for i in 0..5 {
        let a = (i as f32 / 5.) * std::f32::consts::TAU + 0.3;
        let w = [a.cos(), a.sin(), 0.];
        let g = Fr::along(c.p([w[0] * 0.018, w[1] * 0.018, 0.012]), c.p([w[0] * (rin + 0.004), w[1] * (rin + 0.004), 0.012]), UP);
        m.shell(&g, &[(0., sect(0.0022, 0.012, 0.009, 0.001, 1)), (rin - 0.016, sect(0.0022, 0.010, 0.006, 0.001, 1))], 0.0006);
    }
    let around = if m.fine >= 0.9 { 26 } else { m.seg(0.023) };
    m.turned_by(&c, &[[0.0130, 0.0016], [0.0145, 0.], [0.020, 0.], [0.023, 0.003], [0.023, 0.023], [0.020, 0.026]], around);
    // Its light, in a housing on the rim.
    let l = Fr::face(add([r[0], r[1], r[2] + 0.004], mul(out, rout - 0.004)), out, UP);
    m.of_stuff(Frame).steps(&l, &cut(0.050, 0.018, 0.005), &[[0., 0.], [0., 0.009], [0.002, 0.011], [0.0045, 0.011], [0.0050, 0.0075]]);
    m.glow(mul(out, -0.009)).plate(&l.go([0., 0., 0.0070]), &cut(0.038, 0.0070, 0.002), 0.0022, 0.0006);
    m.on(&format!("rotor_{n}_*"));
    let h = Fr::at([r[0], r[1], r[2] + 0.001]);
    let round = if m.fine >= 0.9 { 30 } else { m.seg(0.0215) };
    m.of_stuff(Trim).turned_by(&h, &[[0.020, -0.004], [0.0215, -0.002], [0.0215, 0.009], [0.0205, 0.0135], [0.0180, 0.0178], [0.0140, 0.0212], [0.0090, 0.0234], [0.0040, 0.0243], [0., 0.0245]], round);
    let blades = 5;
    // Blades that twist as they go out; the other way round on every second one.
    let turn = if (n == "front") == m.right() { 1. } else { -1. };
    for i in 0..blades {
        let a = i as f32 / blades as f32 * std::f32::consts::TAU;
        let q = h.turn(2, a.to_degrees());
        let ts = [0., 0.18, 0.36, 0.54, 0.72, 0.86, 1.];
        let rings: Vec<Vec<V3>> = ts.iter().map(|t| {
            let t = *t;
            let r = 0.016 + (rin - 0.0025 - 0.016) * t;
            let w = 0.0125 * (1. + 0.75 * (t * 3.1).sin()) * (1. - 0.22 * t);
            let tilt = (40. - 25. * t).to_radians() * turn;
            let (s, c) = tilt.sin_cos();
            [[-1f32, 0.], [0., -0.04], [1., 0.], [0., 0.13]].iter().map(|[x, y]| { let (x, y) = (x * w, y * w); q.p([r, x * c - y * s + 0.004 * t * turn, 0.008 + x * s + y * c]) }).collect()
        }).collect();
        // Dark, for the eye not to be drawn to it, and a painted tip that shows how far it reaches.
        m.of_stuff(Dark).rings(&rings[..6], [true, true]);
        m.of_stuff(Trim).rings(&rings[5..], [true, true]);
    }
}

fn gear(m: &mut Works, n: &str) {
    let g = m.of(&format!("gear_{n}_*"));
    let y = if n == "front" { -1f32 } else { 1. };
    m.on(&format!("gear_{n}_*"));
    m.of_stuff(Frame).hub(&Fr::face(g, [0., 1., 0.], UP), 0.013, 0.026);
    let foot = [g[0] + 0.062, g[1] + y * 0.030, 0.0];
    let k = mid(g, foot, 0.55);
    let k = [k[0] + 0.014, k[1], k[2] + 0.004];
    m.of_stuff(Armor).shell(&Fr::along(g, k, AHEAD), &[(0.008, sect(0.007, 0.010, 0.010, 0.003, 2)), (0.040, sect(0.0085, 0.012, 0.012, 0.003, 2)), (relay_mesh::math::len(relay_mesh::math::sub(k, g)) + 0.004, sect(0.006, 0.008, 0.008, 0.002, 2))], 0.0015);
    if m.small() {
        // A sheet let into its outer side, and a strut under it.
        let a = Fr::along(g, k, AHEAD);
        let s = if a.x[0] > 0. { 1. } else { -1. };
        m.of_stuff(Trim).panel(&a.side([s, 0., 0.], [s * 0.0078, 0., 0.036]), &corners(0.013, 0.034, [0.003; 4]), 0.0030, 0.0008, 0.0025, -0.0006);
        m.of_stuff(Steel).tube(&[a.p([-s * 0.0100, 0.004, 0.012]), a.p([-s * 0.0100, 0.004, 0.050])], |t| if t < 0.5 { 0.0034 } else { 0.0020 }, 6);
        for z in [0.010f32, 0.052] { m.of_stuff(Frame).block(&a.go([-s * 0.0085, 0.004, z]), [0.010, 0.010, 0.007], 0.0012) }
    }
    m.rub = 0.5;
    m.of_stuff(Steel).tube(&[mid(g, k, 0.86), k, add(foot, [0., 0., 0.012])], |_| 0.0048, 8);
    m.rub = 0.;
    m.of_stuff(Rubber).steps(&Fr::at(foot), &sect(0.011, 0.020, 0.020, 0.008, 2), &[[0.003, 0.], [0., 0.003], [0., 0.009], [0.004, 0.015]]);
}
