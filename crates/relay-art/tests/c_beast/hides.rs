//! What a beast is covered with, asked of both on a skin of its own and on places near it: how its hair lies, and the locks, scales and short
//! hairs strewn over it.

use super::both::*;
use super::mesh::c::{List, Mem, V3f};
use super::rig::{text, Keep, Rng, Text};
use relay_art::rig::beast::{self, build::BeastRecipe, coat::Hide, nap::{self, Nap}, strewn::{self, Strewn}, wing::Wing, bits};
use relay_mesh::math::{add, mul, unit, V3};
use std::ffi::c_void;

#[repr(C)] #[derive(Clone, Copy)] struct Where([f32; 5]);
#[repr(C)] #[derive(Clone, Copy)] struct CLie { way: V3, at: Where }
#[repr(C)] #[derive(Clone, Copy)] struct CHair { way: V3, long: f32, thick: f32 }
#[repr(C)] #[derive(Clone, Copy)] struct CLong { much: f32, long: f32, first: V3, stiff: f32, gap: f32, fall: V3, tail: bool }
#[repr(C)] #[derive(Clone, Copy)] struct Line { from: V3, to: V3, off: V3, over: V3, at: [Where; 2] }
#[repr(C)] #[derive(Clone, Copy)] struct CHide { plan: CPlan, head: CHead, size: f32, lines: List<Line>, crest: List<OverLine> }
#[repr(C)] #[derive(Clone, Copy)] struct CSpot { at: V3, n: V3, way: V3, size: f32, own: f32 }
#[repr(C)] #[derive(Clone, Copy)] struct Locks { is: bool, long: f32, cell: f32, from: List<u32>, of: List<u32> }
#[repr(C)] #[derive(Clone, Copy)] struct Map3 { slots: List<[u32; 4]>, n: usize }
#[repr(C)] #[derive(Clone, Copy)] struct CStrewn { spots: List<CSpot>, cells: Map3, next: List<u32>, cell: f32, locks: Locks }
#[repr(C)] #[derive(Clone, Copy)] struct Like { size: f32, way: V3 }
#[repr(C)] #[derive(Clone, Copy)] struct NapLike { way: V3, long: f32 }
#[repr(C)] #[derive(Clone, Copy)] struct Ask<T> { at: extern "C" fn(*const c_void, V3f, V3f) -> T, of: *const c_void }
#[repr(C)] #[derive(Clone, Copy)] struct NapHair { at: V3, n: V3, to: V3, side: V3, wide: f32, bow: f32, own: f32, clear: f32 }
#[repr(C)] #[derive(Clone, Copy)] struct CNap { hairs: List<NapHair>, from: List<u32>, of: List<u32>, cell: f32, eights: List<[f32; 88]> }
type C = *const CHide;
extern "C" {
    fn beast_hide(m: M, r: *const CRecipe, out: *mut CHide, why: *mut Text) -> bool;
    fn beast_fluff(h: C, at: List<V3>, tris: List<[u32; 3]>) -> f32;
    fn beast_lie(h: C, q: V3f, n: V3f) -> CLie;
    fn beast_hair(h: C, p: V3f, n: V3f) -> CHair;
    fn beast_way(h: C, q: V3f, n: V3f) -> V3f;
    fn beast_tuft(h: C, q: V3f) -> f32;
    fn beast_long(h: C, p: V3f) -> f32;
    fn beast_open(h: C, q: V3f) -> f32;
    fn beast_close(h: C, q: V3f) -> f32;
    fn beast_between(h: C, q: V3f) -> f32;
    fn beast_leather(h: C, q: V3f) -> F<2>;
    fn beast_bare(h: C, p: V3f) -> f32;
    fn beast_hangs(h: C, p: V3f, out: *mut CLong) -> bool;
    fn beast_falls(h: C, p: V3f, own: *const CLong) -> V3f;
    fn beast_scale(h: C, p: V3f) -> f32;
    fn strewn_over(m: M, at: List<V3>, tris: List<[u32; 3]>, on: List<u8>, like: Ask<Like>, reach: f32, seed: u32, threads: u32) -> CStrewn;
    fn strewn_as_locks(m: M, s: *mut CStrewn, long: f32, threads: u32);
    fn strewn_lock(s: *const CStrewn, p: V3f, n: V3f, long: f32) -> F<5>;
    fn strewn_scale(s: *const CStrewn, p: V3f, n: V3f) -> F<4>;
    fn nap_over(m: M, at: List<V3>, tris: List<[u32; 3]>, like: Ask<NapLike>, px: List<f32>, fine: f32, seed: u32, threads: u32) -> CNap;
    fn nap_on(s: *const CNap, p: V3f, n: V3f) -> F<4>;
}
extern "C" fn scales_like(of: *const c_void, p: V3f, n: V3f) -> Like { let h = unsafe { &*of.cast::<CHide>() }; Like { size: unsafe { beast_scale(h, p) }, way: unsafe { beast_lie(h, V3f(mul(p.0, 1. / h.size)), n) }.way } }
extern "C" fn locks_like(of: *const c_void, p: V3f, n: V3f) -> Like { let h = unsafe { &*of.cast::<CHide>() }; let x = unsafe { beast_hair(h, p, n) }; Like { size: (x.long * 0.30).clamp(0.0085 * h.size, 0.034 * h.size), way: x.way } }
extern "C" fn nap_like(of: *const c_void, p: V3f, n: V3f) -> NapLike { let h = unsafe { &*of.cast::<CHide>() }; let x = unsafe { beast_hair(h, p, n) }; NapLike { way: x.way, long: x.long } }

pub fn hides(what: &str, r: &BeastRecipe, d: &mut Rng) -> usize {
    let (mut mem, mut k) = (Mem::new(), Keep::default());
    let m: M = &mut *mem;
    let c = recipe(&mut k, r);
    let mut ch: CHide = unsafe { std::mem::zeroed() };
    let mut why: Text = std::ptr::null();
    assert!(unsafe { beast_hide(m, &c, &mut ch, &mut why) }, "{what}: {}", text(why));
    let h = Hide::new(r).unwrap();
    let ww = |w: &beast::coat::Whereabouts| [w.over, w.down, w.tail, w.along, w.head];
    let (mut a, mut b) = (Bits::default(), Bits::default());
    for l in &h.lines { a.f(&l.from).f(&l.to).f(&l.off).f(&l.over).f(&ww(&l.at[0])).f(&ww(&l.at[1])); }
    for l in ch.lines.get() { b.f(&l.from).f(&l.to).f(&l.off).f(&l.over).f(&l.at[0].0).f(&l.at[1].0); }
    let mut n = same(&format!("{what}: lines"), &a, &b);
    // ---- at places near it and on its skin
    let mut small = r.clone();
    small.tris = 6000;
    small.shapes.clear();
    let skin = beast::make(&small, &[]).ok().map(|x| x.parts.into_iter().next().unwrap());
    let mut at: Vec<V3> = places(&h.head, d, 1200).iter().map(|q| mul(*q, h.size)).collect();
    if let Some(s) = &skin { for v in s.at.iter().step_by(1 + s.at.len() / 3000) { at.push(add(*v, mul(d.v(), 0.004 * h.size))) } }
    for p in &at {
        let nn = unit(d.v());
        let q = mul(*p, 1. / h.size);
        let (mut a, mut b) = (Bits::default(), Bits::default());
        let (lie, x) = (h.lie(q, nn), h.hair(*p, nn));
        a.f(&lie.0).f(&ww(&lie.1)).f(&x.way).f(&[x.long, x.thick]).f(&h.way(q, nn)).f(&[h.tuft(q), h.long(*p), h.open(q), h.close(q), h.between(q), h.bare(*p), h.scale(*p)]).f(&h.leather(q));
        let hangs = h.hangs(*p);
        if let Some(l) = &hangs { a.f(&[l.much, l.long, l.stiff, l.gap]).f(&l.first).f(&l.fall).u(l.tail as usize).f(&h.falls(*p, l)).f(&h.falls(add(*p, mul(d.v(), 0.2 * h.size)), l)); }
        let mut dd = 0;
        let _ = &mut dd;
        unsafe {
            let (v, u, w) = (V3f(q), V3f(nn), V3f(*p));
            let (lie, x) = (beast_lie(&ch, v, u), beast_hair(&ch, w, u));
            b.f(&lie.way).f(&lie.at.0).f(&x.way).f(&[x.long, x.thick]).f(&beast_way(&ch, v, u).0).f(&[beast_tuft(&ch, v), beast_long(&ch, w), beast_open(&ch, v), beast_close(&ch, v), beast_between(&ch, v), beast_bare(&ch, w), beast_scale(&ch, w)]).f(&beast_leather(&ch, v).0);
            let mut l: CLong = std::mem::zeroed();
            if beast_hangs(&ch, w, &mut l) {
                b.f(&[l.much, l.long, l.stiff, l.gap]).f(&l.first).f(&l.fall).u(l.tail as usize).f(&beast_falls(&ch, w, &l).0);
                // The same far place is not known here: it is asked again of both below.
                if hangs.is_some() { a.0.truncate(a.0.len() - 3) }
            }
        }
        n += same(&format!("{what}: at {q:?}"), &a, &b);
        if let Some(l) = &hangs {
            let far = add(*p, mul(d.v(), 0.2 * h.size));
            let cl = CLong { much: l.much, long: l.long, first: l.first, stiff: l.stiff, gap: l.gap, fall: l.fall, tail: l.tail };
            assert_eq!(h.falls(far, l).map(f32::to_bits), unsafe { beast_falls(&ch, V3f(far), &cl) }.0.map(f32::to_bits), "{what}: falls");
        }
    }
    let Some(s) = skin else { return n };
    let (ca, ct) = (List::of(&s.at), List::of(&s.tris));
    assert_eq!(h.fluff(&s.at, &s.tris).to_bits(), unsafe { beast_fluff(&ch, ca, ct) }.to_bits(), "{what}: fluff");
    // ---- strewn over it
    let of: *const c_void = std::ptr::from_ref(&ch).cast();
    let on: Vec<u8> = (0..s.tris.len()).map(|i| u8::from(i % 5 != 0)).collect();
    let near: Vec<(V3, V3)> = (0..6000).map(|i| { let t = s.tris[(i * 7919) % s.tris.len()].map(|v| s.at[v as usize]); let (u, v) = (d.f(), d.f()); let p = add(mul(t[0], 1. - u), add(mul(t[1], u * (1. - v)), mul(t[2], u * v))); (add(p, mul(d.v(), 0.002 * h.size)), unit(add(unit(relay_mesh::math::cross(relay_mesh::math::sub(t[1], t[0]), relay_mesh::math::sub(t[2], t[0]))), mul(d.v(), 0.3)))) }).collect();
    let scales = |p: V3, n: V3| (h.scale(p), h.lie(mul(p, 1. / h.size), n).0);
    let locks = |p: V3, n: V3| { let x = h.hair(p, n); ((x.long * 0.30).clamp(0.0085 * h.size, 0.034 * h.size), x.way) };
    let spots = |s: &Strewn| { let mut b = Bits::default(); b.f(&[s.cell]).u(s.spots.len()); for x in &s.spots { b.f(&x.at).f(&x.n).f(&x.way).f(&[x.size, x.own]); } b };
    let c_spots = |s: &CStrewn| { let mut b = Bits::default(); b.f(&[s.cell]).u(s.spots.n); for x in s.spots.get() { b.f(&x.at).f(&x.n).f(&x.way).f(&[x.size, x.own]); } b };
    for (kind, reach, some) in [("scales", 1.6f32, false), ("scales", 2.1, true), ("locks", strewn_long(), false)] {
        let seed = d.below(99) as u32;
        let which = |t: usize| !some || on[t] != 0;
        let con = if some { List::of(&on) } else { super::rig::none() };
        let (a, mut b) = if kind == "scales" { (Strewn::over(&s.at, &s.tris, &which, &scales, reach, seed), unsafe { strewn_over(m, ca, ct, con, Ask { at: scales_like, of }, reach, seed, 8) }) }
            else { (Strewn::over(&s.at, &s.tris, &which, &locks, reach, seed), unsafe { strewn_over(m, ca, ct, con, Ask { at: locks_like, of }, reach, seed, 8) }) };
        n += same(&format!("{what}: {kind}"), &spots(&a), &c_spots(&b));
        let asked = |a: &Strewn, c: &CStrewn, how: &str| {
            let (mut x, mut y) = (Bits::default(), Bits::default());
            for (p, q) in &near { x.f(&strewn::lock(a, *p, *q, 3.2)).f(&strewn::scale(a, *p, *q)); unsafe { y.f(&strewn_lock(c, V3f(*p), V3f(*q), 3.2).0).f(&strewn_scale(c, V3f(*p), V3f(*q)).0) }; }
            same(&format!("{what}: {kind} {how}"), &x, &y)
        };
        n += asked(&a, &b, "asked");
        let a = a.as_locks(3.2);
        unsafe { strewn_as_locks(m, &mut b, 3.2, 8) };
        if let Some(l) = &a.locks { assert!(l.from == b.locks.from.get() && l.of == b.locks.of.get() && l.cell.to_bits() == b.locks.cell.to_bits(), "{what}: {kind} ready") }
        n += asked(&a, &b, "ready");
    }
    // ---- short hair
    let px: Vec<f32> = (0..s.tris.len() - 3).map(|i| [0.0004, 0.001, 0.003][i % 3] * h.size).collect();
    let fine = 0.00055 * h.size.clamp(0.25, 2.5).sqrt();
    let like = |p: V3, n: V3| { let x = h.hair(p, n); (x.way, x.long) };
    let a = Nap::over(&s.at, &s.tris, &like, &px, fine, 3);
    let c = unsafe { nap_over(m, ca, ct, Ask { at: nap_like, of }, List::of(&px), fine, 3, 8) };
    let (mut x, mut y) = (Bits::default(), Bits::default());
    let hair = |b: &mut Bits, v: [V3; 4], f: [f32; 4]| { for p in v { b.f(&p); } b.f(&f); };
    for i in &a.hairs { hair(&mut x, [i.at, i.n, i.to, i.side], [i.wide, i.bow, i.own, i.clear]) }
    for i in c.hairs.get() { hair(&mut y, [i.at, i.n, i.to, i.side], [i.wide, i.bow, i.own, i.clear]) }
    n += same(&format!("{what}: short hairs"), &x, &y);
    assert!(a.from == c.from.get() && a.of == c.of.get() && a.cell.to_bits() == c.cell.to_bits(), "{what}: short hairs' boxes");
    let (mut x, mut y) = (Bits::default(), Bits::default());
    for (p, q) in &near { x.f(&a.on(*p, *q)); y.f(&unsafe { nap_on(&c, V3f(*p), V3f(*q)) }.0); }
    n + same(&format!("{what}: short hair asked"), &x, &y)
}
fn strewn_long() -> f32 { 3.2 }
#[allow(unused_imports)] use {bits as _, nap as _, Wing as _};
