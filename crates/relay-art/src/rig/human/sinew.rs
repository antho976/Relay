//! The body of a brute: no man's with more of everything, but bones, muscles and fat each a shape of
//! its own. A trunk that follows its bent back is the ribs; on it and on thin limbs lie the muscles,
//! from where they begin to where they end, so near each other that a furrow is left between two; over
//! them the bones that lie bare, and last the fat, which hangs and hides what is under it.
//!
//! A place is told by what it is on: `T` the trunk, so far down the back from the root of the neck
//! (metres on a body of 1.8 m); `A` the arm, `L` the leg, 0 to 1 along its upper bone and 1 to 2 along
//! its lower. Then degrees round it (0 in front, 90 outside, 180 behind), and in millimetres how far off
//! the skin its middle lies, half its width and half its thickness.

use super::body::{scale, Bones, Make};
use super::brute::Brute;
use super::build::HumanRecipe;
use super::field::{Field, Limb, Node, Part, Path, Piece, Ring, Shape, What};
use super::muscle::{skin, Axis, ARM, LEG};
use relay_mesh::math::{add, cross, len, lerp, mul, sub, unit, V3};

#[derive(Debug, Clone, Copy, PartialEq)]
enum On { T, A, L }
use On::{A, L, T};

type Row = (On, f32, f32, f32, f32, f32);

/// What a muscle is held to: how far strength brings it out, and how far fat hides it.
#[derive(Debug, Clone, Copy, PartialEq)]
enum Of { Muscle, Bone }
use Of::{Bone, Muscle};

/// The muscles of the trunk, the deepest first.
const TRUNK: [(Of, &[Row]); 25] = [
    // The two cords beside the spine.
    (Muscle, &[(T, 0.06, 166., -2., 24., 14.), (T, 0.18, 165., 2., 30., 18.), (T, 0.32, 163., 4., 36., 22.), (T, 0.43, 163., 2., 32., 18.), (T, 0.52, 167., -8., 20., 10.)]),
    // The broad one of the back: from the small of it, round the ribs, up into the armpit.
    (Muscle, &[(T, 0.40, 160., -8., 24., 8.), (T, 0.33, 146., -2., 46., 14.), (T, 0.26, 126., 7., 62., 22.), (T, 0.19, 110., 14., 58., 30.), (T, 0.13, 102., 12., 44., 28.), (A, 0.16, -100., -10., 24., 16.)]),
    // The slabs of the flank down to the hip's rim.
    (Muscle, &[(T, 0.25, 82., -8., 26., 8.), (T, 0.32, 74., 0., 48., 15.), (T, 0.39, 76., 3., 52., 19.), (T, 0.455, 84., 1., 40., 17.), (T, 0.49, 92., -10., 20., 8.)]),
    // The belly's columns, in four steps.
    (Muscle, &[(T, 0.225, 15., -4., 34., 9.), (T, 0.250, 15., 0., 38., 14.), (T, 0.275, 15., -4., 34., 9.)]),
    (Muscle, &[(T, 0.285, 15., -4., 34., 9.), (T, 0.310, 15., 0., 38., 14.), (T, 0.335, 15., -4., 34., 9.)]),
    (Muscle, &[(T, 0.345, 14., -4., 34., 9.), (T, 0.372, 14., 0., 38., 14.), (T, 0.400, 14., -4., 34., 9.)]),
    (Muscle, &[(T, 0.41, 13., -4., 34., 10.), (T, 0.46, 11., -2., 34., 12.), (T, 0.53, 8., -8., 20., 8.)]),
    // Fingers of the ribs' own muscle, between the flank and the broad one.
    (Muscle, &[(T, 0.165, 88., -5., 13., 8.), (T, 0.185, 76., 3., 15., 10.), (T, 0.205, 62., -5., 10., 6.)]),
    (Muscle, &[(T, 0.200, 88., -5., 13., 8.), (T, 0.220, 75., 3., 15., 10.), (T, 0.240, 60., -5., 10., 6.)]),
    (Muscle, &[(T, 0.235, 88., -5., 13., 8.), (T, 0.255, 75., 2., 15., 10.), (T, 0.272, 60., -5., 10., 6.)]),
    // On the blade: the two that turn the arm, and the thick one under them.
    (Muscle, &[(T, 0.155, 152., -4., 22., 10.), (T, 0.125, 142., 4., 34., 17.), (T, 0.090, 128., 4., 28., 16.), (A, 0.08, 150., -8., 18., 10.)]),
    (Muscle, &[(T, 0.200, 145., -5., 18., 10.), (T, 0.175, 132., 6., 28., 19.), (T, 0.140, 118., 4., 24., 18.), (A, 0.14, -150., -10., 18., 12.)]),
    // The thick sheet between the blade's corner and the broad one, or there is a pit at each side of the spine.
    (Muscle, &[(T, 0.15, 152., -5., 28., 12.), (T, 0.20, 150., -2., 40., 16.), (T, 0.25, 150., -2., 42., 16.), (T, 0.31, 154., -6., 32., 11.)]),
    // The hood: down the spine, over the blade, and thick from the neck to the shoulder's point.
    (Muscle, &[(T, 0.30, 176., -6., 12., 6.), (T, 0.20, 170., 0., 26., 10.), (T, 0.11, 160., 4., 42., 15.), (T, 0.062, 148., 4., 44., 18.), (T, 0.046, 128., 0., 34., 16.), (A, -0.04, 130., -8., 20., 12.)]),
    // The breast: from the collar bone, and the slab from the breast bone, folded under into the arm.
    (Muscle, &[(T, 0.075, 12., -8., 24., 10.), (T, 0.085, 30., 2., 34., 18.), (T, 0.090, 50., 4., 34., 20.), (A, 0.12, 20., -6., 24., 16.), (A, 0.34, 40., -10., 10., 8.)]),
    (Muscle, &[(T, 0.146, 9., -5., 46., 15.), (T, 0.150, 24., 9., 60., 28.), (T, 0.138, 42., 14., 56., 34.), (T, 0.115, 60., 8., 40., 30.), (A, 0.22, -10., -10., 18., 14.)]),
    // The shoulder's three heads, to one place on the arm's outside.
    (Muscle, &[(A, -0.10, 170., -8., 20., 12.), (A, 0.06, 148., 6., 30., 20.), (A, 0.24, 122., 5., 26., 18.), (A, 0.46, 92., -6., 11., 8.)]),
    (Muscle, &[(A, -0.10, 26., -8., 20., 12.), (A, 0.06, 36., 6., 30., 20.), (A, 0.24, 56., 5., 25., 18.), (A, 0.46, 78., -6., 11., 8.)]),
    (Muscle, &[(A, -0.13, 92., -4., 24., 12.), (A, 0.04, 92., 11., 32., 22.), (A, 0.22, 88., 10., 27., 21.), (A, 0.40, 86., 2., 15., 12.), (A, 0.52, 85., -8., 9., 7.)]),
    // The collar bone, a rod bent twice, to the shoulder's point; the ridge of the blade that meets it.
    (Bone, &[(T, 0.052, 7., 0., 12., 11.), (T, 0.048, 22., 5., 9., 9.), (T, 0.040, 42., 6., 9., 9.), (T, 0.030, 64., 5., 10., 9.), (A, -0.09, 60., 3., 12., 9.)]),
    (Bone, &[(T, 0.105, 158., -2., 11., 8.), (T, 0.080, 144., 4., 11., 10.), (T, 0.056, 128., 6., 12., 10.), (A, -0.09, 116., 4., 14., 9.)]),
    // The blade's edge by the spine, down to its corner.
    (Bone, &[(T, 0.090, 160., -3., 10., 7.), (T, 0.140, 157., 4., 11., 9.), (T, 0.195, 151., 6., 12., 10.), (T, 0.215, 144., -3., 9., 7.)]),
    // The arch of the ribs.
    (Bone, &[(T, 0.205, 8., -4., 10., 7.), (T, 0.235, 25., 1., 11., 9.), (T, 0.285, 46., 1., 12., 9.), (T, 0.330, 68., -6., 10., 7.)]),
    // The rim of the hip, from its point round to the back.
    (Bone, &[(T, 0.470, 44., -4., 11., 8.), (T, 0.452, 58., 5., 14., 11.), (T, 0.435, 84., 3., 13., 9.), (T, 0.435, 116., 0., 12., 8.), (T, 0.455, 146., -5., 10., 6.)]),
    // The ribs' own bow under the armpit, on one with nothing over it.
    (Bone, &[(T, 0.150, 100., -6., 9., 6.), (T, 0.175, 82., 1., 9., 7.), (T, 0.205, 58., 0., 9., 7.), (T, 0.215, 34., -5., 8., 6.)]),
];

/// What lies bare on the limbs, or bends them.
const BARE: [&[Row]; 11] = [
    // What fills the hollow of the knee between the thigh's cords and the calf's heads.
    &[(L, 0.70, 180., -5., 22., 9.), (L, 0.82, 180., -2., 30., 13.), (L, 0.94, 180., -1., 34., 14.), (L, 1.06, 180., -2., 28., 12.), (L, 1.16, 180., -6., 18., 8.)],
    // What is over the hip's joint, from the rim down on to the thigh: the one beside, and the seat's edge behind it.
    &[(T, 0.400, 90., -9., 36., 12.), (T, 0.450, 92., -9., 44., 13.), (T, 0.500, 94., -11., 46., 14.), (L, 0.16, 92., -10., 42., 12.), (L, 0.36, 88., -8., 26., 9.)],
    &[(T, 0.430, 126., -8., 32., 12.), (T, 0.485, 128., -7., 42., 14.), (T, 0.530, 130., -9., 44., 14.), (L, 0.20, 130., -7., 34., 13.)],
    // The seam of the calf, and what fills the arm behind between its heads.
    &[(L, 1.02, 180., -4., 22., 8.), (L, 1.16, 180., -1., 26., 10.), (L, 1.32, 180., 0., 26., 11.), (L, 1.48, 180., 0., 22., 10.), (L, 1.66, 180., -3., 12., 8.)],
    &[(A, 0.22, 166., -4., 18., 8.), (A, 0.42, 166., -1., 22., 9.), (A, 0.62, 168., -1., 20., 8.), (A, 0.84, 174., -4., 14., 7.)],
    // The elbow: its point behind, its two sides.
    &[(A, 0.93, 182., -6., 14., 10.), (A, 1.00, 181., 6., 14., 13.), (A, 1.06, 180., 1., 12., 10.), (A, 1.20, 176., -5., 8., 6.)],
    &[(A, 0.93, 268., -4., 12., 8.), (A, 0.985, 266., 4., 13., 10.), (A, 1.03, 262., -5., 10., 7.)],
    &[(A, 0.90, 100., -5., 11., 8.), (A, 0.985, 100., 1., 12., 9.), (A, 1.05, 100., -5., 10., 7.)],
    // The knee: its cap, the band down from it, the shin's knob and edge.
    &[(L, 0.945, 0., -5., 20., 9.), (L, 0.985, 0., 5., 26., 14.), (L, 1.025, 0., 0., 21., 11.), (L, 1.07, 0., -4., 13., 8.), (L, 1.11, -2., 2., 15., 10.), (L, 1.18, -5., -4., 11., 7.)],
    &[(L, 0.90, -90., -6., 20., 9.), (L, 0.975, -90., 3., 25., 13.), (L, 1.06, -88., -6., 18., 9.)],
    &[(L, 0.90, 88., -6., 18., 9.), (L, 0.98, 88., 1., 22., 11.), (L, 1.06, 100., -3., 15., 9.)],
];

/// The middle of a trunk along its bent back, and how it is turned: `d` metres (of 1.8) below the neck's root.
pub struct Spine { at: Vec<(f32, V3)>, pub s: f32 }

impl Spine {
    pub fn new(b: &Bones) -> Spine {
        let s = scale(b);
        let bones = ["neck_01", "spine_05", "spine_04", "spine_03", "spine_02", "spine_01", "pelvis"].map(|n| b.at(n));
        let mut far = 0.;
        let mut at = vec![(0., bones[0])];
        for w in bones.windows(2) { far += len(sub(w[1], w[0])) / s; at.push((far, w[1])) }
        // Past the hips it goes on straight down, past the neck as the neck begins.
        at.push((far + 0.20, add(bones[6], [0., 0., -0.20 * s])));
        at.insert(0, (-0.10, add(bones[0], mul(unit(sub(bones[0], bones[1])), 0.10 * s))));
        Spine { at, s }
    }

    fn mid(&self, d: f32) -> V3 {
        let k = self.at.windows(2).position(|w| d <= w[1].0).unwrap_or(self.at.len() - 2);
        let (a, b) = (self.at[k], self.at[k + 1]);
        lerp(a.1, b.1, (d - a.0) / (b.0 - a.0))
    }

    /// Smooth: the mean of what is a hand's width about it. With the way up along the back.
    pub fn on(&self, d: f32) -> (V3, V3) {
        let p = [-0.045, -0.015, 0.015, 0.045].map(|k| self.mid(d + k));
        (mul(p.iter().fold([0.; 3], |a, p| add(a, *p)), 0.25), unit(sub(self.mid(d - 0.06), self.mid(d + 0.06))))
    }

    /// Which way out of it so many degrees round are.
    fn way(&self, d: f32, degrees: f32) -> V3 {
        let up = self.on(d).1;
        let ahead = cross(up, [1., 0., 0.]);
        let (sn, cs) = degrees.to_radians().sin_cos();
        unit([sn, -ahead[1].abs() * cs, if ahead[1] < 0. { ahead[2] * cs } else { -ahead[2] * cs }])
    }

    /// How far along the back the middle at a height is.
    pub fn at_height(&self, z: f32) -> V3 {
        let k = self.at.windows(2).position(|w| z >= w[1].1[2]).unwrap_or(self.at.len() - 2);
        let (a, b) = (self.at[k].1, self.at[k + 1].1);
        lerp(a, b, ((z - a[2]) / (b[2] - a[2]).min(-1e-6)).clamp(0., 1.))
    }
}

fn ring(at: f32, r: [f32; 4], off: [f32; 2]) -> Ring { Ring { at, r, off, square: 2. } }

/// All of it below the head.
pub fn pieces(h: &HumanRecipe, b: &Bones, x: &Brute) -> Vec<Piece> {
    let sp = Spine::new(b);
    let s = sp.s;
    let (mus, wt, old) = (h.muscle as f32, h.weight as f32, h.old());
    let heavy = ((wt - 0.5) * 2.).clamp(0., 1.);
    let lean = ((0.5 - wt) * 2.).max(0.);
    // How far a muscle stands out of the bone, and a bone out of the flesh.
    let swell = (0.62 + 0.62 * mus) * (1. - 0.12 * old);
    let bulk = 1. + (mus - 0.5) * 0.30;
    let bare = (1. - 0.20 * heavy) * (1. + 0.35 * lean);
    // Fat fills the furrows.
    let soft = (0.0165 + 0.0080 * heavy) * s;
    let (sh, hip) = (h.shoulders as f32, h.hips as f32);
    let mut m = Make { pieces: Vec::new(), part: Part::Trunk };
    let v = |x: f32, y: f32, z: f32| -> V3 { [x * s, y * s, z * s] };
    let (neck, head, arm) = (b.at("neck_01"), b.at("head"), b.at("upperarm_l"));

    // ---- the ribs, the loins and the hips: wide, back, front
    let wide = 0.55 + 0.45 * sh;
    let deep = 0.4 + 0.6 * wide;
    let loin = 1. - 0.18 * (1. - 0.8 * heavy) * (sh - 1.).max(0.);
    let rows: [(f32, f32, f32, f32); 10] = [
        (-0.03, 0.066, 0.060, 0.050), (0.03, 0.104, 0.078, 0.066), (0.09, 0.136, 0.094, 0.096), (0.16, 0.148, 0.098, 0.114), (0.24, 0.146, 0.088, 0.116),
        (0.32, 0.132 * loin, 0.074, 0.100), (0.40, 0.132 * loin, 0.074, 0.092), (0.48, 0.134, 0.088, 0.088), (0.55, 0.120, 0.092, 0.076), (0.61, 0.092, 0.070, 0.056),
    ];
    let nodes: Vec<Node> = rows.iter().map(|(d, w, back, front)| {
        let low = ((d - 0.30) / 0.18).clamp(0., 1.);
        let w = w * (wide * (1. - low) + hip * 1.04 * low) * (1. + 0.10 * heavy) * s;
        let k = deep * (1. + 0.08 * heavy) * s;
        Node { at: sp.on(*d).0, r: [w, w, back * k, front * k], square: 2.25 }
    }).collect();
    let over: Vec<V3> = rows.iter().map(|r| sp.way(r.0, 180.)).collect();
    m.put(Shape::Path(Box::new(Path::laid(&nodes, &over, [0.05 * s, 0.04 * s]))), What::Join(0.02 * s), false);
    // The hump: what holds the head up from behind.
    if x.hump > 0. {
        let (p, r) = (add(sp.on(0.085).0, mul(sp.way(0.085, 180.), 0.045 * s)), x.hump);
        m.egg(add(p, v(0.045 * wide, 0., 0.)), v(0.070 * wide + 0.3 * r, 0.050 + 0.75 * r, 0.085 + 0.7 * r), [35., 0., 0.], 0.07 * s, true);
    }

    // ---- the neck, thick and short, out of the hump to under the skull
    let masc = h.masc as f32;
    let up = sub(head, neck);
    let nk = len(up);
    let thick = (0.047 + 0.012 * masc) * (0.8 + 0.2 * h.head.min(1.4) as f32) * (1. + (mus - 0.5) * 0.3 + 0.10 * heavy * (1.5 - x.neck).clamp(0., 0.5) * 2.) * s * x.neck;
    let rings = [(-0.10 * s, 0.85), (-0.05 * s, 1.12), (0., 1.10), (nk * 0.5, 1.0), (nk, 0.98), (nk + 0.05 * s, 0.98)].map(|(at, k)| {
        // The girth of such a neck is behind and beside it: before, its throat goes in under the jaw, or the jaw would stand in a collar.
        let throat = 1. + ((1.14 / x.neck).min(1.) - 1.) * ((at + 0.02 * s) / (0.5 * nk + 0.02 * s)).clamp(0., 1.);
        ring(at, [thick * k, thick * k, thick * k * 1.02 * throat, thick * k * 1.04], [0.; 2])
    });
    m.put(Shape::Limb(Box::new(Limb::new(add(neck, v(0., -0.004, 0.)), add(up, v(0., 0.014, 0.)), [-1., 0., 0.], &rings, [0.04 * s, 0.03 * s]))), What::Join(0.045 * s), false);
    if x.slope > 0. {
        let r = x.slope;
        m.bar(add(lerp(neck, head, 0.75), v(0.030, 0.022, 0.)), add(arm, v(-0.050, 0.010, 0.026)), (0.024 + 0.30 * r) * s, (0.030 + 0.20 * r) * s, 0.05 * s, true);
    }
    // What carries the arm: from the ribs' top out to its joint, before and behind.
    let top = sp.on(0.075).0;
    m.bar([0.30 * arm[0], top[1] - 0.030 * s, top[2] - 0.005 * s], add(arm, v(-0.020, 0.010, -0.004)), 0.056 * s, 0.040 * s * x.arm[0].sqrt(), 0.05 * s, true);
    m.bar([0.35 * arm[0], top[1] + 0.045 * s, top[2] - 0.010 * s], add(arm, v(-0.018, 0.016, 0.)), 0.052 * s, 0.040 * s * x.arm[0].sqrt(), 0.05 * s, true);
    let core = m.pieces.len();

    // ---- seat, legs
    let (thigh, knee, ankle) = (b.at("thigh_l"), b.at("calf_l"), b.at("foot_l"));
    let pelvis = b.at("pelvis");
    m.egg([thigh[0] * 0.84, pelvis[1] + 0.050 * s, thigh[2] - 0.010 * s], v(0.082 * hip, 0.076 * (0.9 + 0.2 * mus) + 0.012 * heavy, 0.094), [14., 0., 0.], 0.030 * s, true);
    m.part = Part::Leg;
    let lg = bulk * hip.sqrt();
    let leg = |a: V3, bb: V3, rings: &[(f32, [f32; 4], [f32; 2])], girth: f32| -> Limb {
        let l = len(sub(bb, a));
        let k = girth * (s * 0.8 + 0.2 * l / 0.42);
        let r: Vec<Ring> = rings.iter().map(|(t, r, o)| ring(t * l, r.map(|x| x * k), o.map(|x| x * k))).collect();
        Limb::new(a, sub(bb, a), [1., 0., 0.], &r, [0.045 * s, 0.03 * s])
    };
    m.put(Shape::Limb(Box::new(leg(thigh, knee, &[
        (-0.12, [0.034, 0.046, 0.050, 0.044], [0., 0.]), (0.0, [0.046, 0.060, 0.066, 0.062], [0., 0.]), (0.14, [0.054, 0.062, 0.076, 0.072], [-0.002, 0.003]), (0.30, [0.060, 0.060, 0.073, 0.068], [-0.002, 0.004]),
        (0.50, [0.059, 0.055, 0.065, 0.058], [0., 0.004]), (0.72, [0.047, 0.047, 0.052, 0.046], [0., 0.002]), (0.88, [0.042, 0.043, 0.045, 0.040], [0., 0.]), (1.0, [0.041, 0.043, 0.042, 0.038], [0., 0.002]), (1.05, [0.039, 0.041, 0.039, 0.036], [0., 0.002]),
    ], 1.08 * lg * x.leg[0]))), What::Join(0.030 * s), true);
    let end = sp.on(0.575).0;
    m.egg([0., end[1] - 0.004 * s, end[2]], v(0.060, 0.062, 0.062), [0.; 3], 0.040 * s, false);
    m.put(Shape::Limb(Box::new(leg(knee, ankle, &[
        (-0.04, [0.039, 0.041, 0.039, 0.036], [0., 0.002]), (0.05, [0.039, 0.040, 0.037, 0.038], [0., 0.]), (0.18, [0.042, 0.041, 0.035, 0.044], [0., 0.]), (0.32, [0.041, 0.040, 0.034, 0.045], [0., 0.]),
        (0.52, [0.035, 0.034, 0.031, 0.037], [0., 0.]), (0.72, [0.028, 0.028, 0.028, 0.030], [0., 0.]), (0.90, [0.026, 0.028, 0.027, 0.029], [0., -0.002]), (1.0, [0.030, 0.032, 0.030, 0.034], [0., -0.004]), (1.06, [0.030, 0.032, 0.030, 0.034], [0., -0.004]),
    ], 1.08 * lg * x.leg[1]))), What::Join(0.016 * s), true);
    super::foot::foot(&mut m, h, b, s);

    // ---- arms
    m.part = Part::Arm;
    let (elbow, wrist) = (b.at("lowerarm_l"), b.at("hand_l"));
    let out = [std::f32::consts::FRAC_1_SQRT_2, 0., std::f32::consts::FRAC_1_SQRT_2];
    let ab = bulk * (1. + 0.12 * masc);
    let limb = |a: V3, bb: V3, rings: &[(f32, [f32; 4])], girth: f32| -> Limb {
        let l = len(sub(bb, a));
        let k = girth * (s * 0.6 + 0.4 * l / 0.28);
        let r: Vec<Ring> = rings.iter().map(|(t, r)| ring(t * l, r.map(|x| x * k), [0.; 2])).collect();
        Limb::new(a, sub(bb, a), out, &r, [0.030 * s, 0.02 * s])
    };
    m.put(Shape::Limb(Box::new(limb(arm, elbow, &[
        (-0.04, [0.034, 0.040, 0.040, 0.038]), (0.10, [0.037, 0.040, 0.041, 0.040]), (0.30, [0.035, 0.037, 0.037, 0.037]), (0.55, [0.031, 0.032, 0.033, 0.033]), (0.78, [0.029, 0.030, 0.030, 0.030]), (0.92, [0.030, 0.031, 0.028, 0.028]), (1.03, [0.029, 0.031, 0.027, 0.027]),
    ], 1.12 * ab * x.arm[0]))), What::Join(0.040 * s), true);
    // What makes a forearm thick ends in sinew: its wrist is bone, and the hand stands off it.
    let narrow = x.arm[1].powf(-0.38);
    m.put(Shape::Limb(Box::new(limb(elbow, wrist, &[
        (-0.05, [0.029, 0.030, 0.027, 0.027]), (0.08, [0.029, 0.029, 0.029, 0.028]), (0.22, [0.028, 0.028, 0.030, 0.028]), (0.42, [0.0255, 0.0255, 0.029, 0.027]), (0.68, [0.021, 0.021, 0.026, 0.025]), (0.90, [0.0185, 0.0185, 0.0265, 0.0255].map(|r| r * narrow)), (1.0, [0.0180, 0.0180, 0.0265, 0.0260].map(|r| r * narrow)), (1.05, [0.0175, 0.0180, 0.0265, 0.0260].map(|r| r * narrow)),
    ], 1.05 * ab * x.arm[1]))), What::Join(0.016 * s), true);
    super::hand::hand(&mut m, h, b, ab * (0.4 + 0.6 * x.arm[1]));

    // ---- the muscles, each found from the bones out
    let trunk = Field::new(m.pieces[..core].to_vec());
    let of = |p: Part| Field::new(m.pieces.iter().filter(|q| q.part == p && !q.left_out()).cloned().collect());
    let (arms, legs) = (of(Part::Arm), of(Part::Leg));
    let (ax, lx) = (Axis::new(arm, elbow, wrist, out), Axis::new(thigh, knee, ankle, [1., 0., 0.]));
    let size = |on: On, t: f32| match on {
        T => s,
        A => s * x.arm[usize::from(t > 1.)] * ab * 0.92,
        L => s * x.leg[usize::from(t > 1.)] * lg * 0.94,
    };
    let place = |on: On, t: f32, g: f32| -> Option<(V3, V3)> {
        let (from, way, f, most) = match on {
            T => (sp.on(t).0, sp.way(t, g), &trunk, 0.40),
            A => (ax.at(t), ax.way(t, g), &arms, 0.16),
            L => (lx.at(t), lx.way(t, g), &legs, 0.20),
        };
        // Where a limb begins, it is as thick as it is a little further on.
        skin(f, from, way, most * s).map(|d| (add(from, mul(way, d)), way))
    };
    let lay = |m: &mut Make, rows: &[Row], of: Of, part: Part| {
        let grow = if of == Muscle { swell } else { bare };
        let mut nodes: Vec<Node> = Vec::with_capacity(rows.len());
        let mut over: Vec<V3> = Vec::with_capacity(rows.len());
        for (on, t, g, off, w, thick) in rows.iter().copied() {
            let Some((at, way)) = place(on, t, g) else { continue };
            let k = 0.001 * size(on, t);
            // Its bed stays where it is, so that a weak one is thin and not afloat.
            let (w, thick, off) = (w * k * (0.8 + 0.2 * grow), thick * k * (0.35 + 0.65 * grow), (off - thick * 0.55 * (1. - grow.min(1.3))) * k);
            nodes.push(Node { at: add(at, mul(way, off)), r: [w, w, thick, thick], square: 2. });
            over.push(way);
        }
        if nodes.len() < 3 { return }
        // On a limb half as thick again the furrows are as much wider, and are filled as much more, or they are cracks.
        let big = (rows.iter().map(|r| size(r.0, r.1) / s).sum::<f32>() / rows.len() as f32).clamp(1., 1.6);
        // But at the fork, where the two thighs lie against each other and the belly.
        let fork = rows.iter().any(|(on, t, g, ..)| *on == L && *t < 0.16 && g.to_radians().sin() < -0.35);
        let big = if fork { 1. } else { 1. + (big - 1.) * (1. - 0.8 * heavy) };
        let ends = [nodes[0].r[0], nodes[nodes.len() - 1].r[0]].map(|x| 0.8 * x);
        m.part = part;
        m.put(Shape::Path(Box::new(Path::laid(&nodes, &over, ends))), What::Join(soft * big), true);
    };
    let mut made = Make { pieces: Vec::new(), part: Part::Trunk };
    for (table, on, part) in [(&ARM[..], A, Part::Arm), (&LEG[..], L, Part::Leg)] {
        for (i, (line, high)) in table.iter().enumerate() {
            // Furrows come by themselves; the shoulder's three and what is bone have rows of their own.
            if on == A && i < 3 || on == L && ((9..16).contains(&i) || i > 22) { continue }
            // What is a furrow on a person is the thin sheet at the bottom of one here, so that none goes down to the bone.
            if *high <= 0. { lay(&mut made, &line.iter().map(|[t, g, w, _]| (on, *t, *g, -3., w * 1.5, 7.)).collect::<Vec<_>>(), Bone, part); continue }
            let rows: Vec<Row> = line.iter().map(|[t, g, w, proud]| (on, *t, *g, { let high = high.min(7.5); high * (1.7 * proud - 0.8) }, w * 1.05, high.min(7.5) * (0.9 + 0.6 * proud))).collect();
            lay(&mut made, &rows, Muscle, part);
        }
    }
    for (of, rows) in TRUNK { lay(&mut made, rows, of, if rows[0].0 == A { Part::Arm } else { Part::Trunk }) }
    for rows in BARE { lay(&mut made, rows, Bone, if rows[0].0 == A { Part::Arm } else { Part::Leg }) }
    m.pieces.extend(made.pieces);
    m.part = Part::Trunk;
    // On a heavy one the breast hangs, with a fold under it.
    if heavy > 0.1 {
        if let Some((p, w)) = place(T, 0.158, 30.) { m.egg(add(p, mul(w, 0.008 * heavy * s)), v(0.082 * wide, 0.034 + 0.022 * heavy, 0.060 + 0.014 * heavy), [18., 0., -20.], 0.055 * s, true) }
    }
    // The spine's own points, down between the two blades: broad and low, for a mesh makes a torn crest of small ones.
    for i in 0..9 {
        let d = -0.01 + 0.031 * i as f32;
        if let Some((p, _)) = place(T, d, 180.) { let r = 0.019 * bare * (1. - 0.05 * i as f32); m.egg(add(p, mul(sp.way(d, 180.), -0.006 * s * bare)), v(r, r * 0.9, r * 1.1), [0.; 3], 0.022 * s, false) }
    }
    // ---- the gut: it hangs from under the ribs over whatever holds the breeches up
    if x.gut > 0. {
        let g = x.gut * (0.55 + 0.45 * wt.min(1.4));
        let (p, w) = (sp.on(0.385).0, 0.105 * hip);
        m.egg([0.028 * s, p[1] - (0.030 + 0.42 * g) * s, p[2] - 0.020 * s], v(w + 0.32 * g, 0.064 + 1.02 * g, 0.105 + 0.36 * g), [-6., 0., 0.], 0.030 * s, true);
        m.egg([0.036 * s, p[1] - (0.040 + 0.66 * g) * s, p[2] - (0.070 + 0.25 * g) * s], v(w - 0.005 + 0.32 * g, 0.045 + 0.72 * g, 0.066 + 0.34 * g), [10., 0., 0.], 0.024 * s, true);
        m.raise([0., p[1] - (0.09 + 1.36 * g) * s, p[2] - 0.075 * s], v(0.016, 0.05, 0.020), [0.; 3], -0.020 * s, false);
    }
    m.ridge(&[[0., pelvis[1] + 0.120 * s, pelvis[2] - 0.030 * s], [0., pelvis[1] + 0.115 * s, pelvis[2] - 0.115 * s]], 0.026 * s, -0.026 * s, false);
    m.pieces
}
