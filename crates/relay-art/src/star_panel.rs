//! `f.panel(...)` and `f.cord(...)`: pieces laid on a body inside an outline, or along a line.

use crate::recipe::*;
use crate::star_lines::{other, place, through, Look, Read};
use crate::starlib::*;
use starlark::values::{Heap, Value};

/// A line through places, its corners where a place ends in "!"; back to where it began when `round`.
pub fn drawn(f: &FigureRecipe, places: &[String], round: bool, what: &str) -> anyhow::Result<Vec<(Look, bool)>> {
    let mut all: Vec<(Read, bool)> = places.iter().map(|s| { let (s, corner) = s.strip_suffix('!').map_or((s.as_str(), false), |s| (s, true)); Ok((place(&f.bones, s, 0)?, corner)) }).collect::<anyhow::Result<_>>()?;
    if all.len() < if round { 3 } else { 2 } { anyhow::bail!("{what} goes through {} places or more", if round { "three" } else { "two" }) }
    if !round || all.iter().any(|p| p.1) {
        // From corner to corner, each stretch smooth by itself.
        if round {
            let k = all.iter().position(|p| p.1).unwrap_or(0);
            all.rotate_left(k);
            all.push(all[0]);
        }
        let ends: Vec<usize> = (0..all.len()).filter(|i| all[*i].1 || *i == 0 || *i == all.len() - 1).collect();
        let mut out: Vec<(Look, bool)> = Vec::new();
        for w in ends.windows(2) {
            let run: Vec<Look> = through(&all[w[0]..=w[1]].iter().map(|p| p.0).collect::<Vec<_>>());
            if let Some(l) = out.last_mut() { l.1 = all[w[0]].1; }
            let skip = usize::from(!out.is_empty());
            out.extend(run.into_iter().map(|l| (l, false)).skip(skip));
        }
        if round { out[0].1 = true; if let Some(l) = out.last_mut() { l.1 = true } }
        return Ok(out);
    }
    // No corner: smooth where it closes too.
    let n = all.len();
    let past: Vec<Read> = (0..n + 5).map(|i| all[(i + n - 2) % n].0).collect();
    let whole = through(&past);
    // The two stretches before the first place and after the last were only there to lead in and out.
    let counts: Vec<usize> = (0..past.len() - 1).map(|i| through(&past[i..=i + 1]).len() - 1).collect();
    let (a, b) = (counts[..2].iter().sum::<usize>(), counts[..2 + n].iter().sum::<usize>());
    Ok(whole[a..=b.min(whole.len() - 1)].iter().map(|l| (*l, false)).collect())
}

/// Lines as f.line(), f.ring() and f.seams() give them, or one line's places.
pub fn lines<'v>(f: &FigureRecipe, v: Value<'v>, heap: Heap<'v>, round: bool, what: &str) -> anyhow::Result<Vec<Vec<(Look, bool)>>> {
    if let Some(s) = v.unpack_str() { anyhow::bail!("{what} is a list of places, or lines of f.line(), f.ring() or f.seams(), not {s:?}") }
    let items = list(v, heap, what)?;
    if items.iter().all(|i| i.unpack_str().is_some()) {
        let places: Vec<String> = items.iter().filter_map(|i| i.unpack_str().map(str::to_string)).collect();
        return Ok(vec![drawn(f, &places, round, what)?]);
    }
    let way = crate::star_tex::lines(v, heap, what)?;
    way.0.into_iter().map(|l| l.into_iter().map(|p| match p {
        crate::tex::way::On::Out(a, d) => Ok(([a[0], a[1], a[2], d[0], d[1], d[2]], false)),
        crate::tex::way::On::Near(p) => anyhow::bail!("{what}: {p:?} says no way out of the body; name a place of it, such as \"spine_03@20\""),
    }).collect()).collect()
}

fn within(v: f64, from: f64, to: f64, what: &str) -> anyhow::Result<f64> {
    if (from..=to).contains(&v) { Ok(v) } else { anyhow::bail!("{what} is in metres, {from} to {to}, not {v}") }
}

fn across(l: &[(Look, bool)]) -> Vec<(Look, bool)> {
    other(&l.iter().map(|p| p.0).collect::<Vec<_>>()).into_iter().zip(l).map(|(a, b)| (a, b.1)).collect()
}

fn on(b: &Bound<'_>) -> anyhow::Result<Option<String>> {
    b.get("on").filter(|v| !v.is_none()).map(|_| b.string("on", "")).transpose()
}

pub fn panel<'v>(f: &FigureRecipe, b: &Bound<'v>, heap: Heap<'v>, span: &Span) -> anyhow::Result<Vec<PanelRecipe>> {
    let what = "panel() `outline`";
    let outline = lines(f, b.get("outline").expect("required"), heap, true, what)?;
    let trim = b.get("trim").filter(|v| !v.is_none()).map(|_| b.string("trim", "")).transpose()?;
    let thick = within(b.f64("thick", 0.0025)?, 0.0003, 0.05, "panel() `thick`")?;
    let rim = within(b.f64("rim", if trim.is_some() { 0.004 } else { 0. })?, 0., 0.03, "panel() `rim`")?;
    let (layers, step) = (b.uint("layers", 1, 1)?, within(b.f64("step", 0.012)?, 0.001, 0.2, "panel() `step`")?);
    if layers > 8 { anyhow::bail!("panel() `layers` is 8 at most") }
    let one = PanelRecipe { on: on(b)?, name: b.string("name", "")?, mat: b.string("mat", "")?, trim, outline, along: None, inset: within(b.f64("inset", 0.)?, 0., 0.3, "panel() `inset`")?, out: b.f64("out", 0.0005)?, thick, rim, stiff: b.f64("stiff", 0.5)?, fine: within(b.f64("fine", 0.007)?, 0.002, 0.05, "panel() `fine`")?, span: span.clone() };
    let sides: Vec<PanelRecipe> = if b.bool("both", false)? { vec![PanelRecipe { name: format!("{}_l", one.name), ..one.clone() }, PanelRecipe { name: format!("{}_r", one.name), outline: one.outline.iter().map(|l| across(l)).collect(), ..one }] } else { vec![one] };
    Ok(sides.into_iter().flat_map(|p| (0..layers).map(move |k| PanelRecipe { name: if k == 0 { p.name.clone() } else { format!("{}_{}", p.name, k + 1) }, inset: p.inset + step * k as f64, ..p.clone() })).collect())
}

pub fn cord<'v>(f: &FigureRecipe, b: &Bound<'v>, heap: Heap<'v>, span: &Span) -> anyhow::Result<Vec<PanelRecipe>> {
    let wide = within(b.f64("wide", 0.005)?, 0.001, 0.08, "cord() `wide`")?;
    let high = within(b.f64("high", wide * 0.5)?, 0.0003, 0.03, "cord() `high`")?;
    let fine = within(b.f64("fine", (wide * 1.4).clamp(0.004, 0.012))?, 0.002, 0.05, "cord() `fine`")?;
    let mat = b.string("mat", "")?;
    let mut all = lines(f, b.get("lines").expect("required"), heap, false, "cord() `lines`")?;
    if b.bool("both", false)? { all = all.into_iter().flat_map(|l| [across(&l), l]).collect() }
    let solid = on(b)?;
    // Each by itself: two that cross lie one over the other.
    Ok(all.into_iter().map(|l| PanelRecipe { on: solid.clone(), name: format!("{mat}_cord"), mat: mat.clone(), trim: None, outline: vec![l], along: Some(wide), inset: 0., out: 0., thick: high, rim: 0., stiff: 0.2, fine, span: span.clone() }).collect())
}
