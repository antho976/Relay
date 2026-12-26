//! `tex.*` in a recipe: fields (a number at every place of a surface), layers of paint, ready
//! materials, and `a.texture(...)`, which puts them on an asset. Nothing is painted here: each
//! call writes down what [`crate::tex`] works out.

use crate::recipe::{Part, Shape, Uv, Warning};
use crate::star_solid::SolidValue;
use crate::starlib::*;
use crate::tex::field::{Field, How, Kind, LineIs, Pattern};
use crate::ornament::Design;
use crate::tex::orn;
use crate::tex::way::{On, Way};
use crate::tex::{mats, paint::light, words, Green, Layer, Mat, Out, Paint, Rgb, Set, Texture, Tile};
use allocative::Allocative;
use relay_mesh::math::Xf;
use starlark::any::ProvidesStaticType;
use starlark::environment::{GlobalsBuilder, Methods, MethodsBuilder, MethodsStatic};
use starlark::eval::Evaluator;
use starlark::starlark_module;
use starlark::starlark_simple_value;
use starlark::values::dict::DictRef;
use starlark::values::none::NoneType;
use starlark::values::tuple::UnpackTuple;
use starlark::values::{Heap, NoSerialize, StarlarkPagablePanic, StarlarkValue, Value, ValueLike};
use starlark_derive::starlark_value;
use starlark_map::small_map::SmallMap;

type Args<'v> = UnpackTuple<Value<'v>>;
type Named<'v> = SmallMap<String, Value<'v>>;

#[derive(Debug, ProvidesStaticType, NoSerialize, Allocative, StarlarkPagablePanic)]
pub struct FieldValue(#[allocative(skip)] pub Field);
starlark_simple_value!(FieldValue);

#[derive(Debug, ProvidesStaticType, NoSerialize, Allocative, StarlarkPagablePanic)]
pub struct RampValue(#[allocative(skip)] Paint);
starlark_simple_value!(RampValue);

#[derive(Debug, ProvidesStaticType, NoSerialize, Allocative, StarlarkPagablePanic)]
pub struct LayerValue(#[allocative(skip)] Vec<Layer>);
starlark_simple_value!(LayerValue);

#[derive(Debug, ProvidesStaticType, NoSerialize, Allocative, StarlarkPagablePanic)]
pub struct MatValue(#[allocative(skip)] pub(crate) Mat);
starlark_simple_value!(MatValue);

macro_rules! shown {
    ($t:ty, $s:expr) => {
        impl std::fmt::Display for $t {
            fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
                f.write_str($s)
            }
        }
    };
}
shown!(FieldValue, "tex field");
shown!(RampValue, "tex.ramp");
shown!(LayerValue, "tex.layer");
shown!(MatValue, "tex material");

/// A number stands for itself everywhere.
pub(crate) fn field(v: Value, what: &str) -> anyhow::Result<Field> {
    if let Some(f) = v.downcast_ref::<FieldValue>() {
        return Ok(f.0.clone());
    }
    num(v, what).map(Field::Num).map_err(|_| anyhow::anyhow!("{what} should be a number or a field such as tex.edge(.004), not {} `{}`", v.get_type(), v))
}

fn alloc<'v>(heap: Heap<'v>, f: Field) -> starlark::Result<Value<'v>> {
    Ok(heap.alloc(FieldValue(f)))
}

fn op<'v>(how: How, a: Field, b: Value<'v>, heap: Heap<'v>) -> starlark::Result<Value<'v>> {
    let b = field(b, "what is added to or multiplied with a field").map_err(starlark::Error::new_other)?;
    alloc(heap, Field::Op { how, of: vec![a, b] })
}

#[starlark_value(type = "field")]
impl<'v> StarlarkValue<'v> for FieldValue {
    fn get_methods() -> Option<&'static Methods> {
        static RES: MethodsStatic = MethodsStatic::new("field_methods", field_methods);
        Some(RES.methods())
    }

    fn add(&self, rhs: Value<'v>, heap: Heap<'v>) -> Option<starlark::Result<Value<'v>>> {
        Some(op(How::Add, self.0.clone(), rhs, heap))
    }

    fn radd(&self, lhs: Value<'v>, heap: Heap<'v>) -> Option<starlark::Result<Value<'v>>> {
        Some(op(How::Add, self.0.clone(), lhs, heap))
    }

    fn sub(&self, other: Value<'v>, heap: Heap<'v>) -> starlark::Result<Value<'v>> {
        op(How::Sub, self.0.clone(), other, heap)
    }

    fn mul(&self, rhs: Value<'v>, heap: Heap<'v>) -> Option<starlark::Result<Value<'v>>> {
        Some(op(How::Mul, self.0.clone(), rhs, heap))
    }

    fn rmul(&self, lhs: Value<'v>, heap: Heap<'v>) -> Option<starlark::Result<Value<'v>>> {
        Some(op(How::Mul, self.0.clone(), lhs, heap))
    }

    fn div(&self, other: Value<'v>, heap: Heap<'v>) -> starlark::Result<Value<'v>> {
        let n = num(other, "what a field is divided by").map_err(starlark::Error::new_other)?;
        if n == 0. {
            return Err(starlark::Error::new_other(anyhow::anyhow!("a field divided by zero")));
        }
        alloc(heap, self.0.clone() * (1. / n))
    }

    fn minus(&self, heap: Heap<'v>) -> starlark::Result<Value<'v>> {
        alloc(heap, self.0.clone() * -1.)
    }
}

#[starlark_value(type = "ramp")]
impl<'v> StarlarkValue<'v> for RampValue {}

#[starlark_value(type = "layer")]
impl<'v> StarlarkValue<'v> for LayerValue {}

#[starlark_value(type = "material")]
impl<'v> StarlarkValue<'v> for MatValue {
    fn get_methods() -> Option<&'static Methods> {
        static RES: MethodsStatic = MethodsStatic::new("mat_methods", mat_methods);
        Some(RES.methods())
    }
}

fn this_field(v: Value) -> anyhow::Result<Field> {
    v.downcast_ref::<FieldValue>().map(|f| f.0.clone()).ok_or_else(|| anyhow::anyhow!("not a field"))
}

#[starlark_module]
fn field_methods(builder: &mut MethodsBuilder) {
    /// 0 at `a`, 1 at `b`, smoothly between; `a` may be the larger.
    fn step<'v>(#[starlark(this)] this: Value<'v>, a: Value<'v>, b: Value<'v>) -> anyhow::Result<FieldValue> {
        let (a, b) = (num(a, "step() `a`")?, num(b, "step() `b`")?);
        if a == b {
            anyhow::bail!("step() goes from one number to another; both are {a}");
        }
        Ok(FieldValue(this_field(this)?.step(a, b)))
    }

    /// Straight between points (x, y).
    fn curve<'v>(#[starlark(this)] this: Value<'v>, points: Value<'v>, heap: Heap<'v>) -> anyhow::Result<FieldValue> {
        let points = points2(points, heap, "curve()")?;
        if points.len() < 2 || points.windows(2).any(|w| w[1][0] < w[0][0]) {
            anyhow::bail!("curve() takes two points or more, (x, y) with x rising");
        }
        Ok(FieldValue(Field::Curve { of: Box::new(this_field(this)?), points }))
    }

    /// Up and down between 0 and 1, once every `period`.
    fn wave<'v>(#[starlark(this)] this: Value<'v>, period: Value<'v>) -> anyhow::Result<FieldValue> {
        Ok(FieldValue(Field::Wave { of: Box::new(this_field(this)?), period: num(period, "wave()")?.abs().max(1e-6) }))
    }

    fn pow<'v>(#[starlark(this)] this: Value<'v>, by: Value<'v>) -> anyhow::Result<FieldValue> {
        Ok(FieldValue(this_field(this)?.pow(num(by, "pow()")?)))
    }

    /// 1 less it.
    fn invert<'v>(#[starlark(this)] this: Value<'v>) -> anyhow::Result<FieldValue> {
        Ok(FieldValue(this_field(this)?.turned()))
    }

    /// Kept from 0 to 1, or between two numbers.
    fn clamp<'v>(#[starlark(this)] this: Value<'v>, #[starlark(default = 0)] lo: Value<'v>, #[starlark(default = 1)] hi: Value<'v>) -> anyhow::Result<FieldValue> {
        let low = Field::Op { how: How::Max, of: vec![this_field(this)?, Field::Num(num(lo, "clamp()")?)] };
        Ok(FieldValue(Field::Op { how: How::Min, of: vec![low, Field::Num(num(hi, "clamp()")?)] }))
    }
}

pub(crate) fn layers<'v>(v: Value<'v>, heap: Heap<'v>, what: &str) -> anyhow::Result<Vec<Layer>> {
    if let Some(l) = v.downcast_ref::<LayerValue>() {
        return Ok(l.0.clone());
    }
    if let Some(m) = v.downcast_ref::<MatValue>() {
        return Ok(m.0.layers.clone());
    }
    if let Some(n) = v.unpack_str() {
        return ready(n, &mats::Look::default());
    }
    if v.get_type() != "list" && v.get_type() != "tuple" {
        anyhow::bail!("{what} should be a layer, a material or a list of them, not {} `{}`", v.get_type(), v);
    }
    Ok(list(v, heap, what)?.into_iter().map(|l| layers(l, heap, what)).collect::<anyhow::Result<Vec<_>>>()?.concat())
}

#[starlark_module]
fn mat_methods(builder: &mut MethodsBuilder) {
    /// The same with more coats on top.
    fn add<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] more: Args<'v>, heap: Heap<'v>) -> anyhow::Result<MatValue> {
        let mut m = this.downcast_ref::<MatValue>().ok_or_else(|| anyhow::anyhow!("not a material"))?.0.clone();
        for l in more.items {
            m.layers.extend(layers(l, heap, "add()")?);
        }
        Ok(MatValue(m))
    }
}

fn ready(name: &str, l: &mats::Look) -> anyhow::Result<Vec<Layer>> {
    words::paint(name, l).map(|m| m.layers).ok_or_else(|| match nearest(name, &words::all()) {
        // A kind of one: "oak" is a wood.
        _ if mats::KINDS.iter().any(|m| m.1.contains(&name)) => { let of = mats::KINDS.iter().find(|m| m.1.contains(&name)).map_or("", |m| m.0); anyhow::anyhow!("{name:?} is a kind of {of}: tex.like({of:?}, kind={name:?})") }
        _ if name == "fur" => anyhow::anyhow!("\"fur\" is hair, not a picture: tex.body(f) paints a beast's Fur with the rest of it, and f.groom(\"fur\", color, on=\"<its material>\") grows it on anything else"),
        Some(n) => anyhow::anyhow!("no ready material {name:?}; did you mean {n:?}?"),
        None => anyhow::anyhow!("no ready material {name:?}; there are {}", words::all().join(", ")),
    })
}

pub(crate) fn color<'v>(v: Value<'v>, heap: Heap<'v>, what: &str) -> anyhow::Result<Rgb> {
    if let Some(s) = v.unpack_str() {
        return mats::hex(s).or_else(|| crate::render::material::named(s)).ok_or_else(|| anyhow::anyhow!("{what} should be a colour such as \"#8a6b4f\" or a word such as \"brown\", not {s:?}"));
    }
    if what.contains("glow") && (v.unpack_i32().is_some() || v.downcast_ref::<starlark::values::float::StarlarkFloat>().is_some()) {
        anyhow::bail!("{what} is the colour it shines in, such as \"#ffcc88\", not {v}. How strongly it does is said once for the material: material(\"Lamp\", glow=\"#ffcc88\", power=3)");
    }
    let shape = format!("{what} is a colour: \"#8a6b4f\", three numbers from 0 to 1, or tex.ramp(field, [(0, \"#3a2a1e\"), (1, \"#c9a26b\")]) for one that goes with a field");
    if v.downcast_ref::<FieldValue>().is_some() {
        anyhow::bail!("{shape}. Where a layer lies is its mask: tex.layer({}=\"#ff7a1a\", mask=<that field>)", if what.contains("glow") { "glow" } else { "color" });
    }
    let c = vecn::<3>(v, heap, what).map_err(|_| anyhow::anyhow!("{shape}, not `{v}`"))?;
    if c.iter().any(|x| !(0. ..=1.).contains(x)) {
        anyhow::bail!("{what} should be \"#8a6b4f\" or three numbers from 0 to 1, not `{v}`");
    }
    Ok(c.map(light))
}

fn colors<'v>(v: Value<'v>, heap: Heap<'v>, what: &str) -> anyhow::Result<Paint> {
    match v.downcast_ref::<RampValue>() {
        Some(r) => Ok(r.0.clone()),
        None => color(v, heap, what).map(Paint::One),
    }
}

fn above(v: f64, what: &str) -> anyhow::Result<f64> {
    if v > 0. { Ok(v) } else { anyhow::bail!("{what} should be above zero, is {v}") }
}

const KINDS: [(&str, Kind); 25] = [
    ("smooth", Kind::Smooth), ("fbm", Kind::Fbm), ("ridge", Kind::Ridge), ("cells", Kind::Cells), ("cracks", Kind::Cracks), ("spots", Kind::Spots), ("fibres", Kind::Fibres), ("wood", Kind::Wood),
    ("scratches", Kind::Scratches), ("weave", Kind::Weave), ("warp", Kind::Warp), ("knit", Kind::Knit), ("bricks", Kind::Bricks), ("brick", Kind::Brick), ("leaves", Kind::Leaves), ("leaf", Kind::Leaf), ("grain", Kind::Fibres),
    ("grit", Kind::Grit), ("crystals", Kind::Crystals), ("facets", Kind::Facets), ("rings", Kind::Rings), ("knots", Kind::Knots), ("end", Kind::End), ("veins", Kind::Veins), ("strokes", Kind::Strokes),
];

/// Flat shapes to stamp, in a square from -1 to 1.
pub fn shape(name: &str) -> anyhow::Result<Vec<Vec<[f64; 2]>>> {
    let round = |n: usize, r: &dyn Fn(usize) -> f64, from: f64| -> Vec<[f64; 2]> { (0..n).map(|i| { let a = (from + i as f64 / n as f64 * 360.).to_radians(); [a.cos() * r(i), a.sin() * r(i)] }).collect() };
    let mirrored = |half: &[[f64; 2]]| -> Vec<[f64; 2]> { half.iter().copied().chain(half.iter().rev().filter(|p| p[0] != 0.).map(|p| [-p[0], p[1]])).collect() };
    Ok(match name {
        "disc" => Vec::new(),
        "square" => vec![vec![[-1., -1.], [1., -1.], [1., 1.], [-1., 1.]]],
        "diamond" => vec![round(4, &|_| 1., 0.)],
        "triangle" => vec![round(3, &|_| 1., 90.)],
        "hexagon" => vec![round(6, &|_| 1., 0.)],
        "star" => vec![round(10, &|i| if i % 2 == 0 { 1. } else { 0.42 }, 90.)],
        "gear" => vec![round(48, &|i| if i % 6 < 3 { 1. } else { 0.78 }, 0.), round(20, &|_| 0.35, 0.)],
        "cross" => vec![vec![[-0.3, -1.], [0.3, -1.], [0.3, -0.3], [1., -0.3], [1., 0.3], [0.3, 0.3], [0.3, 1.], [-0.3, 1.], [-0.3, 0.3], [-1., 0.3], [-1., -0.3], [-0.3, -0.3]]],
        "shield" => vec![mirrored(&[[0., -1.], [0.35, -0.72], [0.66, -0.35], [0.8, 0.1], [0.82, 0.85], [0.4, 0.88], [0., 1.]])],
        "heart" => vec![mirrored(&[[0., -0.95], [0.5, -0.4], [0.92, 0.1], [0.98, 0.5], [0.78, 0.82], [0.45, 0.88], [0.15, 0.72], [0., 0.45]])],
        "arrow" => vec![vec![[0., 1.], [0.7, 0.2], [0.26, 0.2], [0.26, -1.], [-0.26, -1.], [-0.26, 0.2], [-0.7, 0.2]]],
        "chevron" => vec![vec![[-1., -0.6], [0., 0.2], [1., -0.6], [1., 0.], [0., 0.8], [-1., 0.]]],
        "bolt" => vec![vec![[0.15, 1.], [-0.6, -0.1], [-0.05, -0.1], [-0.25, -1.], [0.6, 0.2], [0.05, 0.2], [0.45, 1.]]],
        n => {
            const ALL: [&str; 13] = ["disc", "square", "diamond", "triangle", "hexagon", "star", "gear", "cross", "shield", "heart", "arrow", "chevron", "bolt"];
            match nearest(n, &ALL) {
                Some(m) => anyhow::bail!("stamp() has no shape {n:?}; did you mean {m:?}?"),
                None => anyhow::bail!("stamp() has no shape {n:?}; there are {}, or give loops of points from -1 to 1", ALL.join(", ")),
            }
        }
    })
}

fn green(b: &Bound) -> anyhow::Result<Green> {
    match b.string("green", "unreal")?.as_str() {
        "unreal" | "directx" | "down" => Ok(Green::Unreal),
        "godot" | "opengl" | "up" => Ok(Green::Godot),
        o => anyhow::bail!("{} should be \"unreal\" (green down) or \"godot\" (green up), not {o:?}", b.what("green")),
    }
}

/// Where the pictures go, of the ways a call has.
fn out(b: &Bound, usual: &str, ways: &[(&str, Out, &str)]) -> anyhow::Result<Out> {
    let o = b.string("out", usual)?;
    match ways.iter().find(|w| w.0 == o) {
        Some(w) => Ok(w.1),
        None => anyhow::bail!("{} is {}, not {o:?}", b.what("out"), ways.iter().map(|w| format!("{:?} ({})", w.0, w.2)).collect::<Vec<_>>().join(", ")),
    }
}

fn size(b: &Bound, default: u32) -> anyhow::Result<u32> {
    let n = b.uint("size", default, 64)?;
    if !n.is_power_of_two() {
        let (lo, hi) = (n.next_power_of_two() / 2, n.next_power_of_two().min(4096));
        anyhow::bail!("{} should be a power of two, as engines want it: {lo} or {hi}, not {n}", b.what("size"));
    }
    Ok(n)
}

/// A side in pixels said inside something, by the same rule as `size=`.
fn a_size(n: f64, what: &str) -> anyhow::Result<u32> {
    let m = n.clamp(64., 4096.) as u32;
    if n != m as f64 || !m.is_power_of_two() {
        anyhow::bail!("{what} `size` is a power of two from 64 to 4096, not {n}");
    }
    Ok(m)
}

fn many(name: &'static str, how: How, args: Args) -> anyhow::Result<FieldValue> {
    if args.items.len() < 2 {
        anyhow::bail!("tex.{name}() takes two fields or more");
    }
    Ok(FieldValue(Field::Op { how, of: args.items.iter().map(|v| field(*v, name)).collect::<anyhow::Result<_>>()? }))
}

/// A name in quotes or None, of those there are.
fn one_of(b: &Bound, name: &str, usual: Option<&str>, all: &[&str]) -> anyhow::Result<Option<String>> {
    let n = match b.get(name) { None => return Ok(usual.map(str::to_string)), Some(v) if v.is_none() => return Ok(None), Some(_) => b.string(name, "")? };
    known(&n, &b.what(name), all).map(Some)
}

fn known(n: &str, what: &str, all: &[&str]) -> anyhow::Result<String> {
    if all.contains(&n) { return Ok(n.to_string()) }
    match nearest(n, all) { Some(m) => anyhow::bail!("{what} has no {n:?}; did you mean {m:?}?"), None => anyhow::bail!("{what} is one of {}, not {n:?}", all.join(", ")) }
}

/// A design from a call's own words; `usual` is what is not said.
pub(crate) fn design<'v>(b: &Bound<'v>, heap: Heap<'v>, usual: Design) -> anyhow::Result<Design> {
    use crate::ornament::motif;
    let border = match b.get("border") {
        None => usual.border.clone(),
        Some(v) if v.is_none() => Vec::new(),
        Some(v) => match v.unpack_str() { Some(n) => vec![n.to_string()], None => list(v, heap, &b.what("border"))?.into_iter().map(|x| x.unpack_str().map(str::to_string).ok_or_else(|| anyhow::anyhow!("{} should be names", b.what("border")))).collect::<anyhow::Result<_>>()? },
    };
    for n in &border { known(n, &b.what("border"), &motif::BANDS)?; }
    let line = above(b.f64("line", usual.line)?, &b.what("line"))?;
    // In ranks, unless what goes where is said.
    let ranked = if b.knows("family") { one_of(b, "family", usual.family.as_deref(), &crate::ornament::rank::names())? } else { None };
    if ranked.is_some() && b.get("family").is_some() && b.get("fill").or(b.get("centre")).is_some_and(|v| !v.is_none()) { anyhow::bail!("{} says what each panel gets by its size: leave out fill= and centre=, or family=", b.what("family")) }
    let family = ranked.filter(|_| b.get("fill").is_none() && b.get("centre").is_none());
    if let Some(n) = b.get("fill").and_then(|v| v.unpack_str()).filter(|n| !motif::FILLS.contains(n) && crate::ornament::rank::names().contains(n)) {
        anyhow::bail!("{} is one pattern all over, {}; {n:?} is a family, which gives each panel what suits its size: family={n:?} in place of fill=", b.what("fill"), motif::FILLS.join(" "))
    }
    let d = Design {
        fill: one_of(b, "fill", usual.fill.as_deref().filter(|_| family.is_none()), &motif::FILLS)?.filter(|f| f != "plain"),
        family,
        border, line,
        centre: one_of(b, "centre", usual.centre.as_deref(), &motif::ROUNDS)?,
        size: above(b.f64("size", usual.size.max(line * 12.))?, &b.what("size"))?,
        wide: above(b.f64("wide", usual.wide.max(line * 5.))?, &b.what("wide"))?,
        gap: b.f64("gap", usual.gap)?.max(0.),
        round: b.f64("round", 0.)?.max(0.),
        high: b.f64("high", -1.)?,
        seed: b.uint("seed", 1, 0)?,
        every: b.knows("every") && b.bool("every", false)?,
        ..usual
    };
    if d.size < line * 6. { anyhow::bail!("{} is the largest curl or the repeat, in metres: at least six times line= ({line}), not {}", b.what("size"), d.size) }
    Ok(d)
}

/// A metal by its name, or a colour of paint: its colour, whether it is metal, and how rough.
fn metal<'v>(b: &Bound<'v>, what: &str, usual: Option<&str>, heap: Heap<'v>) -> anyhow::Result<(Option<Rgb>, f64, f64)> {
    let said = b.get("metal");
    let name = match said { Some(v) => v.unpack_str().map(str::to_string), None => match usual { Some(u) => Some(u.to_string()), None => return Ok((None, 0., 0.5)) } };
    let (tone, metal, rough) = match name.as_deref() {
        Some("gold") => ("#e2b55c", 1., 0.24),
        Some("silver") => ("#d9d7d0", 1., 0.24),
        Some("bronze") => ("#a9743f", 1., 0.34),
        Some("copper") => ("#c9774f", 1., 0.3),
        Some("iron") => ("#6d6a66", 1., 0.45),
        Some("steel") => ("#c3c3c4", 1., 0.26),
        Some("brass") => ("#c9a24e", 1., 0.28),
        Some(n) if !n.starts_with('#') => anyhow::bail!("{what}() `metal` is gold, silver, bronze, brass, copper, steel, iron, or a colour of paint such as \"#7a1f1f\", not {n:?}"),
        _ => return Ok((Some(color(said.expect("said"), heap, &format!("{what}() `metal`"))?), 0., 0.5)),
    };
    Ok((mats::hex(tone), metal, rough))
}

/// The set a call asks for: on every panel, on one `at=`, or `along=` a line.
fn set<'v>(b: &Bound<'v>, heap: Heap<'v>) -> anyhow::Result<orn::Set> {
    let place = match (b.get("at"), b.get("along")) {
        (Some(_), Some(_)) => anyhow::bail!("{} is on a panel at= a place or along= a line, not both", b.what("at")),
        (None, None) => orn::Place::Panels,
        (None, Some(v)) => {
            orn::Place::Along(lines(v, heap, &b.what("along"))?)
        }
        (Some(at), None) => {
            let v = b.get("across").ok_or_else(|| anyhow::anyhow!("{} needs across=, how large its panel is in metres: one number for a round one, (wide, high) for a square one", b.what("at")))?;
            let (size, round) = match num(v, "across") { Ok(n) => ([n; 2], true), Err(_) => (vecn::<2>(v, heap, &b.what("across"))?, false) };
            if size.iter().any(|x| *x <= 0.) { anyhow::bail!("{} should be above zero", b.what("across")) }
            orn::Place::At { at: vecn::<3>(at, heap, &b.what("at"))?, up: b.v3("up", [0., 0., 1.], heap)?, dir: b.get("dir").map(|v| vecn::<3>(v, heap, &b.what("dir"))).transpose()?, size, round }
        }
    };
    let along = matches!(place, orn::Place::Along(_));
    let usual = Design { family: (place == orn::Place::Panels).then(|| "acanthus".into()), border: if along { vec!["line".into(), "vine".into()] } else { vec!["line".into()] }, ..Default::default() };
    let design = design(b, heap, usual)?;
    if along && b.get("fill").or(b.get("centre")).is_some_and(|v| !v.is_none()) { anyhow::bail!("along= a line there are only bands: border= and wide=, no fill= or centre=") }
    Ok(orn::Set { design, place })
}

fn path<'v>(b: &Bound<'v>, heap: Heap<'v>) -> anyhow::Result<Way> {
    lines(b.get("points").expect("required"), heap, &b.what("points"))
}

/// A line, or a list of lines (f.seams(), f.line()), however deep. A point is (x, y, z) near the
/// surface, or six numbers: a place inside, and the way to look out of it.
pub(crate) fn lines<'v>(v: Value<'v>, heap: Heap<'v>, what: &str) -> anyhow::Result<Way> {
    fn into<'v>(v: Value<'v>, heap: Heap<'v>, what: &str, deep: u32, out: &mut Vec<Vec<On>>) -> anyhow::Result<()> {
        let items = list(v, heap, what)?;
        let point = |v: &Value<'v>| list(*v, heap, what).ok().filter(|p| p.first().is_some_and(|x| num(*x, what).is_ok()));
        if items.first().is_some_and(|i| point(i).is_some()) {
            if items.len() < 2 { anyhow::bail!("{what} should be two points or more") }
            out.push(items.iter().map(|v| match point(v) {
                Some(p) if p.len() == 6 => vecn::<6>(*v, heap, what).map(|[a, b, c, d, e, f]| On::Out([a, b, c], [d, e, f])),
                _ => vecn::<3>(*v, heap, what).map(On::Near),
            }).collect::<anyhow::Result<_>>()?);
            return Ok(());
        }
        if deep > 6 { anyhow::bail!("{what} is a line or a list of lines") }
        items.into_iter().try_for_each(|v| into(v, heap, what, deep + 1, out))
    }
    let mut out = Vec::new();
    into(v, heap, what, 0, &mut out)?;
    if out.is_empty() { anyhow::bail!("{what} should be two points or more") }
    Ok(Way(out))
}

#[starlark_module]
pub fn tex(builder: &mut GlobalsBuilder) {
    /// A pattern, 0 to 1: `size` is its largest feature's, in metres.
    fn noise<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, heap: Heap<'v>) -> anyhow::Result<FieldValue> {
        let b = bind("noise", &["kind", "size", "stretch", "octaves", "seed", "share", "wide", "shift", "rough", "warp"], 2, &args.items, &kwargs)?;
        let name = b.string("kind", "")?;
        let kind = KINDS.iter().find(|k| k.0 == name).map(|k| k.1).ok_or_else(|| {
            let all = KINDS.map(|k| k.0);
            match nearest(&name, &all) { Some(n) => anyhow::anyhow!("no noise {name:?}; did you mean {n:?}?"), None => anyhow::anyhow!("no noise {name:?}; there are {}", all.join(", ")) }
        })?;
        let size = above(b.f64("size", 1.)?, "noise() `size`")?;
        let long = match kind { Kind::Fibres => 20., Kind::Bricks | Kind::Brick => 3., _ => 1. };
        let stretch = match b.get("stretch") {
            None => [long, 1., 1.],
            Some(v) => match num(v, "stretch") { Ok(n) => [n, 1., 1.], Err(_) => vecn::<3>(v, heap, "noise() `stretch`")? },
        };
        if stretch.iter().any(|s| *s <= 0.) {
            anyhow::bail!("noise() `stretch` should be above zero");
        }
        let over = matches!(kind, Kind::Weave | Kind::Warp);
        let (rough, warp) = (b.f64("rough", 0.5)?, b.f64("warp", 0.)?);
        if !(0.1..=0.95).contains(&rough) {
            anyhow::bail!("noise() `rough` is how strong each finer layer is beside the one before: .5 cloud, .75 stone; not {rough}");
        }
        if !(0. ..=4.).contains(&warp) {
            anyhow::bail!("noise() `warp` is from 0 to 4 sizes, .3 to .8 for most stuffs, not {warp}");
        }
        let fine = b.get("rough").is_some() || warp > 0.;
        Ok(FieldValue(Field::Noise(Pattern {
            kind, size, stretch,
            // Rougher or warped, it goes down to what a pixel can show.
            octaves: b.uint("octaves", if over { 1 } else if fine { 0 } else { 5 }, u32::from(!fine))?.min(if fine { 12 } else { 10 }),
            rough, warp,
            seed: b.uint("seed", 1, 0)?,
            share: b.f64("share", 0.5)?.clamp(0., 1.),
            wide: b.f64("wide", if matches!(kind, Kind::Rings | Kind::Knots) { 0.4 } else { size * 0.02 })?.max(1e-6),
            shift: b.f64("shift", 0.5)?,
            fine: false,
            boards: 0.,
            laid: crate::tex::field::Lie::Model,
        })))
    }

    /// How open to the sky, by things up to `reach` away: 1 in the open, 0 closed in.
    fn ao(#[starlark(default = 0.1)] reach: Value) -> anyhow::Result<FieldValue> {
        Ok(FieldValue(Field::Ao(above(num(reach, "ao()")?, "ao() `reach`")?)))
    }

    /// 1 on an edge that stands out, 0 from `w` metres off it.
    fn edge(#[starlark(default = 0.004)] w: Value) -> anyhow::Result<FieldValue> {
        Ok(FieldValue(Field::Edge(above(num(w, "edge()")?, "edge() `w`")?)))
    }

    /// 1 on the very edge of the shape, 0 from `w` metres off: a line as thin as is said, where edge() is broad and soft. For paint rubbed off to a hair's width.
    fn rim(#[starlark(default = 0.001)] w: Value) -> anyhow::Result<FieldValue> {
        Ok(FieldValue(Field::Rim(above(num(w, "rim()")?, "rim() `w`")?)))
    }

    /// The same along the edges that lie in: the foot of a step, the floor of a cut.
    fn crease(#[starlark(default = 0.002)] w: Value) -> anyhow::Result<FieldValue> {
        Ok(FieldValue(Field::Crease(above(num(w, "crease()")?, "crease() `w`")?)))
    }

    /// 1 in a corner between things, 0 from `w` metres off.
    fn cavity(#[starlark(default = 0.01)] w: Value) -> anyhow::Result<FieldValue> {
        Ok(FieldValue(Field::Cavity(above(num(w, "cavity()")?, "cavity() `w`")?)))
    }

    /// 1 where it is thin, 0 where it is `reach` through.
    fn thin(#[starlark(default = 0.02)] reach: Value) -> anyhow::Result<FieldValue> {
        Ok(FieldValue(Field::Thin(above(num(reach, "thin()")?, "thin() `reach`")?)))
    }

    /// 1 on an outer corner that a hand or a holster `size` metres large meets first; 0 on a flat side, in a recess and at the lip of a slot narrower than that.
    fn proud(#[starlark(default = 0.012)] size: Value) -> anyhow::Result<FieldValue> {
        Ok(FieldValue(Field::Proud(above(num(size, "proud()")?, "proud() `size`")?)))
    }

    /// How far the painted height stands over what is `wide` round it: 1 at `by`.
    fn raised(wide: Value, by: Value) -> anyhow::Result<FieldValue> {
        Ok(FieldValue(Field::Raised { wide: above(num(wide, "raised()")?, "raised() `wide`")?, by: above(num(by, "raised()")?, "raised() `by`")? }))
    }

    /// How far it lies under.
    fn sunk(wide: Value, by: Value) -> anyhow::Result<FieldValue> {
        Ok(FieldValue(Field::Sunk { wide: above(num(wide, "sunk()")?, "sunk() `wide`")?, by: above(num(by, "sunk()")?, "sunk() `by`")? }))
    }

    /// Metres along x, y or z; or u and v, across and up the flat piece (or the tile).
    fn axis(name: &str) -> anyhow::Result<FieldValue> {
        Ok(FieldValue(match name {
            "x" => Field::Axis(0),
            "y" => Field::Axis(1),
            "z" => Field::Axis(2),
            "u" => Field::Flat(0),
            "v" => Field::Flat(1),
            o => anyhow::bail!("axis() is \"x\", \"y\", \"z\", \"u\" or \"v\", not {o:?}"),
        }))
    }

    /// 1 where the surface faces that way, 0 across, -1 away.
    fn facing<'v>(way: Value<'v>, heap: Heap<'v>) -> anyhow::Result<FieldValue> {
        Ok(FieldValue(Field::Facing(vecn::<3>(way, heap, "facing()")?)))
    }

    /// 0 at `a`, 1 at `b`.
    fn toward<'v>(a: Value<'v>, b: Value<'v>, heap: Heap<'v>) -> anyhow::Result<FieldValue> {
        Ok(FieldValue(Field::Toward(vecn::<3>(a, heap, "toward() `a`")?, vecn::<3>(b, heap, "toward() `b`")?)))
    }

    /// How many radii from a point: `r` is one number or three.
    fn ball<'v>(at: Value<'v>, r: Value<'v>, heap: Heap<'v>) -> anyhow::Result<FieldValue> {
        let r = match num(r, "r") { Ok(n) => [n; 3], Err(_) => vecn::<3>(r, heap, "ball() `r`")? };
        if r.iter().any(|x| *x <= 0.) {
            anyhow::bail!("ball() `r` should be above zero");
        }
        Ok(FieldValue(Field::Ball { at: vecn::<3>(at, heap, "ball() `at`")?, r }))
    }

    /// Metres outside a box between two corners; less than 0 inside.
    fn room<'v>(a: Value<'v>, b: Value<'v>, heap: Heap<'v>) -> anyhow::Result<FieldValue> {
        Ok(FieldValue(Field::Room(vecn::<3>(a, heap, "room() `a`")?, vecn::<3>(b, heap, "room() `b`")?)))
    }

    /// Metres off a line laid on the surface ("off"), the same with a sign ("side"), or along it ("along").
    fn line<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, heap: Heap<'v>) -> anyhow::Result<FieldValue> {
        let b = bind("line", &["points", "what"], 1, &args.items, &kwargs)?;
        let is = match b.string("what", "off")?.as_str() {
            "off" => LineIs::Off,
            "side" => LineIs::Side,
            "along" => LineIs::Along,
            o => anyhow::bail!("line() `what` is \"off\", \"side\" or \"along\", not {o:?}"),
        };
        Ok(FieldValue(Field::Line { points: path(&b, heap)?, is }))
    }

    /// Thread sewn along a line, `off` metres beside it: how high it stands, 0 to 1.
    fn stitch<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, heap: Heap<'v>) -> anyhow::Result<FieldValue> {
        let b = bind("stitch", &["points", "off", "long", "gap", "wide"], 1, &args.items, &kwargs)?;
        Ok(FieldValue(Field::Stitch { points: path(&b, heap)?, off: b.f64("off", 0.)?, long: above(b.f64("long", 0.0045)?, "stitch() `long`")?, gap: b.f64("gap", 0.0016)?.max(0.), wide: above(b.f64("wide", 0.0011)?, "stitch() `wide`")? }))
    }

    /// Two panels sewn together along a line: the groove, the cloth pulled in, and rows of thread. Layers.
    fn seam<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, heap: Heap<'v>) -> anyhow::Result<LayerValue> {
        let b = bind("seam", &["points", "thread", "rows", "deep", "wide", "long", "gap", "thick", "pucker"], 1, &args.items, &kwargs)?;
        let points = path(&b, heap)?;
        let thread = b.get("thread").map_or(Ok([0.35, 0.3, 0.22]), |v| color(v, heap, "seam() `thread`"))?;
        let rows = match b.get("rows") { None => vec![0.0045], Some(v) => list(v, heap, "seam() `rows`")?.into_iter().map(|v| num(v, "seam() `rows`")).collect::<anyhow::Result<_>>()? };
        let (deep, wide) = (b.f64("deep", 0.0009)?, above(b.f64("wide", 0.0016)?, "seam() `wide`")?);
        let (long, gap, thick) = (above(b.f64("long", 0.0045)?, "seam() `long`")?, b.f64("gap", 0.0016)?.max(0.), above(b.f64("thick", 0.0011)?, "seam() `thick`")?);
        let pucker = b.f64("pucker", 0.5)?.max(0.);
        let off = Field::Line { points: points.clone(), is: LineIs::Off };
        let along = Field::Line { points: points.clone(), is: LineIs::Along };
        let far = rows.iter().fold(wide * 2., |m, r| r.abs().max(m));
        let groove = off.clone().step(wide, wide * 0.15);
        // Swollen beside the seam, and drawn in between the stitches.
        let swell = off.clone().step(far * 3.2, far * 0.9);
        let mut out = vec![
            Layer { height: Some(swell.clone() * (deep * 0.55) + (Field::Wave { of: Box::new(along + Field::noise(Kind::Smooth, 0.03, 9) * 0.02), period: (long + gap) * 3.1 } * swell.clone()) * (deep * 0.5 * pucker)), ..Default::default() },
            Layer { color: Some(Paint::One([0.25, 0.23, 0.22])), height: Some(Field::Num(-deep)), mask: Some(groove), multiply: true, ..Default::default() },
            Layer { color: Some(Paint::One([0.72, 0.7, 0.68])), mask: Some(off.step(far * 2.4, wide) * (Field::noise(Kind::Fbm, 0.012, 8) * 0.8)), multiply: true, ..Default::default() },
        ];
        for r in rows {
            let s = Field::Stitch { points: points.clone(), long, gap, wide: thick, off: r };
            // The dent a stitch pulls, then the thread in it.
            let dent = Field::Stitch { points: points.clone(), long: long + gap * 0.5, gap: gap * 0.5, wide: thick * 2.6, off: r };
            out.push(Layer { height: Some(dent * (-thick * 0.35)), ..Default::default() });
            out.push(Layer { color: Some(Paint::One(thread)), rough: Some(Field::Num(0.72)), metal: Some(Field::Num(0.)), height: Some(s.clone() * (thick * 0.6)), mask: Some(s.step(0.02, 0.35)), ..Default::default() });
        }
        Ok(LayerValue(out))
    }

    /// Metal let into the surface along lines, as a bead that stands out of it; sunk=True: a groove. double=: two lines side by side, that far apart.
    fn inlay<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, heap: Heap<'v>) -> anyhow::Result<LayerValue> {
        let b = bind("inlay", &["lines", "wide", "metal", "rise", "sunk", "rough", "shade", "double", "glow"], 1, &args.items, &kwargs)?;
        let way = lines(b.get("lines").expect("required"), heap, "inlay() `lines`")?;
        let wide = above(b.f64("wide", 0.0035)?, "inlay() `wide`")?;
        let half = wide / 2.;
        let raise = b.f64("rise", wide * 0.35)?.max(0.);
        let sunk = b.bool("sunk", false)?;
        let shade = b.f64("shade", 0.5)?.clamp(0., 1.);
        let (tone, metal, rough) = metal(&b, "inlay", if sunk { None } else { Some("gold") }, heap)?;
        let rough = b.f64("rough", rough)?.clamp(0.02, 1.);
        let mut off = Field::Line { points: way, is: LineIs::Off };
        if let Some(d) = b.get("double") {
            let d = above(num(d, "inlay() `double`")?, "inlay() `double`")? / 2.;
            off = Field::Curve { of: Box::new(off), points: vec![[0., d], [d, 0.], [1. + d, 1.]] };
        }
        let round = Field::Pow { of: Box::new(off.clone().step(half, 0.)), by: 0.6 };
        let mut out = vec![Layer { color: Some(Paint::One([1. - shade; 3])), mask: Some(off.clone().step(half * 2.4, half * 0.9)), multiply: true, ..Default::default() }];
        let on = off.step(half, half * 0.72);
        out.push(match tone {
            // A groove alone keeps the colour of what it is cut in.
            None => Layer { height: Some(round * -raise), ..Default::default() },
            Some(c) => Layer {
                color: Some(Paint::Ramp(round.clone().step(0., 0.7), vec![c.map(|x| x * 0.5), c])),
                rough: Some(Field::noise(Kind::Fbm, wide * 3., 31) * 0.1 + Field::Num(rough)),
                metal: Some(Field::Num(metal)),
                height: Some(round * if sunk { -raise } else { raise }),
                mask: Some(on),
                glow: b.get("glow").map(|v| color(v, heap, "inlay() `glow`").map(Paint::One)).transpose()?,
                ..Default::default()
            },
        });
        Ok(LayerValue(out))
    }

    /// A flat shape laid on the surface at the point nearest `at`: 1 inside it.
    fn stamp<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, heap: Heap<'v>) -> anyhow::Result<FieldValue> {
        let b = bind("stamp", &["at", "size", "shape", "up", "dir", "ring", "soft", "deep"], 2, &args.items, &kwargs)?;
        let v = b.get("size").expect("required");
        let size = match num(v, "size") { Ok(n) => [n; 2], Err(_) => vecn::<2>(v, heap, "stamp() `size`")? };
        if size.iter().any(|s| *s <= 0.) {
            anyhow::bail!("stamp() `size` should be above zero");
        }
        let loops = match b.get("shape") {
            None => Vec::new(),
            Some(v) => match v.unpack_str() {
                Some(n) => shape(n)?,
                None => match points2(v, heap, "stamp() `shape`") {
                    Ok(one) => vec![one],
                    Err(_) => list(v, heap, "stamp() `shape`")?.into_iter().map(|l| points2(l, heap, "stamp() `shape`")).collect::<anyhow::Result<_>>()?,
                },
            },
        };
        let dir = b.get("dir").map(|v| vecn::<3>(v, heap, "stamp() `dir`")).transpose()?;
        Ok(FieldValue(Field::Stamp { at: b.v3("at", [0.; 3], heap)?, up: b.v3("up", [0., 0., 1.], heap)?, dir, size, loops, ring: b.f64("ring", 0.)?.max(0.), soft: b.f64("soft", 0.)?.max(0.), deep: b.f64("deep", size[0].max(size[1]))?.abs() }))
    }

    /// Bands, a medallion and filigree fitted to each panel of what it is painted on, to one `at=` a place, or a band `along=` a line: 1 on a line ("mask"), how high it stands ("crest"), metres off it ("off"), or 1 where the ground is cut down round it ("ground").
    fn ornament<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, heap: Heap<'v>) -> anyhow::Result<FieldValue> {
        const N: &[&str] = &["fill", "border", "centre", "line", "size", "wide", "gap", "round", "high", "seed", "at", "across", "up", "dir", "along", "what", "family"];
        let b = bind("ornament", N, 0, &args.items, &kwargs)?;
        let is = match b.string("what", "mask")?.as_str() {
            "mask" => orn::Is::Mask,
            "crest" => orn::Is::Crest,
            "off" => orn::Is::Off,
            "ground" => orn::Is::Ground,
            o => anyhow::bail!("ornament() `what` is \"mask\", \"crest\", \"off\" or \"ground\", not {o:?}"),
        };
        Ok(FieldValue(Field::Ornament { of: Box::new(set(&b, heap)?), is }))
    }

    /// The same ornament as layers. `how`: "etched" (its bands and field sunk and matted, what is drawn left at the plate's own height), "raised" on what is under it, "cut" in as grooves, "inlaid" flush, or "pierced" through. With no fill= and centre= it goes by rank: a `family` of motifs, the great panels with a field and a medallion, long ones with a band, small ones a border, and plain metal between.
    fn engrave<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, heap: Heap<'v>) -> anyhow::Result<LayerValue> {
        const N: &[&str] = &["fill", "border", "centre", "line", "size", "wide", "gap", "round", "high", "seed", "at", "across", "up", "dir", "along", "metal", "rise", "sunk", "rough", "shade", "glow", "family", "how", "deep", "every"];
        let b = bind("engrave", N, 0, &args.items, &kwargs)?;
        let of = Box::new(set(&b, heap)?);
        let is = |is| Field::Ornament { of: of.clone(), is };
        let line = of.design.line;
        const HOW: [&str; 5] = ["etched", "raised", "cut", "inlaid", "pierced"];
        // rise= and sunk= say how it is done too.
        let usual = if b.bool("sunk", false)? { "cut" } else if b.get("rise").is_some() || of.design.family.is_none() { "raised" } else { "etched" };
        let how = one_of(&b, "how", Some(usual), &HOW)?.expect("one of them when nothing is said");
        let sunk = how == "cut";
        let raise = if how == "inlaid" { 0. } else { above(b.f64("rise", line * match how.as_str() { "etched" => 0.10, "cut" => 0.32, _ => 0.4 })?, "engrave() `rise`")? };
        let deep = above(b.f64("deep", (line * 0.16).clamp(0.00015, 0.0008))?, "engrave() `deep`")?;
        let shade = b.f64("shade", match how.as_str() { "raised" => 0.55, "etched" => 0.35, _ => 0.25 })?.clamp(0., 1.);
        let (tone, metal, rough) = metal(&b, "engrave", Some("gold"), heap)?;
        let tone = tone.expect("gold when nothing is said");
        let rough = b.f64("rough", rough)?.clamp(0.02, 1.);
        let dark = tone.map(|x| x * 0.42);
        let mut out = Vec::new();
        if how == "etched" || how == "pierced" {
            // The ground round it is eaten away, matted with a punch and dark: what is drawn is left standing at the plate's own height.
            let ground = is(orn::Is::Ground) * is(orn::Is::Mask).turned();
            if how == "pierced" { return Ok(LayerValue(vec![Layer { alpha: Some(ground.clone().turned()), ..Default::default() }, Layer { color: Some(Paint::One(tone)), rough: Some(Field::Num(rough)), metal: Some(Field::Num(metal)), height: Some(is(orn::Is::Crest) * raise), mask: Some(is(orn::Is::Mask)), fill: 0., ..Default::default() }])) }
            // Steel blackened by the acid, whatever the drawing is gilt with: that in its colour too would be one brown ribbon.
            let black = [0.020, 0.019, 0.019];
            out.push(Layer {
                color: Some(Paint::Ramp(Field::noise(Kind::Fbm, line * 5., 47), vec![black, [0.062, 0.058, 0.054]])),
                rough: Some(Field::Num(0.62)), metal: Some(Field::Num(metal * 0.55)), height: Some(Field::Num(-deep)), mask: Some(ground), fill: 0.,
                grain: Some((crate::tex::grain::number("matted").expect("a tile"), 1.)), ..Default::default()
            });
        }
        // What is beside a line lies in its shade, and in old wax.
        out.push(Layer { color: Some(Paint::One([1. - shade; 3])), mask: Some(is(orn::Is::Off).step(line * 0.9, -line * 0.1)), multiply: true, ..Default::default() });
        let crest = is(orn::Is::Crest);
        let grain = Field::noise(Kind::Fbm, line * 6., 31);
        // Cut and no metal said: the thing's own, bright at the lips the graver left and black where the wax stays.
        if sunk && b.get("metal").is_none() {
            out.push(Layer {
                color: Some(Paint::Ramp(crest.clone().step(0.05, 0.70), vec![[1.15; 3], [0.34; 3], [0.10; 3], [0.055; 3]])),
                rough: Some(crest.clone().step(0.1, 0.8) * 0.45 + grain * 0.10 + Field::Num(0.22)),
                height: Some(crest * -raise), mask: Some(is(orn::Is::Mask)), fill: 0., multiply: true,
                glow: b.get("glow").map(|v| color(v, heap, "engrave() `glow`").map(Paint::One)).transpose()?,
                ..Default::default()
            });
            return Ok(LayerValue(out));
        }
        out.push(Layer {
            // In a groove the light is at its lips and the dirt at its bottom.
            color: Some(if sunk { Paint::Ramp(crest.clone().step(0.15, 0.95), vec![tone, tone.map(|x| x * 0.80), dark.map(|x| x * 0.35)]) } else { Paint::Ramp(crest.clone().step(0., if how == "raised" { 0.75 } else { 0.35 }), vec![dark, tone]) }),
            rough: Some(crest.clone().step(0.2, 0.9) * (-0.12) + grain * 0.12 + Field::Num(rough + 0.04)),
            metal: Some(Field::Num(metal)),
            height: Some(crest * if sunk { -raise } else { raise }),
            // Leaf of gold is thin: here and there it is rubbed through to what it was laid on.
            mask: Some(if how == "etched" { is(orn::Is::Mask) * Field::noise(Kind::Fbm, line * 26., 53).step(0.26, 0.36) } else { is(orn::Is::Mask) }),
            fill: 0.,
            glow: b.get("glow").map(|v| color(v, heap, "engrave() `glow`").map(Paint::One)).transpose()?,
            ..Default::default()
        });
        Ok(LayerValue(out))
    }

    /// A number for each part of the asset, 0 to 1.
    fn part() -> anyhow::Result<FieldValue> {
        Ok(FieldValue(Field::Part))
    }

    /// What the shape was marked with where it was worked, 0 to 1: "broken", "edge", "low" (pits, cracks, tool marks), "run" (melted), "use" (where hands go on grips), "beaten" (plates of armour); on land "rock", "soil", "flow" (water) and "high". 0 where it has no such mark.
    fn mark(name: &str) -> anyhow::Result<FieldValue> {
        const LAND: [&str; 5] = ["rock", "soil", "flow", "high", "wind"];
        if !mats::MARKS.contains(&name) && !LAND.contains(&name) {
            anyhow::bail!("mark() is one of {}, {}, not {name:?}", mats::MARKS.join(", "), LAND.join(", "));
        }
        Ok(FieldValue(Field::mark(name)))
    }

    fn min<'v>(#[starlark(args)] args: Args<'v>) -> anyhow::Result<FieldValue> {
        many("min", How::Min, args)
    }

    fn max<'v>(#[starlark(args)] args: Args<'v>) -> anyhow::Result<FieldValue> {
        many("max", How::Max, args)
    }

    /// Along `colors`, evenly spread, as the field goes from 0 to 1.
    fn ramp<'v>(by: Value<'v>, colors: Value<'v>, heap: Heap<'v>) -> anyhow::Result<RampValue> {
        let c = list(colors, heap, "ramp() `colors`")?.into_iter().map(|c| color(c, heap, "ramp() `colors`")).collect::<anyhow::Result<Vec<_>>>()?;
        if c.len() < 2 {
            anyhow::bail!("ramp() takes two colours or more");
        }
        Ok(RampValue(Paint::Ramp(field(by, "ramp() `by`")?, c)))
    }

    /// One coat. What it does not name stays as it was under it.
    fn layer<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, heap: Heap<'v>) -> anyhow::Result<LayerValue> {
        let b = bind("layer", &["color", "rough", "metal", "height", "mask", "fill", "glow", "multiply", "alpha", "grain", "level"], 0, &args.items, &kwargs)?;
        let f = |n: &str| b.get(n).map(|v| field(v, &b.what(n))).transpose();
        let paint = |n: &str| b.get(n).map(|v| colors(v, heap, &b.what(n))).transpose();
        let l = Layer { color: paint("color")?, rough: f("rough")?, metal: f("metal")?, height: f("height")?, mask: f("mask")?, fill: b.f64("fill", 0.)?.clamp(0., 1.), glow: paint("glow")?, multiply: b.bool("multiply", false)?, alpha: f("alpha")?, grain: b.get("grain").map(|v| grain_of(v, heap)).transpose()?, level: b.f64("level", 0.)?.clamp(0., 1.), lean: None, like: None };
        if l.color.is_none() && l.rough.is_none() && l.metal.is_none() && l.height.is_none() && l.glow.is_none() && l.alpha.is_none() && l.grain.is_none() && l.fill == 0. && l.level == 0. {
            anyhow::bail!("layer() says nothing: give it color, rough, metal, height, glow, alpha or grain");
        }
        if let Some(Field::Num(h)) = &l.height {
            if h.abs() > 0.05 {
                anyhow::bail!("layer() `height` is in metres: {h} is {} cm. A scratch is about .00003, a seam .001", h * 100.);
            }
        }
        Ok(LayerValue(vec![l]))
    }

    /// A material: coats from the bottom up.
    fn mat<'v>(#[starlark(args)] args: Args<'v>, heap: Heap<'v>) -> anyhow::Result<MatValue> {
        let layers = args.items.iter().map(|l| layers(*l, heap, "mat()")).collect::<anyhow::Result<Vec<_>>>()?.concat();
        Ok(MatValue(Mat { layers }))
    }

    /// A ready material by name, one of `mats::NAMES`.
    fn like<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, heap: Heap<'v>) -> anyhow::Result<MatValue> {
        let b = bind("like", &["name", "kind", "color", "wear", "dirt", "age", "moss", "damp", "rough", "scale", "seed", "rust", "heat", "weave", "under", "snow", "boards"], 1, &args.items, &kwargs)?;
        let share = |n: &str, d: f64| b.f64(n, d).and_then(|v| if (0. ..=1.).contains(&v) { Ok(v) } else { anyhow::bail!("{} is from 0 to 1, not {v}", b.what(n)) });
        let weave = match b.string("weave", "plain")?.to_lowercase() { w if matches!(w.as_str(), "linen" | "cloth" | "fabric") => "plain".into(), w => w };
        if !mats::WEAVES.contains(&weave.as_str()) {
            anyhow::bail!("like() `weave` is one of {}, not {weave:?}", mats::WEAVES.join(", "));
        }
        let name = b.string("name", "")?;
        let kind = b.get("kind").map(|_| b.string("kind", "")).transpose()?;
        if let Some(k) = &kind {
            let all = mats::KINDS.iter().find(|m| m.0 == name).map(|m| m.1).ok_or_else(|| anyhow::anyhow!("like({name:?}) has no kinds; {} have", mats::KINDS.map(|m| m.0).join(" and ")))?;
            if !all.contains(&k.as_str()) {
                anyhow::bail!("like({name:?}) `kind` is {}, not {k:?}", all.join(", "));
            }
        }
        let maybe = |n: &str| b.get(n).map(|_| share(n, 0.)).transpose();
        let l = mats::Look {
            kind,
            color: b.get("color").map(|v| color(v, heap, "like() `color`")).transpose()?,
            wear: share("wear", 0.4)?,
            dirt: share("dirt", 0.4)?,
            age: share("age", 0.4)?,
            // On land it is snow that lies on top: 0 none, 1 down to its foot.
            moss: maybe(if name == "land" { "snow" } else { "moss" })?,
            damp: share("damp", 0.)?,
            heat: share("heat", 0.)?,
            rough: b.get("rough").map(|_| share("rough", 0.5)).transpose()?,
            scale: above(b.f64("scale", 1.)?, "like() `scale`")?,
            seed: b.uint("seed", 1, 0)?,
            rust: maybe("rust")?,
            weave,
            under: b.string("under", "steel")?,
            boards: b.get("boards").map(|_| b.f64("boards", 0.).and_then(|w| if w == 0. || (0.02..=2.).contains(&w) { Ok(w) } else { anyhow::bail!("like() `boards` is how wide the boards are in metres, .02 to 2, or 0 for wood of one piece, not {w}") })).transpose()?,
        };
        ready(&l.under, &mats::Look::default())?;
        Ok(MatValue(Mat { layers: ready(&name, &l)? }))
    }

    /// What years do to any stone, brick, plaster or clay, by its shape: fresh breaks, stains, streaks, pale edges, dirt where nothing rubs, moss, damp. Layers, to go over your own.
    fn age<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, heap: Heap<'v>) -> anyhow::Result<LayerValue> {
        let b = bind("age", &["age", "wear", "dirt", "moss", "damp", "color", "scale", "seed"], 0, &args.items, &kwargs)?;
        let share = |n: &str, d: f64| b.f64(n, d).and_then(|v| if (0. ..=1.).contains(&v) { Ok(v) } else { anyhow::bail!("{} is from 0 to 1, not {v}", b.what(n)) });
        Ok(LayerValue(mats::years(&mats::Look {
            color: b.get("color").map(|v| color(v, heap, "age() `color`")).transpose()?,
            age: share("age", 0.5)?, wear: share("wear", 0.4)?, dirt: share("dirt", 0.5)?, moss: Some(share("moss", 0.)?), damp: share("damp", 0.)?,
            scale: above(b.f64("scale", 1.)?, "age() `scale`")?, seed: b.uint("seed", 1, 0)?, ..Default::default()
        })))
    }

    /// All that a human() body is painted with, by material: `f.texture(tex.body(f, skin="#c68a6b") | {"Shirt": ...})`. Lips, cheeks, brows, lids and nails lie where the body has them.
    fn body<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("body", &["on", "skin", "eyes", "hair", "lips", "brows", "blush", "stubble", "freckles", "scalp", "rough", "seed", "under", "top", "coat", "pattern", "nose", "mane", "horn", "marks"], 1, &args.items, &kwargs)?;
        let heap = eval.heap();
        if let Some(r) = crate::star_figure::beast_of(b.get("on").expect("required"), eval)? {
            let made = crate::tex::hide::body(&r, &crate::star_beast::looks(&b, &r, heap)?).map_err(|e| anyhow::anyhow!(e))?;
            return Ok(heap.alloc(starlark::values::dict::AllocDict(made.into_iter().map(|(n, m)| (n, MatValue(m))).collect::<Vec<_>>())));
        }
        if let Some(n) = ["coat", "pattern", "nose", "mane", "horn", "marks"].iter().find(|n| b.get(n).is_some()) {
            anyhow::bail!("body() `{n}` is a beast's; a person has skin, eyes, hair, lips, brows, blush, stubble, freckles");
        }
        let (r, grown) = crate::star_figure::human_of(b.get("on").expect("required"), eval)?;
        // Strands bring their own colour: the skin under them has only a shade of it.
        let of = |is: &dyn Fn(&crate::star_figure::Grown) -> bool| grown.iter().filter(|g| is(g)).find_map(|g| g.1).map(|c| c.map(f64::from));
        let (strands, browed) = (of(&|g| g.2), of(&|g| g.0 == "brows"));
        let share = |n: &str, d: f64| b.f64(n, d).and_then(|v| if (0. ..=1.).contains(&v) { Ok(v) } else { anyhow::bail!("{} is from 0 to 1, not {v}", b.what(n)) });
        let col = |n: &str| b.get(n).map(|v| color(v, heap, &format!("body() `{n}`"))).transpose();
        let tone = |n: &str| b.get(n).map(|v| crate::star_groom::tone(v, heap, &format!("body() `{n}`"))).transpose();
        let own = |n: &str, d: &str| col(n).map(|c| c.unwrap_or_else(|| mats::hex(d).unwrap_or([0.5; 3])));
        let brute = crate::rig::human::brute::colours(&r.kind);
        // Said or not, one is painted on a body that is not grown, whatever is over it. An ogre has breeches of hide and no more.
        let quilted = brute.is_none() && crate::star_figure::armed(b.get("on").expect("required"), eval)?;
        let top = if b.get("top").is_some() { b.bool("top", true)? } else { r.age < 18. || brute.is_none() && !crate::star_figure::shirted(b.get("on").expect("required"), eval)? };
        if !top && r.age < 18. {
            anyhow::bail!("body() `top` is always there on a body younger than 18: leave it out");
        }
        let k = crate::tex::skin::Looks {
            skin: col("skin")?.or(brute.map(|b| b.0)).map_or_else(|| own("skin", "#c68a6b"), Ok)?, eyes: col("eyes")?.or(brute.map(|b| b.1)).map_or_else(|| own("eyes", "#5d6b3f"), Ok)?, hair: tone("hair")?.or(strands).or(r.hair.as_ref().and_then(|h| h.color)).map_or_else(|| mats::hex("#3a2618").ok_or_else(|| anyhow::anyhow!("a colour")), Ok)?, lips: col("lips")?, brows: tone("brows")?.or(browed), fine_brows: r.brows && r.bare_brow,
            blush: share("blush", 0.5)?, stubble: share("stubble", if grown.iter().any(|g| g.0 == "stubble") { 0.6 } else { 0. })?, freckles: share("freckles", 0.)?, scalp: share("scalp", if r.hair.is_some() { 0.9 } else if grown.iter().any(|g| g.2) { 0.6 } else { 0. })?, rough: share("rough", 0.5)?, under: own("under", if brute.is_some() { "#4b3423" } else if quilted { "#94836a" } else { "#6b7078" })?, top, quilted, seed: b.uint("seed", 1, 0)?,
        };
        crate::star_figure::hairs(b.get("on").expect("required"), eval, k.brows, if grown.iter().any(|g| g.0 == "stubble") { 0. } else { k.stubble })?;
        let made = crate::tex::skin::body(&r, &k).map_err(|e| anyhow::anyhow!(e))?;
        Ok(heap.alloc(starlark::values::dict::AllocDict(made.into_iter().map(|(n, m)| (n, MatValue(m))).collect::<Vec<_>>())))
    }

    /// A picture that repeats, `metres` a side, written as `<name>_BC.png`, `_N.png` and `_ORM.png`.
    fn tile<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<NoneType> {
        let b = bind("tile", &["name", "mat", "size", "metres", "green", "out"], 2, &args.items, &kwargs)?;
        let heap = eval.heap();
        let s = store(eval)?;
        let t = Tile { name: b.string("name", "")?, size: size(&b, 1024)?, metres: above(b.f64("metres", 1.)?, "tile() `metres`")?, layers: layers(b.get("mat").expect("required"), heap, "tile() `mat`")?, green: green(&b)?, out: out(&b, "png", &[("png", Out::Png, "pictures"), ("png16", Out::Png16, "with normals in 16 bits"), ("dds", Out::Dds, "packed for the graphics card")])?, span: here(eval, &s.file) };
        let mut r = s.recipe.borrow_mut();
        if t.name.is_empty() || !t.name.chars().all(|c| c.is_alphanumeric() || "_-".contains(c)) {
            anyhow::bail!("tile() `name` becomes file names: letters, digits, _ and -, not {:?}", t.name);
        }
        if r.tiles.iter().any(|o| o.name == t.name) {
            anyhow::bail!("there is already a tile named {}", t.name);
        }
        r.tiles.push(t);
        Ok(NoneType)
    }
}

/// `material("Veil", like="veil", sheer=.6)`, read.
pub(crate) fn stuff_of<'v>(args: &[Value<'v>], kwargs: &Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<crate::tex::stuff::Stuff> {
    use crate::tex::stuff::Stuff;
    let b = bind("material", &["name", "like", "color", "rough", "metal", "glow", "power", "sheer", "glass", "ior", "depth", "soft", "coat", "coat_rough", "sheen", "sheen_color", "cut", "two_sided", "emit", "through", "other"], 1, args, kwargs)?;
    let heap = eval.heap();
    let name = b.string("name", "")?;
    if name.is_empty() {
        anyhow::bail!("material() needs the name a part's `mat` has");
    }
    let mut s = match b.get("like") {
        None => Stuff::default(),
        Some(_) => {
            let k = b.string("like", "")?;
            words::stuff(&k).ok_or_else(|| match nearest(&k, &words::all()) {
                Some(n) => anyhow::anyhow!("no material() is like {k:?}; did you mean {n:?}?"),
                None => anyhow::anyhow!("no material() is like {k:?}; there are {}", words::all().join(", ")),
            })?
        }
    };
    let part = |k: &str, lo: f64, hi: f64| -> anyhow::Result<Option<f64>> {
        b.get(k).map(|v| num(v, &b.what(k)).and_then(|x| if (lo..=hi).contains(&x) { Ok(x) } else { anyhow::bail!("{} goes from {lo} to {hi}, is {x}", b.what(k)) })).transpose()
    };
    let paint = |k: &str| b.get(k).map(|v| color(v, heap, &b.what(k))).transpose();
    s.name = name;
    s.span = here(eval, &store(eval)?.file);
    s.color = paint("color")?.or(s.color);
    s.glow = paint("glow")?.or(paint("emit")?).or(s.glow);
    s.sheen_color = paint("sheen_color")?.or(s.sheen_color);
    // One colour said of leaves: the others are its own, a little lighter and yellower.
    s.other = paint("other")?.or(if b.get("color").is_some() && s.other.is_some() { s.color.map(|c| if c[0] > 0.62 && c[2] < c[0] * 0.5 { [c[0] * 0.92, c[1] * 0.88, c[2] * 0.70] } else { [c[0] * 1.45 + 0.012, c[1] * 1.18 + 0.006, c[2] * 1.02].map(|x| x.min(0.95)) }) } else { s.other });
    for (k, hi, to) in [("rough", 1., &mut s.rough), ("metal", 1., &mut s.metal), ("power", 1e4, &mut s.power), ("coat_rough", 1., &mut s.coat_rough), ("cut", 1., &mut s.cut)] {
        *to = part(k, 0., hi)?.or(*to);
    }
    (s.ior, s.depth) = (part("ior", 1., 4.)?.or(s.ior), part("depth", 0., 1e5)?.or(s.depth));
    for (k, hi, to) in [("sheer", 1., &mut s.sheer), ("glass", 1., &mut s.glass), ("soft", 1., &mut s.soft), ("coat", 1., &mut s.coat), ("sheen", 1., &mut s.sheen), ("through", 1., &mut s.through)] {
        *to = part(k, 0., hi)?.unwrap_or(*to);
    }
    if b.get("two_sided").is_some() {
        s.two_sided = Some(b.bool("two_sided", true)?);
    }
    if s.sheer > 0. && (s.glass > 0. || s.cut.is_some()) {
        anyhow::bail!("material({:?}) is sheer, and {}: a cloth seen through, glass, or one with holes cut, one of them", s.name, if s.glass > 0. { "glass" } else { "cut" });
    }
    if s == (Stuff { name: s.name.clone(), span: s.span.clone(), ..Default::default() }) {
        anyhow::bail!("material({:?}) says nothing: like=\"veil\", or glow, sheer, glass, soft, coat, sheen, cut, color, rough, metal", s.name);
    }
    Ok(s)
}

/// `grain="oak"`, or ("oak", 1.5) for one half as large again: the fine tile of a coat.
fn grain_of<'v>(v: Value<'v>, heap: Heap<'v>) -> anyhow::Result<(u8, f64)> {
    let pair = if v.unpack_str().is_some() { Vec::new() } else { list(v, heap, "layer() `grain`")? };
    let (name, large) = match pair[..] { [n, k] => (n, num(k, "layer() `grain` size")?), _ => (v, 1.) };
    let name = name.unpack_str().ok_or_else(|| anyhow::anyhow!("layer() `grain` is the name of a fine tile, \"none\", or (name, times its size), not {}", v.get_type()))?;
    if !(0.25..=4.).contains(&large) { anyhow::bail!("layer() `grain` size is .25 to 4 times its own, not {large}") }
    if let Some(n) = words::tile(&name.to_lowercase()) { return Ok((n, large)) }
    let name = known(name, "layer() `grain`", &crate::tex::grain::names())?;
    Ok((crate::tex::grain::number(&name).expect("known"), large))
}

/// `texture(...)` of an asset or a figure, read; its material names are looked at later.
pub(crate) fn texture_of<'v>(args: &[Value<'v>], kwargs: &Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Texture> {
    let b = bind("texture", &["mats", "size", "margin", "light", "high", "cage", "over", "dense", "uv", "green", "out", "lightmap", "sets", "grain"], 1, args, kwargs)?;
    let heap = eval.heap();
    let s = store(eval)?;
    let span = here(eval, &s.file);
    let v = b.get("mats").expect("required");
    let d = DictRef::from_value(v).ok_or_else(|| anyhow::anyhow!("texture() `mats` is what each material looks like: {{\"Steel\": tex.like(\"steel\")}}, not {}", v.get_type()))?;
    let mut mats = Vec::new();
    for (k, v) in d.iter() {
        let k = k.unpack_str().ok_or_else(|| anyhow::anyhow!("texture() `mats` names materials by text"))?;
        mats.push((k.to_string(), Mat { layers: layers(v, heap, &format!("texture() `mats` {k:?}"))? }));
    }
    let size = size(&b, 2048)?;
    let mut dense = Vec::new();
    if let Some(v) = b.get("dense") {
        let d = DictRef::from_value(v).ok_or_else(|| anyhow::anyhow!("texture() `dense` is {{\"Material\": 1.5}}: times the usual pixels"))?;
        for (k, v) in d.iter() {
            let k = k.unpack_str().unwrap_or_default();
            if !mats.iter().any(|m| m.0 == k) {
                anyhow::bail!("texture() `dense` names {k:?}, which `mats` does not");
            }
            let n = num(v, "texture() `dense`")?;
            if !(0.05..=8.).contains(&n) {
                anyhow::bail!("texture() `dense` is from .05 to 8, not {n}");
            }
            dense.push((k.to_string(), n));
        }
    }
    let margin = b.uint("margin", (size / 256).max(2), 1)?.min(64);
    let sets = b.get("sets").map_or(Ok(Vec::new()), |v| sets_of(v, heap, &mats, size, margin))?;
    if b.get("dense").is_none() {
        // A face is looked at closest: what tex.body() painted has more pixels there by itself.
        let face = |m: &Mat| m.layers.iter().flat_map(|l| l.fields()).any(|f| { let mut is = false; f.each(&mut |x| is |= matches!(x, Field::Face { .. } | Field::Visage(_))); is });
        let hide = |m: &Mat| m.layers.iter().flat_map(|l| l.fields()).any(|f| { let mut is = false; f.each(&mut |x| is |= matches!(x, Field::Pelt { .. })); is });
        if mats.iter().any(|m| hide(&m.1)) {
            dense = crate::tex::hide::DENSE.iter().filter(|d| mats.iter().any(|m| m.0 == d.0)).map(|d| (d.0.to_string(), d.1)).collect();
        } else if mats.iter().any(|m| face(&m.1)) {
            dense = crate::tex::skin::DENSE.iter().filter(|d| mats.iter().any(|m| m.0 == d.0)).map(|d| (d.0.to_string(), d.1)).collect();
        }
    }
    let part = |v: Value<'v>| -> anyhow::Result<Part> {
        let (v, mat) = match v.downcast_ref::<SolidValue>() {
            Some(_) => (v, None),
            None => {
                let p = list(v, heap, "texture() `high`")?;
                (*p.first().ok_or_else(|| anyhow::anyhow!("texture() `high` is solids, or (solid, \"Material\")"))?, p.get(1).and_then(|m| m.unpack_str()).map(str::to_string))
            }
        };
        let shape: Shape = crate::star_solid::shape_of(v, "what texture() `high` holds")?;
        Ok(Part { shape, mat: mat.or_else(|| mats.first().map(|m| m.0.clone())).unwrap_or_default(), inside: None, xf: Xf::IDENTITY, grain: 0, uv: Uv::Kept, uvscale: 1., wear_all: 0., offset: false, span: span.clone() })
    };
    let high = match b.get("high") {
        None => Vec::new(),
        Some(v) if v.downcast_ref::<SolidValue>().is_some() => vec![part(v)?],
        Some(v) => list(v, heap, "texture() `high`")?.into_iter().map(part).collect::<anyhow::Result<_>>()?,
    };
    let grain = match b.get("grain") {
        Some(v) if v.unpack_bool().is_some() => f64::from(v.unpack_bool() == Some(true)),
        _ => { let g = b.f64("grain", 1.)?; if (0. ..=3.).contains(&g) { g } else { anyhow::bail!("texture() `grain` is how strong the fine tiles of the materials are, 0 (none) to 3, not {g}") } }
    };
    let mut over = b.get("over").map_or(Ok(Vec::new()), |v| layers(v, heap, "texture() `over`"))?;
    if grain == 0. {
        mats.iter_mut().flat_map(|m| &mut m.1.layers).chain(&mut over).for_each(Layer::whole);
    }
    Ok(Texture {
        size,
        auto: b.get("size").is_none(),
        quick: None,
        rough: false,
        shown: None,
        margin,
        sets,
        light: b.bool("light", false)?,
        plain: !b.bool("light", true)?,
        high,
        cage: b.get("cage").map(|_| above(b.f64("cage", 0.)?, "texture() `cage`")).transpose()?,
        over,
        dense,
        keep: match b.string("uv", "auto")?.as_str() {
            "auto" => false,
            "keep" => true,
            o => anyhow::bail!("texture() `uv` is \"auto\" or \"keep\", not {o:?}"),
        },
        green: green(&b)?,
        out: out(&b, "glb", &[("glb", Out::Glb, "in the file"), ("png", Out::Png, "beside it"), ("both", Out::Both, "in it and beside it"), ("png16", Out::Png16, "beside it, normals in 16 bits"), ("dds", Out::Dds, "beside it, packed for the graphics card")])?,
        lightmap: b.bool("lightmap", false)?,
        grain,
        mats,
        span,
    })
}

/// `sets={"Head": ["Skin", "Eyes"], "Trim": {"mats": ["Trim"], "size": 512}}`: a name, and which of
/// `mats` it takes from the rest.
fn sets_of<'v>(v: Value<'v>, heap: Heap<'v>, mats: &[(String, Mat)], size: u32, margin: u32) -> anyhow::Result<Vec<Set>> {
    let d = DictRef::from_value(v).ok_or_else(|| anyhow::anyhow!("texture() `sets` is {{\"Head\": [\"Skin\", \"Eyes\"]}}: a name and the materials with pictures of their own, not {}", v.get_type()))?;
    let mut out: Vec<Set> = Vec::new();
    for (k, v) in d.iter() {
        let name = k.unpack_str().filter(|n| !n.is_empty() && n.chars().all(|c| c.is_ascii_alphanumeric() || c == '_')).ok_or_else(|| anyhow::anyhow!("texture() `sets` are named by letters, digits and _ (\"Head\" makes M_<Asset>_Head), not {k}"))?.to_string();
        let what = format!("texture() `sets` {name:?}");
        let (mut some, mut own, mut gap) = (v, size, None);
        if let Some(o) = DictRef::from_value(v) {
            for (k, _) in o.iter() {
                let k = k.unpack_str().unwrap_or_default();
                if !["mats", "size", "margin"].contains(&k) {
                    anyhow::bail!("{what} has no `{k}`: it takes mats, size and margin");
                }
            }
            some = o.get_str("mats").ok_or_else(|| anyhow::anyhow!("{what} says no `mats`: the materials it is of"))?;
            if let Some(v) = o.get_str("size") {
                own = a_size(num(v, &format!("{what} `size`"))?, &what)?;
            }
            gap = o.get_str("margin").map(|v| num(v, &format!("{what} `margin`"))).transpose()?.map(|m| (m.max(1.) as u32).min(64));
        }
        let some: Vec<String> = match some.unpack_str() {
            Some(s) => vec![s.to_string()],
            None => list(some, heap, &what)?.into_iter().map(|m| m.unpack_str().map(str::to_string).ok_or_else(|| anyhow::anyhow!("{what} names materials by text"))).collect::<anyhow::Result<_>>()?,
        };
        if some.is_empty() {
            anyhow::bail!("{what} has no materials");
        }
        for m in &some {
            if !mats.iter().any(|x| x.0 == *m) {
                let names: Vec<&str> = mats.iter().map(|m| m.0.as_str()).collect();
                anyhow::bail!("{what} takes {m:?}, which `mats` does not paint; {}", match nearest(m, &names) { Some(n) => format!("did you mean {n:?}?"), None => format!("it paints {}", names.join(", ")) });
            }
            if let Some(s) = out.iter().find(|s| s.mats.contains(m)) {
                anyhow::bail!("texture() `sets` has {m:?} in both {:?} and {name:?}: a material is in one", s.name);
            }
        }
        let gap = gap.unwrap_or(if own == size { margin } else { (own / 256).max(2) });
        out.push(Set { name, mats: some, size: own, margin: gap });
    }
    Ok(out)
}

/// Said when a name in `mats` is none of the model's.
pub(crate) fn unknown(t: &Texture, have: &[String], of: &str) -> Vec<Warning> {
    let names: Vec<&str> = have.iter().map(String::as_str).collect();
    t.mats.iter().filter(|m| !have.contains(&m.0)).map(|m| Warning {
        at: t.span.clone(),
        message: format!("texture() paints {:?}, but {of} has no such material", m.0),
        fix: match nearest(&m.0, &names) { Some(n) => format!("use {n:?}"), None => format!("its materials are {}", names.join(", ")) },
    }).collect()
}
