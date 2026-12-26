//! `world.*` in a recipe (`crate::world`).

use crate::model::{solid as made, Op};
use crate::star_model::one_of;
use crate::star_solid::{seed, share, SolidValue};
use crate::starlib::*;
use crate::recipe::Shape;
use crate::world::course::{Marks, Path, Pool, Stream};
use crate::world::water::{self, Water};
use crate::world::{bed, gothic, kit as pieces, land, massif, paving, plant, prop, rock, ruin, tree, Grown, Kind};
use allocative::Allocative;
use relay_mesh::math::Xf;
use starlark::environment::{GlobalsBuilder, Methods, MethodsBuilder, MethodsStatic};
use starlark::eval::Evaluator;
use starlark::values::tuple::UnpackTuple;
use starlark::values::{Heap, NoSerialize, ProvidesStaticType, StarlarkPagablePanic, StarlarkValue, Value, ValueLike};
use starlark::{starlark_module, starlark_simple_value};
use starlark_derive::starlark_value;
use starlark_map::small_map::SmallMap;

type Args<'v> = UnpackTuple<Value<'v>>;
type Kw<'v> = SmallMap<String, Value<'v>>;

/// What is of more than one stuff: solids, each with the name of its material. `a.add(it)` adds them all.
#[derive(Debug, ProvidesStaticType, NoSerialize, Allocative, StarlarkPagablePanic)]
pub struct KitValue {
    #[allocative(skip)]
    pub parts: Vec<(String, Shape)>,
    /// What it is called on a body it hangs from, plumb and free to turn.
    pub plumb: Option<&'static str>,
}
starlark_simple_value!(KitValue);

impl std::fmt::Display for KitValue {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        write!(f, "kit({})", self.names())
    }
}

impl KitValue {
    pub fn names(&self) -> String {
        self.parts.iter().map(|p| p.0.as_str()).collect::<Vec<_>>().join(", ")
    }

    /// What each of its parts is to be of: as it calls it, or as `mats=` says.
    pub(crate) fn named(&self, b: &Bound) -> anyhow::Result<Vec<String>> {
        let mut names: Vec<String> = self.parts.iter().map(|p| p.0.to_string()).collect();
        let Some(v) = b.get("mats") else { return Ok(names) };
        // One name alone is of what most of it is.
        if let (Some(m), Some(n)) = (v.unpack_str(), names.first_mut()) { *n = m.to_string(); return Ok(names) }
        let d = starlark::values::dict::DictRef::from_value(v).ok_or_else(|| anyhow::anyhow!("add() `mats` of a kit should be a dict from its own names ({}) to yours, not {v}", self.names()))?;
        for (from, to) in d.iter() {
            let (from, to) = (from.unpack_str().unwrap_or_default(), to.unpack_str().ok_or_else(|| anyhow::anyhow!("add() `mats`: a material's name is text"))?);
            let i = self.parts.iter().position(|p| p.0 == from).ok_or_else(|| anyhow::anyhow!("add() `mats`: it has no {from:?}; it is of {}", self.names()))?;
            names[i] = to.to_string();
        }
        Ok(names)
    }
}

#[starlark_value(type = "kit")]
impl<'v> StarlarkValue<'v> for KitValue {
    fn get_methods() -> Option<&'static Methods> {
        static RES: MethodsStatic = MethodsStatic::new("kit_methods", kit_methods);
        Some(RES.methods())
    }
}

/// The stone steps one of its words is given, as world.stairs() made them.
fn steps(b: &Bound, name: &str) -> Option<crate::world::kit::Kit> {
    match &crate::world::grown(&b.get(name)?.downcast_ref::<KitValue>()?.parts.first()?.1)?.what { Kind::Kit(k) if k.what == "stairs" && k.kind == "stone" => Some(k.clone()), _ => None }
}

/// The water that runs down over them.
fn over_steps(b: &Bound, k: &crate::world::kit::Kit) -> anyhow::Result<KitValue> {
    let n = if k.n > 0 { k.n } else { (k.size[2] / 0.175).round().max(1.) as u32 };
    let wide = within(b.f64("width", k.size[0] * 0.86)?, 0.1, k.size[0], b, "width", "metres, no wider than its steps,")?;
    Ok(kit(Kind::Water(Box::new(Water::Down(water::Down { size: k.size, n, wide, at: within(b.f64("at", k.size[0] / 2.)?, 0., k.size[0], b, "at", "metres along its steps,")?, low: within(b.f64("low", 0.)?, 0., 50., b, "low", "metres it goes on falling under them,")?, pool: b.get("pool").map(|_| within(b.f64("pool", 0.)?, 0., k.size[2], b, "pool", "metres that still water stands over the foot of the steps,")).transpose()?, seed: seed(b)? as u64 }))), &["Water", "Wet"]))
}

#[starlark_module]
fn kit_methods(builder: &mut MethodsBuilder) {
    /// The part of it that is of one material, as a solid.
    fn solid<'v>(this: Value<'v>, #[starlark(require = pos)] mat: &str) -> anyhow::Result<SolidValue> {
        let k = this.downcast_ref::<KitValue>().ok_or_else(|| anyhow::anyhow!("not a kit"))?;
        k.parts.iter().find(|p| p.0 == mat).map(|p| SolidValue { shape: p.1.clone() }).ok_or_else(|| anyhow::anyhow!("solid(): it has no {mat:?}; it is of {}", k.names()))
    }

    /// All of it scaled, turned round X, Y, Z, then moved.
    fn r#move<'v>(this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, heap: Heap<'v>) -> anyhow::Result<KitValue> {
        let k = this.downcast_ref::<KitValue>().ok_or_else(|| anyhow::anyhow!("not a kit"))?;
        let b = bind("move", &["at", "rot", "scale", "m"], 0, &args.items, &kwargs)?;
        let s = match b.get("scale") { None => [1.; 3], Some(v) => match num(v, "") { Ok(n) => [n; 3], Err(_) => vecn::<3>(v, heap, "move() `scale`")? } };
        if s.iter().any(|x| x.is_nan() || *x <= 0.) { anyhow::bail!("move() `scale` should be more than zero") }
        let xf = b.place(heap)?.then_after(&Xf::scale(s));
        Ok(KitValue { parts: k.parts.iter().map(|(n, s)| (n.clone(), Shape::Solid(Box::new(crate::recipe::Solid::Moved { of: s.clone(), xf })))).collect(), plumb: k.plumb })
    }

    /// The names of its materials.
    fn mats<'v>(this: Value<'v>) -> anyhow::Result<Vec<String>> {
        Ok(this.downcast_ref::<KitValue>().ok_or_else(|| anyhow::anyhow!("not a kit"))?.parts.iter().map(|p| p.0.to_string()).collect())
    }
}

/// `a.add(kit, at=, rot=, mats={"Bark": "OakBark"})`: each part of it in its material. False if it is no kit.
pub fn added<'v>(this: Value<'v>, args: &[Value<'v>], kwargs: &Kw<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<bool> {
    let Some(first) = args.first().copied().or_else(|| kwargs.get("shape").copied()) else { return Ok(false) };
    let Some(k) = first.downcast_ref::<KitValue>() else { return Ok(false) };
    let b = bind("add", &["shape", "mats", "at", "rot", "m", "wear_all", "offset", "uvscale"], 1, args, kwargs)?;
    let xf = b.place(eval.heap())?;
    let names = k.named(&b)?;
    for ((_, shape), mat) in k.parts.iter().zip(names) {
        add_part(this, &b, shape.clone(), mat, xf, crate::model::uv_of(shape), eval)?;
    }
    Ok(true)
}

fn shape(what: Kind, part: u8) -> Shape {
    made(Op::Grown(Grown { what, part, level: 0 }))
}

fn one(what: Kind) -> SolidValue {
    SolidValue { shape: shape(what, 0) }
}

#[allow(clippy::too_many_arguments)]
fn building(what: &str, kind: String, size: [f64; 3], open: Vec<[f64; 4]>, round: bool, end: bool, n: u32, b: &Bound) -> anyhow::Result<KitValue> {
    if size.iter().any(|x| !(0.01..=200.).contains(x)) { anyhow::bail!("{}(): each piece is 0.01 to 200 metres a side, not {size:?}", b.fname) }
    let k = pieces::Kit { what: what.into(), kind, size, seed: seed(b)? as u64, age: share(b, "age", 0.15)?, n, open, round, end, grime: 0., foot: false, gable: if what == "wall" { b.f64("gable", 0.)? } else { 0. } };
    let names = pieces::mats(&k.what, &k.kind);
    Ok(kit(Kind::Kit(k), names))
}

/// Its parts in order, each of the material named.
fn kit(what: Kind, names: &[&'static str]) -> KitValue {
    KitValue { parts: names.iter().enumerate().map(|(i, n)| (n.to_string(), shape(what.clone(), i as u8))).collect(), plumb: None }
}

/// A solid, a kit, a dict of solids by their materials or a list of any of them, as one kit.
fn any<'v>(v: Value<'v>, what: &str, heap: Heap<'v>) -> anyhow::Result<KitValue> {
    if let Some(k) = v.downcast_ref::<KitValue>() { return Ok(KitValue { parts: k.parts.clone(), plumb: k.plumb }) }
    let mut all: Vec<(String, Vec<Shape>)> = Vec::new();
    let mut put = |n: String, s: Shape| match all.iter_mut().find(|x| x.0 == n) { Some(x) => x.1.push(s), None => all.push((n, vec![s])) };
    if let Some(d) = starlark::values::dict::DictRef::from_value(v) {
        for (n, s) in d.iter() { put(n.unpack_str().ok_or_else(|| anyhow::anyhow!("{what}: a material's name is text, not {n}"))?.to_string(), crate::star_solid::shape_of(s, what)?) }
    } else if matches!(v.get_type(), "list" | "tuple") {
        for x in list(v, heap, what)? { for (n, s) in any(x, what, heap)?.parts { put(n, s) } }
    } else { put("Stone".into(), crate::star_solid::shape_of(v, what)?) }
    if all.is_empty() { anyhow::bail!("{what}: there is nothing in it") }
    if all.len() > 24 { anyhow::bail!("{what}: {} materials; at most 24", all.len()) }
    Ok(KitValue { parts: all.into_iter().map(|(n, mut s)| { let one = if s.len() == 1 { s.remove(0) } else { let at = (0..s.len() as u32).map(|i| (i, Xf::IDENTITY)).collect(); made(Op::Copies { of: s, at }) }; (n, one) }).collect(), plumb: None })
}

/// A piece of gothic stonework; `slim`: how many times its width its height may be, from and to.
fn carved(b: &Bound, what: &str, size: [f64; 3], [orders, lights]: [u32; 2], slim: [f64; 2]) -> anyhow::Result<KitValue> {
    if size.iter().any(|x| !(0.05..=1000.).contains(x)) { anyhow::bail!("{}(): 0.05 to 1000 metres a side, not {size:?}", b.fname) }
    let k = size[2] / size[0];
    if k < slim[0] || k > slim[1] { anyhow::bail!("{}(): height={} is {k:.2} times width={}; between {} and {} times it can be drawn", b.fname, size[2], size[0], slim[0], slim[1]) }
    let has = |n: &str| if b.knows(n) { b.bool(n, what == "portal") } else { Ok(false) };
    let g = gothic::Gothic {
        what: what.into(), size, seed: seed(b)? as u64, orders, lights, petals: if b.knows("petals") { whole(b, "petals", 12, 4, 32)? } else { 12 }, point: if b.knows("point") { within(b.f64("point", 1.)?, 0.5, 3., b, "point", "1 pointed as an equal triangle, .5 round, 2 a lancet;")? } else { 1. },
        open: b.knows("open") && b.bool("open", false)?, ring: has("ring")?, gable: has("gable")? || what == "temple" && b.bool("roof", false)?, piers: if what == "temple" { b.bool("piers", true)? } else { has("piers")? }, wall: if b.knows("wall") { within(b.f64("wall", 0.)?, 0., 1000., b, "wall", "metres of wall to each side")? } else { 0. },
    };
    let names = gothic::mats(what);
    Ok(kit(Kind::Gothic(g), names))
}

fn above(b: &Bound, name: &str, usual: f64) -> anyhow::Result<f64> {
    let v = b.f64(name, usual)?;
    if v > 0. && v.is_finite() { Ok(v) } else { anyhow::bail!("{} should be above zero, is {v}", b.what(name)) }
}

/// A tower, a castle or an aqueduct: the materials it has are its kit.
#[allow(clippy::too_many_arguments)]
fn built(b: &Bound, what: &str, size: [f64; 3], n: u32, tiers: u32, root: f64, point: f64, on: Option<Shape>) -> anyhow::Result<KitValue> {
    use crate::world::castle::{Castle, MATS, ROOFS};
    let c = Castle {
        what: what.into(), size, seed: seed(b)? as u64, n, tiers, on,
        roof: if b.knows("roof") { one_of(b, "roof", "spire", &ROOFS)? } else { "flat".into() },
        root: within(b.f64("root", root)?, 0., 2000., b, "root", "metres under the ground")?,
        point: within(b.f64("point", point)?, 0.5, 3., b, "point", "1 pointed as an equal triangle, .5 round, 2 a lancet;")?,
        lit: if b.knows("lit") { share(b, "lit", 0.)? } else { 0. },
    };
    let mut k = kit(Kind::Castle(Box::new(c.clone())), &MATS);
    if c.lit <= 0. { k.parts.truncate(4) }
    if what == "aqueduct" { k.parts.truncate(2) } else if matches!(c.roof.as_str(), "battlements" | "flat") && what == "tower" { k.parts.remove(2); }
    Ok(k)
}

fn whole(b: &Bound, name: &str, usual: u32, from: u32, to: u32) -> anyhow::Result<u32> {
    let v = b.f64(name, usual as f64)?;
    if v.fract() == 0. && (from as f64..=to as f64).contains(&v) { Ok(v as u32) } else { anyhow::bail!("{} is a whole number from {from} to {to}, not {v}", b.what(name)) }
}

/// Its longest side, or all three.
fn size<'v>(b: &Bound<'v>, usual: [f64; 3], heap: Heap<'v>) -> anyhow::Result<[f64; 3]> {
    let v = match b.get("size") { None => usual, Some(v) => match num(v, "") { Ok(n) => { let m = usual.iter().fold(0f64, |a, b| a.max(*b)); usual.map(|x| x / m * n) } Err(_) => vecn::<3>(v, heap, &b.what("size"))? } };
    if v.iter().any(|x| !x.is_finite() || !(1e-3..=2000.).contains(x)) { anyhow::bail!("{} is in metres, 0.001 to 2000, not {v:?}", b.what("size")) }
    Ok(v)
}

/// Rock as large as a hill: a number for its size is its height, and its foot is as wide as its kind is.
fn large<'v>(b: &Bound<'v>, kind: String, seed: u64, heap: Heap<'v>) -> anyhow::Result<massif::Massif> {
    let usual = massif::usual(&kind);
    let size = match b.get("size") {
        None => usual,
        Some(v) => match num(v, "") { Ok(h) => usual.map(|x| x / usual[2] * h), Err(_) => vecn::<3>(v, heap, &b.what("size"))? },
    };
    if size.iter().any(|x| !(1. ..=3000.).contains(x)) { anyhow::bail!("{} is its height or (x, y, z), each 1 to 3000 metres, not {size:?}; a smaller stone is kind=\"crag\" or \"boulder\"", b.what("size")) }
    let least = size[0].min(size[1]);
    let mut hollows = Vec::new();
    if let Some(v) = b.get("hollow") {
        let many = if starlark::values::dict::DictRef::from_value(v).is_some() || v.downcast_ref::<KitValue>().is_some() { vec![v] } else { list(v, heap, &b.what("hollow"))? };
        const NAMES: [&str; 5] = ["face", "floor", "width", "height", "depth"];
        for h in many {
            // A door says itself how large its room is.
            if let Some(k) = h.downcast_ref::<KitValue>() {
                let Some(Kind::Gothic(g)) = k.parts.iter().find_map(|p| crate::world::grown(&p.1)).map(|g| &g.what) else { anyhow::bail!("{} is as large as a world.portal(), .window() or .temple(), or {{\"width\": 12, \"height\": 20, \"depth\": 10}}", b.what("hollow")) };
                hollows.push([0., 0., g.size[0] * 1.02 + g.wall * 1.5, g.size[2] * 1.02 + g.wall * 0.8, g.size[1] * 1.6]);
                continue;
            }
            let Some(d) = starlark::values::dict::DictRef::from_value(h) else { anyhow::bail!("{} is a room cut into it, or a list of them: {{\"face\": 0, \"width\": 12, \"height\": 20, \"depth\": 10}}", b.what("hollow")) };
            let mut o = [0., 0., least * 0.3, least * 0.45, least * 0.35];
            for (k, v) in d.iter() {
                let Some(i) = k.unpack_str().and_then(|k| NAMES.iter().position(|n| *n == k)) else { anyhow::bail!("{} has {}: face (degrees round from -y), floor, width, height and depth in metres", b.what("hollow"), k) };
                o[i] = num(v, &format!("{} {:?}", b.what("hollow"), NAMES[i]))?;
            }
            if o[2..].iter().any(|x| !(0.1..=2000.).contains(x)) || !o[0].is_finite() || !(0. ..=size[2]).contains(&o[1]) { anyhow::bail!("{}: width, height and depth are metres above zero and its floor is within the rock, not {o:?}", b.what("hollow")) }
            hollows.push(o);
        }
    }
    let beds = b.f64("beds", 1.)?;
    if !(0. ..=4.).contains(&beds) { anyhow::bail!("{} is how much its layers stand out, 0 to 4, not {beds}", b.what("beds")) }
    let bed = b.f64("bed", 0.)?;
    if !(0. ..=size[2]).contains(&bed) { anyhow::bail!("{} is how thick one layer is in metres, less than its height, not {bed}", b.what("bed")) }
    let scree = share(b, "scree", massif::scree(&kind))?;
    Ok(massif::Massif { size, seed, rough: share(b, "rough", 0.5)?, beds, bed, scree, hollows, fine: b.uint("fine", 260, 24)?.min(900), kind })
}

fn within(v: f64, lo: f64, hi: f64, b: &Bound, name: &str, is: &str) -> anyhow::Result<f64> {
    if (lo..=hi).contains(&v) { Ok(v) } else { anyhow::bail!("{} is {is} {lo} to {hi}, not {v}", b.what(name)) }
}

/// A line on the map: one place, some of them, or a dict with its numbers.
type Line = (Vec<[f64; 2]>, std::collections::BTreeMap<String, f64>);

fn lines<'v>(b: &Bound<'v>, name: &str, extra: &[&str], heap: Heap<'v>) -> anyhow::Result<Vec<Line>> {
    let what = b.what(name);
    let Some(v) = b.get(name) else { return Ok(Vec::new()) };
    let shape = || anyhow::anyhow!("{what} is a list, each of it (x, y) where it springs, [(x, y), (x, y), ..] along it, or {{\"at\": those{}}}", extra.iter().map(|e| format!(", {e:?}: 5")).collect::<String>());
    let is_pair = |v: Value<'v>| list(v, heap, "").is_ok_and(|l| l.len() == 2 && l.iter().all(|x| num(*x, "").is_ok()));
    let course = |v: Value<'v>| -> anyhow::Result<Vec<[f64; 2]>> { if is_pair(v) { Ok(vec![vecn::<2>(v, heap, &what)?]) } else { list(v, heap, &what)?.into_iter().map(|p| vecn::<2>(p, heap, &what)).collect() } };
    let one = |v: Value<'v>| -> anyhow::Result<Line> {
        let mut more = std::collections::BTreeMap::new();
        let at = match starlark::values::dict::DictRef::from_value(v) {
            None => course(v)?,
            Some(d) => {
                let mut at = None;
                for (k, v) in d.iter() {
                    let k = k.unpack_str().unwrap_or_default();
                    if k == "at" { at = Some(course(v)?) } else if extra.contains(&k) { more.insert(k.to_string(), num(v, &format!("{what} {k:?}"))?); } else { anyhow::bail!("{what} has no {k:?}; it takes \"at\", {}", extra.join(", ")) }
                }
                at.ok_or_else(shape)?
            }
        };
        if at.is_empty() || at.iter().flatten().any(|x| !x.is_finite()) || at.windows(2).any(|w| w[0] == w[1]) { anyhow::bail!("{what}: places on the map, no two the same one after the other") }
        Ok((at, more))
    };
    // One alone need not be in a list: [(x, y), (x, y)] of places is a course only inside another.
    if starlark::values::dict::DictRef::from_value(v).is_some() || is_pair(v) { return Ok(vec![one(v)?]) }
    list(v, heap, &what).map_err(|_| shape())?.into_iter().map(one).collect()
}

/// Streams, pools, a lake and paths of a land that has a height each `step` metres: none is by itself too narrow for it.
fn marks<'v>(b: &Bound<'v>, heap: Heap<'v>, step: f64) -> anyhow::Result<Marks> {
    let of = |m: &std::collections::BTreeMap<String, f64>, k: &str, usual: f64, lo: f64, hi: f64| -> anyhow::Result<f64> { let v = m.get(k).copied().unwrap_or(usual); if (lo..=hi).contains(&v) { Ok(v) } else { anyhow::bail!("world.terrain(): {k:?} is {lo} to {hi}, not {v}") } };
    let streams = lines(b, "streams", &["width", "depth", "falls", "stones"], heap)?.into_iter().map(|(at, m)| {
        let width = of(&m, "width", 5f64.max(step * 3.), 0.1, 2000.)?;
        Ok(Stream { at, width, depth: of(&m, "depth", (width * 0.12).clamp(0.15, 3.), 0.01, 200.)?, falls: m.get("falls").map(|_| of(&m, "falls", 0., 0., 400.).map(|f| f as u32)).transpose()?, stones: of(&m, "stones", 1., 0., 3.)? })
    }).collect::<anyhow::Result<_>>()?;
    let paths: Vec<Path> = lines(b, "paths", &["width"], heap)?.into_iter().map(|(at, m)| Ok(Path { at, width: of(&m, "width", 2.5f64.max(step * 2.6), 0.1, 500.)? })).collect::<anyhow::Result<_>>()?;
    if let Some(p) = paths.iter().find(|p| p.at.len() < 2) { anyhow::bail!("world.terrain() `paths`: one goes through two places or more, [(x, y), (x, y)]; {:?} is one place", p.at[0]) }
    let mut pools = Vec::new();
    if let Some(v) = b.get("pools") {
        let what = b.what("pools");
        let all = list(v, heap, &what)?;
        let many = all.first().is_none_or(|f| num(*f, "").is_err());
        for p in if many { all } else { vec![v] } {
            let p: Vec<f64> = list(p, heap, &what)?.into_iter().map(|x| num(x, &what)).collect::<anyhow::Result<_>>()?;
            if !(3..=4).contains(&p.len()) || p.iter().any(|x| !x.is_finite()) || p[2] <= 0. { anyhow::bail!("{what} are (x, y, how far round), each in metres, with how deep as a fourth") }
            pools.push(Pool { at: [p[0], p[1]], r: p[2], depth: p.get(3).copied().unwrap_or(p[2] * 0.22).clamp(0.02, 500.) });
        }
    }
    Ok(Marks { streams, pools, paths, lake: b.get("lake").map(|v| num(v, &b.what("lake"))).transpose()? })
}

#[starlark_module]
pub fn worlds(builder: &mut GlobalsBuilder) {
    /// A stone standing on z = 0: `size` its longest side or (x, y, z); kind boulder, crag, layered, slab, pebble or cliff.
    /// Or rock as large as a hill: tower, pillar, spire, wall, butte, arch, columns, splinters, plateau or mount, a number being its height.
    fn rock<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, heap: Heap<'v>) -> anyhow::Result<SolidValue> {
        let b = bind("world.rock", &["size", "kind", "seed", "rough", "fine", "beds", "bed", "scree", "hollow"], 0, &args.items, &kwargs)?;
        let all: Vec<&str> = rock::KINDS.into_iter().chain(massif::KINDS).collect();
        let kind = one_of(&b, "kind", "crag", &all)?;
        let seed = seed(&b)? as u64;
        if massif::KINDS.contains(&kind.as_str()) { return Ok(one(Kind::Massif(large(&b, kind, seed, heap)?))) }
        if let Some(n) = ["beds", "bed", "scree", "hollow"].into_iter().find(|n| b.get(n).is_some()) { anyhow::bail!("{} is for rock as large as a hill: kind={}; a {kind} has none", b.what(n), massif::KINDS.map(|k| format!("{k:?}")).join(", ")) }
        let mut d = crate::model::Dice::new(seed, 0x51E);
        let wall = kind == "cliff";
        let usual = match kind.as_str() { "slab" => [1., d.from(0.6, 0.85), d.from(0.2, 0.3)], "layered" => [1., d.from(0.6, 0.9), d.from(0.4, 0.62)], "cliff" => [8., 3., 6.], "pebble" => [0.08, 0.06, 0.035], _ => [1., d.from(0.68, 0.95), d.from(0.55, 0.85)] };
        Ok(one(Kind::Rock(rock::Rock { size: size(&b, usual, heap)?, kind, seed, rough: share(&b, "rough", 0.5)?, fine: b.uint("fine", if wall { 220 } else { 150 }, 12)?.min(400) })))
    }

    /// Land about the origin, `size` metres a side and `height` from its lowest place to its highest, cut by its own rivers.
    /// `plan`: fn(u, v) or rows of numbers, 0 to 1 over it, where it should be high. `pads`: [(x, y, r), ..] made level to build on.
    /// `name`: written for Unreal's Landscape too, as 16-bit heights and a mask for each kind of ground.
    fn terrain<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<SolidValue> {
        let b = bind("world.terrain", &["size", "height", "kind", "seed", "res", "erode", "plan", "pads", "streams", "pools", "lake", "paths", "tris", "name"], 0, &args.items, &kwargs)?;
        let heap = eval.heap();
        let kind = one_of(&b, "kind", "mountains", &land::KINDS)?;
        let size = above(&b, "size", 1000.)?;
        let high = above(&b, "height", size * match kind.as_str() { "mountains" => 0.34, "hills" => 0.09, "valley" => 0.24, "canyon" => 0.17, "island" => 0.16, "volcano" => 0.30, _ => 0.05 })?;
        if !(1. ..=50_000.).contains(&size) || high > size * 4. { anyhow::bail!("{} is metres a side, 1 to 50000, and `height` no more than four times it; got {size} and {high}", b.what("size")) }
        // A size Unreal's Landscape takes as it is, when it is written for one.
        let res = whole(&b, "res", if b.get("name").is_some() { 1009 } else { 1025 }, 33, 4097)?;
        let plan = match b.get("plan") {
            None => None,
            Some(v) if v.get_type() == "function" => {
                const N: u32 = 65;
                let mut to = Vec::with_capacity((N * N) as usize);
                for i in 0..N * N {
                    let (x, y) = ((i % N) as f64 / (N - 1) as f64, (i / N) as f64 / (N - 1) as f64);
                    let z = eval.eval_function(v, &[heap.alloc(x), heap.alloc(y)], &[]).map_err(|e| anyhow::anyhow!("world.terrain() `plan`: {}", e.without_diagnostic()))?;
                    to.push(num(z, "world.terrain() `plan(u, v)`")?);
                }
                Some((N, to))
            }
            Some(v) => {
                let rows: Vec<Vec<f64>> = list(v, heap, &b.what("plan"))?.into_iter().map(|r| list(r, heap, &b.what("plan"))?.into_iter().map(|x| num(x, &b.what("plan"))).collect()).collect::<anyhow::Result<_>>()?;
                let n = rows.len();
                if n < 2 || rows.iter().any(|r| r.len() != n) { anyhow::bail!("{} should be fn(u, v) or as many rows as each has numbers, at least 2", b.what("plan")) }
                Some((n as u32, rows.concat()))
            }
        };
        let plan = plan.map(|(n, v)| {
            if v.iter().any(|x| !x.is_finite()) { anyhow::bail!("{} gave a number that is none", b.what("plan")) }
            Ok((n, v.into_iter().map(|x| x.clamp(0., 1.) as f32).collect()))
        }).transpose()?;
        let mut pads = Vec::new();
        for p in b.get("pads").map_or(Ok(Vec::new()), |v| list(v, heap, &b.what("pads")))? {
            let p: Vec<f64> = list(p, heap, &b.what("pads"))?.into_iter().map(|x| num(x, &b.what("pads"))).collect::<anyhow::Result<_>>()?;
            if !(3..=4).contains(&p.len()) || p.iter().any(|x| !x.is_finite()) || p[2] <= 0. { anyhow::bail!("{} are (x, y, how far round), each in metres, with how far it runs out as a fourth", b.what("pads")) }
            pads.push([p[0], p[1], p[2], p.get(3).copied().unwrap_or(p[2] * 0.8).max(0.)]);
        }
        let marks = marks(&b, heap, size / (res - 1) as f64)?;
        let tris = whole(&b, "tris", if marks.none() { 60_000 } else { 160_000 }, 200, 1_000_000)?;
        let l = land::Land { marks, size, high, kind, seed: seed(&b)? as u64, res, erode: b.f64("erode", 1.)?.clamp(0., 4.), plan, pads, tris };
        if let Some(name) = b.get("name").map(|_| b.string("name", "")).transpose()? {
            if name.is_empty() || !name.chars().all(|c| c.is_ascii_alphanumeric() || c == '_') { anyhow::bail!("{} is letters, numbers and _, not {name:?}", b.what("name")) }
            let mut r = store(eval)?.recipe.borrow_mut();
            if r.lands.iter().any(|x| x.0 == name && x.1 != l) { anyhow::bail!("{}: there is another land named {name:?}", b.what("name")) }
            if !r.lands.iter().any(|x| x.0 == name) { r.lands.push((name, l.clone())) }
        }
        Ok(one(Kind::Land(l)))
    }

    /// The top of the water a land holds (`streams`, `pools`, `lake` of world.terrain): a kit of "Water", where the land is. Of
    /// world.stairs() of stone: what runs down over its steps, `width` metres of them about x = `at`, and `low` metres on down under their foot, or with foam on still water that stands `pool` metres over it; put it with same= the steps.
    fn water<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>) -> anyhow::Result<KitValue> {
        let b = bind("world.water", &["land", "width", "at", "low", "pool", "seed"], 1, &args.items, &kwargs)?;
        if let Some(k) = steps(&b, "land") { return over_steps(&b, &k) }
        if ["width", "at", "low", "pool"].iter().any(|k| b.get(k).is_some()) { anyhow::bail!("world.water() width=, at=, low= and pool= are of what runs over world.stairs(); a land's streams have a width of their own") }
        let on = crate::star_solid::shape_of(b.get("land").unwrap_or(Value::new_none()), &b.what("land"))?;
        let Some(Grown { what: Kind::Land(l), .. }) = crate::world::grown(&on) else { anyhow::bail!("{} is what world.terrain() or world.stairs() of stone gave, before it is in an asset", b.what("land")) };
        if !l.marks.wet() { anyhow::bail!("world.water(): that land has none; world.terrain(streams=[(x, y)], pools=[(x, y, r)] or lake=z) makes some") }
        let w = Water::Of(l.clone());
        let names = w.mats();
        Ok(kit(Kind::Water(Box::new(w)), names))
    }

    /// A fall of water from `height` down to 0, thrown to -y; or down a rock `on` as it is, from `top` (a share of its height) on the
    /// side `face` degrees round from -y; or over world.stairs() of stone, as world.water(steps). `low`: where it ends. `out`: metres a second it leaves its lip at. A kit of "Falls".
    fn falls<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>) -> anyhow::Result<KitValue> {
        let b = bind("world.falls", &["height", "width", "seed", "on", "face", "top", "low", "out", "at", "pool"], 0, &args.items, &kwargs)?;
        if let Some(k) = steps(&b, "on") {
            // Down a flight of steps it is a sheet over each of them, as high as they are.
            if let Some(n) = ["top", "face", "out"].iter().find(|n| b.get(n).is_some()) { anyhow::bail!("world.falls(on=) steps: it comes down all of them, from their top and to their front; {} is of a fall down a rock. width=, at=, low= and pool= are taken", b.what(n)) }
            if b.get("height").is_some() && (b.f64("height", 0.)? - k.size[2]).abs() > 0.02 * k.size[2] { anyhow::bail!("world.falls(on=) steps: it is as high as they are, {} m; low= is how far it goes on falling under them", k.size[2]) }
            return over_steps(&b, &k);
        }
        if b.get("at").is_some() || b.get("pool").is_some() { anyhow::bail!("world.falls() at= and pool= are of what runs over world.stairs(); on a rock face= says which side") }
        let on = b.get("on").map(|v| crate::star_solid::shape_of(v, &b.what("on"))).transpose()?;
        let low = b.f64("low", 0.)?;
        let high = match (&on, b.get("height"), b.get("top")) {
            (Some(_), Some(_), Some(_)) => anyhow::bail!("world.falls() takes height= in metres or top= as a share of the rock, not both"),
            (None, _, Some(_)) => anyhow::bail!("world.falls() top= is a share of the rock it comes down: say that with on="),
            (Some(s), None, _) => {
                let top = within(b.f64("top", 0.86)?, 0.02, 1., &b, "top", "a share of its height,")?;
                let Some(h) = crate::world::high(s) else { anyhow::bail!("world.falls(on=): say height= in metres; only of world.rock() is it known how high it is") };
                low + (h - low) * top
            }
            _ => above(&b, "height", 20.)?,
        };
        if !(0.2..=2000.).contains(&(high - low)) { anyhow::bail!("world.falls() falls 0.2 to 2000 metres, not {}", high - low) }
        let wide = above(&b, "width", ((high - low) * 0.10).clamp(0.3, 12.))?;
        if wide > (high - low) * 40. || wide > 2000. { anyhow::bail!("{} is metres, no more than 2000 or forty times its height; got {wide}", b.what("width")) }
        let f = water::Falls { high, wide, seed: seed(&b)? as u64, on, face: b.f64("face", 0.)?, low, out: within(b.f64("out", 1.2)?, 0., 30., &b, "out", "metres a second,")? };
        Ok(kit(Kind::Water(Box::new(Water::Falls(f))), &["Falls"]))
    }

    /// Round pools with a brim, one over the other down a slope from +y to the origin: a kit of "Stone", "Water" and the "Falls" over their brims.
    fn terraces<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>) -> anyhow::Result<KitValue> {
        let b = bind("world.terraces", &["width", "drop", "run", "n", "size", "seed"], 0, &args.items, &kwargs)?;
        let wide = above(&b, "width", 20.)?;
        let run = above(&b, "run", wide * 0.8)?;
        let size = above(&b, "size", (wide * run).sqrt() * 0.17)?;
        if size > wide.max(run) * 1.2 || wide.max(run) > 5000. { anyhow::bail!("world.terraces(): pools {size} metres across do not fit on {wide} by {run} metres") }
        let n = whole(&b, "n", ((wide * run) / (size * size) * 1.3).clamp(1., 400.) as u32, 1, 400)?;
        let t = water::Terraces { wide, run, size, n, drop: within(b.f64("drop", run * 0.28)?, 0., run * 2., &b, "drop", "metres, no more than twice run;")?, seed: seed(&b)? as u64 };
        Ok(kit(Kind::Water(Box::new(Water::Terraces(t))), &["Stone", "Water", "Falls"]))
    }

    /// A tree standing at the origin, of "Bark" and "Leaves": oak, birch, maple, poplar, willow, pine, spruce, palm, dead or bush.
    /// Or umbrella, cloud (flat pads of needles) and giant (bare forks, hundreds of metres high).
    /// `leaves`: how many, times its own. `lean`: (x, y) metres at its top. The rest goes over what its kind has:
    /// `crown` round umbrella cone layers column weeping spread, `leaf` oval maple narrow needles none, `clear` how much of its height
    /// is bare trunk, `twist` turns its trunk winds, `roots` how far they run over the ground, a share of its height, `gnarl` and `thick` times its own.
    /// `tris`: how many triangles it has at most.
    fn tree<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, heap: Heap<'v>) -> anyhow::Result<KitValue> {
        let b = bind("world.tree", &["kind", "height", "width", "seed", "leaves", "lean", "crown", "leaf", "clear", "twist", "roots", "gnarl", "thick", "heart", "tris"], 0, &args.items, &kwargs)?;
        let kind = one_of(&b, "kind", "oak", &tree::KINDS)?;
        let (h, w) = match kind.as_str() { "oak" => (11., 1.08), "birch" => (13., 0.46), "maple" => (12., 0.82), "poplar" => (18., 0.22), "willow" => (9.5, 1.05), "pine" => (17., 0.42), "spruce" => (18., 0.36), "palm" => (9., 0.62), "dead" => (8., 0.75), "umbrella" => (14., 1.35), "cloud" => (9., 0.95), "giant" => (300., 1.5), _ => (1.4, 1.25) };
        let high = above(&b, "height", h)?;
        let wide = above(&b, "width", high * w)?;
        if !(0.1..=1000.).contains(&high) || wide > high * 4. { anyhow::bail!("{} is metres, 0.1 to 1000, and `width` no more than four times it; got {high} and {wide}", b.what("height")) }
        let leaves = b.f64("leaves", 1.)?;
        if !(0. ..=6.).contains(&leaves) { anyhow::bail!("{} is times its own, 0 to 6, not {leaves}", b.what("leaves")) }
        let lean = b.get("lean").map_or(Ok([0.; 2]), |v| vecn::<2>(v, heap, &b.what("lean")))?;
        if lean.iter().any(|x| !x.is_finite() || x.abs() > high * 2.) { anyhow::bail!("{} is (x, y) metres at its top, no more than twice its height", b.what("lean")) }
        let firm = ["spruce", "palm"].contains(&kind.as_str());
        if let Some(n) = ["crown", "leaf", "clear", "twist", "roots", "gnarl", "thick", "heart"].into_iter().find(|n| firm && b.get(n).is_some()) { anyhow::bail!("{}: a {kind} grows one way only; an oak, a pine or an umbrella takes it", b.what(n)) }
        let maybe = |n: &str, from: f64, to: f64| -> anyhow::Result<Option<f64>> { b.get(n).map(|_| b.f64(n, 0.).and_then(|v| if (from..=to).contains(&v) { Ok(v) } else { anyhow::bail!("{} is {from} to {to}, not {v}", b.what(n)) })).transpose() };
        let own = tree::Own {
            crown: b.get("crown").map(|_| one_of(&b, "crown", "round", &tree::CROWNS)).transpose()?, leaf: b.get("leaf").map(|_| one_of(&b, "leaf", "oval", &tree::LEAVES)).transpose()?,
            clear: maybe("clear", 0., 0.9)?, twist: maybe("twist", 0., 6.)?, roots: maybe("roots", 0., 1.5)?, gnarl: maybe("gnarl", 0., 4.)?, thick: maybe("thick", 0.2, 6.)?, heart: maybe("heart", 0., 1.)?.filter(|h| *h > 0.),
        };
        let bare = leaves == 0. || own.leaf.as_ref().map_or(["dead", "giant"].contains(&kind.as_str()), |l| l == "none");
        let tris = b.get("tris").map(|_| whole(&b, "tris", tree::MODEST, 3000, 3_000_000)).transpose()?;
        let t = Kind::Tree(tree::Tree { kind, high, wide, seed: seed(&b)? as u64, leaves, lean, own, tris });
        let split = matches!(&t, Kind::Tree(t) if t.own.heart.is_some());
        let mut all: Vec<(String, Shape)> = vec![("Bark".into(), shape(t.clone(), 0))];
        if !bare { all.push(("Leaves".into(), shape(t.clone(), 1))) }
        if split { all.push(("Heart".into(), shape(t, 2))) }
        Ok(KitValue { parts: all, plumb: None })
    }

    /// A tuft of grass or reeds, a fern, roots, a stump, a troop of mushrooms or a cluster of crystals, standing at the origin.
    /// A bed of flowers, a cushion of moss; vines and rootfall come over an edge along x and hang down its face, which looks to -y.
    /// `n`: how many blades, fronds, roots, caps or crystals.
    fn plant<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>) -> anyhow::Result<KitValue> {
        let b = bind("world.plant", &["kind", "height", "width", "n", "seed"], 0, &args.items, &kwargs)?;
        const K: [&str; 15] = ["grass", "meadow", "reed", "fern", "roots", "stump", "mushroom", "crystal", "flowers", "moss", "litter", "log", "snag", "vines", "rootfall"];
        let kind = one_of(&b, "kind", "grass", &K)?;
        let (h, w, n, names): (f64, f64, u32, &[&'static str]) = match kind.as_str() {
            "grass" => (0.35, 1.0, 90, &["Grass"]),
            "meadow" => (0.6, 2.2, 420, &["Grass", "Straw"]),
            "reed" => (1.5, 0.35, 60, &["Grass"]),
            "fern" => (0.6, 2.2, 13, &["Leaves"]),
            "roots" => (0.6, 7., 7, &["Bark"]),
            "stump" => (0.6, 4., 6, &["Bark"]),
            "mushroom" => (0.12, 1.6, 5, &["MushroomCap", "MushroomStem"]),
            k if bed::KINDS.contains(&k) => bed::usual(k),
            _ => (0.5, 1.1, 14, &["Crystal"]),
        };
        let high = above(&b, "height", h)?;
        let wide = above(&b, "width", high * w)?;
        if !(0.005..=50.).contains(&high) || wide > high * 60. { anyhow::bail!("{} is metres, 0.005 to 50; got {high}, {wide} wide", b.what("height")) }
        let n = b.uint("n", n, 1)?.min(if matches!(kind.as_str(), "grass" | "meadow" | "reed" | "flowers" | "moss") { 5000 } else { 80 });
        Ok(kit(Kind::Plant(plant::Plant { kind, high, wide, n, seed: seed(&b)? as u64, on: None, at: None }), names))
    }

    /// Ivy that climbs the solid `on` from `at`, `height` metres of it: "Bark" and "Leaves". No `at`: up its front (to -y), by one side.
    fn ivy<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, heap: Heap<'v>) -> anyhow::Result<KitValue> {
        let b = bind("world.ivy", &["on", "height", "width", "n", "seed", "at"], 1, &args.items, &kwargs)?;
        let on = crate::star_solid::shape_of(b.get("on").unwrap_or(Value::new_none()), &b.what("on"))?;
        let high = above(&b, "height", 2.)?;
        if !(0.02..=60.).contains(&high) { anyhow::bail!("{} is metres, 0.02 to 60, not {high}", b.what("height")) }
        let wide = above(&b, "width", high)?;
        let at = b.get("at").map(|v| vecn::<3>(v, heap, &b.what("at"))).transpose()?;
        let p = plant::Plant { kind: "ivy".into(), high, wide, n: b.uint("n", 9, 1)?.min(40), seed: seed(&b)? as u64, on: Some(on), at };
        Ok(kit(Kind::Plant(p), &["Bark", "Leaves"]))
    }

    /// A great door of carved stone about x = 0, its face on y = 0 looking to -y: steps with shafts and leaves going in,
    /// a round window over two doors ("Light" is what shines behind it), a gable with crockets, a pier and a pinnacle on each side.
    /// `open=True`: the light is behind its doors too. `height` is all of it. `orders`: how many steps. `point`: 1 pointed, .5 round. `wall`: metres of wall beside it.
    fn portal<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>) -> anyhow::Result<KitValue> {
        let b = bind("world.portal", &["height", "width", "depth", "orders", "petals", "ring", "gable", "piers", "wall", "open", "point", "seed"], 0, &args.items, &kwargs)?;
        let high = above(&b, "height", 12.)?;
        let wide = above(&b, "width", high * 0.62)?;
        carved(&b, "portal", [wide, above(&b, "depth", wide * 0.22)?, high], [whole(&b, "orders", 5, 1, 12)?, 2], [0.25, 4.])
    }

    /// A pointed window with its tracery, about x = 0, through a wall `depth` thick: `lights` 1 to 16 under rings of lobes, leaded "Glass".
    /// `wall`: metres of wall round it. ring=True with lights=1: a rose fills it.
    fn window<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>) -> anyhow::Result<KitValue> {
        let b = bind("world.window", &["height", "width", "lights", "depth", "orders", "petals", "ring", "wall", "point", "seed"], 0, &args.items, &kwargs)?;
        let high = above(&b, "height", 5.)?;
        let wide = above(&b, "width", high * 0.45)?;
        let lights = whole(&b, "lights", if wide < 1.4 { 2 } else { 4 }, 1, 16)?;
        carved(&b, "window", [wide, above(&b, "depth", wide * 0.22)?, high], [whole(&b, "orders", 2, 1, 6)?, lights], [0.7, 8.])
    }

    /// A small open temple about the origin, its front to -y: three steps, arches on clustered piers round three sides, `columns` bays across
    /// its front, a back wall whose door is all tracery (`lights`), a pinnacle on each corner. roof=True: gables with roses and a "Slate" roof.
    fn temple<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>) -> anyhow::Result<KitValue> {
        let b = bind("world.temple", &["height", "width", "length", "columns", "lights", "roof", "piers", "point", "seed"], 0, &args.items, &kwargs)?;
        let roof = b.bool("roof", false)?;
        let high = above(&b, "height", 8.)?;
        let wide = above(&b, "width", high * if roof { 0.75 } else { 1.05 })?;
        let long = above(&b, "length", wide * 1.3)?;
        let bays = whole(&b, "columns", 3, 1, 24)?;
        let mut k = carved(&b, "temple", [wide, long, high], [bays, whole(&b, "lights", 4, 1, 16)?], [0.15, 6.])?;
        if !roof { k.parts.truncate(2) }
        Ok(k)
    }

    /// A tower about the origin, to the tip of its roof `height` high. `sides` 4, 8 or up to 24; storeys of windows, a gallery on corbels, and its end:
    /// spire, crown (a spire among pinnacles), battlements or flat. `root`: metres its foot goes on under the ground. `lit`: the share of windows with "Light".
    fn tower<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>) -> anyhow::Result<KitValue> {
        let b = bind("world.tower", &["height", "width", "sides", "roof", "storeys", "root", "lit", "point", "seed"], 0, &args.items, &kwargs)?;
        let high = above(&b, "height", 30.)?;
        let wide = above(&b, "width", high * 0.22)?;
        if !(1. ..=40.).contains(&(high / wide)) || high > 1500. { anyhow::bail!("{}: {high} high and {wide} wide; 1 to 40 times as high as wide, 1500 metres at most", b.what("height")) }
        built(&b, "tower", [wide, wide, high], whole(&b, "sides", 8, 4, 24)?, whole(&b, "storeys", 0, 0, 40)?, high * 0.03, 1., None)
    }

    /// A whole castle about the origin, `height` to its highest tip: a great tower, halls under steep roofs, rings of slender towers, walls with battlements,
    /// its gate to -y. `on=` the rock it is built on: its towers and buttresses go down the flanks of that (put both at one place, same=).
    fn castle<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>) -> anyhow::Result<KitValue> {
        let b = bind("world.castle", &["height", "width", "length", "towers", "roof", "on", "root", "lit", "point", "seed"], 0, &args.items, &kwargs)?;
        let high = above(&b, "height", 110.)?;
        let rock = b.get("on").is_some() && b.get("width").is_none();
        let wide = if rock { 0. } else { above(&b, "width", high)? };
        let long = if rock && b.get("length").is_none() { 0. } else { above(&b, "length", if rock { high } else { wide * 0.85 })? };
        if !rock && !(0.4..=6.).contains(&(high / wide.min(long))) || !(8. ..=1500.).contains(&high) { anyhow::bail!("{}: {high} high on {wide} by {long}; 8 to 1500 metres, and 0.4 to 6 times as high as its narrower side", b.what("height")) }
        let on = b.get("on").map(|v| crate::star_solid::shape_of(v, &b.what("on"))).transpose()?;
        built(&b, "castle", [wide, long, high], whole(&b, "towers", 28, 8, 90)?, 0, high * 0.03, 1., on)
    }

    /// Arches that carry a way along x, its middle over the origin, `height` to its edge: `tiers` rows over each other, round (point=.5) or pointed.
    /// Broken: world.ruin(world.aqueduct(120, 40), gone=.4).
    fn aqueduct<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>) -> anyhow::Result<KitValue> {
        let b = bind("world.aqueduct", &["length", "height", "width", "arches", "tiers", "point", "root", "seed"], 0, &args.items, &kwargs)?;
        let long = above(&b, "length", 120.)?;
        let high = above(&b, "height", long * 0.25)?;
        let tiers = whole(&b, "tiers", if high > 24. { 2 } else { 1 }, 1, 4)?;
        let row = 0.62f64.powi(0) / (0..tiers as i32).map(|k| 0.62f64.powi(k)).sum::<f64>() * high;
        let arches = whole(&b, "arches", (long / (row * 0.62)).round().clamp(1., 200.) as u32, 1, 200)?;
        let bay = long / arches as f64;
        if long > 5000. { anyhow::bail!("{} is up to 5000 metres, not {long}", b.what("length")) }
        if row < bay * 0.42 { anyhow::bail!("{}: arches {bay:.1} metres wide do not fit under {row:.1} metres; more arches=, fewer tiers= or a larger height=", b.what("arches")) }
        built(&b, "aqueduct", [long, above(&b, "width", (bay * 0.34).max(1.2))?, high], arches, tiers, high * 0.08, 0.5, None)
    }

    /// Paving about the origin, its top on z = 0: rings (a round floor in a square), squares or flags; "Inlay" lines are let into its "Stone",
    /// `drains` with a carved grate; "Mortar" lies under it. `slab`: how long a stone is. `age` 0 to 1: how uneven, how many are gone.
    fn paving<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>) -> anyhow::Result<KitValue> {
        let b = bind("world.paving", &["length", "width", "kind", "drains", "slab", "line", "thick", "age", "seed"], 0, &args.items, &kwargs)?;
        let x = above(&b, "length", 10.)?;
        let y = above(&b, "width", x)?;
        let slab = above(&b, "slab", 1.1)?;
        let line = above(&b, "line", slab * 0.075)?;
        let thick = above(&b, "thick", slab * 0.14)?;
        if x.max(y) > 1000. || x * y / (slab * slab) > 60_000. { anyhow::bail!("{}: {x} by {y} metres of slabs {slab} long is {:.0} stones; at most 60000: make them larger, or lay a piece and put it often", b.what("length"), x * y / (slab * slab)) }
        if x.min(y) < slab * 1.5 || line > slab * 0.4 { anyhow::bail!("{}: a floor {x} by {y} has no room for slabs of {slab} with lines of {line}", b.what("slab")) }
        Ok(kit(Kind::Paving(paving::Paving { kind: one_of(&b, "kind", "rings", &paving::KINDS)?, size: [x, y, thick], slab, line, drains: whole(&b, "drains", 1, 0, 64)?, age: share(&b, "age", 0.35)?, seed: seed(&b)? as u64 }), &paving::MATS))
    }

    /// Several materials in one: {"Stone": solid, "Wood": solid}, or a list of kits, each where kit.move() put it.
    fn kit<'v>(of: Value<'v>, heap: Heap<'v>) -> anyhow::Result<KitValue> {
        any(of, "world.kit()", heap)
    }

    /// What time did to any solid or kit: its top broken off in steps of whole stones (`gone`, a share of it), `bites` out of its sides,
    /// leaning (`tilt`: degrees about x and y, or one number), `sunk` metres in the ground, with fallen pieces and `rubble` (1: a usual lot) about it.
    /// `stone`: how high one of its stones is. All it is made of breaks along the same line; give what stands on it a cover with moss.
    fn ruin<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, heap: Heap<'v>) -> anyhow::Result<KitValue> {
        let b = bind("world.ruin", &["of", "gone", "seed", "bites", "tilt", "sunk", "rubble", "stone"], 1, &args.items, &kwargs)?;
        let k = any(b.get("of").unwrap_or(Value::new_none()), &b.what("of"), heap)?;
        let gone = share(&b, "gone", 0.35)?;
        let tilt = match b.get("tilt") { None => [0.; 2], Some(v) => match num(v, "") { Ok(x) => [x, x * 0.4], Err(_) => vecn::<2>(v, heap, &b.what("tilt"))? } };
        if tilt.iter().any(|x| !(-90. ..=90.).contains(x)) { anyhow::bail!("{} is degrees about x and y, -90 to 90, not {tilt:?}", b.what("tilt")) }
        let stone = above(&b, "stone", 0.42)?;
        let (sunk, rubble) = (b.f64("sunk", 0.)?, b.f64("rubble", 1.)?);
        if !(0. ..=20.).contains(&rubble) { anyhow::bail!("{} is 0 for none, 1 for a usual lot, at most 20; not {rubble}", b.what("rubble")) }
        if !(0. ..=1000.).contains(&sunk) { anyhow::bail!("{} is metres of it in the ground, not {sunk}", b.what("sunk")) }
        let heap = k.parts.iter().position(|p| p.0 == "Carved").or_else(|| k.parts.iter().position(|p| p.0 == "Stone")).unwrap_or(0) as u8;
        let brittle = k.parts.iter().map(|p| p.0.to_lowercase().contains("glass")).collect();
        let what = Kind::Ruin(ruin::Ruin { of: k.parts.iter().map(|p| p.1.clone()).collect(), brittle, heap, seed: seed(&b)? as u64, gone, bites: whole(&b, "bites", (gone * 6.).round() as u32, 0, 60)?, tilt, sunk, rubble, stone });
        Ok(KitValue { parts: k.parts.iter().enumerate().map(|(i, p)| (p.0.clone(), shape(what.clone(), i as u8))).collect(), plumb: None })
    }

    /// A pier of many shafts with its base and capital, or a pinnacle: a square shaft with a crocketed spire.
    fn pier<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>) -> anyhow::Result<KitValue> {
        let b = bind("world.pier", &["kind", "height", "width", "seed"], 0, &args.items, &kwargs)?;
        let kind = one_of(&b, "kind", "pier", &["pier", "pinnacle"])?;
        let high = above(&b, "height", 5.)?;
        let wide = above(&b, "width", high * if kind == "pier" { 0.20 } else { 0.24 })?;
        carved(&b, &kind, [wide, wide, high], [1, 1], [0.8, 60.])
    }

    /// A straight wall from x = 0, `length` long and `height` high, its middle on y = 0: ashlar, rubble, brick, timber, planks or plaster.
    /// `door` / `window`: True, or (x of its middle, width, height), a window's sill height a fourth, or a list of them. `arch`: round over them.
    /// `gable`: how high its middle stands over its corners, under a roof.
    fn wall<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, heap: Heap<'v>) -> anyhow::Result<KitValue> {
        let b = bind("world.wall", &["kind", "length", "height", "thick", "door", "window", "arch", "gable", "age", "seed"], 0, &args.items, &kwargs)?;
        let kind = one_of(&b, "kind", "ashlar", &pieces::WALLS)?;
        let (l, h) = (above(&b, "length", 4.)?, above(&b, "height", 3.)?);
        let thick = above(&b, "thick", match kind.as_str() { "timber" => 0.18, "planks" => 0.07, "brick" => 0.24, "plaster" => 0.25, _ => 0.45 })?;
        let round = b.bool("arch", false)?;
        let mut open = Vec::new();
        for (name, usual) in [("door", [l / 2., (l * 0.5).min(1.1), (h * 0.8).min(2.1), 0.]), ("window", [l / 2., (l * 0.4).min(0.9), (h * 0.45).min(1.2), (h * 0.34).min(1.)])] {
            let Some(v) = b.get(name) else { continue };
            if let Some(yes) = v.unpack_bool() { if yes { open.push(usual) } continue }
            let all = list(v, heap, &b.what(name))?;
            let many = all.first().is_some_and(|f| num(*f, "").is_err());
            for o in if many { all } else { vec![v] } {
                let o: Vec<f64> = list(o, heap, &b.what(name))?.into_iter().map(|x| num(x, &b.what(name))).collect::<anyhow::Result<_>>()?;
                if o.is_empty() || o.len() > 4 || o.iter().any(|x| !x.is_finite()) { anyhow::bail!("{} is True, or (x of its middle, width, height{}), or a list of them", b.what(name), if name == "window" { ", sill height" } else { "" }) }
                open.push(std::array::from_fn(|i| o.get(i).copied().unwrap_or(usual[i])));
            }
        }
        for [x, w, oh, z] in &open {
            if *w < 0.05 || *oh < 0.05 || *z < 0. || x - w / 2. < 0.05 || x + w / 2. > l - 0.05 || z + oh > h - 0.05 { anyhow::bail!("world.wall(): an opening {w} wide and {oh} high at x = {x}, {z} up, does not fit in a wall {l} by {h}") }
        }
        let gable = b.f64("gable", 0.)?;
        if !(0. ..=100.).contains(&gable) { anyhow::bail!("{} is how high its gable stands over its corners, not {gable}", b.what("gable")) }
        building("wall", kind, [l, thick, h + gable], open, round, true, 0, &b)
    }

    /// An arch that stands by itself from x = 0: `width` over all, `height` to its top.
    fn arch<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>) -> anyhow::Result<KitValue> {
        let b = bind("world.arch", &["width", "height", "thick", "age", "seed"], 0, &args.items, &kwargs)?;
        let w = above(&b, "width", 3.)?;
        building("arch", "stone".into(), [w, above(&b, "thick", w * 0.22)?, above(&b, "height", w * 1.2)?], Vec::new(), true, true, 0, &b)
    }

    /// A column about z: doric, tuscan, square or twisted. `width`: of its foot. `flutes`: how many hollows run up it.
    fn column<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>) -> anyhow::Result<KitValue> {
        let b = bind("world.column", &["kind", "height", "width", "flutes", "age", "seed"], 0, &args.items, &kwargs)?;
        let kind = one_of(&b, "kind", "doric", &pieces::COLUMNS)?;
        let h = above(&b, "height", 4.)?;
        let w = above(&b, "width", h * if kind == "square" { 0.16 } else { 0.21 })?;
        building("column", kind, [w, w, h], Vec::new(), false, true, b.uint("flutes", 0, 0)?.min(64), &b)
    }

    /// Stairs up along +y, from x = 0, `width` wide: stone, wood, or spiral about z. `steps`: how many; left out, 17.5 cm each.
    fn stairs<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>) -> anyhow::Result<KitValue> {
        let b = bind("world.stairs", &["kind", "height", "width", "run", "steps", "age", "seed"], 0, &args.items, &kwargs)?;
        let kind = one_of(&b, "kind", "stone", &pieces::STAIRS)?;
        let h = above(&b, "height", 1.4)?;
        let w = above(&b, "width", if kind == "spiral" { 2.2 } else { 1.6 })?;
        let run = if kind == "spiral" { w } else { above(&b, "run", h * 1.6)? };
        building("stairs", kind, [w, run, h], Vec::new(), false, true, b.uint("steps", 0, 0)?.min(400), &b)
    }

    /// A town house, its front to -y, its foot at z = 0: walls floor by floor, each standing out over the last (`jetty`), sashes with small
    /// panes, shutters, a door, a roof (`ridge` high) with its gable or its eaves to the street, a chimney. `lit`: how many of its windows
    /// are; `shop`: a wide window and a sign.
    fn house<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>) -> anyhow::Result<KitValue> {
        use crate::world::house::{self, House};
        let b = bind("world.house", &["kind", "width", "depth", "storeys", "height", "roof", "front", "ridge", "jetty", "lit", "shop", "age", "seed"], 0, &args.items, &kwargs)?;
        let kind = one_of(&b, "kind", "timber", &house::KINDS)?;
        let front = one_of(&b, "front", "gable", &house::FRONTS)?;
        let (wide, deep, high) = (within(b.f64("width", 5.6)?, 2.8, 40., &b, "width", "metres,")?, within(b.f64("depth", 8.)?, 2.8, 40., &b, "depth", "metres,")?, within(b.f64("height", 2.7)?, 2.2, 6., &b, "height", "metres from floor to floor,")?);
        let storeys = whole(&b, "storeys", 3, 1, 8)?;
        let span = if front == "gable" { wide } else { deep };
        let h = House {
            jetty: within(b.f64("jetty", if kind == "timber" { 0.42 } else { 0. })?, 0., 1.5, &b, "jetty", "metres,")?,
            ridge: within(b.f64("ridge", (span * 0.72).min(7.))?, 0.3, 30., &b, "ridge", "metres,")?,
            roof: one_of(&b, "roof", if kind == "brick" || kind == "plaster" { "clay" } else { "slate" }, &pieces::ROOFS)?,
            lit: share(&b, "lit", 0.)?, shop: b.bool("shop", false)?, age: share(&b, "age", 0.2)?, seed: seed(&b)? as u64,
            size: [wide, deep, high], storeys, kind, front,
        };
        let h = House { age: if h.age <= 0.3 { h.age.min(0.29) } else { h.age }, ..h };
        if h.age > 0.3 { anyhow::bail!("{} is up to .3: a house that somebody lives in; world.ruin(world.house(..)) is what is left of one", b.what("age")) }
        let mut all: Vec<(String, Vec<Shape>)> = Vec::new();
        let mut put = |n: &str, s: Shape| match all.iter_mut().find(|x| x.0 == n) { Some(x) => x.1.push(s), None => all.push((n.into(), vec![s])) };
        for (k, names, xf) in h.pieces() {
            for (i, n) in names.iter().enumerate() { put(n, Shape::Solid(Box::new(crate::recipe::Solid::Moved { of: shape(Kind::Kit(k.clone()), i as u8), xf }))) }
        }
        for (i, n) in house::MATS.iter().enumerate() {
            let made = h.lit > 0. || !matches!(*n, "Lamp" | "Room" | "Curtain");
            if made && (h.storeys > 0) { put(n, shape(Kind::House(h.clone()), i as u8)) }
        }
        Ok(KitValue { parts: all.into_iter().map(|(n, mut s)| { let one = if s.len() == 1 { s.remove(0) } else { let at = (0..s.len() as u32).map(|i| (i, Xf::IDENTITY)).collect(); made(Op::Copies { of: s, at }) }; (n, one) }).collect(), plumb: None })
    }

    /// Barrels, crates, sacks, jars and buckets as somebody put them down against a wall: the wall is y = 0, and they stand
    /// before it, to -y, `width` metres of them about x = 0 and none higher than `height`. Every seed another heap.
    fn goods<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>) -> anyhow::Result<KitValue> {
        let b = bind("world.goods", &["width", "depth", "height", "seed"], 0, &args.items, &kwargs)?;
        let size = [within(b.f64("width", 2.4)?, 0.6, 30., &b, "width", "metres,")?, within(b.f64("depth", 1.3)?, 0.5, 6., &b, "depth", "metres,")?, within(b.f64("height", 1.6)?, 0.5, 4., &b, "height", "metres,")?];
        let mut all: Vec<(String, Vec<Shape>)> = Vec::new();
        for (p, xf) in crate::world::yard::goods(size, seed(&b)? as u64) {
            for (i, n) in prop::mats(&p.what).iter().enumerate() {
                let s = Shape::Solid(Box::new(crate::recipe::Solid::Moved { of: shape(Kind::Prop(p.clone()), i as u8), xf }));
                match all.iter_mut().find(|x| x.0 == *n) { Some(x) => x.1.push(s), None => all.push(((*n).into(), vec![s])) }
            }
        }
        Ok(KitValue { parts: all.into_iter().map(|(n, mut s)| { let one = if s.len() == 1 { s.remove(0) } else { let at = (0..s.len() as u32).map(|i| (i, Xf::IDENTITY)).collect(); made(Op::Copies { of: s, at }) }; (n, one) }).collect(), plumb: None })
    }

    /// A sign over a street, its middle the origin: the word in glass tubes on clips, on both faces of a box of sheet metal, the bar it hangs from over it.
    /// Give its light a colour: mats={"Neon": "Red"} and material("Red", glow="#ff2a3c", power=16), as for a painted letter; red where nothing is said.
    fn sign<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>) -> anyhow::Result<KitValue> {
        let b = bind("world.sign", &["word", "width", "height", "depth", "seed"], 1, &args.items, &kwargs)?;
        let word = b.string("word", "BAR")?.to_uppercase();
        if word.chars().count() > 16 || !crate::world::sign::writes(&word) { anyhow::bail!("{} is 1 to 16 letters A to Z, numbers, - . or !, not {word:?}", b.what("word")) }
        let high = within(b.f64("height", 0.62)?, 0.2, 4., &b, "height", "metres,")?;
        let wide = within(b.f64("width", high * (0.42 * word.chars().count() as f64 + 0.55))?, 0.2, 16., &b, "width", "metres,")?;
        let s = prop::Prop { what: "sign".into(), kind: word, size: [wide, within(b.f64("depth", 0.12)?, 0.04, 1., &b, "depth", "metres,")?, high], seed: seed(&b)? as u64, age: 0.2 };
        let names = prop::mats(&s.what);
        Ok(kit(Kind::Prop(s), names))
    }

    /// A roof with two sides from x = 0, its ridge along x over y = 0, `span` from wall to wall, its eaves past them: slate, shingle or clay.
    fn roof<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>) -> anyhow::Result<KitValue> {
        let b = bind("world.roof", &["kind", "length", "span", "height", "age", "seed"], 0, &args.items, &kwargs)?;
        let kind = one_of(&b, "kind", "slate", &pieces::ROOFS)?;
        let span = above(&b, "span", 4.)?;
        building("roof", kind.clone(), [above(&b, "length", 4.)?, span, above(&b, "height", span * if kind == "clay" { 0.28 } else { 0.46 })?], Vec::new(), false, true, 0, &b)
    }

    /// A floor from the origin along +x and +y, `thick` high: flagstone, cobble or planks.
    fn floor<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>) -> anyhow::Result<KitValue> {
        let b = bind("world.floor", &["kind", "length", "width", "thick", "age", "seed"], 0, &args.items, &kwargs)?;
        let kind = one_of(&b, "kind", "flagstone", &pieces::FLOORS)?;
        let l = above(&b, "length", 4.)?;
        let t = above(&b, "thick", if kind == "planks" { 0.03 } else { 0.08 })?;
        building("floor", kind, [l, above(&b, "width", l)?, t], Vec::new(), false, true, 0, &b)
    }

    /// A fence from x = 0: picket, rail or iron. `end`: False leaves off its last post, for the next piece's first.
    fn fence<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>) -> anyhow::Result<KitValue> {
        let b = bind("world.fence", &["kind", "length", "height", "thick", "rails", "end", "age", "seed"], 0, &args.items, &kwargs)?;
        let kind = one_of(&b, "kind", "picket", &pieces::FENCES)?;
        let h = above(&b, "height", match kind.as_str() { "iron" => 1.6, "rail" => 1.2, _ => 1.05 })?;
        let t = above(&b, "thick", match kind.as_str() { "iron" => 0.05, "rail" => 0.17, _ => 0.11 })?;
        building("fence", kind, [above(&b, "length", 4.)?, t, h], Vec::new(), false, b.bool("end", true)?, b.uint("rails", 0, 0)?.min(8), &b)
    }

    /// A thing that stands at the origin: barrel, crate, chest, bucket, book, bottle, pot, ladder, sack, cart or tent; every seed another of its family.
    /// `style`: a bottle's wine, potion, flask or jug; a pot's jar, amphora, bowl, vase or urn. `size`: its longest side, or (x, y, z).
    fn prop<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, heap: Heap<'v>) -> anyhow::Result<KitValue> {
        let b = bind("world.prop", &["kind", "size", "style", "age", "seed"], 1, &args.items, &kwargs)?;
        let what = one_of(&b, "kind", "crate", &prop::ALL)?;
        let kind = match what.as_str() { "bottle" => one_of(&b, "style", "wine", &prop::BOTTLES)?, "pot" => one_of(&b, "style", "jar", &prop::POTS)?, _ if b.get("style").is_some() => anyhow::bail!("{} is for a bottle or a pot; a {what} has none", b.what("style")), _ => String::new() };
        let seed = seed(&b)? as u64;
        // Its family: as large as such things are, and each a little otherwise.
        let mut d = crate::model::Dice::new(seed, 0xFA);
        let v = |d: &mut crate::model::Dice, x: f64| d.about(x, 0.08);
        let usual = match (what.as_str(), kind.as_str()) {
            ("barrel", _) => { let r = v(&mut d, 0.60); [r, r, v(&mut d, 0.88)] }
            ("crate", _) => [v(&mut d, 0.75), v(&mut d, 0.6), v(&mut d, 0.55)],
            ("chest", _) => [v(&mut d, 0.85), v(&mut d, 0.5), v(&mut d, 0.55)],
            ("bucket", _) => { let r = v(&mut d, 0.30); [r, r, v(&mut d, 0.34)] }
            ("book", _) => [v(&mut d, 0.16), v(&mut d, 0.235), d.from(0.022, 0.055)],
            ("sack", _) => [v(&mut d, 0.46), v(&mut d, 0.40), v(&mut d, 0.64)],
            ("cart", _) => [v(&mut d, 1.30), v(&mut d, 2.5), v(&mut d, 1.15)],
            ("tent", _) => [v(&mut d, 2.3), v(&mut d, 2.5), v(&mut d, 1.65)],
            ("lamp", _) => [0.46, 0.46, v(&mut d, 3.9)],
            ("ladder", _) => [v(&mut d, 0.45), 0.06, v(&mut d, 2.6)],
            (_, "wine") => { let r = v(&mut d, 0.076); [r, r, v(&mut d, 0.30)] }
            (_, "potion" | "flask") => { let r = v(&mut d, 0.10); [r, r, v(&mut d, 0.17)] }
            (_, "jug") => { let r = v(&mut d, 0.17); [r, r, v(&mut d, 0.26)] }
            (_, "amphora") => { let r = v(&mut d, 0.34); [r, r, v(&mut d, 0.75)] }
            (_, "bowl") => { let r = v(&mut d, 0.26); [r, r, v(&mut d, 0.11)] }
            (_, "vase" | "urn") => { let r = v(&mut d, 0.24); [r, r, v(&mut d, 0.42)] }
            _ => { let r = v(&mut d, 0.30); [r, r, v(&mut d, 0.34)] }
        };
        let s = prop::Prop { size: size(&b, usual, heap)?, seed, age: share(&b, "age", 0.2)?, what, kind };
        let names = prop::mats(&s.what);
        Ok(kit(Kind::Prop(s), names))
    }
}
