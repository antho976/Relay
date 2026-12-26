//! A person's walk and run above and between its steps: hips that drop, turn and go over the foot that
//! stands, a chest that turns against them, a head that stays, arms and elbows by speed, and a foot in the
//! air that goes where thigh and knee take it. All of it is curves over one cycle, whose size is the
//! speed's: told against the legs' own (v / sqrt(g l)), so a child, a man and a giant go alike.
//! The left foot lands at 0, the right one half a cycle later.

use super::acting::doll::{told, way as arm_way, Base, Doll, Set, EASY};
use super::acting::stance::{self, Stance};
use super::act::{along, ease, Leg, Steps};
use super::manner::Manner;
use super::taken::{self, Cycle};
use super::math::{axis, Trs};
use super::Figure;
use crate::recipe::{Ease, Walk};
use std::f64::consts::TAU;

/// How fast it goes for its legs: .5 a walk, .75 a jog, 1.4 a run, past 2.6 all it has.
pub fn pace(speed: f64, long: f64) -> f64 { speed / (9.81 * long).sqrt() }

/// How far a cycle goes, in legs: people take longer steps the faster they walk, and in a run keep nearly the same beat.
pub fn stride(p: f64, run: bool) -> f64 {
    if run { p * (2.6 - 0.17 * p - 0.25 * (p - 2.).max(0.).powf(1.2)).max(1.2) } else { 2.5 * (p * p).powf(0.258) }
}

/// The share of a running cycle a foot stands: a jog hardly leaves the ground, a sprint hardly touches it.
pub fn stands(p: f64) -> f64 { (0.545 - 0.163 * p).clamp(0.20, 0.44) }

/// What a walk or a run is where nothing is said: the share of the cycle a foot stands; how high it is lifted, how far the hips go up and down and from side to side, in legs.
pub struct Plain { pub stand: f64, pub lift: f64, pub bob: f64, pub sway: f64 }

pub fn plain(p: f64, run: bool) -> Plain {
    if run { return Plain { stand: stands(p), lift: 0.2, bob: mix(0.045, 0.032, fast(p)), sway: 0.012 } }
    let u = p / 0.48;
    Plain { stand: (0.70 - 0.08 * u).clamp(0.58, 0.68), lift: 0.05, bob: 0.0236 * u.powf(0.9).min(1.35), sway: 0.029 }
}

/// From a jog to a sprint, 0 to 1.
pub fn fast(p: f64) -> f64 { ((p - 0.75) / 1.9).clamp(0., 1.) }

fn mix(a: f64, b: f64, x: f64) -> f64 { a + (b - a) * x }

/// How a foot lands and leaves: heel first in a walk, flat in a run, on its ball in a sprint.
pub fn tips(p: f64, run: bool) -> (f64, f64) {
    if run { (mix(-8.2, 10., ((fast(p) - 0.1) * 1.8).clamp(0., 1.)), mix(57., 65., (fast(p) * 1.6).min(1.))) } else { (-(9. + 24. * p).min(22.), (45. + 44. * p).min(68.)) }
}

/// How far shut its hands are, from hanging to a fist: loosely in a run, and tighter the faster.
pub fn fist(w: &Walk, run: bool, long: f64) -> f32 {
    let own = Manner::by(w, long).fist;
    if own < 0. { return own as f32 }
    (if run { mix(0.5, 0.62, fast(pace(w.speed, long))) } else { 0. }).max(own * 0.95) as f32
}

/// How far behind its hips the middle of a stand is, as a share of how far that goes: it lands near under them and is left far behind.
/// More at a jog, which is off the ground so little that it would leave on a bent leg. The most at a run between a jog and a sprint: its body comes down the fastest, and a leg all but straight would give all at once.
/// A sprint lands a little further ahead again, or on a knee bent too far to give.
pub fn behind(p: f64, run: bool) -> f64 { if run { mix(0.135, 0.158, (fast(p) * 1.5).min(1.)) + 0.02 * (1. - 4. * fast(p)).max(0.) + 0.010 * (-((fast(p) - 0.62) / 0.12).powi(2)).exp() - 0.005 * ((fast(p) - 0.66) / 0.16).clamp(0., 1.) } else { 0.065 } }

/// A foot in the air over one swing: where its ankle is behind its hip's own place, how high over the ground, how it is tipped, and how much of that its toes are.
#[derive(Clone)]
pub struct Air { at: Vec<[f32; 4]>, from: f32, far: f32 }

const N: usize = 48;

type Curve = Vec<(f64, [f32; 1], Ease)>;

/// How a thigh goes ahead of hanging and its knee folds over a swing, in degrees.
fn open_and_fold(p: f64, run: bool) -> (Curve, Curve) {
    let k = |t: f64, v: f64| (t, [v as f32], Ease::Smooth);
    if run {
        let f = fast(p);
        let (up, fold) = (mix(27., 69., f.powf(0.8)), mix(72., 128., f.powf(0.62)));
        (vec![k(0., -22. - 4. * f), k(0.12, -21. - 5. * f), k(0.27, -10.), k(0.42, up * 0.30), k(0.57, up * 0.78), k(0.72, up), k(0.86, up * 0.80), k(1., mix(22., 27., f))],
         vec![k(0., 18.), k(0.12, fold * 0.42), k(0.27, fold * 0.82), k(0.42, fold), k(0.57, fold * 0.90), k(0.72, fold * 0.60), k(0.86, fold * 0.36), k(0.95, 17.), k(1., 14.)])
    } else {
        let u = (p / 0.48).min(1.25);
        let (up, fold) = (mix(13., 26., u.min(1.1)), mix(42., 62., u.min(1.1)));
        (vec![k(0., -8.), k(0.26, up * 0.30), k(0.5, up * 0.80), k(0.75, up), k(1., up * 0.86)],
         vec![k(0., fold * 0.62), k(0.24, fold), k(0.40, fold * 0.88), k(0.56, fold * 0.62), k(0.72, fold * 0.33), k(0.88, fold * 0.10), k(1., 4.)])
    }
}

impl Air {
    /// Thigh and knee as they go in such a walk or run, led to where it leaves the ground and where it lands.
    pub(crate) fn new(s: &Steps, l: &Leg, lift: f64, seen: Option<&Cycle>) -> Air {
        let p = pace(s.speed, s.long);
        let (thigh, knee) = open_and_fold(p, s.run);
        // And as people were seen to do it, where that is otherwise.
        let seen: Vec<[f64; 2]> = seen.map_or(Vec::new(), |c| {
            let (t, k) = open_and_fold(c.pace as f64, s.run);
            let leg = taken::LEG + if l.hip[0] < 0. { 4 } else { 0 };
            // Of a leg that was seen at a very different speed little is left.
            let jog = if s.run { 0.3 * (1. - (fast(p) - fast(c.pace as f64))).clamp(0., 1.) } else { (1. - (p / c.pace as f64).ln().abs() / 1.2).clamp(0., 1.) };
            let land = if l.hip[0] < 0. { 0.5 } else { 0. };
            (0..=N).map(|i| {
                let x = i as f64 / N as f64;
                let got = c.get(land + c.stand as f64 + x * (1. - c.stand as f64));
                let knee = got[leg + 1] as f64 - along(&k, x, None)[0] as f64;
                // It comes down on a leg as open as the laws have it: how far that gives is the hips' to say.
                [(got[leg] as f64 - along(&t, x, None)[0] as f64) * jog, if knee > 0. { knee * (1. - ease(((x - 0.62) / 0.25).clamp(0., 1.))) } else { knee } * jog]
            }).collect()
        });
        let (thigh_long, shin) = { let a = l.thigh as f64; (a, l.long as f64 - a) };
        // The ankle and the shin's own tip by those alone.
        let on = |tip: f64, y: f64| { let [back, up] = l.sole.roll(tip); [l.home[1] as f64 + (back * l.toes.cos()) as f64 + y, up as f64, tip] };
        let half = |p: f64| on(s.tip(p, s.strike, s.push), s.step * (p - 0.5 + s.behind));
        let (a, b) = (half(1.), half(0.));
        // Where its hip is meanwhile: walking, as low as a straight leg has it where the foot lands, and up over the other in between.
        let lands = b[1] + ((0.995 * s.long).powi(2) - (b[0] - l.hip[1] as f64).powi(2)).max(0.).sqrt();
        let high = |x: f64| if s.run { l.hip[2] as f64 - 0.065 * s.long } else { lands.min(l.hip[2] as f64 - 0.004 * s.long) + 1.5 * s.bob * (std::f64::consts::PI * x).sin().max(0.).powf(1.6) };
        let own = |x: f64| -> [f64; 3] {
            let (a, b) = (along(&thigh, x, None)[0] as f64, along(&knee, x, None)[0] as f64);
            let [m, n] = if seen.is_empty() { [0.; 2] } else { let t = x * N as f64; let i = (t as usize).min(N - 1); let u = t - i as f64; std::array::from_fn(|k| mix(seen[i][k], seen[i + 1][k], u)) };
            let (a, b) = (a + m, (b + n).max(3.));
            let (t, c) = (a.to_radians(), (a - b).to_radians());
            [l.hip[1] as f64 - thigh_long * t.sin() - shin * c.sin(), high(x) - thigh_long * t.cos() - shin * c.cos(), b - a]
        };
        // Turned down from the shin as it leaves, square to it as it goes by.
        let point = |x: f64| { let q = mix(16., 22., fast(p)); q * (1. - ease((x / 0.42).min(1.))) + 4. * ease(((x - 0.30) / 0.25).clamp(0., 1.)) * (1. - ease(((x - 0.62) / 0.3).clamp(0., 1.))) };
        let raw = |x: f64| { let [y, z, c] = own(x); [y, z, c + point(x)] };
        // How fast each goes as it leaves and as it lands: on with the ground.
        let per = (1. - s.stand) / s.stand;
        let e = 0.02;
        let (va, was) = { let q = half(1. - e); (std::array::from_fn::<f64, 3, _>(|k| (a[k] - q[k]) / e * per), 1e-3) };
        let vb = [s.speed * s.cycle * (1. - s.stand), -0.25 * s.long * if s.run { 1.4 } else { 0.5 }, 0.];
        let (r0, r1) = (raw(0.), raw(1.));
        let (d0, d1) = { let (p, q) = (raw(was), raw(1. - was)); (std::array::from_fn::<f64, 3, _>(|k| (p[k] - r0[k]) / was), std::array::from_fn::<f64, 3, _>(|k| (r1[k] - q[k]) / was)) };
        let lead = |x: f64, w: f64| 1. - ease((x / w).min(1.));
        let slope = |x: f64, w: f64| if x < w { x * (1. - x / w).powi(2) } else { 0. };
        let at = (0..=N).map(|i| {
            let x = i as f64 / N as f64;
            let r = raw(x);
            let mut v: [f64; 3] = std::array::from_fn(|k| r[k] + (a[k] - r0[k]) * lead(x, 0.6) + (b[k] - r1[k]) * lead(1. - x, 0.55) + (va[k] - d0[k]) * slope(x, 0.2) - (vb[k] - d1[k]) * slope(1. - x, 0.3));
            // Never further from the hip than the leg is long, however fast it is left behind.
            let hip = [l.hip[1] as f64, high(x)];
            let far = (v[0] - hip[0]).hypot(v[1] - hip[1]);
            let most = { let end = |p: [f64; 3], at: f64| (p[0] - hip[0]).hypot(p[1] - high(at)).max(0.93 * l.long as f64); if x < 0.5 { mix(end(a, 0.).max(0.99 * l.long as f64), 0.93 * l.long as f64, ease((x / 0.25).min(1.))) } else { mix(end(b, 1.), if s.run { 0.95 } else { 0.92 } * l.long as f64, ease(((1. - x) / if s.run { 0.25 } else { 0.45 }).min(1.))) } };
            // Drawn in over a while and not from one moment to the next: a knee would snap.
            let give = 0.08 * s.long * (4. * x * (1. - x));
            let near = { let d = most - far; if d >= give { far } else if d <= -give { most } else { far - (give - d).powi(2) / (4. * give) } };
            for k in 0..2 { v[k] = hip[k] + (v[k] - hip[k]) * near / far.max(1e-6) }
            // Toes hang on as it leaves and come along; put down on them, they are flat first.
            let with = ease((x / if s.run { 0.42 } else { 0.35 }).min(1.)) * (1. - ease(((x - 0.75) / 0.25).clamp(0., 1.)) * (s.strike / 4.).clamp(0., 1.));
            // Off the ground by a finger's breadth at least.
            let clear = l.sole.clear(v[2], with) as f64;
            let over = v[1] - clear;
            // The heel skims in: lower as it comes to land.
            let least = 0.034 * s.long * (4. * x * (1. - x)).powf(0.55) * if s.run { 1. } else { mix(1., 0.6, ease(((x - 0.55) / 0.3).clamp(0., 1.))) } * ease((x / 0.2).min(1.));
            let soft = 0.040 * s.long * (4. * x * (1. - x));
            let over = least + { let d = over - least; if d >= soft { d } else if d <= -soft { 0. } else { (d + soft).powi(2) / (4. * soft) } };
            // Lifted much higher it goes up and comes down as a bell does, not from one frame to the next.
            v[1] = clear + if x > 0. && x < 1. { over * lift.min(1.6) + (lift - 1.6).max(0.) * 0.036 * s.long * (4. * x * (1. - x)).powf(1.4) } else { over };
            [v[0] as f32, v[1] as f32, v[2] as f32, with as f32]
        }).collect();
        Air { at, from: a[0] as f32, far: (s.speed * s.cycle * (1. - s.stand)) as f32 }
    }

    fn get(&self, x: f64) -> [f32; 4] {
        let t = (x.clamp(0., 1.) * N as f64) as f32;
        let i = (t.floor() as usize).min(N - 1);
        let (a, b, c, d) = (self.at[i.saturating_sub(1)], self.at[i], self.at[i + 1], self.at[(i + 2).min(N)]);
        let u = t - i as f32;
        // Through its neighbours: no corner at any of them.
        std::array::from_fn(|k| { let (m, n) = (if i == 0 { c[k] - b[k] } else { (c[k] - a[k]) / 2. }, if i == N - 1 { c[k] - b[k] } else { (d[k] - b[k]) / 2. }); let (u2, u3) = (u * u, u * u * u); (2. * u3 - 3. * u2 + 1.) * b[k] + (u3 - 2. * u2 + u) * m + (3. * u2 - 2. * u3) * c[k] + (u3 - u2) * n })
    }

    /// Seen from the body: back from it, over the ground, tipped, the toes with it.
    pub fn on_the_spot(&self, x: f64) -> [f32; 4] { self.get(x) }

    /// Over the ground: how much of the way from where it left it to where it lands is behind it.
    pub fn gone(&self, x: f64) -> f32 {
        let (y, z) = (self.get(x)[0], self.get(1.)[0]);
        let all = self.far - (z - self.from);
        (self.far * x as f32 - (y - self.from)) / all.max(1e-4)
    }
}

/// What goes for a walk or a run at its speed: the size of all its curves.
#[derive(Clone)]
struct Law<'a> {
    w: std::borrow::Cow<'a, Walk>,
    m: Manner,
    run: bool,
    fast: f64,
    /// Leant further, arms wider and hips turned further on a slope; how high its heels are.
    hill: [f64; 3],
    heels: f64,
    /// How much of a walk it is: 1 at 1.4 m/s of a grown man.
    much: f64,
    stand: f64,
    bob: f64,
    sway: f64,
    long: f64,
    /// How far off hanging straight down each arm is, to be clear of the hips.
    beside: [f64; 2],
}

/// A person going along: what is above its feet.
pub struct Stride<'a> {
    pub d: Doll<'a>,
    law: Law<'a>,
    /// What people do otherwise than the laws say, over its cycle.
    more: Option<Vec<[f32; taken::WIDE]>>,
    stance: Option<Stance>,
    /// As it stands at its ease with what it holds.
    easy: Stance,
}

/// The recorded cycle that goes for a walk, and the style that was asked for when it is of that.
pub(crate) fn seen(w: &Walk, run: bool, long: f64) -> Option<Cycle> {
    let way = super::gaits::Way::new(w.way);
    if way.feet.abs() > 50. { return None }
    let kind = if way.back { if run { return None } "back" } else if run { "run" } else { "walk" };
    let style = w.style.as_deref().unwrap_or("");
    let p = pace(w.speed, long);
    // Arms that do something else than swing are nobody's but the style's own.
    taken::at_pace(style, kind, p).or_else(|| if !style.is_empty() && Manner::of(Some(style)).arms.is_some() { None } else { taken::at_pace("", kind, p) })
}

impl<'a> Law<'a> {
    fn new(w: std::borrow::Cow<'a, Walk>, m: Manner, run: bool, [stand, bob, sway, long]: [f64; 4], heels: f64, beside: [f64; 2]) -> Law<'a> {
        let p = pace(w.speed, long);
        Law { hill: super::roam::ground::bent(&w), heels, m, run, fast: fast(p), much: (p / 0.48).clamp(0., 1.35), stand, bob, sway, long, beside, w }
    }

    /// How it is from the hips up `at` of the way through its cycle, `through` the clip: a pose, and each arm by its joints.
    fn at(&self, at: f64, through: f64) -> (Set, [Option<Swing>; 2]) {
        let (m, w) = (&self.m, &*self.w);
        let b = TAU * at;
        // One wave a step pair, highest at `peak` of the cycle; two waves.
        let one = |peak: f64| (b - TAU * peak).cos();
        let two = |peak: f64| (2. * (b - TAU * peak)).cos();
        let mid = self.stand / 2.;
        // When the legs are furthest apart, the left one ahead.
        let apart = if self.run { -(0.5 - self.stand) / 2. - 0.045 } else { -0.02 };
        let way = super::gaits::Way::new(w.way);
        let side = (way.feet as f64).to_radians().sin().abs();
        let less = 1. - 0.6 * side;
        let back = if way.back { -1. } else { 1. };
        let apart = if way.back { -apart } else { apart };
        let slow = self.much.min(1.);
        let own = if self.run { mix(9.5, 12.5, self.fast) } else { 7.5 * slow.powf(0.6) };
        // Told how far the hips turn, all of the trunk goes with it.
        let told = w.twist.map_or(1., |t| (t / own.max(0.5)).clamp(-3., 3.));
        let much = told * less * (1. + 0.7 * self.heels);
        let twist = own * m.twist * much + self.hill[2];
        let list = if self.run { mix(5.5, 4.5, self.fast) } else { 5.6 * slow.powf(0.5) } * m.list * (1. - 0.4 * side) * told.abs() * (1. + 0.4 * self.heels);
        let turned = if self.run { mix(16., 21., self.fast) } else { 10. * slow.powf(0.7) } * m.turn * told * less;
        let lean = w.lean.unwrap_or(if way.back { 2.5 } else if self.run { mix(11., 20., self.fast) } else { 2.4 + 2.2 * slow } + if side > 0.3 { 1.5 * side } else { 0. } - 1.5 * self.heels) + m.lean + self.hill[0];
        // How it wanders: whole waves in the clip, so a loop meets.
        let slowly = |k: f64, late: f64| (TAU * (k * through + late)).sin();
        let reel = m.wander * (slowly(1., 0.10) + 0.5 * slowly(2., 0.37));
        let reel2 = m.wander * (slowly(1., 0.62) + 0.6 * slowly(3., 0.2));

        let mut s = EASY;
        let up = if self.run { -self.bob * two(mid) } else { -self.bob * two(0.025) };
        let sway = self.sway * one(mid) + 0.02 * self.long * reel;
        s.hips = [(sway / self.long) as f32, (0.006 * if self.run { 1. } else { slow } * two(mid - 0.05)) as f32, (up / self.long) as f32];
        // Hips: the side that goes ahead leads, the free side drops.
        let hips_turn = -twist * one(apart) * back;
        let over = if self.run { one(mid + 0.01) } else { one(0.17) };
        // No two sides of a body are alike: one hip drops a little further, that shoulder hangs a little lower and its arm swings less.
        let hips_tip = -list * (over + 0.07 * over * over);
        s.pelvis = [(lean * if self.run { 0.55 } else { 0.45 } + if self.run { 2.2 * two(self.stand * 0.9) } else { 0.9 * two(0.12) }) as f32, hips_turn as f32, hips_tip as f32];
        // The chest goes against them, a little after; what is told is on top of the hips.
        let late = 0.03;
        let chest_turn = 0.05 * turned + turned * one(apart + late + if self.run { 0.02 } else { 0.04 }) * back;
        // The shoulder over the foot that stands is the lower one.
        let chest_tip = (0.42 * list.abs().max(1.) * m.roll) * if self.run { one(mid + 0.05) } else { one(0.17 + 0.05) } + if self.run { 0.8 } else { 1.0 * slow } * one(mid + 0.02) * m.sway.min(2.) + m.tilt + 5. * reel - 0.7;
        let bend = lean * if self.run { 0.45 } else { 0.55 } + m.hunch + if self.run { 2.6 * two(mid + 0.07) } else { 1.5 * slow * two(0.10) } + 4. * reel2;
        s.chest = [bend as f32, (chest_turn - hips_turn) as f32, (chest_tip - hips_tip) as f32];
        // Eyes ahead: it gives a little to each step, a beat after the chest, and a little more to the side it leads with.
        let after = turned * one(apart + late + if self.run { 0.02 } else { 0.04 } + 0.07) * back;
        let look = m.look * 30. * { let l = slowly(1., 0.); l * l * l };
        let nod = 1.5 + 0.12 * lean + m.nod + if self.run { 1.6 * two(mid + 0.12) } else { 1.1 * slow * two(0.17) } + 5. * m.wander * slowly(2., 0.8);
        s.head = [nod as f32, (0.20 * after + 0.8 * one(0.3) + look) as f32, (0.35 * (chest_tip - m.tilt) + 0.5 * m.tilt + 0.9 * slow * one(mid + 0.12) - 7. * reel2 * 0.6) as f32];
        if !way.is_ahead() {
            // Its hips part of the way round, the chest nearly ahead, the head ahead; all of it leaning the way it goes.
            let h = way.hips as f64;
            let tilt = 2.5 * (way.feet as f64).to_radians().sin() * if way.back { -1. } else { 1. };
            s.pelvis[1] += h as f32;
            s.chest[1] -= (h * 0.86) as f32;
            s.chest[2] -= tilt as f32;
            let (a, x) = ((h as f32).to_radians(), s.hips[0]);
            (s.hips[0], s.hips[1]) = (x * a.cos(), s.hips[1] + x * a.sin());
        }
        let limps = w.style.as_deref() == Some("limp") || w.style.as_deref() == Some("wounded");
        if limps {
            // It falls onto its right leg and hurries off it.
            let hurt = if w.style.as_deref() == Some("limp") { 1. } else { 0.45 };
            let r = one(0.61).max(0.) * hurt;
            s.hips[2] -= (0.035 * r) as f32;
            s.pelvis[2] -= (5. * r) as f32;
            s.chest[0] += (6. * r) as f32; s.chest[2] += (13. * r) as f32; s.chest[1] -= (4. * r) as f32;
            s.head[0] += (5. * r) as f32; s.head[2] += (3. * r) as f32;
        }

        // Arms: each against its own side's leg.
        let swing = w.swing.map(|x| x / if self.run { 38. } else { 20. }).unwrap_or(m.swing * less * self.hill[1]) * if way.back { 0.7 } else { 1. };
        let mut arms = [None, None];
        for k in 0..2 {
            let half = 0.5 * k as f64;
            // Never quite the same on both sides.
            let own = [1., 0.88][k];
            // 1 as far ahead as it goes.
            let fore = |late: f64| -one(apart + late + half) * back;
            let (mean, wide, fold, more, in_, out) = if self.run {
                (mix(-14., -5., self.fast), mix(25., 50., self.fast), mix(94., 97., self.fast), mix(9., 17., self.fast), mix(24., 20., self.fast), mix(13., 10., self.fast))
            } else {
                (-3.5, 17. * self.much.powf(0.8), 13. + 6. * slow, 10. * self.much, 17., 1.5)
            };
            let x = fore(if self.run { 0.0 } else { 0.03 });
            let bent = fore(if self.run { 0.02 } else { 0.09 });
            let goes = one(apart + half + 0.25) * back;
            let ahead = mean + wide * x * swing * own;
            let fold = (fold + more * bent * swing.min(1.3) + m.fold * if self.run { 0.25 } else { 1. }).max(6.);
            // The hand comes in before the body and swings out behind it; it hangs after its wrist.
            let in_ = in_ + if self.run { 7. } else { 6. * slow } * bent;
            let out = out + m.out + self.beside[k] + if self.run { 2.5 * (1. - x) } else { 0. };
            let drag = goes * swing * if self.run { 7. } else { 8. * slow };
            let wrist = if self.run { [7. - drag * 0.6 + m.wrist, 4. - drag, 22.] } else { [9. + drag * 0.55 + m.wrist, -2. - drag * 0.8, 20.] };
            s.shoulder[k] = [(m.up + if self.run { 2. + 1.5 * x } else { 0.5 * x }) as f32, (m.fore + if self.run { 4. + 8. * x } else { 1. + 3.2 * x * swing }) as f32];
            arms[k] = Some(Swing { ahead, out, fold, in_, wrist, round: chest_turn * 0.45 });
        }
        (s, arms)
    }

    /// The same as a recorded cycle has it.
    fn row(&self, at: f64) -> [f32; taken::WIDE] {
        let (s, arms) = self.at(at, 0.);
        let mut o = [0.; taken::WIDE];
        o[taken::HIPS..][..3].copy_from_slice(&s.hips); o[taken::PELVIS..][..3].copy_from_slice(&s.pelvis);
        o[taken::CHEST..][..3].copy_from_slice(&s.chest); o[taken::HEAD..][..3].copy_from_slice(&s.head);
        for (k, a) in arms.iter().enumerate() {
            o[taken::SHOULDER + 2 * k..][..2].copy_from_slice(&s.shoulder[k]);
            if let Some(a) = a { for (i, v) in [a.ahead, a.out, a.fold, a.in_, a.wrist[0], a.wrist[1], a.wrist[2]].into_iter().enumerate() { o[taken::ARM + 7 * k + i] = v as f32 } }
        }
        o
    }

    /// What was done in a recorded cycle that the laws do not say of that speed, for this one: as much of it at any speed as it is of a
    /// bearing, and its swing grown and shrunk with theirs. Where the hips are is left to the laws, which know where these feet are.
    fn beyond(&self, c: &Cycle) -> Vec<[f32; taken::WIDE]> {
        // As they went: no word, no load, on the level, in flat shoes, and slim.
        let was = Walk { speed: c.pace as f64 * (9.81 * self.long).sqrt(), style: None, stance: None, load: None, slope: [0.; 2], twist: None, swing: None, lean: None, ..self.w.clone().into_owned() };
        let n = plain(c.pace as f64, self.run);
        let was = Law::new(std::borrow::Cow::Owned(was), super::manner::NONE, self.run, [n.stand, n.bob * self.long, n.sway * self.long, self.long], 0., [2.1; 2]);
        let at = |i: usize| i as f64 / taken::N as f64;
        let (got, then, now): (Vec<_>, Vec<_>, Vec<_>) = ((0..taken::N).map(|i| c.get(at(i))).collect(), (0..taken::N).map(|i| was.row(at(i))).collect(), (0..taken::N).map(|i| self.row(at(i))).collect());
        let mut o = vec![[0.; taken::WIDE]; taken::N];
        // Those recorded running jog: of a real run it is as they held themselves, and little of how they moved.
        let jog = if self.run { (1. - (self.fast - was.fast).max(0.)) as f32 } else { 1. };
        let grown = if self.run { jog } else { (self.much / was.much.max(0.1)).clamp(0.5, 1.3) as f32 };
        let swing = self.w.swing.map_or(1., |x| (x / if self.run { 38. } else { 20. }).clamp(0., 1.5) as f32);
        let mut above = 0.;
        for k in taken::PELVIS..taken::LEG {
            let of = |r: &[[f32; taken::WIDE]]| -> (f32, f32) {
                let (lo, hi) = r.iter().fold((f32::MAX, f32::MIN), |s, r| (s.0.min(r[k]), s.1.max(r[k])));
                (r.iter().map(|r| r[k]).sum::<f32>() / taken::N as f32, (hi - lo) / 2.)
            };
            let ((g, wide), (t, had), (n, has)) = (of(&got), of(&then), of(&now));
            let arm = k.checked_sub(taken::ARM).map(|i| i % 7);
            let bearing = match k {
                // No one without a word goes askew.
                _ if c.style.is_empty() && k < taken::SHOULDER && k % 3 > 0 => 0.,
                taken::PELVIS | taken::CHEST if self.w.lean.is_some() => 0.,
                // It leans above the hips what these would take their legs along with: at a run most of it.
                taken::PELVIS => { let hips = if self.run { 0.25 } else { 0.7 }; above = (1. - hips) * (g - t); hips * (g - t) }
                taken::CHEST => g - t + above,
                taken::ARM.. => (g - t) * jog, _ => g - t };
            // Hips, chest and arms go to and fro as recorded, by as much as the laws have for a speed and a word: an easy walk in a
            // studio is a small one, and in a game nobody would see it. So little that it is as much the suit's as the actor's is the laws'
            // for the rest. A style's own is as small as it was.
            if (taken::PELVIS + 1..taken::PELVIS + 3).contains(&k) || (taken::CHEST + 1..taken::CHEST + 3).contains(&k) || arm == Some(0) {
                let far = wide * has / had.max(0.5);
                let (far, rest) = if c.style.is_empty() && far < has { let far = (2. * far).min(has); (far, 1. - far / has.max(0.1)) } else { (far, 0.) };
                // At a run a foot lands under hips that are where the laws have them, or its knee has to give for that.
                let jog = if self.run && k < taken::CHEST { if k == taken::PELVIS + 2 { 0. } else { 0.5 * jog } } else { jog };
                for i in 0..taken::N { o[i][k] = bearing + ((got[i][k] - g) * far / wide.max(0.5) - (now[i][k] - n) * (1. - rest)) * jog }
                continue;
            }
            let by = grown * if arm.is_some() { swing } else { 1. };
            for i in 0..taken::N {
                o[i][k] = bearing + ((got[i][k] - g) - (then[i][k] - t)) * by;
                if let Some(3 | 6) = arm { o[i][k] = o[i][k].clamp(-60., 60.) }
                if let Some(4 | 5) = arm { o[i][k] = o[i][k].clamp(-20., 20.) }
            }
        }
        taken::smooth(&o)
    }
}

impl<'a> Stride<'a> {
    /// None for a body the doll does not know: one of other names or none below the knee.
    pub(crate) fn new(f: &'a Figure, w: &'a Walk, s: &Steps) -> Option<Stride<'a>> {
        let d = Doll::new(f).ok()?;
        let mut m = Manner::by(w, s.long);
        let stance = w.stance.as_ref().map(|n| stance::of(n, &d, ""));
        let easy = stance::of("relaxed", &d, "");
        let beside = [0, 1].map(|k| (0.174 * (d.beside[k] as f64).to_radians().tan()).atan().to_degrees());
        let mut own = std::borrow::Cow::Borrowed(w);
        let c = seen(w, s.run, s.long);
        // One recorded in this very style holds itself so already: of the word only what no even cycle has is left, and what it carries.
        if c.as_ref().is_some_and(|c| !c.style.is_empty()) {
            let bare = Walk { style: None, ..w.clone() };
            let word = m;
            m = Manner { wander: word.wander, look: word.look, fist: word.fist, toes: word.toes, ..Manner::by(&bare, s.long) };
            own = std::borrow::Cow::Owned(bare);
        }
        let law = Law::new(own, m, s.run, [s.stand, s.bob, s.sway, s.long], f.heels(), beside);
        let more = c.map(|c| law.beyond(&c));
        Some(Stride { law, more, stance, easy, d })
    }

    /// It goes as somebody was recorded to.
    pub(crate) fn recorded(&self) -> bool { self.more.is_some() }

    /// How it is from the hips up `at` of the way through its cycle, `through` the clip: a pose, and each arm by its joints.
    fn at(&self, at: f64, through: f64) -> (Set, [Option<Swing>; 2]) {
        let (mut s, mut arms) = self.law.at(at, through);
        if let Some(more) = &self.more {
            let x = taken::between(more, at);
            for i in 0..3 {
                s.pelvis[i] += x[taken::PELVIS + i]; s.chest[i] += x[taken::CHEST + i]; s.head[i] += x[taken::HEAD + i];
            }
            for (k, a) in arms.iter_mut().enumerate() {
                for i in 0..2 { s.shoulder[k][i] += x[taken::SHOULDER + 2 * k + i] }
                let Some(a) = a else { continue };
                let v = &x[taken::ARM + 7 * k..][..7];
                a.ahead += v[0] as f64; a.out = (a.out + v[1] as f64).max(1.5); a.fold = (a.fold + v[2] as f64).max(6.); a.in_ += v[3] as f64;
                for i in 0..3 { a.wrist[i] += v[4 + i] as f64 }
                a.round = 0.45 * (s.pelvis[1] + s.chest[1]) as f64;
            }
        }
        self.hands(&mut s, &mut arms, TAU * at);
        (s, arms)
    }

    /// Arms that do something else than swing: they carry, guard, or hold what hurts.
    fn hands(&self, s: &mut Set, arms: &mut [Option<Swing>; 2], b: f64) {
        let two = |late: f64| (2. * b - late).cos() as f32;
        if let Some(st) = &self.stance {
            // Its chest as it stands on guard, whatever its hips do, with what is left of each step in it.
            let g = &st.set;
            let hips = s.pelvis;
            for i in 0..3 { s.chest[i] = g.pelvis[i] + g.chest[i] - hips[i] }
            // Under a load it leans the other way, or in under it, and each step shakes all of that.
            let heavy = self.law.m.load as f32;
            s.chest[0] += (self.law.m.lean + self.law.m.hunch) as f32 + 1.6 * heavy * two(1.1);
            s.chest[2] += 1.8 * heavy * (b - 0.4).cos() as f32;
            s.chest[0] += 1.2 * two(0.9); s.chest[1] += 1.5 * b.cos() as f32;
            s.head = g.head; s.head[0] += self.law.m.nod as f32 + 0.8 * two(1.6);
            (s.arm, s.wrist, s.aim, s.shoulder) = (g.arm, g.wrist, g.aim, g.shoulder);
            // What it carries is heavy: it comes down after each step.
            for k in 0..2 {
                s.shoulder[k][0] += self.law.m.up as f32 - 1.5 * heavy * two(1.2);
                s.shoulder[k][1] += self.law.m.fore as f32;
                s.arm[k][1] -= (1.8 + 1.6 * heavy) * two(1.3 + 0.3 * k as f64) + if self.law.m.before { 5. * heavy } else { 0. };
                arms[k] = None;
            }
            return;
        }
        if let Some(a) = self.law.m.arms {
            // Out for its balance, or on what it pushes: they give with each step, and go against how it tips.
            let tips = b.cos() as f32 * if self.law.m.palms { 0. } else { 1. };
            for k in 0..2 {
                let side = [1., -1.][k];
                s.arm[k] = [a[k][0] + 2. * tips * side, a[k][1] - 5. * tips * side + 1.2 * two(1.0 + 0.4 * k as f64), a[k][2] - if self.law.m.palms { 0.012 * two(0.4) } else { 0. }, a[k][3]];
                s.wrist[k] = [-6., 0., 30.];
                if self.law.m.palms { s.aim(k, [0.95, 0., 0.3], [-0.2, -0.45, 0.88]) }
                arms[k] = None;
            }
        }
        match self.law.w.style.as_deref() {
            Some("scared") => for k in 0..2 { s.arm[k] = [-14., -18. + 1.6 * two(1.2), 0.44, 6.]; s.wrist[k] = [10., 0., 20.]; arms[k] = None },
            Some("wounded") => {
                // A hand on its side, under the ribs.
                s.arm[0] = [-52., -58., 0.60, 34.]; s.wrist[0] = [16., 0., 30.];
                arms[0] = None;
            }
            _ => {}
        }
        for k in 0..2 {
            let Some(a) = arms[k].as_mut() else { continue };
            let Some([out, _]) = self.d.hands[k].long.filter(|l| l[0] > 0.2 * self.d.size) else {
                if self.d.hands[k].broad { s.arm[k] = self.easy.set.arm[k]; s.arm[k][1] -= 1.5 * two(1.2); s.wrist[k] = self.easy.set.wrist[k]; arms[k] = None }
                continue;
            };
            // What is long and heavy hardly swings, and pulls the arm down after each step.
            let _ = out;
            let x = (a.ahead + if self.law.run { 9. } else { 3.5 }) * if self.law.run { 0.45 } else { 0.7 };
            if self.law.run {
                // It pumps as the free one does, shorter, and the blade nods after the fist.
                let x = x as f32;
                s.arm[k] = [30. - 0.35 * x, -44. + 0.75 * x - 2.5 * two(1.0), 0.62 - 0.0022 * x, 16.];
                let nods = (-0.45 * x + 5. * two(1.9)) as f64;
                s.aim(k, turned_about([-0.34, -0.30, 0.89], nods), turned_about([0.12, -0.95, -0.28], nods));
            } else {
                *s = Set { arm: std::array::from_fn(|i| if i == k { self.easy.set.arm[k] } else { s.arm[i] }), wrist: std::array::from_fn(|i| if i == k { self.easy.set.wrist[k] } else { s.wrist[i] }), ..*s };
                let v = turned_about(arm_way(k, s.arm[k][0], s.arm[k][1]), -x);
                let [az, el] = told(k, v);
                s.arm[k][0] = az; s.arm[k][1] = el - 0.8 * two(1.3);
                s.wrist[k][1] += 2.5 * two(1.9);
            }
            arms[k] = None;
        }
    }

    /// Laid on a pose: all but the legs. `sink`: how much lower its hips are for its feet to reach.
    pub fn lay(&self, p: &mut [Trs], at: f64, through: f64, sink: f32, back: f32) {
        let d = &self.d;
        let (mut s, arms) = self.at(at, through);
        s.hips[2] -= sink / d.leg;
        s.hips[1] += back / d.leg;
        let own = d.f.rest();
        for j in std::iter::once(&d.pelvis).chain(&d.spine).chain(&d.neck).chain(d.clav.iter().flatten()) { p[*j] = own[*j] }
        let s = d.resolved(&s);
        d.over(p, &s, &Base { at: [0.; 3], yaw: 0. });
        for (k, a) in arms.iter().enumerate() {
            let Some(a) = a else { continue };
            d.swung(p, k, [a.ahead, a.out, a.fold, a.in_].map(|x| x as f32), a.wrist.map(|x| x as f32), &axis([0., 0., 1.], (a.round as f32).to_radians()));
        }
    }
}

/// An arm by its joints: ahead of hanging and out from it, folded, the forearm turned in; its wrist; and how far the chest has it round.
#[derive(Clone, Copy)]
struct Swing { ahead: f64, out: f64, fold: f64, in_: f64, wrist: [f64; 3], round: f64 }

/// Swung about its left, ahead below zero.
fn turned_about(v: [f32; 3], back: f64) -> [f32; 3] { super::math::turn(axis([1., 0., 0.], (back as f32).to_radians()), v) }
