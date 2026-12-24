//! Walks that go another way than the body faces, and walks with a manner: what [`super::act::walk`]
//! asks for while it lays each frame. Strafes turn the hips part of the way and keep the chest ahead,
//! as people do; what goes back is a walk on its toes. A manner is numbers for the steps and a lean,
//! a droop, a limp laid over the body before its feet are put down, so they stay where they stand.

use super::math::{axis, inv, norm, qmul, Trs, Q, STILL};
use super::moved::plain;
use super::{globals, Clip, Figure};
use crate::recipe::Walk;
use relay_mesh::math::V3;
use std::f64::consts::{PI, TAU};

/// Which way a walk goes from where its chest faces, in degrees to its left, and how the body splits that.
#[derive(Debug, Clone, Copy, PartialEq, Default)]
pub struct Way {
    /// How far the ground's way is turned from straight ahead: past a quarter and a little it goes back instead.
    pub feet: f32,
    pub hips: f32,
    pub toes: f32,
    pub back: bool,
}

impl Way {
    pub fn new(way: f64) -> Way {
        let w = ((way + 540.).rem_euclid(360.) - 180.) as f32;
        let back = w.abs() > 100.;
        let feet = if back { w - 180. * w.signum() } else { w };
        Way { feet, hips: feet * 0.42, toes: feet * 0.52, back }
    }

    pub fn is_ahead(&self) -> bool { *self == Way::default() }

    /// A place on the ground told of a walk ahead, turned with the hips; how far the ground went by, and how far the foot rolled on it, each their own way.
    pub fn place(&self, home: V3, gone: f32, rolled: f32) -> [f32; 2] {
        let round = |v: [f32; 2], a: f32| { let (s, c) = a.to_radians().sin_cos(); [v[0] * c - v[1] * s, v[0] * s + v[1] * c] };
        let (h, g, r) = (round([home[0], home[1]], self.hips), round([0., gone], self.feet), round([0., rolled], self.toes));
        [h[0] + g[0] + r[0], h[1] + g[1] + r[1]]
    }

    /// When of a foot's own cycle ahead it is as it is `at` of one back: that is the same, run the other way.
    pub fn when(&self, at: f64, stand: f64) -> f64 { if self.back { (stand - at).rem_euclid(1.) } else { at } }

    pub fn toe_turn(&self) -> Q { axis([0., 0., 1.], self.toes.to_radians()) }
}

/// The numbers of a walk by its speed and manner, where the recipe gave none. `long`: how long its legs are; `heels`:
/// how high it stands in its shoes, 1 in heels of ten centimetres; `person`: on two legs.
pub fn suits(w: &Walk, long: f64, heels: f64, person: bool) -> Walk {
    if !person { return manner(w, long) }
    let mut o = w.clone();
    let p = super::stride::pace(w.speed, long);
    let run = w.stand.map_or(p * p > 0.5, |s| s < 0.5);
    let (n, m) = (super::stride::plain(p, run), super::manner::Manner::of(w.style.as_deref()));
    let side = (Way::new(w.way).feet as f64).to_radians().sin().abs();
    // On a small base the hips do what the ankles no longer can: they go over each foot, turn into the
    // step and drop, and one foot is put down before the other.
    o.stand = o.stand.or(Some(if run { n.stand } else { m.stand.map_or(n.stand, |s| s + (n.stand - 0.62) * 0.5) + 0.02 * heels }));
    o.lift = o.lift.or(Some(n.lift * m.lift * long));
    o.bob = o.bob.or(Some(n.bob * m.bob * long * (1. - 0.3 * heels).max(0.5)));
    o.sway = o.sway.or(Some(n.sway * m.sway * long * (1. + 0.35 * heels)));
    if w.narrow == 0.75 { o.narrow = if run { 0.42 * m.narrow.map_or(1., |x| x / 0.75) } else { m.narrow.unwrap_or(0.68) } * (1. - 0.35 * heels.clamp(0., 1.2)) + 0.4 * side }
    if w.crouch == 0. { o.crouch = m.crouch * long }
    o
}

fn manner(w: &Walk, long: f64) -> Walk {
    let mut o = w.clone();
    let way = Way::new(w.way);
    if !way.is_ahead() {
        // Sideways and back, steps are flatter and the arms swing less.
        let side = (way.feet as f64).to_radians().sin().abs();
        o.swing = o.swing.or(Some((if way.back { 14. } else { 20. }) * (1. - 0.6 * side)));
        o.lean = o.lean.or(Some(if way.back { 3. } else { 2. + 1.5 * side }));
        o.twist = o.twist.or(Some(4. * (1. - 0.6 * side)));
        if w.narrow == 0.75 { o.narrow = 0.75 + 0.3 * side }
    }
    let Some(style) = &w.style else { return o };
    let mut set = |stand: f64, lift: f64, bob: f64, sway: f64, twist: f64, swing: f64, lean: f64, narrow: f64, crouch: f64| {
        o.stand = o.stand.or(if stand > 0. { Some(stand) } else { None });
        o.lift = o.lift.or(Some(lift * long));
        o.bob = o.bob.or(Some(bob * long));
        o.sway = o.sway.or(Some(sway * long));
        (o.twist, o.swing, o.lean) = (o.twist.or(Some(twist)), o.swing.or(Some(swing)), o.lean.or(Some(lean)));
        if w.narrow == 0.75 { o.narrow = narrow }
        if w.crouch == 0. { o.crouch = crouch * long }
    };
    let run = w.speed * w.speed / (9.81 * long) > 0.5;
    let or = |walk: f64| if run { 0. } else { walk };
    match style.as_str() {
        "sneak" => set(or(0.66), 0.10, 0.008, 0.02, 4., 7., 11., 0.85, 0.13),
        "limp" => set(or(0.66), 0.035, 0.014, 0.03, 3., 12., 4., 0.95, 0.01),
        "tired" => set(or(0.68), 0.03, 0.026, 0.045, 4., 11., 6., 1., 0.02),
        "heavy" => set(or(0.67), 0.06, 0.038, 0.06, 8., 15., 1.5, 1.35, 0.02),
        "proud" => set(or(0.6), 0.055, 0.024, 0.028, 8., 27., -0.5, 0.6, 0.),
        "scared" => set(or(0.64), 0.05, 0.012, 0.015, 2., 4., 5., 0.65, 0.05),
        _ => {}
    }
    o
}

/// The bones a manner and a way are laid on.
pub struct Body {
    spine: Vec<usize>,
    neck: Vec<usize>,
    head: Option<usize>,
    arms: Vec<Arm>,
    /// How it holds itself over its legs: a pose, and where its bones are in it.
    stance: Option<(Vec<Trs>, Vec<Trs>)>,
}

/// An arm's clavicle, upper arm, forearm and hand, and its side.
type Arm = ([Option<usize>; 4], f64);

impl Body {
    pub fn of(f: &Figure, w: &Walk) -> Result<Body, String> {
        let find = |n: &str| f.joints.iter().position(|j| plain(&j.name) == n);
        let stance = w.stance.as_ref().map(|s| -> Result<_, String> {
            let mut c = Clip { fps: 30., frames: vec![f.rest()], ..Clip::default() };
            super::acting::play(f, &mut c, &[super::acting::Play { what: super::acting::What::Stance, kind: s.clone(), seconds: Some(0.1), ..Default::default() }], true, false, None)?;
            let p = c.frames.swap_remove(0);
            let g = globals(&f.joints, &p);
            Ok((p, g))
        }).transpose()?;
        Ok(Body {
            stance,
            spine: (1..=9).filter_map(|i| find(&format!("spine_{i:02}"))).collect(),
            neck: (1..=3).filter_map(|i| find(&format!("neck_{i:02}"))).collect(),
            head: find("head"),
            arms: ["l", "r"].iter().zip([1., -1.]).map(|(s, k)| (["clavicle", "upperarm", "lowerarm", "hand"].map(|b| find(&format!("{b}_{s}"))), k)).collect(),
        })
    }

    /// Lays both over a frame of a walk, before its feet: `at` of the way through its cycle, `through` the clip's cycles.
    pub fn lay(&self, f: &Figure, p: &mut [Trs], w: &Walk, at: f64, through: f64) {
        let deg = |a: f64, v: V3| axis(v, (a as f32).to_radians());
        // Pitch ahead, roll to its right side down, yaw to its left.
        let mut turn = |j: usize, a: [f64; 3]| give_world(f, p, j, qmul(deg(a[2], [0., 0., 1.]), qmul(deg(a[1], [0., 1., 0.]), deg(a[0], [1., 0., 0.]))));
        let way = Way::new(w.way);
        let mut bend = |chest: [f64; 3], head: [f64; 3]| {
            let n = self.spine.len().max(1) as f64;
            for j in &self.spine { turn(*j, chest.map(|x| x / n)) }
            let m = (self.neck.len() + usize::from(self.head.is_some())).max(1) as f64;
            for j in self.neck.iter().chain(&self.head) { turn(*j, head.map(|x| x / m)) }
        };
        if !way.is_ahead() {
            let h = way.hips as f64;
            // The chest nearly faces ahead, the head does; and all of it leans the way it goes.
            let tilt = 2.5 * (way.feet as f64).to_radians().sin() * if way.back { -1. } else { 1. };
            bend([0., -tilt, -h * 0.86], [0., tilt * 0.8, -h * 0.14]);
        }
        let beat = TAU * at;
        // Its left foot lands at 0, its right at a half.
        let right = |lag: f64| (beat - PI - lag).cos().max(0.);
        let both = |lag: f64| (2. * beat - lag).cos();
        // Of an arm: ahead, out, the forearm's fold, turned in, the shoulder up and ahead.
        let arms: [[f64; 6]; 2] = match w.style.as_deref() {
            Some("sneak") => {
                bend([25. + 1.5 * both(0.6), 0., 0.], [-29., 0., 5. * (TAU * through).sin()]);
                [[14., 10., 48., 20., 3., 6.]; 2]
            }
            Some("limp") => {
                // It falls onto its right leg and hurries off it, a hand to the thigh.
                let r = right(0.7);
                bend([6. + 6. * r, 9. * r - 2., -4. * r], [4. - 5. * r, -6. * r, 0.]);
                [[4., 16. + 8. * r, 22., 0., 0., 0.], [12. + 4. * r, -3., 34., 26., -3., 5.]]
            }
            Some("tired") => {
                bend([15. + 3. * both(1.1), 2.5 * beat.sin(), 0.], [12. + 4. * both(1.8), 3. * (beat - 0.7).sin(), 0.]);
                [[6., -2., -4., 6., -5., 9.]; 2]
            }
            Some("heavy") => {
                bend([-3. + 3.5 * both(1.0), -2.5 * (beat - 0.4).sin(), 0.], [4. + 3. * both(1.6), 0., 0.]);
                [[-2., 17., 16., 14., 0., 5.]; 2]
            }
            Some("proud") => {
                bend([-9., 0., 0.], [3., 0., 0.]);
                [[-3., 6., 0., 0., -1., -8.]; 2]
            }
            Some("scared") => {
                // Small, its hands before its chest, and it looks about.
                let look = (TAU * through).sin();
                bend([13. + 1.5 * both(0.8), 0., 0.], [-9., 0., 34. * look * look * look.signum()]);
                [[38., -4., 88., 26., 9., 9.]; 2]
            }
            _ => [[0.; 6]; 2],
        };
        if let Some((pose, at)) = &self.stance {
            // Its chest and arms as it stands on guard, whatever the legs do, with what is left of each step in them.
            if let Some(top) = self.spine.last() {
                let to = qmul(axis([0., 0., 1.], (1.5 * beat.cos() as f32).to_radians()), qmul(axis([1., 0., 0.], (1.2 * both(0.9) as f32).to_radians()), at[*top].r));
                let n = self.spine.len();
                for (k, j) in self.spine.iter().enumerate() {
                    // Shared out along the back, so that the last of it is just there.
                    let g = globals(&f.joints, p);
                    let left = norm(qmul(to, inv(g[*top].r)));
                    give_world(f, p, *j, super::math::slerp(STILL, left, 1. / (n - k) as f32));
                }
            }
            if let Some(h) = self.head {
                for j in self.neck.iter().chain([&h]) { p[*j].r = pose[*j].r }
                let g = globals(&f.joints, p);
                let left = norm(qmul(at[h].r, inv(g[h].r)));
                give_world(f, p, h, left);
            }
            for (k, (bones, _)) in self.arms.iter().enumerate() {
                for j in bones.iter().flatten() { p[*j].r = pose[*j].r }
                // What it carries is heavy: it comes down after each step.
                if let Some(j) = bones[1] { give_world(f, p, j, axis([1., 0., 0.], ((1.8 * both(1.3 + 0.3 * k as f64)) as f32).to_radians())) }
            }
            return;
        }
        if w.style.is_none() { return }
        for ((bones, side), a) in self.arms.iter().zip(arms) {
            if let Some(j) = bones[2] { turn(j, [-a[2], 0., 0.]) }
            if let Some(j) = bones[1] { turn(j, [-a[0], -a[1] * side, 0.]); turn(j, [0., 0., -a[3] * side]) }
            if let Some(j) = bones[0] { turn(j, [0., -a[4] * side, -a[5] * side]) }
        }
    }

    /// The pelvis turned with the way it goes, and dropped on a leg that hurts.
    pub fn hips(&self, w: &Walk, at: f64, long: f64) -> ([f64; 3], f64) {
        let way = Way::new(w.way);
        let mut a = [0., 0., way.hips as f64];
        let mut down = 0.;
        if w.style.as_deref() == Some("limp") {
            let r = (TAU * at - PI - 0.7).cos().max(0.);
            a[1] -= 5. * r;
            down = 0.035 * long * r;
        }
        (a, down)
    }
}

/// A bone turned about the world's axes as it now is, what hangs on it with it.
fn give_world(f: &Figure, p: &mut [Trs], j: usize, q: Q) {
    let g = globals(&f.joints, p);
    let above = f.joints[j].parent.map_or(STILL, |k| g[k].r);
    p[j].r = norm(qmul(inv(above), qmul(q, g[j].r)));
}

/// The feet of a limp: the hurt one lands early after the other and is soon off the ground again.
pub fn beats(w: &Walk, legs: &mut [(usize, f64)]) {
    if w.legs.is_empty() && w.style.as_deref() == Some("limp") && legs.len() == 2 { legs[1].1 = 0.44 }
}

/// How the ground goes by in a clip's own words: for the manifest.
pub fn told(c: &Clip) -> Option<serde_json::Value> { c.did.iter().find_map(|d| d.get("walk").cloned()) }
