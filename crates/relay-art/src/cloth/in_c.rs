//! The cloth solver as C (`c/cloth.c`), a trial beside `solve.rs`. `RELAY_CLOTH=c` uses it, `RELAY_CLOTH=both` runs the
//! two on the same cloth and stops where a single bit differs; with `RELAY_CLOTH_LOG` it writes how long each took.

use super::hit::Wall;
use super::solve::*;
use std::ffi::c_void;
use std::panic::{catch_unwind, resume_unwind, AssertUnwindSafe};

#[derive(Clone, Copy, PartialEq)]
pub enum Mode { Rust, C, Both }

pub fn mode() -> Mode {
    static MODE: std::sync::OnceLock<Mode> = std::sync::OnceLock::new();
    *MODE.get_or_init(|| match std::env::var("RELAY_CLOTH").as_deref() { Ok("c") => Mode::C, Ok("both") => Mode::Both, _ => Mode::Rust })
}

#[repr(C)]
struct Tether { p: u32, held: u32, far: f64 }

#[repr(C)]
struct ClothBody {
    n: usize, at: *mut V,
    n_tris: usize, tris: *const [u32; 3],
    n_ties: usize, ties: *mut Tie,
    n_bends: usize, bends: *mut Bend,
    mass: *const f64, held: *const bool,
    n_seams: usize, seams: *const [u32; 2],
    n_tethers: usize, tethers: *const Tether,
    n_pull: usize, pull: *const V,
    step: f64, air: f64, blown: bool,
}

#[repr(C)]
struct ClothRules {
    of: *mut c_void,
    look: extern "C" fn(*mut c_void, usize, *const V, f32, *mut f64, *mut V, *mut V) -> bool,
    go_on: extern "C" fn(*mut c_void) -> bool,
    mark: extern "C" fn(*mut c_void, *const V, usize),
    walls: usize, every: usize,
    floor: f64, gap: f64, least: f64, apart: f64, friction: f64, gravity: f64,
    wind: V,
    air: f64, time: f64, from: f64, rate: f64, easy: f64,
    threads: u32,
    floored: bool,
}

#[repr(C)]
struct ClothFell { what: u32, seconds: f64, t: f64, by: f64, speed: [f64; 2], at: V, steps: usize }

extern "C" { fn cloth_fall(b: *const ClothBody, r: *const ClothRules) -> ClothFell; }

/// What the C asks for on the way. `walls` is read from many threads at once, the rest is touched on the calling one only.
struct Host<'a> { walls: &'a [Wall], way: std::cell::UnsafeCell<Vec<Vec<V>>>, left: std::cell::UnsafeCell<Option<Box<dyn std::any::Any + Send>>> }

extern "C" fn look(of: *mut c_void, wall: usize, p: *const V, far: f32, d: *mut f64, at: *mut V, way: *mut V) -> bool {
    // SAFETY: `of` is the `Host` of the call at work, the rest are places of the C's own stack. Only `walls` is read here.
    unsafe {
        let walls = (*of.cast::<Host>()).walls;
        let Some((l, q, n)) = walls[wall].look(*p, far) else { return false };
        (*d, *at, *way) = (l, q, n);
    }
    true
}
extern "C" fn go_on(of: *mut c_void) -> bool {
    // A call nobody waits for ends by unwinding, which must not go through C: it is caught here and goes on after.
    match catch_unwind(AssertUnwindSafe(crate::jobs::go_on)) {
        Ok(()) => true,
        // SAFETY: asked on the calling thread only.
        Err(why) => { unsafe { *(*of.cast::<Host>()).left.get() = Some(why) }; false }
    }
}
extern "C" fn mark(of: *mut c_void, at: *const V, n: usize) {
    // SAFETY: on the calling thread only, and the C hands over its own `n` points.
    unsafe { (*(*of.cast::<Host>()).way.get()).push(std::slice::from_raw_parts(at, n).to_vec()) }
}

pub fn tracked(b: &mut Body, r: &Rules, every: usize, way: &mut Vec<Vec<V>>) -> Result<Fell, String> {
    let n = b.at.len();
    assert!(b.mass.len() == n && b.held.len() == n, "a cloth of {n} points, {} masses and {} held", b.mass.len(), b.held.len());
    let mut x = std::mem::take(&mut b.at);
    let tethers: Vec<Tether> = b.tethers.iter().map(|t| Tether { p: t.0, held: t.1, far: t.2 }).collect();
    let host = Host { walls: r.walls, way: Default::default(), left: Default::default() };
    let body = ClothBody {
        n, at: x.as_mut_ptr(), n_tris: b.tris.len(), tris: b.tris.as_ptr(), n_ties: b.ties.len(), ties: b.ties.as_mut_ptr(), n_bends: b.bends.len(), bends: b.bends.as_mut_ptr(),
        mass: b.mass.as_ptr(), held: b.held.as_ptr(), n_seams: b.seams.len(), seams: b.seams.as_ptr(), n_tethers: tethers.len(), tethers: tethers.as_ptr(),
        n_pull: b.pull.len(), pull: b.pull.as_ptr(), step: b.step, air: b.air.unwrap_or(0.), blown: b.air.is_some(),
    };
    let rules = ClothRules {
        of: std::ptr::from_ref(&host).cast_mut().cast(), look, go_on, mark, walls: r.walls.len(), every,
        floor: r.floor.unwrap_or(0.), gap: r.gap, least: r.least, apart: r.apart, friction: r.friction, gravity: r.gravity, wind: r.wind,
        air: r.air, time: r.time, from: r.from, rate: r.rate, easy: r.easy, threads: rayon::current_num_threads() as u32, floored: r.floor.is_some(),
    };
    // SAFETY: every pointer is of a list that lives through the call and as long as said beside it; the C checks all places in them.
    let f = unsafe { cloth_fall(&body, &rules) };
    if let Some(why) = host.left.into_inner() { resume_unwind(why) }
    way.extend(host.way.into_inner());
    let t = f.t;
    match f.what {
        0 => { b.at = x; Ok(Fell { seconds: f.seconds, steps: f.steps, speed: f.speed }) }
        1 => Err(format!("the cloth came apart after {t:.2} s: {ROOM}")),
        2 => Err(format!("the cloth came apart after {t:.2} s: stretched {:.1} times its length at ({:.3}, {:.3}, {:.3}). {ROOM}", f.by, f.at[0], f.at[1], f.at[2])),
        _ => Err("this is not a cloth: a place that is not there, or a number that is none".into()),
    }
}

/// Both, one after the other by turns, on the same cloth.
pub fn both(b: &mut Body, r: &Rules, every: usize, way: &mut Vec<Vec<V>>) -> Result<Fell, String> {
    use std::sync::atomic::{AtomicUsize, Ordering};
    static TURN: AtomicUsize = AtomicUsize::new(0);
    let mut c = Body { at: b.at.clone(), tris: b.tris.clone(), ties: b.ties.clone(), bends: b.bends.clone(), mass: b.mass.clone(), held: b.held.clone(), seams: b.seams.clone(), air: b.air, tethers: b.tethers.clone(), pull: b.pull.clone(), step: b.step };
    let mut c_way = Vec::new();
    let had = way.len();
    let (points, faces) = (b.at.len(), b.tris.len());
    let mut c_run = || { let t = std::time::Instant::now(); let o = tracked(&mut c, r, every, &mut c_way); (o, t.elapsed().as_secs_f64()) };
    let mut rust_run = || { let t = std::time::Instant::now(); let o = in_rust(b, r, every, way); (o, t.elapsed().as_secs_f64()) };
    let ((rust, rs), (in_c, cs)) = if TURN.fetch_add(1, Ordering::Relaxed).is_multiple_of(2) { let a = rust_run(); (a, c_run()) } else { let a = c_run(); (rust_run(), a) };
    let bits = |x: &[V]| -> Vec<[u64; 3]> { x.iter().map(|p| p.map(f64::to_bits)).collect() };
    let (p, q) = (bits(&b.at), bits(&c.at));
    let off = p.iter().zip(&q).filter(|(a, b)| a != b).count();
    assert!(p.len() == q.len() && off == 0, "cloth of {points} points: {off} lie elsewhere in C, by up to {} m", b.at.iter().zip(&c.at).map(|(a, b)| len(sub(*a, *b))).fold(0., f64::max));
    assert_eq!(format!("{rust:?}"), format!("{in_c:?}"), "what the two say of it");
    assert!(way.len() - had == c_way.len() && way[had..].iter().zip(&c_way).all(|(a, b)| bits(a) == bits(b)), "where it was on the way");
    assert!(b.ties.iter().zip(&c.ties).all(|(a, b)| a.v == b.v), "the order of its ties");
    if let Ok(log) = std::env::var("RELAY_CLOTH_LOG") {
        use std::io::Write;
        let line = format!("{points} {faces} {} {} {} {rs:.4} {cs:.4} {}\n", r.walls.len(), r.apart > 0., rust.as_ref().map_or(0, |f| f.steps), if rust.is_ok() { "fell" } else { "apart" });
        std::fs::OpenOptions::new().create(true).append(true).open(log).and_then(|mut f| f.write_all(line.as_bytes())).expect("the log");
    }
    rust
}
