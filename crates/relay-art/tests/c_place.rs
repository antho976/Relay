//! `c/place` beside `src/place`: a place worked out, the repository's and made-up ones. What a recipe says of one, and what lies in it by
//! itself, is held in tests/c_recipe.rs. N=, SEED= as in the other parts' tests.

#[path = "c_solid/both.rs"]
#[allow(dead_code)]
mod solids;
#[path = "c_solid/sculpted.rs"]
#[allow(dead_code)]
mod sculpted;
#[path = "c_world/both.rs"]
#[allow(dead_code)]
mod both;
#[path = "c_recipe/made_place.rs"]
mod made_place;
#[path = "c_place/more.rs"]
mod more;
use both::Text;
use relay_art::engine::{Built, Engine};
use relay_art::render::sky::SkyAsk;
use relay_art::{Recipe, RecipeError};
use solids::{put, CMesh, List, Mem};
use std::collections::HashMap;
use std::ffi::{c_char, c_void, CString};
use std::sync::Arc;

#[repr(C)] struct May { is: bool, x: f32 }
#[repr(C)] struct May3 { is: bool, at: [f32; 3] }
#[repr(C)] struct CAir { far: f32, mist: f32, thick: f32, level: May, flat: f32, uneven: f32, billows: May, color: May3, rays: f32 }
#[repr(C)] struct CSky { kind: *const c_char, sun: [f32; 2], clouds: f32, size: f32, high: May, seed: u32, wind: f32, warm: f32, power: f32, stars: f32, hazy: f32, aired: bool, air: CAir, ranges: f32, hold: bool, ahead: f32 }
#[repr(C)] struct CBuilt { mesh: *const CMesh, mats: List<Text>, lo: [f32; 3], hi: [f32; 3] }
#[repr(C)] struct CNeeds { of: *mut c_void, built: extern "C" fn(*mut c_void, Text, *mut CBuilt) -> bool, sky: *const CSky, world: *const both::Needs, threads: u32 }
#[repr(C)] struct CSpan { file: Text, line: u32, col: u32 }
#[repr(C)] struct CJson { kind: u8, log: u8, n: usize, p: *const c_void }
#[repr(C)] struct CPlaced { mesh: Text, at: [f64; 3], rot: [f64; 3], kind: Text, props: CJson, span: CSpan }
#[repr(C)] #[derive(Clone, Copy)] struct CTwin { xf: [[f32; 4]; 3], tint: [u8; 4] }
#[repr(C)] struct CStrewn { mesh: Text, twins: List<CTwin> }
#[repr(C)] struct CSpray { at: [f32; 3], r: f32, much: f32 }
#[repr(C)] struct CTwo { is: bool, v: [f32; 2] }
#[repr(C)] struct CLaid { placed: List<CPlaced>, strewn: List<CStrewn>, seen: bool, eye: [f64; 3], look: [f64; 3], lens: f64, said: List<Text>, spray: List<CSpray>, sun: CTwo, open: CTwo }
#[repr(C)] struct CWrong { at: CSpan, message: Text, fix: Text }
extern "C" {
    fn recipe_read(m: *mut Mem, way: *const both::Way, from: Text, out: *mut c_void) -> bool;
    fn recipe_way_RRecipe() -> *const both::Way;
    fn place_lay(m: *mut Mem, r: *const c_void, needs: *const CNeeds, out: *mut CLaid, wrong: *mut CWrong) -> bool;
    fn place_torn(m: *mut Mem, of: *const CMesh) -> f64;
}
fn s<'a>(t: &Text) -> &'a str { if t.n == 0 { "" } else { unsafe { std::str::from_utf8(std::slice::from_raw_parts(t.p.cast(), t.n)).unwrap() } } }
fn l<T>(l: &List<T>) -> &[T] { if l.n == 0 { &[] } else { unsafe { std::slice::from_raw_parts(l.p, l.n) } } }
fn span(a: &CSpan) -> String { format!("{}:{}:{}", s(&a.file), a.line, a.col) }
fn span_of(a: &relay_art::Span) -> String { format!("{}:{}:{}", a.file, a.line, a.col) }

type Have = HashMap<String, (CMesh, Vec<Text>, [f32; 3], [f32; 3])>;
extern "C" fn built(of: *mut c_void, name: Text, out: *mut CBuilt) -> bool {
    let of = unsafe { &*of.cast::<Have>() };
    let Some((m, mats, lo, hi)) = of.get(s(&name)) else { return false };
    unsafe { out.write(CBuilt { mesh: m, mats: List { p: mats.as_ptr().cast_mut(), n: mats.len(), cap: 0 }, lo: *lo, hi: *hi }) };
    true
}
fn sky_of(a: &SkyAsk) -> CSky {
    let may = |x: Option<f32>| May { is: x.is_some(), x: x.unwrap_or(0.) };
    let air = a.air.as_ref().map_or(CAir { far: 0., mist: 0., thick: 0., level: may(None), flat: 0., uneven: 0., billows: may(None), color: May3 { is: false, at: [0.; 3] }, rays: 0. }, |x| CAir { far: x.far, mist: x.mist, thick: x.thick, level: may(x.level), flat: x.flat, uneven: x.uneven, billows: may(x.billows), color: May3 { is: x.color.is_some(), at: x.color.unwrap_or([0.; 3]) }, rays: x.rays });
    CSky { kind: Box::leak(Box::new(CString::new(a.kind.to_string()).unwrap())).as_ptr(), sun: a.sun, clouds: a.clouds, size: a.size, high: may(a.high), seed: a.seed, wind: a.wind, warm: a.warm, power: a.power, stars: a.stars, hazy: a.hazy, aired: a.air.is_some(), air, ranges: a.ranges, hold: a.hold, ahead: a.ahead }
}
/// Numbers and texts one after another, each side's.
#[derive(Default)]
struct Row(Vec<String>);
impl Row {
    fn text(&mut self, w: &str, t: impl AsRef<str>) { self.0.push(format!("{w} {}", t.as_ref())) }
    fn d(&mut self, w: &str, x: &[f64]) { self.0.push(format!("{w} {x:?} {:x?}", x.iter().map(|x| x.to_bits()).collect::<Vec<_>>())) }
    fn f(&mut self, w: &str, x: &[f32]) { self.0.push(format!("{w} {x:?} {:x?}", x.iter().map(|x| x.to_bits()).collect::<Vec<_>>())) }
}
fn rust_said(r: &Result<relay_art::place::Laid, RecipeError>) -> Row {
    let mut o = Row::default();
    match r {
        Err(e) => { o.text("wrong", format!("{} | {} | {}", span_of(&e.at), e.message, e.fix.clone().unwrap_or_default())) }
        Ok(x) => {
            x.said.iter().for_each(|v| o.text("said", v.to_string()));
            for p in &x.placed { o.text("placed", format!("{} {} {}", p.mesh, p.kind, span_of(&p.span))); o.d("at", &p.at); o.d("rot", &p.rot) }
            if let Some((a, b, c)) = x.eye { o.d("eye", &a); o.d("look", &b); o.d("lens", &[c]) }
            for (at, r, much) in &x.spray { o.f("spray", &[at[0], at[1], at[2], *r, *much]) }
            for (w, v) in [("sun", x.sun), ("open", x.open)] { if let Some(v) = v { o.f(w, &v) } }
            for s in &x.strewn { o.text("strewn", format!("{} {}", s.mesh, s.twins.len())); for t in s.twins.iter() { o.f(&format!("twin {:?}", t.tint), t.xf.as_flattened()) } }
        }
    }
    o
}
fn c_said(ok: bool, x: &CLaid, e: &CWrong) -> Row {
    let mut o = Row::default();
    if !ok { o.text("wrong", format!("{} | {} | {}", span(&e.at), s(&e.message), s(&e.fix))); return o }
    l(&x.said).iter().for_each(|v| o.text("said", s(v)));
    for p in l(&x.placed) { o.text("placed", format!("{} {} {}", s(&p.mesh), s(&p.kind), span(&p.span))); o.d("at", &p.at); o.d("rot", &p.rot) }
    if x.seen { o.d("eye", &x.eye); o.d("look", &x.look); o.d("lens", &[x.lens]) }
    for p in l(&x.spray) { o.f("spray", &[p.at[0], p.at[1], p.at[2], p.r, p.much]) }
    for (w, v) in [("sun", &x.sun), ("open", &x.open)] { if v.is { o.f(w, &v.v) } }
    for t in l(&x.strewn) { o.text("strewn", format!("{} {}", s(&t.mesh), t.twins.n)); for t in l(&t.twins) { o.f(&format!("twin {:?}", t.tint), t.xf.as_flattened()) } }
    o
}
/// How many things were held against each other, and the seconds each took; none when the recipe is none.
fn hold(e: &Engine, name: &str, source: &str, threads: u32) -> Option<(usize, f64, f64, bool)> {
    let r: Arc<Recipe> = match e.recipe(&format!("{name}.star"), source) { Ok(r) => r, Err(x) => { if std::env::var("TOLD").is_ok() { println!("{name} is none: {}:{} {}", x.at.line, x.at.col, x.message) } return None } };
    let p = r.place.as_ref()?;
    let names: Vec<&String> = relay_art::place::asks(p).filter(|n| r.assets.iter().any(|a| a.name == **n)).collect();
    let have: HashMap<String, Arc<Built>> = match e.some(None, &r, &names) { Ok(h) => h, Err(x) => { println!("{name} is not built: {}", x.message); return None } };
    let t = std::time::Instant::now();
    let want = relay_art::place::lay(p, &r, &|n| have.get(n).cloned());
    let rust = t.elapsed().as_secs_f64();
    let mut mem = Mem::new();
    let mine: Have = have.iter().map(|(n, b)| {
        let mut m: CMesh = unsafe { std::mem::zeroed() };
        put(&mut *mem, &b.finished.mesh, &mut m);
        (n.clone(), (m, b.finished.mats.iter().map(|m| Text::of(m)).collect(), b.report.bbox_min, b.report.bbox_max))
    }).collect();
    // What is JSON in it is not read back: a sky is handed in, and the rest is only passed on.
    let mut bare = (*r).clone();
    (bare.renders, bare.placed) = Default::default();
    if let Some(p) = &mut bare.place { p.sky = None; for i in &mut p.items { if let relay_art::place::Item::Put(p) = i { p.props.clear() } } }
    let said = format!("{bare:?}");
    let mut room = vec![0u128; 4096];
    assert!(unsafe { recipe_read(&mut *mem, recipe_way_RRecipe(), Text::of(&said), room.as_mut_ptr().cast()) }, "{name}: the C cannot read it");
    let grown: Vec<_> = r.assets.iter().flat_map(|a| &a.parts).filter_map(|p| relay_art::world::grown(&p.shape).cloned()).collect();
    let sky = p.sky.as_ref().and_then(|s| SkyAsk::read(s).ok()).map(|a| sky_of(&a));
    let needs = CNeeds { of: (&raw const mine).cast_mut().cast(), built, sky: sky.as_ref().map_or(std::ptr::null(), |s| s), world: both::needs(&grown, threads), threads };
    let (mut out, mut wrong): (CLaid, CWrong) = unsafe { (std::mem::zeroed(), std::mem::zeroed()) };
    let t = std::time::Instant::now();
    let ok = unsafe { place_lay(&mut *mem, room.as_ptr().cast(), &needs, &mut out, &mut wrong) };
    let c = t.elapsed().as_secs_f64();
    let (a, b) = (rust_said(&want), c_said(ok, &out, &wrong));
    if std::env::var("TOLD").is_ok() { a.0.iter().filter(|l| l.starts_with("wrong") || l.starts_with("said")).for_each(|l| println!("{name} {l}")) }
    if a.0 != b.0 {
        let i = a.0.iter().zip(&b.0).position(|(a, b)| a != b).unwrap_or(a.0.len().min(b.0.len()));
        println!("== {name}: {} and {} things, first apart at {i}\n  Rust {}\n  C    {}\n{}", a.0.len(), b.0.len(), a.0.get(i).map_or("", |s| s), b.0.get(i).map_or("", |s| s), if std::env::var("SHOW").is_ok() { source } else { "" });
        return Some((usize::MAX, rust, c, ok));
    }
    Some((a.0.len(), rust, c, ok))
}
fn all(what: &str, of: Vec<(String, String)>) {
    let e = Engine::default();
    let (mut n, mut things, mut bad, mut told, mut none, mut rust, mut c) = (0, 0, 0, 0, 0, 0., 0.);
    let threads = std::env::var("THREADS").ok().and_then(|n| n.parse().ok()).unwrap_or(2);
    for (name, source) in &of {
        match hold(&e, name, source, threads) { None => none += 1, Some((usize::MAX, ..)) => bad += 1, Some((k, r, t, ok)) => { n += 1; things += k; rust += r; c += t; told += !ok as usize } }
    }
    println!("{what}: {n} the same ({told} of them refused in the same words), {things} things, {bad} apart, {none} no recipe; {rust:.2} s in Rust, {c:.2} s in C");
    assert!(bad == 0);
}
fn num(k: &str, or: u32) -> u32 { std::env::var(k).ok().and_then(|n| n.parse().ok()).unwrap_or(or) }

#[test]
fn recipes_lie_the_same() {
    let only = std::env::var("RECIPE").unwrap_or_default();
    all("recipes", ["brook", "dawn", "dusk", "street", "valley", "wood"].iter().filter(|n| n.contains(&only)).map(|n| (n.to_string(), std::fs::read_to_string(format!("recipes/{n}.star")).unwrap())).collect());
}
#[test]
fn made_up_places_lie_the_same() { let from = num("SEED", 0); all("made-up places", (from..from + num("N", 20)).map(|i| (format!("place{i}"), made_place::made_up_place(i))).collect()) }
#[test]
fn strewn_things_lie_the_same() { let from = num("SEED", 0); all("strewn", (from..from + num("N", 60)).map(|i| (format!("more{i}"), more::more(i))).collect()) }
#[test]
fn torn_leaves() {
    use relay_mesh::{Data, Domain, Mesh};
    let mut rng = both::Rng(77);
    for i in 0..300 {
        let n = 4 + rng.next() as usize % 40;
        let tris: Vec<[u32; 3]> = (0..rng.next() as usize % 90).map(|_| [0; 3].map(|_| rng.next() % n as u32)).collect();
        let mut m = Mesh::from_triangles((0..n).map(|k| [k as f32, 0., 1.]).collect(), &tris);
        if i % 7 > 0 { m.set_layer(relay_art::model::WIND, Domain::Point, Data::F32(Arc::new(vec![0.; n]))); }
        if i % 5 > 0 { m.set_layer("phase", Domain::Face, Data::F32(Arc::new(tris.iter().map(|_| (rng.next() % 3) as f32 * 0.2).collect()))); }
        let mut mem = Mem::new();
        let mut c: CMesh = unsafe { std::mem::zeroed() };
        put(&mut *mem, &m, &mut c);
        assert_eq!(relay_art::place::sound::torn(&m).to_bits(), unsafe { place_torn(&mut *mem, &c) }.to_bits());
    }
}
