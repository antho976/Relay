//! `forge.*` in a recipe (`crate::forge`): swords, what they hang in, and the fittings that hold things together.

use crate::forge::blade::{self, Scabbard, Sword};
use crate::forge::{Forged, Thing};
use crate::model::{solid as made, Op};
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
    KitValue { parts: what.mats().into_iter().map(|(i, n)| (n, made(Op::Forged(Forged { what: what.clone(), part: i })))).collect(), plumb }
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
}
