//! `c/cloth` beside `src/cloth`: the same cloth to both, and each bit of what they make of it.

pub use super::mesh::c::{CMesh, List, Mem, V3f};
use super::mesh::{b3, d};
use super::rigs::{none, text, Keep, Rng, Text};
use relay_art::cloth::{apart, fit, hit, pattern, pattern::Pattern, slack::Slack, solve, solve::V, untangle};
use relay_art::recipe::Fabric;
use relay_mesh::math::V3;
use std::ffi::c_void;
use std::ptr::{null, null_mut};

pub type M = *mut Mem;
#[repr(C)] #[derive(Clone, Copy)] pub struct D3(pub V);
#[repr(C)] #[derive(Clone, Copy)] pub struct CLine { pub name: Text, pub v: List<u32>, pub closed: bool }
#[repr(C)] #[derive(Clone, Copy)] pub struct Drawn { pub e: [u32; 2], pub by: f64 }
#[repr(C)] #[derive(Clone, Copy)] pub struct CPattern {
    pub at: List<V>, pub tris: List<[u32; 3]>, pub flat: List<[[f64; 2]; 3]>, pub sided: bool, pub sides: List<[f64; 3]>, pub held: List<u32>, pub aired: bool, pub air: f64, pub woven: bool,
    pub lines: List<CLine>, pub drawn: List<Drawn>, pub arms: List<u32>, pub slack: *const CSlack, pub ride: *const c_void, pub faces: List<[f64; 2]>,
}
#[repr(C)] #[derive(Clone, Copy)] pub struct SlackLimb { pub at: [V; 3], pub leg: bool }
#[repr(C)] #[derive(Clone, Copy)] pub struct Crease { pub on: usize, pub from: [f64; 2], pub way: [f64; 2], pub long: f64, pub bend: f64, pub wide: [f64; 2], pub high: f64, pub lean: f64, pub grows: bool, pub fine: bool }
#[repr(C)] #[derive(Clone, Copy)] pub struct CSlack { pub limbs: List<SlackLimb>, pub ends: [f64; 2], pub has_trunk: bool, pub trunk: [f64; 2], pub folds: f64, pub seed: u32, pub apron: bool, pub creases: List<Crease> }
#[repr(C)] #[derive(Clone, Copy)] pub struct Tether { pub p: u32, pub held: u32, pub far: f64 }
#[repr(C)] #[derive(Clone, Copy)] pub struct Sewn {
    pub at: List<V>, pub tris: List<[u32; 3]>, pub ties: List<solve::Tie>, pub bends: List<solve::Bend>, pub mass: List<f64>, pub held: List<u8>, pub seams: List<[u32; 2]>, pub blown: bool, pub air: f64, pub tethers: List<Tether>, pub pull: List<V>, pub step: f64,
}
#[repr(C)] #[derive(Clone, Copy)] pub struct Between { pub x: f64, pub top: f64 }
#[repr(C)] #[derive(Clone, Copy)] pub struct Armhole { pub at: V, pub down: V, pub over: V, pub long: f64 }
#[repr(C)] #[derive(Clone, Copy)] pub struct Gaps { pub has: bool, pub legs: Between, pub arms: List<Armhole> }
#[repr(C)] #[derive(Clone, Copy)] pub struct Limb { pub line: [V; 3], pub from: f64, pub to: f64, pub mid: List<V>, pub wide: List<f64>, pub parted: bool, pub apart: f64 }
#[repr(C)] #[derive(Clone, Copy)] pub struct Cutting { pub fit: [f64; 7], pub limbs: List<Limb>, pub has_top: bool, pub top: f64, pub rows: List<List<[f64; 2]>>, pub low: f64, pub step: f64, pub ends: [f64; 2] }
#[repr(C)] #[derive(Clone, Copy)] pub struct Measure { pub arms: List<[V; 3]>, pub legs: List<[V; 3]>, pub sleeve: f64, pub leg: f64, pub has_top: bool, pub top: f64, pub low: f64, pub skin: List<V>, pub trunk: List<V> }
#[repr(C)] #[derive(Clone, Copy)] pub struct On { pub walls: *const *mut c_void, pub n: usize, pub floored: bool, pub floor: f64, pub gap: f64, pub least: f64, pub apart: f64, pub threads: u32 }
#[repr(C)] #[derive(Clone, Copy)] pub struct Pierced { pub edge: u32, pub tri: u32, pub s: f64 }
type P = *const CPattern;
type W = *mut c_void;
extern "C" {
    pub fn cloth_rect(m: M, w: f64, h: f64, step: f64, n: *mut [usize; 2]) -> CPattern;
    pub fn cloth_outline(m: M, outer: List<[f64; 2]>, holes: *const List<[f64; 2]>, many: usize, step: f64, out: *mut CPattern, n: *mut usize) -> Text;
    pub fn cloth_pillow(m: M, w: f64, h: f64, step: f64, fill: f64, pucker: f64) -> CPattern;
    pub fn cloth_cushion(m: M, w: f64, d: f64, h: f64, r: f64, step: f64, fill: f64, pucker: f64, out: *mut CPattern) -> Text;
    pub fn cloth_curtain(m: M, w: f64, h: f64, span: f64, folds: u32, step: f64, seed: u64) -> CPattern;
    pub fn cloth_rumple(p: *mut CPattern, by: f64, seed: u64);
    pub fn cloth_uneven(m: M, p: *mut CPattern, by: f64);
    pub fn cloth_body(m: M, p: P, f: *const [f64; 5], step: f64, extra: f64) -> Sewn;
    pub fn cloth_wall(m: M, mesh: *const CMesh, threads: u32) -> W;
    pub fn cloth_wall_part(m: M, near: *const CMesh, mesh: *const CMesh, threads: u32) -> W;
    pub fn cloth_wall_look(w: W, p: D3, far: f32, d: *mut f64, at: *mut V, way: *mut V) -> bool;
    pub fn cloth_wall_ray(w: W, p: D3, d: D3, far: f64, t: *mut f64, way: *mut V) -> bool;
    pub fn cloth_wall_between(w: W, a: D3, b: D3) -> bool;
    pub fn cloth_wall_closed(w: W) -> bool;
    pub fn cloth_wall_ends(w: W) -> *mut List<List<V>>;
    pub fn cloth_slack(m: M, limbs: *const List<SlackLimb>, ends: *const f64, trunk: *const f64, folds: f64, seed: u32, apron: bool) -> *mut CSlack;
    pub fn cloth_slack_pull(s: *const CSlack, p: D3, arm: bool) -> D3;
    pub fn cloth_slack_stands(s: *const CSlack, p: D3, heavy: f64, arm: bool, fine: bool) -> f64;
    pub fn cloth_slack_side(s: *const CSlack, a: D3, b: D3, arm: bool) -> f64;
    pub fn cloth_heavy(b: f64) -> f64;
    pub fn cloth_hull(m: M, p: List<[f64; 2]>) -> List<[f64; 2]>;
    pub fn cloth_between(hips: *const V, faces: List<[V3; 3]>, out: *mut Between) -> bool;
    pub fn cloth_clear(b: *const Between, at: List<V3>);
    pub fn cloth_across(b: *const Between, t: *const [V3; 3]) -> bool;
    pub fn cloth_slit(m: M, b: *const Between, mesh: *const CMesh, worn: List<u32>) -> CMesh;
    pub fn cloth_side(b: *const Between, p: *mut V, was: f64, least: f64);
    pub fn cloth_slot(b: *const Between, p: D3) -> f64;
    pub fn cloth_gaps_open(g: *const Gaps, p: D3, d: f64, ease: f64, step: f64) -> f64;
    pub fn cloth_gaps_loose(g: *const Gaps, p: D3) -> f64;
    pub fn cloth_cutting(m: M, fit: *const [f64; 7], of: *const Measure, step: f64) -> Cutting;
    pub fn cloth_armholes(m: M, c: *const Cutting, arms: List<[V; 3]>, off: extern "C" fn(*mut c_void, D3) -> f64, of: *mut c_void) -> List<Armhole>;
    pub fn cloth_cutting_slack(m: M, c: *const Cutting, folds: f64) -> *mut CSlack;
    pub fn cloth_room(c: *const Cutting, p: D3) -> f64;
    pub fn cloth_off(c: *const Cutting, p: D3) -> f64;
    pub fn cloth_layers(m: M, at: List<V>, tris: List<[u32; 3]>, apart: f64, step: f64, threads: u32) -> *mut c_void;
    pub fn cloth_layers_anew(l: *mut c_void, x: List<V>);
    pub fn cloth_layers_part(l: *mut c_void, x: List<V>, held: List<u8>) -> usize;
    pub fn cloth_crossed(m: M, at: List<V3>, tris: List<[u32; 3]>, threads: u32) -> List<u8>;
    pub fn cloth_through(m: M, at: List<V3>, tris: List<[u32; 3]>, threads: u32) -> f32;
    pub fn cloth_kept(m: M, x: List<V>, tris: List<[u32; 3]>, apart: f64, step: f64, threads: u32) -> *mut c_void;
    pub fn cloth_kept_hold(k: *mut c_void, x: List<V>) -> bool;
    pub fn cloth_kept_part(k: *mut c_void, x: List<V>, turns: usize) -> bool;
    pub fn cloth_untangle(b: *mut Sewn, r: *const On, was: usize) -> usize;
    pub fn apart_new(m: M, n: usize, tris: List<[u32; 3]>, seams: List<[u32; 2]>, apart: f64, step: f64, threads: u32) -> *mut c_void;
    pub fn apart_go(a: *mut c_void, x: List<V>, to: List<V>, times: usize);
    pub fn apart_flat(a: *mut c_void, x: List<V>, held: List<u8>) -> usize;
    pub fn apart_through(m: M, a: *mut c_void, x: List<V>) -> List<Pierced>;
}

pub fn threads() -> u32 { std::env::var("THREADS").ok().and_then(|t| t.parse().ok()).unwrap_or(2) }
pub fn d3(v: V) -> [u64; 3] { v.map(d) }
pub fn ds(v: &[V]) -> Vec<[u64; 3]> { v.iter().map(|v| d3(*v)).collect() }
pub fn reals(v: &[f64]) -> Vec<u64> { v.iter().map(|x| d(*x)).collect() }
/// Says where two lists part, and how.
pub fn alike<T: PartialEq + std::fmt::Debug>(what: &str, a: &[T], c: &[T]) -> usize {
    if a == c { return a.len() }
    let i = a.iter().zip(c).position(|(a, c)| a != c);
    panic!("{what}: {} and {} of them, {} unlike, the first at {i:?}: {:?} and {:?}", a.len(), c.len(), a.iter().zip(c).filter(|(a, c)| a != c).count(), i.map(|i| &a[i]), i.map(|i| &c[i]))
}
pub fn fabric(f: &Fabric) -> [f64; 5] { [f.weight, f.stretch, f.shear, f.bend, f.air] }

pub fn slack(k: &mut Keep, s: &Slack) -> CSlack {
    CSlack {
        limbs: k.list(s.limbs.iter().map(|l| SlackLimb { at: l.0, leg: l.1 }).collect()), ends: s.ends, has_trunk: s.trunk.is_some(), trunk: s.trunk.unwrap_or_default(), folds: s.folds, seed: s.seed, apron: s.apron,
        creases: k.list(s.creases.iter().map(|c| Crease { on: c.on, from: c.from, way: c.way, long: c.long, bend: c.bend, wide: c.wide, high: c.high, lean: c.lean, grows: c.grows, fine: c.fine }).collect()),
    }
}
pub fn same_slack(what: &str, a: &Slack, c: &CSlack) -> usize {
    assert!(a.limbs.len() == c.limbs.n && a.limbs.iter().zip(c.limbs.get()).all(|(a, c)| ds(&a.0) == ds(&c.at) && a.1 == c.leg), "{what}: limbs");
    assert_eq!((reals(&a.ends), a.trunk.map(|t| reals(&t)), d(a.folds), a.seed, a.apron), (reals(&c.ends), c.has_trunk.then(|| reals(&c.trunk)), d(c.folds), c.seed, c.apron), "{what}");
    let r: Vec<_> = a.creases.iter().map(|c| (c.on, reals(&[c.from[0], c.from[1], c.way[0], c.way[1], c.long, c.bend, c.wide[0], c.wide[1], c.high, c.lean]), c.grows, c.fine)).collect();
    let k: Vec<_> = c.creases.get().iter().map(|c| (c.on, reals(&[c.from[0], c.from[1], c.way[0], c.way[1], c.long, c.bend, c.wide[0], c.wide[1], c.high, c.lean]), c.grows, c.fine)).collect();
    alike(&format!("{what}: creases"), &r, &k)
}
pub fn pattern(k: &mut Keep, p: &Pattern) -> CPattern {
    let lines = p.lines.iter().map(|l| CLine { name: k.text(l.0), v: k.list(l.1.clone()), closed: l.2 }).collect();
    let s = p.slack.as_ref().map(|s| { let s = slack(k, s); k.one(s) });
    CPattern {
        at: k.list(p.at.clone()), tris: k.list(p.tris.clone()), flat: k.list(p.flat.clone()), sided: p.sides.is_some(), sides: k.list(p.sides.clone().unwrap_or_default()), held: k.list(p.held.clone()), aired: p.air.is_some(), air: p.air.unwrap_or(0.),
        woven: p.woven, lines: k.list(lines), drawn: k.list(p.drawn.iter().map(|(e, by)| Drawn { e: *e, by: *by }).collect()), arms: k.list(p.arms.clone()), slack: s.unwrap_or(null()), ride: null(), faces: k.list(p.faces.clone()),
    }
}
pub fn same_pattern(what: &str, a: &Pattern, c: &CPattern) -> usize {
    let f3 = |v: &[[[f64; 2]; 3]]| -> Vec<[[u64; 2]; 3]> { v.iter().map(|t| t.map(|p| p.map(d))).collect() };
    alike(&format!("{what}: triangles"), &a.tris, c.tris.get());
    alike(&format!("{what}: points"), &ds(&a.at), &ds(c.at.get()));
    alike(&format!("{what}: flat"), &f3(&a.flat), &f3(c.flat.get()));
    assert_eq!(a.sides.is_some(), c.sided, "{what}: sided");
    if let Some(s) = &a.sides { alike(&format!("{what}: sides"), &ds(s), &ds(c.sides.get())); }
    alike(&format!("{what}: held"), &a.held, c.held.get());
    alike(&format!("{what}: arms"), &a.arms, c.arms.get());
    assert_eq!((a.air.map(d), a.woven), (c.aired.then(|| d(c.air)), c.woven), "{what}: air");
    alike(&format!("{what}: lines"), &a.lines.iter().map(|l| (l.0.to_string(), l.1.clone(), l.2)).collect::<Vec<_>>(), &c.lines.get().iter().map(|l| (text(l.name), l.v.get().to_vec(), l.closed)).collect::<Vec<_>>());
    alike(&format!("{what}: drawn"), &a.drawn.iter().map(|x| (x.0, d(x.1))).collect::<Vec<_>>(), &c.drawn.get().iter().map(|x| (x.e, d(x.by))).collect::<Vec<_>>());
    alike(&format!("{what}: faces"), &a.faces.iter().map(|x| x.map(d)).collect::<Vec<_>>(), &c.faces.get().iter().map(|x| x.map(d)).collect::<Vec<_>>());
    assert_eq!(a.slack.is_some(), !c.slack.is_null(), "{what}: slack");
    if let Some(s) = &a.slack { same_slack(what, s, unsafe { &*c.slack }); }
    a.at.len() + a.tris.len() * 4
}
pub fn sewn(k: &mut Keep, b: &solve::Body) -> Sewn {
    Sewn {
        at: k.list(b.at.clone()), tris: k.list(b.tris.clone()), ties: k.list(b.ties.clone()), bends: k.list(b.bends.clone()), mass: k.list(b.mass.clone()), held: k.list(b.held.iter().map(|h| u8::from(*h)).collect()), seams: k.list(b.seams.clone()),
        blown: b.air.is_some(), air: b.air.unwrap_or(0.), tethers: k.list(b.tethers.iter().map(|t| Tether { p: t.0, held: t.1, far: t.2 }).collect()), pull: k.list(b.pull.clone()), step: b.step,
    }
}
pub fn copy(b: &solve::Body) -> solve::Body { solve::Body { at: b.at.clone(), tris: b.tris.clone(), ties: b.ties.clone(), bends: b.bends.clone(), mass: b.mass.clone(), held: b.held.clone(), seams: b.seams.clone(), air: b.air, tethers: b.tethers.clone(), pull: b.pull.clone(), step: b.step } }
pub fn same_body(what: &str, a: &solve::Body, c: &Sewn) -> usize {
    let mut n = alike(&format!("{what}: ties"), &a.ties.iter().map(|t| (t.v, d(t.rest), d(t.k))).collect::<Vec<_>>(), &c.ties.get().iter().map(|t| (t.v, d(t.rest), d(t.k))).collect::<Vec<_>>());
    n += alike(&format!("{what}: bends"), &a.bends.iter().map(|t| (t.v, t.w.map(d), d(t.k))).collect::<Vec<_>>(), &c.bends.get().iter().map(|t| (t.v, t.w.map(d), d(t.k))).collect::<Vec<_>>());
    n += alike(&format!("{what}: mass"), &reals(&a.mass), &reals(c.mass.get()));
    n += alike(&format!("{what}: held"), &a.held.iter().map(|h| u8::from(*h)).collect::<Vec<_>>(), c.held.get());
    n += alike(&format!("{what}: tethers"), &a.tethers.iter().map(|t| (t.0, t.1, d(t.2))).collect::<Vec<_>>(), &c.tethers.get().iter().map(|t| (t.p, t.held, d(t.far))).collect::<Vec<_>>());
    n += alike(&format!("{what}: pull"), &ds(&a.pull), &ds(c.pull.get()));
    n += alike(&format!("{what}: points"), &ds(&a.at), &ds(c.at.get()));
    assert_eq!((a.tris.as_slice(), a.seams.as_slice(), a.air.map(d), d(a.step)), (c.tris.get(), c.seams.get(), c.blown.then(|| d(c.air)), d(c.step)), "{what}");
    n
}

/// Whatever a pattern goes through before it falls.
pub fn before(what: &str, p: &Pattern, step: f64, r: &mut Rng) -> usize {
    let (mut k, mut mem) = (Keep::default(), Mem::new());
    let f = relay_art::cloth::FABRICS[r.below(14)].1;
    let c = pattern(&mut k, p);
    let mut n = 0;
    for extra in [0., 1.] { n += same_body(what, &p.body(&f, step, extra), &unsafe { cloth_body(&mut *mem, &c, &fabric(&f), step, extra) }) }
    let (by, seed) = (r.f() as f64, u64::from(r.next()) << 20 | u64::from(r.next()));
    let (mut a, mut c) = (p.clone(), c);
    unsafe { a.rumple(by, seed); cloth_rumple(&mut c, by, seed); a.uneven(by * 0.01); cloth_uneven(&mut *mem, &mut c, by * 0.01) }
    n + same_pattern(&format!("{what} rumpled"), &a, &c)
}

/// Patterns as they are cut, of all sizes.
pub fn cuts(r: &mut Rng, times: usize) -> usize {
    let mut n = 0;
    for i in 0..times {
        let mut mem = Mem::new();
        let m: M = &mut *mem;
        let mut k = Keep::default();
        let (w, h) = (0.05 + r.f() as f64 * 1.5, 0.05 + r.f() as f64);
        let step = [0.01, 0.02, 0.035, 0.05, 0.3][i % 5] * (0.8 + r.f() as f64 * 0.5);
        let mut many = [0; 2];
        let mut both = |what: &str, a: &Pattern, c: &CPattern, r: &mut Rng| -> usize { let what = format!("{what} {i}, {w} by {h}, {step}"); same_pattern(&what, a, c) + before(&what, a, step, r) };
        unsafe {
            let (mut a, t) = pattern::rect(w, h, step);
            let c = cloth_rect(m, w, h, step, &mut many);
            assert_eq!(t, many);
            n += both("rect", &a, &c, r);
            // Pinned, for tethers.
            a.held = (0..a.at.len() as u32).filter(|_| r.f() < 0.1).collect();
            n += before(&format!("pinned {i}"), &a, step, r);
            let (fill, pucker) = (r.f() as f64, r.f() as f64 * 0.2);
            n += both("pillow", &pattern::pillow(w, h, step, fill, pucker), &cloth_pillow(m, w, h, step, fill, pucker), r);
            let folds = r.next() % 14;
            n += both("curtain", &pattern::curtain(w, h, w * 0.6, folds, step, u64::from(r.0)), &cloth_curtain(m, w, h, w * 0.6, folds, step, u64::from(r.0)), r);
            let mut c: CPattern = std::mem::zeroed();
            let (deep, round) = (0.02 + r.f() as f64 * 0.2, r.f() as f64 * 0.1);
            let bad = cloth_cushion(m, w, h, deep, round, step, fill, pucker, &mut c);
            match pattern::cushion(w, h, deep, round, step, fill, pucker) { Ok(a) => { assert!(bad.is_null()); n += both("cushion", &a, &c, r) } Err(e) => assert_eq!(e, text(bad)) }
            // A star or a blob, either way round, with holes, and now and then one that crosses itself or is hardly there.
            let points = 3 + r.below(14);
            let ring = |r: &mut Rng, much: f64, n: usize, way: f64| -> Vec<[f64; 2]> { (0..n).map(|i| { let a = i as f64 / n as f64 * std::f64::consts::TAU * way; let l = much * (0.4 + 0.6 * r.f() as f64); [a.cos() * l * w, a.sin() * l * h] }).collect() };
            let way = if i % 2 == 0 { 1. } else { -1. };
            let much = if i % 11 == 0 { 0.01 } else { 1. };
            let mut o = ring(r, much, points, way);
            if i % 7 == 3 { o.swap(0, points / 2) }
            let holes: Vec<Vec<[f64; 2]>> = (0..r.below(3)).map(|_| { let n = 3 + r.below(5); ring(r, 0.25, n, 1.) }).collect();
            let ch: Vec<List<[f64; 2]>> = holes.iter().map(|h| k.list(h.clone())).collect();
            let mut first = 0;
            let bad = cloth_outline(m, k.list(o.clone()), ch.as_ptr(), ch.len(), step, &mut c, &mut first);
            match pattern::outline(&o, &holes, step) { Ok((a, f)) => { assert!(bad.is_null()); assert_eq!(f, first); n += both("outline", &a, &c, r) } Err(e) => { assert_eq!(e, text(bad)); n += 1 } }
        }
    }
    n
}

/// A wall in both, and what is told of places by it, near and far.
pub fn wall(what: &str, m: &relay_mesh::Mesh, r: &mut Rng, times: usize) -> usize {
    let (mut k, mut mem) = (Keep::default(), Mem::new());
    let g = k.mesh(m);
    let a = hit::Wall::new(m);
    let c = unsafe { cloth_wall(&mut *mem, &g, threads()) };
    let n = looks(what, &a, c, r, times);
    // Only what is in one half of it.
    let t = m.triangulate();
    let (lo, hi) = a.bounds();
    let mid = (lo[2] + hi[2]) / 2.;
    let near = t.select_faces(|f| t.face_verts(f).iter().any(|v| t.positions[*v as usize][2] < mid));
    let (gn, gt) = (k.mesh(&near), k.mesh(&t));
    let a = hit::Wall::part(&near, &t);
    n + looks(&format!("half of {what}"), &a, unsafe { cloth_wall_part(&mut *mem, &gn, &gt, threads()) }, r, times)
}
pub fn looks(what: &str, a: &hit::Wall, c: W, r: &mut Rng, times: usize) -> usize {
    assert_eq!(a.closed, unsafe { cloth_wall_closed(c) }, "{what}: closed");
    let (lo, hi) = a.bounds();
    let pts: Vec<V> = a.points().collect();
    let mut any = |r: &mut Rng| -> V { let p = pts[r.below(pts.len())]; match r.below(4) { 0 => std::array::from_fn(|k| lo[k] as f64 + (hi[k] - lo[k]) as f64 * r.f() as f64), 1 => p, 2 => p.map(|x| x + r.s() as f64 * 0.002), _ => p.map(|x| x + r.s() as f64 * 0.05) } };
    for i in 0..times {
        let (p, q) = (any(r), any(r));
        let far = [0.25f32, 0.03, 0.005, 1.][i % 4];
        let (mut l, mut at, mut way) = (0., [0.; 3], [0.; 3]);
        let is = unsafe { cloth_wall_look(c, D3(p), far, &mut l, &mut at, &mut way) };
        assert_eq!(a.look(p, far).map(|(l, q, n)| (d(l), d3(q), d3(n))), is.then(|| (d(l), d3(at), d3(way))), "{what}: a look from {p:?}, {far}");
        let to = solve::sub(q, p);
        let is = unsafe { cloth_wall_ray(c, D3(p), D3(to), 1., &mut l, &mut way) };
        assert_eq!(a.ray(p, to, 1.).map(|(l, n)| (d(l), d3(n))), is.then(|| (d(l), d3(way))), "{what}: a ray");
        assert_eq!(a.between(p, q), unsafe { cloth_wall_between(c, D3(p), D3(q)) }, "{what}: between");
    }
    times * 3
}

/// The folds of a body's clothes, asked of places round it.
pub fn slacks(r: &mut Rng, times: usize) -> usize {
    let mut n = 0;
    for i in 0..times {
        let (mut k, mut mem) = (Keep::default(), Mem::new());
        let mut wob = |p: V| p.map(|x| x + r.s() as f64 * 0.02);
        let arms: Vec<[V; 3]> = if i % 5 == 0 { vec![] } else { [1., -1.].map(|s| [[s * 0.18, 0., 1.42], [s * 0.38, 0.02, 1.22], [s * 0.55, -0.05, 1.03]].map(&mut wob)).to_vec() };
        let legs: Vec<[V; 3]> = if i % 3 == 0 { vec![] } else { [1., -1.].map(|s| [[s * 0.1, 0., 0.93], [s * 0.12, -0.02, 0.5], [s * 0.13, 0.03, 0.1]].map(&mut wob)).to_vec() };
        let ends = [r.f() as f64, r.f() as f64];
        let trunk = (i % 4 != 1).then(|| [1.0 + r.s() as f64 * 0.05, 1.42 + r.s() as f64 * 0.1]);
        let folds = if i % 9 == 8 { 0. } else { r.f() as f64 * 2. };
        let a = if i % 7 == 6 { Slack::apron(1., 1.4, folds) } else { Slack::new(&arms, &legs, ends, trunk, folds) };
        let g = slack(&mut k, &a);
        let t = a.trunk;
        let c = unsafe { &*cloth_slack(&mut *mem, &g.limbs, a.ends.as_ptr(), t.as_ref().map_or(null(), |t| t.as_ptr()), folds, a.seed, a.apron) };
        n += same_slack(&format!("slack {i}"), &a, c);
        for j in 0..2500 {
            let p: V = [r.s() as f64 * 0.6, r.s() as f64 * 0.2, r.f() as f64 * 1.6];
            let q = p.map(|x| x + r.s() as f64 * 0.02);
            let (heavy, arm, fine) = ([1., 0.7, 1.13, 1.4][j % 4], r.f() < 0.4, r.f() < 0.5);
            unsafe {
                assert_eq!(d(a.stands(p, heavy, arm, fine)), d(cloth_slack_stands(c, D3(p), heavy, arm, fine)), "slack {i}: a fold at {p:?} {heavy} {arm} {fine}");
                assert_eq!(d(a.side(p, q, arm)), d(cloth_slack_side(c, D3(p), D3(q), arm)), "slack {i}: a side {p:?} {q:?} {arm}");
                assert_eq!(d3(a.pull(p, arm)), d3(cloth_slack_pull(c, D3(p), arm).0), "slack {i}: pull at {p:?}");
                let b = heavy * 10f64.powi(-(j as i32 % 7));
                assert_eq!(d(relay_art::cloth::slack::heavy(b)), d(cloth_heavy(b)));
            }
            n += 4;
        }
    }
    n
}

pub fn same_cutting(what: &str, a: &fit::Cutting, c: &Cutting) -> usize {
    let r: Vec<_> = a.limbs.iter().map(|l| (ds(&l.line), d(l.from), d(l.to), ds(&l.mid), reals(&l.wide), l.apart.map(d))).collect();
    let k: Vec<_> = c.limbs.get().iter().map(|l| (ds(&l.line), d(l.from), d(l.to), ds(l.mid.get()), reals(l.wide.get()), l.parted.then(|| d(l.apart)))).collect();
    alike(&format!("{what}: limbs"), &r, &k);
    alike(&format!("{what}: rows"), &a.rows.iter().map(|r| r.iter().map(|p| p.map(d)).collect::<Vec<_>>()).collect::<Vec<_>>(), &c.rows.get().iter().map(|r| r.get().iter().map(|p| p.map(d)).collect::<Vec<_>>()).collect::<Vec<_>>());
    assert_eq!((a.top.map(d), d(a.low), d(a.step), reals(&a.ends)), (c.has_top.then(|| d(c.top)), d(c.low), d(c.step), reals(&c.ends)), "{what}");
    a.limbs.len() * 60 + a.rows.len()
}
extern "C" fn off(of: *mut c_void, p: D3) -> f64 { unsafe { &*of.cast::<hit::Wall>() }.look(p.0, 0.1).map_or(0.1, |l| l.0) }

/// Every fit on a body, its skin given, and what each says of places round it.
pub fn fits(what: &str, m: &relay_mesh::Mesh, arms: &[[V; 3]], legs: &[[V; 3]], r: &mut Rng) -> usize {
    let (mut k, mut mem) = (Keep::default(), Mem::new());
    let m0: M = &mut *mem;
    let wall = hit::Wall::new(m);
    let skin: Vec<V> = wall.points().collect();
    let trunk: Vec<V> = skin.iter().copied().filter(|p| p[0].abs() < 0.2).collect();
    let mut n = 0;
    let gaps = |k: &mut Keep, g: &fit::Gaps| Gaps { has: g.legs.is_some(), legs: g.legs.map_or(Between { x: 0., top: 0. }, |b| Between { x: b.x, top: b.top }), arms: k.list(g.arms.iter().map(|a| Armhole { at: a.at, down: a.down, over: a.over, long: a.long }).collect()) };
    let mut between = None;
    if let [a, c] = legs {
        let t = m.triangulate();
        let faces: Vec<[V3; 3]> = t.tris().map(|t2| t2.map(|v| t.positions[v as usize])).collect();
        let hips = [a[0], c[0]];
        between = fit::Between::new(hips, faces.iter().map(|t| t.map(solve::wide)));
        let mut b = Between { x: 0., top: 0. };
        let is = unsafe { cloth_between(hips.as_ptr(), k.list(faces.clone()), &mut b) };
        assert_eq!(between.map(|b| (d(b.x), d(b.top))), is.then(|| (d(b.x), d(b.top))), "{what}: between the legs");
        if let Some(f) = between {
            for (i, t) in faces.iter().enumerate() { assert_eq!(f.across(*t), unsafe { cloth_across(&b, t) }, "{what}: face {i} across"); }
            let (mut at, ca) = (t.positions.to_vec(), k.list(t.positions.to_vec()));
            f.clear(&mut at);
            unsafe { cloth_clear(&b, ca) };
            n += alike(&format!("{what}: cleared"), &at.iter().map(|p| b3(*p)).collect::<Vec<_>>(), &ca.get().iter().map(|p| b3(*p)).collect::<Vec<_>>());
            let worn: Vec<u32> = (0..t.faces()).map(|_| (r.f() < 0.5) as u32).collect();
            let g = k.mesh(&t);
            super::mesh::same(&format!("{what}: slit"), &f.slit(&t, &worn), &super::mesh::take(&unsafe { cloth_slit(m0, &b, &g, k.list(worn.clone())) }));
            n += t.faces();
        }
    }
    for (name, f) in fit::FITS {
        for i in 0..3 {
            let (sleeve, leg) = ([0.97, 0.33, 0.1][i], [0.97, 0.42, 0.06][i]);
            let (al, ll) = (if i == 1 { &arms[..0] } else { arms }, if i == 2 { &legs[..0] } else { legs });
            let top = (i != 1).then(|| arms.iter().map(|a| a[0][2]).sum::<f64>() / arms.len().max(1) as f64);
            let step = [0.02, 0.012, 0.03][i];
            let low = [0.8, 0., 1.][i];
            let a = fit::Cutting::new(*f, &fit::Measure { arms: al, legs: ll, sleeve, leg, top, low, skin: &skin, trunk: &trunk }, step);
            let g = Measure { arms: k.list(al.to_vec()), legs: k.list(ll.to_vec()), sleeve, leg, has_top: top.is_some(), top: top.unwrap_or(0.), low, skin: k.list(skin.clone()), trunk: k.list(trunk.clone()) };
            let own = [f.ease, f.straight, f.cuff, f.hem, f.wide, f.long, f.spare];
            let c = unsafe { cloth_cutting(m0, &own, &g, step) };
            let what = format!("{what}, {name} {i}");
            n += same_cutting(&what, &a, &c);
            n += same_slack(&what, &a.slack(0.9), unsafe { &*cloth_cutting_slack(m0, &c, 0.9) });
            let holes = a.armholes(al, &|p| wall.look(p, 0.1).map_or(0.1, |l| l.0));
            let ch = unsafe { cloth_armholes(m0, &c, g.arms, off, std::ptr::from_ref(&wall).cast_mut().cast()) };
            alike(&format!("{what}: armholes"), &holes.iter().map(|a| (d3(a.at), d3(a.down), d3(a.over), d(a.long))).collect::<Vec<_>>(), &ch.get().iter().map(|a| (d3(a.at), d3(a.down), d3(a.over), d(a.long))).collect::<Vec<_>>());
            let all = fit::Gaps { legs: between.filter(|_| i != 2), arms: holes };
            let cg = gaps(&mut k, &all);
            for _ in 0..1500 {
                let p = skin[r.below(skin.len())].map(|x| x + r.s() as f64 * 0.05);
                let e = r.f() as f64 * 0.03;
                unsafe {
                    assert_eq!((d(a.room(p)), d(a.off(p))), (d(cloth_room(&c, D3(p))), d(cloth_off(&c, D3(p)))), "{what}: at {p:?}");
                    assert_eq!((d(all.open(p, e, e, step)), d(all.loose(p))), (d(cloth_gaps_open(&cg, D3(p), e, e, step)), d(cloth_gaps_loose(&cg, D3(p)))), "{what}: gaps at {p:?}");
                    if let Some(b) = all.legs { let (mut p, mut q) = (p, p); b.side(&mut p, e - 0.01, 0.003); cloth_side(&cg.legs, &mut q, e - 0.01, 0.003); assert_eq!((d3(p), d(b.slot(p))), (d3(q), d(cloth_slot(&cg.legs, D3(q))))) }
                }
                n += 5;
            }
        }
    }
    n
}

/// Cloth pressed through itself, and what takes it apart.
pub fn tangled(r: &mut Rng, times: usize) -> usize {
    let mut n = 0;
    for i in 0..times {
        let (mut k, mut mem) = (Keep::default(), Mem::new());
        let m: M = &mut *mem;
        let step = 0.02;
        let (mut p, _) = pattern::rect(0.5, 0.4, step);
        // Folded over once or twice, and crumpled until it is in itself.
        let much = [0.001, 0.004, 0.01, 0.02][i % 4];
        for q in &mut p.at { if q[0] > 0.25 { q[0] = 0.5 - q[0]; q[2] = 0.004 } if i % 3 == 1 && q[1] > 0.2 { q[1] = 0.4 - q[1]; q[2] += 0.009 } for x in q { *x += r.s() as f64 * much } }
        p.held = if i % 2 == 0 { vec![] } else { p.lines[0].1.clone() };
        if i % 5 == 4 { p.at[7] = p.at[8]; }
        let mut b = p.body(&relay_art::cloth::FABRICS[i % 14].1, step, 0.);
        let tris = k.list(p.tris.clone());
        let what = format!("tangled {i}");
        let seams: Vec<[u32; 2]> = if i % 4 == 3 { (0..20).map(|j| [j, j + 200]).collect() } else { vec![] };
        unsafe {
            let pos: Vec<V3> = p.at.iter().map(|q| solve::narrow(*q)).collect();
            let cp = k.list(pos.clone());
            n += alike(&format!("{what}: crossed"), &untangle::crossed(&pos, &p.tris).iter().map(|x| u8::from(*x)).collect::<Vec<_>>(), cloth_crossed(m, cp, tris, threads()).get());
            assert_eq!(untangle::through(&pos, &p.tris).to_bits(), cloth_through(m, cp, tris, threads()).to_bits(), "{what}: how much");
            let a = apart::Apart::new(p.at.len(), &p.tris, &seams, 0.005, step);
            let c = apart_new(m, p.at.len(), tris, k.list(seams.clone()), 0.005, step, threads());
            let x = k.list(p.at.clone());
            let r: Vec<_> = a.through(&p.at).iter().map(|t| (t.edge, t.tri, d(t.s))).collect();
            n += alike(&format!("{what}: through"), &r, &apart_through(m, c, x).get().iter().map(|t| (t.edge, t.tri, d(t.s))).collect::<Vec<_>>());
            let mut at = p.at.clone();
            assert_eq!(a.flat(&mut at, &b.held), apart_flat(c, x, k.list(b.held.iter().map(|h| u8::from(*h)).collect())), "{what}: flat");
            n += alike(&format!("{what}: flat"), &ds(&at), &ds(x.get()));
            // From there as far as it goes to somewhere.
            let to: Vec<V> = at.iter().enumerate().map(|(i, q)| [q[0], q[1], q[2] * -0.5 + (i % 7) as f64 * 0.001]).collect();
            let mut a = a;
            a.go(&mut at, &to, 12);
            apart_go(c, x, k.list(to.clone()), 12);
            n += alike(&format!("{what}: gone"), &ds(&at), &ds(x.get()));
            // Layers, as it moves on.
            let held: Vec<bool> = b.held.clone();
            let ch = k.list(held.iter().map(|h| u8::from(*h)).collect::<Vec<_>>());
            let (mut at, x) = (p.at.clone(), k.list(p.at.clone()));
            let mut a = solve::Layers::new(&at, &p.tris, 0.004, step);
            let c = cloth_layers(m, x, tris, 0.004, step, threads());
            for turn in 0..14 {
                for (v, q) in at.iter_mut().enumerate() { if (v + turn) % 3 > 0 { q[2] += ((v * 7 + turn * 13) % 11) as f64 * 0.0006 - 0.003; q[0] += (turn % 3) as f64 * 0.0011 } }
                x.p.copy_from(at.as_ptr(), at.len());
                if turn % 5 == 4 { a.anew(&at, &p.tris); cloth_layers_anew(c, x) }
                assert_eq!(a.part(&mut at, &p.tris, &held), cloth_layers_part(c, x, ch), "{what}: how many parted, turn {turn}");
                n += alike(&format!("{what}: parted, turn {turn}"), &ds(&at), &ds(x.get()));
            }
            let (mut at, x) = (p.at.clone(), k.list(p.at.clone()));
            let mut a = untangle::Kept::new(&at, p.tris.clone(), 0.004, step);
            let c = cloth_kept(m, x, tris, 0.004, step, threads());
            for turn in 0..8 {
                assert_eq!((a.hold(&mut at), a.part(&mut at, 3)), (cloth_kept_hold(c, x), cloth_kept_part(c, x, 3)), "{what}: kept, turn {turn}");
                n += alike(&format!("{what}: kept, turn {turn}"), &ds(&at), &ds(x.get()));
                at.iter_mut().enumerate().for_each(|(v, q)| q[2] += ((v * 5 + turn) % 9) as f64 * 0.0004 - 0.0016);
                x.p.copy_from(at.as_ptr(), at.len());
            }
            // The whole of it, over a ball.
            let ball = relay_art::shapes::shape_mesh(&relay_art::recipe::Shape::Box { size: [0.2, 0.2, 0.1], bev: 0.02, seg: 2 }, &Default::default());
            if let Ok(ball) = ball {
                let walls = [hit::Wall::new(&ball)];
                let g = k.mesh(&ball);
                let cw = [cloth_wall(m, &g, threads())];
                let rules = solve::Rules { walls: &walls, floor: (i % 3 == 0).then_some(-0.03), gap: 0.003, least: 0.002, apart: if i % 2 == 0 { 0.004 } else { 0. }, friction: 0.4, gravity: 9.81, wind: [0.; 3], air: 1., time: 1., from: 0., rate: 1000., easy: 1. };
                let on = On { walls: cw.as_ptr(), n: 1, floored: rules.floor.is_some(), floor: rules.floor.unwrap_or(0.), gap: rules.gap, least: rules.least, apart: rules.apart, threads: threads() };
                let mut c = sewn(&mut k, &b);
                let was = [10_000, 3][i % 2];
                assert_eq!(untangle::untangle(&mut b, &rules, was), cloth_untangle(&mut c, &on, was), "{what}: untangled");
                n += alike(&format!("{what}: untangled"), &ds(&b.at), &ds(c.at.get()));
            }
        }
    }
    n
}
#[allow(dead_code)] fn _unused() { let _ = (null_mut::<u8>(), none::<u8>(), V3f([0.; 3])); }
