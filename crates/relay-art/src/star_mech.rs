//! `f.robot(...)`, `clip.robot(...)` and `forge.robot(...)`: robots ready made, read here and made in [`crate::mech`].

use crate::mech::{self, moves, paint, Piece, Robot};
use crate::forge::Thing;
use crate::recipe::*;
use crate::rig::polish::{How, Polish};
use crate::star_figure::{act, on, on_clip};
use crate::star_world::KitValue;
use crate::starlib::*;
use relay_mesh::math::Xf;
use starlark::environment::{GlobalsBuilder, MethodsBuilder};
use starlark::eval::Evaluator;
use starlark::starlark_module;
use starlark::values::tuple::UnpackTuple;
use starlark::values::{Heap, Value};
use starlark_map::small_map::SmallMap;

type Args<'v> = UnpackTuple<Value<'v>>;
type Kw<'v> = SmallMap<String, Value<'v>>;

fn within(b: &Bound, name: &str, usual: f64, lo: f64, hi: f64) -> anyhow::Result<f64> {
    let v = b.f64(name, usual)?;
    if (lo..=hi).contains(&v) { Ok(v) } else { anyhow::bail!("{} is from {lo} to {hi}, not {v}", b.what(name)) }
}

fn unknown(what: &str, said: &str, all: &[&str], near: &[&str]) -> anyhow::Error {
    anyhow::anyhow!("{what} {said:?}{}; there are {}", nearest(said, near).map(|n| format!(": did you mean {n:?}?")).unwrap_or_default(), all.join(", "))
}

/// The robot a call asks for, and not its paint.
fn robot(b: &Bound) -> anyhow::Result<Robot> {
    let name = b.string("kind", "")?;
    let all: Vec<&str> = mech::KINDS.iter().map(|k| k.name).collect();
    let near: Vec<&str> = mech::KINDS.iter().flat_map(|k| std::iter::once(k.name).chain(k.also.iter().copied())).collect();
    let k = mech::kind(&name).ok_or_else(|| unknown("robot() has no kind", &name, &all, &near))?;
    let number = match b.get("number") { Some(v) if v.unpack_str().is_none() => v.to_string(), _ => b.string("number", "07")? };
    if number.chars().count() > 4 { anyhow::bail!("{} is painted on its plates: at most 4 letters, not {number:?}", b.what("number")) }
    if !number.trim().is_empty() { crate::model::text::text(&number, 0.01, "sans", 1., 0.5, 0.11).map_err(|e| anyhow::anyhow!("{}: {e}", b.what("number")))?; }
    let legs = b.uint("legs", 8, 1)?;
    if b.get("legs").is_some() && k.name != "spider" { anyhow::bail!("{} is for a spider: a {} has the legs it has", b.what("legs"), k.name) }
    if ![4, 6, 8].contains(&legs) { anyhow::bail!("{} is 4, 6 or 8, not {legs}", b.what("legs")) }
    let least = mech::least(k.name);
    let tris = b.f64("tris", f64::from(k.tris))?;
    if tris < f64::from(least) { anyhow::bail!("{} is {least} at least for a {}: for fewer, done(lods=[.3]) thins the whole", b.what("tris"), k.name) }
    Ok(Robot { kind: k.name.into(), height: within(b, "height", k.height, k.height * 0.1, k.height * 10.)?, tris: tris.min(400_000.) as u32, number, legs })
}

fn hue<'v>(b: &Bound<'v>, name: &str, words: &[(&str, &str)], heap: Heap<'v>) -> anyhow::Result<Option<[f64; 3]>> {
    let Some(v) = b.get(name) else { return Ok(None) };
    let Some(s) = v.unpack_str().filter(|s| !s.starts_with('#')) else { return crate::star_tex::color(v, heap, &b.what(name)).map(Some) };
    let all: Vec<&str> = words.iter().map(|w| w.0).collect();
    words.iter().find(|w| w.0 == s).map(|w| crate::tex::mats::hex(w.1)).ok_or_else(|| anyhow::anyhow!("{} is a colour, \"#8a6b4f\", or one of {}, not {s:?}{}", b.what(name), all.join(", "), nearest(s, &all).map(|n| format!("; did you mean {n:?}?")).unwrap_or_default()))
}

#[starlark_module]
pub fn figure_robots(builder: &mut MethodsBuilder) {
    /// A robot made whole, bones, parts and paint: "drone", "spider", "humanoid" (Unreal's mannequin bones) or "mech". `height` in metres, `tris` about how many triangles, `paint`, `trim`, `mark` and `glow` colours or words, `wear` and `dirt` 0 to 1, `number` painted on it, `size` of its pictures; `legs` 4, 6 or 8 for a spider. clip.robot("walk") moves it.
    fn robot<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("robot", &["kind", "height", "paint", "trim", "mark", "glow", "wear", "dirt", "number", "legs", "tris", "size", "seed"], 1, &args.items, &kwargs)?;
        let r = robot(&b)?;
        let heap = eval.heap();
        // The trim and the marks that go with a paint, unless they are said.
        let words = |i: usize| -> Vec<(&'static str, &'static str)> { paint::COATS.iter().map(|c| (c.0, [c.1, c.2, c.3][i])).collect() };
        let said = b.get("paint").and_then(|v| v.unpack_str().map(str::to_string)).filter(|s| paint::COATS.iter().any(|c| c.0 == *s)).unwrap_or_else(|| match r.kind.as_str() { "drone" => "white", "spider" => "sand", "humanoid" => "grey", _ => "olive" }.into());
        let own = paint::COATS.iter().find(|c| c.0 == said).expect("one of them");
        let hex = |c: &str| crate::tex::mats::hex(c).expect("a colour of this file");
        let size = b.uint("size", 0, 0)?;
        if b.get("size").is_some() && ![256, 512, 1024, 2048, 4096].contains(&size) { anyhow::bail!("{} is 256, 512, 1024, 2048 or 4096, not {size}", b.what("size")) }
        let coat = paint::Coat {
            paint: hue(&b, "paint", &words(0), heap)?.unwrap_or_else(|| hex(own.1)),
            trim: hue(&b, "trim", &words(0), heap)?.unwrap_or_else(|| hex(own.2)),
            mark: hue(&b, "mark", &words(0), heap)?.unwrap_or_else(|| hex(own.3)),
            glow: hue(&b, "glow", &paint::GLOWS, heap)?.unwrap_or_else(|| hex(match r.kind.as_str() { "spider" => "#ff2d1c", "mech" => "#ff9a2a", _ => "#35d0ff" })),
            wear: within(&b, "wear", 0.35, 0., 1.)?,
            dirt: within(&b, "dirt", 0.35, 0., 1.)?,
            seed: b.uint("seed", 1, 0)?,
            size: b.get("size").map(|_| size),
        };
        let built = r.built();
        let stuffs = on(this, eval, |f, span| {
            if f.base.is_some() || !f.bones.is_empty() || !f.lumps.is_empty() { anyhow::bail!("robot() comes first: it makes the bones and the parts, and {} already has some", f.name) }
            f.bones = built.bones.iter().map(|b| BoneRecipe { name: b.name.clone(), parent: b.parent.clone(), at: Spot::At(b.at.map(f64::from)), rot: [0.; 3], socket: b.own, span: span.clone() }).collect();
            for (i, (bone, stuff, _)) in built.parts.iter().enumerate() {
                let shape = crate::model::solid(crate::model::Op::Forged(crate::forge::Forged { what: Thing::Robot(Box::new(Piece { robot: r.clone(), piece: i as u32 })), part: 0 }));
                let mat = if *stuff == mech::kit::Stuff::Glow { paint::glow(&coat) } else { stuff.name().into() };
                let part = Part { shape, mat, inside: None, xf: Xf::IDENTITY, grain: 0, uv: Uv::Box, uvscale: 1., wear_all: 0., offset: false, span: span.clone() };
                f.parts.push(Worn { part, on: None, bone: Some(bone.clone().unwrap_or_else(|| "auto".into())), hide: false, swing: None, bend: false, sink: 0., with: false, rides: false, plumb: None });
            }
            f.texture = Some(paint::texture(&r, &coat, span.clone()));
            Ok(paint::stuffs(&coat, &span))
        })?;
        let mut all = store(eval)?.stuffs.borrow_mut();
        for s in stuffs { if !all.iter().any(|a| a.name == s.name) { all.push(s) } }
        Ok(this)
    }
}

#[starlark_module]
pub fn clip_robots(builder: &mut MethodsBuilder) {
    /// What a robot() does: "idle", "walk" (a drone flies), "attack" or "shut_down". `speed` metres a second, on the spot for a game that moves it at that speed or `travel`ing; `seconds`, as long as it needs when left out; `much` how large its movements are. Idle and walk go round. Its rams follow whatever moves it.
    fn robot<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("robot", &["act", "speed", "seconds", "much", "travel"], 1, &args.items, &kwargs)?;
        let word = b.string("act", "")?;
        let all: Vec<&str> = moves::ACTS.iter().map(|a| a.0).collect();
        let near: Vec<&str> = moves::ACTS.iter().flat_map(|a| std::iter::once(a.0).chain(a.1.iter().copied())).collect();
        let what = moves::act(&word).ok_or_else(|| unknown("robot() does no", &word, &all, &near))?;
        if what != "walk" { for n in ["speed", "travel"] { if b.get(n).is_some() { anyhow::bail!("{} is for \"walk\", not {what:?}", b.what(n)) } } }
        let some = |n: &str, lo: f64, hi: f64| -> anyhow::Result<Option<f64>> { if b.get(n).is_none() { Ok(None) } else { within(&b, n, 1., lo, hi).map(Some) } };
        let ask = moves::Ask { speed: some("speed", 0.05, 60.)?, seconds: some("seconds", 0.2, 60.)?, much: within(&b, "much", 1., 0., 2.)?, travel: b.bool("travel", false)? };
        let moved = on_clip(this, eval, |f, i| {
            let r = f.parts.iter().find_map(|p| mech::of(&p.part.shape)).cloned().ok_or_else(|| anyhow::anyhow!("clip.robot() moves a robot: {} was not made by .robot(...)", f.name))?;
            let c = &mut f.clips[i];
            let ask = moves::Ask { seconds: ask.seconds.or(c.seconds), ..ask };
            let m = moves::moved(&r, what, &ask, c.fps);
            if c.acts.is_empty() || c.seconds.is_none() { (c.seconds, c.looped) = (Some(m.seconds), c.looped || m.looped && !ask.travel) }
            Ok(m)
        })?;
        for (bone, keys) in moved.keys {
            act(this, eval, Act::Key { bone, keys: keys.into_iter().map(|k| KeyAt { t: k.t, rot: k.rot, at: k.at, ease: Ease::Linear }).collect(), add: false })?;
        }
        for (name, at, long, bone) in moved.cues {
            act(this, eval, Act::Polish(Box::new(Polish { how: How::Cue, names: vec![name.into()], bones: vec![bone.into()], start: at, end: long.map(|l| at + l), ..Polish::default() })))?;
        }
        Ok(this)
    }
}

#[starlark_module]
pub fn robot_kits(builder: &mut GlobalsBuilder) {
    /// A robot standing still, a kit for an Asset: a.add(forge.robot("mech")), for one that is scrap or scenery. Materials: Armor, Trim, Frame, Steel, Rubber, Dark, Mark, Lens, Glass, Visor, Glow. For one that moves: Figure(..).robot(..).
    fn robot<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>) -> anyhow::Result<KitValue> {
        let b = bind("robot", &["kind", "height", "number", "legs", "tris"], 1, &args.items, &kwargs)?;
        let mut r = robot(&b)?;
        // Scenery keeps to what an asset may have, unless it is told how many.
        if b.get("tris").is_none() { r.tris = r.tris.min(120_000) }
        let there = r.built();
        let parts = mech::kit::STUFFS.iter().filter(|(s, _)| there.parts.iter().any(|p| p.1 == *s)).map(|(s, n)| (n.to_string(), crate::model::solid(crate::model::Op::Forged(crate::forge::Forged { what: Thing::Robot(Box::new(Piece { robot: r.clone(), piece: mech::WHOLE + *s as u32 })), part: 0 })))).collect();
        Ok(KitValue { parts, plumb: None })
    }
}
