//! A shop's bodies one by one: `c/solid/body.h` beside `solid::Shop` and the calls of manifold-rust that `hull.rs` and `model` make.
use super::both::{alike, give, mesh, said, List, Mem, Rng, Why, CMesh};
use manifold_rust::linalg::Vec3;
use manifold_rust::manifold::Manifold;
use manifold_rust::types::OpType;
use relay_art::solid::Shop;
use relay_mesh::Mesh;
use std::ffi::{c_char, c_void};

type CShop = c_void;
extern "C" {
    fn shop_open(mem: *mut Mem, threads: u32) -> *mut CShop;
    fn shop_close(s: *mut CShop);
    fn shop_body(s: *mut CShop, m: *const CMesh, cutter: bool, what: *const c_char, out: *mut u32) -> Why;
    fn shop_mesh(s: *mut CShop, mem: *mut Mem, b: u32, out: *mut CMesh) -> Why;
    fn shop_mix(s: *mut CShop, a: u32, b: u32, op: u32) -> u32;
    fn shop_trim(s: *mut CShop, b: u32, way: [f64; 3], at: f64) -> u32;
    fn shop_split(s: *mut CShop, b: u32, way: [f64; 3], at: f64, out: *mut u32);
    fn shop_apart(s: *mut CShop, mem: *mut Mem, b: u32) -> List<u32>;
    fn shop_hull(s: *mut CShop, b: u32) -> u32;
    fn shop_drop(s: *mut CShop, b: u32);
    fn shop_empty(s: *mut CShop, b: u32) -> bool;
    fn shop_volume(s: *mut CShop, b: u32) -> f64;
    fn shop_box(s: *mut CShop, b: u32, lo: *mut [f64; 3], hi: *mut [f64; 3]);
    fn shop_points(s: *mut CShop, mem: *mut Mem, b: u32) -> List<[f32; 3]>;
}

/// One body held against the other in all that can be asked of it.
unsafe fn same(rs: &Shop, x: &Manifold, c: *mut CShop, y: u32, mem: *mut Mem) -> Result<usize, String> {
    if x.is_empty() != shop_empty(c, y) { return Err(format!("empty: {}", x.is_empty())) }
    let (v, w) = (x.volume(), shop_volume(c, y));
    if v.to_bits() != w.to_bits() { return Err(format!("volume: {v} and {w}")) }
    let (mut lo, mut hi) = ([0.; 3], [0.; 3]);
    shop_box(c, y, &mut lo, &mut hi);
    let b = x.bounding_box();
    if [b.min.x, b.min.y, b.min.z, b.max.x, b.max.y, b.max.z].map(f64::to_bits) != [lo[0], lo[1], lo[2], hi[0], hi[1], hi[2]].map(f64::to_bits) { return Err(format!("box: {b:?} and {lo:?} {hi:?}")) }
    let gl = x.get_mesh_gl64(-1);
    let p: Vec<[u32; 3]> = gl.vert_properties.chunks(3).map(|p| [p[0], p[1], p[2]].map(|x| (x as f32).to_bits())).collect();
    let q: Vec<[u32; 3]> = shop_points(c, mem, y).get().iter().map(|p| p.map(f32::to_bits)).collect();
    if p != q { return Err(format!("points: {} and {}", p.len(), q.len())) }
    let mut m: CMesh = std::mem::zeroed();
    let why = shop_mesh(c, mem, y, &mut m);
    alike(&rs.mesh(x), why, &m).map(|n| n + p.len() * 3)
}

pub fn made(g: &mut Rng, of: &[Mesh]) -> Result<usize, String> {
    let mut mem = Mem::new();
    let mem: *mut Mem = &mut *mem;
    let mut rs = Shop::default();
    let mut n = 0;
    unsafe {
        let c = shop_open(mem, 1 + g.next() % 4);
        let mut both: Vec<(Manifold, u32)> = vec![];
        let mut answer = Ok(());
        for m in of {
            let (cutter, k, mut b) = (g.next() % 2 == 0, give(m), 0);
            let why = shop_body(c, &k.m, cutter, c"a made up one".as_ptr(), &mut b);
            match (rs.body(m, cutter, "a made up one"), said(why)) {
                (Ok(x), None) => both.push((x, b)),
                (Err(x), Some(y)) if x == y => n += 1,
                (x, y) => { answer = Err(format!("in: {:?} and {y:?}", x.map(|b| b.num_tri()))); break }
            }
        }
        if answer.is_ok() && both.is_empty() { shop_close(c); return Ok(n) }
        for step in 0..12 {
            if answer.is_err() { break }
            let one = |g: &mut Rng, l: &Vec<(Manifold, u32)>| g.next() as usize % l.len();
            let (i, j) = (one(g, &both), one(g, &both));
            let what = g.next() % 8;
            let way = match g.next() % 5 { 0 => [1., 0., 0.], 1 => [0., -1., 0.], 2 => [0., 0., [1., -1.][g.next() as usize % 2]], 3 => [1., 1., 0.], _ => [g.f() as f64 - 0.5, g.f() as f64 - 0.5, g.f() as f64 - 0.5] };
            let at = if g.next() % 2 == 0 { (g.next() % 5) as f64 * 0.25 - 0.5 } else { g.f() as f64 - 0.5 };
            let v = Vec3::new(way[0], way[1], way[2]);
            let (x, y) = (both[i].0.clone(), both[i].1);
            let new: Vec<(Manifold, u32)> = match what {
                0..=2 => {
                    let t = std::time::Instant::now();
                    let a = x.boolean(&both[j].0, [OpType::Add, OpType::Subtract, OpType::Intersect][what as usize]);
                    let (rust, t) = (t.elapsed(), std::time::Instant::now());
                    let b = shop_mix(c, y, both[j].1, what);
                    if t.elapsed().max(rust).as_secs_f32() > 3. { println!("{what} of {} and {} triangles: {} made; the Rust {rust:?}, the C {:?}", x.num_tri(), both[j].0.num_tri(), a.num_tri(), t.elapsed()) }
                    vec![(a, b)]
                }
                3..=4 => vec![(x.trim_by_plane(v, at), shop_trim(c, y, way, at))],
                5 => { let (p, q) = x.split_by_plane(v, at); let mut o = [0; 2]; shop_split(c, y, way, at, o.as_mut_ptr()); vec![(p, o[0]), (q, o[1])] }
                6 => vec![(x.convex_hull(), shop_hull(c, y))],
                _ => { let (p, q) = (x.decompose(), shop_apart(c, mem, y)); if p.len() != q.n { answer = Err(format!("apart: {} and {}", p.len(), q.n)); break } p.into_iter().zip(q.get().iter().copied()).collect() }
            };
            for (x, y) in new {
                match same(&rs, &x, c, y, mem) { Ok(k) => n += k, Err(e) => { answer = Err(format!("{}: step {step}, {e}", ["join", "cut", "keep", "trim", "trim", "split", "hull", "apart"][what as usize])); break } }
                if both.len() < 8 { both.push((x, y)) } else { let at = one(g, &both); shop_drop(c, both[at].1); both[at] = (x, y) }
            }
        }
        shop_close(c);
        answer.map(|_| n)
    }
}
pub fn heap(g: &mut Rng) -> Mesh { mesh::soup(1 + g.next() as usize % 6, g.next(), 0.5) }
