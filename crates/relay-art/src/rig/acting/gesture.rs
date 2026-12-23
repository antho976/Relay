//! What a body does when nothing hits it: stands and lives, looks at things, speaks with its hands.

use super::super::math::{axis, turn};
use super::doll::*;
use super::{toward, Play, Show};
use crate::recipe::Ease;
use relay_mesh::math::{add, lerp, sub, V3};

pub const GESTURES: [&str; 25] = ["wave", "point", "bow", "nod", "shake", "shrug", "cheer", "clap", "beckon", "salute", "pray", "talk", "think", "laugh", "cast", "throw", "pick", "place", "push", "pull", "drink", "stretch", "taunt", "shoot", "reload"];

const FRONT: V3 = [0., -1., 0.];
const TOP: V3 = [0., 0., 1.];

impl Show<'_> {
    /// Stands, breathes, moves its weight, looks about: other each seed.
    pub fn idle(&mut self, p: &Play) {
        let long = p.seconds.unwrap_or(6. * self.d.slow);
        let t0 = self.now;
        let g = self.stance.set;
        self.dice = super::Dice::new(p.seed);
        let much = p.power.clamp(0., 2.) as f32;
        let ready = !matches!(self.stance.name.as_str(), "relaxed" | "attention" | "hips" | "crossed" | "carry");
        // A guard bobs on its legs; one at its ease moves its weight over and back, and looks about.
        let mut t = t0;
        if ready {
            let beat = 0.95 * self.d.slow;
            let n = ((long / beat).round() as usize).max(1) * 2;
            for i in 1..n {
                let mut s = g;
                let up = if i % 2 == 1 { 1. } else { -0.25 };
                let (a, b) = (self.dice.within(0.7, 1.2) * much, self.dice.within(-1., 1.) * much);
                s.hips[2] -= 0.016 * up * a; s.hips[0] += 0.010 * b; s.hips[1] -= 0.008 * up;
                s.chest[0] += 1.6 * up * a; s.chest[1] += 1.6 * b;
                for k in 0..2 { s.arm[k][1] += 2.6 * up * a * if k == 0 { 1. } else { 0.8 }; s.arm[k][0] += 1.6 * b; s.arm[k][2] -= 0.012 * up }
                t = t0 + long * i as f64 / n as f64;
                self.key(t, &s, &Lag { hips: -0.04, chest: 0.02, arm: [0.08, 0.10], wrist: [0.16, 0.18], ..EASILY }, Ease::Smooth);
            }
            if long > 3. {
                let at = t0 + long * self.dice.within(0.3, 0.6) as f64;
                self.glance(at, self.dice.0 & 1 == 0, 0.5 * much);
            }
        } else {
            let still = matches!(self.stance.name.as_str(), "attention" | "crossed");
            let mut o = g;
            // Onto the other leg.
            let m = Set { hips: [-g.hips[0], g.hips[1], g.hips[2]], pelvis: [g.pelvis[0], -g.pelvis[1] * 0.6, -g.pelvis[2]], chest: [g.chest[0], -g.chest[1] * 0.6, -g.chest[2]], ..g };
            let x = if still { 0.12 } else { self.dice.within(0.75, 1.) * much.min(1.) };
            o = o.mix(&m, x);
            for k in 0..2 { o.arm[k][0] += self.dice.within(-3., 3.); o.arm[k][1] += self.dice.within(-0.5, 2.); o.wrist[k][0] += self.dice.within(-4., 5.) }
            let (a, b) = (self.dice.within(0.26, 0.36) as f64, self.dice.within(0.70, 0.80) as f64);
            let over = 0.75 * self.d.slow;
            if long > 2.6 * self.d.slow {
                let n = ((long / (7. * self.d.slow)).round() as usize).max(1);
                let one = long / n as f64;
                for i in 0..n {
                    let s = t0 + one * i as f64;
                    let g2 = { let mut q = g; if n > 1 { for k in 0..2 { q.arm[k][0] += self.dice.within(-2., 2.); q.wrist[k][0] += self.dice.within(-3., 3.) } } q };
                    self.key(s + one * a, if i == 0 { &g } else { &g2 }, &EASILY, Ease::Smooth);
                    // The hips dip as they cross.
                    let mut dip = g.mix(&o, 0.55);
                    dip.hips[2] -= 0.006 * much; dip.chest[0] += 1.2 * much;
                    self.key(s + one * a + over * 0.5, &dip, &EASILY, Ease::Smooth);
                    let mut past = g.mix(&o, 1.08);
                    past.aim = g.aim;
                    self.key(s + one * a + over, &past, &EASILY, Ease::Smooth);
                    self.key(s + one * a + over * 1.6, &o, &EASILY, Ease::Smooth);
                    self.key(s + one * b, &o, &EASILY, Ease::Smooth);
                    let mut dip = o.mix(&g, 0.5);
                    dip.hips[2] -= 0.005 * much;
                    self.key(s + one * b + over * 0.5, &dip, &EASILY, Ease::Smooth);
                    // The free heel gives as its weight comes off it.
                    let free = self.side(1);
                    let v = self.spot[free];
                    self.plant(free, s + one * a + over * 0.2);
                    self.s.step(free, s + one * a + over * 1.1, [v[0], v[1], 0., 7. * x, 0., v[2], 0.], Ease::Smooth);
                    self.s.step(free, s + one * b, [v[0], v[1], 0., 6. * x, 0., v[2], 0.], Ease::Smooth);
                    self.s.step(free, s + one * b + over * 0.7, [v[0], v[1], 0., 0., 0., v[2], 0.], Ease::Stop);
                    let left = self.dice.roll() < 0.5;
                    let at = s + one * self.dice.within(0.04, 0.12) as f64;
                    self.glance(at, left, 0.7 * much);
                    let at = s + one * self.dice.within(0.48, 0.56) as f64;
                    self.glance(at, !left, much);
                }
            }
            if self.style == "tired" || self.style == "scared" { self.breath = vec![(0., [0.55], Ease::Hold)] }
        }
        let _ = t;
        self.now = t0 + long;
        self.key(self.now, &g, &TOGETHER, Ease::Smooth);
        if self.looped { for k in 0..2 { let kk = self.side(k); self.plant(kk, self.now) } }
        self.close(self.now);
    }

    /// A look to a side laid on what the head does: the head there and back, the chest a little with it.
    fn glance(&mut self, t: f64, left: bool, much: f32) {
        let m = if left { 1. } else { -1. };
        let (turn_, down) = (self.dice.within(14., 34.) * much * m, self.dice.within(-3., 7.) * much);
        let long = self.dice.within(0.9, 1.7) as f64 * self.d.slow;
        let go = 0.30 * self.d.slow;
        fn lay(keys: &mut Keys<3>, at: &[(f64, f32)], v: [f32; 3]) {
            let had: Vec<(f64, [f32; 3])> = at.iter().map(|(t, _)| (*t, super::super::act::along(keys, *t, None))).collect();
            let (a, z) = (at[0].0, at[at.len() - 1].0);
            keys.retain(|k| k.0 <= a || k.0 >= z);
            for ((t, h), (_, x)) in had.iter().zip(at) { let i = keys.partition_point(|k| k.0 < *t); keys.insert(i, (*t, std::array::from_fn(|k| h[k] + v[k] * x), Ease::Smooth)) }
        }
        lay(&mut self.s.head, &[(t, 0.), (t + go, 1.), (t + go + long * 0.5, 1.03), (t + go + long, 0.97), (t + 2.3 * go + long, 0.)], [down, turn_, turn_ * 0.06]);
        lay(&mut self.s.chest, &[(t + 0.08, 0.), (t + go * 1.6, 1.), (t + go + long, 0.95), (t + 2.6 * go + long, 0.)], [0., turn_ * 0.16, 0.]);
    }

    /// The head to a place or a side, the chest after it when it is far, and back unless it is held to the end.
    pub fn look(&mut self, p: &Play) -> Result<(), String> {
        let t = self.now;
        let eyes = add(self.base.at, [0., 0., self.d.neck.last().map_or(1.6 * self.d.size, |h| self.d.rest[*h].t[2] + 0.08 * self.d.size)]);
        let (yaw, down) = match &p.at {
            Some(a) => { let v = self.place(a, "look() `at`")?; let d = sub(v, eyes); (toward(eyes, v) - self.base.yaw, -d[2].atan2(d[0].hypot(d[1])).to_degrees()) }
            None => (p.way.unwrap_or(0.) as f32, -p.high.unwrap_or(0.) as f32),
        };
        let yaw = (yaw + 540.).rem_euclid(360.) - 180.;
        if yaw.abs() > 115. { return Err(format!("look() is {:.0} degrees round: turn() first, a neck and a back go to 115", yaw.abs())) }
        let m = if self.other { -1. } else { 1. };
        let g = self.stance.set;
        let far = yaw.abs();
        let mut s = g;
        // The chest helps past what a neck does easily, the hips past that.
        let chest = (far - 22.).max(0.) * 0.42 * yaw.signum();
        let hips = (far - 70.).max(0.) * 0.35 * yaw.signum();
        s.head = [down.clamp(-50., 55.), yaw * m, (yaw * 0.05 + down.abs() * 0.04 * yaw.signum()) * m];
        s.chest[1] += chest * m; s.chest[0] += down * 0.12; s.pelvis[1] += hips * m;
        for k in 0..2 { s.arm[k][0] += chest * m * SIGN[k] * -0.35 }
        let go = (0.22 + 0.0026 * far as f64) * p.seconds.map_or(self.d.slow, |s| s / 0.35);
        // The chin dips on its way round.
        let mut mid = g.mix(&s, 0.55);
        mid.head[0] += 3. + far * 0.05;
        let lag = Lag { hips: 0.10, pelvis: 0.10, chest: 0.07, head: 0., shoulder: 0.10, arm: [0.14, 0.16], wrist: [0.22; 2] };
        self.key(t + 0.04, &g, &TOGETHER, Ease::Smooth);
        self.key(t + 0.04 + go * 0.5, &mid, &lag, Ease::Smooth);
        self.key(t + 0.04 + go, &g.mix(&s, 1.03), &lag, Ease::Smooth);
        self.key(t + 0.04 + go * 1.6, &s, &lag, Ease::Smooth);
        self.event("look", t, None, None);
        let hold = if p.hold > 0. { p.hold } else { 0.9 * self.d.slow };
        let back = t + go * 1.6 + hold;
        self.key(back, &s, &lag, Ease::Smooth);
        let mut mid = s.mix(&g, 0.5);
        mid.head[0] += 2. + far * 0.04;
        self.key(back + go * 0.6, &mid, &lag, Ease::Smooth);
        self.key(back + go * 1.2, &s.mix(&g, 1.02), &lag, Ease::Smooth);
        self.now = back + go * 1.9 + 0.1;
        self.key(self.now, &g, &TOGETHER, Ease::Stop);
        Ok(())
    }

    /// An arm put so that its hand, or what it holds, is at a place told in the body's own terms: left, ahead and up in arm's lengths from between its shoulders.
    fn reach(&self, s: &mut Set, k: usize, p: V3) -> f32 {
        let own = self.own(s);
        let a = [0, 1].map(|k| self.d.shoulder(k, &own, &self.base));
        let mid = lerp(a[0], a[1], 0.5);
        let m = if self.other { -1. } else { 1. };
        let w = add(mid, turn(self.base.q(), [p[0] * self.d.arm * m, -p[1] * self.d.arm, p[2] * self.d.arm]));
        self.hand_at(k, s, w)
    }

    pub fn gesture(&mut self, p: &Play) -> Result<(), String> {
        let g = self.stance.set;
        let t = self.now;
        let kind = p.kind.as_str();
        let left = p.side == Some(0);
        if left && !self.other && self.now == 0. && !self.stance.aims[1] { self.other = true }
        let r = 1usize;
        let much = p.power.clamp(0.2, 2.) as f32;
        let usual = match kind { "nod" | "shake" => 0.9, "point" | "salute" => 0.9, "bow" => 1.6, "cast" => 1.5, "throw" => 1.2, "pick" | "place" => 1.7, "cheer" | "wave" | "clap" | "talk" => 1.8, "shoot" => 0.6, _ => 1.4 };
        let pace = p.seconds.map_or(self.d.slow, |s| ((s - p.hold) / usual).max(0.15));
        let at = |x: f64| t + x * pace;
        let hold = p.hold;
        let quiet = Lag { hips: -0.05, pelvis: -0.04, chest: -0.01, head: 0., shoulder: 0., arm: [0.03, 0.02], wrist: [0.08, 0.06] };
        let count = p.count.max(1);
        let end;
        let mut last = g;
        match kind {
            "nod" | "shake" => {
                let n = count.max(2) as usize;
                for i in 0..=2 * n {
                    let x = [-0.25, 1., -0.35][if i == 0 { 0 } else { 1 + (i + 1) % 2 }] * (1. - 0.5 * i as f32 / (2 * n) as f32) * much;
                    let mut s = g;
                    if kind == "nod" { s.head[0] += 17. * x; s.chest[0] += 2.5 * x } else { let x = if i % 2 == 1 { x } else { x * 2.4 }; s.head[1] += 22. * x; s.head[0] += 3.; s.chest[1] += 2. * x }
                    self.key(at(0.10 + 0.15 * i as f64), &s, &quiet, Ease::Smooth);
                }
                end = 0.10 + 0.30 * n as f64;
            }
            "wave" => {
                let mut s = g;
                s.shoulder[r] = [10., 0.]; s.arm[r] = [52., 30., 0.62, -4.]; s.aim(r, [0.98, -0.1, 0.15], [-0.05, -0.15, 0.98]);
                s.chest[2] += 3.; s.chest[1] -= 3.; s.head = [0., 0., -4.];
                self.d.ease(r, &mut s);
                let mut low = g.mix(&s, 0.35); low.arm[r] = [38., -46., 0.70, 14.]; low.aim[r][4] = 0.3;
                self.key(at(0.16), &low, &quiet, Ease::Smooth);
                self.key(at(0.40), &s, &quiet, Ease::Smooth);
                self.fingers(r, at(0.05), "relaxed", 1.); self.fingers(r, at(0.36), "open", 1.);
                let n = count.max(3) as usize * 2;
                for i in 1..=n {
                    let x = if i % 2 == 1 { 1f32 } else { -1. } * (1. - 0.35 * i as f32 / n as f32) * much;
                    let mut v = s;
                    v.arm[r][0] += 7. * x; v.aim(r, [0.98, -0.1, 0.15 - 0.36 * x], [-0.05 - 0.38 * x, -0.15, 0.98]); v.chest[2] -= 0.8 * x; v.head[2] += 1.2 * x;
                    self.key(at(0.40 + 0.17 * i as f64), &v, &Lag { arm: [0.; 2], wrist: [0.045; 2], ..TOGETHER }, Ease::Smooth);
                }
                end = 0.44 + 0.17 * n as f64; last = s;
            }
            "point" => {
                let to = p.at.as_ref().map(|a| self.place(a, "gesture() `at`")).transpose()?;
                let own = |s: &Self, v: V3| { let q = s.base.own(v); let m = if s.other { -1. } else { 1. }; [q[0] * m, q[1], q[2]] };
                let mut s = g;
                s.shoulder[r] = [6., 12.]; s.chest[1] += 10.; s.hips[1] -= 0.02; s.hips[0] -= 0.01;
                let from = { let q = self.d.shoulder(self.side(r), &self.own(&s), &self.base); own(self, q) };
                let v = to.map_or_else(|| { let w = (p.way.unwrap_or(0.) as f32).to_radians(); [w.sin(), -w.cos(), (p.high.unwrap_or(0.) as f32).to_radians().sin()] }, |t| sub(own(self, t), from));
                let [az, el] = told(1, v);
                if az > 130. || az < -80. { return Err("gesture(\"point\") is behind it: turn() first, or use the other `hand`".into()) }
                s.arm[r] = [az, el, 0.975, 10.]; s.aim(r, [0.55, 0., 0.83], relay_mesh::math::unit(v));
                s.head = [-el * 0.8, (-az).clamp(-60., 60.), 0.];
                self.d.ease(r, &mut s);
                let mut b = g.mix(&s, 0.42); b.arm[r] = [az * 0.6 + 12., el * 0.5 - 24., 0.58, 18.]; b.head = s.head; b.aim[r] = s.aim[r]; b.aim[r][4] = 0.4;
                self.fingers(r, at(0.08), "relaxed", 1.); self.fingers(r, at(0.30), "point", 1.);
                self.key(at(0.20), &b, &Lag { head: -0.08, ..quiet }, Ease::Smooth);
                let mut o = s; o.arm[r][1] += 3.; o.shoulder[r][1] += 2.;
                self.key(at(0.38), &o, &quiet, Ease::Smooth);
                self.key(at(0.52), &s, &quiet, Ease::Smooth);
                end = 0.95; last = s;
            }
            "bow" => {
                let mut s = g;
                let deep = 0.55 + 0.45 * much;
                s.hips = [0., 0.10 * deep, -0.03]; s.pelvis = [34. * deep, 0., 0.]; s.chest = [16. * deep, 0., 0.]; s.head = [54. * deep, 0., 0.];
                s.arm[0] = [118., -62., 0.80, 20.]; s.arm[r] = [-44., -48., 0.56, 34.]; s.wrist[r] = [6., 0., 50.];
                let mut b = g; b.chest[0] -= 4.; b.head[0] -= 3.; b.arm[r] = [44., -34., 0.72, 24.]; b.arm[0] = [60., -66., 0.9, 14.];
                self.key(at(0.22), &b, &quiet, Ease::Smooth);
                self.key(at(0.74), &g.mix(&s, 1.03), &Lag { pelvis: -0.05, chest: 0., head: 0.04, arm: [0., -0.06], ..quiet }, Ease::Smooth);
                self.key(at(0.92), &s, &quiet, Ease::Smooth);
                end = 1.15; last = s;
            }
            "shrug" => {
                let mut s = g;
                s.shoulder = [[17., 3.]; 2]; s.arm = [[44., -44., 0.66, -8.]; 2]; s.wrist = [[-24., 0., -84.]; 2]; s.head = [-1., 0., 8.]; s.chest[0] -= 2.;
                self.key(at(0.10), &g.before(&s, 0.08), &quiet, Ease::Smooth);
                self.key(at(0.34), &g.mix(&s, 1.05), &quiet, Ease::Smooth);
                self.fingers(0, at(0.3), "open", 1.); self.fingers(1, at(0.33), "open", 1.);
                self.key(at(0.66), &s, &quiet, Ease::Smooth);
                end = 0.72; last = s;
            }
            "cheer" => {
                let n = count.max(2) as usize;
                let mut s = g; s.hips[2] = 0.; s.shoulder = [[16., 0.]; 2]; s.arm = [[42., 66., 0.93, 14.], [34., 70., 0.95, 14.]]; s.chest = [-9., 0., 2.]; s.head = [-12., 0., 0.]; s.wrist = [[0., 0., 10.]; 2];
                let mut w = g; w.hips[2] = -0.10; w.chest = [15., 0., 0.]; w.head = [8., 0., 0.]; w.arm = [[24., -4., 0.46, 14.], [20., -8., 0.46, 14.]];
                self.fingers(0, at(0.2), "fist", 1.); self.fingers(1, at(0.2), "fist", 1.);
                for i in 0..n {
                    let a = 0.24 + 0.46 * i as f64;
                    let mut w2 = w; if i > 0 { w2 = s.mix(&w, 0.55) }
                    self.key(at(a), &w2, &quiet, Ease::Smooth);
                    self.key(at(a + 0.20), &s, &quiet, Ease::Smooth);
                    for k in 0..2 { self.plant(k, at(a + 0.02)); let v = self.spot[k]; self.s.step(k, at(a + 0.20), [v[0], v[1], 0., 20., 0., v[2], 0.], Ease::Smooth); self.s.step(k, at(a + 0.36), [v[0], v[1], 0., 0., 0., v[2], 0.], Ease::Stop) }
                }
                end = 0.24 + 0.46 * n as f64; last = s;
            }
            "clap" => {
                let n = count.max(4) as usize;
                let pose = |sh: &Self, wide: f32| { let mut s = g; s.shoulder = [[4., 6.]; 2]; for k in 0..2 { s.aim(k, [0.12, 0.42, 0.90], [0.42, -0.82, 0.38]); sh.reach(&mut s, k, [SIGN[k] * (0.045 + wide), 0.50 - 0.1 * wide, -0.20]); sh.d.ease(k, &mut s); sh.reach(&mut s, k, [SIGN[k] * (0.045 + wide), 0.50 - 0.1 * wide, -0.20]); } s.head[0] += 2.; s };
                let (o, c) = (pose(self, 0.17), pose(self, 0.));
                self.fingers(0, at(0.2), "flat", 1.); self.fingers(1, at(0.2), "flat", 1.);
                for i in 0..n { self.key(at(0.30 + 0.26 * i as f64), &o, &quiet, Ease::Smooth); let x = at(0.41 + 0.26 * i as f64); self.key(x, &c, &TOGETHER, Ease::Smooth); self.event("clap", x, None, None) }
                end = 0.34 + 0.26 * n as f64; last = o;
            }
            "beckon" => {
                let mut s = g; s.shoulder[r] = [5., 8.]; s.arm[r] = [8., -4., 0.80, 6.]; s.wrist[r] = [0., 0., -80.]; s.chest[1] += 6.; s.head = [2., 0., -4.];
                let mut c = s; c.arm[r] = [4., 8., 0.56, 4.]; c.wrist[r] = [46., 0., -84.];
                self.key(at(0.36), &s, &quiet, Ease::Smooth);
                self.fingers(r, at(0.34), "open", 1.);
                let n = count.max(2) as usize;
                for i in 0..n { let a = 0.36 + 0.44 * i as f64; self.key(at(a + 0.20), &c, &quiet, Ease::Smooth); self.fingers(r, at(a + 0.24), "cup", 1.); self.key(at(a + 0.42), &s, &quiet, Ease::Smooth); self.fingers(r, at(a + 0.44), "open", 1.) }
                end = 0.44 + 0.44 * n as f64; last = s;
            }
            "salute" => {
                let mut s = g;
                s.hips[2] = 0.; s.pelvis = [0.; 3]; s.chest = [-3., 0., 0.]; s.head = [0.; 3]; s.shoulder[r] = [8., 4.];
                let brow = |sh: &Self, s: &mut Set| { let h = sh.d.neck.last().map_or([0., 0., 0.2], |h| { let a = sh.d.arms[1].map_or([0.; 3], |a| sh.d.rest[a[0]].t); let q = sh.d.rest[*h].t; [0., 0., (q[2] - a[2]) / sh.d.arm] }); sh.reach(s, r, [-0.26, 0.20, h[2] + 0.14]) };
                s.arm[r][3] = 50.;
                s.aim(r, [0.10, -0.52, -0.84], [0.80, -0.10, 0.58]);
                brow(self, &mut s);
                let mut b = g.mix(&s, 0.4); b.arm[r] = [58., -20., 0.70, 40.];
                self.fingers(r, at(0.12), "salute", 1.);
                self.key(at(0.16), &b, &quiet, Ease::Smooth);
                self.key(at(0.34), &s, &Lag { wrist: [0.02, 0.01], ..quiet }, Ease::Smooth);
                self.key(at(0.42), &s, &TOGETHER, Ease::Smooth);
                end = 1.05; last = s;
            }
            "pray" => {
                let mut s = g;
                s.hips[2] -= 0.004; s.chest = [7., 0., 0.]; s.head = [26., 0., 0.]; s.shoulder = [[0., 8.]; 2];
                for k in 0..2 { s.aim(k, [0., 0.97, 0.24], [0.10, -0.24, 0.97]); self.reach(&mut s, k, [SIGN[k] * 0.030, 0.37, -0.36]); self.d.ease(k, &mut s); self.reach(&mut s, k, [SIGN[k] * 0.030, 0.37, -0.36]); }
                let mut b = g.mix(&s, 0.5); for k in 0..2 { b.arm[k] = [26., -48., 0.62, 14.]; b.aim[k] = s.aim[k]; b.aim[k][4] = 0.5; }
                self.fingers(0, at(0.4), "pray", 1.); self.fingers(1, at(0.4), "pray", 1.);
                self.key(at(0.30), &b, &quiet, Ease::Smooth);
                self.key(at(0.70), &s, &Lag { head: 0.1, ..quiet }, Ease::Smooth);
                end = 1.6; last = s;
            }
            "talk" => {
                // One hand, then the other, then both: beats of what is said.
                let n = count.max(1) as usize * 3;
                self.fingers(0, at(0.2), "open", 0.8); self.fingers(1, at(0.2), "open", 0.8);
                for i in 0..n {
                    let mut s = g;
                    let who = [r, 0, 2][i % 3];
                    let up = self.dice.within(-34., -20.);
                    for k in 0..2 { if who == k || who == 2 { s.arm[k] = [self.dice.within(10., 34.), up, self.dice.within(0.60, 0.74), 8.]; s.wrist[k] = [self.dice.within(-16., 4.), 0., self.dice.within(-60., -20.)]; s.shoulder[k] = [3., 4.] } else { s.arm[k] = [18., -58., 0.74, 8.]; s.wrist[k] = [8., 0., 20.] } }
                    let m = if who == 0 { 1. } else if who == r { -1. } else { 0. };
                    s.chest[1] += -4. * m; s.chest[2] += 1.5 * m; s.head = [2. + self.dice.within(-3., 5.), self.dice.within(-7., 7.), 3. * m];
                    let mut down = s; for k in 0..2 { if who == k || who == 2 { down.arm[k][1] -= 9.; down.wrist[k][0] += 14. } } down.head[0] += 5.;
                    let a = 0.30 + 0.62 * i as f64;
                    self.key(at(a), &s, &quiet, Ease::Smooth);
                    self.key(at(a + 0.16), &down, &quiet, Ease::Smooth);
                    self.key(at(a + 0.40), &s.mix(&down, 0.3), &quiet, Ease::Smooth);
                    last = s;
                }
                end = 0.30 + 0.62 * n as f64;
            }
            "think" => {
                let mut s = g;
                s.chest = [6., -4., -2.]; s.head = [12., 8., 5.]; s.arm[0] = [-48., -40., 0.52, 22.]; s.wrist[0] = [4., 0., 40.]; s.shoulder[r] = [2., 8.];
                s.aim(r, [0.5, 0.62, 0.6], [0.55, 0.18, 0.80]);
                self.reach(&mut s, r, [-0.02, 0.27, 0.10]); self.d.ease(r, &mut s); self.reach(&mut s, r, [-0.02, 0.27, 0.10]);
                self.fingers(r, at(0.4), "point", 0.7);
                let mut b = g.mix(&s, 0.45); b.arm[r] = [10., -34., 0.60, 14.];
                self.key(at(0.30), &b, &quiet, Ease::Smooth);
                self.key(at(0.66), &s, &quiet, Ease::Smooth);
                let mut o = s; o.head = [6., -8., -2.];
                self.key(at(1.3), &o, &quiet, Ease::Smooth);
                end = 1.9; last = o;
            }
            "laugh" => {
                let n = count.max(3) as usize * 2;
                let mut s = g; s.chest = [-7., 0., 0.]; s.head = [-14., 0., 4.]; s.shoulder = [[8., 0.]; 2]; s.arm = [[30., -52., 0.70, 14.], [-24., -46., 0.52, 24.]]; s.wrist[r] = [6., 0., 40.];
                self.key(at(0.32), &s, &quiet, Ease::Smooth);
                for i in 1..=n { let mut v = s; let x = if i % 2 == 1 { 1f32 } else { 0. } * (1. - 0.4 * i as f32 / n as f32); v.chest[0] += 8. * x; v.head[0] += 8. * x; v.shoulder[0][0] -= 6. * x; v.shoulder[1][0] -= 6. * x; v.hips[2] -= 0.008 * x; self.key(at(0.32 + 0.13 * i as f64), &v, &quiet, Ease::Smooth) }
                end = 0.36 + 0.13 * n as f64; last = s;
            }
            "cast" => {
                // Drawn in low at one side, then thrown out of both palms.
                let mut w = g;
                w.hips = [-0.03, 0.09, -0.15]; w.pelvis = [6., -34., 0.]; w.chest = [10., -18., -4.]; w.head = [6., 2., 0.];
                w.arm[r] = [70., -44., 0.50, 24.]; w.arm[0] = [-52., -44., 0.52, 26.]; w.wrist = [[-6., 0., 60.], [-6., 0., -60.]];
                let mut h = g;
                h.hips = [0.01, -0.12, -0.13]; h.pelvis = [10., 0., 0.]; h.chest = [8., 6., 0.]; h.head = [5., 0., 0.]; h.shoulder = [[5., 15.]; 2];
                h.arm = [[-8., 0., 0.93, 14.], [-8., -2., 0.93, 14.]];
                h.aim(0, [0.95, 0., 0.3], [-0.2, -0.45, 0.88]); h.aim(1, [0.95, 0., 0.3], [-0.2, -0.45, 0.88]);
                for k in 0..2 { self.d.ease(k, &mut h) }
                self.fingers(0, at(0.4), "claw", 1.); self.fingers(1, at(0.4), "claw", 1.);
                self.key(at(0.40), &w, &quiet, Ease::Smooth);
                let mut w2 = w; w2.hips[2] -= 0.02; w2.chest[1] -= 4.;
                self.key(at(0.62), &w2, &quiet, Ease::Smooth);
                let (lead, s0) = (self.side(0), self.spot[self.side(0)]);
                let a = self.base.point(sub(self.base.own([s0[0], s0[1], 0.]), [0., 0.18 * self.d.leg, 0.]));
                self.step(lead, at(0.56), at(0.74), [a[0], a[1], s0[2]], 0.06);
                self.key(at(0.76), &h, &Lag { hips: -0.07, pelvis: -0.06, chest: -0.03, head: 0., shoulder: 0., arm: [0.; 2], wrist: [0.03; 2] }, Ease::Smooth);
                self.fingers(0, at(0.76), "spread", 1.); self.fingers(1, at(0.76), "spread", 1.);
                self.event("cast", at(0.76), None, self.d.arms[self.side(r)].map(|a| a[2]));
                let mut k = h; k.hips[1] += 0.05; k.chest[0] -= 6.; for a in &mut k.arm { a[2] = 0.84; a[1] += 5. }
                self.key(at(0.88), &k, &TOGETHER, Ease::Smooth);
                self.key(at(1.05) + hold, &k.mix(&h, 0.5), &TOGETHER, Ease::Smooth);
                self.step(lead, at(1.10) + hold, at(1.36) + hold, s0, 0.06);
                self.puff(t, at(1.1), 0.25);
                end = 1.08; last = k;
            }
            "throw" => {
                let to = p.at.as_ref().map(|a| self.place(a, "gesture() `at`")).transpose()?;
                if let Some(v) = to { let y = toward(self.base.at, v); let l = self.s(0.4); self.face(y, l) }
                let t = self.now;
                let at = |x: f64| t + x * pace;
                let mut w = g;
                w.hips = [-0.03, 0.10, -0.08]; w.pelvis = [-2., -56., 0.]; w.chest = [-8., -26., -8.]; w.head = [0., 4., 3.]; w.arm[r] = [112., 20., 0.66, 24.]; w.wrist[r] = [-34., 0., 10.]; w.arm[0] = [2., 12., 0.86, 14.];
                let mut m = w; m.pelvis[1] = -16.; m.chest = [-10., -10., -6.]; m.arm[r] = [74., 34., 0.56, 30.]; m.hips = [0., -0.04, -0.10];
                let mut h = g; h.hips = [0.02, -0.14, -0.10]; h.pelvis = [12., 14., 0.]; h.chest = [14., 20., 6.]; h.head = [4., 0., 0.]; h.arm[r] = [10., 26., 0.93, 20.]; h.wrist[r] = [20., 0., 40.]; h.arm[0] = [66., -36., 0.60, 20.];
                let mut q = h; q.chest = [26., 32., 6.]; q.pelvis = [18., 26., 0.]; q.arm[r] = [-34., -40., 0.88, 10.]; q.wrist[r] = [36., 0., 40.]; q.arm[0] = [96., -44., 0.7, 14.];
                self.fingers(r, at(0.05), "cup", 1.);
                self.key(at(0.36), &w, &quiet, Ease::Smooth);
                self.key(at(0.46), &m, &quiet, Ease::Smooth);
                self.key(at(0.56), &h, &TOGETHER, Ease::Smooth);
                self.fingers(r, at(0.52), "cup", 1.); self.fingers(r, at(0.58), "open", 1.);
                self.key(at(0.70), &q, &quiet, Ease::Smooth);
                self.event("release", at(0.56), None, self.d.arms[self.side(r)].map(|a| a[2]));
                let (lead, s0) = (self.side(0), self.spot[self.side(0)]);
                let a = self.base.point(sub(self.base.own([s0[0], s0[1], 0.]), [0., 0.30 * self.d.leg, 0.]));
                self.step(lead, at(0.20), at(0.48), [a[0], a[1], s0[2]], 0.08);
                self.step(lead, at(0.86), at(1.14), s0, 0.07);
                self.puff(t, at(0.9), 0.2);
                self.end_of(at(0.82), &q, pace, hold);
                return Ok(());
            }
            "pick" | "place" => {
                let v = p.at.as_ref().map(|a| self.place(a, "gesture() `at`")).transpose()?.unwrap_or_else(|| self.base.point([-0.10 * self.d.arm, -0.42 * self.d.leg, 0.06 * self.d.size]));
                let o = self.base.own(v);
                if o[1] > -0.02 { return Err(format!("gesture(\"{kind}\"): `at` is behind it: turn() to it first")) }
                // As far down as it must for the hand to be there: knees first, then the back.
                let down = ((1.05 * self.d.leg - o[2]) / self.d.leg).clamp(0., 1.);
                let mut s = g;
                s.hips = [0., 0.16 * down, -0.42 * down]; s.pelvis = [40. * down, 0., 0.]; s.chest = [34. * down, 10., 0.]; s.head = [24. + 30. * down, 0., 0.];
                s.arm[0] = [40., -40., 0.62, 24.]; s.wrist[r] = [10., 0., 60.];
                let to = add(v, [0., 0., 0.09 * self.d.size]);
                let mut short = self.hand_at(r, &mut s, to);
                // Long arms are rare: down further, until it is there.
                for k in 1..=10 {
                    if short <= 0.01 * self.d.size { break }
                    let k = k as f32 / 10.;
                    s.hips = [0., 0.16 * down - 0.10 * k, (-0.42 - 0.16 * k) * down]; s.pelvis[0] = (40. + 24. * k) * down; s.chest[0] = (34. + 22. * k) * down;
                    short = self.hand_at(r, &mut s, to);
                }
                if short > 0.02 * self.d.size { self.notes.push(format!("gesture(\"{kind}\") stays {:.0} cm short of `at`: stand it nearer", short * 100.)) }
                let mut b = g.mix(&s, 0.5); b.arm[r][2] = 0.66; b.head = [s.head[0], 0., 0.];
                self.key(at(0.30), &b, &Lag { head: -0.12, ..quiet }, Ease::Smooth);
                self.fingers(r, at(0.10), "relaxed", 1.); self.fingers(r, at(0.42), if kind == "pick" { "spread" } else { "cup" }, 1.);
                self.key(at(0.62), &s, &quiet, Ease::Smooth);
                self.key(at(0.80) + hold, &s, &TOGETHER, Ease::Smooth);
                self.fingers(r, at(0.62), if kind == "pick" { "open" } else { "cup" }, 1.); self.fingers(r, at(0.76), if kind == "pick" { "cup" } else { "open" }, 1.);
                self.event(if kind == "pick" { "grab" } else { "release" }, at(0.76), None, self.d.arms[self.side(r)].map(|a| a[2]));
                let mut u = g; u.arm[r] = [4., -40., 0.56, 14.]; u.wrist[r] = [0., 0., -20.]; u.head = [16., 0., 0.];
                if kind == "place" { u = g }
                self.key(at(1.10) + hold, &s.mix(&u, 0.55), &quiet, Ease::Smooth);
                self.key(at(1.42) + hold, &u, &quiet, Ease::Smooth);
                if kind == "pick" { self.fingers(r, at(1.6) + hold, "cup", 1.) }
                self.end_of(at(1.46) + hold, &u, pace, 0.);
                return Ok(());
            }
            "push" | "pull" => {
                let push = kind == "push";
                let mut s = g;
                s.hips = [0., if push { -0.12 } else { 0.24 }, -0.16]; s.pelvis = [if push { 26. } else { -20. }, 0., 0.]; s.chest = [if push { 8. } else { 10. }, 0., 0.]; s.head = [if push { 6. } else { 10. }, 0., 0.];
                s.shoulder = [[4., if push { 14. } else { 12. }]; 2]; s.arm = [[2., if push { 2. } else { -14. }, if push { 0.84 } else { 0.96 }, 14.]; 2];
                if push { for k in 0..2 { s.aim(k, [0.95, 0., 0.3], [-0.2, -0.3, 0.93]); self.d.ease(k, &mut s) } self.fingers(0, at(0.2), "flat", 1.); self.fingers(1, at(0.2), "flat", 1.) } else { self.fingers(0, at(0.3), "fist", 1.); self.fingers(1, at(0.3), "fist", 1.) }
                let k = self.side(1);
                let v = self.spot[k];
                let a = self.base.point(add(self.base.own([v[0], v[1], 0.]), [0., if push { 0.42 } else { -0.10 } * self.d.leg, 0.]));
                self.step(k, at(0.10), at(0.36), [a[0], a[1], self.base.yaw + 18. * SIGN[k]], 0.07);
                let mut b = g.mix(&s, 0.6); for a in &mut b.arm { a[2] = 0.58 }
                self.key(at(0.28), &b, &quiet, Ease::Smooth);
                self.key(at(0.52), &s, &quiet, Ease::Smooth);
                // It strains: slow, uneven, never still.
                let long = hold.max(1.2 * pace);
                let n = (long / 0.45).ceil() as usize;
                for i in 1..=n { let mut v = s; let x = self.dice.within(-1., 1.) * much; v.hips[1] += if push { -0.03 } else { 0.03 } * (i % 2) as f32 * much; v.hips[2] -= 0.012 * (i % 2) as f32; v.chest[0] += 2.5 * x; v.chest[1] += 2. * x; v.head[0] += 3. * (i % 2) as f32; for a in &mut v.arm { a[2] += 0.015 * x } self.key(at(0.52) + long * i as f64 / n as f64, &v, &quiet, Ease::Smooth) }
                self.event(kind, at(0.52), Some(long), None);
                self.puff(t, at(0.52) + long, 0.4);
                let z = at(0.52) + long;
                self.step(k, z + 0.06, z + 0.36 * pace, v, 0.06);
                self.end_of(z, &s, pace, 0.);
                return Ok(());
            }
            "drink" => {
                let mut s = g; s.shoulder[r] = [6., 6.]; s.head = [-6., 0., 0.]; s.chest[0] -= 2.; s.arm[r][3] = 26.;
                self.reach(&mut s, r, [-0.10, 0.32, 0.12]);
                s.wrist[r] = [0., 0., 24.];
                let mut d = s; d.head = [-26., 0., 0.]; d.chest[0] -= 7.; self.reach(&mut d, r, [-0.10, 0.30, 0.22]); d.wrist[r] = [22., 0., 30.]; d.arm[r][3] = 58.;
                self.key(at(0.40), &s, &quiet, Ease::Smooth);
                self.key(at(0.62), &d, &quiet, Ease::Smooth);
                self.key(at(1.05) + hold, &d, &quiet, Ease::Smooth);
                self.key(at(1.25) + hold, &s, &quiet, Ease::Smooth);
                self.end_of(at(1.3) + hold, &s, pace, 0.);
                return Ok(());
            }
            "stretch" => {
                let mut s = g; s.hips[2] = 0.; s.pelvis[0] = -3.; s.chest = [-16., 0., 4.]; s.head = [-24., 0., 6.]; s.shoulder = [[18., -6.]; 2]; s.arm = [[56., 58., 0.95, 20.], [50., 66., 0.86, 40.]];
                self.key(at(0.30), &g.before(&s, 0.12), &quiet, Ease::Smooth);
                self.key(at(0.95), &s, &Lag { arm: [0.12, 0.05], ..quiet }, Ease::Smooth);
                self.fingers(0, at(0.8), "spread", 1.); self.fingers(1, at(0.8), "fist", 1.);
                let mut o = s; o.chest[2] = -6.; o.chest[0] = -18.;
                self.key(at(1.5), &o, &quiet, Ease::Smooth);
                end = 1.7; last = o;
            }
            "taunt" => {
                let mut s = g; s.hips = [0., -0.04, -0.03]; s.chest = [-10., 0., 0.]; s.head = [-10., 0., 7.]; s.shoulder = [[4., -8.]; 2]; s.arm[0] = [74., -22., 0.90, 10.]; if !self.stance.aims[1] { s.arm[r] = [74., -22., 0.90, 10.]; s.wrist[r] = [-16., 0., -84.] } else { s.arm[r][0] += 44.; s.arm[r][1] += 10.; s.arm[r][2] = 0.86 } s.wrist[0] = [-16., 0., -84.];
                self.key(at(0.14), &g.before(&s, 0.15), &quiet, Ease::Smooth);
                self.fingers(0, at(0.4), "open", 1.); self.fingers(1, at(0.4), "open", 1.);
                self.key(at(0.44), &g.mix(&s, 1.04), &quiet, Ease::Smooth);
                let mut o = s; o.head = [-4., 0., -6.]; o.arm[0][1] -= 5.; 
                self.key(at(0.85), &o, &quiet, Ease::Smooth);
                self.key(at(1.05), &s, &quiet, Ease::Smooth);
                end = 1.15; last = s;
            }
            "shoot" => {
                // The shot is through it before it knows: the hand, the arm, the shoulder, the chest.
                let n = count as usize;
                for i in 0..n {
                    let a = 0.06 + 0.34 * i as f64;
                    self.key(at(a), &g, &TOGETHER, Ease::In);
                    self.event("shot", at(a), None, self.d.arms[self.side(r)].map(|a| a[2]));
                    let mut s = g; s.arm[r][1] += 9. * much; s.arm[r][2] *= 1. - 0.09 * much; s.shoulder[r][0] += 5. * much; s.shoulder[r][1] -= 7. * much; s.chest[0] -= 5. * much; s.chest[1] -= 4. * much; s.head[0] += 1.5; s.hips[1] += 0.012 * much;
                    s.aim(r, [0., 0.33 * much, 1.], [0., -1., 0.33 * much]); s.arm[0][1] += 8. * much; s.arm[0][2] *= 1. - 0.08 * much;
                    self.key(at(a + 0.05), &s, &Lag { hips: 0.05, pelvis: 0.04, chest: 0.03, head: 0.03, shoulder: 0.01, arm: [0.; 2], wrist: [0.; 2] }, Ease::Smooth);
                    self.key(at(a + 0.20), &s.mix(&g, 1.06), &Lag { chest: 0.03, hips: 0.04, ..TOGETHER }, Ease::Smooth);
                    self.key(at(a + 0.32), &g, &TOGETHER, Ease::Smooth);
                }
                self.now = at(0.06 + 0.34 * n as f64 + 0.1) + hold;
                self.key(self.now, &g, &TOGETHER, Ease::Stop);
                return Ok(());
            }
            _ => {
                // Something at its belt, something into the thing it holds.
                let mut a = g; a.arm[r] = [-6., -22., 0.60, 24.]; a.head = [22., 4., 0.]; if self.stance.aims[1] { a.aim(r, [-0.35, 0.35, 0.87], [0.45, -0.85, 0.25]) } a.arm[0] = [58., -74., 0.80, 14.];
                let mut b = a; b.arm[0] = [-22., -34., 0.60, 20.]; b.wrist[0] = [0., 0., -60.];
                let mut c = b; c.arm[0][1] += 7.; c.arm[r][1] -= 3.;
                self.key(at(0.34), &a, &quiet, Ease::Smooth); self.fingers(0, at(0.4), "cup", 1.);
                self.key(at(0.76), &b, &quiet, Ease::Smooth);
                self.key(at(0.88), &c, &TOGETHER, Ease::Smooth);
                self.event("reload", at(0.88), None, self.d.arms[self.side(0)].map(|a| a[2]));
                end = 1.0; last = b;
            }
        }
        self.end_of(at(end), &last, pace, hold);
        Ok(())
    }

    /// Held, and back to how it stands.
    fn end_of(&mut self, t: f64, last: &Set, pace: f64, hold: f64) {
        let g = self.stance.set;
        if hold > 0.05 { self.key(t + hold, last, &TOGETHER, Ease::Smooth) }
        let t = t + hold;
        let mut mid = last.mix(&g, 0.55);
        for k in 0..2 { if last.arm[k][1] > -30. { mid.arm[k][2] = mid.arm[k][2].min(0.82) } }
        self.key(t + 0.26 * pace, &mid, &EASILY, Ease::Smooth);
        let mut over = last.mix(&g, 1.04);
        over.aim = g.aim;
        self.key(t + 0.52 * pace, &over, &EASILY, Ease::Smooth);
        self.now = t + 0.74 * pace;
        self.key(self.now, &g, &EASILY, Ease::Stop);
        self.close(t + 0.45 * pace);
        for k in 0..2 { self.plant(k, self.now) }
        let _ = axis;
        let _ = (FRONT, TOP);
    }
}
