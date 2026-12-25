//! What a body does when nothing hits it: stands and lives, looks at things, speaks with its hands.

use super::super::manner::Manner;
use super::super::math::{axis, turn};
use super::doll::*;
use super::{toward, Play, Show};
use crate::recipe::Ease;
use relay_mesh::math::{add, lerp, sub, V3};

pub const GESTURES: [&str; 28] = ["wave", "point", "bow", "nod", "shake", "shrug", "cheer", "clap", "beckon", "salute", "pray", "talk", "think", "laugh", "cast", "throw", "pick", "place", "lift", "set_down", "push", "pull", "drink", "stretch", "taunt", "shoot", "reload", "loose"];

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
        let own = Manner::of(Some(&self.style));
        let hard = match self.style.as_str() { "wounded" => 0.7, "tired" | "scared" => 0.55, "angry" => 0.45, "drunk" | "old" => 0.2, _ => 0. };
        if hard > 0. { self.breath = vec![(0., [hard], Ease::Hold)] }
        // One that is not sure of its feet is never still on them.
        if own.wander > 0. { self.drift = vec![(0., [1. + 4. * own.wander as f32], Ease::Hold)] }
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
        // One that is wary looks further round, and one at its ease hardly turns its head.
        let far = 1. + 0.7 * Manner::of(Some(&self.style)).look as f32;
        let (turn_, down) = (self.dice.within(9., 24.) * far * much * m, self.dice.within(-2., 6.) * much);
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
    pub(super) fn reach(&self, s: &mut Set, k: usize, p: V3) -> f32 {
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
        let usual = match kind { "nod" | "shake" => 0.9, "point" | "salute" => 0.9, "bow" => 1.6, "cast" => 1.5, "throw" => 1.2, "pick" | "place" => 1.7, "lift" => 2.3, "set_down" => 2.1, "cheer" | "wave" | "clap" | "talk" => 1.8, "shoot" => 0.6, _ => 1.4 };
        let pace = p.seconds.map_or(self.d.slow, |s| ((s - p.hold) / usual).max(0.15));
        let at = |x: f64| t + x * pace;
        let hold = p.hold;
        if let Some(s) = super::scores::of(kind) {
            if let Some(a) = &p.at { let v = self.place(a, "gesture() `at`")?; let y = toward(self.base.at, v); let l = self.s(0.4); self.face(y, l) }
            // Its last pose is on the way home already.
            let pace = p.seconds.map_or(self.d.slow, |x| ((x - hold) / (s.long + 0.5)).max(0.15));
            let (end, last) = self.score(s, pace, hold, p.count as usize, much);
            self.end_of(end, &last, pace * 0.68, 0.);
            return Ok(());
        }
        let quiet = Lag { hips: -0.05, pelvis: -0.04, chest: -0.01, head: 0., shoulder: 0., arm: [0.03, 0.02], wrist: [0.08, 0.06] };
        // Hands that are put at a place are there by the body as it is told.
        self.along = (kind == "talk").then_some(g);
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
            "point" => {
                let to = p.at.as_ref().map(|a| self.place(a, "gesture() `at`")).transpose()?;
                let own = |s: &Self, v: V3| { let q = s.base.own(v); let m = if s.other { -1. } else { 1. }; [q[0] * m, q[1], q[2]] };
                let mut s = g;
                // From the feet: it gathers a little, goes over the other leg and turns that shoulder after what it means.
                s.shoulder[r] = [6., 12.]; s.pelvis[1] += 7.; s.chest[0] += 3.; s.chest[1] += 12.; s.chest[2] += 2.; s.hips[1] -= 0.030; s.hips[0] += 0.026; s.hips[2] -= 0.004;
                if !(self.stance.aims[0] || self.d.armed(self.side(0))) { s.arm[0][0] += 10.; s.arm[0][1] += 9.; s.arm[0][2] *= 0.93; s.arm[0][3] += 8. }
                let mut a = g; a.hips[2] -= 0.012; a.hips[0] -= 0.010; a.chest[0] += 2.; a.chest[1] -= 6.; a.shoulder[r][0] -= 3.; a.arm[r][2] *= 0.92; a.head[0] += 3.;
                self.key(at(0.09), &a, &TOGETHER, Ease::Smooth);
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
                let mut o = s; o.arm[r][1] += 3.; o.shoulder[r][1] += 2.; o.chest[0] += 2.; o.chest[1] += 3.; o.hips[1] -= 0.008;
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
            "clap" => {
                let n = count.max(4) as usize;
                let pose = |sh: &Self, wide: f32| { let mut s = g; s.shoulder = [[4., 6.]; 2]; for k in 0..2 { s.aim(k, [0.12, 0.42, 0.90], [0.42, -0.82, 0.38]); sh.reach(&mut s, k, [SIGN[k] * (0.045 + wide), 0.50 - 0.1 * wide, -0.20]); sh.d.ease(k, &mut s); sh.reach(&mut s, k, [SIGN[k] * (0.045 + wide), 0.50 - 0.1 * wide, -0.20]); } s.head[0] += 2.; s };
                let (o, c) = (pose(self, 0.17), pose(self, 0.));
                self.fingers(0, at(0.2), "flat", 1.); self.fingers(1, at(0.2), "flat", 1.);
                for i in 0..n { self.key(at(0.30 + 0.26 * i as f64), &o, &quiet, Ease::Smooth); let x = at(0.41 + 0.26 * i as f64); self.key(x, &c, &TOGETHER, Ease::Smooth); self.event("clap", x, None, None) }
                end = 0.34 + 0.26 * n as f64; last = o;
            }
            "salute" => {
                let mut s = g;
                s.hips = [0., -0.012, 0.004]; s.pelvis = [0.; 3]; s.chest = [-6., 0., 0.]; s.head = [2., 0., 0.]; s.shoulder[r] = [8., 4.]; s.shoulder[0] = [0., -8.];
                if !(self.stance.aims[0] || self.d.armed(self.side(0))) { s.arm[0] = [14., -86., 0.985, 4.]; self.fingers(0, at(0.12), "salute", 1.) }
                let brow = |sh: &Self, s: &mut Set| { let h = sh.d.neck.last().map_or([0., 0., 0.2], |h| { let a = sh.d.arms[1].map_or([0.; 3], |a| sh.d.rest[a[0]].t); let q = sh.d.rest[*h].t; [0., 0., (q[2] - a[2]) / sh.d.arm] }); sh.reach(s, r, [-0.40, 0.18, h[2] + 0.14]) };
                s.arm[r][3] = 50.;
                s.aim(r, [0.10, -0.52, -0.84], [0.80, -0.10, 0.58]);
                brow(self, &mut s);
                let mut b = g.mix(&s, 0.4); b.arm[r] = [58., -20., 0.70, 40.]; b.hips[2] -= 0.010; b.chest[0] += 4.; b.head[0] += 3.;
                self.fingers(r, at(0.12), "salute", 1.);
                self.key(at(0.16), &b, &quiet, Ease::Smooth);
                // It snaps up to the brow, a little too far, and all of it is drawn up under it.
                let mut o = s; o.chest[0] -= 2.5; o.head[0] -= 2.; o.hips[2] += 0.004; brow(self, &mut o); o.arm[r][1] += 2.; o.shoulder[r][0] += 3.;
                self.key(at(0.31), &o, &Lag { wrist: [0.02, 0.01], ..quiet }, Ease::Smooth);
                self.key(at(0.44), &s, &TOGETHER, Ease::Smooth);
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
                    // What it says next it says with its weight on the other foot, and it leans to who hears it.
                    let lean = self.dice.within(0.4, 1.) * much;
                    s.hips[0] += 0.022 * m; s.hips[1] -= 0.014 * lean; s.pelvis[0] += 2. * lean; s.pelvis[2] += 1.5 * m;
                    s.chest[0] += if who == 2 { -4. } else { 5. } * lean; s.chest[1] += -8. * m; s.chest[2] += 3. * m;
                    s.head = [2. + self.dice.within(-6., 6.), self.dice.within(3., 12.) * if m == 0. { -1. } else { m }, 6. * m];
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
            "lift" | "set_down" => {
                // Something wide with both hands, from the floor to before its chest and back: `carry` is how it stands with it.
                let up = kind == "lift";
                let carry = super::stance::of("carry", &self.d, &self.style);
                if !up && self.stance.name != "carry" { self.stance = carry.clone(); if t > 0. { self.home(0.5 * self.d.slow) } }
                let t = self.now;
                let at = |x: f64| t + x * pace;
                let c = carry.set;
                let v = p.at.as_ref().map(|a| self.place(a, "gesture() `at`")).transpose()?.unwrap_or_else(|| self.base.point([0., -0.50 * self.d.leg, 0.13 * self.d.size]));
                let o = self.base.own(v);
                if o[1] > -0.02 { return Err(format!("gesture(\"{kind}\"): `at` is behind it: turn() to it first")) }
                // As far apart as it has its hands when it carries.
                let half = { let h = [0, 1].map(|k| self.hand_of(k, &c)); 0.5 * (h[0][0] - h[1][0]).hypot(h[0][1] - h[1][1]) };
                let side = |s: &Self, p: V3, more: f32| [0, 1].map(|k| { let kk = s.side(k); add(p, turn(s.base.q(), [(half + more * s.d.size) * SIGN[kk], 0., 0.])) });
                // How heavy it is: what `power` says, one a full crate.
                let much = much.min(1.6);
                let down = ((1.0 * self.d.leg - o[2]) / self.d.leg).clamp(0., 1.);
                let mut low = c;
                low.hips = [0., 0.17 * down, -0.46 * down]; low.pelvis = [36. * down, 0., 0.]; low.chest = [24. * down, 0., 0.]; low.head = [16. * down, 0., 0.];
                low.shoulder = [[-3., 9.]; 2];
                let mut short = 0f32;
                for k in 0..=10 {
                    let k = k as f32 / 10.;
                    if k > 0. { low.hips = [0., 0.17 * down - 0.08 * k, (-0.46 - 0.14 * k) * down]; low.pelvis[0] = (36. + 20. * k) * down; low.chest[0] = (24. + 20. * k) * down }
                    let to = side(self, v, 0.);
                    short = (0..2).map(|k| self.hand_at(k, &mut low, to[k])).fold(0., f32::max);
                    if short <= 0.01 * self.d.size { break }
                }
                if short > 0.02 * self.d.size { self.notes.push(format!("gesture(\"{kind}\") stays {:.0} cm short of `at`: stand it nearer", short * 100.)) }
                let mut wide = low;
                let to = side(self, v, 0.05);
                for k in 0..2 { self.hand_at(k, &mut wide, to[k]); }
                // Under the load: the legs drive while the back stays as it is, and it comes up close to the shins.
                let mut half_way = low.mix(&c, 0.5);
                half_way.hips = [0., 0.13, -0.24]; half_way.pelvis = [27. * down, 0., 0.]; half_way.chest = [15. * down, 0., 0.]; half_way.head = [-4., 0., 0.]; half_way.shoulder = [[-5., 7.]; 2];
                let to = side(self, self.base.point([0., -0.34 * self.d.leg, 0.5 * self.d.leg.max(o[2] * 2.)]), 0.);
                for k in 0..2 { self.hand_at(k, &mut half_way, to[k]); }
                // Leant back from it until it is over its feet.
                let mut over = c;
                over.hips = [0., -0.045 * much, 0.004]; over.pelvis[0] -= 4. * much; over.chest[0] -= 6. * much; over.head = [2., 0., 0.];
                for k in 0..2 { over.arm[k][1] += 3.; over.shoulder[k][0] += 3. }
                let hands = [0, 1].map(|k| self.d.arms[self.side(k)].map(|a| a[2]));
                if up {
                    let feet = [0, 1].map(|k| self.stood(self.side(k), carry.feet[k]));
                    for (k, a) in [(1, 0.04), (0, 0.20)] { let kk = self.side(k); if (feet[k][0] - self.spot[kk][0]).hypot(feet[k][1] - self.spot[kk][1]) > 0.02 * self.d.leg { self.step(kk, at(a), at(a + 0.20), feet[k], 0.05) } }
                    let mut b = g.mix(&wide, 0.5); for a in &mut b.arm { a[2] = 0.70 } b.head = [22., 0., 0.];
                    self.key(at(0.34), &b, &Lag { head: -0.12, ..quiet }, Ease::Smooth);
                    self.key(at(0.66), &wide, &quiet, Ease::Smooth);
                    self.key(at(0.80) + hold, &low, &TOGETHER, Ease::Smooth);
                    for k in 0..2 { self.fingers(k, at(0.30), "open", 1.); self.fingers(k, at(0.80) + hold, "cup", 1.); self.event("grab", at(0.80) + hold, None, hands[k]) }
                    // It takes the weight before that leaves the floor: arms long, shoulders drawn down.
                    let mut taut = low; taut.hips[2] += 0.035; taut.hips[1] += 0.02; taut.chest[0] -= 5.; taut.head[0] = -2.;
                    let to = side(self, v, 0.);
                    for k in 0..2 { taut.shoulder[k][0] -= 4.; self.hand_at(k, &mut taut, to[k]); }
                    let z = |x: f64| at(x * (1. + 0.10 * (f64::from(much) - 1.))) + hold;
                    self.key(z(1.00), &taut, &TOGETHER, Ease::Smooth);
                    self.key(z(1.32), &half_way, &Lag { chest: 0.04, head: -0.04, arm: [0.02; 2], ..TOGETHER }, Ease::Smooth);
                    self.key(z(1.66), &over, &Lag { chest: 0.03, arm: [0.03; 2], ..TOGETHER }, Ease::Smooth);
                    self.puff(t, z(1.7), 0.35 * much);
                    self.stance = carry;
                    self.end_of(z(1.70), &over, pace, 0.);
                } else {
                    self.key(at(0.20), &over, &quiet, Ease::Smooth);
                    self.key(at(0.58), &half_way, &Lag { head: -0.08, ..TOGETHER }, Ease::Smooth);
                    self.key(at(0.98), &low, &TOGETHER, Ease::Smooth);
                    self.key(at(1.08) + hold, &low, &TOGETHER, Ease::Smooth);
                    self.key(at(1.24) + hold, &wide, &quiet, Ease::Smooth);
                    for k in 0..2 { self.fingers(k, at(1.08) + hold, "cup", 1.); self.fingers(k, at(1.24) + hold, "open", 1.); self.event("release", at(1.08) + hold, None, hands[k]) }
                    self.stance = super::stance::of("relaxed", &self.d, &self.style);
                    let mut b = wide.mix(&self.stance.set, 0.55); for a in &mut b.arm { a[2] = 0.74 } b.head = [4., 0., 0.];
                    self.key(at(1.56) + hold, &b, &quiet, Ease::Smooth);
                    self.puff(t, at(1.2), 0.25 * much);
                    self.now = at(1.56) + hold;
                    self.home(0.62 * self.d.slow);
                    self.close(at(1.6) + hold);
                }
                return Ok(());
            }
            "pick" | "place" => {
                let v = p.at.as_ref().map(|a| self.place(a, "gesture() `at`")).transpose()?.unwrap_or_else(|| self.base.point([-0.10 * self.d.arm, -0.42 * self.d.leg, 0.06 * self.d.size]));
                let o = self.base.own(v);
                if o[1] > -0.02 { return Err(format!("gesture(\"{kind}\"): `at` is behind it: turn() to it first")) }
                // As far down as it must for the hand to be there: knees first, then the back.
                let down = ((1.05 * self.d.leg - o[2]) / self.d.leg).clamp(0., 1.);
                let mut s = g;
                s.hips = [0., 0.16 * down, -0.42 * down]; s.pelvis = [40. * down, 0., 0.]; s.chest = [34. * down, 10. + 12. * down, -7. * down]; s.head = [24. + 30. * down, 0., 0.];
                // The arm that does not reach goes down by its own knee.
                s.arm[0] = [40. - 18. * down, -40. - 28. * down, 0.62 + 0.08 * down, 24. - 10. * down]; s.wrist[r] = [10., 0., 60.];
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
                s.shoulder = [[4., if push { 14. } else { 12. }]; 2]; s.arm = [[2., if push { 2. } else { -14. }, if push { 0.84 } else { 0.92 }, 14.]; 2];
                if push { for k in 0..2 { s.aim(k, [0.95, 0., 0.3], [-0.2, -0.3, 0.93]); self.d.ease(k, &mut s) } self.fingers(0, at(0.2), "flat", 1.); self.fingers(1, at(0.2), "flat", 1.) } else { self.fingers(0, at(0.3), "fist", 1.); self.fingers(1, at(0.3), "fist", 1.) }
                let k = self.side(1);
                let v = self.spot[k];
                let a = self.base.point(add(self.base.own([v[0], v[1], 0.]), [0., if push { 0.42 } else { -0.10 } * self.d.leg, 0.]));
                self.step(k, at(0.10), at(0.36), [a[0], a[1], self.base.yaw + 18. * SIGN[k]], 0.07);
                let mut b = g.mix(&s, 0.6); for a in &mut b.arm { a[2] = 0.58 }
                self.key(at(0.28), &b, &quiet, Ease::Smooth);
                self.key(at(0.52), &s, &TOGETHER, Ease::Smooth);
                // It heaves: gathers itself, throws its weight into it, strains until that is spent. No two alike; its hands stay where they have hold.
                let long = hold.max(1.3 * pace);
                let n = (long / (0.66 * pace)).round().max(2.) as usize;
                let on = [0, 1].map(|k| self.hand_of(k, &s));
                let mut z = at(0.52);
                for i in 0..n {
                    let one = long / n as f64;
                    let p = much.min(1.5) * self.dice.within(0.75, 1.1);
                    let lean = SIGN[i % 2] * 2.5 * p;
                    let (mut a, mut b) = (s, s);
                    if push {
                        a.hips[1] += 0.045 * p; a.hips[2] -= 0.025 * p; a.pelvis[0] -= 3. * p; a.chest[0] -= 2. * p; a.head[0] -= 5. * p;
                        b.hips[1] -= 0.045 * p; b.hips[2] += 0.012 * p; b.pelvis[0] += 2. * p; b.chest[0] += 4. * p; b.head[0] += 9. * p;
                    } else {
                        a.hips[1] -= 0.055 * p; a.hips[2] += 0.015 * p; a.pelvis[0] += 6. * p; a.chest[0] += 5. * p; a.head[0] += 3. * p;
                        b.hips[1] += 0.012 * p; b.hips[2] -= 0.015 * p; b.pelvis[0] -= 1.5 * p; b.chest[0] -= 3. * p; b.head[0] -= 9. * p;
                    }
                    b.chest[1] += lean; b.chest[2] += lean * 0.6; b.head[1] -= lean * 0.6;
                    // What is left of it at its end.
                    let mut c = s.mix(&b, 0.55);
                    for v in [&mut a, &mut b, &mut c] { for (k, on) in on.iter().enumerate() { self.hand_at(k, v, *on); } }
                    self.key(z + 0.40 * one, &a, &TOGETHER, Ease::Smooth);
                    self.key(z + 0.64 * one, &b, &Lag { head: 0.05, ..TOGETHER }, Ease::Smooth);
                    z += one;
                    self.key(z, if i + 1 == n { &s } else { &c }, &TOGETHER, Ease::Smooth);
                }
                for (k, on) in on.iter().enumerate() { let k = self.side(k); self.held.push((at(0.52), at(0.52) + long, k, *on)) }
                self.event(kind, at(0.52), Some(long), None);
                self.puff(t, at(0.52) + long, 0.4);
                let z = at(0.52) + long;
                self.step(k, z + 0.06, z + 0.36 * pace, v, 0.06);
                self.end_of(z, &s, pace, 0.);
                return Ok(());
            }
            "drink" => {
                let mut s = g; s.shoulder[r] = [6., 6.]; s.head = [2., -4., 0.]; s.chest[0] -= 1.; s.chest[1] += 5.; s.hips[0] += 0.022; s.hips[1] -= 0.006; s.pelvis[2] += 2.; s.chest[2] -= 2.; s.arm[r][3] = 26.;
                self.reach(&mut s, r, [-0.10, 0.32, 0.12]);
                s.wrist[r] = [0., 0., 24.];
                let mut d = s; d.head = [-24., 0., 0.]; d.chest[0] -= 9.; d.hips[1] -= 0.022; d.hips[0] += 0.008; d.shoulder[r][0] += 4.; self.reach(&mut d, r, [-0.10, 0.30, 0.22]); d.wrist[r] = [22., 0., 30.]; d.arm[r][3] = 58.;
                self.key(at(0.40), &s, &quiet, Ease::Smooth);
                self.key(at(0.62), &d, &quiet, Ease::Smooth);
                // Drunk in draughts, the head a little further back with each.
                for i in 0..(((0.43 * pace + hold) / (0.34 * pace)) as i32).max(1) {
                    let mut e = d; e.head[0] -= 2. + 1.5 * f32::from(i.min(3) as i16); e.chest[0] -= 1.; e.hips[2] += 0.002; self.reach(&mut e, r, [-0.10, 0.30, 0.225]); e.wrist[r] = d.wrist[r]; e.arm[r][3] = d.arm[r][3];
                    let z = at(0.62) + 0.34 * pace * f64::from(i);
                    self.key(z + 0.12 * pace, &e, &quiet, Ease::Smooth);
                    self.key(z + 0.24 * pace, &d.mix(&e, 0.4), &quiet, Ease::Smooth);
                }
                self.key(at(1.25) + hold, &s, &quiet, Ease::Smooth);
                self.end_of(at(1.3) + hold, &s, pace, 0.);
                return Ok(());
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
