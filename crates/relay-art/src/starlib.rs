//! The Starlark side of a recipe: `Asset` with kit.py's shape calls, `rr`, `rect`, `arc`, `flat`,
//! `put`, `xf`, `Rng`, and the `math` and `vec` namespaces. Calls record parts; nothing is built
//! here. Options are matched by hand so an unknown one is an error that names the nearest valid
//! one, and every part keeps the line and column of the call that made it.

use crate::recipe::*;
use allocative::Allocative;
use relay_mesh::math::Xf;
use starlark::any::ProvidesStaticType;
use starlark::environment::{GlobalsBuilder, Methods, MethodsBuilder, MethodsStatic};
use starlark::eval::Evaluator;
use starlark::starlark_module;
use starlark::starlark_simple_value;
use starlark::values::float::StarlarkFloat;
use starlark::values::none::NoneType;
use starlark::values::tuple::UnpackTuple;
use starlark::values::{Heap, NoSerialize, StarlarkPagablePanic, StarlarkValue, Value, ValueLike};
use starlark_derive::starlark_value;
use starlark_map::small_map::SmallMap;
use std::cell::RefCell;
use std::sync::atomic::{AtomicU64, Ordering};

/// What a running recipe has said so far. Reached from native calls through `eval.extra`.
#[derive(Debug, Default, ProvidesStaticType)]
pub struct Store {
    pub file: String,
    pub recipe: RefCell<Recipe>,
    /// What `material()` said, until the whole recipe is read.
    pub stuffs: RefCell<Vec<crate::tex::stuff::Stuff>>,
    /// The last statements that ran, from where to where in the text.
    pub ran: RefCell<std::collections::VecDeque<(usize, usize)>>,
}

pub(crate) fn store<'a>(eval: &'a Evaluator) -> anyhow::Result<&'a Store> {
    eval.extra.and_then(|e| e.downcast_ref::<Store>()).ok_or_else(|| anyhow::anyhow!("no recipe store"))
}

/// The line and column of the recipe call being made.
pub(crate) fn here(eval: &Evaluator, file: &str) -> Span {
    match eval.call_stack_top_location() {
        Some(loc) => {
            let r = loc.resolve_span();
            Span { file: file.to_string(), line: r.begin.line as u32 + 1, col: r.begin.column as u32 + 1 }
        }
        None => Span { file: file.to_string(), line: 0, col: 0 },
    }
}

// ------------------------------------------------------------------ values

/// What `Asset(name)` gives a recipe.
#[derive(Debug, ProvidesStaticType, NoSerialize, Allocative, StarlarkPagablePanic)]
pub struct AssetHandle {
    index: usize,
    pub(crate) name: String,
}
starlark_simple_value!(AssetHandle);

impl std::fmt::Display for AssetHandle {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        write!(f, "Asset({:?})", self.name)
    }
}

#[starlark_value(type = "Asset")]
impl<'v> StarlarkValue<'v> for AssetHandle {
    fn get_methods() -> Option<&'static Methods> {
        static RES: MethodsStatic = MethodsStatic::new("asset_methods", asset_methods);
        Some(RES.methods())
    }

    fn get_attr(&self, attribute: &str, heap: Heap<'v>) -> Option<Value<'v>> {
        (attribute == "name").then(|| heap.alloc(self.name.as_str()))
    }

    // So that one can be a key: `{oak: 3, pine: 1}`.
    fn write_hash(&self, hasher: &mut starlark::collections::StarlarkHasher) -> starlark::Result<()> {
        std::hash::Hash::hash(&self.name, hasher);
        Ok(())
    }

    fn equals(&self, other: Value<'v>) -> starlark::Result<bool> {
        Ok(other.downcast_ref::<AssetHandle>().is_some_and(|o| o.name == self.name))
    }
}

/// A transform, from `xf(at, rot)`.
#[derive(Debug, ProvidesStaticType, NoSerialize, Allocative, StarlarkPagablePanic)]
pub struct XfValue {
    #[allocative(skip)]
    xf: Xf,
}
starlark_simple_value!(XfValue);

impl std::fmt::Display for XfValue {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        write!(f, "xf({:?})", self.xf.0)
    }
}

#[starlark_value(type = "xf")]
impl<'v> StarlarkValue<'v> for XfValue {
    fn get_methods() -> Option<&'static Methods> {
        static RES: MethodsStatic = MethodsStatic::new("xf_methods", xf_methods);
        Some(RES.methods())
    }
}

/// A seeded random sequence: the same seed gives the same numbers, on any machine.
#[derive(Debug, ProvidesStaticType, NoSerialize, Allocative, StarlarkPagablePanic)]
pub struct RngValue {
    state: AtomicU64,
}
starlark_simple_value!(RngValue);

impl std::fmt::Display for RngValue {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        write!(f, "Rng")
    }
}

#[starlark_value(type = "Rng")]
impl<'v> StarlarkValue<'v> for RngValue {
    fn get_methods() -> Option<&'static Methods> {
        static RES: MethodsStatic = MethodsStatic::new("rng_methods", rng_methods);
        Some(RES.methods())
    }
}

impl RngValue {
    fn next(&self) -> f64 {
        // splitmix64
        let mut z = self.state.fetch_add(0x9E37_79B9_7F4A_7C15, Ordering::Relaxed).wrapping_add(0x9E37_79B9_7F4A_7C15);
        z = (z ^ (z >> 30)).wrapping_mul(0xBF58_476D_1CE4_E5B9);
        z = (z ^ (z >> 27)).wrapping_mul(0x94D0_49BB_1331_11EB);
        z ^= z >> 31;
        (z >> 11) as f64 / (1u64 << 53) as f64
    }
}

/// FNV-1a over a seed's text: stable across runs and builds, unlike std's hasher.
pub fn seed_of(text: &str) -> u64 {
    text.bytes().fold(0xcbf2_9ce4_8422_2325u64, |h, b| (h ^ b as u64).wrapping_mul(0x0100_0000_01b3))
}

// ------------------------------------------------------------------ argument matching

pub(crate) struct Bound<'v> {
    pub fname: &'static str,
    names: &'static [&'static str],
    vals: Vec<Option<Value<'v>>>,
    /// Which of them were looked at, a bit each.
    read: std::cell::Cell<u128>,
}

impl Drop for Bound<'_> {
    fn drop(&mut self) {
        let given = self.vals.iter().enumerate().filter(|(i, v)| v.is_some_and(|v| !v.is_none()) && self.read.get() >> i & 1 == 0);
        given.for_each(|(i, _)| crate::unread::note(self.fname, self.names[i]));
    }
}

impl Bound<'_> {
    /// What was given for one name is another's.
    pub fn moved(&mut self, from: &str, to: &str) {
        let at = |n: &str| self.names.iter().position(|x| *x == n);
        if let (Some(a), Some(b)) = (at(from), at(to)) { self.vals.swap(a, b) }
    }
}

fn distance(a: &str, b: &str) -> usize {
    let (a, b): (Vec<char>, Vec<char>) = (a.chars().collect(), b.chars().collect());
    let mut before = vec![0; b.len() + 1];
    let mut row: Vec<usize> = (0..=b.len()).collect();
    for i in 0..a.len() {
        let mut next = vec![i + 1; b.len() + 1];
        for j in 0..b.len() {
            next[j + 1] = (row[j] + usize::from(a[i] != b[j])).min(next[j] + 1).min(row[j + 1] + 1);
            // Two letters the wrong way round are one slip.
            if i > 0 && j > 0 && a[i] == b[j - 1] && a[i - 1] == b[j] { next[j + 1] = next[j + 1].min(before[j - 1] + 1) }
        }
        (before, row) = (row, next);
    }
    row[b.len()]
}

/// What others call an option, where the nearest letters would name another: `t` is not `at`.
const SAME: &[(&str, &str)] = &[
    ("t", "time"), ("frame", "time"), ("seconds", "time"), ("pos", "at"), ("position", "at"), ("rotation", "rot"), ("angle", "turn"), ("bg", "background"), ("fov", "lens"), ("zoom", "near"),
    ("anim", "clip"), ("animation", "clip"), ("thickness", "thick"), ("diameter", "r"), ("radius", "r"), ("segments", "seg"), ("material", "mat"), ("name", "kind"), ("length", "long"), ("resolution", "size"),
];

/// The valid name nearest `name`, if any is close: a slip in a short word, two or more in a long one,
/// or the one word begun or gone on from (`metallic` for `metal`). `ease` is not nearly `face`.
pub fn nearest<'a>(name: &str, names: &[&'a str]) -> Option<&'a str> {
    if let Some(n) = SAME.iter().filter(|s| s.0 == name).find_map(|s| names.iter().find(|n| **n == s.1)) { return Some(n) }
    let (low, all) = (name.to_lowercase(), names.iter().map(|n| (n.to_lowercase(), *n)));
    all.filter_map(|(l, n)| {
        let short = l.chars().count().min(low.chars().count());
        let begun = short >= 3 && (low.starts_with(&l) || l.starts_with(&low));
        let d = distance(&low, &l);
        (d <= ((short + 1) / 3).max(1) || begun).then_some((if begun { d.min(2) } else { d }, distance(name, n), n))
    }).min().map(|(_, _, n)| n)
}

/// Matches positional arguments to `names` in order and keywords by name; `required` first
/// names must be given.
pub(crate) fn bind<'v>(fname: &'static str, names: &'static [&'static str], required: usize, args: &[Value<'v>], kwargs: &SmallMap<String, Value<'v>>) -> anyhow::Result<Bound<'v>> {
    let mut vals: Vec<Option<Value<'v>>> = vec![None; names.len()];
    if args.len() > names.len() {
        anyhow::bail!("{fname}() takes at most {} arguments, got {}", names.len(), args.len());
    }
    for (i, a) in args.iter().enumerate() {
        vals[i] = Some(*a);
    }
    for (k, v) in kwargs.iter() {
        match names.iter().position(|n| n == k) {
            Some(i) if vals[i].is_some() => anyhow::bail!("{fname}() got `{k}` twice"),
            Some(i) => vals[i] = Some(*v),
            None => match nearest(k, names) {
                Some(n) => anyhow::bail!("{fname}() has no option `{k}`; it takes {}; did you mean `{n}`?", names.join(", ")),
                None => anyhow::bail!("{fname}() has no option `{k}`; it takes {}", names.join(", ")),
            },
        }
    }
    for (i, n) in names.iter().enumerate().take(required) {
        if vals[i].is_none() || vals[i].is_some_and(|v| v.is_none()) {
            anyhow::bail!("{fname}() needs `{n}`");
        }
    }
    // What a call cannot be without is no option of it: some look at it before it is bound.
    Ok(Bound { fname, names, vals, read: std::cell::Cell::new((1 << required) - 1) })
}

pub fn num(v: Value, what: &str) -> anyhow::Result<f64> {
    if let Some(i) = v.unpack_i32() {
        return Ok(i as f64);
    }
    if let Some(f) = v.downcast_ref::<StarlarkFloat>() {
        if f.0.is_nan() { anyhow::bail!("{what} is not a number (nan)") }
        return Ok(f.0);
    }
    if let Some(b) = v.unpack_bool() {
        return Ok(if b { 1. } else { 0. });
    }
    anyhow::bail!("{what} should be a number, not {} `{}`", v.get_type(), v)
}

pub(crate) fn list<'v>(v: Value<'v>, heap: Heap<'v>, what: &str) -> anyhow::Result<Vec<Value<'v>>> {
    // What is second in a call is often taken for the material.
    let mat = v.unpack_str().filter(|_| what.contains("`at`")).map_or(String::new(), |s| format!("; a material is said by name, mat={s:?}"));
    let it = v.iterate(heap).map_err(|_| anyhow::anyhow!("{what} should be a list or tuple, not {} `{}`{mat}", v.get_type(), v))?;
    Ok(it.collect())
}

pub(crate) fn vecn<'v, const N: usize>(v: Value<'v>, heap: Heap<'v>, what: &str) -> anyhow::Result<[f64; N]> {
    let mut items = list(v, heap, what)?;
    // A line that lies flat, as path.spline() gives one from flat points, is an outline too.
    if N == 2 && items.len() == 3 && num(items[2], what).is_ok_and(|z| z == 0.) { items.pop(); }
    if items.len() != N {
        anyhow::bail!("{what} should have {N} numbers, has {}: `{}`", items.len(), v);
    }
    let mut out = [0.; N];
    for (o, i) in out.iter_mut().zip(items) {
        *o = num(i, what)?;
    }
    Ok(out)
}

pub(crate) fn points2<'v>(v: Value<'v>, heap: Heap<'v>, what: &str) -> anyhow::Result<Vec<[f64; 2]>> {
    list(v, heap, what)?.into_iter().map(|p| vecn::<2>(p, heap, what)).collect()
}

pub(crate) fn points3<'v>(v: Value<'v>, heap: Heap<'v>, what: &str) -> anyhow::Result<Vec<[f64; 3]>> {
    list(v, heap, what)?.into_iter().map(|p| vecn::<3>(p, heap, what)).collect()
}

impl<'v> Bound<'v> {
    /// Whether the call has such an option at all.
    pub(crate) fn knows(&self, name: &str) -> bool {
        self.names.contains(&name)
    }

    pub(crate) fn get(&self, name: &str) -> Option<Value<'v>> {
        let i = self.names.iter().position(|n| *n == name).expect("known option");
        self.read.set(self.read.get() | 1 << i);
        self.vals[i].filter(|v| !v.is_none())
    }

    pub(crate) fn takes(&self, name: &str) -> bool { self.names.contains(&name) }

    pub(crate) fn what(&self, name: &str) -> String {
        format!("{}() `{}`", self.fname, name)
    }

    pub(crate) fn f64(&self, name: &str, default: f64) -> anyhow::Result<f64> {
        self.get(name).map_or(Ok(default), |v| num(v, &self.what(name)))
    }

    pub(crate) fn v3(&self, name: &str, default: [f64; 3], heap: Heap<'v>) -> anyhow::Result<[f64; 3]> {
        self.get(name).map_or(Ok(default), |v| vecn::<3>(v, heap, &self.what(name)))
    }

    pub(crate) fn string(&self, name: &str, default: &str) -> anyhow::Result<String> {
        match self.get(name) {
            None => Ok(default.to_string()),
            Some(v) => v.unpack_str().map(str::to_string).ok_or_else(|| anyhow::anyhow!("{} should be text, not `{}`", self.what(name), v)),
        }
    }

    pub(crate) fn bool(&self, name: &str, default: bool) -> anyhow::Result<bool> {
        match self.get(name) {
            None => Ok(default),
            Some(v) => v.unpack_bool().ok_or_else(|| anyhow::anyhow!("{} should be True or False, not `{}`", self.what(name), v)),
        }
    }

    pub(crate) fn uint(&self, name: &str, default: u32, min: u32) -> anyhow::Result<u32> {
        let n = self.f64(name, default as f64)?;
        if n.fract() != 0. || n < min as f64 || n > 4096. {
            anyhow::bail!("{} should be a whole number from {min} to 4096, not {n}", self.what(name));
        }
        Ok(n as u32)
    }

    pub(crate) fn ints(&self, name: &str, heap: Heap<'v>) -> anyhow::Result<Vec<u32>> {
        match self.get(name) {
            None => Ok(Vec::new()),
            Some(v) => list(v, heap, &self.what(name))?.into_iter().map(|i| num(i, &self.what(name)).map(|n| n.max(0.) as u32)).collect(),
        }
    }

    /// `at` and `rot` (or a given `m`) as one transform.
    pub(crate) fn place(&self, heap: Heap<'v>) -> anyhow::Result<Xf> {
        if self.names.contains(&"m") {
            if let Some(m) = self.get("m") {
                return m.downcast_ref::<XfValue>().map(|x| x.xf).ok_or_else(|| anyhow::anyhow!("{} should be made by xf(at, rot)", self.what("m")));
            }
        }
        Ok(Xf::at_rot(self.v3("at", [0.; 3], heap)?, self.v3("rot", [0.; 3], heap)?))
    }
}

fn grain_axis(g: &str) -> anyhow::Result<u8> {
    match g {
        "x" => Ok(0),
        "y" => Ok(1),
        "z" => Ok(2),
        _ => anyhow::bail!("grain should be \"x\", \"y\" or \"z\", not {g:?}"),
    }
}

/// Records a part, with kit.py's `add()` options read from `b`.
pub(crate) fn add_part(this: Value, b: &Bound, shape: Shape, mat: String, xf: Xf, uv_default: Uv, eval: &mut Evaluator) -> anyhow::Result<()> {
    let grain = if b.names.contains(&"grain") { b.string("grain", "x")? } else { "x".to_string() };
    let s = store(eval)?;
    let handle = this.downcast_ref::<AssetHandle>().ok_or_else(|| anyhow::anyhow!("not an Asset"))?;
    let uv = if b.names.contains(&"uv") {
        match b.string("uv", if uv_default == Uv::Box { "box" } else { "kept" })?.as_str() {
            "box" => Uv::Box,
            "kept" | "wrap" => Uv::Kept,
            other => anyhow::bail!("uv should be \"box\" or \"wrap\", not {other:?}"),
        }
    } else {
        uv_default
    };
    let inside = if b.fname == "add" && b.names.contains(&"inside") { b.get("inside").map(|_| b.string("inside", "")).transpose()? } else { None };
    let part = Part {
        shape,
        mat,
        inside,
        xf,
        grain: grain_axis(&grain)?,
        uv,
        uvscale: if b.names.contains(&"uvscale") { b.f64("uvscale", 1.)? } else { 1. },
        wear_all: if b.names.contains(&"wear_all") { b.f64("wear_all", 0.)? } else { 0. },
        offset: if b.names.contains(&"offset") { b.bool("offset", true)? } else { true },
        span: here(eval, &s.file),
    };
    let mut r = s.recipe.borrow_mut();
    let asset = &mut r.assets[handle.index];
    if asset.done.is_some() {
        anyhow::bail!("{} is already done(); start another Asset", asset.name);
    }
    asset.parts.push(part);
    Ok(())
}

/// kit.py's tube corner turning: each inner corner becomes a quadratic curve of radius `bend`.
pub fn bend_path(pts: &[[f64; 3]], bend: f64) -> Vec<[f64; 3]> {
    if bend <= 0. || pts.len() < 3 {
        return pts.to_vec();
    }
    let sub = |a: [f64; 3], b: [f64; 3]| [a[0] - b[0], a[1] - b[1], a[2] - b[2]];
    let len = |a: [f64; 3]| (a[0] * a[0] + a[1] * a[1] + a[2] * a[2]).sqrt();
    let mut q = vec![pts[0]];
    for w in pts.windows(3) {
        let (a, c, d) = (w[0], w[1], w[2]);
        let (i, o) = (sub(a, c), sub(d, c));
        let l = bend.min(len(i) * 0.49).min(len(o) * 0.49);
        let (li, lo) = (len(i).max(1e-12), len(o).max(1e-12));
        let s: [f64; 3] = std::array::from_fn(|k| c[k] + i[k] / li * l);
        let e: [f64; 3] = std::array::from_fn(|k| c[k] + o[k] / lo * l);
        let n = 8;
        for j in 0..=n {
            let t = j as f64 / n as f64;
            q.push(std::array::from_fn(|k| s[k] * (1. - t).powi(2) + c[k] * 2. * t * (1. - t) + e[k] * t * t));
        }
    }
    q.push(pts[pts.len() - 1]);
    q
}

/// The outline and holes a sheet call names.
pub(crate) fn sheet_shape<'v>(b: &Bound<'v>, heap: Heap<'v>) -> anyhow::Result<Shape> {
    let outer = points2(b.get("outer").unwrap_or(Value::new_none()), heap, "sheet() `outer`")?;
    if outer.len() < 3 {
        anyhow::bail!("sheet() `outer` needs three points or more, has {}", outer.len());
    }
    let holes = match b.get("holes") {
        None => Vec::new(),
        Some(h) => list(h, heap, "sheet() `holes`")?.into_iter().map(|l| points2(l, heap, "sheet() hole")).collect::<anyhow::Result<_>>()?,
    };
    let t = b.f64("t", 0.)?;
    if t <= 0. {
        anyhow::bail!("sheet() `t` should be above zero, is {t}");
    }
    Ok(Shape::Sheet { outer, holes, t, bev: b.f64("bev", 0.0015)?.max(0.), seg: b.uint("seg", 2, 1)? })
}

/// The outline a lathe call turns.
pub(crate) fn lathe_shape<'v>(b: &Bound<'v>, heap: Heap<'v>) -> anyhow::Result<Shape> {
    let prof = points2(b.get("prof").unwrap_or(Value::new_none()), heap, "lathe() `prof`")?;
    if prof.len() < 2 {
        anyhow::bail!("lathe() `prof` needs two points or more");
    }
    let rim = b.ints("rim", heap)?;
    let sharp = b.f64("sharp", 40.)?;
    if !(0. ..=90.).contains(&sharp) { anyhow::bail!("lathe() `sharp` is degrees, 0 to 90, not {sharp}: corners of its outline that turn by more stay corners") }
    // `rim` counts the points as they were given.
    let prof = if rim.is_empty() { crate::model::curve::eased(&prof, sharp) } else { prof };
    Ok(Shape::Lathe { prof, seg: b.uint("seg", 40, 3)?, rim, inside: b.bool("inside", false)? })
}

/// The bar a tube call runs, its corners turned and its radii read.
pub(crate) fn tube_shape<'v>(b: &Bound<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Shape> {
    let heap = eval.heap();
    let raw = points3(b.get("pts").unwrap_or(Value::new_none()), heap, "tube() `pts`")?;
    if raw.len() < 2 {
        anyhow::bail!("tube() `pts` needs two points or more");
    }
    let pts = bend_path(&raw, b.f64("bend", 0.)?);
    let rv = b.get("r").unwrap_or(Value::new_none());
    let radii = if num(rv, "r").is_ok() {
        vec![num(rv, "tube() `r`")?; pts.len()]
    } else {
        let n = pts.len();
        let mut out = Vec::with_capacity(n);
        for i in 0..n {
            let t = heap.alloc(i as f64 / (n.max(2) - 1) as f64);
            let r = eval.eval_function(rv, &[t], &[]).map_err(|e| anyhow::anyhow!("tube() `r`: {}", e.without_diagnostic()))?;
            out.push(num(r, "tube() `r(t)`")?);
        }
        out
    };
    Ok(Shape::Tube { pts, radii, seg: b.uint("seg", 12, 3)?, cap: b.bool("cap", true)?, closed: b.bool("closed", false)? })
}

/// The loops a loft call skins.
pub(crate) fn loft_shape<'v>(b: &Bound<'v>, heap: Heap<'v>) -> anyhow::Result<Shape> {
    let loops: Vec<Vec<[f64; 3]>> = list(b.get("loops").unwrap_or(Value::new_none()), heap, "loft() `loops`")?.into_iter().map(|l| points3(l, heap, "loft() loop")).collect::<anyhow::Result<_>>()?;
    if loops.len() < 2 {
        anyhow::bail!("loft() needs two loops or more");
    }
    if let Some(bad) = loops.iter().position(|l| l.len() != loops[0].len() || l.len() < 3) {
        anyhow::bail!("loft() loops should all have the same number of points, three or more: loop {bad} has {}, loop 0 has {}", loops[bad].len(), loops[0].len());
    }
    let cap = match b.get("cap") {
        None => [true, true],
        Some(c) => {
            let v = list(c, heap, "loft() `cap`")?;
            if v.len() != 2 {
                anyhow::bail!("loft() `cap` should be two booleans");
            }
            [v[0].to_bool(), v[1].to_bool()]
        }
    };
    Ok(Shape::Loft { loops, cap, wear: b.ints("wear", heap)? })
}

#[starlark_module]
fn asset_methods(builder: &mut MethodsBuilder) {
    /// A box `size` long centred at `at`, edges rounded by `bev` in `seg` steps.
    fn r#box<'v>(
        #[starlark(this)] this: Value<'v>,
        #[starlark(args)] args: UnpackTuple<Value<'v>>,
        #[starlark(kwargs)] kwargs: SmallMap<String, Value<'v>>,
        eval: &mut Evaluator<'v, '_, '_>,
    ) -> anyhow::Result<Value<'v>> {
        const N: &[&str] = &["size", "at", "mat", "bev", "seg", "rot", "grain", "uv", "wear_all", "offset", "uvscale"];
        let b = bind("box", N, 1, &args.items, &kwargs)?;
        let heap = eval.heap();
        let size = b.v3("size", [1.; 3], heap)?;
        if size.iter().any(|s| *s <= 0.) {
            anyhow::bail!("box() size should be above zero on every axis, is {size:?}");
        }
        let bev = b.f64("bev", 0.0015)?;
        let shape = Shape::Box { size, bev: bev.min(size.iter().cloned().fold(f64::MAX, f64::min) * 0.45).max(0.), seg: b.uint("seg", 2, 1)? };
        let xf = b.place(heap)?;
        add_part(this, &b, shape, b.string("mat", "BlackSteel")?, xf, Uv::Box, eval)?;
        Ok(this)
    }

    /// A box between two corners.
    fn span<'v>(
        #[starlark(this)] this: Value<'v>,
        #[starlark(args)] args: UnpackTuple<Value<'v>>,
        #[starlark(kwargs)] kwargs: SmallMap<String, Value<'v>>,
        eval: &mut Evaluator<'v, '_, '_>,
    ) -> anyhow::Result<Value<'v>> {
        const N: &[&str] = &["a", "b", "mat", "bev", "seg", "rot", "grain", "uv", "wear_all", "offset", "uvscale"];
        let b = bind("span", N, 3, &args.items, &kwargs)?;
        let heap = eval.heap();
        let (p, q) = (b.v3("a", [0.; 3], heap)?, b.v3("b", [0.; 3], heap)?);
        let size: [f64; 3] = std::array::from_fn(|k| (q[k] - p[k]).abs());
        if size.iter().any(|s| *s <= 0.) {
            anyhow::bail!("span() corners should differ on every axis: {p:?} and {q:?}");
        }
        let at: [f64; 3] = std::array::from_fn(|k| (p[k] + q[k]) / 2.);
        let bev = b.f64("bev", 0.0015)?;
        let shape = Shape::Box { size, bev: bev.min(size.iter().cloned().fold(f64::MAX, f64::min) * 0.45).max(0.), seg: b.uint("seg", 2, 1)? };
        let xf = Xf::at_rot(at, b.v3("rot", [0.; 3], heap)?);
        add_part(this, &b, shape, b.string("mat", "BlackSteel")?, xf, Uv::Box, eval)?;
        Ok(this)
    }

    /// A flat outline in XY with holes, `t` thick from z = 0 up.
    fn sheet<'v>(
        #[starlark(this)] this: Value<'v>,
        #[starlark(args)] args: UnpackTuple<Value<'v>>,
        #[starlark(kwargs)] kwargs: SmallMap<String, Value<'v>>,
        eval: &mut Evaluator<'v, '_, '_>,
    ) -> anyhow::Result<Value<'v>> {
        const N: &[&str] = &["outer", "holes", "t", "mat", "at", "rot", "bev", "seg", "back", "grain", "uv", "wear_all", "offset", "uvscale"];
        let b = bind("sheet", N, 4, &args.items, &kwargs)?;
        let heap = eval.heap();
        let shape = sheet_shape(&b, heap)?;
        let xf = b.place(heap)?;
        add_part(this, &b, shape, b.string("mat", "")?, xf, Uv::Box, eval)?;
        Ok(this)
    }

    /// An (r, z) outline turned round Z. `rim`: indices of profile points whose bands are worn.
    fn lathe<'v>(
        #[starlark(this)] this: Value<'v>,
        #[starlark(args)] args: UnpackTuple<Value<'v>>,
        #[starlark(kwargs)] kwargs: SmallMap<String, Value<'v>>,
        eval: &mut Evaluator<'v, '_, '_>,
    ) -> anyhow::Result<Value<'v>> {
        const N: &[&str] = &["prof", "mat", "at", "rot", "seg", "rim", "uv", "inside", "grain", "wear_all", "offset", "uvscale", "sharp"];
        let b = bind("lathe", N, 2, &args.items, &kwargs)?;
        let heap = eval.heap();
        let shape = lathe_shape(&b, heap)?;
        let xf = b.place(heap)?;
        add_part(this, &b, shape, b.string("mat", "")?, xf, Uv::Box, eval)?;
        Ok(this)
    }

    /// A round bar through points, corners turned with radius `bend`; `r` a number or a function of 0..1 along it.
    fn tube<'v>(
        #[starlark(this)] this: Value<'v>,
        #[starlark(args)] args: UnpackTuple<Value<'v>>,
        #[starlark(kwargs)] kwargs: SmallMap<String, Value<'v>>,
        eval: &mut Evaluator<'v, '_, '_>,
    ) -> anyhow::Result<Value<'v>> {
        const N: &[&str] = &["pts", "r", "mat", "seg", "bend", "at", "rot", "cap", "closed", "grain", "wear_all", "offset", "uvscale"];
        let b = bind("tube", N, 3, &args.items, &kwargs)?;
        let heap = eval.heap();
        let shape = tube_shape(&b, eval)?;
        let xf = b.place(heap)?;
        add_part(this, &b, shape, b.string("mat", "")?, xf, Uv::Kept, eval)?;
        Ok(this)
    }

    /// Skins between loops of equal length (lists of 3D points). `wear`: indices of worn bands.
    fn loft<'v>(
        #[starlark(this)] this: Value<'v>,
        #[starlark(args)] args: UnpackTuple<Value<'v>>,
        #[starlark(kwargs)] kwargs: SmallMap<String, Value<'v>>,
        eval: &mut Evaluator<'v, '_, '_>,
    ) -> anyhow::Result<Value<'v>> {
        const N: &[&str] = &["loops", "mat", "cap", "wear", "at", "rot", "m", "grain", "uv", "wear_all", "offset", "uvscale"];
        let b = bind("loft", N, 2, &args.items, &kwargs)?;
        let heap = eval.heap();
        let shape = loft_shape(&b, heap)?;
        let xf = b.place(heap)?;
        add_part(this, &b, shape, b.string("mat", "")?, xf, Uv::Box, eval)?;
        Ok(this)
    }

    /// A screw head: kit.py's bolt, a small lathe.
    fn bolt<'v>(
        #[starlark(this)] this: Value<'v>,
        #[starlark(args)] args: UnpackTuple<Value<'v>>,
        #[starlark(kwargs)] kwargs: SmallMap<String, Value<'v>>,
        eval: &mut Evaluator<'v, '_, '_>,
    ) -> anyhow::Result<Value<'v>> {
        const N: &[&str] = &["at", "rot", "r", "mat"];
        let b = bind("bolt", N, 1, &args.items, &kwargs)?;
        let heap = eval.heap();
        let r = b.f64("r", 0.004)?;
        let prof = vec![[0., 0.0026], [r * 0.55, 0.0025], [r * 0.9, 0.0016], [r, 0.0004], [r, 0.]];
        let shape = Shape::Lathe { prof, seg: 14, rim: Vec::new(), inside: false };
        let xf = b.place(heap)?;
        add_part(this, &b, shape, b.string("mat", "Steel")?, xf, Uv::Box, eval)?;
        Ok(this)
    }

    /// A solid worked on (`solid.box(..).cut(..)`), in its place. `inside`: what the faces a cut made are of.
    fn add<'v>(
        #[starlark(this)] this: Value<'v>,
        #[starlark(args)] args: UnpackTuple<Value<'v>>,
        #[starlark(kwargs)] kwargs: SmallMap<String, Value<'v>>,
        eval: &mut Evaluator<'v, '_, '_>,
    ) -> anyhow::Result<Value<'v>> {
        const N: &[&str] = &["shape", "mat", "at", "rot", "m", "inside", "grain", "uv", "wear_all", "offset", "uvscale"];
        if crate::star_world::added(this, &args.items, &kwargs, eval)? || crate::star_room::added(this, &args.items, &kwargs, eval)? { return Ok(this) }
        let b = bind("add", N, 2, &args.items, &kwargs)?;
        let shape = crate::star_solid::shape_of(b.get("shape").unwrap_or(Value::new_none()), "add() `shape`")?;
        let xf = b.place(eval.heap())?;
        let uv = crate::model::uv_of(&shape);
        add_part(this, &b, shape, b.string("mat", "")?, xf, uv, eval)?;
        Ok(this)
    }

    /// Something wet let go on what the asset has so far, at `at`, a place over it: it fills the hollow it falls in to the brim, runs
    /// down from there in `runs`, each about `wide` metres and up to `long`, over edges and ledges, and stands in pools (`pool`
    /// times the usual). `mat` is what it is of: tex.like("blood") is wet where it is deep and dry at its edges.
    fn spill<'v>(
        #[starlark(this)] this: Value<'v>,
        #[starlark(args)] args: UnpackTuple<Value<'v>>,
        #[starlark(kwargs)] kwargs: SmallMap<String, Value<'v>>,
        eval: &mut Evaluator<'v, '_, '_>,
    ) -> anyhow::Result<Value<'v>> {
        const N: &[&str] = &["mat", "at", "runs", "wide", "long", "pool", "seed", "grain", "uv", "wear_all", "offset", "uvscale"];
        let b = bind("spill", N, 2, &args.items, &kwargs)?;
        let at = vecn::<3>(b.get("at").ok_or_else(|| anyhow::anyhow!("spill() needs `at`: a place over what it falls on"))?, eval.heap(), "spill() `at`")?;
        let how = crate::spill::Spill { at, runs: b.uint("runs", 5, 0)?.min(60), wide: b.f64("wide", 0.025)?, long: b.f64("long", 1.)?, pool: b.f64("pool", 1.)?.clamp(0., 20.), seed: b.uint("seed", 1, 0)? };
        if !(0.002..=2.).contains(&how.wide) || !(0. ..=50.).contains(&how.long) { anyhow::bail!("spill() `wide` is how wide a run is in metres, .002 to 2, and `long` how far it gets, 0 to 50, not {} and {}", how.wide, how.long) }
        let handle = this.downcast_ref::<AssetHandle>().ok_or_else(|| anyhow::anyhow!("not an Asset"))?;
        let on = beds(store(eval)?.recipe.borrow().assets[handle.index].parts.iter());
        if on.is_empty() { anyhow::bail!("spill() lies on what the asset has already: add() that first") }
        let shape = Shape::Solid(Box::new(crate::recipe::Solid::Spill { on, how }));
        let uv = crate::model::uv_of(&shape);
        add_part(this, &b, shape, b.string("mat", "Blood")?, Xf::IDENTITY, uv, eval)?;
        Ok(this)
    }

    /// kit.py's pressed plywood: a rounded square `t` thick bent by bend(x, y) -> z, its plies showing at the edge.
    fn ply<'v>(
        #[starlark(this)] this: Value<'v>,
        #[starlark(args)] args: UnpackTuple<Value<'v>>,
        #[starlark(kwargs)] kwargs: SmallMap<String, Value<'v>>,
        eval: &mut Evaluator<'v, '_, '_>,
    ) -> anyhow::Result<Value<'v>> {
        const N: &[&str] = &["w", "d", "t", "mat", "bend", "k", "n", "at", "rot", "edge", "grain", "uv", "wear_all", "offset", "uvscale"];
        let b = bind("ply", N, 5, &args.items, &kwargs)?;
        let (w, d, t, k, n) = (b.f64("w", 1.)?, b.f64("d", 1.)?, b.f64("t", 0.01)?, b.f64("k", 0.3)?.clamp(0., 0.95), b.uint("n", 18, 2)? as usize);
        let bend = b.get("bend").unwrap_or(Value::new_none());
        let heap = eval.heap();
        let slip = 0.0012f64.min(t * 0.25);
        let mut top = Vec::with_capacity((n + 1) * (n + 1));
        for j in 0..=n {
            for i in 0..=n {
                let (u, v) = (2. * i as f64 / n as f64 - 1., 2. * j as f64 / n as f64 - 1.);
                let (x, y) = (u * (1. - k * v * v).sqrt() * w / 2., v * (1. - k * u * u).sqrt() * d / 2.);
                let z = eval.eval_function(bend, &[heap.alloc(x), heap.alloc(y)], &[]).map_err(|e| anyhow::anyhow!("ply() `bend`: {}", e.without_diagnostic()))?;
                top.push(([x, y, num(z, "ply() `bend(x, y)`")?], u.abs().max(v.abs()) > 0.999));
            }
        }
        let count = top.len() as u32;
        let side = |s: f64| top.iter().map(move |([x, y, z], rim)| [*x as f32, *y as f32, (z + s * (t / 2. - if *rim { slip } else { 0. })) as f32]);
        let at = |i: usize, j: usize| (j * (n + 1) + i) as u32;
        let mut tris = Vec::new();
        for j in 0..n {
            for i in 0..n {
                let q = [at(i, j), at(i + 1, j), at(i + 1, j + 1), at(i, j + 1)];
                tris.extend([[q[0], q[1], q[2]], [q[0], q[2], q[3]], [q[2] + count, q[1] + count, q[0] + count], [q[3] + count, q[2] + count, q[0] + count]]);
            }
        }
        let faces = Shape::Mesh { positions: side(1.).chain(side(-1.)).collect(), tris, uvs: None };
        let rim: Vec<u32> = (0..n).map(|i| at(i, 0)).chain((0..n).map(|j| at(n, j))).chain((1..=n).rev().map(|i| at(i, n))).chain((1..=n).rev().map(|j| at(0, j))).collect();
        let m = rim.len() as u32;
        let ring = |s: f64| { let all: Vec<[f32; 3]> = side(s).collect(); rim.iter().map(move |i| all[*i as usize]).collect::<Vec<_>>() };
        let edge = Shape::Mesh { positions: [ring(-1.), ring(1.)].concat(), tris: (0..m).flat_map(|i| { let j = (i + 1) % m; [[i, j, m + j], [i, m + j, m + i]] }).collect(), uvs: None };
        let xf = b.place(heap)?;
        add_part(this, &b, faces, b.string("mat", "")?, xf, Uv::Box, eval)?;
        add_part(this, &b, edge, b.string("edge", "PlyEdge")?, xf, Uv::Box, eval)?;
        Ok(this)
    }

    /// A collision box, for done(collide="boxes").
    fn hull<'v>(
        #[starlark(this)] this: Value<'v>,
        #[starlark(args)] args: UnpackTuple<Value<'v>>,
        #[starlark(kwargs)] kwargs: SmallMap<String, Value<'v>>,
        eval: &mut Evaluator<'v, '_, '_>,
    ) -> anyhow::Result<Value<'v>> {
        const N: &[&str] = &["size", "at", "rot"];
        let b = bind("hull", N, 1, &args.items, &kwargs)?;
        let heap = eval.heap();
        let hb = HullBox { size: b.v3("size", [1.; 3], heap)?, xf: b.place(heap)? };
        let s = store(eval)?;
        let h = this.downcast_ref::<AssetHandle>().ok_or_else(|| anyhow::anyhow!("not an Asset"))?;
        s.recipe.borrow_mut().assets[h.index].hulls.push(hb);
        Ok(this)
    }

    /// Drops the collision boxes added so far.
    fn clear_hulls<'v>(#[starlark(this)] this: Value<'v>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let s = store(eval)?;
        let h = this.downcast_ref::<AssetHandle>().ok_or_else(|| anyhow::anyhow!("not an Asset"))?;
        s.recipe.borrow_mut().assets[h.index].hulls.clear();
        Ok(this)
    }

    /// Where it is handled: a grip, a rail, a step, where a strap rubs. `at` is a point, or points of a line it is held along; all within `r` metres of that wears first, as its stuff does: blueing and paint to the bare metal, wood dark and smooth. `much`: 1, less for what is seldom touched.
    fn used<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: UnpackTuple<Value<'v>>, #[starlark(kwargs)] kwargs: SmallMap<String, Value<'v>>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let heap = eval.heap();
        let b = bind("used", &["at", "r", "much"], 1, &args.items, &kwargs)?;
        let v = b.get("at").expect("required");
        let line = match vecn::<3>(v, heap, "used() `at`") { Ok(p) => vec![p], Err(_) => points3(v, heap, "used() `at`, a point or points of a line,")? };
        let (r, much) = (b.f64("r", 0.04)?, b.f64("much", 1.)?);
        if !(0.001..=2.).contains(&r) { anyhow::bail!("used() `r` is from 0.001 to 2 metres, not {r}") }
        if !(0. ..=1.).contains(&much) { anyhow::bail!("used() `much` is from 0 to 1, not {much}") }
        let Some(first) = line.first() else { anyhow::bail!("used() `at` is a point, or points of a line it is held along") };
        // Near enough to one another that it is a line and no row of spots.
        let mut points = vec![*first];
        for w in line.windows(2) {
            let n = ((0..3).map(|k| (w[1][k] - w[0][k]).powi(2)).sum::<f64>().sqrt() / (r * 0.4)).ceil().max(1.);
            if points.len() as f64 + n > 2000. { anyhow::bail!("used(): a line so long with r={r} is more than 2000 spots: a larger r, or part of it") }
            points.extend((1..=n as usize).map(|i| std::array::from_fn(|k| w[0][k] + (w[1][k] - w[0][k]) * i as f64 / n)));
        }
        let h = this.downcast_ref::<AssetHandle>().ok_or_else(|| anyhow::anyhow!("not an Asset"))?;
        let mut rec = store(eval)?.recipe.borrow_mut();
        let asset = &mut rec.assets[h.index];
        if asset.done.is_some() { anyhow::bail!("{} is done(): call used() before it", asset.name) }
        asset.used.push(crate::tex::field::Field::Near { points, r } * much);
        Ok(this)
    }

    /// Paints it: what each material looks like, by code (docs/ART.md, "Textures").
    fn texture<'v>(#[starlark(this)] this: Value<'v>, #[starlark(args)] args: UnpackTuple<Value<'v>>, #[starlark(kwargs)] kwargs: SmallMap<String, Value<'v>>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<Value<'v>> {
        let t = crate::star_tex::texture_of(&args.items, &kwargs, eval)?;
        let h = this.downcast_ref::<AssetHandle>().ok_or_else(|| anyhow::anyhow!("not an Asset"))?;
        let mut r = store(eval)?.recipe.borrow_mut();
        let asset = &mut r.assets[h.index];
        if asset.done.is_some() || asset.texture.is_some() {
            anyhow::bail!("{} is already {}", asset.name, if asset.done.is_some() { "done(): call texture() before it" } else { "textured: one call names all its materials" });
        }
        asset.texture = Some(t);
        Ok(this)
    }

    /// Finishes the asset: weld, normals, AO, wear and dirt colours, collision. collide: hull, boxes or mesh.
    fn done<'v>(
        #[starlark(this)] this: Value<'v>,
        #[starlark(args)] args: UnpackTuple<Value<'v>>,
        #[starlark(kwargs)] kwargs: SmallMap<String, Value<'v>>,
        eval: &mut Evaluator<'v, '_, '_>,
    ) -> anyhow::Result<Value<'v>> {
        const N: &[&str] = &["collide", "ao", "sharp", "lods", "shatter", "tris", "hulls", "full"];
        let b = bind("done", N, 0, &args.items, &kwargs)?;
        let told = b.get("collide").is_some();
        let collide = match b.string("collide", "hull")?.as_str() {
            "hull" => Collide::Hull,
            "boxes" => Collide::Boxes,
            "mesh" => Collide::Mesh,
            "box" => Collide::Box,
            "ball" | "sphere" => Collide::Ball,
            "capsule" => Collide::Capsule,
            "convex" => Collide::Convex(b.uint("hulls", 8, 1)?.min(64) as u8),
            "none" => Collide::No,
            other => anyhow::bail!("done() `collide` should be \"hull\" (one round it all), \"convex\" (up to hulls=8 that follow it), \"box\", \"ball\", \"capsule\", \"boxes\" (your own hull() boxes), \"mesh\" or \"none\", not {other:?}"),
        };
        let heap = eval.heap();
        let auto = b.get("lods").is_some_and(|v| v.unpack_str() == Some("auto"));
        let lods = b.get("lods").filter(|_| !auto).map_or(Ok(Vec::new()), |v| list(v, heap, "done() `lods`, shares of the triangles such as [.5, .2] or \"auto\","))?;
        let shatter = match b.get("shatter") {
            None => None,
            Some(v) => Some(v.downcast_ref::<crate::star_solid::ShatterValue>().ok_or_else(|| anyhow::anyhow!("done() `shatter` should be made by shatter(n, ...)"))?.0.clone()),
        };
        let d = Done { collide, ao: b.f64("ao", 0.10)?.max(0.), sharp: b.f64("sharp", 50.)?, lods: lods.into_iter().map(|v| num(v, "done() `lods`")).collect::<anyhow::Result<_>>()?, shatter, tris: b.get("tris").map(|v| num(v, "done() `tris`").and_then(|n| if (100. ..=2e6).contains(&n) { Ok(n as u32) } else { anyhow::bail!("done() `tris` is from 100 to 2,000,000, not {n}") })).transpose()?, full: b.bool("full", false)? };
        if d.lods.iter().any(|l| *l <= 0. || *l >= 1.) {
            anyhow::bail!("done() `lods` are shares of the triangles, such as [.5, .2]");
        }
        // How many triangles there are to share out is known when it is built: 0 stands for that.
        let d = if auto { Done { lods: vec![0.], ..d } } else { d };
        let s = store(eval)?;
        let h = this.downcast_ref::<AssetHandle>().ok_or_else(|| anyhow::anyhow!("not an Asset"))?;
        let span = here(eval, &s.file);
        let mut r = s.recipe.borrow_mut();
        let asset = &mut r.assets[h.index];
        // A building nothing is said of is one that can be walked into.
        let collide = if !told && asset.parts.iter().any(|p| crate::world::open(&p.shape)) { Collide::Mesh } else { collide };
        let d = Done { collide, ..d };
        if asset.done.is_some() {
            anyhow::bail!("{} is already done()", asset.name);
        }
        if collide == Collide::Boxes && asset.hulls.is_empty() {
            r.warnings.push(Warning { at: span.clone(), message: format!("{} has collide=\"boxes\" but no hull() boxes, so it gets no collision", h.name), fix: "add a.hull(size, at) before done(), or use collide=\"hull\"".into() });
        }
        let asset = &mut r.assets[h.index];
        let d = if b.get("ao").is_none() { Done { ao: asset.parts.iter().map(|p| crate::world::shade(&p.shape)).fold(d.ao, f64::max), ..d } } else { d };
        if asset.parts.is_empty() {
            r.warnings.push(Warning { at: here(eval, &s.file), message: format!("{} has no parts", h.name), fix: "add shapes before done()".into() });
        }
        // What is sculpted shares out how fine it is.
        let parts = &mut r.assets[h.index].parts;
        let fine = parts.iter().filter(|p| crate::sculpt::fine(&p.shape).is_some()).count() as u32;
        if fine > 1 {
            parts.iter_mut().for_each(|p| crate::sculpt::shared(&mut p.shape, fine));
        }
        settled(parts, d.tris);
        if d.tris.is_some() && fine == 0 {
            let grown = !parts.is_empty() && parts.iter().all(|p| crate::world::grown(&p.shape).is_some());
            let tree = parts.iter().any(|p| crate::world::leafy(&p.shape).is_some());
            let fix = match (grown, tree) {
                (true, true) => "world.tree(.., tris=N) grows it with so many, or done(lods=\"auto\") again with less on it for far away",
                (true, false) => "done(lods=\"auto\") makes sparser ones for far away; of a kit, kit.solid(\"Wood\").fewer(tris=N) thins one part",
                _ => "leave tris= out: a prop keeps what its solids are made with; .fewer(tris=) thins one solid, done(lods=\"auto\") makes sparser ones for far away (ground says it to world.terrain(tris=))",
            };
            r.warnings.push(Warning { at: span, message: format!("{} has nothing sculpted for done(tris=) to thin", h.name), fix: fix.into() });
        }
        let asset = &mut r.assets[h.index];
        if let (Some(by), Some(t)) = (asset.used.drain(..).reduce(|a, b| a.max(b)), &mut asset.texture) {
            t.mats.iter_mut().flat_map(|m| &mut m.1.layers).chain(&mut t.over).for_each(|l| l.used(&by));
        }
        asset.done = Some(d);
        Ok(this)
    }
}

/// Whether something was let run on what else there is.
fn spilt(p: &crate::recipe::Part) -> bool {
    matches!(&p.shape, Shape::Solid(s) if matches!(**s, crate::recipe::Solid::Spill { .. }))
}

/// What an asset's parts are for something wet to lie on.
fn beds<'a>(parts: impl Iterator<Item = &'a crate::recipe::Part>) -> Vec<Shape> {
    parts.filter(|p| !spilt(p)).map(|p| Shape::Solid(Box::new(crate::recipe::Solid::Moved { of: p.shape.clone(), xf: p.xf }))).collect()
}

/// What runs over sculpted stone lies on it as the game gets it, thinned: on the fine one, the few faces that are left of that
/// cover a thin run again. So each sculpted part's share of the triangles is said here, before it is laid.
fn settled(parts: &mut [crate::recipe::Part], tris: Option<u32>) {
    use crate::sculpt::{fine, said};
    if !parts.iter().any(spilt) { return }
    let open = |p: &crate::recipe::Part| fine(&p.shape).is_some() && !said(&p.shape);
    let many = parts.iter().filter(|p| open(p)).count() as u32;
    let taken: u32 = parts.iter().filter(|p| said(&p.shape)).filter_map(|p| fine(&p.shape)?.1).sum();
    // What runs has its own, a sixth or so of all.
    let each = (tris.map_or(24_000 * many + taken, |t| t - t / 5).saturating_sub(taken) / many.max(1)).max(2000);
    for p in parts.iter_mut().filter(|p| open(p)) {
        p.shape = Shape::Solid(Box::new(crate::recipe::Solid::Fewer { of: p.shape.clone(), tris: each, error: 0. }));
    }
    for i in 0..parts.len() {
        let under = beds(parts[..i].iter());
        if let Shape::Solid(s) = &mut parts[i].shape { if let crate::recipe::Solid::Spill { on, .. } = &mut **s { *on = under } }
    }
}

#[starlark_module]
fn xf_methods(builder: &mut MethodsBuilder) {
    /// Where this transform puts point `p`.
    fn point<'v>(#[starlark(this)] this: Value<'v>, p: Value<'v>, heap: Heap<'v>) -> anyhow::Result<(f64, f64, f64)> {
        let x = this.downcast_ref::<XfValue>().ok_or_else(|| anyhow::anyhow!("not an xf"))?;
        let p = vecn::<3>(p, heap, "point")?;
        let m = &x.xf.0;
        Ok((m[0][0] * p[0] + m[0][1] * p[1] + m[0][2] * p[2] + m[0][3], m[1][0] * p[0] + m[1][1] * p[1] + m[1][2] * p[2] + m[1][3], m[2][0] * p[0] + m[2][1] * p[1] + m[2][2] * p[2] + m[2][3]))
    }

    /// `self` applied after `inner`.
    fn then_after<'v>(#[starlark(this)] this: Value<'v>, inner: Value<'v>) -> anyhow::Result<XfValue> {
        let a = this.downcast_ref::<XfValue>().ok_or_else(|| anyhow::anyhow!("not an xf"))?;
        let b = inner.downcast_ref::<XfValue>().ok_or_else(|| anyhow::anyhow!("inner should be an xf"))?;
        Ok(XfValue { xf: a.xf.then_after(&b.xf) })
    }
}

#[starlark_module]
fn rng_methods(builder: &mut MethodsBuilder) {
    /// A number in [0, 1).
    fn random<'v>(#[starlark(this)] this: Value<'v>) -> anyhow::Result<f64> {
        Ok(this.downcast_ref::<RngValue>().ok_or_else(|| anyhow::anyhow!("not an Rng"))?.next())
    }

    fn uniform<'v>(#[starlark(this)] this: Value<'v>, a: Value<'v>, b: Value<'v>) -> anyhow::Result<f64> {
        let r = this.downcast_ref::<RngValue>().ok_or_else(|| anyhow::anyhow!("not an Rng"))?;
        let (a, b) = (num(a, "a")?, num(b, "b")?);
        Ok(a + (b - a) * r.next())
    }

    /// A normal deviate (Box-Muller).
    fn gauss<'v>(#[starlark(this)] this: Value<'v>, mu: Value<'v>, sigma: Value<'v>) -> anyhow::Result<f64> {
        let r = this.downcast_ref::<RngValue>().ok_or_else(|| anyhow::anyhow!("not an Rng"))?;
        let (u1, u2) = (r.next().max(1e-300), r.next());
        Ok(num(mu, "mu")? + num(sigma, "sigma")? * (-2. * u1.ln()).sqrt() * (std::f64::consts::TAU * u2).cos())
    }

    /// A whole number from a to b, both included.
    fn randint<'v>(#[starlark(this)] this: Value<'v>, a: i32, b: i32) -> anyhow::Result<i32> {
        let r = this.downcast_ref::<RngValue>().ok_or_else(|| anyhow::anyhow!("not an Rng"))?;
        if b < a {
            anyhow::bail!("randint() needs a <= b");
        }
        Ok(a + ((b - a + 1) as f64 * r.next()) as i32)
    }

    fn choice<'v>(#[starlark(this)] this: Value<'v>, items: Value<'v>, heap: Heap<'v>) -> anyhow::Result<Value<'v>> {
        let r = this.downcast_ref::<RngValue>().ok_or_else(|| anyhow::anyhow!("not an Rng"))?;
        let v = list(items, heap, "choice()")?;
        if v.is_empty() {
            anyhow::bail!("choice() of an empty list");
        }
        Ok(v[((v.len() as f64 * r.next()) as usize).min(v.len() - 1)])
    }
}

#[starlark_module]
pub fn globals(builder: &mut GlobalsBuilder) {
    /// Starts an asset; its name is the mesh's name in the game (SM_...).
    #[starlark(as_type = AssetHandle)]
    fn Asset<'v>(name: &str, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<AssetHandle> {
        let s = store(eval)?;
        let span = here(eval, &s.file);
        let mut r = s.recipe.borrow_mut();
        if let Some(prev) = r.assets.iter().find(|a| a.name == name) {
            anyhow::bail!("an asset named {name:?} was already started at {}", prev.span);
        }
        if name.is_empty() || name.contains(['/', '\\', '.']) {
            anyhow::bail!("an asset name is a file name: letters, digits and _ ({name:?})");
        }
        r.assets.push(AssetRecipe { name: name.to_string(), parts: Vec::new(), hulls: Vec::new(), done: None, texture: None, stuffs: Vec::new(), scenic: false, used: Vec::new(), span });
        Ok(AssetHandle { index: r.assets.len() - 1, name: name.to_string() })
    }

    /// A rounded rectangle, counter-clockwise, `seg` steps a corner.
    fn rr(
        w: Value,
        h: Value,
        r: Value,
        #[starlark(default = 8)] seg: i32,
        #[starlark(default = NoneType)] cx: Value,
        #[starlark(default = NoneType)] cy: Value,
    ) -> anyhow::Result<Vec<(f64, f64)>> {
        let (w, h, r) = (num(w, "rr() w")?, num(h, "rr() h")?, num(r, "rr() r")?);
        let cx = if cx.is_none() { 0. } else { num(cx, "rr() cx")? };
        let cy = if cy.is_none() { 0. } else { num(cy, "rr() cy")? };
        Ok(rr_points(w, h, r, seg.max(1) as u32, cx, cy))
    }

    fn rect(x1: Value, y1: Value, x2: Value, y2: Value) -> anyhow::Result<Vec<(f64, f64)>> {
        let (a, b, c, d) = (num(x1, "x1")?, num(y1, "y1")?, num(x2, "x2")?, num(y2, "y2")?);
        Ok(vec![(a, b), (c, b), (c, d), (a, d)])
    }

    /// Points on a circle round (cx, cy) from a0 to a1 degrees, n steps.
    fn arc(cx: Value, cy: Value, r: Value, a0: Value, a1: Value, #[starlark(default = 8)] n: i32) -> anyhow::Result<Vec<(f64, f64)>> {
        let (cx, cy, r, a0, a1) = (num(cx, "cx")?, num(cy, "cy")?, num(r, "r")?, num(a0, "a0")?, num(a1, "a1")?);
        let n = n.max(1);
        Ok((0..=n).map(|i| {
            let a = (a0 + (a1 - a0) * i as f64 / n as f64).to_radians();
            (cx + r * a.cos(), cy + r * a.sin())
        }).collect())
    }

    /// A 2D outline lifted to height z.
    fn flat<'v>(outline: Value<'v>, z: Value<'v>, heap: Heap<'v>) -> anyhow::Result<Vec<(f64, f64, f64)>> {
        let z = num(z, "flat() z")?;
        Ok(points2(outline, heap, "flat() outline")?.into_iter().map(|p| (p[0], p[1], z)).collect())
    }

    /// kit.py's xf(at, rot): turned round X, then Y, then Z (degrees), then moved to `at`.
    fn xf<'v>(#[starlark(default = NoneType)] at: Value<'v>, #[starlark(default = NoneType)] rot: Value<'v>, heap: Heap<'v>) -> anyhow::Result<XfValue> {
        let at = if at.is_none() { [0.; 3] } else { vecn::<3>(at, heap, "xf() at")? };
        let rot = if rot.is_none() { [0.; 3] } else { vecn::<3>(rot, heap, "xf() rot")? };
        Ok(XfValue { xf: Xf::at_rot(at, rot) })
    }

    /// A seeded random sequence. Seed it with the asset's name so each asset varies the same way every build.
    fn Rng(seed: &str) -> anyhow::Result<RngValue> {
        Ok(RngValue { state: AtomicU64::new(seed_of(seed)) })
    }

    /// Says how an asset breaks: done(shatter = shatter(12)). `along`: how much longer pieces are on each axis.
    #[starlark(as_type = crate::star_solid::ShatterValue)]
    fn shatter<'v>(
        n: i32,
        #[starlark(default = 1)] seed: i32,
        #[starlark(default = NoneType)] along: Value<'v>,
        #[starlark(default = "Fracture")] mat: &str,
        heap: Heap<'v>,
    ) -> anyhow::Result<crate::star_solid::ShatterValue> {
        if !(2..=100).contains(&n) {
            anyhow::bail!("shatter() makes 2 to 100 pieces, not {n}");
        }
        let along = if along.is_none() { [1.; 3] } else { vecn::<3>(along, heap, "shatter() along")? };
        Ok(crate::star_solid::ShatterValue(Shatter { n: n as u32, seed: seed as u64, along, mat: mat.to_string() }))
    }

    /// Says where a mesh goes in the level and what it does there.
    fn put<'v>(
        mesh: Value<'v>,
        at: Value<'v>,
        #[starlark(default = NoneType)] yaw: Value<'v>,
        #[starlark(default = "Static")] kind: &str,
        #[starlark(default = NoneType)] rot: Value<'v>,
        #[starlark(kwargs)] props: SmallMap<String, Value<'v>>,
        eval: &mut Evaluator<'v, '_, '_>,
    ) -> anyhow::Result<NoneType> {
        let heap = eval.heap();
        let mesh = crate::star_physics::asset(mesh, "put() mesh")?;
        let at = vecn::<3>(at, heap, "put() at")?;
        let rot = if !rot.is_none() { vecn::<3>(rot, heap, "put() rot")? } else { [0., 0., if yaw.is_none() { 0. } else { num(yaw, "put() yaw")? }] };
        let mut map = serde_json::Map::new();
        for (k, v) in props.iter() {
            let json = v.to_json_value().map_err(|e| anyhow::anyhow!("put() `{k}` cannot be written out: {e}"))?;
            map.insert(k.clone(), json);
        }
        let s = store(eval)?;
        let span = here(eval, &s.file);
        let round4 = |x: f64| (x * 1e4).round() / 1e4;
        s.recipe.borrow_mut().placed.push(Placed { mesh, at: at.map(round4), rot, kind: kind.to_string(), props: map, span });
        Ok(NoneType)
    }

    /// What a material is beyond its colour: it glows, is seen through, has a coat (docs/ART.md, "Textures").
    fn material<'v>(#[starlark(args)] args: UnpackTuple<Value<'v>>, #[starlark(kwargs)] kwargs: SmallMap<String, Value<'v>>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<NoneType> {
        let new = crate::star_tex::stuff_of(&args.items, &kwargs, eval)?;
        let mut all = store(eval)?.stuffs.borrow_mut();
        if let Some(had) = all.iter().find(|s| s.name == new.name) {
            anyhow::bail!("material({:?}) was said already at {}", new.name, had.span);
        }
        all.push(new);
        Ok(NoneType)
    }

    /// Describes a finished picture (docs/ART.md, "Renders"): `art_render` draws it by its name.
    fn render<'v>(name: &str, #[starlark(kwargs)] ask: SmallMap<String, Value<'v>>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<NoneType> {
        let mut map = serde_json::Map::new();
        for (k, v) in ask.iter() {
            let json = match AssetHandle::from_value(*v) {
                Some(a) => a.name.as_str().into(),
                None => v.to_json_value().map_err(|e| anyhow::anyhow!("render() `{k}` cannot be written out: {e} (assets and figures go in by their names)"))?,
            };
            map.insert(k.clone(), json);
        }
        crate::render::ask::Ask::read(&serde_json::Value::Object(crate::render::stand::as_if(&map))).map_err(|e| anyhow::anyhow!("{e}"))?;
        let s = store(eval)?;
        let span = here(eval, &s.file);
        let mut r = s.recipe.borrow_mut();
        if r.renders.iter().any(|x| x.name == name) {
            anyhow::bail!("two renders are named {name:?}: each needs its own name");
        }
        r.renders.push(crate::recipe::RenderRecipe { name: name.to_string(), ask: map, span });
        Ok(NoneType)
    }

    /// An effect with a shape (docs/ART.md, "Effects"): `render(effects=[..])` shows it, `art_export` brings it to the game.
    fn effect<'v>(name: &str, kind: &str, #[starlark(kwargs)] ask: SmallMap<String, Value<'v>>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<NoneType> {
        let mut map = serde_json::Map::new();
        map.insert("kind".into(), kind.into());
        for (k, v) in ask.iter() {
            let json = match AssetHandle::from_value(*v) {
                Some(a) => a.name.as_str().into(),
                None => v.to_json_value().map_err(|e| anyhow::anyhow!("effect() `{k}` cannot be written out: {e} (assets and figures go in by their names)"))?,
            };
            map.insert(k.clone(), json);
        }
        crate::fx::FxAsk::read(&serde_json::Value::Object(map.clone()), name).map_err(|e| anyhow::anyhow!("{e}"))?;
        let s = store(eval)?;
        let span = here(eval, &s.file);
        let mut r = s.recipe.borrow_mut();
        if r.effects.iter().any(|x| x.name == name) || r.assets.iter().any(|x| x.name == name) || r.figures.iter().any(|x| x.name == name) {
            anyhow::bail!("two things are named {name:?}: an effect needs its own name");
        }
        // What is left of a thing it bursts, each an asset of its own: from the thing's body, its first part, as it is painted, and burnt.
        if let Some(of) = map.get("bursts").and_then(|v| v.as_str()) {
            let Some(whole) = r.assets.iter().find(|a| a.name == of && a.done.is_some()) else {
                anyhow::bail!("effect({name:?}) `bursts` names an asset that is done before it, such as a drum, not {of:?}");
            };
            let made: Vec<_> = crate::fx::blast::shards(of).into_iter().enumerate().filter(|(_, n)| !r.assets.iter().any(|a| a.name == *n)).map(|(i, n)| {
                let mut a = whole.clone();
                a.name = n;
                a.parts.truncate(1);
                a.hulls.clear();
                for p in &mut a.parts {
                    let torn = crate::burst::Torn { open: 95., petals: 7, start: 0.30, seed: 3, piece: i as u32 };
                    p.shape = Shape::Solid(Box::new(crate::recipe::Solid::Burst { of: p.shape.clone(), torn }));
                }
                if let Some(t) = &mut a.texture {
                    let named: Vec<String> = a.parts.iter().map(|p| p.mat.clone()).collect();
                    t.mats.retain(|(n, _)| named.contains(n));
                    t.over.extend(crate::tex::mats::burnt(i as u32 * 31 + 5));
                    if i > 0 { t.size = t.size.min(1024) }
                }
                if let Some(d) = &mut a.done { d.shatter = None; d.collide = crate::recipe::Collide::Hull }
                a.span = span.clone();
                a
            }).collect();
            r.assets.extend(made);
        }
        r.effects.push(crate::recipe::EffectRecipe { name: name.to_string(), ask: map, span });
        Ok(NoneType)
    }

    fn print<'v>(#[starlark(args)] args: UnpackTuple<Value<'v>>, eval: &mut Evaluator<'v, '_, '_>) -> anyhow::Result<NoneType> {
        let line = args.items.iter().map(|v| v.unpack_str().map(str::to_string).unwrap_or_else(|| v.to_str())).collect::<Vec<_>>().join(" ");
        store(eval)?.recipe.borrow_mut().printed.push(line);
        Ok(NoneType)
    }

    const pi: f64 = std::f64::consts::PI;
}

#[starlark_module]
pub fn math(builder: &mut GlobalsBuilder) {
    const pi: f64 = std::f64::consts::PI;
    const tau: f64 = std::f64::consts::TAU;
    fn sin(x: Value) -> anyhow::Result<f64> {
        Ok(num(x, "x")?.sin())
    }
    fn cos(x: Value) -> anyhow::Result<f64> {
        Ok(num(x, "x")?.cos())
    }
    fn tan(x: Value) -> anyhow::Result<f64> {
        Ok(num(x, "x")?.tan())
    }
    fn asin(x: Value) -> anyhow::Result<f64> {
        Ok(num(x, "x")?.asin())
    }
    fn acos(x: Value) -> anyhow::Result<f64> {
        Ok(num(x, "x")?.acos())
    }
    fn atan(x: Value) -> anyhow::Result<f64> {
        Ok(num(x, "x")?.atan())
    }
    fn atan2(y: Value, x: Value) -> anyhow::Result<f64> {
        Ok(num(y, "y")?.atan2(num(x, "x")?))
    }
    fn sqrt(x: Value) -> anyhow::Result<f64> {
        Ok(num(x, "x")?.sqrt())
    }
    fn hypot(x: Value, y: Value) -> anyhow::Result<f64> {
        Ok(num(x, "x")?.hypot(num(y, "y")?))
    }
    fn radians(x: Value) -> anyhow::Result<f64> {
        Ok(num(x, "x")?.to_radians())
    }
    fn degrees(x: Value) -> anyhow::Result<f64> {
        Ok(num(x, "x")?.to_degrees())
    }
    fn floor(x: Value) -> anyhow::Result<f64> {
        Ok(num(x, "x")?.floor())
    }
    fn ceil(x: Value) -> anyhow::Result<f64> {
        Ok(num(x, "x")?.ceil())
    }
    fn fabs(x: Value) -> anyhow::Result<f64> {
        Ok(num(x, "x")?.abs())
    }
    fn copysign(x: Value, y: Value) -> anyhow::Result<f64> {
        Ok(num(x, "x")?.copysign(num(y, "y")?))
    }
    fn pow(x: Value, y: Value) -> anyhow::Result<f64> {
        Ok(num(x, "x")?.powf(num(y, "y")?))
    }
    fn exp(x: Value) -> anyhow::Result<f64> {
        Ok(num(x, "x")?.exp())
    }
    fn log(x: Value) -> anyhow::Result<f64> {
        Ok(num(x, "x")?.ln())
    }
}

#[starlark_module]
pub fn vec(builder: &mut GlobalsBuilder) {
    fn add<'v>(a: Value<'v>, b: Value<'v>, heap: Heap<'v>) -> anyhow::Result<(f64, f64, f64)> {
        let (a, b) = (vecn::<3>(a, heap, "a")?, vecn::<3>(b, heap, "b")?);
        Ok((a[0] + b[0], a[1] + b[1], a[2] + b[2]))
    }
    fn sub<'v>(a: Value<'v>, b: Value<'v>, heap: Heap<'v>) -> anyhow::Result<(f64, f64, f64)> {
        let (a, b) = (vecn::<3>(a, heap, "a")?, vecn::<3>(b, heap, "b")?);
        Ok((a[0] - b[0], a[1] - b[1], a[2] - b[2]))
    }
    fn mul<'v>(a: Value<'v>, s: Value<'v>, heap: Heap<'v>) -> anyhow::Result<(f64, f64, f64)> {
        let (a, s) = (vecn::<3>(a, heap, "a")?, num(s, "s")?);
        Ok((a[0] * s, a[1] * s, a[2] * s))
    }
    fn dot<'v>(a: Value<'v>, b: Value<'v>, heap: Heap<'v>) -> anyhow::Result<f64> {
        let (a, b) = (vecn::<3>(a, heap, "a")?, vecn::<3>(b, heap, "b")?);
        Ok(a[0] * b[0] + a[1] * b[1] + a[2] * b[2])
    }
    fn cross<'v>(a: Value<'v>, b: Value<'v>, heap: Heap<'v>) -> anyhow::Result<(f64, f64, f64)> {
        let (a, b) = (vecn::<3>(a, heap, "a")?, vecn::<3>(b, heap, "b")?);
        Ok((a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]))
    }
    fn length<'v>(a: Value<'v>, heap: Heap<'v>) -> anyhow::Result<f64> {
        let a = vecn::<3>(a, heap, "a")?;
        Ok((a[0] * a[0] + a[1] * a[1] + a[2] * a[2]).sqrt())
    }
    fn norm<'v>(a: Value<'v>, heap: Heap<'v>) -> anyhow::Result<(f64, f64, f64)> {
        let a = vecn::<3>(a, heap, "a")?;
        let l = (a[0] * a[0] + a[1] * a[1] + a[2] * a[2]).sqrt().max(1e-300);
        Ok((a[0] / l, a[1] / l, a[2] / l))
    }
    fn lerp<'v>(a: Value<'v>, b: Value<'v>, t: Value<'v>, heap: Heap<'v>) -> anyhow::Result<(f64, f64, f64)> {
        let (a, b, t) = (vecn::<3>(a, heap, "a")?, vecn::<3>(b, heap, "b")?, num(t, "t")?);
        Ok((a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t, a[2] + (b[2] - a[2]) * t))
    }
}

/// kit.py's `rr`.
pub fn rr_points(w: f64, h: f64, r: f64, seg: u32, cx: f64, cy: f64) -> Vec<(f64, f64)> {
    let r = r.min(w / 2. - 1e-5).min(h / 2. - 1e-5);
    let mut p = Vec::with_capacity(4 * (seg as usize + 1));
    for (k, (sx, sy)) in [(1., 1.), (-1., 1.), (-1., -1.), (1., -1.)].into_iter().enumerate() {
        for i in 0..=seg {
            let a = std::f64::consts::FRAC_PI_2 * (k as f64 + i as f64 / seg as f64);
            p.push((cx + sx * (w / 2. - r) + r * a.cos(), cy + sy * (h / 2. - r) + r * a.sin()));
        }
    }
    p
}

