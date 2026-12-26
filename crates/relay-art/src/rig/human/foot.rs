//! A bare foot: a round heel with the tendon running into it from above, an arch on the inner side,
//! a back that falls in one line through the knuckles into the toes, five toes from an arc over the
//! ball, the small ones curled and pressed together, and their nails. Metres on a foot 26.5 cm long;
//! x is outward, y to the back, z up from the floor.

use super::body::{Bones, Make, Nail};
use super::build::HumanRecipe;
use super::bust::ease;
use super::field::{Field, Limb, Ring, Shape, What};
use relay_mesh::math::{add, dot, len, lerp, mul, sub, unit, V3};

/// Each toe from the ball out: its joints and the middle of its end; the big one has a joint fewer.
const TOES: [[V3; 4]; 5] = [
    [[-0.0294, -0.0980, 0.0185], [-0.0298, -0.1180, 0.0165], [-0.0292, -0.1365, 0.0142], [-0.0270, -0.1600, 0.0112]],
    [[-0.0070, -0.1000, 0.0182], [-0.0078, -0.1290, 0.0196], [-0.0074, -0.1490, 0.0136], [-0.0072, -0.1600, 0.0086]],
    [[0.0096, -0.0940, 0.0168], [0.0092, -0.1200, 0.0182], [0.0088, -0.1385, 0.0126], [0.0084, -0.1490, 0.0082]],
    [[0.0246, -0.0840, 0.0154], [0.0254, -0.1080, 0.0168], [0.0244, -0.1250, 0.0118], [0.0232, -0.1345, 0.0079]],
    [[0.0384, -0.0700, 0.0140], [0.0402, -0.0920, 0.0150], [0.0384, -0.1070, 0.0108], [0.0362, -0.1150, 0.0076]],
];
/// Half as wide as each is, at those places. Two neighbours lie in each other by a millimetre all along: where they came apart
/// and met again there was a slot thinner than the skin's own triangles, and torn teeth stood in it.
const WIDE: [[f32; 4]; 5] = [[0.0142, 0.0127, 0.0146, 0.0136], [0.0094, 0.0091, 0.0086, 0.0086], [0.0090, 0.0089, 0.0085, 0.0084], [0.0087, 0.0085, 0.0082, 0.0082], [0.0090, 0.0084, 0.0080, 0.0080]];

pub struct Frame {
    ankle: V3,
    k: f32,
    toes: [[V3; 4]; 5],
}

/// How large a foot is beside one 26.5 cm long.
pub fn size(h: &HumanRecipe, b: &Bones, s: f32) -> f32 {
    h.feet as f32 * (s * 0.5 + 0.5 * len(sub(b.at("ball_l"), b.at("foot_l"))) / 0.145) * (0.93 + 0.1 * h.masc as f32)
}

impl Frame {
    pub fn new(h: &HumanRecipe, b: &Bones, s: f32) -> Frame {
        let f = Frame::drawn(h, b, s);
        if super::body::moulded(h) { Frame { toes: super::mould::mould(h, b).toes, ..f } } else { f }
    }

    /// The frame of a foot put together of round shapes.
    fn drawn(h: &HumanRecipe, b: &Bones, s: f32) -> Frame {
        let f = Frame { ankle: b.at("foot_l"), k: size(h, b, s), toes: [[[0.; 3]; 4]; 5] };
        Frame { toes: TOES.map(|t| t.map(|p| f.at(p))), ..f }
    }

    pub fn at(&self, p: V3) -> V3 {
        [self.ankle[0] + p[0] * self.k, self.ankle[1] + (p[1] - 0.03) * self.k, p[2] * self.k]
    }

    pub fn k(&self) -> f32 {
        self.k
    }

    /// Where the toes' ends are, big one first, for how fine the skin is made there.
    pub fn toes(&self) -> impl Iterator<Item = [V3; 4]> + '_ {
        self.toes.iter().copied()
    }
}

pub fn nails(h: &HumanRecipe, b: &Bones) -> Vec<Nail> {
    let f = Frame::new(h, b, super::body::scale(b));
    let own = super::body::moulded(h);
    f.toes.iter().enumerate().map(|(i, t)| {
        let way = unit(sub(t[3], t[2]));
        let up = [0., 0., 1.];
        let up = unit(sub(up, mul(way, dot(up, way))));
        let (share, wide, long) = if own { ([0.65, 0.64, 0.64, 0.64, 0.64][i], [0.0071, 0.0040, 0.0037, 0.0036, 0.0031][i], [0.0080, 0.0044, 0.0041, 0.0037, 0.0030][i]) }
            else if i == 0 { (0.74, 0.0094, 0.0088) } else { (0.72, [0., 0.0052, 0.0049, 0.0046, 0.0041][i], [0., 0.0046, 0.0042, 0.0038, 0.0031][i]) };
        Nail { at: lerp(t[2], t[3], share), way, up, wide: wide * f.k, long: long * f.k }
    }).collect()
}

/// How much bone and cord show.
fn bony(h: &HumanRecipe) -> f32 {
    let fat = ((h.weight.min(1.6) as f32) - 0.5) * 2.;
    let lean = (1. - 2. * h.weight as f32).max(0.);
    ((0.30 + 0.25 * h.masc as f32 + 0.45 * lean + 0.35 * h.old() + 0.20 * h.muscle as f32) * (1. - 0.75 * h.young()) - 0.35 * fat.max(0.)).clamp(0.05, 1.4)
}

/// What shows through a modelled foot's skin: the ankle's two bones, the inner higher and further forward, broad under it, the
/// hollows behind them, and the cords that lift the toes, which fan out of the ankle and fade before the knuckles.
pub fn shows(m: &mut Make, h: &HumanRecipe, b: &Bones, s: f32, on: &dyn Fn(V3) -> V3) {
    let f = Frame::new(h, b, s);
    let (k, bony) = (f.k, bony(h));
    let v = |x: f32, y: f32, z: f32| [x * k, y * k, z * k];
    m.raise(on(f.at([-0.045, 0.0200, 0.0840])), v(0.021, 0.022, 0.026), [0.; 3], (0.0014 + 0.0030 * bony) * k, true);
    m.raise(on(f.at([0.045, 0.0350, 0.0700])), v(0.021, 0.020, 0.026), [0.; 3], (0.0020 + 0.0040 * bony) * k, true);
    for (x, y, z) in [(-0.030, 0.0560, 0.0860), (0.030, 0.0610, 0.0780)] { m.raise(on(f.at([x, y, z])), v(0.017, 0.015, 0.036), [0.; 3], -(0.0010 + 0.0016 * bony) * k, true) }
    for (i, t) in f.toes.iter().enumerate().take(4) {
        let from = f.at([-0.0130 + 0.0068 * i as f32, -0.0260 + 0.0025 * i as f32, 0.085]);
        let to = add(t[0], [0., 0.004 * k, 0.03 * k]);
        let line: Vec<V3> = (0..=7).map(|n| on(lerp(from, to, n as f32 / 7.))).collect();
        for (n, w) in line.windows(2).enumerate() {
            let t = (n as f32 + 0.5) / 7.;
            let up = ease((t - 0.05) / 0.4) * (1. - ease((t - 0.62) / 0.38));
            m.ridge(w, if i == 0 { 0.0068 } else { 0.0056 } * k, [0.0026, 0.0014, 0.0012, 0.0008][i] * bony * up * k, true);
        }
    }
}

pub fn foot(m: &mut Make, h: &HumanRecipe, b: &Bones, s: f32) {
    let f = Frame::drawn(h, b, s);
    let k = f.k;
    let at = |x: f32, y: f32, z: f32| f.at([x, y, z]);
    let v = |x: f32, y: f32, z: f32| [x * k, y * k, z * k];
    let fat = ((h.weight.min(1.6) as f32) - 0.5) * 2.;
    let bony = bony(h);
    let soft = 1. + 0.04 * fat.max(-0.5) + 0.05 * h.young();
    // The heel: a round pad that stands out behind the leg, and the tendon down into it.
    m.egg(at(0.001, 0.0520, 0.0310), v(0.0315, 0.0375, 0.0320), [0.; 3], 0.024 * k, true);
    m.egg(at(0.001, 0.0480, 0.0120), v(0.0300, 0.0328, 0.0140), [0.; 3], 0.022 * k, true);
    m.bar(at(0.001, 0.0400, 0.2050), at(0.001, 0.0600, 0.1050), 0.0100 * k, 0.0085 * k, 0.020 * k, true);
    m.bar(at(0.001, 0.0600, 0.1050), at(0.001, 0.0740, 0.0500), 0.0085 * k, 0.0110 * k, 0.017 * k, true);
    // Its middle in three columns from the heel to the ball, each one smooth outline: the inner one, highest and hollow under
    // it, runs into the great toe; the outer one lies low along the ground. By place: y, how far it reaches out and in, up and down.
    let mut column = |rows: &[[f32; 5]], ends: [f32; 2], melt: f32| {
        let rings: Vec<Ring> = rows.iter().map(|[y, x0, x1, z0, z1]| {
            // Its widest is nearer the ground than its top.
            let (x, z) = ((x0 + x1) / 2., z0 + (z1 - z0) * 0.42);
            Ring { at: (rows[0][0] - y) * k, r: [(x1 - x) * k * soft, (x - x0) * k * soft, (z1 - z) * k, (z - z0) * k], off: [x * k, z * k], square: 2.15 }
        }).collect();
        m.put(Shape::Limb(Box::new(Limb::new(at(0., rows[0][0], 0.), [0., -1., 0.], [1., 0., 0.], &rings, ends.map(|e| e * k)))), What::Join(melt * k), true);
    };
    column(&[[0.0420, -0.0270, 0.0160, 0.0100, 0.0820], [0.0100, -0.0272, 0.0160, 0.0165, 0.0800], [-0.0200, -0.0290, 0.0120, 0.0165, 0.0695], [-0.0480, -0.0345, 0.0040, 0.0105, 0.0535], [-0.0750, -0.0425, -0.0030, 0.0020, 0.0405], [-0.0980, -0.0452, -0.0070, 0.0012, 0.0315], [-0.1180, -0.0432, -0.0140, 0.0020, 0.0272]], [0.012, 0.012], 0.018);
    column(&[[0.0420, -0.0140, 0.0200, 0.0080, 0.0800], [0.0100, -0.0130, 0.0190, 0.0110, 0.0770], [-0.0200, -0.0140, 0.0200, 0.0100, 0.0655], [-0.0480, -0.0145, 0.0210, 0.0060, 0.0505], [-0.0750, -0.0140, 0.0215, 0.0020, 0.0380], [-0.0980, -0.0130, 0.0200, 0.0015, 0.0285], [-0.1120, -0.0110, 0.0150, 0.0025, 0.0235]], [0.012, 0.012], 0.018);
    column(&[[0.0480, -0.0060, 0.0290, 0.0020, 0.0560], [0.0150, -0.0040, 0.0335, 0.0010, 0.0510], [-0.0150, 0.0000, 0.0380, 0.0008, 0.0420], [-0.0450, 0.0060, 0.0432, 0.0010, 0.0320], [-0.0680, 0.0110, 0.0470, 0.0015, 0.0262], [-0.0840, 0.0150, 0.0460, 0.0025, 0.0212]], [0.014, 0.014], 0.016);
    // The outer edge lies on the ground from the heel to the little toe, spread a little by the weight on it.
    m.egg(at(0.0265, -0.0180, 0.0095), v(0.0165, 0.0620, 0.0096), [0.; 3], 0.012 * k, true);
    // The shin comes down into it in one hollow line, over the tendon that lifts the foot.
    m.bar(at(-0.0010, 0.0170, 0.1500), at(-0.0060, 0.0060, 0.0930), 0.0190 * k * soft, 0.0205 * k * soft, 0.026 * k, true);
    m.bar(at(-0.0060, 0.0060, 0.0930), at(-0.0100, -0.0180, 0.0560), 0.0205 * k * soft, 0.0190 * k * soft, 0.030 * k, true);
    // The pads of the ball it stands on.
    m.egg(at(-0.0262, -0.0920, 0.0135), v(0.0190, 0.0260, 0.0138), [0.; 3], 0.014 * k, true);
    m.egg(at(0.0040, -0.0900, 0.0115), v(0.0260, 0.0200, 0.0115), [0.; 3], 0.014 * k, true);
    m.egg(at(0.0305, -0.0700, 0.0115), v(0.0165, 0.0260, 0.0115), [0.; 3], 0.014 * k, true);
    // The flesh between the toes' roots, which lets go of them half way to their first joint; and lower down between them as far as
    // their ends: they lie against each other, and what parts them is a groove, not a slot.
    // A coarse net cannot hold a cleft between two toes: they part further out on it.
    let few = h.tris <= 20_000;
    for (i, w) in TOES.windows(2).enumerate() {
        let (far, low) = match (few, i) { (true, 0) => (0.40, 0.0112), (true, _) => (0.62, 0.0086), (_, 0) => (0.40, 0.0084), _ => (0.62, 0.0080) };
        let mid = |j: usize, t: f32, down: f32| { let p = lerp(lerp(w[0][j], w[0][j + 1], t), lerp(w[1][j], w[1][j + 1], t), 0.5); f.at([p[0], p[1], p[2] - down]) };
        m.bar(mid(0, -0.25, 0.0030), mid(0, far, 0.0040), 0.0118 * k, 0.0072 * k, 0.010 * k, true);
        m.bar(mid(0, far, low), mid(1, 0.7, low), if few { 0.0056 } else { 0.0050 } * k, if few { 0.0046 } else { 0.0044 } * k, 0.004 * k, true);
        m.bar(mid(1, 0.7, low), mid(2, 0.25, low - 0.0020), 0.0046 * k, 0.0034 * k, 0.003 * k, true);
    }
    // ---- the toes: each swells at its joint and ends in a pad
    for (i, (t, w)) in TOES.iter().zip(&WIDE).enumerate() {
        let big = i == 0;
        let p = t.map(|p| f.at(p));
        // How thick against how wide, above its line and under it.
        let tall: [[f32; 2]; 4] = if big { [[0.92, 0.95], [0.99, 1.00], [0.80, 0.92], [0.54, 0.86]] } else { [[1.00, 0.95], [1.02, 0.95], [0.92, 1.02], [0.62, 1.00]] };
        for n in 0..3 {
            let way = unit(sub(p[n + 1], p[n]));
            let l = len(sub(p[n + 1], p[n]));
            let up = [0., -0.12, 1.];
            let ring = |t: f32, a: usize, by: f32| Ring { at: t * l, r: [w[a] * tall[a][0] * k * by, w[a] * tall[a][1] * k * by, w[a] * k * by * soft, w[a] * k * by * soft], off: [0., 0.], square: 2.2 };
            let last = n == 2;
            let mut rings = vec![ring(-0.12, n, 1.), ring(0.08, n, 1.)];
            if !last { rings.push(Ring { r: std::array::from_fn(|j| (ring(0., n, 0.5).r[j] + ring(0., n + 1, 0.5).r[j]) * if big { 0.97 } else { 0.98 }), ..ring(0.5, n, 1.) }) }
            rings.extend(if last { [ring(0.70, n + 1, 1.), ring(0.95, n + 1, 0.98)] } else { [ring(0.92, n + 1, 1.), ring(1.10, n + 1, 1.)] });
            let end = if last { w[3] * if big { 0.80 } else { 0.92 } * k } else { 0.006 * k };
            m.put(Shape::Limb(Box::new(Limb::new(p[n], way, up, &rings, [0.006 * k, end]))), What::Join(if n > 0 { 0.0016 } else if big { 0.012 } else { 0.010 } * k), true);
        }
        if !big {
            // Skin gathered on the bent joint.
            m.raise(add(p[1], [0., 0., 0.0072 * k]), v(0.0078, 0.0085, 0.0065), [0.; 3], (0.0004 + 0.0009 * bony) * k, true);
        }
    }
    // The cords that lift the toes, from the middle of the ankle through the knuckles, on the skin as it is so far.
    let so_far = Field::new(m.pieces.clone());
    // A net too coarse for them has a hint of them only: whole they are in the fine one its picture is baked from.
    let clear = if h.tris > 60_000 || few { 1. } else { 0.7 };
    let on = |x: f32, y: f32| -> V3 {
        let (mut lo, mut hi) = (0.012f32, 0.078f32);
        for _ in 0..14 { let z = (lo + hi) / 2.; if so_far.at(at(x, y, z)) < 0. { lo = z } else { hi = z } }
        at(x, y, lo)
    };
    for (i, t) in TOES.iter().enumerate().take(4) {
        let from = [-0.0130 + 0.0068 * i as f32, -0.0260 + 0.0025 * i as f32];
        let to = [t[0][0], t[0][1] - 0.012];
        let line: Vec<V3> = (0..=9).map(|n| n as f32 / 9.).map(|t| on(from[0] + (to[0] - from[0]) * t, from[1] + (to[1] - from[1]) * t)).collect();
        // They come up out of the ankle, where they lie side by side in one sheath.
        for (n, w) in line.windows(2).enumerate() {
            let t = (n as f32 + 0.5) / 9.;
            let up = ease((t - 0.02) / 0.34) * (1. - 0.45 * ease((t - 0.72) / 0.28));
            m.ridge(w, if i == 0 { 0.0072 } else { 0.0062 } * k, (0.0003 + [0.0046, 0.0032, 0.0028, 0.0022][i] * bony * (0.7 + 0.3 * h.masc as f32)) * clear * up * k, true);
        }
    }
    // The hollow of the arch, the bone at its top, and the one half way down the outer edge.
    m.raise(at(-0.0300, -0.0120, 0.0100), v(0.024, 0.050, 0.022), [0.; 3], -0.0065 * (1. - 0.25 * fat.max(0.)) * k, true);
    m.raise(at(-0.0330, -0.0030, 0.0400), v(0.012, 0.016, 0.013), [0.; 3], 0.0022 * bony * k, true);
    m.raise(at(0.0400, -0.0080, 0.0200), v(0.011, 0.015, 0.012), [0.; 3], 0.0020 * bony * k, true);
    m.raise(at(-0.0430, -0.0940, 0.0190), v(0.012, 0.026, 0.016), [0.; 3], 0.0015 * bony * k, true);
    // The ankle's two bones, the inner higher and further forward, with hollows behind them.
    m.raise(at(-0.0310, 0.0200, 0.0850), v(0.021, 0.022, 0.026), [0.; 3], (0.0046 + 0.0032 * bony) * k, true);
    m.raise(at(0.0330, 0.0330, 0.0700), v(0.020, 0.019, 0.024), [0.; 3], (0.0088 + 0.0050 * bony) * k, true);
    for (x, y, z) in [(-0.024, 0.0550, 0.0900), (0.024, 0.0590, 0.0850)] {
        m.raise(at(x, y, z), v(0.019, 0.017, 0.040), [0.; 3], -(0.0036 + 0.0022 * bony) * k, true);
    }
}
