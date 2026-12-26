//! A hand that closes on a thing. What the thing is like where it is taken says how: a handle is
//! wrapped, a pen held by three fingers, a plate pinched, a ball spread over, a wall leant on. The
//! thing is laid in the palm (or the palm on it), then each joint of each finger bends until its
//! own skin meets the surface, the ones beyond it going on; the thumb is led round the other way.
//! It is the skin that touches, so what is said of gaps and sinking is what a camera sees.

use super::hand::{held_in, ready, Digits, Hand, Side, DIGITS, LEAST, MOST};
use super::math::{axis, between, inv, norm, qmul, turn, Trs, Q, STILL};
use crate::cloth::hit::Wall;
use rayon::prelude::*;
use relay_mesh::math::{add, cross, dot, len, lerp, mul, sub, unit, V3};
use relay_mesh::bvh::Bvh;
use relay_mesh::Mesh;

#[derive(Debug, Clone, Copy, PartialEq, Eq, serde::Serialize)]
#[serde(rename_all = "lowercase")]
pub enum Kind {
    /// All fingers round a handle, the thumb over them.
    Power,
    /// The same with the first finger straight along it: a trigger, a blade's flat.
    Pistol,
    /// Fingers bent under a handle that hangs, the thumb loose.
    Hook,
    /// Between the pads of thumb and fingers: a plate, a key, a book.
    Pinch,
    /// Thumb and two fingers: a pen, a small ball.
    Tripod,
    /// Spread over something round.
    Ball,
    /// The whole hand laid on it.
    Flat,
}

pub const KINDS: [(&str, Kind); 7] = [("power", Kind::Power), ("pistol", Kind::Pistol), ("hook", Kind::Hook), ("pinch", Kind::Pinch), ("tripod", Kind::Tripod), ("ball", Kind::Ball), ("flat", Kind::Flat)];

pub fn kind(name: &str) -> Option<Kind> {
    KINDS.iter().find(|k| k.0 == name).map(|k| k.1)
}

/// Something to take hold of, in whatever space it is told in.
pub struct Thing {
    wall: Wall,
    tree: Bvh,
    /// Its corners.
    pub dots: Vec<V3>,
    pub lo: V3,
    pub hi: V3,
}

impl Thing {
    pub fn new(m: &Mesh) -> Option<Thing> {
        let (lo, hi) = m.bounds()?;
        let m = m.triangulate();
        Some(Thing { wall: Wall::new(&m), tree: Bvh::of(&m), dots: m.positions.to_vec(), lo, hi })
    }

    /// How far a point is over its surface, below zero inside it; none past `most`.
    pub fn far(&self, p: V3, most: f32) -> Option<f32> {
        if (0..3).any(|k| p[k] < self.lo[k] - most || p[k] > self.hi[k] + most) { return None }
        let d = self.wall.look(p.map(f64::from), most)?.0 as f32;
        // Off the edge of a sliver the side is a matter of rounding: what is said to be deep is asked again.
        if d < -0.0015 && !self.holds(p) { return Some(-d) }
        // And so is what is said to be clear of it, where it could be in it: a fingertip went into a handle by such an edge.
        if d > 0.0015 && self.wall.closed && (0..3).all(|k| p[k] > self.lo[k] && p[k] < self.hi[k]) && self.holds(p) { return Some(-d) }
        Some(d)
    }

    /// Whether a point is inside: what it first sees, most ways it looks, is a back.
    fn holds(&self, p: V3) -> bool {
        let sees = |d: V3| self.tree.ray(p, d, 1e4).is_some_and(|h| { let [a, b, c] = self.tree.triangles()[h.tri as usize]; dot(cross(sub(b, a), sub(c, a)), d) > 0. });
        [[0.36, 0.48, 0.8], [-0.8, 0.36, -0.48], [0.48, -0.8, 0.36]].into_iter().filter(|d| sees(*d)).count() > 1
    }

    pub fn middle(&self) -> V3 { lerp(self.lo, self.hi, 0.5) }

    fn near(&self, p: V3) -> V3 {
        self.wall.look(p.map(f64::from), 1e3).map_or(p, |x| x.1.map(|x| x as f32))
    }

    /// Points spread over what of its surface is so near a place, each with how much it stands for.
    fn cloud(&self, at: V3, r: f32) -> Vec<(V3, f32)> {
        let fine = r / 7.;
        let mut out = Vec::new();
        let mut todo: Vec<([V3; 3], u8)> = self.tree.triangles().iter().map(|t| (*t, 0)).collect();
        while let Some((t, deep)) = todo.pop() {
            let off = |k: usize| { let (a, b) = (t[0][k].min(t[1][k]).min(t[2][k]), t[0][k].max(t[1][k]).max(t[2][k])); (a - at[k]).max(at[k] - b).max(0.) };
            if off(0) * off(0) + off(1) * off(1) + off(2) * off(2) > r * r { continue }
            let l = [0, 1, 2].map(|i| len(sub(t[(i + 1) % 3], t[i])));
            let i = if l[0] >= l[1] && l[0] >= l[2] { 0 } else if l[1] >= l[2] { 1 } else { 2 };
            if l[i] > fine && deep < 40 && out.len() < 40_000 {
                let (a, b, c) = (t[i], t[(i + 1) % 3], t[(i + 2) % 3]);
                let m = lerp(a, b, 0.5);
                todo.extend([([a, m, c], deep + 1), ([m, b, c], deep + 1)]);
                continue;
            }
            let c = mul(add(add(t[0], t[1]), t[2]), 1. / 3.);
            if len(sub(c, at)) <= r { out.push((c, len(cross(sub(t[1], t[0]), sub(t[2], t[0]))) / 2.)) }
        }
        out
    }
}

/// What a thing is like where it is taken: its middle there, the way it is longest, across that the
/// wider and the thinner way, and half its size along each.
#[derive(Debug, Clone, Copy)]
pub struct Shape {
    pub at: V3,
    pub ways: [V3; 3],
    pub half: [f32; 3],
    /// The whole of it is in a hand's reach.
    pub whole: bool,
    /// Half the length of all of it, along the longest way, and how far it goes on from here back and ahead.
    pub long: f32,
    pub ends: [f32; 2],
}

impl Shape {
    pub fn moved(&self, by: &Trs) -> Shape { Shape { at: by.point(self.at), ways: self.ways.map(|w| turn(by.r, w)), ..*self } }
}

/// The three ways a cloud of points is spread, most first.
fn spread(p: &[(V3, f32)]) -> (V3, [V3; 3]) {
    let all = p.iter().map(|q| q.1).sum::<f32>().max(1e-12);
    let mid = mul(p.iter().fold([0.; 3], |s, q| add(s, mul(q.0, q.1))), 1. / all);
    let mut m = [[0f64; 3]; 3];
    for (q, w) in p { let d = sub(*q, mid); for (r, row) in m.iter_mut().enumerate() { for (c, x) in row.iter_mut().enumerate() { *x += (d[r] * d[c] * w / all) as f64 } } }
    // Jacobi's turns: three by three needs a handful.
    let mut v = [[1f64, 0., 0.], [0., 1., 0.], [0., 0., 1.]];
    for _ in 0..24 {
        for (i, j) in [(0, 1), (0, 2), (1, 2)] {
            if m[i][j].abs() < 1e-18 { continue }
            let t = 0.5 * (2. * m[i][j]).atan2(m[i][i] - m[j][j]);
            let (s, c) = t.sin_cos();
            for row in &mut m { let (a, b) = (row[i], row[j]); row[i] = c * a + s * b; row[j] = c * b - s * a; }
            for k in 0..3 { let (a, b) = (m[i][k], m[j][k]); m[i][k] = c * a + s * b; m[j][k] = c * b - s * a; }
            for row in &mut v { let (a, b) = (row[i], row[j]); row[i] = c * a + s * b; row[j] = c * b - s * a; }
        }
    }
    let mut o = [0usize, 1, 2];
    o.sort_by(|a, b| m[*b][*b].total_cmp(&m[*a][*a]));
    (mid, o.map(|k| unit([v[0][k] as f32, v[1][k] as f32, v[2][k] as f32])))
}

/// How far points go each way along `w` from `at`, but for the last few.
fn extent(p: impl Iterator<Item = V3>, at: V3, w: V3) -> [f32; 2] {
    let mut d: Vec<f32> = p.map(|q| dot(sub(q, at), w)).collect();
    d.sort_unstable_by(f32::total_cmp);
    let n = d.len().max(1);
    [d.get(n / 80).copied().unwrap_or(0.), d.get(n - 1 - n / 80).copied().unwrap_or(0.)]
}

/// `near`: where it is taken, about. `k`: how large the hand is. `told`: the way of the handle.
pub fn shape(t: &Thing, near: V3, k: f32, told: Option<V3>) -> Shape {
    let size = mul(sub(t.hi, t.lo), 0.5);
    let whole = len(size) < 0.115 * k;
    let round = 0.052 * k;
    let mut at = near;
    let cloud;
    if whole {
        cloud = t.cloud(t.middle(), len(size) * 1.05);
        at = t.middle();
    } else {
        // A place beside it is taken for the nearest of it.
        if t.far(at, 0.6 * k).is_none_or(|d| d > round * 0.6 || d < -round) { at = t.near(at) }
        let mut own = t.cloud(at, round * 1.4);
        for r in [1.4f32, 1.2, 1., 1.] {
            let next = t.cloud(at, round * r);
            if next.len() < 8 { break }
            own = next;
            let (mid, ways) = spread(&own);
            // To the middle of it there, but not along it.
            let d = sub(mid, at);
            let along = told.map_or(ways[0], unit);
            at = add(at, sub(d, mul(along, dot(d, along))));
        }
        cloud = own;
    }
    let (_, mut ways) = spread(&cloud);
    let points = || cloud.iter().map(|c| c.0);
    let wide = |at: V3, w: V3| { let e = extent(points(), at, w); e[1] - e[0] };
    if let Some(a) = told {
        let a = unit(a);
        let b = ways.iter().copied().map(|w| sub(w, mul(a, dot(w, a)))).max_by(|x, y| len(*x).total_cmp(&len(*y))).unwrap_or([1., 0., 0.]);
        ways = [a, unit(b), unit(cross(a, unit(b)))];
        if wide(at, ways[1]) < wide(at, ways[2]) { ways = [ways[0], ways[2], mul(ways[1], -1.)] }
    } else if whole {
        // Round things have no ways of their own: the longest first.
        ways.sort_by(|a, b| wide(at, *b).total_cmp(&wide(at, *a)));
    }
    let ends = ways.map(|w| extent(points(), at, w));
    // The middle of its breadth and its depth, not of its points.
    for i in if whole { 0..3 } else { 1..3 } { at = add(at, mul(ways[i], (ends[i][0] + ends[i][1]) / 2.)) }
    let mut half = ends.map(|e| ((e[1] - e[0]) / 2.).max(1e-4));
    // Only the skin of something large was seen: it goes on inside, past any hand.
    if !whole && [1f32, -1.].iter().any(|s| t.far(add(at, mul(ways[2], s * (half[2] + 0.03 * k))), 0.01 * k).is_none_or(|d| d < 0.) && t.far(add(at, mul(ways[2], s * (half[2] + 0.03 * k))), 1.).is_some_and(|d| d < 0.)) { half[2] = half[2].max(0.1 * k) }
    // To its very ends: a blade of a few points by a finely wound handle is long all the same.
    let all = t.dots.iter().map(|q| dot(sub(*q, at), ways[0])).fold([f32::MAX, f32::MIN], |e, d| [e[0].min(d), e[1].max(d)]);
    Shape { at, ways, half, whole, long: (all[1] - all[0]) / 2., ends: [-all[0], all[1]] }
}

/// How such a thing is held.
pub fn suits(s: &Shape, k: f32) -> Kind {
    let [a, b, c] = s.half.map(|x| x / k);
    if s.whole && a < 0.017 { return Kind::Pinch }
    if s.whole && c > 0.7 * a { return if a < 0.028 { Kind::Tripod } else if a < 0.075 { Kind::Ball } else { Kind::Flat } }
    // A sheet or a plate, by its edge.
    if c < 0.014 && b > 0.02 || c < 0.034 && b > 2.2 * c { return Kind::Pinch }
    if b < 0.0065 && s.long / k < 0.12 { return Kind::Tripod }
    if b.max(c) < 0.048 { return Kind::Power }
    if c < 0.032 { return Kind::Pinch }
    if c < 0.046 && s.whole { return Kind::Ball }
    Kind::Flat
}

/// Where a thing is in a hand: from its own space to the hand's, at rest, from the wrist.
pub type Held = Trs;

/// A grip worked out.
#[derive(Debug, Clone)]
pub struct Grip {
    pub kind: Kind,
    pub digits: Digits,
    /// As far open as it is just before it closes.
    pub open: Digits,
    pub held: Held,
    pub shape: Shape,
    /// For each digit that is to touch: how far its nearest skin is off, and how deep any of it is in, in metres.
    pub off: [Option<[f32; 2]>; 5],
}

pub struct Ask<'a> {
    pub kind: Option<Kind>,
    pub at: V3,
    pub axis: Option<V3>,
    /// Turned round the handle by so many degrees, from how it would be.
    pub roll: f32,
    /// Held the other way round: the thumb toward the other end.
    pub flip: bool,
    /// The way of it that goes out by the thumb; its longer end when left out.
    pub up: Option<V3>,
    /// Where the thing is now, from the wrist: how it is meant to be turned.
    pub now: Held,
    /// It is laid in the palm; else it stays just where it is and the fingers do what they can.
    pub seat: bool,
    /// The front of a trigger, for the first finger: its barrel then goes on straight ahead of the hand, and `up` stays up.
    pub trigger: Option<V3>,
    /// Which way of it the palm looks; `axis` then goes out by the thumb just as told.
    pub palm: Option<V3>,
    /// Where on it the pad of the thumb lies, the thumb along it and not round it.
    pub thumb: Option<V3>,
    /// Another hand that is on it already, in this hand's space once it is held.
    pub other: Option<&'a dyn Fn(&Held) -> Side>,
}

/// How deep skin gives where it presses.
const GIVES: f32 = 0.0005;

/// Whether what is pinched is broad: a plate, a book, held by all the fingers' length.
fn slab(s: &Shape, k: f32) -> bool { s.half[1] > 0.02 * k }

/// How far out along the palm, in its lengths, the middle of what lies on it is: over the roots of the fingers.
const FAR: f32 = 0.95;

/// Whether it lies on the hand from above, as a gun's fore end does, and is not clasped in the palm: the fingers then come up
/// its far side side by side, and the thumb up its near one.
fn laid(kind: Kind, ask: &Ask) -> bool {
    kind == Kind::Power && ask.up.zip(ask.palm).is_some_and(|(u, p)| dot(unit(u), unit(p)) > 0.7)
}

/// The way a handle lies across the palm, from the little finger to the first.
fn across(h: &Hand, r: f32) -> V3 {
    let tilt = (24. - 420. * r / h.k).clamp(8., 22.).to_radians();
    add(mul(h.thumb, tilt.cos()), mul(h.ahead, tilt.sin()))
}

pub fn grip(h: &Hand, t: &Thing, ask: &Ask) -> Grip {
    let k = h.k;
    // A gun's handle is short: a large hand sees no more of what is over it than another.
    let mut s = shape(t, ask.at, if ask.trigger.is_some() { k.min(1.05) } else { k }, ask.axis);
    // A cup, a jar, a block: no ball, and wrapped as it stands.
    let ball = t.dots.iter().map(|p| len(sub(*p, s.at))).fold(0f32, f32::max) < s.half[2] * 1.22;
    if s.whole && !ball && s.half[0] > 0.024 * k && s.half[2] > 0.5 * s.half[0] {
        if let (Some(u), None) = (ask.up, ask.axis) { s = shape(t, ask.at, k, Some(u)) }
        s.whole = false;
    }
    let kind = ask.kind.unwrap_or_else(|| if ask.trigger.is_some() { Kind::Pistol } else { suits(&s, k) });
    let kind = if kind != Kind::Flat && s.half[2] > 0.075 * k { Kind::Flat } else { kind };
    let (mut held, mut open) = lie(h, t, &s, kind, ask);
    if ask.seat {
        let q = axis(turn(held.r, s.ways[0]), ask.roll.to_radians());
        let c = held.point(s.at);
        let r = norm(qmul(q, held.r));
        held = Trs { t: sub(c, turn(r, s.at)), r, s: [1.; 3] };
        if matches!(kind, Kind::Power | Kind::Pistol | Kind::Hook | Kind::Ball | Kind::Flat) { held = press(h, t, held, kind) }
    }
    if let Some(a) = Aimed::of(t, &s, kind, ask).filter(|_| ask.seat) { held = a.under(h, t, &s, &open) }
    let digits = close(h, t, &s, kind, &held, &open, ask);
    if matches!(kind, Kind::Power | Kind::Pistol | Kind::Hook) { aside(h, t, &held, &mut open, &digits) }
    let mut off = told(h, t, kind, &held, &digits);
    if let Some(a) = Aimed::of(t, &s, kind, ask) {
        off[1] = h.tip(1, &h.moves(&digits)).map(|x| [(len(sub(x.0, held.point(a.at))) - 0.004 * k).max(0.), 0.]);
        (s.ways[0], s.ways[1]) = (a.up, a.on);
    }
    Grip { kind, digits, open, held, shape: s, off }
}

/// How far a hand is tipped up behind a gun's handle: the forearm comes from below, and what the hand does not give the
/// wrist has to; with a stock at the shoulder it folds and climbs, held out it comes nearly level. Much more would lay the
/// handle slantwise in the hand, and the hand low on it.
const TIPPED: [f32; 2] = [12., 16.];
/// How far its fingers then go back down, at the knuckles, toward the little one.
const DOWN: f32 = 10.;
/// How slantwise a handle may lie across the palm for that, and a stock's wrist: what lies along the fingers they cannot go round.
const SLANT: [f32; 2] = [71., 45.];
/// How far a hand may turn across the barrel for a handle to go into it, best first, and about a stock's wrist.
const TURNED: [f32; 3] = [0., -5., 6.];
const OVER: [f32; 3] = [-18., -24., -12.];
/// How far a stock's wrist is rolled over in the hand: its palm under it, its thumb over it, and its elbow down.
const ROLL: f32 = 15.;
/// Where along the palm a handle lies, parts of its length, and a stock's wrist.
const DEEP: [[f32; 3]; 2] = [[0.72, 0.64, 0.56], [0.80, 0.70, 0.60]];

/// The fingers that go round the handle, sloped down across it from a hand that is tipped up.
fn slope(d: &mut Digits) {
    let by = DOWN;
    d[2][1] -= by;
    for i in [3, 4] { d[i][1] += by }
    held_in(d);
}

/// A gun as a hand has it: its trigger, its own upright and which way it shoots.
struct Aimed { at: V3, up: V3, on: V3, tipped: f32, near: bool }

impl Aimed {
    fn of(t: &Thing, s: &Shape, kind: Kind, ask: &Ask) -> Option<Aimed> {
        let (at, up) = (ask.trigger.filter(|_| kind == Kind::Pistol)?, unit(ask.up?));
        let on = sub(at, s.at);
        let on = unit(sub(on, mul(up, dot(on, up))));
        // One that goes on past the hand far either way is held near the body.
        let ends = extent(t.dots.iter().copied(), s.at, on);
        let near = ends[0] < -0.13 || ends[1] > 0.33;
        Some(Aimed { at, up, on, tipped: TIPPED[near as usize], near })
    }

    /// The way of its handle, up.
    fn way(&self, s: &Shape) -> V3 { if dot(s.ways[0], self.up) < 0. { mul(s.ways[0], -1.) } else { s.ways[0] } }

    /// How far that leans ahead, in degrees: a stock's wrist lies nearly along the barrel.
    fn lean(&self, s: &Shape) -> f32 { let w = self.way(s); dot(w, self.on).atan2(dot(w, self.up)).to_degrees() }

    /// Whether it is a stock's wrist, that a hand goes round with its thumb over it.
    fn wrist(&self, s: &Shape) -> bool { self.near && self.lean(s) > 32. }

    /// It lies with its barrel on from the hand and a little across it, as high as the first finger has its trigger; what leans further than
    /// a hand can have it, a rifle's wrist, is tipped by the rest.
    fn lie(&self, h: &Hand, s: &Shape, r: f32, drop: f32, turned: f32, far: f32) -> Held {
        let w = self.way(s);
        let lean = self.lean(s);
        let q = between(self.up, h.thumb);
        let ahead = add(mul(h.ahead, turned.to_radians().cos()), mul(h.palm, turned.to_radians().sin()));
        let (on, side) = (turn(q, self.on), cross(h.thumb, ahead));
        let q = qmul(axis(h.thumb, (-dot(on, side)).atan2(dot(on, ahead))), q);
        let slant = (lean + self.tipped).clamp(0., SLANT[self.wrist(s) as usize]);
        let q = norm(qmul(axis(side, (slant - lean).to_radians()), q));
        // A stock's wrist rolled over in the hand, whose palm then is more under it.
        let q = if self.wrist(s) { norm(qmul(axis(turn(q, w), ROLL.to_radians() * -h.palm[0].signum()), q)) } else { q };
        let c = add(mul(h.ahead, h.long * far), mul(h.palm, r));
        let mut held = Trs { t: sub(c, turn(q, s.at)), r: q, s: [1.; 3] };
        let high = h.digits[1].as_ref().map_or(0.3 * h.wide, |f| dot(f.at[0], h.thumb));
        // Along its handle, so that the hand is on it still.
        let along = turn(q, w);
        let mut up = (high + drop - dot(held.point(self.at), h.thumb)) / dot(along, h.thumb).max(0.5);
        if self.wrist(s) {
            // What lies along the hand goes to where its finger has it easily, on ahead.
            let mut d = Digits::default();
            d[1] = [28., 0., 50., 26., 0.];
            if let Some((tip, _)) = h.tip(1, &h.moves(&d)) {
                let flat = sub(along, mul(h.palm, dot(along, h.palm)));
                up = dot(sub(tip, held.point(self.at)), flat) / dot(flat, flat) + drop * 2.;
            }
        }
        held.t = add(held.t, mul(along, up));
        held
    }
}

impl Aimed {
    /// Where the first finger reaches the trigger, the middle one has room under the guard and nothing goes into the hand: as deep
    /// in it as that lets, as high up the handle, and with the first finger level.
    fn under(&self, h: &Hand, t: &Thing, s: &Shape, open: &Digits) -> Held {
        let palm = h.wall(&[Trs::HERE; 16], |s| s == 0);
        let laid = self.wrist(s);
        let mut found: Option<(f32, Held)> = None;
        // The likeliest first, so that most of the others need not be tried.
        let mut all: Vec<(f32, f32, f32, i32)> = Vec::new();
        for (n, turned) in (if laid { OVER } else { TURNED }).into_iter().enumerate() {
            for far in DEEP[laid as usize] {
                for i in if laid { -6..8 } else { -6..5 } {
                    all.push((n as f32 * 0.5 + if laid { (i as f32 - 2.).abs() * 0.3 } else { (i + 6) as f32 * 0.35 }, turned, far, i));
                }
            }
        }
        all.sort_by(|a, b| a.0.total_cmp(&b.0));
        // Some at a time, each against the best of those before: the same one is found on any number of cores.
        for some in all.chunks(8) {
            if found.is_some_and(|f| some[0].0 > f.0) { break }
            let over = |x: f32| found.is_some_and(|f| x > f.0);
            let tried: Vec<Option<(f32, Held)>> = some.par_iter().map(|&(least, turned, far, i)| {
                let held = press(h, t, self.lie(h, s, (s.half[1] + s.half[2]) / 2., 0.003 * h.k * i as f32, turned, far), Kind::Pistol);
                let (held, deep) = self.clear(h, t, held, open);
                let least = least + (deep / h.k * 1e3 - 2.).max(0.) * 0.7;
                if over(least) { return None }
                let mut d = *open;
                if !laid { slope(&mut d) }
                let seen = Seen { h, t, back: Trs::HERE.from(&held) };
                let mut short = wrap(&seen, 2, HOLDS[0], &mut d, &palm, &[]);
                if over(least + (short - 1.).max(0.) * 0.5) { return None }
                if laid { short += wrap(&seen, 3, HOLDS[0], &mut d, &palm, &[]) }
                let least = least + (short - 1.).max(0.) * 0.5;
                if over(least) { return None }
                pull(&seen, held.point(self.at), turn(held.r, self.on), &mut d, None);
                // The skin between the two goes with either: what was round it may not be with the first where it now is.
                let least = least + (wrap(&seen, 2, HOLDS[0], &mut d, &palm, &[]) - short - 1.).max(0.) * 0.5;
                let m = h.moves(&d);
                let Some((tip, _)) = h.tip(1, &m) else { return Some((least, held)) };
                let off = len(sub(tip, held.point(self.at))) / h.k * 1e3;
                let from = h.digits[1].as_ref().map_or(tip, |f| f.at[0]);
                let climbs = dot(unit(sub(tip, from)), turn(held.r, self.up)).asin().to_degrees();
                Some((least + (off - 1.).max(0.) * 1.5 + (climbs.abs() - 4.).max(0.) * 0.15 + if laid { (40. - d[1][2]).max(0.) * 0.5 } else { 0. }, held))
            }).collect();
            for one in tried.into_iter().flatten() { if found.is_none_or(|f| one.0 < f.0) { found = Some(one) } }
        }
        found.map_or(Trs::HERE, |f| f.1)
    }

    /// Ahead until its back no longer goes into the root of the thumb, a centimetre at most; and how deep it then still is.
    fn clear(&self, h: &Hand, t: &Thing, held: Held, open: &Digits) -> (Held, f32) {
        let m = h.moves(open);
        let web: Vec<V3> = (0..h.skin.len()).filter(|i| h.skin[*i].most() < 2).map(|i| h.point(i, &m)).collect();
        let deep = |x: f32| -> f32 {
            let back = Trs::HERE.from(&Trs { t: add(held.t, mul(h.ahead, x)), ..held });
            web.iter().filter_map(|p| t.far(back.point(*p), 0.03 * h.k)).fold(0f32, |a, b| a.max(-b))
        };
        let (mut x, mut now) = (0f32, deep(0.));
        while now > 0.0015 * h.k && x < 0.010 * h.k {
            let next = deep(x + 0.001 * h.k);
            if next > now - 0.0002 * h.k { break }
            (x, now) = (x + 0.001 * h.k, next);
        }
        let held = Trs { t: add(held.t, mul(h.ahead, x)), ..held };
        // And the thumb as it goes round: what stands out over the handle leaves it no place higher up.
        let mut o = *open;
        o[0] = [50., 0., 45., 10., 30.];
        let (m, back) = (h.moves(&o), Trs::HERE.from(&held));
        let thumb = (0..h.skin.len()).filter(|i| (1..3).contains(&h.skin[*i].most())).filter_map(|i| t.far(back.point(h.point(i, &m)), 0.03 * h.k)).fold(0f32, |a, b| a.max(-b));
        (held, now.max(thumb - 0.004 * h.k))
    }
}

/// How far a finger is bent at its first two joints at least when it holds a handle, and what is held up from below: one that
/// only lies against something is no hold.
const HOLDS: [f32; 2] = [110., 80.];

/// A finger round what a gun is held by: from its knuckle first or from its second joint, whichever lies on it with more of its
/// length; one that straight out meets the guard or the magazine goes there bent. How far off it then still is, in millimetres
/// of a middling hand: all of it, on the whole.
fn wrap(seen: &Seen, i: usize, need: f32, d: &mut Digits, palm: &Side, more: &[&Side]) -> f32 {
    let h = seen.h;
    let Some(f) = &h.digits[i] else { return 0. };
    let few: Vec<Vec<usize>> = f.skin.iter().map(|s| s.iter().copied().step_by(s.len().div_ceil(40).max(1)).collect()).collect();
    let mut best = (f32::MAX, *d);
    for (knuckle, second, end) in [(d[i][0], d[i][2], d[i][3]), (6., 62., 24.), (35., 12., 6.), (55., 20., 8.), (70., 30., 10.)] {
        let mut o = *d;
        (o[i][0], o[i][2], o[i][3]) = (knuckle, second, end);
        bend(seen, &[i], &mut o, Kind::Pistol, palm, more);
        let m = h.moves(&o);
        let off: f32 = few.iter().zip([0.5f32, 1., 1.2]).map(|(s, w)| seen.least(s, &m, more).max(0.) * w).sum::<f32>() / h.k * 1e3 / 2.7;
        // Straight on is no hold, and all of it at one joint no finger.
        let round = o[i][0] + o[i][2];
        let all = off + (need - round).max(0.) * 0.25 + ((o[i][2] - 85.).max(0.) + (o[i][0] - 78.).max(0.)) * 0.05;
        if all < best.0 { best = (all, o) }
    }
    *d = best.1;
    best.0
}

/// A finger laid against its neighbour as both go round something.
fn beside(seen: &Seen, i: usize, by: usize, d: &mut Digits, palm: &Side, more: &[&Side]) {
    let h = seen.h;
    let (Some(f), Some(n)) = (&h.digits[i], &h.digits[by]) else { return };
    if f.at.len() < 4 || n.at.len() < 4 { return }
    let width = (f.thick + n.thick) * 1.05;
    let next = h.moves(d);
    // The other's bones, as they are.
    let line: Vec<V3> = (1..4).map(|k| next[by * 3 + k.min(3)].point(n.at[k])).collect();
    let mut best = (f32::MAX, *d);
    let (lo, hi) = (LEAST[i][1], MOST[i][1]);
    for step in 0..9 {
        let mut o = *d;
        o[i][1] = lo + (hi - lo) * step as f32 / 8.;
        let off = wrap(seen, i, HOLDS[1], &mut o, palm, more);
        let m = h.moves(&o);
        let far: f32 = (1..4).map(|k| {
            let p = m[i * 3 + k.min(3)].point(f.at[k]);
            let near = line.windows(2).map(|w| { let e = sub(w[1], w[0]); let t = (dot(sub(p, w[0]), e) / dot(e, e).max(1e-9)).clamp(0., 1.); len(sub(p, add(w[0], mul(e, t)))) }).fold(f32::MAX, f32::min);
            let x = (near - width) / h.k * 1e3;
            if x < 0. { x * -2. } else { x }
        }).sum::<f32>() / 3.;
        let all = off + far * 0.35;
        if all < best.0 { best = (all, o) }
    }
    *d = best.1;
}

/// The first finger along a gun and its pad on the trigger.
fn pull(seen: &Seen, at: V3, on: V3, d: &mut Digits, other: Option<&Side>) {
    let h = seen.h;
    let Some(f) = &h.digits[1] else { return };
    let k = h.k;
    let skin: Vec<usize> = { let all: Vec<usize> = f.skin.iter().flatten().copied().collect(); let step = all.len().div_ceil(90).max(1); all.into_iter().step_by(step).collect() };
    let cost = |x: &[f32; 5], out: &mut Vec<f32>| {
        out.clear();
        let mut q = *d;
        q[1] = *x;
        let m = h.moves(&q);
        for i in &skin {
            let p = h.point(*i, &m);
            let a = seen.far(p, 0.03 * k).unwrap_or(1.);
            let a = other.and_then(|o| o.far(p, 0.012 * k)).map_or(a, |o| a.min(o));
            out.push((-a - GIVES).max(0.) * 700. / k);
        }
        let Some((tip, feels)) = h.tip(1, &m) else { return };
        let off = sub(tip, at);
        out.extend(off.map(|o| o * 260. / k));
        // Its pad looks back at the front of the trigger, its end across it and not beside it.
        out.push((1. - dot(feels, mul(on, -1.))) * 2.6);
        for (c, easy, want) in [(0, 60f32, 24f32), (1, 14., 0.), (2, 60., 42.), (3, 40., 34.)] {
            out.push((x[c] - want) / easy * 0.2);
            out.push((LEAST[1][c] - x[c]).max(0.) * 0.6);
            out.push((x[c] - MOST[1][c]).max(0.) * 0.6);
        }
        // The end joint goes with the one before it, so that no one of them has all of the bend.
        out.push((x[3] - 0.75 * x[2]) / 30.);
        out.push(x[4]);
    };
    let mut best = (f32::MAX, d[1]);
    for from in [[0f32, 0., 30., 15., 0.], [20., 0., 50., 25., 0.], [-15., 6., 60., 30., 0.], [-5., 0., 75., 30., 0.], [35., -6., 20., 10., 0.], [30., 0., 70., 40., 0.], [45., 4., 60., 30., 0.]] {
        let (x, e) = least_squares(1, from, cost);
        if e < best.0 { best = (e, x) }
    }
    d[1] = best.1;
    held_in(d);
}

/// The open thumb put out of the way of a handle that comes into the palm, and of its own way round it.
fn aside(h: &Hand, t: &Thing, held: &Held, open: &mut Digits, shut: &Digits) {
    let Some(f) = &h.digits[0] else { return };
    let all: Vec<usize> = f.skin.iter().skip(1).flatten().copied().collect();
    if all.is_empty() { return }
    let few: Vec<usize> = all.iter().copied().step_by(all.len() / 48 + 1).collect();
    let need = 0.004 * h.k;
    // How near it comes to the thing on its way in, and then as it closes.
    let near = |own: [f32; 5]| -> f32 {
        let mut d = *open;
        d[0] = own;
        let m = h.moves(&d);
        let gap = |m: &[Trs; 16], out: f32| { let back = Trs::HERE.from(&Trs { t: add(held.t, mul(h.palm, out)), ..*held }); few.iter().filter_map(|v| t.far(back.point(h.point(*v, m)), need * 2.)).fold(need, f32::min) };
        let way = [0., 0.01, 0.02, 0.035, 0.055].iter().map(|x| gap(&m, x * h.k)).fold(need, f32::min);
        way.min([0.3, 0.6].iter().map(|x| gap(&h.moves(&super::hand::mix(&d, shut, *x)), 0.)).fold(need, f32::min))
    };
    let was = open[0];
    let (mut best, mut own) = (near(was), was);
    for a in [40., 25., 10., -5., -12.] {
        for b in [-27., -18., -9., 0.] {
            if best >= need { break }
            let mut d = was;
            (d[0], d[1]) = (a, b);
            let n = near(d);
            if n > best + 1e-5 { (best, own) = (n, d) }
        }
    }
    open[0] = own;
}

/// The thing brought out of the palm, or down on it, until they just touch.
fn press(h: &Hand, t: &Thing, held: Held, kind: Kind) -> Held {
    let back = |x: f32| -> f32 {
        // How far the palm's skin is from it when it is `x` out.
        h.inside.iter().map(|i| {
            let p = sub(sub(h.skin[*i].p, held.t), mul(h.palm, x));
            t.far(turn(inv(held.r), p), 0.06 * h.k).unwrap_or(1.)
        }).fold(1f32, f32::min)
    };
    if h.inside.is_empty() { return held }
    let reach = 0.16 * h.k;
    let step = 0.004 * h.k;
    // From well out, in until it touches.
    let mut x = reach;
    while x > -reach && back(x) > -GIVES { x -= step }
    let (mut lo, mut hi) = (x, x + step);
    for _ in 0..8 { let m = (lo + hi) / 2.; if back(m) > -GIVES { hi = m } else { lo = m } }
    // A hook hangs on the fingers, a little off the palm.
    let x = hi + if kind == Kind::Hook { 0.004 * h.k } else { 0. };
    Trs { t: add(held.t, mul(h.palm, x)), ..held }
}

/// How the thing lies in the hand before it is pressed there, and how the hand is open for it.
fn lie(h: &Hand, t: &Thing, s: &Shape, kind: Kind, ask: &Ask) -> (Held, Digits) {
    let k = h.k;
    let r = (s.half[1] + s.half[2]) / 2.;
    let wide = |x: f32| ((x / k - 0.008) / 0.05).clamp(0., 1.);
    let mut open = match kind {
        Kind::Power | Kind::Hook | Kind::Pistol => { let w = wide(r); [[34. + 10. * w, -8. - 8. * w, 10., 0., 0.], [22. - 14. * w, 0., 26. - 14. * w, 12., 0.], [22. - 14. * w, 0., 26. - 14. * w, 12., 0.], [22. - 14. * w, 0., 28. - 14. * w, 12., 0.], [24. - 14. * w, -2., 30. - 14. * w, 14., 0.]] }
        Kind::Ball => { let w = wide(r); [[46., -14., 20., 0., 0.], [8. - 14. * w, 6. + 8. * w, 14., 8., 0.], [8. - 14. * w, 0., 14., 8., 0.], [8. - 14. * w, 3. + 6. * w, 14., 8., 0.], [8. - 14. * w, 8. + 12. * w, 16., 8., 0.]] }
        // Something broad lies along the fingers, the thumb over it.
        Kind::Pinch if slab(s, k) => [[36., -4., 12., 6., 6.], [54., 0., 30., 12., 0.], [56., 0., 31., 12., 0.], [57., 0., 32., 12., 0.], [57., 0., 34., 12., 0.]],
        // The tips where the thumb's own can be, further apart for something thick.
        Kind::Pinch => { let w = (s.half[2] / k / 0.02).min(2.); [[40., -6., 16., 4., 4.], [58. - 14. * w, 0., 62. - 10. * w, 28., 0.], [62. - 14. * w, 0., 66. - 10. * w, 30., 0.], [70., 0., 80., 36., 0.], [74., 0., 84., 38., 0.]] }
        Kind::Tripod => [[40., -6., 16., 4., 4.], [66., 0., 56., 18., 0.], [73., 0., 63., 24., 0.], [78., 0., 84., 40., 0.], [80., 0., 88., 42., 0.]],
        Kind::Flat => { let mut d = ready("flat").unwrap_or_default(); d.iter_mut().skip(1).enumerate().for_each(|(i, d)| { d[0] = -14.; d[1] = [5., 0., 4., 9.][i] }); d[0] = [4., -8., 0., -2., -4.]; d }
    };
    held_in(&mut open);
    let now = ask.now;
    if !ask.seat { return (now, open) }
    // To turn it so that these of its ways go to those of the hand, by as little as does it.
    let to = |one: V3, two: Option<V3>, at: V3| -> Held {
        let a = turn(now.r, s.ways[0]);
        // The long end of a sword or a hammer goes out by the thumb; what has two ends alike, as it is told.
        let [back, on] = s.ends;
        let other = if (on - back).abs() > 0.25 * (on + back) { back > on } else { ask.up.is_some_and(|u| dot(u, s.ways[0]) < 0.) };
        let one = if other != ask.flip { mul(one, -1.) } else { one };
        let one = if ask.palm.is_some() && other != ask.flip { mul(one, -1.) } else { one };
        let mut q = qmul(between(a, one), now.r);
        if let Some(p) = ask.palm {
            let flat = |v: V3| sub(v, mul(one, dot(v, one)));
            let (w, two) = (flat(turn(q, p)), flat(h.palm));
            q = qmul(axis(one, dot(cross(w, two), one).atan2(dot(w, two))), q);
        } else if let Some(two) = two {
            // What is flat lies flat: its broad side as told, either way up, whichever is nearer.
            let w = turn(q, s.ways[2]);
            let two = unit(sub(two, mul(one, dot(two, one))));
            let two = if dot(w, two) < 0. { mul(two, -1.) } else { two };
            let (y, x) = (dot(cross(w, two), one), dot(w, two));
            q = qmul(axis(one, y.atan2(x)), q);
        }
        let q = norm(q);
        Trs { t: sub(at, turn(q, s.at)), r: q, s: [1.; 3] }
    };
    let broad = s.half[1] > s.half[2] * 1.3;
    match kind {
        Kind::Pistol if Aimed::of(t, s, kind, ask).is_some() => (Aimed::of(t, s, kind, ask).map_or(now, |a| a.lie(h, s, r, 0., 8., 0.72)), open),
        Kind::Power | Kind::Hook | Kind::Pistol => {
            let far = if kind == Kind::Hook { 1.06 } else if laid(kind, ask) { FAR } else { 0.80 + 0.10 * wide(r) };
            let at = add(mul(h.ahead, h.long * far), mul(h.palm, r));
            (to(across(h, r), broad.then_some(h.palm), at), open)
        }
        Kind::Ball => {
            let at = add(add(mul(h.ahead, h.long * 0.92), mul(h.thumb, 0.06 * h.long)), mul(h.palm, r));
            // Round things are held as they come; a can across, a box flat.
            let q = if s.half[0] > 1.15 * s.half[2] { to(across(h, r), broad.then_some(h.palm), at).r } else { now.r };
            (Trs { t: sub(at, turn(q, s.at)), r: q, s: [1.; 3] }, open)
        }
        Kind::Flat => {
            // The side of it that is toward the palm as they are, or the place it is told.
            let deep = t.far(ask.at, 0.02 * k).is_none();
            let from = if deep { add(t.middle(), turn(inv(now.r), mul(h.palm, -2. * len(sub(t.hi, t.lo))))) } else { ask.at };
            let (c, n) = t.wall.look(from.map(f64::from), 1e4).map_or((from, h.palm), |x| (x.1.map(|x| x as f32), x.2.map(|x| x as f32)));
            let q = norm(qmul(between(turn(now.r, n), mul(h.palm, -1.)), now.r));
            (Trs { t: sub(add(mul(h.ahead, h.long * 0.7), mul(h.palm, 0.02 * k)), turn(q, c)), r: q, s: [1.; 3] }, open)
        }
        Kind::Pinch | Kind::Tripod => {
            // It lies on the pad of the first finger: bent as it is, that is where it is.
            let thin = s.half[2];
            let m = h.moves(&open);
            let Some((tip, feels)) = h.tip(1, &m).or_else(|| h.tip(2, &m)) else { return (to(across(h, r), None, add(mul(h.ahead, h.long), mul(h.palm, 0.03 * k))), open) };
            // Up over the first knuckle for a pen; a plate lies across the fingers.
            let pen = kind == Kind::Tripod;
            let along = if pen { unit(add(mul(h.thumb, 0.6), add(mul(h.ahead, 0.3), mul(h.palm, -0.5)))) } else { h.thumb };
            let one = unit(sub(along, mul(feels, dot(along, feels))));
            let middle = h.tip(2, &m).map_or(tip, |x| lerp(tip, x.0, if slab(s, k) { 0.9 } else { 0.4 }));
            let at = add(middle, mul(feels, thin));
            let mut held = if pen {
                // By its point, with the most of it up.
                let mut held = to(one, None, at);
                let low = s.ends[0].min(s.ends[1]).min(0.032 * k);
                if ask.at == t.middle() || s.whole { held.t = add(held.t, mul(one, s.long - low)) }
                held
            } else { to(one, Some(feels), at) };
            if slab(s, k) {
                // Its edge in as far as the fingers' middle joints, or as it is told.
                let w = turn(held.r, s.ways[1]);
                let on = h.digits[2].as_ref().or(h.digits[1].as_ref()).map_or(h.ahead, |f| turn(m[2 * 3 + f.joints.len()].r, unit(sub(f.at[f.at.len() - 1], f.at[f.at.len() - 2]))));
                let out = if dot(w, on) > 0. { w } else { mul(w, -1.) };
                held.t = add(held.t, mul(out, (s.half[1] - 0.030 * k).max(0.)));
            }
            // Out until those that hold it just touch it, and its edge is clear of the palm.
            let ends: Vec<usize> = (if slab(s, k) { 1..5 } else { 1..3 }).filter_map(|i| h.digits[i].as_ref()).flat_map(|f| f.skin[f.joints.len() - 1].iter().copied()).collect();
            for _ in 0..6 {
                let back = Trs::HERE.from(&held);
                let d = Seen { h, t, back }.least(&ends, &m, &[]);
                if d.abs() < 2e-4 { break }
                held.t = add(held.t, mul(feels, if d < 0. { -d + 1e-4 } else { -d * 0.8 }));
            }
            if slab(s, k) {
                let all: Vec<usize> = (0..h.skin.len()).filter(|i| !(1..=3).contains(&h.skin[*i].most())).collect();
                let w = turn(held.r, s.ways[1]);
                let out = if dot(w, sub(held.point(s.at), mul(h.ahead, h.long * 0.8))) > 0. { w } else { mul(w, -1.) };
                for _ in 0..30 {
                    let back = Trs::HERE.from(&held);
                    if (Seen { h, t, back }).least(&all, &m, &[]) > -GIVES * 2. { break }
                    held.t = add(held.t, add(mul(out, 0.002 * k), mul(feels, 0.0004 * k)));
                }
            }
            (held, open)
        }
    }
}

struct Seen<'a> {
    h: &'a Hand,
    t: &'a Thing,
    back: Trs,
}

impl Seen<'_> {
    /// How far a point of the hand is over the thing.
    fn far(&self, p: V3, most: f32) -> Option<f32> { self.t.far(self.back.point(p), most) }

    /// How near the nearest of some points is.
    fn least(&self, of: &[usize], m: &[Trs; 16], more: &[&Side]) -> f32 {
        let most = 0.03 * self.h.k;
        of.iter().map(|i| {
            let p = self.h.point(*i, m);
            let a = self.far(p, most).unwrap_or(most);
            more.iter().fold(a, |a, w| a.min(w.far(p, most).unwrap_or(most)))
        }).fold(most, f32::min)
    }
}

/// Every digit bent until it meets the thing.
fn close(h: &Hand, t: &Thing, s: &Shape, kind: Kind, held: &Held, open: &Digits, ask: &Ask) -> Digits {
    let back = Trs::HERE.from(held);
    let seen = Seen { h, t, back };
    let mut d = *open;
    let palm = h.wall(&[Trs::HERE; 16], |s| s == 0);
    let other = ask.other.map(|o| o(held));
    let r = (s.half[1] + s.half[2]) / 2.;
    // The fingers lie side by side round a handle and spread over a ball: their planes turned to suit.
    if matches!(kind, Kind::Power | Kind::Hook | Kind::Pistol) {
        for i in [1, 3, 4] { d[i][1] = parallel(h, i) }
        if Aimed::of(t, s, kind, ask).is_some_and(|a| !a.wrist(s)) { slope(&mut d) }
        // Loosely closed, their ends come together.
        if laid(kind, ask) { for (i, by) in [(1, 7.), (3, 4.), (4, 9.)] { d[i][1] = (d[i][1] - by).clamp(LEAST[i][1], MOST[i][1]) } }
    }
    let straight = |i: usize| kind == Kind::Pistol && i == 1;
    if h.together {
        // In a mitten: side by side, and none without the others.
        let of: Vec<usize> = (1..5).filter(|i| h.digits[*i].is_some()).collect();
        let (first, more): (_, Vec<&Side>) = (d[of.get(1).copied().unwrap_or(1)], other.iter().collect());
        of.iter().for_each(|i| d[*i] = [first[0], d[*i][1], first[2], first[3], first[4]]);
        bend(&seen, &of, &mut d, kind, &palm, &more);
    }
    for i in 1..5 {
        let Some(f) = &h.digits[i] else { continue };
        if h.together { continue }
        if let Some(a) = Aimed::of(t, s, kind, ask).filter(|_| i == 1) { pull(&seen, held.point(a.at), turn(held.r, a.on), &mut d, other.as_ref()); continue }
        if straight(i) {
            d[i] = [6., d[i][1], 14., 6., 0.];
            // Beside it, not in it.
            for _ in 0..30 {
                let m = h.moves(&d);
                let all: Vec<usize> = f.skin.iter().flatten().copied().collect();
                if seen.least(&all, &m, &[]) > -GIVES * 2. || d[i][0] <= LEAST[i][0] { break }
                d[i][0] -= 1.5;
            }
            continue;
        }
        if matches!(kind, Kind::Pinch | Kind::Tripod) && i > 2 && !(kind == Kind::Pinch && slab(s, h.k)) {
            // Those that do not hold are folded in after the others.
            continue;
        }
        let more: Vec<&Side> = other.iter().collect();
        if ask.trigger.is_some() && kind == Kind::Pistol || ask.palm.is_some() && kind == Kind::Power {
            let off = wrap(&seen, i, HOLDS[ask.trigger.is_none() as usize], &mut d, &palm, &more);
            // One that finds nothing there does not close to a fist by itself: it stays beside the one before it.
            if off > 8. && i > 2 && ask.trigger.is_some() { (d[i][0], d[i][2], d[i][3]) = (d[i - 1][0], d[i - 1][2], d[i - 1][3]) }
        } else { bend(&seen, &[i], &mut d, kind, &palm, &more) }
    }
    if let Some(a) = Aimed::of(t, s, kind, ask) {
        // One that has not got to its trigger from where it was tries again with the others closed, as when its hand was found.
        let at = held.point(a.at);
        let miss = |d: &Digits| h.tip(1, &h.moves(d)).map_or(0., |x| len(sub(x.0, at)));
        if miss(&d) > 0.005 * h.k {
            let mut o = d;
            pull(&seen, at, turn(held.r, a.on), &mut o, other.as_ref());
            if miss(&o) < miss(&d) { d = o }
        }
    }
    if ask.palm.is_some() && kind == Kind::Power && !h.together {
        // Those of a hand that supports lie side by side round it: each spread from its neighbour by as much as leaves no gap.
        let more: Vec<&Side> = other.iter().collect();
        for (i, by) in [(3usize, 2usize), (4, 3), (1, 2)] { beside(&seen, i, by, &mut d, &palm, &more) }
    }
    if h.digits[0].is_some() { thumb(&seen, s, kind, held, r, &mut d, other.as_ref(), ask) }
    if ask.palm.is_some() && kind == Kind::Power && !h.together && !laid(kind, ask) {
        // On another hand the middle one again, now that there is one on its other side, or it stands out over the gap between that hand's.
        beside(&seen, 2, 3, &mut d, &palm, &other.iter().collect::<Vec<&Side>>());
    }
    d
}

/// How far a finger is spread for it to bend side by side with the middle one.
fn parallel(h: &Hand, i: usize) -> f32 {
    let (Some(f), Some(m)) = (&h.digits[i], &h.digits[2]) else { return 0. };
    let flat = |v: V3| unit(sub(v, mul(h.palm, dot(v, h.palm))));
    let (a, b) = (flat(sub(f.at[f.at.len() - 1], f.at[0])), flat(sub(m.at[m.at.len() - 1], m.at[0])));
    let out = if i < 2 { h.thumb } else { mul(h.thumb, -1.) };
    let now = dot(a, out).clamp(-1., 1.).asin() - dot(b, out).clamp(-1., 1.).asin();
    (-now.to_degrees()).clamp(LEAST[i][1], MOST[i][1])
}

/// One finger, or several that go as one: all their joints together at first, then those past the one that touches.
fn bend(seen: &Seen, of: &[usize], d: &mut Digits, kind: Kind, palm: &Side, more: &[&Side]) {
    let h = seen.h;
    let Some(i) = of.first().copied() else { return };
    let Some(f) = &h.digits[i] else { return };
    let n = f.joints.len();
    let skin: Vec<Vec<usize>> = (0..n).map(|k| of.iter().filter_map(|i| h.digits[*i].as_ref()?.skin.get(k)).flatten().copied().collect()).collect();
    let set = |d: &mut Digits, k: usize, x: f32| of.iter().for_each(|i| d[*i][k] = x);
    // Which of a finger's numbers bends each of its joints, and how fast against the others.
    const OF: [usize; 3] = [0, 2, 3];
    let rate: [f32; 3] = match kind { Kind::Hook => [0.35, 1.2, 0.8], Kind::Flat => [1., 0.7, 0.5], Kind::Ball => [0.9, 1., 0.7], _ => [1., 1.15, 0.7] };
    let most = |k: usize| if kind == Kind::Hook && k == 0 { 48. } else { MOST[i][OF[k]] };
    // What of it a bend of joint `k` moves, and how near that is to anything it may not go into.
    let free_of = |d: &Digits, from: usize| -> [f32; 3] {
        let m = h.moves(d);
        std::array::from_fn(|k| {
            if k < from || k >= n { return 1. }
            let a = seen.least(&skin[k], &m, more);
            if k == 0 { a } else {
                let most = 0.03 * h.k;
                skin[k].iter().map(|v| palm.far(h.point(*v, &m), most).unwrap_or(most)).fold(a, f32::min)
            }
        })
    };
    let step = 4f32;
    let mut free = 0;
    let was = free_of(d, 0);
    // Skin by the knuckle that lies in it a little however the finger goes, where it lies in the palm, is let be.
    let open = { let mut o = *d; for k in 0..n { set(&mut o, OF[k], LEAST[i][OF[k]]) } free_of(&o, 0) };
    let lies: [f32; 3] = std::array::from_fn(|k| if open[k] < -GIVES && was[k] < -GIVES { -was[k].max(-0.003 * h.k) } else { 0. });
    let near = |d: &Digits, from: usize| -> [f32; 3] { let x = free_of(d, from); std::array::from_fn(|k| x[k] + lies[k]) };
    // In it already: open until it is out.
    if near(d, 0).iter().any(|x| *x < -GIVES) {
        for _ in 0..24 {
            for k in 0..n { let x = (d[i][OF[k]] - step * rate[k]).max(LEAST[i][OF[k]]); set(d, OF[k], x) }
            if near(d, 0).iter().all(|x| *x > -GIVES) || (0..n).all(|k| d[i][OF[k]] <= LEAST[i][OF[k]]) { break }
        }
    }
    let mut tries = 0;
    while free < n && tries < 90 {
        tries += 1;
        let mut next = *d;
        let mut moved = false;
        for k in free..n {
            let x = (d[i][OF[k]] + step * rate[k]).min(most(k));
            moved |= x > d[i][OF[k]] + 1e-3;
            set(&mut next, OF[k], x);
        }
        if !moved { break }
        let hit = near(&next, free);
        if hit.iter().all(|x| *x > -GIVES) { *d = next; continue }
        // Back to where it just touches, by halves.
        let (mut lo, mut hi) = (0f32, 1f32);
        let part = |x: f32| -> Digits { let mut o = *d; for k in free..n { set(&mut o, OF[k], d[i][OF[k]] + (next[i][OF[k]] - d[i][OF[k]]) * x) } o };
        let mut first = hit;
        for _ in 0..6 { let m = (lo + hi) / 2.; let q = near(&part(m), free); if q.iter().all(|x| *x > -GIVES) { lo = m } else { hi = m; first = q } }
        *d = part(lo);
        // The bone nearest the knuckle that met it stays, with all before it; what is beyond goes on.
        let met = (free..n).find(|k| first[*k] <= -GIVES).unwrap_or(n - 1);
        free = met + 1;
    }
    // A tip bends with the joint before it: no more than two thirds of it and a little, no less than a third.
    if n == 3 && kind != Kind::Flat {
        let pip = d[i][2];
        let want = d[i][3].clamp((pip * 0.3).min(40.), pip * 0.75 + 18.);
        if want < d[i][3] { set(d, 3, want) } else {
            let mut o = *d;
            set(&mut o, 3, want);
            if near(&o, 0).iter().all(|x| *x > -GIVES * 2.) { *d = o }
        }
    }
}

/// The thumb: five numbers found by least squares, its pad on the thing across from the fingers,
/// none of it in the thing or in them.
#[allow(clippy::too_many_arguments)]
fn thumb(seen: &Seen, s: &Shape, kind: Kind, held: &Held, r: f32, d: &mut Digits, other: Option<&Side>, ask: &Ask) {
    let h = seen.h;
    let k = h.k;
    let Some(f) = &h.digits[0] else { return };
    if kind == Kind::Hook || kind == Kind::Flat {
        if kind == Kind::Flat { return }
        d[0] = [14., 14., 10., 12., 18.];
        return;
    }
    let m = h.moves(d);
    let fingers = h.wall(&m, |s| s > 3);
    let c = held.point(s.at);
    let along = { let a = turn(held.r, s.ways[0]); if dot(a, h.thumb) < 0. { mul(a, -1.) } else { a } };
    let n = f.joints.len();
    let skin: Vec<usize> = { let all: Vec<usize> = f.skin.iter().skip(1).flatten().copied().collect(); let step = all.len().div_ceil(70).max(1); all.into_iter().step_by(step).collect() };
    let pad: Vec<usize> = if f.pad.is_empty() { f.skin[n - 1].clone() } else { f.pad.clone() };
    // Where its pad is to be, about, and which way it is to look there.
    let held_up = ask.trigger.is_some();
    let along_it = ask.thumb.filter(|_| ask.seat).map(|p| held.point(p));
    let (goal, looks, pull) = match kind {
        // Up the near side of what lies on the hand, its pad flat to it.
        _ if along_it.is_some() && laid(kind, ask) => {
            let p = along_it.unwrap_or(c);
            let n = sub(c, p);
            let n = sub(n, mul(h.palm, dot(n, h.palm)));
            let n = unit(sub(n, mul(along, dot(n, along))));
            (sub(p, mul(n, 0.001 * k)), n, 1.0)
        }
        _ if along_it.is_some() => { let p = along_it.unwrap_or(c); (add(p, mul(h.palm, -0.001 * k * dot(sub(c, p), h.palm).signum())), mul(h.palm, dot(sub(c, p), h.palm).signum()), 1.4) }
        Kind::Pinch if slab(s, k) => {
            // On its other side, over the fingers' middle joints.
            let Some(f) = h.digits[2].as_ref().or(h.digits[1].as_ref()) else { return };
            let n = unit(turn(held.r, s.ways[2]));
            let n = if dot(n, h.palm) > 0. || dot(n, h.ahead) > 0. { mul(n, -1.) } else { n };
            let on = m[2 * 3 + 1].point(f.at[1.min(f.at.len() - 1)]);
            let p = add(lerp(on, f.at[0], 0.0), mul(h.thumb, 0.012 * k));
            let deep = dot(sub(c, p), n) + s.half[2] + f.thick * 0.3;
            (add(p, mul(n, deep)), mul(n, -1.), 0.4)
        }
        Kind::Pinch | Kind::Tripod => {
            let to = [1, 2].iter().filter_map(|i| h.tip(*i, &m)).fold(([0f32; 3], [0f32; 3], 0f32), |s, x| (add(s.0, x.0), add(s.1, x.1), s.2 + 1.));
            if to.2 == 0. { return }
            let (tip, way) = (mul(to.0, 1. / to.2), unit(to.1));
            // Straight through it from between the two that hold it.
            let deep = (0..60).map(|i| i as f32 * 0.002 * k).find(|x| *x > 0.001 * k && seen.far(add(tip, mul(way, *x)), 0.05).is_some_and(|d| d > 0.)).unwrap_or(2. * s.half[2]);
            (add(tip, mul(way, deep)), mul(way, -1.), 1.)
        }
        Kind::Ball => {
            let to = unit(add(add(mul(h.thumb, 0.8), mul(h.palm, 0.35)), mul(h.ahead, -0.1)));
            (add(c, mul(to, r)), mul(to, -1.), 0.5)
        }
        Kind::Pistol => {
            // By the first finger, high on a gun: under it there is room for the other hand.
            let to = unit(add(mul(h.palm, 0.55), mul(h.ahead, -0.45)));
            let mut goal = add(c, add(mul(to, r + f.thick), mul(along, if held_up { 0.56 } else { 0.30 } * h.wide)));
            // Under what stands out over the handle.
            for _ in 0..14 {
                if !held_up || seen.far(goal, 0.03 * k).is_none_or(|d| d > f.thick * 0.7) { break }
                goal = sub(goal, mul(along, 0.003 * k));
            }
            (goal, mul(to, -1.), if held_up { 0.8 } else { 0.4 })
        }
        _ => {
            // Over the front of the handle, by the first finger; a thin one it closes over the fingers.
            let front = unit(sub(h.palm, mul(along, dot(h.palm, along))));
            let to = unit(add(mul(front, 0.92), mul(h.ahead, if r < 0.012 * k { 0.25 } else { -0.2 })));
            (add(c, add(mul(to, r + f.thick * 0.5), mul(along, 0.24 * h.wide))), mul(to, -1.), 0.7)
        }
    };
    let cost = |x: &[f32; 5], led: bool, out: &mut Vec<f32>| {
        out.clear();
        let mut q = *d;
        q[0] = *x;
        let m = h.moves(&q);
        let most = 0.05 * k;
        let mut near = most;
        for i in &skin {
            let p = h.point(*i, &m);
            let a = seen.far(p, most).unwrap_or(most);
            let b = fingers.far(p, 0.012 * k).unwrap_or(most);
            let b = other.and_then(|o| o.far(p, 0.012 * k)).map_or(b, |o| b.min(o));
            // In something: metres times much.
            out.push((-(a.min(b)) - GIVES).max(0.) * 900. / k);
        }
        let mut mid = [0f32; 3];
        for i in &pad {
            let p = h.point(*i, &m);
            mid = add(mid, p);
            let a = seen.far(p, most).unwrap_or(most);
            near = near.min(a.min(fingers.far(p, most).unwrap_or(most)));
        }
        let mid = mul(mid, 1. / pad.len().max(1) as f32);
        // First led to where it goes, then closed.
        let pull = if led { 1.5 } else { pull };
        out.push(if led { 0. } else { (near.max(-0.002) + GIVES) * 420. / k });
        let off = sub(mid, goal);
        (0..3).for_each(|c| out.push(off[c] * 60. * pull / k));
        if let Some((_, feels)) = h.tip(0, &m) { out.push((1. - dot(feels, looks)) * 1.1 * pull) }
        // As easily as a thumb goes.
        for (c, easy) in [(0, 46f32), (1, 30.), (2, 34.), (3, 34.), (4, 24.)] {
            let from = [30., 4., 14., 14., 16.][c];
            out.push((x[c] - from) / easy * 0.32);
            out.push((LEAST[0][c] - x[c]).max(0.) * 0.6);
            out.push((x[c] - MOST[0][c]).max(0.) * 0.6);
        }
    };
    let mut best: Option<(f32, [f32; 5])> = None;
    // One that lies along it on the hand's own side starts there, beside the first finger.
    let beside = [[4f32, -8., 0., -2., -4.], [0., 14., 10., 0., 0.], [16., 0., 4., 4., 6.]];
    let round = [[46f32, 6., 20., 18., 20.], [58., 24., 40., 30., 30.], [20., -12., 0., 10., 20.]];
    // Under a gun's body too, close behind its handle.
    let low = [[52f32, 30., 58., 0., 10.], [54., 14., 55., 30., 50.], [40., 32., 60., -8., 0.]];
    for start in (if along_it.is_some() && dot(looks, h.palm) > 0. { beside } else { round }).into_iter().chain(low.into_iter().filter(|_| held_up && along_it.is_none())) {
        let mut x = start;
        let mut now = f32::MAX;
        for led in [true, false] {
            (x, now) = least_squares(0, x, |x, out| cost(x, led, out));
        }
        if best.is_none_or(|b| now < b.0) { best = Some((now, x)) }
    }
    if let Some((_, x)) = best { d[0] = x; held_in(d) }

    // What does not hold is folded a little more than what does.
    if matches!(kind, Kind::Pinch | Kind::Tripod) && !(kind == Kind::Pinch && slab(s, k)) {
        let from = if h.digits[2].is_some() { d[2] } else { d[1] };
        for (n, i) in [3usize, 4].into_iter().enumerate() {
            let more = 9. * (n as f32 + 1.);
            d[i] = [(from[0] + more).min(84.), if i == 3 { 0. } else { -2. }, (from[2] + more * 1.2).min(100.), (from[3] + more * 0.6).min(60.), 0.];
            let Some(f) = &h.digits[i] else { continue };
            let all: Vec<usize> = f.skin.iter().flatten().copied().collect();
            // Round it or under it, whichever is clear.
            let clear = |d: &Digits| seen.least(&all, &h.moves(d), &[]) > -GIVES;
            let mut found = clear(d);
            for turn in 1..14 {
                if found { break }
                for way in [1f32, -1.] {
                    let mut o = *d;
                    o[i][0] = (d[i][0] + way * 5. * turn as f32).clamp(LEAST[i][0], 88.);
                    o[i][2] = (d[i][2] + way * 5. * turn as f32).clamp(0., 104.);
                    if clear(&o) { *d = o; found = true; break }
                }
            }
        }
    }
}

/// Five numbers of a digit brought to where what `cost` gives of them, squared, is least.
fn least_squares(digit: usize, mut x: [f32; 5], cost: impl Fn(&[f32; 5], &mut Vec<f32>)) -> ([f32; 5], f32) {
    let sum = |v: &[f32]| v.iter().map(|x| x * x).sum::<f32>();
    let (mut e, mut e1) = (Vec::new(), Vec::new());
    cost(&x, &mut e);
    let mut now = sum(&e);
    let mut damp = 0.02f32;
    for _ in 0..12 {
        let j: [Vec<f32>; 5] = std::array::from_fn(|c| {
            let mut y = x;
            y[c] += 1.5;
            cost(&y, &mut e1);
            e1.iter().zip(&e).map(|(a, b)| (a - b) / 1.5).collect()
        });
        let mut a = [[0f64; 6]; 5];
        for r in 0..5 {
            for c in 0..5 { a[r][c] = j[r].iter().zip(&j[c]).map(|(x, y)| (*x * *y) as f64).sum() }
            a[r][5] = -j[r].iter().zip(&e).map(|(x, y)| (*x * *y) as f64).sum::<f64>();
        }
        let mut better = false;
        for _ in 0..5 {
            let mut b = a;
            for (r, row) in b.iter_mut().enumerate() { row[r] += damp as f64 * (row[r] + 1e-4) }
            let step = solve(b);
            let mut y = x;
            (0..5).for_each(|c| y[c] = (y[c] + (step[c] as f32).clamp(-18., 18.)).clamp(LEAST[digit][c] - 4., MOST[digit][c] + 4.));
            cost(&y, &mut e1);
            let s = sum(&e1);
            if s < now {
                better = now - s > now * 1e-3;
                (x, now) = (y, s);
                std::mem::swap(&mut e, &mut e1);
                damp = (damp * 0.4).max(1e-5);
                break;
            }
            damp *= 5.;
        }
        if !better { break }
    }
    (x, now)
}

pub(super) fn solve(mut a: [[f64; 6]; 5]) -> [f64; 5] {
    for i in 0..5 {
        let p = (i..5).max_by(|x, y| a[*x][i].abs().total_cmp(&a[*y][i].abs())).unwrap_or(i);
        a.swap(i, p);
        if a[i][i].abs() < 1e-14 { continue }
        for r in 0..5 {
            if r == i { continue }
            let k = a[r][i] / a[i][i];
            for c in i..6 { a[r][c] -= k * a[i][c] }
        }
    }
    std::array::from_fn(|i| if a[i][i].abs() < 1e-14 { 0. } else { a[i][5] / a[i][i] })
}

/// Which digits a kind holds with.
fn holds(kind: Kind) -> &'static [usize] {
    match kind {
        Kind::Power | Kind::Ball => &[0, 1, 2, 3, 4],
        Kind::Pistol => &[0, 2, 3, 4],
        Kind::Hook | Kind::Flat => &[1, 2, 3, 4],
        Kind::Pinch | Kind::Tripod => &[0, 1, 2],
    }
}

/// How near and how deep each digit is.
fn told(h: &Hand, t: &Thing, kind: Kind, held: &Held, d: &Digits) -> [Option<[f32; 2]>; 5] {
    let back = Trs::HERE.from(held);
    let m = h.moves(d);
    let seen = Seen { h, t, back };
    let fingers = (kind == Kind::Power).then(|| h.wall(&m, |s| s > 3));
    std::array::from_fn(|i| {
        let f = h.digits[i].as_ref()?;
        if !holds(kind).contains(&i) { return None }
        let mut least = f32::MAX;
        for p in f.skin.iter().flatten().map(|v| h.point(*v, &m)) {
            least = least.min(seen.far(p, 0.08 * h.k).unwrap_or(0.08 * h.k));
        }
        // A thumb that lies over the fingers holds too.
        let gap = match &fingers {
            Some(w) if i == 0 && least > 0. => f.pad.iter().filter_map(|v| w.far(h.point(*v, &m), 0.05)).fold(least, f32::min),
            _ => least,
        };
        Some([gap.max(0.), (-least).max(0.)])
    })
}

impl Grip {
    /// What is wrong with it, short: which digits are off the thing or in it.
    pub fn wrong(&self, k: f32) -> Option<String> {
        let mm = |x: f32| format!("{:.1}", x * 1000.);
        let in_: Vec<String> = self.off.iter().enumerate().filter_map(|(i, o)| o.filter(|o| o[1] > 0.0022 * k.max(0.6)).map(|o| format!("{} {} mm in", DIGITS[i], mm(o[1])))).collect();
        let off: Vec<String> = self.off.iter().enumerate().filter_map(|(i, o)| o.filter(|o| o[0] > 0.004 * k.max(0.6)).map(|o| format!("{} {} mm off", DIGITS[i], mm(o[0])))).collect();
        let all = self.off.iter().flatten().count();
        // The last finger may be past the end of a handle.
        // A hand laid on something round or small has fingers past it.
        if self.kind == Kind::Flat { return (!in_.is_empty()).then(|| in_.join(", ")) }
        let few = off.len() * 2 > all || off.iter().any(|o| o.starts_with("thumb")) && !matches!(self.kind, Kind::Power);
        (!in_.is_empty() || few).then(|| in_.into_iter().chain(off).collect::<Vec<_>>().join(", "))
    }
}

/// Where the hand's bone is for a thing that is at `at` (a move and a turn of its own space).
pub fn hand_at(h: &Hand, held: &Held, at: &Trs) -> Trs {
    // The hand's space at rest is from the wrist in the model's axes.
    let hand = at.then(&Trs::HERE.from(held));
    Trs { t: hand.t, r: norm(qmul(hand.r, h.rest.r)), s: [1.; 3] }
}

/// Where a thing is that a hand holds, by the hand's bone.
pub fn thing_at(h: &Hand, held: &Held, hand: &Trs) -> Trs {
    Trs { t: hand.t, r: norm(qmul(hand.r, inv(h.rest.r))), s: [1.; 3] }.then(held)
}

/// A turn round one way.
pub fn about(a: V3, degrees: f32) -> Q { if degrees == 0. { STILL } else { axis(a, degrees.to_radians()) } }
