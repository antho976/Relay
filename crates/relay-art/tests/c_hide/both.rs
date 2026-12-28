//! What the C of `c/hide` is given and gives, beside the Rust's own: a face, a person's plain numbers, marks. Used by the tests of what
//! leans on it too (`c_graft.rs`, `c_beast.rs`).

use super::mesh::b;
use super::mesh::c::{Bvh as CBvh, CMesh, List, Mem};
use super::rig::{none, CFigure, CHang, Keep, PlaceAsk, Text};
use relay_art::hide::marks::{Dot, Line, Marks, Stroke};
use relay_art::rig::human::{self, build::HumanRecipe, head::Face};
use relay_art::rig::Figure;
use relay_mesh::math::V3;
use std::ffi::c_void;

pub type M = *mut Mem;
#[repr(C)] #[derive(Clone, Copy)] pub struct RText { pub p: *const u8, pub n: usize }
pub fn rtext(s: &str) -> RText { RText { p: s.as_ptr(), n: s.len() } }
#[repr(C)] pub struct Way { pub name: Text, pub is: u32, pub how: u32, pub size: usize, pub n: usize, pub v: usize, pub parts: *const c_void, pub of: *const c_void }
/// Bytes of a thing of the recipe's, as large as its table says.
pub struct Thing(pub Vec<u64>);
impl Thing { pub fn at(&self) -> *const c_void { self.0.as_ptr().cast() } }
#[repr(C)] #[derive(Clone, Copy)] pub struct CStroke { pub line: u32, pub at: List<V3>, pub wide: List<f32>, pub deep: List<f32>, pub seed: u32 }      // c: HideStroke
#[repr(C)] #[derive(Clone, Copy)] pub struct CDot { pub spot: u32, pub at: V3, pub up: V3, pub way: V3, pub long: f32, pub r: f32, pub tall: f32, pub seed: u32 }      // c: HideDot
#[repr(C)] #[derive(Clone, Copy)] pub struct CBit { pub line: u32, pub whole: u32, pub a: V3, pub b: V3, pub wide: [f32; 2], pub deep: [f32; 2], pub from: f32, pub long: f32, pub seed: u32 }      // c: HideBit
#[repr(C)] #[derive(Clone, Copy)] pub struct CBox { pub at: u64, pub from: u32, pub to: u32 }      // c: HideBox
#[repr(C)] #[derive(Clone, Copy)] pub struct CSheet { pub from: [f32; 2], pub step: f32, pub size: [usize; 2], pub far: List<f32> }      // c: HideSheet
#[repr(C)] #[derive(Clone, Copy)] pub struct CChart { pub uv: List<[f32; 2]>, pub round: f32, pub every: f32, pub soft: f32, pub sheet: CSheet }      // c: HideChart
#[repr(C)] #[derive(Clone, Copy)] pub struct CHere { pub is: [f32; 8], pub way: V3 }      // c: MarkedHere
#[repr(C)] #[derive(Clone, Copy)] pub struct CMarks { pub key: [u8; 32], pub bits: List<CBit>, pub dots: List<CDot>, pub side: f32, pub boxes: List<CBox>, pub held: List<u32>, pub skin: List<CHere>, pub s: f32, pub charts: List<CChart> }      // c: HideMarks
#[repr(C)] #[derive(Clone, Copy)] pub struct CRims { pub lids: [List<[f32; 2]>; 2], pub red: [List<[f32; 2]>; 2], pub line: List<[f32; 2]> }
#[repr(C)] #[derive(Clone, Copy)] pub struct CFace {
    pub at: V3, pub cm: f32, pub eye: V3, pub ball: f32, pub lid: f32, pub open: [f32; 3], pub tilt: f32, pub mouth: [V3; 2], pub lips: [f32; 2], pub nose: V3, pub nose_wide: f32, pub cheek: V3, pub ear: V3, pub ear_size: f32,
    pub chin: V3, pub brow: List<V3>, pub hinge: V3, pub jaw: f32, pub iris: f32, pub lines: *const CRims,
}
#[repr(C)] #[derive(Clone, Copy)] pub struct CBone { pub name: Text, pub at: V3, pub to: V3, pub axis: V3 }      // c: HideBoneOf
#[repr(C)] #[derive(Clone, Copy)] pub struct CGround { pub mesh: *const CMesh, pub faces: List<u32>, pub tree: CBvh, pub normals: List<V3>, pub sums: List<f32>, pub bones: List<CBone>, pub names: List<Text>, pub hangs: List<CHang>, pub face: *const CFace, pub s: f32 }      // c: HideGround
#[repr(C)] #[derive(Clone, Copy)] pub struct COwn { pub kind: Text, pub at: Text, pub much: f64 }      // c: HideOwn
#[repr(C)] #[derive(Clone, Copy)] pub struct CNail { pub at: V3, pub way: V3, pub up: V3, pub wide: f32, pub long: f32 }      // c: HideNail
#[repr(C)] #[derive(Clone, Copy)] pub struct CPerson { pub brute: bool, pub own: List<COwn>, pub age: f64, pub weight: f64, pub muscle: f64, pub masc: f64, pub boned: bool, pub toes: List<[V3; 4]>, pub nails: List<CNail> }      // c: HidePerson
type Loop = List<[f64; 2]>;
#[repr(C)] #[derive(Clone, Copy)] pub struct Pen {
    pub of: *mut c_void, pub regions: extern "C" fn(*mut c_void, M, List<Loop>, *mut List<Loop>) -> bool, pub svg: extern "C" fn(*mut c_void, M, Text, *mut List<Loop>, *mut Text) -> bool,
    pub text: extern "C" fn(*mut c_void, M, Text, Text, *mut List<Loop>, *mut Text) -> bool,
}      // c: HidePen
#[repr(C)] #[derive(Clone, Copy)] pub struct COver { pub f: *const CFigure, pub mesh: *const CMesh, pub hangs: List<CHang>, pub person: *const CPerson, pub face: *const CFace, pub is: List<u8>, pub places: *const PlaceAsk, pub pen: *const Pen, pub threads: u32 }      // c: HideOver

/// Kept till the test ends: what the C was answered.
fn left<T: Clone>(v: &[T]) -> List<T> { if v.is_empty() { none() } else { List::of(Box::leak(v.to_vec().into_boxed_slice())) } }
fn loops(v: &[Vec<[f64; 2]>]) -> List<Loop> { left(&v.iter().map(|l| left(l)).collect::<Vec<_>>()) }
fn flattened(v: Vec<(Vec<[f64; 2]>, Vec<Vec<[f64; 2]>>)>) -> Vec<Vec<[f64; 2]>> { v.into_iter().flat_map(|(o, h)| std::iter::once(o).chain(h)).collect() }
fn wrong(e: &str, why: *mut Text) { unsafe { *why = Box::leak(std::ffi::CString::new(e).unwrap().into_boxed_c_str()).as_ptr() } }
extern "C" fn regions(_: *mut c_void, _: M, l: List<Loop>, out: *mut List<Loop>) -> bool {
    let all = l.get().iter().map(|l| l.get().to_vec()).collect();
    unsafe { *out = loops(&flattened(relay_art::model::text::regions(all))) }
    true
}
extern "C" fn svg(_: *mut c_void, _: M, d: Text, out: *mut List<Loop>, why: *mut Text) -> bool {
    match relay_art::model::text::svg(&super::rig::text(d), None) { Ok(l) => { unsafe { *out = loops(&l) }; true } Err(e) => { wrong(&e, why); false } }
}
extern "C" fn written(_: *mut c_void, _: M, t: Text, font: Text, out: *mut List<Loop>, why: *mut Text) -> bool {
    match relay_art::model::text::text(&super::rig::text(t), 1., &super::rig::text(font), 1., 0., 0.10) { Ok(l) => { unsafe { *out = loops(&flattened(l)) }; true } Err(e) => { wrong(&e, why); false } }
}
pub fn pen() -> Pen { Pen { of: std::ptr::null_mut(), regions, svg, text: written } }

pub fn face(k: &mut Keep, f: &Face) -> CFace {
    let lines = match &f.lines { None => std::ptr::null(), Some(l) => { let two = |k: &mut Keep, v: &[Vec<[f32; 2]>; 2]| [k.list(v[0].clone()), k.list(v[1].clone())]; let c = CRims { lids: two(k, &l.lids), red: two(k, &l.red), line: k.list(l.line.clone()) }; k.one(c) } };
    CFace { at: f.at, cm: f.cm, eye: f.eye, ball: f.ball, lid: f.lid, open: f.open, tilt: f.tilt, mouth: f.mouth, lips: f.lips, nose: f.nose, nose_wide: f.nose_wide, cheek: f.cheek, ear: f.ear, ear_size: f.ear_size, chin: f.chin, brow: k.list(f.brow.clone()), hinge: f.hinge, jaw: f.jaw, iris: f.iris, lines }
}
pub fn person(k: &mut Keep, h: &HumanRecipe) -> CPerson {
    let own = human::brute::hide(&h.kind).iter().map(|(a, b, m)| COwn { kind: k.text(a), at: k.text(b), much: *m }).collect();
    let (mut toes, mut nails, bones) = (Vec::new(), Vec::new(), h.bones().ok());
    if let Some(all) = &bones {
        let all = human::body::Bones(all);
        toes = human::foot::Frame::new(h, &all, human::body::scale(&all)).toes().collect();
        nails = human::hand::nails(h, &all).into_iter().chain(human::foot::nails(h, &all)).map(|n| CNail { at: n.at, way: n.way, up: n.up, wide: n.wide, long: n.long }).collect();
    }
    CPerson { brute: human::brute::of(&h.kind).is_some(), own: k.list(own), age: h.age, weight: h.weight, muscle: h.muscle, masc: h.masc, boned: bones.is_some(), toes: k.list(toes), nails: k.list(nails) }
}
/// Its bones as places ask for them.
pub fn bones(f: &Figure) -> Vec<relay_art::recipe::BoneRecipe> { relay_art::hide::said(f) }
pub struct Asked(pub Vec<relay_art::recipe::BoneRecipe>);
pub extern "C" fn look(of: *mut c_void, _: M, s: Text, o: *mut [f64; 3], d: *mut [f64; 3], why: *mut Text) -> bool {
    let a = unsafe { &*of.cast::<Asked>() };
    match relay_art::star_lines::look(&a.0, &super::rig::text(s)) { Ok(l) => { unsafe { *o = [l[0], l[1], l[2]]; *d = [l[3], l[4], l[5]] }; true } Err(e) => { wrong(&e.to_string(), why); false } }
}
pub fn places(a: &Asked) -> PlaceAsk { PlaceAsk { of: std::ptr::from_ref(a).cast_mut().cast(), look } }

fn bs(v: &[f32]) -> Vec<u32> { v.iter().map(|x| b(*x)).collect() }
fn b2(v: &[f32; 2]) -> [u32; 2] { v.map(b) }
fn v(x: &V3) -> [u32; 3] { x.map(b) }
/// The first that is not the same is told, and how many there are.
pub fn each<A, B, T: PartialEq + std::fmt::Debug>(what: &str, a: &[A], c: &[B], x: impl Fn(&A) -> T, y: impl Fn(&B) -> T) -> usize {
    for (i, (p, q)) in a.iter().zip(c).enumerate() { assert_eq!(x(p), y(q), "{what}: {i} of {} and {}", a.len(), c.len()) }
    assert_eq!(a.len(), c.len(), "{what}: how many");
    a.len()
}
pub fn strokes(what: &str, a: &[Stroke], c: &[CStroke]) -> usize {
    each(what, a, c, |s| (s.line as u32, s.seed, s.at.iter().map(v).collect::<Vec<_>>(), bs(&s.wide), bs(&s.deep)), |s| (s.line, s.seed, s.at.get().iter().map(v).collect::<Vec<_>>(), bs(s.wide.get()), bs(s.deep.get())))
}
pub fn dots(what: &str, a: &[Dot], c: &[CDot]) -> usize {
    each(what, a, c, |d| (d.spot as u32, v(&d.at), v(&d.up), v(&d.way), [b(d.long), b(d.r), b(d.tall), d.seed]), |d| (d.spot, v(&d.at), v(&d.up), v(&d.way), [b(d.long), b(d.r), b(d.tall), d.seed]))
}
pub fn marks(what: &str, a: &Marks, c: &CMarks) -> usize {
    let w = |s: &str| format!("{what}: {s}");
    assert_eq!(a.key, c.key, "{what}: key");
    let mut n = each(&w("bits"), &a.bits, c.bits.get(), |x| ((x.line as u32, x.whole, v(&x.a), v(&x.b)), b2(&x.wide), b2(&x.deep), [b(x.from), b(x.long), x.seed]), |x| ((x.line, x.whole, v(&x.a), v(&x.b)), b2(&x.wide), b2(&x.deep), [b(x.from), b(x.long), x.seed]));
    n += dots(&w("dots"), &a.dots, c.dots.get());
    assert_eq!((b(a.side), b(a.s)), (b(c.side), b(c.s)), "{what}: size");
    n += each(&w("boxes"), &a.boxes, c.boxes.get(), |x| *x, |x| (x.at, x.from, x.to));
    n += each(&w("held"), &a.held, c.held.get(), |x| *x, |x| *x);
    n += each(&w("skin"), &a.skin, c.skin.get(), |x| (x.is.map(b), v(&x.way)), |x| (x.is.map(b), v(&x.way)));
    assert_eq!(a.charts.len(), c.charts.n, "{what}: charts");
    for (i, (x, y)) in a.charts.iter().zip(c.charts.get()).enumerate() {
        assert_eq!([x.round, x.every, x.soft, x.sheet.step, x.sheet.from[0], x.sheet.from[1]].map(b), [y.round, y.every, y.soft, y.sheet.step, y.sheet.from[0], y.sheet.from[1]].map(b), "{what}: chart {i}");
        assert_eq!(x.sheet.size, y.sheet.size, "{what}: chart {i}");
        // Not a number is not a number, whichever.
        let q = |p: &[f32; 2]| p.map(|x| if x.is_nan() { 1 } else { b(x) });
        n += each(&w(&format!("chart {i}")), &x.uv, y.uv.get(), q, q);
        n += each(&w(&format!("sheet {i}")), &x.sheet.far, y.sheet.far.get(), |x| b(*x), |x| b(*x));
    }
    n
}
/// Only so that the names are used wherever this file is.
pub fn _names() -> Line { Line::Crease }
