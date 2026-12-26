//! `forge.*` in a recipe (`crate::forge`): swords, what they hang in, and the fittings that hold things together.

use crate::forge::works::{self, Works};
use crate::forge::blade::{self, Scabbard, Sword};
use crate::forge::carry::{self, Carry};
use crate::forge::fasten::{self, Fasten};
use crate::forge::fit::{self, Fitting};
use crate::forge::gauge::{self, Gauge, Scale};
use crate::forge::lamp::{self, Chimney};
use crate::forge::lash::{self, Lash};
use crate::forge::tie::{self, Line, Tie};
use crate::forge::wood::{self, Wood};
use crate::forge::{Forged, Thing};
use crate::model::{solid as made, Op};
use crate::star_solid::SolidValue;
use crate::star_world::KitValue;
use crate::starlib::*;
use starlark::environment::GlobalsBuilder;
use starlark::eval::Evaluator;
use starlark::starlark_module;
use starlark::values::tuple::UnpackTuple;
use starlark::values::{Heap, Value, ValueLike};
use starlark_map::small_map::SmallMap;

type Args<'v> = UnpackTuple<Value<'v>>;
type Kw<'v> = SmallMap<String, Value<'v>>;

pub(crate) fn kit(what: Thing) -> KitValue {
    let plumb = what.hangs();
    KitValue { parts: what.mats().into_iter().map(|(i, n)| (n.to_string(), made(Op::Forged(Forged { what: what.clone(), part: i })))).collect(), plumb }
}

/// What something is fastened to: a solid, a kit, or an asset as far as it is made.
fn stuff(v: Value, what: &str, eval: &Evaluator) -> anyhow::Result<crate::recipe::Shape> {
    let as_one = |of: Vec<crate::recipe::Shape>, xf: Vec<relay_mesh::math::Xf>| made(Op::Copies { at: xf.into_iter().enumerate().map(|(i, x)| (i as u32, x)).collect(), of });
    if let Some(k) = v.downcast_ref::<KitValue>() { return Ok(as_one(k.parts.iter().map(|p| p.1.clone()).collect(), vec![relay_mesh::math::Xf::IDENTITY; k.parts.len()])) }
    if let Some(a) = v.downcast_ref::<AssetHandle>() {
        let r = store(eval)?.recipe.borrow();
        let own = r.assets.iter().find(|x| x.name == a.name).map(|x| &x.parts).filter(|p| !p.is_empty()).ok_or_else(|| anyhow::anyhow!("{what}: there is nothing in {} yet: add what holds it first", a.name))?;
        return Ok(as_one(own.iter().map(|p| p.shape.clone()).collect(), own.iter().map(|p| p.xf).collect()));
    }
    crate::star_solid::shape_of(v, what)
}

fn tied(what: Line, on: crate::recipe::Shape) -> KitValue {
    KitValue { parts: what.mats().iter().enumerate().map(|(i, n)| (n.to_string(), made(Op::Tied(Tie { what: what.clone(), on: on.clone(), part: i as u8 })))).collect(), plumb: None }
}

pub(crate) fn one_of(b: &Bound, name: &str, usual: &str, all: &[&str]) -> anyhow::Result<String> {
    let v = b.string(name, usual)?;
    if all.contains(&v.as_str()) { return Ok(v) }
    anyhow::bail!("{} is one of {}, not {v:?}{}", b.what(name), all.join(", "), nearest(&v, all).map(|n| format!("; did you mean {n:?}?")).unwrap_or_default())
}

pub(crate) fn within(b: &Bound, name: &str, usual: f64, lo: f64, hi: f64) -> anyhow::Result<f64> {
    let v = b.f64(name, usual)?;
    if (lo..=hi).contains(&v) { Ok(v) } else { anyhow::bail!("{} is from {lo} to {hi}, not {v}", b.what(name)) }
}

/// The sword a kit was made as.
fn sword_of(v: Value) -> Option<Sword> {
    let k = v.downcast_ref::<KitValue>()?;
    k.parts.iter().find_map(|p| match crate::forge::of(&p.1)? { Thing::Sword(s) => Some((**s).clone()), _ => None })
}

/// A scale: `scale=(from, to, every)`, `minor` strokes between two numbers, where it `reads`, `sweep` degrees.
fn scale<'v>(b: &Bound<'v>, usual: Option<[f64; 3]>, heap: Heap<'v>) -> anyhow::Result<Option<Scale>> {
    let said = match b.get("scale") { Some(v) if v.is_none() => None, Some(v) => Some(vecn::<3>(v, heap, &b.what("scale"))?), None => usual };
    let Some([from, to, every]) = said else { return Ok(None) };
    if !(every > 0. && to > from && from.is_finite() && to.is_finite()) { anyhow::bail!("{} is (from, to, every): 0 to 100, a number every 10 is (0, 100, 10); not ({from}, {to}, {every})", b.what("scale")) }
    let minor = within(b, "minor", 5., 1., 20.)? as u32;
    let strokes = (to - from) / every * f64::from(minor);
    if strokes > 400. { anyhow::bail!("{} makes {} strokes, more than 400 cannot be told apart: a larger step", b.what("scale"), strokes.round()) }
    let reads = b.f64("reads", from + (to - from) * 0.35)?;
    if !(from..=to).contains(&reads) { anyhow::bail!("{} is on its scale, {from} to {to}, not {reads}", b.what("reads")) }
    Ok(Some(Scale { from, to, every, minor, reads, sweep: within(b, "sweep", 270., 40., 340.)? }))
}

fn written(b: &Bound) -> anyhow::Result<(String, String)> {
    let (name, font) = (b.string("name", "")?, one_of(b, "font", "sans", &crate::model::text::FONTS)?);
    if name.chars().count() > 40 { anyhow::bail!("{} is at most 40 letters", b.what("name")) }
    if !name.trim().is_empty() { crate::model::text::text(&name, 0.01, &font, 1., 0.5, 0.11).map_err(|e| anyhow::anyhow!("{}: {e}", b.what("name")))?; }
    Ok((name, font))
}

#[starlark_module]
pub fn forges(builder: &mut GlobalsBuilder) {
    /// A sword or a knife as a cutler makes it, a kit for add(): "arming", "longsword", "greatsword", "falchion", "sabre", "rapier", "dagger" or "seax". Its origin is where the blade leaves the guard: point up +Z, flats to -Y and +Y, grip below. Materials: Blade, Steel, Grip, Wire, Brass.
    fn sword<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>) -> anyhow::Result<KitValue> {
        const N: &[&str] = &["kind", "long", "wide", "thick", "section", "taper", "point", "fuller", "curve", "ground", "guard", "across", "lean", "grip", "wrap", "pommel", "knob"];
        let b = bind("sword", N, 0, &args.items, &kwargs)?;
        let name = b.string("kind", "arming")?;
        let Some(mut s) = blade::kind(&name) else {
            let all: Vec<&str> = blade::KINDS.iter().flat_map(|k| std::iter::once(k.0).chain(k.1.iter().copied())).collect();
            anyhow::bail!("no kind of sword named {name:?}{}. Kinds: {}", nearest(&name, &all).map(|n| format!("; did you mean {n:?}?")).unwrap_or_default(), blade::KINDS.iter().map(|k| k.0).collect::<Vec<_>>().join(", "));
        };
        for (n, to, lo, hi) in [
            ("long", &mut s.long, 0.08, 2.), ("wide", &mut s.wide, 0.008, 0.2), ("thick", &mut s.thick, 0.001, 0.02), ("taper", &mut s.taper, 0.1, 2.), ("point", &mut s.point, 0.01, 0.5), ("fuller", &mut s.fuller, 0., 0.95),
            ("curve", &mut s.curve, -0.4, 0.4), ("ground", &mut s.ground, 0.0005, 0.04), ("across", &mut s.across, 0.02, 0.6), ("lean", &mut s.lean, -0.08, 0.08), ("grip", &mut s.grip, 0.05, 0.6), ("knob", &mut s.knob, 0.008, 0.08),
        ] { *to = within(&b, n, *to, lo, hi)? }
        s.section = one_of(&b, "section", &s.section, blade::SECTIONS)?;
        if s.section == "fuller" && s.fuller == 0. && b.get("fuller").is_none() { s.fuller = 0.6 }
        if s.fuller > 0. && b.get("fuller").is_some() && !matches!(s.section.as_str(), "fuller" | "single") {
            if b.get("section").is_some() { anyhow::bail!("{} is cut into a blade of section \"fuller\" or \"single\", not {:?}", b.what("fuller"), s.section) }
            s.section = "fuller".into();
        }
        s.guard = one_of(&b, "guard", &s.guard, blade::GUARDS)?;
        s.wrap = one_of(&b, "wrap", &s.wrap, blade::WRAPS)?;
        s.pommel = one_of(&b, "pommel", &s.pommel, blade::POMMELS)?;
        if s.point > s.long * 0.6 { anyhow::bail!("{} is how much of the blade is its point, {} of {} metres is too much", b.what("point"), s.point, s.long) }
        Ok(kit(Thing::Sword(Box::new(s))))
    }

    /// What a sword stands in, made to its blade: a leather body with a throat and a chape of metal, hung from a belt by "hanger" (two straps with rings and a buckle), "frog" (a sleeve on two loops) or "none". `holds`: the sword is in it. f.add(it, at="pelvis@95") hangs it plumb from what is worn there, and it moves aside for the leg. With "none" it lies as the sword does. Materials: Scabbard, Brass, Strap, Thread, and the sword's.
    fn scabbard<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<KitValue> {
        let _ = eval;
        let b = bind("scabbard", &["sword", "hang", "tilt", "belt", "drop", "holds"], 1, &args.items, &kwargs)?;
        let sword = match b.get("sword") {
            None => anyhow::bail!("scabbard() is made to a sword: scabbard(forge.sword(\"arming\"))"),
            Some(v) => match v.unpack_str() {
                Some(n) => blade::kind(n).ok_or_else(|| anyhow::anyhow!("no kind of sword named {n:?}. Kinds: {}", blade::KINDS.iter().map(|k| k.0).collect::<Vec<_>>().join(", ")))?,
                None => sword_of(v).ok_or_else(|| anyhow::anyhow!("{} is a forge.sword(..) or the name of a kind, not {v}", b.what("sword")))?,
            },
        };
        let hang = one_of(&b, "hang", "hanger", blade::HANGS)?;
        let c = Scabbard { sword, tilt: within(&b, "tilt", if hang == "hanger" { 40. } else { 22. }, -80., 80.)?, hang, belt: within(&b, "belt", 0.045, 0.01, 0.2)?, drop: within(&b, "drop", 0.075, 0., 0.5)?, holds: b.bool("holds", true)? };
        Ok(kit(Thing::Scabbard(Box::new(c))))
    }

    /// A leather pouch on two loops over the belt, a kit of Leather, Brass and Thread: a flap over its mouth, shut by a "buckle", a "button" or "none". f.add(forge.pouch(), at="pelvis@60") hangs it from the belt there, on a bone of its own.
    fn pouch<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>) -> anyhow::Result<KitValue> {
        let b = bind("pouch", &["wide", "tall", "deep", "shut", "belt"], 0, &args.items, &kwargs)?;
        let wide = within(&b, "wide", 0.13, 0.03, 0.6)?;
        let tall = within(&b, "tall", wide * 1.05, 0.03, 0.6)?;
        Ok(kit(Thing::Carry(Carry::Pouch { wide, tall, deep: within(&b, "deep", wide * 0.38, 0.008, 0.3)?, shut: one_of(&b, "shut", "buckle", carry::CLOSES)?, belt: within(&b, "belt", 0.045, 0.01, 0.2)? })))
    }

    /// A flask of boiled leather with a brass mouth and a stopper, on a strap over the belt: a kit of Leather, Brass, Thread and Wood, hung as forge.pouch() is.
    fn flask<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>) -> anyhow::Result<KitValue> {
        let b = bind("flask", &["r", "tall", "belt"], 0, &args.items, &kwargs)?;
        let r = within(&b, "r", 0.052, 0.015, 0.3)?;
        Ok(kit(Thing::Carry(Carry::Flask { r, tall: within(&b, "tall", r * 3.1, r * 1.5, r * 8.)?, belt: within(&b, "belt", 0.045, 0.01, 0.2)? })))
    }

    /// A quiver with its arrows, on two straps over the belt and leaning back by `tilt` degrees: a kit of Leather, Brass, Thread, Wood and Feather, hung as forge.pouch() is.
    fn quiver<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>) -> anyhow::Result<KitValue> {
        let b = bind("quiver", &["arrows", "long", "r", "tilt", "belt", "seed"], 0, &args.items, &kwargs)?;
        let arrows = b.uint("arrows", 12, 0)?;
        if arrows > 60 { anyhow::bail!("{} is at most 60, not {arrows}", b.what("arrows")) }
        Ok(kit(Thing::Carry(Carry::Quiver { long: within(&b, "long", 0.56, 0.2, 1.2)?, r: within(&b, "r", 0.055, 0.02, 0.2)?, arrows, tilt: within(&b, "tilt", 24., -80., 80.)?, belt: within(&b, "belt", 0.045, 0.01, 0.2)?, seed: b.uint("seed", 1, 0)? })))
    }

    /// Boards side by side, a kit of Wood (each board a part of its own, of its own tree, its grain along it) and Iron (nails): a door, a crate's side, a table's top. `size` is (wide, tall); they lie `along` "x" or stand along "z", their face looks to -Y, their lower edge is at z=0. `many` boards, `battens` nailed across their backs, `worn` 0 to 1, `broken`: the share of them that is broken through.
    fn boards<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, heap: Heap<'v>) -> anyhow::Result<KitValue> {
        let b = bind("boards", &["size", "thick", "many", "along", "gap", "battens", "worn", "broken", "head", "seed"], 1, &args.items, &kwargs)?;
        let [wide, tall] = vecn::<2>(b.get("size").expect("required"), heap, &b.what("size"))?;
        if !(0.02..=12.).contains(&wide) || !(0.02..=12.).contains(&tall) { anyhow::bail!("{} is (wide, tall) in metres, each from 0.02 to 12, not ({wide}, {tall})", b.what("size")) }
        let upright = one_of(&b, "along", "x", &["x", "z"])? == "z";
        let across = if upright { wide } else { tall };
        let many = b.uint("many", ((across / 0.13).round() as u32).max(1), 1)?;
        let battens = b.uint("battens", 0, 0)?;
        if (many + battens) as usize > wood::MOST { anyhow::bail!("{} and battens are at most {} boards together, not {}", b.what("many"), wood::MOST, many + battens) }
        if across / f64::from(many) < 0.012 { anyhow::bail!("{} leaves boards of {:.0} mm: fewer of them", b.what("many"), across / f64::from(many) * 1000.) }
        Ok(kit(Thing::Wood(Box::new(Wood::Boards {
            wide, tall, thick: within(&b, "thick", (across / f64::from(many) * 0.2).clamp(0.006, 0.04), 0.003, 0.3)?, many, upright, gap: within(&b, "gap", 0.0015, 0., 0.1)?, worn: within(&b, "worn", 0.45, 0., 1.)?, broken: within(&b, "broken", 0., 0., 1.)?,
            battens, head: one_of(&b, "head", "beaten", fit::HEADS)?, seed: b.uint("seed", 1, 0)?,
        }))))
    }

    /// An iron-bound chest, a kit of Wood (each board a part of its own), Iron and Brass: `size` is (wide, deep, tall) of its body, on two runners at z=0, its front to -Y. A "round" lid of staves (`rise` high) or a "flat" one, `bands` of iron over all of it, `lock` "padlock", "pin", "key" or "none", a handle at each end. `open` in degrees; `only` "body" or "lid" for a lid on a bone of its own, which turns about (0, deep/2, the body's top). `worn` and `broken` as boards().
    fn chest<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, heap: Heap<'v>) -> anyhow::Result<KitValue> {
        let b = bind("chest", &["size", "lid", "rise", "bands", "lock", "handles", "open", "only", "boards", "thick", "worn", "broken", "head", "seed"], 0, &args.items, &kwargs)?;
        let [wide, deep, tall] = match b.get("size") { Some(v) => vecn::<3>(v, heap, &b.what("size"))?, None => [0.84, 0.50, 0.34] };
        if [wide, deep, tall].iter().any(|x| !(0.08..=4.).contains(x)) { anyhow::bail!("{} is (wide, deep, tall) in metres, each from 0.08 to 4, not ({wide}, {deep}, {tall})", b.what("size")) }
        let lid = one_of(&b, "lid", "round", wood::LIDS)?;
        let thick = within(&b, "thick", (deep * 0.045).clamp(0.008, 0.04), 0.004, deep * 0.2)?;
        if lid == "flat" && b.get("rise").is_some() { anyhow::bail!("{} is how high a round lid stands: a flat one has none", b.what("rise")) }
        let bands = b.uint("bands", 3, 0)?;
        if f64::from(bands) * (wide * 0.055).clamp(0.02, 0.06) > wide * 0.6 { anyhow::bail!("{} covers more than half of it: fewer than {bands}", b.what("bands")) }
        let rows = b.uint("boards", ((tall / 0.12).round() as u32).max(2), 1)?;
        if rows > 12 { anyhow::bail!("{} is how many boards high its walls are, at most 12, not {rows}", b.what("boards")) }
        Ok(kit(Thing::Wood(Box::new(Wood::Chest {
            wide, deep, tall, thick, rows, rise: within(&b, "rise", deep * 0.30, deep * 0.12, deep * 0.5)?, lid, bands, lock: one_of(&b, "lock", "padlock", wood::LOCKS)?, handles: b.bool("handles", true)?, open: within(&b, "open", 0., 0., 180.)?,
            only: one_of(&b, "only", "all", wood::PARTS)?, worn: within(&b, "worn", 0.45, 0., 1.)?, broken: within(&b, "broken", 0., 0., 1.)?, head: one_of(&b, "head", "beaten", fit::HEADS)?, seed: b.uint("seed", 1, 0)?,
        }))))
    }

    /// A lamp's glass and what holds it, a kit of Glass and Brass: "onion" (a storm lantern's), "tube" (an oil lamp's) or "globe". `r`: its widest, `high`: from lip to lip. It stands at z=0 in a gallery whose `prongs` lean on it, a ring round its upper end (`cap=False`: none).
    fn chimney<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>) -> anyhow::Result<KitValue> {
        let b = bind("chimney", &["kind", "r", "high", "thick", "prongs", "cap"], 0, &args.items, &kwargs)?;
        let kind = one_of(&b, "kind", "onion", lamp::KINDS)?;
        let r = within(&b, "r", 0.055, 0.01, 0.5)?;
        let high = within(&b, "high", r * match kind.as_str() { "tube" => 4.6, "globe" => 1.7, _ => 2.4 }, r * 0.8, r * 12.)?;
        let prongs = b.uint("prongs", 4, 0)?;
        if prongs > 12 { anyhow::bail!("{} is how many springs lean on the glass, at most 12, not {prongs}", b.what("prongs")) }
        Ok(kit(Thing::Chimney(Chimney { thick: within(&b, "thick", (r * 0.03).clamp(0.0012, 0.004), 0.0006, r * 0.12)?, r, high, kind, prongs, cap: b.bool("cap", true)? })))
    }

    /// An oil lamp's burner, a kit of Brass, Wick and Flame: it stands on the tank at z=0 with its collar, a cup with air holes, the slot the wick comes up in, and the rod that turns that coming out to -Y through its gland, `knob` metres from the middle to a small knurled knob. `r`: the cup's radius; `flame` metres high, 0 when it is out. A forge.chimney of the same r stands on it at z = r * .9.
    fn burner<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>) -> anyhow::Result<KitValue> {
        let b = bind("burner", &["r", "flame", "knob"], 0, &args.items, &kwargs)?;
        let r = within(&b, "r", 0.03, 0.005, 0.3)?;
        Ok(kit(Thing::Works(Works::Burner { r, flame: within(&b, "flame", r * 1.1, 0., r * 6.)?, knob: within(&b, "knob", r * 2., r * 1.15, r * 12.)? })))
    }

    /// The guard of bars round a lamp's glass, a kit of Brass: a hoop of radius `foot` that sits on the tank with its middle at z=0, one of radius `top` at z=`high`, `bars` bent out to `r` between them, their ends beaten flat and riveted on, and `rings` round them, soldered where they cross.
    fn cage<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>) -> anyhow::Result<KitValue> {
        let b = bind("cage", &["r", "high", "bars", "rings", "foot", "top", "wire"], 0, &args.items, &kwargs)?;
        let r = within(&b, "r", 0.075, 0.01, 2.)?;
        let high = within(&b, "high", r * 2.3, r * 0.5, r * 10.)?;
        let wire = within(&b, "wire", (r * 0.030).clamp(0.0009, 0.006), 0.0004, r * 0.12)?;
        let (bars, rings) = (b.uint("bars", 4, 0)?, b.uint("rings", 1, 0)?);
        if !(2..=24).contains(&bars) || rings > 6 { anyhow::bail!("cage() has 2 to 24 bars and at most 6 rings, not {bars} and {rings}") }
        let most = r - wire * 2.;
        Ok(kit(Thing::Works(Works::Cage { r, high, bars, rings, foot: within(&b, "foot", r * 0.84, r * 0.2, most)?, top: within(&b, "top", r * 0.66, r * 0.2, most)?, wire })))
    }

    /// The basket of a typewriter, a kit of Steel, Bright and Felt: a half round casting with a slot for each of `many` type bars, these fanned out toward -Y with two letters on a block at each one's end, on a felt rest, and the links that pull them. The origin is the middle of the half round; `r` metres from there to the type.
    fn typebars<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>) -> anyhow::Result<KitValue> {
        let b = bind("typebars", &["r", "many"], 0, &args.items, &kwargs)?;
        let many = b.uint("many", 42, 0)?;
        if !(8..=60).contains(&many) { anyhow::bail!("{} is 8 to 60 bars, not {many}", b.what("many")) }
        Ok(kit(Thing::Works(Works::Typebars { r: within(&b, "r", 0.085, 0.02, 1.)?, many })))
    }

    /// A turned column, a kit of Wood: it stands on a square block at z=0 and carries another whose top is at z=`high`, so what is under and over it bears on it: "round", "vase", "twist" or "fluted". `r`: the shaft's radius; the blocks are 1.42 r to each side of its middle.
    fn column<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>) -> anyhow::Result<KitValue> {
        let b = bind("column", &["kind", "high", "r"], 0, &args.items, &kwargs)?;
        let high = within(&b, "high", 0.16, 0.02, 12.)?;
        Ok(kit(Thing::Works(Works::Column { kind: one_of(&b, "kind", "round", works::COLUMNS)?, r: within(&b, "r", high * 0.07, high * 0.02, high * 0.2)?, high })))
    }

    /// A hinge that turns on a pin, a kit of Iron and Brass (the pin): "strap" (a long tapered leaf with a spade end), "butt" (two plain leaves) or "leaf" (two pointed). The pin runs along X through z = 0; it lies on a wall that looks to -Y, the long leaf up, turned out by `open` degrees.
    fn hinge<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>) -> anyhow::Result<KitValue> {
        let b = bind("hinge", &["kind", "long", "wide", "thick", "open", "knuckles", "head"], 0, &args.items, &kwargs)?;
        let kind = one_of(&b, "kind", "strap", fit::HINGES)?;
        let [l, w] = match kind.as_str() { "strap" => [0.22, 0.042], "butt" => [0.035, 0.07], _ => [0.07, 0.055] };
        let (long, wide) = (within(&b, "long", l, 0.008, 3.)?, within(&b, "wide", w, 0.005, 1.)?);
        Ok(kit(Thing::Fitting(Fitting::Hinge { long, wide, thick: within(&b, "thick", (wide * 0.055).clamp(0.001, 0.008), 0.0004, 0.05)?, open: within(&b, "open", 0., 0., 180.)?, knuckles: within(&b, "knuckles", 5., 3., 9.)? as u32, head: one_of(&b, "head", if kind == "butt" { "slot" } else { "square" }, fit::HEADS)?, kind })))
    }

    /// A hasp over its staple, a kit of Iron and Brass: the hinged tongue comes down from `long` above, the staple stands through its slot at the origin, and a "padlock", a "pin" on a ring or "none" is through that. It lies on a wall that looks to -Y; `open`: degrees the tongue is lifted.
    fn hasp<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>) -> anyhow::Result<KitValue> {
        let b = bind("hasp", &["long", "wide", "lock", "open", "thick", "head"], 0, &args.items, &kwargs)?;
        let long = within(&b, "long", 0.075, 0.02, 1.)?;
        let wide = within(&b, "wide", long * 0.45, 0.008, 0.5)?;
        let open = within(&b, "open", 0., 0., 170.)?;
        let lock = one_of(&b, "lock", if open > 0. { "none" } else { "padlock" }, fit::LOCKS)?;
        if open > 0. && lock != "none" { anyhow::bail!("hasp(): with a {lock} through its staple it cannot be open: lock=\"none\", or leave open= out") }
        Ok(kit(Thing::Fitting(Fitting::Hasp { long, wide, thick: within(&b, "thick", (wide * 0.07).clamp(0.001, 0.008), 0.0004, 0.05)?, open, lock, head: one_of(&b, "head", "dome", fit::HEADS)? })))
    }

    /// A handle whose ends turn on pins in two eyes that are riveted on, a kit of Iron and Brass: "drop" (hangs), "ring", "bail" (a bow that stands up, over a lantern or a pail), "bar" (fixed) or "leather" (padded and sewn, on two screwed brackets, for a case or a radio: a kit of Steel, Leather and Thread, `wide` from bracket to bracket and `bar` half as broad as the leather is; .move(rot=(-90, 0, 0)) puts it on a top). `wide` is from eye to eye, `bar` the bar's radius; it lies on a wall that looks to -Y, lifted by `open` degrees.
    fn handle<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>) -> anyhow::Result<KitValue> {
        let b = bind("handle", &["kind", "wide", "bar", "open", "head"], 0, &args.items, &kwargs)?;
        let kind = one_of(&b, "kind", "drop", fit::HANDLES)?;
        if kind == "leather" {
            let wide = within(&b, "wide", 0.15, 0.06, 0.6)?;
            let broad = within(&b, "bar", (wide * 0.09).clamp(0.009, 0.018), 0.005, 0.03)?.min(wide * 0.16) * 2.;
            return Ok(kit(Thing::Works(Works::Grip { wide, broad, high: broad * 0.75 + wide * 0.17 })));
        }
        let wide = within(&b, "wide", if kind == "ring" { 0.08 } else { 0.13 }, 0.015, 2.)?;
        Ok(kit(Thing::Fitting(Fitting::Handle { wide, bar: within(&b, "bar", (wide * 0.04).clamp(0.0012, 0.012), 0.0006, 0.05)?.min(wide * 0.12), open: within(&b, "open", 0., 0., 180.)?, head: one_of(&b, "head", "dome", fit::HEADS)?, kind })))
    }

    /// The plate round a keyhole, a kit of Iron and Brass: a shield with a raised rim and a hole a key goes through, round over a slot. It lies on a wall that looks to -Y; what is behind it should be dark.
    fn keyhole<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>) -> anyhow::Result<KitValue> {
        let b = bind("keyhole", &["wide", "tall", "thick", "head"], 0, &args.items, &kwargs)?;
        let wide = within(&b, "wide", 0.055, 0.008, 1.)?;
        Ok(kit(Thing::Fitting(Fitting::Keyhole { wide, tall: within(&b, "tall", wide * 1.5, 0.01, 1.5)?, thick: within(&b, "thick", (wide * 0.03).max(0.0008), 0.0003, 0.02)?, head: one_of(&b, "head", "beaten", fit::HEADS)? })))
    }

    /// A dial behind glass, a kit of Case, Face, Ink, Needle and Glass: strokes and numbers from `scale=(from, to, every)`, `minor` strokes between, the needle at `reads`, its `name` where nothing covers it. Looks to -Y from a panel at y=0.
    fn dial<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, heap: Heap<'v>) -> anyhow::Result<KitValue> {
        let b = bind("dial", &["r", "name", "scale", "reads", "minor", "sweep", "deep", "font"], 0, &args.items, &kwargs)?;
        let r = within(&b, "r", 0.04, 0.005, 2.)?;
        let (name, font) = written(&b)?;
        let scale = scale(&b, Some([0., 100., 10.]), heap)?.ok_or_else(|| anyhow::anyhow!("{} cannot be None: a dial has one", b.what("scale")))?;
        Ok(kit(Thing::Gauge(Gauge::Dial { r, deep: within(&b, "deep", r * 0.3, r * 0.08, r * 3.)?, scale, name, font })))
    }

    /// A clock's face behind domed glass, a kit of Brass (its bezel), Face, Ink, Needle (the hands) and Glass: a ring of hours, `numbers="roman"` or "plain", a stroke for each minute, two hands at `time=(10, 9)`, the maker's `name`. Looks to -Y from a board at y=0; it needs no hole behind it.
    fn clock<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, heap: Heap<'v>) -> anyhow::Result<KitValue> {
        let b = bind("clock", &["r", "time", "numbers", "name", "deep", "font"], 0, &args.items, &kwargs)?;
        let r = within(&b, "r", 0.08, 0.008, 5.)?;
        let time = match b.get("time") { None => [10., 9.], Some(v) => vecn::<2>(v, heap, &b.what("time"))? };
        if !(0. ..=24.).contains(&time[0]) || !(0. ..60.).contains(&time[1]) { anyhow::bail!("{} is (hours, minutes), like (10, 9), not {time:?}", b.what("time")) }
        let font = one_of(&b, "font", "serif", &crate::model::text::FONTS)?;
        let name = b.string("name", "")?;
        if !name.trim().is_empty() { crate::model::text::text(&name, 0.01, &font, 1., 0.5, 0.11).map_err(|e| anyhow::anyhow!("{}: {e}", b.what("name")))?; }
        Ok(kit(Thing::Gauge(Gauge::Clock { r, deep: within(&b, "deep", r * 0.2, r * 0.08, r * 2.)?, hour: time[0] + time[1] / 60., roman: one_of(&b, "numbers", "roman", &["roman", "plain"])? == "roman", name, font })))
    }

    /// A knob to turn, a kit of Knob and White: "fluted", "knurled", "pointer" or "wing", with a white line, and on the panel round it its `scale=(from, to, every)` and its `name`, clear of the knob. Looks to -Y from a panel at y=0.
    fn knob<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, heap: Heap<'v>) -> anyhow::Result<KitValue> {
        let b = bind("knob", &["kind", "r", "name", "scale", "reads", "minor", "sweep", "high", "font"], 0, &args.items, &kwargs)?;
        let r = within(&b, "r", 0.014, 0.002, 0.5)?;
        let (name, font) = written(&b)?;
        Ok(kit(Thing::Gauge(Gauge::Knob { kind: one_of(&b, "kind", "fluted", gauge::KNOBS)?, r, high: within(&b, "high", (r * 1.15).max(0.006), r * 0.2, r * 6.)?, scale: scale(&b, None, heap)?, name, font })))
    }

    /// A toggle switch, a kit of Steel and White: a nut, a lever thrown up or down, and its `name` over it, clear of that. Looks to -Y from a panel at y=0.
    fn switch<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>) -> anyhow::Result<KitValue> {
        let b = bind("switch", &["name", "up", "r", "font"], 0, &args.items, &kwargs)?;
        let (name, font) = written(&b)?;
        Ok(kit(Thing::Gauge(Gauge::Switch { r: within(&b, "r", 0.005, 0.001, 0.1)?, up: b.bool("up", true)?, name, font })))
    }

    /// A maker's plate, a kit of Brass and Ink: what it says printed on it (a new line for each "\\n"), a line along its edge, a rivet at each side. As tall as its lines need, or `tall`. Looks to -Y from a panel at y=0.
    fn nameplate<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>) -> anyhow::Result<KitValue> {
        let b = bind("nameplate", &["text", "wide", "tall", "head", "font"], 1, &args.items, &kwargs)?;
        let font = one_of(&b, "font", "sans", &crate::model::text::FONTS)?;
        let lines: Vec<String> = b.string("text", "")?.lines().map(|l| l.trim().to_string()).collect();
        let most = lines.iter().map(|l| l.chars().count()).max().unwrap_or(0);
        if most == 0 { anyhow::bail!("{} is what it says: nameplate(\"SIGNAL CORPS\\nR-1043\")", b.what("text")) }
        if lines.len() > 12 || most > 60 { anyhow::bail!("{} is at most 12 lines of 60 letters", b.what("text")) }
        for l in lines.iter().filter(|l| !l.is_empty()) { crate::model::text::text(l, 0.01, &font, 1., 0.5, 0.11).map_err(|e| anyhow::anyhow!("{}: {e}", b.what("text")))?; }
        let wide = within(&b, "wide", 0.08, 0.008, 3.)?;
        // As large as its longest line leaves room for, or its height.
        let room = wide * 0.82;
        let size = (room / (most as f64 * 0.70)).min(wide * 0.14);
        let n = lines.len() as f64;
        let tall = match b.get("tall") { None => size * (1.62 * (n - 1.) + 2.7), Some(_) => within(&b, "tall", 0.02, 0.003, 3.)? };
        let size = size.min(tall / (1.62 * (n - 1.) + 2.3));
        if size < 0.0008 { anyhow::bail!("its letters would be {:.1} mm high, too small to read: nameplate() with a larger `wide`, or fewer words", size * 1000.) }
        Ok(kit(Thing::Gauge(Gauge::Plate { wide, tall, size, lines, head: one_of(&b, "head", "dome", fit::HEADS)?, font })))
    }

    /// A strap along a line of points, a kit of Strap, Brass and Thread: over a radio, on a rifle, round a bundle. `ends`: "loops" (folded round a ring whose middle is where the line ends, and sewn), "rivets" (riveted down) or "plain". With `on=` (what it is tied to) each end gets a staple there and is folded round it, so `ends` stays "loops". `buckle`: how far along it one is, 0 to 1. Its flat side looks away from what its line goes round, or `out`.
    fn strap<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<KitValue> {
        let heap = eval.heap();
        let b = bind("strap", &["pts", "on", "wide", "thick", "ends", "ring", "buckle", "out", "sewn", "sag", "of"], 1, &args.items, &kwargs)?;
        let pts = points3(b.get("pts").unwrap_or(Value::new_none()), heap, &b.what("pts"))?;
        let wide = within(&b, "wide", 0.03, 0.004, 0.5)?;
        let l = Lash {
            thick: within(&b, "thick", (wide * 0.085).clamp(0.0012, 0.004), 0.0004, 0.02)?, ends: one_of(&b, "ends", "loops", lash::ENDS)?, ring: within(&b, "ring", 0.0025, 0.0005, 0.05)?,
            buckle: match b.get("buckle") { None => None, Some(v) if v.is_none() => None, Some(_) => Some(within(&b, "buckle", 0.5, 0.12, 0.88)?) },
            out: match b.get("out") { None => None, Some(v) => Some(vecn::<3>(v, heap, &b.what("out"))?) }, sewn: b.bool("sewn", true)?, web: one_of(&b, "of", "leather", &["leather", "webbing"])? == "webbing", pts, wide,
        };
        if l.pts.len() < 2 { anyhow::bail!("{} is two points or more, from its one end to the other", b.what("pts")) }
        if l.pts.len() > 2000 { anyhow::bail!("{} is at most 2000 points, not {}", b.what("pts"), l.pts.len()) }
        if l.pts.windows(2).any(|w| (0..3).map(|k| (w[1][k] - w[0][k]).powi(2)).sum::<f64>() < 1e-12) { anyhow::bail!("{} has the same point twice, one after the other", b.what("pts")) }
        if l.out.is_some_and(|o| o.iter().map(|x| x * x).sum::<f64>() < 1e-12) { anyhow::bail!("{} is a direction, not (0, 0, 0)", b.what("out")) }
        if l.long() < wide * 3. || l.long() > 40. { anyhow::bail!("a strap {:.3} m wide is {:.3} to 40 m long, not {:.3}", wide, wide * 3., l.long()) }
        let l = match b.get("sag") { None => l, Some(_) => { let sag = within(&b, "sag", 0., 0., 5.)?; Lash { pts: tie::hung(&l.pts, sag), ..l } } };
        let Some(on) = b.get("on") else { return Ok(kit(Thing::Strap(Box::new(l)))) };
        if b.get("ends").is_some() && l.ends != "loops" { anyhow::bail!("strap(on=) makes a staple at each end and folds the strap round it: leave ends={:?} out, or on=", l.ends) }
        if l.long() < wide * 4.5 { anyhow::bail!("a strap {:.3} m wide with a staple at each end is {:.3} m long or more, not {:.3}", wide, wide * 4.5, l.long()) }
        let on = stuff(on, &b.what("on"), eval)?;
        Ok(tied(Line::Strap(Box::new(Lash { ends: "loops".into(), ..l })), on))
    }

    /// A wire along a line of points, a kit of Iron, its two ends fastened to `on` (a solid, a kit, or the asset as far as it is made): a bail, a guard, a rail. `ends`: "eyes" (an eye is riveted on and the wire hooked through it), "collars" (it goes into a turned collar), "solder" (into a drop of solder) or "plain" (straight in). Each end is brought to the surface, from up to 0.1 m off.
    fn wire<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<KitValue> {
        let heap = eval.heap();
        let b = bind("wire", &["pts", "on", "r", "ends", "sag"], 2, &args.items, &kwargs)?;
        let pts = points3(b.get("pts").unwrap_or(Value::new_none()), heap, &b.what("pts"))?;
        if !(2..=2000).contains(&pts.len()) { anyhow::bail!("{} is 2 to 2000 points, from its one end to the other, not {}", b.what("pts"), pts.len()) }
        let long: f64 = pts.windows(2).map(|w| (0..3).map(|k| (w[1][k] - w[0][k]).powi(2)).sum::<f64>().sqrt()).sum();
        let r = within(&b, "r", (long * 0.006).clamp(0.0008, 0.006), 0.0003, 0.1)?;
        let ends = one_of(&b, "ends", "eyes", tie::ENDS)?;
        if long < r * 40. || long > 60. { anyhow::bail!("a wire {:.4} m in radius is {:.3} to 60 m long, not {long:.3}", r, r * 40.) }
        let pts = if b.get("sag").is_some() { tie::hung(&pts, within(&b, "sag", 0., 0., 5.)?) } else { pts };
        let on = stuff(b.get("on").ok_or_else(|| anyhow::anyhow!("wire(pts, on): on= is what its ends are fastened to, a solid or the asset so far"))?, &b.what("on"), eval)?;
        Ok(tied(Line::Wire { pts, r, ends }, on))
    }

    /// Holds one solid to another it lies on, both where they are: "rivets", "nails" (hammered square), "screws" (slotted), "bolts", "roses", "studs", "stitches" or a "weld" along its foot. One in each corner of every face of `a` that lies on `b`, a little in from its edge, the rest evenly between them, `every` metres; a narrow band gets one row down its middle, and what would hold nothing is left out. `at`: only at these places. An error if the two do not touch.
    fn fasten<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<SolidValue> {
        let b = bind("fasten", &["a", "b", "kind", "every", "r", "inset", "at"], 2, &args.items, &kwargs)?;
        let heap = eval.heap();
        let of = |n: &str| -> anyhow::Result<crate::recipe::Shape> {
            let v = b.get(n).ok_or_else(|| anyhow::anyhow!("fasten(a, b) holds the solid a to the solid b"))?;
            // A kit as one.
            if let Some(k) = v.downcast_ref::<KitValue>() { return Ok(made(Op::Copies { at: (0..k.parts.len() as u32).map(|i| (i, relay_mesh::math::Xf::IDENTITY)).collect(), of: k.parts.iter().map(|p| p.1.clone()).collect() })) }
            crate::star_solid::shape_of(v, &b.what(n))
        };
        let at = match b.get("at") { None => Vec::new(), Some(v) => list(v, heap, &b.what("at"))?.into_iter().map(|p| vecn::<3>(p, heap, &b.what("at"))).collect::<anyhow::Result<Vec<_>>>()? };
        if at.len() > 4000 { anyhow::bail!("fasten(): at most 4000 places, not {}", at.len()) }
        let some = |n: &str, lo: f64, hi: f64| -> anyhow::Result<f64> { if b.get(n).is_none() { Ok(0.) } else { within(&b, n, 0., lo, hi) } };
        let f = Fasten { a: of("a")?, b: of("b")?, kind: one_of(&b, "kind", "rivets", fasten::KINDS)?, every: some("every", 0.001, 10.)?, r: some("r", 0.0002, 0.5)?, inset: some("inset", 0.0005, 1.)?, at };
        Ok(SolidValue { shape: made(Op::Fasten(f)) })
    }
}
