//! What a recipe says, read by the C (c/recipe, c/call on c/star) and by the Rust: the finished description must be the same, word for
//! word as `{:?}` prints it and byte for byte as JSON, and what is wrong must be told at the same place in the same words.
//!
//! A call whose C is still to come ends a recipe there with "not in C yet"; such recipes are counted, and named with RECIPE_WANTS=1.
//! `RECIPE_NAMES=<file>` writes c/call/names.h, the names a recipe can call.
//! `RECIPE_TOLD=1` says of each recipe whether it ran, and how it ended.

use relay_art as art;
use starlark::docs::{DocItem, DocType};
use starlark::environment::Module;
use starlark::eval::Evaluator;
use starlark::syntax::AstModule;
use std::collections::BTreeMap;
use std::ffi::{c_char, c_void};

type Said = (art::Recipe, Vec<art::tex::stuff::Stuff>);
const FILE: &str = "recipe.star";

/// `eval` up to where its text has run: what comes after settles the recipe, and is held apart.
fn in_rust(source: &str) -> Result<Said, art::RecipeError> {
    let ast = AstModule::parse(FILE, source.to_owned(), &art::dialect()).map_err(|e| { let mut e = art::error(FILE, e); e.fix = art::words::python(source, &e.at).or(e.fix); e })?;
    let store = art::starlib::Store { file: FILE.to_string(), ..Default::default() };
    let globals = art::globals();
    art::unread::forget();
    let result = Module::with_temp_heap(|module| {
        let mut ev = Evaluator::new(&module);
        let _ = ev.set_max_callstack_size(200);
        ev.before_stmt_for_dap(starlark::eval::BeforeStmtFunc::from_dyn(Box::new(art::Limit::new())));
        ev.extra = Some(&store);
        ev.eval_module(ast, &globals).map(|_| ())
    });
    let stopped = result.as_ref().is_err_and(|e| e.without_diagnostic().to_string().starts_with(art::STOPPED));
    if result.is_ok() || stopped {
        if let Some(e) = art::unread::error(FILE, source, store.ran.borrow_mut().make_contiguous()) { return Err(e) }
    }
    result.map_err(|e| art::error(FILE, e))?;
    Ok((store.recipe.into_inner(), store.stuffs.into_inner()))
}

// ------------------------------------------------------------------ c/call (call.h)

#[repr(C)] #[derive(Clone, Copy)] struct Text { p: *const c_char, n: usize }
#[repr(C)] struct StarRules { steps: usize, seconds: f64, bytes: usize, calls: u32, deep: u32, nest: u32, stack: usize, file: *const c_char }
#[repr(C)] struct Span { file: Text, line: u32, col: u32 }
#[repr(C)] struct Wrong { at: Span, message: Text, fixed: bool, fix: Text }
#[repr(C)] struct Way { name: *const c_char, is: u32, how: u32, size: usize, n: usize, v: usize, parts: *const c_void, of: *const c_void }
#[repr(C, align(16))] struct Mem([u8; 128]);
extern "C" {
    fn mem_open(m: *mut Mem);
    fn mem_close(m: *mut Mem);
    fn star_rules() -> StarRules;
    fn call_run(m: *mut Mem, rules: *const StarRules, text: *const c_char, n: usize, help: *const c_void, said: *mut c_void, wrong: *mut Wrong) -> bool;
    fn recipe_debug(m: *mut Mem, way: *const Way, of: *const c_void) -> Text;
    fn call_json_text(m: *mut Mem, way: *const Way, of: *const c_void) -> Text;
    fn recipe_way_RRecipe() -> *const Way;
    fn recipe_way_RStuffs() -> *const Way;
}
// What a call asks of parts whose C is made elsewhere (CallHelp): answered by c/make, and by the Rust where there is no C yet.
#[repr(C)] struct List<T> { p: *mut T, n: usize, cap: usize }
#[repr(C)] struct RealOpt { is: bool, v: f64 }      // c: RRealOpt
#[repr(C)] struct Region { outer: List<[f64; 2]>, holes: List<List<[f64; 2]>> }      // c: CallRegion
#[repr(C)] struct RoomPiece { what: Text, kind: Text, style: Text, size: [f64; 3], n: u32, open: f64, fill: f64, age: f64, seed: u64, with: List<Text>, only: [u32; 2], detail: u8 }      // c: RRoomPiece
#[repr(C)] struct Looks { style: Text, color: ColorOpt, cloth: ColorOpt, glow: ColorOpt, age: f64, seed: u32, half: [f64; 2], kind: Text }      // c: CallLooks
#[repr(C)] struct RoomPart { part: u8, stuff: Text, mover: i32 }      // c: CallRoomPart
#[repr(C)] struct RoomMover { name: Text, at: [f64; 3], axis: [f64; 3], slides: bool, most: f64, lo: [f64; 3], hi: [f64; 3] }      // c: CallMover
#[repr(C)] struct Cover { name: Text, shape: [u64; 11] }      // c: CallPart
#[repr(C)] struct Room { parts: List<RoomPart>, mats: List<RoomPart>, movers: List<RoomMover>, covers: List<Cover>, lo: [f64; 3], hi: [f64; 3] }      // c: CallRoom
#[repr(C)] struct RoomItem { name: Text, piece: RoomPiece, looks: Looks, at: List<[f64; 4]>, size: u32 }      // c: CallItem
#[repr(C)] struct WholeRoom { items: List<RoomItem>, renders: List<[Text; 2]> }      // c: CallWhole
#[repr(C)] struct VehicleSpec { kind: Text, wrecked: bool, seed: u64, tris: u32, look: VehicleLook }      // c: RVehicleSpec
#[repr(C)] struct VehicleLook { state: u32, paint: ColorOpt, second: ColorOpt, pixels: u32 }      // c: RVehicleSpec.look
#[repr(C)] struct TextOpt { is: bool, v: Text }      // c: RTextOpt
#[repr(C)] struct ColorOpt { is: bool, v: [f64; 3] }      // c: RD3Opt
#[repr(C)] struct Look { kind: TextOpt, color: ColorOpt, wear: f64, dirt: f64, age: f64, moss: RealOpt, damp: f64, rough: RealOpt, scale: f64, seed: u32, rust: RealOpt, heat: f64, boards: RealOpt, weave: Text, under: Text }      // c: CallLook
extern "C" { fn call_read(s: *mut c_void, way: *const Way, from: Text, out: *mut c_void) -> bool; fn recipe_way_RLayers() -> *const Way; fn recipe_way_RStuff() -> *const Way; }
/// Told to the C in the words of {:?}.
unsafe fn answer<T: std::fmt::Debug>(s: *mut c_void, way: *const Way, v: &T, out: *mut c_void) {
    ASKED.set(true);
    let t = format!("{v:?}");
    assert!(call_read(s, way, Text { p: t.as_ptr().cast(), n: t.len() }, out), "the C cannot read {t}");
}
unsafe fn look(l: *const Look) -> art::tex::mats::Look {
    let (l, real) = (&*l, |r: &RealOpt| r.is.then_some(r.v));
    art::tex::mats::Look { kind: l.kind.is.then(|| text(l.kind.v).to_string()), color: l.color.is.then_some(l.color.v), wear: l.wear, dirt: l.dirt, age: l.age, moss: real(&l.moss), damp: l.damp, rough: real(&l.rough), scale: l.scale, seed: l.seed, rust: real(&l.rust), heat: l.heat, boards: real(&l.boards), weave: text(l.weave).into(), under: text(l.under).into() }
}
extern "C" { fn star_room(s: *mut c_void, bytes: usize) -> *mut c_void; fn star_fail(s: *mut c_void, how: *const c_char, ...); }
type Loop = Vec<[f64; 2]>;
unsafe fn listed<A, T>(s: *mut c_void, v: &[A], each: impl Fn(&A) -> T) -> List<T> {
    let p: *mut T = star_room(s, std::mem::size_of_val(v).max(1) / size_of::<A>().max(1) * size_of::<T>() + 16).cast();
    for (i, x) in v.iter().enumerate() { p.add(i).write(each(x)) }
    List { p, n: v.len(), cap: v.len() }
}
unsafe fn loops(s: *mut c_void, v: &[Loop]) -> List<List<[f64; 2]>> { listed(s, v, |l| listed(s, l, |p| *p)) }
unsafe fn told<T>(s: *mut c_void, r: Result<T, String>) -> Option<T> {
    r.map_err(|e| { let e = std::ffi::CString::new(e).unwrap(); star_fail(s, c"%s".as_ptr(), e.as_ptr()) }).ok()
}
unsafe fn regions_of(s: *mut c_void, v: Vec<(Loop, Vec<Loop>)>, out: *mut List<Region>) -> bool { out.write(listed(s, &v, |r| Region { outer: listed(s, &r.0, |p| *p), holes: loops(s, &r.1) })); true }
thread_local! { static ASKED: std::cell::Cell<bool> = const { std::cell::Cell::new(false) } }
unsafe fn given(s: *mut c_void, t: &str) -> Text { ASKED.set(true); let l = listed(s, t.as_bytes(), |b| *b); Text { p: l.p.cast(), n: l.n } }
fn read(t: Text) -> serde_json::Value { serde_json::from_str(text(t)).unwrap() }
unsafe extern "C" fn help_render(s: *mut c_void, ask: Text) -> bool {
    let serde_json::Value::Object(map) = read(ask) else { panic!("no object") };
    told(s, art::render::ask::Ask::read(&serde_json::Value::Object(art::render::stand::as_if(&map))).map_err(|e| format!("{e}"))).is_some()
}
fn color(c: &ColorOpt) -> Option<[f64; 3]> { c.is.then_some(c.v) }
unsafe fn looks(l: *const Looks) -> art::world::room::paint::Looks {
    let l = &*l;
    art::world::room::paint::Looks { style: text(l.style).into(), color: color(&l.color), cloth: color(&l.cloth), glow: color(&l.glow), age: l.age, seed: l.seed, half: l.half, kind: text(l.kind).into() }
}
unsafe extern "C" fn help_room(s: *mut c_void, p: *const RoomPiece, out: *mut Room) {
    use art::world::room;
    let p = &*p;
    let with = if p.with.n == 0 { Vec::new() } else { std::slice::from_raw_parts(p.with.p, p.with.n).iter().map(|t| text(*t).to_string()).collect() };
    let p = room::Piece { what: text(p.what).into(), kind: text(p.kind).into(), style: text(p.style).into(), size: p.size, n: p.n, open: p.open, fill: p.fill, age: p.age, seed: p.seed, with, only: room::shop::Only::All, detail: p.detail };
    let (all, covers) = (room::split(&p), room::soft::covers(&p));
    let [lo, hi] = all.reach(None);
    let places: Vec<u8> = (0..all.movers.len() as u8).collect();
    assert_eq!((*recipe_way_RShape()).size, 88);
    out.write(Room {
        parts: listed(s, &all.parts, |q| RoomPart { part: q.0, stuff: given(s, q.1), mover: q.2.map_or(-1, i32::from) }), mats: listed(s, &room::mats(&p), |m| RoomPart { part: m.0, stuff: given(s, m.1), mover: -1 }),
        movers: listed(s, &places, |i| { let (m, r) = (&all.movers[*i as usize], all.reach(Some(*i))); RoomMover { name: given(s, &m.name), at: m.at, axis: m.axis, slides: m.slides, most: m.most, lo: r[0], hi: r[1] } }),
        covers: listed(s, &covers, |c| { let mut o = Cover { name: given(s, c.0), shape: [0; 11] }; answer(s, recipe_way_RShape(), &c.1, o.shape.as_mut_ptr().cast()); o }), lo, hi });
}
unsafe extern "C" fn help_room_stuff(s: *mut c_void, n: Text, l: *const Looks, out: *mut c_void) -> bool { art::world::room::paint::stuff(text(n), &looks(l)).map(|m| answer(s, recipe_way_RStuff(), &m, out)).is_some() }
unsafe extern "C" fn help_room_coats(s: *mut c_void, n: Text, l: *const Looks, out: *mut c_void) -> bool { art::world::room::paint::coats(text(n), &looks(l)).map(|m| answer(s, recipe_way_RLayers(), &m.layers, out)).is_some() }
unsafe extern "C" fn help_room_sheen(s: *mut c_void, n: Text, out: *mut c_void) -> bool { art::world::room::paint::sheen(text(n)).map(|m| answer(s, recipe_way_RStuff(), &m, out)).is_some() }
unsafe extern "C" fn help_room_whole(s: *mut c_void, kind: Text, size: [f64; 2], seed: u64, out: *mut WholeRoom) {
    let w = art::world::room::plan::whole(text(kind), size, seed);
    assert_eq!((*recipe_way_RRoomPiece()).size, size_of::<RoomPiece>());
    let of = |c: Option<[f64; 3]>| ColorOpt { is: c.is_some(), v: c.unwrap_or_default() };
    out.write(WholeRoom {
        items: listed(s, &w.items, |i| { let mut piece: RoomPiece = std::mem::zeroed(); answer(s, recipe_way_RRoomPiece(), &i.piece, std::ptr::from_mut(&mut piece).cast());
            RoomItem { name: given(s, &i.name), piece, looks: Looks { style: given(s, &i.looks.style), color: of(i.looks.color), cloth: of(i.looks.cloth), glow: of(i.looks.glow), age: i.looks.age, seed: i.looks.seed, half: i.looks.half, kind: given(s, &i.looks.kind) }, at: listed(s, &i.at, |a| *a), size: i.size } }),
        renders: listed(s, &w.renders, |r| [given(s, &r.0), given(s, &r.1.to_string())]) });
}
unsafe fn spec(v: *const VehicleSpec) -> art::vehicle::Spec {
    use art::vehicle;
    let v = &*v;
    vehicle::Spec { kind: text(v.kind).into(), wrecked: v.wrecked, seed: v.seed, tris: v.tris, look: vehicle::Painted { state: vehicle::STATES[v.look.state as usize].1, paint: color(&v.look.paint), second: color(&v.look.second), pixels: v.look.pixels } }
}
extern "C" { fn call_settle(said: *mut c_void, wrong: *mut Wrong) -> bool; fn recipe_way_RTexture() -> *const Way; fn recipe_way_RCover() -> *const Way; fn recipe_way_RTiles() -> *const Way; }
extern "C" { fn recipe_way_RShape() -> *const Way; fn recipe_way_RRoomPiece() -> *const Way; }
/// The answers of c/make, but for those that have no C yet: the first of CallHelp is `render`, its eleventh to fifteenth are a room's.
fn help() -> *const c_void {
    #[repr(C)] struct Set { threads: u32, shelf: *const c_char }
    extern "C" { fn make_open(set: *const Set) -> *mut c_void; fn make_helped(tool: *mut c_void) -> *mut *const c_void; }
    thread_local! { static HELP: *const c_void = unsafe {
        let at = make_helped(make_open(&Set { threads: 1, shelf: std::ptr::null() }));
        extern "C" { fn stead_help(h: *mut c_void); }
        for (i, f) in [(0, help_render as *const c_void), (10, help_room as _), (11, help_room_stuff as _), (12, help_room_coats as _), (13, help_room_sheen as _), (14, help_room_whole as _)] { *at.add(i) = f }
        // A room's too are the C's, unless they are to be the Rust's.
        if std::env::var("RECIPE_ROOMS").is_err() { stead_help(at.cast()) }
        at.cast()
    } }
    HELP.with(|h| *h)
}

fn text<'a>(t: Text) -> &'a str { if t.n == 0 { "" } else { std::str::from_utf8(unsafe { std::slice::from_raw_parts(t.p.cast(), t.n) }).expect("good UTF-8 from C") } }

static READ: std::sync::atomic::AtomicUsize = std::sync::atomic::AtomicUsize::new(0);
type Key = [u8; 32];
#[repr(C)] struct WayPart { name: *const c_char, at: usize, of: unsafe extern "C" fn() -> *const Way, how: u32 }      // c: WayPart
#[repr(C)] struct File { path: Text, key: Key }
extern "C" {
    fn recipe_read(m: *mut Mem, way: *const Way, from: Text, out: *mut c_void) -> bool;
    fn recipe_part_key(m: *mut Mem, asset: Text, index: u32, slot: u32, slots: u32, part: *const c_void, files: *const File, n: usize) -> Key;
    fn recipe_texture_text(m: *mut Mem, t: *const c_void) -> Text;
    fn recipe_asset_key(m: *mut Mem, a: *const c_void, parts: *const Key, n: usize) -> Key;
    fn recipe_way_RAssetRecipe() -> *const Way;
    fn recipe_way_RPart() -> *const Way;
    fn recipe_files(m: *mut Mem, shape: *const c_void, out: *mut List<Text>);
}
/// Every other file has been read.
fn file_key(path: &str) -> Option<Key> { let k = *blake3::hash(path.as_bytes()).as_bytes(); (k[0] % 2 == 0).then_some(k) }
unsafe fn field(way: *const Way, of: *const c_void, name: &str) -> *const c_void {
    let parts = std::slice::from_raw_parts((*way).parts.cast::<WayPart>(), (*way).n);
    of.byte_add(parts.iter().find(|p| std::ffi::CStr::from_ptr(p.name).to_str() == Ok(name)).unwrap().at)
}
fn slot(i: usize) -> [u32; 2] { [i as u32, (i + i % 2) as u32] }
fn rust_keys(r: &art::Recipe, stuffs: &[art::tex::stuff::Stuff]) -> String {
    let mut out = String::new();
    for a in &r.assets {
        let a = art::recipe::AssetRecipe { stuffs: if a.stuffs.is_empty() && a.parts.len() % 2 == 1 { stuffs.to_vec() } else { a.stuffs.clone() }, ..a.clone() };
        let mut keys = Vec::new();
        for (i, p) in a.parts.iter().enumerate() {
            let mut read = Vec::new();
            art::solid::files_of(&p.shape, &mut read);
            let files = read.iter().filter_map(|f| Some((f.to_string(), (file_key(f)?, std::sync::Arc::new(art::rig::Figure::default()))))).collect();
            keys.push(art::cache::part_key(&a.name, i as u32, slot(i), p, &files));
            out += &format!("{read:?} {} ", art::cache::hex(&keys[i]));
        }
        out += &format!("{} {}\n", a.texture.as_ref().map_or(String::new(), art::cache::texture_text), art::cache::hex(&art::cache::asset_key(&a, &keys)));
    }
    out
}
unsafe fn c_keys(m: *mut Mem, r: *const c_void) -> String {
    let (all, asset, part) = (recipe_way_RRecipe(), recipe_way_RAssetRecipe(), recipe_way_RPart());
    let (list, mut out) = (&*field(all, r, "assets").cast::<List<u8>>(), String::new());
    for a in 0..list.n {
        let a: *const c_void = list.p.add(a * (*asset).size).cast();
        let (name, parts) = (*field(asset, a, "name").cast::<Text>(), &*field(asset, a, "parts").cast::<List<u8>>());
        let mut own = vec![0u128; (*asset).size / 16 + 1];
        std::ptr::copy_nonoverlapping(a.cast::<u8>(), own.as_mut_ptr().cast(), (*asset).size);
        // The run's stuffs lie behind its recipe.
        let own_stuffs = field(asset, own.as_ptr().cast(), "stuffs").cast_mut().cast::<[usize; 3]>();
        if (*own_stuffs)[1] == 0 && parts.n % 2 == 1 { *own_stuffs = *r.byte_add((*all).size).cast() }
        let mut keys = Vec::new();
        for i in 0..parts.n {
            let p: *const c_void = parts.p.add(i * (*part).size).cast();
            let mut read = List { p: std::ptr::null_mut(), n: 0, cap: 0 };
            recipe_files(m, field(part, p, "shape"), &mut read);
            let read: Vec<Text> = if read.n == 0 { Vec::new() } else { std::slice::from_raw_parts(read.p, read.n).to_vec() };
            let files: Vec<File> = read.iter().filter_map(|f| Some(File { path: *f, key: file_key(text(*f))? })).collect();
            let s = slot(i);
            keys.push(recipe_part_key(m, name, i as u32, s[0], s[1], p, files.as_ptr(), files.len()));
            out += &format!("{:?} {} ", read.iter().map(|t| text(*t)).collect::<Vec<_>>(), art::cache::hex(&keys[i]));
        }
        let t = *field(asset, a, "texture").cast::<*const c_void>();
        out += &format!("{} {}\n", if t.is_null() { "" } else { text(recipe_texture_text(m, t)) }, art::cache::hex(&recipe_asset_key(m, own.as_ptr().cast(), keys.as_ptr(), keys.len())));
    }
    out
}
/// What each says of a recipe: {:?}, JSON, {:?} of its stuffs, their JSON, the keys of all of it, and what it is once it is settled; or what is wrong.
type Told = Result<[String; 6], (u32, u32, String, String, Option<String>)>;
fn rust(source: &str) -> Told {
    match in_rust(source) {
        Ok((r, s)) => Ok([format!("{r:?}"), serde_json::to_string(&r).unwrap(), format!("{s:?}"), serde_json::to_string(&s).unwrap(), rust_keys(&r, &s), match art::eval(FILE, source) { Ok(r) => format!("{r:?}\n{}", serde_json::to_string(&r).unwrap()), Err(e) => format!("wrong {}:{} {} {:?}", e.at.line, e.at.col, e.message, e.fix) }]),
        Err(e) => Err((e.at.line, e.at.col, e.at.file, e.message, e.fix)),
    }
}
fn c(source: &str) -> Told {
    let mut mem = Mem([0; 128]);
    unsafe {
        mem_open(&mut mem);
        let rules = StarRules { file: c"recipe.star".as_ptr(), ..star_rules() };
        let (all, stuffs) = (recipe_way_RRecipe(), recipe_way_RStuffs());
        let mut said = vec![0u128; 8 + ((*all).size + (*stuffs).size) / 16];
        let at: *mut u8 = said.as_mut_ptr().cast();
        let mut wrong: Wrong = std::mem::zeroed();
        let ok = call_run(&mut mem, &rules, source.as_ptr().cast(), source.len(), help(), at.cast(), &mut wrong);
        let out = if ok {
            let (r, s) = (at.add(24).cast(), at.add(24 + (*all).size).cast());
            let keys = c_keys(&mut mem, r);
            let [a, b, c, d] = [recipe_debug(&mut mem, all, r), call_json_text(&mut mem, all, r), recipe_debug(&mut mem, stuffs, s), call_json_text(&mut mem, stuffs, s)].map(|t| text(t).to_string());
            // Read back from its own words it is the same.
            for (way, t) in [(all, &a), (stuffs, &c)] {
                let (z, mut again) = (std::ffi::CString::new(t.as_str()), vec![0u128; 1 + (*way).size / 16]);
                let Ok(z) = z else { continue };
                if recipe_read(&mut mem, way, Text { p: z.as_ptr(), n: t.len() }, again.as_mut_ptr().cast()) { READ.fetch_add(1, std::sync::atomic::Ordering::Relaxed); assert!(text(recipe_debug(&mut mem, way, again.as_ptr().cast())) == t, "read back apart: {source}") }
            }
            let settled = if call_settle(at.cast(), &mut wrong) { format!("{}\n{}", text(recipe_debug(&mut mem, all, r)), text(call_json_text(&mut mem, all, r))) } else { format!("wrong {}:{} {} {:?}", wrong.at.line, wrong.at.col, text(wrong.message), wrong.fixed.then(|| text(wrong.fix))) };
            Ok([a, b, c, d, keys, settled])
        } else {
            Err((wrong.at.line, wrong.at.col, text(wrong.at.file).to_string(), text(wrong.message).to_string(), wrong.fixed.then(|| text(wrong.fix).to_string())))
        };
        mem_close(&mut mem);
        out
    }
}

/// None: the same. Else where they part, or what the C has not yet.
fn apart(source: &str) -> Option<String> {
    let c = c(source);
    if let Err(e) = &c { if let Some(i) = e.3.find("not in C yet: ") { return Some(e.3[i..].to_string()) } }
    // What cannot be settled in C yet is compared as it was said.
    let half = match &c { Ok(c) => c[5].starts_with("wrong ").then(|| c[5].find("not in C yet: ")).flatten().map(|i| c[5][i..].split(" None").next().unwrap().to_string()), Err(_) => None };
    let rust = rust(source);
    if std::env::var("RECIPE_TOLD").is_ok() { match &rust { Err(e) => eprintln!("told: {}:{} {}", e.0, e.1, e.3), Ok(r) => eprintln!("ran: {}, {} bytes, {}", source.lines().next().unwrap(), r[5].len(), r[5].split("warnings: ").nth(1).unwrap_or(&r[5]).chars().take(300).collect::<String>()) } }
    if c == rust { return None }
    if let (Some(h), Ok(a), Ok(b)) = (&half, &rust, &c) { if a[..5] == b[..5] { return Some(h.clone()) } }
    Some(match (&rust, &c) {
        (Ok(a), Ok(b)) => { let k = (0..6).find(|k| a[*k] != b[*k]).unwrap(); part(["said", "said, as JSON", "stuffs", "stuffs, as JSON", "keys", "settled"][k], &a[k], &b[k]) }
        (Err(a), Err(b)) => {
            // Where a loop that never ends is caught the Rust tells by its bytecode, not by the statement: a difference of c/star's, on purpose.
            if a.3.contains("statements without finishing") && a.3 == b.3 { return None }
            // Of several names equally near the Rust takes what comes first in a hash table of its own.
            let cut = |m: &str| m.split("did you mean").next().unwrap().to_string();
            if a.3 != b.3 && a.3.contains("did you mean") && cut(&a.3) == cut(&b.3) && (a.0, a.1) == (b.0, b.1) && a.3.len().abs_diff(b.3.len()) < 12 { return None }
            format!("both wrong\n  Rust {a:?}\n  C    {b:?}")
        }
        (Ok(_), Err(b)) => format!("only the C is wrong: {b:?}"),
        (Err(a), Ok(_)) => format!("only the Rust is wrong: {a:?}"),
    })
}
fn part(what: &str, a: &str, b: &str) -> String {
    let at = a.bytes().zip(b.bytes()).take_while(|x| x.0 == x.1).count();
    let show = |s: &str| { let (mut f, mut t) = (at.saturating_sub(120).min(s.len()), (at + 100).min(s.len())); while !s.is_char_boundary(f) { f -= 1 } while !s.is_char_boundary(t) { t -= 1 } s[f..t].to_string() };
    format!("{what}, at {at}\n  Rust ..{}\n  C    ..{}", show(a), show(b))
}

// ------------------------------------------------------------------ all of a set of recipes

fn deep<T: Send + 'static>(f: impl FnOnce() -> T + Send + 'static) -> T { std::thread::Builder::new().stack_size(256 << 20).spawn(f).unwrap().join().unwrap() }
fn hold(all: Vec<(String, String)>, what: &str) {
    let many = all.len();
    let (all, next) = (std::sync::Arc::new(all), std::sync::Arc::new(std::sync::atomic::AtomicUsize::new(0)));
    let (mut later, mut bad) = (BTreeMap::<String, usize>::new(), Vec::new());
    let hands: Vec<_> = (0..2).map(|_| { let (all, next) = (all.clone(), next.clone()); std::thread::Builder::new().stack_size(256 << 20).spawn(move || {
        let (mut later, mut bad) = (Vec::new(), Vec::new());
        loop {
            let Some((name, source)) = all.get(next.fetch_add(1, std::sync::atomic::Ordering::Relaxed)) else { return (later, bad) };
            if std::env::var("RECIPE_SAY").is_ok_and(|n| n == "1" || n == *name) { eprintln!("{name}\n{source}") }
            match apart(source) { None => {} Some(w) if w.starts_with("not in C yet: ") => later.push(w[14..].to_string()), Some(w) => bad.push(format!("{name}: {w}")) }
        }
    }).unwrap() }).collect();
    for h in hands { let (l, b) = h.join().unwrap(); for l in l { *later.entry(l).or_default() += 1 } bad.extend(b) }
    let left: usize = later.values().sum();
    println!("{what}: {many}, the same {}, not in C yet {left}, apart {}; read back from their words so far {}", many - left - bad.len(), bad.len(), READ.load(std::sync::atomic::Ordering::Relaxed));
    if std::env::var("RECIPE_WANTS").is_ok() { let mut l: Vec<_> = later.into_iter().collect(); l.sort_by_key(|x| std::cmp::Reverse(x.1)); println!("  wanted: {}", l.iter().map(|x| format!("{} {}", x.0, x.1)).collect::<Vec<_>>().join(", ")) }
    if what == "written" { assert_eq!(left, 0, "a recipe of written.txt ends with \"not in C yet\"") }
    bad.sort();
    assert!(bad.is_empty(), "{} apart, such as\n{}", bad.len(), bad.iter().take(std::env::var("RECIPE_SHOW").ok().and_then(|n| n.parse().ok()).unwrap_or(12)).cloned().collect::<Vec<_>>().join("\n"));
}

fn recipes() -> Vec<(String, String)> {
    let here = std::path::Path::new(env!("CARGO_MANIFEST_DIR"));
    let listed = |d: &str, end: &str| { let mut v: Vec<_> = std::fs::read_dir(here.join(d)).unwrap().flatten().map(|f| f.path()).filter(|p| p.extension().is_some_and(|e| e == end)).collect(); v.sort(); v };
    let mut out = Vec::new();
    for p in listed("recipes", "star") { out.push((format!("recipes/{}", p.file_name().unwrap().to_string_lossy()), std::fs::read_to_string(&p).unwrap())) }
    for p in listed("tests", "rs").into_iter().chain(listed("src", "rs")).filter(|p| !p.file_name().unwrap().to_string_lossy().starts_with("c_")) {
        let (t, name) = (std::fs::read_to_string(&p).unwrap(), p.file_name().unwrap().to_string_lossy().to_string());
        for (i, s) in t.split("r#\"").skip(1).enumerate() { let s = s.split("\"#").next().unwrap(); if s.contains('(') { out.push((format!("{name}#{i}"), s.to_string())) } }
    }
    let art = std::fs::read_to_string(here.join("../../docs/ART.md")).unwrap();
    for (i, s) in art.split("```").skip(1).step_by(2).enumerate() { out.push((format!("ART.md#{i}"), s.split_once('\n').map_or("", |s| s.1).to_string())) }
    out
}

/// Every text in quotes of the tool's own sources that calls something: most are recipes of a line or a few.
fn quoted() -> Vec<(String, String)> {
    fn walk(d: &std::path::Path, out: &mut Vec<std::path::PathBuf>) { for f in std::fs::read_dir(d).unwrap().flatten() { let p = f.path(); if p.is_dir() { walk(&p, out) } else if p.extension().is_some_and(|e| e == "rs") { out.push(p) } } }
    let here = std::path::Path::new(env!("CARGO_MANIFEST_DIR"));
    let mut files = Vec::new();
    walk(&here.join("src"), &mut files); walk(&here.join("tests"), &mut files); files.sort();
    let mut out = Vec::new();
    for p in files.iter().filter(|p| !p.file_name().unwrap().to_string_lossy().starts_with("c_")) {
        let t = std::fs::read_to_string(p).unwrap();
        let (b, mut i, mut n) = (t.as_bytes(), 0, 0);
        while i < b.len() {
            match b[i] {
                b'/' if b[i..].starts_with(b"//") => while i < b.len() && b[i] != b'\n' { i += 1 },
                b'\'' if b.get(i + 2) == Some(&b'\'') => i += 3,
                b'\'' if b.get(i + 1) == Some(&b'\\') => i += 4,
                b'r' if b[i..].starts_with(b"r#\"") => i += 3 + t[i + 3..].find("\"#").unwrap_or(0) + 2,
                b'"' => {
                    let mut s = Vec::new(); i += 1;
                    while i < b.len() && b[i] != b'"' {
                        if b[i] == b'\\' && i + 1 < b.len() {
                            i += 2;
                            match b[i - 1] { b'n' => s.push(b'\n'), b't' => s.push(b'\t'), b'\n' => while i < b.len() && b[i].is_ascii_whitespace() { i += 1 }, c => s.push(c) }
                        } else { s.push(b[i]); i += 1 }
                    }
                    i += 1; n += 1;
                    let s = String::from_utf8_lossy(&s).replace("{{", "{").replace("}}", "}");
                    if s.contains('(') && s.contains(')') { out.push((format!("{}\"{n}", p.file_name().unwrap().to_string_lossy()), format!("a = Asset(\"SM_Q\")\ns = solid.box((1, 1, 1))\n{s}\n"))); if s.contains("Asset(") { out.push((format!("{}\"{n}'", p.file_name().unwrap().to_string_lossy()), s)) } }
                }
                _ => i += 1,
            }
        }
    }
    out
}
#[test]
fn quoted_ones_say_the_same() { hold(quoted(), "quoted") }

#[test]
fn recipes_say_the_same() { hold(recipes(), "recipes") }

#[test]
fn written_ones_say_the_same() {
    let all = include_str!("c_recipe/written.txt").trim_end_matches('\n').split("\n=====\n").enumerate().map(|(i, t)| (format!("written#{i}"), format!("{t}\n"))).collect();
    hold(all, "written");
}

// ------------------------------------------------------------------ wrong uses, made from each call's own arguments

const BEFORE: &str = r#"
def keep(v):
    k = type(v)
    if k == "solid": solid_of.append(a.add(v, "Kept"))
    elif k == "field": solid_of.append(a.add(s.push(v), "Kept"))
    elif k == "ramp": solid_of.append(tex.tile("T%d" % len(solid_of), tex.layer(color=v)))
    elif k in ("layer", "material"): solid_of.append(tex.tile("T%d" % len(solid_of), v))
    elif k in ("kit", "piece"): solid_of.append(a.add(v)); print(v)
    elif k == "built": v.put((1, 2, 3), 30); print(v, v.names, v.at((3, 2, 1), 45))
    elif k in ("list", "tuple", "string", "float", "int"): print(v)
    elif k == "dict": print(v.keys()); [keep(x) for x in v.values()]
solid_of = []
a = Asset("SM_A")
s = solid.box((1, 1, 1))
a.add(s, "First")
rng = Rng("x")
m = physics.sim("AN_M")
"#;
/// Figures for what the forge puts on one: with nothing yet, with bones and a plate, with a gun for a body.
const FIGURES: &str = r#"
f = Figure("SK_F")
g = Figure("SK_G")
g.bone("pelvis", at=(0, 0, 1)).bone("head", "pelvis", at=(0, 0, 1.2)).bone("hand_l", "pelvis", at=(.5, 0, 1)).bone("foot_l", "pelvis", at=(.1, 0, .1)).plate("backplate", "Bronze")
w = Figure("SK_W").gun("revolver").socket("grip_z", "gun").armor(["vambrace", "gauntlet"], "Steel")
"#;
/// What a call needs before it: all of it before each took most of the time.
fn before(line: &str) -> String {
    let on = |all: &[&str]| all.iter().any(|x| line.starts_with(x));
    let mut out = if on(&["f.", "g.", "w.", "Figure", "forge.hold", "forge.rig", "tex.suit(g"]) { FIGURES.to_string() } else { String::new() };
    if on(&["h.", "c.", "tex.body(h", "tex.body(on=h"]) || line.contains("=h") || line.contains("(h,") || line.contains(", h") { out += "h = Figure(\"SK_H\").human()\n" }
    if on(&["b.", "tex.body(b"]) { out += "b = Figure(\"SK_B\").beast(\"wolf\")\n" }
    if on(&["c."]) { out += "c = h.clip(\"Own\")\n" }
    if on(&["r."]) { out += "r = Figure(\"SK_R\")\n" }
    if on(&["m.robot("]) { out += "m = Figure(\"SK_M\").robot(\"drone\", tris=13000, number=\"\").clip(\"Own\", fps=10)\n" }
    if line.contains("(kit") { out += "kit = forge.chest((.6, .4, .4))\n" }
    out
}
/// What is put in place of an argument: too little, too much, of every wrong kind, and words nobody knows.
const INSTEAD: &[&str] = &["None", "True", "0", "-1", "1", "2", "7", "100000", "0.5", "-0.25", "1e9", "1e300", "float(\"nan\")", "float(\"inf\")", "99999999999999999999", "\"\"", "\"x\"", "\"zz\"", "\"stel\"", "\"a/b\"", "()", "[]", "(1, 2)", "(1, 2, 3)", "(0, 0, 0)",
    "[(0, 0), (1, 1)]", "[(0, 0, 0), (1, 1, 1)]", "[(0, 0), (1, 0), (1, 1), (0, 1)]", "[(0, 0, 0), (1, 0, 0), (1, 1, 0), (1, 1, 1)]", "(1, \"x\")", "{}", "{\"a\": 1}", "lambda x: x", "lambda x, y: \"w\"", "lambda: 1", "a", "s", "xf()", "rng", "len", "solid", "[1, [2, 3]]", "\"\\u00e9\\n\"", "s.push(.01)"];

/// `f(x=1, y=(2, 3))` as `f`, and its arguments; the outermost call that ends the text.
fn pieces(call: &str) -> (String, Vec<String>) {
    let b = call.as_bytes();
    let (mut deep, mut from) = (0i32, 0);
    for i in (0..b.len()).rev() { match b[i] { b')' | b']' | b'}' => deep += 1, b'(' | b'[' | b'{' => { deep -= 1; if deep == 0 { from = i; break } } _ => {} } }
    let (mut args, mut at, mut deep, mut quoted, mut lambda) = (Vec::new(), from + 1, 0i32, false, false);
    for i in from + 1..b.len() - 1 {
        match b[i] {
            b'"' => quoted = !quoted,
            _ if quoted => {}
            b'(' | b'[' | b'{' => deep += 1,
            b')' | b']' | b'}' => deep -= 1,
            b'l' if deep == 0 && call[i..].starts_with("lambda ") => lambda = true,
            b':' if deep == 0 => lambda = false,
            b',' if deep == 0 && !lambda => { args.push(call[at..i].trim().to_string()); at = i + 1 }
            _ => {}
        }
    }
    let last = call[at..b.len() - 1].trim();
    if !last.is_empty() { args.push(last.to_string()) }
    (call[..from].to_string(), args)
}
fn wrong_uses(calls: &str, seed: u32) -> Vec<(String, String)> {
    let mut out = Vec::new();
    let mut dice = seed;
    let mut roll = |n: usize| { dice = dice.wrapping_mul(1664525).wrapping_add(1013904223); (dice >> 8) as usize % n };
    for (l, line) in calls.lines().enumerate().filter(|x| !x.1.trim().is_empty() && !x.1.starts_with('#')) {
        let (of, args) = pieces(line);
        let split = |a: &String| a.split_once('=').filter(|x| !x.0.contains(['(', '"', '[', ' '])).map(|x| (x.0.to_string(), x.1.to_string()));
        let mut put = |args: &[String]| { let k = out.len(); out.push((format!("call {}.{k}", l + 1), format!("{BEFORE}{}keep({of}({}))\nkeep(1)\n", before(line), args.join(", ")))) };
        put(&args);
        let with = |i: usize, v: String| { let mut a = args.clone(); a[i] = v; a };
        for i in 0..args.len() {
            let mut less = args.clone(); less.remove(i); put(&less);
            put(&args[..i]); put(&args[i..=i]);
            let named = split(&args[i]);
            for v in INSTEAD { put(&with(i, named.as_ref().map_or(v.to_string(), |n| format!("{}={v}", n.0)))) }
            if let Some((n, v)) = named {
                put(&with(i, format!("{n}x={v}"))); put(&with(i, format!("{}={v}", &n[..n.len() - 1]))); put(&with(i, format!("x{n}={v}")));
                let mut twice = args.clone(); twice.insert(0, v.clone()); put(&twice);
                // By place, up to here.
                let placed: Vec<String> = args.iter().enumerate().map(|(k, a)| if k <= i { split(a).map_or(a.clone(), |x| x.1) } else { a.clone() }).collect(); put(&placed);
            }
            // Two at once: which of them is told.
            for _ in 0..12 { let j = roll(args.len()); let mut a = args.clone(); for k in [i, j] { let v = INSTEAD[roll(INSTEAD.len())]; a[k] = split(&args[k]).map_or(v.to_string(), |n| format!("{}={v}", n.0)) } if roll(3) == 0 { a.remove(roll(args.len())); } put(&a) }
        }
        let mut more = args.clone(); more.push("nothing=1".into()); put(&more);
        let mut much = vec!["1".to_string(); 24]; much.extend(args.iter().cloned()); put(&much); put(&[]);
    }
    out
}
/// What is written to be right is.
#[test]
fn the_calls_themselves_are_right() {
    let whole = |t: String| t.lines().take_while(|l| *l != "# wrong as they stand").map(str::to_string).collect::<Vec<_>>();
    let bad: Vec<_> = [whole(calls()), whole(forged()), whole(worn()), whole(bodies()), whole(clips()), whole(cloths())].concat().iter().filter(|l| !l.trim().is_empty() && !l.starts_with('#')).filter_map(|l| in_rust(&format!("{BEFORE}{}keep({l})\n", before(l))).err().map(|e| format!("{l}: {}", e.message))).collect();
    assert!(bad.is_empty(), "{}", bad.join("\n"));
}
/// Weapons, guns and fittings (c/call/forge.c, arms.c, guns.c).
fn forged() -> String { include_str!("c_recipe/forged.txt").to_string() }
#[test]
fn wrong_uses_of_the_forge() { hold(wrong_uses(&forged(), std::env::var("RECIPE_SEED").ok().and_then(|s| s.parse().ok()).unwrap_or(7)), "wrong uses of the forge") }
/// And what a figure is given of it (worn.c, figure.c).
fn worn() -> String { include_str!("c_recipe/worn.txt").to_string() }
#[test]
fn wrong_uses_on_a_figure() { hold(wrong_uses(&worn(), std::env::var("RECIPE_SEED").ok().and_then(|s| s.parse().ok()).unwrap_or(7)), "wrong uses on a figure") }
/// The rest of a figure's own calls (figure.c, person.c, panel.c, seams.c, garb.c), and what is done to a clip (clip.c, acts.c, roams.c).
fn bodies() -> String { include_str!("c_recipe/figure.txt").to_string() }
fn clips() -> String { include_str!("c_recipe/clip.txt").to_string() }
#[test]
fn wrong_uses_of_a_figure() { hold(wrong_uses(&bodies(), std::env::var("RECIPE_SEED").ok().and_then(|s| s.parse().ok()).unwrap_or(7)), "wrong uses of a figure") }
#[test]
fn wrong_uses_of_a_clip() { hold(wrong_uses(&clips(), std::env::var("RECIPE_SEED").ok().and_then(|s| s.parse().ok()).unwrap_or(7)), "wrong uses of a clip") }
/// Cloth, garments and what is sewn on them, a suit, straps, shoes and gloves (cloth.c, sew.c, suit.c, fitted.c). `PART` of `PARTS` of them.
fn cloths() -> String { include_str!("c_recipe/cloth.txt").to_string() }
fn share(all: Vec<(String, String)>) -> Vec<(String, String)> {
    let is = |n: &str, or: usize| std::env::var(n).ok().and_then(|s| s.parse().ok()).unwrap_or(or);
    all.into_iter().enumerate().filter(|x| x.0 % is("PARTS", 1) == is("PART", 0)).map(|x| x.1).collect()
}
#[test]
fn wrong_uses_of_cloth() {
    // A cloth laid out point by point that is a thousand kilometres wide the Rust has no room for; the C says so in words.
    let huge = |t: &str| t.contains("lay=") && ["1e9", "1e300", "9999", "100000", "\"inf\""].iter().any(|x| t[BEFORE.len()..].contains(x));
    let all = share(wrong_uses(&cloths(), std::env::var("RECIPE_SEED").ok().and_then(|s| s.parse().ok()).unwrap_or(7)));
    let (large, all): (Vec<_>, Vec<_>) = all.into_iter().partition(|x| huge(&x.1));
    for (n, t) in &large { assert!(c(t).is_err(), "{n} runs in C") }
    println!("{} ask for more cloth than there is room for, told in C", large.len());
    // A hole ten kilometres away makes the ground so wide, whatever the sheet is: the Rust lays the sheet, the C says it is too much.
    for (far, large) in [(9990, false), (10010, true)] {
        let t = format!("{BEFORE}keep(cloth.sheet([(0, 0), (.6, 0), (.6, .4), (0, .4)], holes=[[({far}, 0), ({far}.1, 0), ({far}, .1)]], lay=lambda u, v: (u, v, 1), pin=\"corners\", step=.2))\n");
        match c(&t) { Ok(_) => assert!(!large, "a hole {far} m away runs in C"), Err(e) => assert!(large && e.3.contains("is more points"), "a hole {far} m away: {}", e.3) }
        if !large { assert!(apart(&t).is_none(), "a hole {far} m away: {:?}", apart(&t)) }
    }
    // What another is made from stays as it was, whichever of the two is kept first.
    let mut all = all;
    for on in ["cloth.wear(\"shirt\", on=h)", "cloth.wear(\"dress\", on=h, torn=.3)", "cloth.skirt(on=h, tiers=2)", "cloth.frill(\"cuff\", on=h)"] {
        for more in ["frill(\"hem\", tiers=2)", "row(\"star4\", n=5)", "row(solid.ball(.01), \"waist\")", "ribbon(along=\"hem\", w=.02)", "at((0, 0, 1))", "scale(2)"] {
            for keep in ["keep(x)\nkeep(y)", "keep(y)\nkeep(x)", "keep(y)\nkeep(z)\nkeep(x)"] { all.push((format!("{on} and its {more}, {keep:?}"), format!("{BEFORE}h = Figure(\"SK_H\").human()\nx = {on}\ny = x.{more}\nz = x.{more}\n{keep}\nkeep(1)\n"))) }
        }
    }
    hold(all, "wrong uses of cloth")
}
/// Every garment by every word for it, of every rank, with each thing a tailor may put on it said to be there, not to be there, or in a colour.
#[test]
fn every_garment() {
    let mut out = Vec::new();
    let mut put = |t: String| { let k = out.len(); let l = format!("{t}, on=h"); out.push((format!("garment {k}"), format!("{BEFORE}{}keep({t}))\nkeep(1)\n", before(&l)))) };
    let kinds = "shirt tshirt jacket coat vest trousers shorts dress shawl apron neckcloth neckerchief waistcoat breeches pants jeans blouse gown greatcoat overcoat tee wrap cravat stock jabot kerchief bodice doublet tailcoat pinafore robe tunic hose skirt".split(' ');
    let words = "sleeve leg neck ease wide long skirt open collar hood cuffs band placket torn pockets flaps lapels fly yoke loops fit folds plain trim epaulettes sash belted braces laced underskirt patched fabric t".split(' ');
    for kind in kinds {
        for word in words.clone() { for v in ["True", "False", "0", ".05", ".9", "\"red\"", "\"down\"", "\"hip\"", "\"loose\"", "\"leather\""] { put(format!("cloth.wear({kind:?}, on=h, {word}={v}")) } }
        for who in ["officer's ", "naval ", "old_soldier's-", "The Admiral's ", "infantry ", "dress coat ", "plain "] { for more in ["", ", trim=False", ", trim=True", ", trim=\"silver\"", ", trim=\"#112233\", sash=False", ", belted=\"white\", epaulettes=False, plain=True"] { put(format!("cloth.wear(\"{who}{kind}\", on=h{more}")) } }
    }
    hold(share(out), "garments");
}
/// Robots, on a figure, in a clip and by themselves (robot.c).
fn robots() -> String { include_str!("c_recipe/robots.txt").to_string() }
#[test]
fn wrong_uses_of_robots() { hold(wrong_uses(&robots(), std::env::var("RECIPE_SEED").ok().and_then(|s| s.parse().ok()).unwrap_or(7)), "wrong uses of robots") }
/// Every kind by each of its names, in each paint and light, and all that each does.
#[test]
fn every_robot() {
    let mut out = Vec::new();
    let mut put = |t: String| { let k = out.len(); out.push((format!("robot {k}"), format!("{BEFORE}{t}\nkeep(1)\n"))) };
    for kind in "drone quad flier spider crawler humanoid android soldier mech walker Drone robot".split(' ') { put(format!("r = Figure(\"SK_R\").robot({kind:?}, tris=31000)\nkeep(forge.robot({kind:?}, tris=31000))")) }
    for paint in "olive sand white grey navy red yellow orange black teal #123456 pink".split(' ') { for glow in "cyan amber red green white violet #0f0".split(' ').take(if paint == "olive" { 9 } else { 1 }) { put(format!("r = Figure(\"SK_R\").robot(\"quad\", tris=13000, paint={paint:?}, glow={glow:?})\nq = Figure(\"SK_Q\").robot(\"drone\", tris=13000, trim={paint:?}, mark={paint:?}, glow=\"amber\")")) } }
    for kind in ["drone", "spider", "humanoid", "mech"] { for act in "idle hover stand walk fly run attack fire strike shut_down shutdown power_down off".split(' ') {
        put(format!("r = Figure(\"SK_R\").robot({kind:?}, tris=31000)\nc = r.clip(\"A\", fps=8).robot({act:?})\nd = r.clip(\"B\", seconds=1.3, loop=True, fps=8).key(\"root\", 0, rot=(0, 0, 1)).robot({act:?}, much=.4).robot(\"walk\", travel=True, seconds=1)"));
    } }
    put("r = Figure(\"SK_R\")\nr.bone(\"a\")\nr.robot(\"mech\")".into());
    put("r = Figure(\"SK_R\")\nc = r.clip(\"A\").robot(\"idle\")".into());
    hold(out, "robots");
}
/// Every ready piece, alone and with others, on a tall and a small one; every helmet and hat; every weapon in each hand and on bones of its own.
#[test]
fn everything_on_a_figure() {
    let mut out = Vec::new();
    let mut put = |t: String| { let k = out.len(); out.push((format!("figure {k}"), format!("{BEFORE}{FIGURES}{t}\nkeep(1)\n"))) };
    for piece in "gorget breastplate backplate plackart faulds belt tasset rerebrace vambrace couter pauldron gauntlet fingers cuisse greave poleyn sabaton helm mask full torso arms legs light".split(' ') {
        for side in ["", "_l", "_r"] { for of in ["f", "g"] { for more in ["", ", flutes=6, rim=.01, thick=.01, cusp=.02, keel=.1, border=.1, out=.1, lames=3", ", straps=0, strap=\"X\", under=False", ", every=True, roped=.3, head=\"flat\", trim=\"Gold\""] { put(format!("{of}.armor([{piece:?} + {side:?}, \"belt\"], \"Steel\"{more})")); put(format!("{of}.plate({piece:?} + {side:?}, \"Steel\"{more})")) } } }
    }
    for of in ["f", "g", "w"] { for kind in ["armet", "sallet", "bascinet", "barbute", "great", "pot"] { for open in ["0", "25"] { put(format!("{of}.helmet({kind:?}, \"Steel\", open={open}).armor([\"mask\", \"helm\"], \"Iron\")")) } } }
    for kind in "toque fez top brimmed witch beret beanie cap boater crown circlet kerchief".split(' ') { for more in ["", ", tall=.1", ", brim=.1", ", band=.02", ", band=0", ", swags=3", ", points=5", ", gems=False", ", sides=forge.medallion(), front=forge.ornament(\"star\")"] { put(format!("w.hat({kind:?}, \"Felt\"{more})")); put(format!("g.armor([\"sabaton\", \"gauntlet\", \"gorget\"], \"Steel\").socket(\"grip_l\", \"hand_l\")\nforge.hold(g, forge.shield())\ng.helmet(\"sallet\", \"Iron\", open=20).hat(\"cap\", \"Red\", sides=forge.tassel()).hat({kind:?}, \"Felt\"{more})")) } }
    for (weapon, kinds) in [("axe", "hatchet bearded francisca broad double felling"), ("mace", "flanged morningstar ball club"), ("hammer", "war maul lucerne mallet"), ("spear", "leaf winged pike javelin trident"), ("halberd", "halberd poleaxe glaive partisan bill"),
        ("dagger", "rondel stiletto parrying kris bowie karambit"), ("bow", "longbow flatbow recurve horse"), ("arrow", "bodkin fire bolt"), ("crossbow", "hunting heavy hand"), ("staff", "gnarled crook orb crystal crescent quarter"), ("shield", "round heater kite tower buckler")] {
        for kind in kinds.split(' ') { for dress in ["plain", "ornate"] {
            let w = format!("forge.{weapon}({kind:?}, dress={dress:?})");
            put(format!("forge.rig(f, {w})"));
            for more in ["", ", \"left\"", ", \"right\"", ", both=True", ", \"left\", both=False"] { put(format!("forge.hold(g, {w}{more})")) }
        } }
    }
    for kind in ["pistol", "revolver", "rifle", "shotgun", "smg", "sniper", "flintlock", "scifi", "western", "pump"] { for more in ["", ", still=\"SM_S\", size=512", ", clips=\"fire\", detail=\"high\", wear=.9"] { put(format!("f.gun({kind:?}{more}).hat(\"fez\", \"Felt\")")) } }
    hold(out, "on a figure");
}
/// Each kind by each of its names, in each dress, with what is asked of one and what it is painted with.
#[test]
fn every_weapon_and_its_paint() {
    let mut out = Vec::new();
    let mut put = |t: String| { let k = out.len(); out.push((format!("weapon {k}"), format!("{BEFORE}{t}keep(g); keep(1)\n"))) };
    for (weapon, kinds) in [("axe", "hatchet hand bearded viking skeggox francisca throwing broad dane double labrys felling lumber"), ("mace", "flanged gothic pernach morningstar ball knobbed club cudgel"), ("hammer", "war horseman maul sledge lucerne beak mallet wooden"),
        ("spear", "leaf hewing winged lugged pike long javelin throwing trident fork"), ("halberd", "halberd swiss poleaxe pollaxe glaive guandao partisan spontoon bill voulge"), ("dagger", "rondel rondelle stiletto parrying quillon kris ritual bowie survival karambit claw"),
        ("bow", "longbow war flatbow hunting recurve elven horse mongol"), ("arrow", "bodkin war broadhead hunting barbed swallowtail blunt bird fire flaming bolt quarrel"), ("crossbow", "hunting light heavy arbalest siege windlass hand pistol"),
        ("staff", "gnarled druid crook shepherd orb globe crystal shard crescent moon quarter plain"), ("shield", "round viking heater knight kite norman tower scutum pavise buckler small")] {
        for kind in kinds.split(' ') { for dress in ["plain", "fine", "ornate"] {
            let g = format!("g = forge.{weapon}({kind:?}, dress={dress:?})\n");
            put(format!("{g}keep(forge.grips(g))\nkeep(forge.moving(g))\nfor n in forge.moving(g).keys(): keep(forge.moving(g, n))\n"));
            for more in ["", ", trim=\"steel\", wood=\"pine\", engrave=\"knot\", wear=1, dirt=1, age=1, seed=77", ", trim=\"copper\", wood=\"#604020\", leather=\"#101010\", engrave=\"star\", wear=0, dirt=0, age=0, gem=\"#ffffff\"", ", color=\"#a02020\", engrave=False, glow=\"#00ff00\", seed=4000000000", ", engrave=\"moon\", trim=\"iron\""] { put(format!("{g}keep(forge.paint(g{more}))\n")) }
            if weapon == "shield" { for field in "plain halves quarters cross chevron bands rays".split(' ') { put(format!("{g}keep(forge.paint(g, field={field:?}, color=\"#206030\", second=\"#e0e0e0\", wear=.7, seed=3))\n")) } }
        } }
    }
    for kind in ["pistol", "revolver", "rifle", "shotgun", "smg", "sniper", "flintlock", "scifi", "western", "pump", "cowboy", "Sixshooter", "pump-action", "blaster", "Riot Gun", "machine pistol"] {
        for more in ["", ", wear=\"old\", finish=\"gold\", grip=\"ivory\"", ", wear=0, finish=\"steel\", grip=\"wood\", seed=9", ", length=\"long\", detail=\"low\", finish=\"white\", wear=1"] { put(format!("g = forge.gun({kind:?}{more})\nkeep(forge.paint(g))\n")) }
        for fit in ["scope", "reddot", "silencer", "foregrip", "torch", "sling", "longmag", "bipod"] { put(format!("g = forge.gun({kind:?}, fit={fit:?})\n")) }
    }
    // What nobody painted of it, on a thing that is painted and on one that is not.
    for g in ["forge.strap([(0, 0, .5), (0, .4, .5)], on=s, sewn=True)", "forge.strap([(0, 0, 0), (0, .4, 0)], of=\"webbing\", ends=\"rivets\")", "forge.wire([(0, 0, .5), (0, .4, .5)], on=s)", "forge.sword(\"rapier\")", "forge.scabbard(\"arming\")", "forge.quiver()", "forge.chest()", "forge.clock()", "forge.switch(\"ON\")",
        "forge.medallion()", "forge.ornament(\"crest\")", "forge.shield(\"kite\")", "forge.staff(\"orb\", dress=\"fine\")", "forge.gun(\"rifle\")", "forge.nameplate(\"A\")", "forge.fasten(s, s.move((0, 0, 1)))", "forge.burner()"] {
        for of in ["{\"First\": \"steel\"}", "{\"First\": \"steel\", \"Strap\": \"oak\", \"Brass\": \"gold\", \"Steel\": \"iron\"}"] { out.push((format!("painted {g}"), format!("{BEFORE}a.add({g}, at=(0, 0, 2))\nb = Asset(\"SM_B\")\nb.add({g})\na.texture({of})\na.add({g}, at=(0, 0, 3))\nkeep(1)\n"))) }
    }
    hold(out, "weapons");
}
fn calls() -> String { include_str!("c_recipe/calls.txt").to_string() }
#[test]
fn wrong_uses_are_told_the_same() { hold(wrong_uses(&calls(), std::env::var("RECIPE_SEED").ok().and_then(|s| s.parse().ok()).unwrap_or(7)), "wrong uses") }

/// Places: wrong uses of their calls, and made-up ones with all that they have by themselves. SEED=, N=.
#[test]
fn places_are_told_the_same() { hold(wrong_uses(include_str!("c_recipe/places.txt"), std::env::var("RECIPE_SEED").ok().and_then(|s| s.parse().ok()).unwrap_or(7)), "wrong uses of a place") }
#[path = "c_recipe/made_place.rs"]
mod made_place;
use made_place::made_up_place;
#[test]
fn made_up_places_say_the_same() {
    let n = |k: &str, or: u32| std::env::var(k).ok().and_then(|s| s.parse().ok()).unwrap_or(or);
    let from = n("SEED", 0);
    let all: Vec<_> = (from..from + n("N", 60)).map(|i| (format!("place {i}"), made_up_place(i))).collect();
    let ran = all.iter().filter(|a| in_rust(&a.1).map_err(|e| if std::env::var("RECIPE_TOLD").is_ok() { eprintln!("{} {}:{} {}", a.0, e.at.line, e.at.col, e.message) }).is_ok()).count();
    println!("made-up places that run: {ran} of {}", all.len());
    hold(all, "made-up places");
}

// ------------------------------------------------------------------ the names there are

fn names() -> String {
    let all = &art::words::words();
    let list = |n: &[String]| n.iter().map(|x| format!("\"{x}\"")).collect::<Vec<_>>().join(", ");
    let mut out = "// The names a recipe can call, as the Rust's own list has them. Written by tests/c_recipe.rs (RECIPE_NAMES=): not to be changed by hand.\n".to_string();
    let (mut spaces, mut kinds) = (String::new(), String::new());
    for (k, n) in &all.spaces { out += &format!("static const char *const IN_{k}[] = {{{}}};\n", list(n)); spaces += &format!("{{\"{k}\", IN_{k}, {}}}, ", n.len()) }
    for (k, n) in &all.kinds { out += &format!("static const char *const ON_{k}[] = {{{}}};\n", list(n)); kinds += &format!("{{\"{k}\", ON_{k}, {}}}, ", n.len()) }
    let own = starlark::environment::GlobalsBuilder::extended_by(&[starlark::environment::LibraryExtension::StructType, starlark::environment::LibraryExtension::Json, starlark::environment::LibraryExtension::Map,
        starlark::environment::LibraryExtension::Filter, starlark::environment::LibraryExtension::Partial]).build().documentation();
    let alone: Vec<String> = art::globals().documentation().members.into_iter().filter(|(n, d)| !matches!(d, DocItem::Module(_)) && n != "pi" && (!own.members.contains_key(n) || n == "print")).map(|x| x.0).collect();
    out += &format!("static const char *const BY_ITSELF[] = {{{}}};\n", list(&alone));
    // Kinds that no mistake lists, for what the C has not of them yet.
    out + &format!("const CallNames call_SPACES[] = {{{spaces}}};\nconst CallNames call_KINDS[] = {{{kinds}}};\nconst CallNames call_ALONE = {{\"\", BY_ITSELF, {}}};\nconst size_t call_N_SPACES = {}, call_N_KINDS = {};\n", alone.len(), all.spaces.len(), all.kinds.len()) + &things()
}
/// The words for things, which mistakes list and the C looks up.
fn things() -> String {
    use art::ornament::motif;
    use art::tex::{grain, mats, words};
    let list = |n: &[&str]| n.iter().map(|x| format!("\"{x}\"")).collect::<Vec<_>>().join(", ");
    let one = |name: &str, n: &[&str]| format!("static const char *const OF_{name}[] = {{{}}};\nconst CallNames call_{name} = {{\"\", OF_{name}, {}}};\n", list(n), n.len());
    let mut out = one("PAINTS", &words::all()) + &one("GRAINS", &grain::names()) + &one("WEAVES", &mats::WEAVES) + &one("MARKS", &mats::MARKS) + &one("BANDS", &motif::BANDS) + &one("FILLS", &motif::FILLS) + &one("ROUNDS", &motif::ROUNDS) + &one("FAMILIES", &art::ornament::rank::names());
    for (n, k) in mats::KINDS { out += &format!("static const char *const SORT_{n}[] = {{{}}};\n", list(k)) }
    out += &format!("const CallNames call_SORTS[] = {{{}}};\nconst size_t call_N_SORTS = {};\n", mats::KINDS.iter().map(|(n, k)| format!("{{\"{n}\", SORT_{n}, {}}}", k.len())).collect::<Vec<_>>().join(", "), mats::KINDS.len());
    let c = art::render::material::COLORS;
    out + &format!("const char *const call_COLORS[][2] = {{{}}};\nconst size_t call_N_COLORS = {};\n", c.iter().map(|c| format!("{{\"{}\", \"{}\"}}", c.0, c.1)).collect::<Vec<_>>().join(", "), c.len())
}
#[test]
fn the_names_are_the_rusts() {
    let names = deep(names);
    if let Ok(p) = std::env::var("RECIPE_NAMES") { std::fs::write(p, &names).unwrap(); return }
    let here = std::path::Path::new(env!("CARGO_MANIFEST_DIR"));
    assert!(std::fs::read_to_string(here.join("c/call/names.h")).unwrap() == names, "RECIPE_NAMES=c/call/names.h writes them anew");
    let _ = DocType::from_starlark_value::<art::star_solid::SolidValue>;
}

/// `c_recipe speed --ignored --nocapture`: how long each takes from a recipe's text to all that it settles, one thread and eight; for the
/// recipes that ask this test for nothing, whose answers go through text.
#[test]
#[ignore = "a reading, not a test"]
fn speed() {
    fn run_c(source: &str) -> bool {
        let mut mem = Mem([0; 128]);
        unsafe {
            mem_open(&mut mem);
            let rules = StarRules { file: c"recipe.star".as_ptr(), ..star_rules() };
            let (mut said, mut wrong) = (vec![0u128; 8 + ((*recipe_way_RRecipe()).size + (*recipe_way_RStuffs()).size) / 16], std::mem::zeroed());
            let ok = call_run(&mut mem, &rules, source.as_ptr().cast(), source.len(), help(), said.as_mut_ptr().cast(), &mut wrong) && call_settle(said.as_mut_ptr().cast(), &mut wrong);
            mem_close(&mut mem);
            ok
        }
    }
    let run_rust = |s: &str| art::eval(FILE, s).is_ok();
    let own: Vec<_> = recipes().into_iter().filter(|r| { ASKED.set(false); run_c(&r.1) && !ASKED.get() }).collect();
    let took = |f: &dyn Fn()| (0..15).map(|_| { let t = std::time::Instant::now(); f(); t.elapsed().as_secs_f64() * 1e3 }).fold(f64::MAX, f64::min);
    let (mut a, mut b) = (0., 0.);
    for (name, s) in &own { let (r, c) = (took(&|| { run_rust(s); }), took(&|| { run_c(s); })); a += r; b += c; if r > 1. { println!("{name}: {r:.3} ms, C {c:.3} ms") } }
    println!("{} recipes, one thread: {a:.3} ms, C {b:.3} ms", own.len());
    let eight = |f: &(dyn Fn(&str) -> bool + Sync)| took(&|| std::thread::scope(|t| for _ in 0..8 { t.spawn(|| for (_, s) in &own { f(s); }); }));
    println!("eight threads, each all of them: {:.3} ms, C {:.3} ms", eight(&run_rust), eight(&run_c));
}
