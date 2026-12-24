//! `forge.*` in a recipe (`crate::forge`): swords, what they hang in, and the fittings that hold things together.

use crate::forge::blade::{self, Scabbard, Sword};
use crate::forge::fasten::{self, Fasten};
use crate::forge::fit::{self, Fitting};
use crate::forge::{Forged, Thing};
use crate::model::{solid as made, Op};
use crate::star_solid::SolidValue;
use crate::star_world::KitValue;
use crate::starlib::*;
use starlark::environment::GlobalsBuilder;
use starlark::eval::Evaluator;
use starlark::starlark_module;
use starlark::values::tuple::UnpackTuple;
use starlark::values::{Value, ValueLike};
use starlark_map::small_map::SmallMap;

type Args<'v> = UnpackTuple<Value<'v>>;
type Kw<'v> = SmallMap<String, Value<'v>>;

pub(crate) fn kit(what: Thing) -> KitValue {
    let plumb = what.hangs();
    KitValue { parts: what.mats().into_iter().map(|(i, n)| (n.to_string(), made(Op::Forged(Forged { what: what.clone(), part: i })))).collect(), plumb }
}

fn one_of(b: &Bound, name: &str, usual: &str, all: &[&str]) -> anyhow::Result<String> {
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

#[starlark_module]
pub fn forges(builder: &mut GlobalsBuilder) {
    /// A sword or a knife as a cutler makes it, a kit for add(): "arming", "longsword", "greatsword", "falchion", "sabre", "rapier", "dagger" or "seax". Its origin is where the blade leaves the guard: point up +Z, flats to -Y and +Y, grip below. Materials: Blade, Steel, Grip, Wire, Brass.
    fn sword<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>) -> anyhow::Result<KitValue> {
        const N: &[&str] = &["kind", "long", "wide", "thick", "section", "taper", "point", "fuller", "curve", "ground", "guard", "across", "lean", "grip", "wrap", "pommel", "knob"];
        let b = bind("sword", N, 1, &args.items, &kwargs)?;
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
        let b = bind("scabbard", &["sword", "hang", "tilt", "belt", "drop", "holds"], 2, &args.items, &kwargs)?;
        let sword = match b.get("sword") {
            None => anyhow::bail!("scabbard() is made to a sword: scabbard(forge.sword(\"arming\"))"),
            Some(v) => match v.unpack_str() {
                Some(n) => blade::kind(n).ok_or_else(|| anyhow::anyhow!("no kind of sword named {n:?}. Kinds: {}", blade::KINDS.iter().map(|k| k.0).collect::<Vec<_>>().join(", ")))?,
                None => sword_of(v).ok_or_else(|| anyhow::anyhow!("{} is a forge.sword(..) or the name of a kind, not {v}", b.what("sword")))?,
            },
        };
        let c = Scabbard { sword, hang: one_of(&b, "hang", "hanger", blade::HANGS)?, tilt: within(&b, "tilt", 22., -80., 80.)?, belt: within(&b, "belt", 0.045, 0.01, 0.2)?, drop: within(&b, "drop", 0.075, 0., 0.5)?, holds: b.bool("holds", true)? };
        Ok(kit(Thing::Scabbard(Box::new(c))))
    }

    /// A hinge that turns on a pin, a kit of Iron and Brass (the pin): "strap" (a long tapered leaf with a spade end), "butt" (two plain leaves) or "leaf" (two pointed). The pin runs along X through z = 0; it lies on a wall that looks to -Y, the long leaf up, turned out by `open` degrees.
    fn hinge<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>) -> anyhow::Result<KitValue> {
        let b = bind("hinge", &["kind", "long", "wide", "thick", "open", "knuckles", "head"], 3, &args.items, &kwargs)?;
        let kind = one_of(&b, "kind", "strap", fit::HINGES)?;
        let [l, w] = match kind.as_str() { "strap" => [0.22, 0.042], "butt" => [0.035, 0.07], _ => [0.07, 0.055] };
        let (long, wide) = (within(&b, "long", l, 0.008, 3.)?, within(&b, "wide", w, 0.005, 1.)?);
        Ok(kit(Thing::Fitting(Fitting::Hinge { long, wide, thick: within(&b, "thick", (wide * 0.055).clamp(0.001, 0.008), 0.0004, 0.05)?, open: within(&b, "open", 0., 0., 180.)?, knuckles: within(&b, "knuckles", 5., 3., 9.)? as u32, head: one_of(&b, "head", if kind == "butt" { "slot" } else { "square" }, fit::HEADS)?, kind })))
    }

    /// A hasp over its staple, a kit of Iron and Brass: the hinged tongue comes down from `long` above, the staple stands through its slot at the origin, and a "padlock", a "pin" on a ring or "none" is through that. It lies on a wall that looks to -Y; `open`: degrees the tongue is lifted.
    fn hasp<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>) -> anyhow::Result<KitValue> {
        let b = bind("hasp", &["long", "wide", "lock", "open", "thick", "head"], 2, &args.items, &kwargs)?;
        let long = within(&b, "long", 0.075, 0.02, 1.)?;
        let wide = within(&b, "wide", long * 0.45, 0.008, 0.5)?;
        let open = within(&b, "open", 0., 0., 170.)?;
        let lock = one_of(&b, "lock", if open > 0. { "none" } else { "padlock" }, fit::LOCKS)?;
        if open > 0. && lock != "none" { anyhow::bail!("hasp(): with a {lock} through its staple it cannot be open: lock=\"none\", or leave open= out") }
        Ok(kit(Thing::Fitting(Fitting::Hasp { long, wide, thick: within(&b, "thick", (wide * 0.07).clamp(0.001, 0.008), 0.0004, 0.05)?, open, lock, head: one_of(&b, "head", "dome", fit::HEADS)? })))
    }

    /// A handle whose ends turn on pins in two eyes that are riveted on, a kit of Iron and Brass: "drop" (hangs), "ring", "bail" (a bow that stands up, over a lantern or a pail) or "bar" (fixed). `wide` is from eye to eye, `bar` the bar's radius; it lies on a wall that looks to -Y, lifted by `open` degrees.
    fn handle<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>) -> anyhow::Result<KitValue> {
        let b = bind("handle", &["kind", "wide", "bar", "open", "head"], 2, &args.items, &kwargs)?;
        let kind = one_of(&b, "kind", "drop", fit::HANDLES)?;
        let wide = within(&b, "wide", if kind == "ring" { 0.08 } else { 0.13 }, 0.015, 2.)?;
        Ok(kit(Thing::Fitting(Fitting::Handle { wide, bar: within(&b, "bar", (wide * 0.04).clamp(0.0012, 0.012), 0.0006, 0.05)?.min(wide * 0.12), open: within(&b, "open", 0., 0., 180.)?, head: one_of(&b, "head", "dome", fit::HEADS)?, kind })))
    }

    /// The plate round a keyhole, a kit of Iron and Brass: a shield with a raised rim and a hole a key goes through, round over a slot. It lies on a wall that looks to -Y; what is behind it should be dark.
    fn keyhole<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>) -> anyhow::Result<KitValue> {
        let b = bind("keyhole", &["wide", "tall", "thick", "head"], 2, &args.items, &kwargs)?;
        let wide = within(&b, "wide", 0.055, 0.008, 1.)?;
        Ok(kit(Thing::Fitting(Fitting::Keyhole { wide, tall: within(&b, "tall", wide * 1.5, 0.01, 1.5)?, thick: within(&b, "thick", (wide * 0.03).max(0.0008), 0.0003, 0.02)?, head: one_of(&b, "head", "square", fit::HEADS)? })))
    }

    /// Holds one solid to another it lies on, both where they are: "rivets", "nails" (hammered square), "screws" (slotted), "bolts", "roses", "studs", "stitches" or a "weld" along its foot. One in each corner of every face of `a` that lies on `b`, a little in from its edge, the rest evenly between them, `every` metres; a narrow band gets one row down its middle, and what would hold nothing is left out. `at`: only at these places. An error if the two do not touch.
    fn fasten<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<SolidValue> {
        let b = bind("fasten", &["a", "b", "kind", "every", "r", "inset", "at"], 3, &args.items, &kwargs)?;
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
