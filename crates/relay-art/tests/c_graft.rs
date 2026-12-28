//! What grows on a skin in C (`c/graft`) beside `src/rig/graft`: maws, eyes, horns and crusts of every kind put on made bodies, and all of
//! the figure they come to, bit for bit. GRAFT=.. only bodies with that in their name.

#[path = "c_mesh/both.rs"]
mod mesh;
#[path = "c_rig/both.rs"]
mod rig;
#[path = "c_hide/both.rs"]
mod both;

use both::*;
use mesh::b;
use mesh::c::{List, Mem};
use rayon::prelude::*;
use relay_art::engine::Engine;
use relay_art::hide;
use relay_art::recipe::FigureRecipe;
use relay_art::rig::graft::{self, Graft, What};
use relay_art::rig::human::build::HumanRecipe;
use relay_art::rig::Figure;
use rig::{hang_bits, none, text, vs, CFigure, Keep, PlaceAsk, Text};
use std::ffi::c_void;
use std::ptr::null;
use std::sync::{Arc, OnceLock};

#[repr(C)] struct GraftAsk { of: *const List<u8>, human: bool, base: bool, fine: bool, face: *const CFace, places: *const PlaceAsk, threads: u32 }
extern "C" {
    fn recipe_read(m: M, way: *const Way, from: RText, out: *mut c_void) -> bool;
    fn recipe_debug(m: M, way: *const Way, of: *const c_void) -> RText;
    fn recipe_way_RGrafts() -> *const Way;
    fn recipe_way_RSpan() -> *const Way;
    fn recipe_way_RTextMats() -> *const Way;
    fn graft_add(m: M, f: *mut CFigure, a: *const GraftAsk, span: *mut c_void, why: *mut Text) -> bool;
    fn graft_faces(of: *const List<u8>) -> bool;
    fn graft_mats(m: M, of: *const List<u8>) -> List<RText>;
    fn graft_painted(m: M, of: *const List<u8>, mats: *mut List<u8>) -> bool;
    fn graft_boned(m: M, of: *const List<u8>, f: *const CFigure, skins: List<Text>, mats: *mut List<u8>) -> bool;
}
fn read_in(m: M, way: *const Way, t: &str) -> Thing {
    let mut v = Thing(vec![0u64; unsafe { (*way).size }.div_ceil(8)]);
    assert!(unsafe { recipe_read(m, way, rtext(Box::leak(t.to_string().into_boxed_str())), v.0.as_mut_ptr().cast()) }, "the C cannot read {t}");
    v
}
fn string(t: RText) -> String { unsafe { std::str::from_utf8(std::slice::from_raw_parts(t.p, t.n)) }.unwrap().into() }
fn told(m: M, way: *const Way, of: *const c_void) -> String { string(unsafe { recipe_debug(m, way, of) }) }

struct Body { name: String, f: Figure, human: Option<HumanRecipe> }
fn bodies() -> &'static Vec<Body> {
    static ALL: OnceLock<Vec<Body>> = OnceLock::new();
    ALL.get_or_init(|| {
        let only = std::env::var("GRAFT").unwrap_or_default();
        let said = [
            ("man", "f.human(kind='human', age=34, height=1.93, tris=9000)\nf.face('jaw_open')\nf.face('smile')\nf.face('brow_up')"), ("woman", "f.human(kind='human', masc=0, age=71, tris=7000)"), ("ogre", "f.human(kind='ogre', tris=6000)"),
            ("wolf", "f.beast('wolf', tris=7000)\nf.face('ears_back')"), ("post", "f.bone('root', at=[0,0,0])\nf.bone('arm', 'root', at=[0,0,.6])\nf.add(solid.box((.6, .6, 1.4), at=(0, 0, .7)), 'Hide', bone='root')"),
        ];
        let e = Engine::default();
        let mut out: Vec<Body> = said.iter().filter(|s| s.0.contains(&only)).map(|(name, body)| {
            let mut r = (*e.recipe("t.star", &format!("f = Figure('SK_X')\n{body}\nf.done()")).unwrap_or_else(|e| panic!("{name}: {e}"))).clone();
            r.figures[0].texture = None;
            let mut f = (*e.figures(None, &r, &[]).unwrap_or_else(|e| panic!("{name}: {e}"))[0].figure).clone();
            f.look.materials.clear();
            Body { name: (*name).into(), f, human: r.figures[0].human.as_deref().cloned() }
        }).collect();
        // One that nobody knows, with no materials, no names for its parts and shapes in its skin.
        if let Some(b) = out.iter().find(|b| b.name == "man") {
            let mut f = b.f.clone();
            f.mats.clear();
            f.parts.clear();
            out.push(Body { name: "stranger".into(), f, human: None });
        }
        out.iter().for_each(|b| println!("{}: {} points, {} faces, {} morphs", b.name, b.f.mesh.vertices(), b.f.mesh.faces(), b.f.morphs.len()));
        out
    })
}

/// Grafts as a recipe says them, read on a man.
fn said(lines: &str) -> Vec<Graft> {
    let e = Engine::default();
    let r = e.recipe("t.star", &format!("f = Figure('SK_X')\nf.human(tris=9000)\n{lines}\nf.done()")).unwrap_or_else(|e| panic!("{lines}: {e}"));
    r.figures[0].grafts.clone()
}
const SAID: [&str; 44] = [
    "f.maw('spine_03:.35@0', teeth=26)", "f.maw('spine_03:.35@0', wide=.16, high=.09, deep=.05, teeth=12, tongue=.2)", "f.maw('spine_02:.5@0', high=.03, teeth=40, rows=3, missing=.3, uneven=1)",
    "f.maw('spine_04:.5@180', teeth=0, turn=35)", "f.maw('thigh_l:.3@0', teeth=9, long=.03, bend=70)", "f.maw('spine_03:.35@0', wide=.3, high=.3, deep=2)", "f.maw('spine_03:.35@0', wide=1.4)", "f.maw('index_02_l:.5@0')",
    "f.maw('root:.5@0', teeth=20, uneven=0)", "f.maw('neck_01:.5@0', wide=.05, high=.04)",
    "f.eye('spine_03:.9@70', size=.05)", "f.eye('spine_03:.6@0', size=.09, open=1, sunk=0)", "f.eye('thigh_l:.4@20', open=.1, sunk=1, turn=60)", "f.eye('head:.8@180', size=.03, both=False)", "f.eye('hand_l:.5@180', size=.02)", "f.eye('root:.6@10', size=.2)", "f.eye('index_02_l:.5@0', size=.2)",
    "f.horn('temples', 'horn')", "f.horn('brow', 'horn', long=.1)", "f.horn('crown', 'spike')", "f.horn('head:.5@90', 'tusk', long=.2, bend=140, turn=30)", "f.horn('hands', 'claw')", "f.horn('feet', 'claw')",
    "f.horn('spine_02:.5@180', 'spike', to='spine_03:2@180', many=4)", "f.horn('spine_01:.5@180', 'thorn', to='spine_05:.5@180', many=9, uneven=1)", "f.horn('root:.7@45', 'horn', uneven=.8)", "f.horn('upperarm_l:.6@90', 'thorn', long=.05)", "f.horn('lowerarm_l:1.4@10', 'claw', long=.1)", "f.horn('head:3@0')",
    "f.crust(['shoulders', 'forearms', 'brow'], much=.5, spikes=.3)", "f.crust('spine_05:.4@180', much=.9, spikes=1)", "f.crust('back', 'scutes', much=1)", "f.crust('chest', 'knobs', size=.05, thick=.03, color='#aa9988')", "f.crust('spine_03:.5@70', reach=.3, much=.2)", "f.crust('all', size=.09, much=.7)", "f.crust('head:.6@0', 'scutes', spikes=.5, long=.1)", "f.crust('knees', much=.05)",
    "f.crust('root:.6@0', much=1, reach=.6, spikes=.5)",
    // Several together, one after another on what the one before left.
    "f.maw('spine_03:.35@0', teeth=30)\nf.eye('spine_03:.9@70', size=.05)\nf.horn('spine_02:.5@180', 'spike', to='spine_03:2@180', many=4)",
    "f.crust(['forearms', 'spine_05:.4@180'], much=.8, spikes=.4)\nf.horn('temples', 'horn')\nf.crust('brow', 'knobs')", "f.maw('spine_03:.35@0', wide=.2, high=.2)\nf.eye('spine_03:.35@0')", "f.maw('spine_03:.35@0', wide=.2, high=.2)\nf.maw('spine_03:.35@0')",
    "f.eye('spine_03:.35@0')\nf.eye('spine_03:.36@4')", "f.horn('hands', 'spike')\nf.maw('spine_05:.4@180', flesh='Tongue', fang='Horn')",
];

fn compare(what: &str, a: &Figure, c: &CFigure) -> usize {
    mesh::same(what, &a.mesh, &mesh::take(&c.mesh));
    let skin = |f: &Figure| f.skin.iter().map(|h| hang_bits(&rig::hang(h))).collect::<Vec<_>>();
    assert!(skin(a) == c.skin.get().iter().map(hang_bits).collect::<Vec<_>>(), "{what}: skin");
    let words = |l: &List<Text>| l.get().iter().map(|t| text(*t)).collect::<Vec<_>>();
    assert_eq!((&a.mats, &a.parts, a.loose), (&words(&c.mats), &words(&c.parts), c.loose), "{what}");
    assert_eq!(a.morphs.len(), c.morphs.n, "{what}");
    let mut n = a.mesh.vertices() * 11 + a.mesh.corners() * 10;
    for (x, y) in a.morphs.iter().zip(c.morphs.get()) {
        assert_eq!(x.name, text(y.name));
        let (p, q): (Vec<_>, Vec<_>) = (x.moves.iter().map(|m| (m.0, vs(&[m.1])[0])).collect(), y.moves.get().iter().map(|m| (m.v, vs(&[m.by])[0])).collect());
        assert!(p == q, "{what}: shape {}, {} and {} moves", x.name, p.len(), q.len());
        n += p.len() * 3;
    }
    #[repr(C)] #[derive(Clone)] struct CJson { kind: u8, log: u8, n: usize, of: *const CPair }      // c: Json
    #[repr(C)] #[derive(Clone)] struct CPair { key: Text, len: usize, is: CJson }      // c: JsonPair
    let look = List::<CJson> { p: c.look[0].p.cast(), n: c.look[0].n, cap: 0 };
    assert_eq!(a.look.materials.len(), look.n, "{what}");
    for (x, y) in a.look.materials.iter().zip(look.get()) {
        let of = unsafe { std::slice::from_raw_parts(y.of, y.n) };
        let name = string(RText { p: of[0].is.of.cast(), n: of[0].is.n });
        assert_eq!(*x, if y.n == 2 { serde_json::json!({ text(of[0].key): name, text(of[1].key): of[1].is.kind == 2 }) } else { serde_json::json!({ text(of[0].key): name }) }, "{what}");
    }
    n
}

fn put(b: &Body, grafts: &[Graft], base: bool, fine: bool, threads: u32) -> usize {
    let what = format!("{}, {:?}, base {base}, fine {fine}", b.name, grafts.iter().map(|g| (&g.at, &g.what)).collect::<Vec<_>>());
    let mut r = FigureRecipe { grafts: grafts.to_vec(), human: b.human.clone().map(|h| Box::new(h).into()), ..Default::default() };
    if fine { match r.human.as_mut() { Some(h) => h.tris = 300_000, None => r.grow = Some(fine_grow()) } }
    if base { r.base = Some(some_base()) }
    let (mut keep, mut mem) = (Keep::default(), Mem::new());
    let m = &mut *mem as M;
    let mut c = keep.figure(&b.f);
    let of = read_in(m, unsafe { recipe_way_RGrafts() }, &format!("{grafts:?}"));
    let asked = Box::new(Asked(bones(&b.f)));
    let face = if unsafe { graft_faces(of.at().cast()) } { hide::face(&b.f, b.human.as_ref()).map_or(null(), |f| { let c = both::face(&mut keep, &f); keep.one(c) }) } else { null() };
    let ask = GraftAsk { of: of.at().cast(), human: b.human.is_some(), base, fine, face, places: keep.one::<PlaceAsk>(places(&asked)), threads };
    let (mut span, mut why) = ([0u64; 16], null());
    let t = std::time::Instant::now();
    let good = unsafe { graft_add(m, &mut c, &ask, span.as_mut_ptr().cast(), &mut why) };
    let (t, u) = (t.elapsed(), std::time::Instant::now());
    let mut f = b.f.clone();
    let is = graft::add_to(&mut f, &r);
    if std::env::var("TIME").is_ok() { println!("C {t:?}, Rust {:?}: {what}", u.elapsed()) }
    match is {
        Ok(()) => { assert!(good, "{what}: {}", text(why)); compare(&what, &f, &c) }
        Err(e) => {
            assert!(!good, "{what}: {}", e.message);
            assert_eq!(e.message, text(why), "{what}");
            assert_eq!(format!("{:?}", e.at), told(m, unsafe { recipe_way_RSpan() }, span.as_ptr().cast()), "{what}");
            1
        }
    }
}
fn fine_grow() -> relay_art::recipe::GrowRecipe { relay_art::recipe::GrowRecipe { cell: 0.01, soft: 1, tris: 0, span: Default::default() } }
fn some_base() -> relay_art::recipe::Base { relay_art::recipe::Base { path: "x.glb".into(), drop: vec![], clips: false, turn: 0., scale: 1., span: Default::default() } }

#[test]
fn all_on_every_body() {
    let all: Vec<Vec<Graft>> = SAID.iter().map(|s| said(s)).collect();
    for b in bodies() {
        let n: usize = (0..all.len() * 2).into_par_iter().map(|i| put(b, &all[i / 2], i % 5 == 3, i % 2 == 1, [1, 3][i % 3 / 2])).sum();
        println!("{}: {n} the same", b.name);
    }
}

#[test]
fn their_paint() {
    let mut mem = Mem::new();
    let m = &mut *mem as M;
    let mut keep = Keep::default();
    let e = Engine::default();
    let r = e.recipe("t.star", "f = Figure('SK_X')\nf.human(tris=9000)\nf.texture({'Bone': tex.like('brass'), 'Skin': tex.like('leather'), 'Head': tex.like('cotton'), 'Eye': tex.like('steel'), 'Horn': tex.like('ash')}, size=256)\nf.done()").unwrap_or_else(|e| panic!("{e}"));
    let t = r.figures[0].texture.clone().expect("paint");
    let mut bare = t.clone();
    bare.mats.clear();
    for s in SAID {
        let grafts = said(s);
        let r = FigureRecipe { grafts: grafts.clone(), ..Default::default() };
        let of = read_in(m, unsafe { recipe_way_RGrafts() }, &format!("{grafts:?}"));
        assert_eq!(graft::mats(&r), unsafe { graft_mats(m, of.at().cast()) }.get().iter().map(|t| string(*t)).collect::<Vec<_>>());
        for t in [&t, &bare] {
            let way = unsafe { recipe_way_RTextMats() };
            let mut c = read_in(m, way, &format!("{:?}", t.mats));
            let is = unsafe { graft_painted(m, of.at().cast(), c.0.as_mut_ptr().cast()) };
            let a = graft::painted(&r, t);
            assert_eq!(a.is_some(), is, "{s}");
            assert_eq!(format!("{:?}", a.as_ref().unwrap_or(t).mats), told(m, way, c.at()), "{s}");
            for b in bodies().iter().take(2) {
                let f = keep.figure(&b.f);
                for skins in [vec![], vec!["Head".to_string(), "Horn".into()]] {
                    let mut c = read_in(m, way, &format!("{:?}", t.mats));
                    let is = unsafe { graft_boned(m, of.at().cast(), &f, keep.texts(&skins), c.0.as_mut_ptr().cast()) };
                    let a = graft::boned(&r, &b.f, &skins, t);
                    assert_eq!(a.is_some(), is, "{s}");
                    assert_eq!(format!("{:?}", a.as_ref().unwrap_or(t).mats), told(m, way, c.at()), "{s}");
                }
            }
        }
    }
    let _ = (b(0.), none::<u8>(), Arc::new(0), |g: &Graft| matches!(g.what, What::Maw(_)));
}
