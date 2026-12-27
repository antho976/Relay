//! `c/vehicle` beside `src/vehicle`: every vehicle drawn by both, and each bit of what came out held against the other's, bone by
//! bone, part by part, point by point. Run by `c/against.sh vehicle`.

#[path = "c_mesh/both.rs"]
#[allow(dead_code)]
mod both;

use both::c::{CMesh, List, Mem};
use relay_art::vehicle::{self, rig, shell, Spec, KINDS};
use std::ffi::{c_char, c_void, CStr, CString};

type P = [f64; 3];
type Q = [f64; 2];

#[repr(C)] #[derive(Clone, Copy)]
struct CBone { name: *const c_char, parent: *const c_char, at: P, about: P }
#[repr(C)] #[derive(Clone, Copy)]
struct CHold { name: *const c_char, bone: *const c_char, at: P, rot: P }
#[repr(C)] #[derive(Clone, Copy)]
struct CShell { mem: *mut Mem, p: List<P>, n: List<P>, t: List<[u32; 3]>, soft: List<u8> }
#[repr(C)] #[derive(Clone, Copy)]
struct CPart { bone: *const c_char, of: u32, s: CShell }
#[repr(C)] #[derive(Clone, Copy)]
struct CRig { mem: *mut Mem, bones: List<CBone>, parts: List<*mut CPart>, points: List<CHold>, coarse: f64, share: f64 }
#[repr(C)]
struct CSpec { kind: *const c_char, wrecked: bool, seed: u64, tris: u32 }
#[repr(C)] #[derive(Clone, Copy, Debug, PartialEq)]
struct Far { i: usize, d: f64 }

extern "C" {
    fn vehicle_drawn(mem: *mut Mem, kind: *const c_char, coarse: f64) -> CRig;
    fn vehicle_built(mem: *mut Mem, s: *const CSpec) -> CRig;
    fn vehicle_usual(kind: *const c_char) -> u32;
    fn vehicle_kind(kind: *const c_char) -> *const c_char;
    fn vehicle_mesh(mem: *mut Mem, b: *const CRig, part: usize, fewer: extern "C" fn(*mut c_void, *mut Mem, *const CMesh, usize, *mut CMesh) -> bool, of: *mut c_void, out: *mut CMesh) -> *const c_char;
    fn delaunay_of(mem: *mut Mem, at: List<Q>) -> List<[u32; 3]>;
    fn delaunay_sort(f: List<Far>);
    fn drawn_parted(mem: *mut Mem, loops: *mut List<List<Q>>, step: f64, all: *mut List<Q>) -> List<[u32; 3]>;
}

fn text(p: *const c_char) -> String { unsafe { CStr::from_ptr(p) }.to_str().expect("a name").to_string() }
fn bits3(p: &P) -> [u64; 3] { p.map(f64::to_bits) }
fn named(s: &str) -> CString { CString::new(s).expect("a name") }
fn next(s: &mut u64) -> u64 { *s = s.wrapping_mul(6364136223846793005).wrapping_add(1442695040888963407); *s >> 24 }
fn real(s: &mut u64) -> f64 { (next(s) % (1 << 30)) as f64 / (1u64 << 30) as f64 }

/// How many triangles were alike.
fn same(what: &str, a: &rig::Rig, b: &CRig) -> usize {
    let names = |m: rig::M| rig::NAMES.iter().position(|n| n.0 == m).expect("a stuff") as u32;
    let (x, y): (Vec<_>, Vec<_>) = (a.parts.iter().map(|p| (p.0.clone(), names(p.1))).collect(), b.parts.get().iter().map(|p| { let p = unsafe { &**p }; (text(p.bone), p.of) }).collect());
    for (i, (p, q)) in x.iter().zip(&y).enumerate() { assert_eq!(p, q, "{what}: part {i}") }
    assert_eq!(x.len(), y.len(), "{what}: parts, {x:?} {y:?}");
    let mut n = 0;
    for (p, q) in a.parts.iter().zip(b.parts.get()) {
        let (s, c, at) = (&p.2, unsafe { &(**q).s }, format!("{what}: {} {:?}", p.0, p.1));
        for (i, (v, w)) in s.p.iter().zip(c.p.get()).enumerate() { assert_eq!(bits3(v), bits3(w), "{at}, place {i} of {} and {}: {v:?} {w:?}", s.p.len(), c.p.n) }
        for (i, (v, w)) in s.n.iter().zip(c.n.get()).enumerate() { assert_eq!(bits3(v), bits3(w), "{at}, way {i} of {}: {v:?} {w:?}", s.n.len()) }
        for (i, (v, w)) in s.t.iter().zip(c.t.get()).enumerate() { assert_eq!(v, w, "{at}, triangle {i} of {}", s.t.len()) }
        assert_eq!((s.p.len(), s.n.len(), s.t.len(), s.soft.len()), (c.p.n, c.n.n, c.t.n, c.soft.n), "{at}");
        assert!(s.soft.iter().zip(c.soft.get()).all(|(a, b)| *a as u8 == *b), "{at}: soft");
        n += s.t.len();
    }
    assert_eq!(a.bones.len(), b.bones.n, "{what}: bones");
    for (p, q) in a.bones.iter().zip(b.bones.get()) { assert_eq!((&p.name, &p.parent, bits3(&p.at), bits3(&p.about)), (&text(q.name), &text(q.parent), bits3(&q.at), bits3(&q.about)), "{what}: a bone") }
    assert_eq!(a.points.len(), b.points.n, "{what}: points");
    for (p, q) in a.points.iter().zip(b.points.get()) { assert_eq!((&p.name, &p.bone, bits3(&p.at), bits3(&p.rot)), (&text(q.name), &text(q.bone), bits3(&q.at), bits3(&q.rot)), "{what}: a point") }
    assert_eq!((a.coarse.to_bits(), a.share.to_bits()), (b.coarse.to_bits(), b.share.to_bits()), "{what}: share {} {}", a.share, b.share);
    n
}

/// Points joined to triangles, on grids where many lie alike far and at random, and the order the sort leaves like ones in.
#[test]
fn triangles_of_points() {
    let mut s = 7;
    let (mut n, mut most) = (0, 0);
    for round in 0..4000 {
        let many = 3 + next(&mut s) as usize % if round % 40 == 0 { 3000 } else { 120 };
        let wide = [1., 3., 8., 40.][round % 4];
        let at: Vec<Q> = (0..many).map(|i| match round % 5 {
            0 => [real(&mut s), real(&mut s)],
            1 => [(real(&mut s) * wide).floor(), (real(&mut s) * wide).floor()],
            2 => { let w = (many as f64).sqrt() as usize + 1; [(i % w) as f64 * 0.1 + if i / w % 2 == 1 { 0.002 } else { 0. }, (i / w) as f64 * 0.1] }
            3 => { let a = i as f64 / many as f64 * std::f64::consts::TAU; [a.cos() * 1.5, a.sin() * wide] }
            _ => [real(&mut s) * 1e-9 + (i % 3) as f64, (i % 3) as f64 * 0.5 + real(&mut s) * 1e-16],
        }).collect();
        let pts: Vec<_> = at.iter().map(|p| delaunator::Point { x: p[0], y: p[1] }).collect();
        let want: Vec<u32> = delaunator::triangulate(&pts).triangles.iter().map(|v| *v as u32).collect();
        let mut m = Mem::new();
        let got = unsafe { delaunay_of(&mut *m, List::of(&at)) };
        assert_eq!(want, got.get().concat(), "round {round} of {many}");
        n += want.len() / 3; most = most.max(many);
        let mut a: Vec<Far> = (0..many).map(|i| Far { i, d: match round % 4 { 0 => real(&mut s), 1 => (real(&mut s) * 9.).floor() - 4., 2 => i as f64 - many as f64 * real(&mut s), _ => ((i * i) % 17) as f64 } }).collect();
        let b = a.clone();
        a.sort_unstable_by(|a, b| a.d.total_cmp(&b.d));
        unsafe { delaunay_sort(List::of(&b)) };
        assert_eq!(a, b, "sort {round} of {many}");
    }
    println!("{n} triangles of up to {most} points alike");
}

#[test]
fn every_kind_as_drawn() {
    let one = std::env::var("KIND").unwrap_or_default();
    let mut n = 0;
    for (kind, ..) in KINDS { if one.is_empty() || one == kind {
        for coarse in [1., 0.5, 0.73, 1.3, 1.61, 2.2] {
            let a = vehicle::drawn(kind, coarse);
            let mut m = Mem::new();
            let b = unsafe { vehicle_drawn(&mut *m, named(kind).as_ptr(), coarse) };
            n += same(&format!("{kind} {coarse}"), &a, &b);
        }
        println!("{kind} alike");
    } }
    println!("{n} triangles alike");
}

/// Thinned by the Rust, whose C is `c/solid`.
extern "C" fn fewer(_of: *mut c_void, mem: *mut Mem, m: *const CMesh, tris: usize, out: *mut CMesh) -> bool {
    match relay_art::solid::fewer(&both::take(unsafe { &*m }), tris, 0.) {
        Ok(thin) => { let g = both::give(&thin); unsafe { *out = both::c::mesh_copy(mem, &g.m) }; true }
        Err(_) => false,
    }
}

fn spec(kind: &str, tris: u32, wrecked: Option<u64>) -> Spec { Spec { kind: kind.into(), wrecked: wrecked.is_some(), seed: wrecked.unwrap_or(1), tris, look: Default::default() } }

/// Made for a number of triangles, wrecked by several seeds, and the meshes of all its parts.
#[test]
fn every_kind_as_built() {
    let one = std::env::var("KIND").unwrap_or_default();
    let full = std::env::var("FULL").is_ok();
    let (mut n, mut meshes) = (0, 0);
    for (i, (kind, ..)) in KINDS.iter().enumerate() { if one.is_empty() || one == *kind {
        let usual = vehicle::usual(kind);
        assert_eq!(usual, unsafe { vehicle_usual(named(kind).as_ptr()) });
        let mut asked = vec![(20_000 + 7_000 * i as u32, None), (usual, Some(1)), (30_000, Some(2 + i as u64))];
        if full { asked.extend([(usual, None), (4_000, None), (400_000, None), (usual, Some(77)), (usual, Some(u64::MAX - 3)), (4_000, Some(5)), (400_000, Some(3)), (90_000, Some(1 << 50)), (0, None)]) }
        for (tris, wrecked) in asked {
            let (s, what) = (spec(kind, tris, wrecked), format!("{kind} {tris} {wrecked:?}"));
            let a = vehicle::build(&s);
            let mut m = Mem::new();
            let mem: *mut Mem = &mut *m;
            let name = named(kind);
            let b = unsafe { vehicle_built(mem, &CSpec { kind: name.as_ptr(), wrecked: s.wrecked, seed: s.seed, tris }) };
            n += same(&what, &a, &b);
            for part in 0..=a.parts.len() {
                let mut out = std::mem::MaybeUninit::<CMesh>::uninit();
                let wrong = unsafe { vehicle_mesh(mem, &b, part, fewer, std::ptr::null_mut(), out.as_mut_ptr()) };
                match vehicle::make(&vehicle::Piece { of: s.clone(), part: part as u16 }) {
                    Ok(x) => { assert!(wrong.is_null(), "{what}: {}", text(wrong)); both::same(&format!("{what}, mesh {part}"), &x, &both::take(unsafe { &*out.as_ptr() })); meshes += 1 }
                    Err(e) => assert_eq!(e, text(wrong), "{what}, mesh {part}"),
                }
            }
        }
        println!("{kind} alike");
    } }
    println!("{n} triangles, {meshes} meshes alike");
}

#[test]
fn names() {
    for (kind, _, other) in KINDS { for n in other.iter().chain([&kind]) { assert_eq!(kind, text(unsafe { vehicle_kind(named(n).as_ptr()) })) } }
    assert!(unsafe { vehicle_kind(named("cars").as_ptr()) }.is_null());
}
