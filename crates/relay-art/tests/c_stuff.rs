//! The special surfaces of the textures in C (`c/stuff`) beside the Rust they were written from: the same arguments to both, and every bit
//! of what comes back compared. Real input is what the repository's recipes make. `against.sh stuff speed --ignored --nocapture` measures.
#![allow(clippy::too_many_arguments, clippy::type_complexity)]

use rayon::prelude::*;
use relay_art::engine::Engine;
use relay_art::tex::field::{Batch, Field, Frame, Scene};
use relay_art::tex::{bake, courses, grain, leafage, paint, planks, scan, sewn, uv};
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{add, cross, mul, sub, unit, V3};
use relay_mesh::{Data, Domain, Mesh};
use std::any::Any;
use std::ffi::{c_char, c_void, CStr, CString};
use std::sync::OnceLock;
use std::time::Instant;

#[path = "c_stuff/said.rs"]
mod said;
#[path = "c_stuff/ready.rs"]
mod ready;

// ------------------------------------------------------------------ the C's own words

#[repr(C)]
struct L<T> { p: *mut T, n: usize, cap: usize }
impl<T> Clone for L<T> { fn clone(&self) -> L<T> { *self } }
impl<T> Copy for L<T> {}
impl<T> Default for L<T> { fn default() -> L<T> { L { p: std::ptr::null_mut(), n: 0, cap: 0 } } }
impl<T> L<T> { fn get(&self) -> &[T] { if self.n == 0 { &[] } else { unsafe { std::slice::from_raw_parts(self.p, self.n) } } } }
/// A list lent to the C, which only reads it (or writes within it, for one that is `mut` where it was made).
fn l<T>(v: &[T]) -> L<T> { L { p: v.as_ptr().cast_mut(), n: v.len(), cap: v.len() } }
fn lm<T>(v: &mut [T]) -> L<T> { L { p: v.as_mut_ptr(), n: v.len(), cap: v.len() } }

/// The memory of one call, let go with it.
#[repr(C, align(16))]
struct CMem([u64; 16]);
impl CMem { fn new() -> Box<CMem> { let mut m = Box::new(CMem([0; 16])); unsafe { mem_open(&mut *m) }; m } }
impl Drop for CMem { fn drop(&mut self) { unsafe { mem_close(self) } } }
#[repr(C)] struct Wrong([u8; 240]);
impl Wrong { fn new() -> Wrong { Wrong([0; 240]) } fn says(&self) -> String { CStr::from_bytes_until_nul(&self.0).map(|s| s.to_string_lossy().into_owned()).unwrap_or_default() } }

#[repr(C)] #[derive(Clone, Copy)] struct CFrame { at: V3, axes: [V3; 3], seed: u32, ends: [f32; 2] }
#[repr(C)] #[derive(Clone, Copy)] struct CData { kind: u32, list: L<u32> }
#[repr(C)] #[derive(Clone, Copy)] struct CLayer { name: *const c_char, by: u32, data: CData }
#[repr(C)] #[derive(Clone, Copy)] struct CMesh { at: L<V3>, from: L<u32>, corners: L<u32>, layers: L<CLayer> }
#[repr(C)] #[derive(Clone, Copy, Default)] struct CUvSaid { pieces: usize, coverage: f32, stretch: f32, worst: f32, density: f32, overlaps: usize }
#[repr(C)] #[derive(Clone, Copy)] struct CLayout { uv: L<[f32; 2]>, flat: L<[f32; 2]>, piece: L<u32>, said: CUvSaid }
#[repr(C)] #[derive(Clone, Copy)] struct CGrain { axes: [V3; 3], cut: bool }

#[repr(C)] #[derive(Clone, Copy)] struct CDrawn { size: [f32; 2], copies: [*const [u8; 4]; 10] }
#[repr(C, align(8))] struct CShelf([u8; 8192]);
#[repr(C)] #[derive(Clone, Copy, Debug, PartialEq, Default)] struct CFine { lean: [f32; 2], tone: f32, rough: f32, is: [u8; 2], over: f32, near: f32 }
#[repr(C)] struct CLaid { side: usize, px: L<[u8; 4]>, metres: f32, strength: f32, tiles: [*const CDrawn; 64] }
#[repr(C)] #[derive(Clone, Copy)] struct CWood { found: *const c_void, grain: Option<extern "C" fn(*const c_void, u32, P3, P3, *mut CGrain) -> bool> }
#[repr(C)] #[derive(Clone, Copy)] struct P3(V3);
#[repr(C)] #[derive(Clone, Copy)] struct P2([f32; 2]);
#[repr(C)] #[derive(Default)] struct CRuns { turn: L<[u8; 3]>, across: L<u8>, close: L<f32>, end: L<f32>, cuts: L<[[f32; 2]; 3]> }
#[repr(C)] #[derive(Clone, Copy, PartialEq, Debug)] struct CMark { tile: [u8; 2], much: u8 }
#[repr(C)] struct COf { tile: u8, much: f32 }

#[allow(improper_ctypes)]
extern "C" {
    fn mem_open(m: *mut CMem);
    fn mem_close(m: *mut CMem);
    fn grain_open(s: *mut CShelf);
    fn grain_ready(s: *mut CShelf, which: u64, threads: u32);
    fn grain_drawn(s: *mut CShelf, number: u32) -> *const CDrawn;
    fn grain_draw(m: *mut CMem, number: u32) -> CDrawn;
    fn grain_number(name: *const c_char) -> i32;
    fn grain_png(m: *mut CMem, d: *const CDrawn, out: *mut L<u8>, w: *mut Wrong) -> bool;
    fn grain_laid(m: *mut CMem, s: *mut CShelf, png: *const u8, n: usize, metres: f32, strength: f32, threads: u32, out: *mut CLaid) -> bool;
    fn grain_number_at(l: *const CLaid, uv: P2, coats: u64) -> u8;
    fn grain_at(l: *const CLaid, uv: P2, wide: f32, out: *mut CFine) -> bool;
    fn grain_share(f: *const CFine, of: u8) -> f32;
    fn grain_file(m: *mut CMem, png: *const u8, n: usize, metres: f32, strength: f32, out: *mut L<u8>, w: *mut Wrong) -> bool;
    fn grain_runs(m: *mut CMem, mesh: *const CMesh, layout: *const CLayout, frames: L<CFrame>, wood: CWood, density: f32, metres: L<f32>) -> CRuns;
    fn grain_mark(all: *const COf, n: usize) -> CMark;
    fn grain_compose(m: *mut CMem, marks: L<CMark>, faces: L<u32>, side: usize, runs: *const CRuns, piece: L<u32>, slot: L<u32>, large: L<f32>, margin: usize, tile: bool, threads: u32, out: *mut L<u8>, w: *mut Wrong) -> bool;
    fn grain_array(m: *mut CMem, s: *mut CShelf, threads: u32, out: *mut L<u8>);
    fn grain_list(m: *mut CMem, out: *mut L<u8>);
    fn scan_open(m: *mut CMem) -> *mut c_void;
    fn scan_number(word: *const c_char) -> i32;
    fn scan_metres(number: i32) -> f64;
    fn scan_rough(number: i32) -> f64;
    fn scan_plain(t: *const CTint, number: i32) -> P3d;
    fn scan_lay(s: *mut c_void, number: i32, scale: f64, tile: f32, px: f32, threads: u32, out: *mut CScanLaid) -> bool;
    fn scan_let_go(l: *mut CScanLaid);
    fn scan_read(l: *const CScanLaid, is: u32, p: L<V3>, n: L<V3>, out: L<f32>);
    fn scan_color(l: *const CScanLaid, t: *const CTint, p: L<V3>, n: L<V3>, out: L<V3>);
    fn scan_picture(m: *mut CMem, file: *const u8, n: usize) -> CPicture;
    fn planks_of(m: *mut CMem, mesh: *const CMesh, is: L<u8>) -> CPlanks;
    fn plank_get(p: *const CPlanks, face: u32) -> *const CPlank;
    fn plank_axes(w: *const CPlank, p: P3, out: *mut [V3; 3]);
    fn plank_along(w: *const CPlank, n: P3) -> i32;
    fn plank_end(w: *const CPlank, p: P3, n: P3) -> f32;
    fn plank_at(w: *const CPlank, p: P3, n: P3, wide: f64) -> CBoard;
    fn courses_of(m: *mut CMem, mesh: *const CMesh, count: usize) -> L<CCourse>;
    fn course_at(c: *const CCourse, p: P3, n: P3, length: f32, high: f32) -> P2;
    fn sewn_seams(m: *mut CMem, mesh: *const CMesh) -> *const c_void;
    fn sewn_place(s: *const c_void, face: u32, share: *const f32) -> CPlace;
    fn sewn_near(s: *const c_void, at: CPlace) -> [CNear; 3];
    fn sewn_run(ask: *const CSewnAsk, px: f32, at: *const CPlace, near: *const [CNear; 3], out: L<f32>);
    fn leaf_pictures(m: *mut CMem, of: u32, color: P3d, other: P3d, out: *mut L<u8>);
    fn leaf_on(tile: CTile, t: f64, s: f64) -> P2;
    fn leaf_fell_at(k: usize) -> CTile;
    fn leaf_word(of: u32) -> *const c_char;
    static leaf_shoots: [CTile; 4];
    static leaf_boughs: [CTile; 2];
    static leaf_tufts: [CTile; 4];
    static leaf_sprigs: [[CTile; 3]; 3];
    fn sewn_none(ask: *const CSewnAsk, out: L<f32>);
}
#[repr(C)] #[derive(Clone, Copy, PartialEq, Debug)] struct CTile([f32; 4]);
#[repr(C)] struct CPlanks { of: L<u32>, all: L<CPlank> }
#[repr(C)] struct CPlank { mid: V3, axes: [V3; 3], size: [f32; 3], cut: bool, flat: bool, bends: bool, grooves: [L<f32>; 2], at: L<V3>, far: L<f32>, round: V3, _pad: u32, seed: u32 }
#[repr(C)] #[derive(Clone, Copy)] struct CBoard { p: V3, seed: u32, off: f32 }
#[repr(C)] struct CCourse { round: bool, ways: [[f32; 2]; 2], from: [f32; 2], all: [f32; 2], at: [f32; 2], low: f32, step: f32, widest: f32, up: *const f32, wide: *const f32 }
#[repr(C)] #[derive(Clone, Copy)] struct CPlace { piece: u32, at: [f32; 2] }
#[repr(C)] #[derive(Clone, Copy)] struct CNear { off: f32, along: f32, deep: f32, lead: bool }
#[repr(C)] #[derive(Clone, Copy)] struct CWhat { is: u32, said: *const c_char }
#[repr(C)] #[derive(Clone, Copy)] struct CSewnAsk { what: CWhat, kind: u32, is: u32, by: f64, length: f64, gap: f64, wide: f64, size: f64 }
#[repr(C)] #[derive(Clone, Copy)] struct P3d([f64; 3]);
#[repr(C)] struct CTint { has: bool, grows: bool, to: [f64; 3], earth: [f64; 3] }
#[repr(C)] struct CScanLaid { scan: *const c_void, level: usize, turn: f32, large: f32, along: bool, shelf: *mut c_void, number: i32 }
#[repr(C)] struct CPicture { wide: usize, high: usize, channels: usize, px: L<u8> }

/// Of c/paint, made at the same time: the Rust's answers.
#[no_mangle]
unsafe extern "C" fn paint_ways(a: *mut [[f64; 3]; 3], out: *mut [V3; 3]) { *out = paint::ways(*a) }
#[no_mangle]
unsafe extern "C" fn paint_spread(m: *mut CMem, faces: L<u32>, side: usize, margin: usize, _threads: u32) -> L<u32> {
    let v = paint::spread(faces.get(), side, margin);
    let mut cap = 0;
    let p = mem_grow(m, std::ptr::null_mut(), &mut cap, v.len().max(1), 4).cast::<u32>();
    std::ptr::copy_nonoverlapping(v.as_ptr(), p, v.len());
    L { p, n: v.len(), cap }
}
extern "C" { fn mem_grow(m: *mut CMem, old: *mut c_void, cap: *mut usize, want: usize, size: usize) -> *mut c_void; }

// ------------------------------------------------------------------ comparing

fn differ(a: f32, b: f32) -> bool { a.to_bits() != b.to_bits() && !(a.is_nan() && b.is_nan()) }
fn same(what: &str, rust: &[f32], c: &[f32]) {
    assert_eq!(rust.len(), c.len(), "{what}: how many");
    if let Some(i) = rust.iter().zip(c).position(|(a, b)| differ(*a, *b)) {
        let off = rust.iter().zip(c).filter(|(a, b)| differ(**a, **b)).count();
        panic!("{what}: {off} of {} differ, the first at {i}: {:?} in Rust, {:?} in C", rust.len(), rust[i], c[i]);
    }
}
fn alike<T: PartialEq + std::fmt::Debug>(what: &str, rust: &[T], c: &[T]) {
    assert_eq!(rust.len(), c.len(), "{what}: how many");
    if let Some(i) = rust.iter().zip(c).position(|(a, b)| a != b) { panic!("{what}: {} of {} differ, the first at {i}: {:?} in Rust, {:?} in C", rust.iter().zip(c).filter(|(a, b)| a != b).count(), rust.len(), rust[i], c[i]) }
}

struct Dice(u64);
impl Dice {
    fn next(&mut self) -> u32 { self.0 = self.0.wrapping_mul(6364136223846793005).wrapping_add(1442695040888963407); let x = (self.0 >> 33) as u32; x ^ x >> 15 }
    fn below(&mut self, n: usize) -> usize { self.next() as usize % n }
    fn unit(&mut self) -> f32 { (self.next() >> 7) as f32 / (1 << 24) as f32 }
    fn between(&mut self, a: f32, b: f32) -> f32 { a + (b - a) * self.unit() }
    fn pick<T: Copy>(&mut self, of: &[T]) -> T { of[self.below(of.len())] }
}

/// Keeps what the C's words point at while they are used.
#[derive(Default)]
struct Kept(Vec<Box<dyn Any>>);
impl Kept {
    fn list<T: 'static>(&mut self, v: Vec<T>) -> L<T> { let o = l(&v); self.0.push(Box::new(v)); o }
    fn text(&mut self, s: &str) -> *const c_char { let c = CString::new(s).unwrap(); let p = c.as_ptr(); self.0.push(Box::new(c)); p }
}
fn mesh_c(m: &Mesh, k: &mut Kept) -> CMesh {
    fn raw<T: 'static + Clone>(k: &mut Kept, v: &[T]) -> L<u32> { let x = k.list(v.to_vec()); L { p: x.p.cast(), n: x.n, cap: x.cap } }
    let layers = m.layers.iter().map(|x| {
        let (kind, list) = match &x.data { Data::F32(v) => (0, raw(k, v)), Data::V2(v) => (1, raw(k, v)), Data::V3(v) => (2, raw(k, v)), Data::Rgba8(v) => (3, raw(k, v)), Data::U32(v) => (4, raw(k, v)) };
        CLayer { name: k.text(&x.name), by: match x.domain { Domain::Point => 0, Domain::Face => 1, Domain::Corner => 2 }, data: CData { kind, list } }
    }).collect();
    let mut from: Vec<u32> = vec![0];
    for f in 0..m.faces() { from.push(from[f] + m.face_verts(f).len() as u32) }
    CMesh { at: k.list(m.positions.to_vec()), from: k.list(from), corners: k.list(m.corner_verts.to_vec()), layers: k.list(layers) }
}
fn layout_c(x: &uv::Layout) -> CLayout { CLayout { uv: l(&x.uv), flat: l(&x.flat), piece: l(&x.piece), said: CUvSaid::default() } }
fn frames_c(f: &[Frame]) -> Vec<CFrame> { f.iter().map(|f| CFrame { at: f.at, axes: f.axes, seed: f.seed, ends: f.ends }).collect() }

// ------------------------------------------------------------------ what the recipes make

struct Real { name: String, mesh: Mesh, mats: Vec<String>, layout: uv::Layout, faces: Vec<u32>, metres: Vec<f32>, density: f32 }
const SIDE: usize = 512;
fn real() -> &'static [Real] {
    static REAL: OnceLock<Vec<Real>> = OnceLock::new();
    REAL.get_or_init(|| {
        let e = Engine::default();
        let mut all: Vec<(String, Mesh, Vec<String>)> = Vec::new();
        for file in ["home.star", "modelling.star", "wood.star", "sculpt.star"] {
            let text = std::fs::read_to_string(format!("recipes/{file}")).expect("a recipe");
            let mut r = (*e.recipe(file, &text).unwrap_or_else(|e| panic!("{file}: {e}"))).clone();
            for a in &mut r.assets { a.texture = None }
            r.figures.clear();
            for o in e.make(None, &r, &[]).unwrap_or_else(|e| panic!("{file}: {e}")) { all.push((format!("{file} {}", o.name), o.built.finished.mesh.clone(), o.built.finished.mats.clone())) }
        }
        all.retain(|x| x.1.faces() < 40_000 && x.1.faces() > 0);
        all.into_par_iter().map(|(name, mesh, mats)| {
            let on = vec![true; mesh.faces()];
            let layout = uv::unwrap(&mesh, &on, uv::Ask { size: SIDE as u32, margin: 2 }, &vec![1.; mesh.faces()]);
            let (faces, _) = bake::raster(&layout, SIDE, 2);
            // Metres a pixel on each face, as paint.rs has it.
            let metres: Vec<f32> = (0..mesh.faces()).map(|f| { let u = [0, 1, 2].map(|k| layout.uv[f * 3 + k]); let a = ((u[1][0] - u[0][0]) * (u[2][1] - u[0][1]) - (u[2][0] - u[0][0]) * (u[1][1] - u[0][1])).abs() / 2.; (mesh.face_area(f) / a.max(1e-12)).sqrt() / SIDE as f32 }).collect();
            let density = layout.said.density;
            Real { name, mesh, mats, layout, faces, metres, density }
        }).collect()
    })
}

// ------------------------------------------------------------------ fine tiles

fn shelf() -> *mut CShelf {
    static ONE: OnceLock<usize> = OnceLock::new();
    *ONE.get_or_init(|| { let s = Box::leak(Box::new(CShelf([0; 8192]))); unsafe { grain_open(s) }; std::ptr::from_mut(s) as usize }) as *mut CShelf
}

#[test]
fn every_fine_tile_is_the_same() {
    grain::ready(&(1..=53).collect::<Vec<u8>>());
    unsafe { grain_ready(shelf(), u64::MAX, 8) };
    let mut off = Vec::new();
    for n in 1..=53u8 {
        let (rust, c) = (grain::drawn(n).unwrap(), unsafe { &*grain_drawn(shelf(), n as u32) });
        assert_eq!(rust.size, c.size);
        for (k, a) in rust.copies().iter().enumerate() {
            let b = unsafe { std::slice::from_raw_parts(c.copies[k], a.len()) };
            let bad = a.iter().zip(b).filter(|(a, b)| a != b).count();
            if bad > 0 { off.push(format!("{} copy {k}: {bad} of {}", grain::TILES[n as usize - 1].name, a.len())); break }
        }
        let (mut m, mut out, mut w) = (CMem::new(), L::default(), Wrong::new());
        assert!(unsafe { grain_png(&mut *m, c, &mut out, &mut w) }, "{}", w.says());
        if n % 9 == 0 { assert!(out.get() == grain::tile_png(n).unwrap(), "the file of {n}") }
        let name = CString::new(grain::TILES[n as usize - 1].name).unwrap();
        assert_eq!(unsafe { grain_number(name.as_ptr()) }, n as i32);
    }
    assert!(off.is_empty(), "{off:#?}");
    assert!(unsafe { grain_drawn(shelf(), 54).is_null() && grain_drawn(shelf(), 0).is_null() && grain_number(c"nothing".as_ptr()) == -1 && grain_number(c"none".as_ptr()) == 0 });
    let (mut m, mut out) = (CMem::new(), L::default());
    unsafe { grain_array(&mut *m, shelf(), 2, &mut out) };
    assert!(out.get() == grain::array());
    let mut list = L::default();
    unsafe { grain_list(&mut *m, &mut list) };
    use serde_json::json;
    let rust = json!({"library": grain::LIBRARY, "side": grain::SIDE, "lost": grain::LOST, "file": "T_ArtGrain.dds", "none": "T_ArtGrain_None.png",
        "tiles": grain::TILES.iter().enumerate().map(|(i, t)| json!({"number": i + 1, "name": t.name, "metres": t.size.map(|x| (x as f64).round() / 1000.)})).collect::<Vec<_>>()});
    assert_eq!(String::from_utf8_lossy(list.get()), serde_json::to_string_pretty(&rust).unwrap());
}

extern "C" fn wood_of(found: *const c_void, face: u32, at: P3, n: P3, out: *mut CGrain) -> bool {
    let p = unsafe { &*found.cast::<planks::Planks>() };
    let Some(p) = p.get(face) else { return false };
    let mut axes = p.axes_at(at.0);
    if p.along(n.0) == p.axes[1] { axes = [axes[1], axes[2], axes[0]] }
    unsafe { *out = CGrain { axes, cut: p.cut } };
    true
}

/// How the grain lies on what the recipes make, and the small pictures of coats strewn over it; then what is seen of those.
#[test]
fn the_grain_of_a_set_is_the_same() {
    let d = &mut Dice(3);
    let (mut faces, mut cuts, mut pictures, mut asked) = (0, 0, 0, 0);
    for (i, r) in real().iter().enumerate() {
        let wood = planks::Planks::new(&r.mesh, |f| i % 3 > 0 && (i % 3 == 1 || f % 5 > 0));
        let frames = paint::frames(&r.mesh);
        let rust = grain::runs(&r.mesh, &r.layout, &frames, &wood, r.density, &r.metres);
        let (mut k, mut m) = (Kept::default(), CMem::new());
        let (mesh, layout, fr) = (mesh_c(&r.mesh, &mut k), layout_c(&r.layout), frames_c(&frames));
        let c = unsafe { grain_runs(&mut *m, &mesh, &layout, l(&fr), CWood { found: std::ptr::from_ref(&wood).cast(), grain: if i % 3 == 0 { None } else { Some(wood_of) } }, r.density, l(&r.metres)) };
        alike(&format!("{}: turns", r.name), &rust.turn, c.turn.get());
        alike(&format!("{}: across", r.name), &rust.across, &c.across.get().iter().map(|x| *x > 0).collect::<Vec<_>>());
        same(&format!("{}: close", r.name), &rust.close, c.close.get());
        same(&format!("{}: ends", r.name), &rust.end, c.end.get());
        alike(&format!("{}: cuts", r.name), &rust.cuts, c.cuts.get());
        (faces, cuts) = (faces + r.mesh.faces(), cuts + rust.cuts.len());
        for tile in [false, true] {
            // Coats in patches: four tiles or so, one of which is under all.
            let few: Vec<u8> = (0..4).map(|_| d.pick(&[1, 2, 5, 7, 14, 19, 27, 35, 53, 0])).collect();
            let marks: Vec<CMark> = (0..SIDE / 2 * SIDE / 2).map(|at| {
                let (x, y) = (at % (SIDE / 2) / 9, at / (SIDE / 2) / 7);
                let h = relay_art::tex::noise::hash(x as i32, y as i32, i as i32, 5);
                CMark { tile: [few[(h % 4) as usize], if h & 64 == 0 { few[0] } else { few[(h >> 8) as usize % 4] }], much: d.pick(&[255, 255, 0, 128, (h >> 20) as u8]) }
            }).collect();
            let rmarks: Vec<grain::Mark> = marks.iter().map(|m| grain::Mark { tile: m.tile, much: m.much }).collect();
            let slot = r.mesh.u32s("mat").map(|s| s.to_vec()).unwrap_or(vec![0; r.mesh.faces()]);
            let large = [1., 0.5, 2.2, 0.25];
            let of = |f: u32| { let k = slot[f as usize] as usize; (k, large.get(k).copied().unwrap_or(1.)) };
            let a = grain::compose(&rmarks, &r.faces, SIDE, &rust, &r.layout.piece, of, 8, tile);
            let (mut out, mut w) = (L::default(), Wrong::new());
            let threads = 1 + 7 * (i as u32 % 2);
            assert!(unsafe { grain_compose(&mut *m, l(&marks), l(&r.faces), SIDE, &c, l(&r.layout.piece), l(&slot), l(&large), 8, tile, threads, &mut out, &mut w) }, "{}", w.says());
            let (pa, pb) = (grain::pixels(&a).unwrap().1, grain::pixels(out.get()).expect("a picture").1);
            alike(&format!("{}: picture, tile {tile}", r.name), &pa, &pb);
            assert!(a == out.get(), "{}: the file", r.name);
            pictures += 1;
            let (metres, strength) = (SIDE as f32 / r.density, d.pick(&[1., 0.4]));
            let (ra, mut ca) = (grain::Laid::new(&a, metres, strength).unwrap(), unsafe { std::mem::zeroed::<CLaid>() });
            assert!(unsafe { grain_laid(&mut *m, shelf(), a.as_ptr(), a.len(), metres, strength, 2, &mut ca) });
            for _ in 0..4000 {
                let uv = [d.between(-1.2, 2.1), d.pick(&[0., 1., 0.99999994, 0.5, d.0 as f32 * 1e-19])];
                let wide = d.pick(&[1e-6, 1e-4, 3e-4, 0.002, 0.0045, 0.007]);
                let coats = if d.below(2) == 0 { 0 } else { (d.next() as u64) << 20 | d.next() as u64 };
                assert_eq!(ra.number_at(uv, coats), unsafe { grain_number_at(&ca, P2(uv), coats) }, "{uv:?}");
                let (x, mut y) = (ra.at(uv, wide), CFine::default());
                let is = unsafe { grain_at(&ca, P2(uv), wide, &mut y) };
                assert_eq!(x.is_some(), is);
                if let Some(x) = x {
                    same(&format!("fine at {uv:?} {wide}"), &[x.lean[0], x.lean[1], x.tone, x.rough, x.over, x.near], &[y.lean[0], y.lean[1], y.tone, y.rough, y.over, y.near]);
                    let t = d.pick(&[x.is[0], x.is[1], 9]);
                    same("share", &[x.share(t)], &[unsafe { grain_share(&y, t) }]);
                    asked += 1;
                }
            }
            let mut out = L::default();
            assert!(unsafe { grain_file(&mut *m, a.as_ptr(), a.len(), metres, strength, &mut out, &mut w) });
            assert!(out.get() == grain::file(&a, metres, strength), "the file with its words");
        }
        for _ in 0..200 {
            let all: Vec<(u8, f32)> = (0..d.below(6)).map(|_| (d.below(54) as u8, d.pick(&[0., 0.5, 1., 0.3]) * d.unit())).collect();
            let a = grain::Mark::of(all.iter().copied());
            let c = unsafe { grain_mark(all.iter().map(|x| COf { tile: x.0, much: x.1 }).collect::<Vec<_>>().as_ptr(), all.len()) };
            assert_eq!((a.tile, a.much), (c.tile, c.much));
        }
    }
    println!("{} models of {faces} faces, {cuts} cuts, {pictures} pictures, {asked} places seen", real().len());
    assert!(cuts > 100 && asked > 10_000);
}

// ------------------------------------------------------------------ scans

fn scans() -> *mut c_void {
    static ONE: OnceLock<usize> = OnceLock::new();
    *ONE.get_or_init(|| unsafe { scan_open(Box::leak(CMem::new())) } as usize) as *mut c_void
}
fn tint_c(t: &scan::Tint) -> CTint { CTint { has: t.to.is_some(), grows: t.earth.is_some(), to: t.to.unwrap_or_default(), earth: t.earth.unwrap_or_default() } }

#[test]
fn every_picture_is_read_the_same() {
    let mut all: Vec<(String, Vec<u8>)> = scan::all().iter().flat_map(|p| p.files.iter().enumerate().map(|(i, f)| (format!("{} {i}", p.word), f.to_vec()))).collect();
    for name in ["leaves", "shoots"] {
        let b = std::fs::read(format!("assets/ground/{name}.bin")).unwrap();
        let mut at = 0;
        while let Some(k) = b[at..].windows(4).position(|w| w == b"RIFF") {
            let (from, n) = (at + k, u32::from_le_bytes(b[at + k + 4..at + k + 8].try_into().unwrap()) as usize + 8);
            all.push((format!("{name} at {from}"), b[from..from + n].to_vec()));
            at = from + n;
        }
    }
    assert!(all.len() > 33);
    all.par_iter().for_each(|(name, f)| {
        let (w, h, rust) = scan::read(f);
        let mut m = CMem::new();
        let c = unsafe { scan_picture(&mut *m, f.as_ptr(), f.len()) };
        assert_eq!((w, h, rust.len() / w / h), (c.wide, c.high, c.channels), "{name}");
        alike(name, &rust, c.px.get());
    });
}

#[test]
fn every_scan_is_the_same() {
    let d = &mut Dice(9);
    for (i, p) in scan::all().iter().enumerate() {
        let word = CString::new(p.word).unwrap();
        unsafe { assert!(scan_number(word.as_ptr()) == i as i32 && scan_metres(i as i32) == scan::metres(p.word).unwrap() && scan_rough(i as i32) == scan::rough(p.word)) }
        for round in 0..60 {
            let tile = if round % 3 == 0 { Some(d.pick(&[1.3f32, 4., 0.5])) } else { None };
            let (scale, px) = (d.pick(&[1., 0.6, 2.5]), d.pick(&[1e-9, 0.0002, 0.001, 0.004, 0.02, 0.3, 40.]));
            let rust = scan::Laid::new(p.word, scale, tile, px).unwrap();
            let mut c = CScanLaid { scan: std::ptr::null(), level: 0, turn: 0., large: 0., along: false, shelf: std::ptr::null_mut(), number: 0 };
            assert!(unsafe { scan_lay(scans(), i as i32, scale, tile.unwrap_or(0.), px, 4, &mut c) });
            assert_eq!((rust.level, rust.turn, rust.large, rust.along), (c.level, c.turn, c.large, c.along), "{} {scale} {tile:?} {px}", p.word);
            let at: Vec<V3> = (0..500).map(|_| [d.between(-7., 7.), d.pick(&[0., d.0 as f32 * 1e-18, 1.]), d.between(-90., 90.)]).collect();
            let n: Vec<V3> = (0..500).map(|_| if d.below(4) == 0 { [0., 0., 1.] } else { unit([d.between(-1., 1.), d.between(-1., 1.), d.between(-1., 1.)]) }).collect();
            for (k, is) in [scan::Is::Height, scan::Is::Rough].into_iter().enumerate() {
                let (r, mut o) = (at.iter().zip(&n).map(|(p, n)| rust.read(is, *p, *n)).collect::<Vec<f32>>(), vec![0f32; 500]);
                unsafe { scan_read(&c, k as u32, l(&at), l(&n), lm(&mut o)) };
                same(&format!("{} {is:?} level {}", p.word, c.level), &r, &o);
            }
            let some = |d: &mut Dice| [d.unit() as f64, d.unit() as f64 * 0.5, d.unit() as f64 * 0.2];
            let t = scan::Tint { to: if round % 4 == 0 { None } else { Some(some(d)) }, earth: if round % 4 < 2 { None } else { Some(some(d)) } };
            let (r, mut o) = (at.iter().zip(&n).map(|(p, n)| rust.color(&t, *p, *n)).collect::<Vec<V3>>(), vec![[0f32; 3]; 500]);
            unsafe { scan_color(&c, &tint_c(&t), l(&at), l(&n), lm(&mut o)) };
            same(&format!("{} {t:?}", p.word), r.as_flattened(), o.as_flattened());
            assert_eq!(t.plain(p.word), unsafe { scan_plain(&tint_c(&t), i as i32) }.0);
            unsafe { scan_let_go(&mut c) };
        }
    }
    assert!(unsafe { scan_number(c"nothing".as_ptr()) == -1 && scan_rough(-1) == scan::rough("nothing") && scan_plain(&tint_c(&scan::Tint::default()), -1).0 == scan::Tint::default().plain("nothing") });
}

// ------------------------------------------------------------------ boards, courses, seams

fn planks_same(name: &str, m: &Mesh, is: &[bool], d: &mut Dice) -> [usize; 4] {
    let (mut k, mut mem) = (Kept::default(), CMem::new());
    let (mesh, yes) = (mesh_c(m, &mut k), is.iter().map(|x| u8::from(*x)).collect::<Vec<_>>());
    let rust = planks::Planks::new(m, |f| is[f]);
    let c = unsafe { planks_of(&mut *mem, &mesh, l(&yes)) };
    alike(name, &rust.of, c.of.get());
    assert_eq!(rust.all.len(), c.all.n);
    let mut seen = [0; 4];
    for (i, (a, b)) in rust.all.iter().zip(c.all.get()).enumerate() {
        let what = format!("{name} plank {i}");
        same(&what, a.axes.as_flattened(), b.axes.as_flattened());
        same(&what, &[a.mid, a.size].concat(), &[b.mid, b.size].concat());
        assert_eq!((a.cut, a.flat, a.seed, a.bend.is_some()), (b.cut, b.flat, b.seed, b.bends), "{what}");
        (0..2).for_each(|k| same(&what, &a.grooves[k], b.grooves[k].get()));
        if let Some(x) = &a.bend { same(&what, x.at.as_flattened(), b.at.get().as_flattened()); same(&what, &x.far, b.far.get()); same(&what, &x.round, &b.round); seen[1] += 1 }
        seen[0] += 1;
        seen[2] += usize::from(!a.grooves[0].is_empty() || !a.grooves[1].is_empty());
        for _ in 0..30 {
            let p = std::array::from_fn(|k| a.mid[k] + d.between(-0.7, 0.7) * a.size[0]);
            let n = if d.below(3) == 0 { a.axes[d.below(3)] } else { unit([d.between(-1., 1.), d.between(-1., 1.), d.between(-1., 1.)]) };
            let w = d.pick(&[planks::WIDE, planks::WHOLE, 0.05, 0.02, 0.4]);
            let (x, y) = (a.at(p, n, w), unsafe { plank_at(b, P3(p), P3(n), w) });
            same(&what, &[x.p[0], x.p[1], x.p[2], x.off], &[y.p[0], y.p[1], y.p[2], y.off]);
            assert_eq!(x.seed, y.seed);
            seen[3] += usize::from(x.off < 1.);
            same(&what, &[a.end(p, n)], &[unsafe { plank_end(b, P3(p), P3(n)) }]);
            let mut ways = [[0.; 3]; 3];
            unsafe { plank_axes(b, P3(p), &mut ways) };
            same(&what, a.axes_at(p).as_flattened(), ways.as_flattened());
            assert_eq!(a.along(n), b.axes[unsafe { plank_along(b, P3(n)) } as usize]);
        }
    }
    unsafe { assert!(plank_get(&c, u32::MAX).is_null() && (0..m.faces() as u32).all(|f| plank_get(&c, f).is_null() == rust.get(f).is_none())) }
    seen
}

/// A bar of `k` sides that turns through `turn`, thick or thin, with a wobble.
fn bar(d: &mut Dice) -> Mesh {
    let (n, k, turn, r, thick) = (6 + d.below(30), 3 + d.below(12), d.between(0.1, 5.), d.between(0.05, 1.), d.between(0.005, 0.2));
    let flat = d.pick(&[1., 1., 0.3]);
    let (a, b) = (d.between(0., 3.), d.between(0., 3.));
    let mut p: Vec<V3> = Vec::new();
    for i in 0..=n { let (s, c) = (i as f32 / n as f32 * turn).sin_cos(); for j in 0..k { let (u, v) = (j as f32 / k as f32 * std::f32::consts::TAU).sin_cos(); let r = r + thick * v * flat; let q = [r * s, thick * u, r * c]; p.push([q[0] * a.cos() - q[1] * a.sin(), q[0] * a.sin() + q[1] * a.cos(), q[2] + q[0] * b]) } }
    let f: Vec<[u32; 3]> = (0..n).flat_map(|i| (0..k).flat_map(move |j| { let (a, b) = (i * k + j, i * k + (j + 1) % k); [[a, b, b + k], [a, b + k, a + k]].map(|t| t.map(|x| x as u32)) })).collect();
    Mesh::from_triangles(p, &f)
}
/// A chest with grooves cut round it.
fn grooved(d: &mut Dice) -> Mesh {
    let (cuts, w, long) = (1 + d.below(6), d.between(0.1, 0.7), d.between(0.3, 2.));
    let deep = d.between(0.001, 0.02);
    let mut rows: Vec<(f32, f32)> = vec![(0., 0.)];
    for i in 1..=cuts { let y = i as f32 / (cuts + 1) as f32; rows.extend([(y - 0.004, 0.), (y, deep), (y + 0.004, 0.)]) }
    rows.push((1., 0.));
    let mut p: Vec<V3> = Vec::new();
    for (y, i) in &rows { for (x, z) in [(-1., -1.), (1., -1.), (1., 1.), (-1., 1.)] { p.push([x * (long / 2. - i), y * w, z * (w * 0.4 - i)]) } }
    let mut f: Vec<[u32; 3]> = vec![[0, 1, 2], [0, 2, 3]];
    for r in 0..rows.len() as u32 - 1 { for k in 0..4 { let (a, b) = (r * 4 + k, r * 4 + (k + 1) % 4); f.extend([[a, b + 4, b], [a, a + 4, b + 4]]) } }
    let e = (rows.len() as u32 - 1) * 4;
    f.extend([[e, e + 2, e + 1], [e, e + 3, e + 2]]);
    Mesh::from_triangles(p, &f)
}

#[test]
fn every_board_is_the_same() {
    let d = &mut Dice(21);
    let mut sum = [0; 4];
    let mut tell = |s: [usize; 4]| (0..4).for_each(|k| sum[k] += s[k]);
    for r in real() {
        tell(planks_same(&r.name, &r.mesh, &vec![true; r.mesh.faces()], d));
        let some: Vec<bool> = (0..r.mesh.faces()).map(|f| f / 40 % 3 > 0).collect();
        tell(planks_same(&r.name, &r.mesh, &some, d));
    }
    tell(planks_same("none", &real()[0].mesh, &vec![false; real()[0].mesh.faces()], d));
    for i in 0..150 { let m = bar(d); tell(planks_same(&format!("bar {i}"), &m, &vec![true; m.faces()], d)) }
    for i in 0..60 { let m = grooved(d); tell(planks_same(&format!("chest {i}"), &m, &vec![true; m.faces()], d)) }
    println!("{} pieces of wood, {} bent, {} grooved, {} places near a joint", sum[0], sum[1], sum[2], sum[3]);
    assert!(sum.iter().all(|x| *x > 30));
}

#[test]
fn every_course_is_the_same() {
    let d = &mut Dice(5);
    let (mut boxes, mut rounds) = (0, 0);
    let mut made: Vec<Mesh> = (0..40).map(|_| bar(d)).collect();
    made.extend((0..20).map(|_| {
        // A tower, a dome, a well: round about an upright axis.
        let (n, k, r) = (1 + d.below(9), 8 + d.below(30), d.between(0.3, 4.));
        let bulge = d.between(-0.8, 0.8);
        let mut p: Vec<V3> = Vec::new();
        for i in 0..=n { let t = i as f32 / n as f32; for j in 0..k { let (u, v) = (j as f32 / k as f32 * std::f32::consts::TAU).sin_cos(); let r = r * (1. + bulge * t * t); p.push([r * v + 3., r * u, t * 2.]) } }
        let f: Vec<[u32; 3]> = (0..n).flat_map(|i| (0..k).flat_map(move |j| { let (a, b) = (i * k + j, i * k + (j + 1) % k); [[a, b, b + k], [a, b + k, a + k]].map(|t| t.map(|x| x as u32)) })).collect();
        Mesh::from_triangles(p, &f)
    }));
    for m in real().iter().map(|r| &r.mesh).chain(&made) {
        for count in [paint::frames(m).len(), 1, 0, 3] {
            let (mut k, mut mem) = (Kept::default(), CMem::new());
            let mesh = mesh_c(m, &mut k);
            let rust = courses::of(m, count);
            let c = unsafe { courses_of(&mut *mem, &mesh, count) };
            assert_eq!(rust.len(), c.n);
            for (a, b) in rust.iter().zip(c.get()) {
                match a {
                    courses::Courses::Box { ways, from, long } => { assert!(!b.round); same("box", &[ways[0], ways[1], *from, *long].concat(), &[b.ways[0], b.ways[1], b.from, b.all].concat()); boxes += 1 }
                    courses::Courses::Round { at, low, step, up, wide } => {
                        assert!(b.round);
                        same("round", &[at[0], at[1], *low, *step], &[b.at[0], b.at[1], b.low, b.step]);
                        unsafe { same("up", up, std::slice::from_raw_parts(b.up, 256)); same("wide", wide, std::slice::from_raw_parts(b.wide, 256)) }
                        rounds += 1;
                    }
                }
                for _ in 0..60 {
                    let (p, n) = ([d.between(-3., 3.), d.between(-3., 3.), d.between(-1., 3.)], if d.below(4) == 0 { [0., 0., 1.] } else { unit([d.between(-1., 1.), d.between(-1., 1.), d.between(-1., 1.)]) });
                    let (long, high) = (d.pick(&[0.22, 0.5, 3.]), d.pick(&[0.075, 0.2]));
                    same("where", &a.at(p, n, long, high), &unsafe { course_at(b, P3(p), P3(n), long, high) }.0);
                }
            }
        }
    }
    println!("{boxes} boxes, {rounds} round");
    assert!(boxes > 100 && rounds > 20);
}

/// The clothes of a figure, laid out.
fn clothes() -> &'static [(String, Mesh)] {
    static ONE: OnceLock<Vec<(String, Mesh)>> = OnceLock::new();
    ONE.get_or_init(|| {
        let e = Engine::default();
        let text = "f = Figure('SK_Man')\nf.human(masc=.1, height=1.75, tris=9000)\ns = cloth.wear('tshirt', on=f)\nf.add(s, 'Red')\nf.add(s.frill('cuff', h=.04), 'White')\nf.add(cloth.skirt(.45, on=f, folds='knife'), 'Blue')\nf.done()";
        let r = e.recipe("t.star", text).unwrap_or_else(|e| panic!("{e}"));
        let mut out: Vec<(String, Mesh)> = e.figures(None, &r, &[]).unwrap_or_else(|e| panic!("{e}")).into_iter().map(|o| ("the dressed one".into(), o.figure.mesh.clone())).collect();
        // Every part of it alone too, which has edges where the whole has seams.
        let whole = out[0].1.clone();
        let sides = whole.f32s(sewn::SEWN).expect("sewn").to_vec();
        let mut other = whole.clone();
        other.set_layer(sewn::SEWN, Domain::Face, Data::F32(std::sync::Arc::new(sides.iter().enumerate().map(|(f, x)| if *x == 0. { 0. } else { [1.008, 2.0025, 3., 0.][f / 700 % 4] }).collect())));
        out.push(("patched".into(), other));
        out
    })
}

#[test]
fn every_seam_is_the_same() {
    let d = &mut Dice(31);
    let mut said = [0; 3];
    for (name, m) in clothes() {
        let (mut k, mut mem) = (Kept::default(), CMem::new());
        let mesh = mesh_c(m, &mut k);
        let rust = sewn::Seams::new(m).expect("seams");
        let c = unsafe { sewn_seams(&mut *mem, &mesh) };
        assert!(!c.is_null());
        let on: Vec<u32> = (0..m.faces() as u32).filter(|f| rust.piece[*f as usize] != u32::MAX).collect();
        let (mut at, mut near, mut places, mut nears) = (Vec::new(), Vec::new(), Vec::new(), Vec::new());
        for i in 0..200_000 {
            let f = if i % 9 == 0 { d.below(m.faces()) as u32 } else { d.pick(&on) };
            let (a, b) = (d.unit(), d.unit() * d.unit());
            let share = [a, (1. - a) * b, 1. - a - (1. - a) * b];
            let (x, y) = (rust.place(f as usize, share), unsafe { sewn_place(c, f, share.as_ptr()) });
            assert_eq!(x.0, y.piece);
            same("place", &x.1, &y.at);
            let (n, o) = (rust.near(x.0, x.1), unsafe { sewn_near(c, y) });
            for k in 0..3 { same(&format!("{name} near {k}"), &[n[k].0, n[k].1, n[k].2], &[o[k].off, o[k].along, o[k].deep]); assert_eq!(n[k].3, o[k].lead); said[k] += usize::from(n[k].0 < 1.) }
            at.push(x); near.push(n); places.push(y); nears.push(o);
        }
        for (k, kind) in [sewn::Kind::Hem, sewn::Kind::Seam, sewn::Kind::Edge].into_iter().enumerate() { for _ in 0..12 {
            use sewn::Is;
            let (by, long, gap, wide, size) = (d.pick(&[0., 0.0035, -0.006]), d.pick(&[0.0026, 9., 0.004]), d.pick(&[0., 0.0009]), d.pick(&[0.0006, 0.0036]), d.pick(&[0.011, 0.02, 0.0004]));
            for (i, is) in [Is::Cloth, Is::Off, Is::In, Is::Thread { by: by as f64, long, gap, wide }, Is::Pucker { size, by: size * 1.5 }].into_iter().enumerate() {
                let ask = CSewnAsk { what: CWhat { is: 0, said: std::ptr::null() }, kind: k as u32, is: i as u32, by: if i == 4 { size * 1.5 } else { by as f64 }, length: long, gap, wide, size };
                let mut b = Batch::default();
                b.px = d.pick(&[0.0001, 0.0007, 0.003, 0.01]);
                b.sewn = at.clone();
                let (mut r, mut o) = (vec![0f32; at.len()], vec![0f32; at.len()]);
                sewn::run(kind, is, &b, &near, &mut r);
                unsafe { sewn_run(&ask, b.px, places.as_ptr(), nears.as_ptr(), lm(&mut o)) };
                same(&format!("{name} {kind:?} {is:?}"), &r, &o);
                sewn::none(is, &mut r);
                unsafe { sewn_none(&ask, lm(&mut o)) };
                same("none", &r, &o);
            }
        } }
    }
    println!("near a hem {}, a seam {}, an edge {}", said[0], said[1], said[2]);
    assert!(said.iter().all(|x| *x > 500));
    let (mut k, mut mem) = (Kept::default(), CMem::new());
    assert!(unsafe { sewn_seams(&mut *mem, &mesh_c(&real()[0].mesh, &mut k)) }.is_null() == sewn::Seams::new(&real()[0].mesh).is_none());
}

// ------------------------------------------------------------------ leaves

#[test]
fn every_leaf_is_the_same() {
    use leafage::Leafage::*;
    let d = &mut Dice(77);
    unsafe {
        assert!(leaf_shoots.map(|t| t.0) == leafage::SHOOTS && leaf_boughs.map(|t| t.0) == leafage::BOUGHS && leaf_tufts.map(|t| t.0) == leafage::TUFTS && leaf_sprigs.map(|r| r.map(|t| t.0)) == leafage::SPRIGS);
        for k in 0..9 { assert_eq!(leaf_fell_at(k).0, leafage::fell_at(k)) }
        for _ in 0..500 { let (k, t, s) = (d.below(8), d.between(-0.2, 1.2) as f64, d.between(-1.2, 1.2) as f64); assert_eq!(leaf_on(leaf_fell_at(k), t, s).0, leafage::on(leafage::fell_at(k), t, s)) }
    }
    // The colours the world's trees have, and made up ones.
    let mut colours = vec![([0.062, 0.112, 0.032], [0.120, 0.158, 0.038]), ([0.150, 0.218, 0.028], [0.240, 0.265, 0.038])];
    for _ in 0..2 { colours.push((std::array::from_fn(|_| d.unit() as f64), std::array::from_fn(|_| d.unit() as f64 * 1.2 - 0.1))) }
    for (i, of) in [Spruce, Pine, Broad, Ivy, Fern, Fallen].into_iter().enumerate() {
        assert_eq!(unsafe { CStr::from_ptr(leaf_word(i as u32)) }.to_str().unwrap(), of.word());
        for (a, b) in &colours {
            let rust = of.pictures(*a, *b);
            let (mut m, mut out) = (CMem::new(), [L::default(); 2]);
            unsafe { leaf_pictures(&mut *m, i as u32, P3d(*a), P3d(*b), out.as_mut_ptr()) };
            for k in 0..2 { let (x, y) = (pixels_of(&rust[k]), pixels_of(out[k].get())); alike(&format!("{of:?} {k}"), &x, &y); assert!(rust[k] == out[k].get(), "{of:?}: the file") }
        }
    }
}
fn pixels_of(png: &[u8]) -> Vec<u8> { let mut r = png::Decoder::new(std::io::Cursor::new(png)).read_info().unwrap(); let mut b = vec![0; r.output_buffer_size().unwrap()]; r.next_frame(&mut b).unwrap(); b }
