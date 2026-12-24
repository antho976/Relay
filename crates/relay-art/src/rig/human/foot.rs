//! A bare foot: a round heel with the tendon running into it from above, an arch on the inner side,
//! a back that falls in one line through the knuckles into the toes, five toes from an arc over the
//! ball, the small ones curled and pressed together, and their nails. Metres on a foot 26.5 cm long;
//! x is outward, y to the back, z up from the floor.

use super::body::{Bones, Make, Nail};
use super::build::HumanRecipe;
use super::field::{Limb, Ring, Shape, What};
use relay_mesh::math::{add, dot, len, lerp, mul, sub, unit, V3};

/// Each toe from the ball out: its joints and the middle of its end; the big one has a joint fewer.
const TOES: [[V3; 4]; 5] = [
    [[-0.0290, -0.0980, 0.0185], [-0.0290, -0.1180, 0.0165], [-0.0284, -0.1365, 0.0142], [-0.0262, -0.1600, 0.0112]],
    [[-0.0070, -0.1000, 0.0182], [-0.0078, -0.1290, 0.0196], [-0.0078, -0.1490, 0.0136], [-0.0072, -0.1600, 0.0086]],
    [[0.0096, -0.0940, 0.0168], [0.0092, -0.1200, 0.0182], [0.0088, -0.1385, 0.0126], [0.0084, -0.1490, 0.0082]],
    [[0.0246, -0.0840, 0.0154], [0.0254, -0.1080, 0.0168], [0.0244, -0.1250, 0.0118], [0.0232, -0.1345, 0.0079]],
    [[0.0384, -0.0700, 0.0140], [0.0402, -0.0920, 0.0150], [0.0384, -0.1070, 0.0108], [0.0362, -0.1150, 0.0076]],
];
/// Half as wide as each is, at those places.
const WIDE: [[f32; 4]; 5] = [[0.0142, 0.0134, 0.0142, 0.0136], [0.0096, 0.0090, 0.0087, 0.0084], [0.0092, 0.0088, 0.0085, 0.0082], [0.0088, 0.0084, 0.0082, 0.0080], [0.0090, 0.0082, 0.0080, 0.0077]];

pub struct Frame {
    ankle: V3,
    k: f32,
}

impl Frame {
    pub fn new(h: &HumanRecipe, b: &Bones, s: f32) -> Frame {
        let (ankle, ball) = (b.at("foot_l"), b.at("ball_l"));
        Frame { ankle, k: h.feet as f32 * (s * 0.5 + 0.5 * len(sub(ball, ankle)) / 0.145) * (0.93 + 0.1 * h.masc as f32) }
    }

    pub fn at(&self, p: V3) -> V3 {
        [self.ankle[0] + p[0] * self.k, self.ankle[1] + (p[1] - 0.03) * self.k, p[2] * self.k]
    }

    pub fn k(&self) -> f32 {
        self.k
    }

    /// Where the toes' ends are, big one first, for how fine the skin is made there.
    pub fn toes(&self) -> impl Iterator<Item = [V3; 4]> + '_ {
        TOES.iter().map(|t| t.map(|p| self.at(p)))
    }
}

pub fn nails(h: &HumanRecipe, b: &Bones) -> Vec<Nail> {
    let f = Frame::new(h, b, super::body::scale(b));
    TOES.iter().enumerate().map(|(i, t)| {
        let way = unit(sub(t[3], t[2]));
        let up = [0., 0., 1.];
        let up = unit(sub(up, mul(way, dot(up, way))));
        let (share, wide, long) = if i == 0 { (0.62, 0.0088, 0.0076) } else { (0.52, [0., 0.0047, 0.0045, 0.0043, 0.0040][i], [0., 0.0043, 0.0040, 0.0037, 0.0032][i]) };
        Nail { at: f.at(lerp(t[2], t[3], share)), way, up, wide: wide * f.k, long: long * f.k }
    }).collect()
}

pub fn foot(m: &mut Make, h: &HumanRecipe, b: &Bones, s: f32) {
    let f = Frame::new(h, b, s);
    let k = f.k;
    let at = |x: f32, y: f32, z: f32| f.at([x, y, z]);
    let v = |x: f32, y: f32, z: f32| [x * k, y * k, z * k];
    let fat = ((h.weight.min(1.6) as f32) - 0.5) * 2.;
    let lean = (1. - 2. * h.weight as f32).max(0.);
    let bony = ((0.30 + 0.25 * h.masc as f32 + 0.45 * lean + 0.35 * h.old() + 0.20 * h.muscle as f32) * (1. - 0.75 * h.young()) - 0.35 * fat.max(0.)).clamp(0.05, 1.4);
    let soft = 1. + 0.04 * fat.max(-0.5) + 0.05 * h.young();
    // The heel: a round pad that stands out behind the leg, and the tendon down into it.
    m.egg(at(0.001, 0.0520, 0.0310), v(0.0315, 0.0375, 0.0320), [0.; 3], 0.024 * k, true);
    m.egg(at(0.001, 0.0480, 0.0120), v(0.0280, 0.0310, 0.0135), [0.; 3], 0.012 * k, true);
    m.bar(at(0.001, 0.0400, 0.2050), at(0.001, 0.0600, 0.1050), 0.0100 * k, 0.0085 * k, 0.020 * k, true);
    m.bar(at(0.001, 0.0600, 0.1050), at(0.001, 0.0740, 0.0500), 0.0085 * k, 0.0110 * k, 0.017 * k, true);
    // The bones of the middle in three rows from the ankle to the ball, highest on the inner side.
    let row = |m: &mut Make, p: &[(V3, f32)], melt: f32| for w in p.windows(2) { m.bar(f.at(w[0].0), f.at(w[1].0), w[0].1 * k * soft, w[1].1 * k * soft, melt * k, true) };
    row(m, &[([-0.0040, 0.0260, 0.0600], 0.0290), ([-0.0130, -0.0180, 0.0500], 0.0245), ([-0.0220, -0.0600, 0.0330], 0.0195), ([-0.0280, -0.0960, 0.0195], 0.0160)], 0.018);
    row(m, &[([0.0030, 0.0260, 0.0560], 0.0290), ([0.0030, -0.0180, 0.0450], 0.0235), ([0.0010, -0.0600, 0.0300], 0.0180), ([0.0005, -0.0960, 0.0180], 0.0140)], 0.018);
    row(m, &[([0.0110, 0.0300, 0.0400], 0.0270), ([0.0190, -0.0150, 0.0300], 0.0205), ([0.0270, -0.0520, 0.0205], 0.0160), ([0.0350, -0.0740, 0.0155], 0.0130)], 0.018);
    // What it stands on: the outer edge and the pads of the ball.
    m.bar(at(0.0150, 0.0400, 0.0140), at(0.0360, -0.0600, 0.0120), 0.0150 * k, 0.0130 * k, 0.012 * k, true);
    m.egg(at(-0.0265, -0.0930, 0.0135), v(0.0205, 0.0240, 0.0140), [0.; 3], 0.012 * k, true);
    m.egg(at(0.0040, -0.0900, 0.0115), v(0.0260, 0.0200, 0.0120), [0.; 3], 0.012 * k, true);
    m.egg(at(0.0320, -0.0700, 0.0115), v(0.0175, 0.0220, 0.0120), [0.; 3], 0.012 * k, true);
    // ---- the toes: each swells at its joint and ends in a pad
    for (i, (t, w)) in TOES.iter().zip(&WIDE).enumerate() {
        let big = i == 0;
        let p = t.map(|p| f.at(p));
        // How thick against how wide, above its line and under it.
        let tall: [[f32; 2]; 4] = if big { [[0.90, 0.95], [0.86, 0.95], [0.80, 0.92], [0.62, 0.86]] } else { [[0.95, 0.95], [0.98, 0.95], [0.86, 0.98], [0.74, 1.02]] };
        for n in 0..3 {
            let way = unit(sub(p[n + 1], p[n]));
            let l = len(sub(p[n + 1], p[n]));
            let up = [0., -0.12, 1.];
            let ring = |t: f32, a: usize, by: f32| Ring { at: t * l, r: [w[a] * tall[a][0] * k * by, w[a] * tall[a][1] * k * by, w[a] * k * by * soft, w[a] * k * by * soft], off: [0., 0.], square: 2.2 };
            let last = n == 2;
            let mut rings = vec![ring(-0.12, n, 1.), ring(0.08, n, 1.)];
            if !last { rings.push(Ring { r: std::array::from_fn(|j| (ring(0., n, 0.5).r[j] + ring(0., n + 1, 0.5).r[j]) * if big { 0.97 } else { 0.93 }), ..ring(0.5, n, 1.) }) }
            rings.extend(if last { [ring(0.70, n + 1, 1.), ring(0.95, n + 1, 0.98)] } else { [ring(0.92, n + 1, 1.), ring(1.10, n + 1, 1.)] });
            let end = if last { w[3] * if big { 0.80 } else { 0.92 } * k } else { 0.006 * k };
            m.put(Shape::Limb(Box::new(Limb::new(p[n], way, up, &rings, [0.006 * k, end]))), What::Join(if n == 0 { 0.009 } else { 0.0016 } * k), true);
        }
        if !big {
            // Skin gathered on the bent joint.
            m.raise(add(p[1], [0., 0., 0.0072 * k]), v(0.0078, 0.0085, 0.0065), [0.; 3], (0.0004 + 0.0009 * bony) * k, true);
        }
        // Its cord, down from the ankle through the knuckle.
        let top = |y: f32, x: f32, z: f32| at(x, y, z);
        let (a, z) = (top(-0.018, -0.006 + 0.0035 * i as f32, 0.0755 - 0.0025 * i as f32), add(p[0], [0., 0.004 * k, w[0] * tall[0][0] * k]));
        let mid = add(lerp(a, z, 0.5), [0., 0., 0.003 * k]);
        m.ridge(&[a, mid, z], 0.0062 * k, (0.0006 + if big { 0.0036 } else { 0.0026 } * bony) * k, true);
    }
    // The hollow of the arch, the bone at its top, and the one half way down the outer edge.
    m.raise(at(-0.0300, -0.0120, 0.0100), v(0.024, 0.050, 0.022), [0.; 3], -0.0065 * (1. - 0.25 * fat.max(0.)) * k, true);
    m.raise(at(-0.0330, -0.0030, 0.0400), v(0.012, 0.016, 0.013), [0.; 3], 0.0022 * bony * k, true);
    m.raise(at(0.0400, -0.0080, 0.0200), v(0.011, 0.015, 0.012), [0.; 3], 0.0020 * bony * k, true);
    m.raise(at(-0.0430, -0.0960, 0.0190), v(0.012, 0.017, 0.014), [0.; 3], 0.0022 * bony * k, true);
    // The ankle's two bones, the inner higher and further forward, with hollows behind them.
    m.raise(at(-0.0310, 0.0230, 0.0960), v(0.021, 0.022, 0.027), [0.; 3], (0.0046 + 0.0032 * bony) * k, true);
    m.raise(at(0.0320, 0.0350, 0.0790), v(0.021, 0.021, 0.027), [0.; 3], (0.0048 + 0.0034 * bony) * k, true);
    for (x, y, z) in [(-0.024, 0.0550, 0.0900), (0.024, 0.0590, 0.0850)] {
        m.raise(at(x, y, z), v(0.019, 0.017, 0.040), [0.; 3], -(0.0036 + 0.0022 * bony) * k, true);
    }
}
