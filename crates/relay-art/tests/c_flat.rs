//! Flat outlines in C (`c/flat`) beside manifold-rust's `CrossSection` and clipper2-rust under it: on every outline the repository's recipes,
//! fonts and drawings make, and on made up ones, bit for bit, the order of loops and points with it. `c/against.sh flat`; how long each
//! takes: `c/against.sh flat speed --ignored --nocapture`. MORE=<n>: n times as many made up ones, and others: SEED=<n>.
// extern: clipper2_rust

#[path = "c_solid/both.rs"]
#[allow(dead_code)]
mod solids;
#[path = "c_model/both.rs"]
#[allow(dead_code)]
mod both;
#[path = "c_solid/sculpted.rs"]
#[allow(dead_code)]
mod sculpted;

use both::{Flats, Flatwork, FLAT};
use clipper2_rust as c2;
use rayon::prelude::*;
use relay_art::model::Op;
use relay_art::recipe::{Recipe, Shape, Solid};
use solids::{CMesh, List, Mem, Rng, Why};
use std::collections::BTreeMap;
use std::ffi::c_void;
use std::sync::Mutex;

type Loops = Vec<Vec<[f64; 2]>>;
extern "C" { fn flat_work(threads: u32) -> Flatwork; }

// ------------------------------------------------------------------ over and back
fn told(l: &Loops) -> (Vec<List<[f64; 2]>>, Flats) { let v: Vec<_> = l.iter().map(|l| List::of(l)).collect(); let f = List::of(&v); (v, f) }
fn back(f: Flats) -> Loops { f.get().iter().map(|l| l.get().to_vec()).collect() }
fn numbers(l: &Loops) -> usize { l.iter().map(|l| l.len() * 2).sum() }
fn same(a: &Loops, b: &Loops) -> bool { a.len() == b.len() && a.iter().zip(b).all(|(a, b)| a.len() == b.len() && a.iter().flatten().zip(b.iter().flatten()).all(|(x, y)| x.to_bits() == y.to_bits() || (x.is_nan() && y.is_nan()))) }
fn alike(a: &[Loops], b: &[Loops]) -> Result<usize, String> {
    if a.len() != b.len() { return Err(format!("{} and {} regions", a.len(), b.len())) }
    for (i, (a, b)) in a.iter().zip(b).enumerate() { if !same(a, b) {
        let n = |l: &Loops| l.iter().map(|l| l.len()).collect::<Vec<_>>();
        let at = a.iter().flatten().zip(b.iter().flatten()).position(|(x, y)| x != y);
        return Err(format!("region {i}: loops of {:?} and {:?}, point {at:?}: {:?} and {:?}", n(a), n(b), at.and_then(|k| a.iter().flatten().nth(k)), at.and_then(|k| b.iter().flatten().nth(k))))
    } }
    Ok(a.iter().map(numbers).sum())
}

// ------------------------------------------------------------------ the Rust's on loops as they are, which `CrossSection` takes only cleaned
fn paths(l: &Loops) -> c2::PathsD { l.iter().map(|l| l.iter().map(|p| c2::PointD::new(p[0], p[1])).collect()).collect() }
fn loops(p: &c2::PathsD) -> Loops { p.iter().map(|l| l.iter().map(|p| [p.x, p.y]).collect()).collect() }
fn area(l: &[[f64; 2]]) -> f64 { if l.len() < 3 { return 0. } let mut p = l[l.len() - 1]; let mut a = 0.; for q in l { a += (p[1] + q[1]) * (p[0] - q[0]); p = *q } a * 0.5 }
fn tree(a: &Loops) -> c2::PolyTreeD { let mut t = c2::PolyTreeD::new(); c2::boolean_op_tree_d(c2::ClipType::Union, c2::FillRule::Positive, &paths(a), &vec![], &mut t, 8); t }
fn one(p: &c2::PathD) -> Vec<[f64; 2]> { p.iter().map(|p| [p.x, p.y]).collect() }
fn r_clean(a: &Loops) -> Loops { loops(&c2::union_subjects_d(&paths(a), c2::FillRule::Positive, 8)) }
fn r_less(a: &Loops, b: &Loops) -> Loops { loops(&c2::difference_d(&paths(a), &paths(b), c2::FillRule::Positive, 8)) }
fn r_apart(a: &Loops) -> Vec<Loops> {
    fn go(t: &c2::PolyTreeD, n: usize, out: &mut Vec<Loops>) { for &o in t.nodes[n].children() { let mut l = vec![one(t.nodes[o].polygon())]; for &h in t.nodes[o].children() { go(t, h, out); l.push(one(t.nodes[h].polygon())) } out.push(l) } }
    if a.len() < 2 { return vec![a.clone()] }
    let mut o = vec![];
    go(&tree(a), 0, &mut o);
    o.reverse();
    o
}
fn r_plain(a: &Loops, near: f64) -> Loops {
    fn go(t: &c2::PolyTreeD, n: usize, out: &mut Loops) { for &c in t.nodes[n].children() { go(t, c, out); out.push(one(t.nodes[c].polygon())) } }
    let mut o = vec![];
    go(&tree(a), 0, &mut o);
    o.retain(|l| { let s = |k: usize| l.iter().fold(f64::NEG_INFINITY, |m, p| m.max(p[k])) - l.iter().fold(f64::INFINITY, |m, p| m.min(p[k])); area(l).abs() > s(0).max(s(1)) * near });
    loops(&c2::simplify_paths(&paths(&o), near, true))
}
fn r_grown(a: &Loops, by: f64, round: bool, miter: f64) -> Loops {
    let turned = |l: &Vec<[f64; 2]>| { let Some(mut p) = l.last().copied() else { return false }; let mut n = 0.; for q in l { let (x, y) = (q[0] - p[0], q[1] - p[1]); n += (x * x + y * y).sqrt(); p = *q } area(l) < -(n * 1e8f64.recip()) };
    if a.iter().all(turned) { return vec![] }
    if by == 0. { return a.clone() }
    let arc = if round { (manifold_rust::math::cos(std::f64::consts::PI / manifold_rust::types::Quality::get_circular_segments(by) as f64) - 1.) * -by.abs() } else { 0. };
    loops(&c2::inflate_paths_d(&paths(a), by, if round { c2::JoinType::Round } else { c2::JoinType::Miter }, c2::EndType::Polygon, if round { 2. } else { miter }, 8, arc))
}

// ------------------------------------------------------------------ the C's
fn c_flat(f: impl FnOnce(&Flatwork, *mut Mem) -> Flats) -> Loops { let mut m = Mem::new(); back(f(&unsafe { flat_work(1) }, &mut *m)) }
fn c_clean(a: &Loops) -> Loops { let a = told(a); c_flat(|w, m| (w.clean)(w.of, m, a.1)) }
fn c_less(a: &Loops, b: &Loops) -> Loops { let (a, b) = (told(a), told(b)); c_flat(|w, m| (w.less)(w.of, m, a.1, b.1)) }
fn c_plain(a: &Loops, near: f64) -> Loops { let a = told(a); c_flat(|w, m| (w.plain)(w.of, m, a.1, near)) }
fn c_grown(a: &Loops, by: f64, round: bool, miter: f64) -> Loops { let a = told(a); c_flat(|w, m| (w.grown)(w.of, m, a.1, by, round, miter)) }
fn c_apart(a: &Loops) -> Vec<Loops> { let a = told(a); let mut m = Mem::new(); let w = unsafe { flat_work(1) }; (w.apart)(w.of, &mut *m, a.1).get().iter().map(|f| back(*f)).collect() }

#[derive(Clone, Debug)]
enum Ask { Clean(Loops), Grown(Loops, f64, bool, f64), Plain(Loops, f64), Less(Loops, Loops), Apart(Loops) }
impl Ask {
    fn name(&self) -> &'static str { match self { Ask::Clean(_) => "clean", Ask::Grown(..) => "grown", Ask::Plain(..) => "plain", Ask::Less(..) => "less", Ask::Apart(_) => "apart" } }
    fn rust(&self) -> Vec<Loops> { match self { Ask::Clean(a) => vec![r_clean(a)], Ask::Grown(a, by, r, m) => vec![r_grown(a, *by, *r, *m)], Ask::Plain(a, n) => vec![r_plain(a, *n)], Ask::Less(a, b) => vec![r_less(a, b)], Ask::Apart(a) => r_apart(a) } }
    fn c(&self) -> Vec<Loops> { match self { Ask::Clean(a) => vec![c_clean(a)], Ask::Grown(a, by, r, m) => vec![c_grown(a, *by, *r, *m)], Ask::Plain(a, n) => vec![c_plain(a, *n)], Ask::Less(a, b) => vec![c_less(a, b)], Ask::Apart(a) => c_apart(a) } }
    /// Where the Rust falls the C answers with nothing.
    fn hold(&self) -> Result<usize, String> { match std::panic::catch_unwind(std::panic::AssertUnwindSafe(|| self.rust())) { Ok(r) => alike(&r, &self.c()), Err(_) => { FELL.fetch_add(1, std::sync::atomic::Ordering::Relaxed); if self.c().iter().all(|l| l.is_empty()) { Ok(0) } else { Err("the Rust fell and the C did not".into()) } } } }
    fn size(&self) -> usize { match self { Ask::Clean(a) | Ask::Apart(a) | Ask::Plain(a, _) | Ask::Grown(a, ..) => numbers(a), Ask::Less(a, b) => numbers(a) + numbers(b) } }
    /// The same with less in it.
    fn less(&self) -> Vec<Ask> {
        fn cut(a: &Loops) -> Vec<Loops> { let mut o = vec![]; for i in 0..a.len() { let mut b = a.clone(); b.remove(i); o.push(b) } for i in 0..a.len() { for k in 0..a[i].len() { let mut b = a.clone(); b[i].remove(k); o.push(b) } } o }
        match self { Ask::Clean(a) => cut(a).into_iter().map(Ask::Clean).collect(), Ask::Apart(a) => cut(a).into_iter().map(Ask::Apart).collect(), Ask::Plain(a, n) => cut(a).into_iter().map(|a| Ask::Plain(a, *n)).collect(), Ask::Grown(a, x, y, z) => cut(a).into_iter().map(|a| Ask::Grown(a, *x, *y, *z)).collect(),
            Ask::Less(a, b) => cut(a).into_iter().map(|a| Ask::Less(a, b.clone())).chain(cut(b).into_iter().map(|b| Ask::Less(a.clone(), b))).collect() }
    }
}
static FELL: std::sync::atomic::AtomicUsize = std::sync::atomic::AtomicUsize::new(0);

/// What was held against each other, by kind, and the smallest of what parts, made smaller still.
fn hold(all: Vec<(&str, Ask)>) {
    let done: Vec<_> = all.par_iter().map(|(from, a)| (*from, a, a.hold())).collect();
    let mut by: BTreeMap<String, (usize, usize)> = BTreeMap::new();
    let mut bad: BTreeMap<String, Vec<(&Ask, String)>> = BTreeMap::new();
    for (from, a, r) in done { let k = format!("{from}, {}", a.name()); match r { Ok(n) => { let e = by.entry(k).or_default(); *e = (e.0 + 1, e.1 + n) } Err(e) => bad.entry(k).or_default().push((a, e)) } }
    println!("{by:?}; the Rust fell {} times", FELL.load(std::sync::atomic::Ordering::Relaxed));
    for (k, l) in &mut bad {
        l.sort_by_key(|a| a.0.size());
        println!("== {k}: {} part; {}", l.len(), l[0].1.chars().take(500).collect::<String>());
        let mut a = l[0].0.clone();
        for _ in 0..60 { if a.size() > 400 { break } match a.less().into_iter().find(|a| a.hold().is_err()) { Some(b) => a = b, None => break } }
        println!("  {}\n  {}", a.hold().unwrap_err(), format!("{a:?}").chars().take(1500).collect::<String>());
    }
    assert!(bad.is_empty());
}

// ------------------------------------------------------------------ what the recipes make
static SEEN: Mutex<BTreeMap<&str, (usize, usize)>> = Mutex::new(BTreeMap::new());
static PARTS: Mutex<Vec<String>> = Mutex::new(vec![]);
static REAL: Mutex<Vec<Loops>> = Mutex::new(vec![]);
fn noted(what: &'static str, given: Flats, rust: &[Loops], c: Vec<Loops>) {
    match alike(rust, &c) { Ok(n) => { let mut s = SEEN.lock().unwrap(); let e = s.entry(what).or_default(); *e = (e.0 + 1, e.1 + n) } Err(e) => PARTS.lock().unwrap().push(format!("{what}: {e}")) }
    REAL.lock().unwrap().push(back(given));
}
extern "C" fn clean(o: *const c_void, m: *mut Mem, a: Flats) -> Flats { let r = (FLAT.clean)(o, m, a); noted("clean", a, &[back(r)], vec![c_clean(&back(a))]); r }
extern "C" fn grown(o: *const c_void, m: *mut Mem, a: Flats, by: f64, round: bool, miter: f64) -> Flats { let r = (FLAT.grown)(o, m, a, by, round, miter); noted("grown", a, &[back(r)], vec![c_grown(&back(a), by, round, miter)]); r }
extern "C" fn plain(o: *const c_void, m: *mut Mem, a: Flats, near: f64) -> Flats { let r = (FLAT.plain)(o, m, a, near); noted("plain", a, &[back(r)], vec![c_plain(&back(a), near)]); r }
extern "C" fn less(o: *const c_void, m: *mut Mem, a: Flats, b: Flats) -> Flats { let r = (FLAT.less)(o, m, a, b); noted("less", a, &[back(r)], vec![c_less(&back(a), &back(b))]); r }
extern "C" fn apart(o: *const c_void, m: *mut Mem, a: Flats) -> List<Flats> { let r = (FLAT.apart)(o, m, a); noted("apart", a, &r.get().iter().map(|f| back(*f)).collect::<Vec<_>>(), c_apart(&back(a))); r }
extern "C" fn slices(o: *const c_void, m: *mut Mem, mesh: *const CMesh, at: *const f64, n: usize, out: *mut Flats) -> Why {
    let r = (FLAT.slices)(o, m, mesh, at, n, out);
    let mut own = Mem::new();
    let mut c = vec![List { p: std::ptr::null_mut(), n: 0, cap: 0 }; n];
    let w = unsafe { flat_work(4) };
    let why = (w.slices)(w.of, &mut *own, mesh, at, n, c.as_mut_ptr());
    if solids::said(r) != solids::said(why) { PARTS.lock().unwrap().push(format!("slices: {:?} and {:?}", solids::said(r), solids::said(why))) }
    else if r.is_null() { for i in 0..n { let x = unsafe { *out.add(i) }; noted("slices", x, &[back(x)], vec![back(c[i])]) } }
    else { noted("slices refused", List { p: std::ptr::null_mut(), n: 0, cap: 0 }, &[], vec![]) }
    r
}
static BOTH: Flatwork = Flatwork { of: std::ptr::null(), clean, grown, plain, less, apart, slices };
fn told_parts(what: &str) {
    let bad = PARTS.lock().unwrap();
    println!("{what}: {:?}", SEEN.lock().unwrap());
    bad.iter().take(8).for_each(|b| println!("  {}", b.chars().take(600).collect::<String>()));
    assert!(bad.is_empty(), "{} part", bad.len());
}

fn recipes() -> Vec<std::sync::Arc<Recipe>> {
    let e = relay_art::engine::Engine::default();
    let mut files: Vec<_> = std::fs::read_dir("recipes").unwrap().map(|f| f.unwrap().path()).filter(|p| p.extension().is_some_and(|x| x == "star")).collect();
    files.sort();
    files.into_iter().filter_map(|p| e.recipe(p.file_name().unwrap().to_str().unwrap(), &std::fs::read_to_string(&p).unwrap()).ok()).collect()
}
fn every<'a>(s: &'a Shape, out: &mut Vec<&'a Shape>) { for b in solids::below(s) { every(b, out) } out.push(s) }
extern "C" { fn letter_written(mem: *mut Mem, t: *const std::ffi::c_char, size: f64, font: *const std::ffi::c_char, spacing: f64, align: f64, wide: f64, fonts: *const both::Fonts, flat: *const Flatwork, out: *mut List<both::CLetter>) -> Why; }
/// Letters as they are drawn, before anything is done to them, at a size.
fn letters() -> Vec<Loops> {
    let fonts = both::Fonts::new(std::fs::read("assets/fonts/serif.ttf").unwrap(), std::fs::read("assets/fonts/sans.ttf").unwrap());
    (32u32..0x2100).chain(0x16A0..0x16E0).filter_map(char::from_u32).flat_map(|c| ["serif", "sans", "runes"].map(|f| (c.to_string(), f))).chain([("The Prancing Pony".into(), "serif"), ("&@%$ fi Öl ÅØ".into(), "sans"), ("thing, nothing".into(), "runes")]).enumerate().filter_map(|(i, (t, f))| {
        let (ct, cf) = (std::ffi::CString::new(t).unwrap(), std::ffi::CString::new(f).unwrap());
        let mut m = Mem::new();
        let mut out = List { p: std::ptr::null_mut(), n: 0, cap: 0 };
        let size = [0.1, 1., 0.013, 7.3][i % 4];
        let why = unsafe { letter_written(&mut *m, ct.as_ptr(), size, cf.as_ptr(), 1., 0., 0.12, &fonts, &BOTH, &mut out) };
        why.is_null().then(|| out.get().iter().flat_map(|l| std::iter::once(l.outer.get().to_vec()).chain(back(l.holes))).collect())
    }).collect()
}
fn drawn() -> Vec<Loops> {
    (0..1500u32).filter_map(|i| {
        let mut g = Rng(i * 2 + 1);
        let mut d = String::from("M0 0");
        for _ in 0..2 + g.next() % 9 {
            let c = b"MmLlHhVvCcSsQqTtAaZz"[g.next() as usize % 20] as char;
            d.push(c);
            let n = match c.to_ascii_uppercase() { 'M' | 'L' | 'T' => 2, 'H' | 'V' => 1, 'C' => 6, 'S' | 'Q' => 4, 'A' => 7, _ => 0 };
            for k in 0..n { if c.to_ascii_uppercase() == 'A' && (k == 3 || k == 4) { d += [" 0", " 1"][g.next() as usize % 2] } else { d += &format!(" {:.*}", g.next() as usize % 5, g.f() * 18. - 9.) } }
        }
        relay_art::model::text::svg(&d, (i % 2 == 0).then_some(0.3)).ok()
    }).collect()
}

#[test]
fn what_is_made() {
    std::panic::set_hook(Box::new(|_| {}));
    both::FLAT_BY.set(&BOTH).ok().unwrap();
    let r = recipes();
    let mut ops: Vec<&Op> = vec![];
    let mut seen = std::collections::HashSet::new();
    let mut sheets: Vec<Loops> = vec![];
    for a in r.iter().flat_map(|r| &r.assets) { for p in &a.parts {
        let mut all = vec![];
        every(&p.shape, &mut all);
        for s in all { match s {
            Shape::Sheet { outer, holes, .. } => sheets.push(std::iter::once(outer.clone()).chain(holes.iter().cloned()).collect()),
            Shape::Solid(x) => if let Solid::Model(o) = &**x { if matches!(&**o, Op::Studs(_) | Op::Panel(_) | Op::Grooves(_) | Op::Greeble(_)) && seen.insert(format!("{o:?}")) { ops.push(o) } },
            _ => {}
        } }
    } }
    println!("{} steps, {} sheets", ops.len(), sheets.len());
    let none = relay_art::solid::Files::default();
    let bad: Vec<String> = ops.par_iter().enumerate().filter_map(|(i, o)| std::panic::catch_unwind(std::panic::AssertUnwindSafe(|| both::hold(o, &none, [1, 8][i % 2]))).unwrap_or(Ok(0)).err()).collect();
    assert!(bad.is_empty(), "{:?}", &bad[..1]);
    let made: Vec<Op> = (0..1200u32).map(|i| step(&mut Rng(i * 2 + 9), i % 4)).collect();
    made.par_iter().for_each(|o| { let _ = std::panic::catch_unwind(std::panic::AssertUnwindSafe(|| both::hold(o, &none, 1))); });
    let written = letters();
    told_parts("handed over");
    let mut real = REAL.lock().unwrap().clone();
    real.retain(|l| !l.is_empty());
    let mut had = std::collections::HashSet::new();
    real.retain(|l| had.insert(format!("{l:?}")));
    real.truncate(6000);
    println!("{} outlines handed over, {} letters", real.len(), written.len());
    let mut all = vec![];
    for (from, l) in [("steps", real), ("letters", written), ("drawn", drawn()), ("sheets", sheets)] { for i in 0..l.len() { asked(from, &l[i], &l[(i + 1) % l.len()], i as u32, &mut all) } }
    hold(all);
}
/// Everything that may be asked of an outline, as it is and cleaned.
fn asked<'a>(from: &'a str, a: &Loops, b: &Loops, i: u32, all: &mut Vec<(&'a str, Ask)>) {
    let mut g = Rng(i * 2 + 77);
    let size = a.iter().flatten().flatten().filter(|x| x.is_finite()).fold(0f64, |m, x| m.max(x.abs()));
    let tidy = std::panic::catch_unwind(|| r_clean(a)).unwrap_or_default();
    all.push((from, Ask::Clean(a.clone())));
    for l in [a, &tidy] {
        let by = size * [0.001, 0.01, 0.05, 0.3, 1e-6, 1.5][g.next() as usize % 6] * (0.5 + g.f() as f64);
        for by in [by, -by] { for round in [true, false] { all.push((from, Ask::Grown(l.clone(), by, round, [2., 3., 4., 1., 0.5, 30.][g.next() as usize % 6]))) } }
        all.push((from, Ask::Plain(l.clone(), size * [1e-6, 1e-4, 1e-3, 0.01, 0.1, 0.][g.next() as usize % 6])));
        all.push((from, Ask::Less(l.clone(), b.clone())));
        all.push((from, Ask::Apart(l.clone())));
    }
    let edge = r_grown_quiet(&tidy, size * -0.02);
    all.push((from, Ask::Less(tidy.clone(), edge.clone())));
    let both: Loops = tidy.iter().cloned().chain(b.iter().cloned()).chain(edge.iter().map(|l| l.iter().rev().copied().collect())).collect();
    all.push((from, Ask::Apart(both.clone())));
    all.push((from, Ask::Clean(both)));
}
fn r_grown_quiet(a: &Loops, by: f64) -> Loops { std::panic::catch_unwind(|| r_grown(a, by, false, 3.)).unwrap_or_default() }

// ------------------------------------------------------------------ made up
fn r(g: &mut Rng, a: f64, b: f64) -> f64 { a + (b - a) * g.f() as f64 }
fn chance(g: &mut Rng, n: u32) -> bool { g.next() % n == 0 }
fn made(g: &mut Rng) -> Loops {
    let grid = [0., 0., 1., 0.25, 0.1, 1. / 134217728., 3. / 134217728., 1e-8][g.next() as usize % 8];
    let wide = [1., 1., 10., 3., 0.01, 40.][g.next() as usize % 6] * if grid > 0. && grid < 1e-3 { grid } else { 1. };
    let snap = |x: f64| if grid > 0. { (x / grid).round() * grid } else { x };
    let kind = g.next() % 9;
    let mut o: Loops = vec![];
    for i in 0..1 + g.next() % [2, 5, 14, 40][g.next() as usize % 4] {
        let (cx, cy, s) = (r(g, -wide, wide), r(g, -wide, wide), wide * r(g, 0.05, 1.));
        let n = 3 + g.next() % [3, 9, 30, 90][g.next() as usize % 4];
        let mut l: Vec<[f64; 2]> = match kind {
            0 => (0..n).map(|_| [cx + r(g, -s, s), cy + r(g, -s, s)]).collect(),                                                     // crossing itself
            1 => { let k = r(g, 0.3, 1.); (0..n).map(|j| { let a = j as f64 / n as f64 * std::f64::consts::TAU; let q = if j % 2 == 0 { s } else { s * k }; [cx + q * a.cos(), cy + q * a.sin()] }).collect() }
            2 => { let q = wide * (1. - i as f64 * 0.04).max(0.02); let mut l = vec![[-q, -q], [q, -q], [q, q], [-q, q]]; if i % 2 == 1 { l.reverse() } l }      // nested
            3 => { let (a, b) = (cx.round(), cy.round()); vec![[a, b], [a + 1., b], [a + 1., b + 1.], [a, b + 1.]] }                 // touching
            4 => { let (w, h) = (r(g, -s, s), r(g, -s, s)); vec![[cx, cy], [cx + w, cy], [cx + w, cy + h], [cx, cy + h]] }
            5 => { let mut x = 0; (0..n * 2).map(|j| { if j % 2 == 0 { x = (g.next() % 6) as i32 } [x as f64, ((j / 2) % 5) as f64] }).collect() }      // level and upright
            6 => { let q = s * (1. - 0.1 * i as f64); (0..n).map(|j| { let a = j as f64 / n as f64 * std::f64::consts::TAU * if i % 2 == 1 { -1. } else { 1. }; [q * a.cos(), q * a.sin()] }).collect() }
            7 => { let a = r(g, 0., 7.); let (c, d) = (a.cos() * s, a.sin() * s); vec![[cx - c, cy - d], [cx + c, cy + d], [cx + c + 1e-7 * r(g, -1., 1.), cy + d + r(g, 0., 1e-6)], [cx - c, cy - d + r(g, 0., 3e-8)]] }      // thin
            _ => { let t = r(g, 1., 3.); (0..n).map(|j| { let a = j as f64 / n as f64 * std::f64::consts::TAU; [cx + s * a.cos(), cy + s * (a * t.round()).sin()] }).collect() }
        };
        for p in &mut l { *p = [snap(p[0]), snap(p[1])] }
        if chance(g, 5) { let k = g.next() as usize % l.len(); let p = l[k]; for _ in 0..1 + g.next() % 3 { l.insert(k, p) } }
        if chance(g, 6) { let k = g.next() as usize % l.len(); let (p, q) = (l[k], l[(k + 1) % l.len()]); l.insert(k + 1, [(p[0] + q[0]) / 2., (p[1] + q[1]) / 2.]) }
        if chance(g, 7) { let k = g.next() as usize % l.len(); let p = l[(k + l.len() - 1) % l.len()]; l.insert(k + 1, p) }                    // back on itself
        if chance(g, 4) { l.reverse() }
        if chance(g, 25) { l.truncate(g.next() as usize % 4) }
        if chance(g, 9) { o.push(l.clone()) }
        o.push(l);
        if chance(g, 9) && !o.is_empty() { let k = g.next() as usize % o.len(); let mut c = o[k].clone(); c.iter_mut().for_each(|p| p[0] = snap(p[0] + [0., 1e-8, 0.1, 1.][i as usize % 4])); o.push(c) }
    }
    if chance(g, 6) { let k = 10f64.powi(g.next() as i32 % 20 - 9); o.iter_mut().flatten().flatten().for_each(|x| *x *= k) }
    if chance(g, 8) { let k = [1e3, 1e6, 1e8, 1e9, 1.7e10][g.next() as usize % 5]; o.iter_mut().flatten().for_each(|p| p[0] += k) }
    if chance(g, 40) { let n = o.len(); let l = &mut o[g.next() as usize % n]; if !l.is_empty() { let k = g.next() as usize % l.len(); l[k][g.next() as usize % 2] = [f64::NAN, f64::INFINITY, f64::NEG_INFINITY, 1e300, -1e18, 1.717986918e10, -0., 5e-324][g.next() as usize % 8] } }
    o
}
fn told_number(name: &str, or: usize) -> usize { std::env::var(name).ok().and_then(|s| s.parse().ok()).unwrap_or(or) }
#[test]
fn made_up() {
    std::panic::set_hook(Box::new(|_| {}));
    let (more, seed) = (told_number("MORE", 1), told_number("SEED", 0));
    for part in 0..more {
        let mut all = vec![("empty", Ask::Clean(vec![])), ("empty", Ask::Apart(vec![])), ("empty", Ask::Plain(vec![], 0.1)), ("empty", Ask::Grown(vec![], 0.1, true, 2.)), ("empty", Ask::Less(vec![], vec![])), ("empty", Ask::Apart(vec![vec![]])), ("empty", Ask::Clean(vec![vec![], vec![[1., 2.]]])), ("empty", Ask::Grown(vec![vec![[1., 2.]]], 0.1, true, 2.)), ("empty", Ask::Grown(vec![vec![[1., 2.]]], 0.1, false, 2.)), ("empty", Ask::Grown(vec![vec![], vec![]], 0., false, 2.))];
        let more: Vec<_> = (0..4000u32).into_par_iter().flat_map_iter(|i| {
            let mut g = Rng((i + 4000 * (part + seed * 1000) as u32) * 2 + 1);
            let (a, b) = (made(&mut g), made(&mut g));
            let mut l = vec![];
            asked("made up", &a, &b, i, &mut l);
            let odd = [f64::NAN, f64::INFINITY, -f64::INFINITY, 0., -0., 1e-9, -4e-9, 1e10, -1e10, 1e300, 1.5e10][i as usize % 11];
            l.push(("made up", Ask::Grown(a.clone(), odd, i % 2 == 0, [f64::NAN, 1e9, -1., 2.][i as usize % 4])));
            l.push(("made up", Ask::Plain(a, odd)));
            l
        }).collect();
        all.extend(more);
        hold(all);
    }
}

fn body(g: &mut Rng) -> Shape {
    match g.next() % 5 {
        0 => Shape::Box { size: [r(g, 0.2, 2.), r(g, 0.2, 2.), r(g, 0.2, 2.)], bev: if chance(g, 2) { 0. } else { r(g, 0.001, 0.09) }, seg: 1 + g.next() % 3 },
        1 => { let n = 2 + g.next() % 6; let mut prof: Vec<[f64; 2]> = (0..n).map(|i| [r(g, 0.2, 1.), i as f64 * 0.3]).collect(); prof.insert(0, [0., 0.]); prof.push([0., n as f64 * 0.3 - 0.3]); Shape::Lathe { prof, seg: 3 + g.next() % 60, rim: vec![], inside: false } }
        2 => { let m = solids::mesh::sphere(3 + g.next() % 12, 0.7).triangulate(); Shape::Mesh { positions: m.positions.to_vec(), tris: m.tris().collect(), uvs: None } }
        3 => { let m = solids::mesh::soup(1 + g.next() as usize % 40, g.next(), 0.5); Shape::Mesh { positions: m.positions.to_vec(), tris: m.tris().collect(), uvs: None } }
        _ => Shape::Tube { pts: (0..6).map(|i| { let a = i as f64 * 0.9; [a.cos(), a * 0.3, a.sin()] }).collect(), radii: vec![r(g, 0.05, 0.3)], seg: 4 + g.next() % 14, cap: true, closed: false },
    }
}
/// The steps that are made with flat outlines, on made up bodies.
fn step(g: &mut Rng, kind: u32) -> Op {
    use relay_art::model::{form, place};
    let side = if chance(g, 6) { place::Side::Way(relay_mesh::math::unit([g.f() - 0.5, g.f() - 0.5, 1.])) } else { place::Side::named(place::Side::NAMES[g.next() as usize % place::Side::NAMES.len()]).unwrap() };
    let within = chance(g, 4).then(|| [[-9., -9., -9.], [r(g, 0., 2.), 9., r(g, 0., 2.)]]);
    match kind {
        0 => Op::Studs(place::Studs { of: body(g), on: body(g), side, every: r(g, 0.05, 0.4), inset: r(g, 0., 0.1), fill: chance(g, 3), corners: chance(g, 4), within }),
        1 => Op::Panel(form::Panel { of: body(g), side, inset: if chance(g, 4) { 0. } else { r(g, 0.01, 0.2) }, deep: r(g, -0.1, 0.1), bev: if chance(g, 2) { 0. } else { r(g, 0.001, 0.02) }, within }),
        2 => Op::Grooves(form::Grooves { of: body(g), axis: (g.next() % 3) as u8, at: if chance(g, 3) { (0..1 + g.next() % 3).map(|_| r(g, -1., 1.)).collect() } else { vec![] }, every: (!chance(g, 3)).then(|| r(g, 0.05, 1.)), w: r(g, 0.005, 0.03), deep: r(g, 0.002, 0.03) }),
        _ => Op::Greeble(form::Greeble { on: body(g), side, size: r(g, 0.05, 0.4), high: r(g, 0.01, 0.1), inset: r(g, 0., 0.05), share: r(g, 0.4, 1.), seed: g.next() as u64, within }),
    }
}
/// Many small outlines of a few steps of the grid, and large ones whose points lie a few steps apart: what is only a matter of rounding.
fn close(g: &mut Rng) -> Loops {
    let (step, wide) = (if chance(g, 5) { 1e-8 } else { 1. / 134217728. }, [4, 9, 30, 100, 1000][g.next() as usize % 5]);
    let far: Vec<[i64; 2]> = (0..1 + g.next() % 4).map(|_| { let k = [1i64, 3000, 1 << 24, 1 << 38, 1 << 50][g.next() as usize % 5]; [(g.next() as i64 % 2001 - 1000) * k, (g.next() as i64 % 2001 - 1000) * k] }).collect();
    let spread = chance(g, 2);
    (0..1 + g.next() % 4).map(|_| { let mut at = far[g.next() as usize % far.len()]; (0..3 + g.next() % [2, 6, 24][g.next() as usize % 3]).map(|_| { if spread { at = far[g.next() as usize % far.len()] } [(at[0] + g.next() as i64 % wide) as f64 * step, (at[1] + g.next() as i64 % wide) as f64 * step] }).collect() }).collect()
}
#[test]
fn close_by() {
    std::panic::set_hook(Box::new(|_| {}));
    let seed = told_number("SEED", 0) as u32;
    for part in 0..told_number("MORE", 1) as u32 {
        hold((0..60_000u32).into_par_iter().flat_map_iter(|i| {
            let mut g = Rng((i + 60_000 * (part + seed * 100)) * 2 + 3);
            let (a, b) = (close(&mut g), close(&mut g));
            let by = r(&mut g, -300., 300.) * 1e-8;
            [Ask::Clean(a.clone()), Ask::Apart(a.clone()), Ask::Less(a.clone(), b.clone()), Ask::Plain(b, by.abs() / 9.), Ask::Grown(a, by, i % 2 == 0, 2.)].map(|a| ("close", a))
        }).collect());
    }
}

/// Bodies cut level, at heights between and just at their points.
#[test]
fn bodies() {
    let n = 400 * told_number("MORE", 1) as u32;
    (0..n).into_par_iter().for_each(|i| {
        let mut g = Rng(i * 2 + 5);
        let Ok(mut m) = relay_art::shapes::shape_mesh(&body(&mut g), &Default::default()) else { return };
        if i % 3 == 0 { m.transform(&solids::turned(&mut g)) }
        let mut at: Vec<f64> = (0..4).map(|_| r(&mut g, -1., 1.)).collect();
        for _ in 0..4 { at.push(m.positions[g.next() as usize % m.positions.len()][2] as f64) }
        at.extend([0., f64::NAN, f64::INFINITY, 0.5]);
        let c = solids::give(&m);
        let mut mem = Mem::new();
        let mut out = vec![List { p: std::ptr::null_mut(), n: 0, cap: 0 }; at.len()];
        slices(std::ptr::null(), &mut *mem, &c.m, at.as_ptr(), at.len(), out.as_mut_ptr());
    });
    told_parts("bodies");
}

#[test]
#[ignore = "a measurement"]
fn speed() {
    let best = |n: usize, f: &mut dyn FnMut()| (0..n).map(|_| { let t = std::time::Instant::now(); f(); t.elapsed().as_secs_f64() * 1e3 }).fold(f64::MAX, f64::min);
    let real = letters();
    let ring = |n: usize, k: f64| -> Vec<[f64; 2]> { (0..n).map(|j| { let a = j as f64 / n as f64 * std::f64::consts::TAU; let q = k * (1. + 0.1 * (a * 40.).sin()); [q * a.cos(), q * a.sin()] }).collect() };
    let many: Loops = (0..900).map(|i| (0..24).map(|j| { let a = j as f64 / 24. * std::f64::consts::TAU; [(i % 30) as f64 + 0.7 * a.cos(), (i / 30) as f64 + 0.7 * a.sin()] }).collect()).collect();
    let holes: Loops = std::iter::once(ring(4000, 40.)).chain((0..900).map(|i| (0..24).map(|j| { let a = j as f64 / -24. * std::f64::consts::TAU; [(i % 30) as f64 - 15. + 0.4 * a.cos(), (i / 30) as f64 - 15. + 0.4 * a.sin()] }).collect())).collect();
    let rough: Loops = (0..40).map(|i| { let mut g = Rng(i * 2 + 1); (0..60).map(|_| [r(&mut g, -9., 9.), r(&mut g, -9., 9.)]).collect() }).collect();
    for (name, l) in [("letters", real), ("two rings of 20000", vec![vec![ring(20000, 1.), ring(20000, 1.05)]]), ("900 discs", vec![many]), ("900 holes", vec![holes]), ("crossing", vec![rough])] {
        for kind in 0..5 {
            let all: Vec<Ask> = l.iter().map(|a| match kind { 0 => Ask::Clean(a.clone()), 1 => Ask::Grown(a.clone(), 0.01, true, 2.), 2 => Ask::Plain(a.clone(), 1e-4), 3 => Ask::Less(a.clone(), r_grown(a, -0.01, false, 3.)), _ => Ask::Apart(a.clone()) }).collect();
            let times = if l.len() > 1 { 5 } else { 9 };
            let r = best(times, &mut || for a in &all { std::hint::black_box(a.rust()); });
            let c = best(times, &mut || for a in &all { std::hint::black_box(a.c()); });
            println!("{name}, {}: Rust {r:.2} ms, C {c:.2} ms, {:.0} %", all[0].name(), c / r * 100.);
        }
    }
    let m = solids::mesh::sphere(120, 0.7).triangulate();
    let c = solids::give(&m);
    let at: Vec<f64> = (0..60).map(|i| -0.69 + i as f64 * 0.023).collect();
    let run = |f: &Flatwork| { let mut mem = Mem::new(); let mut out = vec![List { p: std::ptr::null_mut(), n: 0, cap: 0 }; at.len()]; (f.slices)(f.of, &mut *mem, &c.m, at.as_ptr(), at.len(), out.as_mut_ptr()); };
    let r = best(3, &mut || run(&FLAT));
    for threads in [1, 8] { let w = unsafe { flat_work(threads) }; let c = best(3, &mut || run(&w)); println!("slices, {} faces, {threads} threads: Rust {r:.1} ms, C {c:.1} ms, {:.0} %", m.faces(), c / r * 100.); }
}
