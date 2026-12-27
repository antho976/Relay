//! A picture asked of the card twice: by the Rust, and by the C with all that it is made of handed over as c/gpu/gpu.h has it.
use crate::c::{self, *};
use crate::lists::{self, l2, Air, Far, Glows, Hair, Opens, U3};
use crate::parts::{self, Keep};
use crate::scenes;
use rust::render::gpu::{Done, Job};
use rust::render::scene::Thing;
use relay_mesh::math::V3;
use std::ffi::{c_char, c_void};

#[repr(C)] struct Plate { n: [usize; 2], px: List<V3> }
#[repr(C)] struct Hangs { at: V3, far: f32, from: V3, way: V3, to: V3, which: u32, seed: u32, lit: bool }
#[repr(C)] struct Stop { stop: extern "C" fn(P) -> bool, of: P }
#[repr(C)] pub struct CJob {
    moments: List<List<c::Thing>>, least: f32, tables: *const Tables, opens: *const Opens, air: *const Air, hair: *const Hair, plate: *const Plate, far: *const Far, glows: *const Glows, lights: *const c::Light, n: usize, world: *const c::World,
    catch: Catch, eye: *const c::Eye, shot: *const c::Shot, pooled: bool, mid: V3, reach: f32, glow: bool, motes: *const Hangs, n_motes: usize, relief: bool, span: V2, most: u64, pieces: f64, stop: *const Stop, threads: u32,
}
#[repr(C)] #[derive(Clone, Copy)] struct Mote { is: bool, lets: f32, light: V3 }
#[repr(C)] pub struct CDone { film: c::Film, notes: List<*const c_char>, moves: bool, bytes: u64, motes: List<Mote>, relief: c::Relief }
extern "C" {
    fn gpu_film(m: M, job: *const CJob, out: *mut CDone, w: *mut [u8; 240]) -> bool;
    fn shoot_now() -> f64;
    fn gpu_hold(stop: *const Stop, w: *mut [u8; 240]) -> *mut c_void;
    fn gpu_keep_in(dir: *const c_char);
    fn gpu_let(c: *mut c_void);
    fn gpu_seen(which: u32, bytes: u64, out: *mut u8) -> u64;
}

fn why(e: &[u8; 240]) -> String { String::from_utf8_lossy(&e.iter().copied().take_while(|b| *b != 0).collect::<Vec<u8>>()).into_owned() }

/// By the C alone.
pub fn c(job: &Job, mem: &mut Mem, k: &mut Keep, q: &mut lists::Keep) -> Result<CDone, String> {
    let moments: Vec<List<c::Thing>> = job.moments.iter().map(|m: &&[Thing]| { let v: Vec<c::Thing> = m.iter().map(|t| scenes::thing(t, k)).collect(); let v = l2(q, v); List { p: v.p.cast_mut(), n: v.n, cap: v.n } }).collect();
    let moments = l2(q, moments);
    let lights = l2(q, job.lights.iter().map(parts::light).collect());
    let of = &raw mut *q;
    let motes = l2(q, job.motes.iter().map(|h| Hangs { at: h.at, far: h.far, from: h.from, way: h.way, to: h.to, which: h.which, seed: h.seed, lit: h.lit }).collect());
    let mut shot = scenes::c_shot(job.shot);
    if let Some(u) = job.shot.until { shot.until = unsafe { shoot_now() } + u.saturating_duration_since(std::time::Instant::now()).as_secs_f64().max(1e-9) }
    let j = CJob {
        moments: List { p: moments.p.cast_mut(), n: moments.n, cap: moments.n }, least: job.least, tables: scenes::tables(), opens: k.put(Opens { of: of.cast(), cover: lists::cover, water: lists::water, grain: lists::grain, tile: lists::fine }), air: lists::air(q, job.air), hair: job.hair.map_or(std::ptr::null(), |h| lists::hair(q, h)),
        plate: job.sky.map_or(std::ptr::null(), |s| { let (n, px) = s.0.parts(); k.put(Plate { n, px: List::of(px) }) }), far: job.sky.and_then(|s| s.1).map_or(std::ptr::null(), |f| lists::far(q, f)), glows: job.glows.map_or(std::ptr::null(), |g| lists::glows(q, g)),
        lights: lights.p, n: lights.n, world: k.put(parts::world(job.world)), catch: job.catch.map_or(Catch::default(), |c| Catch { is: true, z: c.z, color: c.color }), eye: k.put(parts::eye(job.eye)), shot: k.put(shot),
        pooled: job.pool.is_some(), mid: job.pool.unwrap_or_default().0, reach: job.pool.unwrap_or_default().1, glow: job.glow, motes: motes.p, n_motes: motes.n, relief: job.relief.is_some(), span: job.relief.unwrap_or_default(), most: job.most.unwrap_or(0), pieces: job.pieces,
        stop: std::ptr::null(), threads: 2,
    };
    let (mut out, mut w): (CDone, _) = unsafe { (std::mem::zeroed(), [0u8; 240]) };
    let t = std::time::Instant::now();
    let drawn = unsafe { gpu_film(mem, &j, &mut out, &mut w) };
    TOOK[1].fetch_add(t.elapsed().as_micros() as usize, std::sync::atomic::Ordering::Relaxed);
    if drawn { Ok(out) } else { Err(why(&w)) }
}

/// What lies in the lists a picture is drawn from, the Rust's beside the C's.
const ROOMS: [(&str, u32); 6] = [("setup", 19), ("insts", 20), ("geos", 21), ("mats", 22), ("lamps", 23), ("air", 24)];
fn lists(what: &str, card: &mut rust::render::gpu::card::Card) {
    let mut all: Vec<(&str, u32, wgpu::Buffer)> = ROOMS.iter().map(|(n, k)| (*n, *k, card.rooms[n].clone())).collect();
    all.push(("heap", u32::MAX, card.store.heap.clone()));
    for (name, k, b) in all {
        let size = unsafe { gpu_seen(k, 0, std::ptr::null_mut()) };
        assert_eq!(b.size(), size, "{what}: how long {name} is");
        let r = card.read("read", &[(&b, 0, size)]).expect("read back");
        let mut c = vec![0u8; size as usize];
        assert_eq!(unsafe { gpu_seen(k, size, c.as_mut_ptr()) }, size, "{what}: the C's {name} read back");
        let u = |v: &[u8]| -> Vec<u32> { v.chunks_exact(4).map(|w| u32::from_le_bytes(w.try_into().unwrap())).collect() };
        let (r, c) = (u(&r), u(&c));
        if let Some(i) = (0..r.len()).find(|i| r[*i] != c[*i]) {
            let n = (0..r.len()).filter(|i| r[*i] != c[*i]).count();
            panic!("{what}: {name} differs in {n} of {} words, first at {i}: {:x?} by the Rust, {:x?} by the C", r.len(), &r[i..r.len().min(i + 8)], &c[i..c.len().min(i + 8)]);
        }
        same!(r.len(), c.len(), "{what}: {name}");
        LISTED.fetch_add(r.len(), std::sync::atomic::Ordering::Relaxed);
    }
}
/// What is asked now, and how many pictures the processor drew.
pub static NOW: std::sync::Mutex<String> = std::sync::Mutex::new(String::new());
pub static BY_HAND: std::sync::atomic::AtomicUsize = std::sync::atomic::AtomicUsize::new(0);
pub static LISTED: std::sync::atomic::AtomicUsize = std::sync::atomic::AtomicUsize::new(0);
pub static DRAWN: std::sync::atomic::AtomicUsize = std::sync::atomic::AtomicUsize::new(0);
/// Of how many each layer and number was held, and how many of these had no time left.
pub static WHOLE: std::sync::atomic::AtomicUsize = std::sync::atomic::AtomicUsize::new(0);
pub static LATE: std::sync::atomic::AtomicUsize = std::sync::atomic::AtomicUsize::new(0);
/// Microseconds, by the Rust and by the C.
pub static TOOK: [std::sync::atomic::AtomicUsize; 2] = [const { std::sync::atomic::AtomicUsize::new(0) }; 2];
pub static REFUSED: std::sync::atomic::AtomicUsize = std::sync::atomic::AtomicUsize::new(0);

pub static LAST: std::sync::LazyLock<std::sync::Mutex<rust::render::shoot::Film>> = std::sync::LazyLock::new(Default::default);

/// The Rust's own film against another of the same.
pub fn alike(what: &str, a: &Done, b: &Done) {
    same!((&a.film.light, &a.film.clear, &a.film.subject, &a.film.shade, &a.film.glow), (&b.film.light, &b.film.clear, &b.film.subject, &b.film.shade, &b.film.glow), "{what}");
    same!((a.film.mean, a.film.top, a.film.noise, a.film.worst, a.film.done), (b.film.mean, b.film.top, b.film.noise, b.film.worst, b.film.done), "{what}: numbers");
}
pub fn film(job: &Job) -> Result<Done, String> {
    use std::sync::atomic::Ordering::Relaxed;
    // A film's pictures come from several threads at once, and each holds one card while it asks the other.
    static TURN: std::sync::Mutex<()> = std::sync::Mutex::new(());
    let _turn = TURN.lock().unwrap_or_else(|e| e.into_inner());
    let what = format!("{}picture {} at {:?}", { let n = NOW.lock().unwrap(); if n.is_empty() { String::new() } else { format!("{n}, ") } }, DRAWN.fetch_add(1, Relaxed), job.shot.size);
    // Neither lets go of what it keeps, for want of work, while the other is at it: their stores stay alike.
    let mut w = [0u8; 240];
    static KEPT: std::sync::Once = std::sync::Once::new();
    KEPT.call_once(|| {
        let at = format!("{}/target/against/programs", std::env::var("CARGO_MANIFEST_DIR").unwrap());
        std::fs::create_dir_all(&at).unwrap();
        let at = std::ffi::CString::new(at).unwrap();
        unsafe { gpu_keep_in(at.as_ptr()) }
    });
    let own = unsafe { gpu_hold(std::ptr::null(), &mut w) };
    // Time that was over before they began stops both at the same place, and time that is not over yet stops none.
    let over = |u: &std::time::Instant| *u <= std::time::Instant::now();
    let late = job.shot.until.as_ref().is_some_and(over);
    let t = std::time::Instant::now();
    let r = rust::render::gpu::film(job);
    TOOK[0].fetch_add(t.elapsed().as_micros() as usize, Relaxed);
    if std::env::var_os("TWICE").is_some() { if let (Ok(a), Ok(b)) = (&r, &rust::render::gpu::film(job)) { alike(&format!("{what}, the Rust twice"), a, b) } }
    if let Ok(a) = &r { *LAST.lock().unwrap() = a.film.clone() }
    let (mut mem, mut k, mut q) = (Mem::new(), Keep::default(), lists::Keep::default());
    let mut held = rust::render::gpu::card::hold().expect("the card it was just drawn by");
    if !own.is_null() { unsafe { gpu_let(own) } }
    let c = c(job, &mut mem, &mut k, &mut q);
    match (&r, &c) {
        (Err(a), Err(b)) => { assert_eq!(a, b, "{what}: why not"); REFUSED.fetch_add(1, Relaxed); }
        (Ok(_), Err(b)) => panic!("{what}: the C says {b}"),
        (Err(a), Ok(_)) => panic!("{what}: the C draws it, the Rust says {a}"),
        (Ok(a), Ok(b)) => {
            if std::env::var_os("LISTS").is_some() { lists(&what, &mut held) }
            if a.film.light != b.film.light.get() {
                let d: Vec<usize> = a.film.light.iter().zip(b.film.light.get()).enumerate().filter(|(_, (a, b))| a != b).map(|x| x.0).collect();
                lists(&what, &mut held);
                panic!("{what}: {} of {} pixels are otherwise, though it is drawn from the same lists; the first {:?} is {:?} by the Rust and {:?} by the C", d.len(), a.film.light.len(), [d[0] % a.film.size[0], d[0] / a.film.size[0]], a.film.light[d[0]], b.film.light.get()[d[0]]);
            }
            if late || !job.shot.until.as_ref().is_some_and(over) { scenes::film(&what, &a.film, &b.film, false); WHOLE.fetch_add(1, Relaxed); if late { LATE.fetch_add(1, Relaxed); } }
            let notes: Vec<String> = b.notes.get().iter().map(|p| unsafe { std::ffi::CStr::from_ptr(*p) }.to_str().unwrap().into()).collect();
            assert_eq!(a.notes, notes, "{what}: notes");
            same!(a.moves, b.moves, "{what}: whether it moves");
            same!(a.motes.iter().map(|m| m.map(|m| (m.lets, m.light))).collect::<Vec<_>>(), b.motes.get().iter().map(|m| m.is.then_some((m.lets, m.light))).collect::<Vec<_>>(), "{what}: motes");
            if let Some(r) = &a.relief { same!((&r.normal.px, &r.depth.px), (b.relief.normal.px, b.relief.depth.px), "{what}: relief") }
        }
    }
    same_said();
    r
}
