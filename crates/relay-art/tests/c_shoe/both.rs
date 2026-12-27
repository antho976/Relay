//! A pair of shoes made by both, and all that is asked of it afterwards.

use super::mesh::c::{Bvh as CBvh, CMesh, List, Mem, V3f};
use super::mesh::{b3, same, take};
use super::rigs::{fs, none, text, Keep, Rng, Share, Text};
use relay_art::recipe::{GlovesRecipe, ShoesRecipe};
use relay_art::rig::fitted::Fitted;
use relay_art::rig::shoe::arch::Arch;
use relay_art::rig::{globals, Figure};
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{add, len, mul, sub, unit, V3};
use std::ffi::c_void;
use std::ptr::{null, null_mut};
use std::sync::Mutex;

pub type M = *mut Mem;
pub type W = Vec<(u16, f32)>;
type F = *const super::rigs::CFigure;
#[repr(C)] #[derive(Clone, Copy)] pub struct Words { p: *const u8, n: usize }
#[repr(C)] #[derive(Clone, Copy)] pub struct Opt<T> { is: bool, v: T }
type T = Opt<Words>;
type R = Opt<f64>;
#[repr(C)] pub struct CShoes {
    kind: Words, mat: Words, trim: T, under: T, lining: T, lace: T, metal: T, thread: T, high: R, post: T, shape: T, platform: R, sole: R, heel: R, toe: T, ahead: R, loose: R, slouch: R, cuff: R,
    laces: Opt<bool>, straps: Opt<u32>, cap: Opt<bool>, lugs: Opt<bool>, stitch: bool, lift: R, tuck: Opt<bool>, hide: bool, fine: f64, after: usize, span: [u64; 16],
}
#[repr(C)] pub struct CGloves {
    kind: Words, mat: Words, trim: T, lining: T, metal: T, thread: T, cuff: R, flare: R, thick: R, fingers: R, straps: Opt<u32>, pads: Opt<bool>, stitch: bool, tuck: Opt<bool>, hide: bool, fine: f64, after: usize, span: [u64; 16],
}
fn w(s: &str) -> Words { Words { p: s.as_ptr(), n: s.len() } }
fn t(s: &Option<String>) -> T { Opt { is: s.is_some(), v: w(s.as_deref().unwrap_or("")) } }
fn o<X: Copy + Default>(x: Option<X>) -> Opt<X> { Opt { is: x.is_some(), v: x.unwrap_or_default() } }
pub fn shoes(r: &ShoesRecipe) -> CShoes {
    CShoes { kind: w(&r.kind), mat: w(&r.mat), trim: t(&r.trim), under: t(&r.under), lining: t(&r.lining), lace: t(&r.lace), metal: t(&r.metal), thread: t(&r.thread), high: o(r.high), post: t(&r.post), shape: t(&r.shape), platform: o(r.platform), sole: o(r.sole), heel: o(r.heel),
        toe: t(&r.toe), ahead: o(r.ahead), loose: o(r.loose), slouch: o(r.slouch), cuff: o(r.cuff), laces: o(r.laces), straps: o(r.straps), cap: o(r.cap), lugs: o(r.lugs), stitch: r.stitch, lift: o(r.lift), tuck: o(r.tuck), hide: r.hide, fine: r.fine, after: r.after, span: [0; 16] }
}
pub fn gloves(r: &GlovesRecipe) -> CGloves {
    CGloves { kind: w(&r.kind), mat: w(&r.mat), trim: t(&r.trim), lining: t(&r.lining), metal: t(&r.metal), thread: t(&r.thread), cuff: o(r.cuff), flare: o(r.flare), thick: o(r.thick), fingers: o(r.fingers), straps: o(r.straps), pads: o(r.pads), stitch: r.stitch, tuck: o(r.tuck), hide: r.hide,
        fine: r.fine, after: r.after, span: [0; 16] }
}
#[repr(C)] #[derive(Clone, Copy)] pub struct Skins { p: *const F, n: usize }
#[repr(C)] #[derive(Clone, Copy)] pub struct Slot { of: *mut c_void, slot: extern "C" fn(*mut c_void, Text) -> u32 }
#[repr(C)] #[derive(Clone, Copy)] pub struct COver {
    of: *const c_void, hides: Option<unsafe extern "C" fn(*const c_void, V3f) -> bool>, pressed: Option<unsafe extern "C" fn(*const c_void, V3f) -> V3f>, holds: Option<unsafe extern "C" fn(*const c_void, M, V3f, *mut List<Share>, *mut f32) -> bool>,
    tucked: Option<unsafe extern "C" fn(*const c_void, V3f) -> V3f>, cleared: Option<unsafe extern "C" fn(*const c_void, V3f) -> V3f>, under: Option<unsafe extern "C" fn(*const c_void, V3f, *const CBvh) -> bool>,
}
#[repr(C)] #[derive(Clone, Copy)] pub struct CFitted { name: Text, mesh: CMesh, hang: List<List<Share>>, after: usize, tucks: bool, hide: bool, on: COver }
#[repr(C)] #[derive(Clone, Copy)] pub struct CArch { o: V3, out: V3, ahead: V3, k: f32, long: f32, ankle: [f32; 2], tendon: f32, line: List<V3>, turn: f32 }
#[repr(C)] pub struct Made { of: List<CFitted>, lift: f32, arches: List<CArch> }
extern "C" {
    fn shoe_make(m: M, r: *const CShoes, f: F, g: List<super::rigs::CTrs>, skins: Skins, slot: Slot, threads: u32, out: *mut Made, why: *mut Text) -> bool;
    fn shoe_close(r: *const CShoes, high: *mut f32) -> bool;
    fn shoe_arch_moves(a: *const CArch, p: V3f, much: f32) -> V3f;
    fn shoe_arch_along(a: *const CArch, p: V3f, line: V3f, much: f32) -> V3f;
    fn shoe_arch_turned(a: *const CArch, p: V3f, n: V3f, much: f32) -> V3f;
    fn shoe_arch_own(a: *const CArch, p: V3f) -> bool;
    fn shoe_arch_near(a: *const CArch, p: V3f) -> f32;
    fn shoe_arch_to(a: *const CArch, p: *const f32, out: *mut f32);
    fn shoe_arch_back(a: *const CArch, p: *const f32, out: *mut f32);
}
/// What each took, the Rust first.
pub static TOOK: Mutex<[f64; 2]> = Mutex::new([0.; 2]);
extern "C" { fn clock_gettime(which: i32, to: *mut [i64; 2]) -> i32; }
/// Seconds of all processors this program had: on a busy PC the clock on the wall says little.
fn work() -> f64 { let mut t = [0; 2]; unsafe { clock_gettime(2, &mut t) }; t[0] as f64 + t[1] as f64 * 1e-9 }
pub fn threads() -> u32 { std::env::var("THREADS").ok().and_then(|t| t.parse().ok()).unwrap_or(2) }
extern "C" fn slot(of: *mut c_void, name: Text) -> u32 { number(unsafe { &mut *of.cast::<Vec<String>>() }, &text(name)) }
fn number(all: &mut Vec<String>, name: &str) -> u32 { all.iter().position(|x| x == name).unwrap_or_else(|| { all.push(name.into()); all.len() - 1 }) as u32 }

/// Both make `r` on `f`, and are asked the same of it; how many answers were the same, or why it cannot be made.
pub fn pair(what: &str, r: &ShoesRecipe, f: &Figure, rng: &mut Rng) -> Result<usize, String> {
    let g = globals(&f.joints, &f.rest());
    let (mut names, mut cnames) = (vec!["Skin".to_string()], vec!["Skin".to_string()]);
    let at = work();
    let rust = relay_art::rig::shoe::make(r, f, &g, &[f], &mut |n| number(&mut names, n));
    let took = (work() - at);
    let (mut keep, mut mem) = (Keep::default(), Mem::new());
    let m = &mut *mem as M;
    let (cf, cr, mut out, mut why) = (keep.figure(f), shoes(r), Made { of: none(), lift: 0., arches: none() }, null());
    let skins = [&raw const cf];
    unsafe {
        let mut high = 0.;
        assert_eq!(relay_art::rig::shoe::close(r).map(f32::to_bits), shoe_close(&cr, &mut high).then_some(high.to_bits()), "{what}: close");
        let cg = keep.pose(&g);
        let at = work();
        let ok = shoe_make(m, &cr, &cf, cg, Skins { p: skins.as_ptr(), n: 1 }, Slot { of: (&raw mut cnames).cast(), slot }, threads(), &mut out, &mut why);
        let mut both = TOOK.lock().unwrap();
        both[0] += took;
        both[1] += (work() - at);
        drop(both);
        let (all, lift, arches) = match rust { Ok(x) => { assert!(ok, "{what}: C says {}", text(why)); x } Err(e) => { assert!(!ok, "{what}: only the Rust says {e}"); assert_eq!(e, text(why), "{what}"); return Err(e) } };
        assert_eq!((names, lift.to_bits(), all.len(), arches.len()), (cnames, out.lift.to_bits(), out.of.n, out.arches.n), "{what}: materials, lift, how many");
        let mut n = 0;
        for (i, (a, c)) in arches.iter().zip(out.arches.get()).enumerate() { n += arch(&format!("{what}: arch {i}"), a, c, f, rng) }
        for (a, c) in all.iter().zip(out.of.get()) { n += fitted(&format!("{what}: {}", a.name), a, c, f, m, &mut keep, rng) }
        Ok(n)
    }
}
unsafe fn arch(what: &str, a: &Arch, c: &CArch, f: &Figure, r: &mut Rng) -> usize {
    assert_eq!((b3(a.o), b3(a.out), b3(a.ahead), fs(&[a.k, a.long, a.ankle[0], a.ankle[1], a.tendon, a.turn])), (b3(c.o), b3(c.out), b3(c.ahead), fs(&[c.k, c.long, c.ankle[0], c.ankle[1], c.tendon, c.turn])), "{what}");
    assert!(a.line.iter().map(|x| b3(*x)).eq(c.line.get().iter().map(|x| b3(*x))), "{what}: line");
    let mut n = 10 + 3 * a.line.len();
    for i in 0..4000 {
        let p = if i % 2 == 0 { f.mesh.positions[r.below(f.mesh.positions.len())] } else { add(a.o, mul(r.v(), 0.4)) };
        let (v, much) = (unit(r.v()), r.f());
        assert_eq!((a.own(p), a.near(p).to_bits(), b3(a.moves(p, much)), b3(a.along(p, v, much)), b3(a.turned(p, v, much))), (shoe_arch_own(c, V3f(p)), shoe_arch_near(c, V3f(p)).to_bits(), b3(shoe_arch_moves(c, V3f(p), much).0), b3(shoe_arch_along(c, V3f(p), V3f(v), much).0), b3(shoe_arch_turned(c, V3f(p), V3f(v), much).0)), "{what} at {p:?}");
        let (q, mut to, mut back) = ([p[1], p[2]], [0f32; 2], [0f32; 2]);
        shoe_arch_to(c, q.as_ptr(), to.as_mut_ptr());
        shoe_arch_back(c, q.as_ptr(), back.as_mut_ptr());
        assert_eq!((fs(&a.to(q)), fs(&a.back(q))), (fs(&to), fs(&back)), "{what}: {q:?}");
        n += 15;
    }
    n
}
fn bits(w: &[(u16, f32)]) -> Vec<(u16, u32)> { w.iter().map(|(b, x)| (*b, x.to_bits())).collect() }
fn cbits(w: &List<Share>) -> Vec<(u16, u32)> { w.get().iter().map(|s| (s.bone, s.by.to_bits())).collect() }

/// One shoe or glove: its mesh, what it hangs on, and what it says of places on the body and round it.
pub unsafe fn fitted(what: &str, a: &Fitted, c: &CFitted, f: &Figure, m: M, keep: &mut Keep, r: &mut Rng) -> usize {
    assert_eq!((&a.name, a.after, a.tucks, a.hide), (&text(c.name), c.after, c.tucks, c.hide), "{what}");
    let mine = take(&c.mesh);
    let bad: Vec<usize> = (0..a.mesh.positions.len().min(mine.positions.len())).filter(|i| b3(a.mesh.positions[*i]) != b3(mine.positions[*i])).collect();
    if !bad.is_empty() || mine.positions.len() != a.mesh.positions.len() {
        println!("{what}: {} and {} points, {} differ: {:?}", a.mesh.positions.len(), mine.positions.len(), bad.len(), bad.iter().step_by(bad.len() / 6 + 1).map(|i| (*i, a.mesh.positions[*i], mine.positions[*i])).collect::<Vec<_>>());
    }
    same(what, &a.mesh, &mine);
    assert_eq!(a.hang.len(), c.hang.n, "{what}: how many hang");
    for (i, (x, y)) in a.hang.iter().zip(c.hang.get()).enumerate() { assert_eq!(bits(x), cbits(y), "{what}: point {i} hangs on") }
    let mut n = a.mesh.positions.len() * 3 + a.mesh.corners() + a.hang.iter().map(|x| x.len() * 2).sum::<usize>();
    // ---- what it says to those round it
    let own: Vec<V3> = a.mesh.positions.iter().copied().step_by(a.mesh.positions.len() / 400 + 1).collect();
    let mid = mul(own.iter().fold([0.; 3], |s, p| add(s, *p)), 1. / own.len() as f32);
    let near: Vec<V3> = f.mesh.positions.iter().copied().filter(|p| len(sub(*p, mid)) < 0.6).collect();
    let tris: Vec<[V3; 3]> = f.mesh.tris().map(|t| t.map(|v| { let p = f.mesh.positions[v as usize]; add(p, mul(unit(sub(p, [mid[0], mid[1], p[2]])), 0.03)) })).filter(|t| len(sub(t[0], mid)) < 0.8).collect();
    let (cloth, ccloth) = (Bvh::new(tris.clone()), super::mesh::c::bvh_new(m, keep.list(tris), 1));
    let at = near.iter().step_by(near.len() / 3000 + 1).copied().chain(own.iter().copied()).chain((0..2000).map(|_| add(mid, mul(r.v(), 0.35)))).collect::<Vec<_>>();
    let o = &c.on;
    for p in at {
        let v = V3f(p);
        assert_eq!(a.on.hides(p), (o.hides.unwrap())(o.of, v), "{what}: hides {p:?}");
        assert_eq!(b3(a.on.pressed(p)), b3(o.pressed.map_or(p, |f| f(o.of, v).0)), "{what}: pressed {p:?}");
        let (mut on, mut much) = (none(), 0.);
        let held = o.holds.is_some_and(|f| f(o.of, m, v, &mut on, &mut much));
        assert_eq!(a.on.holds(p).map(|(w, x)| (bits(&w), x.to_bits())), held.then(|| (cbits(&on), much.to_bits())), "{what}: holds {p:?}");
        assert_eq!(b3(a.on.tucked(p)), b3((o.tucked.unwrap())(o.of, v).0), "{what}: tucked {p:?}");
        assert_eq!(b3(a.on.cleared(p)), b3((o.cleared.unwrap())(o.of, v).0), "{what}: cleared {p:?}");
        assert_eq!(a.on.under(p, &cloth), (o.under.unwrap())(o.of, v, &ccloth), "{what}: under {p:?}");
        n += 13;
    }
    n
}
#[allow(dead_code)] pub fn unused() -> *mut c_void { null_mut() }
extern "C" { fn glove_make(m: M, r: *const CGloves, f: F, g: List<super::rigs::CTrs>, body: F, slot: Slot, threads: u32, out: *mut List<CFitted>, why: *mut Text) -> bool; }
/// The same of a pair of gloves.
pub fn hands(what: &str, r: &GlovesRecipe, f: &Figure, rng: &mut Rng) -> Result<usize, String> {
    let g = globals(&f.joints, &f.rest());
    let (mut names, mut cnames) = (vec!["Skin".to_string()], vec!["Skin".to_string()]);
    let at = work();
    let rust = relay_art::rig::glove::make(r, f, &g, f, &mut |n| number(&mut names, n));
    let took = (work() - at);
    let (mut keep, mut mem) = (Keep::default(), Mem::new());
    let m = &mut *mem as M;
    let (cf, cr, mut out, mut why) = (keep.figure(f), gloves(r), none(), null());
    unsafe {
        let cg = keep.pose(&g);
        let at = work();
        let ok = glove_make(m, &cr, &cf, cg, &cf, Slot { of: (&raw mut cnames).cast(), slot }, threads(), &mut out, &mut why);
        let mut both = TOOK.lock().unwrap();
        both[0] += took;
        both[1] += (work() - at);
        drop(both);
        // Where an edge of the leather touches itself the Rust goes on by either way, as its hash map happens to be laid (glove.rs, `keep`):
        // it is asked again for the other. The C always takes the last.
        let points = |x: &[Fitted]| x.iter().map(|x| x.mesh.positions.iter().map(|p| b3(*p)).collect::<Vec<_>>()).collect::<Vec<_>>();
        let mine: Vec<_> = out.get().iter().map(|c| take(&c.mesh).positions.iter().map(|p| b3(*p)).collect::<Vec<_>>()).collect();
        let mut rust = rust;
        for again in 1..=16 {
            if !ok || rust.as_ref().map_or(true, |x| points(x) == mine) { break }
            names = vec!["Skin".to_string()];
            rust = relay_art::rig::glove::make(r, f, &g, f, &mut |n| number(&mut names, n));
            println!("{what}: the Rust asked again, {again}");
        }
        let all = match rust { Ok(x) => { assert!(ok, "{what}: C says {}", text(why)); x } Err(e) => { assert!(!ok, "{what}: only the Rust says {e}"); assert_eq!(e, text(why), "{what}"); return Err(e) } };
        assert_eq!((names, all.len()), (cnames, out.n), "{what}: materials, how many");
        Ok(all.iter().zip(out.get()).map(|(a, c)| fitted(&format!("{what}: {}", a.name), a, c, f, m, &mut keep, rng)).sum())
    }
}
