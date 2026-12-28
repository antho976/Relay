//! What a recipe is told of ready stuffs: nature, water, covers, stuffs and what they say in a file.
use super::said::{debug, of, t, Text, Way};
use super::{CMem, Dice, L};
use relay_art as art;
use art::recipe::Recipe;
use art::tex::{cover, mats, nature, stuff, water, Layer, Mat};
use serde_json::{json, Value};
use std::cell::RefCell;
use std::collections::HashMap;
use std::ffi::{c_char, c_void};

#[repr(C)] #[derive(Clone, Copy)] pub struct Opt<T> { is: bool, v: T }
pub fn opt<T: Default>(x: Option<T>) -> Opt<T> { Opt { is: x.is_some(), v: x.unwrap_or_default() } }
#[repr(C)] struct CLook { color: Opt<[f64; 3]>, rough: Opt<f64>, age: f64, scale: f64, seed: u32 }
#[repr(C)] #[derive(Default)] struct CWaterReady { color: [f64; 3], clear: f64, murk: f64, ripple: f64, foam: f64 }
#[repr(C)] struct CGuess { color: [f32; 3], metal: f32, rough: f32, glass: f32 }
#[repr(C)] struct CHelp { of: *const c_void, guess: extern "C" fn(*const c_void, Text) -> CGuess, winged: extern "C" fn(*const c_void, *const c_void) -> bool, near: extern "C" fn(*const c_void, Text, *const Text, usize, *mut usize) -> *const c_char }
#[repr(C)] struct CSpan { file: Text, line: u32, col: u32 }
#[repr(C)] struct CCoverHelp { of: *const c_void, mean: extern "C" fn(*const c_void, *const c_void, f64, *mut [f64; 4]), made: extern "C" fn(*const c_void, *mut CMem, *const c_char, super::P3d, u32, *mut c_void) -> bool, in_blocks: extern "C" fn(*const c_void, *const c_void) -> bool }
#[repr(C)] struct COver { of: *const c_char, color: *const c_char, metres: f64, up: [f64; 2], rest: [f64; 5] }
#[repr(C)] struct CReady { name: *const c_char, of: *const c_char, color: *const c_char, metres: f64, n: usize, over: [COver; 3], by: [f64; 6], stain: *const c_char }
#[allow(improper_ctypes, improper_ctypes_definitions)]
extern "C" {
    fn recipe_way_RLayers() -> *const Way;
    fn recipe_way_RStuff() -> *const Way;
    fn recipe_way_RStuffs() -> *const Way;
    fn recipe_way_RRecipe() -> *const Way;
    fn recipe_way_RFigureRecipe() -> *const Way;
    fn recipe_way_RWater() -> *const Way;
    fn recipe_way_RTexture() -> *const Way;
    fn recipe_way_RMat() -> *const Way;
    fn recipe_way_RCover() -> *const Way;
    fn recipe_way_RCoat() -> *const Way;
    fn recipe_way_RShape() -> *const Way;
    fn nature_layers(m: *mut CMem, name: Text, look: *const CLook, out: *mut L<u8>) -> bool;
    fn water_ready(kind: Text, out: *mut CWaterReady) -> bool;
    fn water_settle(m: *mut CMem, r: *mut c_void, w: *const c_void, stuffs: *mut c_void);
    fn stuff_like(kind: Text, out: *mut c_void) -> bool;
    fn stuff_plainly(name: Text, mat: *const c_void, out: *mut c_void) -> bool;
    fn stuff_settle(m: *mut CMem, r: *mut c_void, all: *const c_void, h: *const CHelp, at: *mut CSpan, why: *mut Text) -> bool;
    fn stuff_worn(m: *mut CMem, model: Text, t: *const c_void, all: *const c_void) -> L<u8>;
    fn stuff_dressed(m: *mut CMem, glb: *const u8, n: usize, of: *const c_void, h: *const CHelp, out: *mut L<u8>);
    fn stuff_onto(m: *mut CMem, s: *const c_void, h: *const CHelp, mat: *mut c_void);
    fn stuff_needs(m: *mut CMem, s: *const c_void) -> *mut c_void;
    fn stuff_over(m: *mut CMem, said: *mut c_void, painted: *mut c_void) -> *mut c_void;
    fn stuff_doc(m: *mut CMem, j: *const c_void) -> *mut c_void;
    fn stuff_doc_put(o: *mut c_void, d: *const c_void);
    fn json_read(m: *mut CMem, text: *const u8, n: usize, out: *mut [u64; 4], w: *mut [u8; 256]) -> bool;
    fn cover_ready(kind: Text) -> *const CReady;
    fn cover_along(kind: Text) -> bool;
    fn cover_settle(m: *mut CMem, r: *mut c_void, c: *const c_void, stuffs: *const u8, n: usize, size: u32, h: *const CCoverHelp);
    fn cover_unlaid(m: *mut CMem, r: *mut c_void, h: *const CCoverHelp);
    fn cover_plain(c: *const c_void, out: *mut [f64; 4]);
    fn cover_said(o: *mut c_void, c: *const c_void);
    fn cover_mean(color: *const u8, orm: *const u8, pixels: usize, out: *mut [f64; 4]);
}
extern "C" fn guess(_: *const c_void, name: Text) -> CGuess { let g = art::render::material::by_name(name.get()); CGuess { color: g.color, metal: g.metal, rough: g.rough, glass: g.glass } }
thread_local! { static WINGED: RefCell<bool> = const { RefCell::new(false) }; static MEANS: RefCell<HashMap<String, [f64; 4]>> = RefCell::default(); static BLOCKS: RefCell<HashMap<String, bool>> = RefCell::default(); }
extern "C" fn winged(_: *const c_void, _: *const c_void) -> bool { WINGED.with_borrow(|w| *w) }
extern "C" fn near(_: *const c_void, name: Text, names: *const Text, n: usize, long: *mut usize) -> *const c_char {
    let all: Vec<&str> = if n == 0 { vec![] } else { unsafe { std::slice::from_raw_parts(names, n) }.iter().map(|t| t.get()).collect() };
    match art::starlib::nearest(name.get(), &all) { Some(x) => { unsafe { *long = x.len() }; x.as_ptr().cast() } None => std::ptr::null() }
}
const HELP: CHelp = CHelp { of: std::ptr::null(), guess, winged, near };
extern "C" fn mean(_: *const c_void, layers: *const c_void, metres: f64, out: *mut [f64; 4]) {
    let text = debug(&mut CMem::new(), unsafe { recipe_way_RLayers() }, layers);
    unsafe { *out = MEANS.with_borrow(|m| *m.get(&format!("{text} {metres}")).unwrap_or_else(|| panic!("a stuff the Rust never asked for: {text}"))) }
}
extern "C" fn made(_: *const c_void, m: *mut CMem, name: *const c_char, color: super::P3d, seed: u32, out: *mut c_void) -> bool {
    let Some(x) = mats::made(unsafe { std::ffi::CStr::from_ptr(name) }.to_str().unwrap(), &mats::Look { color: Some(color.0), seed, ..Default::default() }) else { return false };
    unsafe { let c = of(&mut *m, recipe_way_RLayers(), &x.layers); std::ptr::copy_nonoverlapping(c.cast::<u8>(), out.cast::<u8>(), 24) };
    true
}
extern "C" fn in_blocks(_: *const c_void, shape: *const c_void) -> bool {
    let text = debug(&mut CMem::new(), unsafe { recipe_way_RShape() }, shape);
    BLOCKS.with_borrow(|b| *b.get(&text).expect("a shape of the recipe"))
}
const COVERS: CCoverHelp = CCoverHelp { of: std::ptr::null(), mean, made, in_blocks };

/// What the Rust holds, as the C prints it: of two shortest ways to write a number that lies between them, `{:?}` takes the upper and
/// c/recipe's the even one.
pub fn both<T: std::fmt::Debug>(way: *const Way, x: &T) -> String { let mut m = CMem::new(); let c = of(&mut m, way, x); debug(&mut m, way, c) }
pub fn hold(what: &str, rust: &str, c: &str) {
    if rust == c { return }
    let i = rust.bytes().zip(c.bytes()).position(|(a, b)| a != b).unwrap_or(rust.len().min(c.len()));
    let cut = |s: &str| String::from_utf8_lossy(&s.as_bytes()[i.saturating_sub(200)..(i + 200).min(s.len())]).to_string();
    panic!("{what}: apart at {i}\nrust .. {}\nc    .. {}", cut(rust), cut(c))
}

fn some_rgb(d: &mut Dice) -> [f64; 3] { [d.unit() as f64, d.unit() as f64, d.unit() as f64] }
fn some_stuff(d: &mut Dice, name: &str) -> stuff::Stuff {
    let mut s = stuff::Stuff::like(stuff::KINDS[d.below(stuff::KINDS.len())]).unwrap();
    s.name = name.into();
    s.span = art::recipe::Span { file: "x.star".into(), line: d.below(99) as u32, col: d.below(99) as u32 };
    let one = |d: &mut Dice| d.unit() as f64 * 1.2;
    match d.below(30) {
        0 => s.color = Some(some_rgb(d)), 1 => s.color = None, 2 => s.rough = Some(one(d)), 3 => s.glow = Some(some_rgb(d).map(|x| x * 3.)), 4 => s.power = Some(one(d) * 9.),
        5 => s.sheer = one(d), 6 => s.glass = one(d), 7 => s.depth = Some(0.), 8 => s.depth = Some(one(d) / 9.), 9 => s.soft_on = Some(d.below(9) as u8), 10 => s.coat = one(d), 11 => s.sheen = one(d),
        12 => s.sheen_color = Some(some_rgb(d)), 13 => s.cut = Some(one(d)), 14 => s.through = one(d), 15 => s.other = Some(some_rgb(d)), 16 => s.two_sided = Some(d.unit() > 0.5), 17 => s.marks = true,
        18 => s.leaf = Some([art::tex::leafage::Leafage::Spruce, art::tex::leafage::Leafage::Ivy, art::tex::leafage::Leafage::Fallen][d.below(3)]), 19 => s.power = Some(1.), 20 => s.ior = Some(1.5), 21 => { s.soft = 0.004; s.soft_on = Some(3) }
        _ => {}
    }
    s
}

#[test]
fn ready_grounds_are_the_same() {
    let d = &mut Dice(5);
    let way = unsafe { recipe_way_RLayers() };
    for name in nature::NAMES.iter().copied().chain(["", "stone", "bark"]) {
        for k in 0..12 {
            let look = if k == 0 { mats::Look::default() } else { mats::Look { color: (d.unit() > 0.3).then(|| some_rgb(d)), rough: (d.unit() > 0.5).then(|| d.unit() as f64), age: d.unit() as f64 * 1.4 - 0.2, scale: d.unit() as f64 * 4., seed: d.next(), ..Default::default() } };
            let c_look = CLook { color: opt(look.color), rough: opt(look.rough), age: look.age, scale: look.scale, seed: look.seed };
            let (mut m, mut out) = (CMem::new(), L::default());
            let had = unsafe { nature_layers(&mut *m, t(name), &c_look, &mut out) };
            let rust = nature::layers(name, &look);
            assert_eq!(had, rust.is_some(), "{name}");
            if let Some(r) = rust { hold(name, &both(way, &r), &debug(&mut m, way, &out)) }
        }
    }
}

#[test]
fn every_ready_stuff_is_the_same() {
    let way = unsafe { recipe_way_RStuff() };
    for k in stuff::KINDS.iter().copied().chain(["tent cloth", "veal", ""]) {
        let mut m = CMem::new();
        let out = of(&mut m, way, &stuff::Stuff::default());
        let had = unsafe { stuff_like(t(k), out) };
        let rust = stuff::Stuff::like(k);
        assert_eq!(had, rust.is_some(), "{k}");
        if let Some(r) = rust { hold(k, &both(way, &r), &debug(&mut m, way, out)) }
    }
    for k in water::KINDS.iter().copied().chain(["tea"]) {
        let mut c = CWaterReady::default();
        let had = unsafe { water_ready(t(k), &mut c) };
        let r = water::ready(k);
        assert_eq!(had, r.is_some());
        if let Some((color, clear, murk, ripple, foam)) = r { assert_eq!((color, clear, murk, ripple, foam), (c.color, c.clear, c.murk, c.ripple, c.foam), "{k}") }
    }
    let s = |p: *const c_char| (!p.is_null()).then(|| unsafe { std::ffi::CStr::from_ptr(p) }.to_str().unwrap());
    for k in cover::KINDS.iter().copied().chain(["cheese"]) {
        let (c, r) = (unsafe { cover_ready(t(k)).as_ref() }, cover::ready(k));
        assert_eq!(c.is_some(), r.is_some(), "{k}");
        assert_eq!(unsafe { cover_along(t(k)) }, cover::along(k));
        let (Some(c), Some(r)) = (c, r) else { continue };
        assert_eq!((s(c.of), s(c.color), c.metres, c.n, c.by, s(c.stain)), (Some(r.base.0), r.base.1, r.base.2, r.over.len(), r.by, Some(r.stain)), "{k}");
        for (a, b) in c.over.iter().zip(r.over) { assert_eq!((s(a.of), s(a.color), a.metres, a.up, a.rest), (Some(b.of), b.color, b.metres, b.up, [b.share, b.patch, b.low, b.bed, b.path]), "{k}") }
    }
}

/// Every recipe of the repository, up to where its own text has run.
type Said = (Recipe, Vec<stuff::Stuff>);
fn in_rust(source: &str) -> Option<Said> {
    use starlark::{environment::Module, eval::Evaluator, syntax::AstModule};
    let ast = AstModule::parse("recipe.star", source.to_owned(), &art::dialect()).ok()?;
    let store = art::starlib::Store { file: "recipe.star".to_string(), ..Default::default() };
    let globals = art::globals();
    art::unread::forget();
    let ok = Module::with_temp_heap(|module| {
        let mut ev = Evaluator::new(&module);
        let _ = ev.set_max_callstack_size(200);
        ev.before_stmt_for_dap(starlark::eval::BeforeStmtFunc::from_dyn(Box::new(art::Limit::new())));
        ev.extra = Some(&store);
        ev.eval_module(ast, &globals).map(|_| ())
    }).is_ok();
    ok.then(|| (store.recipe.into_inner(), store.stuffs.into_inner()))
}
fn sources() -> Vec<(String, String)> {
    let mut out = Vec::new();
    let listed = |d: &str, end: &str| { let mut v: Vec<_> = std::fs::read_dir(d).unwrap().flatten().map(|f| f.path()).filter(|p| p.extension().is_some_and(|e| e == end)).collect(); v.sort(); v };
    for p in listed("recipes", "star") { out.push((p.display().to_string(), std::fs::read_to_string(&p).unwrap())) }
    for p in listed("tests", "rs").into_iter().chain(listed("src", "rs")).filter(|p| !p.file_name().unwrap().to_string_lossy().starts_with("c_")) {
        for (i, s) in std::fs::read_to_string(&p).unwrap().split("r#\"").skip(1).enumerate() { let s = s.split("\"#").next().unwrap(); if s.contains('(') { out.push((format!("{}#{i}", p.display()), s.into())) } }
    }
    for (i, s) in std::fs::read_to_string("../../docs/ART.md").unwrap().split("```").skip(1).step_by(2).enumerate() { out.push((format!("ART.md#{i}"), s.split_once('\n').map_or("", |s| s.1).to_string())) }
    out
}
/// On threads of their own, two at a time: a recipe may nest deep.
fn each(f: fn(&str, Recipe, Vec<stuff::Stuff>, &mut Dice) -> usize) -> (usize, usize) {
    let all = std::sync::Arc::new(sources());
    let next = std::sync::Arc::new(std::sync::atomic::AtomicUsize::new(0));
    let hands: Vec<_> = (0..2).map(|_| { let (all, next) = (all.clone(), next.clone()); std::thread::Builder::new().stack_size(256 << 20).spawn(move || {
        let (mut many, mut said) = (0, 0);
        loop {
            let i = next.fetch_add(1, std::sync::atomic::Ordering::Relaxed);
            let Some((name, source)) = all.get(i) else { return (many, said) };
            let Some((r, s)) = in_rust(source) else { continue };
            many += 1;
            said += f(name, r, s, &mut Dice(i as u64 + 1));
        }
    }).unwrap() }).collect();
    hands.into_iter().map(|h| h.join().unwrap()).fold((0, 0), |a, b| (a.0 + b.0, a.1 + b.1))
}
fn mats_of(r: &Recipe) -> Vec<String> {
    let mut v: Vec<String> = r.assets.iter().flat_map(|a| a.parts.iter().map(|p| p.mat.clone())).chain(r.figures.iter().flat_map(|f| f.parts.iter().map(|p| p.part.mat.clone()).chain(f.hung.iter().map(|h| h.mat.clone())))).collect();
    v.sort();
    v.dedup();
    v
}

#[test]
fn every_recipe_is_made_of_the_same() {
    let (many, said) = each(|name, r, mut stuffs, d| {
        let (way, list) = unsafe { (recipe_way_RRecipe(), recipe_way_RStuffs()) };
        for turn in 0..3 {
            if turn > 0 { for m in mats_of(&r) { if d.unit() < 0.6 { stuffs.push(some_stuff(d, &m)) } } if d.unit() < 0.3 { stuffs.push(some_stuff(d, "Marbel")) } if d.unit() < 0.3 { stuffs.push(stuff::Stuff { glow: Some([1., 0.5, 0.1]), ..some_stuff(d, "M_FLAME x") }) } }
            // What a painting has a name for besides its parts.
            if turn == 2 { for x in r.assets.iter().filter_map(|a| a.texture.as_ref()).chain(r.figures.iter().filter_map(|f| f.texture.as_ref())) { for (n, _) in &x.mats { stuffs.push(some_stuff(d, n)) } } }
            let (mut m, mut now) = (CMem::new(), r.clone());
            let (c, all) = (of(&mut m, way, &r), of(&mut m, list, &stuffs));
            WINGED.with_borrow_mut(|w| *w = r.figures.iter().any(|f| f.beast.as_ref().is_some_and(|b| b.winged())));
            if r.figures.iter().filter(|f| f.beast.is_some()).count() > 1 { return 0 }
            let (mut at, mut why) = (CSpan { file: t(""), line: 0, col: 0 }, t(""));
            let ok = unsafe { stuff_settle(&mut *m, c, all, &HELP, &mut at, &mut why) };
            match stuff::settle(&mut now, stuffs.clone()) {
                Ok(()) => assert!(ok, "{name}: {}", why.get()),
                Err((s, w)) => { assert!(!ok, "{name}: {w}"); assert_eq!((s.file.as_str(), s.line, s.col, w.as_str()), (at.file.get(), at.line, at.col, why.get()), "{name}") }
            }
            hold(name, &both(way, &now), &debug(&mut m, way, c));
            // And what each is by its name in a file.
            for (n, x, of_it) in now.assets.iter().map(|a| (&a.name, &a.texture, &a.stuffs)).chain(now.figures.iter().map(|f| (&f.name, &f.texture, &f.stuffs))) {
                let tex = x.as_ref().map(|x| of(&mut m, unsafe { recipe_way_RTexture() }, x)).unwrap_or(std::ptr::null_mut());
                let s = of(&mut m, list, of_it);
                let got = unsafe { stuff_worn(&mut *m, t(n), tex, s) };
                hold(n, &both(list, &stuff::worn(n, x.as_ref(), of_it)), &debug(&mut m, list, &got));
                for (n, mat) in x.iter().flat_map(|x| &x.mats) {
                    let (c_mat, out) = (of(&mut m, unsafe { recipe_way_RMat() }, mat), of(&mut m, unsafe { recipe_way_RStuff() }, &stuff::Stuff::default()));
                    let had = unsafe { stuff_plainly(t(n), c_mat, out) };
                    let rust = stuff::plainly(n, mat);
                    assert_eq!(had, rust.is_some(), "{n}");
                    if let Some(r) = rust { hold(n, &both(unsafe { recipe_way_RStuff() }, &r), &debug(&mut m, unsafe { recipe_way_RStuff() }, out)) }
                }
            }
        }
        stuffs.len()
    });
    println!("{many} recipes, {said} stuffs");
    assert!(many > 30 && said > 300);
}

#[test]
fn every_painted_one_is_as_plain() {
    let d = &mut Dice(77);
    let (mat_way, way) = unsafe { (recipe_way_RMat(), recipe_way_RStuff()) };
    for name in mats::NAMES {
        for _ in 0..4 {
            let x: Mat = mats::made(name, &mats::Look { color: (d.unit() > 0.5).then(|| some_rgb(d)), wear: d.unit() as f64, dirt: d.unit() as f64, age: d.unit() as f64, moss: Some(d.unit() as f64), damp: d.unit() as f64, seed: d.next(), ..Default::default() }).unwrap();
            let mut m = CMem::new();
            let (c, out) = (of(&mut m, mat_way, &x), of(&mut m, way, &stuff::Stuff::default()));
            assert!(unsafe { stuff_plainly(t(name), c, out) });
            hold(name, &both(way, &stuff::plainly(name, &x).unwrap()), &debug(&mut m, way, out));
        }
    }
}

fn mean_of(layers: &[Layer], metres: f64) -> [f64; 4] {
    static HAD: std::sync::Mutex<Option<HashMap<String, [f64; 4]>>> = std::sync::Mutex::new(None);
    let key = format!("{layers:?} {metres}");
    if let Some(x) = HAD.lock().unwrap().get_or_insert_default().get(&key) { return *x }
    let x = cover::mean(layers, metres);
    HAD.lock().unwrap().get_or_insert_default().insert(key, x);
    x
}
/// Means of all a recipe's stuffs, as the C will ask for them.
fn known(layers: &[Layer], metres: f64) { let k = format!("{} {metres}", both(unsafe { recipe_way_RLayers() }, &layers.to_vec())); let x = mean_of(layers, metres); MEANS.with_borrow_mut(|m| { m.insert(k, x); }) }

#[test]
fn every_cover_is_laid_the_same() {
    let (many, said) = each(|name, r, _, d| {
        let (way, cover_way, water_way, coat_way, list) = unsafe { (recipe_way_RRecipe(), recipe_way_RCover(), recipe_way_RWater(), recipe_way_RCoat(), recipe_way_RStuffs()) };
        let mats = mats_of(&r);
        if mats.is_empty() || mats.len() > 30 { return 0 }
        let (mut m, mut now) = (CMem::new(), r.clone());
        BLOCKS.with_borrow_mut(|b| { b.clear(); for p in r.assets.iter().flat_map(|a| &a.parts) { b.insert(both(unsafe { recipe_way_RShape() }, &p.shape), art::world::in_blocks(&p.shape)); } });
        let c = of(&mut m, way, &r);
        let mut said = 0;
        for mat in &mats {
            let like = cover::KINDS[d.below(cover::KINDS.len())];
            let ready = cover::ready(like).unwrap();
            let seed = 1 + d.below(2) as u32;
            let layers = |of: &str, color: Option<&str>, seed| mats::made(of, &mats::Look { color: color.and_then(mats::hex), seed, ..Default::default() }).unwrap().layers;
            let own = d.unit() < 0.1;
            let mut all = vec![cover::Stuffed { layers: layers(ready.base.0, ready.base.1, seed), word: if own { "stuff".into() } else { ready.base.0.into() }, coat: cover::Coat { dry: cover::dries(ready.base.0), ..cover::coat(ready.base.2, [0., 1.]) } }];
            for o in ready.over { all.push(cover::Stuffed { layers: layers(o.of, o.color, seed + 1), word: o.of.into(), coat: cover::Coat { share: o.share, bed: o.bed, height: (o.of == "snowfield").then_some([0., 1.]), ..cover::coat(o.metres, o.up) } }) }
            let one = cover::Cover { name: mat.clone(), coats: vec![], along: cover::along(like), bands: 0.1, band: 5., streaks: 0.2, stain: [0.1, 0.2, 0.3], uneven: 0.5, wear: 0.2, dirt: 0.1, wet: None, rain: None, seed, blocks: cover::laid(ready.base.0).map(|w| (w, ready.base.1.and_then(mats::hex))), span: Default::default() };
            let size = [512, 1024][d.below(2)];
            let each = unsafe { (*coat_way).size };
            let mut bytes: Vec<u64> = vec![0; all.len() * (40 + each) / 8];
            for (i, s) in all.iter().enumerate() {
                known(&s.layers, s.coat.metres);
                let to = unsafe { bytes.as_mut_ptr().cast::<u8>().add(i * (40 + each)) };
                unsafe {
                    std::ptr::copy_nonoverlapping(of(&mut m, recipe_way_RLayers(), &s.layers).cast::<u8>(), to, 24);
                    to.add(24).cast::<Text>().write(t(&s.word));
                    std::ptr::copy_nonoverlapping(of(&mut m, coat_way, &s.coat).cast::<u8>(), to.add(40), each);
                }
            }
            let c_one = of(&mut m, cover_way, &one);
            unsafe { cover_settle(&mut *m, c, c_one, bytes.as_ptr().cast(), all.len(), size, &COVERS) };
            cover::settle(&mut now, one, all, size);
            said += 1;
        }
        // What is of blocks: the stuffs of one block, in all the colours and sizes there are.
        for (_, one, usual) in cover::LAID { for c in &now.covers { let Some((w, own)) = c.blocks else { continue }; if cover::LAID.iter().any(|l| l.0 == w && l.1 == one && l.2 == usual) { let x = mats::made(one, &mats::Look { color: Some(own.unwrap_or_else(|| mats::hex(usual).unwrap())), seed: c.seed, ..Default::default() }).unwrap(); known(&x.layers, c.coats[0].metres.min(2.2)) } } }
        unsafe { cover_unlaid(&mut *m, c, &COVERS) };
        cover::unlaid(&mut now, |word, color, seed| mats::made(word, &mats::Look { color: Some(color), seed, ..Default::default() }).map(|m| m.layers));
        // And its waters.
        let mut stuffs: Vec<stuff::Stuff> = mats.iter().filter(|_| d.unit() < 0.3).map(|m| stuff::Stuff { name: m.clone(), ..Default::default() }).collect();
        let s = of(&mut m, list, &stuffs);
        for mat in &mats {
            let mut w = water::plain(mat, d.unit() < 0.4, Default::default());
            if d.unit() < 0.5 { w.color = some_rgb(d); w.clear = d.unit() as f64; w.metres = [1., 1.] }
            let c_w = of(&mut m, water_way, &w);
            unsafe { water_settle(&mut *m, c, c_w, s) };
            water::settle(&mut now, w, &mut stuffs);
        }
        hold(name, &both(way, &now), &debug(&mut m, way, c));
        hold(name, &both(list, &stuffs), &debug(&mut m, list, s));
        for x in &now.covers {
            let cc = of(&mut m, cover_way, x);
            let mut out = [0.; 4];
            unsafe { cover_plain(cc, &mut out) };
            let (a, b) = x.plain();
            assert_eq!([a[0], a[1], a[2], b].map(f64::to_bits), out.map(f64::to_bits));
            assert_eq!(serde_json::to_string(&x.said()).unwrap(), written(&mut m, |o| unsafe { cover_said(o, cc) }));
        }
        said
    });
    println!("{many} recipes, {said} covers");
    assert!(said > 200);
}
#[repr(C, align(16))] struct Out { m: *mut CMem, to: L<u8>, pretty: bool, first: bool, keyed: bool, deep: u32 }      // c: JsonOut, and more
fn written(m: &mut CMem, f: impl FnOnce(*mut c_void)) -> String { let mut o = Out { m, to: L::default(), pretty: false, first: true, keyed: false, deep: 0 }; f((&raw mut o).cast()); String::from_utf8(o.to.get().to_vec()).unwrap() }
fn doc(m: &mut CMem, v: &Value) -> *mut c_void {
    let text = serde_json::to_string(v).unwrap().leak();
    let (mut j, mut w) = ([0; 4], [0; 256]);
    assert!(unsafe { json_read(m, text.as_ptr(), text.len(), &mut j, &mut w) });
    unsafe { stuff_doc(m, j.as_ptr().cast()) }
}

#[test]
fn a_mean_is_the_same() {
    let d = &mut Dice(3);
    for name in ["crag", "turf", "moss", "steel", "wood"] {
        let x = mats::made(name, &mats::Look { seed: d.next() % 9, ..Default::default() }).unwrap();
        let set = art::tex::tile(&art::tex::Tile { name: "mean".into(), size: 48, metres: 1.5, layers: x.layers.clone(), green: art::tex::Green::Unreal, out: art::tex::Out::Png, span: Default::default() });
        let of = |k| set.files.iter().find(|f| f.0 == k).map(|f| art::render::material::Picture::read(&f.1).unwrap().whole().2.to_vec());
        let (a, b) = (of(art::tex::Kind::Color).unwrap(), of(art::tex::Kind::Orm).unwrap());
        let mut out = [0.; 4];
        unsafe { cover_mean(a.as_ptr(), b.as_ptr(), 48 * 48, &mut out) };
        assert_eq!(out, cover::mean(&x.layers, 1.5), "{name}");
    }
}

#[test]
fn a_file_says_the_same_of_its_stuffs() {
    let d = &mut Dice(21);
    let way = unsafe { recipe_way_RStuff() };
    let given = [json!({"name": "X"}), json!({"name": "X", "extensions": {"KHR_materials_ior": {"ior": 9}, "OWN": 1}, "emissiveTexture": {"index": 2}, "extras": {"relay": {"hair": {}}, "mine": [1, 2]}, "pbrMetallicRoughness": {"baseColorTexture": {"index": 0, "extensions": {"KHR_texture_transform": {}}}, "metallicFactor": 1.0}}),
        json!({"name": "X", "extras": 5, "pbrMetallicRoughness": {"baseColorFactor": [0.1, 0.2, 0.3, 0.25]}}), json!({"extras": {"relay": {"fur": {}}}, "pbrMetallicRoughness": {"baseColorFactor": [0.1, 0.2, 0.3, 0.25]}})];
    for k in 0..4000 {
        let name = ["X", "M_Gold_Trim", "Water", "RedPlastic", "Frosted_Glass", "Flame"][d.below(6)];
        let mut s = some_stuff(d, name);
        if k < stuff::KINDS.len() { s = stuff::Stuff { name: name.into(), ..stuff::Stuff::like(stuff::KINDS[k]).unwrap() } }
        for v in &given {
            let mut m = CMem::new();
            let (c, d_) = (of(&mut m, way, &s), doc(&mut m, v));
            let mut rust = v.clone();
            s.onto(&mut rust);
            unsafe { stuff_onto(&mut *m, c, &HELP, d_) };
            hold(name, &rust.to_string(), &written(&mut m, |o| unsafe { stuff_doc_put(o, d_) }));
            let n = unsafe { stuff_needs(&mut *m, c) };
            hold(name, &s.needs().to_string(), &written(&mut m, |o| unsafe { stuff_doc_put(o, n) }));
            for p in &given {
                let (a, b) = (doc(&mut m, &rust), doc(&mut m, p));
                let o = unsafe { stuff_over(&mut *m, a, b) };
                hold(name, &stuff::over(&rust, p.clone()).to_string(), &written(&mut m, |t| unsafe { stuff_doc_put(t, o) }));
            }
        }
    }
    let list = unsafe { recipe_way_RStuffs() };
    let mut files = 0;
    for x in super::real() {
        let f = art::finish::Finished { name: "SM_X".into(), mesh: x.mesh.clone(), mats: x.mats.clone(), collision: vec![], timings: Default::default(), notes: vec![], maps: None, worn: vec![] };
        if f.mesh.faces() > 20_000 { continue }
        let glb = art::gltf::write_glb(&f);
        for turn in 0..4 {
            let all: Vec<stuff::Stuff> = x.mats.iter().filter(|_| turn > 0).map(|n| some_stuff(d, n)).collect();
            let mut m = CMem::new();
            let (c, mut out) = (of(&mut m, list, &all), L::default());
            unsafe { stuff_dressed(&mut *m, glb.as_ptr(), glb.len(), c, &HELP, &mut out) };
            let rust = stuff::dressed(glb.clone(), &all);
            if rust != out.get() { hold(&x.name, &String::from_utf8_lossy(&rust[..rust.len().min(20000)]), &String::from_utf8_lossy(&out.get()[..out.n.min(20000)])); panic!("{}: other bytes", x.name) }
            files += 1;
        }
    }
    println!("{files} files");
}

#[test]
fn a_figures_json_is_the_same() {
    each(|name, r, _, _| {
        let mut m = CMem::new();
        for f in &r.figures {
            let (rust, way) = (serde_json::to_string(f).unwrap(), unsafe { recipe_way_RFigureRecipe() });
            let c = of(&mut m, way, f);
            let c = super::said::json(&mut m, way, c);
            if rust != c && f.beast.is_none() && f.human.is_none() { let i = rust.bytes().zip(c.bytes()).position(|(a, b)| a != b).unwrap_or(0); println!("{name} {}: rust {}\n   c {}", f.name, &rust[i.saturating_sub(60)..(i + 60).min(rust.len())], &c[i.saturating_sub(60)..(i + 60).min(c.len())]) }
        }
        1
    });
}

#[repr(C)] struct CWork { thread: [f64; 3], thick: f64, long: f64, gap: f64, wide: f64, seams: *const f64, rows: usize, second: f64, pucker: f64, size: f64, pale: [f64; 3], much: f64 }
#[allow(improper_ctypes, improper_ctypes_definitions)]
extern "C" { fn sewn_coats(m: *mut CMem, w: *const CWork, dark: super::P3d, out: *mut L<u8>); fn sewn_loose(m: *mut CMem) -> CField; fn sewn_handled(m: *mut CMem) -> CField; fn recipe_way_RField() -> *const Way; }
#[repr(C)] struct CField([u64; 40]);
#[test]
fn cloth_is_sewn_with_the_same_coats() {
    use art::tex::sewn::{coats, handled, loose, Work};
    let d = &mut Dice(8);
    let way = unsafe { recipe_way_RLayers() };
    for seams in [&[][..], &[0.0018], &[0.0031, -0.0031], &[0.002, 0.008, 0.011]] {
        for k in 0..60 {
            let mut one = |by: f64| d.unit() as f64 * by;
            let w = Work { thread: [one(1.), one(1.), one(1.)], thick: one(0.004), long: one(0.01), gap: one(0.003), wide: one(0.002), seams, second: (k % 3 > 0).then(|| one(0.02) + 1e-4), pucker: one(0.002), size: one(0.02), pale: ([one(1.), one(1.), one(1.)], if k % 4 == 0 { 0. } else { one(1.) }) };
            let dark = [one(1.), one(1.), one(1.)];
            let c = CWork { thread: w.thread, thick: w.thick, long: w.long, gap: w.gap, wide: w.wide, seams: seams.as_ptr(), rows: seams.len(), second: w.second.unwrap_or(0.), pucker: w.pucker, size: w.size, pale: w.pale.0, much: w.pale.1 };
            let (mut m, mut out) = (CMem::new(), L::default());
            unsafe { sewn_coats(&mut *m, &c, super::P3d(dark), &mut out) };
            hold("sewn", &both(way, &coats(&w, dark)), &debug(&mut m, way, &out));
        }
    }
    let mut m = CMem::new();
    let field = unsafe { recipe_way_RField() };
    assert!(unsafe { (*field).size } <= size_of::<CField>());
    let (a, b) = unsafe { (sewn_loose(&mut *m), sewn_handled(&mut *m)) };
    hold("loose", &both(field, &loose()), &debug(&mut m, field, &a));
    hold("handled", &both(field, &handled()), &debug(&mut m, field, &b));
}
