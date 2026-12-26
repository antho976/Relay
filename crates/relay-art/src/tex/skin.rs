//! Paint that knows a body: where its lips, eyes, brows, beard and hair are is read off the same
//! places its face was made from (`rig/human/head.rs`), so a wider mouth has wider lips painted
//! on it and nobody measures a face to put colour on it.

use super::field::{Field, Kind, Pattern};
use super::mats::{hex, made, Look};
use super::{Layer, Mat, Paint, Rgb};
use crate::rig::human::body::Bones;
use crate::rig::human::build::HumanRecipe;
use crate::rig::human::head::Face;
use relay_mesh::math::{add, dot, len, mul, sub, V3};
use serde::Serialize;

/// A part of the face as a number at each place.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize)]
#[serde(rename_all = "lowercase")]
pub enum FaceIs {
    /// 1 on the red of the lips.
    Lips,
    /// Metres from the line between them.
    Parting,
    /// How far round the eyeball from its front, in radians.
    Iris,
    /// Metres from the edge of the lids; the same on the upper one alone, 1 elsewhere.
    Lid,
    Upper,
    /// 1 where the brow, the beard and the hair grow.
    Brow,
    Beard,
    Scalp,
    /// 0 between two teeth, 1 in the middle of one.
    Teeth,
    /// The threads of an iris, 0 to 1, running in to its middle.
    Threads,
    /// On the eyeball: 1 in the shadow the lids lay on it all round, most under the upper one, 1 in the corner by the nose.
    Under,
    Inner,
}

fn ease(x: f32) -> f32 {
    let x = x.clamp(0., 1.);
    x * x * (3. - 2. * x)
}

/// Through points of (x, y), straight between them.
fn along(x: f32, p: &[(f32, f32)]) -> f32 {
    let k = p.windows(2).find(|w| x < w[1].0).map_or(&p[p.len() - 2..], |w| w);
    k[0].1 + (k[1].1 - k[0].1) * ((x - k[0].0) / (k[1].0 - k[0].0)).clamp(0., 1.)
}

impl FaceIs {
    pub fn at(self, f: &Face, p: V3) -> f32 {
        let q = [p[0].abs(), p[1], p[2]];
        let l = f.cm_of(q);
        match self {
            FaceIs::Lips => {
                let (end, high) = (f.mouth[0], f.on_lips(q).abs());
                if q[1] > end[1] + f.cm || high > 2. { 0. } else { ease((1.08 - high) / 0.16) * ease((end[0] + 0.05 * f.cm - q[0]) / (0.25 * f.cm)) }
            }
            FaceIs::Parting => if q[0] < f.mouth[0][0] + 0.2 * f.cm && q[1] < f.mouth[0][1] + f.cm { (q[2] - f.lips_at(q[0])).abs() } else { 1. },
            FaceIs::Iris => { let d = mul(sub(q, f.eye), 1. / f.ball); d[0].hypot(d[2]).atan2(-d[1]) }
            FaceIs::Lid | FaceIs::Upper => {
                let e = f.at_eye(q);
                if e[2] < 0. || len(e) > 2. {
                    return 1.;
                }
                let [up, low] = f.rims(e[0]);
                if self == FaceIs::Upper && e[1] < (up + low) / 2. { return 1. }
                // What is turned in to the eye is the edge itself.
                if len(e) < 0.985 { 0. } else { (-f.in_eye(q)).max(0.) }
            }
            FaceIs::Brow => {
                let mut best = (f32::MAX, 0.);
                for (i, w) in f.brow.windows(2).enumerate() {
                    let d = sub(w[1], w[0]);
                    let d = [d[0], 0., d[2]];
                    let v = sub(q, w[0]);
                    let t = (dot([v[0], 0., v[2]], d) / dot(d, d)).clamp(0., 1.);
                    let off = (v[0] - d[0] * t).hypot(v[2] - d[2] * t);
                    if off < best.0 { best = (off, (i as f32 + t) / (f.brow.len() - 1) as f32) }
                }
                let wide = f.cm * 0.46 * (0.6 + 1.4 * best.1).min(1.) * (1. - ((best.1 - 0.5) / 0.5).max(0.) * 0.75);
                if l[1] > -4. { 0. } else { ease((wide - best.0) / (0.3 * f.cm) + 0.5) }
            }
            FaceIs::Beard => {
                // Its upper edge: under the nose, down round the mouth, up the cheek to the ear.
                let nose = f.cm_of(f.nose)[2] - 1.15;
                let c = f.cm_of(f.mouth[0]);
                let top = along(l[0], &[(0., nose), (c[0] * 0.85, nose - 0.2), (c[0] + 0.9, c[2] + 0.9), (4.4, -4.6), (5.4, -3.0), (6.4, -0.6)]);
                let chin = f.cm_of(f.chin)[2];
                let low = chin - 1.4 + (l[1] + 6.).max(0.) * 0.35;
                let front = ease((-0.7 - l[1]) / 1.0);
                // Up the cheek it grows ever thinner; what is under the nose has an edge.
                let wide = along(l[0], &[(0., 0.6), (c[0], 0.7), (c[0] + 1.4, 2.6), (6.4, 1.8)]);
                ease((top - l[2]) / wide + 0.14 / wide) * ease((l[2] - low) / 1.2) * front * (1. - FaceIs::Lips.at(f, p)) * ease((f.on_lips(q).abs() - 1.) / 0.35 + 5. * ((l[0] - c[0]) / 0.3).clamp(0., 1.))
            }
            FaceIs::Scalp => ease(f.above_hairline(q) / 0.9 + 0.35) * ease((f.cm_of(f.ear)[0] + 0.95 - l[0]) / 0.3 + if l[2] > 2.4 * f.ear_size || (l[1] - 1.6).abs() > 2.8 { 9. } else { 0. }),
            FaceIs::Threads => {
                let d = mul(sub(q, f.eye), 1. / f.ball);
                let (a, r) = (d[2].atan2(d[0]) + std::f32::consts::PI, d[0].hypot(d[2]) / f.iris.sin());
                // Finer and finer threads round it, each wandering a little on its way in.
                (0..3).map(|o| {
                    let many = [46, 97, 171][o as usize];
                    let x = a / std::f32::consts::TAU * many as f32 + 0.8 * (r * 5. + o as f32 * 2.1 + a * 3.).sin() * 0.5;
                    let (i, t) = (x.floor() as i32, ease(x - x.floor()));
                    let die = |i: i32| super::noise::unit(super::noise::hash(i.rem_euclid(many), o, (r * 3.) as i32 / 2, 9));
                    (die(i) * (1. - t) + die(i + 1) * t) * [0.5, 0.3, 0.2][o as usize]
                }).sum()
            }
            FaceIs::Under => {
                let e = f.at_eye(q);
                let [up, low] = f.rims(e[0]);
                let (over, below, side) = (ease((e[1] - up + 0.46) / 0.46), 0.55 * ease((low - e[1] + 0.16) / 0.16), 0.75 * ease((e[0].abs() / f.open[2] - 0.62) / 0.36));
                1. - (1. - over) * (1. - below) * (1. - side)
            }
            FaceIs::Inner => { let e = f.at_eye(q); ease((-e[0] - f.open[2] * 0.66) / (f.open[2] * 0.26)) }
            // Real ones stand each by itself.
            FaceIs::Teeth if f.iris < crate::rig::human::head::IRIS => 1.,
            FaceIs::Teeth => {
                let c = f.cm_of(f.mouth[1]);
                let half = f.mouth[0][0] / f.cm * 0.92;
                // Round the arch from its middle, a tooth every .72 cm or so.
                let a = (l[0] / half).atan2((3.95 - (l[1] - c[1])).max(0.1) / 3.);
                let t = (a * half * 1.05 / 0.74).fract();
                1. - (2. * t - 1.).abs()
            }
        }
    }
}

/// Hairs of a beard a day or a few old, each `long` metres as it lies and as thick as one is: how much of a pixel
/// `px` metres wide they hide at a place that faces `n`. Where the beard is thinner there are fewer, not paler ones.
pub fn stubble(f: &Face, much: f32, long: f32, seed: u32, p: V3, n: V3, px: f32) -> f32 {
    let here = FaceIs::Beard.at(f, p);
    if here <= 0. { return 0. }
    let s = f.cm / 0.01;
    let cell = 1.15e-3 * s;
    let down = [p[0] * 1.2 / f.cm * 0.05, 0.12, -1.];
    let down = relay_mesh::math::unit(sub(down, mul(n, dot(down, n))));
    let at = p.map(|x| (x / cell).floor() as i32);
    let mut most = 0f32;
    for k in 0..27 {
        let c = [at[0] + k % 3 - 1, at[1] + k / 3 % 3 - 1, at[2] + k / 9 - 1];
        let i = (c[0] as u32).wrapping_mul(73_856_093) ^ (c[1] as u32).wrapping_mul(19_349_663) ^ (c[2] as u32).wrapping_mul(83_492_791);
        let r = |k: u32| crate::groom::luck(seed, i, k);
        let d = sub(p, [0, 1, 2].map(|a| (c[a] as f32 + r(a as u32)) * cell));
        // One of each cell the skin goes through.
        let off = dot(d, n);
        if off.abs() > 0.5 * cell || r(3) > here * much { continue }
        let way = relay_mesh::math::unit(add(down, mul(relay_mesh::math::cross(down, n), 0.7 * (r(4) - 0.5))));
        let long = long * s * (0.5 + r(5));
        let q = sub(sub(d, mul(n, off)), mul(way, dot(d, way).clamp(0., long)));
        let half = 0.06e-3 * s;
        most = most.max(((half - len(q)) / px + 0.5).clamp(0., 1.) * (2. * half / px).min(1.));
    }
    most
}

/// Plain shorts, and a top without sleeves, by the bones they lie over (the left ones).
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Under {
    hip: V3,
    knee: V3,
    /// The height the shorts end at, and where the top's neck and arm holes are.
    waist: f32,
    neck: V3,
    arm: V3,
    /// From a third down the upper arm to the elbow, the wrist and the fingers.
    limb: [V3; 4],
    /// The thumb, which stands off that line: a giant's reaches as far as the hem of its shorts.
    thumb: [V3; 2],
    /// How large the body is beside a grown one.
    s: f32,
    /// How much thicker its hips are than its hands: so much farther from its own bones is skin still theirs.
    thick: f32,
    top: bool,
    /// A belly hangs over them: they go under it, not over.
    lap: bool,
}

/// How far a point is from a line between two.
fn off(p: V3, a: V3, b: V3) -> f32 {
    let (v, d) = (sub(p, a), sub(b, a));
    len(sub(v, mul(d, (dot(v, d) / dot(d, d).max(1e-9)).clamp(0., 1.))))
}

impl Under {
    fn new(b: &Bones, weight: f64, top: bool, lap: bool) -> Under {
        let arm = b.at("upperarm_l");
        let s = crate::rig::human::body::scale(b);
        Under { hip: b.at("thigh_l"), knee: b.at("calf_l"), waist: b.at("spine_01")[2].max(b.at("pelvis")[2]), neck: b.at("neck_01"), arm, limb: [add(arm, mul(sub(b.at("lowerarm_l"), arm), 0.33)), b.at("lowerarm_l"), b.at("hand_l"), b.at("middle_03_l")], thumb: [b.at("thumb_01_l"), add(b.at("thumb_03_l"), sub(b.at("thumb_03_l"), b.at("thumb_02_l")))], s, thick: s * (0.02 + 0.075 * weight as f32), top, lap }
    }

    pub fn at(&self, p: V3) -> f32 {
        // The side the left bones are on.
        let q = [p[0].abs() * self.hip[0].signum(), p[1], p[2]];
        let leg = sub(self.knee, self.hip);
        // A hand hangs beside the hips and is not of them.
        let arm = self.limb.windows(2).map(|w| off(q, w[0], w[1])).fold(off(q, self.thumb[0], self.thumb[1]), f32::min);
        let own = off(q, self.hip, self.knee).min(off(q, [0., self.hip[1], self.hip[2]], [0., self.hip[1], self.neck[2]]));
        if arm < own - self.thick {
            return -1.;
        }
        let hem = len(leg) * 0.34 - dot(sub(q, self.hip), leg) / len(leg);
        if !self.top {
            let on = hem.min(self.waist - q[2]);
            if !self.lap { return on }
            // Its edge runs from the flank down under what hangs in front.
            let up = ((q[2] - self.hip[2]) / (self.waist - self.hip[2]).max(1e-3)).max(-1.);
            return on.min(q[1] - self.hip[1] + (0.135 - 0.15 * up) * self.s);
        }
        // Lower at the throat than at the nape, and up over the shoulders.
        let (x, wide) = (q[0].abs(), self.arm[0].abs());
        let low = if q[1] < self.neck[1] { 0.095 } else { 0.03 } * self.s;
        let neck = off([x, 0., q[2]], [0., 0., self.neck[2] - low + 0.075 * self.s], [0., 0., self.neck[2] + 0.2 * self.s]) - 0.075 * self.s;
        // The arm holes, let go below the armpit.
        hem.min(neck).min(wide * 0.86 - x + (self.arm[2] - 0.07 * self.s - q[2]).max(0.) * 2.)
    }

    /// Where the shorts' waistband ends, and how wide it is.
    fn band(&self) -> [f64; 2] {
        [self.waist as f64, 0.025 * self.s as f64]
    }
}

/// What a recipe says of a body's looks: `tex.body(...)`.
#[derive(Debug, Clone)]
pub struct Looks {
    pub skin: Rgb,
    pub eyes: Rgb,
    pub hair: Rgb,
    pub lips: Option<Rgb>,
    pub brows: Option<Rgb>,
    /// Brows are there as strands: only their shade is painted.
    pub fine_brows: bool,
    pub blush: f64,
    pub stubble: f64,
    pub freckles: f64,
    /// How much hair is painted on the scalp: under a hairdo, or a shaved head's shadow.
    pub scalp: f64,
    pub rough: f64,
    /// The colour of the plain underwear, and whether it has a top or is shorts alone.
    pub under: Rgb,
    pub top: bool,
    /// Whether it is an arming doublet, quilted linen, as is worn under mail and plates.
    pub quilted: bool,
    pub seed: u32,
}

fn to(c: Rgb, d: Rgb, t: f64) -> Rgb {
    std::array::from_fn(|k| c[k] + (d[k] - c[k]) * t)
}

fn h(c: &str) -> Rgb {
    hex(c).unwrap_or([0.5; 3])
}

fn near(points: Vec<V3>, r: f64) -> Field {
    Field::Near { points: points.into_iter().map(|p| p.map(f64::from)).collect(), r }
}

fn both(p: V3) -> Vec<V3> {
    vec![p, [-p[0], p[1], p[2]]]
}

/// Every material of a body that `human()` made, painted.
pub fn body(r: &HumanRecipe, k: &Looks) -> Result<Vec<(String, Mat)>, String> {
    let f = crate::rig::human::face(r)?;
    let bones = r.bones()?;
    let b = Bones(&bones);
    let cm = f.cm as f64;
    let is = |i: FaceIs| Field::Face { of: Box::new(f.clone()), is: i };
    let one = |c: Rgb| Some(Paint::One(c));
    let n = |kind: Kind, size: f64, s: u32| Field::noise(kind, size, k.seed.wrapping_mul(97).wrapping_add(s));
    let c = k.skin;
    let light = 0.2126 * c[0] + 0.7152 * c[1] + 0.0722 * c[2];
    // Blood under pale skin reddens it; under dark skin it deepens it. Of no red skin (a goblin's) it keeps the hue.
    let red = c[0] > c[1] * 1.15;
    let blood = if red { to([c[0] * 0.92, c[1] * 0.42, c[2] * 0.42], c, 0.12) } else { [c[0] * 0.95, c[1] * 0.55, c[2] * 0.6] };
    let tiled = |tile: &str, l: Layer| Layer { grain: super::grain::number(tile).map(|n| (n, 1.)), ..l };
    let tint = |mask: Field, by: f64| Layer { color: one(blood), mask: Some(mask * by), ..Default::default() };
    let brute = crate::rig::human::brute::of(&r.kind).is_some();
    // Its pores are as much larger as its hands are, and coarser than a man's.
    let coarse = if brute { 1.35 * (len(sub(b.at("middle_01_l"), b.at("hand_l"))) as f64 / 0.0855).max(0.8) } else { 1. };
    // A brute's hide is dry: patches of oil on a skin so dark would shine as if it were wet clay.
    let mut skin = made("skin", &Look { color: Some(c), wear: if brute { 0.25 } else { 0.05 }, dirt: if brute { 0.45 } else { 0.03 }, rough: Some((k.rough + if brute { 0.14 } else { 0. }).min(1.)), seed: k.seed, scale: coarse, ..Look::default() }).ok_or("no skin")?.layers;
    // Nor is there any of its grain on a nail.
    let bare = Field::Num(1.) - Field::Hide { of: None, is: crate::hide::marks::Is::Nail };
    for l in skin.iter_mut() { if let Some(h) = l.height.take() { l.height = Some(h * bare.clone()) } }
    if brute {
        // A thick hide is no even coat of paint: patches the sun and the dirt have darkened, dark folds, bare worn places between.
        let uneven = n(Kind::Fbm, 0.16, 91).step(0.34, 0.66) * 0.62 + n(Kind::Fbm, 0.035, 92).step(0.30, 0.70) * 0.38;
        skin.push(Layer { color: one(to(c.map(|x| x * 0.46), blood, 0.10)), mask: Some(uneven.clone().step(0.52, 1.) * 0.40), ..Default::default() });
        skin.push(Layer { color: one(to(c.map(|x| (x * 1.28).min(1.)), blood, 0.10)), mask: Some(uneven.step(0.42, 0.) * 0.34), ..Default::default() });
        // Its zones: weathered dark over the back, the shoulders and the crown; sallow and thin where no sun comes, under the arms,
        // the chin and the belly; grimed on hands and feet. Each is broken at its rim, so none is a coat with an edge.
        let broken = |f: Field, s: u32| f + (n(Kind::Fbm, 0.05, s) - Field::Num(0.5)) * 0.7;
        let weathered = c.map(|x| x * 0.46);
        let sallow = to(c.map(|x| (x * 1.22).min(1.)), [0.52, 0.40, 0.24], 0.26);
        skin.push(Layer { color: one(to([weathered[0] * 1.06, weathered[1] * 0.96, weathered[2]], blood, 0.12)), mask: Some(broken(Field::Facing([0., 0.62, 0.78]), 94).step(0.05, 0.95) * 0.72), ..Default::default() });
        skin.push(Layer { color: one(sallow), mask: Some(broken(Field::Facing([0., -0.45, -0.89]), 95).step(0.10, 0.95) * 0.62), ..Default::default() });
        let grime = near(["hand_l", "middle_02_l", "foot_l", "ball_l"].iter().flat_map(|j| both(b.at(j))).collect(), 0.13 * coarse / 1.35);
        skin.push(Layer { color: one(to(c.map(|x| x * 0.42), [0.10, 0.062, 0.035], 0.45)), mask: Some((grime * 0.8 + (n(Kind::Fbm, 0.03, 96) - Field::Num(0.5)) * 0.8).step(0.12, 0.85) * 0.60), ..Default::default() });
        // Small as pores and pimples: what makes it skin and no paint.
        skin.push(Layer { color: one(to(c.map(|x| x * 0.55), blood, 0.35)), mask: Some(Field::Noise(Pattern { share: 0.42, seed: k.seed + 97, ..Pattern::new(Kind::Spots, 0.006 * coarse) }).step(0.10, 0.60) * n(Kind::Fbm, 0.06, 98).step(0.35, 0.75) * 0.42), ..Default::default() });
        skin.push(Layer { color: one(to(c.map(|x| x * 0.30), blood, 0.22)), mask: Some(Field::Cavity(0.02).step(0.10, 0.75) * (n(Kind::Fbm, 0.014, 93).step(0.34, 0.66) * 0.8 + Field::Num(0.2)) * 0.72), ..Default::default() });
    }
    // Its blood shows where bone lies under the skin, the more on a hide that is worn there.
    let ruddy = if brute { 1.7 } else { 1. };
    // What its age and `skin()` put on it, known once its body is made.
    let bare_of = skin.len();
    skin.extend(crate::hide::coats::coats(k.seed, coarse));
    if brute { skin.push(crate::hide::coats::leathery(coarse)) }

    // ---- the body: redder where bone and blood are near, nails
    let joints = |names: &[&str], off: V3| -> Vec<V3> { names.iter().flat_map(|n| both(add(b.at(n), mul(off, crate::rig::human::body::scale(&b))))).collect() };
    let knuckles: Vec<V3> = ["thumb", "index", "middle", "ring", "pinky"].iter().flat_map(|n| (1..=3).flat_map(|i| both(b.at(&format!("{n}_0{i}_l")))).collect::<Vec<_>>()).collect();
    let hand = len(sub(b.at("middle_01_l"), b.at("hand_l"))) as f64 / 0.0855;
    let mut trunk = skin.clone();
    // Moles are on arms and backs; one on a finger is taken for dirt.
    if !brute {
        let fingers: Vec<V3> = crate::rig::human::hand::digits(r, &b).iter().flat_map(|d| d.at.into_iter().flat_map(both)).chain(both(b.at("hand_l"))).collect();
        let off = Field::Num(1.) - near(fingers, 0.050 * hand).step(0., 0.4);
        for l in trunk.iter_mut().filter(|l| l.color.is_some() && l.height.is_some() && l.mask.is_some()) { if let Some(m) = l.mask.take() { l.mask = Some(m * off.clone()) } }
    }
    trunk.push(tint(near(knuckles.clone(), 0.017 * hand), 0.34 * ruddy));
    trunk.push(tint(near(joints(&["lowerarm_l"], [0.01, 0.03, 0.01]), 0.05 * hand), 0.30 * ruddy));
    trunk.push(tint(near(joints(&["calf_l"], [0., -0.045, 0.]), 0.07 * hand), 0.22 * ruddy));
    // No skin is of one colour: blood lies nearer in some places, others are sallow, most of all on hands and feet.
    let low = { let z = b.at("neck_01")[2] as f64; Field::Axis(2).step(z + 0.02 * hand, z - 0.10 * hand) };
    // A face is oiled, the skin of a chest, a shoulder or a forearm is dry: as smooth as that it looks wet.
    if !brute { trunk.push(Layer { rough: Some(n(Kind::Fbm, 0.022, 90) * 0.12 + Field::Num((k.rough + 0.08).min(0.88))), mask: Some(low.clone() * 0.8), ..Default::default() }) }
    let limbs = near([joints(&["foot_l", "ball_l", "hand_l"], [0.; 3]), knuckles.clone()].concat(), 0.11 * hand) * 0.6 + Field::Num(0.4);
    trunk.push(tint(n(Kind::Fbm, 0.012, 85).step(0.46, 0.80) * low.clone() * limbs.clone(), 0.20));
    trunk.push(Layer { color: one(if red { to([c[0] * 1.10, c[1] * 1.13, c[2] * 0.98], c, 0.1) } else { c.map(|x| x * 1.1) }), mask: Some(n(Kind::Fbm, 0.019, 86).step(0.50, 0.82) * low * limbs * 0.34), ..Default::default() });
    // Hands and feet are worked and stood on: tips, mounds and the lines of a palm, toes, heel and the foot's edge.
    let ends: Vec<V3> = crate::rig::human::hand::digits(r, &b).iter().flat_map(|d| both(d.at[3])).collect();
    // On dark skin blood only darkens: its tips are pale.
    let fair = (light * 3.).min(1.);
    trunk.push(tint(near(ends, 0.022 * hand), 0.34 * fair));
    if !brute {
        // The palm is of another skin than the back: blood shows through it on the fair, and on the dark it is far paler than they are.
        let f = crate::rig::human::hand::Frame::new(&b);
        let digits = crate::rig::human::hand::digits(r, &b);
        let mut inner: Vec<V3> = digits.iter().flat_map(|d| [0.5, 1.].into_iter().flat_map(move |t| (0..3).map(move |n| relay_mesh::math::lerp(d.at[n], d.at[n + 1], t)))).collect();
        inner.extend([[0.008, 0.], [0.030, 0.012], [0.052, 0.022], [0.056, 0.002], [0.074, 0.018], [0.074, -0.012], [0.030, -0.014]].map(|[x, y]| f.at([x, y, -0.006])));
        let pale = to(c, [0.66, 0.33, 0.23], (0.72 - 1.5 * light).clamp(0.22, 0.62));
        let mut mask: Option<Field> = None;
        for s in [1f32, -1.] {
            let over = |p: V3| [p[0] * s, p[1], p[2]];
            let one = near(inner.iter().map(|p| over(*p)).collect(), 0.030 * hand).step(0.0, 0.55) * Field::Facing(over(mul(f.up, -1.)).map(f64::from)).step(0.05, 0.55);
            mask = Some(match mask { Some(m) => m + one, None => one });
        }
        if let Some(m) = mask {
            // Under the marks: its lines and folds are drawn on it. Its cushions are red, its hollow is not.
            let cushions: Vec<V3> = [[0.030, -0.016], [0.046, -0.022], [0.034, 0.024], [0.056, 0.028], [0.079, 0.016], [0.080, -0.004], [0.081, -0.022]].into_iter().map(|[x, y]| f.at([x, y, -0.010])).chain(digits.iter().map(|d| add(relay_mesh::math::lerp(d.at[2], d.at[3], 0.6), mul(d.nail, -0.006 * d.thick)))).flat_map(both).collect();
            let red = tint(m.clone() * near(cushions, 0.019 * hand) * (n(Kind::Fbm, 0.007, 89) * 0.9 + Field::Num(0.35)), 0.34 * fair);
            let pale = Layer { color: one(pale), mask: Some(m * (n(Kind::Fbm, 0.010, 87) * 0.3 + Field::Num(0.70))), ..Default::default() };
            trunk.splice(bare_of..bare_of, [pale, red]);
        }
        // The skin over a bent knuckle is thin, and red with what is under it.
        let over: Vec<V3> = digits.iter().enumerate().flat_map(|(i, d)| { let up = mul(d.nail, 0.0085 * d.thick); [Some(d.at[1]), (i > 0).then_some(d.at[0]), Some(d.at[2])].into_iter().flatten().flat_map(move |p| both(add(p, up))).collect::<Vec<_>>() }).collect();
        trunk.push(tint(near(over, 0.0105 * hand) * (n(Kind::Fbm, 0.006, 88) * 0.7 + Field::Num(0.5)), 0.42));
    }
    let toes = crate::rig::human::foot::Frame::new(r, &b, crate::rig::human::body::scale(&b));
    let foot = |p: V3| both(toes.at(p));
    trunk.push(tint(near(toes.toes().flat_map(|t| [t[1], t[3]]).flat_map(both).collect(), 0.017 * hand), 0.50));
    trunk.push(tint(near([foot([0.001, 0.080, 0.022]), foot([-0.036, -0.100, 0.014]), foot([0.042, -0.070, 0.012])].concat(), 0.036 * hand) * (n(Kind::Fbm, 0.014, 83) * 0.6 + Field::Num(0.6)), 0.58));
    let sole = Field::Facing([0., 0., -1.]).step(0.35, 0.8) * Field::Axis(2).step(0.014 * hand, 0.005 * hand); // what stands on the ground, not the toes' sides that look down into the clefts
    trunk.push(Layer { color: one(to(to(c, [0.85, 0.62, 0.50], 0.4), blood, 0.12)), rough: Some(Field::Num(0.72)), mask: Some(sole * (n(Kind::Fbm, 0.018, 84) * 0.6 + Field::Num(0.4)) * 0.75), ..Default::default() });
    // Nails: the bed seen through them, paler at the root and white past it.
    let nail = |is: crate::hide::marks::Is| Field::Hide { of: None, is };
    use crate::hide::marks::Is::{Nail, Quick};
    let bed = if brute { [0.115, 0.080, 0.045] } else { to(to(c, [0.80, 0.46, 0.40], 0.42), blood, 0.26) };
    trunk.push(tiled("none", Layer { color: Some(Paint::Ramp(n(Kind::Fbm, 0.004, 82), vec![bed.map(|x| x * 0.96), bed.map(|x| x * 1.03)])), rough: Some(Field::Num(0.20)), mask: Some(nail(Nail) * 0.86), ..Default::default() }));
    trunk.push(tiled("none", Layer { color: one(if brute { [0.20, 0.155, 0.095] } else { [0.70, 0.62, 0.50] }), rough: Some(Field::Num(0.38)), mask: Some(nail(Quick) * 0.85), ..Default::default() }));

    // ---- what it wears under whatever is put on it; legs under something else are no body to dress
    if r.without.iter().all(|w| w != "trunk") {
        let worn = Under::new(&b, r.weight, k.top, r.weight > 1.25 || r.fat.iter().any(|f| f.much > 0.6 && f.at == "belly"));
        let [waist, wide] = worn.band();
        let on = Field::Under { of: Box::new(worn) };
        let edge = 0.012 * hand;
        let u = k.under;
        let (of, rough) = if brute { ("leather", 0.62) } else if k.quilted { ("linen", 0.9) } else { ("cotton", 0.85) };
        trunk.push(tiled(of, Layer { color: Some(Paint::Ramp(n(Kind::Fbm, 0.05, 81), vec![u.map(|x| x * if brute { 0.62 } else { 0.88 }), u])), rough: Some(Field::Num(rough)), metal: Some(Field::Num(0.)), height: Some(Field::Num(1.2e-3)), mask: Some(on.clone().step(0., 0.0015)), fill: 1., ..Default::default() }));
        // Sewn down in channels, the padding round between two seams.
        if k.quilted {
            let across = Field::Wave { of: Box::new(Field::Axis(0)), period: 0.026 };
            trunk.push(Layer { height: Some(across.clone().step(0., 0.7) * 2.6e-3), mask: Some(on.clone().step(0., 0.004)), ..Default::default() });
            trunk.push(Layer { color: one([0.42, 0.36, 0.30]), multiply: true, mask: Some(across.step(0.22, 0.) * on.clone().step(0., 0.002) * 0.8), ..Default::default() });
        }
        // Its hems and its waistband.
        let hem = on.clone().step(0., 0.001) * on.clone().step(edge + 0.001, edge);
        let band = Field::Axis(2).step(waist - wide, waist - wide + 0.001) * Field::Axis(2).step(waist + 0.001, waist) * on.step(0., 0.001);
        for mask in [hem, band] {
            trunk.push(Layer { color: one(u.map(|x| x * 0.6)), mask: Some(mask), ..Default::default() });
        }
    }

    // ---- the head
    let caged = crate::rig::human::cast::caged(r);
    let mut head = if caged { super::visage::face(r, k, cm, skin.clone()) } else { skin };
    if !caged {
    let cheeks = near(both(f.p(f.cm_of(f.cheek)[0], -8.0, f.cm_of(f.cheek)[2] - 0.4)), 4.2 * cm);
    let nose = near(vec![f.nose], 2.3 * cm);
    let ears = near(both(add(f.ear, [1.0 * f.cm, 0.6 * f.cm, 0.])), 4.4 * cm * f.ear_size as f64);
    head.push(tint(cheeks.clone() * (n(Kind::Fbm, 0.018, 7) * 0.7 + Field::Num(0.45)), 0.55 * k.blush));
    head.push(tint(nose.clone(), 0.42 * k.blush));
    head.push(tint(ears, 0.5 * k.blush));
    head.push(tint(near(vec![f.p(0., -8.5, f.cm_of(f.chin)[2])], 2.2 * cm), 0.18 * k.blush));
    // Thinner skin round the eyes.
    head.push(Layer { color: one([0.70, 0.52, 0.55]), multiply: true, mask: Some(is(FaceIs::Lid).step(0.95 * cm, 0.) * 0.5), ..Default::default() });
    if k.freckles > 0. {
        let where_ = (cheeks + nose).step(0.02, 0.5);
        for (size, by, s) in [(0.0034, 0.6, 31), (0.0052, 0.5, 32)] {
            head.push(Layer { color: one([0.52, 0.30, 0.18]), multiply: true, mask: Some(Field::Noise(Pattern { share: (0.9 * k.freckles).min(0.95), seed: k.seed + s, ..Pattern::new(Kind::Spots, size) }).step(0.05, 0.5) * where_.clone() * by), ..Default::default() });
        }
    }
    let brown = k.brows.unwrap_or(k.hair);
    // Hairs too fine to be modelled, along the way they lie.
    let hairs = |size: f64, st: [f64; 3], s: u32| Field::Noise(Pattern { stretch: st, octaves: 3, seed: k.seed + s, ..Pattern::new(Kind::Fbm, size) });
    if k.stubble > 0. {
        let beard = is(FaceIs::Beard);
        // The shade of what is still under the skin, and each hair that is out of it.
        let shade = to([0.45, 0.48, 0.55], [1.; 3], (0.15 - light).clamp(0., 0.15) * 3.);
        head.push(Layer { color: one(shade), multiply: true, mask: Some(beard * (n(Kind::Fbm, 0.012, 41) * 0.5 + Field::Num(0.6)) * (0.75 * k.stubble)), ..Default::default() });
        head.push(Layer { color: one(k.hair.map(|x| x * 0.6)), rough: Some(Field::Num(0.5)), height: Some(Field::Num(1e-4)), mask: Some(Field::Hairs { of: Box::new(f.clone()), much: 0.35 + 0.65 * k.stubble, long: 0.0005 + 0.0011 * k.stubble, seed: k.seed.wrapping_mul(97).wrapping_add(42) }), ..Default::default() });
    }
    if k.scalp > 0. {
        let on = is(FaceIs::Scalp);
        head.push(Layer { color: one(k.hair), rough: Some(Field::Num(0.6)), height: Some(hairs(0.0022, [1.; 3], 43) * 2e-4), mask: Some(on.clone() * (0.8 * k.scalp)), ..Default::default() });
        head.push(Layer { color: one([0.45; 3]), multiply: true, mask: Some(on * hairs(0.0022, [1.; 3], 44).step(0.45, 0.7) * (0.7 * k.scalp)), ..Default::default() });
    }
    head.push(Layer { color: one(brown), rough: Some(Field::Num(0.55)), height: Some(Field::Num(1.5e-4)), mask: Some(is(FaceIs::Brow) * if k.fine_brows { Field::Num(0.22) } else { hairs(0.0021, [4., 1., 1.], 45).step(0.3, 0.6) * 0.55 + Field::Num(0.35) }), ..Default::default() });
    // ---- lips: their own red, fine creases up and down, and the dark between them
    let lips = k.lips.unwrap_or_else(|| if red { to([c[0] * 0.90, c[1] * 0.46, c[2] * 0.48], h("#a8433f"), 0.18) } else { [c[0] * 0.75, c[1] * 0.5, c[2] * 0.55] });
    let creases = hairs(0.0024, [1., 5., 5.], 46);
    head.push(tiled("none", Layer { color: Some(Paint::Ramp(creases.clone(), vec![lips.map(|x| x * 0.72), lips, to(lips, [1.; 3], 0.08)])), rough: Some(Field::Num(0.36)), height: Some(creases * 2.2e-4), mask: Some(is(FaceIs::Lips) * if k.lips.is_some() { 0.95 } else { 0.8 }), fill: 0.7, ..Default::default() }));
    head.push(Layer { color: one([0.42, 0.24, 0.22]), multiply: true, mask: Some(is(FaceIs::Parting).step(0.17 * cm, 0.02 * cm) * 0.75), ..Default::default() });
    // ---- the lids' wet edge, and the shade at the roots of the lashes
    head.push(tiled("none", Layer { color: one(if red { to(blood, [0.9, 0.62, 0.58], 0.45) } else { blood }), rough: Some(Field::Num(0.22)), mask: Some(is(FaceIs::Lid).step(0.05 * cm, 0.) * 0.85), ..Default::default() }));
    head.push(Layer { color: one([0.30, 0.22, 0.20]), multiply: true, mask: Some(is(FaceIs::Upper).step(0.16 * cm, 0.03 * cm) * 0.7), ..Default::default() });
    }

    // ---- eyes
    let r0 = if caged { f.iris as f64 } else { 0.47 };
    let ring = is(FaceIs::Iris) * (1. / r0);
    let rays = Field::Noise(Pattern { octaves: 3, seed: k.seed + 51, ..Pattern::new(Kind::Fbm, 0.0011 * cm / 0.0075) });
    let e = k.eyes;
    let eye = vec![
        Layer { color: Some(Paint::Ramp(is(FaceIs::Iris).step(0.55, 1.25), vec![h("#efe9e2"), h("#e6d8cf"), h("#cf9d92")])), rough: Some(Field::Num(0.10)), metal: Some(Field::Num(0.)), height: Some(Field::Num(0.)), ..Default::default() },
        Layer { color: one([0.8, 0.25, 0.2]), mask: Some(Field::Noise(Pattern { octaves: 3, seed: k.seed + 52, ..Pattern::new(Kind::Ridge, 0.005 * cm / 0.0075) }).step(0.9, 1.) * is(FaceIs::Iris).step(0.6, 1.1) * 0.35), ..Default::default() },
        Layer {
            color: Some(Paint::Ramp(ring.clone() * 0.86 + (rays + Field::Num(-0.5)) * 0.30, vec![e.map(|x| x * 0.12), e.map(|x| x * 0.35), to(e, [0.75, 0.55, 0.25], 0.18), e.map(|x| (x * 1.35).min(1.)), e.map(|x| x * 0.8), e.map(|x| x * 0.12)])),
            rough: Some(Field::Num(0.05)),
            mask: Some(ring.clone().step(1.05, 0.95)),
            ..Default::default()
        },
        Layer { color: one([0.004; 3]), mask: Some(ring.step(0.42, 0.36)), ..Default::default() },
    ];
    let eye = if caged {
        let ring = || is(FaceIs::Iris) * (1. / r0);
        let threads = || is(FaceIs::Threads);
        let vein = |size: f64, lo: f64, s: u32| Field::Noise(Pattern { octaves: 4, seed: k.seed + s, ..Pattern::new(Kind::Ridge, size * cm / 0.0075) }).step(lo, 1.);
        // No iris is one clear colour: it is greyer than it looks from afar, its threads part over darker pits, and a wavy
        // edge runs round it a third of the way out.
        let grey = 0.2126 * e[0] + 0.7152 * e[1] + 0.0722 * e[2];
        // A dark eye's threads and ring are dark too: mixed with as much light colour as a blue one's, brown came out grey green.
        let pale = ((grey - 0.01) / 0.09).clamp(0., 1.);
        // And under the wet of the eye it has to be the browner to be seen as brown at all.
        let e = to(e, [grey; 3], 0.22 * pale);
        let e = [e[0] * (1.9 - 0.9 * pale), e[1] * (1.35 - 0.35 * pale), e[2]];
        let lit = |t: Rgb, by: f64| to(e.map(|x| (x * 1.8).min(1.)), to(e, t, by), pale);
        let pits = Field::Noise(Pattern { share: 0.42, warp: 0.5, seed: k.seed + 55, ..Pattern::new(Kind::Spots, 0.0011 * cm / 0.0075) }).step(0.05, 0.55);
        let wavy = || ring() + n(Kind::Fbm, 0.0013 * cm / 0.0075, 56) * 0.22 + threads() * 0.08;
        let mut v = vec![
            // Not white: warm and grey, darker and redder to the corners, with veins that come in from them.
            Layer { color: Some(Paint::Ramp(is(FaceIs::Iris).step(0.52, 1.22), vec![h("#c4bab1"), h("#b9a99e"), h("#a5857a")])), rough: Some(Field::Num(0.10)), metal: Some(Field::Num(0.)), height: Some(Field::Num(0.)), ..Default::default() },
            Layer { color: one([0.62, 0.22, 0.18]), mask: Some((vein(0.0048, 0.88, 52) * 0.6 + vein(0.0024, 0.90, 53) * 0.35) * is(FaceIs::Iris).step(0.62, 1.15) * 0.55), ..Default::default() },
            Layer { color: one([0.66, 0.30, 0.27]), mask: Some(is(FaceIs::Inner) * 0.75), ..Default::default() },
            Layer {
                color: Some(Paint::Ramp(threads() * 0.75 + n(Kind::Fbm, 0.0016 * cm / 0.0075, 54) * 0.25, vec![e.map(|x| x * 0.20), e.map(|x| x * 0.72), lit([0.95, 0.90, 0.80], 0.30)])),
                rough: Some(Field::Num(0.05)),
                mask: Some(ring().step(1.06, 0.92)),
                ..Default::default()
            },
            Layer { color: one([0.42, 0.40, 0.40]), multiply: true, mask: Some(pits * ring().step(0.55, 0.70) * ring().step(1., 0.88) * 0.60), ..Default::default() },
            Layer { color: one(lit([0.80, 0.72, 0.58], 0.30)), mask: Some(wavy().step(0.62, 0.72) * wavy().step(0.86, 0.75) * threads().step(0.3, 0.8) * 0.45), ..Default::default() },
            // A warmer ring round the pupil, and the dark edge where the iris goes under the white.
            Layer { color: one(lit([0.52, 0.33, 0.14], 0.65)), mask: Some(ring().step(0.66, 0.36) * (threads() * 0.7 + Field::Num(0.2)) * 0.7), ..Default::default() },
            Layer { color: one([0.16, 0.15, 0.16]), multiply: true, mask: Some(ring().step(0.72, 0.96) * ring().step(1.16, 0.98) * 0.70), ..Default::default() },
            Layer { color: one([0.006; 3]), mask: Some((ring() + threads() * 0.05).step(0.40, 0.34)), ..Default::default() },
        ];
        // The shadow of the upper lid and its lashes.
        v.push(Layer { color: one([0.34, 0.27, 0.27]), multiply: true, mask: Some(is(FaceIs::Under) * 0.80), ..Default::default() });
        v
    } else { eye };
    // ---- inside the mouth
    let ivory = h("#e8dfcb");
    let teeth = vec![
        Layer { color: Some(Paint::Ramp(n(Kind::Fbm, 0.006, 61), vec![ivory.map(|x| x * 0.82), ivory])), rough: Some(Field::Num(0.24)), metal: Some(Field::Num(0.)), height: Some(is(FaceIs::Teeth).step(0., 0.35) * 4e-4), ..Default::default() },
        Layer { color: one([0.30, 0.18, 0.13]), multiply: true, mask: Some(is(FaceIs::Teeth).step(0.16, 0.) * 0.85), ..Default::default() },
    ];
    // Real ones are ivory, yellower to the gum and clear at their edge, and dark only where one meets the next.
    let teeth = if caged && f.iris < crate::rig::human::head::IRIS {
        let ivory = h("#efe6d4");
        vec![
            Layer { color: Some(Paint::Ramp(n(Kind::Fbm, 0.005, 61) * 0.6 + n(Kind::Fbm, 0.0015, 65) * 0.4, vec![to(ivory, h("#c9ab7c"), 0.42), ivory, to(ivory, [1.; 3], 0.25)])), rough: Some(Field::Num(0.16)), metal: Some(Field::Num(0.)), height: Some(n(Kind::Fbm, 0.0012, 66) * 6e-5), ..Default::default() },
            Layer { color: one([0.42, 0.26, 0.18]), multiply: true, mask: Some(Field::Cavity(0.0016).step(0.25, 0.9) * 0.75), ..Default::default() },
        ]
    } else { teeth };
    // Nobody brushes a brute's: horn yellow, brown toward the gum, stained in streaks.
    let teeth = if brute {
        let old = h("#a08a5c");
        let high = Field::Axis(2);
        let (mid, tall) = (f.mouth[1][2] as f64, 0.62 * cm);
        vec![
            Layer { color: Some(Paint::Ramp(n(Kind::Fbm, 0.005 * coarse, 61) * 0.7 + n(Kind::Fbm, 0.0016 * coarse, 65) * 0.3, vec![old.map(|x| x * 0.42), old, to(old, h("#d8cba4"), 0.5)])), rough: Some(n(Kind::Fbm, 0.004 * coarse, 66) * 0.25 + Field::Num(0.22)), metal: Some(Field::Num(0.)), height: Some(n(Kind::Fbm, 0.003 * coarse, 67) * 5e-4), ..Default::default() },
            Layer { color: one([0.30, 0.17, 0.09]), multiply: true, mask: Some((high.clone().step(mid + 0.15 * tall, mid + 0.75 * tall) + high.step(mid - 0.55 * tall, mid - 1.1 * tall)) * 0.85), ..Default::default() },
        ]
    } else { teeth };
    let wet = vec![Layer { color: Some(Paint::Ramp(n(Kind::Fbm, 0.008, 62), if brute { vec![h("#4d322c"), h("#86625a"), h("#9a786c")] } else { vec![h("#5a1f1f"), h("#8a3a36")] })), rough: Some(Field::Num(0.28)), metal: Some(Field::Num(0.)), height: Some(n(Kind::Fbm, 0.003, 63) * 2e-4), ..Default::default() }];
    let wet = if caged { let mut wet = wet; wet.push(Layer { color: one(if red { [0.72, 0.38, 0.35] } else { blood }), rough: Some(Field::Num(0.18)), mask: Some(near(both(f.eye), 2.2 * cm).step(0., 0.02)), ..Default::default() }); wet } else { wet };
    // Each lock is a part of its own, so its strands run the way it lies.
    let strands = |size: f64, s: u32| Field::Noise(Pattern { stretch: [36., 1., 1.], octaves: 2, seed: k.seed + s, ..Pattern::new(Kind::Fibres, size) });
    let fine = strands(0.0026, 71) * 0.55 + strands(0.009, 72) * 0.45;
    let g = k.hair;
    let hair = vec![
        tiled("hair", Layer { color: Some(Paint::Ramp(fine.clone().step(0.2, 0.8), vec![g.map(|x| x * 0.42), g, to(g.map(|x| (x * 1.5).min(1.)), [0.8, 0.7, 0.55], 0.04)])), rough: Some(fine.clone() * -0.12 + Field::Num(0.62)), metal: Some(Field::Num(0.)), height: Some(fine * 3e-4), ..Default::default() }),
        Layer { color: one([0.45, 0.42, 0.40]), multiply: true, mask: Some(Field::Cavity(0.02) * 0.8), ..Default::default() },
    ];
    // A tusk is yellow, brown where it comes out between the lips, and scratched along.
    let tusk = crate::rig::human::brute::of(&r.kind).map(|_| {
        let c = h("#cdb98c");
        let long = Field::Noise(Pattern { stretch: [1., 1., 7.], octaves: 4, seed: k.seed + 64, ..Pattern::new(Kind::Fbm, 0.010) });
        let root = near(both([f.mouth[0][0] * 0.68, f.mouth[1][1], f.mouth[1][2]]), 2.6 * cm);
        ("Tusk", vec![
            Layer { color: Some(Paint::Ramp(long.clone(), vec![c.map(|x| x * 0.55), c, to(c, [1.; 3], 0.25)])), rough: Some(long.clone() * 0.2 + Field::Num(0.24)), metal: Some(Field::Num(0.)), height: Some(long.clone() * 3e-4), ..Default::default() },
            Layer { color: one([0.42, 0.27, 0.15]), multiply: true, mask: Some((root + (long - Field::Num(0.5)) * 0.4).step(0.35, 0.95) * 0.85), ..Default::default() },
        ])
    });
    Ok([("Skin", trunk), ("Head", head), ("Mouth", wet), ("Eye", eye), ("Teeth", teeth), ("Hair", hair)].into_iter().chain(tusk).map(|(n, layers)| (n.to_string(), Mat { layers })).collect())
}

/// More pixels where one looks: for the materials [`body`] paints.
pub const DENSE: [(&str, f64); 5] = [("Head", 3.6), ("Eye", 5.), ("Hair", 1.2), ("Teeth", 0.8), ("Mouth", 0.5)];

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn no_finger_wears_the_shorts() {
        for (kind, height, weight) in [("human", 1.8, 0.5), ("child", 1.2, 0.5), ("human", 1.65, 0.9), ("ogre", 2.6, 0.75), ("troll", 3., 0.4), ("orc", 2.1, 0.6)] {
            let r = HumanRecipe { height, weight, ..HumanRecipe::of(kind).unwrap() };
            let bones = r.bones().unwrap();
            let b = Bones(&bones);
            let worn = Under::new(&b, weight, true, r.weight > 1.25);
            for d in crate::rig::human::hand::digits(&r, &b) {
                for p in d.at { assert!(worn.at(p) < 0., "{kind}: {p:?} is under its shorts") }
            }
        }
    }
}
