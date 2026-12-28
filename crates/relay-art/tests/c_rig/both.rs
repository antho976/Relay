//! `c/rig` beside `src/rig`: figures given to both and each bit of what they say. What a figure is in C is here for the tests of what is
//! written on it too (`c_human.rs`).

use super::mesh::c::{CMesh, List, Mem, V3f};
use super::mesh::{b, b3};
use relay_art::rig::{self, math::Trs, Clip, Figure, Hang, Joint, Morph};
use relay_mesh::math::{Xf, V3};
use std::ffi::{c_char, c_void, CStr, CString};
use std::ptr::{null, null_mut};

pub type Text = *const c_char;
#[repr(C)] #[derive(Clone, Copy)] pub struct CTrs { pub t: V3, pub r: [f32; 4], pub s: V3 }
#[repr(C)] #[derive(Clone, Copy)] pub struct CQuat(pub [f32; 4]);
#[repr(C)] #[derive(Clone, Copy)] pub struct CXf(pub [[f64; 4]; 3]);
#[repr(C)] #[derive(Clone, Copy)] pub struct CJoint { pub name: Text, pub parent: usize, pub rest: CTrs }
#[repr(C)] #[derive(Clone, Copy, Debug, PartialEq)] pub struct Share { pub bone: u16, pub by: f32 }
pub type CHang = [Share; 8];
#[repr(C)] #[derive(Clone, Copy)] pub struct Move { pub v: u32, pub by: V3 }
#[repr(C)] #[derive(Clone, Copy)] pub struct CMorph { pub name: Text, pub moves: List<Move> }
#[repr(C)] #[derive(Clone, Copy)] pub struct CEvent { pub name: Text, pub t: f32, pub long: f32, pub bone: Text }
#[repr(C)] #[derive(Clone, Copy)] pub struct BorneTime { pub from: f32, pub to: f32, pub by: u32 }
#[repr(C)] #[derive(Clone, Copy)] pub struct GripTime { pub limb: usize, pub from: f32, pub to: f32 }
#[repr(C)] #[derive(Clone, Copy)] pub struct CRoamed {
    pub under: u32, pub slope: [f32; 2], pub goes: V3, pub borne: List<BorneTime>, pub grips: List<GripTime>,
    pub has: [bool; 4], pub water: f32, pub stands: f32, pub pit: f32, pub edge: V3, pub away: List<usize>,
}
#[repr(C)] #[derive(Clone, Copy)] pub struct CClip {
    pub name: Text, pub fps: f32, pub looped: bool, pub thin: bool, pub frames: List<List<CTrs>>, pub before: List<CTrs>, pub morphs: List<List<f32>>, pub notes: List<Text>,
    pub did: List<u8>, pub expects: List<u8>, pub stage: *const c_void, pub things: usize, pub physics: *const c_void, pub free: List<u8>, pub lap: List<[f32; 2]>, pub events: List<CEvent>,
    pub tossed: List<[f32; 2]>, pub props: List<u8>, pub roam: CRoamed,
}
#[repr(C)] #[derive(Clone, Copy)] pub struct CDriven { pub joint: usize, pub of: usize, pub line: V3, pub how: u32, pub share: f32, pub up: V3 }
#[repr(C)] #[derive(Clone, Copy)] pub struct CSlide { pub joint: usize, pub of: [usize; 2], pub share: f32, pub more: *const c_void }
#[repr(C)] #[derive(Clone, Copy)] pub struct ChainOf { pub bones: List<Text>, pub chain: *const c_void }
#[repr(C)] #[derive(Clone, Copy)] pub struct FinePart { pub part: u32, pub slot: u32, pub mesh: *const CMesh }
#[repr(C)] #[derive(Clone, Copy)] pub struct CFigure {
    pub name: Text, pub joints: List<CJoint>, pub mesh: CMesh, pub skin: List<CHang>, pub mats: List<Text>, pub morphs: List<CMorph>, pub clips: List<CClip>, pub look: [List<u8>; 4],
    pub loose: usize, pub notes: List<Text>, pub maps: *const c_void, pub cloth: List<u8>, pub driven: List<CDriven>, pub slides: List<CSlide>, pub hung: List<u8>, pub parts: List<Text>, pub named: List<Text>,
    pub sways: List<u8>, pub chains: List<ChainOf>, pub swung: List<u8>, pub holds: List<u8>, pub lift: f32, pub arches: List<u8>, pub pitch: f32, pub high: f32, pub fluff: f32, pub blend: List<u8>,
    pub fine: List<FinePart>, pub keeps: List<u32>, pub grooms: List<u8>, pub hairy: List<Text>, pub bald: *const c_void, pub bare: *const CFigure, pub dress: u32, pub cut: u32, pub sewn: u32,
    pub girth: *const c_void, pub stoop: f32,
}
#[repr(C)] #[derive(Clone, Copy, Debug, PartialEq)] pub struct Lean { pub was: V3, pub now: V3 }      // c: Lean
#[repr(C)] #[derive(Clone, Copy)] pub struct Build { pub height: f64, pub legs: f64, pub arms: f64, pub width: f64, pub head: f64, pub neck: f64, pub length: f64, pub fingers: bool, pub tail: u32 }
#[repr(C)] #[derive(Clone, Copy)] pub struct SkelBone { pub name: Text, pub on: Text, pub at: V3 }
#[repr(C)] #[derive(Clone, Copy)] pub struct NearAsk { pub of: *mut c_void, pub near: Option<extern "C" fn(*mut c_void, Text, *const Text, usize) -> Text> }
#[repr(C)] #[derive(Clone, Copy)] pub struct Footing { pub foot: usize, pub to: List<V3> }
#[repr(C)] #[derive(Clone, Copy)] pub struct SkinAt { pub at: V3, pub on: CHang }
#[repr(C)] #[derive(Clone, Copy)] pub struct RestPart { pub name: Text, pub kind: u32, pub bone: usize, pub skin: List<SkinAt>, pub can: usize, pub all: List<SkinAt>, pub has_palm: bool, pub palm: V3 }
#[repr(C)] #[derive(Clone, Copy)] pub struct RigFinding { pub check: Text, pub error: bool, pub message: Text, pub fix: Text, pub of: List<Text> }
#[repr(C)] #[derive(Clone, Copy)] pub struct OnBone { pub bone: usize, pub at: V3 }
#[repr(C)] #[derive(Clone, Copy)] pub struct FootSkin { pub points: List<SkinAt>, pub bare: List<OnBone> }
#[repr(C)] #[derive(Clone, Copy)] pub struct LevelAsk { pub of: *const c_void, pub flat: extern "C" fn(*const c_void, V3f) -> V3f }
#[repr(C)] #[derive(Clone, Copy)] pub struct Stand { pub foot: usize, pub runs: List<[usize; 2]>, pub high: List<f32> }
#[repr(C)] #[derive(Clone, Copy)] pub struct Twist { pub count: u32, pub bend: bool, pub fingers: bool }
#[repr(C)] #[derive(Clone, Copy)] pub struct CoatAsk { pub of: *const c_void, pub long: extern "C" fn(*const c_void, V3f) -> f32, pub size: f32 }
type M = *mut Mem;
type F = *const CFigure;
type P = List<CTrs>;
extern "C" {
    pub fn quat_axis(a: V3f, r: f32) -> CQuat;
    pub fn quat_euler(d: D3) -> CQuat;
    pub fn quat_slerp(a: CQuat, b: CQuat, t: f32) -> CQuat;
    pub fn quat_between(a: V3f, b: V3f) -> CQuat;
    pub fn quat_degrees(q: CQuat) -> f32;
    pub fn quat_leant(a: V3f, b: V3f, v: V3f) -> V3f;
    pub fn trs_from(a: *const CTrs, p: *const CTrs) -> CTrs;
    pub fn trs_mix(a: *const CTrs, b: *const CTrs, t: f32) -> CTrs;
    pub fn trs_xf(a: *const CTrs) -> CXf;
    pub fn trs_of(m: *const CXf) -> CTrs;
    pub fn trs_invert(m: *const CXf) -> CXf;
    pub fn rig_rest(m: M, f: F) -> P;
    pub fn rig_globals(m: M, j: *const List<CJoint>, p: P, out: *mut P);
    pub fn rig_locals(m: M, j: *const List<CJoint>, p: P, out: *mut P);
    pub fn rig_stands(m: M, f: F) -> P;
    pub fn rig_hang_on(w: List<Share>, most: usize) -> CHang;
    pub fn rig_moves(m: M, f: F, p: P, out: *mut List<CXf>);
    pub fn rig_there(m: M, f: F, p: P, v: usize) -> V3f;
    pub fn rig_posed(m: M, f: F, p: P, a: List<f32>, threads: u32) -> List<V3>;
    pub fn rig_points(m: M, f: F, p: P, some: List<u32>) -> List<V3>;
    pub fn rig_posed_mesh(m: M, f: F, p: P, a: List<f32>, threads: u32) -> CMesh;
    pub fn rig_smooth_normals(m: M, mesh: *const CMesh) -> List<V3>;
    pub fn rig_upright(s: Text, out: *mut V3) -> bool;
    pub fn rig_close(m: M, f: F, mesh: *mut CMesh, coat: *const CoatAsk);
    pub fn rig_seen(m: M, f: F, mesh: *mut CMesh, threads: u32);
    pub fn rig_quoted(m: M, s: Text) -> Text;
    pub fn rig_num(m: M, x: f32) -> Text;
    pub fn clip_tossed(c: *const CClip, i: usize) -> bool;
    pub fn clip_borne(c: *const CClip, i: usize) -> u32;
    pub fn clip_leans(c: *const CClip, i: usize) -> bool;
    pub fn clip_at(m: M, c: *const CClip, t: f32, out: *mut P);
    pub fn clip_round(c: *const CClip) -> bool;
    pub fn clip_near(m: M, c: *const CClip, t: f32, off: f32, out: *mut P) -> f32;
    pub fn clip_travelled(m: M, c: *const CClip, out: *mut CClip) -> bool;
    pub fn rig_twin(m: M, s: Text) -> Text;
    pub fn rig_is_left(s: Text) -> bool;
    pub fn skel_hang(m: M, b: List<SkelBone>, near: NearAsk, out: *mut List<CJoint>, why: *mut Text) -> bool;
    pub fn skel_template(m: M, kind: Text, b: *const Build, near: NearAsk, out: *mut List<SkelBone>, why: *mut Text) -> bool;
    pub fn skel_tall(kind: Text) -> f64;
    pub fn moved_plain(m: M, s: Text) -> Text;
    pub fn moved_matched(m: M, a: F, b: F, map: List<[Text; 2]>) -> List<usize>;
    pub fn moved_ahead(m: M, f: F, out: *mut [f32; 2]) -> bool;
    pub fn moved_swapped(m: M, f: F) -> bool;
    pub fn moved_facing(m: M, a: F, b: F) -> f32;
    pub fn moved_onto(m: M, a: F, c: *const CClip, b: F, fps: f32, map: List<[Text; 2]>, out: *mut CClip, why: *mut Text) -> bool;
    pub fn moved_footing(m: M, a: F, c: *const CClip, b: F, map: List<[Text; 2]>) -> List<Footing>;
    pub fn moved_standing(m: M, a: F, c: *const CClip, b: F, fps: f32, n: usize, map: List<[Text; 2]>, way: *mut V3) -> List<Stand>;
    pub fn rig_shod(t: f64, from: f32, to: f32) -> f64;
    pub fn rig_add_helpers(m: M, f: *mut CFigure, r: Twist, lift: f32, threads: u32, why: *mut Text) -> bool;
    pub fn rig_drive(m: M, f: F, c: *mut CClip);
    pub fn rig_poses(m: M, f: F, feet: bool) -> List<P>;
    pub fn rest_parts(m: M, f: F) -> List<RestPart>;
    pub fn rest_is(p: *const RestPart, w: Text) -> bool;
    pub fn rig_added(m: M, f: F) -> List<u8>;
    pub fn pieces_budget(m: M, f: F, class: Text, budget: usize, out: *mut RigFinding) -> bool;
    pub fn pieces_floating(m: M, f: F, threads: u32) -> List<RigFinding>;
    pub fn motion_feet(m: M, f: F) -> List<usize>;
    pub fn motion_soles(m: M, f: F, foot: usize, g: P, high: f32, many: usize) -> List<OnBone>;
    pub fn motion_skin(m: M, f: F, foot: usize, rest: P, many: usize) -> FootSkin;
    pub fn motion_skin_at(m: M, s: *const FootSkin, f: F, pose: P) -> List<V3>;
    pub fn motion_scale(rest: P) -> f32;
    pub fn motion_size(f: F, rest: P) -> f32;
    pub fn motion_turned(c: *const CClip) -> f32;
    pub fn motion_going(m: M, f: F, c: *const CClip, level: *const LevelAsk) -> V3f;
    pub fn motion_stands(m: M, f: F, c: *const CClip, own: bool, level: *const LevelAsk, way: *mut V3) -> List<Stand>;
}
#[repr(C)] #[derive(Clone, Copy)] pub struct PlaceAsk { pub of: *mut c_void, pub look: extern "C" fn(*mut c_void, M, Text, *mut [f64; 3], *mut [f64; 3], *mut Text) -> bool }
#[repr(C)] #[derive(Clone, Copy)] pub struct FarAsk { pub of: *const c_void, pub is: extern "C" fn(*const c_void, usize, V3f) -> bool }
#[repr(C)] #[derive(Clone, Copy)] pub struct OnSkin { pub at: V3, pub out: V3 }
#[repr(C)] #[derive(Clone, Copy)] pub struct CGround { pub ways: [V3; 3], pub at: V3, pub half: [f32; 2], pub high: List<f32>, pub lift: f32 }
use super::mesh::c::Bvh as CBvh;
extern "C" {
    pub fn mount_point(m: M, bones: *const PlaceAsk, on: *const CBvh, place: Text, far: *const FarAsk, out: *mut OnSkin, why: *mut Text) -> bool;
    pub fn mount_ground(m: M, on: *const CBvh, at: OnSkin, half: *const f32, bend: bool, sink: f32) -> CGround;
    pub fn mount_plumb(at: OnSkin, sink: f32) -> CGround;
    pub fn mount_at_belt(m: M, g: *mut CGround, belt: List<[V3; 3]>, sink: f32);
    pub fn mount_clear(m: M, g: *mut CGround, on: *const CBvh, kit: List<V3>, belt: List<[V3; 3]>, tri: *mut usize, deep: *mut f32) -> bool;
    pub fn mount_xf(g: *const CGround) -> CXf;
    pub fn mount_seat(g: *const CGround) -> V3f;
    pub fn mount_lay(m: M, g: *const CGround, mesh: *mut CMesh);
    pub fn mount_half(mesh: *const CMesh, bend: bool, out: *mut f32);
}
struct Asked<'a>(&'a [relay_art::recipe::BoneRecipe], Keep);
extern "C" fn look(of: *mut c_void, _: M, s: Text, o: *mut [f64; 3], d: *mut [f64; 3], why: *mut Text) -> bool {
    let a = unsafe { &mut *of.cast::<Asked<'_>>() };
    match relay_art::star_lines::look(a.0, &text(s)) { Ok(l) => { unsafe { *o = [l[0], l[1], l[2]]; *d = [l[3], l[4], l[5]] }; true } Err(e) => { unsafe { *why = a.1.text(&e.to_string()) }; false } }
}
extern "C" fn is_far(_: *const c_void, tri: usize, p: V3f) -> bool { far(tri, p.0) }
fn far(tri: usize, p: V3) -> bool { tri % 3 == 0 && p[2] < 1. }

/// Things mounted on a body.
pub fn mounted(what: &str, f: &Figure, r: &mut Rng, times: usize) -> usize {
    use rig::mount::{self, Ground};
    let (mut keep, mut mem) = (Keep::default(), Mem::new());
    let m = &mut *mem as M;
    let g = rig::globals(&f.joints, &f.rest());
    let bones = mount::bones(f, &g);
    let tris: Vec<[V3; 3]> = f.mesh.tris().map(|t| t.map(|v| f.mesh.positions[v as usize])).collect();
    if tris.is_empty() { return 0 }
    let on = relay_mesh::bvh::Bvh::new(tris.clone());
    let same = |what: &str, a: &Ground, k: &CGround| assert_eq!((a.ways.map(b3), b3(a.at), a.half.map(b), fs(&a.high), b(a.lift)), (k.ways.map(b3), b3(k.at), k.half.map(b), fs(k.high.get()), b(k.lift)), "{what}");
    let mut n = 0;
    unsafe {
        let ct = keep.list(tris.clone());
        let con = super::mesh::c::bvh_new(m, ct, 1);
        let mut asked = Asked(&bones, Keep::default());
        let ask = PlaceAsk { of: (&raw mut asked).cast(), look };
        let farther = FarAsk { of: null(), is: is_far };
        for i in 0..times {
            let bone = &f.joints[r.below(f.joints.len())].name;
            let at = [0.5, -0.3, 1.2, 1.7, r.f(), r.f(), r.s() * 3.][r.below(7)];
            let s = match i % 25 { 0 => format!("{bone}:{at}"), 1 => format!("nobone:{at}@20"), 2 => format!("{bone}:x@20"), _ => format!("{bone}:{at:.2}@{}", (r.s() * 360.) as i32) };
            let (t, mut o, mut why) = (keep.text(&s), OnSkin { at: [0.; 3], out: [0.; 3] }, null());
            let ok = mount_point(m, &ask, &con, t, if i % 2 == 0 { null() } else { &farther }, &mut o, &mut why);
            let e = if i % 2 == 0 { mount::point(&bones, &on, &s) } else { mount::point_on(&bones, &on, &s, &far) };
            let (at, out) = match e { Ok(p) => { assert!(ok, "{s}: {}", text(why)); p } Err(e) => { assert!(!ok); assert_eq!(e, text(why), "{what}: {s}"); continue } };
            assert_eq!((b3(at), b3(out)), (b3(o.at), b3(o.out)), "{what}: {s}");
            let (half, sink) = ([r.f() * 0.15, r.f() * 0.1], r.f() * 0.01);
            let bit = relay_mesh::Mesh::from_triangles((0..60).map(|_| { let v = r.v(); [v[0] * half[0], v[1] * half[1], v[2] * 0.02] }).collect(), &(0..20).map(|k| [k * 3, k * 3 + 1, k * 3 + 2]).collect::<Vec<_>>());
            for bend in [false, true] {
                let (a, k) = (Ground::new(&on, (at, out), half, bend, sink), mount_ground(m, &con, o, half.as_ptr(), bend, sink));
                same(&format!("{what}: ground at {s}"), &a, &k);
                assert_eq!((dbits(&a.xf().0), b3(a.seat())), (dbits(&mount_xf(&k).0), b3(mount_seat(&k).0)));
                let g = keep.mesh(&bit);
                let (mut x, mut y, mut h) = (bit.clone(), super::mesh::c::mesh_copy(m, &g), [0f32; 2]);
                a.lay(&mut x);
                mount_lay(m, &k, &mut y);
                super::mesh::same(&format!("{what}: laid at {s}"), &x, &super::mesh::take(&y));
                mount_half(&g, bend, h.as_mut_ptr());
                assert_eq!(mount::half(&bit, bend).map(b), h.map(b));
            }
            let belt: Vec<[V3; 3]> = tris.iter().filter(|t| (t[0][2] - at[2]).abs() < 0.03).copied().take(r.below(3) * 400).collect();
            let kit: Vec<V3> = (0..400).map(|_| { let v = r.v(); [v[0] * 0.08, v[1] * 0.02 * (i % 4) as f32, v[2] * 0.2 - 0.05] }).collect();
            let (cb, ck) = (keep.list(belt.clone()), keep.list(kit.clone()));
            let a = Ground::plumb((at, out), sink).at_belt(&belt, sink);
            let mut k = mount_plumb(o, sink);
            mount_at_belt(m, &mut k, cb, sink);
            same(&format!("{what}: plumb at {s}"), &a, &k);
            let (mut tri, mut deep) = (0, 0.);
            let ok = mount_clear(m, &mut k, &con, ck, cb, &mut tri, &mut deep);
            match a.clear(&on, &kit, &belt) { Ok(a) => { assert!(ok, "{s}: clear"); same(&format!("{what}: clear at {s}"), &a, &k); n += 1 } Err(e) => { assert!(!ok); assert_eq!((e.0, b(e.1)), (tri, b(deep))) } }
            n += 6;
        }
    }
    n
}
#[repr(C)] #[derive(Clone, Copy)] pub struct D3(pub [f64; 3]);

pub fn none<T>() -> List<T> { List { p: null_mut(), n: 0, cap: 0 } }
pub fn text(p: Text) -> String { if p.is_null() { String::new() } else { unsafe { CStr::from_ptr(p) }.to_str().unwrap().into() } }

/// What the C is given, kept as long as this is.
#[derive(Default)]
pub struct Keep(Vec<Box<dyn std::any::Any>>);
impl Keep {
    pub fn list<T: Clone + 'static>(&mut self, v: Vec<T>) -> List<T> {
        if v.is_empty() { return none() }
        let mut v = v.into_boxed_slice();
        let l = List { p: v.as_mut_ptr(), n: v.len(), cap: v.len() };
        self.0.push(Box::new(v));
        l
    }
    pub fn text(&mut self, s: &str) -> Text { let c = CString::new(s).unwrap(); let p = c.as_ptr(); self.0.push(Box::new(c)); p }
    pub fn texts<S: AsRef<str>>(&mut self, s: &[S]) -> List<Text> { let v = s.iter().map(|s| self.text(s.as_ref())).collect(); self.list(v) }
    pub fn one<T: 'static>(&mut self, x: T) -> *const T { let b = Box::new(x); let p: *const T = &*b; self.0.push(b); p }
    pub fn pose(&mut self, p: &[Trs]) -> P { self.list(p.iter().map(trs).collect()) }
    /// With lists of its own: a clone of a mesh shares them, and what the C wrote into them would be written into the Rust's as well, unseen.
    pub fn mesh(&mut self, m: &relay_mesh::Mesh) -> CMesh {
        use relay_mesh::Data;
        use std::sync::Arc;
        let mut m = m.clone();
        (m.positions, m.face_offsets, m.corner_verts) = (Arc::new(m.positions.to_vec()), Arc::new(m.face_offsets.to_vec()), Arc::new(m.corner_verts.to_vec()));
        for l in &mut m.layers { l.data = match &l.data { Data::F32(v) => Data::F32(Arc::new(v.to_vec())), Data::V2(v) => Data::V2(Arc::new(v.to_vec())), Data::V3(v) => Data::V3(Arc::new(v.to_vec())), Data::Rgba8(v) => Data::Rgba8(Arc::new(v.to_vec())), Data::U32(v) => Data::U32(Arc::new(v.to_vec())) } }
        let m = Box::new(m);
        let g = super::mesh::give(&m);
        let c = g.m;
        self.0.push(Box::new(g));
        self.0.push(m);
        c
    }
    pub fn joints(&mut self, j: &[Joint]) -> List<CJoint> { let v = j.iter().map(|j| CJoint { name: self.text(&j.name), parent: j.parent.unwrap_or(usize::MAX), rest: trs(&j.rest) }).collect(); self.list(v) }
    pub fn morphs(&mut self, m: &[Morph]) -> List<CMorph> { let v = m.iter().map(|m| CMorph { name: self.text(&m.name), moves: self.list(m.moves.iter().map(|(v, by)| Move { v: *v, by: *by }).collect()) }).collect(); self.list(v) }
    pub fn clip(&mut self, c: &Clip) -> CClip {
        use rig::roam::{ground::Under, Borne};
        let r = &c.roam;
        let roam = CRoamed {
            under: match r.under { None => 0, Some(Under::Slope(_)) => 1, Some(Under::Scene) => 2 }, slope: if let Some(Under::Slope(s)) = r.under { s } else { [0.; 2] }, goes: r.goes,
            borne: self.list(r.borne.iter().map(|(w, b)| BorneTime { from: w[0], to: w[1], by: match b { Borne::Hands => 1, Borne::Water => 2, Borne::Air => 3, Borne::Belly => 4 } }).collect()),
            grips: self.list(r.grips.iter().map(|(l, w)| GripTime { limb: *l, from: w[0], to: w[1] }).collect()),
            has: [r.water.is_some(), r.edge.is_some(), r.stands.is_some(), r.pit.is_some()], water: r.water.unwrap_or(0.), stands: r.stands.unwrap_or(0.), pit: r.pit.unwrap_or(0.), edge: r.edge.unwrap_or([0.; 3]), away: self.list(r.away.clone()),
        };
        let frames = c.frames.iter().map(|p| self.pose(p)).collect();
        let morphs = c.morphs.iter().map(|p| self.list(p.clone())).collect();
        let events = c.events.iter().map(|e| CEvent { name: self.text(&e.name), t: e.t, long: e.long.unwrap_or(-1.), bone: e.bone.as_ref().map_or(null(), |b| self.text(b)) }).collect();
        CClip {
            name: self.text(&c.name), fps: c.fps, looped: c.looped, thin: c.thin, frames: self.list(frames), before: self.pose(&c.before), morphs: self.list(morphs), notes: self.texts(&c.notes), did: none(), expects: none(),
            stage: null(), things: c.stage.things.len(), physics: null(), free: none(), lap: self.list(c.lap.clone()), events: self.list(events), tossed: self.list(c.tossed.clone()), props: none(), roam,
        }
    }
    pub fn figure(&mut self, f: &Figure) -> CFigure {
        use rig::helpers::How;
        let driven = f.driven.iter().map(|d| {
            let (how, share, up) = match d.how { How::Hold(s) => (0, s, [0.; 3]), How::Carry(s) => (1, s, [0.; 3]), How::HalfCarried => (2, 0., [0.; 3]), How::HalfHeld(u) => (3, 0., u), How::Half => (4, 0., [0.; 3]), How::Knuckle => (5, 0., [0.; 3]) };
            CDriven { joint: d.joint, of: d.of, line: d.line, how, share, up }
        }).collect();
        let chains = f.chains.iter().map(|c| ChainOf { bones: self.texts(&c.bones), chain: null() }).collect();
        let clips = f.clips.iter().map(|c| self.clip(c)).collect();
        CFigure {
            name: self.text(&f.name), joints: self.joints(&f.joints), mesh: self.mesh(&f.mesh), skin: self.list(f.skin.iter().map(hang).collect()), mats: self.texts(&f.mats), morphs: self.morphs(&f.morphs), clips: self.list(clips),
            look: [none(), none(), none(), none()], loose: f.loose, notes: self.texts(&f.notes), maps: null(), cloth: none(), driven: self.list(driven),
            slides: self.list(f.slides.iter().map(|s| CSlide { joint: s.joint, of: s.of, share: s.share, more: null() }).collect()), hung: none(), parts: self.texts(&f.parts), named: self.texts(&f.named), sways: none(), chains: self.list(chains),
            swung: none(), holds: none(), lift: f.lift, arches: none(), pitch: f.pitch, high: f.high, fluff: f.fluff, blend: none(), fine: none(), keeps: self.list(f.keeps.clone()), grooms: none(), hairy: self.texts(&f.hairy), bald: null(),
            bare: null(), dress: f.dress, cut: f.cut, sewn: f.sewn, girth: null(), stoop: f.stoop,
        }
    }
}
pub fn trs(t: &Trs) -> CTrs { CTrs { t: t.t, r: t.r, s: t.s } }
pub fn hang(h: &Hang) -> CHang { h.map(|(bone, by)| Share { bone, by }) }
pub fn bits(t: &CTrs) -> [u32; 10] { let mut o = [0; 10]; for (o, x) in o.iter_mut().zip(t.t.iter().chain(&t.r).chain(&t.s)) { *o = b(*x) } o }
pub fn pose_bits(p: &[Trs]) -> Vec<[u32; 10]> { p.iter().map(|t| bits(&trs(t))).collect() }
pub fn c_bits(p: &P) -> Vec<[u32; 10]> { p.get().iter().map(bits).collect() }
pub fn vs(v: &[V3]) -> Vec<[u32; 3]> { v.iter().map(|v| b3(*v)).collect() }
pub fn fs(v: &[f32]) -> Vec<u32> { v.iter().map(|v| b(*v)).collect() }
pub fn hang_bits(h: &CHang) -> [(u16, u32); 8] { h.map(|s| (s.bone, b(s.by))) }
fn dbits(m: &[[f64; 4]; 3]) -> [[u64; 4]; 3] { m.map(|r| r.map(super::mesh::d)) }

pub fn same_clip(what: &str, r: &Clip, c: &CClip) {
    assert_eq!((r.name.as_str(), b(r.fps), r.looped, r.thin), (text(c.name).as_str(), b(c.fps), c.looped, c.thin), "{what}: the clip");
    assert_eq!(r.frames.len(), c.frames.n, "{what}: frames");
    for (i, (a, k)) in r.frames.iter().zip(c.frames.get()).enumerate() {
        let (a, k) = (pose_bits(a), c_bits(k));
        assert!(a == k, "{what}: frame {i}, joint {:?}", a.iter().zip(&k).position(|(a, k)| a != k));
    }
    assert!(r.morphs.iter().map(|m| fs(m)).collect::<Vec<_>>() == c.morphs.get().iter().map(|m| fs(m.get())).collect::<Vec<_>>(), "{what}: morphs");
}
fn same_stands(what: &str, a: &(Vec<rig::feet::Stand>, V3), k: &List<Stand>, way: V3) {
    assert_eq!(b3(a.1), b3(way), "{what}: the ground's way {:?} {way:?}", a.1);
    let r: Vec<_> = a.0.iter().map(|s| (s.foot, s.runs.iter().map(|(a, b)| [*a, *b]).collect::<Vec<_>>(), fs(&s.high))).collect();
    let k: Vec<_> = k.get().iter().map(|s| (s.foot, s.runs.get().to_vec(), fs(s.high.get()))).collect();
    assert!(r == k, "{what}: {r:?}\n{k:?}");
}
extern "C" fn flat(of: *const c_void, p: V3f) -> V3f { V3f(unsafe { &*of.cast::<rig::roam::ground::Height>() }.flat(p.0)) }
pub extern "C" fn near(of: *mut c_void, name: Text, names: *const Text, n: usize) -> Text {
    let names: Vec<String> = (0..n).map(|i| text(unsafe { *names.add(i) })).collect();
    relay_art::nearest(&text(name), &names.iter().map(String::as_str).collect::<Vec<_>>()).map_or(null(), |s| unsafe { &mut *of.cast::<Keep>() }.text(s))
}

pub struct Rng(pub u32);
impl Rng {
    pub fn next(&mut self) -> u32 { self.0 = self.0.wrapping_mul(1_664_525).wrapping_add(1_013_904_223); self.0 >> 8 }
    pub fn f(&mut self) -> f32 { self.next() as f32 / (1u32 << 24) as f32 }
    pub fn s(&mut self) -> f32 { self.f() * 2. - 1. }
    pub fn v(&mut self) -> V3 { [self.s(), self.s(), self.s()] }
    pub fn below(&mut self, n: usize) -> usize { self.next() as usize % n.max(1) }
    pub fn trs(&mut self) -> Trs { let v = self.v(); Trs { t: self.v(), r: rig::math::norm([v[0], v[1], v[2], self.s()]), s: [1. + self.s() * 0.3; 3] } }
}

/// The poses past what most clips do.
pub fn bends(what: &str, f: &Figure) -> usize {
    let (mut keep, mut mem, mut n) = (Keep::default(), Mem::new(), 0);
    let cf = keep.figure(f);
    for feet in [false, true] {
        let (a, k) = (rig::range::poses(f, feet), unsafe { rig_poses(&mut *mem as M, &cf, feet) });
        assert_eq!(a.len(), k.n);
        for (i, (a, k)) in a.iter().zip(k.get()).enumerate() { assert!(pose_bits(a) == c_bits(k), "{what}: bends {i}") }
        n += k.n;
    }
    n
}

/// One figure, everything asked of it alone. How many answers were held against each other.
pub fn figure(what: &str, f: &Figure, r: &mut Rng, few: bool) -> usize {
    let (mut keep, mut mem) = (Keep::default(), Mem::new());
    let (m, cf) = (&mut *mem as M, keep.figure(f));
    let c: F = &cf;
    let mut n = 0;
    unsafe {
        let rest = f.rest();
        let g = rig::globals(&f.joints, &rest);
        assert!(pose_bits(&rest) == c_bits(&rig_rest(m, c)) && pose_bits(&g) == c_bits(&rig_stands(m, c)), "{what}: rest");
        let cg = keep.pose(&g);
        let mut o = none();
        rig_locals(m, &cf.joints, cg, &mut o);
        assert!(pose_bits(&rig::locals(&f.joints, &g)) == c_bits(&o), "{what}: locals");
        for j in &f.joints { names(&j.name, m, &mut keep); n += 3 }
        // Poses: of its clips, and made up ones.
        let mut poses: Vec<Vec<Trs>> = vec![rest.clone(), rest.iter().map(|t| { let q = r.trs(); Trs { r: rig::math::norm(rig::math::qmul(rig::math::slerp(rig::math::STILL, q.r, 0.2), t.r)), ..*t } }).collect()];
        for c in &f.clips { if let Some(p) = c.frames.get(r.below(c.frames.len())) { if p.len() == f.joints.len() { poses.push(p.clone()) } } }
        poses.truncate(if few { 3 } else { 8 });
        for (i, p) in poses.iter().enumerate() {
            let cp = keep.pose(p);
            let threads = [1, 8][i % 2];
            let mut o = none();
            rig_globals(m, &cf.joints, cp, &mut o);
            assert!(pose_bits(&rig::globals(&f.joints, p)) == c_bits(&o), "{what}: globals {i}");
            let (a, mut k) = (f.moves(p), none());
            rig_moves(m, c, cp, &mut k);
            assert!(a.iter().map(|x| dbits(&x.0)).eq(k.get().iter().map(|x| dbits(&x.0))), "{what}: moves {i}");
            if f.mesh.vertices() == 0 { continue }
            let amounts: Vec<f32> = (0..if i == 0 { 0 } else { f.morphs.len() }).map(|_| if r.below(4) == 0 { r.f() } else { 0. }).collect();
            let ca = keep.list(amounts.clone());
            assert!(vs(&f.posed(p, &amounts)) == vs(rig_posed(m, c, cp, ca, threads).get()), "{what}: posed {i}");
            super::mesh::same(&format!("{what}: posed mesh {i}"), &f.posed_mesh(p, &amounts), &super::mesh::take(&rig_posed_mesh(m, c, cp, ca, threads)));
            let some: Vec<u32> = (0..40).map(|_| r.below(f.mesh.vertices()) as u32).collect();
            let cs = keep.list(some.clone());
            assert!(vs(&f.points(p, &some)) == vs(rig_points(m, c, cp, cs).get()) && b3(f.there(p, some[0] as usize)) == b3(rig_there(m, c, cp, some[0] as usize).0), "{what}: points {i}");
            n += 5 + f.mesh.vertices();
        }
        // The skin and what is told of it.
        assert!(vs(&rig::smooth_normals(&f.mesh)) == vs(rig_smooth_normals(m, &cf.mesh).get()), "{what}: normals");
        for seen in [false, true] {
            let (mut a, mut k) = (f.mesh.clone(), super::mesh::c::mesh_copy(m, &cf.mesh));
            if seen { rig::seen(f, &mut a); rig_seen(m, c, &mut k, 8) } else { rig::close(f, &mut a, None); rig_close(m, c, &mut k, null()) }
            super::mesh::same(&format!("{what}: seen {seen}"), &a, &super::mesh::take(&k));
        }
        // Its feet and what of it rests.
        let feet = rig::motion::feet(f);
        assert_eq!(feet, motion_feet(m, c).get(), "{what}: feet");
        assert_eq!(b(rig::motion::scale_of(&g)), b(motion_scale(cg)));
        assert_eq!(b(rig::motion::size_of(f, &g)), b(motion_size(c, cg)));
        for foot in feet {
            for (high, many) in [(f32::MAX, 200), (0.012, 40)] {
                let (a, k) = (rig::motion::soles(f, foot, &g, high, many), motion_soles(m, c, foot, cg, high, many));
                assert!(a.iter().map(|(j, p)| (*j, b3(*p))).eq(k.get().iter().map(|o| (o.bone, b3(o.at)))), "{what}: soles of {foot}");
            }
            let (a, k) = (rig::motion::Skin::of(f, foot, &g, 150), motion_skin(m, c, foot, cg, 150));
            let p = keep.pose(&poses[1]);
            assert!(vs(&a.at(f, &poses[1])) == vs(motion_skin_at(m, &k, c, p).get()), "{what}: skin of {foot}");
            n += 3;
        }
        assert_eq!(rig::swing::added(f).iter().map(|x| *x as u8).collect::<Vec<_>>(), rig_added(m, c).get(), "{what}: added");
        let (a, k) = (rig::parts::of(f), rest_parts(m, c));
        assert_eq!(a.len(), k.n, "{what}: parts");
        for (a, k) in a.iter().zip(k.get()) {
            let own = |v: &[(V3, Hang)]| -> Vec<_> { v.iter().map(|(p, h)| (b3(*p), hang_bits(&hang(h)))).collect() };
            let its = |v: &List<SkinAt>| -> Vec<_> { v.get().iter().map(|s| (b3(s.at), hang_bits(&s.on))).collect() };
            assert_eq!((a.name.as_str(), a.kind as u32, a.bone, a.can, a.palm.map(b3)), (text(k.name).as_str(), k.kind, k.bone, k.can, k.has_palm.then(|| b3(k.palm))), "{what}: part");
            assert!(own(&a.all) == its(&k.all) && own(&a.skin) == its(&k.skin), "{what}: skin of part {}", a.name);
            for w in ["foot", "feet", "Foot_L", "foot_l", "foots", "knees", "shin", "shins", "calf", "shin_l", "calf_r", "Calf_L", "elbows", "forearm", "forearms", "lowerarm_l", "lowerarm", "hands", "hand", "seat", "seats", "head", "back", "", "l", "_l"] {
                let t = keep.text(w);
                assert_eq!(a.is(w), rest_is(k, t), "{what}: {} is {w}", a.name);
                n += 1;
            }
        }
        n += bends(what, f);
        // Pieces.
        let say = |a: &[relay_art::check::Finding]| -> Vec<_> { a.iter().map(|a| (a.check.to_string(), a.message.clone(), a.fix.clone(), a.of.clone())).collect() };
        let its = |k: &[RigFinding]| -> Vec<_> { k.iter().map(|k| (text(k.check), text(k.message), text(k.fix), k.of.get().iter().map(|t| text(*t)).collect::<Vec<_>>())).collect() };
        let rules = relay_art::check::Rules { budget: f.mesh.faces() / 2, ..relay_art::check::Rules::default() };
        let class = keep.text(&rules.name);
        let mut o = RigFinding { check: null(), error: false, message: null(), fix: null(), of: none() };
        let has = pieces_budget(m, c, class, rules.budget, &mut o);
        assert_eq!(say(rig::pieces::budget(f, &rules).as_slice()), if has { its(&[o]) } else { Vec::new() }, "{what}: budget");
        assert_eq!(say(&rig::pieces::floating(f)), its(pieces_floating(m, c, 8).get()), "{what}: floating");
        // Helpers.
        for (count, bend, fingers) in [(2, true, true), (1, false, false), (3, true, false)] {
            let mut a = f.clone();
            let (mut k, mut why) = (cf, null());
            let ok = rig_add_helpers(m, &mut k, Twist { count, bend, fingers }, 0.13, 8, &mut why);
            let e = rig::helpers::add(&mut a, &relay_art::recipe::TwistRecipe { count, bend, fingers, ..Default::default() }, 0.13);
            assert_eq!(e.is_ok(), ok, "{what}: {e:?}");
            if let Err(e) = e { assert_eq!(e, text(why)); continue }
            same_bones(what, &a, &k);
            assert!(a.skin.iter().map(|h| hang_bits(&hang(h))).eq(k.skin.get().iter().map(hang_bits)), "{what}: helped skin {:?}", a.skin.iter().zip(k.skin.get()).position(|(h, k)| hang_bits(&hang(h)) != hang_bits(k)));
            for (a, k) in a.clips.iter().zip(k.clips.get()) { same_clip(&format!("{what}: driven"), a, k) }
            n += a.skin.len();
            if few { break }
        }
        n += clips(what, f, &cf, r, few, &mut keep, m);
    }
    n
}
pub fn same_bones(what: &str, a: &Figure, k: &CFigure) {
    let own: Vec<_> = a.joints.iter().map(|j| (j.name.clone(), j.parent.unwrap_or(usize::MAX), bits(&trs(&j.rest)))).collect();
    let its: Vec<_> = k.joints.get().iter().map(|j| (text(j.name), j.parent, bits(&j.rest))).collect();
    for (a, k) in own.iter().zip(&its) { assert_eq!(a, k, "{what}: bones") }
    assert_eq!(own.len(), its.len(), "{what}: bones");
    let own = Keep::default().figure(&Figure { driven: a.driven.clone(), ..Figure::default() });
    assert_eq!(a.driven.len(), k.driven.n, "{what}: driven");
    let _ = own;
    let mut keep = Keep::default();
    let own = keep.figure(&Figure { driven: a.driven.clone(), ..Figure::default() });
    let all = |d: &CDriven| (d.joint, d.of, b3(d.line), d.how, b(d.share), b3(d.up));
    assert!(own.driven.get().iter().map(all).eq(k.driven.get().iter().map(all)), "{what}: driven");
}

pub unsafe fn names(s: &str, m: M, keep: &mut Keep) {
    let t = keep.text(s);
    assert_eq!(rig::moved::plain(s), text(moved_plain(m, t)), "the plain name of {s}");
    let k = rig_twin(m, t);
    assert_eq!(rig::check::twin(s), (!k.is_null()).then(|| text(k)), "the twin of {s}");
    assert_eq!(rig::check::is_left(s), rig_is_left(t), "whether {s} is left");
}

unsafe fn clips(what: &str, f: &Figure, cf: &CFigure, r: &mut Rng, few: bool, keep: &mut Keep, m: M) -> usize {
    let mut n = 0;
    for (a, k) in f.clips.iter().zip(cf.clips.get()).take(if few { 4 } else { 60 }) {
        if a.frames.is_empty() || a.frames[0].len() != f.joints.len() { continue }
        let what = format!("{what}, clip {}", a.name);
        for i in 0..a.frames.len() + 2 {
            use rig::roam::Borne;
            assert_eq!((a.is_tossed(i), a.leans(i), a.borne(i).map_or(0, |b| match b { Borne::Hands => 1, Borne::Water => 2, Borne::Air => 3, Borne::Belly => 4 })), (clip_tossed(k, i), clip_leans(k, i), clip_borne(k, i)), "{what} at {i}");
        }
        assert_eq!(a.round_again(), clip_round(k), "{what}: round");
        for _ in 0..12 {
            let (t, off) = (r.s() * a.length() * 1.3, if r.below(3) == 0 { 0. } else { r.s() * a.length() * 2.5 });
            let mut o = none();
            clip_at(m, k, t, &mut o);
            assert!(pose_bits(&a.at(t)) == c_bits(&o), "{what} at {t}");
            let ((p, at), mut o) = (a.near(t, off), none());
            let when = clip_near(m, k, t, off, &mut o);
            assert!(b(at) == b(when) && pose_bits(&p) == c_bits(&o), "{what} by {t} {off}: {at} {when}");
        }
        let mut o = *k;
        let (t, is) = (a.travelled(), clip_travelled(m, k, &mut o));
        assert_eq!(matches!(t, std::borrow::Cow::Owned(_)), is, "{what}: travelled");
        same_clip(&format!("{what} travelled"), &t, &o);
        assert_eq!(b(rig::motion::turned(a)), b(motion_turned(k)), "{what}: turned");
        let h = rig::roam::ground::Height::of(a.roam.under, &a.stage);
        let ask = LevelAsk { of: (&raw const h).cast(), flat };
        let level = if h.is_flat() { null() } else { &raw const ask };
        assert_eq!(b3(rig::motion::going(f, a)), b3(motion_going(m, cf, k, level).0), "{what}: going");
        for own in [false, true] {
            let mut way = [0.; 3];
            // Over what the scene holds it is looked at as it goes there.
            let k = motion_stands(m, cf, k, own, level, &mut way);
            same_stands(&format!("{what} own {own}"), &rig::motion::stands(f, a, own), &k, way);
        }
        n += 3 * a.frames.len() + 30;
        let _ = &keep;
    }
    n
}

/// Clips of one body on another.
pub fn moved(what: &str, from: &Figure, to: &Figure, map: &[(String, String)], most: usize) -> usize {
    let (mut keep, mut mem) = (Keep::default(), Mem::new());
    let (m, a, k) = (&mut *mem as M, keep.figure(from), keep.figure(to));
    let cmap: Vec<[Text; 2]> = map.iter().map(|(a, b)| [keep.text(a), keep.text(b)]).collect();
    let cmap = keep.list(cmap);
    let mut n = 0;
    unsafe {
        let pairs: Vec<usize> = rig::moved::matched(from, to, map).into_iter().map(|p| p.unwrap_or(usize::MAX)).collect();
        assert_eq!(pairs, moved_matched(m, &a, &k, cmap).get(), "{what}: pairs");
        assert_eq!(b(rig::moved::facing(from, to)), b(moved_facing(m, &a, &k)), "{what}: facing");
        let mut way = [0.; 2];
        let is = moved_ahead(m, &a, &mut way);
        assert_eq!(rig::moved::ahead(from).map(|v| v.map(b)), is.then(|| way.map(b)), "{what}: ahead");
        assert_eq!(rig::moved::swapped(from), moved_swapped(m, &a), "{what}: swapped");
        for (c, ck) in from.clips.iter().zip(a.clips.get()).filter(|(c, _)| c.frames.first().is_some_and(|p| p.len() == from.joints.len())).take(most) {
            let what = format!("{what}: {}", c.name);
            for fps in [30., 24.] {
                let (mut o, mut why) = (*ck, null());
                let ok = moved_onto(m, &a, ck, &k, fps, cmap, &mut o, &mut why);
                match rig::moved::onto(from, c, to, fps, map) { Ok(c) => { assert!(ok); same_clip(&what, &c, &o); n += c.frames.len() } Err(e) => { assert!(!ok); assert_eq!(e, text(why)) } }
            }
            let (r, o) = (rig::moved::footing(from, c, to, map), moved_footing(m, &a, ck, &k, cmap));
            assert!(r.iter().map(|(j, v)| (*j, vs(v))).eq(o.get().iter().map(|f| (f.foot, vs(f.to.get())))), "{what}: footing");
            let mut way = [0.; 3];
            let o = moved_standing(m, &a, ck, &k, 30., 41, cmap, &mut way);
            same_stands(&what, &rig::moved::standing(from, c, to, 30., 41, map), &o, way);
            n += 2;
        }
    }
    n
}

pub fn sums(r: &mut Rng) -> usize {
    use rig::math as q;
    let same = |what: &str, a: q::Q, k: CQuat| assert_eq!(a.map(b), k.0.map(b), "{what}");
    for i in 0..60_000 {
        let flat = |r: &mut Rng| -> V3 { let v = r.v(); match r.below(9) { 0 => [0.; 3], 1 => [v[0], 0., 0.], 2 => [0., 0., -v[2]], 3 => v.map(|x| x * 1e-7), 4 => v.map(|x| x * 1e6), _ => v } };
        let (u, mut v, w, t) = (flat(r), flat(r), flat(r), r.s() * 1.5);
        match i % 11 { 0 => v = u, 1 => v = u.map(|x| -x), 2 => v = [u[0] * 1.0001, u[1], u[2]], _ => {} }
        let (mut x, mut y) = (r.trs(), r.trs());
        if i % 7 == 0 { y.r = x.r } else if i % 7 == 1 { y.r = x.r.map(|x| -x) } else if i % 7 == 2 { x.s = [0., 1., -1.] } else if i % 7 == 3 { y.s = [r.s(), r.s(), 1e-10] }
        let (cx, cy, qa, qb) = (trs(&x), trs(&y), CQuat(x.r), CQuat(y.r));
        unsafe {
            same("axis", q::axis(u, t * 4.), quat_axis(V3f(u), t * 4.));
            same("between", q::between(u, v), quat_between(V3f(u), V3f(v)));
            same("slerp", q::slerp(x.r, y.r, t), quat_slerp(qa, qb, t));
            let d = [r.s() as f64 * 400., r.s() as f64 * 90., r.s() as f64 * 10.];
            same("euler", q::euler(d), quat_euler(D3(d)));
            assert_eq!(b(q::degrees(x.r)), b(quat_degrees(qa)));
            let (ua, ub) = (relay_mesh::math::unit(u), relay_mesh::math::unit(v));
            assert_eq!(b3(q::leant([ua, ub], w)), b3(quat_leant(V3f(ua), V3f(ub), V3f(w)).0));
            assert_eq!(bits(&trs(&x.from(&y))), bits(&trs_from(&cx, &cy)));
            assert_eq!(bits(&trs(&x.mix(&y, t))), bits(&trs_mix(&cx, &cy, t)));
            let (a, k) = (x.xf(), trs_xf(&cx));
            assert_eq!(dbits(&a.0), dbits(&k.0));
            let mut z: Xf = a; if i % 5 == 0 { for r in &mut z.0 { r[1] = -r[1] } }
            let k = CXf(z.0);
            assert_eq!(bits(&trs(&Trs::of(&z))), bits(&trs_of(&k)));
            assert_eq!(dbits(&q::invert(&z).0), dbits(&trs_invert(&k).0));
            let (t, from, to) = (r.s() as f64 * 170., [0., 20., 35., 50.][r.below(4)], [0., 10., 45., 55.][r.below(4)]);
            assert_eq!(super::mesh::d(rig::feet::shod(t, from, to)), super::mesh::d(rig_shod(t, from, to)));
        }
        let ws: Vec<(u16, f32)> = (0..r.below(20)).map(|_| (r.below(9) as u16, match r.below(12) { 0 => 0., 1 => -1., 2 => f32::NAN, 3 => f32::INFINITY, 4 | 5 => 0.25, 6 => 1e-39, _ => r.f() })).collect();
        let most = 1 + r.below(9);
        let mut k: Vec<Share> = ws.iter().map(|(bone, by)| Share { bone: *bone, by: *by }).collect();
        assert_eq!(hang_bits(&hang(&rig::hang_on(ws.clone(), most))), hang_bits(&unsafe { rig_hang_on(List { p: k.as_mut_ptr(), n: k.len(), cap: k.len() }, most) }), "{ws:?} {most}");
    }
    60_000 * 13
}

pub fn words(r: &mut Rng) -> usize {
    let (mut keep, mut mem) = (Keep::default(), Mem::new());
    let m = &mut *mem as M;
    let bits_of = ["Left", "Right", "left", "_l", "_r", ".L", "-R", "_L_", "_r_", "l", "Arm", "arm", "Fore", "Up", "Leg", "leg", "Hand", "hand", "Thumb", "index", "f_", "0", "1", "2", "03", "99999999999", "spine", "Spine", "chest", "upper", "Neck", "Hips", "mixamorig", ":", "|", "_", ".", " ", "DEF", "Bip01", "bip001", "toe", "Base", "foot", "ball", "é", "twist", "R", "Knee", "shin", "body", "low", "er", "Head", "wrist", "pinky", "4294967296", "4294967295"];
    unsafe {
        for _ in 0..60_000 { let s: String = (0..r.below(7)).map(|_| bits_of[r.below(bits_of.len())]).collect(); names(&s, m, &mut keep); }
        for s in ["0,0,.15", "1,2", "1,2,3,4", "", ",,", " 1 ,\t2, 3 ", "+1,-2e3,1e-3", "nan,inf,-Infinity", "1.,.5,5", ".,1,2", "1e,2,3", "1,2,", "0x1,2,3", "1_0,2,3", "1,2,3 4", "1e400,1e-400,00012", "InF,NaN,+nan", "--1,2,3"] {
            let (mut v, t) = ([0.; 3], keep.text(s));
            let ok = rig_upright(t, &mut v);
            assert_eq!(rig::upright(s).map(b3), ok.then(|| b3(v)), "{s}");
        }
        for s in ["", "a\"b\\", "tab\tnew\nline\r", "\u{1}x\u{7f}", "it's"] { let t = keep.text(s); assert_eq!(format!("{s:?}"), text(rig_quoted(m, t))) }
        for i in 0..5000 { let x = match i % 3 { 0 => (r.f() * 1e4).round() / 10., 1 => r.s() * 100., _ => (r.next() as f32).round() }; assert_eq!(format!("{x}"), text(rig_num(m, x))) }
        let ask = NearAsk { of: (&raw mut keep).cast(), near: Some(near) };
        for i in 0..1500 {
            let kind = ["biped", "human", "giant", "quadruped", "bipde", "gaint", "\"x\"", ""][i % 8];
            let mut v = || 0.5 + r.f() as f64;
            let a = rig::skeleton::Build { height: v() * 2., legs: v(), arms: v(), width: v(), head: v(), neck: v(), length: v(), fingers: i % 3 > 0, tail: (i % 5) as u32 };
            let k = Build { height: a.height, legs: a.legs, arms: a.arms, width: a.width, head: a.head, neck: a.neck, length: a.length, fingers: a.fingers, tail: a.tail };
            let (mut o, mut why, t) = (none(), null(), CString::new(kind).unwrap());
            assert_eq!(rig::skeleton::tall(kind), skel_tall(t.as_ptr()));
            let ok = skel_template(m, t.as_ptr(), &k, ask, &mut o, &mut why);
            let mut bones = match rig::skeleton::template(kind, &a) { Ok(b) => { assert!(ok); b } Err(e) => { assert!(!ok); assert_eq!(e, text(why)); continue } };
            let its: Vec<_> = o.get().iter().map(|b| (text(b.name), (!b.on.is_null()).then(|| text(b.on)), b3(b.at))).collect();
            assert_eq!(bones.iter().map(|b| (b.0.clone(), b.1.clone(), b3(b.2))).collect::<Vec<_>>(), its, "{kind}");
            // Spoilt a little: a name twice, one that is not there.
            if i % 6 == 4 { let j = r.below(bones.len()); bones[j].0 = bones[0].0.clone() } else if i % 6 == 5 { let j = r.below(bones.len()); bones[j].1 = Some("spine_5".into()) }
            let c: Vec<SkelBone> = bones.iter().map(|b| SkelBone { name: keep.text(&b.0), on: b.1.as_ref().map_or(null(), |s| keep.text(s)), at: b.2 }).collect();
            let c = keep.list(c);
            let mut o = none();
            let ok = skel_hang(m, c, ask, &mut o, &mut why);
            match rig::skeleton::hang(&bones) {
                Ok(j) => { assert!(ok); let k = CFigure { joints: o, ..Keep::default().figure(&Figure::default()) }; same_bones(kind, &Figure { joints: j, ..Figure::default() }, &k) }
                Err(e) => { assert!(!ok); assert_eq!(e, text(why)) }
            }
        }
    }
    70_000
}
/// The best of a few runs of each, in milliseconds: the Rust's and the C's.
pub fn times(f: &Figure, threads: u32) {
    let (mut keep, mut mem) = (Keep::default(), Mem::new());
    let (m, k) = (&mut *mem as M, keep.figure(f));
    let best = |go: &mut dyn FnMut()| (0..5).map(|_| { let t = std::time::Instant::now(); go(); t.elapsed().as_secs_f64() * 1e3 }).fold(f64::MAX, f64::min);
    let say = |what: &str, a: f64, c: f64| println!("{what}, {threads} threads: Rust {a:.2} ms, C {c:.2} ms, {:.0} %", c / a * 100.);
    let clip = f.clips.iter().zip(k.clips.get()).max_by_key(|c| c.0.frames.len()).expect("a clip");
    let poses: Vec<_> = clip.0.frames.iter().take(60).map(|p| keep.pose(p)).collect();
    let amounts = vec![0.3; f.morphs.len()];
    let ca = keep.list(amounts.clone());
    let a = best(&mut || for p in clip.0.frames.iter().take(60) { std::hint::black_box(f.posed(p, &amounts)); });
    let c = best(&mut || for p in &poses { let mut own = Mem::new(); std::hint::black_box(unsafe { rig_posed(&mut *own, &k, *p, ca, threads) }); });
    say(&format!("the skin in {} poses", poses.len()), a, c);
    let a = best(&mut || for p in clip.0.frames.iter().take(60) { std::hint::black_box(f.posed_mesh(p, &amounts)); });
    let c = best(&mut || for p in &poses { let mut own = Mem::new(); std::hint::black_box(unsafe { rig_posed_mesh(&mut *own, &k, *p, ca, threads) }); });
    say("and with its normals", a, c);
    let a = best(&mut || { std::hint::black_box(rig::moved::onto(f, clip.0, f, 30., &[]).is_ok()); });
    let c = best(&mut || unsafe { let mut own = Mem::new(); let (mut o, mut why): (CClip, Text) = (std::mem::zeroed(), null()); std::hint::black_box(moved_onto(&mut *own, &k, clip.1, &k, 30., none(), &mut o, &mut why)); });
    say(&format!("a clip of {} frames onto a body", clip.0.frames.len()), a, c);
    let a = best(&mut || { std::hint::black_box(rig::parts::of(f)); });
    let c = best(&mut || { let mut own = Mem::new(); std::hint::black_box(unsafe { rest_parts(&mut *own, &k) }); });
    say("its parts", a, c);
    let a = best(&mut || { let mut x = f.mesh.clone(); rig::seen(f, &mut x); std::hint::black_box(x); });
    let c = best(&mut || unsafe { let mut own = Mem::new(); let mut x = super::mesh::c::mesh_copy(&mut *own, &k.mesh); rig_seen(&mut *own, &k, &mut x, threads); std::hint::black_box(&x); });
    say("what is seen of it", a, c);
    let _ = m;
}
#[repr(C)] #[derive(Clone, Copy)] struct CLean { was: V3f, now: V3f }
extern "C" { fn rig_leans(m: M, f: F, moved: List<V3f>, is: List<bool>, leant: *mut List<bool>) -> List<CLean>; }
/// Skins whose points are moved so little that some faces look another way by just less than what counts (a cosine of 0.99999), others by
/// just more: which corners lean, and how. Says how many did and how many did not.
pub fn hardly_leaning(r: &mut Rng, times: usize) -> (usize, usize) {
    let (mut yes, mut no) = (0, 0);
    for i in 0..times {
        // A sheet of squares, of which every third point goes up by what turns its faces by 0.001 to 0.05.
        let n = 6;
        let at: Vec<V3> = (0..n * n).map(|k| [(k % n) as f32, (k / n) as f32, 0.1 * r.f()]).collect();
        let tris: Vec<[u32; 3]> = (0..(n - 1) * (n - 1)).flat_map(|k| { let a = (k / (n - 1) * n + k % (n - 1)) as u32; [[a, a + 1, a + n as u32], [a + 1, a + n as u32 + 1, a + n as u32]] }).collect();
        let up = 0.001 * 50f32.powf(i as f32 / times as f32);
        let mut f = Figure::default();
        f.mesh = relay_mesh::Mesh::from_triangles(at.clone(), &tris);
        let moved: std::collections::HashMap<u32, V3> = (0..at.len() as u32).filter(|v| v % 3 == 0).map(|v| (v, [0., 0., up * (0.5 + r.f())])).collect();
        let (mut keep, mut mem, mut leant) = (Keep::default(), Mem::new(), none());
        let c = keep.figure(&f);
        let by = keep.list((0..at.len() as u32).map(|v| V3f(moved.get(&v).copied().unwrap_or_default())).collect());
        let is = keep.list((0..at.len() as u32).map(|v| moved.contains_key(&v)).collect());
        let (a, k) = (f.leans(&moved), unsafe { rig_leans(&mut *mem, &c, by, is, &mut leant) });
        for v in 0..at.len() {
            assert_eq!(a.contains_key(&(v as u32)), leant.get()[v], "{i}: point {v}, moved by {up}");
            match a.get(&(v as u32)) { Some([was, now]) => { yes += 1; assert_eq!((b3(*was), b3(*now)), (b3(k.get()[v].was.0), b3(k.get()[v].now.0)), "{i}: point {v}") } None => no += 1 }
        }
    }
    (yes, no)
}
