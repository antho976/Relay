//! The head as a sculptor would block it: a cage of some 700 points laid through a face's own
//! landmarks (`head.cage`), its loops running round the eye, the mouth, the nostril and the ear
//! as the muscles do, made smooth by [`super::cage`]. What a person is like moves regions of the
//! cage; what a face does moves its loops. Places are centimetres on a head 23.2 cm tall, from
//! the point between the eyes: x to its left, y to its back, z up.

use super::cage::{read, Net, Nets};
use relay_mesh::math::{add, len, lerp, mul, sub, unit, V3};
use std::sync::OnceLock;

/// How finely the cage can be cut.
pub const LEVELS: usize = 3;

/// The usual eye's middle and the radius of its ball.
pub const EYE: V3 = [3.2, -7.2, 0.];
pub const BALL: f32 = 1.2;

/// What a point of the cage is, by its name.
#[derive(Debug, Clone, Copy, PartialEq)]
pub enum Of {
    /// Loops round the eye, 0 on the ball under the lids, 2 the lid's front edge, 4 its fold, 6 the
    /// rim of the socket, 7 the brow; and where on it, 0 the inner corner, 4 over the pupil, 8 the outer corner.
    Lid(u8, u8),
    /// Rows round the mouth, 0 inside, 1 where the lips meet, 2 their fullest, 3 the edge of the red; and
    /// where, 0 the upper middle, 5 the corner, 10 the lower middle.
    Lip(u8, u8),
    /// Rings from the ear's root to its canal, 0 to 7.
    Ear(u8, u8),
    /// Behind the lips: how deep.
    Bag(u8, u8),
    /// How far down the neck, 0 to 1.
    Neck(f32),
    Skin,
}

pub struct Base {
    pub names: Vec<String>,
    /// Where the surface goes at each point of the cage on the usual head.
    pub on: Vec<V3>,
    pub of: Vec<Of>,
    pub nets: Nets,
    /// The usual head at the finest points: what paint and strokes go by, whoever's head it is.
    pub still: Vec<V3>,
    /// How far each of those is over the lips, the lids and the ears: see [`crate::tex::visage`].
    pub over: Vec<V3>,
    /// How far down the neck each point of the cage is, for what hangs there: 0 on the jaw's edge and under the skull, 1 on the last row;
    /// less than 0 above. Beside a nought: the first number of a point in the middle is held there.
    pub down: Vec<[f32; 2]>,
    /// Lines along its loops, where its points have no names.
    pub chains: Option<Chains>,
}

/// Lines of points: the lids' front rims and their edges on the ball, upper and lower, from the inner corner to the outer; where the lips
/// meet and where their red ends, upper and lower, from the middle to the corner.
pub struct Chains { pub lid: [Vec<u32>; 2], pub edge: [Vec<u32>; 2], pub line: [Vec<u32>; 2], pub red: [Vec<u32>; 2] }

/// The same of a point of the cage: 0 where the lips meet and 1 where their red ends, 0 on the edge
/// of a lid and 1 in its fold, 1 on an ear.
fn over(of: &Of) -> V3 {
    match of {
        Of::Lip(r, _) => [[0., 0.33, 0.67, 1., 1.5, 2.2][*r as usize], 3., 0.],
        Of::Bag(..) => [-0.5, 3., 0.],
        Of::Lid(r, _) => [3., [-0.3, 0., 0.33, 0.67, 1., 1.6, 2.4, 3.][*r as usize], 0.],
        Of::Ear(r, _) => [3., 3., (*r as f32 / 2.).min(1.)],
        _ => [3., 3., 0.],
    }
}

fn told(name: &str) -> Of {
    let (a, b) = (&name[..1], &name[1..]);
    let k = |s: &str| s.parse::<u8>().ok();
    match a {
        "E" => {
            let row = "zabcdefg".find(&b[..1]);
            match (row, k(&b[1..])) { (Some(r), Some(i)) => Of::Lid(r as u8, i), _ => Of::Skin }
        }
        "L" => match ("abcdef".find(&b[..1]), k(&b[1..])) { (Some(r), Some(i)) => Of::Lip(r as u8, i), _ => Of::Skin },
        "M" => match ("abcd".find(&b[..1]), k(&b[1..])) { (Some(r), Some(i)) => Of::Bag(r as u8, i), _ => Of::Skin },
        "J" => match &b[..1] { "e" => Of::Neck(0.25), "f" => Of::Neck(0.6), "g" => Of::Neck(1.), _ => Of::Skin },
        "S" => {
            let row = b.trim_end_matches(|c: char| !c.is_ascii_digit());
            let row = if b.len() > row.len() { row } else { &b[..b.len() - 1] };
            match row { "15" => Of::Neck(0.15), "16" => Of::Neck(0.4), "17" => Of::Neck(0.7), "18" => Of::Neck(1.), _ => Of::Skin }
        }
        "A" | "B" | "H" | "T" | "U" | "W" | "X" | "Y" => match ("ABHTUWXY".find(a), k(b)) { (Some(r), Some(i)) => Of::Ear(r as u8, i), _ => Of::Skin },
        _ => Of::Skin,
    }
}

impl Base {
    pub fn of(text: &str) -> Result<Base, String> {
        let w = read(text)?;
        let mid = w.at.iter().map(|p| p[0] == 0.).collect();
        let nets = Nets::new(Net::new(w.faces, mid), LEVELS);
        let still = nets.smooth(&nets.through(&w.at, 12));
        let of: Vec<Of> = w.names.iter().map(|n| told(n)).collect();
        let over = nets.smooth(&of.iter().map(|o| { let [a, b, c] = over(o); [1., a, b, c] }).collect::<Vec<_>>()).into_iter().map(|x| [x[1], x[2], x[3]]).collect();
        let down = super::chins::rows(&w.names, &w.at);
        Ok(Base { of, names: w.names, on: w.at, nets, still, over, down, chains: None })
    }

    pub fn point(&self, name: &str) -> usize {
        self.names.iter().position(|n| n == name).unwrap_or(0)
    }
}

/// The cage every head is made from.
pub fn base() -> &'static Base {
    static BASE: OnceLock<Base> = OnceLock::new();
    crate::threads::once(&BASE, || Base::of(include_str!("head.cage")).expect("head.cage is whole"))
}

/// What a head is like: sliders by name, 0 the usual, and the build it goes with.
pub struct Like<'a> {
    pub face: &'a dyn Fn(&str) -> f32,
    pub masc: f32,
    pub old: f32,
    pub young: f32,
    pub heavy: f32,
    pub lean: f32,
}

pub fn ease(x: f32) -> f32 {
    let x = x.clamp(0., 1.);
    x * x * (3. - 2. * x)
}

/// A region drawn along: whole in the middle of an egg, nothing at its rim.
struct Pull { at: V3, r: V3, by: V3 }

impl Pull {
    fn on(&self, q: V3) -> V3 {
        let d: f32 = (0..3).map(|k| ((q[k] - self.at[k]) / self.r[k]).powi(2)).sum();
        if d >= 1. { return [0.; 3] }
        mul(self.by, (1. - d) * (1. - d))
    }
}

/// Where a head's eye is and how it differs from the usual.
#[derive(Debug, Clone, Copy, PartialEq)]
pub struct Eye {
    pub at: V3,
    pub size: f32,
    pub tilt: f32,
    /// How much further open the lids are.
    pub open: f32,
}

/// The cage of one head: where its surface goes at each point.
pub struct Head {
    pub on: Vec<V3>,
    pub eye: Eye,
}

pub fn head(b: &Base, like: &Like) -> Head {
    let f = |n: &str| (like.face)(n);
    let (m, old, young, heavy, lean) = ((like.masc - 0.5) * 2., like.old, like.young, like.heavy, like.lean);
    // How much of a woman's softer shape.
    let soft = (-m).max(0.) * (1. - 0.7 * lean.min(1.)) * (1. - 0.6 * old);
    let mut pulls: Vec<Pull> = Vec::new();
    let mut pull = |at: V3, r: V3, by: V3| if len(by) > 1e-5 { pulls.push(Pull { at, r, by }) };
    // ---- forehead and brow
    let fore = f("forehead") + 0.75 * young - if m > 0. { 0.12 } else { 0.50 } * m;
    // It leans from the brow up.
    pull([0., -8.6, 7.2], [8.5, 6., 6.4], [0., -0.72 * fore, 0.10 * fore]);
    // Hers is round, foremost in its middle.
    pull([0., -5.6, 9.6], [8.5, 6.0, 4.8], [0., -0.60 * soft, 0.34 * soft]);
    let brow = f("brow") + if m > 0. { 0.36 } else { 0.85 } * m - 0.45 * young;
    // A ridge stands out; where there is none the forehead runs straight down to the eyes.
    let (tall, far) = if brow > 0. { (2.0, 0.46) } else { (2.3, 0.26) };
    pull([2.5, -9.4, 2.1], [3.8, 3., tall], [0., -far * brow, -0.16 * brow]);
    pull([0., -9.6, 2.0], [2.6, 2.4, tall], [0., -0.55 * far * brow, 0.]);
    pull([4.9, -7.7, 1.7], [2.4, 2.8, tall], [0.10 * brow, -0.20 * brow, 0.]);
    // Her brow runs down into the nose nearly level, with no knob at its inner ends.
    pull([0., -9.1, -0.1], [2.4, 1.8, 1.5], [0., -0.24 * soft, 0.]);
    pull([0.66, -9.5, 1.9], [0.7, 1.6, 1.4], [0., -0.05 * soft, 0.]);
    // It is arched, highest over the outer third.
    pull([4.0, -8.8, 2.2], [2.6, 2.8, 1.9], [0., 0., 0.26 * soft]);
    // ---- nose
    let nl = f("nose_long") + if m > 0. { 0.30 } else { 0.16 } * m - 0.75 * young + 0.22 * old;
    // However short, it is still a nose.
    let nl = if nl < 0. { nl / (1. - 0.6 * nl) } else { nl };
    let after = { let x = f("nose_long"); if x < 0. { x / (1. - 0.6 * x) } else { x } };
    let nw = 0.30 * f("nose_wide") + 0.06 * m.max(0.) - 0.05 * young + 0.05 * old + 0.06 * heavy;
    let hump = f("nose_bridge") + if m > 0. { 0.30 } else { -0.10 } * m - 0.85 * young;
    let up = f("nose_tip") - if m > 0. { 0.55 } else { 0.24 } * m + 0.55 * young - 0.30 * old;
    pull([0., -10.2, -1.4], [3.0, 3.2, 3.2], [0., -0.38 * hump, 0.]);
    pull([0., -9.2, 0.3], [2.3, 2.0, 2.0], [0., -0.19 * hump, 0.]);
    // Hers stands out as far for its length, and dips a little.
    pull([0., -9.9, -1.7], [2.4, 2.8, 2.4], [0., -0.10 * soft, 0.]);
    pull([0., -11.4, -4.0], [2.4, 2.6, 2.2], [0., -0.16 * soft, 0.]);
    pull([0., -11.6, -4.1], [1.6, 2.0, 1.6], [0., 0.10 * up, 0.42 * up]);
    pull([0., -9.2, 0.5], [1.7, 2.4, 2.0], [0., -0.34 * f("nose_root"), 0.05 * f("nose_root")]);
    pull([0., -11.1, -4.0], [1.5, 1.8, 1.4], [0., -0.10 * f("nose_ball"), -0.08 * f("nose_ball")]);
    pull([1.45, -9.8, -4.3], [1.0, 1.5, 1.2], [0.06 * f("nostrils"), 0., 0.30 * f("nostrils")]);
    // ---- cheeks
    let bones = f("cheekbones") + if m > 0. { 0.10 } else { 0.35 } * m + 0.25 * lean - 0.45 * young - 0.15 * heavy;
    let bones = if bones > 0.6 { 0.6 + 0.5 * (bones - 0.6) } else { bones };
    pull([5.1, -7.0, -2.0], [3.2, 3.8, 3.0], [0.24 * bones, -0.28 * bones, 0.10 * bones]);
    pull([6.5, -3.6, -1.6], [2.2, 3.8, 2.8], [0.22 * bones, 0., 0.]);
    let full = 0.75 * f("cheeks") + 1.35 * heavy + 0.75 * young - 0.14 * m.max(0.) - 0.42 * m.min(0.) - 0.80 * lean - 0.35 * old;
    pull([4.7, -7.0, -5.2], [3.0, 4.0, 3.4], [0.45 * full, -0.42 * full, 0.]);
    pull([3.2, -8.6, -3.4], [2.0, 2.4, 1.8], [0., -0.16 * full, 0.]);
    pull([4.6, -5.6, -9.0], [3.2, 4.0, 2.8], [0.62 * heavy + 0.18 * old, -0.20 * heavy, -0.55 * heavy - 0.45 * old]);
    pull([0., -6.4, -11.6], [4.6, 4.4, 2.6], [0., -0.25 * heavy, -1.5 * heavy + 0.30 * lean - 0.25 * old]);
    pull([6.6, -4.4, 2.2], [2.2, 3.4, 3.2], [-0.24 * lean - 0.22 * old + 0.12 * young, 0., 0.]);
    // ---- jaw and chin
    let chin = f("chin") + if m > 0. { 0.18 } else { 0.06 } * m - 0.85 * young;
    pull([0., -9.6, -10.3], [3.2, 2.8, 2.3], [0., -0.62 * chin, -0.32 * chin]);
    pull([0., -9.2, -11.0], [4.2, 4.4, 2.6], [0., 0., 0.24 * soft]);
    pull([1.6, -9.0, -10.3], [2.6, 2.8, 2.4], [if m > 0. { 0.26 } else { 0.20 } * m, 0., 0.]);
    // The jaw's corner under the ear: square on a man, drawn in and up on a woman.
    pull([5.3, -1.2, -7.6], [2.0, 3.4, 2.4], [if m > 0. { 0.16 } else { 0.10 } * m, 0., if m > 0. { -0.26 } else { -0.34 } * m]);
    // The cheekbone's own plane: it stands forward and out under the eye's outer half, and the cheek falls away below it.
    let plane = (1. - 0.6 * young) * (1. - 0.55 * heavy) * (1. - 0.45 * soft);
    let hollow = plane * (0.35 + 0.45 * (f("cheekbones") - f("cheeks")).clamp(-1., 1.));
    pull([4.5, -7.8, -2.7], [2.5, 2.8, 1.9], [0.08 * plane, -0.13 * plane, 0.]);
    pull([5.1, -6.6, -5.2], [2.2, 3.0, 2.3], [-0.16 * hollow, 0.16 * hollow, 0.]);
    // Beside the chin the jaw's front turns back, on a man more.
    pull([2.7, -8.3, -9.0], [1.5, 2.0, 1.6], [0., (0.10 + 0.08 * m.max(0.)) * plane, 0.]);
    // The hollow between cheekbone and jaw, filled on a woman.
    pull([4.5, -6.6, -5.4], [2.2, 2.8, 2.4], [-0.07 * m.max(0.), 0.10 * m.max(0.), 0.]);
    // Her cheek is one pad from under the eye to beside the mouth, its outline one curve down to the chin.
    pull([3.7, -8.0, -3.7], [3.0, 3.2, 3.0], [0.10 * soft, -0.40 * soft, 0.]);
    // From the lid down to it runs one even slope.
    pull([2.5, -8.6, -2.35], [1.9, 2.2, 1.1], [0., -0.12 * soft, 0.]);
    pull([2.7, -8.4, -1.25], [1.7, 2.0, 0.7], [0., 0.03 * soft, 0.]);
    pull([4.8, -6.2, -5.2], [3.4, 4.6, 4.8], [0.26 * soft, -0.40 * soft, 0.]);
    // Beside the chin the jaw's body is as full.
    pull([3.4, -7.6, -9.4], [2.4, 2.2, 1.9], [0.30 * soft, -0.04 * soft, 0.]); pull([2.6, -4.6, -11.9], [1.8, 2.6, 1.1], [-0.26 * soft, 0., 0.10 * soft]);
    pull([5.4, -3.6, -6.0], [2.8, 5.0, 4.8], [0.36 * soft, -0.05 * soft, 0.]);
    pull([4.4, -4.6, -8.6], [2.6, 4.2, 2.6], [0.24 * soft, -0.10 * soft, 0.]);
    // Its corner low and square, or high with one slope from the ear to the chin.
    let square = f("jaw_angle");
    pull([5.3, -1.0, -7.8], [2.6, 4.4, 3.4], [0.24 * square, 0.22 * square, -0.62 * square]);
    pull([4.2, -4.6, -9.4], [2.4, 3.4, 2.0], [0.10 * square, 0., -0.20 * square]);
    pull([2.0, -8.7, -10.5], [2.7, 3.0, 2.3], [0.46 * f("chin_wide"), -0.12 * f("chin_wide"), 0.]);
    pull([0., -8.8, -11.2], [5.2, 5.4, 3.4], [0., 0., -0.55 * f("chin_long")]);
    // ---- temples, and how far over the eye the brow lies
    pull([6.0, -5.2, 3.6], [3.0, 4.6, 4.6], [0.44 * f("temples"), -0.12 * f("temples"), 0.]);
    pull([3.2, -9.0, 2.3], [4.6, 3.2, 2.0], [0., 0., 0.36 * f("brow_high")]);
    // Behind the jaw it runs into the neck without an edge.
    pull([5.4, 2.4, -6.8], [1.9, 2.8, 3.4], [-0.26 * soft, 0., 0.]);
    // ---- the profile: one that comes forward in the middle, or one whose brow and chin do
    let round = f("profile");
    pull([0., -9.8, -4.6], [7.0, 6.0, 5.6], [0., -0.42 * round, 0.]);
    pull([0., -8.6, -11.0], [5.6, 6.0, 3.6], [0., 0.62 * round, 0.]);
    pull([0., -9.0, 5.6], [7.5, 5.0, 5.0], [0., 0.30 * round, 0.]);
    // ---- mouth
    let out = f("mouth_out") + 0.12 * young;
    pull([0., -9.8, -7.1], [4.4, 3.8, 2.8], [0., 0., -0.22 * f("philtrum")]);
    let curve = f("mouth_curve") + 0.25 * soft + 0.15;
    pull([2.8, -9.0, -7.1], [1.5, 2.2, 1.5], [0., 0.04 * curve, 0.20 * curve]);
    // At rest the lips lie behind the line from the nose to the chin.
    pull([0., -9.8, -7.1], [4.8, 3.8, 3.2], [0., 0.17, 0.]);
    // The teeth's whole arch goes, wide and to the chin, and the lips a little more: no ball under the nose.
    pull([0., -9.4, -7.6], [5.4, 4.6, 4.2], [0., -0.42 * out, 0.]);
    pull([0., -9.8, -7.1], [3.4, 2.4, 1.5], [0., -0.14 * out, 0.]);
    // ---- ageing: bags under the eyes, the brow sunk, the corners of the mouth drawn down
    pull([3.3, -8.4, -1.2], [1.8, 1.4, 0.9], [0., -0.28 * old, -0.12 * old]);
    // The cheek hangs over the line from the nose to the mouth, and the jaw's edge sags beside the chin.
    pull([3.4, -8.6, -5.2], [1.5, 1.8, 2.2], [0.06 * old, -0.26 * old, -0.10 * old]);
    pull([2.2, -9.2, -5.0], [0.8, 1.4, 1.9], [0., 0.16 * old, 0.]);
    pull([4.0, -7.4, -9.6], [1.9, 2.4, 1.7], [0.17 * old, -0.25 * old, -0.42 * old]);
    // The pad of the cheek has slid down off its bone, and the temple and the skin under the eye have sunk in.
    pull([3.9, -8.1, -2.3], [2.2, 2.4, 1.5], [0., 0.20 * old, -0.10 * old]);
    pull([6.0, -5.4, 2.6], [2.4, 3.6, 3.4], [-0.20 * old, 0.06 * old, 0.]);
    // The lip under the nose has grown long, and the outer end of the brow come down on the lid.
    pull([0., -9.8, -6.9], [3.6, 3.4, 2.4], [0., 0.06 * old, -0.14 * old]);
    pull([4.7, -8., 1.5], [2.0, 2.2, 1.3], [0., 0., -0.20 * old]);
    pull([3.6, -9., 1.6], [2.8, 2., 1.4], [0., 0., -0.16 * old]);
    pull([2.7, -8.7, -7.2], [1.6, 2., 1.4], [0., 0.05 * old, -0.16 * old]);

    let long = 0.12 * f("jaw_long") + 0.006 * m - 0.13 * young + 0.03 * lean;
    let wide = 0.13 * f("jaw_wide") + if m > 0. { 0.024 } else { 0.030 } * m - 0.09 * young + 0.05 * heavy - 0.02 * lean;
    let skull = 0.08 * f("skull") + 0.05 * young;
    let broad = 0.075 * f("face_wide") - 0.012 * lean + 0.035 * heavy;
    let size = 1. + { let x = f("eye_size"); if x > 0. { 0.34 * x } else { 0.26 * x } } + 0.17 * young - if m > 0. { 0.025 } else { 0.08 } * m;
    let sunk = 0.35 * f("eye_deep") + 0.07 * m - 0.10 * young + 0.10 * old;
    let aside = 0.40 * f("eye_wide") + 0.75 * (size - 1.).max(-0.2);
    let tilt = 0.15 * f("eye_tilt") - if m > 0. { 0.012 } else { 0.035 } * m - 0.05 * old;
    let open = 0.11 + 0.38 * f("eye_open") - 0.16 * old - 0.05 * m;
    let droop = f("lids") + 0.75 * old + 0.18 * m;
    let single = f("eye_fold");
    let mouth_wide = 0.24 * f("mouth_wide") + 0.012 * m.max(0.) - 0.03 * m.min(0.) - 0.13 * young;
    let lips = f("lips") - if m > 0. { 0.34 } else { 0.03 } * m - 0.42 * old + 0.10 * young;
    // Full lips are full, not a beak.
    let lips = if lips > 0. { lips / (1. + 0.38 * lips) } else { lips };
    let ears = 1.04 + if f("ears") > 0. { 0.36 } else { 0.20 } * f("ears") + 0.08 * old + 0.05 * young;
    let (ear_out, point) = (f("ears_out"), f("ears_point").max(0.));

    // The regions alone, at a place of the usual head.
    let moved = |q: V3| -> V3 {
        let mut d = pulls.iter().fold([0.; 3], |s, p| add(s, p.on(q)));
        d[0] *= ease(q[0] / 0.8);
        // The skull over the brow and behind the ears.
        let w = ease((q[2] + 0.45 * (q[1] + 3.) - 0.5) / 5.);
        d = add(d, mul(sub(q, [0., 1., 1.]), skull * w));
        // Long from front to back, or short and round; high over the brow, or low.
        let above = ease((q[2] + 5.) / 5.);
        d[1] += (q[1] + 2.) * 0.085 * f("skull_long") * ease((q[1] + 3.) / 5.) * above;
        d[0] -= q[0] * 0.045 * f("skull_long") * ease((q[1] + 8.) / 6.) * above;
        d[2] += (q[2] - 3.).max(0.) * 0.10 * f("crown") * ease((q[2] - 3.) / 3.);
        // The whole of it broader or narrower, its middle less so.
        d[0] += q[0] * broad * (0.45 + 0.55 * ease((q[0] - 1.) / 4.));
        // The face below the nose's root, longer or shorter: the lip under the nose least of all, and the chin takes what that leaves.
        let front = ease((1.5 - q[1]) / 5.);
        if q[2] < -1. { d[2] += (q[2] + 1. + 1.5 * (ease((-4.6 - q[2]) / 2.0) - ease((-8.4 - q[2]) / 2.6))) * long * front }
        // What is under the nose goes most of the way with it: the lip between them is neither an ape's nor none.
        d[2] -= 0.30 * after * ease((-4.6 - q[2]) / 1.4) * front;
        // The jaw, from its corner to beside the chin.
        let low = ease((-0.8 - q[2]) / 7.0) * ease((q[0] - 1.6) / 2.6) * ease((3. - q[1]) / 3.);
        let mut drawn = q[0] * wide * low;
        // Hers is an oval: under the mouth it draws in to a small round chin.
        if soft > 0. && q[1] < -1. { drawn -= q[0] * 0.135 * soft * ease((-5.0 - q[2]) / 5.4) * ease((q[2] + 14.4) / 3.4) * ease((-q[1] - 1.) / 3.) * (0.4 + 0.6 * ease((q[0] - 1.) / 2.2)) }
        d[0] += drawn;
        // Drawn in, the cheek beside the mouth keeps as far forward as it was, or the mouth would stand on a muzzle.
        if drawn < 0. { d[1] += 0.75 * drawn * ease((q[0] - 1.7) / 1.2) * ease((5.6 - q[0]) / 1.8) * ease((-5. - q[1]) / 2.) * ease((q[2] + 10.2) / 2.) }
        // The nose as a whole, longer or shorter: what stands out most goes furthest, so its line stays a line.
        if q[1] < -8.6 && q[0] < 2.9 && q[2] < 1.2 && q[2] > -6.2 {
            let w = ease((2.9 - q[0]) / 1.3) * ease((q[2] + 6.2) / 1.3) * ease((1.2 - q[2]) / 1.6);
            d[1] += (q[1] + 8.6) * 0.26 * nl * w;
            d[2] += (q[2] - 0.2) * 0.10 * nl * w;
        }
        // Her bridge is as wide as it is round, and runs out into the cheeks.
        if soft > 0. && q[1] < -8.4 && q[0] < 2.2 {
            d[0] += q[0] * 0.04 * soft * ease((0.8 - q[2]) / 1.2) * ease((q[2] + 4.6) / 1.2) * ease((2.2 - q[0]) / 1.0);
        }
        // Its bridge is a blade or a broad back; its tip fine or a ball.
        if q[1] < -8.7 && q[0] < 2. && q[2] < 1.6 && q[2] > -5.4 {
            let aside = ease((2. - q[0]) / 1.0);
            d[0] += q[0] * aside * (0.24 * f("nose_ridge") * ease((1.6 - q[2]) / 1.4) * ease((q[2] + 3.8) / 1.4) + 0.24 * f("nose_ball") * ease((-2.6 - q[2]) / 1.0) * ease((-q[1] - 9.6) / 1.0));
        }
        // The nose's wings and its sides.
        if q[1] < -8.8 && q[2] < 0.6 && q[2] > -5.2 && q[0] < 2.6 {
            let w = ease((q[2] - 0.6) / -3.6) * ease((2.6 - q[0]) / 0.9) * ease((q[2] + 5.3) / 0.6);
            d[0] += q[0] * nw * w;
        }
        d
    };
    let eye = Eye { at: { let mut d = moved(EYE); d[0] = d[0].max(-0.2) + aside; d[1] += sunk; add(EYE, d) }, size, tilt, open };

    let mut on: Vec<V3> = b.on.iter().zip(&b.of).map(|(q, of)| {
        let mut p = add(*q, mul(moved(*q), if let Of::Neck(t) = of { 1. - ease(*t / 0.5) } else { 1. }));
        // ---- the eye goes as one: its own size, tilt and place, easing off round it
        let e = sub(*q, EYE);
        let far = (e[0] * e[0] + e[2] * e[2]).sqrt();
        let near = if q[1] < -4. { 1. - ease((far - 1.75) / 2.1) } else { 0. };
        if near == 0. && q[1] < -2. && far < 4.8 {
            let w = (1. - ease((far - 1.6) / 3.2)) * ease((-q[1] - 2.) / 3.) * (size - 1.);
            p[0] += e[0] * w * ease(q[0] / 1.5);
            p[2] += e[2] * w;
        }
        if near > 0. {
            let mut t = mul(e, size);
            if let Of::Lid(r, k) = of {
                let w = [1., 1., 1., 0.95, 0.75, 0.4, 0.1, 0.][*r as usize];
                let line = 0.05 * e[0] - 0.02;
                // The upper lid does most of it; the lower one has the cheek under it.
                t[2] += (e[2] - line) * open * w * size * if e[2] > line { 1.15 } else { 0.5 };
                let top = (*k as f32 - 4.).abs() / 4.;
                if *k < 9 && *k > 0 {
                    // At rest the upper lid lies over the top of the iris.
                    t[2] -= 0.13 * size * w * (1. - top * top);
                    // A heavy lid: its fold comes down over it, and the lid with it a little.
                    let s = (1. - top * top * 0.6) * droop;
                    let (dy, dz) = [(0., 0.), (0., -0.05), (0., -0.05), (0., -0.06), (-0.03, -0.10), (-0.07, -0.17), (-0.03, -0.08), (0., 0.)][*r as usize];
                    t[1] += dy * s; t[2] += dz * s;
                    // Her brow rounds off into the socket with no ledge over the lid.
                    t[1] += [0., 0., 0., -0.02, -0.06, -0.10, 0.06, 0.02][*r as usize] * soft * (1. - 0.5 * top * top);
                    t[2] += [0., 0., 0., 0., 0.02, 0.06, 0.12, 0.][*r as usize] * soft;
                }
                if single > 0. && (*k < 7 || *k == 15) {
                    // No crease: the fold is full and lies over the lid, down past the inner corner.
                    let inner = ease((3.5 - *k as f32) / 3.5) * f32::from(*k < 7) + 0.4 * f32::from(*k == 15);
                    let (dy, dz) = [(0., 0.), (0., 0.), (-0.01, -0.02), (-0.10, 0.02), (-0.24, -0.15), (-0.14, -0.20), (-0.03, -0.05), (0., 0.)][*r as usize];
                    t[1] += dy * single; t[2] += (dz - 0.16 * inner * f32::from(*r >= 3 && *r < 6)) * single;
                    if *r >= 3 && *r < 6 { t[0] += 0.10 * inner * single }
                }
            }
            t[2] += e[0] * tilt;
            // In depth only the lids go with it: the brow and the cheek stand where their own bone does.
            let tall = e[2] * if e[2] > 0. { 1.35 } else { 1.1 };
            let deep = near.min(1. - ease(((e[0] * e[0] + tall * tall).sqrt() - 1.6) / 1.4));
            // Its size eases off far more slowly than its place, and never reaches the bridge of the nose.
            let grown = mul(e, size - 1.);
            let to = sub(add(eye.at, t), grown);
            let wide = if let Of::Lid(0..=5, _) = of { 1. } else { 1. - ease((far - 1.6) / 3.2) };
            p = [
                p[0] + (to[0] - p[0]) * near + grown[0] * wide * ease(q[0] / 1.5),
                p[1] + (to[1] - p[1]) * deep + grown[1] * wide.min(deep),
                p[2] + (to[2] - p[2]) * near + grown[2] * wide,
            ];
            // What lies on the ball stays on it.
            if let Of::Lid(0..=3, _) = of {
                let d = sub(p, eye.at);
                let was = len(e);
                if was < 1.5 { p = add(eye.at, mul(unit(d), was * size)) }
                // What turns in behind the lid goes into the ball at once, or it would show in the corners.
                if let Of::Lid(0, _) = of { p = add(eye.at, mul(sub(p, eye.at), 0.86)) }
            }
        }
        // ---- the mouth: wider as one, its lips fuller out of the line between them
        let reach = match of { Of::Lip(..) | Of::Bag(..) => 1., _ => 1. - ease((len(sub(*q, [2.2, -9., -7.2])) - 1.) / 3.6) };
        if reach > 0. && q[1] < -3. {
            let by = q[0] * mouth_wide * reach * (1. - 0.45 * ease((q[0] - 2.9) / 2.2));
            p[0] += by;
            // Its corners go round the arch of the teeth, not out into the cheek.
            p[1] += 0.5 * by * ease((q[0] - 0.8) / 1.8);
            if let Of::Lip(r, k) = of {
                let upper = *k < 5;
                let t = 1. - ((*k as f32 - 5.).abs() / 5.);
                let round = (1. - t * t).max(0.);
                let line = -7.17;
                let grow = [0., 0., 0.35, 0.55, 0.48, 0.12][*r as usize] * lips;
                // A woman's lower lip is the fuller.
                let her = [0., 0., 0.6, 1., 0.9, 0.3][*r as usize] * soft * if upper { -0.02 } else { 0.05 };
                p[2] += (q[2] - line) * (grow * if upper { 0.85 } else { 1. } + her + [0., 0., 0.5, 1., 0.85, 0.2][*r as usize] * f("lip_upper") * if upper { 0.24 } else { -0.16 }) * round.sqrt();
                p[1] -= [0.04, 0.09, 0.24, 0.16, 0.08, 0.03][*r as usize] * lips * round;
                // Thin ones lie back in the face, with no shelf at their edge.
                p[1] += [0., 0.02, 0.10, 0.10, 0.02, 0.][*r as usize] * (-lips).max(0.) * round;
                // And hers lie back in the line from nose to chin: full, not pushed out.
                p[1] += [0.08, 0.10, 0.15, 0.12, 0.05, 0.][*r as usize] * soft * round.sqrt();
            }
        }
        // ---- the ear about its root
        if let Of::Ear(r, _) = of {
            // It grows back from its front edge, which stays on the cheek.
            let root = [6.95, -1.05, -1.2];
            let d = sub(*q, root);
            let w = [0.25, 0.7, 1., 1., 1., 1., 1., 1.][*r as usize];
            let mut t = mul(d, 1. + (ears - 1.) * w);
            // Out from the skull about the line of its root.
            let a = (0.24 * ear_out - 0.09) * w;
            let (s, c) = a.sin_cos();
            let from = (t[1] + 0.15).max(0.);
            t = [t[0] + from * s, t[1] + from * (c - 1.) - t[0].max(0.) * s * 0.3, t[2]];
            // Drawn out to a point, back and up.
            let u = ((t[2] - 0.8) / 2.6).max(0.) * w;
            let mid = d[1] - 1.35;
            t[2] += 3.6 * point * u.powi(2) * (1. - 0.12 * mid * mid).max(0.3);
            t[1] += (1.9 * u.powi(2) - 0.45 * mid * u.min(1.6)) * point;
            t[0] += 0.5 * u * point;
            p = add(add(root, moved(root)), t);
        }
        if q[0] == 0. { p[0] = 0. }
        p
    }).collect();
    // The rim of the ear's root lies in the head's own skin.
    for (p, (q, of)) in on.iter_mut().zip(b.on.iter().zip(&b.of)) {
        if let Of::Ear(r @ 0..=1, _) = of { *p = lerp(*p, add(*q, moved(*q)), [0.8, 0.45][*r as usize]) }
    }
    Head { on, eye }
}

/// How far the jaw turns when the mouth is wide open, and what it turns about on the usual head.
pub const JAW: f32 = 0.27;
pub const HINGE: V3 = [5.6, -0.6, -1.8];

/// How each point of a head's cage moves in one of the ready shapes, whole on the left side.
/// `name` is without its side.
pub fn feel(b: &Base, h: &Head, name: &str) -> Vec<V3> {
    let pull = |q: V3, at: V3, r: V3, by: V3| Pull { at, r, by }.on(q);
    // How little skin there is from the jaw's edge to the neck to give when it goes down, by how far out from the
    // middle: 0 on a person, 1 where a heavy jaw lies on the neck.
    let short: Vec<[f32; 2]> = if name != "jaw_open" { Vec::new() } else {
        (0..10).map(|n| {
            let (d, g) = (b.point(&format!("Jd{n}")), b.point(&format!("Jg{n}")));
            [b.on[d][0], 1. - ease((len(sub(h.on[d], h.on[g])) / len(sub(b.on[d], b.on[g])) - 0.15) / 0.6)]
        }).collect()
    };
    let short = |x: f32| {
        let k = short.iter().position(|s| s[0] > x).unwrap_or(short.len() - 1).max(1);
        let (a, b) = (short[k - 1], short[k]);
        a[1] + (b[1] - a[1]) * ((x - a[0]) / (b[0] - a[0])).clamp(0., 1.)
    };
    b.on.iter().zip(&b.of).zip(&h.on).map(|((q, of), p)| {
        let q = *q;
        let mut d = [0f32; 3];
        let sum = |all: &[V3]| all.iter().fold([0.; 3], |s, x| add(s, *x));
        // Which lip a point is of: -1 the upper, 1 the lower, less of it near the corner and away from the mouth.
        let lip = match of {
            Of::Lip(r, k) => { let t = (*k as f32 - 5.) / 5.; t.signum() * t.abs().sqrt() * [1., 1., 1., 1., 0.9, 0.7][*r as usize] }
            Of::Bag(_, k) => { let t = (*k as f32 - 5.) / 5.; t.signum() * t.abs().sqrt() }
            _ => 0.,
        };
        match name {
            "blink" | "squint" => {
                let Of::Lid(r, k) = of else {
                    if name == "squint" { return sum(&[pull(q, [3.6, -8.2, -2.0], [2.6, 3., 1.8], [0., -0.10, 0.24]), pull(q, [3.4, -9., 2.], [2.8, 2.4, 1.4], [0., 0., -0.14])]) }
                    return d;
                };
                let (r, k) = (*r as usize, *k as usize);
                // Turned about the ball's middle, so that a lid slides over the ball and not through it.
                let turn = |v: V3| (v[2]).atan2(-v[1]);
                let place = |r: &str, k: usize| sub(h.on[b.point(&format!("E{r}{k}"))], h.eye.at);
                if k == 0 || k == 8 { return d }
                let (up, low) = (if k < 8 { k } else { 16 - k }, if k < 8 { 16 - k } else { k });
                let gap = turn(place("b", up)) - turn(place("b", low));
                let (upper, lower) = if name == "blink" { (0.90, 0.09) } else { (0.30, 0.26) };
                let by = if k < 8 { -gap * upper * [1., 1., 1., 0.90, 0.50, 0.10, 0., 0.][r] } else { gap * lower * [1., 1., 1., 0.9, 0.6, 0.35, 0.12, 0.][r] };
                let v = sub(*p, h.eye.at);
                let (s, c) = by.sin_cos();
                let to = [v[0], v[1] * c + v[2] * s, v[2] * c - v[1] * s];
                d = sub(to, v);
                // The fold opens out over the closed lid.
                if name == "blink" && k < 8 && r == 4 { d[1] -= 0.05 * gap }
                if name == "squint" && k > 8 && r > 3 { d = add(d, [0., -0.07, 0.05]) }
                d
            }
            "jaw_open" => {
                // Down with the jaw: all of what is under the mouth and before the ear, less toward the cheek.
                let t = ((q[1] - HINGE[1]) / (-8.4 - HINGE[1])).clamp(0., 1.);
                let line = -2.6 + (-7.17 + 2.6) * t;
                // A cheek gives over all its height, the lips' own skin close to them.
                let soft = 4.6 - 2.3 * t + 2.2 * ease((q[0] - 2.4) / 1.8);
                let mut w = ease((line - q[2] + soft * 0.5) / soft);
                match of {
                    Of::Lip(r, _) => { let own = 0.5 + 0.5 * lip; w = own + (w - own) * [0., 0., 0., 0.05, 0.2, 0.45][*r as usize] }
                    Of::Bag(r, _) => w = 0.5 + 0.5 * lip * [1., 1., 0.9, 0.7][*r as usize],
                    Of::Neck(n) => w *= 1. - ease(*n / 0.92),
                    Of::Ear(..) => w = 0.,
                    _ => {}
                }
                w *= 1. - ease((q[1] - HINGE[1] + 1.6) / 3.2);
                // The floor of the mouth gives from the chin back to the throat, not all in the crease there: a short neck has that in a finger's breadth.
                w *= 1. - 0.45 * ease((q[1] + 7.8) / 3.2) * ease((-10.4 - q[2]) / 2.);
                w *= 1. - 0.65 * short(q[0].abs()) * ease((q[1] + 9.) / 3.) * ease((-8. - q[2]) / 2.);
                let hinge = add(HINGE, sub(h.eye.at, EYE));
                let v = sub(*p, hinge);
                let (s, c) = (JAW * w).sin_cos();
                let to = [v[0], v[1] * c - v[2] * s, v[2] * c + v[1] * s];
                d = sub(to, v);
                // The corners are drawn in and the cheeks with them.
                add(d, pull(q, [2.6, -8.5, -7.2], [2.4, 2.6, 2.6], [-0.28, 0.10, 0.]))
            }
            "smile" => {
                let w = if let Of::Bag(..) = of { 0.8 } else { 1. };
                mul(sum(&[
                    pull(q, [2.6, -8.6, -7.15], [2.5, 2.8, 2.2], [0.78, 0.55, 0.66]),
                    pull(q, [0.8, -9.8, -7.1], [2.2, 2.4, 1.8], [0.10, 0.22, 0.06]),
                    // The cheek is pushed up and out over the line from the nose to the mouth, which deepens.
                    pull(q, [4.0, -8.0, -4.0], [2.6, 2.8, 2.4], [0.18, -0.50, 0.62]),
                    pull(q, [2.65, -8.9, -5.2], [1.0, 1.6, 2.0], [0.10, 0.42, 0.12]),
                    pull(q, [1.9, -9.3, -4.0], [1.1, 1.4, 1.1], [0.17, 0., 0.07]),
                    pull(q, [3.4, -8.3, -1.1], [2.2, 1.8, 1.0], [0., -0.10, 0.22]),
                ]), w)
            }
            "frown" => sum(&[
                pull(q, [2.6, -8.6, -7.15], [2.2, 2.6, 1.9], [0.06, 0.14, -0.62]),
                pull(q, [0.9, -9.5, -8.6], [2.4, 2.2, 1.5], [0., -0.16, 0.20]),
                pull(q, [3.2, -8.2, -8.7], [1.2, 1.8, 1.4], [0.08, -0.14, -0.10]),
            ]),
            "pucker" => {
                let w = match of { Of::Bag(..) => 0.7, _ => 1. };
                let mut v = sum(&[
                    pull(q, [2.6, -8.6, -7.15], [2.6, 2.8, 2.4], [-1.05, -0.62, 0.]),
                    pull(q, [0.6, -10., -7.1], [2.6, 2.6, 2.2], [-0.10, -0.55, 0.]),
                ]);
                // The red rolls out.
                if let Of::Lip(r @ 1..=3, k) = of { let t = 1. - ((*k as f32 - 5.).abs() / 5.); v[2] -= 0.14 * lip.signum() * (1. - t * t) * [0., 0., 0.5, 1.][*r as usize] }
                mul(v, w)
            }
            "brow_up" => sum(&[pull(q, [2.6, -9.2, 2.2], [3.2, 2.8, 2.4], [0., 0.04, 0.60]), pull(q, [4.8, -7.8, 1.8], [2.4, 2.6, 2.0], [0., 0.03, 0.40]), pull(q, [2.5, -9., 4.8], [4.6, 3., 2.6], [0., 0., 0.20])]),
            "brow_down" => sum(&[pull(q, [1.6, -9.6, 1.9], [2.4, 2.4, 1.9], [-0.34, -0.20, -0.62]), pull(q, [3.4, -9., 1.9], [2.6, 2.4, 1.6], [-0.12, -0.08, -0.36]), pull(q, [0.75, -9.6, 2.2], [0.8, 1.6, 1.4], [-0.06, -0.18, -0.05])]),
            "sneer" => {
                let w = match of { Of::Lip(..) | Of::Bag(..) => 0.5 - 0.5 * lip, _ => 1. };
                mul(sum(&[
                    pull(q, [1.8, -9.4, -4.1], [1.7, 1.8, 1.8], [0.14, 0.06, 0.52]),
                    pull(q, [1.5, -9.7, -6.6], [1.9, 2., 1.5], [0.04, -0.02, 0.50]),
                    pull(q, [2.6, -8.9, -5.0], [1.1, 1.8, 1.8], [0.06, 0.30, 0.16]),
                    pull(q, [0.9, -9.7, -0.2], [1.1, 1.6, 1.6], [0., -0.08, 0.16]),
                ]), w)
            }
            _ => d,
        }
    }).collect()
}
