//! A motorbike: a cradle of tubes round a twin with fins, a tank, a fork that steers, an arm that swings.

use super::gear::*;
use super::rig::{Rig, M};
use super::shell::*;
use std::f64::consts::{PI, TAU};

const FRONT: P = [0., -0.76, 0.325];
const REAR: P = [0., 0.70, 0.325];

/// A shell over an upright middle line: at each place along it how wide, its top, its foot.
fn pod(s: &mut Shell, l: &[(f64, f64, f64, f64)], k: f64, nu: usize, nv: usize) {
    let p: Vec<P> = l.iter().map(|q| [q.1, q.2, q.3]).collect();
    let y: Vec<P> = l.iter().map(|q| [q.0, 0., 0.]).collect();
    let at = |v: &[P], t: f64| { let c = curve(v, 8); let x = t * (c.len() - 1) as f64; let i = (x.floor() as usize).min(c.len() - 2); lerp(c[i], c[i + 1], x - i as f64) };
    let e = |x: f64| x.signum() * x.abs().powf(2. / k);
    s.grid(&|u, v| {
        let t = v.clamp(0., 1.);
        let (q, y) = (at(&p, t), at(&y, t)[0]);
        let a = u * TAU;
        let (top, foot) = (q[1], q[2]);
        [q[0] * e(a.cos()), y, (top + foot) / 2. - (top - foot) / 2. * e(a.sin())]
    }, nu, nv, true);
}

pub fn motorbike(b: &mut Rig) {
    let c = "chassis";
    b.bone(c, "root", [0., 0., 0.50], [0., 0., 1.]);
    let n = b.sides(12, 4);
    // ---- frame
    let head = [0., -0.455, 0.92];
    let rake = unit([0., -0.40, -1.]);
    b.pair(|b| {
        let s = b.on(c, M::Trim);
        // Two rails over the engine and two under it, from the neck to a plate at the arm's pivot.
        s.tube(&curve(&[[0.014, -0.452, 0.893], [0.055, -0.30, 0.86], [0.112, -0.05, 0.80], [0.122, 0.12, 0.70], [0.120, 0.205, 0.56], [0.118, 0.222, 0.455]], 7), &|_| 0.0165, n);
        s.tube(&curve(&[[0.012, -0.474, 0.856], [0.080, -0.365, 0.62], [0.115, -0.30, 0.38], [0.125, -0.20, 0.275], [0.125, 0.05, 0.262], [0.121, 0.18, 0.300], [0.118, 0.222, 0.365]], 7), &|_| 0.0155, n);
        s.tube(&curve(&[[0.118, 0.090, 0.728], [0.105, 0.32, 0.755], [0.090, 0.58, 0.800], [0.055, 0.76, 0.825]], 5), &|_| 0.0125, n);
        s.tube(&[[0.118, 0.232, 0.470], [0.111, 0.34, 0.615], [0.098, 0.470, 0.782]], &|_| 0.0115, n);
        let side = Frame { o: [0.; 3], x: [0., 1., 0.], y: [0., 0., 1.], z: [1., 0., 0.] };
        s.slab(&side, &round(&[(0.185, 0.335, 0.02), (0.245, 0.325, 0.02), (0.268, 0.385, 0.02), (0.258, 0.480, 0.02), (0.205, 0.505, 0.02), (0.180, 0.430, 0.02)], 3), 0.106, 0.130, 0.003);
        // Gussets at the neck, a cross tube, lugs for the dampers.
        s.slab(&Frame { o: [0.030, 0., 0.], x: [0., 1., 0.], y: [0., 0., 1.], z: [1., 0., 0.] }, &[[-0.468, 0.880], [-0.462, 0.805], [-0.395, 0.850], [-0.375, 0.880]], -0.003, 0.003, 0.001);
        for (y, z) in [(0.470, 0.775), (0.500, 0.780)] { s.block(&Frame::HERE, [0.092, y - 0.003, z - 0.030], [0.150, y + 0.003, z + 0.004], 0.001) }
        b.on(c, M::Steel).rod([0.142, 0.462, 0.757], [0.142, 0.508, 0.757], 0.0045, 6);
        b.on(c, M::Steel).stud([0.142, 0.463, 0.757], [0., -1., 0.], 0.0085, 6);
        // Hangers for the feet, bolted to the plate: a peg that folds, on its spring, in ribbed rubber.
        b.on(c, M::Metal).slab(&side, &round(&[(0.090, 0.328, 0.016), (0.135, 0.326, 0.016), (0.205, 0.362, 0.03), (0.252, 0.375, 0.012), (0.250, 0.402, 0.012), (0.224, 0.408, 0.02), (0.220, 0.452, 0.012), (0.198, 0.458, 0.012), (0.182, 0.408, 0.03), (0.135, 0.368, 0.02), (0.092, 0.364, 0.016)], 3), 0.131, 0.141, 0.003);
        for (y, z) in [(0.238, 0.389), (0.209, 0.443)] { b.on(c, M::Steel).stud([0.141, y, z], [1., 0., 0.], 0.0085, 6) }
        b.on(c, M::Metal).block(&Frame::at([0.150, 0.110, 0.346]), [-0.012, -0.016, -0.014], [0.014, 0.016, 0.014], 0.004);
        b.on(c, M::Steel).rod([0.158, 0.088, 0.346], [0.158, 0.132, 0.346], 0.0045, 8);
        let peg = Frame { o: [0.160, 0.110, 0.346], x: [0., 1., 0.], y: [0., 0., 1.], z: [1., 0., 0.] };
        b.on(c, M::Metal).turned(&peg, &[[0.008, 0.], [0.011, 0.006], [0.011, 0.020], [0.013, 0.022]], 12);
        b.on(c, M::Rubber).turned(&peg, &(0..8).flat_map(|i| { let z = 0.020 + 0.0105 * i as f64; [[0.0135, z], [0.0168, z + 0.002], [0.0168, z + 0.007], [0.0135, z + 0.009]] }).chain([[0.015, 0.106], [0.010, 0.109]]).collect::<Vec<_>>(), 14);
        b.on(c, M::Metal).turned(&Frame { o: [0.112, 0.225, 0.395], x: [0., 1., 0.], y: [0., 0., 1.], z: [1., 0., 0.] }, &[[0.030, 0.014], [0.030, 0.022], [0.024, 0.027], [0.014, 0.027], [0.012, 0.034], [0., 0.035]], 18);
    });
    b.on(c, M::Trim).rod([-0.10, 0.10, 0.742], [0.10, 0.10, 0.742], 0.011, n);
    b.on(c, M::Trim).rod([-0.095, 0.485, 0.776], [0.095, 0.485, 0.776], 0.010, n);
    // The lever that shifts on the left, its rod to the case; the brake's pedal on the right.
    b.on(c, M::Metal).swept(&curve(&[[0.146, 0.112, 0.312], [0.158, 0.050, 0.305], [0.168, -0.020, 0.320], [0.170, -0.055, 0.332]], 4), &|t| boxed(-0.0065 + 0.0015 * t, -0.005, 0.0065 - 0.0015 * t, 0.005, 0.003), [1., 0., 0.], false);
    b.on(c, M::Metal).turned(&Frame { o: [0.136, 0.112, 0.312], x: [0., 1., 0.], y: [0., 0., 1.], z: [1., 0., 0.] }, &[[0.013, 0.], [0.013, 0.018], [0.006, 0.020], [0., 0.020]], 14);
    b.on(c, M::Metal).block(&Frame::HERE, [0.128, 0.104, 0.314], [0.137, 0.120, 0.338], 0.003);
    b.on(c, M::Rubber).turned(&Frame { o: [0.166, -0.056, 0.332], x: [0., 1., 0.], y: [0., 0., 1.], z: [1., 0., 0.] }, &[[0.007, 0.], [0.0095, 0.003], [0.0095, 0.040], [0.007, 0.044]], 12);
    b.on(c, M::Steel).rod([0.151, 0.055, 0.312], [0.112, 0.072, 0.385], 0.0035, 8);
    b.on(c, M::Metal).swept(&curve(&[[-0.196, 0.125, 0.330], [-0.200, 0.050, 0.322], [-0.196, -0.030, 0.322], [-0.186, -0.075, 0.338]], 4), &|t| boxed(-0.008 + 0.002 * t, -0.005, 0.008 - 0.002 * t, 0.005, 0.003), [1., 0., 0.], false);
    b.on(c, M::Metal).rod([-0.140, 0.125, 0.330], [-0.204, 0.125, 0.330], 0.008, 12);
    b.on(c, M::Metal).block(&Frame::at([-0.190, -0.090, 0.346]).turn(0, -14.), [-0.024, -0.022, -0.003], [0.018, 0.018, 0.004], 0.002);
    for i in 0..4 { b.on(c, M::Metal).block(&Frame::at([-0.190, -0.090, 0.350]).turn(0, -14.), [-0.022, -0.018 + 0.0095 * i as f64, 0.], [0.016, -0.014 + 0.0095 * i as f64, 0.004], 0.001) }
    b.on(c, M::Trim).turned(&Frame::along(mad(head, rake, 0.085), mul(rake, -1.), [1., 0., 0.]), &[[0.030, 0.], [0.036, 0.004], [0.036, 0.022], [0.030, 0.026], [0.030, 0.145], [0.036, 0.149], [0.036, 0.167], [0.030, 0.171]], 20);
    // ---- tank and seat, a tail behind it
    let (nu, nv) = (b.sides(32, 4), b.sides(24, 4));
    pod(b.on(c, M::Paint), &[(-0.405, 0.035, 0.925, 0.850), (-0.385, 0.085, 0.965, 0.835), (-0.30, 0.142, 0.995, 0.812), (-0.18, 0.158, 0.996, 0.800), (-0.05, 0.142, 0.970, 0.790), (0.05, 0.108, 0.920, 0.785), (0.115, 0.078, 0.866, 0.785), (0.130, 0.035, 0.838, 0.800)], 2.7, nu, nv);
    // Its seam, its cap, pads for the knees.
    let f = Frame::along([0., -0.205, 0.9945], [0., 0.02, 1.], [1., 0., 0.]);
    b.on(c, M::Metal).turned(&f, &[[0.041, -0.008], [0.041, 0.003], [0.036, 0.0075], [0.030, 0.0075], [0.028, 0.004], [0.014, 0.004], [0.013, 0.007], [0., 0.0075]], 28);
    for i in 0..6 { let a = TAU * i as f64 / 6.; b.on(c, M::Steel).stud(f.of([0.0335 * a.cos(), 0.0335 * a.sin(), 0.0074]), f.z, 0.0026, 6) }
    b.pair(|b| {
        let pad = |q: Q| { let y = q[0]; let z = q[1]; let w = 0.158 - 0.9 * (y + 0.17).powi(2) - 2.2 * (z - 0.885).powi(2) - if y > -0.05 { 0.16 * (y + 0.05) } else { 0. }; [w, y, z] };
        let edge = round(&[(-0.225, 0.850, 0.022), (-0.050, 0.838, 0.022), (-0.040, 0.910, 0.022), (-0.200, 0.936, 0.022)], 4);
        let l = Lay { step: 0.03, gap: 0., r: 0.003, deep: 0.006, out: 0.0025, ..Lay::default() };
        b.on(c, M::Rubber).panel(&pad, &edge, &[], &l);
        let rim: Vec<P> = walked(&super::car::drawn_in(&pad, &edge, 0.0045), 0.02).iter().map(|q| mad(pad(*q), way(&pad, *q), 0.0035)).collect();
        b.on(c, M::Rubber).swept(&rim, &|_| boxed(-0.0040, -0.0030, 0.0040, 0.0030, 0.0014), [1., 0., 0.], true);
        for i in 0..5 { let v = 0.14 + 0.18 * i as f64; let q = |u: f64| [mix(-0.200, -0.062, u) - 0.014 * v, mix(mix(0.858, 0.846, u), mix(0.926, 0.902, u), v)]; let line: Vec<P> = (0..=6).map(|k| { let q = q(k as f64 / 6.); mad(pad(q), way(&pad, q), 0.0030) }).collect(); b.on(c, M::Rubber).swept(&line, &|_| boxed(-0.0032, -0.0028, 0.0032, 0.0028, 0.0012), [1., 0., 0.], false) }
    });
    pod(b.on(c, M::Seat), &[(0.090, 0.070, 0.835, 0.800), (0.115, 0.095, 0.850, 0.790), (0.21, 0.122, 0.838, 0.778), (0.33, 0.130, 0.842, 0.786), (0.43, 0.116, 0.872, 0.806), (0.475, 0.108, 0.905, 0.820), (0.60, 0.096, 0.920, 0.838), (0.70, 0.070, 0.922, 0.858), (0.725, 0.03, 0.905, 0.868)], 3.2, nu, nv);
    // Seams stitched across it.
    for (y, w, z) in [(0.17, 0.112, 0.845), (0.24, 0.125, 0.8375), (0.31, 0.131, 0.8395), (0.38, 0.126, 0.854), (0.54, 0.104, 0.9145), (0.63, 0.092, 0.921)] { b.on(c, M::Seat).tube(&(0..=10).map(|i| { let a = PI * (0.12 + 0.76 * i as f64 / 10.); [w * a.cos().signum() * a.cos().abs().powf(0.62), y, z - 0.030 * (1. - a.sin().powf(0.62))] }).collect::<Vec<_>>(), &|_| 0.0026, 5) }
    pod(b.on(c, M::Paint), &[(0.52, 0.060, 0.838, 0.780), (0.60, 0.094, 0.848, 0.785), (0.72, 0.082, 0.872, 0.806), (0.80, 0.055, 0.880, 0.835), (0.825, 0.02, 0.872, 0.850)], 3., nu, nv / 2);
    let f = Frame { o: [0., 0.823, 0.852], x: [-1., 0., 0.], y: [0., 0., 1.], z: [0., 1., 0.] };
    b.on(c, M::Red).slab(&f, &round(&[(-0.050, -0.012, 0.01), (0.050, -0.012, 0.01), (0.042, 0.016, 0.01), (-0.042, 0.016, 0.01)], 3), -0.03, 0.010, 0.004);
    // Side covers under the seat, an air box between them.
    b.on(c, M::Trim).block(&Frame::at([0., 0.21, 0.665]), [-0.085, -0.11, -0.09], [0.085, 0.13, 0.085], 0.02);
    b.pair(|b| {
        let s = |q: Q| [0.118 + 0.018 * (1. - ((q[0] - 0.235) / 0.13).powi(2)) , q[0], q[1]];
        b.on(c, M::Paint).panel(&s, &round(&[(0.125, 0.600, 0.03), (0.305, 0.625, 0.03), (0.345, 0.735, 0.03), (0.160, 0.735, 0.04)], 4), &[], &Lay { step: 0.03, gap: 0., r: 0.004, deep: 0.018, ..Lay::default() });
        for q in [[0.165, 0.625], [0.300, 0.712]] { b.on(c, M::Steel).stud(s(q), [1., 0., 0.], 0.005, 6) }
    });
    // ---- engine: a case, two pots in a vee with fins, heads, pipes
    engine(b);
    plumbing(b);
    // ---- swinging arm, a back wheel, a chain
    b.bone("swingarm", c, [0., 0.225, 0.395], [1., 0., 0.]);
    b.pair(|b| {
        let s = b.on("swingarm", M::Metal);
        s.swept(&[[0.085, 0.225, 0.395], [0.100, 0.42, 0.372], [0.108, 0.62, 0.340], [0.108, 0.735, 0.325]], &|t| boxed(-0.015, -0.030 + 0.010 * t, 0.015, 0.030 - 0.010 * t, 0.007), [0., 0., 1.], false);
        s.block(&Frame::at([0.108, 0.725, 0.325]), [-0.018, -0.045, -0.026], [0.018, 0.045, 0.026], 0.006);
        b.on("swingarm", M::Steel).turned(&Frame { o: [0.125, 0.70, 0.325], x: [0., 1., 0.], y: [0., 0., 1.], z: [1., 0., 0.] }, &[[0.019, 0.], [0.019, 0.004], [0.016, 0.006], [0.016, 0.018], [0.013, 0.020]], 6);
        // A lug for the damper's foot, stays for the mudguard.
        b.on("swingarm", M::Metal).block(&Frame::HERE, [0.100, 0.585, 0.355], [0.128, 0.645, 0.392], 0.006);
        b.on("swingarm", M::Steel).rod([0.110, 0.615, 0.382], [0.166, 0.615, 0.382], 0.0065, 8);
        b.on("swingarm", M::Steel).stud([0.162, 0.615, 0.382], [1., 0., 0.], 0.0095, 6);
        for (to, y) in [([0.090, 0.968, 0.492], 0.735), ([0.094, 0.735, 0.655], 0.715)] {
            b.on("swingarm", M::Metal).tube(&curve(&[[0.128, y, 0.345], lerp([0.130, y, 0.345], to, 0.5), to], 3), &|_| 0.0048, 8);
            b.on("swingarm", M::Steel).stud(to, [1., 0., 0.], 0.007, 6);
        }
    });
    for (s, tag) in [(1., "l"), (-1., "r")] { shock(b, c, "swingarm", tag, [0.142 * s, 0.485, 0.757], [0.146 * s, 0.615, 0.382], 0.029) }
    b.on("swingarm", M::Metal).rod([-0.085, 0.30, 0.385], [0.085, 0.30, 0.385], 0.022, 14);
    b.on("swingarm", M::Steel).rod([-0.12, 0.70, 0.325], [0.12, 0.70, 0.325], 0.009, 10);
    let tyre_f = Wheel { r: 0.325, wide: 0.120, rim: 0.226, tread: Tread::Bike, kind: Rim::Cast, disc: 0. };
    let tyre_r = Wheel { wide: 0.155, ..tyre_f };
    b.bone("wheel_rear", "swingarm", REAR, [1., 0., 0.]);
    b.bone("fork", c, mad(head, rake, 0.), mul(rake, -1.));
    b.bone("slider", "fork", mad(head, rake, 0.30), mul(rake, -1.));
    b.bone("wheel_front", "slider", FRONT, [1., 0., 0.]);
    two(b, "rear", REAR, &tyre_r);
    two(b, "front", FRONT, &tyre_f);
    // Sprockets and the chain round them, on the left.
    let x = 0.082;
    let (a, ra, d, rd) = ([0.265 - 0.115, 0.395], 0.036, [REAR[1], REAR[2]], 0.098);
    sprocket(b.on(c, M::Steel), [x, a[0], a[1]], ra, 14);
    sprocket(b.on("wheel_rear", M::Steel), [x, d[0], d[1]], rd, 38);
    let mut line: Vec<Q> = arc(a[0], a[1], ra, 100., 262., 6);
    line.extend(arc(d[0], d[1], rd, -98., 80., 18));
    let line = walked(&line, 0.0159);
    let m = line.len() / 2 * 2;
    for i in 0..m {
        let (p, q) = (line[i], line[(i + 1) % line.len()]);
        let f = Frame::along([x, (p[0] + q[0]) / 2., (p[1] + q[1]) / 2.], [1., 0., 0.], [0., q[0] - p[0], q[1] - p[1]]);
        let w = if i % 2 == 0 { 0.0075 } else { 0.0052 };
        let s = b.on("swingarm", M::Steel);
        for z in [-w, w] { s.slab(&f, &[[-0.0115, 0.], [-0.009, -0.006], [0., -0.0045], [0.009, -0.006], [0.0115, 0.], [0.009, 0.006], [0., 0.0045], [-0.009, 0.006]], z - 0.0009, z + 0.0009, 0.) }
    }
    b.on("swingarm", M::Trim).slab(&Frame { o: [x, 0., 0.], x: [0., 1., 0.], y: [0., 0., 1.], z: [1., 0., 0.] }, &arc(d[0], d[1], rd + 0.030, 150., 62., 9).into_iter().chain(arc(d[0], d[1], rd + 0.012, 62., 150., 9)).collect::<Vec<_>>(), -0.016, 0.018, 0.003);
    // Mudguard on a hugger over the back wheel, lamps on stalks, a plate.
    guard(b.on("swingarm", M::Trim), [REAR[1], REAR[2]], 0.352, 0.092, -78., 18.);
    let f = Frame::along([0., 0.985, 0.62], [0., 1., 0.32], [1., 0., 0.]);
    b.on(c, M::Trim).swept(&[[0., 0.78, 0.835], [0., 0.90, 0.735], [0., 0.965, 0.62]], &|_| boxed(-0.035, -0.006, 0.035, 0.006, 0.004), [0., 0.6, 0.6], false);
    b.on(c, M::Trim).block(&f, [-0.107, -0.040, -0.006], [0.107, 0.040, 0.004], 0.002);
    super::car::plate(b, c, f.of([0., 0., 0.004]), f.z, 0.40);
    b.pair(|b| for (bone, at, z) in [(c, [0.045, 0.86, 0.775], 1.), ("fork", [0.075, -0.575, 0.865], -1.)] {
        b.on(bone, M::Trim).rod(at, add(at, [0.070, 0., 0.]), 0.006, 8);
        let f = Frame { o: add(at, [0.090, 0., 0.]), x: [1., 0., 0.], y: [0., 0., 1.], z: [0., z, 0.] };
        let e: Vec<Q> = [[0.010, -0.040], [0.018, -0.030], [0.022, -0.010], [0.022, 0.006]].to_vec();
        b.on(bone, M::Trim).turned(&f, &e, 14);
        b.on(bone, M::Amber).turned(&f, &[[0.021, 0.004], [0.020, 0.014], [0.012, 0.021], [0., 0.023]], 14);
    });
    front(b, head, rake);
    // Stand, down on its left when it is parked.
    b.bone("stand", c, [0.12, 0.10, 0.275], [0., 1., 0.]);
    b.on("stand", M::Trim).tube(&[[0.12, 0.10, 0.275], [0.20, 0.14, 0.15], [0.265, 0.17, 0.022]], &|_| 0.010, 8);
    b.on("stand", M::Trim).slab(&Frame::at([0.275, 0.175, 0.]), &round(&[(-0.03, -0.04, 0.015), (0.03, -0.04, 0.015), (0.03, 0.04, 0.015), (-0.03, 0.04, 0.015)], 3), 0.004, 0.016, 0.003);
    b.point("seat_rider", c, [0., 0.27, 0.85], [0.; 3]);
    b.point("seat_pillion", c, [0., 0.58, 0.92], [0.; 3]);
    b.point("foot_l", c, [0.23, 0.11, 0.36], [0.; 3]);
    b.point("foot_r", c, [-0.23, 0.11, 0.36], [0.; 3]);
}

/// A bike's wheel is whole about its middle: tyre, cast spokes seen from both sides, discs.
fn two(b: &mut Rig, name: &str, at: P, w: &Wheel) {
    let hub = if name == "front" { "slider".to_string() } else { "swingarm".to_string() };
    let bone = format!("wheel_{name}");
    let mut k = Rig::new(b.coarse);
    wheel(&mut k, name, at, w, false);
    k.bones.clear();
    // Only the tyre and its rim; the other face of the spokes as this one.
    b.put(&k, &Frame::HERE, [1.; 3]);
    let mut m = Shell::default();
    for (_, _, s) in k.parts.iter().filter(|p| p.1 == M::Metal) { m.add(s) }
    let f = Frame::axle(at);
    b.on(&bone, M::Metal).turned(&f, &[[0.030, -0.052], [0.036, -0.048], [0.036, -0.030], [0.028, -0.020], [0.028, 0.020], [0.036, 0.030], [0.036, 0.048], [0.030, 0.052]], 20);
    let n = b.sides(44, 4);
    let discs: &[f64] = if name == "front" { &[-1., 1.] } else { &[-1.] };
    let r = if name == "front" { 0.152 } else { 0.112 };
    for s in discs {
        let z = s * 0.062;
        let plane = Frame { o: f.of([0., 0., z]), x: f.x, y: f.y, z: f.z };
        // A disc with holes in it, on a carrier.
        let mut holes: Vec<Vec<Q>> = (0..24).map(|i| { let a = TAU * i as f64 / 24.; let q = r * (0.80 + 0.045 * (i % 3) as f64); disc(q * a.cos(), q * a.sin(), 0.0042, 5) }).collect();
        holes.push(disc(0., 0., r * 0.66, n / 2));
        b.on(&bone, M::Steel).plate(&plane, &(0..n).map(|i| { let a = TAU * i as f64 / n as f64; let q = r - 0.004 * ((a * 11.).cos() * 0.5 + 0.5).powi(2); [q * a.cos(), q * a.sin()] }).collect::<Vec<_>>(), &holes, 0.0045, 0.0006);
        for i in 0..6 { let a = TAU * i as f64 / 6.; let (p, q) = ([0.034 * a.cos(), 0.034 * a.sin()], [r * 0.70 * (a + 0.35).cos(), r * 0.70 * (a + 0.35).sin()]); b.on(&bone, M::Trim).swept(&[plane.of([p[0], p[1], -0.003]), plane.of([q[0], q[1], -0.003])], &|_| boxed(-0.008, -0.0025, 0.008, 0.0025, 0.001), f.z, false); b.on(&bone, M::Metal).turned(&plane.move_([q[0], q[1], -0.006]), &[[0.008, 0.], [0.008, 0.008], [0.004, 0.009]], 10) }
        // Its caliper.
        let (a0, a1) = if name == "front" { (18., 66.) } else { (60., 110.) };
        let o: Vec<Q> = arc(0., 0., r * 1.10, a0, a1, 6).into_iter().chain(arc(0., 0., r * 0.66, a1, a0, 6)).collect();
        for (u, v) in [(-0.026, -0.005), (0.006, 0.026)] { b.on(&hub, M::Second).slab(&plane, &o, u, v, 0.005) }
        let o: Vec<Q> = arc(0., 0., r * 1.14, a0 + 4., a1 - 4., 6).into_iter().chain(arc(0., 0., r * 1.04, a1 - 4., a0 + 4., 6)).collect();
        b.on(&hub, M::Second).slab(&plane, &o, -0.024, 0.024, 0.004);
    }
}

fn sprocket(s: &mut Shell, at: P, r: f64, teeth: usize) {
    let f = Frame { o: at, x: [0., 1., 0.], y: [0., 0., 1.], z: [1., 0., 0.] };
    let o: Vec<Q> = (0..teeth).flat_map(|i| [(-0.25, -0.0035), (-0.08, 0.0045), (0.08, 0.0045), (0.25, -0.0035)].map(|(d, q)| { let a = TAU * (i as f64 + d) / teeth as f64; [(r + q) * a.cos(), (r + q) * a.sin()] })).collect();
    let holes: Vec<Vec<Q>> = if r > 0.06 { (0..5).map(|i| { let a = TAU * i as f64 / 5.; disc(r * 0.66 * a.cos(), r * 0.66 * a.sin(), r * 0.20, 10) }).chain([disc(0., 0., r * 0.33, 14)]).collect() } else { vec![] };
    s.plate(&f, &o, &holes, 0.005, 0.0004);
}

/// Where the edge of a mudguard is, at an angle (0 up, less behind) and so far across it.
fn brim(at: Q, r: f64, w: f64, deg: f64, u: f64) -> P { let q = (90. - deg).to_radians(); let o = r - 0.030 * u.abs().powf(2.6); [u * w, at[0] - o * q.cos(), at[1] + o * q.sin()] }

/// A mudguard over a wheel, from one angle to another, with a bead pressed along its middle and its edge rolled.
fn guard(s: &mut Shell, at: Q, r: f64, w: f64, a: f64, e: f64) {
    let n = 22;
    let round = |t: f64| 1. - 0.35 * (2. * t - 1.).abs().powi(8);
    let across: [f64; 12] = [-1., -0.8, -0.55, -0.30, -0.15, -0.07, 0.07, 0.15, 0.30, 0.55, 0.8, 1.];
    let ring = |t: f64, g: f64| -> Vec<P> { across.iter().map(|u| brim(at, r + g + if u.abs() < 0.1 { 0.0045 } else { 0. }, w * round(t), mix(a, e, t), -*u)).collect() };
    let out: Vec<Vec<P>> = (0..=n).map(|i| ring(i as f64 / n as f64, 0.)).collect();
    let inn: Vec<Vec<P>> = (0..=n).map(|i| ring(i as f64 / n as f64, -0.003).into_iter().rev().collect()).collect();
    let all: Vec<Vec<P>> = out.iter().zip(&inn).map(|(a, b)| a.iter().chain(b).copied().collect()).collect();
    s.loft(&all.iter().rev().cloned().collect::<Vec<_>>(), true, [true; 2]);
    let side = |u: f64| -> Vec<P> { (0..=n).map(|i| { let t = i as f64 / n as f64; brim(at, r - 0.0015, w * round(t), mix(a, e, t), u) }).collect() };
    let mut edge = side(1.);
    edge.extend(side(-1.).into_iter().rev());
    edge.push(edge[0]);
    s.tube(&edge, &|_| 0.0036, 6);
}

fn engine(b: &mut Rig) {
    let c = "chassis";
    let m = M::Metal;
    let side = Frame { o: [0.; 3], x: [0., 1., 0.], y: [0., 0., 1.], z: [1., 0., 0.] };
    // Its case and gearbox, covers bolted on both sides.
    let o = round(&[(-0.215, 0.375, 0.08), (-0.10, 0.295, 0.06), (0.115, 0.290, 0.05), (0.195, 0.345, 0.05), (0.185, 0.455, 0.05), (0.03, 0.490, 0.03), (-0.18, 0.485, 0.05)], 4);
    b.on(c, m).slab(&side, &o, -0.095, 0.095, 0.012);
    for (sx, big, y) in [(1., 0.072, -0.115), (-1., 0.090, 0.045)] {
        let f = Frame { o: [sx * 0.095, y, 0.385], x: [0., sx, 0.], y: [0., 0., 1.], z: [sx, 0., 0.] };
        b.on(c, m).turned(&f, &[[big, -0.01], [big, 0.030], [big * 0.94, 0.040], [big * 0.80, 0.043], [big * 0.78, 0.038], [big * 0.42, 0.038], [big * 0.40, 0.043], [0., 0.044]], 32);
        for i in 0..7 { let a = TAU * i as f64 / 7.; b.on(c, M::Steel).stud(f.of([big * 0.875 * a.cos(), big * 0.875 * a.sin(), 0.041]), f.z, 0.0055, 6) }
        let f = Frame { o: [sx * 0.095, if sx > 0. { 0.10 } else { -0.13 }, 0.385], ..f };
        b.on(c, m).turned(&f, &[[0.055, -0.01], [0.055, 0.018], [0.048, 0.026], [0., 0.028]], 24);
    }
    b.on(c, m).block(&Frame::at([0., -0.02, 0.27]), [-0.075, -0.13, -0.02], [0.075, 0.11, 0.03], 0.012);
    for i in 0..7 { b.on(c, m).block(&Frame::at([0., -0.12 + 0.034 * i as f64, 0.253]), [-0.065, -0.003, -0.012], [0.065, 0.003, 0.012], 0.001) }
    // The pots: one leans forward, one back.
    for (k, lean) in [(-1., -34.), (1., 26.)] {
        let f = Frame::at([0., -0.055 + 0.035 * k, 0.445]).turn(0, -lean);
        b.on(c, m).turned(&f, &[[0.050, 0.], [0.050, 0.21]], 20);
        for i in 0..11 {
            let z = 0.030 + 0.0125 * i as f64;
            b.on(c, m).slab(&f, &round(&[(-0.078, -0.070, 0.026), (0.078, -0.070, 0.026), (0.078, 0.070, 0.026), (-0.078, 0.070, 0.026)], 4), z, z + 0.0042, 0.0012);
        }
        b.on(c, m).slab(&f, &boxed(-0.066, -0.060, 0.066, 0.060, 0.020), 0.168, 0.222, 0.006);
        for i in 0..4 { let z = 0.176 + 0.0125 * i as f64; b.on(c, m).slab(&f, &boxed(-0.080, -0.072, 0.080, 0.072, 0.024), z, z + 0.0042, 0.0012) }
        b.on(c, M::Trim).slab(&f, &boxed(-0.068, -0.046, 0.068, 0.046, 0.030), 0.220, 0.252, 0.010);
        for (x, y) in [(-0.052, -0.033), (0.052, -0.033), (0.052, 0.033), (-0.052, 0.033)] { b.on(c, M::Steel).turned(&f.move_([x, y, 0.250]), &[[0.007, 0.], [0.007, 0.006], [0.004, 0.0065]], 8) }
        b.on(c, M::Trim).tube(&curve(&[f.of([0.076, 0.02, 0.205]), f.of([0.115, 0.02, 0.215]), f.of([0.110, 0.02, 0.27]), [0.05, -0.02, 0.76]], 4), &|_| 0.0045, 6);
        // Its throat, and its pipe out and back along the right.
        let inn = f.of([0., -k * 0.075, 0.195]);
        b.on(c, M::Trim).tube(&curve(&[inn, add(inn, [0., -k * 0.04, 0.02]), [0., 0.02, 0.665]], 4), &|_| 0.024, 12);
        let p = f.of([-0.02, k * 0.070, 0.190]);
        let line = if k < 0. { vec![p, add(p, [-0.01, -0.055, -0.005]), [-0.075, -0.315, 0.545], [-0.135, -0.275, 0.375], [-0.150, -0.16, 0.305], [-0.155, 0.06, 0.292], [-0.162, 0.28, 0.317]] } else { vec![p, add(p, [-0.02, 0.055, 0.002]), [-0.105, 0.165, 0.560], [-0.150, 0.150, 0.460], [-0.158, 0.17, 0.385], [-0.165, 0.29, 0.365]] };
        let n = b.sides(14, 2);
        b.on(c, m).tube(&curve(&line, 7), &|_| 0.0205, n);
        b.on(c, M::Steel).turned(&Frame::along(p, sub(line[1], p), [1., 0., 0.]), &[[0.030, -0.004], [0.030, 0.006], [0.024, 0.010]], 14);
    }
    b.on(c, M::Trim).block(&Frame::at([0., 0.02, 0.69]), [-0.045, -0.06, -0.035], [0.045, 0.06, 0.03], 0.012);
    // Two mufflers, one over the other.
    for (y, z, long) in [(0.27, 0.317, 0.50), (0.29, 0.408, 0.42)] {
        let f = Frame::along([-0.168, y, z], [-0.05, 1., 0.10], [1., 0., 0.]);
        b.on(c, m).turned(&f, &[[0.0205, -0.01], [0.030, 0.04], [0.041, 0.075], [0.0425, 0.10], [0.0425, long - 0.04], [0.036, long - 0.005]], 24);
        mouth(b, c, &f.move_([0., 0., long + 0.012]), 0.030, 0.10);
        for z in [0.13, long - 0.07] { b.on(c, M::Steel).hoop(&f, &[[0.0425, z - 0.008], [0.0445, z - 0.007], [0.0445, z + 0.007], [0.0425, z + 0.008]], 24) }
        b.on(c, M::Trim).swept(&[f.of([0.02, 0.03, long * 0.72]), [-0.13, 0.43, 0.60]], &|_| boxed(-0.012, -0.003, 0.012, 0.003, 0.002), [1., 0., 0.], false);
    }
}

/// What feeds, cools and wires it: a cooler before the pots with its lines, pipes for oil up to the heads, a tap with a filter under
/// the tank, a loom along the frame, the clutch's cable, a horn, a box with fins that steadies the current.
fn plumbing(b: &mut Rig) {
    let c = "chassis";
    // A nut where a line ends.
    let nut = |b: &mut Rig, p: P, way: P, r: f64| b.on(c, M::Metal).turned(&Frame::along(p, way, [0.3, 0.8, 0.5]), &[[r * 0.8, -r], [r, -r * 0.9], [r, r * 0.6], [r * 0.7, r * 0.9], [r * 0.7, r * 1.8]], 6);
    let lean = Frame { o: [0., -0.392, 0.585], x: [1., 0., 0.], y: unit([0., -0.32, 0.95]), z: unit([0., -0.95, -0.32]) };
    for i in 0..11 { let y = mix(-0.048, 0.048, i as f64 / 10.); b.on(c, M::Trim).block(&lean, [-0.074, y - 0.0016, -0.012], [0.074, y + 0.0016, 0.012], 0.) }
    b.on(c, M::Steel).block(&lean, [-0.072, -0.046, -0.006], [0.072, 0.046, 0.006], 0.);
    for x in [-0.082, 0.082] { b.on(c, M::Trim).block(&lean, [x - 0.010, -0.056, -0.014], [x + 0.010, 0.056, 0.014], 0.005) }
    for y in [-0.053, 0.053] { b.on(c, M::Trim).block(&lean, [-0.080, y - 0.003, -0.014], [0.080, y + 0.003, 0.014], 0.001) }
    b.pair(|b| {
        b.on(c, M::Steel).block(&lean, [0.060, 0.030, -0.034], [0.078, 0.042, -0.010], 0.002);
        let p = lean.of([0.082, -0.056, 0.]);
        let l = curve(&[p, add(p, [0.002, 0.004, -0.030]), [0.100, -0.335, 0.450], [0.092, -0.260, 0.418], [0.078, -0.212, 0.412]], 6);
        b.on(c, M::Steel).tube(&l, &|_| 0.0068, 9);
        nut(b, p, [0., 0.15, -1.], 0.0095);
        nut(b, l[l.len() - 1], sub(l[l.len() - 2], l[l.len() - 1]), 0.0100);
    });
    for (l, e) in [([[0.086, -0.062, 0.470], [0.104, -0.070, 0.500], [0.103, -0.112, 0.560], [0.082, -0.172, 0.602]], [-1., 0., 0.]), ([[0.086, -0.040, 0.470], [0.104, -0.030, 0.505], [0.103, 0.012, 0.570], [0.082, 0.046, 0.612]], [-1., 0., 0.])] {
        b.on(c, M::Steel).tube(&curve(&l, 6), &|_| 0.0036, 7);
        nut(b, l[0], [0., 0., 1.], 0.0065);
        b.on(c, M::Metal).turned(&Frame::along(l[3], mul(e, -1.), [0., 0., 1.]), &[[0.0085, -0.006], [0.0085, 0.004], [0.0060, 0.005], [0.0060, 0.011], [0., 0.0115]], 6);
    }
    // The tap, a clear filter in the hose, on to the throats.
    b.on(c, M::Metal).block(&Frame::at([0.062, -0.005, 0.772]), [-0.010, -0.012, -0.018], [0.012, 0.012, 0.016], 0.003);
    b.on(c, M::Metal).block(&Frame::at([0.080, -0.005, 0.770]), [-0.003, -0.004, -0.022], [0.003, 0.004, 0.006], 0.002);
    let (f0, f1) = ([0.088, 0.018, 0.738], [0.086, 0.040, 0.700]);
    b.on(c, M::Rubber).tube(&curve(&[[0.064, -0.005, 0.752], [0.074, 0.000, 0.746], f0], 5), &|_| 0.0046, 7);
    b.on(c, M::Plate).turned(&Frame::along(f0, sub(f1, f0), [1., 0., 0.]), &[[0.004, -0.002], [0.0125, 0.004], [0.0125, 0.034], [0.004, 0.044]], 14);
    for z in [0.004, 0.034] { b.on(c, M::Trim).hoop(&Frame::along(f0, sub(f1, f0), [1., 0., 0.]), &[[0.0125, z - 0.002], [0.0135, z - 0.0015], [0.0135, z + 0.0015], [0.0125, z + 0.002]], 14) }
    b.on(c, M::Rubber).tube(&curve(&[f1, [0.082, 0.046, 0.684], [0.060, 0.040, 0.680], [0.044, 0.034, 0.684]], 5), &|_| 0.0046, 7);
    // The loom: out of the neck along the rail, tied to it, into the box under the seat; a branch down to the case.
    let l = curve(&[[0.030, -0.430, 0.872], [0.050, -0.300, 0.838], [0.100, -0.060, 0.778], [0.104, 0.080, 0.716], [0.092, 0.150, 0.700]], 8);
    b.on(c, M::Rubber).tube(&l, &|_| 0.0085, 8);
    for i in [5, 12, 19, 26] { if i + 1 < l.len() { b.on(c, M::Plate).hoop(&Frame::along(l[i], sub(l[i + 1], l[i]), [0., 0., 1.]), &[[0.0086, -0.0022], [0.0100, -0.0018], [0.0100, 0.0018], [0.0086, 0.0022]], 10) } }
    b.on(c, M::Rubber).tube(&curve(&[[0.102, 0.070, 0.720], [0.128, 0.120, 0.640], [0.132, 0.165, 0.540], [0.110, 0.150, 0.462]], 7), &|_| 0.0055, 7);
    // The clutch's cable down the front to an arm on the case, its screw and nut.
    let e = [0.128, -0.020, 0.470];
    b.on(c, M::Rubber).tube(&curve(&[[0.045, -0.462, 0.842], [0.098, -0.392, 0.690], [0.132, -0.315, 0.520], [0.138, -0.190, 0.484], [0.130, -0.075, 0.474]], 7), &|_| 0.0042, 7);
    b.on(c, M::Metal).rod([0.130, -0.078, 0.474], e, 0.0030, 8);
    b.on(c, M::Metal).block(&Frame::at(e), [-0.006, -0.006, -0.040], [0.004, 0.006, 0.008], 0.002);
    b.on(c, M::Steel).block(&Frame::HERE, [0.092, -0.082, 0.462], [0.138, -0.074, 0.486], 0.002);
    // What the case breathes out.
    b.on(c, M::Rubber).tube(&curve(&[[0.060, 0.130, 0.468], [0.066, 0.150, 0.520], [0.052, 0.190, 0.585]], 6), &|_| 0.0085, 9);
    // A horn under the neck, the box with fins low between the tubes.
    let h = Frame::along([0., -0.418, 0.735], [0., -0.94, -0.30], [1., 0., 0.]);
    b.on(c, M::Trim).turned(&h, &[[0.020, -0.028], [0.034, -0.012], [0.039, -0.006], [0.039, 0.004], [0.034, 0.006], [0.030, 0.003], [0.012, 0.004], [0.010, 0.010], [0., 0.011]], 22);
    b.on(c, M::Steel).block(&Frame::HERE, [-0.008, -0.415, 0.735], [0.008, -0.392, 0.790], 0.002);
    let g = Frame { o: [0., -0.322, 0.448], ..lean };
    b.on(c, M::Trim).block(&g, [-0.044, -0.034, -0.014], [0.044, 0.034, 0.002], 0.004);
    for i in 0..8 { let x = mix(-0.038, 0.038, i as f64 / 7.); b.on(c, M::Trim).block(&g, [x - 0.0018, -0.032, 0.], [x + 0.0018, 0.032, 0.016], 0.) }
    for y in [-0.030, 0.030] { b.on(c, M::Steel).rod(g.of([-0.095, y, -0.012]), g.of([0.095, y, -0.012]), 0.005, 7) }
}

/// All that steers: yokes, tubes, lamp, bars, clocks; and the sliders that go down with the wheel.
fn front(b: &mut Rig, head: P, rake: P) {
    let n = b.sides(16, 4);
    let top = mad(head, rake, -0.095);
    let low = mad(head, rake, 0.115);
    let ahead = unit(cross([1., 0., 0.], rake));
    let ahead = if ahead[1] > 0. { mul(ahead, -1.) } else { ahead };
    let set = 0.045;
    let on = |a: P, x: f64| add(mad(a, ahead, set), [x, 0., 0.]);
    let foot = { let d = sub(FRONT, on(head, 0.)); dot(d, rake) };
    for (p, h) in [(top, 0.012), (low, 0.017)] {
        let f = Frame { o: p, x: [1., 0., 0.], y: ahead, z: cross([1., 0., 0.], ahead) };
        b.on("fork", M::Metal).slab(&f, &round(&[(-0.125, 0.018, 0.02), (-0.03, -0.034, 0.02), (0.03, -0.034, 0.02), (0.125, 0.018, 0.02), (0.125, 0.076, 0.025), (0.03, 0.050, 0.03), (-0.03, 0.050, 0.03), (-0.125, 0.076, 0.025)], 4), -h, h, 0.004);
        b.on("fork", M::Steel).stud(mad(p, f.z, h * if f.z[2] > 0. { 1. } else { -1. }), if f.z[2] > 0. { f.z } else { mul(f.z, -1.) }, 0.016, 6);
    }
    b.pair(|b| {
        let x = 0.094;
        let f = Frame::along(on(head, x), rake, [1., 0., 0.]);
        // Upper tube, its lower half inside the slider.
        b.on("fork", M::Metal).turned(&f, &[[0.012, -0.125], [0.020, -0.122], [0.0205, -0.112], [0.0205, 0.52]], n);
        b.on("fork", M::Second).turned(&f, &[[0.009, -0.135], [0.009, -0.124]], 6);
        b.on("slider", M::Trim).turned(&f, &[[0.024, 0.355], [0.030, 0.360], [0.030, 0.378], [0.027, 0.384], [0.0265, foot - 0.06], [0.029, foot - 0.03], [0.026, foot + 0.030], [0.012, foot + 0.036]], n);
        b.on("slider", M::Steel).rod(add(FRONT, [x - 0.02, 0., 0.]), add(FRONT, [x + 0.034, 0., 0.]), 0.014, 12);
        b.on("slider", M::Trim).swept(&[f.of([0., 0., foot - 0.10]), add(FRONT, [0.075, 0.115, 0.115])], &|_| boxed(-0.012, -0.008, 0.012, 0.008, 0.003), [1., 0., 0.], false);
        // Ears that hold the lamp.
        let lamp = mad(mad(head, rake, 0.005), ahead, 0.150);
        b.on("fork", M::Trim).swept(&[f.of([-0.008, 0., 0.01]), add(lamp, [0.080, 0.02, 0.])], &|_| boxed(-0.014, -0.004, 0.014, 0.004, 0.002), [0., 0., 1.], false);
    });
    b.on("slider", M::Steel).rod(add(FRONT, [-0.09, 0., 0.]), add(FRONT, [0.09, 0., 0.]), 0.009, 10);
    // Its guard, slim, bolted to a bridge between the sliders, two stays a side down to the axle.
    let (at, gr, gw) = ([FRONT[1], FRONT[2]], 0.341, 0.062);
    guard(b.on("slider", M::Paint), at, gr, gw, -64., 40.);
    b.pair(|b| {
        let top = brim(at, gr - 0.012, gw, 2., 0.55);
        b.on("slider", M::Trim).swept(&curve(&[top, add(brim(at, gr, gw, 2., 1.), [0.006, 0., -0.004]), [0.084, FRONT[1] + 0.065, FRONT[2] + 0.235]], 4), &|_| boxed(-0.013, -0.0025, 0.013, 0.0025, 0.001), [0., 1., 0.], false);
        for d in [-52., -26.] {
            let to = add(brim(at, gr, gw, d, 1.), [0.004, 0., 0.006]);
            let from = add(FRONT, [0.088, 0.010, 0.012]);
            b.on("slider", M::Metal).tube(&curve(&[from, add(lerp(from, to, 0.35), [0.006, 0., 0.]), lerp(from, to, 0.85), to], 3), &|_| 0.0042, 7);
            b.on("slider", M::Steel).stud(to, [1., 0., 0.], 0.0068, 6);
        }
    });
    // Lamp.
    let o = mad(mad(head, rake, 0.005), ahead, 0.150);
    let f = Frame::along(o, [0., -1., -0.03], [1., 0., 0.]);
    let k = b.sides(32, 4);
    b.on("fork", M::Paint).hoop(&f, &[[0.0005, -0.1165], [0.022, -0.115], [0.050, -0.100], [0.074, -0.065], [0.084, -0.020], [0.086, 0.020]], k);
    b.on("fork", M::Metal).hoop(&f, &[[0.086, 0.012], [0.092, 0.016], [0.093, 0.028], [0.088, 0.036], [0.080, 0.034], [0.079, 0.020]], k);
    lantern(b, "fork", &f.move_([0., 0., 0.022]), 0.079);
    b.point("headlamp", "fork", f.of([0., 0., 0.06]), [90., 0., 0.]);
    // Clocks.
    for (x, r) in [(-0.048, 0.040), (0.048, 0.040)] {
        let g = Frame::along(add(mad(top, ahead, 0.085), [x, 0., 0.045]), [0., 0.45, 0.9], [1., 0., 0.]);
        b.on("fork", M::Metal).turned(&g, &[[r * 0.6, -0.045], [r * 0.95, -0.035], [r, 0.], [r * 1.05, 0.004], [r * 1.05, 0.012], [r * 0.95, 0.015]], 24);
        // Read from behind, so up is ahead.
        let right = unit(cross([0., -1., 0.], g.z));
        dial(b, "fork", &Frame { o: g.of([0., 0., 0.0152]), x: right, y: cross(g.z, right), z: g.z }, r * 0.95, if x > 0. { 0.16 } else { 0. });
    }
    // Bars, grips, levers, mirrors.
    let mid = mad(top, rake, -0.050);
    b.on("fork", M::Trim).tube(&curve(&[add(mid, [-0.375, 0.135, 0.060]), add(mid, [-0.24, 0.085, 0.066]), add(mid, [-0.13, 0.012, 0.038]), add(mid, [-0.06, 0., 0.]), add(mid, [0.06, 0., 0.]), add(mid, [0.13, 0.012, 0.038]), add(mid, [0.24, 0.085, 0.066]), add(mid, [0.375, 0.135, 0.060])], 5), &|_| 0.0110, n);
    b.pair(|b| {
        let (a, e) = (add(mid, [0.262, 0.0945, 0.066]), add(mid, [0.390, 0.141, 0.0592]));
        let g = Frame::along(a, sub(e, a), [0., 0., 1.]);
        let l = len(sub(e, a));
        let mut prof = vec![[0.012, -0.004], [0.021, -0.003], [0.021, 0.003]];
        for i in 0..9 { let z = 0.006 + (l - 0.02) * i as f64 / 9.; prof.extend([[0.0170, z], [0.0178, z + 0.003], [0.0178, z + 0.009], [0.0164, z + 0.0105]]) }
        prof.extend([[0.0165, l - 0.006], [0.019, l - 0.004], [0.019, l + 0.004], [0.013, l + 0.007]]);
        b.on("fork", M::Rubber).turned(&g, &prof, n);
        b.on("fork", M::Trim).block(&g.move_([0., 0., -0.035]), [-0.022, -0.020, -0.022], [0.022, 0.024, 0.018], 0.006);
        let p = add(a, [-0.030, -0.030, -0.002]);
        b.on("fork", M::Metal).swept(&curve(&[p, add(p, [0.04, -0.028, -0.004]), add(p, [0.12, -0.010, -0.006]), add(p, [0.175, 0.012, -0.004])], 4), &|t| boxed(-0.009 + 0.003 * t, -0.0045, 0.009 - 0.003 * t, 0.0045, 0.002), [0., 0., 1.], false);
        b.point("hand_l", "fork", lerp(a, e, 0.5), [0.; 3]);
        // Brake fluid's pot; a mirror on its stalk.
        b.on("fork", M::Trim).turned(&Frame::at(add(a, [-0.045, -0.030, 0.015])), &[[0.018, 0.], [0.018, 0.024], [0.021, 0.026], [0.021, 0.034], [0.016, 0.036]], 14);
        let q = add(a, [-0.012, -0.015, 0.018]);
        b.on("fork", M::Trim).tube(&curve(&[q, add(q, [0.02, -0.02, 0.07]), add(q, [0.09, -0.02, 0.145])], 4), &|_| 0.0050, 8);
        let f = Frame { o: add(q, [0.115, -0.018, 0.165]), x: [0.97, 0.24, 0.], y: [0., 0., 1.], z: [0.24, -0.97, 0.] };
        let oval: Vec<Q> = (0..24).map(|i| { let t = TAU * i as f64 / 24.; [0.066 * t.cos().signum() * t.cos().abs().powf(0.75), 0.040 * t.sin().signum() * t.sin().abs().powf(0.8)] }).collect();
        let ring = |k: f64, z: f64| -> Vec<P> { oval.iter().map(|o| f.of([o[0] * k, o[1] * k, z])).collect() };
        b.on("fork", M::Trim).loft(&[ring(0.94, -0.012), ring(1., -0.010), ring(1., 0.), ring(0.82, 0.018), ring(0.4, 0.026)], true, [false, true]);
        b.on("fork", M::Metal).loft(&[ring(0.93, -0.0115), ring(0.95, -0.0105)], true, [true, false]);
        // Hoses down to the brakes.
        b.on("fork", M::Trim).tube(&curve(&[add(a, [-0.045, -0.035, 0.012]), add(a, [-0.07, -0.13, -0.06]), [0.10, -0.62, 0.80], [0.106, -0.66, 0.60], [0.10, -0.64, 0.45]], 5), &|_| 0.0042, 6);
    });
}
