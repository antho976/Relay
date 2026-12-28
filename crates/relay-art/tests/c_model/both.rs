//! A step of a solid told to `c/model`, and what is handed to it: flat outlines cut and joined by manifold's `CrossSection`, fields, and
//! what world, forge and vehicle make.

use crate::solids::{self, CMesh, CShape, Makers};
pub use crate::solids::{said, List, Mem, Rng, Why};         // and for sculpted.rs, which looks for them here
use manifold_rust::cross_section::CrossSection;
use manifold_rust::linalg::Vec2;
use relay_art::model::{self, place, Op};
use relay_art::recipe::{Shape, Solid};
use relay_art::solid::Files;
use relay_mesh::math::V3;
use std::collections::HashMap;
use std::ffi::{c_char, c_void, CString};
use std::sync::Mutex;

type D2 = [f64; 2];
type D3 = [f64; 3];
pub type Flats = List<List<D2>>;
#[repr(C)] #[derive(Clone, Copy, Debug)] pub struct Maybe { pub has: bool, pub x: f64 }
impl From<Option<f64>> for Maybe { fn from(x: Option<f64>) -> Maybe { Maybe { has: x.is_some(), x: x.unwrap_or(0.) } } }
#[repr(C)] #[derive(Clone, Copy)] pub struct CSweep { path: List<D3>, sections: Flats, scale: List<D2>, twist: List<f64>, closed: bool, cap: [bool; 2], has_up: bool, up: D3 }      // c: Sweep
#[repr(C)] #[derive(Clone, Copy)] pub struct CRope { path: List<D3>, r: f64, strands: u32, how: u32, pitch: f64, closed: bool, seg: u32, bound: bool }      // c: Rope
#[repr(C)] #[derive(Clone, Copy)] pub struct CChain { path: List<D3>, wire: f64, link: D2, how: u32, turn: f64, closed: bool, seg: u32 }      // c: Chain
#[repr(C)] #[derive(Clone, Copy)] pub struct CThread { r: f64, h: f64, pitch: f64, deep: f64, seg: u32, inside: bool }      // c: Thread
#[repr(C)] #[derive(Clone, Copy)] pub struct CPut { which: u32, xf: [[f64; 4]; 3] }      // c: Put
#[repr(C)] #[derive(Clone, Copy)] pub struct CSide { is: u32, way: V3 }      // c: FaceSide
#[repr(C)] #[derive(Clone, Copy)] pub struct CIn { is: bool, lo: D3, hi: D3 }      // c: In
#[repr(C)] #[derive(Clone, Copy)] pub struct CScatter { density: Maybe, gap: Maybe, has_n: bool, n: u32, by: *const c_void, seed: u64, align: f64, turn: f64, lean: f64, scale: D2, sink: f64, slope: D2, overlap: bool }      // c: Scatter
#[repr(C)] #[derive(Clone, Copy)] pub struct CStuds { side: CSide, every: f64, inset: f64, fill: bool, corners: bool, within: CIn }      // c: Studs
#[repr(C)] #[derive(Clone, Copy)] pub struct CLattice { n: [u32; 3], push: List<V3> }      // c: Lattice
#[repr(C)] #[derive(Clone, Copy)] pub struct CFollow { path: List<D3>, axis: u32, closed: bool, has_up: bool, fit: bool, up: D3 }      // c: Follow
#[repr(C)] #[derive(Clone, Copy)] pub struct CWrap { has_way: bool, way: V3, off: f64 }      // c: Wrap
#[repr(C)] #[derive(Clone, Copy)] pub struct CSetIn { side: CSide, inset: f64, deep: f64, bev: f64, within: CIn }      // c: SetIn
#[repr(C)] #[derive(Clone, Copy)] pub struct CGrooves { axis: u32, at: List<f64>, every: Maybe, w: f64, deep: f64 }      // c: Grooves
#[repr(C)] #[derive(Clone, Copy)] pub struct CGreeble { side: CSide, size: f64, high: f64, inset: f64, share: f64, seed: u64, within: CIn }      // c: Greeble
#[repr(C)] #[derive(Clone, Copy)] pub struct CFuse { r: f64, grow: f64, cell: Maybe, has_tris: bool, tris: u32 }      // c: Fuse
#[repr(C)] #[derive(Clone, Copy)] pub struct CMend { pub weld: f64, pub loose: f64, pub close: bool }      // c: Mend
#[repr(C)] #[derive(Clone, Copy)] pub struct CFit { size: Maybe, height: Maybe, pivot: *const c_char, up: *const c_char }      // c: Fit
#[repr(C)] #[derive(Clone, Copy)] pub struct CTrim { band: D2, along: u32 }      // c: Trim
#[repr(C)] #[derive(Clone, Copy)] pub struct COther { what: *const c_void, on: List<CShape>, keeps_uv: bool, levels: bool, fine: bool, level: u8, usual: u32 }      // c: OpOther
#[repr(C)] #[derive(Clone, Copy)] pub struct CHalves { axis: u32, above: bool }      // c: Op.halves
#[repr(C)] #[derive(Clone, Copy)] pub struct CRemesh { edge: f64, sharp: f64 }      // c: Op.remesh
#[repr(C)] #[derive(Clone, Copy)]
pub union How { copies: List<CPut>, scatter: CScatter, studs: CStuds, sweep: CSweep, rope: CRope, chain: CChain, thread: CThread, lattice: CLattice, follow: CFollow, wrap: CWrap, panel: CSetIn, grooves: CGrooves, greeble: CGreeble, fuse: CFuse, mend: CMend, fit: CFit, trim: CTrim, other: COther, halves: CHalves, remesh: CRemesh, none: u64 }
#[repr(C)] #[derive(Clone, Copy)] pub struct COp { is: u32, of: *const CShape, on: *const CShape, many: List<CShape>, how: How }

#[repr(C)] pub struct Flatwork {
    pub of: *const c_void,
    pub clean: extern "C" fn(*const c_void, *mut Mem, Flats) -> Flats,
    pub grown: extern "C" fn(*const c_void, *mut Mem, Flats, f64, bool, f64) -> Flats,
    pub plain: extern "C" fn(*const c_void, *mut Mem, Flats, f64) -> Flats,
    pub less: extern "C" fn(*const c_void, *mut Mem, Flats, Flats) -> Flats,
    pub apart: extern "C" fn(*const c_void, *mut Mem, Flats) -> List<Flats>,
    pub slices: extern "C" fn(*const c_void, *mut Mem, *const CMesh, *const f64, usize, *mut Flats) -> Why,
}
#[repr(C)] pub struct Needs { flat: *const Flatwork, of: *const c_void, other: extern "C" fn(*const Files, *mut Mem, *const COp, *const Makers, *mut CMesh) -> Why }
#[repr(C)] struct SculptNeeds { of: *const c_void, numbers: extern "C" fn(*const c_void, *mut Mem, *const CNet, List<V3>, *const *const relay_art::tex::field::Field, usize, f32, u32, *mut List<f32>) -> Why }      // c: SculptNeeds
#[repr(C)] #[derive(Clone, Copy)] struct CMark { name: *const c_char, v: List<f32> }      // c: NetMark
#[repr(C)] struct CNet { p: List<V3>, tris: List<[u32; 3]>, marks: List<CMark> }      // c: Net

extern "C" {
    fn model_work(mem: *mut Mem, op: *const COp, needs: *const Needs, by: *const Makers, out: *mut CMesh) -> Why;
    fn mem_grow(m: *mut Mem, p: *mut c_void, cap: *mut usize, least: usize, size: usize) -> *mut c_void;
}
pub fn keep<T>(x: T) -> &'static T { Box::leak(Box::new(x)) }
pub fn text(s: &str) -> *const c_char { keep(CString::new(s).unwrap()).as_ptr() }
pub fn list<T: Clone + 'static>(v: Vec<T>) -> List<T> { List::of(keep(v)) }
/// A list in memory of the C's own.
pub fn into<T: Copy>(mem: *mut Mem, v: &[T]) -> List<T> {
    if v.is_empty() { return List { p: std::ptr::null_mut(), n: 0, cap: 0 } }
    let mut cap = 0;
    let p = unsafe { mem_grow(mem, std::ptr::null_mut(), &mut cap, v.len(), std::mem::size_of::<T>()) }.cast::<T>();
    unsafe { std::ptr::copy_nonoverlapping(v.as_ptr(), p, v.len()) };
    List { p, n: v.len(), cap }
}

// ------------------------------------------------------------------ outlines, by the Rust's
// What was made of one is asked of the same one again: its first loop's place tells which.
static MADE: Mutex<Option<HashMap<usize, CrossSection>>> = Mutex::new(None);
fn give(mem: *mut Mem, c: CrossSection) -> Flats {
    let l: Vec<List<D2>> = c.to_polygons().iter().map(|l| into(mem, &l.iter().map(|p| [p.x, p.y]).collect::<Vec<_>>())).collect();
    let l = into(mem, &l);
    if l.n > 0 { MADE.lock().unwrap().get_or_insert_default().insert(l.p as usize, c); }
    l
}
fn had(f: Flats) -> CrossSection { if f.n == 0 { return CrossSection::default() } MADE.lock().unwrap().as_ref().unwrap()[&(f.p as usize)].clone() }
extern "C" fn clean(_: *const c_void, mem: *mut Mem, f: Flats) -> Flats { give(mem, CrossSection::new(f.get().iter().map(|l| l.get().iter().map(|p| Vec2::new(p[0], p[1])).collect()).collect())) }
extern "C" fn grown(_: *const c_void, mem: *mut Mem, f: Flats, by: f64, round: bool, miter: f64) -> Flats { let f = had(f); give(mem, if round { f.offset(by) } else { f.offset_with_params(by, 2, miter, 0) }) }
extern "C" fn plain(_: *const c_void, mem: *mut Mem, f: Flats, near: f64) -> Flats { give(mem, had(f).simplify(near)) }
extern "C" fn less(_: *const c_void, mem: *mut Mem, a: Flats, b: Flats) -> Flats { give(mem, had(a).difference(&had(b))) }
extern "C" fn apart(_: *const c_void, mem: *mut Mem, a: Flats) -> List<Flats> { let l: Vec<Flats> = had(a).decompose().into_iter().map(|c| give(mem, c)).collect(); into(mem, &l) }
extern "C" fn slices(_: *const c_void, mem: *mut Mem, m: *const CMesh, at: *const f64, n: usize, out: *mut Flats) -> Why {
    let mut shop = relay_art::solid::Shop::default();
    match shop.body(&solids::take(unsafe { &*m }), false, "the solid") {
        Ok(b) => { for i in 0..n { unsafe { *out.add(i) = give(mem, b.slice(*at.add(i))) } } std::ptr::null() }
        Err(e) => text(&e),
    }
}
pub static FLAT: Flatwork = Flatwork { of: std::ptr::null(), clean, grown, plain, less, apart, slices };
unsafe impl Sync for Flatwork {}
/// Another's, asked in its place: c_flat.rs looks at each call that goes by.
pub static FLAT_BY: std::sync::OnceLock<&'static Flatwork> = std::sync::OnceLock::new();
extern "C" fn other(f: *const Files, mem: *mut Mem, op: *const COp, _: *const Makers, out: *mut CMesh) -> Why {
    let (o, f) = unsafe { ((*op).how.other, &*f) };
    match if o.level == 255 { relay_art::shapes::shape_mesh(unsafe { &*o.what.cast::<Shape>() }, f) } else { model::work(unsafe { &*o.what.cast::<Op>() }, f) } { Ok(m) => { solids::put(mem, &m, out); std::ptr::null() } Err(e) => text(&e) }
}
pub fn needs(files: &Files) -> Needs { Needs { flat: FLAT_BY.get().copied().unwrap_or(&FLAT), of: (files as *const Files).cast(), other } }
extern "C" fn numbers(_: *const c_void, mem: *mut Mem, net: *const CNet, normals: List<V3>, f: *const *const relay_art::tex::field::Field, n: usize, cell: f32, _: u32, out: *mut List<f32>) -> Why {
    let n0 = unsafe { &*net };
    assert_eq!(n0.marks.n, 0);
    let net = relay_art::sculpt::net::Net { p: n0.p.get().to_vec(), tris: n0.tris.get().to_vec(), ..Default::default() };
    let f: Vec<&relay_art::tex::field::Field> = (0..n).map(|i| unsafe { &**f.add(i) }).collect();
    for (i, v) in relay_art::sculpt::numbers(&net, normals.get(), &f, cell).iter().enumerate() { unsafe { *out.add(i) = into(mem, v) } }
    std::ptr::null()
}
static SCULPT: SculptNeeds = SculptNeeds { of: std::ptr::null(), numbers };
unsafe impl Sync for SculptNeeds {}
pub fn makers(files: &Files, threads: u32) -> Makers { let mut m = solids::makers(files, threads); m.sculpt = (&raw const SCULPT).cast(); m }

// ------------------------------------------------------------------ a step told
/// What a step works on: made by the C as far as c/solid goes, and by the Rust where something in it is another part's.
pub fn part(s: &Shape) -> CShape {
    if !solids::has(s, &|s| matches!(s, Solid::Sculpt(_) | Solid::File { .. } | Solid::Body(_) | Solid::Burst { .. } | Solid::Spill { .. })) { return solids::told(s) }
    whole(s)
}
/// All of it by the Rust: told as a model is.
pub fn whole(s: &Shape) -> CShape {
    let model = Shape::Solid(Box::new(Solid::Model(Box::new(Op::Flat(s.clone())))));
    let mut c = solids::told(&model);
    // The word `other` is the first of what goes with a shape.
    unsafe { *(&raw mut c.with).cast::<*const c_void>() = (keep(s.clone()) as *const Shape).cast() };
    c
}
fn side(s: &place::Side) -> CSide { match s { place::Side::Way(w) => CSide { is: 0, way: *w }, place::Side::Sides => CSide { is: 1, way: [0.; 3] }, place::Side::All => CSide { is: 2, way: [0.; 3] } } }
fn within(b: &Option<[D3; 2]>) -> CIn { let [lo, hi] = b.unwrap_or_default(); CIn { is: b.is_some(), lo, hi } }
pub fn told(op: &Op, part: &dyn Fn(&Shape) -> CShape) -> COp {
    let nil = std::ptr::null();
    let one = |s: &Shape| keep(part(s)) as *const CShape;
    let many = |s: &[Shape]| list(s.iter().map(part).collect::<Vec<_>>());
    let none = List { p: std::ptr::null_mut(), n: 0, cap: 0 };
    let new = |is, of, on, many, how| COp { is, of, on, many, how };
    match op {
        Op::Copies { of, at } => new(0, nil, nil, many(of), How { copies: list(at.iter().map(|(which, x)| CPut { which: *which, xf: [x.0[0], x.0[1], x.0[2]] }).collect()) }),
        Op::Scatter(s) => new(1, nil, one(&s.on), many(&s.of), How { scatter: CScatter { density: s.density.into(), gap: s.gap.into(), has_n: s.n.is_some(), n: s.n.unwrap_or(0), by: s.by.as_ref().map_or(nil.cast(), |f| (keep(f.clone()) as *const relay_art::tex::field::Field).cast()), seed: s.seed, align: s.align, turn: s.turn, lean: s.lean, scale: s.scale, sink: s.sink, slope: s.slope, overlap: s.overlap } }),
        Op::Studs(s) => new(2, one(&s.of), one(&s.on), none, How { studs: CStuds { side: side(&s.side), every: s.every, inset: s.inset, fill: s.fill, corners: s.corners, within: within(&s.within) } }),
        Op::Sweep(s) => new(3, nil, nil, none, How { sweep: CSweep { path: list(s.path.clone()), sections: list(s.sections.iter().map(|l| list(l.clone())).collect()), scale: list(s.scale.clone()), twist: list(s.twist.clone()), closed: s.closed, cap: s.cap, has_up: s.up.is_some(), up: s.up.unwrap_or_default() } }),
        Op::Rope(s) => new(4, nil, nil, none, How { rope: CRope { path: list(s.path.clone()), r: s.r, strands: s.strands, how: match s.how.as_str() { "flat" => 1, "round" => 2, _ => 0 }, pitch: s.pitch, closed: s.closed, seg: s.seg, bound: s.bound } }),
        Op::Chain(s) => new(5, nil, nil, none, How { chain: CChain { path: list(s.path.clone()), wire: s.wire, link: s.link, how: match s.how.as_str() { "round" => 1, "square" => 2, "stud" => 3, _ => 0 }, turn: s.turn, closed: s.closed, seg: s.seg } }),
        Op::Thread(s) => new(6, nil, nil, none, How { thread: CThread { r: s.r, h: s.h, pitch: s.pitch, deep: s.deep, seg: s.seg, inside: s.inside } }),
        Op::Lattice(s) => new(7, one(&s.of), nil, none, How { lattice: CLattice { n: s.n, push: list(s.push.clone()) } }),
        Op::Follow(s) => new(8, one(&s.of), nil, none, How { follow: CFollow { path: list(s.path.clone()), axis: s.axis as u32, closed: s.closed, has_up: s.up.is_some(), fit: s.fit, up: s.up.unwrap_or_default() } }),
        Op::Wrap(s) => new(9, one(&s.of), one(&s.on), none, How { wrap: CWrap { has_way: s.way.is_some(), way: s.way.unwrap_or_default(), off: s.off } }),
        Op::Panel(s) => new(10, one(&s.of), nil, none, How { panel: CSetIn { side: side(&s.side), inset: s.inset, deep: s.deep, bev: s.bev, within: within(&s.within) } }),
        Op::Grooves(s) => new(11, one(&s.of), nil, none, How { grooves: CGrooves { axis: s.axis as u32, at: list(s.at.clone()), every: s.every.into(), w: s.w, deep: s.deep } }),
        Op::Greeble(s) => new(12, nil, one(&s.on), none, How { greeble: CGreeble { side: side(&s.side), size: s.size, high: s.high, inset: s.inset, share: s.share, seed: s.seed, within: within(&s.within) } }),
        Op::Fuse(s) => new(13, nil, nil, many(&s.of), How { fuse: CFuse { r: s.r, grow: s.grow, cell: s.cell.into(), has_tris: s.tris.is_some(), tris: s.tris.unwrap_or(0) } }),
        Op::Halves { of, axis, keep } => new(14, one(of), nil, none, How { halves: CHalves { axis: *axis as u32, above: *keep >= 0 } }),
        Op::Remesh { of, edge, sharp } => new(15, one(of), nil, none, How { remesh: CRemesh { edge: *edge, sharp: *sharp } }),
        Op::Mend(s) => new(16, one(&s.of), nil, none, How { mend: CMend { weld: s.weld, loose: s.loose, close: s.close } }),
        Op::Fit(s) => new(17, one(&s.of), nil, none, How { fit: CFit { size: s.size.into(), height: s.height.into(), pivot: text(&s.pivot), up: text(&s.up) } }),
        Op::Trim(s) => new(18, one(&s.of), nil, none, How { trim: CTrim { band: s.band, along: s.along as u32 } }),
        Op::Flat(s) => new(19, one(s), nil, none, How { none: 0 }),
        o => {
            let mut on = vec![];
            model::each(o, &mut |s| on.push(s.clone()));
            let me = model::solid(o.clone());
            let up = model::at_level(&me, 1).is_some();
            let level = match o { Op::Grown(g) => g.level, _ => 0 };
            new(20, nil, nil, none, How { other: COther { what: (keep(o.clone()) as *const Op).cast(), on: many(&on), keeps_uv: model::uv_of(&me) == relay_art::recipe::Uv::Kept, levels: up, fine: relay_art::sculpt::is_fine(&me), level, usual: relay_art::sculpt::usual(&me).unwrap_or(0) } })
        }
    }
}
/// A step held against the C's.
pub fn hold(op: &Op, files: &Files, threads: u32) -> Result<usize, String> {
    let x = model::work(op, files);
    let (k, n, by) = (told(op, &part), needs(files), makers(files, threads));
    solids::ask(|mem, out| unsafe { model_work(mem, &k, &n, &by, out) }, &x)
}
pub fn named(op: &Op) -> String { let t = format!("{op:?}"); t.split([' ', '(', '{']).next().unwrap_or("").to_string() }



// ------------------------------------------------------------------ whole shapes, each step of c/model's made by it
/// A shape told all the way down: a model as a step of the C's.
pub fn deep(s: &Shape) -> CShape {
    let word = |c: &mut CShape, i: usize, x: *const c_void| unsafe { *(&raw mut c.with).cast::<*const c_void>().add(i) = x };
    let model = |op: COp| { let mut c = whole(s); word(&mut c, 0, (keep(op) as *const COp).cast()); c };
    let Shape::Solid(x) = s else { return solids::told(s) };
    match &**x {
        Solid::Model(o) => model(told(o, &deep)),
        Solid::Sculpt(_) | Solid::File { .. } | Solid::Body(_) | Solid::Burst { .. } | Solid::Spill { .. } | Solid::Cloth(_) | Solid::Openwork(_) => {
            let other = COther { what: (keep(s.clone()) as *const Shape).cast(), on: list(vec![]), keeps_uv: model::uv_of(s) == relay_art::recipe::Uv::Kept, levels: false, fine: relay_art::sculpt::is_fine(s), level: 255, usual: relay_art::sculpt::usual(s).unwrap_or(0) };
            model(COp { is: 20, of: std::ptr::null(), on: std::ptr::null(), many: list(vec![]), how: How { other } })
        }
        Solid::Mix { of, with, .. } => { let mut c = solids::told(s); c.of = keep(deep(of)); word(&mut c, 1, list(with.iter().map(deep).collect::<Vec<_>>()).p.cast()); c }
        _ => { let mut c = solids::told(s); let b = solids::below(s); c.of = keep(deep(b[0])); c }
    }
}
extern "C" { fn model_is_fine(s: *const CShape) -> bool; fn model_usual(s: *const CShape) -> u32; }
extern "C" fn make(f: *const Files, mem: *mut Mem, s: *const CShape, by: *const Makers, out: *mut CMesh) -> Why { let n = needs(unsafe { &*f }); unsafe { model_work(mem, (*(&raw const (*s).with).cast::<*const COp>()).cast(), &n, by, out) } }
extern "C" fn fine(_: *const Files, s: *const CShape) -> bool { unsafe { model_is_fine(s) } }
extern "C" fn usual(_: *const Files, s: *const CShape) -> u32 { unsafe { model_usual(s) } }
/// What makes shapes told by `deep`.
#[repr(C)] pub struct Deep { of: *const Files, threads: u32, go_on: usize, make: Make, fine: extern "C" fn(*const Files, *const CShape) -> bool, usual: extern "C" fn(*const Files, *const CShape) -> u32, file: usize, sculpt: *const c_void }
type Make = extern "C" fn(*const Files, *mut Mem, *const CShape, *const Makers, *mut CMesh) -> Why;
pub fn deep_makers(files: &Files, threads: u32) -> Deep { Deep { of: files, threads, go_on: 0, make, fine, usual, file: 0, sculpt: (&raw const SCULPT).cast() } }
extern "C" { pub fn shape_mesh(mem: *mut Mem, s: *const CShape, by: *const Deep, out: *mut CMesh) -> Why; }

#[repr(C)] #[derive(Clone, Copy)] pub struct CLetter { pub outer: List<D2>, pub holes: Flats }      // c: Letter
#[repr(C)] pub struct Fonts { serif: (*const u8, usize), sans: (*const u8, usize) }
unsafe impl Sync for Fonts {}
impl Fonts { pub fn new(serif: Vec<u8>, sans: Vec<u8>) -> Fonts { let (a, b) = (keep(serif), keep(sans)); Fonts { serif: (a.as_ptr(), a.len()), sans: (b.as_ptr(), b.len()) } } }

// ------------------------------------------------------------------ an asset finished
#[repr(C)] #[derive(Clone, Copy)] pub struct CDone { collide: u32, pieces: u32, ao: f64, sharp: f64 }
#[repr(C)] #[derive(Clone, Copy)] pub struct CHullBox { size: D3, xf: [[f64; 4]; 3] }
#[repr(C)] #[derive(Clone, Copy)] pub struct CFinished { pub mesh: CMesh, pub collision: List<CMesh>, pub note: Why }
#[repr(C)] #[derive(Clone, Copy)] pub struct CPlacing { xf: [[f64; 4]; 3], grain: u32, box_uv: bool, uvscale: f64, wear_all: f64, offset: bool }
extern "C" {
    pub fn finish_asset(mem: *mut Mem, name: *const c_char, m: *const CMesh, done: *const CDone, boxes: *const CHullBox, n: usize, kept: *mut c_void, threads: u32) -> CFinished;
    pub fn hollow_open(mem: *mut Mem) -> *mut c_void;
    pub fn hollow_close(h: *mut c_void);
    fn solid_placed(mem: *mut Mem, m: *mut CMesh, p: *const CPlacing, asset: *const c_char, index: u32, slot: u32, inner: u32);
    fn solid_joined(mem: *mut Mem, of: *const *const CMesh, n: usize) -> CMesh;
}
use relay_art::recipe::{AssetRecipe, Collide, Done, HullBox, Uv};
pub fn done(d: &Done) -> CDone {
    let (collide, pieces) = match d.collide { Collide::Hull => (0, 0), Collide::Boxes => (1, 0), Collide::Mesh => (2, 0), Collide::Box => (3, 0), Collide::Ball => (4, 0), Collide::Capsule => (5, 0), Collide::Convex(n) => (6, n as u32), Collide::No => (7, 0) };
    CDone { collide, pieces, ao: d.ao, sharp: d.sharp }
}
pub fn finished(x: &relay_art::finish::Finished, y: &CFinished) -> Result<usize, String> {
    let (note, own) = (x.notes.first().cloned(), solids::said(y.note));
    if note != own { return Err(format!("notes {note:?} and {own:?}")) }
    let mut n = solids::alike(&Ok(x.mesh.clone()), std::ptr::null(), &y.mesh)?;
    if x.collision.len() != y.collision.n { return Err(format!("collision of {} and {}", x.collision.len(), y.collision.n)) }
    for (i, (a, b)) in x.collision.iter().zip(y.collision.get()).enumerate() { n += solids::alike(&Ok(a.clone()), std::ptr::null(), b).map_err(|e| format!("collision {i}: {e}"))? }
    Ok(n)
}
pub fn finish(name: &str, m: *const CMesh, d: &Done, boxes: &[HullBox], kept: *mut c_void, threads: u32, x: &relay_art::finish::Finished) -> Result<usize, String> {
    let b: Vec<CHullBox> = boxes.iter().map(|b| CHullBox { size: b.size, xf: b.xf.0 }).collect();
    let mut mem = Mem::new();
    let name = CString::new(name).unwrap();
    let y = unsafe { finish_asset(&mut *mem, name.as_ptr(), m, &done(d), b.as_ptr(), b.len(), kept, threads) };
    finished(x, &y)
}
/// An asset of a recipe by the C: every part made, put where it goes, joined.
pub fn asset(mem: *mut Mem, a: &AssetRecipe, files: &Files, threads: u32) -> Result<CMesh, String> {
    let mats = relay_art::build::slots(a);
    let name = CString::new(a.name.as_str()).unwrap();
    let by = deep_makers(files, threads);
    let mut all: Vec<CMesh> = vec![];
    for (i, p) in a.parts.iter().enumerate() {
        let mut m: CMesh = unsafe { std::mem::zeroed() };
        if let Some(e) = solids::said(unsafe { shape_mesh(mem, &deep(&p.shape), &by, &mut m) }) { return Err(e) }
        let [s, n] = relay_art::build::slot_of(&mats, p);
        let at = CPlacing { xf: p.xf.0, grain: p.grain as u32, box_uv: p.uv == Uv::Box, uvscale: p.uvscale, wear_all: p.wear_all, offset: p.offset };
        unsafe { solid_placed(mem, &mut m, &at, name.as_ptr(), i as u32, s, n) };
        all.push(m);
    }
    let of: Vec<*const CMesh> = all.iter().map(|m| m as *const CMesh).collect();
    Ok(unsafe { solid_joined(mem, of.as_ptr(), of.len()) })
}

// ------------------------------------------------------------------ tangents, and files made elsewhere
#[repr(C)] #[derive(Clone, Copy)] pub struct CNamed { p: *const u8, n: usize }
#[repr(C)] #[derive(Clone, Copy)] pub struct CImported { mesh: CMesh, collision: List<CMesh>, mats: List<CNamed>, worn: List<CNamed>, name: CNamed }
extern "C" {
    fn finish_tangents(mem: *mut Mem, m: *const CMesh, uv: List<[f32; 2]>) -> List<[f32; 4]>;
    fn import_glb(mem: *mut Mem, file: *const u8, n: usize, name: CNamed, out: *mut CImported) -> Why;
    fn import_stl(mem: *mut Mem, file: *const u8, n: usize, at: *mut List<[f32; 3]>, facing: *mut List<[i16; 3]>) -> Why;
}
fn told_name(n: CNamed) -> String { if n.n == 0 { String::new() } else { String::from_utf8(unsafe { std::slice::from_raw_parts(n.p, n.n) }.to_vec()).unwrap() } }
pub fn tangents(m: &relay_mesh::Mesh, uv: &[[f32; 2]]) -> Result<usize, String> {
    let x = relay_art::tex::bake::tangents(m, uv);
    let k = solids::give(m);
    let mut mem = Mem::new();
    let uv = into(&mut *mem, uv);
    let y = unsafe { finish_tangents(&mut *mem, &k.m, uv) };
    if x.len() != y.n { return Err(format!("{} and {} tangents", x.len(), y.n)) }
    let part = x.iter().zip(y.get()).position(|(a, b)| a.map(f32::to_bits) != b.map(f32::to_bits));
    part.map_or(Ok(x.len() * 4), |i| Err(format!("tangent {i} of {}: {:?} and {:?}", x.len(), x[i], y.get()[i])))
}
pub fn import(file: &[u8], x: &Result<relay_art::finish::Finished, String>) -> Result<usize, String> {
    let mut mem = Mem::new();
    let mut y: CImported = unsafe { std::mem::zeroed() };
    let name = CNamed { p: b"given".as_ptr(), n: 5 };
    let why = solids::said(unsafe { import_glb(&mut *mem, file.as_ptr(), file.len(), name, &mut y) });
    match (x, why) {
        (Err(a), Some(b)) => if *a == b { Ok(1) } else { Err(format!("\"{a}\" and \"{b}\"")) },
        (Ok(x), None) => {
            let names = |l: List<CNamed>| l.get().iter().map(|n| told_name(*n)).collect::<Vec<_>>();
            if x.name != told_name(y.name) || x.mats != names(y.mats) || x.worn != names(y.worn) { return Err(format!("names {} {:?} {:?} and {} {:?} {:?}", x.name, x.mats, x.worn, told_name(y.name), names(y.mats), names(y.worn))) }
            let mut n = solids::alike(&Ok(x.mesh.clone()), std::ptr::null(), &y.mesh)?;
            if x.collision.len() != y.collision.n { return Err("collision".into()) }
            for (a, b) in x.collision.iter().zip(y.collision.get()) { n += solids::alike(&Ok(a.clone()), std::ptr::null(), b)? }
            Ok(n)
        }
        (a, b) => Err(format!("{:?} and {b:?}", a.as_ref().map(|_| ()))),
    }
}
pub fn stl(file: &[u8], x: &Result<relay_solid::File, String>) -> Result<usize, String> {
    let mut mem = Mem::new();
    let (mut at, mut facing) = unsafe { std::mem::zeroed::<(List<[f32; 3]>, List<[i16; 3]>)>() };
    let why = solids::said(unsafe { import_stl(&mut *mem, file.as_ptr(), file.len(), &mut at, &mut facing) });
    match (x, why) {
        (Err(a), Some(b)) => if *a == b { Ok(1) } else { Err(format!("\"{a}\" and \"{b}\"")) },
        (Err(a), None) if a == "the file has no triangles" && at.n == 0 => Ok(1),
        (Ok(x), None) => {
            if x.at.iter().flatten().map(|a| a.to_bits()).ne(at.get().iter().flatten().map(|a| a.to_bits())) { return Err("where".into()) }
            if x.facing.len() != facing.n { return Err("how many ways".into()) }
            if let Some(i) = x.facing.iter().zip(facing.get()).position(|(a, b)| a != b) { return Err(format!("way {i}: {:?} and {:?}", x.facing[i], facing.get()[i])) }
            Ok(at.n * 6)
        }
        (a, b) => Err(format!("{:?} and {b:?}", a.as_ref().map(|_| ()))),
    }
}

// ------------------------------------------------------------------ for the clock alone
pub fn run(op: &Op, files: &Files, threads: u32) {
    let (k, n, by) = (told(op, &part), needs(files), makers(files, threads));
    let mut mem = Mem::new();
    let mut out: CMesh = unsafe { std::mem::zeroed() };
    std::hint::black_box(unsafe { model_work(&mut *mem, &k, &n, &by, &mut out) });
}
pub fn finish_only(m: &CMesh, d: &Done, threads: u32) {
    let mut mem = Mem::new();
    std::hint::black_box(unsafe { finish_asset(&mut *mem, c"a".as_ptr(), m, &done(d), std::ptr::null(), 0, std::ptr::null_mut(), threads) });
}
pub fn tangents_only(m: &CMesh, uv: &[[f32; 2]]) { let mut mem = Mem::new(); std::hint::black_box(unsafe { finish_tangents(&mut *mem, m, List::of(uv)) }); }
