//! The air a mood asks for, its halo and motes, what is far behind, and the last touch of colour.
use crate::c::*;
use crate::parts::{self, Keep, Luck};
use crate::scenes;
use relay_art::render::mood::{self as m, Behind, Grade, Hangs, HaloAsk, HazeAsk, Mote, MotesAsk, RaysAsk, SmokeAsk, Spot};
use relay_art::render::shoot::{Film, Print as RPrint};
use relay_mesh::math::V3;
use std::ffi::{c_char, CString};

type Name = *const c_char;
#[repr(C)] #[derive(Clone, Copy)] struct CSpot { of: Name, at: V3 }
#[repr(C)] #[derive(Clone, Copy)] struct CHazeAsk { much: f32, color: V3, far: MaybeV3, ahead: f32, low: MaybeF, uneven: f32, billows: MaybeF, reach: MaybeF }
#[repr(C)] #[derive(Clone, Copy)] struct CSmoke { from: CSpot, kind: Name, size: MaybeF, much: f32, color: MaybeV3, burns: bool, fire: [V3; 2], glow: f32, wind: V2, time: MaybeF, seed: u32, solid: bool, round: MaybeF, pace: f32, comes: f32 }
#[repr(C)] #[derive(Clone, Copy)] struct CMotes { kind: Name, many: u32, size: f32, color: MaybeV3, glow: f32, blur: f32, seed: u32, fires: List<(V3, f32)> }
#[repr(C)] #[derive(Clone, Copy)] struct CHalo { placed: bool, at: CSpot, r: MaybeF, width: f32, color: V3, power: f32, style: Name }
#[repr(C)] #[derive(Clone, Copy)] struct CRays { from: MaybeV3, to: MaybeV3, angle: f32, gobo: u32, color: V3, power: f32 }
#[repr(C)] #[derive(Clone, Copy)] struct CBehind { mood: Name, color: V3, dark: V3, power: f32, placed: bool, at: V2, seed: u32 }
#[repr(C)] #[derive(Clone, Copy)] struct CGrade { warm: f32, contrast: f32, colour: f32, shadows: V3, lights: V3, local: f32 }
#[repr(C)] #[derive(Clone, Copy)] struct CLayer { thick: f32, color: V3, far: MaybeV3, lies: bool, low: V2, uneven: f32, billows: f32, seed: u32 }
#[repr(C)] #[derive(Clone, Copy)] struct CHaze { mid: V3, reach: f32, ahead: f32, layers: List<CLayer>, sharp: V3, turns: V3, turned: f32 }
#[repr(C)] #[derive(Clone, Copy)] struct CPuff { cloud: P, at: V3, size: f32, thick: f32, color: V3, ahead: f32, fire: [V3; 2], glow: f32 }
#[repr(C)] #[derive(Debug, Clone, Copy, Default)]
struct CPlume {
    n: [usize; 3], brief: usize, fine: usize, from: f32, tall: f32, rim: f32, heat: f32, rise: f32, curl: f32, cool: f32, drag: f32, gust: f32, gusts: f32, stir: f32, stirs: f32, calm: f32, stray: f32, thins: V2, points: usize, burst: usize,
    blast: f32, swells: f32, bursts: u32, throws: f32, ground: f32, lean: f32, clumps: V2, frays: f32, swirl: f32, arms: u32, tongues: f32, wind: V3, full: usize, burns: bool, cools: f32, open: bool, seed: u32, shutter: f32,
}
#[repr(C)] #[derive(Clone, Copy, Default)] struct CHangs { at: V3, far: f32, from: V3, way: V3, to: V3, which: u32, seed: u32, lit: bool }
#[repr(C)] #[derive(Clone, Copy, Default)] struct CMote { lets: f32, light: V3 }
type Sees = extern "C" fn(P, *const CHangs, *mut CMote) -> bool;
#[allow(improper_ctypes)]
extern "C" {
    fn mood_thin(m: M, haze: *const CHazeAsk, fog: *const CHazeAsk, mid: V3_, r: f32, ground: f32, eye: *const Eye, out: *mut CHaze) -> bool;
    fn mood_plume(s: *const CSmoke, fine: f32, out: *mut CPlume) -> bool;
    fn mood_step(s: *const CSmoke, on: f32, out: *mut usize) -> bool;
    fn mood_lap(s: *const CSmoke, on: f32) -> i32;
    fn mood_high(s: *const CSmoke, r: f32) -> f32;
    fn mood_puff(s: *const CSmoke, cloud: P, at: V3_, r: f32) -> CPuff;
    fn mood_rays(a: *const CRays, mid: V3_, r: f32, back: V3_) -> Light;
    fn mood_halo(m: M, h: *const CHalo, at: V3_, r: f32, mat: *mut Material) -> CMesh;
    fn mood_under(b: *const CBehind, f: *mut crate::c::Film, on: *const V2, whole: *const V2, part: *const [f32; 4], threads: u32);
    fn mood_asks(m: M, a: *const CMotes, size: *const [usize; 2], eye: *const Eye, part: *const [f32; 4], r: f32, t: f32, open: f32) -> List<CHangs>;
    fn mood_over(a: *const CMotes, f: *mut crate::c::Film, sees: Sees, of: P, eye: *const Eye, part: *const [f32; 4], r: f32, t: f32, open: f32, threads: u32);
    fn mood_finish(p: *mut Print, g: *const CGrade, v: f32, whole: *const V2, part: *const [f32; 4], threads: u32);
    fn mood_mote(s: *const Scene, h: *const CHangs, floats: extern "C" fn(P, V3_, V3_, f32, u32, u32) -> V3_, of: P, out: *mut CMote) -> bool;
}
fn hang(h: &Hangs) -> CHangs { CHangs { at: h.at, far: h.far, from: h.from, way: h.way, to: h.to, which: h.which, seed: h.seed, lit: h.lit } }
fn back(h: &CHangs) -> Hangs { Hangs { at: h.at, far: h.far, from: h.from, way: h.way, to: h.to, which: h.which, seed: h.seed, lit: h.lit } }
impl Bits for CHangs { fn bits(&self, to: &mut Vec<u64>) { (self.at, self.far, self.from, self.way, self.to, self.which, self.seed, self.lit).bits(to) } }
/// Any answer will do that both are given: one in five hidden.
fn met(h: &Hangs) -> Option<Mote> { (h.which % 5 != 1).then(|| Mote { lets: 0.5 + 0.5 * h.way[0].abs(), light: h.to.map(|x| x.abs() * 0.3) }) }
extern "C" fn sees(_: P, h: *const CHangs, o: *mut CMote) -> bool { match met(&back(unsafe { &*h })) { Some(a) => { unsafe { *o = CMote { lets: a.lets, light: a.light } }; true } None => false } }
extern "C" fn floats(of: P, p: V3_, to: V3_, g: f32, seed: u32, many: u32) -> V3_ { V3_(unsafe { &*of.cast::<relay_art::render::scene::Scene>() }.floating(p.0, Some((to.0, g)), seed, many)) }
fn name(k: &mut Keep, s: &str) -> Name { let c = CString::new(s).unwrap(); let p = c.as_ptr(); k.put(c); p }

fn plume(p: &relay_art::fluid::plume::Plume) -> String { format!("{p:?}") }
fn some_film(r: &mut Luck, w: usize, h: usize) -> (Film, Vec<V3>, Vec<f32>) {
    let light: Vec<V3> = (0..w * h).map(|_| r.part3()).collect();
    let clear: Vec<f32> = (0..w * h).map(|_| if r.odd(40) { f32::NAN } else { r.part() * 1.1 }).collect();
    let mut f = Film::default();
    (f.size, f.light, f.clear) = ([w, h], light.clone(), clear.clone());
    (f, light, clear)
}
fn c_film(w: usize, h: usize, l: &[V3], c: &[f32]) -> crate::c::Film { let mut f: crate::c::Film = unsafe { std::mem::zeroed() }; (f.size, f.light, f.clear) = ([w, h], List::of(l), List::of(c)); f }

pub fn moods() {
    let mut r = Luck(8);
    let mut seen = [0usize; 3];
    for i in 0..3000 {
        let (mut k, mut mem) = (Keep::default(), Mem::new());
        let eye = scenes::some_eye(&mut r);
        let mut eye = eye;
        if r.odd(3) { eye.goes = Some(relay_art::render::eye::Goes { about: r.v3(1.), spin: r.by(-20., 20.), pan: [r.by(-5., 5.), 0.], shift: r.v3(0.3) }) }
        let ce = parts::eye(&eye);
        let (mid, reach, ground) = (r.v3(1.), r.by(0.01, 3.), r.by(-1., 1.));
        let ask = |r: &mut Luck| HazeAsk { much: r.part(), color: r.part3(), far: r.odd(2).then(|| r.part3()), ahead: r.one(), low: r.odd(2).then(|| r.one()), uneven: r.one(), billows: r.odd(2).then(|| r.one()), reach: r.odd(3).then(|| r.by(0.1, 9.)) };
        let to = |h: &HazeAsk| CHazeAsk { much: h.much, color: h.color, far: h.far.into(), ahead: h.ahead, low: h.low.into(), uneven: h.uneven, billows: h.billows.into(), reach: h.reach.into() };
        let all = m::Mood { haze: r.odd(2).then(|| ask(&mut r)), fog: r.odd(2).then(|| ask(&mut r)), ..Default::default() };
        let (h, f) = (all.haze.as_ref().map(to), all.fog.as_ref().map(to));
        let mut o: CHaze = unsafe { std::mem::zeroed() };
        let is = unsafe { mood_thin(&mut *mem, h.as_ref().map_or(std::ptr::null(), |h| h), f.as_ref().map_or(std::ptr::null(), |h| h), V3_(mid), reach, ground, &ce, &mut o) };
        let a = m::thin(&all, mid, reach, ground, &eye);
        same!(a.map(|a| ((a.mid, a.reach, a.ahead, a.turns), a.layers.iter().map(|l| (l.thick, l.color, l.far, l.low, l.uneven, l.billows, l.seed)).collect::<Vec<_>>())),
            is.then(|| ((o.mid, o.reach, o.ahead, (o.sharp, o.turns, o.turned)), o.layers.get().iter().map(|l| (l.thick, l.color, l.far, l.lies.then_some(l.low), l.uneven, l.billows, l.seed)).collect::<Vec<_>>())), "the haze {i}: {all:?}");

        let kinds = relay_art::fluid::plume::KINDS;
        let kind = kinds[r.of(kinds.len())];
        let s = SmokeAsk { from: Spot::At([0.; 3]), kind: kind.into(), size: r.odd(2).then(|| r.by(0.1, 3.)), much: r.by(0., 3.), color: r.odd(2).then(|| r.part3()), fire: r.odd(3).then(|| [r.part3(), r.part3()]), glow: r.one(), wind: [r.by(-1., 1.), r.by(-1., 1.)], time: r.odd(2).then(|| r.by(-1., 9.)), seed: r.next() as u32, solid: true, round: r.odd(3).then(|| r.by(0.2, 5.)), pace: r.by(0.2, 3.), comes: 0. };
        let cs = CSmoke { from: CSpot { of: std::ptr::null(), at: [0.; 3] }, kind: name(&mut k, kind), size: s.size.into(), much: s.much, color: s.color.into(), burns: s.fire.is_some(), fire: s.fire.unwrap_or_default(), glow: s.glow, wind: s.wind, time: s.time.into(), seed: s.seed, solid: true, round: s.round.into(), pace: s.pace, comes: 0. };
        let (fine, on) = ([1., 0.45, r.by(0., 1.5)][r.of(3)], r.by(-2., 100.));
        let (mut p, mut st) = (CPlume::default(), 0usize);
        assert!(unsafe { mood_plume(&cs, fine, &mut p) && mood_step(&cs, on, &mut st) });
        let a = s.plume(fine);
        // Its other numbers are plume_named's, held against the Rust in c_fluid.rs; the two must say the same of those that are changed here.
        same!((a.fine, a.points, a.wind, a.seed, a.full, a.shutter), (p.fine, p.points, p.wind, p.seed, p.full, p.shutter), "plume {i}: {}", plume(&a));
        same!((s.step(on), s.lap(on) as i64, s.high(reach)), (st, unsafe { mood_lap(&cs, on) } as i64, unsafe { mood_high(&cs, reach) }), "step {i}: {s:?} at {on}");
        let a = s.puff(std::sync::Arc::new(Empty.cloud()), mid, reach);
        let b = unsafe { mood_puff(&cs, std::ptr::null(), V3_(mid), reach) };
        same!((a.at, a.size, a.thick, a.color, a.ahead, a.fire, a.glow), (b.at, b.size, b.thick, b.color, b.ahead, b.fire, b.glow), "puff {i}: {s:?}");

        let gobo = r.of(5);
        let a = RaysAsk { from: r.odd(2).then(|| r.v3(4.)), to: r.odd(2).then(|| r.v3(1.)), angle: r.by(1., 170.), gobo: relay_art::render::light::Gobo::named(relay_art::render::light::Gobo::NAMES[gobo % relay_art::render::light::Gobo::NAMES.len()]).unwrap(), color: r.part3(), power: r.by(0., 4.) };
        let c = CRays { from: a.from.into(), to: a.to.into(), angle: a.angle, gobo: a.gobo as u32, color: a.color, power: a.power };
        let bk = if r.odd(6) { [0., 0., 1.] } else { r.way() };
        same!(parts::light(&a.light(mid, reach, bk)), unsafe { mood_rays(&c, V3_(mid), reach, V3_(bk)) }, "rays {i}");

        if i < 60 {
            let style = m::HALOS[i % m::HALOS.len()];
            let h = HaloAsk { at: None, r: None, width: r.by(0.1, 4.), color: r.part3(), power: r.by(0., 3.), style: style.into() };
            let c = CHalo { placed: false, at: CSpot { of: std::ptr::null(), at: [0.; 3] }, r: None.into(), width: h.width, color: h.color, power: h.power, style: name(&mut k, style) };
            let mut mat = unsafe { material_plain() };
            let b = unsafe { mood_halo(&mut *mem, &c, V3_(mid), reach, &mut mat) };
            let (a, am) = m::halo(&h, mid, reach);
            same!((&a.positions[..], &a.corner_verts[..], &a.face_offsets[..]), (b.at, b.corners, b.from), "halo {i} {style}");
            same!(parts::material(&am, &mut k), mat, "halo's stuff {i}");
        }
        if i >= 500 { continue }
        let part = if r.odd(2) { [0., 0., 1., 1.] } else { [r.by(0., 0.4), r.by(0., 0.4), r.by(0.6, 1.), r.by(0.6, 1.)] };
        let (w, h) = (1 + r.of(70), 1 + r.of(50));
        let whole = [w as f32 / (part[2] - part[0]), h as f32 / (part[3] - part[1])];
        let mood = m::BEHINDS[i % m::BEHINDS.len()];
        let b = Behind { mood: mood.into(), color: r.part3(), dark: r.part3(), power: r.by(0., 2.), at: r.odd(3).then(|| r.two()), seed: r.of(1000) as u32 };
        let c = CBehind { mood: name(&mut k, mood), color: b.color, dark: b.dark, power: b.power, placed: b.at.is_some(), at: b.at.unwrap_or_default(), seed: b.seed };
        let (mut f, l, cl) = some_film(&mut r, w, h);
        let mut g = c_film(w, h, &l, &cl);
        let on = r.two();
        b.under(&mut f, on, whole, part);
        unsafe { mood_under(&c, &mut g, &on, &whole, &part, 1 + i as u32 % 8) };
        same!((&f.light, &f.clear), (g.light, g.clear), "behind {i} {mood}");

        let kind = ["embers", "sparks", "dust", "ash", "snow"][i % 5];
        let a = MotesAsk { kind: kind.into(), many: r.of(400) as u32, size: r.by(0.2, 4.), color: r.odd(4).then(|| r.part3()), glow: r.by(0., 3.), blur: r.by(0., 3.), seed: r.next() as u32, fires: (0..if r.odd(2) { r.of(4) } else { 0 }).map(|_| (r.v3(1.), r.by(0.1, 1.))).collect() };
        let fires: &[(V3, f32)] = &a.fires;
        let c = CMotes { kind: name(&mut k, kind), many: a.many, size: a.size, color: a.color.into(), glow: a.glow, blur: a.blur, seed: a.seed, fires: List::of(fires) };
        let (t, open) = (if r.odd(3) { 0. } else { r.by(0., 20.) }, if r.odd(2) { r.by(0., 0.1) } else { 0. });
        let asks = a.asks([w, h], &eye, part, reach, t, open);
        let b = unsafe { mood_asks(&mut *mem, &c, &[w, h], &ce, &part, reach, t, open) };
        seen[0] += asks.len();
        same!(asks.iter().map(hang).collect::<Vec<_>>(), b, "motes asked {i} {kind}");
        let before = f.light.clone();
        a.over(&mut f, &met, &eye, part, reach, t, open);
        unsafe { mood_over(&c, &mut g, sees, std::ptr::null(), &ce, &part, reach, t, open, 1 + i as u32 % 8) };
        same!(f.light, g.light, "motes {i} {kind}: {a:?} at {t}, {open}");
        seen[1] += f.light.iter().zip(&before).filter(|(a, b)| a != b).count();

        let px: Vec<[f32; 4]> = (0..w * h).map(|_| { let a = r.part(); [r.one() * a, r.one() * a, r.one() * 1.2 * a, a] }).collect();
        let mut p = RPrint { size: [w, h], px: px.clone() };
        let mut cp = Print { size: [w, h], px: List::of(&px) };
        let g = r.of(4).gt(&0).then(|| if r.odd(4) { Grade::OPEN } else { Grade { warm: r.by(-1., 1.), contrast: if r.odd(3) { 0. } else { r.by(-1., 1.) }, colour: r.by(0., 3.), shadows: r.part3(), lights: r.part3(), local: 0. } });
        let cg = g.as_ref().map(|g| CGrade { warm: g.warm, contrast: g.contrast, colour: g.colour, shadows: g.shadows, lights: g.lights, local: g.local });
        let v = r.part();
        m::finish(&mut p, g.as_ref(), v, whole, part);
        unsafe { mood_finish(&mut cp, cg.as_ref().map_or(std::ptr::null(), |g| g), v, &whole, &part, 1 + i as u32 % 8) };
        same!(p.px, cp.px, "finished {i}: {g:?} {v}");
        seen[2] += 1;
    }
    assert!(seen.iter().all(|n| *n > 400), "{seen:?}");
    // Those a scene is asked about, with things before them.
    let s = scenes::set(&mut r, 5, false, &[]);
    let things = s.things(0, 1);
    let mut b = scenes::both(&[&things], 0., vec![parts::some_light(&mut r).0, parts::some_light(&mut r).0], relay_art::render::light::World::even([0.3; 3]).into(), None, 1);
    b.hand_in();
    let eye = scenes::some_eye(&mut r);
    let a = MotesAsk { kind: "dust".into(), many: 2000, size: 1., color: None, glow: 1., blur: 1., seed: 4, fires: Vec::new() };
    let mut hid = 0;
    for h in a.asks([64, 48], &eye, [0., 0., 1., 1.], 1.6, 0.5, 0.) {
        let mut o = CMote::default();
        let is = unsafe { mood_mote(&b.c, &hang(&h), floats, (&raw const b.rust).cast(), &mut o) };
        hid += !is as usize;
        same!(b.rust.mote(&h).map(|m| (m.lets, m.light)), is.then_some((o.lets, o.light)), "a mote");
    }
    assert!(hid > 20, "{hid}");
}
/// A cloud of nothing, for a puff that is not looked into.
struct Empty;
impl Empty { fn cloud(&self) -> relay_art::fluid::Cloud { relay_art::fluid::Cloud { n: [0; 3], lo: [0.; 3], step: 1., thick: Vec::new(), heat: Vec::new(), blocks: Vec::new(), wide: [0; 3], lost: false } } }
