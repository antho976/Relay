//! `forge.blade(..)` and `forge.ornament(..)` in a recipe (`crate::forge::horned`).

use crate::forge::charm::Charm;
use crate::forge::horned::{self, Blade, Cluster, Wing};
use crate::forge::Thing;
use crate::star_forge::{kit, one_of, within};
use crate::star_world::KitValue;
use crate::starlib::*;
use starlark::environment::GlobalsBuilder;
use starlark::eval::Evaluator;
use starlark::starlark_module;
use starlark::values::tuple::UnpackTuple;
use starlark::values::{Heap, Value};
use starlark_map::small_map::SmallMap;

type Args<'v> = UnpackTuple<Value<'v>>;
type Kw<'v> = SmallMap<String, Value<'v>>;

fn points<'v, const N: usize>(b: &Bound<'v>, name: &str, least: usize, heap: Heap<'v>) -> anyhow::Result<Vec<[f64; N]>> {
    let Some(v) = b.get(name) else { return Ok(Vec::new()) };
    let all: Vec<[f64; N]> = list(v, heap, &b.what(name))?.into_iter().map(|p| vecn::<N>(p, heap, &b.what(name))).collect::<anyhow::Result<_>>()?;
    if all.len() < least || all.len() > 200 { anyhow::bail!("{} has {least} to 200 points, not {}", b.what(name), all.len()) }
    if all.iter().flatten().any(|x| !x.is_finite() || x.abs() > 20.) { anyhow::bail!("{}: every number in it is a length in metres, under 20", b.what(name)) }
    Ok(all)
}

#[starlark_module]
pub fn horned(builder: &mut GlobalsBuilder) {
    /// One blade of metal that sweeps out of what it is on, with a keel, a raised rim and a sharp edge, a kit of Metal: "horn", "thorn", "leaf", "flame", "sickle", "feather", "crescent" or "spike", `long` metres. x right, y up, z out of the surface; root at `at`. turn=0 starts up, 90 to the right; `bend` degrees it turns on its way, `lift=(at its root, at its tip)` degrees out. `barbs` thorns on its outer edge. Drawn: spine=[(x, y, z), ..], outline=[(x, y), ..] round it. mirror=True: its mirror image too.
    fn blade<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<KitValue> {
        let b = bind("blade", &["kind", "long", "wide", "high", "turn", "bend", "lift", "twist", "barbs", "at", "spine", "outline", "mirror", "fine"], 0, &args.items, &kwargs)?;
        let heap = eval.heap();
        let kind = one_of(&b, "kind", "horn", horned::BLADES)?;
        let (spine, outline) = (points::<3>(&b, "spine", 2, heap)?, points::<2>(&b, "outline", 3, heap)?);
        let far = |p: &[[f64; 3]]| p.windows(2).map(|w| (0..3).map(|k| (w[1][k] - w[0][k]).powi(2)).sum::<f64>().sqrt()).sum::<f64>();
        if !spine.is_empty() {
            if let Some(n) = ["long", "turn", "bend", "lift"].into_iter().find(|n| b.get(n).is_some()) { anyhow::bail!("{} is said by spine= already: leave one of them out", b.what(n)) }
        }
        // An outline alone goes from its first point to the one farthest from that.
        let spine = if spine.is_empty() && !outline.is_empty() {
            let a = outline[0];
            let tip = outline.iter().copied().max_by(|p, q| (p[0] - a[0]).hypot(p[1] - a[1]).total_cmp(&(q[0] - a[0]).hypot(q[1] - a[1]))).unwrap_or(a);
            vec![[a[0], a[1], 0.], [(a[0] + tip[0]) / 2., (a[1] + tip[1]) / 2., 0.], [tip[0], tip[1], 0.]]
        } else { spine };
        let long = if spine.is_empty() { within(&b, "long", 0.15, 0.005, 6.)? } else { far(&spine) };
        if long < 0.004 { anyhow::bail!("{}: it is {long} metres long, less than a blade can be", b.what("spine")) }
        let u = Blade::new(&kind, long);
        let lift = match b.get("lift") { None => u.lift, Some(v) => match b.f64("lift", 0.) { Ok(x) => [x, x], Err(_) => vecn::<2>(v, heap, &b.what("lift"))? } };
        if lift.iter().any(|x| !(-120. ..=180.).contains(x)) { anyhow::bail!("{} is in degrees, from -120 to 180, not {lift:?}", b.what("lift")) }
        let barbs = b.uint("barbs", 0, 0)?;
        if barbs > 24 { anyhow::bail!("{} is at most 24, not {barbs}", b.what("barbs")) }
        Ok(kit(Thing::Blade(Box::new(Blade {
            wide: within(&b, "wide", u.wide, long * 0.01, long * 2.)?, high: within(&b, "high", u.high, 0., long)?,
            turn: within(&b, "turn", 0., -360., 360.)?, bend: within(&b, "bend", u.bend, -720., 720.)?, twist: within(&b, "twist", 0., -720., 720.)?, roll: 0.,
            lift, barbs, at: b.v3("at", [0.; 3], heap)?, spine, outline, mirror: b.bool("mirror", false)?, fine: within(&b, "fine", 1., 0.3, 4.)?, ..u
        }))))
    }

    /// Carving in relief for wood (or stone, or plaster), a kit of Wood: "panel" (a flower, scrolls and acanthus to both sides), "crest" (flat below, for the top of a thing), "rosette", "drop" (husks hung down a pilaster), "frieze" (a long band), "corner" or "leaf". `size` metres broad, `high` how far it stands out. It looks to -Y with its middle at the origin (a crest: the middle of its foot): .move(at=(x, y, z)) with y at the front of the board it is on. a.add(it, mats={"Wood": "Walnut"}) makes it of the board's own stuff.
    fn carving<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>) -> anyhow::Result<KitValue> {
        let b = bind("carving", &["kind", "size", "high", "back", "fine"], 0, &args.items, &kwargs)?;
        let kind = one_of(&b, "kind", "panel", crate::forge::carve::KINDS)?;
        let size = within(&b, "size", 0.14, 0.01, 6.)?;
        let high = within(&b, "high", crate::forge::carve::Carving::usual(&kind, size), size * 0.005, size)?;
        // One on the top of a thing is seen from behind too, and stands by its own thickness.
        let back = within(&b, "back", if kind == "crest" { high * 0.8 } else { (high * 0.2).min(0.004) }, 0.0002, size)?;
        Ok(kit(Thing::Carving(crate::forge::carve::Carving { size, high, back, fine: within(&b, "fine", 1., 0.3, 4.)?, kind })))
    }

    /// Blades of metal put together round a gem (carving in wood: forge.carving), a kit of Metal and Gem: "crest" (tall, spiked: a hat, a helm), "wings", "wing" (one side), "horns", "pauldron" (sweeps one way off a shoulder), "clasp" (broad, a long point down: a belt, a belly), "thorns", "flames", "star" or "crescent". `size` metres across; gem="oval", "round", "drop", "kite" or "none"; `many` blades a side; `lift` degrees its tips stand out more. f.add(it, "Bronze", at="spine_04@0"), both=True for the other side too.
    fn ornament<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>) -> anyhow::Result<KitValue> {
        let b = bind("ornament", &["kind", "size", "gem", "many", "lift", "high", "fine"], 0, &args.items, &kwargs)?;
        let kind = one_of(&b, "kind", "crest", horned::KINDS)?;
        let many = b.uint("many", 0, 0)?;
        if b.get("many").is_some() && !(1..=16).contains(&many) { anyhow::bail!("{} is 1 to 16 blades a side, not {many}", b.what("many")) }
        Ok(kit(Thing::Cluster(Cluster { size: within(&b, "size", 0.14, 0.01, 6.)?, gem: one_of(&b, "gem", "oval", horned::GEMS)?, many, lift: within(&b, "lift", 0., -60., 90.)?, high: within(&b, "high", 1., 0.2, 4.)?, fine: within(&b, "fine", 1., 0.3, 4.)?, kind })))
    }

    /// A wing feather by feather, a kit of Metal: x out, y up, its root at the origin and its face to z. `long` metres from there to the end of its longest feather, `many` of them in the longest row, `rows` over one another, open=1 spread to 0 folded, of="feather" or "sickle" (blades). pair=True: both wings.
    fn wing<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>) -> anyhow::Result<KitValue> {
        let b = bind("wing", &["long", "many", "rows", "open", "of", "pair", "high", "fine"], 0, &args.items, &kwargs)?;
        let (many, rows) = (b.uint("many", 11, 0)?, b.uint("rows", 3, 0)?);
        if !(3..=40).contains(&many) { anyhow::bail!("{} is 3 to 40 feathers, not {many}", b.what("many")) }
        if !(1..=4).contains(&rows) { anyhow::bail!("{} is 1 to 4, not {rows}", b.what("rows")) }
        Ok(kit(Thing::Wing(Wing { long: within(&b, "long", 0.3, 0.02, 12.)?, many, rows, open: within(&b, "open", 1., 0., 1.)?, of: one_of(&b, "of", "feather", &["feather", "sickle"])?, pair: b.bool("pair", false)?, high: within(&b, "high", 1., 0.2, 4.)?, fine: within(&b, "fine", 1., 0.3, 4.)? })))
    }

    /// A tassel, a kit of Thread and Bead: it hangs from its origin, `size` metres long. f.add(it, at="pelvis@100") from a belt; f.hat(sides=it).
    fn tassel<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>) -> anyhow::Result<KitValue> {
        let b = bind("tassel", &["size", "fine"], 0, &args.items, &kwargs)?;
        Ok(kit(Thing::Charm(Charm { kind: "tassel".into(), size: within(&b, "size", 0.08, 0.01, 2.)?, chains: 0, drop: 0., crescent: false, gem: "none".into(), fine: within(&b, "fine", 1., 0.3, 4.)? })))
    }

    /// A round medallion that hangs from a belt, a kit of Metal and Gem: `size` metres across, a star on it, a crescent under it and `chains` with stars at their ends, the longest `drop` metres. f.add(it, "Silver", at="pelvis@75").
    fn medallion<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>) -> anyhow::Result<KitValue> {
        let b = bind("medallion", &["size", "chains", "drop", "crescent", "gem", "fine"], 0, &args.items, &kwargs)?;
        let size = within(&b, "size", 0.06, 0.01, 1.)?;
        let chains = b.uint("chains", 3, 0)?;
        if chains > 9 { anyhow::bail!("{} is at most 9, not {chains}", b.what("chains")) }
        Ok(kit(Thing::Charm(Charm { kind: "medallion".into(), size, chains, drop: within(&b, "drop", size * 1.5, size * 0.1, size * 8.)?, crescent: b.bool("crescent", true)?, gem: one_of(&b, "gem", "round", horned::GEMS)?, fine: within(&b, "fine", 1., 0.3, 4.)? })))
    }
}
