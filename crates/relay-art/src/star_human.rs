//! `f.human(...)`, `f.hair(...)` and the ready face shapes: a body asked for in a call or two,
//! read here and made in [`crate::rig::human`].

use crate::recipe::*;
use crate::rig::human::build::{Hair, HumanRecipe, BODY, FACE, KINDS};
use crate::rig::human::{hair::STYLES, words};
use crate::starlib::*;
use starlark::values::dict::DictRef;

/// What the call says over its kind's usual.
pub fn human<'v>(b: &Bound<'v>) -> anyhow::Result<HumanRecipe> {
    let kind = b.string("kind", "human")?;
    let mut h = HumanRecipe::of(&kind).ok_or_else(|| match nearest(&kind, &KINDS) {
        Some(n) => anyhow::anyhow!("human() has no kind {kind:?}; did you mean {n:?}?"),
        None => anyhow::anyhow!("human() has no kind {kind:?}; there are {}", KINDS.join(", ")),
    })?;
    // ---- somebody, then what is said of them in words, then the numbers, which have the last say
    let seed = b.uint("seed", 0, 0)?;
    if seed > 0 { words::someone(&mut h, seed) }
    let mut ages = b.get("age").is_some();
    let face = b.get("face");
    if let Some(v) = face {
        let said = match (v.unpack_str(), DictRef::from_value(v)) {
            (Some(s), _) => Some(s),
            (_, Some(d)) => d.get_str("words").map(|w| w.unpack_str().ok_or_else(|| anyhow::anyhow!("human() `face` \"words\" is a text: {{\"words\": \"old, gaunt\", \"nose_long\": .5}}"))).transpose()?,
            _ => anyhow::bail!("human() `face` is a few words (\"old, gaunt, broken nose\"), or sliders: {{\"nose_long\": .5}}"),
        };
        if let Some(s) = said { ages |= words::say(&mut h, s).map_err(|e| anyhow::anyhow!(e))? }
    }
    for (n, lo, hi) in BODY {
        if b.get(n).is_none() { continue }
        let v = b.f64(n, 0.)?;
        if !(lo..=hi).contains(&v) {
            anyhow::bail!("human() `{n}` is from {lo} to {hi}, not {v}{}", if hi <= 1. { " (0.5 is the usual)" } else { "" });
        }
        *match n {
            "masc" => &mut h.masc, "muscle" => &mut h.muscle, "weight" => &mut h.weight, "age" => &mut h.age, "legs" => &mut h.legs, "arms" => &mut h.arms,
            "shoulders" => &mut h.shoulders, "hips" => &mut h.hips, "head" => &mut h.head, "neck" => &mut h.neck, "hunch" => &mut h.hunch, _ => &mut h.hands,
        } = v;
    }
    if h.hunch > 0. && crate::rig::human::brute::of(&h.kind).is_none() {
        anyhow::bail!("human() `hunch` bends the back of an orc, an ogre or a troll, not of a {}: for a person who stands bent, pose(spine_03=(20, 0, 0), ...)", h.kind);
    }
    h.feet = b.f64("feet", h.feet)?.clamp(0.5, 2.);
    if ages && b.get("height").is_none() && h.age < 18. && ["human", "child", "toon"].contains(&kind.as_str()) {
        // A child's usual height: about 75 cm and 6.3 cm a year.
        h.height = (0.76 + 0.063 * h.age).min(h.height.max(1.7));
    }
    h.height = b.f64("height", h.height)?;
    if !(0.1..=30.).contains(&h.height) {
        anyhow::bail!("human() `height` is in metres: {} is not a height", h.height);
    }
    h.tris = b.f64("tris", h.tris as f64)?.clamp(0., 300_000.) as u32;
    if h.tris < 4000 {
        anyhow::bail!("human() `tris` is 4000 at least: a face and ten fingers need them. For fewer, done(lods=[.3]) thins the whole");
    }
    h.brows = b.bool("brows", true)?;
    if let Some(d) = face.and_then(DictRef::from_value) {
        for (k, v) in d.iter() {
            let k = k.unpack_str().unwrap_or("");
            if k == "words" { continue }
            let i = FACE.iter().position(|f| *f == k).ok_or_else(|| match nearest(k, &FACE) {
                // `nose` begins four of them, none more likely than another.
                _ if k.len() > 2 && FACE.iter().filter(|f| f.starts_with(k)).count() > 1 => anyhow::anyhow!("human() `face` has no slider {k:?}; did you mean one of {}?", FACE.iter().filter(|f| f.starts_with(k)).copied().collect::<Vec<_>>().join(", ")),
                Some(n) => anyhow::anyhow!("human() `face` has no slider {k:?}; did you mean {n:?}?"),
                None => anyhow::anyhow!("human() `face` has no slider {k:?}; there are {}", FACE.join(", ")),
            })?;
            let v = num(v, &format!("human() `face` {k:?}"))?;
            if !(-1.5..=1.5).contains(&v) {
                anyhow::bail!("human() `face` {k:?} is from -1 to 1 (0 is the usual), at most 1.5, not {v}");
            }
            h.face[i] = v;
        }
    }
    Ok(h)
}

pub fn hair<'v>(b: &Bound<'v>, color: Option<[f64; 3]>) -> anyhow::Result<Hair> {
    let style = b.string("style", "")?;
    if !STYLES.contains(&style.as_str()) {
        match nearest(&style, &STYLES) {
            Some(n) => anyhow::bail!("hair() has no style {style:?}; did you mean {n:?}?"),
            None => anyhow::bail!("hair() has no style {style:?}; there are {}", STYLES.join(", ")),
        }
    }
    let share = |n: &str| { let v = b.f64(n, 1.)?; if (0.2..=3.).contains(&v) { Ok(v) } else { anyhow::bail!("hair() `{n}` is times the usual, .2 to 3, not {v}") } };
    let tris = b.f64("tris", if ["bob", "long"].contains(&style.as_str()) { 9000. } else { 6000. })?.clamp(500., 60_000.) as u32;
    Ok(Hair { style, mat: b.string("mat", "Hair")?, color, long: share("long")?, thick: share("thick")?, seed: b.uint("seed", 1, 0)?, beard: b.f64("beard", 0.)?.clamp(0., 1.), tris })
}

/// The bones of a body as the recipe's own.
pub fn bones(h: &HumanRecipe, span: &Span) -> anyhow::Result<Vec<BoneRecipe>> {
    Ok(h.bones().map_err(|e| anyhow::anyhow!(e))?.into_iter().filter(|b| h.keeps(&b.0)).map(|(name, parent, at)| BoneRecipe { name, parent, at: Spot::At(at.map(|x| x as f64)), rot: [0.; 3], socket: false, span: span.clone() }).collect())
}
