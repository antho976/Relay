//! The body below the head: its outline by rings along each limb, and what lies under the skin
//! raised on it. Numbers are metres on a body of 1.8 m; what a build changes, changes them.

use super::build::HumanRecipe;
use super::field::{Field, Limb, Part, Piece, Ring, Shape, What};
use crate::rig::grow::{rows, Form};
use relay_mesh::math::{add, len, lerp, mul, sub, V3};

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

    /// The same of an egg that lies along three directions of its own.
    pub fn mold(&mut self, at: V3, r: V3, turn: [V3; 3], h: f32) {
        if h.abs() > 1e-6 { self.put(Shape::Lump(Form::Egg { at, r, turn }), What::Raise(h), true) }
    }

    /// A cord under the skin: a soft curve by some places on it, each with how much of `h` it stands out there.
    pub fn cord(&mut self, points: &[(V3, f32)], wide: f32, h: f32) {
        let mut p = points.to_vec();
        for _ in 0..3 {
            let mix = |a: &(V3, f32), b: &(V3, f32), t: f32| (lerp(a.0, b.0, t), a.1 + (b.1 - a.1) * t);
            p = std::iter::once(p[0]).chain(p.windows(2).flat_map(|w| [mix(&w[0], &w[1], 0.25), mix(&w[0], &w[1], 0.75)])).chain(std::iter::once(p[p.len() - 1])).collect();
        }
        // Eggs so near each other that together they are one ridge.
        let step = wide * 0.45;
        let mut left = 0.;
        for w in p.windows(2) {
            let l = len(sub(w[1].0, w[0].0));
            while left < l {
                let t = left / l.max(1e-9);
                self.raise(lerp(w[0].0, w[1].0, t), [wide; 3], [0.; 3], h * 0.42 * (w[0].1 + (w[1].1 - w[0].1) * t), true);
                left += step;
            }
            left -= l;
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
    let (neck, hips) = (b.at("neck_01"), b.at("pelvis"));
    let far = len(sub(neck, hips));
    // A bent back is measured along it.
    if hips[1] - neck[1] < 0.1 * far { return far / 0.5 }
    let line = ["pelvis", "spine_01", "spine_02", "spine_03", "spine_04", "spine_05", "neck_01"].map(|n| b.at(n));
    line.windows(2).map(|w| len(sub(w[1], w[0]))).sum::<f32>() / 0.5035
}

pub fn pieces(h: &HumanRecipe, b: &Bones) -> Vec<Piece> {
    if let Some(x) = super::brute::of(&h.kind) { return super::sinew::pieces(h, b, &x) }
    if moulded(h) {
        // One skin, and the simple shapes of a body to say which of it is whose.
        let mut all: Vec<Piece> = drawn(h, b).into_iter().filter(|p| matches!(p.what, What::Join(_))).map(Piece::marking).collect();
        all.push(Piece::new(Shape::Stand(super::mould::stand(h, b)), What::Join(0.), Part::Whole));
        let mut m = Make { pieces: all, part: Part::Whole };
        shows(&mut m, h, b);
        return m.pieces;
    }
    drawn(h, b)
}

/// What stands out of a modelled skin the more for its build: the bones that lie right under it and its muscles' edges, which a
/// mean of many people has lost.
fn shows(m: &mut Make, h: &HumanRecipe, b: &Bones) {
    let s = scale(b);
    let (masc, mus, old, young) = (h.masc as f32, h.muscle as f32, h.old(), h.young());
    let heavy = ((h.weight.min(1.) as f32 - 0.5) * 2.).max(0.);
    let lean = ((0.5 - h.weight.min(1.) as f32) * 2.).max(0.);
    let cut = ((0.35 + 1.3 * mus) * (0.75 + 0.5 * masc) * (1. - 0.55 * heavy) * (1. - 0.75 * young) * (1. - 0.35 * old)).max(0.05);
    let v = |x: f32, y: f32, z: f32| -> V3 { [x * s, y * s, z * s] };
    // Each lies on the skin there is.
    let skin = Field::new(m.pieces.iter().filter(|p| p.part == Part::Whole).cloned().collect());
    let on = |p: V3| skin.steps(p, 0.002 * s, 0.03 * s, 6);
    if h.without.iter().all(|w| w != "trunk") && h.has("arms") {
        // Collar bones, bent forward by the neck and back by the shoulder, and the pits over and between them.
        let (neck, arm) = (b.at("neck_01"), b.at("upperarm_l"));
        let (from, to) = (add(neck, v(0.020, -0.060, -0.052)), add(arm, v(-0.010, -0.020, 0.045)));
        let bone = 0.0052 * (1. - 0.85 * heavy) * (1. - 0.5 * young) * (1. + 0.5 * lean + 0.2 * old);
        let cv = |t: f32, up: f32| on(add(lerp(from, to, t), v(0., -0.016 * (t * std::f32::consts::PI * 1.25).sin(), up)));
        m.ridge(&[cv(0., 0.), cv(0.2, 0.001), cv(0.4, 0.002), cv(0.6, 0.002), cv(0.8, 0.001), cv(0.98, 0.)], 0.017 * s, bone * 0.95, true);
        m.ridge(&[cv(0.10, 0.026), cv(0.4, 0.029), cv(0.74, 0.026)], 0.026 * s, -bone * 0.8, true);
        m.raise(cv(0.72, -0.030), v(0.024, 0.03, 0.022), [0.; 3], -0.0032 * (1. - 0.8 * heavy), true);
        m.raise(on(add(neck, v(0., -0.060, -0.040))), v(0.019, 0.03, 0.027), [0.; 3], -0.0030 * (1. - 0.6 * heavy), false);
        m.raise(on(add(arm, v(-0.004, -0.002, 0.05))), v(0.020, 0.020, 0.018), [0., 20., 0.], bone * 0.6, true);
    }
    if h.has("arms") {
        // The elbow's point, and its two sides.
        let elbow = b.at("lowerarm_l");
        let knob = (1. - 0.75 * heavy) * (1. - 0.4 * young) * (1. + 0.5 * lean);
        m.raise(on(add(elbow, v(0.004, 0.045, 0.002))), v(0.020, 0.022, 0.026), [0., 45., 0.], 0.0026 * knob, true);
        super::hand::shows(m, h, b, &on);
    }
    super::foot::shows(m, h, b, s, &on);
    super::muscle::lay(m, h, b, &super::muscle::Build { s, cut: 0.58 * cut * (0.4 + 0.4 * mus) * (1.15 - 0.3 * h.weight.min(1.) as f32) * (1. - 0.35 * heavy), bone: 0.55, heavy, lean, young, breast: (1. - masc).powi(2) * (1. - young) });
    m.pieces.iter_mut().filter(|p| matches!(p.what, What::Raise(_))).for_each(|p| p.part = Part::Whole);
}

/// Whether a body's skin is the one people were modelled with: all but those pressed out of another's shape, and a stylised one.
pub fn moulded(h: &HumanRecipe) -> bool { super::brute::of(&h.kind).is_none() && h.kind != "toon" }

/// A body put together of round shapes.
fn drawn(h: &HumanRecipe, b: &Bones) -> Vec<Piece> {
    let s = scale(b);
    let (masc, mus, old, young) = (h.masc as f32, h.muscle as f32, h.old(), h.young());
    // From lean to heavy about the usual.
    let (fat, lean) = (((h.weight.min(1.) as f32) - 0.5) * 2., ((0.5 - h.weight.min(1.) as f32) * 2.).max(0.));
    let heavy = fat.max(0.);
    // How far muscles stand out: more on a man, less under fat, on a child and with age.
    let cut = ((0.35 + 1.3 * mus) * (0.75 + 0.5 * masc) * (1. - 0.55 * heavy) * (1. - 0.75 * young) * (1. - 0.35 * old)).max(0.05);
    let bulk = 1. + (mus - 0.5) * 0.34 * (0.8 + 0.4 * masc) - 0.07 * lean - 0.08 * young - 0.08 * old;
    // Strong and heavy at once is broad and deep, not only round: a smith's or a wrestler's frame, all of it thicker.
    let stout = ((mus - 0.55) / 0.4).clamp(0., 1.) * heavy.min(1.) * (0.5 + 0.5 * masc) * (1. - young);
    let bulk = bulk * (1. + 0.10 * stout);
    let fem = 1. - masc;
    // With age a woman's waist goes, the belly comes forward and the shoulders draw in.
    let aged = fem * old.min(1.);
    let sh = h.shoulders as f32;
    let hip = h.hips as f32 * (1. - 0.08 * young) * (1.03 - 0.08 * masc);
    let mut m = Make { pieces: Vec::new(), part: Part::Trunk };
    let v = |x: f32, y: f32, z: f32| -> V3 { [x * s, y * s, z * s] };
    let from = |j: V3, x: f32, y: f32, z: f32| add(j, v(x, y, z));

    // ---- trunk
    let neck = b.at("neck_01");
    let belly = heavy * 0.075 + old * 0.014 + aged * 0.022 + young * 0.012;
    let tw = |w: f32| w * (0.40 + 0.60 * sh) * (0.97 + 0.07 * masc) * (1. + 0.07 * stout) * (1. - 0.05 * old);
    let mut rings = vec![
        ring(0.0, [0.060, 0.060, 0.042, 0.055], [0., -0.012], 2.),
        ring(0.045, [0.112, 0.112, 0.066, 0.080], [0., -0.006], 2.),
        ring(0.10, [0.143, 0.143, 0.094, 0.100], [0., 0.], 2.15),
        ring(0.17, [0.155, 0.155, 0.110, 0.099], [0., 0.], 2.25),
        ring(0.24, [0.148 - 0.008 * fem, 0.148 - 0.008 * fem, 0.110 - 0.006 * fem, 0.086], [0., 0.], 2.25),
        ring(0.33, [0.133 - 0.021 * fem + 0.022 * aged + 0.018 * young, 0.133 - 0.021 * fem + 0.022 * aged + 0.018 * young, 0.098 - 0.009 * fem + belly * 0.7, 0.074 - 0.004 * fem], [0., 0.004], 2.2),
        ring(0.42, [0.148 + 0.001 * fem, 0.148 + 0.001 * fem, 0.097 - 0.004 * fem + belly, 0.080], [0., 0.006], 2.2),
        ring(0.50, [0.156 + 0.016 * fem, 0.156 + 0.016 * fem, 0.094 + belly * 0.8, 0.095], [0., 0.], 2.2),
        ring(0.57, [0.142 + 0.022 * fem, 0.142 + 0.022 * fem, 0.080 + belly * 0.5, 0.095], [0., 0.], 2.1),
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
    let thick = (0.045 + 0.014 * masc) * (0.8 + 0.2 * h.head.min(1.4) as f32) * (1. + (mus - 0.5) * 0.3 * masc + 0.12 * fat - 0.14 * young + 0.10 * stout) * s;
    let neck_rings = [(-0.17 * s, 0.55), (-0.11 * s, 0.94), (-0.05 * s, 1.20), (0., 1.10), (nk * 0.5, 0.98), (nk, 0.98), (nk + 0.05 * s, 0.98)].map(|(at, k)| ring(at, [thick * k, thick * k, thick * k * 1.02, thick * k * 1.04], [0.; 2], 2.));
    // Its top is under the skull's back, well behind the chin, and it runs out down the upper back without a step.
    let ahead = add(up, [0., 0.020 * s, 0.]);
    // It runs up, so what is outward for it is -x: its front is then toward -y.
    let n = Limb::new(from(neck, 0., -0.006, 0.), ahead, [-1., 0., 0.], &neck_rings, [0.04 * s, 0.03 * s]);
    m.put(Shape::Limb(Box::new(n)), What::Join(0.045 * s), false);

    // ---- shoulders: the slope of the neck, the collar bones, the shoulder blades
    let arm = b.at("upperarm_l");
    let trap = 0.021 + 0.016 * mus * (0.5 + masc * 0.5);
    // From under the skull's back down to the shoulder's top: the neck comes out of the shoulders as two slopes.
    let side = |t: f32, x: f32, y: f32| add(lerp(neck, head, t), v(x, y, 0.));
    m.bar(side(1.0, 0.016 + 0.006 * masc, 0.018), add(lerp(neck, arm, 0.50), v(0., 0.014, 0.004 + 0.010 * masc)), (0.006 + 0.004 * masc) * s, (0.014 + 0.012 * masc) * s, (0.032 + 0.023 * masc) * s, true);
    m.bar(from(neck, 0.018, 0.022, 0.030), from(arm, -0.018, 0.006, 0.014), trap * s, 0.034 * s, 0.06 * s, true);
    m.egg(add(lerp(neck, arm, 0.55), v(0., 0.012, 0.022)), v(0.060, 0.034, 0.030), [0., 14., 0.], 0.05 * s, true);
    m.bar(from(neck, 0.036, 0.022, -0.055), from(arm, -0.03, 0.02, -0.02), 0.046 * s, 0.036 * s, 0.08 * s, true);

    // ---- seat and hips
    let thigh = b.at("thigh_l");
    let pelvis = b.at("pelvis");
    let seat = 1. + 0.16 * fat + 0.07 * fem + 0.12 * (mus - 0.5) - 0.12 * old;
    m.egg([thigh[0] * 0.86, pelvis[1] + 0.040 * s, thigh[2] - 0.012 * s], v(0.084 * seat * hip, 0.074 * seat, 0.092 * seat), [12., 0., 0.], 0.045 * s, true);

    // ---- chest
    let breast = fem.powi(2) * (1. - young) * (0.75 + 0.45 * h.weight.min(1.) as f32) * 1.3;
    let chest_z = neck[2] - (0.155 + 0.055 * aged) * s;
    let chest_y = b.at("spine_03")[1] - 0.095 * s * (1. + (bulk - 1.) * 0.5) * (0.4 + 0.6 * tw(1.));
    if breast > 0.15 {
        let r = 0.047 * breast.powf(0.7);
        m.egg([0.072 * s * tw(1.), chest_y - (0.004 - 0.012 * aged) * s, chest_z - 0.010 * s], v(r * 1.1, r * (0.95 - 0.15 * aged), r * (1.12 + 0.15 * aged)), [12., 0., 12.], 0.062 * s, true);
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
    let tf = 1. + 0.15 * fat + 0.09 * fem;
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
    // Bulk goes on in front, behind and outside: within there is the other leg.
    let mut thigh_rings = thigh_rings;
    thigh_rings.iter_mut().for_each(|x| x.1[1] /= 1. + 1.2 * (lg - 1.).max(0.));
    m.put(Shape::Limb(Box::new(leg(thigh, knee, &thigh_rings, lg))), What::Join(0.035 * s), true);
    // Between the two and the trunk's end it is plain and smooth, as under cloth.
    m.egg([0., b.at("spine_03")[1] - 0.016 * s, neck[2] - 0.572 * s], v(0.060, 0.062, 0.062), [0.; 3], 0.040 * s, false);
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

    super::foot::foot(&mut m, h, b, s);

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
        (0.90, [0.035, 0.036, 0.0375, 0.0365], [0., 0.]),
        (1.03, [0.034, 0.036, 0.0380, 0.0365], [0., 0.]),
    ], ab, 2.))), What::Join(0.050 * s), true);
    // The shoulder's cap, out past the arm it covers.
    let cap = ab * (0.94 + 0.10 * masc);
    m.egg(add(lerp(arm, elbow, 0.13), mul(out, 0.010 * s)), [0.040 * cap * s, 0.047 * cap * s, 0.078 * s], [0., -45., 0.], 0.022 * s, true);
    m.put(Shape::Limb(Box::new(limb(elbow, wrist, &[
        (-0.05, [0.033, 0.034, 0.0380, 0.0365], [0., 0.]),
        (0.08, [0.036, 0.036, 0.0405, 0.0372], [0., 0.]),
        (0.22, [0.036, 0.036, 0.042, 0.037], [0., 0.]),
        (0.42, [0.032, 0.032, 0.038, 0.034], [0., 0.]),
        (0.68, [0.024, 0.024, 0.030, 0.028], [0., 0.]),
        (0.90, [0.0185, 0.0185, 0.0265, 0.0255], [0., 0.]),
        (1.0, [0.0180, 0.0180, 0.0265, 0.0260], [0., 0.]),
        (1.05, [0.0175, 0.0180, 0.0265, 0.0260], [0., 0.]),
    ], ab * (0.99 + 0.07 * stout), 2.))), What::Join(0.018 * s), true);

    super::hand::hand(&mut m, h, b, ab);

    // ---- what shows through the skin
    m.part = Part::Trunk;
    let y0 = b.at("spine_03")[1];
    let front = |x: f32, z: f32, y: f32| -> V3 { [x * s * tw(1.), y0 + y * s, neck[2] - z * s] };
    // The chest's bulk, and the fold under it.
    let pec = 0.013 * cut * (1. - breast * 0.75).max(0.);
    m.raise(front(0.066, 0.118, -0.105), v(0.098, 0.090, 0.074), [0., 18., 0.], pec, true);
    // Between the two halves of the chest and down the belly.
    m.ridge(&[front(0., 0.075, -0.09), front(0., 0.20, -0.115)], 0.020 * s, -0.0042 * cut, false);
    m.ridge(&[front(0., 0.22, -0.11), front(0., 0.36, -0.10 - belly * 0.7)], 0.015 * s, -0.003 * cut * (1. - heavy), false);
    m.raise(front(0., 0.375, -0.100 - belly), v(0.011, 0.03, 0.013), [0.; 3], -0.009, false);
    m.ridge(&[[0.125 * s * hip, pelvis[1] - 0.07 * s, pelvis[2] - 0.01 * s], [0.03 * s * hip, pelvis[1] - 0.075 * s, pelvis[2] - 0.095 * s]], 0.026 * s, -0.0045 * (0.6 + 0.4 * cut) * (1. - 0.5 * heavy), true);
    // Collar bones, bent forward by the neck and back by the shoulder, and the pits over and between them.
    let cv = |t: f32, up: f32| -> V3 { let p = lerp(from(neck, 0.018, -0.052, -0.05), from(arm, 0.0, -0.012, 0.035), t); add(p, v(0., -0.016 * (t * std::f32::consts::PI * 1.25).sin(), up)) };
    let bone = 0.0068 * (1. - 0.8 * heavy) * (1. - 0.5 * young) * (1. + 0.5 * lean);
    m.ridge(&[cv(0., 0.), cv(0.2, 0.001), cv(0.4, 0.002), cv(0.6, 0.002), cv(0.8, 0.001), cv(0.98, 0.)], 0.013 * s, bone, true);
    m.ridge(&[cv(0.10, 0.021), cv(0.4, 0.023), cv(0.72, 0.022)], 0.020 * s, -bone * 0.95, true);
    m.raise(cv(0.72, -0.030), v(0.024, 0.03, 0.022), [0.; 3], -0.0045 * (1. - 0.8 * heavy), true);
    m.raise(from(neck, 0., -0.055, -0.036), v(0.017, 0.03, 0.024), [0.; 3], -0.0095 * (1. - 0.6 * heavy), false);
    // The shoulder's own point, where the collar bone meets the blade.
    m.raise(add(arm, v(-0.004, -0.002, 0.046)), v(0.020, 0.020, 0.018), [0., 20., 0.], bone * 0.7, true);
    // The two cords of the neck.
    m.ridge(&[from(neck, 0.012, -0.050, -0.035), add(head, v(0.055, 0.012, 0.055))], 0.016 * s, 0.0062 * (1. - 0.7 * heavy) * (0.7 + 0.5 * cut), true);
    if masc > 0.4 {
        m.raise(add(lerp(neck, head, 0.70), v(0., -0.062, 0.)), v(0.015, 0.03, 0.026), [0.; 3], 0.0050 * (masc - 0.3) * (1. - 0.6 * heavy) * (1. - young), false);
    }
    // The back: a blade's bulk, the broad back's.
    m.raise(front(0.088, 0.125, 0.100), v(0.062, 0.06, 0.080), [0., 14., 0.], 0.007 * (0.6 + 0.4 * cut) * (1. - 0.6 * heavy), true);
    m.raise(front(0.125, 0.20, 0.045), v(0.060, 0.085, 0.120), [0., -10., 0.], 0.010 * cut * (0.3 + 0.7 * mus), true);
    // The cleft of the seat.
    m.ridge(&[[0., pelvis[1] + 0.115 * s, pelvis[2] - 0.035 * s], [0., pelvis[1] + 0.105 * s, pelvis[2] - 0.115 * s]], 0.024 * s, -0.020, false);
    // The elbow's point and its two sides, a little of each on any arm.
    m.part = Part::Arm;
    let knob = (1. - 0.75 * heavy) * (1. - 0.4 * young) * (1. + 0.5 * lean);
    let inner = mul(out, -1.);
    m.raise(add(elbow, v(0.004, 0.034, 0.002)), v(0.017, 0.022, 0.024), [0., 45., 0.], 0.0085 * knob, true);
    m.raise(add(add(elbow, mul(inner, 0.034 * s)), v(-0.004, 0.012, 0.006)), v(0.022, 0.022, 0.030), [0.; 3], 0.0036 * knob, true);
    m.raise(add(add(elbow, mul(out, 0.032 * s)), v(-0.004, 0.010, 0.006)), v(0.022, 0.022, 0.030), [0.; 3], 0.0024 * knob, true);
    super::muscle::lay(&mut m, h, b, &super::muscle::Build { s, cut: cut * (0.4 + 0.4 * mus) * (1.15 - 0.3 * h.weight.min(1.) as f32) * (1. - 0.35 * heavy), bone: 1., heavy, lean, young, breast });
    m.pieces
}

/// Where a nail is: a place inside the digit under it, on to its edge, out of it, half its width and length.
#[derive(Debug, Clone, Copy)]
pub struct Nail {
    pub at: V3,
    pub way: V3,
    pub up: V3,
    pub wide: f32,
    pub long: f32,
}
