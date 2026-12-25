//! One word for a stuff wherever it is said. `tex.like()`, `material(like=)`, `fabric=`, `grain=` and `like(weave=)` each
//! have words of their own; what one of them knows, the others know from here.

use super::mats::{self, Look};
use super::stuff::{self, Stuff};
use super::{grain, Layer, Mat, Paint};
use crate::cloth::FABRICS;

/// A word, the ready material that is painted for it, its kind (cloth: its weave), its colour and roughness when none is said.
const PAINTS: &[(&str, &str, &str, &str, f64)] = &[
    ("linen", "cloth", "plain", "#b9ab8c", 0.90), ("cotton", "cloth", "cotton", "#cdc5b4", 0.90), ("wool", "cloth", "wool", "#6b6255", 0.95), ("felt", "cloth", "felt", "#5d594f", 0.97),
    ("velvet", "cloth", "velvet", "#561d2a", 0.92), ("denim", "cloth", "denim", "#3b4d69", 0.89), ("canvas", "cloth", "canvas", "#a3967a", 0.92), ("twill", "cloth", "twill", "#5d6147", 0.89),
    ("knit", "cloth", "knit", "#7b6b58", 0.95), ("fabric", "cloth", "plain", "#8a8478", 0.90), ("suede", "leather", "", "#7b5b41", 0.93), ("hide", "leather", "", "#5b3a26", 0.62),
    ("chrome", "steel", "polished", "#dde0e3", 0.07), ("silver", "steel", "polished", "#e4e0d6", 0.22), ("aluminium", "steel", "brushed", "#cdd0d3", 0.33), ("aluminum", "steel", "brushed", "#cdd0d3", 0.33),
    ("titanium", "steel", "brushed", "#9b958d", 0.36), ("tin", "steel", "plate", "#a9aaa8", 0.42), ("lead", "steel", "plate", "#5c6064", 0.58), ("gunmetal", "steel", "black", "#3a3d42", 0.36), ("metal", "steel", "plate", "", -1.),
    ("brushed", "steel", "brushed", "", -1.), ("machined", "steel", "brushed", "", -1.), ("polished", "steel", "polished", "", -1.), ("forged", "iron", "", "", -1.), ("cast", "iron", "", "", -1.), ("tarnish", "steel", "polished", "#a39c8c", 0.45), ("verdigris", "copper", "", "", -1.),
    ("finewood", "wood", "walnut", "", -1.), ("weathered", "wood", "weathered", "", -1.), ("endgrain", "wood", "oak", "", -1.), ("shingle", "wood", "weathered", "", -1.), ("planks", "wood", "oak", "", -1.),
    ("terracotta", "clay", "", "#a85a38", -1.), ("glaze", "ceramic", "", "", -1.), ("tile", "ceramic", "", "", -1.), ("cork", "sandstone", "", "#a37548", 0.95), ("asphalt", "concrete", "", "#29292b", 0.95),
    ("sprayed", "paint", "", "", -1.), ("dirt", "earth", "", "", -1.), ("soil", "earth", "", "", -1.), ("rock", "crag", "", "", -1.), ("gravel", "scree", "", "", -1.),
];

/// Words of [`stuff::KINDS`] whose paint is no more than they are.
fn plain(name: &str) -> Option<Mat> {
    let s = Stuff::like(name)?;
    let color = s.color.unwrap_or([0.8; 3]);
    Some(Mat { layers: vec![Layer {
        color: Some(Paint::One(color)), rough: Some(super::field::Field::Num(s.rough.unwrap_or(0.5))), metal: Some(super::field::Field::Num(s.metal.unwrap_or(0.))), glow: s.glow.map(Paint::One),
        like: Some(name.into()), ..Default::default()
    }] })
}

/// The coats of anything there is a word for. What the word says of its colour gives way to what the call says.
pub fn paint(name: &str, l: &Look) -> Option<Mat> {
    let low = name.to_lowercase();
    if let Some(m) = mats::made(&low, l) { return Some(m) }
    let Some((_, of, kind, color, rough)) = PAINTS.iter().find(|p| p.0 == low) else {
        let mut m = plain(&low)?;
        for c in &mut m.layers {
            if let Some(own) = l.color { c.color = Some(Paint::One(own)) }
            if let Some(r) = l.rough { c.rough = Some(super::field::Field::Num(r)) }
        }
        return Some(m);
    };
    let mut l = l.clone();
    if !kind.is_empty() { if *of == "cloth" { l.weave = kind.to_string() } else { l.kind = Some(kind.to_string()) } }
    l.color = l.color.or_else(|| mats::hex(color));
    if *rough >= 0. { l.rough = l.rough.or(Some(*rough)) }
    if low == "verdigris" { l.rust = l.rust.or(Some(1.)) }
    let mut m = mats::made(of, &l)?;
    let tile = |n: &str| grain::number(n);
    if let Some(own) = match low.as_str() { "suede" => tile("suede"), "cast" => tile("cast"), _ => None } {
        if let Some(g) = m.layers.iter_mut().find_map(|l| l.grain.as_mut()) { g.0 = own }
    }
    if ["velvet", "silk", "satin"].contains(&low.as_str()) { if let Some(l) = m.layers.first_mut() { l.like = Some(low) } }
    Some(m)
}

/// What a material said to be like it is.
pub fn stuff(name: &str) -> Option<Stuff> {
    let low = name.to_lowercase();
    if let Some(s) = Stuff::like(&low) { return Some(s) }
    let m = paint(&low, &Look { wear: 0., dirt: 0., age: 0., ..Look::default() })?;
    stuff::plainly("", &m)
}

/// The fine tile that is on it.
pub fn tile(name: &str) -> Option<u8> {
    if let Some(n) = grain::number(name) { return Some(n) }
    Some(paint(name, &Look::default())?.layers.iter().find_map(|l| l.grain).map_or(0, |g| g.0))
}

/// How it falls, when it is a cloth.
pub fn fabric(name: &str) -> Option<&'static (&'static str, crate::recipe::Fabric, f64)> {
    let low = name.to_lowercase();
    let known = |n: &str| FABRICS.iter().find(|f| f.0 == n);
    known(&low).or_else(|| known(match low.as_str() { "cloth" | "plain" | "fabric" => "cotton", "hide" | "fur" => "leather", "lace" | "veil" => "gauze", "hemp" => "canvas", _ => return None }))
}

/// Why a word is no `fabric=`.
pub fn no_fabric(name: &str, what: &str) -> String {
    let names: Vec<&str> = FABRICS.iter().map(|f| f.0).collect();
    match crate::starlib::nearest(name, &names) {
        _ if paint(name, &Look::default()).is_some() => format!("{what}{name:?} is no cloth; there is {}, each made stiffer or heavier with stiff= and heavy=", names.join(", ")),
        Some(n) => format!("{what}no fabric named {name:?}; did you mean {n}?"),
        None => format!("{what}no fabric named {name:?}; there is {}, each made stiffer or heavier with stiff= and heavy=", names.join(", ")),
    }
}

/// Every word there is a paint for.
pub fn all() -> Vec<&'static str> {
    let mut v: Vec<&str> = mats::NAMES.iter().copied().chain(["oak", "pine", "walnut", "ash", "mahogany"]).chain(PAINTS.iter().map(|p| p.0)).chain(stuff::KINDS.iter().copied()).collect();
    let mut had = std::collections::BTreeSet::new();
    v.retain(|n| had.insert(*n));
    v
}

/// The paint of what a garment brings along, told by its own name: `Wool_8e2622`, a stuff in a colour; `Wool_8e2622_c9a24a`, that with
/// lace of the second sewn in from its edges; `Coat_laced_c9a24a`, what `Coat` is painted with, laced so; `Braid_c9a24a`, all lace.
pub fn named(name: &str, told: &[(String, Mat)]) -> Option<Mat> {
    let p: Vec<&str> = name.split('_').collect();
    let last = p[p.len() - 1];
    if p.len() < 2 || last.len() != 6 { return None }
    let color = mats::hex(&format!("#{last}"))?;
    if p[p.len() - 2] == "laced" {
        let mut m = told.iter().find(|t| t.0 == p[..p.len() - 2].join("_"))?.1.clone();
        m.layers.extend(mats::lace(color, false));
        return Some(m);
    }
    let of = |c: super::Rgb| paint(p[0], &Look { color: Some(c), wear: 0.12, dirt: 0.06, ..Look::default() });
    match p.len() {
        2 if p[0] == "Braid" => { let mut m = paint("twill", &Look { color: Some(color), ..Look::default() })?; m.layers.extend(mats::lace(color, true)); Some(m) }
        2 => of(color),
        3 => { let mut m = of(mats::hex(&format!("#{}", p[1]))?)?; m.layers.extend(mats::lace(color, false)); Some(m) }
        _ => None,
    }
}

/// A colour by its name as people say it of cloth, or `#rrggbb`: without its #.
pub fn dyed(s: &str) -> Option<String> {
    const DYES: &[(&str, &str)] = &[("red", "8e2622"), ("scarlet", "a32a20"), ("crimson", "7a1a26"), ("blue", "2c4468"), ("navy", "1d2638"), ("green", "3b4f33"), ("black", "1b1a1c"), ("white", "d3ccbb"), ("ivory", "cbbf9f"), ("cream", "cbbf9f"),
        ("buff", "b0935f"), ("yellow", "b88f35"), ("orange", "a4602c"), ("grey", "6c6b68"), ("gray", "6c6b68"), ("brown", "56402c"), ("purple", "4d2c50"), ("pink", "b4797c"), ("gold", "a88a4e"), ("silver", "a9aaab"), ("brass", "a4884f")];
    let low = s.trim().to_lowercase();
    if let Some(h) = low.strip_prefix('#').filter(|h| h.len() == 6 && u32::from_str_radix(h, 16).is_ok()) { return Some(h.into()) }
    DYES.iter().find(|d| d.0 == low).map(|d| d.1.into())
}

/// What ready-made shoes and gloves bring besides what they are asked to be of, painted.
pub fn stock() -> Vec<(&'static str, Mat)> {
    let of = |word: &str, color: &str| paint(word, &Look { color: mats::hex(color), ..Look::default() }).expect("a word of this file");
    let thread = |color: &str| Mat { layers: vec![Layer { color: mats::hex(color).map(Paint::One), rough: Some(super::field::Field::Num(0.85)), metal: Some(super::field::Field::Num(0.)), grain: Some((0, 1.)), ..Default::default() }] };
    vec![("CreamThread", thread("#cbb98f")), ("BlackRubber", of("rubber", "#1b1b1c")), ("BlackCloth", of("cotton", "#1a1a1c")), ("BlackLeather", of("leather", "#1c1816")), ("Steel", of("steel", "#b4b6b8")), ("Brass", of("brass", "#d8b872"))]
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_word_said_in_one_place_is_known_in_the_others() {
        for w in all().into_iter().chain(FABRICS.iter().map(|f| f.0)).chain(grain::names().into_iter().filter(|n| !matches!(*n, "none" | "matted"))).chain(mats::WEAVES) {
            if w == "plain" { continue }
            assert!(paint(w, &Look::default()).is_some_and(|m| !m.layers.is_empty()), "{w} has no paint");
            assert!(stuff(w).is_some(), "no material() is like {w}");
            assert!(tile(w).is_some(), "{w} has no grain");
        }
        for w in ["velvet", "felt", "knit", "Wool", "cloth", "lace", "suede"] { assert!(fabric(w).is_some(), "{w} does not fall") }
        assert!(fabric("steel").is_none() && no_fabric("steel", "").contains("no cloth"));
    }

    #[test]
    fn a_word_gives_way_to_what_the_call_says() {
        let red = mats::hex("#aa2211");
        let (own, said) = (paint("wool", &Look::default()).unwrap(), paint("wool", &Look { color: red, ..Look::default() }).unwrap());
        assert!(own != said && own.tone() != said.tone());
        assert_eq!(paint("glass", &Look::default()).unwrap().layers.iter().find_map(|l| l.like.clone()).as_deref(), Some("glass"));
    }
}
