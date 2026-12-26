//! A hovercraft: an air-filled skirt of fingers under a flat hull, a cabin of plates with doors that slide, two fans in
//! rings behind it with the vanes that steer, a lift fan in the deck.

use super::car::{glaze, plate};
use super::fit::*;
use super::gear::*;
use super::rig::{Rig, M};
use super::shell::*;
use std::f64::consts::TAU;

/// The hull's edge seen from above, counter-clockwise, at `n` even steps, each with its way out.
fn edge(n: usize, inn: f64) -> Vec<(Q, Q)> {
    let o = round(&[(-1.72, 4.05, 0.42), (-1.86, 2.4, 1.), (-1.86, -2.3, 2.2), (-1.18, -4.02, 0.95), (0., -4.26, 2.), (1.18, -4.02, 0.95), (1.86, -2.3, 2.2), (1.86, 2.4, 1.), (1.72, 4.05, 0.42)].map(|(x, y, r): (f64, f64, f64)| (x, y, r)), 10);
    let mut o = o;
    if area(&o) < 0. { o.reverse() }
    let l: Vec<f64> = (0..o.len()).map(|i| { let (a, b) = (o[i], o[(i + 1) % o.len()]); (b[0] - a[0]).hypot(b[1] - a[1]) }).collect();
    let all: f64 = l.iter().sum();
    let at = |s: f64| { let mut s = s.rem_euclid(all); for i in 0..o.len() { if s <= l[i] { let (a, b) = (o[i], o[(i + 1) % o.len()]); let t = s / l[i].max(1e-9); return [mix(a[0], b[0], t), mix(a[1], b[1], t)] } s -= l[i]; } o[0] };
    // Begun at the middle of the stern, so that its halves are alike.
    let s0 = (0..4000).map(|i| all * i as f64 / 4000.).filter(|s| at(*s)[1] > 3.).min_by(|a, b| at(*a)[0].abs().total_cmp(&at(*b)[0].abs())).unwrap_or(0.);
    (0..n).map(|i| {
        let s = s0 + all * i as f64 / n as f64;
        let (a, b) = (at(s - 0.10), at(s + 0.10));
        let d = [b[0] - a[0], b[1] - a[1]];
        let k = d[0].hypot(d[1]);
        let w = [d[1] / k, -d[0] / k];
        let p = at(s);
        ([p[0] - w[0] * inn, p[1] - w[1] * inn], w)
    }).collect()
}

fn hoops(e: &[(Q, Q)], prof: &[(f64, f64)]) -> Vec<Vec<P>> { prof.iter().map(|(z, o)| e.iter().map(|(p, w)| [p[0] + w[0] * o, p[1] + w[1] * o, *z]).collect()).collect() }

/// A wall between four corners, the lower left first as it is seen from outside, measured in metres from there.
pub struct Wall { c: [P; 4], pub w: f64, pub h: f64 }
impl Wall {
    pub fn new(c: [P; 4]) -> Wall { Wall { c, w: (len(sub(c[1], c[0])) + len(sub(c[2], c[3]))) / 2., h: (len(sub(c[3], c[0])) + len(sub(c[2], c[1]))) / 2. } }
    pub fn at(&self, q: Q) -> P { let (u, v) = (q[0] / self.w, q[1] / self.h); lerp(lerp(self.c[0], self.c[1], u), lerp(self.c[3], self.c[2], u), v) }
    /// By shares of its breadth and height.
    pub fn part(&self, a: Q, b: Q, r: f64) -> Vec<Q> { boxed(a[0] * self.w, a[1] * self.h, b[0] * self.w, b[1] * self.h, r) }
    pub fn whole(&self) -> Vec<Q> { vec![[0., 0.], [self.w, 0.], [self.w, self.h], [0., self.h]] }
    pub fn frame(&self, q: Q) -> Frame { let s = |q: Q| self.at(q); Frame::along(self.at(q), way(&s, q), sub(self.c[1], self.c[0])) }
}

pub fn hovercraft(b: &mut Rig) {
    let c = "hull";
    b.bone(c, "root", [0., 0., 1.0], [0., 0., 1.]);
    // ---- the skirt: a full bag over fingers that hang side by side
    let per = if b.coarse > 1.6 { 4 } else { 8 };
    let fingers = 76;
    let e = edge(fingers * per, 0.);
    let prof: [(f64, f64, f64); 15] = [(0.0, 0.015, 0.75), (0.012, 0.045, 0.95), (0.10, 0.085, 1.), (0.22, 0.140, 1.), (0.34, 0.195, 0.95), (0.42, 0.225, 0.75), (0.465, 0.230, 0.35), (0.485, 0.205, 0.05), (0.505, 0.215, 0.), (0.55, 0.275, 0.), (0.63, 0.315, 0.), (0.72, 0.300, 0.), (0.80, 0.235, 0.), (0.86, 0.130, 0.), (0.885, 0.030, 0.)];
    let rings: Vec<Vec<P>> = prof.iter().map(|(z, o, k)| e.iter().enumerate().map(|(i, (p, w))| {
        let f = (i % per) as f64 / per as f64;
        let swell = (std::f64::consts::PI * f).sin().abs().powf(0.65);
        let o = o - 0.085 * k * (1. - swell);
        // The bag sags a little between what holds it.
        let o = o + 0.006 * (1. - k) * (TAU * i as f64 / per as f64 / 4.).sin();
        [p[0] + w[0] * o, p[1] + w[1] * o, *z + 0.012 * k * (1. - swell)]
    }).collect()).collect();
    b.on(c, M::Rubber).loft(&rings, true, [false; 2]);
    let e = edge(b.sides(152, 4), 0.);
    // Its inside at the foot, a strip that clamps it with bolts, one at the seam.
    b.on(c, M::Rubber).loft(&hoops(&e, &[(0.45, -0.25), (0.012, -0.055)]), true, [true, false]);
    b.on(c, M::Metal).loft(&hoops(&e, &[(0.872, 0.035), (0.872, 0.062), (0.912, 0.062), (0.915, 0.035)]), true, [false; 2]);
    b.on(c, M::Trim).loft(&hoops(&e, &[(0.484, 0.200), (0.484, 0.224), (0.512, 0.228), (0.512, 0.200)]), true, [false; 2]);
    let step = if b.coarse > 1.6 { 6 } else { 2 };
    for (p, w) in e.iter().step_by(step) { b.on(c, M::Steel).stud([p[0] + w[0] * 0.0605, p[1] + w[1] * 0.0605, 0.892], [w[0], w[1], 0.], 0.011, 6) }
    // ---- the hull's side and its deck
    b.on(c, M::Paint).loft(&hoops(&e, &[(0.90, 0.030), (0.93, 0.055), (1.045, 0.055), (1.085, 0.035), (1.100, -0.005), (1.100, -0.09), (1.085, -0.10), (1.06, -0.10)]), true, [false; 2]);
    b.on(c, M::Second).loft(&hoops(&e, &[(0.955, 0.0555), (0.957, 0.0585), (1.003, 0.0585), (1.005, 0.0555)]), true, [false; 2]);
    let deck: Vec<Q> = edge(b.sides(96, 4), 0.095).into_iter().map(|q| q.0).collect();
    b.on(c, M::Trim).slab(&Frame::HERE, &deck, 0.90, 1.066, 0.);
    // ---- the cabin
    cabin(b);
    // ---- the engines' house, louvred
    let (x0, y0, y1, z0, z1) = (0.92, 1.02, 2.42, 1.06, 1.80);
    let o = round(&[(y0, z0, 0.), (y1, z0, 0.), (y1, z1 - 0.26, 0.05), (y1 - 0.30, z1, 0.08), (y0, z1, 0.03)], 3);
    let side = Frame { o: [0.; 3], x: [0., 1., 0.], y: [0., 0., 1.], z: [1., 0., 0.] };
    b.on(c, M::Paint).slab(&side, &o, -x0, x0, 0.025);
    b.pair(|b| {
        b.on(c, M::Trim).block(&side.move_([0., 0., x0]), [y0 + 0.14, z0 + 0.16, 0.], [y1 - 0.24, z1 - 0.14, 0.004], 0.);
        for i in 0..8 { let z = z0 + 0.20 + 0.056 * i as f64; b.on(c, M::Paint).block(&Frame { o: [x0 + 0.010, 0., z], x: [0., 1., 0.], y: unit([-0.55, 0., 1.]), z: unit([1., 0., 0.55]) }, [y0 + 0.13, -0.024, -0.004], [y1 - 0.23, 0.024, 0.006], 0.002) }
        for (a, e) in [([y0 + 0.10, z0 + 0.12], [y1 - 0.20, z0 + 0.155]), ([y0 + 0.10, z1 - 0.135], [y1 - 0.20, z1 - 0.10])] { b.on(c, M::Paint).block(&side.move_([0., 0., x0]), [a[0], a[1], 0.], [e[0], e[1], 0.022], 0.006) }
        // A lid over each engine with its latches, a pipe with a flap out of it.
        b.on(c, M::Paint).block(&Frame::at([0.47, 0., z1]), [-0.36, y0 + 0.10, 0.], [0.36, y1 - 0.42, 0.030], 0.010);
        for y in [y0 + 0.28, y1 - 0.62] { b.on(c, M::Steel).block(&Frame::at([0.83, y, z1 + 0.018]), [-0.02, -0.035, -0.02], [0.022, 0.035, 0.018], 0.005) }
        let l = curve(&[[0.60, y1 - 0.55, z1], [0.60, y1 - 0.55, z1 + 0.16], [0.62, y1 - 0.47, z1 + 0.27], [0.66, y1 - 0.34, z1 + 0.31]], 5);
        b.on(c, M::Steel).tube(&l, &|_| 0.052, 14);
        mouth(b, c, &Frame::along(add(l[l.len() - 1], [0.012, 0.035, 0.01]), [0.25, 0.8, 0.22], [1., 0., 0.]), 0.054, 0.06);
        fan(b);
        outfit(b);
    });
    // ---- what stands between the fans, the lift fan's mouth before the engines
    b.on(c, M::Paint).slab(&side, &round(&[(2.62, 1.06, 0.), (3.62, 1.06, 0.), (3.50, 1.62, 0.12), (3.20, 2.55, 0.10), (2.92, 2.55, 0.10), (2.74, 1.62, 0.12)], 3), -0.055, 0.055, 0.02);
    bow(b);
    roof(b);
    plate(b, c, [0., 4.112, 0.98], [0., 1., 0.], 1.);
    b.point("driver", "hull", [0.42, -1.45, 1.55], [0.; 3]);
}

fn cabin(b: &mut Rig) {
    let c = "hull";
    // Corners at three heights: (half breadth in front, front, half breadth, where the corner ends, back).
    let lev = [(1.07, 0.84, -2.70, 1.30, -2.02, 0.92), (1.66, 0.86, -2.80, 1.258, -2.06, 0.90), (2.56, 0.70, -2.02, 1.195, -1.42, 0.84)];
    let p = |l: usize, k: usize, s: f64| -> P { let v = lev[l]; match k { 0 => [s * v.1, v.2, v.0], 1 => [s * v.3, v.4, v.0], _ => [s * v.3, v.5, v.0] } };
    let l = b.lay(0.30);
    let lay = Lay { gap: 0.002, r: 0.006, deep: 0.035, back: true, ..l };
    // The front under the glass with a grating, the windscreen, each of one plane.
    let nose = Wall::new([p(0, 0, -1.), p(0, 0, 1.), p(1, 0, 1.), p(1, 0, -1.)]);
    let at = |q: Q| nose.at(q);
    let vent = nose.part([0.22, 0.28], [0.78, 0.72], 0.03);
    b.on(c, M::Paint).panel(&at, &nose.whole(), std::slice::from_ref(&vent), &lay);
    b.on(c, M::Trim).panel(&at, &vent, &[], &Lay { out: -0.05, r: 0., gap: 0., deep: 0., ..l });
    for i in 0..5 { let v = 0.34 + 0.08 * i as f64; let f = nose.frame([nose.w * 0.5, nose.h * v]); b.on(c, M::Trim).block(&f.turn(0, 30.), [-nose.w * 0.285, -0.022, -0.012], [nose.w * 0.285, 0.022, -0.004], 0.002) }
    let w = Wall::new([p(1, 0, -1.), p(1, 0, 1.), p(2, 0, 1.), p(2, 0, -1.)]);
    let at = |q: Q| w.at(q);
    let holes = [w.part([0.045, 0.075], [0.485, 0.93], 0.05), w.part([0.515, 0.075], [0.955, 0.93], 0.05)];
    b.on(c, M::Paint).panel(&at, &w.whole(), &holes, &lay);
    for h in &holes { glaze(b, c, &at, h, 0.022, 0.2) }
    let inner = Lay { gap: 0., r: 0.004, deep: 0.004, out: 0.042, flip: true, back: false, ..lay };
    let more = |w: &Wall, o: &Vec<Q>| super::car::drawn_in(&|q| w.at(q), o, -0.02);
    b.on(c, M::Cabin).panel(&at, &super::car::drawn_in(&at, &w.whole(), 0.03), &[more(&w, &holes[0]), more(&w, &holes[1])], &inner);
    super::truck::wipers(b, c, &at, &[(w.w * 0.46, 0.36), (w.w * 0.93, 0.36)], w.h * 0.10, 0.50);
    let back = Wall::new([p(0, 2, 1.), p(0, 2, -1.), p(2, 2, -1.), p(2, 2, 1.)]);
    let at = |q: Q| back.at(q);
    let win = back.part([0.14, 0.60], [0.86, 0.90], 0.06);
    b.on(c, M::Paint).panel(&at, &back.whole(), std::slice::from_ref(&win), &lay);
    b.on(c, M::Cabin).panel(&at, &super::car::drawn_in(&at, &back.whole(), 0.03), &[more(&back, &win)], &inner);
    glaze(b, c, &at, &win, 0.022, 0.2);
    // Its roof, a shallow box with ribs, gutters round it.
    let o = |z: f64, k: f64| -> Vec<P> { let f = |x: f64, y: f64| [x * k, -0.6 + (y + 0.6) * k, z]; let v = lev[2]; vec![f(-v.1, v.2), f(v.1, v.2), f(v.3, v.4), f(v.3, v.5), f(-v.3, v.5), f(-v.3, v.4)] };
    b.on(c, M::Paint).loft(&[o(2.52, 1.0), o(2.545, 1.03), o(2.585, 1.03), o(2.635, 0.985), o(2.665, 0.90)], true, [true; 2]);
    b.pair(|b| {
        let w = Wall::new([p(0, 0, 1.), p(0, 1, 1.), p(1, 1, 1.), p(1, 0, 1.)]);
        let at = |q: Q| w.at(q);
        b.on(c, M::Paint).panel(&at, &w.whole(), &[], &lay);
        let f = w.frame([w.w * 0.42, w.h * 0.55]);
        bowl(b, c, &f.move_([0., 0., 0.012]), 0.088, M::Lamp);
        b.on(c, M::Metal).hoop(&f, &[[0.099, 0.], [0.118, 0.002], [0.118, 0.018], [0.104, 0.024], [0.096, 0.018]], 36);
        for i in 0..4 { let a = TAU * (i as f64 + 0.5) / 4.; b.on(c, M::Steel).stud(f.of([0.110 * a.cos(), 0.110 * a.sin(), 0.020]), f.z, 0.0055, 6) }
        let w = Wall::new([p(1, 0, 1.), p(1, 1, 1.), p(2, 1, 1.), p(2, 0, 1.)]);
        let at = |q: Q| w.at(q);
        let win = drawn(&w, 0.055);
        b.on(c, M::Paint).panel(&at, &w.whole(), std::slice::from_ref(&win), &lay);
        b.on(c, M::Cabin).panel(&at, &super::car::drawn_in(&at, &w.whole(), 0.03), &[more(&w, &win)], &inner);
        glaze(b, c, &at, &win, 0.022, 0.2);
        // What is left between the corner, which is bent at the foot of the glass, and the straight edge of the side.
        let (low, mid, top) = (p(0, 1, 1.), p(1, 1, 1.), p(2, 1, 1.));
        let x = unit(sub(top, low));
        let out = unit(cross(sub(p(0, 2, 1.), low), x));
        let y = cross(out, x);
        let at = |q: Q| mad(mad(low, x, q[0]), y, q[1]);
        let to = |a: P| [dot(sub(a, low), x), dot(sub(a, low), y)];
        b.on(c, M::Paint).panel(&at, &[to(low), to(top), to(mid)], &[], &lay);
        // The side in one plane: a door in it that slides back, a window behind.
        let w = Wall::new([p(0, 1, 1.), p(0, 2, 1.), p(2, 2, 1.), p(2, 1, 1.)]);
        let at = |q: Q| w.at(q);
        let door = w.part([0.10, 0.045], [0.44, 0.955], 0.07);
        let win = w.part([0.53, 0.47], [0.93, 0.885], 0.06);
        b.on(c, M::Paint).panel(&at, &w.whole(), &[door.clone(), win.clone()], &lay);
        glaze(b, c, &at, &win, 0.022, 0.2);
        // Trimmed inside, and seamed, riveted and marked outside.
        let more = |o: &Vec<Q>, by: f64| super::car::drawn_in(&|q| w.at(q), o, -by);
        b.on(c, M::Cabin).panel(&at, &super::car::drawn_in(&|q| w.at(q), &w.whole(), 0.03), &[more(&door, 0.02), more(&win, 0.02)], &Lay { gap: 0., r: 0.004, deep: 0.004, out: 0.042, flip: true, back: false, ..lay });
        for u in [0.485, 0.965] { let l: Vec<P> = [0.04, 0.96].map(|v| { let q = [w.w * u, w.h * v]; mad(w.at(q), way(&at, q), 0.001) }).to_vec(); b.on(c, M::Trim).swept(&l, &|_| boxed(-0.0025, -0.001, 0.0025, 0.001, 0.), w.frame([0., 0.]).z, false); for i in 0..26 { for d in [-0.018, 0.018] { let q = [w.w * u + d, w.h * mix(0.05, 0.95, i as f64 / 25.)]; b.on(c, M::Paint).stud(w.at(q), way(&at, q), 0.0065, 8) } } }
        for v in [0.065, 0.93] { for i in 0..22 { let q = [w.w * mix(0.50, 0.95, i as f64 / 21.), w.h * v]; b.on(c, M::Paint).stud(w.at(q), way(&at, q), 0.0065, 8) } }
        let f = w.frame([w.w * 0.62, w.h * 0.36]);
        b.on(c, M::Plate).block(&f, [-0.26, -0.055, 0.], [0.26, 0.055, 0.004], 0.002);
        b.bone("door_l", c, w.at([w.w * 0.10, w.h * 0.5]), [0., 0., 1.]);
        let hole = w.part([0.135, 0.50], [0.405, 0.90], 0.05);
        let d = Lay { out: 0.014, ..lay };
        b.on("door_l", M::Paint).panel(&at, &door, std::slice::from_ref(&hole), &d);
        let out = |q: Q| mad(w.at(q), way(&at, q), 0.014);
        glaze(b, "door_l", &out, &hole, 0.022, 0.2);
        b.on("door_l", M::Paint).panel(&out, &w.part([0.145, 0.10], [0.395, 0.42], 0.05), &[], &Lay { out: 0.010, deep: 0.010, r: 0.006, gap: 0., back: false, ..lay });
        let h = |t: f64, o: f64| { let q = [w.w * 0.405, w.h * t]; mad(out(q), way(&at, q), o) };
        b.on("door_l", M::Steel).tube(&[h(0.36, 0.), h(0.36, 0.045), h(0.47, 0.045), h(0.47, 0.)], &|_| 0.011, 8);
        for v in [0.975, 0.022] { let (a, e) = ([w.w * 0.08, w.h * v], [w.w * 0.86, w.h * v]); b.on(c, M::Steel).swept(&[mad(at(a), way(&at, a), 0.012), mad(at(e), way(&at, e), 0.012)], &|_| boxed(-0.012, -0.016, 0.018, 0.016, 0.004), [0., 0., 1.], false) }
        // It runs on rollers in both rails, up to a stop; a card inside it.
        for (u, v) in [(0.115, 0.975), (0.425, 0.975), (0.115, 0.022), (0.425, 0.022)] {
            let q = [w.w * u, w.h * v];
            let f = w.frame(q);
            let s = if v > 0.5 { -1. } else { 1. };
            b.on("door_l", M::Steel).block(&f, [-0.045, (s * 0.075f64).min(0.), 0.022], [0.045, (s * 0.075f64).max(0.), 0.030], 0.002);
            for d in [-0.028, 0.028] { b.on("door_l", M::Metal).turned(&Frame { o: f.of([d, 0., 0.028]), x: f.x, y: mul(f.z, -1.), z: f.y }, &[[0.020, -0.013], [0.020, -0.006], [0.015, 0.], [0.020, 0.006], [0.020, 0.013]], 14) }
        }
        for v in [0.975, 0.022] { let q = [w.w * 0.865, w.h * v]; b.on(c, M::Rubber).block(&w.frame(q), [-0.018, -0.022, 0.], [0.018, 0.022, 0.040], 0.006) }
        let f = w.frame([w.w * 0.27, w.h * 0.26]);
        card(b, "door_l", &Frame { o: f.of([0., 0., -0.040]), x: mul(f.x, -1.), y: f.y, z: mul(f.z, -1.) }, w.w * 0.150, w.h * 0.175);
        // A handrail along the roof, a mirror.
        let q = |u: f64| add(w.at([w.w * u, w.h]), [0.03, 0., 0.06]);
        b.on(c, M::Steel).tube(&curve(&[add(q(0.06), [-0.02, 0., -0.05]), q(0.08), q(0.5), q(0.92), add(q(0.94), [-0.02, 0., -0.05])], 4), &|_| 0.013, 8);
        mirror(b, c, [1.24, -1.86, 1.95], 1.25, M::Trim);
    });
    // ---- in it: a floor, seats, a desk with a wheel, levers
    // Cut off at the corners as the walls are, and so is the desk.
    b.on(c, M::Cabin).slab(&Frame::HERE, &[[-0.80, -2.62], [0.80, -2.62], [1.21, -2.02], [1.21, 0.85], [-1.21, 0.85], [-1.21, -2.02]], 1.066, 1.085, 0.);
    for x in [-0.55, 0.55] { b.on(c, M::Cabin).block(&Frame::HERE, [x - 0.20, -1.45, 1.08], [x + 0.20, -1.05, 1.33], 0.02); seat(b, c, &Frame::at([x, -1.25, 1.52]), 0.66, false); let s = f64::signum(x); belt(b, c, [x + s * 0.40, -0.92, 2.10], [x + s * 0.40, -1.05, 1.20], [-s, 0., 0.], [x - s * 0.24, -1.10, 1.58]); for d in [-0.13, 0.13] { b.on(c, M::Metal).block(&Frame::HERE, [x + d - 0.016, -1.52, 1.085], [x + d + 0.016, -0.98, 1.105], 0.004) } }
    for x in [-0.62, 0., 0.62] { seat(b, c, &Frame::at([x, 0.30, 1.50]), 0.62, false) }
    b.on(c, M::Cabin).block(&Frame::HERE, [-0.95, 0.08, 1.08], [0.95, 0.52, 1.36], 0.03);
    let desk = round(&[(-2.62, 1.09, 0.), (-1.98, 1.09, 0.05), (-1.94, 1.60, 0.05), (-2.10, 1.74, 0.03), (-2.66, 1.66, 0.02)], 3);
    let end = |x: f64| -> Vec<P> { let near = -2.70 + (x.abs() + 0.08 - 0.84) / 0.676; desk.iter().map(|q| [x, q[0].max(near), q[1]]).collect() };
    b.on(c, M::Cabin).loft(&[end(-0.98), end(-0.80), end(0.80), end(0.98)], true, [true; 2]);
    let slope = Frame { o: [0., -2.02, 1.672], x: [-1., 0., 0.], y: unit([0., -0.75, 0.65]), z: unit([0., 0.65, 0.75]) };
    let face = facing([0., -1.972, 1.46], -3.);
    for (x, n) in [(-0.62, 5), (0.02, 4), (0.62, 5)] { buttons(b, c, &face.move_([-x, 0.055, 0.]), [n, 2], [0.034, 0.026]) }
    for x in [-0.78, -0.46, -0.10, 0.12, 0.40, 0.82] { knob(b, c, &face.move_([-x, -0.02, 0.]), 0.018) }
    for x in [-0.30, 0.86] { super::fit::vent(b, c, &slope.move_([-x, 0., 0.004]), 0.060, 0.040) }
    for x in [0.42, 0.68] { dial(b, c, &slope.move_([-x, 0., 0.004]), 0.052, 0.2 + x * 0.4) }
    b.on(c, M::Trim).block(&face.move_([0.30, -0.14, 0.]), [-0.10, -0.06, -0.004], [0.10, 0.06, 0.010], 0.004);
    b.on(c, M::Trim).turned(&Frame { o: face.of([0.24, -0.14, 0.03]), x: face.y, y: face.z, z: face.x }, &[[0.012, 0.], [0.018, 0.012], [0.012, 0.03], [0.012, 0.09], [0.018, 0.108], [0.012, 0.12]], 12);
    b.on(c, M::Rubber).tube(&curve(&[face.of([0.24, -0.15, 0.03]), face.of([0.20, -0.24, 0.05]), face.of([0.26, -0.29, 0.03]), face.of([0.34, -0.20, 0.01])], 5), &|_| 0.005, 6);
    pedals(b, c, &facing([0.55, -1.93, 1.20], -25.), &[(-0.08, 0.035, 0.05), (0.08, 0.035, 0.05)]);
    b.on(c, M::Rubber).slab(&Frame::at([0., -0.6, 1.085]), &boxed(-1.15, -1.3, 1.15, 1.35, 0.05), 0., 0.008, 0.003);
    for i in 0..24 { b.on(c, M::Rubber).block(&Frame::at([0., -1.85 + 0.11 * i as f64, 1.092]), [-1.10, -0.012, 0.], [1.10, 0.012, 0.006], 0.002) }
    // Overhead: a lining, a lamp, a set for the radio, visors; on the back wall a box, an extinguisher, coats' hooks.
    b.on(c, M::Cabin).slab(&Frame::HERE, &[[-0.68, -1.98], [0.68, -1.98], [1.16, -1.40], [1.16, 0.80], [-1.16, 0.80], [-1.16, -1.40]], 2.470, 2.50, 0.);
    for y in [-0.9, 0.2] { b.on(c, M::Trim).block(&Frame::at([0., y, 2.45]), [-0.16, -0.07, 0.], [0.16, 0.07, 0.022], 0.006); b.on(c, M::Lamp).block(&Frame::at([0., y, 2.442]), [-0.14, -0.05, 0.], [0.14, 0.05, 0.012], 0.005) }
    let set = facing([0., -1.62, 2.39], -30.);
    b.on(c, M::Trim).block(&set, [-0.30, -0.06, -0.14], [0.30, 0.06, 0.], 0.010);
    screen(b, c, &set.move_([-0.13, 0., 0.002]), 0.10, 0.036);
    buttons(b, c, &set.move_([0.08, 0., 0.001]), [4, 2], [0.030, 0.028]);
    knob(b, c, &set.move_([0.22, 0., 0.001]), 0.022);
    for x in [-0.52, 0.52] { visor(b, c, &facing([x, -1.90, 2.36], -34.), 0.22, 0.070) }
    b.on(c, M::Plate).turned(&Frame::at([-0.98, 0.66, 1.12]), &[[0.055, 0.], [0.062, 0.02], [0.062, 0.34], [0.03, 0.40], [0.02, 0.43]], 16);
    b.on(c, M::Second).block(&Frame::HERE, [0.80, 0.62, 1.55], [1.08, 0.80, 1.80], 0.015);
    b.on(c, M::Plate).block(&Frame::HERE, [0.92, 0.612, 1.62], [0.96, 0.622, 1.74], 0.); b.on(c, M::Plate).block(&Frame::HERE, [0.88, 0.612, 1.66], [1.00, 0.622, 1.70], 0.);
    for (x, w) in [(-0.62, 0.17), (0., 0.20)] { screen(b, c, &Frame { o: [x, -2.02, 1.678], x: [-1., 0., 0.], y: unit([0., -0.75, 0.65]), z: unit([0., 0.65, 0.75]) }, w, 0.075) }
    let f = Frame::along([0.55, -1.80, 1.72], [0., 0.80, 0.60], [1., 0., 0.]);
    b.bone("steering", c, f.o, f.z);
    b.on(c, M::Cabin).rod(f.of([0., 0., -0.24]), f.of([0., 0., -0.02]), 0.03, 10);
    steering(b, "steering", &f, 0.165);
    stalks(b, c, &f, 0.165);
    b.on(c, M::Cabin).block(&Frame::HERE, [-0.10, -1.95, 1.08], [0.10, -1.20, 1.46], 0.03);
    b.bone("throttle", c, [0., -1.62, 1.44], [1., 0., 0.]);
    for x in [-0.035, 0.035] { b.on("throttle", M::Steel).rod([x, -1.62, 1.44], [x, -1.66, 1.60], 0.008, 8); b.on("throttle", M::Red).turned(&Frame::at([x, -1.66, 1.59]), &[[0.012, 0.], [0.022, 0.015], [0.020, 0.035], [0., 0.042]], 10) }
}

fn drawn(w: &Wall, by: f64) -> Vec<Q> { let o = super::car::drawn_in(&|q| w.at(q), &w.whole(), by); round(&o.iter().map(|q| (q[0], q[1], 0.05)).collect::<Vec<_>>(), 3) }

/// A fan in its ring on the left, with the vanes behind it.
fn fan(b: &mut Rig) {
    let c = "hull";
    let (r, at) = (0.86, [0.955, 3.08, 2.14]);
    let f = Frame::along(at, [0., 1., 0.], [1., 0., 0.]);
    let n = b.sides(56, 4);
    // A ring with a round lip before and thin behind.
    b.on(c, M::Paint).hoop(&f, &[[r + 0.012, 0.42], [r, 0.10], [r, -0.16], [r + 0.018, -0.235], [r + 0.055, -0.265], [r + 0.095, -0.235], [r + 0.112, -0.15], [r + 0.100, 0.05], [r + 0.032, 0.42], [r + 0.012, 0.42]].iter().rev().copied().collect::<Vec<_>>(), n);
    b.on(c, M::Second).hoop(&f, &[[r + 0.1115, -0.13], [r + 0.114, -0.125], [r + 0.110, -0.03], [r + 0.107, -0.025]], n);
    b.on(c, M::Trim).hoop(&f, &[[r + 0.002, -0.06], [r - 0.004, -0.055], [r - 0.004, 0.055], [r + 0.002, 0.06]].iter().rev().copied().collect::<Vec<_>>(), n);
    // It stands on two legs.
    for y in [-0.10, 0.26] { b.on(c, M::Paint).slab(&Frame { o: [at[0], at[1] + y, 0.], x: [1., 0., 0.], y: [0., 0., 1.], z: [0., -1., 0.] }, &[[-0.42, 1.06], [0.42, 1.06], [0.30, 1.40], [-0.30, 1.40]], -0.05, 0.05, 0.015) }
    // What bears it: a pod on vanes from the ring.
    b.on(c, M::Metal).turned(&f, &[[0.02, 0.06], [0.120, 0.07], [0.130, 0.12], [0.125, 0.30], [0.09, 0.40], [0.03, 0.45], [0., 0.455]], b_n(n));
    for i in 0..5 {
        let a = TAU * (i as f64 + 0.25) / 5.;
        let d = add(mul(f.x, a.cos()), mul(f.y, a.sin()));
        b.on(c, M::Metal).swept(&[mad(add(at, [0., 0.21, 0.]), d, 0.11), mad(add(at, [0., 0.21, 0.]), d, r + 0.004)], &|_| vec![[-0.010, -0.06], [0.002, -0.085], [0.012, -0.05], [0.010, 0.02], [0., 0.085], [-0.008, 0.01]], [0., 1., 0.], false);
    }
    let p = "propeller_l";
    b.bone(p, c, at, [0., 1., 0.]);
    b.on(p, M::Metal).turned(&f, &[[0., -0.30], [0.045, -0.285], [0.090, -0.22], [0.125, -0.10], [0.130, 0.02], [0.115, 0.05]], b_n(n));
    for i in 0..5 {
        let a = TAU * i as f64 / 5.;
        let d = add(mul(f.x, a.cos()), mul(f.y, a.sin()));
        let side = cross(f.z, d);
        let m = 8;
        let rings: Vec<Vec<P>> = (0..=m).map(|k| {
            let t = k as f64 / m as f64;
            let rad = mix(0.10, r - 0.022, t);
            let w = (0.075 + 0.055 * (std::f64::consts::PI * t.powf(0.7)).sin()) * (1. - 0.35 * ease(0.93, 1., t));
            let (s, q) = mix(62f64, 24., t.powf(0.7)).to_radians().sin_cos();
            let (x, y) = (add(mul(side, q), mul(f.z, s)), add(mul(side, -s), mul(f.z, q)));
            [[-1., 0.], [-0.55, -0.055], [0.1, -0.060], [0.75, -0.045], [1., 0.], [0.7, 0.10], [0.1, 0.13], [-0.55, 0.09]].iter().map(|q| add(mad(at, d, rad), add(mul(x, q[0] * w), mul(y, q[1] * w * mix(2.0, 0.8, t))))).collect()
        }).collect();
        b.on(p, M::Trim).loft(&rings, true, [true; 2]);
        b.on(p, M::Amber).loft(&rings[m - 1..].iter().map(|r| { let c = mul(r.iter().fold([0.; 3], |a, p| add(a, *p)), 1. / r.len() as f64); r.iter().map(|p| { let d = sub(*p, c); mad(*p, unit(d), 0.0015) }).collect::<Vec<P>>() }).collect::<Vec<_>>(), true, [true; 2]);
    }
    // A guard before it: rings and spokes.
    for k in [0.30, 0.50, 0.70] { b.on(c, M::Steel).tube(&(0..=b_n(n) * 2).map(|i| { let a = TAU * i as f64 / (b_n(n) * 2) as f64; f.of([k * r * 1.1 * a.cos(), k * r * 1.1 * a.sin(), -0.345 + 0.05 * k]) }).collect::<Vec<_>>(), &|_| 0.005, 5) }
    for i in 0..12 { let a = TAU * i as f64 / 12.; let q = |k: f64, z: f64| f.of([k * r * a.cos(), k * r * a.sin(), z]); b.on(c, M::Steel).tube(&[q(0.10, -0.350), q(0.6, -0.335), q(1.06, -0.262)], &|_| 0.0055, 5) }
    // Vanes that steer, on their own posts, joined by a bar.
    for (i, x) in [-0.44, 0., 0.44].into_iter().enumerate() {
        let h = (r * r - x * x).sqrt();
        let n = format!("vane_{}_l", i + 1);
        let o = [at[0] + x, at[1] + 0.58, at[2]];
        b.bone(&n, c, o, [0., 0., 1.]);
        // A wing's section: round in front, fine behind, thinner to its ends; ribs under the skin, a strip along its edge.
        let foil = |k: f64| -> Vec<Q> { let t = |v: f64| 0.034 * k * (v.powf(0.5) * (1. - v).powf(0.9)) / 0.40; let m = 9; (0..=m).map(|i| { let v = (1. - (std::f64::consts::PI * i as f64 / m as f64).cos()) / 2.; [t(v), -0.12 + 0.40 * v] }).chain((1..m).rev().map(|i| { let v = (1. - (std::f64::consts::PI * i as f64 / m as f64).cos()) / 2.; [-t(v), -0.12 + 0.40 * v] })).collect() };
        let ring = |k: f64, z: f64, c: f64| -> Vec<P> { foil(k).iter().map(|q| [o[0] + q[0], o[1] + q[1] * c, o[2] + z]).collect() };
        b.on(&n, M::Paint).loft(&[ring(0.55, -(h - 0.028), 0.90), ring(0.95, -(h - 0.05), 0.98), ring(1., 0., 1.), ring(0.95, h - 0.05, 0.98), ring(0.55, h - 0.028, 0.90)], true, [true; 2]);
        for z in [-0.66, -0.33, 0.33, 0.66] { b.on(&n, M::Paint).loft(&[ring(1.05, z * h - 0.012, 0.985), ring(1.16, z * h - 0.006, 0.99), ring(1.16, z * h + 0.006, 0.99), ring(1.05, z * h + 0.012, 0.985)], true, [false; 2]); for v in [-0.05, 0.04, 0.13] { for s in [-1., 1.] { b.on(&n, M::Steel).stud([o[0] + s * 0.036, o[1] + v, o[2] + z * h], [s, 0., 0.], 0.005, 6) } } }
        b.on(&n, M::Second).block(&Frame::HERE, [o[0] - 0.004, o[1] + 0.245, o[2] - h * 0.80], [o[0] + 0.004, o[1] + 0.292, o[2] + h * 0.80], 0.002);
        for s in [-1., 1.] { b.on(&n, M::Steel).turned(&Frame::at([o[0], o[1], o[2] + s * (h - 0.030)]), &[[0.028, -0.012], [0.028, 0.012]], 14) }
        for s in [-1., 1.] { b.on(c, M::Steel).rod([o[0], o[1], o[2] + s * (h - 0.05)], [o[0], o[1], o[2] + s * (h + 0.035)], 0.014, 8); b.on(c, M::Metal).swept(&[[o[0], o[1] + 0.03, o[2] + s * (h + 0.030)], [o[0], at[1] + 0.36, o[2] + s * (h + 0.040)]], &|_| boxed(-0.025, -0.008, 0.025, 0.008, 0.003), [0., 0., 1.], false) }
        b.on(&n, M::Steel).block(&Frame::at([o[0], o[1] + 0.10, o[2] + 0.12]), [-0.026, -0.03, -0.012], [0.026, 0.03, 0.012], 0.004);
    }
    b.on("vane_2_l", M::Steel).rod([at[0] - 0.47, at[1] + 0.70, at[2] + 0.135], [at[0] + 0.47, at[1] + 0.70, at[2] + 0.135], 0.010, 8);
}
fn b_n(n: usize) -> usize { (n / 3).max(8) }

/// Rails, cleats and boxes along the deck's left.
fn outfit(b: &mut Rig) {
    let c = "hull";
    let z = 1.066;
    let line = [[1.62, -2.55, z], [1.68, -1.6, z], [1.69, 0.2, z], [1.69, 1.7, z]];
    let s = b.on(c, M::Steel);
    for h in [0.34, 0.66] { let mut l: Vec<P> = line.iter().map(|p| add(*p, [0., 0., h])).collect(); if h > 0.5 { l.insert(0, add(line[0], [-0.01, -0.03, 0.])); l.push(add(line[3], [0., 0.03, 0.])) } s.tube(&curve(&l, 5), &|_| 0.0155, 8) }
    for p in super::armour::walked3(&line, 0.85) { s.rod(p, add(p, [0., 0., 0.655]), 0.0135, 8); s.turned(&Frame::at(p), &[[0.045, -0.002], [0.045, 0.008], [0.018, 0.014], [0.016, 0.03]], 10) }
    for y in [-3.15, 2.05, 3.60] { let x = if y < -3. { 1.22 } else { 1.60 }; let f = Frame::at([x, y, z]); s.block(&f, [-0.03, -0.055, 0.], [0.03, 0.055, 0.012], 0.004); for t in [-0.03, 0.03] { s.rod(f.of([0., t, 0.]), f.of([0., t, 0.055]), 0.010, 8) } s.tube(&[f.of([0., -0.12, 0.062]), f.of([0., 0., 0.055]), f.of([0., 0.12, 0.062])], &|_| 0.012, 8) }
    // A ring to throw, hung on the rail behind the door, its line round it.
    let f = Frame { o: [1.75, 0.98, z + 0.36], x: [0., 1., 0.], y: [0., 0., 1.], z: [1., 0., 0.] };
    let n = b.sides(28, 4);
    b.on(c, M::Amber).hoop(&f, &(0..=10).map(|i| { let a = TAU * i as f64 / 10. - 1.; [0.215 + 0.052 * a.cos(), 0.045 * a.sin()] }).collect::<Vec<_>>(), n);
    for i in 0..4 { b.on(c, M::Second).part_turned(&f, &(0..=8).map(|i| { let a = -1.6 + 3.2 * i as f64 / 8.; [0.215 + 0.055 * a.cos(), 0.048 * a.sin()] }).collect::<Vec<_>>(), 3, 90. * i as f64 + 35., 90. * i as f64 + 55.) }
    b.on(c, M::Rope).tube(&(0..=32).map(|i| { let a = TAU * i as f64 / 32.; let r = 0.272 + 0.022 * (2. * a).sin().abs(); f.of([r * a.cos(), r * a.sin(), 0.012]) }).collect::<Vec<_>>(), &|_| 0.006, 5);
    for x in [-0.14, 0.14] { b.on(c, M::Trim).tube(&curve(&[f.of([x, 0.14, 0.040]), f.of([x, 0.225, 0.056]), f.of([x, 0.30, 0.010]), f.of([x, 0.33, -0.058]), f.of([x, 0.26, -0.082]), f.of([x, 0.15, -0.050])], 4), &|_| 0.011, 6) }
    // The lift fan's mouth in the side deck, under bars.
    let f = Frame::at([1.36, 1.72, z]);
    b.on(c, M::Metal).hoop(&f, &[[0.265, -0.06], [0.270, 0.02], [0.290, 0.040], [0.315, 0.030], [0.325, 0.]].iter().rev().copied().collect::<Vec<_>>(), 32);
    b.on(c, M::Trim).turned(&f, &[[0.27, 0.001], [0.27, 0.003], [0., 0.0035]], 24);
    for i in -4i32..=4 { let x = i as f64 * 0.056; let h = (0.272f64 * 0.272 - x * x).sqrt(); b.on(c, M::Steel).rod(f.of([x, -h, 0.026]), f.of([x, h, 0.026]), 0.0055, 6) }
    // A raft in its case on the roof, over the door's way.
    let f = Frame { o: [0.90, -0.12, 2.855], x: [1., 0., 0.], y: [0., 0., 1.], z: [0., -1., 0.] };
    b.on(c, M::Second).turned(&f, &[[0.06, -0.40], [0.13, -0.385], [0.165, -0.34], [0.172, -0.30], [0.172, -0.012], [0.182, -0.008], [0.182, 0.008], [0.172, 0.012], [0.172, 0.30], [0.165, 0.34], [0.13, 0.385], [0.06, 0.40]], 24);
    for t in [-0.2, 0.2] { b.on(c, M::Trim).hoop(&f, &[[0.170, t - 0.02], [0.177, t - 0.018], [0.177, t + 0.018], [0.170, t + 0.02]], 24); b.on(c, M::Steel).block(&f, [-0.13, -0.205, t - 0.025], [0.13, -0.145, t + 0.025], 0.008) }
    // Lamps for the night: one on the bow's corner, one at the stern.
    b.on(c, M::Red).turned(&Frame::at([1.50, -2.95, z + 0.05]), &[[0.030, 0.], [0.034, 0.02], [0.030, 0.05], [0., 0.066]], 12);
    b.on(c, M::Trim).turned(&Frame::at([1.50, -2.95, z]), &[[0.045, 0.], [0.045, 0.04], [0.034, 0.052]], 12);
    b.on(c, M::Red).block(&Frame::at([1.38, 4.112, 0.98]), [-0.11, -0.006, -0.028], [0.11, 0.012, 0.028], 0.005);
}

fn bow(b: &mut Rig) {
    let c = "hull";
    let z = 1.066;
    // A hatch, a bitt, a rope, steps up the front.
    b.on(c, M::Paint).block(&Frame::at([0., -3.25, z]), [-0.42, -0.28, 0.], [0.42, 0.28, 0.045], 0.014);
    for x in [-0.28, 0.28] { b.on(c, M::Steel).rod([x - 0.05, -2.965, z + 0.03], [x + 0.05, -2.965, z + 0.03], 0.018, 8) }
    b.on(c, M::Steel).tube(&curve(&[[-0.08, -3.44, z + 0.04], [-0.07, -3.44, z + 0.08], [0.07, -3.44, z + 0.08], [0.08, -3.44, z + 0.04]], 3), &|_| 0.009, 7);
    b.on(c, M::Steel).turned(&Frame::at([0., -3.82, z]), &[[0.11, 0.], [0.11, 0.012], [0.055, 0.018], [0.05, 0.15], [0.072, 0.165], [0.072, 0.18], [0.05, 0.19], [0., 0.192]], 16);
    b.on(c, M::Steel).rod([-0.13, -3.82, z + 0.10], [0.13, -3.82, z + 0.10], 0.016, 8);
    super::hull::coil(b.on(c, M::Rope), [0.78, -3.10, z], 0.17, 0.012, 6, 2.);
    for x in [-0.30, 0.30] { b.on(c, M::Steel).tube(&curve(&[[x, -4.02, z + 0.02], [x, -4.30, z + 0.02], [x, -4.42, 0.93], [x, -4.60, 0.50]], 4), &|_| 0.017, 8) }
    for i in 0..3 { let t = i as f64 / 2.; b.on(c, M::Steel).block(&Frame::at([0., mix(-4.42, -4.565, t), mix(0.93, 0.58, t)]), [-0.30, -0.05, -0.012], [0.30, 0.05, 0.012], 0.004) }
}

fn roof(b: &mut Rig) {
    let c = "hull";
    let z = 2.655;
    // A mast with a radar that turns, whips, a bar of lamps, a horn.
    for x in [-0.30, 0.30] { b.on(c, M::Metal).tube(&[[x, 0.42, z - 0.05], [x * 0.45, 0.30, z + 0.62]], &|_| 0.024, 8); b.on(c, M::Metal).tube(&[[x, -0.15, z - 0.03], [x * 0.45, 0.22, z + 0.60]], &|_| 0.018, 8) }
    b.on(c, M::Metal).block(&Frame::at([0., 0.26, z + 0.62]), [-0.22, -0.16, 0.], [0.22, 0.16, 0.022], 0.006);
    b.on(c, M::Second).turned(&Frame::at([0., 0.26, z + 0.64]), &[[0.11, 0.], [0.12, 0.03], [0.10, 0.12], [0.045, 0.15], [0.04, 0.17]], 18);
    b.bone("radar", c, [0., 0.26, z + 0.82], [0., 0., 1.]);
    b.on("radar", M::Second).loft(&[-0.62, -0.58, 0.58, 0.62].map(|x: f64| { let k = if x.abs() > 0.6 { 0.7 } else { 1. }; boxed(-0.055 * k, -0.045 * k, 0.055 * k, 0.05 * k, 0.02).iter().map(|q| [x, 0.26 + q[0], z + 0.85 + q[1]]).collect::<Vec<P>>() }), true, [true; 2]);
    for (x, y, h) in [(-0.92, 0.62, 1.7), (0.92, 0.62, 1.25)] { b.on(c, M::Trim).turned(&Frame::at([x, y, z - 0.03]), &[[0.035, 0.], [0.035, 0.03], [0.018, 0.06], [0.014, 0.16], [0.006, 0.20], [0.003, h], [0., h + 0.004]], 8) }
    b.on(c, M::Steel).rod([-0.62, -1.70, z + 0.06], [0.62, -1.70, z + 0.06], 0.018, 8);
    for x in [-0.45, -0.15, 0.15, 0.45] {
        let f = Frame::along([x, -1.80, z + 0.13], [0., -1., -0.10], [1., 0., 0.]);
        b.on(c, M::Trim).block(&f, [-0.092, -0.072, -0.10], [0.092, 0.072, -0.004], 0.02);
        bowl(b, c, &f, 0.064, M::Lamp);
        b.on(c, M::Steel).rod([x, -1.72, z + 0.04], [x, -1.74, z + 0.10], 0.012, 6);
    }
    b.bone("searchlight", c, [0., -1.05, z + 0.10], [0., 0., 1.]);
    b.on(c, M::Trim).turned(&Frame::at([0., -1.05, z]), &[[0.075, 0.], [0.075, 0.03], [0.045, 0.05], [0.045, 0.10]], 14);
    let f = Frame::along([0., -1.13, z + 0.24], [0., -1., 0.05], [1., 0., 0.]);
    b.on("searchlight", M::Metal).turned(&f, &[[0.03, -0.17], [0.08, -0.15], [0.115, -0.08], [0.125, 0.]], 20);
    bowl(b, "searchlight", &f, 0.115, M::Lamp);
    b.on("searchlight", M::Steel).tube(&curve(&[[-0.14, -1.10, z + 0.24], [-0.14, -1.06, z + 0.12], [0., -1.05, z + 0.09], [0.14, -1.06, z + 0.12], [0.14, -1.10, z + 0.24]], 4), &|_| 0.012, 7);
    b.on(c, M::Amber).turned(&Frame::at([0.55, -1.25, z]), &[[0.06, 0.], [0.062, 0.02], [0.055, 0.09], [0.03, 0.115], [0., 0.12]], 16);
}
