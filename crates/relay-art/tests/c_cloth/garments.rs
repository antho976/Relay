//! What is worn, hung and wound, laid on its body: `c/cloth` beside `src/cloth`. The bodies, and what a word says of a place on one, are the
//! Rust's.

use super::both::*;
use super::mesh::c::{CMesh, List, Mem};
use super::mesh::{same, take};
use super::rigs::{text, CFigure, CTrs, Keep, NearAsk, Text};
use relay_art::cloth::{fit::Between as Legs, hang, hit::Wall, pattern::Pattern, solve, wear, worn};
use relay_art::recipe::{Cut, Fall, Shape};
use relay_art::rig::{globals, Figure};
use relay_mesh::math::V3;
use relay_mesh::Mesh;
use std::ffi::{c_char, c_void, CString};
use std::ptr::{null, null_mut};

#[repr(C)] #[derive(Clone, Copy)] pub struct Said { p: *const c_char, n: usize }
#[repr(C)] pub struct Way { name: *const c_char, is: u32, how: u32, size: usize, n: usize, v: usize, parts: *const c_void, of: *const c_void }
type Place = extern "C" fn(*mut c_void, M, *const CFigure, List<CTrs>, Said, *mut V3) -> Text;
#[repr(C)] #[derive(Clone, Copy)] pub struct ClothAsk { pub of: *mut c_void, pub place: Place, pub spot: Place, pub near: NearAsk, pub threads: u32 }
#[repr(C)] pub struct Walls { pub p: *const *mut c_void, pub n: usize }
type A = *const ClothAsk;
extern "C" {
    fn recipe_read(m: M, way: *const Way, from: Said, out: *mut c_void) -> bool;
    fn recipe_way_RClothFall() -> *const Way;
    fn recipe_way_RWear() -> *const Way;
    fn recipe_way_RHang() -> *const Way;
    fn recipe_way_RScarf() -> *const Way;
    fn cloth_hung(m: M, h: *const c_void, body: *const CFigure, walls: Walls, step: f64, gap: f64, ask: A, out: *mut CPattern) -> Text;
    fn cloth_scarf(m: M, h: *const c_void, body: *const CFigure, walls: Walls, step: f64, gap: f64, seed: u64, ask: A, out: *mut CPattern) -> Text;
    fn cloth_hem_of(m: M, w: *const c_void, body: *const CFigure, ask: A, out: *mut f64) -> bool;
    fn cloth_ended(m: M, mesh: *const CMesh, rims: *mut List<List<solve::V>>, threads: u32) -> CMesh;
    fn cloth_worn_on(m: M, w: *const c_void, laid: *const CFigure, whole: *const CMesh, threads: u32) -> CMesh;
    fn cloth_wrapped(m: M, mesh: *const CMesh, over: f64, within: *const [solve::V; 2], legs: *const Between, threads: u32, out: *mut CMesh) -> Text;
    fn cloth_worn(m: M, w: *const c_void, body: *const CFigure, wall: *mut c_void, step: f64, gap: f64, seed: u32, threads: u32, out: *mut CPattern) -> Text;
    fn cloth_vee(m: M, p: *mut CPattern);
    fn cloth_fallen(m: M, o: *const CFalls, out: *mut CFallen) -> Text;
    fn cloth_shell(m: M, w: *const c_void, body: *const CFigure, legs: *const Between, wall: *mut c_void, step: f64, gap: f64, seed: u32, ask: A, out: *mut CPattern) -> Text;
}
/// A thing of the recipe in C, read from the words the Rust prints of it.
pub fn read<T: std::fmt::Debug>(m: M, way: *const Way, v: &T) -> *const c_void {
    let t = CString::new(format!("{v:?}")).unwrap();
    let out = Box::leak(vec![0u128; 1 + unsafe { (*way).size } / 16].into_boxed_slice()).as_mut_ptr().cast();
    let t: &'static CString = Box::leak(Box::new(t));
    assert!(unsafe { recipe_read(m, way, Said { p: t.as_ptr(), n: t.as_bytes().len() }, out) }, "not read: {}", &format!("{v:?}").chars().take(300).collect::<String>());
    out
}
fn said<'a>(s: Said) -> &'a str { if s.n == 0 { "" } else { std::str::from_utf8(unsafe { std::slice::from_raw_parts(s.p.cast(), s.n) }).unwrap() } }
fn tell(r: Result<V3, String>, out: *mut V3) -> Text { match r { Ok(p) => { unsafe { *out = p }; null() } Err(e) => CString::new(e).unwrap().into_raw() } }
extern "C" fn place(of: *mut c_void, _: M, _: *const CFigure, _: List<CTrs>, s: Said, out: *mut V3) -> Text { let f = unsafe { &*of.cast::<Figure>() }; tell(relay_art::rig::plate::place(f, &globals(&f.joints, &f.rest()), said(s)), out) }
extern "C" fn spot(of: *mut c_void, _: M, _: *const CFigure, _: List<CTrs>, s: Said, out: *mut V3) -> Text { let f = unsafe { &*of.cast::<Figure>() }; let g = globals(&f.joints, &f.rest()); tell(relay_art::rig::motion::place(f, &g, &g, said(s)), out) }
pub fn ask(f: Option<&Figure>) -> ClothAsk { ClothAsk { of: f.map_or(null_mut(), |f| std::ptr::from_ref(f).cast_mut().cast()), place, spot, near: NearAsk { of: null_mut(), near: None }, threads: threads() } }

fn answer(what: &str, a: &Result<Pattern, String>, bad: Text, c: &CPattern) -> usize {
    match a { Ok(a) => { assert!(bad.is_null(), "{what}: only the C says {}", text(bad)); same_pattern(what, a, c) } Err(e) => { assert!(!bad.is_null(), "{what}: only the Rust says {e}"); assert_eq!(*e, text(bad), "{what}"); 1 } }
}

/// One cloth of a recipe, step by step until it is cut and laid.
pub fn cut(what: &str, f: &Fall) -> usize {
    let files = Default::default();
    let (mut k, mut mem) = (Keep::default(), Mem::new());
    let m: M = &mut *mem;
    let mut n = 0;
    let mesh = |s: &Shape| relay_art::shapes::shape_mesh(s, &files).unwrap();
    match &f.cut {
        Cut::Wear(w) => {
            let r = read(m, unsafe { recipe_way_RWear() }, &worn_by(w));
            let laid = wear::laid(w, &files).unwrap();
            let body = laid.as_deref().map(|b| { let b = k.figure(b); k.one(b) });
            let q = ask(laid.as_deref());
            let bp = body.unwrap_or(null());
            let mut hem = 0.;
            let is = unsafe { cloth_hem_of(m, r, bp, &q, &mut hem) };
            assert_eq!(wear::hem_of(w, laid.as_deref()).map(f64::to_bits), is.then_some(hem.to_bits()), "{what}: hem");
            let on = wear::on(w, &files).unwrap();
            let whole = k.mesh(&mesh(&w.on));
            let con = unsafe { cloth_worn_on(m, r, bp, &whole, threads()) };
            same(&format!("{what}: worn on"), &on, &take(&con));
            let mut rims = super::rigs::none();
            let (a, open) = wear::ended(on);
            let c = unsafe { cloth_ended(m, &con, &mut rims, threads()) };
            same(&format!("{what}: ended"), &a, &take(&c));
            n += a.faces();
            alike(&format!("{what}: ends"), &open.iter().map(|r| ds(r)).collect::<Vec<_>>(), &rims.get().iter().map(|r| ds(r.get())).collect::<Vec<_>>());
            let legs = wear::legs_of(w, &files).unwrap();
            let cl = legs.map(|b| k.one(Between { x: b.x, top: b.top })).unwrap_or(null());
            let mut at = a.clone();
            if let Some(b) = legs { if let Some(o) = at.u32s("worn").filter(|w| w.iter().any(|w| *w > 0)) { at = b.slit(&at, o) } let of: Vec<bool> = at.tris().map(|t| !b.across(t.map(|v| at.positions[v as usize]))).collect(); if of.contains(&false) { at = at.select_faces(|t| of[t]) } let mut p = at.positions.to_vec(); b.clear(&mut p); at.positions = p.into(); }
            let (wall, cwall) = wrapped(what, m, &mut k, &at, 0., legs, cl);
            n += wall.0;
            let mut wall = wall.1;
            wall.ends = open;
            unsafe { *cloth_wall_ends(cwall) = rims };
            let mut c: CPattern = unsafe { std::mem::zeroed() };
            if worn::known(&w.kind) {
                let bad = unsafe { cloth_worn(m, r, bp, cwall, f.step, f.gap, f.seed as u32, threads(), &mut c) };
                return n + answer(what, &worn::laid(w, laid.as_deref(), &wall, f.step, f.gap, f.seed as u32), bad, &c);
            }
            let a = wear::shell(w, &files, &wall, f.step, f.gap, f.seed as u32);
            let bad = unsafe { cloth_shell(m, r, bp, cl, cwall, f.step, f.gap, f.seed as u32, &q, &mut c) };
            n += answer(what, &a, bad, &c);
            if let Ok(mut a) = a { if a.lines.iter().any(|l| l.0 == "front") { relay_art::cloth::vee::vee(&mut a); unsafe { cloth_vee(m, &mut c) }; n += same_pattern(&format!("{what}: a V"), &a, &c) } }
            n
        }
        Cut::Hang(_) | Cut::Scarf(_) => {
            let body = f.on.first().and_then(|s| wear::figure(s, &files).unwrap());
            let walls: Vec<(Wall, *mut c_void)> = f.on.iter().map(|s| wrapped(what, m, &mut k, &mesh(s), 0., None, null())).map(|w| (w.0.1, w.1)).collect();
            let cw = k.list(walls.iter().map(|w| w.1).collect::<Vec<_>>());
            let walls: Vec<Wall> = walls.into_iter().map(|w| w.0).collect();
            let q = ask(body.as_deref());
            let bp = body.as_deref().map(|b| { let b = k.figure(b); k.one(b) }).unwrap_or(null());
            let mut c: CPattern = unsafe { std::mem::zeroed() };
            let on = Walls { p: cw.p, n: cw.n };
            let (a, bad) = match &f.cut {
                Cut::Hang(h) => (hang::hung(h, body.as_deref(), &walls, f.step, f.gap + 0.002), unsafe { cloth_hung(m, read(m, recipe_way_RHang(), &**h), bp, on, f.step, f.gap + 0.002, &q, &mut c) }),
                Cut::Scarf(s) => (hang::round(s, body.as_deref(), &walls, f.step, f.gap + 0.002, f.seed), unsafe { cloth_scarf(m, read(m, recipe_way_RScarf(), &**s), bp, on, f.step, f.gap + 0.002, f.seed, &q, &mut c) }),
                _ => unreachable!(),
            };
            answer(what, &a, bad, &c)
        }
        _ => 0,
    }
}
/// Without what it is worn on, which the C is handed as a figure and a mesh.
pub fn worn_by(w: &relay_art::recipe::Wear) -> relay_art::recipe::Wear { relay_art::recipe::Wear { on: Shape::Box { size: [1.; 3], bev: 0., seg: 1 }, ..w.clone() } }
fn wrapped(what: &str, m: M, k: &mut Keep, mesh: &Mesh, over: f64, legs: Option<Legs>, cl: *const Between) -> ((usize, Wall), *mut c_void) {
    let a = wear::wrapped_anew(mesh, over, None, legs).unwrap();
    let g = k.mesh(mesh);
    let c = unsafe { let mut o = k.one(std::mem::zeroed::<CMesh>()).cast_mut(); let bad = cloth_wrapped(m, &g, over, null(), cl, threads(), o); assert!(bad.is_null()); &raw mut *o };
    same(&format!("{what}: wrapped"), &a, &take(unsafe { &*c }));
    ((a.faces(), Wall::new(&a)), unsafe { cloth_wall(m, c, threads()) })
}
#[repr(C)] pub struct CFalls { f: *const c_void, on: *const CMesh, worn: *const u8, n: usize, body: *const CFigure, whole: *const CMesh, legs: *const Between, ask: ClothAsk, go_on: *const c_void }
#[repr(C)] #[derive(Clone, Copy)] pub struct CFinding { message: Text, fix: Text, bad: bool }
#[repr(C)] pub struct CSaid { points: usize, seconds: f64, settled: bool, speed_mm: f64, stretch: f64, inside_mm: f64, crossings: usize, findings: List<CFinding> }
#[repr(C)] pub struct CFallen { pub pattern: CPattern, said: CSaid }
impl CFallen { pub fn sewn_said(&self) -> (usize, bool, usize) { (self.said.points, self.said.settled, self.said.crossings) } }
static TIMES: std::sync::Mutex<[f64; 2]> = std::sync::Mutex::new([0.; 2]);
pub fn times() -> [f64; 2] { *TIMES.lock().unwrap() }

/// What the C is told of a fall besides the recipe's words: what it lies on and the bodies, as the Rust makes them.
pub fn told(k: &mut Keep, m: M, f: &Fall) -> (CFalls, Option<std::sync::Arc<Figure>>) {
    let files = Default::default();
    let mesh = |s: &Shape| relay_art::shapes::shape_mesh(s, &files).unwrap();
    let (mut g, mut body, mut whole, mut legs) = (f.clone(), None, null(), null());
    g.on.clear();
    match &mut g.cut {
        Cut::Wear(w) => {
            body = wear::laid(w, &files).unwrap();
            let all = k.mesh(&mesh(&w.on));
            whole = k.one(all);
            legs = wear::legs_of(w, &files).unwrap().map(|b| k.one(Between { x: b.x, top: b.top })).unwrap_or(null());
            **w = worn_by(w);
        }
        Cut::Hang(_) | Cut::Scarf(_) => body = f.on.first().and_then(|s| wear::figure(s, &files).unwrap()),
        _ => {}
    }
    let on: Vec<CMesh> = f.on.iter().map(|s| k.mesh(&mesh(s))).collect();
    let worn: Vec<u8> = f.on.iter().map(|s| relay_art::cloth::armoured(s).map_or(0, |a| 1 + a as u8)).collect();
    let (on, worn) = (k.list(on), k.list(worn));
    let bp = body.as_deref().map(|b| { let b = k.figure(b); k.one(b) }).unwrap_or(null());
    (CFalls { f: read(m, unsafe { recipe_way_RClothFall() }, &g), on: on.p, worn: worn.p, n: on.n, body: bp, whole, legs, ask: ask(body.as_deref()), go_on: null() }, body)
}
/// One cloth of a recipe from the first cut until it lies still.
pub fn fell(what: &str, f: &Fall) -> usize {
    let (mut k, mut mem) = (Keep::default(), Mem::new());
    let m: M = &mut *mem;
    let files = Default::default();
    let (c, _body) = told(&mut k, m, f);
    let mut out: CFallen = unsafe { std::mem::zeroed() };
    let t = std::time::Instant::now();
    let bad = unsafe { cloth_fallen(m, &c, &mut out) };
    let cs = t.elapsed().as_secs_f64();
    let t = std::time::Instant::now();
    let a = std::thread::scope(|s| s.spawn(|| relay_art::threads::apart(threads() as usize, || { relay_art::cloth::forget(); relay_art::cloth::fallen(f, &files) }).unwrap()).join().unwrap());
    let rs = t.elapsed().as_secs_f64();
    { let mut t = TIMES.lock().unwrap(); t[0] += rs; t[1] += cs; }
    println!("  {what}: Rust {rs:.2} s, C {cs:.2} s");
    match a {
        Ok(a) => {
            assert!(bad.is_null(), "{what}: only the C says {}", text(bad));
            let n = same_pattern(what, &a.pattern, &out.pattern);
            let (r, c) = (&a.said, &out.said);
            assert_eq!((r.points, r.seconds, r.settled, r.speed_mm, r.stretch, r.inside_mm, r.crossings), (c.points, c.seconds, c.settled, c.speed_mm, c.stretch, c.inside_mm, c.crossings), "{what}: said");
            assert_eq!(r.findings.iter().map(|f| (f.message.clone(), f.fix.clone(), f.bad)).collect::<Vec<_>>(), c.findings.get().iter().map(|f| (text(f.message).to_string(), text(f.fix).to_string(), f.bad)).collect::<Vec<_>>(), "{what}: findings");
            n
        }
        Err(e) => { assert!(!bad.is_null(), "{what}: only the Rust says {e}"); assert_eq!(e, text(bad), "{what}"); 1 }
    }
}
#[repr(C)] #[derive(Clone, Copy)] pub struct CStrap { line: List<V3>, up: List<V3>, buckle: f32, closed: bool }
#[repr(C)] pub struct CGirth { part: u8, w: f64, thick: f64, has: bool, buckle: f64, sewn: bool }
type StrapAsk = extern "C" fn(*mut c_void, M, *const CGirth, *const CStrap, usize, *mut CMesh) -> Text;
/// The leather, buckle and thread of a strap along the C's lines.
extern "C" fn strap(_: *mut c_void, _: M, g: *const CGirth, of: *const CStrap, many: usize, out: *mut CMesh) -> Text {
    use relay_art::forge::{join, loft::Skin};
    let g = unsafe { &*g };
    let mut all: [Skin; 3] = Default::default();
    let [hide, metal, thread] = &mut all;
    for s in unsafe { std::slice::from_raw_parts(of, many) } {
        join::strap(&join::Strap { line: s.line.get(), up: s.up.get(), wide: g.w as f32, thick: g.thick as f32, buckle: g.has.then_some(s.buckle), rivets: !s.closed, sewn: g.sewn, on: [&[], &[]] }, hide, metal, thread);
    }
    let one = std::mem::take(&mut all[g.part as usize % 3]);
    if !one.is_empty() { let k = Box::leak(Box::new(Keep::default())); unsafe { *out = k.mesh(Box::leak(Box::new(one.mesh()))) } }
    null()
}
#[repr(C)] struct CMake { c: *const c_void, p: *const CPattern, body: *const CFigure, solid: *const CMesh, of: *mut c_void, strap: Option<StrapAsk>, near: NearAsk, threads: u32 }
extern "C" { fn recipe_way_RCloth() -> *const Way; fn cloth_made(m: M, a: *const CMake, out: *mut CMesh) -> Text; fn cloth_detailed(m: M, a: *const CMake, out: *mut CMesh) -> Text; }
fn answered(what: &str, a: Result<Option<Mesh>, String>, bad: Text, c: &CMesh) -> usize {
    match a {
        Ok(a) => { assert!(bad.is_null(), "{what}: only the C says {}", text(bad)); let a = a.unwrap_or_default(); let c = take(c); if std::env::var("SAY").is_ok() { let d = a.positions.iter().zip(c.positions.iter()).position(|(a, c)| a.map(f32::to_bits) != c.map(f32::to_bits)); println!("      {} and {} points, first {d:?} {:?}", a.vertices(), c.vertices(), d.map(|d| (a.positions[d], c.positions[d]))) } if a.faces() + c.faces() > 0 { same(what, &a, &c) } a.faces() }
        Err(e) => { assert!(!bad.is_null(), "{what}: only the Rust says {e}"); assert_eq!(e, text(bad), "{what}"); 1 }
    }
}
/// The mesh of a garment that lies, by itself and with everything that can be sewn, tied, buttoned and hung on it.
pub fn made(what: &str, c: &relay_art::recipe::Cloth) -> usize {
    use relay_art::recipe::{CordOn, Extra, Solid, Trim};
    let files = Default::default();
    let p = match relay_art::cloth::fallen(&c.fall, &files) { Ok(f) => f.pattern.clone(), Err(e) => panic!("{what}: {e}") };
    let mut all = vec![("as it is".to_string(), c.clone())];
    let mut put = |n: &str, f: &dyn Fn(&mut relay_art::recipe::Cloth)| { let mut x = c.clone(); f(&mut x); all.push((n.into(), x)) };
    put("fewer", &|c| c.tris = 900);
    put("a wide hem", &|c| c.hem = 0.03);
    put("a sheet", &|c| c.t = 0.);
    put("fine", &|c| c.fine = Some([0.9, 0.012]));
    put("holes", &|c| c.holes = Some((6, 0.008)));
    for n in ["seam", "hem", "top", "front", "neck", "cuff", "waist", "nothing"] { put(&format!("a cord, {n}"), &|c| c.cord = Some((CordOn::Named(n.into()), 0.003))) }
    put("a cord, drawn", &|c| c.cord = Some((CordOn::Drawn(vec![[0.1, 0.1], [0.2, 0.15], [0.25, 0.3], [9., 9.]]), 0.002)));
    let mut trims = vec![("no trim".to_string(), None)];
    if let Some(t) = &c.trim { trims.push(("its trim".into(), Some((**t).clone()))) }
    let mut add = |n: &str, t: Trim| trims.push((n.into(), Some(t)));
    let d = Trim::default;
    add("a collar", Trim { collar: 0.055, ..d() });
    add("a stand-up collar", Trim { collar: 0.055, lapels: 0.07, ..d() });
    add("a hood", Trim { hood: true, ..d() });
    add("cuffs", Trim { cuffs: 0.05, ..d() });
    add("wide cuffs, ramped", Trim { cuffs: 0.12, under: true, ..d() });
    add("rolled", Trim { cuffs: 0.064, rolled: true, ..d() });
    add("a band", Trim { band: 0.04, ..d() });
    add("a placket", Trim { placket: 0.032, ..d() });
    for n in relay_art::cloth::trim::POCKETS { for flaps in [false, true] { add(&format!("pockets {n}, flaps {flaps}"), Trim { pockets: vec![n.to_string()], flaps, ..d() }) } }
    add("a fly", Trim { fly: true, ..d() });
    add("a yoke", Trim { yoke: true, pockets: vec!["back".into()], ..d() });
    add("loops", Trim { loops: true, ..d() });
    let coat = Trim { collar: 0.055, lapels: 0.08, cuffs: 0.085, placket: 0.03, pockets: vec!["hip".into()], flaps: true, ..d() };
    add("a coat's", coat.clone());
    add("faced", Trim { faced: true, outfit: vec![("facing".into(), "wool".into()), ("baldric".into(), "leather".into()), ("sash".into(), "silk".into())], ..coat });
    for (n, t) in &trims { if n != "no trim" { put(n, &|c| c.trim = t.clone().map(Box::new)) } }
    let mut extras = vec![Extra::Buttons { n: 8, r: 0.009 }, Extra::Buttons { n: 5, r: 0.005 }, Extra::Buttons { n: 0, r: 0.005 }, Extra::Zip { w: 0.006 }, Extra::Belt { w: 0.036, t: 0.0035 }, Extra::Buckle { w: 0.036 }];
    for w in ["facing", "lace", "epaulettes", "cords", "baldric", "plate", "sash", "braces", "lacing", "underskirt", "patches", "wings"] { extras.push(Extra::Dress { what: w.into(), w: match w { "sash" => 0.11, "braces" => 0.03, "lace" => 0.018, _ => 0.055 } }) }
    for along in ["hem", "neck", "cuff", "front", "top", "waist", "nowhere"] {
        use relay_art::recipe::{Edging, Row};
        for (i, shape) in ["disc", "star4", "petal", "leaf", "scale", "drop"].iter().enumerate() {
            if i > 1 && along != "hem" { continue }
            let r = Row { outline: relay_art::cloth::row::outline(shape).unwrap(), solid: None, along: along.into(), size: 0.03 + i as f64 * 0.012, n: [0, 7, 0, 40, 0, 0][i], every: [0., 0., 0.05, 0., 0., 0.09][i], up: [0.012, 0., 0.05, -0.01, 0.1, 0.012][i], turn: i as f64 * 33., t: [0., 0.002][i % 2] };
            extras.push(Extra::Row(Box::new(r.clone())));
            if i < 2 { extras.push(Extra::Row(Box::new(Row { outline: Vec::new(), solid: Some(Shape::Box { size: [0.01, 0.014, 0.004], bev: 0.001, seg: 2 }), size: 0.012, every: 0.03, ..r }))) }
        }
        extras.push(Extra::Row(Box::new(Row { outline: relay_art::cloth::row::outline("disc").unwrap(), solid: None, along: along.into(), size: 0.003, n: 0, every: 0.0001, up: 0., turn: 0., t: 0. })));
        extras.push(Extra::Row(Box::new(Row { outline: vec![[-1., -1.], [1., -1.], [1., 1.], [0.95, -0.95]], solid: None, along: along.into(), size: 0.05, n: 9, every: 0., up: 3., turn: 0., t: 0. })));
        for (w, up, t) in [(0.012, 0.006, 0.), (0.0015, 0., 0.001), (0.2, 0.02, 0.)] { extras.push(Extra::Ribbon(Edging { along: along.into(), w, up, t })) }
    }
    for part in 0..3 { for (w, buckle, sewn) in [(0.028, Some(0.), true), (0.05, Some(55.), false), (0.02, None, true)] { extras.push(Extra::Strap(relay_art::recipe::Girth { part, w, thick: 0.002, buckle, sewn })) } }
    for (n, t) in &trims {
        if !["no trim", "its trim", "a coat's", "faced"].contains(&n.as_str()) { continue }
        for x in &extras { if n != "no trim" && matches!(x, Extra::Row(_) | Extra::Ribbon(_) | Extra::Strap(_)) { continue }; put(&format!("{x:?} over {n}"), &|c| { c.trim = t.clone().map(Box::new); c.extra = Some(x.clone()) }) }
    }
    let body = match &c.fall.cut { Cut::Wear(w) => wear::laid(w, &files).unwrap(), _ => None };
    let (mut n, mut bad, mut t) = (0, Vec::new(), [0.; 2]);
    for (name, x) in &all {
        if std::env::var("ONLY").is_ok_and(|o| !name.contains(&o)) { continue }
        let what = format!("{what}, {name}");
        let (mut k, mut mem) = (Keep::default(), Mem::new());
        let m: M = &mut *mem;
        let mut told = x.clone();
        if let Cut::Wear(w) = &mut told.fall.cut { **w = worn_by(w) }
        told.fall.on.clear();
        let mut solid: *const CMesh = null();
        if let Some(Extra::Row(r)) = &mut told.extra { if let Some(s) = r.solid.take() { let g = k.mesh(&relay_art::shapes::shape_mesh(&s, &files).unwrap()); solid = k.one(g); r.solid = Some(Shape::Box { size: [1.; 3], bev: 0., seg: 1 }) } }
        let cp = pattern(&mut k, &p);
        let bp = body.as_deref().map(|b| { let b = k.figure(b); k.one(b) }).unwrap_or(null());
        let a = CMake { c: read(m, unsafe { recipe_way_RCloth() }, &told), p: &cp, body: bp, solid, of: null_mut(), strap: Some(strap), near: NearAsk { of: null_mut(), near: None }, threads: threads() };
        let mut out: CMesh = unsafe { std::mem::zeroed() };
        for fine in [false, true] {
            if fine && x.extra.is_some() { continue }
            let from = std::time::Instant::now();
            let no = unsafe { if fine { cloth_detailed(m, &a, &mut out) } else { cloth_made(m, &a, &mut out) } };
            t[1] += from.elapsed().as_secs_f64();
            let from = std::time::Instant::now();
            let r = std::thread::scope(|s| s.spawn(|| relay_art::threads::apart(threads() as usize, || if fine { relay_art::cloth::detailed(&Shape::Solid(Box::new(Solid::Cloth(Box::new(x.clone())))), &files) } else { relay_art::cloth::make(x, &files).map(Some) }).unwrap()).join().unwrap());
            t[0] += from.elapsed().as_secs_f64();
            let what = format!("{what}{}", if fine { ", in detail" } else { "" });
            if std::env::var("SAY").is_ok() { println!("    {what}: {}", match &r { Ok(Some(m)) => format!("{} faces", m.faces()), Ok(None) => "none".into(), Err(e) => e.clone() }) }
            match std::panic::catch_unwind(std::panic::AssertUnwindSafe(|| answered(&what, r, no, &out))) { Ok(k) => n += k, Err(_) => bad.push(what) }
        }
    }
    { let mut o = TIMES.lock().unwrap(); o[0] += t[0]; o[1] += t[1]; }
    println!("  {what}: Rust {:.2} s, C {:.2} s", t[0], t[1]);
    assert!(bad.is_empty(), "{} not the same: {bad:#?}", bad.len());
    n
}
extern "C" { fn cloth_loosened(m: M, o: *const CFalls, fell: *const CPattern, at: List<V3>, under: List<u8>, out: *mut List<V3>) -> Text; }
/// A garment pressed in below a height, as under a waistband, let loose above it.
pub fn loosened(what: &str, f: &Fall) -> usize {
    let files = Default::default();
    let p = relay_art::cloth::fallen(f, &files).unwrap().pattern.clone();
    let (lo, hi) = p.at.iter().fold((f64::MAX, f64::MIN), |(a, b), p| (a.min(p[2]), b.max(p[2])));
    let mut n = 0;
    for (i, share) in [0.12, 0.3, 0.6, -1., 2.].iter().enumerate() {
        let z = lo + (hi - lo) * share;
        let under: Vec<bool> = p.at.iter().map(|q| q[2] < z).collect();
        let at: Vec<V3> = p.at.iter().zip(&under).map(|(q, u)| { let k = if *u { 0.9 + 0.03 * i as f64 } else { 1. }; [(q[0] * k) as f32, (q[1] * k) as f32, q[2] as f32] }).collect();
        let (mut k, mut mem) = (Keep::default(), Mem::new());
        let m: M = &mut *mem;
        let (o, _body) = told(&mut k, m, f);
        let cp = pattern(&mut k, &p);
        let mut out = super::rigs::none();
        let from = std::time::Instant::now();
        let bad = unsafe { cloth_loosened(m, &o, &cp, k.list(at.clone()), k.list(under.iter().map(|u| u8::from(*u)).collect()), &mut out) };
        let cs = from.elapsed().as_secs_f64();
        let from = std::time::Instant::now();
        let a = std::thread::scope(|s| s.spawn(|| relay_art::threads::apart(threads() as usize, || relay_art::cloth::tuck::loosened(f, &files, &at, &under)).unwrap()).join().unwrap());
        println!("  {what}, {share}: {}, Rust {:.2} s, C {cs:.2} s", match &a { Ok(Some(_)) => "loose", Ok(None) => "nothing", Err(e) => e }, from.elapsed().as_secs_f64());
        match a {
            Ok(a) => { assert!(bad.is_null(), "{what}: only the C says {}", text(bad)); let a = a.unwrap_or_default(); n += alike(&format!("{what}, {share}"), &a.iter().map(|p| p.map(f32::to_bits)).collect::<Vec<_>>(), &out.get().iter().map(|p| p.map(f32::to_bits)).collect::<Vec<_>>()) }
            Err(e) => assert_eq!(e, text(bad), "{what}"),
        }
    }
    n
}
#[allow(dead_code)] fn _whole() { let _ = (unsafe { recipe_way_RClothFall() }, null::<u8>()); }
