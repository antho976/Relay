//! The rest of `solid.*` and `path.*` in a recipe: copies, sweeps, rope, chain, threads, letters,
//! cages, panels and mending (`crate::model`). Lines and lambdas are worked out here; meshes are not.

use crate::model::{curve, form, order, place, solid as made, text, Op};
use crate::recipe::Shape;
use crate::star_solid::{on_skin, seed, share, shape_of, SolidValue};
use crate::starlib::*;
use relay_mesh::math::{Xf, D3};
use starlark::environment::{GlobalsBuilder, MethodsBuilder};
use starlark::eval::Evaluator;
use starlark::starlark_module;
use starlark::values::tuple::UnpackTuple;
use starlark::values::{Heap, Value};
use starlark_map::small_map::SmallMap;
use std::f64::consts::TAU;

type Args<'v> = UnpackTuple<Value<'v>>;
type Kw<'v> = SmallMap<String, Value<'v>>;
type Out = anyhow::Result<SolidValue>;
type Line = Vec<(f64, f64, f64)>;

fn op(o: Op) -> SolidValue { SolidValue { shape: made(o) } }

fn above(b: &Bound, name: &str, usual: f64) -> anyhow::Result<f64> {
    let v = b.f64(name, usual)?;
    if v > 0. && v.is_finite() { Ok(v) } else { anyhow::bail!("{} should be above zero, is {v}", b.what(name)) }
}

fn maybe(b: &Bound, name: &str) -> anyhow::Result<Option<f64>> {
    b.get(name).map(|_| above(b, name, 1.)).transpose()
}

pub fn one_of(b: &Bound, name: &str, usual: &str, all: &[&str]) -> anyhow::Result<String> {
    let v = b.string(name, usual)?;
    if all.contains(&v.as_str()) { return Ok(v) }
    match nearest(&v, all) {
        Some(n) => anyhow::bail!("{} has no {v:?}; did you mean {n:?}?", b.what(name)),
        None => anyhow::bail!("{} is one of {}, not {v:?}", b.what(name), all.join(", ")),
    }
}

fn axis(b: &Bound, name: &str, usual: &str) -> anyhow::Result<u8> {
    Ok(match one_of(b, name, usual, &["x", "y", "z"])?.as_str() { "x" => 0, "y" => 1, _ => 2 })
}

/// How many sides were asked for; 0 for as many as its length lets it have.
fn sides(b: &Bound, least: u32) -> anyhow::Result<u32> {
    Ok(if b.get("seg").is_some() { b.uint("seg", 8, least)?.min(32) } else { 0 })
}

/// A line's points, in space or flat on the ground.
pub fn line<'v>(v: Value<'v>, heap: Heap<'v>, what: &str) -> anyhow::Result<Vec<D3>> {
    let p: Vec<D3> = list(v, heap, what)?.into_iter().map(|p| {
        let n = list(p, heap, what)?;
        match n.len() { 2 => vecn::<2>(p, heap, what).map(|[x, y]| [x, y, 0.]), _ => vecn::<3>(p, heap, what) }
    }).collect::<anyhow::Result<_>>()?;
    if p.iter().flatten().any(|x| !x.is_finite()) { anyhow::bail!("{what} has a point that is no number") }
    let c = curve::clean(&p);
    if c.len() < 2 { anyhow::bail!("{what} needs two points or more that differ, such as [(0, 0, 0), (1, 0, 0)] or path.spline(..)") }
    Ok(c)
}

fn path_arg<'v>(b: &Bound<'v>, name: &str, heap: Heap<'v>) -> anyhow::Result<Vec<D3>> {
    line(b.get(name).unwrap_or(Value::new_none()), heap, &b.what(name))
}

fn up<'v>(b: &Bound<'v>, heap: Heap<'v>) -> anyhow::Result<Option<D3>> {
    b.get("up").map(|v| vecn::<3>(v, heap, &b.what("up")).and_then(|u| if curve::long(u) > 1e-9 { Ok(curve::way(u)) } else { anyhow::bail!("{} should be a way, such as (0, 0, 1)", b.what("up")) })).transpose()
}

/// A number, or a function of 0 to 1 along it, at each of some places.
fn along<'v>(b: &Bound<'v>, name: &str, at: &[f64], usual: f64, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Vec<Value<'v>>> {
    let heap = eval.heap();
    let Some(v) = b.get(name) else { return Ok(vec![heap.alloc(usual); at.len()]) };
    if num(v, "").is_ok() || v.get_type() == "tuple" || v.get_type() == "list" { return Ok(vec![v; at.len()]) }
    at.iter().map(|t| eval.eval_function(v, &[heap.alloc(*t)], &[]).map_err(|e| anyhow::anyhow!("{}: {}", b.what(name), e.without_diagnostic()))).collect()
}

fn numbers<'v>(b: &Bound<'v>, name: &str, at: &[f64], usual: f64, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Vec<f64>> {
    let what = b.what(name);
    along(b, name, at, usual, eval)?.into_iter().map(|v| num(v, &what).and_then(|x| if x.is_finite() { Ok(x) } else { anyhow::bail!("{what} gives {x}") })).collect()
}

/// One number for both ways, or two.
fn pair<'v>(v: Value<'v>, heap: Heap<'v>, what: &str) -> anyhow::Result<[f64; 2]> {
    match num(v, what) { Ok(n) => Ok([n; 2]), Err(_) => vecn::<2>(v, heap, what) }
}

fn placed<'v>(shape: Shape, b: &Bound<'v>, heap: Heap<'v>) -> Out {
    let xf = b.place(heap)?;
    Ok(SolidValue { shape: if xf == Xf::IDENTITY { shape } else { Shape::Solid(Box::new(crate::recipe::Solid::Moved { of: shape, xf })) } })
}

fn side<'v>(b: &Bound<'v>, usual: &str, heap: Heap<'v>) -> anyhow::Result<place::Side> {
    match b.get("side") {
        Some(v) if v.unpack_str().is_none() => {
            let w = vecn::<3>(v, heap, &b.what("side"))?;
            if curve::long(w) < 1e-9 { anyhow::bail!("{} should be a way, such as (0, -1, 0)", b.what("side")) }
            Ok(place::Side::Way(curve::small(curve::way(w))))
        }
        _ => Ok(place::Side::named(&one_of(b, "side", usual, &place::Side::NAMES)?).expect("named")),
    }
}

fn within<'v>(b: &Bound<'v>, heap: Heap<'v>) -> anyhow::Result<Option<[D3; 2]>> {
    let Some(v) = b.get("within") else { return Ok(None) };
    let [p, q] = <[D3; 2]>::try_from(points3(v, heap, &b.what("within"))?).map_err(|_| anyhow::anyhow!("{} is two corners of a box", b.what("within")))?;
    Ok(Some([std::array::from_fn(|k| p[k].min(q[k])), std::array::from_fn(|k| p[k].max(q[k]))]))
}

/// A solid, or a list of them.
fn some<'v>(v: Value<'v>, heap: Heap<'v>, what: &str) -> anyhow::Result<Vec<Shape>> {
    if v.get_type() != "list" && v.get_type() != "tuple" { return Ok(vec![shape_of(v, what)?]) }
    let all = list(v, heap, what)?.into_iter().map(|v| shape_of(v, what)).collect::<anyhow::Result<Vec<_>>>()?;
    if all.is_empty() { anyhow::bail!("{what} is an empty list") }
    Ok(all)
}

const SCATTER: &[&str] = &["on", "n", "density", "gap", "by", "seed", "align", "turn", "lean", "scale", "sink", "slope", "overlap"];

fn scattered<'v>(of: Vec<Shape>, b: &Bound<'v>, heap: Heap<'v>) -> Out {
    let on = shape_of(b.get("on").unwrap_or(Value::new_none()), &b.what("on"))?;
    let scale = b.get("scale").map_or(Ok([0.8, 1.2]), |v| pair(v, heap, &b.what("scale")))?;
    if scale[0] <= 0. || scale[1] < scale[0] { anyhow::bail!("{} is the least and the most, such as (.7, 1.3)", b.what("scale")) }
    let slope = b.get("slope").map_or(Ok([0., 180.]), |v| match num(v, "") { Ok(most) => Ok([0., most]), Err(_) => vecn::<2>(v, heap, &b.what("slope")) })?;
    let n = b.get("n").map(|v| num(v, &b.what("n")).and_then(|n| if (1. ..=400_000.).contains(&n) { Ok(n as u32) } else { anyhow::bail!("{} is from 1 to 400,000, not {n}", b.what("n")) })).transpose()?;
    Ok(op(Op::Scatter(place::Scatter {
        of, on, n, density: maybe(b, "density")?, gap: maybe(b, "gap")?,
        by: b.get("by").map(|v| on_skin(v, &b.what("by"))).transpose()?,
        seed: seed(b)? as u64, align: share(b, "align", 1.)?, turn: b.f64("turn", 360.)?, lean: b.f64("lean", 0.)?.clamp(0., 90.),
        scale, sink: b.f64("sink", 0.)?, slope, overlap: b.bool("overlap", false)?,
    })))
}

const RIVETS: [&str; 7] = ["dome", "flat", "cone", "pyramid", "nail", "hex", "screw"];

fn rivet(r: f64, how: &str) -> Shape {
    let l = |prof: Vec<[f64; 2]>, seg: u32| Shape::Lathe { prof, seg, rim: Vec::new(), inside: false };
    let s = -r * 0.3;
    match how {
        "flat" => l(vec![[0., s], [r * 0.92, s], [r, 0.], [r, r * 0.22], [r * 0.86, r * 0.32], [0., r * 0.34]], 16),
        "cone" => l(vec![[0., s], [r, s], [r, 0.], [r * 0.9, r * 0.12], [r * 0.12, r * 1.25], [0., r * 1.3]], 16),
        "pyramid" => { let mut m = l(vec![[0., s], [r * 1.2, s], [r * 1.2, r * 0.1], [0., r * 0.95]], 4); m = Shape::Solid(Box::new(crate::recipe::Solid::Moved { of: m, xf: Xf::rotate(2, 45.) })); m }
        "nail" => l(vec![[0., s], [r, s], [r, r * 0.1], [r * 0.82, r * 0.3], [r * 0.4, r * 0.38], [0., r * 0.36]], 8),
        "hex" => l(vec![[0., s], [r, s], [r, r * 0.5], [r * 0.88, r * 0.62], [0., r * 0.62]], 6),
        "screw" => made(Op::Copies { of: vec![Shape::Solid(Box::new(crate::recipe::Solid::Mix { of: l(vec![[0., s], [r * 0.9, s], [r, 0.], [r * 0.94, r * 0.22], [r * 0.7, r * 0.4], [0., r * 0.48]], 20), how: "cut".into(), with: vec![Shape::Box { size: [r * 1.5, r * 0.26, r * 0.7], bev: 0., seg: 1 }].into_iter().map(|b| Shape::Solid(Box::new(crate::recipe::Solid::Moved { of: b, xf: Xf::translate([0., 0., r * 0.55]) }))).collect() }))], at: vec![(0, Xf::IDENTITY)] }),
        _ => l(vec![[0., s], [r, s], [r, r * 0.06], [r * 0.92, r * 0.34], [r * 0.7, r * 0.58], [r * 0.38, r * 0.7], [0., r * 0.74]], 14),
    }
}

/// Frames at `n` even places of a line, both ends among them unless it is closed.
fn stations(p: &[D3], n: usize, closed: bool, up: Option<D3>) -> Vec<curve::Frame> {
    let gaps = if closed { n } else { (n - 1).max(1) };
    let k = 240usize.div_ceil(gaps);
    let f = curve::frames(&curve::even(p, gaps * k, closed), closed, up);
    (0..n).filter_map(|i| f.get(i * k).copied()).collect()
}

type Corner = (f64, f64, f64);

#[starlark_module]
pub fn methods(builder: &mut MethodsBuilder) {
    /// `n` copies, each `step` on from the last, and turned and scaled as much again.
    fn array<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, heap: Heap<'v>) -> anyhow::Result<SolidValue> {
        let b = bind("array", &["n", "step", "rot", "scale"], 2, &args.items, &kwargs)?;
        let of = shape_of(this, "array")?;
        // A grid when it counts three ways.
        if num(b.get("n").expect("required"), "").is_err() {
            let n = vecn::<3>(b.get("n").expect("required"), heap, &b.what("n"))?;
            if n.iter().any(|x| *x < 1. || x.fract() != 0.) || n.iter().product::<f64>() > 200_000. { anyhow::bail!("array() `n` is how many, or how many along x, y and z such as (4, 3, 1)") }
            let s = b.v3("step", [1.; 3], heap)?;
            let at = (0..n[2] as u32).flat_map(|k| (0..n[1] as u32).flat_map(move |j| (0..n[0] as u32).map(move |i| [i, j, k]))).map(|i| (0, Xf::translate(std::array::from_fn(|k| i[k] as f64 * s[k])))).collect();
            return Ok(op(Op::Copies { of: vec![of], at }));
        }
        let n = b.uint("n", 2, 1)?;
        let scale = above(&b, "scale", 1.)?;
        let one = Xf::at_rot(b.v3("step", [1., 0., 0.], heap)?, b.v3("rot", [0.; 3], heap)?).then_after(&Xf::scale([scale; 3]));
        let mut xf = Xf::IDENTITY;
        let at = (0..n).map(|_| { let x = xf; xf = xf.then_after(&one); (0, x) }).collect();
        Ok(op(Op::Copies { of: vec![of], at }))
    }

    /// With the others in one, each as it is: nothing is cut where they meet, so a hundred beads cost nothing. join() makes one skin of them.
    fn add<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] with: UnpackTuple<Value<'v>>) -> anyhow::Result<SolidValue> {
        // Added to one after another in a loop, they are one list and not a list in a list in a list.
        let mut of = match shape_of(this, "add")? {
            Shape::Solid(s) => match *s {
                crate::recipe::Solid::Model(o) => match *o {
                    Op::Copies { of, at } if at.len() == of.len() && at.iter().enumerate().all(|(i, (k, x))| *k as usize == i && *x == Xf::IDENTITY) => of,
                    o => vec![crate::model::solid(o)],
                },
                s => vec![Shape::Solid(Box::new(s))],
            },
            s => vec![s],
        };
        for w in &with.items { of.push(shape_of(*w, "add()")?) }
        let at = (0..of.len()).map(|i| (i as u32, Xf::IDENTITY)).collect();
        Ok(op(Op::Copies { of, at }))
    }

    /// `n` copies round an axis through the origin, over `turn` degrees; `r` moves each out along x (y for x) first.
    fn around<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>) -> anyhow::Result<SolidValue> {
        let b = bind("around", &["n", "axis", "r", "turn", "rise", "face"], 1, &args.items, &kwargs)?;
        let (n, a, r, turn, rise) = (b.uint("n", 6, 1)?, axis(&b, "axis", "z")? as usize, b.f64("r", 0.)?, b.f64("turn", 360.)?, b.f64("rise", 0.)?);
        let gaps = if (turn.abs() - 360.).abs() < 1e-9 && rise == 0. { n } else { (n - 1).max(1) } as f64;
        let mut out = [0.; 3];
        out[if a == 0 { 1 } else { 0 }] = r;
        let face = b.bool("face", true)?;
        let at = (0..n).map(|i| {
            let t = turn * i as f64 / gaps;
            let round = Xf::rotate(a, t);
            let mut up = [0.; 3];
            up[a] = rise * i as f64 / gaps;
            let x = round.then_after(&Xf::translate(out));
            (0, Xf::translate(up).then_after(&if face { x } else { x.then_after(&Xf::rotate(a, -t)) }))
        }).collect();
        Ok(op(Op::Copies { of: vec![shape_of(this, "around")?], at }))
    }

    /// Copies down a path, `n` of them or one `every` so far: x goes along it and z is up. `scale` and `twist` (degrees): numbers, or functions of 0 to 1.
    fn along<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<SolidValue> {
        let b = bind("along", &["path", "n", "every", "twist", "scale", "up", "closed", "face"], 1, &args.items, &kwargs)?;
        let heap = eval.heap();
        let (p, closed) = (path_arg(&b, "path", heap)?, b.bool("closed", false)?);
        let n = match (b.get("n"), maybe(&b, "every")?) {
            (Some(_), _) => b.uint("n", 2, 1)? as f64,
            (None, Some(e)) => (curve::length(&p, closed) / e).round().max(1.) + if closed { 0. } else { 1. },
            _ => anyhow::bail!("along() needs `n` or `every`"),
        };
        if n > 100_000. { anyhow::bail!("along() would make {n} copies; make `every` larger") }
        let f = stations(&p, n as usize, closed, up(&b, heap)?);
        let at: Vec<f64> = (0..f.len()).map(|i| i as f64 / (f.len().max(2) - 1) as f64).collect();
        let (scale, twist, face) = (numbers(&b, "scale", &at, 1., eval)?, numbers(&b, "twist", &at, 0., eval)?, b.bool("face", true)?);
        if scale.iter().any(|s| *s <= 0.) { anyhow::bail!("along() `scale` should stay above zero") }
        let at = f.iter().zip(scale.iter().zip(&twist)).map(|(f, (s, t))| {
            let (x, y, z) = if face { (f.t, curve::times(f.x, -1.), f.y) } else { ([1., 0., 0.], [0., 1., 0.], [0., 0., 1.]) };
            let (y, z) = (curve::turned(y, x, t.to_radians()), curve::turned(z, x, t.to_radians()));
            (0, Xf(std::array::from_fn(|k| [x[k] * s, y[k] * s, z[k] * s, f.at[k]])))
        }).collect();
        Ok(op(Op::Copies { of: vec![shape_of(this, "along")?], at }))
    }

    /// Strewn over another solid's surface: only the copies, to add with their own material.
    fn scatter<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, heap: Heap<'v>) -> anyhow::Result<SolidValue> {
        let b = bind("scatter", SCATTER, 1, &args.items, &kwargs)?;
        scattered(vec![shape_of(this, "scatter")?], &b, heap)
    }

    /// Rivets (or another solid as `head`) round the rims of its flat faces, `inset` from them: only the rivets.
    fn rivets<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, heap: Heap<'v>) -> anyhow::Result<SolidValue> {
        let b = bind("rivets", &["every", "r", "inset", "side", "how", "head", "fill", "corners", "within"], 1, &args.items, &kwargs)?;
        let every = above(&b, "every", 0.05)?;
        let r = above(&b, "r", every * 0.12)?;
        let of = match b.get("head") { Some(v) => shape_of(v, &b.what("head"))?, None => rivet(r, &one_of(&b, "how", "dome", &RIVETS)?) };
        Ok(op(Op::Studs(place::Studs { of, on: shape_of(this, "rivets")?, side: side(&b, "all", heap)?, every, inset: b.f64("inset", r * 2.2)?.max(0.), fill: b.bool("fill", false)?, corners: b.bool("corners", false)?, within: within(&b, heap)? })))
    }

    /// Pulled about by a cage of `n` by `n` by `n` points: fn(x, y, z), each 0 to 1 across it, says how far in metres.
    fn lattice<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<SolidValue> {
        let b = bind("lattice", &["fn", "n"], 1, &args.items, &kwargs)?;
        let heap = eval.heap();
        let n = match b.get("n") { None => [4.; 3], Some(v) => match num(v, "") { Ok(n) => [n; 3], Err(_) => vecn::<3>(v, heap, &b.what("n"))? } };
        if n.iter().any(|x| x.fract() != 0. || !(2. ..=16.).contains(x)) { anyhow::bail!("lattice() `n` is from 2 to 16 points a side") }
        let n = n.map(|x| x as u32);
        let f = b.get("fn").expect("required");
        let mut push = Vec::new();
        for k in 0..n[2] { for j in 0..n[1] { for i in 0..n[0] {
            let at = [(i, n[0]), (j, n[1]), (k, n[2])].map(|(i, n)| heap.alloc(i as f64 / (n - 1) as f64));
            let v = eval.eval_function(f, &at, &[]).map_err(|e| anyhow::anyhow!("lattice() `fn`: {}", e.without_diagnostic()))?;
            let v = if v.is_none() { [0.; 3] } else { vecn::<3>(v, heap, "lattice() `fn(x, y, z)`")? };
            if v.iter().any(|x| !x.is_finite()) { anyhow::bail!("lattice() `fn` gives something that is no number") }
            push.push(curve::small(v));
        } } }
        Ok(op(Op::Lattice(form::Lattice { of: shape_of(this, "lattice")?, n, push })))
    }

    /// Bent to run along a path: what lay along `axis` does. `fit`: stretched to be as long as the path.
    fn follow<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, heap: Heap<'v>) -> anyhow::Result<SolidValue> {
        let b = bind("follow", &["path", "axis", "fit", "closed", "up"], 1, &args.items, &kwargs)?;
        let (p, closed) = (path_arg(&b, "path", heap)?, b.bool("closed", false)?);
        let path = if p.len() < 200 { curve::even(&p, 240, closed) } else { p };
        Ok(op(Op::Follow(form::Follow { of: shape_of(this, "follow")?, path, axis: axis(&b, "axis", "x")?, closed, up: up(&b, heap)?, fit: b.bool("fit", closed)? })))
    }

    /// Laid on another solid's surface, `offset` off it and as thick as it was: along `way`, or to what is nearest.
    fn wrap<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, heap: Heap<'v>) -> anyhow::Result<SolidValue> {
        let b = bind("wrap", &["on", "way", "offset"], 1, &args.items, &kwargs)?;
        let way = b.get("way").map(|v| vecn::<3>(v, heap, &b.what("way")).and_then(|w| if curve::long(w) > 1e-9 { Ok(curve::small(curve::way(w))) } else { anyhow::bail!("wrap() `way` is the way it is laid, such as (0, 0, -1)") })).transpose()?;
        Ok(op(Op::Wrap(form::Wrap { of: shape_of(this, "wrap")?, on: shape_of(b.get("on").expect("required"), &b.what("on"))?, way, off: b.f64("offset", 0.)? })))
    }

    /// Flat faces on a side sunk `deep` within a margin of `by`: a panel.
    fn inset<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, heap: Heap<'v>) -> anyhow::Result<SolidValue> {
        let b = bind("inset", &["by", "deep", "side", "bev", "within"], 2, &args.items, &kwargs)?;
        let deep = b.f64("deep", 0.01)?;
        if deep == 0. || !deep.is_finite() { anyhow::bail!("inset() `deep` should not be zero; less than zero stands out") }
        Ok(op(Op::Panel(form::Panel { of: shape_of(this, "inset")?, side: side(&b, "all", heap)?, inset: b.f64("by", 0.)?.max(0.), deep, bev: b.f64("bev", 0.)?.max(0.), within: within(&b, heap)? })))
    }

    /// Flat faces on a side drawn out `by` metres, within a margin of `inset`; less than zero goes in.
    fn extrude<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, heap: Heap<'v>) -> anyhow::Result<SolidValue> {
        let b = bind("extrude", &["by", "side", "inset", "bev", "within"], 1, &args.items, &kwargs)?;
        let by = b.f64("by", 0.)?;
        if by == 0. || !by.is_finite() { anyhow::bail!("extrude() `by` should not be zero") }
        Ok(op(Op::Panel(form::Panel { of: shape_of(this, "extrude")?, side: side(&b, "top", heap)?, inset: b.f64("inset", 0.)?.max(0.), deep: -by, bev: b.f64("bev", 0.)?.max(0.), within: within(&b, heap)? })))
    }

    /// Grooves all round, across an axis: `every` so far, or `at` places on it. Panel lines, flutes' rings, a barrel's seams.
    fn grooves<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, heap: Heap<'v>) -> anyhow::Result<SolidValue> {
        let b = bind("grooves", &["every", "axis", "at", "w", "deep"], 0, &args.items, &kwargs)?;
        let at = b.get("at").map_or(Ok(Vec::new()), |v| match num(v, "") { Ok(x) => Ok(vec![x]), Err(_) => list(v, heap, &b.what("at"))?.into_iter().map(|x| num(x, &b.what("at"))).collect() })?;
        let every = maybe(&b, "every")?;
        if every.is_none() && at.is_empty() { anyhow::bail!("grooves() needs `every` or `at`") }
        let w = above(&b, "w", 0.004)?;
        Ok(op(Op::Grooves(form::Grooves { of: shape_of(this, "grooves")?, axis: axis(&b, "axis", "z")?, at, every, w, deep: above(&b, "deep", w)? })))
    }

    /// Small machine parts over its flat faces, about `size` across: only the parts.
    fn greeble<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, heap: Heap<'v>) -> anyhow::Result<SolidValue> {
        let b = bind("greeble", &["size", "high", "side", "inset", "share", "seed", "within"], 1, &args.items, &kwargs)?;
        let size = above(&b, "size", 0.1)?;
        Ok(op(Op::Greeble(form::Greeble { on: shape_of(this, "greeble")?, side: side(&b, "top", heap)?, size, high: above(&b, "high", size * 0.25)?, inset: b.f64("inset", size * 0.1)?.max(0.), share: share(&b, "share", 0.85)?, seed: seed(&b)? as u64, within: within(&b, heap)? })))
    }

    /// Melted into one skin with others over about `r`: `a.blend(b, c, r = .05)`.
    fn blend<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, heap: Heap<'v>) -> anyhow::Result<SolidValue> {
        let b = bind("blend", &["r", "fine", "tris"], 0, &[], &kwargs)?;
        let mut of = vec![shape_of(this, "blend")?];
        for v in &args.items { of.extend(some(*v, heap, "what blend() takes")?) }
        if of.len() < 2 { anyhow::bail!("blend() needs another solid; one alone is made one skin by remesh(voxel=..)") }
        Ok(op(Op::Fuse(form::Fuse { of, r: above(&b, "r", 0.05)?, grow: 0., cell: maybe(&b, "fine")?, tris: maybe(&b, "tris")?.map(|t| t as u32) })))
    }

    /// Its skin moved out `by` metres all over, or in; what meets is one.
    fn offset<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>) -> anyhow::Result<SolidValue> {
        let b = bind("offset", &["by", "fine", "tris"], 1, &args.items, &kwargs)?;
        let grow = b.f64("by", 0.)?;
        if grow == 0. || !grow.is_finite() { anyhow::bail!("offset() `by` should not be zero") }
        Ok(op(Op::Fuse(form::Fuse { of: vec![shape_of(this, "offset")?], r: 0., grow, cell: maybe(&b, "fine")?, tris: maybe(&b, "tris")?.map(|t| t as u32) })))
    }

    /// Triangles all about `edge` long, edges sharper than `sharp` kept; or `voxel`: one closed skin over whatever it was, from cells that size.
    fn remesh<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>) -> anyhow::Result<SolidValue> {
        let b = bind("remesh", &["edge", "sharp", "voxel", "tris"], 0, &args.items, &kwargs)?;
        let of = shape_of(this, "remesh")?;
        if let Some(cell) = maybe(&b, "voxel")? {
            return Ok(op(Op::Fuse(form::Fuse { of: vec![of], r: 0., grow: 0., cell: Some(cell), tris: maybe(&b, "tris")?.map(|t| t as u32) })));
        }
        Ok(op(Op::Remesh { of, edge: maybe(&b, "edge")?.unwrap_or(0.), sharp: b.f64("sharp", 35.)?.clamp(1., 180.) }))
    }

    /// Put right: points welded, faces turned outward, holes closed, bits smaller than a `loose` share of it dropped.
    fn mend<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>) -> anyhow::Result<SolidValue> {
        let b = bind("mend", &["weld", "loose", "close"], 0, &args.items, &kwargs)?;
        Ok(op(Op::Mend(order::Mend { of: shape_of(this, "mend")?, weld: b.f64("weld", 0.)?.max(0.), loose: share(&b, "loose", 0.02)?, close: b.bool("close", true)? })))
    }

    /// Set to a size with its pivot right: `size` its longest side or `height`; `pivot` base, centre, corner or keep; `up` which of its axes is up.
    fn fit<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>) -> anyhow::Result<SolidValue> {
        let b = bind("fit", &["size", "height", "pivot", "up"], 0, &args.items, &kwargs)?;
        Ok(op(Op::Fit(order::Fit { of: shape_of(this, "fit")?, size: maybe(&b, "size")?, height: maybe(&b, "height")?, pivot: one_of(&b, "pivot", "base", &["base", "centre", "center", "corner", "keep"])?.replace("center", "centre"), up: one_of(&b, "up", "z", &["z", "y", "-y", "x", "-x", "-z"])? })))
    }

    /// UVs that lay each flat side across the band from `v0` to `v1` of a trim sheet, running along an axis.
    fn trim<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>) -> anyhow::Result<SolidValue> {
        let b = bind("trim", &["v0", "v1", "along"], 2, &args.items, &kwargs)?;
        let band = [b.f64("v0", 0.)?, b.f64("v1", 1.)?];
        if band[0] == band[1] { anyhow::bail!("trim() needs a band with a width, such as trim(0, .25)") }
        Ok(op(Op::Trim(order::Trim { of: shape_of(this, "trim")?, band, along: axis(&b, "along", "x")? })))
    }

    /// Its two far corners, for placing other things by: ((x, y, z), (x, y, z)). Makes it, so not for sculpted ones.
    fn bounds<'v>(#[starlark(this)] this: Value<'v>) -> anyhow::Result<(Corner, Corner)> {
        let m = crate::shapes::shape_mesh(&shape_of(this, "bounds")?, &Default::default()).map_err(|e| anyhow::anyhow!("bounds(): {e}"))?;
        let (lo, hi) = m.bounds().ok_or_else(|| anyhow::anyhow!("bounds() of nothing"))?;
        let t = |v: [f32; 3]| (v[0] as f64, v[1] as f64, v[2] as f64);
        Ok((t(lo), t(hi)))
    }
}

#[starlark_module]
pub fn solids(builder: &mut GlobalsBuilder) {
    /// A section run along a path: an outline of (x right, y up) points, or one by name with a `size`; `scale`
    /// (a number or (w, h)) and `twist` (degrees) as numbers or functions of 0 to 1 along it.
    fn sweep<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<SolidValue> {
        let b = bind("solid.sweep", &["section", "path", "size", "scale", "twist", "bend", "closed", "cap", "up", "seg", "at", "rot", "m"], 2, &args.items, &kwargs)?;
        let heap = eval.heap();
        let mut path = path_arg(&b, "path", heap)?;
        let closed = b.bool("closed", false)?;
        let bend = b.f64("bend", 0.)?;
        if bend > 0. {
            if closed { let n = path.len(); let mid = curve::between(path[n - 1], path[0], 0.5); path.insert(0, mid); path.push(mid); }
            path = curve::clean(&bend_path(&path, bend));
            if closed { path.pop(); }
        }
        let v = b.get("section").expect("required");
        let sec = |v: Value<'v>| -> anyhow::Result<Vec<[f64; 2]>> {
            let mut p = points2(v, heap, "solid.sweep() `section`")?;
            p.dedup();
            if p.len() > 1 && p[0] == p[p.len() - 1] { p.pop(); }
            if p.len() < 3 { anyhow::bail!("solid.sweep() `section` needs three points or more") }
            Ok(p)
        };
        let twist_or = b.get("twist").is_some_and(|v| num(v, "").is_ok());
        // What changes on the way needs places to change at.
        let turns = b.get("scale").is_some_and(|v| num(v, "").is_err()) || b.get("twist").is_some() || (v.unpack_str().is_none() && v.get_type() == "function");
        if turns && path.len() < 24 { let n = 48usize.max(path.len()); path = curve::even(&path, n, closed) }
        let total = curve::length(&path, closed).max(1e-12);
        let mut run = 0.;
        let at: Vec<f64> = (0..path.len()).map(|i| { if i > 0 { run += curve::long(curve::minus(path[i], path[i - 1])) } run / total }).collect();
        let mut sections = if let Some(name) = v.unpack_str() {
            let name = one_of(&b, "section", name, &curve::SECTIONS)?;
            // Of a named one alone: with points of one's own it is not looked at, which is an error (`unread`).
            let [w, h] = b.get("size").map_or(Ok([0.05; 2]), |v| pair(v, heap, &b.what("size")))?;
            if w <= 0. || h <= 0. { anyhow::bail!("solid.sweep() `size` should be above zero") }
            vec![curve::section(&name, w, h, b.uint("seg", 16, 3)? as usize).expect("named")]
        } else if v.get_type() == "function" {
            along(&b, "section", &at, 0., eval)?.into_iter().map(sec).collect::<anyhow::Result<Vec<_>>>()?
        } else {
            vec![sec(v)?]
        };
        if sections.iter().any(|s| s.len() != sections[0].len()) { anyhow::bail!("solid.sweep() `section(t)` should give the same number of points all the way") }
        if relay_mesh::tri::signed_area2(&sections[0]) < 0. { sections.iter_mut().for_each(|s| s.reverse()) }
        let scale: Vec<[f64; 2]> = if b.get("scale").is_some() { along(&b, "scale", &at, 1., eval)?.into_iter().map(|v| pair(v, heap, "solid.sweep() `scale`")).collect::<anyhow::Result<_>>()? } else { vec![[1.; 2]] };
        if scale.iter().flatten().any(|x| !x.is_finite() || *x < 0.) { anyhow::bail!("solid.sweep() `scale` should not be less than zero") }
        let mut twist = numbers(&b, "twist", &at, 0., eval)?;
        // One number is how far it has turned by the end.
        if twist_or { twist.iter_mut().zip(&at).for_each(|(t, a)| *t *= a) }
        let cap = match b.get("cap") { None => [true; 2], Some(v) => match v.unpack_bool() { Some(c) => [c; 2], None => { let v = list(v, heap, &b.what("cap"))?; if v.len() != 2 { anyhow::bail!("solid.sweep() `cap` is True, False or two of them") } [v[0].to_bool(), v[1].to_bool()] } } };
        placed(made(Op::Sweep(curve::Sweep { path, sections, scale, twist, closed, cap, up: up(&b, heap)? })), &b, heap)
    }

    /// Rope of `strands` laid round each other, `r` half as thick as the whole.
    fn rope<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, heap: Heap<'v>) -> anyhow::Result<SolidValue> {
        let b = bind("solid.rope", &["path", "r", "strands", "pitch", "closed", "seg", "bound"], 2, &args.items, &kwargs)?;
        let r = above(&b, "r", 0.01)?;
        Ok(op(Op::Rope(curve::Rope { path: path_arg(&b, "path", heap)?, r, strands: b.uint("strands", 3, 2)?.min(24), how: "laid".into(), pitch: above(&b, "pitch", r * 7.)?, closed: b.bool("closed", false)?, seg: sides(&b, 3)?, bound: b.bool("bound", false)? })))
    }

    /// A plait: three strands flat like hair or leather, or an even number, four and more, as a round sleeve.
    fn braid<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, heap: Heap<'v>) -> anyhow::Result<SolidValue> {
        let b = bind("solid.braid", &["path", "r", "strands", "pitch", "closed", "seg", "bound"], 2, &args.items, &kwargs)?;
        let (r, n) = (above(&b, "r", 0.01)?, b.uint("strands", 3, 3)?);
        if n != 3 && (n % 2 == 1 || n > 32) { anyhow::bail!("solid.braid() `strands` is 3 (flat), or 4, 6, 8 .. 32 (round), not {n}") }
        let pitch = if n == 3 { r * 5.6 } else { r * 6. };
        Ok(op(Op::Rope(curve::Rope { path: path_arg(&b, "path", heap)?, r, strands: n, how: if n == 3 { "flat" } else { "round" }.into(), pitch: above(&b, "pitch", pitch)?, closed: b.bool("closed", false)?, seg: sides(&b, 3)?, bound: b.bool("bound", false)? })))
    }

    /// Links in one another along a path, ending where it ends; path.hang(a, b) is how it hangs.
    fn chain<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, heap: Heap<'v>) -> anyhow::Result<SolidValue> {
        let b = bind("solid.chain", &["path", "wire", "length", "width", "how", "turn", "closed", "seg"], 2, &args.items, &kwargs)?;
        let wire = above(&b, "wire", 0.005)?;
        let how = one_of(&b, "how", "oval", &["oval", "round", "square", "stud"])?;
        let round = how == "round";
        let link = [above(&b, "length", wire * if round { 5.6 } else { 5. })?, above(&b, "width", wire * if round { 5.6 } else if how == "stud" { 3.9 } else { 3.5 })?];
        if link[0] < wire * 3.4 || link[1] < wire * 3.1 { anyhow::bail!("solid.chain() links should be longer than 3.4 and wider than 3.1 times the wire ({:.4} and {:.4} m), or the next would not go through", wire * 3.4, wire * 3.1) }
        Ok(op(Op::Chain(curve::Chain { path: path_arg(&b, "path", heap)?, wire, link, how, turn: b.f64("turn", 90.)?, closed: b.bool("closed", false)?, seg: sides(&b, 4)? })))
    }

    /// A coil spring up z: `r` to the middle of the wire, its end turns lying close.
    fn spring<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, heap: Heap<'v>) -> anyhow::Result<SolidValue> {
        let b = bind("solid.spring", &["r", "h", "turns", "wire", "r2", "seg", "at", "rot", "m"], 2, &args.items, &kwargs)?;
        let (r, h, turns) = (above(&b, "r", 0.02)?, above(&b, "h", 0.1)?, above(&b, "turns", 8.)?);
        let wire = above(&b, "wire", r * 0.16)?;
        if wire * turns > h * 1.02 { anyhow::bail!("solid.spring() cannot be {h} m high: {turns} turns of {wire} m wire lie {:.3} m high touching", wire * turns) }
        let r2 = above(&b, "r2", r)?;
        let n = ((turns * 24.) as usize).min(20_000);
        // Close for the first and the last turn, then open.
        let close = if turns > 3. && h > wire * turns * 1.2 { 1. } else { 0. };
        let free = (h - wire - 2. * close * wire) / (turns - 2. * close).max(1e-9);
        let pts = (0..=n).map(|i| {
            let t = turns * i as f64 / n as f64;
            let z = wire / 2. + if t < close { t * wire } else if t > turns - close { h - wire - (turns - t) * wire } else { close * wire + (t - close) * free };
            let k = r + (r2 - r) * i as f64 / n as f64;
            [k * (TAU * t).cos(), k * (TAU * t).sin(), z]
        }).collect::<Vec<_>>();
        let radii = vec![wire / 2.; pts.len()];
        placed(Shape::Tube { pts, radii, seg: b.uint("seg", 10, 3)?, cap: true, closed: false }, &b, heap)
    }

    /// A screw's thread along z from 0, `r` its outside, its ends run out.
    fn thread<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, heap: Heap<'v>) -> anyhow::Result<SolidValue> {
        let b = bind("solid.thread", &["r", "h", "pitch", "deep", "seg", "at", "rot", "m"], 2, &args.items, &kwargs)?;
        placed(thread(&b, above(&b, "r", 0.01)?, above(&b, "h", 0.05)?)?, &b, heap)
    }

    /// A bolt, its shank `l` long up z from 0 and its head below: "hex", "square", "round", "socket" or "eye".
    fn bolt<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, heap: Heap<'v>) -> anyhow::Result<SolidValue> {
        let b = bind("solid.bolt", &["r", "l", "head", "thread", "pitch", "seg", "at", "rot", "m"], 2, &args.items, &kwargs)?;
        let (r, l) = (above(&b, "r", 0.005)?, above(&b, "l", 0.04)?);
        let seg = b.uint("seg", 24, 8)?;
        let cut = b.f64("thread", (l * 0.6).max((r * 5.).min(l * 0.9)))?.clamp(0., l * 0.97);
        let lathe = |prof: Vec<[f64; 2]>, seg: u32| Shape::Lathe { prof, seg, rim: Vec::new(), inside: false };
        let how = one_of(&b, "head", "hex", &["hex", "square", "round", "socket", "eye"])?;
        let mut of = Vec::new();
        let hr = r * 1.8;
        let hh = r * 1.3;
        match how.as_str() {
            "round" => of.push(lathe(vec![[0., -hh], [hr * 0.5, -hh * 0.94], [hr * 0.86, -hh * 0.62], [hr, -hh * 0.16], [hr, 0.], [0., 0.]], seg)),
            "socket" => of.push(lathe(vec![[0., -hh * 0.45], [r * 0.8, -hh * 0.45], [r * 0.8, -hh * 1.5], [hr * 0.88, -hh * 1.5], [hr * 0.93, -hh * 1.42], [hr * 0.93, 0.], [0., 0.]], seg)),
            "eye" => of.push(Shape::Solid(Box::new(crate::recipe::Solid::Moved { of: Shape::Tube { pts: (0..24).map(|i| { let a = TAU * i as f64 / 24.; [r * 2.4 * a.cos(), 0., r * 2.4 * a.sin()] }).collect(), radii: vec![r * 0.8; 24], seg: 12, cap: false, closed: true }, xf: Xf::translate([0., 0., -r * 2.6]) }))),
            _ => {
                // Six or four sides with the corners turned off on the outer face.
                let n = if how == "square" { 4 } else { 6 };
                let k = hr / (std::f64::consts::PI / n as f64).cos();
                let body = lathe(vec![[0., -hh], [k, -hh], [k, 0.], [0., 0.]], n);
                let round = lathe(vec![[0., -hh * 1.01], [hr * 0.96, -hh * 1.01], [hr * 1.3, -hh * 0.62], [hr * 1.3, hh * 0.1], [0., hh * 0.1]], seg.max(24));
                of.push(Shape::Solid(Box::new(crate::recipe::Solid::Mix { of: body, how: "keep".into(), with: vec![round] })));
            }
        }
        let foot = l - cut;
        let deep = r * 0.17;
        of.push(lathe(vec![[0., -hh * 0.3], [r, -hh * 0.3], [r, (foot - deep).max(0.)], [(r - deep) * 0.97, foot.max(deep)], [(r - deep) * 0.97, (foot + r * 0.1).min(l)], [0., (foot + r * 0.1).min(l)]], seg));
        let mut at = vec![(0, Xf::IDENTITY), (1, Xf::IDENTITY)];
        if cut > 0. {
            of.push(made(Op::Thread(curve::Thread { r, h: cut, pitch: above(&b, "pitch", r * 0.3)?, deep, seg, inside: false })));
            at.push((2, Xf::translate([0., 0., foot])));
        }
        placed(made(Op::Copies { of, at }), &b, heap)
    }

    /// A nut for a bolt of `r`, up z from 0, with a thread inside.
    fn nut<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, heap: Heap<'v>) -> anyhow::Result<SolidValue> {
        let b = bind("solid.nut", &["r", "h", "sides", "pitch", "seg", "at", "rot", "m"], 1, &args.items, &kwargs)?;
        let r = above(&b, "r", 0.005)?;
        let (h, n, seg) = (above(&b, "h", r * 1.6)?, b.uint("sides", 6, 3)?.min(12), b.uint("seg", 24, 8)?);
        let lathe = |prof: Vec<[f64; 2]>, seg: u32| Shape::Lathe { prof, seg, rim: Vec::new(), inside: false };
        let hr = r * 1.8;
        let k = hr / (std::f64::consts::PI / n as f64).cos();
        let body = lathe(vec![[0., 0.], [k, 0.], [k, h], [0., h]], n);
        let round = lathe(vec![[0., -h * 0.01], [hr * 0.97, -h * 0.01], [hr * 1.3, h * 0.2], [hr * 1.3, h * 0.8], [hr * 0.97, h * 1.01], [0., h * 1.01]], seg.max(24));
        let bore = Shape::Solid(Box::new(crate::recipe::Solid::Moved { of: made(Op::Thread(curve::Thread { r: r * 1.02, h: h * 1.5, pitch: above(&b, "pitch", r * 0.3)?, deep: r * 0.17, seg, inside: false })), xf: Xf::translate([0., 0., -h * 0.25]) }));
        let kept = Shape::Solid(Box::new(crate::recipe::Solid::Mix { of: body, how: "keep".into(), with: vec![round] }));
        placed(Shape::Solid(Box::new(crate::recipe::Solid::Mix { of: kept, how: "cut".into(), with: vec![bore] })), &b, heap)
    }

    /// One rivet or stud head standing on z = 0: dome, flat, cone, pyramid, nail, hex or screw.
    fn rivet<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, heap: Heap<'v>) -> anyhow::Result<SolidValue> {
        let b = bind("solid.rivet", &["r", "how", "at", "rot", "m"], 1, &args.items, &kwargs)?;
        placed(rivet(above(&b, "r", 0.005)?, &one_of(&b, "how", "dome", &RIVETS)?), &b, heap)
    }

    /// A gear that runs with any other of the same `module` (metres of width across a tooth; its radius is teeth * module / 2), `t` thick up z.
    fn gear<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, heap: Heap<'v>) -> anyhow::Result<SolidValue> {
        let b = bind("solid.gear", &["teeth", "module", "t", "hole", "spokes", "helix", "ring", "bev", "at", "rot", "m"], 2, &args.items, &kwargs)?;
        let (n, m) = (b.uint("teeth", 20, 6)?.min(400), above(&b, "module", 0.005)?);
        let r = n as f64 * m / 2.;
        let t = above(&b, "t", r * 0.3)?;
        let round = |r: f64, seg: usize| -> Vec<[f64; 2]> { (0..seg).map(|i| { let a = TAU * i as f64 / seg as f64; [r * a.cos(), r * a.sin()] }).collect() };
        let bev = b.f64("bev", m * 0.08)?.max(0.);
        if b.bool("ring", false)? {
            return placed(Shape::Sheet { outer: round(r + m * 4., 96), holes: vec![form::gear(n, m, true)], t, bev, seg: 1 }, &b, heap);
        }
        let hole = b.f64("hole", r * 0.2)?.max(0.);
        if hole >= r - m * 2. { anyhow::bail!("solid.gear() `hole` of {hole} leaves nothing of a gear {r:.4} m in radius") }
        let mut holes = if hole > 0. { vec![round(hole, 32)] } else { Vec::new() };
        let spokes = b.uint("spokes", 0, 0)?.min(16);
        if spokes > 1 {
            // Windows between a hub and a rim.
            let (a, z) = (hole.max(r * 0.12) * 1.7, r - m * 3.2);
            if z > a * 1.15 { for s in 0..spokes { let (mid, half) = (TAU * (s as f64 + 0.5) / spokes as f64, TAU / spokes as f64 / 2.); let w = r * 0.075; let arc = |q: f64, back: bool| (0..=8).map(move |i| { let u = if back { 1. - i as f64 / 4. } else { i as f64 / 4. - 1. }; let x = mid + u * (half - (w / q).min(half * 0.8)); [q * x.cos(), q * x.sin()] }); holes.push(arc(z, false).chain(arc(a, true)).collect()) } }
        }
        let g = Shape::Sheet { outer: form::gear(n, m, false), holes, t, bev, seg: 1 };
        let helix = b.f64("helix", 0.)?;
        let g = if helix == 0. { g } else {
            // The teeth slant by so many degrees at the rim.
            let turn = (t * helix.clamp(-60., 60.).to_radians().tan() / r).to_degrees();
            Shape::Solid(Box::new(crate::recipe::Solid::Warp { of: g, how: "twist".into(), amount: turn, axis: 2, from: None, to: None }))
        };
        placed(g, &b, heap)
    }

    /// A plate full of holes, "hex", "square", "round", "diamond" or "slots", `cell` from one to the next with `wall` between.
    fn grille<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, heap: Heap<'v>) -> anyhow::Result<SolidValue> {
        let b = bind("solid.grille", &["w", "h", "cell", "wall", "t", "how", "rim", "bev", "at", "rot", "m"], 3, &args.items, &kwargs)?;
        let (w, h, cell) = (above(&b, "w", 1.)?, above(&b, "h", 1.)?, above(&b, "cell", 0.05)?);
        let wall = above(&b, "wall", cell * 0.18)?;
        if wall >= cell * 0.95 { anyhow::bail!("solid.grille() `wall` should be less than `cell`") }
        if w * h / (cell * cell) > 40_000. { anyhow::bail!("solid.grille() would have over 40,000 holes; make `cell` larger, or paint them") }
        let t = above(&b, "t", wall)?;
        let holes = form::holes(&one_of(&b, "how", "hex", &["hex", "square", "round", "diamond", "slots"])?, w, h, cell, wall, b.f64("rim", wall * 1.5)?.max(wall * 0.2));
        if holes.is_empty() { anyhow::bail!("solid.grille() has no room for a hole of {cell} m within its rim") }
        placed(made(Op::Flat(Shape::Sheet { outer: vec![[-w / 2., -h / 2.], [w / 2., -h / 2.], [w / 2., h / 2.], [-w / 2., h / 2.]], holes, t, bev: b.f64("bev", 0.)?.max(0.), seg: 1 })), &b, heap)
    }

    /// Letters `size` high (a capital) and `t` thick, standing up z off the xy plane: font "serif", "sans" or "runes". To carve them, cut them. `tube`= metres: neon, a glass tube so thick along their outlines, `t` off the board. Words stand on y = 0 (`mid=True`: about it); one letter alone, as on a key, has its middle there.
    fn text<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, heap: Heap<'v>) -> anyhow::Result<SolidValue> {
        let b = bind("solid.text", &["text", "size", "t", "font", "align", "spacing", "wide", "mid", "bev", "tube", "at", "rot", "m"], 2, &args.items, &kwargs)?;
        let size = above(&b, "size", 0.1)?;
        let align = match one_of(&b, "align", "centre", &["left", "centre", "center", "right"])?.as_str() { "left" => 0., "right" => 1., _ => 0.5 };
        let r = text::text(&b.string("text", "")?, size, &one_of(&b, "font", "serif", &text::FONTS)?, above(&b, "spacing", 1.)?, align, above(&b, "wide", 0.11)?).map_err(|e| anyhow::anyhow!("solid.text(): {e}"))?;
        // One letter or figure alone is the mark of a key or a dial, and is put at the middle of it; words stand on their line.
        let r = if b.bool("mid", b.string("text", "")?.trim().chars().count() == 1)? { text::middle(r, size) } else { r };
        if b.get("tube").is_some() {
            let tube = above(&b, "tube", 0.01)?;
            if tube > size * 0.08 { anyhow::bail!("solid.text() `tube` is how thick the glass is, its radius: letters {size} m high take up to {:.3}", size * 0.08) }
            if r.is_empty() { anyhow::bail!("solid.text() has no letters to bend a tube along") }
            return placed(text::tubes(r, tube, above(&b, "t", tube * 2.5)?), &b, heap);
        }
        placed(text::slab(r, above(&b, "t", size * 0.12)?, b.f64("bev", 0.)?.max(0.)), &b, heap)
    }

    /// An SVG path (its `d`) as a slab `t` thick, `size` along its longer side; holes stay holes.
    fn svg<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, heap: Heap<'v>) -> anyhow::Result<SolidValue> {
        let b = bind("solid.svg", &["d", "size", "t", "bev", "at", "rot", "m"], 2, &args.items, &kwargs)?;
        let size = above(&b, "size", 1.)?;
        let r = text::regions(text::svg(&b.string("d", "")?, Some(size)).map_err(|e| anyhow::anyhow!("solid.svg(): {e}"))?);
        if r.is_empty() { anyhow::bail!("solid.svg(): the path encloses nothing") }
        placed(text::slab(r, above(&b, "t", size * 0.05)?, b.f64("bev", 0.)?.max(0.)), &b, heap)
    }

    /// Several solids strewn over one's surface: solid.scatter([a, b], on = ground, n = 200).
    fn scatter<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, heap: Heap<'v>) -> anyhow::Result<SolidValue> {
        const N: &[&str] = &["of", "on", "n", "density", "gap", "by", "seed", "align", "turn", "lean", "scale", "sink", "slope", "overlap"];
        let b = bind("solid.scatter", N, 2, &args.items, &kwargs)?;
        scattered(some(b.get("of").expect("required"), heap, &b.what("of"))?, &b, heap)
    }

    /// Solids melted into one skin over about `r`: solid.blend([a, b, c], r = .05).
    fn blend<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, heap: Heap<'v>) -> anyhow::Result<SolidValue> {
        let b = bind("solid.blend", &["of", "r", "fine", "tris"], 1, &args.items, &kwargs)?;
        Ok(op(Op::Fuse(form::Fuse { of: some(b.get("of").expect("required"), heap, &b.what("of"))?, r: above(&b, "r", 0.05)?, grow: 0., cell: maybe(&b, "fine")?, tris: maybe(&b, "tris")?.map(|t| t as u32) })))
    }
}

fn thread(b: &Bound, r: f64, h: f64) -> anyhow::Result<Shape> {
    let pitch = above(b, "pitch", r * 0.3)?;
    if h / pitch > 2000. { anyhow::bail!("{} of {pitch} makes {:.0} turns; that is a job for a picture", b.what("pitch"), h / pitch) }
    let deep = above(b, "deep", pitch * 0.55)?;
    if deep >= r * 0.9 { anyhow::bail!("{} should be less than its radius", b.what("deep")) }
    Ok(made(Op::Thread(curve::Thread { r, h, pitch, deep, seg: b.uint("seg", 24, 8)?, inside: false })))
}

fn told(p: Vec<D3>) -> Line { p.into_iter().map(|p| (p[0], p[1], p[2])).collect() }

fn at<'v>(b: &Bound<'v>, p: Vec<D3>, heap: Heap<'v>) -> anyhow::Result<Line> {
    let m = b.place(heap)?.0;
    Ok(p.into_iter().map(|p| { let q: D3 = std::array::from_fn(|r| m[r][0] * p[0] + m[r][1] * p[1] + m[r][2] * p[2] + m[r][3]); (q[0], q[1], q[2]) }).collect())
}

/// `path.*`: lines for tube, sweep, rope, chain, along and follow.
#[starlark_module]
pub fn paths(builder: &mut GlobalsBuilder) {
    /// A smooth line through points.
    fn spline<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, heap: Heap<'v>) -> anyhow::Result<Line> {
        let b = bind("path.spline", &["pts", "n", "closed", "fair"], 1, &args.items, &kwargs)?;
        let (p, closed) = (path_arg(&b, "pts", heap)?, b.bool("closed", false)?);
        let n = b.uint("n", (p.len() as u32 * 8).clamp(16, 4096), 1)? as usize;
        let line = if b.bool("fair", false)? { curve::fair } else { curve::spline };
        Ok(told(curve::even(&line(&p, closed, (n * 4 / p.len()).clamp(8, 64)), n, closed)))
    }

    /// A part of a circle in xy from `a0` to `a1` degrees.
    fn arc<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, heap: Heap<'v>) -> anyhow::Result<Line> {
        let b = bind("path.arc", &["r", "a0", "a1", "n", "at", "rot"], 3, &args.items, &kwargs)?;
        let (r, a0, a1) = (above(&b, "r", 1.)?, b.f64("a0", 0.)?, b.f64("a1", 90.)?);
        let n = b.uint("n", ((a1 - a0).abs() / 7.5).ceil().clamp(2., 4096.) as u32, 1)?;
        at(&b, (0..=n).map(|i| { let a = (a0 + (a1 - a0) * i as f64 / n as f64).to_radians(); [r * a.cos(), r * a.sin(), 0.] }).collect(), heap)
    }

    /// A circle in xy, for what is closed = True: its last point is not its first.
    fn circle<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, heap: Heap<'v>) -> anyhow::Result<Line> {
        let b = bind("path.circle", &["r", "n", "at", "rot"], 1, &args.items, &kwargs)?;
        let (r, n) = (b.get("r").map_or(Ok([1.; 2]), |v| pair(v, heap, &b.what("r")))?, b.uint("n", 48, 3)?);
        at(&b, (0..n).map(|i| { let a = TAU * i as f64 / n as f64; [r[0] * a.cos(), r[1] * a.sin(), 0.] }).collect(), heap)
    }

    /// Round and up: `turns` of radius `r` (to `r2`) over a height `h`.
    fn helix<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, heap: Heap<'v>) -> anyhow::Result<Line> {
        let b = bind("path.helix", &["r", "h", "turns", "r2", "n", "at", "rot"], 3, &args.items, &kwargs)?;
        let r = b.f64("r", 1.)?;
        at(&b, curve::helix(r, b.f64("r2", r)?, b.f64("turns", 1.)?.clamp(-2000., 2000.), b.f64("h", 1.)?, b.uint("n", 24, 4)? as usize), heap)
    }

    /// How a rope or a chain hangs from `a` to `b`, `slack` longer than the straight way (.1 is a tenth).
    fn hang<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, heap: Heap<'v>) -> anyhow::Result<Line> {
        let b = bind("path.hang", &["a", "b", "slack", "n"], 2, &args.items, &kwargs)?;
        let (p, q, slack) = (b.v3("a", [0.; 3], heap)?, b.v3("b", [0.; 3], heap)?, b.f64("slack", 0.1)?);
        if curve::long(curve::minus(p, q)) < 1e-9 { anyhow::bail!("path.hang() needs two ends that differ") }
        if !(0. ..=20.).contains(&slack) { anyhow::bail!("path.hang() `slack` is a share of the straight way, 0 to 20, not {slack}") }
        Ok(told(curve::hang(p, q, slack, b.uint("n", 64, 2)? as usize)))
    }

    /// The same line in even steps, `n` of them or `every` so far.
    fn even<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, heap: Heap<'v>) -> anyhow::Result<Line> {
        let b = bind("path.even", &["pts", "n", "every", "closed"], 1, &args.items, &kwargs)?;
        let (p, closed) = (path_arg(&b, "pts", heap)?, b.bool("closed", false)?);
        let n = match maybe(&b, "every")? { Some(e) => (curve::length(&p, closed) / e).round().clamp(1., 100_000.) as usize, None => b.uint("n", 32, 1)? as usize };
        Ok(told(curve::even(&p, n, closed)))
    }

    /// Corners turned round with radius `r`.
    fn round<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, heap: Heap<'v>) -> anyhow::Result<Line> {
        let b = bind("path.round", &["pts", "r"], 2, &args.items, &kwargs)?;
        Ok(told(curve::clean(&bend_path(&path_arg(&b, "pts", heap)?, above(&b, "r", 0.1)?))))
    }

    /// How long it is.
    fn length<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>, heap: Heap<'v>) -> anyhow::Result<f64> {
        let b = bind("path.length", &["pts", "closed"], 1, &args.items, &kwargs)?;
        Ok(curve::length(&path_arg(&b, "pts", heap)?, b.bool("closed", false)?))
    }

    /// An SVG path's outlines, each a list of (x, y): for solid.sheet and as a section.
    fn svg<'v>(#[starlark(args)] args: Args<'v>, #[starlark(kwargs)] kwargs: Kw<'v>) -> anyhow::Result<Vec<Vec<(f64, f64)>>> {
        let b = bind("path.svg", &["d", "size"], 1, &args.items, &kwargs)?;
        let l = text::svg(&b.string("d", "")?, maybe(&b, "size")?).map_err(|e| anyhow::anyhow!("path.svg(): {e}"))?;
        Ok(l.into_iter().map(|l| l.into_iter().map(|p| (p[0], p[1])).collect()).collect())
    }
}
