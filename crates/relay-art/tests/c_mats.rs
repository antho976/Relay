//! The ready materials in C (`c/mats`) beside the Rust they were written from: every name, kind and weave with everything a look may say,
//! as the coats a recipe holds, compared by all they say.
#![allow(improper_ctypes)]
#[path = "c_stuff/said.rs"]
mod said;
use relay_art as art;
use art::rig::graft::paint;
use art::tex::{mats, sewn, Layer};
use said::{debug, of, t, Text, Way};
use std::ffi::c_void;

#[repr(C)] struct L<T> { p: *mut T, n: usize, cap: usize }
impl<T> Clone for L<T> { fn clone(&self) -> L<T> { *self } }
impl<T> Copy for L<T> {}
impl<T> Default for L<T> { fn default() -> L<T> { L { p: std::ptr::null_mut(), n: 0, cap: 0 } } }
impl<T> L<T> { fn get(&self) -> &[T] { if self.n == 0 { &[] } else { unsafe { std::slice::from_raw_parts(self.p, self.n) } } } }
#[repr(C, align(16))] struct CMem([u64; 16]);
impl CMem { fn new() -> Box<CMem> { let mut m = Box::new(CMem([0; 16])); unsafe { mem_open(&mut *m) }; m } }
impl Drop for CMem { fn drop(&mut self) { unsafe { mem_close(self) } } }
extern "C" {
    fn mem_open(m: *mut CMem);
    fn mem_close(m: *mut CMem);
    fn recipe_way_RLayers() -> *const Way;
    fn mats_usual() -> CLook;
    fn mats_made(m: *mut CMem, name: Text, l: *const CLook, out: *mut L<u8>) -> bool;
    fn mats_years(m: *mut CMem, l: *const CLook, out: *mut L<u8>);
    fn mats_burnt(m: *mut CMem, seed: u32, out: *mut L<u8>);
    fn mats_lace(m: *mut CMem, c: P3d, all: bool, out: *mut L<u8>);
    fn mats_grown(m: *mut CMem, kind: Text, l: *const CLook, out: *mut L<u8>) -> bool;
    fn mats_paint(m: *mut CMem, name: Text, l: *const CLook, out: *mut L<u8>) -> bool;
    fn mats_stuff(m: *mut CMem, name: Text, out: *mut c_void) -> bool;
    fn mats_tile(m: *mut CMem, name: Text) -> i32;
    fn mats_all(m: *mut CMem) -> L<Text>;
    fn mats_named(m: *mut CMem, name: Text, told: *const c_void, out: *mut L<u8>) -> bool;
    fn mats_dyed(m: *mut CMem, s: Text) -> Opt<Text>;
    fn mats_stock(m: *mut CMem) -> L<u8>;
    fn recipe_way_RTextMats() -> *const Way;
    fn recipe_way_RStuff() -> *const Way;
    fn recipe_way_RAssetRecipe() -> *const Way;
    fn mats_fabric(m: *mut CMem, name: Text) -> *const CFabric;
    fn mats_no_fabric(s: *mut c_void, m: *mut CMem, name: Text, what: *const std::ffi::c_char) -> Text;
    fn mats_lighter(m: *mut CMem, a: *const c_void, out: *mut c_void);
    fn star_open(m: *mut CMem, r: *const Rules) -> *mut c_void;
    fn mats_crusted(m: *mut CMem, color: Opt<P3d>, seed: u32, out: *mut L<u8>);
}
extern "C" {
    static mats_names: [*const std::ffi::c_char; 62];
    static mats_weaves: [*const std::ffi::c_char; 9];
    static mats_marks: [*const std::ffi::c_char; 11];
    static mats_kinds: [(*const std::ffi::c_char, [*const std::ffi::c_char; 8]); 6];
}
#[repr(C)] struct CFabric { name: *const std::ffi::c_char, is: [f64; 5], thick: f64 }
#[repr(C)] struct Rules { steps: usize, seconds: f64, bytes: usize, calls: u32, deep: u32, nest: u32, stack: usize, file: *const std::ffi::c_char }
#[repr(C)] #[derive(Clone, Copy, Default)] struct P3d([f64; 3]);
#[repr(C)] #[derive(Clone, Copy)] struct Opt<T> { is: bool, v: T }
#[repr(C)] #[derive(Clone, Copy)]
struct CLook { kind: Opt<Text>, color: Opt<P3d>, wear: f64, dirt: f64, age: f64, moss: Opt<f64>, damp: f64, rough: Opt<f64>, scale: f64, seed: u32, rust: Opt<f64>, heat: f64, boards: Opt<f64>, weave: Text, under: Text }
fn opt(x: Option<f64>) -> Opt<f64> { Opt { is: x.is_some(), v: x.unwrap_or(f64::NAN) } }
fn look(l: &mats::Look) -> CLook {
    CLook { kind: Opt { is: l.kind.is_some(), v: t(l.kind.as_deref().unwrap_or("")) }, color: Opt { is: l.color.is_some(), v: P3d(l.color.unwrap_or([f64::NAN; 3])) }, wear: l.wear, dirt: l.dirt, age: l.age, moss: opt(l.moss), damp: l.damp, rough: opt(l.rough), scale: l.scale, seed: l.seed, rust: opt(l.rust), heat: l.heat, weave: t(&l.weave), under: t(&l.under), boards: opt(l.boards) }
}
struct Dice(u32);
impl Dice {
    fn next(&mut self) -> u32 { self.0 = self.0.wrapping_mul(1664525).wrapping_add(1013904223); self.0 >> 3 }
    fn below(&mut self, n: usize) -> usize { (self.next() >> 5) as usize % n }
    fn unit(&mut self) -> f64 { (self.next() >> 5) as f64 / (1 << 24) as f64 }
    /// Mostly within 0 and 1, sometimes at an end, sometimes off it.
    fn much(&mut self) -> f64 { match self.below(12) { 0 | 1 => 0., 2 => 1., 3 => -0.3, 4 => 1.7, _ => self.unit() } }
}
fn some(d: &mut Dice, plain: bool) -> mats::Look {
    let mut l = mats::Look { seed: d.next(), ..Default::default() };
    if plain { return l }
    if d.below(3) > 0 { l.color = Some([d.unit(), d.unit(), d.unit()]) }
    if d.below(4) > 0 { l.wear = d.much() }
    if d.below(4) > 0 { l.dirt = d.much() }
    if d.below(4) > 0 { l.age = d.much() }
    if d.below(2) > 0 { l.moss = Some(d.much()) }
    if d.below(3) == 0 { l.damp = d.much() }
    if d.below(3) == 0 { l.rough = Some(d.much()) }
    if d.below(3) == 0 { l.scale = [0.01, 0.2, 3., 9.][d.below(4)] }
    if d.below(2) > 0 { l.rust = Some(d.much()) }
    if d.below(4) == 0 { l.heat = d.much() }
    if d.below(3) == 0 { l.boards = Some([0., 0.1, -1., 3.][d.below(4)]) }
    l
}
fn hold(what: &str, rust: &[Layer], c: &L<u8>, m: &mut CMem) -> usize {
    let way = unsafe { recipe_way_RLayers() };
    let mut own = CMem::new();
    let put = of(&mut own, way, &rust.to_vec());
    let (rust, c) = (debug(&mut own, way, put), debug(m, way, c));
    if rust != c {
        let i = rust.bytes().zip(c.bytes()).position(|(a, b)| a != b).unwrap_or(rust.len().min(c.len()));
        let cut = |s: &str| String::from_utf8_lossy(&s.as_bytes()[i.saturating_sub(300)..(i + 200).min(s.len())]).to_string();
        panic!("{what}: apart at {i}\nrust .. {}\nc    .. {}", cut(&rust), cut(&c))
    }
    rust.len()
}
fn both(name: &str, l: &mats::Look) -> usize {
    let (mut m, mut out) = (CMem::new(), L::default());
    let had = unsafe { mats_made(&mut *m, t(name), &look(l), &mut out) };
    let rust = mats::made(name, l);
    assert_eq!(had, rust.is_some(), "{name} {l:?}");
    match rust { Some(r) => hold(&format!("{name} {l:?}"), &r.layers, &out, &mut m), None => { assert_eq!(out.n, 0); 0 } }
}

#[test]
fn every_material_is_the_same() {
    let d = &mut Dice(3);
    let (mut n, mut said) = (0, 0);
    let mut one = |name: &str, l: &mats::Look| { n += 1; said += both(name, l) };
    let kinds: Vec<Option<&str>> = std::iter::once(None).chain(mats::KINDS.iter().flat_map(|k| k.1.iter().copied().map(Some))).chain([Some("no such")]).collect();
    for name in mats::NAMES.iter().copied().chain(["oak", "pine", "walnut", "ash", "mahogany", "", "Stone", "nothing"]) {
        one(name, &some(d, true));
        for k in 0..60 {
            let l = some(d, false);
            one(name, &mats::Look { kind: if k % 3 == 0 { None } else { kinds[d.below(kinds.len())].map(Into::into) }, ..l });
        }
    }
    for (name, all) in mats::KINDS { for k in all { for i in 0..25 { let l = some(d, i == 0); one(name, &mats::Look { kind: Some(k.to_string()), ..l }) } } }
    for w in mats::WEAVES.iter().copied().chain(["silk", ""]) { for i in 0..40 { let l = some(d, i == 0); one("cloth", &mats::Look { weave: w.into(), ..l.clone() }); one("webbing", &mats::Look { weave: w.into(), ..l }) } }
    for u in mats::NAMES.iter().copied().chain(["oak", "weathered", "planks", "", "nothing"]) { for i in 0..12 { let l = some(d, i == 0); one("paint", &mats::Look { under: u.into(), ..l }) } }
    println!("{n} materials, {said} letters the same");
}

#[test]
fn the_rest_is_the_same() {
    let d = &mut Dice(9);
    let mut said = 0;
    for i in 0..200 {
        let l = some(d, i == 0);
        let c = [d.unit(), d.unit(), d.unit()];
        let (mut m, all) = (CMem::new(), i % 2 == 0);
        let mut to = |what: &str, rust: Vec<Layer>, f: &dyn Fn(*mut CMem, *mut L<u8>)| { let mut out = L::default(); f(&mut *m, &mut out); said += hold(what, &rust, &out, &mut m) };
        to("years", mats::years(&l), &|m, o| unsafe { mats_years(m, &look(&l), o) });
        to("burnt", mats::burnt(l.seed), &|m, o| unsafe { mats_burnt(m, l.seed, o) });
        to("lace", mats::lace(c, all), &|m, o| unsafe { mats_lace(m, P3d(c), all, o) });
        for k in paint::KINDS { to(k.0, paint::coats(k.0, l.color, l.rough, l.dirt.clamp(0., 1.), l.seed).unwrap(), &|m, o| unsafe { let mut l = look(&l); l.dirt = l.dirt.clamp(0., 1.); assert!(mats_grown(m, t(k.0), &l, o)) }) }
        to("crusted", paint::crusted(l.color, l.seed), &|m, o| unsafe { mats_crusted(m, look(&l).color, l.seed, o) });
    }
    let s = |p: *const std::ffi::c_char| unsafe { std::ffi::CStr::from_ptr(p) }.to_str().unwrap();
    unsafe {
        assert_eq!((&raw const mats_names).read().map(s), mats::NAMES);
        assert_eq!((&raw const mats_weaves).read().map(s), mats::WEAVES);
        assert_eq!((&raw const mats_marks).read().map(s), mats::MARKS);
        for (c, r) in (&raw const mats_kinds).read().iter().zip(mats::KINDS) { assert_eq!((s(c.0), c.1.iter().filter(|p| !p.is_null()).map(|p| s(*p)).collect::<Vec<_>>()), (r.0, r.1.to_vec())) }
        let mut m = CMem::new();
        let (usual, mut a, mut b) = (mats_usual(), L::default(), L::default());
        assert!(mats_made(&mut *m, t("wood"), &usual, &mut a) && mats_made(&mut *m, t("wood"), &look(&mats::Look::default()), &mut b));
        let way = recipe_way_RLayers();
        assert_eq!(debug(&mut m, way, &a), debug(&mut m, way, &b));
    }
    let _ = sewn::loose;
    println!("{said} letters the same");
}

#[test]
fn every_word_is_the_same() {
    use art::tex::words;
    let d = &mut Dice(21);
    let mut said = 0;
    let mut m = CMem::new();
    assert_eq!(unsafe { mats_all(&mut *m) }.get().iter().map(|t| t.get()).collect::<Vec<_>>(), words::all());
    let grown: Vec<String> = words::all().into_iter().chain(art::tex::grain::names()).chain(mats::WEAVES).map(str::to_string)
        .flat_map(|w| [w.to_uppercase(), w.replace('k', "\u{212a}"), format!("{w} "), w[..w.len() - 1].to_string(), w]).chain(["".into(), "None".into(), "É".into(), "x\0y".into()]).collect();
    for w in &grown {
        for i in 0..4 {
            let l = some(d, i == 0);
            let (mut m, mut out) = (CMem::new(), L::default());
            let had = unsafe { mats_paint(&mut *m, t(w), &look(&l), &mut out) };
            let r = words::paint(w, &l);
            assert_eq!(had, r.is_some(), "{w}");
            if let Some(r) = r { said += hold(w, &r.layers, &out, &mut m) }
        }
        let mut m = CMem::new();
        let way = unsafe { recipe_way_RStuff() };
        let out = of(&mut m, way, &art::tex::stuff::Stuff::default());
        let (had, r) = (unsafe { mats_stuff(&mut *m, t(w), out) }, words::stuff(w));
        assert_eq!(had, r.is_some(), "{w}");
        if let Some(r) = r { let c = debug(&mut m, way, out); let r = of(&mut m, way, &r); assert_eq!(debug(&mut m, way, r), c, "{w}") }
        assert_eq!(unsafe { mats_tile(&mut *m, t(w)) }, words::tile(w).map_or(-1, i32::from), "{w}");
    }
    let told: Vec<(String, art::tex::Mat)> = words::stock().into_iter().map(|(n, m)| (n.to_string(), m)).chain([("".to_string(), words::paint("oak", &mats::Look::default()).unwrap()), ("A_b".to_string(), words::paint("wool", &mats::Look::default()).unwrap())]).collect();
    let way = unsafe { recipe_way_RTextMats() };
    let c_told = of(&mut m, way, &told);
    let part = ["Wool", "Braid", "laced", "8e2622", "c9a24a", "+12345", "Steel", "A", "b", "", "nothing", "fff", "12345g", "Linen", "ébcde", "+", "A_b_laced_c9a24a", "laced_c9a24a"];
    for k in 0..6000 {
        let n = (0..1 + d.below(5)).map(|_| part[d.below(part.len())]).collect::<Vec<_>>().join("_");
        let mut out = L::default();
        let (had, r) = (unsafe { mats_named(&mut *m, t(&n), c_told, &mut out) }, words::named(&n, &told));
        assert_eq!(had, r.is_some(), "{n} {k}");
        if let Some(r) = r { said += hold(&n, &r.layers, &out, &mut m) }
    }
    for w in ["red", " Navy\t", "#AABBCC", "#+abcde", "#abcde", "#abcdeg", "\u{2003}GOLD\u{85}", "", " ", "blac\u{212a}", "\u{3000}#123456\u{a0}", "#", "É", "#ééé"] {
        let c = unsafe { mats_dyed(&mut *m, t(w)) };
        assert_eq!(c.is.then(|| c.v.get().to_string()), words::dyed(w), "{w:?}");
    }
    let c = unsafe { mats_stock(&mut *m) };
    let r = of(&mut m, way, &words::stock());
    assert_eq!(debug(&mut m, way, &c), debug(&mut m, way, r));
    println!("{} words, {said} letters the same", grown.len());
}

#[test]
fn cloths_are_the_same() {
    use art::tex::words;
    let mut m = CMem::new();
    let rules = Rules { steps: 1000, seconds: 0., bytes: 1 << 24, calls: 50, deep: 50, nest: 50, stack: 1 << 19, file: c"x".as_ptr() };
    let star = unsafe { star_open(&mut *m, &rules) };
    let (mut n, mut not) = (0, 0);
    for w in words::all().into_iter().chain(art::cloth::FABRICS.iter().map(|f| f.0)).chain(["plain", "fur", "hemp", "veil", "", "a \"b\"", "\u{e9}t\n"]).map(str::to_string)
        .flat_map(|w| { let mut turned = w.clone(); if turned.is_ascii() && w.len() > 2 { turned.replace_range(1..2, "q") } [w.to_uppercase(), w.replace('k', "\u{212a}"), format!("{w}s"), w.chars().skip(1).collect(), turned, w] }) {
        let c = unsafe { mats_fabric(&mut *m, t(&w)).as_ref() }.map(|c| (unsafe { std::ffi::CStr::from_ptr(c.name) }.to_str().unwrap(), c.is, c.thick));
        assert_eq!(c, words::fabric(&w).map(|f| (f.0, [f.1.weight, f.1.stretch, f.1.shear, f.1.bend, f.1.air], f.2)), "{w}");
        if c.is_none() { not += 1; assert_eq!(unsafe { mats_no_fabric(star, &mut *m, t(&w), c"wear() `fabric`: ".as_ptr()) }.get(), words::no_fabric(&w, "wear() `fabric`: ")) }
        n += 1;
    }
    println!("{n} words for cloth, {not} of them none");
}

#[test]
fn plainer_shapes_are_the_same() {
    let made = "a = Asset('A')\nb = solid.box((1, 1, 1), bev=.02)\na.add(b, 'M')\na.add(b.cut(solid.ball(.4).rough(.01, .2), solid.box((.2, .2, 3), bev=.01).move((.1, 0, 0))), 'M')\na.add(b.dense(.05).bend(40), 'M')\na.add(b.bevel(.01).rough(.02, .2).twist(20), 'M')\na.add(b.cut(b.move((.5, 0, 0))).bevel(.01).move((0, 0, 2)), 'M')\n";
    let (mut n, mut other) = (0, 0);
    let mut one = |file: &str, text: &str| {
        let r = art::engine::Engine::default().recipe(file, text).unwrap_or_else(|e| panic!("{file}: {e}"));
        for a in &r.assets {
            let mut m = CMem::new();
            let way = unsafe { recipe_way_RAssetRecipe() };
            let (put, out) = (of(&mut m, way, a), of(&mut m, way, a));
            unsafe { mats_lighter(&mut *m, put, out) };
            let want = of(&mut m, way, &art::tex::lighter(a));
            let (was, rust, c) = (debug(&mut m, way, put), debug(&mut m, way, want), debug(&mut m, way, out));
            assert!(rust == c, "{file} {}", a.name);
            assert!(was == { let p = of(&mut m, way, a); debug(&mut m, way, p) }, "what it was made from is as it was");
            n += 1;
            other += usize::from(was != rust);
        }
    };
    one("made", made);
    for f in std::fs::read_dir("recipes").unwrap() { let f = f.unwrap().path(); if f.extension().is_some_and(|e| e == "star") { one(&f.display().to_string(), &std::fs::read_to_string(&f).unwrap()) } }
    println!("{n} assets made plainer the same, {other} of them changed by it");
    assert!(other > 5);
}

#[test]
#[ignore = "a reading of time"]
fn speed() {
    let l = mats::Look::default();
    let c = look(&l);
    let mut least = [f64::MAX; 2];
    for _ in 0..60 {
        let at = std::time::Instant::now();
        for n in mats::NAMES { std::hint::black_box(mats::made(n, &l)); }
        least[0] = at.elapsed().as_secs_f64().min(least[0]);
        let at = std::time::Instant::now();
        for n in mats::NAMES { let (mut m, mut out) = (CMem::new(), L::default()); unsafe { mats_made(&mut *m, t(n), &c, &mut out) }; }
        least[1] = at.elapsed().as_secs_f64().min(least[1]);
    }
    println!("a material, the least of 60: Rust {:.1} us, C {:.1} us", least[0] * 1e6 / 62., least[1] * 1e6 / 62.);
    let _: Option<*const c_void> = None;
}
