//! A spider, on eight legs or on six: a head and breast in one shell, a soft hind body on a thin
//! waist, jaws with fangs, feelers, eight eyes, and legs of stiff pieces that turn on each other as
//! an armoured thing's do. All in lengths of its own, about as long as its body, its feet on z = 0.

use super::flesh::*;
use super::{BoneAt, LifeRecipe};
use crate::rig::human::skin::Skin;
use crate::rig::human::Human;
use relay_mesh::math::{add, cross, len, lerp, mul, sub, unit, V3};
use std::f32::consts::{PI, TAU};

/// What the numbers of a point are, for `paint::spider`.
pub mod told {
    /// 0 to 1 along what it is of; how far round it, 0 over it; which way it faces up, -1 to 1; a number of its own.
    pub const ALONG: usize = 0;
    pub const ROUND: usize = 1;
    pub const OVER: usize = 2;
    pub const OWN: usize = 3;
    /// How near a joint, 1 at it.
    pub const JOINT: usize = 4;
    pub const KIND: usize = 5;
}

/// One leg of the left side: the places of its joints from the hip to the claw.
#[derive(Clone, Debug)]
pub struct Leg {
    /// Where it leaves the shell, its hip, knee, the joint over its foot, and its claw on the floor.
    pub at: [V3; 5],
    pub thick: f32,
}

pub struct Plan {
    pub legs: Vec<Leg>,
    /// How large the whole is made so that its back is 1 high.
    k: f32,
    pub bulk: f32,
    pub fangs: f32,
}

/// Where the shell's middle is, how high all is carried.
const HIGH: f32 = 0.47;

impl Plan {
    pub fn new(r: &LifeRecipe) -> Plan {
        let (spread, thick) = (r.get("spread"), r.get("thick"));
        // From where on the shell, to where on the floor, and how much longer than the others.
        let set: &[([f32; 2], [f32; 2], f32)] = if r.get("legs") < 7. {
            &[([0.135, -0.33], [0.66, -1.06], 1.04), ([0.175, -0.19], [1.02, -0.16], 0.96), ([0.135, -0.05], [0.74, 0.98], 1.08)]
        } else {
            &[([0.125, -0.36], [0.56, -1.10], 1.04), ([0.170, -0.25], [0.95, -0.56], 1.00), ([0.175, -0.14], [0.98, 0.16], 0.93), ([0.130, -0.05], [0.70, 1.06], 1.10)]
        };
        let legs = set.iter().map(|([x, y], foot, long)| {
            let root = [*x, *y, HIGH - 0.055];
            let to = [foot[0] * spread, y + (foot[1] - y) * spread, 0.010];
            let flat = unit([to[0] - x, to[1] - y, 0.]);
            let far = len(sub(to, [*x, *y, 0.]));
            let on = |d: f32, z: f32| [x + flat[0] * d, y + flat[1] * d, z];
            let hip = on(0.085, HIGH - 0.035);
            // Over its own back the knee, then down to a foot that stands steep on its claw.
            let knee = on(0.40 * far, HIGH + 0.30 * long * (0.7 + 0.3 * spread));
            let ankle = on(0.80 * far, 0.30 * long);
            Leg { at: [root, hip, knee, ankle, to], thick: thick * long }
        }).collect();
        Plan { legs, k: 1. / 0.80, bulk: r.get("bulk"), fangs: r.get("fangs") }
    }

    /// The hind body's middle, how large it is, and which way it is tipped.
    fn hind(&self) -> (V3, V3) {
        let b = self.bulk;
        ([0., 0.13 + 0.34 * b, HIGH + 0.075 * b], [0.265 * b, 0.365 * b, 0.245 * b])
    }

    pub fn bones(&self) -> Vec<BoneAt> {
        let mut out: Vec<BoneAt> = vec![("root".into(), None, [0.; 3])];
        let mut put = |n: &str, up: &str, at: V3| out.push((n.into(), Some(up.into()), at.map(|x| x * self.k)));
        put("pelvis", "root", [0., -0.16, HIGH]);
        put("abdomen_01", "pelvis", [0., 0.075, HIGH + 0.005]);
        put("abdomen_02", "abdomen_01", self.hind().0);
        put("head", "pelvis", [0., -0.40, HIGH + 0.02]);
        for (s, k) in [("l", 1.), ("r", -1.)] {
            let m = |p: V3| [p[0] * k, p[1], p[2]];
            put(&format!("jaw_{s}"), "head", m([0.055, -0.475, HIGH + 0.01]));
            put(&format!("fang_{s}"), &format!("jaw_{s}"), m([0.055, -0.555, HIGH - 0.165]));
            let p = self.palp();
            for (i, p) in p[..3].iter().enumerate() { put(&format!("palp_{:02}_{s}", i + 1), &if i == 0 { "head".into() } else { format!("palp_{i:02}_{s}") }, m(*p)) }
            for (i, l) in self.legs.iter().enumerate() {
                let i = i + 1;
                put(&format!("coxa_{i}_{s}"), "pelvis", m(l.at[0]));
                put(&format!("femur_{i}_{s}"), &format!("coxa_{i}_{s}"), m(l.at[1]));
                put(&format!("tibia_{i}_{s}"), &format!("femur_{i}_{s}"), m(l.at[2]));
                put(&format!("foot_{i}_{s}"), &format!("tibia_{i}_{s}"), m(l.at[3]));
                put(&format!("claw_{i}_{s}"), &format!("foot_{i}_{s}"), m(l.at[4]));
            }
        }
        out
    }

    /// The feeler beside its jaws.
    fn palp(&self) -> [V3; 4] {
        [[0.115, -0.425, HIGH - 0.045], [0.185, -0.60, HIGH + 0.085], [0.165, -0.735, HIGH - 0.08], [0.135, -0.775, HIGH - 0.245]]
    }
}

/// A stiff piece of a leg from one joint to the next: thin at both ends, a ball where it turns.
struct Bit { from: V3, to: V3, thick: &'static [[f32; 2]], r: f32, bow: f32, kind: f32, bone: String }

pub fn make(r: &LifeRecipe, names: Vec<String>) -> Result<Human, String> {
    let p = Plan::new(r);
    let mut b = Body::new(names);
    let hair = r.get("hair");
    let budget = r.tris as f32;
    // As fine as is asked for.
    let fine = (budget / 32_000.).sqrt().clamp(0.55, 1.7);
    let some = |n: f32, least: usize| ((n * fine).round() as usize).max(least);
    shell(&p, &mut b, 0.138 * budget);
    hind(&p, &mut b, 0.09 * budget);
    head(&p, &mut b, &some);
    // ---- the legs, and the feelers as small ones
    let mut bits: Vec<Bit> = Vec::new();
    for (i, l) in p.legs.iter().enumerate() {
        let i = i + 1;
        let t = l.thick;
        let [root, hip, knee, ankle, claw] = l.at;
        let out = unit(sub(knee, hip));
        // The knee is a short piece of its own, and the foot has a joint of its own low down.
        let cap = add(knee, mul(unit(sub(ankle, knee)), 0.115));
        let low = lerp(ankle, claw, 0.56);
        bits.push(Bit { from: lerp(root, hip, -0.55), to: lerp(root, hip, 1.05), thick: &[[0., 0.80], [0.55, 1.0], [1., 0.80]], r: 0.056 * t, bow: 0., kind: 1., bone: format!("coxa_{i}_l") });
        bits.push(Bit { from: sub(hip, mul(out, 0.012)), to: lerp(hip, knee, 0.13), thick: &[[0., 0.86], [0.5, 1.0], [1., 0.86]], r: 0.044 * t, bow: 0., kind: 1., bone: format!("femur_{i}_l") });
        bits.push(Bit { from: lerp(hip, knee, 0.115), to: lerp(hip, knee, 1.012), thick: &[[0., 0.70], [0.10, 0.92], [0.34, 1.08], [0.72, 0.86], [0.93, 0.80], [1., 0.62]], r: 0.054 * t, bow: 0.10, kind: 2., bone: format!("femur_{i}_l") });
        bits.push(Bit { from: lerp(knee, cap, -0.12), to: lerp(knee, cap, 1.04), thick: &[[0., 0.66], [0.35, 1.06], [0.75, 0.98], [1., 0.70]], r: 0.046 * t, bow: 0.10, kind: 3., bone: format!("tibia_{i}_l") });
        bits.push(Bit { from: cap, to: lerp(cap, ankle, 1.015), thick: &[[0., 0.74], [0.14, 1.04], [0.50, 0.94], [0.90, 0.74], [1., 0.56]], r: 0.043 * t, bow: 0.05, kind: 4., bone: format!("tibia_{i}_l") });
        bits.push(Bit { from: lerp(ankle, low, -0.02), to: lerp(ankle, low, 1.02), thick: &[[0., 0.70], [0.12, 1.0], [0.80, 0.76], [1., 0.62]], r: 0.030 * t, bow: 0.05, kind: 5., bone: format!("foot_{i}_l") });
        bits.push(Bit { from: low, to: lerp(low, claw, 0.93), thick: &[[0., 0.74], [0.18, 1.0], [0.75, 0.80], [1., 0.45]], r: 0.022 * t, bow: 0.04, kind: 6., bone: format!("foot_{i}_l") });
    }
    let f = p.palp();
    let t = p.legs[0].thick;
    bits.push(Bit { from: sub(f[0], [0.03, -0.03, 0.]), to: f[0], thick: &[[0., 0.9], [1., 0.9]], r: 0.040 * t, bow: 0., kind: 1., bone: "head".into() });
    bits.push(Bit { from: f[0], to: f[1], thick: &[[0., 0.7], [0.3, 1.05], [0.9, 0.85], [1., 0.6]], r: 0.034 * t, bow: 0.12, kind: 2., bone: "palp_01_l".into() });
    bits.push(Bit { from: f[1], to: f[2], thick: &[[0., 0.7], [0.2, 1.05], [0.9, 0.85], [1., 0.6]], r: 0.030 * t, bow: 0.06, kind: 4., bone: "palp_02_l".into() });
    bits.push(Bit { from: f[2], to: f[3], thick: &[[0., 0.75], [0.35, 1.1], [0.8, 0.9], [1., 0.40]], r: 0.027 * t, bow: 0.06, kind: 6., bone: "palp_03_l".into() });
    let mut roots: Vec<(V3, V3, V3, f32, String)> = Vec::new();
    let sides = some(9., 6);
    for (n, x) in bits.iter().enumerate() {
        let way = sub(x.to, x.from);
        let long = len(way);
        // Bowed upward, as a leg under weight is.
        let over = unit(sub([0., 0., 1.], mul(unit(way), unit(way)[2])));
        let line: Vec<V3> = [0., 0.33, 0.67, 1.].iter().map(|t| add(lerp(x.from, x.to, *t), mul(over, x.bow * long * (t * PI).sin() * 0.6))).collect();
        let thick: Vec<[f32; 2]> = x.thick.iter().map(|k| [k[0], k[1] * x.r]).collect();
        let rows = if long < 0.13 { some(5., 4) } else { some(8., 5) };
        let (s, uv) = along(&line, &thick, 1.06, rows, over, sides, [0.35, 0.35]);
        let bone = b.id(&x.bone);
        let own = chance(r.seed, n as u32);
        let told = uv.iter().map(|[u, v]| [*v, *u, (u * TAU).cos(), own, (1. - (v.min(1. - v) / 0.12)).clamp(0., 1.), x.kind]).collect();
        // Where hairs may stand: along it, round it, the thicker the more.
        let many = (hair * long * x.r.sqrt() * 330. * fine).round() as u32;
        for i in 0..many {
            let c = |k: u32| chance(r.seed ^ 0x77, (n as u32) << 12 | i << 2 | k);
            let (v, a) = (0.06 + 0.90 * (i as f32 + c(0)) / many as f32, c(1) * TAU);
            let at = curve(&line, v);
            let on = unit(sub(curve(&line, (v + 0.02).min(1.)), curve(&line, (v - 0.02).max(0.))));
            let [_, up, side] = axes(on, over);
            let out = add(mul(up, a.cos()), mul(side, a.sin()));
            // None under a coxa, where the shell is.
            if x.kind < 1.5 { continue }
            roots.push((add(at, mul(out, between(&thick, v) * 0.90)), out, on, x.r.sqrt() * (0.24 + 0.24 * c(2) * c(2) + if i % 13 == 0 { 0.34 } else { 0. }), x.bone.clone()));
        }
        let mut s = s;
        s.at.iter_mut().for_each(|q| q[2] = q[2].max(0.));
        let held = vec![vec![(bone, 1.)]; s.at.len()];
        b.put(s, "Shell", true, held, told, None);
    }
    // ---- two claws at the end of each leg, and a tuft over them
    for (i, l) in p.legs.iter().enumerate() {
        let [_, _, _, ankle, claw] = l.at;
        let down = unit(sub(claw, ankle));
        let from = lerp(ankle, claw, 0.955);
        let mut s = Skin::default();
        let side = unit(cross(down, [0., 0., 1.]));
        let ahead = unit([claw[0] - ankle[0], claw[1] - ankle[1], 0.]);
        for k in [-1., 1.] {
            let (c, _) = spike(add(from, mul(side, 0.006 * k)), unit(add(mul(ahead, 0.75), add(mul(side, 0.35 * k), [0., 0., 0.05]))), [0., 0., -0.55], 0.040, [0.0065, 0.0085], some(4., 3), 5);
            join(&mut s, c);
        }
        // None of it under the floor it stands on.
        s.at.iter_mut().for_each(|q| q[2] = q[2].max(0.));
        b.stiff(s, "Claw", true, &format!("foot_{}_l", i + 1), |_| [0.5, 0., 1., 0.5, 0., 0.]);
    }
    hairs(r, &p, &mut b, roots, hair, fine);
    Ok(b.done(p.k * r.size as f32))
}

/// Head and breast: a shield, high at the front, with grooves that run out from its middle to each leg.
fn shell(p: &Plan, b: &mut Body, tris: f32) {
    let mut m = pieces();
    m.egg([0., -0.17, HIGH], [0.205, 0.225, 0.095], [0.; 3], 0.02, false);
    m.egg([0., -0.385, HIGH + 0.045], [0.128, 0.150, 0.105], [8., 0., 0.], 0.085, false);
    // The brow over its jaws, and the plate under it all.
    m.egg([0., -0.475, HIGH + 0.06], [0.100, 0.055, 0.060], [0.; 3], 0.04, false);
    m.egg([0., -0.19, HIGH - 0.075], [0.105, 0.175, 0.040], [0.; 3], 0.03, false);
    // Its waist.
    m.bar([0., 0.02, HIGH - 0.005], [0., 0.13, HIGH + 0.01], 0.040, 0.034, 0.035, false);
    // A knuckle where each leg goes in.
    let hips: Vec<V3> = p.legs.iter().map(|l| l.at[0]).collect();
    for h in &hips { m.egg([h[0] * 0.92, h[1], h[2] + 0.012], [0.055, 0.052, 0.045], [0.; 3], 0.035, true) }
    let mid = [0f32, -0.115];
    let ways: Vec<f32> = hips.iter().map(|h| (h[0] * 1.15).atan2(-(h[1] - mid[1]))).chain([0.62]).collect();
    press(&mut m, [-0.3, -0.62, HIGH - 0.02], [0.3, 0.12, HIGH + 0.25], move |q| {
        let (x, y) = (q[0].abs(), q[1] - mid[1]);
        let far = x.hypot(y);
        // A pit in the middle, and from it a furrow toward each leg; the raised head has one either side.
        let pit = 0.020 * (-(x / 0.012).powi(2) - (y / 0.036).powi(2)).exp();
        let a = x.atan2(-y);
        let furrow = ways.iter().map(|w| { let off = (a - w) * far; (-(off / 0.013).powi(2)).exp() }).fold(0f32, f32::max);
        -(pit + 0.0085 * furrow * ease((far - 0.03) / 0.05) * ease((0.235 - far) / 0.07)) * ease((q[2] - HIGH + 0.005) / 0.03)
    });
    let size = |q: V3| if q[1] < -0.40 { 0.018 } else if q[2] < HIGH - 0.03 { 0.036 } else { 0.022 };
    let (s, up, _) = skin(m, [0., -0.2, HIGH + 0.09], 0.0085, tris, &size);
    let (trunk, head, waist) = (b.id("pelvis"), b.id("head"), b.id("abdomen_01"));
    let held = s.at.iter().map(|q| {
        let h = ease((-0.31 - q[1]) / 0.12);
        let w = ease((q[1] - 0.045) / 0.06);
        [(trunk, (1. - h) * (1. - w)), (head, h), (waist, w)].into_iter().filter(|x| x.1 > 0.01).collect()
    }).collect();
    let told = s.at.iter().zip(&up).map(|(q, n)| [((q[1] + 0.54) / 0.62).clamp(0., 1.), q[0].abs() / 0.21, n[2], 0.5, ease((q[1] - 0.03) / 0.05), 0.]).collect();
    b.put(s, "Shell", false, held, told, Some(up));
}

/// The hind body: a soft egg, a little flat, with dimples over it and the spinners at its end.
fn hind(p: &Plan, b: &mut Body, tris: f32) {
    let (at, r) = p.hind();
    let mut m = pieces();
    m.egg(at, r, [-7., 0., 0.], 0.02, false);
    m.egg(add(at, [0., 0.16 * r[1], -0.06 * r[2]]), [r[0] * 0.97, r[1] * 0.80, r[2] * 0.95], [-7., 0., 0.], 0.05, false);
    m.egg([0., at[1] - 0.86 * r[1], at[2] - 0.25 * r[2]], [0.09, 0.10, 0.075], [0.; 3], 0.08, false);
    let (a, q) = (at, r);
    press(&mut m, sub(at, mul(r, 1.3)), add(at, mul(r, 1.3)), move |p| {
        let (x, y, z) = (p[0] / q[0], (p[1] - a[1]) / q[1], (p[2] - a[2]) / q[2]);
        // Two rows of dimples down its back where muscles hold it, soft folds across its end, and lungs under it.
        let dimple: f32 = [-0.42f32, -0.10, 0.20].iter().enumerate().map(|(i, d)| (-((x.abs() - 0.24 - 0.03 * i as f32) / 0.060).powi(2) - ((y - d) / 0.055).powi(2)).exp()).sum();
        let fold = (y * 34.).sin() * ease((y - 0.30) / 0.4) * 0.0022;
        let lung = if z < -0.2 { (-((x.abs() - 0.42) / 0.22).powi(2) - ((y + 0.52) / 0.16).powi(2)).exp() * 0.012 } else { 0. };
        -0.011 * dimple * ease(z / 0.3) + fold * ease((z + 0.5) / 0.5) + lung
    });
    let (s, up, _) = skin(m, add(at, [0., 0., r[2]]), 0.0105, tris, &|_| 0.03);
    let ids = [b.id("abdomen_01"), b.id("abdomen_02")];
    let held = s.at.iter().map(|q| { let w = ease((q[1] - at[1] + 0.75 * r[1]) / (0.9 * r[1])); vec![(ids[1], w), (ids[0], 1. - w)] }).collect();
    let told = s.at.iter().zip(&up).map(|(q, n)| [((q[1] - at[1]) / r[1] * 0.5 + 0.5).clamp(0., 1.), q[0].abs() / r[0], n[2], 0.5, 0., 7.]).collect();
    b.put(s, "Hide", false, held, told, Some(up));
    // Spinners.
    let from = [0.030, at[1] + 1.02 * r[1], at[2] - 0.42 * r[2]];
    for (x, long) in [([0.; 3], 0.085), ([0.010, -0.045, -0.035], 0.055)] {
        let root = add(from, x);
        let way = unit([0.22, 1., -0.10]);
        let line = [sub(root, mul(way, 0.05)), root, add(root, mul(way, long * 0.55)), add(root, mul(way, long))];
        let (s, uv) = along(&line, &[[0., 0.021], [0.6, 0.019], [0.72, 0.014], [1., 0.008]], 1., 6, [0., 0., 1.], 7, [0., 0.5]);
        let n = s.at.len();
        b.put(s, "Hide", true, vec![vec![(ids[1], 1.)]; n], uv.iter().map(|[u, v]| [*v, 1., (u * TAU).cos(), 0.5, 0.6, 8.]).collect(), None);
    }
}

/// Jaws, fangs and eyes.
fn head(p: &Plan, b: &mut Body, some: &dyn Fn(f32, usize) -> usize) {
    let from = [0.056, -0.470, HIGH + 0.025];
    let line = [from, [0.060, -0.545, HIGH - 0.005], [0.061, -0.570, HIGH - 0.085], [0.055, -0.555, HIGH - 0.165]];
    let (s, uv) = along(&line, &[[0., 0.040], [0.28, 0.058], [0.62, 0.052], [0.92, 0.036], [1., 0.026]], 1.05, some(9., 6), [0., -1., 0.2], some(11., 7), [0.2, 0.35]);
    let jaw = b.id("jaw_l");
    let n = s.at.len();
    b.put(s, "Shell", true, vec![vec![(jaw, 1.)]; n], uv.iter().map(|[u, v]| [*v, *u, (u * TAU).cos(), 0.3, 0., 9.]).collect(), None);
    // Each fang folds in under the jaw and across.
    let (s, uv) = spike([0.056, -0.560, HIGH - 0.160], unit([-0.10, -0.42, -0.85]), [-0.20, 0.62, -0.05], 0.125 * p.fangs, [0.0155, 0.0175], some(8., 5), some(8., 6));
    let (fang, n) = (b.id("fang_l"), s.at.len());
    b.put(s, "Claw", true, vec![vec![(fang, 1.)]; n], uv.iter().map(|[u, v]| [*v, *u, 0., 0.5, 0., 0.]).collect(), None);
    // Two large ones that look ahead, two rows of small ones round them.
    for (at, r, look) in [([0.036, -0.516, HIGH + 0.088], 0.0265, [0.10, -1., 0.12]), ([0.092, -0.488, HIGH + 0.082], 0.0165, [0.6, -1., 0.15]), ([0.050, -0.470, HIGH + 0.128], 0.0190, [0.35, -0.8, 0.75]), ([0.100, -0.425, HIGH + 0.118], 0.0170, [0.9, -0.35, 0.6])] {
        let look: V3 = look;
        let [y, x, z] = axes(look, [1., 0., 0.]);
        let s = ball(at, [r; 3], [x, z, y], some(7., 5), some(12., 8));
        let n = s.at.clone();
        let told = n.iter().map(|q| [relay_mesh::math::dot(unit(sub(*q, at)), y), 0., 0., 0.5, 0., 0.]).collect();
        let up = n.iter().map(|q| unit(sub(*q, at))).collect();
        let head = b.id("head");
        b.put(s, "Eye", true, vec![vec![(head, 1.)]; n.len()], told, Some(up));
    }
}

/// Bristles: on the legs where they were told to stand, and all over the hind body and the shield.
fn hairs(r: &LifeRecipe, p: &Plan, b: &mut Body, roots: Vec<(V3, V3, V3, f32, String)>, hair: f32, fine: f32) {
    if hair <= 0. { return }
    let (mut s, mut held, mut told) = (Skin::default(), Vec::new(), Vec::new());
    let mut one = |at: V3, out: V3, along: V3, long: f32, held_by: Held, i: u32| {
        // Leaning with the limb, out toward its end, and bent to it.
        let own = chance(r.seed ^ 0x3a, i);
        let way = unit(add(mul(out, 0.80), mul(along, 0.62)));
        let side = mul(unit(cross(way, out)), 0.0026 + 0.012 * long);
        let tip = add(add(at, mul(way, long)), mul(along, 0.22 * long));
        let mid = add(add(at, mul(way, 0.55 * long)), mul(along, 0.04 * long));
        let n = s.at.len() as u32;
        let back = mul(out, -0.0035);
        // Three sided at its root and a point at its end.
        s.at.extend([add(at, side), sub(at, side), add(at, mul(along, 0.9 * len(side))), add(mid, mul(side, 0.55)), sub(mid, mul(side, 0.55)), add(mid, mul(along, 0.5 * len(side))), tip].map(|q| add(q, back)).map(|q| [q[0], q[1], q[2].max(0.003)]));
        for [a, c] in [[0u32, 1u32], [1, 2], [2, 0]] { s.tris.extend([[n + a, n + c, n + 3 + c], [n + a, n + 3 + c, n + 3 + a], [n + 3 + a, n + 3 + c, n + 6]]) }
        held.extend(vec![held_by; 7]);
        told.extend([0., 0., 0., 0.55, 0.55, 0.55, 1.].map(|v| [v, 0., 0., own, 0., 10.]));
    };
    let mut i = 0;
    for (at, out, along, long, bone) in roots {
        let id = |n: &str| b.names.iter().position(|x| x == n).unwrap_or(0) as u16;
        let over = |q: V3| [-q[0], q[1], q[2]];
        one(at, out, along, long, vec![(id(&bone), 1.)], i);
        one(over(at), over(out), over(along), long, vec![(id(&format!("{}_r", bone.trim_end_matches("_l"))), 1.)], i);
        i += 1;
    }
    // Over an egg by even steps round and down it.
    let mut over = |at: V3, q: V3, tilt: f32, many: f32, long: f32, keep: &dyn Fn(V3) -> bool, by: &dyn Fn(V3) -> Held| {
        let n = (many * hair * fine * fine) as u32;
        for k in 0..n {
            let c = |j: u32| chance(r.seed ^ 0x91, k << 2 | j);
            let y = -1. + 2. * (k as f32 + 0.5) / n as f32;
            let a = k as f32 * 2.399_963 + 0.35 * c(0);
            let ring = (1. - y * y).max(0.).sqrt();
            let v = [ring * a.sin(), y, ring * a.cos()];
            if !keep(v) { continue }
            let (sn, cs) = tilt.to_radians().sin_cos();
            let turn = |v: V3| [v[0], v[1] * cs - v[2] * sn, v[1] * sn + v[2] * cs];
            let on = add(at, turn([v[0] * q[0], v[1] * q[1], v[2] * q[2]]));
            let out = unit(turn([v[0] / q[0], v[1] / q[1], v[2] / q[2]]));
            let back = unit(sub([0., 1., -0.12], mul(out, relay_mesh::math::dot([0., 1., -0.12], out))));
            one(on, out, back, long * (0.55 + 0.8 * c(1)), by(on), i);
            i += 1;
        }
    };
    let (at, q) = p.hind();
    let ids = [b.names.iter().position(|n| n == "abdomen_01").unwrap_or(0) as u16, b.names.iter().position(|n| n == "abdomen_02").unwrap_or(0) as u16];
    over(add(at, [0., 0.05 * q[1], 0.]), mul(q, 0.985), -7., 620., 0.085, &|v| v[1] > -0.80, &|p| { let w = ease((p[1] - at[1] + 0.75 * q[1]) / (0.9 * q[1])); vec![(ids[1], w), (ids[0], 1. - w)] });
    let trunk = b.names.iter().position(|n| n == "pelvis").unwrap_or(0) as u16;
    over([0., -0.17, HIGH], [0.200, 0.220, 0.092], 0., 230., 0.040, &|v| v[2] > 0.12 && v[1] > -0.6, &|_| vec![(trunk, 1.)]);
    b.put(s, "Hair", false, held, told, None);
}
