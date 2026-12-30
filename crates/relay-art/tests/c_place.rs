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
    fn stead_lay(m: *mut Mem, r: *const c_void, needs: *const CNeeds, out: *mut CLaid, wrong: *mut CWrong) -> bool;
    fn stead_torn(m: *mut Mem, of: *const CMesh) -> f64;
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
    let needs = CNeeds { of: (&raw const mine).cast_mut().cast(), built, sky: sky.as_ref().map_or(std::ptr::null(), |s| s), world: both::needs(&grown, threads), threads };       // with one memory of what was raised, as the Rust has
    let (mut out, mut wrong): (CLaid, CWrong) = unsafe { (std::mem::zeroed(), std::mem::zeroed()) };
    // The Rust remembers the land it was built of: so does this one after its first time.
    unsafe { stead_lay(&mut *Mem::new(), room.as_ptr().cast(), &needs, &mut out, &mut wrong) };
    let t = std::time::Instant::now();
    let ok = unsafe { stead_lay(&mut *mem, room.as_ptr().cast(), &needs, &mut out, &mut wrong) };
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
/// DUMP=1: prints c/place/said.h, places small enough for c/place/test.c.
#[test]
fn said() {
    if std::env::var_os("DUMP").is_none() { return }
    let e = Engine::default();
    println!("// Made by tests/c_place.rs `said`: recipes of places.");
    let quoted = |t: &str| t.lines().map(|l| format!("{:?}", format!("{l}\n"))).collect::<Vec<_>>().join("\n");
    let small = |t: String| t.replace("terrain(300", "terrain(90").replace("terrain(320", "terrain(90").replace("terrain(480", "terrain(90").replace("terrain(900", "terrain(90").replace("res=65", "res=33");
    (0..40).map(more::more).map(small).filter(|t| e.recipe("a.star", t).is_ok()).take(12).for_each(|t| println!("{},", quoted(&t)));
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
        assert_eq!(relay_art::place::sound::torn(&m).to_bits(), unsafe { stead_torn(&mut *mem, &c) }.to_bits());
    }
}

// ------------------------------------------------------------------ written for an engine
use relay_art::place::out;
#[repr(C)] struct COut { m: *mut Mem, to: List<u8>, pretty: bool, first: bool, keyed: bool, deep: u32 }
#[repr(C)] #[derive(Clone, Copy)] struct CGlow { light: [f32; 3], glass: bool }
#[repr(C)] #[derive(Clone, Copy)] struct CLamp { at: [f64; 3], faces: bool, way: [f64; 3], size: [f64; 2], cd: [f64; 3], free: f64 }
#[repr(C)] struct CShine { asset: Text, lamps: List<CLamp> }
#[repr(C)] struct CD3([f64; 3]);
#[repr(C)] struct CFile { name: Text, data: List<u8> }
extern "C" {
    fn stead_lamps(m: *mut Mem, of: *const CMesh, glows: *const List<CGlow>, threads: u32) -> List<CLamp>;
    fn stead_there(to: *mut COut, at: CD3, rot: CD3);
    fn stead_copies(m: *mut Mem, t: *const List<CTwin>) -> List<u8>;
    fn stead_written(m: *mut Mem, name: Text, p: *const c_void, level: *const CLaid, sky: *const CSky, grain: *const c_void, low: f32, shine: *const List<CShine>, had: *const CJson, threads: u32, files: *mut List<CFile>, said: *mut COut);
    fn json_read(m: *mut Mem, text: *const c_void, n: usize, out: *mut CJson, w: *mut [u8; 512]) -> bool;
}
fn listed<T>(v: &[T]) -> List<T> { List { p: if v.is_empty() { std::ptr::null_mut() } else { v.as_ptr().cast_mut() }, n: v.len(), cap: 0 } }
fn json_to(m: *mut Mem) -> COut { COut { m, to: listed(&[]), pretty: false, first: true, keyed: false, deep: 0 } }
fn lamp(at: [f64; 3], way: Option<[f64; 3]>, size: [f64; 2], cd: [f64; 3], free: f64) -> Vec<u64> {
    let w = way.unwrap_or([0.; 3]);
    [&at[..], &[way.is_some() as u8 as f64], &w, &size, &cd, &[free]].concat().iter().map(|x| x.to_bits()).collect()
}
#[test]
fn lamps_are_the_same() {
    use relay_mesh::{Data, Domain, Mesh};
    let mut r = both::Rng(9);
    let (mut n, mut faced) = (0, 0);
    for i in 0..num("N", 1500) {
        let mut at: Vec<[f32; 3]> = Vec::new();
        let (mut tris, mut mats): (Vec<[u32; 3]>, Vec<u32>) = Default::default();
        // Boards, signs with letters on one face or both, bulbs, and loose triangles.
        for _ in 0..1 + r.next() % 4 {
            let mid = [0; 3].map(|_| (r.f() - 0.5) * [0.3, 1., 6.][i as usize % 3]);
            let half = match r.next() % 4 { 0 => [r.f(), 0.002 + r.f() * 0.05, r.f()], 1 => [0.05; 3], 2 => [r.f() * 0.02, r.f(), r.f() * 0.4], _ => [r.f() * 0.6; 3] };
            let mat = r.next() % 4;
            let only = if r.next() % 3 == 0 { 1 + r.next() % 63 } else { 63 };
            for side in 0..6u32 {
                if only >> side & 1 == 0 { continue }
                let (k, s) = ((side / 2) as usize, if side % 2 == 0 { -1f32 } else { 1. });
                let from = at.len() as u32;
                for q in [[-1f32, -1.], [1., -1.], [1., 1.], [-1., 1.]] { let mut p = [0f32; 3]; p[k] = s; p[(k + 1) % 3] = q[0] * s; p[(k + 2) % 3] = q[1]; at.push(std::array::from_fn(|j| mid[j] + p[j] * half[j])) }
                tris.extend([[from, from + 1, from + 2], [from, from + 2, from + 3]]);
                mats.extend([mat, mat]);
            }
        }
        for _ in 0..r.next() % 5 { let from = at.len() as u32; for _ in 0..3 { at.push([0; 3].map(|_| r.f())) } tris.push([from, from + 1, from + 2]); mats.push(r.next() % 5) }
        let mut m = Mesh::from_triangles(at, &tris);
        if r.next() % 9 > 0 { m.set_layer("mat", Domain::Face, Data::U32(Arc::new(mats))); }
        let glows: Vec<([f32; 3], bool)> = (0..r.next() % 5).map(|k| (if k == 0 || r.next() % 4 == 0 { [0.; 3] } else { [0; 3].map(|_| r.f() * 40.) }, r.next() % 3 == 0)).collect();
        let want = out::lamps(&m, &glows);
        let mut mem = Mem::new();
        let mut c: CMesh = unsafe { std::mem::zeroed() };
        put(&mut *mem, &m, &mut c);
        let g: Vec<CGlow> = glows.iter().map(|g| CGlow { light: g.0, glass: g.1 }).collect();
        let got = unsafe { stead_lamps(&mut *mem, &c, &listed(&g), 1 + i % 3) };
        let a: Vec<_> = want.iter().map(|l| lamp(l.at, l.way, l.size, l.cd, l.free)).collect();
        let b: Vec<_> = l(&got).iter().map(|l| lamp(l.at, l.faces.then_some(l.way), l.size, l.cd, l.free)).collect();
        assert_eq!(a, b, "mesh {i}: {want:?}");
        n += a.len(); faced += want.iter().filter(|l| l.way.is_some()).count();
    }
    println!("{n} lamps alike, {faced} of them of a face");
}
#[test]
fn places_are_written_the_same() {
    let e = Engine::default();
    let mut r = both::Rng(31);
    let (mut files_, mut bytes, mut lit, mut whole) = (0, 0, 0, num("WHOLE", 0));
    for i in 0..num("N", 24) {
        let source = more::more(i + num("SEED", 0));
        let Ok(rec) = e.recipe("w.star", &source) else { continue };
        let place = rec.place.as_ref().unwrap();
        let mut v = |k: f64| [0; 3].map(|_| (r.f() as f64 - 0.5) * k);
        let mut level = relay_art::physics::place::Level::default();
        for k in 0..6 { level.placed.push(relay_art::recipe::Placed { mesh: ["SM_Box", "SM_Rock", "SM_No"][k % 3].into(), at: v(60.), rot: [v(720.), [90., 0., 0.], [0.; 3]][k / 2], kind: "Static".into(), props: Default::default(), span: place.span.clone() }) }
        if i % 5 > 0 { level.eye = Some((v(40.), v(90.), 20. + i as f64)) }
        for k in 0..i as usize % 4 {
            let twins = (0..k * 40).map(|j| { let x = relay_mesh::math::Xf::at_rot(v(90.), v(720.)).0; let s = 0.3 + j as f64 * 0.05; relay_art::render::crowd::Twin { xf: std::array::from_fn(|a| std::array::from_fn(|b| (x[a][b] * if b < 3 { s } else { 1. } + if b == 1 && j % 3 == 0 { x[a][0] * 0.4 } else { 0. }) as f32)), tint: [j as u8 * 7, j as u8 * 5, 9, 255] } }).collect();
            level.strewn.push(relay_art::place::Strewn { mesh: format!("SM_S{k}"), twins: Arc::new(twins) });
        }
        for _ in 0..i % 3 { let p = v(50.); level.spray.push((p.map(|x| x as f32), p[0].abs() as f32, 0.37)) }
        if i % 4 == 1 { level.sun = Some([33., 12.5]) }
        if i % 4 == 2 { level.open = Some([0.4, 0.8]) }
        let shine: HashMap<String, Vec<out::Lamp>> = ["SM_Box", "SM_Rock"].iter().map(|n| (n.to_string(), (0..9).map(|k| out::Lamp { at: v(2.), way: (k % 2 == 0).then(|| v(2.)), size: [0.3, 0.1234567], cd: v(30.).map(f64::abs), free: 0.2 + k as f64 * 0.08 }).collect())).collect();
        // The picture itself is tests/c_render.rs's: only as many as WHOLE says are made here.
        let ask = place.sky.as_ref().and_then(|s| SkyAsk::read(s).ok());
        let mut had = None;
        if let (Some(a), true) = (&ask, whole == 0) {
            let a = SkyAsk { air: None, sun: level.sun.unwrap_or(a.sun), ..a.clone() };
            let key = blake3::hash(format!("{} 4096 {}", include_str!("../c/base/engine.h").split('"').nth(1).unwrap(), serde_json::to_string(&a).unwrap()).as_bytes()).to_hex()[..16].to_string();
            had = Some(serde_json::json!({"sky": {"key": key, "file": "T_Vale_Sky.exr"}}));
        } else { whole = whole.saturating_sub(1) }
        let t0 = std::time::Instant::now();
        let (files, said) = out::written("Vale", place, &level, -1.25, &shine, had.as_ref()).unwrap();
        let t1 = t0.elapsed();
        let mut mem = Mem::new();
        let m: *mut Mem = &mut *mem;
        let mut bare = (*rec).clone();
        (bare.assets, bare.renders) = Default::default();
        let twins: Vec<Vec<CTwin>> = level.strewn.iter().map(|s| s.twins.iter().map(|t| CTwin { xf: t.xf, tint: t.tint }).collect()).collect();
        let text = |t: &str| Text::of(Box::leak(t.to_string().into_boxed_str()));
        let none = || CJson { kind: 6, log: 0, n: 0, p: std::ptr::null() };
        let at = || CSpan { file: text(""), line: 0, col: 0 };
        let placed: Vec<CPlaced> = level.placed.iter().map(|p| CPlaced { mesh: text(&p.mesh), at: p.at, rot: p.rot, kind: text(&p.kind), props: none(), span: at() }).collect();
        let strewn: Vec<CStrewn> = level.strewn.iter().zip(&twins).map(|(s, t)| CStrewn { mesh: text(&s.mesh), twins: listed(t) }).collect();
        let spray: Vec<CSpray> = level.spray.iter().map(|s| CSpray { at: s.0, r: s.1, much: s.2 }).collect();
        let two = |x: Option<[f32; 2]>| CTwo { is: x.is_some(), v: x.unwrap_or_default() };
        let (eye, look, lens) = level.eye.unwrap_or_default();
        let laid = CLaid { placed: listed(&placed), strewn: listed(&strewn), seen: level.eye.is_some(), eye, look, lens, said: listed(&[]), spray: listed(&spray), sun: two(level.sun), open: two(level.open) };
        let lamps: Vec<(String, Vec<CLamp>)> = shine.iter().map(|(n, l)| (n.clone(), l.iter().map(|l| CLamp { at: l.at, faces: l.way.is_some(), way: l.way.unwrap_or_default(), size: l.size, cd: l.cd, free: l.free }).collect())).collect();
        let shines: Vec<CShine> = lamps.iter().map(|(n, l)| CShine { asset: Text::of(n), lamps: listed(l) }).collect();
        // Only its land's name is read of the place itself, the first thing in it.
        let land = Text::of(&place.land);
        let sky = ask.as_ref().map(sky_of);
        let (mut c_files, mut c_said) = (listed::<CFile>(&[]), json_to(m));
        let before = had.as_ref().map(|h| { let t: &'static str = Box::leak(h.to_string().into_boxed_str()); let mut j = none(); assert!(unsafe { json_read(m, t.as_ptr().cast(), t.len(), &mut j, &mut [0; 512]) }); j });
        unsafe { stead_written(m, Text::of("Vale"), (&raw const land).cast(), &laid, sky.as_ref().map_or(std::ptr::null(), |s| s), std::ptr::null(), -1.25, &listed(&shines), before.as_ref().map_or(std::ptr::null(), |s| s), 2, &mut c_files, &mut c_said) };
        if std::env::var("TOLD").is_ok() { println!("{i}: {t1:?} in Rust, {:?} in all", t0.elapsed()) }
        assert_eq!(said.to_string(), std::str::from_utf8(l(&c_said.to)).unwrap(), "place {i}");
        lit += said["lights"].as_array().map_or(0, |a| a.len());
        assert_eq!(files.iter().map(|f| f.0.as_str()).collect::<Vec<_>>(), l(&c_files).iter().map(|f| s(&f.name)).collect::<Vec<_>>());
        for (a, b) in files.iter().zip(l(&c_files)) { assert!(a.1 == l(&b.data), "{}", a.0); files_ += 1; bytes += a.1.len() }
        for p in &level.placed { let mut o = json_to(m); unsafe { stead_there(&mut o, CD3(p.at), CD3(p.rot)) }; assert_eq!(out::there(p.at, p.rot).to_string(), std::str::from_utf8(l(&o.to)).unwrap()) }
        for t in &twins { assert!(l(&unsafe { stead_copies(m, &listed(t)) }).len() == t.len() * 40) }
    }
    println!("{files_} files alike, {bytes} bytes; {lit} lights");
}
