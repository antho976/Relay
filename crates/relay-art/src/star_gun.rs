//! `forge.gun(..)` and `figure.gun(..)` in a recipe (`crate::forge::gun`).

use crate::forge::gun::{self, Gun};
use crate::forge::gun_mix::{self, Mix, SLOTS};
use crate::forge::gun_bench::place;
use crate::forge::{gun_act, gun_paint, Forged, Thing};
use crate::model::{solid as made, Op};
use crate::recipe::{AssetRecipe, BoneRecipe, Collide, Done, FigureRecipe, Finish, HoldRecipe, HullBox, Part, Span, Spot, Worn};
use crate::star_figure::on;
use crate::star_forge::kit;
use crate::star_tex::MatValue;
use crate::star_world::KitValue;
use crate::starlib::*;
use crate::rig::math::{turn, Trs};
use crate::rig::{globals, Figure};
use rayon::prelude::*;
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{cross, dot, unit, Xf, V3};
use relay_mesh::{Data, Domain, EdgeKind, Edges, Mesh};
use std::sync::Arc;
use starlark::environment::{GlobalsBuilder, MethodsBuilder};
use starlark::eval::Evaluator;
use starlark::starlark_module;
use starlark::values::dict::AllocDict;
use starlark::values::tuple::UnpackTuple;
use starlark::values::{Heap, Value, ValueLike};
use starlark_map::small_map::SmallMap;

type Args<'v> = UnpackTuple<Value<'v>>;
type Kw<'v> = SmallMap<String, Value<'v>>;

const N: &[&str] = &["kind", "length", "barrel", "stock", "grip", "finish", "wear", "seed", "fit", "detail", "parts", "part"];
const F: &[&str] = &["kind", "length", "barrel", "stock", "grip", "finish", "wear", "seed", "fit", "detail", "parts", "part", "clips", "size", "lods", "still"];

fn wrong(what: &str, got: &str, all: &[&str]) -> anyhow::Error {
    anyhow::anyhow!("{what} is one of {}, not {got:?}{}", all.join(", "), nearest(got, all).map(|n| format!("; did you mean {n:?}?")).unwrap_or_default())
}

/// A word of a list. What only some kinds have says so.
fn word(b: &Bound, name: &str, usual: &str, all: &[&str], of: Option<(&str, &[&str])>) -> anyhow::Result<String> {
    let v = b.string(name, usual)?;
    if !all.contains(&v.as_str()) { return Err(wrong(&b.what(name), &v, all)) }
    if let Some((kind, own)) = of {
        if !own.contains(&v.as_str()) { anyhow::bail!("{}: a {kind} takes {}, not {v:?}", b.what(name), own.join(", ")) }
    }
    Ok(v)
}

/// Several words, or one.
fn words<'v>(b: &Bound<'v>, name: &str, usual: &[&str], all: &[&str], heap: Heap<'v>) -> anyhow::Result<Vec<String>> {
    let Some(v) = b.get(name) else { return Ok(usual.iter().map(|s| s.to_string()).collect()) };
    if v.is_none() { return Ok(Vec::new()) }
    let said: Vec<String> = match v.unpack_str() {
        Some(s) => vec![s.to_string()],
        None => list(v, heap, &b.what(name))?.into_iter().map(|v| v.unpack_str().map(str::to_string).ok_or_else(|| anyhow::anyhow!("{} is words: {}; not {v}", b.what(name), all.join(", ")))).collect::<anyhow::Result<_>>()?,
    };
    if let Some(w) = said.iter().find(|w| !all.contains(&w.as_str())) { return Err(wrong(&b.what(name), w, all)) }
    // In one order, so the same words in another are the same gun.
    Ok(all.iter().filter(|a| said.iter().any(|s| s == *a)).map(|a| a.to_string()).collect())
}

/// The gun a kit was made as.
pub(crate) fn gun_of(v: Value) -> Option<Gun> {
    let k = v.downcast_ref::<KitValue>()?;
    k.parts.iter().find_map(|p| match crate::forge::of(&p.1)? { Thing::Gun(g) => Some((**g).clone()), _ => None })
}

/// How far ahead of where a long gun names it the other hand has its front, for its fingers to go round what is there and not
/// over its end, and how far it stays behind the muzzle, metres.
const AHEAD: [(&str, f64); 3] = [("smg", -0.006), ("rifle", -0.010), ("scifi", 0.020)];
const BEHIND: f64 = 0.078;
/// How far under its place on a short gun the other hand has the first one's, its own first finger under the guard.
const LOWER: f64 = 0.018;

/// How a hand has a gun: the first on a figure its grip and trigger, another what is ahead of that.
pub(crate) fn held(g: &Gun, f: &FigureRecipe, h: &mut HoldRecipe) -> anyhow::Result<()> {
    let on = |p: &Worn| crate::forge::of(&p.part.shape).is_some_and(|t| matches!(t, Thing::Gun(x) if x.kind == g.kind));
    let bone = f.parts.iter().find(|p| on(p)).and_then(|p| p.bone.clone()).ok_or_else(|| anyhow::anyhow!("grip(): {} has no {} yet: f.socket(\"grip_r\", \"hand_r\"), f.add(g, at=\"grip_r\"), then f.grip(\"hand_r\", g)", f.name, g.kind))?;
    let (b, from) = g.bench();
    let at = |n: &str| b.points.iter().find(|p| p.name == n).map(|p| place(p.at, from));
    let (s, c) = b.lean.to_radians().sin_cos();
    let side = if crate::rig::hand::side_of(&h.hand) == Some(0) { -1. } else { 1. };
    if !f.holds.iter().any(|o| o.trigger.is_some()) {
        h.kind = Some(crate::rig::grip::Kind::Pistol);
        h.axis = h.axis.or(Some([0., -s, c]));
        h.trigger = h.trigger.or(at("finger"));
        h.sight = at("aim");
        h.thumb = h.thumb.or(at("thumb").map(|[x, y, z]| [x * side, y, z]));
        return Ok(());
    }
    h.what = Some(bone);
    h.kind = h.kind.or(Some(crate::rig::grip::Kind::Power));
    // A handle that stands is taken from its side; what lies along the barrel from below, on ahead of the middle: the
    // further out it is, the less that wrist is bent back.
    let handle = g.has("foregrip");
    // What the other hand has is of the barrel.
    let ahead = g.donor("barrel").kind;
    let short = matches!(ahead.as_str(), "pistol" | "revolver" | "flintlock");
    let room = at("grip_off").zip(at("muzzle")).map_or(0., |(g, m)| (g[1] - m[1] - BEHIND).max(0.));
    // What a hand has to stay on or clear of is right where the gun names its place.
    let kind = ahead.as_str();
    let on = if handle || short || g.has("bipod") { 0. } else { AHEAD.iter().find(|a| a.0 == kind).map_or(0., |a| a.1.min(room)) };
    h.at = h.at.or(at("grip_off").map(|[x, y, z]| if short { [x, y, z - LOWER] } else { [x, y - on, z] }));
    // The hand comes from behind and beside, so its fingers go round slantwise, and its palm looks a little back at the
    // elbow. On another hand's fingers it lies as that one does, its thumb ahead.
    // Under what is flat below it lies flatter, or only an edge of that would be on the palm.
    let (lies, looks) = match kind { "rifle" | "smg" if !g.has("bipod") => (32., 28.), "scifi" => (48., 36.), _ => (40., 36.) };
    let way = |deg: f64| deg.to_radians().sin_cos();
    h.axis = h.axis.or(Some(if handle { [0., 0., 1.] } else if short { let (s, c) = way(8.); [0., -s, c] } else { let (s, c) = way(lies); [-side * s, -c, 0.] }));
    // Both thumbs lie ahead on the side the second hand comes from, its own under the first's.
    if !handle { h.thumb = h.thumb.or(at("thumb_off").map(|[x, y, z]| [-x * side, y - on, z])) }
    h.palm = h.palm.or(Some(if handle || short { [side, 0., 0.] } else { let (s, c) = way(looks); [-side * s, 0., c] }));
    Ok(())
}

/// The mesh of a figure with the space each gun of it was made in, as `own_space` lays it down.
pub(crate) fn with_own(r: &FigureRecipe, f: &Figure) -> Mesh {
    let mut m = f.mesh.clone();
    own_space(r, f, &mut m);
    if !r.parts.is_empty() && r.parts.iter().all(|w| is_gun(&w.part)) { looked_at(&mut m) }
    m
}

fn is_gun(p: &Part) -> bool { matches!(crate::forge::of(&p.shape), Some(Thing::Gun(_))) }

/// The same for an asset, of guns alone.
pub(crate) fn lay(a: &AssetRecipe, m: &mut Mesh) { if !a.parts.is_empty() && a.parts.iter().all(is_gun) { looked_at(m) } }

/// How far ahead of the hand what one who aims looks at from near ends, metres.
const NEAR: f32 = -0.19;

/// Lays what is before the eye of one who holds it half again as fine as what is far out along the barrel, and what lies
/// inside another part, where no one sees it, half as fine ([`crate::tex::uv::FINER`]).
fn looked_at(m: &mut Mesh) {
    let tree = Bvh::of(m).wide();
    // As light falls, evenly round a face's own way.
    let ways: [V3; 24] = std::array::from_fn(|i| { let u = (i as f32 + 0.5) / 24.; let a = 2.399_963 * i as f32; [a.cos() * u.sqrt(), a.sin() * u.sqrt(), (1. - u).sqrt()] });
    let code: Vec<u32> = (0..m.faces()).into_par_iter().map(|t| {
        let p: [V3; 3] = std::array::from_fn(|k| m.positions[m.corner_verts[t * 3 + k] as usize]);
        let n = m.face_normal(t);
        let side = unit(if n[2].abs() < 0.9 { cross([0., 0., 1.], n) } else { cross([1., 0., 0.], n) });
        let up = cross(n, side);
        // From its middle and near its corners.
        let open = |w: [f32; 3]| {
            let from: V3 = std::array::from_fn(|k| p[0][k] * w[0] + p[1][k] * w[1] + p[2][k] * w[2] + n[k] * 2e-5);
            ways.iter().any(|d| tree.ray(from, std::array::from_fn(|k| side[k] * d[0] + up[k] * d[1] + n[k] * d[2]), 0.6).is_none())
        };
        if !open([1. / 3.; 3]) && ![[0.9, 0.05, 0.05], [0.05, 0.9, 0.05], [0.05, 0.05, 0.9]].into_iter().any(open) { return 2 }
        0
    }).collect();
    // What is hidden is so by whole smooth faces, or a barrel would be cut to ribbons where it goes into something.
    let mut of: Vec<usize> = (0..m.faces()).collect();
    fn root(of: &mut [usize], mut x: usize) -> usize { while of[x] != x { of[x] = of[of[x]]; x = of[x] } x }
    let e = Edges::new(m);
    for (f, g) in (0..e.len()).filter(|i| e.kind(m, *i) == EdgeKind::Manifold).filter_map(|i| e.twin_faces(i)) {
        let (f, g) = (f as usize, g as usize);
        if dot(m.face_normal(f), m.face_normal(g)) > 0.86 { let (a, b) = (root(&mut of, f), root(&mut of, g)); of[a.max(b)] = a.min(b) }
    }
    let mut had = vec![[0f32; 2]; m.faces()];
    for (f, c) in code.iter().enumerate() { let (r, a) = (root(&mut of, f), m.face_area(f)); had[r][0] += a; if *c == 2 { had[r][1] += a } }
    let code = (0..m.faces()).map(|f| {
        let [all, hidden] = had[root(&mut of, f)];
        let y = (0..3).map(|k| m.positions[m.corner_verts[f * 3 + k] as usize][1]).sum::<f32>() / 3.;
        if hidden > all * 0.7 { 2 } else if y > NEAR { 3 } else { 0 }
    }).collect();
    m.set_layer(crate::tex::uv::CLOSE, Domain::Face, Data::U32(Arc::new(code)));
}

/// A gun on a body is painted as it was made, wherever a hand has it: its marks, its engraving and its wear are told in its
/// own space. Says for each point of it where it was there, and how its corners faced.
fn own_space(r: &FigureRecipe, f: &Figure, m: &mut Mesh) {
    let guns: Vec<(usize, &str)> = r.parts.iter().filter(|w| w.part.xf == Xf::IDENTITY && crate::forge::of(&w.part.shape).is_some_and(|t| matches!(t, Thing::Gun(g) if g.only.is_none())))
        .filter_map(|w| Some((f.joint(w.bone.as_ref()?)?, w.part.mat.as_str()))).collect();
    if guns.is_empty() { return }
    let rest = globals(&f.joints, &f.rest());
    let (Some(part), Some(normal)) = (m.u32s("part").map(<[u32]>::to_vec), m.v3s("normal").map(<[V3]>::to_vec)) else { return };
    let (mut at, mut out) = (vec![[f32::NAN; 3]; m.vertices()], normal.clone());
    for t in 0..m.faces() {
        let Some(name) = f.parts.get(part[t] as usize) else { continue };
        let v = [0, 1, 2].map(|k| m.corner_verts[t * 3 + k] as usize);
        let j = f.skin.get(v[0]).map_or(usize::MAX, |h| h[0].0 as usize);
        if !guns.iter().any(|g| g.0 == j && g.1 == name) { continue }
        let back = Trs::HERE.from(&rest[j]);
        for k in 0..3 {
            at[v[k]] = back.point(m.positions[v[k]]);
            out[t * 3 + k] = turn(back.r, normal[t * 3 + k]);
        }
    }
    let [a, o] = crate::tex::uv::OWN;
    m.set_layer(a, Domain::Point, Data::V3(Arc::new(at)));
    m.set_layer(o, Domain::Corner, Data::V3(Arc::new(out)));
}

/// Which kind each part of it is of: none when nothing was said of parts.
fn mixed<'v>(b: &Bound<'v>, kind: &str) -> anyhow::Result<Option<([String; 5], Option<String>)>> {
    let mut of: [String; 5] = std::array::from_fn(|_| kind.to_string());
    let part = b.get("part").filter(|v| !v.is_none()).map(|_| word(b, "part", "", SLOTS, None)).transpose()?;
    let Some(v) = b.get("parts").filter(|v| !v.is_none()) else { return Ok(part.map(|p| (of, Some(p)))) };
    if part.is_some() { anyhow::bail!("{}: a gun put together of parts, or one part= of a kind: not both", b.what("parts")) }
    let d = starlark::values::dict::DictRef::from_value(v).ok_or_else(|| anyhow::anyhow!("{} says of which kind each part is, such as {{\"barrel\": \"sniper\", \"grip\": \"revolver\"}}; {{}} is a {kind} in its own parts; not {v}", b.what("parts")))?;
    for (k, v) in d.iter() {
        let (Some(k), Some(v)) = (k.unpack_str(), v.unpack_str()) else { anyhow::bail!("{} is words: {{\"barrel\": \"sniper\"}}; not {k}: {v}", b.what("parts")) };
        let i = SLOTS[1..].iter().position(|s| *s == k).ok_or_else(|| if k == "body" { anyhow::anyhow!("{}: the body is of the gun's own kind: forge.gun({v:?}, parts=..)", b.what("parts")) } else { wrong(&format!("a part in {}", b.what("parts")), k, &SLOTS[1..]) })?;
        if !gun::KINDS.contains(&v) { return Err(wrong(&format!("the {k} in {}", b.what("parts")), v, gun::KINDS)) }
        of[i + 1] = v.to_string();
    }
    Ok(Some((of, None)))
}

/// How each looks when nothing more is said: its stock, its grip, its finish.
fn usual(kind: &str) -> (&'static str, &'static str, &'static str) {
    match kind {
        "revolver" => ("none", "wood", "blued"),
        "flintlock" => ("none", "wood", "steel"),
        "shotgun" => ("classic", "wood", "blued"),
        "rifle" => ("fixed", "polymer", "black"),
        "smg" => ("wire", "polymer", "black"),
        "sniper" => ("skeleton", "polymer", "olive"),
        "scifi" => ("none", "rubber", "white"),
        _ => ("none", "polymer", "black"),
    }
}

fn read<'v>(b: &Bound<'v>, heap: Heap<'v>) -> anyhow::Result<Gun> {
    if let Some(g) = b.get("kind").and_then(gun_of) {
        if let Some(n) = N[1..].iter().find(|n| b.get(n).is_some()) { anyhow::bail!("{}: this gun is made already; say it where it is made, forge.gun(.., {n}=..)", b.what(n)) }
        return Ok(g);
    }
    let kind = word(b, "kind", "pistol", gun::KINDS, None)?;
    let k = kind.as_str();
    let (stock, grip, finish) = usual(k);
    let grip = word(b, "grip", grip, gun::GRIPS, None)?;
    // Each part has for a hand what its own kind has, unless it is said for all.
    let mix = mixed(b, k)?.map(|(of, part)| Mix::new(of.map(|k| { let hand = if b.get("grip").is_some() { grip.clone() } else { usual(&k).1.to_string() }; [k, hand] }), part));
    let mut fit: Vec<&str> = if k == "sniper" { vec!["scope", "bipod"] } else { Vec::new() };
    let takes = match &mix {
        Some(m) => { let t = gun_mix::takes(m); if m.kind("barrel") == "sniper" && !fit.contains(&"bipod") { fit.push("bipod") } fit.retain(|f| t.contains(f) && (*f != "bipod" || m.kind("barrel") == "sniper")); t }
        None => gun::fits(k).to_vec(),
    };
    let fit = words(b, "fit", &fit, gun::FITS, heap)?;
    if let Some(w) = fit.iter().find(|w| !takes.contains(&w.as_str())) {
        let what = match &mix { Some(Mix { part: Some(p), .. }) => format!("{k}'s {p}"), Some(_) => format!("{k} with these parts"), None => k.to_string() };
        if takes.is_empty() { anyhow::bail!("{}: nothing goes on a {what}, not {w:?} either", b.what("fit")) }
        anyhow::bail!("{}: a {what} takes {}, not {w:?}", b.what("fit"), takes.join(", "))
    }
    let has = |w: &str| fit.iter().any(|f| f == w);
    for (p, q, r#where) in [("scope", "reddot", "on top"), ("foregrip", "bipod", "under the barrel")] {
        if has(p) && has(q) { anyhow::bail!("{}: {p:?} and {q:?} both go {}: one of them", b.what("fit"), r#where) }
    }
    let wear = match b.get("wear") {
        Some(v) => match v.unpack_str() {
            Some(s) => gun::WEARS.iter().find(|w| w.0 == s).map(|w| w.1).ok_or_else(|| wrong(&format!("{}, when a word,", b.what("wear")), s, &gun::WEARS.iter().map(|w| w.0).collect::<Vec<_>>()))?,
            None => crate::star_forge::within(b, "wear", 0.35, 0., 1.)?,
        },
        None => 0.35,
    };
    let length = match word(b, "length", "usual", gun::LENGTHS, None)?.as_str() { "short" => 0.78, "long" => 1.24, _ => 1. };
    Ok(Gun {
        length,
        barrel: { let k = mix.as_ref().map_or(k, |m| m.kind("barrel")); word(b, "barrel", "plain", gun::BARRELS, Some((&format!("{k}'s barrel")[..if mix.is_some() { k.len() + 9 } else { k.len() }], gun::barrels(k))))? },
        stock: match &mix { Some(m) => word(b, "stock", gun_mix::own_stock(m.kind("stock")), gun::STOCKS, None)?, None => word(b, "stock", stock, gun::STOCKS, Some((k, gun::stocks(k))))? },
        grip: mix.as_ref().map_or(grip, |m| m.of[4][1].clone()),
        finish: word(b, "finish", finish, gun::FINISHES, None)?,
        detail: word(b, "detail", "game", gun::DETAILS, None)?,
        wear, seed: b.uint("seed", 1, 0)?, only: None, kind, fit, mix,
    })
}

fn of(g: &Gun) -> Vec<&'static str> {
    let s = g.stuffs();
    gun::MATS.iter().copied().filter(|m| s.iter().any(|s| s.1 == *m)).collect()
}

fn part(g: &Gun, mat: &str, span: &Span) -> Part {
    let i = gun::MATS.iter().position(|m| *m == mat).expect("one of its stuffs") as u8;
    let shape = made(Op::Forged(Forged { what: Thing::Gun(Box::new(g.clone())), part: i }));
    Part { uv: crate::model::uv_of(&shape), shape, mat: mat.to_string(), inside: None, xf: Xf::IDENTITY, grain: 0, uvscale: 1., wear_all: 0., offset: false, span: span.clone() }
}

/// The painted materials of a gun by its finish, wear and seed: what `forge.paint` (star_arms.rs) answers when it is given
/// one. None when it is given anything else.
pub(crate) fn painted<'v>(args: &Args<'v>, kwargs: &Kw<'v>, heap: Heap<'v>) -> Option<anyhow::Result<Value<'v>>> {
    let g = gun_of(args.items.first().or_else(|| kwargs.get("gun")).copied()?)?;
    let paint = || gun_paint::paint(&g, &of(&g)).into_iter().map(|(n, m)| (n, MatValue(m))).collect::<Vec<_>>();
    Some(bind("paint", &["gun"], 1, &args.items, kwargs).map(|b| { b.get("gun"); heap.alloc(AllocDict(paint())) }))
}

const AO: f64 = 0.04;
const SHARP: f64 = 50.;

#[starlark_module]
pub fn guns(builder: &mut GlobalsBuilder) {
    /// A gun for a game, a kit for add(): "pistol", "revolver", "rifle", "shotgun", "smg", "sniper", "flintlock" or "scifi"; art_spec("guns") has the words that change it. Its origin is where the hand closes on the grip, the muzzle to -Y. figure.gun() makes one that moves.
    fn gun<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<KitValue> {
        let g = read(&bind("gun", N, 0, &args.items, &kwargs)?, eval.heap())?;
        Ok(kit(Thing::Gun(Box::new(g))))
    }
}

#[starlark_module]
pub fn figure_guns(builder: &mut MethodsBuilder) {
    /// Makes this figure a gun that moves: forge.gun()'s words or one it made, each moving part on a bone of its own, points for hands and attachments as sockets, painted, with lower levels of detail. `clips`: "fire", "reload", "inspect"; all when left out. `still="SM_Name"` makes an asset of the same gun at rest too, with box collision.
    fn gun<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("gun", F, 0, &args.items, &kwargs)?;
        let heap = eval.heap();
        let g = read(&b, heap)?;
        let which = words(&b, "clips", gun_act::CLIPS, gun_act::CLIPS, heap)?;
        let size = match b.get("size") { None => 0, Some(_) => { let s = b.uint("size", 2048, 256)?; if s.is_power_of_two() && s <= 8192 { s } else { anyhow::bail!("{} is 256, 512, 1024, 2048, 4096 or 8192, not {s}", b.what("size")) } } };
        let lods = match b.get("lods") {
            None => vec![0.5, 0.2],
            Some(v) => list(v, heap, &b.what("lods"))?.into_iter().map(|v| num(v, "gun() `lods`")).collect::<anyhow::Result<Vec<_>>>()?,
        };
        if lods.iter().any(|l| *l <= 0. || *l >= 1.) { anyhow::bail!("gun() `lods` are shares of the triangles, such as [.5, .2]") }
        let still = b.get("still").map(|_| b.string("still", "")).transpose()?;
        let (bench, from) = g.bench();
        let at = on(this, eval, |f, span| {
            if f.base.is_some() || f.human.is_some() || f.beast.is_some() || !f.bones.is_empty() || !f.parts.is_empty() {
                anyhow::bail!("gun() makes the whole of a figure and {} has a body already. For one in a hand: f.add(forge.gun({:?}), at=\"hand_r\")", f.name, g.kind);
            }
            for j in &bench.joints {
                f.bones.push(BoneRecipe { name: j.name.into(), parent: (!j.parent.is_empty()).then(|| j.parent.into()), at: Spot::At(place(j.at, from)), rot: [0.; 3], socket: false, span: span.clone() });
            }
            for p in &bench.points {
                let bone = bench.joints.iter().find(|j| j.name == p.bone).expect("a point on a joint");
                let [x, y, z] = place(p.at, bone.at);
                f.bones.push(BoneRecipe { name: p.name.into(), parent: Some(p.bone.into()), at: Spot::On(format!("{}+{x},{y},{z}", p.bone)), rot: p.rot, socket: true, span: span.clone() });
            }
            for (joint, mat) in g.stuffs() {
                let own = Gun { only: Some(joint.into()), ..g.clone() };
                f.parts.push(Worn { part: part(&own, mat, &span), on: None, bone: Some(joint.into()), hide: false, swing: None, bend: false, sink: 0., with: false, rides: false, plumb: None });
            }
            f.clips.extend(gun_act::clips(&g, &bench, &which, &span));
            f.texture = Some(gun_paint::texture(&g, &of(&g), size, span.clone()));
            f.done = Some(Finish { ao: AO * 0.55, sharp: SHARP, lods: lods.clone() });
            Ok(span)
        })?;
        if let Some(name) = still {
            let s = store(eval)?;
            let mut r = s.recipe.borrow_mut();
            if r.assets.iter().any(|a| a.name == name) { anyhow::bail!("an asset named {name:?} was already started") }
            if name.is_empty() || name.contains(['/', '\\', '.']) { anyhow::bail!("{} is a file name: letters, digits and _ ({name:?})", b.what("still")) }
            let hulls = bench.boxes.iter().map(|(c, [l, w, h], lean)| HullBox { size: [w * 0.001, l * 0.001, h * 0.001], xf: Xf::at_rot(place(*c, from), [*lean, 0., 0.]) }).collect();
            r.assets.push(AssetRecipe {
                name, parts: of(&g).into_iter().map(|m| part(&g, m, &at)).collect(), hulls,
                done: Some(Done { collide: Collide::Boxes, ao: AO * 0.55, sharp: SHARP, lods, shatter: None, tris: None }),
                texture: Some(gun_paint::texture(&g, &of(&g), size, at.clone())), stuffs: Vec::new(), scenic: false, span: at,
            });
        }
        Ok(this)
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_gun_in_a_hand_knows_where_it_was_made() {
        let e = crate::engine::Engine::default();
        let r = e.recipe("t.star", "g = forge.gun('pistol')\nf = Figure('SK_X')\nf.human(tris=8000)\nf.socket('grip_r', 'hand_r')\nf.add(g, at='grip_r')\nf.grip('hand_r', g)\nf.done()\n").unwrap();
        let f = e.figures(None, &r, &[]).unwrap()[0].figure.clone();
        let mut m = f.mesh.clone();
        own_space(&r.figures[0], &f, &mut m);
        let alone = e.build("t.star", "a = Asset('SM_X')\na.add(forge.gun('pistol'))\na.done(ao=0, collide='none')\n", &[]).unwrap().1[0].built.finished.mesh.bounds().unwrap();
        let at: Vec<V3> = m.v3s(crate::tex::uv::OWN[0]).unwrap().iter().filter(|p| !p[0].is_nan()).copied().collect();
        assert!(at.len() > 1000 && at.len() < m.vertices(), "{} points of {}", at.len(), m.vertices());
        for k in 0..3 {
            let (lo, hi) = at.iter().fold((f32::MAX, f32::MIN), |e, p| (e.0.min(p[k]), e.1.max(p[k])));
            assert!((lo - alone.0[k]).abs() < 1e-4 && (hi - alone.1[k]).abs() < 1e-4, "{k}: {lo} to {hi}, made {alone:?}");
        }
    }
}
