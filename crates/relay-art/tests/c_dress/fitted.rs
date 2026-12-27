//! What shoes and gloves are put together with, `c/dress/fitted.c` and `trim.c` beside `src/rig/fitted`: made up straps, laces, buckles,
//! tongues and limbs, and garments moved over them. Both are asked the same questions by the same words.

use super::both::{threads, M};
use super::mesh::c::{CMesh, List, Mem, V3f};
use super::mesh::{same, take};
use super::rigs::{fs, text, vs, Keep, Rng, Text};
use relay_art::rig::fitted::{self, trim, Bits, Limb, Mats, Of};
use relay_mesh::math::{add, cross, mul, unit, V3};
use relay_mesh::Mesh;
use std::ffi::c_void;
use std::ptr::{from_ref, null, null_mut};

#[repr(C)] pub struct CBits { at: List<V3>, by: List<V3>, low: List<f32>, tris: List<[u32; 3]>, of: List<u32>, inner: List<u8> }
#[repr(C)] #[derive(Clone, Copy)] pub struct S2 { at: V3, out: V3 }
#[repr(C)] #[derive(Clone, Copy)] pub struct S3 { at: V3, out: V3, by: V3 }
#[repr(C)] #[derive(Clone, Copy)] pub struct On { of: *const c_void, at: extern "C" fn(*const c_void, f32, f32) -> S2 }
#[repr(C)] #[derive(Clone, Copy)] pub struct Wide { of: *const c_void, at: extern "C" fn(*const c_void, f32) -> f32 }
#[repr(C)] pub struct CBand { on: On, wide: Wide, high: f32, thick: f32, many: usize, ring: bool }
#[repr(C)] #[derive(Clone, Copy)] pub struct LeafOn { of: *const c_void, at: extern "C" fn(*const c_void, f32, f32) -> S3 }
#[repr(C)] pub struct CTrack { on: On, long: f32, ring: bool, shut: f32 }
#[repr(C)] pub struct CWay { at: List<S2>, far: List<f32> }
#[repr(C)] pub struct CMats { own: Text, trim: Text, lining: Text, sole: Text, heel: Text, lace: Text, metal: Text, thread: Text }
#[repr(C)] pub struct Slot { of: *mut c_void, slot: extern "C" fn(*mut c_void, Text) -> u32 }
#[repr(C)] pub struct CLimb { r: List<f32>, from: f32, to: f32 }
#[repr(C)] pub struct Feel { of: *const c_void, far: extern "C" fn(*const c_void, f32, f32, *mut f32) -> bool }
#[repr(C)] pub struct MoveTo { of: *const c_void, to: extern "C" fn(*const c_void, usize, V3f) -> V3f }
type B = *mut CBits;
extern "C" {
    fn fitted_mesh(m: M, o: *const CBits, at: List<V3>, flip: bool, mats: *const CMats, slot: Slot) -> CMesh;
    fn fitted_limb(m: M, from: f32, to: f32, usual: f32, even: usize, feel: Feel, threads: u32) -> CLimb;
    fn fitted_limb_at(l: *const CLimb, z: f32, a: f32) -> f32;
    fn fitted_sides(m: M, mesh: *const CMesh, part: List<u32>, which: u32, high: f32) -> List<f32>;
    fn fitted_moved(m: M, mesh: *mut CMesh, part: List<u32>, which: u32, t: f32, to: MoveTo);
    fn fitted_way(m: M, at: List<S2>) -> CWay;
    fn fitted_way_long(w: *const CWay) -> f32;
    fn fitted_way_at(w: *const CWay, s: f32) -> S2;
    fn fitted_stitches(m: M, o: B, way: List<S2>, long: f32, gap: f32, r: f32, low: f32);
    fn fitted_bank(m: M, o: B, hi: *const V3, lo: *const V3, of: u32, by: V3f);
    fn fitted_cord(m: M, o: B, at: List<V3>, r: f32, sides: usize, of: u32, hung: *const V3);
    fn fitted_eyelet(m: M, o: B, at: V3f, n: V3f, r: f32);
    fn fitted_band(m: M, o: B, k: f32, b: *const CBand, of: u32, stitch: bool);
    fn fitted_buckle(m: M, o: B, at: V3f, along: V3f, out: V3f, wide: f32, long: f32, r: f32);
    fn fitted_leaf(m: M, o: B, at: LeafOn, across: usize, up: usize, thick: f32, of: u32);
    fn fitted_strap(m: M, o: B, k: f32, t: *const CTrack, wide: f32, high: f32, buckled: bool, stitch: bool);
    fn fitted_turn(e: List<[f32; 2]>, u: f32) -> f32;
}
const ALL: [Of; 10] = [Of::Upper, Of::Trim, Of::Lining, Of::Elastic, Of::Welt, Of::Sole, Of::Heel, Of::Thread, Of::Lace, Of::Metal];
fn which(o: Of) -> u32 { ALL.iter().position(|x| *x == o).unwrap() as u32 }

/// A bumpy limb a strap goes round, or a way over it.
struct Bump { r: [f32; 3], turn: f32, up: V3, wide: f32 }
impl Bump {
    fn at(&self, u: f32, x: f32) -> (V3, V3) {
        let a = u * self.turn;
        let r = self.r[0] * (1. + self.r[1] * (a * 3.).cos() + self.r[2] * (x * 40.).sin());
        let out = unit(add([a.cos(), a.sin(), 0.], mul(self.up, 0.3)));
        (add([r * a.cos(), r * a.sin(), 0.4], mul(unit(self.up), x)), out)
    }
    fn wide(&self, u: f32) -> f32 { self.wide * (1. + 0.3 * (u * 5.).sin()) }
    fn leaf(&self, u: f32, v: f32) -> (V3, V3, V3) { let (p, n) = self.at(v * 0.2, u * self.wide); (p, n, add(p, [0., 0., u * 0.01])) }
}
extern "C" fn on(of: *const c_void, u: f32, x: f32) -> S2 { let (at, out) = unsafe { &*of.cast::<Bump>() }.at(u, x); S2 { at, out } }
extern "C" fn wide(of: *const c_void, u: f32) -> f32 { unsafe { &*of.cast::<Bump>() }.wide(u) }
extern "C" fn leaf(of: *const c_void, u: f32, v: f32) -> S3 { let (at, out, by) = unsafe { &*of.cast::<Bump>() }.leaf(u, v); S3 { at, out, by } }
extern "C" fn slot(of: *mut c_void, s: Text) -> u32 { let v = unsafe { &mut *of.cast::<Vec<String>>() }; put(v, &text(s)) }
fn put(v: &mut Vec<String>, s: &str) -> u32 { v.push(s.into()); (v.len() * 7) as u32 }

fn alike(what: &str, a: &Bits, c: &CBits) -> usize {
    assert!(vs(&a.at) == vs(c.at.get()), "{what}: points, {} and {}, first {:?}", a.at.len(), c.at.n, vs(&a.at).iter().zip(vs(c.at.get())).position(|(a, c)| *a != c));
    assert!(vs(&a.by) == vs(c.by.get()) && fs(&a.low) == fs(c.low.get()), "{what}: what its points go by");
    assert!(a.tris == c.tris.get(), "{what}: triangles, first {:?}", a.tris.iter().zip(c.tris.get()).position(|(a, c)| a != c));
    assert!(a.of.iter().map(|o| which(*o)).eq(c.of.get().iter().copied()) && a.inner.iter().map(|x| u8::from(*x)).eq(c.inner.get().iter().copied()), "{what}: what they are of");
    a.at.len() + a.tris.len()
}
/// Everything a shoe is shut with, one on the other.
pub fn trims(r: &mut Rng, times: usize) -> usize {
    let mut n = 0;
    for i in 0..times {
        let (mut k, mut mem) = (Keep::default(), Mem::new());
        let m: M = &mut *mem;
        let mut a = Bits::default();
        let mut c: CBits = unsafe { std::mem::zeroed() };
        let o: B = &mut c;
        let b = Bump { r: [0.03 + r.f() * 0.06, r.s() * 0.2, r.s() * 0.1], turn: [std::f32::consts::TAU, 1., 0.3][r.below(3)], up: if i % 5 == 0 { [0., 0., 1.] } else { [r.s() * 0.3, r.s() * 0.3, 1.] }, wide: 0.004 + r.f() * 0.03 };
        let (of, scale) = (from_ref(&b).cast::<c_void>(), 0.4 + r.f());
        for _ in 0..6 {
            let kind = ALL[r.below(10)];
            let what = r.below(8);
            let name = format!("{i}: {what}");
            match what {
                0 => {
                    let way: Vec<(V3, V3)> = (0..1 + r.below(20)).map(|i| b.at(i as f32 / 20., r.s() * 0.002)).collect();
                    let cw = k.list(way.iter().map(|w| S2 { at: w.0, out: w.1 }).collect::<Vec<_>>());
                    let (long, gap, rr, low) = (0.003 * scale, 0.0014 * scale, 0.00045, r.f());
                    trim::stitches(&mut a, &way, long, gap, rr, low);
                    unsafe { fitted_stitches(m, o, cw, long, gap, rr, low) };
                    let (w, c) = (trim::Way::new(way), unsafe { fitted_way(m, cw) });
                    assert_eq!(w.long().to_bits(), unsafe { fitted_way_long(&c) }.to_bits(), "{name}");
                    for s in [0., w.long(), w.long() * r.f(), -1., 9.] { let (p, q) = (w.at(s), unsafe { fitted_way_at(&c, s) }); assert_eq!(vs(&[p.0, p.1]), vs(&[q.at, q.out]), "{name} at {s}") }
                }
                1 => {
                    let mut some = || -> [V3; 4] { std::array::from_fn(|_| r.v()) };
                    let (hi, lo) = (some(), some());
                    let by = r.v();
                    trim::bank(&mut a, hi, lo, kind, by);
                    unsafe { fitted_bank(m, o, hi.as_ptr(), lo.as_ptr(), which(kind), V3f(by)) }
                }
                2 => {
                    let mut p = r.v();
                    let at: Vec<V3> = (0..r.below(12)).map(|_| { p = add(p, mul(if r.below(4) == 0 { [0., 0., 1.] } else { r.v() }, 0.01)); p }).collect();
                    let (sides, hung) = (3 + r.below(6), (r.below(2) == 0).then(|| r.v()));
                    trim::cord(&mut a, &at, 0.002, sides, kind, hung);
                    unsafe { fitted_cord(m, o, k.list(at), 0.002, sides, which(kind), hung.as_ref().map_or(null(), from_ref)) }
                }
                3 => { let (p, q) = b.at(r.f(), 0.); trim::eyelet(&mut a, p, q, 0.003 * scale); unsafe { fitted_eyelet(m, o, V3f(p), V3f(q), 0.003 * scale) } }
                4 => {
                    let (high, thick, many, ring, stitch) = (0.002 * r.f(), 0.003 * r.f(), 3 + r.below(40), r.below(2) == 0, r.below(2) == 0);
                    trim::band(&mut a, scale, &trim::Band { on: &|u, x| b.at(u, x), wide: &|u| b.wide(u), high, thick, many, ring }, kind, stitch);
                    unsafe { fitted_band(m, o, scale, &CBand { on: On { of, at: on }, wide: Wide { of, at: wide }, high, thick, many, ring }, which(kind), stitch) }
                }
                5 => {
                    let (p, q) = b.at(r.f(), 0.);
                    let along = cross(q, [0., 0., 1.]);
                    trim::buckle(&mut a, p, along, q, [0.02, 0.019 * scale], 0.0016);
                    unsafe { fitted_buckle(m, o, V3f(p), V3f(along), V3f(q), 0.02, 0.019 * scale, 0.0016) }
                }
                6 => {
                    let (x, y, t) = (2 + r.below(8), 1 + r.below(9), 0.004 * r.f());
                    trim::leaf(&mut a, &|u, v| b.leaf(u, v), [x, y], t, kind);
                    unsafe { fitted_leaf(m, o, LeafOn { of, at: leaf }, x, y, t, which(kind)) }
                }
                _ => {
                    let (long, ring, shut, buckled, stitch) = (0.05 + 0.4 * r.f(), r.below(2) == 0, r.f(), r.below(3) > 0, r.below(2) == 0);
                    trim::strap(&mut a, scale, &trim::Track { on: Box::new(|u, x| b.at(u, x)), long, ring, shut }, b.wide, 0.0016, buckled, stitch);
                    unsafe { fitted_strap(m, o, scale, &CTrack { on: On { of, at: on }, long, ring, shut }, b.wide, 0.0016, buckled, stitch) }
                }
            }
            n += alike(&name, &a, unsafe { &*o });
        }
        // Some of it is behind something, and it becomes a mesh.
        for (t, x) in a.inner.iter_mut().enumerate() { if r.below(3) == 0 { *x = true; unsafe { *(*o).inner.p.add(t) = 1 } } }
        let mut name = |i: usize| (r.below(3) > 0).then(|| ["Felt", "Hide", "Wool", "Rubber", "Wood", "Cord", "Brass", "Silk"][i]);
        let mats = Mats { own: "Calf", trim: name(1), lining: name(2), sole: name(3), heel: name(4), lace: name(5), metal: name(6), thread: name(7) };
        let mut give = |s: Option<&str>| s.map_or(null(), |s| k.text(s));
        let cm = CMats { own: give(Some("Calf")), trim: give(mats.trim), lining: give(mats.lining), sole: give(mats.sole), heel: give(mats.heel), lace: give(mats.lace), metal: give(mats.metal), thread: give(mats.thread) };
        let at: Vec<V3> = a.at.iter().map(|p| [-p[0], p[1], p[2] + 1.]).collect();
        let (mut s, mut cs): (Vec<String>, Vec<String>) = Default::default();
        let x = a.mesh(at.clone(), i % 2 == 0, &mats, &mut |m| put(&mut s, m));
        let y = unsafe { fitted_mesh(m, o, k.list(at), i % 2 == 0, &cm, Slot { of: (&raw mut cs).cast(), slot }) };
        assert_eq!(s, cs, "{i}: slots");
        if x.faces() > 0 { same(&format!("{i}: mesh"), &x, &take(&y)) }
        n += x.faces();
        let mut far = 0.;
        let e: Vec<(f32, f32)> = (0..2 + r.below(9)).map(|_| { let x = (far, r.s()); far += r.f() * [1., 0.][usize::from(r.below(5) == 0)]; x }).collect();
        let ce = k.list(e.iter().map(|e| [e.0, e.1]).collect::<Vec<_>>());
        for u in [0., 1., r.f(), r.f(), -0.3, 2.] { assert_eq!(trim::turn(&e, u).to_bits(), unsafe { fitted_turn(ce, u) }.to_bits(), "{i}: turn"); n += 1 }
        let _: *mut c_void = null_mut();
    }
    n
}
/// A limb with holes in what is felt of it.
struct Skin { gone: [f32; 4], r: f32, seed: f32 }
impl Skin {
    fn far(&self, z: f32, a: f32) -> Option<f32> {
        let open = (z * self.gone[0] + self.seed).sin() > self.gone[1] && (a + self.seed).cos() > self.gone[2];
        (!open).then(|| if (z * 91. + a * 17.).sin() > self.gone[3] { f32::NAN } else { self.r * (1. + 0.2 * (a * 2. + z * 9.).sin()) })
    }
}
extern "C" fn feel(of: *const c_void, z: f32, a: f32, o: *mut f32) -> bool { unsafe { &*of.cast::<Skin>() }.far(z, a).map(|x| unsafe { *o = x }).is_some() }
pub fn limbs(r: &mut Rng, times: usize) -> usize {
    let mut n = 0;
    for i in 0..times {
        let mut mem = Mem::new();
        let s = Skin { gone: [r.f() * 60., r.s(), r.s() * 1.2, 0.8 + r.f() * 0.4], r: 0.05, seed: r.f() * 9. };
        let (from, to, even) = (r.s(), r.s() + 2.1, r.below(7));
        let a = Limb::new(from, to, 0.04, even, |z, a| s.far(z, a));
        let c = unsafe { fitted_limb(&mut *mem, from, to, 0.04, even, Feel { of: from_ref(&s).cast(), far: feel }, threads()) };
        assert!(fs(&a.r) == fs(c.r.get()) && a.from == c.from && a.to == c.to, "limb {i}");
        for _ in 0..60 { let (z, t) = (from + r.s() * 3., r.s() * 20.); assert_eq!(a.at(z, t).to_bits(), unsafe { fitted_limb_at(&c, z, t) }.to_bits(), "limb {i} at {z}, {t}") }
        n += a.r.len() + 60;
    }
    n
}
extern "C" fn goes(of: *const c_void, v: usize, p: V3f) -> V3f { V3f(gone(unsafe { *of.cast::<f32>() }, v, p.0)) }
fn gone(by: f32, v: usize, p: V3) -> V3 { let s = by * (1. + (v % 3) as f32 * 0.1); [p[0] * (1. + s * (p[2] * 7.).sin()), p[1] * (1. - s), p[2] + s * 0.05 * p[0]] }
/// Garments that something fitted goes into or under: which leg is which, and moved.
pub fn moves(what: &str, m_: &Mesh, r: &mut Rng) -> usize {
    let (mut k, mut mem) = (Keep::default(), Mem::new());
    let m: M = &mut *mem;
    let (lo, hi) = m_.positions.iter().fold((f32::MAX, f32::MIN), |(a, b), p| (a.min(p[2]), b.max(p[2])));
    let cm = k.mesh(m_);
    let mut n = 0;
    for part in [vec![1u32; m_.faces()], (0..m_.faces() as u32).map(|t| t / 40 % 2).collect()] {
        let cp = k.list(part.clone());
        for high in [lo + (hi - lo) * 0.3, lo + (hi - lo) * 0.8, 9., -9.] { let a = fitted::sides(m_, &part, 1, high); assert!(fs(&a) == fs(unsafe { fitted_sides(m, &cm, cp, 1, high) }.get()), "{what}: sides under {high}"); n += a.len() }
        for t in [0., 0.002] {
            let by = r.s() * 0.6;
            let (mut a, mut c) = (m_.clone(), unsafe { super::mesh::c::mesh_copy(m, &cm) });
            fitted::moved(&mut a, &part, 1, t, &|v, p| gone(by, v, p));
            unsafe { fitted_moved(m, &mut c, cp, 1, t, MoveTo { of: from_ref(&by).cast(), to: goes }) }
            same(&format!("{what}: moved"), &a, &take(&c));
            n += a.vertices();
        }
    }
    n
}
