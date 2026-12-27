//! `c/human`'s head beside `src/rig/human/{cage,bust,chins}.rs`: the cage and what is smooth of it, heads of any sliders, what a face does, chins.

use super::both::*;
use super::mesh::c::{List, Mem, V3f};
use super::rig::{fs, none, text, vs, Keep, Rng, Text};
use super::skins::Map3;
use relay_art::rig::human::build::FACE;
use relay_art::rig::human::bust::{self, Base, Head, Like, Of};
use relay_art::rig::human::chins::{self, Heavy};
use relay_art::rig::human::fat::Fat;
use relay_art::rig::human::field::Field;
use relay_art::rig::human::{body, cage};
use relay_mesh::math::{add, mul, V3};
use std::ffi::{c_void, CStr};

type M = *mut Mem;
#[repr(C)] #[derive(Clone, Copy)] pub struct Side { a: u32, b: u32, f: u32, g: u32, in_mid: bool }
#[repr(C)] #[derive(Clone, Copy)] pub struct CNet { from: List<u32>, v: List<u32>, mid: List<u8>, sides: List<Side>, of: Map3 }
#[repr(C)] #[derive(Clone, Copy)] pub struct COf { is: u32, r: u8, k: u8, down: f32 }
#[repr(C)] #[derive(Clone, Copy)] pub struct Level { at: extern "C" fn(*const c_void, usize) -> usize, of: *const c_void, all: usize }
#[repr(C)] #[derive(Clone, Copy)] pub struct CBase { names: List<Text>, pub on: List<V3>, pub of: List<COf>, pub nets: List<CNet>, pub still: List<V3>, pub over: List<V3>, down: List<[f32; 2]>, pub has_chains: bool, pub chains: [[List<u32>; 2]; 4] }
#[repr(C)] #[derive(Clone, Copy)] pub struct CLike { pub face: extern "C" fn(*const c_void, Text) -> f32, pub of: *const c_void, pub masc: f32, pub old: f32, pub young: f32, pub heavy: f32, pub lean: f32 }
#[repr(C)] #[derive(Clone, Copy)] pub struct CEye { pub at: V3, pub size: f32, pub tilt: f32, pub open: f32 }
#[repr(C)] #[derive(Clone, Copy)] pub struct CHead { pub on: List<V3>, pub eye: CEye }
#[repr(C)] #[derive(Clone, Copy, Default)] pub struct ChinFat { has: bool, much: f32, sag: f32, folds: u32 }
#[repr(C)] #[derive(Clone, Copy, Default)] pub struct ChinHeavy { chins: ChinFat, neck: ChinFat, jowls: ChinFat, brow: ChinFat, brief: bool }
extern "C" {
    fn bust_base(m: M) -> CBase;
    fn bust_head(m: M, b: *const CBase, l: *const CLike) -> CHead;
    fn bust_feel(m: M, b: *const CBase, h: *const CHead, name: Text) -> List<V3>;
    fn chin_fatten(m: M, b: *const CBase, at: List<V3>, body: *const FleshField, from: V3f, cm: f32, h: *const ChinHeavy, threads: u32) -> List<V3>;
    fn cage_smooth(m: M, n: *const List<CNet>, at: *const f32, wide: usize) -> List<f32>;
    fn cage_smooth3(m: M, n: *const List<CNet>, at: List<V3>) -> List<V3>;
    fn cage_through(m: M, n: *const List<CNet>, at: List<V3>, rounds: i32) -> List<V3>;
    fn cage_chain(m: M, n: *const List<CNet>, line: List<u32>) -> List<u32>;
    fn cage_misses(m: M, n: *const List<CNet>, at: List<V3>) -> List<f32>;
    fn cage_tris(m: M, n: *const List<CNet>, at: List<V3>, l: Level) -> List<([u32; 3], u32)>;
    fn cage_normals(m: M, at: List<V3>, t: List<[u32; 3]>) -> List<V3>;
}
extern "C" fn ask_level(of: *const c_void, f: usize) -> usize { unsafe { (*of.cast::<&dyn Fn(usize) -> usize>())(f) } }
pub extern "C" fn ask_face(of: *const c_void, n: Text) -> f32 { unsafe { (*of.cast::<&dyn Fn(&str) -> f32>())(CStr::from_ptr(n).to_str().unwrap()) } }
fn same_v(what: &str, a: &[V3], c: &[V3]) {
    if vs(a) != vs(c) { let i = a.iter().zip(c).position(|(a, b)| a.map(f32::to_bits) != b.map(f32::to_bits)); panic!("{what}: {} and {}, first at {i:?}: {:?} {:?}", a.len(), c.len(), i.map(|i| a[i]), i.map(|i| c[i])) }
}
fn same_base(b: &Base, c: &CBase) -> usize {
    assert!(b.names == c.names.get().iter().map(|n| text(*n)).collect::<Vec<_>>(), "names");
    same_v("on", &b.on, c.on.get());
    for (i, (a, c)) in b.of.iter().zip(c.of.get()).enumerate() {
        let x = match *a { Of::Lid(r, k) => (0, r, k, 0.), Of::Lip(r, k) => (1, r, k, 0.), Of::Ear(r, k) => (2, r, k, 0.), Of::Bag(r, k) => (3, r, k, 0.), Of::Neck(d) => (4, 0, 0, d), Of::Skin => (5, 0, 0, 0.) };
        assert!(x.0 == c.is && x.3 == c.down && (x.0 > 3 || (x.1, x.2) == (c.r, c.k)), "{i}: {} {a:?}", b.names[i]);
    }
    assert_eq!(b.nets.0.len(), c.nets.n);
    for (a, c) in b.nets.0.iter().zip(c.nets.get()) {
        let faces: Vec<Vec<u32>> = c.from.get().windows(2).map(|w| c.v.get()[w[0] as usize..w[1] as usize].to_vec()).collect();
        assert!(a.faces == faces, "faces");
        assert!(a.edges().collect::<Vec<_>>() == c.sides.get().iter().map(|s| (s.a, s.b)).collect::<Vec<_>>(), "edges");
    }
    same_v("still", &b.still, c.still.get());
    same_v("over", &b.over, c.over.get());
    assert!(b.down.iter().flatten().map(|x| x.to_bits()).eq(c.down.get().iter().flatten().map(|x| x.to_bits())), "down");
    b.on.len() * 3 + b.still.len() * 2
}

pub fn made_up(r: &mut Rng, times: usize) -> usize {
    let mut mem = Mem::new();
    let m: M = &mut *mem;
    let (b, c) = (bust::base(), unsafe { bust_base(m) });
    let mut n = same_base(b, &c);
    // A line, a few numbers a point, how far it misses.
    let line: Vec<u32> = b.nets.0[0].faces[3].iter().take(3).copied().collect();
    let mut k = Keep::default();
    assert_eq!(b.nets.chain(&line), unsafe { cage_chain(m, &c.nets, k.list(line)) }.get());
    for i in 0..times {
        let (mut mem, mut k) = (Mem::new(), Keep::default());
        let m: M = &mut *mem;
        // What a person is like, and a few whose sliders are far past what is meant.
        let wide = [1., 1., 1.6, 3.][i % 4];
        let face: Vec<f32> = FACE.iter().map(|_| if r.f() < 0.25 { 0. } else { r.s() * wide }).collect();
        let f = |s: &str| FACE.iter().position(|n| *n == s).map_or_else(|| panic!("no slider {s}"), |i| face[i]);
        let g: &dyn Fn(&str) -> f32 = &f;
        let zero = |r: &mut Rng, x: f32| if r.f() < 0.4 { 0. } else { x };
        let (masc, a, d, e, l) = (r.f(), r.f(), r.f(), r.f(), r.f());
        let like = Like { face: g, masc, old: zero(r, a), young: zero(r, d), heavy: zero(r, e), lean: zero(r, l) };
        let cl = CLike { face: ask_face, of: std::ptr::from_ref(&g).cast(), masc, old: like.old, young: like.young, heavy: like.heavy, lean: like.lean };
        let (h, ch) = (bust::head(b, &like), unsafe { bust_head(m, &c, &cl) });
        same_v(&format!("{i}: head"), &h.on, ch.on.get());
        assert!(vs(&[h.eye.at]) == vs(&[ch.eye.at]) && fs(&[h.eye.size, h.eye.tilt, h.eye.open]) == fs(&[ch.eye.size, ch.eye.tilt, ch.eye.open]), "{i}: eye");
        for f in ["blink", "squint", "jaw_open", "smile", "frown", "pucker", "brow_up", "brow_down", "sneer", "wink"] {
            let a = bust::feel(b, &h, f);
            same_v(&format!("{i}: {f}"), &a, unsafe { bust_feel(m, &c, &ch, k.text(f)) }.get());
            n += a.len();
        }
        n += on_head(&format!("{i}"), b, &c, &h, &ch, r, m, &mut k);
    }
    n
}
fn on_head(what: &str, b: &Base, c: &CBase, h: &Head, ch: &CHead, r: &mut Rng, m: M, k: &mut Keep) -> usize {
    let on = b.nets.through(&h.on, 6);
    let co = unsafe { cage_through(m, &c.nets, ch.on, 6) };
    same_v(&format!("{what}: through"), &on, co.get());
    let (at, ca) = (b.nets.smooth(&on), unsafe { cage_smooth3(m, &c.nets, co) });
    same_v(&format!("{what}: smooth"), &at, ca.get());
    let two: Vec<[f32; 2]> = on.iter().map(|_| [r.s(), r.f()]).collect();
    let ct = k.list(two.clone());
    assert!(b.nets.smooth(&two).iter().flatten().map(|x| x.to_bits()).eq(unsafe { cage_smooth(m, &c.nets, ct.p.cast(), 2) }.get().iter().map(|x| x.to_bits())), "{what}: two numbers");
    assert!(b.nets.misses(&at).into_iter().flatten().map(f32::to_bits).eq(unsafe { cage_misses(m, &c.nets, ca) }.get().iter().map(|x| x.to_bits())), "{what}: misses");
    let seed = r.next() as usize;
    let level: &dyn Fn(usize) -> usize = &|f| (f.wrapping_mul(2654435761) ^ seed) >> 5 & 3;
    let (t, ct) = (b.nets.tris(&at, level), unsafe { cage_tris(m, &c.nets, ca, Level { at: ask_level, of: std::ptr::from_ref(&level).cast(), all: 0 }) });
    assert!(t == ct.get(), "{what}: triangles");
    let tris: Vec<[u32; 3]> = t.iter().map(|t| t.0).collect();
    same_v(&format!("{what}: normals"), &cage::normals(&at, &tris), unsafe { cage_normals(m, ca, k.list(tris.clone())) }.get());
    on.len() + at.len() * 3 + t.len()
}
fn fat(r: &mut Rng, at: &str) -> (Option<Fat>, ChinFat) {
    if r.f() < 0.35 { return (None, ChinFat::default()) }
    let f = Fat { at: at.into(), much: (r.f() * 1.2) as f64, sag: r.f() as f64, folds: if r.f() < 0.5 { None } else { Some(r.below(6) as u32) }, lobe: None, span: Default::default() };
    let c = ChinFat { has: true, much: f.much as f32, sag: f.sag as f32, folds: f.folds.unwrap_or(2) };
    (Some(f), c)
}
/// Heavy heads on bodies.
pub fn heavy(r: &mut Rng, times: usize) -> usize {
    let mut mem = Mem::new();
    let base: M = &mut *mem;
    let (b, c, mut n) = (bust::base(), unsafe { bust_base(base) }, 0);
    for i in 0..times {
        let (mut mem, mut k) = (Mem::new(), Keep::default());
        let m: M = &mut *mem;
        let h = anybody(r, i * 7 + 1);
        let bones = h.bones().unwrap();
        let bs = body::Bones(&bones);
        let f = Field::new(body::pieces(&h, &bs));
        let cf = flesh(&mut k, m, &h, 6);
        let s = r.v();
        let like = Like { face: &|_| s[0] * 0.4, masc: r.f(), old: 0., young: 0., heavy: r.f(), lean: 0. };
        let head = bust::head(b, &like);
        let cm = 0.01 * body::scale(&bs);
        let from = add(bs.at("head"), [0., -0.01 + 0.01 * s[1], 0.06 * h.height as f32]);
        let at: Vec<V3> = b.nets.smooth(&b.nets.through(&head.on, 4)).iter().map(|p| add(from, mul(*p, cm))).collect();
        let ((ch, a), (ne, d), (jo, e), (br, g)) = (fat(r, "chins"), fat(r, "neck"), fat(r, "jowls"), fat(r, "brow"));
        let brief = r.f() < 0.3;
        let (x, y) = (Heavy { chins: ch, neck: ne, jowls: jo, brow: br, short: brief }, ChinHeavy { chins: a, neck: d, jowls: e, brow: g, brief });
        let t = chins::fatten(b, &at, &f, (from, cm), &x);
        same_v(&format!("{i}: {} {x:?}", h.kind), &t, unsafe { chin_fatten(m, &c, k.list(at), &cf, V3f(from), cm, &y, [1, 6][i % 2]) }.get());
        n += t.len();
        let _ = none::<u8>();
    }
    n
}
