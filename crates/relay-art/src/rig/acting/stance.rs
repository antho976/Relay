//! How a body stands ready: weight, feet, hands. All told of one whose right hand is the stronger.

use super::doll::*;

pub const STANCES: [&str; 11] = ["relaxed", "attention", "sword", "two_handed", "shield", "fists", "aim", "hips", "crossed", "carry", "crouch"];
pub const STYLES: [&str; 7] = ["", "sneak", "limp", "tired", "heavy", "proud", "scared"];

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
            s.hips = [-0.060, 0.004, -0.022];
            s.pelvis = [0., 5., 4.];
            s.chest = [2., -6., -6.5];
            s.head = [2., 1., 2.];
            feet = [[1.55, 0.07, 16.], [1.12, -0.03, 8.]];
            s.arm = [[22., -80., 0.955, 8.], [16., -79., 0.965, 6.]];
            s.wrist = [[10., 0., 18.], [7., 0., 12.]];
        }
    }
    if d.two.is_some() && s.aim[1][4] <= 0. {
        // Carried low across the body, both hands on it.
        s.arm[1] = [-4., -56., 0.70, 20.];
        s.aim(1, [0.46, -0.42, 0.78], [0.1, -0.86, -0.5]);
        s.arm[0] = [-6., -52., 0.70, 16.];
    }
    let sighted = name == "aim" && super::sight::along(d, &mut s, &mut feet, &mut fingers);
    manner(&mut s, &mut feet, style);
    let aims = [0, 1].map(|k| (s.aim[k][4] > 0. || sighted && k == 1) && name != "hips");
    // What hangs at its sides is off its hips, however wide they are; a blade there hangs down and away from the leg.
    for k in 0..2 {
        if s.aim[k][4] <= 0. && s.arm[k][1] < -70. && d.hands[k].long.is_some_and(|l| l[0] > 0.25 * d.size) {
            s.arm[k][0] = s.arm[k][0].max(d.beside[k]) + 14.;
            s.arm[k][1] = s.arm[k][1].max(-75.);
            s.arm[k][2] = s.arm[k][2].min(0.93);
            s.aim(k, [-0.34, -0.70, -0.63], [-0.16, 0.70, -0.70]);
            s.aim[k][4] = 0.8;
        }
        if s.aim[k][4] <= 0. && s.arm[k][1] < -70. && d.hands[k].broad { s.arm[k] = [15., -62., 0.76, 16.]; s.wrist[k] = [4., 0., 34.] }
        if s.aim[k][4] <= 0. && s.arm[k][1] < -70. { s.arm[k][0] = s.arm[k][0].max(d.beside[k]); }
        d.ease(k, &mut s);
    }
    Stance { name: name.into(), set: s, feet, fingers, aims }
}

/// How a style bends a pose.
pub fn manner(s: &mut Set, feet: &mut [[f32; 3]; 2], style: &str) {
    match style {
        "sneak" => { s.hips[2] -= 0.12; s.pelvis[0] += 14.; s.chest[0] += 16.; s.head[0] -= 6.; s.hips[1] += 0.05; for k in 0..2 { s.arm[k] = [s.arm[k][0] + 6., s.arm[k][1] + 18., s.arm[k][2] * 0.86, s.arm[k][3] + 12.] } }
        "tired" => { s.hips[2] -= 0.03; s.pelvis[0] += 4.; s.chest[0] += 17.; s.head[0] += 18.; for k in 0..2 { s.shoulder[k] = [s.shoulder[k][0] - 4., s.shoulder[k][1] + 7.]; s.arm[k][0] -= 8. } }
        "heavy" => { s.hips[2] -= 0.02; s.chest[0] -= 4.; for (k, f) in feet.iter_mut().enumerate() { f[0] *= 1.4; f[2] += 8.; s.arm[k][0] += 26.; s.arm[k][1] += 9.; s.arm[k][3] += 14. } }
        "proud" => { s.chest[0] -= 9.; s.pelvis[0] -= 1.; s.head[0] -= 5.; for k in 0..2 { s.shoulder[k] = [s.shoulder[k][0] - 2., s.shoulder[k][1] - 7.]; s.arm[k][0] += 10. } }
        "limp" => { s.hips[0] -= 0.03; s.pelvis[2] += 4.; s.chest[2] -= 7.; s.chest[0] += 7.; s.head[0] += 4.; }
        "scared" => { s.hips[2] -= 0.05; s.chest[0] += 14.; s.head[0] -= 4.; for k in 0..2 { s.shoulder[k] = [s.shoulder[k][0] + 9., s.shoulder[k][1] + 8.]; if s.aim[k][4] <= 0. { s.arm[k] = [-14., -18., 0.44, 6.]; s.wrist[k] = [10., 0., 20.] } } }
        _ => {}
    }
}
