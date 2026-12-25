//! A lorry: a cab that tips forward over its engine, a frame of two beams, and a box behind it with doors.

use super::car::{bars, drawn_in, glaze, plate};
use super::gear::*;
use super::rig::{Rig, M};
use super::shell::*;

/// The cab's skin: walls standing on a rounded plan, leaning a little in over the windscreen.
struct Cab { w: Wrap }

const HALF: f64 = 1.16;
const NOSE: f64 = -3.62;
const BACK: f64 = -1.86;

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
    let (d0, d1) = (0.98, 2.70);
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
    bars(b, "cab", &skin, [-k.nose(0.755, 1.2)[0], k.nose(0.755, 1.2)[0]], &rows, 0.012, 0.022, M::Trim);
    bars(b, "cab", &skin, [-k.nose(0.755, 1.2)[0], k.nose(0.755, 1.2)[0]], &[rows[5] + 0.015], 0.002, 0.012, M::Metal);
    b.on("cab", M::Metal).turned(&Frame::along(k.at([0., mix(rows[2], rows[3], 0.5)]), [0., -1., 0.], [1., 0., 0.]), &[[0.085, -0.01], [0.085, 0.006], [0.075, 0.012], [0.060, 0.012], [0.058, 0.006], [0., 0.008]], 24);
    let corner_top = round(&[(face_x, mask, 0.), (k.side(NOSE + 0.60, 1.60)[0], mask, 0.), (k.side(NOSE + 0.60, 1.60)[0], bump, 0.), (face_x, bump, 0.)], 1);
    b.on("cab", M::Trim).panel(&skin, &[[-door(1.2)[0][0], mask], [door(1.2)[0][0], mask], [door(1.2)[0][0], k.side(NOSE + 0.62, 1.86)[1]], [door(1.2)[0][0] + 0.13, dh], [k.nose(sx, z1)[0] + 0.02, dh], [-k.nose(sx, z1)[0] - 0.02, dh], [-door(1.2)[0][0] - 0.13, dh], [-door(1.2)[0][0], k.side(NOSE + 0.62, 1.86)[1]]], std::slice::from_ref(&screen), &l);
    glaze(b, "cab", &skin, &screen, 0.022, 0.20);
    b.pair(|b| {
        let cab = "cab";
        b.on(cab, M::Paint).panel(&skin, &corner_top, &[], &l);
        // The wall behind the door and over it, with a rib.
        let y = door(1.2);
        b.on(cab, M::Paint).panel(&skin, &[[y[0][0], bot], [end, bot], [end, top], [k.nose(sx, z1)[0] + 0.02, top], [k.nose(sx, z1)[0] + 0.02, dh], [y[0][0] + 0.13, dh], [y[1][0], dh], [y[1][0], dl], [y[0][0], dl]], &[], &l);
        b.bone("door_l", cab, [HALF, NOSE + 0.60, 1.8], [0., 0., 1.]);
        b.on("door_l", M::Paint).panel(&skin, &dq, std::slice::from_ref(&win), &Lay { deep: 0.045, back: true, ..l });
        glaze(b, "door_l", &skin, &win, 0.016, 0.22);
        let h = k.at([y[1][0] - 0.10, wl - 0.10]);
        b.on("door_l", M::Trim).block(&Frame::at(h), [-0.004, -0.11, -0.035], [0.006, 0.055, 0.035], 0.003);
        b.on("door_l", M::Trim).tube(&curve(&[add(h, [0.002, -0.095, 0.]), add(h, [0.035, -0.08, 0.]), add(h, [0.035, 0.03, 0.]), add(h, [0.002, 0.045, 0.])], 3), &|_| 0.009, 8);
        for z in [1.15, 2.35] { b.on(cab, M::Trim).rod([HALF - 0.002, NOSE + 0.60, z - 0.05], [HALF - 0.002, NOSE + 0.60, z + 0.05], 0.013, 8) }
        // Steps up to it, a rail to hold.
        for (z, x) in [(0.42, 0.06), (0.70, 0.)] {
            let f = Frame::at([HALF - 0.17 + x * 0.5, NOSE + 1.02, z]);
            b.on(cab, M::Steel).block(&f, [-0.13, -0.24, -0.012], [0.13, 0.24, 0.012], 0.004);
            for i in 0..8 { b.on(cab, M::Steel).block(&f, [-0.11, -0.215 + 0.0585 * i as f64, 0.01], [0.11, -0.195 + 0.0585 * i as f64, 0.020], 0.002) }
        }
        b.on(cab, M::Trim).panel(&|q: Q| [HALF + 0.004, q[0], q[1]], &round(&[(NOSE + 0.60, 0.36, 0.03), (NOSE + 1.36, 0.36, 0.03), (NOSE + 1.42, 0.93, 0.02), (NOSE + 0.60, 0.93, 0.02)], 2), &[boxed(NOSE + 0.75, 0.44, NOSE + 1.28, 0.60, 0.03), boxed(NOSE + 0.75, 0.715, NOSE + 1.28, 0.87, 0.03)], &Lay { step: 0.3, gap: 0., deep: 0.03, r: 0.006, ..l });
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
    // The brow between the screen and the roof.
    let brow = k.nose(sx, z1)[0] + 0.02;
    b.on("cab", M::Paint).panel(&skin, &[[-brow, dh], [brow, dh], [brow, top], [-brow, top]], &[], &l);
    b.on("cab", M::Paint).slab(&Frame { o: [0., BACK, 0.], x: [-1., 0., 0.], y: [0., 0., 1.], z: [0., 1., 0.] }, &round(&[(-HALF + 0.01, 0.64, 0.02), (HALF - 0.01, 0.64, 0.02), (HALF - 0.04, 2.70, 0.10), (0.7, 2.885, 0.3), (-0.7, 2.885, 0.3), (-HALF + 0.04, 2.70, 0.10)], 3), -0.03, 0.006, 0.006);
    // A hatch before it, with a seal under its lid.
    let lid = Frame::at([0., NOSE + 0.84, 2.900]).turn(0, 2.);
    b.on("cab", M::Rubber).block(&lid, [-0.335, -0.185, -0.03], [0.335, 0.185, 0.012], 0.010);
    b.on("cab", M::Paint).block(&lid, [-0.35, -0.20, 0.012], [0.35, 0.20, 0.036], 0.011);
    let wind = |u: f64, v: f64| { let x = (2. * u - 1.) * (0.96 - 0.05 * v); let bow = 1. - (2. * u - 1.).powi(6); [x, NOSE + 0.95 + 0.82 * v.powf(0.75) - 0.06 * bow, 2.86 + 0.56 * v.powf(1.25) * (0.80 + 0.20 * bow)] };
    b.on("cab", M::Paint).grid(&wind, 16, 8, true);
    for s in [-1., 1.] { let mut f = Shell::default(); let o: Vec<Q> = (0..=8).map(|i| { let p = wind(1., i as f64 / 8.); [p[1], p[2]] }).chain([[NOSE + 1.77, 2.86]]).collect(); f.slab(&Frame { o: [0.915, 0., 0.], x: [0., 1., 0.], y: [0., 0., 1.], z: [1., 0., 0.] }, &o, 0., 0.03, 0.008); b.on("cab", M::Paint).add(&f.put(&Frame::HERE, [s, 1., 1.])) }
    for x in [-0.62, 0., 0.62] { let p = k.at([k.w.col(0.0) + x * 0.9, k.w.row(10.9)]); let p = [x, p[1] + 0.05, 2.90]; b.on("cab", M::Amber).block(&Frame::at(p), [-0.05, -0.03, -0.02], [0.05, 0.03, 0.022], 0.012) }
    // A sun visor over the screen, wipers.
    let vis: Vec<P> = (0..=14).map(|i| { let q = [mix(-k.nose(0.93, 2.62)[0], k.nose(0.93, 2.62)[0], i as f64 / 14.), k.nose(0., 2.655)[1]]; add(k.at(q), [0., -0.13, -0.01]) }).collect();
    b.on("cab", M::Trim).swept(&vis, &|_| vec![[-0.10, -0.045], [-0.09, -0.052], [0.12, 0.028], [0.12, 0.036], [0.0, 0.004]], [0., 0., 1.], false);
    wipers(b, "cab", &skin, &[(-0.50, 0.42), (0.10, 0.42), (0.68, 0.36)], k.nose(0., z0 - 0.045)[1], 0.62);
    // ---- bumper on the frame: a deep moulding with lamps let into it
    let s = |q: Q| { let p = k.w.at([q[0].abs().min(k.w.long()), k.w.row(1.)]); let o = 0.035 + 0.02 * ease(0.36, 0.5, q[1]) - 0.02 * ease(0.80, 0.95, q[1]); let n = unit([p[0] * 0.25, -1.0 + ease(0.9, 1.15, p[0]), 0.]); let p = mad(p, n, o); [p[0] * q[0].signum(), p[1], q[1]] };
    let lamp = |x: f64| round(&[(x - 0.20, 0.55, 0.03), (x + 0.24, 0.55, 0.05), (x + 0.24, 0.76, 0.05), (x - 0.16, 0.76, 0.05)], 3);
    let step = boxed(-0.42, 0.40, 0.42, 0.50, 0.02);
    let (h0, h1) = (lamp(0.86), mirror_line(&lamp(0.86)));
    let side_end = k.side(NOSE + 0.585, 1.2)[0];
    b.on(c, M::Paint).panel(&s, &round(&[(-side_end, 0.36, 0.03), (side_end, 0.36, 0.03), (side_end, 0.93, 0.02), (-side_end, 0.93, 0.02)], 3), &[h0.clone(), h1.clone(), step.clone()], &Lay { deep: 0.05, r: 0.008, ..l });
    b.on(c, M::Trim).panel(&s, &step, &[], &Lay { gap: 0., r: 0., deep: 0., out: -0.05, ..l });
    plate(b, c, add(s([0., 0.68]), [0., -0.004, 0.]), [0., -1., 0.], 1.);
    b.pair(|b| {
        b.on(c, M::Trim).panel(&s, &h0, &[], &Lay { gap: 0., r: 0., deep: 0., out: -0.085, ..l });
        for (x, r) in [(0.775, 0.072), (0.955, 0.060)] { let p = s([x, 0.655]); let n = unit(add(way(&s, [x, 0.655]), [0., -0.8, 0.])); bowl(b, c, &Frame::along(mad(p, n, -0.035), n, [1., 0., 0.]), r, M::Lamp) }
        b.on(c, M::Glass).panel(&s, &h0, &[], &Lay { gap: 0.002, r: 0.003, deep: 0.004, out: 0.001, ..l });
        let q = s([1.17, 0.655]);
        b.on(c, M::Amber).block(&Frame::at(q), [-0.03, -0.05, -0.05], [0.012, 0.05, 0.05], 0.008);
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
    // Engine, gearbox, shaft, back axle.
    s.block(&Frame::HERE, [-0.33, -3.05, 0.62], [0.33, -2.15, 1.18], 0.05);
    s.block(&Frame::HERE, [-0.22, -2.95, 1.16], [0.22, -2.25, 1.30], 0.05);
    for i in 0..6 { s.rod([0.33, -2.95 + 0.14 * i as f64, 1.05], [0.42, -2.95 + 0.14 * i as f64, 1.0], 0.035, 10) }
    s.block(&Frame::HERE, [-0.17, -2.15, 0.68], [0.17, -1.5, 1.02], 0.06);
    s.rod([0., -1.5, 0.84], [0., 1.55, 0.66], 0.05, 14);
    for (y, z) in [(-1.46, 0.838), (0.02, 0.752), (1.50, 0.665)] { s.turned(&Frame { o: [0., y, z], x: [1., 0., 0.], y: [0., 0., 1.], z: [0., -1., 0.] }, &[[0.05, -0.08], [0.085, -0.05], [0.085, 0.05], [0.05, 0.08]], 12) }
    // Tank, battery box, air bottles, guards along the sides.
    b.on(c, M::Metal).slab(&Frame { o: [-0.90, 0., 0.68], x: [1., 0., 0.], y: [0., 0., 1.], z: [0., -1., 0.] }, &boxed(-0.27, -0.27, 0.27, 0.27, 0.09), -0.55, 0.95, 0.015);
    for y in [-0.68, 0.0, 0.40] { let o = round(&[(-0.278, -0.278, 0.09), (0.278, -0.278, 0.09), (0.278, 0.278, 0.09), (-0.278, 0.278, 0.09)], 4); b.on(c, M::Steel).swept(&o.iter().map(|q| [-0.90 + q[0], y, 0.68 + q[1]]).collect::<Vec<_>>(), &|_| boxed(-0.028, -0.004, 0.028, 0.004, 0.001), [0., 1., 0.], true) }
    b.on(c, M::Trim).turned(&Frame { o: [-1.12, -0.80, 0.93], x: [1., 0., 0.], y: [0., 1., 0.], z: [-0.35, 0., 0.94] }, &[[0.055, 0.], [0.055, 0.03], [0.045, 0.038], [0., 0.04]], 16);
    b.on(c, M::Trim).block(&Frame::HERE, [0.62, -1.05, 0.44], [1.12, -0.35, 0.92], 0.02);
    b.on(c, M::Trim).block(&Frame::HERE, [0.61, -1.06, 0.80], [1.13, -0.34, 0.94], 0.02);
    for (y, z) in [(-0.02, 0.56), (-0.02, 0.80)] { b.on(c, M::Second).turned(&Frame { o: [0.88, y + 0.35, z], x: [1., 0., 0.], y: [0., 0., 1.], z: [0., 1., 0.] }, &[[0.03, -0.38], [0.085, -0.365], [0.108, -0.33], [0.108, 0.33], [0.085, 0.365], [0.03, 0.38]], 18) }
    b.pair(|b| {
        for z in [0.50, 0.74] { b.on(c, M::Metal).swept(&[[1.20, 0.62, z], [1.20, 1.28, z]], &|_| boxed(-0.012, -0.045, 0.012, 0.045, 0.005), [0., 0., 1.], false) }
        for y in [0.72, 1.18] { b.on(c, M::Steel).block(&Frame::HERE, [1.165, y - 0.025, 0.42], [1.192, y + 0.025, 1.05], 0.004) }
        // Mudguards and flaps.
        for (y, a) in [(-2.52, 0.60), (2.02, 0.60)] {
            let x = if y < 0. { [0.80, 1.14] } else { [0.60, 1.20] };
            let l: Vec<Q> = arc(y, 0.50, a, if y < 0. { -8. } else { 8. }, if y < 0. { 188. } else { 172. }, 20);
            b.on(if y < 0. { "cab" } else { c }, M::Trim).loft(&[l.iter().map(|q| [x[0], q[0], q[1]]).collect::<Vec<_>>(), l.iter().map(|q| [x[1], q[0], q[1]]).collect(), l.iter().map(|q| [x[1] + 0.012, y + (q[0] - y) * 0.985, 0.50 + (q[1] - 0.50) * 0.985 - 0.02]).collect()], false, [false; 2]);
            b.on(if y < 0. { "cab" } else { c }, M::Trim).loft(&[l.iter().rev().map(|q| [x[0], y + (q[0] - y) * 0.99, 0.50 + (q[1] - 0.50) * 0.99]).collect::<Vec<_>>(), l.iter().rev().map(|q| [x[1], y + (q[0] - y) * 0.99, 0.50 + (q[1] - 0.50) * 0.99]).collect()], false, [false; 2]);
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
    b.on(c, M::Metal).turned(&Frame::at([-1.02, BACK + 0.17, 0.95]), &[[0.05, -0.3], [0.05, 0.], [0.095, 0.03], [0.10, 0.06], [0.10, 1.05], [0.095, 1.08], [0.055, 1.12], [0.055, 1.80]], 20);
    mouth(b, c, &Frame::along([-1.02, BACK + 0.17, 2.90], [0., 0.35, 1.], [1., 0., 0.]), 0.056, 0.18);
    cargo(b);
    // ---- wheels
    let w = Wheel { r: 0.50, wide: 0.29, rim: 0.292, tread: Tread::Truck, kind: Rim::Truck, disc: 0.20 };
    b.pair(|b| {
        for (n, x, y, twin) in [("front_l", 1.00, -2.52, false), ("rear_l", 1.03, 2.02, true)] {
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
        b.on(bone, M::Trim).turned(&f, &[[0.020, -0.01], [0.020, 0.012], [0.012, 0.024], [0., 0.026]], 10);
        b.on(bone, M::Trim).swept(&[on(*x, foot, 0.020), on(x - long * 0.5, foot + 0.045, 0.024), on(x - long, foot + 0.075, 0.018)], &|t| boxed(-0.012 + 0.006 * t, -0.004, 0.012 - 0.006 * t, 0.004, 0.002), way(s, [*x, foot]), false);
        let n = 8;
        b.on(bone, M::Rubber).swept(&(0..=n).map(|i| on(x - long + mix(-0.5, 0.5, i as f64 / n as f64) * blade, foot + 0.075 + 0.012 * (i as f64 / n as f64 - 0.5), 0.009)).collect::<Vec<_>>(), &|_| vec![[-0.006, 0.005], [-0.002, -0.009], [0.002, -0.009], [0.006, 0.005], [0., 0.010]], way(s, [*x, foot]), false);
    }
}

fn inside(b: &mut Rig) {
    let s = b.on("cab", M::Cabin);
    s.block(&Frame::HERE, [-1.10, NOSE + 0.20, 1.02], [1.10, BACK - 0.03, 1.08], 0.01);
    s.block(&Frame::HERE, [-0.36, NOSE + 0.55, 1.08], [0.36, BACK - 0.05, 1.36], 0.05);
    let o = round(&[(0.10, 1.66, 0.02), (0.42, 1.68, 0.06), (0.56, 1.60, 0.05), (0.48, 1.42, 0.05), (0.34, 1.20, 0.05), (0.10, 1.18, 0.02)], 3);
    s.loft(&[-1.09, -0.86, 0.86, 1.09].iter().map(|x| o.iter().map(|q| [-*x, NOSE + q[0] + if f64::abs(*x) > 1. { -0.02 } else { 0. }, q[1]]).collect()).collect::<Vec<_>>(), true, [true; 2]);
    s.block(&Frame::at([0.52, NOSE + 0.47, 1.73]).turn(0, -12.), [-0.23, -0.05, -0.04], [0.23, 0.05, 0.06], 0.03);
    let g = Frame::at([0.52, NOSE + 0.525, 1.735]).turn(0, -12.);
    let g = Frame { x: mul(g.x, -1.), y: g.z, z: g.y, ..g };
    b.on("cab", M::Trim).block(&g, [-0.20, -0.040, -0.01], [0.20, 0.052, 0.002], 0.004);
    for (x, says) in [(-0.135, 0.), (0.135, 0.3)] { dial(b, "cab", &g.move_([x, 0.005, 0.002]), 0.043, says) }
    screen(b, "cab", &g.move_([0., 0.005, 0.003]), 0.078, 0.040);
    let f = Frame::along([0.52, NOSE + 0.72, 1.60], [0., 0.50, 0.86], [1., 0., 0.]);
    b.bone("steering", "cab", f.o, f.z);
    b.on("cab", M::Cabin).turned(&f, &[[0.05, -0.36], [0.05, -0.05], [0.04, -0.035]], 12);
    steering(b, "steering", &f, 0.235);
    for (n, x) in [("seat_l", 0.52), ("seat_r", -0.52)] {
        seat(b, "cab", &Frame::at([x, NOSE + 1.22, 1.44]), 0.64, true);
        b.on("cab", M::Cabin).turned(&Frame::at([x, NOSE + 1.24, 1.08]), &[[0.20, 0.], [0.18, 0.05], [0.13, 0.10], [0.16, 0.24]], 16);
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
    let ribs = |n: usize, long: f64| -> Vec<Q> { let w = long / n as f64; let mut v = vec![[0., 0.]]; for i in 0..n { let a = w * i as f64; v.extend([[a + w * 0.30, 0.], [a + w * 0.38, 0.018], [a + w * 0.72, 0.018], [a + w * 0.80, 0.]]) } v.push([long, 0.]); v };
    for s in [1., -1.] {
        let l = ribs(24, y1 - y0 - 0.16);
        let row = |z: f64| -> Vec<P> { let v: Vec<P> = l.iter().map(|q| [s * (x - 0.022 + q[1]), y0 + 0.08 + q[0], z]).collect(); if s > 0. { v } else { v.into_iter().rev().collect() } };
        b.on(c, m).loft(&[row(z0 + 0.08), row(z1 - 0.08)], false, [false; 2]);
        for z in [z0 + 0.03, z1 - 0.04] { b.on(c, M::Metal).block(&Frame::HERE, [if s > 0. { x - 0.06 } else { -x - 0.012 }, y0 + 0.05, z - 0.055], [if s > 0. { x + 0.012 } else { -x + 0.06 }, y1 - 0.02, z + 0.055], 0.008) }
        // Reflectors along it.
        for i in 0..4 { let y = mix(y0 + 0.5, y1 - 0.4, i as f64 / 3.); b.on(c, M::Amber).block(&Frame::HERE, [if s > 0. { x + 0.008 } else { -x - 0.018 }, y - 0.045, z0 + 0.015], [if s > 0. { x + 0.018 } else { -x - 0.008 }, y + 0.045, z0 + 0.045], 0.003) }
    }
    let l = ribs(10, 2. * x - 0.16);
    let row = |z: f64| -> Vec<P> { l.iter().map(|q| [-x + 0.08 + q[0], y0 + 0.022 - q[1], z]).collect() };
    b.on(c, m).loft(&[row(z0 + 0.08), row(z1 - 0.08)], false, [false; 2]);
    for (px, py) in [(-x + 0.04, y0 + 0.04), (x - 0.04, y0 + 0.04), (-x + 0.04, y1 - 0.04), (x - 0.04, y1 - 0.04)] {
        b.on(c, M::Metal).block(&Frame::HERE, [px - 0.055, py - 0.055, z0 - 0.03], [px + 0.055, py + 0.055, z1 + 0.02], 0.012);
        for z in [z0, z1 - 0.03] { b.on(c, M::Steel).block(&Frame::at([px, py, z]), [-0.064, -0.064, -0.05], [0.064, 0.064, 0.05], 0.012) }
    }
    b.on(c, m).block(&Frame::HERE, [-x + 0.01, y0 + 0.02, z1 - 0.02], [x - 0.01, y1 - 0.02, z1 + 0.012], 0.01);
    for i in 0..9 { let y = mix(y0 + 0.3, y1 - 0.3, i as f64 / 8.); b.on(c, m).block(&Frame::HERE, [-x + 0.1, y - 0.03, z1 + 0.005], [x - 0.1, y + 0.03, z1 + 0.024], 0.008) }
    for z in [z0 + 0.03, z1 - 0.04] { b.on(c, M::Metal).block(&Frame::HERE, [-x + 0.09, y1 - 0.09, z - 0.06], [x - 0.09, y1, z + 0.06], 0.008) }
    for px in [-x + 0.14, x - 0.14] { b.on(c, M::Red).block(&Frame::HERE, [px - 0.05, y1, z1 - 0.055], [px + 0.05, y1 + 0.014, z1 - 0.025], 0.003) }
    b.pair(|b| {
        let d = "cargo_door_l";
        b.bone(d, c, [x - 0.085, y1 + 0.02, 2.2], [0., 0., 1.]);
        let f = Frame { o: [0., y1 - 0.02, 0.], x: [-1., 0., 0.], y: [0., 0., 1.], z: [0., 1., 0.] };
        let (a0, a1, h0, h1) = (-x + 0.10, -0.006, z0 + 0.10, z1 - 0.11);
        b.on(d, m).slab(&f, &boxed(a0, h0, a1, h1, 0.01), -0.02, 0.012, 0.005);
        for i in 0..3 { let (u, v) = (mix(h0, h1, i as f64 / 3.) + 0.06, mix(h0, h1, (i + 1) as f64 / 3.) - 0.06); b.on(d, m).slab(&f, &boxed(a0 + 0.07, u, a1 - 0.07, v, 0.03), 0.010, 0.024, 0.008) }
        b.on(d, M::Rubber).swept(&boxed(a0, h0, a1, h1, 0.01).iter().map(|q| f.of([q[0], q[1], 0.008])).collect::<Vec<_>>(), &|_| boxed(-0.012, -0.010, 0.012, 0.010, 0.004), f.z, true);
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
