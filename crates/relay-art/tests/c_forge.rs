//! What is forged in C (`c/forge`) beside `src/forge`: what the repository's recipes make, those quoted in its sources and docs, and
//! made-up ones of every kind with every word it can be given, bit for bit. A recipe says each; the C reads it from the Rust's own
//! `{:?}`. `c/against.sh forge`; how long each takes: `c/against.sh forge speed --ignored --nocapture`. ONLY=Sword for one kind.

#[path = "c_solid/both.rs"]
#[allow(dead_code)]
mod solids;
#[path = "c_solid/sculpted.rs"]
#[allow(dead_code)]
mod sculpted;
#[path = "c_model/both.rs"]
#[allow(dead_code)]
mod both;
#[path = "c_forge/metal.rs"]
mod metal;
#[path = "c_forge/said.rs"]
mod said;

use both::{Fonts, FLAT};
use rayon::prelude::*;
use relay_art as art;
use relay_mesh::math::V3;
use relay_art::forge::{Forged, Thing};
use relay_art::model::Op;
use relay_art::recipe::{BoneRecipe, HullBox, Shape, Solid, Spot};
use relay_mesh::math::Xf;
use said::{made_up, recipes, run};
use solids::mesh::c::{CMesh, List, Mem};
use solids::mesh::{give, same, take};
use std::collections::{BTreeMap, BTreeSet};
use std::sync::atomic::{AtomicUsize, Ordering::Relaxed};
use std::ffi::{c_char, c_void, CStr};

#[repr(C)] #[derive(Clone, Copy)] struct Text { p: *const u8, n: usize }
#[repr(C)] struct Way { name: *const c_char, is: u32, how: u32, size: usize, rest: [usize; 4] }
#[repr(C)] struct Writer { fonts: *const Fonts, flat: *const c_void }      // c: ForgeWriter
unsafe impl Sync for Writer {}
unsafe impl Send for Writer {}
#[repr(C)] struct Needs { threads: u32, of: *const c_void, written: unsafe extern "C" fn() }
#[repr(C)] #[derive(Clone, Copy)] struct CMat { part: u8, name: *const c_char }
extern "C" {
    fn recipe_read(m: *mut Mem, way: *const Way, from: Text, out: *mut c_void) -> bool;
    fn recipe_debug(m: *mut Mem, way: *const Way, of: *const c_void) -> Text;
    fn recipe_way_RForged() -> *const Way;
    fn forge_written();
    fn forge_mats(m: *mut Mem, t: *const c_void) -> List<CMat>;
    fn forge_make(m: *mut Mem, f: *const c_void, by: *const Needs, out: *mut CMesh) -> *const c_char;
    fn recipe_way_RTie() -> *const Way;
    fn recipe_way_RFasten() -> *const Way;
    fn forge_tied(m: *mut Mem, t: *const c_void, on: *const CMesh, by: *const Needs, out: *mut CMesh) -> *const c_char;
    fn forge_fastened(m: *mut Mem, t: *const c_void, a: *const CMesh, b: *const CMesh, by: *const Needs, out: *mut CMesh) -> *const c_char;
    fn forge_weapon(m: *mut Mem, a: *const c_void, light: bool, out: *mut CWeapon) -> *const c_char;
    fn recipe_way_RArm() -> *const Way;
    fn forge_hangs(t: *const c_void) -> *const c_char;
    fn forge_gun_told(m: *mut Mem, t: *const c_void, which: i32) -> Text;
}
fn words(p: *const c_char) -> String { if p.is_null() { String::new() } else { unsafe { CStr::from_ptr(p) }.to_string_lossy().into_owned() } }

static WRITER: std::sync::LazyLock<Writer> = std::sync::LazyLock::new(|| Writer { fonts: both::keep(Fonts::new(std::fs::read("assets/fonts/serif.ttf").unwrap(), std::fs::read("assets/fonts/sans.ttf").unwrap())), flat: (&raw const FLAT).cast() });
fn needs(threads: u32) -> Needs { Needs { threads, of: (&raw const *WRITER).cast(), written: forge_written } }

/// A value of the recipe's types, read by the C from the words the Rust prints it in.
struct Told { room: Vec<u128>, mem: Box<Mem> }
fn told(way: *const Way, words: &str) -> Told {
    unsafe {
        let mut t = Told { room: vec![0; 1 + (*way).size / 16], mem: Mem::new() };
        assert!(recipe_read(&mut *t.mem, way, Text { p: words.as_ptr(), n: words.len() }, t.room.as_mut_ptr().cast()), "the C cannot read {words}");
        let back = recipe_debug(&mut *t.mem, way, t.room.as_ptr().cast());
        assert_eq!(std::str::from_utf8(std::slice::from_raw_parts(back.p, back.n)).unwrap(), words);
        t
    }
}
impl Told { fn at(&self) -> *const c_void { self.room.as_ptr().cast() } }

static FELL: AtomicUsize = AtomicUsize::new(0);
const WAITS: &str = "not in C yet";
fn kind(t: &Thing) -> String { if let Thing::Arm(a) = t { return format!("Arm {} {}", a.weapon, a.kind) } format!("{t:?}").chars().take(400).collect::<String>().split(|c: char| !c.is_alphanumeric()).filter(|w| !w.is_empty()).take(if matches!(t, Thing::Fitting(_) | Thing::Gauge(_) | Thing::Carry(_) | Thing::Works(_) | Thing::Wood(_)) { 2 } else { 1 }).collect::<Vec<_>>().join(" ") }

/// Where two meshes' points first part, and how many do.
fn apart(x: &relay_mesh::Mesh, y: &relay_mesh::Mesh) -> Option<String> {
    if x.positions.len() != y.positions.len() { return Some(format!("{} points, and the C {}", x.positions.len(), y.positions.len())) }
    let all: Vec<usize> = (0..x.positions.len()).filter(|&i| solids::mesh::b3(x.positions[i]) != solids::mesh::b3(y.positions[i])).collect();
    all.first().map(|&i| format!("{} of {} points, the first {i}: {:?}, and the C {:?}", all.len(), x.positions.len(), x.positions[i], y.positions[i]))
}

#[repr(C)]
#[derive(Clone)]
struct CJoint { name: *const c_char, on: *const c_char, at: V3 }
#[repr(C)]
#[derive(Clone)]
struct CPoint { name: *const c_char, on: *const c_char, at: V3, rot: V3 }
#[repr(C)]
#[derive(Clone)]
struct CTurn { t: f64, part: *const c_char, by: V3 }
#[repr(C)]
#[derive(Clone)]
struct CMotion { name: *const c_char, seconds: f64, turns: List<CTurn>, slides: List<CTurn> }
#[repr(C)]
#[derive(Clone)]
struct CLies { mat: *const c_char, at: V3, way: V3 }
#[repr(C)]
struct CWeapon { joints: List<CJoint>, points: List<CPoint>, motions: List<CMotion>, bends: List<*const c_char>, on: List<*const c_char>, lies: List<CLies> }
/// What a weapon has besides its skins: its moving parts, where it is held, its clips.
fn weapon(a: &art::forge::arms::Arm) -> Result<(), String> {
    let c = told(unsafe { recipe_way_RArm() }, &format!("{a:?}"));
    for light in [false, true] {
        let mut mem = Mem::new();
        let mut w: CWeapon = unsafe { std::mem::zeroed() };
        let why = words(unsafe { forge_weapon(&mut *mem, c.at(), light, &mut w) });
        if !why.is_empty() { return Err(why) }
        let o = if light { a.light() } else { a.made() };
        let turn = |l: &[art::forge::arms::Turn]| l.iter().map(|t| format!("{:?} {} {:?}", t.0, t.1, t.2)).collect::<Vec<_>>();
        let ours = |l: &List<CTurn>| l.get().iter().map(|t| format!("{:?} {} {:?}", t.t, words(t.part), t.by)).collect::<Vec<_>>();
        let x = [format!("{:?}", o.joints.iter().map(|j| (j.name, j.on, j.at)).collect::<Vec<_>>()), format!("{:?}", o.points.iter().map(|j| (j.name, j.on, j.at, j.rot)).collect::<Vec<_>>()), format!("{:?}", o.motions.iter().map(|m| (m.name, m.seconds, turn(&m.turns), turn(&m.slides))).collect::<Vec<_>>()), format!("{:?}", o.bends), format!("{:?}", o.lies), format!("{:?}", o.parts.iter().map(|p| p.0).collect::<Vec<_>>())];
        let y = [format!("{:?}", w.joints.get().iter().map(|j| (words(j.name), words(j.on), j.at)).collect::<Vec<_>>()), format!("{:?}", w.points.get().iter().map(|j| (words(j.name), words(j.on), j.at, j.rot)).collect::<Vec<_>>()), format!("{:?}", w.motions.get().iter().map(|m| (words(m.name), m.seconds, ours(&m.turns), ours(&m.slides))).collect::<Vec<_>>()), format!("{:?}", w.bends.get().iter().map(|b| words(*b)).collect::<Vec<_>>()), format!("{:?}", w.lies.get().iter().map(|l| (words(l.mat), l.at, l.way)).collect::<Vec<_>>()), format!("{:?}", w.on.get().iter().map(|b| words(*b)).collect::<Vec<_>>())];
        for (x, y) in x.iter().zip(&y) { if x != y { return Err(format!("{x}\n    and the C\n    {y}")) } }
    }
    Ok(())
}

/// What a gun has besides its skins: bones, clips, boxes, coats.
fn gun(g: &art::forge::gun::Gun, c: *const c_void) -> Result<(), String> {
    use art::forge::{gun, gun_act, gun_paint, gun_bench::place};
    let span = art::recipe::Span::default();
    let (bench, from) = g.bench();
    let stuffs = g.stuffs();
    let has: Vec<_> = gun::MATS.iter().copied().filter(|m| stuffs.iter().any(|s| s.1 == *m)).collect();
    let mut all: Vec<String> = gun_act::clips(g, &bench, &gun_act::CLIPS.iter().map(|c| c.to_string()).collect::<Vec<_>>(), &span).iter().map(|c| format!("{c:?}")).collect();
    all.push(format!("{:?}", gun_paint::texture(g, &has, 0, span.clone())));
    // As star_gun.rs has them.
    let mut l = String::new();
    for j in &bench.joints { l += &format!("{:?}\n", BoneRecipe { name: j.name.into(), parent: (!j.parent.is_empty()).then(|| j.parent.into()), at: Spot::At(place(j.at, from)), rot: [0.; 3], socket: false, span: span.clone() }) }
    for p in &bench.points {
        let bone = bench.joints.iter().find(|j| j.name == p.bone).expect("a point on a joint");
        let [x, y, z] = place(p.at, bone.at);
        l += &format!("{:?}\n", BoneRecipe { name: p.name.into(), parent: Some(p.bone.into()), at: Spot::On(format!("{}+{x},{y},{z}", p.bone)), rot: p.rot, socket: true, span: span.clone() });
    }
    for (c, [l_, w, h], lean) in &bench.boxes { l += &format!("{:?}\n", HullBox { size: [w * 0.001, l_ * 0.001, h * 0.001], xf: Xf::at_rot(place(*c, from), [*lean, 0., 0.]) }) }
    for (j, m) in &stuffs { l += &format!("{j} {m}\n") }
    all.push(l);
    for (i, x) in all.iter().enumerate() {
        let mut mem = Mem::new();
        let y = unsafe { let t = forge_gun_told(&mut *mem, c, i as i32); std::str::from_utf8(std::slice::from_raw_parts(t.p, t.n)).unwrap() };
        if x != y { let at = x.bytes().zip(y.bytes()).take_while(|(a, b)| a == b).count(); let from = at.saturating_sub(150); return Err(format!("told {i}, at {at}:\n    {}\n    and the C\n    {}", x.chars().skip(from).take(400).collect::<String>(), y.chars().skip(from).take(400).collect::<String>())) }
    }
    Ok(())
}

/// Every part of a thing, and one there is not; how many points were held against each other.
fn hold(t: &Thing, threads: u32) -> Result<usize, String> {
    let mut n = 0;
    let way = unsafe { recipe_way_RForged() };
    let one = |part: u8| told(way, &format!("{:?}", Forged { what: t.clone(), part }));
    let mats = t.mats();
    let first = one(0);
    // `what` is an RForged's first.
    let mut mem = Mem::new();
    let has: Vec<(u8, String)> = unsafe { forge_mats(&mut *mem, first.at()) }.get().iter().map(|m| (m.part, words(m.name))).collect();
    let past = mats.iter().map(|m| m.0).max().unwrap_or(0).saturating_add(1);
    for part in mats.iter().map(|m| m.0).chain([past]) {
        let f = one(part);
        let mut out: CMesh = unsafe { std::mem::zeroed() };
        let mut mem = Mem::new();
        let why = words(unsafe { forge_make(&mut *mem, f.at(), &needs(threads), &mut out) });
        if why == WAITS { return Err(WAITS.into()) }
        // A few awkward ones fall in the Rust, in earcutr: there the C has only to end.
        let Ok(rust) = std::panic::catch_unwind(std::panic::AssertUnwindSafe(|| art::forge::make(&Forged { what: t.clone(), part }))) else { FELL.fetch_add(1, Relaxed); continue };
        match rust {
            Ok(x) => { if !why.is_empty() { return Err(format!("part {part}: the C says {why}")) } n += x.vertices(); apart(&x, &take(&out)).map_or(Ok(()), |e| Err(format!("part {part} {:?}: {e}", mats.iter().find(|m| m.0 == part).map(|m| m.1))))?; same(&format!("part {part} {:?}", mats.iter().find(|m| m.0 == part)), &x, &take(&out)) }
            Err(e) => if e != why { return Err(format!("part {part}: {e:?}, and the C {why:?}")) },
        }
    }
    if let Thing::Arm(a) = t { weapon(a)? }
    if let Thing::Gun(g) = t { gun(g, first.at())? }
    let mats: Vec<_> = mats.into_iter().map(|m| (m.0, m.1.to_string())).collect();
    if has != mats { return Err(format!("stuffs {mats:?}, and the C {has:?}")) }
    let hangs = words(unsafe { forge_hangs(first.at()) });
    if hangs != t.hangs().unwrap_or("") { return Err(format!("hangs as {:?}, and the C {hangs:?}", t.hangs())) }
    Ok(n)
}

/// What one of them says or makes beside the other.
fn beside(rust: impl FnOnce() -> Result<relay_mesh::Mesh, String>, c: impl FnOnce(&mut Mem, &mut CMesh) -> *const c_char) -> Result<usize, String> {
    let mut mem = Mem::new();
    let mut out: CMesh = unsafe { std::mem::zeroed() };
    let why = words(c(&mut mem, &mut out));
    let Ok(rust) = std::panic::catch_unwind(std::panic::AssertUnwindSafe(rust)) else { FELL.fetch_add(1, Relaxed); return Ok(0) };
    match rust {
        Ok(x) => { if !why.is_empty() { return Err(format!("the C says {why}")) } apart(&x, &take(&out)).map_or(Ok(()), Err)?; same("", &x, &take(&out)); Ok(x.vertices()) }
        Err(e) => if e == why { Ok(0) } else { Err(format!("{e:?}, and the C {why:?}")) },
    }
}
/// What is fastened to something: a wire, a strap, or what holds two together.
fn hold_on(o: &Op, threads: u32) -> Result<usize, String> {
    let made = |s: &Shape| art::model::mesh_of(s, &art::solid::Files::default());
    match o {
        Op::Tied(t) => { let on = made(&t.on)?; let (g, c) = (give(&on), told(unsafe { recipe_way_RTie() }, &format!("{t:?}"))); beside(|| art::forge::tie::make(t, &on), |m, out| unsafe { forge_tied(m, c.at(), &g.m, &needs(threads), out) }) }
        Op::Fasten(f) => { let (a, b) = (made(&f.a)?, made(&f.b)?); let (ga, gb, c) = (give(&a), give(&b), told(unsafe { recipe_way_RFasten() }, &format!("{f:?}"))); beside(|| art::forge::fasten::make(f, &a, &b), |m, out| unsafe { forge_fastened(m, c.at(), &ga.m, &gb.m, &needs(threads), out) }) }
        _ => unreachable!(),
    }
}
fn held_on(of: Vec<(String, String)>) {
    if std::env::var("SAY").is_err() { std::panic::set_hook(Box::new(|_| {})) }
    let only = std::env::var("ONLY").unwrap_or_default();
    let all: Vec<(String, String, Op)> = of.par_iter().flat_map_iter(|(name, source)| all_steps(source).into_iter().filter(|o| matches!(o, Op::Tied(_) | Op::Fasten(_))).map(|o| (format!("{o:?}"), name.clone(), o)).collect::<Vec<_>>()).collect();
    let mut seen = BTreeSet::new();
    let all: Vec<_> = all.into_iter().map(|(k, n, o)| (k, n, match &o { Op::Tied(t) => match &t.what { art::forge::tie::Line::Wire { ends, .. } => format!("wire {ends}"), _ => "strap".into() }, Op::Fasten(f) => f.kind.clone(), _ => String::new() }, o)).filter(|(k, _, what, _)| what.contains(&only) && seen.insert(k.clone())).collect();
    println!("{} things", all.len());
    tell(all.par_iter().enumerate().map(|(i, (_, n, what, o))| {
        let r = std::panic::catch_unwind(std::panic::AssertUnwindSafe(|| hold_on(o, [1, 8][i % 2])));
        (what.clone(), n.clone(), r.unwrap_or_else(|e| Err(e.downcast_ref::<String>().cloned().or_else(|| e.downcast_ref::<&str>().map(|s| s.to_string())).unwrap_or_default())))
    }).collect());
}
#[test]
fn the_recipes_joints() { held_on(recipes()) }
#[test]
fn made_up_joints() { held_on(said::joints(std::env::var("MANY").ok().and_then(|n| n.parse().ok()).unwrap_or(40))) }

/// Every step in a shape, the lowest first.
fn steps(s: &Shape, out: &mut Vec<Op>) {
    for b in solids::below(s) { steps(b, out) }
    if let Shape::Solid(x) = s { if let Solid::Model(o) = &**x { out.push((**o).clone()) } }
}
fn all_steps(source: &str) -> Vec<Op> {
    let mut ops = vec![];
    let r = run(source);
    if let (Err(e), true) = (&r, std::env::var("SAY").is_ok()) { println!("SAY {} {}", source.lines().last().unwrap_or("").chars().take(90).collect::<String>(), e.lines().take(3).collect::<Vec<_>>().join(" ").chars().take(200).collect::<String>()) }
    if let Ok(r) = r {
        for a in &r.assets { for p in &a.parts { steps(&p.shape, &mut ops) } }
        for f in &r.figures { for p in &f.parts { steps(&p.part.shape, &mut ops) } }
    }
    ops
}

/// The things of these recipes, each once, with where the first was.
fn things(of: Vec<(String, String)>) -> Vec<(String, Thing)> {
    let only = std::env::var("ONLY").unwrap_or_default();
    let all: Vec<(String, String, Thing)> = of.par_iter().flat_map_iter(|(name, source)| all_steps(source).into_iter().filter_map(|o| match o { Op::Forged(f) => Some((format!("{:?}", f.what), name.clone(), f.what)), _ => None }).collect::<Vec<_>>()).collect();
    let mut seen = BTreeSet::new();
    all.into_iter().filter(|(k, _, t)| kind(t).contains(&only) && seen.insert(k.clone())).map(|(_, n, t)| (n, t)).collect()
}

fn tell(done: Vec<(String, String, Result<usize, String>)>) {
    let (mut by, mut bad): (BTreeMap<String, (usize, usize)>, BTreeMap<String, Vec<String>>) = Default::default();
    let mut waits: BTreeMap<String, usize> = BTreeMap::new();
    for (kind, name, r) in done {
        match r {
            Ok(n) => { let k = by.entry(kind).or_default(); *k = (k.0 + 1, k.1 + n) }
            Err(e) if e == WAITS => *waits.entry(kind).or_default() += 1,
            Err(e) => bad.entry(kind).or_default().push(format!("{name}: {e}")),
        }
    }
    println!("the same (things, points): {by:?}\nnot in C yet: {waits:?}\nthe Rust fell: {}", FELL.load(Relaxed));
    for (k, l) in &bad { println!("== {k}: {} part", l.len()); l.iter().take(4).for_each(|e| println!("  {}", e.chars().take(1200).collect::<String>())); }
    assert!(bad.is_empty());
}
fn held(all: Vec<(String, Thing)>) {
    if std::env::var("SAY").is_err() { std::panic::set_hook(Box::new(|_| {})) }
    println!("{} things", all.len());
    tell(all.par_iter().enumerate().map(|(i, (n, t))| {
        let r = std::panic::catch_unwind(std::panic::AssertUnwindSafe(|| hold(t, [1, 8][i % 2])));
        (kind(t), n.clone(), r.unwrap_or_else(|e| Err(e.downcast_ref::<String>().cloned().or_else(|| e.downcast_ref::<&str>().map(|s| s.to_string())).unwrap_or_default())).map_err(|e| if e == WAITS { e } else { format!("{e}\n    {}", format!("{t:?}").chars().take(700).collect::<String>()) }))
    }).collect());
}

#[test]
fn the_recipes_things() { held(things(recipes())) }

/// `SAID='forge.sword("arming")'`: these calls, one on a line.
#[test]
fn these() { held(things(std::env::var("SAID").unwrap_or_default().lines().map(|l| (l.to_string(), format!("a = Asset(\"SM_M\")\na.add({l})\n"))).collect())) }

#[test]
fn made_up_things() { held(things(made_up(std::env::var("MANY").ok().and_then(|n| n.parse().ok()).unwrap_or(60)))) }

/// Every part of some things, best of several times: the Rust, the C, and how much of the Rust's time that is; one thread and eight.
#[test]
#[ignore]
fn speed() {
    let of = ["forge.sword(\"longsword\")", "forge.scabbard(\"arming\")", "forge.boards(size=(1.2, .9))", "forge.chest()", "forge.axe(\"bearded\", dress=\"ornate\")", "forge.shield(\"kite\", dress=\"ornate\")", "forge.bow(\"recurve\")", "forge.pouch()", "forge.carving(\"rosette\")", "forge.dial(r=.05, scale=(0, 10, 1), reads=3)", "forge.gun(\"rifle\", fit=\"scope\")", "forge.gun(\"revolver\", detail=\"high\")"];
    for call in of {
        let all = things(vec![(call.to_string(), format!("a = Asset(\"SM_M\")\na.add({call})\n"))]);
        let Some((_, t)) = all.first() else { println!("{call}: refused"); continue };
        let parts: Vec<_> = t.mats().iter().map(|m| Forged { what: t.clone(), part: m.0 }).collect();
        let ours: Vec<_> = parts.iter().map(|f| told(unsafe { recipe_way_RForged() }, &format!("{f:?}"))).collect();
        let mut line = format!("{call:44}");
        for threads in [1usize, 8] {
            let pool = rayon::ThreadPoolBuilder::new().num_threads(threads).build().unwrap();
            let (mut a, mut b) = (f64::MAX, f64::MAX);
            for _ in 0..9 {
                let from = std::time::Instant::now();
                pool.install(|| for f in &parts { std::hint::black_box(art::forge::make(f).unwrap()); });
                a = a.min(from.elapsed().as_secs_f64());
                let from = std::time::Instant::now();
                for f in &ours { let (mut mem, mut out): (_, CMesh) = (Mem::new(), unsafe { std::mem::zeroed() }); assert!(unsafe { forge_make(&mut *mem, f.at(), &needs(threads as u32), &mut out) }.is_null()) }
                b = b.min(from.elapsed().as_secs_f64());
            }
            line += &format!("  {threads}: {:7.2} {:7.2} ms {:3.0} %", a * 1e3, b * 1e3, b / a * 100.);
        }
        println!("{line}");
    }
}
