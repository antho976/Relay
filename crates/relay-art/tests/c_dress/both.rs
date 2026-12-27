//! What clothes hang on in C beside `src/rig/dress.rs` and `fit.rs`: the same garments of the Rust's making, on the same bodies, and every
//! weight of the answer. What the C is handed is what `make.rs` hands the Rust.

use super::mesh::c::{CMesh, List, Mem};
use super::rigs::{hang, CFigure, CHang, Keep, Rng, Share};
use relay_art::cloth::{sew::Ride, Sewn};
use relay_art::rig::{dress, fit, Figure, Hang};
use relay_mesh::math::V3;
use relay_mesh::Mesh;
use std::ptr::null;

pub type M = *mut Mem;
pub type F = *const CFigure;
pub type W = Vec<(u16, f32)>;
pub type Shares = List<Share>;
#[repr(C)] #[derive(Clone, Copy)] pub struct Grid { from: u32, n: [u32; 2], closed: bool }
#[repr(C)] #[derive(Clone, Copy)] pub struct Spot { grid: u32, at: [f32; 2] }
#[repr(C)] #[derive(Clone, Copy)] pub struct CRide { at: List<V3>, tris: List<[u32; 3]>, held: List<u32>, arm: bool, round: bool, grids: List<Grid>, on: List<Spot> }
#[repr(C)] #[derive(Clone, Copy)] pub struct CSewn { edges: List<V3>, at: List<V3>, arm: List<u8>, tris: List<[u32; 3]>, held: List<u32>, stuff: bool, fabric: [f64; 5], t: f32, ride: *const CRide, strap: bool }
#[repr(C)] #[derive(Clone, Copy)] pub struct Hangs { pub mesh: List<Shares>, pub sheet: List<Shares> }
#[repr(C)] #[derive(Clone, Copy)] pub struct Wish { m: [[f64; 10]; 10], n: usize, alone: f64 }
extern "C" {
    fn dress_weights(m: M, mesh: *const CMesh, s: *const CSewn, under: F, f: F, quick: bool, threads: u32) -> Hangs;
    fn dress_sewn_on(m: M, mesh: *const CMesh, sheet: *const CMesh, skin: *const List<CHang>, t: f32, threads: u32) -> List<Shares>;
    fn dress_few(m: M, w: Shares, n: usize, back: List<usize>) -> Shares;
    fn dress_back(m: M, f: F) -> List<usize>;
    fn dress_most(w: Shares, n: usize) -> Shares;
    fn dress_four(w: Shares) -> Shares;
    fn dress_round(m: M, tris: List<[u32; 3]>, n: usize) -> List<List<u32>>;
    fn dress_held(m: M, near: *const List<List<u32>>, own: List<Shares>, keep: List<f32>, times: usize, threads: u32) -> List<Shares>;
    fn dress_seen(m: M, f: F, threads: u32) -> List<[u32; 3]>;
    fn dress_hems(m: M, tris: List<[u32; 3]>) -> List<[u32; 2]>;
    fn dress_size(m: M, f: F) -> f32;
    fn dress_wish_place(w: *mut Wish, off: *const V3, n: usize, counts: f64);
    fn dress_wish_of(w: *const Wish, some: *const usize, n: usize) -> Wish;
    fn dress_wish_best(w: *const Wish, own: *const f64, hold: f64, out: *mut f64);
}
pub fn threads() -> u32 { std::env::var("THREADS").ok().and_then(|t| t.parse().ok()).unwrap_or(2) }
fn bits(w: &[(u16, f32)]) -> Vec<(u16, u32)> { w.iter().map(|(b, x)| (*b, x.to_bits())).collect() }
fn cbits(w: &Shares) -> Vec<(u16, u32)> { w.get().iter().map(|s| (s.bone, s.by.to_bits())).collect() }
pub fn give(k: &mut Keep, w: &[(u16, f32)]) -> Shares { k.list(w.iter().map(|(bone, by)| Share { bone: *bone, by: *by }).collect()) }
pub fn gives(k: &mut Keep, w: &[W]) -> List<Shares> { let v = w.iter().map(|w| give(k, w)).collect(); k.list(v) }
pub fn same_weights(what: &str, a: &[W], c: &List<Shares>) -> usize {
    assert_eq!(a.len(), c.n, "{what}: how many points");
    let bad: Vec<usize> = a.iter().zip(c.get()).enumerate().filter(|(_, (a, c))| bits(a) != cbits(c)).map(|x| x.0).collect();
    assert!(bad.is_empty(), "{what}: {} of {} points, first {}: {:?} and {:?}", bad.len(), a.len(), bad[0], a[bad[0]], c.get()[bad[0]].get());
    a.iter().map(Vec::len).sum()
}
pub fn sewn(k: &mut Keep, s: &Sewn) -> CSewn {
    let ride = s.ride.as_deref().map(|r: &Ride| {
        let c = CRide {
            at: k.list(r.at.clone()), tris: k.list(r.tris.clone()), held: k.list(r.held.clone()), arm: r.arm, round: r.round,
            grids: k.list(r.grids.iter().map(|(from, n, closed)| Grid { from: *from, n: *n, closed: *closed }).collect()), on: k.list(r.on.iter().map(|(grid, at)| Spot { grid: *grid, at: *at }).collect()),
        };
        k.one(c)
    }).unwrap_or(null());
    CSewn {
        edges: k.list(s.edges.clone()), at: k.list(s.points.iter().map(|p| p.0).collect()), arm: k.list(s.points.iter().map(|p| u8::from(p.1)).collect()), tris: k.list(s.tris.clone()), held: k.list(s.held.clone()),
        stuff: s.fabric.is_some(), fabric: s.fabric.map_or([0.; 5], |f| [f.weight, f.stretch, f.shear, f.bend, f.air]), t: s.t, ride, strap: s.strap,
    }
}

/// Fits of weights to places, made up.
pub fn wishes(r: &mut Rng, times: usize) -> usize {
    let mut n = 0;
    for i in 0..times {
        let many = r.below(12);
        let (mut a, mut c) = (fit::Wish::new(many), Wish { m: [[0.; 10]; 10], n: many.min(10), alone: 0. });
        for _ in 0..r.below(30) {
            let size = [1e-3, 0.1, 1.][r.below(3)];
            let off: Vec<V3> = (0..many.min(10)).map(|_| r.v().map(|x| x * size)).collect();
            let counts = [1., 6., 0.][r.below(3)];
            a.place(&off, counts);
            unsafe { dress_wish_place(&mut c, off.as_ptr(), off.len(), counts) }
        }
        let mut own = [0.; 10];
        for x in own.iter_mut().take(many) { *x = r.f() as f64 }
        let hold = [0.002, 0., 0.3][i % 3];
        let mut got = [0.; 10];
        unsafe { dress_wish_best(&c, own.as_ptr(), hold, got.as_mut_ptr()) }
        assert_eq!(a.best(&own, hold).map(f64::to_bits), got.map(f64::to_bits), "wish {i}");
        let some: Vec<usize> = (0..many.min(10)).filter(|_| r.f() < 0.6).collect();
        let (a, c) = (a.of(&some), unsafe { dress_wish_of(&c, some.as_ptr(), some.len()) });
        unsafe { dress_wish_best(&c, own.as_ptr(), hold, got.as_mut_ptr()) }
        assert_eq!(a.best(&own, hold).map(f64::to_bits), got.map(f64::to_bits), "some of wish {i}");
        n += 20;
    }
    n
}
/// Shares made up, cut down every way there is.
pub fn shares(r: &mut Rng, f: &Figure, times: usize) -> usize {
    let (mut k, mut mem) = (Keep::default(), Mem::new());
    let m: M = &mut *mem;
    let cf = k.figure(f);
    let back = dress::back(f);
    let cback = unsafe { dress_back(m, &cf) };
    assert_eq!(back.iter().map(|b| *b as usize).collect::<Vec<_>>(), cback.get());
    let mut n = 0;
    for i in 0..times {
        let mut bones: Vec<u16> = (0..r.below(12)).map(|_| if r.f() < 0.5 && !back.is_empty() { back[r.below(back.len())] } else { r.below(f.joints.len()) as u16 }).collect();
        let mut seen = std::collections::HashSet::new();
        bones.retain(|b| seen.insert(*b));
        let w: W = bones.iter().map(|b| (*b, match r.below(6) { 0 => 0.25, 1 => 0., _ => r.f() })).collect();
        let most = 1 + r.below(6);
        for (what, a, c) in [("few", dress::few(w.clone(), most, &back), unsafe { dress_few(m, give(&mut k, &w), most, cback) }), ("most", dress::most(w.clone(), most), unsafe { dress_most(give(&mut k, &w), most) }), ("four", dress::four(w.clone()), unsafe { dress_four(give(&mut k, &w)) })] {
            assert_eq!(bits(&a), cbits(&c), "{what} {i} of {w:?}");
            n += a.len();
        }
    }
    n
}

/// One garment on what is under it: its rings, its evening out, what of the body is seen, and its weights.
pub fn hung(what: &str, m_: &Mesh, s: &Sewn, under: &Figure, f: &Figure, quick: bool, r: &mut Rng, times: &mut [f64; 2]) -> (usize, Vec<W>) {
    let (mut k, mut mem) = (Keep::default(), Mem::new());
    let m: M = &mut *mem;
    let (cs, cu, cf, cm) = (sewn(&mut k, s), k.figure(under), k.figure(f), k.mesh(m_));
    let mut n = 0;
    unsafe {
        assert_eq!(relay_art::rig::poke::size(f).to_bits(), dress_size(m, &cf).to_bits(), "{what}: size");
        let near = dress::round(&s.tris, s.points.len());
        let cn = dress_round(m, cs.tris, s.points.len());
        assert!(near.len() == cn.n && near.iter().zip(cn.get()).all(|(a, c)| a.as_slice() == c.get()), "{what}: round");
        assert_eq!(relay_art::rig::wear::hems(&s.tris).iter().map(|e| [e.0, e.1]).collect::<Vec<_>>(), dress_hems(m, cs.tris).get(), "{what}: hems");
        assert_eq!(dress::seen(under), dress_seen(m, &cu, threads()).get(), "{what}: seen");
        let own: Vec<W> = s.points.iter().map(|_| (0..1 + r.below(4)).map(|i| ((i * 7 + r.below(6)) as u16, r.f())).collect()).collect();
        let keep: Vec<f32> = s.points.iter().map(|_| [0., 1., 0.002, 4.][r.below(4)]).collect();
        let co = gives(&mut k, &own);
        n += same_weights(&format!("{what}: held"), &dress::held(&near, own.clone(), &keep, 9), &dress_held(m, &cn, co, k.list(keep.clone()), 9, threads()));
        // On whatever hangs: the weights of the sheet need be none that a body has.
        let skin: Vec<Hang> = own.iter().cloned().map(relay_art::rig::hang).collect();
        let sheet = Figure { mesh: Mesh::from_triangles(s.points.iter().map(|p| p.0).collect(), &s.tris), skin, ..Default::default() };
        let (csheet, cskin) = (k.mesh(&sheet.mesh), k.list(sheet.skin.iter().map(hang).collect::<Vec<CHang>>()));
        let a = relay_art::threads::apart(threads() as usize, || dress::sewn_on(m_, &sheet, s.t)).unwrap();
        n += same_weights(&format!("{what}: sewn on"), &a, &dress_sewn_on(m, &cm, &csheet, &cskin, s.t, threads()));
        let t = std::time::Instant::now();
        let a = relay_art::threads::apart(threads() as usize, || dress::weights(m_, s, under, f, quick)).unwrap();
        times[0] += t.elapsed().as_secs_f64();
        let t = std::time::Instant::now();
        let c = dress_weights(m, &cm, &cs, &cu, &cf, quick, threads());
        times[1] += t.elapsed().as_secs_f64();
        n += same_weights(&format!("{what}: of its sheet"), &a.1, &c.sheet);
        n += same_weights(&format!("{what}: weights"), &a.0, &c.mesh);
        (n, a.0)
    }
}
