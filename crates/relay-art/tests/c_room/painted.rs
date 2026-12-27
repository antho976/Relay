//! How a piece is painted, and whole rooms.
use crate::both::{Text, Way};
use crate::solids::Mem;
use relay_art::world::room::{paint, plan};
use std::ffi::c_void;

#[repr(C)] #[derive(Clone, Copy)] struct Opt { is: bool, v: [f64; 3] }
#[repr(C)] #[derive(Clone, Copy)] struct Looks { style: Text, color: Opt, cloth: Opt, glow: Opt, age: f64, seed: u32, half: [f64; 2], kind: Text }
#[repr(C)] struct Many<T> { p: *const T, n: usize, room: usize }
impl<T> Many<T> { fn all(&self) -> &[T] { if self.n == 0 { &[] } else { unsafe { std::slice::from_raw_parts(self.p, self.n) } } } }
extern "C" {
    fn recipe_read(m: *mut Mem, way: *const Way, from: Text, out: *mut c_void) -> bool;
    fn recipe_debug(m: *mut Mem, way: *const Way, of: *const c_void) -> Text;
    fn recipe_way_RLayers() -> *const Way;
    fn recipe_way_RStuff() -> *const Way;
    fn recipe_way_RRoomPiece() -> *const Way;
    fn room_stuff(m: *mut Mem, name: Text, l: *const Looks, out: *mut c_void) -> bool;
    fn room_sheen(name: Text, out: *mut c_void) -> bool;
    fn room_coats(m: *mut Mem, name: Text, l: *const Looks, out: *mut c_void) -> bool;
    fn room_whole(m: *mut Mem, kind: Text, size: [f64; 2], seed: u64, out: *mut Plan);
}
#[repr(C)] struct Item { name: Text, piece: Piece, looks: Looks, at: Many<[f64; 4]>, size: u32 }
#[repr(C)] struct Ask { name: Text, ask: Text }
#[repr(C)] struct Plan { items: Many<Item>, renders: Many<Ask> }
// `RRoomPiece` of c/recipe, as plain bytes: only read by the C itself.
#[repr(C)] struct Piece { what: Text, kind: Text, style: Text, size: [f64; 3], n: u32, open: f64, fill: f64, age: f64, seed: u64, with: Many<Text>, only: [u32; 2], detail: u8 }

fn text(t: Text) -> String { if t.n == 0 { String::new() } else { unsafe { String::from_utf8_lossy(std::slice::from_raw_parts(t.p.cast(), t.n)).into() } } }
fn told(l: &paint::Looks) -> Looks {
    let o = |c: Option<[f64; 3]>| Opt { is: c.is_some(), v: c.unwrap_or([f64::NAN; 3]) };
    Looks { style: Text::of(&l.style), color: o(l.color), cloth: o(l.cloth), glow: o(l.glow), age: l.age, seed: l.seed, half: l.half, kind: Text::of(&l.kind) }
}
/// What the Rust printed, read and printed by the C; then what the C made.
fn hold(what: &str, way: *const Way, rust: &str, c: *const c_void) -> Result<usize, String> {
    let mut m = Mem::new(); let mut raw = vec![0u128; 256];
    let a = unsafe { if !recipe_read(&mut *m, way, Text::of(rust), raw.as_mut_ptr().cast()) { return Err(format!("{what}: the C cannot read {rust}")) } text(recipe_debug(&mut *m, way, raw.as_ptr().cast())) };
    let b = text(unsafe { recipe_debug(&mut *m, way, c) });
    if a == b { return Ok(a.len()) }
    let i = a.bytes().zip(b.bytes()).position(|(a, b)| a != b).unwrap_or(a.len().min(b.len()));
    let cut = |s: &str| String::from_utf8_lossy(&s.as_bytes()[i.saturating_sub(200)..(i + 120).min(s.len())]).to_string();
    Err(format!("{what}: apart at {i}\n rust .. {}\n c    .. {}", cut(&a), cut(&b)))
}
pub fn painted(name: &str, l: &paint::Looks) -> Result<usize, String> {
    let k = told(l); let what = format!("{name} {l:?}"); let mut n = 1; let mut m = Mem::new();
    let mut of = |rust: Option<String>, way, make: &mut dyn FnMut(&mut Mem, *mut c_void) -> bool| -> Result<(), String> {
        let mut raw = vec![0u128; 256]; let had = make(&mut m, raw.as_mut_ptr().cast());
        if had != rust.is_some() { return Err(format!("{what}: the C has one: {had}")) }
        if let Some(r) = rust { n += hold(&what, way, &r, raw.as_ptr().cast())? }
        Ok(())
    };
    unsafe {
        of(paint::stuff(name, l).map(|s| format!("{s:?}")), recipe_way_RStuff(), &mut |m, o| room_stuff(m, Text::of(name), &k, o))?;
        of(paint::sheen(name).map(|s| format!("{s:?}")), recipe_way_RStuff(), &mut |_, o| room_sheen(Text::of(name), o))?;
        of(paint::coats(name, l).map(|s| format!("{:?}", s.layers)), recipe_way_RLayers(), &mut |m, o| room_coats(m, Text::of(name), &k, o))?;
    }
    Ok(n)
}
pub fn whole(kind: &str, size: [f64; 2], seed: u64) -> Result<usize, String> {
    let x = plan::whole(kind, size, seed); let mut m = Mem::new(); let mut y: Plan = unsafe { std::mem::zeroed() }; let mut n = 0;
    unsafe { room_whole(&mut *m, Text::of(kind), size, seed, &mut y) }
    let (a, b) = (y.items.all(), y.renders.all());
    for (i, p) in x.items.iter().enumerate() {
        let what = format!("{kind} {size:?} {seed}, {}", p.name); let Some(q) = a.get(i) else { return Err(format!("{what} is not there")) };
        n += hold(&what, unsafe { recipe_way_RRoomPiece() }, &format!("{:?}", p.piece), (&raw const q.piece).cast())?;
        let o = |c: Opt| c.is.then_some(c.v);
        let l = paint::Looks { style: text(q.looks.style), color: o(q.looks.color), cloth: o(q.looks.cloth), glow: o(q.looks.glow), age: q.looks.age, seed: q.looks.seed, half: q.looks.half, kind: text(q.looks.kind) };
        let (r, c) = (format!("{} {:?} {:?} {}", p.name, p.at, p.looks, p.size), format!("{} {:?} {l:?} {}", text(q.name), q.at.all(), q.size));
        if r != c { return Err(format!("{what}: {r}\n in C {c}")) }
        n += r.len();
    }
    if a.len() != x.items.len() || b.len() != x.renders.len() { return Err(format!("{kind}: {} pieces and {} renders", a.len(), b.len())) }
    for (p, q) in x.renders.iter().zip(b) { let (r, c) = (format!("{} {}", p.0, p.1), format!("{} {}", text(q.name), text(q.ask))); if r != c { return Err(format!("{kind}, {r}\n in C {c}")) } n += r.len(); }
    Ok(n)
}
