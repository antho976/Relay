//! `solid.*` in a recipe: shapes as values, worked on by cutting, joining, bevelling and
//! bending, then put in an asset with `a.add(shape, mat)`. Nothing is made here either: each call
//! wraps the expression in one more step.

use crate::recipe::{CordOn, Extra, Sculpt, Shape, Shatter, Solid, Step};
use crate::starlib::*;
use crate::tex::field::Field;
use allocative::Allocative;
use relay_mesh::math::Xf;
use starlark::any::ProvidesStaticType;
use starlark::environment::{GlobalsBuilder, Methods, MethodsBuilder, MethodsStatic};
use starlark::eval::Evaluator;
use starlark::starlark_module;
use starlark::starlark_simple_value;
use starlark::values::tuple::UnpackTuple;
use starlark::values::{Heap, NoSerialize, StarlarkPagablePanic, StarlarkValue, Value, ValueLike};
use starlark_derive::starlark_value;
use starlark_map::small_map::SmallMap;

#[derive(Debug, ProvidesStaticType, NoSerialize, Allocative, StarlarkPagablePanic)]
pub struct SolidValue {
    #[allocative(skip)]
    pub shape: Shape,
}
starlark_simple_value!(SolidValue);

impl std::fmt::Display for SolidValue {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        write!(f, "solid({})", self.shape.name())
    }
}

#[starlark_value(type = "solid")]
impl<'v> StarlarkValue<'v> for SolidValue {
    fn get_methods() -> Option<&'static Methods> {
        static RES: MethodsStatic = MethodsStatic::new("solid_methods", |b| { solid_methods(b); crate::star_model::methods(b) });
        Some(RES.methods())
    }
}

/// What `shatter(n, ..)` gives `done()`.
#[derive(Debug, ProvidesStaticType, NoSerialize, Allocative, StarlarkPagablePanic)]
pub struct ShatterValue(#[allocative(skip)] pub Shatter);
starlark_simple_value!(ShatterValue);

impl std::fmt::Display for ShatterValue {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        write!(f, "shatter({})", self.0.n)
    }
}

#[starlark_value(type = "shatter")]
impl<'v> StarlarkValue<'v> for ShatterValue {}

pub fn shape_of(v: Value, what: &str) -> anyhow::Result<Shape> {
    v.downcast_ref::<SolidValue>().map(|s| s.shape.clone()).ok_or_else(|| anyhow::anyhow!("{what} should be a solid, such as solid.box((1, 1, 1)), not {} `{}`", v.get_type(), v))
}

fn step(s: Solid) -> SolidValue {
    SolidValue { shape: Shape::Solid(Box::new(s)) }
}

/// One more thing sculpted: straight after another, both are done in one go.
fn sculpted<'v>(this: Value<'v>, b: &Bound<'v>, one: Step) -> anyhow::Result<SolidValue> {
    let of = shape_of(this, b.fname)?;
    let fine = b.get("fine").map(|v| num(v, &b.what("fine")).and_then(|x| more(x, &b.what("fine")))).transpose()?;
    if let Shape::Solid(s) = &of {
        if let Solid::Sculpt(s) = &**s {
            let mut s = s.clone();
            s.steps.push(one);
            s.fine = match (s.fine, fine) { (Some(a), Some(b)) => Some(a.min(b)), (a, b) => a.or(b) };
            return Ok(step(Solid::Sculpt(s)));
        }
    }
    Ok(step(Solid::Sculpt(Box::new(Sculpt { of, fine, share: 1, steps: vec![one] }))))
}

/// A size in metres, or none for one that suits the body.
fn size(b: &Bound, name: &str) -> anyhow::Result<Option<f64>> {
    b.get(name).map(|v| num(v, &b.what(name)).and_then(|x| more(x, &b.what(name)))).transpose()
}

fn grain(b: &Bound) -> anyhow::Result<Option<u8>> {
    b.get("grain").map(|_| axis(b, "grain", "x")).transpose()
}

pub(crate) fn seed(b: &Bound) -> anyhow::Result<u32> {
    Ok(b.uint("seed", 1, 0)? % 1_000_000)
}

pub(crate) fn share(b: &Bound, name: &str, usual: f64) -> anyhow::Result<f64> {
    let v = b.f64(name, usual)?;
    if (0. ..=1.).contains(&v) { Ok(v) } else { anyhow::bail!("{} is from 0 to 1, not {v}", b.what(name)) }
}

/// A field for a solid's skin, which has no picture yet and so no painted height.
pub(crate) fn on_skin(v: Value, what: &str) -> anyhow::Result<Field> {
    let f = crate::star_tex::field(v, what)?;
    let mut no = false;
    f.each(&mut |x| no |= matches!(x, Field::Raised { .. } | Field::Sunk { .. }));
    if no {
        anyhow::bail!("{what} asks for tex.raised or tex.sunk, which are of painted height; on a solid use tex.edge(w) or tex.cavity(w)");
    }
    Ok(f)
}

const MARKS: [&str; 4] = ["broken", "edge", "low", "run"];

/// What goes on a garment of another material than it: worked out on it, and worn as it is.
fn beside(this: Value, what: &str, extra: Extra) -> anyhow::Result<SolidValue> {
    let only = || anyhow::anyhow!("{what}() is for a garment, cloth.wear(..), before anything else is done to it; {}", match what {
        "belt" => "over anything else a belt is a strap round the waist, solid.loft of a flat section along solid.catmull([.., closed]), or the garment under it with its own .belt()",
        "buttons" | "zip" => "on other cloth they are small solids set in a row, a.add(solid.lathe(..), \"Horn\", at=..)",
        _ => "on another strap it is solid.buckle(w)",
    });
    let Shape::Solid(s) = shape_of(this, what)? else { return Err(only()) };
    let Solid::Cloth(mut c) = *s else { return Err(only()) };
    if !matches!(c.fall.cut, crate::recipe::Cut::Wear(_)) { return Err(only()) }
    c.extra = Some(extra);
    Ok(step(Solid::Cloth(c)))
}

/// A shape where `at` and `rot` put it.
fn placed<'v>(shape: Shape, b: &Bound<'v>, heap: Heap<'v>) -> anyhow::Result<SolidValue> {
    let xf = b.place(heap)?;
    Ok(if xf == Xf::IDENTITY { SolidValue { shape } } else { step(Solid::Moved { of: shape, xf }) })
}

fn more(v: f64, what: &str) -> anyhow::Result<f64> {
    if v > 0. { Ok(v) } else { anyhow::bail!("{what} should be above zero, is {v}") }
}

fn axis(b: &Bound, name: &str, default: &str) -> anyhow::Result<u8> {
    match b.string(name, default)?.as_str() {
        "x" => Ok(0),
        "y" => Ok(1),
        "z" => Ok(2),
        o => anyhow::bail!("{} should be \"x\", \"y\" or \"z\", not {o:?}", b.what(name)),
    }
}

fn mixed<'v>(this: Value<'v>, how: &str, with: &[Value<'v>]) -> anyhow::Result<SolidValue> {
    if with.is_empty() {
        anyhow::bail!("{how}() needs another solid");
    }
    let whole = |v: Value<'v>, what: &str| -> anyhow::Result<Shape> {
        let s = shape_of(v, what)?;
        if let Some([r, z]) = left_open(&s) { anyhow::bail!("{what} is a lathe left open at ({r}, {z}), so {how}() cannot tell its inside: begin and end its profile on the axis, (0, z), or for a ring end it on its first point again") }
        Ok(s)
    };
    Ok(step(Solid::Mix { of: whole(this, &format!("what {how}() is asked of"))?, how: how.into(), with: with.iter().map(|w| whole(*w, &format!("what {how}() takes"))).collect::<anyhow::Result<_>>()? }))
}

/// Where a lathe's profile stops off the axis, and does not come round to where it began.
fn left_open(s: &Shape) -> Option<[f64; 2]> {
    match s {
        Shape::Lathe { prof, .. } => {
            let (a, b) = (prof.first()?, prof.last()?);
            let ring = (a[0] - b[0]).hypot(a[1] - b[1]) < 1e-9;
            [a, b].into_iter().find(|p| !ring && p[0].abs() > 1e-6).copied()
        }
        Shape::Solid(s) => match &**s { Solid::Moved { of, .. } | Solid::Warp { of, .. } => left_open(of), _ => None },
        _ => None,
    }
}

fn warped<'v>(this: Value<'v>, how: &'static str, first: f64, args: &[Value<'v>], kwargs: &SmallMap<String, Value<'v>>) -> anyhow::Result<SolidValue> {
    const N: &[&str] = &["amount", "axis", "start", "end"];
    let b = bind(how, N, 1, args, kwargs)?;
    let amount = b.f64("amount", first)?;
    if how == "bend" && (amount == 0. || amount.abs() > 360.) {
        anyhow::bail!("bend() is by up to 360 degrees and not 0, is {amount}");
    }
    let end = |n: &str| b.get(n).map(|v| num(v, &b.what(n))).transpose();
    Ok(step(Solid::Warp { of: shape_of(this, how)?, how: how.into(), amount, axis: axis(&b, "axis", if how == "bend" { "x" } else { "z" })?, from: end("start")?, to: end("end")? }))
}

#[starlark_module]
fn solid_methods(builder: &mut MethodsBuilder) {
    /// Takes the others out of it.
    fn cut<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] with: UnpackTuple<Value<'v>>) -> anyhow::Result<SolidValue> {
        mixed(this, "cut", &with.items)
    }

    /// One body with the others.
    fn join<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] with: UnpackTuple<Value<'v>>) -> anyhow::Result<SolidValue> {
        mixed(this, "join", &with.items)
    }

    /// Only what is in all of them.
    fn keep<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] with: UnpackTuple<Value<'v>>) -> anyhow::Result<SolidValue> {
        mixed(this, "keep", &with.items)
    }

    /// Scaled, turned round X, Y, Z, then moved.
    fn r#move<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: UnpackTuple<Value<'v>>, #[starlark(kwargs)] kwargs: SmallMap<String, Value<'v>>, heap: Heap<'v>) -> anyhow::Result<SolidValue> {
        const N: &[&str] = &["at", "rot", "scale", "m"];
        let b = bind("move", N, 0, &args.items, &kwargs)?;
        let scale = match b.get("scale") {
            None => [1.; 3],
            Some(v) => match num(v, "scale") { Ok(n) => [n; 3], Err(_) => vecn::<3>(v, heap, "move() `scale`")? },
        };
        if scale.contains(&0.) {
            anyhow::bail!("move() `scale` should not be zero");
        }
        Ok(step(Solid::Moved { of: shape_of(this, "move")?, xf: b.place(heap)?.then_after(&Xf::scale(scale)) }))
    }

    /// Not a garment but the buttons down its front, `n` of them of radius `r`, to add beside it.
    fn buttons<'v>(#[starlark(this)] this: Value<'v>, #[starlark(default = 6)] n: i32, r: Option<Value<'v>>) -> anyhow::Result<SolidValue> {
        if !(1..=40).contains(&n) { anyhow::bail!("buttons() `n` is from 1 to 40, not {n}") }
        let r = r.map_or(Ok(0.0075), |r| more(num(r, "buttons() `r`")?, "buttons() `r`"))?;
        beside(this, "buttons", Extra::Buttons { n: n as u32, r })
    }

    /// Not a garment but a zip down its front, its teeth `w` wide, to add beside it: open down an
    /// open front, done up down a closed one.
    fn zip<'v>(#[starlark(this)] this: Value<'v>, w: Option<Value<'v>>) -> anyhow::Result<SolidValue> {
        beside(this, "zip", Extra::Zip { w: w.map_or(Ok(0.006), |w| more(num(w, "zip() `w`")?, "zip() `w`"))? })
    }

    /// Not a garment but a belt `w` wide and `t` thick round its waist, to add beside it.
    fn belt<'v>(#[starlark(this)] this: Value<'v>, w: Option<Value<'v>>, t: Option<Value<'v>>) -> anyhow::Result<SolidValue> {
        let of = |v: Option<Value<'v>>, usual: f64, what: &str| v.map_or(Ok(usual), |v| more(num(v, what)?, what));
        beside(this, "belt", Extra::Belt { w: of(w, 0.036, "belt() `w`")?, t: of(t, 0.0035, "belt() `t`")? })
    }

    /// The buckle of a belt `w` wide.
    fn buckle<'v>(#[starlark(this)] this: Value<'v>, w: Option<Value<'v>>) -> anyhow::Result<SolidValue> {
        beside(this, "buckle", Extra::Buckle { w: w.map_or(Ok(0.036), |w| more(num(w, "buckle() `w`")?, "buckle() `w`"))? })
    }

    /// Not a cloth but things sewn on it in a row along an edge ("hem", "cuff", "neck"): a flat shape by name or outline, which goes over
    /// its folds as it does, or a solid with its z out of the cloth and its y up it. One for each pleat, or side by side.
    fn row<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: UnpackTuple<Value<'v>>, #[starlark(kwargs)] kwargs: SmallMap<String, Value<'v>>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<SolidValue> {
        let b = bind("row", &["what", "along", "size", "n", "every", "up", "turn", "t"], 1, &args.items, &kwargs)?;
        let of = shape_of(this, "row")?;
        crate::star_sew::beside(&of, "row", Extra::Row(Box::new(crate::star_sew::row_of(&b, eval)?)))
    }

    /// Not a cloth but a ribbon `w` wide along one of its edges, `up` from it.
    fn ribbon<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: UnpackTuple<Value<'v>>, #[starlark(kwargs)] kwargs: SmallMap<String, Value<'v>>) -> anyhow::Result<SolidValue> {
        let b = bind("ribbon", &["along", "w", "up", "t"], 0, &args.items, &kwargs)?;
        let of = shape_of(this, "ribbon")?;
        crate::star_sew::beside(&of, "ribbon", Extra::Ribbon(crate::star_sew::ribbon_of(&b)?))
    }

    /// Not a garment but a strip sewn in folds on one of its edges ("cuff", "hem", "neck"), `h` long, to add beside it.
    fn frill<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: UnpackTuple<Value<'v>>, #[starlark(kwargs)] kwargs: SmallMap<String, Value<'v>>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<SolidValue> {
        let b = bind("frill", crate::star_sew::EDGE, 1, &args.items, &kwargs)?;
        let of = shape_of(this, "frill")?;
        if crate::cloth::fall_of(&of).is_none() || !crate::cloth::worn(&of) { anyhow::bail!("frill() is for a garment, cloth.wear(..) or cloth.skirt(..); on a body it is cloth.frill(\"neck\", on=f)") }
        let l = crate::star_sew::along(&b, "", eval)?;
        crate::star_sew::sewn(&b, l, Some(of), None, 0., &crate::star_sew::RUFFLE, eval)
    }

    /// Not a cloth but a round cord `r` thick along one of its lines: "seam" of a pillow or a cushion, "hem", "top".
    fn cord<'v>(#[starlark(this)] this: Value<'v>, line: Value<'v>, r: Value<'v>, heap: Heap<'v>) -> anyhow::Result<SolidValue> {
        let r = more(num(r, "cord() `r`")?, "cord() `r`")?;
        let Shape::Solid(s) = shape_of(this, "cord")? else { anyhow::bail!("cord() is for cloth") };
        let Solid::Cloth(mut c) = *s else { anyhow::bail!("cord() is for cloth as it fell, before anything else is done to it") };
        let on = match line.unpack_str() {
            Some(s) => CordOn::Named(s.into()),
            None => {
                let l = points2(line, heap, "cord() `line`")?;
                if l.len() < 2 { anyhow::bail!("cord() `line` is a line's name, such as \"hem\", or two places or more on the cloth as it was cut: [(x, y), ..]") }
                CordOn::Drawn(l)
            }
        };
        c.cord = Some((on, r));
        Ok(step(Solid::Cloth(c)))
    }

    /// Its mirror image across an axis, through the origin; `weld`: with the half on its `keep` side as one body.
    fn mirror<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: UnpackTuple<Value<'v>>, #[starlark(kwargs)] kwargs: SmallMap<String, Value<'v>>) -> anyhow::Result<SolidValue> {
        let b = bind("mirror", &["axis", "weld", "keep"], 0, &args.items, &kwargs)?;
        if b.bool("weld", false)? {
            let keep = if crate::star_model::one_of(&b, "keep", "+", &["+", "-"])? == "+" { 1 } else { -1 };
            return Ok(step(Solid::Model(Box::new(crate::model::Op::Halves { of: shape_of(this, "mirror")?, axis: axis(&b, "axis", "x")?, keep }))));
        }
        let mut s = [1.; 3];
        s[axis(&b, "axis", "x")? as usize] = -1.;
        Ok(step(Solid::Moved { of: shape_of(this, "mirror")?, xf: Xf::scale(s) }))
    }

    /// Outward edges rounded `r` wide in `seg` steps, on anything, after any cut. `within`: only in the box from one corner to another.
    fn bevel<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: UnpackTuple<Value<'v>>, #[starlark(kwargs)] kwargs: SmallMap<String, Value<'v>>, heap: Heap<'v>) -> anyhow::Result<SolidValue> {
        const N: &[&str] = &["r", "seg", "sharp", "within"];
        let b = bind("bevel", N, 1, &args.items, &kwargs)?;
        let within = match b.get("within") {
            None => None,
            Some(v) => {
                let c = points3(v, heap, "bevel() `within`")?;
                let [p, q] = <[[f64; 3]; 2]>::try_from(c).map_err(|_| anyhow::anyhow!("bevel() `within` is two corners of a box"))?;
                Some([std::array::from_fn(|k| p[k].min(q[k])), std::array::from_fn(|k| p[k].max(q[k]))])
            }
        };
        Ok(step(Solid::Bevel { of: shape_of(this, "bevel")?, r: more(b.f64("r", 0.)?, "bevel() `r`")?, seg: b.uint("seg", 2, 1)?.min(16), sharp: b.f64("sharp", 35.)?.clamp(5., 175.), within }))
    }

    /// An open sheet `t` thick; a closed body hollow with walls `t` thick.
    fn thicken<'v>(#[starlark(this)] this: Value<'v>, t: Value<'v>) -> anyhow::Result<SolidValue> {
        let t = num(t, "thicken() `t`")?;
        if t == 0. {
            anyhow::bail!("thicken() `t` should not be zero");
        }
        Ok(step(Solid::Thicken { of: shape_of(this, "thicken")?, t }))
    }

    /// Rounded all over (Catmull-Clark), four times the faces a step. Edges sharper than `sharp` stay.
    fn smooth<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: UnpackTuple<Value<'v>>, #[starlark(kwargs)] kwargs: SmallMap<String, Value<'v>>) -> anyhow::Result<SolidValue> {
        let b = bind("smooth", &["steps", "sharp"], 0, &args.items, &kwargs)?;
        Ok(step(Solid::Smooth { of: shape_of(this, "smooth")?, steps: b.uint("steps", 1, 1)?.min(5), sharp: b.f64("sharp", 180.)? }))
    }

    /// Fewer triangles: about `tris`, or as few as stay within `error` metres of what it was.
    fn fewer<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: UnpackTuple<Value<'v>>, #[starlark(kwargs)] kwargs: SmallMap<String, Value<'v>>) -> anyhow::Result<SolidValue> {
        let b = bind("fewer", &["tris", "error"], 0, &args.items, &kwargs)?;
        let (tris, error) = (b.f64("tris", 0.)?, b.f64("error", 0.)?);
        if tris <= 0. && error <= 0. {
            anyhow::bail!("fewer() needs `tris` or `error`");
        }
        Ok(step(Solid::Fewer { of: shape_of(this, "fewer")?, tris: tris.max(0.) as u32, error: error.max(0.) }))
    }

    /// Triangles split until no edge is longer than `edge`, for bend() and rough() to have points to move.
    fn dense<'v>(#[starlark(this)] this: Value<'v>, edge: Value<'v>) -> anyhow::Result<SolidValue> {
        Ok(step(Solid::Dense { of: shape_of(this, "dense")?, edge: more(num(edge, "dense() `edge`")?, "dense() `edge`")? }))
    }

    /// Bent by `amount` degrees along `axis` from `start` to `end`: along x, up in z.
    fn bend<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: UnpackTuple<Value<'v>>, #[starlark(kwargs)] kwargs: SmallMap<String, Value<'v>>) -> anyhow::Result<SolidValue> {
        warped(this, "bend", 0., &args.items, &kwargs)
    }

    /// Blown open from within, for a drum, can or barrel an explosion went off in: its lid gone, its side torn into `petals`
    /// strips from `start` (a share of its height) up, bent out by about `open` degrees.
    fn burst<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: UnpackTuple<Value<'v>>, #[starlark(kwargs)] kwargs: SmallMap<String, Value<'v>>) -> anyhow::Result<SolidValue> {
        let b = bind("burst", &["open", "petals", "start", "seed"], 0, &args.items, &kwargs)?;
        let open = b.f64("open", 95.)?;
        if !(5. ..=170.).contains(&open) { anyhow::bail!("burst() `open` is 5 to 170 degrees, is {open}") }
        Ok(step(Solid::Burst { of: shape_of(this, "burst")?, torn: crate::burst::Torn { open, petals: b.uint("petals", 7, 2)?.min(40), start: share(&b, "start", 0.35)?, seed: seed(&b)?, piece: 0 } }))
    }

    /// Turned by `amount` degrees more and more along `axis`.
    fn twist<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: UnpackTuple<Value<'v>>, #[starlark(kwargs)] kwargs: SmallMap<String, Value<'v>>) -> anyhow::Result<SolidValue> {
        warped(this, "twist", 0., &args.items, &kwargs)
    }

    /// `amount` times as wide at the end of `axis`.
    fn taper<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: UnpackTuple<Value<'v>>, #[starlark(kwargs)] kwargs: SmallMap<String, Value<'v>>) -> anyhow::Result<SolidValue> {
        warped(this, "taper", 1., &args.items, &kwargs)
    }

    /// Pushed in and out by up to `amount` in lumps `size` across: stone, bark, worn edges.
    fn rough<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: UnpackTuple<Value<'v>>, #[starlark(kwargs)] kwargs: SmallMap<String, Value<'v>>) -> anyhow::Result<SolidValue> {
        let b = bind("rough", &["amount", "size", "seed"], 2, &args.items, &kwargs)?;
        Ok(step(Solid::Rough { of: shape_of(this, "rough")?, amount: b.f64("amount", 0.)?, size: more(b.f64("size", 1.)?, "rough() `size`")?, seed: b.f64("seed", 1.)?.abs() as u64 }))
    }

    /// All that years do to "stone", "wood", "metal" or "clay": worn edges, breaks, marks of tools, pits, cracks, grain. `age` 0 to 1.
    fn weather<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: UnpackTuple<Value<'v>>, #[starlark(kwargs)] kwargs: SmallMap<String, Value<'v>>) -> anyhow::Result<SolidValue> {
        const ALL: [&str; 4] = ["stone", "wood", "metal", "clay"];
        let b = bind("weather", &["what", "age", "seed", "scale", "grain", "fine"], 1, &args.items, &kwargs)?;
        let what = b.string("what", "stone")?;
        if !ALL.contains(&what.as_str()) {
            anyhow::bail!("weather() is for {}, not {what:?}{}", ALL.join(", "), nearest(&what, &ALL).map(|n| format!("; did you mean {n:?}?")).unwrap_or_default());
        }
        sculpted(this, &b, Step::Weather { what, age: share(&b, "age", 0.6)?, scale: more(b.f64("scale", 1.)?, "weather() `scale`")?, grain: grain(&b)?, seed: seed(&b)? })
    }

    /// Outward edges worn round by about `r`, `uneven` 0 to 1.
    fn worn<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: UnpackTuple<Value<'v>>, #[starlark(kwargs)] kwargs: SmallMap<String, Value<'v>>) -> anyhow::Result<SolidValue> {
        let b = bind("worn", &["r", "uneven", "seed", "fine"], 0, &args.items, &kwargs)?;
        sculpted(this, &b, Step::Worn { r: size(&b, "r")?, uneven: share(&b, "uneven", 0.7)?, seed: seed(&b)? })
    }

    /// `n` pieces broken off edges and corners, the deepest `size` deep.
    fn chips<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: UnpackTuple<Value<'v>>, #[starlark(kwargs)] kwargs: SmallMap<String, Value<'v>>) -> anyhow::Result<SolidValue> {
        let b = bind("chips", &["n", "size", "seed", "fine"], 0, &args.items, &kwargs)?;
        let n = b.get("n").map(|_| b.uint("n", 1, 1).map(|n| n.min(400))).transpose()?;
        sculpted(this, &b, Step::Chips { n, size: size(&b, "size")?, seed: seed(&b)? })
    }

    /// Broken off past a rough plane at `at` that faces `way`; `grain`: in splinters along that axis.
    fn snap<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: UnpackTuple<Value<'v>>, #[starlark(kwargs)] kwargs: SmallMap<String, Value<'v>>, heap: Heap<'v>) -> anyhow::Result<SolidValue> {
        let b = bind("snap", &["at", "way", "rough", "grain", "seed", "fine"], 2, &args.items, &kwargs)?;
        let way = b.v3("way", [1., 0., 0.], heap)?;
        if way == [0.; 3] {
            anyhow::bail!("snap() `way` is the way to what breaks off, such as (1, 0, 0)");
        }
        sculpted(this, &b, Step::Snap { at: b.v3("at", [0.; 3], heap)?, way, rough: size(&b, "rough")?, grain: grain(&b)?, seed: seed(&b)? })
    }

    /// `n` runs `r` thick down from the top edges, `long` a share of the way; `pool`: the puddle round its foot, this wide.
    fn drips<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: UnpackTuple<Value<'v>>, #[starlark(kwargs)] kwargs: SmallMap<String, Value<'v>>) -> anyhow::Result<SolidValue> {
        let b = bind("drips", &["n", "r", "long", "pool", "seed", "fine"], 0, &args.items, &kwargs)?;
        let n = b.get("n").map(|_| b.uint("n", 1, 1).map(|n| n.min(200))).transpose()?;
        sculpted(this, &b, Step::Drips { n, r: size(&b, "r")?, long: share(&b, "long", 0.7)?, pool: b.f64("pool", 0.)?.max(0.), seed: seed(&b)? })
    }

    /// A chisel's strokes over flat sides.
    fn tooled<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: UnpackTuple<Value<'v>>, #[starlark(kwargs)] kwargs: SmallMap<String, Value<'v>>) -> anyhow::Result<SolidValue> {
        let b = bind("tooled", &["deep", "wide", "seed", "fine"], 0, &args.items, &kwargs)?;
        sculpted(this, &b, Step::Tooled { deep: size(&b, "deep")?, wide: size(&b, "wide")?, seed: seed(&b)? })
    }

    /// Small holes, some up to `size` across, a `share` of the places.
    fn pits<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: UnpackTuple<Value<'v>>, #[starlark(kwargs)] kwargs: SmallMap<String, Value<'v>>) -> anyhow::Result<SolidValue> {
        let b = bind("pits", &["size", "deep", "share", "seed", "fine"], 0, &args.items, &kwargs)?;
        sculpted(this, &b, Step::Pits { size: size(&b, "size")?, deep: size(&b, "deep")?, share: share(&b, "share", 0.4)?, seed: seed(&b)? })
    }

    /// Lines it has parted along, pieces of about `size` between them; `grain`: splits along that axis.
    fn cracks<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: UnpackTuple<Value<'v>>, #[starlark(kwargs)] kwargs: SmallMap<String, Value<'v>>) -> anyhow::Result<SolidValue> {
        let b = bind("cracks", &["size", "deep", "share", "grain", "seed", "fine"], 0, &args.items, &kwargs)?;
        sculpted(this, &b, Step::Cracks { size: size(&b, "size")?, deep: size(&b, "deep")?, share: share(&b, "share", 0.4)?, grain: grain(&b)?, seed: seed(&b)? })
    }

    /// Shallow hollows where it was struck.
    fn dents<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: UnpackTuple<Value<'v>>, #[starlark(kwargs)] kwargs: SmallMap<String, Value<'v>>) -> anyhow::Result<SolidValue> {
        let b = bind("dents", &["size", "deep", "share", "seed", "fine"], 0, &args.items, &kwargs)?;
        sculpted(this, &b, Step::Dents { size: size(&b, "size")?, deep: size(&b, "deep")?, share: share(&b, "share", 0.35)?, seed: seed(&b)? })
    }

    /// Its surface moved out by a tex field, in metres; `low`, `edge`, `broken`, `run`: fields for what the paint is to know.
    fn push<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: UnpackTuple<Value<'v>>, #[starlark(kwargs)] kwargs: SmallMap<String, Value<'v>>) -> anyhow::Result<SolidValue> {
        let b = bind("push", &["by", "low", "edge", "broken", "run", "fine"], 1, &args.items, &kwargs)?;
        let by = on_skin(b.get("by").expect("required"), "push() `by`")?;
        if let Field::Num(h) = by {
            if h.abs() > 0.2 {
                anyhow::bail!("push() `by` is in metres: {h} is {} cm", h * 100.);
            }
        }
        let marks = MARKS.iter().filter_map(|m| b.get(m).map(|v| Ok((m.to_string(), on_skin(v, &b.what(m))?)))).collect::<anyhow::Result<_>>()?;
        sculpted(this, &b, Step::Push { by, marks })
    }

    /// Writes a mark the paint reads with tex.mark(name): "broken", "edge", "low" or "run", 0 to 1.
    fn mark<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: UnpackTuple<Value<'v>>, #[starlark(kwargs)] kwargs: SmallMap<String, Value<'v>>) -> anyhow::Result<SolidValue> {
        let b = bind("mark", &["name", "by", "fine"], 2, &args.items, &kwargs)?;
        let name = b.string("name", "")?;
        if !MARKS.contains(&name.as_str()) {
            anyhow::bail!("mark() is one of {}, not {name:?}", MARKS.join(", "));
        }
        sculpted(this, &b, Step::Mark { name, by: on_skin(b.get("by").expect("required"), "mark() `by`")? })
    }
}

#[starlark_module]
pub fn solid(builder: &mut GlobalsBuilder) {
    fn r#box<'v>(#[starlark(args)] args: UnpackTuple<Value<'v>>, #[starlark(kwargs)] kwargs: SmallMap<String, Value<'v>>, heap: Heap<'v>) -> anyhow::Result<SolidValue> {
        const N: &[&str] = &["size", "at", "rot", "bev", "seg", "m"];
        let b = bind("solid.box", N, 1, &args.items, &kwargs)?;
        let size = b.v3("size", [1.; 3], heap)?;
        if size.iter().any(|s| *s <= 0.) {
            anyhow::bail!("solid.box() size should be above zero on every axis, is {size:?}");
        }
        let bev = b.f64("bev", 0.)?.min(size.iter().cloned().fold(f64::MAX, f64::min) * 0.45).max(0.);
        placed(Shape::Box { size, bev, seg: b.uint("seg", 2, 1)? }, &b, heap)
    }

    /// A round bar along z, centred; `r2` the radius at its top.
    fn cyl<'v>(#[starlark(args)] args: UnpackTuple<Value<'v>>, #[starlark(kwargs)] kwargs: SmallMap<String, Value<'v>>, heap: Heap<'v>) -> anyhow::Result<SolidValue> {
        const N: &[&str] = &["r", "h", "at", "rot", "r2", "seg", "m"];
        let b = bind("solid.cyl", N, 2, &args.items, &kwargs)?;
        let (r, h) = (more(b.f64("r", 1.)?, "solid.cyl() `r`")?, more(b.f64("h", 1.)?, "solid.cyl() `h`")? / 2.);
        let r2 = b.f64("r2", r)?.max(0.);
        let mut prof = vec![[0., -h], [r, -h]];
        if r2 > 0. {
            prof.push([r2, h]);
        }
        prof.push([0., h]);
        placed(Shape::Lathe { prof, seg: b.uint("seg", 32, 3)?, rim: Vec::new(), inside: false }, &b, heap)
    }

    /// A ball, or with three radii an egg.
    fn ball<'v>(#[starlark(args)] args: UnpackTuple<Value<'v>>, #[starlark(kwargs)] kwargs: SmallMap<String, Value<'v>>, heap: Heap<'v>) -> anyhow::Result<SolidValue> {
        const N: &[&str] = &["r", "at", "rot", "seg", "m"];
        let b = bind("solid.ball", N, 1, &args.items, &kwargs)?;
        let v = b.get("r").unwrap_or(Value::new_none());
        let r = match num(v, "r") { Ok(n) => [n; 3], Err(_) => vecn::<3>(v, heap, "solid.ball() `r`")? };
        if r.iter().any(|x| *x <= 0.) {
            anyhow::bail!("solid.ball() `r` should be above zero");
        }
        let seg = b.uint("seg", 24, 4)?;
        let half = seg / 2;
        let prof = (0..=half).map(|i| { let a = std::f64::consts::PI * i as f64 / half as f64; [if i == 0 || i == half { 0. } else { a.sin() }, -a.cos()] }).collect();
        let xf = b.place(heap)?.then_after(&Xf::scale(r));
        Ok(step(Solid::Moved { of: Shape::Lathe { prof, seg, rim: Vec::new(), inside: false }, xf }))
    }

    fn sheet<'v>(#[starlark(args)] args: UnpackTuple<Value<'v>>, #[starlark(kwargs)] kwargs: SmallMap<String, Value<'v>>, heap: Heap<'v>) -> anyhow::Result<SolidValue> {
        const N: &[&str] = &["outer", "holes", "t", "at", "rot", "bev", "seg", "m"];
        let b = bind("solid.sheet", N, 3, &args.items, &kwargs)?;
        placed(sheet_shape(&b, heap)?, &b, heap)
    }

    /// Ornament as metal to see through, in one piece, lying flat: a halo, a crown's band (then .bend()), a gate, a guard.
    /// `across`: a number for a round one, (wide, high), or an outline; `hole` the same, cut from its middle.
    fn openwork<'v>(#[starlark(args)] args: UnpackTuple<Value<'v>>, #[starlark(kwargs)] kwargs: SmallMap<String, Value<'v>>, heap: Heap<'v>) -> anyhow::Result<SolidValue> {
        const N: &[&str] = &["across", "t", "hole", "tris", "at", "rot", "m", "fill", "border", "centre", "line", "size", "wide", "gap", "round", "high", "seed"];
        let b = bind("solid.openwork", N, 2, &args.items, &kwargs)?;
        let outline = |v: Value<'v>, what: &str| -> anyhow::Result<Vec<[f64; 2]>> {
            if let Ok(d) = num(v, what) {
                if d <= 0. { anyhow::bail!("{what} should be above zero, is {d}") }
                return Ok((0..128).map(|i| { let a = i as f64 / 128. * std::f64::consts::TAU; [a.cos() * d / 2., a.sin() * d / 2.] }).collect());
            }
            if let Ok([w, h]) = vecn::<2>(v, heap, what) { return Ok(vec![[-w / 2., -h / 2.], [w / 2., -h / 2.], [w / 2., h / 2.], [-w / 2., h / 2.]]) }
            let p = points2(v, heap, what)?;
            if p.len() < 3 { anyhow::bail!("{what} is a number for a round one, (wide, high), or an outline of three points or more") }
            Ok(p)
        };
        let mut loops = vec![outline(b.get("across").unwrap_or(Value::new_none()), "openwork() `across`")?];
        if let Some(h) = b.get("hole") { loops.push(outline(h, "openwork() `hole`")?) }
        let tris = b.f64("tris", 48_000.)?;
        if !(200. ..=400_000.).contains(&tris) { anyhow::bail!("openwork() `tris` is how many triangles at most, 200 to 400000, not {tris}") }
        let t = b.f64("t", 0.)?;
        if t <= 0. { anyhow::bail!("openwork() `t` is how thick it is, above zero, not {t}") }
        let (lo, hi) = loops[0].iter().fold(([f64::MAX; 2], [f64::MIN; 2]), |(l, h), p| ([l[0].min(p[0]), l[1].min(p[1])], [h[0].max(p[0]), h[1].max(p[1])]));
        let small = (hi[0] - lo[0]).min(hi[1] - lo[1]);
        let line = (small * 0.014).max(0.0008);
        let usual = crate::ornament::Design { line, size: small * 0.28, wide: small * 0.08, gap: 0., ..Default::default() };
        let design = crate::star_tex::design(&b, heap, usual)?;
        placed(Shape::Solid(Box::new(Solid::Openwork(Box::new(crate::recipe::Openwork { loops, design, t, tris: tris as u32 })))), &b, heap)
    }

    fn lathe<'v>(#[starlark(args)] args: UnpackTuple<Value<'v>>, #[starlark(kwargs)] kwargs: SmallMap<String, Value<'v>>, heap: Heap<'v>) -> anyhow::Result<SolidValue> {
        const N: &[&str] = &["prof", "at", "rot", "seg", "rim", "inside", "m", "sharp"];
        let b = bind("solid.lathe", N, 1, &args.items, &kwargs)?;
        placed(lathe_shape(&b, heap)?, &b, heap)
    }

    fn tube<'v>(#[starlark(args)] args: UnpackTuple<Value<'v>>, #[starlark(kwargs)] kwargs: SmallMap<String, Value<'v>>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<SolidValue> {
        const N: &[&str] = &["pts", "r", "seg", "bend", "at", "rot", "cap", "closed", "m"];
        let b = bind("solid.tube", N, 2, &args.items, &kwargs)?;
        placed(tube_shape(&b, eval)?, &b, eval.heap())
    }

    fn loft<'v>(#[starlark(args)] args: UnpackTuple<Value<'v>>, #[starlark(kwargs)] kwargs: SmallMap<String, Value<'v>>, heap: Heap<'v>) -> anyhow::Result<SolidValue> {
        const N: &[&str] = &["loops", "cap", "wear", "at", "rot", "m"];
        let b = bind("solid.loft", N, 1, &args.items, &kwargs)?;
        placed(loft_shape(&b, heap)?, &b, heap)
    }

    /// An open surface from fn(u, v) -> (x, y, z), u and v from 0 to 1, in `nu` by `nv` steps. `close_u`: u = 1 meets u = 0.
    fn surface<'v>(#[starlark(args)] args: UnpackTuple<Value<'v>>, #[starlark(kwargs)] kwargs: SmallMap<String, Value<'v>>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<SolidValue> {
        const N: &[&str] = &["fn", "nu", "nv", "close_u"];
        let b = bind("solid.surface", N, 1, &args.items, &kwargs)?;
        let f = b.get("fn").unwrap_or(starlark::values::Value::new_none());
        let (nu, nv, close) = (b.uint("nu", 16, 1)?.min(512), b.uint("nv", 16, 1)?.min(512), b.bool("close_u", false)?);
        let heap = eval.heap();
        let across = if close { nu } else { nu + 1 };
        let mut positions = Vec::with_capacity((across * (nv + 1)) as usize);
        for j in 0..=nv {
            for i in 0..across {
                let (u, v) = (heap.alloc(i as f64 / nu as f64), heap.alloc(j as f64 / nv as f64));
                let p = eval.eval_function(f, &[u, v], &[]).map_err(|e| anyhow::anyhow!("solid.surface() `fn`: {}", e.without_diagnostic()))?;
                positions.push(vecn::<3>(p, heap, "solid.surface() `fn(u, v)`")?.map(|x| x as f32));
            }
        }
        let mut tris = Vec::new();
        for j in 0..nv {
            for i in 0..nu {
                let q = [(i, j), ((i + 1) % across, j), ((i + 1) % across, j + 1), (i, j + 1)].map(|(i, j)| j * across + i);
                tris.extend([[q[0], q[1], q[2]], [q[0], q[2], q[3]]]);
            }
        }
        Ok(SolidValue { shape: Shape::Mesh { positions, tris, uvs: None } })
    }

    /// Triangles as they are: points, and three indices a triangle.
    fn mesh<'v>(points: Value<'v>, tris: Value<'v>, heap: Heap<'v>) -> anyhow::Result<SolidValue> {
        let positions: Vec<[f32; 3]> = points3(points, heap, "solid.mesh() `points`")?.into_iter().map(|p| p.map(|x| x as f32)).collect();
        let n = positions.len() as f64;
        let tris = points3(tris, heap, "solid.mesh() `tris`")?.into_iter().map(|t| if t.iter().all(|i| *i >= 0. && *i < n && i.fract() == 0.) { Ok(t.map(|i| i as u32)) } else { anyhow::bail!("solid.mesh() has a triangle {t:?} of {n} points") }).collect::<anyhow::Result<_>>()?;
        Ok(SolidValue { shape: Shape::Mesh { positions, tris, uvs: None } })
    }

    /// A model from the worktree (.glb or .fbx), standing as it does there. `only`: the faces of one of its materials.
    fn file<'v>(#[starlark(args)] args: UnpackTuple<Value<'v>>, #[starlark(kwargs)] kwargs: SmallMap<String, Value<'v>>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<SolidValue> {
        const N: &[&str] = &["path", "only", "at", "rot", "m"];
        let b = bind("solid.file", N, 1, &args.items, &kwargs)?;
        let path = b.string("path", "")?;
        reads(eval, &path)?;
        let only = b.get("only").map(|_| b.string("only", "")).transpose()?;
        placed(Shape::Solid(Box::new(Solid::File { path, only })), &b, eval.heap())
    }
}

/// Notes that the recipe reads a file, for the engine to read it before anything is made.
pub fn reads(eval: &Evaluator, path: &str) -> anyhow::Result<()> {
    if !crate::rig::calls::is_figure_file(path) {
        anyhow::bail!("{path:?} is not a .glb or an .fbx");
    }
    let s = store(eval)?;
    let at = here(eval, &s.file);
    let mut r = s.recipe.borrow_mut();
    if !r.files.iter().any(|(p, _)| p == path) {
        r.files.push((path.to_string(), at));
    }
    Ok(())
}
