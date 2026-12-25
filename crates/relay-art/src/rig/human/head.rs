//! The head: its skull, face and ears as shapes under one skin, then what a skin alone cannot be:
//! lids cut open round separate eyes, lips that part, teeth and a tongue behind them, lashes and
//! brows, and the shapes a face makes. Numbers are centimetres on a head 23 cm tall, from the
//! point between the eyes above the ears' openings: x to its left, y to its back, z up.

use super::body::{Bones, Make};
use super::cast::read;
use super::build::HumanRecipe;
use super::field::{Field, Limb, Part, Press, Ring, Shape, What};
use super::skin::Skin;
use crate::rig::grow::{rows, Form};
use relay_mesh::math::{add, cross, dot, len, lerp, mul, sub, unit, V3};

/// Where a face's parts are, for its skin, its eyes, its paint and its shapes. In the model.
#[derive(Debug, Clone, PartialEq, serde::Serialize)]
pub struct Face {
    /// The head's own origin and the length of its centimetre.
    pub at: V3,
    pub cm: f32,
    /// The left eye's middle, radius, and the lids over it.
    pub eye: V3,
    pub ball: f32,
    pub lid: f32,
    /// How far open: above and below the middle, and to the sides, in lid radii; its tilt.
    pub open: [f32; 3],
    pub tilt: f32,
    /// The left corner of the mouth, and its middle, on the line between the lips.
    pub mouth: [V3; 2],
    /// How thick the lips are in centimetres, upper and lower.
    pub lips: [f32; 2],
    pub nose: V3,
    pub nose_wide: f32,
    pub cheek: V3,
    pub ear: V3,
    pub ear_size: f32,
    pub chin: V3,
    pub brow: Vec<V3>,
    /// Where the jaw turns.
    pub hinge: V3,
    /// How far it turns with the mouth wide open.
    pub jaw: f32,
    /// How far round the ball the iris reaches, in radians.
    pub iris: f32,
    /// Where its lids and lips really run, on a head made from the cage.
    pub lines: Option<std::sync::Arc<Lines>>,
}

/// Lines across a face as heights over places, in order.
#[derive(Debug, Clone, PartialEq, serde::Serialize)]
pub struct Lines {
    /// The rims of the upper and lower lid, as [`Face::at_eye`] has them.
    pub lids: [Vec<[f32; 2]>; 2],
    /// Where the red of the upper and the lower lip ends, and the line between them, in the model.
    pub red: [Vec<[f32; 2]>; 2],
    pub line: Vec<[f32; 2]>,
}

impl Face {
    /// A place given in the head's centimetres.
    pub fn p(&self, x: f32, y: f32, z: f32) -> V3 {
        add(self.at, [x * self.cm, y * self.cm, z * self.cm])
    }

    /// A place of the model in the head's centimetres.
    pub fn cm_of(&self, p: V3) -> V3 {
        mul(sub(p, self.at), 1. / self.cm)
    }

    /// Across, up and ahead of the left eye's middle in lid radii, the eye's tilt taken out. A
    /// place on the right is looked at as if on the left.
    pub fn at_eye(&self, p: V3) -> V3 {
        let d = mul(sub([p[0].abs(), p[1], p[2]], self.eye), 1. / self.lid);
        let (s, c) = self.tilt.sin_cos();
        [d[0] * c + d[2] * s, d[2] * c - d[0] * s, -d[1]]
    }

    pub fn off_eye(&self, q: V3) -> V3 {
        let (s, c) = self.tilt.sin_cos();
        add(self.eye, mul([q[0] * c - q[1] * s, -q[2], q[1] * c + q[0] * s], self.lid))
    }

    /// The rims of the upper and lower lid above a place across the eye.
    pub fn rims(&self, x: f32) -> [f32; 2] {
        if let Some(l) = &self.lines { return [read(&l.lids[0], x), read(&l.lids[1], x)] }
        let t = (x / self.open[2]).clamp(-1., 1.);
        // Highest a little toward the nose, lowest a little away from it.
        let up = (1. - (t + 0.12 * (1. - t * t)).abs().powf(2.2)).max(0.);
        let low = (1. - (t - 0.15 * (1. - t * t)).abs().powf(2.2)).max(0.);
        [self.open[0] * up, -self.open[1] * low]
    }

    /// How far inside the opening between the lids a place is, in metres, about; less than 0 outside.
    pub fn in_eye(&self, p: V3) -> f32 {
        let q = self.at_eye(p);
        if q[2] < 0. || len(q) > 1.6 {
            return -self.lid;
        }
        let [up, low] = self.rims(q[0]);
        let side = self.open[2] - q[0].abs();
        ((up - q[1]).min(q[1] - low).min(side * 1.5)) * self.lid * 0.8
    }

    /// The height of the line between the lips over a place across the mouth, both from the head's middle.
    pub fn lips_at(&self, x: f32) -> f32 {
        if let Some(l) = &self.lines { return read(&l.line, x.abs()) }
        let (mid, end) = (self.mouth[1], self.mouth[0]);
        let t = (x.abs() / end[0].max(1e-6)).min(1.6);
        // Low in the middle, up beside it, down to the corner.
        let bow = 0.07 * (1. - (t * 2.6 - 0.9).powi(2)).max(-0.6) - 0.02;
        mid[2] + (end[2] - mid[2]) * t * t + bow * self.cm * (1. - t).max(0.)
    }

    /// How high the red of the upper and lower lip is over a place across the mouth, in metres.
    pub fn lip_high(&self, x: f32) -> [f32; 2] {
        if let Some(l) = &self.lines { let m = read(&l.line, x.abs()); return [(read(&l.red[0], x.abs()) - m).max(0.), (m - read(&l.red[1], x.abs())).max(0.)] }
        let t = (x.abs() / self.mouth[0][0].max(1e-6)).min(1.);
        let round = (1. - t * t).max(0.);
        // Two peaks with a dip between them above, one full curve below.
        let bow = 1. + 0.10 * (-((t - 0.24) / 0.16).powi(2)).exp() - 0.20 * (-(t / 0.11).powi(2)).exp();
        [self.lips[0] * round.powf(0.75) * bow * self.cm, self.lips[1] * round.powf(0.62) * self.cm]
    }

    /// Where on the lips a place is: 0 between them, 1 at the upper lip's edge, -1 at the lower's, further beyond.
    pub fn on_lips(&self, p: V3) -> f32 {
        let v = p[2] - self.lips_at(p[0]);
        let [up, low] = self.lip_high(p[0]);
        v / if v > 0. { up } else { low }.max(self.cm * 0.02)
    }

    /// How far above where hair begins to grow a place is, in centimetres; less than 0 on the face and neck.
    pub fn above_hairline(&self, p: V3) -> f32 {
        hairline(self.cm_of([p[0].abs(), p[1], p[2]]))
    }

    /// How far the lips stand out of the face at a place, `most` in centimetres above and below.
    fn lip_out(&self, p: V3, most: [f32; 2]) -> f32 {
        let end = self.mouth[0][0];
        let t = p[0].abs() / end;
        let v = p[2] - self.lips_at(p[0]);
        let [up, low] = self.lip_high(p[0]);
        let (high, most) = if v > 0. { (up, most[0]) } else { (low, most[1]) };
        let round = (1. - t * t).max(0.).powf(0.55);
        let a = v.abs();
        // Rolled out from the line between them, flatter toward the edge, which is a small ridge of its own.
        let s = a / high.max(self.cm * 0.05);
        let roll = if s < 1. { let up = (s / 0.42).min(1.); 0.8 + 0.2 * (1. - (1. - up) * (1. - up)) - 0.42 * ((s - 0.42) / 0.58).max(0.).powi(2) } else { 0.58 * (1. - ease((a - high) / (0.5 * self.cm))) };
        let part = 0.03 * (-(a / (0.15 * self.cm)).powi(2)).exp() * ease((1.12 - t) / 0.2);
        (most * round * roll - part) * self.cm
    }
}

/// How far above where hair begins to grow a place on the left of any head is, all in its own centimetres.
pub fn hairline(l: V3) -> f32 {
    // Round the head from the forehead: high in front, in at the temples, down before the ear, over it, and to the nape.
    let round = l[0].atan2(1. - l[1]);
    const LINE: [(f32, f32); 10] = [(0., 6.9), (0.35, 7.0), (0.62, 5.8), (0.85, 3.8), (1.12, 2.6), (1.30, 0.2), (1.55, 1.8), (1.95, -0.6), (2.4, -4.4), (3.2, -5.6)];
    let k = LINE.windows(2).find(|w| round < w[1].0).unwrap_or(&LINE[8..]);
    let t = ((round - k[0].0) / (k[1].0 - k[0].0)).clamp(0., 1.);
    l[2] - (k[0].1 + (k[1].1 - k[0].1) * t * t * (3. - 2. * t))
}

/// What the head's skin is grown on, and where its parts are.
pub fn pieces(h: &HumanRecipe, b: &Bones, m: &mut Make) -> Face {
    let (masc, old, young) = (h.masc as f32, h.old(), h.young());
    let heavy = ((h.weight.min(1.) as f32) - 0.5) * 2.;
    let lean = (-heavy).max(0.);
    let heavy = heavy.max(0.);
    let f = |n: &str| h.face(n);
    m.part = Part::Head;
    // The template's head stands on its bone at the chin's height.
    let top = h.height as f32;
    let head = b.at("head");
    let tall = top - head[2];
    let cm = tall / 23.2;
    let at = [0., head[1] + 1.4 * cm, head[2] + 11.7 * cm];
    let p = |x: f32, y: f32, z: f32| add(at, [x * cm, y * cm, z * cm]);
    let r3 = |x: f32, y: f32, z: f32| [x * cm, y * cm, z * cm];

    // ---- skull
    let skull = 1. + 0.09 * f("skull") + 0.05 * young;
    let fore = f("forehead") + 0.35 * young;
    let jaw = 1. + 0.16 * f("jaw_wide") + 0.17 * (masc - 0.5) - 0.05 * young + 0.05 * heavy;
    // The lower face is longer or shorter from the eyes down.
    let long = 1. + 0.12 * f("jaw_long") - 0.10 * young + 0.05 * (masc - 0.5);
    let z = |z: f32| if z < 0. { z * long } else { z };
    m.egg(p(0., 0.9, 2.9), r3(7.4 * skull, 9.2 * skull, 8.6 * skull), [0.; 3], 1.5 * cm, false);
    m.egg(p(0., -2.9, 3.2 + 0.4 * fore), r3(6.4 * skull, 6.45 * (1. + 0.03 * fore), 6.2 * skull), [0.; 3], 2.0 * cm, false);
    // ---- face, from the brow to the chin
    let ring = |at: f32, x: f32, front: f32, back: f32, sq: f32| Ring { at: at * cm, r: [x * cm, x * cm, front * cm, back * cm], off: [0., 0.], square: sq };
    let chinned = f("chin");
    let narrow = 0.45 + 0.55 * jaw;
    let face = [
        ring(0., 6.45, 5.35, 4., 2.2),
        ring(-z(-2.0) + 1.5, 6.25 + 0.25 * f("cheekbones"), 5.05, 4., 2.3),
        ring(-z(-4.5) + 1.5, 5.75 * narrow + 0.35 * heavy, 5.35, 4., 2.25),
        ring(-z(-6.6) + 1.5, 4.95 * narrow + 0.45 * heavy, 5.60, 3.8, 2.2),
        ring(-z(-8.6) + 1.5, 3.95 * jaw + 0.45 * heavy, 5.55, 3.0, 2.1),
        ring(-z(-9.9) + 1.5, 2.75 * jaw + 0.35 * heavy, 5.2 + 0.25 * chinned, 1.6, 2.1),
    ];
    m.put(Shape::Limb(Box::new(Limb::new(p(0., -3.5, 1.5), [0., 0., -1.], [1., 0., 0.], &face, [1.2 * cm, 1.1 * cm]))), What::Join(1.6 * cm), false);
    // The jaw's edge, from under the ear to the chin.
    let gonion = p(4.35 * jaw + 0.12 * masc, -1.5, z(-6.5 - 0.5 * masc));
    let chin = p(0., -8.25 - 0.5 * chinned - 0.2 * (masc - 0.5) + 0.3 * young, z(-10.0 - 0.35 * chinned));
    m.bar(gonion, p(1.25 * jaw, -7.5 - 0.3 * chinned, z(-10.0)), (0.85 + 0.25 * masc) * cm, 1.05 * cm, 2.2 * cm, true);
    m.bar(p(5.35 * (0.5 + 0.5 * jaw), -0.9, -2.5), gonion, 0.95 * cm, 0.95 * cm, 1.8 * cm, true);
    m.egg(chin, r3(1.45 + 0.75 * masc + 0.2 * chinned, 1.45 + 0.12 * chinned, 1.25), [0.; 3], 1.7 * cm, false);
    if heavy > 0.1 {
        m.egg(p(0., -5.0, z(-10.9)), r3(3.6, 3.2, 1.6 + 1.2 * heavy), [0.; 3], 2.5 * cm, false);
    }
    // ---- mouth: a mound, then the lips on it
    let out = f("mouth_out");
    let mw = (2.45 + 0.65 * f("mouth_wide") + 0.12 * masc - 0.25 * young) * 1.0;
    let my = -9.45 - 0.45 * out;
    let mz = z(-7.0);
    m.egg(p(0., -6.9 - 0.4 * out, mz + 0.5), r3(3.2, 2.95, 3.0), [0.; 3], 1.6 * cm, false);
    let full = 1. + 0.55 * f("lips") - 0.36 * (masc - 0.5) - 0.35 * old;
    let corner = p(mw, my + 1.35, mz + 0.02);
    let lips = [0.74 * full.max(0.25), 0.94 * full.max(0.25)];

    // ---- nose
    let nl = f("nose_long") + 0.45 * (masc - 0.5) - 0.55 * young + 0.12 * old;
    let nw = 1. + 0.32 * f("nose_wide") + 0.24 * (masc - 0.5);
    let hump = f("nose_bridge") + 0.35 * (masc - 0.5) - 0.8 * young;
    let up = f("nose_tip") + 0.25 * (1. - masc) + 0.5 * young;
    let tip_z = z(-4.05) - 0.45 * nl + 0.30 * up;
    let tip_y = -11.35 - 0.95 * nl - 0.12 * (masc - 0.5);
    // A wedge out of the face: narrow along its ridge, deeper and wider down to the tip.
    let (root, foot) = (p(0., -8.45, 1.1), p(0., -9.15, tip_z - 0.25));
    let long = len(sub(foot, root));
    let deep = (-9.15 - tip_y) - 0.55;
    let slim = nw.sqrt();
    let wedge = [(0., 0.80, 0.42 + 0.10 * hump), (0.22, 0.78, 0.60 + 0.30 * hump), (0.5, 0.92 * slim, 0.62 * deep + 0.36 * hump), (0.8, 1.0 * nw, 0.95 * deep + 0.08 * hump), (1., 1.0 * nw, 0.98 * deep)]
        .map(|(t, wide, front)| Ring { at: t * long, r: [wide * cm, wide * cm, front.max(0.3) * cm, 0.9 * cm], off: [0.; 2], square: 1.8 });
    m.put(Shape::Limb(Box::new(Limb::new(root, sub(foot, root), [1., 0., 0.], &wedge, [0.8 * cm, 0.35 * cm]))), What::Join(0.75 * cm), false);
    let tip = p(0., tip_y + 0.75, tip_z);
    m.egg(tip, r3(0.88 * slim, 0.85, 0.78), [0.; 3], 0.55 * cm, false);
    let tip = p(0., tip_y, tip_z);
    let wing = p(1.02 * nw, tip_y * 0.45 - 9.3 * 0.55, tip_z - 0.18);
    m.egg(wing, r3(0.52 * slim, 0.95, 0.58), [0., 0., -14.], 0.42 * cm, true);
    m.bar(p(0., tip_y + 0.6, tip_z - 0.55), p(0., tip_y + 1.9 + 0.5 * nl, tip_z - 0.95), 0.34 * cm, 0.42 * cm, 0.4 * cm, false);

    // ---- ears
    let es = (1. + 0.38 * f("ears") + 0.09 * old - 0.02 * young) * (0.86 + 0.08 * masc);
    let ear = p(6.75 * (0.45 + 0.55 * skull), 1.15, -1.0);
    ears(m, ear, es * cm, f("ears_out"), f("ears_point").max(0.));

    // ---- eyes: sockets, then the lids as a ball that is cut open later
    let size = 1. + 0.42 * f("eye_size") + 0.12 * young + 0.10 * (0.5 - masc);
    let deep = f("eye_deep") + 0.3 * (masc - 0.5) - 0.3 * young + 0.15 * old;
    let ball = 1.31 * size;
    let lid = ball + 0.11 * (0.6 + 0.4 * size);
    let ex = 3.15 + 0.42 * f("eye_wide") + 0.22 * (size - 1.) * 3.;
    let ey = -8.42 + 0.35 * deep + lid * 0.98;
    let eye = p(ex, ey, 0.);
    m.raise(p(ex + 0.1, -9.0, -0.15), r3(2.7 * size.sqrt(), 3.4, 2.1 * size.sqrt()), [0., 0., 18.], -(0.52 + 0.30 * deep) * cm, true);
    // The inner corner lies deeper, beside the nose.
    m.raise(p(1.35, -9.0, 0.15), r3(0.95, 1.8, 1.4), [0.; 3], -0.34 * cm, true);
    m.egg(eye, [lid * cm; 3], [0.; 3], 0.60 * cm, true);
    let open = 1. + 0.38 * f("eye_open") - 0.16 * old;
    let tilt = 0.07 + 0.16 * f("eye_tilt") - 0.05 * old;
    let wide = [0.41 * open - 0.10 * f("lids"), 0.36 * open, 0.89];

    let mut face = Face {
        at, cm, eye, ball: ball * cm, lid: lid * cm, open: wide, tilt, mouth: [corner, p(0., my, mz)], lips, nose: tip, nose_wide: nw,
        cheek: p(4.5, -7.6, z(-3.6)), ear, ear_size: es, chin, brow: Vec::new(), hinge: p(5.6, -0.6, -1.8), jaw: 0.26, iris: IRIS, lines: None,
    };

    // ---- what is raised and dented
    let brow = 0.16 + 0.55 * f("brow").max(-0.3) + 0.36 * (masc - 0.5) - 0.12 * young;
    m.raise(p(2.6, -8.9, 1.95 - 0.15 * masc), r3(2.5, 2.4, 1.15), [0., -4., 10.], brow * cm, true);
    m.raise(p(4.9, -7.7, 1.55), r3(1.7, 2.0, 1.25), [0.; 3], brow * 0.7 * cm, true);
    m.raise(p(0., -9.2, 1.9), r3(1.5, 1.8, 1.2), [0.; 3], brow * 0.45 * cm, false);
    // Temples, cheek bones, the hollow and the fullness of the cheek.
    m.raise(p(6.6, -4.6, 2.4), r3(2.2, 3.2, 3.0), [0.; 3], -(0.28 + 0.2 * lean + 0.15 * old - 0.25 * young) * cm, true);
    let bones = 0.42 + 0.42 * f("cheekbones") + 0.12 * lean - 0.25 * young - 0.1 * heavy;
    m.raise(p(4.9, -7.0, z(-2.7)), r3(2.5, 3.0, 1.7), [0., -14., 30.], bones * cm, true);
    let full_cheek = 0.55 * f("cheeks") + 0.6 * heavy + 0.55 * young + 0.35 * (0.5 - masc) - 0.55 * lean - 0.25 * old - 0.06;
    m.raise(p(4.35, -7.2, z(-5.4)), r3(2.6, 3.2, 2.6), [0.; 3], full_cheek * 0.8 * cm, true);
    m.raise(p(5.3, -5.4, z(-5.6)), r3(2.0, 3.0, 2.4), [0.; 3], -(0.20 + 0.2 * lean + 0.12 * f("cheekbones")) * (1. - heavy) * (1. - young) * cm, true);
    // From the wings of the nose past the mouth, deeper with age.
    let fold = 0.07 + 0.20 * old + 0.05 * heavy;
    m.ridge(&[p(1.65 * nw, -9.9, tip_z + 0.1), p(2.75, -9.4, z(-5.6)), p(3.2, -8.7, mz + 0.1)], 0.62 * cm, -fold * cm, true);
    if old > 0.2 {
        m.ridge(&[p(2.9, -8.6, mz - 0.6), p(2.9, -8.3, z(-8.7))], 0.6 * cm, -0.16 * old * cm, true);
        m.raise(p(3.9, -6.6, z(-9.0)), r3(1.6, 2.4, 1.5), [0.; 3], 0.45 * old * cm, true);
        m.raise(p(ex, -8.6, -1.75), r3(1.8, 1.6, 0.8), [0.; 3], 0.20 * old * cm, true);
    }
    // The groove under the nose, that under the lower lip, and the corners of the mouth.
    m.raise(p(0., my - 0.35, (tip_z - 0.9 + mz + lips[0]) / 2.), r3(0.45, 1.2, 0.95), [0.; 3], -0.14 * cm, false);
    m.raise(p(0., my, mz - lips[1] - 0.55), r3(2.3, 1.9, 0.95), [0.; 3], -0.26 * cm, false);
    m.raise(p(mw + 0.12, my + 1.2, mz), r3(1.1, 1.6, 0.9), [0.; 3], -0.12 * cm, true);
    let of = face.clone();
    let stand = [0.40 + 0.10 * full, 0.40 + 0.16 * full];
    m.put(Shape::Lump(Form::Egg { at: p(0., my, mz), r: r3(mw + 0.8, 2.4, 2.0), turn: rows([0.; 3]) }), What::Press(Press(std::sync::Arc::new(move |q| of.lip_out(q, stand)))), false);
    m.raise(chin_dent(chin, cm), r3(0.45, 0.9, 0.7), [0.; 3], -0.10 * (masc - 0.4).max(0.) * cm, false);
    // The fold of the upper lid, and the lid's own fullness over it.
    let of = face.clone();
    let deep = 0.13 - 0.05 * old;
    m.put(Shape::Lump(Form::Egg { at: eye, r: [lid * 1.7 * cm; 3], turn: rows([0.; 3]) }), What::Press(Press(std::sync::Arc::new(move |q| {
        let e = of.at_eye(q);
        if e[2] < 0. || e[0].abs() > 1.25 { return 0. }
        let over = (e[1] - of.rims(e[0])[0] - 0.30 - 0.06 * (1. - e[0] * e[0])) / 0.13;
        -deep * of.cm * (-over * over).exp() * ease((1.25 - e[0].abs()) / 0.5)
    }))), true);
    m.raise(p(ex + 0.35, -8.75, 1.3 * size.sqrt()), r3(2.1, 1.7, 0.75), [0., 6., 0.], (0.13 + 0.25 * f("lids") + 0.22 * old) * cm, true);
    // Nostrils last: they go in from below.
    let hole = p(0.60 * nw, tip_y * 0.55 - 9.3 * 0.45, tip_z - 0.95);
    m.put(Shape::Lump(Form::Egg { at: hole, r: r3(0.30 * nw, 0.52, 0.52), turn: rows([-18., 12., -14.]) }), What::Take(0.22 * cm), true);

    let arch = 0.24 * (1. - masc) + 0.04;
face.brow = [(1.35, 1.72, 0., -9.1), (2.4, 1.98, 0.6, -9.0), (3.6, 2.12, 1.0, -8.6), (4.65, 1.88, 0.75, -8.0), (5.4, 1.45, 0.35, -7.2)].iter().map(|(x, zz, k, y)| p(x + (ex - 3.15), *y, zz + arch * k + 0.15 * (size - 1.) * 4. - 0.25 * f("brow").max(0.) - 0.16)).collect();
    face
}

fn chin_dent(chin: V3, cm: f32) -> V3 {
    add(chin, [0., -1.2 * cm, 0.1 * cm])
}

/// The outer ear: a plate that stands off the head, its rolled rim, the ridge inside it, the
/// hollow that leads in, and the lobe. Drawn out to a point for those that have one.
fn ears(m: &mut Make, at: V3, k: f32, out: f32, point: f32) {
    // Back and a little outward; up and a little back; out of the ear's face.
    let off = 0.42 + 0.32 * out;
    let (s, c) = off.sin_cos();
    let back = [s, c, 0.];
    let up = unit([0.10, 0.16 + 0.35 * point, 1.]);
    let face = unit(cross(back, up));
    let face = if face[0] < 0. { mul(face, -1.) } else { face };
    let q = |a: f32, b: f32, o: f32| {
        // The point draws its upper half up and back.
        let t = ((b - 0.6) / 2.6).clamp(0., 1.);
        let (a, b) = (a * (1. - 0.45 * point * t) + 1.6 * point * t * t, b + 3.4 * point * t * t);
        add(at, add(mul(back, a * k), add(mul(up, b * k), mul(face, o * k))))
    };
    let turn = [back, up, face];
    let plate = |m: &mut Make, a: V3, r: V3, melt: f32| m.put(Shape::Lump(Form::Egg { at: a, r: mul(r, k), turn }), What::Join(melt * k), true);
    // The plate, a little cupped.
    plate(m, q(0.55, 0.55, 0.0), [1.55, 2.45, 0.34], 0.35);
    plate(m, q(0.15, -1.2, 0.0), [1.0, 1.6, 0.38], 0.4);
    if point > 0.05 {
        m.bar(q(0.5, 1.9, 0.), q(0.55, 3.0, 0.02), 0.5 * k, 0.24 * k, 0.5 * k, true);
    }
    // Where it joins the head.
    m.bar(q(-0.45, 1.3, -0.35), q(-0.5, -1.4, -0.35), 0.5 * k, 0.5 * k, 0.7 * k, true);
    // The rim.
    let rim: [(f32, f32, f32, f32); 8] = [(-0.62, 0.35, 0.20, 0.26), (-0.60, 1.50, 0.26, 0.30), (-0.10, 2.50, 0.26, 0.33), (0.75, 2.90, 0.26, 0.34), (1.60, 2.40, 0.28, 0.34), (1.98, 1.30, 0.30, 0.33), (1.80, 0.00, 0.26, 0.31), (1.25, -1.20, 0.18, 0.32)];
    for w in rim.windows(2) {
        m.bar(q(w[0].0, w[0].1, w[0].2), q(w[1].0, w[1].1, w[1].2), w[0].3 * k, w[1].3 * k, 0.25 * k, true);
    }
    // The lobe, the ridge inside the rim, and the flap before the opening.
    plate(m, q(0.20, -2.25, 0.08), [0.85, 0.85, 0.42], 0.5);
    let ridge: [(f32, f32, f32); 3] = [(0.80, 1.30, 0.28), (0.98, 0.10, 0.30), (0.45, -1.20, 0.30)];
    for w in ridge.windows(2) {
        m.bar(q(w[0].0, w[0].1, 0.24), q(w[1].0, w[1].1, 0.26), w[0].2 * k, w[1].2 * k, 0.3 * k, true);
    }
    m.egg(q(-0.62, -0.45, 0.24), [0.36 * k; 3], [0.; 3], 0.35 * k, true);
    // The hollow.
    m.put(Shape::Lump(Form::Egg { at: q(0.12, -0.15, 0.50), r: [0.62 * k, 0.95 * k, 0.52 * k], turn }), What::Take(0.3 * k), true);
}

/// A piece of the head beside its skin: its triangles, and each point's bone is the head.
#[derive(Debug, Clone, Default)]
pub struct Extra {
    pub mat: &'static str,
    pub skin: Skin,
}

/// What each point is to the shapes of the face, by what was cut and added.
#[derive(Debug, Clone, Default)]
pub struct Marks {
    /// 1 under the line between the lips, -1 over it: told by which side of the cut a point is.
    pub lip: Vec<i8>,
    /// For a point on a lid's rim or a lash, the place on the lid it goes with.
    pub lid: Vec<Option<V3>>,
    /// Inside the mouth: how far down the jaw takes it, 0 to 1.
    pub inside: Vec<Option<f32>>,
    /// Painted as the inside of the mouth.
    pub wet: Vec<bool>,
}

/// The half head's skin cut open at the eye and the mouth, the lids given their edge and the
/// mouth its inside. Gives what each point is, and says which triangles are the mouth's.
pub fn open(s: &mut Skin, f: &Face) -> Marks {
    let near_eye = |p: V3| if len(sub(p, f.eye)) < f.lid * 1.5 { f.in_eye(p) } else { -f.lid };
    // ---- the eye
    let (over, _) = s.score(&near_eye, f.cm * 0.10);
    let mut k = 0;
    s.tris.retain(|_| { k += 1; !over[k - 1] });
    s.compact();
    let rims: Vec<(u32, u32)> = s.rims().into_iter().filter(|(a, b)| [a, b].iter().all(|v| { let p = s.at[**v as usize]; p[0] > 1e-6 && len(sub(p, f.eye)) < f.lid * 1.4 })).collect();
    let mut marks = Marks { lip: vec![0; s.at.len()], lid: vec![None; s.at.len()], inside: vec![None; s.at.len()], wet: Vec::new() };
    // Away from the middle of the opening.
    let ahead = unit(sub(f.off_eye([0., 0.05, 1.]), f.eye));
    lids(s, &mut marks, &rims, f.eye, ahead, f.ball);
    mouth(s, f, &mut marks);
    marks
}

/// The rim of an eye's opening turned in to the ball, and a little way on behind the lid.
pub fn lids(s: &mut Skin, marks: &mut Marks, rims: &[(u32, u32)], eye: V3, ahead: V3, ball: f32) {
    let mut turned = std::collections::HashMap::new();
    for (a, b) in rims {
        let mut ring = |s: &mut Skin, marks: &mut Marks, v: u32| -> [u32; 2] {
            *turned.entry(v).or_insert_with(|| {
                let p = s.at[v as usize];
                let d = unit(sub(p, eye));
                let side = unit(sub(d, mul(ahead, dot(d, ahead))));
                let n = s.at.len() as u32;
                s.at.push(add(eye, mul(d, ball * 1.012)));
                s.at.push(add(eye, mul(unit(add(d, mul(side, 0.22))), ball * 0.985)));
                for _ in 0..2 {
                    marks.lip.push(0);
                    marks.lid.push(Some(p));
                    marks.inside.push(None);
                }
                [n, n + 1]
            })
        };
        let (x, y) = (ring(s, marks, *a), ring(s, marks, *b));
        s.tris.extend([[*b, *a, x[0]], [*b, x[0], y[0]], [y[0], x[0], x[1]], [y[0], x[1], y[1]]]);
    }
}

/// Cuts the skin along the line between the lips and hangs the mouth's inside in the cut.
fn mouth(s: &mut Skin, f: &Face, marks: &mut Marks) {
    let end = f.mouth[0];
    let over = |p: V3| if p[1] < end[1] + 0.8 * f.cm && p[0] < end[0] + 0.9 * f.cm && (p[2] - end[2]).abs() < 1.5 * f.cm { p[2] - f.lips_at(p[0]) } else { f32::NAN };
    let (up, on) = s.score(&over, f.cm * 0.09);
    marks.lip.resize(s.at.len(), 0);
    marks.lid.resize(s.at.len(), None);
    marks.inside.resize(s.at.len(), None);
    // Only where a triangle over the line meets one under it: a point that lies on it by chance is one side's.
    let mut met: std::collections::HashMap<(u32, u32), u8> = std::collections::HashMap::new();
    for (t, up) in s.tris.iter().zip(&up) {
        for k in 0..3 {
            let (a, b) = (t[k], t[(k + 1) % 3]);
            if on[a as usize] && on[b as usize] {
                *met.entry(super::skin::edge(a, b)).or_default() |= if *up { 1 } else { 2 };
            }
        }
    }
    let mut on = vec![false; s.at.len()];
    met.iter().filter(|(_, m)| **m == 3).for_each(|((a, b), _)| { on[*a as usize] = true; on[*b as usize] = true });
    // Which lip each point near the line is of: its triangles say, where it is by a hair does not.
    // One with some of both is cut in two as the line's own are.
    let mut of = vec![0u8; s.at.len()];
    for (t, up) in s.tris.iter().zip(&up) {
        t.iter().for_each(|v| of[*v as usize] |= if *up { 1 } else { 2 });
    }
    for (v, of) in of.iter().enumerate() {
        let p = s.at[v];
        if p[0] < end[0] * 0.97 && over(p).abs() < 0.35 * f.cm && p[1] < end[1] + 0.4 * f.cm {
            on[v] |= *of == 3;
            marks.lip[v] = match of { 1 => -1, 2 => 1, _ => 0 };
        }
    }
    let slit = |s: &Skin, v: u32| on[v as usize] && s.at[v as usize][0] < end[0] && s.at[v as usize][1] < end[1] + 0.4 * f.cm;
    // Two of each point on the line but the last: one for each lip.
    let mut low = std::collections::HashMap::new();
    for (t, up) in up.iter().enumerate() {
        if *up { continue }
        for k in 0..3 {
            let v = s.tris[t][k];
            if slit(s, v) {
                s.tris[t][k] = *low.entry(v).or_insert_with(|| {
                    s.at.push(s.at[v as usize]);
                    marks.lip.push(1);
                    marks.lid.push(None);
                    marks.inside.push(None);
                    s.at.len() as u32 - 1
                });
            }
        }
    }
    let gap = f.cm * 0.004;
    let mut line: Vec<(u32, u32)> = low.iter().map(|(a, b)| (*a, *b)).collect();
    line.sort_unstable();
    line.sort_by(|a, b| s.at[a.0 as usize][0].total_cmp(&s.at[b.0 as usize][0]));
    // One smooth line, whatever the triangles that were cut, and behind the lips' fronts.
    for _ in 0..3 {
        let y: Vec<f32> = line.iter().map(|l| s.at[l.0 as usize][1]).collect();
        for (i, l) in line.iter().enumerate() {
            let (a, b) = (y[i.saturating_sub(1)], y[(i + 1).min(y.len() - 1)]);
            let p = s.at[l.0 as usize];
            let p = [p[0], 0.5 * p[1] + 0.25 * (a + b), f.lips_at(p[0])];
            s.at[l.0 as usize] = p;
            s.at[l.1 as usize] = p;
        }
    }
    for (a, b) in &line {
        let p = s.at[*a as usize];
        let y = p[1] + 0.12 * f.cm * ease((1.05 - p[0] / end[0]) / 0.25);
        s.at[*a as usize][1] = y;
        s.at[*b as usize][1] = y;
    }
    for (a, b) in &line {
        marks.lip[*a as usize] = -1;
        s.at[*a as usize][2] += gap;
        s.at[*b as usize][2] -= gap;
    }
    if line.len() < 3 {
        return;
    }
    // ---- inside: rings back from the lips, wide behind the teeth, closed at the throat.
    // (how far back, how far up and down from the line, how wide, all in centimetres)
    let depth = [(0.30, 0.02, 0.95), (0.75, 0.55, 0.94), (1.5, 1.35, 0.96), (3.0, 1.7, 0.95), (4.6, 1.2, 0.7)];
    let mut push = |s: &mut Skin, p: V3, down: f32| -> u32 {
        s.at.push(p);
        marks.lip.push(0);
        marks.lid.push(None);
        marks.inside.push(Some(down));
        s.at.len() as u32 - 1
    };
    let first = s.tris.len();
    let mut last: (Vec<u32>, Vec<u32>) = (line.iter().map(|l| l.0).collect(), line.iter().map(|l| l.1).collect());
    // The corner is one point for both lips: the skin's own at the end of the cut.
    let corner = {
        let e = line[line.len() - 1].0;
        let mut next: Vec<u32> = s.tris.iter().filter(|t| t.contains(&e)).flatten().copied().filter(|v| on.get(*v as usize) == Some(&true) && !low.contains_key(v) && s.at[*v as usize][0] > s.at[e as usize][0]).collect();
        next.sort_unstable();
        next.first().copied()
    };
    let base: Vec<V3> = line.iter().map(|l| lerp(s.at[l.0 as usize], s.at[l.1 as usize], 0.5)).collect();
    let mut side = corner;
    for (back, half, wide) in depth {
        let (mut a, mut b) = (Vec::new(), Vec::new());
        for p in &base {
            let t = p[0] / end[0];
            let round = (1. - t * t).max(0.04).sqrt();
            let y = p[1] + back * f.cm;
            // How it follows the jaw is what the lips before it do.
            let part = 0.5 * (1. - t * t).max(0.).powf(0.6);
            a.push(push(s, [p[0] * wide, y, p[2] + half * round * f.cm * 0.8], 0.5 - part));
            b.push(push(s, [p[0] * wide, y, p[2] - half * round * f.cm], 0.5 + part));
        }
        for i in 0..base.len() - 1 {
            // Seen from inside the mouth.
            s.tris.extend([[last.0[i], last.0[i + 1], a[i + 1]], [last.0[i], a[i + 1], a[i]], [last.1[i + 1], last.1[i], b[i]], [last.1[i + 1], b[i], b[i + 1]]]);
        }
        let e = base.len() - 1;
        let q = base[e];
        let c = push(s, [q[0] * wide + 0.12 * f.cm, q[1] + (back + 0.1) * f.cm, q[2]], 0.5);
        if let Some(was) = side {
            s.tris.extend([[last.0[e], was, c], [last.0[e], c, a[e]], [was, last.1[e], b[e]], [was, b[e], c]]);
        } else {
            s.tris.push([a[e], last.0[e], c]);
        }
        side = Some(c);
        last = (a, b);
    }
    // The throat.
    for i in 0..base.len() - 1 {
        s.tris.extend([[last.0[i], last.0[i + 1], last.1[i + 1]], [last.0[i], last.1[i + 1], last.1[i]]]);
    }
    if let Some(c) = side {
        let e = base.len() - 1;
        s.tris.push([last.0[e], c, last.1[e]]);
    }
    marks.wet = (0..s.tris.len()).map(|t| t >= first).collect();
}

/// How far round the ball from its front the iris reaches, in radians.
pub const IRIS: f32 = 0.50;

/// A ball for the left eye, its pole ahead so that iris and pupil lie in rings; its hidden back is left out.
/// `fine`: 0 in the smallest figure, 1 where triangles are plenty.
pub fn eye(f: &Face, fine: f32) -> Skin {
    // The clear front of the eye is a smaller ball that stands out of the white.
    let out = |a: f32| 1. + 0.052 * (1. - (a / 0.60).powi(2)).max(0.).powf(1.35);
    if f.iris < IRIS {
        let k = f.iris / IRIS;
        let rows: Vec<f32> = if fine < 0.5 { vec![0.16 * k, 0.34 * k, f.iris, 0.60, 1.10, 1.7] } else { vec![0.10 * k, 0.21 * k, 0.32 * k, 0.42 * k, f.iris, 0.45, 0.50, 0.62, 0.86, 1.20, 1.7] };
        return rings(f.eye, f.ball, 12 + 2 * (6. * fine) as usize, &rows, &super::scan::round);
    }
    let rows: &[f32] = if fine < 0.5 { &[0.16, 0.34, IRIS, 0.70, 1.10, 1.7] } else { &[0.10, 0.21, 0.32, 0.42, IRIS, 0.58, 0.70, 0.92, 1.25, 1.7] };
    rings(f.eye, f.ball, 12 + 2 * (6. * fine) as usize, rows, &out)
}

/// An eyeball of half size `big` at `at`, its clear front toward -y.
pub fn ball(at: V3, big: f32) -> Skin {
    // The clear front of the eye stands out a little.
    rings(at, big, 20, &[0.09, 0.2, 0.34, 0.5, 0.72, 1.0, 1.35, 1.75], &|a| 1. + 0.035 * (1. - (a / 0.5).min(1.)).powf(0.7))
}

/// A ball in rings about its pole ahead, each so many radians round and as far out as `out` says of it.
fn rings(at: V3, big: f32, round: usize, rows: &[f32], out: &dyn Fn(f32) -> f32) -> Skin {
    let mut s = Skin { at: vec![add(at, [0., -big * out(0.), 0.])], tris: Vec::new() };
    for a in rows {
        for k in 0..round {
            let (sn, cs) = (k as f32 / round as f32 * std::f32::consts::TAU).sin_cos();
            let r = big * out(*a);
            s.at.push(add(at, [a.sin() * cs * r, -a.cos() * r, a.sin() * sn * r]));
        }
    }
    let n = round as u32;
    let v = |r: u32, k: u32| 1 + r * n + k % n;
    for k in 0..n {
        s.tris.push([0, v(0, k), v(0, k + 1)]);
        for r in 0..rows.len() as u32 - 1 {
            s.tris.extend([[v(r, k), v(r + 1, k), v(r + 1, k + 1)], [v(r, k), v(r + 1, k + 1), v(r, k + 1)]]);
        }
    }
    s
}

/// A strip along `line`, its cross cut a lens `wide` and `thick` at each point, closed at both ends.
pub fn lens(line: &[V3], up: &[V3], out: &[V3], wide: &[f32], thick: &[f32]) -> Skin {
    let mut s = Skin::default();
    let n = line.len();
    for i in 0..n {
        let (p, u, o) = (line[i], mul(up[i], wide[i]), mul(out[i], thick[i]));
        s.at.extend([add(p, u), add(p, o), sub(p, u), add(p, mul(o, -0.6))]);
    }
    for i in 0..n as u32 - 1 {
        for k in 0..4 {
            let (a, b, c, d) = (i * 4 + k, i * 4 + (k + 1) % 4, i * 4 + 4 + (k + 1) % 4, i * 4 + 4 + k);
            s.tris.extend([[a, b, c], [a, c, d]]);
        }
    }
    let e = (n as u32 - 1) * 4;
    s.tris.extend([[0, 2, 1], [0, 3, 2], [e, e + 1, e + 2], [e, e + 2, e + 3]]);
    // Whichever way the line runs, its outside is outside.
    let vol: f32 = s.tris.iter().map(|t| { let [a, b, c] = t.map(|v| sub(s.at[v as usize], s.at[0])); dot(a, cross(b, c)) }).sum();
    if vol < 0. {
        s.tris.iter_mut().for_each(|t| t.swap(1, 2));
    }
    s
}

/// The left brow, lying on the skin, and the upper lashes. Lashes come with the lid's place each point goes with.
pub fn brow_and_lash(f: &Face, field: &Field, masc: f32, rim: &[V3]) -> (Skin, Skin, Vec<V3>) {
    // ---- brow
    let n = 14;
    let at = |t: f32| -> V3 {
        let x = t * (f.brow.len() - 1) as f32;
        let i = (x as usize).min(f.brow.len() - 2);
        let g = |k: i64| f.brow[(i as i64 + k).clamp(0, f.brow.len() as i64 - 1) as usize];
        let (a, b, c, d, u) = (g(-1), g(0), g(1), g(2), x - i as f32);
        std::array::from_fn(|k| b[k] + 0.5 * u * (c[k] - a[k] + u * (2. * a[k] - 5. * b[k] + 4. * c[k] - d[k] + u * (3. * (b[k] - c[k]) + d[k] - a[k]))))
    };
    let (mut line, mut up, mut out, mut wide, mut thick) = (Vec::new(), Vec::new(), Vec::new(), Vec::new(), Vec::new());
    for i in 0..=n {
        let t = i as f32 / n as f32;
        let p = field.onto(at(t), f.cm * 0.1, f.cm);
        let o = unit(field.slope(p, f.cm * 0.15));
        line.push(add(p, mul(o, f.cm * 0.02)));
        let u = sub([0., 0., 1.], mul(o, o[2]));
        up.push(unit(u));
        out.push(o);
        let shape = (0.55 + 1.6 * t).min(1.) * (1. - (t - 0.45).max(0.) / 0.55 * 0.82);
        wide.push(f.cm * shape * (0.22 + 0.17 * masc));
        thick.push(f.cm * (0.05 + 0.06 * shape));
    }
    let brow = lens(&line, &up, &out, &wide, &thick);
    // ---- lashes: a thin wedge out of the upper lid's rim
    let mut edge: Vec<(f32, V3)> = rim.iter().map(|p| (f.at_eye(*p), *p)).filter(|(e, _)| { let [up, low] = f.rims(e[0]); e[1] >= (up + low) / 2. }).map(|(e, p)| (e[0], p)).collect();
    edge.sort_by(|a, b| a.0.total_cmp(&b.0));
    edge.dedup_by(|a, b| a.0 - b.0 < 1e-4);
    let (mut s, mut with) = (Skin::default(), Vec::new());
    let n = 16u32;
    for i in 0..=n {
        let t = -0.72 + 1.7 * i as f32 / n as f32;
        let x = t * f.open[2] * 0.985;
        let e = f.rims(x)[0];
        let q = [x, e, (1. - x * x - e * e).max(0.01).sqrt()];
        // On the rim itself, which stands where the skin was cut.
        let k = edge.partition_point(|r| r.0 < x).clamp(1, edge.len().max(2) - 1);
        let p = match (edge.get(k - 1), edge.get(k)) {
            (Some(a), Some(b)) => lerp(a.1, b.1, ((x - a.0) / (b.0 - a.0).max(1e-6)).clamp(0., 1.)),
            _ => f.off_eye(q),
        };
        let o = unit(sub(p, f.eye));
        // Longer toward the outer corner, curling up.
        let l = f.cm * (0.12 + 0.18 * (t + 1.) / 2.) * (1. - t.abs().powi(6) * 0.6) * ease((t + 0.72) / 0.4 + 0.15);
        let tip = add(p, add(mul(o, l), [l * 0.35 * t.max(0.), 0., l * 0.42]));
        let root = add(p, mul(o, -0.05 * f.cm));
        s.at.extend([add(root, [0., 0., 0.055 * f.cm]), add(root, [0., 0., -0.015 * f.cm]), tip]);
        with.extend([p; 3]);
    }
    for i in 0..n {
        let k = i * 3;
        // Seen from above and from below.
        s.tris.extend([[k, k + 2, k + 5], [k, k + 5, k + 3], [k + 1, k + 4, k + 5], [k + 1, k + 5, k + 2]]);
    }
    let up = { let [a, b, c] = s.tris[(n as usize / 2) * 4].map(|v| s.at[v as usize]); cross(sub(b, a), sub(c, a))[2] };
    if up < 0. {
        s.tris.iter_mut().for_each(|t| t.swap(1, 2));
    }
    (brow, s, with)
}

/// The left halves of both rows of teeth, and of the tongue. Lower ones go with the jaw. `maw`: a great mouth's, whose
/// lower teeth stand up out of the lip and whose tongue fills it.
pub fn teeth(f: &Face, fine: f32, maw: bool) -> (Skin, Skin, Skin) {
    let lower = if maw { -0.34 } else { -0.60 };
    let row = |low: bool| if maw { pegs(f, fine, low) } else { arch(f, fine, low, if low { lower } else { 0.10 }, [0.42, 0.20], 0.) };
    // The tongue: a flat half egg.
    let mut t = Skin::default();
    let (n, m) = if fine < 0.5 { (4u32, 4u32) } else { (6, 8) };
    let (mid, big) = if maw { ([3.2, -0.52], [(f.mouth[0][0] / f.cm * 0.56).max(1.35), 2.0, 0.92]) } else { ([3.5, -0.95], [1.35, 2.0, 0.45]) };
    let mid = add(f.mouth[1], [0., mid[0] * f.cm, mid[1] * f.cm]);
    for i in 0..=n {
        let a = i as f32 / n as f32 * std::f32::consts::PI;
        for j in 0..=m {
            let b = j as f32 / m as f32 * std::f32::consts::PI;
            // Rings from its tip to its root, each half way round.
            let r = a.sin();
            // A groove down the middle of a thick one.
            let dip = if maw && j == 0 { 0.16 * r } else { 0. };
            t.at.push(add(mid, [b.sin() * r * big[0] * f.cm, -a.cos() * big[1] * f.cm, (b.cos() * r * big[2] - dip) * f.cm]));
        }
    }
    for i in 0..n {
        for j in 0..m {
            let (a, b, c, d) = (i * (m + 1) + j, i * (m + 1) + j + 1, (i + 1) * (m + 1) + j + 1, (i + 1) * (m + 1) + j);
            t.tris.extend([[a, b, c], [a, c, d]]);
        }
    }
    t.tris.retain(|q| { let [a, b, c] = q.map(|v| t.at[v as usize]); len(cross(sub(b, a), sub(c, a))) > 1e-10 });
    let q = t.tris[t.tris.len() / 2];
    let [a, b, c] = q.map(|v| t.at[v as usize]);
    if dot(cross(sub(b, a), sub(c, a)), sub(lerp(a, b, 0.5), mid)) < 0. {
        t.tris.iter_mut().for_each(|t| t.swap(1, 2));
    }
    (row(false), row(true), t)
}

/// The left half of a great mouth's row: each tooth by itself, blunt, worn and set as it came, on the arch [`arch`] goes round.
fn pegs(f: &Face, fine: f32, low: bool) -> Skin {
    let half = f.mouth[0][0] / f.cm * 0.92;
    let on = |a: f32, deep: f32, z: f32| -> V3 { let (s, c) = a.sin_cos(); let mid = f.mouth[1]; [s * (half - deep) * f.cm, mid[1] + (if low { 1.1 } else { 0.95 } + 3.0 * (1. - c) + deep) * f.cm, mid[2] + z * f.cm] };
    let (many, m) = (5usize, if fine < 0.5 { 6usize } else { 8 });
    let wide = 1.42 / many as f32;
    let mut s = Skin::default();
    for i in 0..many {
        let die = |k: u32| crate::hide::marks::chance(0x7e3 + k + low as u32 * 17, i as u32);
        let (a, r) = ((i as f32 + 0.5 + 0.16 * (die(1) - 0.5)) * wide, wide * (0.50 - 0.07 * die(2)));
        // From in the gum to its worn end; the broad ones are at the back.
        let (root, tip) = if low { (-0.98, 0.02 - 0.26 * die(3)) } else { (0.62, -0.26 + 0.24 * die(3)) };
        let lean = (die(4) - 0.5) * 0.10;
        let base = s.at.len() as u32;
        let rows = [(0., 0.80, 0.80), (0.42, 1.0, 1.0), (0.80, 0.94, 0.86), (0.97, 0.72, 0.52)];
        for (t, w, d) in rows {
            for j in 0..m {
                let (sn, cs) = (j as f32 / m as f32 * std::f32::consts::TAU).sin_cos();
                // Squarish across.
                let sq = |x: f32| x.signum() * x.abs().powf(0.65);
                s.at.push(on((a + lean * t + sq(cs) * r * w).max(0.012), 0.20 - sq(sn) * 0.30 * d, root + (tip - root) * t));
            }
        }
        s.at.push(on(a + lean, 0.20, tip));
        let end = s.at.len() as u32 - 1;
        let m = m as u32;
        for j in 0..m {
            let k = (j + 1) % m;
            for n in 0..rows.len() as u32 - 1 { let (a, b, c, d) = (base + n * m + j, base + n * m + k, base + (n + 1) * m + k, base + (n + 1) * m + j); s.tris.extend([[a, b, c], [a, c, d]]) }
            let top = base + (rows.len() as u32 - 1) * m;
            s.tris.push([top + j, top + k, end]);
        }
    }
    // Faces out: its first tooth's first face looks away from the middle of that tooth.
    let mid = on(0.5 * wide, 0.20, 0.);
    let [a, b, c] = s.tris[0].map(|v| s.at[v as usize]);
    if dot(cross(sub(b, a), sub(c, a)), { let o = sub(mul(add(add(a, b), c), 1. / 3.), mid); [o[0], o[1], 0.] }) < 0. { s.tris.iter_mut().for_each(|t| t.swap(1, 2)) }
    s
}

/// The left halves of the gums over the upper teeth and under the lower ones of a great mouth.
pub fn gums(f: &Face, fine: f32) -> (Skin, Skin) {
    // Behind the teeth's own faces at their roots: a lip that draws in over them would be pierced.
    (arch(f, fine, false, 0.66, [0.30, 0.32], 0.12), arch(f, fine, true, -0.94, [0.32, 0.36], 0.05))
}

/// The left half of a band that goes round inside the lips, `high` over the line between them: half as wide up and
/// down, and thick, and so far further back than teeth stand, all in centimetres.
fn arch(f: &Face, fine: f32, low: bool, high: f32, [tall, deep]: [f32; 2], back: f32) -> Skin {
    let n = 6 + (6. * fine) as usize;
    let (mut line, mut up, mut out, mut wide, mut thick) = (Vec::new(), Vec::new(), Vec::new(), Vec::new(), Vec::new());
    let half = f.mouth[0][0] / f.cm * 0.92;
    for i in 0..=n {
        // An arch, from the middle back to the last tooth.
        let a = i as f32 / n as f32 * 1.45;
        let (s, c) = a.sin_cos();
        let mid = f.mouth[1];
        let y = mid[1] + (if low { 1.1 } else { 0.95 } + back + 3.0 * (1. - c)) * f.cm;
        line.push([s * half * f.cm, y, mid[2] + high * f.cm]);
        up.push([0., 0., 1.]);
        out.push(unit([s, -c * 0.9, 0.]));
        wide.push(tall * f.cm);
        thick.push(deep * f.cm);
    }
    // Flat rather than a lens: teeth have edges.
    let mut s = Skin::default();
    for i in 0..=n {
        let (p, u, o) = (line[i], mul(up[i], wide[i]), mul(out[i], thick[i]));
        s.at.extend([add(add(p, u), mul(o, 0.6)), add(sub(p, u), mul(o, if low { 0.6 } else { 0.9 })), sub(sub(p, u), mul(o, 0.4)), sub(add(p, u), mul(o, 0.8))]);
    }
    for i in 0..n as u32 {
        for k in 0..4 {
            let (a, b, c, d) = (i * 4 + k, i * 4 + (k + 1) % 4, i * 4 + 4 + (k + 1) % 4, i * 4 + 4 + k);
            s.tris.extend([[a, b, c], [a, c, d]]);
        }
    }
    let e = n as u32 * 4;
    s.tris.extend([[e, e + 1, e + 2], [e, e + 2, e + 3]]);
    let p = |v: u32| s.at[v as usize];
    // The front of the middle faces ahead.
    let t = s.tris[0];
    if cross(sub(p(t[1]), p(t[0])), sub(p(t[2]), p(t[0])))[1] > 0. {
        s.tris.iter_mut().for_each(|t| t.swap(1, 2));
    }
    s
}

// ------------------------------------------------------------------ the shapes a face makes

pub const SHAPES: [&str; 13] = ["blink", "blink_l", "blink_r", "smile", "smile_l", "smile_r", "frown", "jaw_open", "pucker", "brow_up", "brow_down", "squint", "sneer"];

fn ease(x: f32) -> f32 {
    let x = x.clamp(0., 1.);
    x * x * (3. - 2. * x)
}

/// How far a point moves in one of the ready shapes. `lip` and `inside` are [`Marks`]'s; `lid`
/// is where on the lid it hangs when it does.
pub fn moved(f: &Face, name: &str, p: V3, lip: i8, inside: Option<f32>, lid: Option<V3>) -> V3 {
    let side = if p[0] >= 0. { 1. } else { -1. };
    let q = [p[0].abs(), p[1], p[2]];
    let (name, on) = match (name.strip_suffix("_l"), name.strip_suffix("_r")) {
        (Some(n), _) => (n, p[0] > -1e-6),
        (_, Some(n)) => (n, p[0] < 1e-6),
        _ => (name, true),
    };
    if !on {
        return [0.; 3];
    }
    let cm = f.cm;
    // A pull like those a recipe writes: whole at a place, nothing at its reach.
    let pull = |at: V3, reach: f32, by: V3| -> V3 { let x = 1. - (len(sub(q, at)) / (reach * cm)).min(1.).powi(2); mul(by, x * x * cm) };
    let sum = |v: &[V3]| v.iter().fold([0.; 3], |s, x| add(s, *x));
    let corner = f.mouth[0];
    let mid = f.mouth[1];
    let sealed = if inside.is_some() { 0.7 } else { 1. };
    let d = match name {
        "blink" | "squint" => {
            let far = if name == "blink" { 1. } else { 0.42 };
            let at = lid.unwrap_or(p);
            let e = f.at_eye(at);
            if e[2] < -0.1 || len(e) > 1.75 || e[0].abs() > 1.25 {
                return [0.; 3];
            }
            let [up, low] = f.rims(e[0]);
            // Where they meet: near the lower lid.
            let meet = low + (up - low) * 0.12;
            let fold = up + 0.42;
            let to = if e[1] >= (up + low) / 2. {
                let k = ((e[1] - up) / (fold - up)).clamp(0., 1.);
                if k >= 1. { return [0.; 3] }
                meet + 0.015 + (fold - meet - 0.015) * (k * 0.55 + 0.45 * k * k)
            } else {
                let k = ((low - e[1]) / 0.5).clamp(0., 1.);
                if k >= 1. { return [0.; 3] }
                low - 0.5 * k + (meet - low) * (1. - k)
            };
            // Over the ball, not through it: ahead by how far the ball is ahead there.
            let ahead = |z: f32| (1.0 - (e[0] * e[0] + z * z).min(0.98)).sqrt();
            let keep = 1. - ease((len(e) - 1.12) / 0.5);
            let edge = 1. - ease((e[0].abs() - f.open[2] * 0.96) / 0.16);
            let k = keep * edge;
            let out = ((ahead(to) - ahead(e[1])) + 0.03 * f32::from(lid.is_none())) * k;
            let (s, c) = f.tilt.sin_cos();
            let dz = (to - e[1]) * k;
            let mut by = mul([-dz * s, -out, dz * c], f.lid * far);
            // Lashes turn down with the lid.
            if let Some(l) = lid {
                let off = sub(q, [l[0].abs(), l[1], l[2]]);
                if len(off) > 0.12 * cm && e[1] > 0. {
                    by[2] -= off[2].max(0.) * 1.7 * far;
                }
            }
            by
        }
        "jaw_open" => {
            // Turned about the hinge by the ears, what is under the lips whole.
            let turn = f.jaw;
            let l = f.cm_of(q);
            let (h, c) = (f.cm_of(f.hinge), f.cm_of(corner));
            // The line from the hinge to the mouth, and on from there level.
            let t = ((l[1] - h[1]) / (c[1] - h[1])).clamp(0., 1.);
            let line = h[2] - 0.8 + (c[2] - h[2] + 0.8) * t;
            let below = line - l[2];
            let soft = 3.4 - 1.9 * t;
            let mut w = match (inside, lip) {
                (Some(d), _) => d,
                _ => ease((below + soft * 0.5) / soft),
            };
            if inside.is_none() {
                // Near the lips' ends both lips are one.
                let past = ((l[0] - c[0]) / 1.4).clamp(0., 1.);
                w *= 1. - 0.35 * past * (1. - ease((below - 0.4) / 2.));
                // Between the corners a point goes with its own lip, and the lips part as an oval.
                let t = l[0] / c[0];
                let back = 1. - ease((l[1] - c[1] - 0.2) / 2.2);
                if past < 1. && back > 0. {
                    let low = if lip == 0 { q[2] < f.lips_at(q[0]) } else { lip > 0 };
                    let round = 0.5 * (1. - t * t).max(0.).powf(0.6);
                    let own = if low { 0.5 + round } else { 0.5 - round };
                    let off = (q[2] - f.lips_at(q[0])).abs() / cm;
                    w += (own - w) * (1. - ease((off - 0.2) / 2.2)) * (1. - ease(past)) * back;
                }
                // Fades out behind the jaw's corner and down the neck.
                w *= 1. - ease((l[1] - h[1] + 2.0) / 4.);
                let under = f.cm_of(f.chin)[2] - 1.3;
                w *= 1. - ease((under - l[2] + (l[1] + 7.5).max(0.) * 0.25) / 4.);
            }
            let r = sub(q, f.hinge);
            let (s, c) = turn.sin_cos();
            let to = [r[0], r[1] * c - r[2] * s, r[2] * c + r[1] * s];
            mul(sub(to, r), w)
        }
        "smile" => {
            let c = mul(sum(&[pull(add(corner, [0.1 * cm, 0., 0.]), 3.0, [0.72, 0.60, 0.68]), pull(f.cheek, 3.2, [0.10, -0.20, 0.50]), pull(add(mid, [0.9 * cm, 0., 0.]), 1.5, [0.12, 0.18, 0.04])]), sealed);
            add(c, pull(add(f.eye, [0., -f.lid, -f.lid * 0.75]), 1.5, [0., 0., 0.10 * f32::from(lid.is_none())]))
        }
        "frown" => mul(sum(&[pull(add(corner, [0.1 * cm, 0., 0.]), 2.6, [0.05, 0.12, -0.62]), pull(add(f.chin, [0., -cm, 0.8 * cm]), 2.2, [0., -0.12, 0.22])]), sealed),
        "pucker" => mul(sum(&[pull(corner, 2.6, [-0.65, -0.55, 0.]), pull(add(mid, [0.8 * cm, 0., 0.]), 1.9, [-0.12, -0.55, 0.])]), sealed),
        "brow_up" | "brow_down" => {
            let (a, b, c) = (f.brow[1], f.brow[2], f.brow[4]);
            if name == "brow_up" { sum(&[pull(a, 2.7, [0., 0.05, 0.42]), pull(b, 2.8, [0., 0.05, 0.38]), pull(c, 2.0, [0., 0., 0.25])]) } else { sum(&[pull(f.brow[0], 2.2, [-0.22, -0.12, -0.40]), pull(b, 2.4, [-0.08, -0.05, -0.30])]) }
        }
        "sneer" => mul(sum(&[pull(add(f.nose, [1.3 * cm * f.nose_wide, 1.3 * cm, 0.]), 2.0, [0.08, 0.05, 0.38]), pull(add(mid, [1.3 * cm, 0.2 * cm, 0.4 * cm]), 1.7, [0., 0.02, 0.36 * f32::from(lip != 1)])]), sealed),
        _ => [0.; 3],
    };
    [d[0] * side, d[1], d[2]]
}
