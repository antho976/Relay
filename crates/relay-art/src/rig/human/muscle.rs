//! What shows through the skin: muscles laid on the limbs and the trunk from where they begin to where
//! they end, and the bones that lie right under it. A place on a limb is how far along it (0 to 1 its
//! upper bone, 1 to 2 its lower) and how far round, in degrees from the front toward the outside; on the
//! trunk how far below the root of the neck, in metres on a body of 1.8 m, and how far round.

use super::body::{Bones, Make};
use super::build::HumanRecipe;
use super::field::{Field, Part, Shape, What};
use super::strand::{curve, Strand};
use relay_mesh::math::{add, cross, dot, len, lerp, mul, sub, unit, V3};

/// Along, round, half its width in millimetres, and how proud it is there against the rest of it.
type Line = &'static [[f32; 4]];

/// Upper arm and forearm.
const ARM: [(Line, f32); 17] = [
    // The shoulder's three heads, to one point half way down the arm.
    (&[[-0.12, 28., 20., 0.3], [0.08, 40., 25., 1.], [0.26, 56., 20., 0.9], [0.45, 78., 8., 0.]], 6.2),
    (&[[-0.20, 92., 20., 0.4], [0.04, 92., 26., 1.], [0.24, 88., 21., 1.], [0.48, 80., 8., 0.]], 6.6),
    (&[[-0.12, 158., 20., 0.3], [0.08, 142., 25., 1.], [0.25, 116., 19., 0.9], [0.46, 86., 8., 0.]], 5.8),
    // Biceps, with its tendon into the bend; the muscle under it that shows outside.
    (&[[0.20, 14., 12., 0.], [0.42, 3., 25., 0.85], [0.64, -4., 28., 1.], [0.82, -6., 19., 0.6], [0.99, -2., 8., 0.15]], 8.6),
    (&[[0.46, 62., 8., 0.], [0.68, 48., 14., 1.], [0.92, 34., 9., 0.]], 3.4),
    // Triceps: the long head within, the outer one, the flat of its tendon, the one by the elbow.
    (&[[0.10, 205., 13., 0.], [0.34, 200., 26., 1.], [0.56, 196., 23., 0.9], [0.78, 188., 10., 0.]], 6.4),
    (&[[0.18, 134., 11., 0.], [0.38, 134., 23., 1.], [0.56, 142., 20., 0.9], [0.76, 158., 9., 0.]], 7.2),
    (&[[0.56, 172., 9., 0.], [0.76, 176., 15., 1.], [0.97, 178., 12., 0.4]], -2.6),
    (&[[0.60, 232., 9., 0.], [0.80, 226., 14., 1.], [0.95, 220., 9., 0.]], 3.),
    // The forearm: the long one from the arm to the thumb's side, those that open the hand, those that close it.
    (&[[0.78, 58., 9., 0.], [0.98, 50., 18., 0.8], [1.18, 34., 22., 1.], [1.44, 16., 15., 0.6], [1.74, 6., 6., 0.]], 7.),
    (&[[1.00, 98., 9., 0.1], [1.18, 90., 19., 1.], [1.38, 88., 18., 0.9], [1.62, 88., 11., 0.3], [1.86, 90., 6., 0.]], 5.2),
    (&[[1.05, 138., 8., 0.], [1.26, 134., 13., 1.], [1.52, 128., 11., 0.6], [1.80, 124., 6., 0.]], 3.2),
    (&[[0.96, -52., 8., 0.], [1.14, -32., 14., 1.], [1.36, -4., 7., 0.]], 3.4),
    (&[[0.99, -80., 9., 0.1], [1.18, -72., 22., 1.], [1.42, -72., 19., 0.8], [1.70, -80., 9., 0.]], 5.6),
    (&[[1.00, 238., 9., 0.], [1.20, 232., 19., 1.], [1.45, 232., 15., 0.7], [1.78, 236., 8., 0.]], 4.8),
    // The elbow's hollow in front, and the line of the bone at its back down to the little finger.
    (&[[0.93, -2., 14., 0.], [1.02, -8., 19., 1.], [1.12, -4., 13., 0.]], -4.4),
    (&[[1.06, 178., 10., 0.], [1.24, 176., 12., 1.], [1.62, 170., 10., 0.8], [1.92, 166., 7., 0.]], -2.2),
];

/// Thigh and shin.
const LEG: [(Line, f32); 27] = [
    // The four headed one of the thigh: middle, outer, inner with its drop over the knee.
    (&[[0.04, 16., 13., 0.], [0.24, 7., 30., 0.9], [0.48, 4., 34., 1.], [0.72, 3., 23., 0.6], [0.92, 2., 13., 0.]], 7.4),
    (&[[0.06, 82., 20., 0.], [0.28, 63., 39., 1.], [0.52, 52., 37., 1.], [0.74, 43., 26., 0.8], [0.90, 34., 11., 0.]], 7.2),
    (&[[0.38, -46., 10., 0.], [0.60, -46., 27., 0.8], [0.78, -44., 32., 1.], [0.88, -38., 22., 0.7], [0.96, -30., 10., 0.]], 11.),
    // The long strap over it, from the hip's point across to the inside of the knee: a furrow.
    (&[[-0.02, 40., 11., 0.], [0.14, 4., 12., 1.], [0.34, -42., 12., 1.], [0.58, -78., 11., 0.8], [0.84, -96., 9., 0.3], [1.02, -98., 8., 0.]], -3.4),
    (&[[0.12, -60., 18., 0.], [0.24, -68., 30., 1.], [0.36, -76., 24., 0.6], [0.50, -84., 12., 0.]], 2.6),
    // The band down the outside.
    (&[[0.10, 100., 12., 0.], [0.35, 97., 14., 1.], [0.68, 90., 13., 1.], [0.96, 82., 9., 0.]], -3.8),
    // At the back: two that part above the knee and make the sides of its hollow.
    (&[[0.20, 172., 22., 0.], [0.44, 162., 36., 0.8], [0.68, 146., 29., 1.], [0.90, 127., 14., 0.7], [1.04, 116., 8., 0.]], 6.),
    (&[[0.20, 188., 22., 0.], [0.44, 198., 36., 0.8], [0.68, 213., 29., 1.], [0.90, 228., 14., 0.7], [1.06, 240., 8., 0.]], 6.),
    (&[[0.84, 180., 12., 0.], [0.99, 180., 25., 1.], [1.09, 180., 14., 0.]], -5.2),
    // The knee: cap, its band down to the shin's knob, the soft either side, the thigh bone's two ends.
    (&[[0.91, 0., 14., 0.], [0.965, 0., 24., 1.], [1.005, 0., 23., 1.], [1.04, 0., 12., 0.2]], 5.),
    (&[[1.02, 0., 10., 0.2], [1.06, 0., 11., 0.7], [1.10, -2., 13., 1.], [1.15, -4., 11., 0.]], 3.4),
    (&[[0.99, 46., 8., 0.], [1.045, 40., 14., 1.], [1.09, 34., 8., 0.]], -2.2),
    (&[[0.99, -46., 8., 0.], [1.045, -40., 14., 1.], [1.09, -34., 8., 0.]], -2.2),
    (&[[0.88, -92., 14., 0.], [0.97, -90., 24., 1.], [1.06, -88., 16., 0.]], 4.),
    (&[[0.90, 88., 12., 0.], [0.98, 88., 21., 1.], [1.05, 88., 12., 0.]], 3.),
    (&[[1.02, 112., 9., 0.], [1.06, 112., 13., 1.], [1.11, 110., 8., 0.]], 4.2),
    // The calf: the inner half lower and fuller than the outer, the flat one under both.
    (&[[0.98, 206., 10., 0.], [1.12, 214., 28., 0.8], [1.27, 218., 34., 1.], [1.40, 214., 28., 0.8], [1.49, 206., 12., 0.]], 10.4),
    (&[[0.98, 154., 10., 0.], [1.10, 147., 26., 0.8], [1.23, 143., 29., 1.], [1.35, 147., 24., 0.8], [1.43, 154., 11., 0.]], 8.6),
    (&[[1.22, 108., 9., 0.], [1.42, 112., 19., 1.], [1.60, 126., 14., 0.7], [1.78, 152., 8., 0.]], 4.2),
    (&[[1.25, -104., 9., 0.], [1.45, -110., 18., 1.], [1.62, -128., 13., 0.7], [1.78, -152., 8., 0.]], 4.2),
    // Along the shin: its muscle, the bone's edge, those down the outside to behind the ankle.
    (&[[1.05, 34., 9., 0.], [1.22, 28., 20., 1.], [1.42, 22., 17., 0.8], [1.64, 8., 9., 0.4], [1.86, -14., 6., 0.]], 5.),
    (&[[1.12, -10., 12., 0.], [1.34, -13., 14., 1.], [1.62, -17., 12., 0.9], [1.90, -26., 9., 0.]], 2.),
    (&[[1.08, 82., 8., 0.], [1.28, 80., 15., 1.], [1.55, 90., 11., 0.7], [1.84, 116., 6., 0.]], 3.4),
    // Beside the heel's tendon.
    (&[[1.58, 146., 8., 0.], [1.78, 146., 12., 1.], [1.96, 142., 10., 0.6]], -3.2),
    (&[[1.58, -146., 8., 0.], [1.78, -146., 12., 1.], [1.96, -142., 10., 0.6]], -3.2),
    // The hollow of the groin, under the hip's point.
    (&[[-0.03, 14., 14., 0.], [0.05, -4., 18., 1.], [0.14, -22., 13., 0.]], -2.6),
    // The fold under the seat, deepest within.
    (&[[0.275, 236., 12., 0.3], [0.268, 212., 17., 1.], [0.252, 184., 18., 0.8], [0.225, 158., 16., 0.3], [0.20, 138., 14., 0.]], -5.),
];

/// The trunk, metres down from the root of the neck, every one but the last few of muscle.
const TRUNK: [(Line, f32); 18] = [
    // The chest: a fan from collar bone and breast bone to the arm.
    (&[[0.070, 12., 18., 0.2], [0.078, 26., 27., 0.9], [0.086, 42., 26., 1.], [0.084, 56., 15., 0.3]], 5.2),
    (&[[0.116, 8., 24., 0.3], [0.122, 24., 35., 1.], [0.116, 42., 31., 1.], [0.098, 60., 15., 0.3]], 7.),
    (&[[0.156, 9., 18., 0.3], [0.164, 24., 28., 1.], [0.152, 42., 26., 1.], [0.118, 62., 13., 0.3]], 7.6),
    // The belly's two columns, and the slabs beside them down to the hip bone.
    (&[[0.215, 15., 24., 0.2], [0.30, 17., 31., 1.], [0.39, 17., 31., 1.], [0.48, 14., 25., 0.7], [0.55, 9., 14., 0.]], 4.4),
    (&[[0.225, 62., 18., 0.], [0.31, 56., 32., 0.9], [0.39, 58., 34., 1.], [0.445, 66., 20., 0.5], [0.47, 72., 12., 0.]], 5.),
    // Three cords across the two columns.
    (&[[0.254, 2., 10., 0.6], [0.252, 14., 10., 1.], [0.246, 28., 8., 0.]], -2.4),
    (&[[0.304, 2., 10., 0.6], [0.302, 15., 10., 1.], [0.295, 30., 8., 0.]], -2.4),
    (&[[0.355, 2., 10., 0.6], [0.354, 15., 10., 1.], [0.348, 30., 8., 0.]], -2.),
    // The broad one of the back, from the armpit down into the small of it.
    (&[[0.085, 112., 22., 0.3], [0.16, 112., 40., 1.], [0.24, 118., 40., 1.], [0.33, 138., 28., 0.6], [0.43, 160., 14., 0.]], 9.),
    // The hood muscle: from the neck out over the blade and in to the spine again.
    (&[[-0.02, 160., 20., 0.4], [0.05, 152., 38., 1.], [0.13, 158., 32., 0.8], [0.26, 170., 16., 0.]], 2.6),
    // On the blade: the two that turn the arm.
    (&[[0.115, 156., 14., 0.], [0.105, 144., 25., 1.], [0.088, 130., 22., 1.], [0.070, 116., 12., 0.]], 4.2),
    (&[[0.165, 146., 11., 0.], [0.140, 134., 17., 1.], [0.112, 120., 13., 0.5], [0.096, 110., 8., 0.]], 3.),
    // The two cords down the small of the back.
    (&[[0.17, 158., 18., 0.], [0.27, 157., 34., 0.7], [0.375, 155., 38., 1.], [0.45, 158., 28., 0.6], [0.51, 164., 14., 0.]], 6.),
    // Over the hip, outside.
    (&[[0.465, 66., 16., 0.], [0.50, 92., 30., 1.], [0.52, 120., 28., 0.8], [0.53, 142., 13., 0.]], 5.),
    // The ribs' fingers under the arm.
    (&[[0.172, 86., 7., 0.], [0.188, 72., 11., 1.], [0.200, 60., 6., 0.]], 3.8),
    (&[[0.200, 86., 7., 0.], [0.216, 71., 11., 1.], [0.228, 58., 6., 0.]], 3.8),
    (&[[0.228, 86., 7., 0.], [0.244, 71., 11., 1.], [0.254, 58., 6., 0.]], 3.4),
    (&[[0.255, 84., 7., 0.], [0.270, 71., 10., 1.], [0.280, 60., 6., 0.]], 2.8),
];

/// Bones of the trunk that lie under the skin alone.
const BONES: [(Line, f32); 7] = [
    // The blade: its ridge, and the furrow within its edge.
    (&[[0.068, 158., 12., 0.], [0.054, 146., 17., 1.], [0.034, 130., 17., 1.], [0.014, 112., 11., 0.]], 3.),
    (&[[0.050, 160., 14., 0.], [0.090, 159., 22., 1.], [0.140, 155., 22., 1.], [0.185, 147., 14., 0.]], -1.4),
    (&[[0.140, 154., 14., 0.], [0.170, 146., 22., 1.], [0.182, 130., 14., 0.]], 2.4),
    // The arch of the ribs over the belly.
    (&[[0.212, 10., 9., 0.], [0.240, 24., 12., 0.8], [0.286, 42., 13., 1.], [0.320, 62., 10., 0.]], 3.),
    // The pan of the hip: its point in front, its edge round to the back.
    (&[[0.452, 40., 9., 0.], [0.448, 54., 14., 1.], [0.432, 76., 12., 0.7], [0.428, 100., 10., 0.5], [0.44, 130., 8., 0.]], 3.6),
    // The furrow down the spine, deepest in the small of the back.
    (&[[0.03, 180., 20., 0.], [0.16, 180., 30., 0.3], [0.29, 180., 30., 0.65], [0.41, 180., 32., 1.], [0.49, 180., 28., 0.8], [0.545, 180., 18., 0.]], -3.8),
    // The two dimples behind.
    (&[[0.458, 163., 14., 0.], [0.485, 161., 22., 1.], [0.512, 164., 14., 0.]], -2.6),
];

/// What a brute shows besides, whatever fat it carries: it hangs over these.
const BRUTE: [(Line, f32); 8] = [
    // The collar bone, from the notch out and up to the shoulder, and the hollows over and under it.
    (&[[0.066, 5., 13., 0.7], [0.058, 20., 11., 1.], [0.044, 42., 11., 1.], [0.030, 66., 13., 0.8], [0.022, 84., 12., 0.]], 9.),
    (&[[0.030, 16., 12., 0.], [0.022, 32., 19., 1.], [0.012, 52., 15., 0.]], -7.),
    (&[[0.086, 26., 10., 0.], [0.074, 44., 15., 1.], [0.060, 64., 12., 0.]], -4.),
    // The neck's two cords: from the notch, and from the bone, up to behind the ear.
    (&[[0.052, 5., 9., 0.3], [0.020, 14., 12., 1.], [-0.020, 32., 14., 1.], [-0.062, 62., 13., 0.]], 8.),
    (&[[0.036, 30., 9., 0.], [0.006, 38., 11., 1.], [-0.036, 56., 10., 0.]], 5.),
    // The blade: its edge along the spine, its lower corner, the ridge across it out to the shoulder.
    (&[[0.030, 162., 12., 0.], [0.080, 157., 17., 1.], [0.150, 150., 19., 1.], [0.200, 138., 15., 0.]], 9.),
    (&[[0.062, 154., 13., 0.], [0.044, 138., 17., 1.], [0.024, 118., 16., 0.9], [0.010, 100., 12., 0.]], 8.),
    // The spine's own points down between them.
    (&[[-0.010, 180., 15., 0.4], [0.040, 180., 17., 1.], [0.110, 180., 15., 0.6], [0.180, 180., 12., 0.]], 7.),
];

/// What a build makes of them.
pub struct Build {
    pub s: f32,
    /// How far muscles stand out, 1 on an ordinary man.
    pub cut: f32,
    pub heavy: f32,
    pub lean: f32,
    pub young: f32,
    pub breast: f32,
    /// One of a kind that is all bone and sinew: its fat hides less of them.
    pub brute: bool,
}

/// The axis of a limb and how it is turned, a place at a time.
struct Axis { a: V3, b: V3, c: V3, front: [V3; 2], out: [V3; 2] }

impl Axis {
    fn new(a: V3, b: V3, c: V3, out: V3) -> Axis {
        let of = |a: V3, b: V3| { let d = unit(sub(b, a)); let o = unit(sub(out, mul(d, dot(out, d)))); (cross(d, o), o) };
        let ((f, o), (g, p)) = (of(a, b), of(b, c));
        Axis { a, b, c, front: [f, g], out: [o, p] }
    }

    fn at(&self, t: f32) -> V3 { if t < 1. { add(self.a, mul(sub(self.b, self.a), t)) } else { lerp(self.b, self.c, t - 1.) } }

    fn way(&self, t: f32, degrees: f32) -> V3 {
        // Turned over from one bone's way to the other's about the joint.
        let k = ((t - 0.9) / 0.2).clamp(0., 1.);
        let (s, c) = degrees.to_radians().sin_cos();
        unit(add(mul(lerp(self.front[0], self.front[1], k), c), mul(lerp(self.out[0], self.out[1], k), s)))
    }
}

/// A place of a line on the skin: where, the way out, how wide and high it is there, and how deep the bone lies.
type Knot = (V3, V3, f32, f32, f32);

/// How far along the way out the skin is.
fn skin(f: &Field, from: V3, way: V3, most: f32) -> Option<f32> {
    let (mut far, mut last) = (0f32, 0f32);
    while far < most {
        let d = f.at(add(from, mul(way, far)));
        if d >= 0. {
            // The field says too much inside, where what is raised on the skin is felt: a step can go past it.
            let (mut a, mut b) = (last, far);
            for _ in 0..12 { let m = (a + b) / 2.; if f.at(add(from, mul(way, m))) < 0. { a = m } else { b = m } }
            return Some(b);
        }
        last = far;
        far += (-d * 0.6).max(0.0008);
    }
    None
}

/// All of it, on what is there of the body so far.
pub fn lay(m: &mut Make, h: &HumanRecipe, b: &Bones, k: &Build) {
    // The other side's limbs are not what a place on this one lies under.
    let f = Field::new(m.pieces.iter().filter(|p| !(matches!(p.part, Part::Arm | Part::Leg) && p.left_out())).cloned().collect());
    let s = k.s;
    let soft = 1.5 + 0.5 * k.heavy + 0.4 * k.young;
    let mut laid: Vec<(Strand, Part)> = Vec::new();
    let mut put = |line: Line, high: f32, part: Part, place: &dyn Fn(f32, f32) -> (V3, V3, f32), most: f32| {
        if high.abs() < 2e-4 { return }
        const N: usize = 13;
        let knots: [Option<Knot>; N] = std::array::from_fn(|i| {
            let [t, round, wide, proud] = curve(line, i as f32 / (N - 1) as f32);
            let (from, way, size) = place(t, round);
            let deep = skin(&f, from, way, most)?;
            // On the left half only: the other is its mirror.
            let at = add(from, mul(way, deep));
            (at[0] > -0.002 * s).then_some((at, way, wide * 0.00114 * size, high * proud.clamp(0., 1.15), deep))
        });
        // One that found the skin of something else on its way out is left out: its neighbours say about how far that is.
        let deep = |i: usize, by: usize| knots.get(i.wrapping_add(by)).copied().flatten().map(|k| k.4);
        let fits = |i: usize| -> bool {
            let Some(own) = deep(i, 0) else { return false };
            let (a, b) = (deep(i, usize::MAX), deep(i, 1));
            let say = match (a, b) { (Some(a), Some(b)) => (a + b) / 2., (Some(a), None) => a, (None, Some(b)) => b, _ => return false };
            (own - say).abs() < 0.012 * s + 0.12 * say
        };
        let good: Vec<bool> = (0..N).map(fits).collect();
        // Where some of it is missing it runs out before that, as it does at its own ends.
        let knots: Vec<_> = (0..N).filter(|i| good[*i]).filter_map(|i| {
            let mut k = knots[i]?;
            let gap = (0..N).filter(|j| !good[*j]).map(|j| i.abs_diff(j)).min().unwrap_or(N);
            k.3 *= match gap { 1 => 0., 2 => 0.65, _ => 1. };
            Some(k)
        }).collect();
        if knots.len() > 3 { laid.push((Strand::new(&knots, soft), part)) }
    };
    let (more, under) = if k.brute { (1.35, 0.30) } else { (1., 0.85) };
    let muscle = |mm: f32| mm * 0.001 * s * k.cut * more;
    let bone = |mm: f32| mm * 0.001 * s * (1. - under * k.heavy) * (1. - 0.45 * k.young) * (1. + 0.6 * k.lean);
    if h.has("arms") {
        let ax = Axis::new(b.at("upperarm_l"), b.at("lowerarm_l"), b.at("hand_l"), [std::f32::consts::FRAC_1_SQRT_2, 0., std::f32::consts::FRAC_1_SQRT_2]);
        let size = [len(sub(ax.b, ax.a)) / 0.28 * 0.4 + s * 0.6, len(sub(ax.c, ax.b)) / 0.26 * 0.4 + s * 0.6];
        for (line, high) in ARM { put(line, muscle(high), Part::Arm, &|t, r| (ax.at(t), ax.way(t, r), size[usize::from(t > 1.)]), 0.14 * s) }
    }
    let ax = Axis::new(b.at("thigh_l"), b.at("calf_l"), b.at("foot_l"), [1., 0., 0.]);
    let size = [len(sub(ax.b, ax.a)) / 0.42 * 0.3 + s * 0.7, len(sub(ax.c, ax.b)) / 0.42 * 0.3 + s * 0.7];
    for (i, (line, high)) in LEG.into_iter().enumerate() {
        // The knee's are bone.
        let high = match i { 9..16 => bone(high), 26 => high * 0.001 * s * (0.7 + 0.5 * k.heavy), _ => muscle(high) };
        put(line, high, Part::Leg, &|t, r| (ax.at(t), ax.way(t, r), size[usize::from(t > 1.)]), 0.17 * s)
    }
    if h.without.iter().all(|w| w != "trunk") {
        let (top, y) = (b.at("neck_01")[2], b.at("spine_03")[1]);
        let place = |z: f32, r: f32| { let (sn, c) = r.to_radians().sin_cos(); ([0.004 * s, y, top - z * s], [sn, -c, 0.], s) };
        for (i, (line, high)) in TRUNK.into_iter().enumerate() {
            let high = muscle(high) * if i < 3 { (1. - k.breast * 0.8).max(0.) } else { 1. };
            put(line, high, Part::Trunk, &place, 0.30 * s)
        }
        for (i, (line, high)) in BONES.into_iter().enumerate() {
            // The furrow is there on anyone, deeper by what lies beside it.
            let high = if i == 5 { high * 0.001 * s * (0.55 + 0.45 * k.cut) } else { bone(high) };
            put(line, high, Part::Trunk, &place, 0.30 * s)
        }
        for (line, high) in BRUTE.into_iter().filter(|_| k.brute) { put(line, bone(high), Part::Trunk, &place, 0.36 * s) }
    }
    for (r, part) in laid {
        m.part = part;
        m.put(Shape::Strand(Box::new(r)), What::Raise(1.), true);
    }
}
