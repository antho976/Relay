//! `f.hat(..)` in a recipe (`crate::forge::hat`).

use crate::forge::hat::{self, Hat};
use crate::model::{solid, Op};
use crate::recipe::{Part, Shape, Solid, Span, Spot, Uv, Worn};
use crate::star_forge::{one_of, within};
use crate::starlib::*;
use relay_mesh::math::Xf;
use starlark::values::ValueLike;

pub const WORDS: &[&str] = &["kind", "mat", "trim", "beads", "gem", "tall", "brim", "band", "tilt", "lean", "swags", "points", "gems", "front", "sides", "mats", "fine"];

pub fn hat(b: &Bound, on: Option<Shape>, whose: &str, span: &Span) -> anyhow::Result<Vec<Worn>> {
    let kind = one_of(b, "kind", "toque", hat::KINDS)?;
    let mut on = on.ok_or_else(|| anyhow::anyhow!("{whose} has no head yet: make the body before its hat"))?;
    // What it wears below does not change its head.
    if let Shape::Solid(s) = &mut on { if let Solid::Body(r) = &mut **s { r.parts.clear(); r.plates.clear(); r.gloves.clear(); r.clothes.clear() } }
    for w in ["points", "brim", "swags", "band", "tall"] {
        if b.get(w).is_some() && !hat::takes(&kind, w) { anyhow::bail!("{}: a {kind} has none", b.what(w)) }
    }
    let some = |n: &str, lo: f64, hi: f64| b.get(n).map(|_| within(b, n, 0., lo, hi)).transpose();
    let (points, swags) = (b.uint("points", 0, 0)?, b.uint("swags", 0, 0)?);
    if b.get("points").is_some() && !(3..=40).contains(&points) { anyhow::bail!("{} is 3 to 40, not {points}", b.what("points")) }
    if swags > 24 { anyhow::bail!("{} is at most 24, not {swags}", b.what("swags")) }
    let h = Hat {
        on, tall: some("tall", 0.02, 1.5)?, brim: some("brim", 0.01, 0.6)?, band: some("band", 0., 0.3)?, tilt: some("tilt", -30., 45.)?, lean: within(b, "lean", 0., -30., 30.)?,
        points, swags, gems: b.bool("gems", true)?, with: None, fine: within(b, "fine", 1., 0.3, 3.)?, part: 0, kind: kind.clone(),
    };
    let mat = b.string("mat", "")?;
    if mat.is_empty() { anyhow::bail!("hat() needs `mat`, the name of what it is of") }
    let trim = b.string("trim", &mat)?;
    let own = [mat.clone(), trim.clone(), b.string("beads", &trim)?, b.string("gem", "Gem")?];
    let has = [true, !hat::open(&kind) && hat::trimmed(&h), swags > 0, hat::open(&kind) && h.gems];
    let worn = |h: Hat, mat: String, with: bool| Worn {
        part: Part { shape: solid(Op::Hat(Box::new(h))), mat, inside: None, xf: Xf::at_rot([0.; 3], [0.; 3]), grain: 0, uv: Uv::Kept, uvscale: 1., wear_all: 0., offset: false, span: span.clone() },
        on: None::<Spot>, bone: Some("head".into()), hide: false, swing: None, bend: false, sink: 0., with, rides: false, plumb: None,
    };
    let mut all: Vec<Worn> = own.into_iter().zip(has).enumerate().filter(|(_, (_, has))| *has).map(|(i, (mat, _))| worn(Hat { part: i as u8, ..h.clone() }, mat, i > 0)).collect();
    // On its front, and at its sides.
    let mats = b.get("mats").map(starlark::values::dict::DictRef::from_value);
    for (word, places) in [("front", &[0u8][..]), ("sides", &[1, 2])] {
        let Some(v) = b.get(word) else { continue };
        let kit = v.downcast_ref::<crate::star_world::KitValue>().ok_or_else(|| anyhow::anyhow!("{} is a kit, such as forge.ornament(\"crest\", size=.12) or forge.tassel(), not {}", b.what(word), v.get_type()))?;
        for side in places {
            for (name, shape) in &kit.parts {
                let mat = match &mats { None => name.clone(), Some(None) => anyhow::bail!("{} is a dict from the kit's own names ({}) to yours", b.what("mats"), kit.names()), Some(Some(d)) => d.iter().find(|(k, _)| k.unpack_str() == Some(name)).and_then(|(_, v)| v.unpack_str().map(String::from)).unwrap_or_else(|| name.clone()) };
                // Drawn as a kit of its own: the head is measured, not the hat's other words.
                all.push(worn(Hat { with: Some((shape.clone(), *side)), ..h.clone() }, mat, true));
            }
        }
    }
    Ok(all)
}
