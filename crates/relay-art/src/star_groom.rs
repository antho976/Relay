//! `f.groom(...)`: hair as strands, read here and grown in [`crate::groom`].

use crate::groom::head::PLACES;
use crate::groom::style::{of, Comb, Knot, Style, HAIR, OTHER};
use crate::groom::{GroomRecipe, Look};
use crate::recipe::{FigureRecipe, Span};
use crate::starlib::*;
use relay_mesh::math::V3;
use starlark::values::{Heap, Value};

pub const N: &[&str] = &[
    "kind", "color", "tip", "root", "streaks", "gray", "glow", "wet", "shine", "vary", "length", "thick", "high", "part", "back", "wave", "curl", "clump", "frizz", "layers", "cut", "fringe", "wisps", "stand", "knot", "tied", "under",
    "where", "on", "lines", "reach", "way", "wind", "float", "mat", "seed", "tris",
];

/// The heights a cut may be asked for by, in the head's centimetres.
const CUTS: [(&str, f32); 6] = [("ear", -2.5), ("jaw", -7.2), ("chin", -9.6), ("neck", -13.5), ("shoulder", -20.), ("chest", -33.)];

/// A colour, linear.
fn color<'v>(v: Value<'v>, heap: Heap<'v>, what: &str) -> anyhow::Result<V3> {
    crate::star_tex::color(v, heap, what).map(|c| c.map(|x| x as f32))
}

/// A colour alone, or with a number beside it.
fn with<'v>(b: &Bound<'v>, name: &str, usual: f32, (lo, hi): (f64, f64), heap: Heap<'v>) -> anyhow::Result<Option<(V3, f32)>> {
    let Some(v) = b.get(name) else { return Ok(None) };
    let what = b.what(name);
    if v.unpack_str().is_some() { return Ok(Some((color(v, heap, &what)?, usual))) }
    let pair = list(v, heap, &what)?;
    let [c, n] = pair[..] else { anyhow::bail!("{what} is a colour, or a colour and a number from {lo} to {hi}: (\"#8ff0ff\", {usual}), not `{v}`") };
    let n = num(n, &what)?;
    if !(lo..=hi).contains(&n) { anyhow::bail!("{what}: its number is from {lo} to {hi}, not {n}") }
    Ok(Some((color(c, heap, &what)?, n as f32)))
}

/// `furred`: it is asked of a beast, which has fur of its own.
pub fn groom<'v>(b: &Bound<'v>, heap: Heap<'v>, span: Span, furred: bool) -> anyhow::Result<GroomRecipe> {
    let kind = b.string("kind", if b.get("lines").is_some() { "long" } else { "" })?;
    let all: Vec<&str> = HAIR.iter().chain(&OTHER).copied().collect();
    let mut s: Style = of(&kind).ok_or_else(|| match nearest(&kind, &all) {
        Some(n) => anyhow::anyhow!("groom() has no kind {kind:?}; did you mean {n:?}?"),
        None => anyhow::anyhow!("groom() has no kind {kind:?}; on a head there are {}; and {}", HAIR.join(", "), OTHER.join(", ")),
    })?;
    let share = |n: &str| -> anyhow::Result<Option<f32>> { b.get(n).map(|v| { let v = num(v, &b.what(n))?; if (0. ..=1.).contains(&v) { Ok(v as f32) } else { anyhow::bail!("{} is from 0 to 1, not {v}", b.what(n)) } }).transpose() };
    let within = |n: &str, lo: f64, hi: f64, of: &str| -> anyhow::Result<Option<f32>> { b.get(n).map(|v| { let v = num(v, &b.what(n))?; if (lo..=hi).contains(&v) { Ok(v as f32) } else { anyhow::bail!("{} is {of}, {lo} to {hi}, not {v}", b.what(n)) } }).transpose() };
    let metres = [
        within("length", 0.0005, 20., "how long its longest hair is, metres")?, within("high", 0., 2., "how far it stands off the head, metres")?,
        within("knot", -1., 1., "how much higher than usual it is tied, metres")?, if b.get("cut").is_some_and(|v| v.unpack_bool().is_none() && v.unpack_str().is_none()) { within("cut", 0., 5., "metres below the middle of the head")? } else { None },
    ].map(|x| x.map(f64::from));
    if let Some(t) = within("thick", 0.02, 4., "times the usual")? {
        s.strands = (s.strands as f32 * t) as u32;
        s.high *= t.clamp(0.4, 1.6).sqrt();
        if s.strands == 0 { s.wide /= t.sqrt().max(0.3) }
    }
    if let Some(p) = within("part", -1., 1., "where the parting is, -1 its right ear to 1 its left")? {
        s.part = p * 5.5;
        if matches!(s.comb, Comb::Crown | Comb::Back) { s.comb = Comb::Part }
    }
    if let Some(x) = share("back")? { s.back = x * 1.4 }
    if let Some(w) = share("wave")? { s.wave = [1.5 * w, if s.wave[0] > 0. { s.wave[1].min(12.) } else { 8. }] }
    if let Some(c) = share("curl")? { s.curl = if c > 0. { [1.35 - 1.07 * c, 4.6 - 3.6 * c] } else { [0., 3.] }; if c > 0. { s.untidy = s.untidy.max(0.8) } }
    if let Some(c) = share("clump")? { s.clump = [c * 0.95, (0.3 + 0.7 * c) * c.min(0.2) * 5.] }
    if let Some(f) = share("frizz")? { (s.frizz, s.fly, s.stray) = (0.28 * f, 0.16 * f, s.stray.max(0.5 + f)) }
    if let Some(x) = share("layers")? { s.layers = x * 0.8 }
    if let Some(x) = share("wisps")? { s.wisps = x * 0.4 }
    if let Some(x) = share("stand")? { s.stand = x }
    if let Some(x) = share("under")? { s.under = x }
    if let Some(x) = share("tied")? { s.tied = x }
    if b.get("knot").or(b.get("tied")).is_some() && !matches!(s.comb, Comb::Knot(_)) {
        // Ropes too may be tied up behind.
        if s.rope <= 0. { anyhow::bail!("groom() `knot` and `tied` are of hair that is tied: ponytail, pigtails, bun, braid, braids, dreads, not {kind}") }
        s.comb = Comb::Knot(Knot::Tail);
    }
    match b.get("cut") {
        None => {}
        Some(v) if v.unpack_bool() == Some(false) => s.cut = 99.,
        Some(v) if v.unpack_str().is_some() => {
            let n = v.unpack_str().unwrap_or_default();
            let names = CUTS.map(|c| c.0);
            s.cut = CUTS.iter().find(|c| c.0 == n).map(|c| c.1).ok_or_else(|| anyhow::anyhow!("groom() `cut` is where it is cut off straight: {}, or metres below the middle of the head, not {n:?}{}", names.join(", "), nearest(n, &names).map_or(String::new(), |n| format!("; did you mean {n:?}?"))))?;
        }
        Some(_) => {}
    }
    match b.get("fringe").map(|v| v.unpack_bool()) {
        None | Some(Some(false)) => {}
        Some(Some(true)) => s.fringe = 6.2,
        Some(None) => s.fringe = share("fringe")?.unwrap_or(0.) * 7.5,
    }
    let mut look = Look { wet: share("wet")?.unwrap_or(if kind == "wet" { 0.85 } else { 0. }), gray: share("gray")?.unwrap_or(0.), shine: within("shine", 0., 3., "times the usual")?.unwrap_or(1.), vary: share("vary")?.unwrap_or(0.25), ..Look::default() };
    if look.wet > 0. && kind != "wet" {
        // Water draws strands together and takes the air out of them.
        let w = look.wet;
        s.clump = s.clump.map(|c| c + (0.92 - c) * w * (c < 0.92) as u32 as f32);
        s.from *= 1. - 0.8 * w;
        (s.high, s.frizz, s.fly, s.cling) = (s.high * (1. - 0.65 * w), s.frizz * (1. - 0.8 * w), s.fly * (1. - 0.6 * w), s.cling.max(0.9 * w));
        s.wave[0] *= 1. - 0.5 * w;
    }
    if let Some(v) = b.get("color") { (look.color, look.said) = (color(v, heap, "groom() `color`")?, true) }
    look.tip = b.get("tip").map(|v| color(v, heap, "groom() `tip`")).transpose()?;
    look.root = b.get("root").map(|v| color(v, heap, "groom() `root`")).transpose()?;
    look.streak = with(b, "streaks", 0.2, (0., 1.), heap)?;
    look.glow = with(b, "glow", 1., (0., 50.), heap)?;
    let places: Vec<String> = match b.get("where") {
        None => Vec::new(),
        Some(v) if v.unpack_str().is_some() => vec![v.unpack_str().unwrap_or_default().to_string()],
        Some(v) => list(v, heap, "groom() `where`")?.into_iter().map(|v| v.unpack_str().map(str::to_string).ok_or_else(|| anyhow::anyhow!("groom() `where` is names of parts of the head, not `{v}`"))).collect::<anyhow::Result<_>>()?,
    };
    for p in &places {
        if !PLACES.contains(&p.as_str()) { anyhow::bail!("groom() `where` has no part {p:?} of the head{}; there are {}", nearest(p, &PLACES).map_or(String::new(), |n| format!("; did you mean {n:?}?")), PLACES.join(", ")) }
    }
    let lines: Vec<Vec<V3>> = match b.get("lines") {
        None => Vec::new(),
        Some(v) => list(v, heap, "groom() `lines`")?.into_iter().map(|l| points3(l, heap, "groom() `lines`: each").map(|p| p.into_iter().map(|q| q.map(|x| x as f32)).collect())).collect::<anyhow::Result<_>>()?,
    };
    if b.get("lines").is_some() && (lines.is_empty() || lines.iter().any(|l| l.len() < 2)) { anyhow::bail!("groom() `lines` is a list of lines, each of two points and more from the root on: [[(0, -.1, 1.7), (.05, -.12, 1.5)]]") }
    let on = b.get("on").map(|_| b.string("on", "")).transpose()?;
    if s.strands == 0 && on.is_none() && !furred { anyhow::bail!("groom(\"fur\") needs on= the material it grows on: on=\"Collar\"") }
    let reach = within("reach", 0.001, 1., "how far round a drawn line hair goes by it, metres")?.unwrap_or(0.025) as f64;
    let wind = b.v3("wind", [0.; 3], heap)?;
    if wind.iter().map(|x| x * x).sum::<f64>().sqrt() > 60. { anyhow::bail!("groom() `wind` is metres a second, (3, 0, 0) a breeze and 15 a gale: {wind:?} is more than any") }
    Ok(GroomRecipe { mat: b.string("mat", if OTHER.contains(&kind.as_str()) { match kind.as_str() { "brows" => "Brows", "lashes" => "Lashes", "fur" => "Fur", "mane" => "Mane", _ => "Beard" } } else { "Hair" })?, kind, style: s, metres, look, on, places, lines, reach, way: b.v3("way", [0.; 3], heap)?, wind, float: b.bool("float", false)?, seed: b.uint("seed", 1, 0)?, tris: within("tris", 50., 200_000., "triangles of its strips in a game")?.map(|t| t as u32), usual: false, span })
}

/// The coat of a beast as strands, in place of its locks of solid mesh, and its mane with it unless that is asked for by itself.
pub fn coat(f: &mut FigureRecipe, g: GroomRecipe) {
    let Some(b) = &mut f.beast else { return };
    b.strands = true;
    f.grooms.retain(|x| !(x.usual && (x.kind == g.kind || g.kind == "fur")));
    if g.kind == "fur" && b.has_mane() && !f.grooms.iter().any(|x| x.kind == "mane") {
        f.grooms.push(GroomRecipe { kind: "mane".into(), mat: "Mane".into(), metres: [None; 4], ..g.clone() });
    } else if g.kind == "mane" { f.grooms.retain(|x| x.kind != "mane") }
    f.grooms.push(g);
}

/// The same, unasked, of one that is painted.
pub fn usual(f: &mut FigureRecipe) {
    if !f.beast.as_ref().is_some_and(|b| !b.strands && b.furred()) { return }
    let Some(style) = of("fur") else { return };
    let look = Look { shine: 1., vary: 0.25, ..Look::default() };
    coat(f, GroomRecipe { mat: "Fur".into(), kind: "fur".into(), style, metres: [None; 4], look, on: None, places: Vec::new(), lines: Vec::new(), reach: 0.025, way: [0.; 3], wind: [0.; 3], float: false, seed: 1, tris: None, usual: true, span: Span::default() });
}
