//! The air of a picture in C (`c/render/volume.c`) beside `src/render/volume.rs`: haze, smoke and fire as draw.rs asks for them, lit by the C
//! in the C's own scene, and each number of it held against the Rust's.
#![allow(dead_code)]
#[path = "c_render/c.rs"]
#[macro_use]
mod c;
#[path = "c_gpu/lists.rs"]
mod lists;
#[path = "c_render/parts.rs"]
mod parts;
#[path = "c_render/scenes.rs"]
mod scenes;
#[path = "c_render/skies.rs"]
mod skies;
// ------------------------------------------------------------------ as they are asked for
#[path = "c_render/hairs.rs"]
mod hairs;
#[path = "c_render/asked.rs"]
mod asked;
#[allow(unused_imports)]
use relay_art::*;
#[path = "../src/render"]
#[allow(dead_code, unused_imports)]
mod render {
    pub use relay_art::render::*;
    pub mod scene { pub use crate::scenes::Both as Scene; pub use relay_art::render::scene::{cast, Catch, Thing}; }
    pub mod shoot { pub use crate::develop; pub use relay_art::render::shoot::{Film, Print, Shot, Tone}; }
    pub mod draw;
    pub mod calls;
    pub mod around;
    pub mod shaped;
}
mod service {
    pub use relay_art::service::{fail, inside, write_atomic};
    pub struct Service(pub relay_art::service::Service);
    impl Service { pub fn read_recipe(root: &std::path::Path, rel: &str) -> Result<(std::path::PathBuf, String), serde_json::Value> { relay_art::service::Service::read_recipe(root, rel) } }
    impl std::ops::Deref for Service { type Target = relay_art::service::Service; fn deref(&self) -> &Self::Target { &self.0 } }
}

use c::{List, MaybeV3, Mem, M, P, V3_};
use parts::Luck;
use relay_art::render::eye::Eye;
use relay_art::render::shoot::{Film, Shot};
use relay_art::render::volume::{Air as RAir, Fire, Haze, Puff, Who};
use relay_mesh::math::{add, mul, V3};
use scenes::Both;
use serde_json::{json, Value};
use std::sync::atomic::{AtomicUsize, Ordering::Relaxed};

#[repr(C)] #[derive(Clone, Copy)] struct CLayer { thick: f32, color: V3, far: MaybeV3, lies: bool, low: [f32; 2], uneven: f32, billows: f32, seed: u32 }
#[repr(C)] #[derive(Clone, Copy)] struct CHaze { mid: V3, reach: f32, ahead: f32, layers: List<CLayer>, sharp: V3, turns: V3, turned: f32 }
#[repr(C)] #[derive(Clone, Copy)] struct CPuff { cloud: *const CCloud, at: V3, size: f32, thick: f32, color: V3, ahead: f32, fire: [V3; 2], glow: f32 }
#[repr(C)] #[derive(Clone, Copy)] struct CCloud { n: [usize; 3], lo: V3, step: f32, thick: List<f32>, heat: List<f32>, blocks: List<f32>, wide: [usize; 3], lost: bool }
#[repr(C)] #[derive(Clone, Copy)] struct CRoom { n: [usize; 3], lo: V3, per: V3, v: List<[f32; 4]> }
#[repr(C)] #[derive(Clone, Copy)] struct CNet { is: bool, eye: c::Eye, n: [usize; 3], near: f32, far: f32, v: List<[f32; 4]>, sums: List<[f32; 4]> }
#[repr(C)] #[derive(Clone, Copy)] struct CHung { puff: CPuff, soft: List<f32>, soft_n: [usize; 3], lo: V3, hi: V3, step: f32, eye: CRoom, lamps: CRoom, rest: CRoom, fire: P, light: usize }
#[repr(C)] struct CAir { mem: M, threads: u32, hazy: bool, haze: CHaze, net: CNet, lamps: CRoom, rest: CRoom, hung: List<CHung>, stir: P, fine: f32, told: c::Air }
extern "C" {
    fn volume_air(m: M, haze: *const CHaze, puffs: *const CPuff, n: usize, fine: f32, threads: u32) -> *mut CAir;
    fn volume_empty(a: *const CAir) -> bool;
    fn volume_bytes(a: *const CAir) -> usize;
    fn volume_lamps(a: *mut CAir, lights: *mut List<c::Light>, most: usize);
    fn volume_light(a: *mut CAir, s: *const c::Scene, eye: *const c::Eye, size: *const [u32; 2], rules: *const c::Rules, seed: u32);
    fn volume_told(a: *const CAir) -> *const c::Air;
    fn volume_lets(a: *const CAir, o: V3_, d: V3_, far: f32) -> f32;
    fn volume_along(a: *const CAir, o: V3_, d: V3_, far: f32, who: u32, odds: *const f32, pdf: f32, u: f32) -> c::AirWay;
}
macro_rules! room { ($a:expr, $b:expr, $($w:tt)+) => { same!(($a.n, $a.lo, $a.per, &$a.v), ($b.n, $b.lo, $b.per, $b.v), $($w)+) } }

static NOW: std::sync::Mutex<String> = std::sync::Mutex::new(String::new());
static MET: [AtomicUsize; 6] = [const { AtomicUsize::new(0) }; 6];
static TOOK: std::sync::Mutex<[f64; 2]> = std::sync::Mutex::new([0.; 2]);

fn given(haze: &Option<Haze>, puffs: &[Puff]) -> (Vec<CLayer>, Option<CHaze>, Vec<Box<CCloud>>, Vec<CPuff>) {
    let layers: Vec<CLayer> = haze.iter().flat_map(|h| &h.layers).map(|l| CLayer { thick: l.thick, color: l.color, far: l.far.into(), lies: l.low.is_some(), low: l.low.unwrap_or_default(), uneven: l.uneven, billows: l.billows, seed: l.seed }).collect();
    let h = haze.as_ref().map(|h| CHaze { mid: h.mid, reach: h.reach, ahead: h.ahead, layers: List::of(&layers), sharp: h.turns.0, turns: h.turns.1, turned: h.turns.2 });
    let clouds: Vec<Box<CCloud>> = puffs.iter().map(|p| { let c = &p.cloud; Box::new(CCloud { n: c.n, lo: c.lo, step: c.step, thick: List::of(&c.thick), heat: List::of(&c.heat), blocks: List::of(&c.blocks), wide: c.wide, lost: c.lost }) }).collect();
    let p = puffs.iter().zip(&clouds).map(|(p, c)| CPuff { cloud: &**c, at: p.at, size: p.size, thick: p.thick, color: p.color, ahead: p.ahead, fire: p.fire, glow: p.glow }).collect();
    (layers, h, clouds, p)
}
/// The two of them, place by place.
fn alike(what: &str, r: &RAir, a: &CAir) {
    room!(r.lamps, a.lamps, "{what}: the lamps' light in the haze");
    room!(r.rest, a.rest, "{what}: the rest in the haze");
    same!(r.net.is_some(), a.net.is, "{what}: whether there is a net");
    if let Some(n) = &r.net { same!((n.n, n.near, n.far, &n.sums), (a.net.n, a.net.near, a.net.far, a.net.sums), "{what}: the net") }
    same!(r.hung.len(), a.hung.n, "{what}");
    for (k, (h, b)) in r.hung.iter().zip(a.hung.get()).enumerate() {
        same!((&h.soft, h.soft_n, h.lo, h.hi, h.step), (b.soft, b.soft_n, b.lo, b.hi, b.step), "{what}: cloud {k}");
        room!(h.eye, b.eye, "{what}: cloud {k} to the eye");
        room!(h.lamps, b.lamps, "{what}: cloud {k}, the lamps");
        room!(h.rest, b.rest, "{what}: cloud {k}, the rest");
        same!(h.fire.as_ref().map(|f| f.0), (!b.fire.is_null()).then_some(b.light), "{what}: cloud {k}, its fire");
    }
    same!((r.is_empty(), r.bytes()), unsafe { (volume_empty(a), volume_bytes(a)) }, "{what}: how much it holds");
}
/// Rays through it, whoever asks.
fn rays(what: &str, r: &RAir, a: &CAir, eye: &Eye, lights: &relay_art::render::light::Lights, n: usize, l: &mut Luck) {
    let (mid, reach) = r.haze.as_ref().map(|h| (h.mid, h.reach)).or(r.hung.first().map(|h| (mul(add(h.lo, h.hi), 0.5), h.puff.size))).unwrap_or(([0.; 3], 1.));
    for i in 0..n {
        let (o, d) = match i % 3 {
            0 => eye.ray_at(l.one(), l.one(), 0.5, || [0.5; 2]),
            1 => (add(mid, r_v3(l, reach)), l.way()),
            _ => (add(mid, r_v3(l, reach * 1.5)), { let mut d = [0.; 3]; d[l.of(3)] = if l.odd(2) { 1. } else { -1. }; d }),
        };
        let far = if l.odd(3) { f32::MAX } else { l.by(0., 3.) * reach };
        same!(r.lets(o, d, far), unsafe { volume_lets(a, V3_(o), V3_(d), far) }, "{what}: lets, ray {i}");
        let (odds, pdf, u) = (lights.odds(o, None), l.by(0., 0.5), if l.odd(3) { 1. } else { l.one() });
        for (k, who) in [Who::Eye, Who::Path(Fire::None), Who::Path(Fire::All), Who::Path(Fire::Share(&odds, pdf)), Who::Self_].into_iter().enumerate() {
            let w = r.along(o, d, far, who, u);
            let b = unsafe { volume_along(a, V3_(o), V3_(d), far, k as u32, odds.of.as_ptr(), pdf, u) };
            same!((w.lets, w.light, w.fire), (b.lets, b.light, b.fire), "{what}: ray {i} from {o:?} to {d:?}, asked by {k}");
        }
    }
}
fn r_v3(l: &mut Luck, by: f32) -> V3 { [0; 3].map(|_| l.by(-by, by)) }

/// Its air made anew by both, lit by both, each in its own scene.
/// A pointer and no `&`: through one of those nothing may be written, and the compiler then keeps what was there before.
pub fn develop(scene: *const Both, eye: &Eye, shot: &Shot, glow: bool) -> Film {
    let b = unsafe { &mut *scene.cast_mut() };
    if b.rust.air.is_some() { lit(b, eye, shot) }
    relay_art::render::shoot::develop(&b.rust, eye, &Shot { until: None, ..*shot }, glow)
}
fn lit(b: &mut Both, eye: &Eye, shot: &Shot) {
    let what = NOW.lock().unwrap().clone();
    let old = b.rust.air.take().unwrap();
    // The light of matte places is gathered after the air is lit, and is not there yet when it is.
    let pool = b.rust.pool.take();
    b.hand_in();
    let (haze, puffs, fine): (_, Vec<Puff>, _) = (old.haze.clone(), old.hung.iter().map(|h| h.puff.clone()).collect(), old.fine);
    let first = old.hung.iter().filter_map(|h| h.fire.as_ref().map(|f| f.0)).min();
    for (n, is) in MET.iter().zip([true, haze.is_some(), !puffs.is_empty(), first.is_some(), puffs.len() > 1, b.rust.goes.is_some()]) { n.fetch_add(is as usize, Relaxed); }
    let (_layers, h, _clouds, p) = given(&haze, &puffs);
    let mut l = Luck(shot.seed as u64 + 9);
    let odd = l.0 + MET[0].load(Relaxed) as u64;
    let threads = if odd % 2 == 0 { 1 } else { 8 };
    let mut mem = Mem::new();
    let mut r = RAir::new(haze, puffs, fine);
    let a = unsafe { &mut *volume_air(&mut *mem, h.as_ref().map_or(std::ptr::null(), |h| h), p.as_ptr(), p.len(), fine, threads) };
    alike(&format!("{what}, dark"), &r, a);
    lists::told_air(&what, &r, &raw mut *mem, (a as *const CAir).cast());
    // What burns, among as many lights as there were before it.
    let before = first.unwrap_or(0);
    let mut ls = b.rust.lights.list[..before].to_vec();
    r.lamps(&mut ls, 26);
    let mut cl: List<c::Light> = unsafe { std::mem::zeroed() };
    let had: Vec<c::Light> = ls[..before].iter().map(parts::light).collect();
    let mut all = had.clone();
    all.reserve_exact(40);
    (cl.p, cl.n, cl.cap) = (all.as_mut_ptr(), all.len(), all.capacity());
    unsafe { volume_lamps(a, &mut cl, 26) };
    same!(ls.len(), cl.n, "{what}: how many lights");
    let theirs = unsafe { std::slice::from_raw_parts_mut(b.c.lights.list.p, b.c.lights.list.n) };
    for (i, (x, y)) in ls.iter().zip(cl.get()).enumerate().skip(before) {
        let x = parts::light(x);
        same!((x.at, x.glow, x.seen, x.ghost, x.kind, x.fire.glow), (y.at, y.glow, y.seen, y.ghost, y.kind, y.fire.glow), "{what}: light {i}");
        for _ in 0..300 {
            let (p, n, u) = (add(a.hung.get()[0].puff.at, r_v3(&mut l, 1.5)), l.way(), [l.one(), l.one()]);
            let (mut s, mut t) = (c::Aim::default(), c::Aim::default());
            let (sa, ta) = unsafe { (c::light_aim(&x, V3_(p), c::V2_(u), &mut s), c::light_aim(y, V3_(p), c::V2_(u), &mut t)) };
            same!((sa, s.way, s.far, s.glow, s.pdf, s.sole, s.deep), (ta, t.way, t.far, t.glow, t.pdf, t.sole, t.deep), "{what}: light {i} aimed for");
            same!(unsafe { c::light_worth(&x, V3_(p), &n) }, unsafe { c::light_worth(y, V3_(p), &n) }, "{what}: light {i}'s worth");
        }
        theirs[i] = *y;
    }
    rays(&format!("{what}, dark"), &r, a, eye, &b.rust.lights, 1000, &mut l);
    b.rust.air = Some(Box::new(r));
    b.c.air = unsafe { volume_told(a) };
    // While there is no light in it yet, a path knows only what it hides.
    b.paths(&format!("{what}, dark"), eye, &shot.rules, 40, odd ^ 5);
    let on = rayon::ThreadPoolBuilder::new().num_threads(threads as usize).build().unwrap();
    let t = std::time::Instant::now();
    on.install(|| b.rust.light_air(eye, shot.size, &shot.rules, shot.seed));
    let rust = t.elapsed().as_secs_f64();
    let t = std::time::Instant::now();
    unsafe { volume_light(a, &b.c, &parts::eye(eye), &shot.size, &scenes::rules(&shot.rules), shot.seed) };
    let mut took = TOOK.lock().unwrap();
    (took[0], took[1]) = (took[0] + rust, took[1] + t.elapsed().as_secs_f64());
    drop(took);
    let r = b.rust.air.as_ref().unwrap();
    same!(r.ready(), a.told.ready, "{what}: ready");
    alike(&format!("{what}, lit"), r, a);
    rays(&what, r, a, eye, &b.rust.lights, 3000, &mut l);
    // And paths through it, all of them the C's.
    b.paths(&what, eye, &shot.rules, 60, odd);
    b.c.air = std::ptr::null();
    c::same_said();
    (b.rust.air, b.rust.pool) = (Some(old), pool);
}

fn asked(name: &str, asks: Vec<Value>) {
    static ALONE: std::sync::Mutex<()> = std::sync::Mutex::new(());
    let _one = ALONE.lock().unwrap_or_else(|e| e.into_inner());
    let d = std::path::Path::new(env!("CARGO_MANIFEST_DIR")).join(format!("target/against/room-air-{name}"));
    let _ = std::fs::remove_dir_all(&d);
    std::fs::create_dir_all(&d).unwrap();
    for f in std::fs::read_dir("recipes").unwrap() { let f = f.unwrap(); std::fs::copy(f.path(), d.join(f.file_name())).unwrap(); }
    std::fs::write(d.join("a.star"), "a = Asset(\"SM_Block\")\na.box((.3, .3, .3), at=(0, 0, .15), mat=\"Gold\")\na.done()\n").unwrap();
    let s = service::Service(relay_art::service::Service::new(Default::default()));
    for more in asks {
        let mut v = json!({"path": "a.star", "of": "SM_Block", "size": 48, "samples": 2, "seconds": 600, "fresh": true, "gpu": false, "draft": true});
        v.as_object_mut().unwrap().extend(more.as_object().unwrap().clone());
        *NOW.lock().unwrap() = more.to_string();
        let t = std::time::Instant::now();
        if let Err(e) = service::Service::op_render(&s, &d, &v) { panic!("{more}: {e}") }
        if t.elapsed().as_secs() > 9 { println!("{more}: {:.0?}", t.elapsed()) }
    }
    let m: Vec<usize> = MET.iter().map(|m| m.swap(0, Relaxed)).collect();
    let t = std::mem::take(&mut *TOOK.lock().unwrap());
    println!("{name}: {} airs, with haze {}, clouds {}, fire {}, some clouds {}, things that go about {}: {} numbers alike; lit in {:.2} s by the Rust, {:.2} s by the C", m[0], m[1], m[2], m[3], m[4], m[5], c::held_by_all(), t[0], t[1]);
}
#[test]
fn haze_of_every_mood() {
    let mut v: Vec<Value> = relay_art::render::mood::MOODS.iter().map(|p| json!({"mood": p})).collect();
    v.extend([json!({"haze": 1}), json!({"haze": 0.6, "light": "night"}), json!({"fog": {"much": 1, "low": 0.3, "uneven": 1}, "camera": {"flat": true}}), json!({"haze": {"much": 0.4, "far": [0.2, 0.3, 0.9], "uneven": 0.8}, "fog": 0.5, "size": [64, 30]})]);
    asked("haze", v);
    println!("{}", lists::told());
}
#[test]
fn smoke_of_every_kind() {
    let mut v: Vec<Value> = relay_art::fluid::plume::KINDS.iter().map(|p| json!({"smoke": {"from": [0, 0, 0.3], "kind": p, "size": 0.6}})).collect();
    v.push(json!({"smoke": [{"from": [0.4, 0, 0], "kind": "fire", "size": 0.8}, {"from": [-0.4, 0, 0.1], "kind": "fire", "size": 0.5}, {"from": [0, 0.3, 0]}], "haze": 0.8, "light": "night"}));
    v.push(json!({"of": [{"of": "SM_Block", "spin": [0, 0, 400], "speed": [2, 0, 0]}], "shutter": 0.8, "smoke": {"from": [0, 0, 0.3], "kind": "fire", "size": 0.6}, "haze": 0.5}));
    asked("smoke", v);
}
#[test]
fn smoke_of_an_explosion() {
    asked("explosion", vec![json!({"effects": [{"kind": "explosion", "size": 1.5, "at": [0, 0, 0.5]}]}), json!({"effects": [{"kind": "explosion", "size": 2, "at": [0, 0, 0.5]}], "light": "night", "haze": 0.6, "smoke": {"from": [0.5, 0, 0], "kind": "fire", "size": 0.5}})]);
}
#[test]
fn air_as_a_picture_wants_it() { asked("fine", vec![json!({"draft": false, "haze": 0.7, "smoke": {"from": [0, 0, 0.3], "kind": "fire", "size": 0.6}})]) }
#[test]
fn skies_told_to_an_engine() { skies::aloft() }
