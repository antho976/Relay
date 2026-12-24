//! `f.vehicle(..)` on a Figure in a recipe (`crate::vehicle`): bones, parts, points to hold on to, paint and clips in one call.

use crate::model::{solid as made, Op};
use crate::recipe::*;
use crate::star_figure::on;
use crate::starlib::*;
use crate::vehicle::{self, Piece, Spec};
use relay_mesh::math::Xf;
use starlark::environment::MethodsBuilder;
use starlark::eval::Evaluator;
use starlark::starlark_module;
use starlark::values::tuple::UnpackTuple;
use starlark::values::Value;
use starlark_map::small_map::SmallMap;

type Args<'v> = UnpackTuple<Value<'v>>;
type Kw<'v> = SmallMap<String, Value<'v>>;

fn spec(b: &Bound) -> anyhow::Result<Spec> {
    let name = b.string("kind", "car")?;
    let Some(k) = vehicle::KINDS.iter().find(|k| k.0 == name || k.2.contains(&name.as_str())) else {
        let all: Vec<&str> = vehicle::KINDS.iter().flat_map(|k| std::iter::once(k.0).chain(k.2.iter().copied())).collect();
        anyhow::bail!("no kind of vehicle named {name:?}{}. Kinds: {}", nearest(&name, &all).map(|n| format!("; did you mean {n:?}?")).unwrap_or_default(), vehicle::KINDS.iter().map(|k| k.0).collect::<Vec<_>>().join(", "));
    };
    let tris = b.uint("tris", k.1, 1)?;
    if !(4_000..=400_000).contains(&tris) { anyhow::bail!("{} is about how many triangles it gets, 4,000 to 400,000, not {tris}", b.what("tris")) }
    Ok(Spec { kind: k.0.into(), wrecked: false, seed: b.uint("seed", 1, 0)?.into(), tris })
}

#[starlark_module]
pub fn figure_vehicle(builder: &mut MethodsBuilder) {
    /// A vehicle.
    fn vehicle<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("vehicle", &["kind", "seed", "tris"], 1, &args.items, &kwargs)?;
        let s = spec(&b)?;
        let rig = vehicle::built(&s);
        on(this, eval, |f, span| {
            if f.base.is_some() || !f.bones.is_empty() { anyhow::bail!("vehicle() comes first: it makes the bones, and {} already has some", f.name) }
            let bone = |name: &str, parent: Option<&str>, at: Spot, rot: [f64; 3], socket: bool| BoneRecipe { name: name.into(), parent: parent.map(str::to_string), at, rot, socket, span: span.clone() };
            f.bones.push(bone("root", None, Spot::At([0.; 3]), [0.; 3], false));
            f.bones.extend(rig.bones.iter().map(|x| bone(&x.name, Some(&x.parent), Spot::At(x.at), [0.; 3], false)));
            f.bones.extend(rig.points.iter().map(|x| bone(&x.name, Some(&x.bone), Spot::At(x.at), x.rot, true)));
            for (i, (on, m, k)) in rig.parts.iter().enumerate() {
                if k.t.is_empty() { continue }
                let shape = made(Op::Vehicle(Piece { of: s.clone(), part: i as u16 }));
                let part = Part { shape, mat: m.name().into(), inside: None, xf: Xf::IDENTITY, grain: 0, uv: Uv::Box, uvscale: 1., wear_all: 0., offset: false, span: span.clone() };
                f.parts.push(Worn { part, on: None, bone: Some(on.clone()), hide: false, swing: None, bend: false, sink: 0., with: false, plumb: None });
            }
            Ok(())
        })?;
        Ok(this)
    }
}
