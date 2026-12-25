//! A face asked for in a few words, `face="old, gaunt, broken nose"`, or by a number: words and
//! numbers move the same sliders a recipe may, so that either can be worked on from there.
//! A word for where people come from moves a few sliders a little the way averages differ:
//! somewhere to begin, not what anyone has to look like.

use super::build::{HumanRecipe, FACE};
use crate::tex::noise::{hash, unit};

type Moves = &'static [(&'static str, f64)];

/// What each word does: sliders by name, and beside them `masc` and `weight`.
const WORDS: [(&str, Moves); 86] = [
    // ---- build
    ("gaunt", &[("cheeks", -1.0), ("cheekbones", 0.6), ("eye_deep", 0.6), ("jaw_wide", -0.3), ("lips", -0.3), ("temples", -0.8), ("nose_ridge", -0.5), ("chin_wide", -0.3), ("jaw_long", 0.25), ("weight", -0.25)]),
    ("lean", &[("cheeks", -0.5), ("cheekbones", 0.25), ("weight", -0.12)]),
    ("slim", &[("cheeks", -0.35), ("jaw_wide", -0.2), ("weight", -0.1)]),
    ("soft", &[("cheeks", 0.5), ("brow", -0.5), ("jaw_wide", -0.15), ("chin", -0.3), ("chin_wide", -0.2), ("jaw_angle", -0.5), ("cheekbones", -0.35), ("nose_bridge", -0.2), ("nose_ball", 0.35), ("nose_ridge", 0.2)]),
    ("round", &[("cheeks", 0.7), ("jaw_long", -0.45), ("jaw_wide", 0.2), ("face_wide", 0.35), ("chin", -0.25), ("skull_long", -0.5), ("nose_ball", 0.3), ("jaw_angle", -0.4), ("weight", 0.1)]),
    ("round face", &[("face_wide", 0.55), ("cheeks", 0.7), ("jaw_long", -0.45), ("jaw_wide", 0.2), ("chin", -0.25), ("skull_long", -0.4), ("jaw_angle", -0.4)]),
    ("chubby", &[("cheeks", 0.8), ("jaw_wide", 0.25), ("weight", 0.18)]),
    ("heavy", &[("cheeks", 0.6), ("jaw_wide", 0.4), ("nose_wide", 0.2), ("weight", 0.25)]),
    ("rugged", &[("brow", 0.5), ("jaw_wide", 0.4), ("jaw_angle", 0.6), ("chin", 0.35), ("chin_wide", 0.5), ("cheekbones", 0.35), ("nose_bridge", 0.3), ("nose_ridge", 0.4), ("cheeks", -0.3), ("brow_high", -0.4), ("uneven", 0.4), ("nose_bend", 0.2)]),
    ("delicate", &[("jaw_wide", -0.6), ("jaw_angle", -0.6), ("brow", -0.5), ("brow_high", 0.4), ("chin", -0.3), ("chin_wide", -0.6), ("nose_wide", -0.5), ("nose_long", -0.35), ("nose_ridge", -0.5), ("nose_ball", -0.5), ("cheekbones", 0.25), ("temples", -0.2), ("mouth_wide", -0.3)]),
    ("handsome", &[("jaw_wide", 0.25), ("jaw_angle", 0.5), ("chin", 0.3), ("chin_wide", 0.25), ("cheekbones", 0.4), ("cheeks", -0.25), ("brow", 0.15), ("nose_ball", -0.3), ("nose_ridge", -0.1), ("uneven", -0.4)]),
    ("pretty", &[("eye_size", 0.3), ("cheekbones", 0.4), ("jaw_wide", -0.35), ("jaw_angle", -0.3), ("lips", 0.4), ("nose_wide", -0.35), ("nose_tip", 0.3), ("nose_ball", -0.3), ("brow_high", 0.3), ("mouth_curve", 0.3), ("uneven", -0.4)]),
    ("plain", &[("cheekbones", -0.2), ("eye_size", -0.15), ("lips", -0.15), ("nose_wide", 0.15)]),
    ("stern", &[("brow", 0.45), ("brow_high", -0.6), ("lips", -0.4), ("eye_open", -0.25), ("cheekbones", 0.25), ("chin", 0.2), ("mouth_curve", -0.6)]),
    ("tired", &[("lids", 0.6), ("eye_open", -0.35), ("eye_deep", 0.3), ("cheeks", -0.2)]),
    ("weathered", &[("lids", 0.35), ("cheeks", -0.35), ("eye_open", -0.2), ("brow", 0.2), ("uneven", 0.3)]),
    ("broad", &[("face_wide", 0.8), ("jaw_wide", 0.55), ("jaw_angle", 0.4), ("chin_wide", 0.7), ("nose_wide", 0.45), ("nose_ridge", 0.4), ("mouth_wide", 0.35), ("eye_wide", 0.3), ("cheekbones", 0.2), ("skull_long", -0.3)]),
    ("narrow", &[("face_wide", -0.9), ("jaw_wide", -0.3), ("chin_wide", -0.4), ("nose_wide", -0.35), ("nose_ridge", -0.3), ("eye_wide", -0.25)]),
    ("strong", &[("jaw_wide", 0.5), ("jaw_angle", 0.7), ("chin", 0.4), ("chin_wide", 0.4), ("brow", 0.3), ("cheekbones", 0.3)]),
    ("noble", &[("nose_bridge", 0.5), ("nose_root", 0.5), ("nose_ridge", -0.3), ("cheekbones", 0.4), ("forehead", 0.3), ("chin", 0.3), ("crown", 0.3), ("face_wide", -0.2), ("uneven", -0.3)]),
    ("bony", &[("cheeks", -0.8), ("cheekbones", 0.7), ("brow", 0.35), ("temples", -0.6), ("nose_ridge", -0.2), ("nose_bridge", 0.35), ("jaw_angle", 0.4), ("weight", -0.18)]),
    ("thin", &[("cheeks", -0.6), ("jaw_wide", -0.3), ("temples", -0.4), ("face_wide", -0.3), ("weight", -0.2)]),
    ("fat", &[("cheeks", 0.9), ("jaw_wide", 0.35), ("jaw_angle", -0.3), ("weight", 0.35)]),
    ("boyish", &[("jaw_wide", -0.2), ("jaw_angle", -0.5), ("brow", -0.4), ("nose_tip", 0.35), ("nose_bridge", -0.3), ("cheeks", 0.3), ("chin", -0.2), ("eye_size", 0.2)]),
    ("kind", &[("mouth_curve", 0.5), ("brow", -0.2), ("brow_high", 0.2), ("eye_tilt", -0.25), ("cheeks", 0.2), ("lids", 0.15)]),
    ("ugly", &[("uneven", 1.0), ("nose_wide", 0.6), ("nose_ball", 0.9), ("nose_bend", 0.3), ("brow", 0.4), ("eye_size", -0.4), ("mouth_wide", 0.4), ("lips", -0.3), ("ears_out", 0.6), ("chin", -0.4)]),
    ("hard", &[("cheeks", -0.4), ("brow", 0.4), ("brow_high", -0.5), ("jaw_angle", 0.6), ("lips", -0.45), ("mouth_curve", -0.3), ("cheekbones", 0.35), ("eye_open", -0.2)]),
    // ---- the shape of the whole
    ("long face", &[("jaw_long", 0.7), ("nose_long", 0.3), ("forehead", 0.2), ("jaw_wide", -0.2)]),
    ("short face", &[("jaw_long", -0.6), ("nose_long", -0.2)]),
    ("narrow face", &[("face_wide", -0.9), ("jaw_wide", -0.3), ("eye_wide", -0.2)]),
    ("wide face", &[("face_wide", 0.9), ("jaw_wide", 0.2), ("cheekbones", 0.2), ("eye_wide", 0.25)]),
    ("square jaw", &[("jaw_wide", 0.8), ("jaw_angle", 0.9), ("chin", 0.3), ("chin_wide", 0.8)]),
    ("strong jaw", &[("jaw_wide", 0.55), ("jaw_angle", 0.7), ("chin", 0.5), ("chin_wide", 0.4), ("chin_long", 0.3), ("jaw_long", 0.15)]),
    ("narrow jaw", &[("jaw_wide", -0.6)]),
    ("strong chin", &[("chin", 0.8)]),
    ("weak chin", &[("chin", -0.8), ("jaw_long", -0.15)]),
    ("pointed chin", &[("chin", 0.4), ("chin_wide", -0.9), ("chin_long", 0.4), ("jaw_wide", -0.45)]),
    ("high cheekbones", &[("cheekbones", 0.8), ("cheeks", -0.25)]),
    ("hollow cheeks", &[("cheeks", -0.9)]),
    ("full cheeks", &[("cheeks", 0.7)]),
    ("high forehead", &[("forehead", 0.7), ("skull", 0.2)]),
    ("low forehead", &[("forehead", -0.6)]),
    ("heavy brow", &[("brow", 0.8), ("eye_deep", 0.3)]),
    ("smooth brow", &[("brow", -0.7)]),
    // ---- noses
    ("broken nose", &[("nose_bend", 1.), ("nose_bridge", 0.45), ("nose_wide", 0.25)]),
    ("crooked nose", &[("nose_bend", 0.8)]),
    ("big nose", &[("nose_long", 0.7), ("nose_wide", 0.45), ("nose_bridge", 0.25)]),
    ("small nose", &[("nose_long", -0.6), ("nose_wide", -0.35)]),
    ("long nose", &[("nose_long", 0.8)]),
    ("wide nose", &[("nose_wide", 0.8)]),
    ("broad nose", &[("nose_wide", 0.8)]),
    ("flat nose", &[("nose_bridge", -0.8), ("nose_long", -0.4), ("nose_wide", 0.5)]),
    ("narrow nose", &[("nose_wide", -0.7)]),
    ("hooked nose", &[("nose_bridge", 1.), ("nose_tip", -0.6), ("nose_long", 0.35)]),
    ("aquiline nose", &[("nose_bridge", 0.8), ("nose_tip", -0.3), ("nose_long", 0.25)]),
    ("snub nose", &[("nose_tip", 1.0), ("nostrils", 0.6), ("nose_long", -0.45), ("nose_bridge", -0.45), ("nose_root", -0.4), ("nose_ball", 0.2)]),
    ("button nose", &[("nose_tip", 0.6), ("nose_long", -0.65), ("nose_wide", -0.1), ("nose_bridge", -0.5), ("nose_root", -0.4), ("nose_ball", 0.5)]),
    // ---- eyes
    ("big eyes", &[("eye_size", 0.6), ("eye_open", 0.2)]),
    ("small eyes", &[("eye_size", -0.5)]),
    ("narrow eyes", &[("eye_open", -0.55)]),
    ("wide-set eyes", &[("eye_wide", 0.8)]),
    ("close-set eyes", &[("eye_wide", -0.7)]),
    ("deep-set eyes", &[("eye_deep", 0.9), ("brow", 0.2)]),
    ("hooded eyes", &[("lids", 1.), ("eye_open", -0.1)]),
    ("heavy lids", &[("lids", 0.8), ("eye_open", -0.3)]),
    ("slanted eyes", &[("eye_tilt", 0.8)]),
    ("sad eyes", &[("eye_tilt", -0.7), ("lids", 0.35)]),
    // ---- mouths and ears
    ("full lips", &[("lips", 0.8)]),
    ("thin lips", &[("lips", -0.8)]),
    ("wide mouth", &[("mouth_wide", 0.8)]),
    ("small mouth", &[("mouth_wide", -0.7)]),
    ("big ears", &[("ears", 0.7), ("ears_out", 0.4)]),
    ("small ears", &[("ears", -0.6)]),
    ("jug ears", &[("ears_out", 1.), ("ears", 0.3)]),
    // ---- the frame
    ("masculine", &[("masc", 0.35)]),
    ("feminine", &[("masc", -0.35)]),
    ("androgynous", &[]),
    ("crooked", &[("uneven", 1.)]),
    ("even", &[("uneven", -0.9)]),
    // ---- where people come from
    ("african", &[("nose_wide", 1.0), ("nose_bridge", -0.5), ("nose_long", -0.2), ("nose_root", -0.5), ("nose_ridge", 0.5), ("nose_ball", 0.5), ("lips", 1.1), ("lip_upper", 0.35), ("mouth_out", 0.4), ("forehead", 0.35), ("brow", -0.25), ("mouth_wide", 0.1), ("skull_long", 0.5), ("jaw_angle", -0.25)]),
    ("east asian", &[("eye_fold", 0.9), ("eye_open", -0.2), ("eye_tilt", 0.2), ("nose_bridge", -0.6), ("nose_root", -0.7), ("nose_ridge", 0.3), ("nose_wide", 0.2), ("nose_long", -0.2), ("cheekbones", 0.6), ("face_wide", 0.45), ("brow", -0.45), ("brow_high", 0.5), ("eye_deep", -0.6), ("eye_wide", 0.25), ("jaw_wide", 0.1), ("skull_long", -0.6), ("lips", 0.2)]),
    ("south asian", &[("eye_size", 0.25), ("lids", 0.35), ("eye_deep", 0.35), ("nose_wide", 0.3), ("nose_bridge", 0.2), ("nose_ball", 0.4), ("lips", 0.45), ("brow_high", -0.3), ("skull_long", 0.3), ("face_wide", -0.2)]),
    ("middle eastern", &[("nose_bridge", 0.65), ("nose_long", 0.45), ("nose_root", 0.5), ("nose_ridge", 0.2), ("brow", 0.25), ("brow_high", -0.35), ("lids", 0.3), ("lips", 0.2), ("chin", 0.15), ("eye_tilt", -0.1)]),
    ("european", &[("nose_bridge", 0.2), ("nose_wide", -0.25), ("nose_root", 0.3), ("nose_ridge", -0.2), ("lips", -0.2), ("mouth_out", -0.2)]),
    ("polynesian", &[("nose_wide", 0.85), ("nose_ball", 0.5), ("nose_ridge", 0.5), ("jaw_wide", 0.5), ("jaw_angle", 0.5), ("cheekbones", 0.4), ("face_wide", 0.5), ("lips", 0.6), ("nose_bridge", -0.2), ("mouth_out", 0.3), ("forehead", -0.2), ("crown", 0.3)]),
    ("native american", &[("cheekbones", 0.8), ("face_wide", 0.45), ("nose_bridge", 0.55), ("nose_root", 0.3), ("nose_wide", 0.25), ("eye_fold", 0.35), ("eye_tilt", 0.15), ("jaw_wide", 0.3), ("jaw_angle", 0.3), ("lips", -0.1)]),
];

/// Words that say an age, in years.
const AGES: [(&str, f64); 8] = [("child", 8.), ("teenage", 16.), ("young", 22.), ("middle-aged", 48.), ("ageing", 58.), ("old", 70.), ("elderly", 76.), ("ancient", 90.)];

/// How much of it.
const MUCH: [(&str, f64); 8] = [("slightly", 0.4), ("a little", 0.5), ("somewhat", 0.6), ("rather", 0.8), ("quite", 1.), ("very", 1.45), ("extremely", 1.8), ("really", 1.45)];

/// All that can be said, for what lists it.
pub fn all() -> Vec<&'static str> {
    AGES.iter().map(|a| a.0).chain(WORDS.iter().map(|w| w.0)).collect()
}

/// Does to a body what the words say. Whether an age was among them.
pub fn say(h: &mut HumanRecipe, text: &str) -> Result<bool, String> {
    let mut aged = false;
    let text = text.to_lowercase().replace(" and ", ",").replace(" with ", ",").replace(['.', ';'], ",");
    for part in text.split(',').map(str::trim).filter(|p| !p.is_empty()) {
        // An article says nothing; a person is what it is anyway.
        let words: Vec<&str> = part.split_whitespace().filter(|w| !["an", "the", "of", "his", "her", "their", "man", "woman", "person", "face,"].contains(w)).collect();
        let mut i = 0;
        let mut much = 1.;
        while i < words.len() {
            // The longest that fits: `round face` before `round`.
            let two = |l: usize| (i + l <= words.len()).then(|| words[i..i + l].join(" "));
            let find = |s: &str| WORDS.iter().find(|w| w.0 == s || w.0 == s.replace("noses", "nose") || w.0 == s.replace(' ', "-"));
            if let Some((l, m)) = [2, 1].into_iter().find_map(|l| two(l).and_then(|s| MUCH.iter().find(|w| w.0 == s).map(|w| (l, w.1)))) {
                much = m;
                i += l;
                continue;
            }
            if words[i] == "a" { i += 1; continue }
            if let Some((l, a)) = [2, 1].into_iter().find_map(|l| two(l).and_then(|s| AGES.iter().find(|w| w.0 == s || w.0 == s.replace(' ', "-")).map(|w| (l, w.1)))) {
                h.age = if a > 40. { (40. + (a - 40.) * much).min(95.) } else { a };
                aged = true;
                (i, much) = (i + l, 1.);
                continue;
            }
            let Some((l, w)) = [3, 2, 1].into_iter().find_map(|l| two(l).and_then(|s| find(&s).map(|w| (l, w)))) else {
                if words[i] == "face" { i += 1; continue }
                return Err(unknown(&words[i..].join(" "), words[i]));
            };
            for (n, by) in w.1 {
                let by = by * much;
                match *n {
                    "masc" => h.masc = (h.masc + by).clamp(0., 1.),
                    "weight" => h.weight = (h.weight + by).clamp(0., 1.),
                    n => if let Some(k) = FACE.iter().position(|f| *f == n) { h.face[k] = (h.face[k] + by).clamp(-1.5, 1.5) },
                }
            }
            (i, much) = (i + l, 1.);
        }
    }
    Ok(aged)
}

fn unknown(rest: &str, word: &str) -> String {
    let all = all();
    // Those that share its noun or its first word say more than all of them.
    let last = rest.split_whitespace().last().unwrap_or(word);
    let like: Vec<&str> = all.iter().copied().filter(|w| w.split([' ', '-']).any(|x| x == last || x == word)).collect();
    match crate::starlib::nearest(rest, &all).or_else(|| crate::starlib::nearest(word, &all)) {
        Some(n) => format!("human() `face` does not know {rest:?}; did you mean {n:?}?"),
        None if !like.is_empty() => format!("human() `face` does not know {rest:?}; there are {}", like.join(", ")),
        None => format!("human() `face` does not know {rest:?}; it knows {}", all.join(", ")),
    }
}

/// How far a person's slider is off the usual, by the number they are known by: most a little, as people are, and one in
/// five a good deal. Those few are what anyone is told by: a face middling in everything is nobody's.
pub fn off(n: &str, of: i32, seed: u32) -> f64 {
    let most = match n {
        "ears_point" | "eye_fold" | "nose_bend" => return 0.,
        "uneven" => 0.3,
        "skull" | "eye_size" | "eye_open" | "lip_upper" => 0.5,
        "mouth_out" => 0.35,
        "profile" => 0.7,
        "chin" => 1.25,
        "lips" | "forehead" | "philtrum" | "eye_tilt" | "mouth_wide" | "mouth_curve" => 0.7,
        _ => 1.,
    };
    let k = FACE.iter().position(|f| *f == n).unwrap_or(0) as i32;
    let die = |i: i32| unit(hash(k, i, of, seed)) as f64 * 2. - 1.;
    // Three throws make a middling number likelier than an extreme one.
    let little = (die(0) + die(1) + die(2)) / 3. * 0.9;
    most * if die(3).abs() < 0.22 { little.signum() * (0.62 + 0.38 * die(4).abs()) } else { little }
}

/// Another person of the same kind for each number: every slider a little off, as people are.
pub fn someone(h: &mut HumanRecipe, seed: u32) {
    for (k, n) in FACE.iter().enumerate() { h.face[k] = (h.face[k] + off(n, 3, seed)).clamp(-1.5, 1.5) }
    // Few noses are bent, and those a good deal.
    let k = FACE.iter().position(|n| *n == "nose_bend").unwrap_or(0);
    let die = (0..3).map(|i| unit(hash(100, i, 3, seed)) as f64 * 2. - 1.).sum::<f64>() / 3.;
    h.face[k] = (h.face[k] + die.powi(3) * 3.).clamp(-1.5, 1.5);
    h.seed = seed;
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn words_move_sliders() {
        let of = |t: &str| { let mut h = HumanRecipe::of("human").unwrap(); say(&mut h, t).map(|_| h) };
        let get = |h: &HumanRecipe, n: &str| h.face[FACE.iter().position(|f| *f == n).unwrap()];
        let h = of("an old, very gaunt man with a broken nose and wide-set eyes").unwrap();
        assert!(h.age == 70. && get(&h, "nose_bend") == 1. && get(&h, "cheeks") < -1. && get(&h, "eye_wide") == 0.8, "{h:?}");
        assert!(get(&of("slightly full lips").unwrap(), "lips") < get(&of("full lips").unwrap(), "lips"));
        // Every word there is does something it can.
        for w in all() {
            let h = of(w).unwrap_or_else(|e| panic!("{w}: {e}"));
            assert!(w == "androgynous" || h != HumanRecipe::of("human").unwrap(), "{w}");
        }
        for (_, moves) in WORDS { for (n, _) in moves { assert!(FACE.contains(n) || ["masc", "weight"].contains(n), "{n}") } }
        assert!(of("gaunnt").unwrap_err().contains("did you mean \"gaunt\""));
        assert!(of("purple").unwrap_err().contains("it knows"));
    }

    #[test]
    fn ten_seeds_are_ten_people() {
        let all: Vec<HumanRecipe> = (1..=10).map(|s| { let mut h = HumanRecipe::of("human").unwrap(); someone(&mut h, s); h }).collect();
        for (i, a) in all.iter().enumerate() {
            for b in &all[..i] {
                let off: f64 = a.face.iter().zip(&b.face).map(|(x, y)| (x - y) * (x - y)).sum::<f64>().sqrt();
                assert!(off > 1., "{off}");
            }
        }
    }
}
