//! `f.vehicle(..)` on a Figure in a recipe (`crate::vehicle`): bones, parts, points to hold on to, paint and clips in one call.

use crate::model::{solid as made, Op};
use crate::recipe::*;
use crate::star_figure::on;
use crate::starlib::*;
use crate::star_world::KitValue;
use crate::vehicle::{self, rig::M, Painted, Piece, Spec, State};
use relay_mesh::math::Xf;
use starlark::environment::{GlobalsBuilder, MethodsBuilder};
use starlark::eval::Evaluator;
use starlark::starlark_module;
use starlark::values::tuple::UnpackTuple;
use starlark::values::{Heap, Value};
use starlark_map::small_map::SmallMap;

type Args<'v> = UnpackTuple<Value<'v>>;
type Kw<'v> = SmallMap<String, Value<'v>>;

const WORDS: [&str; 8] = ["kind", "state", "color", "second", "seed", "tris", "texture", "clips"];

fn spec<'v>(b: &Bound<'v>, heap: Heap<'v>) -> anyhow::Result<Spec> {
    let name = b.string("kind", "car")?;
    let Some(k) = vehicle::KINDS.iter().find(|k| k.0 == name || k.2.contains(&name.as_str())) else {
        let all: Vec<&str> = vehicle::KINDS.iter().flat_map(|k| std::iter::once(k.0).chain(k.2.iter().copied())).collect();
        anyhow::bail!("no kind of vehicle named {name:?}{}. Kinds: {}", nearest(&name, &all).map(|n| format!("; did you mean {n:?}?")).unwrap_or_default(), vehicle::KINDS.iter().map(|k| k.0).collect::<Vec<_>>().join(", "));
    };
    let said = b.string("state", "clean")?;
    let names = vehicle::STATES.map(|s| s.0);
    let Some(state) = vehicle::STATES.iter().find(|s| s.0 == said).map(|s| s.1) else { anyhow::bail!("{} is one of {}, not {said:?}{}", b.what("state"), names.join(", "), nearest(&said, &names).map(|n| format!("; did you mean {n:?}?")).unwrap_or_default()) };
    let whole = |n: &str, usual: u32| -> anyhow::Result<u32> { let v = b.f64(n, usual.into())?; if v.fract() == 0. && (0. ..=1e9).contains(&v) { Ok(v as u32) } else { anyhow::bail!("{} is a whole number, not {v}", b.what(n)) } };
    let tris = whole("tris", vehicle::usual(k.0))?;
    if !(4_000..=400_000).contains(&tris) { anyhow::bail!("{} is about how many triangles it gets, 4000 to 400000, not {tris}", b.what("tris")) }
    let color = |n: &str| b.get(n).filter(|v| !v.is_none()).map(|v| crate::star_tex::color(v, heap, &b.what(n))).transpose();
    // `texture=2048` is its pictures' size and `texture=False` leaves it in plain colours.
    let pixels = match b.get("texture") { Some(v) if v.unpack_bool().is_some() => if v.unpack_bool() == Some(true) { 2048 } else { 0 }, _ => whole("texture", 2048)? };
    if pixels != 0 && !(256..=8192).contains(&pixels) || pixels != 0 && !pixels.is_power_of_two() { anyhow::bail!("{} is the size of its pictures, 256, 512, 1024, 2048, 4096 or 8192, or False for none; not {pixels}", b.what("texture")) }
    let look = Painted { state, paint: color("color")?, second: color("second")?, pixels };
    Ok(Spec { kind: k.0.into(), wrecked: state == State::Wrecked, seed: whole("seed", 1)?.into(), tris, look })
}

fn shape(s: &Spec, i: usize) -> Shape { made(Op::Vehicle(Piece { of: s.clone(), part: i as u16 })) }

#[starlark_module]
pub fn figure_vehicle(builder: &mut MethodsBuilder) {
    /// A vehicle whole: its parts, a bone for each that moves, points to hold on to, its paint and its clips.
    fn vehicle<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("vehicle", &WORDS, 1, &args.items, &kwargs)?;
        let s = spec(&b, eval.heap())?;
        let clips = b.bool("clips", !s.wrecked)?;
        let rig = vehicle::built(&s);
        on(this, eval, |f, span| {
            if f.base.is_some() || !f.bones.is_empty() { anyhow::bail!("vehicle() comes first: it makes the bones, and {} already has some", f.name) }
            let bone = |name: &str, parent: Option<&str>, at: Spot, rot: [f64; 3], socket: bool| BoneRecipe { name: name.into(), parent: parent.map(str::to_string), at, rot, socket, span: span.clone() };
            f.bones.push(bone("root", None, Spot::At([0.; 3]), [0.; 3], false));
            f.bones.extend(rig.bones.iter().map(|x| bone(&x.name, Some(&x.parent), Spot::At(x.at), [0.; 3], false)));
            f.bones.extend(rig.points.iter().map(|x| bone(&x.name, Some(&x.bone), Spot::At(x.at), x.rot, true)));
            for (i, (on, m, k)) in rig.parts.iter().enumerate() {
                if k.t.is_empty() { continue }
                let grain = u8::from(matches!(m, M::Wood | M::Deck));
                let part = Part { shape: shape(&s, i), mat: vehicle::coat::name(&s.kind, s.look.state, *m), inside: None, xf: Xf::IDENTITY, grain, uv: Uv::Box, uvscale: 1., wear_all: 0., offset: false, span: span.clone() };
                f.parts.push(Worn { part, on: None, bone: Some(on.clone()), hide: false, swing: None, bend: false, sink: 0., with: false, rides: false, plumb: None });
            }
            if clips { f.clips.extend(vehicle::moves::clips(&rig, &s.kind, span)) }
            // Smoother from farther off, unless done() says how.
            if f.done.is_none() { f.done = Some(Finish { ao: 0.1, sharp: 40., lods: vec![0.5, 0.2, 0.06], full: false, tris: None }) }
            Ok(())
        })?;
        Ok(this)
    }
}

#[starlark_module]
pub fn parked(builder: &mut GlobalsBuilder) {
    /// The same standing still, for an asset: `a.add(forge.vehicle("car"))`.
    fn vehicle<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<KitValue> {
        let b = bind("forge.vehicle", &WORDS[..7], 1, &args.items, &kwargs)?;
        let s = spec(&b, eval.heap())?;
        let rig = vehicle::built(&s);
        let parts = rig.parts.iter().enumerate().filter(|p| !p.1.2.t.is_empty()).map(|(i, p)| (vehicle::coat::name(&s.kind, s.look.state, p.1), shape(&s, i))).collect();
        Ok(KitValue { parts, plumb: None })
    }
}
