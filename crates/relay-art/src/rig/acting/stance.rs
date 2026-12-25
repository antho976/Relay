//! How a body stands ready: weight, feet, hands. All told of one whose right hand is the stronger.

use super::super::manner::Manner;
use super::doll::*;

pub const STANCES: [&str; 13] = ["relaxed", "attention", "sword", "two_handed", "shield", "fists", "aim", "hips", "crossed", "carry", "crouch", "bow", "shoulder"];
pub use super::super::manner::STYLES;

#[derive(Clone)]
pub struct Stance {
    pub name: String,
    pub set: Set,
    /// Each foot: out from the middle in half hips, ahead in legs, turned out.
    pub feet: [[f32; 3]; 2],
    pub fingers: [&'static str; 2],
    /// Which hands hold something that points.
    pub aims: [bool; 2],
}

/// A stance by its name, for this body and what it holds.
pub fn of(name: &str, d: &Doll, style: &str) -> Stance {
    let mut s = EASY;
    let mut feet = [[1.25, 0.05, 11.], [1.08, -0.035, 7.]];
    let mut fingers = ["relaxed", "relaxed"];
    match name {
        "attention" => {
            s.hips = [0., 0., -0.004];
            s.pelvis = [0.; 3];
            s.chest = [-3., 0., 0.];
            s.head = [0.; 3];
            s.arm = [[90., -86., 0.985, 4.]; 2];
            s.wrist = [[2., 0., 0.]; 2];
            feet = [[0.75, 0., 14.]; 2];
            fingers = ["salute", "salute"];
        }
        "sword" => {
            s.hips = [0., 0.02, -0.075];
            s.pelvis = [6., -34., 0.];
            s.chest = [6., -4., 0.];
            s.head = [5., 0., 2.];
            s.shoulder = [[1., 3.], [1., 0.]];
            s.arm = [[42., -40., 0.66, 22.], [30., -46., 0.68, 8.]];
            s.wrist = [[6., 0., 20.], [0., 0., 0.]];
            s.aim(1, [0.22, -0.62, 0.76], [0.1, -0.78, -0.62]);
            feet = [[1.0, 0.25, 0.], [1.25, -0.25, 50.]];
        }
        "shield" => {
            s.hips = [0., 0.02, -0.09];
            s.pelvis = [7., -40., 0.];
            s.chest = [8., -4., 0.];
            s.head = [6., 0., 2.];
            s.shoulder = [[4., 8.], [0., -2.]];
            s.arm = [[4., -12., 0.52, 48.], [62., -52., 0.70, 10.]];
            s.wrist = [[0., 0., 40.], [0., 0., 0.]];
            s.aim(1, [0.30, -0.72, 0.62], [0.1, -0.6, -0.8]);
            feet = [[1.0, 0.27, 0.], [1.3, -0.27, 52.]];
            fingers = ["fist", "relaxed"];
        }
        "two_handed" => {
            s.hips = [0., 0.02, -0.08];
            s.pelvis = [6., -26., 0.];
            s.chest = [8., 0., 0.];
            s.head = [5., 0., 0.];
            s.shoulder = [[0., 5.], [0., 3.]];
            s.arm = [[-6., -44., 0.6, 12.], [-12., -44., 0.62, 18.]];
            s.aim(1, [0.10, -0.58, 0.81], [0.0, -0.81, -0.58]);
            feet = [[1.0, 0.26, 2.], [1.25, -0.25, 46.]];
        }
        "fists" => {
            s.hips = [0., 0.01, -0.06];
            s.pelvis = [5., -30., 0.];
            s.chest = [11., -4., 0.];
            s.head = [9., 0., 0.];
            s.shoulder = [[6., 8.], [6., 4.]];
            s.arm = [[-2., 0., 0.62, 2.], [-12., 0., 0.47, 4.]];
            s.wrist = [[-4., 0., 28.], [-4., 0., 18.]];
            feet = [[1.0, 0.22, 4.], [1.2, -0.22, 46.]];
            fingers = ["fist", "fist"];
        }
        "aim" => {
            s.hips = [0., 0., -0.05];
            s.pelvis = [6., -14., 0.];
            s.chest = [7., 0., 0.];
            s.head = [3., 2., -5.];
            s.shoulder = [[3., 10.], [3., 9.]];
            s.arm = [[-24., 1., 0.84, 10.], [-19., 1., 0.92, 14.]];
            s.aim(1, [0., 0.05, 1.], [0., -1., 0.05]);
            s.aim(0, [0., 0.05, 1.], [0.25, -1., 0.05]);
            feet = [[1.15, 0.16, 6.], [1.25, -0.14, 28.]];
            fingers = ["cup", "relaxed"];
        }
        "hips" => {
            s.hips = [-0.035, 0., -0.014];
            s.pelvis = [0., 3., 2.5];
            s.chest = [-2., -4., -3.];
            // The palm's edge on the bone, the fingers ahead and the thumb behind.
            for k in 0..2 {
                s.aim(k, [-0.05, 0.74, 0.66], [0.62, -0.52, -0.55]);
                s.arm[k][3] = 58.;
                let p = [SIGN[k] * (d.waist[0] + 0.045 * d.size), -0.030 * d.size, d.waist[1] + 0.030 * d.size];
                let from = d.shoulder(k, &s, &Base { at: [0.; 3], yaw: 0. });
                let to = relay_mesh::math::sub(p, from);
                let [az, el] = told(k, to);
                s.arm[k] = [az, el, (relay_mesh::math::len(to) / d.long(k)).min(0.95), 58.];
            }
            fingers = ["hip", "hip"];
            feet = [[1.5, 0.03, 14.], [1.2, -0.02, 10.]];
        }
        "crossed" => {
            s.hips = [-0.03, 0., -0.014];
            s.pelvis = [-2., 3., 2.];
            s.chest = [1., -3., -2.];
            s.arm = [[-46., -34., 0.50, 26.], [-46., -40., 0.52, 20.]];
            s.wrist = [[4., 0., 30.], [10., 0., 20.]];
            fingers = ["relaxed", "relaxed"];
        }
        "carry" => {
            s.hips = [0., 0.02, -0.03];
            s.pelvis = [-3., 0., 0.];
            s.chest = [-5., 0., 0.];
            s.arm = [[2., -44., 0.66, 4.]; 2];
            s.wrist = [[0., 0., -30.]; 2];
            feet = [[1.15, 0.03, 8.], [1.15, -0.03, 8.]];
            fingers = ["cup", "cup"];
        }
        "shoulder" => {
            // A sack or a body over its right shoulder: under it, leant from it, a hand holds it, the other arm is out for the balance.
            s.hips = [0.028, 0.015, -0.035];
            s.pelvis = [7., 0., 3.];
            s.chest = [9., 3., 9.];
            s.head = [2., 6., 6.];
            s.shoulder = [[2., 2.], [15., 4.]];
            s.arm = [[56., -52., 0.86, 14.], [12., -22., 0.52, 30.]];
            s.wrist = [[8., 0., 30.], [18., 0., 60.]];
            feet = [[1.25, 0.05, 12.], [1.25, -0.04, 12.]];
            fingers = ["relaxed", "cup"];
        }
        "bow" => {
            // Side on, the bow low before it, the eyes along it.
            s.hips = [0., 0.01, -0.035];
            s.pelvis = [2., -50., 0.];
            s.chest = [4., -10., 0.];
            s.head = [4., 54., 0.];
            s.arm = [[4., -58., 0.90, 14.], [52., -62., 0.72, 22.]];
            s.wrist = [[0., 0., 0.], [6., 0., 24.]];
            s.aim(0, [0.42, -0.62, 0.66], [0.1, -0.66, -0.70]);
            feet = [[0.7, 0.26, -28.], [0.9, -0.26, 68.]];
        }
        "crouch" => {
            s.hips = [0., 0.10, -0.34];
            s.pelvis = [24., -16., 0.];
            s.chest = [22., 4., 0.];
            s.head = [-4., 0., 0.];
            s.arm = [[18., -46., 0.72, 16.], [22., -50., 0.66, 14.]];
            feet = [[1.15, 0.22, 6.], [1.25, -0.20, 24.]];
        }
        _ => {
            // Its weight on one leg, that hip up, the shoulders tipped against it.
            // That leg is straight, the hips ahead over it.
            s.hips = [-0.080, -0.014, 0.010];
            s.pelvis = [-3., 8., 6.5];
            s.chest = [2., -14., -12.];
            // It looks past where its chest goes, toward the free leg.
            s.head = [2., 11., 5.];
            feet = [[1.62, 0.15, 28.], [0.98, -0.05, 8.]];
            s.shoulder = [[-2., 3.], [2.5, -3.]];
            // The free leg stands out, so the hand by it does, its elbow bent; the other arm hangs long, a little behind.
            s.arm = [[d.beside[0] + 10., -74.5, 0.925, 12.], [40., -82., 0.970, 6.]];
            s.wrist = [[13., 0., 26.], [6., 0., 4.]];
        }
    }
    if d.two.is_some() && s.aim[1][4] <= 0. {
        // Carried low across the body, both hands on it.
        s.arm[1] = [-4., -56., 0.70, 20.];
        s.aim(1, [0.46, -0.42, 0.78], [0.1, -0.86, -0.5]);
        s.arm[0] = [-6., -52., 0.70, 16.];
    }
    manner(&mut s, &mut feet, style);
    if matches!(name, "relaxed" | "hips" | "crossed") && style != "old" {
        // The back of who is old is bent and the shoulders are forward, the knees not quite straight, the weight more on both feet.
        let old = d.f.stoop * if style == "proud" { 0.6 } else { 1. };
        s.chest[0] += 15. * old; s.pelvis[0] += 3. * old; s.head[0] += 4. * old;
        s.hips[2] -= 0.014 * old; s.hips[1] += 0.010 * old;
        s.hips[0] *= 1. - 0.35 * old; s.pelvis[2] *= 1. - 0.4 * old; s.chest[2] *= 1. - 0.4 * old;
        for k in 0..2 { s.shoulder[k][1] += 7. * old; if s.arm[k][1] < -70. { s.arm[k][2] -= 0.02 * old; s.arm[k][1] += 5. * old } }
    }
    let aims = [0, 1].map(|k| s.aim[k][4] > 0. && name != "hips");
    // What hangs at its sides is off its hips, however wide they are; a blade there hangs down and away from the leg.
    for k in 0..2 {
        if let Some([long, _]) = d.hands[k].long.filter(|l| l[0] > 0.12 * d.size && s.aim[k][4] <= 0. && s.arm[k][1] < -70.) {
            // It pulls the arm straight and hangs from the fist, as steep as leaves its end off the floor.
            s.arm[k][0] = s.arm[k][0].max(d.beside[k]) + 10.;
            s.arm[k][1] = s.arm[k][1].max(-78.);
            s.arm[k][2] = 0.955;
            s.shoulder[k][0] -= 2.5;
            let high = d.arms[k].map_or(0.8 * d.leg, |a| d.rest[a[0]].t[2]) - 0.93 * d.long(k) + s.hips[2] * d.leg;
            let down = ((high - 0.10 * d.size) / long).clamp(0.35, 0.86);
            let level = (1. - down * down).sqrt();
            s.aim(k, [-0.30 * level, -0.95 * level, -down], [-0.10, 0.95 * down, -level]);
            s.aim[k][4] = 0.9;
        }
        if s.aim[k][4] <= 0. && s.arm[k][1] < -70. && d.hands[k].broad { s.arm[k] = [15., -62., 0.76, 16.]; s.wrist[k] = [4., 0., 34.] }
        if s.aim[k][4] <= 0. && s.arm[k][1] < -70. { s.arm[k][0] = s.arm[k][0].max(d.beside[k]); }
        d.ease(k, &mut s);
    }
    Stance { name: name.into(), set: s, feet, fingers, aims }
}

/// How a style bends a pose: what its word makes of any step, laid on a stand, and what of it is a stand's own.
pub fn manner(s: &mut Set, feet: &mut [[f32; 3]; 2], style: &str) {
    if style.is_empty() { return }
    let m = Manner::of(Some(style));
    let v = |x: f64| x as f32;
    // Only hands that hang or are held ready go with it; one on a hip or on the other arm stays there.
    let hangs = [0, 1].map(|k| s.arm[k][1] < -70.);
    s.hips[2] -= v(m.crouch) * 0.9;
    // Leant from the hips, which go back under it.
    s.pelvis[0] += v(m.lean) * 0.6; s.hips[1] += v(m.lean).max(0.) * 0.0035;
    s.chest[0] += v(m.hunch); s.chest[2] += v(m.tilt);
    s.head[0] += v(m.nod);
    for (k, f) in feet.iter_mut().enumerate() {
        s.shoulder[k][0] += v(m.up); s.shoulder[k][1] += v(m.fore);
        if let Some(n) = m.narrow { f[0] *= 1. + (v(n) - 0.8) * 0.45 }
        f[2] += v(m.toes);
        if hangs[k] {
            s.arm[k][0] += v(m.out) * 1.2;
            s.arm[k][1] += v(m.out) * 0.55;
            // Folded: the hand comes ahead and up as it does.
            s.arm[k][1] += v(m.fold).max(0.) * 0.30;
            s.arm[k][2] -= v(m.fold).max(0.) * 0.0032;
            s.arm[k][3] += v(m.out) * 0.5;
            s.wrist[k][0] += v(m.wrist);
        }
    }
    if let Some(a) = m.arms { for k in 0..2 { if hangs[k] && s.aim[k][4] <= 0. { s.arm[k] = a[k]; s.wrist[k] = [-6., 0., 30.]; if m.palms { s.aim(k, [0.95, 0., 0.3], [-0.2, -0.45, 0.88]) } } } }
    match style {
        // Its weight on what it pushes, one foot far behind.
        "pushing" => { s.hips = [0., -0.10, s.hips[2] - 0.03]; s.pelvis = [s.pelvis[0] + 6., 0., 0.]; s.chest[1] = 0.; s.chest[2] = 0.; feet[0] = [1.1, 0.06, 4.]; feet[1] = [1.2, -0.42, 14.] }
        "wading" => { s.hips[0] *= 0.3; s.pelvis[2] *= 0.3; s.chest[2] *= 0.3; feet[0][0] *= 1.1; feet[1][0] *= 1.2 }
        // One foot before the other on one line.
        "balancing" => { s.hips = [0., 0., s.hips[2] - 0.01]; s.pelvis = [0.; 3]; s.chest = [3., 0., 0.]; feet[0] = [0.05, 0.17, 0.]; feet[1] = [0.05, -0.17, 3.] }
        // Chest out and chin up, a foot set forward, the hands a little behind it.
        "proud" => { s.hips[0] *= 0.80; s.pelvis[2] *= 0.75; s.chest[2] *= 0.70; s.chest[0] -= 3.; for k in 0..2 { if hangs[k] { s.arm[k][0] += 12. } } }
        "heavy" => { s.hips[0] *= 0.6; s.pelvis[2] *= 0.6; s.chest[2] *= 0.6 }
        // Its weight all on one leg, the hip right out, the chin up and the head on one side.
        "cocky" => { s.hips[0] *= 1.35; s.pelvis[2] *= 1.3; s.chest[2] *= 1.3; s.chest[1] -= 6.; s.head[2] += 5.; feet[0][1] += 0.05 }
        "elegant" => { s.hips[0] *= 1.15; s.pelvis[2] *= 1.25; s.chest[2] *= 1.1; feet[0][0] *= 0.7; feet[0][1] += 0.07; s.head[2] += 2. }
        "limp" => { s.hips[0] -= 0.02; s.pelvis[2] += 3.; s.chest[2] -= 5. }
        "scared" => for k in 0..2 { if hangs[k] && s.aim[k][4] <= 0. { s.arm[k] = [-14., -18., 0.44, 6.]; s.wrist[k] = [10., 0., 20.] } },
        // A hand on where it hurts.
        "wounded" => { s.chest[1] += 5.; if hangs[1] && s.aim[1][4] <= 0. { s.arm[1] = [-44., -58., 0.60, 34.]; s.wrist[1] = [10., 0., 30.] } }
        // Side on, a foot back to go from.
        "wary" => { s.hips[0] *= 0.3; s.pelvis[2] *= 0.3; s.chest[2] *= 0.3; if hangs[0] && hangs[1] { s.pelvis[1] -= 16.; feet[0][1] += 0.10; feet[1][1] -= 0.14; feet[1][2] += 14. } }
        "angry" => { s.hips[0] *= 0.4; s.pelvis[2] *= 0.4; s.chest[2] *= 0.4; feet[0][0] *= 1.12; feet[1][0] *= 1.12 }
        // Open and light on its feet, the head on one side.
        "happy" => { s.chest[2] *= 1.3; s.head[2] += 5.; feet[0][1] += 0.05; for k in 0..2 { if hangs[k] { s.arm[k][0] += 14.; s.arm[k][1] += 7.; s.arm[k][2] -= 0.03 } } }
        "old" => { s.hips[0] *= 0.6; s.pelvis[2] *= 0.6; s.chest[2] *= 0.6; s.head[0] -= 14. }
        _ => {}
    }
}
