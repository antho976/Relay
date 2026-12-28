//! What swings: `c/dress/swing.c`, `swept.c`, `chain.c`, `follow.c` and `fewer.c` beside `src/rig/swing.rs`, `follow.rs` and `make.rs`'s `fewer_in`.

use super::both::{gives, sewn, threads, CSewn, Shares, F, M, W};
use super::mesh::c::{CMesh, List, Mem};
use super::mesh::{b3, same, take};
use super::rigs::{hang, hang_bits, none, text, trs, vs, CClip, CFigure, CHang, CJoint, CTrs, ChainOf, Keep, RigFinding, Rng, Text};
use relay_art::cloth::Sewn;
use relay_art::recipe::Swing;
use relay_art::rig::{follow, math::Trs, swing, swing::Kind, Clip, Figure};
use relay_mesh::math::{Xf, V3};
use relay_mesh::Mesh;
use std::ffi::c_void;
use std::ptr::null;

type Goes = List<List<(u32, f32)>>;
#[repr(C)] #[derive(Clone, Copy)] pub struct CSwing { pub amount: f64, pub bones: u32 }
#[repr(C)] #[derive(Clone, Copy)] pub struct CSheet { pub fabric: [f64; 5], pub sheet: CFigure, pub whole: CMesh, pub thick: f32, pub with: Goes, pub free: List<f32>, pub place: List<[f32; 2]>, pub round: bool, pub open: bool, pub size: [f32; 2], pub folded: bool }
#[repr(C)] #[derive(Clone, Copy)] pub struct CSway { pub name: Text, pub swing: CSwing, pub rope: bool, pub s: CSheet, pub nodes: List<V3>, pub thick: List<f32>, pub holder: u16, pub wall: CFigure }
#[repr(C)] #[derive(Clone, Copy)] pub struct CSim { pub is: bool, pub rest: List<V3>, pub tris: List<[u32; 3]>, pub at: List<List<List<V3>>>, pub whole: CMesh, pub with: Goes, pub new: List<f32>, pub thick: f32 }
#[repr(C)] #[derive(Clone, Copy)] pub struct CSkin { mesh: CMesh, skin: List<CHang>, new: List<f32>, thick: f32 }
#[repr(C)] #[derive(Clone, Copy)] pub struct CChain { of: Text, parent: Text, radius: f32 }      // c: Chain
#[repr(C)] #[derive(Clone, Copy)] pub struct CSwung { of: Text, bones: usize, off_mm: [f32; 2], limbs: bool, on_limbs_mm: [f32; 2], swings_mm: f32, loop_mm: f32, lined: bool, line: f32, in_clips: List<f32>, ms: f32 }
#[repr(C)] #[derive(Clone, Copy)] pub struct CSwings { pub joints: List<CJoint>, pub clips: List<List<List<CTrs>>>, skins: List<CSkin>, chains: List<ChainOf>, pub sims: List<CSim>, said: List<CSwung>, pub gone: List<List<u32>>, pub laid: bool }
#[repr(C)] #[derive(Clone, Copy)] struct CPlace { v: u32, by: List<(u32, f32)>, much: f32 }
#[repr(C)] #[derive(Clone, Copy)] struct CLimb { bone: Text, from: V3, to: V3, radius: f32 }
#[repr(C)] #[derive(Clone, Copy)] struct CStage { floored: bool, floor: f32, things: List<*const c_void>, loose: List<usize> }
extern "C" {
    fn swing_garment(m: M, name: Text, s: CSwing, fabric: *const [f64; 5], sewn: *const CSewn, w: *const List<Shares>, under: F, still: F, f: F, threads: u32, out: *mut CSway) -> Text;
    fn swing_hung(m: M, name: Text, s: CSwing, fabric: *const [f64; 5], sewn: *const CSewn, w: *const List<Shares>, under: F, f: F, threads: u32, out: *mut CSway) -> Text;
    fn swing_rope(m: M, name: Text, s: CSwing, mesh: *const CMesh, holder: u16, from: List3, under: F, f: F, threads: u32, out: *mut CSway) -> Text;
    fn swing_falls(m: M, s: *const CSewn, f: F) -> bool;
    fn swing_finer(m: M, mesh: *const CMesh, most: f32, under: f32, threads: u32) -> CMesh;
    fn swing_goes(m: M, s: *mut CSway, by: *const CTrs, with: List<u8>);
    fn swing_limbs(m: M, f: F) -> List<CLimb>;
    fn swing_wild(m: M, f: F, clip: usize) -> List<RigFinding>;
    fn swing_all(m: M, f: F, s: List<CSway>, clips: List<CClip>, levels: *const c_void, quick: bool, threads: u32, out: *mut CSwings) -> Text;
    fn swing_onto(m: M, s: *const CSwings, f: *mut CFigure, threads: u32);
    fn swing_placed(m: M, f: F, k: usize, s: *const CSim, threads: u32) -> List<CPlace>;
    fn dress_fewer(m: M, f: F, clips: List<CClip>, tris: usize, threads: u32, out: *mut CFigure, why: *mut Text) -> bool;
    fn stage_put(m: M, s: *mut CStage, name: Text, mesh: *const CMesh, made: bool);
    fn mem_grow(m: M, old: *mut c_void, cap: *mut usize, want: usize, size: usize) -> *mut c_void;
    fn follow_turned(a: *const [[f64; 3]; 3], from: Q4) -> Q4;
    fn follow_turns(m: M, rest: List<V3>, tris: List<[u32; 3]>) -> CTurns;
    fn follow_turns_at(m: M, t: *const CTurns, rest: List<V3>, tris: List<[u32; 3]>, x: List<V3>, threads: u32, out: *mut List<Xf>);
    fn follow_tell(m: M, f: *mut CFit);
    fn follow_fit(m: M, f: *mut CFit, poses: List<CFitPose>, passes: usize);
    fn follow_shapes(m: M, moves: List<List<V3>>, left: f32, most: usize, threads: u32, all: *mut List<List<V3>>, much: *mut List<List<f32>>);
}
#[repr(C)] #[derive(Clone, Copy)] struct Q4([f32; 4]);
#[repr(C)] #[derive(Clone, Copy)] struct CTurns { near: List<List<u32>>, up: List<V3> }
#[repr(C)] #[derive(Clone, Copy)] struct CFit { rest: List<V3>, near: *const List<List<u32>>, own: List<Shares>, share: List<f32>, above: List<usize>, middle: List<V3>, holder: usize, body: usize, w: List<Shares>, on: List<Shares>, told: List<List<u32>>, threads: u32 }
#[repr(C)] #[derive(Clone, Copy)] struct CFitPose { by: List<Xf>, to: List<V3>, own: List<CTrs> }
/// A list of the test's own as one of the C's, that may grow.
pub fn lent<T>(m: M, l: List<T>) -> List<T> {
    if l.n == 0 { return none() }
    let mut cap = 0;
    let p = unsafe { mem_grow(m, std::ptr::null_mut(), &mut cap, l.n, size_of::<T>()) }.cast::<T>();
    unsafe { std::ptr::copy_nonoverlapping(l.p, p, l.n) }
    List { p, n: l.n, cap }
}
/// The lists of a figure that are changed where they lie, or grow.
pub fn lent_figure(m: M, f: &CFigure) -> CFigure {
    let mut f = *f;
    (f.joints, f.clips, f.skin, f.chains, f.swung) = (lent(m, f.joints), lent(m, f.clips), lent(m, f.skin), lent(m, f.chains), lent(m, f.swung));
    for i in 0..f.clips.n { let c = unsafe { &mut *f.clips.p.add(i) }; c.frames = lent(m, c.frames); for k in 0..c.frames.n { let p = unsafe { &mut *c.frames.p.add(k) }; *p = lent(m, *p) } }
    f
}
type List3 = super::mesh::c::V3f;
fn f3(v: V3) -> List3 { super::mesh::c::V3f(v) }
fn bits(x: &[f32]) -> Vec<u32> { x.iter().map(|x| x.to_bits()).collect() }
fn goes(w: &[Vec<(u32, f32)>]) -> Vec<Vec<(u32, u32)>> { w.iter().map(|w| w.iter().map(|x| (x.0, x.1.to_bits())).collect()).collect() }
fn cgoes(w: &Goes) -> Vec<Vec<(u32, u32)>> { w.get().iter().map(|w| w.get().iter().map(|x| (x.0, x.1.to_bits())).collect()).collect() }
fn tb(t: &CTrs) -> [u32; 10] { [t.t[0], t.t[1], t.t[2], t.r[0], t.r[1], t.r[2], t.r[3], t.s[0], t.s[1], t.s[2]].map(f32::to_bits) }
fn poses(a: &[Vec<Trs>], c: &List<List<CTrs>>) -> bool { a.len() == c.n && a.iter().zip(c.get()).all(|(a, c)| a.len() == c.n && a.iter().map(|t| tb(&trs(t))).eq(c.get().iter().map(tb))) }
fn off(a: &[Vec<Trs>], c: &List<List<CTrs>>) -> String {
    let mut n = 0;
    let mut first = String::new();
    for (i, (a, c)) in a.iter().zip(c.get()).enumerate() { for (j, (a, c)) in a.iter().zip(c.get()).enumerate() { if tb(&trs(a)) != tb(c) { if n == 0 { first = format!("frame {i}, bone {j}: {a:?} and {:?} {:?}", c.t, c.r) } n += 1 } } }
    format!("{} and {} frames, {n} off, first {first}", a.len(), c.n)
}
pub fn skins(what: &str, a: &Figure, m: &CMesh, s: &List<CHang>) {
    same(what, &a.mesh, &take(m));
    assert_eq!(a.skin.len(), s.n, "{what}");
    for (i, (a, c)) in a.skin.iter().zip(s.get()).enumerate() { assert_eq!(hang_bits(&hang(a)), hang_bits(c), "{what}: point {i}") }
}
/// What was handed to the C is still what it was: a struct copied there shares its lists, and who writes into one changes both.
pub fn stays(what: &str, f: &Figure, c: &CFigure) {
    skins(&format!("{what}: after it was made from"), f, &c.mesh, &c.skin);
    assert_eq!((f.joints.len(), f.clips.len()), (c.joints.n, c.clips.n), "{what}: after it was made from");
    for (a, c) in f.joints.iter().zip(c.joints.get()) { assert_eq!((a.parent.unwrap_or(usize::MAX), tb(&trs(&a.rest))), (c.parent, tb(&c.rest)), "{what}: {} after it was made from", a.name) }
    for (a, c) in f.clips.iter().zip(c.clips.get()) { assert!(poses(&a.frames, &c.frames), "{what}: {} after it was made from: {}", a.name, off(&a.frames, &c.frames)) }
}
/// One thing before it swings.
pub fn same_sway(what: &str, a: &swing::Sway, c: &CSway) -> usize {
    assert_eq!((a.name.as_str(), a.swing.amount.to_bits(), a.swing.bones), (text(c.name).as_str(), c.swing.amount.to_bits(), c.swing.bones), "{what}");
    match &a.kind {
        Kind::Sheet { sheet, whole, thick, with, free, place, round, open, size, folded, .. } => {
            assert!(!c.rope);
            assert_eq!((*round, *open, *folded, thick.to_bits(), size.map(f32::to_bits)), (c.s.round, c.s.open, c.s.folded, c.s.thick.to_bits(), c.s.size.map(f32::to_bits)), "{what}");
            assert_eq!(goes(with), cgoes(&c.s.with), "{what}: with");
            assert_eq!(bits(free), bits(c.s.free.get()), "{what}: free");
            assert_eq!(bits(place.as_flattened()), bits(c.s.place.get().as_flattened()), "{what}: place");
            same(&format!("{what}: whole"), whole, &take(&c.s.whole));
            skins(&format!("{what}: sheet"), sheet, &c.s.sheet.mesh, &c.s.sheet.skin);
        }
        Kind::Rope { nodes, thick, holder } => {
            assert!(c.rope);
            assert_eq!((vs(nodes), bits(thick), *holder), (vs(c.nodes.get()), bits(c.thick.get()), c.holder), "{what}");
        }
    }
    skins(&format!("{what}: wall"), &a.wall, &c.wall.mesh, &c.wall.skin);
    a.wall.skin.len() + 1
}

/// What is worn on `f` that is to swing, in turn: made by both, put on, and gone through its clips.
pub struct On<'a> { pub f: &'a Figure, pub k: Keep, pub mem: Box<Mem>, pub worn: Mesh, pub skin: Vec<W>, pub sways: Vec<swing::Sway>, pub cs: Vec<CSway>, swings: Vec<u32>, garment: Vec<u32> }
impl<'a> On<'a> {
    pub fn new(f: &'a Figure) -> On<'a> { On { f, k: Keep::default(), mem: Mem::new(), worn: Mesh::default(), skin: Vec::new(), sways: Vec::new(), cs: Vec::new(), swings: Vec::new(), garment: Vec::new() } }
    fn put(&mut self, mesh: &Mesh, w: Vec<W>, sways: bool) {
        let from = self.worn.vertices() as u32;
        let mut tris: Vec<[u32; 3]> = self.worn.tris().collect();
        tris.extend(mesh.tris().map(|t| t.map(|v| v + from)));
        self.worn = Mesh::from_triangles(self.worn.positions.iter().chain(mesh.positions.iter()).copied().collect(), &tris);
        self.swings.resize(tris.len(), if sways { self.sways.len() as u32 } else { 0 });
        self.garment.resize(tris.len(), self.garment.last().map_or(0, |g| g + 1));
        self.skin.extend(w);
    }
    fn under(&self) -> Figure {
        let mut on = self.worn.clone();
        on.set_layer("part", relay_mesh::Domain::Face, relay_mesh::Data::U32(std::sync::Arc::new(self.garment.clone())));
        let skin: Vec<_> = self.skin.iter().cloned().map(relay_art::rig::hang).collect();
        if on.faces() == 0 { on = Mesh::default() }
        relay_art::rig::make::bare_skin(self.f, &on, &skin, (0, 0..0), &|_| true)
    }
    /// A garment, that swings or does not. `pin`: hung from this bone as one that is pinned is.
    pub fn wear(&mut self, what: &str, mesh: &Mesh, s: &Sewn, sw: Option<Swing>, bone: Option<u16>) -> usize {
        let under = self.under();
        let (w, sheet) = match bone { Some(b) => (vec![vec![(b, 1.)]; mesh.vertices()], vec![vec![(b, 1.)]; s.points.len()]), None => relay_art::rig::dress::weights(mesh, s, &under, self.f, true) };
        let Some(sw) = sw else { self.put(mesh, w, false); return 0 };
        let m: M = &mut *self.mem;
        let (cs, cu, cf) = (sewn(&mut self.k, s), self.k.figure(&under), self.k.figure(self.f));
        let (cw, name) = (gives(&mut self.k, &sheet), self.k.text(what));
        let fab = s.fabric.unwrap();
        let cfab = [fab.weight, fab.stretch, fab.shear, fab.bend, fab.air];
        let csw = CSwing { amount: sw.amount, bones: sw.bones };
        let mut n = 0;
        let falls = swing::falls(s, self.f);
        assert_eq!(falls, unsafe { swing_falls(m, &cs, &cf) }, "{what}: falls");
        for as_garment in [true, false] {
            let a = if as_garment { swing::garment(what, sw, fab, s, &sheet, (&under, &Figure::default()), self.f) } else { swing::hung(what, sw, fab, s, &sheet, &under, self.f) };
            let empty = self.k.figure(&Figure::default());
            let mut c: CSway = unsafe { std::mem::zeroed() };
            let why = unsafe { if as_garment { swing_garment(m, name, csw, &cfab, &cs, &cw, &cu, &empty, &cf, threads(), &mut c) } else { swing_hung(m, name, csw, &cfab, &cs, &cw, &cu, &cf, threads(), &mut c) } };
            match a {
                Ok(a) => { assert!(why.is_null(), "{what}: {}", text(why)); n += same_sway(&format!("{what}, {}", if as_garment { "a garment" } else { "hung" }), &a, &c); if as_garment == (falls && bone.is_none()) { self.sways.push(a); self.cs.push(c) } }
                Err(e) => { assert_eq!(e, text(why), "{what}"); n += 1 }
            }
        }
        self.put(mesh, w, true);
        n
    }
    pub fn rope(&mut self, what: &str, mesh: &Mesh, sw: Swing, bone: u16, from: V3) -> usize {
        let under = self.under();
        let m: M = &mut *self.mem;
        let (cu, cf, cm, name) = (self.k.figure(&under), self.k.figure(self.f), self.k.mesh(mesh), self.k.text(what));
        let mut c: CSway = unsafe { std::mem::zeroed() };
        let why = unsafe { swing_rope(m, name, CSwing { amount: sw.amount, bones: sw.bones }, &cm, bone, f3(from), &cu, &cf, threads(), &mut c) };
        match swing::rope(what, sw, mesh, bone, from, &under, self.f) {
            Ok(a) => { assert!(why.is_null(), "{what}: {}", text(why)); let n = same_sway(what, &a, &c); self.sways.push(a); self.cs.push(c); self.put(mesh, vec![vec![(bone, 1.)]; mesh.vertices()], true); n }
            Err(e) => { assert_eq!(e, text(why), "{what}"); 1 }
        }
    }
    /// All of it on the body, as make.rs has it before it swings.
    pub fn whole(&self) -> Figure {
        let mut f = self.f.clone();
        let (body, mut mesh) = (self.f.mesh.faces(), f.mesh.triangulate());
        mesh.append(&self.worn);
        let of = |on: &[u32]| relay_mesh::Data::U32(std::sync::Arc::new((0..body).map(|_| 0).chain(on.iter().copied()).collect()));
        mesh.set_layer("swing", relay_mesh::Domain::Face, of(&self.swings));
        mesh.set_layer("worn", relay_mesh::Domain::Face, of(&vec![1; self.swings.len()]));
        f.mesh = mesh;
        f.skin.extend(self.skin.iter().cloned().map(relay_art::rig::hang));
        f
    }
    /// Its clips gone through, and what came of it put on.
    pub fn swing(&mut self, what: &str, f: &Figure, quick: bool, times: &mut [f64; 2]) -> (usize, Figure, swing::Swung, CSwings, CFigure) {
        let m: M = &mut *self.mem;
        let mut cf = self.k.figure(f);
        for (c, a) in unsafe { std::slice::from_raw_parts_mut(cf.clips.p, cf.clips.n) }.iter_mut().zip(&f.clips) {
            let mut s = CStage { floored: a.stage.floor.is_some(), floor: a.stage.floor.unwrap_or(0.), things: none(), loose: none() };
            for t in &a.stage.things { let (n, g) = (self.k.text(&t.name), self.k.mesh(&t.mesh)); unsafe { stage_put(m, &mut s, n, &g, false) } }
            c.stage = self.k.one(s).cast();
        }
        let sways = self.k.list(self.cs.clone());
        let t = std::time::Instant::now();
        let a = relay_art::threads::apart(threads() as usize, || swing::swung(f, &self.sways, &f.clips, &swing::Kept::default(), quick)).unwrap();
        times[0] += t.elapsed().as_secs_f64();
        let mut c: CSwings = unsafe { std::mem::zeroed() };
        let t = std::time::Instant::now();
        let why = unsafe { swing_all(m, &cf, sways, cf.clips, null(), quick, threads(), &mut c) };
        times[1] += t.elapsed().as_secs_f64();
        assert!(why.is_null(), "{what}: {}", text(why));
        stays(what, f, &cf);
        for (a, c) in self.sways.iter().zip(sways.get()) { same_sway(&format!("{what}: after it swung"), a, c); }
        let mut n = 0;
        for (i, (a, c)) in a.sims.iter().zip(c.sims.get()).enumerate() {
            assert_eq!(a.is_some(), c.is);
            let Some(a) = a else { continue };
            assert!(vs(&a.rest) == vs(c.rest.get()) && a.tris == c.tris.get(), "{what}: sheet {i}");
            for (k, (a, c)) in a.at.iter().zip(c.at.get()).enumerate() {
                assert_eq!(a.len(), c.n);
                for (j, (a, c)) in a.iter().zip(c.get()).enumerate() { assert!(vs(a) == vs(c.get()), "{what}: sheet {i}, clip {k}, frame {j}: where it went"); n += a.len() }
            }
            assert_eq!(goes(&a.with), cgoes(&c.with));
            assert_eq!((bits(&a.new), a.thick.to_bits()), (bits(c.new.get()), c.thick.to_bits()), "{what}: sheet {i}");
            same(what, &a.whole, &take(&c.whole));
        }
        assert_eq!((a.sims.len(), a.skins.len(), a.said.len(), a.chains.len(), a.clips.len()), (c.sims.n, c.skins.n, c.said.n, c.chains.n, c.clips.n), "{what}");
        assert_eq!(a.joints.iter().map(|j| (j.name.clone(), j.parent.unwrap_or(usize::MAX), tb(&trs(&j.rest)))).collect::<Vec<_>>(), c.joints.get().iter().map(|j| (text(j.name), j.parent, tb(&j.rest))).collect::<Vec<_>>(), "{what}: joints");
        for (i, (a, c)) in a.skins.iter().zip(c.skins.get()).enumerate() { skins(&format!("{what}: skin {i}"), &a.0, &c.mesh, &c.skin); assert_eq!((bits(&a.1), a.2.to_bits()), (bits(c.new.get()), c.thick.to_bits())); n += a.1.len() }
        for (i, (a, c)) in a.clips.iter().zip(c.clips.get()).enumerate() { assert!(poses(a, c), "{what}: poses of clip {i}: {}", off(a, c)); n += a.iter().map(Vec::len).sum::<usize>() }
        for (a, c) in a.said.iter().zip(c.said.get()) {
            assert_eq!((a.of.clone(), a.bones, a.off_mm.map(f32::to_bits), a.on_limbs_mm.map(|x| x.map(f32::to_bits)), a.swings_mm.to_bits(), a.loop_mm.to_bits()), (text(c.of), c.bones, c.off_mm.map(f32::to_bits), c.limbs.then(|| c.on_limbs_mm.map(f32::to_bits)), c.swings_mm.to_bits(), c.loop_mm.to_bits()), "{what}: said");
            assert_eq!(a.line.as_ref().map(|l| (l.0.to_bits(), bits(&l.1))), c.lined.then(|| (c.line.to_bits(), bits(c.in_clips.get()))), "{what}: its line");
        }
        for (a, c) in a.chains.iter().zip(c.chains.get()) { let h = unsafe { &*c.chain.cast::<CChain>() }; assert_eq!((a.of.clone(), a.parent.clone(), a.bones.clone(), a.radius.to_bits()), (text(h.of), text(h.parent), c.bones.get().iter().map(|b| text(*b)).collect(), h.radius.to_bits()), "{what}: chains") }
        // Put on.
        let mut on = f.clone();
        a.onto(&mut on);
        let mut con = lent_figure(m, &cf);
        unsafe { swing_onto(m, &c, &mut con, threads()) }
        skins(&format!("{what}: put on"), &on, &con.mesh, &con.skin);
        assert_eq!((on.joints.len(), on.chains.len(), on.swung.len()), (con.joints.n, con.chains.n, con.swung.n));
        for (a, c) in on.clips.iter().zip(con.clips.get()) { assert!(poses(&a.frames, &c.frames), "{what}: put on, {}", a.name) }
        n += on.skin.len();
        for (k, (s, cs)) in a.sims.iter().zip(c.sims.get()).enumerate() {
            let Some(s) = s else { continue };
            let (a, c) = (swing::placed(&on, k, s), unsafe { swing_placed(m, &con, k, cs, threads()) });
            assert_eq!(a.iter().map(|p| (p.0, goes(std::slice::from_ref(&p.1)).remove(0), p.2.to_bits())).collect::<Vec<_>>(), c.get().iter().map(|p| (p.v, p.by.get().iter().map(|x| (x.0, x.1.to_bits())).collect(), p.much.to_bits())).collect::<Vec<_>>(), "{what}: placed");
            n += a.len();
        }
        let (l, cl) = (swing::limbs(&on), unsafe { swing_limbs(m, &con) });
        assert_eq!(l.iter().map(|l| (l.bone.clone(), b3(l.from), b3(l.to), l.radius.to_bits())).collect::<Vec<_>>(), cl.get().iter().map(|l| (text(l.bone), b3(l.from), b3(l.to), l.radius.to_bits())).collect::<Vec<_>>(), "{what}: limbs");
        for k in 0..on.clips.len() {
            let (w, cw) = (swing::wild(&on, k), unsafe { swing_wild(m, &con, k) });
            assert_eq!(w.iter().map(|w| (w.message.clone(), w.fix.clone(), w.severity == relay_art::check::Severity::Error)).collect::<Vec<_>>(), cw.get().iter().map(|w| (text(w.message), text(w.fix), w.error)).collect::<Vec<_>>(), "{what}: wild");
            n += w.len();
        }
        (n + l.len(), on, a, c, con)
    }
}
/// A figure thinned out.
pub fn fewer(what: &str, f: &Figure, some: &[usize]) -> usize {
    let (mut k, mut mem, mut n) = (Keep::default(), Mem::new(), 0);
    let m: M = &mut *mem;
    let cf = k.figure(f);
    for tris in some {
        let (mut c, mut why): (CFigure, Text) = (cf, null());
        let ok = unsafe { dress_fewer(m, &cf, cf.clips, *tris, threads(), &mut c, &mut why) };
        match f.fewer(*tris) {
            Ok(a) => {
                assert!(ok, "{what}: {}", text(why));
                skins(&format!("{what}: with {tris} faces"), &a, &c.mesh, &c.skin);
                for (a, c) in a.morphs.iter().zip(c.morphs.get()) { assert_eq!(a.moves.iter().map(|x| (x.0, b3(x.1))).collect::<Vec<_>>(), c.moves.get().iter().map(|x| (x.v, b3(x.by))).collect::<Vec<_>>(), "{what}: morph {}", a.name); n += a.moves.len() }
                n += a.skin.len();
            }
            Err(e) => { assert!(!ok); assert_eq!(e, text(why), "{what}"); n += 1 }
        }
    }
    n
}
/// Made-up movements told by a few shapes, sheets with their long sides cut, and what goes along with a hand.
pub fn odds(r: &mut Rng, on: &On, times: usize) -> usize {
    let (mut k, mut mem, mut n) = (Keep::default(), Mem::new(), 0);
    let m: M = &mut *mem;
    for i in 0..times {
        let (poses, points, ways) = (r.below(14), r.below(60) + usize::from(i % 7 > 0), 1 + r.below(5));
        let base: Vec<Vec<V3>> = (0..ways).map(|_| (0..points).map(|_| r.v()).collect()).collect();
        let moves: Vec<Vec<V3>> = (0..poses).map(|_| { let by: Vec<f32> = (0..ways).map(|_| r.s()).collect(); (0..points).map(|v| (0..ways).fold([0.; 3], |s, w| relay_mesh::math::add(s, relay_mesh::math::mul(base[w][v], by[w])))).collect() }).collect();
        let (left, most) = ([1e-4, 0.01, 0.3][i % 3], r.below(9));
        let (a, much) = follow::shapes(&moves, left, most);
        let list = moves.iter().map(|x| k.list(x.clone())).collect();
        let (mut ca, mut cm) = (none(), none());
        unsafe { follow_shapes(m, k.list(list), left, most, threads(), &mut ca, &mut cm) }
        assert!(a.iter().map(|x| vs(x)).eq(ca.get().iter().map(|x| vs(x.get()))) && much.iter().map(|x| bits(x)).eq(cm.get().iter().map(|x| bits(x.get()))), "shapes {i}");
        n += a.len() * points + 1;
        if i % 20 > 0 { continue }
        let tris: Vec<[u32; 3]> = (0..1 + r.below(40)).map(|_| [r.below(30) as u32, r.below(30) as u32, r.below(30) as u32]).filter(|t| t[0] != t[1] && t[1] != t[2] && t[0] != t[2]).collect();
        let mut x = Mesh::from_triangles((0..30).map(|_| r.v()).collect(), &tris);
        let c = x.corner_verts.len();
        x.set_layer("uv", relay_mesh::Domain::Corner, relay_mesh::Data::V2(std::sync::Arc::new((0..c).map(|_| [r.f(), r.f()]).collect())));
        x.set_layer("normal", relay_mesh::Domain::Corner, relay_mesh::Data::V3(std::sync::Arc::new((0..c).map(|_| r.v()).collect())));
        x.set_layer("mat", relay_mesh::Domain::Face, relay_mesh::Data::U32(std::sync::Arc::new((0..tris.len()).map(|i| i as u32).collect())));
        x.set_layer("wear", relay_mesh::Domain::Point, relay_mesh::Data::F32(std::sync::Arc::new((0..30).map(|_| r.f()).collect())));
        x.set_layer("tint", relay_mesh::Domain::Point, relay_mesh::Data::V3(std::sync::Arc::new((0..30).map(|_| r.v()).collect())));
        let (most, under, g) = (0.2 + r.f(), r.s(), k.mesh(&x));
        let a = swing::finer(x, most, under);
        same(&format!("finer {i}"), &a, &take(&unsafe { swing_finer(m, &g, most, under, threads()) }));
        n += a.vertices();
    }
    for (s, c) in on.sways.iter().zip(&on.cs) { for all in [true, false] {
        let mut s = s.clone();
        let mut c = *c;
        let by = Trs { t: r.v(), r: relay_art::rig::math::norm([r.s(), r.s(), r.s(), r.s()]), s: [1.; 3] };
        let with: Vec<bool> = on.f.joints.iter().map(|_| all).collect();
        let w = k.list(with.iter().map(|x| u8::from(*x)).collect());
        s.goes(&by, &with);
        unsafe { swing_goes(m, &mut c, &trs(&by), w) }
        n += same_sway("goes", &s, &c);
    } }
    n
}
/// A body that sits down on a box: a clip of its own standing one.
pub fn sits(f: &Figure, c: &Clip, stool: bool) -> Clip {
    let mut c = c.clone();
    c.name = "Sit".into();
    c.looped = false;
    let find = |n: &str| f.joints.iter().position(|j| j.name == n).unwrap();
    let (hips, legs) = (find("pelvis"), [find("thigh_l"), find("thigh_r"), find("calf_l"), find("calf_r")]);
    let n = c.frames.len();
    let to = |p: &mut Vec<Trs>, j: usize, a: f32| {
        // About the figure's own side to side.
        let g = relay_art::rig::globals(&f.joints, p);
        let q = relay_art::rig::math::axis([1., 0., 0.], a);
        let up = f.joints[j].parent.map_or([0., 0., 0., 1.], |u| g[u].r);
        p[j].r = relay_art::rig::math::norm(relay_art::rig::math::qmul(relay_art::rig::math::inv(up), relay_art::rig::math::qmul(q, g[j].r)));
    };
    for (i, p) in c.frames.iter_mut().enumerate() {
        let x = (i as f32 / n as f32 * 1.6).min(1.);
        for j in &legs[..2] { to(p, *j, -1.5 * x) }
        for j in &legs[2..] { to(p, *j, 1.5 * x) }
        p[hips].t = relay_mesh::math::add(p[hips].t, relay_art::rig::math::turn(relay_art::rig::math::inv(relay_art::rig::globals(&f.joints, p)[f.joints[hips].parent.unwrap_or(0)].r), [0., 0.1 * x, -0.42 * x]));
    }
    if stool { c.stage.put("stool".into(), relay_art::shapes::shape_mesh(&relay_art::recipe::Shape::Box { size: [0.4, 0.4, 0.4], bev: 0.02, seg: 2 }, &Default::default()).unwrap()) }
    c
}
/// Four frames of a clip with both legs lifted in front by so much: what is hung from the hips is thrown up by them.
pub fn lifted(f: &Figure, c: &Clip, by: f32) -> Clip {
    let mut c = Clip { name: format!("Up{:.0}", by * 1000.), looped: false, frames: c.frames[..4].to_vec(), ..c.clone() };
    for p in &mut c.frames { for j in ["thigh_l", "thigh_r"] {
        let (j, g) = (f.joints.iter().position(|x| x.name == j).unwrap(), relay_art::rig::globals(&f.joints, p));
        let (q, up) = (relay_art::rig::math::axis([1., 0., 0.], -by), f.joints[j].parent.map_or([0., 0., 0., 1.], |u| g[u].r));
        p[j].r = relay_art::rig::math::norm(relay_art::rig::math::qmul(relay_art::rig::math::inv(up), relay_art::rig::math::qmul(q, g[j].r)));
    } }
    c
}
#[allow(dead_code)] fn unused(_: Xf) {}
/// Bones and weights fitted to made-up cloth that turns, bends and is drawn out.
pub fn fits(r: &mut Rng, times: usize) -> usize {
    let mut n = 0;
    for i in 0..times {
        let (mut k, mut mem) = (Keep::default(), Mem::new());
        let m: M = &mut *mem;
        let a: [[f64; 3]; 3] = std::array::from_fn(|_| std::array::from_fn(|_| r.s() as f64));
        let q = r.trs().r;
        assert_eq!(swing::turned(&a, q).map(f32::to_bits), unsafe { follow_turned(&a, Q4(q)) }.0.map(f32::to_bits), "{i}: turned");
        let (wide, high) = (3 + r.below(9), 3 + r.below(9));
        let rest: Vec<V3> = (0..wide * high).map(|v| { let j = r.v(); [(v % wide) as f32 * 0.03 + j[0] * 0.004, j[1] * 0.01, (v / wide) as f32 * -0.03 + j[2] * 0.004] }).collect();
        let tris: Vec<[u32; 3]> = (0..high - 1).flat_map(|y| (0..wide - 1).flat_map(move |x| { let a = (y * wide + x) as u32; let w = wide as u32; [[a, a + 1, a + w], [a + 1, a + w + 1, a + w]] })).collect();
        let (body, bones) = (1 + r.below(4), 1 + r.below(12));
        let moves: Vec<(Trs, f32)> = (0..1 + r.below(6)).map(|_| (Trs { s: [1.; 3], ..r.trs() }, r.s() * 9.)).collect();
        let to: Vec<Vec<V3>> = moves.iter().map(|(t, b)| rest.iter().map(|p| t.point([p[0], p[1] + (p[2] * b).sin() * 0.05, p[2]])).collect()).collect();
        let turns = follow::Turns::new(&rest, &tris);
        let (cr, ct) = (k.list(rest.clone()), k.list(tris.clone()));
        let ch = unsafe { follow_turns(m, cr, ct) };
        for x in &to {
            let a = turns.at(&rest, &tris, x);
            let mut c = none();
            unsafe { follow_turns_at(m, &ch, cr, ct, k.list(x.clone()), threads(), &mut c) }
            assert!(a.iter().map(|x| format!("{x:?}")).eq(c.get().iter().map(|x| format!("{x:?}"))), "{i}: how it turned");
        }
        let near = relay_art::rig::dress::round(&tris, rest.len());
        let some = |r: &mut Rng, all: usize| -> W { let mut w: W = (0..1 + r.below(4)).map(|_| (r.below(all) as u16, 0.05 + r.f())).collect(); w.sort_by_key(|x| x.0); w.dedup_by_key(|x| x.0); let s: f32 = w.iter().map(|x| x.1).sum(); w.iter_mut().for_each(|x| x.1 /= s); w };
        let own: Vec<W> = rest.iter().map(|_| some(r, body)).collect();
        let w: Vec<W> = rest.iter().map(|_| some(r, body + bones)).collect();
        let share: Vec<f32> = rest.iter().map(|_| (r.f() * 1.6 - 0.2).clamp(0., 1.)).collect();
        let above: Vec<Option<usize>> = (0..bones).map(|b| (b % 3 > 0).then(|| b - 1)).collect();
        let middle: Vec<V3> = (0..bones).map(|_| rest[r.below(rest.len())]).collect();
        let by: Vec<Vec<Xf>> = to.iter().map(|_| (0..body).map(|_| Trs { s: [1.; 3], ..r.trs() }.xf()).collect()).collect();
        let holder = r.below(body);
        let start: Vec<Vec<Trs>> = by.iter().map(|b| vec![Trs::of(&b[holder]); bones]).collect();
        let cn = near.iter().map(|x| k.list(x.clone())).collect();
        let cn = k.list(cn);
        let mut c = CFit { rest: cr, near: &cn, own: gives(&mut k, &own), share: k.list(share.clone()), above: k.list(above.iter().map(|a| a.unwrap_or(usize::MAX)).collect()), middle: k.list(middle.clone()), holder, body, w: gives(&mut k, &w), on: none(), told: none(), threads: threads() };
        let cp = (0..to.len()).map(|p| CFitPose { by: k.list(by[p].clone()), to: k.list(to[p].clone()), own: k.pose(&start[p]) }).collect();
        let cp = k.list(cp);
        let mut a = follow::Fit::new(&rest, &near, w, own, &share, &above, &middle, (holder, body));
        let mut ap: Vec<follow::Pose> = (0..to.len()).map(|p| follow::Pose { by: &by[p], to: to[p].clone(), own: start[p].clone() }).collect();
        unsafe { follow_tell(m, &mut c) }
        for pass in 0..3 {
            a.fit(&mut ap, 1);
            unsafe { follow_fit(m, &mut c, cp, 1) }
            for (p, (a, c)) in ap.iter().zip(cp.get()).enumerate() { assert_eq!(a.own.iter().map(|t| tb(&trs(t))).collect::<Vec<_>>(), c.own.get().iter().map(tb).collect::<Vec<_>>(), "{i}: pass {pass}, bones of pose {p}") }
            n += super::both::same_weights(&format!("{i}: pass {pass}"), &a.w, &c.w);
        }
    }
    n
}
