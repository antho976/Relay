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
        ("drone", "idle") => 4., ("drone", "walk") => 2., ("drone", "attack") => 2.4, ("drone", _) => 3.6,
        ("spider", "idle") => 5., ("spider", "walk") => 0.9, ("spider", "attack") => 2.2, ("spider", _) => 3.,
        ("humanoid", "idle") => 5., ("humanoid", "walk") => 1.08, ("humanoid", "attack") => 1.8, ("humanoid", _) => 3.2,
        (_, "idle") => 6., (_, "walk") => 2.4, (_, "attack") => 5., _ => 5.,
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
        ("drone", "attack") => SHOTS.iter().map(|s| ("fire", c(*s), None, "barrel")).collect(),
        ("spider", "attack") => vec![("strike", c(0.40), Some(c(0.10)), "head")],
        ("humanoid", "attack") => vec![("strike", c(0.36), Some(c(0.10)), "hand_r")],
        ("mech", "attack") => vec![("spin_up", c(0.10), None, "barrel_r"), ("fire", c(0.24), Some(c(0.24)), "barrel_r"), ("cannon", c(0.40), None, "barrel_l"), ("cannon", c(0.56), None, "barrel_l"), ("rockets", c(0.70), Some(c(0.08)), "torso")],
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

/// Its lights drawn in behind what they shine through.
fn dark(p: &mut Pose, by: f32, how: &[(&str, V3)]) { for (n, d) in how { p.shift(n, mul(*d, by)) } }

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

/// When its gun fires, as shares of the clip.
const SHOTS: [f32; 5] = [0.36, 0.42, 0.48, 0.54, 0.60];

fn drone(p: &mut Pose, what: &str, u: f32, c: &Ctx) {
    let k = c.k;
    let sides = ["front_l", "front_r", "rear_l", "rear_r"];
    // How far up it is, how fast its fans go round (whole turns in a loop), how far its legs are folded.
    let up = 0.85 * k;
    let whole = |per: f32| (per * c.cycle).round();
    let (mut high, mut spun, mut fold) = (up, u * whole(7.), 1.);
    let mut lean;
    match what {
        "idle" => {
            lean = [1.6 * wave(u, 1., 2., 0.), 2.0 * wave(u, 1., 3., 0.4), 2.2 * wave(u, 1., 2., 0.7)];
            high += 0.022 * k * wave(u, 1., 2., 0.2);
            p.shift("hull", [0.014 * k * wave(u, 1., 2., 0.6), 0.012 * k * wave(u, 1., 3., 0.1), 0.]);
            // It looks: to one side, to the other, down and back.
            let look = snap(u, 0.12, 0.20) - snap(u, 0.38, 0.47) * 1.9 + snap(u, 0.68, 0.77) * 0.9;
            p.turn("gimbal", [0., 0., 34. * look * c.much]);
            p.turn("eye", [-14. * hold(u, 0.20, 0.36, 0.05) + 10. * hold(u, 0.50, 0.64, 0.05), 0., 0.]);
        }
        "walk" => {
            let w = (c.speed / (5. * k.sqrt())).clamp(0., 1.6) * c.much;
            lean = [13. * w + 1.0 * wave(u, 1., 2., 0.), 2.4 * wave(u, 1., 2., 0.3), 1.6 * wave(u, 1., 2., 0.6)];
            high += 0.020 * k * wave(u, 1., 2., 0.1);
            p.shift("hull", [0.020 * k * wave(u, 1., 2., 0.4), 0., 0.]);
            for s in sides { p.turn(&format!("duct_{s}"), [17. * w, 0., 0.]) }
            p.turn("eye", [-11. * w, 0., 0.]);
            p.turn("gimbal", [0., 0., 6. * wave(u, 1., 2., 0.5)]);
            for s in ["l", "r"] { p.turn(&format!("aerial_{s}"), [-14. * w - 5. * wave(u, 3., 4., 0.2), 0., 0.]) }
        }
        "attack" => {
            let on = hold(u, 0.20, 0.72, 0.12);
            lean = [9. * on * c.much, 1.2 * wave(u, 2., 3., 0.) * on, 0.];
            p.shift("hull", [0., 0.05 * k * on, 0.]);
            p.turn("gimbal", [0., 0., -26. * (go(u, 0.02, 0.12) - go(u, 0.16, 0.28))]);
            p.turn("eye", [-8. * on, 0., 0.]);
            for s in SHOTS {
                let j = kick(u, s, 0.05);
                p.shift("barrel", [0., 0.030 * k * j, 0.]);
                lean[0] -= 3.4 * j * c.much;
                p.shift("hull", [0., 0.020 * k * kick(u, s, 0.09), 0.006 * k * j]);
            }
            p.turn("gun", [-3. * on, 0., 0.]);
        }
        _ => {
            // Down, legs out, a bounce on them, the fans run out, the eye sinks.
            fold = 1. - go(u, 0.06, 0.30);
            let down = go(u, 0.10, 0.52);
            high = up * (1. - down) - 0.018 * k * kick(u, 0.51, 0.16) + 0.006 * k * kick(u, 0.60, 0.12);
            lean = [2.5 * hold(u, 0.12, 0.44, 0.08), 1.5 * wave(u, 2., 3., 0.) * (1. - down), 0.];
            // They go round fully to 0.52 and are still at 0.92: the turns add up as the speed falls away.
            let full = 7. * c.cycle;
            let e = ((u - 0.52) / 0.40).clamp(0., 1.);
            spun = full * (u.min(0.52) + 0.40 * (e - e * e + e * e * e / 3.));
            let off = go(u, 0.66, 0.80);
            for s in sides { p.turn(&format!("duct_{s}"), [0., if s.ends_with('l') { 11. } else { -11. } * snap(u, 0.70, 0.86), 0.]) }
            p.turn("eye", [58. * snap(u, 0.66, 0.82), 0., 0.]);
            for s in ["l", "r"] { p.turn(&format!("aerial_{s}"), [-34. * snap(u, 0.72, 0.88), 0., 0.]) }
            dark(p, off * k, &[("light_hull", [0., 0.02, -0.012]), ("light_eye", [0., 0.012, 0.004])]);
            for s in sides { dark(p, off * k, &[(&format!("light_duct_{s}"), [if s.ends_with('l') { -0.006 } else { 0.006 }, if s.starts_with("front") { 0.005 } else { -0.005 }, 0.])]) }
        }
    }
    // The light over an eye sits in its barrel, which looks along -Y.
    p.shift("hull", [0., 0., high]);
    p.turn("hull", lean);
    for (i, s) in sides.iter().enumerate() {
        let way = if i % 3 == 0 { 1. } else { -1. };
        p.turn(&format!("rotor_{s}"), [0., 0., way * (spun.rem_euclid(1.)) * 360.]);
        let (side, end) = (if s.ends_with('l') { 1. } else { -1. }, if s.starts_with("front") { -1. } else { 1. });
        p.turn(&format!("gear_{s}"), [-end * 12. * fold, -side * 74. * fold, 0.]);
    }
}

// ------------------------------------------------------------------ the spider

fn spider(p: &mut Pose, what: &str, u: f32, c: &Ctx) {
    let k = c.k;
    let legs = ways(c.legs).len();
    let (body, lean);
    let mut feet: Vec<(String, V3, f32)> = Vec::new();
    let each = |f: &mut dyn FnMut(usize, &str, f32)| for i in 1..=legs { f(i, "l", 1.); f(i, "r", -1.) };
    match what {
        "idle" => {
            body = [0.010 * k * wave(u, 1., 2., 0.3), 0.008 * k * wave(u, 1., 3., 0.), 0.012 * k * wave(u, 2., 3., 0.)];
            lean = [1.2 * wave(u, 1., 2., 0.1), 1.0 * wave(u, 1., 2., 0.5), 1.8 * wave(u, 1., 2., 0.8)];
            let look = snap(u, 0.10, 0.16) - 1.8 * snap(u, 0.34, 0.42) + 0.8 * snap(u, 0.62, 0.70);
            p.turn("head", [5. * wave(u, 1., 2., 0.2), 0., 17. * look * c.much]);
            for s in ["l", "r"] { let d = if s == "l" { 1. } else { -1. }; let m = hold(u, 0.18, 0.20, 0.02) + hold(u, 0.24, 0.26, 0.02) + 0.7 * hold(u, 0.72, 0.74, 0.03); p.turn(&format!("jaw_{s}"), [0., 0., d * 16. * m]) }
            p.turn("abdomen", [2.0 * wave(u, 2., 3., 0.25), 0., 2.5 * wave(u, 1., 2., 0.6)]);
            // One foot after another is lifted and set down again where it was.
            each(&mut |i, s, d| {
                let when = [0.46, 0.80, 0.55, 0.88][(i * 2 + usize::from(d < 0.)) % 4];
                let taps = (i == 1 || i == 3) && (i == 1) == (d > 0.);
                let h = if taps { hold(u, when, when + 0.015, 0.03) } else { 0. };
                feet.push((format!("{i}_{s}"), [0., -0.03 * k * h, 0.085 * k * h], 0.));
            });
        }
        "walk" => {
            let duty = 0.60;
            let half = c.speed * c.cycle * duty / 2.;
            let lift = 0.10 * k * c.much;
            each(&mut |i, s, d| {
                // Half of them bear at any time, each between two of the others.
                let off = if (i + usize::from(d < 0.)).is_multiple_of(2) { 0. } else { 0.5 } + 0.045 * i as f32;
                let st = step(u + off, duty);
                feet.push((format!("{i}_{s}"), [0., -half * st.along, lift * st.high], if st.stands { 0. } else { 14. * (PI * st.t).sin() }));
            });
            body = [0.007 * k * (u * TAU).sin(), 0., 0.008 * k * (u * 2. * TAU).cos()];
            lean = [1.0 * (u * 2. * TAU + 0.6).sin(), 1.6 * (u * TAU + 0.4).sin(), 1.8 * (u * TAU).cos()];
            p.turn("abdomen", [2.4 * (u * 2. * TAU - 0.8).sin(), 0., -4.0 * (u * TAU - 0.7).cos()]);
            p.turn("head", [-(u * 2. * TAU + 0.2).sin(), 0., -2.4 * (u * TAU).cos()]);
        }
        "attack" => {
            // It rears on its hind legs, forelegs up and jaws wide, holds, and is on its prey at once.
            let rear = go(u, 0.06, 0.24) * (1. - go(u, 0.34, 0.42));
            let hit = go(u, 0.345, 0.415) * (1. - go(u, 0.60, 0.86));
            let jolt = kick(u, 0.415, 0.16);
            let m = c.much;
            body = [0.012 * k * wave(u, 5., 7., 0.) * rear, k * (0.10 * rear - 0.24 * hit * m), k * (0.10 * rear - 0.13 * hit * m + 0.02 * jolt)];
            lean = [-19. * rear * m + 9. * hit * m, 0., 0.];
            p.turn("head", [6. * rear - 10. * hit, 0., 2.5 * wave(u, 6., 9., 0.3) * rear]);
            let open = go(u, 0.10, 0.22) * (1. - go(u, 0.385, 0.445)) + 0.7 * hold(u, 0.50, 0.52, 0.03);
            for (s, d) in [("l", 1.), ("r", -1.)] { p.turn(&format!("jaw_{s}"), [0., 0., d * (40. * open - 14. * hit)]) }
            p.turn("abdomen", [15. * rear * m + 13. * hit * m - 6. * jolt, 0., 0.]);
            each(&mut |i, s, d| {
                let f = |x: V3| [x[0] * d * k, x[1] * k, x[2] * k];
                let by = if i == 1 {
                    let up = f([0.06, -0.10, 0.66 + 0.030 * wave(u, 4., 6., 0.25 * d)]);
                    let stab = f([-0.20, -0.30, 0.]);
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
            p.turn("abdomen", [-3.5 * snap(u, 0.52, 0.66), 0., 0.]);
            p.turn("head", [-3. * snap(u, 0.48, 0.64), 0., 0.]);
            for (s, d) in [("l", 1.), ("r", -1.)] { p.turn(&format!("jaw_{s}"), [-34. * go(u, 0.24, 0.46), 0., d * 24. * snap(u, 0.56, 0.72)]) }
            let off = go(u, 0.10, 0.16) * 0.55 + go(u, 0.20, 0.24) * 0.45;
            dark(p, off * k, &[("light_abdomen", [0., 0.03, -0.022]), ("light_head", [0., 0.022, 0.])]);
            each(&mut |i, s, d| {
                feet.push((format!("{i}_{s}"), [0.; 3], 0.));
                let w = ways(c.legs)[i - 1].to_radians();
                dark(p, off * k, &[(&format!("light_tibia_{i}_{s}"), [-0.022 * w.sin() * d, 0.022 * w.cos(), 0.])]);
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
    let (back, head): (V3, V3);
    match what {
        "idle" => {
            let s = wave(u, 1., 2., 0.);
            b.hips = add(b.hips, [0.012 * k * s, 0.004 * k * wave(u, 1., 3., 0.4), 0.004 * k * wave(u, 2., 4., 0.1)]);
            b.lean = [0., 0.8 * s, 1.2 * wave(u, 1., 2., 0.3)];
            back = [1.0 * wave(u, 2., 4., 0.15), -0.9 * s, -wave(u, 1., 2., 0.3)];
            let look = snap(u, 0.10, 0.15) - 1.9 * snap(u, 0.36, 0.43) + 0.9 * snap(u, 0.66, 0.73);
            head = [3. * hold(u, 0.46, 0.58, 0.04) - 2. * hold(u, 0.16, 0.30, 0.04), 0., 26. * look * c.much];
            // It tries a hand: open, shut, and round.
            let t = hold(u, 0.50, 0.66, 0.06);
            hands[1] = add(hands[1], mul([0.02, -0.26, 0.24], t));
            fists[1] = 0.25 + t * (0.75 * go(u, 0.52, 0.55) - go(u, 0.575, 0.60) + go(u, 0.62, 0.65));
            hands[0] = add(hands[0], [0., 0.006 * s, 0.004 * wave(u, 2., 4., 0.15)]);
        }
        "walk" => {
            let duty = 0.61;
            let half = c.speed * c.cycle * duty / 2.;
            let quick = (c.speed / (1.35 * c.k.sqrt())).clamp(0.3, 2.);
            for (i, off) in [0., 0.5].into_iter().enumerate() {
                let s = step(u + off, duty);
                let d = if i == 0 { 1. } else { -1. };
                let tip = if s.stands { -17. * quick.min(1.3) * (1. - go(s.t, 0., 0.16)) + 30. * go(s.t, 0.66, 1.) } else { 30. * (1. - go(s.t, 0., 0.42)) - 17. * quick.min(1.3) * go(s.t, 0.5, 1.) };
                b.feet[i] = ([-0.030 * k * d, -half * s.along, 0.062 * k * c.much * s.high], tip);
            }
            let (w, w2) = (u * TAU, u * 2. * TAU);
            b.hips = [0.021 * k * (w - 0.35).sin(), -0.012 * k, k * (-0.034 - 0.013 * (w2 - 0.45).cos())];
            b.lean = [1.5, 1.7 * (w - 0.2).sin(), -5.0 * w.cos()];
            back = [2.2 + 0.9 * (w2 + 0.4).sin(), -1.6 * (w - 0.2).sin(), 10. * w.cos()];
            head = [-2.0 - 0.8 * (w2 + 0.4).sin(), 0., -4.6 * w.cos()];
            for (i, d) in [1f32, -1.].into_iter().enumerate() {
                // Against the leg of its own side.
                let a = -(w + if i == 0 { 0. } else { PI }).cos() * quick.min(1.4) * c.much;
                hands[i] = [d * 0.135, -0.055 - 0.165 * a, -0.485 + 0.050 * a.max(0.) + 0.015 * a.abs()];
                fists[i] = 0.35;
            }
        }
        "attack" => {
            let m = c.much;
            // Guard, wound up on its right side, a straight right with the hips behind it, and back.
            let guard = go(u, 0.03, 0.17) * (1. - go(u, 0.72, 0.94));
            let wind = go(u, 0.16, 0.28) * (1. - go(u, 0.30, 0.375));
            let hit = go(u, 0.30, 0.375) * (1. - go(u, 0.47, 0.60));
            let jolt = kick(u, 0.375, 0.10);
            let stepped = go(u, 0.06, 0.18) * (1. - go(u, 0.76, 0.92));
            let up = hold(u, 0.10, 0.14, 0.04) + hold(u, 0.82, 0.86, 0.05);
            b.feet[0] = ([0.02 * k * stepped, -0.24 * k * stepped, 0.05 * k * up], 0.);
            b.feet[1] = ([0., 0.05 * k * stepped, 0.], 24. * hit * m.min(1.2));
            b.hips = [0.015 * k * wind - 0.010 * k * hit, k * (-0.075 * stepped + 0.040 * wind - 0.075 * hit), k * (-0.055 * stepped - 0.02 * wind)];
            b.lean = [3. * guard + 3. * hit, 0., -14. * wind * m + 26. * hit * m - 6. * guard];
            back = [4. * guard + 7. * hit * m, 0., -26. * wind * m + 30. * hit * m - 3. * jolt];
            head = [-4. * guard - 5. * hit, 0., -(back[2] + b.lean[2]) * 0.9];
            let mix = |a: V3, b: V3, t: f32| add(a, mul(sub(b, a), t));
            hands[0] = mix(rest(1.), [0.045, -0.250, -0.045], guard);
            hands[1] = mix(rest(-1.), [-0.040, -0.225, -0.060], guard);
            hands[1] = mix(hands[1], [-0.100, -0.045, -0.150], wind * m.min(1.2));
            hands[1] = mix(hands[1], [0.120, -0.560, 0.010], hit);
            hands[1] = add(hands[1], [0., 0.030 * jolt, 0.004 * jolt]);
            hands[0] = mix(hands[0], [0.060, -0.140, -0.120], hit);
            fists = [0.25 + 0.75 * guard; 2];
            elbows = [[0.5, 0.35, -0.9], [-0.7, 0.45, -0.75]];
        }
        _ => {
            // It is let go from the top down: the head, the back, the arms, then the knees give and lock again.
            let off = go(u, 0.08, 0.12) * 0.5 + go(u, 0.16, 0.19) * 0.5;
            let bow = snap(u, 0.20, 0.44);
            let give = go(u, 0.34, 0.58);
            let j = kick(u, 0.585, 0.14);
            b.hips = [0., 0.030 * k * bow, k * (-0.012 - 0.115 * give - 0.014 * j)];
            b.lean = [7. * bow, 0., 0.];
            back = [30. * bow + 3. * j, 2.5 * bow, 0.];
            head = [30. * snap(u, 0.14, 0.32), 0., 9. * snap(u, 0.18, 0.36)];
            for (i, d) in [1f32, -1.].into_iter().enumerate() {
                let s = (u * 5.2 * TAU / 1.6 + i as f32).sin() * (1. - go(u, 0.40, 0.95)) * go(u, 0.24, 0.40);
                hands[i] = add(rest(d), add(mul([0.02 * d, -0.080, 0.012], bow), [0., 0.035 * s, 0.]));
                fists[i] = 0.25 + 0.22 * bow;
            }
            dark(p, off * k, &[("light_head", [0., 0.018, 0.]), ("light_spine_05", [0., 0.016, 0.])]);
            // Out of the forearm's plate, into the arm.
            for (s, d) in [("l", 1.), ("r", -1.)] { dark(p, off * k, &[(&format!("light_lowerarm_{s}"), [-0.009 * d, 0., -0.009])]) }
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
        let (heel, toe) = ([a[0], 0.096 * k, 0.], [ball[0], ball[1], 0.]);
        let at = add(tipped(a, heel, toe, tip), by);
        let hip = p.place(&n("thigh"));
        p.limb([&n("thigh"), &n("calf"), &n("foot")], at, add(hip, [0.10 * k * d, -4. * k, -0.4 * k]), X);
        p.stand(&n("foot"), axis(X, tip.to_radians()));
        // Its toes stay on the floor as the heel comes up.
        if tip > 0. && by[2] < 1e-4 { p.stand(&n("ball"), STILL) } else if tip > 0. { p.turn(&n("ball"), [-tip * 0.5, 0., 0.]) }
        // ---- the arm
        let q = p.turned("spine_05");
        let o = p.place(&n("upperarm"));
        let to = add(o, turn(q, mul(hands[i], k)));
        let pole = add(o, turn(q, mul(elbows[i], 3. * k)));
        let (ru, rh) = (p.rig.at(&n("upperarm")), p.rig.at(&n("hand")));
        // At rest the arm is all but straight: its hinge is across it and its front.
        let hinge = unit(cross(sub(rh, ru), [0., -1., 0.]));
        p.limb([&n("upperarm"), &n("lowerarm"), &n("hand")], to, pole, hinge);
        // A machine's hand is as its forearm is; its fingers close about their knuckles.
        let f = fists[i];
        for (g, s) in [("index", 0.9), ("middle", 1.), ("ring", 1.05), ("pinky", 1.1)] {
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

fn walker(p: &mut Pose, what: &str, u: f32, c: &Ctx) {
    let k = c.k;
    let mut b = Two { hips: [0., 0., -0.10 * k], lean: [0.; 3], feet: [([0.; 3], 0.); 2] };
    // How far each shank leans forward from how it stands.
    let mut shank = [0f32; 2];
    let mut toes = [0f32; 2];
    let mut hull;
    let mut arms = [[0f32; 3]; 2];
    let mut guns = [0f32; 2];
    match what {
        "idle" => {
            let s = wave(u, 1., 2., 0.);
            b.hips = add(b.hips, [0.045 * k * s, 0.02 * k * wave(u, 1., 3., 0.3), 0.030 * k * wave(u, 2., 3., 0.1)]);
            b.lean = [0.5 * wave(u, 2., 3., 0.3), 0.7 * s, 0.];
            let look = go(u, 0.08, 0.22) - 1.9 * go(u, 0.36, 0.56) + 0.9 * go(u, 0.74, 0.90);
            hull = [0.8 * wave(u, 2., 3., 0.4), -0.5 * s, 14. * look * c.much];
            guns = [3.0 * wave(u, 1., 2., 0.7) - 2., 3.0 * wave(u, 1., 3., 0.2) - 2.];
            arms = [[1.2 * wave(u, 2., 3., 0.5), 0., 0.], [1.2 * wave(u, 2., 3., 0.1), 0., 0.]];
            p.turn("turret", [4. * wave(u, 1., 2., 0.1), 0., 22. * (go(u, 0.24, 0.30) - go(u, 0.60, 0.66))]);
        }
        "walk" => {
            let duty = 0.62;
            let half = c.speed * c.cycle * duty / 2.;
            for (i, off) in [0., 0.5].into_iter().enumerate() {
                let d = if i == 0 { 1. } else { -1. };
                let s = step(u + off, duty);
                let reach = (half / (1.7 * k)).min(1.6);
                b.feet[i] = ([-0.16 * k * d, -half * s.along, 0.62 * k * c.much * s.high], 0.);
                // In the swing it folds up behind; standing it leans over its foot as the hull goes by.
                shank[i] = if s.stands { -9. * s.along * reach } else { let e = (PI * s.t).sin(); -9. * s.along * reach + 34. * e * c.much.min(1.3) };
                b.feet[i].1 = if s.stands { 0. } else { 24. * (PI * (s.t * 1.25).min(1.)).sin() - 9. * hold(s.t, 0.80, 0.88, 0.08) };
                toes[i] = if s.stands { 0. } else { 20. * (PI * s.t).sin() };
                // As much higher as its toes, or its spur, hang under the ankle.
                let hang = b.feet[i].1 + toes[i];
                b.feet[i].0[2] = 0.46 * k * c.much * s.high + if hang > 0. { 1.18 * k * hang.to_radians().sin() } else { 0.82 * k * (-hang).to_radians().sin() };
            }
            let (w, w2) = (u * TAU, u * 2. * TAU);
            // Down as each foot takes the weight, up over it.
            let drop = kick((u * 2.).fract() / 2., 0.0, 0.22);
            b.hips = [0.17 * k * (w - 0.55).sin(), 0.05 * k * (w2 + 0.6).sin(), k * (-0.30 - 0.075 * (w2 - 0.9).cos() - 0.07 * drop)];
            b.lean = [1.2 * (w2 + 0.2).sin(), 2.4 * (w - 0.35).sin(), -5.5 * w.cos()];
            hull = [2.0 + 1.5 * (w2 - 0.7).sin() + 1.8 * drop, -3.4 * (w - 0.75).sin(), 7.0 * (w - 0.35).cos()];
            for i in 0..2 {
                let o = if i == 0 { 0. } else { PI };
                arms[i] = [4.5 * (w + o - 0.5).cos() * c.much, 0., 0.];
                guns[i] = -2. - 2.6 * (w2 - 1.6).sin() - 3.0 * drop;
            }
        }
        "attack" => {
            let m = c.much;
            let on = go(u, 0.03, 0.12) * (1. - go(u, 0.86, 0.98));
            let burst = hold(u, 0.24, 0.48, 0.02);
            b.feet[0] = ([0.10 * k * on, -0.30 * k * on, 0.16 * k * (PI * go(u, 0.03, 0.12)).sin() + 0.16 * k * (PI * go(u, 0.86, 0.98)).sin()], 0.);
            b.hips = [0., -0.06 * k * on, k * (-0.10 - 0.30 * on)];
            b.lean = [1.5 * on, 0., 0.];
            hull = [3.0 * on, 0., -5. * hold(u, 0.20, 0.46, 0.06) + 5. * hold(u, 0.52, 0.62, 0.05)];
            // The barrels turn up to speed, fire, and run out.
            let turns = if u < 0.10 { 0. } else { let a = ((u - 0.10) / 0.12).min(1.); let e = ((u - 0.52) / 0.24).clamp(0., 1.); 0.12 * a * a / 2. + (u.clamp(0.22, 0.52) - 0.22) + 0.24 * (e - e * e + e * e * e / 3.) };
            p.turn("barrel_r", [0., (turns * c.cycle * 5. * 360.).rem_euclid(360.), 0.]);
            let buzz = (u * c.cycle * 13. * TAU).sin();
            p.shift("gun_r", [0., k * (0.05 * burst + 0.012 * buzz * burst), 0.]);
            guns = [-3. * on, -3. * on + 0.5 * buzz * burst];
            arms[1] = [-1.5 * burst, 0., 0.];
            for s in [0.40, 0.56] {
                let j = kick(u, s, 0.09);
                p.shift("barrel_l", [0., 0.46 * k * j * m.min(1.2), 0.]);
                arms[0] = add(arms[0], [-7. * kick(u, s, 0.12) * m, 0., 0.]);
                hull = add(hull, [-3.6 * kick(u, s, 0.14) * m, 0., 4.0 * kick(u, s, 0.14) * m]);
                b.hips[1] += 0.10 * k * kick(u, s, 0.15);
            }
            // Lids up, a salvo that rocks it back, lids down.
            let lid = snap(u, 0.60, 0.67) * (1. - go(u, 0.84, 0.90));
            for s in ["l", "r"] { p.turn(&format!("hatch_{s}"), [-104. * lid, 0., 0.]); p.turn(&format!("pod_{s}"), [-9. * hold(u, 0.64, 0.82, 0.05), 0., 0.]) }
            for i in 0..4 { let j = kick(u, 0.70 + 0.022 * i as f32, 0.07); hull[0] -= 1.5 * j * m; b.hips[1] += 0.03 * k * j }
        }
        _ => {
            // Guns sink, the hull nods, the legs fold until it squats, and the canopy comes up.
            let sink = go(u, 0.20, 0.62);
            let j = kick(u, 0.625, 0.14);
            b.hips = [0., 0.16 * k * sink, k * (-0.10 - 1.12 * sink - 0.07 * j)];
            hull = [9. * snap(u, 0.52, 0.72) + 1.5 * j, 1.2 * go(u, 0.55, 0.70), 0.];
            for i in 0..2 { shank[i] = 20. * sink; guns[i] = 26. * snap(u, 0.10 + 0.05 * i as f32, 0.30 + 0.05 * i as f32) + 3. * j; arms[i] = [7. * go(u, 0.12, 0.40), 0., 0.] }
            for s in ["l", "r"] { p.turn(&format!("pod_{s}"), [8. * snap(u, 0.30, 0.46), 0., 0.]) }
            p.turn("turret", [20. * snap(u, 0.16, 0.30), 0., 0.]);
            p.turn("cockpit", [-38. * go(u, 0.76, 0.94), 0., 0.]);
            let off = go(u, 0.10, 0.12) * 0.4 + go(u, 0.15, 0.17) * 0.6;
            dark(p, off * k, &[("light_torso", [0., 0.07, 0.])]);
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
        p.limb([&n("thigh"), &n("calf"), &n("shank")], hock, add(hip, [0.10 * k * d, -9. * k, -2. * k]), X);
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
