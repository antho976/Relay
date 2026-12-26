//! `cloth.*` in a recipe: cloth cut, laid on things, hung, blown up or worn, each a solid to put
//! in an asset with `a.add(cloth, mat)`. As everywhere, only what was asked is noted here;
//! [`crate::cloth`] lets it fall.

use crate::tex::words;
use crate::cloth::wear::{EDGES, KINDS};
use crate::recipe::{Cloth, Cut, CutOff, Fall, Hang, Pin, Shape, Solid, Trim, Wear};
use crate::star_figure::{body_of, spot};
use crate::star_solid::{shape_of, SolidValue};
use crate::starlib::*;
use relay_mesh::math::Xf;
use starlark::environment::GlobalsBuilder;
use starlark::eval::Evaluator;
use starlark::starlark_module;
use starlark::values::tuple::UnpackTuple;
use starlark::values::{Heap, Value, ValueLike};
use starlark_map::small_map::SmallMap;

/// What every cloth takes after its own options.
macro_rules! with_common {
    ($($n:literal),*) => {
        &[$($n,)* "fabric", "at", "rot", "on", "floor", "pin", "step", "t", "hem", "tris", "slack", "rumple", "seed", "stiff", "heavy", "friction", "gravity", "wind", "time", "layers", "m"]
    };
}

fn above(v: f64, what: &str) -> anyhow::Result<f64> {
    if v > 0. { Ok(v) } else { anyhow::bail!("{what} should be above zero, is {v}") }
}

fn fault(what: &str, v: f64, lo: f64, hi: f64) -> anyhow::Result<f64> {
    if (lo..=hi).contains(&v) { Ok(v) } else { anyhow::bail!("{what} is from {lo} to {hi}, not {v}") }
}

/// What it falls on or is worn on: solids and figures.
fn under<'v>(b: &Bound<'v>, eval: &Evaluator<'v, '_, '_>) -> anyhow::Result<Vec<Shape>> {
    let what = b.what("on");
    let one = |v: Value<'v>| match body_of(v, eval)? { Some(s) => Ok(s), None => shape_of(v, &what) };
    match b.get("on") {
        None => Ok(Vec::new()),
        Some(v) if v.downcast_ref::<SolidValue>().is_some() || body_of(v, eval)?.is_some() => Ok(vec![one(v)?]),
        Some(v) => list(v, eval.heap(), &what)?.into_iter().map(one).collect(),
    }
}

fn pins<'v>(b: &Bound<'v>, heap: Heap<'v>) -> anyhow::Result<Vec<Pin>> {
    let one = |v: Value<'v>| -> anyhow::Result<Pin> {
        if let Some(s) = v.unpack_str() {
            return Ok(Pin::Line(s.into()));
        }
        let l = list(v, heap, "`pin`")?;
        match l.len() {
            2 => Ok(Pin::Flat(vecn::<2>(v, heap, "`pin`")?)),
            3 => Ok(Pin::At(vecn::<3>(v, heap, "`pin`")?)),
            _ => anyhow::bail!("`pin` is a line (\"top\", \"corners\"), a place on the flat cloth (x, y), or one in space (x, y, z), or a list of them"),
        }
    };
    match b.get("pin") {
        None => Ok(Vec::new()),
        Some(v) if v.unpack_str().is_some() => Ok(vec![one(v)?]),
        // One pair or triple of numbers is one pin.
        Some(v) => {
            let l = list(v, heap, "`pin`")?;
            if l.first().is_some_and(|x| num(*x, "").is_ok()) { Ok(vec![one(v)?]) } else { l.into_iter().map(one).collect() }
        }
    }
}

/// The options every cloth takes, round its cut. `size`: how large it is, for the step.
fn cloth<'v>(b: &Bound<'v>, cut: Cut, step: f64, usual: &str, time: f64, eval: &Evaluator<'v, '_, '_>) -> anyhow::Result<SolidValue> {
    let heap = eval.heap();
    let name = b.string("fabric", usual)?;
    let Some((_, fabric, t)) = words::fabric(&name) else { anyhow::bail!("{}", words::no_fabric(&name, "")) };
    let mut fabric = *fabric;
    let stiff = above(b.f64("stiff", 1.)?, &b.what("stiff"))?;
    // Wrinkles at the seams make a pillow, and those at the elbows a sleeve: what is blown up or worn is of the softer kinds.
    fabric.bend *= stiff * match cut { Cut::Pillow { .. } => 0.1, Cut::Cushion { .. } => 0.25, Cut::Wear(_) => 0.4, Cut::Scarf(_) => 0.12, _ => 1. };
    fabric.shear *= stiff.sqrt();
    fabric.weight *= above(b.f64("heavy", 1.)?, &b.what("heavy"))?;
    let t = fault(&b.what("t"), b.f64("t", *t)?, 0., 0.05)?;
    let step = fault(&b.what("step"), b.f64("step", step)?, 0.002, 0.2)?;
    if b.get("rumple").is_some() && !matches!(cut, Cut::Rect { lay: None, .. } | Cut::Sheet { lay: None, .. }) {
        anyhow::bail!("rumple= is for cloth laid flat: cloth.rect or cloth.sheet without lay");
    }
    let closed = matches!(cut, Cut::Pillow { .. } | Cut::Cushion { .. });
    let placed = b.get("at").is_some() || b.get("rot").is_some() || b.get("m").is_some();
    // A turn with no place is a turn over what is under it, which is not known yet: it is where it says.
    let at = if placed || matches!(cut, Cut::Rect { lay: Some(_), .. } | Cut::Sheet { lay: Some(_), .. } | Cut::Curtain { .. } | Cut::Wear(_) | Cut::Hang(_) | Cut::Scarf(_)) { Some(b.place(heap)?) } else { None };
    let mut on = under(b, eval)?;
    let cut = match cut {
        Cut::Wear(w) => {
            if on.is_empty() {
                anyhow::bail!("say who wears it: on=f, a Figure or a solid");
            }
            if b.get("slack").is_some() || placed {
                anyhow::bail!("a garment is where its body is: it takes wide= and long= for slack, and no at, rot or m");
            }
            Cut::Wear(Box::new(Wear { on: on.remove(0), ..*w }))
        }
        c => c,
    };
    let floor = b.get("floor").map(|v| num(v, &b.what("floor"))).transpose()?;
    let mut pin = pins(b, heap)?;
    if let Cut::Hang(_) = cut {
        if on.is_empty() { anyhow::bail!("say who it hangs on: on=f, a Figure") }
        if placed { anyhow::bail!("it hangs where along= says: it takes no at, rot or m") }
        if pin.is_empty() { pin.push(Pin::Line("top".into())) }
    }
    if let Cut::Scarf(_) = cut {
        if on.is_empty() { anyhow::bail!("say who wears it: on=f, a Figure") }
        if placed { anyhow::bail!("it goes round= a bone: it takes no at, rot or m") }
    }
    // A cushion with nothing under it is blown up where it is.
    let floats = closed && on.is_empty() && floor.is_none() && pin.is_empty();
    let wind = b.v3("wind", [0.; 3], heap)?;
    if on.is_empty() && floor.is_none() && pin.is_empty() && !closed && !matches!(cut, Cut::Curtain { .. } | Cut::Wear(_)) {
        anyhow::bail!("nothing holds this cloth: give it things to fall on (on=[..] or floor=0) or a pin");
    }
    let fall = Fall {
        cut,
        fabric,
        step,
        at: if at.is_none() && on.is_empty() { Some(Xf::IDENTITY) } else { at },
        on,
        floor,
        pin,
        slack: fault(&b.what("slack"), b.f64("slack", 0.)?, -0.3, 1.)?,
        rumple: fault(&b.what("rumple"), b.f64("rumple", 0.)?, 0., 3.)?,
        seed: b.uint("seed", 1, 0)? as u64,
        friction: fault(&b.what("friction"), b.f64("friction", 0.5 + 1.2 * b.f64("rumple", 0.)?)?, 0., 5.)?,
        gravity: b.f64("gravity", if floats { 0. } else { 1. })?,
        wind,
        time: fault(&b.what("time"), b.f64("time", time)?, 0.1, 30.)?,
        gap: t / 2. + 0.0012 + step * 0.05,
        least: t / 2. + 0.0008,
        layers: b.bool("layers", true)?,
        quick: false,
    };
    let most = if matches!(fall.cut, Cut::Wear(_)) { 14000. } else { 0. };
    let c = Cloth { fall, t: if closed { 0. } else { t }, hem: b.f64("hem", 0.008)?.max(0.), tris: b.f64("tris", most)?.max(0.) as u32, cord: None, extra: None, trim: None, fine: None, holes: None, under: None };
    Ok(SolidValue { shape: Shape::Solid(Box::new(Solid::Cloth(Box::new(c)))) })
}

/// Points for about `n` of a piece of this area.
/// `pieces={"front": [(x, y), ..], ..}`: a garment's pieces drawn by hand.
fn drawn<'v>(b: &Bound<'v>, heap: Heap<'v>) -> anyhow::Result<Vec<(String, Vec<[f64; 2]>)>> {
    let Some(v) = b.get("pieces") else { return Ok(Vec::new()) };
    let Some(d) = starlark::values::dict::DictRef::from_value(v) else { anyhow::bail!("cloth.wear() `pieces` is a dict of outlines by piece: {{\"front\": [(x, y), ..]}}") };
    let mut out = Vec::new();
    for (k, v) in d.iter() {
        let name = k.unpack_str().ok_or_else(|| anyhow::anyhow!("cloth.wear() `pieces` is named by strings"))?.to_string();
        if !crate::cloth::wear::PIECES.contains(&name.as_str()) {
            anyhow::bail!("cloth.wear() has no piece named {name:?}; a garment's pieces are {}", crate::cloth::wear::PIECES.join(", "));
        }
        let pts = points2(v, heap, "cloth.wear() `pieces`")?;
        if pts.len() < 3 {
            anyhow::bail!("the {name} piece needs three points or more, has {}", pts.len());
        }
        out.push((name, pts));
    }
    out.sort_by(|a, b| a.0.cmp(&b.0));
    Ok(out)
}

/// Cloth hung on a body from a line of places; `w` 0 as wide as that.
fn hang<'v>(b: &Bound<'v>, along: Vec<String>, face: Option<[f64; 3]>, [w, h, flare]: [f64; 3], fabric: &str, eval: &Evaluator<'v, '_, '_>) -> anyhow::Result<SolidValue> {
    if along.len() < 2 { anyhow::bail!("{} is two places or more on the body, from one end of its top to the other: [\"upperarm_l+0,.05,.05\", \"neck_01+0,.1,0\", \"upperarm_r+0,.05,.05\"]", b.what("along")) }
    let h = above(b.f64("h", h)?, &b.what("h"))?;
    let w = fault(&b.what("w"), b.f64("w", w)?, 0., 20.)?;
    let flare = fault(&b.what("flare"), b.f64("flare", flare)?, -0.9, 3.)?;
    let face = b.get("face").map(|v| vecn::<3>(v, eval.heap(), &b.what("face"))).transpose()?.or(face);
    cloth(b, Cut::Hang(Box::new(Hang { w, h, along, face, flare })), step_for(if w > 0. { w } else { 0.7 } * h * (1. + flare / 2.), 4500.), fabric, 2.5, eval)
}

/// How large the body a cloth is for is, against one 1.8 m tall.
fn tall<'v>(b: &Bound<'v>, eval: &Evaluator<'v, '_, '_>) -> anyhow::Result<f64> {
    Ok(match under(b, eval)?.first() { Some(Shape::Solid(s)) => match &**s { Solid::Body(r) => crate::star_plate::size(r), _ => 1. }, _ => 1. })
}

/// A place by a bone, its offset times `k`.
fn by(bone: &str, off: [f64; 3], k: f64) -> String {
    format!("{bone}+{:.4},{:.4},{:.4}", off[0] * k, off[1] * k, off[2] * k)
}

fn step_for(area: f64, n: f64) -> f64 {
    ((area / n).sqrt() * 1000.).round().clamp(6., 40.) / 1000.
}

/// Where `lay` starts each point of the grid that `flat` makes for a step; None when it is not said.
fn laid<'v>(b: &Bound<'v>, usual: f64, flat: impl Fn(f64) -> anyhow::Result<crate::cloth::pattern::Pattern>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Option<Vec<[f64; 3]>>> {
    let Some(f) = b.get("lay") else { return Ok(None) };
    let (heap, what) = (eval.heap(), b.what("lay"));
    let step = fault(&b.what("step"), b.f64("step", usual)?, 0.002, 0.2)?;
    let flat = flat(step)?;
    if flat.at.len() > 60_000 {
        anyhow::bail!("a step of {step} makes {} points; use a larger one", flat.at.len());
    }
    flat.at.iter().map(|p| {
        let q = eval.eval_function(f, &[heap.alloc(p[0]), heap.alloc(p[1])], &[]).map_err(|e| anyhow::anyhow!("{what}: {}", e.without_diagnostic()))?;
        vecn::<3>(q, heap, &what)
    }).collect::<anyhow::Result<Vec<_>>>().map(Some)
}

/// Other words people write for a garment, and the kind each is cut as.
const SAME: &[(&str, &str)] = &[("waistcoat", "vest"), ("breeches", "trousers"), ("pants", "trousers"), ("jeans", "trousers"), ("blouse", "shirt"), ("gown", "dress"), ("greatcoat", "coat"), ("overcoat", "coat"), ("frock coat", "coat"), ("tee", "tshirt"), ("wrap", "shawl"), ("cravat", "neckcloth"), ("stock", "neckcloth"), ("jabot", "neckcloth"), ("kerchief", "neckerchief"), ("neck scarf", "neckerchief"), ("bodice", "vest"), ("doublet", "jacket"), ("tailcoat", "coat"), ("pinafore", "apron")];

fn k_low(kind: &str) -> bool { KINDS.iter().any(|k| k.name == kind && k.low) }

/// What a garment has beside its own cloth: `trim=` a colour for its collar, lapels and cuffs, or gold or silver for lace; `epaulettes=`,
/// `sash=` and `belted=` each True, False or a colour. A `rank` brings its own of all that is not said.
fn outfit(b: &Bound, mut t: Trim, kind: &str, rank: Option<&(&[&str], &str, &str, &[&str])>, fabric: &str) -> anyhow::Result<Trim> {
    // None: not said. Some(None): said to be left out. Some(Some("")): there, in its usual colour.
    let said = |n: &str| -> anyhow::Result<Option<Option<String>>> {
        let Some(v) = b.get(n) else { return Ok(None) };
        if let Some(yes) = v.unpack_bool() { return Ok(Some(yes.then(String::new))) }
        let s = b.string(n, "")?;
        words::dyed(&s).map(|c| Some(Some(c))).ok_or_else(|| anyhow::anyhow!("cloth.wear() `{n}` is True, False or a colour: \"#8e2622\", or red, blue, green, white, buff, black, gold, silver, not {s:?}"))
    };
    let trim = said("trim")?;
    if trim == Some(None) { t.outfit.push(("plain".into(), String::new())) }
    let metal = |c: &str| ["a88a4e", "a9aaab", "a4884f"].contains(&c);
    let mut face = rank.map(|r| r.1.to_string());
    let mut lace = rank.map(|r| r.2.to_string()).filter(|l| !l.is_empty());
    match &trim { Some(None) => (face, lace) = (None, None), Some(Some(c)) if metal(c) => lace = Some(c.clone()), Some(Some(c)) if !c.is_empty() => face = Some(c.clone()), Some(Some(_)) if face.is_none() => lace = Some("a88a4e".into()), _ => {} }
    let stuff = { let mut c = fabric.chars(); c.next().map_or(String::new(), |f| f.to_uppercase().chain(c).collect()) };
    if (face.is_some() || lace.is_some()) && (t.collar > 0. || t.lapels > 0. || t.cuffs > 0.) {
        t.faced = true;
        t.outfit.push(("facing".into(), match (&face, &lace) { (Some(f), Some(l)) => format!("{stuff}_{f}_{l}"), (Some(f), None) => format!("{stuff}_{f}"), (None, Some(l)) => format!("*_laced_{l}"), _ => unreachable!() }));
    }
    match (&lace, &face) { (Some(l), _) => t.outfit.push(("lace".into(), format!("Braid_{l}"))), (None, Some(f)) if kind != "coat" && kind != "shirt" => t.outfit.push(("lace".into(), format!("{stuff}_{f}"))), _ => {} }
    let gilt = lace.clone().unwrap_or_else(|| "a88a4e".into());
    let has = |n: &str| rank.is_some_and(|r| r.3.contains(&n)) && trim != Some(None);
    let one = |n: &str, by: bool| -> anyhow::Result<Option<String>> { Ok(match said(n)? { None => by.then(String::new), Some(x) => x }) };
    let or = |c: String, usual: &str| if c.is_empty() { usual.to_string() } else { c };
    let belt = one("belted", has("baldric"))?;
    if let Some(c) = one("epaulettes", has("epaulettes"))? { t.outfit.push(("epaulettes".into(), format!("Braid_{}", or(c, &gilt)))) }
    else if has("cords") { t.outfit.push(("cords".into(), face.as_ref().map_or("Braid_a88a4e".into(), |f| format!("{stuff}_{f}")))) }
    if let Some(c) = one("sash", has("sash"))? { t.outfit.push(("sash".into(), format!("Silk_{}", or(c, "641f28")))) }
    if let Some(c) = belt { t.outfit.push(("baldric".into(), format!("Leather_{}", or(c, if lace.is_none() { "c4b794" } else { "2e1d14" })))); t.outfit.push(("plate".into(), "Brass".into())) }
    if let Some(c) = one("braces", false)? { t.outfit.push(("braces".into(), format!("Leather_{}", or(c, "3a2417")))) }
    if let Some(c) = one("laced", kind == "vest" && b.string("kind", "")?.contains("bodice"))? { t.outfit.push(("lacing".into(), format!("Linen_{}", or(c, "b8ab8c")))) }
    if let Some(c) = one("underskirt", kind == "dress" && b.string("kind", "")? == "gown")? { t.outfit.push(("underskirt".into(), format!("Linen_{}", or(c, "b9ae97")))) }
    // Rags are mended before they are thrown away.
    let rags = t.collar + t.cuffs + t.band > 0. && b.get("torn").is_some_and(|v| v.unpack_bool() == Some(true) || b.f64("torn", 0.).is_ok_and(|x| x >= 0.4));
    if let Some(c) = one("patched", rags)? { t.outfit.push(("patches".into(), format!("{}_{}", if stuff == "Linen" { "Canvas" } else { "Linen" }, or(c, if k_low(kind) { "6b5a44" } else { "5d5a4c" })))) }
    if rank.is_some() { t.outfit.push(("buttons".into(), "Brass".into())) }
    Ok(t)
}

/// Words that say who wears a coat, and what he is known by: the colour of its facings, its lace, and what he has on over it.
const RANKS: &[(&[&str], &str, &str, &[&str])] = &[
    (&["admiral", "naval", "navy", "captain", "commodore"], "cbbf9f", "a88a4e", &["epaulettes", "baldric", "sash"]),
    (&["soldier", "infantry", "redcoat", "private", "militia"], "cbbf9f", "", &["cords", "baldric"]),
    (&["officer", "military", "uniform", "general", "colonel", "marine", "lieutenant", "dress coat"], "7c2a24", "a88a4e", &["epaulettes", "baldric", "sash"]),
];

#[starlark_module]
pub fn cloth_calls(builder: &mut GlobalsBuilder) {
    /// A piece `w` by `h`. `lay`: fn(u, v) -> (x, y, z), where the point u, v metres from its corner starts; flat over what it falls on when left out.
    fn rect<'v>(#[starlark(args)] args: UnpackTuple<Value<'v>>, #[starlark(kwargs)] kwargs: SmallMap<String, Value<'v>>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<SolidValue> {
        const N: &[&str] = with_common!("w", "h", "lay");
        let b = bind("cloth.rect", N, 2, &args.items, &kwargs)?;
        let (w, h) = (above(b.f64("w", 1.)?, "cloth.rect() `w`")?, above(b.f64("h", 1.)?, "cloth.rect() `h`")?);
        let usual = step_for(w * h, 4500.);
        let lay = laid(&b, usual, |step| Ok(crate::cloth::pattern::rect(w, h, step).0), eval)?;
        cloth(&b, Cut::Rect { w, h, lay }, usual, "cotton", 4., eval)
    }

    /// Any outline (2D points) with holes, laid flat, or where `lay`, fn(u, v) -> (x, y, z), puts each of its points.
    fn sheet<'v>(#[starlark(args)] args: UnpackTuple<Value<'v>>, #[starlark(kwargs)] kwargs: SmallMap<String, Value<'v>>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<SolidValue> {
        const N: &[&str] = with_common!("outer", "holes", "lay");
        let b = bind("cloth.sheet", N, 1, &args.items, &kwargs)?;
        let heap = eval.heap();
        let outer = points2(b.get("outer").unwrap_or(Value::new_none()), heap, "cloth.sheet() `outer`")?;
        if outer.len() < 3 {
            anyhow::bail!("cloth.sheet() `outer` needs three points or more, has {}", outer.len());
        }
        let holes = b.get("holes").map_or(Ok(Vec::new()), |h| list(h, heap, "cloth.sheet() `holes`"))?.into_iter().map(|l| points2(l, heap, "cloth.sheet() hole")).collect::<anyhow::Result<Vec<_>>>()?;
        let area: f64 = (0..outer.len()).map(|i| { let (a, b) = (outer[i], outer[(i + 1) % outer.len()]); a[0] * b[1] - b[0] * a[1] }).sum::<f64>().abs() / 2.;
        let usual = step_for(area, 4500.);
        let lay = laid(&b, usual, |step| Ok(crate::cloth::pattern::outline(&outer, &holes, step).map_err(|e| anyhow::anyhow!(e))?.0), eval)?;
        cloth(&b, Cut::Sheet { outer, holes, lay }, usual, "cotton", 4., eval)
    }

    /// `w` of cloth gathered into `span` along x, hung from the origin down `h`, in `folds`.
    fn curtain<'v>(#[starlark(args)] args: UnpackTuple<Value<'v>>, #[starlark(kwargs)] kwargs: SmallMap<String, Value<'v>>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<SolidValue> {
        const N: &[&str] = with_common!("w", "h", "span", "folds");
        let b = bind("cloth.curtain", N, 2, &args.items, &kwargs)?;
        let (w, h) = (above(b.f64("w", 1.)?, "cloth.curtain() `w`")?, above(b.f64("h", 1.)?, "cloth.curtain() `h`")?);
        let span = above(b.f64("span", w / 2.)?, "cloth.curtain() `span`")?;
        if span >= w * 0.98 {
            anyhow::bail!("cloth.curtain() `span` is the width it hangs in: {span} leaves no cloth of {w} for folds; make `w` 1.5 to 2.5 times as wide");
        }
        let folds = b.uint("folds", ((w / 0.18).round() as u32).max(2), 1)?;
        cloth(&b, Cut::Curtain { w, h, span, folds }, step_for(w * h, 8000.), "cotton", 3., eval)
    }

    /// Cloth hung on a Figure from a line of places on it, `along`; it falls down whatever is worn there, `h` metres.
    fn hang<'v>(#[starlark(args)] args: UnpackTuple<Value<'v>>, #[starlark(kwargs)] kwargs: SmallMap<String, Value<'v>>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<SolidValue> {
        const N: &[&str] = with_common!("h", "along", "w", "flare", "face");
        let b = bind("cloth.hang", N, 1, &args.items, &kwargs)?;
        let along = match b.get("along") { None => Vec::new(), Some(v) => list(v, eval.heap(), "cloth.hang() `along`")?.into_iter().map(|x| x.unpack_str().map(str::to_string).ok_or_else(|| anyhow::anyhow!("cloth.hang() `along` is places on bones: \"head+0,.05,.1\""))).collect::<anyhow::Result<_>>()? };
        // From one arm behind the neck to the other is how a shawl is laid on: worn so it goes round the shoulders and with the arms. Hung from
        // that line it is a sheet behind the back that the arms go through.
        let long = b.f64("h", 0.6)?;
        if crate::rig::cross::shawl(&along, long) && b.get("face").is_none() && b.get("pin").is_none() {
            // How wide it was cut and how it stood in folds are read, and the worn one has its own.
            for n in ["w", "flare"] { b.f64(n, 0.)?; }
            let k = tall(&b, eval)?;
            let kind = KINDS.iter().find(|x| x.name == "shawl").expect("a kind");
            let cut = Wear { on: Shape::Solid(Box::new(Solid::File { path: String::new(), only: None })), kind: kind.name.into(), sleeve: kind.sleeve, leg: ((long / k - 0.32) / 0.21).clamp(0.1, 1.), neck: kind.neck, ease: kind.ease, wide: 1., long: 1., skirt: kind.skirt,
                open: None, vee: false, cuts: Vec::new(), hold: Vec::new(), hood: false, pieces: Vec::new(), fit: None, torn: 0., folds: 0. };
            return cloth(&b, Cut::Wear(Box::new(cut)), 0.016 * (k * 1.5).min(1.), kind.fabric, 2., eval);
        }
        super::star_cloth::hang(&b, along, None, [0., 0.6, 0.], "linen", eval)
    }

    /// A cape from shoulder to shoulder round the back of the neck.
    fn cape<'v>(#[starlark(args)] args: UnpackTuple<Value<'v>>, #[starlark(kwargs)] kwargs: SmallMap<String, Value<'v>>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<SolidValue> {
        const N: &[&str] = with_common!("h", "w", "flare", "face");
        let b = bind("cloth.cape", N, 1, &args.items, &kwargs)?;
        let k = tall(&b, eval)?;
        let along = vec![by("upperarm_l", [0.01, 0., 0.05], k), by("clavicle_l:0.5", [0., 0.03, 0.05], k), by("neck_01", [0., 0.08, 0.02], k), by("clavicle_r:0.5", [0., 0.03, 0.05], k), by("upperarm_r", [-0.01, 0., 0.05], k)];
        super::star_cloth::hang(&b, along, Some([0., 1., 0.]), [0., 1.25 * k, 0.6], "wool", eval)
    }

    /// A straight piece down the front (or the back) from the waist or the chest, `top`. (`from` says it too, but is a word of the language.)
    fn tabard<'v>(#[starlark(args)] args: UnpackTuple<Value<'v>>, #[starlark(kwargs)] kwargs: SmallMap<String, Value<'v>>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<SolidValue> {
        const N: &[&str] = with_common!("h", "w", "top", "back", "flare", "face", "from");
        let b = bind("cloth.tabard", N, 1, &args.items, &kwargs)?;
        let k = tall(&b, eval)?;
        let y = if b.bool("back", false)? { 1. } else { -1. };
        let w = above(b.f64("w", 0.32 * k)?, "cloth.tabard() `w`")? * 0.46 / k;
        let (bone, z, h) = match b.string("top", &b.string("from", "waist")?)?.as_str() {
            "waist" => ("pelvis", 0.03, 0.8),
            "chest" => ("spine_05", 0.02, 1.15),
            o => anyhow::bail!("cloth.tabard() `top` is \"waist\" or \"chest\", not {o:?}"),
        };
        // A long one of leather from the chest is what a smith wears: it is tied on and goes with who wears it. Hung from its top alone it is a board.
        let (long, fabric) = (b.f64("h", h * k)?, b.string("fabric", "")?);
        if bone == "spine_05" && y < 0. && long > 0.6 * k && ["leather", "suede"].contains(&fabric.as_str()) && ["flare", "face"].iter().all(|n| b.get(n).is_none()) {
            let kind = KINDS.iter().find(|x| x.name == "apron").expect("a kind");
            let cut = Wear { on: Shape::Solid(Box::new(Solid::File { path: String::new(), only: None })), kind: kind.name.into(), sleeve: kind.sleeve, leg: ((long / k - 0.415) / 0.83).clamp(0.1, 0.92), neck: kind.neck, ease: kind.ease, wide: 1., long: 1., skirt: Some(0.10),
                open: None, vee: false, cuts: Vec::new(), hold: Vec::new(), hood: false, pieces: Vec::new(), fit: None, torn: 0., folds: 0. };
            return cloth(&b, Cut::Wear(Box::new(cut)), 0.016 * (k * 1.5).min(1.), "leather", 2., eval);
        }
        let along = [-1., -0.5, 0., 0.5, 1.].iter().map(|x| by(bone, [x * w, y * 0.06, z], k)).collect();
        super::star_cloth::hang(&b, along, Some([0., y, 0.]), [0.32 * k, h * k, 0.], "linen", eval)
    }

    /// Thin cloth over the crown from ear to ear, down the back of the head.
    fn veil<'v>(#[starlark(args)] args: UnpackTuple<Value<'v>>, #[starlark(kwargs)] kwargs: SmallMap<String, Value<'v>>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<SolidValue> {
        const N: &[&str] = with_common!("h", "w", "flare", "face");
        let b = bind("cloth.veil", N, 1, &args.items, &kwargs)?;
        let k = tall(&b, eval)?;
        let along = [(0.1, 0.02), (0.085, 0.11), (0.045, 0.165), (0., 0.18), (-0.045, 0.165), (-0.085, 0.11), (-0.1, 0.02)].iter().map(|(x, z)| by("head", [*x, -0.01, *z], k)).collect();
        super::star_cloth::hang(&b, along, Some([0., 1., 0.]), [0., 0.75 * k, 0.1], "silk", eval)
    }

    /// A ring of cloth bunched up round the neck; round="spine_01" is a sash. `w` round it, `h` from edge to edge.
    fn scarf<'v>(#[starlark(args)] args: UnpackTuple<Value<'v>>, #[starlark(kwargs)] kwargs: SmallMap<String, Value<'v>>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<SolidValue> {
        const N: &[&str] = with_common!("h", "w", "folds", "round");
        let b = bind("cloth.scarf", N, 0, &args.items, &kwargs)?;
        let k = tall(&b, eval)?;
        let at = b.string("round", "neck_01")?;
        let (w, h) = (fault("cloth.scarf() `w`", b.f64("w", 0.)?, 0., 20.)?, above(b.f64("h", 0.42 * k)?, "cloth.scarf() `h`")?);
        let folds = fault("cloth.scarf() `folds`", b.f64("folds", (h / 0.08).round().clamp(2., 7.))?, 1., 12.)? as u32;
        super::star_cloth::cloth(&b, Cut::Scarf(Box::new(crate::recipe::Scarf { w, h, at, folds })), step_for(if w > 0. { w } else { 0.8 * k } * h, 6000.), "linen", 2., eval)
    }

    /// Two sheets sewn all round and blown up: `fill` 1 is as tight as they go.
    fn pillow<'v>(#[starlark(args)] args: UnpackTuple<Value<'v>>, #[starlark(kwargs)] kwargs: SmallMap<String, Value<'v>>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<SolidValue> {
        const N: &[&str] = with_common!("w", "h", "fill", "pucker");
        let b = bind("cloth.pillow", N, 2, &args.items, &kwargs)?;
        let (w, h) = (above(b.f64("w", 1.)?, "cloth.pillow() `w`")?, above(b.f64("h", 1.)?, "cloth.pillow() `h`")?);
        cloth(&b, Cut::Pillow { w, h, fill: fault("cloth.pillow() `fill`", b.f64("fill", 0.8)?, 0.05, 1.)?, pucker: fault("cloth.pillow() `pucker`", b.f64("pucker", 0.1)?, 0., 0.3)? }, step_for(w * h * 2., 5500.), "linen", 3., eval)
    }

    /// A boxed cushion: top, bottom and a band, sewn at two seams drawn in by `pucker`, blown up to `fill` of its box.
    fn cushion<'v>(#[starlark(args)] args: UnpackTuple<Value<'v>>, #[starlark(kwargs)] kwargs: SmallMap<String, Value<'v>>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<SolidValue> {
        const N: &[&str] = with_common!("w", "d", "h", "r", "fill", "pucker");
        let b = bind("cloth.cushion", N, 3, &args.items, &kwargs)?;
        let [w, d, h] = ["w", "d", "h"].map(|n| b.f64(n, 0.));
        let (w, d, h) = (above(w?, "cloth.cushion() `w`")?, above(d?, "cloth.cushion() `d`")?, above(h?, "cloth.cushion() `h`")?);
        let r = fault("cloth.cushion() `r`", b.f64("r", (w.min(d) * 0.1).min(0.05))?, 0., w.min(d) / 2.)?;
        let cut = Cut::Cushion { w, d, h, r, fill: fault("cloth.cushion() `fill`", b.f64("fill", 1.12)?, 0.3, 1.6)?, pucker: fault("cloth.cushion() `pucker`", b.f64("pucker", 0.03)?, 0., 0.3)? };
        cloth(&b, cut, step_for(2. * (w * d + w * h + d * h), 4000.), "linen", 3., eval)
    }

    /// A garment for a body: a kind (shirt, jacket, trousers, ..) for a Figure, or `cuts` where it ends, `[(edge, at, way past it), ..]`.
    /// `sleeve`, `leg`, `neck`: how far along each it goes, 0 to 1.
    fn wear<'v>(#[starlark(args)] args: UnpackTuple<Value<'v>>, #[starlark(kwargs)] kwargs: SmallMap<String, Value<'v>>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<SolidValue> {
        const N: &[&str] = with_common!("kind", "sleeve", "leg", "neck", "ease", "wide", "long", "skirt", "open", "cuts", "hold", "collar", "hood", "cuffs", "band", "placket", "torn", "pockets", "flaps", "lapels", "fly", "yoke", "loops", "pieces", "fit", "folds", "plain", "trim", "epaulettes", "sash", "belted", "braces", "laced", "underskirt", "patched");
        let b = bind("cloth.wear", N, 0, &args.items, &kwargs)?;
        let heap = eval.heap();
        let kind = b.string("kind", "")?;
        // "officer's coat", "a naval greatcoat": the last word is the garment, the rest says whose.
        let said = kind.to_lowercase().replace("'s", "").replace(['_', '-'], " ");
        let rank = RANKS.iter().find(|r| r.0.iter().any(|w| said.contains(w)));
        let kind = if KINDS.iter().any(|k| k.name == kind) || SAME.iter().any(|s| s.0 == kind) { kind } else {
            let last = said.split(' ').next_back().unwrap_or("");
            if KINDS.iter().any(|k| k.name == last) || SAME.iter().any(|s| s.0 == last) { last.into() } else if rank.is_some() { "coat".into() } else { kind }
        };
        let kind = SAME.iter().find(|s| s.0 == kind).map_or(kind.clone(), |s| s.1.to_string());
        let known = KINDS.iter().find(|k| k.name == kind);
        if known.is_none() && !kind.is_empty() {
            let names: Vec<&str> = KINDS.iter().map(|k| k.name).collect();
            match nearest(&kind, &names) {
                Some(n) => anyhow::bail!("no garment named {kind:?}; did you mean {n}?"),
                None => anyhow::bail!("no garment named {kind:?}; there is {}, or leave it out and say where it ends with cuts=", names.join(", ")),
            }
        }
        let k = known.unwrap_or(&KINDS[0]);
        let fits: Vec<&str> = crate::cloth::fit::FITS.iter().map(|f| f.0).collect();
        let fit = match (b.get("fit").is_some(), known.and_then(|k| k.fit)) {
            (true, None) => anyhow::bail!("fit= is for what goes round arms, legs or a chest, and {} hangs by its own rules: ease=, wide=, skirt=", if kind.is_empty() { "a garment without a kind" } else { &kind }),
            (_, None) => None,
            (_, Some((usual, more))) => { let n = b.string("fit", usual)?; crate::star_act::word(&n, &fits, "cloth.wear() `fit`")?; crate::cloth::fit::named(&n).map(|f| crate::cloth::fit::Fit { ease: f.ease + more, ..f }) }
        };
        let (ease, wide, long) = fit.map_or((k.ease, k.wide, k.long), |f| (f.ease, f.wide, if k.low { 1. + (f.long - 1.) * 0.2 } else { f.long }));
        let cuts = b.get("cuts").map_or(Ok(Vec::new()), |v| list(v, heap, "cloth.wear() `cuts`"))?.into_iter().map(|c| {
            let c = list(c, heap, "cloth.wear() cut")?;
            let name = c.first().and_then(|n| n.unpack_str()).filter(|n| EDGES[..4].contains(n));
            match (name, c.len()) {
                (Some(n), 3) => Ok(CutOff { name: n.into(), at: spot(c[1], heap, "cloth.wear() cut")?, way: vecn::<3>(c[2], heap, "cloth.wear() cut")? }),
                _ => anyhow::bail!("a cut is (edge, at, way): (\"hem\", (0, 0, .9), (0, 0, -1)), the edge one of {}", EDGES[..4].join(", ")),
            }
        }).collect::<anyhow::Result<Vec<_>>>()?;
        let usual = if known.is_none() { "" } else if k.low { "waist" } else { "neck" };
        // sleeve="rolled": up over the elbow.
        let sleeve = match b.get("sleeve").and_then(|v| v.unpack_str()) { Some("rolled") => 0.52, Some("long") => if k.sleeve > 0.8 { k.sleeve } else { 0.95 }, Some("short") => 0.33, Some("none") => 0., Some(o) => anyhow::bail!("cloth.wear() `sleeve` is how far down the arm it goes, 0 to 1, or \"rolled\", \"long\", \"short\", \"none\", not {o:?}"), None => b.f64("sleeve", k.sleeve)? };
        let ends = if k.low { b.f64("leg", k.leg)? } else { sleeve };
        let hold = match b.get("hold") {
            None if usual.is_empty() => Vec::new(),
            // Cut long for its folds, it slides down over the hand or the foot unless its cuffs stay where they are.
            None => {
                // But for a leg wider than its ankle, with no band there, over shoes that are on already: that falls on them and breaks.
                let shod = under(&b, eval).is_ok_and(|on| on.iter().any(|s| matches!(s, Shape::Solid(s) if matches!(&**s, Solid::Body(r) if !r.shoes.is_empty()))));
                let falls = shod && k.low && fit.is_some_and(|f| f.hem > 0.012) && b.get("cuffs").is_none_or(|v| v.unpack_bool() == Some(false));
                std::iter::once(usual).chain((fit.is_some() && ends > 0.8 && !falls).then_some("cuff")).map(str::to_string).collect()
            }
            Some(v) if v.unpack_str().is_some() => vec![b.string("hold", "")?],
            Some(v) => list(v, heap, "cloth.wear() `hold`")?.into_iter().map(|x| x.unpack_str().map(str::to_string).ok_or_else(|| anyhow::anyhow!("cloth.wear() `hold` is names of edges"))).collect::<anyhow::Result<_>>()?,
        };
        if let Some(h) = hold.iter().find(|h| !EDGES.contains(&h.as_str())) {
            anyhow::bail!("no edge named {h:?}; a garment has {}", EDGES.join(", "));
        }
        // Each is True for its usual width, or a width.
        // What a tailor makes a garment of that kind with, unless it is told otherwise: plain=True has none of it.
        let sewn: &[&str] = if fit.is_none() || b.bool("plain", false)? || b.f64("t", 1.)? <= 0. { &[] } else { crate::cloth::trim::USUAL.iter().find(|u| u.0 == kind).map_or(&[], |u| u.1) };
        let usual_has = |n: &str| sewn.contains(&n) && match n { "cuffs" => ends > 0.8, "collar" => b.get("hood").is_none(), "lapels" => !["collar", "open"].iter().any(|n| b.get(n).is_some_and(|v| v.unpack_bool() == Some(false) || b.f64(n, 1.).is_ok_and(|x| x <= 0.))) && b.get("hood").is_none(), _ => true };
        let width = |n: &str, usual: f64, most: f64| -> anyhow::Result<f64> { match b.get(n).map(|v| v.unpack_bool()) { None if usual_has(n) => Ok(usual), None | Some(Some(false)) => Ok(0.), Some(Some(true)) => Ok(usual), Some(None) => fault(&b.what(n), b.f64(n, 0.)?, 0., most) } };
        let hood = b.string("hood", "")?;
        if !["", "up", "down"].contains(&hood.as_str()) {
            anyhow::bail!("cloth.wear() `hood` is \"up\" or \"down\", not {hood:?}");
        }
        if known.is_some() && k.low && (!hood.is_empty() || b.get("collar").is_some()) {
            anyhow::bail!("a {} has no neck for a collar or a hood", k.name);
        }
        let pockets: Vec<String> = match b.get("pockets") {
            None => if usual_has("pockets") { if k.low { vec!["front".into(), "back".into()] } else { vec!["hip".into()] } } else { Vec::new() },
            Some(v) if v.unpack_bool() == Some(false) => Vec::new(),
            Some(v) if v.unpack_str().is_some() => vec![b.string("pockets", "")?],
            Some(v) => list(v, heap, "cloth.wear() `pockets`")?.into_iter().map(|x| x.unpack_str().map(str::to_string).ok_or_else(|| anyhow::anyhow!("cloth.wear() `pockets` is names: {}", crate::cloth::trim::POCKETS.join(", ")))).collect::<anyhow::Result<_>>()?,
        };
        if let Some(p) = pockets.iter().find(|p| !crate::cloth::trim::POCKETS.contains(&p.as_str())) {
            anyhow::bail!("{}", crate::cloth::trim::no_pocket(p));
        }
        let trim = Trim { collar: width("collar", 0.055, 0.2)?, hood: hood == "down", cuffs: width("cuffs", if kind == "coat" { 0.085 } else { 0.05 }, 0.3)?, band: width("band", 0.04, 0.3)?, placket: width("placket", 0.032, 0.15)?, pockets, flaps: b.bool("flaps", usual_has("flaps"))?, lapels: width("lapels", 0.08, 0.2)?, fly: b.bool("fly", usual_has("fly"))?, yoke: b.bool("yoke", usual_has("yoke"))?, loops: b.bool("loops", usual_has("loops"))?, rolled: false, ..Trim::default() };
        // The sleeves of a shirt that end by the elbow are long ones rolled up.
        let up = kind == "shirt" && (0.3..0.8).contains(&ends) && !b.bool("plain", false)? && fit.is_some() && b.get("cuffs").is_none_or(|v| v.unpack_bool() != Some(false));
        let trim = if up { Trim { rolled: true, cuffs: trim.cuffs.max(0.064), ..trim } } else { trim };
        let trim = outfit(&b, trim, &kind, rank.filter(|_| kind == "coat" || kind == "jacket"), &b.string("fabric", k.fabric)?)?;
        let some = |n: &str, usual: Option<f64>| -> anyhow::Result<Option<f64>> { Ok(match b.get(n) { None => usual, Some(_) => Some(fault(&b.what(n), b.f64(n, 0.)?, 0., 1.)?).filter(|x| *x > 0.) }) };
        // A coat to be looked at is worn open, on the waistcoat under it.
        let open = some("open", k.open.filter(|_| known.is_some()).map(|o| if trim.faced && kind == "coat" { 0.09 } else { o }))?;
        if trim.lapels > 0. && open.is_none() {
            anyhow::bail!("lapels fold back from an open front: give the {} open= as well", if kind.is_empty() { "garment" } else { kind.as_str() });
        }
        let pieces = drawn(&b, heap)?;
        // As far off and as coarse as on a person, cloth on a body under two thirds as tall would lie from its shin onto its foot.
        let tall = tall(&b, eval).unwrap_or(1.); // that there is no body is said after what is wrong here
        let small = (tall * 1.5).min(1.);
        // A coat, however wide, is cut in to the waist and goes out from there: straight down from the chest whoever wears it is a post.
        let fit = fit.map(|f| crate::cloth::fit::Fit { straight: if kind == "coat" { f.straight.min(0.5) } else { f.straight }, ..f });
        // A child's clothes have no waist.
        let child = ((0.82 - tall) / 0.08).clamp(0., 1.);
        let fit = fit.map(|f| crate::cloth::fit::Fit { straight: f.straight + (1. - f.straight) * child, ..f });
        let w = Wear {
            on: Shape::Solid(Box::new(Solid::File { path: String::new(), only: None })),
            sleeve: fault("cloth.wear() `sleeve`", sleeve, 0., 1.)?,
            leg: fault("cloth.wear() `leg`", b.f64("leg", k.leg)?, -0.3, 1.)?,
            neck: fault("cloth.wear() `neck`", b.f64("neck", k.neck)?, -1., 1.)?,
            ease: fault("cloth.wear() `ease`", b.f64("ease", ease * small)?, 0., 0.2)?,
            wide: fault("cloth.wear() `wide`", b.f64("wide", wide)?, 0.7, 2.)?,
            long: fault("cloth.wear() `long`", b.f64("long", long)?, 0.7, 2.)?,
            // A leather apron is cut flat; one of cloth is gathered into its band.
            skirt: some("skirt", if kind == "apron" && ["leather", "suede"].contains(&b.string("fabric", "")?.as_str()) { Some(0.10) } else { k.skirt.filter(|_| known.is_some()) })?,
            open,
            vee: trim.lapels > 0.,
            cuts,
            hold,
            hood: hood == "up",
            pieces,
            fit,
            torn: match b.get("torn").map(|v| v.unpack_bool()) { None | Some(Some(false)) => 0., Some(Some(true)) => 0.5, _ => fault("cloth.wear() `torn`", b.f64("torn", 0.5)?, 0., 1.)? },
            folds: match (fit, b.get("folds")) { (None, None) => 0., (None, Some(_)) => anyhow::bail!("folds= is for clothes that arms and legs bend in, and {kind:?} hangs by its own"), _ => fault("cloth.wear() `folds`", b.f64("folds", 1.)?, 0., 3.)? },
            kind,
        };
        // A jacket's folds are larger than a shirt's, and a coat has twice the cloth.
        let step = small * if w.skirt.is_some() { 0.016 } else if w.open.is_some() { 0.014 } else { 0.012 };
        let made = cloth(&b, Cut::Wear(Box::new(w)), step, k.fabric, 2., eval)?;
        if trim == Trim::default() { return Ok(made) }
        let Shape::Solid(s) = made.shape else { return Ok(made) };
        let Solid::Cloth(mut c) = *s else { anyhow::bail!("cloth.wear() made no cloth") };
        if c.t <= 0. {
            anyhow::bail!("collars, cuffs, pockets and plackets are sewn on cloth with a thickness: t= is above 0");
        }
        c.trim = Some(Box::new(trim));
        Ok(SolidValue { shape: Shape::Solid(Box::new(Solid::Cloth(c))) })
    }
}
