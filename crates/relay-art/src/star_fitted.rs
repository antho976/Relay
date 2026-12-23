//! `f.shoes(...)` and `f.gloves(...)`: made on the feet and hands that wear them. A kind has its own
//! measures, and any of them can be said again.

use crate::recipe::*;
use crate::rig::shoe::TOES;
use crate::rig::{glove, shoe};
use crate::starlib::*;
use starlark::values::dict::DictRef;
use starlark::values::Value;

/// The words `shoes()` takes.
pub const SHOES: &[&str] = &["kind", "mat", "trim", "high", "sole", "heel", "shape", "platform", "toe", "long", "loose", "slouch", "cuff", "laces", "straps", "cap", "lugs", "stitch", "mats", "lift", "tuck", "hide", "fine"];

/// The words `gloves()` takes.
pub const GLOVES: &[&str] = &["kind", "mat", "trim", "cuff", "flare", "thick", "fingers", "straps", "pads", "stitch", "mats", "tuck", "hide", "fine"];

fn meant(name: &str, names: &[&str]) -> String {
    nearest(name, names).map(|n| format!("; did you mean {n:?}?")).unwrap_or_default()
}

/// A number that was said, within what it may be.
fn size(b: &Bound, n: &str, lo: f64, hi: f64) -> anyhow::Result<Option<f64>> {
    if b.get(n).is_none() { return Ok(None) }
    let v = b.f64(n, 0.)?;
    if !(lo..=hi).contains(&v) { anyhow::bail!("{} is from {lo} to {hi}, not {v}", b.what(n)) }
    Ok(Some(v))
}

fn yes(b: &Bound, n: &str) -> anyhow::Result<Option<bool>> { b.get(n).is_some().then(|| b.bool(n, true)).transpose() }

fn text(b: &Bound, n: &str) -> anyhow::Result<Option<String>> { b.get(n).is_some().then(|| b.string(n, "")).transpose() }

fn straps(b: &Bound, most: u32) -> anyhow::Result<Option<u32>> {
    let n = b.get("straps").is_some().then(|| b.uint("straps", 0, 0)).transpose()?;
    if let Some(n) = n.filter(|n| *n > most) { anyhow::bail!("{} is at most {most}, not {n}", b.what("straps")) }
    Ok(n)
}

/// `mats=`: materials by what they are of, each of `parts`.
fn mats<'v>(b: &Bound<'v>, parts: &[&str]) -> anyhow::Result<std::collections::BTreeMap<String, String>> {
    let Some(v) = b.get("mats") else { return Ok(Default::default()) };
    let what = b.what("mats");
    let Some(d) = DictRef::from_value(v) else { anyhow::bail!("{what} is a dict of materials by what they are of: {{{:?}: \"Name\"}}; it may name {}", parts[0], parts.join(", ")) };
    d.iter().map(|(n, m)| {
        let word = |v: Value<'v>| v.unpack_str().map(str::to_string).ok_or_else(|| anyhow::anyhow!("{what} has names and materials, both text, not `{v}`"));
        let (n, m) = (word(n)?, word(m)?);
        if !parts.contains(&n.as_str()) { anyhow::bail!("{what} has no part {n:?}{}: it may name {}", meant(&n, parts), parts.join(", ")) }
        Ok((n, m))
    }).collect()
}

fn unknown(what: &str, name: &str, kinds: &[(&'static str, &'static [&'static str])]) -> anyhow::Error {
    let all: Vec<&str> = kinds.iter().flat_map(|k| std::iter::once(k.0).chain(k.1.iter().copied())).collect();
    anyhow::anyhow!("no kind of {what} named {name:?}{}. Kinds: {}", meant(name, &all), kinds.iter().map(|k| k.0).collect::<Vec<_>>().join(", "))
}

pub fn shoes(r: &FigureRecipe, b: &Bound, span: &Span) -> anyhow::Result<ShoesRecipe> {
    let name = b.string("kind", "")?;
    let Some(k) = shoe::kind(&name) else { return Err(unknown("shoe", &name, &shoe::KINDS.iter().map(|k| (k.name, k.also)).collect::<Vec<_>>())) };
    if !r.shoes.is_empty() { anyhow::bail!("{} has shoes on already", r.name) }
    // What would change nothing is not taken in silence.
    if k.open() {
        let not = ["heel", "shape", "platform", "loose", "slouch", "cuff", "laces", "cap", "lift", "tuck"].into_iter().skip(if k.tall() { 3 } else { 0 }).find(|n| b.get(n).is_some());
        if let Some(n) = not {
            if k.tall() { anyhow::bail!("{} does nothing to a {}, a bed on a high heel with straps: it takes heel, shape, platform, high, sole, toe, long, straps, lugs and trim", b.what(n), k.name) }
            anyhow::bail!("{} does nothing to a sandal, a flat bed with straps: it takes high, sole, toe, long, straps, lugs and trim; one on a high heel is a heeled_sandal", b.what(n))
        }
    }
    let toe = text(b, "toe")?;
    if let Some(t) = toe.as_deref().filter(|t| !TOES.contains(t)) { anyhow::bail!("{} is one of {}, not {t:?}{}", b.what("toe"), TOES.join(", "), meant(t, TOES)) }
    if k.court() {
        let not = ["loose", "slouch", "cuff", "laces", "straps", "tuck"].into_iter().find(|n| b.get(n).is_some());
        if let Some(n) = not { anyhow::bail!("{} does nothing to a {}, which ends over the toes and under the ankle: it takes heel, shape, platform, sole, toe, long, high, cap and trim", b.what(n), k.name) }
    }
    let shape = text(b, "shape")?;
    let shapes: Vec<&str> = shoe::SHAPES.iter().map(|s| s.0).collect();
    if let Some(t) = shape.as_deref().filter(|t| !shapes.contains(t)) { anyhow::bail!("{} is one of {}, not {t:?}{}", b.what("shape"), shapes.join(", "), meant(t, &shapes)) }
    let mut m = mats(b, &["sole", "heel", "lining", "lace", "metal", "thread"])?;
    Ok(ShoesRecipe {
        kind: k.name.into(), mat: b.string("mat", "")?, trim: text(b, "trim")?, under: m.remove("sole"), post: m.remove("heel"), shape, platform: size(b, "platform", 0., 0.12)?, lining: m.remove("lining"), lace: m.remove("lace"), metal: m.remove("metal"), thread: m.remove("thread"),
        high: size(b, "high", -0.08, 1.7)?, sole: size(b, "sole", 0.002, 0.12)?, heel: size(b, "heel", 0.002, 0.24)?, toe, ahead: size(b, "long", 0., 0.15)?,
        loose: size(b, "loose", 0., 0.06)?, slouch: size(b, "slouch", 0., 1.)?, cuff: size(b, "cuff", 0., 0.25)?,
        laces: yes(b, "laces")?, straps: straps(b, 6)?, cap: yes(b, "cap")?, lugs: yes(b, "lugs")?, stitch: b.bool("stitch", true)?,
        lift: size(b, "lift", 0., 0.2)?, tuck: yes(b, "tuck")?, hide: b.bool("hide", true)?, fine: size(b, "fine", 0.3, 3.)?.unwrap_or(1.), after: r.parts.len(), span: span.clone(),
    })
}

pub fn gloves(r: &FigureRecipe, b: &Bound, span: &Span) -> anyhow::Result<GlovesRecipe> {
    let name = b.string("kind", "")?;
    let Some(k) = glove::kind(&name) else { return Err(unknown("glove", &name, &glove::KINDS.iter().map(|k| (k.name, k.also)).collect::<Vec<_>>())) };
    if !r.gloves.is_empty() { anyhow::bail!("{} has gloves on already", r.name) }
    let mut m = mats(b, &["lining", "metal", "thread"])?;
    Ok(GlovesRecipe {
        kind: k.name.into(), mat: b.string("mat", "")?, trim: text(b, "trim")?, lining: m.remove("lining"), metal: m.remove("metal"), thread: m.remove("thread"),
        cuff: size(b, "cuff", 0.01, 0.3)?, flare: size(b, "flare", 0., 0.12)?, thick: size(b, "thick", 0.0005, 0.02)?, fingers: size(b, "fingers", 0.2, 1.)?,
        straps: straps(b, 3)?, pads: yes(b, "pads")?, stitch: b.bool("stitch", true)?, tuck: yes(b, "tuck")?, hide: b.bool("hide", true)?, fine: size(b, "fine", 0.3, 3.)?.unwrap_or(1.),
        after: r.parts.len(), span: span.clone(),
    })
}
