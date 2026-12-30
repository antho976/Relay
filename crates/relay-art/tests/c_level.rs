//! `c/level` beside `Engine::level`, `src/render/stand.rs` and what an export writes of places, lands and effects: recipes run, built and laid by
//! each side alone. N=, SEED= how many made-up ones and from which on; RECIPE= some of the repository's; THREADS= the C's (2).

#[path = "c_recipe/made_place.rs"]
mod made_place;
#[path = "c_place/more.rs"]
mod more;
#[path = "c_level/asks.rs"]
mod asks;
#[path = "c_level/lines.rs"]
mod lines;
use relay_art::engine::Engine;
use relay_art::physics::place::Level;
use relay_art::Recipe;
use serde_json::{json, Value};
use std::ffi::{c_char, c_void, CStr, CString};

#[repr(C)] pub struct List<T> { p: *const T, n: usize, cap: usize }
impl<T> List<T> { pub fn get(&self) -> &[T] { if self.n == 0 { &[] } else { unsafe { std::slice::from_raw_parts(self.p, self.n) } } } pub fn none() -> List<T> { List { p: std::ptr::null(), n: 0, cap: 0 } } }
#[repr(C, align(16))] pub struct Mem([u8; 128]);
impl Mem { pub fn new() -> Box<Mem> { let mut m = Box::new(Mem([0; 128])); unsafe { mem_open(&mut *m) }; m } }
impl Drop for Mem { fn drop(&mut self) { unsafe { mem_close(self) } } }
pub type P = *const c_void;
#[repr(C)] #[derive(Clone, Copy)] pub struct Text { p: *const c_char, n: usize }
impl Text { pub fn s<'a>(&self) -> &'a str { if self.n == 0 { "" } else { unsafe { std::str::from_utf8(std::slice::from_raw_parts(self.p.cast(), self.n)).unwrap() } } } pub fn of(t: &str) -> Text { Text { p: t.as_ptr().cast(), n: t.len() } } }
#[repr(C)] struct Set { threads: u32, shelf: *const c_char }
#[repr(C)] struct File { name: *const c_char, b: List<u8> }
#[repr(C)] struct MakeWrong { line: u32, col: u32, message: *const c_char, fix: *const c_char }
#[repr(C)] struct Ask { file: *const c_char, text: *const c_char, n: usize, root: *const c_char, only: *const *const c_char, many: usize }
#[repr(C)] pub struct CJson { kind: u8, log: u8, n: usize, p: P }
#[repr(C)] pub struct Span { file: Text, line: u32, col: u32 }
#[repr(C)] struct Placed { mesh: Text, at: [f64; 3], rot: [f64; 3], kind: Text, props: CJson, span: Span }
#[repr(C)] struct Twin { xf: [[f32; 4]; 3], tint: [u8; 4] }
#[repr(C)] struct Strewn { mesh: Text, twins: List<Twin> }
#[repr(C)] struct Spray { at: [f32; 3], r: f32, much: f32 }
#[repr(C)] struct Two { is: bool, v: [f32; 2] }
#[repr(C)] struct Laid { placed: List<Placed>, strewn: List<Strewn>, seen: bool, eye: [f64; 3], look: [f64; 3], lens: f64, said: List<Text>, spray: List<Spray>, sun: Two, open: Two }
#[repr(C)] pub struct CLevel { placed: List<Placed>, of: Laid }
#[repr(C)] struct Wrong { at: Span, message: Text, fix: Text }
#[repr(C)] pub struct Out { m: *mut Mem, to: List<u8>, pretty: bool, first: bool, keyed: bool, deep: u32 }
type RecipeFn = extern "C" fn(P, *mut Mem, *const c_char, *const c_char, usize, *mut P, *mut MakeWrong) -> bool;
#[repr(C)] struct Maker { of: P, shelf: P, recipe: RecipeFn, more: [P; 8] }
#[repr(C)] pub struct Built { pub mesh: [u64; 0] }      // c: LevelBuilt, its head
extern "C" {
    fn mem_open(m: *mut Mem);
    fn mem_close(m: *mut Mem);
    fn make_open(set: *const Set) -> *mut c_void;
    fn make_close(t: *mut c_void);
    fn make_recipe(t: *mut c_void, m: *mut Mem, ask: *const Ask, out: *mut List<File>, notes: *mut List<*const c_char>, wrong: *mut MakeWrong) -> bool;
    fn ask_maker(t: *mut c_void) -> Maker;
    fn level_made(m: *mut Mem, t: *mut c_void, root: *const c_char, r: P, wrong: *mut Wrong) -> *mut c_void;
    fn level_made_done(b: *mut c_void);
    fn level_make(m: *mut Mem, b: *mut c_void, r: P, out: *mut CLevel, wrong: *mut Wrong) -> bool;
    pub fn level_asset(b: *mut c_void, name: Text, wrong: *mut [u64; 16]) -> *const Built;
    fn json_put(o: *mut Out, j: *const CJson);
}
pub fn json_to(m: *mut Mem) -> Out { Out { m, to: List::none(), pretty: false, first: true, keyed: false, deep: 0 } }
pub struct Tool(*mut c_void);
impl Tool { pub fn new() -> Tool { Tool(unsafe { make_open(&Set { threads: num("THREADS", 2), shelf: std::ptr::null() }) }) } }
impl Drop for Tool { fn drop(&mut self) { unsafe { make_close(self.0) } } }
pub fn num(k: &str, or: u32) -> u32 { std::env::var(k).ok().and_then(|n| n.parse().ok()).unwrap_or(or) }
pub fn why(p: *const c_char) -> String { if p.is_null() { String::new() } else { unsafe { CStr::from_ptr(p) }.to_string_lossy().into() } }

/// Every number and word of a level, each on a line of its own.
#[derive(Default, PartialEq)]
struct Row(Vec<String>);
impl Row {
    fn t(&mut self, w: &str, t: impl std::fmt::Display) { self.0.push(format!("{w} {t}")) }
    fn d(&mut self, w: &str, x: &[f64]) { self.0.push(format!("{w} {x:?} {:x?}", x.iter().map(|x| x.to_bits()).collect::<Vec<_>>())) }
    fn f(&mut self, w: &str, x: &[f32]) { self.0.push(format!("{w} {x:?} {:x?}", x.iter().map(|x| x.to_bits()).collect::<Vec<_>>())) }
}
fn of_rust(l: &Result<std::sync::Arc<Level>, relay_art::RecipeError>) -> Row {
    let mut o = Row::default();
    let l = match l { Err(e) => { o.t("wrong", format!("{}:{}:{} | {} | {}", e.at.file, e.at.line, e.at.col, e.message, e.fix.clone().unwrap_or_default())); return o } Ok(l) => l };
    for p in &l.placed { o.t("placed", format!("{} {} {}:{}:{} {}", p.mesh, p.kind, p.span.file, p.span.line, p.span.col, json!(p.props))); o.d("at", &p.at); o.d("rot", &p.rot) }
    l.said.iter().for_each(|s| o.t("said", s));
    if let Some((a, b, c)) = l.eye { o.d("eye", &a); o.d("look", &b); o.d("lens", &[c]) }
    for (at, r, much) in &l.spray { o.f("spray", &[at[0], at[1], at[2], *r, *much]) }
    for (w, v) in [("sun", l.sun), ("open", l.open)] { if let Some(v) = v { o.f(w, &v) } }
    for s in &l.strewn { o.t("strewn", format!("{} {}", s.mesh, s.twins.len())); for t in s.twins.iter() { o.f(&format!("twin {:?}", t.tint), t.xf.as_flattened()) } }
    o
}
fn of_c(m: *mut Mem, ok: bool, l: &CLevel, e: &Wrong) -> Row {
    let mut o = Row::default();
    if !ok { o.t("wrong", format!("{}:{}:{} | {} | {}", e.at.file.s(), e.at.line, e.at.col, e.message.s(), e.fix.s())); return o }
    for p in l.placed.get() { let mut j = json_to(m); unsafe { json_put(&mut j, &p.props) }; o.t("placed", format!("{} {} {}:{}:{} {}", p.mesh.s(), p.kind.s(), p.span.file.s(), p.span.line, p.span.col, std::str::from_utf8(j.to.get()).unwrap())); o.d("at", &p.at); o.d("rot", &p.rot) }
    assert!(l.of.placed.n == 0);
    l.of.said.get().iter().for_each(|s| o.t("said", s.s()));
    if l.of.seen { o.d("eye", &l.of.eye); o.d("look", &l.of.look); o.d("lens", &[l.of.lens]) }
    for p in l.of.spray.get() { o.f("spray", &[p.at[0], p.at[1], p.at[2], p.r, p.much]) }
    for (w, v) in [("sun", &l.of.sun), ("open", &l.of.open)] { if v.is { o.f(w, &v.v) } }
    for s in l.of.strewn.get() { o.t("strewn", format!("{} {}", s.mesh.s(), s.twins.n)); for t in s.twins.get() { o.f(&format!("twin {:?}", t.tint), t.xf.as_flattened()) } }
    o
}
/// A recipe run and laid by the C alone, and what `then` makes of it, with all that was built still there.
pub fn in_c<T>(t: &Tool, name: &str, source: &str, then: impl FnOnce(*mut Mem, *mut c_void, P, Option<&CLevel>, Row_) -> T) -> Result<T, String> {
    let mut mem = Mem::new();
    let m: *mut Mem = &mut *mem;
    unsafe {
        let k = ask_maker(t.0);
        let (file, mut r, mut no) = (CString::new(name).unwrap(), std::ptr::null(), std::mem::zeroed::<MakeWrong>());
        if !(k.recipe)(k.of, m, file.as_ptr(), source.as_ptr().cast(), source.len(), &mut r, &mut no) { return Err(why(no.message)) }
        let (mut l, mut w) = (std::mem::zeroed::<CLevel>(), std::mem::zeroed::<Wrong>());
        let b = level_made(m, t.0, std::ptr::null(), r, &mut w);
        assert!(!b.is_null(), "{}", w.message.s());
        let ok = level_make(m, b, r, &mut l, &mut w);
        let row = of_c(m, ok, &l, &w);
        // What was kept is the same again.
        if ok { let (mut again, mut w) = (std::mem::zeroed::<CLevel>(), std::mem::zeroed::<Wrong>()); let ok = level_make(m, b, r, &mut again, &mut w); assert!(of_c(m, ok, &again, &w) == row, "{name}: another when asked again") }
        let out = then(m, b, r, ok.then_some(&l), Row_(row));
        level_made_done(b);
        Ok(out)
    }
}
pub struct Row_(Row);
/// How many things were held against each other, and whether it was refused by both; none when the recipe is none.
fn hold(e: &Engine, t: &Tool, name: &str, source: &str) -> Option<Result<(usize, usize, bool), String>> {
    let r: std::sync::Arc<Recipe> = match e.recipe(name, source) { Ok(r) => r, Err(x) => { if num("TOLD", 0) > 0 { println!("{name} is none: {}:{} {}", x.at.line, x.at.col, x.message) } return None } };
    let told = |w: &str| if num("TOLD", 0) > 0 { eprintln!("{name}: {w}") };
    if let Ok(d) = std::env::var("KEEP") { std::fs::write(format!("{d}/{}", name.replace('/', "_")), source).unwrap() }
    told("by the Rust");
    let want = e.level(None, &r);
    told("by the C");
    let a = of_rust(&want);
    let b = match in_c(t, name, source, |_, _, _, _, row| row.0) { Ok(b) => b, Err(e) => return Some(Err(format!("{name}: the C has no such recipe: {e}"))) };
    if num("TOLD", 0) > 0 { a.0.iter().filter(|l| l.starts_with("wrong") || l.starts_with("said")).for_each(|l| println!("{name} {l}")) }
    if num("TOLD", 0) > 1 { a.0.iter().zip(&b.0).for_each(|(a, b)| println!("{name} Rust {a}\n{name} C    {b}")) }
    if a != b {
        let i = a.0.iter().zip(&b.0).position(|(a, b)| a != b).unwrap_or(a.0.len().min(b.0.len()));
        return Some(Err(format!("{name}: {} and {} things, first apart at {i}\n  Rust {}\n  C    {}\n{}", a.0.len(), b.0.len(), a.0.get(i).map_or("", |s| s), b.0.get(i).map_or("", |s| s), if num("SHOW", 0) > 0 { source } else { "" })))
    }
    Some(Ok((a.0.len(), want.as_ref().map_or(0, |l| l.placed.len()), want.is_err())))
}
fn all(what: &str, of: Vec<(String, String)>) {
    let (e, t) = (Engine::default(), Tool::new());
    let (mut n, mut things, mut stand, mut refused, mut none, mut bad) = (0, 0, 0, 0, 0, Vec::new());
    for (name, source) in &of { match hold(&e, &t, name, source) { None => none += 1, Some(Err(w)) => { println!("== {w}"); bad.push(name) } Some(Ok((k, p, no))) => { n += 1; things += k; stand += p; refused += no as usize } } }
    println!("{what}: {n} levels the same ({refused} of them refused in the same words), {stand} things placed, {things} things held in all; {none} no recipe; {} apart", bad.len());
    assert!(n > 0 && bad.is_empty(), "{bad:?}");
}

#[test]
fn levels_of_the_recipes() {
    let only = std::env::var("RECIPE").unwrap_or_default();
    all("recipes", ["brook", "dawn", "dusk", "street", "valley", "wood", "rooms", "world", "physics"].iter().filter(|n| n.contains(&only)).map(|n| (format!("{n}.star"), std::fs::read_to_string(format!("recipes/{n}.star")).unwrap())).chain(std::env::var("FILE").iter().map(|f| (f.rsplit('/').next().unwrap().into(), std::fs::read_to_string(f).unwrap()))).collect())
}
/// Falls on a place, of every way there is, and what goes wrong with them.
fn fallen(seed: u32) -> String {
    let mut dice = seed.wrapping_mul(0x9e37_79b9) ^ 0x77a1;
    let mut roll = |n: usize| { dice = dice.wrapping_mul(1664525).wrapping_add(1013904223); (dice >> 8) as usize % n };
    let mut t = if roll(3) == 0 { made_place::made_up_place(seed) } else { more::more(seed) };
    // Low and small: what is let go of inside a high hill sinks for minutes.
    for h in [20, 130, 6, 40, 160] { t = t.replace(&format!(", {h}, \""), ", 4, \"") }
    for w in [90, 300, 180, 320, 480, 900] { t = t.replace(&format!("world.terrain({w},"), "world.terrain(40,") }
    t += "crate = Asset(\"SM_Crate\")\ncrate.add(solid.box((.6, .5, .4)), \"Oak\")\ncrate.done(\"hull\")\njug = Asset(\"SM_Jug\")\njug.add(solid.ball(.2), \"Clay\")\njug.done(\"hull\")\n";
    let where_ = |r: &mut dyn FnMut(usize) -> usize| format!("({}, {}, {})", r(20) as i32 - 10, r(20) as i32 - 10, r(4) + 5);
    if roll(2) == 0 { t += &format!("put(crate, {})\nput(jug, {}, rot=(20, 0, 5), sound=\"clink\")\n", where_(&mut roll), where_(&mut roll)) }
    for _ in 0..1 + roll(3) {
        let at = where_(&mut roll);
        t += &match roll(9) {
            0 | 1 => format!("physics.drop([crate, jug], n={}, at={at}, seed={})\n", 1 + roll(4), roll(9)),
            2 | 3 => format!("physics.pile(crate, n={}, at={at}{})\n", 2 + roll(5), ["", ", floor=None", ", seed=4"][roll(3)]),
            4 => format!("physics.scatter([jug, crate], n={}, at={at}, wide=({}, 3))\n", 2 + roll(6), 1 + roll(5)),
            5 => "physics.settle([crate, jug])\n".into(),
            6 => "physics.settle(crate)\n".into(),
            7 => format!("physics.drop(jug, on={}, n=2)\n", ["Rock", "crate", "land", "jug"][roll(4)]),
            _ => format!("physics.drop(crate, n=3, at={at}, floor=0)\n"),
        }
    }
    t
}
#[test]
fn levels_where_things_fall() { let from = num("SEED", 0); all("made-up places with falls", (from..from + num("N", 30)).map(|i| (format!("fall{i}.star"), fallen(i))).collect()) }
const THINGS: &str = "land = Asset(\"SM_Land\")\nland.add(world.terrain(60, 6, \"hills\", seed=4, res=65), \"Ground\")\nland.done()\nk = Asset(\"SM_K\")\nk.add(solid.box((.3, .3, .3)), \"Oak\")\nk.done(\"hull\")\nun = Asset(\"SM_Un\")\nun.add(solid.box((1, 1, 1)), \"Oak\")\n";
#[test]
fn small_and_wrong_levels() {
    let own = [
        ("nothing", ""), ("one", "put(k, (0, 0, 1), rot=(1, 2, 3), weight=[1, {\"a\": None}], kind=\"Prop\")\n"), ("empty place", "world.place(land, wild=0)\n"), ("empty place, eye", "world.place(land, eye=(0, -9), look=(0, 9), wild=0)\n"),
        ("place and put", "p = world.place(land, eye=(0, -9), look=(0, 9), wild=0)\np.put(k, at=(1, 2))\nput(k, (0, 0, 9))\n"), ("off the land", "p = world.place(land, eye=(0, -9), look=(0, 9), wild=0)\np.put(k, at=(900, 2))\n"),
        ("eye off the land", "p = world.place(land, eye=(0, -900), look=(0, 9), wild=0)\np.put(k, at=(0, 2))\n"), ("eye under it", "p = world.place(land, eye=(0, -9, -50), look=(0, 9), wild=0)\np.put(k, at=(0, 2))\n"),
        ("land unfinished", "p = world.place(un, eye=(0, -9), look=(0, 9), wild=0)\n"), ("no land in it", "p = world.place(k, eye=(0, -9), look=(0, 9))\np.put(k, at=(0, 0))\n"), ("unfinished put", "p = world.place(land, wild=0)\np.put(un, at=(0, 2))\n"),
        ("unfinished falls", "physics.drop(un, n=2)\n"), ("unfinished stands", "put(un, (0, 0, 0))\nput(k, (0, 0, 3))\nphysics.settle()\n"), ("a name nobody has", "put(\"SM_Nobody\", (0, 0, 0))\nphysics.drop(k)\n"),
        ("what is walked on stays up", "w = Asset(\"SM_W\")\nw.add(solid.box((2, 2, .2)), \"Oak\")\nw.done(collide=\"mesh\")\nput(w, (0, 0, 2))\nput(k, (0, 0, 4))\nput(k, (3, 0, 4))\nphysics.settle()\n"),
        ("all of it is walked on", "w = Asset(\"SM_W\")\nw.add(solid.box((2, 2, .2)), \"Oak\")\nw.done(collide=\"none\")\nput(w, (0, 0, 2))\nphysics.settle()\n"),
        ("nothing to settle", "world.place(land, wild=0)\nphysics.settle()\n"), ("on what is not there", "physics.drop(k, on=land)\n"), ("on the land", "world.place(land, wild=0)\nphysics.drop(k, on=land, n=3)\n"),
        ("no floor", "physics.drop(k, at=(0, 0, 1), floor=None)\n"), ("sky", "p = world.place(land, eye=(0, -9), look=(0, 9), wild=0)\np.sky(\"dusk\", sun=(0, 3))\nphysics.drop(k, n=2)\n"),
        ("thousands", "p = world.place(land, eye=(0, -9), look=(0, 9), wild=0)\np.strew(k, n=9000)\np.strew({k: 1}, per_m2=2, far=(0, 40))\nphysics.pile(k, n=12, at=(0, 0, 9))\n"), ("thousands put", "for i in range(3000): put(k, (i, 0, 0), i=i)\nphysics.drop(k, at=(5, 0, 2))\n"),
    ];
    let only = std::env::var("RECIPE").unwrap_or_default();
    all("small ones", own.iter().filter(|o| o.0.contains(&only)).map(|(n, s)| (format!("{n}.star"), format!("{THINGS}{s}"))).collect())
}
#[test]
fn cameras_stand_the_same() { asks::cameras() }
#[test]
fn lines_and_cameras_of_a_picture() { lines::lines() }
#[test]
fn asks_of_a_place() { asks::asked() }

// ------------------------------------------------------------------ files
type Files = std::collections::BTreeMap<String, Vec<u8>>;
fn made_in_c(t: &Tool, name: &str, source: &str, only: &[String]) -> Result<Files, String> {
    let mut m = Mem::new();
    let (file, names): (_, Vec<CString>) = (CString::new(name).unwrap(), only.iter().map(|n| CString::new(n.as_str()).unwrap()).collect());
    let names: Vec<_> = names.iter().map(|n| n.as_ptr()).collect();
    let ask = Ask { file: file.as_ptr(), text: source.as_ptr().cast(), n: source.len(), root: std::ptr::null(), only: names.as_ptr(), many: names.len() };
    let (mut out, mut notes, mut wrong) = (List::none(), List::none(), unsafe { std::mem::zeroed::<MakeWrong>() });
    if !unsafe { make_recipe(t.0, &mut *m, &ask, &mut out, &mut notes, &mut wrong) } { return Err(format!("{}:{} {}", wrong.line, wrong.col, why(wrong.message))) }
    Ok(out.get().iter().map(|f: &File| (why(f.name), f.b.get().to_vec())).collect())
}
/// As `export` of src/service.rs puts them together.
fn made_in_rust(e: &Engine, name: &str, source: &str, only: &[String]) -> Result<(Files, Value), String> {
    use relay_art::{fx, place::out, world::land};
    let told = |e: relay_art::RecipeError| format!("{}:{} {}", e.at.line, e.at.col, e.message);
    let (r, made, _) = e.build_in(None, name, source, only).map_err(told)?;
    let (mut files, mut said) = (Files::new(), json!({}));
    let is = |n: &String| only.is_empty() || only.contains(n);
    let mut lands = Vec::new();
    for (n, l) in r.lands.iter().filter(|l| is(&l.0)) { let (f, v) = land::written(n, l).map_err(|e| format!("0:0 {n}: {e}"))?; files.extend(f); lands.push(v) }
    if !lands.is_empty() { said["landscapes"] = json!(lands) }
    let mut effects = Vec::new();
    for x in r.effects.iter().filter(|x| is(&x.name)) {
        let ask = fx::FxAsk::read(&Value::Object(x.ask.clone()), &x.name).unwrap();
        let (mut v, pictures) = fx::maps::written(&ask);
        let seats = fx::seats::seats(&ask, made.iter().map(|o| {
            let (mesh, asset) = (&o.built.finished.mesh, r.assets.iter().find(|a| a.name == o.name));
            let (mats, of) = match (asset, mesh.u32s("part")) {
                (Some(a), Some(part)) => { let mats = relay_art::build::slots(a); let of = part.iter().map(|p| a.parts.get(*p as usize).map_or(u32::MAX, |p| relay_art::build::slot_of(&mats, p)[0])).collect(); (mats, of) }
                _ => (o.built.finished.mats.clone(), mesh.u32s("mat").unwrap_or_default().to_vec()),
            };
            (o.name.as_str(), mesh, mats, of)
        }));
        if !seats.is_empty() { v["seats"] = json!(seats.iter().map(|s| s.map(|p| p.map(|x| (x as f64 * 1e4).round() / 1e4))).collect::<Vec<_>>()) }
        for (f, b) in pictures { files.entry(f).or_insert(b); }
        effects.push(v);
    }
    if !effects.is_empty() { said["effects"] = json!(effects) }
    let level = e.level(None, &r).map_err(told)?;
    if !level.placed.is_empty() { said["placed"] = json!(level.placed.iter().map(|p| json!({"asset": p.mesh, "at": p.at, "rot": p.rot, "kind": p.kind, "props": p.props, "unreal": out::there(p.at, p.rot)})).collect::<Vec<_>>()) }
    if let Some(place) = r.place.as_ref().filter(|_| only.is_empty()) {
        let low = made.iter().find(|o| o.name == place.land).map_or(0., |o| o.built.finished.mesh.positions.iter().map(|p| p[2]).fold(f32::MAX, f32::min));
        let name: String = std::path::Path::new(name).file_stem().unwrap_or_default().to_string_lossy().split(|c: char| !c.is_ascii_alphanumeric()).filter(|w| !w.is_empty()).map(|w| w[..1].to_uppercase() + &w[1..]).collect();
        let (f, v) = out::written(&name, place, &level, low, &made.iter().map(|o| (o.name.clone(), out::lamps(&o.built.finished.mesh, &relay_art::gltf::glows(&o.built.glb)))).collect(), None).unwrap();
        files.extend(f);
        said["scenes"] = json!([v]);
    }
    Ok((files, said))
}
#[test]
fn files_of_places_lands_and_effects() {
    let lamp = "lamp = Asset(\"SM_Lamp\")\nlamp.add(solid.ball(.2), \"Glow\")\nlamp.add(solid.box((.1, .1, 2)).move(at=(0, 0, -1)), \"Oak\")\nmaterial(\"Glow\", glow=\"#ffcc88\", power=30)\nlamp.done()\n";
    let log = "log = Asset(\"SM_Log\")\nlog.add(solid.box((1, .2, .2), at=(0, 0, .1)), \"Oak\")\nlog.add(solid.box((.2, 1, .2), at=(0, 0, .3)), \"Oak\")\nlog.done()\n";
    let own = [
        ("maps/old mill-2.star", format!("{THINGS}{lamp}p = world.place(land, eye=(0, -9), look=(0, 9))\np.put(lamp, at=(1, 2))\np.row([lamp], [(0, 0), (0, 20)], every=4)\np.strew(k, n=400)\np.mist((0, 5), r=6, much=.4)\np.sky(\"dusk\", sun=(30, 6), air=\"valley\")\nphysics.pile(k, n=5, at=(2, -2, 5))\n"), vec![]),
        ("dark.star", format!("{THINGS}{lamp}p = world.place(land, wild=0)\np.put(lamp, at=(1, 2))\n"), vec![]),
        ("lands.star", "a = Asset(\"SM_A\")\na.add(world.terrain(200, 30, \"valley\", seed=3, res=129, name=\"Glen\"), \"Ground\")\na.done()\nb = Asset(\"SM_B\")\nb.add(world.terrain(90, 9, \"dunes\", seed=3, res=65, name=\"Sand\"), \"Ground\")\nb.done()\n".into(), vec![]),
        ("lands.star", "a = Asset(\"SM_A\")\na.add(world.terrain(200, 30, \"valley\", seed=3, res=129, name=\"Glen\"), \"Ground\")\na.done()\nb = Asset(\"SM_B\")\nb.add(world.terrain(90, 9, \"dunes\", seed=3, res=65, name=\"Sand\"), \"Ground\")\nb.done()\n".into(), vec!["Sand".to_string()]),
        ("fires.star", format!("{log}effect(\"Camp\", \"flame\", like=\"campfire\", at=\"Oak\")\neffect(\"Orb\", \"orb\", at=[0, 0, 1], size=.3)\neffect(\"Torch\", \"flame\", like=\"torch\", at=\"SM_Log\")\n"), vec![]),
        ("one.star", format!("{log}effect(\"Orb\", \"orb\", at=[0, 0, 1], size=.3)\neffect(\"Bolt\", \"lightning\", at=[0, 0, 1], to=[1, 0, 0])\n"), vec!["Orb".to_string()]),
        ("nothing.star", log.to_string(), vec![]),
    ];
    let (e, t, only) = (Engine::default(), Tool::new(), std::env::var("RECIPE").unwrap_or_default());
    let mut asks: Vec<(String, String, Vec<String>)> = own.into_iter().map(|(n, s, o)| (n.to_string(), s, o)).collect();
    for i in num("SEED", 0)..num("SEED", 0) + num("N", 2) { asks.push((format!("fall{i}.star"), fallen(i), vec![])) }
    let (mut n, mut bytes, mut told, mut lit, mut refused, mut bad) = (0, 0, 0, 0, 0, Vec::new());
    for (name, source, some) in asks.iter().filter(|a| a.0.contains(&only)) {
        if let Err(x) = e.recipe(name, source) { println!("{name} is none: {}", x.message); continue }
        let (a, b) = (made_in_rust(&e, name, source, some), made_in_c(&t, name, source, some));
        let (a, said, b) = match (a, b) { (Ok(a), Ok(b)) => (a.0, a.1, b), (Err(a), Err(b)) if a == b => { refused += 1; continue } (a, b) => { println!("== {name}: {:?} C {:?}", a.err(), b.err()); bad.push(name); continue } };
        let level: Value = b.get("level.json").map_or(json!({}), |b| serde_json::from_slice(b).unwrap());
        if level.to_string() != said.to_string() { let (x, y) = (said.to_string(), level.to_string()); let i = x.bytes().zip(y.bytes()).position(|p| p.0 != p.1).unwrap_or(0); println!("== {name}: told apart\n {}\n C {}", x.chars().skip(i.saturating_sub(80)).take(300).collect::<String>(), y.chars().skip(i.saturating_sub(80)).take(300).collect::<String>()); bad.push(name) }
        for (f, x) in &a { if b.get(f) == Some(x) { n += 1; bytes += x.len() } else { println!("== {name}: {f} is another, {:?} bytes and {}", b.get(f).map(|b| b.len()), x.len()); bad.push(name) } }
        lit += said["scenes"][0]["lights"].as_array().map_or(0, |l| l.len());
        told += said.as_object().unwrap().values().map(|v| v.as_array().map_or(0, |a| a.len())).sum::<usize>();
    }
    println!("{n} files alike, {bytes} bytes; {told} entries told alike, {lit} lamps in them; {refused} refused in the same words");
    assert!(n + told > 0 && (lit > 0 || !only.is_empty()) && bad.is_empty(), "{bad:?}");
}
