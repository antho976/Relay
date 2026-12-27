//! `c/mesh` beside `relay-mesh`: the same mesh to both, and each bit of what they say. The trees are held against each other whole,
//! node by node, by what `{:?}` writes of them: the shapes here have the Rust's own names.

use relay_mesh::bvh::{self, Bvh};
use relay_mesh::math::{Xf, V3};
use relay_mesh::{Data, Domain, Edges, EdgeKind, Layer, Mesh, Report, Winding};
use std::ffi::{c_char, c_void, CStr, CString};
use std::sync::Arc;

pub mod c {
    use super::*;

    #[repr(C)]
    pub struct List<T> { pub p: *mut T, pub n: usize, pub cap: usize }
    impl<T> Clone for List<T> { fn clone(&self) -> Self { *self } }
    impl<T> Copy for List<T> {}
    impl<T: Clone> List<T> {
        pub fn of(v: &[T]) -> List<T> { List { p: v.as_ptr().cast_mut(), n: v.len(), cap: v.len() } }
        pub fn get(&self) -> &[T] { if self.n == 0 { &[] } else { unsafe { std::slice::from_raw_parts(self.p, self.n) } } }
    }
    impl<T: Clone + std::fmt::Debug> std::fmt::Debug for List<T> { fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result { self.get().fmt(f) } }

    /// The memory of one call, let go with it.
    #[repr(C, align(16))]
    pub struct Mem([u64; 16]);
    impl Mem { pub fn new() -> Box<Mem> { let mut m = Box::new(Mem([0; 16])); unsafe { mem_open(&mut *m) }; m } }
    impl Drop for Mem { fn drop(&mut self) { unsafe { mem_close(self) } } }

    #[repr(C)] #[derive(Clone, Copy)]
    pub struct CData { pub kind: u32, pub list: List<u32> }
    #[repr(C)] #[derive(Clone, Copy)]
    pub struct CLayer { pub name: *const c_char, pub by: u32, pub data: CData }
    #[repr(C)] #[derive(Clone, Copy)]
    pub struct CMesh { pub at: List<V3>, pub from: List<u32>, pub corners: List<u32>, pub layers: List<CLayer> }

    #[repr(C)] #[derive(Debug, Clone, Copy)]
    pub struct Node { pub lo: V3, pub hi: V3, pub first: u32, pub count: u32, pub right: u32 }
    #[repr(C)] #[derive(Debug, Clone, Copy)]
    pub struct Bvh { pub nodes: List<Node>, pub order: List<u32>, pub tris: List<[V3; 3]> }
    #[repr(C, align(16))] #[derive(Debug, Clone, Copy)]
    pub struct Node4 { pub lo: [[f32; 4]; 3], pub hi: [[f32; 4]; 3], pub child: [u32; 4] }
    #[repr(C, align(16))] #[derive(Debug, Clone, Copy)]
    pub struct Tri4 { pub corner: [[f32; 4]; 3], pub edges: [[[f32; 4]; 3]; 2], pub ids: [u32; 4] }
    #[repr(C)] #[derive(Debug, Clone, Copy)]
    pub struct Wide { pub nodes: List<Node4>, pub leaves: List<Tri4> }
    #[repr(C)] #[derive(Debug, Clone, Copy)]
    pub struct Boxes { pub nodes: List<Node4> }
    pub mod wind {
        use super::*;
        #[repr(C)] #[derive(Debug, Clone, Copy)]
        pub struct Node { pub at: V3, pub far2: f32, pub way: V3, pub turn: [V3; 3], pub first: u32, pub count: u32 }
        #[repr(C)] #[derive(Debug, Clone, Copy)]
        pub struct Winding { pub nodes: List<Node>, pub tris: List<[V3; 3]> }
    }
    pub mod moving {
        use super::*;
        #[repr(C)] #[derive(Debug, Clone, Copy)]
        pub struct Boxes { pub lo: [[f32; 4]; 3], pub hi: [[f32; 4]; 3] }
        #[repr(C)] #[derive(Debug, Clone, Copy)]
        pub struct Corners(pub [[[f32; 4]; 3]; 3]);
        #[repr(C)] #[derive(Debug, Clone, Copy)]
        pub struct Moving { pub steps: usize, pub child: List<[u32; 4]>, pub boxes: List<Boxes>, pub leaves: List<Corners>, pub ids: List<[u32; 4]>, pub place: List<u32> }
    }
    #[repr(C)] #[derive(Debug, Clone, Copy, Default, PartialEq)]
    pub struct Hit { pub t: f32, pub tri: u32 }
    #[repr(C)] #[derive(Debug, Clone, Copy, Default, PartialEq)]
    pub struct Met { pub t: f32, pub u: f32, pub v: f32, pub tri: u32 }
    #[repr(C)] #[derive(Debug, Clone, Copy, Default, PartialEq)]
    pub struct Near { pub d: f32, pub at: V3, pub tri: u32 }
    #[repr(C)] #[derive(Debug, Clone, Copy, Default, PartialEq)]
    pub struct Box3 { pub lo: V3, pub hi: V3 }
    #[repr(C)] #[derive(Clone, Copy)]
    pub struct EdgeMap { pub ends: List<[u32; 2]>, pub start: List<u32>, pub corners: List<u32>, pub corner_face: List<u32>, pub corner_edge: List<u32> }
    #[repr(C)] #[derive(Debug, Clone, Copy)]
    pub struct CReport { pub points: usize, pub faces: usize, pub tris: usize, pub edges: usize, pub open: usize, pub crowded: usize, pub flipped: usize, pub flat: usize, pub shells: usize, pub inside_out: usize, pub genus: i64, pub volume: f64, pub area: f64, pub lo: V3, pub hi: V3, pub leak: V3, pub closed: bool, pub leaks: bool }

    pub type Sees = extern "C" fn(*mut c_void, *const Met) -> bool;
    extern "C" {
        fn mem_open(m: *mut Mem);
        fn mem_close(m: *mut Mem);
        pub fn mesh_wrong(m: *const CMesh) -> *const c_char;
        pub fn mesh_copy(mem: *mut Mem, m: *const CMesh) -> CMesh;
        pub fn mesh_set(mem: *mut Mem, m: *mut CMesh, name: *const c_char, by: u32, d: *const CData) -> bool;
        pub fn mesh_add(mem: *mut Mem, m: *mut CMesh, more: *const CMesh);
        pub fn mesh_move(mem: *mut Mem, m: *mut CMesh, by: *const [[f64; 4]; 3]);
        pub fn mesh_flip(mem: *mut Mem, m: *mut CMesh);
        pub fn mesh_bytes(m: *const CMesh) -> usize;
        pub fn mesh_keep(mem: *mut Mem, m: *const CMesh, keep: List<u8>) -> CMesh;
        pub fn mesh_weld(mem: *mut Mem, m: *const CMesh, dist: f32, threads: u32) -> CMesh;
        pub fn mesh_compact(mem: *mut Mem, m: *const CMesh) -> CMesh;
        pub fn mesh_triangulate(mem: *mut Mem, m: *const CMesh) -> CMesh;
        pub fn mesh_polygon(mem: *mut Mem, at: List<[f64; 2]>, holes: List<u32>) -> List<[u32; 3]>;
        pub fn loop_area2(at: List<[f64; 2]>) -> f64;
        pub fn edges_of(mem: *mut Mem, m: *const CMesh, threads: u32) -> EdgeMap;
        pub fn edge_kind(e: *const EdgeMap, m: *const CMesh, i: usize) -> u32;
        pub fn edge_twins(e: *const EdgeMap, i: usize, out: *mut [u32; 2]) -> bool;
        pub fn mesh_report(m: *const CMesh, threads: u32) -> CReport;
        pub fn mesh_report_with(m: *const CMesh, e: *const EdgeMap, threads: u32) -> CReport;
        pub fn mesh_tri3s(mem: *mut Mem, at: List<V3>, corners: List<u32>) -> List<[V3; 3]>;
        pub fn bvh_new(mem: *mut Mem, tris: List<[V3; 3]>, threads: u32) -> Bvh;
        pub fn bvh_moved(b: *mut Bvh, to: List<[V3; 3]>);
        pub fn bvh_box(b: *const Bvh) -> Box3;
        pub fn bvh_bytes(b: *const Bvh) -> usize;
        pub fn bvh_ray(b: *const Bvh, o: V3f, d: V3f, far: f32, out: *mut Hit) -> bool;
        pub fn bvh_meets(b: *const Bvh, o: V3f, d: V3f, far: f32) -> bool;
        pub fn bvh_between(b: *const Bvh, o: V3f, d: V3f, out: *mut Hit) -> bool;
        pub fn bvh_nearest(b: *const Bvh, p: V3f, far: f32, out: *mut Near) -> bool;
        pub fn bvh_wide(mem: *mut Mem, b: *const Bvh, threads: u32) -> Wide;
        pub fn wide_ray(w: *const Wide, o: V3f, d: V3f, far: f32, out: *mut Hit) -> bool;
        pub fn wide_first(w: *const Wide, under: u32, o: V3f, d: V3f, far: f32, sees: Sees, of: *mut c_void, out: *mut Met) -> bool;
        pub fn wide_passes(w: *const Wide, under: u32, o: V3f, d: V3f, far: f32, lets: Sees, of: *mut c_void) -> bool;
        pub fn wide_under(w: *const Wide, node: u32, out: *mut [u32; 4], boxes: *mut [Box3; 4]) -> i32;
        pub fn wide_box(w: *const Wide, out: *mut Box3) -> bool;
        pub fn wide_fan(mem: *mut Mem, w: *const Wide, o: V3f, up: V3f, dirs: *const V3, n: usize, reach: f32, most: usize, near: *mut List<u32>, out: *mut [f32; 16]) -> bool;
        pub fn wide_bytes(w: *const Wide) -> usize;
        pub fn boxes_new(mem: *mut Mem, of: List<Box3>, threads: u32) -> Boxes;
        pub fn boxes_walk(b: *const Boxes, o: V3f, d: V3f, far: f32, met: extern "C" fn(*mut c_void, u32, f32) -> f32, of: *mut c_void);
        pub fn moving_new(mem: *mut Mem, at: List<[V3; 3]>, many: usize, threads: u32, out: *mut moving::Moving) -> bool;
        pub fn moving_tri(m: *const moving::Moving, tri: u32, when: f32) -> T3;
        pub fn moving_first(m: *const moving::Moving, o: V3f, d: V3f, far: f32, when: f32, sees: Sees, of: *mut c_void, out: *mut Met) -> bool;
        pub fn moving_passes(m: *const moving::Moving, o: V3f, d: V3f, far: f32, when: f32, lets: Sees, of: *mut c_void) -> bool;
        pub fn moving_box(m: *const moving::Moving, out: *mut Box3) -> bool;
        pub fn winding_new(mem: *mut Mem, tris: List<[V3; 3]>, threads: u32) -> wind::Winding;
        pub fn winding_of(mem: *mut Mem, m: *const CMesh, threads: u32) -> wind::Winding;
        pub fn tris_select(t: List<[V3; 3]>, axis: i32, k: usize);
        pub fn winding_at(w: *const wind::Winding, p: V3f) -> f32;
    }
    /// Three floats handed over by value, as a C struct of them is.
    #[repr(C)] #[derive(Clone, Copy)]
    pub struct V3f(pub V3);
    #[repr(C)] #[derive(Clone, Copy)]
    pub struct T3(pub [V3; 3]);
}
use c::{List, V3f};

/// A mesh as the C is handed it, with what it points to.
pub struct Given { pub m: c::CMesh, _layers: Vec<c::CLayer>, _names: Vec<CString> }
pub fn give(m: &Mesh) -> Given {
    let names: Vec<CString> = m.layers.iter().map(|l| CString::new(l.name.as_str()).unwrap()).collect();
    let layers: Vec<c::CLayer> = m.layers.iter().zip(&names).map(|(l, n)| c::CLayer { name: n.as_ptr(), by: l.domain as u32, data: data(&l.data) }).collect();
    Given { m: c::CMesh { at: List::of(&m.positions), from: List::of(&m.face_offsets), corners: List::of(&m.corner_verts), layers: List::of(&layers) }, _layers: layers, _names: names }
}
pub fn data(d: &Data) -> c::CData {
    fn l<T>(v: &[T]) -> List<u32> { List { p: v.as_ptr().cast_mut().cast(), n: v.len(), cap: v.len() } }
    let (kind, list) = match d { Data::F32(v) => (0, l(v)), Data::V2(v) => (1, l(v)), Data::V3(v) => (2, l(v)), Data::Rgba8(v) => (3, l(v)), Data::U32(v) => (4, l(v)) };
    c::CData { kind, list }
}
pub fn take(m: &c::CMesh) -> Mesh {
    fn l<T: Clone>(d: &List<u32>) -> Arc<Vec<T>> { Arc::new(List::<T> { p: d.p.cast(), n: d.n, cap: d.cap }.get().to_vec()) }
    let layers = m.layers.get().iter().map(|y| Layer {
        name: unsafe { CStr::from_ptr(y.name) }.to_str().unwrap().into(),
        domain: [Domain::Point, Domain::Face, Domain::Corner][y.by as usize],
        data: match y.data.kind { 0 => Data::F32(l(&y.data.list)), 1 => Data::V2(l(&y.data.list)), 2 => Data::V3(l(&y.data.list)), 3 => Data::Rgba8(l(&y.data.list)), _ => Data::U32(l(&y.data.list)) },
    }).collect();
    Mesh { positions: Arc::new(m.at.get().to_vec()), face_offsets: Arc::new(m.from.get().to_vec()), corner_verts: Arc::new(m.corners.get().to_vec()), layers }
}

/// A float's bits; a NaN is a NaN, whichever.
pub fn b(x: f32) -> u32 { if x.is_nan() { 0x7fc0_0000 } else { x.to_bits() } }
pub fn b3(v: V3) -> [u32; 3] { v.map(b) }
pub fn d(x: f64) -> u64 { if x.is_nan() { 1 } else { x.to_bits() } }
pub fn same(what: &str, x: &Mesh, y: &Mesh) {
    let p = |m: &Mesh| -> Vec<[u32; 3]> { m.positions.iter().map(|p| b3(*p)).collect() };
    assert!(p(x) == p(y), "{what}: points");
    assert!(x.face_offsets == y.face_offsets, "{what}: faces, {} and {}", x.faces(), y.faces());
    assert!(x.corner_verts == y.corner_verts, "{what}: corners");
    assert_eq!(x.layers.len(), y.layers.len(), "{what}: layers");
    for (a, c) in x.layers.iter().zip(&y.layers) {
        assert!(a.name == c.name && a.domain == c.domain, "{what}: layer {}", a.name);
        let bits = |d: &Data| -> Vec<u32> { match d { Data::F32(v) => v.iter().map(|x| b(*x)).collect(), Data::V2(v) => v.iter().flatten().map(|x| b(*x)).collect(), Data::V3(v) => v.iter().flatten().map(|x| b(*x)).collect(), Data::Rgba8(v) => v.iter().map(|x| u32::from_ne_bytes(*x)).collect(), Data::U32(v) => v.to_vec() } };
        assert!(std::mem::discriminant(&a.data) == std::mem::discriminant(&c.data) && bits(&a.data) == bits(&c.data), "{what}: values of {}", a.name);
    }
}
fn same_report(what: &str, r: &Report, k: &c::CReport) {
    let x = (r.vertices, r.faces, r.triangles, r.edges, r.open_edges, r.non_manifold_edges, r.flipped_edges, r.degenerate_faces, r.shells, r.inside_out_shells, r.closed);
    let y = (k.points, k.faces, k.tris, k.edges, k.open, k.crowded, k.flipped, k.flat, k.shells, k.inside_out, k.closed);
    assert_eq!(x, y, "{what}: report");
    assert_eq!((r.genus, d(r.volume), d(r.area), b3(r.bbox_min), b3(r.bbox_max), r.first_leak.map(b3)), (k.closed.then_some(k.genus), d(k.volume), d(k.area), b3(k.lo), b3(k.hi), k.leaks.then(|| b3(k.leak))), "{what}: report's sizes");
}

pub struct Rng(pub u32);
impl Rng {
    pub fn next(&mut self) -> u32 { self.0 = self.0.wrapping_mul(1_664_525).wrapping_add(1_013_904_223); self.0 >> 8 }
    pub fn f(&mut self) -> f32 { self.next() as f32 / (1u32 << 24) as f32 }
    pub fn v(&mut self, k: f32) -> V3 { [(self.f() - 0.5) * k, (self.f() - 0.5) * k, (self.f() - 0.5) * k] }
}

/// All a mesh can be asked and made into. How many answers were held against each other.
pub fn mesh_ops(what: &str, m: &Mesh, threads: u32) -> usize {
    let mem = &mut *c::Mem::new() as *mut c::Mem;
    let mut own = c::Mem::new();
    let (mem, _) = (&mut *own as *mut c::Mem, mem);
    let g = give(m);
    let mut n = 0;
    unsafe {
        let wrong = c::mesh_wrong(&g.m);
        assert!(wrong.is_null(), "{what}: {}", CStr::from_ptr(wrong).to_str().unwrap());
        assert_eq!(c::mesh_bytes(&g.m), m.bytes(), "{what}");
        let mut on = |name: &str, x: &Mesh, y: c::CMesh| { same(&format!("{what}, {name}"), x, &take(&y)); n += 1; };
        on("copy", m, c::mesh_copy(mem, &g.m));
        // Beside the last cell a number can tell the Rust's weld counts too far: a crash where overflow is checked, past its end where not.
        let far = m.positions.iter().flatten().any(|x| x.abs() > 2e9);
        let welds = !far || !cfg!(debug_assertions);
        // A sculpted one of a million faces takes minutes for all of it: such are welded once, and not moved or added to.
        let huge = m.faces() > 250_000;
        for dist in [1e-4, 0., 1e-6, 0.013, 0.3].into_iter().filter(|_| welds).take(if huge { 1 } else { 5 }) { on(&format!("weld {dist}"), &m.weld(dist), c::mesh_weld(mem, &g.m, dist, threads)); }
        on("compact", &m.compact(), c::mesh_compact(mem, &g.m));
        on("triangulate", &m.triangulate(), c::mesh_triangulate(mem, &g.m));
        let keep: Vec<u8> = (0..m.faces()).map(|f| u8::from(f % 3 != 1)).collect();
        on("some faces", &m.select_faces(|f| keep[f] == 1), c::mesh_keep(mem, &g.m, List::of(&keep)));
        if !huge {
            let (mut r, mut k) = (m.clone(), c::mesh_copy(mem, &g.m));
            r.flip(); c::mesh_flip(mem, &mut k);
            on("flip", &r, k);
            for by in [Xf::at_rot([0.3, -1., 7.], [33., -71., 190.]), Xf::scale([-1., 2., 0.5]), Xf::scale([0.; 3])] { r.transform(&by); c::mesh_move(mem, &mut k, &by.0); on("move", &r, k); }
            let mut other = if welds { r.weld(1e-3) } else { r.compact() };
            other.set_layer("only here", Domain::Face, Data::F32(Arc::new((0..other.faces()).map(|f| f as f32).collect())));
            let o = give(&other);
            r.append(&other); c::mesh_add(mem, &mut k, &o.m);
            on("add", &r, k);
            let again = r.clone();
            r.append(&again); let me: *const c::CMesh = &k; c::mesh_add(mem, me.cast_mut(), me);
            on("add itself", &r, k);
            for name in ["part", "new"] {
                let v = Data::U32(Arc::new((0..r.vertices() as u32).rev().collect()));
                let called = CString::new(name).unwrap();
                assert!(c::mesh_set(mem, &mut k, called.as_ptr(), 0, &data(&v)));
                r.set_layer(name, Domain::Point, v);
                on("a layer set", &r, k);
            }
        }
        // Edges and reports.
        let (e, x) = (Edges::new(m), c::edges_of(mem, &g.m, threads));
        assert!(e.verts == x.ends.get() && e.start == x.start.get() && e.corners == x.corners.get() && e.corner_face == x.corner_face.get() && e.corner_edge == x.corner_edge.get(), "{what}: edges");
        for i in 0..e.len() {
            let kind = match e.kind(m, i) { EdgeKind::Open => 0, EdgeKind::Manifold => 1, EdgeKind::Flipped => 2, EdgeKind::NonManifold => 3, EdgeKind::Degenerate => 4 };
            let mut t = [0; 2];
            assert!(kind == c::edge_kind(&x, &g.m, i) && e.twin_faces(i) == c::edge_twins(&x, i, &mut t).then_some((t[0], t[1])), "{what}: edge {i}");
        }
        same_report(what, &m.report(), &c::mesh_report(&g.m, threads));
        same_report(what, &m.report_with(&e), &c::mesh_report_with(&g.m, &x, threads));
        n += e.len() + 3;
    }
    n
}

/// What a walk was told, for both sides: every triangle, and a rule of which count.
struct Asked { got: Vec<[u32; 4]>, every: u32 }
fn rule(a: &mut Asked, t: f32, u: f32, v: f32, tri: u32) -> bool { a.got.push([b(t), b(u), b(v), tri]); !tri.is_multiple_of(a.every) }
extern "C" fn asked(of: *mut c_void, m: *const c::Met) -> bool { let m = unsafe { *m }; rule(unsafe { &mut *of.cast::<Asked>() }, m.t, m.u, m.v, m.tri) }
struct Told { got: Vec<(u32, u32)>, most: usize }
extern "C" fn told(of: *mut c_void, i: u32, far: f32) -> f32 { let t = unsafe { &mut *of.cast::<Told>() }; t.got.push((i, b(far))); if t.got.len() > t.most { -1. } else { far * 0.99 } }

fn m4(m: Option<bvh::Met>) -> Option<[u32; 4]> { m.map(|m| [b(m.t), b(m.u), b(m.v), m.tri]) }
fn k4(m: (bool, c::Met)) -> Option<[u32; 4]> { m.0.then_some([b(m.1.t), b(m.1.u), b(m.1.v), m.1.tri]) }

/// Two trees by what they write of themselves; where they part is told, not all of it.
fn alike(what: &str, x: &dyn std::fmt::Debug, y: &dyn std::fmt::Debug) {
    let (x, y) = (format!("{x:?}"), format!("{y:?}"));
    if x != y {
        let at = x.bytes().zip(y.bytes()).position(|(a, b)| a != b).unwrap_or(x.len().min(y.len()));
        let cut = |s: &str| s[at.saturating_sub(160)..(at + 80).min(s.len())].to_string();
        panic!("{what}: at letter {at} of {} and {}\n Rust {}\n C    {}", x.len(), y.len(), cut(&x), cut(&y));
    }
}

/// Every tree over these triangles, and `asks` questions to each.
pub fn trees(what: &str, tris: &[[V3; 3]], threads: u32, asks: usize) -> usize {
    let mut own = c::Mem::new();
    let mem = &mut *own as *mut c::Mem;
    let mut n = 0;
    let sound = tris.iter().flatten().flatten().all(|x| x.is_finite());
    let (mut lo, mut hi) = ([f32::MAX; 3], [f32::MIN; 3]);
    for p in tris.iter().flatten().filter(|p| p.iter().all(|x| x.abs() < 1e15)) { for k in 0..3 { lo[k] = lo[k].min(p[k]); hi[k] = hi[k].max(p[k]); } }
    if lo[0] > hi[0] { (lo, hi) = ([-1.; 3], [1.; 3]); }
    let size = (0..3).map(|k| hi[k] - lo[k]).fold(1e-3, f32::max);
    unsafe {
        let (mut r, mut k) = (Bvh::new(tris.to_vec()), c::bvh_new(mem, List::of(tris), threads));
        alike(&format!("{what}: bvh"), &r, &k);
        assert_eq!(r.bytes(), c::bvh_bytes(&k));
        for turn in 0..2 {
            let mut g = Rng(77 + turn);
            let (w, kw) = (r.wide(), c::bvh_wide(mem, &k, threads));
            alike(&format!("{what}: wide"), &w, &kw);
            assert_eq!(w.bytes(), c::wide_bytes(&kw));
            let (x, y) = (r.bounds(), c::bvh_box(&k));
            assert_eq!((b3(x.0), b3(x.1)), (b3(y.lo), b3(y.hi)), "{what}: box");
            let mut y = c::Box3::default();
            let there = c::wide_box(&kw, &mut y);
            assert_eq!(w.bounds().map(|x| (b3(x.0), b3(x.1))), there.then_some((b3(y.lo), b3(y.hi))), "{what}: wide's box");
            for node in 0..(w.bytes() / 112).min(40) as u32 {
                let (mut out, mut boxes) = ([0; 4], [c::Box3::default(); 4]);
                let many = c::wide_under(&kw, node, &mut out, &mut boxes);
                let x: Option<Vec<_>> = w.under(node).map(|i| i.map(|(c, (l, h))| (c, b3(l), b3(h))).collect());
                let y: Option<Vec<_>> = (many >= 0).then(|| (0..many as usize).map(|i| (out[i], b3(boxes[i].lo), b3(boxes[i].hi))).collect());
                assert_eq!(x, y, "{what}: under {node}");
            }
            let mut near = List { p: std::ptr::null_mut(), n: 0, cap: 0 };
            let mut near_r = Vec::new();
            for i in 0..asks {
                let mut p = [0f32; 3];
                for a in 0..3 { p[a] = lo[a] + (hi[a] - lo[a]) * (g.f() * 1.6 - 0.3); }
                // Now and then on a corner itself, or along an axis: where answers tie.
                if i % 5 == 0 && !tris.is_empty() { p = tris[g.next() as usize % tris.len()][i % 3]; }
                let mut way = g.v(2. * size);
                if i % 7 == 0 { way[i % 3] = 0.; }
                if i % 11 == 0 { way = [0.; 3]; way[i % 3] = if i % 2 == 0 { 1. } else { -1. }; }
                if i % 601 == 0 { way = [0.; 3]; }
                if i % 599 == 0 { p[i % 3] = f32::NAN; }
                let far = [f32::MAX, size, size * 0.1, 1.][i % 4];
                let at = format!("{what}, asked {i}: {p:?} {way:?} {far}");
                let mut h = c::Hit::default();
                let hit = |x: Option<bvh::Hit>| x.map(|h| (b(h.t), h.tri));
                let got = c::bvh_ray(&k, V3f(p), V3f(way), far, &mut h);
                assert_eq!(hit(r.ray(p, way, far)), got.then_some((b(h.t), h.tri)), "ray {at}");
                assert_eq!(r.meets(p, way, far), c::bvh_meets(&k, V3f(p), V3f(way), far), "meets {at}");
                let got = c::bvh_between(&k, V3f(p), V3f(way), &mut h);
                assert_eq!(hit(r.segment_hits(p, way)), got.then_some((b(h.t), h.tri)), "between {at}");
                let got = c::wide_ray(&kw, V3f(p), V3f(way), far, &mut h);
                assert_eq!(hit(w.ray(p, way, far)), got.then_some((b(h.t), h.tri)), "wide ray {at}");
                let mut q = c::Near::default();
                let got = c::bvh_nearest(&k, V3f(p), far.min(1e18), &mut q);
                assert_eq!(r.nearest(p, far.min(1e18)).map(|x| (b(x.0), b3(x.1), x.2)), got.then_some((b(q.d), b3(q.at), q.tri)), "nearest {at}");
                let every = [1, 2, 1000][i % 3];
                let (mut x, mut y) = (Asked { got: vec![], every }, Asked { got: vec![], every });
                let mut m = c::Met::default();
                let first = w.first(p, way, far, |m| rule(&mut x, m.t, m.u, m.v, m.tri));
                let got = c::wide_first(&kw, 0, V3f(p), V3f(way), far, asked, (&raw mut y).cast(), &mut m);
                assert!(m4(first) == k4((got, m)) && x.got == y.got, "first {at}");
                x.got.clear(); y.got.clear();
                let free = w.passes(p, way, far, |m| rule(&mut x, m.t, m.u, m.v, m.tri));
                assert!(free == c::wide_passes(&kw, 0, V3f(p), V3f(way), far, asked, (&raw mut y).cast()) && x.got == y.got, "passes {at}");
                if i % 8 == 0 && !tris.is_empty() {
                    let up = relay_mesh::math::unit(way);
                    let dirs: Vec<V3> = (0..1 + i % 16).map(|_| { let v = g.v(2.); if relay_mesh::math::dot(v, up) < 0. { v.map(|x| -x) } else { v } }).collect();
                    let (reach, most) = (size * 0.2, [4000, 30][i / 8 % 2]);
                    let mut out = [0f32; 16];
                    let got = c::wide_fan(mem, &kw, V3f(p), V3f(up), dirs.as_ptr(), dirs.len(), reach, most, &mut near, &mut out);
                    assert_eq!(w.fan(p, up, &dirs, reach, most, &mut near_r).map(|x| x.map(b)), got.then_some(out.map(b)), "fan {at}");
                }
                n += 8;
            }
            // Then the same triangles somewhat elsewhere.
            let mut g = Rng(5);
            let to: Vec<[V3; 3]> = tris.iter().map(|t| { let by = g.v(size * 0.02); t.map(|p| [p[0] * 1.1 + by[0], p[1] + by[1], p[2] - by[2]]) }).collect();
            r.moved(|i| to[i]);
            c::bvh_moved(&mut k, List::of(&to));
            alike(&format!("{what}: moved"), &r, &k);
        }
        // Inside or not.
        let (w, k) = (Winding::new(tris.to_vec()), c::winding_new(mem, List::of(tris), threads));
        alike(&format!("{what}: winding"), &w, &k);
        let mut g = Rng(3);
        for i in 0..asks {
            let mut p = [0f32; 3];
            for a in 0..3 { p[a] = lo[a] + (hi[a] - lo[a]) * (g.f() * 1.2 - 0.1); }
            if i % 9 == 0 && !tris.is_empty() { p = tris[g.next() as usize % tris.len()][0]; }
            assert_eq!(b(w.at(p)), b(c::winding_at(&k, V3f(p))), "{what}: winding at {p:?}");
            n += 1;
        }
        // Their boxes as boxes.
        let boxes: Vec<c::Box3> = tris.iter().map(|t| { let f = |g: fn(f32, f32) -> f32| std::array::from_fn(|k| g(g(t[0][k], t[1][k]), t[2][k])); c::Box3 { lo: f(f32::min), hi: f(f32::max) } }).collect();
        let pairs: Vec<(V3, V3)> = boxes.iter().map(|x| (x.lo, x.hi)).collect();
        let (x, y) = (bvh::Boxes::new(&pairs), c::boxes_new(mem, List::of(&boxes), threads));
        alike(&format!("{what}: boxes"), &x, &y);
        for i in 0..asks / 4 {
            let mut p = [0f32; 3];
            for a in 0..3 { p[a] = lo[a] + (hi[a] - lo[a]) * (g.f() * 1.6 - 0.3); }
            let (way, far, most) = (g.v(2.), size * 2., [usize::MAX, 3][i % 2]);
            let (mut u, mut v) = (Told { got: vec![], most }, Told { got: vec![], most });
            x.walk(p, way, far, |i, far| told((&raw mut u).cast(), i, far));
            c::boxes_walk(&y, V3f(p), V3f(way), far, told, (&raw mut v).cast());
            assert_eq!(u.got, v.got, "{what}: boxes on the way of {p:?} {way:?}");
            n += 1;
        }
        // Going about, at three moments.
        if sound && tris.len() < 100_000 {
            let at: Vec<Vec<[V3; 3]>> = (0..3).map(|k| { let mut g = Rng(9); tris.iter().map(|t| { let by = g.v(size * 0.1); t.map(|p| [p[0] + by[0] * k as f32, p[1] + by[1] * (k * k) as f32, p[2] + by[2]]) }).collect() }).collect();
            let flat: Vec<[V3; 3]> = at.iter().flatten().copied().collect();
            let mut y = std::mem::zeroed::<c::moving::Moving>();
            let x = bvh::Moving::new(&at);
            assert!(c::moving_new(mem, List::of(&flat), 3, threads, &mut y));
            alike(&format!("{what}: moving"), &x, &y);
            let mut q = c::Box3::default();
            let there = c::moving_box(&y, &mut q);
            assert_eq!(x.bounds().map(|x| (b3(x.0), b3(x.1))), there.then_some((b3(q.lo), b3(q.hi))));
            for i in 0..asks / 2 {
                let mut p = [0f32; 3];
                for a in 0..3 { p[a] = lo[a] + (hi[a] - lo[a]) * (g.f() * 1.6 - 0.3); }
                let (way, when) = (g.v(2. * size), [g.f(), 0., 1., 0.5, -3., f32::NAN][i % 6]);
                let mut m = c::Met::default();
                let (mut u, mut v) = (Asked { got: vec![], every: 4 }, Asked { got: vec![], every: 4 });
                let first = x.first(p, way, 9., when, |m| rule(&mut u, m.t, m.u, m.v, m.tri));
                let got = c::moving_first(&y, V3f(p), V3f(way), 9., when, asked, (&raw mut v).cast(), &mut m);
                assert!(m4(first) == k4((got, m)) && u.got == v.got, "{what}: at {when} {p:?} {way:?}");
                let free = x.passes(p, way, 9., when, |m| rule(&mut u, m.t, m.u, m.v, m.tri));
                assert_eq!(free, c::moving_passes(&y, V3f(p), V3f(way), 9., when, asked, (&raw mut v).cast()));
                assert!(u.got == v.got);
                if !tris.is_empty() { let t = g.next() % tris.len() as u32; assert_eq!(x.corners(t, when).map(b3), c::moving_tri(&y, t, when).0.map(b3), "{what}: triangle {t} at {when}"); }
                n += 3;
            }
        }
    }
    n
}

pub fn tris_of(m: &Mesh) -> Vec<[V3; 3]> { m.triangulate().tris().map(|t| t.map(|v| m.positions[v as usize])).collect() }

// ---- made up meshes
pub fn sphere(n: u32, r: f32) -> Mesh {
    let (mut at, mut faces) = (vec![], vec![]);
    for j in 0..=n { for i in 0..2 * n { let (a, e) = (i as f32 / n as f32 * std::f32::consts::PI, j as f32 / n as f32 * std::f32::consts::PI); at.push([r * e.sin() * a.cos(), r * e.sin() * a.sin(), r * e.cos()]); } }
    for j in 0..n { for i in 0..2 * n { let (a, b) = (j * 2 * n + i, j * 2 * n + (i + 1) % (2 * n)); faces.push([a, a + 2 * n, b + 2 * n, b]); } }
    let faces: Vec<&[u32]> = faces.iter().map(|f| &f[..]).collect();
    let mut m = Mesh::from_faces(at, &faces);
    layers(&mut m);
    m
}
pub fn layers(m: &mut Mesh) {
    let mut g = Rng(1);
    let (v, f, c) = (m.vertices(), m.faces(), m.corners());
    m.set_layer("heat", Domain::Point, Data::F32(Arc::new((0..v).map(|_| g.f()).collect())));
    m.set_layer("part", Domain::Face, Data::U32(Arc::new((0..f as u32).collect())));
    m.set_layer("uv", Domain::Corner, Data::V2(Arc::new((0..c).map(|_| [g.f(), g.f()]).collect())));
    m.set_layer("normal", Domain::Corner, Data::V3(Arc::new((0..c).map(|_| g.v(2.)).collect())));
    m.set_layer("color", Domain::Point, Data::Rgba8(Arc::new((0..v).map(|_| g.next().to_ne_bytes()).collect())));
}
pub fn soup(n: usize, seed: u32, size: f32) -> Mesh {
    let mut g = Rng(seed);
    let mut at = vec![];
    for _ in 0..n { let p = g.v(4.); for _ in 0..3 { let q = g.v(size); at.push([p[0] + q[0], p[1] + q[1], p[2] + q[2]]); } }
    let tris: Vec<[u32; 3]> = (0..n as u32).map(|t| [t * 3, t * 3 + 1, t * 3 + 2]).collect();
    let mut m = Mesh::from_triangles(at, &tris);
    layers(&mut m);
    m
}

pub fn made_up() -> Vec<(String, Mesh)> {
    let mut all: Vec<(String, Mesh)> = vec![("nothing".into(), Mesh::new()), ("points alone".into(), Mesh { positions: Arc::new(vec![[1., 2., 3.]; 5]), ..Mesh::new() })];
    for n in [1, 3, 4, 5, 9, 60, 1000, 9000] { all.push((format!("soup of {n}"), soup(n, n as u32, 0.3))); }
    for n in [2, 3, 12, 40] { all.push((format!("sphere {n}"), sphere(n, 1.))); }
    // Slivers, some with no width at all.
    let mut m = soup(700, 8, 1.);
    let mut g = Rng(4);
    for t in Arc::make_mut(&mut m.positions).as_chunks_mut::<3>().0 { let k = [0., 1e-7, 1e-4][g.next() as usize % 3]; for a in 0..3 { t[2][a] = t[0][a] + (t[1][a] - t[0][a]) * 0.4 + (t[2][a] - t[0][a]) * k; } }
    all.push(("slivers".into(), m));
    // Doubled faces, and the same turned over.
    let s = sphere(9, 0.7);
    let (mut twice, mut over) = (s.clone(), s.clone());
    over.flip();
    twice.append(&s);
    twice.append(&over);
    all.push(("doubled and flipped".into(), twice));
    // All in one place, on a grid, and in a flat plane: where everything ties. With zeroes of both signs.
    all.push(("one triangle 900 times".into(), { let t = [[0f32, 0., 0.], [1., 0., 0.], [0., 1., 0.]]; Mesh::from_triangles(t.repeat(900), &(0..900).map(|i| [i * 3, i * 3 + 1, i * 3 + 2]).collect::<Vec<_>>()) }));
    let mut m = soup(20_000, 6, 3.);
    for p in Arc::make_mut(&mut m.positions) { *p = p.map(|x| (x * 2.).round() * 0.5); }
    all.push(("on a grid".into(), m));
    let mut m = soup(3000, 6, 3.);
    for p in Arc::make_mut(&mut m.positions) { p[2] = if g.next().is_multiple_of(2) { -0. } else { 0. }; }
    all.push(("flat".into(), m));
    // Faces of many corners: stars, combs and knots that cross themselves, small and with more than forty.
    for (n, kind) in [(5, 0), (8, 1), (12, 2), (39, 0), (40, 1), (41, 2), (90, 0), (120, 1), (150, 2)] {
        let (mut at, mut faces): (Vec<V3>, Vec<Vec<u32>>) = (vec![], vec![]);
        for f in 0..40 {
            let (turn, from) = (g.v(300.), at.len() as u32);
            let to = Xf::at_rot([f as f64, 0., 0.], turn.map(f64::from));
            for i in 0..n {
                let a = i as f32 / n as f32 * std::f32::consts::TAU;
                let r = match kind { 0 => 0.3 + g.f(), 1 => if i % 2 == 0 { 1. } else { 0.4 }, _ => 1. };
                let q = if kind == 2 && f % 2 == 0 { let v = g.v(2.); [v[0], v[1], v[2] * 0.01] } else { [r * a.cos(), r * a.sin(), 0.01 * g.f()] };
                at.push(to.point(if f % 5 == 0 { q.map(|x| (x * 8.).round() / 8.) } else { q }));
            }
            faces.push((from..from + n).collect());
        }
        let faces: Vec<&[u32]> = faces.iter().map(|f| &f[..]).collect();
        let mut m = Mesh::from_faces(at, &faces);
        layers(&mut m);
        all.push((format!("faces of {n}, kind {kind}"), m));
    }
    // A mix of sizes, points shared at random, faces that repeat a point.
    let at: Vec<V3> = (0..800).map(|_| g.v(2.)).collect();
    let faces: Vec<Vec<u32>> = (0..1500).map(|_| (0..1 + g.next() % 7).map(|_| g.next() % 800).collect()).collect();
    let faces: Vec<&[u32]> = faces.iter().map(|f| &f[..]).collect();
    let mut m = Mesh::from_faces(at, &faces);
    layers(&mut m);
    all.push(("faces at random".into(), m));
    // Far off, tiny and huge.
    for (name, k, by) in [("tiny", 1e-6f32, 0f32), ("huge", 1e7, 0.), ("far off", 1., 3e5), ("past all", 1e18, 0.)] {
        let mut m = soup(400, 2, 0.5);
        for p in Arc::make_mut(&mut m.positions) { *p = p.map(|x| x * k + by); }
        all.push((name.into(), m));
    }
    // Numbers that are none among the others. (Triangles only: the Rust's cutter stops at a larger face of them.)
    let mut m = soup(500, 12, 0.5);
    for (i, p) in Arc::make_mut(&mut m.positions).iter_mut().enumerate() { if i % 37 == 0 { p[i % 3] = [f32::NAN, f32::INFINITY, f32::NEG_INFINITY, 1e38][i / 37 % 4]; } }
    all.push(("no numbers".into(), m));
    all
}

/// Outlines with holes, right ones and wrong ones.
pub fn outlines(n: u32) -> usize {
    let mut cut = 0;
    for seed in 0..n {
        let mut g = Rng(seed.wrapping_mul(2_654_435_761));
        let mut own = c::Mem::new();
        let mut at: Vec<[f64; 2]> = vec![];
        let ring = |at: &mut Vec<[f64; 2]>, g: &mut Rng, x: f64, y: f64, r: f64, n: u32, way: bool, step: f64| for i in 0..n {
            let a = i as f64 / n as f64 * std::f64::consts::TAU * if way { 1. } else { -1. };
            let r = r * (0.7 + 0.3 * f64::from(g.f()));
            let p = [x + r * a.cos(), y + r * a.sin()];
            at.push(if step > 0. { p.map(|x| (x / step).round() * step) } else { p });
        };
        let step = [0., 0., 0.25, 1.][seed as usize % 4];
        let (many, way) = (3 + g.next() % 60, g.next().is_multiple_of(2));
        ring(&mut at, &mut g, 0., 0., 10., many, way, step);
        let mut holes = vec![];
        for _ in 0..g.next() % 6 {
            holes.push(at.len());
            let (x, y, r, many, way) = (f64::from(g.f()) * 12. - 6., f64::from(g.f()) * 12. - 6., 0.2 + f64::from(g.f()) * 2., 1 + g.next() % 20, g.next().is_multiple_of(2));
            ring(&mut at, &mut g, x, y, r, many, way, step);
        }
        if seed % 50 == 0 && !holes.is_empty() { holes[0] = at.len() + 5; }
        if seed % 51 == 0 { holes.push(0); }
        let (x, y) = (relay_mesh::tri::polygon(&at, &holes), { let h: Vec<u32> = holes.iter().map(|h| *h as u32).collect(); unsafe { c::mesh_polygon(&mut *own, List::of(&at), List::of(&h)) } });
        assert!(x == y.get(), "outline {seed}: {} points, holes at {holes:?}: {} triangles and {}", at.len(), x.len(), y.n);
        assert_eq!(d(relay_mesh::tri::signed_area2(&at)), d(unsafe { c::loop_area2(List::of(&at)) }));
        cut += x.len();
    }
    cut
}

pub fn quick(all: &[(String, Mesh)], asks: usize) -> usize {
    let mut n = 0;
    for (i, (name, m)) in all.iter().enumerate() {
        let threads = [1, 8][i % 2];
        n += mesh_ops(name, m, threads) + trees(name, &tris_of(m), threads, asks);
        // Of a mesh as it is, faces of any size.
        let (mut own, g) = (c::Mem::new(), give(m));
        alike(&format!("{name}: winding of it"), &Winding::of(m), &unsafe { c::winding_of(&mut *own, &g.m, threads) });
        let t = m.triangulate();
        let g = give(&t);
        assert!(tris_of(m).iter().flatten().map(|p| b3(*p)).eq(unsafe { c::mesh_tri3s(&mut *own, g.m.at, g.m.corners) }.get().iter().flatten().map(|p| b3(*p))));
    }
    n
}

/// The middle one of many, found and the rest left in the Rust's order: at random, with many alike, and in the order that makes
/// each guess the worst (McIlroy, "A Killer Adversary for Quicksort"), so that the way for when guesses fail is gone too.
pub fn selections() -> usize {
    use std::cell::{Cell, RefCell};
    let mut done = 0;
    let mut one = |v: Vec<f32>, k: usize| {
        let mut x: Vec<[V3; 3]> = v.iter().enumerate().map(|(i, v)| [[*v, i as f32, 0.], [*v, 0., 1.], [*v, 1., 0.]]).collect();
        let y = x.clone();
        let mid = |t: &[V3; 3]| (t[0][0] + t[1][0] + t[2][0]) * (1. / 3.);
        x.select_nth_unstable_by(k, |a, b| mid(a).total_cmp(&mid(b)));
        unsafe { c::tris_select(List::of(&y), 0, k) };
        assert!(x.iter().zip(&y).all(|(a, c)| a.map(b3) == c.map(b3)), "the {k}th of {}", v.len());
        done += 1;
    };
    for n in [1usize, 2, 3, 15, 16, 17, 40, 63, 64, 65, 500, 1024, 1025, 4000, 70_000, 140_000] {
        let mut g = Rng(n as u32);
        for k in [0, n / 2, n / 3, n - 1, 1.min(n - 1)] {
            one((0..n).map(|_| g.f()).collect(), k);
            one((0..n).map(|_| (g.next() % 4) as f32).collect(), k);
            one((0..n).map(|i| i as f32).collect(), k);
            one((0..n).map(|i| -(i as f32)).collect(), k);
            one(vec![1.; n], k);
            // An order made by answering each question so that it helps the least.
            let (gas, solid, asked) = (f32::MAX, Cell::new(0f32), Cell::new(0usize));
            let (val, worst) = (RefCell::new(vec![gas; n]), Cell::new(0usize));
            let mut at: Vec<[V3; 3]> = (0..n).map(|i| [[f32::from_bits(i as u32), 0., 0.], [0.; 3], [0.; 3]]).collect();
            at.select_nth_unstable_by(k, |a, b| {
                let (a, b) = (a[0][0].to_bits() as usize, b[0][0].to_bits() as usize);
                let mut v = val.borrow_mut();
                asked.set(asked.get() + 1);
                if v[a] == gas && v[b] == gas { let f = if a == worst.get() { a } else { b }; v[f] = solid.get(); solid.set(solid.get() + 1.); }
                if v[a] == gas { worst.set(a) } else if v[b] == gas { worst.set(b) }
                v[a].total_cmp(&v[b])
            });
            let top = solid.get();
            one(val.into_inner().into_iter().map(|v| if v == gas { top } else { v }).collect(), k);
        }
    }
    done
}

/// Large ones, where the work is shared out from the top.
pub fn large() -> usize {
    let mut n = 0;
    let mut round = sphere(240, 2.).triangulate();
    let mut g = Rng(2);
    for p in Arc::make_mut(&mut round.positions) { *p = p.map(|x| x * (1. + g.f() * 0.02)); }
    for (name, m) in [("a large soup", soup(150_000, 3, 0.05)), ("a large ball", round)] {
        for threads in [1, 8] { n += mesh_ops(name, &m, threads) + trees(name, &tris_of(&m), threads, 400); }
    }
    n
}

/// How long each takes, the best of several, the Rust and the C by turns.
pub fn speed() {
    use rayon::prelude::*;
    fn best(mut rust: impl FnMut(), mut c: impl FnMut(), times: usize) -> (f64, f64) {
        let mut o = (f64::MAX, f64::MAX);
        for _ in 0..times {
            let t = std::time::Instant::now(); rust(); o.0 = o.0.min(t.elapsed().as_secs_f64() * 1e3);
            let t = std::time::Instant::now(); c(); o.1 = o.1.min(t.elapsed().as_secs_f64() * 1e3);
        }
        o
    }
    println!("{:<22} {:>8} {:>8} {:>10} {:>10} {:>6}", "what", "faces", "threads", "Rust ms", "C ms", "C/Rust");
    for (n, times) in [(16u32, 100), (87, 20), (274, 6)] {
        let mut m = sphere(n, 1.).triangulate();
        let mut g = Rng(7);
        for p in Arc::make_mut(&mut m.positions) { *p = p.map(|x| x * (1. + g.f() * 0.05)); }
        // For the weld every corner has a point of its own, as a file has it.
        let apart = Mesh::from_triangles(tris_of(&m).into_iter().flatten().collect(), &(0..m.faces() as u32).map(|t| [t * 3, t * 3 + 1, t * 3 + 2]).collect::<Vec<_>>());
        let (tris, faces) = (tris_of(&m), m.faces());
        let asks: Vec<(V3, V3)> = (0..20_000).map(|_| (g.v(3.), g.v(2.))).collect();
        for threads in [1usize, 8] {
            let pool = rayon::ThreadPoolBuilder::new().num_threads(threads).build().unwrap();
            let t = threads as u32;
            let say = |what: &str, (r, c): (f64, f64)| println!("{what:<22} {faces:>8} {threads:>8} {r:>10.3} {c:>10.3} {:>6.2}", c / r);
            pool.install(|| unsafe {
                say("bvh build", best(|| { std::hint::black_box(Bvh::new(tris.clone())); }, || { let mut o = c::Mem::new(); std::hint::black_box(c::bvh_new(&mut *o, List::of(&tris), t)); }, times));
                let (r, mut o) = (Bvh::new(tris.clone()), c::Mem::new());
                let k = c::bvh_new(&mut *o, List::of(&tris), t);
                say("wide", best(|| { std::hint::black_box(r.wide()); }, || { let mut o = c::Mem::new(); std::hint::black_box(c::bvh_wide(&mut *o, &k, t)); }, times));
                let (w, kw) = (r.wide(), c::bvh_wide(&mut *o, &k, t));
                let (g, ga) = (give(&m), give(&apart));
                say("weld", best(|| { std::hint::black_box(apart.weld(1e-5)); }, || { let mut o = c::Mem::new(); std::hint::black_box(c::mesh_weld(&mut *o, &ga.m, 1e-5, t)); }, times));
                say("report", best(|| { std::hint::black_box(m.report()); }, || { std::hint::black_box(c::mesh_report(&g.m, t)); }, times));
                say("edges", best(|| { std::hint::black_box(Edges::new(&m)); }, || { let mut o = c::Mem::new(); std::hint::black_box(c::edges_of(&mut *o, &g.m, t)); }, times));
                say("winding build", best(|| { std::hint::black_box(Winding::new(tris.clone())); }, || { let mut o = c::Mem::new(); std::hint::black_box(c::winding_new(&mut *o, List::of(&tris), t)); }, times.div_ceil(3)));
                let (i, ki) = (Winding::new(tris.clone()), c::winding_new(&mut *o, List::of(&tris), t));
                struct Both<T>(T);
                unsafe impl<T> Sync for Both<T> {}
                let all = &Both((k, kw, ki));
                let ask = |f: &(dyn Fn(V3, V3) + Sync)| asks.par_chunks(500).for_each(|a| a.iter().for_each(|(p, w)| f(*p, *w)));
                use std::hint::black_box as bb;
                let times = 6;
                say("20k nearest", best(|| ask(&|p, _| { bb(r.nearest(p, 9.)); }), || ask(&|p, _| { let a = all; let mut o = c::Near::default(); bb(c::bvh_nearest(&a.0 .0, V3f(p), 9., &mut o)); bb(o); }), times));
                say("20k rays", best(|| ask(&|p, d| { bb(r.ray(p, d, 100.)); }), || ask(&|p, d| { let a = all; let mut o = c::Hit::default(); bb(c::bvh_ray(&a.0 .0, V3f(p), V3f(d), 100., &mut o)); bb(o); }), times));
                say("20k wide rays", best(|| ask(&|p, d| { bb(w.ray(p, d, f32::MAX)); }), || ask(&|p, d| { let a = all; let mut o = c::Hit::default(); bb(c::wide_ray(&a.0 .1, V3f(p), V3f(d), f32::MAX, &mut o)); bb(o); }), times));
                extern "C" fn yes(_: *mut c_void, _: *const c::Met) -> bool { true }
                say("20k wide first", best(|| ask(&|p, d| { bb(w.first(p, d, f32::MAX, |_| true)); }), || ask(&|p, d| { let a = all; let mut o = c::Met::default(); bb(c::wide_first(&a.0 .1, 0, V3f(p), V3f(d), f32::MAX, yes, std::ptr::null_mut(), &mut o)); bb(o); }), times));
                say("20k inside", best(|| ask(&|p, _| { bb(i.at(p)); }), || ask(&|p, _| { let a = all; bb(c::winding_at(&a.0 .2, V3f(p))); }), 4));
            });
        }
    }
}
