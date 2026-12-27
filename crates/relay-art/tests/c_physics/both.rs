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
#[repr(C)] #[derive(Clone, Copy, Default, Debug)] pub struct CGap { pub d: f64, pub n: V, pub a: V, pub b: V }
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
#[repr(C)] #[derive(Clone, Copy)] pub struct CAsset { pub name: Text, pub mesh: *const CMesh, pub mats: List<Text>, pub pieces: List<CPiece>, pub of: *const u8 }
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
    pub fn ground_new(m: Mp, t: List<[V; 3]>) -> CGround;
    pub fn ground_near(m: Mp, g: *const CGround, lo: D3, hi: D3, out: *mut List<u64>);
    pub fn ground_meets(g: *const CGround, t: usize, at: D3, n: D3) -> bool;
    pub fn meet_pieces(m: Mp, room: *mut MeetRoom, a: *const CConvex, b: *const CConvex, turned: *const D33, x: D3, hint: *mut CHint, most: f64, out: *mut CMeeting) -> bool;
    pub fn meet_side(m: Mp, room: *mut MeetRoom, a: *const CConvex, b: *const CConvex, turned: *const D33, x: D3, most: f64, out: *mut CMeeting) -> bool;
    pub fn world_new(m: Mp, threads: u32) -> CWorld;
    pub fn world_copy(m: Mp, w: *const CWorld) -> CWorld;
    pub fn world_pass(w: *mut CWorld, a: usize, b: usize);
    pub fn world_wake(w: *mut CWorld, i: usize);
    pub fn world_rests(w: *const CWorld) -> bool;
    pub fn world_kick(w: *mut CWorld, i: usize, push: D3, at: D3);
    pub fn world_blast(w: *mut CWorld, at: D3, speed: f64, reach: f64);
    pub fn world_step(w: *mut CWorld);
    pub fn world_settle(w: *mut CWorld, most: f64) -> bool;
    pub fn world_deepest(w: *const CWorld) -> f64;
    pub fn world_leaning(m: Mp, w: *const CWorld) -> List<Lean>;
    pub fn world_joint(w: *const CWorld, a: usize, b: usize, frame: CPose) -> CJoint;
    pub fn body_far(b: *const CBody) -> f64;
    pub fn body_high(b: *const CBody) -> f64;
    pub fn body_low(b: *const CBody) -> f64;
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
    o.t(&text(b.name)); shapes.get().iter().for_each(|s| cconvex(o, s)); o.fs(&unsafe { [body_far(b), body_high(b), body_low(b)] });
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
    let mut c = unsafe { world_new(m, threads) };
    let bodies = w.bodies.iter().map(|b| give_body(k, b)).collect(); let joints = w.joints.iter().map(|j| give_joint(k, j)).collect();
    (c.bodies, c.joints) = (own(m, bodies), own(m, joints));
    (c.gravity, c.wind, c.has_floor, c.has_water, c.floor, c.water) = (w.gravity, w.wind, w.floor.is_some(), w.water.is_some(), w.floor.unwrap_or(0.), w.water.unwrap_or(0.));
    (c.floor_is, c.time, c.dt, c.steps, c.sleeps, c.loud) = ([w.floor_is.0, w.floor_is.1], w.time, w.dt, w.steps, w.sleeps, w.loud);
    let ground = w.ground.iter().map(|g| { let t: Vec<[V; 3]> = g.0.tris.iter().map(|t| [t.p[0], t.p[1], t.p[2]]).collect(); let l = k.list(t); Land { g: k.one(unsafe { ground_new(m, l) }), friction: g.1, bounce: g.2 } }).collect();
    c.ground = own(m, ground);
    for (a, b) in &w.apart { unsafe { world_pass(&mut c, *a as usize, *b as usize) } }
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
        Do::Kick(i, p, a) => world_kick(w, *i, D3(*p), D3(*a)), Do::Blast(a, s, r) => world_blast(w, D3(*a), *s, *r), Do::Wake(i) => world_wake(w, *i), Do::Off(j) => at(&w.joints, *j).on = false,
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
            unsafe { world_step(&mut c) };
            let whole = r.broke.len() != broke || s + 1 == steps;
            broke = r.broke.len();
            same(&format!("{name}, {th} threads, step {s}"), &world(&r, whole), &cworld(&c, whole));
            assert_eq!(r.rests(), unsafe { world_rests(&c) }, "{name}, step {s}: rests");
            if n == 0 { seen.touches += r.touches.len(); if s + 1 == steps { (seen.hits, seen.broke, seen.snapped, seen.asleep) = (r.hits.len(), r.broke.len(), r.snapped.len(), r.bodies.iter().filter(|b| b.asleep).count()) } }
        }
        assert_eq!(r.deepest().to_bits(), unsafe { world_deepest(&c) }.to_bits(), "{name}: deepest");
        let lean: Vec<_> = r.leaning().map(|l| (l.0, l.1, l.2.map(f64::to_bits))).collect();
        assert_eq!(lean, unsafe { world_leaning(&mut *m, &c) }.get().iter().map(|l| (l.a, l.b, l.at.map(f64::to_bits))).collect::<Vec<_>>(), "{name}: leaning");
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
    let a = CAsset { name: k.text(&b.finished.name), mesh: k.one(mesh), mats: k.texts(&b.finished.mats), pieces: k.list(pieces), of: null() };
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
