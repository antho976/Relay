//! What of the world is told to the C, by what `{:?}` writes of it, and the two meshes held against each other bit by bit.

use crate::solids;
pub use crate::solids::{alike, said, CMesh, List, Mem, Rng, Why};
use relay_art::recipe::Shape;
use relay_art::world::Grown;
use std::ffi::{c_char, c_void, CString};

#[repr(C)] #[derive(Clone, Copy)] pub struct Text { pub p: *const c_char, pub n: usize }
impl Text { pub fn of(s: &str) -> Text { Text { p: s.as_ptr().cast(), n: s.len() } } }
#[repr(C)] pub struct Way([u8; 0]);
#[repr(C)] pub struct Needs { of: *mut c_void, threads: u32, kept: *mut c_void, thinned: extern "C" fn(*mut c_void, *mut Mem, *const c_void, usize, *mut CMesh) -> Why }
extern "C" {
    fn recipe_read(m: *mut Mem, way: *const Way, from: Text, out: *mut c_void) -> bool;
    fn recipe_debug(m: *mut Mem, way: *const Way, of: *const c_void) -> Text;
    fn recipe_way_RGrown() -> *const Way;
    fn recipe_way_RShape() -> *const Way;
    fn room_grow(m: *mut Mem, g: *const c_void, needs: *const Needs, out: *mut CMesh) -> Why;
}
/// Every shape in a thing, to be known again by its words.
pub fn shapes(g: &Grown) -> Vec<&Shape> {
    use relay_art::world::{water::Water, Kind};
    match &g.what { Kind::Plant(p) => p.on.iter().collect(), Kind::Castle(c) => castle(c), Kind::Water(w) => match &**w { Water::Falls(f) => f.on.iter().collect(), _ => vec![] }, Kind::Ruin(r) => ruin(r), _ => vec![] }
}
fn castle(c: &relay_art::world::castle::Castle) -> Vec<&Shape> { c.on.iter().collect() }
fn ruin(r: &relay_art::world::ruin::Ruin) -> Vec<&Shape> { r.of.iter().collect() }

struct Of { shapes: Vec<(String, Shape)> }
extern "C" fn thinned(of: *mut c_void, mem: *mut Mem, s: *const c_void, most: usize, out: *mut CMesh) -> Why {
    let of = unsafe { &*of.cast::<Of>() };
    let t = unsafe { let t = recipe_debug(mem, recipe_way_RShape(), s); std::str::from_utf8(std::slice::from_raw_parts(t.p.cast(), t.n)).unwrap() };
    let s = of.shapes.iter().find(|x| x.0 == t).map(|x| &x.1).expect("a shape it was given");
    match relay_art::model::thinned(s, &Default::default(), most) { Ok(m) => { solids::put(mem, &m, out); std::ptr::null() } Err(e) => Box::leak(Box::new(CString::new(e).unwrap())).as_ptr() }
}
/// What the C needs to grow any of these, kept for good.
pub fn needs(all: &[Grown], threads: u32) -> &'static Needs {
    let of = Box::leak(Box::new(Of { shapes: all.iter().flat_map(shapes).flat_map(|s| [Some(s.clone()), Some(relay_art::world::coarser(s, 2))]).flatten().map(|s| (format!("{s:?}"), s)).collect() }));
    extern "C" { fn wild_keep(k: *mut c_void); }
    static KEPT: std::sync::LazyLock<usize> = std::sync::LazyLock::new(|| { let k = Box::leak(vec![0u128; 64].into_boxed_slice()).as_mut_ptr(); unsafe { wild_keep(k.cast()) }; k as usize });
    Box::leak(Box::new(Needs { of: (of as *mut Of).cast(), threads, kept: *KEPT as *mut c_void, thinned }))
}
thread_local! { static QUIET: std::cell::Cell<bool> = const { std::cell::Cell::new(false) }; }
/// What the Rust makes, or that it gives up.
pub fn quiet<T>(f: impl FnOnce() -> T) -> Result<T, String> {
    static ONCE: std::sync::Once = std::sync::Once::new();
    ONCE.call_once(|| { let was = std::panic::take_hook(); std::panic::set_hook(Box::new(move |i| if !QUIET.get() { was(i) })) });
    QUIET.set(true);
    let x = std::panic::catch_unwind(std::panic::AssertUnwindSafe(f));
    QUIET.set(false);
    x.map_err(|_| "it panics".into())
}
fn long() -> u64 { std::env::var("LONG").ok().and_then(|n| n.parse().ok()).unwrap_or(40) }
/// What is being made, so that one which never ends is named and not waited for.
static NOW: std::sync::Mutex<Vec<(std::time::Instant, &str, String)>> = std::sync::Mutex::new(Vec::new());
fn timed<T>(who: &'static str, g: &Grown, f: impl FnOnce() -> T) -> T {
    static ONCE: std::sync::Once = std::sync::Once::new();
    ONCE.call_once(|| { std::thread::spawn(|| loop {
        std::thread::sleep(std::time::Duration::from_secs(1));
        if let Some(l) = NOW.lock().unwrap().iter().find(|l| l.0.elapsed().as_secs() > long()) { println!("== too long and not done, {}: {}", l.1, l.2); std::process::exit(9) }
    }); });
    let t = std::time::Instant::now();
    NOW.lock().unwrap().push((t, who, format!("{g:?}")));
    let x = f();
    NOW.lock().unwrap().retain(|l| l.0 != t);
    x
}
/// Neither remembers a land or a castle here but what itself made just before: each shape is another.
#[allow(dead_code)]
pub fn seconds(g: &Grown, threads: u32) -> [f64; 2] {
    let (needs, said) = (needs(std::slice::from_ref(g), threads), format!("{g:?}"));
    let mut least = [f64::MAX; 2];
    for _ in 0..if matches!(g.what, relay_art::world::Kind::Land(_) | relay_art::world::Kind::Castle(_) | relay_art::world::Kind::Ruin(_)) { 1 } else { 3 } {
        let t = std::time::Instant::now();
        let _x = quiet(|| relay_art::world::grow(g));
        least[0] = least[0].min(t.elapsed().as_secs_f64());
        let mut mem = Mem::new(); let mut room = vec![0u128; 256]; let mut out: CMesh = unsafe { std::mem::zeroed() };
        assert!(unsafe { recipe_read(&mut *mem, recipe_way_RGrown(), Text::of(&said), room.as_mut_ptr().cast()) });
        let t = std::time::Instant::now();
        unsafe { room_grow(&mut *mem, room.as_ptr().cast(), needs, &mut out) };
        least[1] = least[1].min(t.elapsed().as_secs_f64());
    }
    least
}
/// How many numbers were held against each other; what the Rust gives up on (a list index, a sort of NaN) is not told to the C.
pub fn grown(g: &Grown, threads: u32) -> Result<usize, String> {
    // DUMP=1: what c/world/said.h and c/room/said.h are made of (tests/c_world/said.py).
    if std::env::var_os("DUMP").is_some() { println!("SAID {g:?}"); return Ok(0) }
    let Ok(x) = timed("the Rust", g, || quiet(|| relay_art::world::grow(g))) else { return Ok(0) };
    let said = format!("{g:?}");
    let mut mem = Mem::new();
    let mut room = vec![0u128; 256];
    let read = unsafe { recipe_read(&mut *mem, recipe_way_RGrown(), Text::of(&said), room.as_mut_ptr().cast()) };
    if !read { return Err(format!("the C cannot read {said}")) }
    let mut of = Of { shapes: shapes(g).into_iter().flat_map(|s| [Some(s.clone()), Some(relay_art::world::coarser(s, 2)), relay_art::model::at_level(s, g.level)]).flatten().map(|s| (format!("{s:?}"), s)).collect() };
    let needs = Needs { of: (&raw mut of).cast(), threads, kept: std::ptr::null_mut(), thinned };
    let mut out: CMesh = unsafe { std::mem::zeroed() };
    let why = timed("the C", g, || unsafe { room_grow(&mut *mem, room.as_ptr().cast(), &needs, &mut out) });
    alike(&x, why, &out).map_err(|e| format!("{e}\n    {said}"))
}
