//! An armoured carrier on six wheels: a hull of flat plates welded and bolted together, a turret that turns, a gun that
//! lifts, hatches, a ramp at the back, and all that is hung on such a thing.

use super::gear::*;
use super::rig::{Rig, M};
use super::shell::*;

/// The hull's outline across it at a place along it: (out, up) from its keel to its roof, left half.
struct Rib { y: f64, at: [Q; 5] }

fn ribs() -> Vec<Rib> {
    vec![
        Rib { y: -3.30, at: [[0., 0.98], [0.98, 0.98], [1.12, 1.12], [1.02, 1.20], [0., 1.20]] },
        Rib { y: -2.62, at: [[0., 0.55], [0.72, 0.55], [1.28, 1.16], [1.10, 1.50], [0., 1.50]] },
        Rib { y: -1.30, at: [[0., 0.50], [0.74, 0.50], [1.36, 1.18], [1.08, 1.98], [0., 1.98]] },
        Rib { y: 2.85, at: [[0., 0.50], [0.74, 0.50], [1.36, 1.18], [1.08, 2.02], [0., 2.02]] },
        Rib { y: 3.12, at: [[0., 0.70], [0.74, 0.70], [1.30, 1.18], [1.05, 1.98], [0., 1.98]] },
    ]
}

/// A face of the hull on the left between two ribs and two of their corners, as a frame with its outline on it.
fn face(r: &[Rib], i: usize, k: usize) -> (Frame, Vec<Q>) {
    let p = |i: usize, k: usize| [r[i].at[k][0], r[i].y, r[i].at[k][1]];
    let c = [p(i, k), p(i + 1, k), p(i + 1, k + 1), p(i, k + 1)];
    let n = unit(cross(sub(c[2], c[0]), sub(c[3], c[1])));
    let o = mul(add(add(c[0], c[1]), add(c[2], c[3])), 0.25);
    let f = Frame::along(o, n, [0., 1., 0.]);
    (f, c.iter().map(|q| { let d = sub(*q, o); [dot(d, f.x), dot(d, f.y)] }).collect())
}

/// The figures of its number, each a few strokes along the middle of its lines in a cell 0.6 wide and 1 high, their corners
/// cut off and a bridge left where a stencil has one.
const FIGURES: [&[&[Q]]; 3] = [
    &[&[[0., 0.92], [0.41, 0.92], [0.52, 0.81], [0.52, 0.62], [0.41, 0.51], [0.19, 0.51], [0.08, 0.40], [0.08, 0.08], [0.60, 0.08]]],
    &[&[[0.265, 0.92], [0.19, 0.92], [0.08, 0.81], [0.08, 0.19], [0.19, 0.08], [0.265, 0.08]], &[[0.335, 0.92], [0.41, 0.92], [0.52, 0.81], [0.52, 0.19], [0.41, 0.08], [0.335, 0.08]]],
    &[&[[0.08, 1.], [0.08, 0.355], [0.35, 0.355]], &[[0.465, 1.], [0.465, 0.]], &[[0.55, 0.355], [0.64, 0.355]]],
];
/// Both edges of each stroke, right and left of the way it goes, about the number's middle, as tall as 1.
fn strokes() -> Vec<Vec<[Q; 2]>> {
    FIGURES.iter().enumerate().flat_map(|(i, f)| f.iter().map(move |l| {
        let way = |j: usize| { let (a, b) = (l[j], l[j + 1]); let d = (b[0] - a[0]).hypot(b[1] - a[1]); [-(b[1] - a[1]) / d, (b[0] - a[0]) / d] };
        (0..l.len()).map(|j| {
            // Where two stretches meet both end on the line that halves their corner.
            let (m, n) = (way(j.saturating_sub(1)), way(j.min(l.len() - 2)));
            let k = 0.08 * 2. / ((m[0] + n[0]).powi(2) + (m[1] + n[1]).powi(2));
            [-k, k].map(|k| [(i as f64 - 1.5) * 0.80 + 0.10 + l[j][0] + k * (m[0] + n[0]), l[j][1] - 0.5 + k * (m[1] + n[1])])
        }).collect()
    })).collect()
}
/// A four-sided piece for each stretch of a stroke, and whether the stroke goes on at its beginning and its end.
pub fn stretches() -> Vec<([Q; 4], [bool; 2])> {
    strokes().iter().flat_map(|l| l.windows(2).enumerate().map(|(j, w)| ([w[0][0], w[1][0], w[1][1], w[0][1]], [j > 0, j + 2 < l.len()])).collect::<Vec<_>>()).collect()
}
/// Where its number is sprayed on, so that it is there however few triangles lie under it: once on each side and once before the turret, and how tall it is.
pub fn numbers() -> [(Frame, f64); 3] {
    let (f, o) = face(&ribs(), 2, 2);
    let (lo, hi) = o.iter().fold((f64::MAX, f64::MIN), |a, q| (a.0.min(q[0]), a.1.max(q[0])));
    // On a plate that nothing is hung on, never mirrored, or it could not be read.
    let at = |s: f64| { let p = f.of([mix(lo, hi, 0.5), 0.02, 0.055]); let (y, z) = ([s * f.y[0], f.y[1], f.y[2]], [s * f.z[0], f.z[1], f.z[2]]); Frame { o: [s * p[0], p[1], p[2]], x: cross(y, z), y, z } };
    [(at(1.), 0.25), (at(-1.), 0.25), (deck_front().move_([-0.56, -0.20, 0.0003]), 0.25)]
}
/// The sloping deck before the turret.
fn deck_front() -> Frame { Frame::along([0., -1.96, 1.745], cross([1., 0., 0.], sub([0., -1.30, 1.98], [0., -2.62, 1.50])), [1., 0., 0.]) }

fn shrink(o: &[Q], by: f64) -> Vec<Q> { super::car::drawn_in(&|q| [q[0], q[1], 0.], o, by) }

/// A plate of armour on a face, with bolts round it.
fn applique(b: &mut Rig, bone: &str, f: &Frame, o: &[Q], t: f64, bolts: f64) {
    b.on(bone, M::Paint).slab(f, o, 0.004, t, 0.008);
    if bolts <= 0. { return }
    let l = walked(&shrink(o, 0.045), bolts);
    let s = b.on(bone, M::Paint);
    for q in l { s.stud(f.of([q[0], q[1], t]), f.z, 0.0135, 6) }
}

/// A lid on a hinge: round or square, with its handle and hinges.
fn hatch(b: &mut Rig, bone: &str, f: &Frame, r: f64, round_: bool) {
    let o = if round_ { disc(0., 0., r, 24) } else { boxed(-r, -r * 0.85, r, r * 0.85, r * 0.25) };
    b.on(bone, M::Paint).slab(f, &o, 0.012, 0.045, 0.010);
    let o2: Vec<Q> = o.iter().map(|q| [q[0] * 0.70, q[1] * 0.70]).collect();
    b.on(bone, M::Paint).slab(f, &o2, 0.04, 0.056, 0.006);
    let s = b.on(bone, M::Steel);
    for x in [-0.5, 0.5] { s.rod(f.of([x * r - 0.05, r * 0.98, 0.040]), f.of([x * r + 0.05, r * 0.98, 0.040]), 0.022, 10) }
    s.tube(&curve(&[f.of([-0.09, -r * 0.45, 0.05]), f.of([-0.08, -r * 0.45, 0.085]), f.of([0.08, -r * 0.45, 0.085]), f.of([0.09, -r * 0.45, 0.05])], 3), &|_| 0.009, 6);
    // Its underside: a pad for a head, a catch with its lever, bolts of the hinge.
    let pad = Frame { o: f.of([0., 0., 0.012]), x: f.x, y: mul(f.y, -1.), z: mul(f.z, -1.) };
    b.on(bone, M::Seat).slab(&pad, &o.iter().map(|q| [q[0] * 0.80, -q[1] * 0.80]).rev().collect::<Vec<_>>(), 0., 0.030, 0.012);
    b.on(bone, M::Steel).block(&pad.move_([0., r * 0.88, 0.]), [-0.030, -0.022, 0.], [0.030, 0.022, 0.030], 0.004);
    b.on(bone, M::Red).rod(pad.of([0.02, r * 0.88, 0.036]), pad.of([0.12, r * 0.80, 0.044]), 0.008, 8);
}

/// Where the roof is open for those who look out: middle, half as wide and long, whether it is round.
const HOLES: [(Q, Q, bool); 4] = [([0.52, -0.92], [0.255, 0.255], true), ([-0.52, -0.92], [0.255, 0.255], true), ([0.45, 2.30], [0.262, 0.312], false), ([-0.45, 2.30], [0.262, 0.312], false)];

/// How far a place is outside such openings.
fn beyond(p: P, holes: &[(Q, Q, bool)]) -> f64 {
    holes.iter().map(|(o, r, round_)| { let (x, y) = ((p[0] - o[0]).abs(), (p[1] - o[1]).abs()); if *round_ { x.hypot(y) - r[0] } else { (x - r[0]).max(y - r[1]) } }).fold(f64::MAX, f64::min)
}

/// Cut through what a bone has of one stuff over a height, with the wall of each hole down to `low`.
fn pierce(b: &mut Rig, bone: &str, over: f64, low: f64, holes: &[(Q, Q, bool)], up: &dyn Fn(Q) -> f64) {
    let step = b.step(0.045);
    let s = b.on(bone, M::Paint);
    // First so fine that some edge runs over each hole, then fine along its rim.
    for (most, near) in [(0.45, 1.6), (0.22, 0.10)] { super::wreck::finer(s, most, &|p| p[2] > over && beyond(p, holes) < near) }
    super::wreck::finer(s, step, &|p| p[2] > over && beyond(p, holes).abs() < 0.05);
    super::wreck::clip(s, 0., &|p| if p[2] > over { beyond(p, holes) } else { 1. });
    for (o, r, round_) in holes {
        let l = if *round_ { disc(o[0], o[1], r[0], 32) } else { boxed(o[0] - r[0], o[1] - r[1], o[0] + r[0], o[1] + r[1], 0.) };
        let row = |z: Option<f64>| -> Vec<P> { l.iter().rev().map(|q| [q[0], q[1], z.unwrap_or_else(|| up(*q) + 0.001)]).collect() };
        b.on(bone, M::Paint).loft(&[row(Some(low)), row(None)], true, [false; 2]);
        // A rubber lip the lid shuts on.
        b.on(bone, M::Rubber).swept(&row(None), &|_| disc(0., 0., 0.011, 6), [0., 0., 1.], true);
    }
}

/// A place for one under a round hatch: a tub with a seat, what he steers or reads, a lamp.
fn post(b: &mut Rig, bone: &str, at: P, r: f64, deep: f64, steers: bool) {
    let row = |r: f64, z: f64| -> Vec<P> { disc(at[0], at[1], r, 28).iter().rev().map(|q| [q[0], q[1], z]).collect() };
    b.on(bone, M::Second).loft(&[row(r * 1.45, at[2] - deep), row(r * 1.45, at[2] - 0.03), row(r, at[2] - 0.03)], true, [false; 2]);
    b.on(bone, M::Cabin).turned(&Frame::at([at[0], at[1], at[2] - deep]), &[[r * 1.46, 0.], [0., 0.001]], 20);
    let low = at[2] - deep;
    let tall = (deep - 0.24).min(0.44);
    cushion(b.on(bone, M::Seat), &Frame::at([at[0], at[1] + 0.05, low + 0.16]), [0.36, 0.34, 0.12], 4., 16);
    cushion(b.on(bone, M::Seat), &Frame::at([at[0], at[1] + 0.22, low + 0.20 + tall / 2.]).turn(0, 8.), [0.36, 0.09, tall], 4., 16);
    b.on(bone, M::Steel).block(&Frame::at([at[0], at[1] + 0.05, low]), [-0.06, -0.10, 0.], [0.06, 0.10, 0.12], 0.01);
    let f = Frame::along([at[0], at[1] - r * 1.05, low + deep * 0.52], [0., 0.80, 0.60], [1., 0., 0.]);
    b.on(bone, M::Trim).block(&f, [-0.17, -0.09, -0.05], [0.17, 0.09, 0.], 0.008);
    super::gear::screen(b, bone, &Frame { x: mul(f.x, -1.), y: mul(f.y, -1.), ..f }.move_([0.06, 0., 0.002]), 0.085, 0.062);
    super::fit::buttons(b, bone, &f.move_([0.11, 0., 0.]), [2, 4], [0.034, 0.032]);
    if steers {
        let g = f.move_([0., -0.03, 0.12]);
        b.on(bone, M::Steel).rod(f.of([0., -0.03, 0.]), g.o, 0.014, 8);
        b.on(bone, M::Cabin).swept(&curve(&[g.of([-0.13, 0.06, 0.02]), g.of([-0.13, -0.02, 0.01]), g.of([0., -0.03, 0.]), g.of([0.13, -0.02, 0.01]), g.of([0.13, 0.06, 0.02])], 4), &|_| disc(0., 0., 0.014, 8), g.z, false);
    }
    b.on(bone, M::Lamp).block(&Frame::at([at[0] + r * 1.05, at[1] + 0.05, at[2] - 0.07]), [-0.025, -0.06, 0.], [0.025, 0.06, 0.02], 0.004);
}

/// The opening in its back, half as wide and as high as the ramp is, drawn `by` metres larger.
fn doorway(by: f64) -> Vec<Q> { round(&[(-0.62 - by, 0.84 - by, 0.05), (0.62 + by, 0.84 - by, 0.05), (0.62 + by, 1.62 + by * 0.6, 0.06), (0.54 + by * 0.8, 1.84 + by, 0.06), (-0.54 - by * 0.8, 1.84 + by, 0.06), (-0.62 - by, 1.62 + by * 0.6, 0.06)], 4) }

/// Where its troops sit: a floor to tread on, benches along both sides with belts, lamps, rails, boxes, a wall before it.
fn bay(b: &mut Rig) {
    let c = "chassis";
    let (y0, y1) = (0.95, 3.06);
    b.on(c, M::Second).block(&Frame::HERE, [-0.70, y0, 0.70], [0.70, y1, 0.80], 0.004);
    for i in 0..15 { let y = mix(y0 + 0.10, y1 - 0.08, i as f64 / 14.); b.on(c, M::Steel).block(&Frame::HERE, [-0.40, y - 0.012, 0.80], [0.40, y + 0.012, 0.810], 0.003) }
    b.on(c, M::Second).slab(&Frame { o: [0., 0., 0.], x: [1., 0., 0.], y: [0., 0., 1.], z: [0., 1., 0.] }, &[[-0.72, 0.72], [0.72, 0.72], [0.74, 1.06], [1.19, 1.10], [1.03, 1.95], [-1.03, 1.95], [-1.19, 1.10], [-0.74, 1.06]], y0 - 0.03, y0, 0.);
    // Its ceiling is open under the hatches.
    let under = Frame { o: [0., 0., 1.925], x: [-1., 0., 0.], y: [0., 1., 0.], z: [0., 0., -1.] };
    let gap = |x: f64| boxed(x - 0.262, 2.30 - 0.312, x + 0.262, 2.30 + 0.312, 0.);
    b.on(c, M::Second).plate(&under, &boxed(-1.02, y0, 1.02, y1 - 0.03, 0.), &[gap(-0.45), gap(0.45)], 0.006, 0.);
    // A door to the front with its wheel, boxes, an extinguisher.
    b.on(c, M::Second).block(&Frame::HERE, [-0.30, y0, 0.86], [0.30, y0 + 0.03, 1.74], 0.012);
    let w = Frame { o: [0., y0 + 0.075, 1.32], x: [1., 0., 0.], y: [0., 0., 1.], z: [0., 1., 0.] };
    b.on(c, M::Steel).hoop(&w, &(0..=8).map(|i| { let a = std::f64::consts::TAU * i as f64 / 8.; [0.11 + 0.010 * a.cos(), 0.010 * a.sin()] }).collect::<Vec<_>>(), 24);
    for a in 0..3 { let a = a as f64 * 2.094; b.on(c, M::Steel).rod(w.of([0., 0., -0.03]), w.of([0.108 * a.cos(), 0.108 * a.sin(), 0.]), 0.007, 6) }
    b.on(c, M::Plate).turned(&Frame::at([0.46, y0 + 0.10, 1.10]), &[[0.055, 0.], [0.062, 0.02], [0.062, 0.34], [0.03, 0.40], [0.02, 0.43]], 16);
    b.on(c, M::Steel).block(&Frame::HERE, [0.38, y0, 1.22], [0.54, y0 + 0.17, 1.25], 0.004);
    b.pair(|b| {
        // The side: a lining, ribs, cable trays.
        b.on(c, M::Second).slab(&Frame { o: [0., 0., 0.], x: [1., 0., 0.], y: [0., 0., 1.], z: [0., 1., 0.] }, &[[1.20, 1.16], [1.23, 1.16], [1.05, 1.93], [1.02, 1.93]], y0, y1 - 0.03, 0.);
        b.on(c, M::Second).block(&Frame::HERE, [0.68, y0, 0.78], [0.72, y1, 1.06], 0.);
        b.on(c, M::Second).block(&Frame::HERE, [0.68, y0, 1.04], [1.18, y1, 1.08], 0.006);
        for i in 0..4 {
            let y = y0 + 0.30 + 0.47 * i as f64;
            cushion(b.on(c, M::Seat), &Frame::at([0.74, y, 1.17]), [0.44, 0.43, 0.10], 5., 14);
            cushion(b.on(c, M::Seat), &Frame::at([1.02, y, 1.46]).turn(1, -13.), [0.08, 0.41, 0.46], 5., 14);
            b.on(c, M::Steel).block(&Frame::HERE, [0.55, y - 0.20, 1.085], [0.93, y + 0.20, 1.115], 0.008);
            for d in [-0.16, 0.16] { b.on(c, M::Steel).rod([0.57, y + d, 0.80], [0.57, y + d, 1.10], 0.012, 8) }
            // Belts over the shoulders to a buckle in the lap.
            for d in [-0.10, 0.10] { b.on(c, M::Trim).swept(&curve(&[[0.955, y + d, 1.70], [0.965, y + d, 1.52], [0.955, y + d * 0.7, 1.33], [0.84, y + d * 0.35, 1.245], [0.76, y, 1.235]], 3), &|_| boxed(-0.019, -0.002, 0.019, 0.002, 0.001), [-1., 0., 0.4], false) }
            b.on(c, M::Metal).block(&Frame::at([0.755, y, 1.238]), [-0.028, -0.022, -0.006], [0.028, 0.022, 0.008], 0.003);
        }
        for y in [y0 + 0.06, y0 + 0.535, y0 + 1.005, y0 + 1.475, y0 + 1.95] { b.on(c, M::Second).swept(&[[1.185, y, 1.16], [1.005, y, 1.92]], &|_| boxed(-0.022, -0.02, 0.022, 0.02, 0.004), [0., 1., 0.], false) }
        // Overhead: a rail to hold, a lamp in a cage, pipes.
        b.on(c, M::Steel).tube(&curve(&[[0.42, y0 + 0.2, 1.925], [0.42, y0 + 0.2, 1.84], [0.42, y0 + 0.35, 1.825], [0.42, y1 - 0.55, 1.825], [0.42, y1 - 0.4, 1.84], [0.42, y1 - 0.4, 1.925]], 3), &|_| 0.013, 8);
        for y in [1.55, 2.45] { b.on(c, M::Trim).block(&Frame::at([0.68, y, 1.905]), [-0.06, -0.14, 0.], [0.06, 0.14, 0.02], 0.004); b.on(c, M::Lamp).block(&Frame::at([0.68, y, 1.892]), [-0.045, -0.125, 0.], [0.045, 0.125, 0.014], 0.005) }
        for (x, r) in [(0.90, 0.016), (0.95, 0.011)] { b.on(c, M::Rubber).tube(&[[x, y0, 1.895], [x, y1 - 0.1, 1.895]], &|_| r, 7) }
        // Packs under the benches.
        for (i, y) in [1.35, 1.95, 2.6].into_iter().enumerate() { b.on(c, if i == 1 { M::Paint } else { M::Cabin }).block(&Frame::HERE, [0.45, y - 0.17, 0.81], [0.66, y + 0.17, 1.02], 0.02) }
    });
}

/// A run of weld: small swells laid one over the next.
fn bead(b: &mut Rig, l: &[P], r: f64) {
    let long: f64 = l.windows(2).map(|w| len(sub(w[1], w[0]))).sum();
    let l = walked3(l, b.step(0.028));
    let n = long / 0.024;
    b.on("chassis", M::Paint).tube(&l, &|t| r * (1. + 0.20 * (t * n * 2.4).sin() + 0.10 * (t * n * 0.9).sin()), 5);
}

/// What such a thing carries outside: tools in clips on the slope before its driver, a towing cable along each side, numbers and
/// small print in white, welds round its plates, ribs and lids low on its sides.
fn kit(b: &mut Rig, r: &[Rib]) {
    let c = "chassis";
    let g = deck_front();
    // A spade and an axe on the left, a bar and a hammer under them.
    let clip = |b: &mut Rig, x: f64, y: f64, h: f64| {
        b.on(c, M::Steel).block(&g, [x - 0.022, y - 0.045, 0.], [x + 0.022, y + 0.045, 0.012], 0.003);
        b.on(c, M::Steel).swept(&(0..=8).map(|i| { let a = std::f64::consts::PI * i as f64 / 8.; g.of([x, y + 0.027 * a.cos(), h + 0.026 * a.sin()]) }).chain([g.of([x, y - 0.027, 0.01])]).collect::<Vec<_>>(), &|_| boxed(-0.012, -0.0025, 0.012, 0.0025, 0.), [1., 0., 0.], false);
        b.on(c, M::Rubber).block(&g, [x - 0.014, y - 0.020, 0.012], [x + 0.014, y + 0.020, h - 0.014], 0.003);
    };
    let y = -0.09;
    b.on(c, M::Wood).tube(&[g.of([0.22, y, 0.045]), g.of([0.45, y, 0.045]), g.of([0.76, y, 0.045])], &|_| 0.017, 10);
    b.on(c, M::Wood).tube(&[g.of([0.215, y - 0.065, 0.045]), g.of([0.215, y + 0.065, 0.045])], &|_| 0.015, 8);
    b.on(c, M::Steel).tube(&[g.of([0.72, y, 0.045]), g.of([0.80, y, 0.043])], &|t| 0.021 + 0.004 * t, 10);
    b.on(c, M::Steel).slab(&g, &round(&[(0.78, y - 0.095, 0.02), (0.96, y - 0.090, 0.05), (1.035, y, 0.05), (0.96, y + 0.090, 0.05), (0.78, y + 0.095, 0.02)], 3), 0.032, 0.040, 0.003);
    for x in [0.34, 0.66] { clip(b, x, y, 0.045) }
    let y = -0.27;
    b.on(c, M::Wood).tube(&curve(&[g.of([0.20, y, 0.045]), g.of([0.45, y + 0.012, 0.045]), g.of([0.90, y, 0.045])], 5), &|_| 0.016, 9);
    b.on(c, M::Steel).slab(&g, &[[0.845, y - 0.055], [0.90, y - 0.05], [0.905, y + 0.03], [0.93, y + 0.115], [0.80, y + 0.115], [0.835, y + 0.03]], 0.030, 0.062, 0.010);
    for x in [0.32, 0.70] { clip(b, x, y, 0.045) }
    let y = -0.42;
    b.on(c, M::Steel).tube(&curve(&[g.of([0.18, y, 0.035]), g.of([0.80, y, 0.035]), g.of([0.93, y, 0.036]), g.of([0.985, y, 0.075])], 4), &|t| 0.0125 - 0.004 * ease(0.92, 1., t), 7);
    for x in [0.30, 0.74] { clip(b, x, y, 0.036) }
    // What one may not do there. Its number is sprayed on with the paint: see `numbers`.
    let white = |b: &mut Rig, f: &Frame, says: &str, h: f64| letters(b.on(c, M::Plate), f, says, h, 0.0016);
    for (x, y, w) in [(-0.56, -0.43, 0.20), (-0.60, -0.46, 0.16)] { b.on(c, M::Plate).block(&g, [x - w, y - 0.006, 0.], [x + w, y + 0.006, 0.0016], 0.) }
    // Over what is sprayed on lies the same in one flat sheet, whose edges stay sharp from close by.
    for (f, h) in numbers() {
        let up = if f.z[2] > 0.5 { (h * 0.86 * 0.94) / f.y[1].abs() } else { (h * 0.86 * 0.97) / f.y[2].abs() };
        for l in strokes() { b.on(c, M::Plate).ribbon(&l.iter().map(|r| r.map(|q| f.of([q[0] * h, q[1] * up, 0.0010]))).collect::<Vec<_>>()) }
    }
    let (f, o) = face(r, 2, 2);
    let (lo, hi) = o.iter().fold(([f64::MAX; 2], [f64::MIN; 2]), |(l, h), q| ([l[0].min(q[0]), l[1].min(q[1])], [h[0].max(q[0]), h[1].max(q[1])]));
    for s in [1., -1.] {
        // The same outside of both sides, never mirrored, or it could not be read.
        let k = Frame { o: [s * f.o[0], f.o[1], f.o[2]], x: [0., s, 0.], y: [s * f.y[0], 0., f.y[2]], z: [s * f.z[0], 0., f.z[2]] };
        let k = Frame { x: unit(cross(k.y, k.z)), ..k };
        let n = 5.;
        let at = |i: f64| s * mix(lo[0], hi[0], (i + 0.5) / n);
        // On its right behind the exhaust, which would hide it.
        for (y, w) in [(-0.17, 0.10), (-0.195, 0.07)] { b.on(c, M::Plate).block(&k, [at(3.) - w, y - 0.005, 0.0552], [at(3.) + w, y + 0.005, 0.0566], 0.) }
        white(b, &k.move_([at(3.), -0.09, 0.0555]), "20 L", 0.095);
        white(b, &k.move_([at(4.), 0.12, 0.0555]), "7", 0.12);
        b.on(c, M::Plate).slab(&k.move_([at(4.), 0.12, 0.]), &round(&[(-0.115, -0.115, 0.05), (0.115, -0.115, 0.05), (0.115, 0.115, 0.05), (-0.115, 0.115, 0.05)], 4), 0.0545, 0.0558, 0.);
        b.on(c, M::Paint).slab(&k.move_([at(4.), 0.12, 0.]), &round(&[(-0.100, -0.100, 0.042), (0.100, -0.100, 0.042), (0.100, 0.100, 0.042), (-0.100, 0.100, 0.042)], 4), 0.0545, 0.0561, 0.);
    }
    b.pair(|b| {
        // The cable: laid along under the roof's edge in clips, an eye at each end over a hook.
        let y = hi[1] - 0.047;
        let l: Vec<P> = (0..=24).map(|i| { let t = i as f64 / 24.; f.of([mix(lo[0] + 0.16, hi[0] - 0.20, t), y - 0.010 * (t * 6. * std::f64::consts::PI).sin().powi(2), 0.026]) }).collect();
        b.on(c, M::Steel).tube(&l, &|_| 0.015, 8);
        for i in [2usize, 7, 12, 17, 22] { let p = l[i]; let g = Frame { o: p, ..f }; b.on(c, M::Paint).block(&g, [-0.020, -0.040, -0.026], [0.020, 0.040, -0.020], 0.002); b.on(c, M::Paint).swept(&(0..=6).map(|k| { let a = std::f64::consts::PI * k as f64 / 6.; g.of([0., 0.020 * a.cos(), -0.004 + 0.024 * a.sin()]) }).collect::<Vec<_>>(), &|_| boxed(-0.016, -0.0025, 0.016, 0.0025, 0.), f.x, false) }
        for (e, d) in [(l[0], -1.), (l[24], 1.)] {
            let g = Frame { o: add(e, mul(f.x, d * 0.075)), ..f };
            b.on(c, M::Steel).tube(&(0..=18).map(|i| { let a = std::f64::consts::TAU * i as f64 / 18.; g.of([0.072 * a.cos(), 0.034 * a.sin(), 0.]) }).collect::<Vec<_>>(), &|_| 0.012, 7);
            b.on(c, M::Metal).tube(&[e, add(e, mul(f.x, -d * 0.10))], &|_| 0.021, 10);
            b.on(c, M::Steel).turned(&g.move_([d * 0.03, 0., -0.026]), &[[0.030, 0.], [0.022, 0.012], [0.018, 0.045], [0.030, 0.048], [0.028, 0.058], [0., 0.060]], 10);
        }
        // Low on its side, between the wheels: plates bolted over what is behind, a lid with its lever, a drain.
        let (f, o) = face(r, 2, 1);
        let (lo, hi) = o.iter().fold(([f64::MAX; 2], [f64::MIN; 2]), |(l, h), q| ([l[0].min(q[0]), l[1].min(q[1])], [h[0].max(q[0]), h[1].max(q[1])]));
        for i in 0..4 {
            let (x0, x1) = (mix(lo[0], hi[0], i as f64 / 4.) + 0.03, mix(lo[0], hi[0], (i + 1) as f64 / 4.) - 0.03);
            applique(b, c, &f, &[[x0, lo[1] + 0.10], [x1, lo[1] + 0.10], [x1, hi[1] - 0.12], [x0, hi[1] - 0.12]], 0.022, 0.16);
            let x = (x0 + x1) / 2.;
            b.on(c, M::Paint).slab(&f, &round(&[(x - 0.20, -0.10, 0.03), (x + 0.20, -0.10, 0.03), (x + 0.20, 0.16, 0.03), (x - 0.20, 0.16, 0.03)], 3), 0.020, 0.036, 0.005);
            b.on(c, M::Steel).block(&f, [x - 0.05, -0.085, 0.034], [x + 0.05, -0.060, 0.052], 0.004);
            for d in [-0.13, 0.13] { b.on(c, M::Steel).rod(f.of([x + d - 0.03, 0.165, 0.034]), f.of([x + d + 0.03, 0.165, 0.034]), 0.011, 8) }
        }
        for i in 1..4 { let x = mix(lo[0], hi[0], i as f64 / 4.); bead(b, &[f.of([x, lo[1] + 0.03, 0.002]), f.of([x, hi[1] - 0.10, 0.002])], 0.0085) }
        // Welds where the slope's plates meet, and round the slabs on its sides.
        let (f, o) = face(r, 1, 2);
        let l = shrink(&o, 0.062);
        bead(b, &l.iter().chain(l.first()).map(|q| f.of([q[0], q[1], 0.004])).collect::<Vec<_>>(), 0.008);
        for i in [1usize, 2] { bead(b, &[[0.04, r[i].y, r[i].at[3][1] + 0.002], [r[i].at[3][0], r[i].y, r[i].at[3][1] + 0.002]], 0.0095) }
        bead(b, &[g.of([0.095, 0.42, 0.001]), g.of([0.095, -0.66, 0.001])], 0.0075);
    });
}

pub fn carrier(b: &mut Rig) {
    let c = "chassis";
    let b_sides = b.sides(20, 4);
    b.bone(c, "root", [0., 0., 0.85], [0., 0., 1.]);
    let r = ribs();
    // ---- the hull itself, flat faces with rounded corners between them
    for i in 0..r.len() - 1 { for k in 0..4 {
        let (f, o) = face(&r, i, k);
        b.on(c, M::Paint).slab(&f, &o, -0.05, 0., 0.006);
        let g = Frame { o: [-f.o[0], f.o[1], f.o[2]], x: [-f.x[0], f.x[1], f.x[2]], y: [-f.y[0], f.y[1], f.y[2]], z: [-f.z[0], f.z[1], f.z[2]] };
        let mut k = Shell::default();
        k.slab(&f, &o, -0.05, 0., 0.006);
        let _ = g;
        b.on(c, M::Paint).add(&k.other_side());
    } }
    pierce(b, c, 1.85, 1.93, &HOLES, &|q| mix(1.98, 2.02, (q[1] + 1.30) / 4.15));
    for x in [0.52, -0.52] { post(b, c, [x, -0.92, 1.95], 0.26, 0.86, x > 0.) }
    // Welds along its long corners.
    for k in 1..4 {
        let line: Vec<P> = r.iter().map(|r| [r.at[k][0], r.y, r.at[k][1]]).collect();
        let l = walked3(&line, 0.05);
        let mut s = Shell::default();
        s.tube(&l, &|t| 0.011 + 0.0025 * (t * 900.).sin(), 6);
        let o = s.other_side();
        b.on(c, M::Paint).add(&s);
        b.on(c, M::Paint).add(&o);
    }
    for (i, z) in [(0usize, 1.), (4, -1.)] {
        // Its nose and its back.
        let o: Vec<Q> = r[i].at.iter().map(|q| [q[0], q[1]]).chain(r[i].at.iter().rev().map(|q| [-q[0], q[1]])).collect();
        let o = super::car::dedup(o);
        let f = Frame { o: [0., r[i].y, 0.], x: [z, 0., 0.], y: [0., 0., 1.], z: [0., -z, 0.] };
        if i == 0 { b.on(c, M::Paint).slab(&f, &o, -0.05, 0., 0.006); continue }
        // Its back has a doorway, thick at its edge, with a seal round it.
        let door = doorway(0.);
        b.on(c, M::Paint).plate(&f, &o, std::slice::from_ref(&door), 0.05, 0.004);
        let at = |by: f64, y: f64| -> Vec<P> { doorway(by).iter().map(|q| f.of([q[0], q[1], y])).collect() };
        b.on(c, M::Paint).loft(&[at(0.055, 0.), at(0.055, 0.022), at(0.012, 0.022), at(0., 0.014), at(0., -0.11), at(0.05, -0.11)].map(|l| l.into_iter().rev().collect::<Vec<_>>()), true, [false; 2]);
        let seal: Vec<P> = doorway(0.030).iter().map(|q| f.of([q[0], q[1], 0.024])).collect();
        b.on(c, M::Rubber).swept(&seal, &|_| disc(0., 0., 0.011, 6), [0., 1., 0.], true);
    }
    b.pair(|b| {
        // Slabs of more armour on its upper sides and its belly's slope.
        let (f, o) = face(&r, 2, 2);
        let (lo, hi) = o.iter().fold(([f64::MAX; 2], [f64::MIN; 2]), |(l, h), q| ([l[0].min(q[0]), l[1].min(q[1])], [h[0].max(q[0]), h[1].max(q[1])]));
        let n = 5;
        for i in 0..n {
            let (x0, x1) = (mix(lo[0], hi[0], i as f64 / n as f64) + 0.018, mix(lo[0], hi[0], (i + 1) as f64 / n as f64) - 0.018);
            applique(b, c, &f, &[[x0, lo[1] + 0.07], [x1, lo[1] + 0.07], [x1, hi[1] - 0.10], [x0, hi[1] - 0.10]], 0.055, 0.20);
        }
        let (f, o) = face(&r, 1, 2);
        applique(b, c, &f, &shrink(&o, 0.07), 0.045, 0.22);
        // A sponson along it over the wheels, with bins that open.
        let y = [-2.45, -1.15, -0.05, 1.10, 2.25, 2.95];
        for w in y.windows(2) {
            let (y0, y1) = (w[0] + 0.015, w[1] - 0.015);
            b.on(c, M::Paint).slab(&Frame { o: [0., 0., 0.], x: [1., 0., 0.], y: [0., 0., 1.], z: [0., -1., 0.] }, &[[1.20, 1.09], [1.46, 1.13], [1.47, 1.34], [1.40, 1.40], [1.20, 1.36]], -y1, -y0, 0.012);
            let s = b.on(c, M::Steel);
            for t in [0.25, 0.75] { let y = mix(y0, y1, t); s.block(&Frame::at([1.47, y, 1.20]), [-0.004, -0.030, -0.030], [0.012, 0.030, 0.045], 0.004); s.rod([1.478, y - 0.022, 1.255], [1.478, y + 0.022, 1.255], 0.007, 8) }
        }
        // Mudguards bent down at both ends.
        b.on(c, M::Rubber).slab(&Frame { o: [1.10, 0., 0.], x: [0., 1., 0.], y: [0., 0., 1.], z: [1., 0., 0.] }, &[[-2.47, 1.13], [-2.78, 1.02], [-2.92, 0.80], [-2.90, 0.79], [-2.75, 1.00], [-2.47, 1.10]], 0., 0.36, 0.);
        b.on(c, M::Rubber).slab(&Frame { o: [1.02, 0., 0.], x: [0., 1., 0.], y: [0., 0., 1.], z: [1., 0., 0.] }, &[[2.95, 1.12], [3.10, 0.98], [3.135, 0.62], [3.12, 0.62], [3.07, 0.96], [2.95, 1.09]], 0., 0.42, 0.);
        // Lamps in cages, hooks, a mirror.
        let f = Frame::along([0.86, -3.02, 1.42], [0., -1., 0.12], [1., 0., 0.]);
        b.on(c, M::Paint).block(&f, [-0.13, -0.10, -0.16], [0.13, 0.10, -0.01], 0.015);
        bowl(b, c, &f.move_([-0.045, 0., 0.008]), 0.062, M::Lamp);
        bowl(b, c, &f.move_([0.080, 0., 0.008]), 0.036, M::Amber);
        for x in [-0.12, -0.04, 0.04, 0.12] { b.on(c, M::Steel).tube(&curve(&[f.of([x, -0.10, 0.]), f.of([x, -0.09, 0.05]), f.of([x, 0.09, 0.05]), f.of([x, 0.10, 0.])], 3), &|_| 0.006, 6) }
        b.on(c, M::Steel).tube(&[f.of([-0.13, 0., 0.052]), f.of([0.13, 0., 0.052])], &|_| 0.006, 6);
        let hook = [0.62, -3.30, 1.05];
        b.on(c, M::Steel).block(&Frame::at(hook), [-0.05, -0.02, -0.06], [0.05, 0.02, 0.06], 0.01);
        b.on(c, M::Steel).swept(&(0..=10).map(|i| { let a = (i as f64 / 10.) * std::f64::consts::PI; [0.62, -3.32 - 0.085 * a.sin(), 1.05 + 0.045 * a.cos()] }).collect::<Vec<_>>(), &|_| disc(0., 0., 0.016, 8), [1., 0., 0.], false);
        let m = [1.22, -2.05, 1.62];
        b.on(c, M::Steel).tube(&curve(&[[1.10, -1.95, 1.62], [1.30, -2.10, 1.66], [1.44, -2.15, 1.78]], 4), &|_| 0.013, 8);
        b.on(c, M::Trim).block(&Frame::at([1.46, -2.15, 1.88]).turn(2, -12.), [-0.10, -0.03, -0.15], [0.10, 0.02, 0.15], 0.02);
        b.on(c, M::Metal).block(&Frame::at([1.46, -2.15, 1.88]).turn(2, -12.), [-0.085, 0.018, -0.135], [0.085, 0.024, 0.135], 0.004);
        let _ = m;
        // Red lamps at the back, a can on its rack, a tow rope along the side.
        let f = Frame { o: [1.10, 3.13, 1.55], x: [-1., 0., 0.], y: [0., 0., 1.], z: [0., 1., 0.] };
        b.on(c, M::Paint).block(&f, [-0.07, -0.13, -0.02], [0.07, 0.13, 0.05], 0.012);
        b.on(c, M::Red).turned(&f.move_([0., 0.055, 0.05]), &[[0.045, 0.], [0.045, 0.018], [0.03, 0.026], [0., 0.028]], 16);
        b.on(c, M::Amber).turned(&f.move_([0., -0.055, 0.05]), &[[0.036, 0.], [0.036, 0.016], [0.02, 0.022], [0., 0.024]], 16);
        jerry(b, c, &Frame { o: [0.80, 3.16, 0.86], x: [1., 0., 0.], y: [0., 1., 0.], z: [0., 0., 1.] });
    });
    kit(b, &r);
    // A trim vane folded on its bow, and a rope hung there.
    let f = { let (f, _) = face(&r, 0, 3); Frame { o: [0., f.o[1], f.o[2]], ..f } };
    let g = Frame::along([0., -2.96, 1.35], cross([1., 0., 0.], sub([0., -2.62, 1.50], [0., -3.30, 1.20])), [1., 0., 0.]);
    let _ = f;
    b.on(c, M::Paint).slab(&g, &boxed(-0.62, -0.26, 0.62, 0.26, 0.04), 0.012, 0.035, 0.008);
    for x in [-0.45, 0., 0.45] { b.on(c, M::Paint).block(&g, [x - 0.02, -0.25, 0.03], [x + 0.02, 0.25, 0.052], 0.006) }
    b.on(c, M::Rope).tube(&curve(&[[-0.60, -3.33, 1.10], [-0.3, -3.36, 1.0], [0., -3.36, 0.96], [0.3, -3.36, 1.0], [0.60, -3.33, 1.10]], 5), &|_| 0.016, 8);
    // Glacis: the driver's window blocks and his hatch.
    let g = deck_front();
    for x in [-0.52, 0.52] {
        for k in [-1., 0., 1.] {
            let f = g.move_([x + k * 0.20, 0.20, 0.]).turn(2, -k * 16.);
            b.on(c, M::Paint).block(&f, [-0.085, -0.05, 0.], [0.085, 0.10, 0.115], 0.014);
            b.on(c, M::Glass).block(&f, [-0.066, -0.056, 0.030], [0.066, -0.046, 0.090], 0.003);
        }
        let n = if x > 0. { "hatch_driver" } else { "hatch_front" };
        let f = Frame::at([x, -0.92, 1.985]);
        b.bone(n, c, [x, -0.64, 2.02], [1., 0., 0.]);
        b.on(c, M::Steel).hoop(&f, &[[0.30, 0.], [0.30, 0.03], [0.27, 0.035], [0.265, 0.]], 28);
        hatch(b, n, &f.move_([0., 0., 0.025]), 0.27, true);
    }
    // ---- turret
    b.bone("turret", c, [0., 0.35, 2.02], [0., 0., 1.]);
    let o = [0., 0.35, 2.02];
    let t = "turret";
    b.on(c, M::Steel).hoop(&Frame::at(o), &[[0.80, -0.03], [0.80, 0.045], [0.74, 0.05], [0.70, 0.0]], 40);
    let half = |z: f64, k: f64| -> Vec<P> { [[0.30, -0.98], [0.62, -0.66], [0.78, 0.10], [0.70, 0.86], [0.34, 1.10], [-0.34, 1.10], [-0.70, 0.86], [-0.78, 0.10], [-0.62, -0.66], [-0.30, -0.98]].iter().map(|q| [q[0] * k, o[1] + q[1] * k, o[2] + z]).collect() };
    b.on(t, M::Paint).loft(&[half(0.05, 0.93), half(0.07, 0.99), half(0.09, 1.0), half(0.42, 0.80), half(0.44, 0.78)], true, [true; 2]);
    let top = o[2] + 0.44;
    pierce(b, t, top - 0.01, top - 0.05, &[([0.26, 0.55], [0.272, 0.272], true)], &|_| top);
    post(b, t, [0.26, 0.55, top - 0.02], 0.272, 0.40, false);
    // Plates on its cheeks and flanks.
    let ring = |z: f64, k: f64, i: usize| half(z, k)[i];
    for i in [0usize, 1, 2, 3, 5, 6, 7, 8] {
        let q = [ring(0.11, 0.99, i), ring(0.11, 0.99, i + 1), ring(0.40, 0.812, i + 1), ring(0.40, 0.812, i)];
        let n = unit(cross(sub(q[2], q[0]), sub(q[3], q[1])));
        let m = mul(add(add(q[0], q[1]), add(q[2], q[3])), 0.25);
        let f = Frame::along(m, n, sub(q[1], q[0]));
        let l: Vec<Q> = q.iter().map(|p| { let d = sub(*p, m); [dot(d, f.x), dot(d, f.y)] }).collect();
        applique(b, t, &f, &shrink(&l, 0.025), 0.045, 0.16);
    }
    // The gun on trunnions in its mantlet.
    b.bone("gun", t, [0., -0.52, 2.27], [1., 0., 0.]);
    let g = Frame { o: [0., -0.52, 2.27], x: [1., 0., 0.], y: [0., 0., 1.], z: [0., -1., 0.] };
    b.on("gun", M::Paint).slab(&Frame { o: g.o, x: [0., 1., 0.], y: [0., 0., 1.], z: [1., 0., 0.] }, &[[-0.44, -0.11], [-0.50, 0.], [-0.44, 0.13], [-0.10, 0.17], [0.05, 0.10], [0.05, -0.12]], -0.21, 0.21, 0.02);
    let n = b.sides(20, 4);
    b.on("gun", M::Steel).turned(&g, &[[0.075, 0.42], [0.075, 0.62], [0.058, 0.66], [0.050, 0.68], [0.046, 1.35], [0.042, 1.36], [0.038, 2.10], [0.040, 2.11]], n);
    b.on("gun", M::Steel).hoop(&g, &[[0.038, 2.10], [0.062, 2.12], [0.064, 2.16], [0.050, 2.18], [0.050, 2.22], [0.064, 2.24], [0.064, 2.30], [0.050, 2.32], [0.050, 2.36], [0.062, 2.38], [0.058, 2.44], [0.030, 2.44], [0.028, 2.30]], n);
    b.on("gun", M::Trim).turned(&g, &[[0.030, 2.30], [0.030, 2.305], [0., 2.306]], 12);
    // A shroud of rubber where it leaves its mantlet, and the sleeve it slides back in.
    let folds: Vec<Q> = (0..=10).map(|i| [if i % 2 == 0 { 0.112 } else { 0.092 } - 0.0016 * i as f64, 0.40 + 0.017 * i as f64]).collect();
    b.on("gun", M::Rubber).turned(&g, &[vec![[0.13, 0.385], [0.13, 0.40]], folds].concat(), n);
    b.on("gun", M::Paint).turned(&g, &[[0.070, 0.56], [0.076, 0.57], [0.076, 0.86], [0.070, 0.87], [0.062, 0.875], [0.062, 0.96], [0.054, 0.97]], n);
    b.on("gun", M::Steel).turned(&g.move_([0.13, 0.03, 0.]), &[[0.028, 0.40], [0.028, 0.60], [0.016, 0.62], [0.016, 0.98], [0.022, 0.99], [0.022, 1.06]], 12);
    b.point("muzzle", "gun", g.of([0., 0., 2.45]), [90., 0., 0.]);
    // Sight, smoke pots, hatch with its ring of periscopes, aerials, a basket.
    // The sight on a turning foot: a hood over two windows set deep, bolts round its face, a cable into the roof.
    let f = Frame::at([-0.42, -0.02, 2.46]);
    b.on(t, M::Steel).turned(&f, &[[0.125, 0.], [0.125, 0.018], [0.105, 0.022], [0.105, 0.045]], b_sides);
    b.on(t, M::Paint).block(&f, [-0.13, -0.13, 0.04], [0.13, 0.17, 0.262], 0.025);
    b.on(t, M::Paint).loft(&[-0.13, -0.215].map(|y| { let o = boxed(-0.128, 0.052, 0.128, 0.255, 0.02); let i = boxed(-0.112, 0.066, 0.112, 0.238, 0.014); let _ = &i; o.iter().map(|q| f.of([q[0], y, q[1] + if y < -0.2 && q[1] < 0.15 { 0.05 } else { 0. }])).collect::<Vec<P>>() }), true, [false; 2]);
    b.on(t, M::Trim).loft(&[-0.215, -0.13].map(|y| boxed(-0.118, 0.062, 0.118, 0.245, 0.014).iter().map(|q| f.of([q[0], y, q[1] + if y < -0.2 && q[1] < 0.15 { 0.05 } else { 0. }])).collect::<Vec<P>>()), true, [false; 2]);
    b.on(t, M::Trim).block(&f, [-0.118, -0.138, 0.062], [0.118, -0.128, 0.245], 0.);
    for (x, w) in [(-0.045, 0.055), (0.068, 0.034)] { let g = Frame { o: f.of([x, -0.140, 0.155]), x: [1., 0., 0.], y: [0., 0., 1.], z: [0., -1., 0.] }; b.on(t, M::Steel).hoop(&g, &[[w, 0.], [w, 0.016], [w * 0.88, 0.018], [w * 0.84, 0.004]], b_sides); b.on(t, M::Glass).turned(&g, &[[w * 0.86, 0.004], [w * 0.6, 0.010], [0., 0.013]], b_sides) }
    for (x, z) in [(-0.105, 0.075), (0.105, 0.075), (-0.105, 0.235), (0.105, 0.235)] { b.on(t, M::Steel).stud(f.of([x, 0.172, z]), [0., 1., 0.], 0.008, 6) }
    b.on(t, M::Rubber).tube(&curve(&[f.of([0.13, 0.08, 0.12]), f.of([0.19, 0.09, 0.12]), f.of([0.20, 0.12, 0.04]), f.of([0.20, 0.16, -0.01])], 4), &|_| 0.011, 7);
    let f = Frame::at([0.26, 0.55, 2.46]);
    b.on(t, M::Paint).hoop(&f, &[[0.36, 0.], [0.36, 0.06], [0.33, 0.08], [0.30, 0.08], [0.275, 0.07], [0.273, -0.02]], 32);
    for i in 0..7 { let g = f.turn(2, i as f64 * 45. - 45.).move_([0., -0.335, 0.075]); b.on(t, M::Paint).block(&g, [-0.07, -0.04, -0.02], [0.07, 0.05, 0.06], 0.012); b.on(t, M::Glass).block(&g, [-0.052, -0.046, 0.005], [0.052, -0.037, 0.046], 0.003) }
    b.bone("hatch_commander", t, [0.26, 0.86, 2.55], [1., 0., 0.]);
    hatch(b, "hatch_commander", &f.move_([0., 0., 0.075]), 0.275, true);
    for s in [-1., 1.] { for i in 0..4 {
        let f = Frame::along([s * (0.66 + 0.02 * i as f64), -0.44 + 0.115 * i as f64, 2.40], [s * (0.55 + 0.1 * i as f64), -0.75 + 0.12 * i as f64, 0.55], [0., 0., 1.]);
        b.on(t, M::Steel).hoop(&f, &[[0.043, -0.02], [0.043, 0.19], [0.036, 0.195], [0.035, 0.05]], 14);
        b.on(t, M::Trim).turned(&f, &[[0.036, 0.165], [0.036, 0.17], [0., 0.175]], 12);
    } b.on(t, M::Paint).block(&Frame::at([s * 0.70, -0.27, 2.36]).turn(2, s * 8.), [-0.05, -0.24, -0.05], [0.05, 0.24, 0.03], 0.012); }
    for (x, y, h) in [(-0.55, 1.12, 1.45), (0.55, 1.12, 0.95)] {
        b.on(t, M::Trim).turned(&Frame::at([x, y, 2.40]), &[[0.045, 0.], [0.045, 0.05], [0.02, 0.09], [0.018, 0.16]], 12);
        b.on(t, M::Trim).tube(&[[x, y, 2.55], [x, y + 0.01, 2.55 + h * 0.5], [x, y + 0.05, 2.55 + h]], &|t| 0.006 - 0.0035 * t, 6);
    }
    basket(b, t, [0., 1.48, 2.16], [0.58, 0.30, 0.28]);
    // ---- roof: hatches for those it carries, an intake, tools
    for (i, x) in [-0.45f64, 0.45].iter().enumerate() {
        let n = format!("hatch_rear_{}", if i == 1 { "l" } else { "r" });
        let f = Frame { o: [*x, 2.30, 2.012], x: [0., 1., 0.], y: [-x.signum(), 0., 0.], z: [0., 0., 1.] };
        let f = Frame { x: [0., -x.signum(), 0.], y: [x.signum(), 0., 0.], ..f };
        b.bone(&n, c, [x + 0.36 * x.signum(), 2.30, 2.05], [0., 1., 0.]);
        let mut k = Rig::new(b.coarse);
        hatch(&mut k, &n, &f, 0.36, false);
        k.parts.retain(|p| p.0 == n);
        b.put(&k, &Frame::HERE, [1.; 3]);
    }
    let f = Frame::at([0., -0.92, 1.99]);
    b.on(c, M::Paint).block(&f, [-0.20, -0.22, 0.], [0.20, 0.22, 0.05], 0.012);
    b.on(c, M::Trim).block(&f, [-0.18, -0.20, 0.046], [0.18, 0.20, 0.052], 0.);
    for (x0, y0, x1, y1) in [(-0.20, -0.22, 0.20, -0.195), (-0.20, 0.195, 0.20, 0.22), (-0.20, -0.20, -0.175, 0.20), (0.175, -0.20, 0.20, 0.20)] { b.on(c, M::Paint).block(&f, [x0, y0, 0.045], [x1, y1, 0.098], 0.004) }
    for i in 0..8 { b.on(c, M::Paint).block(&f.move_([0., -0.165 + 0.047 * i as f64, 0.076]).turn(0, 38.), [-0.178, -0.017, -0.0025], [0.178, 0.017, 0.0025], 0.001) }
    // Its belly: plates bolted on, covers to get at what is above them, plugs, eyes to tie it down by.
    for (y0, y1) in [(-1.15, -0.10), (0.02, 1.02), (1.14, 2.40)] {
        b.on(c, M::Paint).block(&Frame::HERE, [-0.60, y0, 0.480], [0.60, y1, 0.505], 0.006);
        for x in [-0.56, 0.56] { for i in 0..6 { b.on(c, M::Steel).stud([x, mix(y0 + 0.05, y1 - 0.05, i as f64 / 5.), 0.480], [0., 0., -1.], 0.014, 6) } }
        let m = (y0 + y1) / 2.;
        let f = Frame::along([0.24, m, 0.480], [0., 0., -1.], [1., 0., 0.]);
        b.on(c, M::Paint).turned(&f, &[[0.17, 0.], [0.17, 0.012], [0.15, 0.016], [0., 0.016]], 24);
        for i in 0..8 { let a = std::f64::consts::TAU * i as f64 / 8.; b.on(c, M::Steel).stud(f.of([0.145 * a.cos(), 0.145 * a.sin(), 0.015]), f.z, 0.010, 6) }
        b.on(c, M::Steel).turned(&Frame::along([-0.30, m + 0.16, 0.480], [0., 0., -1.], [1., 0., 0.]), &[[0.045, 0.], [0.042, 0.010], [0.026, 0.011], [0.026, 0.026], [0., 0.026]], 12);
        for x in [-0.10, -0.42] { b.on(c, M::Paint).block(&Frame::HERE, [x - 0.03, y0 + 0.10, 0.458], [x + 0.03, y1 - 0.10, 0.485], 0.008) }
    }
    for x in [-0.55, 0.55] { for y in [-1.20, 2.62] { b.on(c, M::Steel).tube(&(0..=10).map(|i| { let a = std::f64::consts::PI * i as f64 / 10.; [x, y + 0.06 * a.cos(), 0.50 - 0.075 * a.sin()] }).collect::<Vec<_>>(), &|_| 0.014, 8) } }
    bay(b);
    // ---- a ramp at the back, with a door in it
    b.bone("ramp", c, [0., 3.145, 0.78], [1., 0., 0.]);
    let f = Frame { o: [0., 3.12, 0.], x: [-1., 0., 0.], y: [0., 0., 1.], z: [0., 1., 0.] };
    b.on("ramp", M::Paint).slab(&f, &doorway(0.075), 0.034, 0.085, 0.012);
    // Its inner side: a frame of ribs that goes into the doorway, bars to tread on, and rubber in between.
    b.on("ramp", M::Second).slab(&f, &doorway(-0.035), 0.012, 0.036, 0.004);
    for x in [-0.42, 0.42] { b.on("ramp", M::Second).block(&f, [x - 0.03, 0.88, -0.032], [x + 0.03, 1.80, 0.014], 0.006) }
    for i in 0..10 { let z = 0.90 + 0.095 * i as f64; b.on("ramp", M::Steel).block(&f, [-0.38, z - 0.014, -0.022], [0.38, z + 0.014, 0.014], 0.005) }
    for z in [1.0, 1.70] { b.on("ramp", M::Second).block(&f, [-0.54, z - 0.03, -0.026], [-0.45, z + 0.03, 0.014], 0.005); b.on("ramp", M::Second).block(&f, [0.45, z - 0.03, -0.026], [0.54, z + 0.03, 0.014], 0.005) }
    b.on("ramp", M::Paint).slab(&f, &boxed(-0.36, 0.95, 0.36, 1.74, 0.08), 0.08, 0.108, 0.010);
    for z in [1.10, 1.58] { b.on("ramp", M::Steel).rod([0.40, 3.23, z - 0.07], [0.40, 3.23, z + 0.07], 0.022, 10); b.on("ramp", M::Steel).block(&Frame::at([0.33, 3.232, z]), [-0.08, -0.006, -0.035], [0.08, 0.008, 0.035], 0.004) }
    b.on("ramp", M::Steel).tube(&curve(&[[-0.28, 3.225, 1.28], [-0.28, 3.28, 1.29], [-0.28, 3.28, 1.44], [-0.28, 3.225, 1.45]], 3), &|_| 0.011, 8);
    // Hinges: knuckles by turns on the hull and on the ramp, on one pin.
    for x in [-0.46, 0.46] {
        for (i, dx) in [-0.10, -0.05, 0., 0.05, 0.10].into_iter().enumerate() {
            let own = if i % 2 == 0 { c } else { "ramp" };
            b.on(own, M::Steel).rod([x + dx - 0.023, 3.145, 0.78], [x + dx + 0.023, 3.145, 0.78], 0.034, 12);
            let (y0, z0, y1, z1) = if i % 2 == 0 { (3.10, 0.735, 3.145, 0.765) } else { (3.15, 0.78, 3.20, 0.90) };
            b.on(own, M::Steel).block(&Frame::HERE, [x + dx - 0.021, y0, z0], [x + dx + 0.021, y1, z1], 0.006);
        }
        b.on(c, M::Metal).rod([x - 0.15, 3.145, 0.78], [x + 0.15, 3.145, 0.78], 0.012, 8);
    }
    // Two cables let it down.
    for (x, tag) in [(0.565, "l"), (-0.565, "r")] {
        cable(b, c, "ramp", tag, [x, 2.98, 1.70], [x, 3.10, 1.70], 0.008, 1.79);
        b.on(c, M::Second).block(&Frame::HERE, [x - 0.03, 2.95, 1.73], [x + 0.03, 3.02, 1.94], 0.004);
        for s in [-1., 1.] { b.on("ramp", M::Second).block(&Frame::HERE, [x + s * 0.022 - 0.005, 3.08, 1.67], [x + s * 0.022 + 0.005, 3.16, 1.73], 0.003) }
    }
    // Exhaust with its heat shield along the right.
    let s = b.on(c, M::Steel);
    s.tube(&curve(&[[-1.22, -1.05, 1.62], [-1.36, -0.95, 1.60], [-1.40, -0.75, 1.60], [-1.40, 0.35, 1.60], [-1.42, 0.55, 1.63], [-1.52, 0.70, 1.72]], 5), &|_| 0.055, 12);
    b.on(c, M::Metal).part_turned(&Frame { o: [-1.40, -0.70, 1.60], x: [-1., 0., 0.], y: [0., 0., 1.], z: [0., 1., 0.] }, &[[0.072, 0.], [0.078, 0.01], [0.078, 0.95], [0.072, 0.96]], 12, -100., 100.);
    // Tools strapped to its left.
    let s = b.on(c, M::Wood);
    s.tube(&[[1.185, 0.10, 1.74], [1.185, 1.25, 1.74]], &|_| 0.017, 8);
    let s = b.on(c, M::Steel);
    s.slab(&Frame { o: [1.19, 0.02, 1.74], x: [0., 1., 0.], y: [0.34, 0., 0.94], z: [0.94, 0., -0.34] }, &round(&[(-0.26, -0.10, 0.06), (0.08, -0.11, 0.02), (0.12, 0., 0.0), (0.08, 0.11, 0.02), (-0.26, 0.10, 0.06)], 3), -0.004, 0.004, 0.001);
    for y in [0.35, 1.05] { s.block(&Frame::at([1.18, y, 1.74]).turn(1, 20.), [-0.03, -0.02, -0.035], [0.028, 0.02, 0.035], 0.005) }
    // ---- six wheels, each on its own arm
    let w = Wheel { r: 0.56, wide: 0.36, rim: 0.275, tread: Tread::Rough, kind: Rim::Army, disc: 0. };
    b.pair(|b| for (n, y) in [("front_l", -1.86), ("middle_l", -0.10), ("rear_l", 1.95)] {
        let (x, z) = (1.14, 0.56);
        let hub = format!("hub_{n}");
        b.bone(&hub, c, [x, y, z], [0., 0., 1.]);
        b.bone(&format!("wheel_{n}"), &hub, [x, y, z], [1., 0., 0.]);
        wheel(b, n, [x, y, z], &w, false);
        b.on(&hub, M::Steel).turned(&Frame { o: [x - 0.16, y, z], x: [0., 1., 0.], y: [0., 0., 1.], z: [1., 0., 0.] }, &[[0.10, -0.12], [0.17, -0.08], [0.17, 0.04], [0.10, 0.10]], 16);
        let s = b.on(c, M::Steel);
        for d in [-0.19, 0.19] { for (z0, z1) in [(0.60, 0.44), (0.80, 0.70)] { s.swept(&[[0.62, y + d, z0], [0.98, y + d * 0.3, z1]], &|_| boxed(-0.035, -0.022, 0.035, 0.022, 0.008), [0., 0., 1.], false) } }
        let mut k = Shell::default();
        strut(b.on(c, M::Steel), &mut k, [0.94, y + 0.10, 0.52], [0.90, y + 0.14, 1.10], 0.075, 0.012, 6.);
        b.on(c, M::Second).add(&k);
        b.on(c, M::Steel).rod([0.60, y, 0.60], [0.99, y, 0.56], 0.035, 10);
    });
    for (n, x, y, z) in [("seat_driver", 0.52, -0.92, 1.35), ("seat_commander", 0.26, 0.55, 1.65), ("seat_gunner", -0.35, 0.40, 1.60)] { b.point(n, if n == "seat_driver" { c } else { t }, [x, y, z], [0.; 3]) }
}

pub fn walked3(l: &[P], step: f64) -> Vec<P> {
    let mut out = Vec::new();
    for w in l.windows(2) { let n = (len(sub(w[1], w[0])) / step).ceil().max(1.) as usize; for k in 0..n { out.push(lerp(w[0], w[1], k as f64 / n as f64)) } }
    out.push(l[l.len() - 1]);
    out
}

/// A fuel can standing on a frame, its broad side along x, with straps round it.
pub fn jerry(b: &mut Rig, bone: &str, f: &Frame) {
    let g = Frame { o: f.o, x: f.x, y: f.z, z: mul(f.y, -1.) };
    let o = round(&[(-0.17, 0., 0.03), (0.17, 0., 0.03), (0.17, 0.40, 0.03), (0.06, 0.46, 0.03), (-0.17, 0.46, 0.03)], 3);
    b.on(bone, M::Paint).slab(&g, &o, -0.17, -0.01, 0.018);
    let s = b.on(bone, M::Paint);
    for (a, c) in [([-0.13, 0.06], [0.13, 0.40]), ([0.13, 0.06], [-0.13, 0.40])] { s.swept(&[g.of([a[0], a[1], -0.172]), g.of([c[0], c[1], -0.172])], &|_| boxed(-0.011, -0.006, 0.011, 0.006, 0.004), g.z, false) }
    for x in [-0.045, 0.02, 0.085] { s.tube(&curve(&[g.of([x - 0.10, 0.455, -0.09]), g.of([x - 0.09, 0.50, -0.09]), g.of([x + 0.01, 0.50, -0.09]), g.of([x + 0.02, 0.455, -0.09])], 2), &|_| 0.008, 6) }
    b.on(bone, M::Steel).turned(&Frame { o: g.of([0.12, 0.425, -0.09]), x: g.x, y: g.z, z: g.y }, &[[0.032, 0.], [0.032, 0.035], [0.026, 0.045], [0., 0.046]], 12);
    b.on(bone, M::Steel).block(&g, [-0.20, 0.14, -0.185], [0.20, 0.18, 0.], 0.004);
}

/// An open basket of rods.
pub fn basket(b: &mut Rig, bone: &str, at: P, s: P) {
    let k = b.on(bone, M::Steel);
    for z in [0., 0.5, 1.] { let z = at[2] + s[2] * z; k.swept(&[[-s[0], -s[1], 0.], [s[0], -s[1], 0.], [s[0], s[1], 0.], [-s[0], s[1], 0.]].map(|q| [at[0] + q[0], at[1] + q[1], z]), &|_| disc(0., 0., 0.010, 6), [0., 0., 1.], true) }
    for i in 0..7 { let x = at[0] + mix(-s[0], s[0], i as f64 / 6.); for y in [-s[1], s[1]] { k.tube(&[[x, at[1] + y, at[2]], [x, at[1] + y, at[2] + s[2]]], &|_| 0.008, 6) } k.tube(&[[x, at[1] - s[1], at[2]], [x, at[1] + s[1], at[2]]], &|_| 0.008, 6) }
    // What is stowed in it.
    cushion(b.on(bone, M::Seat), &Frame::at([at[0] - s[0] * 0.35, at[1], at[2] + s[2] * 0.55]), [s[0] * 1.1, s[1] * 1.7, s[2] * 1.05], 4., 16);
    b.on(bone, M::Seat).turned(&Frame { o: [at[0] + s[0] * 0.32, at[1] - s[1] * 0.1, at[2] + s[2] * 0.42], x: [0., 1., 0.], y: [0., 0., 1.], z: [1., 0., 0.] }, &[[0.02, 0.], [0.10, 0.004], [0.115, 0.03], [0.108, 0.10], [0.118, 0.2], [0.112, s[0] * 0.55], [0.02, s[0] * 0.58]], 14);
}
