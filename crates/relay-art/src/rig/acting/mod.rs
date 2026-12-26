//! Acting: a body told in a word what to do, planned from its own size and weight. Every act writes
//! key poses of a [`doll`], hips before chest before hands, and one performance is made of all that
//! follow each other: what one ends as the next begins from. Then the life of it is laid on: breath,
//! the small drift of a body that stands, hands that hang on their joints, feet that never slide.

// `k` is a side: of the arms, the feet and the signs at once, in one line each.
#![allow(clippy::needless_range_loop)]

pub mod beast;
mod blows;
mod scores;
pub mod clear;
pub mod doll;
mod fight;
mod gesture;
pub mod stance;
pub mod told;

use super::hand::{ready, Digits, Hand as Fingers};
use super::math::{inv, norm, qmul, slerp, turn, Trs, Q, STILL};
use super::{globals, Clip, Figure};
use crate::recipe::{Ease, Spot};
use doll::*;
use rayon::prelude::*;
use relay_mesh::math::{add, len, mul, sub, V3};
use serde::{Deserialize, Serialize};
use serde_json::json;
use stance::Stance;

/// What is done.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Serialize)]
#[serde(rename_all = "lowercase")]
pub enum What { Stance, Idle, Look, Strike, Block, Dodge, Jump, Hit, Fall, Gesture, Face }

/// One thing a body is told to do.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Play {
    pub what: What,
    #[serde(skip_serializing_if = "String::is_empty")]
    pub kind: String,
    pub seconds: Option<f64>,
    pub hold: f64,
    pub power: f64,
    /// 0 its left, 1 its right.
    pub side: Option<usize>,
    pub at: Option<Spot>,
    /// How far or how high it goes, in metres; which way, in degrees to its left.
    pub far: Option<f64>,
    pub high: Option<f64>,
    pub way: Option<f64>,
    pub stance: Option<String>,
    pub style: Option<String>,
    pub seed: u64,
    pub count: u32,
    /// The clip it stands as before the first of them.
    #[serde(skip_serializing_if = "String::is_empty")]
    pub start: String,
}

impl Default for Play {
    fn default() -> Play {
        Play { what: What::Idle, kind: String::new(), seconds: None, hold: 0., power: 1., side: None, at: None, far: None, high: None, way: None, stance: None, style: None, seed: 1, count: 1, start: String::new() }
    }
}

/// Something of note in a clip: a foot that lands, a blow's window, a cue.
#[derive(Debug, Clone, PartialEq, Serialize, Deserialize)]
pub struct Event {
    pub name: String,
    pub t: f32,
    /// How long it goes on; none for a moment.
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub long: Option<f32>,
    #[serde(default, skip_serializing_if = "Option::is_none")]
    pub bone: Option<String>,
}

pub use fight::{BLOCKS, DODGES, FALLS, STRIKES};
pub use gesture::GESTURES;
pub use stance::{STANCES, STYLES};

/// Numbers that look like chance and are the same every time.
pub struct Dice(u64);

impl Dice {
    pub fn new(seed: u64) -> Dice { Dice(seed.wrapping_mul(0x9E37_79B9_7F4A_7C15) ^ 0x5851_F42D_4C95_7F2D) }
    pub fn roll(&mut self) -> f32 {
        self.0 = self.0.wrapping_add(0x9E37_79B9_7F4A_7C15);
        let mut z = self.0;
        z = (z ^ (z >> 30)).wrapping_mul(0xBF58_476D_1CE4_E5B9);
        z = (z ^ (z >> 27)).wrapping_mul(0x94D0_49BB_1331_11EB);
        ((z ^ (z >> 31)) >> 40) as f32 / (1u64 << 24) as f32
    }
    pub fn within(&mut self, a: f32, b: f32) -> f32 { a + (b - a) * self.roll() }
}

/// What a move that is not over yet still has to do before anything else but the like of it.
type Rest = Box<dyn FnOnce(&mut Show) + Send>;

/// A performance as it is planned.
pub struct Show<'a> {
    /// How high its feet stand, where it has climbed onto something, and how the hill it stands on is turned.
    up: f32,
    hill: Option<Q>,
    pub d: Doll<'a>,
    pub s: Score,
    pub now: f64,
    /// Where it stands and faces.
    pub base: Base,
    pub stance: Stance,
    /// Its left does what is told of its right.
    pub other: bool,
    /// The pose it last had.
    pub set: Set,
    pub events: Vec<Event>,
    pub notes: Vec<String>,
    pub did: Vec<serde_json::Value>,
    /// How hard it breathes: 0 at rest, 1 out of breath.
    pub breath: Keys<1>,
    /// How much it drifts as it stands.
    pub drift: Keys<1>,
    /// Hands that have hold of a place in the world, from when to when.
    pub held: Vec<(f64, f64, usize, V3)>,
    /// Whether the body is put down on the floor by its skin, and not by its feet.
    pub lying: Keys<1>,
    pub after: Option<Rest>,
    /// Where it stood before it went for something.
    pub start: Option<(Base, [[f32; 3]; 2])>,
    pub dice: Dice,
    pub style: String,
    /// Where each foot stands: a flat foot's ankle, and the way it points.
    pub spot: [[f32; 3]; 2],
    pub looped: bool,
    /// While it strikes or wards off: a blade goes its own way.
    pub blows: Vec<[f64; 2]>,
    /// From when it goes at what it hits until it has: its hips go as the blow has them.
    pub strikes: Vec<[f64; 2]>,
    pub tossed: Vec<[f64; 2]>,
    /// While hands say something: all of it goes along with them, from this pose.
    pub along: Option<Set>,
}

/// A pose told by its arms, with what the rest of a body does as they go up: the weight to the other foot, the ribs open, the
/// shoulders with them; and never both arms quite the same.
fn along(g: &Set, s: &Set, lag: &Lag) -> (Set, Lag) {
    let (mut o, mut lag) = (*s, *lag);
    let up = [0, 1].map(|k| ((s.arm[k][1] - g.arm[k][1]) / 130.).clamp(-0.4, 1.));
    let moved = (0..2).all(|k| (0..2).map(|i| (s.arm[k][i] - g.arm[k][i]).abs()).fold(0f32, f32::max) > 12.);
    if moved && (0..2).all(|i| (s.arm[0][i] - s.arm[1][i]).abs() < 8.) {
        o.arm[1] = [s.arm[1][0] + 5., s.arm[1][1] - 8., s.arm[1][2] - 0.035, s.arm[1][3] + 5.];
        o.wrist[1][0] += 6.;
        o.wrist[1][2] += 9.;
        o.shoulder[1][0] -= 2.5;
        o.chest[1] += 3.5;
        o.chest[2] -= 1.5;
        o.head[2] += 2.5;
        o.hips[0] += 0.012;
        lag.arm[1] += 0.045;
        lag.wrist[1] += 0.03;
    }
    let (one, both) = (up[1] - up[0], up[0] + up[1]);
    o.hips[0] += 0.030 * one;
    o.pelvis[2] -= 2. * one;
    o.chest[2] += 5. * one;
    o.chest[0] -= 2.5 * both;
    o.pelvis[1] += 3. * one;
    for k in 0..2 { o.shoulder[k][0] += 5. * up[k].max(0.) }
    (o, lag)
}

fn quick(x: f32) -> f32 { let x = x.clamp(0., 1.); x * x * (3. - 2. * x) }

impl Show<'_> {
    /// Seconds of a person, as they are for a body of this size.
    pub fn s(&self, seconds: f64) -> f64 { seconds * self.d.slow }

    /// The pose told of a right-handed body, for this one.
    pub fn own(&self, s: &Set) -> Set { if self.other { s.mirrored() } else { *s } }

    /// The side meant by one told of a right-handed body.
    pub fn side(&self, k: usize) -> usize { if self.other { 1 - k } else { k } }

    /// A key pose at a time; told for a right-handed body.
    pub fn key(&mut self, t: f64, s: &Set, lag: &Lag, e: Ease) {
        let (with, lag) = match &self.along { Some(g) => along(g, s, lag), None => (*s, *lag) };
        let own = self.own(&with);
        let lag = if self.other { Lag { arm: [lag.arm[1], lag.arm[0]], wrist: [lag.wrist[1], lag.wrist[0]], ..lag } } else { lag };
        let base = self.base;
        self.s.set(t, &own, &base, &self.d, &lag, e);
        self.set = *s;
    }

    /// A foot's spot told as out from the middle in half hips, ahead in legs, and turned out.
    pub fn stood(&self, k: usize, v: [f32; 3]) -> [f32; 3] {
        let d = &self.d;
        let p = self.base.point([d.half * v[0] * SIGN[k], d.home(k)[1] - v[1] * d.leg, 0.]);
        [p[0], p[1], self.base.yaw + v[2] * SIGN[k]]
    }

    /// Kept where it is until `t`, flat or as it last was tipped.
    pub fn plant(&mut self, k: usize, t: f64) {
        let v = self.s.foot[k].last().map_or([self.spot[k][0], self.spot[k][1], 0., 0., 0., self.spot[k][2], 0.], |f| f.1);
        self.s.step(k, t, v, Ease::Stop);
    }

    /// A step from where it is to a spot: off the ball, over, and down.
    pub fn step(&mut self, k: usize, from: f64, to: f64, spot: [f32; 3], high: f32) {
        self.plant(k, from);
        let a = self.s.foot[k].last().map_or([0.; 7], |f| f.1);
        let b = spot;
        let long = (b[0] - a[0]).hypot(b[1] - a[1]) / self.d.leg;
        let turned = b[2] - a[5];
        let f = self.base.q();
        let ahead = -super::math::turn(inv(f), [b[0] - a[0], b[1] - a[1], 0.])[1] / self.d.leg;
        let mix = |x: f32| [a[0] + (b[0] - a[0]) * x, a[1] + (b[1] - a[1]) * x, a[5] + turned * x];
        let lift = self.d.leg * high * (0.35 + 1.3 * long).min(1.2);
        let push = (14. + 70. * long).min(42.).min(6. + 86. * (to - from) as f32 / self.d.slow as f32) * if ahead > -0.05 { 1. } else { 0.5 };
        // Ahead it lands on its heel, back on its toes.
        let land = if ahead > 0.12 { (-60. * ahead).max(-16.) } else if ahead < -0.1 { (-70. * ahead).min(24.) } else { 4. };
        let at = |x: f64| from + (to - from) * x;
        let m = mix(0.015);
        self.s.step(k, at(0.22), [m[0], m[1], 0.004 * self.d.leg, push, 0., m[2], 0.], Ease::Smooth);
        let m = mix(0.52);
        self.s.step(k, at(0.55), [m[0], m[1], lift, push * 0.35, 0.6, m[2], 0.], Ease::Smooth);
        let m = mix(0.985);
        self.s.step(k, at(0.88), [m[0], m[1], lift * 0.16, land, 0.2, m[2], 0.], Ease::Smooth);
        self.s.step(k, at(1.), [b[0], b[1], 0., land * 0.35, 0., b[2], 0.], Ease::Smooth);
        self.s.step(k, at(1.) + self.s(0.06), [b[0], b[1], 0., 0., 0., b[2], 0.], Ease::Stop);
        self.spot[k] = b;
        self.events.push(Event { name: "footstep".into(), t: at(1.) as f32, long: None, bone: Some(self.d.f.joints[self.d.legs[k][2]].name.clone()) });
    }

    /// A foot turned about what it stands on with its heel up, `tip` degrees: about the joint of its toes, these would sweep over the floor.
    pub fn pivot(&mut self, k: usize, t: f64, yaw: f32, tip: f32, e: Ease) {
        let d = &self.d;
        let ball = d.toes[k].map_or([0.; 3], |_| d.soles[k].stands());
        let round = |yaw: f32| super::math::turn(super::math::axis([0., 0., 1.], yaw.to_radians()), [ball[0], ball[1], 0.]);
        let s = self.spot[k];
        let b = add([s[0], s[1], 0.], sub(round(s[2]), round(yaw)));
        self.spot[k] = [b[0], b[1], yaw];
        self.s.step(k, t, [b[0], b[1], 0., tip, 0., yaw, 0.], e);
    }

    /// Its fingers, by a pose's name, on the side told of a right-handed body.
    pub fn fingers(&mut self, k: usize, t: f64, pose: &str, much: f32) {
        let d = if pose == "relaxed" { super::hand::resting(self.d.f) } else { ready(pose) };
        if let Some(d) = d { let k = self.side(k); self.s.finger(k, t, &d, much) }
    }

    pub fn event(&mut self, name: &str, t: f64, long: Option<f64>, bone: Option<usize>) {
        self.events.push(Event { name: name.into(), t: t as f32, long: long.map(|x| x as f32), bone: bone.map(|j| self.d.f.joints[j].name.clone()) });
    }

    /// What is still to be done of the move before.
    pub fn finish(&mut self) { if let Some(a) = self.after.take() { a(self) } }

    /// The hand put where the middle of what it holds, or its palm, is at a point of the world, in a pose; how far short it stays, in metres.
    pub fn hand_at(&self, k: usize, s: &mut Set, p: V3) -> f32 {
        let own = self.own(s);
        let kk = self.side(k);
        let from = self.d.shoulder(kk, &own, &self.base);
        let to = super::math::turn(inv(self.base.q()), sub(p, from));
        let far = len(to) / self.d.long(kk);
        let [az, el] = told(kk, to);
        s.arm[k] = [az, el, far.min(0.985), s.arm[k][3]];
        (far - 0.985).max(0.) * self.d.long(kk)
    }

    /// Where that hand is in a pose.
    pub fn hand_of(&self, k: usize, s: &Set) -> V3 {
        let kk = self.side(k);
        let [az, el, reach, _] = s.arm[k];
        add(self.d.shoulder(kk, &self.own(s), &self.base), turn(self.base.q(), mul(doll::way(kk, az, el), reach * self.d.long(kk))))
    }

    /// Goes to the pose it stands in, in so long.
    pub fn home(&mut self, long: f64) {
        let t = self.now;
        let st = self.stance.clone();
        // Feet that are not where the stance has them step there, one after the other.
        let mut late = 0.;
        for k in [1, 0] {
            let kk = self.side(k);
            let to = self.stood(kk, st.feet[k]);
            let off = (to[0] - self.spot[kk][0]).hypot(to[1] - self.spot[kk][1]) / self.d.leg + (to[2] - self.spot[kk][2]).abs() / 220.;
            if off > 0.03 {
                let a = t + long * (0.08 + late);
                self.step(kk, a, a + long * 0.46, to, 0.11);
                late += 0.4;
            }
        }
        self.key(t + long, &st.set, &EASILY, Ease::Stop);
        self.now = t + long;
        self.close(t + long * 0.75);
        for k in 0..2 { let kk = self.side(k); self.plant(kk, self.now) }
    }

    /// Its hands as the stance has them.
    pub fn close(&mut self, t: f64) {
        let f = self.stance.fingers;
        for (k, pose) in f.iter().enumerate() { self.fingers(k, t, pose, 1.) }
    }
}

/// The hands that have hold of a place are there, whatever the body does, its breath and its sway with it.
fn keep_hold(held: &[(f64, f64, usize, V3)], d: &Doll, t: f64, s: &mut Set, b: &Base) {
    let soft = 0.12 * d.slow;
    for &(from, to, k, p) in held {
        let w = quick((1. + ((t - from).min(to - t) / soft).min(0.)).max(0.) as f32);
        if w <= 0. { continue }
        let v = turn(inv(b.q()), sub(p, d.shoulder(k, s, b)));
        let [az, el] = told(k, v);
        for (a, z) in s.arm[k].iter_mut().zip([az, el, (len(v) / d.long(k)).min(0.985)]) { *a += (z - *a) * w }
    }
}

/// Which stance an act is done from when none is said.
fn suits(p: &Play, d: &Doll) -> &'static str {
    let armed = d.two.is_some() || d.armed(p.side.unwrap_or(1));
    match p.what {
        What::Strike | What::Block | What::Dodge | What::Hit => match p.kind.as_str() {
            "jab" | "punch" | "hook" | "uppercut" | "kick" | "roundhouse" | "knee" if !armed => "fists",
            _ if d.two.is_some() => "two_handed",
            _ if armed => "sword",
            _ => "fists",
        },
        What::Gesture if matches!(p.kind.as_str(), "shoot" | "reload") => "aim",
        What::Gesture if p.kind == "loose" => "bow",
        _ => "relaxed",
    }
}

/// How it already stands, if that is one of the stances it could be left in: where its hands, its elbows and its head are from its hips.
fn stands(g: &[Trs], d: &Doll, base: &Base, style: &str) -> Option<&'static str> {
    // Seen from the hips, the way they face: an elbow that is kept off its side says little.
    let seen = |g: &[Trs]| -> Vec<V3> {
        let to = inv(super::whole::yaw_of(qmul(g[d.pelvis].r, inv(d.rest[d.pelvis].r))));
        let part = |j: usize, k: f32| mul(super::math::turn(to, sub(g[j].t, g[d.pelvis].t)), k);
        d.arms.iter().flatten().flat_map(|a| [part(a[1], 0.5), part(a[2], 1.)]).chain(d.neck.last().map(|j| part(*j, 1.))).collect()
    };
    let now = seen(g);
    let far = |name: &str| {
        let st = stance::of(name, d, style);
        [st.set, st.set.mirrored()].into_iter().take(if d.two == Some(0) { 2 } else { 1 }).map(|set| {
            let mut o = d.f.rest();
            d.over(&mut o, &d.resolved(&set), base);
            seen(&globals(&d.f.joints, &o)).iter().zip(&now).map(|(a, b)| len(sub(*a, *b))).fold(0f32, f32::max)
        }).fold(f32::MAX, f32::min)
    };
    stance::STANCES.into_iter().map(|n| (far(n), n)).min_by(|a, b| a.0.total_cmp(&b.0)).filter(|x| x.0 < 0.16 * d.leg).map(|x| x.1)
}

/// All of the acts one after another at the end of a clip, or as one of its own (`fresh`). `first`: the pose it begins from, when it goes on from something.
pub fn play(f: &Figure, c: &mut Clip, plays: &[Play], fresh: bool, long: bool, first: Option<Vec<Trs>>) -> Result<(), String> {
    if beast::is(f) { return beast::play(f, c, plays, fresh, long, first) }
    if let Some(p) = plays.iter().find(|p| p.what == What::Strike && beast::STRIKES.contains(&p.kind.as_str()) || p.what == What::Gesture && beast::GESTURES.contains(&p.kind.as_str())) { return Err(format!("{:?} is for a body on four legs, with forefeet", p.kind)) }
    let d = Doll::new(f)?;
    // Where it stands: as it stood, or at the middle.
    let mut floor = super::roam::stands_at(c);
    let g0 = first.as_ref().map(|p| globals(&f.joints, p));
    let hill = match c.roam.under { Some(super::roam::ground::Under::Slope(s)) if g0.is_some() => Some(super::roam::ground::tilt(s)), _ => None };
    let mut base = g0.as_ref().map_or(Base { at: [0., 0., floor], yaw: 0. }, |g| {
        let yaw = super::whole::yaw_of(qmul(g[d.pelvis].r, inv(d.rest[d.pelvis].r)));
        let mid = |k: usize| g[d.legs[k][2]].t;
        let at = relay_mesh::math::lerp(mid(0), mid(1), 0.5);
        let yaw = 2. * yaw[2].atan2(yaw[3]).to_degrees();
        Base { at: [at[0], at[1], floor], yaw: if yaw > 180. { yaw - 360. } else if yaw < -180. { yaw + 360. } else { yaw } }
    });
    if let Some(q) = hill { floor = up_hill(q, base.at[0], base.at[1]); base.at[2] = floor }
    let one = &plays[0];
    let named = one.stance.clone().or_else(|| (one.what == What::Stance).then(|| one.kind.clone())).unwrap_or_else(|| {
        // A blow or a guard has its own; all else is done from however it stands.
        let own = matches!(one.what, What::Strike | What::Block) || one.what == What::Gesture && matches!(one.kind.as_str(), "shoot" | "reload" | "loose");
        let as_is = g0.as_ref().filter(|_| !own).and_then(|g| stands(g, &d, &base, plays.iter().find_map(|p| p.style.as_deref()).unwrap_or("")));
        as_is.unwrap_or_else(|| suits(one, &d)).into()
    });
    let other = one.side == Some(0) && matches!(one.what, What::Strike | What::Block) && !["jab", "kick"].contains(&one.kind.as_str()) || d.two == Some(0);
    let style = plays.iter().find_map(|p| p.style.clone()).unwrap_or_default();
    let st = stance::of(&named, &d, &style);
    let mut show = Show { up: floor, hill, s: Score::default(), now: 0., base, set: st.set, stance: st, other, events: Vec::new(), notes: Vec::new(), did: Vec::new(), breath: vec![(0., [0.], Ease::Smooth)], drift: vec![(0., [1.], Ease::Smooth)], held: Vec::new(), lying: vec![(0., [0.], Ease::Smooth)], after: None, start: None, dice: Dice::new(one.seed), style, spot: [[0.; 3]; 2], blows: Vec::new(), strikes: Vec::new(), looped: c.looped, tossed: Vec::new(), along: None, d };
    let mut ready = false;
    // In its guard already, it stands where that has its feet, its hips turned as they are in it: not half a step over.
    if let Some(g) = &g0 {
        let foot = [0, 1].map(|k| g[show.d.legs[k][2]].t);
        let (at, yaw) = (show.base.at, show.base.yaw);
        let turned = show.own(&show.stance.set).pelvis[1];
        let mut best = (0.05 * show.d.leg, show.base);
        for yaw in [yaw, yaw - turned] {
            show.base = Base { at, yaw };
            let to = [0, 1].map(|k| { let kk = show.side(k); (kk, show.stood(kk, show.stance.feet[k])) });
            let off = to.map(|(kk, v)| [foot[kk][0] - v[0], foot[kk][1] - v[1]]);
            let mean = [(off[0][0] + off[1][0]) / 2., (off[0][1] + off[1][1]) / 2.];
            let left = off.iter().map(|o| (o[0] - mean[0]).hypot(o[1] - mean[1])).fold(0f32, f32::max);
            if left < best.0 { best = (left, Base { at: [at[0] + mean[0], at[1] + mean[1], at[2]], yaw }) }
        }
        show.base = best.1;
        ready = best.0 < 0.03 * show.d.leg;
    }
    // It starts as it stands.
    let set = show.stance.set;
    for k in 0..2 {
        let kk = show.side(k);
        show.spot[kk] = match &g0 {
            Some(g) => { let j = show.d.legs[kk][2]; let q = super::whole::yaw_of(qmul(g[j].r, inv(show.d.rest[j].r))); [g[j].t[0], g[j].t[1], 2. * q[2].atan2(q[3]).to_degrees()] }
            None => show.stood(kk, show.stance.feet[k]),
        };
        let v = show.spot[kk];
        show.s.step(kk, 0., [v[0], v[1], 0., 0., 0., v[2], 0.], Ease::Stop);
    }
    show.key(0., &set, &TOGETHER, Ease::Stop);
    show.close(0.);
    // Having climbed it finds its feet; else it is quick about it.
    if first.is_some() && !ready { show.home(if c.roam.stands.is_some() { 0.75 } else { 0.45 } * show.d.slow) }
    for p in plays {
        let from = show.now;
        show.one(p)?;
        let what = serde_json::to_value(p.what).unwrap_or_default();
        show.did.push(json!({"act": what, "kind": p.kind, "from": round(from), "to": round(show.now)}));
    }
    show.finish();
    // As long as it is told, or as it takes.
    let fps = c.fps as f64;
    let whole = c.length() as f64;
    if fresh && long && whole > show.now + 0.5 / fps { show.now = whole }
    if fresh && long && whole + 0.75 / fps < show.now { return Err(format!("its acts take {:.2} s and the clip is {whole:.2} s long: give the clip no length, or the acts their `seconds`", show.now)) }
    let n = (show.now * fps).round() as usize + 1;
    let mut own = show.film(f, n, fps, first.as_deref())?;
    own.fps = c.fps;
    own.stage = c.stage.clone();
    // Fingers that pick up or put down stay out of what that is on.
    if plays.iter().any(|p| ["pick", "place"].contains(&p.kind.as_str())) { for a in show.d.arms.into_iter().flatten() { clear::over(f, &mut own, a, None, |_| 1.) } }
    let base = if fresh { 0 } else { c.frames.len() - 1 };
    let begin = base as f32 / c.fps;
    c.frames.truncate(base);
    c.free.iter_mut().for_each(|x| x.1.truncate(base));
    for (side, by) in own.free {
        match c.free.iter_mut().find(|x| x.0 == side) { Some(x) => { x.1.resize(base, 0.); x.1.extend(by) } None => { let mut v = vec![0.; base]; v.extend(by); c.free.push((side, v)) } }
    }
    c.frames.append(&mut own.frames);
    c.events.extend(show.events.iter().map(|e| Event { t: e.t + begin, ..e.clone() }));
    c.tossed.extend(show.tossed.iter().map(|w| w.map(|t| t as f32 + begin)));
    c.notes.append(&mut show.notes);
    if !c.morphs.is_empty() {
        let last = c.morphs.last().cloned().unwrap_or_default();
        c.morphs.resize(base + n, last);
    }
    super::face::lives(f, c, plays, &show.did, begin as f64);
    c.did.push(json!({"acts": show.did}));
    if show.stands() { super::taken::owe(c, 0) }
    if show.did.iter().any(|d| d["parry"] == "recorded") { super::taken::owe(c, 1) }
    Ok(())
}

fn round(t: f64) -> f64 { (t * 100.).round() / 100. }

/// Slow waves that never repeat within a clip and come round at its end, none at its start.
pub struct Waves(Vec<[f32; 3]>);

impl Waves {
    pub fn new(dice: &mut Dice, long: f64, slow: f64, fast: f64) -> Waves {
        let (a, z) = ((long / slow).round().max(1.) as i32, (long / fast).round().max(2.) as i32);
        let n = 4;
        Waves((0..n).map(|i| { let k = a as f32 + (z - a) as f32 * (i as f32 + dice.roll() * 0.7) / n as f32; [k.round().max(1.), dice.roll() * std::f32::consts::TAU, 1. / (1. + 0.7 * i as f32)] }).collect())
    }
    pub fn at(&self, u: f32) -> f32 { self.0.iter().map(|[k, p, a]| a * ((k * u * std::f32::consts::TAU + p).sin() - p.sin())).sum::<f32>() * 0.5 }
}

impl Show<'_> {
    fn one(&mut self, p: &Play) -> Result<(), String> {
        // Blows go on into each other; all else waits until it is over.
        if p.what != What::Strike { self.finish() }
        self.along = None;
        let to = p.stance.clone().or_else(|| (p.what == What::Stance).then(|| p.kind.clone()));
        if let Some(n) = to.filter(|n| *n != self.stance.name) {
            self.finish();
            self.stance = stance::of(&n, &self.d, &self.style);
            if self.now > 0. { self.home(self.d.slow * 0.6) }
        }
        match p.what {
            What::Stance => { let t = p.seconds.unwrap_or(0.) + p.hold; self.now += t }
            What::Idle => self.idle(p),
            What::Look => self.look(p)?,
            What::Strike => self.strike(p)?,
            What::Block => self.block(p),
            What::Dodge => self.dodge(p),
            What::Jump => self.jump(p),
            What::Hit => self.hurt(p),
            What::Fall => self.fall(p),
            What::Gesture => self.gesture(p)?,
            What::Face => {}
        }
        Ok(())
    }

    /// All it does is stand.
    fn stands(&self) -> bool { !self.did.is_empty() && self.did.iter().all(|d| d["act"] == "idle") }

    /// The poses of it all, each frame by itself.
    fn film(&mut self, f: &Figure, n: usize, fps: f64, first: Option<&[Trs]>) -> Result<Clip, String> {
        let long = ((n - 1) as f64 / fps).max(1e-3);
        let d = &self.d;
        // Breath: a wave whose pace is how hard it breathes, whole over a loop.
        let effort: Vec<f32> = (0..n).map(|i| super::act::along(&self.breath, i as f64 / fps, None)[0].clamp(0., 1.)).collect();
        let pace = |e: f32| (0.235 + 0.33 * e as f64) / d.slow;
        let mut beat = vec![0f64; n];
        for i in 1..n { beat[i] = beat[i - 1] + pace(effort[i]) / fps }
        let whole = if self.looped { beat[n - 1].round().max(1.) / beat[n - 1].max(1e-6) } else { 1. };
        // In over two fifths of it, out over the rest.
        let breath = |b: f64| -> f32 { let u = (b * whole).fract() as f32; if u < 0.4 { quick(u / 0.4) } else { 1. - quick((u - 0.4) / 0.6) } };
        let w: Vec<Waves> = (0..14).map(|_| Waves::new(&mut self.dice, long, 5.5, 1.3)).collect();
        // Whoever only stands does it as somebody was seen to.
        let sway = self.stands().then(|| super::taken::Sway::new(&self.style, self.dice.roll(), long, d.slow));
        let edge = 0.3 * d.slow;
        let (s, looped) = (&self.s, self.looped);
        let skin = lying::Floor::new(f, d);
        let w_ = ((0.12 * d.slow * fps).round() as i64).max(1);
        // All of it, its hips so far over from where they are planned.
        let make = |over: &[[f32; 2]]| -> Vec<Vec<Trs>> {
            let raw: Vec<(Set, Base, [Foot; 2], f32, f32)> = (0..n).into_par_iter().map(|i| {
                let t = i as f64 / fps;
                let u = (t / long) as f32;
                let (mut set, base) = s.at(t, d);
                // None of it at either end of a clip that is played once, so it joins what is before and after.
                let calm = if looped { 1. } else { quick((t.min(long - t) / edge) as f32) };
                let much = super::act::along(&self.drift, t, None)[0] * calm;
                let (b, e) = (breath(beat[i]) * calm, effort[i]);
                let deep = (0.75 + 2.1 * e) * b;
                set.chest[0] -= 1.15 * deep;
                set.hips[2] += 0.0012 * deep;
                for k in 0..2 { let late = breath((beat[i] - 0.05).max(0.)) * calm * (0.75 + 2.1 * e); set.shoulder[k][0] += 1.0 * late; set.arm[k][1] += 0.35 * late; set.arm[k][0] += 0.5 * late }
                let drift = |v: &mut f32, k: usize, a: f32| *v += w[k].at(u) * a * much;
                if let Some(x) = sway.as_ref().map(|s| s.at(t)) { for i in 0..3 { set.pelvis[i] += x[super::taken::PELVIS + i] * much; set.chest[i] += x[super::taken::CHEST + i] * much; set.head[i] += 0.6 * x[super::taken::HEAD + i] * much } } else {
                    for (i, a) in [(1, 0.9), (2, 0.45)] { drift(&mut set.pelvis[i], 1 + i, a) }
                    for (i, a) in [(0, 0.7), (1, 1.1), (2, 0.7)] { drift(&mut set.chest[i], 4 + i, a) }
                    for (i, a) in [(0, 1.0), (1, 1.6), (2, 0.9)] { drift(&mut set.head[i], 7 + i, a) }
                }
                for k in 0..2 { set.arm[k][0] += w[10 + k].at(u) * 1.3 * much; set.arm[k][1] += w[12 + k].at(u) * 0.9 * much; set.wrist[k][0] += w[11 - k].at(u) * 1.8 * much }
                let mut base = base;
                let sway = [w[0].at(u) * 0.0045 * much * d.leg, w[1].at(u) * 0.0045 * much * d.leg, 0.];
                base.at = add(base.at, add(sway, [over[i][0], over[i][1], 0.]));
                let feet = [0, 1].map(|k| s.foot_at(k, t));
                let tumble = if s.tumble.is_empty() { 0. } else { super::act::along(&s.tumble, t, None)[0] };
                let lie = super::act::along(&self.lying, t, None)[0];
                let down = if lie < 1. && tumble == 0. { d.short(&set, &base, &feet, [0, 1].map(|k| self.hill.map_or(0., |q| up_hill(q, feet[k][0], feet[k][1]) - self.up))) * (1. - lie) } else { 0. };
                (set, base, feet, tumble, down)
            }).collect();
            // The hips come down for a leg that would not reach, a little before and after it is so.
            let need: Vec<f32> = (0..n as i64).map(|i| (-w_..=w_).filter_map(|j| raw.get((i + j).max(0) as usize).map(|r| r.4)).fold(0f32, f32::max)).collect();
            let down: Vec<f32> = (0..n as i64).map(|i| { let (mut s, mut z) = (0., 0.); for j in -w_..=w_ { let g = (w_ + 1 - j.abs()) as f32; s += g * need[(i + j).clamp(0, n as i64 - 1) as usize]; z += g } s / z }).collect();
            let lay: Vec<f32> = (0..n).map(|i| super::act::along(&self.lying, i as f64 / fps, None)[0]).collect();
            let floor = self.base.at[2];
            let held = &self.held[..];
            raw.par_iter().enumerate().map(|(i, (set, base, feet, tumble, _))| {
                let mut set = *set;
                set.hips[2] -= down[i] / d.leg;
                let base = Base { at: [base.at[0], base.at[1], floor], ..*base };
                keep_hold(held, d, i as f64 / fps, &mut set, &base);
                // Its feet too are up where it has climbed to.
                let feet = &feet.map(|mut f| { f[2] += self.up; f });
                let mut p = d.pose(&set, &base, feet, *tumble);
                if lay[i] > 0. { skin.put(d, &mut p, floor, lay[i]) } else { skin.arms(d, &mut p, floor) }
                if feet.iter().any(|f| f[6] > 0.02) { skin.legs(d, &mut p, floor) }
                // On a hill all its feet do is turned as that is.
                if let Some(q) = self.hill {
                    let g = globals(&f.joints, &p);
                    for l in &d.legs { let j = l[2]; super::act::bend(f, &mut p, *l, add(self.base.at, turn(q, sub(g[j].t, self.base.at))), None, 1., 0.); super::act::turned_to(f, &mut p, j, norm(qmul(q, g[j].r)), 1.) }
                }
                p
            }).collect()
        };
        let mut over = vec![[0f32; 2]; n];
        let mut frames = make(&over);
        // A blow that carries both arms round to a side takes its weight past its feet: its hips go the other way for that, but not as it hits.
        if !self.blows.is_empty() && !looped && self.hill.is_none() && self.up == 0. && self.s.tumble.is_empty() {
            let near = |i: usize, w: &[f64; 2]| { let t = i as f64 / fps; quick(((w[0] - t).max(t - w[1]) / (0.14 * d.slow)).clamp(0., 1.) as f32) };
            let ends = |i: usize| quick((i.min(n - 1 - i) as f64 / fps / (0.3 * d.slow)).min(1.) as f32);
            let lead = (0.3 * d.slow * fps).round().max(1.) as usize;
            for _ in 0..2 {
                let mut own = Clip { fps: fps as f32, frames: frames.clone(), ..Clip::default() };
                super::feet::helpers(f, &mut own);
                if !super::go::carried(f, &own, &d.rest, d.size, d.slow, &mut over, lead, &|i| self.strikes.iter().map(|w| near(i, w)).fold(ends(i), f32::min)) { break }
                frames = make(&over);
            }
        }
        // From how it was, its feet where they are planned all the while: mixed joint by joint one that stands would slide.
        let lead = first.map_or(0, |_| (0.4 * d.slow * fps).round().max(1.) as usize).min(n);
        if let Some(a) = first {
            let was = globals(&f.joints, a);
            let begins = globals(&f.joints, &frames[0]);
            // How far each foot was from that at first, and how far each hip is over what its leg reaches.
            let mut to: Vec<[Trs; 2]> = Vec::with_capacity(lead);
            let mut over = vec![0f32; n];
            for (i, p) in frames.iter_mut().enumerate().take(lead) {
                let x = quick(i as f32 / lead as f32);
                let g = globals(&f.joints, p);
                p.iter_mut().zip(a).for_each(|(p, a)| *p = a.mix(p, x));
                let own = d.legs.map(|l| { let (j, off) = (l[2], sub(was[l[2]].t, begins[l[2]].t)); let r = qmul(was[j].r, inv(begins[j].r)); Trs { t: add(g[j].t, relay_mesh::math::mul(off, 1. - x)), r: norm(qmul(slerp(r, STILL, x), g[j].r)), s: [1.; 3] } });
                let now = globals(&f.joints, p);
                for (l, to) in d.legs.iter().zip(&own) {
                    // As straight as it was, or all but.
                    let (hip, long) = (now[l[0]].t, len(sub(was[l[0]].t, was[l[2]].t)).clamp(d.leg * 0.997, d.leg * 0.9995));
                    let flat = (hip[0] - to.t[0]).hypot(hip[1] - to.t[1]).min(long);
                    over[i] = over[i].max(hip[2] - to.t[2] - (long * long - flat * flat).sqrt());
                }
                to.push(own);
            }
            let up = f.joints[d.pelvis].parent;
            for (i, (p, to)) in frames.iter_mut().zip(&to).enumerate() {
                // Lower, a little before and after it must be, but not before it begins.
                let w = w_.min(i as i64);
                let low = |i: i64| (-w..=w).map(|j| over[(i + j).clamp(0, n as i64 - 1) as usize]).fold(0f32, f32::max);
                let by = (-w..=w).map(|j| low(i as i64 + j)).sum::<f32>() / (2 * w + 1) as f32;
                if by > 0. { let g = globals(&f.joints, p); let at = Trs { t: sub(g[d.pelvis].t, [0., 0., by]), ..g[d.pelvis] }; p[d.pelvis] = up.map_or(at, |u| at.from(&g[u])) }
                for (l, to) in d.legs.iter().zip(to) { super::act::bend(f, p, *l, to.t, None, 1., 0.); super::act::turned_to(f, p, l[2], to.r, 1.) }
            }
        }
        let mut own = Clip { fps: fps as f32, frames, looped: self.looped, ..Clip::default() };
        self.hands(f, &mut own, long);
        // So do its fingers begin as they were.
        if let Some(a) = first {
            for k in (0..2).filter(|k| own.free.iter().any(|x| x.0 == *k)) {
                let Some(hand) = self.d.arms[k].map(|a| a[2]) else { continue };
                let digits: Vec<usize> = (0..f.joints.len()).filter(|j| *j != hand && super::motion::under(f, *j, hand)).collect();
                for (i, p) in own.frames.iter_mut().enumerate().take(lead) { let x = quick(i as f32 / lead as f32); digits.iter().for_each(|j| p[*j] = a[*j].mix(&p[*j], x)) }
            }
        }
        // A blow begins and ends as its guard is, which other clips blend with: none of its own way round goes into that.
        let ends = |t: f64| if self.looped || self.blows.is_empty() { 1. } else { quick((t.min((n - 1) as f64 / fps - t) / (0.13 * self.d.slow)) as f32) };
        let much: Vec<f32> = (0..n).map(|i| { let t = i as f64 / fps; self.blows.iter().map(|w| quick(((w[0] - t).max(t - w[1]) / (0.08 * self.d.slow)) as f32)).fold(ends(t), f32::min) }).collect();
        let armed = [0, 1].map(|k| f.holds.iter().any(|h| h.hand.side == k && h.on.is_some()));
        clear::hands(f, &mut own.frames, own.fps, own.looped, [self.d.two.is_some(); 2], |k, i| if armed[k] { much[i] } else { 1. });
        super::feet::helpers(f, &mut own);
        Ok(own)
    }

    /// The fingers of hands that hold nothing and that `f.hand()` gave no pose, never quite still.
    fn hands(&mut self, f: &Figure, c: &mut Clip, long: f64) {
        let fps = c.fps as f64;
        for k in 0..2 {
            if self.s.fingers[k].is_empty() || f.holds.iter().any(|h| h.hand.side == k) { continue }
            let name = ["hand_l", "hand_r"][k];
            let Ok(h) = Fingers::of(f, name, &[]) else { continue };
            if !h.has_fingers() { continue }
            let w: Vec<Waves> = (0..5).map(|_| Waves::new(&mut self.dice, long, 5., 1.6)).collect();
            let keys = &self.s.fingers[k];
            let mut free = vec![0f32; c.frames.len()];
            let rest = &self.d.rest;
            let looped = c.looped;
            c.frames.par_iter_mut().zip(&mut free).enumerate().for_each(|(i, (p, free))| {
                let t = i as f64 / fps;
                let v = super::act::along(keys, t, None);
                let calm = if looped { 1. } else { quick((t.min(long - t) / 0.3) as f32) };
                let mut d: Digits = std::array::from_fn(|a| std::array::from_fn(|b| v[a * 5 + b]));
                // The little finger closes first and opens last.
                for (a, x) in d.iter_mut().enumerate() { let e = w[a].at((t / long) as f32) * calm * 2.2; x[0] += e; x[2] += e * 1.4; }
                super::hand::held_in(&mut d);
                *free = v[25].clamp(0., 1.);
                h.onto(f, rest, p, &d, |_| *free);
            });
            c.free.push((k, free));
        }
    }
}

mod lying;

/// How high a hill turned so is at a place.
fn up_hill(q: Q, x: f32, y: f32) -> f32 { let n = turn(q, [0., 0., 1.]); -(n[0] * x + n[1] * y) / n[2].max(0.05) }

/// The way from one place to another, in degrees to the left of straight ahead.
pub fn toward(from: V3, to: V3) -> f32 { let v = sub(to, from); v[0].atan2(-v[1]).to_degrees() }
