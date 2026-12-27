//! The machinery of the textures in C (`c/paint`) beside the Rust it was written from: the same arguments to both, and every bit of what
//! comes back compared. `c/against.sh paint --ignored --nocapture` also measures how fast each is.
#![allow(clippy::too_many_arguments, dead_code)]

#[path = "c_mesh/both.rs"]
mod both;
#[path = "c_paint/field.rs"]
mod field;

use both::c::{CMesh, List, Mem};
use both::{give, Rng};
use rayon::prelude::*;
use relay_art::engine::Engine;
use relay_art::tex::field::Field;
use relay_art::tex::{bake, pack, uv};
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
    fn pack_shape(m: *mut Mem, at: List<V2>, dense: f32) -> CShape;
    fn bake_tangents(m: *mut Mem, mesh: *const CMesh, uv: List<V2>) -> List<[f32; 4]>;
    fn bake_raster(m: *mut Mem, l: *const CLayout, side: usize, ring: usize, threads: u32, twice: *mut usize) -> List<u32>;
    fn bake_model(m: *mut Mem, mesh: *const CMesh, l: *const CLayout, tangent: List<[f32; 4]>) -> CModel;
    fn bake_high(m: *mut Mem, mesh: *const CMesh, own: u32, low: *const CMesh, cage: f32, threads: u32) -> *mut u8;
    fn bake_cage(h: *const u8) -> f32;
    fn bake_high_bytes(h: *const u8) -> usize;
    fn bake_under(m: *mut Mem, model: *const CModel, h: *const u8, faces: List<u32>, side: usize, threads: u32, missed: *mut f32) -> List<CUnder>;
    fn bake_probes(m: *mut Mem, model: *const CModel, h: *const u8, wanted: List<field::CField>, side: usize, threads: u32) -> List<field::CProbe>;
    fn pack_up(m: *mut Mem, shapes: List<CShape>, size: u32, margin: u32, threads: u32) -> CPacked;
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
        let y: Vec<CShape> = at.iter().zip(&dense).map(|(a, d)| unsafe { pack_shape(&mut *mem, List::of(a), *d) }).collect();
        for (x, y) in x.iter().zip(&y) {
            assert_eq!(bits(&x.tris.concat()), bits(y.tris.get()));
            assert_eq!((bits(&[x.middle, x.turn, x.size]), b(x.area)), (bits(&[y.middle, y.turn, y.size]), b(y.area)));
        }
        let (size, margin) = ([64, 200, 256, 512, 1024, 4096][r.next() as usize % 6], r.next() % 17);
        let p = pack::pack(&x, size, margin);
        let q = unsafe { pack_up(&mut *mem, List::of(&y), size, margin, 1 + 7 * (round as u32 % 2)) };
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
        let y = unsafe { bake_under(&mut *mem, &cm, ch, List::of(&faces), side, threads, &mut miss) };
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
