//! `c/solid` beside `src/shapes.rs`, `solid.rs` and what goes with them: the same shape told to both, and each bit of the mesh each makes.

#[path = "../c_mesh/both.rs"]
#[allow(dead_code)]
pub mod mesh;

pub use mesh::c::{CLayer, CMesh, List, Mem};
pub use mesh::{give, Rng};
use relay_art::recipe::{Shape, Solid};
use relay_art::solid::Files;
use relay_mesh::math::V3;
use relay_mesh::{Data, Domain, Layer, Mesh};
use std::ffi::{c_char, c_void, CStr, CString};
use std::sync::Arc;

pub type Why = *const c_char;
pub fn said(w: Why) -> Option<String> { (!w.is_null()).then(|| unsafe { CStr::from_ptr(w) }.to_str().unwrap().into()) }

#[repr(C)] #[derive(Clone, Copy)]
pub struct CBox { pub size: [f64; 3], pub bev: f64, pub seg: u32 }      // c: ShapeBox
#[repr(C)] #[derive(Clone, Copy)]
pub struct CSheet { outer: List<[f64; 2]>, holes: List<List<[f64; 2]>>, t: f64, bev: f64, seg: u32 }      // c: ShapeSheet
#[repr(C)] #[derive(Clone, Copy)]
pub struct CLathe { prof: List<[f64; 2]>, seg: u32, rim: List<u32>, inside: bool }      // c: ShapeLathe
#[repr(C)] #[derive(Clone, Copy)]
pub struct CTube { pts: List<[f64; 3]>, radii: List<f64>, seg: u32, cap: bool, closed: bool }      // c: ShapeTube
#[repr(C)] #[derive(Clone, Copy)]
pub struct CLoft { loops: List<List<[f64; 3]>>, cap: [bool; 2], wear: List<u32> }      // c: ShapeLoft
#[repr(C)] #[derive(Clone, Copy)]
pub struct CTris { at: List<V3>, tris: List<[u32; 3]>, uvs: List<[f32; 2]>, has: bool }      // c: ShapeMesh
#[repr(C)] #[derive(Clone, Copy)]
pub struct CMix { how: u32, with: List<CShape> }      // c: ShapeMix
#[repr(C)] #[derive(Clone, Copy)]
pub struct CBevel { r: f64, seg: u32, sharp: f64, boxed: bool, lo: [f64; 3], hi: [f64; 3] }      // c: ShapeBevel
#[repr(C)] #[derive(Clone, Copy)]
pub struct CSmooth { steps: u32, sharp: f64 }      // c: ShapeSmooth
#[repr(C)] #[derive(Clone, Copy)]
pub struct CFewer { tris: u32, error: f64 }      // c: ShapeFewer
#[repr(C)] #[derive(Clone, Copy)]
pub struct CWarp { how: u32, amount: f64, axis: u32, has_from: bool, has_to: bool, from: f64, to: f64 }      // c: ShapeWarp
#[repr(C)] #[derive(Clone, Copy)]
pub struct CRough { amount: f64, size: f64, seed: u64 }      // c: ShapeRough
#[repr(C)] #[derive(Clone, Copy)]
pub struct CTorn { pub open: f64, pub petals: u32, pub start: f64, pub seed: u32, pub piece: u32 }      // c: Torn
#[repr(C)] #[derive(Clone, Copy)]
pub struct CSpill { pub at: [f64; 3], pub runs: u32, pub wide: f64, pub length: f64, pub pool: f64, pub seed: u32 }
#[repr(C)] #[derive(Clone, Copy)]
pub struct CSpilled { on: List<CShape>, how: CSpill }      // c: ShapeSpill
#[repr(C)] #[derive(Clone, Copy)]
pub struct CFile { path: *const c_char, only: *const c_char }      // c: ShapeFile
#[repr(C)] #[derive(Clone, Copy)]
pub union Of { cube: CBox, sheet: CSheet, lathe: CLathe, tube: CTube, loft: CLoft, mesh: CTris, mix: CMix, moved: [[f64; 4]; 3], bevel: CBevel, one: f64, smooth: CSmooth, fewer: CFewer, warp: CWarp, rough: CRough, burst: CTorn, spill: CSpilled, file: CFile, other: *const c_void }
#[repr(C)] #[derive(Clone, Copy)]
pub struct CShape { pub is: u32, pub of: *const CShape, pub with: Of }

#[repr(C)]
pub struct Makers {
    of: *const c_void,
    threads: u32,
    go_on: Option<extern "C" fn(*const c_void) -> bool>,
    make: Option<extern "C" fn(*const Files, *mut Mem, *const CShape, *const Makers, *mut CMesh) -> Why>,
    fine: Option<extern "C" fn(*const Files, *const CShape) -> bool>,
    usual: Option<extern "C" fn(*const Files, *const CShape) -> u32>,
    file: Option<extern "C" fn(*const Files, *const c_char, *mut *const *const c_char, *mut usize) -> *const CMesh>,
    pub sculpt: *const c_void,
}

extern "C" {
    fn shape_mesh(mem: *mut Mem, s: *const CShape, by: *const Makers, out: *mut CMesh) -> Why;
    pub fn solid_fewer(mem: *mut Mem, m: *const CMesh, tris: usize, error: f32, out: *mut CMesh) -> Why;
    pub fn solid_fewer_sewn(mem: *mut Mem, m: *const CMesh, tris: usize, out: *mut CMesh) -> Why;
    pub fn solid_fewer_posed(mem: *mut Mem, m: *const CMesh, tris: usize, poses: *const List<V3>, n: usize, loose: bool, out: *mut CMesh) -> Why;
    pub fn solid_fewer_flat(mem: *mut Mem, m: *const CMesh, tris: usize, out: *mut CMesh) -> Why;
    pub fn solid_fewer_turned(mem: *mut Mem, m: *const CMesh, error: f32, out: *mut CMesh) -> Why;
    pub fn solid_fewer_of(mem: *mut Mem, m: *const CMesh, which: List<u8>, error: f32, out: *mut CMesh) -> Why;
    pub fn net_thin(mem: *mut Mem, m: *const CMesh, most: usize, exact: bool, threads: u32) -> CMesh;
    pub fn net_carry(mem: *mut Mem, from: *const *const CMesh, n: usize, to: *mut CMesh, near: f32, threads: u32);
    pub fn mesh_copy(mem: *mut Mem, m: *const CMesh) -> CMesh;
}

fn keep<T>(x: T) -> &'static T { Box::leak(Box::new(x)) }
fn text(s: &str) -> *const c_char { keep(CString::new(s).unwrap()).as_ptr() }
fn list<T: Clone + 'static>(v: Vec<T>) -> List<T> { List::of(keep(v)) }

/// A shape as the C is told it; what a part of its own makes goes as the Rust's shape. What it is made of is never let go: it is a test.
pub fn told(s: &Shape) -> CShape {
    let new = |is, with| CShape { is, of: std::ptr::null(), with };
    let s = match s {
        Shape::Box { size, bev, seg } => return new(0, Of { cube: CBox { size: *size, bev: *bev, seg: *seg } }),
        Shape::Sheet { outer, holes, t, bev, seg } => return new(1, Of { sheet: CSheet { outer: list(outer.clone()), holes: list(holes.iter().map(|h| list(h.clone())).collect()), t: *t, bev: *bev, seg: *seg } }),
        Shape::Lathe { prof, seg, rim, inside } => return new(2, Of { lathe: CLathe { prof: list(prof.clone()), seg: *seg, rim: list(rim.clone()), inside: *inside } }),
        Shape::Tube { pts, radii, seg, cap, closed } => return new(3, Of { tube: CTube { pts: list(pts.clone()), radii: list(radii.clone()), seg: *seg, cap: *cap, closed: *closed } }),
        Shape::Loft { loops, cap, wear } => return new(4, Of { loft: CLoft { loops: list(loops.iter().map(|h| list(h.clone())).collect()), cap: *cap, wear: list(wear.clone()) } }),
        Shape::Mesh { positions, tris, uvs } => return new(5, Of { mesh: CTris { at: list(positions.clone()), tris: list(tris.clone()), uvs: list(uvs.clone().unwrap_or_default()), has: uvs.is_some() } }),
        Shape::Solid(x) => (s, &**x),
    };
    let on = |is, of: &Shape, with| CShape { is, of: keep(told(of)), with };
    let other = |is| new(is, Of { other: keep(s.0.clone()) as *const Shape as *const c_void });
    match s.1 {
        Solid::Mix { of, how, with } => on(6, of, Of { mix: CMix { how: match how.as_str() { "cut" => 0, "keep" => 2, _ => 1 }, with: list(with.iter().map(told).collect()) } }),
        Solid::Moved { of, xf } => on(7, of, Of { moved: [xf.0[0], xf.0[1], xf.0[2]] }),
        Solid::Bevel { of, r, seg, sharp, within } => { let [lo, hi] = within.unwrap_or_default(); on(8, of, Of { bevel: CBevel { r: *r, seg: *seg, sharp: *sharp, boxed: within.is_some(), lo, hi } }) }
        Solid::Thicken { of, t } => on(9, of, Of { one: *t }),
        Solid::Smooth { of, steps, sharp } => on(10, of, Of { smooth: CSmooth { steps: *steps, sharp: *sharp } }),
        Solid::Fewer { of, tris, error } => on(11, of, Of { fewer: CFewer { tris: *tris, error: *error } }),
        Solid::Dense { of, edge } => on(12, of, Of { one: *edge }),
        Solid::Warp { of, how, amount, axis, from, to } => on(13, of, Of { warp: CWarp { how: match how.as_str() { "bend" => 0, "twist" => 1, _ => 2 }, amount: *amount, axis: *axis as u32, has_from: from.is_some(), has_to: to.is_some(), from: from.unwrap_or(0.), to: to.unwrap_or(0.) } }),
        Solid::Rough { of, amount, size, seed } => on(14, of, Of { rough: CRough { amount: *amount, size: *size, seed: *seed } }),
        Solid::Burst { of, torn: t } => on(15, of, Of { burst: CTorn { open: t.open, petals: t.petals, start: t.start, seed: t.seed, piece: t.piece } }),
        Solid::Spill { on, how } => new(16, Of { spill: CSpilled { on: list(on.iter().map(told).collect()), how: CSpill { at: how.at, runs: how.runs, wide: how.wide, length: how.long, pool: how.pool, seed: how.seed } } }),
        Solid::Sculpt(x) => on(17, &x.of, Of { other: super::sculpted::told(x) }),
        Solid::File { path, only } => new(18, Of { file: CFile { path: text(path), only: only.as_ref().map_or(std::ptr::null(), |o| text(o)) } }),
        Solid::Cloth(_) => other(19),
        Solid::Body(_) => other(20),
        Solid::Openwork(_) => other(21),
        Solid::Model(_) => other(22),
    }
}

/// How the C is told a mesh in memory of its own.
pub fn put(mem: *mut Mem, m: &Mesh, out: *mut CMesh) { let g = give(m); unsafe { *out = mesh_copy(mem, &g.m) } }
fn err(e: String) -> Why { text(&e) }
fn of<'a>(s: *const CShape) -> &'a Shape { unsafe { &*(*s).with.other.cast::<Shape>() } }
extern "C" fn make(f: *const Files, mem: *mut Mem, s: *const CShape, _: *const Makers, out: *mut CMesh) -> Why {
    match relay_art::shapes::shape_mesh(of(s), unsafe { &*f }) { Ok(m) => { put(mem, &m, out); std::ptr::null() } Err(e) => err(e) }
}
extern "C" fn fine(_: *const Files, s: *const CShape) -> bool { relay_art::sculpt::is_fine(of(s)) }
extern "C" fn usual(_: *const Files, s: *const CShape) -> u32 { relay_art::sculpt::usual(of(s)).unwrap_or(0) }
extern "C" fn file(f: *const Files, path: *const c_char, mats: *mut *const *const c_char, n: *mut usize) -> *const CMesh {
    let Some((_, f)) = unsafe { &*f }.get(unsafe { CStr::from_ptr(path) }.to_str().unwrap()) else { return std::ptr::null() };
    let names: &Vec<*const c_char> = keep(f.mats.iter().map(|m| text(m)).collect());
    unsafe { (*mats, *n) = (names.as_ptr(), names.len()) };
    &keep(give(keep(f.mesh.clone()))).m
}
pub fn makers(files: &Files, threads: u32) -> Makers {
    Makers { of: (files as *const Files).cast(), threads, go_on: None, make: Some(make), fine: Some(fine), usual: Some(usual), file: Some(file), sculpt: super::sculpted::needs() }
}

pub fn take(m: &CMesh) -> Mesh {
    fn l<T: Clone>(d: &List<u32>) -> Arc<Vec<T>> { Arc::new(List::<T> { p: d.p.cast(), n: d.n, cap: d.cap }.get().to_vec()) }
    let layers = m.layers.get().iter().map(|y| Layer {
        name: unsafe { CStr::from_ptr(y.name) }.to_str().unwrap().into(),
        domain: [Domain::Point, Domain::Face, Domain::Corner][y.by as usize],
        data: match y.data.kind { 0 => Data::F32(l(&y.data.list)), 1 => Data::V2(l(&y.data.list)), 2 => Data::V3(l(&y.data.list)), 3 => Data::Rgba8(l(&y.data.list)), _ => Data::U32(l(&y.data.list)) },
    }).collect();
    Mesh { positions: Arc::new(m.at.get().to_vec()), face_offsets: Arc::new(m.from.get().to_vec()), corner_verts: Arc::new(m.corners.get().to_vec()), layers }
}
fn b(x: &f32) -> u32 { if x.is_nan() { 0x7fc0_0000 } else { x.to_bits() } }
fn words(d: &Data) -> Vec<u32> {
    match d {
        Data::F32(v) => v.iter().map(b).collect(),
        Data::V2(v) => v.iter().flatten().map(b).collect(),
        Data::V3(v) => v.iter().flatten().map(b).collect(),
        Data::U32(v) => v.to_vec(),
        Data::Rgba8(v) => v.iter().map(|c| u32::from_le_bytes(*c)).collect(),
    }
}
/// Where two meshes part: the Rust's first.
pub fn parts(x: &Mesh, y: &Mesh) -> Option<String> {
    if x.face_offsets != y.face_offsets { return Some(format!("faces, {} and {}", x.faces(), y.faces())) }
    let p = |m: &Mesh| -> Vec<u32> { m.positions.iter().flatten().map(b).collect() };
    let (px, py) = (p(x), p(y));
    if px.len() != py.len() { return Some(format!("points, {} and {}", px.len() / 3, py.len() / 3)) }
    if let Some(i) = px.iter().zip(&py).position(|(a, b)| a != b) { return Some(format!("point {} of {}: {:?} and {:?}", i / 3, px.len() / 3, x.positions[i / 3], y.positions[i / 3])) }
    if let Some(i) = x.corner_verts.iter().zip(y.corner_verts.iter()).position(|(a, b)| a != b) { return Some(format!("corner {i}")) }
    let n = |m: &Mesh| -> Vec<(String, u8)> { m.layers.iter().map(|l| (l.name.to_string(), l.domain as u8)).collect() };
    if n(x) != n(y) { return Some(format!("layers {:?} and {:?}", n(x), n(y))) }
    for (a, b) in x.layers.iter().zip(&y.layers) {
        let (u, v) = (words(&a.data), words(&b.data));
        if u != v { let i = u.iter().zip(&v).position(|(a, b)| a != b).unwrap_or(0); return Some(format!("layer {} at {i} of {} and {}: {:?} and {:?}", a.name, u.len(), v.len(), f32::from_bits(u[i]), f32::from_bits(v[i]))) }
    }
    None
}
/// What each answered, and how they part; how much was held against each other, in numbers.
pub fn alike(x: &Result<Mesh, String>, why: Why, y: &CMesh) -> Result<usize, String> {
    match (x, said(why)) {
        (Ok(x), None) => { let y = take(y); parts(x, &y).map_or(Ok(x.positions.len() * 3 + x.corners() + x.layers.iter().map(|l| words(&l.data).len()).sum::<usize>()), Err) }
        (Err(x), Some(y)) => if *x == y { Ok(1) } else { Err(format!("the Rust says \"{x}\", the C \"{y}\"")) },
        (Ok(m), Some(y)) => Err(format!("the Rust made {} faces, the C says \"{y}\"", m.faces())),
        (Err(x), None) => Err(format!("the Rust says \"{x}\", the C made {} faces", y.from.n.max(1) - 1)),
    }
}
pub fn ask(f: impl FnOnce(*mut Mem, *mut CMesh) -> Why, x: &Result<Mesh, String>) -> Result<usize, String> {
    let mut mem = Mem::new();
    let mut out: CMesh = unsafe { std::mem::zeroed() };
    let why = f(&mut *mem, &mut out);
    alike(x, why, &out)
}
pub fn shape(s: &Shape, files: &Files, threads: u32) -> Result<usize, String> {
    let x = relay_art::shapes::shape_mesh(s, files);
    let (k, by) = (told(s), makers(files, threads));
    ask(|mem, out| unsafe { shape_mesh(mem, &k, &by, out) }, &x)
}

/// The shapes one is made of, one step down.
pub fn below(s: &Shape) -> Vec<&Shape> {
    let Shape::Solid(s) = s else { return vec![] };
    match &**s {
        Solid::Mix { of, with, .. } => std::iter::once(of).chain(with).collect(),
        Solid::Spill { on, .. } => on.iter().collect(),
        Solid::Sculpt(s) => vec![&s.of],
        Solid::Moved { of, .. } | Solid::Bevel { of, .. } | Solid::Thicken { of, .. } | Solid::Smooth { of, .. } | Solid::Fewer { of, .. } | Solid::Dense { of, .. } | Solid::Warp { of, .. } | Solid::Burst { of, .. } | Solid::Rough { of, .. } => vec![of],
        Solid::Model(o) => { let mut all: Vec<&Shape> = vec![]; relay_art::model::each(o, &mut |s| all.push(s)); all }
        _ => vec![],
    }
}
pub fn has(s: &Shape, what: &dyn Fn(&Solid) -> bool) -> bool { matches!(s, Shape::Solid(x) if what(x)) || below(s).into_iter().any(|s| has(s, what)) }
pub fn kind(s: &Shape) -> String {
    let t = format!("{s:?}");
    let t = t.strip_prefix("Solid(").unwrap_or(&t);
    t.split([' ', '(', '{']).next().unwrap_or("").to_string()
}
/// A shape held against the C's; where they part, the lowest step that does, by name and as it is.
pub fn hold(s: &Shape, files: &Files, threads: u32) -> Result<usize, String> {
    let Err(e) = shape(s, files, threads) else { return Ok(shape(s, files, threads).unwrap()) };
    for b in below(s) { if let Err(e) = hold(b, files, threads) { return Err(e) } }
    let t = format!("{s:?}");
    Err(format!("{}: {e}\n    {}", kind(s), t.chars().take(900).collect::<String>()))
}

/// Any turn, size and move; a mirror now and then.
pub fn turned(g: &mut Rng) -> relay_mesh::math::Xf {
    use relay_mesh::math::Xf;
    let mut r = |a: f32, b: f32| (a + (b - a) * g.f()) as f64;
    let k = [r(0.5, 1.5), r(0.5, 1.5), r(-0.5, 1.5)];
    let (at, by) = ([r(-1., 1.), r(-1., 1.), r(-1., 1.)], [r(-180., 180.), r(-180., 180.), r(-180., 180.)]);
    Xf::at_rot(at, by).then_after(&Xf::scale(k))
}

/// Whether two shapes as the C knows them are built alike: which kinds, and how many share a sculpting.
fn built(a: &CShape, b: &CShape) -> bool {
    a.is == b.is && match a.is {
        6..=15 | 17 => unsafe { built(&*a.of, &*b.of) && (a.is != 17 || super::sculpted::share(a.with.other) == super::sculpted::share(b.with.other)) && (a.is != 6 || a.with.mix.with.get().len() == b.with.mix.with.get().len() && a.with.mix.with.get().iter().zip(b.with.mix.with.get()).all(|(a, b)| built(a, b))) },
        _ => true,
    }
}
#[repr(C)] struct Placing { xf: [[f64; 4]; 3], grain: u32, box_uv: bool, uvscale: f64, wear_all: f64, offset: bool }
extern "C" {
    fn sculpt_is_fine(s: *const CShape, by: *const Makers) -> bool;
    fn sculpt_said(s: *const CShape) -> bool;
    fn sculpt_shared(mem: *mut Mem, s: *const CShape, by: u32) -> CShape;
    fn sculpt_fine(mem: *mut Mem, s: *const CShape, by: *const Makers, out: *mut CShape, tris: *mut u32) -> bool;
    fn shape_files(mem: *mut Mem, s: *const CShape, more: Option<extern "C" fn(*mut c_void, *const CShape, *mut List<*const c_char>)>, of: *mut c_void, out: *mut List<*const c_char>);
    fn solid_placed(mem: *mut Mem, m: *mut CMesh, p: *const Placing, asset: *const c_char, index: u32, slot: u32, inner: u32);
}
/// What is asked of a shape before it is made.
pub fn asked(s: &Shape) -> Result<usize, String> {
    use relay_art::sculpt;
    let files = Default::default();
    let (k, by, mut mem) = (told(s), makers(&files, 1), Mem::new());
    let mem: *mut Mem = &mut *mem;
    unsafe {
        if (sculpt::is_fine(s), sculpt::said(s)) != (sculpt_is_fine(&k, &by), sculpt_said(&k)) { return Err("fine or said: they differ".into()) }
        let mut x = s.clone();
        sculpt::shared(&mut x, 77);
        if !built(&told(&x), &sculpt_shared(mem, &k, 77)) { return Err("shared: they differ".into()) }
        let (mut out, mut tris) = (k, 0);
        let y = sculpt_fine(mem, &k, &by, &mut out, &mut tris).then_some((out, tris));
        match (sculpt::fine(s), y) { (None, None) => {} (Some((x, n)), Some((y, k))) if n.unwrap_or(0) == k && built(&told(&x), &y) => {} _ => return Err("fine: they differ".into()) }
        if !has(s, &|s| matches!(s, Solid::Cloth(_) | Solid::Body(_) | Solid::Model(_))) {
            let (mut x, mut y) = (vec![], std::mem::zeroed::<List<*const c_char>>());
            relay_art::solid::files_of(s, &mut x);
            shape_files(mem, &k, None, std::ptr::null_mut(), &mut y);
            let y: Vec<String> = y.get().iter().map(|p| said(*p).unwrap()).collect();
            if x != y { return Err(format!("files: {x:?} and {y:?}")) }
        }
    }
    Ok(1)
}
/// A mesh where a part puts it.
pub fn placed(m: &Mesh, p: &relay_art::recipe::Part, asset: &str, index: u32) -> Result<usize, String> {
    let x = relay_art::shapes::placed(m.clone(), p, asset, index, 5, 8);
    let how = Placing { xf: [p.xf.0[0], p.xf.0[1], p.xf.0[2]], grain: p.grain as u32, box_uv: p.uv == relay_art::recipe::Uv::Box, uvscale: p.uvscale, wear_all: p.wear_all, offset: p.offset };
    ask(|mem, out| { put(mem, m, out); unsafe { solid_placed(mem, out, &how, text(asset), index, 5, 8) }; std::ptr::null() }, &Ok(x))
}

/// How long each takes to make a shape, the Rust and the C, in seconds: the best of `n` tries.
pub fn timed(s: &Shape, files: &Files, threads: u32, n: usize) -> [f64; 2] {
    let (k, by, mut best) = (told(s), makers(files, threads), [f64::MAX; 2]);
    for _ in 0..n {
        let t = std::time::Instant::now();
        let x = relay_art::shapes::shape_mesh(s, files);
        best[0] = best[0].min(t.elapsed().as_secs_f64());
        drop(x);
        let t = std::time::Instant::now();
        let mut mem = Mem::new();
        let mut out: CMesh = unsafe { std::mem::zeroed() };
        unsafe { shape_mesh(&mut *mem, &k, &by, &mut out) };
        best[1] = best[1].min(t.elapsed().as_secs_f64());
    }
    best
}

/// What the C alone answers, where it makes none.
pub fn refused(s: &Shape, files: &Files) -> Option<String> {
    let (k, by, mut mem) = (told(s), makers(files, 1), Mem::new());
    let mut out: CMesh = unsafe { std::mem::zeroed() };
    said(unsafe { shape_mesh(&mut *mem, &k, &by, &mut out) })
}
