//! What the Rust was asked for, as the C holds it. All of it is let go of only with the test.
use crate::c::{self, List, MaybeF, MaybeV3};
use relay_art::fx::{Facing, FxAsk};
use relay_art::render::ask::*;
use relay_art::render::eye::View;
use relay_art::render::light::Gobo;
use relay_art::render::mood::{HazeAsk, Spot};
use relay_art::render::shoot::Tone;
use relay_mesh::math::V3;
use std::ffi::{c_char, c_void, CString};

pub type Name = *const c_char;
#[repr(C)] #[derive(Clone, Copy)] pub struct Text { pub p: *const u8, pub n: usize }
#[repr(C)] #[derive(Clone, Copy)] pub struct MaybeOn { is: bool, on: bool }
#[repr(C)] #[derive(Clone, Copy)]
pub struct CMat { like: Name, color: MaybeV3, nums: [MaybeF; 7], thin: MaybeOn, emit: MaybeV3, more: [MaybeF; 6], wear: MaybeV3, dirt: MaybeV3, maps: [Name; 4], tile: Name, uvscale: MaybeF }
#[repr(C)] #[derive(Clone, Copy)] pub struct CNamed { name: Name, mat: CMat }
#[repr(C)] #[derive(Clone, Copy)]
pub struct CThing { of: Name, at: V3, rot: V3, scale: f32, clip: Name, time: f32, mats: List<CNamed>, seen: bool, rest: bool, cards: MaybeOn, figure: Name, speed: V3, spin: V3, scene: bool }
#[repr(C)] #[derive(Clone, Copy)] pub struct CLightAsk { kind: u32, at: V3, to: MaybeV3, size: [f32; 2], round: bool, r: f32, angle: f32, soft: f32, gobo: u32, watts: V3, seen: bool }
#[repr(C)] #[derive(Clone, Copy)] pub struct CRig { preset: Name, power: f32, turn: f32 }
#[repr(C)] #[derive(Clone, Copy)] pub struct CEnv { kind: u32, even: V3, sky: c::Sky, path: Name, turn: f32, power: f32 }
#[repr(C)] #[derive(Clone, Copy)] pub struct CFloor { kind: u32, dark: f32, mat: CMat, curve: bool }
#[repr(C)] #[derive(Clone, Copy)] pub struct CSpot { of: Name, at: V3 }
#[repr(C)] #[derive(Clone, Copy)] pub struct CEye { name: Name, view: c::View, on_said: bool, on: CSpot, near: MaybeF, named: [bool; 2], to: [CSpot; 2] }
#[repr(C)] #[derive(Clone, Copy)] pub struct CSheet { turns: List<f32>, frames: u32, times: u32, these: List<f32>, clip: Name, cols: u32, gap: u32 }
#[repr(C)] #[derive(Clone, Copy)] pub struct CVideo { seconds: MaybeF, fps: f32, turn: MaybeF, clip: Name, webm: bool }
#[repr(C)] #[derive(Clone, Copy)] pub struct CHaze { much: f32, color: V3, far: MaybeV3, ahead: f32, low: MaybeF, uneven: f32, billows: MaybeF, reach: MaybeF }
#[repr(C)] #[derive(Clone, Copy)] pub struct CSmoke { from: CSpot, kind: Name, size: MaybeF, much: f32, color: MaybeV3, burns: bool, fire: [V3; 2], glow: f32, wind: [f32; 2], time: MaybeF, seed: u32, solid: bool, round: MaybeF, pace: f32, comes: f32 }
#[repr(C)] #[derive(Clone, Copy)] pub struct CMotes { kind: Name, many: u32, size: f32, color: MaybeV3, glow: f32, blur: f32, seed: u32, fires: List<(V3, f32)> }
#[repr(C)] #[derive(Clone, Copy)] pub struct CHalo { placed: bool, at: CSpot, r: MaybeF, width: f32, color: V3, power: f32, style: Name }
#[repr(C)] #[derive(Clone, Copy)] pub struct CRays { from: MaybeV3, to: MaybeV3, angle: f32, gobo: u32, color: V3, power: f32 }
#[repr(C)] #[derive(Clone, Copy)] pub struct CBehind { mood: Name, color: V3, dark: V3, power: f32, placed: bool, at: [f32; 2], seed: u32 }
#[repr(C)] #[derive(Clone, Copy)] pub struct CGrade { warm: f32, contrast: f32, colour: f32, shadows: V3, lights: V3, local: f32 }
#[repr(C)] #[derive(Clone, Copy)] pub struct CMood { has: [bool; 6], haze: CHaze, fog: CHaze, smoke: List<CSmoke>, motes: List<CMotes>, halo: CHalo, rays: CRays, behind: CBehind, vignette: f32, grade: CGrade }
#[repr(C)] #[derive(Clone, Copy)] pub struct CAir { far: f32, mist: f32, thick: f32, level: MaybeF, flat: f32, uneven: f32, billows: MaybeF, color: MaybeV3, rays: f32 }
#[repr(C)] #[derive(Clone, Copy)]
pub struct CWeather { kind: Name, sun: [f32; 2], clouds: f32, size: f32, high: MaybeF, seed: u32, wind: f32, warm: f32, power: f32, stars: f32, hazy: f32, aired: bool, air: CAir, ranges: f32, hold: bool, ahead: f32 }
#[repr(C)] #[derive(Clone, Copy)]
pub struct CAsk {
    of: List<CThing>, mats: List<CNamed>, light: CRig, lights: List<CLightAsk>, has_env: bool, has_sky: bool, env: CEnv, sky: CWeather, spray: List<[f32; 5]>, camera: CEye, cameras: List<CEye>, size: [u32; 2], whole: [f32; 2], part: [f32; 4],
    beside: Name, sizes: List<u32>, floor: CFloor, floor_z: MaybeF, back: u32, back_color: V3, exposure: f32, meter: f32, tone: u32, own_tone: bool, bloom: f32, samples: u32, noise: f32, seconds: MaybeF, seed: u32, denoise: bool, caustics: bool,
    depth: u32, exact: bool, gpu: bool, glow: bool, relief: u32, deep: bool, has_sheet: bool, has_video: bool, sheet: CSheet, video: CVideo, out: Name, mood: CMood, effects: List<u8>, draft: bool, shutter: f32,
}
#[repr(C)] #[derive(Clone, Copy)]
pub struct CLike { name: Name, size: f32, base: f32, slim: f32, tongues: u32, churn: f32, blue: f32, flicker: f32, embers: f32, sunk: f32, casts: f32, gives: f32 }
#[repr(C)] #[derive(Clone, Copy)]
pub struct CFx {
    name: Text, kind: u32, has_at: bool, has_to: bool, has_draws: bool, at: CSpot, to: CSpot, draws: CSpot, path: List<CSpot>, on: Name, bursts: Name, size: f32, ramp: [V3; 3], wild: f32, off: f32,
    glow: f32, light: f32, speed: f32, round: f32, seed: u32, time: f32, many: f32, sparks: f32, wisps: f32, rings: u32, twist: f32, bend: f32, strike: bool, source: bool, rate: f32, to_eye: bool, facing: V3,
    runes: f32, points: u32, seconds: f32, rise: f32, cells: f32, like: CLike, wide: f32, smoke: f32, coals: f32, dust: f32, wind: V3, told: bool, fiery: bool,
}

pub fn list<T>(v: Vec<T>) -> List<T> { let v = Box::leak(v.into_boxed_slice()); List { p: v.as_mut_ptr(), n: v.len(), cap: v.len() } }
pub fn name(s: &str) -> Name { CString::new(s).unwrap().into_raw() }
fn maybe(s: &Option<String>) -> Name { s.as_ref().map_or(std::ptr::null(), |s| name(s)) }
fn f(x: Option<f32>) -> MaybeF { MaybeF { is: x.is_some(), x: x.unwrap_or(0.) } }
fn v(x: Option<V3>) -> MaybeV3 { MaybeV3 { is: x.is_some(), at: x.unwrap_or([0.; 3]) } }
fn on(x: Option<bool>) -> MaybeOn { MaybeOn { is: x.is_some(), on: x == Some(true) } }
fn spot(s: &Spot) -> CSpot { match s { Spot::At(p) => CSpot { of: std::ptr::null(), at: *p }, Spot::Of(n, p) => CSpot { of: name(n), at: *p } } }
fn spot_or(s: &Option<Spot>) -> CSpot { s.as_ref().map_or(CSpot { of: std::ptr::null(), at: [0.; 3] }, spot) }
fn gobo(g: &Gobo) -> u32 { match g { Gobo::None => 0, Gobo::Window => 1, Gobo::Slats => 2, Gobo::Leaves => 3, Gobo::Rays => 4 } }
fn mat(m: &MatAsk) -> CMat {
    CMat { like: maybe(&m.like), color: v(m.color), nums: [m.rough, m.metal, m.coat, m.coat_rough, m.glass, m.ior, m.depth].map(f), thin: on(m.thin), emit: v(m.emit), more: [m.power, m.soft, m.sheer, m.sheen, m.shine, m.alpha].map(f), wear: v(m.wear), dirt: v(m.dirt),
        maps: [0, 1, 2, 3].map(|i| maybe(&m.maps[i])), tile: maybe(&m.tile), uvscale: f(m.uvscale) }
}
fn mats(l: &[(String, MatAsk)]) -> List<CNamed> { list(l.iter().map(|m| CNamed { name: name(&m.0), mat: mat(&m.1) }).collect()) }
pub fn thing(t: &ThingAsk) -> CThing {
    CThing { of: name(&t.of), at: t.at, rot: t.rot, scale: t.scale, clip: maybe(&t.clip), time: t.time, mats: mats(&t.mats), seen: t.seen, rest: t.rest, cards: on(t.cards), figure: maybe(&t.figure), speed: t.speed, spin: t.spin, scene: t.scene }
}
fn light(l: &LightAsk) -> CLightAsk {
    let z = CLightAsk { kind: 0, at: [0.; 3], to: v(None), size: [0.; 2], round: false, r: 0., angle: 0., soft: 0., gobo: 0, watts: [0.; 3], seen: false };
    match l {
        LightAsk::Area { at, to, size, round, watts, seen } => CLightAsk { at: *at, to: v(*to), size: *size, round: *round, watts: *watts, seen: *seen, ..z },
        LightAsk::Ball { at, r, watts, seen } => CLightAsk { kind: 1, at: *at, r: *r, watts: *watts, seen: *seen, ..z },
        LightAsk::Spot { at, to, r, angle, soft, gobo: g, watts, seen } => CLightAsk { kind: 2, at: *at, to: v(*to), r: *r, angle: *angle, soft: *soft, gobo: gobo(g), watts: *watts, seen: *seen, ..z },
        LightAsk::Sun { way, angle, watts, seen } => CLightAsk { kind: 3, at: *way, angle: *angle, watts: *watts, seen: *seen, ..z },
    }
}
fn eye(n: Name, w: &View) -> CEye {
    CEye { name: n, view: c::View { turn: w.turn, tilt: w.tilt, roll: w.roll, from: v(w.from), to: v(w.to), lens: w.lens, flat: w.flat, across: f(w.across), fill: w.fill, fstop: f(w.fstop), focus: v(w.focus), spin: w.spin, pan: w.pan, speed: w.speed },
        on_said: w.on.is_some(), on: spot_or(&w.on), near: f(w.near), named: [0, 1].map(|i| w.named[i].is_some()), to: [0, 1].map(|i| spot_or(&w.named[i])) }
}
fn haze(h: &HazeAsk) -> CHaze { CHaze { much: h.much, color: h.color, far: v(h.far), ahead: h.ahead, low: f(h.low), uneven: h.uneven, billows: f(h.billows), reach: f(h.reach) } }
pub fn ask(a: &Ask) -> CAsk {
    let mut o: CAsk = unsafe { std::mem::zeroed() };
    o.of = list(a.of.iter().map(thing).collect());
    o.mats = mats(&a.mats);
    o.light = CRig { preset: name(&a.light.preset), power: a.light.power, turn: a.light.turn };
    o.lights = list(a.lights.iter().map(light).collect());
    if let Some(e) = &a.env {
        o.has_env = true;
        match e {
            WorldAsk::Even(c) => o.env.even = *c,
            WorldAsk::Sky(s) => { (o.env.kind, o.env.turn, o.env.power) = (1, s.turn, s.power); o.env.sky = c::Sky { top: s.top, horizon: s.horizon, ground: s.ground, fall: s.fall, windows: list(s.windows.iter().map(|w| c::Window { way: w.0, full: w.1, end: w.2, glow: w.3 }).collect()) } }
            WorldAsk::File { path, turn, power } => (o.env.kind, o.env.path, o.env.turn, o.env.power) = (2, name(path), *turn, *power),
        }
    }
    if let Some(w) = &a.sky {
        o.has_sky = true;
        o.sky = CWeather { kind: name(&w.kind), sun: w.sun, clouds: w.clouds, size: w.size, high: f(w.high), seed: w.seed, wind: w.wind, warm: w.warm, power: w.power, stars: w.stars, hazy: w.hazy, aired: w.air.is_some(), ranges: w.ranges, hold: w.hold, ahead: w.ahead, air: o.sky.air };
        if let Some(a) = &w.air { o.sky.air = CAir { far: a.far, mist: a.mist, thick: a.thick, level: f(a.level), flat: a.flat, uneven: a.uneven, billows: f(a.billows), color: v(a.color), rays: a.rays } }
    }
    o.spray = list(a.spray.iter().map(|s| [s.0[0], s.0[1], s.0[2], s.1, s.2]).collect());
    o.camera = eye(std::ptr::null(), &a.camera);
    o.cameras = list(a.cameras.iter().map(|c| eye(name(&c.0), &c.1)).collect());
    (o.size, o.whole, o.part, o.beside, o.sizes) = (a.size, a.whole, a.part, maybe(&a.beside), list(a.sizes.clone()));
    match &a.floor { Floor::None => {} Floor::Shadow(k) => (o.floor.kind, o.floor.dark) = (1, *k), Floor::Solid { mat: m, curve } => (o.floor.kind, o.floor.mat, o.floor.curve) = (2, mat(m), *curve) }
    o.floor_z = f(a.floor_z);
    match a.back { Back::Clear => {} Back::Color(c) => (o.back, o.back_color) = (1, c), Back::World => o.back = 2 }
    (o.exposure, o.meter, o.tone, o.own_tone, o.bloom) = (a.exposure, a.meter, match a.tone { Tone::Neutral => 0, Tone::Agx => 1, Tone::Aces => 2, Tone::Plain => 3 }, a.own_tone, a.bloom);
    (o.samples, o.noise, o.seconds, o.seed, o.denoise, o.caustics, o.depth, o.exact, o.gpu, o.glow, o.deep) = (a.samples, a.noise, f(a.seconds), a.seed, a.denoise, a.caustics, a.depth, a.exact, a.gpu, a.glow, a.deep);
    o.relief = match a.relief { None => 0, Some(relay_art::tex::Green::Godot) => 1, Some(relay_art::tex::Green::Unreal) => 2 };
    if let Some(s) = &a.sheet {
        o.has_sheet = true;
        let (times, these) = match &s.times { Times::Even => (0, Vec::new()), Times::Moments => (1, Vec::new()), Times::These(t) => (2, t.clone()) };
        o.sheet = CSheet { turns: list(s.turns.clone()), frames: s.frames, times, these: list(these), clip: maybe(&s.clip), cols: s.cols.unwrap_or(0), gap: s.gap };
    }
    if let Some(s) = &a.video { o.has_video = true; o.video = CVideo { seconds: f(s.seconds), fps: s.fps, turn: f(s.turn), clip: maybe(&s.clip), webm: s.webm } }
    o.out = maybe(&a.out);
    let (m, d) = (&mut o.mood, &a.mood);
    m.has = [d.haze.is_some(), d.fog.is_some(), d.halo.is_some(), d.rays.is_some(), d.behind.is_some(), d.grade.is_some()];
    if let Some(h) = &d.haze { m.haze = haze(h) }
    if let Some(h) = &d.fog { m.fog = haze(h) }
    m.smoke = list(d.smoke.iter().map(|s| CSmoke { from: spot(&s.from), kind: name(&s.kind), size: f(s.size), much: s.much, color: v(s.color), burns: s.fire.is_some(), fire: s.fire.unwrap_or_default(), glow: s.glow, wind: s.wind, time: f(s.time), seed: s.seed, solid: s.solid, round: f(s.round), pace: s.pace, comes: s.comes }).collect());
    m.motes = list(d.motes.iter().map(|s| CMotes { kind: name(&s.kind), many: s.many, size: s.size, color: v(s.color), glow: s.glow, blur: s.blur, seed: s.seed, fires: list(s.fires.clone()) }).collect());
    if let Some(h) = &d.halo { m.halo = CHalo { placed: h.at.is_some(), at: spot_or(&h.at), r: f(h.r), width: h.width, color: h.color, power: h.power, style: name(&h.style) } }
    if let Some(r) = &d.rays { m.rays = CRays { from: v(r.from), to: v(r.to), angle: r.angle, gobo: gobo(&r.gobo), color: r.color, power: r.power } }
    if let Some(b) = &d.behind { m.behind = CBehind { mood: name(&b.mood), color: b.color, dark: b.dark, power: b.power, placed: b.at.is_some(), at: b.at.unwrap_or_default(), seed: b.seed } }
    m.vignette = d.vignette;
    if let Some(g) = &d.grade { m.grade = CGrade { warm: g.warm, contrast: g.contrast, colour: g.colour, shadows: g.shadows, lights: g.lights, local: g.local } }
    (o.draft, o.shutter) = (a.draft, a.shutter);
    o
}
pub fn fx(a: &FxAsk) -> CFx {
    let l = &a.like;
    let n = name(&a.name);
    CFx {
        name: Text { p: n.cast(), n: a.name.len() }, kind: a.kind as u32, has_at: a.at.is_some(), has_to: a.to.is_some(), has_draws: a.draws.is_some(), at: spot_or(&a.at), to: spot_or(&a.to), draws: spot_or(&a.draws), path: list(a.path.iter().map(spot).collect()),
        on: maybe(&a.on), bursts: maybe(&a.bursts), size: a.size, ramp: a.ramp, wild: a.wild, off: a.off,
        glow: a.glow, light: a.light, speed: a.speed, round: a.round, seed: a.seed, time: a.time, many: a.many, sparks: a.sparks, wisps: a.wisps, rings: a.rings, twist: a.twist, bend: a.bend, strike: a.strike, source: a.source, rate: a.rate,
        to_eye: a.facing == Facing::Eye, facing: match a.facing { Facing::Way(w) => w, Facing::Eye => [0.; 3] }, runes: a.runes, points: a.points, seconds: a.seconds, rise: a.rise, cells: a.cells,
        like: CLike { name: name(l.name), size: l.size, base: l.base, slim: l.slim, tongues: l.tongues, churn: l.churn, blue: l.blue, flicker: l.flicker, embers: l.embers, sunk: l.sunk, casts: l.casts, gives: l.gives },
        wide: a.wide, smoke: a.smoke, coals: a.coals, dust: a.dust, wind: a.wind, told: a.told, fiery: a.fiery,
    }
}
#[allow(dead_code)] pub type Any = *const c_void;
