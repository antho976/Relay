//! What the C of the textures calls a field, a scene and a batch, as `tests/c_tex.rs` has them, for the tests of the parts above c/tex.
use relay_art::tex::field::{Field, Frame, How, Kind, Lie, LineIs, Pattern};
use relay_art::tex::{way, Layer, Paint};
use relay_mesh::math::V3;
use std::any::Any;
use std::ffi::{c_char, c_void, CString};

pub use super::both::c::List as L;
pub fn none<T>() -> L<T> { L { p: std::ptr::null_mut(), n: 0, cap: 0 } }
/// A list lent to the C, which only reads it (or writes within it, for one that is `mut` where it was made).
pub fn l<T>(v: &[T]) -> L<T> { L { p: v.as_ptr().cast_mut(), n: v.len(), cap: v.len() } }
pub fn lm<T>(v: &mut [T]) -> L<T> { L { p: v.as_mut_ptr(), n: v.len(), cap: v.len() } }
#[repr(C)] #[derive(Clone, Copy)]
pub struct CPattern { pub kind: u32, pub size: f64, pub stretch: [f64; 3], pub octaves: u32, pub rough: f64, pub warp: f64, pub seed: u32, pub share: f64, pub wide: f64, pub shift: f64, pub fine: bool, pub boards: f64, pub laid: u32 }
#[repr(C)] #[derive(Clone, Copy, Default)] pub struct CStitch { pub length: f64, pub gap: f64, pub wide: f64, pub off: f64 }
#[repr(C)] pub struct CStamp { pub at: [f64; 3], pub up: [f64; 3], pub dir: [f64; 3], pub has: bool, pub size: [f64; 2], pub loops: L<L<[f64; 2]>>, pub ring: f64, pub soft: f64, pub deep: f64 }
#[repr(C)] #[derive(Clone, Copy)]
pub struct CField { pub is: u32, pub k: u32, pub a: f64, pub b: f64, pub p: [f64; 3], pub q: [f64; 3], pub noise: CPattern, pub stitch: CStitch, pub stamp: *const CStamp, pub line: *const c_void, pub what: *const c_void, pub mats: L<u32>, pub points: L<[f64; 3]>, pub curve: L<[f64; 2]>, pub name: *const c_char, pub of: L<CField> }
#[repr(C)] #[derive(Clone, Copy)] pub struct CFrame { pub at: V3, pub axes: [V3; 3], pub seed: u32, pub ends: [f32; 2] }
#[repr(C)] #[derive(Clone, Copy)] pub struct CSmall { pub side: usize, pub v: L<f32> }
#[repr(C)] #[derive(Clone, Copy)] pub struct CProbe { pub f: CField, pub small: CSmall }
#[repr(C)] #[derive(Clone, Copy)] pub struct CKept { pub p: CPattern, pub w: *mut c_void }
#[repr(C)] #[derive(Clone, Copy)] pub struct CRelief { pub by: f32, pub v: L<i16> }
#[repr(C)] #[derive(Clone, Copy)] pub struct COver { pub wide: f64, pub r: CRelief }
#[repr(C)] #[derive(Clone, Copy)] pub struct CPut { pub f: CField, pub at: V3, pub ways: [V3; 3] }
#[repr(C)] #[derive(Clone, Copy)] pub struct CMark { pub name: *const c_char, pub v: L<f32> }
#[repr(C)] #[derive(Clone, Copy)] pub struct CBoard { pub p: V3, pub seed: u32, pub off: f32 }
#[repr(C)] #[derive(Clone, Copy)]
pub struct CAbove {
    pub of: *const c_void,
    pub run: Option<extern "C" fn(*const c_void, *const c_void, *mut CBatch, *const CScene, L<f32>)>,
    pub line: Option<extern "C" fn(*const c_void, *const c_void) -> usize>,
    pub off: Option<extern "C" fn(*const c_void, usize, *const CBatch, L<[f32; 3]>)>,
    pub boards: Option<extern "C" fn(*const c_void, *const CBatch, f64, L<CBoard>) -> bool>,
    pub ends: Option<extern "C" fn(*const c_void, *const CBatch, L<f32>) -> bool>,
    pub course: Option<extern "C" fn(*const c_void, *const CBatch, f32, f32, L<[f32; 2]>) -> bool>,
}
#[repr(C)]
pub struct CScene { pub worked: L<CKept>, pub probes: L<CProbe>, pub frames: L<CFrame>, pub stamps: L<CPut>, pub marks: L<CMark>, pub relief: L<COver>, pub tiled: bool, pub tile: f32, pub above: CAbove }
#[repr(C)]
pub struct CBatch { pub mem: [u64; 6], pub px: f32, pub mat: u32, pub turned: bool, pub turn: [f32; 4], pub p: L<V3>, pub n: L<V3>, pub flat: L<[f32; 2]>, pub uv: L<[f32; 2]>, pub part: L<u32>, pub at: L<u32>, pub of: L<([u32; 3], V3)>, pub had: *mut c_void }
#[repr(C)] #[derive(Clone, Copy)] pub struct CPaint { pub is: u32, pub one: [f64; 3], pub field: CField, pub colours: L<[f64; 3]>, pub scan: *const c_void }
#[repr(C)] #[derive(Clone, Copy)]
pub struct CLayer { pub color: CPaint, pub glow: CPaint, pub rough: *const CField, pub metal: *const CField, pub height: *const CField, pub mask: *const CField, pub alpha: *const CField, pub lean: *const CField, pub level: f64, pub fill: f64, pub multiply: bool, pub grain: u8, pub grain_scale: f64, pub like: *const c_char }
#[repr(C)] pub struct CScans { pub of: *const c_void, pub color: Option<extern "C" fn(*const c_void, *const c_void, *const CBatch, *const CScene, L<V3>) -> bool> }

/// Keeps what the C's words point at while they are used.
#[derive(Default)]
pub struct Kept(pub Vec<Box<dyn Any>>);
impl Kept {
    pub fn list<T: 'static>(&mut self, v: Vec<T>) -> L<T> { let o = l(&v); self.0.push(Box::new(v)); o }
    pub fn text(&mut self, s: &str) -> *const c_char { let c = CString::new(s).unwrap(); let p = c.as_ptr(); self.0.push(Box::new(c)); p }
}

pub fn pattern_c(p: &Pattern) -> CPattern {
    CPattern { kind: p.kind as u32, size: p.size, stretch: p.stretch, octaves: p.octaves, rough: p.rough, warp: p.warp, seed: p.seed, share: p.share, wide: p.wide, shift: p.shift, fine: p.fine, boards: p.boards, laid: match p.laid { Lie::Model => 0, Lie::Piece => 1, Lie::Combed => 2 } }
}
pub const ABOVE: u32 = 28;
/// What a thing of the parts above begins with, here with the Rust's own behind it; and an edge.
#[repr(C)] pub struct CWhat { pub is: u32, pub said: *const c_char, pub of: *const c_void }      // c: What, and more
#[repr(C)] pub struct CRim { pub is: u32, pub said: *const c_char, pub r: f64 }      // c: RimAsk
#[repr(C)] #[derive(Clone, Copy)] pub struct COn { pub out: bool, pub at: [f64; 3], pub dir: [f64; 3] }      // c: On
#[repr(C)] pub struct CWay { pub of: L<L<COn>> }      // c: PaintWay
pub fn way_c(w: &way::Way, k: &mut Kept) -> *const c_void {
    let of: Vec<L<COn>> = w.0.iter().map(|s| k.list(s.iter().map(|o| match o { way::On::Near(p) => COn { out: false, at: *p, dir: [0.; 3] }, way::On::Out(p, d) => COn { out: true, at: *p, dir: *d } }).collect())).collect();
    let of = k.list(of);
    k.list(vec![CWay { of }]).p.cast()
}
pub fn field_c(f: &Field, k: &mut Kept) -> CField {
    let mut c = CField { is: 0, k: 0, a: 0., b: 0., p: [0.; 3], q: [0.; 3], noise: pattern_c(&Pattern::new(Kind::Smooth, 1.)), stitch: Default::default(), stamp: std::ptr::null(), line: std::ptr::null(), what: std::ptr::null(), mats: none(), points: none(), curve: none(), name: std::ptr::null(), of: none() };
    let mut one = |c: &mut CField, of: &Field| { let of = vec![field_c(of, k)]; c.of = k.list(of) };
    match f {
        Field::Num(x) => c.a = *x,
        Field::Noise(p) => { c.is = 1; c.noise = pattern_c(p) }
        Field::Ao(r) => (c.is, c.a) = (2, *r),
        Field::Edge(r) => (c.is, c.a) = (3, *r),
        Field::Cavity(r) => (c.is, c.a) = (4, *r),
        Field::Thin(r) => (c.is, c.a) = (5, *r),
        Field::Proud(r) => (c.is, c.a) = (6, *r),
        Field::Beside { r, of } => { (c.is, c.a) = (7, *r); c.mats = k.list(of.clone()) }
        Field::Raised { wide, by } => (c.is, c.a, c.b) = (8, *wide, *by),
        Field::Sunk { wide, by } => (c.is, c.a, c.b) = (9, *wide, *by),
        Field::Axis(a) => (c.is, c.k) = (10, *a as u32),
        Field::Flat(a) => (c.is, c.k) = (11, *a as u32),
        Field::Facing(p) => (c.is, c.p) = (12, *p),
        Field::Toward(p, q) => (c.is, c.p, c.q) = (13, *p, *q),
        Field::Ball { at, r } => (c.is, c.p, c.q) = (14, *at, *r),
        Field::Room(p, q) => (c.is, c.p, c.q) = (15, *p, *q),
        Field::Line { points, is } => { (c.is, c.line) = (16, way_c(points, k)); c.k = match is { LineIs::Off => 0, LineIs::Side => 1, LineIs::Along => 2 } }
        Field::Stitch { points, long, gap, wide, off } => { (c.is, c.line) = (17, way_c(points, k)); c.stitch = CStitch { length: *long, gap: *gap, wide: *wide, off: *off } }
        Field::Near { points, r } => { (c.is, c.a) = (18, *r); c.points = k.list(points.clone()) }
        Field::Stamp { at, up, dir, size, loops, ring, soft, deep } => {
            let loops: Vec<_> = loops.iter().map(|x| k.list(x.clone())).collect();
            let loops = k.list(loops);
            c.is = 19;
            c.stamp = k.list(vec![CStamp { at: *at, up: *up, dir: dir.unwrap_or_default(), has: dir.is_some(), size: *size, loops, ring: *ring, soft: *soft, deep: *deep }]).p;
        }
        Field::Part => c.is = 20,
        Field::Tall => c.is = 21,
        Field::Mark(name) => { c.is = 22; c.name = k.text(name) }
        Field::Op { how, of } => { c.is = 23; c.k = match how { How::Add => 0, How::Sub => 1, How::Mul => 2, How::Min => 3, How::Max => 4 }; let of = of.iter().map(|x| field_c(x, k)).collect(); c.of = k.list(of) }
        Field::Step { of, a, b } => { one(&mut c, of); (c.is, c.a, c.b) = (24, *a, *b) }
        Field::Curve { of, points } => { one(&mut c, of); c.is = 25; c.curve = k.list(points.clone()) }
        Field::Wave { of, period } => { one(&mut c, of); (c.is, c.a) = (26, *period) }
        Field::Pow { of, by } => { one(&mut c, of); (c.is, c.a) = (27, *by) }
        Field::Rim(r) | Field::Crease(r) => { let is = 1 + u32::from(matches!(f, Field::Crease(_))); let said = k.text(&format!("{is} {r}")); (c.is, c.k) = (ABOVE, 1); c.what = k.list(vec![CRim { is, said, r: *r }]).p.cast() }
        above => { let said = k.text(&serde_json::to_string(above).unwrap()); (c.is, c.what) = (ABOVE, k.list(vec![CWhat { is: 16, said, of: std::ptr::from_ref(above).cast() }]).p.cast()); c.k = if matches!(above, Field::Ornament { .. } | Field::Sewn { .. } | Field::Hide { .. } | Field::Pelt { .. } | Field::Visage(_) | Field::Face { .. } | Field::Hairs { .. }) { 12 } else { 1 } }
    }
    c
}

pub fn frames_c(f: &[Frame]) -> Vec<CFrame> { f.iter().map(|f| CFrame { at: f.at, axes: f.axes, seed: f.seed, ends: f.ends }).collect() }
pub fn paint_c(p: &Option<Paint>, k: &mut Kept) -> CPaint {
    let mut c = CPaint { is: 0, one: [0.; 3], field: field_c(&Field::Num(0.), k), colours: none(), scan: std::ptr::null() };
    match p {
        None => {}
        Some(Paint::One(x)) => (c.is, c.one) = (1, *x),
        Some(Paint::Ramp(f, x)) => { (c.is, c.field) = (2, field_c(f, k)); c.colours = k.list(x.clone()) }
        Some(p) => { let said = k.text(&serde_json::to_string(p).unwrap()); (c.is, c.scan) = (3, k.list(vec![CWhat { is: 17, said, of: std::ptr::from_ref(p).cast() }]).p.cast()) },
    }
    c
}

pub fn coat_c(l: &Layer, k: &mut Kept) -> CLayer {
    let mut one = |f: &Option<Field>, k: &mut Kept| f.as_ref().map_or(std::ptr::null(), |f| { let c = field_c(f, k); k.list(vec![c]).p.cast_const() });
    let (rough, metal, height, mask, alpha) = (one(&l.rough, k), one(&l.metal, k), one(&l.height, k), one(&l.mask, k), one(&l.alpha, k));
    let lean = l.lean.as_ref().map_or(std::ptr::null(), |l| { let c: Vec<CField> = l.iter().map(|f| field_c(f, k)).collect(); k.list(c).p.cast_const() });
    CLayer { color: paint_c(&l.color, k), glow: paint_c(&l.glow, k), rough, metal, height, mask, alpha, lean, level: l.level, fill: l.fill, multiply: l.multiply, grain: l.grain.map_or(0, |g| g.0), grain_scale: l.grain.map_or(0., |g| g.1), like: l.like.as_ref().map_or(std::ptr::null(), |s| k.text(s)) }
}
