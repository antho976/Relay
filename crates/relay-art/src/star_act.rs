//! What a recipe says of hands that hold and bodies that act: more calls on `Figure` and on a clip,
//! noted here and done by [`crate::rig::holds`] and [`crate::rig::acting`].

use crate::recipe::*;
use crate::rig::grip::{kind, KINDS};
use crate::rig::hand::{side_of, READY};
use crate::rig::face::{Face, How as FaceHow, FEELINGS};
use crate::rig::grab::{Grab, Put};
use crate::rig::polish::{How, Polish};
use crate::rig::set::Ask as SetAsk;
use crate::rig::acting::{beast, Play, What, BLOCKS, DODGES, FALLS, GESTURES, STANCES, STRIKES, STYLES};
use crate::star_figure::{act, on, spot};
use crate::starlib::*;
use starlark::environment::MethodsBuilder;
use starlark::eval::Evaluator;
use starlark::starlark_module;
use starlark::values::tuple::UnpackTuple;
use starlark::values::Value;
use starlark_map::small_map::SmallMap;

type Args<'v> = UnpackTuple<Value<'v>>;
type Named<'v> = SmallMap<String, Value<'v>>;

/// A word of a list, or what it was probably meant to be.
pub fn word(w: &str, all: &[&str], what: &str) -> anyhow::Result<()> {
    if all.contains(&w) { return Ok(()) }
    anyhow::bail!("{what} is {}, not {w:?}{}", all.join(", "), crate::nearest(w, all).map(|n| format!("; did you mean {n}?")).unwrap_or_default())
}

fn hand_named(b: &Bound, name: &str) -> anyhow::Result<String> {
    let h = b.string(name, "hand_r")?;
    if side_of(&h).is_none() { anyhow::bail!("{} is \"hand_l\" or \"hand_r\", not {h:?}", b.what(name)) }
    Ok(h)
}

fn kind_of(b: &Bound) -> anyhow::Result<Option<crate::rig::grip::Kind>> {
    let Some(_) = b.get("kind") else { return Ok(None) };
    let k = b.string("kind", "")?;
    word(&k, &KINDS.map(|k| k.0), &b.what("kind"))?;
    Ok(kind(&k))
}

#[starlark_module]
pub fn figure_acts(builder: &mut MethodsBuilder) {
    /// A hand closed on what it holds, in every clip: its skin on the thing's own surface, finger by finger. `what`: a socket or a material; left out, all that hangs at this hand, which is brought into the palm. On what another hand holds, this one goes along: two hands on a hilt. `at`, `axis`: where on it and which way its handle goes, in the socket's axes. `kind`: "power", "pistol", "hook", "pinch", "tripod", "ball" or "flat"; found by its size and shape. `roll`: turned about the handle; `flip`: the other way up; `seat=False`: it stays where it is. `what` may be a gun of forge.gun(): the first hand has its trigger, the next its front. For other things, `trigger`: where the first finger's pad goes; `palm`: which way of it the palm looks.
    fn grip<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("grip", &["hand", "what", "at", "axis", "kind", "roll", "flip", "seat", "trigger", "palm"], 0, &args.items, &kwargs)?;
        let heap = eval.heap();
        let v3 = |n: &str| b.get(n).map(|_| b.v3(n, [0.; 3], heap)).transpose();
        let gun = b.get("what").and_then(crate::star_gun::gun_of);
        let mut h = HoldRecipe { hand: hand_named(&b, "hand")?, what: if gun.is_some() { None } else { b.get("what").map(|_| b.string("what", "")).transpose()? }, at: v3("at")?, axis: v3("axis")?, trigger: v3("trigger")?, palm: v3("palm")?, thumb: None, sight: None, kind: kind_of(&b)?, roll: b.f64("roll", 0.)?, flip: b.bool("flip", false)?, seat: b.bool("seat", true)?, pose: None, span: Span::default() };
        if h.axis.is_some_and(|a| a.iter().map(|x| x * x).sum::<f64>() < 1e-12) { anyhow::bail!("grip() `axis` is a way, such as (0, 0, 1)") }
        on(this, eval, |f, span| { if let Some(g) = &gun { crate::star_gun::held(g, f, &mut h)? } f.holds.push(HoldRecipe { span, ..h }); Ok(()) })?;
        Ok(this)
    }

    /// Every clip a player's character moves with, in one call: Idle, Walk, Run, both `ways` (8, 4 or 1) round, Walk_L, Run_BR .., all in step, _Start and _Stop, Turn_L90 .., Jump_Start, _Loop, _Land; and where each lies in a blend space, in the manifest. `walk`, `run`: metres a second (run=None for none); `stance`, `style`: how it holds itself; `name`: put before each; `root=True`: the loops travel too.
    fn locomotion<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("locomotion", &["walk", "run", "ways", "starts", "turns", "jump", "stance", "style", "name", "root", "seed"], 0, &args.items, &kwargs)?;
        let (_, style, stance) = manner(&b)?;
        let none = kwargs.iter().any(|k| k.0.as_str() == "run" && k.1.is_none());
        let a = SetAsk { name: b.string("name", "")?, walk: above(b.f64("walk", 1.4)?, "locomotion() `walk`")?, run: if none { None } else { Some(above(b.f64("run", 4.)?, "locomotion() `run`")?) }, ways: b.uint("ways", 8, 1)?, starts: b.bool("starts", true)?, turns: b.bool("turns", true)?, jump: b.bool("jump", true)?, style, stance, root: b.bool("root", false)?, seed: b.uint("seed", 1, 0)? as u64 };
        if ![1, 4, 8].contains(&a.ways) { anyhow::bail!("locomotion() `ways` is 8, 4 or 1") }
        if a.run.is_some_and(|r| r <= a.walk) { anyhow::bail!("locomotion() `run` is faster than its `walk`; run=None leaves it out") }
        on(this, eval, |f, span| {
            let (clips, at) = crate::rig::set::clips(&a, &span);
            if let Some(c) = clips.iter().find(|c| f.clips.iter().any(|o| o.name == c.name)) { anyhow::bail!("{} already has a clip named {}: give the set a name=\"Sword_\"", f.name, c.name) }
            f.clips.extend(clips);
            f.blend.push((a.name.clone(), at));
            Ok(())
        })?;
        Ok(this)
    }

    /// A face that can act: bones in its eyes (`mat`: what they are made of), and on a human() every ready face shape. Its acts then blink, look with the eyes first and show what is done to them by themselves.
    fn eyes<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("eyes", &["mat"], 0, &args.items, &kwargs)?;
        let mat = b.string("mat", "Eye")?;
        on(this, eval, |f, _| {
            if let Some(h) = &mut f.human { for s in crate::rig::human::head::SHAPES { if !h.shapes.iter().any(|x| x == s) { h.shapes.push(s.into()) } } }
            if let Some(h) = &mut f.beast { for s in crate::rig::beast::head::SHAPES { if !h.shapes.iter().any(|x| x == s) { h.shapes.push(s.into()) } } }
            f.eyes = Some(mat);
            Ok(())
        })?;
        Ok(this)
    }

    /// How a hand that holds nothing is in every clip: "relaxed", "open", "fist", "point", "claw", "flat", "salute", "hip", "thumb_up", "pray", "cup", "spread". `both`: the other too.
    fn hand<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("hand", &["hand", "pose", "both"], 2, &args.items, &kwargs)?;
        let (hand, pose) = (hand_named(&b, "hand")?, b.string("pose", "")?);
        word(&pose, &READY, "hand() `pose`")?;
        let mut all = vec![hand.clone()];
        if b.bool("both", false)? { all.extend(crate::rig::check::twin(&hand)) }
        on(this, eval, |f, span| {
            f.holds.extend(all.into_iter().map(|hand| HoldRecipe { hand, what: None, at: None, axis: None, trigger: None, palm: None, thumb: None, sight: None, kind: None, roll: 0., flip: false, seat: true, pose: Some(pose.clone()), span: span.clone() }));
            Ok(())
        })?;
        Ok(this)
    }
}

/// Which way: a word or degrees to its left.
fn way(b: &Bound, name: &str, or: Option<f64>) -> anyhow::Result<Option<f64>> {
    let Some(v) = b.get(name) else { return Ok(or) };
    let Some(w) = v.unpack_str() else { return Ok(Some(b.f64(name, 0.)?)) };
    const ALL: [(&str, f64); 8] = [("front", 0.), ("left", 90.), ("back", 180.), ("right", -90.), ("front_left", 45.), ("front_right", -45.), ("back_left", 135.), ("back_right", -135.)];
    word(w, &ALL.map(|a| a.0), &b.what(name))?;
    Ok(ALL.iter().find(|a| a.0 == w).map(|a| a.1))
}

/// Which way a walk goes, and its manner.
pub fn manner(b: &Bound) -> anyhow::Result<(f64, Option<String>, Option<String>)> {
    let style = b.get("style").map(|_| b.string("style", "")).transpose()?.filter(|s| !s.is_empty());
    if let Some(s) = &style { word(s, &STYLES[1..], &b.what("style"))? }
    let stance = b.get("stance").map(|_| b.string("stance", "")).transpose()?.filter(|s| !s.is_empty());
    if let Some(s) = &stance { word(s, &STANCES, &b.what("stance"))? }
    Ok((if b.takes("way") { way(b, "way", Some(0.))?.unwrap_or(0.) } else { 0. }, style, stance))
}

/// An act's own options and those that all of them take.
macro_rules! with { ($($n:literal),*) => { &[$($n,)* "seconds", "hold", "power", "stance", "style", "seed", "start"] } }

fn above(v: f64, what: &str) -> anyhow::Result<f64> {
    if v > 0. { Ok(v) } else { anyhow::bail!("{what} should be above zero, is {v}") }
}

/// What every act takes.
fn play(b: &Bound, what: What) -> anyhow::Result<Play> {
    let some = |n: &str| -> anyhow::Result<Option<String>> { b.get(n).map(|_| b.string(n, "")).transpose() };
    let (stance, style) = (some("stance")?, some("style")?);
    if let Some(s) = &stance { word(s, &STANCES, &b.what("stance"))? }
    if let Some(s) = &style { word(s, &STYLES, &b.what("style"))? }
    if b.get("start").is_some_and(|s| s.unpack_str().is_none()) { anyhow::bail!("{} is the name of the clip it begins from, \"Idle\"; acts follow each other as they are written", b.what("start")) }
    let seconds = b.get("seconds").map(|_| above(b.f64("seconds", 1.)?, &b.what("seconds"))).transpose()?;
    if seconds.is_some_and(|s| s > 600.) { anyhow::bail!("{} is up to 600", b.what("seconds")) }
    Ok(Play { what, seconds, hold: b.f64("hold", 0.)?.clamp(0., 600.), power: b.f64("power", 1.)?, stance, style, seed: b.uint("seed", 1, 0)? as u64, start: b.string("start", "")?, ..Play::default() })
}

fn side(b: &Bound, name: &str) -> anyhow::Result<Option<usize>> {
    b.get(name).map(|_| { let s = b.string(name, "")?; side_of(&s).ok_or_else(|| anyhow::anyhow!("{} is \"hand_l\" or \"hand_r\", not {s:?}", b.what(name))) }).transpose()
}

fn length(b: &Bound, name: &str) -> anyhow::Result<Option<f64>> { b.get(name).map(|_| b.f64(name, 0.)).transpose() }

/// An op on the clip as it is so far, with what they all take.
fn polish<'v>(this: Value<'v>, eval: &Evaluator<'v, '_, '_>, b: &Bound<'v>, how: How, within: (f64, f64), more: impl FnOnce(&mut Polish) -> anyhow::Result<()>) -> anyhow::Result<()> {
    let heap = eval.heap();
    let has = |n: &str| b.takes(n) && b.get(n).is_some();
    let bones = match has("bones").then(|| b.get("bones")).flatten() { None => Vec::new(), Some(v) => match v.unpack_str() { Some(s) => vec![s.to_string()], None => list(v, heap, &b.what("bones"))?.into_iter().map(|v| v.unpack_str().map(str::to_string).ok_or_else(|| anyhow::anyhow!("{} is bones' names", b.what("bones")))).collect::<Result<_, _>>()? } };
    let much = b.f64("much", 1.)?;
    if !(within.0..=within.1).contains(&much) { anyhow::bail!("{} is {} to {}, not {much}", b.what("much"), within.0, within.1) }
    let mut p = Polish { how, bones, much, start: if has("start") { b.f64("start", 0.)?.max(0.) } else { 0. }, end: if has("end") { length(b, "end")? } else { None }, fade: if has("fade") { b.f64("fade", 0.15)?.clamp(0., 60.) } else { 0.15 }, ..Polish::default() };
    more(&mut p)?;
    act(this, eval, Act::Polish(Box::new(p)))
}

/// Something its face does, with what they all take.
fn face<'v>(this: Value<'v>, eval: &Evaluator<'v, '_, '_>, b: &Bound<'v>, how: FaceHow, text: String, fade: f64, more: impl FnOnce(&mut Face) -> anyhow::Result<()>) -> anyhow::Result<Value<'v>> {
    let much = b.f64("much", 1.)?;
    if !(0. ..=5.).contains(&much) { anyhow::bail!("{} is 0 to 5, not {much}", b.what("much")) }
    let has = |n: &str| b.takes(n) && b.get(n).is_some();
    let (start, end) = (b.f64("start", 0.)?.max(0.), length(b, "end")?);
    if end.is_some_and(|e| e <= start) { anyhow::bail!("{} is after its `start`", b.what("end")) }
    let mut f = Face { how, text, start, end, fade: if has("fade") { b.f64("fade", fade)?.clamp(0., 60.) } else { fade }, much, seed: if has("seed") { b.uint("seed", 1, 0)? as u64 } else { 1 }, at: None, sounds: Vec::new() };
    more(&mut f)?;
    act(this, eval, Act::Face2(Box::new(f)))?;
    Ok(this)
}

#[starlark_module]
pub fn clip_acts(builder: &mut MethodsBuilder) {
    /// How it stands from here on: "relaxed", "attention", "sword", "two_handed", "shield", "fists", "aim", "hips", "crossed", "carry", "crouch", "bow", "shoulder". `style`: "sneak", "limp", "tired", "heavy", "proud", "scared", "drunk", "old", "elegant", "wounded", "cocky", "wary", "angry", "happy", "sad", "pushing", "wading", "balancing".
    fn stance<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("stance", &["name", "seconds", "hold", "style", "start"], 1, &args.items, &kwargs)?;
        let name = b.string("name", "")?;
        word(&name, &STANCES, "stance() `name`")?;
        let style = b.get("style").map(|_| b.string("style", "")).transpose()?;
        if let Some(s) = &style { word(s, &STYLES, "stance() `style`")? }
        let p = Play { what: What::Stance, kind: name, style, seconds: length(&b, "seconds")?, hold: b.f64("hold", 0.)?.clamp(0., 600.), start: b.string("start", "")?, ..Play::default() };
        act(this, eval, Act::Play(Box::new(p)))?;
        Ok(this)
    }

    /// Stands and lives for `seconds`: breath, weight moved over and back, looks about; other each `seed`, and it loops.
    fn idle<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("idle", with!(), 0, &args.items, &kwargs)?;
        act(this, eval, Act::Play(Box::new(play(&b, What::Idle)?)))?;
        Ok(this)
    }

    /// Looks at a place (`at`), or so many degrees to its left and `up`: head, then chest, and back after `hold`.
    fn look<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("look", with!("at", "way", "up"), 0, &args.items, &kwargs)?;
        let at = b.get("at").map(|v| spot(v, eval.heap(), "look() `at`")).transpose()?;
        if at.is_none() && b.get("way").is_none() && b.get("up").is_none() { anyhow::bail!("look() needs a place to look `at`, or a `way`, such as look(way=40)") }
        let p = Play { at, way: way(&b, "way", None)?, high: length(&b, "up")?, ..play(&b, What::Look)? };
        act(this, eval, Act::Play(Box::new(p)))?;
        Ok(this)
    }

    /// A blow, wound up, struck and settled; one after another is a combo. `kind`: "slash", "backhand", "overhead", "thrust", "rising", "jab", "punch", "hook", "uppercut", "kick", "roundhouse", "knee", "bash"; on four legs "bite", "pounce", "claw". `at`: what it hits; `far` and `high`: how a pounce goes, in metres; `hand`: with which; `power`: 0.3 to 2.
    fn strike<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("strike", with!("kind", "at", "hand", "far", "high"), 0, &args.items, &kwargs)?;
        let kind = b.string("kind", "slash")?;
        word(&kind, &[&STRIKES[..], &beast::STRIKES].concat(), "strike() `kind`")?;
        if kind != "pounce" { if let Some(n) = ["far", "high"].iter().find(|n| b.get(n).is_some()) { anyhow::bail!("strike() `{n}` is of a \"pounce\", in metres; {kind:?} has at= what it hits") } }
        let p = Play { kind, at: b.get("at").map(|v| spot(v, eval.heap(), "strike() `at`")).transpose()?, side: side(&b, "hand")?, far: length(&b, "far")?, high: length(&b, "high")?, ..play(&b, What::Strike)? };
        act(this, eval, Act::Play(Box::new(p)))?;
        Ok(this)
    }

    /// A blow taken: "high", "right", "left", "low" with a weapon, "arms", "shield". `hold`: how long it stays up.
    fn block<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("block", with!("kind"), 0, &args.items, &kwargs)?;
        let kind = b.string("kind", "")?;
        if !kind.is_empty() { word(&kind, &BLOCKS, "block() `kind`")? }
        let p = Play { kind, ..play(&b, What::Block)? };
        act(this, eval, Act::Play(Box::new(p)))?;
        Ok(this)
    }

    /// Out of the way: "hop", "step", "roll", "duck", "slip". `way`: "back", "left", .. or degrees to its left; `far`: metres.
    fn dodge<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("dodge", with!("kind", "way", "far"), 0, &args.items, &kwargs)?;
        let kind = b.string("kind", "hop")?;
        word(&kind, &DODGES, "dodge() `kind`")?;
        let p = Play { kind, way: way(&b, "way", None)?, far: length(&b, "far")?, ..play(&b, What::Dodge)? };
        act(this, eval, Act::Play(Box::new(p)))?;
        Ok(this)
    }

    /// Crouch, leap and land, in the air as long as gravity makes it. `high`: how far its body rises; `far`, `way`: over the ground. `part`: "start", "loop" or "land" alone, for a game that moves the body itself.
    fn jump<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("jump", with!("high", "far", "way", "part"), 0, &args.items, &kwargs)?;
        let part = b.string("part", "")?;
        if !part.is_empty() { word(&part, &["start", "loop", "land"], "jump() `part`")? }
        let high = b.get("high").map(|_| above(b.f64("high", 0.4)?, "jump() `high`")).transpose()?;
        let p = Play { kind: part, high, way: way(&b, "way", None)?, far: length(&b, "far")?, ..play(&b, What::Jump)? };
        act(this, eval, Act::Play(Box::new(p)))?;
        Ok(this)
    }

    /// Struck by a blow that comes from `way` ("front", "left", .. or degrees to its left): `power` below 0.7 is a flinch, 2 throws it two steps. `kind`: "body" or "head".
    fn hurt<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("hurt", with!("way", "kind", "far"), 0, &args.items, &kwargs)?;
        let kind = b.string("kind", "body")?;
        word(&kind, &["body", "head"], "hurt() `kind`")?;
        let p = Play { kind, way: way(&b, "way", Some(0.))?, far: length(&b, "far")?, ..play(&b, What::Hit)? };
        act(this, eval, Act::Play(Box::new(p)))?;
        Ok(this)
    }

    /// Falls dead: "back", "front", "side", "knees", and lies there for `hold`.
    fn fall<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("fall", with!("kind", "side"), 0, &args.items, &kwargs)?;
        let kind = b.string("kind", "back")?;
        word(&kind, &FALLS, "fall() `kind`")?;
        let p = Play { kind, side: side(&b, "side")?, ..play(&b, What::Fall)? };
        act(this, eval, Act::Play(Box::new(p)))?;
        Ok(this)
    }

    /// Something said or done with the hands: "wave", "point", "bow", "nod", "shake", "shrug", "cheer", "clap", "beckon", "salute", "pray", "talk", "think", "laugh", "cast", "throw", "pick", "place", "push", "pull", "drink", "stretch", "taunt", "shoot", "reload"; on four legs "howl", "roar", "sit", "lie", "shake_off", "sniff". `at`: what it points at, throws to or picks up; `count`: how often; `hold`: how long.
    fn gesture<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("gesture", with!("kind", "at", "hand", "way", "up", "count"), 1, &args.items, &kwargs)?;
        let kind = b.string("kind", "")?;
        word(&kind, &[&GESTURES[..], &beast::GESTURES].concat(), "gesture() `kind`")?;
        let p = Play { kind, at: b.get("at").map(|v| spot(v, eval.heap(), "gesture() `at`")).transpose()?, side: side(&b, "hand")?, way: way(&b, "way", None)?, high: length(&b, "up")?, count: b.uint("count", 1, 1)?.min(200), ..play(&b, What::Gesture)? };
        act(this, eval, Act::Play(Box::new(p)))?;
        Ok(this)
    }

    /// Nothing arrives at once: each joint down an arm, the neck or a tail (`bones`: where the chains begin) follows the one before it a little later and a little past. `much`: 1 as flesh, 2 as loose sleeves.
    fn overlap<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("overlap", &["much", "bones", "start", "end", "fade"], 0, &args.items, &kwargs)?;
        polish(this, eval, &b, How::Overlap, (0.05, 5.), |_| Ok(()))?;
        Ok(this)
    }

    /// A hand's way made a clean arc: its kinks rounded, its blows left where they land. `much`: 1 rounds what is quicker than a tenth of a second.
    fn arcs<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("arcs", &["much", "bones", "start", "end", "fade"], 0, &args.items, &kwargs)?;
        polish(this, eval, &b, How::Arcs, (0.05, 8.), |_| Ok(()))?;
        Ok(this)
    }

    /// Poses pushed further from what is round them in time: more wind-up, more follow-through, feet where they stood. 1.3 is a stage's, 1.6 a cartoon's, below 1 is calmer.
    fn exaggerate<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("exaggerate", &["much", "bones", "start", "end", "fade"], 1, &args.items, &kwargs)?;
        polish(this, eval, &b, How::Exaggerate, (0., 3.), |_| Ok(()))?;
        Ok(this)
    }

    /// A hold that is never dead: breath and small drift where the body is still, and nothing where it moves.
    fn alive<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("alive", &["much", "seed", "start", "end", "fade"], 0, &args.items, &kwargs)?;
        let seed = b.uint("seed", 1, 0)? as u64;
        polish(this, eval, &b, How::Alive, (0., 5.), |p| { p.seed = seed; Ok(()) })?;
        Ok(this)
    }

    /// Hit-stop: all of it nearly stops for `stop` seconds as a blow lands (`at`; its first hit when left out), and the clip is that much longer.
    fn beat<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("beat", &["at", "stop"], 0, &args.items, &kwargs)?;
        let (at, stop) = (length(&b, "at")?, b.f64("stop", 0.07)?);
        if !(0.01..=2.).contains(&stop) { anyhow::bail!("beat() `stop` is 0.01 to 2 seconds: .05 a slap, .07 a sword, .12 a hammer") }
        act(this, eval, Act::Polish(Box::new(Polish { how: How::Beat, at, seconds: stop, ..Polish::default() })))?;
        Ok(this)
    }

    /// A stretch of the clip slow at its start ("in"), its end ("out") or "both", in the same time.
    fn ease<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("ease", &["how", "start", "end", "much"], 0, &args.items, &kwargs)?;
        let how = b.string("how", "both")?;
        word(&how, &["in", "out", "both"], "ease() `how`")?;
        polish(this, eval, &b, How::Ease, (0., 1.), |p| { p.names = vec![how]; Ok(()) })?;
        Ok(this)
    }

    /// A pose of an earlier clip (the one `at` a time of it) held over this one, on `bones` and what hangs on them: a pose library is a clip or a file's, brought in with use().
    fn copy<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("copy", &["clip", "at", "bones", "start", "end", "fade", "much"], 1, &args.items, &kwargs)?;
        let (name, at) = (b.string("clip", "")?, length(&b, "at")?);
        polish(this, eval, &b, How::Copy, (0., 1.), |p| { p.names = vec![name]; p.at = at; Ok(()) })?;
        Ok(this)
    }

    /// A clip between two earlier ones, so `much` of the second: their feet are brought in step first, so a walk and a run make a jog.
    fn blend<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("blend", &["first", "second", "much"], 2, &args.items, &kwargs)?;
        let names = vec![b.string("first", "")?, b.string("second", "")?];
        polish(this, eval, &b, How::Blend, (0., 1.), |p| { if b.get("much").is_none() { p.much = 0.5 } p.names = names.clone(); Ok(()) })?;
        Ok(this)
    }

    /// An earlier clip after this one: put down where this one ends and facing as it does, led over in `fade` seconds; a foot that must stand elsewhere steps there. One that loops on its spot, an idle or a guard, is only led into, and this clip ends as that one begins, for the game to go on with it: `whole=True` plays it through.
    fn then<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("then", &["clip", "fade", "whole"], 1, &args.items, &kwargs)?;
        let (name, fade, whole) = (b.string("clip", "")?, b.f64("fade", 0.3)?, b.bool("whole", false)?);
        if !(0. ..=10.).contains(&fade) { anyhow::bail!("then() `fade` is 0 to 10 seconds") }
        act(this, eval, Act::Polish(Box::new(Polish { how: How::Then, names: vec![name], fade, much: if whole { 1. } else { 0. }, ..Polish::default() })))?;
        Ok(this)
    }

    /// A hand takes something: `what` stands in `scene()` or hangs on a bone. It goes there open and palm first, has it at `start`, each finger's skin on its surface, and lets go at `end`. Left as it is, the hand stays on it (a rail, a handle); `to=[(t, (x, y, z)), ..]` puts its middle there, with (rx, ry, rz) turned so; `carry=True` takes it where the arm goes. Both hands may have one thing, and one that takes it before the other's `end` is given it. The rest as `f.grip()`; `reach`, `leave`: seconds there and back.
    fn grip<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("grip", &["hand", "what", "start", "end", "to", "carry", "at", "axis", "kind", "roll", "flip", "reach", "leave"], 2, &args.items, &kwargs)?;
        let heap = eval.heap();
        let v3 = |n: &str| b.get(n).map(|_| b.v3(n, [0.; 3], heap)).transpose();
        let mut to: Vec<Put> = Vec::new();
        for k in b.get("to").map(|v| list(v, heap, "grip() `to`")).transpose()?.unwrap_or_default() {
            let k = list(k, heap, "each of grip() `to`")?;
            if !(2..=3).contains(&k.len()) { anyhow::bail!("each of grip() `to` is (time, (x, y, z)), and (rx, ry, rz) when it is turned") }
            let p = |v: Value<'v>| -> anyhow::Result<[f64; 3]> { vecn(v, heap, "a place of grip() `to`") };
            to.push((num(k[0], "a time of grip() `to`")?, p(k[1])?, k.get(2).map(|v| p(*v)).transpose()?));
        }
        let g = Grab { hand: hand_named(&b, "hand")?, what: b.string("what", "")?, pose: None, at: v3("at")?, axis: v3("axis")?, kind: kind_of(&b)?, roll: b.f64("roll", 0.)?, flip: b.bool("flip", false)?, start: b.f64("start", 0.)?.max(0.), end: length(&b, "end")?, reach: b.get("reach").map(|_| above(b.f64("reach", 0.5)?, "grip() `reach`")).transpose()?, leave: b.get("leave").map(|_| above(b.f64("leave", 0.5)?, "grip() `leave`")).transpose()?, carry: b.bool("carry", false)?, to, much: 1. };
        if g.axis.is_some_and(|a| a.iter().map(|x| x * x).sum::<f64>() < 1e-12) { anyhow::bail!("grip() `axis` is a way, such as (0, 0, 1)") }
        act(this, eval, Act::Grab(Box::new(g)))?;
        Ok(this)
    }

    /// A hand's fingers in a pose for a while: "fist", "open", "point" and the rest that `f.hand()` has, from `start` to `end`, with `fade` seconds each way.
    fn hand<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("hand", &["hand", "pose", "start", "end", "fade", "much", "both"], 2, &args.items, &kwargs)?;
        let (hand, pose) = (hand_named(&b, "hand")?, b.string("pose", "")?);
        word(&pose, &READY, "hand() `pose`")?;
        let mut all = vec![hand.clone()];
        if b.bool("both", false)? { all.extend(crate::rig::check::twin(&hand)) }
        let g = Grab { pose: Some(pose), start: b.f64("start", 0.)?.max(0.), end: length(&b, "end")?, reach: b.get("fade").map(|_| above(b.f64("fade", 0.18)?, "hand() `fade`")).transpose()?, much: b.f64("much", 1.)?.clamp(0., 1.), ..Grab::default() };
        for hand in all { act(this, eval, Act::Grab(Box::new(Grab { hand, ..g.clone() })))? }
        Ok(this)
    }

    /// A feeling on its face from `start` to `end`: "joy", "smile", "smirk", "sad", "anger", "fear", "surprise", "disgust", "pain", "effort", "doubt", "tired".
    fn express<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("express", &["feeling", "start", "end", "much", "fade", "seed"], 1, &args.items, &kwargs)?;
        let name = b.string("feeling", "")?;
        word(&name, &FEELINGS.map(|f| f.0), "express() `feeling`")?;
        face(this, eval, &b, FaceHow::Express, name, 0.25, |_| Ok(()))
    }

    /// Its mouth says a text, in the time that takes or by `end`; the head nods to words said hard (CAPITALS are). `sounds=[(0, "HH"), (.08, "AH"), ..]`: what a voice was found to say and when, in place of a guess.
    fn say<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("say", &["text", "start", "end", "much", "sounds"], 0, &args.items, &kwargs)?;
        let text = b.string("text", "")?;
        let heap = eval.heap();
        let mut sounds: Vec<(f64, String)> = Vec::new();
        for k in b.get("sounds").map(|v| list(v, heap, "say() `sounds`")).transpose()?.unwrap_or_default() {
            let k = list(k, heap, "each of say() `sounds`")?;
            let (Some(t), Some(s)) = (k.first(), k.get(1).and_then(|s| s.unpack_str())) else { anyhow::bail!("each of say() `sounds` is (time, \"AA\")") };
            if crate::rig::face::sound(s).is_none() { anyhow::bail!("say() has no mouth for the sound {s:?}: use the ARPAbet, such as \"AA\", \"M\", \"SH\"") }
            sounds.push((num(*t, "a time of say() `sounds`")?, s.to_string()));
        }
        sounds.sort_by(|a, b| a.0.total_cmp(&b.0));
        if text.trim().is_empty() && sounds.is_empty() { anyhow::bail!("say() needs a text, such as say(\"Hold the gate!\"), or `sounds`") }
        if text.len() > 5000 { anyhow::bail!("say() takes up to 5000 letters a call") }
        face(this, eval, &b, FaceHow::Say, text, 0.1, |f| { f.sounds = sounds; Ok(()) })
    }

    /// Blinks by themselves, some seventeen a minute times `much`, other ones each `seed`. Acts do so already.
    fn blink<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("blink", &["start", "end", "much", "seed"], 0, &args.items, &kwargs)?;
        face(this, eval, &b, FaceHow::Blink, String::new(), 0.1, |_| Ok(()))
    }

    /// Its eyes on a place or a bone (`at`), as far as eyes go; with no `at` they go where the head is about to. They need `f.eyes()`.
    fn eyes<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("eyes", &["at", "start", "end", "much", "fade", "seed"], 0, &args.items, &kwargs)?;
        let at = b.get("at").map(|v| spot(v, eval.heap(), "eyes() `at`")).transpose()?;
        face(this, eval, &b, FaceHow::Eyes, String::new(), 0.1, |f| { f.at = at; Ok(()) })
    }

    /// Something the game is told at a moment: a sound, an effect, a window (`long` seconds). Feet that land and blows that hit say so by themselves.
    fn cue<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("cue", &["name", "at", "long", "bone"], 2, &args.items, &kwargs)?;
        let (name, at, long) = (b.string("name", "")?, b.f64("at", 0.)?, length(&b, "long")?);
        if name.is_empty() || name.len() > 60 { anyhow::bail!("cue() needs a short name, such as cue(\"swing\", .2)") }
        if at < 0. || long.is_some_and(|l| l <= 0.) { anyhow::bail!("cue() is `at` a time of the clip, for `long` seconds or a moment") }
        let bones = b.get("bone").map(|_| b.string("bone", "")).transpose()?.into_iter().collect();
        act(this, eval, Act::Polish(Box::new(Polish { how: How::Cue, names: vec![name], bones, start: at, end: long.map(|l| at + l), ..Polish::default() })))?;
        Ok(this)
    }
}
