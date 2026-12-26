//! Bodies like a person's that are no man's painted green: an ogre, a troll, an orc. Sliders go as
//! far as a person does; from there on this presses the cage of the head (a small skull behind a
//! shelf of bone, a jaw wider than it, the lower lip out past the upper), hangs the head ahead of
//! the chest, makes the forearms long and heavy, and grows tusks from the lower gum, out between
//! the lips. Numbers of a head are the cage's centimetres.

use super::body::Bones;
use super::build::HumanRecipe;
use super::bust::{base, ease, Base, Head, Of};
use super::cast::Cast;
use super::skin::Skin;
use crate::rig::skeleton::Bone;
use relay_mesh::math::{add, cross, lerp, mul, sub, unit, V3};

/// How one of them differs from a person, past the sliders.
pub struct Brute {
    /// What is over the brow: how high, wide and deep it is beside a person's, and how far back its top leans.
    skull: [f32; 4],
    /// The shelf over the eyes: ahead and down.
    brow: [f32; 2],
    /// How far the shelf is drawn down over the nose and up at its ends: a face that means it.
    frown: f32,
    /// The jaw at its corners and at the chin: how much wider; and how much longer the face is under the eyes.
    jaw: [f32; 3],
    /// How far ahead the mouth is, and the lower jaw past that.
    bite: [f32; 2],
    /// How much wider the mouth is.
    mouth: f32,
    /// The nose: how much wider, how far ahead and down its tip is drawn, and how much its ridge is beaten flat.
    nose: [f32; 4],
    /// How far the two wings of the nose and its tip swell, round: a snout, not a wedge.
    bulb: f32,
    /// How large its eyes are beside a person's of so large a head.
    small: f32,
    /// The eyes: nearer to each other, and lower.
    eyes: [f32; 2],
    /// Tusks: long, thick, how far from the middle as a share of the mouth, and how far they lean out.
    tusk: [f32; 4],
    /// How long its forearms are beside a person's.
    forearm: f32,
    /// How thick: the upper arm and the forearm, the thigh and the calf, the neck.
    pub arm: [f32; 2],
    pub leg: [f32; 2],
    pub neck: f32,
    /// The hump of the back and the gut, metres on a body of 1.8 m.
    pub hump: f32,
    pub gut: f32,
    /// The slope of muscle from under its ears to its shoulders, that leaves no neck at the sides: how thick, metres on a body of 1.8 m.
    pub slope: f32,
}

/// How many degrees each stretch of the back leans ahead, from the hips to the skull, on one bent as far as it goes.
const LEAN: [f32; 8] = [-6., 4., 20., 40., 58., 72., 74., 56.];

/// The kinds of them.
pub fn of(kind: &str) -> Option<Brute> {
    Some(match kind {
        "ogre" => Brute {
            skull: [0.72, 0.82, 0.96, 1.7], brow: [0.68, 0.46], frown: 0.70, jaw: [0.46, 0.44, 0.22], bite: [0.9, 1.4], mouth: 0.46, nose: [0.50, 0.7, -1.1, 1.5], bulb: 1.0, eyes: [0.15, 0.1], small: 0.74,
            tusk: [3.3, 0.86, 0.62, 0.20], forearm: 1.12, arm: [1.72, 1.80], leg: [1.50, 1.56], neck: 1.28, hump: 0.062, gut: 0.150, slope: 0.034,
        },
        "troll" => Brute {
            skull: [0.76, 0.83, 0.98, 2.4], brow: [0.74, 0.40], frown: 0.55, jaw: [0.10, 0.20, 0.26], bite: [0.5, 0.9], mouth: 0.30, nose: [0.25, 2.3, 2.6, -0.8], bulb: 0.2, eyes: [0.15, 0.], small: 0.84,
            tusk: [2.4, 0.50, 0.70, 0.40], forearm: 1.30, arm: [1.04, 1.26], leg: [1.04, 1.18], neck: 0.98, hump: 0.078, gut: 0., slope: 0.,
        },
        "orc" => Brute {
            skull: [0.72, 0.87, 1.0, 2.3], brow: [0.72, 0.40], frown: 0.85, jaw: [0.36, 0.38, 0.09], bite: [0.65, 1.1], mouth: 0.34, nose: [0.55, 0.35, -0.1, 0.45], bulb: 0.80, eyes: [0.20, 0.05], small: 0.80,
            tusk: [2.9, 0.66, 0.62, 0.14], forearm: 1.16, arm: [1.28, 1.50], leg: [1.34, 1.42], neck: 1.62, hump: 0.024, gut: 0., slope: 0.056,
        },
        _ => return None,
    })
}

/// What such a kind's skin is, linear, and its eyes, where nobody says.
pub fn colours(kind: &str) -> Option<([f64; 3], [f64; 3])> {
    Some(match kind {
        "ogre" => ([0.235, 0.172, 0.118], [0.50, 0.27, 0.04]),
        "troll" => ([0.125, 0.140, 0.118], [0.60, 0.40, 0.05]),
        "orc" => ([0.088, 0.098, 0.056], [0.46, 0.15, 0.03]),
        _ => return None,
    })
}

/// What its hide has on it unasked: of what, where, how much.
pub fn hide(kind: &str) -> &'static [(&'static str, &'static str, f64)] {
    match kind {
        "ogre" => &[("blotches", "all", 0.12), ("pale", "belly", 0.25), ("warts", "back", 0.45), ("warts", "shoulders", 0.5), ("warts", "forearms", 0.35), ("moles", "all", 0.6), ("spots", "all", 0.5), ("cords", "neck", 0.8), ("sag", "belly", 0.5), ("sag", "elbows", 0.6), ("sag", "knees", 0.6), ("veins", "forearms", 0.7), ("veins", "hands", 0.7), ("veins", "scalp", 0.4), ("pale", "knuckles", 0.8), ("bruises", "all", 0.5), ("scar", "chest", 0.8), ("scar", "shoulders", 0.8)],
        "troll" => &[("bumps", "back", 0.6), ("bumps", "shoulders", 0.6), ("warts", "all", 0.55), ("pits", "back", 0.5), ("spots", "all", 0.8), ("blotches", "all", 0.2), ("cords", "neck", 0.9), ("sag", "belly", 0.7), ("sag", "elbows", 0.8), ("sag", "knees", 0.8), ("veins", "forearms", 0.9), ("veins", "hands", 0.8), ("pale", "knuckles", 0.7), ("bruises", "all", 0.4), ("scar", "back", 0.8)],
        "orc" => &[("bumps", "shoulders", 0.45), ("bumps", "back", 0.45), ("blotches", "all", 0.2), ("blotches", "joints", 0.7), ("spots", "all", 0.5), ("moles", "all", 0.4), ("warts", "back", 0.25), ("cords", "neck", 0.8), ("veins", "forearms", 0.9), ("veins", "hands", 0.7), ("veins", "scalp", 0.4), ("pale", "knuckles", 0.7), ("sag", "elbows", 0.5), ("sag", "knees", 0.5), ("scar", "cheeks", 0.9), ("scar", "chest", 1.0), ("scar", "shoulders", 0.9), ("scar", "forearms", 0.8)],
        _ => &[],
    }
}

/// A push about a place: whole in the middle of an egg, nothing at its rim.
fn about(p: V3, at: V3, r: V3) -> f32 {
    let d: f32 = (0..3).map(|k| ((p[k] - at[k]) / r[k]).powi(2)).sum();
    if d >= 1. { 0. } else { (1. - d) * (1. - d) }
}

fn mix(a: f32, b: f32, t: f32) -> f32 { a + (b - a) * t }

impl Brute {
    /// Where a place of a person's head goes.
    pub fn press(&self, p: V3) -> V3 {
        let mut q = p;
        let ahead = ease((2. - p[1]) / 8.);
        // ---- over the brow
        let [high, wide, deep, lean] = self.skull;
        let w = ease((p[2] - 0.2) / 4.5);
        q[2] = p[2] - (p[2] - 1.2).max(0.) * (1. - high) * w;
        q[0] *= mix(1., wide, w);
        if p[1] > -2. { q[1] = -2. + (p[1] + 2.) * mix(1., deep, w) }
        q[1] += lean * ((p[2] - 2.) / 9.).clamp(0., 1.).powf(1.2) * ahead;
        // The shelf is round: it swells from the forehead and turns under into the socket.
        let on = about(p, [2.6, -9.0, 2.9], [6.0, 4.6, 4.0]).max(about(p, [0., -9.4, 2.7], [3.4, 4.0, 3.6]) * 0.9);
        q[1] -= self.brow[0] * on;
        // And over it the bone is thick a good way up, so that it is a brow and no peak of a cap.
        q[1] -= 1.15 * self.brow[0] * about(p, [2.2, -7.8, 5.4], [6.5, 5.5, 5.2]);
        q[2] -= self.brow[1] * about(p, [2.4, -9.2, 2.0], [5.4, 4., 2.8]);
        q[0] += 0.35 * self.brow[0] * about(p, [6., -6.4, 1.8], [2.8, 4., 2.4]);
        q[2] += self.frown * (0.55 * about(p, [5.6, -7.6, 2.4], [3.0, 4., 2.6]) - 0.95 * about(p, [1.5, -9.6, 2.1], [2.2, 3.4, 2.2]));
        // Drawn together over the nose it stands in two folds.
        q[1] -= 0.36 * self.frown * about(p, [1.15, -10., 2.0], [1.1, 3., 1.8]);
        // The root of the nose comes out from under them, not from the back of a cleft.
        q[1] -= 0.55 * about(p, [0., -9.8, 0.4], [2.0, 3.2, 2.2]);
        // ---- the jaw, as wide at its corners as the skull and more; it is widest low
        let low = ease((-0.5 - p[2]) / 7.5);
        let chin = ease((-6.5 - p[2]) / 4.) * ahead;
        q[0] *= 1. + self.jaw[0] * low * ease((4.5 - p[1]) / 5.) + self.jaw[1] * chin * (1. - 0.5 * low);
        if p[2] < -1. { q[2] += (p[2] + 1.) * self.jaw[2] * ahead }
        // ---- the mouth ahead, the lower jaw past it
        let round = 1. - 0.55 * ease((p[0] - 3.) / 4.);
        q[1] -= self.bite[0] * ease((-3.6 - p[2]) / 3.) * ahead * round;
        q[1] -= self.bite[1] * ease((-7.0 - p[2]) / 1.8) * ahead * round;
        q[0] *= 1. + self.mouth * about(p, [2.6, -9.4, -7.0], [5.4, 5., 3.6]);
        // The red of the lower lip rolls out, and hangs a little.
        q[1] -= 0.22 * self.bite[1] * about(p, [0., -10., -8.1], [4.4, 2.4, 1.1]);
        // ---- the cheek: the bone's arch, the hollow under it, the muscle that shuts such a jaw, and the fold from the wing of the
        // nose round the corner of the mouth, with the flesh that hangs over it
        let k = self.jaw[0].max(0.2) / 0.36;
        q[0] += 0.95 * about(p, [5.8, -5.4, -1.5], [2.8, 4.6, 2.2]) + 0.60 * k * about(p, [6.4, -2.6, -6.2], [2.8, 3.4, 3.6]);
        q[0] -= 0.75 * about(p, [5.6, -5.8, -4.7], [2.4, 2.8, 2.2]);
        q[1] -= 0.85 * about(p, [4.3, -8.0, -1.8], [2.3, 3.4, 1.9]) + 0.62 * k * about(p, [5.0, -7.4, -6.2], [1.9, 3.4, 2.8]);
        q[1] += 0.50 * about(p, [2.9, -9.4, -4.9], [1.15, 3.2, 1.9]) + 0.42 * about(p, [4.1, -8.6, -8.2], [1.2, 3.2, 1.7]);
        // Under the lower lip it is drawn in, over a chin that is a knob of its own.
        q[1] += 0.55 * about(p, [0., -9.6, -9.0], [3.4, 3., 0.95]);
        q[1] -= 0.50 * about(p, [0.9, -9.6, -10.6], [2.0, 3., 1.5]);
        // The nape goes on into the hump: it does not tuck in under the skull as if the head were set on.
        q[1] += 0.7 * about(p, [0., 7.5, -5.5], [6.0, 5.0, 5.0]);
        q[0] += 0.8 * about(p, [4.6, 4.5, -6.0], [3.4, 5.0, 4.4]);
        // ---- the nose
        let [broad, out, down, flat] = [self.nose[0], self.nose[1], self.nose[2], self.nose[3]];
        let bulb = self.bulb;
        let wings = about(p, [1.0, -10.4, -3.9], [2.9, 3.4, 2.6]);
        q[0] += p[0].min(2.2) * broad * wings.sqrt();
        let tip = about(p, [0., -11.6, -4.0], [2.6, 3.4, 3.4]);
        q[1] -= out * tip;
        q[2] -= down * tip;
        q[1] += flat * about(p, [0., -10.4, -1.2], [1.9, 3.2, 3.4]);
        q[1] -= bulb * (about(p, [1.7, -10.0, -3.9], [1.5, 2.8, 1.7]) + 0.6 * about(p, [0., -11.6, -3.6], [1.3, 2.6, 1.6]));
        // The bone ends half way down and the gristle begins: a step in the ridge, wider there than over it.
        q[1] -= 0.55 * bulb * about(p, [0., -10.8, -0.9], [1.5, 2.8, 1.2]);
        q[0] += p[0].min(1.4) * 0.45 * bulb * about(p, [0.8, -10.2, -0.9], [2.0, 3., 1.5]);
        // The wing curls round its hole, with a groove behind it.
        q[0] += 0.40 * bulb * about(p, [2.0, -9.8, -4.2], [1.4, 2.0, 1.2]);
        q[2] -= 0.30 * bulb * about(p, [0., -11.4, -4.3], [1.2, 2.4, 1.3]);
        // Between nose and cheek the skin runs on: no step where one ends.
        q[1] -= 0.45 * bulb * about(p, [2.9, -8.6, -3.2], [2.2, 3.4, 3.2]);
        q
    }

    /// The cage of a person's head made this one's.
    pub fn onto(&self, b: &Base, h: &mut Head) {
        let was = h.eye.at;
        let mut to = self.press(was);
        // The shelf stands out over the eye, which stays where it is.
        to[1] = was[1] + 0.25;
        to[0] -= self.eyes[0];
        to[2] -= self.eyes[1];
        let root = b.on.iter().zip(&b.of).filter(|(_, o)| matches!(o, Of::Ear(0, _))).fold(([0f32; 3], 0f32), |a, (p, _)| (add(a.0, *p), a.1 + 1.));
        let root = mul(root.0, 1. / root.1.max(1.));
        let ear = sub(self.press(root), root);
        // Lips part round a tusk.
        let x = self.tusk[2] * h.on[b.point("Lb5")][0];
        for (p, of) in h.on.iter_mut().zip(&b.of) {
            let mut q = self.press(*p);
            let e = sub(*p, was);
            let near = if p[1] < -4. { 1. - ease(((e[0] * e[0] + e[2] * e[2]).sqrt() / h.eye.size - 1.5) / 2.0) } else { 0. };
            q = lerp(q, add(to, mul(e, self.small)), near);
            match of {
                Of::Ear(r, _) => q = lerp(q, add(*p, ear), [0.4, 0.85, 1., 1., 1., 1., 1., 1.][*r as usize]),
                Of::Lip(r, k) if *k != 5 => {
                    let w = (1. - ((p[0] - x) / 1.5).powi(2)).max(0.).powi(2) * [0.8, 1., 0.9, 0.7, 0.45, 0.2][*r as usize];
                    let gap = self.tusk[1] * w;
                    if *k < 5 { q[2] += 0.75 * gap; q[1] += 0.35 * gap } else {
                        q[2] -= 0.80 * gap;
                        q[1] -= 0.70 * gap;
                        // The lip stands in a roll about what has pushed it aside.
                        let wide = (1. - ((p[0] - x) / 2.6).powi(2)).max(0.) * [0., 0.10, 0.45, 0.80, 0.70, 0.30][*r as usize];
                        q[1] -= 0.55 * self.tusk[1] * wide;
                    }
                }
                // The neck is the body's.
                Of::Neck(t) => q = lerp(q, *p, ease(*t / 0.85)),
                _ => {}
            }
            if p[0] == 0. { q[0] = 0. }
            *p = q;
        }
        // Its ear grows out of the side of the head: whole with it before and under the hole, and on a broad stalk behind.
        let ring = |r: char, k: usize| b.point(&format!("{r}{k}"));
        for k in 0..16 {
            let (at, rim) = (h.on[ring('A', k)], h.on[ring('H', k)]);
            let d = sub(b.on[ring('H', k)], root);
            let held = ease((0.9 - d[1]) / 1.8) * ease((1.6 - d[2]) / 1.6);
            for (r, w) in [('B', 0.85), ('H', 0.72), ('T', 0.50), ('U', 0.24)] { let v = ring(r, k); h.on[v] = lerp(h.on[v], at, w * held) }
            let stalk = ring('B', k);
            h.on[stalk] = lerp(h.on[stalk], lerp(at, rim, 0.30), 0.35 * (1. - held));
        }
        h.eye.at = to;
        h.eye.size *= self.small;
    }

    /// The same of a head made from the scans: each point goes as far as its place on the usual head does.
    pub fn onto_scan(&self, b: &Base, h: &mut Head) {
        let (was, before) = (h.eye.at, h.on.clone());
        let go = |p: V3| sub(self.press(p), p);
        let mut to = add(was, go(super::bust::EYE));
        to[1] = was[1] + 0.25;
        to[0] -= self.eyes[0];
        to[2] -= self.eyes[1];
        let ear = go([7.0, 0.6, -2.4]);
        let wide = b.chains.as_ref().and_then(|c| c.line[1].last()).map_or(2.6, |v| h.on[*v as usize][0]);
        let x = self.tusk[2] * wide;
        for (i, (p, of)) in h.on.iter_mut().zip(&b.of).enumerate() {
            let mut q = add(*p, go(b.still[i]));
            let e = sub(*p, was);
            let near = if p[1] < -4. { 1. - ease(((e[0] * e[0] + e[2] * e[2]).sqrt() / h.eye.size - 1.5) / 2.0) } else { 0. };
            q = lerp(q, add(to, mul(e, self.small)), near);
            // An ear is no larger for a broader skull: it goes with its root.
            q = lerp(q, add(*p, ear), ease(b.over[i][2] / 0.6));
            let (r, up) = super::scan::over_lips(i);
            if r < 3. && !matches!(of, Of::Neck(_)) {
                let much = |v: [f32; 4]| { let k = (r as usize).min(2); mix(v[k], v[k + 1], r - k as f32) };
                let gap = self.tusk[1] * (1. - ((p[0] - x) / 1.5).powi(2)).max(0.).powi(2) * much([1., 0.7, 0.4, 0.]);
                if up { q[2] += 0.75 * gap; q[1] += 0.35 * gap } else {
                    q[2] -= 0.80 * gap;
                    q[1] -= 0.70 * gap + 0.55 * self.tusk[1] * (1. - ((p[0] - x) / 2.6).powi(2)).max(0.) * much([0.1, 0.8, 0.5, 0.]);
                }
            }
            if let Of::Neck(t) = of { q = lerp(q, *p, ease(*t / 0.5)) }
            if p[0] == 0. { q[0] = 0. }
            *p = q;
        }
        super::scan::soften(&before, &mut h.on, 6);
        h.eye.at = to;
        h.eye.size *= self.small;
    }

    /// The top of its skull over the middle of its head.
    fn top(&self) -> f32 { self.press([0., 0.5, 11.4])[2] }
}

/// The cage of a head as its kind has it.
pub fn pressed(h: &HumanRecipe, head: Head) -> Head {
    let mut head = head;
    if let Some(b) = of(&h.kind) { if super::scan::scanned(h) { b.onto_scan(super::scan::base_of(h), &mut head) } else { b.onto(base(), &mut head) } }
    head
}

/// The length of a head's centimetre on such a body, whose head is not as high as the template has it.
pub fn cm(h: &HumanRecipe, b: &Bones) -> Option<f32> {
    of(&h.kind)?;
    let y = h.young();
    Some(b.at("pelvis")[2] / (0.96 * h.legs as f32 * (1. - 0.16 * y)) * 0.235 * h.head as f32 * (1. + 0.42 * y) / 23.2)
}

/// Its bones, from a person's: the head hung ahead, the forearms long, and all of it as tall as was asked for.
pub fn bones(h: &HumanRecipe, b: &mut [Bone]) {
    let Some(x) = of(&h.kind) else { return };
    let at = |b: &[Bone], n: &str| b.iter().find(|j| j.0 == n).map_or([0.; 3], |j| j.2);
    // Each stretch of the back leans so much further ahead than the one under it, and is as long as it was.
    let k = h.hunch as f32;
    let line = ["pelvis", "spine_01", "spine_02", "spine_03", "spine_04", "spine_05", "neck_01", "neck_02", "head"];
    let was = line.map(|n| at(b, n));
    let mut now = was;
    let lean = [LEAN[0], LEAN[1], LEAN[2], LEAN[3], LEAN[4], LEAN[5], 60., 40.];
    for (i, lean) in lean.iter().enumerate() {
        let d = sub(was[i + 1], was[i]);
        let (sn, cs) = (lean.to_radians() * k).sin_cos();
        now[i + 1] = add(now[i], [0., d[1] * cs - d[2] * sn, d[2] * cs + d[1] * sn]);
    }
    // The hips go back under it, and the weight stays over the feet.
    let back = 0.30 * (now[6][1] - was[6][1]);
    for (n, p) in line.iter().zip(&mut now) { p[1] -= back; if let Some(j) = b.iter_mut().find(|j| j.0 == *n) { j.2 = *p } }
    let of_arm = |n: &str| ["clavicle", "upperarm", "lowerarm", "hand", "thumb", "index", "middle", "ring", "pinky"].iter().any(|a| n.starts_with(a));
    // The arms go with the top of the ribs, and roll ahead round them.
    let by = sub(lerp(now[5], now[6], 0.35), lerp(was[5], was[6], 0.35));
    for j in b.iter_mut() {
        if of_arm(&j.0) { j.2 = add(j.2, [0., by[1] - 0.012 * k * (was[6][2] - was[0][2]) / 0.5, by[2]]) }
        if j.0.starts_with("thigh_") { j.2[1] -= back }
        if j.0.starts_with("calf_") { j.2[1] -= 0.25 * back }
    }
    for side in ["l", "r"] {
        let (e, w) = (at(b, &format!("lowerarm_{side}")), at(b, &format!("hand_{side}")));
        let by = mul(sub(w, e), x.forearm - 1.);
        for j in b.iter_mut().filter(|j| j.0.ends_with(&format!("_{side}")) && ["hand", "thumb", "index", "middle", "ring", "pinky"].iter().any(|n| j.0.starts_with(n))) { j.2 = add(j.2, by) }
    }
    let Some(cm) = cm(h, &Bones(b)) else { return };
    let tall = at(b, "head")[2] + (11.7 + x.top()) * cm;
    let k = h.height as f32 / tall;
    b.iter_mut().for_each(|j| j.2 = mul(j.2, k));
}

/// The plane its head and its body part at: how steeply it rises to the back, and how high it is at `y`. It goes from
/// under the chin to under the back of the skull, for between them there is hardly a neck.
pub fn plane(h: &HumanRecipe, b: &Bones, y: f32) -> Option<[f32; 2]> {
    let x = of(&h.kind)?;
    let (at, cm) = super::cast::place(h, b);
    let chin = x.press([0., -7.5, -11.7]);
    let (front, back) = ([-4.5, chin[2] - 1.2], [8., -6.]);
    let lean = (back[1] - front[1]) / (back[0] - front[0]);
    Some([lean, at[2] + front[1] * cm + lean * (y - at[1] - front[0] * cm)])
}

/// The gum it stands in, swollen round it, and the lip it has pushed aside.
pub fn socket(h: &HumanRecipe, c: &Cast, cm: f32) -> Option<Skin> {
    let t = tusk(h, c, cm)?;
    // About the tusk's own first rings, wider: from under the lip's edge, over a swollen roll, to a rim that lies close round it.
    let (own, m) = (10usize, 20usize);
    let oval = |i: usize| -> [V3; 3] {
        let ring = &t.at[i * own..(i + 1) * own];
        let mid = mul(ring.iter().fold([0.; 3], |a, p| add(a, *p)), 1. / own as f32);
        let (sn, cs) = (2. / own as f32 * std::f32::consts::TAU).sin_cos();
        let u = sub(ring[0], mid);
        [mid, u, mul(sub(sub(ring[2], mid), mul(u, cs)), 1. / sn)]
    };
    let r = of(&h.kind)?.tusk[1] * cm;
    let rows: [(f32, f32); 8] = [(4., 0.05), (5.4, 0.22), (6.3, 0.33), (6.9, 0.36), (7.4, 0.31), (7.75, 0.21), (7.95, 0.09), (7.9, -0.08)];
    let mut s = Skin::default();
    for (n, (i, out)) in rows.iter().enumerate() {
        let (k, f) = (*i as usize, i.fract());
        let (a, b) = (oval(k), oval(k + 1));
        let [o, u, v] = [0, 1, 2].map(|x| lerp(a[x], b[x], f));
        for j in 0..m {
            // No swelling is even all round.
            let a = j as f32 / m as f32 * std::f32::consts::TAU;
            let p = add(mul(u, a.cos()), mul(v, a.sin()));
            s.at.push(add(o, add(p, mul(unit(p), r * out * (1. + 0.20 * (2. * a + n as f32 * 0.3).sin() + 0.13 * (5. * a + 1.).sin())))));
        }
    }
    for n in 0..rows.len() - 1 { for j in 0..m {
        let k = (j + 1) % m;
        let [a, b, c, d] = [n * m + j, n * m + k, (n + 1) * m + k, (n + 1) * m + j].map(|x| x as u32);
        // Wound as the tusk is.
        let same = t.tris[0][1] == 1;
        if same { s.tris.extend([[a, b, c], [a, c, d]]) } else { s.tris.extend([[a, c, b], [a, d, c]]) }
    } }
    Some(s)
}

/// The left tusk: out of the gum behind the lower lip, between the lips, and up before the upper one.
pub fn tusk(h: &HumanRecipe, c: &Cast, cm: f32) -> Option<Skin> {
    let x = of(&h.kind)?.tusk;
    if x[0] <= 0. { return None }
    let b = base();
    let row = |r: &str, k: &mut dyn Iterator<Item = usize>| -> Vec<V3> { b.nets.chain(&k.map(|k| b.point(&format!("{r}{k}")) as u32).collect::<Vec<_>>()).iter().map(|v| c.at[*v as usize]).collect() };
    let line = super::scan::base_of(h).chains.as_ref();
    let along = |v: &[u32]| -> Vec<V3> { super::scan::base_of(h).nets.chain(v).iter().map(|v| c.at[*v as usize]).collect() };
    let bite = line.map_or_else(|| row("Lb", &mut (5..11)), |l| along(&l.line[1]));
    let far = bite.iter().map(|p| p[0]).fold(0., f32::max) * x[2];
    let by = |l: &[V3]| *l.iter().min_by(|a, b| (a[0] - far).abs().total_cmp(&(b[0] - far).abs())).unwrap_or(&[0.; 3]);
    // Where the lips bite there, and the front of the upper one.
    let (at, up) = (by(&bite), by(&line.map_or_else(|| row("Ld", &mut (0..6)), |l| along(&l.red[0]))));
    let r = x[1] * cm;
    let front = up[1].min(at[1]);
    let line = [
        [at[0] * 0.90, at[1] + 1.25 * cm, at[2] - 1.35 * cm],
        [at[0] * 0.95, at[1] + 0.45 * cm, at[2] - 0.55 * cm],
        [at[0], lerp(at, [0., front, 0.], 0.7)[1] - 0.20 * r, at[2] + 0.12 * cm],
        [at[0] + 0.45 * x[3] * x[0] * cm, front - 0.95 * r, at[2] + 0.45 * x[0] * cm],
        [at[0] + 0.80 * x[3] * x[0] * cm, front - 0.70 * r, at[2] + x[0] * cm],
    ];
    // A curve through them, rings round it, drawn to a point that is a little worn.
    let on = |t: f32| -> V3 {
        let u = t.clamp(0., 1.) * (line.len() - 1) as f32;
        let k = (u as usize).min(line.len() - 2);
        let p = |i: isize| line[(k as isize + i).clamp(0, line.len() as isize - 1) as usize];
        let t = u - k as f32;
        std::array::from_fn(|a| { let (p0, p1, p2, p3) = (p(-1)[a], p(0)[a], p(1)[a], p(2)[a]); 0.5 * (2. * p1 + (p2 - p0) * t + (2. * p0 - 5. * p1 + 4. * p2 - p3) * t * t + (3. * p1 - p0 - 3. * p2 + p3) * t * t * t) })
    };
    let (n, m) = (14u32, 10u32);
    let mut s = Skin::default();
    for i in 0..n {
        let t = i as f32 / n as f32;
        let (p, way) = (on(t), unit(sub(on(t + 0.02), on(t - 0.02))));
        let side = unit(cross(way, [0., 1., 0.05]));
        let out = cross(side, way);
        let r = r * if t < 0.5 { mix(0.92, 1., t * 2.) } else { (1. - ((t - 0.5) / 0.5).powf(1.7)).max(0.).powf(0.75) * 0.93 + 0.07 };
        for j in 0..m {
            let (a, b) = (j as f32 / m as f32 * std::f32::consts::TAU).sin_cos();
            s.at.push(add(p, add(mul(side, r * b), mul(out, r * 0.92 * a))));
        }
    }
    let end = s.at.len() as u32;
    s.at.push(on(1.));
    s.at.push(add(on(0.), mul(sub(on(0.), on(0.04)), 0.5)));
    for j in 0..m {
        let k = (j + 1) % m;
        for i in 0..n - 1 {
            let (a, b, c, d) = (i * m + j, i * m + k, (i + 1) * m + k, (i + 1) * m + j);
            s.tris.extend([[a, b, c], [a, c, d]]);
        }
        s.tris.push([(n - 1) * m + j, (n - 1) * m + k, end]);
        s.tris.push([k, j, end + 1]);
    }
    // Faces out, whichever way it was wound.
    let vol: f32 = s.tris.iter().map(|t| { let [a, b, c] = t.map(|v| sub(s.at[v as usize], line[2])); relay_mesh::math::dot(a, cross(b, c)) }).sum();
    if vol < 0. { s.tris.iter_mut().for_each(|t| t.swap(1, 2)) }
    Some(s)
}

#[cfg(test)]
mod tests {
    use super::*;

    /// A place on the middle stays there, and what is left of another stays left of it: pressed, no cage folds over.
    #[test]
    fn a_pressed_head_does_not_fold() {
        for kind in ["ogre", "troll", "orc"] {
            let x = of(kind).unwrap();
            for y in -11..9 {
                for z in -12..11 {
                    let row: Vec<V3> = (0..8).map(|i| x.press([i as f32, y as f32, z as f32])).collect();
                    assert_eq!(row[0][0], 0.);
                    assert!(row.windows(2).all(|w| w[1][0] > w[0][0] + 0.2), "{kind} {y} {z}: {row:?}");
                }
                let up: Vec<V3> = (-24..23).map(|i| x.press([1.5, y as f32, i as f32 * 0.5])).collect();
                assert!(up.windows(2).all(|w| w[1][2] > w[0][2] + 0.05), "{kind} {y}: {up:?}");
            }
        }
    }
}
