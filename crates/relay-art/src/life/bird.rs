//! A bird, its wings spread as a figure's arms are at rest: a body of melted shapes under feathers
//! that lie over one another, flight feathers that fan on bones of their own, a horny beak that
//! opens, scaled feet with claws. In heights of its own as it stands, its feet on z = 0.

use super::feather::{small, strewn, Quill};
use super::flesh::*;
use super::{BoneAt, LifeRecipe};
use crate::rig::human::body::Make;
use crate::rig::human::field::{Field, Node, Path, Shape, What};
use crate::rig::human::skin::Skin;
use crate::rig::human::Human;
use relay_mesh::math::{add, cross, dot, len, lerp, mul, sub, unit, V3};
use std::f32::consts::PI;

/// What a point is of, in the last of its numbers.
pub mod kind {
    pub const SKIN: f32 = 0.;
    /// Outer and inner flight feathers, those nearest the body, the tail's.
    pub const PRIMARY: f32 = 1.;
    pub const SECONDARY: f32 = 2.;
    pub const TERTIAL: f32 = 3.;
    pub const TAIL: f32 = 4.;
    /// What covers their roots, large, middling and small, and under the wing.
    pub const GREAT: f32 = 5.;
    pub const MIDDLE: f32 = 6.;
    pub const LEAST: f32 = 7.;
    pub const UNDER: f32 = 8.;
    pub const BODY: f32 = 9.;
    /// The bare arm under all of those.
    pub const ARM: f32 = 10.;
}

pub struct Plan {
    neck: f32,
    head: f32,
    beak: f32,
    hook: f32,
    pub wings: f32,
    tail: f32,
    bulk: f32,
}

/// Its shoulder, elbow, wrist and the end of its hand, spread.
pub const SHOULDER: V3 = [0.100, -0.150, 0.690];
const ELBOW: V3 = [0.275, -0.055, 0.700];
const WRIST: V3 = [0.505, -0.160, 0.710];
const HAND: V3 = [0.665, -0.140, 0.706];
const TAIL: V3 = [0., 0.285, 0.462];

/// How many flight feathers a wing has: on its hand, on its forearm, on its arm.
const PRIMARIES: usize = 10;
const SECONDARIES: usize = 9;
const TERTIALS: usize = 4;

impl Plan {
    pub fn new(r: &LifeRecipe) -> Plan {
        Plan { neck: r.get("neck"), head: r.get("head"), beak: r.get("beak"), hook: r.get("hook"), wings: r.get("wings"), tail: r.get("tail"), bulk: r.get("bulk") }
    }

    /// A place of the neck or head: the longer the neck, the further it is carried up and ahead.
    fn up(&self, p: V3) -> V3 {
        let k = ease((p[2] - 0.70) / 0.12) * (self.neck - 1.) * 0.20;
        [p[0], p[1] - 0.25 * k, p[2] + k]
    }

    /// The same of the head, which has a size of its own.
    fn on_head(&self, p: V3) -> V3 {
        let c = [0., -0.300, 0.880];
        self.up_all(add(c, mul(sub(p, c), self.head)))
    }

    fn up_all(&self, p: V3) -> V3 { let k = (self.neck - 1.) * 0.20; [p[0], p[1] - 0.25 * k, p[2] + k] }

    /// A place of the spread wing, out from its shoulder.
    fn out(&self, p: V3) -> V3 { add(SHOULDER, mul(sub(p, SHOULDER), self.wings)) }

    pub fn bones(&self) -> Vec<BoneAt> {
        let mut out: Vec<BoneAt> = vec![("root".into(), None, [0.; 3])];
        let mut put = |n: &str, up: &str, at: V3| out.push((n.into(), Some(up.into()), at));
        put("pelvis", "root", [0., 0.100, 0.530]);
        put("spine_01", "pelvis", [0., 0., 0.568]);
        put("spine_02", "spine_01", [0., -0.110, 0.620]);
        put("neck_01", "spine_02", [0., -0.225, 0.705]);
        put("neck_02", "neck_01", self.up([0., -0.268, 0.790]));
        put("head", "neck_02", self.up_all([0., -0.292, 0.862]));
        put("jaw", "head", self.on_head([0., -0.345, 0.876]));
        put("tail_01", "pelvis", TAIL);
        for (s, k) in [("l", 1.), ("r", -1.)] {
            let m = |p: V3| [p[0] * k, p[1], p[2]];
            put(&format!("tail_fan_{s}"), "tail_01", m(add(TAIL, [0.035, 0.012, -0.004])));
            put(&format!("thigh_{s}"), "pelvis", m([0.072, 0.045, 0.520]));
            put(&format!("calf_{s}"), &format!("thigh_{s}"), m([0.098, -0.050, 0.420]));
            put(&format!("foot_{s}"), &format!("calf_{s}"), m(ANKLE));
            put(&format!("ball_{s}"), &format!("foot_{s}"), m(TOES));
            put(&format!("wing_01_{s}"), "spine_02", m(SHOULDER));
            put(&format!("wing_02_{s}"), &format!("wing_01_{s}"), m(self.out(ELBOW)));
            put(&format!("wing_03_{s}"), &format!("wing_02_{s}"), m(self.out(WRIST)));
            // Fans of flight feathers, the outermost first.
            for i in 0..4 { put(&format!("primary_{:02}_{s}", i + 1), &format!("wing_03_{s}"), m(self.primary(i as f32 * 3.).0)) }
            for i in 0..3 { put(&format!("secondary_{:02}_{s}", i + 1), &format!("wing_02_{s}"), m(self.secondary(i as f32 * 4.).0)) }
            put(&format!("tertial_01_{s}"), &format!("wing_01_{s}"), m(self.tertial(0.5).0));
        }
        out
    }

    /// Where the `i`th primary is rooted, from the outermost at 0, which way it points (degrees back from straight out) and how long it is.
    fn primary(&self, i: f32) -> (V3, f32, f32) {
        let t = i / (PRIMARIES - 1) as f32;
        let at = lerp(HAND, [WRIST[0] + 0.012, WRIST[1] + 0.012, WRIST[2]], t.powf(0.85));
        let way = between(&[[0., 9.], [0.33, 26.], [0.66, 46.], [1., 67.]], t);
        let long = between(&[[0., 0.52], [0.12, 0.60], [0.30, 0.635], [0.55, 0.55], [1., 0.415]], t);
        (self.out(add(at, [0., 0.012, 0.])), way, long * self.wings)
    }

    fn secondary(&self, i: f32) -> (V3, f32, f32) {
        let t = i / (SECONDARIES - 1) as f32;
        let at = lerp(WRIST, ELBOW, 0.05 + 0.90 * t);
        (self.out(add(at, [0., 0.014, 0.])), 73. + 24. * t, (0.405 - 0.030 * t) * self.wings)
    }

    fn tertial(&self, i: f32) -> (V3, f32, f32) {
        let t = i / (TERTIALS - 1) as f32;
        let at = lerp(ELBOW, SHOULDER, 0.06 + 0.62 * t);
        (self.out(add(at, [0., 0.016, 0.004])), 99. + 9. * t, (0.365 - 0.10 * t) * self.wings)
    }

    /// The line of its trunk from the tail on, with how wide, how high over and how deep under it is.
    fn trunk(&self) -> Vec<Node> {
        let b = self.bulk;
        let n = |y: f32, z: f32, w: f32, o: f32, u: f32| Node { at: self.up([0., y, z]), r: [w * b, w * b, o * b.sqrt(), u * b], square: 2. };
        vec![n(0.335, 0.440, 0.046, 0.030, 0.034), n(0.250, 0.474, 0.078, 0.052, 0.062), n(0.140, 0.515, 0.118, 0.086, 0.112), n(0.020, 0.558, 0.146, 0.110, 0.158), n(-0.090, 0.606, 0.155, 0.116, 0.172), n(-0.180, 0.662, 0.138, 0.104, 0.150), n(-0.238, 0.735, 0.110, 0.094, 0.114), n(-0.268, 0.805, 0.088, 0.082, 0.090), n(-0.285, 0.865, 0.074, 0.072, 0.074)]
    }
}

const ANKLE: V3 = [0.090, 0.075, 0.250];
const TOES: V3 = [0.088, 0.002, 0.024];

fn path(m: &mut Make, nodes: &[Node], ends: [f32; 2], melt: f32, both: bool) {
    m.put(Shape::Path(Box::new(Path::new(nodes, [0., 0., 1.], ends))), What::Join(melt), both);
}

pub fn make(r: &LifeRecipe, names: Vec<String>) -> Result<Human, String> {
    let p = Plan::new(r);
    let mut b = Body::new(names);
    let budget = r.tris as f32;
    let fine = (budget / 32_000.).sqrt().clamp(0.6, 1.8);
    let some = |n: f32, least: usize| ((n * fine).round() as usize).max(least);
    let (skin, f) = trunk(&p, &mut b, 0.13 * budget);
    wing(r, &p, &mut b, &some);
    tail(r, &p, &mut b, &some);
    beak(&p, &mut b, &some);
    legs(&p, &mut b, &some);
    // The rest are the small feathers of its body.
    let left = (budget - b.tris() as f32).max(0.12 * budget);
    plumage(r, &p, &mut b, &skin, &f, left);
    Ok(b.done(r.size as f32))
}

/// The body, neck and head, the feathered thighs, and the arm of each wing.
fn trunk(p: &Plan, b: &mut Body, tris: f32) -> (Skin, Field) {
    let mut m = pieces();
    path(&mut m, &p.trunk(), [0.02, 0.05], 0.03, false);
    let hd = |q: V3| p.on_head(q);
    let k = p.head;
    m.egg(hd([0., -0.300, 0.895]), mul([0.072, 0.096, 0.064], k), [-6., 0., 0.], 0.045, false);
    m.egg(hd([0., -0.358, 0.888]), mul([0.047, 0.058, 0.046], k), [6., 0., 0.], 0.045, false);
    // Its brow, over the eye.
    m.egg(hd([0.046, -0.345, 0.925]), mul([0.020, 0.040, 0.014], k), [0., 0., 12.], 0.022, true);
    // Thighs in their own feathers, down to where the leg is bare.
    let leg = |at: V3, r: f32, deep: f32| Node { at, r: [r, r, deep, deep], square: 2. };
    path(&mut m, &[leg([0.062, 0.055, 0.525], 0.062, 0.085), leg([0.094, -0.005, 0.440], 0.060, 0.082), leg([0.098, 0.010, 0.370], 0.047, 0.062), leg([0.094, 0.047, 0.300], 0.029, 0.036), leg([0.0905, 0.070, 0.258], 0.0165, 0.018)], [0.02, 0.006], 0.045, true);
    // Arm, forearm and hand, flat as a wing is under its feathers.
    let w = |q: V3, r: f32| Node { at: p.out(q), r: [r * 1.35, r * 1.35, r * 0.62, r * 0.55], square: 2. };
    path(&mut m, &[w([0.070, -0.150, 0.680], 0.050), w(lerp(SHOULDER, ELBOW, 0.5), 0.040), w(ELBOW, 0.031), w(lerp(ELBOW, WRIST, 0.5), 0.027), w(WRIST, 0.021), w(lerp(WRIST, HAND, 0.6), 0.015), w(HAND, 0.009)], [0.02, 0.008], 0.035, true);
    let eye = hd(EYE);
    let size = move |q: V3| {
        let d = len(sub([q[0].abs(), q[1], q[2]], eye));
        (0.030f32).min(0.0085 + 0.16 * (d - 0.02).max(0.)).min(if q[0].abs() > 0.2 { 0.020 } else { 1. }).min(if q[2] < 0.40 { 0.018 } else { 1. })
    };
    // The socket its eye sits in.
    m.pieces.push(crate::rig::human::field::Piece::new(Shape::Lump(crate::rig::grow::Form::Egg { at: add(eye, [0.006 * k, 0., 0.]), r: mul([0.013, 0.0175, 0.0165], k), turn: STRAIGHT }), What::Take(0.005), m.part));
    m.pieces.push(crate::rig::human::field::Piece::new(Shape::Lump(crate::rig::grow::Form::Egg { at: [-eye[0] - 0.006 * k, eye[1], eye[2]], r: mul([0.013, 0.0175, 0.0165], k), turn: STRAIGHT }), What::Take(0.005), m.part));
    let (s, up, f) = skin(m, [0., -0.1, 0.72], 0.0072, tris, &size);
    let held = s.at.iter().map(|q| hold(p, b, *q)).collect();
    let told = s.at.iter().zip(&up).map(|(q, n)| place(p, *q, *n, 0.5, if q[0].abs() > 0.150 && q[2] > 0.62 { kind::ARM } else { kind::SKIN })).collect();
    // Where feathers cover it the skin lies a little under them, so that none of it comes through as it bends.
    let mut bare = s.clone();
    bare.at.iter_mut().zip(&up).for_each(|(q, n)| {
        let a = [q[0].abs(), q[1], q[2]];
        let clear = ease((a[2] - 0.27) / 0.03) * ease((len(sub(a, p.on_head(EYE))) - 0.030 * k) / 0.02) * ease((len(sub(a, p.on_head([0., -0.385, 0.888]))) - 0.036 * k) / 0.02);
        let wing = ease((a[0] - 0.145) / 0.03) * ease((a[2] - 0.60) / 0.03);
        *q = sub(*q, mul(*n, 0.0060 * clear * (1. - wing)));
        if q[0].abs() < 1e-6 { q[0] = 0. }
    });
    b.put(bare, "Plumage", false, held, told, Some(up));
    (s, f)
}

const EYE: V3 = [0.0560, -0.350, 0.9040];

/// What a place on the body tells its paint: how far from the tail to the beak, how near the eye or the mask, how high up.
fn place(p: &Plan, q: V3, n: V3, own: f32, kind: f32) -> Told {
    let chain: Vec<V3> = p.trunk().iter().map(|n| n.at).chain([p.on_head([0., -0.40, 0.885])]).collect();
    [on_chain(&chain, [0., q[1], q[2]]) / (chain.len() - 1) as f32, 0.35, if q[2] < 0.50 && q[0].abs() > 0.03 { n[2].min(-0.5) } else { n[2] }, own, (len(sub([q[0].abs(), q[1], q[2]], p.on_head(EYE))) / 0.12).min(1.), kind]
}

/// Which bones hold a place of the body, a thigh or the wing's arm.
fn hold(p: &Plan, b: &Body, q: V3) -> Held {
    let side = if q[0] < 0. { "r" } else { "l" };
    let a = [q[0].abs(), q[1], q[2]];
    let id = |n: &str| b.id(&if n.ends_with('_') { format!("{n}{side}") } else { n.to_string() });
    // The trunk by its spine.
    let spine: Vec<V3> = [[0., 0.30, 0.45], [0., 0.100, 0.530], [0., 0., 0.568], [0., -0.110, 0.620], [0., -0.225, 0.705]].into_iter().chain([p.up([0., -0.268, 0.790]), p.up_all([0., -0.292, 0.862]), p.on_head([0., -0.33, 0.93])]).collect();
    let ids = [id("tail_01"), id("pelvis"), id("spine_01"), id("spine_02"), id("neck_01"), id("neck_02"), id("head")];
    let x = on_chain(&spine, [0., a[1], a[2]]);
    let mut w = held_on(&ids, (x - 0.5).max(0.), 0.5);
    let mix = |w: &mut Held, o: Held, k: f32| if k > 0.004 { w.iter_mut().for_each(|x| x.1 *= 1. - k); for (j, x) in o { match w.iter_mut().find(|y| y.0 == j) { Some(y) => y.1 += x * k, None => w.push((j, x * k)) } } };
    // A leg, from where it leaves the flank.
    let leg = [[0.072, 0.045, 0.520], [0.098, -0.050, 0.420], ANKLE, TOES];
    let y = on_chain(&leg, a);
    let near = { let i = (y as usize).min(2); len(sub(a, lerp(leg[i], leg[i + 1], y - i as f32))) };
    let k = ease((0.475 - a[2]) / 0.10) * ease((0.125 - near) / 0.05) * ease((a[0] - 0.018) / 0.035);
    mix(&mut w, held_on(&[id("thigh_"), id("calf_"), id("foot_")], y, 0.30), k);
    // The arm.
    let arm = [SHOULDER, p.out(ELBOW), p.out(WRIST), p.out(HAND)];
    let y = on_chain(&arm, a);
    let k = ease((a[0] - 0.098) / 0.075) * ease((a[2] - 0.60) / 0.05);
    mix(&mut w, held_on(&[id("wing_01_"), id("wing_02_"), id("wing_03_")], y, 0.28), k);
    w.sort_by(|a, b| b.1.total_cmp(&a.1));
    w.truncate(4);
    let all: f32 = w.iter().map(|x| x.1).sum();
    w.iter_mut().for_each(|x| x.1 /= all);
    w
}

fn way(deg: f32) -> V3 { let (s, c) = deg.to_radians().sin_cos(); [c, s, 0.] }

/// Every feather of the left wing, over and under.
fn wing(r: &LifeRecipe, p: &Plan, b: &mut Body, some: &dyn Fn(f32, usize) -> usize) {
    let fan = |b: &Body, n: &str, i: f32, step: f32, many: usize| -> Held {
        let x = (i / step).clamp(0., (many - 1) as f32);
        let k = (x as usize).min(many - 2);
        let t = x - k as f32;
        [(b.id(&format!("{n}_{:02}_l", k + 1)), 1. - t), (b.id(&format!("{n}_{:02}_l", k + 2)), t)].into_iter().filter(|x| x.1 > 0.01).collect()
    };
    let mut n = 0;
    let mut one = |b: &mut Body, q: Quill, held: Held, kind: f32, place: f32| {
        n += 1;
        let (s, told, up) = q.mesh(chance(r.seed, 900 + n), place, kind);
        let held = vec![held; s.at.len()];
        b.put(s, "Feather", true, held, told, Some(up));
    };
    let k = p.wings;
    for i in 0..PRIMARIES {
        let i = i as f32;
        let (at, deg, long) = p.primary(i);
        let t = i / (PRIMARIES - 1) as f32;
        let q = Quill { at, dir: way(deg), long, wide: mul2([0.017 + 0.016 * t, 0.050 + 0.004 * t], k), sweep: 0.10 - 0.05 * t, droop: 0.045, camber: 0.14, roll: 7., tip: 0.55 + 0.4 * t, bare: 0.07, notch: 0.45 * (1. - t * 1.6).max(0.), rows: some(8., 5), ..Default::default() };
        one(b, q, fan(b, "primary", i, 3., 4), kind::PRIMARY, t);
    }
    for i in 0..SECONDARIES {
        let i = i as f32;
        let (at, deg, long) = p.secondary(i);
        let t = i / (SECONDARIES - 1) as f32;
        let q = Quill { at, dir: way(deg), long, wide: mul2([0.030, 0.050], k), sweep: 0.04, droop: 0.05, camber: 0.16, roll: 7., tip: 1.25, rows: some(6., 4), ..Default::default() };
        one(b, q, fan(b, "secondary", i, 4., 3), kind::SECONDARY, t);
    }
    for i in 0..TERTIALS {
        let i = i as f32;
        let (at, deg, long) = p.tertial(i);
        let q = Quill { at: add(at, [0., 0., 0.004 * i]), dir: way(deg), long, wide: mul2([0.042, 0.050], k), sweep: 0.02, droop: 0.07, camber: 0.20, roll: 6., tip: 1., rows: some(5., 4), ..Default::default() };
        one(b, q, vec![(b.id("tertial_01_l"), 1.)], kind::TERTIAL, i / 3.);
    }
    // ---- those over their roots, in rows from the back to the leading edge; the last row lies on top
    let great = |b: &mut Body, one: &mut dyn FnMut(&mut Body, Quill, Held, f32, f32), under: bool| {
        let (z, over) = if under { (-0.011, [0., 0., -1.]) } else { (0.010, [0., 0., 1.]) };
        let side = if under { -1. } else { 1. };
        for (row, (share, ahead, wide)) in [(0.40f32, 0.004f32, 0.88f32), (0.235, -0.014, 0.80)].into_iter().enumerate() {
            let kind = if under { kind::UNDER } else if row == 0 { kind::GREAT } else { kind::MIDDLE };
            let up = z * (1. + 0.45 * row as f32);
            for i in 0..PRIMARIES {
                let (at, deg, long) = p.primary(i as f32);
                let t = i as f32 / (PRIMARIES - 1) as f32;
                let q = Quill { at: add(at, [0., ahead * 0.7, up * 0.8]), dir: way(deg + 3.), over, long: long * share * (0.78 + 0.30 * t), wide: mul2([0.026 * wide, 0.034 * wide], k), droop: 0.03, camber: 0.18, roll: 6. * side, tip: 1., rows: 4, two: false, ..Default::default() };
                one(b, q, fan(b, "primary", i as f32, 3., 4), kind, t);
            }
            for i in 0..SECONDARIES + 2 {
                let i = i as f32 * 0.8;
                let (at, deg, long) = p.secondary(i);
                let q = Quill { at: add(at, [0., ahead, up]), dir: way(deg), over, long: long * share * 1.08, wide: mul2([0.034 * wide, 0.036 * wide], k), droop: 0.04, camber: 0.18, roll: 6. * side, tip: 1.2, rows: 4, two: false, ..Default::default() };
                one(b, q, fan(b, "secondary", i, 4., 3), kind, i / 8.);
            }
            for i in 0..3 {
                let (at, deg, long) = p.tertial(i as f32 * 1.2);
                let q = Quill { at: add(at, [0., ahead, up * 1.5]), dir: way(deg), over, long: long * (share + 0.05), wide: mul2([0.038 * wide, 0.040 * wide], k), droop: 0.06, camber: 0.20, roll: 5. * side, tip: 1., rows: 4, two: false, ..Default::default() };
                one(b, q, vec![(b.id("tertial_01_l"), 1.)], kind, 1.);
            }
        }
    };
    great(b, &mut one, false);
    great(b, &mut one, true);
    // ---- the small ones: rows between the leading edge and the arm
    let (sh, el, wr, ha) = (SHOULDER, ELBOW, WRIST, HAND);
    let front = [[0.085, -0.185, 0.690], [0.21, -0.180, 0.702], [0.36, -0.192, 0.709], [wr[0], wr[1] - 0.026, wr[2]], [ha[0] - 0.02, ha[1] - 0.020, ha[2]]];
    let back = [[sh[0] + 0.03, sh[1] + 0.055, sh[2] + 0.012], lerp(sh, el, 0.62), lerp(el, wr, 0.28), lerp(el, wr, 0.86), [ha[0] - 0.005, ha[1] + 0.012, ha[2]]];
    for under in [false, true] {
        let (rows, over) = if under { (3, [0., 0., -1.]) } else { (some(5., 4), [0., 0., 1.]) };
        for row in 0..rows {
            // From the back on, so that each lies on the one behind it.
            let v = 1. - (row as f32 + 0.3) / rows as f32;
            let many = some(if under { 12. } else { 17. }, 9);
            for i in 0..many {
                let u = (i as f32 + 0.5 * (row % 2) as f32 + 0.25 * chance(r.seed, 4000 + (row * 64 + i) as u32)) / (many - 1) as f32;
                let (a, c) = (curve(&front, u), curve(&back, u));
                let on = lerp(a, c, v);
                let swell = (1. - (2. * v - 1.).powi(2)).max(0.) * 0.010 * (1.2 - u) + 0.010 + 0.004 * row as f32 * (1. - u * 0.6);
                let at = add(on, [0., 0., over[2] * swell]);
                let to = way(between(&[[0., 104.], [0.45, 90.], [0.78, 66.], [1., 24.]], u));
                let long = (0.085 - 0.020 * u) * (0.75 + 0.45 * v) * k;
                let held = if u < 0.33 { vec![(b.id("tertial_01_l"), 1.)] } else if u < 0.74 { fan(b, "secondary", (1. - (u - 0.33) / 0.41) * 8., 4., 3) } else { fan(b, "primary", (1. - (u - 0.74) / 0.26) * 9., 3., 4) };
                n += 1;
                let (at, tris, mut told, up) = small(p.out(at), to, over, long, long * 0.42, 0.010 * k, [chance(r.seed, 7000 + n), u, if under { kind::UNDER } else { kind::LEAST }]);
                told.iter_mut().for_each(|t| t[1] = t[1].abs());
                let held = vec![held; 9];
                b.put(Skin { at: at.to_vec(), tris: tris.to_vec() }, "Feather", true, held, told.to_vec(), Some(up.to_vec()));
            }
        }
    }
}

fn mul2(a: [f32; 2], k: f32) -> [f32; 2] { [a[0] * k, a[1] * k] }

/// Twelve feathers in a fan, the middle pair on top.
fn tail(r: &LifeRecipe, p: &Plan, b: &mut Body, some: &dyn Fn(f32, usize) -> usize) {
    let slope = unit([0., 0.93, -0.36]);
    let over = unit([0., 0.36, 0.93]);
    let (mid, fan) = (b.id("tail_01"), b.id("tail_fan_l"));
    for i in 0..6 {
        let t = (i as f32 + 0.35) / 5.35;
        let deg = 13. * t;
        let (s, c) = deg.to_radians().sin_cos();
        let dir = add(mul(slope, c), [s, 0., 0.]);
        let at = add(TAIL, add(mul(slope, 0.012), add([0.030 * t, 0., 0.], mul(over, 0.006 - 0.011 * t))));
        // The inner vane is the wide one, and slides under the next toward the middle.
        let q = Quill { at, dir, over, long: (0.440 - 0.045 * t * t) * p.tail, wide: [0.026, 0.040], sweep: -0.03 * t, droop: 0.03, camber: 0.14, roll: 5., tip: 1.5, bare: 0.08, rows: some(6., 4), ..Default::default() };
        let (s, told, up) = q.mesh(chance(r.seed, 1500 + i as u32), t, kind::TAIL);
        let held = vec![vec![(fan, t), (mid, 1. - t)]; s.at.len()];
        b.put(s, "Feather", true, held, told, Some(up));
    }
}

/// The beak in two halves with an edge between, its hook, the nostrils, the tongue, and the eyes.
fn beak(p: &Plan, b: &mut Body, some: &dyn Fn(f32, usize) -> usize) {
    let hd = |q: V3| p.on_head(q);
    let (n, sides) = (some(9., 6), some(12., 8));
    let long = 0.158 * p.beak;
    let hook = p.hook;
    let root = [0., -0.372, 0.892];
    // Where its cutting edge runs, how high and how wide it is over that, how deep under.
    let edge = |t: f32| -> V3 { [0., root[1] - long * t, root[2] - 0.004 - (0.011 + 0.045 * hook) * t.powf(3.0) * p.beak.sqrt()] };
    let high = |t: f32| (0.0385 * (1. - t.powf(2.2)).max(0.).powf(0.75) + 0.0025) * (1. + 0.35 * hook);
    let wide = |t: f32| 0.0275 * (1. - 0.86 * t.powf(0.85)).max(0.03);
    let half = |upper: bool| {
        let (mut s, mut told) = (Skin::default(), Vec::new());
        for i in 0..=n {
            let x = i as f32 / n as f32;
            // The lower half ends short of the hook.
            let t = if upper { x } else { x * (0.94 - 0.10 * hook) };
            let e = edge(if upper { t } else { t * 0.98 });
            let w = wide(t) * if upper { 1. } else { 0.90 };
            let h = if upper { high(t) } else { -0.52 * high((t * 1.02).min(1.)) };
            for k in 0..sides {
                let a = k as f32 / sides as f32 * 2. * PI;
                let (sn, cs) = a.sin_cos();
                // Over the edge a ridged arch, under it nearly flat.
                let (y, z) = if sn >= 0. { (cs * w * (1. - 0.25 * sn * sn), h * sn.powf(0.85)) } else { (cs * w * 0.97, h * 0.16 * -sn) };
                s.at.push(hd([y, e[1], e[2] + z + if upper { 0.0004 } else { -0.0004 }]));
                told.push([x, sn.max(0.), sn, 0.5, 0., if upper { 0. } else { 1. }]);
            }
        }
        let c = sides as u32;
        for i in 0..n as u32 {
            for k in 0..c {
                let (a, b2, d, e) = (i * c + k, i * c + (k + 1) % c, (i + 1) * c + (k + 1) % c, (i + 1) * c + k);
                if upper { s.tris.extend([[a, b2, d], [a, d, e]]) } else { s.tris.extend([[a, d, b2], [a, e, d]]) }
            }
        }
        let (r, t) = (s.at.len() as u32, s.at.len() as u32 + 1);
        let mean = |s: &Skin, from: u32| mul((0..c).fold([0.; 3], |a, k| add(a, s.at[(from + k) as usize])), 1. / c as f32);
        let (q0, q1) = (mean(&s, 0), add(mean(&s, n as u32 * c), [0., -0.002, -0.002]));
        s.at.extend([q0, q1]);
        told.extend([[0., 0., 0., 0.5, 0., if upper { 0. } else { 1. }], [1., 0.5, 0., 0.5, 0., if upper { 0. } else { 1. }]]);
        for k in 0..c {
            let (x, y) = (k, (k + 1) % c);
            let l = n as u32 * c;
            if upper { s.tris.extend([[r, y, x], [t, l + x, l + y]]) } else { s.tris.extend([[r, x, y], [t, l + y, l + x]]) }
        }
        (s, told)
    };
    for (upper, bone) in [(true, "head"), (false, "jaw")] {
        let (s, told) = half(upper);
        let held = vec![vec![(b.id(bone), 1.)]; s.at.len()];
        b.put(s, "Beak", false, held, told, None);
    }
    let tongue = |t: f32| hd([0., root[1] - 0.02 - 0.55 * long * t, root[2] - 0.0085 - 0.004 * t]);
    let (s, uv) = along(&[tongue(0.), tongue(0.5), tongue(1.)], &[[0., 0.010 * p.head], [0.7, 0.008 * p.head], [1., 0.002]], 0.22, 5, [0., 0., 1.], 6, [0.2, 0.3]);
    let m = s.at.len();
    b.put(s, "Beak", false, vec![vec![(b.id("jaw"), 1.)]; m], uv.iter().map(|[_, v]| [*v, 0.5, 0., 0.5, 0., 2.]).collect(), None);
    // Its eye, and a ring of bare skin for a lid.
    let at = hd(EYE);
    let k = p.head;
    let look = unit([1., -0.32, 0.06]);
    let [y, x, z] = axes(look, [0., 0., 1.]);
    let s = ball(sub(at, mul(look, 0.0045 * k)), [0.0178 * k; 3], [z, x, y], some(8., 6), some(14., 9));
    let c = sub(at, mul(look, 0.0045 * k));
    let told = s.at.iter().map(|q| [dot(unit(sub(*q, c)), look), 0., 0., 0.5, 0., 0.]).collect();
    let up = s.at.iter().map(|q| unit(sub(*q, c))).collect();
    let held = vec![vec![(b.id("head"), 1.)]; s.at.len()];
    b.put(s, "Eye", true, held, told, Some(up));
    let ring: Vec<V3> = (0..=16).map(|i| { let a = i as f32 / 16. * 2. * PI; add(c, add(mul(look, 0.0100 * k), add(mul(x, a.sin() * 0.0146 * k), mul(z, a.cos() * 0.0156 * k)))) }).collect();
    let mut s = Skin::default();
    let mut told = Vec::new();
    let turn = 5usize;
    for (i, q) in ring[..16].iter().enumerate() {
        let out = unit(sub(sub(*q, c), mul(look, dot(sub(*q, c), look))));
        for j in 0..turn {
            let a = j as f32 / turn as f32 * 2. * PI;
            s.at.push(add(*q, add(mul(out, a.cos() * 0.0036 * k), mul(look, a.sin() * 0.0022 * k))));
            told.push([0.5, 0.5, 0., i as f32 / 16., 0., 3.]);
        }
    }
    for i in 0..16u32 { for j in 0..5u32 { let q = |i: u32, j: u32| (i % 16) * 5 + j % 5; s.tris.extend([[q(i, j), q(i + 1, j), q(i + 1, j + 1)], [q(i, j), q(i + 1, j + 1), q(i, j + 1)]]) } }
    let held = vec![vec![(b.id("head"), 1.)]; s.at.len()];
    b.put(s, "Beak", true, held, told, None);
}

/// A bare leg with its scales, three toes ahead and one behind, pads under them, claws.
fn legs(_: &Plan, b: &mut Body, some: &dyn Fn(f32, usize) -> usize) {
    let sides = some(8., 6);
    let line = [add(ANKLE, [0., 0.004, 0.030]), ANKLE, lerp(ANKLE, TOES, 0.30), lerp(ANKLE, TOES, 0.75), add(TOES, [0., 0.002, 0.004])];
    let (s, uv) = along(&line, &[[0., 0.0145], [0.18, 0.0195], [0.38, 0.0120], [0.80, 0.0125], [1., 0.0180]], 1.15, some(9., 7), [0., -1., 0.], sides, [0.2, 0.2]);
    let ids = [b.id("calf_l"), b.id("foot_l"), b.id("ball_l")];
    let held = s.at.iter().map(|q| { let k = ease((ANKLE[2] - q[2] + 0.012) / 0.022); vec![(ids[1], k), (ids[0], 1. - k)].into_iter().filter(|x| x.1 > 0.01).collect() }).collect();
    b.put(s, "Leg", true, held, uv.iter().map(|[u, v]| [*v, *u, (u * 2. * PI).cos(), 0.5, 0., 1.]).collect(), None);
    for (i, (end, long, high)) in [([0.094, -0.158], 1.0f32, 1.0f32), ([0.036, -0.120], 0.85, 0.95), ([0.148, -0.112], 0.9, 0.9), ([0.078, 0.092], 0.8, 1.0)].into_iter().enumerate() {
        let from = [TOES[0], TOES[1], 0.0215];
        let to: V3 = [end[0], end[1], 0.0125];
        let r = 0.0118 * high;
        // Arched over each joint, so that it stands on its pads.
        let line: Vec<V3> = (0..=6).map(|k| { let t = k as f32 / 6.; let q = lerp(from, to, t); [q[0], q[1], q[2] + 0.004 * (t * PI).sin()] }).collect();
        let thick: Vec<[f32; 2]> = [[0., 1.25], [0.14, 1.0], [0.34, 1.10], [0.46, 0.86], [0.64, 1.02], [0.76, 0.80], [0.92, 0.95], [1., 0.62]].iter().map(|k| [k[0], k[1] * r]).collect();
        let (mut s, uv) = along(&line, &thick, 0.95, some(12., 8), [0., 0., 1.], sides, [0.3, 0.4]);
        s.at.iter_mut().for_each(|q| q[2] = q[2].max(0.0004));
        let n = s.at.len();
        b.put(s, "Leg", true, vec![vec![(ids[2], 1.)]; n], uv.iter().map(|[u, v]| [*v, *u, (u * 2. * PI).cos(), i as f32 / 4., 0., 2.]).collect(), None);
        let ahead = unit(sub(to, from));
        let (mut s, uv) = spike(add(to, [-ahead[0] * 0.006, -ahead[1] * 0.006, 0.002]), unit([ahead[0], ahead[1], 0.30]), [0., 0., -0.62], 0.052 * long, [0.0068, 0.0088], some(6., 4), 6);
        s.at.iter_mut().for_each(|q| q[2] = q[2].max(0.0004));
        let n = s.at.len();
        b.put(s, "Claw", true, vec![vec![(ids[2], 1.)]; n], uv.iter().map(|[u, v]| [*v, *u, 0., 0.5, 0., 0.]).collect(), None);
    }
}

/// Which way the feathers lie at a place: back along the neck and the trunk, down the thighs, round the eye.
fn lies(p: &Plan, q: V3) -> V3 {
    let nodes = p.trunk();
    let a = [q[0].abs(), q[1], q[2]];
    // Down the thigh, turning into the way of the flank over it.
    let thigh = ease((0.53 - a[2]) / 0.09) * ease((a[0] - 0.02) / 0.03);
    if thigh > 0.99 { return unit([0.02 * q[0].signum(), 0.10, -1.]) }
    let head = p.on_head([0., -0.30, 0.89]);
    if q[1] < head[1] + 0.04 && q[2] > head[2] - 0.05 { return unit([0.25 * q[0].signum(), 1., -0.10 - 2.0 * (head[1] - q[1]).max(0.) * 0.3]) }
    let chain: Vec<V3> = nodes.iter().map(|n| n.at).collect();
    let x = on_chain(&chain, [0., q[1], q[2]]);
    let i = (x as usize).min(chain.len() - 2);
    let (d, e) = (sub(chain[i], chain[i + 1]), sub(chain[i.saturating_sub(1)], chain[i.max(1)]));
    lerp(unit(add(lerp(unit(e), unit(d), 0.5 + 0.5 * (x - i as f32)), [0., 0., -0.12])), unit([0.02 * q[0].signum(), 0.30, -1.]), thigh)
}

/// The small feathers all over it.
fn plumage(r: &LifeRecipe, p: &Plan, b: &mut Body, skin: &Skin, f: &Field, tris: f32) {
    let eye = p.on_head(EYE);
    let root = p.on_head([0., -0.385, 0.888]);
    // How long one is at a place: tiny on the face, long on the breast and between the shoulders.
    let long = |q: V3| -> f32 {
        let a = [q[0].abs(), q[1], q[2]];
        if a[0] > 0.175 && a[2] > 0.62 { return f32::INFINITY }
        if len(sub(a, eye)) < 0.0265 * p.head || len(sub(a, root)) < 0.030 * p.head { return f32::INFINITY }
        if a[2] < 0.262 { return f32::INFINITY }
        let head = ease((q[2] - 0.74 - 0.20 * (p.neck - 1.)) / 0.14);
        let face = ease((0.10 * p.head - len(sub(a, eye))) / 0.09);
        let leg = ease((0.50 - a[2]) / 0.12);
        let top = ease((q[2] - 0.60) / 0.08) * ease((0.10 - q[1]) / 0.1) * (1. - head);
        (0.074 + 0.022 * top) * (1. - 0.64 * head) * (1. - 0.30 * face) * (1. - 0.45 * leg)
    };
    let half: Vec<[u32; 3]> = skin.tris[..skin.tris.len() / 2].to_vec();
    // So many as are left: they stand closer or further apart for it.
    let area: f32 = half.iter().map(|t| { let [a, c, d] = t.map(|v| skin.at[v as usize]); let g = long(mul(add(a, add(c, d)), 1. / 3.)); if g.is_finite() { 0.5 * len(cross(sub(c, a), sub(d, a))) / (g * g) } else { 0. } }).sum();
    let want = (tris / 18.).max(80.);
    let gap = (area / want * 0.74).sqrt().clamp(0.20, 0.52);
    let spots = strewn(&skin.at, &half, &|q| long(q) * gap, r.seed);
    let (mut s, mut told, mut out, mut held) = (Skin::default(), Vec::new(), Vec::new(), Vec::new());
    for (i, (q, _)) in spots.into_iter().enumerate() {
        let n = unit(f.slope(q, 0.004));
        let mut l = long(q) * (0.92 + 0.22 * chance(r.seed, 20_000 + i as u32));
        let d = lies(p, q);
        // In a hollow, as where a thigh leaves the flank, a long one would stand off or buckle: shorter ones lie there.
        let hollow = |l: f32| { let on = f.onto(add(q, mul(d, l)), 0.003, 0.03); -dot(sub(unit(f.slope(on, 0.004)), n), d) };
        if hollow(l) > 0.18 { l *= 0.60 }
        if hollow(l) > 0.40 { continue }
        // Wider where they stand far apart, so that nothing shows between them.
        let wide = l * (0.40f32).max(0.98 * gap);
        let sway = 0.16 * (chance(r.seed, 30_000 + i as u32) - 0.5);
        let d = add(d, mul(cross(n, d), sway));
        let on = place(p, q, n, chance(r.seed, 40_000 + i as u32), kind::BODY);
        let (mut at, tris, mut t, u) = small(q, d, n, l, wide, 0.060 * l + 0.0025, [on[3], on[4], kind::BODY]);
        // Bent over the body it lies on, however round that is.
        for (k, v) in at.iter_mut().enumerate() {
            let lift = [0.0, 0.0015, 0.0045, 0.0015, 0.0035, 0.0075, 0.0035, 0.0068, 0.0068][k] * (l / 0.075) - if k == 0 { 0.004 } else { 0. };
            let on = f.onto(*v, 0.003, 0.03);
            *v = add(on, mul(unit(f.slope(on, 0.004)), lift));
        }
        // How far from the eye one is says something on the head alone; elsewhere its place holds a number of its own.
        let last = if on[0] > 0.74 { on[4] } else { on[3] };
        t.iter_mut().for_each(|t| *t = [on[0], t[0], on[2], 0.5 + 0.5 * t[1], last, kind::BODY]);
        let first = s.at.len() as u32;
        held.extend(at.iter().map(|v| hold(p, b, *v)));
        s.at.extend(at);
        s.tris.extend(tris.map(|t| t.map(|v| v + first)));
        told.extend(t);
        out.extend(u);
    }
    b.put(s, "Plumage", true, held, told, Some(out));
}
