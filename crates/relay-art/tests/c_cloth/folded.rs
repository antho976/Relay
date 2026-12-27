//! Cloth sewn in folds: `c/cloth/sew.c` beside `src/cloth/sew.rs`. The body, the lines on it by name and the garment a frill is sewn to are the
//! Rust's.

use super::both::*;
use super::garments::{read, CFallen, Way};
use super::rigs::{none, text, CFigure, Keep, Text};
use relay_art::cloth::{self, sew, solve::wide};
use relay_art::recipe::{Cut, Fall, Shape};
use relay_art::rig::{globals, moved::plain};
use std::ffi::c_void;
use std::ptr::null;

#[repr(C)] #[derive(Clone, Copy)] struct Line { l: List<[f64; 6]>, closed: bool }
#[repr(C)] #[derive(Clone, Copy)] struct Sewing { f: *const c_void, body: *const CFigure, edge: *const CPattern, along: List<Line>, to: List<Line>, threads: u32 }
#[repr(C)] #[derive(Clone, Copy)] struct Grid { from: u32, n: [u32; 2], closed: bool }
#[repr(C)] #[derive(Clone, Copy)] struct Spot { grid: u32, at: [f32; 2] }
#[repr(C)] #[derive(Clone, Copy)] struct Ride { at: List<V3f>, tris: List<[u32; 3]>, held: List<u32>, arm: bool, round: bool, grids: List<Grid>, on: List<Spot> }
#[repr(C)] #[derive(Clone, Copy)] struct Shares { n: usize, c: [[u32; 2]; 9] }
extern "C" {
    fn recipe_way_RClothFall() -> *const Way;
    fn cloth_sewn(m: M, o: *const Sewing, out: *mut CFallen) -> Text;
    fn cloth_ride_with(m: M, r: *const Ride, threads: u32) -> List<Shares>;
}
pub fn sewn(what: &str, f: &Fall, t: &mut [f64; 2]) -> usize {
    let files = Default::default();
    let (mut k, mut mem) = (Keep::default(), Mem::new());
    let m: M = &mut *mem;
    let Cut::Sewn(s) = &f.cut else { panic!("{what}: not sewn") };
    let fig = cloth::wear::figure(&f.on[0], &files).unwrap().unwrap();
    let g = globals(&fig.joints, &fig.rest());
    let body = sew::Body { f: &fig, names: fig.joints.iter().map(|j| plain(&j.name)).collect(), at: g.iter().map(|g| wide(g.t)).collect() };
    let now = std::time::Instant::now();
    let edge = s.edge.as_ref().map(|e| cloth::fallen(cloth::fall_of(e).unwrap(), &files).unwrap());
    let a = std::thread::scope(|x| x.spawn(|| relay_art::threads::apart(threads() as usize, || sew::sewn(f, &files)).unwrap()).join().unwrap());
    t[0] += now.elapsed().as_secs_f64();
    let mut lines = |k: &mut Keep, along: Vec<String>| -> Result<List<Line>, String> {
        let l = sew::lines(&relay_art::recipe::Sewing { along, ..(**s).clone() }, &body)?;
        let l = l.into_iter().map(|(l, closed)| Line { l: k.list(l), closed }).collect();
        Ok(k.list(l))
    };
    let along = if edge.is_some() { none() } else { match lines(&mut k, s.along.clone()) { Ok(l) => l, Err(_) => { assert!(a.is_err()); return 1 } } };
    let to = match &s.to { Some(to) => match lines(&mut k, vec![to.clone()]) { Ok(l) => l, Err(_) => { assert!(a.is_err()); return 1 } }, None => none() };
    let mut g = f.clone();
    let none_ = || Shape::Box { size: [1.; 3], bev: 0., seg: 1 };
    g.on = vec![none_()];
    if let Cut::Sewn(s) = &mut g.cut { if s.edge.is_some() { s.edge = Some(none_()) } }
    let edge = edge.map_or(null(), |e| { let p = pattern(&mut k, &e.pattern); k.one(p) });
    let cf = k.figure(&fig);
    let o = Sewing { f: read(m, unsafe { recipe_way_RClothFall() }, &g), body: k.one(cf), edge, along, to, threads: threads() };
    let mut out: CFallen = unsafe { std::mem::zeroed() };
    let now = std::time::Instant::now();
    let bad = unsafe { cloth_sewn(m, &o, &mut out) };
    t[1] += now.elapsed().as_secs_f64();
    let a = match a { Ok(a) => { assert!(bad.is_null(), "{what}: only the C says {}", text(bad)); a } Err(e) => { assert!(!bad.is_null(), "{what}: only the Rust says {e}"); assert_eq!(e, text(bad), "{what}"); println!("  {what}: both say {e}"); return 1 } };
    let n = same_pattern(what, &a.pattern, &out.pattern);
    let (points, settled, crossings) = out.sewn_said();
    assert_eq!((a.said.points, a.said.settled, a.said.crossings), (points, settled, crossings), "{what}: said");
    let (r, c) = (a.pattern.ride.as_ref().unwrap(), unsafe { &*out.pattern.ride.cast::<Ride>() });
    let b = |v: [f32; 3]| v.map(f32::to_bits);
    alike(&format!("{what}: the ride's points"), &r.at.iter().map(|p| b(*p)).collect::<Vec<_>>(), &c.at.get().iter().map(|p| b([p.0[0], p.0[1], p.0[2]])).collect::<Vec<_>>());
    alike(&format!("{what}: its triangles"), &r.tris, c.tris.get());
    alike(&format!("{what}: what is held"), &r.held, c.held.get());
    assert_eq!((r.arm, r.round), (c.arm, c.round), "{what}");
    alike(&format!("{what}: grids"), &r.grids, &c.grids.get().iter().map(|g| (g.from, g.n, g.closed)).collect::<Vec<_>>());
    alike(&format!("{what}: on it"), &r.on.iter().map(|o| (o.0, o.1.map(f32::to_bits))).collect::<Vec<_>>(), &c.on.get().iter().map(|o| (o.grid, o.at.map(f32::to_bits))).collect::<Vec<_>>());
    let w = unsafe { cloth_ride_with(m, c, threads()) };
    alike(&format!("{what}: shares"), &r.with().iter().map(|w| w.iter().map(|s| (s.0, s.1.to_bits())).collect::<Vec<_>>()).collect::<Vec<_>>(), &w.get().iter().map(|w| w.c[..w.n].iter().map(|s| (s[0], s[1])).collect::<Vec<_>>()).collect::<Vec<_>>());
    n
}
