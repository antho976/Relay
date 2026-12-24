//! Flesh and skin on a body, asked for in a line: `f.fat(...)`. Read here, made in [`crate::rig::human`].

use crate::recipe::{FigureRecipe, Span};
use crate::rig::human::fat::{Fat, Lobe, PLACES};
use crate::starlib::*;
use starlark::values::Heap;

fn share(b: &Bound, n: &str, usual: f64, hi: f64) -> anyhow::Result<f64> {
    let v = b.f64(n, usual)?;
    if (0.0..=hi).contains(&v) { Ok(v) } else { anyhow::bail!("{}() `{n}` is from 0 to {hi} ({usual} is the usual), not {v}", b.fname) }
}

/// Every name in a string or a list of them.
pub(crate) fn names<'v>(b: &Bound<'v>, n: &str, usual: &str, heap: Heap<'v>) -> anyhow::Result<Vec<String>> {
    Ok(match b.get(n) {
        None => vec![usual.to_string()],
        Some(v) => match v.unpack_str() {
            Some(s) => vec![s.to_string()],
            None => list(v, heap, &b.what(n))?.into_iter().map(|x| x.unpack_str().map(str::to_string).ok_or_else(|| anyhow::anyhow!("{} is a place or a list of them, not `{}`", b.what(n), x))).collect::<anyhow::Result<_>>()?,
        },
    })
}

/// What a human() body is made without.
pub(crate) fn without<'v>(b: &Bound<'v>, heap: Heap<'v>) -> anyhow::Result<Vec<String>> {
    use crate::rig::human::build::PARTS;
    if b.get("without").is_none() { return Ok(Vec::new()) }
    let mut all = names(b, "without", "", heap)?;
    for w in &all {
        if !PARTS.contains(&w.as_str()) { anyhow::bail!("human() can be made without {}, not without {w:?}: \"trunk\" leaves its legs alone, for another body to stand on", PARTS.join(", ")) }
    }
    all.sort();
    all.dedup();
    Ok(all)
}

pub(crate) fn fat<'v>(f: &mut FigureRecipe, b: &Bound<'v>, heap: Heap<'v>, span: &Span) -> anyhow::Result<()> {
    let at = names(b, "at", "all", heap)?;
    let (much, sag) = (share(b, "much", 1., 2.)?, share(b, "sag", 0.5, 1.)?);
    let folds = match b.get("folds") { Some(_) => { let n = b.uint("folds", 2, 1)?; if n > 5 { anyhow::bail!("fat() `folds` is 1 to 5 rolls, not {n}") } Some(n) } None => None };
    let wide = b.f64("wide", 0.)?;
    let drop = b.f64("drop", 0.)?;
    let both = b.bool("both", true)?;
    let tall = match &f.human { Some(h) => h.height, None => anyhow::bail!("fat() lies on a human() body: call that first (on a grown body, more cap() and egg() are its flesh)") };
    let mut all = Vec::new();
    for at in at {
        let mut one = Fat { at: at.clone(), much, sag, folds, lobe: None, span: span.clone() };
        if at != "all" && !PLACES.contains(&at.as_str()) {
            // A place on a bone has what no name has.
            if !at.contains([':', '@', '+']) && !f.bones.iter().any(|b| b.name == at) {
                match nearest(&at, &PLACES) {
                    Some(n) => anyhow::bail!("fat() has no place {at:?}; did you mean {n:?}?"),
                    None => anyhow::bail!("fat() has no place {at:?}; there are all, {}, and any place on a bone, \"spine_03:.5@70\"", PLACES.join(", ")),
                }
            }
            let from = crate::star_lines::look(&f.bones, &at)?;
            let wide = if wide > 0. { wide } else { 0.10 * tall / 1.8 };
            if wide > tall * 0.5 { anyhow::bail!("fat() `wide` is in metres: {wide} is over half as wide as the body is tall") }
            let drop = if drop > 0. { drop } else { wide * (0.35 + 0.5 * sag) };
            if drop > tall * 0.5 { anyhow::bail!("fat() `drop` is in metres: {drop} is over half the body's height") }
            if !both && (from[0].abs() > 1e-4 || from[3].abs() > 1e-3) { anyhow::bail!("fat() on one side alone cannot be: a human() body's skin is one half and its mirror") }
            // The half that is made is the left one.
            let from = if from[0] < 0. { [-from[0], from[1], from[2], -from[3], from[4], from[5]] } else { from };
            one.at.clear();
            one.lobe = Some(Lobe { from, wide, drop, both: from[0].abs() > 1e-4 || from[3].abs() > 1e-3 });
        }
        all.push(one);
    }
    if let Some(h) = &mut f.human { h.fat.extend(all) }
    Ok(())
}

/// `f.skin(...)`: one kind, or a list of them that share the rest.
pub(crate) fn skin<'v>(f: &mut FigureRecipe, b: &Bound<'v>, heap: Heap<'v>, span: crate::recipe::Span) -> anyhow::Result<()> {
    if b.get("kind").is_none() { return skin_of(f, b, heap, span, None) }
    names(b, "kind", "", heap)?.into_iter().try_for_each(|k| skin_of(f, b, heap, span.clone(), Some(k)))
}

fn skin_of<'v>(f: &mut FigureRecipe, b: &Bound<'v>, heap: Heap<'v>, span: crate::recipe::Span, kind: Option<String>) -> anyhow::Result<()> {
    use crate::hide::{is_one, places::WORDS, HideRecipe, KINDS};
    if let Some(k) = &kind {
        if !KINDS.contains(&k.as_str()) {
            match nearest(k, &KINDS) {
                Some(n) => anyhow::bail!("skin() has no kind {k:?}; did you mean {n:?}?"),
                None => anyhow::bail!("skin() has no kind {k:?}; there are {}", KINDS.join(", ")),
            }
        }
    }
    let one = kind.as_deref().is_some_and(is_one);
    if one && b.get("at").is_none() { anyhow::bail!("skin({:?}) is at one place: at=\"spine_03:.5@30\", a bone, how far along it and how far round, or a word such as \"back\"", kind.unwrap_or_default()) }
    let at = names(b, "at", "all", heap)?;
    for a in &at {
        if !WORDS.contains(&a.as_str()) && !a.contains([':', '@', '+']) && !f.bones.iter().any(|b| b.name == *a) && (f.human.is_some() || !f.bones.is_empty()) {
            match nearest(a, &WORDS) {
                Some(n) => anyhow::bail!("skin() has no place {a:?}; did you mean {n:?}?"),
                None => anyhow::bail!("skin() has no place {a:?}; there are {}, and any place on a bone, \"spine_03:.5@70\"", WORDS.join(", ")),
            }
        }
    }
    let metres = |n: &str, hi: f64| -> anyhow::Result<Option<f64>> {
        b.get(n).map(|_| b.f64(n, 0.)).transpose()?.map(|v| if v > 1e-4 && v <= hi { Ok(v) } else { anyhow::bail!("skin() `{n}` is in metres, over 0 and up to {hi}, not {v}") }).transpose()
    };
    let some = |n: &str, hi: f64| b.get(n).map(|_| share(b, n, 1., hi)).transpose();
    if kind.is_some() { for n in ["age", "pores", "wrinkles", "veins"] { if b.get(n).is_some() { anyhow::bail!("skin() `{n}` is of the whole skin: say it in a call of its own, f.skin({n}=...)") } } }
    else { for n in ["at", "much", "size", "reach", "long", "turn", "both"] { if b.get(n).is_some() { anyhow::bail!("skin() `{n}` needs a kind, the first argument: {}", KINDS.join(", ")) } } }
    let age = b.get("age").map(|_| b.f64("age", 30.)).transpose()?;
    if let Some(a) = age.filter(|a| !(5. ..=95.).contains(a)) { anyhow::bail!("skin() `age` is in years, 5 to 95, not {a}") }
    f.hides.push(HideRecipe { much: share(b, "much", 0.5, 1.)?, size: metres("size", 2.)?, reach: metres("reach", 3.)?, long: metres("long", 3.)?, turn: b.f64("turn", 0.)?, both: b.bool("both", false)?, seed: b.uint("seed", 1, 0)?, age, pores: some("pores", 3.)?, wrinkles: some("wrinkles", 3.)?, veins: some("veins", 1.)?, on: if b.get("on").is_some() { names(b, "on", "", heap)? } else { Vec::new() }, kind, at, span });
    Ok(())
}

/// `f.ink(...)`.
pub(crate) fn ink<'v>(f: &mut FigureRecipe, b: &Bound<'v>, heap: Heap<'v>, span: crate::recipe::Span) -> anyhow::Result<()> {
    use crate::hide::{ink::{InkRecipe, What, KINDS}, motifs::{BANDS, FACES, FLAT}, places::WORDS};
    let words = || FLAT.iter().chain(&BANDS).chain(&FACES).copied().filter(|w| *w != "runes").collect::<Vec<_>>();
    let what = match (b.get("what"), b.get("text")) {
        (Some(_), Some(_)) => anyhow::bail!("ink() draws a word, an SVG path or text=, not two of them in one call"),
        (None, None) => anyhow::bail!("ink() needs what to draw: one of {}, an SVG path, or text=\"...\"", words().join(", ")),
        (None, Some(_)) => {
            let (text, font) = (b.string("text", "")?, b.string("font", "serif")?);
            if text.chars().count() > 400 { anyhow::bail!("ink() `text` has {} letters; no skin takes more than 400 in one drawing", text.chars().count()) }
            if !crate::model::text::FONTS.contains(&font.as_str()) { anyhow::bail!("ink() has no font {font:?}; there are {}", crate::model::text::FONTS.join(", ")) }
            What::Text { text, font }
        }
        (Some(_), None) => {
            let w = b.string("what", "")?;
            if w.starts_with(['M', 'm']) && w.contains(|c: char| c.is_ascii_digit()) {
                if w.len() > 200_000 { anyhow::bail!("ink() is given an SVG path of {} characters; 200000 is the most: draw it plainer", w.len()) }
                What::Path(w)
            } else if words().contains(&w.as_str()) { What::Named(w) }
            else { match nearest(&w, &words()) {
                Some(n) => anyhow::bail!("ink() has no drawing {w:?}; did you mean {n:?}?"),
                None => anyhow::bail!("ink() has no drawing {w:?}; there are {}, an SVG path (\"M0 0 L...\") and text=\"...\"", words().join(", ")),
            } }
        }
    };
    let name = match &what { What::Named(n) => n.as_str(), _ => "" };
    let (band, on_face) = (BANDS.contains(&name), FACES.contains(&name));
    let kind = b.string("kind", if on_face { "paint" } else { "tattoo" })?;
    if !KINDS.contains(&kind.as_str()) { anyhow::bail!("ink() has no kind {kind:?}; there are {}", KINDS.join(", ")) }
    let at = if b.get("at").is_some() || on_face { b.string("at", "face")? } else { String::new() };
    if at.is_empty() { anyhow::bail!("ink({name:?}) needs a place: at=\"upperarm_l:.4@90\", a bone, how far along it and how far round, or a word such as \"back\"") }
    if on_face && at != "face" { anyhow::bail!("ink({name:?}) is laid by the features of a face: leave at= out") }
    if !WORDS.contains(&at.as_str()) && !at.contains([':', '@', '+']) && !f.bones.iter().any(|b| b.name == at) && (f.human.is_some() || !f.bones.is_empty()) {
        match nearest(&at, &WORDS) {
            Some(n) => anyhow::bail!("ink() has no place {at:?}; did you mean {n:?}?"),
            None => anyhow::bail!("ink() has no place {at:?}; there are {}, and any place on a bone, \"spine_03:.5@70\"", WORDS.join(", ")),
        }
    }
    let size = b.get("size").map(|_| b.f64("size", 0.)).transpose()?;
    if let Some(s) = size.filter(|s| !(0.004..=3.).contains(s)) { anyhow::bail!("ink() `size` is in metres along its longer side, 0.004 to 3, not {s}") }
    let turn = b.f64("turn", 0.)?;
    if !(-360. ..=360.).contains(&turn) { anyhow::bail!("ink() `turn` is in degrees, -360 to 360, not {turn}") }
    let color = match b.get("color") { Some(v) => Some(crate::star_tex::color(v, heap, "ink() `color`")?), None => None };
    let round = b.bool("round", band)?;
    if band && !round { anyhow::bail!("ink({name:?}) is a band and goes round the limb: round=False is for the others") }
    let on = if b.get("on").is_some() { names(b, "on", "", heap)? } else { Vec::new() };
    f.inks.push(InkRecipe { what, at, kind, size, turn, round, color, much: share(b, "much", 1., 1.)?, worn: share(b, "worn", 0.25, 1.)?, glow: share(b, "glow", 0., 5.)?, both: b.bool("both", false)?, seed: b.uint("seed", 1, 0)?, on, span });
    Ok(())
}

/// `f.stain(...)`: one kind, or a list of them that share the rest.
pub(crate) fn stain<'v>(f: &mut FigureRecipe, b: &Bound<'v>, heap: Heap<'v>, span: crate::recipe::Span) -> anyhow::Result<()> {
    names(b, "kind", "", heap)?.into_iter().try_for_each(|k| stain_of(f, b, heap, span.clone(), k))
}

fn stain_of<'v>(f: &mut FigureRecipe, b: &Bound<'v>, heap: Heap<'v>, span: crate::recipe::Span, kind: String) -> anyhow::Result<()> {
    use crate::hide::{places::WORDS, stain::{usual_place, StainRecipe, KINDS}};
    if !KINDS.contains(&kind.as_str()) {
        match nearest(&kind, &KINDS) {
            Some(n) => anyhow::bail!("stain() has no kind {kind:?}; did you mean {n:?}?"),
            None => anyhow::bail!("stain() has no kind {kind:?}; there are {}. Any other liquid is one of them with color=", KINDS.join(", ")),
        }
    }
    let at = names(b, "at", usual_place(&kind), heap)?;
    if at.is_empty() || at.iter().any(String::is_empty) { anyhow::bail!("stain({kind:?}) needs a place: at=\"chest\", a list of words, or \"spine_04:.5@20\" with reach= in metres") }
    for a in &at {
        if !WORDS.contains(&a.as_str()) && !a.contains([':', '@', '+']) && !f.bones.iter().any(|b| b.name == *a) && (f.human.is_some() || !f.bones.is_empty()) {
            match nearest(a, &WORDS) {
                Some(n) => anyhow::bail!("stain() has no place {a:?}; did you mean {n:?}?"),
                None => anyhow::bail!("stain() has no place {a:?}; there are {}, and any place on a bone, \"spine_03:.5@70\"", WORDS.join(", ")),
            }
        }
    }
    let reach = b.get("reach").map(|_| b.f64("reach", 0.)).transpose()?;
    if let Some(r) = reach.filter(|r| !(*r > 1e-3 && *r <= 5.)) { anyhow::bail!("stain() `reach` is in metres round the place, up to 5, not {r}") }
    let size = b.f64("size", 1.)?;
    if !(0.2..=8.).contains(&size) { anyhow::bail!("stain() `size` is how large its drops are beside the usual, 0.2 to 8, not {size}") }
    let color = match b.get("color") { Some(v) => Some(crate::star_tex::color(v, heap, "stain() `color`")?), None => None };
    if color.is_some() && matches!(kind.as_str(), "wet" | "sweat" | "dead") { anyhow::bail!("stain({kind:?}) has no color of its own; \"soaked\" with color= is a coloured liquid") }
    f.stains.push(StainRecipe { much: share(b, "much", 0.5, 1.)?, dry: share(b, "dry", if kind == "mud" { 0.6 } else { 0.35 }, 1.)?, turn: b.get("turn").map(|_| b.f64("turn", 0.)).transpose()?, both: b.bool("both", false)?, seed: b.uint("seed", 1, 0)?, on: if b.get("on").is_some() { names(b, "on", "", heap)? } else { Vec::new() }, kind, at, reach, color, size, span });
    Ok(())
}

/// A place for what is put on or into a skin: on a bone, so far along it and so far round.
fn placed(f: &FigureRecipe, b: &Bound) -> anyhow::Result<String> {
    let at = b.string("at", "")?;
    if f.human.is_none() && f.lumps.is_empty() && f.base.is_none() { anyhow::bail!("{}() needs a body: call it after human(), cap() and egg(), or base()", b.fname) }
    if !crate::rig::graft::placed(&at) { anyhow::bail!("{}() `at` is a place on the skin, \"spine_03:.5@30\": a bone, how far along it, and the degrees round it (0 its front, 90 its outer side){}, not {at:?}", b.fname, if b.fname == "horn" { ", or \"brow\", \"temples\", \"crown\", \"hands\", \"feet\"" } else { "" }) }
    // With its own bones a name that is none is told here, where the recipe says it.
    if f.base.is_none() { crate::star_lines::look(&f.bones, &at)?; }
    Ok(at)
}

/// Metres up to `hi`; 0 when it is left out.
fn metres(b: &Bound, n: &str, hi: f64) -> anyhow::Result<f64> {
    if b.get(n).is_none() { return Ok(0.) }
    let v = b.f64(n, 0.)?;
    if v > 0. && v <= hi { Ok(v) } else { anyhow::bail!("{}() `{n}` is in metres, over 0 and up to {hi}, not {v}", b.fname) }
}

fn degrees(b: &Bound, n: &str, usual: f64, hi: f64) -> anyhow::Result<f64> {
    let v = b.f64(n, usual)?;
    if v.abs() <= hi { Ok(v) } else { anyhow::bail!("{}() `{n}` is in degrees, up to {hi}, not {v}", b.fname) }
}

fn number(b: &Bound, n: &'static str, usual: u32, hi: u32) -> anyhow::Result<u32> {
    let v = b.uint(n, usual, 0)?;
    if v <= hi { Ok(v) } else { anyhow::bail!("{}() `{n}` is up to {hi}, not {v}", b.fname) }
}

pub(crate) fn maw(f: &mut FigureRecipe, b: &Bound, span: crate::recipe::Span) -> anyhow::Result<()> {
    use crate::rig::graft::{maw::Maw, Graft, What};
    let at = placed(f, b)?;
    let m = Maw {
        wide: metres(b, "wide", 5.)?, high: metres(b, "high", 5.)?, deep: metres(b, "deep", 5.)?, turn: degrees(b, "turn", 0., 360.)?, lip: metres(b, "lip", 0.2)?,
        teeth: number(b, "teeth", 26, 120)?, rows: number(b, "rows", 1, 4)?, long: metres(b, "long", 1.)?, bend: degrees(b, "bend", 48., 170.)?, uneven: share(b, "uneven", 0.5, 1.)?, missing: share(b, "missing", 0.06, 1.)?,
        tongue: metres(b, "tongue", 3.)?, flesh: b.string("flesh", "Flesh")?, fang: b.string("fang", "Fang")?,
    };
    let (both, seed, drawn) = (b.bool("both", false)?, b.uint("seed", 1, 0)?, share(b, "drawn", 0.6, 1.)?);
    // The skin round it is creased toward it, as round any hole in one.
    if drawn > 0. {
        let half = |w: f64| (w > 0.).then_some(w * 0.5);
        f.hides.push(crate::hide::HideRecipe { size: half(m.wide.max(m.high)), ..crate::hide::HideRecipe::one("drawn", &at, drawn, both, seed, span.clone()) });
    }
    f.grafts.push(Graft { at, both, seed, what: What::Maw(m), span });
    Ok(())
}

pub(crate) fn eye(f: &mut FigureRecipe, b: &Bound, span: crate::recipe::Span) -> anyhow::Result<()> {
    use crate::rig::graft::{eye::Eye, Graft, What};
    let at = placed(f, b)?;
    let e = Eye { size: metres(b, "size", 0.6)?, open: share(b, "open", 0.75, 1.)?, sunk: share(b, "sunk", 0.35, 1.)?, turn: degrees(b, "turn", 0., 360.)?, ball: b.string("ball", "Eyeball")?, flesh: b.string("flesh", "Flesh")? };
    f.grafts.push(Graft { at, both: b.bool("both", false)?, seed: b.uint("seed", 1, 0)?, what: What::Eye(e), span });
    Ok(())
}

pub(crate) fn crust<'v>(f: &mut FigureRecipe, b: &Bound<'v>, heap: Heap<'v>, span: crate::recipe::Span) -> anyhow::Result<()> {
    use crate::hide::places::WORDS;
    use crate::rig::graft::{crust::{kind, Crust, KINDS}, Graft, What};
    if f.human.is_none() && f.lumps.is_empty() && f.base.is_none() { anyhow::bail!("crust() needs a body: call it after human(), cap() and egg(), or base()") }
    let k = b.string("kind", "plates")?;
    let all = KINDS.map(|k| k.name);
    let Some(usual) = kind(&k) else {
        match nearest(&k, &all) { Some(n) => anyhow::bail!("crust() has no kind {k:?}; did you mean {n:?}?"), None => anyhow::bail!("crust() has no kind {k:?}; there are {}", all.join(", ")) }
    };
    if b.get("at").is_none() { anyhow::bail!("crust() needs a place or a list of them: at=[\"shoulders\", \"elbows\", \"head:.6@0\"]") }
    let tall = f.human.as_ref().map_or(1., |h| h.height / 1.8);
    let or = |v: f64, d: f64| if v > 0. { v } else { d };
    let size = or(metres(b, "size", 0.5)?, usual.size * tall);
    if size < 0.004 * tall { anyhow::bail!("crust() `size` is metres across a plate: {size} is as fine as sand; bumps that small are f.skin(\"warts\")") }
    let thick = or(metres(b, "thick", 0.2)?, usual.thick * size / usual.size);
    if thick > size { anyhow::bail!("crust() `thick` is {thick:.3} m on plates {size:.3} m across: up to as thick as they are wide; for what stands out further say spikes= and long=") }
    let c = Crust {
        kind: k, much: share(b, "much", 0.5, 1.)?, size, thick, spikes: share(b, "spikes", if usual.name == "plates" { 0.3 } else { 0. }, 1.)?, long: or(metres(b, "long", 1.)?, 0.085 * tall),
        reach: or(metres(b, "reach", 3.)?, 0.10 * tall), color: match b.get("color") { Some(v) => Some(crate::star_tex::color(v, heap, "crust() `color`")?), None => None }, mat: b.string("mat", "Bone")?,
    };
    let (both, seed) = (b.bool("both", false)?, b.uint("seed", 1, 0)?);
    for at in names(b, "at", "", heap)? {
        if !WORDS.contains(&at.as_str()) {
            if !crate::rig::graft::placed(&at) {
                match nearest(&at, &WORDS) {
                    Some(n) => anyhow::bail!("crust() has no place {at:?}; did you mean {n:?}?"),
                    None => anyhow::bail!("crust() has no place {at:?}; there are {}, and any place on a bone, \"spine_03:.5@70\"", WORDS.join(", ")),
                }
            }
            if f.base.is_none() { crate::star_lines::look(&f.bones, &at)?; }
        }
        f.grafts.push(Graft { at, both, seed, what: What::Crust(c.clone()), span: span.clone() });
    }
    Ok(())
}

pub(crate) fn horn(f: &mut FigureRecipe, b: &Bound, span: crate::recipe::Span) -> anyhow::Result<()> {
    use crate::rig::graft::{horn::{kind, Horn, KINDS}, Graft, What};
    let k = b.string("kind", "horn")?;
    let all = KINDS.map(|k| k.0);
    let Some(&(_, long, thick, bend, lean)) = kind(&k) else {
        match nearest(&k, &all) { Some(n) => anyhow::bail!("horn() has no kind {k:?}; did you mean {n:?}?"), None => anyhow::bail!("horn() has no kind {k:?}; there are {}", all.join(", ")) }
    };
    let tips = matches!(b.string("at", "")?.as_str(), "hands" | "feet");
    let head = crate::rig::graft::horn::on_head(&b.string("at", "")?);
    let at = if tips || head { b.string("at", "")? } else { placed(f, b)? };
    let tall = f.human.as_ref().map_or(1., |h| h.height / 1.8);
    let or = |v: f64, d: f64| if v > 0. { v } else { d * tall };
    let long = or(metres(b, "long", 5.)?, long);
    // A longer one is a thicker one.
    let thick = or(metres(b, "thick", 1.)?, thick * (long / (kind(&k).map_or(long, |k| k.1) * tall)).powf(0.7));
    if thick > long * 1.5 { anyhow::bail!("horn() `thick` is {thick:.3} m across at the root and it is only {long:.3} m long: that is a wart, f.skin(\"warts\")") }
    let to = b.get("to").map(|_| b.string("to", "")).transpose()?;
    let many = number(b, "many", if to.is_some() { 7 } else { 1 }, 200)?;
    if many > 1 && to.is_none() && !tips { anyhow::bail!("horn() `many` stand in a row from `at` to another place: say that too, to=\"spine_05:.5@180\"") }
    if let Some(t) = &to { if !crate::rig::graft::placed(t) { anyhow::bail!("horn() `to` is a place on the skin as `at` is, \"spine_05:.5@180\", not {t:?}") } }
    let h = Horn { long, thick, bend: degrees(b, "bend", bend, 700.)?, turn: degrees(b, "turn", if tips { 180. } else { 0. }, 360.)?, lean: degrees(b, "lean", if tips { 0. } else { lean }, 85.)?, to, many, uneven: share(b, "uneven", if many > 1 { 0.35 } else { 0. }, 1.)?, mat: b.string("mat", "Horn")?, kind: k };
    f.grafts.push(Graft { at, both: b.bool("both", tips || head)?, seed: b.uint("seed", 1, 0)?, what: What::Horn(h), span });
    Ok(())
}
