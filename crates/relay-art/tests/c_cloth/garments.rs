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
    fn recipe_way_RFall() -> *const Way;
    fn recipe_way_RWear() -> *const Way;
    fn recipe_way_RHang() -> *const Way;
    fn recipe_way_RScarf() -> *const Way;
    fn cloth_hung(m: M, h: *const c_void, body: *const CFigure, walls: Walls, step: f64, gap: f64, ask: A, out: *mut CPattern) -> Text;
    fn cloth_scarf(m: M, h: *const c_void, body: *const CFigure, walls: Walls, step: f64, gap: f64, seed: u64, ask: A, out: *mut CPattern) -> Text;
    fn cloth_hem_of(m: M, w: *const c_void, body: *const CFigure, ask: A, out: *mut f64) -> bool;
    fn cloth_ended(m: M, mesh: *const CMesh, rims: *mut List<List<solve::V>>, threads: u32) -> CMesh;
    fn cloth_worn_on(m: M, w: *const c_void, laid: *const CFigure, whole: *const CMesh, threads: u32) -> CMesh;
    fn cloth_wrapped(m: M, mesh: *const CMesh, over: f64, within: *const [solve::V; 2], legs: *const Between, threads: u32, out: *mut CMesh) -> Text;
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
            if worn::known(&w.kind) { return n }
            let a = wear::shell(w, &files, &wall, f.step, f.gap, f.seed as u32);
            let mut c: CPattern = unsafe { std::mem::zeroed() };
            let bad = unsafe { cloth_shell(m, r, bp, cl, cwall, f.step, f.gap, f.seed as u32, &q, &mut c) };
            n + answer(what, &a, bad, &c)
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
#[allow(dead_code)] fn _whole() { let _ = (unsafe { recipe_way_RFall() }, null::<u8>()); }
