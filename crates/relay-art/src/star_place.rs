//! `world.place()`: a whole place from parts (`crate::place`).

use crate::place::{Eye, High, Item, Place, Put, Strew};
use crate::star_physics::asset;
use crate::starlib::*;
use allocative::Allocative;
use starlark::collections::SmallMap;
use starlark::environment::{GlobalsBuilder, Methods, MethodsBuilder, MethodsStatic};
use starlark::eval::Evaluator;
use starlark::values::dict::DictRef;
use starlark::values::none::NoneType;
use starlark::values::tuple::UnpackTuple;
use starlark::values::{Heap, NoSerialize, ProvidesStaticType, StarlarkPagablePanic, StarlarkValue, Value};
use starlark::{starlark_module, starlark_simple_value};
use starlark_derive::starlark_value;

type Args<'v> = UnpackTuple<Value<'v>>;
type Kw<'v> = SmallMap<String, Value<'v>>;

/// The place itself is the recipe's; this only stands for it.
#[derive(Debug, Clone, ProvidesStaticType, NoSerialize, Allocative, StarlarkPagablePanic)]
pub struct PlaceValue;
starlark_simple_value!(PlaceValue);

impl std::fmt::Display for PlaceValue {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        write!(f, "world.place(..)")
    }
}

#[starlark_value(type = "place")]
impl<'v> StarlarkValue<'v> for PlaceValue {
    fn get_methods() -> Option<&'static Methods> {
        static RES: MethodsStatic = MethodsStatic::new("place_methods", place_methods);
        Some(RES.methods())
    }
}

fn within(v: f64, from: f64, to: f64, b: &Bound, name: &str, what: &str) -> anyhow::Result<f64> {
    if v.is_finite() && (from..=to).contains(&v) { Ok(v) } else { anyhow::bail!("{} is {what}, {from} to {to}, not {v}", b.what(name)) }
}

/// A number, or from and to.
fn span<'v>(b: &Bound<'v>, name: &str, heap: Heap<'v>, what: &str) -> anyhow::Result<Option<[f64; 2]>> {
    let Some(v) = b.get(name) else { return Ok(None) };
    let s = vecn::<2>(v, heap, &b.what(name))?;
    if s.iter().any(|x| !x.is_finite()) || s[0] > s[1] { anyhow::bail!("{} is {what}, (from, to), not {v}", b.what(name)) }
    Ok(Some(s))
}

fn one_or_more<'v>(b: &Bound<'v>, name: &str, heap: Heap<'v>) -> anyhow::Result<Vec<String>> {
    match b.get(name) {
        None => Ok(Vec::new()),
        Some(v) if v.get_type() == "list" || v.get_type() == "tuple" => list(v, heap, &b.what(name))?.into_iter().map(|v| asset(v, &b.what(name))).collect(),
        Some(v) => Ok(vec![asset(v, &b.what(name))?]),
    }
}

/// What it is near to or kept off, each within so many metres: `"water"`, an asset, a list of them, or a dict with the metres.
fn reaches<'v>(b: &Bound<'v>, name: &str, heap: Heap<'v>, usual: f64) -> anyhow::Result<Vec<(String, f64)>> {
    let Some(v) = b.get(name) else { return Ok(Vec::new()) };
    // One and its metres: ("water", 3).
    if let Some([k, m]) = starlark::values::tuple::TupleRef::from_value(v).and_then(|t| <[Value; 2]>::try_from(t.content()).ok()).filter(|p| num(p[1], "").is_ok()) {
        return Ok(vec![(asset(k, &b.what(name))?, within(num(m, &b.what(name))?, 0., 1e4, b, name, "metres, by what they are from")?)]);
    }
    let Some(d) = DictRef::from_value(v) else { return Ok(one_or_more(b, name, heap)?.into_iter().map(|n| (n, usual)).collect()) };
    d.iter().map(|(k, m)| Ok((asset(k, &b.what(name))?, within(num(m, &b.what(name))?, 0., 1e4, b, name, "metres, by what they are from")?))).collect()
}

#[starlark_module]
fn place_methods(builder: &mut MethodsBuilder) {
    /// Stands something on the ground: `at` on the map, or `x` across the picture (0 left, 1 right) and `far` metres off.
    fn put<'v>(this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<NoneType> {
        let _ = this;
        const OWN: &[&str] = &["mesh", "at", "x", "far", "z", "on", "sink", "yaw", "rot", "lean", "kind", "same", "into"];
        // Anything else is for the game, as put() has it.
        let (own, props): (Vec<_>, Vec<_>) = kwargs.iter().map(|(k, v)| (k.clone(), *v)).partition(|(k, _)| OWN.contains(&k.as_str()));
        if let Some((k, near)) = props.iter().find_map(|(k, _)| nearest(k, &["sink", "lean", "yaw", "far", "scale"]).map(|n| (k, n))) {
            if near == "scale" || k == "size" { anyhow::bail!("p.put() has no `{k}`: make the asset as large as it is to be, or strew it with scale=") }
            anyhow::bail!("p.put() has no option `{k}`; did you mean `{near}`?");
        }
        let b = bind("p.put", OWN, 1, &args.items, &own.into_iter().collect())?;
        let heap = eval.heap();
        let mesh = asset(b.get("mesh").unwrap_or(Value::new_none()), "p.put() `mesh`")?;
        let s = store(eval)?;
        let span = here(eval, &s.file);
        let mut r = s.recipe.borrow_mut();
        let crate::recipe::Recipe { place, assets, .. } = &mut *r;
        let place = place.as_mut().expect("a place there is a value of");
        let at = match (b.get("at"), b.get("x").is_some() || b.get("far").is_some()) {
            (Some(_), true) => anyhow::bail!("p.put() takes at=(x, y) on the map, or x= and far= in the picture, not both"),
            (Some(v), false) => vecn::<2>(v, heap, "p.put() `at`, (x, y) on the map (its height is the ground's; z= says another),")?,
            (None, true) => {
                let e = place.eye.as_ref().ok_or_else(|| anyhow::anyhow!("p.put() x= and far= are by the picture, and the place has no eye: world.place(land, eye=(x, y), look=(x, y))"))?;
                e.place(within(b.f64("x", 0.5)?, -3., 4., &b, "x", "how far across the picture, 0 its left side and 1 its right")?, within(b.f64("far", 20.)?, 0.01, 1e5, &b, "far", "metres from the eye")?)
            }
            (None, false) => [0.; 2],
        };
        let same = b.get("same").map(|v| asset(v, "p.put() `same`")).transpose()?;
        if same.is_some() && ["x", "far", "z", "on", "sink", "lean"].iter().any(|k| b.get(k).is_some()) { anyhow::bail!("p.put() same= is where another stands, turned as it is; besides it only at= (so many metres from there) and yaw=") }
        let into = b.get("into").map(|v| -> anyhow::Result<(String, usize)> {
            Ok(match starlark::values::tuple::TupleRef::from_value(v).and_then(|t| <[Value; 2]>::try_from(t.content()).ok()) {
                Some([k, n]) => (asset(k, "p.put() `into`")?, within(num(n, "p.put() `into`, (rock, which of its hollows)")?, 0., 99., &b, "into", "a rock, or (rock, which of its hollows),")? as usize),
                None => (asset(v, "p.put() `into`")?, 0),
            })
        }).transpose()?;
        if into.is_some() && ["x", "far", "z", "on", "lean", "same"].iter().any(|k| b.get(k).is_some()) { anyhow::bail!("p.put() into= is in the hollow of a rock, looking out of it; besides it only at= (so many metres from there), yaw= and sink=") }
        // Water that is a land's lies where the land does.
        let own = b.get("at").is_none() && b.get("x").is_none() && b.get("far").is_none() && b.get("z").is_none() && same.is_none() && into.is_none() && assets.iter().find(|a| a.name == mesh).is_some_and(|a| a.parts.iter().any(|p| matches!(crate::world::grown(&p.shape).map(|g| &g.what), Some(crate::world::Kind::Water(w)) if matches!(&**w, crate::world::water::Water::Of(_)))));
        if at.iter().any(|x| !x.is_finite() || x.abs() > 1e5) { anyhow::bail!("p.put() `at` {at:?} is no place") }
        let high = match b.get("z") {
            _ if own => High::At(0.),
            _ if same.is_some() => High::Same(same.unwrap_or_default()),
            _ if into.is_some() => { let (of, nth) = into.unwrap_or_default(); High::Into { of, nth, sink: within(b.f64("sink", 0.)?, -1e4, 1e4, &b, "sink", "metres into the ground")? } }
            Some(v) => {
                if b.get("sink").is_some() || b.get("on").is_some() { anyhow::bail!("p.put() z= is an exact height; leave out sink= and on=") }
                High::At(within(num(v, "p.put() `z`")?, -1e5, 1e5, &b, "z", "a height in metres")?)
            }
            None => High::On { sink: within(b.f64("sink", 0.)?, -1e4, 1e4, &b, "sink", "metres into the ground")?, on: one_or_more(&b, "on", heap)? },
        };
        let rot = match (b.get("rot"), b.get("yaw")) {
            (Some(_), Some(_)) => anyhow::bail!("p.put() takes rot= or yaw=, not both"),
            (Some(v), None) => vecn::<3>(v, heap, "p.put() `rot`")?,
            (None, _) => [0., 0., b.f64("yaw", 0.)?],
        };
        if rot.iter().any(|x| !x.is_finite()) { anyhow::bail!("p.put() `rot` {rot:?} is no turn") }
        let mut map = serde_json::Map::new();
        for (k, v) in &props {
            map.insert(k.clone(), v.to_json_value().map_err(|e| anyhow::anyhow!("p.put() `{k}` cannot be written out: {e}"))?);
        }
        let p = Put { mesh, at, high, rot, lean: within(b.f64("lean", 0.)?, 0., 1., &b, "lean", "how much it leans as the ground does")?, kind: b.string("kind", "Static")?, props: map, span };
        place.items.push(Item::Put(p));
        Ok(NoneType)
    }

    /// It has rained: what lies under the sky is wet, and past the half water stands in joints, hollows and puddles.
    fn rain<'v>(this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<NoneType> {
        let _ = this;
        let b = bind("p.rain", &["much"], 0, &args.items, &kwargs)?;
        let much = within(b.f64("much", 0.8)?, 0., 1., &b, "much", "how much, .4 wet and 1 puddles")?;
        store(eval)?.recipe.borrow_mut().place.as_mut().expect("a place there is a value of").rain = Some(much);
        Ok(NoneType)
    }

    /// Side by side along a line on the map, their fronts to it: houses along a street (`wide` from front to front), lamps, a fence. No two
    /// alike stand beside each other where there are several kinds.
    fn row<'v>(this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<NoneType> {
        let _ = this;
        let b = bind("p.row", &["things", "line", "wide", "gap", "every", "side", "sink", "kind", "seed", "bend"], 2, &args.items, &kwargs)?;
        let heap = eval.heap();
        let things: Vec<String> = match b.get("things") { Some(v) if v.get_type() == "list" => list(v, heap, "p.row() `things`")?.into_iter().map(|v| asset(v, "p.row() `things`")).collect::<anyhow::Result<_>>()?, v => vec![asset(v.unwrap_or(Value::new_none()), "p.row() `things`, an asset or a list of them,")?] };
        if things.is_empty() { anyhow::bail!("p.row() `things` is empty") }
        let mut line: Vec<[f64; 2]> = list(b.get("line").unwrap_or(Value::new_none()), heap, "p.row() `line`, places (x, y) on the map,")?.into_iter().map(|v| vecn::<2>(v, heap, "p.row() `line`: each place is (x, y);")).collect::<anyhow::Result<_>>()?;
        line.dedup_by(|a, b| (a[0] - b[0]).hypot(a[1] - b[1]) < 1e-6);
        if line.len() < 2 || line.iter().flatten().any(|x| !x.is_finite() || x.abs() > 1e5) { anyhow::bail!("p.row() `line` needs two places on the map or more, [(x, y), (x, y)]") }
        let sides = match b.string("side", "both")?.as_str() { "both" => [true, true], "left" => [true, false], "right" => [false, true], x => anyhow::bail!("p.row() `side` is \"both\", \"left\" or \"right\" of the way the line goes, not {x:?}") };
        let wide = within(b.f64("wide", 0.)?, 0., 1000., &b, "wide", "metres from front to front over the line, 0 on it")?;
        let s = store(eval)?;
        let span = here(eval, &s.file);
        let row = crate::place::Row {
            things, line, wide, sides: if wide <= 0. { [true, false] } else { sides },
            every: b.get("every").map(|v| within(num(v, "p.row() `every`")?, 0.05, 1e4, &b, "every", "metres from one to the next")).transpose()?,
            gap: within(b.f64("gap", 0.)?, -50., 1e4, &b, "gap", "metres between two")?, sink: within(b.f64("sink", 0.)?, -100., 100., &b, "sink", "metres into the ground")?,
            seed: b.uint("seed", 1, 0)?, kind: b.string("kind", "Static")?, bend: b.get("bend").map(|v| within(num(v, "p.row() `bend`")?, -80., 80., &b, "bend", "degrees to the left")).transpose()?, span,
        };
        let mut r = s.recipe.borrow_mut();
        r.place.as_mut().expect("a place there is a value of").items.push(Item::Row(row));
        Ok(NoneType)
    }

    /// Mist that hangs at a place, `r` metres round: at the foot of a fall, in a hollow. Falls of water have their own.
    fn mist<'v>(this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<NoneType> {
        let _ = this;
        let b = bind("p.mist", &["at", "r", "much", "z"], 2, &args.items, &kwargs)?;
        let at = vecn::<2>(b.get("at").unwrap_or(Value::new_none()), eval.heap(), "p.mist() `at`, (x, y) on the map,")?;
        let m = crate::place::Mist { at, r: within(b.f64("r", 10.)?, 0.1, 1e4, &b, "r", "metres round")?, much: within(b.f64("much", 0.6)?, 0., 5., &b, "much", "how thick, .3 a breath, 1 a wall")?, z: b.get("z").map(|v| num(v, "p.mist() `z`")).transpose()? };
        store(eval)?.recipe.borrow_mut().place.as_mut().expect("a place there is a value of").items.push(Item::Mist(m));
        Ok(NoneType)
    }

    /// The sky over it, the light that gives and the air in between.
    fn sky<'v>(this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<NoneType> {
        let _ = this;
        let b = bind("p.sky", &["kind", "sun", "clouds", "size", "high", "seed", "wind", "warm", "power", "stars", "hazy", "air", "hold", "ranges"], 0, &args.items, &kwargs)?;
        let mut m = serde_json::Map::new();
        for k in ["kind", "sun", "clouds", "size", "high", "seed", "wind", "warm", "power", "stars", "hazy", "air", "hold", "ranges"] {
            if let Some(v) = b.get(k) { m.insert(k.into(), v.to_json_value().map_err(|e| anyhow::anyhow!("p.sky() `{k}`: {e}"))?); }
        }
        let s = store(eval)?;
        let mut r = s.recipe.borrow_mut();
        // Among mountains there are more of them where the land ends.
        let land = r.place.as_ref().map(|p| p.land.clone()).unwrap_or_default();
        if !m.contains_key("ranges") && r.assets.iter().filter(|a| a.name == land).flat_map(|a| &a.parts).any(|p| matches!(crate::world::grown(&p.shape).map(|g| &g.what), Some(crate::world::Kind::Land(l)) if l.high > 120. && matches!(l.kind.as_str(), "valley" | "mountains" | "canyon"))) { m.insert("ranges".into(), serde_json::json!(1.)); }
        let place = r.place.as_mut().expect("a place there is a value of");
        if let Some(e) = &place.eye { m.insert("ahead".into(), serde_json::json!(e.ahead())); }
        let v = serde_json::Value::Object(m);
        crate::render::sky::SkyAsk::read(&v).map_err(|e| anyhow::anyhow!("p.sky(): {e}"))?;
        place.sky = Some(v);
        Ok(NoneType)
    }

    /// Strews copies of something over the ground by rule.
    fn strew<'v>(this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<NoneType> {
        let _ = this;
        let b = bind("p.strew", &["things", "n", "per_m2", "slope", "height", "near", "off", "sight", "clump", "patch", "keep", "scale", "tilt", "sink", "far", "thin", "on", "tint", "tumble", "seed"], 1, &args.items, &kwargs)?;
        let heap = eval.heap();
        let v = b.get("things").unwrap_or(Value::new_none());
        let things: Vec<(String, f64)> = match DictRef::from_value(v) {
            Some(d) => d.iter().map(|(k, v)| Ok((asset(k, "p.strew() `things`")?, within(num(v, "a share")?, 0., 1e6, &b, "things", "shares by asset, each")?))).collect::<anyhow::Result<_>>()?,
            None => one_or_more(&b, "things", heap)?.into_iter().map(|n| (n, 1.)).collect(),
        };
        if things.iter().map(|t| t.1).sum::<f64>() <= 0. { anyhow::bail!("p.strew() needs an asset, a list of them, or {{asset: share}}") }
        let n = b.get("n").map(|v| num(v, "p.strew() `n`")).transpose()?;
        if n.is_some() == b.get("per_m2").is_some() { anyhow::bail!("p.strew() takes n= how many in all, or per_m2= how many on a square metre: one of them") }
        if let Some(n) = n {
            if n.fract() != 0. || !(1. ..=crate::place::MOST as f64).contains(&n) { anyhow::bail!("p.strew() `n` is how many copies, 1 to {} million, not {n}", crate::place::MOST / 1_000_000) }
        }
        let slope = match b.get("slope") {
            Some(v) if num(v, "").is_ok() => [0., num(v, "")?],
            _ => span(&b, "slope", heap, "degrees from level")?.unwrap_or([0., 40.]),
        };
        if slope[0] < 0. || slope[1] > 180. { anyhow::bail!("p.strew() `slope` is degrees from level, 0 to 180 (90 a wall, past it an overhang), not {slope:?}") }
        let far = match b.get("far") { Some(v) if num(v, "").is_ok() => Some([0., num(v, "")?]), _ => span(&b, "far", heap, "metres from the eye")? };
        let scale = match b.get("scale") { Some(v) if num(v, "").is_ok() => [num(v, "")?; 2], _ => span(&b, "scale", heap, "how large each is, times its own size")?.unwrap_or([0.8, 1.2]) };
        if scale[0] <= 0. || scale[1] > 1000. { anyhow::bail!("p.strew() `scale` is times its own size, above 0, not {scale:?}") }
        let above = |name: &str, what: &str| -> anyhow::Result<Option<f64>> { b.get(name).map(|v| within(num(v, &b.what(name))?, 0., 1e5, &b, name, what)).transpose() };
        let s = store(eval)?;
        let t = Strew {
            things, n: n.map(|n| n as u32), per: above("per_m2", "how many on a square metre")?.unwrap_or(0.), on: one_or_more(&b, "on", heap)?, round: Vec::new(), slope, height: span(&b, "height", heap, "metres")?,
            near: reaches(&b, "near", heap, 3.)?, off: reaches(&b, "off", heap, 1.)?, sight: one_or_more(&b, "sight", heap)?, clump: within(b.f64("clump", 0.)?, 0., 1., &b, "clump", "how much they stand in groups")?, patch: above("patch", "how wide a group is, in metres")?.filter(|p| *p > 0.),
            keep: above("keep", "metres between two")?, scale, tilt: within(b.f64("tilt", 0.)?, 0., 1., &b, "tilt", "how much each leans as the ground does")?, sink: within(b.f64("sink", 0.)?, -1e3, 1e3, &b, "sink", "metres into the ground")?,
            tumble: b.bool("tumble", false)?, tint: within(b.f64("tint", 0.15)?, 0., 1., &b, "tint", "how much one differs from the next")?, far, thin: above("thin", "metres from the eye")?.filter(|t| *t > 0.), seed: b.uint("seed", 1, 0)?, span: here(eval, &s.file),
        };
        let mut r = s.recipe.borrow_mut();
        let place = r.place.as_mut().expect("a place there is a value of");
        if place.eye.is_none() && (t.far.is_some() || t.thin.is_some()) { anyhow::bail!("p.strew() far= and thin= are metres from the eye, and the place has none: world.place(land, eye=(x, y), look=(x, y))") }
        place.items.push(Item::Strew(t));
        Ok(NoneType)
    }
}

#[starlark_module]
pub fn places(builder: &mut GlobalsBuilder) {
    /// A place to put things in: `land` its ground, `eye` where it is looked at from and `look` towards what.
    #[starlark(as_type = PlaceValue)]
    fn place<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<PlaceValue> {
        let b = bind("world.place", &["land", "eye", "look", "up", "lens", "wild"], 1, &args.items, &kwargs)?;
        let heap = eval.heap();
        let land = asset(b.get("land").unwrap_or(Value::new_none()), "world.place() `land`")?;
        let spot = |name: &str| -> anyhow::Result<Option<([f64; 2], Option<f64>)>> {
            let Some(v) = b.get(name) else { return Ok(None) };
            let l: Vec<f64> = list(v, heap, &b.what(name))?.into_iter().map(|x| num(x, &b.what(name))).collect::<anyhow::Result<_>>()?;
            if !(2..=3).contains(&l.len()) || l.iter().any(|x| !x.is_finite() || x.abs() > 1e5) { anyhow::bail!("{} is (x, y) on the ground, or (x, y, z)", b.what(name)) }
            Ok(Some(([l[0], l[1]], l.get(2).copied())))
        };
        let lens = within(b.f64("lens", 28.)?, 5., 1200., &b, "lens", "millimetres: 18 very wide, 28 a landscape, 85 from afar;")?;
        let wild = within(b.f64("wild", 1.)?, 0., 5., &b, "wild", "how much grows and lies before the eye by itself: 0 none, 1 as it is in the wild")?;
        let up = within(b.f64("up", 1.8)?, 0., 1e4, &b, "up", "metres over the ground")?;
        let eye = match (spot("eye")?, spot("look")?) {
            (None, None) => None,
            (Some((at, z)), Some((look, look_z))) => {
                if (at[0] - look[0]).hypot(at[1] - look[1]) < 1e-3 { anyhow::bail!("world.place() `look` is where its `eye` is: say another place to look towards") }
                Some(Eye { at, up, z, look, look_z, lens })
            }
            _ => anyhow::bail!("world.place() takes eye= and look= together: where it is looked at from, and towards where"),
        };
        let s = store(eval)?;
        let span = here(eval, &s.file);
        let mut r = s.recipe.borrow_mut();
        if let Some(p) = &r.place { anyhow::bail!("the recipe has a place already, at {}: one recipe makes one", p.span) }
        r.place = Some(Box::new(Place { land, eye, seen: Vec::new(), sky: None, wild, rain: None, items: Vec::new(), span }));
        Ok(PlaceValue)
    }
}
