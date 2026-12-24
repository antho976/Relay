//! `f.beast(...)`: an animal or a monster asked for in a call, read here and made in [`crate::rig::beast`].

use crate::recipe::*;
use crate::rig::beast::build::{BeastRecipe, BODY};
use crate::rig::beast::kinds::KINDS;
use crate::star_figure::texts;
use crate::star_tex::color;
use crate::starlib::*;
use starlark::values::Heap;

pub const NAMES: &[&str] = &["kind", "height", "bulk", "muscle", "age", "legs", "neck", "head", "muzzle", "ears", "tail", "claws", "fur", "hair", "horns", "wings", "tris", "seed"];

/// What the call says over its kind's usual.
pub fn beast<'v>(b: &Bound<'v>) -> anyhow::Result<BeastRecipe> {
    let kind = b.string("kind", "")?;
    let mut r = BeastRecipe::of(&kind).ok_or_else(|| {
        let all: Vec<&str> = KINDS.iter().map(|k| k.name).chain(crate::life::KINDS.iter().map(|k| k.name)).collect();
        match nearest(&kind, &all) {
            Some(n) => anyhow::anyhow!("beast() has no kind {kind:?}; did you mean {n:?}?"),
            None => anyhow::anyhow!("beast() has no kind {kind:?}; there are {}", all.join(", ")),
        }
    })?;
    for (n, lo, hi) in BODY {
        if b.get(n).is_none() { continue }
        let v = b.f64(n, 0.)?;
        if !(lo..=hi).contains(&v) {
            anyhow::bail!("beast() `{n}` is from {lo} to {hi}, not {v} ({})", if n == "age" { "0 is a young one, .4 the usual, 1 an old one" } else if hi <= 1. { "0.5 is the usual" } else { "1 is the kind's usual" });
        }
        *match n {
            "bulk" => &mut r.bulk, "muscle" => &mut r.muscle, "age" => &mut r.age, "legs" => &mut r.legs, "neck" => &mut r.neck, "head" => &mut r.head,
            "muzzle" => &mut r.muzzle, "ears" => &mut r.ears, "tail" => &mut r.tail, "claws" => &mut r.claws, "horns" => &mut r.horns, "wings" => &mut r.wings, _ => &mut r.fur,
        } = v;
    }
    r.height = b.f64("height", r.height)?;
    if !(0.02..=30.).contains(&r.height) {
        anyhow::bail!("beast() `height` is at the withers, in metres, from .02 to 30: {} is not", r.height);
    }
    r.tris = b.f64("tris", r.tris as f64)?.clamp(0., 300_000.) as u32;
    if r.tris < 6000 {
        anyhow::bail!("beast() `tris` is 6000 at least: a mouth, two eyes and four feet need them. For fewer, done(lods=[.3]) thins the whole");
    }
    r.seed = b.uint("seed", 1, 0)?;
    r.solid = match b.string("hair", "strands")?.as_str() {
        "strands" => false,
        "solid" => true,
        w => anyhow::bail!("beast() `hair` is \"strands\", grown as it is painted, or \"solid\", locks of mesh as a drawn game has, not {w:?}"),
    };
    Ok(r)
}

/// The bones of a beast as the recipe's own.
pub fn bones(b: &BeastRecipe, span: &Span) -> anyhow::Result<Vec<BoneRecipe>> {
    Ok(b.bones().map_err(|e| anyhow::anyhow!(e))?.into_iter().map(|(name, parent, at)| BoneRecipe { name, parent, at: Spot::At(at.map(|x| x as f64)), rot: [0.; 3], socket: false, span: span.clone() }).collect())
}

/// How it is painted: `tex.body(f, coat="bay", marks=["blaze", "socks"])`.
pub fn looks<'v>(b: &Bound<'v>, r: &BeastRecipe, heap: Heap<'v>) -> anyhow::Result<crate::tex::hide::Looks> {
    use crate::tex::hide::{coats, Looks, MARKS, PATTERNS};
    if let Some(n) = ["skin", "hair", "lips", "brows", "blush", "stubble", "freckles", "scalp", "under", "top"].iter().find(|n| b.get(n).is_some()) {
        anyhow::bail!("body() `{n}` is a person's; a beast has coat, pattern, eyes, nose, mane, horn, marks, rough, seed");
    }
    let col = |n: &str| b.get(n).map(|v| color(v, heap, &format!("body() `{n}`"))).transpose();
    let word = |what: &str, w: &str, all: &[&str]| -> anyhow::Result<()> {
        if all.contains(&w) { return Ok(()) }
        match nearest(w, all) {
            Some(n) => anyhow::bail!("body() has no {what} {w:?}; did you mean {n:?}?"),
            None => anyhow::bail!("body() has no {what} {w:?}; there are {}", all.join(", ")),
        }
    };
    let coat = match b.get("coat") {
        None => None,
        Some(v) => Some(match v.unpack_str().filter(|s| !s.starts_with('#')) {
            Some(s) if coats(&r.kind).contains(&s) => Ok(s.to_string()),
            Some(s) => return Err(anyhow::anyhow!("body() has no coat {s:?} for a {}; there are {}, or a colour like \"#8a5a30\"", r.kind, coats(&r.kind).join(", "))),
            None => Err(color(v, heap, "body() `coat`")?),
        }),
    };
    let pattern = b.get("pattern").map(|_| b.string("pattern", "")).transpose()?;
    if let Some(p) = &pattern { word("pattern", p, &PATTERNS)? }
    let marks = match b.get("marks") {
        None => Vec::new(),
        Some(v) if v.unpack_str().is_some() => vec![b.string("marks", "")?],
        Some(_) => texts(b, "marks", heap)?,
    };
    for m in &marks { word("mark", m, &MARKS)? }
    let rough = b.get("rough").map(|_| b.f64("rough", 0.5)).transpose()?;
    if let Some(x) = rough.filter(|x| !(0. ..=1.).contains(x)) { anyhow::bail!("body() `rough` is from 0 to 1, not {x}") }
    Ok(Looks { coat, pattern, eyes: col("eyes")?, nose: col("nose")?, mane: col("mane")?, horn: col("horn")?, marks, rough, seed: b.uint("seed", 1, 0)? })
}
