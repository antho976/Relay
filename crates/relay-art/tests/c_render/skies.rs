//! Skies with weather: their tables, clouds, stars and mountains, and whole pictures of them.
use crate::c::*;
use crate::parts::{self, Keep, Luck};
use crate::scenes;
use relay_art::render::sky::{self as s, SkyAsk, Weather};
use relay_mesh::math::V3;
use std::ffi::{c_char, CString};

type Name = *const c_char;
#[repr(C)] #[derive(Clone, Copy)] struct Grain { v: List<V2> }
#[repr(C)] #[derive(Clone, Copy)] struct Air { far: f32, mist: f32, thick: f32, level: MaybeF, flat: f32, uneven: f32, billows: MaybeF, color: MaybeV3, rays: f32 }
#[repr(C)] #[derive(Clone, Copy)] struct Kind { sun: V2, heaps: f32, wide: f32, tall: f32, layer: f32, high: f32, thick: f32, veil: f32, dust: f32, air: Name }
#[repr(C)] #[derive(Clone, Copy)] struct Ask { kind: Name, sun: V2, clouds: f32, size: f32, high: MaybeF, seed: u32, wind: f32, warm: f32, power: f32, stars: f32, hazy: f32, aired: bool, air: Air, ranges: f32, hold: bool, ahead: f32 }
#[repr(C)] #[derive(Clone, Copy)] struct Balls { x: [f32; 8], y: [f32; 8], z: [f32; 8], r: [f32; 8] }
#[repr(C)] #[derive(Clone, Copy)] struct Heap { mid: V3, reach: f32, foot: f32, top: f32, grain: f32, seed: V3, balls: List<Balls> }
#[repr(C)] #[derive(Clone, Copy)] struct Shreds { high: f32, thick: f32, much: f32, wide: f32, wind: V2, seed: V3 }
#[repr(C)] struct Skyward { dust: f32, lets: List<V3>, many: List<V3> }
#[repr(C)] struct CWeather { ask: Ask, grain: *const Grain, way: V3, sun: V3, shade: V3, air: Skyward, on_clouds: V3, heaps: List<Heap>, layered: bool, layer: Shreds, veil: f32, low: f32, turn: f32, by: V3, clear: List<V3>, moon: bool, under: V3 }
#[repr(C)] #[derive(Clone, Copy)] struct Plate { n: [usize; 2], px: List<V3>, eye: Eye }
#[allow(improper_ctypes)]
extern "C" {
    fn sky_grain(m: M, threads: u32, out: *mut Grain);
    fn sky_kind(name: Name, out: *mut Kind) -> bool;
    fn sky_air(name: Name, out: *mut Air) -> bool;
    fn sky_weather(m: M, a: *const Ask, g: *const Grain, threads: u32, out: *mut CWeather);
    fn sky_open(w: *const CWeather, d: V3_) -> V3_;
    fn sky_edge(w: *const CWeather, d: V3_) -> V3_;
    fn sky_clouds(w: *const CWeather, d: V3_, fine: f32, u: f32, left: *mut f32) -> V3_;
    fn sky_seen(w: *const CWeather, d: V3_, fine: f32, u: f32, stars: bool, disc: bool) -> V3_;
    fn sky_disc(w: *const CWeather) -> V3_;
    fn sky_light(w: *const CWeather) -> Light;
    fn sky_world(m: M, w: *const CWeather, wide: usize, threads: u32) -> World;
    fn sky_round(m: M, w: *const CWeather, wide: usize, sharp: bool, threads: u32) -> List<V3>;
    fn sky_plate(m: M, w: *const CWeather, eye: *const Eye, size: *const [u32; 2], threads: u32) -> Plate;
    fn sky_plate_see(p: *const Plate, d: V3_, out: *mut V3) -> bool;
    fn sky_hdr(m: M, wide: usize, high: usize, px: *const List<V3>) -> List<u8>;
}
impl Bits for MaybeF { fn bits(&self, to: &mut Vec<u64>) { self.is.then_some(self.x).bits(to) } }
fn name(k: &mut Keep, s: &str) -> Name { let c = CString::new(s).unwrap(); let p = c.as_ptr(); k.put(c); p }
fn air(a: &s::AirAsk) -> Air { Air { far: a.far, mist: a.mist, thick: a.thick, level: a.level.into(), flat: a.flat, uneven: a.uneven, billows: a.billows.into(), color: a.color.into(), rays: a.rays } }
fn ask(a: &SkyAsk, k: &mut Keep) -> Ask {
    let none = Air { far: 0., mist: 0., thick: 0., level: None.into(), flat: 0., uneven: 0., billows: None.into(), color: None.into(), rays: 0. };
    Ask { kind: name(k, &a.kind), sun: a.sun, clouds: a.clouds, size: a.size, high: a.high.into(), seed: a.seed, wind: a.wind, warm: a.warm, power: a.power, stars: a.stars, hazy: a.hazy, aired: a.air.is_some(), air: a.air.as_ref().map_or(none, air), ranges: a.ranges, hold: a.hold, ahead: a.ahead }
}
fn asked(r: &mut Luck, i: usize) -> SkyAsk {
    let mut v = serde_json::json!({"kind": s::KINDS[i % s::KINDS.len()], "seed": r.of(1000), "ahead": r.by(-180., 180.)});
    let o = v.as_object_mut().unwrap();
    // The first of each as it is without a word said; then with all kinds of things said.
    if i >= s::KINDS.len() {
        if r.odd(2) { let high = [r.by(-10., 90.), r.by(0., 12.), 90., 0.][r.of(4)]; o.insert("sun".into(), serde_json::json!([r.by(-180., 180.), high])); }
        if r.odd(2) { o.insert("clouds".into(), r.part().into()); }
        if r.odd(3) { o.insert("size".into(), r.by(0.4, 3.).into()); }
        if r.odd(3) { o.insert("high".into(), r.by(100., 6000.).into()); }
        if r.odd(2) { o.insert("ranges".into(), r.by(0., 3.).into()); }
        if r.odd(2) { o.insert("stars".into(), r.part().into()); }
        if r.odd(2) { o.insert("hazy".into(), r.by(0., 4.).into()); }
        if r.odd(2) { o.insert("warm".into(), r.by(-1., 1.).into()); }
        o.insert("wind".into(), r.by(-180., 180.).into());
        o.insert("power".into(), r.by(0., 3.).into());
    }
    SkyAsk::read(&v).unwrap()
}

pub fn skies() {
    let (mut k, mut m) = (Keep::default(), Mem::new());
    let mut g = Grain { v: List::of(&[]) };
    unsafe { sky_grain(&mut *m, 2, &mut g) };
    same!(&s::grain().v, g.v, "the grain");
    for n in s::KINDS {
        let mut c: Kind = unsafe { std::mem::zeroed() };
        assert!(unsafe { sky_kind(name(&mut k, n), &mut c) });
        let a = s::kind(n);
        same!((a.sun, (a.heaps, a.wide, a.tall, a.layer), a.high, a.thick, a.veil, a.dust), (c.sun, (c.heaps, c.wide, c.tall, c.layer), c.high, c.thick, c.veil, c.dust), "kind {n}");
        assert_eq!(a.air, unsafe { std::ffi::CStr::from_ptr(c.air) }.to_str().unwrap());
        assert!(!unsafe { sky_air(name(&mut k, n), &mut air(&s::air("clear"))) } || s::AIRS.contains(n));
    }
    for n in s::AIRS {
        let mut c = air(&s::air("sea"));
        assert!(unsafe { sky_air(name(&mut k, n), &mut c) } && !unsafe { sky_kind(name(&mut k, "none"), &mut std::mem::zeroed()) });
        let a = s::air(n);
        same!((a.far, a.mist, a.thick, (a.level, a.flat), a.uneven, a.billows, a.color, a.rays), (c.far, c.mist, c.thick, (c.level, c.flat), c.uneven, c.billows, c.color, c.rays), "air {n}");
    }
    let mut r = Luck(31);
    let (mut heaped, mut layered, mut hidden) = (0, 0, 0);
    for i in 0..36 {
        let (mut k, mut m) = (Keep::default(), Mem::new());
        let a = asked(&mut r, i);
        let ca = ask(&a, &mut k);
        let threads = if i % 2 == 0 { 1 } else { 8 };
        let w = Weather::new(&a);
        let mut c: CWeather = unsafe { std::mem::zeroed() };
        unsafe { sky_weather(&mut *m, &ca, &g, threads, &mut c) };
        same!(((w.way, w.sun), w.shade, w.on_clouds, w.veil, w.low, w.by, w.moon, w.under), ((c.way, c.sun), c.shade, c.on_clouds, c.veil, c.low, c.by, c.moon, c.under), "weather {i}: {a:?}");
        same!((&w.air.lets, &w.air.many, w.air.dust), (c.air.lets, c.air.many, c.air.dust), "air {i}: {a:?}");
        same!(&w.clear, c.clear, "clear {i}: {a:?}");
        same!(w.layer.as_ref().map(|l| (l.high, l.thick, l.much, l.wide, l.wind, l.seed)), c.layered.then_some((c.layer.high, c.layer.thick, c.layer.much, c.layer.wide, c.layer.wind, c.layer.seed)), "layer {i}: {a:?}");
        same!(w.heaps.len(), c.heaps.get().len(), "heaps {i}");
        for (j, (h, e)) in w.heaps.iter().zip(c.heaps.get()).enumerate() {
            same!((h.mid, h.reach, h.foot, h.top, h.grain, h.seed), (e.mid, e.reach, e.foot, e.top, e.grain, e.seed), "heap {i} {j}");
            let b = e.balls.get();
            same!((&h.x, &h.y, &h.z, &h.r), (b.iter().map(|b| b.x).collect::<Vec<_>>(), b.iter().map(|b| b.y).collect::<Vec<_>>(), b.iter().map(|b| b.z).collect::<Vec<_>>(), b.iter().map(|b| b.r).collect::<Vec<_>>()), "balls {i} {j}");
        }
        heaped += w.heaps.len();
        layered += w.layer.is_some() as usize;
        same!((w.disc(), parts::light(&w.light())), (unsafe { sky_disc(&c) }.0, unsafe { sky_light(&c) }), "sun {i}");
        for j in 0..3000 {
            // Mostly low, where all of it is; now and then by the sun, or straight along an axis.
            let mut d = r.way();
            if r.odd(2) { d[2] *= 0.15; d = relay_mesh::math::unit(d) }
            if r.odd(9) { d = relay_mesh::math::unit(relay_mesh::math::add(w.way, r.v3(0.012))) }
            let (fine, u) = ([0.0003, 0.002, r.by(0., 0.05)][r.of(3)], r.one());
            same!((w.open(d), w.edge(d)), (unsafe { sky_open(&c, V3_(d)) }.0, unsafe { sky_edge(&c, V3_(d)) }.0), "open {i} {j}: {d:?}");
            let mut left = 0.;
            let (l, e) = w.clouds(d, fine, u);
            same!((l, e), (unsafe { sky_clouds(&c, V3_(d), fine, u, &mut left) }.0, left), "clouds {i} {j}: {d:?} {fine} {u} {a:?}");
            hidden += (e < 0.5) as usize;
            let (stars, disc) = (r.odd(2), r.odd(2));
            same!(w.seen(d, fine, u, stars, disc), unsafe { sky_seen(&c, V3_(d), fine, u, stars, disc) }.0, "seen {i} {j}: {d:?} {fine} {u} {stars} {disc} {a:?}");
        }
        if i % 3 != 0 { continue }
        let wide = 2 * (4 + r.of(20));
        same!(parts::world(&w.world(wide)), unsafe { sky_world(&mut *m, &c, wide, threads) }, "world {i}");
        let round = w.round(wide, true);
        let cr = unsafe { sky_round(&mut *m, &c, wide, true, threads) };
        same!(&round, cr, "round {i}");
        same!(w.hdr(wide), unsafe { sky_hdr(&mut *m, wide, wide / 2, &cr) }, "hdr {i}");
        let eye = scenes::some_eye(&mut r);
        let ce = parts::eye(&eye);
        let size = [1 + r.of(40) as u32, 1 + r.of(30) as u32];
        let p = w.plate(&eye, size);
        let cp = unsafe { sky_plate(&mut *m, &c, &ce, &size, threads) };
        same!((p.n, &p.px[..]), (cp.n, cp.px), "plate {i}");
        for j in 0..500 {
            let d = if r.odd(4) { r.way() } else { let (x, y) = eye.slope(r.one(), r.one()); relay_mesh::math::add(relay_mesh::math::mul(eye.back, -1.), relay_mesh::math::add(relay_mesh::math::mul(eye.right, x), relay_mesh::math::mul(eye.up, y))) };
            let mut o = [0.; 3];
            let is = unsafe { sky_plate_see(&cp, V3_(d), &mut o) };
            same!(p.see(d), is.then_some(o), "plate {i} {j}: {d:?}");
        }
    }
    // Rows of every length, with runs and without, and light that no byte holds.
    for i in 0..400 {
        let mut m = Mem::new();
        let (wide, high) = ([1 + r.of(20), 100 + r.of(300), 8, 7][r.of(4)], 1 + r.of(4));
        let mut last = [0.; 3];
        let px: Vec<V3> = (0..wide * high).map(|_| { if !r.odd(3) || i % 4 == 0 { last = std::array::from_fn(|_| match r.of(40) { 0 => f32::INFINITY, 1 => f32::NAN, 2 => -1., 3 => 3e38, 4 => 1e-40, 5 => 0., _ => r.one() * [1., 100., 1e-9][r.of(3)] }) } last }).collect();
        same!(s::write_hdr(wide, high, &px), unsafe { sky_hdr(&mut *m, wide, high, &List::of(&px)) }, "hdr {i}: {wide} {high}");
    }
    println!("weather: {heaped} heaps, {layered} layers, {hidden} ways through cloud");
    assert!(heaped > 500 && layered > 10 && hidden > 5000);
}

/// The same for a sky with clouds: made ready, all round it, and as an eye has it.
pub fn speed() {
    let (mut k, mut m) = (Keep::default(), Mem::new());
    let mut g = Grain { v: List::of(&[]) };
    unsafe { sky_grain(&mut *m, 8, &mut g) };
    s::grain();
    let eye = relay_art::render::eye::View { tilt: -12., lens: 24., ..Default::default() }.fit([320, 180], [[-1.; 3], [1.; 3]].into_iter(), [0.; 3], 1.);
    let ce = parts::eye(&eye);
    for kind in ["cumulus", "torn"] {
        let a = SkyAsk::read(&serde_json::json!(kind)).unwrap();
        let ca = ask(&a, &mut k);
        for threads in [1, 8] {
            let on = rayon::ThreadPoolBuilder::new().num_threads(threads as usize).build().unwrap();
            let mut best = [f64::MAX; 6];
            for _ in 0..3 {
                let mut m = Mem::new();
                let mut c: CWeather = unsafe { std::mem::zeroed() };
                let mut t = std::time::Instant::now();
                let mut lap = |i: usize| { best[i] = best[i].min(t.elapsed().as_secs_f64()); t = std::time::Instant::now() };
                let w = on.install(|| Weather::new(&a));
                lap(0);
                unsafe { sky_weather(&mut *m, &ca, &g, threads, &mut c) };
                lap(1);
                let x = on.install(|| w.world(128));
                lap(2);
                let y = unsafe { sky_world(&mut *m, &c, 128, threads) };
                lap(3);
                let p = on.install(|| w.plate(&eye, [320, 180]));
                lap(4);
                let q = unsafe { sky_plate(&mut *m, &c, &ce, &[320, 180], threads) };
                lap(5);
                same!((parts::world(&x), &p.px[..]), (y, q.px), "{kind}");
            }
            println!("{kind}, {threads} threads, seconds: made ready {:.3} and {:.3}, all round {:.3} and {:.3}, as an eye has it {:.3} and {:.3}", best[0], best[1], best[2], best[3], best[4], best[5]);
        }
    }
}

// ------------------------------------------------------------------ the air of a wide view
#[repr(C)] #[derive(Clone, Copy)] struct Spray { at: V3, r: f32, much: f32 }
#[repr(C)] #[derive(Clone, Copy)] struct CFar { eye: Eye, n: [usize; 3], near: f32, far: f32, grows: f32, all: List<[f32; 4]>, mist: List<[f32; 4]> }
#[allow(improper_ctypes)]
extern "C" {
    fn far_new(m: M, s: *const Scene, w: *const CWeather, ask: *const Air, eye: *const Eye, size: *const [u32; 2], low: f32, span: *const V2, fine: f32, spray: *const Spray, sprays: usize, threads: u32, out: *mut CFar);
    fn far_along(of: P, o: V3_, d: V3_, far: f32, light: *mut V3) -> f32;
}
pub fn wide() {
    let (mut m, mut r) = (Mem::new(), Luck(41));
    let mut g = Grain { v: List::of(&[]) };
    unsafe { sky_grain(&mut *m, 8, &mut g) };
    let mut thick = 0;
    for i in 0..24 {
        let (mut k, mut m) = (Keep::default(), Mem::new());
        let mut a = asked(&mut r, i + 10);
        let mut air_ = s::air(s::AIRS[i % s::AIRS.len()]);
        if r.odd(2) { air_.level = Some(r.by(-1., 1.)) }
        if r.odd(3) { air_.color = Some(r.part3()) }
        if r.odd(3) { air_.rays = 0. }
        if r.odd(3) { (air_.uneven, air_.flat) = (r.part(), r.part()) }
        if r.odd(3) { (air_.far, air_.mist, air_.thick) = (r.by(5., 500.), r.by(0., 4.), r.by(1., 100.)) }
        a.air = Some(air_.clone());
        let ca = ask(&a, &mut k);
        let w = Weather::new(&a);
        let mut c: CWeather = unsafe { std::mem::zeroed() };
        unsafe { sky_weather(&mut *m, &ca, &g, 4, &mut c) };
        let set = scenes::set(&mut r, 8, false, &[]);
        let things = set.things(0, 1);
        let b = scenes::both(&[&things], 0., Vec::new(), relay_art::render::light::World::even([1.; 3]).into(), None, 2);
        let eye = scenes::some_eye(&mut r);
        let ce = parts::eye(&eye);
        let spray: Vec<(V3, f32, f32)> = (0..r.of(4)).map(|_| (r.v3(2.), [r.by(0.2, 3.), r.by(5., 80.)][r.of(2)], r.one())).collect();
        let cs: Vec<Spray> = spray.iter().map(|s| Spray { at: s.0, r: s.1, much: s.2 }).collect();
        let (size, low, span, fine) = ({ let most = [900, 4000][r.of(2)]; [1 + r.of(most) as u32, 1 + r.of(most) as u32] }, r.by(-1., 0.), [r.by(0., 3.), r.by(1., 4000.)], [0.4, 0.7, r.by(0.1, 0.8)][r.of(3)]);
        let f = relay_art::render::far::Far::new(&b.rust, &w, &air_, &eye, size, low, span, fine, &spray);
        let mut o: CFar = unsafe { std::mem::zeroed() };
        unsafe { far_new(&mut *m, &b.c, &c, &air(&air_), &ce, &size, low, &span, fine, cs.as_ptr(), cs.len(), 1 + i as u32 % 8, &mut o) };
        same!((f.n, f.near, f.far), (o.n, o.near, o.far), "a wide view {i}");
        let ca_ = air(&air_);
        let net = relay_art::render::far::Net::new(&w, &air_, &eye, size, low, span, fine, &spray);
        crate::lists::told_far(&format!("a wide view {i}"), &net, &raw mut *m, (&raw const c).cast(), (&raw const ca_).cast(), (&raw const ce).cast(), size, low, span, fine, cs.as_ptr().cast(), cs.len(), 1 + i as u32 % 8);
        same!(&f.all, o.all, "its air {i}: {air_:?}");
        same!(&f.mist, o.mist, "its mist {i}: {air_:?}");
        thick += f.mist.iter().filter(|m| m[3] < 0.5).count();
        for j in 0..2000 {
            let (x, d) = eye.ray(r.one(), r.one(), || [0.; 2]);
            let x = if r.odd(4) { relay_mesh::math::add(x, relay_mesh::math::mul(d, r.by(0., span[1]))) } else { x };
            let far = if r.odd(4) { f32::MAX } else if r.odd(6) { r.by(1., 90.) * f.far } else { r.by(0., 1.) * r.by(0., span[1] * 1.5) };
            let mut l = [0.; 3];
            let q = unsafe { far_along((&raw const o).cast(), V3_(x), V3_(d), far, &mut l) };
            same!(f.along(x, d, far), (q, l), "along {i} {j}: {x:?} {d:?} {far}");
        }
    }
    println!("wide views: {thick} places deep in mist; {}", crate::lists::told());
    assert!(thick > 1000);
}

#[repr(C)] struct Out { m: M, to: List<u8>, pretty: bool, first: bool, keyed: bool, deep: u32 }
extern "C" {
    fn aloft_picture(m: M, w: *const CWeather, wide: usize, threads: u32, out: *mut List<u8>);
    fn aloft_told(w: *const CWeather, low: f32, sunlit: *const V2, o: *mut Out);
}
/// Skies as they are told to an engine (`aloft.rs`): every byte of the picture, and all that is said of the sun and the fog.
pub fn aloft() {
    let (mut k, mut m) = (Keep::default(), Mem::new());
    let mut g = Grain { v: List::of(&[]) };
    unsafe { sky_grain(&mut *m, 2, &mut g) };
    let (mut r, mut told, mut misty) = (Luck(77), 0, 0);
    for i in 0..150 {
        let mut m = Mem::new();
        let a = asked(&mut r, i);
        let w = Weather::new(&a);
        let ca = ask(&a, &mut k);
        let mut c: CWeather = unsafe { std::mem::zeroed() };
        unsafe { sky_weather(&mut *m, &ca, &g, 4, &mut c) };
        for _ in 0..4 {
            let (low, lit) = ([0., r.by(-20., 50.)][r.of(2)], [r.one(), r.one()]);
            let mut o: Out = unsafe { std::mem::zeroed() };
            (o.m, o.first) = (&mut *m, true);
            unsafe { aloft_told(&c, low, &lit, &mut o) };
            let t = serde_json::to_string(&w.told(low, lit)).unwrap();
            misty += t.contains("mist") as usize;
            assert_eq!(t, std::str::from_utf8(o.to.get()).unwrap(), "sky {i}, {low} {lit:?}: {a:?}");
            told += 1;
        }
        if i % 5 == 0 {
            let wide = 2 * (2 + r.of(40));
            let mut b: List<u8> = unsafe { std::mem::zeroed() };
            unsafe { aloft_picture(&mut *m, &c, wide, [1, 8][i / 5 % 2], &mut b) };
            same!(w.picture(wide), b, "sky {i}, its picture {wide} wide");
        }
    }
    println!("{told} skies told an engine alike, {misty} of them with mist");
}
