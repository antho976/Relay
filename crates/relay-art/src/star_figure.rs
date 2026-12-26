//! `Figure(name)` in a recipe: something with bones. Bones from a template, a file or by hand;
//! skin grown from muscles or brought in; clips from keys, plans and other bodies' clips. Calls
//! are only noted here, as [`crate::starlib`]'s are; [`crate::rig::make`] and
//! [`crate::rig::act`] do them.

use crate::recipe::*;
use crate::rig::check::twin;
use crate::rig::clean::Clean;
use crate::rig::skeleton::{tall, template, Build};
use crate::star_solid::{reads, shape_of};
use crate::starlib::*;
use allocative::Allocative;
use relay_mesh::math::Xf;
use starlark::any::ProvidesStaticType;
use starlark::environment::{GlobalsBuilder, Methods, MethodsBuilder, MethodsStatic};
use starlark::eval::Evaluator;
use starlark::starlark_module;
use starlark::starlark_simple_value;
use starlark::values::dict::DictRef;
use starlark::values::none::NoneType;
use starlark::values::tuple::UnpackTuple;
use starlark::values::{Heap, NoSerialize, StarlarkPagablePanic, StarlarkValue, Value, ValueLike};
use starlark_derive::starlark_value;
use starlark_map::small_map::SmallMap;

type Args<'v> = UnpackTuple<Value<'v>>;
type Named<'v> = SmallMap<String, Value<'v>>;

#[derive(Debug, ProvidesStaticType, NoSerialize, Allocative, StarlarkPagablePanic)]
pub struct FigureHandle {
    index: usize,
    name: String,
}
starlark_simple_value!(FigureHandle);

impl std::fmt::Display for FigureHandle {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        write!(f, "Figure({:?})", self.name)
    }
}

#[starlark_value(type = "Figure")]
impl<'v> StarlarkValue<'v> for FigureHandle {
    fn get_methods() -> Option<&'static Methods> {
        static RES: MethodsStatic = MethodsStatic::new("figure_methods", |b| { figure_methods(b); crate::star_act::figure_acts(b); crate::star_gun::figure_guns(b); crate::star_mech::figure_robots(b); crate::star_vehicle::figure_vehicle(b) });
        Some(RES.methods())
    }

    fn get_attr(&self, attribute: &str, heap: Heap<'v>) -> Option<Value<'v>> {
        (attribute == "name").then(|| heap.alloc(self.name.as_str()))
    }
}

/// What `f.clip(name)` gives.
#[derive(Debug, ProvidesStaticType, NoSerialize, Allocative, StarlarkPagablePanic)]
pub struct ClipHandle {
    figure: usize,
    index: usize,
    name: String,
}
starlark_simple_value!(ClipHandle);

impl std::fmt::Display for ClipHandle {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        write!(f, "clip({:?})", self.name)
    }
}

#[starlark_value(type = "clip")]
impl<'v> StarlarkValue<'v> for ClipHandle {
    fn get_methods() -> Option<&'static Methods> {
        static RES: MethodsStatic = MethodsStatic::new("clip_methods", |b| { clip_methods(b); crate::star_act::clip_acts(b); crate::star_roam::clip_roams(b); crate::star_mech::clip_robots(b) });
        Some(RES.methods())
    }

    fn get_attr(&self, attribute: &str, heap: Heap<'v>) -> Option<Value<'v>> {
        (attribute == "name").then(|| heap.alloc(self.name.as_str()))
    }
}

/// Changes the figure a call is made on.
pub(crate) fn on<R>(this: Value, eval: &Evaluator, f: impl FnOnce(&mut FigureRecipe, Span) -> anyhow::Result<R>) -> anyhow::Result<R> {
    let h = this.downcast_ref::<FigureHandle>().ok_or_else(|| anyhow::anyhow!("not a Figure"))?;
    let s = store(eval)?;
    let at = here(eval, &s.file);
    f(&mut s.recipe.borrow_mut().figures[h.index], at)
}

/// Changes the figure whose clip a call is made on, told which clip it is.
pub(crate) fn on_clip<R>(this: Value, eval: &Evaluator, f: impl FnOnce(&mut FigureRecipe, usize) -> anyhow::Result<R>) -> anyhow::Result<R> {
    let h = this.downcast_ref::<ClipHandle>().ok_or_else(|| anyhow::anyhow!("not a clip"))?;
    f(&mut store(eval)?.recipe.borrow_mut().figures[h.figure], h.index)
}

/// Keys of a bone, and when `both` the same mirrored on its other side.
fn key(this: Value, eval: &Evaluator, bone: String, keys: Vec<KeyAt>, add: bool, both: bool) -> anyhow::Result<()> {
    if both {
        let Some(bone) = twin(&bone) else { anyhow::bail!("both=True needs a bone that says its side, such as upperarm_l, not {bone}") };
        let keys = keys.iter().map(|k| KeyAt { rot: k.rot.map(|[x, y, z]| [x, -y, -z]), at: k.at.map(|[x, y, z]| [-x, y, z]), ..k.clone() }).collect();
        act(this, eval, Act::Key { bone, keys, add })?;
    }
    act(this, eval, Act::Key { bone, keys, add })
}

/// Notes one more thing done to a clip.
pub(crate) fn act(this: Value, eval: &Evaluator, a: Act) -> anyhow::Result<()> {
    let h = this.downcast_ref::<ClipHandle>().ok_or_else(|| anyhow::anyhow!("not a clip"))?;
    let s = store(eval)?;
    let at = here(eval, &s.file);
    let mut r = s.recipe.borrow_mut();
    let acts = &mut r.figures[h.figure].clips[h.index].acts;
    if let Act::Key { bone, keys, add } = &a {
        // Keys of one bone given one by one are one curve, until something else is done.
        let same = acts.iter_mut().rev().take_while(|(a, _)| matches!(a, Act::Key { .. })).find_map(|(x, _)| match x {
            Act::Key { bone: b, keys, add: d } if b == bone && d == add => Some(keys),
            _ => None,
        });
        if let Some(old) = same {
            old.extend(keys.iter().cloned());
            return Ok(());
        }
    }
    acts.push((a, NoSpan(at)));
    Ok(())
}

/// A point, or a bone's name with how far from it.
pub fn spot<'v>(v: Value<'v>, heap: Heap<'v>, what: &str) -> anyhow::Result<Spot> {
    match v.unpack_str() {
        Some(s) => {
            let (s, up) = s.split_once('^').map_or((s, None), |(a, b)| (a, Some(b)));
            if up.is_some_and(|o| crate::rig::upright(o).is_none()) { anyhow::bail!("{what}: after ^ go three numbers, metres in the world's axes, such as \"hand_r^0,0,.15\"") }
            let (s, round) = s.split_once('@').map_or((s, None), |(a, b)| (a, Some(b)));
            if round.is_some_and(|r| r.trim().parse::<f64>().is_err()) {
                anyhow::bail!("{what}: after the @ go degrees round the bone, 0 in front, 90 outside, 180 behind: \"spine_04:.5@0\"");
            }
            if let Some((_, off)) = s.split_once('+') {
                if off.split(',').filter(|x| x.trim().parse::<f64>().is_ok()).count() != 3 {
                    anyhow::bail!("{what}: a place from a bone is \"hand_r+0,-0.1,0\", not {s:?}");
                }
            }
            Ok(Spot::On(v.unpack_str().expect("a string").to_string()))
        }
        None => Ok(Spot::At(vecn::<3>(v, heap, what)?)),
    }
}

/// Hair grown on a figure: of which kind, its colour if the recipe said one, and whether it is a head's.
pub type Grown = (String, Option<relay_mesh::math::V3>, bool);

/// The body human() made for a figure: what its paint is measured from. And what hair it was given as strands: of
/// which kind, its colour, and whether that is a head's.
pub fn human_of(v: Value, eval: &Evaluator) -> anyhow::Result<(crate::rig::human::build::HumanRecipe, Vec<Grown>)> {
    on(v, eval, |f, _| match &f.human {
        Some(h) => Ok(((**h).clone(), f.grooms.iter().map(|g| (g.kind.clone(), g.look.said.then_some(g.look.color), g.style.is_scalp())).collect())),
        None => anyhow::bail!("body() paints a body that human() made: call it after {}.human(...) or .beast(...). For another skin there is tex.like(\"skin\")", f.name),
    })
}

/// Whether it has a closed garment over its chest already: a painted top would only show at its collar.
pub fn shirted(v: Value, eval: &Evaluator) -> anyhow::Result<bool> {
    on(v, eval, |f, _| Ok(f.parts.iter().filter_map(|p| crate::cloth::fall_of(&p.part.shape)).any(|f| matches!(&f.cut, crate::recipe::Cut::Wear(w) if w.open.is_none() && ["shirt", "tshirt", "dress"].contains(&w.kind.as_str())))))
}

/// Whether it wears mail or plates, and so a quilted doublet under them.
pub fn armed(v: Value, eval: &Evaluator) -> anyhow::Result<bool> {
    on(v, eval, |f, _| Ok(!f.plates.is_empty() || f.clothes.iter().any(|c| { let n = c.mat.to_lowercase(); n.contains("mail") || n.contains("chain") })))
}

/// What the paint of a body says of its hair; the first that is made is what it is painted with.
pub fn hairs(v: Value, eval: &Evaluator, brows: Option<[f64; 3]>, stubble: f64) -> anyhow::Result<()> {
    on(v, eval, |f, _| { f.hairs.get_or_insert((brows, stubble)); Ok(()) })
}

/// The beast that beast() made for a figure, if one did.
pub fn beast_of(v: Value, eval: &Evaluator) -> anyhow::Result<Option<crate::rig::beast::build::BeastRecipe>> {
    if v.downcast_ref::<FigureHandle>().is_none() { return Ok(None) }
    on(v, eval, |f, _| Ok(f.beast.as_deref().cloned()))
}

/// A figure as far as it is made, as something its clothes can lie on; none when `v` is no figure.
pub fn body_of(v: Value, eval: &Evaluator) -> anyhow::Result<Option<Shape>> {
    if v.downcast_ref::<FigureHandle>().is_none() {
        return Ok(None);
    }
    let mut r = on(v, eval, |f, _| Ok(f.clone()))?;
    if r.base.is_none() && r.human.is_none() && r.beast.is_none() && r.lumps.is_empty() && r.parts.is_empty() {
        anyhow::bail!("{} has no body yet for cloth to lie on: make it first", r.name);
    }
    // Nothing that does not change its shape: the cloth would fall again for a clip or a moved line.
    // Nor buttons: what lies on them does not show them.
    let kept: Vec<bool> = r.parts.iter_mut().map(|p| crate::cloth::lain_on(&mut p.part.shape)).collect();
    // What a plate is of does not matter to what lies on it, only how many garments are under it.
    r.plates.iter_mut().for_each(|p| { p.after = kept.iter().take(p.after).filter(|k| **k).count(); (p.mat, p.trim, p.hide, p.span) = ("Plate".into(), None, false, Span::default()) });
    // Nor of shoes, nor how many triangles are hidden under them.
    r.shoes.iter_mut().for_each(|s| *s = ShoesRecipe { mat: "Shoe".into(), trim: None, under: None, post: None, lining: None, lace: None, metal: None, thread: None, stitch: false, hide: false, after: kept.iter().take(s.after).filter(|k| **k).count(), span: Span::default(), ..s.clone() });
    r.gloves.iter_mut().for_each(|s| *s = GlovesRecipe { mat: "Glove".into(), trim: None, lining: None, metal: None, thread: None, stitch: false, hide: false, after: kept.iter().take(s.after).filter(|k| **k).count(), span: Span::default(), ..s.clone() });
    let mut i = 0;
    r.parts.retain(|_| { i += 1; kept[i - 1] });
    r.parts.iter_mut().for_each(|p| (p.part.span, p.hide, p.swing) = (Span::default(), false, None));
    (r.name, r.faces, r.done, r.texture) = (String::new(), Vec::new(), None, None);
    r.clothes.iter_mut().for_each(|c| c.span = Span::default());
    // Cloth lies on the body, not on its hair.
    r.human.iter_mut().for_each(|h| (h.hair, h.shapes, h.bare_brow, h.bare_lid) = (None, Vec::new(), false, false));
    // Nor on what makes its fingertips round from near: on triangles smaller than its own threads it falls no better, and slower.
    r.human.iter_mut().for_each(|h| h.tris = h.tris.min(crate::rig::human::build::FAR));
    r.beast.iter_mut().for_each(|b| b.shapes = Vec::new());
    r.grooms.clear();
    r.hairs = None;
    r.beast.iter_mut().for_each(|b| b.strands = false);
    r.twist = None;
    r.bones.retain(|b| !b.socket || r.parts.iter().any(|p| matches!(&p.on, Some(Spot::On(s)) if s.split('+').next() == Some(b.name.as_str()))));
    Ok(Some(Shape::Solid(Box::new(Solid::Body(Box::new(r))))))
}

fn other(name: &str) -> String {
    twin(name).unwrap_or_else(|| name.to_string())
}

fn s_of(s: &str) -> Spot { Spot::On(s.to_string()) }

/// The same place on the other side: `upperarm_l:.4+.1,0,0@30`.
fn across(s: &Spot) -> Spot {
    match s {
        Spot::At([x, y, z]) => Spot::At([-x, *y, *z]),
        Spot::On(s) if s.contains('^') => {
            let (on, off) = s.split_once('^').expect("it has one");
            let Spot::On(on) = across(&Spot::On(on.to_string())) else { return s_of(s) };
            let [x, y, z] = crate::rig::upright(off).unwrap_or_default();
            Spot::On(format!("{on}^{},{y},{z}", -x))
        }
        Spot::On(s) => {
            let (at, round) = s.split_once('@').map_or((s.as_str(), None), |(a, b)| (a, Some(b)));
            let (at, off) = at.split_once('+').map_or((at, None), |(a, b)| (a, Some(b)));
            let (bone, share) = at.split_at(at.find(':').unwrap_or(at.len()));
            let mut to = format!("{}{share}", other(bone));
            if let Some(off) = off {
                let v: Vec<f64> = off.split(',').filter_map(|x| x.trim().parse().ok()).collect();
                to += &format!("+{},{},{}", -v[0], v[1], v[2]);
            }
            if let Some(round) = round {
                // Outside is outside on either arm; round the middle of the body the other side is the other way.
                if other(bone) == bone { to += &format!("@{}", -round.trim().parse::<f64>().unwrap_or(0.)) } else { to += &format!("@{round}") }
            }
            Spot::On(to)
        }
    }
}

/// How reach() holds a hand: a word or a way for its palm, and for its fingers.
fn held<'v>(b: &Bound<'v>, heap: Heap<'v>) -> anyhow::Result<Option<crate::rig::palm::Held>> {
    use crate::rig::palm::{way, Held, FINGERS, PALMS};
    if b.get("palm").is_none() && b.get("fingers").is_none() { return Ok(None) }
    if b.get("rot").is_some() { anyhow::bail!("reach() has palm= or fingers= and rot=, and each says how the hand is turned: take one of them") }
    let left = crate::rig::check::is_left(&b.string("bone", "")?);
    let one = |name: &str, all: &[&str]| -> anyhow::Result<Option<[f64; 3]>> {
        let Some(v) = b.get(name) else { return Ok(None) };
        let Some(w) = v.unpack_str() else { return vecn::<3>(v, heap, &b.what(name)).map(Some) };
        way(w, all, left).map(Some).ok_or_else(|| anyhow::anyhow!("{} is {}, or a way (x, y, z) in the model's axes, not {w:?}", b.what(name), all.iter().map(|a| format!("{a:?}")).collect::<Vec<_>>().join(", ")))
    };
    Ok(Some(Held { palm: one("palm", &PALMS)?, fingers: one("fingers", &FINGERS)? }))
}

/// A place that may move: one spot, or `[(time, spot), ..]`.
fn way<'v>(v: Value<'v>, heap: Heap<'v>, what: &str) -> anyhow::Result<Vec<(f64, Spot)>> {
    if v.unpack_str().is_some() {
        return Ok(vec![(0., spot(v, heap, what)?)]);
    }
    let items = list(v, heap, what)?;
    if items.len() == 3 && items.iter().all(|i| num(*i, "").is_ok()) {
        return Ok(vec![(0., spot(v, heap, what)?)]);
    }
    let keys = items.into_iter().map(|k| {
        let p = list(k, heap, what)?;
        if p.len() != 2 {
            anyhow::bail!("{what} is a place, or a list of (seconds, place)");
        }
        Ok((num(p[0], what)?, spot(p[1], heap, what)?))
    }).collect::<anyhow::Result<Vec<_>>>()?;
    if keys.is_empty() { anyhow::bail!("{what} is empty") } else { Ok(keys) }
}

fn ease_of(s: &str) -> anyhow::Result<Ease> {
    Ok(match s {
        "smooth" => Ease::Smooth,
        "stop" => Ease::Stop,
        "linear" => Ease::Linear,
        "hold" => Ease::Hold,
        "in" => Ease::In,
        "out" => Ease::Out,
        _ => anyhow::bail!("ease is \"smooth\", \"stop\", \"linear\", \"hold\", \"in\" or \"out\", not {s:?}"),
    })
}

pub(crate) fn texts<'v>(b: &Bound<'v>, name: &str, heap: Heap<'v>) -> anyhow::Result<Vec<String>> {
    match b.get(name) {
        None => Ok(Vec::new()),
        Some(v) if v.unpack_str().is_some() => Ok(vec![b.string(name, "")?]),
        Some(v) => list(v, heap, &b.what(name))?.into_iter().map(|x| x.unpack_str().map(str::to_string).ok_or_else(|| anyhow::anyhow!("{} should be names", b.what(name)))).collect(),
    }
}

fn pairs<'v, T>(b: &Bound<'v>, name: &str, read: impl Fn(Value<'v>) -> anyhow::Result<T>) -> anyhow::Result<Vec<(String, T)>> {
    let Some(v) = b.get(name) else { return Ok(Vec::new()) };
    let d = DictRef::from_value(v).ok_or_else(|| anyhow::anyhow!("{} should be a dict", b.what(name)))?;
    d.iter().map(|(k, v)| Ok((k.unpack_str().ok_or_else(|| anyhow::anyhow!("{} has names for keys", b.what(name)))?.to_string(), read(v)?))).collect()
}

fn above(v: f64, what: &str) -> anyhow::Result<f64> {
    if v > 0. { Ok(v) } else { anyhow::bail!("{what} should be above zero, is {v}") }
}

/// Lines as a recipe holds them.
fn looks<'v>(l: Vec<Vec<crate::star_lines::Look>>, heap: Heap<'v>) -> Vec<Vec<Value<'v>>> {
    l.into_iter().map(|l| l.into_iter().map(|p| heap.alloc(starlark::values::tuple::AllocTuple(p))).collect()).collect()
}

/// A muscle's options that bars and eggs share, and the muscle again on the other side.
fn lump<'v>(this: Value<'v>, b: &Bound<'v>, a: Spot, end: Option<Spot>, r: [f64; 3], eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<()> {
    let heap = eval.heap();
    let text = |n: &str| b.get(n).map(|_| b.string(n, "")).transpose();
    let one = LumpRecipe { bone: text("bone")?, a, b: end, r, rot: b.v3("rot", [0.; 3], heap)?, melt: b.f64("melt", 0.02)?.max(0.), mat: text("mat")?, hollow: b.bool("hollow", false)?, span: Span::default() };
    let both = b.bool("both", false)?;
    on(this, eval, |f, span| {
        let one = LumpRecipe { span, ..one };
        if both {
            f.lumps.push(LumpRecipe { bone: one.bone.as_deref().map(other), a: across(&one.a), b: one.b.as_ref().map(across), rot: [one.rot[0], -one.rot[1], -one.rot[2]], ..one.clone() });
        }
        f.lumps.push(one);
        Ok(())
    })
}

#[starlark_module]
fn figure_methods(builder: &mut MethodsBuilder) {
    /// A ready skeleton: "biped" (Unreal's mannequin names), "giant" (the same bones, built broader) or "quadruped", `height` tall; the rest are shares of the usual.
    fn skeleton<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        const N: &[&str] = &["kind", "height", "legs", "arms", "width", "head", "neck", "length", "fingers", "tail"];
        let b = bind("skeleton", N, 1, &args.items, &kwargs)?;
        let kind = b.string("kind", "")?;
        let one = |n: &str| above(b.f64(n, 1.)?, &b.what(n));
        let build = Build { height: above(b.f64("height", tall(&kind))?, "skeleton() `height`")?, legs: one("legs")?, arms: one("arms")?, width: one("width")?, head: one("head")?, neck: one("neck")?, length: one("length")?, fingers: b.bool("fingers", true)?, tail: b.uint("tail", if kind == "quadruped" { 5 } else { 0 }, 0)?.min(40) };
        let bones = template(&kind, &build).map_err(|e| anyhow::anyhow!(e))?;
        on(this, eval, |f, span| {
            if f.base.is_some() || !f.bones.is_empty() {
                anyhow::bail!("{} already has bones", f.name);
            }
            f.bones = bones.into_iter().map(|(name, parent, at)| BoneRecipe { name, parent, at: Spot::At(at.map(|x| x as f64)), rot: [0.; 3], socket: false, span: span.clone() }).collect();
            Ok(())
        })?;
        Ok(this)
    }

    /// A body made whole, skeleton and skin: "human", "child", "elf", "dwarf", "goblin", "orc", "ogre", "troll", "giant" or "toon". The rest of its build are shares or 0 to 1; `face` has sliders, 0 the usual, or a few words ("old, gaunt, broken nose"), and each `seed` is somebody else. `hunch`, 0 to 1, is how bent the back of an orc, an ogre or a troll is. What cap() and egg() add melts into it.
    fn human<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        const N: &[&str] = &["kind", "height", "masc", "muscle", "weight", "age", "legs", "arms", "shoulders", "hips", "head", "neck", "hands", "feet", "hunch", "face", "seed", "tris", "brows", "without"];
        let b = bind("human", N, 0, &args.items, &kwargs)?;
        let mut h = crate::star_human::human(&b)?;
        h.without = crate::star_flesh::without(&b, eval.heap())?;
        on(this, eval, |f, span| {
            if f.base.is_some() || !f.bones.is_empty() || !f.lumps.is_empty() {
                anyhow::bail!("human() comes first: it makes the skeleton and the skin, and {} already has some", f.name);
            }
            f.bones = crate::star_human::bones(&h, &span)?;
            // Brows and lashes are single hairs, but on a toon.
            (h.bare_brow, h.bare_lid) = (h.kind != "toon", h.kind != "toon");
            f.human = Some(Box::new(h));
            Ok(())
        })?;
        Ok(this)
    }

    /// Flesh that hangs on a human() body, in rolls with creases under them: "all", a place by name ("belly", "chest", "chins", "jowls", "arms"...), a list of them, or any "bone:share@degrees" for one lobe `wide` and hanging `drop` metres. `much`: 1 is as heavy as people get; `sag`: 0 firm, 1 hanging.
    fn fat<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("fat", &["at", "much", "sag", "folds", "wide", "drop", "both"], 0, &args.items, &kwargs)?;
        let heap = eval.heap();
        on(this, eval, |f, span| crate::star_flesh::fat(f, &b, heap, &span))?;
        Ok(this)
    }

    /// A mouth cut into the skin at a place: a lip, gums, `teeth` curved teeth in `rows` round it, a throat down into the dark. As `wide`, `high` and `deep` as the body lets it be, or in metres; `high` small for a slit, `turn=90` to stand it up. `long`, `bend`, `uneven`, `missing`: its teeth; `tongue` metres of tongue; `drawn` how much the skin round it is creased. Painted by itself, or by "Flesh" and "Fang" in texture().
    fn maw<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("maw", &["at", "wide", "high", "deep", "teeth", "long", "rows", "bend", "uneven", "missing", "lip", "tongue", "drawn", "turn", "both", "seed", "flesh", "fang"], 1, &args.items, &kwargs)?;
        on(this, eval, |f, span| crate::star_flesh::maw(f, &b, span))?;
        Ok(this)
    }

    /// An eye with lids anywhere on the skin, `size` metres across its ball. `open` and `sunk` from 0 to 1, `turn` degrees. Painted by itself, or by "Eyeball" in texture().
    fn eye<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("eye", &["at", "size", "open", "sunk", "turn", "both", "seed", "ball", "flesh"], 1, &args.items, &kwargs)?;
        on(this, eval, |f, span| crate::star_flesh::eye(f, &b, span))?;
        Ok(this)
    }

    /// Bone that grows out of the skin at a place or a list of them (a word, "shoulders", or "bone:share@degrees" with `reach` round it): `kind` "plates", "scutes" or "knobs", cracked, each stiff as the body bends, the skin sore and drawn round them. `much` of the place it covers, `size` metres across a plate, `thick`; `spikes` of the plates grow one, the longest `long`.
    fn crust<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("crust", &["at", "kind", "much", "size", "thick", "spikes", "long", "reach", "color", "both", "seed", "mat"], 1, &args.items, &kwargs)?;
        let heap = eval.heap();
        on(this, eval, |f, span| crate::star_flesh::crust(f, &b, heap, span))?;
        Ok(this)
    }

    /// What grows out of the skin and is hard: "horn", "spike", "claw", "tusk", "thorn", at a place or `many` of them in a row `to` another; claws and thorns `at="hands"` or `"feet"` are on every finger or toe. `long` and `thick` in metres; `bend` degrees it curves (330 is a ring), `turn` which way (0 up, 90 to its right, 180 down), `lean` how far it leans that way at its root.
    fn horn<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("horn", &["at", "kind", "long", "thick", "bend", "turn", "lean", "to", "many", "uneven", "both", "seed", "mat"], 1, &args.items, &kwargs)?;
        on(this, eval, |f, span| crate::star_flesh::horn(f, &b, span))?;
        Ok(this)
    }

    /// What the skin has on it, painted by texture(): with no kind the whole of it by `age`, `pores`, `wrinkles` and `veins` (1 is usual; a human() body has it unasked); with one, that at a place, `much` from 0 to 1: "scar", "cut", "stitches" (`long`, `turn`ed so many degrees from across), "drawn" tight round a hole `size` metres wide, "wrinkles", "veins", "sag", "warts", "sores", "moles"... `at` is a word ("hands", "back") or "bone:share@degrees" with a `reach`.
    fn skin<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("skin", &["kind", "at", "much", "size", "reach", "long", "turn", "both", "seed", "age", "pores", "wrinkles", "veins", "on"], 0, &args.items, &kwargs)?;
        let heap = eval.heap();
        on(this, eval, |f, span| crate::star_flesh::skin(f, &b, heap, span))?;
        Ok(this)
    }

    /// What lies on a figure, skin and clothes, painted by texture(), one call over another: "blood", "spatter", "runs", "smear", "soaked", "wet", "sweat", "mud", "grime", "dust", or "dead" for the skin under it. `much` from 0 to 1, `dry` from 0 fresh to 1, `turn`: the way it flew or was wiped, degrees from up; `color` makes it any liquid.
    fn stain<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("stain", &["kind", "at", "much", "reach", "turn", "dry", "color", "size", "both", "seed", "on"], 1, &args.items, &kwargs)?;
        let heap = eval.heap();
        on(this, eval, |f, span| crate::star_flesh::stain(f, &b, heap, span))?;
        Ok(this)
    }

    /// An animal or a monster made whole, skeleton and skin, as human() makes a person: "wolf", "horse", ... `height` is at the withers. `bulk`, `muscle` and `age` are 0 to 1, the rest shares of the kind's usual. What cap() and egg() add melts into it.
    fn beast<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = crate::star_beast::beast(&bind("beast", crate::star_beast::NAMES, 1, &args.items, &kwargs)?)?;
        on(this, eval, |f, span| {
            if f.base.is_some() || !f.bones.is_empty() || !f.lumps.is_empty() {
                anyhow::bail!("beast() comes first: it makes the skeleton and the skin, and {} already has some", f.name);
            }
            f.bones = crate::star_beast::bones(&b, &span)?;
            f.beast = Some(Box::new(b));
            Ok(())
        })?;
        Ok(this)
    }

    /// A drawing on the skin at a place, going with it in every clip: `what` is a word ("sun", "skull", "serpent"...; "band", "thorns", "knot"... go round the limb; "half", "eyes", "tears"... are face paint), an SVG path, or `text`. `kind` "tattoo", "paint" or "brand" (raised); `size` metres along its longer side (a band's height), `turn` degrees as a clock's hand, `round` a limb, `worn` from 0 fresh to 1 old, `glow` to shine; `on` another material than the skin.
    fn ink<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("ink", &["what", "at", "text", "font", "kind", "size", "turn", "round", "color", "much", "worn", "glow", "both", "seed", "on"], 0, &args.items, &kwargs)?;
        let heap = eval.heap();
        on(this, eval, |f, span| crate::star_flesh::ink(f, &b, heap, span))?;
        Ok(this)
    }

    /// Hair on a human() body, as strands: a style, `long` and `thick` times its usual, a `beard` from 0 to 1, and all else groom() takes. `solid=True` makes it of thick locks instead, few triangles and one plain mesh, as a "toon" has it anyway.
    fn hair<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let mut b = bind("hair", crate::star_groom::OF_HAIR, 1, &args.items, &kwargs)?;
        crate::star_groom::named(&mut b);
        let heap = eval.heap();
        on(this, eval, |f, span| {
            let Some(h) = &mut f.human else { anyhow::bail!("hair() grows on a human() body; on another, groom() with lines=, or add() a solid") };
            let solid = b.bool("solid", h.kind == "toon")?;
            f.grooms.retain(|g| !g.hair);
            let color = crate::star_groom::said(&b, heap)?;
            // The paint of thick locks is the body's: made already, it cannot have a colour that is said only now.
            if solid && color.is_some() && f.hairs.is_some() { anyhow::bail!("hair() says a colour after tex.body() has painted {}: call hair() before texture(), or say tex.body(f, hair=...)", f.name) }
            h.hair = if solid { Some(crate::star_human::hair(&b, color)?) } else { None };
            let own = |k: &str| f.grooms.iter().any(|g| g.kind == k);
            let plain = solid || h.kind == "toon";
            (h.bare_brow, h.bare_lid) = (!plain || own("brows"), !plain || own("lashes"));
            if !solid { f.grooms.extend(crate::star_groom::hair(&b, heap, span)?) }
            Ok(())
        })?;
        Ok(this)
    }

    /// Hair as strands, thousands of them: a head's by a style ("long", "bob", "ringlets", "braid"), or "brows", "lashes", "beard", "fur" on a material. All else has its style's usual.
    fn groom<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("groom", crate::star_groom::N, 0, &args.items, &kwargs)?;
        let heap = eval.heap();
        on(this, eval, |f, span| {
            let g = crate::star_groom::groom(&b, heap, span, None, f.beast.is_some())?;
            if f.beast.is_some() && g.on.is_none() && g.lines.is_empty() && matches!(g.kind.as_str(), "fur" | "mane") {
                crate::star_groom::coat(f, g);
                return Ok(());
            }
            if f.human.as_ref().is_some_and(|h| h.hair.is_some()) && g.style.is_scalp() && g.on.is_none() { anyhow::bail!("{} has hair(solid=True) already, thick locks as plain mesh: groom() is instead of it", f.name) }
            if let Some(h) = &mut f.human { h.bare_brow |= g.kind == "brows"; h.bare_lid |= g.kind == "lashes"; }
            f.grooms.push(g);
            Ok(())
        })?;
        Ok(this)
    }

    /// Bones that keep arms and legs in shape as they bend, moved by the others in every clip: `count` in each forearm, upper arm and thigh share out its roll (lowerarm_twist_01_l, as Unreal's), and with `bend` one at each elbow, knee, wrist, shoulder and hip turns half of what it does; with `fingers` one at each knuckle too.
    fn twist<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("twist", &["count", "bend", "fingers"], 0, &args.items, &kwargs)?;
        let (count, bend, fingers) = (b.uint("count", 1, 1)?, b.bool("bend", true)?, b.bool("fingers", false)?);
        if count > 3 {
            anyhow::bail!("twist() count is 1, 2 or 3 bones in each limb, got {count}");
        }
        on(this, eval, |f, span| { f.twist = Some(TwistRecipe { count, bend, fingers, span }); Ok(()) })?;
        Ok(this)
    }

    /// One more bone, at a point of the model or from a bone ("spine_03+0,0.1,0").
    fn bone<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("bone", &["name", "parent", "at", "rot"], 1, &args.items, &kwargs)?;
        let heap = eval.heap();
        let bone = BoneRecipe { name: b.string("name", "")?, parent: b.get("parent").map(|_| b.string("parent", "")).transpose()?, at: b.get("at").map_or(Ok(Spot::At([0.; 3])), |v| spot(v, heap, "bone() `at`"))?, rot: b.v3("rot", [0.; 3], heap)?, socket: false, span: Span::default() };
        on(this, eval, |f, span| { f.bones.push(BoneRecipe { span, ..bone }); Ok(()) })?;
        Ok(this)
    }

    /// A place on a bone to hold or fix things; no skin hangs on it.
    fn socket<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("socket", &["name", "bone", "at", "rot"], 2, &args.items, &kwargs)?;
        let heap = eval.heap();
        let parent = b.string("bone", "")?;
        // `at` is from the bone.
        let [x, y, z] = b.v3("at", [0.; 3], heap)?;
        let bone = BoneRecipe { name: b.string("name", "")?, at: Spot::On(format!("{parent}+{x},{y},{z}")), parent: Some(parent), rot: b.v3("rot", [0.; 3], heap)?, socket: true, span: Span::default() };
        on(this, eval, |f, span| { f.bones.push(BoneRecipe { span, ..bone }); Ok(()) })?;
        Ok(this)
    }

    /// A body from a file, to add to. `drop`: materials whose faces are left out.
    fn base<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("base", &["path", "drop", "clips", "turn", "scale"], 1, &args.items, &kwargs)?;
        let path = b.string("path", "")?;
        reads(eval, &path)?;
        let base = Base { path, drop: texts(&b, "drop", eval.heap())?, clips: b.bool("clips", true)?, turn: b.f64("turn", 0.)?, scale: above(b.f64("scale", 1.)?, "base() `scale`")?, span: Span::default() };
        on(this, eval, |f, span| {
            if f.base.is_some() || !f.bones.is_empty() {
                anyhow::bail!("base() comes first, once: {} already has bones", f.name);
            }
            f.base = Some(Base { span, ..base });
            Ok(())
        })?;
        Ok(this)
    }

    /// Where a bone the recipe made is, or a place from it.
    fn at<'v>(#[starlark(this)] this: Value<'v>, place: &str, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<(f64, f64, f64)> {
        on(this, eval, |f, _| crate::star_lines::place(&f.bones, place, 0)).map(|p| (p.at[0], p.at[1], p.at[2]))
    }

    /// A line over the body through places that say how far round their bone they are: "calf_l:.3@45" is a third down the shin, half way from its front to its outside. For tex.inlay and all else that takes a line; `both`: the other side's too.
    fn line<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Vec<Vec<Value<'v>>>> {
        let b = bind("line", &["places", "both"], 1, &args.items, &kwargs)?;
        let heap = eval.heap();
        let said = list(b.get("places").expect("required"), heap, "line() `places`")?;
        let said = said.iter().map(|v| v.unpack_str().map(str::to_string).ok_or_else(|| anyhow::anyhow!("line() goes through places such as \"spine_03@30\", not {v}: points need no line(), give them as they are"))).collect::<anyhow::Result<Vec<_>>>()?;
        if said.len() < 2 { anyhow::bail!("line() goes through two places or more") }
        let l = on(this, eval, |f, _| Ok(crate::star_panel::drawn(f, &said, false, "line()")?.into_iter().map(|p| p.0).collect::<Vec<_>>()))?;
        Ok(looks(if b.bool("both", false)? { vec![crate::star_lines::other(&l), l] } else { vec![l] }, heap))
    }

    /// A line right round a place, `tilt` metres farther along the bone in front (or at `turn` degrees round it) and as much less behind.
    fn ring<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Vec<Vec<Value<'v>>>> {
        let b = bind("ring", &["place", "tilt", "turn", "both"], 1, &args.items, &kwargs)?;
        let (at, tilt, turn) = (b.string("place", "")?, b.f64("tilt", 0.)?, b.f64("turn", 0.)?);
        let at = if at.contains('@') { at } else { format!("{at}@0") };
        let l = on(this, eval, |f, _| Ok(crate::star_lines::ring(&crate::star_lines::place(&f.bones, &at, 0)?, tilt, turn)))?;
        Ok(looks(if b.bool("both", false)? { vec![crate::star_lines::other(&l), l] } else { vec![l] }, eval.heap()))
    }

    /// The seams a tailor would sew on this body, by name, on both sides of it: "suit", or "princess", "waist", "hood".
    fn seams<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Vec<Vec<Value<'v>>>> {
        let said = args.items.iter().map(|v| v.unpack_str().map(str::to_string).ok_or_else(|| anyhow::anyhow!("seams() takes names: {}", crate::star_lines::names()))).collect::<anyhow::Result<Vec<_>>>()?;
        if said.is_empty() { anyhow::bail!("seams() takes names: {}", crate::star_lines::names()) }
        let l = on(this, eval, |f, _| crate::star_lines::seams(f, &said))?;
        Ok(looks(l, eval.heap()))
    }

    /// A muscle from one place to another, `r` thick at the first and `r2` at the second. It moves with `bone`, or the bone it starts from.
    fn cap<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        const N: &[&str] = &["a", "b", "r", "r2", "bone", "melt", "mat", "hollow", "both", "rot"];
        let b = bind("cap", N, 3, &args.items, &kwargs)?;
        let heap = eval.heap();
        let r = above(b.f64("r", 0.)?, "cap() `r`")?;
        let r2 = above(b.f64("r2", r)?, "cap() `r2`")?;
        let none = Value::new_none();
        let (a, e) = (spot(b.get("a").unwrap_or(none), heap, "cap() `a`")?, spot(b.get("b").unwrap_or(none), heap, "cap() `b`")?);
        lump(this, &b, a, Some(e), [r, r2, 0.], eval)?;
        Ok(this)
    }

    /// A muscle like an egg, `r` one half size or three.
    fn egg<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        const N: &[&str] = &["at", "r", "rot", "bone", "melt", "mat", "hollow", "both"];
        let b = bind("egg", N, 2, &args.items, &kwargs)?;
        let heap = eval.heap();
        let none = Value::new_none();
        let v = b.get("r").unwrap_or(none);
        let r = match num(v, "") { Ok(n) => [n; 3], Err(_) => vecn::<3>(v, heap, "egg() `r`")? };
        if r.iter().any(|x| *x <= 0.) {
            anyhow::bail!("egg() `r` should be above zero");
        }
        let a = spot(b.get("at").unwrap_or(none), heap, "egg() `at`")?;
        lump(this, &b, a, None, r, eval)?;
        Ok(this)
    }

    /// How the muscles' skin is made: points `cell` apart, `soft` smoothing steps, at most about `tris` triangles.
    fn grow<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("grow", &["cell", "soft", "tris"], 0, &args.items, &kwargs)?;
        let g = GrowRecipe { cell: b.f64("cell", 0.)?.max(0.), soft: b.uint("soft", 1, 0)?.min(20), tris: b.f64("tris", 0.)?.max(0.) as u32, span: Span::default() };
        on(this, eval, |f, span| { f.grow = Some(GrowRecipe { span, ..g }); Ok(()) })?;
        Ok(this)
    }

    /// A solid worn or held. At a place such as "spine_04:.5@0" (a bone, how far along it, degrees round it) it is mounted on the outermost of what is there: its z is out of the surface, its y up; `bend`: bent to it, `sink`: so many metres in. At a bone it is held by that bone (at a socket, in the socket's axes); at a point as the body's skin under it is; `bone` says which (a name, "body", or "auto": the bones nearest each part). `hide`: skin a garment covers is left out, as it is unless you say not; with True so is what is inside a closed solid, the head in a helmet. `swing`: True, or how much (0 to 2): it hangs free and swings in every clip, on at most `bones` bones put in for it.
    fn add<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        const N: &[&str] = &["shape", "mat", "at", "rot", "bone", "inside", "uv", "uvscale", "wear_all", "both", "hide", "swing", "bones", "bend", "sink"];
        // A kit: each of its parts in its own stuff, all in one place.
        if let Some(k) = args.items.first().copied().or_else(|| kwargs.get("shape").copied()).and_then(|v| v.downcast_ref::<crate::star_world::KitValue>()) {
            let b = bind("add", &["shape", "mats", "at", "rot", "bone", "uvscale", "wear_all", "both", "sink"], 1, &args.items, &kwargs)?;
            let (heap, names) = (eval.heap(), k.named(&b)?);
            let at = b.get("at").map(|v| spot(v, heap, "add() `at`")).transpose()?;
            let bone = match b.get("bone").map(|_| b.string("bone", "")).transpose()? {
                None => match &at { Some(Spot::On(s)) => Some(s.split(['+', ':', '@']).next().unwrap_or(s).to_string()), _ => None },
                b => b,
            };
            let mounted = at.as_ref().is_some_and(crate::rig::mount::is);
            if k.plumb.is_some() && !mounted { anyhow::bail!("add(): this hangs from what is worn: at= a place on it with degrees round its bone, such as \"pelvis@95\" (0 the front, 90 the left side)") }
            let (rot, both, sink) = (b.v3("rot", [0.; 3], heap)?, b.bool("both", false)?, b.f64("sink", 0.)?);
            let (uvscale, wear_all) = (b.f64("uvscale", 1.)?, b.f64("wear_all", 0.)?);
            let name = k.plumb;
            let rides = mounted && name.is_none() && b.get("bone").is_none();
            on(this, eval, |f, span| {
                for right in [false, true].into_iter().take(1 + both as usize) {
                    for (i, ((_, shape), mat)) in k.parts.iter().zip(&names).enumerate() {
                        let part = Part { shape: shape.clone(), mat: mat.clone(), inside: None, xf: Xf::at_rot([0.; 3], rot), grain: 0, uv: crate::model::uv_of(shape), uvscale, wear_all, offset: false, span: span.clone() };
                        let flip = Xf::scale([-1., 1., 1.]);
                        let part = if right { Part { shape: Shape::Solid(Box::new(Solid::Moved { of: part.shape.clone(), xf: flip })), xf: flip.then_after(&part.xf).then_after(&flip), ..part } } else { part };
                        let side = |s: &Spot| if right { across(s) } else { s.clone() };
                        f.parts.push(Worn { part, on: at.as_ref().map(side), bone: if right { bone.as_deref().map(other) } else { bone.clone() }, hide: false, swing: None, bend: false, sink, with: i > 0, rides, plumb: name.map(|n| if both { format!("{n}_{}", if right { "r" } else { "l" }) } else { n.to_string() }) });
                    }
                }
                Ok(())
            })?;
            return Ok(this);
        }
        let b = bind("add", N, 2, &args.items, &kwargs)?;
        let heap = eval.heap();
        let shape = shape_of(b.get("shape").unwrap_or(Value::new_none()), "add() `shape`")?;
        // What is sculpted is worn and held as a light copy, its detail baked by texture().
        let shape = if crate::sculpt::is_fine(&shape) { Shape::Solid(Box::new(Solid::Fewer { of: shape, tris: 12_000, error: 0. })) } else { shape };
        let at = b.get("at").map(|v| spot(v, heap, "add() `at`")).transpose()?;
        let bone = match b.get("bone").map(|_| b.string("bone", "")).transpose()? {
            Some(b) => Some(b),
            None => match &at { Some(Spot::On(s)) => Some(s.split(['+', ':', '@']).next().unwrap_or(s).to_string()), _ => None },
        };
        let mounted = at.as_ref().is_some_and(crate::rig::mount::is);
        let (bend, sink) = (b.bool("bend", false)?, b.f64("sink", 0.)?);
        if !mounted && (bend || sink != 0.) {
            anyhow::bail!("add() `{}` is for what is mounted on the surface: at= a place with degrees round its bone, \"spine_04:.5@0\"", if bend { "bend" } else { "sink" });
        }
        let uv = match b.string("uv", if crate::model::uv_of(&shape) == Uv::Kept { "wrap" } else { "box" })?.as_str() { "box" => Uv::Box, "wrap" | "kept" => Uv::Kept, o => anyhow::bail!("uv should be \"box\" or \"wrap\", not {o:?}") };
        let part = Part { shape, mat: b.string("mat", "")?, inside: b.get("inside").map(|_| b.string("inside", "")).transpose()?, xf: Xf::at_rot([0.; 3], b.v3("rot", [0.; 3], heap)?), grain: 0, uv, uvscale: b.f64("uvscale", 1.)?, wear_all: b.f64("wear_all", 0.)?, offset: false, span: Span::default() };
        let both = b.bool("both", false)?;
        let hide = b.bool("hide", crate::cloth::worn(&part.shape) && !crate::cloth::is_cord(&part.shape) && !crate::cloth::sew::is(&part.shape))?;
        // Round both legs on the legs' own bones, a skirt tears in the first step.
        let swing = match b.get("swing").map(|v| v.unpack_bool()) {
            None if crate::cloth::hangs(&part.shape) => 1.,
            None | Some(Some(false)) => 0.,
            Some(Some(true)) => 1.,
            Some(None) => b.f64("swing", 1.)?,
        };
        if !(0. ..=2.).contains(&swing) {
            anyhow::bail!("add() `swing` is True or how much it swings, from 0 to 2, not {swing}");
        }
        let swing = (swing > 0.).then_some(Swing { amount: swing, bones: b.uint("bones", 0, 0)?.min(64) });
        if swing.is_none() && b.get("bones").is_some() {
            anyhow::bail!("bones= is how many swing=True may put in");
        }
        let rides = mounted && swing.is_none() && b.get("bone").is_none();
        on(this, eval, |f, span| {
            let one = Worn { part: Part { span, ..part }, on: at, bone, hide, swing, bend, sink, with: false, rides, plumb: None };
            if both {
                let flip = Xf::scale([-1., 1., 1.]);
                let shape = Shape::Solid(Box::new(Solid::Moved { of: one.part.shape.clone(), xf: flip }));
                f.parts.push(Worn { part: Part { shape, xf: flip.then_after(&one.part.xf).then_after(&flip), ..one.part.clone() }, on: one.on.as_ref().map(across), bone: one.bone.as_deref().map(other), hide: one.hide, swing, bend, sink, with: false, rides, plumb: None });
            }
            // What a garment brings beside its own cloth goes on with it, each thing in its own stuff.
            let beside = |of: &Worn, mat: &str| -> Vec<Worn> { crate::cloth::outfit(&of.part.shape).into_iter().map(|(shape, m)| Worn { part: Part { shape, mat: m.replace('*', mat), inside: None, ..of.part.clone() }, on: None, bone: None, hide: false, swing: None, bend: false, sink: 0., with: false, rides: false, plumb: None }).collect() };
            let mut one = one;
            // Its ends hang loose: what is behind them is seen beside them. And the collar it is wound round stands inside it, turned down over nothing.
            let round = crate::cloth::kind(&one.part.shape).filter(|k| k.starts_with("neck"));
            if round.is_some() { one.hide = false }
            if round.is_some_and(|k| k == "neckcloth") {
                f.parts.iter_mut().for_each(|p| crate::cloth::collarless(&mut p.part.shape));
            }
            let mut more = beside(&one, &one.part.mat);
            if let Some((n, _)) = crate::cloth::buttons(&one.part.shape) {
                let fall = crate::cloth::fall_of(&one.part.shape).cloned();
                let same = |p: &Worn| crate::cloth::fall_of(&p.part.shape) == fall.as_ref();
                // These are instead of those the garment came with.
                if crate::cloth::outfit_has(&one.part.shape, "buttons") { f.parts.retain(|p| !(same(p) && crate::cloth::buttons(&p.part.shape).is_some())) }
                // Two rows of metal buttons make a coat a uniform: its edges are laced in the same metal, and there are cords on its shoulders.
                let low = one.part.mat.to_lowercase();
                let metal = [("brass", "a4884f"), ("gold", "a88a4e"), ("gilt", "a88a4e"), ("silver", "a9aaab")].iter().find(|m| low.contains(m.0)).map(|m| m.1);
                if let (true, Some(c)) = (n >= 6, metal) {
                    for p in f.parts.iter_mut().filter(|p| same(p)) {
                        if crate::cloth::uniform(&mut p.part.shape, c) { more.extend(beside(p, &p.part.mat)) }
                    }
                    if !more.is_empty() { crate::cloth::uniform(&mut one.part.shape, c); }
                }
            }
            if let Some(mat) = crate::cloth::outfit_mat(&one.part.shape, "braces").filter(|_| crate::cloth::kind(&one.part.shape).is_some_and(|k| k == "trousers")) {
                let shirt = f.parts.iter().rev().find_map(|p| crate::cloth::with(&p.part.shape, "braces", 0.034)).ok_or_else(|| anyhow::anyhow!("add(): braces go over a shirt: add the shirt before the trousers that have them"))?;
                more.push(Worn { part: Part { shape: shirt, mat, inside: None, ..one.part.clone() }, on: None, bone: None, hide: false, swing: None, bend: false, sink: 0., with: false, rides: false, plumb: None });
            }
            f.parts.push(one);
            f.parts.extend(more);
            Ok(())
        })?;
        Ok(this)
    }

    /// Clothes cut from the body's own skin over `bones` ("upperarm" is both, "spine" the whole back, "thigh:0.4" the first 0.4 of it), `out` metres off it. The skin under them is left out unless `hide` is False. `folds=1` gives them the creases a tailored piece of `fabric` has where the body bends.
    fn wear<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("wear", &["mat", "bones", "out", "soft", "hide", "folds", "fabric", "crease", "seams", "pulls", "fine", "rings"], 2, &args.items, &kwargs)?;
        let much = b.f64("folds", 0.)?;
        if !(0. ..=3.).contains(&much) { anyhow::bail!("wear() `folds` is how much cloth there is to spare: 0 none, 1 a tailored jacket, 2 loose, 3 at most") }
        let creases = if much > 0. {
            let name = b.string("fabric", "cotton")?;
            let bend = crate::tex::words::fabric(&name).ok_or_else(|| anyhow::anyhow!("{}", crate::tex::words::no_fabric(&name, "wear() `fabric`: ")))?.1.bend;
            // What bends less readily creases more broadly.
            let wide = b.f64("crease", (0.022 * (bend / 1.5e-5f64).powf(0.15) * 1e4).round() / 1e4)?;
            if !(0.006..=0.12).contains(&wide) { anyhow::bail!("wear() `crease` is how broad a crease is, in metres: 0.006 to 0.12") }
            let seams = b.get("seams").map_or(Ok(Vec::new()), |v| on(this, eval, |f, _| crate::star_panel::lines(f, v, eval.heap(), false, "wear() `seams`")))?;
            let pulls = b.get("pulls").map_or(Ok(Vec::new()), |v| on(this, eval, |f, _| crate::star_panel::lines(f, v, eval.heap(), false, "wear() `pulls`")))?;
            Some(Creases { much, wide, fine: b.uint("fine", 1, 0)?.min(3), seams, pulls })
        } else if let Some(w) = ["fabric", "crease", "seams", "pulls", "fine"].iter().find(|w| b.get(w).is_some()) {
            anyhow::bail!("wear() `{w}` is of its creases: say folds=1 with it")
        } else { None };
        let g = Garment { creases, mat: b.string("mat", "")?, bones: texts(&b, "bones", eval.heap())?, out: above(b.f64("out", 0.008)?, "wear() `out`")?, soft: b.uint("soft", 2, 0)?.min(30), hide: b.bool("hide", true)?, rings: match b.get("rings") { None => None, Some(_) => Some(b.bool("rings", true)?) }, span: Span::default() };
        on(this, eval, |f, span| { f.clothes.push(Garment { span, ..g }); Ok(()) })?;
        Ok(this)
    }

    /// A piece of cloth, leather or metal laid on the body inside `outline` (places such as "spine_04:.2@30", the last joined to the first; "!" after one makes a corner there), raised by `thick`, with a rolled edge `rim` wide of `trim`. `layers` lays smaller ones on it, each `step` in.
    fn panel<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("panel", &["name", "mat", "outline", "trim", "both", "out", "thick", "rim", "inset", "layers", "step", "stiff", "fine", "on"], 3, &args.items, &kwargs)?;
        on(this, eval, |f, span| { let p = crate::star_panel::panel(f, &b, eval.heap(), &span)?; f.panels.extend(p); Ok(()) })?;
        Ok(this)
    }

    /// Raised cords along lines on the body: f.seams(...), f.line(...), f.ring(...) or places as panel()'s, `wide` metres across.
    fn cord<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("cord", &["mat", "lines", "wide", "high", "both", "fine", "on"], 2, &args.items, &kwargs)?;
        on(this, eval, |f, span| { let p = crate::star_panel::cord(f, &b, eval.heap(), &span)?; f.panels.extend(p); Ok(()) })?;
        Ok(this)
    }

    /// A plate of armour that fits the body as it is so far: a ready piece ("breastplate", "pauldron_l"), or one of your own by `along` (the places its line goes through, upper end first), `over` (the bones whose skin it covers) and `hold` (what it hangs on). docs/ART.md, "Armour".
    fn plate<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        const N: &[&str] = &["name", "mat", "trim", "both", "along", "over", "hold", "face", "arc", "reach", "up", "above", "out", "thick", "rim", "top", "low", "wide", "round", "stiff", "keel", "flutes", "flute", "flare", "bulge", "full", "lames", "lap", "yoke", "cap", "rivets", "holes", "fine", "hide", "head", "border", "step", "roped", "every", "cusp", "wing", "hang", "straps", "strap", "under"];
        let b = bind("plate", N, 2, &args.items, &kwargs)?;
        let heap = eval.heap();
        let (name, both) = (b.string("name", "")?, b.bool("both", false)?);
        let own = b.get("along").is_some();
        let which = if own { Vec::new() } else { crate::star_plate::named(std::slice::from_ref(&name))? };
        on(this, eval, |f, span| { crate::star_plate::beneath(f, &b, &which, &span)?; let p = crate::star_plate::made(f, &b, &which, own.then_some((name.as_str(), both)), heap, "plate()", &span)?; f.plates.extend(p); crate::star_plate::order(&mut f.plates); Ok(()) })?;
        Ok(this)
    }

    /// A helmet made on this head, a skull with its comb and what belongs to it: "armet" (bevor and visor), "bascinet" (a pointed one with a snouted visor), "sallet" (a tail behind and a short visor), "barbute" (one piece, open in a T) or "great". `open`: degrees its visor is turned up; the bone "visor" turns it in a clip.
    fn helmet<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("helmet", &["kind", "mat", "trim", "open", "thick", "rim", "roped", "border", "step", "rivets", "head", "fine", "hide"], 2, &args.items, &kwargs)?;
        let heap = eval.heap();
        on(this, eval, |f, span| { let p = crate::star_plate::helmet(f, &b, heap, &span)?; f.plates.extend(p); crate::star_plate::order(&mut f.plates); Ok(()) })?;
        Ok(this)
    }

    /// A hat made on this head: "toque" (tall and round), "fez", "top", "brimmed", "witch", "beret", "beanie", "cap", "boater", "crown" or "circlet". `tall`, `brim`, `band` metres; `tilt` degrees it sits back and `lean` to its left; `swags` strings of beads round it; `points` of a crown; `gems`. `trim` is its band, cords and edges, `beads` and `gem` theirs.
    fn hat<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("hat", crate::star_hat::WORDS, 2, &args.items, &kwargs)?;
        let on_it = body_of(this, eval)?;
        on(this, eval, |f, span| { let p = crate::star_hat::hat(&b, on_it, &f.name, &span)?; f.parts.extend(p); Ok(()) })?;
        Ok(this)
    }

    /// A strap `w` wide round what is worn: `along` a place it goes round ("thigh:.3" on both legs, "upperarm_l:.5", "neck", "waist") or places it goes through; with a buckle `turn` degrees round from the front, its free end, keeper, holes and stitches. `metal` and `thread` are theirs.
    fn strap<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("strap", crate::star_sew::STRAP, 2, &args.items, &kwargs)?;
        let (l, body) = (crate::star_sew::along(&b, "", eval)?, body_of(this, eval)?);
        on(this, eval, |f, span| { let p = crate::star_sew::strap(&b, l, f, body, &span)?; f.parts.extend(p); Ok(()) })?;
        Ok(this)
    }

    /// Shoes or boots on both feet, made on this body: "ankle", "riding", "combat", "shoe", "turnshoe" or "sandal", or in high heels "pump", "bootie", "dress_boot", "thigh_boot", "wedge" or "heeled_sandal". `high` is how far up the leg (0 the ankle, 1 the knee, 2 the hip), `sole`, `heel` and `platform` metres; the body stands higher by them, and on its toes when the heel is high (`shape`: "block", "stacked", "stiletto", "cone", "wedge").
    fn shoes<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("shoes", crate::star_fitted::SHOES, 2, &args.items, &kwargs)?;
        on(this, eval, |f, span| { let s = crate::star_fitted::shoes(f, &b, &span)?; f.shoes.push(s); Ok(()) })?;
        Ok(this)
    }

    /// Gloves on both hands, made on this body: "fitted", "fingerless", "work", "gauntlet" or "mitten". `cuff` is how far up the arm they go and `flare` how much wider they end there, metres; `fingers` how much of each finger they cover.
    fn gloves<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("gloves", crate::star_fitted::GLOVES, 2, &args.items, &kwargs)?;
        on(this, eval, |f, span| { let g = crate::star_fitted::gloves(f, &b, &span)?; f.gloves.push(g); Ok(()) })?;
        Ok(this)
    }

    /// Several ready pieces at once, put on in their order: a set ("full", "torso", "arms", "legs", "light"), pieces, or both. What else is said goes for all of them.
    fn armor<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        const N: &[&str] = &["pieces", "mat", "trim", "without", "thick", "rim", "stiff", "keel", "flutes", "flute", "rivets", "fine", "hide", "out", "head", "border", "step", "roped", "every", "cusp", "straps", "strap", "under"];
        let b = bind("armor", N, 2, &args.items, &kwargs)?;
        let heap = eval.heap();
        let without = crate::star_plate::named(&texts(&b, "without", heap)?)?;
        let which: Vec<String> = crate::star_plate::named(&texts(&b, "pieces", heap)?)?.into_iter().filter(|n| !without.contains(n)).collect();
        on(this, eval, |f, span| { crate::star_plate::beneath(f, &b, &which, &span)?; let p = crate::star_plate::made(f, &b, &which, None, heap, "armor()", &span)?; f.plates.extend(p); crate::star_plate::order(&mut f.plates); Ok(()) })?;
        Ok(this)
    }

    /// A chain, a rope or a string of beads from a bone, with what hangs on it (a lantern, a censer, a flail's ball); it swings in every clip.
    fn chain<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let h = crate::star_physics::hung("chain", &args, &kwargs, eval)?;
        on(this, eval, |f, _| crate::star_physics::hang(f, h))?;
        Ok(this)
    }

    /// The same round the neck, lying on the chest.
    fn necklace<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let h = crate::star_physics::hung("necklace", &args, &kwargs, eval)?;
        on(this, eval, |f, _| crate::star_physics::hang(f, h))?;
        Ok(this)
    }

    /// Weights read off another body's skin, for what is added with no bone of its own.
    fn weights<'v>(#[starlark(this)] this: Value<'v>, path: &str, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        reads(eval, path)?;
        on(this, eval, |f, _| { f.weights = Some(path.to_string()); Ok(()) })?;
        Ok(this)
    }

    /// A face shape: skin near each centre pulled along, `[(centre, reach, (x, y, z)), ..]`.
    fn face<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("face", &["name", "pulls", "both"], 1, &args.items, &kwargs)?;
        let heap = eval.heap();
        if b.get("pulls").is_none() {
            use crate::rig::{beast, human};
            let name = b.string("name", "")?;
            on(this, eval, |f, _| {
                let known = human::head::SHAPES.contains(&name.as_str()) || beast::head::SHAPES.contains(&name.as_str());
                let (whose, list, shapes): (_, &[&str], _) = match (&mut f.human, &mut f.beast) {
                    (Some(h), _) => ("human", &human::head::SHAPES, &mut h.shapes),
                    (_, Some(b)) => ("beast", &beast::head::SHAPES, &mut b.shapes),
                    _ if known => anyhow::bail!("face() {name:?} with no pulls is for a human() or a beast() body; give pulls: [(place, reach, (x, y, z)), ..]"),
                    _ => ("human", &human::head::SHAPES, &mut Vec::new()),
                };
                if !list.contains(&name.as_str()) {
                    anyhow::bail!("face() {name:?} is no ready shape of a {whose}() face ({}); your own needs pulls: [(place, reach, (x, y, z)), ..]", list.join(", "));
                }
                shapes.push(name.clone());
                Ok(())
            })?;
            return Ok(this);
        }
        let mut pulls = Vec::new();
        let both = b.bool("both", false)?;
        for p in list(b.get("pulls").unwrap_or(Value::new_none()), heap, "face() `pulls`")? {
            let p = list(p, heap, "face() pull")?;
            if p.len() != 3 {
                anyhow::bail!("face() pulls are (centre, reach, (x, y, z))");
            }
            let one = (spot(p[0], heap, "face() centre")?, above(num(p[1], "face() reach")?, "face() reach")?, vecn::<3>(p[2], heap, "face() pull")?);
            if both {
                pulls.push((across(&one.0), one.1, [-one.2[0], one.2[1], one.2[2]]));
            }
            pulls.push(one);
        }
        let name = b.string("name", "")?;
        on(this, eval, |f, span| { f.faces.push(FaceShape { name, pulls, span }); Ok(()) })?;
        Ok(this)
    }

    /// Paints it: what each material looks like, by code (docs/ART.md, "Textures").
    fn texture<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let t = crate::star_tex::texture_of(&args.items, &kwargs, eval)?;
        on(this, eval, |f, _| { f.texture = Some(t); crate::star_groom::usual(f); Ok(()) })?;
        Ok(this)
    }

    /// The body so far as a solid, standing at rest: for an asset, to cut, or for cloth to fall on.
    fn body<'v>(#[starlark(this)] this: Value<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<crate::star_solid::SolidValue> {
        body_of(this, eval)?.map(|shape| crate::star_solid::SolidValue { shape }).ok_or_else(|| anyhow::anyhow!("not a Figure"))
    }

    /// How it is finished: as an asset is, `lods` shares of the triangles. A game needs sparser ones of whatever walks about in it,
    /// so half and a fifth unless others are said, or none: `lods=[]`.
    fn done<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("done", &["ao", "sharp", "lods", "full", "tris"], 0, &args.items, &kwargs)?;
        let lods = b.get("lods").map(|v| list(v, eval.heap(), "done() `lods`")?.into_iter().map(|v| num(v, "done() `lods`")).collect::<anyhow::Result<Vec<_>>>()).transpose()?.unwrap_or_else(|| vec![0.5, 0.2]);
        if lods.iter().any(|l| *l <= 0. || *l >= 1.) {
            anyhow::bail!("done() `lods` are shares of the triangles, such as [.5, .2]");
        }
        let tris = b.get("tris").map(|v| num(v, "done() `tris`")).transpose()?;
        if let Some(n) = tris.filter(|n| !(200. ..=5e6).contains(n)) { anyhow::bail!("done() `tris` is the most triangles all of it may have, 200 to 5 million, such as 60000, not {n}") }
        let d = Finish { ao: b.f64("ao", 0.1)?.max(0.), sharp: b.f64("sharp", 60.)?, lods, full: b.bool("full", false)?, tris: tris.map(|n| n as u32) };
        on(this, eval, |f, _| {
            let mut d = d;
            // A person in clothes is for a game, all of them in what one may cost there, unless a finer body or another number was asked for.
            if d.tris.is_none() && !d.full && f.human.as_ref().is_some_and(|h| h.tris <= crate::rig::human::build::NEAR) && f.parts.iter().any(|p| crate::cloth::worn(&p.part.shape)) { d.tris = Some(if f.human.as_ref().is_some_and(|h| h.tris > 60_000) { 160_000 } else { 120_000 }) }
            f.done = Some(d);
            Ok(())
        })?;
        Ok(this)
    }

    /// A clip. With no `seconds` it is as long as the walk or the clip it starts with.
    fn clip<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<ClipHandle> {
        let b = bind("clip", &["name", "seconds", "fps", "loop"], 1, &args.items, &kwargs)?;
        let name = b.string("name", "")?;
        let seconds = b.get("seconds").map(|_| above(b.f64("seconds", 1.)?, "clip() `seconds`")).transpose()?;
        let fps = b.f64("fps", 30.)?;
        if !(1. ..=240.).contains(&fps) || seconds.is_some_and(|s| s > 600.) {
            anyhow::bail!("clip() is 1 to 240 frames a second and up to 600 seconds");
        }
        let looped = b.bool("loop", false)?;
        let figure = this.downcast_ref::<FigureHandle>().ok_or_else(|| anyhow::anyhow!("not a Figure"))?.index;
        let index = on(this, eval, |f, span| {
            if f.clips.iter().any(|c| c.name == name) {
                anyhow::bail!("{} already has a clip named {name}", f.name);
            }
            f.clips.push(ClipRecipe { name: name.clone(), seconds, fps, looped, acts: Vec::new(), span });
            Ok(f.clips.len() - 1)
        })?;
        Ok(ClipHandle { figure, index, name })
    }
}

#[starlark_module]
fn clip_methods(builder: &mut MethodsBuilder) {
    /// A bone at a time: turned `rot` degrees about the model's axes from rest, moved `at`. `add`: on what the clip does so far. `both`: mirrored on the other side too.
    fn key<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("key", &["t", "bone", "rot", "at", "ease", "add", "both"], 2, &args.items, &kwargs)?;
        let heap = eval.heap();
        let k = KeyAt { t: b.f64("t", 0.)?, rot: b.get("rot").map(|_| b.v3("rot", [0.; 3], heap)).transpose()?, at: b.get("at").map(|_| b.v3("at", [0.; 3], heap)).transpose()?, ease: ease_of(&b.string("ease", "smooth")?)? };
        if k.rot.is_none() && k.at.is_none() {
            anyhow::bail!("key() needs `rot` or `at`");
        }
        key(this, eval, b.string("bone", "")?, vec![k], b.bool("add", false)?, b.bool("both", false)?)?;
        Ok(this)
    }

    /// One bone's turns: `[(seconds, rot), (seconds, rot, "hold"), ..]`.
    fn keys<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("keys", &["bone", "keys", "add", "both"], 2, &args.items, &kwargs)?;
        let heap = eval.heap();
        let keys = list(b.get("keys").unwrap_or(Value::new_none()), heap, "keys() `keys`")?.into_iter().map(|k| {
            let k = list(k, heap, "keys() key")?;
            if k.len() != 2 && k.len() != 3 {
                anyhow::bail!("keys() has (seconds, (x, y, z)) and may end with an ease");
            }
            Ok(KeyAt { t: num(k[0], "keys() seconds")?, rot: Some(vecn::<3>(k[1], heap, "keys() rot")?), at: None, ease: k.get(2).map_or(Ok(Ease::Smooth), |e| ease_of(e.unpack_str().unwrap_or("?")))? })
        }).collect::<anyhow::Result<Vec<_>>>()?;
        key(this, eval, b.string("bone", "")?, keys, b.bool("add", false)?, b.bool("both", false)?)?;
        Ok(this)
    }

    /// Many bones at a time: `{"spine_01": (10, 0, 0), ..}`.
    fn pose<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("pose", &["t", "bones", "ease", "add", "both"], 2, &args.items, &kwargs)?;
        let heap = eval.heap();
        let (t, ease, add, both) = (b.f64("t", 0.)?, ease_of(&b.string("ease", "smooth")?)?, b.bool("add", false)?, b.bool("both", false)?);
        for (bone, rot) in pairs(&b, "bones", |v| vecn::<3>(v, heap, "pose() rot"))? {
            key(this, eval, bone, vec![KeyAt { t, rot: Some(rot), at: None, ease }], add, both)?;
        }
        Ok(this)
    }

    /// A face shape's amount: a number, or `[(seconds, amount), ..]`.
    fn face<'v>(#[starlark(this)] this: Value<'v>, name: &str, amount: Value<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let keys = match num(amount, "") {
            Ok(n) => vec![(0., n)],
            Err(_) => points2(amount, eval.heap(), "face() `amount`")?.into_iter().map(|[t, a]| (t, a)).collect(),
        };
        act(this, eval, Act::Face { name: name.to_string(), keys })?;
        Ok(this)
    }

    /// A hand or foot put at a place (or along `[(seconds, place), ..]`), its limb bent to suit, toward `pole`. `chain`: bones above it that bend. `body`: shoulder, back, hips, knees and heels help where they are too short, the feet staying and the weight over them.
    fn reach<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("reach", &["bone", "to", "pole", "start", "end", "fade", "rot", "palm", "fingers", "chain", "body"], 2, &args.items, &kwargs)?;
        let heap = eval.heap();
        let held = held(&b, heap)?;
        let a = Act::Reach { held, bone: b.string("bone", "")?, to: way(b.get("to").unwrap_or(Value::new_none()), heap, "reach() `to`")?, pole: b.get("pole").map(|v| spot(v, heap, "reach() `pole`")).transpose()?, start: b.f64("start", 0.)?, end: b.get("end").map(|_| b.f64("end", 0.)).transpose()?, fade: b.f64("fade", 0.15)?, rot: b.get("rot").map(|_| b.v3("rot", [0.; 3], heap)).transpose()?, chain: b.uint("chain", 2, 1)?.min(30), body: b.bool("body", false)? };
        act(this, eval, a)?;
        Ok(this)
    }

    /// A bone's front (-Y at rest) turned at a place, by at most `most` degrees: a head that looks.
    fn aim<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("aim", &["bone", "to", "start", "end", "fade", "most"], 2, &args.items, &kwargs)?;
        let a = Act::Aim { bone: b.string("bone", "")?, to: way(b.get("to").unwrap_or(Value::new_none()), eval.heap(), "aim() `to`")?, start: b.f64("start", 0.)?, end: b.get("end").map(|_| b.f64("end", 0.)).transpose()?, fade: b.f64("fade", 0.25)?, most: b.f64("most", 70.)? };
        act(this, eval, a)?;
        Ok(this)
    }

    /// Feet or hands held where they are at `start`; with no bones, every foot wherever it stands.
    fn plant<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("plant", &["bones", "start", "end", "fade"], 0, &args.items, &kwargs)?;
        let a = Act::Plant { bones: texts(&b, "bones", eval.heap())?, start: b.f64("start", 0.)?, end: b.get("end").map(|_| b.f64("end", 0.)).transpose()?, fade: b.f64("fade", 0.1)? };
        act(this, eval, a)?;
        Ok(this)
    }

    /// Hands, knees, elbows, seat, back and feet that rest on the floor or on what `scene()` has, put on it: their skin on the surface, nothing under it, nothing sliding, the whole body making up the difference. With no `parts` every rest is found; named, those rest from `start` to `end`.
    fn touch<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("touch", &["parts", "start", "end", "fade"], 0, &args.items, &kwargs)?;
        let a = Act::Touch { parts: texts(&b, "parts", eval.heap())?, start: b.f64("start", 0.)?, end: b.get("end").map(|_| b.f64("end", 0.)).transpose()?, fade: b.get("fade").map(|_| b.f64("fade", 0.)).transpose()? };
        act(this, eval, a)?;
        Ok(this)
    }

    /// Down and up again: "kneel" (`knees=1`: on one), "heels" (back on them), "sit" (on what scene() has behind it, or `on` metres high; the floor), "fours", "crawl" and "belly" (flat along the floor; `speed`, `cycles`), "lie" (`back=True`: on its back), "stand". One after another they are one performance, each `hold` seconds long at its end. `knee`: the one that goes down first and comes up last. `hands`: they help. It begins standing, as the clip `start` begins.
    fn go<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        use crate::rig::go::{Go, To};
        let b = bind("go", &["to", "seconds", "hold", "knee", "knees", "hands", "on", "back", "speed", "cycles", "start"], 1, &args.items, &kwargs)?;
        const ALL: &[&str] = &["stand", "kneel", "heels", "sit", "fours", "crawl", "belly", "lie"];
        let word = b.string("to", "")?;
        let knees = b.uint("knees", 2, 1)?;
        let to = match word.as_str() {
            "stand" => To::Stand,
            "kneel" => if knees == 1 { To::Knee } else { To::Kneel },
            "heels" => To::Heels,
            "sit" => To::Sit,
            "fours" => To::Fours,
            "crawl" => To::Crawl,
            "belly" => To::Belly,
            "lie" => if b.bool("back", false)? { To::Back } else { To::Lie },
            w => anyhow::bail!("go() is to {}, not {w:?}{}", ALL.join(", "), crate::nearest(w, ALL).map(|n| format!("; did you mean {n}?")).unwrap_or_default()),
        };
        let knee = match b.string("knee", "r")?.as_str() { "l" | "left" => 0, "r" | "right" => 1, k => anyhow::bail!("go() `knee` is \"l\" or \"r\", not {k:?}") };
        let g = Go { to, seconds: b.get("seconds").map(|_| above(b.f64("seconds", 1.)?, "go() `seconds`")).transpose()?, hold: b.f64("hold", 0.)?.clamp(0., 600.), knee, hands: b.bool("hands", true)?, on: b.get("on").map(|_| b.f64("on", 0.)).transpose()?, speed: above(b.f64("speed", if to == To::Belly { 0.3 } else { 0.5 })?, "go() `speed`")?, cycles: b.uint("cycles", 2, 1)?.min(200), start: b.string("start", "")? };
        act(this, eval, Act::Go(g))?;
        Ok(this)
    }

    /// What stands round the body in this clip, touched and never passed through: solids, or files. `floor`: how high the floor is, None for none. Pictures show it, files leave it out.
    fn scene<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("scene", &["things", "floor"], 0, &args.items, &kwargs)?;
        let heap = eval.heap();
        let one = |v: Value<'v>, n: usize| -> anyhow::Result<(String, Shape)> {
            if let Some(p) = v.unpack_str() {
                reads(eval, p)?;
                let name = p.rsplit('/').next().unwrap_or(p).split('.').next().unwrap_or(p).to_string();
                return Ok((name, Shape::Solid(Box::new(Solid::File { path: p.to_string(), only: None }))));
            }
            Ok((format!("thing {}", n + 1), match body_of(v, eval)? { Some(s) => s, None => shape_of(v, "scene() `things`")? }))
        };
        let things = match b.get("things") {
            None => Vec::new(),
            Some(v) if v.unpack_str().is_some() || v.downcast_ref::<crate::star_solid::SolidValue>().is_some() => vec![one(v, 0)?],
            // {"altar": solid, ..}: named for the findings.
            Some(v) if DictRef::from_value(v).is_some() => pairs(&b, "things", |v| one(v, 0))?.into_iter().map(|(n, (_, s))| (n, s)).collect(),
            Some(v) => list(v, heap, "scene() `things`")?.into_iter().enumerate().map(|(i, v)| one(v, i)).collect::<anyhow::Result<_>>()?,
        };
        let floor = match kwargs.iter().find(|k| k.0.as_str() == "floor") { Some((_, v)) if v.is_none() => None, _ => Some(b.f64("floor", 0.)?) };
        act(this, eval, Act::Scene { things, floor })?;
        Ok(this)
    }

    /// A walk or a run at `speed`, on two legs, four, or those in `legs` ({foot: when in the cycle it lands}). On the spot unless `travel`. `turn`: round a curve, degrees to its left in the whole clip. `path`: over the ground through these points. `start`, `stop`: from and to standing (True, or the clip it stands as). `style`: how it carries itself, as in "old"; `stance`: what its arms do, as in "carry". `kg`: how heavy what it carries so is, or a pack on its back. What is left out suits the body and the speed.
    fn walk<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        const N: &[&str] = &["speed", "cycles", "legs", "stand", "lift", "bob", "sway", "twist", "swing", "lean", "narrow", "crouch", "travel", "turn", "path", "start", "stop", "way", "style", "stance", "slope", "over", "kg"];
        let b = bind("walk", N, 1, &args.items, &kwargs)?;
        let auto = |n: &str| b.get(n).map(|_| b.f64(n, 0.)).transpose();
        let heap = eval.heap();
        // True, or the clip it stands as.
        let stands = |n: &str| -> anyhow::Result<Option<String>> { Ok(match b.get(n) { Some(v) if v.unpack_str().is_some() => Some(b.string(n, "")?), Some(_) => b.bool(n, false)?.then(String::new), None => None }) };
        let path: Vec<[f64; 2]> = b.get("path").map_or(Ok(Vec::new()), |v| points2(v, heap, "walk() `path`"))?;
        if b.get("path").is_some() && path.is_empty() {
            anyhow::bail!("walk() `path` needs a point to go to, such as [(0, -2), (2, -4)]");
        }
        let (start, stop) = (stands("start")?, stands("stop")?);
        let least = 1 + u32::from(start.is_some() && stop.is_some());
        if b.get("path").is_some() && (b.get("cycles").is_some() || b.get("turn").is_some()) {
            anyhow::bail!("walk() along a `path` takes the cycles and turns it needs: leave out `cycles` and `turn`");
        }
        let (way, style, stance) = crate::star_act::manner(&b)?;
        if way != 0. && (!path.is_empty() || start.is_some() || stop.is_some() || b.get("turn").is_some()) {
            anyhow::bail!("walk() goes another `way` in a loop alone: leave out `path`, `turn`, `start` and `stop`");
        }
        // One number up it, or how far it rises ahead and to its left.
        let slope = match b.get("slope") { None => [0.; 2], Some(v) if v.unpack_str().is_none() && num(v, "").is_ok() => [num(v, "walk() `slope`")?, 0.], Some(v) => vecn::<2>(v, heap, "walk() `slope`")? };
        if slope[0].hypot(slope[1]) > 50. { anyhow::bail!("walk() `slope` is degrees the ground rises ahead, up to 45: 15 a steep street, 30 a roof; (0, 15) rises to its left. Steeper is climbed") }
        let over = match b.get("over") { None => None, Some(v) if v.unpack_bool().is_some() => b.bool("over", false)?.then(Vec::new), Some(v) if v.unpack_str().is_some() => Some(vec![b.string("over", "")?]), Some(_) => Some(texts(&b, "over", heap)?) };
        if over.is_some() && (slope != [0.; 2] || way != 0.) { anyhow::bail!("walk() goes `over` what the scene holds, which has slopes of its own: leave out `slope` and `way`") }
        // What stands there does not come to it: it goes over it.
        let goes = b.bool("travel", false)? || over.is_some();
        let load = auto("kg")?;
        if load.is_some_and(|kg| !(0. ..=300.).contains(&kg)) { anyhow::bail!("walk() `kg` is how heavy what it carries is, 10 a crate, 40 a sack, 75 a person: up to 300") }
        let w = Walk { way, style, stance, slope, over, load, turn: b.f64("turn", 0.)?, path, start, stop, speed: above(b.f64("speed", 1.)?, "walk() `speed`")?, cycles: b.uint("cycles", least, least)?, legs: pairs(&b, "legs", |v| num(v, "walk() `legs`"))?, stand: auto("stand")?, lift: auto("lift")?.map(|l| if (0. ..=0.6).contains(&l) { Ok(l) } else { Err(anyhow::anyhow!("walk() `lift` is how many metres a foot rises, .05 in a walk and .2 in a run, not {l}")) }).transpose()?, bob: auto("bob")?, sway: auto("sway")?, twist: auto("twist")?, swing: auto("swing")?, lean: auto("lean")?, narrow: b.f64("narrow", 0.75)?, crouch: b.f64("crouch", 0.)?, travel: goes };
        if w.stand.is_some_and(|s| !(0.1..=0.95).contains(&s)) {
            anyhow::bail!("walk() `stand` is the share of the cycle a foot is down, 0.1 to 0.95");
        }
        act(this, eval, Act::Walk(Box::new(w)))?;
        Ok(this)
    }

    /// Turned on the spot, `by` degrees to its left, in steps; it begins and ends as the clip `stand` begins.
    fn turn<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("turn", &["by", "stand"], 1, &args.items, &kwargs)?;
        let by = b.f64("by", 0.)?;
        if !(1. ..=720.).contains(&by.abs()) {
            anyhow::bail!("turn() is by 1 to 720 degrees, below zero to its right");
        }
        act(this, eval, Act::Turn { by, stand: b.string("stand", "")? })?;
        Ok(this)
    }

    /// Another body's clip (`path`, `clip`) or an earlier one of this figure, moved onto these bones. `feet`: keep its feet where they stood. `map`: {theirs: ours} for names it cannot tell.
    fn r#use<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("use", &["path", "clip", "feet", "map"], 0, &args.items, &kwargs)?;
        let path = b.get("path").map(|_| b.string("path", "")).transpose()?;
        if let Some(p) = &path {
            reads(eval, p)?;
        }
        let map = pairs(&b, "map", |v| v.unpack_str().map(str::to_string).ok_or_else(|| anyhow::anyhow!("use() `map` is names to names")))?;
        act(this, eval, Act::Use { path, clip: b.get("clip").map(|_| b.string("clip", "")).transpose()?, feet: b.bool("feet", true)?, map })?;
        Ok(this)
    }

    /// An earlier clip over this one, on `bones` and what hangs on them. `add`: only what it changes, on top.
    fn layer<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("layer", &["clip", "bones", "weight", "start", "fade", "add"], 1, &args.items, &kwargs)?;
        let a = Act::Layer { clip: b.string("clip", "")?, bones: texts(&b, "bones", eval.heap())?, weight: b.f64("weight", 1.)?.clamp(0., 1.), start: b.f64("start", 0.)?, fade: b.f64("fade", 0.2)?, add: b.bool("add", false)? };
        act(this, eval, a)?;
        Ok(this)
    }

    /// `bone` and what hangs on it follow late and swing: a tail, ears, a strap.
    fn spring<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("spring", &["bone", "stiff", "damp", "heavy"], 1, &args.items, &kwargs)?;
        let a = Act::Spring { bone: b.string("bone", "")?, stiff: b.f64("stiff", 150.)?.clamp(1., 5000.), damp: b.f64("damp", 8.)?.clamp(0., 200.), heavy: b.f64("heavy", 0.)? };
        act(this, eval, a)?;
        Ok(this)
    }

    /// Motion capture put right: leaps mended, shaking smoothed but blows kept, feet that stand held on
    /// the floor. `loop`: a stretch that repeats cut out, (at least, at most) seconds long or True.
    /// `drift`: a steady wander taken out of a clip that means to stay. `thin`: keys left out where
    /// nothing moves by more than so many metres.
    fn clean<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let heap = eval.heap();
        let b = bind("clean", &["jitter", "pops", "feet", "loop", "drift", "thin"], 0, &args.items, &kwargs)?;
        let cycle = match b.get("loop") {
            None => None,
            Some(v) if v.unpack_bool() == Some(false) => None,
            Some(v) if v.unpack_bool() == Some(true) => Some([0.5, f64::MAX]),
            Some(v) => {
                let [least, most] = vecn::<2>(v, heap, "clean() `loop`, True or (least, most) seconds,")?;
                if !(least > 0. && most >= least) {
                    anyhow::bail!("clean() `loop` is (least, most) seconds, such as (.8, 1.4)");
                }
                Some([least, most])
            }
        };
        let thin = b.get("thin").map(|v| num(v, "clean() `thin`")).transpose()?;
        if thin.is_some_and(|t| !(1e-5..=0.1).contains(&t)) {
            anyhow::bail!("clean() `thin` is how far anything may move, in metres: .001 is a millimetre");
        }
        let how = Clean { pops: b.bool("pops", true)?, jitter: b.f64("jitter", 1.)?.clamp(0., 10.), feet: b.bool("feet", true)?, drift: b.bool("drift", false)?, cycle, thin };
        act(this, eval, Act::Clean(how))?;
        Ok(this)
    }

    /// Its end led into its start over the last `blend` seconds.
    fn r#loop<'v>(#[starlark(this)] this: Value<'v>, #[starlark(default = NoneType)] blend: Value<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let blend = if blend.is_none() { 0.25 } else { above(num(blend, "loop() `blend`")?, "loop() `blend`")? };
        act(this, eval, Act::Loop { blend })?;
        Ok(this)
    }

    /// What the finished clip must keep, checked with the rest of its findings: `bone` within
    /// `within` metres of `near` (a place, or `[(seconds, place), ..]`), or `still`, or `above` or
    /// `below` a height, from `start` to `end` seconds. It moves nothing.
    fn expect<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let b = bind("expect", &["bone", "near", "still", "above", "below", "within", "start", "end"], 1, &args.items, &kwargs)?;
        let heap = eval.heap();
        let near = match b.get("near") { Some(v) if !v.is_none() => way(v, heap, "expect() `near`")?, _ => Vec::new() };
        let opt = |k: &str| b.get(k).filter(|v| !v.is_none()).map(|_| b.f64(k, 0.)).transpose();
        let e = Expect { bone: b.string("bone", "")?, near, still: b.bool("still", false)?, above: opt("above")?, below: opt("below")?, within: b.f64("within", 0.03)?, start: b.f64("start", 0.)?, end: opt("end")? };
        if e.near.is_empty() && !e.still && e.above.is_none() && e.below.is_none() {
            anyhow::bail!("expect() needs near=, still=True, above= or below=");
        }
        if !(0.0001..=10.).contains(&e.within) {
            anyhow::bail!("expect() `within` is in metres: .03 is three centimetres");
        }
        act(this, eval, Act::Expect(e))?;
        Ok(this)
    }

    /// From `start` the body goes by its own weight: `push` metres a second at bone `at`, its muscles gone over `fade` seconds, down on the floor or on what scene() put there. `back`: staggered, and in the clip again so many seconds later. `only`: that bone and what hangs on it.
    fn ragdoll<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Named<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let r = crate::star_physics::ragdoll(&args, &kwargs, eval)?;
        act(this, eval, Act::Ragdoll(r))?;
        Ok(this)
    }

    /// `by` times as fast.
    fn speed<'v>(#[starlark(this)] this: Value<'v>, by: Value<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        act(this, eval, Act::Speed { by: above(num(by, "speed()")?, "speed()")?.clamp(0.02, 50.) })?;
        Ok(this)
    }

    /// Only from `start` to `end` seconds.
    fn trim<'v>(#[starlark(this)] this: Value<'v>, start: Value<'v>, end: Value<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        act(this, eval, Act::Trim { start: num(start, "trim() start")?, end: num(end, "trim() end")? })?;
        Ok(this)
    }

    fn reverse<'v>(#[starlark(this)] this: Value<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        act(this, eval, Act::Reverse)?;
        Ok(this)
    }

    /// Left and right swapped.
    fn mirror<'v>(#[starlark(this)] this: Value<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        act(this, eval, Act::Mirror)?;
        Ok(this)
    }

    /// The pelvis's way over the ground given to the root, and with `turn` the way it faces.
    fn root_motion<'v>(#[starlark(this)] this: Value<'v>, #[starlark(default = false)] turn: bool, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        act(this, eval, Act::RootMotion { turn })?;
        Ok(this)
    }

    /// The body kept over one spot: what way it goes is taken out, and with `turn` how it turns.
    fn in_place<'v>(#[starlark(this)] this: Value<'v>, #[starlark(default = false)] turn: bool, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        act(this, eval, Act::InPlace { turn })?;
        Ok(this)
    }
}

#[starlark_module]
pub fn figures(builder: &mut GlobalsBuilder) {
    /// Starts something with bones; its name is the mesh's in the game (SK_...).
    #[starlark(as_type = FigureHandle)]
    fn Figure<'v>(name: &str, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<FigureHandle> {
        let s = store(eval)?;
        let span = here(eval, &s.file);
        let mut r = s.recipe.borrow_mut();
        if r.figures.iter().any(|f| f.name == name) || r.assets.iter().any(|a| a.name == name) {
            anyhow::bail!("{name:?} was already started");
        }
        if name.is_empty() || name.contains(['/', '\\', '.']) {
            anyhow::bail!("a figure's name is a file name: letters, digits and _ ({name:?})");
        }
        r.figures.push(FigureRecipe { name: name.to_string(), span, ..Default::default() });
        Ok(FigureHandle { index: r.figures.len() - 1, name: name.to_string() })
    }
}
