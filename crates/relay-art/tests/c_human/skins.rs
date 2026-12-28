//! `c/human/rind.c` beside `src/rig/human/skin.rs`: skins cut out of a body, sewn, made even, unfolded and mirrored.

use super::both::*;
use super::mesh::c::{List, Mem, V3f};
use super::mesh::b3;
use super::rig::{none, text, Keep, Rng, Text};
use relay_art::rig::human::build::HumanRecipe;
use relay_art::rig::human::field::Field;
use relay_art::rig::human::skin::{Room, Skin};
use relay_art::rig::human::{self, body};
use relay_mesh::math::{add, dot, len, mul, sub, unit, V3};
use std::collections::HashSet;
use std::ffi::c_void;

type M = *mut Mem;
#[repr(C)] #[derive(Clone, Copy)] pub struct Rind { pub at: List<V3>, pub tris: List<[u32; 3]> }
#[repr(C)] #[derive(Clone, Copy)] pub struct RindRoom { at: V3, axes: [V3; 3], size: V3, cell: f32 }
#[repr(C)] #[derive(Clone, Copy)] pub struct Number { at: extern "C" fn(*const c_void, V3f) -> f32, of: *const c_void }
#[repr(C)] #[derive(Clone, Copy)] pub struct Stays { is: extern "C" fn(*const c_void, V3f, V3f) -> bool, of: *const c_void } // c: EdgeStays
#[repr(C)] #[derive(Clone, Copy)] pub struct Map3 { pub slots: List<[u32; 4]>, pub n: usize }
type R = *mut Rind;
type FF = *const FleshField;
extern "C" {
    fn rind_of(m: M, f: FF, r: *const RindRoom, threads: u32) -> Rind;
    pub fn rind_copy(m: M, r: *const Rind) -> Rind;
    fn rind_rims(m: M, r: R) -> List<(u32, u32)>;
    fn rind_score(m: M, r: R, s: Number, snap: f32, over: *mut List<u8>, on: *mut List<u8>, threads: u32);
    fn rind_keep(m: M, r: R, s: Number, snap: f32, threads: u32);
    fn rind_cap_loose(m: M, r: R, s: Number, near: f32);
    fn rind_sew(m: M, r: R, o: R, s: Number, near: f32) -> Text;
    fn rind_count(r: R, size: Number) -> f32;
    fn rind_even(m: M, r: R, f: FF, size: Number, rounds: usize, held: *const Map3, quick: bool, threads: u32);
    fn rind_unfold(r: R, f: FF, e: f32, fixed: Stays, threads: u32);
    fn rind_mirror(m: M, r: R) -> List<u32>;
    fn rind_mirror_apart(m: M, r: R) -> List<u32>;
    fn rind_largest(m: M, r: R, near: V3f);
}
pub type Num<'a> = &'a (dyn Fn(V3) -> f32 + Sync);
extern "C" fn ask(of: *const c_void, p: V3f) -> f32 { unsafe { (*of.cast::<Num>())(p.0) } }
extern "C" fn ask_stays(of: *const c_void, a: V3f, b: V3f) -> bool { unsafe { (*of.cast::<&dyn Fn(V3, V3) -> bool>())(a.0, b.0) } }
pub fn num(f: &Num) -> Number { Number { at: ask, of: std::ptr::from_ref(f).cast() } }
/// A set of places as C has it: any order of its slots will do, so long as each is found.
pub fn places(k: &mut Keep, s: &HashSet<[u32; 3]>) -> Map3 {
    let size = (s.len() * 2 + 2).next_power_of_two().max(64);
    let mut slots = vec![[0, 0, 0, u32::MAX]; size];
    for p in s {
        let mut h = (p[0] as u64).wrapping_mul(0x9e3779b97f4a7c15);
        h = (h ^ (h >> 29) ^ p[1] as u64).wrapping_mul(0xbf58476d1ce4e5b9);
        h = (h ^ (h >> 32) ^ p[2] as u64).wrapping_mul(0x94d049bb133111eb);
        let mut i = (h ^ (h >> 31)) as usize & (size - 1);
        while slots[i][3] != u32::MAX { i = (i + 1) & (size - 1) }
        slots[i] = [p[0], p[1], p[2], 0];
    }
    Map3 { slots: k.list(slots), n: s.len() }
}
pub fn same_skin(what: &str, a: &Skin, c: &Rind) {
    let (x, y): (Vec<_>, Vec<_>) = (a.at.iter().map(|p| b3(*p)).collect(), c.at.get().iter().map(|p| b3(*p)).collect());
    if x != y { let i = x.iter().zip(&y).position(|(a, b)| a != b); panic!("{what}: points, {} and {}, first at {i:?}", x.len(), y.len()) }
    assert!(a.tris == c.tris.get(), "{what}: triangles, {} and {}", a.tris.len(), c.tris.n);
}
fn bools(l: &List<u8>) -> Vec<bool> { l.get().iter().map(|x| *x != 0).collect() }

/// Half a body of one kind and its hand, made of its flesh, sewn at the wrist, made even and doubled.
pub fn made(what: &str, h: &HumanRecipe, r: &mut Rng, threads: u32) -> usize {
    let (mut mem, mut k) = (Mem::new(), Keep::default());
    let m: M = &mut *mem;
    let bones = h.bones().unwrap();
    let bs = body::Bones(&bones);
    let s = body::scale(&bs);
    let f = Field::new(body::pieces(h, &bs));
    let cf = flesh(&mut k, m, h, threads);
    let (lo, hi) = f.bounds();
    let (wrist, elbow) = (bs.at("hand_l"), bs.at("lowerarm_l"));
    let long = unit(sub(wrist, elbow));
    let side = unit(sub([0., -1., 0.], mul(long, dot([0., -1., 0.], long))));
    let big = len(sub(bs.at("middle_01_l"), wrist)) / 0.0855;
    let (cell, fc) = ((0.006 + r.f() * 0.006) * s, 0.0024 * big);
    let hand_at = add(wrist, mul(long, -0.014 * big));
    let rooms = [
        Room { at: [-2. * cell, lo[1], lo[2]], axes: [[1., 0., 0.], [0., 1., 0.], [0., 0., 1.]], size: [hi[0] + 2. * cell, hi[1] - lo[1], hi[2] - lo[2]], cell },
        Room { at: add(hand_at, add(mul(long, -4. * fc), add(mul(side, -0.075 * big), mul(relay_mesh::math::cross(long, side), -0.05 * big)))), axes: [long, side, relay_mesh::math::cross(long, side)], size: [0.25 * big, 0.17 * big, 0.12 * big], cell: fc },
    ];
    let mut c: Vec<Rind> = rooms.iter().map(|r| unsafe { rind_of(m, &cf, &RindRoom { at: r.at, axes: r.axes, size: r.size, cell: r.cell }, threads) }).collect();
    let mut a: Vec<Skin> = rooms.iter().map(|r| Skin::of(&f, r)).collect();
    let mut n = 0;
    let mut same = |w: &str, a: &Skin, c: &Rind| { same_skin(&format!("{what}: {w}"), a, c); n += a.at.len() + a.tris.len() };
    for i in 0..2 { same("cut out", &a[i], &c[i]) }
    let at_hand = |p: V3| if len(sub(p, wrist)) < 0.2 * big { dot(sub(p, hand_at), long) } else { -1. };
    let cuts: [(usize, Num, f32); 3] = [(0, &|p| p[0], cell * 0.3), (0, &|p| -at_hand(p) - cell * 0.5, cell * 0.25), (1, &|p| at_hand(p) - fc * 0.6, fc * 0.25)];
    for (i, f, snap) in &cuts {
        a[*i].keep(*f, *snap);
        unsafe { rind_keep(m, &mut c[*i], num(f), *snap, threads) };
        same("kept", &a[*i], &c[*i]);
        let near = [bs.at("pelvis"), bs.at("middle_02_l")][*i];
        human::largest(&mut a[*i], near);
        unsafe { rind_largest(m, &mut c[*i], V3f(near)) };
        same("its largest", &a[*i], &c[*i]);
    }
    assert_eq!(a[0].rims(), unsafe { rind_rims(m, &mut c[0]) }.get());
    // One cut through the legs, all its rims but one closed.
    let level: Num = &|p| 0.5 * lo[2] + 0.5 * bs.at("pelvis")[2] - p[2];
    let (mut x, mut y) = (a[0].clone(), unsafe { rind_copy(m, &c[0]) });
    x.keep(level, cell * 0.2);
    unsafe { rind_keep(m, &mut y, num(&level), cell * 0.2, threads) };
    x.cap_loose(level, cell);
    unsafe { rind_cap_loose(m, &mut y, num(&level), cell) };
    same("closed below", &x, &y);
    let e = x.sew(&a[1], &at_hand, cell * 1.5).err();
    let why = unsafe { rind_sew(m, &mut y, &mut c[1], num(&(&at_hand as Num)), cell * 1.5) };
    assert_eq!(e, (!why.is_null()).then(|| text(why)));
    let quick = r.f() < 0.4;
    let size: Num = &|p| (0.012 + 0.02 * (p[2] * 9.).sin().abs()) * s * if at_hand(p) > 0. { 0.4 } else { 1. };
    assert_eq!(a[0].count(size).to_bits(), unsafe { rind_count(&mut c[0], num(&size)) }.to_bits(), "{what}: count");
    let [body, hand] = &mut a[..] else { panic!() };
    let e = body.sew(hand, &at_hand, cell * 1.5).err();
    let (mut whole, mut other) = (c[0], c[1]);
    let why = unsafe { rind_sew(m, &mut whole, &mut other, num(&(&at_hand as Num)), cell * 1.5) };
    assert_eq!(e, (!why.is_null()).then(|| text(why)));
    same("sewn", body, &whole);
    let held: HashSet<[u32; 3]> = body.at.iter().filter(|p| p[2] > bs.at("pelvis")[2] + 0.3 * s || r.f() < 0.02).map(|p| p.map(f32::to_bits)).collect();
    let rounds = 1 + r.below(9);
    body.even(&f, size, rounds, &held, quick);
    let ch = places(&mut k, &held);
    unsafe { rind_even(m, &mut whole, &cf, num(&size), rounds, &ch, quick, threads) };
    same("made even", body, &whole);
    let cut: Num = &|p| if p[0] < 0.1 * s { p[2] - bs.at("pelvis")[2] - 0.2 * p[1] } else { f32::NAN };
    let (over, on) = body.score(cut, 0.004 * s);
    let (mut co, mut cn) = (none(), none());
    unsafe { rind_score(m, &mut whole, num(&cut), 0.004 * s, &mut co, &mut cn, threads) };
    same("cut", body, &whole);
    assert!(over == bools(&co) && on == bools(&cn), "{what}: sides of the cut");
    // Some of it folded over, so that there is something to unfold.
    for i in (0..body.at.len()).step_by(37) { let w = r.v(); let p = add(body.at[i], mul(w, 0.012 * s)); if body.at[i][0] > 0.01 { body.at[i] = p; unsafe { *whole.at.p.add(i) = p } } }
    let fixed: &dyn Fn(V3, V3) -> bool = &|a, b| cut(a).abs() < 1e-4 && cut(b).abs() < 1e-4;
    body.unfold(&f, 0.0006 * s, fixed);
    unsafe { rind_unfold(&mut whole, &cf, 0.0006 * s, Stays { is: ask_stays, of: std::ptr::from_ref(&fixed).cast() }, threads) };
    same("unfolded", body, &whole);
    let (mut x, mut y) = (body.clone(), unsafe { rind_copy(m, &whole) });
    assert!(human::mirror_apart(&mut x) == unsafe { rind_mirror_apart(m, &mut y) }.get());
    same("doubled apart", &x, &y);
    let mut y = whole;
    assert!(body.mirror() == unsafe { rind_mirror(m, &mut y) }.get());
    same("doubled", body, &y);
    n
}
