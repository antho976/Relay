//! A picture asked of the card twice: by the Rust, and by the C with all that it is made of handed over as c/gpu/gpu.h has it.
use crate::c::{self, *};
use crate::parts::{self, Keep};
use crate::scenes;
use rust::render::gpu::{Done, Job};
use rust::render::scene::Thing;
use relay_mesh::math::V3;
use std::ffi::{c_char, c_void};

type U3 = [usize; 3];
#[repr(C)] struct Tile { levels: usize, side: *const usize, px: *const P }
#[repr(C)] struct Coat { tile: Tile, high: bool, metres: f64, up: [f64; 2], height: [f64; 2], share: f64, patch: f64, ragged: f64, low: f64, bed: f64, path: f64, mean: [f64; 4], dry: f64, far: f64, open: f32 }
#[repr(C)] struct Cover { seed: u32, along: bool, is_wet: bool, wide: f32, bands: f64, band: f64, streaks: f64, uneven: f64, wear: f64, dirt: f64, wet: f64, stain: [f64; 3], rain: f64, coats: *const Coat, n: usize }
#[repr(C)] struct Water { falls: bool, ripples: Tile, white: Tile, ripple: f32, foam: f32, metres: V2, murk: MaybeV3, per: f32 }
#[repr(C)] struct Grain { side: usize, px: P, metres: f32, strength: f32 }
#[repr(C)] struct Fine { size: V2, side: usize, copies: usize, px: *const P }
#[repr(C)] struct Opens {
    of: P, cover: extern "C" fn(P, M, *const c::Cover, *mut Cover) -> bool, water: extern "C" fn(P, M, *const c::Water, *mut Water) -> bool,
    grain: extern "C" fn(P, *const GrainAt, *mut Grain) -> bool, tile: extern "C" fn(P, u32, *mut Fine) -> bool,
}
#[repr(C)] #[derive(Clone, Copy)] struct Places { n: U3, lo: V3, per: V3 }
#[repr(C)] struct Cloud { n: U3, lo: V3, step: f32, thick: List<f32>, heat: List<f32>, blocks: List<f32>, wide: U3, lost: bool }
#[repr(C)] struct Puff { cloud: *const Cloud, at: V3, size: f32, thick: f32, color: V3, ahead: f32, fire: [V3; 2], glow: f32 }
#[repr(C)] struct HazeLayer { thick: f32, color: V3, far: MaybeV3, lies: bool, low: [f32; 2], uneven: f32, billows: f32, seed: u32 }
#[repr(C)] struct Haze { mid: V3, reach: f32, ahead: f32, layers: List<HazeLayer>, sharp: V3, turns: V3, turned: f32 }
#[repr(C)] struct Hung { puff: *const Puff, soft: *const f32, soft_n: U3, lo: V3, hi: V3, step: f32, eye: Places, coarse: Places, light: usize, flame: *const u32, flames: usize }
#[repr(C)] struct Air { haze: *const Haze, places: Places, clouds: *const Hung, n: usize, stir: *const [f32; 4], stirs: usize, fine: f32, rounds: usize }
#[repr(C)] struct Far { n: U3, words: [u32; 32], shafts: bool, stir: *const [f32; 4], stirs: usize, spray: *const [f32; 5], sprays: usize, skies: *const [V3; 2] }
#[repr(C)] struct Line { at: [V3; 2], r: V2, c: [V3; 2], dot: bool, hides: f32 }
#[repr(C)] struct Node { lo: V3, hi: V3, from: u32, many: u32 }
#[repr(C)] #[derive(Clone, Copy)] struct Skin { n: usize, v: *const [f32; 4], many: usize }
#[repr(C)] #[derive(Clone, Copy)] struct Noise { seed: u32, slopes: *const V3, many: usize }
#[repr(C)] struct Fire { lo: V3, hi: V3, mid: V3, blue: V3, round: f32, much: f32, r: f32, much_blue: f32, axis: [V3; 33], wide: f32, n: U3, v: *const V3, many: usize }
#[repr(C)] struct Ball { at: V3, goes: V3, r: f32, reach: f32, kind: u32, ramp: [V3; 3], px: f32, wild: f32, rise: f32, by: f32, licks: V2, rims: u32, skins: [Skin; 3], noises: [Noise; 2], celled: bool, side: usize, nears: usize, cells: usize, near: *const [u32; 3], cell: *const [f32; 4], fire: Fire }
#[repr(C)] struct Mist { lo: V3, step: f32, n: U3, heat: *const f32, many: usize, ramp: [V3; 3], glow: f32 }
#[repr(C)] struct Cast { light: usize, flame: *const u32, flames: usize, lo: V3, wide: f32, n: U3, burns: *const V3, many: usize }
#[repr(C)] struct Char { foot: V3, round: f32, high: f32, block: f32, seed: u32, breath: f32, ramp: [V3; 3], by: f32 }
#[repr(C)] struct Glows { lines: List2<Line>, moments: usize, nodes: List2<Node>, order: List2<u32>, balls: List2<Ball>, mists: List2<Mist>, casts: List2<Cast>, chars: List2<Char>, tiles: [u64; 4], lo: V3, hi: V3 }
/// A list with no room beyond it.
#[repr(C)] struct List2<T> { p: *const T, n: usize }
fn l2<T: 'static>(k: &mut Keep, v: Vec<T>) -> List2<T> { let v = unsafe { &*k.put(v) }; List2 { p: v.as_ptr(), n: v.len() } }
#[repr(C)] struct HairKind { numbers: [f32; 26], table: *const [f32; 4], many: usize }
#[repr(C)] struct Hair { parts: P, n: usize, own: List2<[u32; 3]>, kinds: List2<HairKind>, named: List2<c::Strips>, lo: V3, cell: f32, cells: U3, at: P, n_at: usize, open: *const f32, n_open: usize }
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

fn tile(k: &mut Keep, t: &rust::render::cover::Tile) -> Tile {
    let side: Vec<usize> = t.levels.iter().map(|l| l.0).collect();
    let px: Vec<P> = t.levels.iter().map(|l| l.1.as_ptr().cast()).collect();
    let (side, px) = (l2(k, side), l2(k, px));
    Tile { levels: side.n, side: side.p, px: px.p }
}
fn keep<'a>(of: P) -> &'a mut Keep { unsafe { &mut *of.cast_mut().cast() } }
extern "C" fn cover(k: P, _: M, a: *const c::Cover, out: *mut Cover) -> bool {
    let (of, tiles, open, wide) = unsafe { &*(*a).of.cast::<rust::render::cover::Cover>() }.parts();
    let k = keep(k);
    let coats: Vec<Coat> = of.coats.iter().zip(tiles).zip(open).map(|((c, t), open)| Coat {
        tile: tile(k, t), high: c.height.is_some(), metres: c.metres, up: c.up, height: c.height.unwrap_or_default(), share: c.share, patch: c.patch, ragged: c.ragged, low: c.low, bed: c.bed, path: c.path, mean: c.mean, dry: c.dry, far: c.far, open: *open }).collect();
    let coats = l2(k, coats);
    unsafe { out.write(Cover { seed: of.seed, along: of.along, is_wet: of.wet.is_some(), wide, bands: of.bands, band: of.band, streaks: of.streaks, uneven: of.uneven, wear: of.wear, dirt: of.dirt, wet: of.wet.unwrap_or(0.), stain: of.stain, rain: of.rain.unwrap_or(0.), coats: coats.p, n: coats.n }) }
    true
}
extern "C" fn water(k: P, _: M, a: *const c::Water, out: *mut Water) -> bool {
    let w = unsafe { &*(*a).of.cast::<rust::render::water::Water>() };
    let (ripples, white, by) = w.parts();
    let k = keep(k);
    unsafe { out.write(Water { falls: w.falls, ripples: tile(k, ripples), white: tile(k, white), ripple: by[0], foam: by[1], metres: [by[2], by[3]], murk: w.murk.map(|m| m.0).into(), per: w.murk.map_or(0., |m| m.1) }) }
    true
}
extern "C" fn grain(_: P, a: *const GrainAt, out: *mut Grain) -> bool {
    let g = unsafe { &*(*a).of.cast::<rust::tex::grain::Laid>() };
    let (side, px) = g.parts();
    unsafe { out.write(Grain { side, px: px.as_ptr().cast(), metres: g.metres, strength: g.strength }) }
    true
}
extern "C" fn fine(k: P, n: u32, out: *mut Fine) -> bool {
    let Some(t) = rust::tex::grain::drawn(n as u8) else { return false };
    let px: Vec<P> = t.copies().iter().map(|c| c.as_ptr().cast()).collect();
    let px = l2(keep(k), px);
    unsafe { out.write(Fine { size: t.size, side: t.copies()[0].len().isqrt(), copies: px.n, px: px.p }) }
    true
}
fn words(k: &mut Keep, w: Vec<u32>) -> (*const u32, usize) { let w = l2(k, w); (w.p, w.n) }
fn air(k: &mut Keep, a: &rust::render::volume::Air) -> *const Air {
    if a.is_empty() { return std::ptr::null() }
    let places = |p: (U3, V3, V3)| Places { n: p.0, lo: p.1, per: p.2 };
    let mut o: Air = unsafe { std::mem::zeroed() };
    if let Some((h, p)) = a.haze() {
        let layers = l2(k, h.layers.iter().map(|l| HazeLayer { thick: l.thick, color: l.color, far: l.far.into(), lies: l.low.is_some(), low: l.low.unwrap_or_default(), uneven: l.uneven, billows: l.billows, seed: l.seed }).collect());
        o.haze = k.put(Haze { mid: h.mid, reach: h.reach, ahead: h.ahead, layers: List { p: layers.p.cast_mut(), n: layers.n, cap: layers.n }, sharp: h.turns.0, turns: h.turns.1, turned: h.turns.2 });
        o.places = places(p);
    }
    let clouds: Vec<Hung> = a.clouds().map(|h| {
        let (p, c) = (h.puff, &h.puff.cloud);
        let cloud = k.put(Cloud { n: c.n, lo: c.lo, step: c.step, thick: List::of(&c.thick), heat: List::of(&c.heat), blocks: List::of(&c.blocks), wide: c.wide, lost: false });
        let puff = k.put(Puff { cloud, at: p.at, size: p.size, thick: p.thick, color: p.color, ahead: p.ahead, fire: p.fire, glow: p.glow });
        let (flame, flames) = h.fire.map_or((std::ptr::null(), 0), |f| words(k, f.1.words().to_vec()));
        Hung { puff, soft: h.soft.0.as_ptr(), soft_n: h.soft.1, lo: h.ends[0], hi: h.ends[1], step: h.step, eye: places(h.eye), coarse: places(h.coarse), light: h.fire.map_or(usize::MAX, |f| f.0), flame, flames }
    }).collect();
    let clouds = l2(k, clouds);
    (o.clouds, o.n) = (clouds.p, clouds.n);
    let (stir, fine) = a.stir();
    (o.stir, o.stirs, o.fine, o.rounds) = (stir.as_ptr(), stir.len(), fine, a.rounds());
    k.put(o)
}
fn far(k: &mut Keep, f: &rust::render::far::Net) -> *const Far {
    let (n, words, stir, spray, skies) = f.parts();
    let spray = l2(k, spray);
    k.put(Far { n, words, shafts: f.shafts(), stir: stir.as_ptr(), stirs: stir.len(), spray: spray.p, sprays: spray.n, skies: skies.as_ptr() })
}
fn glows(k: &mut Keep, g: &rust::fx::Glows) -> *const Glows {
    let p = g.parts();
    let balls: Vec<Ball> = p.balls.iter().map(|(b, goes)| {
        let o = b.own.as_ref().expect("a ball with its paint");
        let mut a: Ball = unsafe { std::mem::zeroed() };
        (a.at, a.goes, a.r, a.reach, a.ramp, a.px, a.wild, a.rise, a.by, a.licks, a.rims) = (b.at, *goes, b.r, b.reach, o.ramp, o.px, o.wild, o.rise, o.by, o.licks, o.rims);
        a.kind = match &o.fire { Some(f) => 2 + f.smoke as u32, None if o.bed => 4, None => o.shield as u32 };
        for (a, s) in a.skins.iter_mut().zip(&o.skins) { let (n, v) = s.parts(); *a = Skin { n, v: v.as_ptr(), many: v.len() } }
        for (a, s) in a.noises.iter_mut().zip(&o.noises) { let (seed, v) = s.parts(); *a = Noise { seed, slopes: v.as_ptr(), many: v.len() } }
        if let Some(t) = &o.cells { (a.celled, a.side, a.nears, a.cells, a.near, a.cell) = (true, t.side, t.near.len(), t.cells.len(), t.near.as_ptr(), t.cells.as_ptr()) }
        if let Some(f) = &o.fire {
            (a.fire.lo, a.fire.hi, a.fire.mid, a.fire.blue, a.fire.round, a.fire.much, a.fire.r, a.fire.much_blue, a.fire.axis) = (f.lo, f.hi, f.mid, f.blue, f.round, f.much, f.r, f.much_blue, f.axis.0);
            if let Some(b) = &f.boxes { (a.fire.wide, a.fire.n, a.fire.v, a.fire.many) = (b.wide, b.n, b.v.as_ptr().cast(), b.v.len() * std::mem::size_of_val(&b.v[0]) / 12) }
        }
        a
    }).collect();
    let casts: Vec<Cast> = p.casts.iter().map(|(light, flame, lo, wide, n, burns)| { let (flame, flames) = words(k, flame.words().to_vec()); Cast { light: *light, flame, flames, lo: *lo, wide: *wide, n: *n, burns: burns.as_ptr().cast(), many: burns.len() } }).collect();
    let lines: Vec<Line> = p.lines.iter().map(|l| Line { at: l.at, r: l.r, c: l.c, dot: l.dot, hides: l.hides }).collect();
    let nodes: Vec<Node> = p.nodes.iter().map(|n| Node { lo: n.0, hi: n.1, from: n.2, many: n.3 }).collect();
    let mists: Vec<Mist> = p.mists.iter().map(|m| Mist { lo: m.lo, step: m.step, n: m.n, heat: m.heat.as_ptr(), many: m.heat.len(), ramp: m.ramp, glow: m.glow }).collect();
    let chars: Vec<Char> = p.chars.iter().map(|c| Char { foot: c.foot, round: c.round, high: c.high, block: c.block, seed: c.seed, breath: c.breath, ramp: c.ramp, by: c.by }).collect();
    let mut o = Glows { lines: l2(k, lines), moments: p.moments, nodes: l2(k, nodes), order: List2 { p: p.order.as_ptr(), n: p.order.len() }, balls: l2(k, balls), mists: l2(k, mists), casts: l2(k, casts), chars: l2(k, chars), tiles: rust::fx::char::tiles(), lo: p.ends[0], hi: p.ends[1] };
    o.lines.n = p.many;
    k.put(o)
}
fn hair(k: &mut Keep, h: &rust::render::hair::Comb) -> *const Hair {
    let (parts, own, kinds, grid) = h.lists();
    let kinds: Vec<HairKind> = kinds.into_iter().map(|(numbers, table)| { let t = l2(k, table); HairKind { numbers, table: t.p, many: t.n } }).collect();
    let named: Vec<c::Strips> = h.named.iter().map(|s| c::Strips { dense: s.dense, shine: s.shine, wet: s.wet, thin: s.thin, kind: s.kind.unwrap_or(u32::MAX) }).collect();
    let o = Hair { parts: parts.as_ptr().cast(), n: parts.len(), own: l2(k, own), kinds: l2(k, kinds), named: l2(k, named), lo: grid.lo, cell: grid.cell, cells: grid.n, at: grid.at.as_ptr().cast(), n_at: grid.at.len(), open: grid.open.as_ptr(), n_open: grid.open.len() };
    k.put(o)
}
fn why(e: &[u8; 240]) -> String { String::from_utf8_lossy(&e.iter().copied().take_while(|b| *b != 0).collect::<Vec<u8>>()).into_owned() }

/// By the C alone.
pub fn c(job: &Job, mem: &mut Mem, k: &mut Keep) -> Result<CDone, String> {
    let moments: Vec<List<c::Thing>> = job.moments.iter().map(|m: &&[Thing]| { let v: Vec<c::Thing> = m.iter().map(|t| scenes::thing(t, k)).collect(); let v = l2(k, v); List { p: v.p.cast_mut(), n: v.n, cap: v.n } }).collect();
    let moments = l2(k, moments);
    let lights = l2(k, job.lights.iter().map(parts::light).collect());
    let of = &raw const *k;
    let motes = l2(k, job.motes.iter().map(|h| Hangs { at: h.at, far: h.far, from: h.from, way: h.way, to: h.to, which: h.which, seed: h.seed, lit: h.lit }).collect());
    let mut shot = scenes::c_shot(job.shot);
    if let Some(u) = job.shot.until { shot.until = unsafe { shoot_now() } + u.saturating_duration_since(std::time::Instant::now()).as_secs_f64().max(1e-9) }
    let j = CJob {
        moments: List { p: moments.p.cast_mut(), n: moments.n, cap: moments.n }, least: job.least, tables: scenes::tables(), opens: k.put(Opens { of: of.cast(), cover, water, grain, tile: fine }), air: air(k, job.air), hair: job.hair.map_or(std::ptr::null(), |h| hair(k, h)),
        plate: job.sky.map_or(std::ptr::null(), |s| { let (n, px) = s.0.parts(); k.put(Plate { n, px: List::of(px) }) }), far: job.sky.and_then(|s| s.1).map_or(std::ptr::null(), |f| far(k, f)), glows: job.glows.map_or(std::ptr::null(), |g| glows(k, g)),
        lights: lights.p, n: lights.n, world: k.put(parts::world(job.world)), catch: job.catch.map_or(Catch::default(), |c| Catch { is: true, z: c.z, color: c.color }), eye: k.put(parts::eye(job.eye)), shot: k.put(shot),
        pooled: job.pool.is_some(), mid: job.pool.unwrap_or_default().0, reach: job.pool.unwrap_or_default().1, glow: job.glow, motes: motes.p, n_motes: motes.n, relief: job.relief.is_some(), span: job.relief.unwrap_or_default(), most: job.most.unwrap_or(0), pieces: job.pieces,
        stop: std::ptr::null(), threads: 2,
    };
    let (mut out, mut w): (CDone, _) = unsafe { (std::mem::zeroed(), [0u8; 240]) };
    if unsafe { gpu_film(mem, &j, &mut out, &mut w) } { Ok(out) } else { Err(why(&w)) }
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
pub static LISTED: std::sync::atomic::AtomicUsize = std::sync::atomic::AtomicUsize::new(0);
pub static DRAWN: std::sync::atomic::AtomicUsize = std::sync::atomic::AtomicUsize::new(0);
pub static REFUSED: std::sync::atomic::AtomicUsize = std::sync::atomic::AtomicUsize::new(0);

pub static LAST: std::sync::LazyLock<std::sync::Mutex<rust::render::shoot::Film>> = std::sync::LazyLock::new(Default::default);

/// The Rust's own film against another of the same.
pub fn alike(what: &str, a: &Done, b: &Done) {
    same!((&a.film.light, &a.film.clear, &a.film.subject, &a.film.shade, &a.film.glow), (&b.film.light, &b.film.clear, &b.film.subject, &b.film.shade, &b.film.glow), "{what}");
    same!((a.film.mean, a.film.top, a.film.noise, a.film.worst, a.film.done), (b.film.mean, b.film.top, b.film.noise, b.film.worst, b.film.done), "{what}: numbers");
}
pub fn film(job: &Job) -> Result<Done, String> {
    use std::sync::atomic::Ordering::Relaxed;
    let what = format!("picture {} at {:?}", DRAWN.fetch_add(1, Relaxed), job.shot.size);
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
    let r = rust::render::gpu::film(job);
    if std::env::var_os("TWICE").is_some() { if let (Ok(a), Ok(b)) = (&r, &rust::render::gpu::film(job)) { alike(&format!("{what}, the Rust twice"), a, b) } }
    if let Ok(a) = &r { *LAST.lock().unwrap() = a.film.clone() }
    let (mut mem, mut k) = (Mem::new(), Keep::default());
    let mut held = rust::render::gpu::card::hold().expect("the card it was just drawn by");
    if !own.is_null() { unsafe { gpu_let(own) } }
    let c = c(job, &mut mem, &mut k);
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
            if job.shot.until.is_none() { scenes::film(&what, &a.film, &b.film, false) }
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
