//! What a recipe says of a body that gets about where the floor is not flat, or not there: `stairs()`,
//! `climb()`, `swim()` and `fly()` on a clip, done by [`crate::rig::roam`].

use crate::recipe::Act;
use crate::rig::hand::side_of;
use crate::rig::roam::{How, Roam};
use crate::star_act::word;
use crate::star_figure::act;
use crate::starlib::*;
use starlark::environment::MethodsBuilder;
use starlark::eval::Evaluator;
use starlark::starlark_module;
use starlark::values::tuple::UnpackTuple;
use starlark::values::Value;
use starlark_map::small_map::SmallMap;

type Args<'v> = UnpackTuple<Value<'v>>;
type Named<'v> = SmallMap<String, Value<'v>>;

/// What these all take, of what the call names.
fn told(b: &Bound, how: How) -> anyhow::Result<Roam> {
    let mut r = Roam::new(how);
    let has = |n: &str| b.takes(n) && b.get(n).is_some();
    let over = |n: &str, most: f64| -> anyhow::Result<Option<f64>> {
        if !has(n) { return Ok(None) }
        let v = b.f64(n, 0.)?;
        if !(v > 0. && v <= most) { anyhow::bail!("{} is above zero and up to {most}, not {v}", b.what(n)) }
        Ok(Some(v))
    };
    for (n, to) in [("start", &mut r.start), ("stop", &mut r.stop)] {
        if !has(n) { continue }
        if b.get(n).is_some_and(|v| v.unpack_str().is_none()) { anyhow::bail!("{} is the name of the clip it {} as, \"Idle\"", b.what(n), if n == "start" { "begins" } else { "ends" }) }
        *to = b.string(n, "")?;
    }
    for n in ["speed", "seconds", "high", "deep", "wide", "rise", "tread", "rung", "bank", "power"] { if has(n) && !b.f64(n, 0.)?.is_finite() { anyhow::bail!("{} is a plain number like 1.5, not inf or nan", b.what(n)) } }
    r.seconds = over("seconds", 600.)?;
    r.speed = over("speed", 60.)?;
    if has("travel") { r.travel = b.bool("travel", false)? }
    if has("power") { r.power = b.f64("power", 1.)?.clamp(0.2, 2.) }
    Ok(r)
}

fn hand(b: &Bound, name: &str) -> anyhow::Result<Option<usize>> {
    if b.get(name).is_none() { return Ok(None) }
    let s = b.string(name, "")?;
    match s.as_str() { "l" | "left" => return Ok(Some(0)), "r" | "right" => return Ok(Some(1)), _ => {} }
    side_of(&s).map(Some).ok_or_else(|| anyhow::anyhow!("{} is \"l\" or \"r\", not {s:?}", b.what(name)))
}

#[starlark_module]
pub fn clip_roams(builder: &mut MethodsBuilder) {
    /// Up a flight of stairs, or `down` it, from the flat to the flat: `steps` of `rise` and `tread` metres, `by` how many at a time (not told, as many as the legs and feet ask), `rail` the hand that goes on one. In a loop: two steps of an endless flight, on the spot. The stairs stand in the clip's scene.
    fn stairs<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("stairs", &["steps", "rise", "tread", "down", "by", "rail", "wide", "speed", "start", "stop", "travel"], 0, &args.items, &kwargs)?;
        let mut r = told(&b, How::Stairs)?;
        r.count = b.uint("steps", 6, 1)?.min(200);
        // As its legs ask, where that is not said.
        r.by = if b.get("by").is_some() { b.uint("by", 1, 1)?.min(12) } else { 0 };
        let metres = |n: &str| -> anyhow::Result<Option<f64>> { b.get(n).map(|_| b.f64(n, 0.)).transpose() };
        (r.high, r.deep, r.wide) = (metres("rise")?, metres("tread")?, metres("wide")?);
        if [r.high, r.deep, r.wide].iter().flatten().any(|v| *v <= 0.) { anyhow::bail!("stairs() `rise`, `tread` and `wide` are metres above zero; down=True goes down") }
        if b.bool("down", false)? { r.way = "down".into() }
        r.hand = hand(&b, "rail")?;
        act(this, eval, Act::Roam(Box::new(r)))?;
        Ok(this)
    }

    /// Up what no foot walks, once, from standing to standing. "ladder": `rungs`, `rung` metres apart, off at the top onto what it leans on; `way="down"`. "mantle": onto a ledge `high` metres up, with a jump if it needs one. In its pieces: "hang" (jump up and hang, `seconds` in all), "pull_up" (from hanging onto it), "drop" (from hanging to the floor). "vault": at a run over a wall `high` and `deep`, from a run's first frame to its first frame. In a loop, on the spot: "ladder", "hang", "shimmy" (`way="left"` or "right"), "rope" and "cliff" (`way="down"`; `seed`: other holds).
    fn climb<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("climb", &["what", "way", "high", "deep", "rungs", "rung", "speed", "seconds", "wide", "start", "stop", "travel", "seed"], 1, &args.items, &kwargs)?;
        let what = b.string("what", "")?;
        word(&what, &["ladder", "mantle", "hang", "pull_up", "shimmy", "drop", "vault", "rope", "cliff"], "climb()")?;
        let how = match what.as_str() { "ladder" => How::Ladder, "mantle" => How::Mantle, "hang" => How::Hang, "pull_up" => How::PullUp, "shimmy" => How::Shimmy, "vault" => How::Vault, "rope" => How::Rope, "cliff" => How::Cliff, _ => How::Drop };
        let own: &[&str] = match how { How::Ladder => &["way", "rungs", "rung", "speed"], How::Shimmy => &["way", "high", "speed", "wide"], How::Rope => &["way", "speed"], How::Cliff => &["way", "speed", "seed"], How::Hang => &["high", "seconds", "wide"], How::Vault => &["high", "deep", "speed", "wide"], _ => &["high", "wide"] };
        only(&b, "climb", &what, &["way", "high", "deep", "rungs", "rung", "speed", "seconds", "wide", "seed"], own)?;
        let mut r = told(&b, how)?;
        let metres = |n: &str| -> anyhow::Result<Option<f64>> { let v = b.get(n).map(|_| b.f64(n, 0.)).transpose()?; if v.is_some_and(|v| v <= 0.02) { anyhow::bail!("climb() `{n}` is metres above zero") } Ok(v) };
        (r.wide, r.deep) = (metres("wide")?, metres("deep")?);
        if how == How::Ladder { (r.count, r.high) = (b.uint("rungs", 10, 1)?.min(400), metres("rung")?) } else { r.high = metres("high")? }
        if how == How::Cliff { r.count = b.uint("seed", 0, 0)?.min(9999) }
        if own.contains(&"way") {
            let ways: [&str; 2] = if matches!(how, How::Ladder | How::Rope | How::Cliff) { ["up", "down"] } else { ["left", "right"] };
            r.way = b.string("way", ways[0])?;
            word(&r.way, &ways, &format!("climb({what:?}) `way`"))?;
        }
        act(this, eval, Act::Roam(Box::new(r)))?;
        Ok(this)
    }

    /// In water, whose surface is at the chin of one who stands: round and round on the spot "tread", "crawl", "breast" and "under"; `speed` in m/s. Once: "dive" from an edge `high` metres over it, into "under". A fish has "cruise", "dart" and "hover".
    fn swim<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("swim", &["how", "speed", "seconds", "high", "start", "stop", "travel"], 1, &args.items, &kwargs)?;
        let how = b.string("how", "")?;
        word(&how, &["tread", "crawl", "breast", "under", "dive", "cruise", "dart", "hover"], "swim()")?;
        let own: &[&str] = match how.as_str() { "tread" => &["seconds"], "dive" => &["high", "start"], "hover" => &["seconds"], _ => &["speed", "travel"] };
        only(&b, "swim", &how, &["speed", "seconds", "high", "start", "stop", "travel"], own)?;
        let mut r = told(&b, How::Swim)?;
        r.high = b.get("high").map(|_| b.f64("high", 0.)).transpose()?.map(|v| v.max(0.));
        r.part = how;
        act(this, eval, Act::Roam(Box::new(r)))?;
        Ok(this)
    }

    /// In the air. Round and round on the spot: "hover", "forward" (`arms="back"` or "ahead"), "glide", "fall", "skydive", "parachute", and "flap" for a body with bones named wing…_l and wing…_r; `speed` in m/s, `bank` in degrees, its left side down above zero. Once: "take_off" from standing into "hover", `high` metres up, and "land" out of it, from as high as it is after a "take_off".
    fn fly<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("fly", &["how", "speed", "bank", "arms", "seconds", "high", "power", "start", "stop", "travel"], 1, &args.items, &kwargs)?;
        let how = b.string("how", "")?;
        word(&how, &["hover", "forward", "glide", "flap", "fall", "skydive", "parachute", "take_off", "land"], "fly()")?;
        let own: &[&str] = match how.as_str() { "hover" => &["seconds"], "forward" => &["speed", "bank", "arms", "seconds", "travel"], "glide" | "flap" => &["speed", "bank", "seconds", "travel"], "skydive" | "parachute" => &["bank", "seconds"], "fall" => &["seconds", "power"], "take_off" => &["high", "start"], _ => &["high", "stop"] };
        only(&b, "fly", &how, &["speed", "bank", "arms", "seconds", "high", "power", "start", "stop", "travel"], own)?;
        let mut r = told(&b, How::Fly)?;
        r.high = b.get("high").map(|_| b.f64("high", 1.)).transpose()?;
        if r.high.is_some_and(|v| v <= 0.) { anyhow::bail!("fly({how:?}) `high` is metres above zero") }
        r.bank = b.get("bank").map(|_| b.f64("bank", 0.)).transpose()?.filter(|v| *v != 0.);
        if r.bank.is_some_and(|v| v.abs() > 75.) { anyhow::bail!("fly({how:?}) `bank` is -75 to 75 degrees, its left side down above zero") }
        if b.get("arms").is_some() { r.way = b.string("arms", "")?; word(&r.way, &["back", "ahead"], "fly(\"forward\") `arms`")? }
        r.part = how;
        act(this, eval, Act::Roam(Box::new(r)))?;
        Ok(this)
    }
}

/// Says which of a call's words this kind of it does not have.
fn only(b: &Bound, call: &str, what: &str, all: &[&str], own: &[&str]) -> anyhow::Result<()> {
    let Some(n) = all.iter().find(|n| b.get(n).is_some() && !own.contains(n)) else { return Ok(()) };
    anyhow::bail!("{call}({what:?}) has no `{n}`; it takes {}", own.iter().map(|n| format!("`{n}`")).collect::<Vec<_>>().join(", "))
}
