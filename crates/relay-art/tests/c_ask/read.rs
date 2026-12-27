use crate::c::{self, same, Bits, List, MaybeF, MaybeV3, Mem, Mem as CMem, V3_, View as CView};
use relay_art::render::ask::*;
use relay_art::render::eye::View;
use relay_art::render::light::{Gobo, Light, Shape, World};
use relay_art::render::mood::{Behind, Grade, HaloAsk, HazeAsk, Mood, MotesAsk, RaysAsk, SmokeAsk, Spot};
use relay_art::render::shoot::Tone;
use relay_art::render::sky::{AirAsk, SkyAsk as WeatherAsk};
use relay_mesh::math::V3;
use serde_json::{json, Map, Value};
use std::ffi::{c_char, c_void, CStr, CString};

type Name = *const c_char;
#[repr(C)] #[derive(Clone, Copy)] pub struct Text { pub p: *const u8, pub n: usize }
impl Text { pub fn str(&self) -> &'static str { if self.n == 0 { "" } else { std::str::from_utf8(unsafe { std::slice::from_raw_parts(self.p, self.n) }).unwrap() } } }
#[repr(C)] #[derive(Clone, Copy)] pub struct CJson { pub kind: u8, pub log: u8, pub n: usize, pub p: *const c_void }
#[repr(C)] pub struct JsonWrong { why: [u8; 160], line: usize, column: usize }
#[repr(C)] #[derive(Clone, Copy)] pub struct StarWrong { wrong: bool, at: bool, from: u32, to: u32, line: u32, col: u32, pub why: Text }
#[repr(C)] #[derive(Clone, Copy)] struct MaybeOn { is: bool, on: bool }
#[repr(C)] #[derive(Clone, Copy)]
pub struct CMat { like: Name, color: MaybeV3, nums: [MaybeF; 7], thin: MaybeOn, emit: MaybeV3, more: [MaybeF; 6], wear: MaybeV3, dirt: MaybeV3, maps: [Name; 4], tile: Name, uvscale: MaybeF }
#[repr(C)] #[derive(Clone, Copy)] struct CNamed { name: Name, mat: CMat }
#[repr(C)] #[derive(Clone, Copy)]
struct CThing { of: Name, at: V3, rot: V3, scale: f32, clip: Name, time: f32, mats: List<CNamed>, seen: bool, rest: bool, cards: MaybeOn, figure: Name, speed: V3, spin: V3, scene: bool }
#[repr(C)] #[derive(Clone, Copy)] struct CLightAsk { kind: u32, at: V3, to: MaybeV3, size: [f32; 2], round: bool, r: f32, angle: f32, soft: f32, gobo: u32, watts: V3, seen: bool }
#[repr(C)] #[derive(Clone, Copy)] struct CRig { preset: Name, power: f32, turn: f32 }
#[repr(C)] #[derive(Clone, Copy)] struct CEnv { kind: u32, even: V3, sky: c::Sky, path: Name, turn: f32, power: f32 }
#[repr(C)] #[derive(Clone, Copy)] struct CFloor { kind: u32, dark: f32, mat: CMat, curve: bool }
#[repr(C)] #[derive(Clone, Copy)] struct CSpot { of: Name, at: V3 }
#[repr(C)] #[derive(Clone, Copy)] struct CEye { name: Name, view: CView, on_said: bool, on: CSpot, near: MaybeF, named: [bool; 2], to: [CSpot; 2] }
#[repr(C)] #[derive(Clone, Copy)] struct CSheet { turns: List<f32>, frames: u32, times: u32, these: List<f32>, clip: Name, cols: u32, gap: u32 }
#[repr(C)] #[derive(Clone, Copy)] struct CVideo { seconds: MaybeF, fps: f32, turn: MaybeF, clip: Name, webm: bool }
#[repr(C)] #[derive(Clone, Copy)] struct CHaze { much: f32, color: V3, far: MaybeV3, ahead: f32, low: MaybeF, uneven: f32, billows: MaybeF, reach: MaybeF }
#[repr(C)] #[derive(Clone, Copy)] struct CSmoke { from: CSpot, kind: Name, size: MaybeF, much: f32, color: MaybeV3, burns: bool, fire: [V3; 2], glow: f32, wind: [f32; 2], time: MaybeF, seed: u32, solid: bool, round: MaybeF, pace: f32, comes: f32 }
#[repr(C)] #[derive(Clone, Copy)] struct CMotes { kind: Name, many: u32, size: f32, color: MaybeV3, glow: f32, blur: f32, seed: u32, fires: List<(V3, f32)> }
#[repr(C)] #[derive(Clone, Copy)] struct CHalo { placed: bool, at: CSpot, r: MaybeF, width: f32, color: V3, power: f32, style: Name }
#[repr(C)] #[derive(Clone, Copy)] struct CRays { from: MaybeV3, to: MaybeV3, angle: f32, gobo: u32, color: V3, power: f32 }
#[repr(C)] #[derive(Clone, Copy)] struct CBehind { mood: Name, color: V3, dark: V3, power: f32, placed: bool, at: [f32; 2], seed: u32 }
#[repr(C)] #[derive(Clone, Copy)] struct CGrade { warm: f32, contrast: f32, colour: f32, shadows: V3, lights: V3, local: f32 }
#[repr(C)] #[derive(Clone, Copy)] struct CMood { has: [bool; 6], haze: CHaze, fog: CHaze, smoke: List<CSmoke>, motes: List<CMotes>, halo: CHalo, rays: CRays, behind: CBehind, vignette: f32, grade: CGrade }
#[repr(C)] #[derive(Clone, Copy)] struct CAir { far: f32, mist: f32, thick: f32, level: MaybeF, flat: f32, uneven: f32, billows: MaybeF, color: MaybeV3, rays: f32 }
#[repr(C)] #[derive(Clone, Copy)]
struct CWeather { kind: Name, sun: [f32; 2], clouds: f32, size: f32, high: MaybeF, seed: u32, wind: f32, warm: f32, power: f32, stars: f32, hazy: f32, aired: bool, air: CAir, ranges: f32, hold: bool, ahead: f32 }
#[repr(C)] #[derive(Clone, Copy)]
struct CAsk {
    of: List<CThing>, mats: List<CNamed>, light: CRig, lights: List<CLightAsk>, has_env: bool, has_sky: bool, env: CEnv, sky: CWeather, spray: List<[f32; 5]>, camera: CEye, cameras: List<CEye>, size: [u32; 2], whole: [f32; 2], part: [f32; 4],
    beside: Name, sizes: List<u32>, floor: CFloor, floor_z: MaybeF, back: u32, back_color: V3, exposure: f32, meter: f32, tone: u32, own_tone: bool, bloom: f32, samples: u32, noise: f32, seconds: MaybeF, seed: u32, denoise: bool, caustics: bool,
    depth: u32, exact: bool, gpu: bool, glow: bool, relief: u32, deep: bool, has_sheet: bool, has_video: bool, sheet: CSheet, video: CVideo, out: Name, mood: CMood, effects: List<u8>, draft: bool, shutter: f32,
}
pub enum Star {}
extern "C" {
    pub fn star_open(m: *mut CMem, r: *const c_void) -> *mut Star;
    pub fn star_wrong(s: *const Star) -> *const StarWrong;
    pub fn json_read(m: *mut CMem, text: *const u8, n: usize, out: *mut CJson, w: *mut JsonWrong) -> bool;
    fn ask_read(s: *mut Star, v: *const CJson, out: *mut CAsk) -> bool;
    fn ask_lights(m: *mut CMem, r: *const CRig, mid: V3_, reach: f32, back: V3_, lamps: *mut List<c::Light>, world: *mut c::World);
    fn ask_light(l: *const CLightAsk, mid: V3_) -> c::Light;
    fn ask_world(m: *mut CMem, e: *const CEnv) -> c::World;
}

// ---- what the C read, as the Rust would hold it
fn name(p: Name) -> Option<String> { (!p.is_null()).then(|| unsafe { CStr::from_ptr(p) }.to_str().unwrap().to_string()) }
fn f(m: MaybeF) -> Option<f32> { m.is.then_some(m.x) }
fn v(m: MaybeV3) -> Option<V3> { m.is.then_some(m.at) }
fn on(m: MaybeOn) -> Option<bool> { m.is.then_some(m.on) }
fn spot(s: &CSpot) -> Spot { match name(s.of) { Some(n) => Spot::Of(n, s.at), None => Spot::At(s.at) } }
fn gobo(g: u32) -> Gobo { [Gobo::None, Gobo::Window, Gobo::Slats, Gobo::Leaves, Gobo::Rays][g as usize] }
pub fn mat(m: &CMat) -> MatAsk {
    let [rough, metal, coat, coat_rough, glass, ior, depth] = m.nums.map(f);
    let [power, soft, sheer, sheen, shine, alpha] = m.more.map(f);
    MatAsk { like: name(m.like), color: v(m.color), rough, metal, coat, coat_rough, glass, ior, depth, thin: on(m.thin), emit: v(m.emit), power, soft, sheer, sheen, shine, alpha, wear: v(m.wear), dirt: v(m.dirt), maps: m.maps.map(name), tile: name(m.tile), uvscale: f(m.uvscale) }
}
fn mats(l: &List<CNamed>) -> Vec<(String, MatAsk)> { l.get().iter().map(|m| (name(m.name).unwrap(), mat(&m.mat))).collect() }
fn thing(t: &CThing) -> ThingAsk {
    ThingAsk { of: name(t.of).unwrap(), at: t.at, rot: t.rot, scale: t.scale, clip: name(t.clip), time: t.time, mats: mats(&t.mats), seen: t.seen, rest: t.rest, cards: on(t.cards), figure: name(t.figure), speed: t.speed, spin: t.spin, scene: t.scene }
}
fn light(l: &CLightAsk) -> LightAsk {
    let (at, to, watts, seen, r, angle) = (l.at, v(l.to), l.watts, l.seen, l.r, l.angle);
    match l.kind { 0 => LightAsk::Area { at, to, size: l.size, round: l.round, watts, seen }, 1 => LightAsk::Ball { at, r, watts, seen }, 2 => LightAsk::Spot { at, to, r, angle, soft: l.soft, gobo: gobo(l.gobo), watts, seen }, _ => LightAsk::Sun { way: at, angle, watts, seen } }
}
fn env(e: &CEnv) -> WorldAsk {
    match e.kind {
        0 => WorldAsk::Even(e.even),
        1 => WorldAsk::Sky(SkyAsk { top: e.sky.top, horizon: e.sky.horizon, ground: e.sky.ground, fall: e.sky.fall, turn: e.turn, power: e.power, windows: e.sky.windows.get().iter().map(|w| (w.way, w.full, w.end, w.glow)).collect() }),
        _ => WorldAsk::File { path: name(e.path).unwrap(), turn: e.turn, power: e.power },
    }
}
fn eye(e: &CEye) -> View {
    let w = &e.view;
    View { turn: w.turn, tilt: w.tilt, roll: w.roll, from: v(w.from), to: v(w.to), lens: w.lens, flat: w.flat, across: f(w.across), fill: w.fill, fstop: f(w.fstop), focus: v(w.focus), on: e.on_said.then(|| spot(&e.on)), near: f(e.near),
        named: [0, 1].map(|i| e.named[i].then(|| spot(&e.to[i]))), spin: w.spin, pan: w.pan, speed: w.speed }
}
fn haze(h: &CHaze) -> HazeAsk { HazeAsk { much: h.much, color: h.color, far: v(h.far), ahead: h.ahead, low: f(h.low), uneven: h.uneven, billows: f(h.billows), reach: f(h.reach) } }
fn mood(m: &CMood) -> Mood {
    let (h, r, b, g) = (&m.halo, &m.rays, &m.behind, &m.grade);
    Mood {
        haze: m.has[0].then(|| haze(&m.haze)), fog: m.has[1].then(|| haze(&m.fog)),
        smoke: m.smoke.get().iter().map(|s| SmokeAsk { from: spot(&s.from), kind: name(s.kind).unwrap(), size: f(s.size), much: s.much, color: v(s.color), fire: s.burns.then_some(s.fire), glow: s.glow, wind: s.wind, time: f(s.time), seed: s.seed, solid: s.solid, round: f(s.round), pace: s.pace, comes: s.comes }).collect(),
        motes: m.motes.get().iter().map(|s| MotesAsk { kind: name(s.kind).unwrap(), many: s.many, size: s.size, color: v(s.color), glow: s.glow, blur: s.blur, seed: s.seed, fires: s.fires.get().to_vec() }).collect(),
        halo: m.has[2].then(|| HaloAsk { at: h.placed.then(|| spot(&h.at)), r: f(h.r), width: h.width, color: h.color, power: h.power, style: name(h.style).unwrap() }),
        rays: m.has[3].then(|| RaysAsk { from: v(r.from), to: v(r.to), angle: r.angle, gobo: gobo(r.gobo), color: r.color, power: r.power }),
        behind: m.has[4].then(|| Behind { mood: name(b.mood).unwrap(), color: b.color, dark: b.dark, power: b.power, at: b.placed.then_some(b.at), seed: b.seed }), vignette: m.vignette,
        grade: m.has[5].then(|| Grade { warm: g.warm, contrast: g.contrast, colour: g.colour, shadows: g.shadows, lights: g.lights, local: g.local }),
    }
}
fn weather(w: &CWeather) -> WeatherAsk {
    let a = &w.air;
    WeatherAsk { kind: name(w.kind).unwrap(), sun: w.sun, clouds: w.clouds, size: w.size, high: f(w.high), seed: w.seed, wind: w.wind, warm: w.warm, power: w.power, stars: w.stars, hazy: w.hazy, ranges: w.ranges, hold: w.hold, ahead: w.ahead,
        air: w.aired.then(|| AirAsk { far: a.far, mist: a.mist, thick: a.thick, level: f(a.level), flat: a.flat, uneven: a.uneven, billows: f(a.billows), color: v(a.color), rays: a.rays }) }
}
fn ask(a: &CAsk) -> Ask {
    Ask {
        of: a.of.get().iter().map(thing).collect(), mats: mats(&a.mats), light: Rig { preset: name(a.light.preset).unwrap(), power: a.light.power, turn: a.light.turn }, lights: a.lights.get().iter().map(light).collect(), env: a.has_env.then(|| env(&a.env)),
        sky: a.has_sky.then(|| weather(&a.sky)), spray: Vec::new(), camera: eye(&a.camera), cameras: a.cameras.get().iter().map(|e| (name(e.name).unwrap(), eye(e))).collect(), size: a.size, whole: a.whole, part: a.part, beside: name(a.beside), sizes: a.sizes.get().to_vec(),
        floor: match a.floor.kind { 0 => Floor::None, 1 => Floor::Shadow(a.floor.dark), _ => Floor::Solid { mat: Box::new(mat(&a.floor.mat)), curve: a.floor.curve } }, floor_z: f(a.floor_z), back: match a.back { 0 => Back::Clear, 1 => Back::Color(a.back_color), _ => Back::World },
        exposure: a.exposure, meter: a.meter, tone: [Tone::Neutral, Tone::Agx, Tone::Aces, Tone::Plain][a.tone as usize], own_tone: a.own_tone, bloom: a.bloom, samples: a.samples, noise: a.noise, seconds: f(a.seconds), seed: a.seed, denoise: a.denoise, caustics: a.caustics, depth: a.depth,
        exact: a.exact, gpu: a.gpu, glow: a.glow, relief: [None, Some(relay_art::tex::Green::Godot), Some(relay_art::tex::Green::Unreal)][a.relief as usize], deep: a.deep,
        sheet: a.has_sheet.then(|| SheetAsk { turns: a.sheet.turns.get().to_vec(), frames: a.sheet.frames, times: match a.sheet.times { 0 => Times::Even, 1 => Times::Moments, _ => Times::These(a.sheet.these.get().to_vec()) }, clip: name(a.sheet.clip), cols: (a.sheet.cols > 0).then_some(a.sheet.cols), gap: a.sheet.gap }),
        video: a.has_video.then(|| VideoAsk { seconds: f(a.video.seconds), fps: a.video.fps, turn: f(a.video.turn), clip: name(a.video.clip), webm: a.video.webm }), out: name(a.out), mood: mood(&a.mood), effects: Vec::new(), draft: a.draft, shutter: a.shutter,
    }
}

/// Whether it was a good one.
pub fn both(v: &Value) -> bool {
    let text = v.to_string();
    // As the text has it, so that both begin from one thing.
    let v: Value = serde_json::from_str(&text).unwrap();
    let mut m = Mem::new();
    unsafe {
        let s = star_open(&mut *m, std::ptr::null());
        let (mut j, mut w, mut b): (CJson, JsonWrong, CAsk) = std::mem::zeroed();
        assert!(json_read(&mut *m, text.as_ptr(), text.len(), &mut j, &mut w), "{text}");
        let good = ask_read(s, &j, &mut b);
        match Ask::read(&v) {
            Err(e) => { assert!(!good, "{text}: only the Rust says {e}"); assert_eq!(e, (*star_wrong(s)).why.str(), "{text}") }
            Ok(mut a) => {
                assert!(good, "{text}: only the C says {}", (*star_wrong(s)).why.str());
                assert_eq!(a.effects.len(), b.effects.n);
                a.effects.clear();
                let (x, y) = (format!("{a:?}"), format!("{:?}", ask(&b)));
                if x != y { let i = x.bytes().zip(y.bytes()).position(|p| p.0 != p.1).unwrap_or(0); let i = i.saturating_sub(60); panic!("{text}\n  Rust ..{}\n  C    ..{}", &x[i..(i + 200).min(x.len())], &y[i..(i + 200).min(y.len())]) }
            }
        }
        good
    }
}

pub struct Luck(pub u64);
impl Luck { pub fn next(&mut self) -> u64 { self.0 ^= self.0 << 13; self.0 ^= self.0 >> 7; self.0 ^= self.0 << 17; self.0 >> 11 } pub fn of(&mut self, n: usize) -> usize { (self.next() % n as u64) as usize } }

/// What may stand for each option: good ones, those at the edge, and wrong ones.
fn choices() -> Vec<(&'static str, Vec<Value>)> {
    let color = json!(["#ff8800", "#abc", "#xyzxyz", "red", [0.1, 0.2, 0.3], [1, 2], [-1, 0, 0], 5, true, "#+12345"]);
    let num = |a: f64, b: f64| json!([a, b, (a + b) / 2., a - 1., b + 1., "1", true, 1e300, 1e-7, -0.0, 0, 1]);
    let flag = json!([true, false, 1, "yes"]);
    let v3 = json!([[1, 2, 3], [0.5, -2.25, 1e-3], [1, 2], ["a", 1, 2], 4]);
    let place = json!([[1, 2, 3], "SM_Cup", "hand_r^0,0,.15", "hand_r^ 0 , 1,2 ", "a^1,2", "a^", "^1,2,3", "a^1,2,3,4", "a^x,1,2", 5, [1, 2], true, {}, "häl^1e2,-1,.5"]);
    let text = json!(["Walk", "", 5, "é\"x\\\n"]);
    let mut all: Vec<(&str, Vec<Value>)> = Vec::new();
    let mut put = |k: &'static str, v: Value| all.push((k, v.as_array().unwrap().clone()));
    for k in ["color", "emit", "glow", "wear", "dirt", "top", "horizon", "ground", "shadows", "lights", "dark"] { put(k, color.clone()) }
    for k in ["rough", "metal", "coat", "coat_rough", "glass", "sheer", "sheen", "alpha", "ahead", "much", "vignette", "soft", "clouds", "uneven", "warm", "contrast", "local", "stars", "rays", "flat", "shadow", "meter", "noise"] { put(k, num(0., 1.)) }
    for (k, a, b) in [("ior", 1., 4.), ("depth", 0., 64.), ("power", 0., 1000.), ("shine", 0., 9.), ("uvscale", 0., 9.), ("time", 0., 60.), ("yaw", -90., 90.), ("scale", 1e-6, 1e6), ("r", 1e-5, 9.), ("angle", 1., 170.), ("turn", -3600., 3600.), ("tilt", -90., 90.), ("roll", 0., 9.),
        ("lens", 8., 2000.), ("across", 1e-6, 1e6), ("fill", 0.05, 1.), ("fstop", 0.1, 100.), ("near", 1e-5, 1e5), ("fall", 0.05, 4.), ("full", 0., 180.), ("end", 0.1, 180.), ("exposure", -20., 20.), ("bloom", 0., 4.), ("samples", 1., 16384.), ("seconds", 0.05, 3600.), ("seed", 0., 1e6), ("zoom", 0.1, 32.),
        ("fps", 1., 60.), ("gap", 0., 256.), ("cols", 1., 1024.), ("low", 1e-4, 1e5), ("billows", 1e-4, 1e5), ("reach", 1e-4, 1e6), ("high", 50., 15000.), ("hazy", 0., 4.), ("many", 0., 20000.), ("blur", 0., 20.), ("width", 0.05, 20.), ("colour", 0., 3.), ("ranges", 0., 3.), ("mist", 0., 1e4), ("thick", 0.1, 1e6), ("level", -9., 9.), ("bits", 8., 16.), ("z", -1., 1.)] { put(k, num(a, b)) }
    for k in ["thin", "seen", "rest", "scene", "cards", "round", "hold", "curve", "draft", "denoise", "caustics", "exact", "gpu", "solid"] { put(k, flag.clone()) }
    for k in ["at", "to", "from", "on", "focus"] { put(k, place.clone()) }
    for k in ["rot", "speed", "spin", "off", "way", "area", "ball", "spot"] { put(k, v3.clone()) }
    for k in ["clip", "figure", "like", "color_map", "normal_map", "orm_map", "emit_map", "tile", "beside", "file"] { put(k, text.clone()) }
    all
}
const NESTS: &[(&str, &[&str])] = &[
    ("of", &["of", "at", "rot", "yaw", "scale", "clip", "time", "mats", "seen", "cards", "figure", "speed", "spin", "rest", "scene", "off"]),
    ("mat", &["like", "color", "rough", "metal", "coat", "coat_rough", "glass", "ior", "depth", "thin", "emit", "power", "glow", "soft", "sheer", "sheen", "shine", "alpha", "wear", "dirt", "color_map", "normal_map", "orm_map", "emit_map", "tile", "uvscale", "colour"]),
    ("light", &["preset", "power", "turn", "tilt"]), ("area", &["to", "size", "round", "power", "color", "seen", "r"]), ("ball", &["r", "power", "color", "seen"]), ("spot", &["to", "r", "angle", "soft", "gobo", "power", "color", "seen"]), ("sun", &["angle", "power", "color", "seen"]),
    ("sky", &["kind", "sun", "clouds", "size", "high", "seed", "wind", "warm", "power", "stars", "hazy", "air", "ahead", "hold", "ranges", "sunn"]), ("air", &["like", "far", "mist", "thick", "level", "flat", "uneven", "billows", "color", "rays"]),
    ("env", &["file", "top", "horizon", "ground", "fall", "windows", "turn", "power"]), ("window", &["way", "full", "end", "color", "power"]),
    ("camera", &["turn", "tilt", "roll", "from", "to", "on", "near", "lens", "flat", "across", "fill", "fstop", "focus", "spin", "pan", "speed", "name"]), ("floor", &["shadow", "mat", "color", "curve", "z"]),
    ("sheet", &["turns", "frames", "times", "clip", "cols", "gap"]), ("video", &["seconds", "fps", "turn", "clip"]), ("haze", &["much", "color", "far", "ahead", "low", "uneven", "billows", "reach"]),
    ("smoke", &["from", "off", "kind", "size", "much", "color", "fire", "glow", "wind", "time", "seed", "solid"]), ("motes", &["kind", "many", "size", "color", "glow", "blur", "seed"]), ("halo", &["at", "r", "width", "color", "power", "style"]),
    ("rays", &["from", "to", "angle", "gobo", "color", "power"]), ("behind", &["mood", "color", "dark", "power", "at", "seed"]), ("grade", &["warm", "contrast", "colour", "color", "shadows", "lights", "local"]),
];
const TOP: &[&str] = &["of", "mats", "light", "lights", "sky", "env", "camera", "size", "sizes", "crop", "zoom", "beside", "floor", "background", "exposure", "meter", "tone", "bloom", "samples", "noise", "seconds", "seed", "denoise", "caustics", "depth", "exact", "gpu", "glow", "relief", "bits", "sheet", "video", "out",
    "mood", "haze", "fog", "smoke", "motes", "halo", "rays", "vignette", "grade", "draft", "shutter", "effects", "colour", "sample"];
struct Maker { r: Luck, one: Vec<(&'static str, Vec<Value>)>, wild: usize }
impl Maker {
    fn pick(&mut self, v: Value) -> Value { let a = v.as_array().unwrap(); a[self.r.of(a.len())].clone() }
    /// One of a list, seldom one of its last `bad`.
    fn odd(&mut self, v: Value, bad: usize) -> Value { let a = v.as_array().unwrap(); let n = if self.r.of(self.wild) == 0 { a.len() } else { a.len() - bad }; a[self.r.of(n)].clone() }
    fn plain(&mut self, k: &str) -> Value {
        if self.r.of(40) == 0 { return Value::Null }
        let i = self.one.iter().position(|o| o.0 == k).unwrap_or_else(|| panic!("nothing for {k}"));
        let n = self.one[i].1.len();
        // The first ones are good.
        let n = if self.r.of(self.wild) == 0 { n } else { 3.min(n) };
        self.one[i].1[self.r.of(n)].clone()
    }
    fn nest(&mut self, of: &str) -> Map<String, Value> {
        let names = NESTS.iter().find(|n| n.0 == of).unwrap().1;
        let mut m = Map::new();
        for _ in 0..self.r.of(5) { let k = names[self.r.of(names.len())]; if k.starts_with("colour") && self.r.of(9) > 0 && of == "mat" { continue } let v = self.sub(of, k); m.insert(k.into(), v); }
        m
    }
    fn sub(&mut self, of: &str, k: &str) -> Value {
        match (of, k) {
            ("of", "of") => self.odd(json!(["SM_Cup", "SK_A", "a/b.glb", 5]), 1),
            ("of", "at" | "off") | ("smoke", "off") => self.plain("rot"),
            ("of", "mats") => self.mats(),
            ("light", "preset") => self.odd(json!(["studio", "hero", "even", "none", "studo", "zzzzzz", 4]), 3),
            ("area", "to") | ("spot", "to") | ("rays", "from" | "to") | ("camera", "from") => self.plain("rot"),
            ("area", "size") => self.odd(json!([1, [2, 0.5], 0, [1, 0], "a", [1, 2, 3]]), 4),
            (_, "gobo") => self.odd(json!(["none", "window", "slats", "leaves", "rays", "bars", 2]), 2),
            ("sky", "kind") => self.odd(json!(["fair", "cumulus", "towering", "dawn", "dusk", "torn", "overcast", "storm", "clear", "night", "nite", 1]), 2),
            ("sky", "sun") => self.odd(json!([[40, 25], [-30.5, 3], [1, 95], 4, [1, 2, 3]]), 3),
            ("sky", "size") => self.plain("soft"), ("sky", "wind") => self.plain("yaw"), ("sky", "ahead") => self.plain("yaw"), ("sky", "warm") => self.odd(json!([-1, 1, 0.3, 1.01]), 1), ("sky", "sunn") => json!(1),
            ("sky", "air") => match self.r.of(3) { 0 => self.odd(json!([true, false, "clear", "soft", "misty", "valley", "sea", 400, "sae", "qqqqqqq", 0, -4, 1e999]), 5), _ => Value::Object(self.nest("air")) },
            ("air", "like") => self.odd(json!(["clear", "soft", "misty", "valley", "sea", "see", 1]), 2), ("air", "far") => self.plain("samples"),
            ("env", "file") => self.odd(json!(["a.hdr", "b.EXR", "#ffffff", "c.png", 4]), 3),
            ("env", "windows") => { let n = self.r.of(3); Value::Array((0..n).map(|_| { let mut w = self.nest("window"); if self.r.of(8) > 0 { w.insert("way".into(), json!([1, -2, 0.5])); } Value::Object(w) }).collect()) }
            ("camera", "pan") => self.odd(json!([[1, 2], [0, -5.5], 3, [1]]), 2), ("camera", "spin") => self.plain("yaw"), ("camera", "flat") => self.plain("thin"),
            ("camera", "name") => self.odd(json!(["face", "a_b-1", "é", "", "a b", 4]), 3),
            ("floor", "mat") => self.mat(),
            ("sheet", "turns") => self.odd(json!([4, 1, 360, [0, 90.5], 0, 361, 1.5, "a", ["a"], [], []]), 7), ("sheet", "frames") => self.odd(json!([1, 8, 2.9, 256, 0, 257, "a"]), 3),
            ("sheet", "times") => self.odd(json!(["moments", [0, 0.4, 0.75], [1], [], [-1], "even", 3]), 4),
            ("haze", "far") => self.odd(json!([true, false, "#3366ff", [2, 3, 4], 5]), 1),
            ("smoke", "kind") => self.odd(json!(["incense", "smoke", "steam", "chimney", "dust", "fire", "torch", "explosion", "magic", "blast", "fir", 1]), 3),
            ("smoke", "size") | ("motes", "size") => self.plain("near"),
            ("smoke", "fire") => self.odd(json!([["#ff0000", "#00ff00"], "#ff8800", [1, 0.5, 0.1], [1, 2], ["#fff"], [[1, 2, 3], 4]]), 3), ("smoke", "wind") => self.odd(json!([0.5, -1, [0.2, 0.3], 1.2, [0, 2], "a", [1, 2, 3]]), 4),
            ("motes", "kind") => self.odd(json!(["embers", "sparks", "dust", "ash", "snow", "ember", 1]), 2), ("halo", "style") => self.odd(json!(["ring", "double", "rays", "rin", 1]), 2),
            ("behind", "mood") => self.odd(json!(["glow", "clouds", "cavern", "hall", "hal", 1]), 2), ("behind", "at") => self.odd(json!([[0.5, 0.2], [1, 2, 3], 5]), 2),
            _ => self.plain(k),
        }
    }
    fn mat(&mut self) -> Value { match self.r.of(6) { 0 => json!("#ff8800"), 1 => json!("gold"), 2 => self.odd(json!(["", "#12", 5, null, [1, 2, 3]]), 3), _ => Value::Object(self.nest("mat")) } }
    fn mats(&mut self) -> Value { if self.r.of(12) == 0 { return self.pick(json!([5, [], {}, "a", null])) } let n = self.r.of(3); Value::Object((0..n).map(|_| { let k = self.pick(json!(["*", "Gold", "a\"b", "Ünd"])); (k.as_str().unwrap().to_string(), self.mat()) }).collect()) }
    fn thing(&mut self) -> Value { match self.r.of(4) { 0 => json!("SM_Cup"), 1 => self.odd(json!(["a", 5, null, []]), 3), _ => { let mut m = self.nest("of"); if self.r.of(9) > 0 { m.insert("of".into(), json!("SM_Cup")); } Value::Object(m) } } }
    fn camera(&mut self) -> Value { match self.r.of(4) { 0 => self.odd(json!(["front", "side", "back", "top", "bottom", 5]), 2), _ => Value::Object(self.nest("camera")) } }
    fn many(&mut self, f: fn(&mut Self) -> Value, most: usize) -> Value { let n = if self.r.of(30) == 0 { most + 1 } else { self.r.of(4) }; Value::Array((0..n).map(|_| f(self)).collect()) }
    fn light(&mut self) -> Value { let k = ["area", "ball", "spot", "sun"][self.r.of(4)]; let mut m = self.nest(k); if self.r.of(15) > 0 { let v = self.plain("rot"); m.insert(k.into(), v); } Value::Object(m) }
    fn smoke(&mut self) -> Value { match self.r.of(4) { 0 => self.plain("to"), _ => { let mut m = self.nest("smoke"); if self.r.of(9) > 0 { m.insert("from".into(), json!("SM_Cup")); } Value::Object(m) } } }
    fn motes(&mut self) -> Value { match self.r.of(3) { 0 => self.odd(json!(["embers", "dust", true, "dusk", 5, null]), 3), _ => Value::Object(self.nest("motes")) } }
    fn top(&mut self, k: &str) -> Value {
        match k {
            "of" => if self.r.of(2) == 0 { self.thing() } else { self.many(Self::thing, 5) },
            "mats" => self.mats(),
            "light" => if self.r.of(2) == 0 { let mut a: Vec<Value> = PRESETS.iter().map(|p| json!(p)).collect(); a.extend([json!("studo"), json!("qqqqqqq"), json!(3)]); self.odd(Value::Array(a), 3) } else { Value::Object(self.nest("light")) },
            "lights" => if self.r.of(12) == 0 { json!({"area": [0, 0, 1]}) } else { self.many(Self::light, 16) },
            "sky" => if self.r.of(3) == 0 { self.odd(json!(["dusk", "night", false, "cumulus", true, "duskk", 5]), 3) } else { Value::Object(self.nest("sky")) },
            "env" => if self.r.of(3) == 0 { self.odd(json!(["#222222", "a.hdr", "b.Exr", [1, 2, 3], "x.jpg", true, 5, [1]]), 4) } else { Value::Object(self.nest("env")) },
            "camera" => if self.r.of(4) == 0 { self.many(Self::camera, 12) } else { self.camera() },
            "size" => self.odd(json!([64, [640, 360], 8, 8192, [33.7, 20.2], 7, 9000, [8000, 8000], "a", [1, 2, 3], 1e300]), 6), "sizes" => self.odd(json!([[64], [32, 128], [], [7], [1.5], 64]), 3),
            "crop" => self.odd(json!([[0.1, 0.2, 0.5, 0.5], [10, 20, 300, 200], [0, 0, 1, 1], [0.5, 0, 0.6, 1], [0, 0, 0, 0], [1, 2], 5, [100, 0, 5000, 10], [0.1, 0.1, 0.001, 0.001]]), 6),
            "floor" => if self.r.of(3) == 0 { self.odd(json!(["shadow", "#888888", "gold", true, 5]), 2) } else { Value::Object(self.nest("floor")) },
            "background" => match self.r.of(3) { 0 => self.odd(json!(["clear", "env", "glow", "clouds", "cavern", "hall", "#334455", [0.1, 0.2, 0.3], "blue", 5, true]), 3), _ => Value::Object(self.nest("behind")) },
            "tone" => self.odd(json!(["neutral", "agx", "aces", "plain", "acess", 5]), 2), "relief" => self.odd(json!([true, false, "godot", "unreal", "up", 5]), 2), "glow" => self.plain("thin"),
            "sheet" => Value::Object(self.nest("sheet")), "video" => if self.r.of(3) == 0 { self.odd(json!([true, false, 5, "a"]), 2) } else { Value::Object(self.nest("video")) },
            "out" => self.odd(json!(["a.png", "a.mp4", "a.webm", "a.jpg", "a.gif", 5]), 3), "mood" => self.odd(json!(["saint", "hero", "forge", "moonlit", "crypt", "battle", "sain", "qqqqqq", 5]), 3),
            "haze" | "fog" => if self.r.of(3) == 0 { self.odd(json!([true, false, 0.3, 0, 1, 1.5, -1, "a", []]), 4) } else { Value::Object(self.nest("haze")) },
            "smoke" => if self.r.of(2) == 0 { self.smoke() } else { self.many(Self::smoke, 8) }, "motes" => if self.r.of(2) == 0 { self.motes() } else { self.many(Self::motes, 5) },
            "halo" => if self.r.of(3) == 0 { self.odd(json!([true, "double", "rays", false, "x", 5]), 2) } else { Value::Object(self.nest("halo")) }, "rays" => if self.r.of(3) == 0 { self.odd(json!([true, "window", "leaves", false, "x", 5]), 2) } else { Value::Object(self.nest("rays")) },
            "grade" => if self.r.of(3) == 0 { self.odd(json!(["warm", "cold", "gold", "noir", "teal", "wram", 5]), 2) } else { Value::Object(self.nest("grade")) }, "shutter" => self.odd(json!([true, false, 0.5, 4, 5, "a"]), 2),
            "effects" => self.odd(json!(["Fire", [{"kind": "flame", "at": [0, 0, 0]}], [{"kind": "orb", "at": "SM_Cup"}], [], ["torch"], 5, [{"kind": "orbb"}]]), 2), "colour" | "sample" => if self.r.of(6) == 0 { json!(1) } else { Value::Null },
            _ => self.plain(k),
        }
    }
}
pub fn made_up() {
    let (mut good, mut bad) = (0, 0);
    let many = std::env::var("ASKS").ok().and_then(|n| n.parse().ok()).unwrap_or(150_000);
    for (wild, seed) in [(4, 1u64), (60, 2), (400, 3)] {
        let mut m = Maker { r: Luck(0x9e37_79b9_7f4a_7c15 ^ seed), one: choices(), wild };
        for _ in 0..many / 3 {
            let mut a = Map::new();
            let n = 1 + m.r.of(if wild > 9 { 7 } else { 3 });
            for _ in 0..n { let k = TOP[m.r.of(TOP.len())]; if ["colour", "sample"].contains(&k) && m.r.of(10) > 0 { continue } let v = m.top(k); a.insert(k.into(), v); }
            if both(&Value::Object(a)) { good += 1 } else { bad += 1 }
        }
    }
    for v in [json!(null), json!(5), json!([]), json!("a"), json!({}), json!({"lights": [{"area": null}]}), json!({"mood": "hero", "camera": [{"name": "a", "turn": 3, "trun": 5, "tilt": 9, "x": 1}]}), json!({"mood": null, "size": 9})] { both(&v); }
    println!("{good} asks read alike, {bad} refused in the same words");
}
pub fn real() {
    let root = std::path::Path::new(env!("CARGO_MANIFEST_DIR"));
    let e = relay_art::engine::Engine::new(relay_art::cache::Cache::new(1 << 28, None));
    let (mut n, mut texts) = (0, Vec::new());
    for d in std::fs::read_dir(root.join("recipes")).unwrap() { let p = d.unwrap().path(); if p.extension().is_some_and(|x| x == "star") { texts.push((p.display().to_string(), std::fs::read_to_string(p).unwrap())) } }
    for (name, t) in texts { if let Ok(r) = e.recipe("recipe.star", &t) { for r in &r.renders { both(&Value::Object(r.ask.clone())); n += 1 } } else { println!("{name} does not run") } }
    println!("{n} asks of recipes");
}

fn lamp(l: &Light) -> c::Light { let mut o: c::Light = unsafe { std::mem::zeroed() }; let mut set = |k, a, b, n, r| { (o.kind, o.a, o.b, o.n, o.r) = (k, a, b, n, r) };
    match l.shape { Shape::Rect { a, b, n } => set(0, a, b, n, 0.), Shape::Disc { r, n } => set(1, [0.; 3], [0.; 3], n, r), Shape::Ball { r } => set(2, [0.; 3], [0.; 3], [0.; 3], r), Shape::Spot { n, r, inner, outer, gobo } => { set(3, [0.; 3], [0.; 3], n, r); (o.inner, o.outer, o.gobo) = (inner, outer, gobo as u32) } Shape::Sun { edge } => { o.kind = 4; o.edge = edge } _ => unreachable!() }
    (o.at, o.glow, o.seen, o.ghost) = (l.at, l.glow, l.seen, l.ghost); o }
fn worlds(what: &dyn Fn() -> String, a: &World, b: &c::World) { let mut r = Luck(77); for _ in 0..500 { let d = relay_mesh::math::unit(std::array::from_fn(|_| (r.next() % 2001) as f32 / 1000. - 1.)); same(what, &a.see(d), &unsafe { c::world_see(b, V3_(d)) }); same(what, &a.chance(d), &unsafe { c::world_chance(b, V3_(d)) }) } }
fn lamps(what: &dyn Fn() -> String, a: &[Light], b: &[c::Light]) { assert_eq!(a.len(), b.len()); for (a, b) in a.iter().zip(b) { let l = lamp(a); let k = |l: &c::Light| ((l.kind, l.a, l.b, l.n, l.r), (l.inner, l.outer, l.edge, l.gobo), (l.at, l.glow, l.seen, l.ghost)); same(what, &k(&l), &k(b)) } }
pub fn sets() {
    let mut r = Luck(5);
    let mut num = move |k: f32| (r.next() % 20001) as f32 / 10000. * k - k;
    for p in PRESETS { for i in 0..12 {
        let rig = Rig { preset: p.to_string(), power: if i == 0 { 1. } else { num(1.).abs() }, turn: if i < 3 { 0. } else { num(200.) } };
        let (mid, reach) = ([num(3.), num(3.), num(3.)], num(4.).abs() + 0.01);
        let back = if i % 5 == 4 { [0., 0.0004, 1.] } else { relay_mesh::math::unit([num(1.), num(1.), num(1.)]) };
        let n = CString::new(*p).unwrap();
        let mut m = Mem::new();
        let (mut l, mut w) = (List::default(), unsafe { std::mem::zeroed() });
        unsafe { ask_lights(&mut *m, &CRig { preset: n.as_ptr(), power: rig.power, turn: rig.turn }, V3_(mid), reach, V3_(back), &mut l, &mut w) };
        let (a, b) = rig.lights(mid, reach, back);
        lamps(&|| format!("{p} {i}"), &a, l.get());
        worlds(&|| format!("the world of {p} {i}"), &b, &w);
    } }
    // Lamps and skies as they are said.
    let mut k = Maker { r: Luck(99), one: choices(), wild: 1_000_000 };
    let mut n = 0;
    for _ in 0..3000 {
        let v = json!({"lights": k.many(Maker::light, 9), "env": k.top("env")});
        let Ok(a) = Ask::read(&v) else { continue };
        let text = v.to_string();
        let mut m = Mem::new();
        unsafe {
            let s = star_open(&mut *m, std::ptr::null());
            let (mut j, mut w, mut b): (CJson, JsonWrong, CAsk) = std::mem::zeroed();
            assert!(json_read(&mut *m, text.as_ptr(), text.len(), &mut j, &mut w) && ask_read(s, &j, &mut b));
            let mid = [0.3, -0.2, 0.9];
            lamps(&|| text.clone(), &a.lights.iter().map(|l| l.light(mid)).collect::<Vec<_>>(), &b.lights.get().iter().map(|l| ask_light(l, V3_(mid))).collect::<Vec<_>>());
            match a.env.as_ref() { Some(WorldAsk::Even(x)) => worlds(&|| text.clone(), &World::even(*x), &ask_world(&mut *m, &b.env)), Some(WorldAsk::Sky(x)) => worlds(&|| text.clone(), &x.world(), &ask_world(&mut *m, &b.env)), _ => {} }
        }
        n += 1;
    }
    println!("{n} asks' lamps, {} numbers", c::held());
}
