//! What the tests of `c/groom` share: a groom of the Rust's as the C has one, and what each of the two says held against the other.

use super::mesh::c::{CMesh, List, Mem, V3f};
use super::mesh::b;
use super::rig::{none, text, CFigure, CHang, CXf, Keep, Text};
use relay_art::engine::Engine;
use relay_art::groom::{style::Style, Groom, GroomRecipe, Look, Root, Strands};
use relay_art::recipe::Recipe;
use relay_art::rig::Figure;
use relay_mesh::math::{Xf, V3};
use std::ffi::c_void;
use std::fmt::Debug;
use std::ptr::{null, null_mut};
use std::sync::{Arc, LazyLock};

pub type M = *mut Mem;
#[repr(C)] pub struct Way { name: Text, is: u32, how: u32, pub size: usize, rest: [usize; 4] }
#[repr(C)] #[derive(Clone, Copy)] pub struct Said { pub p: *const u8, pub n: usize }
impl Said { pub fn of(s: &str) -> Said { Said { p: s.as_ptr(), n: s.len() } } pub fn get(&self) -> &str { if self.n == 0 { "" } else { unsafe { std::str::from_utf8(std::slice::from_raw_parts(self.p, self.n)).unwrap() } } } }
#[repr(C)] #[derive(Clone, Copy)] pub struct May<T> { pub is: bool, pub v: T }
pub fn may<T: Copy + Default>(x: Option<T>) -> May<T> { May { is: x.is_some(), v: x.unwrap_or_default() } }
#[repr(C)] #[derive(Clone, Copy)] pub struct CLook { pub color: V3, said: bool, root: May<V3>, tip: May<V3>, streak: May<(V3, f32)>, gray: f32, glow: May<(V3, f32)>, wet: f32, shine: f32, vary: f32, banded: f32 }
#[repr(C)] #[derive(Clone, Copy)] pub struct CStyle(pub [f32; 48]);
#[repr(C)] #[derive(Clone, Copy)] pub struct CRoot { pub at: V3, pub by: [u16; 3], pub loose: bool, pub w: [f32; 3], pub lock: [u32; 2], pub long: f32, pub wide: f32 }
#[repr(C)] #[derive(Clone, Copy)] pub struct CShape { pub shape: u32, pub by: List<[V3; 2]> }
#[repr(C)] #[derive(Clone, Copy)] pub struct CCap { pub at: List<V3>, pub up: List<V3>, pub much: List<f32>, pub hang: List<CHang>, pub tris: List<[u32; 3]>, pub mid: V3 }
#[repr(C)] #[derive(Clone, Copy)] pub struct CSwing { pub amount: f64, pub bones: u32 }
#[repr(C)] #[derive(Clone, Copy)] pub struct CGroom {
    pub kind: Text, pub mat: Text, pub style: Boxed, pub look: CLook, pub seed: u32, pub cm: f32, pub n: usize, pub guides: List<V3>, pub ground: List<[f32; 4]>, pub roof: List<f32>, pub hang: List<CHang>,
    pub roots: List<CRoot>, pub locks: [List<CRoot>; 2], pub tie: List<V3>, pub side: List<u32>, pub cap: *const CCap, pub stir: List<CShape>, pub tris: May<u32>, pub free: List<f32>, pub swings: bool, pub swing: CSwing,
    pub wind: V3, pub float: bool, pub varied: bool, pub tones: List<V3>, pub has_room: bool, pub room: [V3; 2],
}
/// A style, whatever is in it: read and told by the C's own tables. 176 bytes, on a place for eight.
#[repr(C)] #[derive(Clone, Copy)] pub struct Boxed(pub [u64; 22]);
#[repr(C)] #[derive(Clone, Copy)] pub struct CPosed { pub n: usize, pub at: List<V3>, pub ground: List<[f32; 4]>, pub roof: List<f32>, pub turn: List<[V3; 3]>, pub root: List<V3> }
#[repr(C)] #[derive(Clone, Copy)] pub struct CStrands { pub n: usize, pub at: List<V3>, pub wide: List<f32>, pub which: List<u32> }
#[repr(C)] #[derive(Clone, Copy)] pub struct CTint { pub streak: bool, pub gray: f32, pub bright: f32, pub own: May<V3> }
extern "C" {
    fn recipe_read(m: M, w: *const Way, from: Said, out: *mut c_void) -> bool;
    fn recipe_debug(m: M, w: *const Way, of: *const c_void) -> Said;
    pub fn recipe_way_RStyle() -> *const Way;
    pub fn recipe_way_RLook() -> *const Way;
    pub fn recipe_way_RGroomRecipe() -> *const Way;
    pub fn recipe_way_RFigureRecipe() -> *const Way;
    pub fn mem_grow(m: M, old: *mut c_void, cap: *mut usize, want: usize, size: usize) -> *mut c_void;
    pub fn groom_points(g: *const CGroom) -> usize;
    pub fn groom_posed(m: M, g: *const CGroom, moves: List<CXf>, amounts: List<f32>, points: usize, threads: u32) -> CPosed;
    pub fn groom_strands(m: M, g: *const CGroom, p: *const CPosed, of: usize, threads: u32) -> CStrands;
    fn groom_tint(g: *const CGroom, i: u32) -> CTint;
    fn groom_look_at(l: *const CLook, own: *const CTint, u: f32, glow: *mut V3) -> V3f;
    fn groom_thin(g: *const CGroom) -> f32;
    fn groom_bytes(g: *const CGroom) -> usize;
    fn groom_bounds(g: *const CGroom) -> [V3; 2];
}
/// The C's own of what the Rust printed, and what it prints of its own.
pub fn into_c<T: Debug>(m: M, way: *const Way, x: &T) -> *mut c_void {
    let (s, mut cap) = (format!("{x:?}"), 0);
    unsafe {
        let to = mem_grow(m, null_mut(), &mut cap, (*way).size.div_ceil(16), 16);
        assert!(recipe_read(m, way, Said::of(Box::leak(s.clone().into_boxed_str())), to), "{s}");
        let back = recipe_debug(m, way, to);
        assert_eq!(s, back.get());
        to
    }
}
pub fn told(m: M, way: *const Way, x: *const c_void) -> String { unsafe { recipe_debug(m, way, x) }.get().to_string() }

pub fn style(m: M, s: &Style) -> Boxed { unsafe { assert_eq!((*recipe_way_RStyle()).size, size_of::<Boxed>()); *into_c(m, recipe_way_RStyle(), s).cast() } }
pub fn look(m: M, l: &Look) -> CLook { unsafe { assert_eq!((*recipe_way_RLook()).size, size_of::<CLook>()); *into_c(m, recipe_way_RLook(), l).cast() } }
pub fn root(r: &Root) -> CRoot { CRoot { at: r.at, by: r.by, w: r.w, lock: r.lock, long: r.long, wide: r.wide, loose: r.loose } }
pub fn bits(r: &CRoot) -> ([u32; 3], [u16; 3], [u32; 3], [u32; 2], u32, u32, bool) { (r.at.map(b), r.by, r.w.map(b), r.lock, b(r.long), b(r.wide), r.loose) }
fn hangs(k: &mut Keep, h: &[relay_art::rig::Hang]) -> List<CHang> { k.list(h.iter().map(super::rig::hang).collect()) }
pub fn groom(k: &mut Keep, m: M, g: &Groom) -> CGroom {
    let cap = g.cap.as_ref().map_or(null(), |c| { let c = CCap { at: k.list(c.at.clone()), up: k.list(c.up.clone()), much: k.list(c.much.clone()), hang: hangs(k, &c.hang), tris: k.list(c.tris.clone()), mid: c.mid }; k.one(c) });
    let stir = g.stir.iter().map(|(shape, by)| CShape { shape: *shape, by: k.list(by.iter().map(|s| [s.go, s.turn]).collect()) }).collect();
    CGroom {
        kind: k.text(&g.kind), mat: k.text(&g.mat), style: style(m, &g.style), look: look(m, &g.look), seed: g.seed, cm: g.cm, n: g.n, guides: k.list(g.guides.clone()), ground: k.list(g.ground.clone()), roof: k.list(g.roof.clone()), hang: hangs(k, &g.hang),
        roots: k.list(g.roots.iter().map(root).collect()), locks: [0, 1].map(|i| k.list(g.locks[i].iter().map(root).collect())), tie: k.list(g.tie.clone()), side: k.list(g.side.clone()), cap, stir: k.list(stir), tris: may(g.tris),
        free: k.list(g.free.clone()), swings: g.swing.is_some(), swing: g.swing.map_or(CSwing { amount: 0., bones: 0 }, |s| CSwing { amount: s.amount, bones: s.bones }), wind: g.wind, float: g.float, varied: g.varied, tones: k.list(g.tones.clone()),
        has_room: g.room.is_some(), room: g.room.unwrap_or_default(),
    }
}

/// Bit for bit, and where they part.
pub fn same<const N: usize>(what: &str, a: &[[f32; N]], c: &[[f32; N]]) -> usize {
    assert_eq!(a.len(), c.len(), "{what}: how many");
    if let Some(i) = a.iter().zip(c).position(|(a, c)| a.map(b) != c.map(b)) { panic!("{what}: {i} of {}: {:?} {:?}, {} differ", a.len(), a[i], c[i], a.iter().zip(c).filter(|(a, c)| a.map(b) != c.map(b)).count()) }
    a.len() * N
}
pub fn same1(what: &str, a: &[f32], c: &[f32]) -> usize { same::<1>(what, unsafe { std::slice::from_raw_parts(a.as_ptr().cast(), a.len()) }, unsafe { std::slice::from_raw_parts(c.as_ptr().cast(), c.len()) }) }
pub fn same_strands(what: &str, a: &Strands, c: &CStrands) -> usize {
    assert_eq!((a.n, &a.which[..]), (c.n, c.which.get()), "{what}");
    same(&format!("{what}: strands of {} points", a.n), &a.at, c.at.get()) + same1(what, &a.wide, c.wide.get())
}
/// Every strand of a groom at rest, in a pose and with its face stirred; what each is coloured.
pub fn strands(what: &str, g: &Groom, cg: &CGroom, moves: &[Xf], amounts: &[f32]) -> usize {
    let (mut keep, mut mem) = (Keep::default(), Mem::new());
    let m: M = &mut *mem;
    let points = g.points();
    let mut n = 0;
    unsafe {
        assert_eq!(points, groom_points(cg), "{what}");
        assert_eq!((b(g.thin()), g.bytes()), (b(groom_thin(cg)), groom_bytes(cg)), "{what}");
        let (lo, hi) = g.bounds();
        assert_eq!([lo, hi].map(|v| v.map(b)), groom_bounds(cg).map(|v| v.map(b)), "{what}");
        let cm = keep.list(moves.iter().map(|x| CXf(std::array::from_fn(|r| x.0[r]))).collect());
        let ca = keep.list(amounts.to_vec());
        for (i, (mv, cmv, am, cam, of)) in [(None, none(), &[][..], none(), 1), (Some(moves), cm, &[][..], none(), 3), (Some(moves), cm, amounts, ca, 7)].into_iter().enumerate() {
            if i > 0 && moves.is_empty() { continue }
            let (p, c) = (g.posed_with(mv, am, points), groom_posed(m, cg, cmv, cam, points, [1, 6][i % 2]));
            let what = &format!("{what}, pose {i}");
            n += same(what, &p.at, c.at.get()) + same(what, &p.ground, c.ground.get()) + same1(what, &p.roof, c.roof.get()) + same(what, &p.root, c.root.get());
            assert!(p.turn.iter().flatten().flatten().map(|x| b(*x)).eq(c.turn.get().iter().flatten().flatten().map(|x| b(*x))), "{what}: turned");
            n += same_strands(what, &g.strands(&p, of), &groom_strands(m, cg, &c, of, [6, 1][i % 2]));
        }
        for i in (0..g.roots.len() as u32).step_by(37) {
            let (a, c) = (g.tint(i), groom_tint(cg, i));
            let (s, gray, bright) = a.parts();
            assert_eq!((s, b(gray), b(bright), a.own.map(|x| x.map(b))), (c.streak, b(c.gray), b(c.bright), c.own.is.then(|| c.own.v.map(b))), "{what}: tint {i}");
            for u in [0., 0.07, 0.3, 0.52, 0.8, 1.] {
                let mut glow = [9.; 3];
                let (a, own) = (g.look.at(a, u), groom_look_at(&cg.look, &c, u, &mut glow));
                assert_eq!((a.0.map(b), a.1.map(b)), (own.0.map(b), glow.map(b)), "{what}: colour {i} at {u}");
                n += 6;
            }
        }
    }
    n
}

pub struct Body { pub what: String, pub recipe: Arc<Recipe>, pub f: Arc<Figure>, pub bare: Arc<Figure> }
/// A figure of a recipe with no strips of hair and no grooms on it, and its skin whole.
pub fn bodies(text: &str) -> Vec<Body> { may_be(text).unwrap_or_else(|e| panic!("{text}: {e}")) }
/// The same of what may be refused.
pub fn may_be(text: &str) -> Result<Vec<Body>, String> {
    let e = Engine::default();
    let recipe = e.recipe("t.star", text).map_err(|e| e.to_string())?;
    Ok(e.figures(None, &recipe, &[]).map_err(|e| e.to_string())?.into_iter().map(|made| {
        let mut f = made.figure.in_strands();
        let bare = f.bare.clone().unwrap_or_else(|| { let mut b = f.clone(); b.grooms = Vec::new(); Arc::new(b) });
        f.grooms = Vec::new();
        Body { what: f.name.clone(), recipe: recipe.clone(), f: Arc::new(f), bare }
    }).collect())
}
pub unsafe fn way_size(w: *const Way) -> usize { (*w).size }
