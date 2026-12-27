//! A piece told to the C, and all that is asked of one: its parts, what they are of, where they lie, what moves, where it shines from, its
//! covers, and every mesh.
use crate::both::{quiet, Text, Way};
use crate::solids::{alike, List, Mem, Why};
use crate::solids::CMesh;
use relay_art::world::room::{self, shop::Only, soft, Piece};
use std::ffi::{c_char, c_void, CStr};

#[repr(C)] #[derive(Clone, Copy)] struct Mover { name: Text, at: [f64; 3], axis: [f64; 3], slides: bool, most: f64 }
#[repr(C)] #[derive(Clone, Copy)] struct Part { part: u8, mat: *const c_char, mover: i32, lo: [f64; 3], hi: [f64; 3] }
#[repr(C)] struct Many<T> { p: *const T, n: usize, room: usize }
impl<T> Many<T> { fn all(&self) -> &[T] { if self.n == 0 { &[] } else { unsafe { std::slice::from_raw_parts(self.p, self.n) } } } }
#[repr(C)] struct Whole { parts: Many<Part>, movers: Many<Mover> }
#[repr(C)] struct Needs { of: *mut c_void, threads: u32, kept: *mut c_void, thinned: *const c_void }
extern "C" {
    fn recipe_read(m: *mut Mem, way: *const Way, from: Text, out: *mut c_void) -> bool;
    fn recipe_debug(m: *mut Mem, way: *const Way, of: *const c_void) -> Text;
    fn recipe_way_RRoomPiece() -> *const Way;
    fn recipe_way_RGrown() -> *const Way;
    fn recipe_way_RShape() -> *const Way;
    fn room_grow(m: *mut Mem, g: *const c_void, needs: *const Needs, out: *mut CMesh) -> Why;
    fn room_split(m: *mut Mem, p: *const c_void, out: *mut Whole) -> Why;
    fn room_mats(m: *mut Mem, p: *const c_void, out: *mut Many<Part>) -> Why;
    fn soft_covers(m: *mut Mem, p: *const c_void, out: *mut c_void) -> bool;
    fn wild_keep(k: *mut c_void);
    fn wild_forget(k: *mut c_void);
}
fn text(t: Text) -> String { if t.n == 0 { String::new() } else { unsafe { String::from_utf8_lossy(std::slice::from_raw_parts(t.p.cast(), t.n)).into() } } }
struct Kept(Vec<u128>);
impl Kept { fn new() -> Kept { let mut k = Kept(vec![0; 512]); unsafe { wild_keep(k.0.as_mut_ptr().cast()) } k } fn p(&mut self) -> *mut c_void { self.0.as_mut_ptr().cast() } }
impl Drop for Kept { fn drop(&mut self) { unsafe { wild_forget(self.p()) } } }

pub fn piece(p: &Piece, level: u8) -> Result<usize, String> {
    let said = format!("{p:?}");
    if std::env::var_os("DUMP").is_some() { println!("SAID {said}"); return Ok(0) }
    let Ok((x, mats, covers)) = quiet(|| (room::split(p), room::mats(p), soft::covers(p))) else { return Ok(0) };
    let mut mem = Mem::new(); let mut raw = vec![0u128; 64];
    let bad = |e: String| format!("{e}\n    {said}");
    if !unsafe { recipe_read(&mut *mem, recipe_way_RRoomPiece(), Text::of(&said), raw.as_mut_ptr().cast()) } { return Err(bad("the C cannot read it".into())) }
    let mut w: Whole = unsafe { std::mem::zeroed() };
    let why = unsafe { room_split(&mut *mem, raw.as_ptr().cast(), &mut w) };
    if !why.is_null() { return Err(bad(format!("the C gives up: {}", unsafe { CStr::from_ptr(why) }.to_string_lossy()))) }
    let name = |c: *const c_char| unsafe { CStr::from_ptr(c) }.to_str().unwrap().to_string();
    let a: Vec<String> = x.parts.iter().map(|q| { let r = one_reach(p, &x, q.0); format!("{} {} {:?} {r:?}", q.0, q.1, q.2) }).collect();
    let b: Vec<String> = w.parts.all().iter().map(|q| format!("{} {} {:?} {:?}", q.part, name(q.mat), (q.mover >= 0).then_some(q.mover as u8), [q.lo, q.hi])).collect();
    if let Some(i) = (0..a.len().max(b.len())).find(|i| a.get(*i) != b.get(*i)) { return Err(bad(format!("part {i} of {}: {:?}, in C {:?}", a.len(), a.get(i), b.get(i)))) }
    let a: Vec<String> = x.movers.iter().map(|m| format!("{m:?}")).collect();
    let b: Vec<String> = w.movers.all().iter().map(|m| format!("{:?}", room::shop::Mover { name: text(m.name), at: m.at, axis: m.axis, slides: m.slides, most: m.most })).collect();
    if a != b { return Err(bad(format!("what moves: {a:?}\n    in C {b:?}"))) }
    let mut c: Many<Part> = unsafe { std::mem::zeroed() };
    unsafe { room_mats(&mut *mem, raw.as_ptr().cast(), &mut c) };
    let c: Vec<(u8, String)> = c.all().iter().map(|q| (q.part, name(q.mat))).collect();
    if c != mats.iter().map(|m| (m.0, m.1.to_string())).collect::<Vec<_>>() { return Err(bad(format!("its stuffs: {mats:?}\n    in C {c:?}"))) }
    let mut shape = vec![0u128; 64];
    let has = unsafe { soft_covers(&mut *mem, raw.as_ptr().cast(), shape.as_mut_ptr().cast()) };
    if has != !covers.is_empty() { return Err(bad(format!("{} covers", covers.len()))) }
    if has { let (a, b) = (format!("{:?}", covers[0].1), text(unsafe { recipe_debug(&mut *mem, recipe_way_RShape(), shape.as_ptr().cast()) })); if a != b { return Err(bad(format!("its covers: {a}\n    in C: {b}"))) } }
    let mut n = 1; let mut kept = Kept::new();
    let needs = Needs { of: std::ptr::null_mut(), threads: 1, kept: kept.p(), thinned: std::ptr::null() };
    for (part, stuff) in mats.iter().map(|m| (m.0, m.1)).chain([(250, "none")]) {
        let g = relay_art::world::Grown { what: relay_art::world::Kind::Room(Box::new(p.clone())), part, level };
        let Ok(m) = quiet(|| relay_art::world::grow(&g)) else { return Ok(0) };
        let said = format!("{g:?}"); let mut raw = vec![0u128; 64]; let mut mem = Mem::new(); let mut out: CMesh = unsafe { std::mem::zeroed() };
        if !unsafe { recipe_read(&mut *mem, recipe_way_RGrown(), Text::of(&said), raw.as_mut_ptr().cast()) } { return Err(bad("the C cannot read what is grown".into())) }
        let why = unsafe { room_grow(&mut *mem, raw.as_ptr().cast(), &needs, &mut out) };
        n += alike(&m, why, &out).map_err(|e| bad(format!("level {level}, part {part} of {stuff}: {e}")))?;
    }
    let _ = (Only::All, std::mem::size_of::<List<u8>>());
    Ok(n)
}
/// Where one part lies, which `Whole` keeps to itself.
fn one_reach(_: &Piece, x: &room::Whole, part: u8) -> [[f64; 3]; 2] { x.lies[x.parts.iter().position(|q| q.0 == part).unwrap()] }
