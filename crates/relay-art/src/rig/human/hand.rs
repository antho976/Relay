//! A hand as it is under its skin: a palm hollow between two mounds, knuckles in an arc, fingers of
//! three bones with bony joints and soft pads between, a thumb that grows from the wrist's side
//! turned a quarter from them, the webs between, tendons, nails. Metres on a hand whose palm is
//! 8.55 cm from wrist to middle knuckle.

use super::body::{Bones, Make, Nail};
use super::build::HumanRecipe;
use super::field::{Limb, Part, Ring, Shape, What};
use relay_mesh::math::{add, cross, dot, len, lerp, mul, sub, unit, V3};

pub const NAMES: [&str; 5] = ["thumb", "index", "middle", "ring", "pinky"];

/// Where each digit's three joints are at rest: along the hand, toward the little finger, out of its back.
/// The knuckles lie in an arc both ways, and the fingers fan a little from them.
const KNUCKLE: [V3; 5] = [[0.0170, -0.0190, -0.0050], [0.0845, -0.0268, -0.0010], [0.0853, -0.0045, 0.0010], [0.0805, 0.0165, -0.0006], [0.0725, 0.0350, -0.0042]];
const LONG: [[f32; 3]; 5] = [[0.0446, 0.0334, 0.0262], [0.0405, 0.0245, 0.0238], [0.0445, 0.0280, 0.0248], [0.0415, 0.0265, 0.0246], [0.0330, 0.0195, 0.0216]];
/// Degrees each points aside, and how thick it is beside the first finger.
const FAN: [f32; 5] = [0., -5., -1., 3.5, 9.];
const THICK: [f32; 5] = [1.18, 1.0, 1.03, 0.97, 0.85];

/// The hand's own directions: on from the wrist, across to the little finger, out of its back.
pub struct Frame {
    pub wrist: V3,
    pub long: V3,
    pub side: V3,
    pub up: V3,
    pub k: f32,
}

impl Frame {
    pub fn new(b: &Bones) -> Frame {
        let wrist = b.at("hand_l");
        let mut f = Frame::of(wrist, b.at("lowerarm_l"), 1.);
        f.k = len(sub(b.at("middle_01_l"), wrist)) / 0.0855;
        f
    }

    fn of(wrist: V3, elbow: V3, k: f32) -> Frame {
        let long = unit(sub(wrist, elbow));
        let out = [std::f32::consts::FRAC_1_SQRT_2, 0., std::f32::consts::FRAC_1_SQRT_2];
        let up = unit(sub(out, mul(long, dot(out, long))));
        let side = cross(up, long);
        Frame { wrist, long, side: if side[1] < 0. { mul(side, -1.) } else { side }, up, k }
    }

    pub fn at(&self, p: V3) -> V3 {
        add(self.wrist, self.way(mul(p, self.k)))
    }

    pub fn way(&self, p: V3) -> V3 {
        add(mul(self.long, p[0]), add(mul(self.side, p[1]), mul(self.up, p[2])))
    }

    /// A place, in the hand's own metres.
    pub fn of_place(&self, p: V3) -> V3 {
        let d = mul(sub(p, self.wrist), 1. / self.k);
        [dot(d, self.long), dot(d, self.side), dot(d, self.up)]
    }
}

/// Where the joints of a left hand's digits are, thumb first, for a hand `k` times the usual.
pub fn joints(wrist: V3, elbow: V3, k: f32) -> [[V3; 3]; 5] {
    let f = Frame::of(wrist, elbow, k);
    std::array::from_fn(|i| {
        let a = KNUCKLE[i];
        let mut p = a;
        let mut out = [f.at(a); 3];
        for j in 0..2 {
            let d = if i == 0 {
                [[0.0330, -0.0265, -0.0140], [0.0275, -0.0150, -0.0115]][j]
            } else {
                // They rest a little curled, each bone more than the last.
                let (s, c) = FAN[i].to_radians().sin_cos();
                let curl = [0.14 + 0.02 * i as f32, 0.40 + 0.03 * i as f32][j];
                [c, s, -curl]
            };
            p = add(p, mul(unit(d), LONG[i][j]));
            out[j + 1] = f.at(p);
        }
        out
    })
}

/// A digit: its joints, its end, and the way its nail looks.
pub struct Digit {
    pub at: [V3; 4],
    pub nail: V3,
    /// How thick it is, beside a first finger of the usual hand.
    pub thick: f32,
}

pub fn digits(h: &HumanRecipe, b: &Bones) -> [Digit; 5] {
    let f = Frame::new(b);
    let slim = (0.885 + 0.115 * h.masc as f32) * (0.95 + 0.05 * h.muscle as f32 + 0.05 * (h.weight.min(1.4) as f32 - 0.5)) * (1. + 0.07 * h.young()) * if super::brute::of(&h.kind).is_some() { 1.15 } else { 1. };
    std::array::from_fn(|i| {
        let j: [V3; 3] = std::array::from_fn(|n| b.at(&format!("{}_0{}_l", NAMES[i], n + 1)));
        let d = unit(add(unit(sub(j[2], j[1])), mul(f.up, if i == 0 { 0. } else { -0.10 })));
        // A thumb looks across the palm, a quarter turned from the fingers.
        let nail = if i == 0 { f.way([0., -0.86, 0.60]) } else { f.up };
        Digit { at: [j[0], j[1], j[2], add(j[2], mul(d, LONG[i][2] * f.k * (0.96 + 0.04 * h.masc as f32)))], nail, thick: THICK[i] * slim * f.k }
    })
}

fn off(d: V3, n: V3) -> V3 {
    unit(sub(d, mul(n, dot(d, n))))
}

/// A nail to each finger of the left hand.
pub fn nails(h: &HumanRecipe, b: &Bones) -> Vec<Nail> {
    digits(h, b).iter().enumerate().map(|(i, d)| {
        let way = unit(sub(d.at[3], d.at[2]));
        let up = off(d.nail, way);
        let t = len(sub(d.at[3], d.at[2]));
        // Where those are that its skin was modelled with.
        let (at, wide, long) = if super::body::moulded(h) { [(0.76, 0.0062, 0.255), (0.68, 0.0058, 0.265), (0.68, 0.0057, 0.255), (0.73, 0.0056, 0.245), (0.77, 0.0056, 0.215)][i] } else if i == 0 { (0.70, 0.0066, 0.31) } else { (0.70, 0.0057, 0.285) };
        Nail { at: add(d.at[2], mul(way, t * at)), way, up, wide: wide * d.thick, long: long * t }
    }).collect()
}

/// The hand's flesh, from the wrist on. `girth`: how thick its arm is beside the usual.
pub fn hand(m: &mut Make, h: &HumanRecipe, b: &Bones, girth: f32) {
    let f = Frame::new(b);
    let k = f.k;
    let (young, masc, fat) = (h.young(), h.masc as f32, (h.weight.min(1.4) as f32 - 0.5) * 2.);
    let slim = (0.90 + 0.10 * masc) * (0.82 + 0.18 * girth) * (1. + 0.05 * young);
    let bony = bony(h);
    // The knuckles of one that goes about hitting things.
    let bony = if super::brute::of(&h.kind).is_some() { bony.max(0.7) * 1.5 } else { bony };
    let at = |x: f32, y: f32, z: f32| f.at([x, y, z]);
    let ring = |t: f32, r: [f32; 4], o: [f32; 2], sq: f32| Ring { at: t * k, r: r.map(|x| x * k * slim), off: o.map(|x| x * k), square: sq };
    // The palm: back, inside, toward the little finger, toward the thumb.
    let side = f.side;
    let flip = dot(cross(f.long, f.up), side) < 0.;
    let wide = |little: f32, thumb: f32| if flip { [thumb, little] } else { [little, thumb] };
    let palm: Vec<Ring> = [
        (-0.006, 0.0165, 0.0185, 0.0262, 0.0262, 2.1),
        (0.010, 0.0150, 0.0185, 0.0272, 0.0268, 2.2),
        (0.030, 0.0135, 0.0165, 0.0325, 0.0275, 2.4),
        (0.052, 0.0125, 0.0145, 0.0378, 0.0315, 2.6),
        (0.070, 0.0115, 0.0135, 0.0398, 0.0352, 2.7),
        (0.082, 0.0095, 0.0125, 0.0390, 0.0350, 2.6),
    ].into_iter().map(|(t, back, front, little, thumb, sq)| { let [a, b] = wide(little, thumb); ring(t, [back, front, a, b], [0., 0.], sq) }).collect();
    m.put(Shape::Limb(Box::new(Limb::new(f.wrist, f.long, f.up, &palm, [0.012 * k, 0.007 * k]))), What::Join(0.014 * k), true);
    let d = digits(h, b);
    // The two mounds: the thumb's round its first bone, the little finger's down that side.
    let t = &d[0];
    let along = unit(sub(t.at[1], t.at[0]));
    let l = len(sub(t.at[1], t.at[0]));
    let q = t.thick / 1.18;
    let mound = |t: f32, r: [f32; 4]| Ring { at: t * l, r: r.map(|x| x * q), off: [0., 0.], square: 2. };
    m.put(Shape::Limb(Box::new(Limb::new(t.at[0], along, off(t.nail, along), &[
        mound(-0.10, [0.0120, 0.0150, 0.0130, 0.0130]),
        mound(0.20, [0.0125, 0.0185, 0.0150, 0.0150]),
        mound(0.50, [0.0118, 0.0190, 0.0145, 0.0145]),
        mound(0.80, [0.0112, 0.0150, 0.0125, 0.0125]),
        mound(1.05, [0.0106, 0.0112, 0.0110, 0.0110]),
    ], [0.010 * k, 0.006 * k]))), What::Join(0.016 * k), true);
    m.bar(at(0.014, 0.0165, -0.0060), at(0.062, 0.0285, -0.0045), 0.0125 * k * slim, 0.0098 * k * slim, 0.014 * k, true);
    // The web from the thumb to the first finger: thinner toward its edge.
    for (a, x, y, z, r, melt) in [(0.30, 0.040, -0.020, -0.004, 0.0090, 0.014), (0.62, 0.056, -0.024, -0.004, 0.0070, 0.013), (0.90, 0.069, -0.0265, -0.004, 0.0050, 0.011)] {
        let (p, q) = (lerp(t.at[0], t.at[1], a), at(x, y, z));
        // It sags between them, as a sheet pulled at two sides does.
        let mid = add(lerp(p, q, 0.5), f.way([-0.004 * k, 0., -0.002 * k]));
        m.bar(p, mid, r * k * slim * 1.05, r * k * slim * 0.85, melt * k, true);
        m.bar(mid, q, r * k * slim * 0.85, r * k * slim, melt * k, true);
    }
    // ---- the fingers, each of three parts that swell between their joints
    for (i, d) in d.iter().enumerate() {
        let q = d.thick / if i == 0 { 1.18 } else { 1. };
        // Joints of a lean or an old hand stand out, those of a child or a fat one are drawn in.
        let j = 1. + 0.045 * (bony - 0.6);
        let soft = 1. + 0.05 * fat + 0.03 * young;
        let part = |n: usize, rows: &[(f32, [f32; 3], bool)], ends: [f32; 2]| {
            let (a, c) = (d.at[n], d.at[n + 1]);
            let way = unit(sub(c, a));
            let l = len(sub(c, a));
            let r: Vec<Ring> = rows.iter().map(|(t, [back, pad, side], joint)| {
                let g = q * if *joint { j } else { soft };
                // Where two parts meet, what melts them swells them.
                let less = if !*joint { 0. } else if i == 0 && n == 1 && *t < 0.5 { 0.0012 * k } else { 0.0006 * k };
                Ring { at: t * l, r: [back, pad, side, side].map(|x| x * g - less), off: [0., 0.], square: 2.25 }
            }).collect();
            Shape::Limb(Box::new(Limb::new(a, way, off(d.nail, way), &r, ends.map(|x| x * q))))
        };
        let melt = What::Join(0.0030 * k);
        m.part = Part::Finger(i as u8);
        if i == 0 {
            m.put(part(1, &[(-0.10, [0.0112, 0.0118, 0.0118], true), (0.08, [0.0112, 0.0112, 0.0120], true), (0.45, [0.0094, 0.0112, 0.0106], false), (0.80, [0.0093, 0.0102, 0.0108], false), (1.0, [0.0097, 0.0092, 0.0112], true), (1.08, [0.0095, 0.0091, 0.0111], true)], [0.006, 0.005]), What::Join(0.006 * k), true);
            m.put(part(2, &[(-0.10, [0.0095, 0.0091, 0.0111], true), (0.06, [0.0091, 0.0096, 0.0111], true), (0.32, [0.0076, 0.0110, 0.0113], false), (0.52, [0.0068, 0.0111, 0.0111], false), (0.68, [0.0060, 0.0104, 0.0104], false)], [0.004, 0.0083]), melt, true);
        } else {
            m.put(part(0, &[(-0.22, [0.0082, 0.0100, 0.0095], false), (0.0, [0.0100, 0.0108, 0.0104], true), (0.30, [0.0090, 0.0104, 0.0097], false), (0.62, [0.0084, 0.0098, 0.0091], false), (0.86, [0.0085, 0.0089, 0.0092], false), (1.0, [0.0088, 0.0082, 0.0095], true), (1.08, [0.0086, 0.0082, 0.0094], true)], [0.007, 0.005]), What::Join(0.0055 * k), true);
            m.put(part(1, &[(-0.10, [0.0087, 0.0082, 0.0094], true), (0.06, [0.0084, 0.0085, 0.0093], true), (0.42, [0.0077, 0.0092, 0.0088], false), (0.76, [0.0074, 0.0085, 0.0085], false), (1.0, [0.0076, 0.0074, 0.0086], true), (1.10, [0.0074, 0.0074, 0.0085], true)], [0.005, 0.0045]), melt.clone(), true);
            m.put(part(2, &[(-0.12, [0.0075, 0.0074, 0.0085], true), (0.05, [0.0072, 0.0078, 0.0084], true), (0.30, [0.0063, 0.0087, 0.0083], false), (0.50, [0.0057, 0.0088, 0.0081], false), (0.68, [0.0050, 0.0082, 0.0075], false)], [0.004, 0.0078]), melt, true);
        }
    }
    // Webs: lower on the palm's side than on the back, a soft bridge between each two.
    m.part = Part::Arm;
    for w in d[1..].windows(2) {
        let (a, c) = (lerp(w[0].at[0], w[0].at[1], 0.34), lerp(w[1].at[0], w[1].at[1], 0.36));
        let down = mul(f.up, -0.0022 * k);
        m.bar(add(a, down), add(c, down), 0.0052 * k * slim, 0.0052 * k * slim, 0.0055 * k, true);
        // And none of the gap goes back into the hand.
        m.bar(lerp(w[0].at[0], w[0].at[1], 0.10), lerp(w[1].at[0], w[1].at[1], 0.12), 0.0074 * k * slim, 0.0074 * k * slim, 0.0060 * k, true);
    }
    // ---- what shows under the skin
    let v = |x: f32, y: f32, z: f32| [x * k, y * k, z * k];
    let turn = [0., 45., 0.];
    for (i, d) in d.iter().enumerate().skip(1) {
        let r = d.thick;
        // Pads under the knuckles, and hollows between the knuckles' heads.
        m.raise(add(d.at[0], f.way([0.002 * k, 0., -0.0125 * k])), v(0.0170, 0.0150, 0.012), turn, 0.0013 * k, true);
        m.raise(add(d.at[0], mul(f.up, 0.0085 * r)), v(0.0115, 0.0105, 0.011), turn, (0.0014 + 0.0026 * bony) * k, true);
        if i < 4 {
            let n = NAMES[i + 1];
            m.raise(add(lerp(d.at[0], b.at(&format!("{n}_01_l")), 0.5), f.way([0.002 * k, 0., 0.009 * k])), v(0.014, 0.0065, 0.010), turn, -(0.0006 + 0.0021 * bony) * k, true);
        }
        // The cord to each from the wrist's middle, and the shallow between two.
        let from = at(0.012, -0.004 + 0.0045 * (i as f32 - 2.), 0.0150 * slim);
        let to = add(d.at[0], mul(f.up, 0.0100 * r));
        m.ridge(&[lerp(from, to, 0.12), lerp(from, to, 0.55), lerp(from, to, 0.93)], 0.0050 * k, (0.0005 + 0.0029 * bony) * k, true);
        // Skin gathered on the middle joint.
        m.raise(add(d.at[1], mul(off(d.nail, unit(sub(d.at[2], d.at[1]))), 0.0072 * r)), v(0.0085, 0.0085, 0.0075), turn, (0.0005 + 0.0011 * bony) * k, true);
    }
    // The pads a finger closes on, one to each bone, and the waists where it folds between them. A hand of few triangles has points
    // too far apart to hold them: they came out as corners, and a handle lay in one and off the rest.
    for (i, d) in d.iter().enumerate().take(if h.tris <= 10_000 { 0 } else { 5 }) {
        let full = (1. + 0.4 * fat.max(-0.5)) * k;
        for n in if i == 0 { 1..3 } else { 0..3 } {
            let way = unit(sub(d.at[n + 1], d.at[n]));
            let (l, in_) = (len(sub(d.at[n + 1], d.at[n])), mul(off(d.nail, way), -1.));
            // The first bone's lies past the web.
            let t = if n == 0 { 0.74 } else if n == 1 { 0.50 } else { 0.52 };
            m.raise(add(lerp(d.at[n], d.at[n + 1], t), mul(in_, 0.0088 * d.thick)), [0.0070 * k, 0.0070 * k, 0.0070 * k].map(|x| x * if n == 0 { 0.9 } else { 1. } * (l / (0.026 * k)).clamp(0.8, 1.25)), turn, 0.0009 * full, true);
            if n > 0 { m.raise(add(d.at[n], mul(in_, 0.0096 * d.thick)), v(0.0052, 0.0060, 0.0052), turn, -0.0011 * k, true) }
        }
    }
    // The hollow of the palm, and the heel's dip between the mounds.
    m.raise(at(0.050, 0.0045, -0.0165), v(0.032, 0.019, 0.015), turn, -0.0034 * k, true);
    m.raise(at(0.008, -0.001, -0.0195), v(0.020, 0.008, 0.010), turn, -0.0022 * k, true);
    // The thumb's cords, with the pit between them at the wrist.
    let thumb = &d[0];
    let back = off(thumb.nail, along);
    m.ridge(&[at(-0.004, -0.0215, 0.0085), add(lerp(thumb.at[0], thumb.at[1], 0.5), mul(back, 0.0115 * k)), add(thumb.at[1], mul(back, 0.0110 * k))], 0.0060 * k, (0.0004 + 0.0017 * bony) * k, true);
    m.raise(at(0.006, -0.0200, 0.0125), v(0.013, 0.007, 0.008), turn, -(0.0006 + 0.0012 * bony) * k, true);
    m.raise(add(thumb.at[1], mul(back, 0.0095 * k)), v(0.013, 0.012, 0.012), turn, (0.0002 + 0.0010 * bony) * k, true);
    m.raise(add(thumb.at[2], mul(back, 0.0085 * k)), v(0.009, 0.010, 0.009), turn, (0.0003 + 0.0008 * bony) * k, true);
    // The outer bone's head at the wrist, the inner one's edge, and two cords inside.
    m.raise(at(-0.014, 0.0190, 0.0115), v(0.0125, 0.0105, 0.011), turn, (0.0018 + 0.0026 * bony) * k, true);
    m.raise(at(-0.006, -0.0240, 0.0020), v(0.013, 0.009, 0.012), turn, (0.0006 + 0.0010 * bony) * k, true);
    for (y, by) in [(-0.0065, 1.), (0.0015, 0.8)] {
        m.ridge(&[at(-0.052, y * 0.8, -0.0205), at(-0.028, y, -0.0195), at(-0.006, y, -0.0190)], 0.0062 * k, by * (0.0003 + 0.0019 * bony) * k, true);
    }
}

/// How much bone and cord show.
fn bony(h: &HumanRecipe) -> f32 {
    let lean = (1. - 2. * h.weight as f32).max(0.);
    let fat = (h.weight.min(1.4) as f32 - 0.5) * 2.;
    ((0.22 + 0.30 * h.masc as f32 + 0.40 * lean + 0.35 * h.old() + 0.20 * h.muscle as f32) * (1. - 0.75 * h.young()) - 0.3 * fat.max(0.)).clamp(0.05, 1.4)
}

/// What shows through a modelled hand's skin, the more the leaner, stronger or older it is, which a mean of many people has
/// lost: the heads of its bones, the cords that open it, the hollows between them, broad joints with waists between.
pub fn shows(m: &mut Make, h: &HumanRecipe, b: &Bones, on: &dyn Fn(V3) -> V3) {
    let f = Frame::new(b);
    let (k, bony) = (f.k, bony(h));
    let v = |x: f32, y: f32, z: f32| [x * k, y * k, z * k];
    let d = digits(h, b);
    // The skin over a place, toward `way`.
    let over = |p: V3, way: V3| on(add(p, mul(way, 0.013 * k)));
    let own = [f.long, f.side, f.up];
    // How far all of it stands out: 1 on a lean strong man.
    let by = (0.12 + 1.08 * bony) * 1e-3 * k;
    let bone = |i: usize, n: usize| unit(sub(d[i].at[n + 1], d[i].at[n]));
    // A finger's own directions: along a bone, to its side, out of its back.
    let ways = |i: usize, n: usize| { let a = bone(i, n); let o = off(d[i].nail, a); [a, cross(o, a), o] };
    let head: [V3; 5] = std::array::from_fn(|i| over(d[i].at[0], f.up));
    for i in 1..5 {
        let q = [0., 1., 1.05, 1., 0.85][i];
        m.mold(add(head[i], mul(f.long, -0.0015 * k)), v(0.0150 * q, 0.0108 * q, 0.012), own, 2.3 * q * by);
        // Its joints are broad over the bones' ends, with a waist between each two.
        for (n, long, back, side) in [(1, 0.0115, 0.75, 0.55), (2, 0.0085, 0.35, 0.35)] {
            let [a, s, o] = ways(i, n);
            let o = unit(add(o, ways(i, n - 1)[2]));
            m.mold(over(d[i].at[n], o), v(long * q, 0.009 * q, 0.008), [a, s, o], back * by);
            for e in [1f32, -1.] { m.mold(over(d[i].at[n], mul(s, e)), v(long * q, 0.007, 0.0085 * q), [a, s, o], side * by) }
        }
        for (n, t, deep) in [(0, 0.62, 0.44), (1, 0.50, 0.36)] {
            let [a, s, o] = ways(i, n);
            let p = lerp(d[i].at[n], d[i].at[n + 1], t);
            for e in [1f32, -1.] { m.mold(over(p, mul(s, e)), v(0.012 * q, 0.007, 0.010 * q), [a, s, o], -deep * by) }
        }
        // The cord that opens it, from the wrist's middle to its knuckle.
        let c = i as f32 - 2.;
        let mut line: Vec<(V3, f32)> = [(0.002, -0.003 + 0.0048 * c, 0.), (0.022, -0.004 + 0.0072 * c, 0.6), (0.042, -0.0045 + 0.0106 * c, 0.95), (0.060, -0.0045 + 0.0146 * c, 1.)].map(|(x, y, h)| (over(f.at([x, y, 0.]), f.up), h)).to_vec();
        line.push((add(head[i], mul(f.long, -0.005 * k)), 0.35));
        m.cord(&line, 0.0046 * k, 1.05 * by);
        if i < 4 {
            // The hollow between two knuckles, and the shallow that runs up from it between two bones of the palm.
            let mid = lerp(d[i].at[0], d[i + 1].at[0], 0.5);
            m.mold(over(add(mid, mul(f.long, -0.001 * k)), f.up), v(0.017, 0.0066, 0.012), own, -1.35 * by);
            let from = f.at([0.012, -0.002 + 0.003 * c, 0.]);
            m.cord(&[(0.35, 0.1), (0.60, 0.8), (0.85, 1.)].map(|(t, h)| (over(lerp(from, mid, t), f.up), h)), 0.0085 * k, -0.8 * by);
        }
    }
    // The muscle between thumb and first finger, the thumb's joints and its cord, with the pit behind that at the wrist.
    let t = &d[0].at;
    m.mold(over(add(lerp(d[1].at[0], t[1], 0.42), mul(f.long, -0.009 * k)), f.up), v(0.026, 0.014, 0.016), own, 1.8 * by);
    let nail = f.way([0., -0.80, 0.60]);
    for (n, h) in [(1, 1.1), (2, 0.7)] { let w = ways(0, n); m.mold(over(t[n], w[2]), v(0.013, 0.010, 0.011), w, h * by) }
    m.cord(&[(over(f.at([-0.004, -0.017, 0.]), nail), 0.3), (over(lerp(t[0], t[1], 0.5), nail), 1.), (over(t[1], nail), 0.4)], 0.0048 * k, by);
    m.mold(over(f.at([0.012, -0.0165, 0.]), f.way([0., -0.57, 0.82])), v(0.020, 0.008, 0.011), own, -1.3 * by);
    // The head of the bone at the wrist's outside, and two cords inside it.
    m.mold(over(f.at([-0.012, 0.0185, 0.]), f.way([0., 0.33, 0.94])), v(0.017, 0.013, 0.014), own, 2.3 * by);
    for (y, h) in [(-0.0065, 1.), (0.0015, 0.7)] { m.cord(&[(-0.060, 0.), (-0.034, 0.9), (-0.012, 1.), (0.002, 0.2)].map(|(x, h)| (over(f.at([x, y, 0.]), mul(f.up, -1.)), h)), 0.0052 * k, h * 0.9 * by) }
    // The three lines a palm folds along, where the skin's paint has them (`hide::lines`): round the thumb's ball, across under
    // it, and across under the fingers.
    let (wrist, i, p) = (b.at("hand_l"), b.at("index_01_l"), b.at("pinky_01_l"));
    let (long, wide) = (sub(lerp(i, p, 0.5), wrist), sub(p, i));
    for (line, deep) in [
        (&[(0.80f32, 1.02f32), (0.79, 0.90), (0.80, 0.6), (0.90, 0.28), (1.00, 0.10)][..], 0.0011),
        (&[(0.80, -0.16), (0.72, 0.15), (0.62, 0.55), (0.48, 0.90)], 0.0010),
        (&[(0.80, -0.16), (0.66, 0.02), (0.42, 0.22), (0.18, 0.30), (0.04, 0.28)], 0.0014),
    ] {
        let mut line: Vec<V3> = line.iter().map(|(u, v)| add(add(wrist, add(mul(long, *u), mul(wide, v - 0.5))), mul(f.up, -0.016 * k))).collect();
        // Its corners cut twice: a bow.
        for _ in 0..2 {
            let ends = (line[0], line[line.len() - 1]);
            line = std::iter::once(ends.0).chain(line.windows(2).flat_map(|w| [lerp(w[0], w[1], 0.25), lerp(w[0], w[1], 0.75)])).chain(std::iter::once(ends.1)).collect();
        }
        let line: Vec<V3> = line.into_iter().map(on).collect();
        // Wide and shallow: the skin has a point every 2 mm there, and a sharper groove than that is a row of nicks. The paint draws it fine.
        m.ridge(&line, 0.0056 * k, -0.8 * deep * k, true);
    }
}

fn ease(x: f32) -> f32 {
    let x = (x + 0.5).clamp(0., 1.);
    x * x * (3. - 2. * x)
}

fn to_line(p: V3, a: V3, b: V3) -> f32 {
    let (d, v) = (sub(b, a), sub(p, a));
    len(sub(v, mul(d, (dot(v, d) / dot(d, d).max(1e-12)).clamp(0., 1.))))
}

/// What holds each point of a hand's skin.
pub struct Holds {
    f: Frame,
    d: [Digit; 5],
    /// A skin that knows its own fingers.
    pub skin: Option<std::sync::Arc<super::stand::Stand>>,
}

impl Holds {
    pub fn new(h: &HumanRecipe, b: &Bones, on: &super::field::Field) -> Holds {
        Holds { f: Frame::new(b), d: digits(h, b), skin: on.pieces.iter().find_map(|p| match &p.shape { Shape::Stand(s) => Some(s.clone()), _ => None }) }
    }

    /// How much of each digit's three bones a place of the left hand goes with; the rest is the palm's.
    pub fn at(&self, p: V3) -> [[f32; 3]; 5] {
        let k = self.f.k;
        let mut out = [[0f32; 3]; 5];
        let past = |at: V3, way: V3, wide: f32| ease(dot(sub(p, at), unit(way)) / (wide * k));
        let bone = |d: &Digit, n: usize| unit(sub(d.at[n + 1], d.at[n]));
        let far = |d: &Digit| (0..3).map(|n| to_line(p, d.at[n], d.at[n + 1])).fold(f32::MAX, f32::min);
        // ---- the thumb: from the hand's middle to its first bone the skin goes over little by little, web and mound
        let t = &self.d[0];
        let mine = far(t);
        let first = &self.d[1];
        let fars: Vec<f32> = self.d[1..].iter().map(&far).collect();
        let theirs = to_line(p, self.f.at([0.008, -0.002, 0.]), first.at[0]).min(to_line(p, first.at[0], first.at[1])).min(to_line(p, self.f.at([0.012, 0.006, 0.]), self.d[2].at[0])).min(fars.iter().copied().fold(f32::MAX, f32::min));
        let share = ease((theirs - mine) / (theirs + mine).max(1e-6) / 0.80 + 0.04) * past(add(t.at[0], mul(bone(t, 0), 0.006 * k)), bone(t, 0), 0.030);
        let (b, c) = (past(t.at[1], add(bone(t, 0), bone(t, 1)), 0.018), past(t.at[2], add(bone(t, 1), bone(t, 2)), 0.014));
        // Past its knuckle only what is near it.
        let near = ease((theirs - mine) / (0.012 * k) + 0.2);
        let whose = self.skin.as_ref().map_or([0.; 6], |s| s.whose(p));
        let known: f32 = whose[..5].iter().sum::<f32>().min(1.);
        let near = near + (whose[0] / known.max(1e-6) - near) * known;
        let (b, c) = (b * near, c * near);
        out[0] = [share * (1. - b), share * b * (1. - c), share * b * c];
        // ---- the fingers, each past its knuckle; between two at the web both have it
        let sum: f32 = fars.iter().map(|x| (-x / (0.0030 * k)).exp()).sum::<f32>().max(1e-30);
        let left = 1. - share;
        for (i, d) in self.d.iter().enumerate().skip(1) {
            let of = (-fars[i - 1] / (0.0030 * k)).exp() / sum;
            // Two that lie side by side are told apart by the skin itself, not by which bone is nearer.
            let of = of + (whose[i] / (known - whose[0]).max(1e-6) - of) * (known - whose[0]).clamp(0., 1.);
            // On the palm's side the skin goes with the palm as far as the web.
            let inner = ease(-dot(sub(p, d.at[0]), self.f.up) / (0.016 * k));
            let a = past(add(d.at[0], mul(bone(d, 0), (0.001 + 0.010 * inner) * k)), add(self.f.long, bone(d, 0)), if self.skin.is_some() { 0.036 } else { 0.028 });
            // Inside a bent joint the skin is short by as much as it is thick: over less than that it would fold back through itself.
            let short = |n: usize| ease(dot(sub(p, d.at[n]), mul(off(d.nail, bone(d, n)), -1.)) / (0.014 * k));
            let (b, c) = (past(d.at[1], add(bone(d, 0), bone(d, 1)), 0.0150 + (if self.skin.is_some() { 0.015 } else { 0.010 }) * short(1)), past(d.at[2], add(bone(d, 1), bone(d, 2)), 0.0125 + (if self.skin.is_some() { 0.012 } else { 0.008 }) * short(2)));
            let all = left * of * a;
            out[i] = [all * (1. - b), all * b * (1. - c), all * b * c];
        }
        out
    }
}
