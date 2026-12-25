//! `cloth.frill`, `cloth.skirt`, `cloth.puff`, `cloth.band`, `cloth.drape`: cloth sewn in folds along a line
//! of a body or an edge of a garment ([`crate::cloth::sew`]).

use crate::cloth::sew::{FOLDS, HEMS};
use crate::cloth::FABRICS;
use crate::recipe::{Cloth, Cut, Edging, Extra, Fall, FigureRecipe, Girth, Part, Row, Sewing, Shape, Solid, Span, Uv, Worn};
use crate::star_figure::{body_of, on};
use crate::star_solid::SolidValue;
use crate::starlib::*;
use relay_mesh::math::Xf;
use starlark::environment::GlobalsBuilder;
use starlark::eval::Evaluator;
use starlark::starlark_module;
use starlark::values::tuple::UnpackTuple;
use starlark::values::{Value, ValueLike};
use starlark_map::small_map::SmallMap;

/// What each of them takes after its own.
macro_rules! with_folds {
    ($($n:literal),*) => {
        &[$($n,)* "on", "folds", "full", "wide", "sewn", "flare", "stand", "cut", "points", "deep", "tiers", "lap", "train", "slant", "head", "band", "up", "out", "uneven", "floor", "fabric", "t", "hem", "tris", "seed"]
    };
}
pub const FRILL: &[&str] = with_folds!("along", "h");
/// On a garment, which knows who wears it.
pub const EDGE: &[&str] = &["along", "h", "folds", "full", "wide", "sewn", "flare", "stand", "cut", "points", "deep", "tiers", "lap", "head", "band", "out", "uneven", "fabric", "t", "hem", "tris", "seed"];

/// What a call does when it does not say.
pub struct Usual<'a> { pub h: f64, pub folds: &'a str, pub flare: f64, pub stand: f64, pub fabric: &'a str, pub head: f64, pub band: f64, pub cut: &'a str, pub lap: f64, pub full: Option<f64> }

pub const RUFFLE: Usual = Usual { h: 0.05, folds: "gathered", flare: 0.25, stand: 35., fabric: "cotton", head: 0., band: 0., cut: "straight", lap: 0.3, full: None };

fn word(b: &Bound, name: &str, usual: &str, of: &[&str]) -> anyhow::Result<String> {
    if !b.knows(name) { return Ok(usual.into()) }
    let v = b.string(name, usual)?;
    if of.contains(&v.as_str()) { return Ok(v) }
    match nearest(&v, of) {
        Some(n) => anyhow::bail!("{} knows no {v:?}; did you mean {n:?}?", b.what(name)),
        None => anyhow::bail!("{} knows no {v:?}; there are {}", b.what(name), of.join(", ")),
    }
}

/// The figure it is on, and the names of its line tried on that figure's own bones.
fn worn<'v>(b: &Bound<'v>, along: &[String], to: Option<&String>, eval: &Evaluator<'v, '_, '_>) -> anyhow::Result<Shape> {
    let v = b.get("on").ok_or_else(|| anyhow::anyhow!("say who wears it: {} is a Figure", b.what("on")))?;
    let s = body_of(v, eval)?.ok_or_else(|| anyhow::anyhow!("{} is a Figure: it finds its place by the bones", b.what("on")))?;
    on(v, eval, |f, _| {
        // Of a body read from a file they are known once it is read.
        if f.base.is_none() {
            crate::cloth::sew::named(f, along)?;
            if let Some(t) = to { crate::cloth::sew::named(f, std::slice::from_ref(t))?; }
        }
        Ok(())
    })?;
    Ok(s)
}

/// Where it is sewn: a name, or places.
pub fn along<'v>(b: &Bound<'v>, usual: &str, eval: &Evaluator<'v, '_, '_>) -> anyhow::Result<Vec<String>> {
    let what = b.what("along");
    Ok(match b.get("along") {
        None if usual.is_empty() => anyhow::bail!("{what} says where it is sewn: a seam of the body (\"waist\", \"neck\", \"cuff\"), a place it goes round (\"thigh:.3\"), or two places or more"),
        None => vec![usual.into()],
        Some(v) => match v.unpack_str() {
            Some(s) => vec![s.into()],
            None => list(v, eval.heap(), &what)?.into_iter().map(|p| p.unpack_str().map(str::to_string).ok_or_else(|| anyhow::anyhow!("{what} is a name or a list of places on the body, not {p}"))).collect::<anyhow::Result<_>>()?,
        },
    })
}

fn whole(b: &Bound, name: &str, usual: u32, hi: u32) -> anyhow::Result<u32> { within(b, name, usual as f64, 1., hi as f64).and_then(|_| if b.knows(name) { b.uint(name, usual, 1) } else { Ok(usual) }) }

fn has(b: &Bound, name: &str) -> bool { b.knows(name) && b.get(name).is_some() }

fn within(b: &Bound, name: &str, usual: f64, lo: f64, hi: f64) -> anyhow::Result<f64> {
    if !b.knows(name) { return Ok(usual) }
    let v = b.f64(name, usual)?;
    if (lo..=hi).contains(&v) { Ok(v) } else { anyhow::bail!("{} is from {lo} to {hi}, not {v}", b.what(name)) }
}

/// The piece itself. `edge`: the garment it is sewn on, when it is not the body.
pub fn sewn<'v>(b: &Bound<'v>, along: Vec<String>, edge: Option<Shape>, to: Option<String>, bulge: f64, u: &Usual, eval: &Evaluator<'v, '_, '_>) -> anyhow::Result<SolidValue> {
    let names: Vec<&str> = FOLDS.iter().map(|f| f.0).collect();
    let folds = word(b, "folds", u.folds, &names)?;
    let h = within(b, "h", u.h, 0.004, 4.)?;
    let pressed = ["knife", "box", "inverted", "accordion"].contains(&folds.as_str());
    let usual = u.full.unwrap_or(match folds.as_str() { "knife" => 2.6, "box" => 2.2, "inverted" => 2.8, "accordion" => 1.8, "flat" => 1., "flounce" => 1.9, "draped" => 1.35, _ => 2. });
    let full = within(b, "full", usual, 1., 6.)?;
    if ["box", "inverted"].contains(&folds.as_str()) && full > 2.95 { anyhow::bail!("{} is 2.95 at most in box pleats, whose folds meet behind them then, not {full}; knife pleats may have more", b.what("full")) }
    let tiers = whole(b, "tiers", 1, 24)?;
    let cut = word(b, "cut", if has(b, "points") || has(b, "deep") { "points" } else { u.cut }, HEMS)?;
    let one = h / tiers as f64;
    let lap = within(b, "lap", u.lap, 0., 3.)?;
    let s = Sewing {
        along, edge, to, h,
        head: within(b, "head", u.head, 0., 0.3)?,
        band: within(b, "band", u.band, 0., 0.5)?,
        full,
        wide: within(b, "wide", 0., 0., 1.)?,
        sewn: within(b, "sewn", if pressed && h > 0.2 { (h * 0.2).min(0.1) } else { 0. }, 0., 2.)?,
        flare: within(b, "flare", u.flare, -0.5, 4.)?,
        free: !has(b, "flare"),
        stand: within(b, "stand", u.stand, -30., 150.)?,
        bulge,
        up: b.knows("up") && b.bool("up", false)?,
        points: if cut == "straight" { 0 } else { whole(b, "points", 8, 400)? },
        deep: if cut == "straight" { 0. } else { within(b, "deep", (one * 0.35).min(0.2), 0., one * (1. + lap) * 0.95)? },
        hem: cut,
        tiers, lap,
        train: within(b, "train", 0., 0., 4.)?,
        slant: within(b, "slant", 0., -3., 3.)?,
        out: within(b, "out", 0., 0., 0.3)?,
        uneven: within(b, "uneven", if pressed { 0.35 } else { 0.6 }, 0., 1.)?,
        folds,
    };
    if s.up && s.train != 0. { anyhow::bail!("what goes up from its line has no train") }
    let name = b.string("fabric", u.fabric)?;
    let (_, fabric, t) = crate::tex::words::fabric(&name).ok_or_else(|| anyhow::anyhow!("{}", crate::tex::words::no_fabric(&name, &format!("{}: ", b.what("fabric")))))?;
    let t = within(b, "t", *t, 0., 0.02)?;
    let shapes = match s.edge.as_ref().and_then(crate::cloth::fall_of) {
        None => vec![worn(b, &s.along, s.to.as_ref(), eval)?],
        // On a garment it is on whoever wears that.
        Some(f) => match &f.cut { Cut::Wear(w) => vec![w.on.clone()], _ => f.on.clone() },
    };
    let floor = Some(within(b, "floor", 0., -1e3, 1e3)?);
    let tris = within(b, "tris", 0., 0., 2e6)? as u32;
    let fall = Fall { cut: Cut::Sewn(Box::new(s)), fabric: *fabric, step: 0.01, at: None, on: shapes, floor, pin: Vec::new(), slack: 0., rumple: 0., seed: b.uint("seed", 1, 0)? as u64, friction: 0., gravity: 1., wind: [0.; 3], time: 0., gap: t / 2. + 0.0012, least: t / 2., layers: true, quick: false };
    let c = Cloth { fall, t, hem: within(b, "hem", 0., 0., 0.1)?, tris, cord: None, extra: None, trim: None, fine: None, holes: None, under: None };
    Ok(SolidValue { shape: Shape::Solid(Box::new(Solid::Cloth(Box::new(c)))) })
}

/// A strap: `f.strap(..)`. The stuffs it is of, each a part.
pub const STRAP: &[&str] = &["along", "mat", "metal", "thread", "w", "thick", "buckle", "turn", "sewn"];

pub fn strap(b: &Bound, along: Vec<String>, f: &FigureRecipe, body: Option<Shape>, span: &Span) -> anyhow::Result<Vec<Worn>> {
    let body = body.ok_or_else(|| anyhow::anyhow!("{} has no body yet for a strap to go round", f.name))?;
    let rings = if f.base.is_none() { crate::cloth::sew::named(f, &along)? } else { Vec::new() };
    let w = within(b, "w", 0.028, 0.006, 0.12)?;
    let thick = within(b, "thick", (w * 0.1).clamp(0.0012, 0.003), 0.0005, 0.01)?;
    if b.get("turn").is_some() && !rings.is_empty() && rings.iter().all(|r| !r.1) { anyhow::bail!("{} is where round a limb its buckle is: a strap from place to place has it near its first", b.what("turn")) }
    // On a limb to its outer side, else in front.
    let side = along.len() == 1 && ["arm", "thigh", "calf", "leg", "hand", "wrist", "ankle", "knee", "elbow"].iter().any(|l| along[0].contains(l));
    let turn = within(b, "turn", if side { 55. } else { 0. }, -180., 180.)?;
    let buckle = b.bool("buckle", true)?.then_some(turn);
    let sewn = b.bool("sewn", true)?;
    let mat = b.string("mat", "")?;
    if mat.is_empty() { anyhow::bail!("strap() needs `mat`, the name of what it is of") }
    let s = Sewing { along, edge: None, to: None, h: w, head: 0., band: 0., full: 1., wide: 0., sewn: 0., flare: 0., free: false, stand: 0., bulge: 0., up: false, points: 0, deep: 0., hem: "straight".into(), tiers: 1, lap: 0., train: 0., slant: 0., out: 0., uneven: 0., folds: "flat".into() };
    let (_, fabric, _) = FABRICS.iter().find(|f| f.0 == "leather").expect("a fabric");
    let t = 0.001;
    let fall = Fall { cut: Cut::Sewn(Box::new(s)), fabric: *fabric, step: 0.01, at: None, on: vec![body], floor: None, pin: Vec::new(), slack: 0., rumple: 0., seed: 0, friction: 0., gravity: 1., wind: [0.; 3], time: 0., gap: t / 2. + 0.0008, least: t / 2., layers: true, quick: false };
    let c = Cloth { fall, t, hem: 0., tris: 0, cord: None, extra: None, trim: None, fine: None, holes: None, under: None };
    let thread = b.string("thread", "Thread")?;
    let all = [(mat, true), (b.string("metal", "Metal")?, buckle.is_some() || rings.iter().any(|r| !r.1)), (thread, sewn)];
    Ok(all.into_iter().enumerate().filter(|(_, x)| x.1).map(|(i, (mat, _))| {
        let c = Cloth { extra: Some(Extra::Strap(Girth { part: i as u8, w, thick, buckle, sewn })), ..c.clone() };
        Worn { part: Part { shape: Shape::Solid(Box::new(Solid::Cloth(Box::new(c)))), mat, inside: None, xf: Xf::at_rot([0.; 3], [0.; 3]), grain: 0, uv: Uv::Kept, uvscale: 1., wear_all: 0., offset: false, span: span.clone() }, on: None, bone: None, hide: false, swing: None, bend: false, sink: 0., with: i > 0, rides: false, plumb: None }
    }).collect())
}

/// What goes on a cloth of another material than it, worked out on it as it lies.
pub fn beside(of: &Shape, what: &str, extra: Extra) -> anyhow::Result<SolidValue> {
    let only = || anyhow::anyhow!("{what}() is for a cloth, cloth.wear(..) or cloth.skirt(..), before anything else is done to it");
    let Shape::Solid(s) = of else { return Err(only()) };
    let Solid::Cloth(c) = s.as_ref() else { return Err(only()) };
    if c.cord.is_some() || c.extra.is_some() { return Err(only()) }
    Ok(SolidValue { shape: Shape::Solid(Box::new(Solid::Cloth(Box::new(Cloth { extra: Some(extra), ..(**c).clone() })))) })
}

pub fn row_of<'v>(b: &Bound<'v>, eval: &Evaluator<'v, '_, '_>) -> anyhow::Result<Row> {
    let what = b.get("what").ok_or_else(|| anyhow::anyhow!("{} is a shape by name, its outline, or a solid", b.what("what")))?;
    let mut solid = None;
    let outline = match what.unpack_str() {
        Some(s) => match crate::cloth::row::outline(s) {
            Some(o) => o,
            None => crate::star_tex::shape(s).map_err(|e| anyhow::anyhow!("{}, {}", e.to_string().replace("stamp()", "row()"), crate::cloth::row::SHAPES.join(", ")))?.into_iter().next().unwrap_or_default(),
        },
        None if what.downcast_ref::<SolidValue>().is_some() => { solid = Some(crate::star_solid::shape_of(what, "row")?); Vec::new() }
        None => {
            let o = points2(what, eval.heap(), &b.what("what"))?;
            if o.len() < 3 { anyhow::bail!("{} should be three points or more, from -1 to 1", b.what("what")) }
            o
        }
    };
    let every = within(b, "every", 0., 0.003, 5.).or_else(|e| if has(b, "every") { Err(e) } else { Ok(0.) })?;
    Ok(Row {
        outline, solid,
        along: b.string("along", "hem")?,
        size: within(b, "size", 0.03, 0.003, 1.)?,
        n: if has(b, "n") { b.uint("n", 1, 1)?.min(4000) } else { 0 },
        every,
        up: within(b, "up", 0.012, -0.2, 3.)?,
        turn: b.f64("turn", 0.)?,
        t: within(b, "t", 0., 0., 0.03)?,
    })
}

pub fn ribbon_of(b: &Bound) -> anyhow::Result<Edging> {
    Ok(Edging { along: b.string("along", "hem")?, w: within(b, "w", 0.012, 0.0015, 0.5)?, up: within(b, "up", 0.006, 0., 3.)?, t: within(b, "t", 0., 0., 0.02)? })
}

#[starlark_module]
pub fn sew_calls(builder: &mut GlobalsBuilder) {
    /// A strip of cloth `h` long sewn in folds along a line of a body: a ruffle at a neck, a wrist or a hem, a peplum, a frill down a front.
    fn frill<'v>(#[starlark(args)] args: UnpackTuple<Value<'v>>, #[starlark(kwargs)] kwargs: SmallMap<String, Value<'v>>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<SolidValue> {
        let b = bind("cloth.frill", FRILL, 1, &args.items, &kwargs)?;
        let l = along(&b, "", eval)?;
        sewn(&b, l, None, None, 0., &RUFFLE, eval)
    }

    /// A skirt `h` long from the waist, or from where `along` says, in pleats or gathers.
    fn skirt<'v>(#[starlark(args)] args: UnpackTuple<Value<'v>>, #[starlark(kwargs)] kwargs: SmallMap<String, Value<'v>>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<SolidValue> {
        const N: &[&str] = with_folds!("h", "along");
        let b = bind("cloth.skirt", N, 0, &args.items, &kwargs)?;
        let l = along(&b, "waist", eval)?;
        sewn(&b, l, None, None, 0., &Usual { h: 0.45, folds: "knife", flare: 0.4, stand: 0., fabric: "cotton", band: 0.03, ..RUFFLE }, eval)
    }

    /// Soft folds of light cloth hung from a line of a body, in tiers one over the other, their hems cut in points.
    fn drape<'v>(#[starlark(args)] args: UnpackTuple<Value<'v>>, #[starlark(kwargs)] kwargs: SmallMap<String, Value<'v>>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<SolidValue> {
        const N: &[&str] = with_folds!("along", "h");
        let b = bind("cloth.drape", N, 1, &args.items, &kwargs)?;
        let l = along(&b, "", eval)?;
        sewn(&b, l, None, None, 0., &Usual { h: 0.8, folds: "draped", flare: 0.2, stand: 0., fabric: "silk", cut: "points", lap: 0.6, ..RUFFLE }, eval)
    }

    /// Cloth gathered at both its ends round an arm or a leg and standing off it between them, `out` metres: puffed sleeves.
    fn puff<'v>(#[starlark(args)] args: UnpackTuple<Value<'v>>, #[starlark(kwargs)] kwargs: SmallMap<String, Value<'v>>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<SolidValue> {
        const N: &[&str] = &["along", "to", "on", "bulge", "full", "wide", "out", "uneven", "folds", "fabric", "t", "tris", "seed"];
        let b = bind("cloth.puff", N, 0, &args.items, &kwargs)?;
        let l = along(&b, "armhole", eval)?;
        let to = b.string("to", "upperarm:.62")?;
        let bulge = within(&b, "bulge", 0., 0., 0.5)?;
        sewn(&b, l, None, Some(to), bulge, &RUFFLE, eval)
    }

    /// A flat strip `h` wide with a line of a body down its middle.
    fn band<'v>(#[starlark(args)] args: UnpackTuple<Value<'v>>, #[starlark(kwargs)] kwargs: SmallMap<String, Value<'v>>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<SolidValue> {
        let b = bind("cloth.band", FRILL, 1, &args.items, &kwargs)?;
        let l = along(&b, "", eval)?;
        sewn(&b, l, None, None, 0., &Usual { h: 0.03, folds: "flat", flare: 0., stand: 0., fabric: "cotton", ..RUFFLE }, eval)
    }
}
