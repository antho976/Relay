//! `c/fx` and `c/render/flame` beside `src/fx` and `src/render/flame.rs`: each effect made by both, every number of its lines, what a ray
//! finds of its balls and its mist, what all of a picture's glows give a ray and count of it, and the flames that paths aim for.
//! Run by `c/against.sh fx`.

#[path = "c_gpu/lists.rs"]
mod lists;
#[path = "c_mesh/both.rs"]
#[allow(dead_code)]
mod both;

use both::c::{List, Mem};
use relay_art::fx::glow::{Ball, Glow, Glows, Pass};
use relay_art::fx::noise::{luck, way};
use relay_art::fx::{Facing, FxAsk, Here, Now};
use relay_art::render::eye::Eye;
use relay_art::render::flame::Flame;
use relay_art::render::light::{Odds, Shape};
use relay_art::render::mood::Spot;
use serde_json::{json, Value};
use std::ffi::{c_char, c_void, CString};

type V3 = [f32; 3];
#[repr(C)] #[derive(Clone, Copy)]
struct V3f(V3);
#[repr(C)] #[derive(Clone, Copy)]
struct Text { p: *const c_char, n: usize }
#[repr(C)] #[derive(Clone, Copy)]
struct CSpot { of: *const c_char, at: V3 }
#[repr(C)] #[derive(Clone, Copy)]
struct CLike { name: *const c_char, size: f32, base: f32, slim: f32, tongues: u32, churn: f32, blue: f32, flicker: f32, embers: f32, sunk: f32, casts: f32, gives: f32 }
#[repr(C)] #[derive(Clone, Copy)]
struct CAsk {
    name: Text, kind: u32, has_at: bool, has_to: bool, has_draws: bool, at: CSpot, to: CSpot, draws: CSpot, path: List<CSpot>, on: *const c_char, bursts: *const c_char, size: f32, ramp: [V3; 3], wild: f32, off: f32,
    glow: f32, light: f32, speed: f32, round: f32, seed: u32, time: f32, many: f32, sparks: f32, wisps: f32, rings: u32, twist: f32, bend: f32, strike: bool, source: bool, rate: f32, to_eye: bool, facing: V3,
    runes: f32, points: u32, seconds: f32, rise: f32, cells: f32, like: CLike, wide: f32, smoke: f32, coals: f32, dust: f32, wind: V3, told: bool, fiery: bool,
}
#[repr(C)]
struct CHere { at: List<V3>, past: *const List<V3>, pasts: usize, bare: bool }
#[repr(C)] #[derive(Clone, Copy)]
struct CEye { at: V3, right: V3, up: V3, back: V3, half: [f32; 2], off: [f32; 2], flat: bool, lens: f32, focus: f32, goes: bool, about: V3, spin: f32, pan: [f32; 2], shift: V3 }
#[repr(C)]
struct CNow { ask: *const CAsk, time: f32, open: f32, here: *const CHere, moments: usize, body: List<V3>, eye: *const CEye, across: u32, exposure: f32, film: bool, threads: u32 }
#[repr(C)] #[derive(Clone, Copy)]
struct CLine { at: [V3; 2], r: [f32; 2], c: [V3; 2], dot: bool, hides: f32 }
#[repr(C)] #[derive(Clone, Copy)]
struct CPass { o: V3, d: V3, near: f32, off: f32, far: f32 }
#[repr(C)] #[derive(Clone, Copy)]
struct CBall { at: V3, speed: V3, r: f32, reach: f32, glows: List<V3>, paint: extern "C" fn(*const c_void, *const CPass, *mut f32), of: *const c_void, by: f32, smoke: bool }
#[repr(C)] #[derive(Clone, Copy)]
struct CMist { lo: V3, step: f32, n: [usize; 3], heat: List<f32>, ramp: [V3; 3], glow: f32 }
#[repr(C)] #[derive(Clone, Copy)]
struct CChar { foot: V3, round: f32, high: f32, block: f32, seed: u32, breath: f32, ramp: [V3; 3], by: f32 }
#[repr(C)] #[derive(Clone, Copy)]
struct CGlow { lines: List<List<CLine>>, balls: List<CBall>, mists: List<CMist>, fires: List<[V3; 2]>, chars: List<CChar>, cast: f32, white: f32, soft: f32, open: f32 }
#[repr(C)] #[derive(Clone, Copy)]
struct CPin { o: V3, d: V3 }
#[repr(C)] #[derive(Clone, Copy)]
struct CAim { way: V3, far: f32, glow: V3, pdf: f32, sole: bool, deep: f32 }
enum CGlows {}
enum CFlame {}
type Dims = Option<extern "C" fn(*mut c_void, f32) -> f32>;
enum Star {}
#[repr(C)] #[derive(Clone, Copy)]
struct CJson { kind: u8, log: u8, n: usize, p: *const c_void }
#[repr(C)]
struct JsonWrong { why: [u8; 160], line: usize, column: usize }
#[repr(C)] #[derive(Clone, Copy)]
struct StarWrong { wrong: bool, at: bool, from: u32, to: u32, line: u32, col: u32, why: Text }
#[repr(C)] #[derive(Clone, Copy)]
struct CSolid { meshes: List<both::c::CMesh>, rough: f32, over: f32, sheen: f32, tint: bool, glass: f32, ior: f32, absorb: V3 }
#[repr(C)] #[derive(Clone, Copy)]
struct CSaid { named: bool, name: Text, ask: CAsk }
#[repr(C)] #[derive(Clone, Copy)]
struct CPicture { name: *const c_char, what: *const c_char, png: List<u8> }
#[repr(C)]
struct CKeep { of: *mut c_void, had: extern "C" fn(*mut c_void, Text, *mut Mem, *mut List<u8>) -> bool, put: extern "C" fn(*mut c_void, Text, *const u8, usize) }
#[repr(C)]
struct CThing { name: Text, mesh: *const both::c::CMesh, mats: *const Text, mats_n: usize, slot: *const u32, slot_n: usize }
#[repr(C)]
struct JsonOut { m: *mut Mem, to: List<u8>, pretty: bool, first: bool, keyed: bool, deep: u32 }
extern "C" {
    fn star_open(m: *mut Mem, r: *const c_void) -> *mut Star;
    fn star_wrong(s: *const Star) -> *const StarWrong;
    fn json_read(m: *mut Mem, text: *const u8, n: usize, out: *mut CJson, w: *mut JsonWrong) -> bool;
    fn fx_read(s: *mut Star, v: *const CJson, name: Text, out: *mut CAsk) -> bool;
    fn fx_read_all(s: *mut Star, v: *const CJson, out: *mut List<CSaid>) -> bool;
    fn fx_names(m: *mut Mem, a: *const CAsk) -> List<*const c_char>;
    fn fx_solid(m: *mut Mem, n: *const CNow, offs: *const f32, many: usize, out: *mut CSolid) -> bool;
    fn fx_lens(a: *const CAsk, eye: *const CEye, across: u32) -> f32;
    fn fx_flame_film(m: *mut Mem, a: *const CAsk, eye: *const CEye, light: extern "C" fn(*mut c_void, usize, f32) -> u8, of: *mut c_void, threads: u32) -> List<u8>;
    fn fx_blast_film(m: *mut Mem, a: *const CAsk, threads: u32, out: *mut [List<u8>; 3]);
    fn fx_blast_told(o: *mut JsonOut, a: *const CAsk);
    fn fx_blast_shards(m: *mut Mem, of: *const c_char) -> List<*const c_char>;
    fn fx_blast_embers(a: *const CAsk) -> CAsk;
    fn fx_blast_when(a: *const CAsk, t: f32) -> f32;
    fn fx_blast_smoke(at: usize) -> V3f;
    fn fx_flying_shapes(m: *mut Mem, a: *const CAsk, side: usize) -> List<u8>;
    fn fx_flying_told(o: *mut JsonOut, a: *const CAsk);
    fn fx_water_film(m: *mut Mem, a: *const CAsk, threads: u32) -> List<u8>;
    fn fx_water_told(o: *mut JsonOut, a: *const CAsk);
    fn fx_written(m: *mut Mem, a: *const CAsk, keep: *const CKeep, threads: u32, facts: *mut JsonOut, out: *mut List<CPicture>);
    fn fx_seats(m: *mut Mem, a: *const CAsk, things: *const CThing, n: usize) -> List<[V3; 2]>;
    fn fx_top(p: *const V3, n: usize, top: *mut V3, reach: *mut f32) -> bool;
    fn json_open(o: *mut JsonOut, b: c_char);
    fn json_close(o: *mut JsonOut, b: c_char);
    fn fx_put_said(o: *mut JsonOut, a: *const CAsk);
    fn mem_grow(m: *mut Mem, old: *mut c_void, cap: *mut usize, want: usize, size: usize) -> *mut c_void;
    fn fx_made(m: *mut Mem, n: *const CNow) -> CGlow;
    fn fx_lights(g: *const CGlow) -> V3f;
    fn fx_glows(m: *mut Mem, all: *const CGlow, n: usize, eye: *const CEye, across: u32, first: usize, most: usize, threads: u32, flames: *mut List<*const CFlame>) -> *mut CGlows;
    fn fx_glows_none(g: *const CGlows) -> bool;
    fn fx_glows_move(g: *const CGlows) -> bool;
    fn fx_lit(g: *mut CGlows, light: extern "C" fn(*mut c_void, V3f) -> V3f, of: *mut c_void, threads: u32);
    fn fx_along(g: *const CGlows, o: V3f, d: V3f, far: f32, when: f32, pin: *const CPin, dim: Dims, of: *mut c_void, lets: *mut f32) -> V3f;
    fn fx_share(g: *const CGlows, o: V3f, d: V3f, far: f32, odds: *const f32, pdf: f32, dim: Dims, of: *mut c_void) -> V3f;
    fn flame_new(m: *mut Mem, lo: V3f, wide: f32, n: *const usize, burns: List<V3>) -> *const CFlame;
    fn flame_worth(f: *const CFlame, p: V3f, n: *const V3) -> f32;
    fn flame_aim(f: *const CFlame, p: V3f, u: *const f32, out: *mut CAim) -> bool;
    fn flame_counts(f: *const CFlame, far: f32) -> f32;
}

/// The same bits; what is no number is none on both sides.
fn same(a: f32, b: f32) -> bool { a.to_bits() == b.to_bits() || a.is_nan() && b.is_nan() }
fn all(a: &[f32], b: &[f32], what: &dyn Fn() -> String) {
    assert_eq!(a.len(), b.len(), "{}", what());
    if let Some(i) = (0..a.len()).find(|i| !same(a[*i], b[*i])) { panic!("{}: number {i} of {} is {:?} in Rust and {:?} in C", what(), a.len(), a[i], b[i]) }
}

/// What the C is handed, with what it points to.
struct Asked { c: CAsk, _names: Vec<CString>, _path: Vec<CSpot> }
fn asked(a: &FxAsk) -> Asked {
    let mut names = Vec::new();
    let mut text = |s: &str| { names.push(CString::new(s).unwrap()); names[names.len() - 1].as_ptr() };
    let mut spot = |s: &Spot| match s { Spot::At(p) => CSpot { of: std::ptr::null(), at: *p }, Spot::Of(n, p) => CSpot { of: text(n), at: *p } };
    let none = CSpot { of: std::ptr::null(), at: [0.; 3] };
    let path: Vec<CSpot> = a.path.iter().map(&mut spot).collect();
    let [at, to, draws] = [&a.at, &a.to, &a.draws].map(|s| s.as_ref().map_or(none, &mut spot));
    let (on, bursts, like) = (a.on.as_ref().map_or(std::ptr::null(), |s| text(s)), a.bursts.as_ref().map_or(std::ptr::null(), |s| text(s)), text(a.like.name));
    let l = &a.like;
    let c = CAsk {
        name: Text { p: a.name.as_ptr().cast(), n: a.name.len() }, kind: a.kind as u32, has_at: a.at.is_some(), has_to: a.to.is_some(), has_draws: a.draws.is_some(), at, to, draws, path: List::of(&path), on, bursts, size: a.size, ramp: a.ramp, wild: a.wild, off: a.off,
        glow: a.glow, light: a.light, speed: a.speed, round: a.round, seed: a.seed, time: a.time, many: a.many, sparks: a.sparks, wisps: a.wisps, rings: a.rings, twist: a.twist, bend: a.bend, strike: a.strike, source: a.source, rate: a.rate,
        to_eye: a.facing == Facing::Eye, facing: match a.facing { Facing::Way(w) => w, Facing::Eye => [0.; 3] }, runes: a.runes, points: a.points, seconds: a.seconds, rise: a.rise, cells: a.cells,
        like: CLike { name: like, size: l.size, base: l.base, slim: l.slim, tongues: l.tongues, churn: l.churn, blue: l.blue, flicker: l.flicker, embers: l.embers, sunk: l.sunk, casts: l.casts, gives: l.gives },
        wide: a.wide, smoke: a.smoke, coals: a.coals, dust: a.dust, wind: a.wind, told: a.told, fiery: a.fiery,
    };
    Asked { c, _names: names, _path: path }
}
fn eyed(e: &Eye) -> CEye {
    let g = e.goes.as_ref();
    CEye { at: e.at, right: e.right, up: e.up, back: e.back, half: e.half, off: e.off, flat: e.flat, lens: e.lens, focus: e.focus, goes: g.is_some(), about: g.map_or([0.; 3], |g| g.about), spin: g.map_or(0., |g| g.spin), pan: g.map_or([0.; 2], |g| g.pan), shift: g.map_or([0.; 3], |g| g.shift) }
}
fn eye(at: V3, to: V3, flat: bool, lens: f32) -> Eye {
    use relay_mesh::math::{cross, len, sub, unit};
    let back = unit(sub(at, to));
    let right = unit(cross([0., 0., 1.], back));
    Eye { at, right, up: cross(back, right), back, half: if flat { [1.5, 1.5] } else { [0.36, 0.36] }, off: [0.01, -0.02], flat, lens, focus: len(sub(at, to)), goes: None }
}

/// As the C reads what was asked for: held against what the Rust reads, number by number, or word for word what is wrong.
fn words(t: Text) -> &'static str { if t.n == 0 { "" } else { std::str::from_utf8(unsafe { std::slice::from_raw_parts(t.p.cast(), t.n) }).unwrap() } }
fn zero(p: *const c_char) -> Option<&'static str> { (!p.is_null()).then(|| unsafe { std::ffi::CStr::from_ptr(p) }.to_str().unwrap()) }
fn same_spot(a: &Option<Spot>, is: bool, b: &CSpot, what: &str) {
    match a {
        None => assert!(!is, "{what}"),
        Some(Spot::At(p)) => { assert!(is && b.of.is_null(), "{what}"); all(p, &b.at, &|| what.into()) }
        Some(Spot::Of(n, p)) => { assert!(is && zero(b.of) == Some(n), "{what}"); all(p, &b.at, &|| what.into()) }
    }
}
fn same_ask(a: &FxAsk, b: &CAsk, what: &str) {
    let c = asked(a).c;
    assert_eq!((words(c.name), c.kind, c.seed, c.rings, c.points, c.strike, c.source, c.to_eye, c.told, c.fiery), (words(b.name), b.kind, b.seed, b.rings, b.points, b.strike, b.source, b.to_eye, b.told, b.fiery), "{what}");
    let nums = |c: &CAsk| [&[c.size, c.wild, c.off, c.glow, c.light, c.speed, c.round, c.time, c.many, c.sparks, c.wisps, c.twist, c.bend, c.rate, c.runes, c.seconds, c.rise, c.cells, c.wide, c.smoke, c.coals, c.dust][..], &c.ramp.concat(), &c.facing, &c.wind,
        &[c.like.size, c.like.base, c.like.slim, c.like.tongues as f32, c.like.churn, c.like.blue, c.like.flicker, c.like.embers, c.like.sunk, c.like.casts, c.like.gives]].concat();
    all(&nums(&c), &nums(b), &|| what.into());
    assert_eq!(a.like.name, zero(b.like.name).unwrap(), "{what}");
    same_spot(&a.at, b.has_at, &b.at, what);
    same_spot(&a.to, b.has_to, &b.to, what);
    same_spot(&a.draws, b.has_draws, &b.draws, what);
    assert_eq!(a.path.len(), b.path.n, "{what}");
    for (p, q) in a.path.iter().zip(b.path.get()) { same_spot(&Some(p.clone()), true, q, what) }
    assert_eq!((a.on.as_deref(), a.bursts.as_deref()), (zero(b.on), zero(b.bursts)), "{what}");
    let mut m = Mem::new();
    assert_eq!(a.names().collect::<Vec<_>>(), unsafe { fx_names(&mut *m, b) }.get().iter().map(|p| zero(*p).unwrap()).collect::<Vec<_>>(), "{what}");
}
/// Whether it was a good one.
fn asks(text: &str, name: &str) -> bool {
    let v: Value = serde_json::from_str(text).unwrap();
    let mut m = Mem::new();
    unsafe {
        let s = star_open(&mut *m, std::ptr::null());
        let (mut j, mut w, mut b): (CJson, JsonWrong, CAsk) = std::mem::zeroed();
        assert!(json_read(&mut *m, text.as_ptr(), text.len(), &mut j, &mut w), "{text}");
        let good = fx_read(s, &j, Text { p: name.as_ptr().cast(), n: name.len() }, &mut b);
        match FxAsk::read(&v, name) {
            Ok(a) => { assert!(good, "{text}: only the C says {}", words((*star_wrong(s)).why)); same_ask(&a, &b, text) }
            Err(e) => { assert!(!good, "{text}: only the Rust says {e}"); assert_eq!(e, words((*star_wrong(s)).why), "{text}") }
        }
        good
    }
}

/// How the numbers of a glow are held against each other: those counted, and how long each took.
#[derive(Default)]
struct Count { numbers: usize, rays: usize, rust: f64, one: f64, eight: f64 }

fn passes(b: &Ball, seed: u32, n: u32) -> Vec<Pass> {
    (0..n).map(|i| {
        let u = |k: u32| luck(seed, i, k);
        let d = if i % 7 == 0 { [[0., 1., 0.], [0., 0., -1.], [-1., 0., 0.]][i as usize / 7 % 3] } else { way(seed, i, 5) };
        let q = way(seed, i, 9).map(|x| x * b.reach * u(0) * if i % 5 == 0 { 1.3 } else { 0.9 });
        let near = [4., 0.7, -0.2, 1.5][i as usize % 4];
        let along: f32 = (0..3).map(|k| q[k] * d[k]).sum();
        // From its nearest place back.
        let mid: V3 = std::array::from_fn(|k| q[k] - d[k] * along);
        let off = (mid[0] * mid[0] + mid[1] * mid[1] + mid[2] * mid[2]).sqrt();
        Pass { o: std::array::from_fn(|k| mid[k] - d[k] * near), d, near, off, far: [f32::MAX, near + 0.02, near + 0.6, near - 0.3, near + 0.95][i as usize % 5] }
    }).collect()
}

fn glow(a: &Glow, c: &CGlow, name: &str, n: &mut Count) {
    assert_eq!((a.lines.len(), a.balls.len(), a.mists.len(), a.fires.len(), a.chars.len()), (c.lines.n, c.balls.n, c.mists.n, c.fires.n, c.chars.n), "{name}");
    all(&[a.cast, a.white, a.soft, a.open], &[c.cast, c.white, c.soft, c.open], &|| format!("{name}: how it lights"));
    for (k, (l, m)) in a.lines.iter().zip(c.lines.get()).enumerate() {
        assert_eq!(l.len(), m.n, "{name}: lines at {k}");
        for (i, (l, m)) in l.iter().zip(m.get()).enumerate() {
            assert_eq!(l.dot, m.dot, "{name}: line {i} at {k}");
            all(&[&l.at.concat()[..], &l.r, &l.c.concat(), &[l.hides]].concat(), &[&m.at.concat()[..], &m.r, &m.c.concat(), &[m.hides]].concat(), &|| format!("{name}: line {i} of {} at {k}", a.lines[k].len()));
            n.numbers += 15;
        }
    }
    for (i, (a, b)) in a.balls.iter().zip(c.balls.get()).enumerate() {
        all(&[&a.at[..], &a.speed, &[a.r, a.reach]].concat(), &[&b.at[..], &b.speed, &[b.r, b.reach]].concat(), &|| format!("{name}: ball {i}"));
        all(&a.glows.concat(), &b.glows.get().concat(), &|| format!("{name}: where ball {i} glows"));
        assert_eq!(a.own.as_ref().is_some_and(|o| o.fire.as_ref().is_some_and(|f| f.smoke)), b.smoke, "{name}: ball {i}");
        for (j, p) in passes(a, 77 + i as u32, 1500).iter().enumerate() {
            let x = (a.paint)(p);
            let mut y = [0f32; 4];
            (b.paint)(b.of, &CPass { o: p.o, d: p.d, near: p.near, off: p.off, far: p.far }, y.as_mut_ptr());
            (0..3).for_each(|k| y[k] *= b.by);
            all(&x, &y, &|| format!("{name}: ball {i}, ray {j} {p:?}"));
            n.numbers += 4;
        }
    }
    for (a, b) in a.mists.iter().zip(c.mists.get()) {
        assert_eq!(a.n, b.n, "{name}");
        all(&[&a.lo[..], &[a.step, a.glow], &a.ramp.concat()].concat(), &[&b.lo[..], &[b.step, b.glow], &b.ramp.concat()].concat(), &|| format!("{name}: its mist"));
        all(&a.heat, b.heat.get(), &|| format!("{name}: the heat of its mist"));
        n.numbers += a.heat.len();
    }
    for (a, b) in a.fires.iter().zip(c.fires.get()) { all(&[a.0, a.1].concat(), &b.concat(), &|| format!("{name}: its fires")); n.numbers += 6 }
    for (a, b) in a.chars.iter().zip(c.chars.get()) {
        assert_eq!(a.seed, b.seed, "{name}");
        all(&[&a.foot[..], &[a.round, a.high, a.block, a.breath, a.by], &a.ramp.concat()].concat(), &[&b.foot[..], &[b.round, b.high, b.block, b.breath, b.by], &b.ramp.concat()].concat(), &|| format!("{name}: how it chars"));
    }
}

extern "C" fn dims(_: *mut c_void, far: f32) -> f32 { (-0.21 * far.min(1e5)).exp() }
extern "C" fn lamp(_: *mut c_void, p: V3f) -> V3f { let p = p.0; V3f([1. + (p[0] * 3.).sin(), 0.4 + 0.2 * p[2].abs(), (p[1] * 5.).cos().abs()]) }

/// All the glows of one picture: what rays find, what is lit, what is aimed for.
fn picture(rust: Vec<Glow>, c: &[CGlow], eye: &Eye, across: u32, threads: u32, name: &str, n: &mut Count) {
    for (a, b) in rust.iter().zip(c) { all(&a.lights(), &unsafe { fx_lights(b) }.0, &|| format!("{name}: all it lights")) }
    let mid = rust.iter().flat_map(|g| g.balls.iter().map(|b| (b.at, b.r * b.reach)).chain(g.lines.iter().flatten().take(1).map(|l| (l.at[0], 0.5))).chain(g.mists.iter().map(|m| (m.lo, 0.5)))).next().unwrap_or(([0.; 3], 1.));
    let first = 2usize;
    let mut lights = vec![relay_art::render::light::Light::ball([0.; 3], 0.1, [1.; 3]); first];
    let mut a = Glows::new(rust, eye, across, &mut lights, 32);
    let mut m = Mem::new();
    let mut flames: List<*const CFlame> = unsafe { std::mem::zeroed() };
    let ce = eyed(eye);
    let b = unsafe { fx_glows(&mut *m, c.as_ptr(), c.len(), &ce, across, first, 32, threads, &mut flames) };
    assert_eq!((a.is_empty(), a.moves(), lights.len() - first), unsafe { (fx_glows_none(b), fx_glows_move(b), flames.n) }, "{name}");
    a.lit(|p| lamp(std::ptr::null_mut(), V3f(p)).0);
    unsafe { fx_lit(b, lamp, std::ptr::null_mut(), threads) };
    lists::told_glows(name, &a, &raw mut *m, b.cast_const().cast());
    for (l, f) in lights[first..].iter().zip(flames.get()) {
        let Shape::Fire(a) = &l.shape else { panic!() };
        flame(a, *f, mid.0, mid.1, name, n);
    }
    let mut odds: Odds = unsafe { std::mem::zeroed() };
    (0..32).for_each(|i| odds.of[i] = luck(4, i as u32, 0));
    for i in 0..3000u32 {
        let u = |k: u32| luck(99, i, k);
        // From the eye through it, from within it, and from anywhere to anywhere.
        let to: V3 = { let w = way(98, i, 0); std::array::from_fn(|k| mid.0[k] + w[k] * mid.1 * 1.4 * u(3)) };
        let (o, d) = match i % 4 { 0 | 1 => { let w = relay_mesh::math::sub(to, eye.at); (eye.at, relay_mesh::math::unit(w)) } 2 => (to, way(97, i, 4)), _ => (std::array::from_fn(|k| to[k] + [0., 1.5, 0.][k]), [[0., -1., 0.], [0., 0., 1.]][i as usize / 4 % 2]) };
        let far = [f32::MAX, 1.7, 40., 0.4][i as usize / 5 % 4];
        let pin = (i % 3 == 0).then(|| (o.map(|x| x + 0.003), relay_mesh::math::unit([d[0] + 0.002, d[1], d[2] - 0.001])));
        let dim: Option<&dyn Fn(f32) -> f32> = if i % 2 == 0 { Some(&|x| dims(std::ptr::null_mut(), x)) } else { None };
        let cdim: Dims = if i % 2 == 0 { Some(dims) } else { None };
        let when = [0.5, 0., 1., u(6)][i as usize / 7 % 4];
        let (x, k) = a.along(o, d, far, when, pin, dim);
        let mut lets = 0f32;
        let cpin = pin.map(|p| CPin { o: p.0, d: p.1 });
        let y = unsafe { fx_along(b, V3f(o), V3f(d), far, when, cpin.as_ref().map_or(std::ptr::null(), |p| p), cdim, std::ptr::null_mut(), &mut lets) }.0;
        all(&[x[0], x[1], x[2], k], &[y[0], y[1], y[2], lets], &|| format!("{name}: along {o:?} {d:?} {far} at {when}"));
        let (x, y) = (a.share(o, d, far, &odds, 0.3 * u(7), dim), unsafe { fx_share(b, V3f(o), V3f(d), far, odds.of.as_ptr(), 0.3 * u(7), cdim, std::ptr::null_mut()) }.0);
        all(&x, &y, &|| format!("{name}: its share of {o:?} {d:?} {far}"));
        n.rays += 1;
    }
}
fn flame(a: &Flame, b: *const CFlame, mid: V3, r: f32, name: &str, n: &mut Count) {
    for i in 0..400u32 {
        let p: V3 = { let w = way(55, i, 0); std::array::from_fn(|k| mid[k] + w[k] * r * 3. * luck(55, i, 3)) };
        let (u, face) = ([luck(56, i, 0), luck(56, i, 1)], way(57, i, 0));
        let mut o: CAim = unsafe { std::mem::zeroed() };
        unsafe {
            all(&[a.worth(p, None), a.worth(p, Some(face)), a.counts(r)], &[flame_worth(b, V3f(p), std::ptr::null()), flame_worth(b, V3f(p), &face), flame_counts(b, r)], &|| format!("{name}: what its flame is worth at {p:?}"));
            let is = flame_aim(b, V3f(p), u.as_ptr(), &mut o);
            match a.aim(p, u) {
                None => assert!(!is, "{name}"),
                Some(x) => { assert!(is && x.sole == o.sole, "{name}"); all(&[&x.way[..], &x.glow, &[x.far, x.pdf, x.deep]].concat(), &[&o.way[..], &o.glow, &[o.far, o.pdf, o.deep]].concat(), &|| format!("{name}: aimed at from {p:?} by {u:?}")) }
            }
        }
        n.numbers += 12;
    }
}

/// One effect in one picture.
struct Case { ask: FxAsk, time: f32, open: f32, here: Vec<Here>, body: Vec<V3>, eye: Eye, across: u32, exposure: f32, film: bool }
fn case(k: &Case, name: &str, n: &mut Count) {
    let now = Now { ask: &k.ask, time: k.time, open: k.open, here: k.here.clone(), body: k.body.clone(), eye: &k.eye, across: k.across, exposure: k.exposure, film: k.film };
    let from = std::time::Instant::now();
    let rust = now.made();
    n.rust += from.elapsed().as_secs_f64();
    let (ask, ce) = (asked(&k.ask), eyed(&k.eye));
    let pasts: Vec<Vec<List<V3>>> = k.here.iter().map(|h| h.past.iter().map(|p| List::of(p)).collect()).collect();
    let here: Vec<CHere> = k.here.iter().zip(&pasts).map(|(h, p)| CHere { at: List::of(&h.at), past: p.as_ptr(), pasts: p.len(), bare: h.bare }).collect();
    for threads in [1, 8] {
        let mut m = Mem::new();
        let cn = CNow { ask: &ask.c, time: k.time, open: k.open, here: here.as_ptr(), moments: here.len(), body: List::of(&k.body), eye: &ce, across: k.across, exposure: k.exposure, film: k.film, threads };
        let from = std::time::Instant::now();
        let c = unsafe { fx_made(&mut *m, &cn) };
        *(if threads == 1 { &mut n.one } else { &mut n.eight }) += from.elapsed().as_secs_f64();
        glow(&rust, &c, &format!("{name}, {threads} threads"), n);
        if k.ask.kind.solid() { solid(&now, &cn, &format!("{name}, {threads} threads"), n) }
        if k.ask.kind.flies() { all(&[relay_art::fx::flying::lens(&k.ask, &k.eye, k.across)], &[unsafe { fx_lens(&ask.c, &ce, k.across) }], &|| format!("{name}: its lens")) }
        picture(vec![rust.clone(), rust.clone()], &[c, c], &k.eye, k.across, threads, name, n);
    }
}

/// Its faces, at one moment and at three.
fn solid(now: &Now, cn: &CNow, name: &str, n: &mut Count) {
    for offs in [vec![0f32], (0..now.here.len()).map(|k| now.off(k)).collect()] {
        let mut m = Mem::new();
        let a = now.solid(&offs);
        let mut b: CSolid = unsafe { std::mem::zeroed() };
        assert_eq!(a.is_some(), unsafe { fx_solid(&mut *m, cn, offs.as_ptr(), offs.len(), &mut b) }, "{name}");
        let Some(a) = a else { continue };
        let t = &a.mats[0];
        all(&[&[t.rough, t.over][..], &t.sheen, &[t.tint as u32 as f32, t.glass], &t.absorb, &t.color].concat(), &[&[b.rough, b.over][..], &[b.sheen; 3], &[b.tint as u32 as f32, b.glass], &b.absorb, &[1.; 3]].concat(), &|| format!("{name}: what it is made of"));
        if t.glass > 0. { all(&[t.ior], &[b.ior], &|| name.into()) }
        assert_eq!(a.meshes.len(), b.meshes.n, "{name}");
        for (x, y) in a.meshes.iter().zip(b.meshes.get()) {
            all(&x.positions.concat(), &y.at.get().concat(), &|| format!("{name}: its places"));
            assert!(x.corner_verts[..] == *y.corners.get() && x.face_offsets[..] == *y.from.get(), "{name}: its faces");
            let g = both::give(x);
            assert_eq!(x.layers.len(), y.layers.n, "{name}");
            for (p, q) in g.m.layers.get().iter().zip(y.layers.get()) {
                assert_eq!((zero(p.name), p.by, p.data.kind, p.data.list.n), (zero(q.name), q.by, q.data.kind, q.data.list.n), "{name}");
                let many = p.data.list.n * [1, 2, 3, 1, 1][p.data.kind as usize];
                let bits = |l: &List<u32>| unsafe { std::slice::from_raw_parts(l.p, many) }.to_vec();
                assert!(bits(&p.data.list) == bits(&q.data.list), "{name}: {:?}", zero(p.name));
                n.numbers += many;
            }
            n.numbers += x.positions.len() * 3;
        }
    }
}

/// Where it is at each moment: going, with where it was before.
fn heres(places: &[V3], moments: usize, goes: V3, past: usize, bare: bool) -> Vec<Here> {
    (0..moments).map(|k| {
        let by = if moments > 1 { k as f32 / (moments - 1) as f32 - 0.5 } else { 0. };
        let at: Vec<V3> = places.iter().map(|p| std::array::from_fn(|j| p[j] + goes[j] * by)).collect();
        let past = (0..past).map(|i| { let a = 0.09 * i as f32; at.iter().enumerate().map(|(e, p)| { let r = 0.2 + e as f32; [p[0] - r * a.sin(), p[1] - goes[1] * a, p[2] + r * (1. - a.cos())] }).collect() }).collect();
        Here { at, past, bare }
    }).collect()
}
fn body() -> Vec<V3> { (0..900).map(|i| { let w = way(12, i, 0); [w[0] * 0.25, w[1] * 0.16, 0.9 + w[2] * 0.85] }).collect() }
fn ask(v: Value) -> FxAsk { FxAsk::read(&v, "It").unwrap() }

fn kinds(which: &[&str]) {
    let mut n = Count::default();
    let mut some = 0;
    for kind in which {
        let (mut left, from) = (0, std::time::Instant::now());
        for i in 0..14u32 {
            let u = |k: u32| luck(31 + kind.len() as u32, i, k);
            let mut v = json!({"kind": kind, "seed": i * 37, "mood": (["alive", "calm", "wild"][i as usize % 3]), "time": 1.37 * i as f32});
            let two = matches!(*kind, "beam" | "lightning" | "stream" | "trail" | "water");
            if i > 2 { v["speed"] = json!(0.3 + 2. * u(0)); v["loop"] = json!(1. + 6. * u(1)); v["glow"] = json!(3. * u(2)); }
            if i % 4 == 3 { v["size"] = json!(0.05 + 1.5 * u(3)); }
            if i % 5 == 4 { v["sparks"] = json!(2.5 * u(4)); v["color"] = json!((["void", "#3080ff", "moon"][i as usize / 5])); }
            let more: &[(&str, f32, f32)] = match *kind { "orb" => &[("wisps", 0., 2.), ("rings", 0., 6.)], "beam" | "stream" => &[("many", 0., 2.), ("twist", -4., 4.), ("bend", -1., 1.)], "lightning" => &[("many", 0., 2.), ("rate", 0.2, 8.), ("bend", -1., 1.)], "ring" => &[("rings", 0., 7.), ("runes", 0., 2.), ("points", 0., 9.)], "trail" => &[("many", 0., 2.)], "leaves" | "petals" | "feathers" | "ash" | "snow" | "rain" | "dust" => &[("many", 0., 2.)], "splash" => &[("rings", 0., 8.)], "water" => &[("twist", -4., 4.), ("bend", -1., 1.)], "flame" => &[("wide", 0.4, 2.5), ("smoke", 0., 2.)], "explosion" => &[("many", 0., 2.), ("smoke", 0., 2.), ("dust", 0., 3.)], "aura" => &[("wisps", 0., 2.), ("rise", 0., 2.)], "shield" => &[("cells", 0., 2.5), ("rings", 0., 6.)], _ => &[] };
            if i > 1 { for (j, (k, lo, hi)) in more.iter().enumerate() { v[*k] = json!(lo + (hi - lo) * u(10 + j as u32)); } }
            if i % 6 == 5 && *kind == "ring" { v["facing"] = json!((["eye", "front"][i as usize / 6 % 2])); }
            if i % 3 == 2 && matches!(*kind, "beam" | "lightning" | "stream") { v["strike"] = json!(false); v["source"] = json!(i % 2 == 0); }
            if *kind == "flame" {
                v["like"] = json!((["candle", "torch", "campfire", "lantern", "brazier"][i as usize % 5]));
                if i > 6 { v["wind"] = json!([2. * u(20) - 1., u(21), 0.2 * u(22)]); }
                if i % 6 == 2 { v["coals"] = json!(0); }
                if i % 3 != 2 { v["smoke"] = json!(0); }
            }
            let flies = matches!(*kind, "leaves" | "petals" | "feathers" | "ash" | "snow" | "rain" | "dust");
            if flies { if i % 5 == 4 { v["color"] = json!((["crow", "#3080ff", "green"][i as usize / 5])); } if i % 4 == 2 { v["wind"] = json!([2. * u(20), -u(21), 0.3]); v["at"] = json!([0, 0, 1]); v["wide"] = json!(0.5 + u(22)); } }
            if *kind == "splash" && i % 5 == 4 || *kind == "water" && i % 5 == 4 { v["color"] = json!("blood"); }
            let a = ask(v);
            let moments = [1, 1, 3, 5][i as usize % 4];
            let places: Vec<V3> = if two { let mut p = vec![[-0.9, 0.1, 1.6], [0.8, -0.2, 0.3 + 1.5 * u(6)]]; if i % 5 == 1 { p.insert(1, [0.1, 0.7, 1.9]); p.push([1., -0.4, -0.2]) } p } else { vec![[0.1, -0.05, 1.]] };
            let c = Case {
                time: 0.61 * i as f32, open: if moments > 1 { 0.02 + 0.05 * u(7) } else { 0. }, here: heres(&places, moments, [0.12, 0.05, -0.03], if *kind == "trail" || *kind == "flame" && i % 3 == 1 { 9 } else { 0 }, i % 2 == 1), body: if *kind == "aura" { body() } else { Vec::new() },
                eye: eye([0.4, -4. + 1.5 * u(8), 1.3 + u(9)], [0., 0., 0.9], i % 7 == 6, if i % 3 == 1 { 0.03 } else { 0. }), across: [200, 480, 96][i as usize % 3], exposure: [1., 0.6, 7.][i as usize / 2 % 3], film: i % 2 == 0, ask: a,
            };
            case(&c, &format!("{kind} {i}"), &mut n);
            left += c.here.len();
        }
        println!("{kind}: {left} moments, {:.1} s", from.elapsed().as_secs_f32());
        some += 14;
    }
    println!("{}; {some} effects, {} million numbers and {} rays alike; made in {:.2} s by the Rust, {:.2} s by the C on one thread, {:.2} s on eight", lists::told(), n.numbers / 1_000_000, n.rays, n.rust, n.one, n.eight);
}

#[test]
fn balls_and_places_from_one_to_another() { kinds(&["orb", "beam", "lightning", "stream"]) }
#[test]
fn rings_shields_and_bodies() { kinds(&["ring", "trail", "shield", "aura"]) }
#[test]
fn flames() { kinds(&["flame"]) }
/// Fires of few places, one of which may give more than all the rest: the part it is in is not halved each time, and there are more than eight in the end.
#[test]
fn fires_that_burn_in_one_place() {
    let (mut n, mut some) = (Count::default(), 0);
    for i in 0..400u32 {
        let u = |k: u32| luck(71, i, k);
        let size = [1 + (u(0) * 7.) as usize, 1 + (u(1) * 5.) as usize, 1 + (u(2) * 12.) as usize];
        let all = size[0] * size[1] * size[2];
        let steep = [0., 1., 3.][i as usize % 3];
        let mut burns: Vec<V3> = (0..all as u32).map(|k| if u(10 + 3 * k) < 0.3 { [0.; 3] } else { let x = (steep * (u(11 + 3 * k) * 2. - 1.)).exp(); [x, x * 0.5, x * 0.1 * u(12 + 3 * k)] }).collect();
        if i % 2 == 0 { let k = [0, all - 1, (u(3) * all as f32) as usize % all][i as usize / 2 % 3]; burns[k] = [all as f32 * 9.; 3] }
        let (lo, wide) = ([u(4), u(5), u(6)], 0.02 + 0.1 * u(7));
        let mut m = Mem::new();
        let c = unsafe { flame_new(&mut *m, V3f(lo), wide, size.as_ptr(), List::of(&burns)) };
        let Some(a) = Flame::new(lo, wide, size, &burns) else { assert!(c.is_null(), "{i}"); continue };
        assert!(!c.is_null(), "{i}");
        flame(&a, c, lo, 1., &format!("fire {i} of {size:?}"), &mut n);
        some += 1;
    }
    println!("{some} fires, {} numbers", n.numbers);
}
#[test]
fn what_blows_up() { kinds(&["explosion"]) }
#[test]
fn what_the_wind_carries() { kinds(&["leaves", "petals", "feathers", "ash", "snow", "rain", "dust"]) }
/// So far off that no number of cubes says where: the Rust looks at the last one there is a number for and is done. The C is to be done too.
#[test]
fn the_wind_at_the_end_of_the_numbers() {
    let mut n = Count::default();
    for (i, kind) in ["leaves", "petals", "feathers", "ash", "snow", "rain", "dust"].iter().enumerate() {
        for far in [[1e13f32, 0., 1.], [0., -1e13, 1.], [1e14, 1e14, 1e14], [-1e13, 1e14, -1e13]] {
            let a = ask(json!({"kind": kind, "seed": i, "at": far, "many": 0.2, "wide": 0.5}));
            let c = Case { time: 0.4, open: 0., here: heres(&[far], 1, [0.; 3], 0, false), body: Vec::new(), eye: eye([0.4, -4., 1.3], [0., 0., 0.9], false, 0.), across: 96, exposure: 1., film: false, ask: a };
            case(&c, &format!("{kind} at {far:?}"), &mut n);
        }
    }
}
#[test]
fn water_in_the_air() { kinds(&["splash", "water"]) }

#[test]
fn what_is_asked_for() {
    let (mut good, mut bad) = (0, 0);
    let mut one = |text: String, name: &str| if asks(&text, name) { good += 1 } else { bad += 1 };
    let names = ["orb", "beam", "lightning", "stream", "ring", "trail", "aura", "shield", "flame", "leaves", "petals", "feathers", "ash", "snow", "rain", "dust", "splash", "water", "explosion", "Orb", "flames", "", "zzzzz", "leafs"];
    let keys = ["size", "color", "core", "edge", "mood", "glow", "light", "speed", "loop", "seed", "time", "sparks", "at", "off", "to", "path", "many", "twist", "bend", "strike", "source", "rate", "facing", "rings", "runes", "points", "on", "seconds", "wisps", "rise", "cells", "like", "wide", "wind", "smoke", "coals", "dust", "bursts", "draws", "sise", "colour", "position", "metallic", "x"];
    let values = ["1", "0", "2.5", "-1", "0.3", "1e9", "4", "7", "12", "13", "1e-7", "0.1234567", "\"fire\"", "\"blood\"", "\"blod\"", "\"#ff8800\"", "\"#f80\"", "\"#+f800a\"", "\"#gg0000\"", "\"\"", "\"autumn\"", "\"wild\"", "\"calm\"", "\"torch\"", "\"campfire\"", "\"brasier\"", "\"eye\"", "\"up\"", "\"hand_r\"", "\"hand_r^0,0,.15\"", "\"hand_r^ 1 , -2e1,\\u2003inf \"", "\"hand_r^1,2\"", "\"a^b^1,2,3\"", "\"h\\u00e4nd\\n\\\"q\"",
        "[0, 0, 1]", "[1, 2.5, -3]", "[0.1, 0.2, 0.3]", "[0, 0, 0]", "[-0.0, 0, 0]", "[1, 2]", "[100, 0, 0]", "[[0, 0, 1], \"hand_r\"]", "[[0, 0, 1], \"hand_r\", [1, 2, 3]]", "[[0, 0, 1]]", "[]", "[[0, 0], 1]", "true", "false", "null", "{\"a\": [1, null, \"b\"]}", "[1, 2, \"x\"]", "1e40", "123456789.125"];
    for k in names { one(format!("{{\"kind\": {k:?}}}"), "It"); one(format!("{{\"kind\": {k:?}, \"at\": [0, 0, 2], \"to\": [1, 0, 0.1]}}"), ""); }
    for t in ["{}", "[]", "null", "3", "\"orb\"", "{\"kind\": 3}", "{\"kind\": null}"] { one(t.into(), "It"); one(t.into(), "") }
    for k in &names[..19] { for key in keys { for v in values { one(format!("{{\"kind\": {k:?}, {key:?}: {v}}}"), "The \"One\"") } } }
    for i in 0..60_000u32 {
        let u = |k: u32, n: usize| (luck(5, i, k) * n as f32) as usize;
        let mut t = format!("{{\"kind\": {:?}", names[u(0, 19)]);
        let mut had = Vec::new();
        for j in 0..1 + u(1, 5) as u32 { let key = keys[u(10 + j, 39)]; if had.contains(&key) { continue } had.push(key); t += &format!(", {key:?}: {}", values[u(20 + j, values.len())]); }
        one(t + "}", if i % 2 == 0 { "It" } else { "" });
    }
    println!("{good} effects read alike, {bad} refused in the same words");
    let mut lists = 0;
    for t in ["false", "true", "null", "\"Orb\"", "[\"Orb\", {\"kind\": \"orb\"}]", "[\"Orb\", 3]", "{\"kind\": \"flame\"}", "[{\"kind\": \"flam\"}]", "[]"].map(String::from).into_iter().chain([24, 25].map(|n| serde_json::to_string(&vec!["Orb"; n]).unwrap())) {
        let v: Value = serde_json::from_str(&t).unwrap();
        let mut m = Mem::new();
        unsafe {
            let s = star_open(&mut *m, std::ptr::null());
            let (mut j, mut w, mut b): (CJson, JsonWrong, List<CSaid>) = std::mem::zeroed();
            assert!(json_read(&mut *m, t.as_ptr(), t.len(), &mut j, &mut w));
            let good = fx_read_all(s, &j, &mut b);
            match FxAsk::all(Some(&v)) {
                Err(e) => { assert!(!good); assert_eq!(e, words((*star_wrong(s)).why)) }
                Ok(a) => { assert!(good && a.len() == b.n, "{t}"); for (a, b) in a.iter().zip(b.get()) { match a { relay_art::fx::Said::Named(n) => assert!(b.named && words(b.name) == n), relay_art::fx::Said::Here(a) => { assert!(!b.named); same_ask(a, &b.ask, &t) } } } }
            }
        }
        lists += 1;
    }
    println!("{lists} lists of them");
}

fn told(make: unsafe extern "C" fn(*mut JsonOut, *const CAsk), a: &CAsk) -> String {
    let mut m = Mem::new();
    let mut o: JsonOut = unsafe { std::mem::zeroed() };
    (o.m, o.first) = (&mut *m, true);
    unsafe { make(&mut o, a) };
    String::from_utf8(o.to.get().to_vec()).unwrap()
}
extern "C" fn as_byte(_: *mut c_void, k: usize, x: f32) -> u8 { (((x.max(0.) / [5., 3., 0.6, 0.8][k]).sqrt()).clamp(0., 1.) * 255. + 0.5) as u8 }
fn bytes(a: &[u8], b: &[u8], what: &str) { assert_eq!(a.len(), b.len(), "{what}"); assert!(a == b, "{what}: byte {:?} of {}", (0..a.len()).find(|i| a[*i] != b[*i]), a.len()) }

#[test]
fn films_and_what_a_game_is_told() {
    use relay_art::fx::{blast, flame, flying, water};
    let mut sum = 0;
    let straight = Eye { at: [0., -4., 0.], right: [1., 0., 0.], up: [0., 0., 1.], back: [0., -1., 0.], half: [0.5; 2], off: [0.; 2], flat: true, lens: 0., focus: 4., goes: None };
    for v in [json!({"kind": "flame"}), json!({"kind": "flame", "like": "lantern", "seed": 9, "wide": 1.4}), json!({"kind": "flame", "like": "campfire", "size": 0.5})] {
        let a = ask(v);
        let a = FxAsk { ramp: [[1., 0., 0.], [0., 1., 0.], [0., 0., 1.]], round: 4., ..a };
        let was = std::time::Instant::now();
        let (r, c) = (flame::film(&a, &straight, |k, x| as_byte(std::ptr::null_mut(), k, x)), asked(&a));
        print!("a {}'s film: {:.1} s by the Rust", a.like.name, was.elapsed().as_secs_f32());
        for t in [1, 8] { let (was, mut m) = (std::time::Instant::now(), Mem::new()); bytes(&r, unsafe { fx_flame_film(&mut *m, &c.c, &eyed(&straight), as_byte, std::ptr::null_mut(), t) }.get(), "a flame's film"); sum += r.len(); print!(", {:.1} s by the C on {t}", was.elapsed().as_secs_f32()) }
        println!();
    }
    for (i, v) in [json!({"kind": "explosion", "bursts": "SM_Drum"}), json!({"kind": "explosion", "dust": 0, "size": 7, "smoke": 0.4, "color": "arcane", "wind": [1, -20, 0], "at": "Drum^0,0,1"}), json!({"kind": "explosion", "speed": 0.01, "size": 0.2, "bursts": "Big_Drum", "at": [1, 2, 3]})].into_iter().enumerate() {
        let a = ask(v);
        let c = asked(&a);
        assert_eq!(serde_json::to_string(&blast::told(&a)).unwrap(), told(fx_blast_told, &c.c));
        same_ask(&blast::embers(&a), &unsafe { fx_blast_embers(&c.c) }, "embers");
        for k in 0..200 { let t = k as f32 * 0.17 - 3.; all(&[blast::when(&a, t)], &[unsafe { fx_blast_when(&c.c, t) }], &|| "when".into()); all(&blast::smoke(k), &unsafe { fx_blast_smoke(k) }.0, &|| "smoke".into()) }
        for of in ["SM_Drum", "SK_A_B", "S_x", "M_", "Tin_Can", "Can", "_x"] { let mut m = Mem::new(); assert_eq!(blast::shards(of), unsafe { fx_blast_shards(&mut *m, CString::new(of).unwrap().as_ptr()) }.get().iter().map(|p| zero(*p).unwrap()).collect::<Vec<_>>()) }
        if i > 0 { continue }
        let was = std::time::Instant::now();
        let r = blast::film(&a);
        print!("an explosion's film: {:.1} s by the Rust", was.elapsed().as_secs_f32());
        let was = std::time::Instant::now();
        let mut m = Mem::new();
        let mut o: [List<u8>; 3] = unsafe { std::mem::zeroed() };
        unsafe { fx_blast_film(&mut *m, &c.c, 2, &mut o) };
        println!(", {:.1} s by the C on 2", was.elapsed().as_secs_f32());
        for k in 0..3 { bytes(&r[k], o[k].get(), "an explosion's film"); sum += r[k].len() }
    }
    for kind in ["leaves", "petals", "feathers", "ash", "snow", "rain", "dust"] {
        for v in [json!({"kind": kind}), json!({"kind": kind, "mood": "wild", "wind": [1, 2, 3], "color": "#80c0ff"})] {
            let a = ask(v);
            let c = asked(&a);
            assert_eq!(serde_json::to_string(&flying::told(&a)).unwrap(), told(fx_flying_told, &c.c));
            for side in [1024, 250] { let (mut m, r) = (Mem::new(), flying::shapes(&a, side)); bytes(&r, unsafe { fx_flying_shapes(&mut *m, &c.c, side) }.get(), kind); sum += r.len() }
        }
    }
    for v in [json!({"kind": "splash"}), json!({"kind": "splash", "size": 2, "seed": 77, "speed": 3, "rings": 0})] {
        let a = ask(v);
        let (r, c) = (water::film(&a), asked(&a));
        assert_eq!(serde_json::to_string(&water::told(&a)).unwrap(), told(fx_water_told, &c.c));
        for t in [1, 8] { let mut m = Mem::new(); bytes(&r, unsafe { fx_water_film(&mut *m, &c.c, t) }.get(), "a splash's film"); sum += r.len() }
    }
    println!("{} million bytes of films alike", sum / 1_000_000);
}

type Kept = std::collections::HashMap<String, Vec<u8>>;
extern "C" fn had(of: *mut c_void, what: Text, m: *mut Mem, out: *mut List<u8>) -> bool {
    let Some(v) = unsafe { &*of.cast::<Kept>() }.get(words(what)) else { return false };
    let mut cap = 0;
    unsafe { let p: *mut u8 = mem_grow(m, std::ptr::null_mut(), &mut cap, v.len(), 1).cast(); p.copy_from(v.as_ptr(), v.len()); *out = List { p, n: v.len(), cap } };
    true
}
extern "C" fn keep(of: *mut c_void, what: Text, p: *const u8, n: usize) { unsafe { &mut *of.cast::<Kept>() }.insert(words(what).to_string(), unsafe { std::slice::from_raw_parts(p, n) }.to_vec()); }
/// What it takes to a game: every letter of the numbers and every byte of the files.
fn written(v: Value, name: &str, kept: Option<&mut Kept>, threads: u32) -> usize {
    let what = format!("{v} on {threads}");
    let a = FxAsk::read(&v, name).unwrap();
    let c = asked(&a);
    let was = std::time::Instant::now();
    let (facts, files) = relay_art::fx::maps::written(&a);
    let rust = was.elapsed().as_secs_f32();
    let mut m = Mem::new();
    let mut o: JsonOut = unsafe { std::mem::zeroed() };
    (o.m, o.first) = (&mut *m, true);
    let mut out: List<CPicture> = unsafe { std::mem::zeroed() };
    let mut two = 1;
    let k = kept.map(|k| { two = 2; CKeep { of: (k as *mut Kept).cast(), had, put: keep } });
    let mut sum = 0;
    for _ in 0..two {
        let was = std::time::Instant::now();
        (o.to.n, o.first, o.keyed, out.n) = (0, true, false, 0);
        unsafe { fx_written(&mut *m, &c.c, k.as_ref().map_or(std::ptr::null(), |k| k), threads, &mut o, &mut out) };
        println!("{what}: {rust:.2} s by the Rust, {:.2} s by the C, {} files", was.elapsed().as_secs_f32(), out.n);
        assert_eq!(serde_json::to_string(&facts).unwrap(), std::str::from_utf8(o.to.get()).unwrap(), "{what}");
        assert_eq!(files.iter().map(|f| f.0.as_str()).collect::<Vec<_>>(), out.get().iter().map(|p| zero(p.name).unwrap()).collect::<Vec<_>>(), "{what}");
        for (f, p) in files.iter().zip(out.get()) { bytes(&f.1, p.png.get(), &format!("{what}: {}", f.0)); sum += f.1.len() }
    }
    sum
}
#[test]
fn what_a_game_gets() {
    let mut sum = 0;
    let mut kept = Kept::new();
    let kinds = ["orb", "beam", "lightning", "stream", "ring", "trail", "aura", "shield", "flame", "leaves", "petals", "feathers", "ash", "snow", "rain", "dust", "splash", "water"];
    let only = std::env::var("ONLY").unwrap_or_default();
    for (i, k) in kinds.iter().enumerate().filter(|(_, k)| only.is_empty() || only.split(',').any(|o| o == **k)) {
        let now = std::time::Instant::now();
        sum += written(json!({"kind": k}), "SM_It", (i % 2 == 0).then_some(&mut kept), if i % 3 == 0 { 1 } else { 8 });
        let mut v = json!({"kind": k, "seed": 40 + i, "mood": "wild", "color": "arcane"});
        for (o, x) in match *k {
            "orb" => vec![("at", json!([0, 0, 2])), ("draws", json!([1, 0, 0.123456])), ("sparks", json!(4))],
            "beam" | "stream" | "water" => vec![("path", json!([[0, 0, 2], [1, 0.3, 1], [2, 0, 1.7]])), ("sparks", json!(4)), ("speed", json!(0.1))],
            "lightning" => vec![("at", json!([0, 0, 2])), ("to", json!([1.5, 0, 0])), ("bend", json!(0.3)), ("rate", json!(16))],
            "ring" => vec![("facing", json!("eye")), ("rings", json!(5)), ("runes", json!(0.3)), ("points", json!(7))],
            "trail" => vec![("at", json!([0, 0, 1])), ("to", json!([0, 0, 2.2])), ("seconds", json!(0.4))],
            "aura" => vec![("wisps", json!(4)), ("on", json!("SM_Statue"))],
            "shield" => vec![("cells", json!(0)), ("at", json!("hand_r^0,0,.1"))],
            "flame" => vec![("like", json!("lantern")), ("smoke", json!(0.5))],
            "splash" => vec![("size", json!(2)), ("rings", json!(0))],
            _ => vec![("at", json!([0, 0, 1])), ("wide", json!(2.5)), ("many", json!(4)), ("wind", json!([1, 2, 0]))],
        } { v[o] = x }
        // What the wind carries has colours of its own, and some kinds have no mood.
        for o in ["color", "mood"] { if FxAsk::read(&v, "It").is_err() { v.as_object_mut().unwrap().remove(o); } }
        sum += written(v, "It's \"é\"", None, 8);
        println!("{k}: {:.0?}", now.elapsed());
    }
    println!("{} million bytes of files alike", sum / 1_000_000);
}
#[test]
fn what_a_game_gets_of_a_torn_fire() {
    let mut kept = Kept::new();
    let mut sum = written(json!({"kind": "flame", "like": "torch", "smoke": 1}), "Lit", Some(&mut kept), 2);
    sum += written(json!({"kind": "flame", "like": "campfire", "mood": "calm", "wide": 1.3, "coals": 0}), "S_Fire", None, 2);
    println!("{} million bytes of files alike", sum / 1_000_000);
}
#[test]
fn what_a_game_gets_of_an_explosion() {
    let mut kept = Kept::new();
    let sum = written(json!({"kind": "explosion", "bursts": "SM_Drum", "seed": 3}), "Bang", Some(&mut kept), 2) + written(json!({"kind": "explosion", "dust": 0, "size": 7}), "Bang", None, 2);
    println!("{} million bytes of files alike", sum / 1_000_000);
}
unsafe extern "C" fn said(o: *mut JsonOut, a: *const CAsk) { unsafe { json_open(o, b'{' as c_char); fx_put_said(o, a); json_close(o, b'}' as c_char) } }
#[test]
fn what_it_costs() {
    let (mut n, mut found) = (0, 0);
    for k in ["orb", "beam", "lightning", "stream", "ring", "trail", "aura", "shield", "flame", "leaves", "petals", "feathers", "ash", "snow", "rain", "dust", "splash", "water", "explosion"] {
        for i in 0..400u32 {
            let mut a = ask(json!({"kind": k}));
            let u = |k: u32| luck(77, i, k);
            for (j, x) in [&mut a.speed, &mut a.wisps, &mut a.sparks, &mut a.rate, &mut a.seconds, &mut a.many, &mut a.dust, &mut a.size, &mut a.smoke, &mut a.round].into_iter().enumerate() { if u(j as u32) < 0.6 { *x *= 6. * u(20 + j as u32) * u(40 + j as u32) } }
            if i % 9 == 0 { a.sparks *= 3000. }
            let r = serde_json::to_string(&relay_art::fx::look::said(&a)).unwrap();
            found += r.contains("findings") as u32;
            let c = asked(&a);
            assert_eq!(r, told(said, &c.c), "{a:?}");
            n += 1;
        }
    }
    println!("{n} costs alike, {found} of them with something to say");
}
#[test]
fn where_a_fire_sits() {
    let (mut n, mut tops) = (0, 0);
    let names = ["Log", "Stone", "SM_Fire", "linen rag", "iron", "Bark^", ""];
    for i in 0..300u32 {
        let u = |k: u32| luck(91, i, k);
        let mut mesh = relay_mesh::Mesh::default();
        let blocks = 1 + (u(0) * 7.) as u32;
        for b in 0..blocks {
            let v = |k: u32| u(100 + b * 10 + k);
            let (at, r) = ([v(0) - 0.5, v(1) - 0.5, v(2) * 0.6], [0.02 + 0.3 * v(3) * v(4), 0.02 + 0.2 * v(5), 0.02 + 0.2 * v(6)]);
            let p = (0..8).map(|i| std::array::from_fn(|k| at[k] + if i >> k & 1 == 0 { -r[k] } else { r[k] })).collect();
            let m = relay_mesh::Mesh::from_faces(p, &[&[0, 2, 3, 1], &[4, 5, 7, 6], &[0, 1, 5, 4], &[2, 6, 7, 3], &[0, 4, 6, 2], &[1, 3, 7, 5]]);
            mesh.append(&if i % 3 == 0 { m } else { m.triangulate() });
        }
        let faces = mesh.faces();
        let mats: Vec<String> = (0..1 + (u(1) * 4.) as usize).map(|k| names[(u(10 + k as u32) * 7.) as usize].to_string()).collect();
        let slot: Vec<u32> = (0..faces - (i % 5 == 0) as usize * 3).map(|f| (luck(92, i, f as u32 / 6) * (mats.len() as f32 + 0.3)) as u32).collect();
        let v = json!({"kind": if i % 11 == 0 { "orb" } else { "flame" }, "at": (["SM_Fire", "Log", "SM_Fire^0,0,0.1", "linen rag"])[i as usize % 4], "size": 0.2 + 1.5 * u(2), "seed": i});
        let mut a = ask(v);
        if i % 11 != 0 { a = ask(json!({"kind": "flame", "at": (["SM_Fire", "Log", "SM_Fire^0,0,0.1", "linen rag"])[i as usize % 4], "size": 0.2 + 1.5 * u(2), "seed": i, "like": (["campfire", "torch", "brazier", "candle"])[(u(3) * 3.3) as usize]})) }
        let c = asked(&a);
        let r = relay_art::fx::seats::seats(&a, [("SM_Other", &mesh, vec!["Stone".to_string()], vec![0; faces]), ("SM_Fire", &mesh, mats.clone(), slot.clone())].into_iter());
        let g = both::give(&mesh);
        let of = |s: &str| Text { p: s.as_ptr().cast(), n: s.len() };
        let (one, all) = ([of("Stone")], mats.iter().map(|m| of(m)).collect::<Vec<_>>());
        let zeros = vec![0u32; faces];
        let things = [CThing { name: of("SM_Other"), mesh: &g.m, mats: one.as_ptr(), mats_n: 1, slot: zeros.as_ptr(), slot_n: faces }, CThing { name: of("SM_Fire"), mesh: &g.m, mats: all.as_ptr(), mats_n: all.len(), slot: slot.as_ptr(), slot_n: slot.len() }];
        let mut m = Mem::new();
        let b = unsafe { fx_seats(&mut *m, &c.c, things.as_ptr(), 2) };
        assert_eq!(r.len(), b.n, "{i}");
        for (x, y) in r.iter().zip(b.get()) { all_(&x.concat(), &y.concat(), &format!("{i}")) }
        n += r.len();
        let points: Vec<V3> = mesh.corner_verts.iter().map(|v| mesh.positions[*v as usize]).collect();
        for k in [0, 3, points.len()] {
            let (mut top, mut reach) = ([0.; 3], 0.);
            let is = unsafe { fx_top(points.as_ptr(), k, &mut top, &mut reach) };
            match relay_art::render::draw::top(&points[..k]) { None => assert!(!is), Some((t, r)) => { assert!(is); all_(&t, &top, "a top"); all_(&[r.unwrap()], &[reach], "how far it reaches"); tops += 1 } }
        }
    }
    println!("{n} seats and {tops} tops alike");
}
fn all_(a: &[f32], b: &[f32], what: &str) { all(a, b, &|| what.into()) }

/// Each effect that the repository's own texts ask for (its recipes, its docs, its tests and its specs), as a picture has it.
#[test]
fn effects_of_the_repository() {
    use relay_art::fx::Kind;
    fn walk(d: &std::path::Path, out: &mut Vec<std::path::PathBuf>) { for f in std::fs::read_dir(d).unwrap().flatten() { let p = f.path(); if p.is_dir() { walk(&p, out) } else if p.extension().is_some_and(|e| e == "rs" || e == "star") && !p.file_name().unwrap().to_string_lossy().starts_with("c_") { out.push(p) } } }
    let mut files = vec!["../../docs/ART.md".into()];
    for d in ["recipes", "src", "tests"] { walk(d.as_ref(), &mut files) }
    let mut asked = std::collections::BTreeSet::new();
    for f in files {
        let t = std::fs::read_to_string(&f).unwrap();
        for (i, _) in t.match_indices("{\"kind\"") {
            let mut deep = 0;
            let Some(n) = t[i..].char_indices().find_map(|(k, c)| { deep += (c == '{') as i32 - (c == '}') as i32; (deep == 0).then_some(k + 1) }) else { continue };
            let said = t[i..i + n].split_whitespace().collect::<Vec<_>>().join(" ");
            if serde_json::from_str::<Value>(&said).is_ok_and(|v| v["kind"].is_string()) { asked.insert(said); }
        }
    }
    let (mut n, mut all, mut wrong) = (Count::default(), 0, 0);
    for (i, t) in asked.iter().enumerate() {
        if !asks(t, "It") { wrong += 1; continue }
        let a = FxAsk::read(&serde_json::from_str(t).unwrap(), "It").unwrap();
        let places = if matches!(a.kind, Kind::Beam | Kind::Lightning | Kind::Stream | Kind::Trail | Kind::Water) { vec![[-0.9, 0.1, 1.6], [0.8, -0.2, 0.6]] } else { vec![[0.1, -0.05, 1.]] };
        let trail = matches!(a.kind, Kind::Trail);
        let body = if matches!(a.kind, Kind::Aura) { (0..90).map(|i| way(3, i, 1).map(|x| x * 0.5)).collect() } else { vec![] };
        case(&Case { time: a.time, open: 0., here: heres(&places, 1, [0.; 3], if trail { 9 } else { 0 }, false), body, eye: eye([0.4, -4., 1.9], [0., 0., 0.9], false, 0.), across: 480, exposure: 1., film: i % 2 == 0, ask: a }, t, &mut n);
        all += 1;
    }
    println!("{}; {all} effects of the repository, {} numbers and {} rays alike; {wrong} more refused in the same words", lists::told(), n.numbers, n.rays);
    assert!(all > 20);
}

#[repr(C)] #[derive(Clone, Copy)] struct CMade { color: V3, rough: f32, metal: f32, glow: V3, n: V3, dull: f32 }
#[repr(C)] #[derive(Clone, Copy)] struct MayF { is: bool, x: f32 }
#[repr(C)] #[derive(Clone, Copy)] struct MayV { is: bool, at: V3 }
#[repr(C)] #[derive(Clone, Copy)]
struct CSmokeAsk { from: CSpot, kind: *const c_char, size: MayF, much: f32, color: MayV, burns: bool, fire: [V3; 2], glow: f32, wind: [f32; 2], time: MayF, seed: u32, solid: bool, round: MayF, pace: f32, comes: f32 }
extern "C" {
    fn fx_char_on(c: *const CChar, at: V3f, n: V3f, of: u32, color: V3f, rough: f32, metal: f32, whole: bool, out: *mut CMade) -> bool;
    fn fx_of_name(name: Text) -> u32;
    fn fx_tiles(out: *mut [u64; 4]);
    fn fx_of_tile(t: *const [u64; 4], n: u8) -> u32;
    fn fx_blast_cloud(a: *const CAsk, under: V3f) -> CSmokeAsk;
}
#[test]
fn what_a_fire_does_to_things() {
    use relay_art::fx::char::{self, Char, Stuff};
    let mut t = [0u64; 4];
    unsafe { fx_tiles(&mut t) };
    assert_eq!(t, char::tiles());
    for n in 0..=255u8 { assert_eq!(char::of_tile(n) as u32, unsafe { fx_of_tile(&t, n) }, "tile {n}") }
    let names = ["Iron", "WROUGHT IRON", "steel_dark", "Golden Oak", "oak", "Bark^", "Log", "linen rag", "Silver", "silverware", "Wolle", "Stein", "", "É", "Straw", "wool", "canvas", "rope", "Timber", "Plank", "Wood_7c2a24", "Leather", "paper", "İron", "ſilver", "brasS", "bronze age", "SM_Twig", "cloth", "Fabric"];
    for n in names { assert_eq!(char::of_name(n) as u32, unsafe { fx_of_name(Text { p: n.as_ptr().cast(), n: n.len() }) }, "{n}") }
    let (mut n, mut met) = (0, 0);
    for i in 0..400u32 {
        let u = |k: u32| luck(61, i, k);
        let c = Char { foot: [u(0) - 0.5, u(1) - 0.5, u(2) * 0.4], round: 0.05 + u(3), high: 0.1 + 2. * u(4), block: 0.01 + 0.1 * u(5), seed: if i % 5 == 0 { u32::MAX - i } else { i * 77 }, breath: u(6), ramp: [0, 1, 2].map(|k| [u(10 + k), u(13 + k), u(16 + k)]), by: 3. * u(7) };
        let q = CChar { foot: c.foot, round: c.round, high: c.high, block: c.block, seed: c.seed, breath: c.breath, ramp: c.ramp, by: c.by };
        for j in 0..2500u32 {
            let v = |k: u32| luck(i ^ 0x5151, j, k);
            let at = [c.foot[0] + (v(0) - 0.5) * 5. * c.round, c.foot[1] + (v(1) - 0.5) * 5. * c.round, c.foot[2] + (v(2) * 2.6 - 1.2) * if j % 2 == 0 { c.high } else { c.round }];
            let (w, of, whole) = (if j % 7 == 0 { [0., 0., 1.] } else { way(i, j, 3) }, j as usize % 4, j % 5 == 0);
            let (color, rough, metal) = ([v(4), v(5), v(6)], v(7), if j % 3 == 0 { 0. } else { v(8) });
            let r = c.on(at, w, [Stuff::Other, Stuff::Wood, Stuff::Cloth, Stuff::Metal][of], color, rough, metal, whole);
            let mut m = CMade { color: [0.; 3], rough: 0., metal: 0., glow: [0.; 3], n: [0.; 3], dull: 0. };
            let is = unsafe { fx_char_on(&q, V3f(at), V3f(w), of as u32, V3f(color), rough, metal, whole, &mut m) };
            assert_eq!(r.is_some(), is, "{c:?} at {at:?}");
            n += 1;
            let Some(r) = r else { continue };
            met += 1;
            let b = |c: V3, r: f32, m: f32, g: V3, n: V3, d: f32| [c, [r, m, d], g, n].concat().iter().map(|x| x.to_bits()).collect::<Vec<_>>();
            assert_eq!(b(r.color, r.rough, r.metal, r.glow, r.n, r.dull), b(m.color, m.rough, m.metal, m.glow, m.n, m.dull), "{c:?} at {at:?} facing {w:?}, {of} {color:?} {rough} {metal} {whole}");
        }
    }
    println!("{n} places at a fire, {met} of them charred by it, alike");
}
#[test]
fn an_explosions_cloud() {
    for i in 0..500u32 {
        let u = |k: u32| luck(62, i, k);
        let mut v = json!({"kind": "explosion", "size": 0.2 + 5. * u(0), "seed": i, "smoke": 2. * u(1), "wind": [3. * u(2) - 1., 2. * u(3) - 1., 0], "time": 4. * u(4), "glow": 3. * u(5)});
        if i % 3 == 0 { v["at"] = json!([u(6), u(7), u(8)]) }
        if i % 3 == 1 { v["at"] = json!("SM_Drum^0,0,.1") }
        if i % 4 == 0 { v["dust"] = json!(0) }
        if i % 5 == 0 { v["color"] = json!("arcane") }
        let a = ask(v);
        let (r, c, under) = (relay_art::fx::blast::cloud(&a, [0.1, 0.2, u(9)]), asked(&a), [0.1, 0.2, u(9)]);
        let q = unsafe { fx_blast_cloud(&c.c, V3f(under)) };
        let (of, at) = match &r.from { Spot::At(p) => (None, *p), Spot::Of(n, p) => (Some(n.as_str()), *p) };
        assert_eq!((of, zero(q.from.of), r.kind.as_str()), (zero(q.from.of), of, zero(q.kind).unwrap()), "{a:?}");
        let b = |x: &[f32]| x.iter().map(|x| x.to_bits()).collect::<Vec<_>>();
        let o = |x: Option<f32>| [x.is_some() as u32 as f32, x.unwrap_or(0.)];
        let m = |x: MayF| o(x.is.then_some(x.x));
        assert_eq!(b(&[&at[..], &o(r.size), &[r.much, r.glow, r.pace, r.comes], &r.wind, &o(r.time), &o(r.round), &r.fire.unwrap().concat()].concat()), b(&[&q.from.at[..], &m(q.size), &[q.much, q.glow, q.pace, q.comes], &q.wind, &m(q.time), &m(q.round), &q.fire.concat()].concat()), "{a:?}");
        assert_eq!((r.seed, r.solid, r.color.is_some(), r.fire.is_some()), (q.seed, q.solid, q.color.is, q.burns));
    }
}

#[repr(C)] #[derive(Clone, Copy)]
struct CSheet { kind: Text, size: u32, frames: u32, cols: u32, fps: f32, looped: bool, color: V3, fire: [V3; 2], glow: f32, thick: f32, wind: f32, seed: u32, pace: f32, sixway: bool, vectors: bool, normal: bool, video: bool }
extern "C" { fn effect_read(s: *mut Star, v: *const CJson, ask: *mut CSheet, out: *mut Text) -> bool; }
#[test]
fn how_sheets_are_asked_for() {
    use relay_art::effect::Ask;
    let (mut good, mut bad) = (0, 0);
    let mut one = |t: String| {
        let v: Value = serde_json::from_str(&t).unwrap();
        let mut m = Mem::new();
        unsafe {
            let s = star_open(&mut *m, std::ptr::null());
            let (mut j, mut w, mut b, mut to): (CJson, JsonWrong, CSheet, Text) = std::mem::zeroed();
            assert!(json_read(&mut *m, t.as_ptr(), t.len(), &mut j, &mut w), "{t}");
            let is = effect_read(s, &j, &mut b, &mut to);
            match Ask::read(&v) {
                Err(e) => { assert!(!is, "{t}: only the Rust says {e}"); assert_eq!(e, words((*star_wrong(s)).why), "{t}"); bad += 1 }
                Ok(a) => {
                    assert!(is, "{t}: only the C says {}", words((*star_wrong(s)).why));
                    let f = |c: V3, f: [V3; 2], x: [f32; 5]| [&c[..], &f.concat(), &x].concat().iter().map(|x| x.to_bits()).collect::<Vec<_>>();
                    assert_eq!((a.kind.as_str(), a.out.as_str(), a.size, a.frames, a.cols.unwrap_or(0), a.looped, a.seed), (words(b.kind), words(to), b.size, b.frames, b.cols, b.looped, b.seed), "{t}");
                    assert_eq!((a.sixway, a.vectors, a.normal, a.video), (b.sixway, b.vectors, b.normal, b.video), "{t}");
                    assert_eq!(f(a.color, a.fire, [a.fps, a.glow, a.thick, a.wind, a.pace]), f(b.color, b.fire, [b.fps, b.glow, b.thick, b.wind, b.pace]), "{t}");
                    good += 1
                }
            }
        }
    };
    let kinds = ["smoke", "fire", "torch", "explosion", "blast", "magic", "dust", "steam", "incense", "chimney", "Smoke", "smok", "", "x\"y", "é"];
    let keys = ["size", "frames", "cols", "fps", "loop", "color", "fire", "glow", "thick", "wind", "seed", "speed", "sixway", "vectors", "normal", "out", "video", "colour", "kind"];
    let values = ["1", "0", "-1", "8", "7", "64", "0.5", "128", "2048", "2000", "3000", "9000", "1e9", "1e-9", "true", "false", "null", "\"red\"", "\"#ff8800\"", "\"#f80\"", "\"blod\"", "[1, 0.5, 0.2]", "[1, 2]", "[[1, 0.5, 0], [0.4, 0, 0]]", "[\"#ffffff\", \"#ff0000\"]", "[\"white\", 3]", "[]", "{}", "\"a.png\"", "\".png\"", "\"png\"", "\"\"", "\"a/b.jpg\"", "\"é.png\"", "\"fire\""];
    for t in ["{}", "[]", "null", "3", "\"smoke\"", "{\"kind\": 3}", "{\"kind\": null}"] { one(t.into()) }
    for k in kinds { one(format!("{{\"kind\": {k:?}}}")); for key in keys { if key == "kind" { continue } for v in values { one(format!("{{\"kind\": {k:?}, {key:?}: {v}}}")) } } }
    for i in 0..30_000u32 {
        let u = |k: u32, n: usize| (luck(6, i, k) * n as f32) as usize;
        let (mut t, mut had) = (format!("{{\"kind\": {:?}", kinds[u(0, 10)]), vec!["kind"]);
        for j in 0..1 + u(1, 6) as u32 { let k = keys[u(10 + j, 17)]; if had.contains(&k) { continue } had.push(k); t += &format!(", {k:?}: {}", values[u(20 + j, values.len())]) }
        one(t + "}")
    }
    println!("{good} sheets read alike, {bad} refused in the same words");
}
