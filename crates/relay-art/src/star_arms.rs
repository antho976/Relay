//! `forge.axe(..)` and its kin in a recipe (`crate::forge::arms`): weapons as kits, what they are painted with, where hands
//! hold them, and the bones of those that move.

use crate::forge::arms::{self, Arm, Make, ROOT};
use crate::forge::Thing;
use crate::model::Op;
use crate::ornament::{rank, Design};
use crate::recipe::{Act, BoneRecipe, ClipRecipe, Ease, HoldRecipe, KeyAt, NoSpan, Part, Shape, Solid, Spot, Worn};
use crate::star_forge::{kit, within};
use crate::star_tex::{color, MatValue};
use crate::star_world::KitValue;
use crate::starlib::*;
use crate::tex::field::{Field, Kind, Pattern};
use crate::tex::mats::{self, Look};
use crate::tex::stuff::Stuff;
use crate::tex::{orn, Layer, Mat, Paint, Rgb};
use relay_mesh::math::{Xf, V3};
use starlark::collections::SmallMap;
use starlark::environment::GlobalsBuilder;
use starlark::eval::Evaluator;
use starlark::starlark_module;
use starlark::values::dict::AllocDict;
use starlark::values::tuple::UnpackTuple;
use starlark::values::{Heap, Value, ValueLike};

type Args<'v> = UnpackTuple<Value<'v>>;
type Kw<'v> = SmallMap<String, Value<'v>>;

fn one_of(b: &Bound, name: &str, usual: &str, all: &[&str]) -> anyhow::Result<String> {
    let v = b.string(name, usual)?;
    if all.contains(&v.as_str()) { return Ok(v) }
    anyhow::bail!("{} is one of {}, not {v:?}{}", b.what(name), all.join(", "), nearest(&v, all).map(|n| format!("; did you mean {n:?}?")).unwrap_or_default())
}

/// A weapon as a call asks for it, by its table.
fn asked<'v>(weapon: &'static str, names: &'static [&'static str], args: &Args<'v>, kwargs: &Kw<'v>) -> anyhow::Result<KitValue> {
    let t = arms::table(weapon);
    let b = bind(weapon, names, 0, &args.items, kwargs)?;
    let kind = b.string("kind", t.sorts[0].name)?;
    let Some(mut a) = arms::arm(weapon, &kind) else {
        let all: Vec<&str> = t.sorts.iter().flat_map(|s| std::iter::once(s.name).chain(s.also.iter().copied())).collect();
        anyhow::bail!("no kind of {weapon} named {kind:?}{}. Kinds: {}", nearest(&kind, &all).map(|n| format!("; did you mean {n:?}?")).unwrap_or_default(), t.sorts.iter().map(|s| s.name).collect::<Vec<_>>().join(", "));
    };
    a.dress = one_of(&b, "dress", "plain", arms::DRESS)?;
    a.detail = within(&b, "detail", 1., 0.1, 4.)?;
    for (n, lo, hi) in t.nums { let v = within(&b, n, a.nums[*n], *lo, *hi)?; a.nums.insert(n.to_string(), v); }
    for (n, all) in t.words { let v = one_of(&b, n, &a.words[*n], all)?; a.words.insert(n.to_string(), v); }
    Ok(kit(Thing::Arm(Box::new(a))))
}

/// The weapon a kit was made as, and where the kit has been moved to since.
fn arm_of(v: Value, what: &str) -> anyhow::Result<(Arm, Xf)> {
    fn find(s: &Shape) -> Option<(Arm, Xf)> {
        let Shape::Solid(s) = s else { return None };
        match &**s {
            Solid::Model(o) => match &**o { Op::Forged(f) => match &f.what { Thing::Arm(a) => Some(((**a).clone(), Xf::IDENTITY)), _ => None }, _ => None },
            Solid::Moved { of, xf } => find(of).map(|(a, x)| (a, xf.then_after(&x))),
            _ => None,
        }
    }
    v.downcast_ref::<KitValue>().and_then(|k| k.parts.iter().find_map(|p| find(&p.1))).ok_or_else(|| anyhow::anyhow!("{what} takes a weapon such as forge.axe(\"bearded\"), not {v}"))
}

fn joint<'a>(m: &'a Make, name: &str, what: &str) -> anyhow::Result<&'a arms::Joint> {
    m.joints.iter().find(|j| j.name == name).ok_or_else(|| if m.joints.is_empty() { anyhow::anyhow!("{what}: nothing on it moves") } else { let all: Vec<&str> = m.joints.iter().map(|j| j.name).collect(); anyhow::anyhow!("{what}: it has no moving part {name:?}{}; it has {}", nearest(name, &all).map(|n| format!("; did you mean {n:?}?")).unwrap_or_default(), all.join(", ")) })
}

const TRIMS: &[(&str, &str, &str, f64)] = &[("brass", "brass", "#c49a45", 0.26), ("gold", "gold", "#e2b55c", 0.22), ("silver", "steel", "#d9d7d0", 0.24), ("bronze", "bronze", "#a9743f", 0.32), ("copper", "copper", "#c9774f", 0.30), ("iron", "iron", "#6d6a66", 0.45), ("steel", "steel", "#b9bcc0", 0.28)];
const FIELDS: &[&str] = &["plain", "halves", "quarters", "cross", "chevron", "bands", "rays"];

fn hexed(c: &str) -> Rgb { mats::hex(c).expect("a colour of this file") }

/// What is cut into steel with gold let in: its ground eaten away and dark, what is drawn left standing.
fn etched(design: Design, tone: Rgb, rough: f64, bare: bool) -> Vec<Layer> {
    let line = design.line;
    let of = Box::new(orn::Set { design, place: orn::Place::Panels });
    let is = |is| Field::Ornament { of: of.clone(), is };
    let ground = Layer { color: Some(Paint::Ramp(Field::noise(Kind::Fbm, line * 5., 47), vec![[0.030, 0.027, 0.024], tone.map(|x| x * 0.14)])), rough: Some(Field::Num(0.62)), metal: Some(Field::Num(0.55)), height: Some(Field::Num(-0.00028)), mask: Some(is(orn::Is::Ground) * is(orn::Is::Mask).turned()), ..Default::default() };
    // Let into bright steel, or on a ground bitten dark.
    let mut v = if bare { Vec::new() } else { vec![ground] };
    v.extend([
        Layer { color: Some(Paint::One([0.62; 3])), mask: Some(is(orn::Is::Off).step(line * 0.9, -line * 0.1)), multiply: true, ..Default::default() },
        Layer { color: Some(Paint::Ramp(is(orn::Is::Crest).step(0., 0.35), vec![tone.map(|x| x * 0.42), tone])), rough: Some(Field::noise(Kind::Fbm, line * 6., 31) * 0.14 + Field::Num(rough)), metal: Some(Field::Num(1.)), height: Some(is(orn::Is::Crest) * (line * 0.12)), mask: Some(is(orn::Is::Mask)), ..Default::default() },
    ]);
    v
}

/// What damp has left on plain steel: thin brown film in its corners, nearly black where it is thickest and orange only at its rim.
fn stains(much: f64, seed: u32) -> Vec<Layer> {
    let cloud = |size: f64, k: u32| Field::Noise(Pattern { octaves: 0, rough: 0.72, warp: 0.3, seed: seed * 7 + k, ..Pattern::new(Kind::Fbm, size) });
    let at = cloud(0.030, 1) + Field::Cavity(0.010) * 0.22 + (cloud(0.004, 2) - Field::Num(0.5)) * 0.42 - Field::Edge(0.004) * 0.10;
    let cut = 0.90 - 0.30 * much;
    vec![
        Layer { color: Some(Paint::One([0.66, 0.54, 0.44])), multiply: true, rough: Some(Field::Num(0.55)), mask: Some(at.clone().step(cut - 0.14, cut + 0.01) * 0.7), ..Default::default() },
        Layer { color: Some(Paint::Ramp(at.clone().step(cut + 0.01, cut + 0.10), vec![hexed("#6a4029"), hexed("#442a1d"), hexed("#291a14"), hexed("#1d1310")])), rough: Some(Field::Num(0.84)), metal: Some(Field::Num(0.15)), height: Some(Field::Num(0.00002)), mask: Some(at.step(cut, cut + 0.035) * 0.92), ..Default::default() },
    ]
}

/// Where on it a place is, in metres, however it is carried (`arms::Make::lies`).
fn lies(which: &str) -> Field { (Field::mark(which) - Field::Num(0.5)) * f64::from(arms::LIES) }

/// Boards that lie side by side: a thin gap every `wide` across x, never quite straight, its edges broken. Painted ones have lost their paint
/// here and there, and `under` is what is seen there.
fn boards(wide: f64, under: Vec<Layer>, near: Field, salt: u32) -> Vec<Layer> {
    let x = lies("lay.u") + (Field::noise(Kind::Fbm, 0.09, 61) - Field::Num(0.5)) * 0.0024;
    let gap = |a: f64, b: f64| Field::Wave { of: Box::new(x.clone()), period: wide }.step(a, b);
    let mut v = Vec::new();
    let painted = !under.is_empty();
    if painted {
        let torn = |size: f64, k: u32| Field::Noise(Pattern { octaves: 6, rough: 0.68, warp: 0.4, seed: 62 + 17 * salt + k, ..Pattern::new(Kind::Fbm, size) });
        // Most of it is gone at the rim and round the boss, a little more along a seam than beside it. No finer than a point of the picture
        // on a big shield, and an edge as wide as one: else it goes in steps.
        let at = torn(0.060, 0) + (torn(0.30, 1) - Field::Num(0.5)) * 0.55 + near * 0.28 - Field::Num(0.14) - Field::Wave { of: Box::new(x.clone()), period: wide } * 0.16;
        let gone = at.clone().step(0.628, 0.650);
        // Its broken edge is pale and dull and stands up a little; the bare wood lies under it, in its shadow there.
        v.push(Layer { color: Some(Paint::One([1.20, 1.18, 1.12])), multiply: true, rough: Some(Field::Num(0.64)), height: Some(Field::Num(0.00018)), mask: Some(at.clone().step(0.600, 0.622) * 0.8), ..Default::default() });
        v.extend(under.into_iter().map(|l| Layer { mask: Some(match l.mask { Some(m) => m * gone.clone(), None => gone.clone() }), ..l }));
        v.push(Layer { height: Some(Field::Num(-0.00045)), mask: Some(gone.clone()), ..Default::default() });
        v.push(Layer { color: Some(Paint::One([0.50, 0.45, 0.41])), multiply: true, mask: Some(gone * at.step(0.700, 0.655) * 0.75), ..Default::default() });
    }
    v.push(Layer { color: Some(Paint::One([0.10, 0.08, 0.065])), multiply: true, height: Some(Field::Num(-0.0013)), mask: Some(gap(0.0150, 0.0060) * if painted { 0.72 } else { 0.92 }), ..Default::default() });
    v
}

/// Lines round the middle, as a plate has that was turned and polished on a wheel: the same all the way round, so that they have no beginning.
fn turned() -> Layer {
    let r = (lies("lay.u") * lies("lay.u") + lies("lay.v") * lies("lay.v")).pow(0.5);
    let ring = |period: f64, k: u32| (Field::Wave { of: Box::new(r.clone() + Field::Num(f64::from(k) * 0.00037)), period } - Field::Num(0.5)) * (Field::noise(Kind::Fbm, 0.03 + 0.01 * f64::from(k), 80 + k) * 1.4);
    let all = ring(0.00093, 1) * 0.35 + ring(0.00151, 2) * 0.5 + ring(0.00263, 3) * 0.6 + ring(0.0047, 4) * 0.6 + ring(0.0113, 5) * 0.5;
    Layer { color: Some(Paint::Ramp(all.clone() * 0.5 + Field::Num(0.5), vec![[0.74, 0.74, 0.75], [1., 1., 1.]])), multiply: true, height: Some(all * 0.000014), mask: Some(Field::Num(1.)), ..Default::default() }
}

/// What swords have done to a shield: cuts across it, each a gouge with pale wood in it. In metres from its middle.
fn cuts(w: f64, h: f64, seed: u32) -> Vec<Layer> {
    let (x, z) = (lies("lay.u"), lies("lay.v"));
    let odd = |i: u32, k: u32| f64::from((i * 73 + k * 151 + seed * 31) % 101) / 101.;
    let one = |i: u32| -> Field {
        let g = (odd(i, 1) * 1.5 + 0.35) * if i.is_multiple_of(2) { 1. } else { -1. };
        let (s, c) = g.sin_cos();
        // Nearer its rim than its middle, where blows land.
        let t = std::f64::consts::TAU * (f64::from(i) * 0.618 + odd(1, 5));
        let (px, pz) = (t.cos() * w * 0.5 * (0.50 + 0.36 * odd(i, 2)), t.sin() * h * 0.5 * (0.46 + 0.30 * odd(i, 3)));
        let (dx, dz) = (x.clone() - Field::Num(px), z.clone() - Field::Num(pz));
        let (on, off) = (dx.clone() * c + dz.clone() * s, dx * -s + dz * c);
        let long = 0.030 + 0.045 * odd(i, 4);
        // Broad in its middle, nothing at its ends.
        let end = (on.clone().max(on * -1.) * (1. / long)).step(1., 0.2);
        (off.clone().max(off * -1.) - end.clone() * 0.0016).step(0.0005, -0.0008) * end.step(0.02, 0.1)
    };
    let all = (1..7).fold(one(0), |f, i| f.max(one(i)));
    vec![Layer { color: Some(Paint::Ramp(Field::noise(Kind::Fbm, 0.006, 71), vec![hexed("#5b432b"), hexed("#a98a60")])), rough: Some(Field::Num(0.82)), metal: Some(Field::Num(0.)), height: Some(Field::Num(-0.0011)), mask: Some(all), ..Default::default() }]
}

/// A tone of its own for each board, 0 to 1.
fn planks(wide: f64, across: f64) -> Field {
    let tone = |i: i32| f64::from((i * 37 + 1100) % 23) / 22.;
    let n = (across / 2. / wide).ceil() as i32;
    (-n..=n).fold(Field::Num(tone(-n - 1)), |f, i| { let at = f64::from(i) * wide; f + lies("lay.u").step(at - 0.002, at + 0.002) * (tone(i) - tone(i - 1)) })
}

/// Where the second colour of a shield lies: 1 in it. In metres from its middle.
fn device(field: &str, w: f64, h: f64, mid: f64) -> Option<Field> {
    let (x, z) = (lies("lay.u"), lies("lay.v") - Field::Num(mid));
    let e = 0.0006;
    let over = |f: Field, at: f64| f.step(at - e, at + e);
    let band = |f: Field, half: f64| over(f.clone(), -half) * over(f, half).turned();
    let (r, l) = (over(x.clone(), 0.), over(z.clone(), 0.));
    let both = |a: Field, b: Field| a.clone() * b.clone() + a.turned() * b.turned();
    Some(match field {
        "halves" => r,
        "quarters" => both(r, l),
        "cross" => band(x, w * 0.095).max(band(z, w * 0.095)),
        // A roof across it.
        "chevron" => { let ax = x.clone().max(x * -1.); let f = z + ax * 0.95; band(f - Field::Num(h * 0.10), w * 0.12) }
        "bands" => { let f = (z + x) * std::f64::consts::FRAC_1_SQRT_2; band(f.clone() - Field::Num(w * 0.25), w * 0.085).max(band(f.clone(), w * 0.085)).max(band(f + Field::Num(w * 0.25), w * 0.085)) }
        // Eight rays from the middle, two colours in turn.
        "rays" => { let q = std::f64::consts::FRAC_1_SQRT_2; let a = both(r, l); let b = both(over((x.clone() + z.clone()) * q, 0.), over((z - x) * q, 0.)); both(a, b) }
        _ => return None,
    })
}

struct Paints { wear: f64, dirt: f64, age: f64, seed: u32, wood: Option<Rgb>, kind: Option<String>, leather: Option<Rgb>, trim: usize, color: Option<Rgb>, second: Option<Rgb>, field: String, engrave: Option<String> }

fn ready(name: &str, l: Look) -> Vec<Layer> { mats::made(name, &l).expect("a ready material").layers }

/// What a stuff of this weapon is painted with.
fn painted(a: &Arm, mat: &str, p: &Paints) -> Option<Vec<Layer>> {
    let fine = a.fine();
    let look = |more: u32| Look { rust: (fine > 0 || matches!(mat, "Blade" | "Steel")).then_some(0.), wear: p.wear, dirt: p.dirt, age: p.age, seed: p.seed.wrapping_mul(13).wrapping_add(more + 37 * fine as u32), ..Look::default() };
    let (_, trim, tone, rough) = TRIMS[p.trim];
    let tone = hexed(tone);
    let small = a.weapon == "crossbow";
    let engraved = || -> Vec<Layer> {
        let Some(f) = &p.engrave else { return Vec::new() };
        let k = if a.weapon == "shield" { 2.2 } else if small { 0.62 } else if a.kind == "maul" { 0.50 } else if a.kind == "mallet" { 0.72 } else if a.weapon == "dagger" { 0.58 } else { 1. };
        // A long narrow blade has a tendril up each side of its ridge; a broad one a field of its own.
        if a.weapon == "dagger" && a.kind != "bowie" || a.weapon == "spear" || a.kind == "partisan" {
            let k = if a.weapon == "dagger" { 0.72 } else if a.kind == "javelin" { 0.95 } else { 1.5 };
            let fill = match f.as_str() { "knot" => "knot", "star" => "lattice", "rose" | "moon" | "cross" => "vine", _ => "filigree" };
            return etched(Design { family: None, fill: Some(fill.into()), line: 0.00072 * k, size: 0.0130 * k, gap: 0.0013 * k, border: vec!["line".into()], ..Design::default() }, tone, rough, true);
        }
        // A panel that is no broader in its middle than at its ends has a scroll all the way instead of one flower.
        if matches!((a.weapon.as_str(), a.kind.as_str()), ("axe", "double") | ("halberd", "bill")) { return etched(Design { family: None, fill: Some("filigree".into()), line: 0.00105, size: 0.0330, gap: 0.0024, border: vec!["line".into()], ..Design::default() }, tone, rough, false) }
        if matches!(a.kind.as_str(), "war" | "lucerne") { return etched(Design { family: None, fill: Some("filigree".into()), line: 0.00062, size: 0.0150, gap: 0.0010, border: vec!["line".into()], ..Design::default() }, tone, rough, false) }
        // Round a boss there is no middle to put a rose in.
        if a.kind == "buckler" { return etched(Design { family: None, fill: None, line: 0.0013, size: 0.030, wide: 0.0120, gap: 0.0020, border: vec!["line".into(), if f == "knot" { "knot" } else { "leaves" }.into(), "line".into()], ..Design::default() }, tone, rough, false) }
        etched(Design { family: Some(f.clone()), line: 0.00095 * k, size: 0.030 * k, wide: 0.0050 * k, gap: 0.0014 * k, border: vec!["line".into()], ..Design::default() }, tone, rough, false)
    };
    let cloth = |c: &str, more| ready("cloth", Look { color: Some(hexed(c)), ..look(more) });
    Some(match mat {
        "Blade" => {
            // Black from the fire on a plain one, brown on a better one, bright under gold.
            let mut v = ready("steel", Look { color: Some(hexed(["#56524e", "#73716f", "#97999c"][fine])), rough: Some([0.46, 0.34, 0.27][fine]), wear: p.wear, ..look(1) });
            if fine == 0 {
                // Hammer marks, and scale left in them.
                let marks = Field::Noise(Pattern { octaves: 1, ..Pattern::new(Kind::Cells, 0.0095) });
                v.push(Layer { color: Some(Paint::Ramp(marks.clone(), vec![[0.72, 0.71, 0.70], [1., 1., 1.], [1.12, 1.12, 1.12]])), multiply: true, height: Some(marks * 0.00005), mask: Some(Field::Num(0.8)), ..Default::default() });
                v.push(Layer { color: Some(Paint::One([0.055, 0.050, 0.048])), rough: Some(Field::Num(0.62)), mask: Some(Field::Noise(Pattern { octaves: 0, rough: 0.68, warp: 0.3, seed: 11, ..Pattern::new(Kind::Fbm, 0.035) }).step(0.47, 0.66) * 0.72), ..Default::default() });
            }
            // An arrow is shot before it rusts.
            if fine == 0 && a.weapon != "arrow" { v.extend(stains(p.age, p.seed)) }
            v.extend(engraved());
            v
        }
        "Edge" => ready("steel", Look { color: Some(hexed("#c9ccd0")), rough: Some(0.20), wear: p.wear * 0.25, dirt: p.dirt * 0.2, age: 0., rust: Some(0.), ..look(2) }),
        "Steel" => {
            let mut v = ready("steel", Look { color: Some(hexed(["#6b6865", "#8d8c8b", "#a3a4a6"][fine])), rough: Some([0.42, 0.33, 0.28][fine]), ..look(3) });
            if fine == 0 && matches!(a.weapon.as_str(), "hammer" | "mace") {
                // As it left the anvil, and what it has met since.
                let marks = Field::Noise(Pattern { octaves: 1, ..Pattern::new(Kind::Cells, 0.015) });
                let dents = Field::Noise(Pattern { octaves: 1, seed: 5, ..Pattern::new(Kind::Cells, 0.024) }).step(0.12, 0.02);
                v.push(Layer { height: Some(marks * 0.00018 + dents.clone() * -0.00035), rough: Some(Field::Num(0.36)), mask: Some(Field::Num(0.9)), ..Default::default() });
                v.push(Layer { color: Some(Paint::One([0.62, 0.60, 0.58])), multiply: true, mask: Some(dents * 0.7), ..Default::default() });
            }
            if fine == 0 && a.weapon != "arrow" { v.extend(stains(p.age, p.seed + 5)) }
            if a.weapon == "shield" && a.w("face") == "steel" {
                // Its ground is no lines from side to side: what is turned has its own.
                let cloud = |size: f64, k: u32| Field::Noise(Pattern { octaves: 0, rough: 0.62, warp: 0.3, seed: p.seed * 11 + k, ..Pattern::new(Kind::Fbm, size) });
                let (tone, rough) = (hexed(["#6b6865", "#8d8c8b", "#a3a4a6"][fine]), [0.42, 0.35, 0.36][fine]);
                v[0] = Layer { color: Some(Paint::Ramp(cloud(0.16, 1) * 0.7 + cloud(0.006, 2) * 0.3, [0.86, 0.96, 1.04, 1.10].map(|k| tone.map(|x| (x * k).min(1.))).to_vec())), rough: Some(cloud(0.14, 3) * 0.2 + cloud(0.011, 4) * 0.06 + Field::Num(rough - 0.13)), metal: Some(Field::Num(1.)), height: Some(cloud(0.05, 5) * 0.00008), ..Default::default() };
                if matches!(a.kind.as_str(), "round" | "buckler") { v.push(turned()) }
                if fine == 0 { v.extend(stains(p.age, p.seed + 5)) }
            }
            if a.weapon == "shield" { v.extend(engraved()) }
            v
        }
        "Iron" => ready("iron", look(4)),
        "Wood" | "Block" | "Face" | "Back" => {
            let own = ["ash", "walnut", "mahogany"][if a.weapon == "bow" && fine == 0 { 0 } else { fine }];
            let kind = p.kind.clone().unwrap_or_else(|| match (a.weapon.as_str(), fine) { ("shield", 0) => "oak".into(), ("staff", 0) | ("crossbow", 0) => "oak".into(), ("arrow", _) => "pine".into(), _ => own.into() });
            // No two kinds, nor two dresses of one, have met the same swords.
            let salt = p.seed + 3 * fine as u32 + 11 * a.kind.bytes().fold(0u32, |s, c| (s * 5 + u32::from(c)) % 97);
            let mut v = ready("wood", Look { kind: Some(kind), color: p.wood.or_else(|| p.kind.is_none().then_some(match (a.weapon.as_str(), fine) { ("arrow", 0) => "#8c6d47", ("arrow", 1) => "#5a3a24", ("arrow", _) => "#2b1d18", ("staff", 0) => "#6e5338", ("shield", _) => "#6b5138", ("bow", 0) => "#7f5c36", (_, 0) => "#785b3c", (_, 1) => "#5a3d2a", _ => "#43241a" }).map(hexed)), scale: if matches!(mat, "Face" | "Back") { 1.9 } else { 1. }, ..look(5) });
            if mat == "Back" {
                // The same boards seen from behind, never painted.
                v.push(Layer { color: Some(Paint::One([0.46, 0.41, 0.37])), multiply: true, mask: Some(planks(0.098, f64::from(a.n("wide"))) * 0.85), height: Some(planks(0.098, f64::from(a.n("wide"))) * -0.0004), ..Default::default() });
                v.extend(boards(0.098, Vec::new(), Field::Num(0.), salt));
            }
            if mat == "Face" {
                let (w, h) = (f64::from(a.n("wide")), f64::from(a.n("tall")));
                // 1 at its rim, at its foot sooner, and close round its boss.
                let near = {
                    let (x, z, mid) = (lies("lay.u") * (2. / w), lies("lay.v") * (2. / h), f64::from(arms::shield::middle(&a.kind, a.n("tall"))));
                    let q = (x.clone() * x.clone() + z.clone() * z.clone()).pow(0.5).max(x.clone().max(x * -1.)).max(z.clone().max(z.clone() * -1.));
                    let (bx, bz, boss) = (lies("lay.u"), lies("lay.v") - Field::Num(mid), f64::from(a.n("boss")));
                    let round = (bx.clone() * bx + bz.clone() * bz).pow(0.5).step(boss * 1.42 + 0.075, boss * 1.42);
                    q.step(0.66, 1.0).max(z.step(-0.50, -0.95)).max(round * if boss > 0.005 { 0.7 } else { 0. })
                };
                let mut under = Vec::new();
                if let Some(c) = p.color {
                    under = v;
                    v = ready("paint", Look { color: Some(c), under: "wood".into(), rough: Some(0.5), wear: p.wear * 0.85, ..look(6) });
                    if let (Some(on), Some(c)) = (device(&p.field, w, h, f64::from(arms::shield::middle(&a.kind, a.n("tall")))), p.second) {
                        // The same paint in the other colour, only where the device is.
                        let shade = |k: f64| c.map(|x| (x * k).min(1.));
                        let bare = Field::Noise(Pattern { octaves: 6, rough: 0.68, warp: 0.4, seed: 21 + 40 * salt, ..Pattern::new(Kind::Fbm, 0.05) }); let bare = (bare + near.clone() * 0.10).step(0.835 - 0.14 * p.wear, 0.805 - 0.14 * p.wear);
                        v.push(Layer { color: Some(Paint::Ramp(Field::Noise(Pattern { octaves: 0, rough: 0.62, seed: 22, ..Pattern::new(Kind::Fbm, 0.16) }), vec![shade(0.72), shade(0.92), c, shade(1.12)])), rough: Some(Field::noise(Kind::Fbm, 0.04, 23) * 0.2 + Field::Num(0.42)), metal: Some(Field::Num(0.)), height: Some(Field::Num(0.00016)), mask: Some(on * bare), fill: 0., ..Default::default() });
                    }
                }
                let bare = p.color.is_none();
                v.push(Layer { color: Some(Paint::One([0.46, 0.41, 0.37])), multiply: true, mask: Some(planks(0.098, w) * if bare { 0.85 } else { 0.22 }), height: Some(planks(0.098, w) * -0.0004), ..Default::default() });
                v.extend(boards(0.098, under, near.clone(), salt));
                v.extend(cuts(w, h, salt));
                if p.color.is_some() || p.engrave.is_some() {
                    // Dirt that gathers under the rim and round the boss.
                    v.push(Layer { color: Some(Paint::One(hexed("#2a2119"))), rough: Some(Field::Num(0.85)), mask: Some((Field::Cavity(0.022) + Field::noise(Kind::Fbm, 0.05, 25) * 0.5 - Field::Num(0.25)).step(0.15, 0.8) * p.dirt), ..Default::default() });
                }
            }
            v
        }
        "Grip" | "Strap" => ready("leather", Look { color: p.leather.or_else(|| Some(hexed(["#5a3a22", "#4a2417", "#33201c"][fine]))), ..look(7) }),
        // Wire of another colour than the fittings it runs between.
        // Dark between its turns.
        "Wire" if a.weapon != "bow" && a.weapon != "arrow" => {
            let c = if tone[0] > tone[2] * 1.4 { hexed("#9a978f") } else { tone.map(|x| x * 0.8) };
            let mut v = ready(if tone[0] > tone[2] * 1.4 { "steel" } else { trim }, Look { color: Some(c), rough: Some(0.33), age: p.age * 0.8, ..look(8) });
            v.push(Layer { color: Some(Paint::One([0.16, 0.14, 0.12])), multiply: true, rough: Some(Field::Num(0.7)), mask: Some(Field::Cavity(0.0016).step(0.18, 0.62) * 0.9), ..Default::default() });
            v
        }
        "Wire" if tone[0] > tone[2] * 1.4 => ready("steel", Look { color: Some(hexed("#b4b2ac")), rough: Some(0.27), age: p.age * 0.8, ..look(8) }),
        "Brass" | "Wire" => ready(trim, Look { color: Some(tone), rough: Some(rough), age: p.age * 0.8, ..look(8) }),
        "Thread" => cloth(["#6f5a3a", "#5e1f1b", "#5e1f1b"][fine], 9),
        "String" => cloth("#85755a", 10),
        "Horn" => ready("horn", look(11)),
        "Cloth" => {
            let rag = matches!(a.weapon.as_str(), "arrow" | "bow");
            let mut v = if rag { ready("cloth", Look { color: Some(hexed("#3b2f24")), scale: 0.45, rough: Some(0.96), ..look(12) }) } else { cloth("#8a1f1c", 12) };
            if rag {
                // Dipped in pitch from its upper end: black and wet there, a dark oil that has crept on down the threads, bare rag at its foot.
                let blot = |size: f64, seed: u32| Field::Noise(Pattern { octaves: 0, rough: 0.66, warp: 0.5, seed: seed + 9 * fine as u32, ..Pattern::new(Kind::Fbm, size) });
                let down = lies("lay.v") + (blot(0.012, 81) - Field::Num(0.5)) * 0.022 + (blot(0.0025, 82) - Field::Num(0.5)) * 0.008;
                v.push(Layer { color: Some(Paint::One([0.30, 0.25, 0.21])), multiply: true, rough: Some(Field::Num(0.80)), mask: Some(down.clone().step(0.056, 0.026)), ..Default::default() });
                v.push(Layer { color: Some(Paint::One([0.012, 0.010, 0.009])), rough: Some(Field::noise(Kind::Fbm, 0.006, 84) * 0.25 + Field::Num(0.34)), mask: Some(down.step(0.030, 0.012) * 0.92), ..Default::default() });
            } else if matches!(a.weapon.as_str(), "spear" | "halberd") {
                // A tassel: dark at its roots, faded at its ends, no two threads of one red.
                let down = lies("lay.v");
                v.push(Layer { color: Some(Paint::One([0.26, 0.22, 0.24])), multiply: true, mask: Some(down.clone().step(0.070, -0.004)), ..Default::default() });
                v.push(Layer { color: Some(Paint::One(hexed("#b4513c"))), mask: Some(down.step(0.06, 0.17) * 0.35), ..Default::default() });
                v.push(Layer { color: Some(Paint::One([0.50, 0.46, 0.48])), multiply: true, mask: Some(Field::noise(Kind::Fbm, 0.005, 83).step(0.46, 0.60) * 0.8), ..Default::default() });
            }
            v
        }
        "Feather" => {
            let c = p.color.unwrap_or_else(|| hexed(["#8f887a", "#702a20", "#a9a294"][fine]));
            let shade = |k: f64| c.map(|x| (x * k).min(1.));
            // Barbs side by side, finer than an eye counts; across them bars of a wild bird, none as broad or as dark as the last, that fade
            // out before the edge. A plain one is mottled, the best is white with a dark tip.
            let (up, out) = (lies("lay.v"), lies("lay.u"));
            let lean = up.clone() + out.clone() * 0.62 + Field::noise(Kind::Fbm, 0.016, 5) * 0.0008;
            let barb = Field::Wave { of: Box::new(lean.clone()), period: 0.00078 };
            let cloud = |size: f64, seed: u32| Field::Noise(Pattern { octaves: 0, rough: 0.64, seed: seed + p.seed, ..Pattern::new(Kind::Fbm, size) });
            let bars = Field::Wave { of: Box::new(lean.clone() + cloud(0.034, 7) * 0.020 + out.clone() * 0.3), period: 0.0165 } + (cloud(0.0045, 8) - Field::Num(0.5)) * 0.42;
            let dark = match fine { 0 => (Field::Wave { of: Box::new(lean.clone() + cloud(0.030, 7) * 0.030), period: 0.021 } + (cloud(0.012, 9) - Field::Num(0.5)) * 0.9).step(0.45, 1.0) * 0.42, 1 => bars.step(0.60, 0.80) * cloud(0.030, 10).step(0.25, 0.6) * 0.62, _ => (out.clone() + (cloud(0.010, 11) - Field::Num(0.5)) * 0.007).step(0.0120, 0.0165) * 0.88 + bars.step(0.70, 0.86) * 0.22 };
            vec![
                Layer { color: Some(Paint::Ramp(cloud(0.022, 3), vec![shade(0.74), c, shade(1.10)])), rough: Some(Field::Num(0.66)), metal: Some(Field::Num(0.)), ..Default::default() },
                Layer { color: Some(Paint::One([0.20, 0.155, 0.13])), multiply: true, mask: Some(dark), ..Default::default() },
                Layer { color: Some(Paint::One([0.70, 0.66, 0.62])), multiply: true, height: Some(Field::Num(-0.00006)), mask: Some(barb.step(0.55, 0.05) * (cloud(0.006, 12) * 0.5 + Field::Num(0.25))), ..Default::default() },
                // Darker down by the quill.
                Layer { color: Some(Paint::One([0.55, 0.50, 0.46])), multiply: true, mask: Some(out.step(0.0085, 0.0045) * 0.7), ..Default::default() },
            ]
        }
        _ => return None,
    })
}

fn at_of(p: V3, xf: &Xf) -> [f64; 3] { xf.point(p).map(f64::from) }

macro_rules! names { ($($n:literal),*) => (&["kind", "dress", "detail", $($n),*]) }

#[starlark_module]
pub fn arms(builder: &mut GlobalsBuilder) {
    /// An axe, a kit for add(): "hatchet", "bearded", "francisca", "broad", "double" or "felling"; `dress` "plain", "fine" or "ornate"; `detail` times the usual triangles. The hand at the origin, up +Z, its edge to +X.
    fn axe<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>) -> anyhow::Result<KitValue> {
        asked("axe", names!["long", "edge", "reach", "thick", "ground", "haft", "wrap", "poll", "top"], &args, &kwargs)
    }

    /// A mace, a kit as axe() gives: "flanged", "morningstar", "ball" or "club".
    fn mace<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>) -> anyhow::Result<KitValue> {
        asked("mace", names!["long", "head", "thick", "flanges", "haft", "wrap"], &args, &kwargs)
    }

    /// A hammer to fight with, a kit as axe() gives: "war", "maul", "lucerne" or "mallet". It strikes to +X.
    fn hammer<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>) -> anyhow::Result<KitValue> {
        asked("hammer", names!["long", "head", "face", "beak", "thick", "haft", "wrap", "top"], &args, &kwargs)
    }

    /// A spear, a kit as axe() gives: "leaf", "winged", "pike", "javelin" or "trident".
    fn spear<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>) -> anyhow::Result<KitValue> {
        asked("spear", names!["long", "blade", "wide", "thick", "haft", "wrap", "foot"], &args, &kwargs)
    }

    /// A halberd or one of its kin, a kit as axe() gives: "halberd", "poleaxe", "glaive", "partisan" or "bill".
    fn halberd<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>) -> anyhow::Result<KitValue> {
        asked("halberd", names!["long", "blade", "wide", "spike", "thick", "haft", "wrap", "foot"], &args, &kwargs)
    }

    /// A dagger, a kit as axe() gives: "rondel", "stiletto", "parrying", "kris", "bowie" or "karambit". A plain knightly one is sword("dagger").
    fn dagger<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>) -> anyhow::Result<KitValue> {
        asked("dagger", names!["long", "wide", "thick", "across", "grip", "wrap"], &args, &kwargs)
    }

    /// A bow strung, a kit as axe() gives: "longbow", "flatbow", "recurve" or "horse". It shoots to +X; `arrow` lies on it; `draw` 0 to 1 is how far it stands drawn.
    fn bow<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>) -> anyhow::Result<KitValue> {
        asked("bow", names!["long", "brace", "wide", "draw", "arrow", "wrap"], &args, &kwargs)
    }

    /// An arrow, its nock at the origin, its point up +Z: "bodkin", "broadhead", "barbed", "blunt", "fire" or, for a crossbow, "bolt".
    fn arrow<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>) -> anyhow::Result<KitValue> {
        asked("arrow", names!["long", "thick", "vane"], &args, &kwargs)
    }

    /// A crossbow, a kit as axe() gives: "hunting", "heavy" (with a windlass) or "hand". It shoots to +X, its top to +Z; `cocked` 0 or 1.
    fn crossbow<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>) -> anyhow::Result<KitValue> {
        asked("crossbow", names!["long", "span", "cocked", "bolt", "prod"], &args, &kwargs)
    }

    /// A wizard's staff, a kit as axe() gives: "gnarled", "crook", "orb", "crystal", "crescent" or "quarter". What it holds is of the material Gem.
    fn staff<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>) -> anyhow::Result<KitValue> {
        asked("staff", names!["long", "thick", "stone", "haft", "wrap"], &args, &kwargs)
    }

    /// A shield, a kit as axe() gives: "round", "heater", "kite", "tower" or "buckler". Its middle at the origin, its face to -Y, straps or a bar behind.
    fn shield<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>) -> anyhow::Result<KitValue> {
        asked("shield", names!["wide", "tall", "bow", "thick", "boss", "arm", "face", "rim"], &args, &kwargs)
    }

    /// What a weapon is painted with, for texture(): a dict of its materials, by its kind and its dress. `trim` is its fittings' metal, `wood` a kind of wood or a colour, `leather` a colour; a shield's face is `color` with a `field` of `second` on it; `engrave` a family of ornament or False; `gem` and `glow` are the stone's colour and light. A gun is painted by the finish, wear and seed it was made with: forge.paint(g).
    fn paint<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        // A gun has a finish of its own, said where it is made.
        if let Some(of) = crate::star_gun::painted(&args, &kwargs, eval.heap()) { return of }
        let b = bind("paint", &["weapon", "wear", "dirt", "age", "trim", "wood", "leather", "color", "second", "field", "engrave", "gem", "glow", "power", "seed"], 1, &args.items, &kwargs)?;
        let heap = eval.heap();
        let of = b.get("weapon").expect("required");
        let (a, _) = arm_of(of, "paint()").map_err(|_| anyhow::anyhow!("paint() is for a gun or another weapon of forge, such as forge.gun(\"pistol\") or forge.axe(\"bearded\"), not {of}"))?;
        let hue = |n: &str| b.get(n).filter(|v| !v.is_none()).map(|v| color(v, heap, &b.what(n))).transpose();
        let trims: Vec<&str> = TRIMS.iter().map(|t| t.0).collect();
        let trim = one_of(&b, "trim", ["iron", "brass", "gold"][a.fine()], &trims)?;
        let (mut wood, mut kind) = (None, None);
        if let Some(v) = b.get("wood") {
            let kinds = mats::KINDS.iter().find(|k| k.0 == "wood").expect("it has some").1;
            match v.unpack_str() { Some(s) if !s.starts_with('#') => { if !kinds.contains(&s) { anyhow::bail!("{} is one of {}, or a colour, not {s:?}", b.what("wood"), kinds.join(", ")) } kind = Some(s.to_string()) } _ => wood = hue("wood")? }
        }
        let engrave = match b.get("engrave") {
            None => (a.fine() == 2).then(|| match (a.weapon.as_str(), a.kind.as_str()) { ("axe", "hatchet" | "felling") => "acanthus", ("axe", "francisca") => "cross", ("axe", "broad") => "rose", ("halberd", "poleaxe") => "rose", ("halberd", "bill") => "acanthus", ("halberd", _) => "lily", ("axe" | "bow", _) => "knot", ("shield", _) => "lily", ("staff", _) => "moon", _ => "acanthus" }.to_string()),
            Some(v) if v.is_none() || v.unpack_bool() == Some(false) => None,
            Some(v) if v.unpack_bool() == Some(true) => Some("acanthus".into()),
            Some(_) => { let names = rank::names(); Some(one_of(&b, "engrave", "acanthus", &names)?) }
        };
        let share = |n: &str, d: f64| within(&b, n, d, 0., 1.);
        let shield = a.weapon == "shield";
        let dressed = shield && a.fine() > 0;
        let p = Paints {
            wear: share("wear", [0.5, 0.35, 0.2][a.fine()])?, dirt: share("dirt", [0.45, 0.3, 0.2][a.fine()])?, age: share("age", [0.4, 0.25, 0.15][a.fine()])?, seed: b.uint("seed", 1, 0)?, wood, kind, leather: hue("leather")?,
            trim: TRIMS.iter().position(|t| t.0 == trim).unwrap_or(0),
            color: hue("color")?.or_else(|| dressed.then(|| hexed(["#641714", "#182e50"][a.fine() - 1]))),
            second: hue("second")?.or_else(|| Some(hexed("#bfac82"))),
            field: one_of(&b, "field", if dressed { if a.kind == "round" { "rays" } else if a.fine() == 1 { "quarters" } else { "cross" } } else { "plain" }, FIELDS)?, engrave,
        };
        if b.get("field").is_some() && p.color.is_none() { anyhow::bail!("{} is drawn on paint: say color= too", b.what("field")) }
        if b.get("field").is_some() && !shield { anyhow::bail!("{} is for a shield", b.what("field")) }
        let mats: Vec<(&str, MatValue)> = a.mats().into_iter().filter_map(|(_, m)| painted(&a, m, &p).map(|layers| (m, MatValue(Mat { layers })))).collect();
        // The stone is no picture: how light goes through it.
        if a.mats().iter().any(|m| m.1 == "Gem") {
            let s = store(eval)?;
            let span = here(eval, &s.file);
            let mut all = s.stuffs.borrow_mut();
            let staff = a.weapon == "staff";
            // What a wizard has put in it shines a little.
            let lit = staff && a.fine() > 0 && matches!(a.kind.as_str(), "orb" | "crescent");
            let glow = hue("glow")?.or_else(|| lit.then(|| hexed("#1d6fae")));
            let tone = hue("gem")?.or_else(|| glow.map(|g| g.map(|x| (x * 0.9 + 0.05).min(1.)))).unwrap_or_else(|| hexed(match a.kind.as_str() { "crook" => "#3fc47e", _ if staff => "#58b4ec", _ => "#c4142c" }));
            let depth = match (staff, a.kind.as_str()) { (true, "orb") => 0.060, (true, "crystal") => 0.045, (true, "crook") => 0.026, (true, _) => 0.034, _ if matches!(a.weapon.as_str(), "dagger" | "bow" | "crossbow") => 0.007, _ => 0.016 };
            // An orb is clear, and its light is in the whirl inside it.
            let orb = staff && a.kind == "orb";
            let power = glow.map(|_| b.f64("power", if b.get("glow").is_some() { 2.5 } else { 0.7 })).transpose()?;
            let ready = Stuff::like("gem").expect("a ready one");
            let stuff = Stuff { name: "Gem".into(), color: Some(tone), depth: Some(depth), glow: glow.filter(|_| !orb), power: power.filter(|_| !orb), span: span.clone(), rough: Some(0.02), ior: if orb { Some(1.45) } else { ready.ior }, ..ready };
            if !all.iter().any(|x| x.name == "Gem") { all.push(stuff) }
            if orb && !all.iter().any(|x| x.name == "Core") {
                let light = glow.unwrap_or(tone).map(|x| x * 0.6 + 0.4);
                all.push(Stuff { name: "Core".into(), color: Some(light), glow: Some(light), power: Some(power.unwrap_or(0.35) * 1.6), span, ..Stuff::like("lamp").expect("a ready one") })
            }
        }
        Ok(heap.alloc(AllocDict(mats)))
    }

    /// Where a weapon is held and what else has a place on it: a dict of names to ((x, y, z), (rx, ry, rz)). grip_r and grip_l are hands (the bar they close on runs along their z), nock, rest, muzzle, tip, strike, edge and cast what they say.
    fn grips<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, heap: Heap<'v>) -> anyhow::Result<Value<'v>> {
        let b = bind("grips", &["weapon"], 1, &args.items, &kwargs)?;
        let (a, xf) = arm_of(b.get("weapon").expect("required"), "grips()")?;
        Ok(heap.alloc(AllocDict(a.light().points.iter().map(|p| (p.name, (at_tuple(at_of(p.at, &xf)), at_tuple(p.rot.map(f64::from))))).collect::<Vec<_>>())))
    }

    /// The names of what moves on a weapon, or with `name` that part alone as a kit, brought so that it turns about the origin.
    fn moving<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, heap: Heap<'v>) -> anyhow::Result<Value<'v>> {
        let b = bind("moving", &["weapon", "name"], 1, &args.items, &kwargs)?;
        let (a, xf) = arm_of(b.get("weapon").expect("required"), "moving()")?;
        let m = a.light();
        let own: Vec<&arms::Joint> = m.joints.iter().filter(|j| m.has(j.name)).collect();
        let Some(_) = b.get("name") else { return Ok(heap.alloc(AllocDict(own.iter().map(|j| (j.name, at_tuple(at_of(j.at, &xf)))).collect::<Vec<_>>()))) };
        let j = joint(&m, &b.string("name", "")?, "moving()")?;
        if !m.has(j.name) { anyhow::bail!("moving(): {:?} is a bone its limb bends on, not a part of its own; there are {}", j.name, own.iter().map(|j| j.name).collect::<Vec<_>>().join(", ")) }
        Ok(heap.alloc(kit(Thing::Arm(Box::new(Arm { piece: Some(j.name.into()), ..a })))))
    }

    /// Puts a weapon in a Figure's hand: a socket at that hand, the weapon's own grip in the palm, its edge or its point to the front, and the fingers closed on it; a second hand too on what takes two. `hand` "right" or "left", a bow and a shield in the left unless told; `both=False`: one hand alone; `mats` renames its materials.
    fn hold<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("hold", &["figure", "weapon", "hand", "both", "mats"], 2, &args.items, &kwargs)?;
        let f = b.get("figure").expect("required");
        let v = b.get("weapon").expect("required");
        let (mut a, xf) = arm_of(v, "hold()")?;
        if xf != Xf::IDENTITY { anyhow::bail!("hold() takes a weapon as it was made, not moved") }
        if a.weapon == "arrow" { anyhow::bail!("hold() takes a weapon with a grip: an arrow lies on a bow, forge.bow(arrow=\"bodkin\")") }
        let shield = a.weapon == "shield";
        let strapped = matches!(a.kind.as_str(), "heater" | "kite");
        // Straps that nobody gave a size are made to the arm they go round: skin, or plates on it.
        let fit = strapped && a.n("arm") == 0.;
        if fit {
            let plated = crate::star_figure::on(f, eval, |r, _| Ok(r.plates.iter().any(|p| p.along.iter().any(|l| l.starts_with("lowerarm_l")))))?;
            a.nums.insert("arm".into(), f64::from(arms::shield::ARMS[usize::from(plated)]));
        }
        let m = a.light();
        let left = one_of(&b, "hand", if shield || a.weapon == "bow" { "left" } else { "right" }, &["right", "left"])? == "left";
        let grip = |n: &str| m.points.iter().find(|p| p.name == n);
        let other = grip("grip_l").filter(|_| !shield && a.weapon != "bow");
        let both = b.bool("both", other.is_some())?;
        // One hand has a pole where it is in balance, which is where the other hand would be.
        let own = grip("grip_r").filter(|_| both || a.weapon == "crossbow").or(grip("grip_l")).or(grip("grip_r")).expect("it has a grip");
        if both && other.is_none() { anyhow::bail!("hold(): {} is held in one hand", a.weapon) }
        let [hand, second, socket] = if left { ["hand_l", "hand_r", "grip_l"] } else { ["hand_r", "hand_l", "grip_r"] };
        let names = v.downcast_ref::<KitValue>().expect("it is one").named(&b)?;
        let parts = if fit { kit(Thing::Arm(Box::new(a.clone()))).parts } else { v.downcast_ref::<KitValue>().expect("it is one").parts.clone() };
        if strapped && !left { anyhow::bail!("hold(): the straps of a {} are for a left arm", a.kind) }
        // A fist's thumb is to the front as a body is made, and its knuckles go down and out: what strikes or shoots to +X goes the way the
        // knuckles do. A shield lies along the arm, the back of the hand to its boards. A stock lies in the fist.
        let side = if left { 1. } else { -1. };
        let turn = match (a.weapon.as_str(), a.kind.as_str()) {
            ("shield", _) => Xf::at_rot([0.; 3], [90., 0., 0.]).then_after(&Xf::at_rot([0.; 3], [0., 0., if strapped { arms::shield::Arms::of(&a).turn } else { 107. * side }])).then_after(&Xf::at_rot([0.; 3], [0., f64::from(-own.rot[1]), 0.])),
            ("crossbow", "hunting" | "heavy") => Xf::at_rot([0.; 3], [0., 0., -90.]),
            // Its string goes by the inside of the arm.
            ("bow", _) => Xf::at_rot([0.; 3], [0., 0., -90. + 65. * side]),
            _ => Xf::at_rot([0.; 3], [0., 0., -90. + 45. * side]),
        };
        // A fist is not in a dagger's guard.
        let up = if a.weapon == "dagger" { 0.005 } else { 0. };
        let put = turn.then_after(&Xf::at_rot([0, 1, 2].map(|k| f64::from(-own.at[k]) + if k == 2 { up } else { 0. }), [0.; 3]));
        let way = |p: &arms::Point| -> [f64; 3] { let r = Xf::at_rot([0.; 3], p.rot.map(f64::from)); let z = relay_mesh::math::sub(turn.point(r.point([0., 0., 1.])), turn.point(r.point([0.; 3]))); z.map(f64::from) };
        // What is brought into the palm comes from its own side, and a shield is on the other: it is put where the palm is.
        let place = if shield { [if strapped { 0.020 } else { 0.035 * side }, if strapped { -0.082 } else { -0.077 }] } else { [0.; 2] };
        crate::star_figure::on(f, eval, |r, span| {
            r.bones.push(BoneRecipe { name: socket.into(), at: Spot::On(format!("{hand}+{},0,{}", place[0], place[1])), parent: Some(hand.into()), rot: [0.; 3], socket: true, span: span.clone() });
            for (i, ((_, shape), mat)) in parts.iter().zip(&names).enumerate() {
                let part = Part { uv: crate::model::uv_of(shape), shape: shape.clone(), mat: mat.clone(), inside: None, xf: put, grain: 0, uvscale: 1., wear_all: 0., offset: false, span: span.clone() };
                r.parts.push(Worn { part, on: Some(Spot::On(socket.into())), bone: Some(socket.into()), hide: false, swing: None, bend: false, sink: 0., with: i > 0, rides: false, plumb: None });
            }
            // Where a thumb brought over the fingers would stand off a thin round grip on their plates, it lies along the hand instead: a hook's.
            use crate::rig::grip::Kind;
            let stock = matches!((a.weapon.as_str(), a.kind.as_str()), ("crossbow", "hunting" | "heavy"));
            let kind = Some(if a.weapon == "crossbow" && !stock { Kind::Pistol } else if strapped || a.weapon == "mace" { Kind::Hook } else { Kind::Power });
            // A pistol's grip is found better than told.
            let (at, axis) = if kind == Some(Kind::Pistol) { (None, None) } else { (Some([0.; 3]), Some(way(own))) };
            let hold = |hand: &str, what: Option<String>, at: Option<[f64; 3]>, axis: Option<[f64; 3]>, kind| HoldRecipe { hand: hand.into(), what, at, axis, kind, roll: 0., flip: false, seat: !shield, pose: None, trigger: None, palm: None, thumb: None, sight: None, span: span.clone() };
            // Said by name: a gauntlet's plates hang on a hand too. A strap is no thicker than a fist closes on, thumb and all; a thumb along it would go into the boards.
            // A stock's line rises a little ahead in the hand. Level, some are just broad enough to be laid flat in the palm and some just not, and lie an
            // eighth of a turn round from one another.
            let axis = axis.map(|w: [f64; 3]| if stock { let (up, on) = 8f64.to_radians().sin_cos(); [w[0] * on, w[1] * on, w[2] * on + up] } else { w });
            // A stock lies with its side in the palm: the fingers go round its lower edge and their last joints lie on the lever.
            // The deep handle of a recurve lies in the palm by its own flats: from there it is turned till its string is clear of the arm.
            r.holds.push(HoldRecipe { pose: strapped.then(|| "fist".to_string()), roll: if stock { -80. * side } else if a.kind == "recurve" { 20. * side } else { 0. }, ..hold(hand, Some(socket.into()), at, axis, kind) });
            if let (true, Some(p)) = (both, other) {
                // The other hand comes from behind a pole, its fingers round the front.
                let (mut how, mut roll, mut along) = (Kind::Power, -150. * side, way(p));
                let stock = a.weapon == "crossbow";
                if stock {
                    // Under a stock the palm is below, the thumb up one side and the finger ends up the other, slantwise as a man's are who shoots: straight
                    // across they are long enough to close over the groove, on the bolt and in the string's way. The slant goes down a little ahead,
                    // for by that it is told which way round the hand is: a level one is taken either way, this in one body and that in the next.
                    let ((s, c), (down, on)) = ((-42. * side).to_radians().sin_cos(), 10f64.to_radians().sin_cos());
                    (how, roll, along) = (Kind::Hook, -154. * side, [(along[0] * c - along[1] * s) * on, (along[0] * s + along[1] * c) * on, along[2] * on - down]);
                }
                r.holds.push(HoldRecipe { roll, flip: stock, ..hold(second, Some(socket.into()), Some(put.point(p.at).map(f64::from)), Some(along), Some(how)) });
            }
            Ok(())
        })?;
        Ok(f)
    }

    /// Puts a weapon on a Figure of its own: a bone for each part that moves, where that turns, sockets for hands and what else has a place, and its clips (a bow's Draw and Loose, a crossbow's Shoot and Wind).
    fn rig<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("rig", &["figure", "weapon", "clips"], 2, &args.items, &kwargs)?;
        let f = b.get("figure").expect("required");
        let (a, xf) = arm_of(b.get("weapon").expect("required"), "rig()")?;
        let clips = b.bool("clips", true)?;
        if xf != Xf::IDENTITY { anyhow::bail!("rig() takes a weapon as it was made, not moved: move its bone, or put it in a scene") }
        let m = a.light();
        crate::star_figure::on(f, eval, |r, span| {
            if !r.bones.is_empty() || r.base.is_some() || r.human.is_some() { anyhow::bail!("rig() makes the bones: {} already has some. A weapon for its hand: f.socket(\"grip_r\", \"hand_r\"), then f.add(weapon, at=\"grip_r\")", r.name) }
            let bone = |name: &str, parent: Option<&str>, at: V3, rot: [f64; 3], socket: bool| BoneRecipe { name: name.into(), parent: parent.map(Into::into), at: Spot::At(at.map(f64::from)), rot, socket, span: span.clone() };
            r.bones.push(bone(ROOT, None, [0.; 3], [0.; 3], false));
            // Each after what it hangs on. What has a part of its own holds nothing else.
            let mut left: Vec<&arms::Joint> = m.joints.iter().collect();
            while !left.is_empty() {
                let k = left.iter().position(|j| r.bones.iter().any(|b| b.name == j.on)).ok_or_else(|| anyhow::anyhow!("rig(): a part hangs on nothing"))?;
                let j = left.remove(k);
                r.bones.push(bone(j.name, Some(j.on), j.at, [0.; 3], m.has(j.name) && !m.bends.is_empty()));
            }
            for p in &m.points {
                let at = m.joints.iter().find(|j| j.name == p.on).map_or([0.; 3], |j| j.at);
                let d = [0, 1, 2].map(|k| f64::from(p.at[k] - at[k]));
                r.bones.push(BoneRecipe { at: Spot::On(format!("{}+{},{},{}", p.on, d[0], d[1], d[2])), ..bone(p.name, Some(p.on), p.at, p.rot.map(f64::from), true) });
            }
            for joint in std::iter::once(ROOT).chain(m.joints.iter().map(|j| j.name)).filter(|j| m.has(j)) {
                let one = kit(Thing::Arm(Box::new(Arm { alone: Some(joint.into()), ..a.clone() })));
                for (mat, shape) in one.parts {
                    let bends = joint == ROOT && m.bends.contains(&mat.as_str());
                    let part = Part { uv: crate::model::uv_of(&shape), shape, mat, inside: None, xf: Xf::IDENTITY, grain: 0, uvscale: 1., wear_all: 0., offset: false, span: span.clone() };
                    r.parts.push(Worn { part, on: None, bone: Some(if bends { "auto".into() } else { joint.into() }), hide: false, swing: None, bend: false, sink: 0., with: false, rides: false, plumb: None });
                }
            }
            for c in m.motions.iter().filter(|_| clips) {
                let mut acts: Vec<(Act, NoSpan)> = Vec::new();
                for (t, name, rot) in &c.turns {
                    let k = KeyAt { t: *t, rot: Some(rot.map(f64::from)), at: None, ease: Ease::Smooth };
                    match acts.iter_mut().find_map(|(x, _)| match x { Act::Key { bone, keys, .. } if bone == name => Some(keys), _ => None }) { Some(l) => l.push(k), None => acts.push((Act::Key { bone: name.to_string(), keys: vec![k], add: false }, NoSpan(span.clone()))) }
                }
                for (t, name, at) in &c.slides {
                    let k = KeyAt { t: *t, rot: None, at: Some(at.map(f64::from)), ease: Ease::Linear };
                    match acts.iter_mut().find_map(|(x, _)| match x { Act::Key { bone, keys, .. } if bone == name => Some(keys), _ => None }) { Some(l) => l.push(k), None => acts.push((Act::Key { bone: name.to_string(), keys: vec![k], add: false }, NoSpan(span.clone()))) }
                }
                for (x, _) in &mut acts { if let Act::Key { keys, .. } = x { keys.sort_by(|a, b| a.t.total_cmp(&b.t)) } }
                r.clips.push(ClipRecipe { name: c.name.into(), seconds: Some(c.seconds), fps: 30., looped: matches!(c.name, "Turn"), acts, span: span.clone() });
            }
            Ok(())
        })?;
        Ok(f)
    }
}

fn at_tuple(p: [f64; 3]) -> (f64, f64, f64) { (p[0], p[1], p[2]) }
