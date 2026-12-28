//! `c/physics` beside `src/physics`: the same world to both, and each bit of what every step leaves: bodies, touches, joints, blows.

use super::mesh::c::{CMesh, List, Mem};
use super::rig::{text, Keep, Text};
use relay_art::physics::contact::{Hint, Meeting};
use relay_art::physics::m::*;
use relay_art::physics::shape::*;
use relay_art::physics::stuff::Stuff;
use relay_art::physics::thing::{Made, Thing};
use relay_art::physics::world::*;
use std::ptr::{null, null_mut};
use std::sync::Arc;

pub type Mp = *mut Mem;
#[repr(C)] #[derive(Clone, Copy, Debug, Default)] pub struct D3(pub V);
#[repr(C)] #[derive(Clone, Copy, Debug)] pub struct Dq(pub Q);
#[repr(C)] #[derive(Clone, Copy, Debug, Default)] pub struct D33(pub M);
#[repr(C)] #[derive(Clone, Copy, Debug)] pub struct CPose { pub x: V, pub q: Q }
#[repr(C)] #[derive(Clone, Copy)] pub struct CXf(pub [[f64; 4]; 3]);
#[repr(C)] #[derive(Clone, Copy)] pub struct CSide { pub n: V, pub d: f64, pub from: u32, pub many: u32 }
#[repr(C)] #[derive(Clone, Copy)] pub struct CConvex {
    pub p: List<V>, pub sides: List<CSide>, pub ring: List<u16>, pub r: f64, pub middle: V, pub reach: f64,
    pub near_from: List<u32>, pub near: List<u16>, pub meets_from: List<u32>, pub meets: List<u16>, pub lo: V, pub hi: V,
}
#[repr(C)] #[derive(Clone, Copy)] pub struct Lumps { pub from: List<u32>, pub tri: List<u32> }
#[repr(C)] #[derive(Clone, Copy)] pub struct CNode { pub lo: V, pub hi: V, pub from: u32, pub count: u32 }
#[repr(C)] #[derive(Clone, Copy)] pub struct Over { pub is: [bool; 3], pub way: [V; 3] }
#[repr(C)] #[derive(Clone, Copy)] pub struct CGround { pub tris: List<CConvex>, pub over: List<Over>, pub nodes: List<CNode>, pub order: List<u32>, pub lo: V, pub hi: V }
#[repr(C)] #[derive(Clone, Copy, Default, Debug)] pub struct CGap { pub d: f64, pub n: V, pub a: V, pub b: V }      // c: PhGap
#[repr(C)] #[derive(Clone, Copy, Default, Debug)] pub struct CHint { pub n: V, pub a: u16, pub b: u16 }
#[repr(C)] #[derive(Clone, Copy, Default, Debug)] pub struct CPoint { pub at: V, pub d: f64 }
#[repr(C)] #[derive(Clone, Copy, Default, Debug)] pub struct CMeeting { pub n: V, pub p: [CPoint; 4], pub count: usize }
#[repr(C)] pub struct MeetRoom(pub [List<u8>; 4]);
#[repr(C)] #[derive(Clone, Copy)] pub struct CStuff { pub name: Text, pub x: [f64; 5] }
#[repr(C)] #[derive(Clone, Copy, Debug)] pub struct CHeft { pub mass: f64, pub at: V, pub inertia: M }
#[repr(C)] #[derive(Clone, Copy)] pub struct CBond { pub a: u32, pub b: u32, pub area: f64, pub at: V }
#[repr(C)] #[derive(Clone, Copy)] pub struct CBonds { pub piece: List<u32>, pub own: List<CHeft>, pub held: List<CBond>, pub breaks: f64 }
#[repr(C)] #[derive(Clone, Copy)] pub struct CBody {
    pub name: Text, pub shapes: *const List<CConvex>, pub at: CPose, pub v: V, pub w: V, pub mass: f64, pub inertia: M, pub friction: f64, pub bounce: f64, pub roll: f64, pub wide: f64, pub damp: f64,
    pub group: u32, pub bonds: *const CBonds, pub asleep: bool, pub gone: bool, pub still: f64, pub tag: u32, pub lo: V, pub hi: V,
}
#[repr(C)] #[derive(Clone, Copy)] pub struct CDrive { pub is: bool, pub to: Q, pub x: [f64; 3] }
#[repr(C)] #[derive(Clone, Copy)] pub struct CMotor { pub is: bool, pub axis: usize, pub speed: f64, pub most: f64 }
#[repr(C)] #[derive(Clone, Copy)] pub struct CJoint {
    pub name: Text, pub a: usize, pub b: usize, pub fa: CPose, pub fb: CPose, pub lin: [[f64; 2]; 3], pub ang: [[f64; 2]; 3], pub is_rope: bool, pub rope: [f64; 2], pub drive: CDrive, pub motor: CMotor,
    pub snaps: f64, pub on: bool, pub pull: f64, pub jl: V, pub ja: V, pub ways: M, pub jd: V, pub jm: f64, pub between: V,
}
#[repr(C)] #[derive(Clone, Copy)] pub struct CHit { pub t: f64, pub at: V, pub speed: f64, pub push: f64, pub who: [usize; 4] }
#[repr(C)] #[derive(Clone, Copy)] pub struct CHeld { pub ra: V, pub rb: V, pub lb: V, pub s0: f64, pub jn: f64, pub jt: [f64; 2], pub mn: f64, pub mt: [f64; 2], pub v0: f64, pub top: f64, pub sum: f64 }
#[repr(C)] #[derive(Clone, Copy)] pub struct CTouch { pub key: [u32; 4], pub n: V, pub t: [V; 2], pub p: [CHeld; 4], pub count: usize, pub friction: f64, pub bounce: f64, pub roll: f64, pub jr: V, pub mr: f64, pub hint: CHint, pub old: f64 }
#[repr(C)] #[derive(Clone, Copy)] pub struct Land { pub g: *const CGround, pub friction: f64, pub bounce: f64 }
#[repr(C)] #[derive(Clone, Copy)] pub struct Broke { pub body: usize, pub t: f64, pub made: List<u32> }
#[repr(C)] #[derive(Clone, Copy)] pub struct Snapped { pub joint: usize, pub t: f64 }
#[repr(C)] #[derive(Clone, Copy)] pub struct CForce { pub body: usize, pub pull: V, pub turn: V }
#[repr(C)] #[derive(Clone, Copy)] pub struct Heard { pub pair: u64, pub t: f64 }
#[repr(C)] pub struct CWorld {
    pub mem: Mp, pub threads: u32, pub bodies: List<CBody>, pub joints: List<CJoint>, pub gravity: V, pub wind: V, pub has_floor: bool, pub has_water: bool, pub floor: f64, pub water: f64,
    pub floor_is: [f64; 2], pub ground: List<Land>, pub time: f64, pub dt: f64, pub steps: usize, pub hits: List<CHit>, pub broke: List<Broke>, pub snapped: List<Snapped>, pub apart: List<u64>,
    pub force: List<CForce>, pub sleeps: bool, pub loud: f64, pub touches: List<CTouch>, pub heard: List<Heard>, pub room: *mut u8,
}
#[repr(C)] #[derive(Clone, Copy)] pub struct Lean { pub a: usize, pub b: usize, pub at: V }
#[repr(C)] #[derive(Clone, Copy)] pub struct CPiece { pub mesh: *const CMesh, pub mats: List<Text>, pub at: [f32; 3] }
#[repr(C)] #[derive(Clone, Copy)] pub struct CAsset { pub name: Text, pub mesh: *const CMesh, pub mats: List<Text>, pub pieces: List<CPiece>, pub lo: [f32; 3], pub hi: [f32; 3], pub level: bool, pub of: *const relay_art::engine::Built }
#[repr(C)] #[derive(Clone, Copy)] pub struct CMade { pub has_mass: bool, pub mass: f64, pub of: Text }
#[repr(C)] #[derive(Clone, Copy)] pub struct CLook { pub mesh: CMesh, pub mats: List<Text>, pub at: V }
#[repr(C)] #[derive(Clone, Copy)] pub struct CThing {
    pub name: Text, pub shapes: List<CConvex>, pub piece: List<u32>, pub own: List<CHeft>, pub looks: List<CLook>, pub heft: CHeft, pub volume: f64, pub stuff: CStuff, pub unknown: List<Text>, pub lo: V, pub hi: V,
}
extern "C" {
    fn mem_grow(m: Mp, old: *mut u8, cap: *mut usize, want: usize, size: usize) -> *mut u8;
    pub fn d33_inverse(m: *const D33) -> D33;
    pub fn dq_exp(v: D3) -> Dq;
    pub fn dq_log(q: Dq) -> D3;
    pub fn dq_slerp(a: Dq, b: Dq, t: f64) -> Dq;
    pub fn dq_of(r: *const D33) -> Dq;
    pub fn dq_between(a: D3, b: D3) -> Dq;
    pub fn dq_euler(r: D3) -> Dq;
    pub fn dq_degrees(q: Dq) -> D3;
    pub fn dpose_xf(a: *const CPose) -> CXf;
    pub fn phdice_turn(d: *mut u64) -> Dq;
    pub fn phys_stuff_named(name: Text) -> *const CStuff;
    pub fn phys_stuff_of(m: Mp, name: Text) -> *const CStuff;
    pub fn convex_ball(m: Mp, at: D3, r: f64) -> CConvex;
    pub fn convex_capsule(m: Mp, a: D3, b: D3, r: f64) -> CConvex;
    pub fn convex_block(m: Mp, lo: D3, hi: D3) -> CConvex;
    pub fn convex_hull(m: Mp, p: List<V>, out: *mut CConvex) -> bool;
    pub fn convex_triangle(m: Mp, t: *const [V; 3]) -> CConvex;
    pub fn convex_moved(m: Mp, c: *const CConvex, by: *const CPose) -> CConvex;
    pub fn convex_far(c: *const CConvex, d: D3, from: usize) -> usize;
    pub fn convex_side(c: *const CConvex, d: D3) -> *const CSide;
    pub fn convex_volume(c: *const CConvex) -> f64;
    pub fn convex_fans(m: Mp, c: *const CConvex, out: *mut List<[V; 3]>);
    pub fn convex_holds(c: *const CConvex, p: D3, by: f64) -> bool;
    pub fn convex_under(c: *const CConvex, m: *const D33, x: D3, z: f64, at: *mut D3) -> f64;
    pub fn convex_lumps(m: Mp, t: List<[u32; 3]>, part: *const List<u32>, p: List<[f32; 3]>) -> Lumps;
    pub fn convex_pieces(m: Mp, of: List<[V; 3]>, from: List<u32>, most: usize, threads: u32) -> List<CConvex>;
    pub fn terrain_new(m: Mp, t: List<[V; 3]>) -> CGround;
    pub fn terrain_near(m: Mp, g: *const CGround, lo: D3, hi: D3, out: *mut List<u64>);
    pub fn terrain_meets(g: *const CGround, t: usize, at: D3, n: D3) -> bool;
    pub fn phmeet_pieces(m: Mp, room: *mut MeetRoom, a: *const CConvex, b: *const CConvex, turned: *const D33, x: D3, hint: *mut CHint, most: f64, out: *mut CMeeting) -> bool;
    pub fn phmeet_side(m: Mp, room: *mut MeetRoom, a: *const CConvex, b: *const CConvex, turned: *const D33, x: D3, most: f64, out: *mut CMeeting) -> bool;
    pub fn phworld_new(m: Mp, threads: u32) -> CWorld;
    pub fn phworld_copy(m: Mp, w: *const CWorld) -> CWorld;
    pub fn phworld_pass(w: *mut CWorld, a: usize, b: usize);
    pub fn phworld_wake(w: *mut CWorld, i: usize);
    pub fn phworld_rests(w: *const CWorld) -> bool;
    pub fn phworld_kick(w: *mut CWorld, i: usize, push: D3, at: D3);
    pub fn phworld_blast(w: *mut CWorld, at: D3, speed: f64, reach: f64);
    pub fn phworld_step(w: *mut CWorld);
    pub fn phworld_settle(w: *mut CWorld, most: f64) -> bool;
    pub fn phworld_deepest(w: *const CWorld) -> f64;
    pub fn phworld_leaning(m: Mp, w: *const CWorld) -> List<Lean>;
    pub fn phworld_joint(w: *const CWorld, a: usize, b: usize, frame: CPose) -> CJoint;
    pub fn phbody_far(b: *const CBody) -> f64;
    pub fn phbody_high(b: *const CBody) -> f64;
    pub fn phbody_low(b: *const CBody) -> f64;
    pub fn thing_of(m: Mp, a: *const CAsset, made: *const CMade, threads: u32) -> *const CThing;
    pub fn thing_broken(m: Mp, a: *const CAsset, made: *const CMade, threads: u32) -> *const CThing;
    pub fn thing_body(m: Mp, t: *const CThing, name: Text, at: CPose) -> CBody;
    pub fn thing_breakable(m: Mp, t: *const CThing, name: Text, at: CPose, breaks: f64) -> CBody;
}
pub fn pose(p: &Pose) -> CPose { CPose { x: p.x, q: p.q } }

// ---- each thing as its bits, the same way from both
/// Words with a name each, so that what is first another is known by it.
#[derive(Default, PartialEq, Clone)]
pub struct Bits(pub Vec<u64>);
impl Bits {
    pub fn f(&mut self, x: f64) { self.0.push(super::mesh::d(x)) }
    pub fn fs(&mut self, x: &[f64]) { for x in x { self.f(*x) } }
    pub fn n(&mut self, x: usize) { self.0.push(x as u64) }
    pub fn t(&mut self, s: &str) { self.n(s.len()); self.0.extend(s.bytes().map(u64::from)) }
    fn m(&mut self, m: &M) { for r in m { self.fs(r) } }
    fn pose(&mut self, x: &V, q: &Q) { self.fs(x); self.fs(q) }
}
pub fn same(what: &str, a: &Bits, b: &Bits) {
    if a == b { return }
    let i = a.0.iter().zip(&b.0).position(|(a, b)| a != b).unwrap_or(a.0.len().min(b.0.len()));
    let s = |v: &Bits| { let from = i.saturating_sub(3); v.0[from.min(v.0.len())..(i + 6).min(v.0.len())].iter().map(|x| format!("{:?}/{x:x}", f64::from_bits(*x))).collect::<Vec<_>>() };
    panic!("{what}: word {i} of {} and {}\nrust {:?}\nc    {:?}", a.0.len(), b.0.len(), s(a), s(b));
}
pub fn convex(o: &mut Bits, c: &Convex) {
    o.n(c.p.len()); c.p.iter().for_each(|p| o.fs(p));
    o.n(c.sides.len());
    for s in &c.sides { o.fs(&s.n); o.f(s.d); o.n(s.ring.len()); s.ring.iter().for_each(|r| o.n(*r as usize)) }
    o.f(c.r); o.fs(&c.middle); o.f(c.reach); o.fs(&c.lo); o.fs(&c.hi);
    for l in [&c.near, &c.meets] { o.n(l.len()); for l in l { o.n(l.len()); l.iter().for_each(|r| o.n(*r as usize)) } }
}
pub fn cconvex(o: &mut Bits, c: &CConvex) {
    o.n(c.p.n); c.p.get().iter().for_each(|p| o.fs(p));
    o.n(c.sides.n);
    for s in c.sides.get() { o.fs(&s.n); o.f(s.d); o.n(s.many as usize); c.ring.get()[s.from as usize..][..s.many as usize].iter().for_each(|r| o.n(*r as usize)) }
    o.f(c.r); o.fs(&c.middle); o.f(c.reach); o.fs(&c.lo); o.fs(&c.hi);
    for (from, l) in [(&c.near_from, &c.near), (&c.meets_from, &c.meets)] { let f = from.get(); o.n(f.len().saturating_sub(1)); for w in f.windows(2) { o.n((w[1] - w[0]) as usize); l.get()[w[0] as usize..w[1] as usize].iter().for_each(|r| o.n(*r as usize)) } }
}
pub fn heft(o: &mut Bits, h: &Heft) { o.f(h.mass); o.fs(&h.at); o.m(&h.inertia) }
pub fn cheft(o: &mut Bits, h: &CHeft) { o.f(h.mass); o.fs(&h.at); o.m(&h.inertia) }
/// All of a body but its shapes and bonds, which are looked at when they are made and when it breaks.
pub fn body(o: &mut Bits, b: &Body, all: bool) {
    o.pose(&b.at.x, &b.at.q); o.fs(&b.v); o.fs(&b.w); o.f(b.mass); o.m(&b.inertia); o.fs(&[b.friction, b.bounce, b.roll, b.wide, b.damp, b.still]); o.fs(&b.lo); o.fs(&b.hi);
    o.n(b.group as usize); o.n(b.tag as usize); o.n(b.asleep as usize + 2 * b.gone as usize); o.n(b.shapes.len());
    if !all { return }
    o.t(&b.name); b.shapes.iter().for_each(|s| convex(o, s)); o.fs(&[b.far(), b.high(), b.low()]);
    let Some(k) = &b.bonds else { return };
    o.n(k.piece.len()); k.piece.iter().for_each(|p| o.n(*p as usize)); o.n(k.own.len()); k.own.iter().for_each(|h| heft(o, h)); o.f(k.breaks); o.n(k.held.len());
    for h in &k.held { o.n(h.0 as usize); o.n(h.1 as usize); o.f(h.2); o.fs(&h.3) }
}
pub fn cbody(o: &mut Bits, b: &CBody, all: bool) {
    let shapes = unsafe { &*b.shapes };
    o.pose(&b.at.x, &b.at.q); o.fs(&b.v); o.fs(&b.w); o.f(b.mass); o.m(&b.inertia); o.fs(&[b.friction, b.bounce, b.roll, b.wide, b.damp, b.still]); o.fs(&b.lo); o.fs(&b.hi);
    o.n(b.group as usize); o.n(b.tag as usize); o.n(b.asleep as usize + 2 * b.gone as usize); o.n(shapes.n);
    if !all { return }
    o.t(&text(b.name)); shapes.get().iter().for_each(|s| cconvex(o, s)); o.fs(&unsafe { [phbody_far(b), phbody_high(b), phbody_low(b)] });
    let Some(k) = (unsafe { b.bonds.as_ref() }) else { return };
    o.n(k.piece.n); k.piece.get().iter().for_each(|p| o.n(*p as usize)); o.n(k.own.n); k.own.get().iter().for_each(|h| cheft(o, h)); o.f(k.breaks); o.n(k.held.n);
    for h in k.held.get() { o.n(h.a as usize); o.n(h.b as usize); o.f(h.area); o.fs(&h.at) }
}
pub fn joint(o: &mut Bits, j: &Joint) {
    o.n(j.a); o.n(j.b); o.pose(&j.fa.x, &j.fa.q); o.pose(&j.fb.x, &j.fb.q);
    for r in j.lin.iter().chain(&j.ang) { o.fs(r) }
    o.fs(&j.rope.unwrap_or([-7., -7.]));
    if let Some(d) = j.drive { o.fs(&d.to); o.fs(&[d.hertz, d.damp, d.most]) }
    if let Some(d) = j.motor { o.n(d.axis); o.fs(&[d.speed, d.most]) }
    o.f(j.snaps); o.n(j.on as usize); o.f(j.pull); o.fs(&j.jl); o.fs(&j.ja); o.m(&j.ways); o.fs(&j.jd); o.f(j.jm); o.fs(&j.between);
}
pub fn cjoint(o: &mut Bits, j: &CJoint) {
    o.n(j.a); o.n(j.b); o.pose(&j.fa.x, &j.fa.q); o.pose(&j.fb.x, &j.fb.q);
    for r in j.lin.iter().chain(&j.ang) { o.fs(r) }
    o.fs(&if j.is_rope { j.rope } else { [-7., -7.] });
    if j.drive.is { o.fs(&j.drive.to); o.fs(&j.drive.x) }
    if j.motor.is { o.n(j.motor.axis); o.fs(&[j.motor.speed, j.motor.most]) }
    o.f(j.snaps); o.n(j.on as usize); o.f(j.pull); o.fs(&j.jl); o.fs(&j.ja); o.m(&j.ways); o.fs(&j.jd); o.f(j.jm); o.fs(&j.between);
}
/// All of a world: `whole` with the shapes of its bodies.
pub fn world(w: &World, whole: bool) -> Bits {
    let mut o = Bits::default();
    o.fs(&[w.time]); o.n(w.bodies.len()); w.bodies.iter().for_each(|b| body(&mut o, b, whole));
    o.n(w.touches.len());
    for t in &w.touches {
        for k in [t.key.0, t.key.1, t.key.2, t.key.3] { o.n(k as usize) }
        o.fs(&t.n); o.fs(&t.t[0]); o.fs(&t.t[1]); o.n(t.count);
        for p in &t.p[..t.count] { o.fs(&p.ra); o.fs(&p.rb); o.fs(&p.lb); o.fs(&[p.s0, p.jn, p.jt[0], p.jt[1], p.mn, p.mt[0], p.mt[1], p.v0, p.top, p.sum]) }
        o.fs(&[t.friction, t.bounce, t.roll]); o.fs(&t.jr); o.f(t.mr); o.fs(&t.hint.n); o.n(t.hint.ia as usize); o.n(t.hint.ib as usize); o.f(t.old);
    }
    o.n(w.joints.len()); w.joints.iter().for_each(|j| joint(&mut o, j));
    o.n(w.hits.len()); for h in &w.hits { o.f(h.t); o.fs(&h.at); o.fs(&[h.speed, h.push]); for k in [h.a, h.b, h.sa, h.sb] { o.n(k) } }
    o.n(w.broke.len()); for b in &w.broke { o.n(b.0); o.f(b.1); o.n(b.2.len()); b.2.iter().for_each(|b| o.n(*b)) }
    o.n(w.snapped.len()); for s in &w.snapped { o.n(s.0); o.f(s.1) }
    o
}
pub fn cworld(w: &CWorld, whole: bool) -> Bits {
    let mut o = Bits::default();
    o.fs(&[w.time]); o.n(w.bodies.n); w.bodies.get().iter().for_each(|b| cbody(&mut o, b, whole));
    o.n(w.touches.n);
    for t in w.touches.get() {
        for k in t.key { o.n(k as usize) }
        o.fs(&t.n); o.fs(&t.t[0]); o.fs(&t.t[1]); o.n(t.count);
        for p in &t.p[..t.count] { o.fs(&p.ra); o.fs(&p.rb); o.fs(&p.lb); o.fs(&[p.s0, p.jn, p.jt[0], p.jt[1], p.mn, p.mt[0], p.mt[1], p.v0, p.top, p.sum]) }
        o.fs(&[t.friction, t.bounce, t.roll]); o.fs(&t.jr); o.f(t.mr); o.fs(&t.hint.n); o.n(t.hint.a as usize); o.n(t.hint.b as usize); o.f(t.old);
    }
    o.n(w.joints.n); w.joints.get().iter().for_each(|j| cjoint(&mut o, j));
    o.n(w.hits.n); for h in w.hits.get() { o.f(h.t); o.fs(&h.at); o.fs(&[h.speed, h.push]); for k in h.who { o.n(k) } }
    o.n(w.broke.n); for b in w.broke.get() { o.n(b.body); o.f(b.t); o.n(b.made.n); b.made.get().iter().for_each(|b| o.n(*b as usize)) }
    o.n(w.snapped.n); for s in w.snapped.get() { o.n(s.joint); o.f(s.t) }
    o
}

// ---- the Rust's own handed to C
pub fn give(k: &mut Keep, c: &Convex) -> CConvex {
    let mut ring = Vec::new();
    let sides = c.sides.iter().map(|s| { let from = ring.len() as u32; ring.extend(&s.ring); CSide { n: s.n, d: s.d, from, many: s.ring.len() as u32 } }).collect();
    let mut rows = |l: &Vec<Vec<u16>>| { let mut from = vec![0u32; (!l.is_empty()) as usize]; let mut all = Vec::new(); for l in l { all.extend(l); from.push(all.len() as u32) } (k.list(from), k.list(all)) };
    let ((near_from, near), (meets_from, meets)) = (rows(&c.near), rows(&c.meets));
    CConvex { p: k.list(c.p.clone()), sides: k.list(sides), ring: k.list(ring), r: c.r, middle: c.middle, reach: c.reach, near_from, near, meets_from, meets, lo: c.lo, hi: c.hi }
}
fn cheft_of(h: &Heft) -> CHeft { CHeft { mass: h.mass, at: h.at, inertia: h.inertia } }
pub fn give_body(k: &mut Keep, b: &Body) -> CBody {
    let shapes: Vec<CConvex> = b.shapes.iter().map(|s| give(k, s)).collect();
    let shapes = k.list(shapes);
    let bonds = b.bonds.as_ref().map_or(null(), |o| {
        let c = CBonds { piece: k.list(o.piece.clone()), own: k.list(o.own.iter().map(cheft_of).collect()), held: k.list(o.held.iter().map(|h| CBond { a: h.0, b: h.1, area: h.2, at: h.3 }).collect()), breaks: o.breaks };
        k.one(c)
    });
    CBody { name: k.text(&b.name), shapes: k.one(shapes), at: pose(&b.at), v: b.v, w: b.w, mass: b.mass, inertia: b.inertia, friction: b.friction, bounce: b.bounce, roll: b.roll, wide: b.wide, damp: b.damp,
        group: b.group, bonds, asleep: b.asleep, gone: b.gone, still: b.still, tag: b.tag, lo: b.lo, hi: b.hi }
}
pub fn give_joint(k: &mut Keep, j: &Joint) -> CJoint {
    let d = j.drive;
    CJoint { name: k.text(&j.name), a: j.a, b: j.b, fa: pose(&j.fa), fb: pose(&j.fb), lin: j.lin, ang: j.ang, is_rope: j.rope.is_some(), rope: j.rope.unwrap_or([0.; 2]),
        drive: CDrive { is: d.is_some(), to: d.map_or(STILL, |d| d.to), x: d.map_or([0.; 3], |d| [d.hertz, d.damp, d.most]) }, motor: CMotor { is: j.motor.is_some(), axis: j.motor.map_or(0, |m| m.axis), speed: j.motor.map_or(0., |m| m.speed), most: j.motor.map_or(0., |m| m.most) },
        snaps: j.snaps, on: j.on, pull: j.pull, jl: j.jl, ja: j.ja, ways: j.ways, jd: j.jd, jm: j.jm, between: j.between }
}
/// A list the C may let grow: in memory of its own.
fn own<T: Copy>(m: Mp, v: Vec<T>) -> List<T> {
    let mut cap = 0;
    let p: *mut T = unsafe { mem_grow(m, null_mut(), &mut cap, v.len() + 1, size_of::<T>()) }.cast();
    unsafe { std::ptr::copy_nonoverlapping(v.as_ptr(), p, v.len()) };
    List { p, n: v.len(), cap }
}
/// A world as it stands before its first step.
pub fn give_world(m: Mp, k: &mut Keep, w: &World, threads: u32) -> CWorld {
    let mut c = unsafe { phworld_new(m, threads) };
    let bodies = w.bodies.iter().map(|b| give_body(k, b)).collect(); let joints = w.joints.iter().map(|j| give_joint(k, j)).collect();
    (c.bodies, c.joints) = (own(m, bodies), own(m, joints));
    (c.gravity, c.wind, c.has_floor, c.has_water, c.floor, c.water) = (w.gravity, w.wind, w.floor.is_some(), w.water.is_some(), w.floor.unwrap_or(0.), w.water.unwrap_or(0.));
    (c.floor_is, c.time, c.dt, c.steps, c.sleeps, c.loud) = ([w.floor_is.0, w.floor_is.1], w.time, w.dt, w.steps, w.sleeps, w.loud);
    let ground = w.ground.iter().map(|g| { let t: Vec<[V; 3]> = g.0.tris.iter().map(|t| [t.p[0], t.p[1], t.p[2]]).collect(); let l = k.list(t); Land { g: k.one(unsafe { terrain_new(m, l) }), friction: g.1, bounce: g.2 } }).collect();
    c.ground = own(m, ground);
    for (a, b) in &w.apart { unsafe { phworld_pass(&mut c, *a as usize, *b as usize) } }
    c
}
/// One place of a list to be written.
pub fn at<T>(l: &List<T>, i: usize) -> &mut T { assert!(i < l.n); unsafe { &mut *l.p.add(i) } }

/// What is done to a world from outside before a step.
#[derive(Clone)]
pub enum Do { Kick(usize, V, V), Blast(V, f64, f64), Force(usize, V, V), Wake(usize), Off(usize), Hold(usize, Pose, V, V), Mass(usize, f64, V, V), Damp(usize, f64), Gone(usize), Gravity(V), Sleeps(bool), Drive(usize, Drive) }
pub fn done(w: &mut World, d: &Do) {
    match d {
        Do::Kick(i, p, a) => w.kick(*i, *p, *a), Do::Blast(a, s, r) => w.blast(*a, *s, *r), Do::Force(i, f, t) => w.force.push((*i, *f, *t)), Do::Wake(i) => w.wake(*i), Do::Off(j) => w.joints[*j].on = false,
        Do::Hold(i, p, v, s) => { let b = &mut w.bodies[*i]; (b.at, b.v, b.w) = (*p, *v, *s) } Do::Mass(i, m, v, s) => { let b = &mut w.bodies[*i]; (b.mass, b.v, b.w) = (*m, *v, *s) }
        Do::Damp(i, x) => w.bodies[*i].damp = *x, Do::Gone(i) => w.bodies[*i].gone = true, Do::Gravity(g) => w.gravity = *g, Do::Sleeps(s) => w.sleeps = *s, Do::Drive(j, d) => w.joints[*j].drive = Some(*d),
    }
}
/// The same to the C's. A force is put in a list as long as those of the step.
pub fn cdone(w: &mut CWorld, d: &Do) {
    unsafe { match d {
        Do::Kick(i, p, a) => phworld_kick(w, *i, D3(*p), D3(*a)), Do::Blast(a, s, r) => phworld_blast(w, D3(*a), *s, *r), Do::Wake(i) => phworld_wake(w, *i), Do::Off(j) => at(&w.joints, *j).on = false,
        Do::Force(i, f, t) => { let mut v = w.force.get().to_vec(); v.push(CForce { body: *i, pull: *f, turn: *t }); w.force = own(w.mem, v) }
        Do::Hold(i, p, v, s) => { let b = at(&w.bodies, *i); (b.at, b.v, b.w) = (pose(p), *v, *s) } Do::Mass(i, m, v, s) => { let b = at(&w.bodies, *i); (b.mass, b.v, b.w) = (*m, *v, *s) }
        Do::Damp(i, x) => at(&w.bodies, *i).damp = *x, Do::Gone(i) => at(&w.bodies, *i).gone = true, Do::Gravity(g) => w.gravity = *g, Do::Sleeps(s) => w.sleeps = *s,
        Do::Drive(j, d) => at(&w.joints, *j).drive = CDrive { is: true, to: d.to, x: [d.hertz, d.damp, d.most] },
    } }
}

pub struct Seen { pub steps: usize, pub touches: usize, pub hits: usize, pub broke: usize, pub snapped: usize, pub asleep: usize }
/// A world and what is done to it, step by step on both; the C on each number of threads.
pub fn stepped(name: &str, w: &World, steps: usize, does: &[(usize, Do)], threads: &[u32]) -> Seen {
    let mut seen = Seen { steps, touches: 0, hits: 0, broke: 0, snapped: 0, asleep: 0 };
    for (n, th) in threads.iter().enumerate() {
        let (mut m, mut k, mut r) = (Mem::new(), Keep::default(), w.clone());
        let mut c = give_world(&mut *m, &mut k, w, *th);
        same(&format!("{name}: as given"), &world(&r, true), &cworld(&c, true));
        let mut broke = 0;
        for s in 0..steps {
            for d in does.iter().filter(|d| d.0 == s) { done(&mut r, &d.1); cdone(&mut c, &d.1) }
            r.step();
            unsafe { phworld_step(&mut c) };
            let whole = r.broke.len() != broke || s + 1 == steps;
            broke = r.broke.len();
            same(&format!("{name}, {th} threads, step {s}"), &world(&r, whole), &cworld(&c, whole));
            assert_eq!(r.rests(), unsafe { phworld_rests(&c) }, "{name}, step {s}: rests");
            if n == 0 { seen.touches += r.touches.len(); if s + 1 == steps { (seen.hits, seen.broke, seen.snapped, seen.asleep) = (r.hits.len(), r.broke.len(), r.snapped.len(), r.bodies.iter().filter(|b| b.asleep).count()) } }
        }
        assert_eq!(r.deepest().to_bits(), unsafe { phworld_deepest(&c) }.to_bits(), "{name}: deepest");
        let lean: Vec<_> = r.leaning().map(|l| (l.0, l.1, l.2.map(f64::to_bits))).collect();
        assert_eq!(lean, unsafe { phworld_leaning(&mut *m, &c) }.get().iter().map(|l| (l.a, l.b, l.at.map(f64::to_bits))).collect::<Vec<_>>(), "{name}: leaning");
    }
    seen
}

pub fn meeting(x: Option<&Meeting>) -> Bits { let mut o = Bits::default(); if let Some(x) = x { o.fs(&x.n); o.n(x.points.len()); for p in &x.points { o.fs(&p.at); o.f(p.d) } } o }
pub fn cmeeting(is: bool, x: &CMeeting) -> Bits { let mut o = Bits::default(); if is { o.fs(&x.n); o.n(x.count); for p in &x.p[..x.count] { o.fs(&p.at); o.f(p.d) } } o }
pub fn hint(h: &Hint) -> CHint { CHint { n: h.n, a: h.ia, b: h.ib } }
pub fn room() -> MeetRoom { MeetRoom([List { p: null_mut(), n: 0, cap: 0 }; 4]) }

// ---- things
pub fn give_asset(k: &mut Keep, b: &relay_art::engine::Built) -> *const CAsset {
    let mesh = k.mesh(&b.finished.mesh);
    let pieces = b.pieces.iter().map(|(p, at)| { let m = k.mesh(&p.finished.mesh); CPiece { mesh: k.one(m), mats: k.texts(&p.finished.mats), at: *at } }).collect();
    let a = CAsset { name: k.text(&b.finished.name), mesh: k.one(mesh), mats: k.texts(&b.finished.mats), pieces: k.list(pieces), lo: b.report.bbox_min, hi: b.report.bbox_max, level: false, of: b };
    k.one(a)
}
pub fn give_made(k: &mut Keep, m: &Made) -> CMade { CMade { has_mass: m.mass.is_some(), mass: m.mass.unwrap_or(0.), of: m.of.as_ref().map_or(null(), |s| k.text(s)) } }
pub fn stuff(o: &mut Bits, s: Option<&Stuff>) { if let Some(s) = s { o.t(s.name); o.fs(&[s.density, s.friction, s.bounce, s.roll, s.thick]) } }
pub fn cstuff(o: &mut Bits, s: Option<&CStuff>) { if let Some(s) = s { o.t(&text(s.name)); o.fs(&s.x) } }
pub fn thing(t: &Thing) -> Bits {
    let mut o = Bits::default();
    o.t(&t.name); heft(&mut o, &t.heft); o.f(t.volume); stuff(&mut o, Some(&t.stuff)); o.fs(&t.lo); o.fs(&t.hi);
    o.n(t.unknown.len()); t.unknown.iter().for_each(|u| o.t(u)); o.n(t.piece.len()); t.piece.iter().for_each(|p| o.n(*p as usize)); o.n(t.own.len()); t.own.iter().for_each(|h| heft(&mut o, h));
    o.n(t.shapes.len()); t.shapes.iter().for_each(|s| convex(&mut o, s));
    o.n(t.looks.len());
    for (_, mats, at) in &t.looks { o.n(mats.len()); mats.iter().for_each(|m| o.t(m)); o.fs(at) }
    o
}
pub fn cthing(t: &CThing) -> Bits {
    let mut o = Bits::default();
    o.t(&text(t.name)); cheft(&mut o, &t.heft); o.f(t.volume); cstuff(&mut o, Some(&t.stuff)); o.fs(&t.lo); o.fs(&t.hi);
    o.n(t.unknown.n); t.unknown.get().iter().for_each(|u| o.t(&text(*u))); o.n(t.piece.n); t.piece.get().iter().for_each(|p| o.n(*p as usize)); o.n(t.own.n); t.own.get().iter().for_each(|h| cheft(&mut o, h));
    o.n(t.shapes.n); t.shapes.get().iter().for_each(|s| cconvex(&mut o, s));
    o.n(t.looks.n);
    for l in t.looks.get() { o.n(l.mats.n); l.mats.get().iter().for_each(|m| o.t(&text(*m))); o.fs(&l.at) }
    o
}
/// A thing made on both, whole or as its pieces; the Rust's own.
pub fn made(name: &str, b: &relay_art::engine::Built, mk: &Made, threads: u32) -> [Arc<Thing>; 2] {
    let (mut m, mut k) = (Mem::new(), Keep::default());
    let (a, c) = (give_asset(&mut k, b), give_made(&mut k, mk));
    let (w, p) = (Thing::of(b, mk), Thing::broken(b, mk));
    unsafe {
        let (cw, cp) = (&*thing_of(&mut *m, a, &c, threads), &*thing_broken(&mut *m, a, &c, threads));
        same(&format!("{name}, whole"), &thing(&w), &cthing(cw));
        same(&format!("{name}, broken"), &thing(&p), &cthing(cp));
        for (l, c) in p.looks.iter().zip(cp.looks.get()) { super::mesh::same(&format!("{name}: a piece"), &l.0, &super::mesh::take(&c.mesh)) }
        let at = Pose::new([1., -2., 0.7], euler([20., -40., 100.]));
        let (n, cat) = (k.text("n"), pose(&at));
        for (r, c) in [(w.body("n", at), thing_body(&mut *m, cw, n, cat)), (p.breakable("n", at, 4.), thing_breakable(&mut *m, cp, n, cat, 4.))] {
            let (mut x, mut y) = (Bits::default(), Bits::default());
            body(&mut x, &r, true); cbody(&mut y, &c, true);
            same(&format!("{name}: its body"), &x, &y);
        }
    }
    [w, p]
}

// ---- figures as bodies, and clips handed over to weight
use super::rig::{CClip, CFigure, NearAsk};
use relay_art::physics::bake::{Baked, Struck};
use relay_art::physics::flesh::{Limb, Said};
use relay_art::physics::ragdoll::Ragdoll;
use relay_art::rig::{Clip, Figure};

#[repr(C)] #[derive(Clone, Copy)] pub struct CLimb { pub bone: usize, pub plain: Text, pub parent: usize, pub shape: CConvex, pub heft: CHeft, pub bones: List<usize>, pub frame: Q, pub ang: [[f64; 2]; 3] }
#[repr(C)] #[derive(Clone, Copy)] pub struct SBody { pub bone: Text, pub capsule: bool, pub a: V, pub b: V, pub radius: f64, pub mass: f64 }
#[repr(C)] #[derive(Clone, Copy)] pub struct SJoint { pub bone: Text, pub on: Text, pub frame: Q, pub ang: [[f64; 2]; 3] }
#[repr(C)] #[derive(Clone, Copy)] pub struct CSaid { pub bodies: List<SBody>, pub joints: List<SJoint>, pub pass: List<[Text; 2]> }
#[repr(C)] #[derive(Clone, Copy)] pub struct CStage { pub has_floor: bool, pub floor: f32, pub things: List<*const u8>, pub loose: List<usize> }
#[repr(C)] #[derive(Clone, Copy)] pub struct CStruck { pub t: f64, pub at: V, pub bone: Text, pub on: Text, pub stuff: [Text; 2], pub speed: f64, pub push: f64 }      // c: Struck
#[repr(C)] #[derive(Clone, Copy)] pub struct BrokeUp { pub name: Text, pub t: f64, pub into: usize }      // c: BrokeUp
#[repr(C)] #[derive(Clone, Copy)] pub struct CBaked { pub has_from: bool, pub from: [f32; 2], pub more: *const CSaidOf }      // c: Baked
#[repr(C)] #[derive(Clone, Copy)] pub struct CSaidOf { pub hits: List<CStruck>, pub broke: List<BrokeUp>, pub notes: List<Text> }      // c: PhSaid
#[repr(C)] #[derive(Clone, Copy)] pub struct RText { pub p: *const u8, pub n: usize }
#[repr(C)] #[derive(Clone, Copy)] pub struct ROpt<T> { pub is: bool, pub v: T }
#[repr(C)] #[derive(Clone, Copy)] pub struct CRagdoll { pub start: f64, pub push: V, pub at: ROpt<RText>, pub fade: f64, pub only: ROpt<RText>, pub back: ROpt<f64>, pub seconds: ROpt<f64>, pub strong: f64 }
#[repr(C)] #[derive(Clone, Copy)] pub struct CJson { pub kind: u8, pub log: u8, pub n: usize, pub p: *const u8 }
#[repr(C)] #[derive(Clone, Copy)] pub struct CPair { pub key: *const u8, pub len: usize, pub is: CJson }      // c: JsonPair
extern "C" {
    pub fn stage_put(m: Mp, s: *mut CStage, name: Text, mesh: *const CMesh, made: bool);
    pub fn flop_limbs(m: Mp, f: *const CFigure) -> List<CLimb>;
    pub fn flop_said(m: Mp, f: *const CFigure, out: *mut CSaid) -> bool;
    pub fn phys_ragdoll(m: Mp, f: *const CFigure, flesh: *const CFigure, c: *mut CClip, want: *const CRagdoll, near: NearAsk, level: *const u8, threads: u32, why: *mut Text) -> bool;
}
pub fn rtext(s: &str) -> RText { RText { p: s.as_ptr(), n: s.len() } }
fn ropt(s: &Option<String>) -> ROpt<RText> { ROpt { is: s.is_some(), v: rtext(s.as_deref().unwrap_or("")) } }
fn fopt(s: Option<f64>) -> ROpt<f64> { ROpt { is: s.is_some(), v: s.unwrap_or(0.) } }
/// JSON as it is written, from the C's own of it.
pub fn json_text(j: &CJson) -> String {
    let raw = |p: *const u8, n: usize| if n == 0 { "" } else { std::str::from_utf8(unsafe { std::slice::from_raw_parts(p, n) }).unwrap() };
    match j.kind {
        0 => "null".into(), 1 => "false".into(), 2 => "true".into(), 3 => raw(j.p, j.n).into(), 4 => serde_json::to_string(raw(j.p, j.n)).unwrap(),
        5 => format!("[{}]", (0..j.n).map(|i| json_text(unsafe { &*j.p.cast::<CJson>().add(i) })).collect::<Vec<_>>().join(",")),
        _ => { let p: *const CPair = unsafe { j.p.cast::<CPair>() }; format!("{{{}}}", (0..j.n).map(|i| { let p = unsafe { &*p.add(i) }; format!("{}:{}", serde_json::to_string(raw(p.key, p.len)).unwrap(), json_text(&p.is)) }).collect::<Vec<_>>().join(",")) }
    }
}
pub fn limbs(r: &[Limb]) -> Bits {
    let mut o = Bits::default();
    for l in r { o.n(l.bone); o.t(&l.plain); o.n(l.parent.unwrap_or(usize::MAX)); convex(&mut o, &l.shape); heft(&mut o, &l.heft); o.n(l.bones.len()); l.bones.iter().for_each(|b| o.n(*b)); o.fs(&l.frame); l.ang.iter().for_each(|a| o.fs(a)) }
    o
}
pub fn climbs(r: &List<CLimb>) -> Bits {
    let mut o = Bits::default();
    for l in r.get() { o.n(l.bone); o.t(&text(l.plain)); o.n(l.parent); cconvex(&mut o, &l.shape); cheft(&mut o, &l.heft); o.n(l.bones.n); l.bones.get().iter().for_each(|b| o.n(*b)); o.fs(&l.frame); l.ang.iter().for_each(|a| o.fs(a)) }
    o
}
pub fn said(s: &Said) -> Bits {
    let mut o = Bits::default();
    for b in &s.bodies { o.t(&b.bone); o.t(b.shape); if let (Some(a), Some(z), Some(r)) = (b.from, b.to, b.radius) { o.fs(&a); o.fs(&z); o.f(r) } if let (Some(a), Some(z)) = (b.at, b.half) { o.fs(&a); o.fs(&z) } o.f(b.mass_kg) }
    for j in &s.constraints { o.t(&j.bone); o.t(&j.on); o.fs(&j.frame); o.fs(&j.bend); o.fs(&j.side); o.fs(&j.twist) }
    for p in &s.pass { o.t(&p[0]); o.t(&p[1]) }
    o
}
pub fn csaid(s: &CSaid) -> Bits {
    let mut o = Bits::default();
    for b in s.bodies.get() { o.t(&text(b.bone)); o.t(if b.capsule { "capsule" } else { "box" }); o.fs(&b.a); o.fs(&b.b); if b.capsule { o.f(b.radius) } o.f(b.mass) }
    for j in s.joints.get() { o.t(&text(j.bone)); o.t(&text(j.on)); o.fs(&j.frame); j.ang.iter().for_each(|a| o.fs(a)) }
    for p in s.pass.get() { o.t(&text(p[0])); o.t(&text(p[1])) }
    o
}
fn struck(o: &mut Bits, h: &Struck) { o.f(h.t); o.fs(&h.at); o.t(&h.bone); o.t(&h.on); o.t(&h.stuff[0]); o.t(&h.stuff[1]); o.fs(&[h.speed, h.push]) }
fn cstruck(o: &mut Bits, h: &CStruck) { o.f(h.t); o.fs(&h.at); o.t(&text(h.bone)); o.t(&text(h.on)); o.t(&text(h.stuff[0])); o.t(&text(h.stuff[1])); o.fs(&[h.speed, h.push]) }
pub fn baked(b: &Baked) -> Bits {
    let mut o = Bits::default();
    if let Some(f) = b.from { o.fs(&f.map(f64::from)) }
    o.n(b.hits.len()); b.hits.iter().for_each(|h| struck(&mut o, h)); b.broke.iter().for_each(|b| { o.t(&b.0); o.f(b.1); o.n(b.2) }); b.notes.iter().for_each(|n| o.t(n));
    o
}
pub fn cbaked(b: Option<&CBaked>) -> Bits {
    let mut o = Bits::default();
    let Some(b) = b else { o.n(0); return o };
    if b.has_from { o.fs(&b.from.map(f64::from)) }
    let Some(b) = (unsafe { b.more.as_ref() }) else { o.n(0); return o };
    o.n(b.hits.n); b.hits.get().iter().for_each(|h| cstruck(&mut o, h)); b.broke.get().iter().for_each(|b| { o.t(&text(b.name)); o.f(b.t); o.n(b.into) }); b.notes.get().iter().for_each(|n| o.t(&text(*n)));
    o
}
/// What of a clip weight can change: its frames, shapes, notes, what was done and heard.
pub fn same_clip(what: &str, r: &Clip, c: &CClip) {
    assert_eq!(r.frames.len(), c.frames.n, "{what}: frames");
    for (i, (r, c)) in r.frames.iter().zip(c.frames.get()).enumerate() { assert!(super::rig::pose_bits(r) == super::rig::c_bits(c), "{what}: frame {i} of {}", r.len()) }
    assert_eq!(r.morphs.iter().map(|m| super::rig::fs(m)).collect::<Vec<_>>(), c.morphs.get().iter().map(|m| super::rig::fs(m.get())).collect::<Vec<_>>(), "{what}: shapes");
    let did: List<CJson> = List { p: c.did.p.cast(), n: c.did.n, cap: c.did.cap };
    assert_eq!(r.did[r.did.len() - did.n..].iter().map(|d| d.to_string()).collect::<Vec<_>>(), did.get().iter().map(json_text).collect::<Vec<_>>(), "{what}: did");
    same(&format!("{what}: blows"), &baked(&r.physics), &cbaked(unsafe { c.physics.cast::<CBaked>().as_ref() }));
}
pub fn give_stage(m: Mp, k: &mut Keep, s: &relay_art::rig::stage::Stage) -> *const CStage {
    let mut c = CStage { has_floor: s.floor.is_some(), floor: s.floor.unwrap_or(0.), things: super::rig::none(), loose: k.list(s.loose.clone()) };
    for t in &s.things { let mesh = k.mesh(&t.mesh); unsafe { stage_put(m, &mut c, k.text(&t.name), &mesh, false) } }
    k.one(c)
}
/// One clip let go on both; what the Rust came to, or why not.
pub fn let_go(what: &str, f: &Figure, c: &Clip, want: &Ragdoll, threads: u32) -> Result<Clip, String> {
    let (mut m, mut k) = (Mem::new(), Keep::default());
    let hairless = f.unhaired();
    let (cf, ch, mut cc) = (k.figure(f), k.figure(&hairless), k.clip(c));
    (cc.stage, cc.did, cc.physics) = (give_stage(&mut *m, &mut k, &c.stage).cast(), super::rig::none(), std::ptr::null());
    let w = CRagdoll { start: want.start, push: want.push, at: ropt(&want.at), fade: want.fade, only: ropt(&want.only), back: fopt(want.back), seconds: fopt(want.seconds), strong: want.strong };
    let (mut why, mut said): (Text, Keep) = (null(), Keep::default());
    let mut r = c.clone();
    let got = relay_art::physics::ragdoll::fall(f, &mut r, want);
    let is = unsafe { phys_ragdoll(&mut *m, &cf, &ch, &mut cc, &w, NearAsk { of: (&raw mut said).cast(), near: Some(super::rig::near) }, null(), threads, &mut why) };
    match &got { Ok(()) => assert!(is, "{what}: {}", text(why)), Err(e) => assert!(!is && *e == text(why), "{what}: {e} and {is}: {}", text(why)) }
    same_clip(what, &r, &cc);
    got.map(|()| r)
}

// ---- what the engine hands in, and what is asked with it
use relay_art::engine::Built;
use relay_art::physics::hang::Hung;
use relay_art::recipe::{AssetRecipe, RecipeError, Shape};
use relay_art::tex::Maps;
use std::collections::HashMap;
use std::ffi::c_void;
#[repr(C)] #[derive(Clone, Copy)] pub struct CSpan { pub file: RText, pub line: u32, pub col: u32 }
#[repr(C)] #[derive(Clone, Copy)] pub struct CWrong { pub at: CSpan, pub why: Text, pub fix: Text }
#[repr(C)] #[derive(Clone, Copy)] pub struct LinkTube { pub pts: List<V>, pub r: f64, pub seg: u32, pub closed: bool }
#[repr(C)] #[derive(Clone, Copy)] pub struct CShop {
    pub of: *mut c_void, pub built: extern "C" fn(*mut c_void, Text) -> *const CAsset, pub link: extern "C" fn(*mut c_void, *const c_void, *const LinkTube, *mut CWrong) -> *const CAsset,
    pub same: extern "C" fn(*mut c_void, *const CFigure, Text, *const CAsset, Text) -> bool, pub joined: extern "C" fn(*mut c_void, Mp, *mut CFigure, Text, *const CAsset, Text), pub onto: extern "C" fn(*mut c_void, Mp, *const CAsset, Text, *mut CJson) -> bool, pub near: NearAsk, pub places: *const super::rig::PlaceAsk,
}
#[repr(C)] #[derive(Clone, Copy)] pub struct CDress { pub mesh: CMesh, pub hangs: List<super::rig::CHang>, pub built: *const CAsset }
#[repr(C)] #[derive(Clone, Copy)] pub struct CSwung { pub of: Text, pub bones: usize, pub off: [f32; 2], pub limbs: bool, pub on: [f32; 2], pub swings: f32, pub loops: f32, pub lined: bool, pub line: f32, pub inn: List<f32>, pub ms: f32 }
#[repr(C)] #[derive(Clone, Copy)] pub struct CChain { pub of: Text, pub parent: Text, pub radius: f32 }      // c: Chain
#[repr(C)] #[derive(Clone, Copy)] pub struct CHanged { pub joints: List<super::rig::CJoint>, pub clips: List<List<List<super::rig::CTrs>>>, pub notes: List<List<Text>>, pub looks: List<CDress>, pub chains: List<super::rig::ChainOf>, pub said: List<CSwung> }
#[repr(C)] #[derive(Clone, Copy)] pub struct CLevel { pub placed: List<u8>, pub said: List<CJson> }
#[repr(C)] pub struct RWay { name: Text, is: u32, how: u32, pub size: usize, rest: [usize; 4] }
extern "C" {
    pub fn recipe_read(m: Mp, way: *const RWay, from: RText, out: *mut c_void) -> bool;
    pub fn recipe_debug(m: Mp, way: *const RWay, of: *const c_void) -> RText;
    pub fn recipe_way_RHung() -> *const RWay;
    pub fn recipe_way_RHungs() -> *const RWay;
    pub fn recipe_way_RSim() -> *const RWay;
    pub fn recipe_way_RPlaceds() -> *const RWay;
    pub fn recipe_way_RFalls() -> *const RWay;
    pub fn json_read(m: Mp, text: *const u8, n: usize, out: *mut CJson, wrong: *mut c_void) -> bool;
    pub fn phys_hanged(m: Mp, f: *const CFigure, flesh: *const CFigure, hung: List<u8>, shop: *const CShop, threads: u32, out: *mut CHanged, w: *mut CWrong) -> bool;
    pub fn phys_onto(m: Mp, h: *const CHanged, f: *mut CFigure, shop: *const CShop);
    pub fn phys_figure(m: Mp, name: RText, at: CSpan, s: *const c_void, shop: *const CShop, threads: u32, out: *mut CFigure, w: *mut CWrong) -> bool;
    pub fn phys_level(m: Mp, placed: List<u8>, falls: List<u8>, shop: *const CShop, threads: u32, out: *mut CLevel, w: *mut CWrong) -> bool;
    pub fn phys_holds(m: Mp, placed: List<u8>, shop: *const CShop, seconds: f64, threads: u32) -> CJson;
    pub fn phys_thing(m: Mp, a: *const CAsset, made: *const CMade, threads: u32) -> CJson;
    pub fn phys_round_floor(m: Mp, p: List<[f64; 2]>) -> List<[f64; 2]>;
    pub static phys_SPEC: [std::ffi::c_char; 1];
}
/// A thing of a recipe as the C has it, from how the Rust writes it.
pub fn read_in(m: Mp, way: *const RWay, t: &str) -> Vec<u64> {
    let mut v = vec![0u64; unsafe { (*way).size }.div_ceil(8)];
    assert!(unsafe { recipe_read(m, way, rtext(Box::leak(t.to_string().into_boxed_str())), v.as_mut_ptr().cast()) }, "the C cannot read {t}");
    v
}
#[repr(C)] #[derive(Clone, Copy)] pub struct CPlaced { pub mesh: RText, pub at: V, pub rot: V, pub kind: RText, pub props: CJson, pub span: CSpan }      // c: RPlaced
/// What stands in a level; its properties are JSON, which `recipe_read` does not read out of the Rust's writing.
pub fn give_placed(m: Mp, k: &mut Keep, all: &[relay_art::recipe::Placed]) -> List<u8> {
    let own = |s: &str| rtext(Box::leak(s.to_string().into_boxed_str()));
    let v = all.iter().map(|p| {
        let (t, mut props, mut wrong) = (own(&serde_json::Value::Object(p.props.clone()).to_string()), CJson { kind: 0, log: 0, n: 0, p: null() }, [0u64; 32]);
        assert!(unsafe { json_read(m, t.p, t.n, &mut props, wrong.as_mut_ptr().cast()) });
        CPlaced { mesh: own(&p.mesh), at: p.at, rot: p.rot, kind: own(&p.kind), props, span: CSpan { file: own(&p.span.file.to_string()), line: p.span.line, col: p.span.col } }
    }).collect();
    let l: List<CPlaced> = k.list(v);
    List { p: l.p.cast(), n: l.n, cap: l.cap }
}
pub fn give_baked(k: &mut Keep, b: &Baked) -> *const CBaked {
    let hits = b.hits.iter().map(|h| CStruck { t: h.t, at: h.at, bone: k.text(&h.bone), on: k.text(&h.on), stuff: [k.text(&h.stuff[0]), k.text(&h.stuff[1])], speed: h.speed, push: h.push }).collect();
    let broke = b.broke.iter().map(|b| BrokeUp { name: k.text(&b.0), t: b.1, into: b.2 }).collect();
    let more = CSaidOf { hits: k.list(hits), broke: k.list(broke), notes: k.texts(&b.notes) };
    let more = k.one(more);
    k.one(CBaked { has_from: b.from.is_some(), from: b.from.unwrap_or_default(), more })
}
pub fn listed(v: &[u64]) -> List<u8> { unsafe { *v.as_ptr().cast() } }
fn rstring(t: RText) -> String { if t.n == 0 { String::new() } else { unsafe { std::str::from_utf8(std::slice::from_raw_parts(t.p, t.n)) }.unwrap().into() } }
pub struct Shop { assets: HashMap<String, *const CAsset>, links: Vec<(AssetRecipe, Arc<Built>)>, keep: Keep }
extern "C" fn shop_built(of: *mut c_void, name: Text) -> *const CAsset { unsafe { &*of.cast::<Shop>() }.assets.get(&text(name)).copied().unwrap_or(null()) }
extern "C" fn shop_link(of: *mut c_void, h: *const c_void, t: *const LinkTube, w: *mut CWrong) -> *const CAsset {
    let mut m = Mem::new();
    let who = if h.is_null() { None } else { Some(rstring(unsafe { recipe_debug(&mut *m, recipe_way_RHung(), h) })) };
    let (s, t) = unsafe { (&mut *of.cast::<Shop>(), &*t) };
    let bits = |p: &[V]| -> Vec<u64> { p.iter().flatten().map(|x| super::mesh::d(*x)).collect() };
    let found = s.links.iter().find(|(r, _)| who.as_ref().is_none_or(|w| w.contains(&format!("name: {:?}", r.name.strip_suffix("_link").unwrap()))) && matches!(&r.parts[0].shape, Shape::Tube { pts, radii, seg, closed, .. } if bits(pts) == bits(t.pts.get()) && radii.iter().all(|r| *r == t.r) && *seg == t.seg && *closed == t.closed)).map(|l| l.1.clone());
    match found { Some(b) => give_asset(&mut s.keep, Box::leak(Box::new(b))), None => { unsafe { (*w).why = s.keep.text(&format!("THE RUST MADE NO SUCH LINK, but {:?}", s.links.iter().map(|l| &l.0.parts[0].shape).collect::<Vec<_>>())) }; null() } }
}
fn maps_of(f: *const CFigure) -> Option<&'static Arc<Maps>> { unsafe { (*f).maps.cast::<Arc<Maps>>().as_ref() } }
extern "C" fn shop_same(_: *mut c_void, f: *const CFigure, name: Text, a: *const CAsset, mat: Text) -> bool {
    let own = unsafe { &*(*a).of }.finished.maps.as_ref().and_then(|m| m.of(&text(mat)).cloned());
    match (maps_of(f).and_then(|m| m.of(&text(name))), own.as_ref()) { (None, None) => true, (Some(a), Some(b)) => a.files.len() == b.files.len() && a.files.iter().zip(&b.files).all(|(a, b)| a.1 == b.1), _ => false }
}
extern "C" fn shop_joined(_: *mut c_void, _: Mp, f: *mut CFigure, name: Text, a: *const CAsset, mat: Text) {
    let Some(own) = unsafe { &*(*a).of }.finished.maps.as_ref().and_then(|m| m.of(&text(mat)).cloned()) else { return };
    let own = Maps { material: text(name), others: Vec::new(), ..own };
    let all = match maps_of(f) { None => own, Some(m) => { let mut m = (**m).clone(); m.others.push(Arc::new(own)); m } };
    unsafe { (*f).maps = Box::leak(Box::new(Arc::new(all))) as *const Arc<Maps> as *const c_void }
}
extern "C" fn shop_onto(_: *mut c_void, m: Mp, a: *const CAsset, mat: Text, to: *mut CJson) -> bool {
    let Some(s) = unsafe { &*(*a).of }.stuffs.iter().find(|s| s.name == text(mat)) else { return false };
    let Some(to) = (unsafe { to.as_mut() }) else { return true };
    let mut v: serde_json::Value = serde_json::from_str(&json_text(to)).unwrap();
    s.onto(&mut v);
    let t: &'static str = Box::leak(v.to_string().into_boxed_str());
    let mut wrong = [0u64; 32];
    assert!(unsafe { json_read(m, t.as_ptr(), t.len(), to, wrong.as_mut_ptr().cast()) });
    true
}
impl Shop {
    pub fn new(built: &HashMap<String, Arc<Built>>, level: &dyn Fn(&str) -> bool, links: Vec<(AssetRecipe, Arc<Built>)>) -> Box<Shop> {
        let mut keep = Keep::default();
        let assets = built.iter().map(|(n, b)| { let mut a = unsafe { *give_asset(&mut keep, b) }; a.level = level(n); (n.clone(), keep.one(a)) }).collect();
        Box::new(Shop { assets, links, keep })
    }
    pub fn give(&mut self) -> CShop {
        let near = NearAsk { of: (&raw mut self.keep).cast(), near: Some(super::rig::near) };
        CShop { of: (self as *mut Shop).cast(), built: shop_built, link: shop_link, same: shop_same, joined: shop_joined, onto: shop_onto, near, places: null() }
    }
    pub fn asset(&self, n: &str) -> *const CAsset { self.assets[n] }
}
pub fn no_wrong() -> CWrong { CWrong { at: CSpan { file: RText { p: null(), n: 0 }, line: 0, col: 0 }, why: null(), fix: null() } }
pub fn same_wrong(what: &str, e: &RecipeError, w: &CWrong) {
    let fix = |t: Text| if t.is_null() { None } else { Some(text(t)) };
    assert_eq!((&e.message, &e.fix, e.at.file.to_string(), e.at.line, e.at.col), (&text(w.why), &fix(w.fix), rstring(w.at.file), w.at.line, w.at.col), "{what}");
}
/// All that a figure may be changed in by what hangs on it, or made of by what falls.
pub fn same_figure(what: &str, r: &Figure, c: &CFigure) {
    assert_eq!(r.name, text(c.name), "{what}");
    let own: Vec<_> = r.joints.iter().map(|j| (j.name.clone(), j.parent.unwrap_or(usize::MAX), super::rig::bits(&super::rig::trs(&j.rest)))).collect();
    let its: Vec<_> = c.joints.get().iter().map(|j| (text(j.name), j.parent, super::rig::bits(&j.rest))).collect();
    if let Some(i) = own.iter().zip(&its).position(|(a, b)| a != b) { panic!("{what}: bone {i}: {:?} and {:?}", own[i], its[i]) }
    assert_eq!(own.len(), its.len(), "{what}: bones");
    let its = super::mesh::take(&c.mesh);
    super::mesh::same(what, &r.mesh, &its);
    assert!(r.skin.iter().map(|h| super::rig::hang_bits(&super::rig::hang(h))).eq(c.skin.get().iter().map(super::rig::hang_bits)), "{what}: skin");
    let texts = |l: &List<Text>| l.get().iter().map(|t| text(*t)).collect::<Vec<_>>();
    assert_eq!((&r.mats, &r.parts, &r.named, &r.notes), (&texts(&c.mats), &texts(&c.parts), &texts(&c.named), &texts(&c.notes)), "{what}: names");
    let mats: List<CJson> = List { p: c.look[0].p.cast(), n: c.look[0].n, cap: 0 };
    assert_eq!(r.look.materials.iter().map(|m| m.to_string()).collect::<Vec<_>>(), mats.get().iter().map(json_text).collect::<Vec<_>>(), "{what}: materials");
    let sets = |m: Option<&Maps>| m.map(|m| std::iter::once(m).chain(m.others.iter().map(|o| &**o)).map(|m| (m.material.clone(), m.files.len())).collect::<Vec<_>>());
    assert_eq!(sets(r.maps.as_deref()), sets(maps_of(c).map(|m| &**m)), "{what}: pictures");
    assert_eq!((r.chains.len(), r.swung.len(), r.clips.len()), (c.chains.n, c.swung.n, c.clips.n), "{what}");
    for (a, b) in r.chains.iter().zip(c.chains.get()) { let k = unsafe { &*b.chain.cast::<CChain>() }; assert_eq!((&a.of, &a.parent, a.radius.to_bits(), &a.bones), (&text(k.of), &text(k.parent), k.radius.to_bits(), &texts(&b.bones)), "{what}: chain") }
    let said: List<CSwung> = List { p: c.swung.p.cast(), n: c.swung.n, cap: 0 };
    for (a, b) in r.swung.iter().zip(said.get()) { assert_eq!((&a.of, a.bones, a.off_mm, a.on_limbs_mm, a.swings_mm.to_bits(), a.loop_mm.to_bits(), a.line.is_some()), (&text(b.of), b.bones, b.off, b.limbs.then_some(b.on), b.swings.to_bits(), b.loops.to_bits(), b.lined), "{what}: said") }
    for (a, b) in r.clips.iter().zip(c.clips.get()) {
        assert_eq!((&a.name, a.fps, a.looped), (&text(b.name), b.fps, b.looped), "{what}: clip");
        same_clip(&format!("{what}, {}", a.name), a, b);
        if !a.stage.things.is_empty() || a.stage.floor != Some(0.) {
            let s = unsafe { &*b.stage.cast::<CStage>() };
            assert_eq!((a.stage.floor, a.stage.things.len()), (s.has_floor.then_some(s.floor), s.things.n), "{what}: stage");
        }
    }
}
/// What hangs, on both; how many bones, or why not.
pub fn hung(what: &str, f: &Figure, hung: &[Hung], own: &(dyn Fn(&AssetRecipe) -> Result<Arc<Built>, RecipeError> + Sync), built: &HashMap<String, Arc<Built>>, threads: u32) -> Option<Figure> {
    let (mut m, mut k) = (Mem::new(), Keep::default());
    let mp: Mp = &mut *m;
    let links = std::sync::Mutex::new(Vec::new());
    let r = relay_art::physics::hang::hanged(f, hung, &|a| { let b = own(a)?; links.lock().unwrap().push((a.clone(), b.clone())); Ok(b) }, &|n| built.get(n).cloned());
    let mut shop = Shop::new(built, &|_| false, links.into_inner().unwrap());
    // One refused may have been so before it asked for its links, which the C asks for first of all.
    if r.is_err() { for h in hung { for long in [0.3, 0.5] { if let Some(a) = h.own(long) { if let Ok(b) = own(&a) { shop.links.push((a, b)) } } } } }
    let s = shop.give();
    let mut cf = k.figure(f);
    for (c, r) in unsafe { std::slice::from_raw_parts_mut(cf.clips.p, cf.clips.n) }.iter_mut().zip(&f.clips) { c.stage = give_stage(mp, &mut k, &r.stage).cast(); if r.physics != Baked::default() { c.physics = give_baked(&mut k, &r.physics).cast() } }
    let ch = k.figure(&f.unhaired());
    let of = read_in(mp, unsafe { recipe_way_RHungs() }, &format!("{hung:?}"));
    let (mut out, mut w): (CHanged, _) = (unsafe { std::mem::zeroed() }, no_wrong());
    let is = unsafe { phys_hanged(mp, &cf, &ch, listed(&of), &s, threads, &mut out, &mut w) };
    match r {
        Err(e) => { assert!(!is, "{what}: {e}"); same_wrong(what, &e, &CWrong { at: CSpan { file: rtext(Box::leak(e.at.file.to_string().into_boxed_str())), line: e.at.line, col: e.at.col }, ..w }); None }
        Ok(h) => {
            assert!(is, "{what}: {}", text(w.why));
            let mut a = f.clone();
            h.onto(&mut a);
            unsafe { phys_onto(mp, &out, &mut cf, &s) };
            for (c, r) in unsafe { std::slice::from_raw_parts_mut(cf.clips.p, cf.clips.n) }.iter_mut().zip(&a.clips) { if c.physics.is_null() { assert_eq!(r.physics, Baked::default()) } }
            same_figure(what, &a, &cf);
            Some(a)
        }
    }
}
/// A sim on both.
pub fn simmed(what: &str, r: &relay_art::recipe::FigureRecipe, own: &dyn Fn(&AssetRecipe) -> Result<Arc<Built>, RecipeError>, built: &HashMap<String, Arc<Built>>, threads: u32) -> Option<Figure> {
    let mut m = Mem::new();
    let mp: Mp = &mut *m;
    let links = std::cell::RefCell::new(Vec::new());
    let sim = r.sim.as_deref().unwrap();
    let a = relay_art::physics::bake::figure(r, sim, &|a| { let b = own(a)?; links.borrow_mut().push((a.clone(), b.clone())); Ok(b) }, &|n| built.get(n).cloned());
    let mut shop = Shop::new(built, &|_| false, links.into_inner());
    let s = shop.give();
    let of = read_in(mp, unsafe { recipe_way_RSim() }, &format!("{sim:?}"));
    let (mut out, mut w): (CFigure, _) = (unsafe { std::mem::zeroed() }, no_wrong());
    let file = r.span.file.to_string();
    let is = unsafe { phys_figure(mp, rtext(&r.name), CSpan { file: rtext(&file), line: r.span.line, col: r.span.col }, of.as_ptr().cast(), &s, threads, &mut out, &mut w) };
    match a {
        Err(e) => { assert!(!is, "{what}: {e}"); assert_eq!((&e.message, &e.fix.unwrap_or_default()), (&text(w.why), &text(w.fix)), "{what}"); None }
        Ok(a) => { assert!(is, "{what}: {}", text(w.why)); same_figure(what, &a, &out); Some(a) }
    }
}
/// A level on both, and whether it holds.
pub fn levelled(what: &str, r: &relay_art::recipe::Recipe, built: &HashMap<String, Arc<Built>>, threads: u32) -> Option<relay_art::physics::place::Level> {
    use relay_art::recipe::Collide;
    let mut m = Mem::new();
    let mp: Mp = &mut *m;
    let level = |n: &str| r.assets.iter().find(|a| a.name == n).and_then(|a| a.done.as_ref()).is_some_and(|d| matches!(d.collide, Collide::Mesh | Collide::No));
    let mut shop = Shop::new(built, &level, Vec::new());
    let s = shop.give();
    let get = |n: &str| built.get(n).cloned();
    let mut k = Keep::default();
    let (placed, falls) = (give_placed(mp, &mut k, &r.placed), read_in(mp, unsafe { recipe_way_RFalls() }, &format!("{:?}", r.falls)));
    let (mut out, mut w): (CLevel, _) = (unsafe { std::mem::zeroed() }, no_wrong());
    let is = unsafe { phys_level(mp, placed, listed(&falls), &s, threads, &mut out, &mut w) };
    match relay_art::physics::place::level(r, &get) {
        Err(e) => { assert!(!is, "{what}: {e}"); assert_eq!((&e.message, &e.fix.unwrap_or_default()), (&text(w.why), &text(w.fix)), "{what}"); None }
        Ok(l) => {
            assert!(is, "{what}: {}", text(w.why));
            assert_eq!(l.said.iter().map(|v| v.to_string()).collect::<Vec<_>>(), out.said.get().iter().map(json_text).collect::<Vec<_>>(), "{what}: said");
            assert_eq!(format!("{:?}", l.placed), rstring(unsafe { recipe_debug(mp, recipe_way_RPlaceds(), (&raw const out.placed).cast()) }), "{what}: placed");
            for p in [&l.placed, &r.placed] {
                let c = give_placed(mp, &mut k, p);
                let (a, b) = (relay_art::physics::place::holds(p, r, &get, 1.5), unsafe { phys_holds(mp, c, &s, 1.5, threads) });
                assert_eq!(a.to_string(), json_text(&b), "{what}: holds");
            }
            Some(l)
        }
    }
}
