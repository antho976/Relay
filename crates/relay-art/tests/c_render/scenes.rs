//! Whole scenes: the same things to both, what is made of them, paths through them, and the pictures.
use crate::c::{self, *};
use crate::parts::{self, Keep, Luck};
use relay_art::fx::Glows as RGlows;
use relay_art::render::crowd::Twin as RTwin;
use relay_art::render::eye::Eye;
use relay_art::render::hair::{Hair as RHair, Meets, Shown, Strand};
use relay_art::render::light::{Light, Odds as ROdds, World};
use relay_art::render::material::{Holes, Material};
use relay_art::render::sample::Sampler;
use relay_art::render::scene::{Catch, Face, Scene, Thing};
use relay_art::render::shoot::{self, Film, Shot, Tone};
use relay_art::render::trace::{Inside, Place, Rules, Seen};
use relay_art::render::volume::{Air as RAir, Fire, Who};
use relay_mesh::math::{add, mul, sub, unit, Xf, V3};
use relay_mesh::{Data, Domain, Mesh};
use std::sync::Arc;

pub fn tables() -> &'static Tables {
    static T: std::sync::OnceLock<Box<Tables>> = std::sync::OnceLock::new();
    T.get_or_init(|| { let mut t: Box<Tables> = unsafe { Box::new(std::mem::zeroed()) }; unsafe { scene_tables(&mut *t) }; t })
}

// ------------------------------------------------------------------ from the Rust to the C
pub fn mesh(m: &Mesh, k: &mut Keep) -> *const CMesh {
    fn l<T>(v: &[T]) -> List<u32> { List { p: v.as_ptr().cast_mut().cast(), n: v.len(), cap: v.len() } }
    // The mesh's lists are shared, so what is kept here is the same memory.
    let m = unsafe { &*k.put(m.clone()) };
    let layers: Vec<CLayer> = m.layers.iter().map(|l_| {
        let name = std::ffi::CString::new(l_.name.as_str()).unwrap();
        let p = name.as_ptr();
        k.put(name);
        let (kind, list) = match &l_.data { Data::F32(v) => (0, l(v)), Data::V2(v) => (1, l(v)), Data::V3(v) => (2, l(v)), Data::Rgba8(v) => (3, l(v)), Data::U32(v) => (4, l(v)) };
        CLayer { name: p, by: l_.domain as u32, data: CData { kind, list } }
    }).collect();
    let layers = unsafe { &*k.put(layers) };
    k.put(CMesh { at: List::of(&m.positions), from: List::of(&m.face_offsets), corners: List::of(&m.corner_verts), layers: List::of(layers) })
}
fn kept<T: 'static>(k: &mut Keep, v: Vec<T>) -> List<T> { List::of(unsafe { &*k.put(v) }) }
pub fn thing(t: &Thing, k: &mut Keep) -> c::Thing {
    let mats: Vec<c::Material> = t.mats.iter().map(|m| parts::material(m, k)).collect();
    let many: Vec<c::Twin> = t.many.iter().map(|w| c::Twin { xf: w.xf, tint: w.tint }).collect();
    c::Thing { mesh: mesh(t.mesh, k), mats: kept(k, mats), xf: t.xf.0, seen: t.seen, subject: t.subject, many: kept(k, many) }
}
pub fn rules(r: &Rules) -> c::Rules { c::Rules { depth: r.depth, caustics: r.caustics, clamp: r.clamp, world: r.world, behind: r.behind } }

/// A scene of both.
pub struct Both { pub rust: Scene, pub c: c::Scene, pub mem: Box<Mem>, pub keep: Keep }
unsafe impl Sync for Both {}
unsafe impl Send for Both {}

pub fn both(moments: &[&[Thing]], least: f32, lights: Vec<Light>, world: Arc<World>, catch: Option<Catch>, threads: u32) -> Both {
    let (mut mem, mut keep) = (Mem::new(), Keep::default());
    let k = &mut keep;
    let things: Vec<List<c::Thing>> = moments.iter().map(|m| { let v: Vec<c::Thing> = m.iter().map(|t| thing(t, k)).collect(); kept(k, v) }).collect();
    let (things, list) = (kept(k, things), { let v = lights.iter().map(parts::light).collect(); kept(k, v) });
    k.put(lights.clone());
    let w = { let w = k.put(world.clone()); k.put(parts::world(unsafe { &*w })) };
    let c = unsafe { scene_new(&mut *mem, tables(), things, least, list, w, catch.map_or(c::Catch::default(), |c| c::Catch { is: true, z: c.z, color: c.color }), threads) };
    let rust = Scene::over(moments, least, lights, world, catch);
    Both { rust, c, mem, keep }
}

// ------------------------------------------------------------------ what is handed in, answered by the Rust
/// Those the renderer is given: only what each light is worth is looked at.
fn odds(o: *const c::Odds) -> ROdds { let mut r: ROdds = unsafe { std::mem::zeroed() }; r.of = unsafe { *o.cast::<[f32; 32]>() }; r }
extern "C" fn air_lets(of: P, o: V3_, d: V3_, far: f32) -> f32 { unsafe { (*of.cast::<RAir>()).lets(o.0, d.0, far) } }
extern "C" fn air_along(of: P, o: V3_, d: V3_, far: f32, who: u32, od: *const c::Odds, pdf: f32, u: f32) -> AirWay {
    let own;
    let who = match who { 0 => Who::Eye, 1 => Who::Path(Fire::None), 2 => Who::Path(Fire::All), 3 => { own = odds(od); Who::Path(Fire::Share(&own, pdf)) } _ => Who::Self_ };
    let w = unsafe { &*of.cast::<RAir>() }.along(o.0, d.0, far, who, u);
    AirWay { lets: w.lets, light: w.light, fire: w.fire }
}
fn stuff(n: u8) -> relay_art::fx::char::Stuff { use relay_art::fx::char::Stuff::*; [Other, Wood, Cloth, Metal][n as usize] }
extern "C" fn of_tile(_: P, n: u8) -> u8 { relay_art::fx::char::of_tile(n) as u8 }
#[allow(clippy::too_many_arguments)]
extern "C" fn char_on(of: P, i: usize, at: V3_, n: V3_, s: u8, color: V3_, rough: f32, metal: f32, whole: bool, out: *mut Charred) -> bool {
    match unsafe { &(&(*of.cast::<RGlows>()).chars)[i] }.on(at.0, n.0, stuff(s), color.0, rough, metal, whole) {
        Some(m) => { unsafe { *out = Charred { color: m.color, rough: m.rough, metal: m.metal, glow: m.glow, n: m.n, dull: m.dull } }; true }
        None => false,
    }
}
extern "C" fn glows_along(of: P, o: V3_, d: V3_, far: f32, when: f32, pin: *const [V3; 2], dim: Dim, with: P, lets: *mut f32) -> V3_ {
    let f = dim.map(|f| move |t: f32| f(with, t));
    let (l, k) = unsafe { &*of.cast::<RGlows>() }.along(o.0, d.0, far, when, unsafe { pin.as_ref() }.map(|p| (p[0], p[1])), f.as_ref().map(|f| f as &dyn Fn(f32) -> f32));
    unsafe { *lets = k };
    V3_(l)
}
extern "C" fn glows_share(of: P, o: V3_, d: V3_, far: f32, od: *const c::Odds, pdf: f32, dim: Dim, with: P) -> V3_ {
    let f = dim.map(|f| move |t: f32| f(with, t));
    V3_(unsafe { &*of.cast::<RGlows>() }.share(o.0, d.0, far, &odds(od), pdf, f.as_ref().map(|f| f as &dyn Fn(f32) -> f32)))
}
fn meets(m: &c::HairMet) -> Meets { Meets { t: m.t, strand: m.strand, along: m.along, h: m.h, way: m.way, wide: m.wide } }
fn met_c(m: &Meets) -> c::HairMet { c::HairMet { t: m.t, strand: m.strand, along: m.along, h: m.h, way: m.way, wide: m.wide } }
extern "C" fn hair_first(of: P, o: V3_, d: V3_, near: f32, far: f32, out: *mut c::HairMet) -> bool { match unsafe { &*of.cast::<RHair>() }.first(o.0, d.0, near, far) { Some(m) => { unsafe { *out = met_c(&m) }; true } None => false } }
extern "C" fn hair_met(of: P, m: *const c::HairMet, on: *const c::HairShown, at: V3_, d: V3_, out: *mut c::HairStrand) {
    unsafe {
        let (h, m) = (&*of.cast::<RHair>(), meets(&*m));
        let s = match on.as_ref() { Some(s) => h.shown(&Shown { kind: s.kind, color: s.color, glow: s.glow }, &m, at.0, d.0), None => h.met(&m, at.0, d.0) };
        const { assert!(std::mem::size_of::<Strand>() <= 224) };
        ((*out).color, (*out).glow, (*out).facing) = (s.color, s.glow, s.facing());
        (&raw mut (*out).own).cast::<Strand>().write(s);
    }
}
fn own<'a>(s: *const c::HairStrand) -> &'a Strand<'a> { unsafe { &*(&raw const (*s).own).cast() } }
extern "C" fn hair_many(of: P, o: V3_, d: V3_, far: f32, luck: f32, own: f32) -> f32 { unsafe { &*of.cast::<RHair>() }.many(o.0, d.0, far, luck, own) }
extern "C" fn hair_shade(of: P, o: V3_, d: V3_, far: f32) -> V3_ { V3_(unsafe { &*of.cast::<RHair>() }.shade(o.0, d.0, far)) }
extern "C" fn hair_answer(of: P, s: *const c::HairStrand, way: V3_, n: f32, u: f32) -> V3_ { V3_(own(s).answer(way.0, n, unsafe { &*of.cast::<RHair>() }.exact, u)) }
extern "C" fn hair_bounce(_: P, s: *const c::HairStrand, pick: f32, u: V3_, way: *mut V3, keep: *mut V3) { unsafe { (*way, *keep) = own(s).bounce(pick, u.0) } }
extern "C" fn hair_leaves(_: P, s: *const c::HairStrand) -> V3_ { V3_(own(s).leaves()) }
extern "C" fn far_along(of: P, o: V3_, d: V3_, far: f32, light: *mut V3) -> f32 { let (k, l) = unsafe { &*of.cast::<relay_art::render::far::Far>() }.along(o.0, d.0, far); unsafe { *light = l }; k }
extern "C" fn plate_see(of: P, d: V3_, out: *mut V3) -> bool { match unsafe { &*of.cast::<relay_art::render::sky::Plate>() }.see(d.0) { Some(c) => { unsafe { *out = c }; true } None => false } }

impl Both {
    /// Gives the C all that the Rust's scene has been given since it was made.
    pub fn hand_in(&mut self) {
        let (r, k, c) = (&self.rust, &mut self.keep, &mut self.c);
        fn p<T>(t: &T) -> P { (t as *const T).cast() }
        c.pixel = r.pixel;
        c.air = r.air.as_ref().map_or(std::ptr::null(), |a| k.put(c::Air { of: p(&**a), ready: a.ready(), lets: air_lets, along: air_along }));
        c.glows = r.glows.as_ref().map_or(std::ptr::null(), |g| k.put(c::Glows { of: p(&**g), moves: g.moves(), chars: g.chars.len(), of_tile, on: char_on, along: glows_along, share: glows_share }));
        c.hair = r.hair.as_ref().map_or(std::ptr::null(), |h| k.put(c::Hair { of: p(&**h), exact: h.exact, first: hair_first, met: hair_met, many: hair_many, shade: hair_shade, answer: hair_answer, bounce: hair_bounce, leaves: hair_leaves }));
        c.wide = r.wide.as_ref().map_or(std::ptr::null(), |w| k.put(c::WideAir { of: p(w), along: far_along }));
        c.plate = r.plate.as_ref().map_or(std::ptr::null(), |w| k.put(c::Plate { of: p(w), see: plate_see }));
        // Which of the picture's hair each strip is, which `comb` says.
        for (m, a) in unsafe { std::slice::from_raw_parts_mut(c.mats.p, c.mats.n) }.iter_mut().zip(&r.mats) { if let Some(s) = a.strips { m.strips.kind = s.kind.unwrap_or(u32::MAX) } }
    }

    /// All that was made of the things.
    pub fn compare(&mut self, what: &str) {
        let (r, c, k) = (&self.rust, &self.c, &mut self.keep);
        same!(r.tris, c.tris, "{what}: triangles");
        same!(r.faces, c.faces, "{what}: faces");
        let mats: Vec<c::Material> = r.mats.iter().map(|m| parts::material(m, k)).collect();
        same!(mats, c.mats, "{what}: materials");
        same!((&r.whose, r.asks), (c.whose, c.asks), "{what}: whose, and asks");
        let notes: Vec<String> = c.notes.get().iter().map(|n| unsafe { std::ffi::CStr::from_ptr(*n) }.to_str().unwrap().into()).collect();
        assert_eq!(r.notes, notes, "{what}");
        let l = &r.lights;
        let mut hold = Vec::new();
        same!(l.groups.iter().map(|g| parts::group(g, &mut hold)).collect::<Vec<_>>(), c.lights.groups, "{what}: what glows");
        same!((parts::nodes(&l.tree), l.tree.root, &l.first, &l.of), (c.lights.tree.all, c.lights.tree.root, c.lights.first, c.lights.of), "{what}: the lamps' tree");
        same!(l.list.iter().map(parts::light).collect::<Vec<_>>(), c.lights.list, "{what}: lights");
        let wide = |a: &relay_mesh::bvh::Wide, b: &c::Wide, what: String| {
            same!(a.nodes.len(), b.nodes.n, "{what}");
            assert_eq!(format!("{:?}", a.nodes).replace("Four4", ""), format!("{:?}", b.nodes.get()).replace("Four4", ""), "{what}");
        };
        if r.tris.len() < 3000 { wide(&r.tree, &c.tree, format!("{what}: the tree")) }
        same!(r.tree.nodes.len(), c.tree.nodes.n, "{what}: the tree's size");
        match &r.goes {
            None => assert!(!c.goes.is, "{what}: nothing goes about"),
            Some(g) => same!((g.first, g.tree.steps(), &g.normals, &g.tree.ids, &g.tree.place), (c.goes.first, c.goes.tree.steps, c.goes.normals, c.goes.tree.ids, c.goes.tree.place), "{what}: what goes about"),
        }
        same!(r.crowd.kinds.iter().map(|k| (k.first, k.of)).collect::<Vec<_>>(), c.crowd.kinds.get().iter().map(|k| (k.first, k.of)).collect::<Vec<_>>(), "{what}: kinds of a crowd");
        same!(r.crowd.put.iter().map(|k| (k.out, k.back, k.kind, k.tint)).collect::<Vec<_>>(), c.crowd.put.get().iter().map(|k| (k.out, k.back, k.kind, k.tint)).collect::<Vec<_>>(), "{what}: a crowd");
        same!(r.crowd.parts, c.crowd.parts, "{what}: a crowd's boughs");
    }

    /// Paths by luck through it: those of the eye, those from places on it, and what is asked on the way.
    pub fn paths(&self, what: &str, eye: &Eye, rl: &Rules, n: usize, seed: u64) {
        let (mut l, r, c, ce, cr) = (Luck(seed), &self.rust, &self.c, parts::eye(eye), rules(rl));
        for i in 0..n {
            let mut s = Sampler::new(l.of(4000) as u32, l.of(4000) as u32, 5, l.of(1 << 14) as u32);
            if r.moves() || eye.goes.is_some() { s = s.timed() }
            let (x, y) = (l.one(), l.one());
            let (o, d) = eye.ray_at(x, y, s.when, || s.two());
            let mut q = parts::sampler(&s);
            let pin = (r.glows.is_some() && eye.lens > 0.).then(|| eye.ray_at(x, y, s.when, || [0.; 2]));
            let mut t = s;
            let a = match pin { Some(p) => r.path_by(o, d, p, rl, &mut t), None => r.path(o, d, rl, &mut t) };
            let p = pin.map(|p| [p.0, p.1]);
            let b = unsafe { trace_path(c, V3_(o), V3_(d), p.as_ref().map_or(std::ptr::null(), |p| p), &cr, &mut q) };
            same!((seen(&a), t.pair), (b, q.pair), "{what}: path {i} from {o:?} to {d:?}, {s:?}", s = (s.seed, s.index, s.when));
            let (mut t, mut q, mut w, mut f) = (s, parts::sampler(&s), [0.; 3], 0f32);
            let is = unsafe { trace_front(c, V3_(o), V3_(d), &mut q, &mut w, &mut f) };
            same!((r.front(o, d, &mut t), t.pair), (is.then_some((w, f)), q.pair), "{what}: front {i}");
            let is = unsafe { trace_nearest(c, V3_(o), V3_(d), &mut q, &mut f) };
            same!((r.front_of_all(o, d, &mut t), t.pair), (is.then_some(f), q.pair), "{what}: nearest {i}");
            let (mut places, mut found, mut t, mut q) = (Vec::new(), Mattes::default(), s, parts::sampler(&s));
            r.scout(o, d, rl, &mut t, &mut places);
            unsafe { trace_scout(c, V3_(o), V3_(d), &cr, &mut q, &mut found) };
            same!((places.iter().map(place).collect::<Vec<_>>(), t.pair), (found.p[..found.n].to_vec(), q.pair), "{what}: scouted {i}");
            let from = if let Some((_, f)) = r.front(o, d, &mut s.clone()) { add(o, mul(d, f * 0.98)) } else { add(o, mul(d, l.by(0., 3.))) };
            let way = l.way();
            let made = Place { at: from, n: way, lift: from, inside: Inside::default() };
            for p in places.iter().chain([&made]) {
                same!((r.falls(p, rl, &mut t), t.pair), (unsafe { trace_falls(c, &place(p), &cr, &mut q) }, q.pair), "{what}: falls {i}");
            }
            let (far, caustics) = (if l.odd(2) { f32::MAX } else { l.by(0., 4.) }, l.odd(4));
            let mut g = false;
            let b = unsafe { trace_open(c, V3_(from), V3_(way), far, caustics, s.when, &mut g) };
            same!(r.open(from, way, far, caustics, s.when), (b.0, g), "{what}: open {i}");
            let (od, mut ob) = (r.lights.odds(from, None), c::Odds::default());
            let (mut light, mut front) = ([0.; 3], false);
            unsafe { light_odds(&c.lights, V3_(from), std::ptr::null(), &mut ob) };
            let far = unsafe { trace_around(c, V3_(from), V3_(way), &ob, &cr, &mut q, &mut light, &mut front) };
            same!((r.around(from, way, &od, rl, &mut t), t.pair), ((far, light, front), q.pair), "{what}: around {i}");
        }
    }

    /// The whole picture and all that is done to it. Gives how long each took: the Rust's rays and cleaning, and the C's.
    pub fn picture(&mut self, what: &str, eye: &Eye, shot: &Shot, pool: Option<(V3, f32)>, threads: u32) -> [f64; 6] {
        let (cs, ce) = (c_shot(shot), parts::eye(eye));
        let mut took = [0.; 6];
        let on = rayon::ThreadPoolBuilder::new().num_threads(threads as usize).build().unwrap();
        let mut mem = Mem::new();
        let mm: M = &mut *mem;
        self.rust.pool = None; self.c.pool = std::ptr::null();
        if let Some((mid, reach)) = pool {
            let t = std::time::Instant::now();
            on.install(|| relay_art::render::pool::fill(&mut self.rust, eye, shot, mid, reach));
            took[0] = t.elapsed().as_secs_f64();
            let t = std::time::Instant::now();
            // In the scene's own memory: `paths` and `relief` read it when this picture's is closed.
            unsafe { pool_fill(&mut *self.mem as M, &mut self.c, &ce, &cs, V3_(mid), reach, threads) };
            took[3] = t.elapsed().as_secs_f64();
            let (a, b) = (self.rust.pool.as_ref().unwrap(), unsafe { &*self.c.pool });
            same!((a.patches, a.mask, a.table.iter().map(|p| (p.key, p.light)).collect::<Vec<_>>()), (b.patches, b.mask, b.table.get().iter().map(|p| (p.key, p.light)).collect::<Vec<_>>()), "{what}: the pool");
        }
        let t = std::time::Instant::now();
        let mut f = on.install(|| shoot::develop(&self.rust, eye, shot, true));
        (took[1], took[2]) = (f.took[0], f.took[1]);
        let _ = t;
        let mut g = unsafe { shoot_develop(mm, &self.c, &ce, &cs, true, std::ptr::null(), threads) };
        (took[4], took[5]) = (g.took[0], g.took[1]);
        film(what, &f, &g, false);
        let long = shot.size[0].max(shot.size[1]) as f32;
        let mut o = [0u32; 2];
        unsafe { meter_small(&shot.size, &mut o) };
        same!(relay_art::render::meter::small(shot.size), o, "{what}: how small");
        let look = relay_art::render::meter::look(&f, shot.exposure, 0.7);
        same!([look.stops, look.hold], unsafe { meter_look(mm, &g, shot.exposure, 0.7) }, "{what}: metered");
        on.install(|| f.bloom(0.12, shot.exposure, long));
        unsafe { shoot_bloom(&mut g, 0.12, shot.exposure, long, threads) };
        same!(f.light, g.light, "{what}: with its halo");
        on.install(|| relay_art::render::local::even(&mut f, 0.4, shot.exposure, long));
        unsafe { meter_even(&mut g, 0.4, shot.exposure, long, threads) };
        same!(f.light, g.light, "{what}: opened");
        for (i, tone) in [Tone::Neutral, Tone::Agx, Tone::Aces, Tone::Plain].into_iter().enumerate() {
            let on_ = (i % 2 == 1).then_some([0.2, 0.3, 0.4]);
            let a = f.print(tone, shot.exposure, on_, 0.6);
            let b = unsafe { print_of(mm, &g, i as u32, shot.exposure, on_.as_ref().map_or(std::ptr::null(), |o| o), 0.6, threads) };
            print(&format!("{what}: printed {tone:?}"), &a, &b);
            same!(a.rgba8(), unsafe { print_rgba8(mm, &b, threads) }, "{what}: its bytes");
            let to = [(shot.size[0] / 2).max(1) as usize, (shot.size[1] as usize * 2 / 3).max(1)];
            print(&format!("{what}: smaller"), &a.smaller(to), &unsafe { print_smaller(mm, &b, to[0], to[1], threads) });
            if i < 2 { for deep in [false, true] { same!(if i == 0 { a.png(deep) } else { a.png_soon(deep) }, unsafe { print_png(mm, &b, deep, i == 1, threads) }, "{what}: its file"); } }
        }
        print(&format!("{what}: glow"), &f.glow(), &unsafe { print_glow(mm, &g) });
        took
    }
    pub fn relief(&self, what: &str, eye: &Eye, size: [u32; 2], span: [f32; 2]) {
        let mut mem = Mem::new();
        let a = relay_art::render::relief::Relief::of(&self.rust, eye, size, 3, span);
        let b = unsafe { sprite_of(&mut *mem, &self.c, &parts::eye(eye), &size, 3, &span, 4) };
        print(&format!("{what}: ways"), &a.normal, &b.normal);
        print(&format!("{what}: depth"), &a.depth, &b.depth);
        for i in 0..4 { let mut o = [List::default(); 2]; unsafe { sprite_files(&mut *mem, &b, i & 1 > 0, i > 1, &mut o) }; same!(a.files(i & 1 > 0, i > 1), o, "{what}: relief's files"); }
    }
}
fn print(what: &str, a: &shoot::Print, b: &c::Print) { same!((a.size, &a.px), (b.size, b.px), "{what}") }
pub fn c_shot(s: &Shot) -> c::Shot { c::Shot { size: s.size, samples: s.samples, noise: s.noise, until: 0., seed: s.seed, rules: rules(&s.rules), exposure: s.exposure, clean: s.clean } }
/// All a film has but what a clock says.
/// `raw`: with what the cleaning goes by, which the C has let go of once it is done.
pub fn film(what: &str, f: &Film, g: &c::Film, raw: bool) {
    same!((f.size, f.mean, f.top, f.noise, f.worst, f.done, f.late), (g.size, g.mean, g.top, g.noise, (g.worst, g.worst_at), g.done, g.late), "{what}: the film");
    same!(f.light, g.light, "{what}: light");
    same!((&f.clear, &f.subject, &f.shade, &f.glow), (g.clear, g.subject, g.shade, g.glow), "{what}: what is there");
    if raw { same!((&f.spread, &f.doubt, &f.color, &f.normal, &f.dull, &f.hair, &f.unsure), (g.spread, g.doubt, g.color, g.normal, g.dull, g.hair, g.unsure), "{what}: what the cleaning goes by") }
}
fn place(p: &Place) -> Matte { Matte { at: p.at, n: p.n, lift: p.lift, mats: p.inside.mats, many: p.inside.n as u32 } }
impl Bits for Matte { fn bits(&self, to: &mut Vec<u64>) { (self.at, self.n, self.lift, self.mats[..self.many as usize].to_vec()).bits(to) } }
fn seen(a: &Seen) -> c::Seen { c::Seen { light: a.light, clear: a.clear, subject: a.subject, shade: a.shade, color: a.color, normal: a.normal, dull: a.dull, hair: a.hair, glow: a.glow, air: a.air, veil: a.veil, of: a.of } }
impl Bits for c::Seen { fn bits(&self, to: &mut Vec<u64>) { (self.light, self.clear, self.subject, self.shade, self.color, self.normal, self.dull, self.hair).bits(to); (self.glow, self.air, self.veil, self.of).bits(to) } }
impl Bits for Face { fn bits(&self, to: &mut Vec<u64>) { (self.normal, self.uv, self.color, self.mat, self.group, self.seen, self.subject, self.flat).bits(to) } }
impl Bits for c::Face { fn bits(&self, to: &mut Vec<u64>) { (self.normal, self.uv, self.color, self.mat, self.group, self.seen, self.subject, self.flat).bits(to) } }

// ------------------------------------------------------------------ made-up things
/// A round, a box or a card, its corners' ways, places in a picture and colours there or not.
pub fn shape(r: &mut Luck, mats: usize) -> Mesh {
    let (mut p, mut t): (Vec<V3>, Vec<[u32; 3]>) = (Vec::new(), Vec::new());
    let kind = r.of(4);
    let (w, h) = (3 + r.of(12), 2 + r.of(10));
    let size = r.by(0.2, 0.8);
    match kind {
        // A ball, closed; or with its top off.
        0 | 1 => {
            for y in 0..=h { for x in 0..w { let (a, b) = (x as f32 / w as f32 * std::f32::consts::TAU, y as f32 / h as f32 * std::f32::consts::PI); p.push([size * a.cos() * b.sin(), size * a.sin() * b.sin(), size * b.cos()]) } }
            for y in kind..h { for x in 0..w { let i = |x: usize, y: usize| (y * w + x % w) as u32; t.push([i(x, y), i(x, y + 1), i(x + 1, y)]); t.push([i(x + 1, y), i(x, y + 1), i(x + 1, y + 1)]) } }
        }
        2 => {
            for i in 0..8 { p.push([0, 1, 2].map(|k| if i >> k & 1 == 1 { size } else { -size } * [1., 0.6, 0.9][k])) }
            for q in [[0, 2, 3, 1], [4, 5, 7, 6], [0, 1, 5, 4], [2, 6, 7, 3], [0, 4, 6, 2], [1, 3, 7, 5]] { t.push([q[0], q[1], q[2]]); t.push([q[0], q[2], q[3]]) }
        }
        _ => {
            for y in 0..=h { for x in 0..=w { p.push([(x as f32 / w as f32 - 0.5) * 2. * size, 0.1 * (x as f32).sin() * size, (y as f32 / h as f32 - 0.5) * 2. * size]) } }
            for y in 0..h { for x in 0..w { let i = |x: usize, y: usize| (y * (w + 1) + x) as u32; t.push([i(x, y), i(x + 1, y), i(x, y + 1)]); t.push([i(x + 1, y), i(x + 1, y + 1), i(x, y + 1)]) } }
        }
    }
    let round = kind < 2;
    let mut m = Mesh::from_triangles(p, &t);
    let at: Vec<V3> = m.corner_verts.iter().map(|v| m.positions[*v as usize]).collect();
    if r.of(4) > 0 {
        let n = at.iter().enumerate().map(|(i, p)| {
            let q = if round { *p } else { m.face_normal_raw(i / 3) };
            let n = if !round && r.odd(3) { unit(add(unit(q), r.v3(0.3))) } else { unit(q) };
            if r.odd(60) { mul(n, -1.) } else { n }
        }).collect();
        m.set_layer("normal", Domain::Corner, Data::V3(Arc::new(n)));
    }
    if r.of(4) > 0 { m.set_layer("uv", Domain::Corner, Data::V2(Arc::new(at.iter().map(|p| [p[0] / size + p[1], p[2] / size]).collect()))) }
    if r.odd(2) { m.set_layer("color", Domain::Corner, Data::Rgba8(Arc::new(at.iter().map(|_| [r.next() as u8, r.next() as u8, r.next() as u8, if r.odd(2) { 255 } else { r.next() as u8 }]).collect()))) }
    if mats > 1 { let k = r.of(mats + 1); m.set_layer("mat", Domain::Face, Data::U32(Arc::new((0..t.len()).map(|i| if i % 5 == 0 { k } else { i * mats / t.len() } as u32).collect()))) }
    m
}
/// Materials of each kind there is, one of them by its number.
pub fn stuff_of(r: &mut Luck, kind: usize, grain: &[Arc<relay_art::tex::grain::Laid>]) -> Material {
    let base = Material { name: format!("stuff {kind}"), color: r.part3().map(|x| 0.1 + 0.8 * x), rough: r.by(0.2, 0.9), ..Default::default() };
    match kind % 14 {
        0 => base,
        1 => Material { metal: 1., rough: [0., 0.1, 0.5][r.of(3)], ..base },
        2 => Material { glass: 1., rough: 0., ior: 1.5, absorb: r.part3().map(|x| x * 3.), ..base },
        3 => Material { glass: 1., rough: 0.3, ior: 1.4, ..base }.ready(),
        4 => Material { glass: 1., rough: 0., thin: true, ..base },
        5 => Material { emit: r.part3().map(|x| 0.5 + x * 8.), ..base },
        6 => Material { soft: r.by(0.01, 0.2), ..base },
        7 => Material { over: 0.5, holes: Holes::Blend, alpha: r.by(0.2, 0.9), ..base },
        8 => Material { holes: Holes::Cut(0.5), color_map: Some(parts::some_laid(r)), ..base },
        9 => Material { coat: 1., coat_rough: r.part() * 0.3, ..base },
        10 => Material { sheen: r.part3(), over: 0.3, ..base },
        11 => Material { glass: 0.5, soft: 0.05, rough: 0.1, ..base },
        12 => Material { emit: r.part3().map(|x| x * 20.), emit_map: Some(parts::some_laid(r)), name: "a flame".into(), ..base },
        _ => parts::some_material(r, grain).ready(),
    }
}

pub struct Set { pub meshes: Vec<Mesh>, pub later: Vec<Mesh>, pub mats: Vec<Vec<Material>>, pub at: Vec<Xf>, pub many: Vec<Vec<RTwin>>, pub seen: Vec<bool>, pub moves: Vec<[f32; 4]> }
/// So many things of all materials, some of them many times, some on their way.
pub fn set(r: &mut Luck, n: usize, moving: bool, grain: &[Arc<relay_art::tex::grain::Laid>]) -> Set {
    let mut s = Set { meshes: Vec::new(), later: Vec::new(), mats: Vec::new(), at: Vec::new(), many: Vec::new(), seen: Vec::new(), moves: Vec::new() };
    for i in 0..n {
        let k = [0, 1, 1, 2, 3][r.of(5)];
        let m = shape(r, k);
        let mut bent = m.clone();
        if r.odd(2) { bent.positions = Arc::new(m.positions.iter().enumerate().map(|(i, p)| if i % 3 == 0 { *p } else { add(*p, r.v3(0.05)) }).collect()) }
        s.later.push(bent);
        s.meshes.push(m);
        s.mats.push((0..k).map(|_| { let k = r.of(14); stuff_of(r, k, grain) }).collect());
        let a = r.v3(1.4).map(|x| x as f64);
        let sc = r.by(0.4, 1.3) as f64;
        s.at.push(Xf::at_rot([a[0], a[1], a[2].abs()], r.v3(180.).map(|x| x as f64)).then_after(&Xf::scale(if r.odd(5) { [-sc, sc, sc * 1.3] } else { [sc; 3] })));
        s.many.push(if i % 4 == 3 { (0..1 + r.of(9)).map(|_| RTwin { xf: { let x = Xf::at_rot(r.v3(2.).map(|x| x as f64), r.v3(180.).map(|x| x as f64)).then_after(&Xf::scale([r.by(0.1, 0.5) as f64; 3])); RTwin::of(&x).xf }, tint: if r.odd(2) { [255; 4] } else { [r.next() as u8, r.next() as u8, r.next() as u8, 255] } }).collect() } else { Vec::new() });
        s.seen.push(!r.odd(6));
        s.moves.push(if moving && r.odd(2) { let v = r.v3(0.4); [v[0], v[1], v[2], r.by(-40., 40.)] } else { [0.; 4] });
    }
    s
}
impl Set {
    /// The things at one of `many` moments.
    pub fn things(&self, k: usize, many: usize) -> Vec<Thing<'_>> {
        let t = if many > 1 { k as f64 / (many - 1) as f64 - 0.5 } else { 0. };
        (0..self.meshes.len()).map(|i| {
            let m = self.moves[i].map(|x| x as f64 * t);
            let go = m.iter().any(|x| *x != 0.);
            Thing { mesh: if go && k > 0 { &self.later[i] } else { &self.meshes[i] }, mats: &self.mats[i], xf: if go { Xf::translate([m[0], m[1], m[2]]).then_after(&self.at[i]).then_after(&Xf::rotate(2, m[3])) } else { self.at[i] }, seen: self.seen[i], subject: i % 3 != 2, many: &self.many[i] }
        }).collect()
    }
}
pub fn some_eye(r: &mut Luck) -> Eye {
    let v = relay_art::render::eye::View { turn: r.by(0., 360.), tilt: r.by(-5., 50.), lens: r.by(20., 120.), flat: r.odd(5), fstop: r.odd(3).then_some(1.4), ..Default::default() };
    v.fit([64, 48], (0..8).map(|i| [0, 1, 2].map(|k| if i >> k & 1 == 1 { 1.6 } else { -0.5 })), [0., 0., 0.5], 1.6)
}
pub fn some_rules(r: &mut Luck) -> Rules { Rules { depth: [1, 2, 4, 12, 24][r.of(5)], caustics: r.odd(4), clamp: [1e9, 6., 1.][r.of(3)], world: r.odd(2), behind: r.part3() } }

pub fn made_up(from: u64, to: u64) {
    for seed in from..to {
        let mut r = Luck(1000 + seed);
        let grain: Vec<_> = (0..2).map(|_| parts::some_grain(&mut r)).collect();
        let moving = seed % 3 == 1;
        let n = 1 + r.of(9);
        let s = set(&mut r, n, moving, &grain);
        let many = if moving { [3, 5, 9][r.of(3)] } else { 1 };
        let moments: Vec<Vec<Thing>> = (0..many).map(|k| s.things(k, many)).collect();
        let moments: Vec<&[Thing]> = moments.iter().map(|m| &m[..]).collect();
        let lights = (0..r.of(5)).map(|_| parts::some_light(&mut r).0).collect();
        let mut mem = Mem::new();
        let world = parts::some_world(&mut r, &mut *mem).0;
        let catch = r.odd(2).then(|| Catch { z: r.by(-0.8, 0.1), color: 0.3 });
        let what = format!("made up {seed}");
        let mut b = both(&moments, [0., 0.01][r.of(2)], lights, world.into(), catch, 1 + (seed % 8) as u32);
        b.compare(&what);
        let eye = some_eye(&mut r);
        if r.odd(2) { b.rust.pixel = eye.pixels(64) }
        b.hand_in();
        let rl = some_rules(&mut r);
        b.paths(&what, &eye, &rl, 400, seed);
        let mut c = List::default();
        let mut k = Keep::default();
        let list: Vec<c::Thing> = moments[many / 2].iter().map(|t| thing(t, &mut k)).collect();
        let room = r.of(30);
        c.n += unsafe { let o = scene_cast(&mut *mem, tables(), List::of(&list), room); c = o; 0 };
        same!(relay_art::render::scene::cast(moments[many / 2], room).iter().map(parts::light).collect::<Vec<_>>(), c, "{what}: what flames cast");
        let shot = Shot { size: [1 + r.of(70) as u32, 1 + r.of(50) as u32], samples: [3, 16, 40, 90][r.of(4)], noise: [0., 0.02, 0.2][r.of(3)], until: None, seed: seed as u32, rules: rl, exposure: r.by(0.5, 2.), clean: r.of(4) > 0 };
        b.picture(&what, &eye, &shot, (seed % 2 == 0).then_some(([0., 0., 0.5], 1.6)), if seed % 2 == 0 { 8 } else { 1 });
        if seed % 4 == 0 { b.relief(&what, &eye, [31, 22], [0.5, 4.]) }
    }
}
/// How many rows are worked on at once changes nothing: a tall picture by bands.
pub fn bands() {
    let mut r = Luck(77);
    let s = set(&mut r, 6, false, &[]);
    let things = s.things(0, 1);
    let mut b = both(&[&things], 0., vec![parts::some_light(&mut r).0], World::even([0.6, 0.7, 0.9]).into(), None, 2);
    b.hand_in();
    let eye = some_eye(&mut r);
    let shot = Shot { size: [40, 300], samples: 24, noise: 0.05, until: None, seed: 3, rules: Rules { depth: 5, caustics: false, clamp: 6., world: true, behind: [0.; 3] }, exposure: 1., clean: true };
    for rows in [300, 100, 16, 1] {
        let mut mem = Mem::new();
        let a = shoot::by_bands(&b.rust, &eye, &shot, true, rows);
        let g = unsafe { shoot_bands(&mut *mem, &b.c, &parts::eye(&eye), &c_shot(&shot), true, rows, std::ptr::null(), 4) };
        same!((&a.light, &a.clear, &a.shade, &a.subject, &a.glow, a.size, a.noise, a.mean), (g.light, g.clear, g.shade, g.subject, g.glow, g.size, g.noise, g.mean), "by bands of {rows}");
    }
    let mut mem = Mem::new();
    let (a, g) = (shoot::shoot(&b.rust, &eye, &shot), unsafe { shoot_film(&mut *mem, &b.c, &parts::eye(&eye), &c_shot(&shot), std::ptr::null(), 8) });
    film("not cleaned", &a, &g, true);
}
#[allow(unused)] pub fn far(a: V3, b: V3) -> f32 { relay_mesh::math::len(sub(a, b)) }

/// How long the rays, the light kept beforehand and the cleaning take, the best of a few, the Rust's and the C's by turns.
pub fn speed() {
    let mut r = Luck(4);
    let ball = |n: usize, f: &dyn Fn(f32, f32) -> f32| -> Mesh {
        let at = (0..=n).flat_map(|y| (0..2 * n).map(move |x| (x, y))).map(|(x, y)| { let (a, b) = (x as f32 / n as f32 * std::f32::consts::PI, y as f32 / n as f32 * std::f32::consts::PI); let r = f(a, b); [r * a.cos() * b.sin(), r * a.sin() * b.sin(), r * b.cos()] }).collect();
        let i = |x: usize, y: usize| (y * 2 * n + x % (2 * n)) as u32;
        let t: Vec<[u32; 3]> = (0..n).flat_map(|y| (0..2 * n).map(move |x| (x, y))).flat_map(|(x, y)| [[i(x, y), i(x, y + 1), i(x + 1, y)], [i(x + 1, y), i(x, y + 1), i(x + 1, y + 1)]]).collect();
        Mesh::from_triangles(at, &t)
    };
    let meshes: Vec<Mesh> = (0..7).map(|i| ball(140, &|a, b| 0.42 + 0.03 * ((5 + i) as f32 * a).sin() * (7. * b).sin() + 0.004 * (61. * a).sin() * (53. * b).sin())).collect();
    let floor = Mesh::from_triangles(vec![[-6., -6., -0.45], [6., -6., -0.45], [6., 6., -0.45], [-6., 6., -0.45]], &[[0, 1, 2], [0, 2, 3]]);
    let mats: Vec<Vec<Material>> = [0, 1, 2, 9, 10, 6, 13, 0].iter().map(|k| vec![stuff_of(&mut r, *k, &[])]).collect();
    let things: Vec<Thing> = meshes.iter().chain([&floor]).enumerate().map(|(i, m)| Thing { mesh: m, mats: &mats[i], xf: if i == 7 { Xf::translate([0.; 3]) } else { Xf::translate([(i % 3) as f64 - 1., (i / 3) as f64 - 1., 0.]) }, seen: true, subject: i < 7, many: &[] }).collect();
    let lights = vec![Light::area([2., -3., 3.], [0.; 3], [1., 1.], false, [160.; 3]), Light::area([-3., -1., 2.], [0.; 3], [0.6, 1.4], false, [60., 70., 90.])];
    let mut b = both(&[&things], 0., lights, World::even([0.3, 0.35, 0.45]).into(), None, 8);
    b.hand_in();
    let eye = relay_art::render::eye::View { turn: 20., tilt: 25., ..Default::default() }.fit([384, 216], meshes[0].positions.iter().map(|p| mul(*p, 3.)), [0.; 3], 1.7);
    let shot = Shot { size: [384, 216], samples: 48, noise: 0., until: None, seed: 1, rules: Rules { depth: 8, caustics: false, clamp: 6., world: true, behind: [0.; 3] }, exposure: 1., clean: true };
    for threads in [1, 8] {
        let mut best = [f64::MAX; 6];
        for _ in 0..4 { let t = b.picture("speed", &eye, &shot, Some(([0.; 3], 1.7)), threads); (0..6).for_each(|k| best[k] = best[k].min(t[k])) }
        println!("{threads} threads, {} triangles, seconds: kept light {:.3} and {:.3}, rays {:.3} and {:.3}, cleaning {:.3} and {:.3}", b.rust.tris.len(), best[0], best[3], best[1], best[4], best[2], best[5]);
    }
}
