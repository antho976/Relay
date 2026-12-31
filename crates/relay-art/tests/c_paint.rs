//! The machinery of the textures in C (`c/paint`) beside the Rust it was written from: the same arguments to both, and every bit of what
//! comes back compared. `c/against.sh paint --ignored --nocapture` also measures how fast each is.
#![allow(clippy::too_many_arguments, dead_code)]

#[path = "c_mesh/both.rs"]
mod both;
#[path = "c_paint/field.rs"]
mod field;
#[path = "c_paint/host.rs"]
mod host;

use both::c::{CMesh, List, Mem};
use both::{give, Rng};
use rayon::prelude::*;
use relay_art::engine::Engine;
use relay_art::tex::field::Field;
use relay_art::tex::{bake, pack, paint, uv, Layer, Texture};
use relay_art::finish::Finished;
use std::ffi::c_char;
use relay_mesh::math::V3;
use relay_mesh::{Data, Domain, Mesh};
use std::sync::{Arc, OnceLock};
use std::time::Instant;

type V2 = [f32; 2];

#[repr(C)] #[derive(Clone, Copy)] struct UvAsk { size: u32, margin: u32 }
#[repr(C)] #[derive(Clone, Copy, Debug)] struct UvSaid { pieces: usize, coverage: f32, stretch: f32, worst: f32, density: f32, overlaps: usize }
#[repr(C)] #[derive(Clone, Copy)] struct CLayout { uv: List<V2>, flat: List<V2>, piece: List<u32>, said: UvSaid }
#[repr(C)] #[derive(Clone, Copy)] struct CShape { tris: List<V2>, middle: V2, turn: V2, size: V2, area: f32 }
#[repr(C)] #[derive(Clone, Copy)] struct CPacked { puts: List<[V2; 3]>, scale: f32, fill: f32 }
#[repr(C)] struct CSlot { is: bool, coats: List<*const field::CLayer> }
#[repr(C)] struct CPaintAsk {
    model: *const CModel, high: *const u8, faces: List<u32>, hits: List<CUnder>, side: usize, margin: usize, names: List<*const c_char>, layers: List<CSlot>, over: List<*const field::CLayer>,
    shaded: bool, shade: field::CField, tiled: bool, tile: f32, worked: List<field::CKept>, deep: bool, grained: bool, grain: f32, last: *const u8, stop: *const u8,
}
#[repr(C)] #[derive(Clone, Copy)] struct CPic { is: u32, png: List<u8> }
#[repr(C)] struct CDone { files: List<CPic>, probes: List<field::CProbe>, mean: f32, dark: f32, light: f32, notes: List<*const c_char>, painted: *mut u8, stopped: bool }
#[repr(C)] #[derive(Clone, Copy)] struct CMat { name: *const c_char, coats: List<field::CLayer> }
#[repr(C)] #[derive(Clone, Copy)] struct CDense { name: *const c_char, by: f64 }
#[repr(C)] #[derive(Clone, Copy)] struct CSet { name: *const c_char, mats: List<*const c_char>, size: u32, margin: u32 }
#[repr(C)] #[derive(Clone, Copy)] struct CSheet {
    mats: List<CMat>, over: List<field::CLayer>, size: u32, margin: u32, is_auto: bool, quick: u32, shown: u32, rough: bool, cage: f64, dense: List<CDense>, keep: bool, grain: f64, green: u32, out: u32, lightmap: bool, sets: List<CSet>,
}
#[repr(C)] struct CTile { name: *const c_char, size: u32, metres: f64, coats: List<field::CLayer>, green: u32, out: u32 }
#[repr(C)] #[derive(Clone, Copy)] struct CSaid {
    size: u32, pieces: usize, overlaps: usize, outside: usize, coverage: f32, stretch: f32, worst_stretch: f32, px_per_m: f32, has_high: bool, missed: f32, cage: f32, unpainted: List<*const c_char>,
    mean: f32, dark: f32, light: f32, memory_mb: f32, uv_ms: f32, bake_ms: f32, paint_ms: f32, notes: List<*const c_char>,
}
#[repr(C)] #[derive(Clone, Copy)] struct CMaps { size: u32, material: *const c_char, green: u32, out: u32, files: List<CPic>, said: CSaid, grained: bool, metres: f32, strength: f32, others: List<CMaps> }
#[repr(C)] struct CSheetHigh { mesh: *const CMesh, names: List<*const c_char>, own: u32, later: *const u8 }
#[repr(C)] struct CSheetPaint { t: *const CSheet, of: *const u8, real: *const u8 }
#[repr(C)] struct CWith { stuffs: *const host::CStuffs, kept: *mut u8, stop: *const u8, threads: u32 }
#[repr(C)] struct CShelf { dir: *const c_char, worth: f64, cap: u64, since: u64 }
#[repr(C)] #[derive(Clone, Copy)] struct CFile { end: *const c_char, b: List<u8> }
type GrainFile = extern "C" fn(*mut Mem, *const u8, usize, f32, f32, *mut List<u8>, *mut Wrong) -> bool;
/// The C's `Model`, whose lists are its own, and what a pixel took from a detailed one.
#[repr(C)] #[derive(Clone, Copy)] struct CModel { mesh: *const CMesh, layout: *const CLayout, tangent: List<[f32; 4]>, out: List<V3>, layers: [*const u8; 4] }
#[repr(C)] #[derive(Clone, Copy)] struct CUnder { t: f32, face: u32, n: V2 }
#[repr(C)] struct Wrong([u8; 240]);
impl Wrong { fn none() -> Wrong { Wrong([0; 240]) } fn said(&self) -> String { String::from_utf8_lossy(&self.0[..self.0.iter().position(|b| *b == 0).unwrap_or(240)]).into() } }

extern "C" {
    fn uv_unwrap(m: *mut Mem, mesh: *const CMesh, on: List<u8>, ask: UvAsk, dense: List<f32>, threads: u32) -> CLayout;
    fn uv_kept(m: *mut Mem, mesh: *const CMesh, on: List<u8>, size: u32, threads: u32, out: *mut CLayout, w: *mut Wrong) -> bool;
    fn uv_folds(m: *mut Mem, faces: List<[u32; 3]>, at: List<V2>) -> bool;
    fn uv_flattened(m: *mut Mem, at: List<V3>, faces: List<[u32; 3]>, like: List<V2>, out: *mut List<V2>) -> bool;
    fn uv_pairs_sort(p: *mut (u64, f64), n: usize);
    fn uv_shape(m: *mut Mem, at: List<V2>, dense: f32) -> CShape;
    fn bake_tangents(m: *mut Mem, mesh: *const CMesh, uv: List<V2>) -> List<[f32; 4]>;
    fn bake_raster(m: *mut Mem, l: *const CLayout, side: usize, ring: usize, threads: u32, twice: *mut usize) -> List<u32>;
    fn bake_model(m: *mut Mem, mesh: *const CMesh, l: *const CLayout, tangent: List<[f32; 4]>) -> CModel;
    fn bake_high(m: *mut Mem, mesh: *const CMesh, own: u32, low: *const CMesh, cage: f32, threads: u32) -> *mut u8;
    fn bake_cage(h: *const u8) -> f32;
    fn bake_high_bytes(h: *const u8) -> usize;
    fn bake_under(m: *mut Mem, model: *const CModel, h: *const u8, faces: List<u32>, side: usize, ways: bool, threads: u32, missed: *mut f32) -> List<CUnder>;
    fn bake_probes(m: *mut Mem, model: *const CModel, h: *const u8, wanted: List<field::CField>, side: usize, threads: u32) -> List<field::CProbe>;
    fn paint_all(m: *mut Mem, ask: *const CPaintAsk, probes: List<field::CProbe>, stuffs: *const host::CStuffs, threads: u32) -> CDone;
    fn paint_done(p: *mut u8);
    fn sheet_kept_new(s: *mut CShelf) -> *mut u8;
    fn sheet_kept_done(k: *mut u8);
    fn sheet_apply(m: *mut Mem, name: *const c_char, mesh: *mut CMesh, mats: *mut List<*const c_char>, high: *const CSheetHigh, paint: CSheetPaint, shade: f64, with: *const CWith, out: *mut CMaps) -> *const c_char;
    fn sheet_tile(m: *mut Mem, t: *const CTile, with: *const CWith, out: *mut CMaps) -> bool;
    fn sheet_sized(t: *const CSheet, m: *const CMesh) -> CSheet;
    fn sheet_small(m: *mut Mem, t: *const CSheet, out: *mut CSheet) -> bool;
    fn sheet_enough(m: *mut Mem, t: *const CSheet, mesh: *const CMesh, names: List<*const c_char>, out: *mut CSheet) -> bool;
    fn sheet_beside(m: *mut Mem, maps: *const CMaps, godot: bool, grain: GrainFile, threads: u32) -> List<CFile>;
    fn worked_new(m: *mut Mem, side: usize) -> *mut std::ffi::c_void;
    fn worked_done(w: *mut std::ffi::c_void);
    fn uv_packed(m: *mut Mem, shapes: List<CShape>, size: u32, margin: u32, threads: u32) -> CPacked;
}

fn b(x: f32) -> u32 { if x.is_nan() { 0x7fc0_0000 } else { x.to_bits() } }
fn bits(v: &[V2]) -> Vec<[u32; 2]> { v.iter().map(|p| p.map(b)).collect() }
fn first_other<T: PartialEq + std::fmt::Debug>(what: &str, x: &[T], y: &[T]) {
    assert_eq!(x.len(), y.len(), "{what}: how many");
    if let Some(i) = (0..x.len()).find(|i| x[*i] != y[*i]) { panic!("{what}: {i} of {}: {:?} and {:?}, {} others", x.len(), x[i], y[i], (0..x.len()).filter(|i| x[*i] != y[*i]).count()) }
}

/// What the repository's recipes make, unpainted, as a texture is laid on it.
fn models() -> &'static Vec<(String, Mesh)> {
    static ALL: OnceLock<Vec<(String, Mesh)>> = OnceLock::new();
    ALL.get_or_init(|| {
        let e = Engine::default();
        let mut all = Vec::new();
        for file in ["home.star", "modelling.star", "robots.star", "wood.star", "textures.star"] {
            let text = std::fs::read_to_string(format!("recipes/{file}")).expect("a recipe");
            let t = Instant::now();
            let mut r = (*e.recipe(file, &text).unwrap_or_else(|e| panic!("{file}: {e}"))).clone();
            for a in &mut r.assets { a.texture = None; }
            for f in &mut r.figures { f.texture = None; }
            let out = e.make(None, &r, &[]).unwrap_or_else(|e| panic!("{file}: {e}"));
            println!("{file}: {} made in {:.1} s", out.len(), t.elapsed().as_secs_f64());
            for o in &out { all.push((format!("{file}, {}", o.name), o.built.finished.mesh.clone())); }
        }
        all
    })
}

fn same_layout(what: &str, x: &uv::Layout, y: &CLayout) {
    first_other(&format!("{what}: pieces"), &x.piece, y.piece.get());
    first_other(&format!("{what}: flat"), &bits(&x.flat), &bits(y.flat.get()));
    first_other(&format!("{what}: uv"), &bits(&x.uv), &bits(y.uv.get()));
    let (s, k) = (&x.said, &y.said);
    assert_eq!((s.pieces, [s.coverage, s.stretch, s.worst, s.density].map(b)), (k.pieces, [k.coverage, k.stretch, k.worst, k.density].map(b)), "{what}: {s:?} and {k:?}");
}
fn unwraps(what: &str, m: &Mesh, on: &[bool], ask: uv::Ask, dense: &[f32], threads: u32) -> (f64, f64) {
    let t = Instant::now();
    let x = uv::unwrap(m, on, ask, dense);
    let (rust, t) = (t.elapsed().as_secs_f64(), Instant::now());
    let (mut mem, g, on8) = (Mem::new(), give(m), on.iter().map(|b| u8::from(*b)).collect::<Vec<_>>());
    let y = unsafe { uv_unwrap(&mut *mem, &g.m, List::of(&on8), UvAsk { size: ask.size, margin: ask.margin }, List::of(dense), threads) };
    let c = t.elapsed().as_secs_f64();
    same_layout(what, &x, &y);
    (rust, c)
}

#[test]
fn pairs_are_left_as_the_rust_leaves_them() {
    let mut r = Rng(7);
    for i in 0..6000 {
        let n = [r.next() as usize % 40, r.next() as usize % 300, r.next() as usize % 9000][i % 3];
        let many = [3, 50, 5000, 1 << 24][i / 3 % 4];
        let mut v: Vec<(u32, u32, f64)> = (0..n).map(|k| ((r.next() % many) >> 4, r.next() % 16, k as f64)).collect();
        match i % 7 { 0 => v.sort_by_key(|p| (p.0, p.1)), 1 => v.sort_by_key(|p| std::cmp::Reverse((p.0, p.1))), 2 => { let h = n / 2; v[..h].sort_by_key(|p| p.0) } _ => {} }
        // A list that leads every pivot astray, until it is sorted by a heap: the lowest are where they are looked for.
        if i % 7 == 3 { let e = n / 8; for (k, p) in v.iter_mut().enumerate() { if e > 0 && k % e < 9 { p.0 = k as u32 % 5 } else { p.0 += 900 } } }
        let mut c: Vec<(u64, f64)> = v.iter().map(|p| (u64::from(p.0) << 32 | u64::from(p.1), p.2)).collect();
        v.sort_unstable_by_key(|p| (p.0, p.1));
        unsafe { uv_pairs_sort(c.as_mut_ptr(), n) };
        assert!(v.iter().zip(&c).all(|(a, b)| a.2 == b.1), "{n} of {many}, {i}");
    }
}

#[test]
fn packing_is_the_same() {
    let mut r = Rng(3);
    for round in 0..160 {
        let mut mem = Mem::new();
        let n = 1 + r.next() as usize % [4, 30, 200][round % 3];
        let at: Vec<Vec<V2>> = (0..n).map(|_| {
            let (w, h, tris) = (r.f().powi(3) * 3., r.f().powi(3) * 3., 1 + r.next() as usize % 12);
            (0..tris * 3).map(|_| [(r.f() * w * 16.).round() / 16. + 5., if round % 5 == 0 { 0. } else { r.f() * h - 2. }]).collect()
        }).collect();
        let dense: Vec<f32> = (0..n).map(|_| [1., 2., 0.5][r.next() as usize % 3]).collect();
        let x: Vec<pack::Shape> = at.iter().zip(&dense).map(|(a, d)| pack::Shape::new(a, *d)).collect();
        let y: Vec<CShape> = at.iter().zip(&dense).map(|(a, d)| unsafe { uv_shape(&mut *mem, List::of(a), *d) }).collect();
        for (x, y) in x.iter().zip(&y) {
            assert_eq!(bits(&x.tris.concat()), bits(y.tris.get()));
            assert_eq!((bits(&[x.middle, x.turn, x.size]), b(x.area)), (bits(&[y.middle, y.turn, y.size]), b(y.area)));
        }
        let (size, margin) = ([64, 200, 256, 512, 1024, 4096][r.next() as usize % 6], r.next() % 17);
        let p = pack::pack(&x, size, margin);
        let q = unsafe { uv_packed(&mut *mem, List::of(&y), size, margin, 1 + 7 * (round as u32 % 2)) };
        assert_eq!((b(p.scale), b(p.fill)), (b(q.scale), b(q.fill)), "{round}");
        first_other("puts", &p.puts.iter().map(|p| bits(&[p.middle, p.turn, p.to])).collect::<Vec<_>>(), &q.puts.get().iter().map(|p| bits(p)).collect::<Vec<_>>());
    }
}

#[test]
fn made_up_meshes_are_laid_out_the_same() {
    let all = both::made_up();
    let n = all.len();
    all.iter().enumerate().for_each(|(i, (name, m))| {
        let m = m.triangulate();
        if m.faces() == 0 || m.positions.iter().flatten().any(|x| !x.is_finite() || x.abs() > 1e6) { return }
        let mut r = Rng(i as u32 + 1);
        let on: Vec<bool> = (0..m.faces()).map(|_| i % 3 != 0 || r.next() % 5 > 0).collect();
        let dense: Vec<f32> = (0..m.faces()).map(|f| [1., 1.5][f / 40 % 2]).collect();
        if on.iter().any(|o| *o) { unwraps(name, &m, &on, uv::Ask { size: [256, 1024, 2048][i % 3], margin: [1, 4, 8][i % 3] }, &dense, [1, 8][i % 2]); }
    });
    println!("{n} meshes");
}

#[test]
fn what_the_recipes_make_is_laid_out_the_same() {
    let (mut rust, mut c, mut faces) = (0., 0., 0);
    for (i, (name, m)) in models().iter().enumerate() {
        if m.faces() > 30_000 && i % 4 > 0 { continue }
        let t = unwraps(name, m, &vec![true; m.faces()], uv::Ask { size: [1024, 2048, 256][i % 3], margin: [4, 8, 1][i % 3] }, &vec![1.; m.faces()], [1, 8][i % 2]);
        (rust, c, faces) = (rust + t.0, c + t.1, faces + m.faces());
    }
    println!("{faces} faces laid out: Rust {rust:.2} s, C {c:.2} s");
    assert!(faces > 50_000);
}

#[test]
fn uvs_it_has_are_kept_the_same() {
    for (i, (name, m)) in models().iter().enumerate().filter(|m| m.1 .1.faces() < 20_000).step_by(5) {
        let on: Vec<bool> = (0..m.faces()).map(|f| f % 9 != 4).collect();
        let mut m = m.clone();
        let first = uv::unwrap(&m, &vec![true; m.faces()], uv::Ask { size: 512, margin: 2 }, &vec![1.; m.faces()]).uv;
        for spoilt in [false, true] {
            let mut uv = first.clone();
            if spoilt { let at = uv.len() / 2; uv[at] = [1.3, -0.25]; }
            if i % 2 == 0 { m.set_layer("uv", Domain::Corner, Data::V2(Arc::new(uv))); }
            let (x, mut mem, g, on8) = (uv::kept(&m, &on, 1024), Mem::new(), give(&m), on.iter().map(|b| u8::from(*b)).collect::<Vec<_>>());
            let (mut y, mut w) = (std::mem::MaybeUninit::<CLayout>::zeroed(), Wrong::none());
            let good = unsafe { uv_kept(&mut *mem, &g.m, List::of(&on8), 1024, 8, y.as_mut_ptr(), &mut w) };
            match x { Ok(x) => { assert!(good); same_layout(name, &x, unsafe { &*y.as_ptr() }) } Err(e) => assert_eq!((good, e), (false, w.said())) }
        }
    }
}

#[test]
fn sheets_are_flattened_the_same() {
    let (mut r, mut r2) = (Rng(11), Rng(12));
    let (mut some, mut none, mut folded) = (0, 0, 0);
    for round in 0..260 {
        // A cloth of so many squares, bowed, beaten and with holes.
        let n = 2 + r.next() as usize % 14;
        let (bow, beat, hole) = (r.f() * 6., r.f() * [0., 0.02, 0.3][round % 3], r.next() as usize % 5);
        let id = |x: usize, y: usize| (y * (n + 1) + x) as u32;
        let like: Vec<V2> = (0..(n + 1) * (n + 1)).map(|i| [(i % (n + 1)) as f32 / n as f32, (i / (n + 1)) as f32 / n as f32 * 1.5]).collect();
        let pts: Vec<V3> = like.iter().map(|p| { let a = p[0] * bow; [if bow > 0.1 { a.sin() / bow } else { p[0] }, p[1] + r.f() * beat * 0.3, if bow > 0.1 { a.cos() / bow } else { 0. } + r.f() * beat] }).map(|p| if round % 9 == 4 { let q = r2.v(1.); [p[0] + q[0], p[1] + q[1], q[2]] } else { p }).collect();
        let faces: Vec<[u32; 3]> = (0..n * n).filter(|i| hole == 0 || n < 5 || i % n / 2 != 1 || i / n / 2 != 1).flat_map(|i| { let (x, y) = (i % n, i / n); [[id(x, y), id(x + 1, y), id(x + 1, y + 1)], [id(x, y), id(x + 1, y + 1), id(x, y + 1)]] }).map(|f| if round % 7 == 0 { [f[0], f[2], f[1]] } else { f }).filter(|f| round % 13 != 5 || f[0] % 4 != 1).collect();
        let x = uv::flattened(&pts, &faces, &like);
        let (mut mem, mut y) = (Mem::new(), List { p: std::ptr::null_mut(), n: 0, cap: 0 });
        let good = unsafe { uv_flattened(&mut *mem, List::of(&pts), List::of(&faces), List::of(&like), &mut y) };
        assert_eq!(x.is_some(), good, "{round}");
        if let Some(x) = &x { first_other("flattened", &bits(x), &bits(y.get())); some += 1 } else { none += 1 }
        let flat: Vec<V2> = pts.iter().map(|p| [p[0], p[1] + p[2] * 0.4]).collect();
        let f = uv::folds(&faces, &flat);
        folded += usize::from(f);
        assert_eq!(f, unsafe { uv_folds(&mut *mem, List::of(&faces), List::of(&flat)) });
    }
    println!("{some} flattened, {none} not, {folded} folded");
    assert!(some > 20 && none > 5 && folded > 20 && folded < 240);
}

fn layout_c(l: &uv::Layout) -> CLayout { CLayout { uv: List::of(&l.uv), flat: List::of(&l.flat), piece: List::of(&l.piece), said: UvSaid { pieces: l.said.pieces, coverage: 0., stretch: 0., worst: 0., density: l.said.density, overlaps: 0 } } }
fn bits4(v: &[[f32; 4]]) -> Vec<[u32; 4]> { v.iter().map(|p| p.map(b)).collect() }
/// A mesh with nothing round about it: faces with no area, points in one place, UVs turned over and all in one point.
fn spoilt_uvs(m: &Mesh, r: &mut Rng) -> Vec<V2> {
    let how = r.next() % 4;
    (0..m.corners()).map(|c| { let p = m.positions[m.corner_verts[c] as usize]; match how { 0 => [p[0] * 0.3 + 0.5, p[1] * 0.3 + 0.5], 1 => [(p[0] * 4.).round() / 9. + 0.5, p[2].abs().fract()], 2 => if c / 3 % 5 == 0 { [0.5, 0.5] } else { [r.f(), r.f()] }, _ => [0.5 - p[0] * 0.2, p[2] * 0.4] } }).collect()
}

#[test]
fn tangents_are_the_same() {
    let mut r = Rng(5);
    let (mut n, mut rust, mut c) = (0, 0., 0.);
    let mut look = |name: &str, m: &Mesh, uv: &[V2]| {
        let t = Instant::now();
        let x = bake::tangents(m, uv);
        rust += t.elapsed().as_secs_f64();
        let (mut mem, g, t) = (Mem::new(), give(m), Instant::now());
        let y = unsafe { bake_tangents(&mut *mem, &g.m, List::of(uv)) };
        c += t.elapsed().as_secs_f64();
        first_other(name, &bits4(&x), &bits4(y.get()));
        n += x.len();
    };
    for (name, m) in both::made_up() {
        let m = m.triangulate();
        for _ in 0..4 { let uv = spoilt_uvs(&m, &mut r); look(&name, &m, &uv) }
        let mut m = m;
        m.layers.retain(|l| l.name != "normal");
        let uv = spoilt_uvs(&m, &mut r);
        look(&name, &m, &uv);
    }
    for (name, m) in models() { let uv = spoilt_uvs(m, &mut r); look(name, m, &uv) }
    println!("{n} corners: Rust {rust:.2} s, C {c:.2} s");
}

/// Models with a layout, and a detailed one over each: their own faces beaten finer, some of it moved, and a thing laid on it.
fn baked_models() -> &'static Vec<(String, Mesh, uv::Layout, Vec<[f32; 4]>, Mesh, u32)> {
    static ALL: OnceLock<Vec<(String, Mesh, uv::Layout, Vec<[f32; 4]>, Mesh, u32)>> = OnceLock::new();
    ALL.get_or_init(|| models().par_iter().enumerate().filter(|(i, m)| m.1.faces() < 12_000 && i % 3 != 1).map(|(i, (name, m))| {
        let l = uv::unwrap(m, &(0..m.faces()).map(|f| i % 4 > 0 || f % 50 > 3).collect::<Vec<_>>(), uv::Ask { size: 512, margin: 2 }, &vec![1.; m.faces()]);
        let t = bake::tangents(m, &l.uv);
        let mut high = m.clone();
        let (lo, hi) = m.bounds().unwrap();
        let by = relay_mesh::math::len(relay_mesh::math::sub(hi, lo)) * 0.002;
        high.positions = Arc::new(m.positions.iter().map(|p| { let w = (p[0] * 90. + p[2] * 70.).sin() * by; [p[0] + w, p[1] - w * 0.5, p[2] + w] }).collect());
        let own = m.u32s("part").map_or(1, |p| p.iter().max().unwrap() + 1);
        // Laid on it: a piece of it again, a hair farther out, under a part's number of its own.
        let mut more = m.select_faces(|f| f % 11 < 3);
        more.positions = Arc::new(more.positions.iter().map(|p| p.map(|x| x * 1.003)).collect());
        if more.u32s("part").is_some() && i % 2 == 0 { more.set_layer("part", Domain::Face, Data::U32(Arc::new(vec![own; more.faces()]))); high.append(&more) }
        // And in some of them lames, or cloth in folds.
        if i % 5 == 2 { high.set_layer("leaf", Domain::Face, Data::U32(Arc::new((0..high.faces()).map(|f| (f / 30 % 4) as u32).collect()))) }
        if i % 5 == 3 { high.set_layer("sewn", Domain::Face, Data::F32(Arc::new(vec![1.; high.faces()]))) }
        if i % 5 == 4 { high.set_layer("mark:print", Domain::Point, Data::F32(Arc::new((0..high.vertices()).map(|v| (v % 7) as f32 / 6.).collect()))) }
        (name.clone(), m.clone(), l, t, high, own)
    }).collect())
}

#[test]
fn pixels_lie_on_the_same_faces() {
    for (i, (name, _, l, ..)) in baked_models().iter().enumerate() {
        for (side, ring) in [(64, 0), (257, 2), (1024, 1)] {
            let (x, twice) = bake::raster(l, side, ring);
            let (mut mem, mut other) = (Mem::new(), 0);
            let y = unsafe { bake_raster(&mut *mem, &layout_c(l), side, ring, [1, 8][i % 2], &mut other) };
            first_other(name, &x, y.get());
            assert_eq!(twice, other, "{name}: pixels of two");
        }
    }
}

#[test]
fn rays_find_the_same() {
    let wanted = [Field::Ao(0.12), Field::Edge(0.004), Field::Cavity(0.02), Field::Thin(0.03), Field::Proud(0.012), Field::Beside { r: 0.03, of: vec![0, 2] }, Field::Beside { r: 0.03, of: vec![] }, Field::Edge(0.02)];
    let (mut rust, mut c, mut lost) = ([0.; 3], [0.; 3], 0.);
    for (i, (name, m, l, t, high, own)) in baked_models().iter().enumerate() {
        let threads = [8, 1][i % 2];
        let (mut mem, g, k, lc) = (Mem::new(), give(m), give(high), layout_c(l));
        let model = bake::Model::new(m, l, t);
        let cm = unsafe { bake_model(&mut *mem, &g.m, &lc, List::of(t)) };
        first_other(name, &model.out.iter().map(|v| v.map(b)).collect::<Vec<_>>(), &cm.out.get().iter().map(|v| v.map(b)).collect::<Vec<_>>());
        let cage = [None, Some(0.01)][i / 2 % 2];
        let time = Instant::now();
        let h = bake::High::new(high.clone(), *own, m, cage);
        rust[0] += time.elapsed().as_secs_f64();
        let time = Instant::now();
        let ch = unsafe { bake_high(&mut *mem, &k.m, *own, &g.m, cage.unwrap_or(0.), threads) };
        c[0] += time.elapsed().as_secs_f64();
        unsafe { assert_eq!((b(h.cage), h.bytes()), (b(bake_cage(ch)), bake_high_bytes(ch)), "{name}: cage") }
        let side = [200, 320][i % 2];
        let (faces, _) = bake::raster(l, side, 2);
        let time = Instant::now();
        let (x, missed) = bake::under(&model, &h, &faces, side);
        rust[1] += time.elapsed().as_secs_f64();
        let mut miss = 0f32;
        let time = Instant::now();
        let y = unsafe { bake_under(&mut *mem, &cm, ch, List::of(&faces), side, true, threads, &mut miss) };
        c[1] += time.elapsed().as_secs_f64();
        first_other(&format!("{name}: under"), &x.iter().map(|u| (b(u.t), u.face, u.n.map(b))).collect::<Vec<_>>(), &y.get().iter().map(|u| (b(u.t), u.face, u.n.map(b))).collect::<Vec<_>>());
        assert_eq!(b(missed), b(miss));
        lost += missed;
        // Rays from the light model alone and through the detailed one; on a large picture from every other pixel.
        for (high, ch, side) in [(None, std::ptr::null(), if i % 6 == 0 { 1024 } else { 128 }), (Some(&h), ch.cast_const(), 160)] {
            let some = &wanted[i % 3..wanted.len() - i % 4];
            let mut kept = field::Kept::default();
            let asked: Vec<field::CField> = some.iter().map(|f| field::field_c(f, &mut kept)).collect();
            let time = Instant::now();
            let x = bake::probes(&model, high, some, side);
            rust[2] += time.elapsed().as_secs_f64();
            let time = Instant::now();
            let y = unsafe { bake_probes(&mut *mem, &cm, ch, List::of(&asked), side, threads) };
            c[2] += time.elapsed().as_secs_f64();
            for ((f, x), y) in x.iter().zip(y.get()) { first_other(&format!("{name}: {f:?} at {side}"), &x.v.iter().map(|x| b(*x)).collect::<Vec<_>>(), &y.small.v.get().iter().map(|x| b(*x)).collect::<Vec<_>>()) }
        }
    }
    println!("{} models: trees, hits, rays: Rust {rust:.2?} s, C (one thread and eight by turns) {c:.2?} s; {lost:.2} missed", baked_models().len());
}

/// Something painted: the model a game gets, the detailed one, and the texture of its recipe.
struct Thing { name: String, f: Finished, high: Option<(Mesh, Vec<String>)>, own: u32, t: Texture, shade: f64 }
/// As `Engine` makes them, but for what is sculpted.
fn things(text: &str, name: &str) -> Vec<Thing> {
    let r = Engine::default().recipe(name, text).unwrap_or_else(|e| panic!("{name}: {e}"));
    r.assets.iter().filter(|a| a.texture.is_some() && a.parts.iter().all(|p| relay_art::sculpt::fine(&p.shape).is_none())).map(|a| {
        let files = Default::default();
        let t = a.texture.clone().unwrap();
        let mats = relay_art::build::slots(a);
        let done = a.done.clone().unwrap_or(relay_art::recipe::Done { collide: relay_art::recipe::Collide::Hull, ao: 0.10, sharp: 50., lods: Vec::new(), shatter: None, tris: None, full: false });
        let parts: Vec<Arc<Mesh>> = relay_art::build::part_meshes(a, &files).unwrap().into_iter().map(Arc::new).collect();
        let of = |p: &[Mesh]| { let mut out = Mesh::new(); p.iter().for_each(|m| out.append(m)); relay_art::finish::finish(&a.name, relay_art::build::Assembled { mesh: out, mats: mats.clone() }, &done, &a.hulls) };
        let f = if t.light { of(&relay_art::build::part_meshes(&relay_art::tex::lighter(a), &files).unwrap()) } else { of(&parts.iter().map(|m| Mesh::clone(m)).collect::<Vec<_>>()) };
        let high = (t.light || !t.high.is_empty()).then(|| relay_art::engine::detailed(&a.name, &parts, &mats, &t, done.sharp, &files).unwrap());
        Thing { name: format!("{name}, {}", a.name), f, high, own: parts.len() as u32, t, shade: if done.ao > 0. { done.ao } else { 0.1 } }
    }).collect()
}
/// Every ready stuff on a few shapes, light over dark, on models with bevels baked in and without.
fn every_stuff() -> String {
    let mut text = String::new();
    for (i, some) in relay_art::tex::mats::NAMES.chunks(6).enumerate() {
        text += &format!("a = Asset('S{i}')\n");
        let mut mats = String::new();
        for (k, name) in some.iter().enumerate() {
            let at = format!("({}, 0, 0)", k as f64 * 0.5);
            text += &match k % 3 { 0 => format!("a.add(solid.box((.4, .3, .2), at={at}, bev=.01), 'M{k}')\n"), 1 => format!("a.add(solid.ball(.15, at={at}), 'M{k}')\n"), _ => format!("a.add(solid.cyl(.1, .5, at={at}), 'M{k}')\n") };
            mats += &format!("'M{k}': tex.like('{name}'), ");
        }
        text += &format!("a.texture({{{mats}}}, size={}{}).done()\n", [512, 256][i % 2], if i % 3 == 0 { ", light=True" } else { "" });
    }
    text
}

struct Asked<'a> { model: bake::Model<'a>, high: Option<&'a bake::High>, l: &'a uv::Layout, t: &'a [[f32; 4]], faces: &'a [u32], hits: &'a [bake::Under] }
/// One picture painted by both, with all that comes before it the Rust's own, and again with another colour from the painting there is.
fn painted_twice(x: &Thing, threads: u32, time: &mut [f64; 4]) -> usize {
    let (f, t) = (&x.f, &x.t);
    let names = x.high.as_ref().map_or(&f.mats, |h| &h.1).clone();
    let on: Vec<bool> = match f.mesh.u32s("mat") { Some(s) => s.iter().map(|s| t.mats.iter().any(|m| m.0 == f.mats[*s as usize])).collect(), None => vec![true; f.mesh.faces()] };
    let side = t.size as usize;
    let l = uv::unwrap(&f.mesh, &on, uv::Ask { size: t.size, margin: t.margin }, &vec![1.; f.mesh.faces()]);
    let tangent = bake::tangents(&f.mesh, &l.uv);
    let (faces, _) = bake::raster(&l, side, 2);
    let high = x.high.as_ref().map(|h| bake::High::new(h.0.clone(), x.own, &f.mesh, None));
    let model = bake::Model::new(&f.mesh, &l, &tangent);
    let hits = high.as_ref().map_or(Vec::new(), |h| bake::under(&model, h, &faces, side).0);
    let a = Asked { model, high: high.as_ref(), l: &l, t: &tangent, faces: &faces, hits: &hits };
    let mut m = Mem::new();
    let g = give(&f.mesh);
    let lc = layout_c(&l);
    let cm = unsafe { bake_model(&mut *m, &g.m, &lc, List::of(&tangent)) };
    let k = x.high.as_ref().map(|h| (give(&h.0), h));
    let ch = k.as_ref().map_or(std::ptr::null_mut(), |k| unsafe { bake_high(&mut *m, &k.0.m, x.own, &g.m, 0., threads) });
    let (mut last, mut clast, mut n) = (None::<Arc<relay_art::tex::again::Painted>>, std::ptr::null_mut::<u8>(), 0);
    let mut t = t.clone();
    let mut worked: Vec<(relay_art::tex::field::Pattern, Arc<relay_art::tex::field::Worked>, *mut std::ffi::c_void)> = Vec::new();
    for round in 0..3 {
        // Another colour of some stuffs; then another height, which no painting there is can start.
        if round == 1 { for m in t.mats.iter_mut().step_by(2) { for l in &mut m.1.layers { if let Some(relay_art::tex::Paint::One(c)) = &mut l.color { c[0] = c[0] * 0.5 + 0.1 } } } }
        if round == 2 { for m in &mut t.mats { if let Some(l) = m.1.layers.first_mut() { l.height = Some(Field::Num(0.001)); l.level = 0.01 } } }
        let layers: Vec<Option<Vec<&Layer>>> = names.iter().map(|n| t.mats.iter().find(|m| m.0 == *n).map(|m| m.1.layers.iter().collect())).collect();
        let mut wanted = vec![Field::Ao(x.shade)];
        for l in t.mats.iter().flat_map(|m| &m.1.layers).chain(&t.over) { for f in l.fields() { f.each(&mut |x| {
            if matches!(x, Field::Ao(_) | Field::Edge(_) | Field::Cavity(_) | Field::Thin(_) | Field::Proud(_) | Field::Beside { .. }) && !matches!(x, Field::Beside { of, .. } if of.is_empty()) && !wanted.contains(x) { wanted.push(x.clone()) }
            if let Field::Noise(p) = x { if worked.len() < 6 && !worked.iter().any(|w| w.0 == *p) { worked.push((p.clone(), Arc::new(relay_art::tex::field::Worked::new(side)), unsafe { worked_new(&mut *m, side) })) } }
        }) } }
        let probes = bake::probes(&a.model, a.high, &wanted, (side / 2).max(256));
        let mut kept = field::Kept::default();
        let cprobes: Vec<field::CProbe> = probes.iter().map(|(f, s)| field::CProbe { f: field::field_c(f, &mut kept), small: field::CSmall { side: s.side, v: kept.list(s.v.clone()) } }).collect();
        let mut coat = |l: &Layer| { let c = field::coat_c(l, &mut kept); kept.list(vec![c]).p.cast_const() };
        let clayers: Vec<(bool, Vec<*const field::CLayer>)> = layers.iter().map(|l| (l.is_some(), l.iter().flatten().map(|l| coat(l)).collect())).collect();
        let over: Vec<*const field::CLayer> = t.over.iter().map(&mut coat).collect();
        let slots: Vec<CSlot> = clayers.iter().map(|l| CSlot { is: l.0, coats: List::of(&l.1) }).collect();
        let cnames: Vec<*const c_char> = names.iter().map(|n| kept.text(n)).collect();
        let cworked: Vec<field::CKept> = worked.iter().map(|w| field::CKept { p: field::pattern_c(&w.0), w: w.2 }).collect();
        let deep = round == 2 || t.out.deep();
        let grain = (t.grain > 0.).then_some(l.said.density);
        let ask = paint::Ask { model: &a.model, high: a.high, faces: a.faces, hits: a.hits, side, margin: t.margin.max(4) as usize, names: names.clone(), layers, over: t.over.iter().collect(), shade: Some(Field::Ao(x.shade)), tile: None, worked: worked.iter().map(|w| (w.0.clone(), w.1.clone())).collect(), deep, grain, last: last.clone() };
        let _ = (a.l, a.t);
        let chits: Vec<CUnder> = hits.iter().map(|u| CUnder { t: u.t, face: u.face, n: u.n }).collect();
        let host = host::Host { found: host::found(&ask), ask: &ask, kept: Default::default(), more: Vec::new() };
        let cask = CPaintAsk { model: &cm, high: ch, faces: List::of(&faces), hits: List::of(&chits), side, margin: ask.margin, names: List::of(&cnames), layers: List { p: slots.as_ptr().cast_mut(), n: slots.len(), cap: slots.len() }, over: List::of(&over), shaded: true, shade: field::field_c(&Field::Ao(x.shade), &mut kept), tiled: false, tile: 0., worked: List::of(&cworked), deep, grained: grain.is_some(), grain: grain.unwrap_or(0.), last: clast, stop: std::ptr::null() };
        let stuffs = host::stuffs(&host);
        let mut out = Mem::new();
        let at = Instant::now();
        let y = unsafe { paint_all(&mut *out, &cask, List::of(&cprobes), &stuffs, threads) };
        time[usize::from(round > 0) + 2] += at.elapsed().as_secs_f64();
        let at = Instant::now();
        let z = paint::paint(&ask, probes);
        time[usize::from(round > 0)] += at.elapsed().as_secs_f64();
        let what = format!("{} round {round}", x.name);
        assert_eq!(z.notes, host::words(&y.notes), "{what}");
        assert_eq!(z.files.iter().map(|f| f.0 as u32).collect::<Vec<_>>(), y.files.get().iter().map(|f| f.is).collect::<Vec<_>>(), "{what}: which files");
        for ((kind, a), b) in z.files.iter().zip(y.files.get()) {
            if **a != *b.png.get() {
                let (p, q) = (paint::pixels(a).unwrap(), paint::pixels(b.png.get()).unwrap());
                let off: Vec<usize> = (0..p.1.len().min(q.1.len())).filter(|i| p.1[*i] != q.1[*i]).collect();
                panic!("{what}: {kind:?} differs in {} of {} pixels, first {:?}", off.len(), p.1.len(), off.first().map(|i| (i % p.0, i / p.0, p.1[*i], q.1[*i], faces.get(*i).map(|f| cm_mat(&f, x)))));
            }
            n += a.len();
        }
        assert_eq!([z.mean, z.dark, z.light].map(b), [y.mean, y.dark, y.light].map(b), "{what}: how bright");
        last = z.painted.map(Arc::new);
        if !clast.is_null() { unsafe { paint_done(clast) } }
        clast = y.painted;
    }
    if !clast.is_null() { unsafe { paint_done(clast) } }
    worked.iter().for_each(|w| unsafe { worked_done(w.2) });
    n
}
fn cm_mat(f: &u32, x: &Thing) -> String { if *f == u32::MAX { "none".into() } else { x.f.mats[x.f.mesh.u32s("mat").map_or(0, |s| s[*f as usize]) as usize].clone() } }

fn paint_all_of(all: &[Thing], what: &str) {
    let (mut time, mut n) = ([0.; 4], 0);
    for (i, x) in all.iter().enumerate() { n += painted_twice(x, [8, 1][i % 2], &mut time); }
    println!("{what}: {} things painted three times, {} MB of files the same; painted Rust {:.2} s, C {:.2} s (one thread and eight by turns); again {:.2} and {:.2} s", all.len(), n >> 20, time[0], time[2], time[1], time[3]);
}
#[test]
fn every_stuff_is_painted_the_same() { paint_all_of(&things(&every_stuff(), "stuffs"), "ready stuffs") }
#[test]
fn recipes_are_painted_the_same() {
    for file in ["textures.star", "modelling.star", "world.star"] { let text = std::fs::read_to_string(format!("recipes/{file}")).unwrap(); paint_all_of(&things(&text, file), file) }
}

/// A field made of all there is, but what a thing of cloth or flesh has to be there for.
fn wild(r: &mut Rng, deep: u32, on: &Mesh) -> Field {
    use relay_art::tex::field::{How, Kind, Lie, LineIs, Pattern};
    use relay_art::tex::way::{On, Way};
    let p = |r: &mut Rng| { let v = on.positions[r.next() as usize % on.positions.len()]; v.map(|x| x as f64 + (r.f() as f64 - 0.5) * 0.02) };
    let way = |r: &mut Rng| {
        let n = 2 + r.next() % 4;
        let (a, out) = (p(r), r.next() % 3);
        let mut of: Vec<On> = (0..n).map(|_| { let q = p(r); if out == 0 || out == 2 && r.next() % 2 == 0 { On::Out(a, [q[0] - a[0], q[1] - a[1], q[2] - a[2] + 0.01]) } else { On::Near(q) } }).collect();
        if r.next() % 3 == 0 { of.push(of[0]) }
        Way(if r.next() % 4 == 0 { vec![of.clone(), vec![On::Near(p(r)), On::Near(p(r))]] } else { vec![of] })
    };
    let wide = |r: &mut Rng| [0.0005, 0.002, 0.004, 0.01, 0.03][r.next() as usize % 5];
    if deep > 0 && r.next() % 3 > 0 {
        let of = wild(r, deep - 1, on);
        return match r.next() % 7 {
            0 | 1 => Field::Step { of: Box::new(of), a: r.f() as f64 * 0.5, b: r.f() as f64 },
            2 => Field::Curve { of: Box::new(of), points: vec![[0., 0.1], [0.4, 0.9], [1., 0.3]] },
            3 => Field::Wave { of: Box::new(of), period: 0.13 },
            4 => Field::Pow { of: Box::new(of), by: 1.7 },
            _ => Field::Op { how: [How::Add, How::Sub, How::Mul, How::Min, How::Max][r.next() as usize % 5], of: vec![of, wild(r, deep - 1, on)] },
        };
    }
    match r.next() % 20 {
        0 => Field::Rim(wide(r)),
        1 => Field::Crease(wide(r)),
        2 | 3 => Field::Line { points: way(r), is: [LineIs::Off, LineIs::Side, LineIs::Along][r.next() as usize % 3] },
        4 => Field::Stitch { points: way(r), long: 0.006, gap: 0.003, wide: 0.002, off: 0.004 },
        5 => Field::Stamp { at: p(r), up: [[0., 0., 1.], [0., 0., 0.], [1., 1., 0.]][r.next() as usize % 3], dir: (r.next() % 2 == 0).then_some([0.2, -1., 0.1]), size: [0.1, 0.07], loops: if r.next() % 2 == 0 { vec![] } else { vec![vec![[-1., -1.], [1., -1.], [0., 1.]]] }, ring: [0., 0.004][r.next() as usize % 2], soft: 0.001, deep: 0.05 },
        6 => Field::Raised { wide: wide(r), by: 0.0005 },
        7 => Field::Sunk { wide: wide(r), by: 0.0005 },
        8 => Field::Ao(0.05), 9 => Field::Edge(wide(r)), 10 => Field::Thin(0.03), 11 => Field::Proud(0.006),
        12 => Field::Beside { r: 0.03, of: vec![r.next() % 5, 1] },
        13 => Field::Part, 14 => Field::Num(r.f() as f64),
        15 => Field::Mark("use".into()),
        _ => {
            let mut q = Pattern::new([Kind::Fbm, Kind::Fibres, Kind::Wood, Kind::Bricks, Kind::Brick, Kind::Cells, Kind::Weave, Kind::End, Kind::Joint, Kind::Scratches, Kind::Heads][r.next() as usize % 11], [0.002, 0.02, 0.1][r.next() as usize % 3]);
            q.seed = r.next() % 9;
            q.laid = [Lie::Model, Lie::Piece, Lie::Combed][r.next() as usize % 3];
            if matches!(q.kind, Kind::Wood | Kind::End | Kind::Joint) { q.boards = 0.09 }
            Field::Noise(q)
        }
    }
}
fn wild_coat(r: &mut Rng, on: &Mesh) -> Layer {
    use relay_art::tex::Paint;
    let mut l = Layer::default();
    let paint = |r: &mut Rng| match r.next() % 4 { 0 => Paint::One([r.f() as f64, r.f() as f64, r.f() as f64]), 1 => Paint::Scan { of: "bark", tint: Default::default(), scale: 1. }, _ => Paint::Ramp(wild(r, 2, on), vec![[r.f() as f64, 0.1, 0.2], [0.7, r.f() as f64, 0.1], [0.05; 3]]) };
    if r.next() % 4 > 0 { l.color = Some(paint(r)) }
    if r.next() % 2 > 0 { l.rough = Some(wild(r, 1, on)) }
    if r.next() % 4 == 0 { l.metal = Some(wild(r, 1, on)) }
    if r.next() % 2 > 0 { l.height = Some(Field::Op { how: relay_art::tex::field::How::Mul, of: vec![wild(r, 1, on), Field::Num(0.0015)] }) }
    if r.next() % 5 > 0 { l.mask = Some(wild(r, 2, on)) }
    if r.next() % 6 == 0 { l.glow = Some(paint(r)) }
    if r.next() % 6 == 0 { l.alpha = Some(wild(r, 2, on)) }
    if r.next() % 5 == 0 { l.lean = Some(Box::new([wild(r, 1, on), wild(r, 1, on), Field::Num(0.2)])) }
    l.fill = [0., 0.5, 1.][r.next() as usize % 3];
    if r.next() % 4 == 0 { l.level = [0.003, 0.02][r.next() as usize % 2] }
    l.multiply = r.next() % 4 == 0;
    if r.next() % 2 == 0 { l.grain = Some([(0, 1.), (3, 1.), (11, 2.), (24, 0.5)][r.next() as usize % 4]) }
    l
}
/// The things of `every_stuff`, with coats drawn by lot in place of their own.
fn wild_things(seed: u32) -> Vec<Thing> {
    let mut r = Rng(seed);
    let mut all = things(&every_stuff(), "wild");
    for x in &mut all {
        // Rubbed here and there, as `wear` marks a shape.
        for m in std::iter::once(&mut x.f.mesh).chain(x.high.as_mut().map(|h| &mut h.0)) { let v = m.positions.iter().map(|p| (p[0] * 40.).sin().abs()).collect::<Vec<f32>>(); m.set_layer("mark:use", Domain::Point, Data::F32(Arc::new(v))) }
        x.t.size = 256;
        x.t.margin = 2 + r.next() % 6;
        x.name = format!("{} of {seed}", x.name);
        for m in &mut x.t.mats { let n = 1 + r.next() as usize % 4; m.1.layers = (0..n).map(|_| wild_coat(&mut r, &x.f.mesh)).collect() }
        x.t.over = (0..r.next() % 2).map(|_| wild_coat(&mut r, &x.f.mesh)).collect();
        if r.next() % 5 == 0 { x.t.mats.pop(); }
    }
    all
}
#[test]
fn whatever_coats_are_painted_the_same() { for seed in 1..=6 { paint_all_of(&wild_things(seed), "coats by lot") } }

// ---- the whole way
extern "C" fn grain_file(m: *mut Mem, p: *const u8, n: usize, metres: f32, strength: f32, out: *mut List<u8>, _: *mut Wrong) -> bool {
    unsafe extern "C" { fn mem_grow(m: *mut Mem, old: *mut u8, cap: *mut usize, want: usize, size: usize) -> *mut u8; }
    let b = relay_art::tex::grain::file(unsafe { std::slice::from_raw_parts(p, n) }, metres, strength);
    unsafe { let to = &mut *out; to.cap = 0; to.p = mem_grow(m, std::ptr::null_mut(), &mut to.cap, b.len(), 1); to.n = b.len(); to.p.copy_from_nonoverlapping(b.as_ptr(), b.len()) }
    true
}
fn sheet_c(t: &Texture, k: &mut field::Kept) -> CSheet {
    use relay_art::tex::{Green, Out};
    let coats = |l: &[Layer], k: &mut field::Kept| { let c: Vec<_> = l.iter().map(|l| field::coat_c(l, k)).collect(); let c = k.list(c); List { p: c.p, n: c.n, cap: c.cap } };
    let mats: Vec<CMat> = t.mats.iter().map(|m| CMat { name: k.text(&m.0), coats: coats(&m.1.layers, k) }).collect();
    let over = coats(&t.over, k);
    let dense: Vec<CDense> = t.dense.iter().map(|d| CDense { name: k.text(&d.0), by: d.1 }).collect();
    let sets: Vec<CSet> = t.sets.iter().map(|s| { let n: Vec<_> = s.mats.iter().map(|n| k.text(n)).collect(); let n = k.list(n); CSet { name: k.text(&s.name), mats: List { p: n.p, n: n.n, cap: n.cap }, size: s.size, margin: s.margin } }).collect();
    fn li<T: 'static>(v: Vec<T>, k: &mut field::Kept) -> List<T> { let l = k.list(v); List { p: l.p, n: l.n, cap: l.cap } }
    CSheet {
        mats: li(mats, k), over, size: t.size, margin: t.margin, is_auto: t.auto, quick: t.quick.unwrap_or(0), shown: t.shown.unwrap_or(0), rough: t.rough, cage: t.cage.unwrap_or(0.), dense: li(dense, k), keep: t.keep, grain: t.grain,
        green: u32::from(t.green == Green::Godot), out: match t.out { Out::Glb => 0, Out::Png => 1, Out::Png16 => 2, Out::Both => 3, Out::Dds => 4 }, lightmap: t.lightmap, sets: li(sets, k),
    }
}
fn leak<T>(x: T) -> &'static T { Box::leak(Box::new(x)) }
/// What the parts above find for each picture of a model, from the Rust: as `lay` in src/tex/mod.rs comes to it.
fn hosts(x: &Thing, t: &Texture) -> Vec<&'static host::Host<'static>> {
    // The fine tiles are drawn, and a scan unpacked, when first asked for, and the C has both from the Rust here: whoever goes first would pay for
    // both, seconds of it. So they are there before any clock runs.
    let said = format!("{t:?}");
    relay_art::tex::scan::all().iter().filter(|p| said.contains(p.word)).for_each(|p| { relay_art::tex::scan::get(p.word); });
    static DRAWN: std::sync::Once = std::sync::Once::new();
    DRAWN.call_once(|| relay_art::tex::grain::ready(&(1..=255).collect::<Vec<u8>>()));
    let (f, t) = (leak(x.f.clone()), leak(t.clone()));
    let names: Vec<String> = x.high.as_ref().map_or(&f.mats, |h| &h.1).clone();
    let whose: Vec<Option<usize>> = f.mats.iter().map(|n| t.sets.iter().position(|s| s.mats.contains(n)).map(|i| i + 1).or_else(|| t.mats.iter().any(|m| m.0 == *n).then_some(0))).collect();
    let slot = f.mesh.u32s("mat").map(<[u32]>::to_vec).unwrap_or_else(|| vec![0; f.mesh.faces()]);
    (0..=t.sets.len()).filter_map(|k| {
        let on: Vec<bool> = slot.iter().map(|s| whose[*s as usize] == Some(k)).collect();
        if !on.contains(&true) { return None }
        let (size, margin) = if k == 0 { (t.size, t.margin) } else { (t.sets[k - 1].size, t.sets[k - 1].margin) };
        let mut here = vec![x.high.is_some(); names.len()];
        on.iter().zip(&slot).filter(|x| *x.0).for_each(|(_, s)| here[*s as usize] = true);
        let painted: Vec<&(String, relay_art::tex::Mat)> = t.mats.iter().filter(|(n, _)| names.iter().zip(&here).any(|(x, h)| *h && x == n)).collect();
        let metal: Vec<u32> = names.iter().enumerate().filter(|(i, n)| here[*i] && painted.iter().any(|(m, l)| m == *n && matches!(l.layers.first().and_then(|l| l.metal.as_ref()), Some(Field::Num(x)) if *x > 0.9))).map(|(i, _)| i as u32).collect();
        let told: &'static Vec<(String, relay_art::tex::Mat)> = leak(painted.iter().map(|m| { let mut m = (*m).clone(); m.1.layers.iter_mut().for_each(|l| l.beside(&metal)); m }).collect());
        let mut dense: Vec<f32> = names.iter().map(|n| t.dense_of(n) as f32).collect();
        if t.dense.is_empty() && !t.rough && names.len() > 1 {
            let mut each = vec![0f32; names.len()];
            for (i, s) in slot.iter().enumerate().filter(|(i, _)| on[*i]) { each[*s as usize] += f.mesh.face_area(i) }
            let all: f32 = each.iter().sum();
            dense.iter_mut().zip(&each).for_each(|(d, e)| *d *= if *e < all * 0.015 { 1.9 } else if *e < all * 0.05 { 1.5 } else { 1. });
        }
        let dense: Vec<f32> = slot.iter().map(|s| dense[*s as usize]).collect();
        let l = leak(if t.keep { uv::kept(&f.mesh, &on, size).unwrap() } else if t.rough { let mut l = uv::unwrap(&f.mesh, &on, uv::Ask { size: 256, margin: 1 }, &dense); l.said.density *= size as f32 / 256.; l } else { uv::unwrap(&f.mesh, &on, uv::Ask { size, margin }, &dense) });
        let tangent = leak(bake::tangents(&f.mesh, &l.uv));
        let faces = leak(bake::raster(l, size as usize, 2).0);
        let high = x.high.as_ref().map(|h| leak(bake::High::new(h.0.clone(), x.own, &f.mesh, t.cage.map(|c| c as f32))));
        let model = leak(bake::Model::new(&f.mesh, l, tangent));
        let hits = leak(high.map_or(Vec::new(), |h| bake::under(model, h, faces, size as usize).0));
        let ask = leak(paint::Ask {
            model, high, faces, hits, side: size as usize, margin: margin.max(4) as usize, names: (0..names.len()).map(relay_art::tex::stands).collect(), layers: names.iter().map(|n| told.iter().find(|m| m.0 == *n).map(|m| m.1.layers.iter().collect())).collect(),
            over: t.over.iter().collect(), shade: Some(Field::Ao(x.shade)), tile: None, worked: Vec::new(), deep: t.out.deep(), grain: (t.grain > 0.).then_some(l.said.density), last: None,
        });
        Some(&*leak(host::Host { found: host::found(ask), ask, kept: Default::default(), more: Vec::new() }))
    }).collect()
}
fn text(p: *const c_char) -> String { unsafe { std::ffi::CStr::from_ptr(p) }.to_str().unwrap().into() }
fn texts(l: &List<*const c_char>) -> Vec<String> { l.get().iter().map(|p| text(*p)).collect() }
fn same_maps(what: &str, r: &relay_art::tex::Maps, k: &CMaps) -> usize {
    assert_eq!((r.size, r.material.clone(), r.files.iter().map(|f| f.0 as u32).collect::<Vec<_>>()), (k.size, text(k.material), k.files.get().iter().map(|f| f.is).collect()), "{what}");
    let mut n = 0;
    for (a, c) in r.files.iter().zip(k.files.get()) { assert!(*a.1 == c.png.get(), "{what}: {:?} differs", a.0); n += a.1.len() }
    let (s, c) = (&r.said, &k.said);
    assert_eq!((s.size, s.pieces, s.overlaps, s.outside, s.missed.map(b), s.cage.map(b)), (c.size, c.pieces, c.overlaps, c.outside, c.has_high.then_some(b(c.missed)), c.has_high.then_some(b(c.cage))), "{what}");
    assert_eq!([s.coverage, s.stretch, s.worst_stretch, s.px_per_m, s.mean, s.dark, s.light, s.memory_mb], [c.coverage, c.stretch, c.worst_stretch, c.px_per_m, c.mean, c.dark, c.light, c.memory_mb], "{what}");
    assert_eq!((&s.unpainted, &s.notes), (&texts(&c.unpainted), &texts(&c.notes)), "{what}");
    assert_eq!(r.grain.map(|g| g.map(b)), k.grained.then_some([b(k.metres), b(k.strength)]), "{what}");
    assert_eq!(r.others.len(), k.others.n, "{what}");
    n + r.others.iter().zip(k.others.get()).map(|(r, k)| same_maps(what, r, k)).sum::<usize>()
}
fn same_beside(what: &str, r: &relay_art::tex::Maps, k: &CMaps, threads: u32) -> usize {
    use relay_art::tex::{Green, Out};
    let (mut r, mut k, mut n) = (r.clone(), *k, 0);
    for (godot, green, out) in [(false, Green::Unreal, Out::Dds), (true, Green::Unreal, Out::Dds), (false, Green::Unreal, Out::Png), (false, Green::Godot, Out::Png)] {
        (r.green, k.green, r.out, k.out) = (green, u32::from(green == Green::Godot), out, if out == Out::Dds { 4 } else { 1 });
        let mut m = Mem::new();
        let files = unsafe { sheet_beside(&mut *m, &k, godot, grain_file, threads) };
        let want = r.beside(godot);
        assert_eq!(want.iter().map(|f| f.0.clone()).collect::<Vec<_>>(), files.get().iter().map(|f| text(f.end)).collect::<Vec<_>>(), "{what}");
        for (a, c) in want.iter().zip(files.get()) { assert!(*a.1 == c.b.get(), "{what}: the file {} differs", a.0); n += a.1.len() }
    }
    n
}
/// One model painted whole by both; `kept`: of the Rust and the C, from the calls before.
fn applied(what: &str, x: &Thing, t: &Texture, kept: (&relay_art::tex::Kept, *mut u8), threads: u32, time: &mut [f64; 2], beside: bool) -> (usize, Finished) {
    let hosts = hosts(x, t);
    let first = leak(host::Host { found: host::found(hosts[0].ask), ask: hosts[0].ask, kept: Default::default(), more: hosts });
    let t = leak(t.clone());            // what the C keeps points at its fields
    let k = leak(std::cell::RefCell::new(field::Kept::default()));
    let sheet = sheet_c(t, &mut k.borrow_mut());
    let stuffs = host::stuffs(first);
    let (g, h) = (give(&x.f.mesh), x.high.as_ref().map(|h| give(&h.0)));
    let mut names = |n: &[String]| -> Vec<*const c_char> { n.iter().map(|n| k.borrow_mut().text(n)).collect() };
    let (mats, high) = (names(&x.f.mats), x.high.as_ref().map_or(Vec::new(), |h| names(&h.1)));
    let ch = h.as_ref().map(|h| CSheetHigh { mesh: &h.m, names: List::of(&high), own: x.own, later: std::ptr::null() });
    let with = CWith { stuffs: &stuffs, kept: kept.1, stop: std::ptr::null(), threads };
    let mut m = Mem::new();
    let (mut mesh, mut cmats) = (unsafe { both::c::mesh_copy(&mut *m, &g.m) }, List::of(&mats));
    let mut out: CMaps = unsafe { std::mem::zeroed() };
    let name = names(&[x.f.name.clone()])[0];
    let at = Instant::now();
    let why = unsafe { sheet_apply(&mut *m, name, &mut mesh, &mut cmats, ch.as_ref().map_or(std::ptr::null(), std::ptr::from_ref), CSheetPaint { t: &sheet, of: std::ptr::null(), real: std::ptr::null() }, x.shade, &with, &mut out) };
    time[1] += at.elapsed().as_secs_f64();
    let mut f = x.f.clone();
    let pool = rayon::ThreadPoolBuilder::new().num_threads(threads as usize).build().unwrap();
    let at = Instant::now();
    let r = pool.install(|| relay_art::tex::apply(&mut f, x.high.clone(), x.own, t, x.shade, kept.0));
    time[0] += at.elapsed().as_secs_f64();
    assert_eq!(r.as_ref().err().cloned(), (!why.is_null()).then(|| text(why)), "{what}");
    if r.is_err() { return (0, f) }
    let maps = f.maps.clone().unwrap();
    let mut n = same_maps(what, &maps, &out);
    both::same(what, &f.mesh, &both::take(&mesh));
    assert_eq!(f.mats, texts(&cmats), "{what}");
    if beside { n += same_beside(what, &maps, &out, threads) + maps.others.iter().zip(out.others.get()).map(|(r, k)| same_beside(what, r, k, threads)).sum::<usize>() }
    (n, f)
}
fn whole_way(all: &[Thing], what: &str, plain: bool) {
    let (mut time, mut n, mut calls) = ([[0.; 2]; 4], 0, 0);
    for (i, x) in all.iter().enumerate() {
        for threads in if plain { vec![1, 8] } else { vec![[8, 1][i % 2]] } {
            let mut t = x.t.clone();
            if !plain && i % 3 > 0 { t.sets.clear() }
            if !plain { match i % 8 {
                1 => (t.out, t.lightmap) = (relay_art::tex::Out::Png16, true),
                2 => (t.rough, t.grain) = (true, 0.),
                3 => t.dense = vec![(t.mats[0].0.clone(), 2.5)],
                4 | 5 if x.f.mats.len() > 2 => { let of = |k: usize| relay_art::tex::Set { name: format!("Set{k}"), mats: vec![x.f.mats[k].clone()], size: 128, margin: 3 }; t.sets = vec![of(1), of(2)] }
                6 => t.cage = Some(0.02),
                7 => { t.mats.pop(); }
                _ => {}
            } }
            let (kept, ck) = (relay_art::tex::Kept::default(), unsafe { sheet_kept_new(std::ptr::null_mut()) });
            let at = usize::from(threads == 8);
            let (a, f) = applied(&format!("{} whole", x.name), x, &t, (&kept, ck), threads, &mut time[at], true);
            for m in t.mats.iter_mut().step_by(2) { for l in &mut m.1.layers { if let Some(relay_art::tex::Paint::One(c)) = &mut l.color { c[1] = c[1] * 0.5 + 0.1 } } }
            n += a + applied(&format!("{} another colour", x.name), x, &t, (&kept, ck), threads, &mut time[2 + at], false).0;
            for l in t.mats.iter_mut().filter_map(|m| m.1.layers.last_mut()) { l.height = Some(Field::Edge(0.004)); }
            n += applied(&format!("{} another height", x.name), x, &t, (&kept, ck), threads, &mut time[2 + at], false).0;
            calls += 3;
            if t.sets.is_empty() && !t.rough {
                // And laid out as it is already.
                let y = Thing { name: x.name.clone(), f: Finished { mesh: { let mut m = f.mesh.clone(); if let Some(s) = x.f.mesh.u32s("mat") { m.set_layer("mat", Domain::Face, Data::U32(Arc::new(s.to_vec()))) } m }, maps: None, ..x.f.clone() }, high: x.high.clone(), own: x.own, t: t.clone(), shade: x.shade };
                n += applied(&format!("{} its own uvs", x.name), &y, &Texture { keep: true, ..t.clone() }, (&kept, ck), threads, &mut time[2 + at], false).0;
                calls += 1;
            }
            unsafe { sheet_kept_done(ck) }
        }
    }
    println!("{what}: {calls} calls, {} MB of files the same; first, one thread: Rust {:.2} s, C {:.2} s; eight: {:.2} and {:.2} s; then again, one: {:.2} and {:.2} s; eight: {:.2} and {:.2} s", n >> 20, time[0][0], time[0][1], time[1][0], time[1][1], time[2][0], time[2][1], time[3][0], time[3][1]);
}
#[test]
fn a_whole_set_of_every_stuff_is_the_same() { whole_way(&things(&every_stuff(), "stuffs"), "ready stuffs, the whole way", false); whole_way(&wild_things(7), "coats by lot, the whole way", false) }
#[test]
fn whole_sets_of_recipes_are_the_same() { for file in ["textures.star", "world.star"] { let text = std::fs::read_to_string(format!("recipes/{file}")).unwrap(); whole_way(&things(&text, file), &format!("{file}, the whole way"), true) } }

fn tiles_of(all: &[Thing], seed: u32) -> Vec<relay_art::tex::Tile> {
    use relay_art::tex::{Green, Out, Tile};
    all.iter().flat_map(|x| &x.t.mats).enumerate().map(|(i, m)| Tile { name: m.0.clone(), size: [128, 256, 200][i % 3], metres: [0.5, 2., 0.05][(i + seed as usize) % 3], layers: m.1.layers.clone(), green: Green::Unreal, out: [Out::Glb, Out::Dds][i % 2], span: Default::default() }).collect()
}
#[test]
fn pictures_that_repeat_are_the_same() {
    let (all, wild) = (things(&every_stuff(), "stuffs"), wild_things(3));
    let (mut n, mut time) = (0, [0.; 2]);
    let tiles: Vec<_> = tiles_of(&all, 0).into_iter().chain(tiles_of(&wild, 1)).chain(tiles_of(&wild, 2)).collect();
    for (i, t) in tiles.iter().enumerate() {
        let threads = [8, 1][i % 2];
        let at = Instant::now();
        let r = relay_art::tex::tile(t);
        time[0] += at.elapsed().as_secs_f64();
        // What the parts above find of a square.
        let m = t.metres as f32;
        let mut mesh = Mesh::from_triangles(vec![[0., 0., 0.], [m, 0., 0.], [m, m, 0.], [0., m, 0.]], &[[0, 1, 2], [0, 2, 3]]);
        let uv: Vec<V2> = vec![[0., 0.], [1., 0.], [1., 1.], [0., 0.], [1., 1.], [0., 1.]];
        mesh.set_layer("normal", Domain::Corner, Data::V3(Arc::new(vec![[0., 0., 1.]; 6])));
        let l = uv::Layout { flat: uv.iter().map(|u| u.map(|x| x * m)).collect(), uv, piece: vec![0, 0], said: Default::default() };
        let tangent = vec![[1., 0., 0., 1.]; 6];
        let (faces, _) = bake::raster(&l, t.size as usize, 0);
        let model = bake::Model::new(&mesh, &l, &tangent);
        let fine = m / t.size as f32 > 4e-4;
        // A coat told flat has other fields than its own, and the C tells it so by itself: only the special ones are pointed at.
        let mut layers: Vec<Layer> = t.layers.iter().map(paint::flat_layer).collect();
        if !fine { layers.iter_mut().for_each(Layer::whole) }
        let ask = paint::Ask { model: &model, high: None, faces: &faces, hits: &[], side: t.size as usize, margin: 0, names: vec![t.name.clone()], layers: vec![Some(layers.iter().collect())], over: Vec::new(), shade: None, tile: Some(m), deep: t.out.deep(), worked: Vec::new(), grain: fine.then_some(t.size as f32 / m), last: None };
        let h = host::Host { found: host::found(&ask), ask: &ask, kept: Default::default(), more: Vec::new() };
        let stuffs = host::stuffs(&h);
        let mut k = field::Kept::default();
        let coats: Vec<_> = t.layers.iter().map(|l| field::coat_c(l, &mut k)).collect();
        let ct = CTile { name: k.text(&t.name), size: t.size, metres: t.metres, coats: List::of(&coats), green: 0, out: if t.out == relay_art::tex::Out::Dds { 4 } else { 0 } };
        let mut mem = Mem::new();
        let mut out: CMaps = unsafe { std::mem::zeroed() };
        let at = Instant::now();
        assert!(unsafe { sheet_tile(&mut *mem, &ct, &CWith { stuffs: &stuffs, kept: std::ptr::null_mut(), stop: std::ptr::null(), threads }, &mut out) });
        time[1] += at.elapsed().as_secs_f64();
        n += same_maps(&format!("tile {i} {}", t.name), &r, &out);
    }
    println!("{} tiles, {} MB the same: Rust (all threads) {:.2} s, C (eight and one by turns) {:.2} s", tiles.len(), n >> 20, time[0], time[1]);
}
#[test]
fn how_large_a_picture_is_is_the_same() {
    let r = &mut Rng(5);
    let mut n = [0; 3];
    for (name, m) in models().iter().take(24) {
        for _ in 0..40 {
            let mut m = m.clone();
            let by = 10f32.powf(r.f() * 5. - 3.);
            Arc::make_mut(&mut m.positions).iter_mut().for_each(|p| *p = p.map(|x| x * by));
            let names: Vec<String> = ["Wood", "SM_laced_A", "Coat_laced_gold", "Coat_aabbcc_00FF12", "Coat_aabbcc_00FF1", "a_b_c_d", "x_laced_"].iter().map(|s| s.to_string()).collect();
            let mut t = things_texture();
            (t.size, t.margin, t.auto, t.quick, t.shown) = ([256, 1024, 4096][r.next() as usize % 3], r.next() % 9, r.next() % 3 == 0, (r.next() % 2 == 0).then_some(512), (r.next() % 4 > 0).then_some(1 + r.next() % 2000));
            if r.next() % 2 == 0 { t.margin = (t.size / 256).max(2) }
            if r.next() % 2 == 0 { t.sets = vec![relay_art::tex::Set { name: "A".into(), mats: vec![], size: 1024, margin: r.next() % 8 }] }
            if r.next() % 2 == 0 { t.dense = vec![("Wood".into(), 0.3), ("a_b_c_d".into(), 5.)] }
            let mut k = field::Kept::default();
            let c = sheet_c(&t, &mut k);
            let g = give(&m);
            let mut mem = Mem::new();
            let cn: Vec<_> = names.iter().map(|n| k.text(n)).collect();
            let of = |t: &Texture| (t.size, t.margin, t.auto, t.quick.unwrap_or(0), t.shown.unwrap_or(0), t.sets.iter().map(|s| (s.size, s.margin)).collect::<Vec<_>>());
            let to = |t: &CSheet| (t.size, t.margin, t.is_auto, t.quick, t.shown, t.sets.get().iter().map(|s| (s.size, s.margin)).collect::<Vec<_>>());
            assert_eq!(of(&relay_art::tex::sized(&t, &m)), to(&unsafe { sheet_sized(&c, &g.m) }), "{name}");
            let mut out = c;
            let is = unsafe { sheet_small(&mut *mem, &c, &mut out) };
            assert_eq!(t.small().map(|t| of(&t)), is.then(|| to(&out)), "{name}");
            let is = unsafe { sheet_enough(&mut *mem, &c, &g.m, List::of(&cn), &mut out) };
            let want = t.enough(&m, &names);
            assert_eq!(want.as_ref().map(&of), is.then(|| to(&out)), "{name}");
            n[usize::from(is) + usize::from(want.is_some_and(|t| t.size == 1024))] += 1;
        }
    }
    println!("sizes the same: not smaller {}, 2048 or less {}, 1024 {}", n[0], n[1], n[2]);
}
fn things_texture() -> Texture { static T: OnceLock<Texture> = OnceLock::new(); T.get_or_init(|| things("a = Asset('A')\na.box((1, 1, 1), mat='W')\na.texture({'W': tex.like('oak')}, size=256).done()\n", "one")[0].t.clone()).clone() }

/// What is kept on the disk: read back by another program's worth of memory, in part, and spoilt.
#[test]
fn what_is_kept_on_the_disk_is_the_same() {
    let dir = std::path::PathBuf::from(format!("{}/target/against/paint-shelf-{}", env!("CARGO_MANIFEST_DIR"), std::process::id()));
    let _ = std::fs::remove_dir_all(&dir);
    let name = std::ffi::CString::new(dir.to_str().unwrap()).unwrap();
    let mut time = [0.; 2];
    let files = || -> Vec<std::path::PathBuf> { std::fs::read_dir(&dir).into_iter().flatten().flatten().flat_map(|d| std::fs::read_dir(d.path()).unwrap().flatten().map(|e| e.path()).collect::<Vec<_>>()).collect() };
    let kinds = || { let mut n = std::collections::BTreeMap::new(); for f in files() { *n.entry(f.parent().unwrap().file_name().unwrap().to_str().unwrap().to_string()).or_insert(0) += 1 } n };
    let mut r = Rng(3);
    let (mut spoilt, mut n) = (0, 0);
    for (i, x) in wild_things(9).iter().chain(&things(&every_stuff(), "stuffs")).enumerate().filter(|x| x.0 % 3 == 0) {
        let mut shelf = CShelf { dir: name.as_ptr(), worth: 0., cap: 1 << 32, since: 0 };
        let mut run = |what: &str, t: &Texture| -> usize {
            let kept = (relay_art::tex::Kept::default(), unsafe { sheet_kept_new(&mut shelf) });
            let a = applied(&format!("{} {what}", x.name), x, t, (&kept.0, kept.1), 8, &mut time, false).0;
            unsafe { sheet_kept_done(kept.1) };
            a
        };
        n += run("written down", &x.t);
        assert!(["baked", "maps", "painted", "probes"].iter().all(|k| kinds().contains_key(*k)), "{:?}", kinds());
        let had = files().len();
        n += run("read back", &x.t);
        assert_eq!(files().len(), had, "it was made again");
        // Without the pictures themselves, which are painted again from what else there is; then in another colour.
        std::fs::remove_dir_all(dir.join("maps")).unwrap();
        n += run("from its bake", &x.t);
        let mut t = x.t.clone();
        for m in t.mats.iter_mut().step_by(2) { for l in &mut m.1.layers { if let Some(relay_art::tex::Paint::One(c)) = &mut l.color { c[1] = c[1] * 0.5 + 0.1 } } }
        n += run("another colour from the disk", &t);
        // Every file cut, bent, emptied, or another in its place.
        for f in files() {
            let mut b = std::fs::read(&f).unwrap();
            let at = r.next() as usize % b.len();
            match r.next() % 5 { 0 => b.truncate(at), 1 => b.clear(), 2 => b.extend([0; 7]), 3 => b = std::fs::read(&files()[0]).unwrap().into_iter().rev().collect(), _ => b[at] ^= 1 << (r.next() % 8) }
            std::fs::write(&f, &b).unwrap();
            spoilt += 1;
        }
        n += run("over spoilt files", &x.t) + run("and read once more", &x.t);
        std::fs::remove_dir_all(&dir).unwrap();
        let _ = i;
    }
    println!("from the disk: {} MB the same, {spoilt} spoilt files passed over", n >> 20);
}

// ---- pictures of painted models
#[repr(C)] #[derive(Clone, Copy)] struct CEye { turn: f32, tilt: f32, zoom: f32, is_at: bool, at: V3 }
#[repr(C)] #[derive(Clone, Copy)] struct CShotStuff { is: bool, color: [f64; 3], glow: [f64; 3], rough: f64, metal: f64, power: f64, sheer: f64, glass: f64, cut: f64 }
#[repr(C)] struct CShotOf { mesh: *const CMesh, mats: List<*const c_char>, maps: *const CMaps, stuffs: List<CShotStuff> }
#[repr(C)] #[derive(Clone, Copy)] struct CPane { view: *const c_char, flat: bool, across: f32, up: f32, area: [u32; 4] }
#[repr(C)] struct CPicture { wide: u32, high: u32, rgba: List<u8>, panes: List<CPane> }
extern "C" {
    fn shot_lit(m: *mut Mem, f: *const CShotOf, show: u32, views: u32, size: u32, eye: CEye, threads: u32, out: *mut CPicture) -> *const c_char;
    fn shot_maps(m: *mut Mem, maps: *const CMaps, show: u32, size: u32, threads: u32, out: *mut CPicture) -> *const c_char;
    fn shot_layout(m: *mut Mem, f: *const CShotOf, size: u32, threads: u32, out: *mut CPicture) -> *const c_char;
    fn shot_slab(m: *mut Mem, metres: f32) -> CMesh;
}
/// The Rust's own pictures, as the C has a model's.
fn maps_c(r: &relay_art::tex::Maps, k: &mut field::Kept) -> CMaps {
    let mut c: CMaps = unsafe { std::mem::zeroed() };
    (c.size, c.material) = (r.size, k.text(&r.material));
    let files = k.list(r.files.iter().map(|f| CPic { is: f.0 as u32, png: List::of(&f.1[..]) }).collect::<Vec<_>>());
    c.files = List { p: files.p, n: files.n, cap: files.cap };
    let others: Vec<CMaps> = r.others.iter().map(|m| maps_c(m, k)).collect();
    let others = k.list(others);
    c.others = List { p: others.p, n: others.n, cap: others.cap };
    c
}
fn same_picture(what: &str, r: Result<relay_art::view::Sheet, String>, f: impl FnOnce(*mut Mem, *mut CPicture) -> *const c_char) -> usize {
    let (mut m, mut out): (_, CPicture) = (Mem::new(), unsafe { std::mem::zeroed() });
    let why = f(&mut *m, &mut out);
    let r = match r { Ok(r) => r, Err(e) => { assert!(!why.is_null(), "{what}: {e}"); assert_eq!(text(why), e); return 0 } };
    assert!(why.is_null(), "{what}: {}", text(why));
    assert_eq!((r.width, r.height), (out.wide, out.high), "{what}");
    if let Some(i) = r.rgba.iter().zip(out.rgba.get()).position(|(a, b)| a != b) {
        let n = r.rgba.iter().zip(out.rgba.get()).filter(|(a, b)| a != b).count();
        panic!("{what}: {n} of {} apart, the first at {}, {}: {} {}", r.rgba.len(), i / 4 % r.width as usize, i / 4 / r.width as usize, r.rgba[i], out.rgba.get()[i])
    }
    let panes: Vec<_> = r.panes.iter().map(|p| (p.view.clone(), p.across.map(b), p.up.map(b), p.area)).collect();
    assert_eq!(panes, out.panes.get().iter().map(|p| (text(p.view), p.flat.then_some(b(p.across)), p.flat.then_some(b(p.up)), p.area)).collect::<Vec<_>>(), "{what}");
    r.rgba.len()
}
#[test]
fn pictures_of_models_are_the_same() {
    use relay_art::tex::{shot, stuff::Stuff};
    use relay_art::view::Views;
    use shot::Show;
    const SHOWS: [Show; 14] = [Show::Textured, Show::Clay, Show::Checker, Show::Uv, Show::Maps, Show::Color, Show::Normal, Show::Orm, Show::Ao, Show::Rough, Show::Metal, Show::Height, Show::Edge, Show::Glow];
    const VIEWS: [Views; 5] = [Views::Sheet, Views::Front, Views::Side, Views::Top, Views::Solid];
    let mut r = Rng(5);
    let (mut n, mut time, mut many) = (0, [0.; 2], 0);
    let all: Vec<Thing> = things(&every_stuff(), "stuffs").into_iter().chain(wild_things(11)).chain(wild_things(12)).chain(things(&std::fs::read_to_string("recipes/textures.star").unwrap(), "textures.star").into_iter().take(3)).collect();
    for (i, x) in all.iter().enumerate() {
        let mut t = x.t.clone();
        for m in &mut t.mats { if (r.next() % (3)) == 0 { if let Some(l) = m.1.layers.last_mut() { l.alpha = Some(Field::Ao(0.05)) } } }
        if i % 3 == 1 { t.mats.pop(); }
        if i % 4 == 2 && x.f.mats.len() > 2 { t.sets = (1..3).map(|k| relay_art::tex::Set { name: format!("Set{k}"), mats: vec![x.f.mats[k].clone()], size: 100, margin: 3 }).collect() }
        t.size = t.size.min(1024);
        let mut f = x.f.clone();
        if i % 7 != 6 { relay_art::tex::apply(&mut f, x.high.clone(), x.own, &t, x.shade, &relay_art::tex::Kept::default()).unwrap(); }
        // What some of them are said to be: glass, gauze, a lamp, or no more than a colour.
        let stuffs: Vec<Stuff> = f.mats.iter().filter_map(|m| ((r.next() % (3)) > 0).then(|| {
            let mut s = Stuff::like(["glass", "veil", "lamp", "steel", "ember", "foliage"][(r.next() % (6)) as usize]).unwrap_or_default();
            s.name = m.clone();
            if (r.next() % (4)) == 0 { s.cut = Some(0.3) }
            s
        })).collect();
        let told: Vec<CShotStuff> = f.mats.iter().map(|m| stuffs.iter().find(|s| s.name == *m).map_or(CShotStuff { is: false, color: [0.; 3], glow: [0.; 3], rough: 0., metal: 0., power: 0., sheer: 0., glass: 0., cut: 0. }, |s| {
            let g = s.guess();
            CShotStuff { is: true, color: g.0, glow: s.glow.unwrap_or_default(), rough: g.1, metal: g.2, power: s.power.unwrap_or(1.), sheer: s.sheer, glass: s.glass, cut: s.cut.unwrap_or(0.5) }
        })).collect();
        let mut k = field::Kept::default();
        let names: Vec<_> = f.mats.iter().map(|n| k.text(n)).collect();
        let maps = f.maps.as_ref().map(|m| maps_c(m, &mut k));
        let g = give(&f.mesh);
        let of = CShotOf { mesh: &g.m, mats: List::of(&names), maps: maps.as_ref().map_or(std::ptr::null(), std::ptr::from_ref), stuffs: List::of(&told) };
        for j in 0..5usize {
            let (show, views, size) = (if j < 3 { 0 } else { j - 2 }, (i + j) % 5, [200, 131, 60][j % 3]);
            let threads = [8, 1][j % 2];
            let mut e = shot::Eye { turn: (r.next() % (360)) as f32, tilt: (r.next() % (200)) as f32 - 100., zoom: [1., 3., 0.][j % 3], at: None };
            if j == 2 { e.at = Some(f.mesh.positions[(r.next() % (f.mesh.positions.len() as u32)) as usize]) }
            let ce = CEye { turn: e.turn, tilt: e.tilt, zoom: e.zoom, is_at: e.at.is_some(), at: e.at.unwrap_or_default() };
            let pool = rayon::ThreadPoolBuilder::new().num_threads(threads).build().unwrap();
            let at = Instant::now();
            let want = pool.install(|| shot::lit(&f, &stuffs, SHOWS[show], VIEWS[views], size, e));
            time[0] += at.elapsed().as_secs_f64();
            n += same_picture(&format!("{} lit {j}", x.name), Ok(want), |m, out| { let at = Instant::now(); let why = unsafe { shot_lit(m, &of, show as u32, views as u32, size, ce, threads as u32, out) }; time[1] += at.elapsed().as_secs_f64(); why });
            many += 1;
        }
        if let (Some(m), Some(c)) = (&f.maps, &maps) {
            for show in 4..14 { for size in [90, 700] { n += same_picture(&format!("{} maps {show}", x.name), shot::maps(m, SHOWS[show], size), |m, out| unsafe { shot_maps(m, c, show as u32, size, 8, out) }); many += 1 } }
        }
        if f.mesh.v2s("uv").is_some() { for size in [50, 640] { n += same_picture(&format!("{} layout", x.name), Ok(shot::layout(&f, size)), |m, out| unsafe { shot_layout(m, &of, size, 8, out) }); many += 1 } }
        if let Some(m) = f.maps.as_ref().filter(|_| i < 2) {
            let mut own = Mem::new();
            both::same("slab", &shot::slab(m, 0.7).mesh, &both::take(&unsafe { shot_slab(&mut *own, 0.7) }));
        }
    }
    println!("{many} pictures of {} models, {} MB the same; lit: Rust {:.2} s, C {:.2} s", all.len(), n >> 20, time[0], time[1]);
}

#[repr(C)] struct CRules { name: *const c_char, texels: [f32; 2], texture_max: u32, texture_mb: f32 }
#[repr(C)] #[derive(Clone, Copy)] struct CFinding { check: *const c_char, error: bool, message: *const c_char, fix: *const c_char }
#[repr(C)] struct CTold { of: *const u8, told: extern "C" fn(*const u8, *const c_char) -> bool, color: extern "C" fn(*const u8, *const c_char) -> V3 }
extern "C" {
    fn mats_check(m: *mut Mem, maps: *const CMaps, rules: *const CRules, tile: bool, told: CTold) -> List<CFinding>;
    fn mats_check_file(m: *mut Mem, glb: *const u8, n: usize, rules: *const CRules) -> List<CFinding>;
}
extern "C" fn is_told(_: *const u8, n: *const c_char) -> bool { text(n).ends_with('t') }
extern "C" fn its_color(_: *const u8, n: *const c_char) -> V3 { relay_art::render::material::by_name(&text(n)).color }
#[test]
fn checks_of_pictures_are_the_same() {
    use relay_art::check::{Finding, Severity};
    use relay_art::tex::check;
    let base = relay_art::tex::tile(&relay_art::tex::Tile { name: "Oak".into(), size: 16, metres: 1., layers: Vec::new(), green: relay_art::tex::Green::Unreal, out: relay_art::tex::Out::Glb, span: Default::default() });
    let mut rules = relay_art::check::Config::default().defaults;
    let mut r = Rng(8);
    let r = &mut r;
    let hold = |what: &str, want: &[Finding], c: &List<CFinding>| -> usize {
        let want: Vec<_> = want.iter().map(|f| (f.check.to_string(), matches!(f.severity, Severity::Error), f.message.clone(), f.fix.clone())).collect();
        for (a, f) in want.iter().zip(c.get()) { assert_eq!(*a, (text(f.check), f.error, text(f.message), text(f.fix)), "{what}") }
        assert_eq!(want.len(), c.n, "{what}");
        want.len()
    };
    let mut n = 0;
    let names = ["Oak_wood", "Glass", "\u{212a}nit wool", "Brass", "Lace_a", "RustyIron", "Sock", "Thing", "Boot", "Steelwood", "Bread\u{e9}", "Lamplight", ""];
    let lot = |r: &mut Rng| -> f32 { match r.next() % 8 { 0 => 0., 1 => 1., 2 => f32::from_bits(r.next() << 6), 3 => 1234567.9, 4 => 1e-7 * r.f(), 5 => (r.f() * 100.).round() / 100., 6 => r.f() * 4000., _ => r.f() } };
    for i in 0..4000 {
        rules.name = ["prop", "hero"][i % 2].into();
        rules.texels = [lot(r), lot(r)];
        rules.texture_max = [512, 2048, 4096][i % 3];
        rules.texture_mb = lot(r);
        let mut one = |r: &mut Rng| {
            let mut m = base.clone();
            m.size = 1 << (r.next() % 14);
            m.material = names[(r.next() % 13) as usize].into();
            let s = &mut m.said;
            (s.overlaps, s.outside, s.coverage) = ((r.next() % 40000) as usize >> (r.next() % 12), (r.next() % 3) as usize, lot(r));
            s.unpainted = (0..r.next() % 5).map(|_| names[(r.next() % 13) as usize].to_string()).collect();
            (s.px_per_m, s.dark, s.mean, s.light, s.worst_stretch, s.memory_mb) = (lot(r), lot(r), lot(r), lot(r), lot(r), lot(r));
            if r.next() % 2 == 0 { (s.missed, s.cage) = (Some(lot(r)), Some(lot(r))) }
            m
        };
        let mut m = one(r);
        m.others = (0..(r.next() % 4) as usize).map(|_| one(r).into()).collect();
        let mut k = field::Kept::default();
        fn said_c(r: &relay_art::tex::Maps, c: &mut CMaps, k: &mut field::Kept) {
            let s = &r.said;
            let left: Vec<_> = s.unpainted.iter().map(|n| k.text(n)).collect();
            let left = k.list(left);
            (c.said.overlaps, c.said.outside, c.said.coverage, c.said.px_per_m, c.said.dark, c.said.mean, c.said.light, c.said.worst_stretch, c.said.memory_mb) = (s.overlaps, s.outside, s.coverage, s.px_per_m, s.dark, s.mean, s.light, s.worst_stretch, s.memory_mb);
            (c.said.has_high, c.said.missed, c.said.cage, c.said.unpainted) = (s.missed.is_some(), s.missed.unwrap_or(0.), s.cage.unwrap_or(0.), List { p: left.p, n: left.n, cap: left.cap });
            for (i, o) in r.others.iter().enumerate() { said_c(o, unsafe { &mut *c.others.p.add(i) }, k) }
        }
        let mut c = maps_c(&m, &mut k);
        said_c(&m, &mut c, &mut k);
        let cr = CRules { name: k.text(&rules.name), texels: rules.texels, texture_max: rules.texture_max, texture_mb: rules.texture_mb };
        let mut mem = Mem::new();
        n += hold(&format!("{i}"), &check::check(&m, &rules, i % 5 == 0, &|n| n.ends_with('t')), &unsafe { mats_check(&mut *mem, &c, &cr, i % 5 == 0, CTold { of: std::ptr::null(), told: is_told, color: its_color }) });
        // A file: pictures of any size, and now and then a spoilt one.
        let (mut bin, mut views, mut images) = (Vec::new(), Vec::new(), Vec::new());
        for j in 0..r.next() % 5 {
            let (w, h) = ([256u32, 1024, 300, 8192, 0][(r.next() % 5) as usize], [512u32, 2048, 77][(r.next() % 3) as usize]);
            let mut b = if r.next() % 2 == 0 { let mut b = b"\x89PNG\r\n\x1a\n\0\0\0\rIHDR".to_vec(); b.extend(w.to_be_bytes()); b.extend(h.to_be_bytes()); b } else { vec![0xff, 0xd8, 0xff, 0xe0, 0, 4, 1, 2, 0xff, [0xc0, 0xc2, 0xc4][(r.next() % 3) as usize], 0, 11, 8, (h >> 8) as u8, h as u8, (w >> 8) as u8, w as u8] };
            if r.next() % 6 == 0 { b.truncate(b.len() - 3) }
            views.push(serde_json::json!({ "byteOffset": bin.len(), "byteLength": b.len() + if r.next() % 12 == 0 { 9000 } else { 0 } }));
            let mut im = serde_json::json!({ "bufferView": if r.next() % 9 == 0 { 40 } else { j } });
            if r.next() % 2 == 0 { im["name"] = "T_Oak \"\u{e9}".into() }
            images.push(im);
            bin.extend(b);
        }
        let doc = serde_json::json!({ "images": images, "bufferViews": views }).to_string();
        let mut glb = [&[0u8; 12][..], &(doc.len() as u32).to_le_bytes(), &[0; 4], doc.as_bytes(), &[0; 8], &bin].concat();
        if i % 6 == 0 { let n = glb.len(); glb.truncate((r.next() as usize) % (n + 1)) } else if i % 6 == 1 { let at = r.next() as usize % glb.len(); glb[at] = r.next() as u8 }
        n += hold(&format!("file {i}"), &check::check_file(&glb, &rules), &unsafe { mats_check_file(&mut *mem, glb.as_ptr(), glb.len(), &cr) });
    }
    println!("{n} findings the same");
}

/// How long whole ways take, each by turns and several times: the least of each. `MANY` rounds, `ONLY` c or rust.
#[test]
#[ignore = "a reading of time"]
fn speed_of_small_models() {
    let rounds: usize = std::env::var("MANY").map_or(7, |m| m.parse().unwrap());
    let late = std::env::var("LATE").is_ok();       // the C goes second in the first round
    let only = std::env::var("ONLY").unwrap_or_default();
    for (what, all) in [("ready stuffs", things(&every_stuff(), "stuffs")), ("coats by lot", wild_things(7))] {
        for threads in std::env::var("THREADS").map_or(vec![1u32, 8], |t| t.split(',').map(|t| t.parse().unwrap()).collect()) {
            let (mut sum, mut once, mut worst) = ([0.; 2], [0.; 2], (0., String::new()));
            let pool = rayon::ThreadPoolBuilder::new().num_threads(threads as usize).build().unwrap();
            for x in &all {
                let hosts = hosts(x, &x.t);
                let first = leak(host::Host { found: host::found(hosts[0].ask), ask: hosts[0].ask, kept: Default::default(), more: hosts });
                let t = leak(x.t.clone());
                let k = leak(std::cell::RefCell::new(field::Kept::default()));
                let sheet = sheet_c(t, &mut k.borrow_mut());
                let stuffs = host::stuffs(first);
                let (g, h) = (give(&x.f.mesh), x.high.as_ref().map(|h| give(&h.0)));
                let names = |n: &[String]| -> Vec<*const c_char> { n.iter().map(|n| k.borrow_mut().text(n)).collect() };
                let (mats, high, name) = (names(&x.f.mats), x.high.as_ref().map_or(Vec::new(), |h| names(&h.1)), names(&[x.f.name.clone()])[0]);
                let ch = h.as_ref().map(|h| CSheetHigh { mesh: &h.m, names: List::of(&high), own: x.own, later: std::ptr::null() });
                let (mut least, before) = ([f64::MAX; 2], once);
                for round in 0..rounds { for who in if round % 2 == usize::from(late) { [1, 0] } else { [0, 1] } {
                    if who == 0 && only != "c" {
                        let (mut f, kept, high) = (x.f.clone(), relay_art::tex::Kept::default(), x.high.clone());
                        let at = Instant::now();
                        pool.install(|| relay_art::tex::apply(&mut f, high, x.own, t, x.shade, &kept)).unwrap();
                        let took = at.elapsed().as_secs_f64(); if round == 0 { once[0] += took } least[0] = took.min(least[0]);
                    }
                    if who == 1 && only != "rust" {
                        let kept = unsafe { sheet_kept_new(std::ptr::null_mut()) };
                        let with = CWith { stuffs: &stuffs, kept, stop: std::ptr::null(), threads };
                        let mut m = Mem::new();
                        let (mut mesh, mut cmats) = (unsafe { both::c::mesh_copy(&mut *m, &g.m) }, List::of(&mats));
                        let mut out: CMaps = unsafe { std::mem::zeroed() };
                        let at = Instant::now();
                        let why = unsafe { sheet_apply(&mut *m, name, &mut mesh, &mut cmats, ch.as_ref().map_or(std::ptr::null(), std::ptr::from_ref), CSheetPaint { t: &sheet, of: std::ptr::null(), real: std::ptr::null() }, x.shade, &with, &mut out) };
                        let took = at.elapsed().as_secs_f64(); if round == 0 { once[1] += took } least[1] = took.min(least[1]);
                        assert!(why.is_null());
                        drop(m);
                        unsafe { sheet_kept_done(kept) }
                    }
                } }
                if std::env::var("EACH").is_ok() { println!("  {}: first Rust {:.0}, C {:.0} ms; least {:.0} and {:.0}", x.name, (once[0] - before[0]) * 1e3, (once[1] - before[1]) * 1e3, least[0] * 1e3, least[1] * 1e3) }
                (0..2).for_each(|k| sum[k] += least[k]);
                if least[1] / least[0] > worst.0 { worst = (least[1] / least[0], format!("{} {:.0} against {:.0} ms", x.name, least[1] * 1e3, least[0] * 1e3)) }
            }
            println!("{what}, {} models, {threads} threads, the least of {rounds}: Rust {:.0} ms, C {:.0} ms; the worst of them {:.2}: {}; the first round Rust {:.0} ms, C {:.0} ms", all.len(), sum[0] * 1e3, sum[1] * 1e3, worst.0, worst.1, once[0] * 1e3, once[1] * 1e3);
        }
    }
}
