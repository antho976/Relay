//! A world of bodies stepped through time: gravity, wind and water, contacts with friction, joints
//! with limits and muscles, things that break and things that come to rest. Each step finds what
//! meets once, then solves it in several small ones (Catto's soft steps), so stacks stand and heavy
//! hangs from light. One thread solves, in one order: the same world gives the same bytes.

use super::contact::{meet, meet_side, few, Hint, Meeting, Point};
use super::m::*;
use super::shape::{Convex, Ground};
use rayon::prelude::*;
use std::collections::{BTreeSet, HashSet};
use std::sync::Arc;

/// How far apart two surfaces at rest are held: never into each other, and nearer than is seen.
pub const SKIN: f64 = 0.0006;
/// Slower than this for a while, a thing is at rest.
const STILL_V: f64 = 0.02;
const STILL_W: f64 = 0.06;
const STILL_FOR: f64 = 0.35;

/// The pieces of something that breaks, held to each other until a hit is too much.
#[derive(Debug, Clone)]
pub struct Bonds {
    /// Which piece each shape is.
    pub piece: Vec<u32>,
    /// Each piece's own weight, middle and inertia about it, in the body's space.
    pub own: Vec<Heft>,
    /// Two pieces, how much of their sides touch, and where.
    pub held: Vec<(u32, u32, f64, V)>,
    /// A fall at this speed breaks every bond.
    pub breaks: f64,
}

/// A weight, its middle, and how hard it is to turn about that.
#[derive(Debug, Clone, Copy, PartialEq)]
pub struct Heft { pub mass: f64, pub at: V, pub inertia: M }

impl Heft {
    pub const NONE: Heft = Heft { mass: 0., at: O, inertia: [[0.; 3]; 3] };
    /// Both as one.
    pub fn with(&self, o: &Heft) -> Heft {
        let mass = self.mass + o.mass;
        if mass <= 0. { return *self }
        let at = mul(add(mul(self.at, self.mass), mul(o.at, o.mass)), 1. / mass);
        let i = plus(&self.about(at), &o.about(at));
        Heft { mass, at, inertia: i }
    }
    /// Its inertia about another point.
    pub fn about(&self, p: V) -> M {
        let d = sub(self.at, p);
        let l = dot(d, d);
        std::array::from_fn(|i| std::array::from_fn(|j| self.inertia[i][j] + self.mass * (if i == j { l } else { 0. } - d[i] * d[j])))
    }
}

#[derive(Debug, Clone)]
pub struct Body {
    pub name: String,
    /// About its own middle of weight.
    pub shapes: Arc<Vec<Convex>>,
    pub at: Pose,
    pub v: V,
    pub w: V,
    /// Nothing for what never moves, or is moved.
    pub mass: f64,
    pub inertia: M,
    pub friction: f64,
    pub bounce: f64,
    /// How far ahead of its middle a rolling thing is held, metres: what stops a ball.
    pub roll: f64,
    /// How wide it is to the wind, square metres.
    pub wide: f64,
    /// How much of its speed goes in a second whatever it touches.
    pub damp: f64,
    /// Bodies of one group, when it is not 0, pass through each other.
    pub group: u32,
    pub bonds: Option<Arc<Bonds>>,
    pub asleep: bool,
    pub still: f64,
    /// Broken into others.
    pub gone: bool,
    /// Whose it is, for the caller; its fragments have it too.
    pub tag: u32,
    /// How far its own shapes reach.
    pub(super) lo: V,
    pub(super) hi: V,
}

impl Body {
    pub fn new(name: &str, shapes: Vec<Convex>, heft: &Heft, at: Pose) -> Body {
        let c = heft.at;
        let shapes: Vec<Convex> = if len(c) > 0. { shapes.iter().map(|s| s.moved(&Pose::new(mul(c, -1.), STILL))).collect() } else { shapes };
        let wide = shapes.iter().map(|s| { let d = sub(s.hi, s.lo); (d[0] * d[1] + d[1] * d[2] + d[2] * d[0]) / 3. * 0.8 }).fold(0., f64::max);
        Body { name: name.into(), shapes: Arc::new(shapes), at: Pose::new(at.point(c), at.q), v: O, w: O, mass: heft.mass, inertia: heft.inertia, friction: 0.5, bounce: 0.1, roll: 0., wide, damp: 0.02, group: 0, bonds: None, asleep: false, still: 0., gone: false, tag: 0, lo: O, hi: O }
    }

    /// One that never moves.
    pub fn fixed(name: &str, shapes: Vec<Convex>, at: Pose) -> Body { Body { mass: 0., ..Body::new(name, shapes, &Heft::NONE, at) } }

    pub fn moves(&self) -> bool { self.mass > 0. && !self.gone }

    fn boxed(&mut self) {
        let m = mat(self.at.q);
        let (mut lo, mut hi) = ([f64::MAX; 3], [f64::MIN; 3]);
        for s in self.shapes.iter() {
            let (a, b) = shape_box(s, &m, self.at.x);
            for k in 0..3 { lo[k] = lo[k].min(a[k]); hi[k] = hi[k].max(b[k]) }
        }
        (self.lo, self.hi) = (lo, hi);
    }

    /// How far it reaches from its middle, and how high and low its points now are.
    pub fn far(&self) -> f64 { self.shapes.iter().map(|s| len(s.middle) + s.reach).fold(0., f64::max) }
    pub fn high(&self) -> f64 { let m = mat(self.at.q); self.shapes.iter().flat_map(|s| s.p.iter().map(move |p| dot(m[2], *p) + s.r)).fold(f64::MIN, f64::max) + self.at.x[2] }
    pub fn low(&self) -> f64 { let m = mat(self.at.q); self.shapes.iter().flat_map(|s| s.p.iter().map(move |p| dot(m[2], *p) - s.r)).fold(f64::MAX, f64::min) + self.at.x[2] }

    pub fn energy(&self) -> f64 {
        let w = back(&mat(self.at.q), self.w);
        0.5 * self.mass * dot(self.v, self.v) + 0.5 * dot(w, on(&self.inertia, w))
    }
}

fn shape_box(s: &Convex, m: &M, x: V) -> (V, V) {
    let c = mul(add(s.lo, s.hi), 0.5);
    let h = mul(sub(s.hi, s.lo), 0.5);
    let at = add(on(m, c), x);
    let e: V = std::array::from_fn(|i| m[i][0].abs() * h[0] + m[i][1].abs() * h[1] + m[i][2].abs() * h[2]);
    (sub(at, e), add(at, e))
}

/// Free.
pub const FREE: [f64; 2] = [-1e9, 1e9];
/// Held at nothing.
pub const LOCK: [f64; 2] = [0., 0.];

#[derive(Debug, Clone, Copy)]
pub struct Drive { pub to: Q, pub hertz: f64, pub damp: f64, pub most: f64 }

#[derive(Debug, Clone, Copy)]
pub struct Motor { pub axis: usize, pub speed: f64, pub most: f64 }

/// Two bodies held to each other. `lin` and `ang` say how far the second may go and turn from the
/// first along and about each axis of the joint: nothing, some, or freely.
#[derive(Debug, Clone)]
pub struct Joint {
    pub name: String,
    pub a: usize,
    pub b: usize,
    /// Where it is and how it is turned in each body's own space.
    pub fa: Pose,
    pub fb: Pose,
    pub lin: [[f64; 2]; 3],
    pub ang: [[f64; 2]; 3],
    /// A rope instead of `lin`: how near and how far the two places may be.
    pub rope: Option<[f64; 2]>,
    /// A muscle: turned towards `to`.
    pub drive: Option<Drive>,
    pub motor: Option<Motor>,
    /// Newtons that break it.
    pub snaps: f64,
    pub on: bool,
    /// The most it was pulled with in the last step, newtons.
    pub pull: f64,
    jl: V,
    /// How hard each axis is held, and which way in the world each last was.
    ja: V,
    ways: M,
    jd: V,
    jm: f64,
    /// From the first body's middle to the second's as the step began.
    between: V,
}

impl Joint {
    /// At a place and turn in the world, as the bodies now stand.
    pub fn at(world: &World, a: usize, b: usize, frame: Pose) -> Joint {
        let (fa, fb) = (world.bodies[a].at.undo().then(&frame), world.bodies[b].at.undo().then(&frame));
        Joint { name: String::new(), a, b, fa, fb, lin: [LOCK; 3], ang: [FREE; 3], rope: None, drive: None, motor: None, snaps: f64::INFINITY, on: true, pull: 0., jl: O, ja: O, ways: ONE, jd: O, jm: 0., between: O }
    }
    pub fn ang(mut self, ang: [[f64; 2]; 3]) -> Joint { self.ang = ang; self }
    pub fn rope(mut self, near: f64, far: f64) -> Joint { self.rope = Some([near, far]); self }
}

/// Something struck something.
#[derive(Debug, Clone, PartialEq)]
pub struct Hit {
    pub t: f64,
    pub at: V,
    /// How fast they met, and how hard: newton seconds.
    pub speed: f64,
    pub push: f64,
    /// Which bodies, and which shape of each; the floor is `FLOOR`, ground the ones after it.
    pub a: usize,
    pub b: usize,
    pub sa: usize,
    pub sb: usize,
}
/// Where a hit's other side is no body: the floor, then each ground.
pub const FLOOR: usize = 1 << 30;

#[derive(Clone, Copy, Default)]
struct P {
    ra: V,
    rb: V,
    /// In the second body's own space, to know it by in the next step.
    lb: V,
    s0: f64,
    jn: f64,
    jt: [f64; 2],
    mn: f64,
    mt: [f64; 2],
    v0: f64,
    /// The most it pushed in any small step, and in all.
    top: f64,
    sum: f64,
}

#[derive(Clone)]
struct Touch {
    /// a, its shape, b, its shape; `a` may be no body.
    key: (u32, u32, u32, u32),
    n: V,
    t: [V; 2],
    p: [P; 4],
    count: usize,
    friction: f64,
    bounce: f64,
    roll: f64,
    jr: V,
    mr: f64,
    hint: Hint,
    /// How long they have touched.
    old: f64,
}

/// What a small step works on.
#[derive(Clone, Copy)]
struct Now { v: V, w: V, dx: V, dr: M, im: f64, ii: M, q: Q, fv: V, fw: V, thin: f64 }

#[derive(Clone)]
pub struct World {
    pub bodies: Vec<Body>,
    pub joints: Vec<Joint>,
    pub gravity: V,
    pub wind: V,
    pub floor: Option<f64>,
    /// How grippy and springy the floor and the ground are.
    pub floor_is: (f64, f64),
    /// Models that never move, as their own triangles, with their friction and bounce.
    pub ground: Vec<(Arc<Ground>, f64, f64)>,
    /// How high the water stands.
    pub water: Option<f64>,
    pub time: f64,
    pub dt: f64,
    pub steps: usize,
    pub hits: Vec<Hit>,
    /// Bodies that broke: which, when, and the bodies it became.
    pub broke: Vec<(usize, f64, Vec<usize>)>,
    /// Joints that gave way.
    pub snapped: Vec<(usize, f64)>,
    /// Pairs that pass through each other.
    pub apart: HashSet<(u32, u32)>,
    /// More pull on some bodies in this step only, newtons and newton metres.
    pub force: Vec<(usize, V, V)>,
    pub sleeps: bool,
    /// Sounds and sparks only from meetings at least this fast.
    pub loud: f64,
    touches: Vec<Touch>,
    now: Vec<Now>,
    last_hit: std::collections::HashMap<(usize, usize), f64>,
}

struct Soft { bias: f64, mass: f64, impulse: f64 }

fn soft(hertz: f64, damp: f64, h: f64) -> Soft {
    if hertz <= 0. { return Soft { bias: 0., mass: 1., impulse: 0. } }
    let w = std::f64::consts::TAU * hertz;
    let a1 = 2. * damp + h * w;
    let a2 = h * w * a1;
    let a3 = 1. / (1. + a2);
    Soft { bias: w / a1, mass: a2 * a3, impulse: a3 }
}

impl Default for World {
    fn default() -> World {
        World { bodies: Vec::new(), joints: Vec::new(), gravity: [0., 0., -9.81], wind: O, floor: Some(0.), floor_is: (0.6, 0.15), ground: Vec::new(), water: None, time: 0., dt: 1. / 120., steps: 4, hits: Vec::new(), broke: Vec::new(), snapped: Vec::new(), apart: HashSet::new(), force: Vec::new(), sleeps: true, loud: 0.25, touches: Vec::new(), now: Vec::new(), last_hit: Default::default() }
    }
}

impl World {
    pub fn add(&mut self, b: Body) -> usize {
        self.bodies.push(b);
        self.bodies.len() - 1
    }

    /// Two that never meet.
    pub fn pass(&mut self, a: usize, b: usize) { self.apart.insert((a.min(b) as u32, a.max(b) as u32)); }

    pub fn wake(&mut self, i: usize) { self.bodies[i].asleep = false; self.bodies[i].still = 0. }

    /// Whether everything that can move has come to rest.
    pub fn rests(&self) -> bool { self.bodies.iter().all(|b| !b.moves() || b.asleep) }

    /// Pushed at a place: newton seconds.
    pub fn kick(&mut self, i: usize, push: V, at: V) {
        let b = &mut self.bodies[i];
        if !b.moves() { return }
        b.v = mad(b.v, push, 1. / b.mass);
        let r = mat(b.at.q);
        let ii = mm(&mm(&r, &inverse(&b.inertia)), &flip(&r));
        b.w = add(b.w, on(&ii, cross(sub(at, b.at.x), push)));
        self.wake(i);
    }

    /// Everything within `reach` thrown out from a place: `speed` at its middle, less farther off.
    /// Struck where they are nearest, so they spin. What breaks, breaks where it is thrown hard.
    pub fn blast(&mut self, at: V, speed: f64, reach: f64) {
        let mut broken = Vec::new();
        for (i, b) in self.bodies.iter().enumerate() {
            if !b.moves() { continue }
            let m = mat(b.at.q);
            let how = |p: V| { let d = len(sub(p, at)); speed * (1. - d / reach).clamp(0., 1.).powf(1.5) };
            if let Some(bonds) = &b.bonds {
                let cut: Vec<bool> = bonds.held.iter().map(|h| how(add(on(&m, h.3), b.at.x)) > bonds.breaks * 0.6).collect();
                if cut.iter().any(|c| *c) { broken.push((i, cut)) }
            }
        }
        for (i, cut) in broken { self.split(i, &cut); }
        for i in 0..self.bodies.len() {
            let b = &self.bodies[i];
            if !b.moves() { continue }
            let m = mat(b.at.q);
            // Where its nearest side is, a third of the way back to its middle.
            let near = b.shapes.iter().map(|s| { let d = back(&m, sub(b.at.x, at)); add(on(&m, s.p[s.far(mul(d, -1.), 0)]), b.at.x) }).min_by(|p, q| len(sub(*p, at)).total_cmp(&len(sub(*q, at)))).unwrap_or(b.at.x);
            let p = lerp(near, b.at.x, 0.66);
            let d = sub(b.at.x, at);
            let v = speed * (1. - len(sub(near, at)).min(len(d)) / reach).clamp(0., 1.).powf(1.5);
            if v > 1e-3 {
                let way = if len(d) > 1e-6 { unit(d) } else { [0., 0., 1.] };
                let push = mul(way, v * b.mass);
                self.kick(i, push, p);
            }
        }
    }

    fn pairs(&mut self) -> Vec<(u32, u32)> {
        let dt = self.dt;
        for b in self.bodies.iter_mut().filter(|b| !b.gone) {
            b.boxed();
            let far = 0.004 + (len(b.v) * dt).min(1.);
            b.lo = b.lo.map(|x| x - far);
            b.hi = b.hi.map(|x| x + far);
        }
        let live: Vec<usize> = (0..self.bodies.len()).filter(|i| !self.bodies[*i].gone && !self.bodies[*i].shapes.is_empty()).collect();
        // Along the way they are spread the most.
        let mut mid = [(0., 0.); 3];
        for i in &live { let b = &self.bodies[*i]; if b.moves() { for (k, m) in mid.iter_mut().enumerate() { let x = b.at.x[k]; m.0 += x; m.1 += x * x } } }
        let n = live.len().max(1) as f64;
        let k = (0..3).max_by(|a, b| { let v = |k: usize| mid[k].1 / n - (mid[k].0 / n).powi(2); v(*a).total_cmp(&v(*b)) }).unwrap_or(0);
        let mut order = live;
        order.sort_by(|a, b| self.bodies[*a].lo[k].total_cmp(&self.bodies[*b].lo[k]).then(a.cmp(b)));
        let mut out = Vec::new();
        for (n, &i) in order.iter().enumerate() {
            let a = &self.bodies[i];
            for &j in &order[n + 1..] {
                let b = &self.bodies[j];
                if b.lo[k] > a.hi[k] { break }
                if (0..3).any(|x| a.lo[x] > b.hi[x] || b.lo[x] > a.hi[x]) || !(a.moves() || b.moves()) || a.group != 0 && a.group == b.group { continue }
                let key = (i.min(j) as u32, i.max(j) as u32);
                if !self.apart.contains(&key) { out.push(key) }
            }
        }
        out.sort_unstable();
        out
    }

    fn touching(&mut self) {
        let old = std::mem::take(&mut self.touches);
        let pairs = self.pairs();
        let bodies = &self.bodies;
        let dt = self.dt;
        let find = |key: (u32, u32, u32, u32)| old.binary_search_by(|t| t.key.cmp(&key)).ok().map(|i| &old[i]);
        let rots: Vec<M> = bodies.iter().map(|b| mat(b.at.q)).collect();
        let still = |i: usize| bodies[i].asleep || !bodies[i].moves();
        let near = |b: &Body, x: V| 0.003 + (len(sub(b.v, x)) + len(b.w) * 0.1) * dt * 1.2;
        // Pairs of bodies, then each body and the floor, then each and the ground.
        let mut new: Vec<Touch> = pairs.par_iter().with_min_len(16).flat_map_iter(|&(i, j)| {
            let (a, b) = (&bodies[i as usize], &bodies[j as usize]);
            let mut out = Vec::new();
            if still(i as usize) && still(j as usize) {
                let from = old.partition_point(|t| t.key < (i, 0, j, 0));
                out.extend(old[from..].iter().take_while(|t| t.key.0 == i).filter(|t| t.key.2 == j).map(kept));
                return out.into_iter();
            }
            let (ma, mb) = (&rots[i as usize], &rots[j as usize]);
            let m: M = { let t = flip(ma); mm(&t, mb) };
            let x = back(ma, sub(b.at.x, a.at.x));
            let most = near(a, b.v);
            let many = a.shapes.len() * b.shapes.len() > 1;
            let (la, ha) = if many { let mut lo = [f64::MAX; 3]; let mut hi = [f64::MIN; 3]; for s in b.shapes.iter() { let (l, h) = shape_box(s, &m, x); for k in 0..3 { lo[k] = lo[k].min(l[k]); hi[k] = hi[k].max(h[k]) } } (lo, hi) } else { (O, O) };
            for (sa, ca) in a.shapes.iter().enumerate() {
                if many && (0..3).any(|k| ca.lo[k] > ha[k] + most || ca.hi[k] < la[k] - most) { continue }
                for (sb, cb) in b.shapes.iter().enumerate() {
                    if many {
                        let c = sub(add(on(&m, cb.middle), x), ca.middle);
                        if dot(c, c) > (ca.reach + cb.reach + most).powi(2) { continue }
                        let (lo, hi) = shape_box(cb, &m, x);
                        if (0..3).any(|k| ca.lo[k] > hi[k] + most || ca.hi[k] < lo[k] - most) { continue }
                    }
                    let key = (i, sa as u32, j, sb as u32);
                    let was = find(key);
                    let mut hint = was.map_or(Hint::default(), |t| t.hint);
                    if let Some(g) = meet(ca, cb, &m, x, &mut hint, most) {
                        out.push(self::touch(key, g, Some((a, ma)), (b, mb), hint, was, ((a.friction * b.friction).sqrt(), a.bounce.max(b.bounce), a.roll.max(b.roll))));
                    }
                }
            }
            out.into_iter()
        }).collect();
        let (floor, fi, ground) = (self.floor, self.floor_is, &self.ground);
        let more: Vec<Touch> = (0..bodies.len()).into_par_iter().with_min_len(16).flat_map_iter(|j| {
            let b = &bodies[j];
            let mut out = Vec::new();
            if !b.moves() { return out.into_iter() }
            if b.asleep {
                for g in 0..=ground.len() as u32 {
                    let from = old.partition_point(|t| t.key < (FLOOR as u32 + g, 0, j as u32, 0));
                    out.extend(old[from..].iter().take_while(|t| t.key.0 == FLOOR as u32 + g && t.key.2 == j as u32).map(kept));
                }
                return out.into_iter();
            }
            let mb = &rots[j];
            let most = near(b, O);
            for (sb, cb) in b.shapes.iter().enumerate() {
                if let Some(z) = floor {
                    let key = (FLOOR as u32, 0, j as u32, sb as u32);
                    if let Some(g) = on_floor(cb, mb, sub(b.at.x, [0., 0., z]), most) {
                        let g = Meeting { points: g.points.iter().map(|p| Point { at: add(p.at, [0., 0., z]), d: p.d }).collect(), ..g };
                        out.push(self::touch(key, g, None, (b, mb), Hint::default(), find(key), ((fi.0 * b.friction).sqrt(), fi.1.max(b.bounce), b.roll)));
                    }
                }
                for (gi, (g, friction, bounce)) in ground.iter().enumerate() {
                    let (lo, hi) = shape_box(cb, mb, b.at.x);
                    if (0..3).any(|k| g.lo[k] > hi[k] + most || g.hi[k] < lo[k] - most) { continue }
                    let mut hit = Vec::new();
                    g.near(lo.map(|x| x - most), hi.map(|x| x + most), |t| hit.push(t));
                    hit.sort_unstable();
                    // Met triangles that push the same way are one flat side.
                    let mut ways: Vec<Meeting> = Vec::new();
                    for t in hit {
                        let Some(m) = meet_side(&g.tris[t], cb, mb, b.at.x, most) else { continue };
                        let Some(first) = m.points.first() else { continue };
                        if !g.meets(t, mad(first.at, m.n, -first.d * 0.5), m.n) { continue }
                        match ways.iter_mut().find(|w| dot(w.n, m.n) > 0.996) { Some(w) => w.points.extend(m.points), None => ways.push(m) }
                    }
                    for (n, mut m) in ways.into_iter().enumerate() {
                        let mut seen: Vec<Point> = Vec::new();
                        for p in m.points { if seen.iter().all(|q| len(sub(p.at, q.at)) > 1e-4) { seen.push(p) } }
                        m.points = few(seen, m.n);
                        let key = (FLOOR as u32 + 1 + gi as u32, n as u32, j as u32, sb as u32);
                        out.push(self::touch(key, m, None, (b, mb), Hint::default(), find(key), ((friction * b.friction).sqrt(), bounce.max(b.bounce), b.roll)));
                    }
                }
            }
            out.into_iter()
        }).collect();
        new.extend(more);
        new.sort_unstable_by_key(|t| t.key);
        self.touches = new;
    }

    /// What leans on what, one lot at a time, all awake or all asleep.
    fn rest(&mut self) {
        if !self.sleeps { return }
        let n = self.bodies.len();
        let mut up: Vec<usize> = (0..n).collect();
        fn root(up: &mut [usize], mut i: usize) -> usize {
            while up[i] != i { up[i] = up[up[i]]; i = up[i] }
            i
        }
        let join = |up: &mut Vec<usize>, a: usize, b: usize| {
            let (a, b) = (root(up, a), root(up, b));
            if a != b { up[a.max(b)] = a.min(b) }
        };
        for t in &self.touches {
            let (a, b) = (t.key.0 as usize, t.key.2 as usize);
            if a < n && self.bodies[a].moves() && self.bodies[b].moves() && t.p[..t.count].iter().any(|p| p.jn > 0. || p.s0 < 0.001) { join(&mut up, a, b) }
        }
        for j in self.joints.iter().filter(|j| j.on) {
            if self.bodies[j.a].moves() && self.bodies[j.b].moves() { join(&mut up, j.a, j.b) }
        }
        let mut least = vec![f64::MAX; n];
        for (i, b) in self.bodies.iter().enumerate() { if b.moves() { let r = root(&mut up, i); least[r] = least[r].min(b.still) } }
        for (i, b) in self.bodies.iter_mut().enumerate() {
            if !b.moves() { continue }
            let quiet = least[root(&mut up, i)] >= STILL_FOR;
            if quiet && !b.asleep { b.asleep = true; b.v = O; b.w = O }
            if !quiet && b.asleep { b.asleep = false; b.still = 0. }
        }
    }

    /// One step of `dt`.
    pub fn step(&mut self) {
        let breaks = self.bodies.iter().any(|b| b.bonds.is_some() && b.moves() && !b.asleep);
        // What breaks does so before it stops what it hit: the step is made again with the pieces.
        for again in 0..4 {
            let was = breaks.then(|| (self.bodies.clone(), self.joints.clone(), self.touches.iter().map(kept).collect::<Vec<_>>()));
            self.touching();
            self.rest();
            self.solve();
            let Some((bodies, joints, touches)) = was else { break };
            let cuts = if again < 3 { self.strained() } else { Vec::new() };
            if cuts.is_empty() { break }
            (self.bodies, self.joints, self.touches) = (bodies, joints, touches);
            for (i, cut) in cuts { self.split(i, &cut); }
        }
        self.heard();
        self.force.clear();
        self.time += self.dt;
        for (i, j) in self.joints.iter_mut().enumerate() {
            if j.on && j.pull > j.snaps { j.on = false; self.snapped.push((i, self.time)); let (a, b) = (j.a, j.b); self.bodies[a].still = 0.; self.bodies[b].still = 0. }
        }
    }

    fn solve(&mut self) {
        let h = self.dt / self.steps as f64;
        let ih = 1. / h;
        let mut now = std::mem::take(&mut self.now);
        now.clear();
        now.extend(self.bodies.iter().map(|b| {
            let r = mat(b.at.q);
            let on_ = b.moves() && !b.asleep;
            Now { v: if b.asleep { O } else { b.v }, w: if b.asleep { O } else { b.w }, dx: O, dr: ONE, im: if on_ { 1. / b.mass } else { 0. }, ii: if on_ { mm(&mm(&r, &inverse(&b.inertia)), &flip(&r)) } else { [[0.; 3]; 3] }, q: b.at.q, fv: O, fw: O, thin: b.damp }
        }));
        // What pulls on each through the whole step.
        for (i, b) in self.bodies.iter().enumerate() {
            let s = &mut now[i];
            if s.im == 0. { continue }
            s.fv = self.gravity;
            let mut air = 1.2;
            if let Some(z) = self.water {
                if b.lo[2] < z {
                    let r = mat(b.at.q);
                    let (mut all, mut at) = (0., O);
                    for c in b.shapes.iter() { let (v, p) = c.under(&r, b.at.x, z); all += v; at = mad(at, p, v) }
                    if all > 0. {
                        let up = mul(self.gravity, -1000. * all);
                        s.fv = mad(s.fv, up, s.im);
                        s.fw = add(s.fw, on(&s.ii, cross(sub(mul(at, 1. / all), b.at.x), up)));
                        let whole: f64 = b.shapes.iter().map(Convex::volume).sum();
                        let share = (all / whole.max(1e-12)).min(1.);
                        air = 1.2 + 998. * share;
                        s.thin += 2.5 * share;
                    }
                }
            }
            let d = sub(b.v, self.wind);
            // Half the air's weight by the square of the speed, taken off at most what there is.
            let k = 0.5 * air * 1.05 * b.wide * len(d) * s.im;
            s.fv = mad(s.fv, d, -k / (1. + k * self.dt));
        }
        for (i, f, t) in &self.force {
            let s = &mut now[*i];
            s.fv = mad(s.fv, *f, s.im);
            s.fw = add(s.fw, on(&s.ii, *t));
        }
        // Contacts made ready.
        let n = now.len();
        const NONE: Now = Now { v: O, w: O, dx: O, dr: ONE, im: 0., ii: [[0.; 3]; 3], q: STILL, fv: O, fw: O, thin: 0. };
        // The last one stands for what never moves.
        now.push(NONE);
        let live: Vec<bool> = self.touches.iter().map(|t| now[(t.key.0 as usize).min(n)].im + now[t.key.2 as usize].im > 0.).collect();
        for (t, live) in self.touches.iter_mut().zip(&live) {
            if !live { continue }
            let (a, b) = (now[(t.key.0 as usize).min(n)], now[t.key.2 as usize]);
            for p in &mut t.p[..t.count] {
                let k = |d: V| {
                    let (x, y) = (cross(p.ra, d), cross(p.rb, d));
                    let m = a.im + b.im + dot(x, on(&a.ii, x)) + dot(y, on(&b.ii, y));
                    if m > 0. { 1. / m } else { 0. }
                };
                p.mn = k(t.n);
                p.mt = [k(t.t[0]), k(t.t[1])];
                p.v0 = dot(sub(add(b.v, cross(b.w, p.rb)), add(a.v, cross(a.w, p.ra))), t.n);
                (p.top, p.sum) = (0., 0.);
            }
            let m = plus(&a.ii, &b.ii);
            t.mr = 3. / (m[0][0] + m[1][1] + m[2][2]).max(1e-300);
        }
        let mut joints = std::mem::take(&mut self.joints);
        joints.iter_mut().for_each(|j| { j.pull = 0.; if !j.on { j.jl = O; j.ja = O; j.jd = O; j.jm = 0. } });
        for j in &mut joints { j.between = sub(self.bodies[j.b].at.x, self.bodies[j.a].at.x) }
        let ready: Vec<(usize, V, V)> = joints.iter().enumerate().filter(|(_, j)| j.on && now[j.a].im + now[j.b].im > 0.).map(|(i, j)| (i, turn(now[j.a].q, j.fa.x), turn(now[j.b].q, j.fb.x))).collect();
        // As stiff as so small a step can be: a stack does not sag into itself.
        let hard = soft(0.25 * ih, 10., h);
        let stiff = soft((0.25 * ih).min(120.), 4., h);
        let backs: Vec<M> = self.bodies.iter().map(|b| if b.moves() { inverse(&b.inertia) } else { [[0.; 3]; 3] }).collect();
        let touches = &mut self.touches;
        for _ in 0..self.steps {
            for s in now.iter_mut().filter(|s| s.im > 0.) {
                s.v = mul(mad(s.v, s.fv, h), 1. / (1. + h * s.thin));
                s.w = mul(mad(s.w, s.fw, h), 1. / (1. + h * s.thin * 2.5));
            }
            // How two places give to a push, as they lie by now: a chain under weight would be driven by
            // arms a moment old.
            let ready: Vec<(usize, V, V, M)> = ready.iter().map(|&(i, ra, rb)| {
                let (a, b) = (&now[joints[i].a], &now[joints[i].b]);
                let (ra, rb) = (on(&a.dr, ra), on(&b.dr, rb));
                let give = |s: &Now, r: V| { let k = skew(r); let m = mm(&mm(&k, &s.ii), &flip(&k)); plus(&m, &[[s.im, 0., 0.], [0., s.im, 0.], [0., 0., s.im]]) };
                (i, ra, rb, inverse(&plus(&give(a, ra), &give(b, rb))))
            }).collect();
            for (i, ra, rb, _) in &ready { joints[*i].warm(&mut now, *ra, *rb) }
            for (t, l) in touches.iter_mut().zip(&live) { if *l { t.warm(&mut now, n) } }
            for (i, ra, rb, m) in &ready { joints[*i].solve(&mut now, *ra, *rb, m, h, Some(&stiff)) }
            for (t, l) in touches.iter_mut().zip(&live) { if *l { t.solve(&mut now, n, ih, Some(&hard)) } }
            for (i, (s, b)) in now.iter_mut().zip(&self.bodies).enumerate() {
                if s.im == 0. && (b.mass > 0. || dot(b.v, b.v) + dot(b.w, b.w) == 0.) { continue }
                // Faster than anything but a bullet: something has gone wrong, and stays in sight.
                let l = len(s.v);
                if l > 200. { s.v = mul(s.v, 200. / l) }
                let l = len(s.w);
                if l > 120. { s.w = mul(s.w, 120. / l) }
                s.dx = mad(s.dx, s.v, h);
                let was = mat(s.q);
                s.q = qnorm(qmul(exp(mul(s.w, h)), s.q));
                let r = mat(s.q);
                s.dr = mm(&r, &flip(&mat(b.at.q)));
                if s.im > 0. {
                    s.ii = mm(&mm(&r, &backs[i]), &flip(&r));
                    // A thing longer one way than another tumbles: what it turns with is kept as it
                    // turns, and it never gains by it.
                    let spin = on(&was, on(&b.inertia, back(&was, s.w)));
                    let w = on(&s.ii, spin);
                    let (e, f) = (dot(s.w, spin), dot(w, spin));
                    s.w = if f > e && f > 0. { mul(w, (e / f).sqrt()) } else { w };
                }
            }
            for (i, ra, rb, m) in &ready { joints[*i].solve(&mut now, *ra, *rb, m, h, None) }
            for (t, l) in touches.iter_mut().zip(&live) { if *l { t.solve(&mut now, n, ih, None) } }
        }
        // What springs back.
        for (t, l) in touches.iter_mut().zip(&live) { if *l && t.bounce > 0. { t.bounce(&mut now, n) } }
        for (i, ..) in &ready {
            let j = &mut joints[*i];
            j.pull = len(j.jl) * ih;
        }
        self.joints = joints;
        for (b, s) in self.bodies.iter_mut().zip(&now) {
            if b.gone || b.asleep { continue }
            if s.dx.iter().chain(&s.v).chain(&s.w).any(|x| !x.is_finite()) { b.v = O; b.w = O; continue }
            b.at.x = add(b.at.x, s.dx);
            b.at.q = s.q;
            if b.mass <= 0. { continue }
            (b.v, b.w) = (s.v, s.w);
            let size = b.far();
            b.still = if len(b.v) < STILL_V && len(b.w) < STILL_W.max(STILL_V / size.max(0.02) * 0.6) { b.still + self.dt } else { 0. };
        }
        self.now = now;
    }

    /// The bonds each breakable body's hits are too much for.
    fn strained(&self) -> Vec<(usize, Vec<bool>)> {
        let mut out = Vec::new();
        for (i, b) in self.bodies.iter().enumerate() {
            let Some(bonds) = b.bonds.as_ref().filter(|_| b.moves()) else { continue };
            let (mut work, mut at) = (0., O);
            for t in &self.touches {
                if t.key.0 as usize != i && t.key.2 as usize != i { continue }
                for p in &t.p[..t.count] {
                    let e = 0.5 * p.sum * (-p.v0).max(0.);
                    if p.v0 > -0.35 * bonds.breaks { continue }
                    work += e;
                    at = mad(at, if t.key.2 as usize == i { p.lb } else { back(&mat(b.at.q), p.ra) }, e);
                }
            }
            let need = 0.5 * b.mass * bonds.breaks * bonds.breaks;
            if work <= 0.02 * need { continue }
            let at = mul(at, 1. / work);
            let area: f64 = bonds.held.iter().map(|h| h.2).sum();
            // Nearest first, until the work is spent.
            let mut order: Vec<usize> = (0..bonds.held.len()).collect();
            order.sort_by(|a, b| len(sub(bonds.held[*a].3, at)).total_cmp(&len(sub(bonds.held[*b].3, at))).then(a.cmp(b)));
            let mut left = work / need * area;
            let mut cut = vec![false; bonds.held.len()];
            for k in order { left -= bonds.held[k].2; if left < 0. { break } cut[k] = true }
            if cut.iter().any(|c| *c) { out.push((i, cut)) }
        }
        out
    }

    /// A body whose cut bonds leave it in more than one lot becomes that many; whichever, the cut
    /// ones are gone.
    pub fn split(&mut self, i: usize, cut: &[bool]) -> Vec<usize> {
        let Some(bonds) = self.bodies[i].bonds.clone() else { return Vec::new() };
        let n = bonds.own.len();
        let mut up: Vec<usize> = (0..n).collect();
        fn root(up: &[usize], mut i: usize) -> usize { while up[i] != i { i = up[i] } i }
        for (h, c) in bonds.held.iter().zip(cut) {
            if *c { continue }
            let (a, b) = (root(&up, h.0 as usize), root(&up, h.1 as usize));
            up[a.max(b)] = a.min(b);
        }
        let kept_: Vec<_> = bonds.held.iter().zip(cut).filter(|(_, c)| !**c).map(|(h, _)| *h).collect();
        let used: BTreeSet<usize> = bonds.piece.iter().map(|p| root(&up, *p as usize)).collect();
        if used.len() < 2 {
            self.bodies[i].bonds = Some(Arc::new(Bonds { held: kept_, ..(*bonds).clone() }));
            return Vec::new();
        }
        let old = self.bodies[i].clone();
        let mut made = Vec::new();
        for r in used {
            let mine: Vec<usize> = (0..bonds.piece.len()).filter(|s| root(&up, bonds.piece[*s] as usize) == r).collect();
            let heft = (0..n).filter(|p| root(&up, *p) == r).fold(Heft::NONE, |h, p| h.with(&bonds.own[p]));
            let mut b = Body::new(&old.name, mine.iter().map(|s| old.shapes[*s].clone()).collect(), &heft, old.at);
            let arm = sub(b.at.x, old.at.x);
            (b.v, b.w) = (add(old.v, cross(old.w, arm)), old.w);
            (b.friction, b.bounce, b.roll, b.damp, b.group) = (old.friction, old.bounce, old.roll, old.damp, old.group);
            b.tag = old.tag;
            let shift = |h: &(u32, u32, f64, V)| (h.0, h.1, h.2, sub(h.3, heft.at));
            let held: Vec<_> = kept_.iter().filter(|h| root(&up, h.0 as usize) == r).map(shift).collect();
            // Its pieces keep their numbers, so whoever draws them knows which is which.
            let own = bonds.own.iter().map(|o| Heft { at: sub(o.at, heft.at), ..*o }).collect();
            b.bonds = Some(Arc::new(Bonds { piece: mine.iter().map(|s| bonds.piece[*s]).collect(), own, held, breaks: bonds.breaks }));
            made.push(self.add(b));
        }
        self.bodies[i].gone = true;
        for t in &self.touches { if t.key.2 as usize == i || t.key.0 as usize == i { for k in [t.key.0 as usize, t.key.2 as usize] { if k < self.bodies.len() { self.bodies[k].asleep = false; self.bodies[k].still = 0. } } } }
        self.touches.retain(|t| t.key.0 as usize != i && t.key.2 as usize != i);
        // What it hung on goes with the lot nearest.
        for j in &mut self.joints {
            for (body, f) in [(&mut j.a, &mut j.fa), (&mut j.b, &mut j.fb)] {
                if *body != i { continue }
                let p = old.at.point(f.x);
                let best = made.iter().copied().min_by(|a, b| { let d = |k: usize| len(sub(self.bodies[k].at.x, p)); d(*a).total_cmp(&d(*b)) }).unwrap_or(i);
                let world = old.at.then(f);
                *f = self.bodies[best].at.undo().then(&world);
                *body = best;
            }
        }
        self.broke.push((i, self.time, made.clone()));
        made
    }

    /// Meetings that began in this step, or struck again.
    fn heard(&mut self) {
        let mut met: std::collections::BTreeMap<(usize, usize), Hit> = Default::default();
        for t in &self.touches {
            let (mut push, mut speed, mut at) = (0., 0f64, O);
            for p in &t.p[..t.count] {
                push += p.sum;
                if p.sum > 0. { speed = speed.max(-p.v0) }
                at = mad(at, add(self.bodies[t.key.2 as usize].at.x, p.rb), p.sum);
            }
            if push <= 0. || speed < self.loud { continue }
            let (a, b) = (t.key.0 as usize, t.key.2 as usize);
            let e = met.entry((a, b)).or_insert(Hit { t: self.time, at: O, speed: 0., push: 0., a, b, sa: t.key.1 as usize, sb: t.key.3 as usize });
            e.at = add(e.at, at);
            e.push += push;
            if speed > e.speed { (e.speed, e.sa, e.sb) = (speed, t.key.1 as usize, t.key.3 as usize) }
        }
        for (k, mut h) in met {
            h.at = mul(h.at, 1. / h.push);
            // A thing that rattles is one sound.
            let last = self.last_hit.get(&k).copied().unwrap_or(-1.);
            if h.t - last < 0.08 { continue }
            self.last_hit.insert(k, h.t);
            self.hits.push(h);
        }
    }

    /// Run until everything rests, or for `most` seconds.
    pub fn settle(&mut self, most: f64) -> bool {
        let n = (most / self.dt).ceil() as usize;
        for _ in 0..n {
            self.step();
            if self.rests() { return true }
        }
        false
    }

    /// How deep anything is into anything else at worst.
    pub fn deepest(&self) -> f64 {
        self.touches.iter().flat_map(|t| &t.p[..t.count]).map(|p| -(p.s0 + SKIN)).fold(0., f64::max)
    }

    /// The bodies that touch: which, which, and where, `FLOOR` and up for what is none.
    pub fn leaning(&self) -> impl Iterator<Item = (usize, usize, V)> + '_ {
        self.touches.iter().filter(|t| t.p[..t.count].iter().any(|p| p.jn > 0.)).map(|t| (t.key.0 as usize, t.key.2 as usize, add(self.bodies[t.key.2 as usize].at.x, t.p[0].rb)))
    }
}

fn kept(t: &Touch) -> Touch { Touch { ..*t } }

/// A piece over the floor at nothing.
fn on_floor(c: &Convex, m: &M, x: V, most: f64) -> Option<Meeting> {
    let mid = add(on(m, c.middle), x);
    if mid[2] - c.reach > most { return None }
    let mut p: Vec<Point> = Vec::new();
    for q in &c.p {
        let z = dot(m[2], *q) + x[2] - c.r;
        if z < most { let w = add(on(m, *q), x); p.push(Point { at: [w[0], w[1], z * 0.5], d: z }) }
    }
    (!p.is_empty()).then(|| Meeting { n: [0., 0., 1.], points: few(p, [0., 0., 1.]) })
}

fn touch(key: (u32, u32, u32, u32), g: Meeting, a: Option<(&Body, &M)>, b: (&Body, &M), hint: Hint, was: Option<&Touch>, stuff: (f64, f64, f64)) -> Touch {
    let world = |v: V| a.map_or(v, |(_, m)| on(m, v));
    let place = |p: V| a.map_or(p, |(b, m)| add(on(m, p), b.at.x));
    let n = world(g.n);
    let t0 = aside(n);
    let t = [t0, cross(n, t0)];
    let mut out = Touch { key, n, t, p: [P::default(); 4], count: g.points.len().min(4), friction: stuff.0, bounce: stuff.1, roll: stuff.2, jr: O, mr: 0., hint, old: was.map_or(0., |w| w.old + 1.) };
    let near = b.0.shapes[key.3 as usize].reach * 0.04 + 0.002;
    let mut taken = [false; 4];
    for (i, q) in g.points.iter().take(4).enumerate() {
        let at = place(q.at);
        let (ra, rb) = (a.map_or(at, |(b, _)| sub(at, b.at.x)), sub(at, b.0.at.x));
        let p = &mut out.p[i];
        *p = P { ra, rb, lb: back(b.1, rb), s0: q.d - SKIN, ..P::default() };
        // What held it in the last step holds it from the start of this one.
        if let Some(w) = was.filter(|w| dot(w.n, n) > 0.9) {
            let best = (0..w.count).filter(|k| !taken[*k]).map(|k| (k, len(sub(w.p[k].lb, p.lb)))).filter(|(_, d)| *d < near).min_by(|a, b| a.1.total_cmp(&b.1));
            if let Some((k, _)) = best {
                taken[k] = true;
                p.jn = w.p[k].jn;
                let f = add(mul(w.t[0], w.p[k].jt[0]), mul(w.t[1], w.p[k].jt[1]));
                p.jt = [dot(f, t[0]), dot(f, t[1])];
            }
        }
    }
    if let Some(w) = was { out.jr = w.jr }
    out
}

/// Two of a list at once, `a` before `b` or after.
#[inline(always)]
fn push(now: &mut [Now], a: usize, b: usize, ra: V, rb: V, j: V) {
    let s = &mut now[a];
    if s.im > 0. {
        s.v = mad(s.v, j, -s.im);
        s.w = sub(s.w, on(&s.ii, cross(ra, j)));
    }
    let s = &mut now[b];
    if s.im > 0. {
        s.v = mad(s.v, j, s.im);
        s.w = add(s.w, on(&s.ii, cross(rb, j)));
    }
}

#[inline(always)]
fn spin(now: &mut [Now], a: usize, b: usize, j: V) {
    let s = &mut now[a];
    s.w = sub(s.w, on(&s.ii, j));
    let s = &mut now[b];
    s.w = add(s.w, on(&s.ii, j));
}

#[inline(always)]
fn speed(now: &[Now], a: usize, b: usize, ra: V, rb: V) -> V {
    let (a, b) = (&now[a], &now[b]);
    sub(add(b.v, cross(b.w, rb)), add(a.v, cross(a.w, ra)))
}

impl Touch {
    fn warm(&self, now: &mut [Now], n: usize) {
        let (a, b) = ((self.key.0 as usize).min(n), self.key.2 as usize);
        for p in &self.p[..self.count] {
            let j = add(mul(self.n, p.jn), add(mul(self.t[0], p.jt[0]), mul(self.t[1], p.jt[1])));
            push(now, a, b, p.ra, p.rb, j);
        }
        if self.roll > 0. { spin(now, a, b, self.jr) }
    }

    fn solve(&mut self, now: &mut [Now], n: usize, ih: f64, soft: Option<&Soft>) {
        let (a, b) = ((self.key.0 as usize).min(n), self.key.2 as usize);
        // What keeps things out of each other has the last word; but what has only just met is held
        // off first, or it would slide a moment without grip.
        if soft.is_some() {
            self.hold(now, a, b, ih, soft);
            self.grip(now, a, b);
        } else {
            self.grip(now, a, b);
            self.hold(now, a, b, ih, soft);
        }
    }

    fn grip(&mut self, now: &mut [Now], a: usize, b: usize) {
        let mut all = 0.;
        for p in &mut self.p[..self.count] {
            all += p.jn;
            let v = speed(now, a, b, p.ra, p.rb);
            let was = p.jt;
            let mut j = [was[0] - p.mt[0] * dot(v, self.t[0]), was[1] - p.mt[1] * dot(v, self.t[1])];
            let (most, l) = (self.friction * p.jn, j[0].hypot(j[1]));
            if l > most { let k = if l > 0. { most / l } else { 0. }; j = [j[0] * k, j[1] * k] }
            p.jt = j;
            push(now, a, b, p.ra, p.rb, add(mul(self.t[0], j[0] - was[0]), mul(self.t[1], j[1] - was[1])));
        }
        if self.roll > 0. {
            let w = sub(now[b].w, now[a].w);
            let was = self.jr;
            let mut j = mad(was, w, -self.mr);
            let (most, l) = (self.roll * all, len(j));
            if l > most { j = mul(j, if l > 0. { most / l } else { 0. }) }
            self.jr = j;
            spin(now, a, b, sub(j, was));
        }
    }

    fn hold(&mut self, now: &mut [Now], a: usize, b: usize, ih: f64, soft: Option<&Soft>) {
        let (dxa, dra) = (now[a].dx, now[a].dr);
        let (dxb, drb) = (now[b].dx, now[b].dr);
        for p in &mut self.p[..self.count] {
            let gone = sub(add(dxb, sub(on(&drb, p.rb), p.rb)), add(dxa, sub(on(&dra, p.ra), p.ra)));
            let s = p.s0 + dot(gone, self.n);
            let (bias, mass, impulse) = if s > 0. { (s * ih, 1., 0.) } else if let Some(k) = soft { ((k.bias * s).max(-1.5), k.mass, k.impulse) } else { (0., 1., 0.) };
            let vn = dot(speed(now, a, b, p.ra, p.rb), self.n);
            let was = p.jn;
            p.jn = (was - p.mn * mass * (vn + bias) - impulse * was).max(0.);
            p.top = p.top.max(p.jn);
            if soft.is_none() { p.sum += p.jn }
            push(now, a, b, p.ra, p.rb, mul(self.n, p.jn - was));
        }
    }

    fn bounce(&mut self, now: &mut [Now], n: usize) {
        let (a, b) = ((self.key.0 as usize).min(n), self.key.2 as usize);
        for p in &mut self.p[..self.count] {
            // Slower than this it only settles.
            if p.v0 > -0.5 || p.top <= 0. { continue }
            let vn = dot(speed(now, a, b, p.ra, p.rb), self.n);
            let was = p.jn;
            p.jn = (was - p.mn * (vn + self.bounce * p.v0)).max(0.);
            p.sum += (p.jn - was).max(0.);
            push(now, a, b, p.ra, p.rb, mul(self.n, p.jn - was));
        }
    }
}

/// How the turn `exp(v)` grows with a small turn on top of it: rows of the inverse of the left
/// Jacobian, each the way a number of `v` changes.
fn grows(v: V) -> M {
    let l = len(v);
    let c = if l < 1e-3 { 1. / 12. } else { 1. / (l * l) - 1. / (2. * l * (l / 2.).tan()) };
    let k = skew(v);
    let kk = mm(&k, &k);
    std::array::from_fn(|i| std::array::from_fn(|j| ONE[i][j] - 0.5 * k[i][j] + c * kk[i][j]))
}

impl Joint {
    fn warm(&mut self, now: &mut [Now], ra: V, rb: V) {
        push(now, self.a, self.b, ra, rb, self.jl);
        spin(now, self.a, self.b, add(back(&self.ways, self.ja), self.jd));
    }

    fn solve(&mut self, now: &mut [Now], ra: V, rb: V, give: &M, h: f64, k: Option<&Soft>) {
        let (a, b) = (self.a, self.b);
        let ih = 1. / h;
        let free = |r: &[f64; 2]| r[0] <= -1e8 && r[1] >= 1e8;
        let turns = self.drive.is_some() || self.motor.is_some() || self.ang.iter().any(|r| !free(r));
        if turns {
            let (qa, qb) = (qmul(now[a].q, self.fa.q), qmul(now[b].q, self.fb.q));
            let rel = qmul(qinv(qa), qb);
            let v = log(rel);
            let frame = mat(qa);
            let ii = plus(&now[a].ii, &now[b].ii);
            if let Some(d) = self.drive {
                // Towards its pose as a spring would, with no more than its strength.
                let s = soft(d.hertz, d.damp, h);
                let e = on(&frame, log(qmul(rel, qinv(d.to))));
                let w = sub(now[b].w, now[a].w);
                let was = self.jd;
                let want = solve(&ii, add(w, mul(e, s.bias)));
                let mut j = sub(mul(was, 1. - s.impulse), mul(want, s.mass));
                let (l, most) = (len(j), d.most * h);
                if l > most { j = mul(j, most / l) }
                self.jd = j;
                spin(now, a, b, sub(j, was));
            }
            if let Some(m) = self.motor {
                let u = on(&frame, { let mut e = O; e[m.axis] = 1.; e });
                let w = dot(sub(now[b].w, now[a].w), u);
                let was = self.jm;
                self.jm = (was - (w - m.speed) / dot(u, on(&ii, u)).max(1e-300)).clamp(-m.most * h, m.most * h);
                spin(now, a, b, mul(u, self.jm - was));
            }
            if self.ang.iter().any(|r| !free(r)) {
                let rows = grows(v);
                for x in 0..3 {
                    let [lo, hi] = self.ang[x];
                    let u = on(&frame, rows[x]);
                    if free(&[lo, hi]) { continue }
                    let was = self.ja[x];
                    let m = dot(u, on(&ii, u));
                    if m <= 0. { continue }
                    let w = dot(sub(now[b].w, now[a].w), u);
                    let both = hi - lo < 1e-9;
                    let low = both || v[x] - lo < hi - v[x];
                    // How far inside its limit it still is; below zero, past it.
                    let (c, sign) = if low { (v[x] - lo, 1.) } else { (hi - v[x], -1.) };
                    let (bias, mass, impulse) = if !both && c > 0. { (c * ih, 1., 0.) } else if let Some(k) = k { (if both { k.bias * c } else { (k.bias * c).max(-4.) }, k.mass, k.impulse) } else { (0., 1., 0.) };
                    let own = was * sign;
                    let mut j = own - mass * (w * sign + bias) / m - impulse * own;
                    if !both { j = j.max(0.) }
                    (self.ja[x], self.ways[x]) = (j * sign, u);
                    spin(now, a, b, mul(u, j * sign - was));
                }
            }
        }
        // From the first place to the second.
        let far = add(sub(rb, ra), add(sub(now[b].dx, now[a].dx), self.between));
        let locked = self.lin.iter().all(|r| *r == LOCK) && self.rope.is_none();
        if locked {
            let v = speed(now, a, b, ra, rb);
            let (bias, mass, impulse) = k.map_or((0., 1., 0.), |k| (k.bias, k.mass, k.impulse));
            let j = sub(mul(on(give, mad(v, far, bias)), -mass), mul(self.jl, impulse));
            self.jl = add(self.jl, j);
            push(now, a, b, ra, rb, j);
            return;
        }
        let row = |now: &mut [Now], u: V, c: f64, sign: f64, both: bool, own: f64| -> f64 {
            let v = dot(speed(now, a, b, ra, rb), u) * sign;
            let (x, y) = (cross(ra, u), cross(rb, u));
            let m = now[a].im + now[b].im + dot(x, on(&now[a].ii, x)) + dot(y, on(&now[b].ii, y));
            if m <= 0. { return own }
            let (bias, mass, impulse) = if !both && c > 0. { (c * ih, 1., 0.) } else if let Some(k) = k { (k.bias * c, k.mass, k.impulse) } else { (0., 1., 0.) };
            let was = own * sign;
            let mut j = was - mass * (v + bias) / m - impulse * was;
            if !both { j = j.max(0.) }
            push(now, a, b, ra, rb, mul(u, (j - was) * sign));
            j * sign
        };
        if let Some([near, most]) = self.rope {
            let l = len(far);
            let u = if l > 1e-9 { mul(far, 1. / l) } else { [0., 0., 1.] };
            let own = dot(self.jl, u);
            let both = most - near < 1e-9;
            let j = if both { row(now, u, l - near, 1., true, own) } else if l - near < most - l && near > 0. { row(now, u, l - near, 1., false, own.max(0.)) } else { row(now, u, most - l, -1., false, own.min(0.)) };
            let j = mul(u, j);
            // What was along another way is let go.
            push(now, a, b, ra, rb, sub(mul(u, own), self.jl));
            self.jl = j;
            return;
        }
        let frame = mat(qmul(now[a].q, self.fa.q));
        let mut held = O;
        for x in 0..3 {
            let [lo, hi] = self.lin[x];
            if free(&[lo, hi]) { continue }
            let u = on(&frame, { let mut e = O; e[x] = 1.; e });
            let p = dot(far, u);
            let own = dot(self.jl, u);
            let both = hi - lo < 1e-9;
            let j = if both || p - lo < hi - p { row(now, u, p - lo, 1., both, if both { own } else { own.max(0.) }) } else { row(now, u, hi - p, -1., false, own.min(0.)) };
            held = mad(held, u, j);
        }
        self.jl = held;
    }
}
