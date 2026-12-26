//! What a gun does: the parts that move, as clips. Times in seconds; turns in degrees about the bench's axes (the barrel,
//! across, up); places in millimetres from rest.

use super::gun::Gun;
use super::gun_bench::{Bench, Q};
use crate::recipe::{Act, ClipRecipe, Ease, KeyAt, NoSpan, Span};

pub const CLIPS: &[&str] = &["fire", "reload", "inspect"];

struct Reel<'a> { acts: Vec<(Act, NoSpan)>, long: f64, bench: &'a Bench }

const S: Ease = Ease::Smooth;
const HOLD: Ease = Ease::Stop;

impl Reel<'_> {
    fn put(&mut self, joint: &str, keys: Vec<KeyAt>) {
        // Another kind may have no such part.
        if !self.bench.joints.iter().any(|j| j.name == joint) { return }
        self.long = keys.iter().fold(self.long, |m, k| m.max(k.t));
        self.acts.push((Act::Key { bone: joint.into(), keys, add: false }, NoSpan::default()));
    }

    /// Turned: (when, about the barrel, across it, up).
    fn turn(&mut self, joint: &str, keys: &[(f64, Q)], ease: Ease) {
        self.put(joint, keys.iter().map(|(t, [x, y, z])| KeyAt { t: *t, rot: Some([*y, -*x, *z]), at: None, ease }).collect());
    }

    /// Moved: (when, ahead, left, up).
    fn go(&mut self, joint: &str, keys: &[(f64, Q)], ease: Ease) {
        self.put(joint, keys.iter().map(|(t, [x, y, z])| KeyAt { t: *t, rot: None, at: Some([y * 0.001, -x * 0.001, z * 0.001]), ease }).collect());
    }

    fn pull(&mut self, t: f64, by: f64, back: f64) { self.turn("trigger", &[(0., [0.; 3]), (t, [0., by, 0.]), (back - 0.08, [0., by, 0.]), (back, [0.; 3])], HOLD) }

    /// A pump drawn back and pushed home from `at` on, the bolt with it; the case that was fired thrown out to the right and
    /// the next one taken in. Every place on a frame, so that the one is gone before the other is there.
    fn rack(&mut self, at: f64, fired: bool) {
        let from = (at * 60.).round() as i32;
        let f = |n: i32| (from + n) as f64 / 60.;
        let far = -super::gun_pump::STROKE;
        let way = [(0., [0.; 3]), (f(0), [0.; 3]), (f(8), [far, 0., 0.]), (f(12), [far, 0., 0.]), (f(22), [0.; 3]), (f(32), [0.; 3])];
        self.go("pump", &way, HOLD);
        self.go("bolt", &way.map(|(t, [x, y, z])| (t, [x * 0.94, y, z])), HOLD);
        if !fired { return }
        self.go("shell", &[(0., [0.; 3]), (f(8), [0.; 3]), (f(10), [-6., -52., 16.]), (f(13), [-20., -190., 20.]), (f(17), [-60., -420., -190.]), (f(18), [0., 0., -14.]), (f(20), [0.; 3]), (f(32), [0.; 3])], Ease::Linear);
        self.turn("shell", &[(0., [0.; 3]), (f(8), [0.; 3]), (f(10), [0., 0., -44.]), (f(13), [0., 30., -170.]), (f(17), [0., 60., -340.]), (f(18), [0., 0., -360.]), (f(32), [0., 0., -360.])], Ease::Linear);
    }

    /// A magazine out along its own way, gone from sight, and the next one in, pressed home.
    fn swap(&mut self, t: [f64; 4], way: [f64; 2], tilt: f64) {
        let d = |k: f64| [way[0] * k, 0., way[1] * k];
        self.go("magazine", &[(0., [0.; 3]), (t[0], [0.; 3]), (t[0] + 0.10, d(24.)), (t[1], [way[0] * 260. - 40., 20., way[1] * 300.]), (t[1] + 0.02, [way[0] * 260. - 60., 60., way[1] * 420.]), (t[2] - 0.30, [way[0] * 220. - 30., 40., way[1] * 320.]), (t[2] - 0.02, d(30.)), (t[2] + 0.06, d(9.)), (t[2] + 0.16, d(9.)), (t[2] + 0.20, d(-1.2)), (t[3], [0.; 3])], S);
        self.turn("magazine", &[(0., [0.; 3]), (t[0], [0.; 3]), (t[1], [0., tilt, 0.]), (t[2] - 0.30, [10., tilt * 1.4, 0.]), (t[2] - 0.02, [0., tilt * 0.12, 0.]), (t[2] + 0.06, [0.; 3])], S);
    }
}

fn fire(g: &Gun, r: &mut Reel) {
    match g.kind.as_str() {
        "pistol" => {
            r.pull(0.05, 17., 0.30);
            r.turn("hammer", &[(0., [0.; 3]), (0.045, [0.; 3]), (0.06, [0., 44., 0.]), (0.085, [0., -7., 0.]), (0.14, [0.; 3])], Ease::Linear);
            r.go("slide", &[(0., [0.; 3]), (0.06, [0.; 3]), (0.09, [-36., 0., 0.]), (0.105, [-36., 0., 0.]), (0.16, [0.; 3]), (0.32, [0.; 3])], HOLD);
            r.go("barrel", &[(0., [0.; 3]), (0.06, [0.; 3]), (0.075, [-3.2, 0., -0.6]), (0.145, [-3.2, 0., -0.6]), (0.16, [0.; 3])], HOLD);
            r.turn("barrel", &[(0., [0.; 3]), (0.06, [0.; 3]), (0.075, [0., -1.4, 0.]), (0.145, [0., -1.4, 0.]), (0.16, [0.; 3])], HOLD);
        }
        "revolver" | "western" => {
            r.pull(0.17, 21., 0.46);
            r.turn("hammer", &[(0., [0.; 3]), (0.03, [0.; 3]), (0.165, [0., -36., 0.]), (0.175, [0., -36., 0.]), (0.20, [0.; 3]), (0.48, [0.; 3])], HOLD);
            r.turn("cylinder", &[(0., [0.; 3]), (0.03, [0.; 3]), (0.15, [60., 0., 0.]), (0.48, [60., 0., 0.])], HOLD);
        }
        "shotgun" => r.pull(0.05, 14., 0.34),
        "pump" => {
            r.pull(0.05, 15., 0.28);
            r.rack(0.40, true);
        }
        "sniper" => {
            r.pull(0.05, 14., 0.30);
            r.turn("bolt", &[(0., [0.; 3]), (0.42, [0.; 3]), (0.58, [-62., 0., 0.]), (1.06, [-62., 0., 0.]), (1.22, [0.; 3]), (1.3, [0.; 3])], HOLD);
            r.go("bolt", &[(0., [0.; 3]), (0.58, [0.; 3]), (0.76, [-74., 0., 0.]), (0.84, [-74., 0., 0.]), (1.06, [0.; 3])], HOLD);
        }
        "flintlock" => {
            r.pull(0.05, 14., 0.40);
            r.turn("hammer", &[(0., [0.; 3]), (0.045, [0.; 3]), (0.085, [0., 32., 0.]), (0.62, [0., 32., 0.]), (0.84, [0., -8., 0.]), (0.92, [0.; 3]), (1., [0.; 3])], HOLD);
            r.turn("frizzen", &[(0., [0.; 3]), (0.062, [0.; 3]), (0.10, [0., 58., 0.]), (0.13, [0., 52., 0.]), (0.72, [0., 52., 0.]), (0.90, [0.; 3])], HOLD);
        }
        "scifi" => {
            r.pull(0.05, 15., 0.34);
            r.go("bolt", &[(0., [0.; 3]), (0.05, [0.; 3]), (0.08, [-13., 0., 0.]), (0.26, [0.; 3])], HOLD);
            r.turn("vent", &[(0., [0.; 3]), (0.09, [0.; 3]), (0.15, [0., -16., 0.]), (0.24, [0., -14., 0.]), (0.40, [0.; 3])], HOLD);
        }
        k => {
            let far = if k == "smg" { -30. } else { -46. };
            r.pull(0.04, 15., 0.22);
            r.go("bolt", &[(0., [0.; 3]), (0.03, [0.; 3]), (0.06, [far, 0., 0.]), (0.07, [far, 0., 0.]), (0.11, [0.; 3]), (0.24, [0.; 3])], HOLD);
        }
    }
}

fn reload(g: &Gun, r: &mut Reel) {
    match g.kind.as_str() {
        "pistol" => {
            r.swap([0.22, 0.55, 1.18, 1.42], [-0.301, -0.954], -6.);
            r.go("slide", &[(0., [0.; 3]), (0.10, [-36., 0., 0.]), (1.55, [-36., 0., 0.]), (1.60, [-38., 0., 0.]), (1.65, [0.; 3]), (1.8, [0.; 3])], HOLD);
            r.go("barrel", &[(0., [0.; 3]), (0.06, [-3.2, 0., -0.6]), (1.62, [-3.2, 0., -0.6]), (1.65, [0.; 3])], HOLD);
        }
        "revolver" => {
            r.turn("crane", &[(0., [0.; 3]), (0.12, [0.; 3]), (0.36, [-92., 0., 0.]), (0.42, [-88., 0., 0.]), (2.0, [-88., 0., 0.]), (2.20, [0.; 3]), (2.5, [0.; 3])], HOLD);
            r.turn("cylinder", &[(0., [0.; 3]), (1.96, [0.; 3]), (2.42, [180., 0., 0.]), (2.5, [180., 0., 0.])], HOLD);
            r.go("shells", &[(0., [0.; 3]), (0.62, [0.; 3]), (0.74, [-40., 0., 0.]), (0.80, [-46., 0., 0.]), (1.0, [-150., 60., -90.]), (1.3, [-150., 60., -90.]), (1.55, [-46., 0., 0.]), (1.72, [0.; 3])], S);
        }
        "western" => {
            // The gate opened, the hammer half back; a case pushed out and a round let in at each of six stops; shut again.
            r.turn("hammer", &[(0., [0.; 3]), (0.10, [0.; 3]), (0.22, [0., -15., 0.]), (3.24, [0., -15., 0.]), (3.34, [0.; 3]), (3.5, [0.; 3])], HOLD);
            r.turn("gate", &[(0., [0.; 3]), (0.24, [0.; 3]), (0.38, [78., 0., 0.]), (3.06, [78., 0., 0.]), (3.18, [0.; 3]), (3.5, [0.; 3])], HOLD);
            let (mut rod, mut round) = (vec![(0., [0.; 3])], vec![(0., [0.; 3])]);
            for i in 0..6 { let t = 0.46 + i as f64 * 0.42; rod.extend([(t, [0.; 3]), (t + 0.12, [-38., 0., 0.]), (t + 0.22, [0.; 3])]); round.extend([(t + 0.24, [60. * i as f64, 0., 0.]), (t + 0.36, [60. * (i + 1) as f64, 0., 0.])]) }
            rod.push((3.5, [0.; 3]));
            round.push((3.5, [360., 0., 0.]));
            r.go("rod", &rod, HOLD);
            r.turn("cylinder", &round, HOLD);
        }
        "shotgun" => {
            r.turn("lever", &[(0., [0.; 3]), (0.10, [0., 0., 30.]), (0.34, [0., 0., 30.]), (0.46, [0., 0., 22.]), (2.02, [0., 0., 22.]), (2.10, [0.; 3]), (2.3, [0.; 3])], HOLD);
            r.turn("barrel", &[(0., [0.; 3]), (0.12, [0.; 3]), (0.42, [0., 33., 0.]), (0.50, [0., 30., 0.]), (1.72, [0., 30., 0.]), (2.0, [0.; 3])], HOLD);
            r.go("shells", &[(0., [0.; 3]), (0.52, [0.; 3]), (0.64, [-72., 0., 0.]), (0.84, [-190., 60., -60.]), (1.02, [-190., 60., -60.]), (1.30, [-74., 0., 0.]), (1.52, [0.; 3])], S);
        }
        "pump" => {
            // Three put in from below, each pressed home into the tube; then one drawn up into the barrel.
            let f = |n: i32| n as f64 / 60.;
            let (mut go, mut turn) = (vec![(0., [0.; 3]), (f(8), [0.; 3])], vec![(0., [0.; 3]), (f(8), [0.; 3])]);
            for i in 0..3 {
                let t = 9 + i * 40;
                go.extend([(f(t), [-150., 30., -330.]), (f(t + 16), [-104., 4., -40.]), (f(t + 21), [-92., 0., -10.]), (f(t + 25), [-76., 0., -2.]), (f(t + 31), [0.; 3]), (f(t + 39), [0.; 3])]);
                turn.extend([(f(t), [0.; 3]), (f(t + 9), [0., -34., 0.]), (f(t + 16), [0., -24., 0.]), (f(t + 21), [0., -9., 0.]), (f(t + 26), [0.; 3]), (f(t + 39), [0.; 3])]);
            }
            r.go("round", &go, S);
            r.turn("round", &turn, S);
            r.rack(f(138), false);
        }
        "flintlock" => {
            let l = 230.;
            r.turn("hammer", &[(0., [0.; 3]), (0.10, [0., -10., 0.]), (2.9, [0., -10., 0.]), (3.1, [0.; 3]), (3.2, [0.; 3])], HOLD);
            r.turn("frizzen", &[(0., [0.; 3]), (0.12, [0.; 3]), (0.30, [0., 52., 0.]), (2.5, [0., 52., 0.]), (2.7, [0.; 3])], HOLD);
            // Drawn out ahead, up to the mouth, down the barrel twice, and home.
            r.go("rod", &[(0., [0.; 3]), (0.40, [0.; 3]), (0.80, [l, 0., 0.]), (1.0, [l, 0., 16.8]), (1.24, [70., 0., 16.8]), (1.38, [130., 0., 16.8]), (1.52, [64., 0., 16.8]), (1.80, [l, 0., 16.8]), (2.0, [l, 0., 0.]), (2.40, [0.; 3])], HOLD);
        }
        "sniper" => {
            r.turn("bolt", &[(0., [0.; 3]), (0.10, [0.; 3]), (0.26, [-62., 0., 0.]), (2.06, [-62., 0., 0.]), (2.22, [0.; 3]), (2.4, [0.; 3])], HOLD);
            r.go("bolt", &[(0., [0.; 3]), (0.26, [0.; 3]), (0.46, [-74., 0., 0.]), (1.84, [-74., 0., 0.]), (2.06, [0.; 3])], HOLD);
            r.swap([0.62, 0.92, 1.42, 1.70], [0.03, -1.], 8.);
        }
        "scifi" => {
            r.turn("vent", &[(0., [0.; 3]), (0.16, [0., -58., 0.]), (0.24, [0., -52., 0.]), (1.50, [0., -52., 0.]), (1.66, [0.; 3]), (1.9, [0.; 3])], HOLD);
            r.swap([0.30, 0.62, 1.12, 1.38], [-0.119, -0.993], -8.);
            r.go("bolt", &[(0., [0.; 3]), (0.18, [-13., 0., 0.]), (1.55, [-13., 0., 0.]), (1.72, [0.; 3])], HOLD);
        }
        k => {
            let far = if k == "smg" { -30. } else { -46. };
            r.swap([0.16, 0.52, 1.12, 1.38], if k == "smg" { [0.04, -1.] } else { [0.14, -0.99] }, if k == "smg" { 5. } else { 14. });
            r.go("bolt", &[(0., [0.; 3]), (1.62, [0.; 3]), (1.78, [far, 0., 0.]), (1.84, [far, 0., 0.]), (1.90, [0.; 3]), (2.1, [0.; 3])], HOLD);
        }
    }
}

/// Turned over in the hand: one side, the other, and what opens opened a little.
fn inspect(g: &Gun, r: &mut Reel) {
    r.turn("gun", &[(0., [0.; 3]), (0.55, [-24., -14., 34.]), (1.15, [-28., -16., 38.]), (1.75, [30., -10., -30.]), (2.35, [34., -12., -34.]), (2.95, [0.; 3]), (3., [0.; 3])], S);
    let t = [(0., 0.), (1.80, 0.), (1.98, 1.), (2.28, 1.), (2.42, 0.)];
    let go = |by: Q| t.map(|(t, k)| (t, by.map(|x| x * k)));
    match g.kind.as_str() {
        "pistol" => { r.go("slide", &go([-14., 0., 0.]), HOLD) }
        "western" => { r.turn("gate", &go([78., 0., 0.]), HOLD); r.turn("cylinder", &[(0., [0.; 3]), (1.80, [0.; 3]), (2.45, [240., 0., 0.]), (3., [240., 0., 0.])], HOLD) }
        "revolver" => r.turn("cylinder", &[(0., [0.; 3]), (1.80, [0.; 3]), (2.45, [240., 0., 0.]), (3., [240., 0., 0.])], HOLD),
        "shotgun" => r.turn("barrel", &go([0., 12., 0.]), HOLD),
        "pump" => { let by = [-38., 0., 0.]; r.go("pump", &go(by), HOLD); r.go("bolt", &go(by), HOLD) }
        "sniper" => r.turn("bolt", &go([-62., 0., 0.]), HOLD),
        "flintlock" => r.turn("frizzen", &go([0., 40., 0.]), HOLD),
        "scifi" => r.turn("vent", &go([0., -50., 0.]), HOLD),
        k => r.go("bolt", &go([if k == "smg" { -14. } else { -22. }, 0., 0.]), HOLD),
    }
}

/// The clips asked for, each by the name a game knows it by.
pub fn clips(g: &Gun, bench: &Bench, which: &[String], span: &Span) -> Vec<ClipRecipe> {
    which.iter().map(|w| {
        let mut r = Reel { acts: Vec::new(), long: 0., bench };
        let name = match w.as_str() { "fire" => { fire(g, &mut r); "Fire" } "reload" => { reload(g, &mut r); "Reload" } _ => { inspect(g, &mut r); "Inspect" } };
        // Fast things want more frames than a walk does; a clip is whole frames long.
        let fps = if w == "inspect" { 30. } else { 60. };
        ClipRecipe { name: name.into(), seconds: Some((r.long * fps - 1e-6).ceil() / fps), fps, looped: false, acts: r.acts, span: span.clone() }
    }).collect()
}
