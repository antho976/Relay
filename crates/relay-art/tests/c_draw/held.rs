//! `draw` of `src/render/draw.rs` in the place of the Rust's: it draws by both, and holds what they made against each other.
use crate::c::{self, List, Mem, V3_};
use crate::convert::{self, list, name, CAsk, CFx, CThing, Name, Text};
use crate::parts::{self, Keep};
use crate::scenes::{mesh, tables};
use relay_art::fx::FxAsk;
use relay_art::render::ask::Ask;
use relay_art::render::draw::{self, Cell, Drawn, Given};
use relay_art::render::light::World;
use relay_art::render::material::Material;
use relay_art::rig::Clip;
use relay_mesh::math::V3;
use serde_json::Value;
use std::ffi::{c_char, c_void, CStr};
use std::sync::atomic::{AtomicUsize, Ordering::Relaxed};
use std::sync::Mutex;

pub type P = *const c_void;
#[repr(C)] #[derive(Clone, Copy)] pub struct CClip { name: Name, length: f32, round: bool }
#[repr(C)] #[derive(Clone, Copy)] pub struct Pose { pub clip: i32, pub time: f32, pub off: f32 }
#[repr(C)] #[derive(Clone, Copy)] pub struct Groom { varied: bool, cm: f32, wide: f32, roots: usize }
pub type S = *mut Mem;
#[repr(C)]
pub struct Body {
    mesh: extern "C" fn(P, S, Pose, *mut c::CMesh) -> bool, pub joint: extern "C" fn(P, Text, *mut u32) -> bool, pub bone: extern "C" fn(P, Pose, u32) -> V3_, pub mount: extern "C" fn(P, Pose, Text, u32, *mut V3, S, *mut Name) -> bool,
    pub holds: extern "C" fn(P, u32) -> u32, points: extern "C" fn(P, S, Pose, *const u32, usize, *mut V3), moments: extern "C" fn(P, S, i32, u32) -> List<f32>,
    grooms: usize, groom: extern "C" fn(P, usize) -> Groom, guides: extern "C" fn(P, S, Pose, usize) -> List<V3>, strands: extern "C" fn(P, S, Pose, usize, usize, *mut crate::hairs::CTress),
}
#[repr(C)] pub struct CModel { name: Name, pub mesh: c::CMesh, pub mats: List<Name>, pub named: List<Name>, parts: List<Name>, pub joints: List<Name>, clips: List<CClip>, pub thing: bool, poses: bool, pub of: P, pub body: *const Body }
#[repr(C)] struct CGiven { model: *const CModel, combed: *const CModel, mats: List<c::Material>, ask: CThing, put: [[f64; 4]; 3], beside: bool, carried: P, place: Option<extern "C" fn(P, f32) -> [[f64; 4]; 3]>, many: List<c::Twin> }
#[repr(C)] struct Kit { star: *mut c_void, tables: P, keep: P, threads: u32, stop: P, stop_of: P, shelf: P }
#[repr(C)] #[derive(Clone, Copy)] pub struct CTook { m: S, rest: [u64; 40] }
#[repr(C)] struct CDrawn { print: c::Print, has_glow: bool, has_relief: bool, glow: c::Print, relief: c::Relief, sheet: P, film: List<c::Print>, report: P, took: CTook }
#[repr(C)] struct JsonOut { m: S, to: List<u8>, pretty: bool, first: bool, keyed: bool, deep: u32 }
extern "C" {
    fn star_open(m: S, r: P) -> *mut c_void;
    fn draw_ask(m: S, kit: *const Kit, given: *const CGiven, n: usize, fx: *const CFx, fxs: usize, ask: *const CAsk, world: *const c::World, floor: *const c::Material, out: *mut CDrawn, why: *mut Name) -> bool;
    fn stuff_doc_put(o: *mut JsonOut, d: P);
}

// ------------------------------------------------------------------ a figure, answered by the Rust
/// What was made for the C while it draws.
static HELD: Mutex<Vec<Held>> = Mutex::new(Vec::new());
struct Held(#[allow(dead_code)] Box<dyn std::any::Any>);
unsafe impl Send for Held {}
fn hold<T: 'static>(t: Vec<T>) -> List<T> { let b = Box::new(t); let l = List::of(&b); HELD.lock().unwrap().push(Held(b)); l }
/// The thing with no time and no place of its own.
struct Still(Given);
fn still<'a>(of: P) -> &'a Given { unsafe { &(*of.cast::<Still>()).0 } }
fn clip(g: &Given, at: Pose) -> Option<&Clip> { (at.clip >= 0).then(|| &g.figure.clips[at.clip as usize]) }
fn cell(at: Pose) -> Cell { Cell { turn: 0., frame: 0, time: at.time, rate: 0., off: at.off } }
fn str<'a>(t: Text) -> &'a str { std::str::from_utf8(unsafe { std::slice::from_raw_parts(t.p, t.n) }).unwrap() }
extern "C" fn b_mesh(of: P, _: S, at: Pose, out: *mut c::CMesh) -> bool {
    let g = still(of);
    let mut k = Keep::default();
    let m = mesh(&g.mesh(clip(g, at), &cell(at)), &mut k);
    unsafe { *out = *m };
    HELD.lock().unwrap().push(Held(Box::new(k)));
    true
}
extern "C" fn b_joint(of: P, n: Text, out: *mut u32) -> bool { match still(of).figure.joint(str(n)) { Some(j) => { unsafe { *out = j as u32 }; true } None => false } }
extern "C" fn b_bone(of: P, at: Pose, j: u32) -> V3_ { let g = still(of); V3_(relay_art::rig::globals(&g.figure.joints, &g.pose(clip(g, at), &cell(at)).0)[j as usize].t) }
/// A place on a bone of `f` as it stands, by itself.
pub fn placed(f: &relay_art::rig::Figure, n: &str) -> Result<V3, String> {
    let g = Given { figure: std::sync::Arc::new(f.clone()), combed: None, mats: Vec::new(), ask: relay_art::render::ask::ThingAsk::plain("the thing itself"), put: relay_mesh::math::Xf([[1., 0., 0., 0.], [0., 1., 0., 0.], [0., 0., 1., 0.]]), beside: false, carried: None, many: Default::default() };
    draw::find(n, &[g], &[None], &cell(Pose { clip: -1, time: 0., off: 0. })).map(|p| p.0)
}
extern "C" fn b_mount(of: P, at: Pose, n: Text, _: u32, out: *mut V3, _: S, why: *mut Name) -> bool {
    let g = still(of);
    let own = Given { ask: relay_art::render::ask::ThingAsk::plain("the thing itself"), ..g.clone() };
    match draw::find(str(n), &[own], &[clip(g, at)], &cell(at)) { Ok(p) => { unsafe { *out = p.0 }; true } Err(e) => { unsafe { *why = name(&e) }; false } }
}
extern "C" fn b_holds(of: P, v: u32) -> u32 { still(of).figure.skin.get(v as usize).map_or(0, |h| h[0].0) as u32 }
extern "C" fn b_points(of: P, _: S, at: Pose, some: *const u32, n: usize, out: *mut V3) {
    let g = still(of);
    let p = g.figure.points(&g.pose(clip(g, at), &cell(at)).0, unsafe { std::slice::from_raw_parts(some, n) });
    unsafe { std::slice::from_raw_parts_mut(out, n) }.copy_from_slice(&p);
}
extern "C" fn b_moments(of: P, _: S, i: i32, most: u32) -> List<f32> { let g = still(of); hold(relay_art::rig::watch::moments(&g.figure, &g.figure.clips[i as usize], most as usize)) }
extern "C" fn b_groom(of: P, i: usize) -> Groom { let g = &still(of).figure.grooms[i]; Groom { varied: g.varied, cm: g.cm, wide: g.style.wide, roots: g.roots.len() } }
extern "C" fn b_guides(of: P, _: S, at: Pose, i: usize) -> List<V3> { let g = still(of); hold(g.guides(clip(g, at), &cell(at))[i].1.points().to_vec()) }
extern "C" fn b_strands(of: P, _: S, at: Pose, i: usize, fewer: usize, out: *mut crate::hairs::CTress) {
    let g = still(of);
    let (groom, posed) = g.guides(clip(g, at), &cell(at)).swap_remove(i);
    let s = Box::new(groom.strands(&posed, fewer));
    let lock: Box<Vec<u32>> = Box::new(s.which.iter().map(|i| groom.roots[*i as usize].lock[0]).collect());
    unsafe { *out = crate::hairs::c_tress(&relay_art::render::hair::Tress { strands: &s, look: &groom.look, tones: &groom.tones, seed: groom.seed, lock: &lock, thin: groom.thin() }) };
    let mut h = HELD.lock().unwrap();
    h.push(Held(s)); h.push(Held(lock));
}
extern "C" fn b_place(of: P, t: f32) -> [[f64; 4]; 3] { unsafe { &*of.cast::<relay_art::render::around::Carried>() }.place(t).0 }

fn model(g: &Given, f: &std::sync::Arc<relay_art::rig::Figure>, k: &mut Keep) -> *const CModel {
    let names = |v: Vec<&str>| list(v.into_iter().map(name).collect::<Vec<Name>>());
    let body = k.put(Body { mesh: b_mesh, joint: b_joint, bone: b_bone, mount: b_mount, holds: b_holds, points: b_points, moments: b_moments, grooms: f.grooms.len(), groom: b_groom, guides: b_guides, strands: b_strands });
    let mut own = Given { figure: f.clone(), combed: None, carried: None, ..g.clone() };
    own.ask.time = 0.;
    let of = k.put(Still(own));
    let m = unsafe { *mesh(&f.mesh, k) };
    // A prop has none of it: what the C does by itself then is what is looked at.
    let plain = f.joints.is_empty() && f.clips.is_empty() && f.grooms.is_empty() && f.holds.is_empty();
    k.put(CModel { name: name(&f.name), mesh: m, mats: names(f.mats.iter().map(String::as_str).collect()), named: names(f.named.iter().map(String::as_str).collect()), parts: names(f.parts.iter().map(String::as_str).collect()), joints: names(f.joints.iter().map(|j| j.name.as_str()).collect()),
        clips: list(f.clips.iter().map(|c| CClip { name: name(&c.name), length: c.length(), round: c.round_again() }).collect()), thing: f.skin.is_empty() || f.joints.len() < 3, poses: !f.holds.is_empty(), of: of.cast(), body: if plain { std::ptr::null() } else { body } })
}

// ------------------------------------------------------------------ both
pub static SAME: AtomicUsize = AtomicUsize::new(0);
pub static NOW: Mutex<String> = Mutex::new(String::new());
pub static TOOK: Mutex<[f64; 2]> = Mutex::new([0.; 2]);
/// Asked for of the graphics card, by both: `CARD=1 c/against.sh draw`.
pub fn by_card() -> bool { std::env::var("CARD").is_ok() }
pub static ODD: AtomicUsize = AtomicUsize::new(0);
/// Pictures of the card's, and of the processor's.
pub static WHO: [AtomicUsize; 2] = [AtomicUsize::new(0), AtomicUsize::new(0)];
fn told(m: S, d: P) -> Value { unsafe { let mut o: JsonOut = std::mem::zeroed(); (o.m, o.first) = (m, true); stuff_doc_put(&mut o, d); serde_json::from_slice(o.to.get()).unwrap() } }
fn print(what: &str, a: &relay_art::render::shoot::Print, b: &c::Print) {
    assert_eq!(a.size, b.size, "{what}: its size");
    let off = a.px.iter().zip(b.px.get()).filter(|(a, b)| a.map(f32::to_bits) != b.map(f32::to_bits)).count();
    // By the card a shadow's share and a relief have other last bits now and then, as the Rust's own have (PLAN.md, gpu).
    if off > 0 && by_card() {
        let most = a.px.iter().zip(b.px.get()).flat_map(|(a, b)| (0..4).map(move |i| (a[i] - b[i]).abs())).fold(0., f32::max);
        if most <= 1e-5 { ODD.fetch_add(1, Relaxed); println!("{what}: {off} of {} pixels apart by at most {most:e}", a.px.len()); return }
    }
    if off > 0 { let i = a.px.iter().zip(b.px.get()).position(|(a, b)| a.map(f32::to_bits) != b.map(f32::to_bits)).unwrap(); panic!("{what}: {off} of {} pixels, the first {}, {}: {:?} and {:?}", a.px.len(), i % a.size[0], i / a.size[0], a.px[i], b.px.get()[i]) }
    SAME.fetch_add(a.px.len() * 4, Relaxed);
}
fn texts(what: &str, mut a: Value, mut b: Value) {
    // A clock's, and the memory each has.
    let who = a["drawn_by"].as_str().unwrap_or("").to_string();
    if by_card() && !who.is_empty() { WHO[usize::from(who.starts_with("processor"))].fetch_add(1, Relaxed); if who != "graphics card" { println!("{what}: {who}") } }
    for k in ["render_ms", "scene_mb", if by_card() { "" } else { "drawn_by" }] { for v in [&mut a, &mut b] { if let Some(x) = v.get_mut(k) { *x = Value::Null } } }
    let (a, b) = (a.to_string(), b.to_string());
    if a != b { let i = a.bytes().zip(b.bytes()).position(|p| p.0 != p.1).unwrap_or(a.len().min(b.len())); let mut i = i.saturating_sub(80); while !a.is_char_boundary(i) || !b.is_char_boundary(i) { i -= 1 } panic!("{what}: told otherwise\n  Rust ..{}\n  C    ..{}", a[i..].chars().take(300).collect::<String>(), b[i..].chars().take(300).collect::<String>()) }
}
pub fn draw(given: &[Given], fx: &[FxAsk], ask: &Ask, world: Option<World>, floor: Option<Material>) -> Result<Drawn, String> {
    let what = NOW.lock().unwrap().clone();
    // Fine tiles, covers and water are the Rust's own here, which the C asks by a call and cannot open for the card: by it both draw without
    // them. Never leave this out: the C would read them as its own, and nonsense would go to a real card. (c/service/beside.sh card has them.)
    let bare = |m: &Material| { let mut m = m.clone(); if by_card() { (m.grain, m.cover, m.water) = (None, None, None) } m };
    let given: Vec<Given> = given.iter().map(|g| Given { mats: g.mats.iter().map(bare).collect(), ..g.clone() }).collect();
    let (given, floor) = (&given[..], floor.as_ref().map(bare));
    let (mut mem, mut k) = (Mem::new(), Keep::default());
    let mm: S = &mut *mem;
    let g: Vec<CGiven> = given.iter().map(|g| {
        let mats: Vec<c::Material> = g.mats.iter().map(|m| parts::material(m, &mut k)).collect();
        CGiven { model: model(g, &g.figure, &mut k), combed: g.combed.as_ref().map_or(std::ptr::null(), |f| model(g, f, &mut k)), mats: list(mats), ask: convert::thing(&g.ask), put: g.put.0, beside: g.beside, carried: g.carried.as_ref().map_or(std::ptr::null(), |c| (c as *const relay_art::render::around::Carried).cast()),
            place: g.carried.as_ref().map(|_| b_place as _), many: list(g.many.iter().map(|w| c::Twin { xf: w.xf, tint: w.tint }).collect()) }
    }).collect();
    let f: Vec<CFx> = fx.iter().map(convert::fx).collect();
    let w = world.as_ref().map(parts::world);
    let fl = floor.as_ref().map(|m| parts::material(m, &mut k));
    let a = convert::ask(ask);
    let threads = [8, 1, 3][SAME.load(Relaxed) / 4 % 3];
    let mut out: CDrawn = unsafe { std::mem::zeroed() };
    let mut why: *const c_char = std::ptr::null();
    let t = std::time::Instant::now();
    let good = unsafe {
        let kit = Kit { star: star_open(mm, std::ptr::null()), tables: (tables() as *const c::Tables).cast(), keep: std::ptr::null(), threads, stop: std::ptr::null(), stop_of: std::ptr::null(), shelf: std::ptr::null() };
        draw_ask(mm, &kit, g.as_ptr(), g.len(), f.as_ptr(), f.len(), &a, w.as_ref().map_or(std::ptr::null(), |w| w), fl.as_ref().map_or(std::ptr::null(), |w| w), &mut out, &mut why)
    };
    TOOK.lock().unwrap()[1] += t.elapsed().as_secs_f64();
    HELD.lock().unwrap().clear();
    let t = std::time::Instant::now();
    let (lit, floor2) = (world.is_some(), floor.clone());
    let r = draw::draw(given, fx, ask, world, floor);
    TOOK.lock().unwrap()[0] += t.elapsed().as_secs_f64();
    // OFTEN=<n>: the Rust so many times more, to see whether it is steady itself.
    if let (Ok(r), Ok(n), false) = (&r, std::env::var("OFTEN"), lit) {
        for _ in 0..n.parse::<usize>().unwrap() {
            let q = draw::draw(given, fx, ask, None, floor2.clone()).unwrap();
            let d = |b: &[[f32; 4]]| { let v: Vec<f32> = r.print.px.iter().zip(b).flat_map(|(a, b)| (0..4).map(move |i| (a[i] - b[i]).abs())).filter(|d| *d != 0.).collect(); (v.len(), v.iter().fold(0f32, |a, b| a.max(*b))) };
            println!("{what}: the Rust once more: {:?} apart; from the C it is {:?}", d(&q.print.px), { let v: Vec<f32> = q.print.px.iter().zip(out.print.px.get()).flat_map(|(a, b)| (0..4).map(move |i| (a[i] - b[i]).abs())).filter(|d| *d != 0.).collect(); (v.len(), v.iter().fold(0f32, |a, b| a.max(*b))) });
        }
    }
    match &r {
        Err(e) => { assert!(!good, "{what}: only the Rust says {e}"); assert_eq!(e, unsafe { CStr::from_ptr(why) }.to_str().unwrap(), "{what}"); SAME.fetch_add(4, Relaxed); }
        Ok(r) => {
            assert!(good, "{what}: only the C says {:?}", unsafe { CStr::from_ptr(why) });
            print(&what, &r.print, &out.print);
            assert_eq!((r.glow.is_some(), r.relief.is_some(), r.sheet.is_some(), r.film.len()), (out.has_glow, out.has_relief, !out.sheet.is_null(), out.film.n), "{what}: what there is");
            if let Some(g) = &r.glow { print(&format!("{what}: its glow"), g, &out.glow) }
            if let Some(g) = &r.relief { print(&format!("{what}: its ways"), &g.normal, &out.relief.normal); print(&format!("{what}: its depth"), &g.depth, &out.relief.depth) }
            for (i, (a, b)) in r.film.iter().zip(out.film.get()).enumerate() { print(&format!("{what}: picture {i}"), a, b) }
            texts(&what, r.report.clone(), told(mm, out.report));
            if let Some(s) = &r.sheet { texts(&format!("{what}: the sheet"), s.clone(), told(mm, out.sheet)) }
        }
    }
    r
}
