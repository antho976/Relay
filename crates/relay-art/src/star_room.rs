//! `room.*` in a recipe (`crate::world::room`): furniture, the pieces of rooms and whole rooms.

use crate::model::{solid as made, Op};
use crate::recipe::{AssetRecipe, Collide, Done, HullBox, Part, Placed, Recipe, Shape, Span};
use crate::star_forge::within;
use crate::star_solid::{seed, share};
use crate::starlib::*;
use crate::tex::stuff::Stuff;
use crate::tex::{Rgb, Texture};
use crate::world::room::{self, cook, light, paint, plan, seat, shell, shop::Only, small, soft, store as keep, table, Piece};
use crate::world::{Grown, Kind};
use allocative::Allocative;
use relay_mesh::math::{Xf, D3};
use starlark::environment::{GlobalsBuilder, Methods, MethodsBuilder, MethodsStatic};
use starlark::eval::Evaluator;
use starlark::values::none::NoneType;
use starlark::values::tuple::UnpackTuple;
use starlark::values::{Heap, NoSerialize, ProvidesStaticType, StarlarkPagablePanic, StarlarkValue, Value, ValueLike};
use starlark::{starlark_module, starlark_simple_value};
use starlark_derive::starlark_value;
use starlark_map::small_map::SmallMap;

type Args<'v> = UnpackTuple<Value<'v>>;
type Kw<'v> = SmallMap<String, Value<'v>>;

/// A piece of furniture or of a room, and how it is painted. `room.build("Chair", it)` finishes it; `a.add(it)` puts
/// it in an asset of the recipe's own.
#[derive(Debug, Clone, ProvidesStaticType, NoSerialize, Allocative, StarlarkPagablePanic)]
pub struct PieceValue {
    #[allocative(skip)]
    pub piece: Piece,
    #[allocative(skip)]
    pub looks: paint::Looks,
}
starlark_simple_value!(PieceValue);

impl std::fmt::Display for PieceValue {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result { write!(f, "room({} {} {:?})", self.piece.style, self.piece.kind, self.piece.size) }
}

#[starlark_value(type = "piece")]
impl<'v> StarlarkValue<'v> for PieceValue {
    fn get_methods() -> Option<&'static Methods> {
        static RES: MethodsStatic = MethodsStatic::new("piece_methods", piece_methods);
        Some(RES.methods())
    }

    fn get_attr(&self, attribute: &str, heap: Heap<'v>) -> Option<Value<'v>> {
        let s = self.piece.size;
        (attribute == "size").then(|| heap.alloc((s[0], s[1], s[2])))
    }
}

#[starlark_module]
fn piece_methods(builder: &mut MethodsBuilder) {
    /// What each of its materials is painted with: a.texture(it.paint()).
    fn paint<'v>(this: Value<'v>, heap: Heap<'v>) -> anyhow::Result<Value<'v>> {
        let p = this.downcast_ref::<PieceValue>().ok_or_else(|| anyhow::anyhow!("not a piece"))?;
        let mats = names(p).into_iter().filter_map(|n| Some((n.clone(), crate::star_tex::MatValue(paint::coats(&n, &p.looks)?))));
        Ok(heap.alloc(starlark::values::dict::AllocDict(mats.collect::<Vec<_>>())))
    }

    /// The names of its materials.
    fn mats<'v>(this: Value<'v>) -> anyhow::Result<Vec<String>> {
        Ok(names(this.downcast_ref::<PieceValue>().ok_or_else(|| anyhow::anyhow!("not a piece"))?))
    }
}

/// Every material of a piece once, its covers' too.
fn names(p: &PieceValue) -> Vec<String> {
    let mut v: Vec<String> = Vec::new();
    for n in room::mats(&p.piece).into_iter().map(|m| m.1).chain(soft::covers(&p.piece).into_iter().map(|c| c.0)) { if !v.iter().any(|x| x == n) { v.push(n.into()) } }
    v
}

fn shape(p: &Piece, only: Only, part: u8) -> Shape { made(Op::Grown(Grown { what: Kind::Room(Box::new(Piece { only, ..p.clone() })), part, level: 0 })) }

/// What `room.build()` made: the asset that stands still and one for each door, drawer or wheel.
#[derive(Debug, Clone, ProvidesStaticType, NoSerialize, Allocative, StarlarkPagablePanic)]
pub struct SetValue {
    #[allocative(skip)]
    pub of: Vec<Stood>,
}
starlark_simple_value!(SetValue);

/// One asset of a piece, where it stands in it.
#[derive(Debug, Clone)]
pub struct Stood { pub mesh: String, pub xf: Xf, pub kind: &'static str, pub props: serde_json::Map<String, serde_json::Value> }

impl std::fmt::Display for SetValue {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result { write!(f, "built({})", self.of.iter().map(|s| s.mesh.as_str()).collect::<Vec<_>>().join(", ")) }
}

#[starlark_value(type = "built")]
impl<'v> StarlarkValue<'v> for SetValue {
    fn get_methods() -> Option<&'static Methods> {
        static RES: MethodsStatic = MethodsStatic::new("built_methods", built_methods);
        Some(RES.methods())
    }

    fn get_attr(&self, attribute: &str, heap: Heap<'v>) -> Option<Value<'v>> {
        (attribute == "names").then(|| heap.alloc(self.of.iter().map(|s| s.mesh.clone()).collect::<Vec<_>>()))
    }
}

#[starlark_module]
fn built_methods(builder: &mut MethodsBuilder) {
    /// Puts it in the level once more, all its parts in their places.
    fn put<'v>(this: Value<'v>, at: Value<'v>, #[starlark(default = NoneType)] yaw: Value<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<NoneType> {
        let s = this.downcast_ref::<SetValue>().ok_or_else(|| anyhow::anyhow!("not built"))?;
        let at = vecn::<3>(at, eval.heap(), "put() at")?;
        let yaw = if yaw.is_none() { 0. } else { num(yaw, "put() yaw")? };
        let st = store(eval)?;
        let span = here(eval, &st.file);
        place(&mut st.recipe.borrow_mut(), &s.of, at, yaw, &span);
        Ok(NoneType)
    }

    /// Its assets where they stand, for render(of=..).
    fn at<'v>(this: Value<'v>, at: Value<'v>, #[starlark(default = NoneType)] yaw: Value<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let heap = eval.heap();
        let s = this.downcast_ref::<SetValue>().ok_or_else(|| anyhow::anyhow!("not built"))?;
        let at = vecn::<3>(at, heap, "at() at")?;
        let yaw = if yaw.is_none() { 0. } else { num(yaw, "at() yaw")? };
        let list: Vec<Value<'v>> = s.of.iter().map(|p| {
            let (t, r) = euler(&Xf::at_rot(at, [0., 0., yaw]).then_after(&p.xf));
            heap.alloc(starlark::values::dict::AllocDict(vec![("of", heap.alloc(p.mesh.as_str())), ("at", heap.alloc((t[0], t[1], t[2]))), ("rot", heap.alloc((r[0], r[1], r[2])))]))
        }).collect();
        Ok(heap.alloc(list))
    }
}

/// Where a transform puts things and how it turns them, as `Xf::at_rot` takes it.
fn euler(x: &Xf) -> (D3, D3) {
    let m = &x.0;
    let near = |v: f64| { let r = (v * 1e4).round() / 1e4; if r == 0. { 0. } else { r } };
    let y = (-m[2][0]).clamp(-1., 1.).asin();
    let (rx, rz) = if m[2][0].abs() < 0.999999 { (m[2][1].atan2(m[2][2]), m[1][0].atan2(m[0][0])) } else { (0., (-m[0][1]).atan2(m[1][1])) };
    ([m[0][3], m[1][3], m[2][3]].map(near), [rx, y, rz].map(|a| near(a.to_degrees())))
}

pub(crate) fn place(r: &mut Recipe, of: &[Stood], at: D3, yaw: f64, span: &Span) {
    for s in of {
        let (at, rot) = euler(&Xf::at_rot(at, [0., 0., yaw]).then_after(&s.xf));
        r.placed.push(Placed { mesh: s.mesh.clone(), at, rot, kind: s.kind.into(), props: s.props.clone(), span: span.clone() });
    }
}

/// How a piece is finished.
#[derive(Debug, Clone)]
pub(crate) struct Finish { pub size: u32, pub lods: bool, pub collide: Collide, pub movers: bool }

impl Default for Finish { fn default() -> Finish { Finish { size: 2048, lods: true, collide: Collide::Convex(8), movers: true } } }

/// Makes the assets of a piece: what stands still, and each thing that moves with its origin on its pivot.
pub(crate) fn raise(r: &mut Recipe, stuffs: &mut Vec<Stuff>, name: &str, p: &PieceValue, f: &Finish, span: &Span) -> anyhow::Result<Vec<Stood>> {
    let all = room::split(&p.piece);
    let moving = f.movers && !all.movers.is_empty();
    let mut sets = vec![(name.to_string(), if moving { Only::Still } else { Only::All }, None)];
    if moving { sets.extend(all.movers.iter().enumerate().map(|(i, m)| (format!("{name}_{}", m.name), Only::Mover(i as u8), Some(m.clone())))) }
    let whole = all.reach(None);
    let mut out = Vec::new();
    for (name, only, mover) in sets {
        if let Some(prev) = r.assets.iter().find(|a| a.name == name) { anyhow::bail!("an asset named {name:?} was already started at {}", prev.span) }
        let which = match only { Only::Mover(i) => Some(i), _ => None };
        let parts = all.parts.iter().filter(|q| matches!(only, Only::All) || q.2 == which).map(|q| (q.1, shape(&p.piece, only, q.0)));
        let cloth = if which.is_none() { soft::covers(&p.piece) } else { Vec::new() };
        let mut called: Vec<(&str, String)> = Vec::new();
        let mut mats = Vec::new();
        // What moves is painted about its own pivot: from another place of each pattern, so that no two drawers wear the same marks.
        let looks = paint::Looks { seed: p.looks.seed + which.map_or(0, |i| 131 * (u32::from(i) + 1)), ..p.looks.clone() };
        let mut own = Vec::new();
        for (n, s) in parts.chain(cloth) {
            let mat = match called.iter().find(|c| c.0 == n) {
                Some(c) => c.1.clone(),
                None => {
                    let c = match paint::stuff(n, &p.looks) {
                        Some(s) => stuffed(stuffs, s, span),
                        None => {
                            mats.push((n.to_string(), paint::coats(n, &looks).ok_or_else(|| anyhow::anyhow!("nothing paints {n:?}"))?));
                            if let Some(s) = paint::sheen(n) { let now = stuffed(stuffs, s, span); if now != n { let k = mats.len() - 1; mats[k].0 = now.clone() } now } else { n.to_string() }
                        }
                    };
                    called.push((n, c.clone()));
                    c
                }
            };
            let uv = crate::model::uv_of(&s);
            own.push(Part { shape: s, mat, inside: None, xf: Xf::IDENTITY, grain: 0, uv, uvscale: 1., wear_all: 0., offset: true, span: span.clone() });
        }
        // As fine as the rest of it: a drawer's pictures are smaller.
        let share = which.map_or(1., |i| { let own = all.reach(Some(i)); let far = |b: &[D3; 2]| (0..3).map(|k| b[1][k] - b[0][k]).fold(0f64, f64::max); far(&own) / far(&whole).max(1e-6) });
        // The one wide drawer of a wardrobe has as many dots to the metre as the doors over it.
        let share = if which.is_some() && p.piece.kind == "wardrobe" { share.max(0.62) } else { share };
        let size = ((f.size as f64 * share * 1.15).max(1.).log2().round().exp2() as u32).clamp(256.min(f.size), f.size);
        let texture = (!mats.is_empty()).then(|| painted(mats, size, span));
        let done = Done { collide: if which.is_some() { Collide::Box } else { f.collide }, ao: 0.10, sharp: 50., lods: if f.lods { vec![0.] } else { Vec::new() }, shatter: None, tris: None };
        let hulls: Vec<HullBox> = if which.is_none() { shell::bodies(&p.piece).into_iter().map(|[a, b]| HullBox { size: std::array::from_fn(|k| b[k] - a[k]), xf: Xf::translate(std::array::from_fn(|k| (a[k] + b[k]) / 2.)) }).collect() } else { Vec::new() };
        let done = if hulls.is_empty() { done } else { Done { collide: Collide::Boxes, ..done } };
        r.assets.push(AssetRecipe { name: name.clone(), parts: own, hulls, done: Some(done), texture, stuffs: Vec::new(), scenic: false, span: span.clone() });
        out.push(match mover {
            None => Stood { mesh: name, xf: Xf::IDENTITY, kind: "Static", props: Default::default() },
            Some(m) => {
                let far = m.most * p.piece.open;
                let xf = if m.slides { Xf::translate(std::array::from_fn(|k| m.at[k] + m.axis[k] * far)) } else { Xf::translate(m.at).then_after(&room::shop::about([0.; 3], m.axis, far)) };
                let props = [("axis", serde_json::json!(m.axis)), (if m.slides { "slides" } else { "turns" }, serde_json::json!((m.most * 1e4).round() / 1e4))].into_iter().map(|(k, v)| (k.to_string(), v)).collect();
                Stood { mesh: name, xf, kind: "Moves", props }
            }
        });
    }
    Ok(out)
}

/// The name a stuff goes by: its own, or its own and a number where that is said of another already.
fn stuffed(all: &mut Vec<Stuff>, s: Stuff, span: &Span) -> String {
    let base = s.name.clone();
    for k in 1.. {
        let name = if k == 1 { base.clone() } else { format!("{base}{k}") };
        let now = Stuff { name: name.clone(), span: span.clone(), ..s.clone() };
        match all.iter().find(|x| x.name == name) {
            None => { all.push(now); return name }
            Some(x) if (Stuff { span: span.clone(), ..x.clone() }) == now => return name,
            _ => {}
        }
    }
    base
}

fn painted(mats: Vec<(String, crate::tex::Mat)>, size: u32, span: &Span) -> Texture {
    // Flames and embers have pictures to themselves, for they shine: small ones, since they are blurs of light.
    let shining = |n: &str| match n { "Fire" | "Firetorch" => Some(4), "Ember" => Some(8), _ => None };
    let sets = if mats.len() > 1 { mats.iter().filter_map(|m| shining(&m.0).map(|k| { let size = (size / k).max(256); crate::tex::Set { name: m.0.clone(), mats: vec![m.0.clone()], size, margin: (size / 256).clamp(2, 64) } })).collect() } else { Vec::new() };
    Texture { mats, over: Vec::new(), size, auto: false, quick: None, margin: (size / 256).clamp(2, 64), light: false, plain: false, high: Vec::new(), cage: None, dense: Vec::new(), keep: false, grain: 1., green: crate::tex::Green::Unreal, out: crate::tex::Out::Glb, lightmap: false, sets, span: span.clone() }
}

/// `a.add(piece, at=, rot=, mats={"Wood": "Oak"})`: each part of it in its material. False if it is no piece.
pub fn added<'v>(this: Value<'v>, args: &[Value<'v>], kwargs: &Kw<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<bool> {
    let Some(first) = args.first().copied().or_else(|| kwargs.get("shape").copied()) else { return Ok(false) };
    let Some(p) = first.downcast_ref::<PieceValue>() else { return Ok(false) };
    let b = bind("add", &["shape", "mats", "at", "rot", "m", "wear_all", "offset", "uvscale"], 1, args, kwargs)?;
    let xf = b.place(eval.heap())?;
    let own = names(p);
    let mut called: Vec<(String, String)> = own.iter().map(|n| (n.clone(), n.clone())).collect();
    if let Some(v) = b.get("mats") {
        let d = starlark::values::dict::DictRef::from_value(v).ok_or_else(|| anyhow::anyhow!("add() `mats` of a piece should be a dict from its own names ({}) to yours, not {v}", own.join(", ")))?;
        for (from, to) in d.iter() {
            let from = from.unpack_str().unwrap_or_default();
            let to = to.unpack_str().ok_or_else(|| anyhow::anyhow!("add() `mats`: a material's name is text"))?;
            called.iter_mut().find(|c| c.0 == from).ok_or_else(|| anyhow::anyhow!("add() `mats`: it has no {from:?}; it is of {}", own.join(", ")))?.1 = to.to_string();
        }
    }
    let mut all: Vec<(&str, Shape)> = room::mats(&p.piece).into_iter().map(|(i, n)| (n, shape(&p.piece, Only::All, i))).collect();
    all.extend(soft::covers(&p.piece));
    for (n, s) in all {
        let mat = called.iter().find(|c| c.0 == n).map_or(n.to_string(), |c| c.1.clone());
        let uv = crate::model::uv_of(&s);
        add_part(this, &b, s, mat, xf, uv, eval)?;
    }
    // What is not painted is said here, unless the recipe says it.
    let st = store(eval)?;
    let span = here(eval, &st.file);
    let mut stuffs = st.stuffs.borrow_mut();
    for (n, mat) in called {
        if let Some(s) = paint::stuff(&n, &p.looks) { if !stuffs.iter().any(|x| x.name == mat) { stuffs.push(Stuff { name: mat, span: span.clone(), ..s }) } }
    }
    Ok(true)
}

fn one_of(b: &Bound, name: &str, usual: &str, all: &[&str]) -> anyhow::Result<String> {
    let v = b.string(name, usual)?;
    if all.contains(&v.as_str()) { return Ok(v) }
    anyhow::bail!("{} is one of {}, not {v:?}{}", b.what(name), all.join(", "), nearest(&v, all).map(|n| format!("; did you mean {n:?}?")).unwrap_or_default())
}

fn color<'v>(b: &Bound<'v>, name: &str, heap: Heap<'v>) -> anyhow::Result<Option<Rgb>> { b.get(name).filter(|v| !v.is_none()).map(|v| crate::star_tex::color(v, heap, &b.what(name))).transpose() }

const DETAIL: [&str; 3] = ["high", "mid", "low"];

const LOOKS: &[&str] = &["style", "kind", "size", "n", "open", "fill", "age", "seed", "color", "cloth", "glow", "detail"];

/// How worn a style is when nothing is said.
pub(crate) fn years(style: &str) -> f64 { match style { "medieval" => 0.35, "modern" => 0.05, "worn" => 0.75, _ => 0.15 } }

pub(crate) fn looks(p: &Piece) -> paint::Looks { paint::Looks { style: p.style.clone(), age: p.age, seed: (p.seed % 1000) as u32, half: [p.size[0] / 2., p.size[1] / 2.], kind: if matches!(p.what.as_str(), "wall" | "floor" | "ceiling") { p.what.clone() } else { p.kind.clone() }, ..Default::default() } }

/// A piece as large, as full and as worn as one usually is.
pub(crate) fn plain(what: &str, kind: &str, style: &str) -> Piece {
    let size = match what { "seat" => seat::usual(kind, style), "table" | "desk" => table::usual(what, kind, style), "shelf" | "cupboard" => keep::usual(what, kind, style), "bed" | "rug" => soft::usual(what, kind, style), "things" => small::usual(kind), "wall" | "floor" | "ceiling" | "door" | "window" | "corner" => [2., shell::THICK, 3.], _ => light::usual(kind, style) };
    Piece { what: what.into(), kind: kind.into(), style: style.into(), size, n: 0, open: 0., fill: if what == "bed" { 1. } else { 0.7 }, age: years(style), seed: 1, with: Vec::new(), only: Only::All, detail: 0 }
}

fn piece<'v>(fname: &'static str, what: &str, kinds: &[&str], usual: &str, args: &Args<'v>, kwargs: &Kw<'v>, heap: Heap<'v>) -> anyhow::Result<PieceValue> {
    let b = bind(fname, LOOKS, 0, &args.items, kwargs)?;
    let style = one_of(&b, "style", "modern", &room::STYLES)?;
    let kind = one_of(&b, "kind", usual, kinds)?;
    let p = plain(what, &kind, &style);
    finish(&b, p, heap)
}

fn finish<'v>(b: &Bound<'v>, mut p: Piece, heap: Heap<'v>) -> anyhow::Result<PieceValue> {
    let shell = matches!(p.what.as_str(), "wall" | "floor" | "ceiling" | "door" | "window" | "corner");
    let share = |name: &str, usual: f64| if b.takes(name) { share(b, name, usual) } else { Ok(usual) };
    if let Some(v) = (!shell).then(|| b.get("size")).flatten() {
        let s = vecn::<3>(v, heap, &b.what("size"))?;
        for k in 0..3 {
            let (lo, hi) = (p.size[k] * 0.4, p.size[k] * if p.what == "kitchen" { 1.3 } else { 3.5 });
            if !(lo..=hi).contains(&s[k]) { anyhow::bail!("{} is (width, depth, height) in metres; one is usually ({}, {}, {}), and its {} goes from {:.2} to {:.2}, not {}", b.what("size"), p.size[0], p.size[1], p.size[2], ["width", "depth", "height"][k], lo, hi, s[k]) }
        }
        p.size = s;
    }
    if b.takes("n") {
        p.n = b.uint("n", 0, 0)?;
        if p.n > 12 { anyhow::bail!("{} is at most 12, not {}", b.what("n"), p.n) }
    }
    p.open = share("open", p.open)?;
    p.fill = share("fill", p.fill)?;
    p.age = share("age", p.age)?;
    p.seed = seed(b)? as u64;
    let detail = one_of(b, "detail", "high", &DETAIL)?;
    p.detail = DETAIL.iter().position(|d| *d == detail).unwrap_or(0) as u8;
    let looks = paint::Looks { color: color(b, "color", heap)?, cloth: color(b, "cloth", heap)?, glow: color(b, "glow", heap)?, ..looks(&p) };
    Ok(PieceValue { piece: p, looks })
}

fn level<'v>(what: &'static str, all: &[&str], args: &Args<'v>, kwargs: &Kw<'v>, heap: Heap<'v>) -> anyhow::Result<PieceValue> {
    let b = bind(what, &["style", "size", "of", "age", "seed", "color", "cloth", "glow", "detail"], 0, &args.items, kwargs)?;
    let style = one_of(&b, "style", "modern", &room::STYLES)?;
    let of = one_of(&b, "of", shell::usual(what, &style), all)?;
    let [x, y] = b.get("size").map_or(Ok([2., 2.]), |v| vecn::<2>(v, heap, &b.what("size")))?;
    if !(0.5..=8.).contains(&x) || !(0.5..=8.).contains(&y) { anyhow::bail!("{} is (x, y) in metres, each 0.5 to 8, not ({x}, {y})", b.what("size")) }
    let base = Piece { size: [x, y, 0.12], with: vec![of], ..plain(what, what, &style) };
    finish(&b, base, heap)
}

fn filled<'v>(what: &'static str, all: &[&str], args: &Args<'v>, kwargs: &Kw<'v>, heap: Heap<'v>) -> anyhow::Result<PieceValue> {
    let b = bind(what, &["style", "kind", "length", "open", "age", "seed", "color", "cloth", "glow", "detail"], 0, &args.items, kwargs)?;
    let style = one_of(&b, "style", "modern", &room::STYLES)?;
    let kind = one_of(&b, "kind", shell::usual(what, &style), all)?;
    let least = shell::hole(&kind)[0] + 0.4;
    let base = Piece { size: [within(&b, "length", 2., least, 6.)?, shell::THICK, 3.], with: vec![kind.clone()], ..plain(what, &kind, &style) };
    finish(&b, base, heap)
}

/// Places: one (x, y, z), (x, y, z, yaw), or a list of them.
fn places<'v>(v: Value<'v>, heap: Heap<'v>) -> anyhow::Result<Vec<[f64; 4]>> {
    let what = "build() `at`, a place (x, y, z), one with a yaw (x, y, z, 90), or a list of them,";
    let one = |v: Value<'v>| -> anyhow::Result<[f64; 4]> { let l = list(v, heap, what)?; if l.len() == 3 { let p = vecn::<3>(v, heap, what)?; Ok([p[0], p[1], p[2], 0.]) } else { vecn::<4>(v, heap, what) } };
    let l = list(v, heap, what)?;
    if l.first().is_some_and(|f| num(*f, "").is_ok()) { Ok(vec![one(v)?]) } else { l.into_iter().map(one).collect() }
}

#[starlark_module]
pub fn rooms(builder: &mut GlobalsBuilder) {
    /// Something to sit on. style: medieval modern worn scifi; kind: chair armchair stool bench office.
    fn chair<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, heap: Heap<'v>) -> anyhow::Result<PieceValue> {
        piece("chair", "seat", &seat::KINDS[..5], "chair", &args, &kwargs, heap)
    }

    /// A sofa of n= seats.
    fn sofa<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, heap: Heap<'v>) -> anyhow::Result<PieceValue> {
        piece("sofa", "seat", &seat::KINDS[5..], "sofa", &args, &kwargs, heap)
    }

    /// kind: dining round side coffee counter.
    fn table<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, heap: Heap<'v>) -> anyhow::Result<PieceValue> {
        piece("table", "table", &table::TABLES, "dining", &args, &kwargs, heap)
    }

    /// kind: writing (a drawer or two) work (pedestals of drawers).
    fn desk<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, heap: Heap<'v>) -> anyhow::Result<PieceValue> {
        piece("desk", "desk", &table::DESKS, "writing", &args, &kwargs, heap)
    }

    /// kind: bookcase wall rack; fill= how full of books and things, n= shelves.
    fn shelf<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, heap: Heap<'v>) -> anyhow::Result<PieceValue> {
        piece("shelf", "shelf", &keep::SHELVES, "bookcase", &args, &kwargs, heap)
    }

    /// kind: wardrobe cabinet drawers locker chest; open= how far.
    fn cupboard<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, heap: Heap<'v>) -> anyhow::Result<PieceValue> {
        piece("cupboard", "cupboard", &keep::CUPBOARDS, "wardrobe", &args, &kwargs, heap)
    }

    /// kind: single double bunk pallet; its head is at +y, fill=0 without its blanket.
    fn bed<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, heap: Heap<'v>) -> anyhow::Result<PieceValue> {
        piece("bed", "bed", &soft::BEDS, "double", &args, &kwargs, heap)
    }

    /// kind: table floor ceiling (hangs from its origin) wall (on a wall at y = 0) candle lantern.
    fn lamp<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, heap: Heap<'v>) -> anyhow::Result<PieceValue> {
        piece("lamp", "lamp", &light::KINDS, "table", &args, &kwargs, heap)
    }

    /// kind: woven plain round hide.
    fn rug<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, heap: Heap<'v>) -> anyhow::Result<PieceValue> {
        piece("rug", "rug", &soft::RUGS, "woven", &args, &kwargs, heap)
    }

    /// Small things: banner curtain supper papers glassware bottles barrel bucket plant picture chains tank monitor straw casks menu slippers bedside view.
    fn things<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, heap: Heap<'v>) -> anyhow::Result<PieceValue> {
        piece("things", "things", &small::KINDS, "supper", &args, &kwargs, heap)
    }

    /// A run of kitchen units 0.6 m wide, its back on a wall at y = 0: units=["tall", "base", "sink", ..].
    fn kitchen<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, heap: Heap<'v>) -> anyhow::Result<PieceValue> {
        let b = bind("kitchen", &["style", "units", "open", "fill", "age", "seed", "color", "cloth", "glow", "detail", "size", "n"], 0, &args.items, &kwargs)?;
        let style = one_of(&b, "style", "modern", &room::STYLES)?;
        let units = match b.get("units") {
            None => cook::usual_run(&style),
            Some(v) => list(v, heap, &b.what("units"))?.into_iter().map(|u| {
                let u = u.unpack_str().unwrap_or_default();
                if cook::UNITS.contains(&u) { Ok(u.to_string()) } else { Err(anyhow::anyhow!("{} are of {}, not {u:?}{}", b.what("units"), cook::UNITS.join(", "), nearest(u, &cook::UNITS).map(|n| format!("; did you mean {n:?}?")).unwrap_or_default())) }
            }).collect::<anyhow::Result<Vec<_>>>()?,
        };
        if units.is_empty() || units.len() > 12 { anyhow::bail!("{} is 1 to 12 of them, not {}", b.what("units"), units.len()) }
        let size = cook::size(&units, &style);
        let p = Piece { what: "kitchen".into(), kind: "run".into(), size, age: years(&style), style, n: 0, open: 0., fill: 0.6, seed: 1, with: units, only: Only::All, detail: 0 };
        finish(&b, p, heap)
    }

    /// A wall from x = 0 to length=, its face at y = 0 looking to -y. kind: solid door window; of: timber stone plaster panelled brick tile panel; hole= which door or window it is for.
    fn wall<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, heap: Heap<'v>) -> anyhow::Result<PieceValue> {
        let b = bind("wall", &["style", "kind", "length", "height", "of", "hole", "age", "seed", "color", "cloth", "glow", "detail"], 0, &args.items, &kwargs)?;
        let style = one_of(&b, "style", "modern", &room::STYLES)?;
        let kind = one_of(&b, "kind", "solid", &shell::WALLS)?;
        let of = one_of(&b, "of", shell::usual("wall", &style), &shell::MADE)?;
        let hole = match kind.as_str() { "solid" => String::new(), "door" => one_of(&b, "hole", shell::usual("door", &style), &shell::DOORS)?, _ => one_of(&b, "hole", shell::usual("window", &style), &shell::WINDOWS)? };
        let most = if kind == "solid" { 0.5 } else { shell::hole(&hole)[0] + 0.4 };
        let size = [within(&b, "length", 2., most, 6.)?, shell::THICK, within(&b, "height", 3., 2.7, 5.)?];
        finish(&b, Piece { size, with: vec![of, hole], ..plain("wall", &kind, &style) }, heap)
    }

    /// A floor from (0, 0) to size=(x, y), walked on at z = 0. of: planks flagstone tile concrete deck.
    fn floor<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, heap: Heap<'v>) -> anyhow::Result<PieceValue> {
        level("floor", &shell::FLOORS, &args, &kwargs, heap)
    }

    /// A ceiling over (0, 0) to size=(x, y), put at the walls' height. of: beams stone plaster tile deck.
    fn ceiling<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, heap: Heap<'v>) -> anyhow::Result<PieceValue> {
        level("ceiling", &shell::CEILINGS, &args, &kwargs, heap)
    }

    /// A door in its frame, put where the wall with its hole is; the leaf is a part of its own. kind: plank bars flush glazed slide.
    fn door<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, heap: Heap<'v>) -> anyhow::Result<PieceValue> {
        filled("door", &shell::DOORS, &args, &kwargs, heap)
    }

    /// A window, put where the wall with its hole is; what opens is a part of its own. kind: leaded barred casement sash slit.
    fn window<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, heap: Heap<'v>) -> anyhow::Result<PieceValue> {
        filled("window", &shell::WINDOWS, &args, &kwargs, heap)
    }

    /// What fills the corner outside where two walls meet.
    fn corner<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, heap: Heap<'v>) -> anyhow::Result<PieceValue> {
        let b = bind("corner", &["style", "height", "of", "age", "seed", "color", "cloth", "glow", "detail"], 0, &args.items, &kwargs)?;
        let style = one_of(&b, "style", "modern", &room::STYLES)?;
        let of = one_of(&b, "of", shell::usual("wall", &style), &shell::MADE)?;
        finish(&b, Piece { size: [shell::THICK, shell::THICK, within(&b, "height", 3., 2.7, 5.)?], with: vec![of], ..plain("corner", "corner", &style) }, heap)
    }

    /// A whole room, furnished and lit: "tavern" "bedroom" "cell" "laboratory" "office". size=(x, y) in steps of 2 m. Its pieces are assets
    /// named SM_<name>_<Piece>, all put in the level, and it adds renders: <name> and two closer ones.
    fn whole<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Vec<String>> {
        let b = bind("whole", &["kind", "name", "size", "seed", "pictures", "detail"], 1, &args.items, &kwargs)?;
        let kind = one_of(&b, "kind", "tavern", &plan::WHOLE)?;
        let least = plan::usual(&kind);
        let size = b.get("size").map_or(Ok(least), |v| vecn::<2>(v, eval.heap(), &b.what("size")))?;
        for k in 0..2 { if size[k] < least[k] || size[k] > 16. || size[k] % 2. != 0. { anyhow::bail!("{} is (x, y) in metres, even numbers from ({}, {}) to (16, 16) for a {kind}, not ({}, {})", b.what("size"), least[0], least[1], size[0], size[1]) } }
        let cap = kind[..1].to_uppercase() + &kind[1..];
        let name = b.string("name", &cap)?;
        if name.is_empty() || !name.chars().all(|c| c.is_ascii_alphanumeric() || c == '_') { anyhow::bail!("{} is a file name: letters, digits and _, not {name:?}", b.what("name")) }
        let most = b.uint("pictures", 2048, 1)?;
        if ![256, 512, 1024, 2048, 4096].contains(&most) { anyhow::bail!("{} is the side of its largest pictures, 256, 512, 1024, 2048 or 4096, not {most}", b.what("pictures")) }
        let detail = DETAIL.iter().position(|d| *d == one_of(&b, "detail", "high", &DETAIL).unwrap_or_default());
        let detail = match detail { Some(d) => d as u8, None => { one_of(&b, "detail", "high", &DETAIL)?; 0 } };
        let made = plan::whole(&kind, size, seed(&b)? as u64);
        let st = store(eval)?;
        let span = here(eval, &st.file);
        let mut r = st.recipe.borrow_mut();
        let mut stuffs = st.stuffs.borrow_mut();
        let mut names = Vec::new();
        for i in made.items {
            let p = PieceValue { piece: Piece { detail, ..i.piece }, looks: i.looks };
            let f = Finish { size: (i.size * most / 2048).max(256), ..Default::default() };
            let of = raise(&mut r, &mut stuffs, &format!("SM_{name}_{}", i.name), &p, &f, &span)?;
            for a in &i.at { place(&mut r, &of, [a[0], a[1], a[2]], a[3], &span) }
            names.extend(of.into_iter().map(|s| s.mesh));
        }
        for (n, ask) in made.renders {
            let n = n.replacen(&cap, &name, 1);
            if r.renders.iter().any(|x| x.name == n) { anyhow::bail!("two renders are named {n:?}: give this room a name=") }
            crate::render::ask::Ask::read(&ask).map_err(|e| anyhow::anyhow!("{e}"))?;
            r.renders.push(crate::recipe::RenderRecipe { name: n, ask: ask.as_object().cloned().unwrap_or_default(), span: span.clone() });
        }
        Ok(names)
    }

    /// Finishes a piece: SM_<name> stands still, SM_<name>_Door1 and the like move with their origin on their hinge; all
    /// painted, with sparser versions for far away and simple collision, and put at at= in the level.
    fn build<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<SetValue> {
        let b = bind("build", &["name", "piece", "at", "size", "lods", "parts", "hulls"], 2, &args.items, &kwargs)?;
        let name = b.string("name", "")?;
        if name.is_empty() || !name.chars().all(|c| c.is_ascii_alphanumeric() || c == '_') { anyhow::bail!("{} is a file name: letters, digits and _, not {name:?}", b.what("name")) }
        let name = if name.starts_with("SM_") { name } else { format!("SM_{name}") };
        let v = b.get("piece").expect("required");
        let p = v.downcast_ref::<PieceValue>().ok_or_else(|| anyhow::anyhow!("{} is made by room.chair(), room.table() and the like, not {v}", b.what("piece")))?;
        // What is longer than a man is tall is painted on a larger picture.
        let size = b.uint("size", if p.piece.what == "kitchen" && p.piece.size[0] > 1.9 { 4096 } else { 2048 }, 1)?;
        if ![256, 512, 1024, 2048, 4096].contains(&size) { anyhow::bail!("{} is the side of its pictures, 256, 512, 1024, 2048 or 4096, not {size}", b.what("size")) }
        let f = Finish { size, lods: b.bool("lods", true)?, movers: b.bool("parts", true)?, collide: Collide::Convex(within(&b, "hulls", 8., 1., 32.)? as u8) };
        let unset = kwargs.get("at").or_else(|| args.items.get(2)).is_some_and(|v| v.is_none());
        let at = match b.get("at") { Some(v) => places(v, eval.heap())?, None if unset => Vec::new(), None => vec![[0.; 4]] };
        let st = store(eval)?;
        let span = here(eval, &st.file);
        let of = raise(&mut st.recipe.borrow_mut(), &mut st.stuffs.borrow_mut(), &name, p, &f, &span)?;
        for a in at { place(&mut st.recipe.borrow_mut(), &of, [a[0], a[1], a[2]], a[3], &span) }
        Ok(SetValue { of })
    }
}
