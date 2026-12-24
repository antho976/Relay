//! A body that is not on a floor, moment by moment: where its hips are and how they are turned, however that
//! is, its limbs told round their own joints or held to a place, or going from one hold to the next. Where a
//! limb would not reach what it holds the hips give way, softly, over the frames round it.

use super::super::acting::doll::{Doll, Keys, SIGN};
use super::super::act::{along, bend, give, turned_to};
use super::super::hand::{self, Digits, Hand};
use super::super::math::{axis, between, inv, norm, qmul, slerp, turn, Trs, Q};
use super::super::parts::{self, Kind};
use super::super::settle::Joints;
use super::super::stage::Stage;
use super::super::{globals, Clip};
use crate::recipe::Ease;
use rayon::prelude::*;
use relay_mesh::math::{add, cross, dot, len, lerp, mul, sub, unit, V3};

pub const LEFT: V3 = [1., 0., 0.];
pub const AHEAD: V3 = [0., -1., 0.];
pub const UP: V3 = [0., 0., 1.];

pub fn deg(a: V3, d: f32) -> Q { axis(a, d.to_radians()) }

/// Turned to its left, tipped to its left, leant forward: in that order from the outside, as a pelvis is told.
pub fn turned([lean, left, tip]: [f32; 3]) -> Q { norm(qmul(deg(UP, left), qmul(deg([0., 1., 0.], tip), deg(LEFT, lean)))) }

/// From nothing to all, starting and ending still.
pub fn ease(x: f64) -> f64 { let x = x.clamp(0., 1.); x * x * x * (x * (6. * x - 15.) + 10.) }

/// The turn that takes one way to another and what is across it along.
pub fn framed((d0, l0): (V3, V3), (d, l): (V3, V3)) -> Q {
    let (d0, d) = (unit(d0), unit(d));
    let q = between(d0, d);
    let flat = |v: V3| sub(v, mul(d, dot(v, d)));
    let (u, v) = (flat(turn(q, l0)), flat(l));
    if len(u) < 1e-4 || len(v) < 1e-4 { return q }
    let (u, v) = (unit(u), unit(v));
    norm(qmul(axis(d, dot(cross(u, v), d).atan2(dot(u, v))), q))
}

/// Something a hand or a foot is on for a while.
#[derive(Clone, Copy, Debug)]
pub struct Hold {
    pub from: f64,
    pub to: f64,
    /// The wrist or the ankle there, and how the hand or the foot is turned from rest.
    pub at: Trs,
    /// Which way its elbow or its knee goes.
    pub out: V3,
    /// A foot's toes bent up from it, in degrees; how far a hand's fingers are closed, from 0 to 1.
    pub bent: f32,
    /// How far off the straight way it goes from here to the next, at the middle of it.
    pub over: V3,
    /// Off to which side it leaves for its own swing, where that is not where it came from.
    pub off: Option<V3>,
    /// The side it comes in from out of its own swing, where that is not `over`.
    pub come: Option<V3>,
    /// On its way to the next it goes round its own joint as told, and not straight there.
    pub loose: bool,
    /// The next is a rung or a top: off this one first, up past the next by so much, then in over it and down.
    pub past: f32,
    /// How long it takes from round its own joint to here, and from here to there.
    pub near: f64,
    /// What a hand's fingers do on it and just before, where that is not what the whole performance says.
    pub fingers: Option<(Digits, Digits)>,
    /// How much it is between two holds and at neither.
    pub free: f32,
    /// A bar, by the way it goes and how high over it a hand comes and goes: down on it and up off it, never across.
    pub bar: Option<(V3, f32)>,
}

impl Hold {
    pub fn new(from: f64, to: f64, at: Trs, out: V3) -> Hold { Hold { from, to, at, out, bent: 0., over: [0.; 3], off: None, come: None, loose: false, past: 0., near: NEAR, fingers: None, free: 0., bar: None } }
}

/// One stand of a foot that rolls over its sole: where its flat ankle is over the ground, that ground's height with it.
#[derive(Clone, Copy, Debug)]
pub struct Step {
    pub from: f64,
    pub to: f64,
    pub at: V3,
    pub yaw: f32,
    /// How it is tipped as it lands and as it leaves, heel up above zero, and how it hangs on its way to the next.
    pub strike: f32,
    pub push: f32,
    pub hang: f32,
    /// From when in its stand the heel comes up.
    pub heel: f64,
    /// How much it is lifted on its way to the next, and how much more to be clear of what lies between.
    pub lift: f32,
    pub clear: f32,
    /// On its way to the next it goes round its hip as told, and takes so long from here and to there.
    pub free: Option<f64>,
    /// How far ahead of the ankle what it stands on ends, where that is behind the ball: it tips over that edge.
    pub edge: Option<f32>,
}

impl Step {
    pub fn new(from: f64, to: f64, at: V3) -> Step { Step { from, to, at, yaw: 0., strike: -12., push: 34., hang: 4., heel: 0.6, lift: 0.05, clear: 0., free: None, edge: None } }

    /// The ankle of it tipped so, on the spot.
    fn tipped(&self, d: &Doll, k: usize, tip: f32) -> V3 {
        let [back, up] = match self.edge {
            Some(e) => { let ([_, high], (s, c)) = (d.soles[k].roll(0.), tip.to_radians().sin_cos()); [e * (c - 1.) - high * s, e * s + high * c] }
            None => d.soles[k].roll(f64::from(tip)),
        };
        add(self.at, add(turn(deg(UP, self.yaw), [0., back, 0.]), [0., 0., up]))
    }

    /// The foot flat on it.
    pub fn flat(&self, d: &Doll, k: usize) -> Trs { Trs { t: self.tipped(d, k, 0.), r: self.turned(0.), s: [1.; 3] } }

    fn turned(&self, tip: f32) -> Q { norm(qmul(deg(UP, self.yaw), deg(LEFT, tip))) }

    /// Which way its knee goes.
    fn knee(&self, k: usize) -> V3 { turn(deg(UP, self.yaw + 5. * SIGN[k]), AHEAD) }

    fn stood(&self, d: &Doll, k: usize, t: f64) -> Hold {
        let p = ((t - self.from) / (self.to - self.from).max(1e-6)).clamp(0., 1.);
        let land = (0.13 * d.slow / (self.to - self.from).max(0.2)).min(0.25);
        let tip = if p < land { self.strike * (1. - ease(p / land)) as f32 } else if p > self.heel { self.push * ease((p - self.heel) / (1. - self.heel) * 0.5) as f32 * 2. } else { 0. };
        Hold { bent: if self.edge.is_some() { 0. } else { tip.max(0.) }, ..Hold::new(self.from, self.to, Trs { t: self.tipped(d, k, tip), r: self.turned(tip), s: [1.; 3] }, self.knee(k)) }
    }

    /// On its way to the next, `x` of the time gone.
    fn swung(&self, d: &Doll, k: usize, n: &Step, x: f64) -> Hold {
        let y = ease(x) as f32;
        let x_ = x as f32;
        // It hangs in between, and is ready for the ground before it is there.
        let tip = along(&[(0., [self.push], Ease::Smooth), (0.5, [self.hang], Ease::Smooth), (0.9, [n.strike], Ease::Smooth), (1., [n.strike], Ease::Smooth)], x, None)[0];
        let (a, b) = (self.tipped(d, k, self.push), n.tipped(d, k, n.strike));
        let rise = b[2] - a[2];
        // Up first where it goes up, down last where it goes down.
        let up = if rise > 0. { 1. - (1. - x_).powi(3) } else { x_.powi(3) };
        let up = y + (up - y) * (rise.abs() / (0.12 * d.size)).min(1.);
        let hump = (std::f32::consts::PI * x_).sin().max(0.);
        let low = d.soles[k].clear(f64::from(tip), 0.);
        let flat = d.soles[k].clear(f64::from(self.push), 0.) * (1. - y) + d.soles[k].clear(f64::from(n.strike), 0.) * y;
        let z = a[2] + rise * up + self.lift * 4.55 * x_.powf(1.2 - 0.4 * (rise / (0.10 * d.size)).clamp(0., 1.)) * (1. - x_) + self.clear * hump.powf(0.6) + (low - flat) * hump;
        // Off a stair's edge it draws back before it goes on.
        let steep = (rise / (0.10 * d.size)).clamp(0., 1.) * if self.push > 44. { 0.4 } else { 1. };
        // Onto one it is over its place first and then comes down: else it skims the tread.
        let y = if steep > 0. { ease(x * (1. + 0.16 * f64::from(steep.min(1.)))) as f32 } else { y };
        let mut at = lerp(a, b, y.powf(1. + 0.5 * steep) - 0.055 * steep * (std::f32::consts::PI * (x_ / 0.5).min(1.)).sin().powi(2));
        at[2] = z;
        let q = norm(qmul(slerp(deg(UP, self.yaw), deg(UP, n.yaw), y), deg(LEFT, tip)));
        // Its toes are bent back by then as the floor will have them.
        let bent = if self.edge.is_some() { 0. } else { self.push.max(0.) * (1. - ease(x / 0.35) as f32) }.max(if n.edge.is_some() { 0. } else { n.strike.max(0.) * ease((x - 0.7) / 0.3) as f32 });
        Hold { bent, ..Hold::new(self.to, n.from, Trs { t: at, r: q, s: [1.; 3] }, unit(lerp(self.knee(k), n.knee(k), y))) }
    }
}

/// An arm that hangs.
pub const HANG: [f32; 4] = [5., 9., 0.965, 6.];

/// How long before it takes hold a limb is on its way there, and after it lets go.
pub const NEAR: f64 = 0.28;

/// A whole performance: what each part does over time. Hips and holds are in the world.
#[derive(Clone, Default)]
pub struct Part {
    pub seconds: f64,
    /// It goes round: its keys do, moved on by how far it goes in one.
    pub round: bool,
    pub goes: V3,
    pub hips: Keys<3>,
    pub pelvis: Keys<3>,
    pub chest: Keys<3>,
    /// Where it looks: down, to its left, tipped to its left, in the world.
    pub head: Keys<3>,
    pub root: Keys<3>,
    pub yaw: Keys<1>,
    pub shoulder: [Keys<2>; 2],
    /// Round the shoulder, in the chest's own space, from hanging: forward (180 overhead, below zero behind), out to the
    /// side, how far out of its length, the elbow swung out.
    pub arm: [Keys<4>; 2],
    pub wrist: [Keys<3>; 2],
    /// Which way the elbow goes, in the chest's own space, and how much of that there is.
    pub elbow: [Keys<4>; 2],
    /// Round the hip, in the pelvis's own space: forward, outward, the knee turned out, the knee bent, the toes pointed.
    pub leg: [Keys<5>; 2],
    /// Other bones that beat, wings: bent as a chest is told, in the body's own space.
    pub more: Vec<(usize, Keys<3>)>,
    /// Left hand, right hand, left foot, right foot.
    pub holds: [Vec<Hold>; 4],
    /// Feet that step: these instead of holds.
    pub steps: [Vec<Step>; 2],
    /// What a hand does with its fingers where it holds nothing, and as it holds.
    pub open: [Option<Digits>; 2],
    pub shut: [Option<Digits>; 2],
    /// Open to take hold, on its way there and off it.
    pub wide: [Option<Digits>; 2],
    /// How far a limb may be stretched, of its length.
    pub most: [f32; 2],
    pub calm: f64,
    /// It goes over what stands there: where it would be in it, it goes higher, and not back.
    pub over: bool,
}

pub fn key<const N: usize>(k: &mut Keys<N>, t: f64, v: [f32; N]) { put(k, t, v, Ease::Smooth) }

pub fn put<const N: usize>(k: &mut Keys<N>, t: f64, v: [f32; N], e: Ease) {
    let i = k.iter().filter(|x| x.0 < t - 1e-6).count();
    if k.get(i).is_some_and(|x| (x.0 - t).abs() <= 1e-6) { k[i] = (t, v, e) } else { k.insert(i, (t, v, e)) }
}

/// A body at one moment.
#[derive(Clone)]
struct Now {
    root: Trs,
    hips: V3,
    pelvis: Q,
    chest: [f32; 3],
    gaze: Q,
    more: Vec<Q>,
    shoulder: [[f32; 2]; 2],
    arm: [([f32; 4], [f32; 3], [f32; 4]); 2],
    leg: [[f32; 5]; 2],
    /// What each limb is held to, and how much.
    held: [Option<(Hold, f32)>; 4],
    /// What the fingers of each hand do.
    digits: [Digits; 2],
}

impl Part {
    pub fn new(seconds: f64) -> Part { Part { seconds, most: [0.985, 0.985], calm: 0.10, ..Part::default() } }

    fn at<const N: usize>(&self, k: &Keys<N>, t: f64, none: [f32; N]) -> [f32; N] {
        if k.is_empty() { return none }
        along(k, t, self.round.then_some(self.seconds))
    }

    /// The same of a place, which a loop moves on.
    fn place(&self, k: &Keys<3>, t: f64) -> V3 {
        if k.is_empty() { return [0.; 3] }
        if !self.round { return along(k, t, None) }
        let gone = |t: f64| mul(self.goes, (t / self.seconds) as f32);
        let own: Keys<3> = k.iter().map(|(t, v, e)| (*t, sub(*v, gone(*t)), *e)).collect();
        add(along(&own, t, Some(self.seconds)), gone(t))
    }

    /// All that a limb holds, before and after of what goes round too.
    pub fn held(&self, limb: usize) -> Vec<Hold> {
        let h = &self.holds[limb];
        let moved = |h: &Hold, n: i64| { let by = n as f64 * self.seconds; Hold { from: h.from + by, to: h.to + by, at: Trs { t: add(h.at.t, mul(self.goes, n as f32)), ..h.at }, ..*h } };
        if self.round { (-1..=1).flat_map(|n| h.iter().map(move |h| (h, n))).map(|(h, n)| moved(h, n)).collect() } else { h.clone() }
    }

    /// Where a limb is held, and how much: all where it holds, and on its way from hold to hold.
    fn hold(&self, d: &Doll, limb: usize, t: f64) -> Option<(Hold, f32)> {
        if limb > 1 && !self.steps[limb - 2].is_empty() { return self.step(d, limb - 2, t) }
        let all = self.held(limb);
        let k = all.iter().rposition(|h| h.from <= t + 1e-9);
        let next = all.get(k.map_or(0, |k| k + 1));
        // Out of its own swing it comes in to a hold from the side that `over` says, and leaves it to that side.
        let by = |h: &Hold, much: f64| (much > 0.).then(|| (Hold { at: Trs { t: add(h.at.t, mul(h.over, 1. - much as f32)), ..h.at }, ..*h }, much as f32));
        let onto = |h: &Hold, much: f64| by(&Hold { over: h.come.unwrap_or(h.over), ..*h }, much);
        let left = |h: &Hold, much: f64| by(&Hold { over: h.off.unwrap_or(h.over), ..*h }, much);
        let Some(a) = k.map(|k| all[k]) else { return next.and_then(|n| onto(n, ease(1. - (n.from - t) / n.near))) };
        if t <= a.to { return Some((a, 1.)) }
        let Some(b) = next else { return left(&a, 1. - ease((t - a.to) / a.near)) };
        let x = (t - a.to) / (b.from - a.to).max(1e-6);
        if a.loose {
            // Off it, round its own joint, and onto the next.
            let near = |n: f64| n.min((b.from - a.to) * 0.5);
            let (off, on) = (1. - ease((t - a.to) / near(a.near)), ease(1. - (b.from - t) / near(b.near)));
            return if off > on { left(&a, off) } else { onto(b, on) };
        }
        let y = ease(x) as f32;
        let arc = (std::f64::consts::PI * x).sin() as f32;
        let t_ = if a.past > 0. {
            let part = |from: f64, to: f64| ease((x - from) / (to - from)) as f32;
            let (up, in_) = (part(0.04, 0.66), part(0.50, 0.96));
            let to = [a.at.t[0] + (b.at.t[0] - a.at.t[0]) * y, a.at.t[1] + (b.at.t[1] - a.at.t[1]) * in_, a.at.t[2] + (b.at.t[2] - a.at.t[2]) * up + a.past * part(0.34, 0.64) * (1. - part(0.78, 1.))];
            add(to, mul(a.over, part(0., 0.36) * (1. - part(0.50, 0.96))))
        } else { add(lerp(a.at.t, b.at.t, y), mul(a.over, arc)) };
        let at = Trs { t: t_, r: slerp(a.at.r, b.at.r, y), s: [1.; 3] };
        // Toes hang.
        let bent = a.bent + (b.bent - a.bent) * y;
        Some((Hold { from: a.to, to: b.from, at, out: unit(lerp(a.out, b.out, y)), bent, over: [0.; 3], off: None, come: None, loose: false, past: 0., near: NEAR, fingers: None, free: ease(x.min(1. - x) / 0.35) as f32, bar: None }, 1.))
    }

    /// All stands of a foot, those before and after of one that goes round too.
    fn stands(&self, k: usize) -> Vec<Step> {
        let s = &self.steps[k];
        if !self.round { return s.clone() }
        (-1..=1).flat_map(|n| s.iter().map(move |s| { let by = n as f64 * self.seconds; Step { from: s.from + by, to: s.to + by, at: add(s.at, mul(self.goes, n as f32)), ..*s } })).collect()
    }

    fn step(&self, d: &Doll, k: usize, t: f64) -> Option<(Hold, f32)> {
        let all = self.stands(k);
        let i = all.iter().rposition(|s| s.from <= t + 1e-9).unwrap_or(0);
        let a = all.get(i)?;
        if t <= a.to { return Some((a.stood(d, k, t), 1.)) }
        let next = all.get(i + 1);
        if let Some(near) = a.free {
            let off = 1. - ease((t - a.to) / near);
            let on = next.map_or(0., |n| ease(1. - (n.from - t) / near));
            return if off > on { Some((a.stood(d, k, a.to), off as f32)) } else { next.map(|n| (n.stood(d, k, n.from), on as f32)) }.filter(|x| x.1 > 0.);
        }
        Some(match next { Some(n) => (a.swung(d, k, n, (t - a.to) / (n.from - a.to).max(1e-6)), 1.), None => (a.stood(d, k, t), 1.) })
    }

    /// Every step lifted over what lies on its way.
    pub fn cleared(&mut self, d: &Doll, ground: &super::ground::Ground) {
        for k in 0..2 {
            let all = self.stands(k);
            let own = self.steps[k].len();
            let first = if self.round { own } else { 0 };
            let rim = d.soles[k].rim();
            for i in first..first + own {
                let (Some(a), Some(b)) = (all.get(i), all.get(i + 1)) else { continue };
                if a.free.is_some() { continue }
                let mut most = 0f32;
                for j in 3..46 {
                    let x = f64::from(j) / 48.;
                    let hump = (std::f64::consts::PI * x).sin().powf(0.6) as f32;
                    let h = a.swung(d, k, b, x);
                    for v in d.soles[k].tipped(&rim, 0., 0.) {
                        let p = add(h.at.t, turn(h.at.r, v));
                        if let Some(z) = ground.high(p[0], p[1], a.at[2].max(b.at[2]) + 0.3 * d.size) { most = most.max((z + 0.018 * d.size * hump - p[2]) / hump) }
                    }
                }
                self.steps[k][i - first].clear = most.min(0.4 * d.size);
            }
        }
    }

    fn now(&self, d: &Doll, t: f64) -> Now {
        let q = turned(self.at(&self.pelvis, t, [0.; 3]));
        Now {
            root: Trs { t: self.place(&self.root, t), r: deg(UP, self.at(&self.yaw, t, [0.])[0]), s: [1.; 3] },
            hips: self.place(&self.hips, t),
            pelvis: q,
            chest: self.at(&self.chest, t, [0.; 3]),
            gaze: turned(self.at(&self.head, t, [0.; 3])),
            more: self.more.iter().map(|(_, k)| turned(self.at(k, t, [0.; 3]))).collect(),
            shoulder: [0, 1].map(|k| self.at(&self.shoulder[k], t, [0.; 2])),
            arm: [0, 1].map(|k| (self.at(&self.arm[k], t, HANG), self.at(&self.wrist[k], t, [8., 0., 10.]), self.at(&self.elbow[k], t, [0.; 4]))),
            leg: [0, 1].map(|k| self.at(&self.leg[k], t, [0.; 5])),
            held: [0, 1, 2, 3].map(|l| self.hold(d, l, t)),
            digits: [0, 1].map(|k| self.fingers(k, t)),
        }
    }

    /// How much a hand is on something or on its way there, and so not on what the figure has it carry.
    pub fn busy(&self, k: usize, t: f64) -> f32 {
        self.held(k).iter().map(|h| (ease(1.3 * (1. + (t - h.from) / h.near)) * ease(1.3 * (1. + (h.to - t) / h.near))) as f32).fold(0., f32::max)
    }

    /// What a hand does with its fingers: it opens on its way to a hold, closes as it gets there and opens as it goes,
    /// each in a tenth of a second or so.
    fn fingers(&self, k: usize, t: f64) -> Digits {
        let mut own = self.open[k].or_else(|| hand::ready("relaxed")).unwrap_or_default();
        for h in self.held(k) {
            let Some((shut, wide)) = h.fingers.or(self.shut[k].zip(self.wide[k])) else { continue };
            let (from, to) = ((t - h.from) / h.near, (h.to - t) / h.near);
            let on = (ease(1.3 * (1. + from)) * ease(1.3 * (1. + to))) as f32;
            if on <= 0. { continue }
            own = hand::mix(&own, &wide, on);
            own = hand::mix(&own, &shut, h.bent * ease((t - h.from + 0.02) / 0.13).min(1. - ease((t - h.to + 0.09) / 0.13)) as f32);
        }
        own
    }

    /// All of it as poses. The hips give way where a limb would not reach, and where the body, as thick as this one
    /// is, would be in what stands there.
    pub fn poses(&self, d: &Doll, hands: &[Option<Hand>; 2], fps: f64, solid: &Stage) -> Vec<Vec<Trs>> {
        let n = (self.seconds * fps).round().max(1.) as usize + 1;
        let time = |i: usize| i as f64 / (n - 1) as f64 * self.seconds;
        let mut now: Vec<Now> = (0..n).map(|i| self.now(d, time(i))).collect();
        // Spread over the frames round it, so that nothing jerks.
        let soft = |need: &[V3], calm: f64| -> Vec<V3> {
            let wide = (calm * fps).round() as i64;
            let get = |k: i64| -> V3 { if self.round { need[k.rem_euclid(n as i64 - 1) as usize] } else { need[k.clamp(0, n as i64 - 1) as usize] } };
            (0..n as i64).map(|i| {
                let (mut s, mut all) = ([0f32; 3], 0f32);
                for k in -2 * wide..=2 * wide { let w = (-(k as f32 / wide.max(1) as f32).powi(2)).exp(); s = add(s, mul(get(i + k), w)); all += w }
                mul(s, 1. / all)
            }).collect()
        };
        let reach = |now: &mut Vec<Now>| for pass in 0..4 {
            let need: Vec<V3> = now.par_iter().map(|w| self.short(d, w)).collect();
            if need.iter().all(|v| len(*v) < 5e-4) { break }
            // The last of it is not eased: what is held is held.
            for (w, v) in now.iter_mut().zip(soft(&need, if pass == 3 { 0. } else { self.calm })) { w.hips = add(w.hips, mul(v, if pass == 0 { 1.15 } else { 1. })) }
        };
        reach(&mut now);
        let parts = if solid.things.is_empty() { Vec::new() } else { parts::of(d.f) };
        if let (false, Ok(j)) = (parts.is_empty(), Joints::new(d.f, &parts)) {
            for _ in 0..8 {
                let need: Vec<[V3; 5]> = now.par_iter().map(|w| self.inside(d, w, &self.pose(d, hands, w), &parts, &j, solid)).collect();
                if need.iter().flatten().all(|v| len(*v) < 0.004 * d.size) { break }
                let soft = [0, 1, 2, 3, 4].map(|k| soft(&need.iter().map(|n| n[k]).collect::<Vec<_>>(), self.calm * 1.4));
                for (i, w) in now.iter_mut().enumerate() {
                    w.hips = add(w.hips, mul(soft[0][i], 1.7));
                    for (l, own) in soft.iter().enumerate().skip(1) { let (k, v) = ((l - 1) % 2, own[i]); if len(v) > 1e-4 { w.leg[k] = moved(d, k, w.pelvis, w.leg[k], l > 2, mul(v, 1.7)) } }
                }
                reach(&mut now);
            }
        }
        let mut out: Vec<Vec<Trs>> = now.par_iter().map(|w| self.pose(d, hands, w)).collect();
        if self.round { let first = out[0].clone(); let root = out[n - 1][0]; out[n - 1] = first; out[n - 1][0] = root }
        out
    }

    /// Which way and how far its hips must go, and each knee and then each foot of a leg that nothing holds, to be out of what stands there.
    fn inside(&self, d: &Doll, w: &Now, pose: &[Trs], parts: &[parts::Part], j: &Joints, solid: &Stage) -> [V3; 5] {
        let by = j.moves(&globals(&d.f.joints, pose));
        let mut out = [[0f32; 3]; 5];
        for p in parts {
            let side = usize::from(p.name.ends_with("_r"));
            let held = w.held[2 + side].map_or(0., |h| h.1);
            let (who, much) = match p.kind {
                Kind::Hand | Kind::Elbow => continue,
                // One that is held goes where it is held, its knee with the hips.
                Kind::Foot if held > 0.3 => continue,
                Kind::Knee if held > 0.5 => (0, 1.6),
                Kind::Knee => (1 + side, 1.),
                Kind::Foot => (3 + side, 1.),
                _ => (0, 1.),
            };
            let deep = parts::Part::at(&p.skin, &by).into_iter().filter_map(|p| solid.off(p, 0.01).filter(|o| o.far < 0.).map(|o| (p, o))).min_by(|a, b| a.1.far.total_cmp(&b.1.far));
            let Some((at, o)) = deep else { continue };
            let push = if self.over { [0., 0., solid.things[o.of - 1].mesh.bounds().map_or(0., |b| b.1[2]) - at[2] + 0.004 * d.size] } else { mul(o.out, 0.004 * d.size - o.far) };
            // The most that any of them asks, each way.
            for k in 0..3 { let v = (push[k] * much).clamp(-0.12 * d.size, 0.12 * d.size); if v.abs() > out[who][k].abs() { out[who][k] = v } }
        }
        out
    }

    /// Which way and how far the hips must go for all that is held to be in reach.
    fn short(&self, d: &Doll, w: &Now) -> V3 {
        if w.held.iter().all(Option::is_none) { return [0.; 3] }
        let mut o = d.f.rest();
        o[0] = Trs { t: add(w.root.t, turn(w.root.r, o[0].t)), r: norm(qmul(w.root.r, o[0].r)), s: o[0].s };
        d.borne(&mut o, w.hips, w.pelvis, w.chest, w.shoulder);
        let g = globals(&d.f.joints, &o);
        let mut limbs: Vec<(V3, V3, f32)> = Vec::new();
        for k in 0..2 {
            if let (Some((h, x)), Some(a)) = (w.held[k], d.arms[k]) { if x > 0.98 { limbs.push((g[a[0]].t, h.at.t, d.long(k) * self.most[0])) } }
            if let Some((h, x)) = w.held[2 + k] { if x > 0.98 { limbs.push((g[d.legs[k][0]].t, h.at.t, d.leg * self.most[1])) } }
        }
        let mut by = [0f32; 3];
        for _ in 0..12 {
            for (from, to, long) in &limbs {
                let v = sub(*to, add(*from, by));
                let far = len(v);
                if far > *long { by = add(by, mul(unit(v), far - *long)) }
            }
        }
        by
    }

    fn pose(&self, d: &Doll, hands: &[Option<Hand>; 2], w: &Now) -> Vec<Trs> {
        let f = d.f;
        let mut o: Vec<Trs> = f.rest();
        o[0] = Trs { t: add(w.root.t, turn(w.root.r, o[0].t)), r: norm(qmul(w.root.r, o[0].r)), s: o[0].s };
        d.borne(&mut o, w.hips, w.pelvis, w.chest, w.shoulder);
        d.gaze(&mut o, w.gaze);
        for k in 0..2 { self.leg(d, &mut o, k, w) }
        let g = globals(&f.joints, &o);
        let top = d.spine.last().copied().unwrap_or(d.pelvis);
        let chest = norm(qmul(g[top].r, inv(d.rest[top].r)));
        for k in 0..2 { self.arm(d, hands, &mut o, k, w, chest) }
        for ((j, _), q) in self.more.iter().zip(&w.more) { give(&d.rest, &mut o, *j, *q) }
        o
    }

    fn arm(&self, d: &Doll, hands: &[Option<Hand>; 2], o: &mut [Trs], k: usize, w: &Now, chest: Q) {
        let Some(arm) = d.arms[k] else { return };
        let (told, wrist, elbow) = w.arm[k];
        let g = globals(&d.f.joints, o);
        let from = g[arm[0]].t;
        let ((sf, cf), (so, co)) = (told[0].to_radians().sin_cos(), told[1].to_radians().sin_cos());
        let to = turn(chest, [so * SIGN[k], -co * sf, -co * cf]);
        let own = d.pole(k, to, told[3], &chest);
        let out = if elbow[3] > 0. { across(lerp(own, turn(chest, unit([elbow[0], elbow[1], elbow[2]])), elbow[3].min(1.)), to) } else { own };
        let at = add(from, mul(to, d.long(k) * told[2].clamp(0.2, 0.995)));
        let much = w.held[k].map_or(0., |h| h.1);
        let mut free = Trs::HERE;
        if much < 1. {
            let (_, fore) = forearm(d, k, to, len(sub(at, from)), out);
            d.reach_by(o, k, at, [out, fore], |ahead| { let q = d.wrist(k, ahead, fore, wrist); free = Trs { t: at, r: q, s: [1.; 3] }; q });
        }
        if let Some((h, much)) = w.held[k] {
            // What is still out of reach it only goes towards, stretched for it as far as it has hold.
            let off = sub(h.at.t, from);
            let near = add(from, mul(unit(off), len(off).min(d.long(k) * (0.93 + 0.055 * much * much))));
            let mut to = if much < 1. { Trs { t: lerp(free.t, near, much), r: slerp(free.r, h.at.r, much), s: [1.; 3] } } else { h.at };
            if let (Some((along, high)), true) = (h.bar, much < 1.) {
                // First up beside it with the fingers all but as they will lie, then over it, and only there down on it.
                let part = |from: f32, to: f32| ease(f64::from((much - from) / (to - from))) as f32;
                let (v, up, over) = (sub(h.at.t, free.t), 1. - (1. - much / 0.8).max(0.).powi(2), part(0.35, 0.90));
                let on = dot(v, along) * up;
                let across = sub(v, mul(along, dot(v, along)));
                to.t = add(add(free.t, mul(along, on)), [across[0] * over, across[1] * over, across[2] * up + high * part(0., 0.7) * (1. - part(0.78, 1.))]);
                to.r = slerp(free.r, h.at.r, part(0., 0.7));
            }
            // No further than the arm is long: then it is beside what it holds, and is told so.
            let v = sub(to.t, from);
            let far = len(v).min(d.long(k) * 0.998);
            let hand = add(from, mul(unit(v), far));
            let out = across(if much < 1. { lerp(out, h.out, much) } else { h.out }, unit(v));
            let out = turnable(d, k, out, v, far, to.r);
            d.reach_by(o, k, hand, [out, forearm(d, k, unit(v), far, out).1], |_| to.r);
        }
        if let Some(hand) = &hands[k] {
            hand.onto(d.f, &d.rest, o, &w.digits[k], |_| 1.);
        }
    }

    fn leg(&self, d: &Doll, o: &mut [Trs], k: usize, w: &Now) {
        let leg = d.legs[k];
        let hip = globals(&d.f.joints, o)[leg[0]].t;
        let (mut knee, mut ankle, mut foot, mut toe) = swung(d, k, hip, w.pelvis, w.leg[k]);
        let mut front = sub(knee, hip);
        if let Some((h, much)) = w.held[2 + k] {
            if much < 1. {
                front = sub(knee, lerp(hip, ankle, 0.5));
                // What is still out of reach it only goes towards.
                let v = sub(h.at.t, hip);
                let own = len(sub(ankle, hip)).max(d.leg * 0.95);
                let at = add(hip, mul(unit(v), len(v).min(own + (d.leg * 0.9995 - own) * much)));
                (ankle, foot, toe) = (lerp(ankle, at, much), slerp(foot, h.at.r, much), toe + (h.bent - toe) * much);
                front = add(mul(unit(front), 1. - much), mul(h.out, much));
            } else { (ankle, foot, toe, front) = (h.at.t, h.at.r, h.bent, h.out) }
            // On its way past its own hip it goes round the outside of that: no leg folds to nothing, and one that did would turn over.
            let (v, least, side) = (sub(ankle, hip), 0.28 * d.leg * h.free, turn(w.pelvis, [SIGN[k], 0., 0.]));
            let (own, off) = (dot(v, side), dot(v, v));
            if off < least * least { ankle = add(ankle, mul(side, (least * least - off + own * own).sqrt() - own)) }
        }
        let v = sub(ankle, hip);
        let (a, b) = (d.thigh, d.leg - d.thigh);
        let far = len(v).clamp((a - b).abs() + 1e-3, (a + b) * 0.9995);
        let way = unit(v);
        let side = across(front, way);
        let x = (a * a - b * b + far * far) / (2. * far);
        knee = add(hip, add(mul(way, x), mul(side, (a * a - x * x).max(0.).sqrt())));
        ankle = add(hip, mul(way, far));
        // Knees bend across the leg: thigh and shin are rolled with that.
        let left = cross(side, way);
        for (j, way, was) in [(leg[0], sub(knee, hip), sub(d.rest[leg[1]].t, d.rest[leg[0]].t)), (leg[1], sub(ankle, knee), sub(d.rest[leg[2]].t, d.rest[leg[1]].t))] {
            turned_to(d.f, o, j, qmul(framed((was, LEFT), (way, left)), d.rest[j].r), 1.);
        }
        bend(d.f, o, leg, ankle, Some(add(hip, mul(side, 20. * d.size))), 1., 0.);
        turned_to(d.f, o, leg[2], norm(qmul(foot, d.rest[leg[2]].r)), 1.);
        if let Some(j) = d.toes[k] { turned_to(d.f, o, j, norm(qmul(qmul(foot, deg(LEFT, -toe)), d.rest[j].r)), 1.) }
    }
}

/// Which way a forearm points, with the hand so far along a way from the shoulder and the elbow out to that side, and
/// which way is out of the elbow as the forearm has it.
pub fn forearm(d: &Doll, k: usize, along: V3, far: f32, out: V3) -> (V3, V3) {
    let Some(arm) = d.arms[k] else { return (along, out) };
    let (a, b) = (len(sub(d.rest[arm[1]].t, d.rest[arm[0]].t)), len(sub(d.rest[arm[2]].t, d.rest[arm[1]].t)));
    let x = (a * a - b * b + far * far) / (2. * far.max(1e-3));
    let h = (a * a - x * x).max(0.).sqrt();
    (unit(sub(mul(along, far - x), mul(out, h))), unit(add(mul(out, far - x), mul(along, h))))
}

/// Which way an elbow goes for a hand turned so, as near to what is wanted as a forearm rolls: some hundred degrees
/// either way from where the thumb is across from the elbow. Further, the elbow comes round after it.
fn turnable(d: &Doll, k: usize, mut out: V3, v: V3, far: f32, hand: Q) -> V3 {
    let along = unit(v);
    for _ in 0..4 {
        let (fore, side) = forearm(d, k, along, far, out);
        let r = norm(qmul(inv(d.easy(k, fore, side)), hand));
        let turn_ = 2. * dot([r[0], r[1], r[2]], d.hands[k].ahead).atan2(r[3]) * SIGN[k];
        // Past half a turn it is the palm turned down and on that is meant, which goes further than up.
        let t = (turn_ + 2.2).rem_euclid(std::f32::consts::TAU) - 2.2;
        let over = t - t.clamp(-1.6, 1.8);
        if over.abs() < 0.01 { break }
        out = across(turn(axis(along, over * SIGN[k] / dot(fore, along).max(0.4)), out), along);
    }
    out
}

/// What of a way is across another, as a way.
pub fn across(v: V3, along: V3) -> V3 {
    let s = sub(v, mul(along, dot(v, along)));
    if len(s) < 1e-4 { let t = if along[0].abs() < 0.9 { LEFT } else { UP }; return unit(sub(t, mul(along, dot(t, along)))) }
    unit(s)
}

/// Knee, ankle, how the foot is turned from rest and its toes' bend, of a leg told round its hip.
pub fn swung(d: &Doll, k: usize, hip: V3, pelvis: Q, [flex, out, roll, knee, point]: [f32; 5]) -> (V3, V3, Q, f32) {
    let q = qmul(pelvis, qmul(deg([0., 1., 0.], -out * SIGN[k]), deg(LEFT, -flex)));
    let q = norm(qmul(q, deg(UP, roll * SIGN[k])));
    let (thigh, front, left) = (turn(q, [0., 0., -1.]), turn(q, AHEAD), turn(q, LEFT));
    let (s, c) = knee.max(1.).to_radians().sin_cos();
    let shin = add(mul(thigh, c), mul(front, -s));
    let at = add(hip, mul(thigh, d.thigh));
    let ankle = add(at, mul(shin, d.leg - d.thigh));
    (at, ankle, norm(qmul(framed(([0., 0., -1.], LEFT), (shin, left)), deg(LEFT, point))), (-point * 0.3).clamp(-8., 8.))
}

/// A leg told round its hip, told so that its knee or its foot is so far off: by the thigh, and for a foot the knee,
/// each as much as it does for that.
fn moved(d: &Doll, k: usize, pelvis: Q, told: [f32; 5], foot: bool, by: V3) -> [f32; 5] {
    let at = |t| { let (knee, ankle, ..) = swung(d, k, [0.; 3], pelvis, t); if foot { ankle } else { knee } };
    let (now, way, far) = (at(told), unit(by), len(by));
    let mut out = told;
    let g = [0, 1, 3].map(|i| { let mut t = told; t[i] += 1.; dot(sub(at(t), now), way) });
    let all = g.iter().map(|x| x * x).sum::<f32>().max(1e-7);
    for (i, g) in [0, 1, 3].into_iter().zip(g) { out[i] += (g * far / all).clamp(-14., 14.) }
    out[3] = out[3].clamp(0., 150.);
    out
}

/// Puts what a performance says into a clip, its root moving with it or, for one that goes round, on its spot.
/// `ends`: how it stood before and how it stands after, led out of and into.
pub fn onto(d: &Doll, c: &mut Clip, p: &Part, hands: &[Option<Hand>; 2], spot: bool, ends: [Option<&Vec<Trs>>; 2], solid: &Stage) {
    let mut made = p.poses(d, hands, f64::from(c.fps), solid);
    let n = made.len();
    let lead = ((0.3 * d.slow * f64::from(c.fps)).round() as usize).clamp(1, n.max(2) - 1);
    for (end, pose) in ends.iter().enumerate() {
        let Some(pose) = pose else { continue };
        for i in 0..lead {
            let k = if end == 0 { i } else { n - 1 - i };
            let much = 1. - ease(i as f64 / lead as f64) as f32;
            let g = globals(&d.f.joints, &made[k]);
            let mut o: Vec<Trs> = made[k].iter().zip(pose.iter()).map(|(a, b)| a.mix(b, much)).collect();
            o[0] = made[k][0];
            // Its feet stay where they stand.
            for l in &d.legs {
                let now = globals(&d.f.joints, &o);
                bend(d.f, &mut o, *l, g[l[2]].t, Some(add(now[l[0]].t, mul(sub(lerp(now[l[1]].t, g[l[1]].t, 1. - much), now[l[0]].t), 20.))), 1., 0.);
                turned_to(d.f, &mut o, l[2], g[l[2]].r, 1.);
            }
            made[k] = o;
        }
    }
    if spot { let rest = d.f.rest()[0]; made.iter_mut().for_each(|p| p[0] = rest) }
    c.frames = made;
    c.morphs.clear();
}
