//! `f.beast("bird")` and its like: what [`crate::life`] makes, read here.

use crate::life::paint::Looks;
use crate::life::{Kind, LifeRecipe, KINDS};
use crate::recipe::{BoneRecipe, Span, Spot};
use crate::star_tex::color;
use crate::starlib::*;
use starlark::values::Heap;

type Named<'v> = starlark_map::small_map::SmallMap<String, starlark::values::Value<'v>>;

/// The kind a call names, when it is one of these.
pub fn of<'v>(args: &[starlark::values::Value<'v>], kwargs: &Named<'v>) -> Option<&'static Kind> {
    let v = args.first().or_else(|| kwargs.get("kind"))?.unpack_str()?;
    KINDS.iter().find(|k| k.name == v)
}

/// What the call says over its kind's usual.
pub fn life<'v>(k: &'static Kind, args: &[starlark::values::Value<'v>], kwargs: &Named<'v>) -> anyhow::Result<LifeRecipe> {
    static NAMES: [std::sync::OnceLock<Vec<&'static str>>; KINDS.len()] = [const { std::sync::OnceLock::new() }; KINDS.len()];
    let i = KINDS.iter().position(|o| o.name == k.name).unwrap_or(0);
    let names = NAMES[i].get_or_init(|| ["kind", k.size.0].into_iter().chain(k.words.iter().map(|w| w.0)).chain(["tris", "seed"]).collect());
    if let Some(n) = kwargs.keys().find(|n| !names.contains(&n.as_str())) {
        let own = names[1..].join(", ");
        match nearest(n, names) {
            Some(m) => anyhow::bail!("beast({:?}) has no `{n}`; did you mean `{m}`? It takes {own}", k.name),
            None => anyhow::bail!("beast({:?}) has no `{n}`; it takes {own}", k.name),
        }
    }
    let b = bind("beast", names, 1, args, kwargs)?;
    let mut r = LifeRecipe::of(k.name).ok_or_else(|| anyhow::anyhow!("beast() has no kind {:?}", k.name))?;
    let (word, lo, hi, usual) = k.size;
    r.size = b.f64(word, usual)?;
    if !(lo..=hi).contains(&r.size) {
        anyhow::bail!("beast({:?}) `{word}` is in metres, from {lo} to {hi}: {} is not", k.name, r.size);
    }
    for (w, lo, hi, usual) in k.words {
        if b.get(w).is_none() { continue }
        let v = b.f64(w, *usual)?;
        if k.name == "spider" && *w == "legs" {
            if v != 6. && v != 8. { anyhow::bail!("beast(\"spider\") `legs` is how many it goes on: 8 or 6, not {v}") }
        } else if !(*lo..=*hi).contains(&v) {
            anyhow::bail!("beast({:?}) `{w}` is from {lo} to {hi}, not {v} ({usual} is the usual)", k.name);
        }
        if v != *usual { r.told.push(((*w).into(), v)) }
    }
    r.tris = b.f64("tris", k.tris as f64)?.clamp(0., 300_000.) as u32;
    if r.tris < k.least {
        anyhow::bail!("beast({:?}) `tris` is {} at least; for fewer, done(lods=[.3]) thins the whole", k.name, k.least);
    }
    r.seed = b.uint("seed", 1, 0)?;
    Ok(r)
}

/// Its bones as the recipe's own.
pub fn bones(r: &LifeRecipe, span: &Span) -> anyhow::Result<Vec<BoneRecipe>> {
    Ok(r.bones().map_err(|e| anyhow::anyhow!(e))?.into_iter().map(|(name, parent, at)| BoneRecipe { name, parent, at: Spot::At(at.map(|x| x as f64)), rot: [0.; 3], socket: false, span: span.clone() }).collect())
}

/// How it is painted: `tex.body(f, coat="gull", eyes=...)`.
pub fn looks<'v>(b: &Bound<'v>, r: &LifeRecipe, heap: Heap<'v>) -> anyhow::Result<Looks> {
    let other = ["skin", "hair", "lips", "brows", "blush", "stubble", "freckles", "scalp", "under", "top", "pattern", "nose", "mane", "horn", "marks"];
    if let Some(n) = other.iter().find(|n| b.get(n).is_some()) {
        anyhow::bail!("body() has no `{n}` for a {}; it has coat, eyes, rough, seed", r.kind);
    }
    let coats = r.kind().coats;
    let coat = match b.get("coat") {
        None => None,
        Some(v) => Some(match v.unpack_str().filter(|s| !s.starts_with('#')) {
            Some(s) if coats.contains(&s) => Ok(s.to_string()),
            Some(s) => return Err(anyhow::anyhow!("body() has no coat {s:?} for a {}; there are {}, or a colour like \"#8a5a30\"", r.kind, coats.join(", "))),
            None => Err(color(v, heap, "body() `coat`")?),
        }),
    };
    let rough = b.get("rough").map(|_| b.f64("rough", 0.5)).transpose()?;
    if let Some(x) = rough.filter(|x| !(0. ..=1.).contains(x)) { anyhow::bail!("body() `rough` is from 0 to 1, not {x}") }
    Ok(Looks { coat, eyes: b.get("eyes").map(|v| color(v, heap, "body() `eyes`")).transpose()?, rough, seed: b.uint("seed", 1, 0)? })
}
