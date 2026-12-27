//! `c/fx` and `c/render/flame` beside `src/fx` and `src/render/flame.rs`: each effect made by both, every number of its lines, what a ray
//! finds of its balls and its mist, what all of a picture's glows give a ray and count of it, and the flames that paths aim for.
//! Run by `c/against.sh fx`.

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
extern "C" {
    fn fx_made(m: *mut Mem, n: *const CNow) -> CGlow;
    fn fx_lights(g: *const CGlow) -> V3f;
    fn fx_glows(m: *mut Mem, all: *const CGlow, n: usize, eye: *const CEye, across: u32, first: usize, most: usize, threads: u32, flames: *mut List<*const CFlame>) -> *mut CGlows;
    fn fx_glows_none(g: *const CGlows) -> bool;
    fn fx_glows_move(g: *const CGlows) -> bool;
    fn fx_lit(g: *mut CGlows, light: extern "C" fn(*mut c_void, V3f) -> V3f, of: *mut c_void, threads: u32);
    fn fx_along(g: *const CGlows, o: V3f, d: V3f, far: f32, when: f32, pin: *const CPin, dim: Dims, of: *mut c_void, lets: *mut f32) -> V3f;
    fn fx_share(g: *const CGlows, o: V3f, d: V3f, far: f32, odds: *const f32, pdf: f32, dim: Dims, of: *mut c_void) -> V3f;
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
        picture(vec![rust.clone(), rust.clone()], &[c, c], &k.eye, k.across, threads, name, n);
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
            let more: &[(&str, f32, f32)] = match *kind { "orb" => &[("wisps", 0., 2.), ("rings", 0., 6.)], "beam" | "stream" => &[("many", 0., 2.), ("twist", -4., 4.), ("bend", -1., 1.)], "lightning" => &[("many", 0., 2.), ("rate", 0.2, 8.), ("bend", -1., 1.)], "ring" => &[("rings", 0., 7.), ("runes", 0., 2.), ("points", 0., 9.)], "trail" => &[("many", 0., 2.)], "flame" => &[("wide", 0.4, 2.5), ("smoke", 0., 2.)], "explosion" => &[("many", 0., 2.), ("smoke", 0., 2.), ("dust", 0., 3.)], "aura" => &[("wisps", 0., 2.), ("rise", 0., 2.)], "shield" => &[("cells", 0., 2.5), ("rings", 0., 6.)], _ => &[] };
            if i > 1 { for (j, (k, lo, hi)) in more.iter().enumerate() { v[*k] = json!(lo + (hi - lo) * u(10 + j as u32)); } }
            if i % 6 == 5 && *kind == "ring" { v["facing"] = json!((["eye", "front"][i as usize / 6 % 2])); }
            if i % 3 == 2 && matches!(*kind, "beam" | "lightning" | "stream") { v["strike"] = json!(false); v["source"] = json!(i % 2 == 0); }
            if *kind == "flame" {
                v["like"] = json!((["candle", "torch", "campfire", "lantern", "brazier"][i as usize % 5]));
                if i > 6 { v["wind"] = json!([2. * u(20) - 1., u(21), 0.2 * u(22)]); }
                if i % 6 == 2 { v["coals"] = json!(0); }
                if i % 3 != 2 { v["smoke"] = json!(0); }
            }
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
    println!("{some} effects, {} million numbers and {} rays alike; made in {:.2} s by the Rust, {:.2} s by the C on one thread, {:.2} s on eight", n.numbers / 1_000_000, n.rays, n.rust, n.one, n.eight);
}

#[test]
fn balls_and_places_from_one_to_another() { kinds(&["orb", "beam", "lightning", "stream"]) }
#[test]
fn rings_shields_and_bodies() { kinds(&["ring", "trail", "shield", "aura"]) }
#[test]
fn flames() { kinds(&["flame"]) }
