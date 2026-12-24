//! The body below the head: its outline by rings along each limb, and what lies under the skin
//! raised on it. Numbers are metres on a body of 1.8 m; what a build changes, changes them.

use super::build::HumanRecipe;
use super::field::{Limb, Part, Piece, Ring, Shape, What};
use crate::rig::grow::{rows, Form};
use relay_mesh::math::{add, len, lerp, mul, sub, unit, V3};

/// Pieces being laid down, those of the left side on both.
pub struct Make {
    pub pieces: Vec<Piece>,
    pub part: Part,
}

impl Make {
    pub fn put(&mut self, shape: Shape, what: What, both: bool) {
        let p = Piece::new(shape, what, self.part);
        if both {
            self.pieces.push(p.across());
        }
        self.pieces.push(p);
    }

    pub fn egg(&mut self, at: V3, r: V3, rot: [f64; 3], melt: f32, both: bool) {
        self.put(Shape::Lump(Form::Egg { at, r, turn: rows(rot) }), What::Join(melt), both);
    }

    pub fn bar(&mut self, a: V3, b: V3, ra: f32, rb: f32, melt: f32, both: bool) {
        self.put(Shape::Lump(Form::Bar { a, b, ra, rb }), What::Join(melt), both);
    }

    /// The skin raised by `h` in the middle of an egg.
    pub fn raise(&mut self, at: V3, r: V3, rot: [f64; 3], h: f32, both: bool) {
        if h.abs() > 1e-6 {
            self.put(Shape::Lump(Form::Egg { at, r, turn: rows(rot) }), What::Raise(h), both);
        }
    }

    /// The same along a line of points: a ridge, or a fold when `h` is below 0.
    pub fn ridge(&mut self, points: &[V3], wide: f32, h: f32, both: bool) {
        for w in points.windows(2) {
            let d = sub(w[1], w[0]);
            let l = len(d);
            let n = (l / (wide * 0.45)).ceil().max(1.) as usize;
            for i in 0..n {
                // Eggs so near each other that together they are one ridge.
                self.raise(lerp(w[0], w[1], (i as f32 + 0.5) / n as f32), [wide; 3], [0.; 3], h * 0.42, both);
            }
        }
    }
}

/// Where the bones are, by name.
pub struct Bones<'a>(pub &'a [crate::rig::skeleton::Bone]);

impl Bones<'_> {
    pub fn at(&self, n: &str) -> V3 {
        self.0.iter().find(|b| b.0 == n).map_or([0.; 3], |b| b.2)
    }
}

fn ring(at: f32, r: [f32; 4], off: [f32; 2], square: f32) -> Ring {
    Ring { at, r, off, square }
}

/// The size a trunk's flesh is made at.
pub fn scale(b: &Bones) -> f32 {
    len(sub(b.at("neck_01"), b.at("pelvis"))) / 0.5
}

pub fn pieces(h: &HumanRecipe, b: &Bones) -> Vec<Piece> {
    let s = scale(b);
    let (masc, mus, old, young) = (h.masc as f32, h.muscle as f32, h.old(), h.young());
    // From lean to heavy about the usual.
    let (fat, lean) = (((h.weight.min(1.) as f32) - 0.5) * 2., ((0.5 - h.weight.min(1.) as f32) * 2.).max(0.));
    let heavy = fat.max(0.);
    // How far muscles stand out: more on a man, less under fat, on a child and with age.
    let cut = ((0.35 + 1.3 * mus) * (0.75 + 0.5 * masc) * (1. - 0.55 * heavy) * (1. - 0.75 * young) * (1. - 0.35 * old)).max(0.05);
    let bulk = 1. + (mus - 0.5) * 0.34 * (0.8 + 0.4 * masc) - 0.07 * lean - 0.08 * young - 0.08 * old;
    let fem = 1. - masc;
    let sh = h.shoulders as f32;
    let hip = h.hips as f32 * (1. - 0.08 * young) * (1.03 - 0.08 * masc);
    let mut m = Make { pieces: Vec::new(), part: Part::Trunk };
    let v = |x: f32, y: f32, z: f32| -> V3 { [x * s, y * s, z * s] };
    let from = |j: V3, x: f32, y: f32, z: f32| add(j, v(x, y, z));

    // ---- trunk
    let neck = b.at("neck_01");
    let belly = heavy * 0.075 + old * 0.012 + young * 0.012;
    let tw = |w: f32| w * (0.55 + 0.45 * sh) * (0.97 + 0.07 * masc);
    let mut rings = vec![
        ring(0.0, [0.060, 0.060, 0.042, 0.055], [0., -0.012], 2.),
        ring(0.045, [0.112, 0.112, 0.066, 0.080], [0., -0.006], 2.),
        ring(0.10, [0.143, 0.143, 0.094, 0.100], [0., 0.], 2.15),
        ring(0.17, [0.155, 0.155, 0.110, 0.099], [0., 0.], 2.25),
        ring(0.24, [0.148, 0.148, 0.110, 0.086], [0., 0.], 2.25),
        ring(0.33, [0.133 - 0.012 * fem + 0.012 * young, 0.133 - 0.012 * fem + 0.012 * young, 0.098 + belly * 0.7, 0.074], [0., 0.004], 2.2),
        ring(0.42, [0.148, 0.148, 0.097 + belly, 0.080], [0., 0.006], 2.2),
        ring(0.50, [0.156 + 0.008 * fem, 0.156 + 0.008 * fem, 0.094 + belly * 0.8, 0.095], [0., 0.], 2.2),
        ring(0.57, [0.142 + 0.012 * fem, 0.142 + 0.012 * fem, 0.080 + belly * 0.5, 0.095], [0., 0.], 2.1),
        ring(0.62, [0.100, 0.100, 0.062 + belly * 0.2, 0.075], [0., 0.], 2.),
    ];
    for (i, r) in rings.iter_mut().enumerate() {
        r.at *= s;
        let low = ((i as f32 - 4.) / 3.).clamp(0., 1.);
        let wide = tw(1.) * (1. - low) + hip * low;
        let chest = if i < 5 { (1. - 0.035 * fem) * (1. + (bulk - 1.) * 0.5) } else { 1. };
        let soft = 1. + fat * if i < 3 { 0.05 } else { 0.11 } - 0.05 * young;
        r.r = [r.r[0] * wide * chest * soft, r.r[1] * wide * chest * soft, r.r[2] * (0.4 + 0.6 * wide) * soft * chest, r.r[3] * (0.4 + 0.6 * wide) * soft * chest].map(|x| x * s);
        r.off = r.off.map(|x| x * s);
    }
    m.put(Shape::Limb(Box::new(Limb::new([0., b.at("spine_03")[1], neck[2]], [0., 0., -1.], [1., 0., 0.], &rings, [0.03 * s, 0.035 * s]))), What::Join(0.01), false);

    // ---- neck, up into the head
    let head = b.at("head");
    let up = sub(head, neck);
    let nk = len(up);
    let thick = (0.042 + 0.018 * masc) * (0.8 + 0.2 * h.head.min(1.4) as f32) * (1. + (mus - 0.5) * 0.3 * masc + 0.12 * fat - 0.14 * young) * s;
    let neck_rings = [(-0.05 * s, 1.28), (0., 1.10), (nk * 0.5, 0.98), (nk, 0.98), (nk + 0.05 * s, 0.98)].map(|(at, k)| ring(at, [thick * k, thick * k, thick * k * 1.02, thick * k * 1.04], [0.; 2], 2.));
    // Its top is under the skull's back, well behind the chin.
    let ahead = add(up, [0., 0.020 * s, 0.]);
    // It runs up, so what is outward for it is -x: its front is then toward -y.
    let n = Limb::new(from(neck, 0., -0.006, 0.), ahead, [-1., 0., 0.], &neck_rings, [0.02 * s, 0.03 * s]);
    m.put(Shape::Limb(Box::new(n)), What::Join(0.045 * s), false);

    // ---- shoulders: the slope of the neck, the collar bones, the shoulder blades
    let arm = b.at("upperarm_l");
    let trap = 0.021 + 0.016 * mus * (0.5 + masc * 0.5);
    m.bar(from(neck, 0.018, 0.022, 0.030), from(arm, -0.018, 0.006, 0.014), trap * s, 0.034 * s, 0.06 * s, true);
    m.egg(add(lerp(neck, arm, 0.55), v(0., 0.012, 0.022)), v(0.060, 0.034, 0.030), [0., 14., 0.], 0.05 * s, true);
    m.bar(from(neck, 0.03, 0.035, -0.045), from(arm, -0.03, 0.02, -0.02), 0.042 * s, 0.036 * s, 0.05 * s, true);

    // ---- seat and hips
    let thigh = b.at("thigh_l");
    let pelvis = b.at("pelvis");
    let seat = 1. + 0.16 * fat + 0.07 * fem + 0.12 * (mus - 0.5) - 0.12 * old;
    m.egg([thigh[0] * 0.86, pelvis[1] + 0.040 * s, thigh[2] - 0.012 * s], v(0.084 * seat * hip, 0.074 * seat, 0.092 * seat), [12., 0., 0.], 0.045 * s, true);

    // ---- chest
    let breast = fem.powi(2) * (1. - young) * (0.75 + 0.45 * h.weight.min(1.) as f32) * 1.3;
    let chest_z = neck[2] - (0.155 + 0.02 * old * fem) * s;
    let chest_y = b.at("spine_03")[1] - 0.095 * s * (1. + (bulk - 1.) * 0.5) * (0.4 + 0.6 * tw(1.));
    if breast > 0.15 {
        let r = 0.047 * breast.powf(0.7);
        m.egg([0.072 * s * tw(1.), chest_y - 0.004 * s, chest_z - 0.010 * s], v(r * 1.1, r * 0.95, r * 1.12), [12., 0., 12.], 0.062 * s, true);
    }

    // ---- legs
    m.part = Part::Leg;
    let (knee, ankle) = (b.at("calf_l"), b.at("foot_l"));
    let leg = |a: V3, bb: V3, rings: &[(f32, [f32; 4], [f32; 2])], girth: f32| -> Limb {
        let l = len(sub(bb, a));
        // As thick as it is long, half way.
        let k = girth * (s * 0.8 + 0.2 * l / 0.42) * hip.sqrt();
        let r: Vec<Ring> = rings.iter().map(|(t, r, o)| ring(t * l, r.map(|x| x * k), o.map(|x| x * k), 2.)).collect();
        Limb::new(a, sub(bb, a), [1., 0., 0.], &r, [0.045 * s, 0.03 * s])
    };
    let tf = 1. + 0.15 * fat + 0.05 * fem;
    let q = 0.004 + 0.007 * (cut - 0.7);
    let thigh_rings = [
        (-0.12, [0.058 * tf, 0.050 * tf, 0.066, 0.056], [0., 0.]),
        (0.0, [0.083 * tf, 0.070 * tf, 0.083, 0.076], [0., 0.]),
        (0.12, [0.091 * tf, 0.080 * tf, 0.091, 0.083], [-0.002, 0.003]),
        (0.28, [0.087 * tf, 0.079 * tf, 0.089, 0.080], [-0.002, 0.005]),
        (0.48, [0.075 * tf, 0.070 * tf, 0.080 + q, 0.071], [0., 0.005]),
        (0.70, [0.060, 0.060, 0.065 + q, 0.057], [0., 0.003]),
        (0.88, [0.049, 0.052, 0.053, 0.046], [0., 0.]),
        (1.0, [0.046, 0.049, 0.049, 0.043], [0., 0.002]),
        (1.05, [0.045, 0.048, 0.046, 0.041], [0., 0.002]),
    ];
    let lg = bulk * (1. + 0.05 * fat);
    m.put(Shape::Limb(Box::new(leg(thigh, knee, &thigh_rings, lg))), What::Join(0.035 * s), true);
    let calf = 0.008 * (cut - 0.7);
    let calf_rings = [
        (-0.04, [0.045, 0.048, 0.046, 0.042], [0., 0.002]),
        (0.05, [0.046, 0.048, 0.043, 0.046], [0., 0.]),
        (0.18, [0.054, 0.053, 0.041, 0.060 + calf], [0., 0.]),
        (0.32, [0.054, 0.053 + calf * 0.5, 0.040, 0.064 + calf], [0., 0.]),
        (0.52, [0.044, 0.042, 0.037, 0.050 + calf * 0.6], [0., 0.]),
        (0.72, [0.032, 0.032, 0.032, 0.036], [0., 0.]),
        (0.90, [0.027, 0.029, 0.028, 0.032], [0., -0.002]),
        (1.0, [0.030, 0.032, 0.030, 0.034], [0., -0.004]),
        (1.06, [0.030, 0.032, 0.030, 0.034], [0., -0.004]),
    ];
    m.put(Shape::Limb(Box::new(leg(knee, ankle, &calf_rings, lg * (1. + 0.05 * heavy)))), What::Join(0.02 * s), true);

    // ---- feet: the lower leg's end, heel to ball, and toes
    let ball = b.at("ball_l");
    let k = h.feet as f32 * (s * 0.5 + 0.5 * len(sub(ball, ankle)) / 0.145) * (0.93 + 0.1 * masc);
    let fx = |x: f32, y: f32, z: f32| -> V3 { [ankle[0] + x * k, ankle[1] + (y - 0.03) * k, z * k] };
    let foot = [
        (0.0, [0.022, 0.022, 0.026, 0.020], [0., 0.]),
        (0.018, [0.029, 0.030, 0.036, 0.029], [0., 0.]),
        (0.055, [0.031, 0.031, 0.050, 0.030], [0., 0.]),
        (0.095, [0.034, 0.031, 0.043, 0.029], [0.001, 0.]),
        (0.14, [0.038, 0.036, 0.029, 0.029], [0.002, 0.]),
        (0.175, [0.041, 0.041, 0.018, 0.029], [0.002, 0.]),
        (0.20, [0.037, 0.040, 0.012, 0.028], [0.001, 0.]),
    ].map(|(t, r, o): (f32, [f32; 4], [f32; 2])| ring(t * k, r.map(|x| x * k), o.map(|x| x * k), 2.5));
    m.put(Shape::Limb(Box::new(Limb::new(fx(0., 0.092, 0.029), [0., -1., 0.], [1., 0., 0.], &foot, [0.008 * k, 0.012 * k]))), What::Join(0.028 * k), true);
    for (x, from_y, tip, r) in [(-0.0265, -0.098, -0.150, 0.0125), (-0.0045, -0.096, -0.149, 0.0088), (0.0125, -0.092, -0.141, 0.0083), (0.0275, -0.085, -0.130, 0.0080), (0.0410, -0.075, -0.116, 0.0077)] {
        let end = fx(x * 1.02 + 0.002, tip, r * 0.95);
        m.bar(fx(x, from_y, r * 1.35), end, r * 1.02 * k, r * k, 0.005 * k, true);
        m.egg(end, [r * 1.08 * k, r * 1.2 * k, r * 0.98 * k], [0.; 3], 0.003 * k, true);
    }

    // ---- arms
    m.part = Part::Arm;
    let (elbow, wrist) = (b.at("lowerarm_l"), b.at("hand_l"));
    let out = [std::f32::consts::FRAC_1_SQRT_2, 0., std::f32::consts::FRAC_1_SQRT_2];
    let ab = bulk * (1.0 + 0.12 * masc) * (1. + 0.09 * fat);
    let limb = |a: V3, bb: V3, rings: &[(f32, [f32; 4], [f32; 2])], girth: f32, square: f32| -> Limb {
        let l = len(sub(bb, a));
        let k = girth * (s * 0.6 + 0.4 * l / 0.28);
        let r: Vec<Ring> = rings.iter().map(|(t, r, o)| ring(t * l, r.map(|x| x * k), o.map(|x| x * k), square)).collect();
        Limb::new(a, sub(bb, a), out, &r, [0.030 * s, 0.02 * s])
    };
    let delt = 0.008 * (cut - 0.7);
    m.put(Shape::Limb(Box::new(limb(arm, elbow, &[
        (-0.04, [0.037 + delt * 0.5, 0.046, 0.044, 0.042], [0., 0.]),
        (0.10, [0.046 + delt, 0.048, 0.051 + delt, 0.049 + delt], [0.002, 0.]),
        (0.26, [0.049 + delt * 1.4, 0.046, 0.049, 0.048], [0.001, 0.]),
        (0.46, [0.041, 0.043, 0.046, 0.045], [0., 0.]),
        (0.70, [0.037, 0.039, 0.042, 0.040], [0., 0.]),
        (0.90, [0.035, 0.036, 0.035, 0.034], [0., 0.]),
        (1.03, [0.034, 0.036, 0.033, 0.032], [0., 0.]),
    ], ab, 2.))), What::Join(0.050 * s), true);
    m.put(Shape::Limb(Box::new(limb(elbow, wrist, &[
        (-0.05, [0.033, 0.034, 0.033, 0.032], [0., 0.]),
        (0.08, [0.036, 0.036, 0.038, 0.035], [0., 0.]),
        (0.22, [0.036, 0.036, 0.042, 0.037], [0., 0.]),
        (0.42, [0.032, 0.032, 0.038, 0.034], [0., 0.]),
        (0.68, [0.024, 0.024, 0.030, 0.028], [0., 0.]),
        (0.90, [0.0185, 0.0185, 0.0265, 0.0255], [0., 0.]),
        (1.0, [0.0180, 0.0180, 0.0265, 0.0260], [0., 0.]),
        (1.05, [0.0175, 0.0180, 0.0265, 0.0260], [0., 0.]),
    ], ab * 0.99, 2.))), What::Join(0.018 * s), true);

    hand(&mut m, h, b, out, ab);

    // ---- what shows through the skin
    m.part = Part::Trunk;
    let y0 = b.at("spine_03")[1];
    let front = |x: f32, z: f32, y: f32| -> V3 { [x * s * tw(1.), y0 + y * s, neck[2] - z * s] };
    let pec = 0.016 * cut * (1. - breast * 0.75).max(0.);
    m.raise(front(0.066, 0.118, -0.105), v(0.098, 0.090, 0.078), [0., 18., 0.], pec * 1.15, true);
    m.raise(front(0.085, 0.165, -0.112), v(0.075, 0.06, 0.028), [0., 12., 0.], -0.0028 * cut * (1. - breast).max(0.), true);
    // Between the two halves of the chest and down the belly.
    m.ridge(&[front(0., 0.075, -0.09), front(0., 0.20, -0.115)], 0.024 * s, -0.0045 * cut, false);
    m.ridge(&[front(0., 0.22, -0.11), front(0., 0.36, -0.10 - belly * 0.7)], 0.020 * s, -0.003 * cut * (1. - heavy), false);
    if cut > 0.75 && heavy < 0.4 {
        for (i, z) in [0.235, 0.285, 0.335].into_iter().enumerate() {
            m.raise(front(0.031, z, -0.108), v(0.036, 0.05, 0.031), [0.; 3], 0.0058 * (cut - 0.6) * (1. - i as f32 * 0.12), true);
        }
        m.raise(front(0.03, 0.405, -0.10), v(0.036, 0.05, 0.05), [0.; 3], 0.005 * (cut - 0.6), true);
    }
    m.raise(front(0., 0.375, -0.100 - belly), v(0.013, 0.03, 0.015), [0.; 3], -0.009, false);
    // The rib cage's arch, the hip bones and the line down to the groin.
    m.ridge(&[front(0.03, 0.215, -0.112), front(0.085, 0.29, -0.085)], 0.022 * s, 0.003 * (cut + lean) * (1. - heavy), true);
    m.raise([pelvis[0] + 0.115 * s * hip, pelvis[1] - 0.075 * s, pelvis[2] + 0.025 * s], v(0.035, 0.04, 0.035), [0.; 3], 0.005 * (1. - heavy) * (0.5 + lean), true);
    m.ridge(&[[0.125 * s * hip, pelvis[1] - 0.07 * s, pelvis[2] - 0.01 * s], [0.03 * s * hip, pelvis[1] - 0.075 * s, pelvis[2] - 0.095 * s]], 0.028 * s, -0.0045 * (0.6 + 0.4 * cut) * (1. - 0.5 * heavy), true);
    // Collar bones and the pit between them.
    let cv = |t: f32, up: f32| -> V3 { let p = lerp(from(neck, 0.018, -0.052, -0.05), from(arm, 0.0, -0.012, 0.035), t); add(p, v(0., -0.014 * (t * std::f32::consts::PI).sin(), up)) };
    let bone = 0.0055 * (1. - 0.75 * heavy) * (1. - 0.5 * young) * (1. + 0.5 * lean);
    m.ridge(&[cv(0., 0.), cv(0.35, 0.), cv(0.7, 0.), cv(0.95, 0.)], 0.016 * s, bone, true);
    m.ridge(&[cv(0.12, 0.018), cv(0.7, 0.02)], 0.022 * s, -bone * 0.9, true);
    m.raise(from(neck, 0., -0.055, -0.040), v(0.017, 0.03, 0.02), [0.; 3], -0.007 * (1. - 0.6 * heavy), false);
    // The two cords of the neck.
    m.ridge(&[from(neck, 0.012, -0.050, -0.035), add(head, v(0.055, 0.012, 0.055))], 0.018 * s, 0.0045 * (1. - 0.7 * heavy) * (0.7 + 0.5 * cut), true);
    if masc > 0.4 {
        m.raise(add(lerp(neck, head, 0.62), v(0., -0.062, 0.)), v(0.014, 0.03, 0.017), [0.; 3], 0.007 * (masc - 0.3) * (1. - 0.6 * heavy) * (1. - young), false);
    }
    // The back: a groove down the spine between two long muscles, shoulder blades, the broad back.
    m.ridge(&[front(0., 0.03, 0.09), front(0., 0.20, 0.105), front(0., 0.42, 0.085), [0., pelvis[1] + 0.09 * s, pelvis[2] - 0.0 * s]], 0.026 * s, -0.0065 * (0.5 + 0.5 * cut), false);
    m.ridge(&[front(0.035, 0.24, 0.095), front(0.033, 0.42, 0.085)], 0.032 * s, 0.0045 * cut, true);
    m.raise(front(0.088, 0.125, 0.100), v(0.062, 0.06, 0.080), [0., 14., 0.], 0.009 * (0.6 + 0.4 * cut) * (1. - 0.6 * heavy), true);
    m.raise(front(0.125, 0.20, 0.045), v(0.060, 0.085, 0.120), [0., -10., 0.], 0.014 * cut * (0.3 + 0.7 * mus), true);
    // The cleft of the seat, and the fold under it.
    m.ridge(&[[0., pelvis[1] + 0.115 * s, pelvis[2] - 0.035 * s], [0., pelvis[1] + 0.105 * s, pelvis[2] - 0.115 * s]], 0.024 * s, -0.020, false);
    m.ridge(&[[0.035 * s, pelvis[1] + 0.09 * s, thigh[2] - 0.108 * s], [0.125 * s * hip, pelvis[1] + 0.075 * s, thigh[2] - 0.098 * s]], 0.022 * s, -0.0055, true);

    // Legs: the four headed muscle, the knee cap, the shin, the calf's two halves, the ankle bones.
    let on = |a: V3, bb: V3, t: f32, x: f32, y: f32| add(lerp(a, bb, t), v(x, y, 0.));
    m.raise(on(thigh, knee, 0.40, 0.045, -0.055), v(0.045, 0.05, 0.16), [0., 4., 0.], 0.007 * cut, true);
    m.raise(on(thigh, knee, 0.76, -0.036, -0.036), v(0.036, 0.04, 0.062), [0.; 3], 0.0095 * cut, true);
    m.raise(on(thigh, knee, 0.68, 0.042, -0.034), v(0.034, 0.04, 0.075), [0.; 3], 0.006 * cut, true);
    m.raise(on(thigh, knee, 0.45, 0.004, 0.065), v(0.055, 0.05, 0.13), [0.; 3], 0.006 * cut, true);
    m.raise([knee[0], knee[1] - 0.045 * s, knee[2] + 0.008 * s], v(0.033, 0.03, 0.040), [0.; 3], 0.0062 * (1. - 0.6 * heavy), true);
    m.raise([knee[0], knee[1] - 0.045 * s, knee[2] - 0.055 * s], v(0.020, 0.03, 0.026), [0.; 3], 0.004, true);
    m.raise([knee[0], knee[1] + 0.045 * s, knee[2] - 0.004 * s], v(0.030, 0.03, 0.045), [0.; 3], -0.006, true);
    m.raise(on(knee, ankle, 0.24, -0.030, 0.038), v(0.038, 0.05, 0.090), [0.; 3], 0.008 * cut, true);
    m.raise(on(knee, ankle, 0.21, 0.032, 0.036), v(0.034, 0.05, 0.080), [0.; 3], 0.006 * cut, true);
    m.raise([ankle[0] + 0.030 * s, ankle[1] + 0.004 * s, ankle[2] - 0.004 * s], v(0.018, 0.018, 0.020), [0.; 3], 0.0075, true);
    m.raise([ankle[0] - 0.031 * s, ankle[1] - 0.004 * s, ankle[2] + 0.008 * s], v(0.019, 0.019, 0.022), [0.; 3], 0.0075, true);
    m.raise([ankle[0] + 0.022 * s, ankle[1] + 0.026 * s, ankle[2] + 0.02 * s], v(0.016, 0.018, 0.045), [0.; 3], -0.006, true);
    m.raise([ankle[0] - 0.022 * s, ankle[1] + 0.026 * s, ankle[2] + 0.02 * s], v(0.016, 0.018, 0.045), [0.; 3], -0.006, true);

    // Arms: shoulder cap, biceps, triceps, forearm, elbow, wrist bone.
    let turn = [0., 45., 0.];
    m.raise(add(lerp(arm, elbow, 0.20), mul(out, 0.040 * s)), v(0.060, 0.070, 0.095), turn, 0.0075 * cut, true);
    m.raise(add(lerp(arm, elbow, 0.36), mul(out, 0.036 * s)), v(0.034, 0.050, 0.040), turn, -0.004 * cut, true);
    m.raise(add(lerp(arm, elbow, 0.60), v(-0.008, -0.036, -0.008)), v(0.032, 0.034, 0.070), [0., -45., 0.], 0.0105 * cut, true);
    m.raise(add(lerp(arm, elbow, 0.45), v(0.008, 0.038, 0.008)), v(0.036, 0.034, 0.085), [0., -45., 0.], 0.0095 * cut, true);
    m.raise(add(lerp(elbow, wrist, 0.20), v(0.022, -0.018, 0.022)), v(0.030, 0.034, 0.070), [0., -45., 0.], 0.007 * cut, true);
    m.raise(add(lerp(elbow, wrist, 0.24), v(-0.016, 0.024, -0.016)), v(0.028, 0.030, 0.075), [0., -45., 0.], 0.005 * cut, true);
    m.raise(add(elbow, v(0.008, 0.034, 0.004)), v(0.020, 0.022, 0.024), [0.; 3], 0.0065, true);
    m.raise(add(lerp(elbow, wrist, 0.95), v(0.012, 0.018, 0.012)), v(0.013, 0.014, 0.016), [0.; 3], 0.0035 * (1. - 0.5 * heavy), true);
    m.pieces
}

/// The middle of each nail of the left hand.
pub fn nails(h: &HumanRecipe, b: &Bones) -> Vec<V3> {
    let wrist = b.at("hand_l");
    let long = unit(sub(wrist, b.at("lowerarm_l")));
    let out = [std::f32::consts::FRAC_1_SQRT_2, 0., std::f32::consts::FRAC_1_SQRT_2];
    let up = unit(sub(out, mul(long, relay_mesh::math::dot(out, long))));
    let k = len(sub(b.at("middle_01_l"), wrist)) / 0.0855 * (0.95 + 0.05 * h.masc as f32);
    ["thumb", "index", "middle", "ring", "pinky"].iter().enumerate().map(|(i, f)| {
        let (a, c) = (b.at(&format!("{f}_02_l")), b.at(&format!("{f}_03_l")));
        // A thumb's nail looks to the side, not up.
        let up = if i == 0 { unit(add(up, [0., -1.6, 0.])) } else { up };
        add(c, add(mul(unit(sub(c, a)), 0.0165 * k), mul(up, 0.0075 * k)))
    }).collect()
}

/// The hand: palm, fingers by their bones, the ball of the thumb and the knuckles.
fn hand(m: &mut Make, h: &HumanRecipe, b: &Bones, out: V3, girth: f32) {
    let wrist = b.at("hand_l");
    let long = unit(sub(wrist, b.at("lowerarm_l")));
    let up = unit(sub(out, mul(long, relay_mesh::math::dot(out, long))));
    // Size by how far the knuckles are.
    let mid = b.at("middle_01_l");
    let k = len(sub(mid, wrist)) / 0.0855;
    let old = h.old();
    let slim = (0.90 + 0.10 * h.masc as f32) * (0.8 + 0.2 * girth) * (1. + 0.06 * h.young());
    let at = |along: f32, y: f32, lift: f32| add(wrist, add(mul(long, along * k), add([0., y * k, 0.], mul(up, lift * k))));
    let palm = [
        (-0.004, [0.0175, 0.0180, 0.0265, 0.0255], [0., 0.]),
        (0.020, [0.0165, 0.0175, 0.0300, 0.0290], [0., 0.]),
        (0.050, [0.0145, 0.0165, 0.0375, 0.0375], [0., -0.001]),
        (0.080, [0.0125, 0.0140, 0.0400, 0.0400], [0., -0.001]),
        (0.092, [0.0105, 0.0110, 0.0385, 0.0395], [-0.001, -0.001]),
    ].map(|(t, r, o): (f32, [f32; 4], [f32; 2])| ring(t * k, r.map(|x| x * k * slim), o.map(|x| x * k), 2.6));
    m.put(Shape::Limb(Box::new(Limb::new(wrist, long, up, &palm, [0.012 * k, 0.005 * k]))), What::Join(0.014 * k), true);
    // The ball of the thumb and the heel of the hand.
    m.bar(at(0.012, -0.018, -0.008), b.at("thumb_02_l"), 0.0150 * k * slim, 0.0115 * k * slim, 0.014 * k, true);
    m.egg(at(0.034, 0.024, -0.008), [0.012 * k, 0.013 * k, 0.028 * k], [0., -45., 0.], 0.014 * k, true);
    for (i, (f, r, tip)) in [("thumb", 0.0108, 0.026), ("index", 0.0088, 0.0215), ("middle", 0.0090, 0.0225), ("ring", 0.0086, 0.0215), ("pinky", 0.0076, 0.0185)].into_iter().enumerate() {
        m.part = Part::Finger(i as u8);
        let j: Vec<V3> = (1..=3).map(|n| b.at(&format!("{f}_0{n}_l"))).collect();
        let r = r * k * slim;
        let d = unit(add(unit(sub(j[2], j[1])), mul(up, if i == 0 { 0. } else { -0.12 })));
        let end = add(j[2], mul(d, tip * k - r * 0.8));
        let melt = 0.0022 * k;
        if i > 0 {
            m.bar(lerp(at(0.045, (j[0][1] - wrist[1]) / k * 0.75, 0.), j[0], 0.3), j[0], r * 1.05, r * 1.12, 0.006 * k, true);
            m.bar(j[0], j[1], r * 1.12, r, melt, true);
        } else {
            m.bar(j[0], j[1], r * 1.15, r * 1.02, 0.008 * k, true);
        }
        m.bar(j[1], j[2], r * 1.01, r * 0.94, 0.002 * k, true);
        m.bar(j[2], end, r * 0.94, r * 0.80, 0.002 * k, true);
        // Knuckles, and the pad of the tip.
        let bump = (0.0011 + 0.0010 * old) * k;
        for p in &j[1..] {
            m.raise(add(*p, mul(up, r * 0.6)), [r * 1.1; 3], [0.; 3], bump, true);
        }
        m.raise(add(end, mul(up, -r * 0.7)), [r * 1.2; 3], [0.; 3], 0.0011 * k, true);
        if i > 0 {
            m.raise(add(j[0], mul(up, r * 1.0)), [r * 1.45; 3], [0.; 3], (0.0028 + 0.001 * old) * k, true);
            // Cords from the wrist to the knuckles.
            m.raise(add(lerp(wrist, j[0], 0.66), mul(up, 0.012 * k)), [0.03 * k, 0.0048 * k, 0.012 * k], [0., 45., 0.], 0.0011 * k * (1. + old), true);
        }
    }
    m.part = Part::Arm;
}
