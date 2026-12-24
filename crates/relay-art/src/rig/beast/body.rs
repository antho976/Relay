//! A beast's body as shapes melted into each other: trunk, neck and tail along their curves, legs
//! through their joints, feet, and over them the muscles and bones that show under a short coat.

use super::build::{place, Plan};
use super::head::{ease, Head};
use super::kinds::Foot;
use crate::rig::grow::Form;
use crate::rig::human::body::Make;
use crate::rig::human::field::{Node, Part, Path, Press, Shape, What};
use relay_mesh::math::{add, len, lerp, sub, V3};

const UP: V3 = [0., 0., 1.];
const AHEAD: V3 = [0., -1., 0.];

fn put(m: &mut Make, nodes: &[Node], over: V3, ends: [f32; 2], melt: f32, both: bool) {
    m.put(Shape::Path(Box::new(Path::new(nodes, over, ends))), What::Join(melt), both);
}

/// The middle of the neck at a share of the way from its first joint to the head.
fn neck_at(p: &Plan, t: f32) -> V3 {
    let on: Vec<V3> = p.back.iter().filter(|b| b.0.starts_with("neck") || b.0 == "head").map(|b| place(b.1[0], b.1[1], 0.)).collect();
    let x = t * (on.len() - 1) as f32;
    let i = (x as usize).min(on.len() - 2);
    lerp(on[i], on[i + 1], x - i as f32)
}

pub fn neck_line(p: &Plan) -> Vec<V3> {
    p.back.iter().filter(|b| b.0.starts_with("neck") || b.0 == "head").map(|b| place(b.1[0], b.1[1], 0.)).collect()
}

/// The skin raised along a line of the side view, thickest in its middle, with a furrow at its edges.
fn strap(m: &mut Make, line: &[[f32; 2]], wide: f32, high: f32) {
    let line: Vec<[f32; 2]> = line.to_vec();
    let mut far = vec![0f32];
    for w in line.windows(2) { far.push(far[far.len() - 1] + ((w[1][0] - w[0][0]).powi(2) + (w[1][1] - w[0][1]).powi(2)).sqrt()) }
    let whole = far[far.len() - 1];
    let (mut lo, mut hi) = ([f32::MAX; 2], [f32::MIN; 2]);
    for p in &line { (0..2).for_each(|k| { lo[k] = lo[k].min(p[k] - wide * 1.6); hi[k] = hi[k].max(p[k] + wide * 1.6) }) }
    let press = Press(std::sync::Arc::new(move |p: V3| {
        if p[0] <= 0. { return 0. }
        let q = [-p[1], p[2]];
        let mut best = (f32::MAX, 0.);
        for (i, w) in line.windows(2).enumerate() {
            let (d, e) = ([w[1][0] - w[0][0], w[1][1] - w[0][1]], [q[0] - w[0][0], q[1] - w[0][1]]);
            let t = ((e[0] * d[0] + e[1] * d[1]) / (d[0] * d[0] + d[1] * d[1]).max(1e-9)).clamp(0., 1.);
            let o = ((e[0] - d[0] * t).powi(2) + (e[1] - d[1] * t).powi(2)).sqrt();
            if o < best.0 { best = (o, (far[i] + (far[i + 1] - far[i]) * t) / whole) }
        }
        let r = best.0 / wide;
        if r > 1.6 { return 0. }
        // A belly between two tendons.
        let belly = (best.1 * (1. - best.1) * 4.).max(0.).powf(0.6) * 0.85 + 0.15;
        let bump = if r < 1. { (1. - r * r) * (1. - r * r) } else { 0. };
        let furrow = (-((r - 1.05) / 0.28).powi(2)).exp();
        high * belly * (bump - 0.30 * furrow) * ease(p[0] / 0.05)
    }));
    let (at, r) = (place((lo[0] + hi[0]) / 2., (lo[1] + hi[1]) / 2., 0.2), [0.2, (hi[0] - lo[0]) / 2., (hi[1] - lo[1]) / 2.]);
    m.put(Shape::Lump(Form::Egg { at, r, turn: [[1., 0., 0.], [0., 1., 0.], UP] }), What::Press(press), true);
}

/// A leg down to its elbow or stifle, and from there on: apart, so that the hollow of the bend is where the two meet.
fn leg(m: &mut Make, joints: &[[f32; 3]], rings: &[[f32; 5]], first: f32, melt: f32) {
    let node = |r: &[f32; 5]| Node { at: Plan::along(joints, r[0]), r: [r[1], r[2], r[3], r[4]], square: 2. };
    let up: Vec<Node> = rings.iter().filter(|r| r[0] <= 1.).map(node).collect();
    let low: Vec<Node> = rings.iter().filter(|r| r[0] >= 1.).map(node).collect();
    let r = up[up.len() - 1].r;
    put(m, &up, AHEAD, [first, r[2].min(r[3]) * 0.7], melt, true);
    put(m, &low, AHEAD, [r[2].min(r[3]) * 0.8, 0.015], melt, true);
}

/// Toes in a fan before the knuckle, their pads and the large pad behind them. `claw`: where each claw starts.
fn paw(m: &mut Make, knuckle: V3, tip: V3, wide: f32, toe: f32, claws: &mut Vec<(V3, V3)>) {
    let long = (knuckle[1] - tip[1]).max(0.01);
    m.egg(add(knuckle, [0., -0.22 * long, -knuckle[2] * 0.28]), [wide * 0.84, long * 0.46, knuckle[2] * 0.64], [0.; 3], toe * 0.8, true);
    for (k, x) in [-1.5f32, -0.5, 0.5, 1.5].into_iter().enumerate() {
        let inner = x.abs() < 1.;
        let far = if inner { 1. } else { 0.80 };
        let r = toe * if inner { 1. } else { 0.94 };
        let from = add(knuckle, [x * wide * 0.44, -0.05 * long, -0.12 * knuckle[2]]);
        let to = [knuckle[0] + (tip[0] - knuckle[0]) + x * wide * 0.56, knuckle[1] - long * far, r * 1.02];
        // Up over the toe's middle joint, then down to its end.
        let bend = [(from[0] + to[0]) / 2., from[1] + (to[1] - from[1]) * 0.52, r * 1.02 + (knuckle[2] - r) * 0.62];
        m.bar(from, bend, r * 0.92, r * 0.98, toe * 0.55, true);
        m.bar(bend, to, r * 0.98, r * 1.02, toe * 0.45, true);
        // Its pad.
        m.egg([to[0], to[1] + r * 0.35, r * 0.42], [r * 0.80, r * 1.25, r * 0.42], [0.; 3], toe * 0.15, true);
        let _ = k;
        claws.push((add(to, [0., -r * 0.72, r * 0.10]), [x * 0.05, -1., 0.12]));
    }
    m.egg([knuckle[0], knuckle[1] - long * 0.26, toe * 0.45], [wide * 0.62, long * 0.27, toe * 0.46], [0.; 3], toe * 0.2, true);
}

/// The wall of a hoof, wider at the floor, its sole flat.
fn hoof(m: &mut Make, top: V3, tip: V3, wide: f32) {
    let node = |at: V3, k: f32, long: f32| Node { at, r: [wide * k, wide * k, wide * long, wide * long], square: 2.2 };
    let nodes = [node(top, 0.72, 0.78), node(lerp(top, [top[0], lerp(top, tip, 0.45)[1], 0.], 0.55), 0.86, 0.98), node([top[0], lerp(top, tip, 0.62)[1], 0.], 1.0, 1.20)];
    put(m, &nodes, AHEAD, [wide * 0.3, 0.002], wide * 0.10, true);
}

/// Everything but the head. Gives the claws of the left side: where each starts and which way it goes, those before first.
pub fn pieces(p: &Plan, h: &Head, m: &mut Make) -> Vec<(V3, V3)> {
    let mut claws = Vec::new();
    m.part = Part::Trunk;
    let nodes: Vec<Node> = p.trunk.iter().map(|t| Node { at: place(t[0], t[1], 0.), r: [t[4], t[4], t[2], t[3]], square: t[5] }).collect();
    put(m, &nodes, UP, [0.035, 0.03], 0.01, false);
    let nodes: Vec<Node> = p.neck.iter().map(|n| Node { at: neck_at(p, n[0]), r: [n[3], n[3], n[1], n[2]], square: 2. }).collect();
    put(m, &nodes, [0., 0.6, 1.], [0.05, 0.05], 0.07, false);
    // The throat, from under the jaw to the neck's front.
    let before = nodes[nodes.len() - 2];
    let under = |n: &Node, over: V3| add(n.at, relay_mesh::math::mul(over, -0.45 * n.r[3]));
    let line = neck_line(p);
    let along = relay_mesh::math::unit(sub(line[line.len() - 1], line[line.len() - 2]));
    let over = relay_mesh::math::unit([0., -along[2], along[1]]);
    let over = if over[2] < 0. { relay_mesh::math::mul(over, -1.) } else { over };
    let [_, bottom, half] = h.outline(0.17);
    m.bar(h.p(0., 0.17, bottom * 0.52), under(&before, over), (half * 0.62).min(-bottom * 0.62) * h.long, before.r[3] * 0.60, 0.05, false);
    // ---- legs
    m.part = Part::Arm;
    let fore: Vec<[f32; 3]> = p.fore[1..].to_vec();
    leg(m, &fore, &p.fore_r, 0.05, 0.045);
    m.part = Part::Leg;
    leg(m, &p.hind, &p.hind_r, 0.08, 0.055);
    // The point of the hock and the tendon to it, the point of the elbow, the knee's small bone.
    let at = |j: [f32; 3]| place(j[0], j[1], j[2]);
    let (stifle, hock) = (at(p.hind[1]), at(p.hind[2]));
    let r = p.hind_r.iter().min_by(|a, b| (a[0] - 2.).abs().total_cmp(&(b[0] - 2.).abs())).map_or(0.03, |r| (r[1] + r[2]) / 2.);
    let shin = len(sub(stifle, hock));
    let heel = if p.flat() { add(hock, [0., 0.045, -0.02]) } else { add(hock, [0., 0.115 * shin, 0.055 * shin]) };
    m.bar(add(hock, [0., 0.02 * shin, -0.12 * shin]), heel, r * 0.80, r * 0.66, r * 0.9, true);
    // The thin web between the tendon and the shin, then the tendon.
    let calf = add(lerp(stifle, hock, 0.45), [0., 0.085 * shin, 0.]);
    m.bar(add(lerp(stifle, hock, 0.92), [0., 0.045 * shin, 0.]), lerp(lerp(stifle, hock, 0.55), calf, 0.5), r * 0.42, r * 0.7, r * 1.1, true);
    m.bar(heel, calf, r * 0.44, r * 0.66, r * 1.1, true);
    m.raise(add(stifle, [0., -0.03, 0.01]), [0.05, 0.035, 0.04], [0.; 3], 0.006 * p.muscle.min(1.2), true);
    m.part = Part::Arm;
    let elbow = at(p.fore[2]);
    m.bar(add(elbow, [0., 0.012, -0.01]), add(elbow, [0., 0.050, 0.028]), 0.024, 0.021, 0.03, true);
    // ---- feet
    let (knuckle, tip) = (at(p.fore[4]), at(p.fore[5]));
    let (knuckle2, tip2) = (at(p.hind[3]), at(p.hind[4]));
    match p.foot {
        Foot::Paw { wide, toe, .. } => {
            if p.flat() {
                // The heel behind and the sole to the toes, on the floor.
                m.part = Part::Leg;
                let node = |at: V3, w: f32, over: f32| Node { at, r: [w, w, over, at[2] + 0.001], square: 2.4 };
                let (x, back) = (hock[0], hock[1]);
                let nodes = [node([x, back + 0.050, 0.030], wide * 0.46, 0.040), node([x, back, 0.034], wide * 0.52, 0.060), node([(x + knuckle2[0]) / 2., (back + knuckle2[1]) / 2., 0.030], wide * 0.66, 0.050), node([knuckle2[0], knuckle2[1], 0.026], wide * 0.82, 0.034)];
                put(m, &nodes, UP, [0.022, 0.03], 0.035, true);
            }
            m.part = Part::Arm;
            paw(m, knuckle, tip, wide, toe, &mut claws);
            // The dew claw and the pad behind the wrist.
            let wrist = at(p.fore[3]);
            m.egg(add(wrist, [0.004, p.fore_r[p.fore_r.len() - 3][4] * 0.92, -wide * 0.40]), [toe * 0.6, toe * 0.5, toe * 0.7], [0.; 3], toe * 0.6, true);
            m.part = Part::Leg;
            paw(m, knuckle2, tip2, wide * 0.94, toe * 0.96, &mut claws);
        }
        Foot::Hoof { wide } => {
            m.part = Part::Arm;
            hoof(m, Plan::along(&fore, 3.62), tip, wide);
            m.part = Part::Leg;
            hoof(m, Plan::along(&p.hind, 3.62), tip2, wide * 0.95);
        }
        Foot::Cloven { wide } => {
            // Two claws with a cleft between, and the two small ones behind that seldom touch.
            for (part, joints, tip, k) in [(Part::Arm, &fore, tip, 1.), (Part::Leg, &p.hind, tip2, 0.95)] {
                m.part = part;
                let (top, w) = (Plan::along(joints, 3.62), wide * k);
                for x in [-1f32, 1.] { hoof(m, add(top, [x * w * 0.46, 0., 0.]), add(tip, [x * w * 0.58, -0.10 * w, 0.]), w * 0.56) }
                let back = Plan::along(joints, 3.12);
                for x in [-1f32, 1.] { m.egg(add(back, [x * w * 0.50, w * 0.95, -w * 0.25]), [w * 0.28, w * 0.30, w * 0.48], [0.; 3], w * 0.25, true) }
            }
        }
    }
    // ---- tail
    if p.tail.len() > 2 {
        m.part = Part::Tail;
        let nodes: Vec<Node> = p.tail.iter().map(|t| Node { at: place(t[0], t[1], 0.), r: [t[2]; 4], square: 2. }).collect();
        put(m, &nodes, [0., 0.7, 1.], [0.03, 0.02], 0.04, false);
    }
    // ---- a wing's arm, and the flesh that carries it on the back and before the shoulder
    if let Some(w) = &p.wing {
        m.part = Part::Wing;
        let [r, e, t] = w.arm();
        let [a, b, c, _] = w.thick;
        let node = |at: V3, r: f32| Node { at, r: [r; 4], square: 2. };
        let nodes = [node(r, a), node(lerp(r, e, 0.45), a * 0.98), node(e, b), node(lerp(e, t, 0.3), b * 1.12), node(t, c)];
        put(m, &nodes, AHEAD, [a * 0.8, c * 0.9], a * 0.9, true);
        m.part = Part::Trunk;
        m.bar(add(r, [-0.02, -0.08, -0.05]), add(r, [-0.03, 0.13, -0.05]), a * 0.85, a * 0.75, a * 1.4, true);
    }
    // ---- what shows through
    m.part = Part::Trunk;
    for (line, wide, high) in &p.straps { strap(m, line, *wide, high * p.muscle * p.kind.shows) }
    if p.old > 0. || p.fat < 0. {
        // Ribs, and hips' points: on the lean and the old.
        let k = (0.0028 * p.old + 0.0038 * (-p.fat).max(0.)) * (1. - p.young);
        for i in 0..6 {
            let f = 0.17 - 0.052 * i as f32;
            strap(m, &[[f + 0.05, 0.90], [f + 0.01, 0.78], [f + 0.035, 0.64]], 0.017, k);
        }
    }
    claws
}

/// The middle line from the back of the head to the tail's end, and which way is over it.
pub fn top_line(p: &Plan) -> Vec<(V3, V3)> {
    let mut on = neck_line(p);
    on.reverse();
    let front = on[on.len() - 1][1];
    on.extend(p.trunk.iter().rev().map(|t| place(t[0], t[1] + t[2] * 0.3, 0.)).filter(|q| q[1] > front + 0.08));
    let end = on[on.len() - 1][1];
    on.extend(p.tail.iter().map(|t| place(t[0], t[1], 0.)).filter(|q| q[1] > end + 0.04));
    let last = on.len() - 1;
    (0..=last).map(|i| {
        let d = sub(on[(i + 1).min(last)], on[i.saturating_sub(1)]);
        (on[i], relay_mesh::math::unit([0., -d[2], d[1]]))
    }).collect()
}

/// The coat's thickness over all there is so far.
pub fn coat(p: &Plan, h: &Head, m: &mut Make) {
    if p.fur <= 0. || p.coat.is_empty() { return }
    let (of, head) = (p.clone(), h.clone());
    let press = Press(std::sync::Arc::new(move |q: V3| of.coat_at(q, head.of_place(q))));
    m.part = Part::Trunk;
    m.put(Shape::Lump(Form::Egg { at: [0., 0., 0.7], r: [2., 4., 2.], turn: [[1., 0., 0.], [0., 1., 0.], UP] }), What::Press(press), false);
}
