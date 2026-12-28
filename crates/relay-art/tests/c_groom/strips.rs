//! Hair for a game by both: which strips, ropes and pictures a groom has, and the whole of its cards and layers.
use super::hair::*;
use super::mesh::c::{CMesh, List, Mem};
use super::mesh::{b, take};
use super::rig::{hang_bits, none, text, vs, CFigure, CHang, Keep, Text};
use relay_art::groom::cards::{self, Cards, Lock, Of, Piece};
use relay_art::groom::{lay, pelt, tress, Groom};
use relay_art::rig::{Figure, Morph};
use relay_mesh::math::V3;
use std::ffi::c_void;
use std::sync::{Arc, Mutex};

#[repr(C)] #[derive(Clone, Copy)] struct CLock { line: *const V3, side: *const V3, up: *const V3, out: *const V3, wide: *const f32, bulge: *const f32, n: usize, end: f32, dense: f32, edge: f32, lead: f32, skip: f32, mid: u32, tone: V3, of: u32, streak: bool }
#[repr(C)] #[derive(Clone, Copy)] struct CRope { line: List<V3>, side: List<V3>, up: List<V3>, round: List<f32>, sides: usize, hairs: List<u32>, from: List<u32>, at: List<[f32; 3]>, guide: usize, span: [f32; 2], is: bool }
#[repr(C)] #[derive(Clone, Copy)] struct CStrip { line: [V3; 7], side: [V3; 7], up: [V3; 7], wide: [f32; 7], of: [(u32, f32); 7], hairs: *const u32, n_hairs: usize, tone: V3, rows: u32 }
#[repr(C)] #[derive(Clone, Copy)] struct CSheet { m: M, wide: usize, high: usize, color: List<V3>, glow: List<V3>, there: List<f32>, more: List<[f32; 5]>, long: f32 }
#[repr(C)] #[derive(Clone, Copy)] struct CDrawn { of: u32, streak: bool, wide: f32, long: f32 }
#[repr(C)] #[derive(Clone, Copy)] struct Stirred { shape: u32, v: u32, by: V3 }
#[repr(C)] #[derive(Clone, Copy)] pub struct CPiece { at: List<V3>, up: List<V3>, side: List<V3>, uv: List<[f32; 2]>, hang: List<CHang>, tris: List<[u32; 3]>, stir: List<Stirred>, open: List<f32>, tone: List<[f32; 4]> }
#[repr(C)] #[derive(Clone, Copy)] struct Pic { is: u32, png: List<u8> }
#[repr(C)] #[derive(Clone, Copy)] struct Json([usize; 3]);
#[repr(C)] #[derive(Clone, Copy)] pub struct CCards { mat: Text, lods: List<CPiece>, files: List<Pic>, size: u32, drawings: usize, said: Json }
#[repr(C)] struct Room([u64; 256]);
#[repr(C)] pub struct With { pub of: *const c_void, pub fewer: extern "C" fn(*const c_void, M, *const CFigure, usize, *mut CFigure) -> bool, pub threads: u32 }
#[repr(C)] struct JsonOut([u64; 32]);
extern "C" {
    fn groom_sorted(m: M, g: *const CGroom, p: *const CPosed, many: usize, kind: u32, threads: u32) -> List<u32>;
    fn groom_locks_laid(m: M, g: *const CGroom, p: *const CPosed, few: *const CStrands, of: List<u32>, many: usize, kind: u32, threads: u32) -> List<CLock>;
    fn groom_ropes(m: M, g: *const CGroom, p: *const CPosed, few: *const CStrands, sides: usize, threads: u32) -> List<CRope>;
    fn groom_unrolled(m: M, g: *const CGroom, r: *const CRope, s: *const CStrands, wide: usize, high: usize) -> CSheet;
    fn groom_capped(m: M, g: *const CGroom, c: *const CCap, p: *const CPosed, threads: u32) -> CSheet;
    fn groom_tile(m: M, g: *const CGroom, l: *const CLock, s: *const CStrands, wide: usize, high: usize) -> CSheet;
    fn groom_laying(m: M, g: *const CGroom, coiled: bool) -> Room;
    fn groom_laying_under(m: M, g: *const CGroom) -> Room;
    fn groom_few(m: M, on: *const Room, p: *const CPosed, many: usize, kind: u32, threads: u32) -> List<CLock>;
    fn groom_many(m: M, on: *const Room, p: *const CPosed, of: List<u32>, many: usize, kind: u32, threads: u32) -> List<CLock>;
    fn groom_pictures(m: M, on: *const Room, locks: List<CLock>, kind: u32, many: usize, wide: usize, high: usize, threads: u32, drawn: *mut List<CDrawn>, sheets: *mut List<CSheet>);
    fn groom_tufted(g: *const CGroom) -> bool;
    fn groom_strips(m: M, g: *const CGroom, p: *const CPosed, tris: usize, threads: u32) -> List<CStrip>;
    fn groom_strip_sheet(m: M, g: *const CGroom, s: *const CStrip, seed: u32, wide: usize, high: usize, rough: f32) -> CSheet;
    fn groom_cards(m: M, g: List<*const CGroom>, mat: Text, of: f64, lods: List<f64>, threads: u32) -> CCards;
    fn groom_cards_all(m: M, figure: Text, on: *const CFigure, g: List<*const CGroom>, lods: List<f64>, most: May<u32>, with: *const With) -> List<CCards>;
    fn groom_pelt(m: M, g: *const CGroom, f: *const CFigure, mat: Text, lods: List<f64>, with: *const With, out: *mut CCards) -> bool;
    fn groom_cards_onto(m: M, c: *const CCards, f: *mut CFigure, lods: *mut CFigure, n: usize);
    fn groom_in_strands(m: M, f: *const CFigure) -> CFigure;
    fn json_put(o: *mut JsonOut, j: *const Json);
    fn json_open(o: *mut JsonOut, b: u8);
}
fn list<T>(p: *const T, n: usize) -> &'static [T] { if n == 0 || p.is_null() { &[] } else { unsafe { std::slice::from_raw_parts(p, n) } } }
const KINDS: [Of; 4] = [Of::Mass, Of::Under, Of::Loose, Of::Short];

fn locks(what: &str, a: &[Lock], c: &[CLock]) -> usize {
    assert_eq!(a.len(), c.len(), "{what}: strips");
    let mut n = 0;
    for (i, (a, c)) in a.iter().zip(c).enumerate() {
        let what = &format!("{what}: strip {i} of {} points", a.line.len());
        n += same(&format!("{what}, line"), &a.line, list(c.line, c.n)) + same(&format!("{what}, side"), &a.side, list(c.side, c.n)) + same(&format!("{what}, up"), &a.up, list(c.up, c.n)) + same(&format!("{what}, out"), &a.out, list(c.out, c.n)) + same1(&format!("{what}, wide"), &a.wide, list(c.wide, c.n));
        n += same1(&format!("{what}, bulge"), &a.bulge, if c.bulge.is_null() { &[] } else { list(c.bulge, c.n) });
        assert_eq!(([a.end, a.dense, a.edge, a.lead, a.skip].map(b), a.mid, a.tone.map(b), a.of as u32, a.streak), ([c.end, c.dense, c.edge, c.lead, c.skip].map(b), c.mid, c.tone.map(b), c.of, c.streak), "{what}: {:?} {:?}", [a.end, a.dense, a.edge, a.lead, a.skip], [c.end, c.dense, c.edge, c.lead, c.skip]);
        n += 11;
    }
    n
}
fn sheet(what: &str, a: &relay_art::groom::sheet::Sheet, c: &CSheet) -> usize {
    assert_eq!((a.size, b(a.long)), ((c.wide, c.high), b(c.long)), "{what}: size");
    same1(&format!("{what}: there"), &a.there, c.there.get()) + same(&format!("{what}: colour"), &a.color, c.color.get()) + same(&format!("{what}: more"), &a.more, c.more.get()) + same(&format!("{what}: glow"), &a.glow, c.glow.get())
}
/// Each step by itself: which strips, where they lie, and what is drawn for some.
pub fn steps(what: &str, g: &Groom) -> usize {
    let (mut keep, mut mem, mut n) = (Keep::default(), Mem::new(), 0);
    let m: M = &mut *mem;
    let cg = &groom(&mut keep, m, g);
    let points = g.points();
    let p = g.posed_with(None, &[], points);
    unsafe {
        let cp = &groom_posed(m, cg, none(), none(), points, 4);
        let of = (g.roots.len() / 3000).max(1);
        let (few, cfew) = (g.strands(&p, of), groom_strands(m, cg, cp, of, 4));
        for (k, kind) in KINDS.into_iter().enumerate() {
            for many in if g.locks[1].is_empty() { &[][..] } else { &[7, 90] }.iter().copied() {
                let what = &format!("{what}, kind {k}, {many}");
                let to = g.sorted(&p, many, kind);
                let c = groom_sorted(m, cg, cp, many, k as u32, 4);
                assert_eq!(to, c.get(), "{what}: sorted");
                n += to.len();
                let most = to.iter().filter(|x| **x != u32::MAX).max().map_or(0, |x| *x as usize + 1);
                if !few.which.iter().any(|i| g.has(&g.roots[*i as usize], kind)) { continue }
                let (a, c) = (g.laid(&p, &few, &to, most, kind), groom_locks_laid(m, cg, cp, &cfew, c, most, k as u32, 4));
                n += locks(&format!("{what}, laid"), &a, c.get());
                if let (Some(l), Some(cl), 7) = (a.get(a.len() / 2), c.get().get(a.len() / 2), many) {
                    n += sheet(&format!("{what}, tile"), &cards::tile(g, l, &few, (64, 128)), &groom_tile(m, cg, cl, &cfew, 64, 128));
                }
            }
        }
        assert_eq!(tress::is_for(g), groom_tufted(cg), "{what}");
        if tress::is_for(g) {
            for coiled in if g.locks[1].is_empty() { 0..0 } else { 0..3 } {
                let (on, c) = if coiled == 2 { (tress::Laying::under(g), groom_laying_under(m, cg)) } else { (tress::Laying::new(g, coiled == 1), groom_laying(m, cg, coiled == 1)) };
                for (k, kind) in KINDS.into_iter().enumerate() {
                    let what = &format!("{what}, laying {coiled}, kind {k}");
                    let (a, cl) = (on.few(&p, 40, kind), groom_few(m, &c, cp, 40, k as u32, 4));
                    n += locks(&format!("{what}, few"), &a, cl.get());
                    let (pics, mut drawn, mut sheets) = (on.pictures(&a, kind, 4, (64, 128)), none::<CDrawn>(), none::<CSheet>());
                    groom_pictures(m, &c, cl, k as u32, 4, 64, 128, 4, &mut drawn, &mut sheets);
                    assert_eq!((pics.len(), pics.len()), (drawn.n, sheets.n), "{what}: pictures");
                    for (i, ((d, s), (cd, cs))) in pics.iter().zip(drawn.get().iter().zip(sheets.get())).enumerate() {
                        assert_eq!((d.of as u32, d.streak, b(d.wide), b(d.long)), (cd.of, cd.streak, b(cd.wide), b(cd.long)), "{what}: drawn for");
                        n += sheet(&format!("{what}, picture {i}"), s, cs);
                    }
                    let to = g.sorted(&p, 30, kind);
                    let most = to.iter().filter(|x| **x != u32::MAX).max().map_or(0, |x| *x as usize + 1);
                    let ct = keep.list(to.clone());
                    n += locks(&format!("{what}, many"), &on.many(&p, &to, most, kind), groom_many(m, &c, cp, ct, most, k as u32, 4).get());
                }
            }
        }
        if g.style.rope > 0. {
            let (a, c) = (g.ropes(&p, &few, 6), groom_ropes(m, cg, cp, &cfew, 6, 4));
            assert_eq!(a.len(), c.n, "{what}: ropes");
            for (i, (a, c)) in a.iter().zip(c.get()).enumerate() {
                let what = &format!("{what}, rope {i}");
                n += same(what, &a.line, c.line.get()) + same(what, &a.side, c.side.get()) + same(what, &a.up, c.up.get()) + same1(what, &a.round.concat(), c.round.get());
                assert_eq!((a.guide, a.span.map(b)), (c.guide, c.span.map(b)), "{what}");
                assert_eq!(a.hairs.iter().map(|h| h.0).collect::<Vec<_>>(), c.hairs.get(), "{what}");
                n += same(what, &a.hairs.iter().flat_map(|h| h.1.clone()).collect::<Vec<_>>(), c.at.get());
                if i < 2 { n += sheet(what, &cards::unrolled(g, a, &few, (128, 256)), &groom_unrolled(m, cg, c, &cfew, 128, 256)) }
            }
        }
        if let Some(cap) = &g.cap { n += sheet(&format!("{what}, cap"), &cards::capped(g, cap, &p), &groom_capped(m, cg, cg.cap, cp, 4)) }
        if pelt::is_for(g) && !g.locks[1].is_empty() {
            for tris in [600, 9000] {
                let (a, c) = (lay::strips(g, &p, tris), groom_strips(m, cg, cp, tris, 4));
                assert_eq!(a.len(), c.n, "{what}: a coat's strips");
                for (i, (a, c)) in a.iter().zip(c.get()).enumerate() {
                    let what = &format!("{what}, coat's strip {i} of {tris}");
                    n += same(what, &a.line, &c.line) + same(what, &a.side, &c.side) + same(what, &a.up, &c.up) + same1(what, &a.wide, &c.wide);
                    assert_eq!((a.of.iter().map(|x| (x.0, b(x.1))).collect::<Vec<_>>(), &a.hairs[..], a.tone.map(b), a.rows), (c.of.iter().map(|x| (x.0, b(x.1))).collect(), list(c.hairs, c.n_hairs), c.tone.map(b), c.rows), "{what}");
                    if i % 200 == 3 { n += sheet(what, &lay::sheet(g, &a.hairs, a.rows, 5, (64, 128), 0.6), &groom_strip_sheet(m, cg, c, 5, 64, 128, 0.6)) }
                }
            }
        }
    }
    n
}

fn piece(what: &str, a: &Piece, c: &CPiece) -> usize {
    assert_eq!((a.at.len(), a.tris.len()), (c.at.n, c.tris.n), "{what}: points and triangles");
    let mut n = same(&format!("{what}: points"), &a.at, c.at.get()) + same(&format!("{what}: up"), &a.up, c.up.get()) + same(&format!("{what}: side"), &a.side, c.side.get()) + same(&format!("{what}: uv"), &a.uv, c.uv.get());
    assert!(a.tris == c.tris.get(), "{what}: triangles");
    assert_eq!(a.hang.len(), c.hang.n, "{what}");
    for (i, (a, c)) in a.hang.iter().zip(c.hang.get()).enumerate() { assert_eq!(hang_bits(&super::rig::hang(a)), hang_bits(c), "{what}: hang {i}") }
    assert_eq!(a.stir.len(), c.stir.n, "{what}: stirred");
    for (i, (a, c)) in a.stir.iter().zip(c.stir.get()).enumerate() { assert_eq!((a.0, a.1, a.2.map(b)), (c.shape, c.v, c.by.map(b)), "{what}: stirred {i}") }
    n += same1(&format!("{what}: open"), &a.open, c.open.get()) + same(&format!("{what}: tone"), &a.tone, c.tone.get());
    n + a.tris.len() * 3 + a.hang.len() * 8 + a.stir.len() * 3
}
fn json(m: M, j: *const Json) -> serde_json::Value {
    #[repr(C)] struct Out { m: M, to: List<u8>, pretty: bool, first: bool, rest: [u64; 16] }      // c: JsonOut, and more
    let mut o: Out = unsafe { std::mem::zeroed() };
    (o.m, o.first) = (m, true);
    unsafe { json_put(std::ptr::from_mut(&mut o).cast(), j) }
    let _ = json_open;
    serde_json::from_slice(o.to.get()).unwrap()
}
fn all_cards(what: &str, m: M, a: &Cards, c: &CCards) -> usize {
    assert_eq!((a.mat.clone(), a.lods.len(), a.maps.size, a.maps.files.len(), a.maps.said.pieces), (text(c.mat), c.lods.n, c.size, c.files.n, c.drawings as _), "{what}");
    let mut n = 0;
    for (i, (x, y)) in a.maps.files.iter().zip(c.files.get()).enumerate() {
        assert_eq!(x.0 as u32, y.is, "{what}: file {i}");
        assert!(**x.1 == *y.png.get(), "{what}: picture {i} ({:?}): {} bytes and {}, from {:?} on", x.0, x.1.len(), y.png.n, x.1.iter().zip(y.png.get()).position(|(a, b)| a != b));
        n += x.1.len();
    }
    for (i, (x, y)) in a.lods.iter().zip(c.lods.get()).enumerate() { n += piece(&format!("{what}, version {i}"), x, y) }
    assert_eq!(a.said, json(m, &c.said), "{what}: material");
    n
}
/// The Rust's own Figure::fewer, on the skin the C gives.
pub extern "C" fn fewer(of: *const c_void, m: M, f: *const CFigure, tris: usize, out: *mut CFigure) -> bool {
    let (whole, c) = unsafe { (&*of.cast::<(Arc<Figure>, Mutex<Keep>)>(), &*f) };
    let _ = m;
    let mut own = Figure { mesh: take(&c.mesh), skin: c.skin.get().iter().map(|h| h.map(|s| (s.bone, s.by))).collect(), ..(*whole.0).clone() };
    own.morphs = c.morphs.get().iter().map(|x| Morph { name: text(x.name), moves: x.moves.get().iter().map(|d| (d.v, d.by)).collect() }).collect();
    let Ok(s) = own.fewer(tris) else { return false };
    unsafe { *out = whole.1.lock().unwrap().figure(&s) }
    true
}
extern "C" {
    fn groom_written(m: M, f: *const CFigure, threads: u32, file: *mut List<u8>, said: *mut Json) -> bool;
    fn groom_guides(m: M, f: *const CFigure, out: *mut CFigure) -> bool;
}
/// The strands as a file a game engine takes them from, byte for byte, and the mesh of their guides.
pub fn file(what: &str, body: &Arc<Figure>, grooms: &[Arc<Groom>], threads: u32) -> usize {
    use relay_art::groom::abc;
    let (mut keep, mut mem) = (Keep::default(), Mem::new());
    let m: M = &mut *mem;
    let mut f = (**body).clone();
    f.grooms = grooms.to_vec();
    let mut cf = keep.figure(&f);
    let own: Vec<*const CGroom> = grooms.iter().map(|g| { let g = groom(&mut keep, m, g); keep.one(g) }).collect();
    let l = keep.list(own);
    cf.grooms = List { p: l.p.cast(), n: l.n, cap: l.cap };
    let t = std::time::Instant::now();
    let a = abc::written(&f);
    let a_took = t.elapsed().as_secs_f64();
    let (mut bytes, mut said) = (none(), Json([0; 3]));
    let t = std::time::Instant::now();
    let is = unsafe { groom_written(m, &cf, threads, &mut bytes, &mut said) };
    let c_took = t.elapsed().as_secs_f64();
    assert_eq!(a.is_some(), is, "{what}: a file");
    let Some((x, told)) = a else { return 1 };
    assert_eq!(told, json(m, &said), "{what}: what is in it");
    assert!(x == bytes.get(), "{what}: files of {} and {} bytes part at {:?}", x.len(), bytes.n, x.iter().zip(bytes.get()).position(|(a, b)| a != b));
    let mut out = keep.figure(&Figure::default());
    let has = unsafe { groom_guides(m, &cf, &mut out) };
    let guides = abc::guides(&f);
    assert_eq!(guides.is_some(), has, "{what}: guides");
    if let Some(g) = &guides {
        let one = Figure { name: text(out.name), joints: f.joints.clone(), mesh: take(&out.mesh), skin: out.skin.get().iter().map(|h| h.map(|s| (s.bone, s.by))).collect(), mats: out.mats.get().iter().map(|t| text(*t)).collect(), ..Default::default() };
        assert!(*g == relay_art::rig::glb::write(&one), "{what}: the mesh of its guides");
    }
    println!("{what}: a file of {} bytes, {a_took:.3} s and {c_took:.3} s", x.len());
    x.len() + guides.map_or(0, |g| g.len())
}
/// The time each took and the most memory, all told.
pub static TOOK: Mutex<[f64; 2]> = Mutex::new([0.; 2]);
pub fn mine<T: Copy>(m: M, l: List<T>) -> List<T> {
    if l.n == 0 { return none() }
    let mut cap = 0;
    let p = unsafe { mem_grow(m, std::ptr::null_mut(), &mut cap, l.n, size_of::<T>()) }.cast::<T>();
    unsafe { std::ptr::copy_nonoverlapping(l.p, p, l.n) }
    List { p, n: l.n, cap }
}
fn onto(what: &str, m: M, k: &mut Keep, f: &Figure, c: &[Cards], cc: &[CCards]) -> usize {
    // In the C's own memory: it grows what a figure has.
    let bare = |k: &mut Keep, f: &Figure| {
        let mut c = k.figure(f);
        c.mesh = unsafe { super::mesh::c::mesh_copy(m, &c.mesh) };
        (c.skin, c.morphs) = (mine(m, c.skin), mine(m, c.morphs));
        for x in unsafe { std::slice::from_raw_parts_mut(c.morphs.p, c.morphs.n) } { x.moves = mine(m, x.moves) }
        c
    };
    let (mut a, mut few) = (f.clone(), vec![f.clone()]);
    let mut own = bare(k, f);
    let mut cfew = bare(k, f);
    for (c, cc) in c.iter().zip(cc) { c.onto(&mut a, &mut few); unsafe { groom_cards_onto(m, cc, &mut own, &mut cfew, 1) } }
    let mut n = 0;
    for (what, a, c) in [("the model", &a, &own), ("a sparser one", &few[0], &cfew)].map(|(w, a, c)| (format!("{what}, {w}"), a, c)) {
        n += figure(&what, m, a, c);
        let (a, c) = (a.in_strands(), unsafe { groom_in_strands(m, c) });
        n += figure(&format!("{what}, bald again"), m, &a, &c);
    }
    n
}
fn figure(what: &str, _m: M, a: &Figure, c: &CFigure) -> usize {
    super::mesh::same(what, &a.mesh, &take(&c.mesh));
    let texts = |l: &List<Text>| l.get().iter().map(|t| text(*t)).collect::<Vec<_>>();
    assert_eq!((a.mats.clone(), a.named.clone(), a.parts.clone(), a.hairy.clone()), (texts(&c.mats), texts(&c.named), texts(&c.parts), texts(&c.hairy)), "{what}");
    assert!(a.skin.iter().map(|h| hang_bits(&super::rig::hang(h))).eq(c.skin.get().iter().map(hang_bits)), "{what}: skin");
    assert_eq!(a.morphs.len(), c.morphs.n);
    for (x, y) in a.morphs.iter().zip(c.morphs.get()) { assert!(x.name == text(y.name) && x.moves.iter().map(|(v, d)| (*v, d.map(b))).eq(y.moves.get().iter().map(|d| (d.v, d.by.map(b)))), "{what}: {}", x.name) }
    let _ = vs(&[]);
    a.mesh.positions.len() * 12 + a.mesh.corner_verts.len() * 20
}
/// The strips of all grooms of a figure.
pub fn whole(what: &str, body: &Arc<Figure>, grooms: &[Arc<Groom>], lods: &[f64], most: Option<u32>, threads: u32) -> usize {
    let (mut keep, mut mem) = (Keep::default(), Mem::new());
    let m: M = &mut *mem;
    let cf = keep.figure(body);
    let own: Vec<*const CGroom> = grooms.iter().map(|g| { let g = groom(&mut keep, m, g); keep.one(g) }).collect();
    let (list, shares, name) = (keep.list(own.clone()), keep.list(lods.to_vec()), keep.text(&body.name));
    let of: (Arc<Figure>, Mutex<Keep>) = (body.clone(), Mutex::default());
    let with = With { of: std::ptr::from_ref(&of).cast(), fewer, threads };
    let t = std::time::Instant::now();
    let a = cards::all(&body.name, body, grooms, lods, most);
    let a_took = t.elapsed().as_secs_f64();
    let t = std::time::Instant::now();
    let c = unsafe { groom_cards_all(m, name, &cf, list, shares, may(most), &with) };
    let c_took = t.elapsed().as_secs_f64();
    if threads > 1 { let mut t = TOOK.lock().unwrap(); t[0] += a_took; t[1] += c_took }
    assert_eq!(a.iter().map(|c| c.mat.clone()).collect::<Vec<_>>(), c.get().iter().map(|c| text(c.mat)).collect::<Vec<_>>(), "{what}");
    let mut n = 0;
    if std::env::var("EACH").is_ok() { for (g, cg) in grooms.iter().zip(&own) {
        let (a, c) = (cards::cards(&[&**g], "M", lods), unsafe { groom_cards(m, keep.list(vec![*cg]), keep.text("M"), 1., shares, 4) });
        for (x, y) in a.lods.iter().zip(c.lods.get()) { println!("{}: points {} {} triangles {} {}, first apart {:?} {:?}", g.kind, x.at.len(), y.at.n, x.tris.len(), y.tris.n, x.at.iter().zip(y.at.get()).position(|(a, b)| a != b), x.uv.iter().zip(y.uv.get()).position(|(a, b)| a != b)) }
    } }
    for (a, c) in a.iter().zip(c.get()) { n += all_cards(&format!("{what}, {}", a.mat), m, a, c) }
    n += onto(what, m, &mut keep, body, &a, c.get());
    println!("{what}: {n}, {} triangles, {a_took:.3} s and {c_took:.3} s", a.iter().map(|c| c.lods[0].tris.len()).sum::<usize>());
    let _ = (groom_cards, groom_pelt, std::marker::PhantomData::<CMesh>);
    n
}
