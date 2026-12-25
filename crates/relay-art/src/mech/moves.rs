//! How a robot moves: each clip worked out frame by frame from its own bones, feet first, and handed over as keys. What
//! a machine does is quick, overshoots a little and is then still; what is heavy sags after each step.

use super::kit::Bone;
use super::spider::ways;
use super::Robot;
use crate::rig::math::{axis, euler, inv, norm, qmul, slerp, turn, Q, STILL};
use relay_mesh::math::{add, cross, dot, len, mul, sub, unit, V3};
use std::collections::HashMap;
use std::f32::consts::{PI, TAU};

/// What there is, with other words for it.
pub const ACTS: [(&str, &[&str]); 4] = [("idle", &["hover", "stand"]), ("walk", &["fly", "run"]), ("attack", &["fire", "strike"]), ("shut_down", &["shutdown", "power_down", "off"])];

/// What a recipe says of a clip.
#[derive(Debug, Clone, Default)]
pub struct Ask {
    pub speed: Option<f64>,
    pub seconds: Option<f64>,
    /// How large its movements are, 1 the usual.
    pub much: f64,
    pub travel: bool,
}

/// A clip as keys: how long, whether it goes round, each bone's turn (degrees about the model's axes) and way by frame,
/// and what happens when.
pub struct Moved {
    pub seconds: f64,
    pub looped: bool,
    pub keys: Vec<(String, Vec<Keyed>)>,
    pub cues: Vec<(&'static str, f64, Option<f64>, &'static str)>,
}

#[derive(Debug, Clone, Copy)]
pub struct Keyed {
    pub t: f64,
    pub rot: Option<[f64; 3]>,
    pub at: Option<[f64; 3]>,
}

const X: V3 = [1., 0., 0.];
const Z: V3 = [0., 0., 1.];

/// 0 before `a`, 1 after `b`, smooth between.
fn go(t: f32, a: f32, b: f32) -> f32 { let x = ((t - a) / (b - a)).clamp(0., 1.); x * x * (3. - 2. * x) }

/// The same as a servo does it: fast, a little past, and back.
fn snap(t: f32, a: f32, b: f32) -> f32 {
    let x = (t - a) / (b - a);
    if x <= 0. { 0. } else { 1. - (-5.2 * x).exp() * ((x * 6.).cos() + 0.45 * (x * 6.).sin()) }
}

/// Up at `a`, gone some time after: a jolt.
fn kick(t: f32, a: f32, fade: f32) -> f32 { if t < a { 0. } else { let x = (t - a) / fade; (x * 9.).min(1.) * (-3.4 * x).exp() } }

/// There from `a` to `b`, `e` long at each end.
fn hold(t: f32, a: f32, b: f32, e: f32) -> f32 { go(t, a - e, a) * (1. - go(t, b, b + e)) }

struct Rig<'a> {
    bones: &'a [Bone],
    by: HashMap<&'a str, usize>,
    up: Vec<Option<usize>>,
}

/// A pose: each bone's own turn, and how far it is moved, about its parent.
struct Pose<'a> {
    rig: &'a Rig<'a>,
    r: Vec<Q>,
    t: Vec<V3>,
}

impl<'a> Rig<'a> {
    fn new(bones: &'a [Bone]) -> Rig<'a> {
        let by: HashMap<&str, usize> = bones.iter().enumerate().map(|(i, b)| (b.name.as_str(), i)).collect();
        Rig { bones, up: bones.iter().map(|b| b.parent.as_deref().map(|p| by[p])).collect(), by }
    }
    fn at(&self, n: &str) -> V3 { self.bones[self.by[n]].at }
    fn still(&'a self) -> Pose<'a> { Pose { rig: self, r: vec![STILL; self.bones.len()], t: vec![[0.; 3]; self.bones.len()] } }
}

/// A turn from three ways at rest to where they are now: the first exactly, the second as near as it can be.
fn frame(a: V3, b: V3) -> [V3; 3] { let a = unit(a); let c = unit(cross(a, b)); [a, cross(c, a), c] }

fn from_to(rest: [V3; 3], now: [V3; 3]) -> Q {
    // now * rest^T, as a matrix by rows.
    let m: [[f32; 3]; 3] = std::array::from_fn(|r| std::array::from_fn(|c| (0..3).map(|k| now[k][r] * rest[k][c]).sum()));
    let t = m[0][0] + m[1][1] + m[2][2];
    norm(if t > 0. {
        let s = (t + 1.).sqrt() * 2.;
        [(m[2][1] - m[1][2]) / s, (m[0][2] - m[2][0]) / s, (m[1][0] - m[0][1]) / s, s / 4.]
    } else if m[0][0] > m[1][1] && m[0][0] > m[2][2] {
        let s = (1. + m[0][0] - m[1][1] - m[2][2]).sqrt() * 2.;
        [s / 4., (m[0][1] + m[1][0]) / s, (m[0][2] + m[2][0]) / s, (m[2][1] - m[1][2]) / s]
    } else if m[1][1] > m[2][2] {
        let s = (1. + m[1][1] - m[0][0] - m[2][2]).sqrt() * 2.;
        [(m[0][1] + m[1][0]) / s, s / 4., (m[1][2] + m[2][1]) / s, (m[0][2] - m[2][0]) / s]
    } else {
        let s = (1. + m[2][2] - m[0][0] - m[1][1]).sqrt() * 2.;
        [(m[0][2] + m[2][0]) / s, (m[1][2] + m[2][1]) / s, s / 4., (m[1][0] - m[0][1]) / s]
    })
}

/// The middle joint of two bones of `a` and `b` long between `p` and `q`, out to the side `pole` is on.
fn bend(p: V3, q: V3, a: f32, b: f32, pole: V3) -> (V3, V3) {
    let d = sub(q, p);
    let far = len(d).max(1e-6);
    // Never quite straight, and never folded past itself.
    let l = far.clamp((a - b).abs() * 1.02 + 1e-5, (a + b) * 0.9985);
    let w = mul(d, 1. / far);
    let q = add(p, mul(w, l));
    let x = (a * a - b * b + l * l) / (2. * l);
    let h = (a * a - x * x).max(0.).sqrt();
    let side = sub(pole, p);
    let out = unit(sub(side, mul(w, dot(side, w))));
    (add(p, add(mul(w, x), mul(out, h))), q)
}

impl Pose<'_> {
    fn has(&self, n: &str) -> bool { self.rig.by.contains_key(n) }
    fn turn(&mut self, n: &str, deg: V3) { if let Some(j) = self.rig.by.get(n) { self.r[*j] = norm(qmul(euler(deg.map(f64::from)), self.r[*j])) } }
    fn shift(&mut self, n: &str, by: V3) { if let Some(j) = self.rig.by.get(n) { self.t[*j] = add(self.t[*j], by) } }

    fn global(&self, j: usize) -> (Q, V3) {
        let own = self.rig.bones[j].at;
        match self.rig.up[j] {
            None => (self.r[j], add(own, self.t[j])),
            Some(p) => { let (q, o) = self.global(p); (norm(qmul(q, self.r[j])), add(o, turn(q, add(sub(own, self.rig.bones[p].at), self.t[j])))) }
        }
    }
    fn place(&self, n: &str) -> V3 { self.global(self.rig.by[n]).1 }
    fn turned(&self, n: &str) -> Q { self.global(self.rig.by[n]).0 }

    /// Turns a bone so that in the model it stands as `q` says.
    fn stand(&mut self, n: &str, q: Q) {
        let j = self.rig.by[n];
        let up = self.rig.up[j].map_or(STILL, |p| self.global(p).0);
        self.r[j] = norm(qmul(inv(up), q));
    }

    /// Two bones led so that the third is at `to`, bent toward `pole`; `hinge` is across them at rest.
    fn limb(&mut self, [a, b, c]: [&str; 3], to: V3, pole: V3, hinge: V3) {
        let (ra, rb, rc) = (self.rig.at(a), self.rig.at(b), self.rig.at(c));
        let p = self.place(a);
        let (k, e) = bend(p, to, len(sub(rb, ra)), len(sub(rc, rb)), pole);
        let n = unit(cross(sub(e, p), sub(pole, p)));
        // Which way round the hinge was at rest.
        let was = unit(cross(sub(rc, ra), sub(rb, ra)));
        let s = if dot(was, hinge) < 0. { -1. } else { 1. };
        let across = |d: V3, n: V3| frame(d, n);
        self.stand(a, from_to(across(sub(rb, ra), hinge), across(sub(k, p), mul(n, s))));
        self.stand(b, from_to(across(sub(rc, rb), hinge), across(sub(e, k), mul(n, s))));
    }
}

pub fn act(word: &str) -> Option<&'static str> { ACTS.iter().find(|a| a.0 == word || a.1.contains(&word)).map(|a| a.0) }

/// The clip `what` of a robot at `fps` frames a second.
pub fn moved(r: &Robot, what: &str, ask: &Ask, fps: f64) -> Moved {
    let built = r.built();
    let rig = Rig::new(&built.bones);
    // Sizes go with it, times with the root of its size.
    let own = super::kind(&r.kind).map_or(1.8, |k| k.height);
    let k = (r.height / own) as f32;
    let slow = k.sqrt();
    let much = ask.much as f32;
    let machine: Machine = match r.kind.as_str() { "drone" => drone, "spider" => spider, "humanoid" => android, _ => walker };
    let usual = match (r.kind.as_str(), what) {
        ("drone", "idle") => 4., ("drone", "walk") => 2., ("drone", "attack") => 3.0, ("drone", _) => 3.6,
        ("spider", "idle") => 5., ("spider", "walk") => 0.9, ("spider", "attack") => 2.2, ("spider", _) => 3.,
        ("humanoid", "idle") => 5., ("humanoid", "walk") => 1.08, ("humanoid", "attack") => 2.1, ("humanoid", _) => 3.2,
        (_, "idle") => 6., (_, "walk") => 2.4, (_, "attack") => 6.4, _ => 5.,
    } * slow;
    let speeds = match r.kind.as_str() { "drone" => 5., "spider" => 1.1, "humanoid" => 1.35, _ => 2.3 };
    let speed = ask.speed.map_or(speeds * k / slow, |s| s as f32);
    // A faster walk is quicker steps as well as longer ones.
    let step = if what == "walk" && r.kind != "drone" { usual * (speeds * k / slow / speed.max(0.05)).clamp(0.3, 4.).powf(0.55) } else { usual };
    let rounds = if what == "walk" { ask.seconds.map_or(1., |s| (s as f32 / step).round().max(1.)) } else { 1. };
    let seconds = ask.seconds.map_or(step, |s| s as f32);
    // Whole frames, so that a loop meets itself.
    let n = ((seconds as f64 * fps).round() as usize).max(2);
    let seconds = n as f64 / fps;
    let looped = matches!(what, "idle" | "walk");
    let ctx = Ctx { k, much, speed, cycle: seconds as f32 / rounds, legs: r.legs };
    let mut keys: Vec<Vec<Keyed>> = vec![Vec::new(); built.bones.len()];
    let mut last: Vec<Option<[f64; 3]>> = vec![None; built.bones.len()];
    for i in 0..=n {
        let t = i as f64 / fps;
        // A loop's last frame is its first.
        let u = if looped { (i as f32 / n as f32 * rounds).fract() } else { i as f32 / n as f32 };
        let mut p = rig.still();
        machine(&mut p, what, u, &ctx);
        if ask.travel && what == "walk" { p.shift("root", [0., -speed * t as f32, 0.]) }
        for (j, l) in last.iter_mut().enumerate() {
            let mut e = angles(p.r[j]);
            // The same turn, written near the last.
            if let Some(l) = l { for k in 0..3 { e[k] += ((l[k] - e[k]) / 360.).round() * 360. } }
            *l = Some(e);
            keys[j].push(Keyed { t, rot: Some(e.map(|x| (x * 1e4).round() / 1e4)), at: Some(p.t[j].map(|x| (f64::from(x) * 1e6).round() / 1e6)) });
        }
    }
    let keys = built.bones.iter().zip(keys).filter_map(|(b, mut k)| {
        let same = |a: &Option<[f64; 3]>, b: &Option<[f64; 3]>, e: f64| a.iter().flatten().zip(b.iter().flatten()).all(|(x, y)| (x - y).abs() < e);
        let (turns, goes) = (k.iter().any(|x| !same(&x.rot, &Some([0.; 3]), 1e-3)), k.iter().any(|x| !same(&x.at, &Some([0.; 3]), 1e-6)));
        if !turns && !goes { return None }
        k.iter_mut().for_each(|x| { if !turns { x.rot = None }; if !goes { x.at = None } });
        Some((b.name.clone(), k))
    }).collect();
    let c = |s: f32| f64::from(s) * seconds;
    let cues = match (r.kind.as_str(), what) {
        ("drone", "attack") => SHOTS.iter().enumerate().map(|(i, s)| ("fire", c(*s), None, if i % 2 == 0 { "barrel_l" } else { "barrel_r" })).collect(),
        ("spider", "attack") => vec![("strike", c(0.40), Some(c(0.10)), "head")],
        ("humanoid", "attack") => vec![("strike", c(0.36), Some(c(0.10)), "hand_r")],
        ("mech", "attack") => vec![("spin_up", c(0.09), None, "barrel_r"), ("fire", c(0.20), Some(c(0.19)), "barrel_r"), ("cannon", c(CANNON[0]), None, "barrel_l"), ("cannon", c(CANNON[1]), None, "barrel_l"), ("rockets", c(ROCKETS.0), Some(c(ROCKETS.1 * 12.)), "torso")],
        (_, "shut_down") => vec![("power_off", c(0.12), None, "root")],
        _ => Vec::new(),
    };
    Moved { seconds, looped, keys, cues }
}

/// Degrees about x, then y, then z that make a turn.
fn angles(q: Q) -> [f64; 3] {
    let [x, y, z, w] = q.map(f64::from);
    let s = (2. * (w * y - z * x)).clamp(-1., 1.);
    let r = if s.abs() > 0.999_999 { [0., s.asin(), 2. * s.signum() * (-x).atan2(w)] } else { [(2. * (w * x + y * z)).atan2(1. - 2. * (x * x + y * y)), s.asin(), (2. * (w * z + x * y)).atan2(1. - 2. * (y * y + z * z))] };
    r.map(f64::to_degrees)
}

struct Ctx {
    /// Times its usual size.
    k: f32,
    much: f32,
    speed: f32,
    cycle: f32,
    legs: u32,
}

type Machine = fn(&mut Pose, &str, f32, &Ctx);

/// Its lights drawn in behind what they shine through, each its own way: `off` 0 as they are, 1 out.
fn dark(p: &mut Pose, off: f32) { for (i, b) in p.rig.bones.iter().enumerate() { if b.sink != [0.; 3] { p.t[i] = add(p.t[i], mul(b.sink, off)) } } }

/// Two waves that go round whole in the loop, neither with the other.
fn wave(u: f32, a: f32, b: f32, s: f32) -> f32 { 0.65 * ((u * a + s) * TAU).sin() + 0.35 * ((u * b + s * 1.7) * TAU).sin() }

// ------------------------------------------------------------------ on two legs, or on many: where a foot is

/// A foot in its round: how far along its way (1 before, -1 behind), how high (0 to 1), whether it bears, and how far
/// through its stand or its swing it is. `duty`: the share of the round it stands.
struct Step { along: f32, high: f32, stands: bool, t: f32 }

fn step(phase: f32, duty: f32) -> Step {
    let p = phase.rem_euclid(1.);
    if p < duty { let t = p / duty; return Step { along: 1. - 2. * t, high: 0., stands: true, t } }
    let t = (p - duty) / (1. - duty);
    // It leaves and lands with the ground's own speed under it, so it neither drags nor stamps along.
    let v = -2. * (1. - duty) / duty;
    let (t2, t3) = (t * t, t * t * t);
    let along = -(2. * t3 - 3. * t2 + 1.) + (t3 - 2. * t2 + t) * v + (-2. * t3 + 3. * t2) + (t3 - t2) * v;
    Step { along, high: (PI * t.powf(0.85)).sin().max(0.).powf(0.9), stands: false, t }
}

// ------------------------------------------------------------------ the drone

/// When its guns fire, one after the other, as shares of the clip.
const SHOTS: [f32; 6] = [0.335, 0.390, 0.445, 0.500, 0.555, 0.610];

fn drone(p: &mut Pose, what: &str, u: f32, c: &Ctx) {
    let k = c.k;
    let sides = ["front_l", "front_r", "rear_l", "rear_r"];
    // How far up it is, how fast its fans go round (whole turns in a loop), how far its legs are folded.
    let up = 0.85 * k;
    let whole = |per: f32| (per * c.cycle).round();
    // How far its legs are splayed as they take its weight.
    let mut give = 0f32;
    let (mut high, mut spun, mut fold) = (up, u * whole(7.), 1.);
    let mut lean;
    match what {
        "idle" => {
            let (x, y) = (wave(u, 1., 2., 0.6), wave(u, 1., 3., 0.1));
            lean = [1.8 * wave(u, 1., 2., 0.), 2.4 * wave(u, 1., 3., 0.4), 2.6 * wave(u, 1., 2., 0.7)];
            high += 0.026 * k * wave(u, 1., 2., 0.2);
            p.shift("hull", [0.020 * k * x, 0.016 * k * y, 0.]);
            // Each fan leans for itself, against the way it drifts.
            for (i, s) in sides.iter().enumerate() { let o = i as f32 * 0.21; p.turn(&format!("duct_{s}"), [6.5 * c.much * (0.6 * wave(u, 2., 5., o) - 0.6 * y), 4.0 * c.much * (0.5 * wave(u, 3., 4., o + 0.3) - 0.6 * x), 0.]) }
            // It looks: to one side, to the other, down and back.
            let look = snap(u, 0.12, 0.20) - snap(u, 0.38, 0.47) * 1.9 + snap(u, 0.68, 0.77) * 0.9;
            p.turn("gimbal", [0., 0., 34. * look * c.much]);
            p.turn("eye", [-14. * hold(u, 0.20, 0.36, 0.05) + 10. * hold(u, 0.50, 0.64, 0.05), 0., 0.]);
        }
        "walk" => {
            let w = (c.speed / (5. * k.sqrt())).clamp(0., 1.6) * c.much;
            // It surges and settles, and swings from side to side; the fans lean first and the hull after them.
            let (a, b) = (|s: f32| ((u - s) * TAU).sin(), |s: f32| ((u - s) * TAU).cos());
            lean = [(15. + 1.8 * a(0.10)) * w, 2.6 * b(0.12) * w.min(1.), 1.1 * b(0.20) * w.min(1.)];
            high += k * (0.12 + 0.022 * b(0.30) + 0.008 * wave(u, 2., 3., 0.1));
            p.shift("hull", [0.022 * k * a(0.12) * w.min(1.), -0.022 * k * a(0.22) * w.min(1.), 0.]);
            for (i, s) in sides.iter().enumerate() { let o = i as f32 * 0.17; p.turn(&format!("duct_{s}"), [(14. + 4.5 * a(-0.06)) * w + 1.5 * wave(u, 3., 4., o), 3.5 * b(-0.04) * w.min(1.), 0.]) }
            p.turn("eye", [-(12.5 + 1.8 * a(0.12)) * w, 0., 0.]);
            p.turn("gimbal", [0., 0., -4.0 * b(0.20) * w.min(1.) + 4. * wave(u, 1., 2., 0.5)]);
            for s in ["l", "r"] { p.turn(&format!("aerial_{s}"), [-14. * w - 5. * wave(u, 3., 4., 0.2), 0., 0.]) }
        }
        "attack" => {
            let m = c.much;
            // It pulls up and lets its guns down, drops its nose and dives in firing one after the other, and breaks away.
            let up = hold(u, 0.13, 0.17, 0.09);
            let on = go(u, 0.20, 0.31) * (1. - go(u, 0.66, 0.74));
            let off = hold(u, 0.76, 0.79, 0.09);
            let guns = go(u, 0.05, 0.17) * (1. - go(u, 0.84, 0.95));
            let far = go(u, 0.20, 0.62) * (1. - go(u, 0.66, 0.96));
            // As it fires it is pushed back, and draws its aim from one side to the other.
            let back = go(u, 0.32, 0.62) * (1. - go(u, 0.66, 0.90));
            let sweep = go(u, 0.24, 0.32) - 2. * go(u, 0.35, 0.60) + go(u, 0.66, 0.78);
            lean = [(-13. * up + 17. * on - 17. * off) * m, (5. * off - 4. * sweep) * m, (-7. * off + 9. * sweep) * m];
            p.shift("hull", [0.03 * k * sweep * m, k * (0.07 * up + (-0.24 * far + 0.15 * back) * m), k * (0.055 * up + 0.060 * on + 0.080 * off)]);
            for (i, s) in sides.iter().enumerate() { let front = if i < 2 { 1. } else { -1. }; p.turn(&format!("duct_{s}"), [(-15. * hold(u, 0.09, 0.13, 0.07) + 17. * hold(u, 0.19, 0.40, 0.07) - 21. * hold(u, 0.69, 0.76, 0.06)) * m + front * 1.5 * wave(u, 5., 7., 0.1 * i as f32), 0., 0.]) }
            p.turn("gimbal", [0., 0., -26. * (go(u, 0.02, 0.10) - go(u, 0.14, 0.22))]);
            p.turn("eye", [-11. * on * m, 0., 0.]);
            for s in ["l", "r"] { p.shift(&format!("gun_{s}"), [0., 0., -0.026 * k * guns]); p.turn(&format!("gun_{s}"), [-(11. * on) * m, 0., 0.]) }
            for (i, s) in SHOTS.into_iter().enumerate() {
                let (side, d) = if i % 2 == 0 { ("l", 1.) } else { ("r", -1.) };
                let j = kick(u, s, 0.080);
                p.shift(&format!("barrel_{side}"), [0., 0.054 * k * j, 0.]);
                p.shift(&format!("gun_{side}"), [0., 0.010 * k * j, 0.]);
                let b = kick(u, s, 0.090) * m;
                lean = add(lean, [-6.0 * b, 0., -4.6 * d * b]);
                p.shift("hull", [0., 0.042 * k * b, 0.012 * k * b]);
            }
        }
        _ => {
            // Down, legs out, a dip on them as they give, the fans run out, the eye sinks.
            fold = 1. - go(u, 0.06, 0.30);
            let down = go(u, 0.10, 0.52);
            let dip = 0.026 * kick(u, 0.505, 0.17) - 0.006 * kick(u, 0.63, 0.10) + 0.006 * go(u, 0.52, 0.72);
            high = up * (1. - down) - k * dip;
            // So far out that their feet stay on the floor as the hull comes down on them.
            let sink = |d: f32| 0.062 * d.to_radians().sin() + 0.150 * (1. - d.to_radians().cos());
            let (mut a, mut b) = (0f32, 40f32);
            for _ in 0..16 { let h = (a + b) / 2.; if sink(h) < dip.max(0.) { a = h } else { b = h } }
            give = a;
            lean = [2.5 * hold(u, 0.12, 0.44, 0.08) + 1.6 * kick(u, 0.51, 0.14), 1.5 * wave(u, 2., 3., 0.) * (1. - down), 0.];
            // They go round fully to 0.52 and are still at 0.92: the turns add up as the speed falls away.
            let full = 7. * c.cycle;
            let e = ((u - 0.52) / 0.40).clamp(0., 1.);
            spun = full * (u.min(0.52) + 0.40 * (e - e * e + e * e * e / 3.));
            for (i, s) in sides.iter().enumerate() { let late = 0.025 * i as f32; p.turn(&format!("duct_{s}"), [if i < 2 { 8. } else { -6. } * snap(u, 0.72 + late, 0.88 + late), if s.ends_with('l') { 11. } else { -11. } * snap(u, 0.70 + late, 0.86 + late), 0.]) }
            p.turn("eye", [58. * snap(u, 0.66, 0.82), 0., 0.]);
            for s in ["l", "r"] { p.turn(&format!("aerial_{s}"), [-34. * snap(u, 0.72, 0.88), 0., 0.]) }
            dark(p, go(u, 0.60, 0.63) * 0.5 + go(u, 0.66, 0.69) * 0.5);
        }
    }
    // The light over an eye sits in its barrel, which looks along -Y.
    p.shift("hull", [0., 0., high]);
    p.turn("hull", lean);
    for (i, s) in sides.iter().enumerate() {
        let way = if i % 3 == 0 { 1. } else { -1. };
        p.turn(&format!("rotor_{s}"), [0., 0., way * (spun.rem_euclid(1.)) * 360.]);
        let (side, end) = (if s.ends_with('l') { 1. } else { -1. }, if s.starts_with("front") { -1. } else { 1. });
        p.turn(&format!("gear_{s}"), [end * 86. * fold, -side * give, side * end * 15. * fold]);
    }
}

// ------------------------------------------------------------------ the spider

fn spider(p: &mut Pose, what: &str, u: f32, c: &Ctx) {
    let k = c.k;
    let legs = ways(c.legs).len();
    let (body, mut lean): (V3, V3);
    let mut feet: Vec<(String, V3, f32)> = Vec::new();
    let each = |f: &mut dyn FnMut(usize, &str, f32)| for i in 1..=legs { f(i, "l", 1.); f(i, "r", -1.) };
    match what {
        "idle" => {
            // It breathes through its knees, and leans over one pair and then the other.
            let rise = (u * TAU).sin();
            body = [0.022 * k * wave(u, 1., 2., 0.3), 0.012 * k * wave(u, 1., 3., 0.), k * (0.026 * rise + 0.006 * wave(u, 3., 4., 0.))];
            lean = [1.8 * wave(u, 1., 2., 0.1), 2.4 * wave(u, 1., 2., 0.5), 2.2 * wave(u, 1., 2., 0.8)];
            let look = snap(u, 0.10, 0.16) - 1.8 * snap(u, 0.34, 0.42) + 0.8 * snap(u, 0.62, 0.70);
            p.turn("head", [6. * wave(u, 1., 2., 0.2), 0., 19. * look * c.much]);
            for s in ["l", "r"] { let d = if s == "l" { 1. } else { -1. }; let m = hold(u, 0.18, 0.20, 0.02) + hold(u, 0.24, 0.26, 0.02) + 0.7 * hold(u, 0.72, 0.74, 0.03); p.turn(&format!("jaw_{s}"), [0., 0., d * 24. * m]) }
            p.turn("abdomen", [4.5 * ((u - 0.10) * TAU).sin() + 1.2 * wave(u, 2., 3., 0.25), 0., 7.5 * ((u - 0.18) * TAU).sin()]);
            // A forefoot drums on the ground; a hind one is lifted and set down where it was.
            each(&mut |i, s, d| {
                let h = if i == 1 && d > 0. { 1.0 * hold(u, 0.46, 0.475, 0.030) + 0.8 * hold(u, 0.545, 0.555, 0.022) + 0.8 * hold(u, 0.610, 0.620, 0.022) } else if i + 1 == legs && d < 0. { hold(u, 0.80, 0.84, 0.04) } else { 0. };
                feet.push((format!("{i}_{s}"), [0., -0.05 * k * h, 0.150 * k * h], if i == 1 { -10. * h } else { 0. }));
            });
        }
        "walk" => {
            let duty = 0.60;
            let half = c.speed * c.cycle * duty / 2.;
            let lift = 0.175 * k * c.much;
            each(&mut |i, s, d| {
                // Half of them bear at any time, each between two of the others.
                let off = if (i + usize::from(d < 0.)).is_multiple_of(2) { 0. } else { 0.5 } + 0.045 * i as f32;
                let st = step(u + off, duty);
                // Up and over, and straight down at the end of it.
                let high = if st.stands { 0. } else { (PI * st.t.powf(1.22)).sin().max(0.).powf(0.72) };
                feet.push((format!("{i}_{s}"), [0., -half * st.along, lift * high], if st.stands { 0. } else { 20. * (PI * st.t).sin() }));
            });
            // Down as each half of them takes the weight, and over to that side.
            let w = u * TAU;
            body = [0.022 * k * (w - 0.5).sin(), 0.008 * k * (2. * w).sin(), k * (0.017 * (2. * w - 0.9).cos() - 0.012 * kick((u * 2.).fract() / 2., 0.02, 0.10))];
            lean = [2.4 * (2. * w + 0.6).sin(), 4.4 * (w + 0.4).sin(), 3.0 * w.cos()];
            p.turn("abdomen", [5.0 * (2. * w - 0.8).sin(), 0., -8.0 * (w - 0.7).cos()]);
            p.turn("head", [-2.0 * (2. * w + 0.2).sin(), -2.6 * (w + 0.4).sin(), -3.4 * w.cos()]);
        }
        "attack" => {
            // It rears on its hind legs, forelegs up and jaws wide, holds, and is on its prey at once.
            let rear = go(u, 0.05, 0.25) * (1. - go(u, 0.345, 0.415));
            let hit = go(u, 0.350, 0.415) * (1. - go(u, 0.60, 0.86));
            let jolt = kick(u, 0.415, 0.16);
            let m = c.much;
            body = [0.012 * k * wave(u, 5., 7., 0.) * rear, k * (0.13 * rear - 0.36 * hit * m), k * (0.17 * rear - 0.15 * hit * m + 0.03 * jolt)];
            lean = [-29. * rear * m + 11. * hit * m - 4. * jolt, 0., 0.];
            p.turn("head", [13. * rear - 13. * hit + 7. * jolt, 0., 2.5 * wave(u, 6., 9., 0.3) * rear]);
            // Wide till it is there, then shut at once, and once more.
            let open = go(u, 0.10, 0.22) * (1. - go(u, 0.392, 0.462)) + 0.75 * hold(u, 0.530, 0.540, 0.060);
            for (s, d) in [("l", 1.), ("r", -1.)] { p.turn(&format!("jaw_{s}"), [0., 0., d * (50. * open - 15. * go(u, 0.392, 0.462) * (1. - go(u, 0.62, 0.80)) * (1. - hold(u, 0.530, 0.540, 0.060)))]) }
            p.turn("abdomen", [15. * rear * m + 13. * hit * m - 6. * jolt, 0., 0.]);
            each(&mut |i, s, d| {
                let f = |x: V3| [x[0] * d * k, x[1] * k, x[2] * k];
                let by = if i == 1 {
                    // Drawn in over its knees, and thrown out ahead from there.
                    let up = f([-0.24, 0.30, 0.56 + 0.035 * wave(u, 4., 6., 0.25 * d)]);
                    let stab = f([-0.22, -0.46, 0.]);
                    let back = go(u, 0.66, 0.84);
                    add(add(mul(up, rear * m.min(1.2)), mul(stab, go(u, 0.34, 0.40) * (1. - back))), [0., 0., 0.12 * k * (PI * back).sin().max(0.)])
                } else if i == 2 && legs == 4 {
                    let up = f([0.10, -0.12, 0.30]);
                    let back = go(u, 0.70, 0.88);
                    add(add(mul(up, rear * m.min(1.2)), mul(f([0.02, -0.22, 0.]), go(u, 0.35, 0.41) * (1. - back))), [0., 0., 0.10 * k * (PI * back).sin().max(0.)])
                } else { [0.; 3] };
                feet.push((format!("{i}_{s}"), by, if i == 1 { -26. * rear } else { 0. }));
            });
        }
        _ => {
            // Power goes: a shudder, the body sinks between its legs to the floor, bounces, and its back comes down last.
            let sink = go(u, 0.16, 0.50);
            let b = 0.030 * kick(u, 0.505, 0.16) - 0.008 * kick(u, 0.62, 0.10);
            let shake = hold(u, 0.05, 0.12, 0.03) * wave(u, 26., 41., 0.);
            body = [0.006 * k * shake, 0., k * (-0.428 * sink + b)];
            lean = [2.0 * go(u, 0.44, 0.56) - 1.5 * hold(u, 0.24, 0.38, 0.08), 3.0 * hold(u, 0.20, 0.40, 0.08), 1.2 * shake];
            // Its back is held up a while longer, and drops; then its head, and one leg slides away from under it.
            let drop = go(u, 0.690, 0.735);
            p.turn("abdomen", [11. * sink * (1. - drop) - 3.5 * drop + 3.2 * kick(u, 0.735, 0.08), 0., 0.]);
            lean[0] += 1.2 * kick(u, 0.735, 0.09);
            p.turn("head", [-0.8 * sink * (1. - go(u, 0.78, 0.83)) - 3. * go(u, 0.78, 0.83) - 2. * kick(u, 0.83, 0.07), 0., 5. * snap(u, 0.79, 0.90)]);
            for (s, d) in [("l", 1.), ("r", -1.)] { p.turn(&format!("jaw_{s}"), [-34. * go(u, 0.24, 0.46), 0., d * 24. * snap(u, 0.56, 0.72)]) }
            dark(p, go(u, 0.10, 0.13) * 0.5 + go(u, 0.20, 0.23) * 0.5);
            let slid = go(u, 0.83, 0.92);
            each(&mut |i, s, d| {
                let w = ways(c.legs)[i - 1].to_radians();
                let far = if i == 2 && d < 0. { 0.115 * k * slid } else { 0. };
                // It gives, jerks up and comes down further out.
                let up = if far > 0. { 0.045 * k * (PI * slid).sin().max(0.).sqrt() } else { 0. };
                feet.push((format!("{i}_{s}"), [d * w.sin() * far, -w.cos() * far, up], 0.));
            });
        }
    }
    p.shift("hull", body);
    p.turn("hull", lean);
    for (n, by, tip) in feet {
        let [cx, fe, ti, fo] = ["coxa", "femur", "tibia", "foot"].map(|b| format!("{b}_{n}"));
        let r = p.rig;
        let (rc, rf, ra) = (r.at(&cx), r.at(&fe), r.at(&fo));
        let to = add(ra, by);
        // The hip turns toward the foot, about the body's own upright.
        let (q, o) = p.global(r.by[cx.as_str()]);
        let q = qmul(q, inv(p.r[r.by[cx.as_str()]]));
        let d = turn(inv(q), sub(to, o));
        let e = sub(rf, rc);
        p.turn(&cx, [0., 0., (d[1].atan2(d[0]) - e[1].atan2(e[0])).sin().atan2((d[1].atan2(d[0]) - e[1].atan2(e[0])).cos()).to_degrees()]);
        let f = p.place(&fe);
        let hinge = unit(cross(Z, [e[0], e[1], 0.]));
        p.limb([&fe, &ti, &fo], to, add(f, [0., 0., 10. * k]), hinge);
        // The foot stands as it stood, but for how it is tipped as it swings; it turns with its leg.
        let out = unit([ra[0] - rc[0], ra[1] - rc[1], 0.]);
        p.stand(&fo, axis(cross(Z, out), tip.to_radians()));
    }
}

// ------------------------------------------------------------------ on two legs

/// Where a foot of heel and ball is when tipped: its toes up about the heel, its heel up about the ball.
fn tipped(ankle: V3, heel: V3, ball: V3, deg: f32) -> V3 {
    let about = if deg < 0. { heel } else { ball };
    add(about, turn(axis(X, deg.to_radians()), sub(ankle, about)))
}

struct Two { hips: V3, lean: V3, feet: [(V3, f32); 2] }

fn android(p: &mut Pose, what: &str, u: f32, c: &Ctx) {
    let k = c.k * (1.9 / 1.8);
    let mut b = Two { hips: [0., 0., -0.012 * k], lean: [0.; 3], feet: [([0.; 3], 0.); 2] };
    // Each arm: where its hand is from the shoulder, and how the hand is turned.
    let rest = |d: f32| [d * 0.125, -0.035, -0.505];
    let mut hands = [rest(1.), rest(-1.)];
    let mut fists = [0.25f32, 0.25];
    let mut elbows = [[0.55f32, 0.75, -0.3], [-0.55, 0.75, -0.3]];
    // Of its right hand, each finger's own share; and how far its arms hang straight down whatever its back does.
    let mut ripple = [0f32; 4];
    let mut hang = 0f32;
    // How far out either knee points.
    let mut knees = [0.10f32; 2];
    let (back, head): (V3, V3);
    match what {
        "idle" => {
            // It stands on one leg, then on the other: over it, that hip up, the shoulders the other way.
            let on = -1. + 2. * (go(u, 0.32, 0.43) - go(u, 0.86, 0.98));
            let breath = (u * 2. * TAU).sin();
            b.feet[0] = ([0.034 * k, -0.055 * k, 0.], 0.);
            b.feet[1] = ([-0.030 * k, 0.045 * k, 0.], 0.);
            b.hips = [0.064 * k * on, k * (-0.006 + 0.006 * wave(u, 1., 3., 0.4)), k * (-0.030 - 0.010 * (1. - on * on) + 0.003 * breath)];
            b.lean = [0.6 * breath, -6.4 * on, 5.0 * on];
            back = [1.8 + 1.8 * breath, 9.0 * on, -5.0 * on];
            let look = snap(u, 0.06, 0.11) - snap(u, 0.24, 0.30);
            // It tries a hand: up before it, one finger after another, shut, and down; it watches it all the while.
            let t = hold(u, 0.53, 0.76, 0.06);
            head = [23. * t + 1.2 * breath, -2.0 * on, 27. * look * c.much - 25. * t];
            hands[1] = add(hands[1], mul([0.060, -0.265, 0.270], t));
            elbows[1] = [-0.75, 0.55, -0.5];
            for (i, x) in ripple.iter_mut().enumerate() { let o = 0.013 * i as f32; *x = t * (0.70 * hold(u, 0.590 + o, 0.600 + o, 0.028) + 0.72 * hold(u, 0.705, 0.720, 0.030)) }
            fists[1] = 0.25 - 0.10 * t;
            hands[0] = add(hands[0], [0.012 - 0.010 * on, 0.006 * on, 0.004 * breath]);
        }
        "walk" => {
            let duty = 0.61;
            let half = c.speed * c.cycle * duty / 2.;
            let quick = (c.speed / (1.35 * c.k.sqrt())).clamp(0.3, 2.);
            for (i, off) in [0., 0.5].into_iter().enumerate() {
                let s = step(u + off, duty);
                let d = if i == 0 { 1. } else { -1. };
                let tip = if s.stands { -17. * quick.min(1.3) * (1. - go(s.t, 0., 0.16)) + 30. * go(s.t, 0.66, 1.) } else { 30. * (1. - go(s.t, 0., 0.42)) - 17. * quick.min(1.3) * go(s.t, 0.5, 1.) };
                b.feet[i] = ([0.008 * k * d, -half * s.along, 0.066 * k * c.much * s.high], tip);
            }
            let (w, w2) = (u * TAU, u * 2. * TAU);
            // Low just after a foot takes the weight, high as the other goes by; over the foot that stands, the free hip down.
            b.hips = [0.036 * k * (w - 0.35).sin(), -0.020 * k, k * (-0.042 - 0.024 * (w2 - 0.75).cos())];
            b.lean = [4.5, -7.6 * (w - 0.55).sin(), -8.5 * w.cos()];
            back = [6.5 + 1.8 * (w2 + 0.4).sin(), 9.4 * (w - 0.55).sin(), 18. * w.cos()];
            // It nods a little after each foot comes down.
            let nod = kick((u * 2.).fract() / 2., 0.03, 0.22);
            head = [-7.0 - 1.2 * (w2 + 0.4).sin() + 4.5 * nod, -1.6 * (w - 0.55).sin(), -9.0 * w.cos()];
            for (i, d) in [1f32, -1.].into_iter().enumerate() {
                // Against the leg of its own side.
                let a = -(w + if i == 0 { 0. } else { PI }).cos() * quick.min(1.4) * c.much;
                hands[i] = [d * (0.066 - 0.022 * a.max(0.)), -0.050 - 0.185 * a, -0.490 + 0.055 * a.max(0.) + 0.018 * a.abs()];
                elbows[i] = [d * 0.22, 0.90, -0.3];
                fists[i] = 0.35;
            }
        }
        "attack" => {
            let m = c.much;
            // Guard, wound up on its right side with the weight behind, a step in and a straight right that goes through from
            // the heel to the fist, back faster than it came, and guard again.
            let guard = go(u, 0.03, 0.15) * (1. - go(u, 0.74, 0.95));
            let wind = go(u, 0.14, 0.27) * (1. - go(u, 0.295, 0.370));
            let hit = go(u, 0.300, 0.375) * (1. - go(u, 0.405, 0.500));
            let past = hold(u, 0.385, 0.415, 0.022);
            let jolt = kick(u, 0.375, 0.09);
            let stepped = go(u, 0.255, 0.345) * (1. - go(u, 0.70, 0.86));
            let up = hold(u, 0.290, 0.305, 0.036) + hold(u, 0.76, 0.80, 0.06);
            // It takes up its stance a foot at a time, and leaves it so.
            let (one, two) = (go(u, 0.02, 0.12) * (1. - go(u, 0.70, 0.86)), go(u, 0.12, 0.22) * (1. - go(u, 0.86, 0.955)));
            let (lift1, lift2) = (hold(u, 0.066, 0.074, 0.050), hold(u, 0.166, 0.174, 0.050) + hold(u, 0.900, 0.912, 0.048));
            let drive = go(u, 0.300, 0.385) * (1. - go(u, 0.46, 0.66));
            b.feet[0] = ([0.045 * k * one, k * (-0.10 * one - 0.27 * stepped), k * (0.060 * up + 0.045 * lift1)], -9. * hold(u, 0.315, 0.330, 0.02));
            b.feet[1] = ([-0.085 * k * two, 0.16 * k * two, 0.045 * k * lift2], 46. * drive * m.min(1.2));
            knees = [0.10 + 0.5 * guard, 0.10 + 1.5 * guard];
            // Out of reach again once it has struck, its weight on the foot behind.
            let sway = hold(u, 0.555, 0.610, 0.055);
            b.hips = [k * (-0.030 * wind + 0.030 * hit - 0.045 * sway), k * (0.065 * wind - 0.390 * drive - 0.030 * past + 0.075 * sway), k * (-0.030 * sway - 0.055 * guard - 0.035 * wind - 0.045 * drive - 0.040 * stepped)];
            b.lean = [3. * guard + 15. * hit + 3. * past, 0., -20. * wind * m + 38. * drive * m - 8. * guard];
            back = [4. * guard - 3. * wind + 13. * hit * m + 5. * past - 11. * sway, 4. * hit - 7. * sway, -30. * wind * m + 32. * hit * m + 7. * past - 6. * jolt];
            head = [9. * guard - 15. * hit - 2. * past - 5. * sway, -9. * hit, -(back[2] + b.lean[2]) * 0.92];
            let mix = |a: V3, b: V3, t: f32| add(a, mul(sub(b, a), t));
            hands[0] = mix(rest(1.), [-0.105, -0.315, 0.070], guard);
            hands[1] = mix(rest(-1.), [0.110, -0.215, 0.060], guard);
            hands[1] = mix(hands[1], [0.045, -0.095, -0.050], wind * m.min(1.2));
            hands[1] = mix(hands[1], [-0.415, -0.350, 0.300], hit);
            hands[1] = add(hands[1], [0., -0.030 * past + 0.025 * jolt, 0.]);
            hands[0] = mix(hands[0], [-0.060, -0.170, -0.010], hit);
            fists = [0.25 + 0.75 * guard; 2];
            elbows = [[0.22, 0.18, -1.0], [-0.26 - 0.10 * wind, 0.25 + 0.35 * wind, -1.0]];
        }
        _ => {
            // Its lights go, its head falls; a foot slips back, it comes down on that knee and its trunk after it.
            dark(p, go(u, 0.06, 0.09) * 0.5 + go(u, 0.14, 0.17) * 0.5);
            let bow = go(u, 0.16, 0.30) * 0.35 + go(u, 0.44, 0.64) * 0.65;
            let fall = go(u, 0.29, 0.555);
            let back_off = go(u, 0.29, 0.47);
            let j = kick(u, 0.555, 0.12);
            let slump = go(u, 0.70, 0.82);
            b.feet[1] = ([-0.02 * k * back_off, 0.400 * k * back_off, 0.050 * k * hold(u, 0.35, 0.39, 0.06)], 74. * go(u, 0.33, 0.52));
            b.feet[0] = ([0.045 * k * back_off, -0.105 * k * back_off, 0.028 * k * hold(u, 0.36, 0.38, 0.05)], 0.);
            b.hips = [k * -0.018 * fall, k * (0.030 * fall + 0.012 * slump), k * (-0.012 - 0.4835 * fall - 0.006 * j - 0.010 * slump)];
            b.lean = [9. * bow + 2. * j, 3.5 * fall, -5. * fall];
            back = [34. * bow + 6. * j + 7. * slump, -3. * bow, 4. * slump];
            // Not so far that its face lies on its chest: its back does the rest.
            let nod = snap(u, 0.12, 0.28);
            head = [(29. - 15. * bow) * nod + 4. * j, 0., (10. - 6. * bow) * nod];
            hang = go(u, 0.16, 0.34);
            for (i, d) in [1f32, -1.].into_iter().enumerate() {
                // They swing a little, and less and less.
                let s = ((u - 0.555) * 17. + 0.4 * i as f32).sin() * go(u, 0.44, 0.56) * (-(u - 0.555).max(0.) * 7.5).exp();
                hands[i] = [d * 0.055, -0.030 + 0.060 * s, -0.512];
                fists[i] = 0.25 + 0.16 * bow;
            }
        }
    }
    p.shift("pelvis", b.hips);
    p.turn("pelvis", b.lean);
    for (n, s) in [("spine_01", 0.12), ("spine_02", 0.20), ("spine_03", 0.26), ("spine_04", 0.24), ("spine_05", 0.18)] { p.turn(n, mul(back, s)) }
    for (n, s) in [("neck_01", 0.2), ("neck_02", 0.3), ("head", 0.5)] { p.turn(n, mul(head, s)) }
    for (i, side) in ["l", "r"].into_iter().enumerate() {
        let d = if i == 0 { 1f32 } else { -1. };
        let n = |b: &str| format!("{b}_{side}");
        let (by, tip) = b.feet[i];
        let (a, ball) = (p.rig.at(&n("foot")), p.rig.at(&n("ball")));
        // The sole ends at 9.6 cm behind and bends at the ball.
        let (heel, toe) = ([a[0], 0.096 * k, 0.], ball);
        let at = add(tipped(a, heel, toe, tip), by);
        let hip = p.place(&n("thigh"));
        p.limb([&n("thigh"), &n("calf"), &n("foot")], at, add(hip, [knees[i] * k * d, -4. * k, -0.4 * k]), X);
        p.stand(&n("foot"), axis(X, tip.to_radians()));
        // Its toes stay on the floor as the heel comes up.
        if tip > 0. { p.turn(&n("ball"), [-tip * (1. - 0.5 * (by[2] / (0.05 * k)).clamp(0., 1.)), 0., 0.]) }
        // ---- the arm
        let q = p.turned("spine_05");
        let o = p.place(&n("upperarm"));
        // Where its back would have it, or straight down from the shoulder.
        let to = { let (a, b) = (turn(q, mul(hands[i], k)), mul(hands[i], k)); let m = add(a, mul(sub(b, a), hang)); let far = len(a) + (len(b) - len(a)) * hang; add(o, mul(unit(m), far)) };
        let pole = add(o, turn(q, mul(elbows[i], 3. * k)));
        let (ru, rh) = (p.rig.at(&n("upperarm")), p.rig.at(&n("hand")));
        // At rest the arm is all but straight: its hinge is across it and its front.
        let hinge = unit(cross(sub(rh, ru), [0., -1., 0.]));
        p.limb([&n("upperarm"), &n("lowerarm"), &n("hand")], to, pole, hinge);
        // A machine's hand is as its forearm is; its fingers close about their knuckles.
        let f = fists[i];
        for (n, (g, s)) in [("index", 0.9), ("middle", 1.), ("ring", 1.05), ("pinky", 1.1)].into_iter().enumerate() {
            let f = f + if i == 1 { ripple[n] } else { 0. };
            for (j, a) in [(1, 62.), (2, 82.), (3, 52.)] {
                let name = format!("{g}_0{j}_{side}");
                // Across the finger, in the plane of the palm.
                let w = p.rig.at(&format!("{g}_02_{side}"));
                let v = sub(w, p.rig.at(&format!("{g}_01_{side}")));
                let ax = unit(cross(v, unit(cross([0., -1., 0.], v))));
                if p.has(&name) { let j = p.rig.by[name.as_str()]; p.r[j] = axis(ax, -(a * s * f).to_radians()) }
            }
        }
        for j in 1..=3 {
            let name = format!("thumb_0{j}_{side}");
            let v = sub(p.rig.at(&format!("thumb_03_{side}")), p.rig.at(&format!("thumb_01_{side}")));
            let ax = unit(cross(v, [d * 0.4, 0.8, -0.4]));
            let q = p.rig.by[name.as_str()];
            p.r[q] = axis(ax, (26. * f).to_radians());
        }
    }
}

/// When its cannon fires; when its first rocket goes and how long after it each of the next, shares of the clip.
const CANNON: [f32; 2] = [0.445, 0.570];
const ROCKETS: (f32, f32) = (0.755, 0.011);

fn walker(p: &mut Pose, what: &str, u: f32, c: &Ctx) {
    let k = c.k;
    let mut b = Two { hips: [0., 0., -0.10 * k], lean: [0.; 3], feet: [([0.; 3], 0.); 2] };
    // How far each shank leans forward from how it stands.
    let mut shank = [0f32; 2];
    let mut toes = [0f32; 2];
    // How far its knees go out to the sides.
    let mut splay = 0.10f32;
    let mut hull;
    let mut arms = [[0f32; 3]; 2];
    let mut guns = [0f32; 2];
    match what {
        "idle" => {
            // As it looks round its weight goes over, one knee gives and then the other; what is on its shoulders comes after.
            let at = |u: f32| { let u = u.rem_euclid(1.); go(u, 0.08, 0.22) - 1.9 * go(u, 0.36, 0.56) + 0.9 * go(u, 0.74, 0.90) };
            let (look, late) = (at(u), at(u - 0.035));
            let s = 0.75 * at(u - 0.02) + 0.25 * wave(u, 1., 2., 0.);
            b.hips = add(b.hips, [0.115 * k * s, 0.03 * k * wave(u, 1., 3., 0.3), k * (-0.075 * s.abs() + 0.030 * wave(u, 2., 3., 0.1))]);
            b.lean = [0.7 * wave(u, 2., 3., 0.3), 2.4 * s, 3.5 * look];
            hull = [1.2 * wave(u, 2., 3., 0.4), -1.2 * s, 13. * look * c.much];
            guns = [3.0 * wave(u, 1., 2., 0.7) - 2. - 4. * (look - late), 3.0 * wave(u, 1., 3., 0.2) - 2. + 4. * (look - late)];
            arms = [[1.2 * wave(u, 2., 3., 0.5) + 6. * (look - late), 0., 0.], [1.2 * wave(u, 2., 3., 0.1) - 6. * (look - late), 0., 0.]];
            for (n, d, o) in [("l", 1., 0.), ("r", -1., 0.015)] { let lag = at(u - o) - at(u - 0.045 - o); p.turn(&format!("pod_{n}"), [d * 13. * lag - 2.5 * go(u, 0.60, 0.64) * (1. - go(u, 0.70, 0.74)), 0., -9. * lag]) }
            p.turn("turret", [4. * wave(u, 1., 2., 0.1), 0., 22. * (go(u, 0.24, 0.30) - go(u, 0.60, 0.66))]);
        }
        "walk" => {
            let duty = 0.62;
            let half = c.speed * c.cycle * duty / 2.;
            for (i, off) in [0., 0.5].into_iter().enumerate() {
                let d = if i == 0 { 1. } else { -1. };
                let s = step(u + off, duty);
                let reach = (half / (1.7 * k)).min(1.6);
                b.feet[i] = ([k * d * (0.13 * c.much * s.high - 0.02), -half * s.along, 0.], 0.);
                // In the swing it folds up behind; standing it leans over its foot as the hull goes by.
                shank[i] = if s.stands { -9. * s.along * reach } else { let e = (PI * s.t).sin(); -9. * s.along * reach + 21. * e * c.much.min(1.3) };
                b.feet[i].1 = if s.stands { 0. } else { 24. * (PI * (s.t * 1.25).min(1.)).sin() - 9. * hold(s.t, 0.80, 0.88, 0.08) };
                toes[i] = if s.stands { 0. } else { 20. * (PI * s.t).sin() };
                // As much higher as its toes, or its spur, hang under the ankle.
                let hang = b.feet[i].1 + toes[i];
                b.feet[i].0[2] = 0.33 * k * c.much * s.high + (1.18 * k * hang.max(0.).to_radians().sin()).max(0.86 * k * (-b.feet[i].1).max(-hang).max(0.).to_radians().sin());
            }
            let (w, w2) = (u * TAU, u * 2. * TAU);
            // Down as each foot takes the weight, up over it.
            let drop = kick((u * 2.).fract() / 2., 0.0, 0.22);
            let shock = drop * (u * c.cycle * 9. * TAU).sin();
            b.hips = [0.27 * k * (w - 0.55).sin(), 0.07 * k * (w2 + 0.6).sin(), k * (-0.31 - 0.095 * (w2 - 0.9).cos() - 0.12 * drop)];
            b.lean = [1.8 * (w2 + 0.2).sin(), 5.4 * (w - 0.40).sin(), -6.5 * w.cos()];
            // It goes over the leg that stands, and shudders as the foot comes down.
            hull = [2.5 + 2.2 * (w2 - 0.7).sin() + 3.4 * drop + 0.7 * shock, 1.8 * (w - 0.95).sin() + 0.4 * shock, 8.0 * (w - 0.35).cos()];
            for (n, o) in [("l", 0.), ("r", 0.03)] { p.turn(&format!("pod_{n}"), [3.0 * (w2 - 1.3 - o * 20.).sin() + 3.5 * kick((u * 2. - 0.04 - o).rem_euclid(1.) / 2., 0., 0.16), 0., 0.]) }
            for i in 0..2 {
                let o = if i == 0 { 0. } else { PI };
                arms[i] = [6.5 * (w + o - 0.5).cos() * c.much + 2.0 * shock, 0., 0.];
                guns[i] = -2. - 3.2 * (w2 - 1.6).sin() - 5.0 * drop;
            }
        }
        "attack" => {
            let m = c.much;
            // It sets a foot out and sinks into its knees; a long burst; two shots that throw it back; then it leans back,
            // the lids go up, and all twelve go, one after another.
            let on = go(u, 0.02, 0.10) * (1. - go(u, 0.93, 1.));
            let burst = hold(u, 0.205, 0.385, 0.015);
            let salvo = go(u, 0.665, 0.745) * (1. - go(u, 0.905, 0.985));
            b.feet[0] = ([0.16 * k * on, -0.46 * k * on, 0.22 * k * ((PI * go(u, 0.02, 0.10)).sin() + (PI * go(u, 0.93, 1.)).sin())], 0.);
            b.hips = [0.05 * k * on, k * (-0.16 * on + 0.10 * burst + 0.26 * salvo), k * (-0.10 - 0.52 * on - 0.06 * burst - 0.10 * salvo)];
            b.lean = [2.5 * on - 3. * salvo, 0., 0.];
            hull = [5.0 * on + 5.0 * burst - 16. * salvo * m, 0., -9. * hold(u, 0.17, 0.375, 0.05) + 9. * hold(u, 0.430, 0.600, 0.04)];
            // The barrels turn up to speed, fire, and run out.
            let turns = if u < 0.09 { 0. } else { let a = ((u - 0.09) / 0.11).min(1.); let e = ((u - 0.41) / 0.22).clamp(0., 1.); 0.11 * a * a / 2. + (u.clamp(0.20, 0.41) - 0.20) + 0.22 * (e - e * e + e * e * e / 3.) };
            p.turn("barrel_r", [0., (turns * c.cycle * 5. * 360.).rem_euclid(360.), 0.]);
            let buzz = (u * c.cycle * 13. * TAU).sin();
            p.shift("gun_r", [0., k * (0.10 * burst + 0.022 * buzz * burst), 0.]);
            hull = add(hull, [0.5 * buzz * burst, 0., -1.6 * burst]);
            guns = [-3. * on + 7. * salvo, -3. * on + 0.8 * buzz * burst + 7. * salvo];
            arms[1] = [-4.0 * burst, 0., 0.];
            for s in CANNON {
                // The barrel is back at once and runs out slowly; the gun, the hull and then the knees take what is left.
                let slide = go(u, s, s + 0.006) * (1. - go(u, s + 0.030, s + 0.100));
                p.shift("barrel_l", [0., 0.70 * k * slide * m.min(1.1), 0.]);
                let (a, h, l) = (kick(u, s, 0.070), kick(u, s + 0.004, 0.095), kick(u, s + 0.010, 0.120));
                p.shift("gun_l", [0., 0.16 * k * a, 0.]);
                arms[0] = add(arms[0], [-12. * a * m, 0., 0.]);
                hull = add(hull, [-9.0 * h * m, 3.0 * h * m, 11.0 * h * m]);
                b.lean = add(b.lean, [-3.0 * h * m, 0., 0.]);
                b.hips = add(b.hips, [-0.06 * k * l, 0.30 * k * l * m, -0.20 * k * l * m]);
                for n in ["l", "r"] { p.turn(&format!("pod_{n}"), [5. * kick(u, s + 0.012, 0.09), 0., 0.]) }
            }
            // Lids up, the salvo, lids down; what has gone comes back behind them.
            let lid = snap(u, 0.675, 0.735) * (1. - go(u, 0.915, 0.950));
            for n in ["l", "r"] { p.turn(&format!("hatch_{n}"), [-112. * lid, 0., 0.]); p.turn(&format!("pod_{n}"), [-6. * salvo, 0., 0.]) }
            for i in 0..12 {
                let at = ROCKETS.0 + ROCKETS.1 * i as f32;
                let n = format!("missile_{}_{}", i / 2 + 1, if i % 2 == 0 { "l" } else { "r" });
                let t = (u - at) * c.cycle / c.k.sqrt();
                if t > 0. && u < 0.955 { p.shift(&n, [0., -k * (4. * t + 34. * t * t), 0.]) }
                let j = kick(u, at, 0.045);
                hull = add(hull, [-1.3 * j * m, 0., if i % 2 == 0 { 0.9 } else { -0.9 } * j * m]);
                b.hips[1] += 0.03 * k * j;
                b.hips[2] -= 0.012 * k * j;
            }
        }
        _ => {
            // Guns sink, the hull nods, the knees go out and fold until it squats, and the canopy comes up.
            let sink = go(u, 0.20, 0.60);
            splay = 0.10 + 3.4 * sink;
            let j = kick(u, 0.625, 0.14);
            b.hips = [0., 0.14 * k * sink, k * (-0.10 - 0.92 * sink - 0.09 * j)];
            hull = [6. * snap(u, 0.52, 0.72) + 2.0 * j, 1.2 * go(u, 0.55, 0.70), 0.];
            for i in 0..2 { shank[i] = 20. * sink; guns[i] = 26. * snap(u, 0.10 + 0.05 * i as f32, 0.30 + 0.05 * i as f32) + 3. * j; arms[i] = [7. * go(u, 0.12, 0.40), 0., 0.] }
            for s in ["l", "r"] { p.turn(&format!("pod_{s}"), [8. * snap(u, 0.30, 0.46), 0., 0.]) }
            p.turn("turret", [20. * snap(u, 0.16, 0.30), 0., 0.]);
            p.turn("cockpit", [-72. * go(u, 0.72, 0.90), 0., 0.]);
            let off = go(u, 0.10, 0.12) * 0.4 + go(u, 0.15, 0.17) * 0.6;
            dark(p, off);
            // The screens go last, once the canopy is open.
            if let Some(i) = p.rig.bones.iter().position(|b| b.name == "light_torso") { p.t[i] = add(p.t[i], mul(p.rig.bones[i].sink, go(u, 0.945, 0.970) - off)) }
        }
    }
    p.shift("pelvis", b.hips);
    p.turn("pelvis", b.lean);
    p.turn("torso", hull);
    for (i, side) in ["l", "r"].into_iter().enumerate() {
        let d = if i == 0 { 1f32 } else { -1. };
        let n = |b: &str| format!("{b}_{side}");
        let (by, tip) = b.feet[i];
        let (rh, ra) = (p.rig.at(&n("shank")), p.rig.at(&n("foot")));
        let at = add(ra, by);
        let q = axis(X, shank[i].to_radians());
        let hock = add(at, turn(q, sub(rh, ra)));
        let hip = p.place(&n("thigh"));
        p.limb([&n("thigh"), &n("calf"), &n("shank")], hock, add(hip, [splay * k * d, -9. * k, -2. * k]), X);
        // The shank goes from where the hock came to, to the ankle.
        let h = p.place(&n("shank"));
        p.stand(&n("shank"), from_to(frame(sub(ra, rh), X), frame(sub(at, h), X)));
        p.stand(&n("foot"), axis(X, tip.to_radians()));
        p.turn(&n("toe_in"), [toes[i], 0., 0.]);
        p.turn(&n("toe_out"), [toes[i], 0., 0.]);
        p.turn(&n("toe_back"), [-toes[i] * 0.8, 0., 0.]);
        p.turn(&n("arm"), arms[i]);
        // The guns stay level whatever the hull does under them.
        let lean = slerp(STILL, inv(p.turned("torso")), 0.55);
        let j = p.rig.by[n("gun").as_str()];
        p.r[j] = norm(qmul(euler([f64::from(guns[i]), 0., 0.]), lean));
    }
}
