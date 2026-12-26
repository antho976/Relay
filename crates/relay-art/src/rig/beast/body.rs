//! A beast's body as shapes melted into each other: trunk, neck and tail along their curves, legs
//! through their joints, feet, and over them the muscles and bones that show under a short coat.

use super::build::{place, Plan};
use super::head::{ease, Head};
use super::kinds::Foot;
use crate::rig::grow::Form;
use crate::rig::human::body::Make;
use crate::rig::human::field::{Node, Part, Path, Press, Shape, What};
use relay_mesh::math::{add, len, lerp, sub, unit, V3};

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

/// How far apart its toes are, in widths of the paw, so far along from their knuckles (0) to their ends (1).
pub fn apart(on: f32, furred: bool) -> f32 { if furred { 0.45 + 0.04 * on.clamp(0., 1.) } else { 0.44 + 0.19 * on.clamp(0., 1.) } }

/// Toes in a fan before the knuckle, their pads and the large pad behind them. `claws`: where each claw starts.
/// `furred`: hair and skin hold the toes together, and only their ends stand apart; else they are fingers.
fn paw(m: &mut Make, knuckle: V3, tip: V3, wide: f32, toe: f32, [fore, furred]: [bool; 2], claws: &mut Vec<Claw>) {
    let long = (knuckle[1] - tip[1]).max(0.01);
    let (ahead, half, melt) = if furred { (-0.24, 0.44, [0.42, 0.13]) } else { (-0.22, 0.46, [0.40, 0.22]) };
    m.egg(add(knuckle, [0., ahead * long, -knuckle[2] * 0.28]), [wide * if furred { 0.74 } else { 0.84 }, long * half, knuckle[2] * if furred { 0.70 } else { 0.64 }], [0.; 3], toe * if furred { 0.6 } else { 0.8 }, true);
    for (k, x) in [-1.5f32, -0.5, 0.5, 1.5].into_iter().enumerate() {
        let inner = x.abs() < 1.;
        let far = if inner { 1. } else if furred { 0.77 } else { 0.76 };
        let r = toe * if inner { 1. } else { 0.94 };
        let from = add(knuckle, [x * wide * apart(0., furred), -0.05 * long, -0.12 * knuckle[2]]);
        let to = [knuckle[0] + (tip[0] - knuckle[0]) + x * wide * apart(1., furred), knuckle[1] - long * far, r * 1.02];
        // Up over the toe's middle joint, then down to its end.
        let bend = [(from[0] + to[0]) / 2., from[1] + (to[1] - from[1]) * if furred { 0.56 } else { 0.52 }, r * 1.02 + (knuckle[2] - r) * if furred { 0.72 } else { 0.74 }];
        m.bar(from, bend, r * 0.92, r * 0.98, toe * melt[0], true);
        m.bar(bend, to, r * 0.98, r * if furred { 1.04 } else { 1.02 }, toe * melt[1], true);
        // Its pad.
        m.egg([to[0], to[1] + r * 0.35, r * 0.42], [r * 0.80, r * 1.25, r * 0.42], [0.; 3], toe * 0.15, true);
        let _ = k;
        // The claw comes out of a sheath on the toe's end, over its pad, and its root lies well inside.
        if furred { m.bar(add(to, [0., -r * 0.10, r * 0.48]), add(to, [x * r * 0.05, -r * 1.02, r * 0.34]), r * 0.50, r * 0.38, toe * 0.16, true) }
        claws.push(Claw { at: add(to, if furred { [x * r * 0.05, -r * 0.30, r * 0.40] } else { [0., -r * 0.72, r * 0.10] }), way: [x * 0.05, -1., if furred { 0.02 } else { 0.12 }], long: if fore { 1. } else { 0.8 }, thick: if furred { 0.82 } else { 1. }, fore });
    }
    m.egg([knuckle[0], knuckle[1] - long * 0.26, toe * 0.45], [wide * 0.62, long * 0.27, toe * 0.46], [0.; 3], toe * 0.2, true);
}

/// Three toes spread on the ground, thick at their joints; the inner one's claw is held up off it, and a small one goes back.
fn talon(m: &mut Make, knuckle: V3, tip: V3, wide: f32, toe: f32, claws: &mut Vec<Claw>) {
    let long = (knuckle[1] - tip[1]).max(0.01);
    m.egg(add(knuckle, [0., -0.06 * long, -knuckle[2] * 0.25]), [wide * 0.62, long * 0.26, knuckle[2] * 0.66], [0.; 3], toe, true);
    for (x, far, k) in [(-0.62f32, 0.72f32, 0.94f32), (0.06, 1.06, 1.), (0.66, 0.86, 0.92)] {
        let r = toe * k;
        let up = if x < -0.5 { 1.35 } else { 0. };
        let from = add(knuckle, [x * wide * 0.45, -0.04 * long, -0.18 * knuckle[2]]);
        let to = [knuckle[0] + (tip[0] - knuckle[0]) + x * wide * 1.25, knuckle[1] - long * far, r * (1.02 + up)];
        let bend = [(from[0] + to[0]) / 2., from[1] + (to[1] - from[1]) * 0.50, r * 1.10 + (knuckle[2] - r) * 0.42 + r * up * 0.7];
        m.bar(from, bend, r * 1.04, r * 0.96, toe * 0.6, true);
        m.bar(bend, to, r * 0.96, r * 0.90, toe * 0.35, true);
        // A pad under each of its joints.
        if up == 0. { for t in [0.12, 0.55, 0.96] { let q = lerp(bend, to, t); m.egg([q[0], q[1], r * 0.52], [r * 0.92, r * 1.15, r * 0.52], [0.; 3], toe * 0.25, true) } }
        let way = unit(sub(to, bend));
        claws.push(Claw { at: add(to, [way[0] * r * 0.5, way[1] * r * 0.5, r * 0.15]), way: [way[0], way[1], if up > 0. { 0.55 } else { 0.10 }], long: if up > 0. { 1.7 } else { 1. }, fore: false, thick: if up > 0. { 1.5 } else { 1.15 } });
    }
    let back = add(knuckle, [-wide * 0.34, long * 0.30, -0.35 * knuckle[2]]);
    let end = [back[0] - wide * 0.10, back[1] + long * 0.16, toe * 0.9];
    m.bar(add(knuckle, [-wide * 0.2, 0.05 * long, 0.10 * knuckle[2]]), end, toe * 0.62, toe * 0.55, toe * 0.5, true);
    claws.push(Claw { at: end, way: [-0.25, 0.9, -0.05], long: 0.6, fore: false, thick: 0.8 });
}

/// Three fingers that hang, spread, each with its claw.
fn hand(m: &mut Make, wrist: V3, knuckle: V3, tip: V3, wide: f32, claws: &mut Vec<Claw>) {
    let along = sub(tip, knuckle);
    m.egg(lerp(wrist, knuckle, 0.75), [wide * 0.55, wide * 0.62, wide * 0.55], [0.; 3], wide * 0.4, true);
    for (x, far) in [(-0.8f32, 0.78f32), (0., 1.05), (0.8, 0.92)] {
        let r = wide * 0.27;
        let from = add(knuckle, [x * wide * 0.42, 0., 0.]);
        let bend = add(from, [x * wide * 0.30, along[1] * 0.62 * far, along[2] * 0.30 * far]);
        let to = add(from, [x * wide * 0.34, along[1] * 0.92 * far, along[2] * far]);
        m.bar(from, bend, r * 1.05, r, r * 0.7, true);
        m.bar(bend, to, r, r * 0.88, r * 0.4, true);
        claws.push(Claw { at: to, way: unit(sub(to, bend)), long: 0.72, fore: true, thick: 0.9 });
    }
}

/// Where a claw starts and which way it goes; how long and thick it is beside its kind's; whether it is before.
pub struct Claw { pub at: V3, pub way: V3, pub long: f32, pub thick: f32, pub fore: bool }

/// The wall of a hoof, wider at the floor, its sole flat.
fn hoof(m: &mut Make, top: V3, tip: V3, wide: f32) {
    let node = |at: V3, k: f32, long: f32| Node { at, r: [wide * k, wide * k, wide * long, wide * long], square: 2.2 };
    let nodes = [node(top, 0.72, 0.78), node(lerp(top, [top[0], lerp(top, tip, 0.45)[1], 0.], 0.55), 0.86, 0.98), node([top[0], lerp(top, tip, 0.62)[1], 0.], 1.0, 1.20)];
    put(m, &nodes, AHEAD, [wide * 0.3, 0.002], wide * 0.10, true);
}

/// Everything but the head. Gives the claws of the left side.
pub fn pieces(p: &Plan, h: &Head, m: &mut Make) -> Vec<Claw> {
    let mut claws = Vec::new();
    m.part = Part::Trunk;
    let nodes: Vec<Node> = p.trunk.iter().map(|t| Node { at: place(t[0], t[1], 0.), r: [t[4], t[4], t[2], t[3]], square: t[5] }).collect();
    put(m, &nodes, UP, [0.035, 0.03], 0.01, false);
    let nodes: Vec<Node> = p.neck.iter().map(|n| Node { at: neck_at(p, n[0]), r: [n[3], n[3], n[1], n[2]], square: 2. }).collect();
    // It ends inside the skull, thinner than that: one that stopped where the head begins would be a collar behind the ears.
    let mut on = nodes.clone();
    if let Some(last) = nodes.last().filter(|_| p.skull.fang > 0.01 && p.skull.ear_size[0] > 0.) { let way = unit(add(unit(sub(last.at, nodes[nodes.len() - 2].at)), h.ahead));
        on.push(Node { at: add(last.at, relay_mesh::math::mul(way, 0.17 * h.long)), r: last.r.map(|r| r * 0.62), square: 2. }) }
    put(m, &on, [0., 0.6, 1.], [0.12, 0.05], 0.09, false);
    // The throat, from under the jaw to the neck's front.
    let before = nodes[nodes.len() - 2];
    let under = |n: &Node, over: V3| add(n.at, relay_mesh::math::mul(over, -0.45 * n.r[3]));
    let line = neck_line(p);
    let along = relay_mesh::math::unit(sub(line[line.len() - 1], line[line.len() - 2]));
    let over = relay_mesh::math::unit([0., -along[2], along[1]]);
    let over = if over[2] < 0. { relay_mesh::math::mul(over, -1.) } else { over };
    let [_, bottom, half] = h.outline(0.17);
    m.bar(h.p(0., 0.17, bottom * 0.52), under(&before, over), (half * 0.62).min(-bottom * 0.62) * h.long, before.r[3] * 0.60, 0.05, false);
    // The two long muscles from the skull to the breast bone, which fill the angle between throat and chest.
    if p.trunk.len() > 3 && p.four() {
        let t = &p.trunk[p.trunk.len() - 3];
        let end = place(t[0], t[1] - 0.45 * t[3], t[4] * 0.42);
        let a = under(&nodes[1], over);
        m.bar(add(a, [t[4] * 0.36, 0., 0.]), end, nodes[1].r[0] * 0.44, t[3] * 0.33, 0.09, true);
    }
    // ---- legs
    m.part = Part::Arm;
    let fore: Vec<[f32; 3]> = p.fore[1..].to_vec();
    if p.arms() { leg(m, &fore, &p.fore_r, 0.05, if p.four() { 0.045 } else { 0.028 }) }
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
    if p.four() { m.bar(add(elbow, [0., 0.012, -0.01]), add(elbow, [0., 0.050, 0.028]), 0.024, 0.021, 0.03, true) }
    // ---- feet
    let (knuckle, tip) = (at(p.fore[4]), at(p.fore[5]));
    let (knuckle2, tip2) = (at(p.hind[3]), at(p.hind[4]));
    let furred = p.skull.ear_size[0] > 0.;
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
            paw(m, knuckle, tip, wide, toe, [true, furred], &mut claws);
            // The dew claw and the pad behind the wrist.
            let wrist = at(p.fore[3]);
            if furred {
                // The wrist's small bone behind it and the ends of the forearm's two beside it; the sinew that goes down from there,
                // and the one down the front.
                let r = p.fore_r.iter().min_by(|a, b| (a[0] - 2.).abs().total_cmp(&(b[0] - 2.).abs())).map_or(0.025, |r| (r[1] + r[2]) / 2.);
                m.egg(add(wrist, [0., 0.98 * r, 0.10 * r]), [0.46 * r, 0.50 * r, 0.62 * r], [0.; 3], 0.5 * r, true);
                for x in [-0.86f32, 0.90] { m.egg(add(wrist, [x * r, 0.05 * r, 0.42 * r]), [0.34 * r, 0.50 * r, 0.60 * r], [0.; 3], 0.5 * r, true) }
                m.bar(add(wrist, [0., 0.92 * r, -0.30 * r]), add(knuckle, [0., 0.70 * r, 0.40 * r]), 0.32 * r, 0.36 * r, 0.35 * r, true);
                m.bar(add(wrist, [0., -0.88 * r, -0.60 * r]), add(knuckle, [0., -0.62 * r, 0.70 * r]), 0.24 * r, 0.26 * r, 0.40 * r, true);
            }
            m.egg(add(wrist, [0.004, p.fore_r[p.fore_r.len() - 3][4] * 0.92, -wide * 0.40]), [toe * 0.6, toe * 0.5, toe * 0.7], [0.; 3], toe * 0.6, true);
            m.part = Part::Leg;
            paw(m, knuckle2, tip2, wide * 0.94, toe * 0.96, [false, furred], &mut claws);
        }
        Foot::Talon { wide, toe, .. } => {
            m.part = Part::Arm;
            if p.arms() { hand(m, at(p.fore[3]), knuckle, tip, wide * 0.92, &mut claws) }
            m.part = Part::Leg;
            talon(m, knuckle2, tip2, wide, toe, &mut claws);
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
    let press = Press(std::sync::Arc::new(move |q: V3| of.stuffed(q, head.of_place(q))));
    m.part = Part::Trunk;
    m.put(Shape::Lump(Form::Egg { at: [0., 0., 0.7], r: [2., 4., 2.], turn: [[1., 0., 0.], [0., 1., 0.], UP] }), What::Press(press), false);
}
