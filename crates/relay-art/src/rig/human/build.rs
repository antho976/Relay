//! What a body is told to be: its kind, its build, its age and its face, each a number whose
//! usual is what a person of that kind has, and the bones that follow from them.

use crate::rig::skeleton::{template, Bone, Build};
use relay_mesh::math::{sub, V3};
use serde::Serialize;

/// Every slider of a face: 0 is the kind's usual, -1 and 1 as far as it stays believable.
pub const FACE: [&str; 29] = [
    "skull", "forehead", "brow", "eye_size", "eye_open", "eye_wide", "eye_tilt", "eye_deep", "lids", "nose_long", "nose_wide", "nose_bridge", "nose_tip", "cheekbones", "cheeks", "mouth_wide", "lips", "mouth_out",
    "jaw_wide", "jaw_long", "chin", "ears", "ears_out", "ears_point", "eye_fold", "nose_bend", "uneven",
    "face_wide", "profile",
];

pub const KINDS: [&str; 10] = ["human", "child", "elf", "dwarf", "goblin", "orc", "ogre", "troll", "giant", "toon"];

/// The rest of its sliders, with what each may be.
pub const BODY: [(&str, f64, f64); 12] = [
    ("masc", 0., 1.), ("muscle", 0., 1.), ("weight", 0., 2.), ("age", 5., 95.), ("legs", 0.4, 1.8), ("arms", 0.5, 1.8), ("shoulders", 0.6, 2.), ("hips", 0.6, 2.), ("head", 0.5, 2.5), ("neck", 0.3, 2.), ("hands", 0.5, 2.), ("hunch", 0., 1.),
];

#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct HumanRecipe {
    pub kind: String,
    pub height: f64,
    /// 0 is a woman's usual frame, 1 a man's, a half between.
    pub masc: f64,
    pub muscle: f64,
    pub weight: f64,
    /// In years.
    pub age: f64,
    pub legs: f64,
    pub arms: f64,
    pub shoulders: f64,
    pub hips: f64,
    pub head: f64,
    pub neck: f64,
    pub hands: f64,
    pub feet: f64,
    /// How far its back is bent: 0 upright, 1 with its head before its chest.
    #[serde(skip_serializing_if = "straight")]
    pub hunch: f64,
    pub tris: u32,
    pub face: Vec<f64>,
    /// Lashes and eyebrows as hair, not only paint.
    pub brows: bool,
    /// Another person of the same kind for each number.
    pub seed: u32,
    /// Those of `groom()` grow in place of its brows, and of its lashes.
    #[serde(skip_serializing_if = "std::ops::Not::not")]
    pub bare_brow: bool,
    #[serde(skip_serializing_if = "std::ops::Not::not")]
    pub bare_lid: bool,
    pub hair: Option<Hair>,
    /// Face shapes ready made, by name.
    pub shapes: Vec<String>,
    /// Flesh laid on past its weight (`fat()`).
    #[serde(skip_serializing_if = "Vec::is_empty")]
    pub fat: Vec<super::fat::Fat>,
    /// Parts it is made without: head, arms, trunk (which takes both along).
    #[serde(skip_serializing_if = "Vec::is_empty")]
    pub without: Vec<String>,
}

/// What a body can be made without.
pub const PARTS: [&str; 3] = ["head", "arms", "trunk"];

#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Hair {
    pub style: String,
    pub mat: String,
    /// As its call said it, linear: what paints the body has it from here.
    pub color: Option<[f64; 3]>,
    /// Shares of the style's usual.
    pub long: f64,
    pub thick: f64,
    pub seed: u32,
    pub beard: f64,
    pub tris: u32,
}

fn straight(x: &f64) -> bool { *x == 0. }

impl HumanRecipe {
    /// A kind's usual body.
    pub fn of(kind: &str) -> Option<HumanRecipe> {
        let mut h = HumanRecipe { kind: kind.into(), height: 1.75, masc: 0.5, muscle: 0.5, weight: 0.5, age: 30., legs: 1., arms: 1., shoulders: 1., hips: 1., head: 1., neck: 1., hands: 1., feet: 1., hunch: 0., tris: 40_000, face: vec![0.; FACE.len()], brows: true, seed: 0, bare_brow: false, bare_lid: false, hair: None, shapes: Vec::new(), fat: Vec::new(), without: Vec::new() };
        let mut face = |v: &[(&str, f64)]| v.iter().for_each(|(n, x)| if let Some(i) = FACE.iter().position(|f| f == n) { h.face[i] = *x });
        match kind {
            "human" => {}
            "child" => (h.age, h.height) = (8., 1.28),
            "elf" => {
                face(&[("ears_point", 0.75), ("ears", 0.35), ("eye_tilt", 0.6), ("eye_size", 0.3), ("cheekbones", 0.7), ("jaw_wide", -0.5), ("chin", -0.2), ("nose_wide", -0.4), ("cheeks", -0.5)]);
                (h.height, h.weight, h.muscle, h.neck, h.legs, h.masc) = (1.86, 0.3, 0.45, 1.05, 1.05, 0.4);
            }
            "dwarf" => {
                face(&[("nose_wide", 0.8), ("nose_long", 0.3), ("brow", 0.7), ("jaw_wide", 0.8), ("cheeks", 0.4), ("ears", 0.2), ("cheekbones", 0.3)]);
                (h.height, h.weight, h.muscle, h.neck, h.legs, h.masc, h.head, h.shoulders, h.hips, h.hands, h.feet, h.arms) = (1.32, 0.72, 0.8, 0.6, 0.72, 0.85, 1.28, 1.3, 1.25, 1.3, 1.3, 0.95);
            }
            "goblin" => {
                face(&[("ears_point", 1.), ("ears", 1.), ("ears_out", 1.), ("nose_long", 1.), ("nose_bridge", 0.7), ("nose_tip", -0.7), ("nose_wide", 0.2), ("eye_size", 0.8), ("eye_open", 0.3), ("brow", 0.8), ("jaw_wide", -0.4), ("chin", 0.7), ("mouth_wide", 1.), ("lips", -0.6), ("cheekbones", 0.7), ("cheeks", -0.8), ("forehead", -0.6), ("skull", -0.2)]);
                (h.height, h.weight, h.muscle, h.neck, h.legs, h.masc, h.head, h.shoulders, h.hips, h.hands, h.feet, h.arms, h.age) = (1.15, 0.42, 0.5, 0.6, 0.82, 0.7, 1.5, 1.02, 0.95, 1.45, 1.4, 1.22, 45.);
            }
            "giant" => {
                face(&[("brow", 1.), ("eye_size", -0.5), ("eye_deep", 0.7), ("jaw_wide", 1.), ("jaw_long", 0.3), ("chin", 0.7), ("nose_wide", 0.9), ("nose_tip", -0.2), ("mouth_wide", 0.5), ("lips", -0.2), ("forehead", -0.8), ("skull", -0.4), ("ears", -0.2), ("cheekbones", 0.6)]);
                (h.height, h.weight, h.muscle, h.neck, h.legs, h.masc, h.head, h.shoulders, h.hips, h.hands, h.feet, h.arms) = (3.4, 0.72, 0.9, 0.6, 0.88, 1., 1.0, 1.34, 1.3, 1.25, 1.2, 1.12);
            }
            // These three are pressed further by `brute.rs`. Each is known by its black outline alone: the orc upright, broad and
            // hard, the ogre wide, with a belly and a small head, the troll long, thin and stooped, its hands at its knees.
            "orc" => {
                face(&[("brow", 1.), ("eye_size", -0.6), ("eye_deep", 0.8), ("eye_open", -0.2), ("eye_tilt", 0.5), ("jaw_wide", 1.), ("chin", 0.8), ("nose_wide", 1.), ("nose_long", -0.5), ("nose_bridge", -1.), ("nose_tip", 0.6), ("mouth_wide", 0.9), ("lips", 0.2), ("forehead", -1.), ("ears", 0.3), ("ears_out", 0.5), ("ears_point", 0.9), ("cheekbones", 1.), ("cheeks", -0.1)]);
                (h.height, h.weight, h.muscle, h.neck, h.legs, h.masc, h.head, h.shoulders, h.hips, h.hands, h.feet, h.arms, h.age, h.hunch) = (1.98, 0.42, 1., 0.62, 0.92, 1., 1.02, 1.56, 1.12, 1.42, 1.30, 1.06, 38., 0.24);
            }
            "ogre" => {
                face(&[("brow", 0.9), ("eye_size", -0.7), ("eye_deep", 0.8), ("eye_open", -0.2), ("lids", 0.3), ("eye_tilt", 0.5), ("jaw_wide", 1.), ("chin", 0.3), ("nose_wide", 1.), ("nose_long", -0.3), ("nose_bridge", -1.), ("nose_tip", 0.5), ("mouth_wide", 1.), ("lips", 0.3), ("forehead", -1.), ("ears", -0.5), ("ears_out", 0.4), ("cheekbones", 0.3), ("cheeks", 0.6)]);
                (h.height, h.weight, h.muscle, h.neck, h.legs, h.masc, h.head, h.shoulders, h.hips, h.hands, h.feet, h.arms, h.age, h.hunch) = (2.7, 1.1, 0.85, 0.62, 0.78, 1., 1.10, 1.56, 1.24, 1.55, 1.50, 1.30, 48., 0.66);
            }
            "troll" => {
                face(&[("brow", 1.), ("eye_size", -0.4), ("eye_deep", 1.), ("jaw_wide", 0.2), ("jaw_long", 0.8), ("chin", 1.), ("nose_wide", 0.5), ("nose_long", 1.), ("nose_bridge", 1.), ("nose_tip", -1.), ("mouth_wide", 1.), ("lips", -0.5), ("forehead", -1.), ("ears", 1.), ("ears_out", 0.8), ("ears_point", 1.), ("cheekbones", 1.), ("cheeks", -1.)]);
                (h.height, h.weight, h.muscle, h.neck, h.legs, h.masc, h.head, h.shoulders, h.hips, h.hands, h.feet, h.arms, h.age, h.hunch) = (3.0, 0.12, 0.75, 1.12, 0.98, 1., 0.95, 1.10, 0.94, 1.52, 1.36, 1.42, 58., 0.78);
            }
            // Large head and eyes, small nose: a stylised game's friendly people.
            "toon" => {
                face(&[("eye_size", 1.), ("eye_open", 0.6), ("nose_long", -0.6), ("nose_wide", -0.3), ("nose_bridge", -0.6), ("nose_tip", 0.6), ("jaw_wide", -0.3), ("jaw_long", -0.4), ("cheeks", 0.4), ("brow", -0.6), ("skull", 0.4), ("eye_deep", -0.5)]);
                (h.height, h.head, h.hands, h.feet, h.neck, h.masc) = (1.6, 1.42, 1.2, 1.2, 0.8, 0.45);
            }
            _ => return None,
        }
        // Hair hides none of the brow they are known by.
        if super::brute::of(kind).is_some() { h.brows = false }
        Some(h)
    }

    /// Whether it has its head, or its arms.
    pub fn has(&self, part: &str) -> bool {
        !self.without.iter().any(|w| w == part || w == "trunk")
    }

    /// Whether a bone is one of those it is made with; a body with no trunk keeps the lower back, for what stands on its legs.
    pub fn keeps(&self, bone: &str) -> bool {
        let stem = bone.trim_end_matches("_l").trim_end_matches("_r");
        let arm = ["clavicle", "upperarm", "lowerarm", "hand", "thumb", "index", "middle", "ring", "pinky"].iter().any(|b| stem.starts_with(b));
        let head = stem.starts_with("neck") || stem.starts_with("head");
        !(arm && !self.has("arms") || head && !self.has("head") || (stem == "spine_04" || stem == "spine_05") && self.without.iter().any(|w| w == "trunk"))
    }

    pub fn face(&self, n: &str) -> f32 {
        FACE.iter().position(|f| *f == n).map_or(0., |i| self.face[i] as f32)
    }

    /// A number of its own: its seed, or for one that was given none what its height and frame say, so that two people
    /// nobody told apart are two people. The usual one of all, neither tall nor short nor of either frame, has 0.
    pub fn own(&self) -> u32 {
        if self.seed > 0 { return self.seed }
        let (tall, masc) = ((self.height * 100.).round() as i32, (self.masc * 20.).round() as i32);
        if (tall, masc) == (175, 10) { 0 } else { crate::tex::noise::hash(tall, masc, 41, 0) % 100_000 + 1 }
    }

    /// What a face was born with where no `seed` says it: every bone a little off the usual, on top of what was asked for.
    pub fn born(&self, n: &str) -> f32 {
        if self.seed > 0 || self.kind != "human" || self.own() == 0 { return 0. }
        let much = match n {
            "ears_point" | "eye_fold" | "nose_bend" | "uneven" => return 0.,
            "eye_size" | "eye_open" | "skull" | "mouth_out" | "lips" => 0.35,
            "face_wide" | "jaw_wide" | "nose_long" | "nose_bridge" | "jaw_long" | "chin" | "profile" => 0.85,
            _ => 0.60,
        };
        let k = FACE.iter().position(|f| *f == n).unwrap_or(0) as i32;
        let die = |i: i32| crate::tex::noise::unit(crate::tex::noise::hash(k, i, 43, self.own())) * 2. - 1.;
        (die(0) + die(1)) / 2. * much
    }

    /// 1 for a small child, 0 once grown.
    pub fn young(&self) -> f32 {
        ((18. - self.age) / 13.).clamp(0., 1.) as f32
    }

    /// 0 until forty, 1 at eighty.
    pub fn old(&self) -> f32 {
        ((self.age - 40.) / 40.).clamp(0., 1.2) as f32
    }

    /// Its bones: the two-legged template's, with a person's arms and a hand at rest.
    pub fn bones(&self) -> Result<Vec<Bone>, String> {
        let y = self.young() as f64;
        let mut b = template("biped", &Build {
            height: self.height,
            legs: self.legs * (1. - 0.16 * y),
            arms: self.arms * 1.12 * (1. - 0.1 * y),
            width: self.shoulders * (0.92 + 0.17 * self.masc) * (1. - 0.12 * y),
            head: self.head * (1. + 0.42 * y),
            neck: self.neck * 0.86 * (1. - 0.2 * y),
            length: 1.,
            fingers: true,
            tail: 0,
        })?;
        // The hips have a width of their own.
        let w = (self.hips * (1. - 0.08 * y) * (1.06 - 0.14 * self.masc) / (self.shoulders * (0.92 + 0.17 * self.masc))) as f32;
        // One of great weight stands with them apart.
        let brute = super::brute::of(&self.kind).is_some();
        for j in b.iter_mut().filter(|j| ["thigh_", "calf_", "foot_", "ball_"].iter().any(|n| j.0.starts_with(n))) {
            // Legs run in toward the feet, as they do under a pelvis.
            j.2[0] *= w * match j.0.as_bytes()[0] { b't' => if brute { 1.10 } else { 1. }, b'c' => if brute { 1.24 } else { 0.92 }, _ => if brute { 1.30 } else { 0.84 } };
        }
        super::brute::bones(self, &mut b);
        let find = |b: &[Bone], n: &str| b.iter().position(|j| j.0 == n);
        for (side, s) in [("l", 1f32), ("r", -1.)] {
            let Some(h) = find(&b, &format!("hand_{side}")) else { continue };
            let Some(e) = find(&b, &format!("lowerarm_{side}")) else { continue };
            let (wrist, elbow) = (b[h].2, b[e].2);
            let left = |v: V3| [v[0] * s, v[1], v[2]];
            // How far its middle knuckle is says how large a hand it is.
            let Some(m) = find(&b, &format!("middle_01_{side}")) else { continue };
            let k = relay_mesh::math::len(sub(b[m].2, wrist)) / 0.0855 * self.hands as f32;
            let at = super::hand::joints(left(wrist), left(elbow), k);
            for (f, at) in super::hand::NAMES.iter().zip(at) {
                for (i, p) in at.into_iter().enumerate() {
                    if let Some(x) = find(&b, &format!("{f}_0{}_{side}", i + 1)) { b[x].2 = left(p) }
                }
            }
        }
        Ok(b)
    }
}
