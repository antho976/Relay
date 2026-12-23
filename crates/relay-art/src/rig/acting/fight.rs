//! Blows, guards, falls and leaps. Each is wound up the other way first, led by the hips, past its
//! mark and settled back; a leap is as long in the air as the ground's pull says.

use super::super::math::{axis, inv, turn};
use super::doll::*;
use super::{quick, toward, Play, Show};
use crate::recipe::{Ease, Spot};
use relay_mesh::math::{add, dot, len, lerp, mul, sub, unit, V3};

pub const STRIKES: [&str; 13] = ["slash", "backhand", "overhead", "thrust", "rising", "jab", "punch", "hook", "uppercut", "kick", "roundhouse", "knee", "bash"];
pub const BLOCKS: [&str; 6] = ["high", "right", "left", "low", "arms", "shield"];
pub const DODGES: [&str; 5] = ["hop", "step", "roll", "duck", "slip"];
pub const FALLS: [&str; 4] = ["back", "front", "side", "knees"];

/// Five numbers from which what `cost` says, squared, is least, none past its own ends.
fn least(mut x: [f32; 5], lo: &[f32; 5], hi: &[f32; 5], cost: impl Fn(&[f32; 5], &mut Vec<f32>)) -> [f32; 5] {
    let at = |x: &[f32; 5]| { let mut o = Vec::with_capacity(8); cost(x, &mut o); let s = o.iter().map(|x| x * x).sum::<f32>(); (o, s) };
    let (mut e, mut now) = at(&x);
    let mut damp = 1e-3f32;
    for _ in 0..12 {
        let j: [Vec<f32>; 5] = std::array::from_fn(|c| { let mut y = x; let step = if y[c] + 0.01 > hi[c] { -0.01 } else { 0.01 }; y[c] += step; at(&y).0.iter().zip(&e).map(|(a, b)| (a - b) / step).collect() });
        let mut a = [[0f64; 6]; 5];
        for r in 0..5 {
            for c in 0..5 { a[r][c] = j[r].iter().zip(&j[c]).map(|(x, y)| (*x * *y) as f64).sum() }
            a[r][5] = -j[r].iter().zip(&e).map(|(x, y)| (*x * *y) as f64).sum::<f64>();
        }
        let was = now;
        for _ in 0..5 {
            let mut b = a;
            for (r, row) in b.iter_mut().enumerate() { row[r] += damp as f64 * (row[r] + 1e-3) }
            let step = super::super::grip::solve(b);
            let y: [f32; 5] = std::array::from_fn(|c| (x[c] + (step[c] as f32).clamp(-0.5, 0.5)).clamp(lo[c], hi[c]));
            let (e1, s) = at(&y);
            if s < now { (x, e, now) = (y, e1, s); damp = (damp * 0.3).max(1e-6); break }
            damp *= 6.;
        }
        if was - now < was * 1e-3 { break }
    }
    x
}

/// The hips well ahead of the hand.
const WHIP: Lag = Lag { hips: -0.075, pelvis: -0.06, chest: -0.032, head: -0.02, shoulder: -0.02, arm: [0., 0.], wrist: [0.03, 0.012] };
const WIND: Lag = Lag { hips: -0.05, pelvis: -0.03, chest: 0., head: 0., shoulder: 0., arm: [0.02, 0.015], wrist: [0.04, 0.035] };

struct Blow {
    wind: Set,
    /// On the way, how far along in time.
    mid: Option<(Set, f64)>,
    hit: Set,
    past: Set,
    /// Seconds to wind up, to strike, to go past, to come back.
    long: [f64; 4],
    /// How far the front foot goes ahead, in legs.
    lunge: f32,
    /// The back heel comes up and turns.
    drive: bool,
}

impl Show<'_> {
    fn blow(&self, kind: &str) -> Blow {
        let g = self.stance.set;
        let (mut w, mut h) = (g, g);
        let mut p;
        let two = self.d.two.is_some();
        // Two hands on it: nearer the body, or the second does not reach.
        let near = |a: [f32; 4]| if two { [a[0] * if a[0] > 0. { 0.55 } else { 0.8 } - 6., a[1], a[2] * 0.82, a[3]] } else { a };
        let mut mid = None;
        let (mut long, mut lunge, mut drive) = ([0.30, 0.13, 0.13, 0.52], 0.2, true);
        match kind {
            "backhand" => {
                w.hips = [-0.02, 0.05, -0.10]; w.pelvis = [6., -8., 0.]; w.chest = [4., 34., 4.]; w.head = [4., -2., -2.];
                w.arm[1] = near([-62., 14., 0.52, 46.]); w.aim(1, [0.55, 0.72, 0.42], [0.5, -0.6, 0.6]);
                w.arm[0] = [36., -30., 0.55, 20.];
                let mut m = w.mix(&g, 0.4);
                m.chest = [6., 16., 2.]; m.arm[0] = [70., -38., 0.62, 20.]; m.arm[1] = near([-34., 6., 0.80, 40.]); m.aim(1, [0.97, -0.2, 0.12], [-0.1, -0.97, -0.1]);
                mid = Some((m, 0.5));
                h.hips = [0., -0.09, -0.12]; h.pelvis = [8., -26., 0.]; h.chest = [8., -12., -3.]; h.head = [4., 0., 0.];
                h.arm[1] = near([4., -16., 0.92, 20.]); h.aim(1, [0.42, -0.86, 0.28], [-0.88, -0.36, -0.26]);
                h.arm[0] = [60., -36., 0.62, 20.];
                p = h; p.pelvis = [8., -42., 0.]; p.chest = [6., -32., -4.]; p.arm[1] = near([64., -14., 0.90, 14.]); p.aim(1, [-0.62, -0.74, 0.2], [-0.72, 0.62, -0.28]); p.arm[0] = [84., -40., 0.7, 16.];
            }
            "overhead" => {
                w.hips = [-0.01, 0.07, -0.045]; w.pelvis = [-4., -28., 0.]; w.chest = [-13., -10., -4.]; w.head = [-2., 2., 0.];
                w.shoulder[1] = [16., -2.]; w.arm[1] = if two { [8., 50., 0.66, 30.] } else { [26., 66., 0.62, 30.] }; w.aim(1, [0.06, 0.88, 0.40], [0., -0.4, 0.9]);
                w.arm[0] = [14., 8., 0.80, 20.];
                let mut m = w; m.chest = [-4., 0., 0.]; m.arm[1] = near([8., 48., 0.86, 26.]); m.aim(1, [0., -0.1, 1.], [0., -1., -0.1]);
                mid = Some((m, 0.45));
                h.hips = [0., -0.12, -0.17]; h.pelvis = [14., -6., 0.]; h.chest = [20., 8., 2.]; h.head = [6., 0., 0.];
                h.arm[1] = near([-4., -20., 0.90, 16.]); h.aim(1, [0., -0.88, 0.48], [0., -0.48, -0.88]); h.arm[0] = [52., -40., 0.60, 24.];
                p = h; p.hips = [0., -0.13, -0.22]; p.pelvis = [18., 0., 0.]; p.chest = [27., 12., 3.]; p.head = [10., 0., 0.]; p.arm[1] = near([-12., -56., 0.86, 10.]); p.aim(1, [0.06, -0.97, -0.22], [0., 0.22, -0.97]); p.arm[0] = [92., -40., 0.72, 16.];
                long = [0.36, 0.13, 0.12, 0.60];
            }
            "thrust" => {
                w.hips = [-0.02, 0.10, -0.13]; w.pelvis = [6., -50., 0.]; w.chest = [5., -20., 0.]; w.head = [6., 2., 0.];
                w.shoulder[1] = [2., -8.]; w.arm[1] = if two { [22., -40., 0.62, 24.] } else { [104., -44., 0.52, 14.] }; w.aim(1, [0.10, -0.98, 0.14], [0., -0.14, -0.98]); w.arm[0] = [2., -10., 0.86, 14.];
                h.hips = [0.01, -0.20, -0.18]; h.pelvis = [11., 4., 0.]; h.chest = [9., 24., 2.]; h.head = [5., 0., 0.]; h.shoulder[1] = [2., 16.];
                h.arm[1] = near([-6., -33., 0.93, 24.]); h.aim(1, [0., -1., 0.12], [0., -0.12, -1.]); h.arm[0] = [112., -34., 0.80, 8.];
                p = h; p.hips = [0.01, -0.22, -0.19]; p.chest = [11., 27., 2.];
                (long, lunge) = ([0.30, 0.12, 0.11, 0.55], 0.36);
            }
            "rising" => {
                w.hips = [-0.02, 0.06, -0.17]; w.pelvis = [14., -48., 0.]; w.chest = [17., -20., -8.]; w.head = [2., 6., 0.];
                w.arm[1] = near([84., -56., 0.88, 10.]); w.aim(1, [-0.66, 0.60, -0.46], [-0.1, -0.6, -0.8]); w.arm[0] = [16., -20., 0.7, 18.];
                let mut m = w; m.chest = [13., 0., -4.]; m.arm[1] = near([50., -44., 0.92, 8.]); m.aim(1, [-0.84, -0.08, -0.54], [0.1, -0.98, 0.1]);
                mid = Some((m, 0.5));
                h.hips = [0., -0.08, -0.09]; h.pelvis = [6., -4., 0.]; h.chest = [4., 14., 3.]; h.arm[1] = near([4., -8., 0.92, 16.]); h.aim(1, [-0.42, -0.84, -0.34], [0.35, -0.5, 0.8]); h.arm[0] = [60., -40., 0.62, 20.];
                p = h; p.hips = [0.01, -0.08, -0.03]; p.pelvis = [0., 14., 0.]; p.chest = [-9., 24., 6.]; p.head = [0., 0., 0.]; p.shoulder[1] = [12., 4.]; p.arm[1] = near([-14., 48., 0.86, 22.]); p.aim(1, [0.30, -0.42, 0.86], [0.55, 0.8, 0.2]); p.arm[0] = [92., -46., 0.74, 14.];
            }
            "jab" => {
                w.hips = [-0.01, 0.025, -0.065]; w.chest = [10., 2., 0.]; w.arm[0] = [2., -2., 0.54, 4.];
                h.hips = [0., -0.07, -0.075]; h.pelvis = [6., -40., 0.]; h.chest = [11., -18., 0.]; h.shoulder[0] = [10., 18.]; h.arm[0] = [-7., 3., 0.975, 6.]; h.wrist[0] = [0., 0., 86.]; h.arm[1] = [-8., 0., 0.50, 4.];
                p = h; p.arm[0][2] = 0.96; p.hips[1] = -0.085; p.chest[1] = -21.; p.head[0] += 2.;
                (long, lunge, drive) = ([0.11, 0.09, 0.03, 0.26], 0.10, false);
            }
            "punch" => {
                w.hips = [-0.02, 0.05, -0.085]; w.pelvis = [5., -40., 0.]; w.chest = [9., -14., 0.]; w.arm[1] = [2., 2., 0.36, 8.];
                h.hips = [0.015, -0.12, -0.10]; h.pelvis = [8., 8., 0.]; h.chest = [13., 26., 3.]; h.head = [8., 0., 0.]; h.shoulder[1] = [10., 18.]; h.arm[1] = [-7., 3., 0.975, 8.]; h.wrist[1] = [0., 0., 88.]; h.arm[0] = [-10., 4., 0.46, 0.];
                p = h; p.chest = [15., 31., 4.]; p.hips = [0.02, -0.13, -0.105]; p.arm[1][0] = -11.;
                (long, lunge) = ([0.19, 0.10, 0.06, 0.38], 0.12);
            }
            "hook" => {
                w.hips = [0.03, 0.01, -0.09]; w.pelvis = [6., -12., 2.]; w.chest = [10., 14., 4.]; w.shoulder[0] = [6., -4.]; w.arm[0] = [46., -4., 0.58, 66.]; w.wrist[0] = [0., 0., 60.];
                h.hips = [-0.02, -0.05, -0.08]; h.pelvis = [5., -52., 0.]; h.chest = [8., -18., 0.]; h.shoulder[0] = [10., 14.]; h.arm[0] = [-8., 4., 0.66, 84.]; h.wrist[0] = [0., 0., 74.]; h.arm[1] = [2., -8., 0.56, 8.];
                p = h; p.pelvis = [5., -60., 0.]; p.chest = [8., -28., 0.]; p.arm[0] = [-36., 4., 0.60, 84.];
                (long, lunge, drive) = ([0.20, 0.11, 0.08, 0.36], 0., false);
            }
            "uppercut" => {
                w.hips = [-0.03, 0.03, -0.20]; w.pelvis = [12., -40., -3.]; w.chest = [16., -14., -9.]; w.arm[1] = [22., -46., 0.52, 6.]; w.wrist[1] = [6., 0., -40.];
                h.hips = [0.01, -0.09, -0.045]; h.pelvis = [2., 4., 0.]; h.chest = [0., 22., 4.]; h.head = [4., 0., 0.]; h.shoulder[1] = [14., 14.]; h.arm[1] = [-6., 20., 0.68, 0.]; h.wrist[1] = [14., 0., -86.]; h.arm[0] = [-9., 4., 0.46, 2.];
                p = h; p.chest = [-6., 28., 6.]; p.arm[1] = [-12., 44., 0.66, 6.]; p.hips[2] = -0.025;
                (long, lunge) = ([0.24, 0.12, 0.09, 0.40], 0.06);
            }
            "knee" => {
                w.hips = [0.03, 0.05, -0.08]; w.pelvis = [8., -30., 0.]; w.chest = [10., 0., 0.]; w.arm = [[2., 14., 0.86, 10.], [-2., 14., 0.86, 10.]];
                h.hips = [0.07, -0.16, -0.01]; h.pelvis = [-16., 2., 0.]; h.chest = [16., 4., 0.]; h.arm = [[6., -34., 0.66, 14.], [2., -34., 0.66, 14.]]; h.head = [10., 0., 0.];
                p = h; p.hips[1] = -0.20; p.chest[0] = 21.; p.head[0] = 14.;
                (long, lunge, drive) = ([0.24, 0.14, 0.05, 0.42], 0., false);
            }
            "kick" => {
                w.hips = [0.075, 0.0, -0.035]; w.pelvis = [-4., -12., 0.]; w.chest = [8., 4., 0.];
                h.hips = [0.075, -0.10, -0.02]; h.pelvis = [-20., 2., 0.]; h.chest = [6., 0., 0.]; h.head = [6., 0., 0.]; h.arm = [[4., -4., 0.56, 6.], [40., -40., 0.64, 14.]];
                p = h; p.hips[1] = -0.12;
                (long, lunge, drive) = ([0.26, 0.11, 0.07, 0.50], 0., false);
            }
            "roundhouse" => {
                w.hips = [0.08, 0.0, -0.04]; w.pelvis = [0., 0., 4.]; w.chest = [6., -14., 4.]; w.arm = [[-2., 0., 0.58, 6.], [10., 4., 0.48, 8.]];
                h.hips = [0.10, -0.05, -0.03]; h.pelvis = [-10., 62., 24.]; h.chest = [2., -18., 8.]; h.head = [4., 0., 6.]; h.arm = [[4., -4., 0.60, 8.], [74., -42., 0.80, 10.]];
                p = h; p.pelvis = [-8., 84., 20.];
                (long, lunge, drive) = ([0.30, 0.13, 0.10, 0.56], 0., false);
            }
            "bash" => {
                w.hips = [-0.02, 0.08, -0.13]; w.pelvis = [6., -46., 0.]; w.chest = [8., -10., 0.]; w.arm[0] = [16., -20., 0.42, 54.];
                h.hips = [0., -0.20, -0.14]; h.pelvis = [16., -30., 0.]; h.chest = [10., -4., 0.]; h.shoulder[0] = [4., 16.]; h.arm[0] = [-2., -2., 0.70, 62.]; h.wrist[0] = [0., 0., 50.];
                p = h; p.hips[1] = -0.22;
                (long, lunge) = ([0.26, 0.13, 0.08, 0.50], 0.34);
            }
            // From high on its right down to its left.
            _ => {
                w.hips = [-0.02, 0.07, -0.09]; w.pelvis = [2., -50., -2.]; w.chest = [-3., -24., -7.]; w.head = [3., 5., 3.];
                w.shoulder[1] = [12., -8.]; w.arm[1] = near([82., 36., 0.60, 34.]); w.aim(1, [-0.20, 0.80, 0.56], [-0.40, -0.45, 0.80]);
                w.arm[0] = [6., -10., 0.80, 14.];
                let mut m = w.mix(&g, 0.5);
                m.chest = [4., -6., -2.]; m.arm[1] = near([46., 14., 0.84, 30.]); m.aim(1, [-0.72, 0.30, 0.62], [0.0, -0.90, 0.35]);
                mid = Some((m, 0.5));
                h.hips = [0.01, -0.10, -0.13]; h.pelvis = [9., 2., 3.]; h.chest = [10., 14., 5.]; h.head = [5., 0., 0.];
                h.arm[1] = near([4., -16., 0.92, 18.]); h.aim(1, [-0.42, -0.80, 0.42], [0.72, -0.60, -0.36]); h.arm[0] = [48., -38., 0.62, 22.];
                p = h; p.hips = [0.02, -0.12, -0.14]; p.pelvis = [11., 14., 3.]; p.chest = [14., 28., 6.]; p.head = [7., 2., 0.];
                p.arm[1] = near([-46., -40., 0.80, 26.]); p.aim(1, [0.72, -0.60, -0.34], [0.55, 0.78, -0.28]); p.arm[0] = [88., -44., 0.70, 18.];
            }
        }
        Blow { wind: w, mid, hit: h, past: p, long, lunge, drive }
    }

    /// The point of a hand, or of what it holds, that hits: from the hand's bone at rest.
    fn edge(&self, kk: usize, kind: &str) -> V3 {
        let h = &self.d.hands[kk];
        match h.long.filter(|l| l[0] > 0.25 * self.d.size) {
            Some([out, _]) if !["jab", "punch", "hook", "uppercut", "bash"].contains(&kind) => add(h.grip, mul(h.blade, out * if kind == "thrust" { 0.985 } else { 0.8 })),
            _ => mul(h.ahead, 0.095 * self.d.size),
        }
    }

    /// Where something is in the world, when it is known before the body moves.
    pub fn place(&self, at: &Spot, what: &str) -> Result<V3, String> {
        match at {
            Spot::At(p) => Ok(p.map(|x| x as f32)),
            Spot::On(b) => super::super::motion::place(self.d.f, &self.d.rest, &self.d.rest, b).map(|p| self.base.point(p)).map_err(|e| format!("{what}: {e}")),
        }
    }

    /// Faces another way: the feet step round if it is far.
    pub fn face(&mut self, yaw: f32, long: f64) {
        let d = (yaw - self.base.yaw + 540.).rem_euclid(360.) - 180.;
        if d.abs() < 12. { return }
        self.base.yaw += d;
        let st = self.stance.clone();
        let n = (d.abs() / 100.).ceil() as usize;
        let from = self.base.yaw - d;
        let t = self.now;
        let first = if d > 0. { 0 } else { 1 };
        for i in 0..n {
            for (j, kk) in [first, 1 - first].into_iter().enumerate() {
                let k = if self.other { 1 - kk } else { kk };
                let part = self.base;
                self.base.yaw = from + d * (i + 1) as f32 / n as f32;
                let to = self.stood(kk, st.feet[k]);
                self.base = part;
                let a = t + long * (i as f64 + 0.06 + 0.44 * j as f64) / n as f64;
                self.step(kk, a, a + long * 0.42 / n as f64, to, 0.12);
            }
        }
        self.key(t + long, &st.set, &EASILY, Ease::Smooth);
        self.now = t + long;
    }

    pub fn strike(&mut self, p: &Play) -> Result<(), String> {
        let kind = p.kind.as_str();
        // One blow into the next: no coming back between them, and the feet where they are.
        let chained = self.after.take().is_some();
        if p.side == Some(0) && !["jab", "hook"].contains(&kind) && !self.other && self.now == 0. { self.other = true }
        let foot = ["kick", "roundhouse", "knee"].contains(&kind);
        let k = usize::from(!["jab", "hook", "bash"].contains(&kind));
        let kk = self.side(k);
        if foot { self.after = None }
        let target = p.at.as_ref().map(|a| self.place(a, "strike() `at`")).transpose()?;
        if let (Some(t), false) = (target, chained) { let yaw = toward(self.base.at, t); let long = self.s(0.45); self.face(yaw, long) }
        let mut b = self.blow(kind);
        // Its blade's way as it is told, before that is the wrist's.
        let told = b.hit.aim[k];
        for k in 0..2 { self.d.ease(k, &mut b.hit) }
        let force = p.power.clamp(0.3, 2.) as f32;
        let g = self.stance.set;
        b.long[0] *= 0.8 + 0.2 * force as f64;
        b.long[1] /= (force as f64).powf(0.25);
        if chained { b.long[0] *= 0.95; b.lunge = 0. }
        // As near to what it is to hit as this blow wants: the feet take it there as it is wound up.
        let start = if chained { self.start } else { None }.unwrap_or((self.base, self.spot));
        let (by, yaw) = match target { Some(t) if foot => (self.near(kk, &b, t, kind), 0.), Some(t) => self.meet(kk, k, &mut b, told, t, kind), None => ([0.; 3], 0.) };
        let was = self.base;
        let gone = dot(by, turn(was.q(), [0., -1., 0.])) / self.d.leg;
        self.base = Base { at: add(was.at, by), yaw: was.yaw + yaw };
        let to = { let now = self.base; move |s: [f32; 3]| { let p = now.point(was.own([s[0], s[1], 0.])); [p[0], p[1], s[2] + yaw] } };
        // So little is the hips' alone.
        let far = (0..2).map(|k| { let (a, b) = (self.spot[k], to(self.spot[k])); (a[0] - b[0]).hypot(a[1] - b[1]) / self.d.leg }).fold(0f32, f32::max);
        let far = if far < 0.10 { 0. } else { far };
        if far > 0. { b.long[0] = (b.long[0] + 0.10 + 0.26 * far as f64).max(0.36 + 0.24 * far as f64); b.long[3] += 0.30 * far as f64 }
        // Gone further than a step, it stays there.
        let start = if far > 0.45 { (self.base, [to(self.spot[0]), to(self.spot[1])]) } else { start };
        self.start = Some(start);
        // The blow itself was first; what is before and after it is near to that.
        for k in 0..2 {
            self.d.ease_like(k, &mut b.past, &b.hit);
            if let Some((m, _)) = &mut b.mid { self.d.ease_like(k, m, &b.hit) }
            let next = b.mid.as_ref().map_or(b.hit, |m| m.0);
            self.d.ease_like(k, &mut b.wind, &next);
        }
        // A harder blow is wound up further, and longer.
        b.wind = g.mix(&b.wind, 0.72 + 0.28 * force);
        let usual: f64 = b.long.iter().sum::<f64>() + 0.05;
        let pace = p.seconds.map_or(self.d.slow, |s| s / usual);
        let l = b.long.map(|x| x * pace);
        let t0 = self.now;
        let wound = t0 + l[0];
        let hit = wound + 0.05 * pace + l[1];
        let past = hit + l[2];
        let lag = |l: &Lag| { let k = pace; Lag { hips: l.hips * k, pelvis: l.pelvis * k, chest: l.chest * k, head: l.head * k, shoulder: l.shoulder * k, arm: l.arm.map(|x| x * k), wrist: l.wrist.map(|x| x * k) } };
        let lunge = b.lunge;
        self.key(wound, &b.wind, &lag(&WIND), Ease::Smooth);
        // Not still at the top of it: a little further, slower.
        let mut more = g.mix(&b.wind, 1.05);
        more.aim = b.wind.aim;
        self.key(wound + 0.05 * pace, &more, &lag(&WHIP), Ease::Smooth);
        if let Some((m, at)) = &b.mid { self.key(wound + 0.05 * pace + l[1] * at, m, &lag(&Lag { arm: [0.; 2], ..WHIP }), Ease::Smooth) }
        self.key(hit, &b.hit, &lag(&WHIP), Ease::Smooth);
        self.key(past, &b.past, &lag(&Lag { hips: -0.02, pelvis: -0.02, chest: 0., head: 0., shoulder: 0., arm: [0.02, 0.01], wrist: [0.04, 0.02] }), Ease::Smooth);
        let mut settled = b.past.mix(&g, 0.12);
        settled.aim = b.past.aim;
        self.now = past + 0.05 * pace;
        self.key(self.now, &settled, &TOGETHER, Ease::Smooth);
        // Its feet.
        let (lead, rear) = (self.side(0), self.side(1));
        let up = wound - t0;
        if foot {
            // Onto the leg that carries it, and the other goes by.
            if far > 0. { let o = 1 - kk; let s = to(self.spot[o]); self.step(o, t0, t0 + up * 0.72, s, 0.08) }
            let down = if far > 0. { to(self.spot[kk]) } else { self.spot[kk] };
            self.leg(kind, kk, down, [if far > 0. { t0 + up * (0.5 - 0.3 * far.min(1.) as f64) } else { t0 }, wound, hit, past], target, pace)
        } else {
            // A little ahead, the back foot comes up under it and the front one goes on with the blow; further, one after the other.
            let small = gone > 0. && far < 0.45;
            let first = if gone > 0. { [lead, rear] } else { [rear, lead] };
            if far > 0. && small { let s = to(self.spot[rear]); self.step(rear, t0, t0 + up * 0.85, s, 0.08) }
            else if far > 0. { for (i, kk) in first.into_iter().enumerate() { let s = to(self.spot[kk]); let a = t0 + up * 0.46 * i as f64; self.step(kk, a, a + up * 0.50, s, 0.09) } }
            if lunge > 0.03 || small && far > 0. {
                let s = if small { to(self.spot[lead]) } else { self.spot[lead] };
                let a = self.base.point(sub(self.base.own([s[0], s[1], 0.]), [0., lunge * self.d.leg, 0.]));
                self.step(lead, wound - 0.06 * pace, hit - 0.015 * pace, [a[0], a[1], s[2]], 0.07);
            }
            if b.drive {
                let yaw = self.spot[rear][2];
                self.plant(rear, wound);
                self.pivot(rear, hit + 0.02, yaw + (self.base.yaw - yaw) * 0.42, 24., Ease::Smooth);
                self.plant(rear, past);
            }
            if kind == "roundhouse" { self.plant(lead, t0) }
        }
        self.blows.push([wound, past]);
        let bone = if foot { self.d.legs[kk][2] } else { self.d.arms[kk].map_or(0, |a| a[2]) };
        self.event("hit", hit - 0.03, Some(0.03 + l[2] * 0.4), Some(bone));
        self.puff(t0, self.now, 0.25 + 0.2 * force);
        let back = l[3];
        self.after = Some(Box::new(move |s: &mut Show| s.recover(back, start.0, start.1, foot)));
        Ok(())
    }

    /// Breathes harder from here on, and gets over it in a while.
    pub fn puff(&mut self, from: f64, to: f64, much: f32) {
        let was = super::super::act::along(&self.breath, from, None)[0];
        self.breath.push((from.max(self.breath.last().map_or(0., |b| b.0 + 1e-3)), [was], Ease::Smooth));
        self.breath.push((to, [(was + much).min(1.)], Ease::Smooth));
        self.breath.push((to + 9. * self.d.slow, [0.], Ease::Smooth));
        self.breath.pop();
    }

    /// Back to its guard, a little past it and settled.
    fn recover(&mut self, long: f64, to: Base, home: [[f32; 3]; 2], foot: bool) {
        let t = self.now;
        let g = self.stance.set;
        let last = self.set;
        let mut over = last.mix(&g, 1.05);
        over.aim = g.aim;
        let mut half = last.mix(&g, 0.5);
        for k in 0..2 { half.arm[k][1] -= 5.; half.arm[k][2] = half.arm[k][2].min(0.8) }
        let off = |s: &Self, k: usize| (home[k][0] - s.spot[k][0]).hypot(home[k][1] - s.spot[k][1]) > 0.03 * s.d.leg;
        let both = off(self, 0) && off(self, 1);
        let long = if both { long.max(self.s(0.74)) } else { long };
        let was = self.base;
        self.base = Base { at: lerp(was.at, to.at, 0.5), yaw: was.yaw + (to.yaw - was.yaw) * 0.5 };
        self.key(t + long * 0.42, &half, &Lag { arm: [0.03, 0.04], wrist: [0.05, 0.05], ..EASILY }, Ease::Smooth);
        self.base = to;
        self.key(t + long * 0.8, &over, &EASILY, Ease::Smooth);
        self.key(t + long * 1.1, &g, &EASILY, Ease::Stop);
        // The one further from where it goes first.
        let first = { let on = |k: usize| self.base.own([self.spot[k][0] - home[k][0], self.spot[k][1] - home[k][1], 0.])[1]; usize::from(on(1) < on(0)) };
        for k in [first, 1 - first] {
            let to = home[k];
            let tipped = self.s.foot[k].last().is_some_and(|f| f.1[3] > 1.);
            if off(self, k) {
                let (a, b) = if !both { (0.18, 0.62) } else if k == first { (0.08, 0.46) } else { (0.44, 0.84) };
                self.step(k, t + long * a, t + long * b, to, 0.08);
            } else if tipped && !foot {
                self.plant(k, t + long * 0.15);
                self.pivot(k, t + long * 0.6, to[2], 0., Ease::Stop);
                self.spot[k] = to;
                self.s.step(k, t + long * 0.62, [to[0], to[1], 0., 0., 0., to[2], 0.], Ease::Stop);
            }
        }
        self.now = t + long * 1.1 + 0.02;
        if let Some(w) = self.blows.last_mut() { w[1] = self.now }
        self.close(self.now);
        for k in 0..2 { self.plant(k, self.now) }
    }

    /// What hits brought to the target at the moment it hits: the blade and the arm turned up or down to it, the
    /// knees and the back bent for what is low, and all of it as far ahead as that blow is best struck from. How
    /// far that is from where it stands.
    fn meet(&mut self, kk: usize, k: usize, b: &mut Blow, told: [f32; 5], target: V3, kind: &str) -> (V3, f32) {
        let from = self.edge(kk, kind);
        let (home, was, leg) = (self.base, b.hit, self.d.leg);
        let j = self.d.arms[kk].map_or(0, |a| a[2]);
        let way = self.way(target);
        // Where it hits when nothing is told.
        let mine = |s: &Self, set: &Set| -> (V3, V3) {
            let mut foot = [0, 1].map(|i| { let v = s.spot[i]; let d = sub(s.base.at, home.at); [v[0] + d[0], v[1] + d[1], 0., 0., 0., v[2], 0.] });
            let (lead, rear) = (s.side(0), s.side(1));
            let on = turn(s.base.q(), [0., -b.lunge * leg, 0.]);
            foot[lead][0] += on[0]; foot[lead][1] += on[1];
            if b.drive { foot[rear][3] = 24. }
            let mut own = s.own(set);
            own.hips[2] -= s.d.short(&own, &s.base, &foot, [0.; 2]) / leg;
            let hand = super::super::globals(&s.d.f.joints, &s.d.pose(&own, &s.base, &foot, 0.))[j];
            // The bone's own turn since rest, carrying the point.
            (hand.t, turn(super::super::math::norm(super::super::math::qmul(hand.r, inv(s.d.rest[j].r))), from))
        };
        let up = |s: &Self, set: &Set, to: V3| { let v = sub(to, s.d.shoulder(kk, &s.own(set), &s.base)); v[2].atan2(dot(v, way).max(0.1 * leg)) };
        let (hand, on) = mine(self, &was);
        let level = up(self, &was, add(hand, on));
        // It turns until that is where this blow comes, and looks at it all the same.
        let side = |p: V3| { let v = home.own(p); v[0].atan2((-v[1]).max(0.05 * leg)).to_degrees() };
        let yaw = (side(target) - side(add(hand, on))).clamp(-32., 32.);
        let yaw = if yaw.abs() < 3. { 0. } else { yaw };
        self.base.yaw += yaw;
        let look = if self.other { yaw } else { -yaw };
        for s in [&mut b.wind, &mut b.hit, &mut b.past].into_iter().chain(b.mid.as_mut().map(|m| &mut m.0)) { s.head[1] += look }
        let was = b.hit;
        // The arm's way and reach, how far ahead, and how far down: from how the blow is told, as little as brings it there.
        let first = [was.arm[k][0] / 60., was.arm[k][1] / 60., was.arm[k][2], 0., 0.];
        let put = |n: &Set, x: &[f32; 5]| {
            let mut n = *n;
            n.arm[k][0] = x[0] * 60.; n.arm[k][1] = x[1] * 60.; n.arm[k][2] = x[2];
            n.hips[2] = was.hips[2] - 0.15 * x[4]; n.chest[0] = was.chest[0] + 26. * x[4]; n.pelvis[0] = was.pelvis[0] + 9. * x[4];
            n
        };
        let there = Base { yaw: self.base.yaw, ..home };
        let mut best = (b.hit, f32::MAX, 0f32, 0f32);
        let (mut now, mut x) = (b.hit, first);
        // The wrist for the arm, then the arm for the wrist.
        for _ in 0..4 {
            self.base.at = add(home.at, mul(way, x[3] * leg));
            if told[4] > 0. {
                let tilt = (up(self, &now, target) - level) * if kind == "thrust" { 1. } else { 0.8 };
                let q = super::super::math::norm(super::super::math::qmul(axis([1., 0., 0.], -tilt), [told[0], told[1], told[2], told[3]]));
                now.aim[k] = [q[0], q[1], q[2], q[3], told[4]];
                self.d.ease_like(k, &mut now, &was);
            }
            let me = std::cell::RefCell::new(&mut *self);
            let miss = |x: &[f32; 5]| -> V3 {
                let s = &mut **me.borrow_mut();
                s.base = Base { at: add(there.at, mul(way, x[3] * leg)), ..there };
                let (hand, on) = mine(s, &put(&now, x));
                sub(target, add(hand, on))
            };
            x = least(x, &[-1.6, -1.35, 0.36, -0.75, 0.], &[1.7, 1.35, 0.985, 1.5, 1.], |x, out| {
                let off = miss(x);
                out.extend(off.map(|v| v * 12. / leg));
                out.extend([(x[0] - first[0]) * 0.10, (x[1] - first[1]) * 0.12, (x[2] - first[2]) * 0.5, x[3] * 0.02, x[4] * 0.30]);
            });
            let off = len(miss(&x));
            now = put(&now, &x);
            if off < best.1 { best = (now, off, x[3] * leg, x[4]) }
            if off < 0.012 * self.d.size { break }
        }
        self.base = home;
        let (hit, off, far, dip) = best;
        if off > 0.03 * self.d.size {
            let fix = if target[2] - home.at[2] > 2.15 * leg { "it is too high for that" } else if far > 1.4 * leg { "put it nearer, or step() to it first" } else { "put it where this can reach, or strike another way" };
            self.notes.push(format!("strike(\"{kind}\") stays {:.0} cm short of `at`: {fix}", off * 100.));
        }
        b.hit = hit;
        // What comes before and after goes with it.
        b.past.hips[2] -= 0.15 * dip; b.past.chest[0] += 26. * dip; b.past.pelvis[0] += 9. * dip;
        for i in 0..2 { b.past.arm[k][i] += (b.hit.arm[k][i] - was.arm[k][i]) * 0.6; if let Some((m, _)) = &mut b.mid { m.arm[k][i] += (b.hit.arm[k][i] - was.arm[k][i]) * 0.5 } }
        (mul(way, far), yaw)
    }

    /// Level to a place, or straight ahead when that is under it.
    fn way(&self, target: V3) -> V3 {
        let v = sub(target, self.base.at);
        if v[0].hypot(v[1]) > 0.2 * self.d.leg { unit([v[0], v[1], 0.]) } else { turn(self.base.q(), [0., -1., 0.]) }
    }

    /// How far a kick has to come nearer, or stay off.
    fn near(&mut self, kk: usize, b: &Blow, target: V3, kind: &str) -> V3 {
        let leg = self.d.leg;
        let hip = self.base.point([b.hit.hips[0] * leg, b.hit.hips[1] * leg, 0.]);
        let way = self.way(target);
        let _ = kk;
        let up = target[2] - self.base.at[2] - leg * (1. + b.hit.hips[2]);
        let (long, high) = match kind { "knee" => (0.50, 0.20), "roundhouse" => (0.96, 0.80), _ => (0.98, 0.72) };
        if up > (high + 0.12) * leg { self.notes.push(format!("strike(\"{kind}\") stays {:.0} cm short of `at`: it is too high for that", (up - high * leg) * 100.)) }
        let up = up.clamp(-0.8 * leg, high * leg);
        let want = ((long * leg).powi(2) - up * up).max(0.04 * leg * leg).sqrt();
        mul(way, (dot(sub(target, hip), way) - want).clamp(-0.75 * leg, 1.5 * leg))
    }

    /// The leg that kicks: knee first, then out, back the way it came, and down.
    fn leg(&mut self, kind: &str, kk: usize, down: [f32; 3], t: [f64; 4], target: Option<V3>, pace: f64) {
        let d_leg = self.d.leg;
        let ankle = self.d.rest[self.d.legs[kk][2]].t[2];
        let sg = SIGN[kk];
        let at = |b: &Base, out: f32, ahead: f32, up: f32| b.point([out * d_leg * sg, -ahead * d_leg, ankle + up * d_leg]);
        let b = self.base;
        let yaw = b.yaw;
        let aim = target.map(|p| { let q = self.d.leg * 0.04; let v = self.base.own(p); self.base.point([v[0], v[1] + q, (v[2] - self.base.at[2]).min(d_leg * if kind == "roundhouse" { 1.78 } else { 1.70 })]) });
        let s = self.spot[kk];
        self.plant(kk, t[0] + 0.02 * pace);
        // The heel comes up as the weight goes over the other.
        self.s.step(kk, t[0] + 0.10 * pace, [s[0], s[1], 0., 30., 0., s[2], 0.], Ease::Smooth);
        // Stepping in, it goes by close to the one that stands.
        if (s[0] - down[0]).hypot(s[1] - down[1]) > 0.08 * d_leg {
            let m = lerp([s[0], s[1], 0.], [down[0], down[1], 0.], 0.06);
            let v = self.d.air(kk, [m[0], m[1], ankle + 0.25 * d_leg], 34., s[2] + (yaw - s[2]) * 0.3, 0.7);
            self.s.step(kk, t[0] + 0.10 * pace + (t[1] - t[0]) * 0.34, v, Ease::Smooth);
        }
        let s = down;
        self.spot[kk] = down;
        let (cham, out, back) = match kind {
            "knee" => ((0.08, 0.10, 0.30), (0.05, 0.30, 0.50), (0.08, 0.06, 0.34)),
            "roundhouse" => ((0.42, 0.02, 0.46), (0.0, 0.86, 0.86), (-0.02, 0.36, 0.60)),
            _ => ((0.08, 0.24, 0.52), (0.0, 1.02, 0.90), (0.06, 0.30, 0.52)),
        };
        let p = at(&b, cham.0, cham.1, cham.2);
        let v = self.d.air(kk, p, if kind == "kick" { -12. } else { 26. }, yaw + if kind == "roundhouse" { -40. * -sg } else { 0. }, 1.);
        self.s.step(kk, t[1] + 0.02 * pace, v, Ease::Smooth);
        if kind == "roundhouse" {
            let v = self.d.air(kk, at(&b, 0.40, 0.55, 0.72), 30., yaw + 30. * sg, 1.);
            self.s.step(kk, t[1] + (t[2] - t[1]) * 0.55, v, Ease::Smooth);
        }
        let p = aim.filter(|_| kind != "knee").unwrap_or_else(|| at(&b, out.0, out.1, out.2));
        let toe = match kind { "kick" => -14., "roundhouse" => 32., _ => 34. };
        let v = self.d.air(kk, p, toe, yaw, 1.);
        self.s.step(kk, t[2], v, Ease::Smooth);
        let p = if kind == "roundhouse" { at(&b, -0.22, 0.70, 0.74) } else { add(p, mul(sub(at(&b, back.0, back.1, back.2), p), 0.12)) };
        let v = self.d.air(kk, p, toe, yaw, 1.);
        self.s.step(kk, t[3], v, Ease::Smooth);
        let u = |x: f64| t[3] + x * pace;
        let v = self.d.air(kk, at(&b, back.0, back.1, back.2), 20., yaw, 1.);
        self.s.step(kk, u(0.16), v, Ease::Smooth);
        let q = lerp(at(&b, back.0, 0., 0.10), [s[0], s[1], ankle + 0.12 * d_leg], 0.96);
        let v = self.d.air(kk, q, 14., s[2], 0.3);
        self.s.step(kk, u(0.34), v, Ease::Smooth);
        self.s.step(kk, u(0.45), [s[0], s[1], 0., 16., 0., s[2], 0.], Ease::Smooth);
        self.s.step(kk, u(0.53), [s[0], s[1], 0., 0., 0., s[2], 0.], Ease::Stop);
        // The other turns under it.
        let o = 1 - kk;
        let was = self.spot[o];
        let turned = if kind == "roundhouse" { 62. } else { 14. } * SIGN[o];
        self.plant(o, t[1] - 0.06 * pace);
        self.pivot(o, t[2], was[2] + turned, if kind == "roundhouse" { 16. } else { 7. }, Ease::Smooth);
        self.plant(o, t[3]);
        self.pivot(o, u(0.34), was[2], 0., Ease::Stop);
        self.spot[o] = was;
        self.s.step(o, u(0.36), [was[0], was[1], 0., 0., 0., was[2], 0.], Ease::Stop);
    }

    pub fn block(&mut self, p: &Play) {
        let g = self.stance.set;
        let armed = self.d.armed(self.side(1));
        let kind = match p.kind.as_str() { "" if self.stance.name == "shield" => "shield", "" if armed => "high", "" => "arms", k if !armed && k != "shield" => { let _ = k; "arms" } k => k };
        let mut b = g;
        b.hips = [g.hips[0], g.hips[1] + 0.03, g.hips[2] - 0.05];
        b.chest[0] += 5.;
        match kind {
            "high" => { b.shoulder[1] = [12., 6.]; b.arm[1] = [30., 34., 0.66, 40.]; b.aim(1, [0.96, -0.24, 0.10], [0., -0.4, 0.92]); b.head[0] += 6.; b.arm[0] = [-4., -2., 0.62, 14.]; b.chest[2] -= 4. }
            "right" => { b.arm[1] = [30., -14., 0.72, 26.]; b.aim(1, [0.10, -0.30, 0.95], [-0.92, -0.38, 0.]); b.chest[1] -= 14.; b.arm[0] = [6., -14., 0.6, 14.] }
            "left" => { b.arm[1] = [-34., -14., 0.62, 30.]; b.aim(1, [-0.06, -0.30, 0.95], [0.92, -0.38, 0.]); b.chest[1] += 18.; b.arm[0] = [60., -36., 0.6, 18.] }
            "low" => { b.hips[2] -= 0.07; b.arm[1] = [22., -34., 0.72, 40.]; b.aim(1, [0.34, -0.42, -0.84], [-0.5, -0.86, 0.1]); b.chest[0] += 8. }
            "shield" => { b.hips[2] -= 0.04; b.shoulder[0] = [12., 10.]; b.arm[0] = [-4., 12., 0.50, 58.]; b.wrist[0] = [0., 0., 44.]; b.head[0] += 10.; b.chest[0] += 5. }
            _ => { b.shoulder = [[12., 8.]; 2]; b.arm = [[-6., 30., 0.40, 4.], [-10., 30., 0.40, 4.]]; b.wrist = [[-6., 0., -20.]; 2]; b.head[0] += 14.; b.chest[0] += 7. }
        }
        for k in 0..2 { self.d.ease(k, &mut b) }
        let pace = self.d.slow * p.seconds.map_or(1., |s| s / self.d.slow / 0.85).max(0.2);
        let t = self.now;
        // It gives a little the other way before it goes up.
        let mut pre = g.before(&b, 0.10);
        pre.aim = g.aim;
        self.key(t + 0.07 * pace, &pre, &TOGETHER, Ease::Smooth);
        self.key(t + 0.24 * pace, &b, &Lag { hips: -0.05, pelvis: -0.04, chest: -0.02, ..TOGETHER }, Ease::Smooth);
        let struck = t + 0.33 * pace;
        self.event("block", struck, Some(0.12), self.d.arms[self.side(usize::from(kind != "shield"))].map(|a| a[2]));
        // It is struck: all of it gives, and holds.
        let f = p.power.clamp(0., 2.) as f32;
        let mut hit = b;
        hit.hips[1] += 0.045 * f; hit.hips[2] -= 0.03 * f; hit.chest[0] -= 5. * f; hit.head[0] += 4. * f;
        for k in 0..2 { hit.arm[k][2] *= 1. - 0.10 * f; hit.arm[k][1] -= 4. * f }
        self.key(struck, &b, &TOGETHER, Ease::Smooth);
        self.key(struck + 0.07 * pace, &hit, &Lag { hips: 0.04, pelvis: 0.03, chest: 0.01, head: 0.03, shoulder: 0., arm: [0.; 2], wrist: [0.01; 2] }, Ease::Smooth);
        self.key(struck + 0.24 * pace, &hit.mix(&b, 0.8), &TOGETHER, Ease::Smooth);
        let held = struck + 0.24 * pace + p.hold;
        if p.hold > 0.05 { self.key(held, &b, &TOGETHER, Ease::Smooth) }
        let mut over = b.mix(&g, 1.05);
        over.aim = g.aim;
        self.key(held + 0.26 * pace, &over, &EASILY, Ease::Smooth);
        self.now = held + 0.42 * pace;
        self.key(self.now, &g, &EASILY, Ease::Stop);
        self.blows.push([t, self.now]);
        self.puff(t, self.now, 0.15);
    }

    /// Out of the way: a hop, a step, a roll, down under it, or the head aside.
    pub fn dodge(&mut self, p: &Play) {
        let kind = if p.kind.is_empty() { "hop" } else { p.kind.as_str() };
        if kind == "roll" { return self.tumble(p) }
        let g = self.stance.set;
        let t = self.now;
        let way = p.way.unwrap_or(match kind { "slip" => 90., _ => 180. }) as f32;
        let u = turn(axis([0., 0., 1.], way.to_radians()), [0., -1., 0.]);
        // Told for its own right hand: the way is the world's.
        let m = if self.other { -1. } else { 1. };
        let (side, ahead) = (u[0] * m, -u[1]);
        if kind == "duck" || kind == "slip" {
            let pace = p.seconds.map_or(self.d.slow, |s| s / 0.8);
            let mut b = g;
            if kind == "duck" { b.hips = [g.hips[0], g.hips[1] + 0.09, -0.40]; b.pelvis[0] += 22.; b.chest[0] += 22.; b.head[0] = 2.; for a in &mut b.arm { a[1] += 8. } }
            else { b.hips = [g.hips[0] + 0.07 * side, g.hips[1] - 0.05 * ahead, g.hips[2] - 0.07]; b.pelvis[2] += 7. * side; b.pelvis[0] += 8. * ahead; b.chest[2] += 17. * side; b.chest[0] += 16. * ahead; b.chest[1] += 12. * side; b.head[2] = 8. * side; }
            self.key(t + 0.06 * pace, &g.before(&b, 0.08), &TOGETHER, Ease::Smooth);
            self.key(t + 0.24 * pace, &b, &Lag { hips: -0.05, pelvis: -0.03, head: 0.01, ..TOGETHER }, Ease::Smooth);
            self.key(t + 0.36 * pace + p.hold, &g.mix(&b, 0.96), &TOGETHER, Ease::Smooth);
            self.key(t + 0.66 * pace + p.hold, &b.mix(&g, 1.05), &EASILY, Ease::Smooth);
            self.now = t + 0.82 * pace + p.hold;
            self.key(self.now, &g, &EASILY, Ease::Stop);
            self.event("safe", t + 0.16 * pace, Some(0.24 * pace + p.hold), None);
            self.puff(t, self.now, 0.15);
            return;
        }
        let hop = kind == "hop";
        let far = p.far.map_or(if hop { 1.0 } else { 0.55 }, |f| f as f32 / self.d.leg).clamp(0.05, 1.7);
        let pace = p.seconds.map_or(self.d.slow, |s| s / if hop { 0.80 } else { 0.72 });
        let at = |x: f64| t + x * pace;
        // Down and the other way, then off.
        let mut w = g;
        w.hips = [g.hips[0] - 0.05 * side, g.hips[1] + 0.05 * ahead, g.hips[2] - if hop { 0.13 } else { 0.05 }];
        w.chest[0] += 7. - 5. * ahead;
        w.pelvis[2] -= 4. * side;
        self.key(at(0.13), &w, &Lag { chest: 0.02, ..TOGETHER }, Ease::Smooth);
        let from = self.base;
        let to = add(self.base.at, turn(self.base.q(), mul(u, far * self.d.leg)));
        let mut air = g;
        air.hips[2] = if hop { -0.02 } else { g.hips[2] - 0.01 };
        air.pelvis[0] += 9. * ahead; air.pelvis[2] += 6. * side; air.chest[2] += 5. * side; air.chest[0] += 6.;
        for k in 0..2 { air.arm[k][0] += 14.; air.arm[k][1] += 16.; air.shoulder[k][0] += 5. }
        self.base.at = lerp(from.at, to, 0.56);
        self.key(at(if hop { 0.30 } else { 0.32 }), &air, &Lag { hips: 0., pelvis: -0.02, chest: 0., head: 0., shoulder: 0., arm: [0.01, 0.02], wrist: [0.04; 2] }, Ease::Smooth);
        self.base.at = lerp(from.at, to, 1.03);
        let mut land = g;
        land.hips = [g.hips[0] + 0.03 * side, g.hips[1] - 0.04 * ahead, g.hips[2] - if hop { 0.13 } else { 0.04 }];
        land.chest[0] += 9.; land.pelvis[0] += 5.; land.chest[2] -= 3. * side;
        for k in 0..2 { land.arm[k][1] -= 6. }
        self.key(at(if hop { 0.47 } else { 0.50 }), &land, &Lag { hips: 0., pelvis: 0., chest: 0.03, head: 0.03, shoulder: 0.03, arm: [0.05, 0.06], wrist: [0.08; 2] }, Ease::Smooth);
        // The foot on the side it goes to is first.
        let st = self.stance.feet;
        let spots = { self.base.at = to; [0, 1].map(|k| self.stood(self.side(k), st[k])) };
        let along_ = |k: usize| dot(sub([self.spot[self.side(k)][0], self.spot[self.side(k)][1], 0.], from.at), turn(from.q(), u));
        let first = usize::from(along_(1) > along_(0));
        for (i, k) in [first, 1 - first].into_iter().enumerate() {
            let kk = self.side(k);
            let (a, z) = if hop { [(0.14, 0.38), (0.20, 0.45)][i] } else { [(0.10, 0.34), (0.32, 0.56)][i] };
            self.step(kk, at(a), at(z), spots[k], if hop { 0.075 } else { 0.06 });
        }
        self.key(at(0.70), &land.mix(&g, 1.04), &EASILY, Ease::Smooth);
        self.now = at(0.86);
        self.key(self.now, &g, &EASILY, Ease::Stop);
        self.event("safe", at(0.12), Some(0.28 * pace), None);
        for k in 0..2 { self.plant(k, self.now) }
        self.puff(t, self.now, if hop { 0.25 } else { 0.05 });
    }

    /// Over the shoulders and up again.
    fn tumble(&mut self, p: &Play) {
        let g = self.stance.set;
        let t = self.now;
        let way = p.way.unwrap_or(0.) as f32;
        let leg = self.d.leg;
        let far = p.far.map_or(2.1, |f| f as f32 / leg).clamp(1.2, 4.);
        let pace = p.seconds.map_or(1.16 * self.d.slow, |s| s / 1.35);
        let at = |x: f64| t + x * pace;
        let back = way.abs() > 120.;
        // It rolls the way it goes: turned to it first, but for a roll back.
        let turned = if back { way - 180. * way.signum() } else { way };
        let home = self.base.yaw;
        self.base.yaw += turned;
        let u = turn(self.base.q(), [0., if back { 1. } else { -1. }, 0.]);
        let from = self.base.at;
        let hip = |x: f32| add(from, mul(u, far * leg * x));
        let round = if back { -1. } else { 1. };
        // Down into it.
        let mut w = g;
        w.hips = [0., 0.05, -0.20]; w.pelvis = [22., 0., 0.]; w.chest = [18., 0., 0.]; w.head = [6., 0., 0.];
        w.arm = [[16., -44., 0.62, 10.]; 2]; w.aim = g.aim;
        self.key(at(0.16), &w, &TOGETHER, Ease::Smooth);
        let ball = |lean: f32, chest: f32, z: f32| { let mut s = g; s.hips = [0., 0., z]; s.pelvis = [lean, 0., 0.]; s.chest = [chest, 0., 0.]; s.head = [48., 0., 0.]; s.shoulder = [[2., 14.]; 2]; s.arm = [[-10., -44., 0.60, 12.]; 2]; s.wrist = [[0.; 3]; 2]; for a in &mut s.aim { a[4] = 0. } s };
        let low = -1. + 0.40;
        self.base.at = hip(if back { 0.20 } else { 0.24 });
        let mut dive = ball(if back { -14. } else { 62. }, if back { 44. } else { 36. }, if back { low + 0.12 } else { -0.38 });
        dive.arm = if back { [[10., -20., 0.6, 10.]; 2] } else { [[12., -46., 0.86, 14.]; 2] };
        dive.head = [if back { 20. } else { 40. }, 0., 0.];
        self.key(at(0.34), &dive, &TOGETHER, Ease::Smooth);
        let (a, z) = (0.34, 0.92);
        let n = 14;
        self.s.tumble.push((at(a), [0.], Ease::Linear));
        let base_lean = dive.pelvis[0];
        let end_lean = if back { -20. } else { 34. };
        for i in 1..=n {
            let x = i as f64 / n as f64;
            let e = (x + quick(x as f32) as f64) / 2.;
            self.s.tumble.push((at(a + (z - a) * x), [round * 360. * e as f32], Ease::Linear));
        }
        for x in [0.3f32, 0.6, 1.] {
            self.base.at = hip(0.24 + 0.68 * x);
            let mut b = ball(base_lean + (end_lean - base_lean) * x, if x < 1. { 62. } else { 36. }, low + 0.02);
            if x == 1. { b.head = [10., 0., 0.]; b.arm = [[14., -36., 0.7, 10.]; 2]; }
            self.key(at(a + (z - a) * x as f64), &b, &TOGETHER, Ease::Smooth);
        }
        // Legs drawn in, turning with it.
        let yaw = self.base.yaw;
        for k in 0..2 {
            let sg = SIGN[k];
            let kk = k;
            self.plant(kk, at(0.20));
            let s = self.spot[kk];
            self.s.step(kk, at(0.36), [s[0], s[1], 0., if back { 0. } else { 46. }, 0., s[2], 0.], Ease::Smooth);
            for i in 2..=11 {
                let x = i as f64 / n as f64;
                let e = ((x + quick(x as f32) as f64) / 2.) as f32;
                let th = round * 360. * e + base_lean + (end_lean - base_lean) * x as f32;
                let tuck = (x as f32 * std::f32::consts::PI).sin();
                let v = [self.d.half * 0.95 * sg, -(0.16 + 0.24 * tuck) * leg, -(0.60 - 0.16 * tuck) * leg];
                let h = add(hip(0.24 + 0.68 * x as f32), [0., 0., 0.40 * leg]);
                let q = super::super::math::qmul(self.base.q(), axis([1., 0., 0.], th.to_radians()));
                let p = add(h, turn(q, v));
                let free = quick((x as f32 - 0.08) / 0.30);
                let mut v = self.d.air(kk, p, 24., yaw, 1.);
                v[3] = 24. + if back { 0. } else { 22. * (1. - free) };
                v[6] = free;
                self.s.step(kk, at(a + (z - a) * x), v, Ease::Smooth);
            }
        }
        self.base.at = hip(1.);
        let st = self.stance.feet;
        for (i, k) in [1usize, 0].into_iter().enumerate() {
            let kk = self.side(k);
            let v = self.stood(kk, st[k]);
            self.s.step(kk, at(0.90 + 0.05 * i as f64), [v[0], v[1], 0., 16., 0., v[2], 0.], Ease::Smooth);
            self.s.step(kk, at(0.97 + 0.05 * i as f64), [v[0], v[1], 0., 0., 0., v[2], 0.], Ease::Stop);
            self.spot[kk] = v;
            self.event("footstep", at(0.90 + 0.05 * i as f64), None, Some(self.d.legs[kk][2]));
        }
        let mut up = g.mix(&w, 0.6);
        up.aim = g.aim;
        self.key(at(1.06), &up, &TOGETHER, Ease::Smooth);
        self.lying.extend([(at(0.28), [0.], Ease::Smooth), (at(0.46), [1.], Ease::Linear), (at(0.80), [1.], Ease::Smooth), (at(0.93), [0.], Ease::Smooth)]);
        self.drift.extend([(at(0.05), [0.], Ease::Hold), (at(1.1), [0.], Ease::Smooth), (at(1.3), [1.], Ease::Smooth)]);
        self.now = at(1.36);
        self.key(self.now, &g, &EASILY, Ease::Stop);
        self.tossed.push([at(0.28), at(1.04)]);
        self.event("safe", at(0.30), Some(0.55 * pace), None);
        self.puff(t, self.now, 0.35);
        if turned.abs() > 12. && p.count > 1 { let l = self.s(0.5); self.face(home, l) }
        for k in 0..2 { self.plant(k, self.now) }
    }

    /// How a body is in the air at the top of a leap.
    /// Its right hand keeps to its own place: it is up, or something long is in it.
    fn armed(&self) -> bool { self.stance.aims[1] || self.d.hands[self.side(1)].long.is_some_and(|l| l[0].max(l[1]) > 0.25 * self.d.size) }

    fn aloft(&self) -> Set {
        let g = self.stance.set;
        let mut a = g;
        a.hips = [0., 0., 0.];
        a.pelvis = [6., 0., 0.]; a.chest = [2., 4., 0.]; a.head = [4., 0., 0.];
        a.shoulder = [[8., 2.], [8., 2.]];
        if !self.armed() { a.arm = [[52., 6., 0.80, 22.], [58., -4., 0.78, 26.]]; a.wrist = [[-8., 0., 20.]; 2] } else { a.arm[0] = [56., 2., 0.80, 22.]; a.arm[1][0] += 20.; a.arm[1][1] += 26. }
        a
    }

    /// Up off both feet and down again, as long as the ground's pull makes it.
    pub fn jump(&mut self, p: &Play) {
        let g = self.stance.set;
        let t = self.now;
        let leg = self.d.leg;
        let high = p.high.unwrap_or(0.42 * self.d.size as f64).clamp(0.02, 40.);
        let pull = 9.81f64;
        let v = (2. * pull * high).sqrt();
        let air = 2. * v / pull;
        let far = p.far.unwrap_or(0.) as f32;
        let u = turn(self.base.q(), turn(axis([0., 0., 1.], (p.way.unwrap_or(0.) as f32).to_radians()), [0., -1., 0.]));
        let ahead = far / leg;
        let pace = self.d.slow;
        let deep = (0.20 + 0.12 * (high as f32 / leg)).min(0.36);
        let (part, whole) = (p.kind.as_str(), p.kind.is_empty());
        let mut off = t;
        let ankle = [0, 1].map(|k| self.d.rest[self.d.legs[k][2]].t[2]);
        if whole || part == "start" {
            // Down, arms back; then all of it straight, heels last.
            let mut w = g;
            w.hips = [0., 0.05, -deep]; w.pelvis = [22. + 8. * ahead.min(1.), 0., 0.]; w.chest = [20., 0., 0.]; w.head = [-2., 0., 0.];
            // A blade that hangs from a hand is kept down.
            let still = self.armed();
            if !still { w.arm[1] = [146., -46., 0.92, 4.] } else { w.arm[1][1] -= 8. }
            w.arm[0] = [146., -46., 0.92, 4.];
            w.shoulder = [[-2., -6.]; 2];
            self.key(t + 0.30 * pace, &w, &Lag { hips: 0., pelvis: -0.02, chest: 0., head: 0., shoulder: 0.02, arm: [0.03, 0.04], wrist: [0.07; 2] }, Ease::Smooth);
            off = t + 0.50 * pace;
            let mut o = g;
            o.hips = [0., -0.04 - 0.10 * ahead.min(1.), 0.075]; o.pelvis = [2. + 8. * ahead.min(1.), 0., 0.]; o.chest = [-6., 0., 0.]; o.head = [-4., 0., 0.]; o.shoulder = [[12., 6.]; 2];
            if !still { o.arm[1] = [18., 34., 0.88, 14.] } else { o.arm[1][1] += 34.; o.arm[1][2] = 0.8 }
            o.arm[0] = [18., 34., 0.88, 14.];
            self.key(off, &o, &Lag { hips: 0., pelvis: -0.01, chest: -0.01, head: 0., shoulder: 0., arm: [-0.02, -0.01], wrist: [0.02; 2] }, Ease::Smooth);
            for k in 0..2 {
                let s = self.spot[k];
                self.plant(k, t + 0.33 * pace);
                self.s.step(k, off, [s[0], s[1], 0., 56., 0.15, s[2], 0.], Ease::Smooth);
            }
            self.event("takeoff", off, None, None);
        }
        if part == "land" { for k in 0..2 { self.s.foot[k].clear() } }
        if part == "loop" { for k in 0..2 { self.s.foot[k].clear() } }
        let from = self.base.at;
        let stand = self.d.mid[2];
        let top = self.aloft();
        // In the air: what the body's weight does, whatever its limbs do.
        let (x0, x1) = match part { "start" => (0., 0.5), "land" => (0.86, 1.), "loop" => (0.5, 0.5), _ => (0., 1.) };
        let span = air * (x1 - x0);
        if part == "loop" {
            let long = p.seconds.unwrap_or(0.8 * pace);
            self.key(t, &top, &TOGETHER, Ease::Stop);
            for k in 0..2 { for (x, y) in [(0., 0.), (0.5, 1.), (1., 0.)] { let v = self.hung(k, from, 0., 0.10 + 0.03 * y * [1., -1.][k], ankle[k], stand); self.s.step(k, t + long * x, v, Ease::Smooth) } }
            self.now = t + long;
            self.tossed.push([t, self.now + 1.]);
            self.key(self.now, &top, &TOGETHER, Ease::Stop);
            return;
        }
        let n = ((span / 0.06).ceil() as usize).clamp(2, 60);
        let in_place = !whole;
        let t1 = if part == "land" { t } else { off };
        for i in 1..=n {
            let x = x0 + (x1 - x0) * i as f64 / n as f64;
            let s = x * air;
            let z = if in_place { 0. } else { (v * s - pull * s * s / 2.) as f32 };
            let e = quick((x / 0.28).min(1.) as f32) * quick(((1. - x) / 0.30).min(1.) as f32);
            let mut b = top;
            // Straight as it leaves and as it comes down.
            b.pelvis[0] = 3. + 5. * e;
            b.hips = [0., 0., 0.05 * (1. - e) + z / leg - 0.02 * e];
            if x > 0.7 { let d = quick(((x - 0.7) / 0.3) as f32); b.chest[0] += 5. * d; for k in 0..2 { b.arm[k][1] -= 14. * d } }
            self.base.at = add(from, mul(u, far * x as f32));
            let tt = t1 + s - x0 * air;
            if i == 1 && part == "land" { self.key(t, &b, &TOGETHER, Ease::Smooth) }
            self.key(tt, &b, &TOGETHER, Ease::Smooth);
            for k in 0..2 {
                // Hung under it, drawn up a little at the top.
                let tuck = 0.02 + (0.10 + 0.05 * (high as f32 / leg).min(1.5)) * e + 0.03 * e * [1., -1.][k];
                if i < n || part == "start" { let v = self.hung(k, self.base.at, z + self.d.leg * b.hips[2] - z, tuck, ankle[k], stand); let mut v = v; v[2] += z; if part != "land" && i < 4 { let x = [0.25, 0.6, 0.9][i - 1]; v[6] *= x; v[4] = 0.15 + (v[4] - 0.15) * x } self.s.step(k, tt, v, Ease::Smooth) }
            }
        }
        // One of its parts stays where it is, for a game that moves the body: its feet are nowhere meanwhile.
        if in_place { self.tossed.push(if part == "start" { [t + 0.33 * pace, 1e6] } else { [t, t1 + span + 0.07 * pace] }) }
        if part == "start" { self.now = off + span; self.event("air", self.now, None, None); return }
        let down = t1 + span;
        self.base.at = add(from, mul(u, far));
        for k in 0..2 {
            let late = 0.012 * k as f64;
            let v = if part == "land" { self.stood(k, self.stance.feet[if self.other { 1 - k } else { k }]) } else { let s = self.spot[k]; let m = mul(u, far); [s[0] + m[0], s[1] + m[1], s[2]] };
            self.spot[k] = v;
            self.s.step(k, down + late, [v[0], v[1], 0., 20., 0., v[2], 0.], Ease::Smooth);
            self.s.step(k, down + late + 0.06 * pace, [v[0], v[1], 0., 0., 0., v[2], 0.], Ease::Stop);
        }
        self.event("land", down, None, None);
        for k in 0..2 { self.event("footstep", down, None, Some(self.d.legs[k][2])) }
        // What it fell is taken up by legs and back.
        let mut l = g;
        l.hips = [0., 0.04, -(deep * 0.9 + 0.03)]; l.pelvis = [20., 0., 0.]; l.chest = [18., 0., 0.]; l.head = [2., 0., 0.];
        l.arm[0] = [34., -48., 0.86, 14.]; if !self.stance.aims[1] { l.arm[1] = [38., -50., 0.86, 14.] } else { l.arm[1][1] -= 10. }
        self.key(down + 0.17 * pace, &l, &Lag { hips: 0., pelvis: 0.02, chest: 0.03, head: 0.05, shoulder: 0.03, arm: [0.03, 0.04], wrist: [0.07; 2] }, Ease::Smooth);
        self.key(down + 0.46 * pace, &l.mix(&g, 1.05), &EASILY, Ease::Smooth);
        self.now = down + 0.66 * pace;
        self.key(self.now, &g, &EASILY, Ease::Stop);
        for k in 0..2 { self.plant(k, self.now) }
        self.puff(t, self.now, 0.2);
        if part.is_empty() && far.abs() < 1e-3 { return }
        // Its feet where the stance has them, if it is to stand on.
        let _ = lerp;
    }

    /// A foot hanging under hips that are `up` over standing, the leg drawn in by a share of its length.
    fn hung(&self, k: usize, at: V3, up: f32, tuck: f32, ankle: f32, stand: f32) -> Foot {
        let b = Base { at, yaw: self.base.yaw };
        let long = self.d.leg * (0.985 - tuck);
        let p = b.point([self.d.half * 1.05 * SIGN[k], 0.08 * self.d.leg * if k == 0 { -1. } else { 0.9 } * tuck * 6., 0.]);
        let z = (stand + up - long).max(ankle);
        self.d.air(k, [p[0], p[1], z], 38., b.yaw + 5. * SIGN[k], 0.55)
    }

    /// Struck: the part that is hit goes first, the head whips after it, the feet catch up. `way`: where the blow comes from.
    pub fn hurt(&mut self, p: &Play) {
        let g = self.stance.set;
        let t = self.now;
        let f = p.power.clamp(0.2, 3.) as f32;
        let way = p.way.unwrap_or(0.) as f32;
        let m = if self.other { -1. } else { 1. };
        let u = turn(axis([0., 0., 1.], way.to_radians()), [0., 1., 0.]);
        // The way it is thrown: to its left, and ahead.
        let (side, ahead) = (u[0] * m, -u[1]);
        let much = f.min(1.45);
        let pace = p.seconds.map_or(self.d.slow, |s| s / (0.75 + 0.25 * f as f64));
        let at = |x: f64| t + x * pace;
        let head = p.kind == "head";
        let mut a = g;
        a.hips = [g.hips[0] + 0.03 * side * much, g.hips[1] - 0.03 * ahead * much, g.hips[2] - 0.02 * much];
        a.pelvis[0] += 7. * ahead * much; a.pelvis[2] += 6. * side * much;
        a.chest[0] += if head { 9. } else { 25. } * ahead * much; a.chest[2] += if head { 8. } else { 20. } * side * much; a.chest[1] += 13. * much * if way == 0. { 1. } else { -side };
        a.head = if head { [34. * ahead * much, 24. * much, 20. * side * much] } else { [-13. * ahead * much, 0., -9. * side * much] };
        for k in 0..2 { a.shoulder[k][0] += 9. * much; if !self.stance.aims[k] || k == 0 { a.arm[k] = [g.arm[k][0] + 16. * much, g.arm[k][1] + 24. * much, (g.arm[k][2] * 0.9).max(0.55), 18.] } else { a.arm[k][1] -= 8. * much; a.arm[k][0] += 18. * much } }
        self.key(at(0.), &g, &TOGETHER, Ease::Smooth);
        self.key(at(0.125), &a, &Lag { hips: 0.05, pelvis: 0.03, chest: 0., head: if head { -0.03 } else { 0.0 }, shoulder: 0.01, arm: [0.05, 0.06], wrist: [0.09; 2] }, Ease::Smooth);
        self.event("hurt", t, None, None);
        let mut b = a;
        b.head = [16. * ahead * much, a.head[1] * 0.4, 13. * side * much];
        b.chest[0] = g.chest[0] + 10. * ahead * much; b.chest[2] = g.chest[2] + 8. * side * much; b.hips[2] -= 0.04 * much;
        // Thrown off its feet's place it steps after itself.
        let steps = if f < 0.7 { 0 } else if f < 1.7 { 1 } else { 2 };
        let far = p.far.map_or(0.30 * f, |x| x as f32 / self.d.leg) * if steps == 0 { 0. } else { 1. };
        let from = self.base.at;
        let to = add(from, mul(turn(self.base.q(), u), far * self.d.leg));
        self.base.at = lerp(from, to, if steps == 0 { 0. } else { 0.55 });
        self.key(at(0.26), &b, &Lag { hips: 0., pelvis: 0.02, chest: 0.02, head: 0.05, shoulder: 0.03, arm: [0.08, 0.09], wrist: [0.12; 2] }, Ease::Smooth);
        self.base.at = to;
        let mut end = 0.60;
        if steps > 0 {
            let st = self.stance.feet;
            let spots = [0, 1].map(|k| self.stood(self.side(k), st[k]));
            let along_ = |k: usize| { let s = self.spot[self.side(k)]; dot(sub([s[0], s[1], 0.], from), turn(self.base.q(), u)) };
            let first = usize::from(along_(1) > along_(0));
            for (i, k) in [first, 1 - first].into_iter().enumerate() {
                let a = 0.09 + 0.22 * i as f64;
                let kk = self.side(k);
                self.step(kk, at(a), at(a + 0.21), spots[k], 0.06);
            }
            let mut c = b.mix(&g, 0.45);
            c.hips = [g.hips[0] + 0.05 * side, g.hips[1] - 0.07 * ahead, g.hips[2] - 0.08];
            c.chest[0] = g.chest[0] + 9.;
            self.key(at(0.52), &c, &EASILY, Ease::Smooth);
            end = 0.86;
        }
        self.key(at(end), &b.mix(&g, 1.05), &EASILY, Ease::Smooth);
        self.now = at(end + 0.24);
        self.key(self.now, &g, &EASILY, Ease::Stop);
        for k in 0..2 { self.plant(k, self.now) }
        self.puff(t, self.now, 0.2 * f);
        let _ = unit;
    }

    /// Down, and it stays there.
    pub fn fall(&mut self, p: &Play) {
        let g = self.stance.set;
        let t = self.now;
        let leg = self.d.leg;
        let kind = if p.kind.is_empty() { "back" } else { p.kind.as_str() };
        let pace = p.seconds.map_or(self.d.slow, |s| s / 1.9);
        let at = |x: f64| t + x * pace;
        let mid = self.d.mid[2];
        let low = |x: f32| -(mid - x * leg) / leg;
        let base = self.base;
        let ankle = [0, 1].map(|k| self.d.rest[self.d.legs[k][2]].t[2]);
        let loose = |s: &mut Set| for a in &mut s.aim { a[4] = 0. };
        let lag = Lag { hips: 0., pelvis: 0., chest: 0.02, head: 0.05, shoulder: 0.03, arm: [0.06, 0.09], wrist: [0.12, 0.14] };
        let foot = |s: &mut Self, k: usize, x: f64, out: f32, ahead: f32, up: f32, tip: f32, yaw: f32, hang: f32| {
            let p = base.point([out * s.d.half * SIGN[k], -ahead * leg, ankle[k] + up * leg]);
            let v = s.d.air(k, p, tip, base.yaw + yaw * SIGN[k], hang);
            s.s.step(k, t + x * pace, v, Ease::Smooth);
        };
        let mut a = g;
        match kind {
            "front" | "knees" => {
                // The knees go first.
                a.hips = [0.01, -0.03, -0.10]; a.pelvis = [-4., g.pelvis[1] * 0.6, 0.]; a.chest = [18., 6., 2.]; a.head = [14., 0., 0.];
                self.key(at(0.16), &a, &lag, Ease::Smooth);
                // On its knees the hips are a thigh from them, whatever their height.
                let (thigh, shin) = (self.d.thigh / leg, 1. - self.d.thigh / leg);
                let on = |h: f32| -> [f32; 2] { [-0.03 + (thigh * thigh - (h - 0.055) * (h - 0.055)).max(0.).sqrt(), low(h)] };
                let behind = -(shin * 0.985 - 0.03);
                let mut b = a;
                loose(&mut b);
                { let [y, z] = on(thigh * 0.985 + 0.055); b.hips = [0.02, y, z]; } b.pelvis = [4., -4., 3.]; b.chest = [14., 4., 4.]; b.head = [30., 0., 4.]; b.arm = [[22., -62., 0.86, 8.], [26., -66., 0.9, 6.]];
                self.key(at(0.50), &b, &lag, Ease::Smooth);
                for (i, k) in [1usize, 0].into_iter().enumerate() {
                    let kk = self.side(k);
                    self.plant(kk, at(0.14 + 0.05 * i as f64));
                    let s = self.spot[kk];
                    self.s.step(kk, at(0.34 + 0.05 * i as f64), [s[0], s[1], 0., 48., 0., s[2], 0.], Ease::Smooth);
                    foot(self, kk, 0.54 + 0.05 * i as f64, 1.2, behind, 0.0, 66., 0., 0.);
                }
                let mut c = b;
                { let [y, z] = on(thigh * 0.90 + 0.055); c.hips = [0.02, y, z]; } c.chest = [20., 6., 5.]; c.head = [40., 4., 6.];
                self.key(at(0.66), &c, &lag, Ease::Smooth);
                self.event("land", at(0.50), None, None);
                if kind == "knees" {
                    // Back onto its heels, and over on its side.
                    let mut d = c;
                    { let [y, z] = on(0.30); d.hips = [0.04, y, z]; } d.pelvis = [24., -4., 5.]; d.chest = [34., 4., 9.]; d.head = [60., 6., 12.]; d.arm = [[20., -62., 0.9, 6.], [18., -62., 0.9, 6.]];
                    self.key(at(1.05), &d, &lag, Ease::Smooth);
                    for k in 0..2 { foot(self, k, 1.0, 1.3, behind, 0.0, 68., 6., 0.) }
                    d.chest[0] += 5.; d.head[0] += 6.;
                    self.key(at(1.35), &d, &lag, Ease::Stop);
                    self.now = at(1.6).max(t + p.seconds.unwrap_or(0.)) + p.hold;
                    self.key(self.now, &d, &TOGETHER, Ease::Stop);
                    self.drift.extend([(at(0.1), [0.3], Ease::Smooth), (at(1.3), [0.15], Ease::Smooth)]);
                } else {
                    let mut d = c;
                    d.hips = [0.01, -0.34, low(0.26)]; d.pelvis = [52., 0., 2.]; d.chest = [10., 4., 2.]; d.head = [30., 20., 0.]; d.shoulder = [[10., 10.]; 2]; d.arm = [[26., -46., 0.74, 30.], [30., -40., 0.80, 30.]]; d.wrist = [[-50., 0., 60.]; 2];
                    self.key(at(0.90), &d, &Lag { arm: [-0.03, -0.02], wrist: [0., 0.], ..lag }, Ease::Smooth);
                    let mut e = d;
                    e.hips = [0.01, -0.52, low(0.10)]; e.pelvis = [86., 0., 1.]; e.chest = [2., 2., 1.]; e.head = [78., 58., 0.]; e.arm = [[64., 2., 0.60, 60.], [52., 0., 0.72, 60.]]; e.wrist = [[-10., 0., 70.]; 2];
                    self.key(at(1.08), &e, &Lag { head: 0.03, ..lag }, Ease::Smooth);
                    // A little up off the floor, and still.
                    let mut r = e; r.pelvis[0] = 84.; r.hips[2] += 0.015; r.chest[0] = -2.;
                    self.key(at(1.18), &r, &TOGETHER, Ease::Smooth);
                    self.key(at(1.32), &e, &TOGETHER, Ease::Stop);
                    for k in 0..2 { foot(self, k, 0.92, 1.3, behind, 0.0, 66., 6., 0.); foot(self, k, 1.16 + 0.05 * k as f64, 1.5, -0.45, 0.02, 44., 14., 1.); }
                    self.event("land", at(1.08), None, None);
                    self.now = at(1.75).max(t + p.seconds.unwrap_or(0.)) + p.hold;
                    self.key(self.now, &e, &TOGETHER, Ease::Stop);
                    self.drift.extend([(at(0.1), [0.2], Ease::Smooth), (at(1.0), [0.], Ease::Hold)]);
                    self.breath.push((at(1.), [0.], Ease::Hold));
                }
            }
            _ => {
                let side = if kind == "side" { if p.side == Some(1) { -1. } else { 1. } } else { 0f32 };
                // Thrown back, arms after it, then the seat, the back, the head.
                a.hips = [0.04 * side, 0.07, -0.05]; a.pelvis = [-8., 0., 7. * side]; a.chest = [-14., 5., 9. * side]; a.head = [-6., 0., 6. * side]; a.arm = [[34., 6., 0.80, 16.], [40., -4., 0.80, 16.]]; a.shoulder = [[9., 6.]; 2];
                loose(&mut a);
                self.key(at(0.20), &a, &lag, Ease::Smooth);
                let mut b = a;
                b.hips = [0.16 * side, 0.36, low(0.56)]; b.pelvis = [-22., 0., 18. * side]; b.chest = [16., 4., 4. * side]; b.head = [10., 0., 10. * side]; b.arm = [[30., -4., 0.86, 10.], [44., -20., 0.86, 14.]];
                self.key(at(0.46), &b, &lag, Ease::Smooth);
                let mut c = b;
                c.hips = [0.30 * side, 0.62, low(0.17)]; c.pelvis = [-46., 0., 30. * side]; c.chest = [20., 2., 0.]; c.head = [6., 0., 12. * side]; c.arm = [[66., -10., 0.88, 12.], [78., -24., 0.88, 16.]];
                self.key(at(0.64), &c, &lag, Ease::Smooth);
                let mut d = c;
                let (lean, tip) = if side == 0. { (-87., 0.) } else { (-58., 66. * side) };
                d.hips = [0.34 * side, 0.68, low(0.09)]; d.pelvis = [lean, 0., tip]; d.chest = [2., 0., 0.]; d.head = [-70., 12., 10. * side]; d.arm = [[82., 4., 0.88, 10.], [70., 30., 0.80, 10.]]; d.shoulder = [[6., -4.]; 2];
                self.key(at(0.84), &d, &Lag { head: 0.05, ..lag }, Ease::Smooth);
                let mut r = d;
                r.pelvis[0] += 3.; r.chest[0] = 6.; r.head = [-78., 16., 0.]; r.hips[2] += 0.012;
                self.key(at(0.96), &r, &TOGETHER, Ease::Smooth);
                let mut e = d;
                e.head = [-82., 30., 0.]; e.arm = [[84., -3., 0.90, 6.], [62., 8., 0.84, 4.]]; e.wrist = [[14., 0., -40.], [18., 0., -30.]];
                if side != 0. {
                    // The upper arm over the chest onto the floor before it, the lower out from under it.
                    let (under, over) = if side > 0. { (0, 1) } else { (1, 0) };
                    e.arm[over][3] = 20.; e.arm[under][3] = 10.;
                    self.hand_at(over, &mut e, base.point([0.62 * leg * side, 0.92 * leg, 0.05 * self.d.size]));
                    self.hand_at(under, &mut e, base.point([0.60 * leg * side, 1.45 * leg, 0.04 * self.d.size]));
                }
                self.key(at(1.14), &e, &Lag { arm: [0.; 2], wrist: [0.08; 2], ..TOGETHER }, Ease::Stop);
                for (i, kk) in [self.side(1), self.side(0)].into_iter().enumerate() {
                    self.plant(kk, at(0.16 + 0.12 * i as f64));
                    if i == 0 {
                        // One foot tries to catch it.
                        foot(self, kk, 0.28, 1.2, -0.30, 0.05, 10., 6., 0.2);
                        foot(self, kk, 0.38, 1.2, -0.38, 0., 12., 6., 0.);
                        foot(self, kk, 0.56, 1.2, -0.34, 0., -4., 8., 0.);
                    } else {
                        foot(self, kk, 0.46, 1.1, 0.24, 0.10, -14., 8., 0.4);
                    }
                    foot(self, kk, 0.74 + 0.03 * i as f64, 1.3, 0.12 + 0.04 * i as f32, 0.16 - 0.06 * i as f32, 10., 12., 0.8);
                    foot(self, kk, 0.96 + 0.08 * i as f64, 1.5, 0.22, 0.012, 28., 30., 1.);
                }
                self.event("land", at(0.66), None, None);
                self.lying.extend([(at(0.50), [0.], Ease::Smooth), (at(0.68), [1.], Ease::Hold)]);
                self.now = at(1.75).max(t + p.seconds.unwrap_or(0.)) + p.hold;
                self.key(self.now, &e, &TOGETHER, Ease::Stop);
                self.drift.extend([(at(0.1), [0.2], Ease::Smooth), (at(0.9), [0.], Ease::Hold)]);
                self.breath.push((at(1.), [0.], Ease::Hold));
            }
        }
        if ["front", "knees"].contains(&kind) { let v = self.lying.last().map_or(0., |l| l.1[0]); if v < 0.5 { self.lying.extend([(at(0.42), [0.], Ease::Smooth), (at(0.58), [1.], Ease::Hold)]) } }
        self.tossed.push([at(0.08), 1e6]);
        for k in 0..2 { self.fingers(k, at(0.2), "spread", 1.); self.fingers(k, at(1.3), "relaxed", 1.); self.plant(k, self.now) }
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::rig::acting::{stance, Dice};

    #[test]
    fn no_stance_or_blow_asks_more_of_a_wrist_than_it_has() {
        let e = crate::engine::Engine::default();
        let r = e.recipe("t.star", r#"
def man(name, two):
    f = Figure(name)
    f.human(tris=8000)
    f.socket("grip_r", "hand_r")
    f.add(solid.box((.03, .006, .7), at=(0, 0, .5)).join(solid.cyl(.014, .3)), "Steel", at="grip_r")
    f.grip("hand_r", at=(0, 0, .08))
    if two: f.grip("hand_l", "grip_r")
    f.done()
man("One", False)
man("Two", True)
"#).unwrap();
        let mut bad = Vec::new();
        for made in e.figures(None, &r, &[]).unwrap() {
            let f = &made.figure;
            let d = Doll::new(f).unwrap();
            let st = stance::of(if d.two.is_some() { "two_handed" } else { "sword" }, &d, "");
            let show = Show { up: 0., hill: None, s: Score::default(), now: 0., base: Base { at: [0.; 3], yaw: 0. }, set: st.set, stance: st, other: false, events: Vec::new(), notes: Vec::new(), did: Vec::new(), breath: Vec::new(), drift: Vec::new(), lying: Vec::new(), after: None, start: None, blows: Vec::new(), dice: Dice::new(1), style: String::new(), spot: [[0.; 3]; 2], looped: false, tossed: Vec::new(), d };
            for n in ["slash", "backhand", "overhead", "thrust", "rising"] {
                let b = show.blow(n);
                for (w, s) in [("wind", Some(b.wind)), ("mid", b.mid.map(|m| m.0)), ("hit", Some(b.hit)), ("past", Some(b.past))] {
                    let Some(s) = s else { continue };
                    let Some((wrist, elbow, off)) = show.d.fit(1, &s, true, None) else { continue };
                    if off > 40. { bad.push(format!("{} {n} {w}: off {off:.0} arm {:?} wrist {wrist:?} elbow {elbow}", f.name, s.arm[1])) }
                }
            }
        }
        assert!(bad.is_empty(), "{}", bad.join("\n"));
    }
}
