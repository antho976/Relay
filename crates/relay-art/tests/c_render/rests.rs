//! Things put down, what stands beside a body, and what a picture's time went on.
use crate::c::*;
use crate::parts::{Keep, Luck};
use crate::scenes::{self, mesh};
use relay_art::render::{around, rest, took};
use relay_mesh::math::{Xf, V3};
use relay_mesh::Mesh;
use std::sync::Arc;

type Hull = extern "C" fn(M, List<V3>, *mut List<V3>, *mut List<[u32; 3]>) -> bool;
#[repr(C)] #[derive(Clone, Copy)] struct Text { p: *const u8, n: usize }
#[repr(C)] #[derive(Clone, Copy)] struct Spent { name: Text, seconds: f64 }
#[repr(C, align(16))] struct CTook([u64; 40]);
#[allow(improper_ctypes)]
extern "C" {
    fn lain_down(a: *const CMesh, put: *const [[f64; 4]; 3], turned: V3_, hull: Hull, out: *mut [[f64; 4]; 3]) -> bool;
    fn lain_wrong(a: *const CMesh, put: *const [[f64; 4]; 3], turned: V3_, scale: f32, up: *const f32, hull: Hull, out: *mut [u8; 160]) -> bool;
    fn beside_same(a: *const [V3; 2], b: *const [V3; 2]) -> bool;
    fn beside_box(at: *const List<V3>, put: *const [[f64; 4]; 3]) -> [V3; 2];
    fn beside_mesh(m: M, a: *const CMesh, threads: u32) -> CMesh;
    fn took_open(t: *mut CTook, m: M);
    fn took_close(t: *mut CTook);
    fn took_add(t: *mut CTook, lap: u32, seconds: f64);
    fn took_met(t: *mut CTook, spent: *const f64, names: *const Text, n: usize);
    fn took_said(m: M, t: *mut CTook, all: f64, made: f64, things: *const Spent, n: usize, draft: bool, out: *mut Text) -> bool;
    fn mem_grow(m: M, old: P, cap: *mut usize, want: usize, size: usize) -> *mut u8;
}
fn given<T: Copy>(m: M, v: &[T]) -> List<T> {
    let mut cap = 0;
    let p = unsafe { mem_grow(m, std::ptr::null(), &mut cap, v.len().max(1), size_of::<T>()) }.cast::<T>();
    unsafe { std::ptr::copy_nonoverlapping(v.as_ptr(), p, v.len()) }
    List { p, n: v.len(), cap }
}
/// The Rust's own hull, which is solid/hull.h's `hull_sound` in C.
extern "C" fn hull(m: M, at: List<V3>, corners: *mut List<V3>, tris: *mut List<[u32; 3]>) -> bool {
    let Some((c, t)) = relay_art::hull::sound_hull(at.get()) else { return false };
    unsafe { (*corners, *tris) = (given(m, &c), given(m, &t)) }
    true
}
fn text(s: &str) -> Text { Text { p: s.as_ptr(), n: s.len() } }

fn thing(r: &mut Luck, i: usize) -> Mesh {
    let mut a = scenes::shape(r, 1 + i % 3).triangulate();
    a.layers.clear();
    // Long and thin ones, and flat ones: a sword, a plate; and one that has a side it stands on exactly.
    let by = [[1., 1., 1.], [0.05, 0.1, 2.], [1., 1., 0.02], [1., 0.4, 0.6]][r.of(4)];
    a.positions = Arc::new(a.positions.iter().map(|p| { let q: V3 = std::array::from_fn(|k| p[k] * by[k]); if i % 5 == 0 { q.map(|x| (x * 8.).round() / 8.) } else { q } }).collect());
    a
}

pub fn rests() {
    let mut r = Luck(91);
    let mut found = [0usize; 6];
    for i in 0..1500 {
        let mut k = Keep::default();
        let a = thing(&mut r, i);
        let ca = mesh(&a, &mut k);
        let turn = |r: &mut Luck| if r.odd(3) { [0.; 3] } else { r.v3(180.) };
        let put = Xf::at_rot(r.v3(3.).map(f64::from), turn(&mut r).map(f64::from));
        let rot = turn(&mut r);
        let (x, mut o) = (rest::down(&a, &put, rot), [[0.; 4]; 3]);
        let is = unsafe { lain_down(ca, &put.0, V3_(rot), hull, &mut o) };
        same!(x.as_ref().map(|x| x.0), is.then_some(o), "put down {i}");
        found[is as usize] += 1;
        for put in [Some(put), x].into_iter().flatten() {
            let (scale, up) = (r.by(0.2, 3.), match r.of(3) { 0 => None, 1 => Some(r.by(-3., 3.)), _ => { let low = a.positions.iter().map(|p| Xf::at_rot([0.; 3], rot.map(f64::from)).then_after(&put).point(*p)[2]).fold(f32::MAX, f32::min); Some(-low + r.by(-0.01, 0.01)) } });
            let (x, mut o) = (rest::wrong(&a, &put, rot, scale, up), [0u8; 160]);
            let is = unsafe { lain_wrong(ca, &put.0, V3_(rot), scale, up.as_ref().map_or(std::ptr::null(), |u| u), hull, &mut o) };
            let said = is.then(|| String::from_utf8(o[..o.iter().position(|c| *c == 0).unwrap()].to_vec()).unwrap());
            assert_eq!(x, said, "how it stands {i}");
            same!(x.map(String::into_bytes), said.map(String::into_bytes), "how it stands {i}");
            found[2 + match o[0] { 0 => 0, b'h' => 1, b't' => 2, _ => 3 }] += 1;
        }
    }
    println!("put down: {} with no side to lie on, {} with one; {} stand, {} hang, {} touch at one side, {} would fall at a touch", found[0], found[1], found[2], found[3], found[4], found[5]);
    assert!(found[1..].iter().all(|x| *x > 5), "{found:?}");

    let mut one = 0;
    for i in 0..400 {
        let (mut k, mut m) = (Keep::default(), Mem::new());
        let mut a = if i % 2 == 0 { scenes::shape(&mut r, 1 + i % 3) } else { thing(&mut r, i) };
        a.layers.clear();
        let b = a.weld(1e-6);
        let c = unsafe { beside_mesh(&mut *m, mesh(&a, &mut k), 1 + i as u32 % 4) };
        same!((&*b.positions, &*b.face_offsets, &*b.corner_verts), (c.at, c.from, c.corners), "beside {i}");
        let l = |n: &[u8]| c.layers.get().iter().find(|l| unsafe { std::ffi::CStr::from_ptr(l.name) }.to_bytes() == n).unwrap().data.list;
        let n = l(b"normal");
        same!(around::lit(&b), List { p: n.p.cast::<V3>(), n: n.n, cap: n.cap }, "beside {i}: normals");
        same!(vec![0u32; b.faces()], l(b"mat"), "beside {i}: materials");
        let xf = Xf::at_rot(r.v3(3.).map(f64::from), r.v3(180.).map(f64::from));
        let x = around::boxed(a.positions.iter().map(|p| xf.point(*p)));
        same!(x, unsafe { beside_box(&List::of(&a.positions), &xf.0) }, "beside {i}: its box");
        for _ in 0..200 {
            let (lo, size) = (r.v3(0.7), r.v3(0.6));
            let y: [V3; 2] = [std::array::from_fn(|k| x[0][k] + lo[k] * 0.4), std::array::from_fn(|k| x[1][k] + size[k] * 0.4)];
            one += (around::shared(&x, &y) > 0.5) as usize;
            same!(around::shared(&x, &y) > 0.5, unsafe { beside_same(&x, &y) }, "beside {i}: one thing");
        }
    }
    println!("beside: {one} of 80000 are one thing");
    assert!(one > 5000 && one < 75000);

    let names = ["SM_Land", "SM_Tree", "SM_Tree", "SM_Treetop", "", "Größe", "what is behind it all", "a"];
    let mut long = 0;
    for i in 0..20_000 {
        let mut m = Mem::new();
        let (t, mut c) = (took::Took::default(), CTook([0; 40]));
        unsafe { took_open(&mut c, &mut *m) };
        use took::Lap::*;
        // Halves too, which are where one could round otherwise.
        let time = |r: &mut Luck| match r.of(4) { 0 => r.of(80) as f64 / 2., 1 => r.of(200) as f64 / 20., 2 => 9.95, _ => r.by(0., 40.) as f64 };
        for _ in 0..r.of(9) {
            let (l, x) = (r.of(7), time(&mut r));
            t.add([SetUp, Light, Meter, Rays, Card, Clean, Finish][l], x);
            unsafe { took_add(&mut c, l as u32, x) };
        }
        for _ in 0..r.of(4) {
            let spent: Vec<f64> = (0..1 + r.of(9)).map(|_| if r.odd(4) { 0. } else { time(&mut r) }).collect();
            t.met(&spent, |i| names[i].to_string());
            unsafe { took_met(&mut c, spent.as_ptr(), names.map(text).as_ptr(), spent.len()) };
        }
        let things: Vec<(String, f64)> = (0..r.of(6)).map(|_| { let n = names[r.of(8)]; let x = time(&mut r); (n.to_string(), x) }).collect();
        let ct: Vec<Spent> = things.iter().map(|t| Spent { name: text(&t.0), seconds: t.1 }).collect();
        let (all, made, draft) = (time(&mut r) * 3., time(&mut r), r.odd(2));
        let x = t.said(all, made, things.clone(), draft);
        let mut o = Text { p: std::ptr::null(), n: 0 };
        let is = unsafe { took_said(&mut *m, &mut c, all, made, ct.as_ptr(), ct.len(), draft, &mut o) };
        let said = is.then(|| String::from_utf8(unsafe { std::slice::from_raw_parts(o.p, o.n) }.to_vec()).unwrap());
        assert_eq!(x, said, "its time {i}");
        same!(x.map(String::into_bytes), said.map(String::into_bytes), "its time {i}");
        long += is as usize;
        unsafe { took_close(&mut c) };
    }
    println!("times told: {long}");
}
