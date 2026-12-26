//! A lorry: a cab that tips forward over its engine, a frame of two beams, and a box behind it with doors.

use super::car::{bars, drawn_in, glaze, plate};
use super::fit::*;
use super::gear::*;
use super::rig::{Rig, M};
use super::shell::*;

/// The cab's skin: walls standing on a rounded plan, leaning a little in over the windscreen.
struct Cab { w: Wrap }

const HALF: f64 = 1.16;
const NOSE: f64 = -3.62;
const BACK: f64 = -1.86;
/// Where its front axle is, behind the steps.
const FRONT: f64 = -2.10;

impl Cab {
    fn new() -> Cab {
        let plan: [Q; 10] = [[0., NOSE], [0.45, NOSE + 0.005], [0.85, NOSE + 0.045], [1.06, NOSE + 0.15], [HALF - 0.01, NOSE + 0.34], [HALF, NOSE + 0.62], [HALF, NOSE + 0.95], [HALF, NOSE + 1.30], [HALF, BACK - 0.12], [HALF, BACK]];
        // (up, back at the nose, in at the sides)
        let rows: [(f64, f64, f64); 14] = [(0.62, 0.03, 0.02), (0.90, 0.0, 0.), (1.20, 0.0, 0.), (1.50, 0.004, 0.), (1.66, 0.015, 0.), (1.76, 0.035, 0.004), (2.05, 0.105, 0.012), (2.35, 0.185, 0.024), (2.58, 0.250, 0.036), (2.72, 0.300, 0.052), (2.82, 0.40, 0.095), (2.87, 0.56, 0.20), (2.895, 0.80, 0.50), (2.905, 1.05, 1.16)];
        let net = rows.iter().map(|(z, back, inn)| plan.iter().enumerate().map(|(i, p)| {
            let front = 1. - ease(0., 5., i as f64);
            let k = 1. - inn / HALF;
            [p[0] * k, p[1] + back * front + if *inn > 0.09 { (inn / HALF) * 0.75 * (1. - front) * if i < 9 { 1. } else { 0. } * 0.4 } else { 0. }, *z]
        }).collect()).collect();
        Cab { w: Wrap::new(Net::new(net, [true, false]), 6., 3.) }
    }
    fn at(&self, q: Q) -> P { let p = self.w.at([q[0].abs(), q[1]]); if q[0] < 0. { [-p[0], p[1], p[2]] } else { p } }
    fn side(&self, y: f64, z: f64) -> Q { self.w.seen([1, 2], [y, z], &|p| p[0] > 0.98 && p[2] < 2.85) }
    fn nose(&self, x: f64, z: f64) -> Q { let q = self.w.seen([0, 2], [x.abs(), z], &|p| p[1] < NOSE + 0.75 && p[2] < 2.85); [q[0] * if x < 0. { -1. } else { 1. }, q[1]] }
}

fn mirrored(l: &[Q]) -> Vec<Q> { l.iter().chain(l.iter().rev().filter(|q| q[0].abs() > 1e-6).map(|q| [-q[0], q[1]]).collect::<Vec<_>>().iter()).copied().collect() }

pub fn lorry(b: &mut Rig) {
    let c = "chassis";
    b.bone(c, "root", [0., 0., 0.85], [0., 0., 1.]);
    let k = Cab::new();
    let skin = |q: Q| k.at(q);
    b.bone("cab", c, [0., NOSE + 0.12, 0.72], [1., 0., 0.]);
    let l = b.lay(0.10);
    // ---- cab: a screen, a face under it, doors, corners, a roof
    let (z0, z1) = (1.74, 2.60);
    let sx = 0.985;
    let screen = round(&[(-k.nose(sx, z0)[0], k.nose(0., z0)[1], 0.06), (k.nose(sx, z0)[0], k.nose(0., z0)[1], 0.06), (k.nose(sx - 0.05, z1)[0], k.nose(0., z1)[1], 0.08), (-k.nose(sx - 0.05, z1)[0], k.nose(0., z1)[1], 0.08)], 4);
    let door = |z: f64| [k.side(NOSE + 0.60, z), k.side(NOSE + 1.50, z)];
    let (d0, d1) = (1.14, 2.70);
    let (dl, dh) = (k.side(NOSE + 1.0, d0)[1], k.side(NOSE + 1.0, d1)[1]);
    let dq = round(&[(door(1.2)[0][0], dl, 0.05), (door(1.2)[1][0], dl, 0.05), (door(1.2)[1][0], dh, 0.07), (door(1.2)[0][0] + 0.13, dh, 0.07), (door(1.2)[0][0], k.side(NOSE + 0.62, 1.86)[1], 0.10)], 4);
    let wl = k.side(NOSE + 1.0, 1.80)[1];
    let wh = k.side(NOSE + 1.0, 2.56)[1];
    let win = round(&[(door(1.2)[0][0] + 0.075, wl - 0.10, 0.05), (door(1.2)[0][0] + 0.38, wl - 0.10, 0.10), (door(1.2)[0][0] + 0.50, wl, 0.08), (door(1.2)[1][0] - 0.075, wl, 0.05), (door(1.2)[1][0] - 0.075, wh, 0.06), (door(1.2)[0][0] + 0.21, wh, 0.07), (door(1.2)[0][0] + 0.075, wl + 0.09, 0.09)], 4);
    let (bot, top) = (0.012, k.w.row(10.4));
    let end = k.w.long() - 0.003;
    let mask = k.nose(0., 1.64)[1];
    let bump = k.nose(0., 0.95)[1];
    let grille = round(&[(-k.nose(0.74, 1.2)[0], k.nose(0., 1.02)[1], 0.03), (k.nose(0.74, 1.2)[0], k.nose(0., 1.02)[1], 0.03), (k.nose(0.80, 1.2)[0], k.nose(0., 1.46)[1], 0.05), (-k.nose(0.80, 1.2)[0], k.nose(0., 1.46)[1], 0.05)], 3);
    // Its face lifts as a flap; the frame round the screen is black.
    let face_x = k.nose(0.93, 1.3)[0];
    b.on("cab", M::Paint).panel(&skin, &boxed(-face_x, bump, face_x, mask, 0.03), std::slice::from_ref(&grille), &Lay { deep: 0.022, ..l });
    b.on("cab", M::Trim).panel(&skin, &grille, &[], &Lay { gap: 0., r: 0., deep: 0., out: -0.060, ..l });
    let rows: Vec<f64> = (0..6).map(|i| mix(k.nose(0., 1.065)[1], k.nose(0., 1.42)[1], i as f64 / 5.)).collect();
    bars(b, "cab", &skin, [-k.nose(0.755, 1.2)[0], k.nose(0.755, 1.2)[0]], &rows, 0.016, 0.028, M::Trim);
    bars(b, "cab", &skin, [-k.nose(0.755, 1.2)[0], k.nose(0.755, 1.2)[0]], &[rows[5] + 0.015], 0.002, 0.012, M::Metal);
    // Its name on a bar of its own over the grille.
    let g = k.at([0., k.nose(0., 1.515)[1]]);
    super::gear::letters(b.on("cab", M::Plate), &Frame::along(add(g, [0., 0.002, 0.]), [0., -1., 0.], [1., 0., 0.]), "RELAY", 0.062, 0.007);
    let corner_top = round(&[(face_x, mask, 0.), (k.side(NOSE + 0.60, 1.60)[0], mask, 0.), (k.side(NOSE + 0.60, 1.60)[0], bump, 0.), (face_x, bump, 0.)], 1);
    b.on("cab", M::Trim).panel(&skin, &[[-door(1.2)[0][0], mask], [door(1.2)[0][0], mask], [door(1.2)[0][0], k.side(NOSE + 0.62, 1.86)[1]], [door(1.2)[0][0] + 0.13, dh], [k.nose(sx, z1)[0] + 0.02, dh], [-k.nose(sx, z1)[0] - 0.02, dh], [-door(1.2)[0][0] - 0.13, dh], [-door(1.2)[0][0], k.side(NOSE + 0.62, 1.86)[1]]], std::slice::from_ref(&screen), &l);
    // Its posts lined within, as the roof is.
    b.on("cab", M::Cabin).panel(&skin, &[[-door(1.2)[0][0], mask], [door(1.2)[0][0], mask], [door(1.2)[0][0], k.side(NOSE + 0.62, 1.86)[1]], [door(1.2)[0][0] + 0.13, dh], [k.nose(sx, z1)[0] + 0.02, dh], [-k.nose(sx, z1)[0] - 0.02, dh], [-door(1.2)[0][0] - 0.13, dh], [-door(1.2)[0][0], k.side(NOSE + 0.62, 1.86)[1]]], std::slice::from_ref(&screen), &Lay { gap: 0., r: 0.004, deep: 0.004, out: 0.036, flip: true, back: false, ..l });
    glaze(b, "cab", &skin, &screen, 0.022, 0.20);
    // A strip over the edge between the two linings.
    let edge: Vec<P> = (0..=24).map(|i| { let q = [mix(-door(1.2)[0][0], door(1.2)[0][0], i as f64 / 24.), mask]; mad(skin(q), way(&skin, q), -0.052) }).collect();
    b.on("cab", M::Cabin).swept(&edge, &|_| boxed(-0.030, -0.030, 0.030, 0.030, 0.012), [0., 0., 1.], false);
    b.pair(|b| {
        let cab = "cab";
        // Slots that lead air round the corner, dark behind.
        let m = [(corner_top[0][0] + corner_top[1][0]) / 2., mix(bump, mask, 0.52)];
        let slots: Vec<Vec<Q>> = (0..5).map(|i| { let y = m[1] + (i as f64 - 2.) * (mask - bump) * 0.085; let (w, h) = ((corner_top[1][0] - corner_top[0][0]).abs() * 0.24, (mask - bump) * 0.022); round(&[(m[0] - w, y - h, h * 0.9), (m[0] + w, y - h, h * 0.9), (m[0] + w, y + h, h * 0.9), (m[0] - w, y + h, h * 0.9)], 3) }).collect();
        b.on(cab, M::Paint).panel(&skin, &corner_top, &slots, &Lay { deep: 0.020, ..l });
        b.on(cab, M::Trim).panel(&skin, &boxed(m[0] - (corner_top[1][0] - corner_top[0][0]).abs() * 0.28, mix(bump, mask, 0.30), m[0] + (corner_top[1][0] - corner_top[0][0]).abs() * 0.28, mix(bump, mask, 0.74), 0.), &[], &Lay { gap: 0., r: 0., deep: 0., out: -0.022, ..l });
        // The wall behind the door and over it, with a rib.
        let y = door(1.2);
        b.on(cab, M::Paint).panel(&skin, &[vec![[y[0][0], bot]], arc(FRONT, 0.50, 0.59, 166., 67., 14).iter().map(|q| k.side(q[0], q[1])).collect(), vec![[end, k.side(BACK - 0.01, 1.04)[1]], [end, top], [k.nose(sx, z1)[0] + 0.02, top], [k.nose(sx, z1)[0] + 0.02, dh], [y[0][0] + 0.13, dh], [y[1][0], dh], [y[1][0], dl], [y[0][0], dl]]].concat(), &[], &l);
        // Lined within: no paint shows from a seat.
        for o in [&corner_top[..], &[[0., bump], [face_x, bump], [face_x, mask], [0., mask]]] { b.on(cab, M::Cabin).panel(&skin, o, &[], &Lay { gap: 0., r: 0.004, deep: 0.004, out: 0.070, flip: true, back: false, ..l }) }
        let post = [[y[1][0] + 0.012, dl], [end - 0.02, dl], [end - 0.02, dh + 0.02], [y[1][0] + 0.012, dh + 0.02]];
        b.on(cab, M::Cabin).panel(&skin, &post, &[], &Lay { gap: 0., r: 0.004, deep: 0.004, out: 0.034, flip: true, back: false, ..l });
        b.on(cab, M::Cabin).panel(&skin, &[[y[0][0] + 0.10, dh + 0.012], [end - 0.02, dh + 0.012], [end - 0.02, top - 0.01], [y[0][0] + 0.10, top - 0.01]], &[], &Lay { gap: 0., r: 0.004, deep: 0.004, out: 0.034, flip: true, back: false, ..l });
        b.bone("door_l", cab, [HALF, NOSE + 0.60, 1.8], [0., 0., 1.]);
        b.on("door_l", M::Paint).panel(&skin, &dq, std::slice::from_ref(&win), &Lay { deep: 0.045, back: true, ..l });
        card(b, "door_l", &Frame { o: [HALF - 0.058, (NOSE + 0.60 + NOSE + 1.50) / 2., 1.44], x: [0., -1., 0.], y: [0., 0., 1.], z: [-1., 0., 0.] }, 0.40, 0.255);
        glaze(b, "door_l", &skin, &win, 0.016, 0.22);
        // Round its window lined within too, and the post before it padded, with a handle to climb in by.
        b.on("door_l", M::Cabin).panel(&skin, &drawn_in(&skin, &dq, 0.010), &[drawn_in(&skin, &win, 0.004)], &Lay { gap: 0., r: 0.010, deep: 0.014, out: 0.064, flip: true, back: false, ..l });
        let pad = round(&[(k.nose(sx, z0)[0] + 0.045, mask + 0.05, 0.03), (y[0][0] - 0.025, mask + 0.05, 0.03), (y[0][0] - 0.025, k.side(NOSE + 0.62, 1.86)[1], 0.06), (y[0][0] + 0.095, dh - 0.03, 0.03), (k.nose(sx, z1)[0] + 0.050, dh - 0.03, 0.03)], 4);
        b.on(cab, M::Seat).panel(&skin, &pad, &[], &Lay { gap: 0., r: 0.010, deep: 0.012, out: 0.050, flip: true, back: false, ..l });
        let hold = |v: f64, o: f64| { let q = [mix(mix(k.nose(sx, z0)[0], y[0][0], 0.55), mix(k.nose(sx, z1)[0], y[0][0] + 0.13, 0.5), v), mix(mask, dh, v)]; mad(skin(q), way(&skin, q), -o) };
        b.on(cab, M::Trim).tube(&curve(&[hold(0.36, 0.045), hold(0.38, 0.095), hold(0.55, 0.105), hold(0.72, 0.095), hold(0.74, 0.045)], 5), &|_| 0.0125, 9);
        for v in [0.36, 0.74] { b.on(cab, M::Trim).turned(&Frame::along(hold(v, 0.046), sub(hold(v, 0.1), hold(v, 0.)), [0., 0., 1.]), &[[0.026, 0.], [0.026, 0.006], [0.018, 0.016]], 14) }
        let h = k.at([y[1][0] - 0.10, wl - 0.10]);
        b.on("door_l", M::Trim).block(&Frame::at(h), [-0.004, -0.11, -0.035], [0.006, 0.055, 0.035], 0.003);
        b.on("door_l", M::Trim).tube(&curve(&[add(h, [0.002, -0.095, 0.]), add(h, [0.035, -0.08, 0.]), add(h, [0.035, 0.03, 0.]), add(h, [0.002, 0.045, 0.])], 3), &|_| 0.009, 8);
        for z in [1.25, 2.35] { b.on(cab, M::Trim).rod([HALF - 0.002, NOSE + 0.60, z - 0.05], [HALF - 0.002, NOSE + 0.60, z + 0.05], 0.013, 8) }
        // Steps up to it before the wheel, on the frame, and a rail to hold.
        for (z, x) in [(0.40, 0.03), (0.66, 0.)] {
            let f = Frame::at([HALF - 0.14 + x, -2.86, z]);
            b.on(c, M::Steel).block(&f, [-0.15, -0.135, -0.012], [0.13, 0.135, 0.012], 0.004);
            for i in 0..5 { b.on(c, M::Metal).block(&f, [-0.13, -0.115 + 0.050 * i as f64, 0.01], [0.115, -0.095 + 0.050 * i as f64, 0.020], 0.002) }
        }
        let back = |z: f64| FRONT - (0.62f64 * 0.62 - (z - 0.5) * (z - 0.5)).sqrt();
        let edge: Vec<Q> = (0..=8).map(|i| { let z = mix(0.32, 0.93, i as f64 / 8.); [back(z), z] }).collect();
        let hole = |z0: f64, z1: f64| round(&[(NOSE + 0.64, z0, 0.03), (back(z0) - 0.035, z0, 0.03), (back(z1).min(back(z0)) - 0.035, z1, 0.03), (NOSE + 0.64, z1, 0.03)], 3);
        b.on(c, M::Trim).panel(&|q: Q| [HALF + 0.004, q[0], q[1]], &[vec![[NOSE + 0.592, 0.32]], edge, vec![[NOSE + 0.592, 0.93]]].concat(), &[hole(0.41, 0.60), hole(0.67, 0.87)], &Lay { step: 0.3, gap: 0., deep: 0.03, r: 0.006, back: true, ..l });
        b.on(c, M::Trim).block(&Frame::HERE, [0.86, NOSE + 0.60, 0.32], [0.88, -2.72, 0.90], 0.004);
        for z in [0.36, 0.84] { b.on(c, M::Steel).block(&Frame::HERE, [0.47, -2.88, z - 0.02], [0.88, -2.83, z + 0.02], 0.004) }
        b.on(cab, M::Trim).tube(&curve(&[[HALF - 0.01, NOSE + 1.57, 1.15], [HALF + 0.045, NOSE + 1.57, 1.20], [HALF + 0.045, NOSE + 1.57, 2.05], [HALF - 0.01, NOSE + 1.57, 2.10]], 4), &|_| 0.014, 8);
        // Mirrors on an arm before the door.
        let a = k.at([y[0][0] - 0.05, k.side(NOSE + 0.55, 2.52)[1]]);
        b.on(cab, M::Trim).tube(&curve(&[a, add(a, [0.14, -0.08, 0.05]), add(a, [0.24, -0.10, -0.02]), add(a, [0.24, -0.10, -0.62])], 4), &|_| 0.013, 8);
        for (z, h) in [(-0.22, 0.17), (-0.51, 0.095)] {
            let f = Frame::at(add(a, [0.25, -0.12, z])).turn(2, -8.);
            b.on(cab, M::Trim).slab(&Frame { o: f.o, x: f.x, y: f.z, z: mul(f.y, -1.) }, &boxed(-0.105, -h, 0.105, h, 0.035), -0.035, 0.035, 0.018);
            b.on(cab, M::Metal).slab(&Frame { o: f.o, x: f.x, y: f.z, z: mul(f.y, -1.) }, &boxed(-0.092, -h + 0.014, 0.092, h - 0.014, 0.028), -0.0385, -0.030, 0.001);
        }
        // Bumper corner with lamps.
        let q = [k.nose(0.86, 0.80)[0], k.nose(0.86, 0.80)[1]];
        let _ = q;
    });
    // Its roof, and a deflector on it that leads the air over the box.
    b.on("cab", M::Paint).panel(&skin, &mirrored(&[[0., top], [k.w.col(3.), top], [end, top], [end, k.w.high() - 0.004], [0., k.w.high() - 0.004]]), &[], &Lay { step: l.step * 1.3, ..l });
    let lining = |y: f64| -> Vec<P> { [[-1.075, 2.63], [-1.04, 2.72], [-0.90, 2.785], [0.90, 2.785], [1.04, 2.72], [1.075, 2.63], [1.085, 2.635], [1.05, 2.73], [0.90, 2.797], [-0.90, 2.797], [-1.05, 2.73], [-1.085, 2.635]].iter().map(|q: &Q| [q[0], y, q[1]]).collect() };
    b.on("cab", M::Seat).loft(&[lining(NOSE + 0.66), lining(BACK - 0.05)], true, [true; 2]);
    // The brow between the screen and the roof.
    let brow = k.nose(sx, z1)[0] + 0.02;
    b.on("cab", M::Paint).panel(&skin, &[[-brow, dh], [brow, dh], [brow, top], [-brow, top]], &[], &l);
    b.on("cab", M::Paint).slab(&Frame { o: [0., BACK, 0.], x: [-1., 0., 0.], y: [0., 0., 1.], z: [0., 1., 0.] }, &round(&[(-HALF + 0.01, 1.04, 0.02), (HALF - 0.01, 1.04, 0.02), (HALF - 0.04, 2.70, 0.10), (0.7, 2.885, 0.3), (-0.7, 2.885, 0.3), (-HALF + 0.04, 2.70, 0.10)], 3), -0.03, 0.006, 0.006);
    // A hatch before it, with a seal under its lid.
    let lid = Frame::at([0., NOSE + 0.84, 2.900]).turn(0, 2.);
    b.on("cab", M::Rubber).block(&lid, [-0.335, -0.185, -0.03], [0.335, 0.185, 0.012], 0.010);
    b.on("cab", M::Paint).block(&lid, [-0.35, -0.20, 0.012], [0.35, 0.20, 0.036], 0.011);
    let wind = |u: f64, v: f64| { let x = (2. * u - 1.) * (0.96 - 0.05 * v); let bow = 1. - (2. * u - 1.).powi(6); [x, NOSE + 0.95 + 0.82 * v.powf(0.75) - 0.06 * bow, 2.86 + 0.56 * v.powf(1.25) * (0.80 + 0.20 * bow)] };
    // As thick as it is moulded, so that its edge stays whole with few triangles.
    let row = |v: f64| -> Vec<P> { (0..=16).map(|i| wind(i as f64 / 16., v)).chain((0..=16).rev().map(|i| add(wind(i as f64 / 16., v), [0., 0.018, -0.018]))).collect() };
    b.on("cab", M::Paint).loft(&(0..=8).map(|i| row(i as f64 / 8.)).collect::<Vec<_>>(), true, [true; 2]);
    for s in [-1., 1.] { let mut f = Shell::default(); let o: Vec<Q> = (0..=8).map(|i| { let p = wind(1., i as f64 / 8.); [p[1], p[2]] }).chain([[NOSE + 1.77, 2.86]]).collect(); f.slab(&Frame { o: [0.915, 0., 0.], x: [0., 1., 0.], y: [0., 0., 1.], z: [1., 0., 0.] }, &o, 0., 0.03, 0.008); b.on("cab", M::Paint).add(&f.put(&Frame::HERE, [s, 1., 1.])) }
    for x in [-0.62, 0., 0.62] { let p = k.at([k.w.col(0.0) + x * 0.9, k.w.row(10.9)]); let p = [x, p[1] + 0.05, 2.90]; b.on("cab", M::Amber).block(&Frame::at(p), [-0.05, -0.03, -0.02], [0.05, 0.03, 0.022], 0.012) }
    // A sun visor over the screen, wipers.
    let vis: Vec<P> = (0..=8).map(|i| { let q = [mix(-k.nose(0.93, 2.62)[0], k.nose(0.93, 2.62)[0], i as f64 / 8.), k.nose(0., 2.655)[1]]; add(k.at(q), [0., -0.13, -0.01]) }).collect();
    b.on("cab", M::Trim).swept(&vis, &|_| vec![[-0.105, -0.040], [-0.095, -0.062], [0.12, 0.006], [0.12, 0.040], [0.0, 0.012]], [0., 0., 1.], false);
    wipers(b, "cab", &skin, &[(-0.50, 0.42), (0.10, 0.42), (0.68, 0.36)], k.nose(0., z0 - 0.045)[1], 0.62);
    // ---- bumper on the frame: a deep moulding with lamps let into it
    let s = |q: Q| { let p = k.w.at([q[0].abs().min(k.w.long()), k.w.row(1.)]); let o = 0.035 + 0.02 * ease(0.36, 0.5, q[1]) - 0.02 * ease(0.80, 0.95, q[1]); let n = unit([p[0] * 0.25, -1.0 + ease(0.9, 1.15, p[0]), 0.]); let p = mad(p, n, o); [p[0] * q[0].signum(), p[1], q[1]] };
    let lamp = |x: f64| round(&[(x - 0.27, 0.530, 0.03), (x + 0.38, 0.530, 0.05), (x + 0.40, 0.800, 0.05), (x + 0.10, 0.815, 0.12), (x - 0.21, 0.785, 0.05)], 4);
    let step = boxed(-0.42, 0.40, 0.42, 0.50, 0.02);
    let (h0, h1) = (lamp(0.86), mirror_line(&lamp(0.86)));
    let side_end = k.side(NOSE + 0.585, 1.2)[0];
    b.on(c, M::Paint).panel(&s, &round(&[(-side_end, 0.36, 0.03), (side_end, 0.36, 0.03), (side_end, 0.93, 0.02), (-side_end, 0.93, 0.02)], 3), &[h0.clone(), h1.clone(), step.clone()], &Lay { deep: 0.05, r: 0.008, ..l });
    b.on(c, M::Trim).panel(&s, &step, &[], &Lay { gap: 0., r: 0., deep: 0., out: -0.05, ..l });
    // A lip under the paint, a tread on top of the bumper, a hook's eye each side behind a round lid.
    b.on(c, M::Trim).panel(&s, &round(&[(-side_end, 0.300, 0.02), (side_end, 0.300, 0.02), (side_end, 0.357, 0.01), (-side_end, 0.357, 0.01)], 2), &[], &Lay { deep: 0.04, r: 0.006, out: 0.006, ..l });
    for x in [-0.56, 0.56] {
        let f = Frame::along(s([x, 0.455]), way(&s, [x, 0.455]), [1., 0., 0.]);
        b.on(c, M::Paint).turned(&f, &[[0.050, -0.004], [0.050, 0.002], [0.046, 0.005], [0., 0.005]], 28);
        b.on(c, M::Trim).hoop(&f, &[[0.0500, 0.], [0.0545, 0.0015], [0.0545, 0.003], [0.0500, 0.002]], 28);
    }
    for x in [-0.72, 0.72] { let p = s([x, 0.93]); b.on(c, M::Trim).block(&Frame::at([x, p[1] + 0.075, 0.925]), [-0.20, -0.055, -0.004], [0.20, 0.045, 0.010], 0.004); for i in 0..9 { b.on(c, M::Trim).block(&Frame::at([x - 0.176 + 0.044 * i as f64, p[1] + 0.075, 0.934]), [-0.006, -0.045, 0.], [0.006, 0.035, 0.006], 0.002) } }
    plate(b, c, add(s([0., 0.68]), [0., -0.004, 0.]), [0., -1., 0.], 1.);
    b.pair(|b| {
        b.on(c, M::Trim).panel(&s, &h0, &[], &Lay { gap: 0., r: 0., deep: 0., out: -0.085, ..l });
        // Two bowls in dark cups, a blinker round the corner, a row of day lights under them, all behind one glass; a rim round it.
        let set = |x: f64, z: f64, in_: f64| { let p = s([x, z]); let n = unit(add(way(&s, [x, z]), [0., -0.7, 0.])); Frame::along(mad(p, n, -in_), n, [1., 0., 0.]) };
        for (x, z, r) in [(0.735, 0.672, 0.090), (0.945, 0.672, 0.078)] {
            let f = set(x, z, 0.036);
            let n = b.sides(32, 4);
            b.on(c, M::Metal).hoop(&f, &[[r + 0.002, -0.030], [r + 0.012, -0.002], [r + 0.009, 0.004], [r - 0.002, 0.002]], n);
            super::gear::lantern(b, c, &f, r);
        }
        let row = |z: f64, x0: f64, x1: f64, n: usize, m: M, b: &mut Rig| for i in 0..n { let (a, e) = (mix(x0, x1, i as f64 / n as f64), mix(x0, x1, (i as f64 + 0.84) / n as f64)); b.on(c, m).panel(&s, &round(&[(a, z - 0.011, 0.004), (e, z - 0.011, 0.004), (e, z + 0.011, 0.004), (a, z + 0.011, 0.004)], 2), &[], &Lay { gap: 0., r: 0.003, deep: 0.010, out: -0.022, ..l }) };
        row(0.558, 0.625, 1.03, 9, M::Lamp, b);
        for k in 0..4 { row(0.605 + 0.043 * k as f64, 1.075, 1.215, 3, M::Amber, b) }
        b.on(c, M::Trim).swept(&h0.iter().map(|q| mad(s(*q), way(&s, *q), 0.0005)).collect::<Vec<_>>(), &|_| boxed(-0.012, -0.004, 0.012, 0.004, 0.003), [0., -1., 0.1], true);
        b.on(c, M::Glass).panel(&s, &h0, &[], &Lay { gap: 0.002, r: 0.003, deep: 0.004, out: 0.001, ..l });
        // Rails to hold on to while one cleans the screen.
        let g = k.at([k.nose(0.52, 1.5)[0], k.nose(0., 1.555)[1]]);
        b.on("cab", M::Trim).tube(&curve(&[add(g, [-0.16, 0.004, 0.]), add(g, [-0.15, -0.045, 0.]), add(g, [0.15, -0.045, 0.]), add(g, [0.16, 0.012, 0.])], 5), &|_| 0.013, 9);
        for d in [-0.16, 0.16] { let p = k.at([k.nose(0.52 + d, 1.5)[0], k.nose(0., 1.555)[1]]); b.on("cab", M::Trim).turned(&Frame::along(p, [0., -1., 0.], [1., 0., 0.]), &[[0.030, -0.004], [0.030, 0.004], [0.020, 0.010], [0.014, 0.020]], 14) }
    });
    // ---- inside the cab
    inside(b);
    // ---- frame: two channels with cross beams, and what hangs from it
    let (y0, y1) = (NOSE + 0.12, 3.72);
    b.pair(|b| {
        let s = b.on(c, M::Steel);
        let ch = [[-0.045, -0.13], [0.045, -0.13], [0.045, -0.12], [-0.034, -0.12], [-0.034, 0.12], [0.045, 0.12], [0.045, 0.13], [-0.045, 0.13]];
        s.loft(&[y0, y1].iter().map(|y| ch.iter().rev().map(|q| [0.42 + q[0], *y, 0.86 + q[1]]).collect()).collect::<Vec<_>>(), true, [true; 2]);
        for i in 0..22 { let y = mix(y0 + 0.2, y1 - 0.15, i as f64 / 21.); for z in [0.79, 0.93] { s.stud([0.466 - 0.079, y, z], [1., 0., 0.], 0.012, 6) } }
    });
    let s = b.on(c, M::Steel);
    for y in [-3.2, -2.1, -0.9, 0.3, 1.45, 2.75, 3.65] { s.block(&Frame::HERE, [-0.40, y - 0.05, 0.78], [0.40, y + 0.05, 0.94], 0.012) }
    engine(b);
    tilt(b);
    // Shaft and back axle.
    let s = b.on(c, M::Steel);
    s.rod([0., -1.5, 0.84], [0., 1.55, 0.66], 0.05, 14);
    for (y, z) in [(-1.46, 0.838), (0.02, 0.752), (1.50, 0.665)] { s.turned(&Frame { o: [0., y, z], x: [1., 0., 0.], y: [0., 0., 1.], z: [0., -1., 0.] }, &[[0.05, -0.08], [0.085, -0.05], [0.085, 0.05], [0.05, 0.08]], 12) }
    // Tank, battery box, air bottles, guards along the sides.
    b.on(c, M::Metal).slab(&Frame { o: [-0.90, 0., 0.68], x: [1., 0., 0.], y: [0., 0., 1.], z: [0., -1., 0.] }, &boxed(-0.27, -0.27, 0.27, 0.27, 0.09), -0.55, 0.95, 0.015);
    for y in [-0.68, 0.0, 0.40] { let o = round(&[(-0.278, -0.278, 0.09), (0.278, -0.278, 0.09), (0.278, 0.278, 0.09), (-0.278, 0.278, 0.09)], 4); b.on(c, M::Steel).swept(&o.iter().map(|q| [-0.90 + q[0], y, 0.68 + q[1]]).collect::<Vec<_>>(), &|_| boxed(-0.028, -0.004, 0.028, 0.004, 0.001), [0., 1., 0.], true) }
    b.on(c, M::Trim).turned(&Frame { o: [-1.12, -0.80, 0.93], x: [1., 0., 0.], y: [0., 1., 0.], z: [-0.35, 0., 0.94] }, &[[0.055, 0.], [0.055, 0.03], [0.045, 0.038], [0., 0.04]], 16);
    b.on(c, M::Trim).block(&Frame::HERE, [0.62, -1.05, 0.44], [1.12, -0.35, 0.92], 0.02);
    b.on(c, M::Trim).block(&Frame::HERE, [0.61, -1.06, 0.80], [1.13, -0.34, 0.94], 0.02);
    // The battery box's lid has a grip, two latches and hinges.
    for y in [-0.92, -0.48] {
        b.on(c, M::Metal).block(&Frame::HERE, [1.118, y - 0.022, 0.70], [1.134, y + 0.022, 0.86], 0.004);
        b.on(c, M::Metal).swept(&curve(&[[1.132, y, 0.71], [1.150, y, 0.735], [1.150, y, 0.80], [1.134, y, 0.83]], 3), &|_| boxed(-0.010, -0.003, 0.010, 0.003, 0.001), [0., 1., 0.], false);
        b.on(c, M::Steel).rod([0.615, y - 0.05, 0.94], [0.615, y + 0.05, 0.94], 0.013, 8);
    }
    for i in 0..5 { b.on(c, M::Trim).block(&Frame::HERE, [1.118, -0.98 + 0.12 * i as f64, 0.47], [1.127, -0.94 + 0.12 * i as f64, 0.68], 0.003) }
    b.on(c, M::Trim).tube(&curve(&[[1.13, -0.78, 0.885], [1.155, -0.77, 0.885], [1.155, -0.63, 0.885], [1.13, -0.62, 0.885]], 3), &|_| 0.008, 8);
    b.on(c, M::Red).block(&Frame::HERE, [1.128, -0.44, 0.86], [1.134, -0.38, 0.91], 0.);
    // Two bottles of air, their ends welded on, held by straps to brackets, with valves and pipes.
    for z in [0.56, 0.80] {
        let f = Frame { o: [0.88, 0.33, z], x: [1., 0., 0.], y: [0., 0., 1.], z: [0., 1., 0.] };
        b.on(c, M::Metal).turned(&f, &[[0., -0.392], [0.05, -0.388], [0.085, -0.370], [0.103, -0.345], [0.107, -0.325], [0.111, -0.322], [0.111, -0.312], [0.107, -0.309], [0.107, 0.309], [0.111, 0.312], [0.111, 0.322], [0.107, 0.325], [0.103, 0.345], [0.085, 0.370], [0.05, 0.388], [0., 0.392]], 26);
        b.on(c, M::Metal).block(&f, [0.104, -0.006, -0.30], [0.110, 0.006, 0.30], 0.002);
        for y in [-0.20, 0.20] {
            let g = f.move_([0., 0., y]);
            b.on(c, M::Steel).hoop(&g, &[[0.107, -0.020], [0.112, -0.018], [0.112, 0.018], [0.107, 0.020]], 26);
            b.on(c, M::Steel).block(&g, [0.085, -0.10, -0.018], [0.100, -0.066, 0.018], 0.002);
            b.on(c, M::Metal).rod(g.of([0.118, -0.045, 0.]), g.of([0.088, -0.105, 0.]), 0.006, 6);
            b.on(c, M::Metal).stud(g.of([0.112, -0.035, 0.]), [0.7, 0., 0.7], 0.010, 6);
        }
        b.on(c, M::Metal).turned(&Frame::along(f.of([0.02, -0.02, -0.388]), [0., -1., 0.], [1., 0., 0.]), &[[0.022, 0.], [0.022, 0.018], [0.014, 0.02], [0.014, 0.045], [0.018, 0.046], [0.018, 0.058], [0., 0.06]], 8);
        b.on(c, M::Metal).turned(&Frame::along(f.of([0., -0.106, 0.10]), [0., 0., -1.], [1., 0., 0.]), &[[0.014, -0.004], [0.014, 0.012], [0.007, 0.014], [0.007, 0.034], [0., 0.035]], 6);
        b.on(c, M::Rubber).tube(&curve(&[f.of([0.02, -0.02, -0.44]), f.of([0.02, 0.0, -0.47]), f.of([-0.10, 0.09, -0.46]), f.of([-0.30, 0.10, -0.40]), f.of([-0.42, 0.08, -0.38])], 5), &|_| 0.0095, 7);
    }
    for y in [0.13, 0.53] { b.on(c, M::Steel).block(&Frame::HERE, [0.755, y - 0.03, 0.44], [0.775, y + 0.03, 0.94], 0.004); b.on(c, M::Steel).block(&Frame::HERE, [0.46, y - 0.03, 0.86], [0.775, y + 0.03, 0.88], 0.004); for z in [0.68, 0.445] { b.on(c, M::Steel).block(&Frame::HERE, [0.76, y - 0.025, z - 0.006], [0.90, y + 0.025, z + 0.006], 0.003) } }
    b.pair(|b| {
        // A guard along the gap before the back wheels: folded planks bolted to posts that hang from the floor's bearers.
        let from = 0.80;
        for z in [0.46, 0.66, 0.86] {
            b.on(c, M::Metal).swept(&[[1.20, from, z], [1.20, 1.36, z]], &|_| vec![[-0.014, -0.05], [0.010, -0.05], [0.014, -0.045], [0.014, -0.014], [0.006, -0.008], [0.006, 0.008], [0.014, 0.014], [0.014, 0.045], [0.010, 0.05], [-0.014, 0.05]].into_iter().map(|q: Q| [q[1], q[0]]).rev().collect(), [1., 0., 0.], false);
            for y in [from, 1.36] { b.on(c, M::Trim).block(&Frame::at([1.20, y, z]), [-0.017, -0.012, -0.052], [0.017, 0.012, 0.052], 0.005) }
        }
        for y in [from + 0.10, 1.26] {
            b.on(c, M::Steel).block(&Frame::HERE, [1.150, y - 0.030, 0.40], [1.186, y + 0.030, 1.02], 0.005);
            b.on(c, M::Steel).block(&Frame::HERE, [1.06, y - 0.045, 0.985], [1.20, y + 0.045, 1.005], 0.003);
            b.on(c, M::Steel).rod([1.16, y, 0.62], [0.80, y, 1.0], 0.012, 8);
            for z in [0.46, 0.66, 0.86] { for d in [-0.012, 0.012] { b.on(c, M::Steel).stud([1.206, y + d * 1.4, z], [1., 0., 0.], 0.008, 6) } }
        }
        // Mudguards and flaps.
        for (y, a) in [(FRONT, 0.575), (2.02, 0.60)] {
            let x = if y < 0. { [0.80, 1.14] } else { [0.60, 1.20] };
            let l: Vec<Q> = arc(y, 0.50, a, if y < 0. { -8. } else { 8. }, if y < 0. { 188. } else { 172. }, 20);
            b.on(c, M::Trim).loft(&[l.iter().map(|q| [x[0], q[0], q[1]]).collect::<Vec<_>>(), l.iter().map(|q| [x[1], q[0], q[1]]).collect(), l.iter().map(|q| [x[1] + 0.012, y + (q[0] - y) * 0.985, 0.50 + (q[1] - 0.50) * 0.985 - 0.02]).collect()], false, [false; 2]);
            b.on(c, M::Trim).loft(&[l.iter().rev().map(|q| [x[0], y + (q[0] - y) * 0.99, 0.50 + (q[1] - 0.50) * 0.99]).collect::<Vec<_>>(), l.iter().rev().map(|q| [x[1], y + (q[0] - y) * 0.99, 0.50 + (q[1] - 0.50) * 0.99]).collect()], false, [false; 2]);
        }
        b.on(c, M::Rubber).block(&Frame::HERE, [0.62, 2.70, 0.24], [1.20, 2.715, 0.72], 0.004);
        // Lamps at the back.
        let f = Frame { o: [0.86, 3.80, 0.80], x: [-1., 0., 0.], y: [0., 0., 1.], z: [0., 1., 0.] };
        b.on(c, M::Trim).block(&f, [-0.24, -0.075, -0.05], [0.24, 0.075, 0.012], 0.010);
        for (x, m) in [(-0.155, M::Red), (0., M::Amber), (0.155, M::Red)] { b.on(c, m).block(&f, [x - 0.070, -0.058, 0.], [x + 0.070, 0.058, 0.026], 0.009) }
    });
    b.on(c, M::Steel).block(&Frame::HERE, [-1.15, 3.66, 0.44], [1.15, 3.76, 0.56], 0.015);
    for x in [-0.7, 0.7] { b.on(c, M::Steel).block(&Frame::HERE, [x - 0.03, 3.60, 0.50], [x + 0.03, 3.67, 0.90], 0.006) }
    plate(b, c, [0., 3.775, 0.80], [0., 1., 0.], 1.);
    // Exhaust behind the cab.
    b.on(c, M::Metal).turned(&Frame::at([-1.02, BACK + 0.17, 0.95]), &[[0.05, 0.20], [0.05, 0.24], [0.095, 0.27], [0.10, 0.30], [0.10, 1.15], [0.095, 1.18], [0.055, 1.22], [0.055, 1.80]], 20);
    b.on(c, M::Steel).tube(&curve(&[[-1.02, BACK + 0.17, 1.16], [-1.01, BACK + 0.17, 1.10], [-0.90, BACK + 0.17, 1.06], [-0.60, BACK + 0.10, 1.05], [-0.50, BACK - 0.10, 1.00]], 5), &|_| 0.046, 14);
    for z in [1.32, 1.98] { b.on(c, M::Steel).hoop(&Frame::at([-1.02, BACK + 0.17, z]), &[[0.100, -0.016], [0.106, -0.014], [0.106, 0.014], [0.100, 0.016]], 20); b.on(c, M::Steel).block(&Frame::HERE, [-1.05, BACK + 0.26, z - 0.02], [-0.99, -1.50, z + 0.02], 0.004) }
    b.on(c, M::Metal).part_turned(&Frame::at([-1.02, BACK + 0.17, 1.36]), &[[0.112, 0.], [0.118, 0.006], [0.118, 0.57], [0.112, 0.576]], 14, 150., 330.);
    mouth(b, c, &Frame::along([-1.02, BACK + 0.17, 2.90], [0., 0.35, 1.], [1., 0., 0.]), 0.056, 0.18);
    cargo(b);
    // ---- wheels
    let w = Wheel { r: 0.50, wide: 0.29, rim: 0.292, tread: Tread::Truck, kind: Rim::Truck, disc: 0.20 };
    b.pair(|b| {
        for (n, x, y, twin) in [("front_l", 1.00, FRONT, false), ("rear_l", 1.03, 2.02, true)] {
            let hub = format!("hub_{n}");
            b.bone(&hub, c, [x, y, 0.50], [0., 0., 1.]);
            b.bone(&format!("wheel_{n}"), &hub, [x, y, 0.50], [1., 0., 0.]);
            wheel(b, n, [x, y, 0.50], &w, twin);
            // Leaves of a spring, bent, under the frame, and its clips.
            let s = b.on(c, M::Steel);
            for i in 0..5 { let h = 0.62 - 0.105 * i as f64; let z = |t: f64| 0.605 - 0.013 * i as f64 + 0.13 * (t * h / 0.62).powi(2); s.swept(&(0..=8).map(|k| { let t = k as f64 / 4. - 1.; [0.46, y + t * h, z(t)] }).collect::<Vec<_>>(), &|_| boxed(-0.036, -0.006, 0.036, 0.006, 0.002), [0., 0., 1.], false) }
            for d in [-0.62, 0.62] { s.block(&Frame::at([0.46, y + d, 0.76]), [-0.045, -0.035, -0.05], [0.045, 0.035, 0.08], 0.01) }
            for d in [-0.06, 0.06] { s.tube(&[[0.42, y + d, 0.42], [0.42, y + d, 0.66]], &|_| 0.011, 6); s.tube(&[[0.50, y + d, 0.42], [0.50, y + d, 0.66]], &|_| 0.011, 6) }
            let hub_x = if twin { 0.70 } else { 0.86 };
            s.rod([0., y, 0.50], [hub_x, y, 0.50], if twin { 0.075 } else { 0.055 }, 14);
        }
    });
    let s = b.on(c, M::Steel);
    s.turned(&Frame { o: [0., 2.02, 0.50], x: [1., 0., 0.], y: [0., 0., 1.], z: [0., -1., 0.] }, &[[0.05, -0.26], [0.17, -0.21], [0.23, -0.08], [0.23, 0.06], [0.14, 0.20], [0.07, 0.36]], 18);
}

pub fn mirror_line(l: &[Q]) -> Vec<Q> { l.iter().rev().map(|q| [-q[0], q[1]]).collect() }

/// Wipers lying at the foot of a screen: where each turns, along the screen, and how long it is.
pub fn wipers(b: &mut Rig, bone: &str, s: &dyn Fn(Q) -> P, at: &[(f64, f64)], foot: f64, blade: f64) {
    for (x, long) in at {
        let on = |a: f64, c: f64, o: f64| { let q = [a, c]; mad(s(q), way(s, q), o) };
        let f = Frame::along(on(*x, foot, 0.), way(s, [*x, foot]), [1., 0., 0.]);
        b.wipes.push((bone.to_string(), Frame::along(f.o, f.z, sub(on(x - long, foot, 0.), f.o)), (long - blade * 0.5).max(0.05), long + blade * 0.5, 112.));
        b.on(bone, M::Trim).turned(&f, &[[0.020, -0.01], [0.020, 0.012], [0.012, 0.024], [0., 0.026]], 10);
        b.on(bone, M::Trim).swept(&[on(*x, foot, 0.020), on(x - long * 0.5, foot + 0.045, 0.024), on(x - long, foot + 0.075, 0.018)], &|t| boxed(-0.012 + 0.006 * t, -0.004, 0.012 - 0.006 * t, 0.004, 0.002), way(s, [*x, foot]), false);
        let n = 8;
        b.on(bone, M::Rubber).swept(&(0..=n).map(|i| on(x - long + mix(-0.5, 0.5, i as f64 / n as f64) * blade, foot + 0.075 + 0.012 * (i as f64 / n as f64 - 0.5), 0.009)).collect::<Vec<_>>(), &|_| vec![[-0.006, 0.005], [-0.002, -0.009], [0.002, -0.009], [0.006, 0.005], [0., 0.010]], way(s, [*x, foot]), false);
    }
}

/// What makes it go, between the beams of its frame: a six in line with its fan and radiator, a charger, a gearbox.
fn engine(b: &mut Rig) {
    let c = "chassis";
    let (y0, y1) = (-3.02, -2.16);
    let n = b.sides(20, 4);
    let ahead = |x: f64, y: f64, z: f64| Frame { o: [x, y, z], x: [1., 0., 0.], y: [0., 0., 1.], z: [0., -1., 0.] };
    let s = b.on(c, M::Steel);
    // Block with its ribs, sump, bell and gearbox.
    s.slab(&ahead(0., 0., 0.), &round(&[(-0.21, 0.66, 0.02), (0.21, 0.66, 0.02), (0.235, 0.82, 0.02), (0.20, 0.90, 0.02), (0.20, 1.09, 0.02), (-0.20, 1.09, 0.02), (-0.20, 0.90, 0.02), (-0.235, 0.82, 0.02)], 3), -y1, -y0, 0.012);
    for i in 0..7 { let y = mix(y0 + 0.02, y1 - 0.02, i as f64 / 6.); for x in [-1., 1.] { s.block(&Frame::HERE, [x * 0.215 - 0.022, y - 0.012, 0.67], [x * 0.215 + 0.022, y + 0.012, 1.06], 0.006) } }
    s.slab(&Frame { o: [0., 0., 0.], x: [0., 1., 0.], y: [0., 0., 1.], z: [1., 0., 0.] }, &round(&[(y0 + 0.03, 0.60, 0.03), (y0 + 0.40, 0.60, 0.03), (y0 + 0.50, 0.52, 0.03), (y1 - 0.03, 0.52, 0.03), (y1 - 0.01, 0.66, 0.01), (y0 + 0.01, 0.66, 0.01)], 3), -0.18, 0.18, 0.02);
    for i in 0..9 { let y = mix(y0 + 0.05, y1 - 0.05, i as f64 / 8.); for x in [-1., 1.] { s.stud([x * 0.205, y, 0.655], [0., 0., -1.], 0.009, 6) } }
    s.turned(&ahead(0., y1, 0.82), &[[0.26, 0.], [0.26, -0.03], [0.24, -0.05], [0.18, -0.20], [0.15, -0.22]], n);
    for i in 0..12 { let a = std::f64::consts::TAU * i as f64 / 12.; s.stud([0.245 * a.cos(), y1 + 0.03, 0.82 + 0.245 * a.sin()], [0., 1., 0.], 0.010, 6) }
    s.slab(&ahead(0., 0., 0.), &round(&[(-0.15, 0.68, 0.05), (0.15, 0.68, 0.05), (0.15, 0.97, 0.05), (-0.15, 0.97, 0.05)], 3), -(y1 + 0.66), -(y1 + 0.20), 0.02);
    for i in 0..5 { let y = y1 + 0.26 + 0.085 * i as f64; s.block(&Frame::HERE, [-0.165, y - 0.010, 0.67], [0.165, y + 0.010, 0.985], 0.012) }
    s.turned(&ahead(0., y1 + 0.66, 0.838), &[[0.10, 0.], [0.10, -0.02], [0.075, -0.03], [0.075, -0.07], [0.05, -0.08]], 14);
    s.block(&Frame::HERE, [-0.05, y1 + 0.34, 0.97], [0.07, y1 + 0.48, 1.02], 0.012);
    // The head in six parts under their covers, bolted.
    let m = b.on(c, M::Metal);
    m.block(&Frame::HERE, [-0.175, y0 + 0.01, 1.085], [0.175, y1 - 0.01, 1.15], 0.008);
    for i in 0..6 {
        let y = mix(y0, y1, (i as f64 + 0.5) / 6.);
        b.on(c, M::Trim).slab(&Frame::at([0., y, 1.145]), &boxed(-0.145, -0.062, 0.145, 0.062, 0.025), 0., 0.085, 0.022);
        for x in [-0.115, 0.115] { b.on(c, M::Metal).stud([x, y, 1.228], [0., 0., 1.], 0.011, 6) }
        // Its pipes in on the left, out on the right, the line that brings it fuel.
        b.on(c, M::Metal).tube(&curve(&[[0.17, y, 1.115], [0.225, y, 1.125], [0.275, y, 1.10]], 4), &|_| 0.030, 10);
        b.on(c, M::Steel).tube(&curve(&[[-0.17, y, 1.115], [-0.225, y, 1.12], [-0.262, y - 0.02, 1.075]], 4), &|_| 0.027, 10);
        b.on(c, M::Metal).tube(&curve(&[[0.10, y + 0.03, 1.19], [0.17, y + 0.03, 1.215], [0.215, y + 0.02, 1.16], [0.232, mix(y, -2.60, 0.6), 0.99]], 4), &|_| 0.0045, 6);
    }
    b.on(c, M::Metal).block(&Frame::HERE, [0.255, y0 + 0.03, 1.045], [0.325, y1 - 0.03, 1.135], 0.030);
    b.on(c, M::Steel).tube(&[[-0.265, y0 + 0.05, 1.06], [-0.27, -2.60, 1.055], [-0.265, y1 - 0.05, 1.06]], &|_| 0.036, 12);
    b.on(c, M::Metal).turned(&ahead(0.235, -2.42, 0.955), &[[0., -0.10], [0.05, -0.10], [0.055, -0.09], [0.055, 0.16], [0.045, 0.17], [0., 0.17]], 14);
    b.on(c, M::Amber).turned(&Frame::at([0.05, mix(y0, y1, 0.25), 1.23]), &[[0.030, 0.], [0.030, 0.02], [0.022, 0.03], [0., 0.03]], 12);
    // The charger: a hot snail and a cold one on one shaft.
    let t = ahead(-0.30, -2.60, 0.955);
    b.on(c, M::Steel).turned(&t, &[[0.030, -0.06], [0.030, 0.06]], 12);
    for (z, m) in [(0.075, M::Metal), (-0.075, M::Steel)] {
        let g = t.move_([0., 0., z]);
        let l: Vec<P> = (0..=16).map(|i| { let a = 5.6 * i as f64 / 16.; let r = 0.052 + 0.0042 * i as f64 * 0.5; g.of([r * a.cos(), r * a.sin(), 0.]) }).collect();
        b.on(c, m).tube(&l, &|t| 0.018 + 0.018 * t, 10);
        b.on(c, m).turned(&g, &[[0.055, -0.018], [0.060, 0.], [0.055, 0.018], [0.036, if z > 0. { 0.022 } else { -0.022 }], [0.036, if z > 0. { 0.075 } else { -0.03 }]], n);
    }
    // Belts round their wheels, the fan in its ring, the radiator with its fins and tanks, hoses.
    for (x, z, r) in [(0., 0.76, 0.095), (0., 0.98, 0.065), (0.19, 1.02, 0.045), (-0.19, 0.93, 0.050)] { let g = ahead(x, y0 - 0.005, z); b.on(c, M::Metal).turned(&g, &[[r, 0.], [r, 0.010], [r * 0.9, 0.016], [r, 0.022], [r, 0.034], [r * 0.45, 0.036], [r * 0.4, 0.05], [0., 0.05]], n) }
    let belt = [[0.095, 0.755], [0.225, 1.01], [0.19, 1.065], [0.0, 1.045], [-0.19, 0.982], [-0.24, 0.925], [-0.095, 0.755], [-0.055, 0.68], [0.055, 0.68]];
    b.on(c, M::Rubber).swept(&belt.map(|q| [q[0], y0 - 0.022, q[1]]), &|_| boxed(-0.009, -0.003, 0.009, 0.003, 0.001), [0., 1., 0.], true);
    b.on(c, M::Metal).turned(&ahead(0.215, y0 + 0.10, 1.02), &[[0.045, -0.09], [0.062, -0.075], [0.062, 0.05], [0.050, 0.075]], 14);
    let fan = ahead(0., y0 - 0.085, 0.94);
    b.on(c, M::Trim).turned(&fan, &[[0.06, -0.035], [0.06, 0.02], [0.045, 0.03], [0., 0.03]], 14);
    for i in 0..9 { let g = fan.turn(2, 40. * i as f64); b.on(c, M::Trim).loft(&[(0.05, 28.), (0.15, 20.), (0.265, 13.)].map(|(r, a)| { let g = g.move_([r, 0., 0.]).turn(0, a); [[0., -0.045, 0.002], [0., 0.045, 0.002], [0., 0.045, -0.002], [0., -0.045, -0.002]].iter().map(|q| g.of(*q)).collect::<Vec<_>>() }), true, [true; 2]) }
    b.on(c, M::Trim).hoop(&fan, &[[0.285, -0.03], [0.300, -0.03], [0.300, 0.055], [0.285, 0.055]], 28);
    let (a0, a1) = (-3.27, -3.18);
    b.on(c, M::Trim).block(&Frame::HERE, [-0.345, a1, 0.62], [0.345, a1 + 0.012, 1.24], 0.004);
    b.on(c, M::Steel).block(&Frame::HERE, [-0.33, a0 + 0.012, 0.64], [0.33, a1 - 0.004, 1.22], 0.);
    for i in 0..26 { let x = mix(-0.32, 0.32, i as f64 / 25.); b.on(c, M::Metal).block(&Frame::HERE, [x - 0.004, a0, 0.64], [x + 0.004, a0 + 0.014, 1.22], 0.) }
    for x in [-0.355, 0.355] { b.on(c, M::Trim).block(&Frame::HERE, [x - 0.03, a0 - 0.012, 0.60], [x + 0.03, a1 + 0.012, 1.26], 0.014) }
    for z in [0.62, 1.24] { b.on(c, M::Metal).block(&Frame::HERE, [-0.33, a0 - 0.006, z - 0.014], [0.33, a1 + 0.006, z + 0.014], 0.004) }
    b.on(c, M::Rubber).tube(&curve(&[[0.355, a1 + 0.01, 1.18], [0.355, a1 + 0.08, 1.18], [0.30, y0 - 0.04, 1.17], [0.12, y0 + 0.0, 1.14], [0.10, y0 + 0.05, 1.12]], 5), &|_| 0.028, 12);
    b.on(c, M::Rubber).tube(&curve(&[[-0.355, a1 + 0.01, 0.67], [-0.355, a1 + 0.08, 0.67], [-0.30, y0 - 0.02, 0.70], [-0.20, y0 + 0.08, 0.74]], 5), &|_| 0.028, 12);
    // Air: from a filter behind the cab to the charger, from there forward to its cooler.
    b.on(c, M::Metal).tube(&curve(&[[-0.30, -2.70, 0.955], [-0.33, -2.82, 0.95], [-0.345, -3.0, 1.0], [-0.355, a1 + 0.02, 1.10]], 6), &|_| 0.032, 12);
    b.on(c, M::Trim).turned(&Frame::axle([0.12, y1 + 0.40, 1.10]), &[[0.06, -0.24], [0.105, -0.22], [0.105, 0.20], [0.112, 0.205], [0.112, 0.235], [0.10, 0.25], [0., 0.25]], n);
    b.on(c, M::Rubber).tube(&curve(&[[-0.12, y1 + 0.40, 1.10], [-0.22, y1 + 0.36, 1.10], [-0.30, y1 + 0.12, 1.06], [-0.32, -2.40, 0.97], [-0.30, -2.52, 0.955]], 6), &|_| 0.036, 12);
    b.on(c, M::Steel).tube(&curve(&[[-0.30, -2.50, 0.90], [-0.31, -2.40, 0.84], [-0.32, -2.10, 0.86], [-0.42, BACK - 0.10, 0.99], [-0.50, BACK - 0.10, 1.00]], 6), &|_| 0.040, 12);
    // Wires in their sleeve, a filter for the oil, mounts to the frame.
    b.on(c, M::Rubber).tube(&curve(&[[0.05, y1 + 0.30, 0.99], [0.16, y1 + 0.05, 1.12], [0.20, y1 - 0.10, 1.165], [0.205, -2.60, 1.17], [0.20, y0 + 0.10, 1.165], [0.24, y0 + 0.06, 1.06]], 5), &|_| 0.011, 7);
    for y in [-2.80, -2.52] { b.on(c, M::Amber).turned(&Frame::along([0.27, y, 0.92], [0., 0., -1.], [1., 0., 0.]), &[[0.046, 0.], [0.046, 0.15], [0.036, 0.165], [0., 0.167]], 14); b.on(c, M::Steel).block(&Frame::HERE, [0.20, y - 0.04, 0.92], [0.31, y + 0.04, 0.96], 0.01) }
    for (y, x) in [(y0 + 0.10, 1.), (y0 + 0.10, -1.), (y1 + 0.02, 1.), (y1 + 0.02, -1.)] { b.on(c, M::Steel).block(&Frame::HERE, [x * 0.29 - 0.09, y - 0.045, 0.76], [x * 0.29 + 0.09, y + 0.045, 0.79], 0.006); b.on(c, M::Rubber).turned(&Frame::at([x * 0.33, y, 0.70]), &[[0.04, 0.], [0.045, 0.03], [0.04, 0.06]], 12) }
}

/// What lifts the cab and holds it down: hinges in front, a ram each side, two hooks behind.
fn tilt(b: &mut Rig) {
    let c = "chassis";
    let at = b.bones.iter().find(|k| k.name == "cab").map_or([0.; 3], |k| k.at);
    for s in [-1., 1.] {
        let x = 0.42 * s;
        for d in [-0.055, 0.055] { b.on(c, M::Steel).slab(&Frame { o: [x + d, 0., 0.], x: [0., 1., 0.], y: [0., 0., 1.], z: [1., 0., 0.] }, &round(&[(at[1] - 0.05, at[2] - 0.05, 0.03), (at[1] + 0.20, at[2] + 0.02, 0.01), (at[1] + 0.20, at[2] + 0.12, 0.01), (at[1] - 0.03, at[2] + 0.055, 0.03)], 3), -0.009, 0.009, 0.003) }
        b.on("cab", M::Steel).swept(&[[x, at[1], at[2]], [x, at[1] + 0.03, at[2] + 0.16], [x, at[1] + 0.12, at[2] + 0.31]], &|_| boxed(-0.036, -0.030, 0.036, 0.030, 0.008), [1., 0., 0.], false);
        b.on("cab", M::Steel).turned(&Frame::axle([x, at[1], at[2]]), &[[0.048, -0.040], [0.048, 0.040]], 14);
        b.on(c, M::Metal).rod([x - 0.085, at[1], at[2]], [x + 0.085, at[1], at[2]], 0.019, 10);
        ram(b, c, "cab", if s > 0. { "l" } else { "r" }, [0.535 * s, -3.15, 0.42], [0.535 * s, -2.70, 0.995], 0.032);
        for d in [-0.05, 0.05] { b.on(c, M::Steel).slab(&Frame { o: [0.535 * s + d, 0., 0.], x: [0., 1., 0.], y: [0., 0., 1.], z: [1., 0., 0.] }, &round(&[(-3.20, 0.375, 0.03), (-3.10, 0.375, 0.03), (-3.05, 0.80, 0.01), (-3.25, 0.80, 0.01)], 3), -0.006, 0.006, 0.002) }
        b.on(c, M::Steel).block(&Frame::HERE, [(0.42 * s).min(0.60 * s), -3.25, 0.735], [(0.42 * s).max(0.60 * s), -3.05, 0.80], 0.006);
        b.on("cab", M::Steel).block(&Frame::HERE, [0.535 * s - 0.045, -2.75, 0.985], [0.535 * s + 0.045, -2.65, 1.03], 0.006);
        // A post behind with its hook, the eye of the cab in it, on rubber.
        let y = BACK - 0.07;
        b.on(c, M::Steel).block(&Frame::HERE, [x - 0.05, y - 0.04, 0.90], [x + 0.05, y + 0.04, 0.965], 0.008);
        b.on(c, M::Rubber).turned(&Frame::at([x, y, 0.96]), &[[0.045, 0.], [0.052, 0.012], [0.045, 0.024], [0., 0.025]], 14);
        b.on("cab", M::Steel).block(&Frame::HERE, [x - 0.05, y - 0.035, 0.985], [x + 0.05, y + 0.035, 1.03], 0.006);
        b.on(c, M::Metal).swept(&curve(&[[x + 0.075 * s, y, 0.92], [x + 0.075 * s, y, 1.00], [x + 0.075 * s, y - 0.02, 1.022], [x + 0.075 * s, y - 0.045, 1.01]], 4), &|_| boxed(-0.008, -0.012, 0.008, 0.012, 0.003), [1., 0., 0.], false);
        b.on("cab", M::Metal).rod([x + 0.04 * s, y - 0.025, 1.004], [x + 0.095 * s, y - 0.025, 1.004], 0.008, 8);
    }
}

fn inside(b: &mut Rig) {
    let s = b.on("cab", M::Cabin);
    // The floor stands in two halves, a hollow between them over the engine.
    let floor = [[-1.10, 1.02], [-0.40, 1.02], [-0.40, 1.33], [0.40, 1.33], [0.40, 1.02], [1.10, 1.02], [1.10, 1.08], [0.44, 1.08], [0.44, 1.365], [-0.44, 1.365], [-0.44, 1.08], [-1.10, 1.08]];
    s.slab(&Frame { o: [0., 0., 0.], x: [-1., 0., 0.], y: [0., 0., 1.], z: [0., 1., 0.] }, &round(&floor.map(|q| (q[0], q[1], if q[1] > 1.3 { 0.03 } else { 0.004 })), 3), NOSE + 0.40, BACK - 0.03, 0.004);
    // Under it: beams, and wadding against the engine's heat.
    for x in [-0.42, 0.42] { b.on("cab", M::Steel).block(&Frame::HERE, [x - 0.035, NOSE + 0.42, 0.975], [x + 0.035, BACK - 0.02, 1.03], 0.006) }
    for y in [NOSE + 0.50, -2.70, BACK - 0.12] { for x in [-1., 1.] { b.on("cab", M::Steel).block(&Frame::HERE, [x * 0.73 - 0.34, y - 0.035, 0.985], [x * 0.73 + 0.34, y + 0.035, 1.025], 0.006) } }
    b.on("cab", M::Metal).block(&Frame::HERE, [-0.37, NOSE + 0.45, 1.318], [0.37, BACK - 0.08, 1.332], 0.004);
    for i in 0..7 { let y = mix(NOSE + 0.55, BACK - 0.15, i as f64 / 6.); b.on("cab", M::Metal).block(&Frame::HERE, [-0.36, y - 0.008, 1.308], [0.36, y + 0.008, 1.320], 0.003) }
    let s = b.on("cab", M::Cabin);
    // The dash: narrower at its ends, where the cab is round, swelling towards who drives.
    let o = round(&[(0.10, 1.66, 0.02), (0.42, 1.68, 0.06), (0.56, 1.60, 0.05), (0.48, 1.42, 0.05), (0.34, 1.20, 0.05), (0.10, 1.10, 0.02)], 3);
    s.loft(&[(-1.075, 0.36), (-0.98, 0.21), (-0.80, 0.06), (-0.16, 0.), (0.14, 0.03), (0.24, 0.05), (0.80, 0.06), (0.98, 0.21), (1.075, 0.36)].iter().map(|(x, back)| o.iter().map(|q| [-*x, NOSE + q[0].max(0.10 + back), q[1]]).collect()).collect::<Vec<_>>(), true, [true; 2]);
    // A band of cloth across it, sewn, and in the middle a panel turned to the driver.
    b.on("cab", M::Seat).slab(&facing([-0.62, NOSE + 0.548, 1.575], 6.), &boxed(-0.36, -0.035, 0.36, 0.035, 0.012), -0.02, 0.010, 0.006);
    let glove = facing([-0.64, NOSE + 0.512, 1.455], -19.);
    b.on("cab", M::Cabin).slab(&glove, &boxed(-0.26, -0.065, 0.26, 0.065, 0.015), -0.01, 0.010, 0.006);
    b.on("cab", M::Metal).block(&glove, [-0.035, 0.030, 0.008], [0.035, 0.046, 0.014], 0.003);
    let mid = facing([0.02, NOSE + 0.575, 1.50], 4.).turn(1, 14.);
    b.on("cab", M::Trim).slab(&mid, &boxed(-0.165, -0.165, 0.165, 0.130, 0.02), -0.09, 0.006, 0.006);
    screen(b, "cab", &mid.move_([0., 0.055, 0.007]), 0.115, 0.060);
    buttons(b, "cab", &mid.move_([0., -0.038, 0.007]), [8, 1], [0.030, 0.022]);
    for x in [-0.10, 0., 0.10] { knob(b, "cab", &mid.move_([x, -0.095, 0.006]), 0.021) }
    buttons(b, "cab", &mid.move_([0., -0.143, 0.007]), [6, 1], [0.034, 0.018]);
    for x in [-0.92, -0.32, 0.25, 0.86] { vent(b, "cab", &facing([x, NOSE + if x.abs() > 0.8 { 0.553 } else { 0.556 }, 1.63], 12.), 0.050, 0.026) }
    let s = b.on("cab", M::Cabin);
    s.block(&Frame::at([0.52, NOSE + 0.47, 1.73]).turn(0, -12.), [-0.23, -0.05, -0.04], [0.23, 0.05, 0.075], 0.03);
    let g = Frame::at([0.52, NOSE + 0.525, 1.735]).turn(0, -12.);
    let g = Frame { x: mul(g.x, -1.), y: g.z, z: g.y, ..g };
    b.on("cab", M::Trim).block(&g, [-0.20, -0.040, -0.01], [0.20, 0.052, 0.002], 0.004);
    for (x, says) in [(-0.135, 0.), (0.135, 0.3)] { dial(b, "cab", &g.move_([x, 0.005, 0.002]), 0.043, says) }
    screen(b, "cab", &g.move_([0., 0.005, 0.003]), 0.078, 0.040);
    // The lever on the hump, a tray with a cup, the brake's handle, pedals.
    b.on("cab", M::Rubber).turned(&Frame::at([0.24, NOSE + 0.92, 1.36]), &[[0.075, 0.], [0.068, 0.015], [0.055, 0.03], [0.050, 0.045], [0.035, 0.06], [0.014, 0.075]], 16);
    b.on("cab", M::Metal).tube(&curve(&[[0.24, NOSE + 0.92, 1.42], [0.245, NOSE + 0.94, 1.54], [0.26, NOSE + 0.93, 1.66]], 4), &|_| 0.0085, 8);
    b.on("cab", M::Trim).turned(&Frame::at([0.26, NOSE + 0.93, 1.65]), &[[0.012, 0.], [0.024, 0.02], [0.028, 0.045], [0.020, 0.066], [0., 0.072]], 14);
    b.on("cab", M::Trim).slab(&Frame::at([-0.10, NOSE + 1.05, 1.36]), &boxed(-0.17, -0.22, 0.17, 0.22, 0.04), 0., 0.022, 0.008);
    for y in [-0.12, 0.02] { b.on("cab", M::Cabin).hoop(&Frame::at([-0.02, NOSE + 1.05 + y, 1.38]), &[[0.046, 0.], [0.046, 0.016], [0.039, 0.018], [0.038, 0.002]], 20) }
    b.on("cab", M::Plate).turned(&Frame::at([-0.02, NOSE + 0.93, 1.382]), &[[0.028, 0.], [0.037, 0.10], [0.038, 0.104], [0.035, 0.104], [0.034, 0.085], [0., 0.085]], 18);
    b.on("cab", M::Red).turned(&Frame::at([0.33, NOSE + 1.12, 1.365]), &[[0.014, 0.], [0.014, 0.03], [0.024, 0.036], [0.024, 0.05], [0., 0.054]], 12);
    pedals(b, "cab", &facing([0.52, NOSE + 0.44, 1.20], -28.), &[(-0.15, 0.028, 0.055), (0., 0.045, 0.035), (0.13, 0.036, 0.035)]);
    for x in [-0.75, 0.75] { b.on("cab", M::Rubber).slab(&Frame::at([x, NOSE + 0.85, 1.08]), &boxed(-0.28, -0.26, 0.28, 0.24, 0.04), 0., 0.010, 0.004); for i in 0..9 { b.on("cab", M::Rubber).block(&Frame::at([x, NOSE + 0.64 + 0.05 * i as f64, 1.088]), [-0.24, -0.007, 0.], [0.24, 0.007, 0.006], 0.002) } }
    // Its back wall in cloth, a net, a coat's hook; over the screen a shelf with a radio, two visors, a lamp.
    let back = |x: f64, z: f64, o: f64| [x, BACK - 0.034 - o, z];
    b.on("cab", M::Cabin).slab(&Frame { o: [0., BACK - 0.03, 0.], x: [1., 0., 0.], y: [0., 0., 1.], z: [0., -1., 0.] }, &round(&[(-1.10, 1.08, 0.02), (1.10, 1.08, 0.02), (1.09, 2.66, 0.08), (0.9, 2.82, 0.12), (-0.9, 2.82, 0.12), (-1.09, 2.66, 0.08)], 3), 0., 0.030, 0.006);
    for x in [-0.70, 0., 0.70] { b.on("cab", M::Seat).slab(&Frame { o: back(x, 2.02, 0.025), x: [1., 0., 0.], y: [0., 0., 1.], z: [0., -1., 0.] }, &boxed(-0.32, -0.55, 0.32, 0.55, 0.05), 0., 0.028, 0.018); for d in [-0.16, 0., 0.16] { b.on("cab", M::Cabin).block(&Frame::HERE, [x + d - 0.003, BACK - 0.090, 1.52], [x + d + 0.003, BACK - 0.084, 2.52], 0.002) } }
    // Ends of a curtain gathered at both sides of it.
    let n = b.sides(28, 14);
    b.pair(|b| b.on("cab", M::Seat).grid(&|u, v| [1.05 - 0.055 * v - 0.018 * (u * 44.).sin() * (0.7 + 0.3 * v), BACK - 0.10 - 0.22 * u, mix(1.62, 2.62, v)], n, 2, true));
    b.on("cab", M::Trim).tube(&curve(&[[-1.03, BACK - 0.06, 2.64], [-1.05, NOSE + 1.45, 2.66], [-1.05, NOSE + 1.2, 2.66]], 3), &|_| 0.006, 6);
    let shelf = facing([0., NOSE + 0.70, 2.66], -24.);
    // A blind drawn part of the way down before who drives, its rod across the screen, a bar in its hem with a cord.
    let k = Cab::new();
    let pane = |x: f64, z: f64, o: f64| add(k.at(k.nose(x, z)), [0., o, 0.]);
    let rod: Vec<P> = (0..=8).map(|i| pane(mix(-0.86, 0.86, i as f64 / 8.), 2.575, 0.085)).collect();
    b.on("cab", M::Trim).tube(&rod, &|_| 0.017, 10);
    b.on("cab", M::Seat).grid(&|u, v| pane(mix(0.86, 0.06, u), mix(2.575, 2.400, v), 0.082 + 0.004 * (u * 31.).sin() * v), 10, 3, true);
    b.on("cab", M::Seat).grid(&|u, v| pane(mix(0.06, 0.86, u), mix(2.575, 2.400, v), 0.078 + 0.004 * ((1. - u) * 31.).sin() * v), 10, 3, true);
    b.on("cab", M::Trim).tube(&(0..=5).map(|i| pane(mix(0.055, 0.865, i as f64 / 5.), 2.398, 0.080)).collect::<Vec<_>>(), &|_| 0.0085, 8);
    b.on("cab", M::Rope).tube(&[pane(0.46, 2.398, 0.09), pane(0.46, 2.31, 0.10)], &|_| 0.0025, 5);
    b.on("cab", M::Trim).turned(&Frame::at(add(pane(0.46, 2.31, 0.10), [0., 0., -0.026])), &[[0.004, 0.], [0.009, 0.004], [0.009, 0.020], [0.003, 0.027]], 10);
    // On the dash: long slots that blow on the screen, a mat, papers on a board, a bright line along its brow.
    for x in [-0.60, -0.20, 0.26, 0.70] {
        let f = Frame::at([x, NOSE + if x.abs() > 0.65 { 0.235 } else { 0.195 }, 1.668]);
        b.on("cab", M::Trim).slab(&f, &boxed(-0.150, -0.022, 0.150, 0.022, 0.010), -0.01, 0.005, 0.002);
        for i in 0..12 { b.on("cab", M::Metal).block(&f.move_([-0.132 + 0.024 * i as f64, 0., 0.004]), [-0.0016, -0.017, 0.], [0.0016, 0.017, 0.0035], 0.) }
    }
    b.on("cab", M::Rubber).slab(&Frame::at([-0.42, NOSE + 0.325, 1.673]).turn(0, 3.), &boxed(-0.27, -0.075, 0.27, 0.075, 0.02), -0.004, 0.005, 0.002);
    let board = Frame::at([-0.50, NOSE + 0.325, 1.679]).turn(0, 3.).turn(2, 11.);
    b.on("cab", M::Wood).slab(&board, &boxed(-0.150, -0.062, 0.150, 0.062, 0.010), 0., 0.005, 0.001);
    b.on("cab", M::Plate).slab(&board, &boxed(-0.140, -0.054, 0.125, 0.054, 0.002), 0.004, 0.0075, 0.);
    for i in 0..7 { b.on("cab", M::Ink).block(&board, [-0.122, 0.036 - 0.011 * i as f64, 0.0072], [0.02 + 0.017 * ((i * 5) % 6) as f64, 0.0385 - 0.011 * i as f64, 0.0079], 0.) }
    b.on("cab", M::Metal).block(&board, [0.118, -0.030, 0.004], [0.146, 0.030, 0.013], 0.003);
    b.on("cab", M::Metal).swept(&curve(&[[-0.96, NOSE + 0.420, 1.612], [-0.80, NOSE + 0.556, 1.612], [-0.30, NOSE + 0.560, 1.612], [0.10, NOSE + 0.560, 1.612]], 4), &|_| boxed(-0.006, -0.004, 0.006, 0.004, 0.0015), [0., 0., 1.], false);
    b.on("cab", M::Cabin).slab(&shelf, &boxed(-0.84, -0.075, 0.84, 0.075, 0.025), -0.14, 0.012, 0.010);
    for (x, w) in [(-0.58, 0.20), (0.58, 0.20)] { b.on("cab", M::Trim).slab(&shelf, &boxed(x - w, -0.052, x + w, 0.052, 0.018), 0.008, 0.015, 0.003); b.on("cab", M::Metal).block(&shelf, [x - 0.03, -0.050, 0.014], [x + 0.03, -0.038, 0.020], 0.002) }
    screen(b, "cab", &shelf.move_([-0.10, 0.012, 0.014]), 0.075, 0.026);
    for x in [0.03, 0.09] { knob(b, "cab", &shelf.move_([x, 0.012, 0.012]), 0.015) }
    buttons(b, "cab", &shelf.move_([0.19, 0.01, 0.013]), [3, 2], [0.026, 0.022]);
    for x in [-0.50, 0.50] { visor(b, "cab", &facing([x, NOSE + 0.47, 2.60], -38.), 0.30, 0.075) }
    b.on("cab", M::Lamp).block(&Frame::at([0., NOSE + 1.15, 2.852]), [-0.09, -0.035, 0.], [0.09, 0.035, 0.014], 0.005);
    b.on("cab", M::Seat).grid(&|u, v| { let (x, y) = (mix(-1.06, 1.06, 1. - u), mix(NOSE + 0.76, BACK - 0.04, v)); [x, y, 2.862 - 0.17 * (x / 1.06).abs().powi(6) - 0.03 * (1. - v).powi(6)] }, 14, 6, true);
    for s in [-1., 1.] { belt(b, "cab", [1.045 * s, NOSE + 1.56, 2.24], [1.045 * s, NOSE + 1.40, 1.16], [-s, 0., 0.], [0.30 * s, NOSE + 1.34, 1.52]) }
    let f = Frame::along([0.52, NOSE + 0.74, 1.60], [0., 0.50, 0.86], [1., 0., 0.]);
    b.bone("steering", "cab", f.o, f.z);
    b.on("cab", M::Cabin).turned(&f, &[[0.05, -0.36], [0.05, -0.05], [0.04, -0.035]], 12);
    steering(b, "steering", &f, 0.235);
    stalks(b, "cab", &f, 0.235);
    for (n, x) in [("seat_l", 0.52), ("seat_r", -0.52)] {
        seat(b, "cab", &Frame::at([x, NOSE + 1.22, 1.44]), 0.64, true);
        // It stands on a bellows over its spring, in rails.
        b.on("cab", M::Rubber).turned(&Frame::at([x, NOSE + 1.24, 1.10]), &(0..=8).map(|i| [if i % 2 == 0 { 0.19 } else { 0.165 }, 0.022 * i as f64]).collect::<Vec<_>>(), 20);
        for d in [-0.17, 0.17] { b.on("cab", M::Metal).block(&Frame::HERE, [x + d - 0.018, NOSE + 0.98, 1.08], [x + d + 0.018, NOSE + 1.56, 1.10], 0.004) }
        // The rest folds down beside it.
        let s = if x > 0. { -1. } else { 1. };
        cushion(b.on("cab", M::Seat), &Frame::at([x + s * 0.285, NOSE + 1.34, 1.74]).turn(0, 4.), [0.062, 0.32, 0.055], 4., 14);
        b.point(n, "cab", [x, NOSE + 1.26, 1.52], [0.; 3]);
    }
    for (n, s) in [("hand_l", 1.), ("hand_r", -1.)] { b.point(n, "steering", f.of([s * 0.235, 0., 0.]), [0.; 3]) }
}

/// The box: ribbed walls in a frame of rails, a door in two halves with their locking bars.
fn cargo(b: &mut Rig) {
    let c = "chassis";
    let (x, y0, y1, z0, z1) = (1.22, -1.52, 3.74, 1.10, 3.42);
    let m = M::Second;
    // Floor on its bearers.
    b.on(c, M::Steel).block(&Frame::HERE, [-x, y0, z0], [x, y1, z0 + 0.05], 0.006);
    for i in 0..12 { let y = mix(y0 + 0.12, y1 - 0.12, i as f64 / 11.); b.on(c, M::Steel).block(&Frame::HERE, [-x + 0.02, y - 0.025, z0 - 0.095], [x - 0.02, y + 0.025, z0 + 0.002], 0.006) }
    // Walls of pressed sheet: ribs stand out all along.
    let ribs = |n: usize, long: f64| -> Vec<Q> { let w = long / n as f64; let mut v = vec![[0., 0.]]; for i in 0..n { let a = w * i as f64; v.extend([[a + w * 0.34, 0.], [a + w * 0.42, 0.030], [a + w * 0.76, 0.030], [a + w * 0.84, 0.]]) } v.push([long, 0.]); v };
    for s in [1., -1.] {
        let l = ribs(20, y1 - y0 - 0.16);
        let row = |z: f64| -> Vec<P> { let v: Vec<P> = l.iter().map(|q| [s * (x - 0.022 + q[1]), y0 + 0.08 + q[0], z]).collect(); if s > 0. { v } else { v.into_iter().rev().collect() } };
        b.on(c, m).loft(&[row(z0 + 0.08), row(z1 - 0.08)], false, [false; 2]);
        // The rails have sharp edges: from a bevel the lower levels keep only its slant, and a flat rail shines as if bent.
        for z in [z0 + 0.03, z1 - 0.04] { b.on(c, M::Metal).block(&Frame::HERE, [if s > 0. { x - 0.06 } else { -x - 0.014 }, y0 + 0.05, z - 0.055], [if s > 0. { x + 0.014 } else { -x + 0.06 }, y1 - 0.02, z + 0.055], 0.) }
        // Rivets where the ribs meet its rails, and a rail at half its height inside each hollow.
        for i in 0..20 { for z in [z0 + 0.105, z1 - 0.115] { let y = y0 + 0.08 + (y1 - y0 - 0.16) * (i as f64 + 0.10) / 20.; b.on(c, M::Metal).stud([s * (x - 0.022), y, z], [s, 0., 0.], 0.009, 8) } for z in [z0 + 0.018, z1 - 0.012] { let y = y0 + 0.2 + (y1 - y0 - 0.4) * i as f64 / 19.; b.on(c, M::Metal).stud([s * (x + 0.012), y, z], [s, 0., 0.], 0.008, 8) } }
        // Reflectors along it.
        for i in 0..4 { let y = mix(y0 + 0.5, y1 - 0.4, i as f64 / 3.); b.on(c, M::Amber).block(&Frame::HERE, [if s > 0. { x + 0.008 } else { -x - 0.018 }, y - 0.045, z0 + 0.015], [if s > 0. { x + 0.018 } else { -x - 0.008 }, y + 0.045, z0 + 0.045], 0.003) }
    }
    let l = ribs(10, 2. * x - 0.16);
    let row = |z: f64| -> Vec<P> { l.iter().map(|q| [-x + 0.08 + q[0], y0 + 0.022 - q[1], z]).collect() };
    b.on(c, m).loft(&[row(z0 + 0.08), row(z1 - 0.08)], false, [false; 2]);
    for z in [z0 + 0.03, z1 - 0.04] { b.on(c, M::Metal).block(&Frame::HERE, [-x + 0.05, y0 - 0.014, z - 0.060], [x - 0.05, y0 + 0.06, z + 0.060], 0.) }
    for (px, py) in [(-x + 0.04, y0 + 0.04), (x - 0.04, y0 + 0.04), (-x + 0.04, y1 - 0.04), (x - 0.04, y1 - 0.04)] {
        b.on(c, M::Metal).block(&Frame::HERE, [px - 0.055, py - 0.055, z0 - 0.03], [px + 0.055, py + 0.055, z1 + 0.02], 0.012);
        for z in [z0, z1 - 0.03] { b.on(c, M::Steel).block(&Frame::at([px, py, z]), [-0.064, -0.064, -0.05], [0.064, 0.064, 0.05], 0.012) }
    }
    b.on(c, m).block(&Frame::HERE, [-x + 0.01, y0 + 0.02, z1 - 0.02], [x - 0.01, y1 - 0.02, z1 + 0.012], 0.01);
    for i in 0..9 { let y = mix(y0 + 0.3, y1 - 0.3, i as f64 / 8.); b.on(c, m).block(&Frame::HERE, [-x + 0.1, y - 0.03, z1 + 0.005], [x - 0.1, y + 0.03, z1 + 0.024], 0.008) }
    for z in [z0 + 0.03, z1 - 0.04] { b.on(c, M::Metal).block(&Frame::HERE, [-x + 0.09, y1 - 0.09, z - 0.06], [x - 0.09, y1, z + 0.06], 0.) }
    for px in [-x + 0.14, x - 0.14] { b.on(c, M::Red).block(&Frame::HERE, [px - 0.05, y1, z1 - 0.055], [px + 0.05, y1 + 0.014, z1 - 0.025], 0.003) }
    b.pair(|b| {
        let d = "cargo_door_l";
        b.bone(d, c, [x - 0.085, y1 + 0.02, 2.2], [0., 0., 1.]);
        let f = Frame { o: [0., y1 - 0.02, 0.], x: [-1., 0., 0.], y: [0., 0., 1.], z: [0., 1., 0.] };
        let (a0, a1, h0, h1) = (-x + 0.10, -0.006, z0 + 0.10, z1 - 0.11);
        b.on(d, m).slab(&f, &boxed(a0, h0, a1, h1, 0.01), -0.02, 0.012, 0.005);
        for i in 0..3 { let (u, v) = (mix(h0, h1, i as f64 / 3.) + 0.06, mix(h0, h1, (i + 1) as f64 / 3.) - 0.06); b.on(d, m).slab(&f, &boxed(a0 + 0.07, u, a1 - 0.07, v, 0.03), 0.010, 0.024, 0.008) }
        b.on(d, M::Rubber).swept(&boxed(a0, h0, a1, h1, 0.01).iter().map(|q| f.of([q[0], q[1], 0.008])).collect::<Vec<_>>(), &|_| boxed(-0.012, -0.010, 0.012, 0.010, 0.004), f.z, true);
        // Inside: a frame round boards, rails that loads rub on, a pull and a label's plate.
        for (p, q) in [([a0 + 0.02, h0 + 0.02], [a0 + 0.075, h1 - 0.02]), ([a1 - 0.075, h0 + 0.02], [a1 - 0.02, h1 - 0.02]), ([a0 + 0.075, h0 + 0.02], [a1 - 0.075, h0 + 0.09]), ([a0 + 0.075, h1 - 0.09], [a1 - 0.075, h1 - 0.02])] { b.on(d, M::Metal).block(&f, [p[0], p[1], -0.040], [q[0], q[1], -0.018], 0.006) }
        for i in 1..6 { let v = mix(h0, h1, i as f64 / 6.); b.on(d, M::Metal).block(&f, [a0 + 0.075, v - 0.028, -0.034], [a1 - 0.075, v + 0.028, -0.018], 0.006); for u in [a0 + 0.14, (a0 + a1) / 2., a1 - 0.14] { b.on(d, M::Steel).stud(f.of([u, v, -0.034]), mul(f.z, -1.), 0.009, 8) } }
        for i in 1..5 { let u = mix(a0 + 0.075, a1 - 0.075, i as f64 / 5.); b.on(d, M::Trim).block(&f, [u - 0.003, h0 + 0.09, -0.0212], [u + 0.003, h1 - 0.09, -0.018], 0.) }
        b.on(d, M::Rubber).swept(&boxed(a0 + 0.008, h0 + 0.008, a1 - 0.008, h1 - 0.008, 0.01).iter().map(|q| f.of([q[0], q[1], -0.022])).collect::<Vec<_>>(), &|_| boxed(-0.010, -0.010, 0.010, 0.010, 0.004), f.z, true);
        b.on(d, M::Second).tube(&curve(&[f.of([a1 - 0.12, h0 + 0.95, -0.036]), f.of([a1 - 0.13, h0 + 0.90, -0.075]), f.of([a1 - 0.13, h0 + 0.70, -0.075]), f.of([a1 - 0.12, h0 + 0.65, -0.036])], 4), &|_| 0.010, 8);
        for u in [a1 - 0.20, a1 - 0.72] {
            b.on(d, M::Metal).rod(f.of([u, h0 - 0.05, 0.050]), f.of([u, h1 + 0.05, 0.050]), 0.017, 10);
            for v in [h0 + 0.02, h0 + 0.75, h1 - 0.75, h1 - 0.02] { b.on(d, M::Steel).block(&f, [u - 0.045, v - 0.030, 0.012], [u + 0.045, v + 0.030, 0.070], 0.008) }
            b.on(d, M::Steel).swept(&[f.of([u, h0 + 0.62, 0.075]), f.of([u + 0.20, h0 + 0.615, 0.082]), f.of([u + 0.42, h0 + 0.60, 0.075])], &|_| boxed(-0.017, -0.006, 0.017, 0.006, 0.004), f.z, false);
            b.on(d, M::Steel).block(&f, [u + 0.32, h0 + 0.565, 0.010], [u + 0.40, h0 + 0.65, 0.066], 0.006);
        }
        for i in 0..4 { let v = mix(h0 + 0.15, h1 - 0.15, i as f64 / 3.); b.on(d, M::Steel).block(&f, [a0 - 0.02, v - 0.035, 0.012], [a0 + 0.20, v + 0.035, 0.022], 0.003); b.on(d, M::Steel).rod(f.of([a0 - 0.012, v - 0.045, 0.022]), f.of([a0 - 0.012, v + 0.045, 0.022]), 0.016, 8) }
    });
    let _ = drawn_in;
}
