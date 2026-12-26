//! A bird, its wings spread as a figure's arms are at rest: a body of melted shapes under feathers
//! that lie over one another, flight feathers that fan on bones of their own, a horny beak that
//! opens, scaled feet with claws. In heights of its own as it stands, its feet on z = 0.

use super::breed::Breed;
use super::feather::{lap, small, strewn, Quill};
use super::flesh::*;
use super::lie;
use super::{BoneAt, LifeRecipe};
use crate::rig::human::body::Make;
use crate::rig::human::field::{Node, Path, Shape, What};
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
    /// The painted feathers of its body, and those that stand on it one by one.
    pub const BODY: f32 = 9.;
    pub const LAP: f32 = 11.;
    pub const THIGH: f32 = 12.;
    /// The bare arm under all of those.
    pub const ARM: f32 = 10.;
}

/// How many rows the number of a row is a share of, for its paint.
pub const ROWS: f32 = 64.;

pub struct Plan {
    of: &'static Breed,
    neck: f32,
    head: f32,
    beak: f32,
    hook: f32,
    pub wings: f32,
    tail: f32,
    bulk: f32,
    /// How far its floor lies over a crow's, as its legs are shorter.
    low: f32,
    /// How much further out than a crow's its shoulders and its hips are, as it is rounder.
    girth: f32,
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
        let of = super::breed::of(&r.kind);
        let bulk = r.get("bulk");
        let low = (of.low + (1. - r.get("legs")) * 0.16).clamp(-0.12, 0.17);
        Plan { of, neck: (of.neck * r.get("neck")).max(0.55), head: of.head * r.get("head"), beak: of.beak[0] * r.get("beak"), hook: r.get("hook"), wings: of.wings * r.get("wings"), tail: of.tail * r.get("tail"), bulk, low, girth: (of.chest * bulk - 1.) * 0.13 }
    }

    /// How many metres one of its own lengths is when it stands one high.
    fn unit(&self) -> f32 { 0.96 / (self.on_head([0., -0.300, 0.959])[2] - self.low) }

    fn hip(&self, p: V3) -> V3 { [p[0] + 0.5 * self.girth, p[1], p[2]] }

    fn ankle(&self) -> V3 { self.hip(ANKLE) }

    fn toes(&self) -> V3 { self.hip([TOES[0], TOES[1], TOES[2] + self.low]) }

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
    fn out(&self, p: V3) -> V3 { add(add(SHOULDER, [self.girth, 0., 0.]), mul(sub(p, SHOULDER), self.wings)) }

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
            put(&format!("thigh_{s}"), "pelvis", m(self.hip([0.072, 0.045, 0.520])));
            put(&format!("calf_{s}"), &format!("thigh_{s}"), m(self.hip([0.098, -0.050, 0.420])));
            put(&format!("foot_{s}"), &format!("calf_{s}"), m(self.ankle()));
            put(&format!("ball_{s}"), &format!("foot_{s}"), m(self.toes()));
            put(&format!("wing_01_{s}"), "spine_02", m(self.out(SHOULDER)));
            put(&format!("wing_02_{s}"), &format!("wing_01_{s}"), m(self.out(ELBOW)));
            put(&format!("wing_03_{s}"), &format!("wing_02_{s}"), m(self.out(WRIST)));
            // Fans of flight feathers, the outermost first.
            for i in 0..4 { put(&format!("primary_{:02}_{s}", i + 1), &format!("wing_03_{s}"), m(self.primary(i as f32 * 3.).0)) }
            for i in 0..3 { put(&format!("secondary_{:02}_{s}", i + 1), &format!("wing_02_{s}"), m(self.secondary(i as f32 * 4.).0)) }
            for i in 0..3 { put(&format!("tertial_{:02}_{s}", i + 1), &format!("wing_01_{s}"), m(self.tertial(i as f32 * 1.5).0)) }
        }
        let k = self.unit();
        out.iter_mut().skip(1).for_each(|b| b.2 = mul(sub(b.2, [0., 0., self.low]), k));
        out
    }

    /// Where the `i`th primary is rooted, from the outermost at 0, which way it points (degrees back from straight out) and how long it is.
    fn primary(&self, i: f32) -> (V3, f32, f32) {
        let t = i / (PRIMARIES - 1) as f32;
        let at = lerp(HAND, [WRIST[0] + 0.012, WRIST[1] + 0.012, WRIST[2]], t.powf(0.85));
        let way = between(&[[0., 9.], [0.33, 26.], [0.66, 46.], [1., 67.]], t);
        let long = between(&[[0., 0.52], [0.12, 0.60], [0.30, 0.635], [0.55, 0.55], [1., 0.415]], t);
        (self.out(add(at, [0., 0.012, 0.])), way, long * self.wings * self.of.hand)
    }

    fn secondary(&self, i: f32) -> (V3, f32, f32) {
        let t = i / (SECONDARIES - 1) as f32;
        let at = lerp(WRIST, ELBOW, 0.05 + 0.90 * t);
        (self.out(add(at, [0., 0.014, 0.])), 73. + 24. * t, (0.405 - 0.030 * t) * self.wings * self.of.broad)
    }

    fn tertial(&self, i: f32) -> (V3, f32, f32) {
        let t = i / (TERTIALS - 1) as f32;
        let at = lerp(ELBOW, SHOULDER, 0.06 + 0.62 * t);
        (self.out(add(at, [0., 0.016, 0.004])), 99. + 9. * t, (0.365 - 0.10 * t) * self.wings * self.of.broad)
    }

    /// The line of its trunk from the tail on, with how wide, how high over and how deep under it is.
    fn trunk(&self) -> Vec<Node> {
        let (b, c, t) = (self.bulk, self.of.chest, self.of.throat);
        let n = |y: f32, z: f32, w: f32, o: f32, u: f32, k: f32| Node { at: self.up([0., y, z]), r: [w * b * k, w * b * k, o * (b * k).sqrt(), u * b * k], square: 2. };
        vec![n(0.335, 0.440, 0.046, 0.030, 0.034, 1.), n(0.250, 0.474, 0.078, 0.052, 0.062, 1.), n(0.140, 0.515, 0.118, 0.086, 0.112, c.sqrt()), n(0.020, 0.558, 0.146, 0.110, 0.158, c), n(-0.090, 0.606, 0.155, 0.116, 0.172, c), n(-0.180, 0.662, 0.138, 0.104, 0.150, 0.6 * c + 0.4 * t), n(-0.238, 0.735, 0.110, 0.094, 0.114, t), n(-0.268, 0.805, 0.088, 0.082, 0.090, t), n(-0.285, 0.865, 0.074, 0.072, 0.074, 0.5 + 0.5 * t)]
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
    // As counted before most of its coat was painted on.
    let budget = r.tris as f32 * (32. / 22.);
    let fine = (budget / 32_000.).sqrt().clamp(0.6, 1.8);
    let some = |n: f32, least: usize| ((n * fine).round() as usize).max(least);
    trunk(r, &p, &mut b, 0.20 * budget);
    limbs(&p, &mut b, 0.09 * budget);
    wing(r, &p, &mut b, &some);
    tail(r, &p, &mut b, &some);
    beak(&p, &mut b, &some);
    legs(&p, &mut b, &some);
    b.lower(p.low);
    Ok(b.done(r.size as f32 * p.unit()))
}

/// The body, neck and head, in feathers that are painted on it, and those that stand on it where they lie over a wing, a thigh or the tail.
fn trunk(r: &LifeRecipe, p: &Plan, b: &mut Body, tris: f32) {
    let mut m = pieces();
    path(&mut m, &p.trunk(), [0.02, 0.05], 0.03, false);
    let hd = |q: V3| p.on_head(q);
    let k = p.head;
    m.egg(hd([0., -0.300, 0.895]), mul([0.072, 0.096, 0.064], k), [-6., 0., 0.], 0.045 + 0.09 * (p.of.throat - 1.).max(0.), false);
    m.egg(hd([0., -0.358, 0.888]), mul([0.047, 0.058, 0.046], k), [6., 0., 0.], 0.045, false);
    // Where its thighs come out of its flanks.
    let k2 = p.of.thigh;
    m.egg(p.hip([0.066, 0.022, 0.500]), [0.052 * k2, 0.088 * k2, 0.074], [0.; 3], 0.05, true);
    // Its brow, over the eye.
    let w = p.of.brow;
    m.egg(hd([0.046 + 0.010 * w, -0.345 - 0.008 * w, 0.925 - 0.0015 * w]), mul([0.020, 0.040 + 0.004 * w, 0.014 - 0.004 * w], k), [8. * w as f64, 0., 12. + 6. * w as f64], 0.022 - 0.012 * w, true);
    let eye = hd(EYE);
    let size = move |q: V3| {
        let d = len(sub([q[0].abs(), q[1], q[2]], eye));
        (0.030f32).min(0.0075 + 0.16 * (d - 0.02).max(0.))
    };
    // The socket its eye sits in.
    let e = k * p.of.eye;
    for s in [1., -1.] { m.pieces.push(crate::rig::human::field::Piece::new(Shape::Lump(crate::rig::grow::Form::Egg { at: [s * (eye[0] + 0.006 * k), eye[1], eye[2]], r: mul([0.013, 0.0175, 0.0165], e), turn: STRAIGHT }), What::Take(0.005), m.part)) }
    let (s, up, f) = skin(m, [0., -0.1, 0.62], 0.0072, tris * 0.72, &size);
    // How its feathers lie, on its left half.
    let half: Vec<[u32; 3]> = s.tris[..s.tris.len() / 2].to_vec();
    let line: Vec<V3> = p.trunk().iter().map(|n| n.at).chain([hd([0., -0.36, 0.885])]).collect();
    let root = hd([0., -0.385, 0.888]);
    let end = line[0];
    let left = half.iter().flatten().max().map_or(0, |v| *v as usize + 1);
    let least = s.at[..left].iter().map(|q| len(sub(*q, root))).fold(f32::MAX, f32::min) + 0.010 * k;
    let l = lie::over(&s.at[..left], &half, &|q| if len(sub(q, root)) < least { Some(1.) } else if q[1] > end[1] - 0.006 { Some(0.) } else { None }, &|q| (q[0].abs() < 1e-5).then(|| {
        let i = (on_chain(&line, q) as usize).min(line.len() - 2);
        let (d, o) = (sub(line[i + 1], line[i]), sub(q, line[i]));
        // Ahead along the line is toward -y: over it is on its right.
        if d[1] * o[2] - d[2] * o[1] < 0. { 0. } else { 1. }
    }));
    let rows = p.of.many * l.long * 0.86;
    let mine: std::collections::HashMap<[u32; 3], usize> = s.at[..left].iter().enumerate().map(|(i, q)| ([q[0].abs(), q[1], q[2]].map(f32::to_bits), i)).collect();
    let of = |q: &V3| mine.get(&[q[0].abs(), q[1], q[2]].map(f32::to_bits)).copied().unwrap_or(0);
    let held = s.at.iter().map(|q| hold(p, b, *q)).collect();
    let told = s.at.iter().zip(&up).map(|(q, n)| { let (i, t) = (of(q), place(p, *q, *n)); [t[0], l.round[i], n[2], ((1. - l.along[i]) * rows / ROWS).min(1.), t[4], kind::BODY] }).collect();
    // ---- one by one, where they lie over something: between the shoulders and beside the breast over the wing, over the thigh, over and under the tail
    let share = |t: u32, x: &[f32]| -> V3 { let [a, b, c] = half[t as usize].map(|v| v as usize); let g = cross(sub(s.at[b], s.at[a]), sub(s.at[c], s.at[a])); let k = dot(g, g).max(1e-12); mul(add(mul(cross(g, sub(s.at[c], s.at[b])), x[a]), add(mul(cross(g, sub(s.at[a], s.at[c])), x[b]), mul(cross(g, sub(s.at[b], s.at[a])), x[c]))), 1. / k) };
    let near: Vec<(V3, f32)> = s.at[..left].iter().zip(&l.round).map(|(q, r)| (*q, *r)).collect();
    let round = |q: V3| near.iter().min_by(|a, b| len(sub(a.0, q)).total_cmp(&len(sub(b.0, q)))).map_or(0., |x| x.1);
    let wide = 0.030 * p.of.chest;
    let long = |q: V3| -> f32 {
        let (y, v) = (q[1], round(q));
        if y > 0.235 { return 0.090 }
        if q[2] < 0.75 && (-0.205..0.03).contains(&y) && (0.15..0.37).contains(&v) { return 0.100 }
        if q[2] > 0.535 && (-0.030..0.100).contains(&y) && (0.45..0.80).contains(&v) { return 0.085 }
        f32::INFINITY
    };
    let (mut o, mut tell, mut way, mut hang) = (Skin::default(), Vec::new(), Vec::new(), Vec::new());
    for (i, (q, t)) in strewn(&s.at, &half, &|q| if long(q).is_finite() { wide } else { f32::INFINITY }, r.seed).into_iter().enumerate() {
        let i = i as u32;
        let to = mul(share(t[0] as u32, &l.along), -1.);
        let own = chance(r.seed, 40_000 + i);
        let long = long(q) * (0.90 + 0.20 * own);
        let over = if q[1] > 0.235 { 0.006 } else if q[2] > 0.60 { 0.013 } else { 0.008 };
        let (at, tris, mut told, up) = lap(&f, q, to, long, wide * 0.92, over, own);
        // Coloured as the body is under each point of it.
        told.iter_mut().zip(&at).for_each(|(t, v)| *t = [place(p, *v, *v)[0], 0.5 + 0.5 * t[1], (if q[2] > 0.60 && q[1] < 0.1 { 0.9 } else { ((0.48 - round(*v)) * 1.8).clamp(-1., 1.) }), t[0], own, kind::LAP]);
        let first = o.at.len() as u32;
        hang.extend(at.iter().map(|v| hold(p, b, *v)));
        o.at.extend(at);
        o.tris.extend(tris.into_iter().map(|t| t.map(|v| v + first)));
        tell.extend(told);
        way.extend(up);
    }
    b.put(s, "Plumage", false, held, told, Some(up));
    b.put(o, "Plumage", true, hang, tell, Some(way));
}

/// The thighs in their own feathers, and the arm of each wing under its.
fn limbs(p: &Plan, b: &mut Body, tris: f32) {
    let k = p.of.thigh;
    let leg = |at: V3, r: f32, deep: f32| Node { at: p.hip(at), r: [r, r, deep, deep], square: 2. };
    let nodes = [leg([0.058, 0.045, 0.515], 0.046 * k, 0.066 * k), leg([0.086, -0.004, 0.440], 0.050 * k, 0.068 * k), leg([0.098, 0.010, 0.370], 0.045 * k, 0.060 * k), leg([0.094, 0.047, 0.300], 0.029 * k, 0.036 * k), leg([0.0905, 0.070, 0.258], 0.0165 * p.of.leg.max(0.8), 0.018 * p.of.leg.max(0.8))];
    let mut m = pieces();
    m.egg(p.hip([0.076, 0.016, 0.462]), [0.056 * k, 0.074 * k, 0.082], [-12., 0., 0.], 0.03, false);
    path(&mut m, &nodes[1..], [0.02, 0.006], 0.05, false);
    let (s, up, _) = aside(m, p.hip([0.09, 0., 0.42]), 0.0068, tris * 0.36, &|q| if q[2] < 0.33 { 0.012 } else { 0.024 });
    let line: Vec<V3> = nodes.iter().map(|n| n.at).collect();
    let ids = [b.id("thigh_l"), b.id("calf_l"), b.id("foot_l")];
    // Its knee is within: what lies round that goes over from the one bone to the other bit by bit.
    let held = s.at.iter().map(|q| {
        let (knee, heel) = (((0.520 - q[2]) / 0.235).clamp(0., 1.), ease((0.276 - q[2]) / 0.030));
        [(ids[0], 1. - knee), (ids[1], knee * (1. - 0.5 * heel)), (ids[2], knee * 0.5 * heel)].into_iter().filter(|x| x.1 > 0.004).collect()
    }).collect();
    let far: Vec<f32> = line.windows(2).scan(0., |a, w| { *a += len(sub(w[1], w[0])); Some(*a) }).collect();
    let told = s.at.iter().zip(&up).map(|(q, n)| {
        let x = on_chain(&line, *q);
        let i = (x as usize).min(line.len() - 2);
        let on = lerp(line[i], line[i + 1], x - i as f32);
        let o = sub(*q, on);
        // From its fore edge to its hind one, alike within and without.
        let round = o[0].abs().atan2(-o[1]) / PI;
        let down = (if i > 0 { far[i - 1] } else { 0. }) + (x - i as f32) * len(sub(line[i + 1], line[i]));
        [0.34, round, n[2].min(-0.5), down / 0.0125 / ROWS, 1., kind::THIGH]
    }).collect();
    b.put(s, "Plumage", true, held, told, Some(up));
    // Arm, forearm and hand, flat as a wing is under its feathers: a tube, so thin that a melted skin would tear.
    let line = [[0.050, -0.140, 0.672], lerp(SHOULDER, ELBOW, 0.5), ELBOW, lerp(ELBOW, WRIST, 0.5), WRIST, lerp(WRIST, HAND, 0.6), HAND].map(|q| p.out(q));
    let thick: Vec<[f32; 2]> = [0.026, 0.028, 0.028, 0.027, 0.021, 0.015, 0.009].iter().enumerate().map(|(i, r)| [i as f32 / 6., r * 1.35]).collect();
    let (s, round) = along(&line, &thick, 0.44, ((tris / 150.) as usize).clamp(9, 26), [0., 0., 1.], ((tris / 300.) as usize).clamp(6, 12), [0.3, 0.8]);
    let arm = [SHOULDER, ELBOW, WRIST, HAND].map(|q| p.out(q));
    let ids = [b.id("wing_01_l"), b.id("wing_02_l"), b.id("wing_03_l")];
    let held = s.at.iter().map(|q| held_on(&ids, on_chain(&arm, *q), 0.28)).collect();
    let told = round.iter().map(|[u, _]| [0.6, 0.35, (u * 2. * PI).cos(), 0., 1., kind::ARM]).collect();
    b.put(s, "Plumage", true, held, told, None);
}

const EYE: V3 = [0.0560, -0.350, 0.9040];

/// What a place on the body tells its paint: how far from the tail to the beak, which way it faces, how near the eye.
fn place(p: &Plan, q: V3, n: V3) -> Told {
    let chain: Vec<V3> = p.trunk().iter().map(|n| n.at).chain([p.on_head([0., -0.40, 0.885])]).collect();
    [on_chain(&chain, [0., q[1], q[2]]) / (chain.len() - 1) as f32, 0., n[2], 0., (len(sub([q[0].abs(), q[1], q[2]], p.on_head(EYE))) / (0.12 * p.head)).min(1.), 0.]
}

/// Which bones hold a place of the trunk: those of its spine.
fn hold(p: &Plan, b: &Body, q: V3) -> Held {
    let spine: Vec<V3> = [[0., 0.30, 0.45], [0., 0.100, 0.530], [0., 0., 0.568], [0., -0.110, 0.620], [0., -0.225, 0.705]].into_iter().chain([p.up([0., -0.268, 0.790]), p.up_all([0., -0.292, 0.862]), p.on_head([0., -0.33, 0.93])]).collect();
    let ids = ["tail_01", "pelvis", "spine_01", "spine_02", "neck_01", "neck_02", "head"].map(|n| b.id(n));
    held_on(&ids, (on_chain(&spine, [0., q[1], q[2]]) - 0.5).max(0.), 0.5)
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
        one(b, q, fan(b, "tertial", i, 1.5, 3), kind::TERTIAL, i / 3.);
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
                one(b, q, fan(b, "tertial", i as f32 * 1.2, 1.5, 3), kind, 1.);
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
                let swell = (1. - (2. * v - 1.).powi(2)).max(0.) * 0.007 * (1.2 - u) + (0.010 + 0.0020 * row as f32 * (1. - u * 0.6)) * (0.35 + 0.65 * ease(v / 0.4));
                let at = add(on, [0., 0., over[2] * swell]);
                let to = way(between(&[[0., 104.], [0.45, 90.], [0.78, 66.], [1., 24.]], u));
                let long = (0.085 - 0.020 * u) * (0.75 + 0.45 * v) * k;
                let held = if u < 0.33 { fan(b, "tertial", (1. - u / 0.33) * 3., 1.5, 3) } else if u < 0.74 { fan(b, "secondary", (1. - (u - 0.33) / 0.41) * 8., 4., 3) } else { fan(b, "primary", (1. - (u - 0.74) / 0.26) * 9., 3., 4) };
                n += 1;
                let (at, tris, mut told, up) = small(p.out(at), to, over, long, long * 0.44, 0.0045 * k, [chance(r.seed, 7000 + n), u, if under { kind::UNDER } else { kind::LEAST }]);
                told.iter_mut().for_each(|t| t[1] = t[1].abs());
                let held = vec![held; 10];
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
        let at = add(TAIL, add(mul(slope, 0.012), add([0.030 * t, 0., 0.], mul(over, 0.006 - 0.026 * t * t))));
        // The inner vane is the wide one, and slides under the next toward the middle.
        let q = Quill { at, dir, over, long: 0.440 * (1. - p.of.steps * t.powf(0.8)) * p.tail, wide: mul2([0.026, 0.040], p.of.vane), sweep: -0.03 * t, droop: 0.03, camber: 0.18, roll: 5. - 16. * t, tip: 1.5, bare: 0.08, rows: some(6., 4), ..Default::default() };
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
    let high = |t: f32| (0.0385 * (1. - t.powf(2.2)).max(0.).powf(0.75) + 0.0025) * (1. + 0.35 * hook) * p.of.beak[1];
    let wide = |t: f32| 0.0275 * p.of.beak[2] * (1. - 0.86 * t.powf(0.85)).max(0.03);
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
                // Where it is from its nostril, that stands out just before the feathers.
                let from = [(e[1] - (root[1] - 0.052)) / 0.04, (z - 0.50 * high(0.25)) / 0.04].map(|x| (0.5 + x).clamp(0., 1.));
                told.push([((x * long - 0.036) / (long - 0.036)).max(0.), sn.max(0.), sn, from[0], from[1], if upper { 0. } else { 1. }]);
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
    let k = p.head * p.of.eye;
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
fn legs(p: &Plan, b: &mut Body, some: &dyn Fn(f32, usize) -> usize) {
    let sides = some(8., 6);
    let (ankle, foot, floor, stout) = (p.ankle(), p.toes(), p.low, p.of.leg);
    let line = [add(ankle, [0., 0.004, 0.030]), ankle, lerp(ankle, foot, 0.30), lerp(ankle, foot, 0.75), add(foot, [0., 0.002, 0.004])];
    let (s, uv) = along(&line, &[[0., 0.0145], [0.18, 0.0195], [0.38, 0.0120], [0.80, 0.0125], [1., 0.0180]].map(|k| [k[0], k[1] * stout]), 1.15, some(9., 7), [0., -1., 0.], sides, [0.2, 0.2]);
    let ids = [b.id("calf_l"), b.id("foot_l"), b.id("ball_l")];
    let held = s.at.iter().map(|q| { let k = ease((ankle[2] - q[2] + 0.012) / 0.022); vec![(ids[1], k), (ids[0], 1. - k)].into_iter().filter(|x| x.1 > 0.01).collect() }).collect();
    b.put(s, "Leg", true, held, uv.iter().map(|[u, v]| [*v, *u, (u * 2. * PI).cos(), 0.5, 0., 1.]).collect(), None);
    let outer = if p.of.yoke { [0.052, 0.098] } else { [0.060, -0.114] };
    let mut lines: Vec<Vec<V3>> = Vec::new();
    for (i, (end, long, high)) in [([0.006, -0.160], 1.0f32, 1.0f32), ([-0.052, -0.122], 0.85, 0.95), (outer, 0.9, 0.9), ([if p.of.yoke { -0.028 } else { -0.010 }, 0.090], 0.8, 1.0)].into_iter().enumerate() {
        let r = 0.0118 * high * stout.sqrt();
        let from = [foot[0], foot[1], floor + r * 1.8];
        let to: V3 = [foot[0] + end[0] * p.of.toe, foot[1] + end[1] * p.of.toe, floor + r * 1.06];
        // Arched over each joint, so that it stands on its pads.
        let line: Vec<V3> = (0..=6).map(|k| { let t = k as f32 / 6.; let q = lerp(from, to, t); [q[0], q[1], q[2] + 0.004 * (t * PI).sin()] }).collect();
        let thick: Vec<[f32; 2]> = [[0., 1.25], [0.14, 1.0], [0.34, 1.10], [0.46, 0.86], [0.64, 1.02], [0.76, 0.80], [0.92, 0.95], [1., 0.62]].iter().map(|k| [k[0], k[1] * r]).collect();
        let (mut s, uv) = along(&line, &thick, 0.95, some(12., 8), [0., 0., 1.], sides, [0.3, 0.4]);
        s.at.iter_mut().for_each(|q| q[2] = q[2].max(floor + 0.0004));
        let n = s.at.len();
        b.put(s, "Leg", true, vec![vec![(ids[2], 1.)]; n], uv.iter().map(|[u, v]| [*v, *u, (u * 2. * PI).cos(), i as f32 / 4., 0., 2.]).collect(), None);
        let ahead = unit(sub(to, from));
        let (mut s, uv) = spike(add(to, [-ahead[0] * 0.006, -ahead[1] * 0.006, 0.002]), unit([ahead[0], ahead[1], 0.30]), [0., 0., -0.62], 0.052 * long * p.of.claw, mul2([0.0068, 0.0088], p.of.claw.sqrt()), some(6., 4), 6);
        s.at.iter_mut().for_each(|q| q[2] = q[2].max(floor + 0.0004));
        let n = s.at.len();
        b.put(s, "Claw", true, vec![vec![(ids[2], 1.)]; n], uv.iter().map(|[u, v]| [*v, *u, 0., 0.5, 0., 0.]).collect(), None);
        lines.push(line);
    }
    if !p.of.web { return }
    // Skin between the toes ahead, thin and closed, its fore edge drawn in.
    for (a, c) in [(0, 1), (2, 0)] {
        let (n, m) = (6u32, 4u32);
        let mut s = Skin::default();
        for side in [1f32, -1.] { for i in 0..=n { for j in 0..=m {
            let (t, w) = (i as f32 / n as f32, j as f32 / m as f32);
            let t = 0.10 + t * 0.86 * (1. - 0.75 * w * (1. - w));
            let q = lerp(curve(&lines[a], t), curve(&lines[c], t), w);
            s.at.push([q[0], q[1], (q[2] - 0.004 * (w * PI).sin() + side * 0.0016).max(floor + 0.0003 + if side > 0. { 0.0016 } else { 0. })]);
        } } }
        let k = m + 1;
        let one = (n + 1) * k;
        for i in 0..n { for j in 0..m {
            let (a, b2, c, d) = (i * k + j, i * k + j + 1, (i + 1) * k + j + 1, (i + 1) * k + j);
            s.tris.extend([[a, b2, c], [a, c, d], [one + a, one + c, one + b2], [one + a, one + d, one + c]]);
        } }
        let ring: Vec<u32> = (0..m).chain((0..n).map(|i| i * k + m)).chain((0..m).map(|j| n * k + m - j)).chain((0..n).map(|i| (n - i) * k)).collect();
        for (i, x) in ring.iter().enumerate() { let y = ring[(i + 1) % ring.len()]; s.tris.extend([[*x, one + x, one + y], [*x, one + y, y]]) }
        // Whichever way the two toes lie, its upper side looks up.
        let [x, y, z] = s.tris[0].map(|v| s.at[v as usize]);
        if cross(sub(y, x), sub(z, x))[2] < 0. { s.tris.iter_mut().for_each(|t| t.swap(1, 2)) }
        let n = s.at.len();
        b.put(s, "Leg", true, vec![vec![(ids[2], 1.)]; n], vec![[0.5, 0.5, 0., 0.5, 0., 3.]; n], None);
    }
}
