//! Hulls, pieces, what broke, blew up or was spilled: `hull.h` and the ends of `solid.h` beside `hull.rs`, `solid::shatter`, `burst.rs`, `spill.rs`.
use super::both::{alike, ask, give, mesh, parts, said, take, CMesh, CSpill, CTorn, List, Mem, Rng, Why};
use relay_art::{hull, solid};
use relay_mesh::math::V3;
use relay_mesh::Mesh;
use std::sync::Arc;

#[repr(C)] pub struct CHull { at: List<V3>, tris: List<[u32; 3]> }
extern "C" {
    fn hull_plain(mem: *mut Mem, p: List<V3>, out: *mut CHull) -> bool;
    fn hull_sound(mem: *mut Mem, p: List<V3>, out: *mut CHull) -> bool;
    fn hull_game(mem: *mut Mem, p: List<V3>, out: *mut CHull) -> bool;
    fn hull_pieces(mem: *mut Mem, m: *const CMesh, threads: u32, n: *mut usize) -> *mut CMesh;
    fn solid_burst(mem: *mut Mem, m: *const CMesh, how: *const CTorn, threads: u32, out: *mut CMesh) -> Why;
    fn solid_spill(mem: *mut Mem, m: *const CMesh, how: *const CSpill, threads: u32, out: *mut CMesh) -> Why;
    fn solid_shatter(mem: *mut Mem, parts: *const *const CMesh, many: usize, n: usize, seed: u64, along: [f64; 3], slot: u32, threads: u32, out: *mut List<CMesh>, at: *mut List<V3>) -> Why;
}

pub fn points(g: &mut Rng) -> Vec<V3> {
    let n = 1 + g.next() as usize % [6, 40, 600, 6000][g.next() as usize % 4];
    let kind = g.next() % 7;
    let r = |g: &mut Rng| g.f() - 0.5;
    (0..n).map(|_| match kind {
        0 => [r(g), r(g), r(g)],
        1 => { let v = [r(g), r(g), r(g)]; let l = relay_mesh::math::len(v).max(1e-6); v.map(|x| x / l) }
        2 => [r(g), r(g), 0.],
        3 => [(g.next() % 4) as f32, (g.next() % 4) as f32, (g.next() % 4) as f32],
        4 => { let (x, y) = (r(g), r(g)); [x, y, x * 0.3 + y * 0.7 + if g.next() % 9 == 0 { 0.2 } else { 0. }] }
        5 => { let a = (g.next() % 24) as f32 * 0.2617994; [a.cos(), a.sin(), (g.next() % 3) as f32] }
        _ => [r(g) * 1e-3, r(g) * 10., (r(g) * 8.).round()],
    }).collect()
}
pub fn hulls(p: &[V3]) -> Result<usize, String> {
    let mut n = 0;
    for (name, x, f) in [("plain", hull::convex_hull(p), hull_plain as unsafe extern "C" fn(_, _, _) -> _), ("sound", hull::sound_hull(p), hull_sound), ("game", hull::game_hull(p), hull_game)] {
        let t = std::time::Instant::now();
        let (mut mem, mut o): (_, CHull) = (Mem::new(), unsafe { std::mem::zeroed() });
        let y = unsafe { f(&mut *mem, List::of(p), &mut o) }.then(|| (o.at.get().to_vec(), o.tris.get().to_vec()));
        if t.elapsed().as_secs_f32() > 1. { println!("{name} of {}: the C {:?}", p.len(), t.elapsed()) }
        if x != y { return Err(format!("{name}: {:?} and {:?} of {} points", x.map(|x| (x.0.len(), x.1.len())), y.map(|x| (x.0.len(), x.1.len())), p.len())) }
        n += x.map_or(1, |x| (x.0.len() + x.1.len()) * 3);
    }
    Ok(n)
}
fn all_alike(x: &[Mesh], y: &[CMesh]) -> Result<usize, String> {
    if x.len() != y.len() { return Err(format!("how many: {} and {}", x.len(), y.len())) }
    let mut n = 0;
    for (i, (x, y)) in x.iter().zip(y).enumerate() { if let Some(e) = parts(x, &take(y)) { return Err(format!("piece: {i} of {}, {e}", y.from.n)) } n += x.corners() + x.vertices() * 3 }
    Ok(n)
}
pub fn pieces(m: &Mesh, threads: u32) -> Result<usize, String> {
    let (k, mut mem, mut n) = (give(m), Mem::new(), 0);
    let p = unsafe { hull_pieces(&mut *mem, &k.m, threads, &mut n) };
    all_alike(&hull::pieces(m), List { p, n, cap: n }.get())
}
pub fn burst(m: &Mesh, t: relay_art::burst::Torn, threads: u32) -> Result<usize, String> {
    let k = give(m);
    let how = CTorn { open: t.open, petals: t.petals, start: t.start, seed: t.seed, piece: t.piece };
    ask(|a, o| unsafe { solid_burst(a, &k.m, &how, threads, o) }, &relay_art::burst::burst(m.clone(), &t))
}
pub fn spill(m: &Mesh, t: relay_art::spill::Spill, threads: u32) -> Result<usize, String> {
    let k = give(m);
    let how = CSpill { at: t.at, runs: t.runs, wide: t.wide, length: t.long, pool: t.pool, seed: t.seed };
    ask(|a, o| unsafe { solid_spill(a, &k.m, &how, threads, o) }, &relay_art::spill::spill(m, &t))
}
pub fn shatter(of: &[Arc<Mesh>], n: usize, seed: u64, along: [f64; 3], threads: u32) -> Result<usize, String> {
    let k: Vec<_> = of.iter().map(|m| give(m)).collect();
    let p: Vec<*const CMesh> = k.iter().map(|k| &k.m as *const _).collect();
    let (mut mem, mut out, mut at) = (Mem::new(), unsafe { std::mem::zeroed::<List<CMesh>>() }, unsafe { std::mem::zeroed::<List<V3>>() });
    let why = unsafe { solid_shatter(&mut *mem, p.as_ptr(), p.len(), n, seed, along, 9, threads, &mut out, &mut at) };
    match (solid::shatter(of, n, seed, along, 9), said(why)) {
        (Ok(x), None) => { let (m, c): (Vec<Mesh>, Vec<V3>) = x.into_iter().unzip(); let n = all_alike(&m, out.get())?; if c == at.get() { Ok(n) } else { Err("middles: they differ".into()) } }
        (Err(x), Some(y)) if x == y => Ok(1),
        (x, y) => Err(format!("answer: {:?} and {y:?}", x.map(|x| x.len()))),
    }
}
#[allow(unused_imports)] use {alike as _, mesh as _};
