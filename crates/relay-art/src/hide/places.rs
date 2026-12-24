//! Where on a body something is, by a word (`hands`, `brow`, `back`) or a place on a bone with a
//! reach round it: how much of it a place of the skin is of, 0 to 1.

use super::ground::{of, Foot, Ground};
use super::marks::ease;
use relay_mesh::math::{dot, len, sub, unit, V3};

/// The words, as a recipe says them.
pub const WORDS: [&str; 34] = [
    "all", "head", "face", "brow", "eyes", "nose", "cheeks", "lips", "chin", "ears", "scalp", "neck", "nape", "shoulders", "chest", "belly", "back", "flanks", "trunk", "arms", "elbows", "forearms", "hands", "knuckles", "palms", "seat", "legs", "thighs", "knees", "shins", "feet", "toes", "soles", "joints",
];

/// Whether a word is of the head's parts, which only a body with a face has.
pub fn of_face(w: &str) -> bool {
    matches!(w, "face" | "brow" | "eyes" | "nose" | "cheeks" | "lips" | "chin" | "ears" | "scalp")
}

const TRUNK: [&str; 2] = ["spine", "pelvis"];
const HAND: [&str; 6] = ["hand", "thumb", "index", "middle", "ring", "pinky"];
const FOOT: [&str; 3] = ["foot", "ball", "toe"];

/// Which way the back of a hand faces.
pub fn back_of_hand(g: &Ground, side: &str) -> Option<V3> {
    let (h, i, p) = (g.bone(&format!("hand_{side}"))?.at, g.bone(&format!("index_01_{side}"))?.at, g.bone(&format!("pinky_01_{side}"))?.at);
    let n = unit(relay_mesh::math::cross(sub(i, h), sub(p, h)));
    Some(if side == "r" { n.map(|x| -x) } else { n })
}

/// How near a place is to a bone's joint, 1 at it and 0 at `r` metres of a man of 1.8 m.
pub fn at_joint(g: &Ground, f: &Foot, bone: &str, r: f32) -> f32 {
    let side = if f.at[0] < 0. { "_r" } else { "_l" };
    g.bone(&format!("{bone}{side}")).map_or(0., |b| ease(1.6 * (1. - len(sub(f.at, b.at)) / (r * g.s))))
}

/// How much a place of the skin is of what a word says.
pub fn word(g: &Ground, w: &str, f: &Foot, hang: &[(&str, f32)]) -> f32 {
    let front = -f.up[1];
    let trunk = || of(hang, &TRUNK) + of(hang, &["clavicle"]);
    let head = || of(hang, &["head", "jaw", "eye"]);
    let up = || { let (a, b) = (g.bone("pelvis").map_or(0., |b| b.at[2]), g.bone("neck_01").map_or(1., |b| b.at[2])); (f.at[2] - a) / (b - a).max(1e-6) };
    let side = if f.at[0] < 0. { "r" } else { "l" };
    let dorsal = || back_of_hand(g, side).map_or(1., |n| ease(0.5 + 1.4 * dot(n, f.up)));
    let toes = || at_joint(g, f, "ball", 0.075);
    // The head's own centimetres, on its left side.
    let cm = || g.face.as_ref().map(|k| (k, k.cm_of([f.at[0].abs(), f.at[1], f.at[2]])));
    let near = |l: V3, at: V3, r: V3| ease(1.5 * (1. - (0..3).map(|i| ((l[i] - at[i]) / r[i]).powi(2)).sum::<f32>().sqrt()));
    match w {
        "all" => 1.,
        "head" => head(),
        "face" => cm().map_or(0., |(k, l)| head().max(ease((l[2] - k.cm_of(k.chin)[2] + 2.) / 1.5)) * ease((0.2 - l[1]) / 1.5) * ease((-k.above_hairline(f.at) + 0.4) / 0.8)),
        "brow" => cm().map_or(0., |(k, l)| ease((l[2] - 1.6) / 0.8) * ease((-l[1] - 2.) / 1.5) * ease((-k.above_hairline(f.at) + 0.4) / 0.8)),
        "eyes" => cm().map_or(0., |(k, l)| near(l, k.cm_of(k.eye), [3.4, 5., 2.8])),
        "nose" => cm().map_or(0., |(k, l)| { let n = k.cm_of(k.nose); ease((1.9 * k.nose_wide.max(0.8) - l[0]) / 0.7) * ease((l[2] - n[2] + 1.6) / 0.5) * ease((1.2 - l[2]) / 0.8) * ease((-7.6 - l[1]) / 0.8) }),
        "cheeks" => cm().map_or(0., |(k, l)| near(l, k.cm_of(k.cheek), [3.6, 5., 4.6])),
        "lips" => cm().map_or(0., |(k, l)| { let m = k.cm_of(k.mouth[0]); near(l, [0., m[1], m[2]], [m[0] + 0.9, 4., 1.9]) }),
        "chin" => cm().map_or(0., |(k, l)| near(l, k.cm_of(k.chin), [3.4, 4., 2.8])),
        "ears" => cm().map_or(0., |(k, l)| near(l, k.cm_of(k.ear), [2.6, 4., 4.4 * k.ear_size])),
        "scalp" => cm().map_or(0., |(k, _)| head() * ease(k.above_hairline(f.at) / 0.9 + 0.35)),
        "neck" => of(hang, &["neck"]),
        "nape" => of(hang, &["neck"]) * ease(0.3 - 1.2 * front),
        "shoulders" => (of(hang, &["clavicle"]) + of(hang, &["upperarm"]) * at_joint(g, f, "upperarm", 0.16)).min(1.) * ease(0.9 + f.up[2]),
        "chest" => trunk() * ease(0.4 + 1.3 * front) * ease((up() - 0.52) / 0.12),
        "belly" => trunk() * ease(0.4 + 1.3 * front) * ease((0.62 - up()) / 0.12),
        "back" => trunk() * ease(0.25 - 1.3 * front),
        "flanks" => trunk() * ease((f.up[0].abs() - 0.35) / 0.35) * ease((0.85 - up()) / 0.15),
        "trunk" => trunk(),
        "seat" => (of(hang, &["pelvis", "thigh"])).min(1.) * ease(0.1 - 1.3 * front) * ease((0.12 - up()) / 0.1) * ease((up() + 0.3) / 0.1),
        "arms" => of(hang, &["upperarm", "lowerarm"]),
        "elbows" => at_joint(g, f, "lowerarm", 0.075),
        "forearms" => of(hang, &["lowerarm"]),
        "hands" => of(hang, &HAND) * dorsal(),
        "palms" => of(hang, &HAND) * (1. - dorsal()),
        "knuckles" if of(hang, &HAND) <= 0. => 0.,
        "knuckles" => ["index", "middle", "ring", "pinky", "thumb"].iter().flat_map(|n| (1..=3).map(move |k| (n, k))).map(|(n, k)| at_joint(g, f, &format!("{n}_0{k}"), 0.016)).fold(0., f32::max) * dorsal(),
        "legs" => of(hang, &["thigh", "calf"]) + of(hang, &FOOT),
        "thighs" => of(hang, &["thigh"]),
        "knees" => at_joint(g, f, "calf", 0.10) * ease(0.6 + front),
        "shins" => of(hang, &["calf"]),
        "feet" => of(hang, &FOOT) * ease(1.2 + f.up[2] * 1.5),
        "toes" => toes() * of(hang, &FOOT),
        "soles" => of(hang, &FOOT) * ease(-0.2 - 1.2 * f.up[2]),
        "joints" => [("lowerarm", 0.075), ("calf", 0.10), ("hand", 0.05), ("foot", 0.07)].iter().map(|(b, r)| at_joint(g, f, b, *r)).fold(word(g, "knuckles", f, hang), f32::max),
        _ => 0.,
    }
    .clamp(0., 1.)
}

/// Where a mark is wanted.
#[derive(Debug, Clone, Copy)]
pub enum Where<'a> {
    Word(&'a str),
    /// Round a place, thinning out to nothing at so many metres; round a hole in the skin, so many from its rim, which is `rim` off its middle.
    Round { at: V3, up: V3, r: f32, rim: f32 },
}

impl Where<'_> {
    pub fn on(&self, g: &Ground, f: &Foot, hang: &[(&str, f32)]) -> f32 {
        match self {
            Where::Word(w) => word(g, w, f, hang),
            Where::Round { at, up, r, rim } => {
                let d = sub(f.at, *at);
                // The far side of a limb is near and no part of it.
                if dot(f.up, *up) < -0.35 { return 0. }
                ease(1.5 * (1. - (len(d) - rim).max(0.) / r))
            }
        }
    }
}
