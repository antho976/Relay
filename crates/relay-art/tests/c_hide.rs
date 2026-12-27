//! Marks on a skin in C (`c/hide`) beside `src/hide`: every kind at every place on made bodies, stains and drawings, bit for bit; and the
//! numbers a picture asks of them. HIDE=.. only bodies with that in their name.

#[path = "c_mesh/both.rs"]
mod mesh;
#[path = "c_rig/both.rs"]
mod rig;
#[path = "c_hide/both.rs"]
mod both;

use std::sync::atomic::{AtomicU64, Ordering::Relaxed};
use both::*;
use mesh::c::{List, Mem};
use rayon::prelude::*;
use relay_art::engine::Engine;
use relay_art::hide::{self, ink, marks::Marks, stain, HideRecipe};
use relay_art::recipe::Span;
use relay_art::rig::human::build::HumanRecipe;
use relay_art::rig::Figure;
use relay_mesh::math::{add, mul, V3};
use rig::{none, text, CFigure, Keep, PlaceAsk, Text};
use std::ffi::c_void;
use std::ptr::null;
use std::sync::{Arc, OnceLock};

/// Microseconds the Rust and the C took.
static SPENT: (AtomicU64, AtomicU64) = (AtomicU64::new(0), AtomicU64::new(0));
extern "C" {
    fn recipe_read(m: M, way: *const Way, from: RText, out: *mut c_void) -> bool;
    fn recipe_debug(m: M, way: *const Way, of: *const c_void) -> RText;
    fn recipe_way_RHideRecipe() -> *const Way;
    fn recipe_way_RStainRecipe() -> *const Way;
    fn recipe_way_RInkRecipe() -> *const Way;
    fn recipe_way_RSpan() -> *const Way;
    fn recipe_way_RLayers() -> *const Way;
    fn hide_made(m: M, a: *const COver, all: *const List<u8>, key: *const [u8; 32], out: *mut CMarks, span: *mut c_void, why: *mut Text) -> bool;
    fn hide_stained(m: M, a: *const COver, h: *const c_void, key: *const [u8; 32], out: *mut CMarks, span: *mut c_void, why: *mut Text) -> bool;
    fn hide_inked(m: M, a: *const COver, h: *const c_void, key: *const [u8; 32], out: *mut CMarks, span: *mut c_void, why: *mut Text) -> bool;
    fn hide_run(h: *const CMarks, p: List<V3>, n: List<V3>, px: f32, out: *mut [f32; 10]);
    fn hide_guessed(m: M, f: *const CFigure, own: *const CFace, from: mesh::c::V3f, out: *mut CFace) -> bool;
    fn hide_skins(m: M, hides: *const List<u8>, inks: *const List<u8>, human: bool, f: *const CFigure) -> List<Text>;
    fn hide_stain_coats(m: M, h: *const c_void, of: *const c_void, out: *mut List<u8>);
    fn hide_ink_coats(m: M, h: *const c_void, of: *const c_void, out: *mut List<u8>);
}
fn read_in(m: M, way: *const Way, t: &str) -> Thing {
    let size = unsafe { (*way).size };
    let mut v = Thing(vec![0u64; size.div_ceil(8)]);
    assert!(unsafe { recipe_read(m, way, rtext(Box::leak(t.to_string().into_boxed_str())), v.0.as_mut_ptr().cast()) }, "the C cannot read {t}");
    v
}
/// A list of them, one after another.
fn many<T: std::fmt::Debug>(m: M, way: *const Way, all: &[T]) -> (Vec<u64>, List<u8>) {
    let mut v: Vec<u64> = all.iter().flat_map(|h| read_in(m, way, &format!("{h:?}")).0).collect();
    let l = List { p: v.as_mut_ptr().cast(), n: all.len(), cap: all.len() };
    (v, if all.is_empty() { none() } else { l })
}
fn told(m: M, way: *const Way, of: *const c_void) -> String { let t = unsafe { recipe_debug(m, way, of) }; unsafe { std::str::from_utf8(std::slice::from_raw_parts(t.p, t.n)) }.unwrap().into() }

/// A figure given to both.
struct Body { name: String, f: Arc<Figure>, human: Option<HumanRecipe> }
fn bodies() -> &'static Vec<Body> {
    static ALL: OnceLock<Vec<Body>> = OnceLock::new();
    ALL.get_or_init(|| {
        let only = std::env::var("HIDE").unwrap_or_default();
        let said = [
            ("woman", "f = Figure('SK_W')\nf.human(kind='human', masc=0, age=71, tris=6000)\nf.done()"), ("man", "f = Figure('SK_M')\nf.human(kind='human', age=34, height=1.93, tris=5000)\nf.done()"),
            ("child", "f = Figure('SK_C')\nf.human(kind='human', age=9, tris=5000)\nf.done()"), ("ogre", "f = Figure('SK_O')\nf.human(kind='ogre', tris=6000)\nf.done()"),
            ("wolf", "f = Figure('SK_B')\nf.beast('wolf', tris=7000)\nf.done()"),
            ("post", "f = Figure('SK_P')\nf.bone('root', at=[0,0,0])\nf.bone('arm', 'root', at=[0,0,.6])\nf.add(solid.box((.4, .4, 1.2), at=(0, 0, .6)), 'Hide', bone='root')\nf.done()"),
        ];
        let e = Engine::default();
        let mut out: Vec<Body> = said.iter().filter(|s| s.0.contains(&only)).map(|(name, text)| {
            let mut r = (*e.recipe("t.star", text).unwrap_or_else(|e| panic!("{name}: {e}"))).clone();
            r.figures[0].texture = None;
            let f = e.figures(None, &r, &[]).unwrap_or_else(|e| panic!("{name}: {e}"))[0].figure.clone();
            Body { name: (*name).into(), f, human: r.figures[0].human.as_deref().cloned() }
        }).collect();
        // The same bodies as if nobody knew who made them, one of them twice as large.
        for (from, k) in [("man", 1f32), ("ogre", 2.)] {
            let Some(b) = out.iter().find(|b| b.name == from) else { continue };
            let mut f = (*b.f).clone();
            f.mesh.positions = f.mesh.positions.iter().map(|p| p.map(|x| x * k)).collect::<Vec<_>>().into();
            f.joints.iter_mut().for_each(|j| j.rest.t = j.rest.t.map(|x| x * k));
            let name = format!("stranger {from}");
            out.push(Body { name, f: Arc::new(f), human: None });
        }
        out.iter().for_each(|b| println!("{}: {} points, {} faces, person {}", b.name, b.f.mesh.vertices(), b.f.mesh.faces(), b.human.is_some()));
        out
    })
}
/// All that is asked of a body, and how much was the same.
struct Both<'a> { b: &'a Body, keep: Keep, mem: Box<Mem>, over: COver, asked: Box<Asked> }
type Said = Result<Marks, (Span, String)>;
impl<'a> Both<'a> {
    fn new(b: &'a Body, threads: u32) -> Both<'a> {
        let (mut keep, asked) = (Keep::default(), Box::new(Asked(bones(&b.f))));
        let f = keep.figure(&b.f);
        let (mesh, hangs) = (f.mesh, f.skin);
        let face = hide::face(&b.f, b.human.as_ref()).map_or(null(), |f| { let c = both::face(&mut keep, &f); keep.one(c) });
        let person = b.human.as_ref().map_or(null(), |h| { let p = person(&mut keep, h); keep.one(p) });
        let over = COver { f: keep.one(f), mesh: keep.one(mesh), hangs, person, face, is: none(), places: keep.one::<PlaceAsk>(places(&asked)), pen: keep.one(pen()), threads };
        Both { b, keep, mem: Mem::new(), over, asked }
    }
    fn some(&mut self, every: usize) -> impl Fn(usize) -> bool + Copy {
        let n = self.b.f.mesh.faces();
        self.over.is = if every == 0 { none() } else { self.keep.list((0..n).map(|i| u8::from(i / 7 % every != 0)).collect()) };
        move |i: usize| every == 0 || i / 7 % every != 0
    }
    fn same(&mut self, what: &str, a: Said, c: impl FnOnce(M, *const COver, *const [u8; 32], *mut CMarks, *mut c_void, *mut Text) -> bool) -> usize {
        let m = &mut *self.mem as M;
        let (mut out, mut span, mut why) = (unsafe { std::mem::zeroed::<CMarks>() }, [0u64; 16], null());
        let what = format!("{}, {what}", self.b.name);
        assert!(!self.asked.0.is_empty());
        let good = c(m, &self.over, &[9; 32], &mut out, span.as_mut_ptr().cast(), &mut why);
        match a {
            Ok(a) => { assert!(good, "{what}: {}", text(why)); marks(&what, &a, &out) + self.asks(&what, &a, &out) }
            Err((s, e)) => { assert!(!good, "{what}: {e}"); assert_eq!(e, text(why), "{what}"); assert_eq!(format!("{s:?}"), told(m, unsafe { recipe_way_RSpan() }, span.as_ptr().cast()), "{what}"); 1 }
        }
    }
    /// What a picture asks of them: places all over the skin, near together and far apart.
    fn asks(&self, what: &str, a: &Marks, c: &CMarks) -> usize {
        if a.bits.is_empty() && a.dots.is_empty() { return 0 }
        let mesh = &self.b.f.mesh;
        let (mut p, mut n, mut die) = (Vec::new(), Vec::new(), 77u32);
        let mut roll = || { die = die.wrapping_mul(1_664_525).wrapping_add(1_013_904_223); (die >> 8) as f32 / 16_777_216. };
        for i in 0..1500 {
            // Where marks are, and anywhere.
            let near = if i % 3 == 0 || a.bits.is_empty() { mesh.positions[(roll() * mesh.vertices() as f32) as usize] } else { a.bits[(roll() * a.bits.len() as f32) as usize].a };
            p.push(add(near, mul([roll() - 0.5, roll() - 0.5, roll() - 0.5], 0.004)));
            n.push(relay_mesh::math::unit([roll() - 0.5, roll() - 0.5, roll() - 0.5]));
        }
        for d in &a.dots[..a.dots.len().min(300)] { p.push(add(d.at, mul([roll() - 0.5, roll() - 0.5, roll() - 0.5], d.r))); n.push(d.up) }
        for px in [0.0004, 0.004] {
            let (mut x, mut y) = (vec![[0f32; 10]; p.len()], vec![[7f32; 10]; p.len()]);
            a.run(&p, &n, px, &mut x);
            unsafe { hide_run(c, List::of(&p), List::of(&n), px, y.as_mut_ptr()) };
            each(&format!("{what}: asked at {px}"), &x, &y, |x| x.map(mesh::b), |x| x.map(mesh::b));
        }
        p.len() * 20
    }
    fn hides(&mut self, what: &str, all: &[HideRecipe], every: usize) -> usize {
        let is = self.some(every);
        let (f, m) = (&self.b.f, &mut *self.mem as M);
        let t = std::time::Instant::now();
        let a = hide::made(f, &f.mesh, &f.skin, self.b.human.as_ref(), all, [9; 32], is).map_err(|e| (e.0, e.1));
        SPENT.0.fetch_add(t.elapsed().as_micros() as u64, Relaxed);
        let (_held, l) = many(m, unsafe { recipe_way_RHideRecipe() }, all);
        self.same(what, a, |m, o, key, out, span, why| { let t = std::time::Instant::now(); let is = unsafe { hide_made(m, o, &l, key, out, span, why) }; SPENT.1.fetch_add(t.elapsed().as_micros() as u64, Relaxed); is })
    }
    fn stain(&mut self, h: &stain::StainRecipe, every: usize) -> usize {
        let is = self.some(every);
        let (f, m) = (&self.b.f, &mut *self.mem as M);
        let t = std::time::Instant::now();
        let a = stain::made(f, &f.mesh, &f.skin, self.b.human.as_ref(), h, [9; 32], is);
        SPENT.0.fetch_add(t.elapsed().as_micros() as u64, Relaxed);
        let c = read_in(m, unsafe { recipe_way_RStainRecipe() }, &format!("{h:?}"));
        self.same(&format!("{} at {:?}", h.kind, h.at), a, |m, o, key, out, span, why| { let t = std::time::Instant::now(); let is = unsafe { hide_stained(m, o, c.at(), key, out, span, why) }; SPENT.1.fetch_add(t.elapsed().as_micros() as u64, Relaxed); is })
    }
    fn ink(&mut self, h: &ink::InkRecipe, every: usize) -> usize {
        let is = self.some(every);
        let (f, m) = (&self.b.f, &mut *self.mem as M);
        let t = std::time::Instant::now();
        let a = ink::made(f, &f.mesh, &f.skin, self.b.human.as_ref(), h, [9; 32], is);
        SPENT.0.fetch_add(t.elapsed().as_micros() as u64, Relaxed);
        let c = read_in(m, unsafe { recipe_way_RInkRecipe() }, &format!("{h:?}"));
        self.same(&format!("{:?} at {}, round {}", h.what, h.at, h.round), a, |m, o, key, out, span, why| { let t = std::time::Instant::now(); let is = unsafe { hide_inked(m, o, c.at(), key, out, span, why) }; SPENT.1.fetch_add(t.elapsed().as_micros() as u64, Relaxed); is })
    }
}
/// Every body, a few at once, each with memory of its own for each `each`.
fn on_all(times: usize, each: impl Fn(&mut Both, usize) -> usize + Sync) -> usize {
    let all = bodies();
    all.iter().map(|b| {
        // A whole skin fills a gigabyte in both: few of those at once.
        let n: usize = (0..times).into_par_iter().with_min_len(if times < 10 { 4 } else { 1 }).map(|i| each(&mut Both::new(b, [1, 3][i % 2]), i)).sum();
        println!("{}: {n} the same; so far the Rust {} ms, the C {} ms", b.name, SPENT.0.load(Relaxed) / 1000, SPENT.1.load(Relaxed) / 1000);
        n
    }).sum()
}
fn one(kind: &str, at: &str, much: f64, both: bool, seed: u32) -> HideRecipe { HideRecipe::one(kind, at, much, both, seed, Span { file: "t.star".into(), line: seed, col: 3 }) }
const PLACES: [&str; 8] = ["spine_03:.6@180", "upperarm_l:.5@20", "head:.5@0", "thigh_r:.3@90", "root:.5@0", "arm:.2@30", "nobone:.5@1", "spine_02:.2@355"];

#[test]
fn a_whole_skin() {
    let whole = |age: Option<f64>, k: Option<f64>, seed: u32| HideRecipe { kind: None, at: vec![], much: 1., size: None, reach: None, long: None, turn: 0., both: false, seed, age, pores: k, wrinkles: k, veins: k.map(|k| k * 0.6), on: vec![], span: Default::default() };
    let n = on_all(7, |b, i| match i {
        0 => b.hides("nothing said", &[], 0),
        1 => b.hides("very old", &[whole(Some(88.), None, 5)], 0),
        2 => b.hides("half its faces", &[whole(Some(40.), Some(1.4), 9)], 2),
        3 => b.hides("smooth", &[whole(None, Some(0.), 2), one("moles", "all", 1., false, 4)], 0),
        4 => b.hides("two wholes", &[whole(Some(20.), None, 2), whole(None, Some(0.7), 3)], 5),
        5 => b.hides("no face at all", &[whole(Some(50.), None, 5)], 1),
        _ => b.hides("young", &[whole(Some(12.), None, 6)], 0),
    });
    assert!(n > 1_000_000 || std::env::var("HIDE").is_ok(), "{n}");
}

#[test]
fn each_kind_at_each_place() {
    let (kinds, words) = (hide::KINDS, hide::places::WORDS);
    let n = on_all(kinds.len() * 4, |b, i| {
        let kind = kinds[i % kinds.len()];
        let round = i / kinds.len();
        let at = if round < 2 { words[(i * 5 + round * 3) % words.len()] } else { PLACES[(i * 3 + round) % PLACES.len()] };
        let mut h = one(kind, at, [0.8, 0.3, 1.6, 0.05][round], round % 2 == 0, i as u32 * 7 + 1);
        if round == 1 { h.size = Some(0.012); h.long = Some(0.05); h.turn = 35.; h.at.push(words[(i * 7) % words.len()].into()) }
        if round == 3 { h.reach = Some(0.2); h.size = Some(0.03); h.turn = -70. }
        b.hides(&format!("{kind} at {:?}", h.at), &[h.clone()], if round == 2 { 6 } else { 0 })
    });
    assert!(n > 1_000_000 || std::env::var("HIDE").is_ok(), "{n}");
}

fn stains(i: usize) -> stain::StainRecipe {
    let kind = stain::KINDS[i % stain::KINDS.len()];
    let words = hide::places::WORDS;
    let round = i / stain::KINDS.len();
    let at = match round { 0 => "all", 1 => PLACES[i % PLACES.len()], 2 => words[i % words.len()], _ => PLACES[(i * 3) % PLACES.len()] };
    stain::StainRecipe { kind: kind.into(), at: vec![at.into()], much: [0.5, 1., 1.4, 0.3][round], reach: [None, Some(0.12), None, Some(0.3)][round], turn: [None, Some(40.), Some(-100.), None][round], dry: [0., 0.4, 1., 0.02][round], color: (round == 1).then_some([0.1, 0.3, 0.05]), size: [1., 1.5, 0.7, 2.][round], both: round % 2 == 1, seed: i as u32 + 3, on: vec![], span: Default::default() }
}
#[test]
fn stains_of_every_kind() { let n = on_all(stain::KINDS.len() * 4, |b, i| b.stain(&stains(i), if i % 5 == 4 { 3 } else { 0 })); assert!(n > 1_000_000 || std::env::var("HIDE").is_ok(), "{n}") }

fn inks(i: usize) -> ink::InkRecipe {
    use hide::motifs::{BANDS, FACES, FLAT};
    use ink::What::{Named, Path, Text};
    let (flat, band) = (FLAT.len(), BANDS.len());
    let names: Vec<&str> = FLAT.iter().chain(&BANDS).chain(&FACES).copied().collect();
    let what = match i { i if i < names.len() => Named(names[i].into()), i if i < names.len() + 8 => [Text { text: "NO GODS".into(), font: "serif".into() }, Text { text: "ᚱᚢᚾᛖ".into(), font: "runes".into() }, Text { text: "x".into(), font: "nofont".into() }, Path("M0 0 L10 0 L10 4 L0 9 Z M2 2 L4 2 L4 4 L2 4 Z".into()), Path("M0 0 L10 0".into()), Path("bad".into()), Named("nothing".into()), Text { text: "It is".into(), font: String::new() }][i - names.len()].clone(), i => Named(names[(i * 7) % (flat + band)].into()) };
    let at = ["chest", "upperarm_l:.5@20", "back", "thigh_r:.3@90", "spine_03:.6@180", "forearms", "cheeks", "head:.5@0", "neck", "arm:.2@30"][i % 10];
    let round = i % 3 == 1 || (i >= flat && i < flat + band);
    ink::InkRecipe { what, at: if round { ["upperarm_l:.5@20", "calf_r:.4@0", "neck", "forearms", "arm:.3@0", "spine_02:.5@0", "head:.7@0"][i % 7].into() } else { at.into() }, kind: ink::KINDS[i % 3].into(), size: (i % 4 == 0).then_some(0.09), turn: [0., 20., -90.][i / 2 % 3], round, color: (i % 5 == 0).then_some([0.4, 0.02, 0.9]), much: 1. - 0.1 * (i % 4) as f64, worn: 0.3 * (i % 4) as f64, glow: f64::from(i % 6 == 0), both: i % 2 == 0, seed: i as u32, on: vec![], span: Default::default() }
}
#[test]
fn drawings() { let n = on_all(60, |b, i| b.ink(&inks(i), if i % 7 == 6 { 4 } else { 0 })); assert!(n > 1_000_000 || std::env::var("HIDE").is_ok(), "{n}") }

#[test]
fn their_coats() {
    let mut mem = Mem::new();
    let m = &mut *mem as M;
    let marks = Arc::new(Marks::named([0xab; 32]));
    // Told apart by their key alone: what the C prints there is that.
    let print = format!("{marks:?}");
    let named = format!("Marks({})", "ab".repeat(32));
    let mut held = vec![0u64; 5];
    unsafe { held.as_mut_ptr().cast::<[u8; 32]>().write([0xab; 32]) };
    for i in 0..stain::KINDS.len() * 4 {
        let h = stains(i);
        let c = read_in(m, unsafe { recipe_way_RStainRecipe() }, &format!("{h:?}"));
        let mut out = none();
        unsafe { hide_stain_coats(m, c.at(), held.as_ptr().cast(), &mut out) };
        assert_eq!(format!("{:?}", stain::coats(&h, &marks)).replace(&print, &named), told(m, unsafe { recipe_way_RLayers() }, (&raw const out).cast()), "{h:?}");
    }
    for i in 0..60 {
        let h = inks(i);
        let c = read_in(m, unsafe { recipe_way_RInkRecipe() }, &format!("{h:?}"));
        let mut out = none();
        unsafe { hide_ink_coats(m, c.at(), held.as_ptr().cast(), &mut out) };
        assert_eq!(format!("{:?}", ink::coats(&h, &marks)).replace(&print, &named), told(m, unsafe { recipe_way_RLayers() }, (&raw const out).cast()), "{h:?}");
    }
}

#[test]
fn whose_face_and_which_skin() {
    for b in bodies() {
        let mut both = Both::new(b, 1);
        let m = &mut *both.mem as M;
        let h = HumanRecipe::of("human").unwrap();
        let own = relay_art::rig::human::face(&h).unwrap();
        let from = h.bones().unwrap().iter().find(|b| b.0 == "head").unwrap().2;
        let c = both::face(&mut both.keep, &own);
        let mut out = c;
        let is = unsafe { hide_guessed(m, both.over.f, &c, mesh::c::V3f(from), &mut out) };
        match hide::guessed(&b.f) {
            None => assert!(!is, "{}", b.name),
            Some(f) => {
                assert!(is, "{}", b.name);
                let w = both::face(&mut both.keep, &f);
                let all = |f: &CFace| { let mut v: Vec<f32> = [f.at, f.eye, f.mouth[0], f.mouth[1], f.nose, f.cheek, f.ear, f.chin, f.hinge].iter().chain(f.brow.get()).flatten().copied().collect(); v.extend([f.cm, f.ball, f.lid, f.tilt, f.nose_wide, f.ear_size, f.jaw, f.iris, f.open[0], f.lips[1]]); v.iter().map(|x| x.to_bits()).collect::<Vec<_>>() };
                assert_eq!(all(&w), all(&out), "{}", b.name);
            }
        }
        for i in 0..5 {
            let mut r = relay_art::recipe::FigureRecipe { human: (i == 1).then(|| Box::new(h.clone()).into()), ..Default::default() };
            if i > 1 { r.hides.push(one("warts", "all", 1., false, 1)) }
            if i == 3 { r.hides[0].on = vec!["Hide".into(), "Horn".into()] }
            if i == 4 { r.hides.clear(); r.inks.push(inks(2)) }
            let ((_a, hides), (_b, all)) = (many(m, unsafe { recipe_way_RHideRecipe() }, &r.hides), many(m, unsafe { recipe_way_RInkRecipe() }, &r.inks));
            let c = unsafe { hide_skins(m, &hides, &all, r.human.is_some(), both.over.f) };
            assert_eq!(hide::skins(&r, &b.f), c.get().iter().map(|t| text(*t)).collect::<Vec<_>>(), "{} {i}", b.name);
        }
    }
}
