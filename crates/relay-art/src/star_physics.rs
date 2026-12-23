//! `physics.*`: things let go of in a level, and things simulated into a clip. Read here, done in
//! [`crate::physics`].

use crate::physics::bake::{Force, Sim, SimBody, SimJoint};
use crate::physics::hang::{Hung, Links};
use crate::physics::m::len;
use crate::physics::place::{Fall, How};
use crate::physics::ragdoll::Ragdoll;
use crate::physics::stuff;
use crate::physics::thing::Made;
use crate::recipe::{FigureRecipe, Spot};
use crate::starlib::*;
use allocative::Allocative;
use starlark::collections::SmallMap;
use starlark::environment::{GlobalsBuilder, Methods, MethodsBuilder, MethodsStatic};
use starlark::eval::Evaluator;
use starlark::starlark_module;
use starlark::starlark_simple_value;
use starlark::values::dict::DictRef;
use starlark::values::none::NoneType;
use starlark::values::{starlark_value, Heap, NoSerialize, ProvidesStaticType, StarlarkPagablePanic, StarlarkValue, Value, ValueLike};

type Args<'v> = starlark::values::tuple::UnpackTuple<Value<'v>>;
type Named<'v> = SmallMap<String, Value<'v>>;

/// What `f.chain()` and `f.necklace()` take.
pub(crate) fn hung<'v>(fname: &'static str, args: &Args<'v>, kwargs: &Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Hung> {
    let worn = fname == "necklace";
    const CHAIN: &[&str] = &["at", "holds", "to", "long", "link", "rope", "mat", "strands", "spread", "holds_at", "bones", "mass", "made_of", "name", "swing"];
    const WORN: &[&str] = &["holds", "long", "link", "rope", "mat", "holds_at", "bones", "mass", "made_of", "at", "name", "swing"];
    let b = bind(fname, if worn { WORN } else { CHAIN }, usize::from(!worn), &args.items, kwargs)?;
    let heap = eval.heap();
    let said = |n: &str| b.get(n).filter(|v| !v.is_none());
    let size = |n: &str, what: &str| -> anyhow::Result<Option<f64>> {
        let x = opt(&b, n)?;
        if x.is_some_and(|x| !(x > 1e-4 && x < 1e3)) { anyhow::bail!("{fname}() `{n}` is {what}, in metres") }
        Ok(x)
    };
    let of = match (said("link"), size("rope", "how thick the rope is, its radius")?) {
        (Some(_), Some(_)) => anyhow::bail!("{fname}() is of links or a rope, not both"),
        (_, Some(r)) => Links::Rope(r),
        (Some(v), _) if num(v, "").is_err() => Links::Asset(asset(v, &format!("{fname}() `link`, a length or an asset,"))?),
        _ => Links::Ring(size("link", "how long a link is")?.unwrap_or(if worn { 0.009 } else { 0.026 })),
    };
    let strands = if worn { 1 } else { b.uint("strands", 1, 1)? };
    if strands > 8 { anyhow::bail!("{fname}() takes 8 strands at most") }
    if strands > 1 && (said("holds").is_none() || said("to").is_some()) { anyhow::bail!("{fname}() `strands` hold something between them: holds=an asset") }
    let place = |n: &str, or: &str| said(n).map_or(Ok(Spot::On(or.into())), |v| crate::star_figure::spot(v, heap, &format!("{fname}() `{n}`")));
    let mat = if matches!(of, Links::Rope(_)) { "Rope" } else if worn { "Gold" } else { "Steel" };
    Ok(Hung {
        name: b.string("name", fname)?, at: place("at", "neck_01")?, to: if worn { None } else { said("to").map(|_| place("to", "")).transpose()? }, worn,
        long: size("long", "how long it is")?, of, mat: b.string("mat", mat)?, strands, spread: if worn { None } else { size("spread", "how far from its middle the strands hold the load")? },
        load: said("holds").map(|v| asset(v, &format!("{fname}() `holds`"))).transpose()?, load_at: said("holds_at").map(|_| v3(&b, "holds_at", [0.; 3], heap)).transpose()?,
        made: made(&b)?, bones: said("bones").map(|_| b.uint("bones", 1, 1)).transpose()?.map(|n| n.min(128)), swing: b.f64("swing", 1.)?.clamp(0.05, 3.), span: span(eval)?,
    })
}

/// What `c.ragdoll()` takes.
pub(crate) fn ragdoll<'v>(args: &Args<'v>, kwargs: &Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Ragdoll> {
    let b = bind("ragdoll", &["start", "push", "at", "fade", "only", "back", "seconds", "strong"], 0, &args.items, kwargs)?;
    let text = |n: &str| b.get(n).filter(|v| !v.is_none()).map(|_| b.string(n, "")).transpose();
    let back = opt(&b, "back")?;
    if back.is_some_and(|b| !(0.1..=10.).contains(&b)) { anyhow::bail!("ragdoll() `back` is how many seconds it takes to be in the clip again: .5 for a hit") }
    let r = Ragdoll { start: b.f64("start", 0.)?.max(0.), push: v3(&b, "push", [0.; 3], eval.heap())?, at: text("at")?, fade: b.f64("fade", 0.45)?.clamp(0., 60.), only: text("only")?, back, seconds: opt(&b, "seconds")?, strong: b.f64("strong", 1.)?.clamp(0., 20.) };
    if len(r.push) > 40. { anyhow::bail!("ragdoll() `push` is how fast the body then goes, in metres a second: 2 a shove, 5 a horse's kick") }
    Ok(r)
}

pub(crate) fn hang(f: &mut FigureRecipe, mut h: Hung) -> anyhow::Result<()> {
    if h.name.is_empty() || !h.name.chars().all(|c| c.is_ascii_alphanumeric() || c == '_') { anyhow::bail!("chain() `name` is letters, digits and _: its bones are called after it") }
    let base = h.name.clone();
    let mut n = 2;
    while f.hung.iter().any(|o| o.name == h.name) { h.name = format!("{base}{n}"); n += 1 }
    f.hung.push(h);
    Ok(())
}

/// An asset by its handle or its name.
pub(crate) fn asset(v: Value, what: &str) -> anyhow::Result<String> {
    if let Some(a) = AssetHandle::from_value(v) { return Ok(a.name.clone()) }
    v.unpack_str().map(str::to_string).ok_or_else(|| anyhow::anyhow!("{what} is an asset or its name, not {} `{v}`", v.get_type()))
}

fn assets<'v>(v: Value<'v>, heap: Heap<'v>, what: &str) -> anyhow::Result<Vec<String>> {
    if v.unpack_str().is_some() || AssetHandle::from_value(v).is_some() { return Ok(vec![asset(v, what)?]) }
    let l = list(v, heap, what)?.into_iter().map(|v| asset(v, what)).collect::<anyhow::Result<Vec<_>>>()?;
    if l.is_empty() { anyhow::bail!("{what} needs an asset") }
    Ok(l)
}

fn v3<'v>(b: &Bound<'v>, name: &str, or: [f64; 3], heap: Heap<'v>) -> anyhow::Result<[f64; 3]> {
    b.get(name).filter(|v| !v.is_none()).map_or(Ok(or), |v| finite(vecn::<3>(v, heap, name)?, name))
}

fn finite<const N: usize>(v: [f64; N], what: &str) -> anyhow::Result<[f64; N]> {
    if v.iter().any(|x| !x.is_finite() || x.abs() > 1e6) { anyhow::bail!("`{what}` {v:?} is no place") }
    Ok(v)
}

fn made(b: &Bound) -> anyhow::Result<Made> {
    let mass = opt(b, "mass")?;
    if mass.is_some_and(|m| !(m > 0. && m < 1e9)) { anyhow::bail!("`mass` is in kilograms, more than nothing") }
    let of = b.get("made_of").filter(|v| !v.is_none()).map(|_| b.string("made_of", "")).transpose()?;
    if let Some(n) = &of {
        if stuff::named(n).is_none() {
            let all = stuff::names();
            anyhow::bail!("`made_of` knows no {n:?}{}; it knows {}", nearest(n, &all).map(|n| format!("; did you mean {n:?}?")).unwrap_or_default(), all.join(", "));
        }
    }
    Ok(Made { mass, of })
}

fn opt(b: &Bound, name: &str) -> anyhow::Result<Option<f64>> { b.get(name).filter(|v| !v.is_none()).map(|_| b.f64(name, 0.)).transpose() }

/// A height, or None for none; what is not said is `or`.
fn height(kwargs: &Named, b: &Bound, name: &str, or: Option<f64>) -> anyhow::Result<Option<f64>> {
    match kwargs.iter().find(|k| k.0.as_str() == name) { Some((_, v)) if v.is_none() => Ok(None), Some(_) => Ok(Some(b.f64(name, 0.)?)), None => Ok(or) }
}

const FALLS: &[&str] = &["things", "n", "at", "on", "wide", "rot", "tumble", "push", "spin", "floor", "mass", "made_of", "seed", "kind"];

fn falls<'v>(how: How, fname: &'static str, args: &Args<'v>, kwargs: &Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<NoneType> {
    let b = bind(fname, FALLS, usize::from(how != How::Settle), &args.items, kwargs)?;
    let heap = eval.heap();
    let things = b.get("things").filter(|v| !v.is_none()).map_or(Ok(Vec::new()), |v| assets(v, heap, &format!("{fname}() `things`")))?;
    let push = match b.get("push") {
        None => Vec::new(),
        Some(v) if v.is_none() => Vec::new(),
        Some(v) => match DictRef::from_value(v) {
            Some(d) => d.iter().map(|(k, v)| Ok((asset(k, "`push`")?, finite(vecn::<3>(v, heap, "push")?, "push")?))).collect::<anyhow::Result<_>>()?,
            None => {
                let by = finite(vecn::<3>(v, heap, &format!("{fname}() `push`"))?, "push")?;
                if how == How::Settle && things.is_empty() { anyhow::bail!("{fname}() `push` is {{asset: (x, y, z) metres a second}}") }
                things.iter().map(|t| (t.clone(), by)).collect()
            }
        },
    };
    let usual = match how { How::Pile => 24, How::Scatter => 12, _ => 1 };
    let n = b.uint("n", usual, 1)?;
    if n > 2000 { anyhow::bail!("{fname}() lets go of 2000 at most, not {n}") }
    let wide = b.get("wide").filter(|v| !v.is_none()).map(|v| match num(v, "wide") { Ok(w) => Ok([w; 2]), Err(_) => vecn::<2>(v, heap, &format!("{fname}() `wide`, metres or (x, y),")) }).transpose()?;
    if let Some(w) = wide { finite(w, "wide")?; if w.iter().any(|w| *w < 0.) { anyhow::bail!("{fname}() `wide` is how far they spread, in metres") } }
    let on = b.get("on").filter(|v| !v.is_none()).map(|v| asset(v, &format!("{fname}() `on`"))).transpose()?;
    let rot = b.get("rot").filter(|v| !v.is_none()).map(|_| v3(&b, "rot", [0.; 3], heap)).transpose()?;
    let f = Fall {
        how, things, made: made(&b)?, n, at: v3(&b, "at", [0.; 3], heap)?, on, wide, tumble: b.bool("tumble", how == How::Pile && rot.is_none())?, rot, push, spin: v3(&b, "spin", [0.; 3], heap)?,
        floor: height(kwargs, &b, "floor", Some(0.))?, seed: b.uint("seed", 1, 0)? as u64, kind: b.string("kind", "Static")?, span: span(eval)?,
    };
    store(eval)?.recipe.borrow_mut().falls.push(f);
    Ok(NoneType)
}

fn span(eval: &Evaluator) -> anyhow::Result<crate::recipe::Span> { let s = store(eval)?; Ok(here(eval, &s.file)) }

#[starlark_module]
pub fn physics(builder: &mut GlobalsBuilder) {
    /// Let go of at `at` and left where it comes to rest on what is placed; `push` throws it (metres a second).
    fn drop<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<NoneType> {
        falls(How::Drop, "physics.drop", &args, &kwargs, eval)
    }

    /// A heap of `n`, of one asset or several, at a place or `on` a placed asset.
    fn pile<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<NoneType> {
        falls(How::Pile, "physics.pile", &args, &kwargs, eval)
    }

    /// `n` strewn over `wide` metres or over the top of a placed asset, as they stand; `tumble`: any way up.
    fn scatter<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<NoneType> {
        falls(How::Scatter, "physics.scatter", &args, &kwargs, eval)
    }

    /// What `put()` placed let go of until it lies still; `push`: some knocked first.
    fn settle<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<NoneType> {
        falls(How::Settle, "physics.settle", &args, &kwargs, eval)
    }

    /// Assets that move as they would, made a figure with a bone each and one clip. `seconds`: until all lies still when left out.
    #[starlark(as_type = SimHandle)]
    fn sim<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<SimHandle> {
        let b = bind("physics.sim", &["name", "seconds", "fps", "floor", "water", "wind"], 1, &args.items, &kwargs)?;
        let name = b.string("name", "")?;
        let seconds = opt(&b, "seconds")?;
        if seconds.is_some_and(|s| !(0.1..=120.).contains(&s)) { anyhow::bail!("physics.sim() `seconds` is 0.1 to 120") }
        let fps = b.f64("fps", 30.)?;
        if !(5. ..=240.).contains(&fps) { anyhow::bail!("physics.sim() `fps` is 5 to 240") }
        let s = Sim { seconds, fps, floor: height(&kwargs, &b, "floor", Some(0.))?, water: height(&kwargs, &b, "water", None)?, wind: v3(&b, "wind", [0.; 3], eval.heap())?, ..Sim::default() };
        let at = span(eval)?;
        let st = store(eval)?;
        let mut r = st.recipe.borrow_mut();
        if r.figures.iter().any(|f| f.name == name) || r.assets.iter().any(|a| a.name == name) { anyhow::bail!("{name:?} was already started") }
        if name.is_empty() || name.contains(['/', '\\', '.']) { anyhow::bail!("a sim's name is a file name: letters, digits and _ ({name:?})") }
        r.figures.push(FigureRecipe { name: name.clone(), span: at, sim: Some(Box::new(s)), ..Default::default() });
        Ok(SimHandle { index: r.figures.len() - 1, name })
    }
}

#[derive(Debug, Clone, ProvidesStaticType, NoSerialize, Allocative, StarlarkPagablePanic)]
pub struct SimHandle { index: usize, name: String }
starlark_simple_value!(SimHandle);

impl std::fmt::Display for SimHandle {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result { write!(f, "physics.sim({:?})", self.name) }
}

#[starlark_value(type = "Sim")]
impl<'v> StarlarkValue<'v> for SimHandle {
    fn get_methods() -> Option<&'static Methods> {
        static RES: MethodsStatic = MethodsStatic::new("sim_methods", sim_methods);
        Some(RES.methods())
    }
    fn get_attr(&self, attribute: &str, heap: Heap<'v>) -> Option<Value<'v>> { (attribute == "name").then(|| heap.alloc(self.name.as_str())) }
}

fn on<'v, T>(this: Value<'v>, eval: &mut Evaluator<'v, '_, '_>, f: impl FnOnce(&mut Sim) -> anyhow::Result<T>) -> anyhow::Result<T> {
    let h = this.downcast_ref::<SimHandle>().ok_or_else(|| anyhow::anyhow!("not a sim"))?;
    let s = store(eval)?;
    let mut r = s.recipe.borrow_mut();
    f(r.figures[h.index].sim.as_mut().expect("a sim"))
}

fn added<'v>(this: Value<'v>, fname: &'static str, fixed: bool, args: &Args<'v>, kwargs: &Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<String> {
    const N: &[&str] = &["asset", "at", "rot", "name", "breaks", "push", "spin", "start", "mass", "made_of"];
    let b = bind(fname, if fixed { &N[..4] } else { N }, 1, &args.items, kwargs)?;
    let heap = eval.heap();
    let of = asset(b.get("asset").unwrap_or(Value::new_none()), &format!("{fname}() `asset`"))?;
    let v = |n: &str| if fixed && !["at", "rot"].contains(&n) { Ok([0.; 3]) } else { v3(&b, n, [0.; 3], heap) };
    let (at, rot, push, spin) = (v("at")?, v("rot")?, v("push")?, v("spin")?);
    let breaks = if fixed { None } else { opt(&b, "breaks")? };
    if breaks.is_some_and(|s| !(0.1..=1000.).contains(&s)) { anyhow::bail!("{fname}() `breaks` is the speed of a fall that breaks it whole, in metres a second: 4 for a crate, 15 for a wall") }
    let own = if b.get("name").is_some_and(|v| !v.is_none()) { Some(b.string("name", "")?) } else { None };
    let (made, start) = if fixed { (Made::default(), 0.) } else { (made(&b)?, b.f64("start", 0.)?) };
    let span = span(eval)?;
    on(this, eval, |s| {
        let base = own.clone().unwrap_or_else(|| of.strip_prefix("SM_").unwrap_or(&of).to_string());
        let taken = |n: &str| s.bodies.iter().any(|b| b.name == n) || n == "root" || n == "world";
        if own.is_some() && taken(&base) { anyhow::bail!("{fname}() has {base:?} already") }
        let name = std::iter::once(base.clone()).chain((2..).map(|i| format!("{base}_{i}"))).find(|n| !taken(n)).expect("a name");
        if s.bodies.len() >= 1000 { anyhow::bail!("a sim takes 1000 bodies at most") }
        s.bodies.push(SimBody { name: name.clone(), asset: of, made, at, rot, fixed, breaks, push, spin, start, span });
        Ok(name)
    })
}

#[allow(clippy::too_many_arguments)]
fn joined<'v>(this: Value<'v>, fname: &'static str, kind: &str, axis: [f64; 3], args: &Args<'v>, kwargs: &Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<()> {
    let b = bind(fname, &["body", "at", "to", "axis", "limits", "motor", "snaps", "until"], 2, &args.items, kwargs)?;
    let heap = eval.heap();
    let axis = match b.get("axis") {
        Some(v) if v.unpack_str().is_some() => match v.unpack_str().unwrap_or("") { "x" => [1., 0., 0.], "y" => [0., 1., 0.], "z" => [0., 0., 1.], a => anyhow::bail!("{fname}() `axis` is \"x\", \"y\", \"z\" or a direction, not {a:?}") },
        _ => v3(&b, "axis", axis, heap)?,
    };
    if axis.iter().all(|x| x.abs() < 1e-9) { anyhow::bail!("{fname}() `axis` points nowhere") }
    let two = |n: &str, what: &str| b.get(n).filter(|v| !v.is_none()).map(|v| finite(vecn::<2>(v, heap, what)?, n)).transpose();
    let limits = match b.get("limits") {
        Some(v) if kind == "ball" && !v.is_none() && num(v, "").is_ok() => { let l = num(v, "limits")?.abs(); Some([-l, l]) }
        _ => two("limits", &format!("{fname}() `limits`, (least, most),"))?,
    };
    if limits.is_some_and(|l| l[0] > l[1]) { anyhow::bail!("{fname}() `limits` is (least, most)") }
    let snaps = opt(&b, "snaps")?;
    if snaps.is_some_and(|n| n <= 0.) { anyhow::bail!("{fname}() `snaps` is the pull that breaks it, in newtons: a man's weight is 800") }
    let j = SimJoint { kind: kind.into(), a: b.string("body", "")?, b: b.get("to").filter(|v| !v.is_none()).map(|_| b.string("to", "")).transpose()?, at: v3(&b, "at", [0.; 3], heap)?, to: None, axis, limits, motor: two("motor", &format!("{fname}() `motor`, (speed, strength),"))?, snaps, until: opt(&b, "until")?, seen: None, span: span(eval)? };
    on(this, eval, |s| { s.joints.push(j); Ok(()) })
}

#[starlark_module]
fn sim_methods(builder: &mut MethodsBuilder) {
    /// An asset that moves; its name in the sim comes back. `breaks`: the fall in m/s that breaks it into its shatter() pieces. `push` (m/s) and `spin` (degrees a second): how it starts, held still until `start`.
    fn add<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<String> {
        added(this, "add", false, &args, &kwargs, eval)
    }

    /// An asset that never moves, met as its own triangles; pictures show it, the file leaves it out.
    fn ground<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<String> {
        added(this, "ground", true, &args, &kwargs, eval)
    }

    /// Everything within `reach` metres thrown out from a place, `speed` m/s at its middle.
    fn blast<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("blast", &["at", "speed", "reach", "start"], 1, &args.items, &kwargs)?;
        let f = Force::Blast { at: v3(&b, "at", [0.; 3], eval.heap())?, speed: b.f64("speed", 9.)?.clamp(0., 200.), reach: b.f64("reach", 3.)?, start: b.f64("start", 0.3)? };
        if matches!(f, Force::Blast { reach, .. } if reach <= 0.) { anyhow::bail!("blast() `reach` is in metres, more than nothing") }
        on(this, eval, |s| { s.forces.push(f); Ok(()) })?;
        Ok(this)
    }

    /// A knock: `body` goes `by` metres a second more, struck `at` a place (its middle when left out).
    fn push<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("push", &["body", "by", "at", "start"], 2, &args.items, &kwargs)?;
        let heap = eval.heap();
        let at = b.get("at").filter(|v| !v.is_none()).map(|_| v3(&b, "at", [0.; 3], heap)).transpose()?;
        let f = Force::Push { body: b.string("body", "")?, by: v3(&b, "by", [0.; 3], heap)?, at, start: b.f64("start", 0.)? };
        on(this, eval, |s| { s.forces.push(f); Ok(()) })?;
        Ok(this)
    }

    /// A steady force in newtons from `start` to `end`; `own`: along the body's own axes, `at` a place on it.
    fn thrust<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("thrust", &["body", "force", "at", "own", "start", "end"], 2, &args.items, &kwargs)?;
        let heap = eval.heap();
        let at = b.get("at").filter(|v| !v.is_none()).map(|_| v3(&b, "at", [0.; 3], heap)).transpose()?;
        let f = Force::Thrust { body: b.string("body", "")?, force: v3(&b, "force", [0.; 3], heap)?, at, own: b.bool("own", false)?, start: b.f64("start", 0.)?, end: opt(&b, "end")? };
        on(this, eval, |s| { s.forces.push(f); Ok(()) })?;
        Ok(this)
    }

    /// Turns about `axis` at a place, on the world or on `to`; `limits` in degrees, `motor` (degrees a second, newton metres), `snaps`: the pull in newtons that breaks it.
    fn hinge<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        joined(this, "hinge", "hinge", [0., 0., 1.], &args, &kwargs, eval)?;
        Ok(this)
    }

    /// Slides along `axis`; `limits` in metres.
    fn slide<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        joined(this, "slide", "slide", [1., 0., 0.], &args, &kwargs, eval)?;
        Ok(this)
    }

    /// Held at a point and turning freely, or `limits` degrees from `axis`.
    fn ball<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        joined(this, "ball", "ball", [0., 0., 1.], &args, &kwargs, eval)?;
        Ok(this)
    }

    /// Held fast until `snaps` newtons pull it off.
    fn weld<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        joined(this, "weld", "weld", [0., 0., 1.], &args, &kwargs, eval)?;
        Ok(this)
    }

    /// Hung by a line from `at` on it to `to`, a place in the world or on body `on`; as long as they are apart, or `long`. `link=.05` or `rope=.01` (and `mat`) make a chain or a rope one sees.
    fn rope<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("rope", &["body", "at", "to", "on", "long", "snaps", "until", "link", "rope", "mat", "name"], 3, &args.items, &kwargs)?;
        let heap = eval.heap();
        let said = |n: &str| b.get(n).filter(|v| !v.is_none());
        let size = |n: &str| -> anyhow::Result<Option<f64>> { let x = opt(&b, n)?; if x.is_some_and(|x| !(x > 1e-4 && x < 1e3)) { anyhow::bail!("rope() `{n}` is in metres") } Ok(x) };
        // One sees it when it is said what of.
        let of = match (said("link"), size("rope")?) {
            (Some(_), Some(_)) => anyhow::bail!("rope() is of links or a rope, not both"),
            (_, Some(r)) => Some(Links::Rope(r)),
            (Some(v), _) if num(v, "").is_err() => Some(Links::Asset(asset(v, "rope() `link`, a length or an asset,")?)),
            (Some(_), _) => size("link")?.map(Links::Ring),
            _ => said("mat").map(|_| Links::Rope(0.012)),
        };
        let mat = if matches!(of, Some(Links::Rope(_))) { "Rope" } else { "Steel" };
        let (mat, name, at) = (b.string("mat", mat)?, b.string("name", "")?, span(eval)?);
        let mut j = SimJoint { kind: "rope".into(), a: b.string("body", "")?, b: said("on").map(|_| b.string("on", "")).transpose()?, at: v3(&b, "at", [0.; 3], heap)?, to: Some(v3(&b, "to", [0.; 3], heap)?), axis: [0., 0., 1.], limits: size("long")?.map(|l| [0., l]), motor: None, snaps: opt(&b, "snaps")?, until: opt(&b, "until")?, seen: None, span: at.clone() };
        let n = on(this, eval, |s| Ok(s.joints.iter().filter(|j| j.seen.is_some()).count() + 1))?;
        let name = if name.is_empty() { format!("rope{n}") } else { name };
        j.seen = of.map(|of| Box::new(Hung { name, at: Spot::On(String::new()), to: None, worn: false, long: None, of, mat, strands: 1, spread: None, load: None, load_at: None, made: Made::default(), bones: None, swing: 1., span: at }));
        on(this, eval, |s| { s.joints.push(j); Ok(()) })?;
        Ok(this)
    }
}
