//! `c/human` beside `src/rig/human` and `src/rig/grow.rs`: what a person is told to be, given to both, and each bit of what comes of it.

use super::mesh::c::{CMesh, List, Mem, V3f};
use super::mesh::{b, b3};
use super::rig::{none, text, vs, fs, CFigure, Keep, NearAsk, Rng, Share, SkelBone, Text};
use rayon::prelude::*;
use relay_art::rig::grow::{self, Form, Lump};
use relay_art::rig::human::build::{HumanRecipe, Hair, BODY, FACE, KINDS};
use relay_art::rig::human::field::{Cast, Field, Limb, Node, Part, Path, Piece, Press, Ring, Shape, What};
use relay_art::rig::human::{body, foot, hand, mould, roll, strand, words, stand};
use relay_mesh::math::{add, mul, V3};
use std::ffi::c_void;
use std::ptr::{null, null_mut};
use std::sync::Arc;

type M = *mut Mem;
#[repr(C)] #[derive(Clone, Copy)] pub struct D3(pub [f64; 3]);
#[repr(C)] #[derive(Clone, Copy)] pub struct CForm { is: u32, a: V3, b: V3, ra: f32, rb: f32, turn: [V3; 3] }
#[repr(C)] #[derive(Clone, Copy)] pub struct CLump { pub form: CForm, pub bone: u16, pub mat: u32, pub melt: f32, pub hollow: bool }
#[repr(C)] #[derive(Clone, Copy)] pub struct Lost { which: usize, much: f32 }
#[repr(C)] #[derive(Clone, Copy)] pub struct CGrown { mesh: CMesh, dropped: usize, lost: List<Lost> }
#[repr(C)] #[derive(Clone, Copy)] pub struct GrowBone { bone: u16, lines: List<[V3; 2]> }
#[repr(C)] #[derive(Clone, Copy)] pub struct CShape { pub is: u32, pub form: CForm, pub of: [*const c_void; 6] }
#[repr(C)] #[derive(Clone, Copy)] pub struct CWhat { pub is: u32, pub by: f32, pub press: *const c_void, pub of: *const c_void, pub flipped: bool }
#[repr(C)] #[derive(Clone, Copy, Debug, PartialEq)] pub struct CPart { is: u32, n: u16 }
#[repr(C)] #[derive(Clone, Copy)] pub struct Flesh { shape: CShape, what: CWhat, part: CPart, lo: V3, hi: V3 }
#[repr(C)] #[derive(Clone, Copy)] pub struct FleshField { pub pieces: List<Flesh>, lo: V3, n: [usize; 3], start: List<usize>, near: List<u16>, block: f32 }
#[repr(C)] #[derive(Clone, Copy)] pub struct CMold { pub lo: V3, pub cell: f32, pub n: [usize; 3], pub far: List<f32> }      // c: Mold
#[repr(C)] #[derive(Clone, Copy)] pub struct CNode { at: V3, r: [f32; 4], square: f32 }
#[repr(C)] #[derive(Clone, Copy)] pub struct StrandAt { at: V3, out: V3, wide: f32, high: f32, deep: f32 }
#[repr(C)] #[derive(Clone, Copy)] pub struct CNail { at: V3, way: V3, up: V3, wide: f32, long: f32 }
#[repr(C)] #[derive(Clone, Copy)] pub struct Nails([CNail; 5]);
#[repr(C)] #[derive(Clone, Copy)] pub struct Mould { at: List<V3>, faces: List<[u32; 4]>, fine: List<u8>, fingers: List<[f32; 6]>, toes: [[V3; 4]; 5] }
#[repr(C)] #[derive(Clone, Copy)] pub struct Digit { at: [V3; 4], nail: V3, thick: f32 }
#[repr(C)] #[derive(Clone, Copy)] pub struct Holds { frame: [f32; 13], d: [Digit; 5], skin: *const c_void }
#[repr(C)] #[derive(Clone, Copy)] pub struct Fingers([[f32; 3]; 5]);
#[repr(C)] #[derive(Clone, Copy)] pub struct CHair { style: Text, mat: Text, has_color: bool, color: [f64; 3], long: f64, thick: f64, seed: u32, beard: f64, tris: u32 }
#[repr(C)] #[derive(Clone, Copy)] pub struct CLobe { from: [f64; 6], wide: f64, drop: f64, both: bool }
#[repr(C)] #[derive(Clone, Copy)] pub struct CFat { at: Text, much: f64, sag: f64, has_folds: bool, folds: u32, has_lobe: bool, lobe: CLobe, line: u32 }
#[repr(C)] #[derive(Clone, Copy)] pub struct CRecipe {
    kind: Text, height: f64, masc: f64, muscle: f64, weight: f64, age: f64, legs: f64, arms: f64, shoulders: f64, hips: f64, head: f64, neck: f64, hands: f64, feet: f64, hunch: f64,
    tris: u32, face: [f64; 43], brows: bool, seed: u32, bare_brow: bool, bare_lid: bool, has_hair: bool, hair: CHair, shapes: List<Text>, fat: List<CFat>, without: List<Text>,
}
type H = *const CRecipe;
type Bs = List<SkelBone>;
type FF = *const FleshField;
extern "C" {
    fn grow_far(f: *const CForm, p: V3f) -> f32;
    fn grow_rows(rot: D3, out: *mut V3);
    fn grow_skin(m: M, l: List<CLump>, cell: f32, soft: u32, threads: u32, out: *mut CGrown, why: *mut Text) -> bool;
    fn grow_held(m: M, l: List<CLump>, p: List<V3>, threads: u32) -> List<List<Share>>;
    fn grow_soften(m: M, mesh: *const CMesh, w: List<List<Share>>, steps: usize, each: List<u32>, threads: u32) -> List<List<Share>>;
    fn grow_auto(m: M, mesh: *const CMesh, b: List<GrowBone>, threads: u32) -> List<List<Share>>;
    fn grow_copied(m: M, p: List<V3>, from: *const CFigure, to: List<usize>, on: List<u8>, threads: u32) -> List<List<Share>>;
    fn grow_finer(m: M, mesh: *const CMesh, top: f32, long: f32, between: *mut List<[u32; 2]>) -> CMesh;
    fn limb_new(m: M, a: V3f, dir: V3f, out: V3f, r: List<[f32; 8]>, ends: *const f32) -> *const c_void;
    fn path_new(m: M, n: List<CNode>, over: V3f, ends: *const f32) -> *const c_void;
    fn path_laid(m: M, n: List<CNode>, over: List<V3>, ends: *const f32) -> *const c_void;
    fn path_along(p: *const c_void, at: V3f) -> f32;
    fn roll_new(m: M, c: List<[f32; 8]>, closed: bool, above: f32, under: f32) -> *const c_void;
    fn roll_smooth(m: M, c: List<[f32; 8]>, closed: bool, times: usize);
    fn roll_lumps(p: V3f, seed: u32) -> f32;
    fn roll_along(v: *const f32, n: usize, t: f32) -> f32;
    fn strand_new(m: M, l: List<StrandAt>, soft: f32) -> *const c_void;
    fn flesh_stand_new(m: M, at: List<V3>, tris: List<[u32; 3]>, fine: List<u8>, block: f32, threads: u32) -> *const c_void;
    fn flesh_stand_with(m: M, s: *const c_void, at: List<V3>, tris: List<[u32; 3]>, by: List<[f32; 6]>) -> *const c_void;
    fn flesh_stand_far(s: *const c_void, p: V3f) -> f32;
    fn flesh_stand_whose(s: *const c_void, p: V3f) -> Six;
    pub fn flesh_new(s: CShape, w: CWhat, p: CPart) -> Flesh;
    fn flesh_across(m: M, p: *const Flesh) -> Flesh;
    pub fn flesh_field(m: M, p: List<Flesh>, threads: u32) -> FleshField;
    fn flesh_at(f: FF, p: V3f) -> f32;
    fn flesh_slope(f: FF, p: V3f, e: f32) -> V3f;
    fn flesh_onto(f: FF, p: V3f, e: f32, most: f32, steps: usize) -> V3f;
    fn flesh_crease(f: FF, p: V3f) -> f32;
    fn flesh_from_where(f: FF, p: V3f) -> V3f;
    fn flesh_from_part(f: FF, p: V3f, parts: u32) -> f32;
    fn flesh_round(f: FF, parts: u32) -> [V3; 2];
    fn human_of(kind: Text, out: *mut CRecipe) -> bool;
    fn human_keeps(h: H, bone: Text) -> bool;
    fn human_own(h: H) -> u32;
    fn human_born(h: H, n: Text) -> f32;
    fn human_bones(m: M, h: H, out: *mut Bs, why: *mut Text) -> bool;
    fn human_say(m: M, h: *mut CRecipe, text: Text, near: NearAsk, aged: *mut bool, why: *mut Text) -> bool;
    fn human_someone(h: *mut CRecipe, seed: u32);
    fn human_words(m: M) -> List<Text>;
    pub fn body_pieces(m: M, h: H, b: Bs, threads: u32) -> List<Flesh>;
    fn mould_new(m: M, h: H, b: Bs, threads: u32) -> Mould;
    fn mould_rounder(m: M, o: *const Mould) -> Mould;
    fn hand_nails(h: H, b: Bs) -> Nails;
    fn foot_nails(m: M, h: H, b: Bs, threads: u32) -> Nails;
    fn hand_holds(h: H, b: Bs, on: FF) -> Holds;
    fn hand_held(h: *const Holds, p: V3f) -> Fingers;
    fn brute_press(b: *const c_void, p: V3f) -> V3f;
    fn brute_of(kind: Text) -> *const c_void;
}
#[repr(C)] #[derive(Clone, Copy)] pub struct Six([f32; 6]);
struct Sent<T>(T);
unsafe impl<T> Sync for Sent<T> {}
unsafe impl<T> Send for Sent<T> {}

pub fn form(f: &Form) -> CForm {
    match f { Form::Bar { a, b, ra, rb } => CForm { is: 0, a: *a, b: *b, ra: *ra, rb: *rb, turn: [[0.; 3]; 3] }, Form::Egg { at, r, turn } => CForm { is: 1, a: *at, b: *r, ra: 0., rb: 0., turn: *turn } }
}
fn w_bits(w: &[Vec<(u16, f32)>]) -> Vec<Vec<(u16, u32)>> { w.iter().map(|w| w.iter().map(|(a, x)| (*a, b(*x))).collect()).collect() }
fn c_w(w: &List<List<Share>>) -> Vec<Vec<(u16, u32)>> { w.get().iter().map(|w| w.get().iter().map(|s| (s.bone, b(s.by))).collect()).collect() }
fn give(k: &mut Keep, w: &[Vec<(u16, f32)>]) -> List<List<Share>> { let v = w.iter().map(|w| k.list(w.iter().map(|(bone, by)| Share { bone: *bone, by: *by }).collect())).collect(); k.list(v) }

/// Lumps in both, skinned; weights that follow; the mesh made finer.
pub fn grown(what: &str, lumps: &[Lump], cell: f32, soft: u32, threads: u32) -> usize {
    let (mut mem, mut k) = (Mem::new(), Keep::default());
    let m: M = &mut *mem;
    let l = k.list(lumps.iter().map(|l| CLump { form: form(&l.form), bone: l.bone, mat: l.mat, melt: l.melt, hollow: l.hollow }).collect());
    let mut o: CGrown = unsafe { std::mem::zeroed() };
    let mut why: Text = null();
    let ok = unsafe { grow_skin(m, l, cell, soft, threads, &mut o, &mut why) };
    let r = match grow::grow(lumps, cell, soft) { Ok(r) => r, Err(e) => { assert!(!ok, "{what}: {e}"); assert_eq!(text(why), e, "{what}"); return 1 } };
    assert!(ok, "{what}: {}", text(why));
    super::mesh::same(what, &r.mesh, &super::mesh::take(&o.mesh));
    assert_eq!((r.dropped, r.lost.iter().map(|x| (x.0, b(x.1))).collect::<Vec<_>>()), (o.dropped, o.lost.get().iter().map(|x| (x.which, b(x.much))).collect()), "{what}: lost");
    let w = grow::held(lumps, &r.mesh.positions);
    let cw = unsafe { grow_held(m, l, o.mesh.at, threads) };
    assert!(w_bits(&w) == c_w(&cw), "{what}: held");
    let s = grow::soften(&r.mesh, w.clone(), 3);
    assert!(w_bits(&s) == c_w(&unsafe { grow_soften(m, &o.mesh, cw, 3, none(), threads) }), "{what}: softened");
    let each: Vec<usize> = (0..w.len()).map(|i| i % 5).collect();
    let cw = give(&mut k, &w);
    let e = k.list(each.iter().map(|x| *x as u32).collect());
    assert!(w_bits(&grow::soften_by(&r.mesh, w.clone(), &each)) == c_w(&unsafe { grow_soften(m, &o.mesh, cw, 0, e, threads) }), "{what}: softened by");
    let bones: Vec<(u16, Vec<[V3; 2]>)> = lumps.iter().take(12).enumerate().map(|(i, l)| (i as u16, vec![[match &l.form { Form::Bar { a, .. } => *a, Form::Egg { at, .. } => *at }, l.form.along(0.8)], [l.form.along(0.1), l.form.along(0.5)]])).collect();
    let v = bones.iter().map(|(bone, l)| GrowBone { bone: *bone, lines: k.list(l.clone()) }).collect();
    let cb = k.list(v);
    assert!(w_bits(&grow::auto(&r.mesh, &bones)) == c_w(&unsafe { grow_auto(m, &o.mesh, cb, threads) }), "{what}: auto");
    let (_, hi) = r.mesh.bounds().unwrap_or_default();
    let (f, by) = grow::finer(&r.mesh, hi[2] * 0.7, cell * 0.6);
    let mut cby = none();
    let cf = unsafe { grow_finer(m, &o.mesh, hi[2] * 0.7, cell * 0.6, &mut cby) };
    super::mesh::same(&format!("{what}: finer"), &f, &super::mesh::take(&cf));
    assert!(by == cby.get(), "{what}: between");
    w.len() * 20
}
pub fn made_up_lumps(r: &mut Rng) -> usize {
    let mut n = 0;
    for i in 0..70 {
        let many = 1 + r.below(9);
        let lumps: Vec<Lump> = (0..many).map(|j| {
            let v = r.v();
            let form = if r.f() < 0.5 { let w = r.v(); Form::Bar { a: mul(v, 0.4), b: mul(w, 0.4), ra: r.f() * 0.12, rb: r.f() * 0.12 } } else {
                let t = [r.f() as f64 * 360., r.f() as f64 * 90., r.f() as f64 * 20.];
                let mut c = [[0.; 3]; 3];
                unsafe { grow_rows(D3(t), c.as_mut_ptr()) };
                assert_eq!(c.map(b3), grow::rows(t).map(b3));
                let q = r.v();
                Form::Egg { at: mul(v, 0.4), r: q.map(|x| 0.01 + x.abs() * 0.2), turn: grow::rows(t) }
            };
            Lump { form, bone: r.below(6) as u16, mat: if j == 0 { u32::MAX } else { r.below(3) as u32 }, melt: if r.f() < 0.2 { 0. } else { r.f() * 0.08 }, hollow: j > 0 && r.f() < 0.2 }
        }).collect();
        for l in &lumps { for _ in 0..20 { let p = r.v(); assert_eq!(b(l.form.far(p)), b(unsafe { grow_far(&form(&l.form), V3f(p)) })) } }
        n += 20 * many + grown(&format!("lumps {i}"), &lumps, 0.01 + r.f() * 0.03, r.below(3) as u32, 1 + 7 * (i % 2));
    }
    n
}
/// A figure's weights read off it for points near it, and its mesh made finer.
pub fn copied(what: &str, f: &relay_art::rig::Figure, r: &mut Rng) -> usize {
    let (mut mem, mut k) = (Mem::new(), Keep::default());
    let m: M = &mut *mem;
    let points: Vec<V3> = f.mesh.positions.iter().step_by(1 + f.mesh.vertices() / 4000).map(|p| add(*p, mul(r.v(), 0.01))).collect();
    let to: Vec<Option<u16>> = (0..f.joints.len()).map(|i| (i % 7 != 3).then_some((i / 2) as u16)).collect();
    let cf = k.figure(f);
    let (cp, ct) = (k.list(points.clone()), k.list(to.iter().map(|x| x.map_or(usize::MAX, usize::from)).collect()));
    assert!(w_bits(&grow::copied(&points, f, &to)) == c_w(&unsafe { grow_copied(m, cp, &cf, ct, none(), 8) }), "{what}: copied");
    let on: Vec<bool> = (0..f.joints.len()).map(|i| i % 3 != 0).collect();
    let con = k.list(on.iter().map(|x| u8::from(*x)).collect());
    assert!(w_bits(&grow::copied_of(&points, f, &to, &|b| on[b])) == c_w(&unsafe { grow_copied(m, cp, &cf, ct, con, 8) }), "{what}: copied of some");
    points.len() * 4
}

// ---- pieces of flesh
pub fn part(p: Part) -> CPart {
    let (is, n) = match p { Part::Trunk => (0, 0), Part::Flesh => (1, 0), Part::Head => (2, 0), Part::Arm => (3, 0), Part::Leg => (4, 0), Part::Finger(i) => (5, i as u16), Part::Own(i) => (6, i), Part::Whole => (7, 0), Part::Tail => (8, 0), Part::Ear => (9, 0), Part::Wing => (10, 0) };
    CPart { is, n }
}
fn is_what(w: &What) -> (u32, u32) { match w { What::Join(k) => (0, b(*k)), What::Take(k) => (1, b(*k)), What::Mark => (2, 0), What::Hang => (3, 0), What::Raise(h) => (4, b(*h)), What::Press(_) => (5, 0) } }
fn is_shape(s: &Shape) -> u32 { match s { Shape::Lump(_) => 0, Shape::Limb(_) => 1, Shape::Cast(_) => 2, Shape::Stand(_) => 3, Shape::Roll(_) => 4, Shape::Path(_) => 5, Shape::Strand(_) => 6 } }
pub fn same_pieces(what: &str, a: &[Piece], c: &[Flesh]) {
    for (i, (p, q)) in a.iter().zip(c).enumerate() {
        let w = is_what(&p.what);
        assert_eq!((is_shape(&p.shape), w.0, part(p.part), b3(p.lo), b3(p.hi)), (q.shape.is, q.what.is, q.part, b3(q.lo), b3(q.hi)), "{what}: piece {i} of {}", a.len());
        if [0, 1, 4].contains(&w.0) { assert_eq!(w.1, b(q.what.by), "{what}: piece {i}") }
    }
    assert_eq!(a.len(), c.len(), "{what}: pieces");
}
/// A field asked in both, at places all over it and on its skin.
pub fn same_field(what: &str, f: &Field, c: &FleshField, r: &mut Rng, times: usize) -> usize {
    assert_eq!((b3(f.lo), f.n, b(f.block)), (b3(c.lo), c.n, b(c.block)), "{what}: blocks");
    let (start, near) = (c.start.get(), c.near.get());
    for (i, v) in f.near.iter().enumerate() { assert!(v[..] == near[start[i]..start[i + 1]], "{what}: block {i}: {v:?} {:?}", &near[start[i]..start[i + 1]]) }
    let (lo, hi) = f.bounds();
    let some = [0b11u32, 1 << 3 | 1 << 5, 1 << 4, 0x7ff & !(1 << 4)];
    for p in some { let is = |q: Part| p >> part(q).is & 1 == 1; let (a, z) = f.round(is); let c = unsafe { flesh_round(c, p) }; assert_eq!([b3(a), b3(z)], c.map(b3), "{what}: round") }
    let ps: Vec<V3> = (0..times).map(|i| { let s = r.v(); let p: V3 = std::array::from_fn(|k| lo[k] + (hi[k] - lo[k]) * (s[k] * 0.52 + 0.5)); if i % 4 == 0 && !f.pieces.is_empty() { let q = &f.pieces[r.below(f.pieces.len())]; std::array::from_fn(|k| q.lo[k] + (q.hi[k] - q.lo[k]) * (s[k] * 0.5 + 0.5)) } else { p } }).collect();
    let (c, e) = (Sent(c as FF), f.block * 0.04);
    ps.par_iter().enumerate().for_each(|(i, p)| unsafe {
        let c = { let c = &c; c.0 };
        let q = V3f(*p);
        assert_eq!(b(f.at(*p)), b(flesh_at(c, q)), "{what}: at {p:?}: {} {}", f.at(*p), flesh_at(c, q));
        if i % 3 > 0 { return }
        let on = f.steps(*p, e, f.block, 6);
        assert_eq!(b3(on), b3(flesh_onto(c, q, e, f.block, 6).0), "{what}: onto {p:?}");
        for p in [*p, on] {
            let q = V3f(p);
            assert_eq!(b3(f.slope(p, e)), b3(flesh_slope(c, q, e).0), "{what}: slope");
            assert_eq!(b(f.crease(p)), b(flesh_crease(c, q)), "{what}: crease {p:?}");
            assert_eq!(b3(f.from_where(p)), b3(flesh_from_where(c, q).0), "{what}: from where");
            for x in some { assert_eq!(b(f.from_part(p, |q| x >> part(q).is & 1 == 1)), b(flesh_from_part(c, q, x)), "{what}: part") }
        }
    });
    times * 3 + near.len()
}
extern "C" fn pressed(_: *const c_void, p: V3f) -> f32 { let p = p.0; 0.01 * (p[0] * 30.).sin() * (p[1] * 20. + p[2] * 9.).cos() }

/// Every shape there is, any way about, melted and taken and hung.
pub fn made_up_flesh(r: &mut Rng) -> usize {
    let mut n = 0;
    for i in 0..60 {
        let (mut mem, mut k) = (Mem::new(), Keep::default());
        let m: M = &mut *mem;
        let (mut all, mut cs): (Vec<Piece>, Vec<Flesh>) = Default::default();
        let big = 0.6 + r.f() * 2.;
        for j in 0..3 + r.below(40) {
            let mut at = mul(r.v(), 0.5);
            at[2] *= big;
            let zero = CForm { is: 0, a: [0.; 3], b: [0.; 3], ra: 0., rb: 0., turn: [[0.; 3]; 3] };
            let mut c = CShape { is: 0, form: zero, of: [null(); 6] };
            let kind = if j == 0 { 1 } else { r.below(8) };
            let line = |r: &mut Rng, least: usize, more: usize| -> Vec<V3> { let mut p = at; let n = least + r.below(more); (0..n).map(|_| { let v = r.v(); p = add(p, mul(v, 0.12)); p }).collect() };
            let ends = [r.f() * 0.05, r.f() * 0.05];
            let shape = match kind {
                1 | 7 => {
                    let mut t = -r.f() * 0.2;
                    let rings: Vec<Ring> = (0..2 + r.below(7)).map(|_| { t += r.f() * 0.1; let q = std::array::from_fn(|_| r.f() * 0.1); let off = [r.s() * 0.02, r.s() * 0.02]; Ring { at: t, r: q, off, square: if r.f() < 0.4 { 2. } else { 2. + r.f() * 2. } } }).collect();
                    let (d, o) = (r.v(), r.v());
                    let cr = k.list(rings.iter().map(|q| [q.at, q.r[0], q.r[1], q.r[2], q.r[3], q.off[0], q.off[1], q.square]).collect());
                    c.is = 1;
                    c.of[0] = unsafe { limb_new(m, V3f(at), V3f(d), V3f(o), cr, ends.as_ptr()) };
                    Shape::Limb(Box::new(Limb::new(at, d, o, &rings, ends)))
                }
                2 => {
                    let cn = [3 + r.below(5), 3 + r.below(5), 3 + r.below(5)];
                    let far: Vec<f32> = (0..cn[0] * cn[1] * cn[2]).map(|_| r.s() * 0.1).collect();
                    let q = Cast { lo: [0., at[1], at[2]], cell: 0.01 + r.f() * 0.05, n: cn, far: Arc::new(far.clone()) };
                    c.is = 2;
                    let far = k.list(far);
                    c.of[1] = k.one(CMold { lo: q.lo, cell: q.cell, n: q.n, far }).cast();
                    Shape::Cast(q)
                }
                3 | 4 => {
                    let closed = r.f() < 0.3;
                    let mut cuts: Vec<roll::Cut> = line(r, if closed { 3 } else { 1 }, 9).into_iter().map(|a| { let v = r.v(); let (ra, rb) = (r.f() * 0.04, r.f() * 0.06); roll::Cut { a, b: add(a, mul(v, 0.1)), ra, rb } }).collect();
                    let flat = |c: &[roll::Cut]| c.iter().map(|c| [c.a[0], c.a[1], c.a[2], c.b[0], c.b[1], c.b[2], c.ra, c.rb]).collect::<Vec<_>>();
                    let cc = k.list(flat(&cuts));
                    let t = r.below(4);
                    roll::smooth(&mut cuts, closed, t);
                    unsafe { roll_smooth(m, cc, closed, t) };
                    assert_eq!(flat(&cuts).iter().map(|x| x.map(b)).collect::<Vec<_>>(), cc.get().iter().map(|x| x.map(b)).collect::<Vec<_>>());
                    let (up, un) = (r.f() * 0.06, r.f() * 0.02);
                    c.is = 4;
                    c.of[3] = unsafe { roll_new(m, cc, closed, up, un) };
                    Shape::Roll(Box::new(roll::Roll::new(cuts, closed, up, un)))
                }
                5 => {
                    let nodes: Vec<Node> = line(r, 2, 6).into_iter().map(|at| { let q = std::array::from_fn(|_| r.f() * 0.08); Node { at, r: q, square: if r.f() < 0.4 { 2. } else { 2. + r.f() * 2. } } }).collect();
                    let cn = k.list(nodes.iter().map(|q| CNode { at: q.at, r: q.r, square: q.square }).collect());
                    c.is = 5;
                    let p = if r.f() < 0.5 { let o = r.v(); c.of[4] = unsafe { path_new(m, cn, V3f(o), ends.as_ptr()) }; Path::new(&nodes, o, ends) } else {
                        let o: Vec<V3> = nodes.iter().map(|_| r.v()).collect();
                        c.of[4] = unsafe { path_laid(m, cn, k.list(o.clone()), ends.as_ptr()) };
                        Path::laid(&nodes, &o, ends)
                    };
                    for _ in 0..20 { let q = add(at, mul(r.v(), 0.3)); assert_eq!(b(p.along(q)), b(unsafe { path_along(c.of[4], V3f(q)) })) }
                    Shape::Path(Box::new(p))
                }
                6 => {
                    let v: Vec<(V3, V3, f32, f32, f32)> = line(r, 2, 8).into_iter().map(|at| { let o = r.v(); let (w, h, d) = (r.f() * 0.05, r.s() * 0.02, r.f() * 0.1); (at, relay_mesh::math::unit(o), w, h, d) }).collect();
                    let soft = 1. + r.f();
                    c.is = 6;
                    c.of[5] = unsafe { strand_new(m, k.list(v.iter().map(|x| StrandAt { at: x.0, out: x.1, wide: x.2, high: x.3, deep: x.4 }).collect()), soft) };
                    Shape::Strand(Box::new(strand::Strand::new(&v, soft)))
                }
                _ => {
                    let f = if r.f() < 0.5 { let v = r.v(); Form::Bar { a: at, b: add(at, mul(v, 0.3)), ra: r.f() * 0.1, rb: r.f() * 0.1 } } else { let t = [r.f() as f64 * 90., r.f() as f64 * 90., 5.]; let v = r.v(); Form::Egg { at, r: v.map(|x| 0.01 + x.abs() * 0.15), turn: grow::rows(t) } };
                    c.form = form(&f);
                    Shape::Lump(f)
                }
            };
            let by = r.f() * 0.06;
            let what = match (c.is, r.below(9)) { (4, _) => What::Hang, (6, _) => What::Raise(r.s()), (_, 0) if j > 0 => What::Take(by), (_, 1) => What::Mark, (0, 2 | 3) => What::Raise(by - 0.03), (0, 4) => What::Press(Press(Arc::new(|p| pressed(null(), V3f(p))))), _ => What::Join(by) };
            let w = is_what(&what);
            let cw = CWhat { is: w.0, by: f32::from_bits(w.1), press: if w.0 == 5 { pressed as *const c_void } else { null() }, of: null(), flipped: false };
            let q = [Part::Trunk, Part::Flesh, Part::Head, Part::Arm, Part::Leg, Part::Finger(3), Part::Own(9), Part::Whole][r.below(8)];
            all.push(Piece::new(shape, what, q));
            cs.push(unsafe { flesh_new(c, cw, part(q)) });
            if r.f() < 0.4 { all.push(all[all.len() - 1].across()); let c = unsafe { flesh_across(m, &cs[cs.len() - 1]) }; cs.push(c) }
        }
        let what = format!("made up {i}");
        same_pieces(&what, &all, &cs);
        let c = unsafe { flesh_field(m, k.list(cs), 1 + 7 * (i % 2)) };
        n += same_field(&what, &Field::new(all), &c, r, 6000);
        for _ in 0..50 { let (p, s) = (mul(r.v(), 90.), r.next()); assert_eq!(b(roll::lumps(p, s)), b(unsafe { roll_lumps(V3f(p), s) })) }
        let v: Vec<f32> = (0..2 + r.below(8)).map(|_| r.s()).collect();
        for _ in 0..20 { let t = r.f() * 1.4 - 0.2; assert_eq!(b(roll::along(&v, t)), b(unsafe { roll_along(v.as_ptr(), v.len(), t) })) }
    }
    n
}
/// A skin of triangles, half a ball with bumps, in both.
pub fn made_up_stand(r: &mut Rng) -> usize {
    let mut n = 0;
    for i in 0..12 {
        let (mut mem, mut k) = (Mem::new(), Keep::default());
        let m: M = &mut *mem;
        let (u, v) = (5 + r.below(40), 4 + r.below(40));
        let (size, bump) = (0.1 + r.f() * 0.3, r.f() * 0.2);
        let mut at: Vec<V3> = Vec::new();
        for a in 0..=v { for c in 0..=u {
            let (x, y) = (a as f32 / v as f32 * 3.14159, c as f32 / u as f32 * 3.14159);
            let q = size * (1. + bump * (x * 5.).sin() * (y * 4.).cos());
            at.push([if c == 0 || c == u { 0. } else { q * x.sin() * y.sin() }, -q * x.sin() * y.cos(), q * x.cos()]);
        } }
        let w = u as u32 + 1;
        let tris: Vec<[u32; 3]> = (0..v as u32).flat_map(|a| (0..u as u32).flat_map(move |c| [[a * w + c, (a + 1) * w + c, (a + 1) * w + c + 1], [a * w + c, (a + 1) * w + c + 1, a * w + c + 1]])).collect();
        let fine: Vec<bool> = at.iter().map(|p| p[2] > size * 0.6).collect();
        let by: Vec<[f32; 6]> = at.iter().map(|_| std::array::from_fn(|_| r.f())).collect();
        let block = size * (0.08 + r.f() * 0.2);
        let a = stand::Stand::new(&at, &tris, &fine, block).with(&at, &tris, &by);
        let c = unsafe {
            let (cat, ct) = (k.list(at.clone()), k.list(tris.clone()));
            let s = flesh_stand_new(m, cat, ct, k.list(fine.iter().map(|x| u8::from(*x)).collect()), block, 1 + 7 * (i % 2));
            flesh_stand_with(m, s, cat, ct, k.list(by))
        };
        for j in 0..9000 {
            let p = if j % 2 == 0 { mul(r.v(), size * 1.3) } else { add(at[r.below(at.len())], mul(r.v(), block * 1.5)) };
            assert_eq!(b(a.far(p)), b(unsafe { flesh_stand_far(c, V3f(p)) }), "skin {i}: {p:?}");
            assert_eq!(a.whose(p).map(b), unsafe { flesh_stand_whose(c, V3f(p)) }.0.map(b), "skin {i}: whose");
        }
        n += 18_000;
    }
    n
}

// ---- people
pub fn recipe(k: &mut Keep, h: &HumanRecipe) -> CRecipe {
    let mut c: CRecipe = unsafe { std::mem::zeroed() };
    c.kind = k.text(&h.kind);
    (c.height, c.masc, c.muscle, c.weight, c.age, c.legs, c.arms, c.shoulders, c.hips, c.head) = (h.height, h.masc, h.muscle, h.weight, h.age, h.legs, h.arms, h.shoulders, h.hips, h.head);
    (c.neck, c.hands, c.feet, c.hunch, c.tris, c.brows, c.seed, c.bare_brow, c.bare_lid) = (h.neck, h.hands, h.feet, h.hunch, h.tris, h.brows, h.seed, h.bare_brow, h.bare_lid);
    c.face.copy_from_slice(&h.face);
    if let Some(x) = &h.hair {
        c.has_hair = true;
        c.hair = CHair { style: k.text(&x.style), mat: k.text(&x.mat), has_color: x.color.is_some(), color: x.color.unwrap_or_default(), long: x.long, thick: x.thick, seed: x.seed, beard: x.beard, tris: x.tris };
    }
    (c.shapes, c.without) = (k.texts(&h.shapes), k.texts(&h.without));
    let fat = h.fat.iter().map(|f| CFat { at: k.text(&f.at), much: f.much, sag: f.sag, has_folds: f.folds.is_some(), folds: f.folds.unwrap_or(0), has_lobe: f.lobe.is_some(),
        lobe: f.lobe.as_ref().map_or(CLobe { from: [0.; 6], wide: 0., drop: 0., both: false }, |l| CLobe { from: l.from, wide: l.wide, drop: l.drop, both: l.both }), line: f.span.line as u32 }).collect();
    c.fat = k.list(fat);
    c
}
fn told(h: &HumanRecipe) -> Vec<u64> {
    let mut v = vec![h.height, h.masc, h.muscle, h.weight, h.age, h.legs, h.arms, h.shoulders, h.hips, h.head, h.neck, h.hands, h.feet, h.hunch, h.tris as f64, h.brows as u8 as f64, h.seed as f64];
    v.extend(&h.face);
    v.iter().map(|x| x.to_bits()).collect()
}
fn c_told(h: &CRecipe) -> Vec<u64> {
    let mut v = vec![h.height, h.masc, h.muscle, h.weight, h.age, h.legs, h.arms, h.shoulders, h.hips, h.head, h.neck, h.hands, h.feet, h.hunch, h.tris as f64, h.brows as u8 as f64, h.seed as f64];
    v.extend(h.face);
    v.iter().map(|x| x.to_bits()).collect()
}
/// Somebody made up: any kind, any build, some of its sliders moved, some parts left out.
pub fn anybody(r: &mut Rng, i: usize) -> HumanRecipe {
    let mut h = HumanRecipe::of(KINDS[i % KINDS.len()]).unwrap();
    if i < KINDS.len() { return h }
    let wild = r.f() < 0.3;
    for (n, lo, hi) in BODY {
        if r.f() < 0.4 { continue }
        let t = r.f() as f64;
        let to = |x: &mut f64| *x = if wild { lo + (hi - lo) * t } else { (*x + (t - 0.5) * (hi - lo) * 0.3).clamp(lo, hi) };
        match n { "masc" => to(&mut h.masc), "muscle" => to(&mut h.muscle), "weight" => to(&mut h.weight), "age" => to(&mut h.age), "legs" => to(&mut h.legs), "arms" => to(&mut h.arms), "shoulders" => to(&mut h.shoulders), "hips" => to(&mut h.hips), "head" => to(&mut h.head), "neck" => to(&mut h.neck), "hands" => to(&mut h.hands), "hunch" => to(&mut h.hunch), _ => panic!("{n}") }
    }
    if r.f() < 0.5 { h.height *= 0.7 + 0.6 * r.f() as f64 }
    if r.f() < 0.3 { h.feet = 0.7 + r.f() as f64 }
    for f in &mut h.face { if r.f() < 0.4 { *f = (*f + r.s() as f64 * if wild { 1.5 } else { 0.5 }).clamp(-1.5, 1.5) } }
    if r.f() < 0.5 { h.seed = 1 + r.below(100_000) as u32 }
    h.tris = [40_000, 8_000, 18_000, 70_000, 120_000, 3_000][r.below(6)];
    h.without = match r.below(12) { 0 => vec!["head".into()], 1 => vec!["arms".into()], 2 => vec!["trunk".into()], 3 => vec!["arms".into(), "head".into()], _ => Vec::new() };
    h
}
pub fn c_bones(k: &mut Keep, m: M, h: &CRecipe) -> Result<Bs, String> {
    let _ = k;
    let (mut o, mut why) = (none(), null());
    if unsafe { human_bones(m, h, &mut o, &mut why) } { Ok(o) } else { Err(text(why)) }
}
/// What people are told to be: words, numbers, bones.
pub fn asked(r: &mut Rng) -> usize {
    let mut n = 0;
    let (all, mut asks) = (words::all(), Keep::default());
    let (mut mem, mut k) = (Mem::new(), Keep::default());
    assert_eq!(unsafe { human_words(&mut *mem) }.get().iter().map(|t| text(*t)).collect::<Vec<_>>(), all);
    for kind in KINDS.iter().chain(&["nobody", ""]) {
        let mut c: CRecipe = unsafe { std::mem::zeroed() };
        let ok = unsafe { human_of(k.text(kind), &mut c) };
        match HumanRecipe::of(kind) { Some(h) => { assert!(ok); assert_eq!(told(&h), c_told(&c), "{kind}") } None => assert!(!ok) }
    }
    const MORE: [&str; 40] = ["slightly", "a little", "somewhat", "rather", "quite", "very", "extremely", "really", "a", "an", "the", "man", "woman", "face", "and", "with", "of", "noses", "nose", "Old", "GAUNT", "xyzzy", "long", "round", "broken", "eyes", "young", "child", "middle", "aged", "face,", ".", ";", ",", "large", "small", "big ears", "éàü", "high", "\"q\""];
    for i in 0..6000 {
        let mut h = anybody(r, i % 40);
        let mut s = String::new();
        for _ in 0..1 + r.below(7) {
            let w = if r.f() < 0.55 { all[r.below(all.len())] } else { MORE[r.below(MORE.len())] };
            s.push_str(w);
            s.push_str([" ", ", ", " and ", ",", "  "][r.below(5)]);
        }
        let mut c = recipe(&mut k, &h);
        let (mut aged, mut why) = (false, null());
        let ask = NearAsk { of: (&mut asks as *mut Keep).cast(), near: Some(super::rig::near) };
        let ok = unsafe { human_say(&mut *mem, &mut c, k.text(&s), ask, &mut aged, &mut why) };
        match words::say(&mut h, &s) { Ok(a) => { assert!(ok, "{s}: {}", text(why)); assert_eq!(a, aged, "{s}") } Err(e) => { assert!(!ok, "{s}"); assert_eq!(e, text(why)) } }
        assert_eq!(told(&h), c_told(&c), "{s}");
        let seed = r.next();
        words::someone(&mut h, seed);
        unsafe { human_someone(&mut c, seed) };
        assert_eq!(told(&h), c_told(&c), "{seed}");
        if r.f() < 0.5 { (h.seed, c.seed) = (0, 0) }
        assert_eq!(h.own(), unsafe { human_own(&c) });
        for f in FACE.iter().step_by(5) { assert_eq!(b(h.born(f)), b(unsafe { human_born(&c, k.text(f)) }), "{f}") }
        n += 80;
    }
    for i in 0..1500 {
        let h = anybody(r, i);
        let c = recipe(&mut k, &h);
        let (a, o) = (h.bones().unwrap(), c_bones(&mut k, &mut *mem, &c).unwrap());
        for (a, o) in a.iter().zip(o.get()) {
            assert_eq!((a.0.as_str(), &a.1, b3(a.2)), (text(o.name).as_str(), &Some(text(o.on)).filter(|t| !t.is_empty()), b3(o.at)), "{} {i}", h.kind);
            assert_eq!(h.keeps(&a.0), unsafe { human_keeps(&c, o.name) }, "{} {:?}", a.0, h.without);
        }
        assert_eq!(a.len(), o.n);
        n += a.len() * 4;
        let (x, p) = (relay_art::rig::human::brute::of(&h.kind), mul(r.v(), 14.));
        if let Some(x) = x { assert_eq!(b3(x.press(p)), b3(unsafe { brute_press(brute_of(c.kind), V3f(p)) }.0)) }
    }
    n
}
fn nail(a: &[body::Nail], c: &Nails) { for (a, c) in a.iter().zip(&c.0) { assert_eq!([a.at, a.way, a.up, [a.wide, a.long, 0.]].map(b3), [c.at, c.way, c.up, [c.wide, c.long, 0.]].map(b3)) } }
/// The body below the head: its pieces, the field of them, whose each place of the hand is, its nails.
pub fn below(what: &str, h: &HumanRecipe, r: &mut Rng, threads: u32) -> usize {
    let (mut mem, mut k) = (Mem::new(), Keep::default());
    let m: M = &mut *mem;
    let c = recipe(&mut k, h);
    let bones = h.bones().unwrap();
    let cb = c_bones(&mut k, m, &c).unwrap();
    let bs = body::Bones(&bones);
    let t0 = std::time::Instant::now();
    let lap = |w: &str| if std::env::var_os("LAPS").is_some() { println!("  {w} {:?}", t0.elapsed()) };
    if body::moulded(h) {
        let a = mould::mould(h, &bs);
        lap("rust mould");
        let o = unsafe { mould_new(m, &c, cb, threads) };
        lap("c mould");
        let same = |what: &str, a: &mould::Mould, o: &Mould| {
            assert!(vs(&a.at) == vs(o.at.get()), "{what}: the mould's points");
            assert!(a.faces == o.faces.get() && a.fine.iter().map(|x| u8::from(*x)).collect::<Vec<_>>() == o.fine.get(), "{what}: the mould");
            assert!(a.fingers.iter().map(|x| x.map(b)).collect::<Vec<_>>() == o.fingers.get().iter().map(|x| x.map(b)).collect::<Vec<_>>(), "{what}: the mould's fingers");
            assert!(a.toes.map(|t| t.map(b3)) == o.toes.map(|t| t.map(b3)), "{what}: toes");
        };
        same(what, &a, &o);
        same(what, &a.rounder(), &unsafe { mould_rounder(m, &o) });
    }
    lap("moulds");
    let a = body::pieces(h, &bs);
    lap("rust pieces");
    let o = unsafe { body_pieces(m, &c, cb, threads) };
    lap("c pieces");
    same_pieces(what, &a, o.get());
    nail(&hand::nails(h, &bs), &unsafe { hand_nails(&c, cb) });
    nail(&foot::nails(h, &bs), &unsafe { foot_nails(m, &c, cb, threads) });
    lap("nails");
    let (f, cf) = (Field::new(a), unsafe { flesh_field(m, o, threads) });
    let n = same_field(what, &f, &cf, r, 12_000);
    lap("field");
    let (w, cw) = (hand::Holds::new(h, &bs, &f), unsafe { hand_holds(&c, cb, &cf) });
    let (lo, hi) = (bs.at("lowerarm_l"), bs.at("middle_03_l"));
    for _ in 0..3000 {
        let t = r.f() * 1.3;
        let p = add(relay_mesh::math::lerp(lo, hi, t), mul(r.v(), 0.05 * h.height as f32 / 1.8));
        assert_eq!(w.at(p).map(|x| x.map(b)), unsafe { hand_held(&cw, V3f(p)) }.0.map(|x| x.map(b)), "{what}: fingers at {p:?}");
    }
    lap("holds");
    n + 45_000
}
/// A body's flesh below the head as C lays it.
pub fn flesh(k: &mut Keep, m: M, h: &HumanRecipe, threads: u32) -> FleshField {
    let c = recipe(k, h);
    let b = c_bones(k, m, &c).unwrap();
    unsafe { flesh_field(m, body_pieces(m, &c, b, threads), threads) }
}
