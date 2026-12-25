//! Where a garment has more cloth than the body it is on needs just now. A sleeve is cut for a bent
//! arm and a leg for a bent knee, both longer than they have to be, and what is over lies in folds:
//! a stack above the cuff, a few across the elbow, slanting ones where the limb has turned in it.
//! The cloth is cut that much longer there, and the fall makes the folds.
//! A third longer is no more than real clothes have: half of it is taken up by how they stand off the body.

use super::solve::*;
use serde::{Deserialize, Serialize};

#[derive(Serialize, Deserialize)]
pub struct Slack {
    /// Each limb's middle, and whether it is a leg.
    limbs: Vec<([V; 3], bool)>,
    /// How far along them it goes: a sleeve and a trouser leg.
    ends: [f64; 2],
    /// How high the waist and the shoulders are, for what hangs from the shoulders.
    trunk: Option<[f64; 2]>,
    folds: f64,
    seed: u32,
    apron: bool,
    #[serde(skip)]
    creases: Vec<Crease>,
}

/// One fold: where it starts, on a trunk or a limb laid flat, how it runs from there and how it stands.
struct Crease {
    on: usize,
    /// Metres round, 0 in front, and how high it is; of a limb how far down it.
    from: [f64; 2],
    way: [f64; 2],
    long: f64,
    /// How far it bows, a share of its length.
    bend: f64,
    wide: [f64; 2],
    high: f64,
    /// Which of its sides is the steep one.
    lean: f64,
    /// It goes on to the hem, deeper all the way, as cloth does that hangs free.
    grows: bool,
    fine: bool,
}

const TRUNK: usize = usize::MAX;

fn ease(x: f64) -> f64 { let x = x.clamp(0., 1.); x * x * (3. - 2. * x) }

/// Where folds start: under the arms, over the waist, between the shoulder blades and from the hips down; at the fork, the seat,
/// the knee and over the shoe; in the elbow and over the cuff.
/// `apron`: of one, that a strap and a band hold: from its upper corners, and across where who wears it bends and sits.
fn creases(limbs: &[([V; 3], bool)], trunk: Option<[f64; 2]>, ends: [f64; 2], apron: bool, seed: u32) -> Vec<Crease> {
    let mut o: Vec<Crease> = Vec::new();
    let mut n = seed.wrapping_mul(0x9e37_79b9);
    // -1 to 1, the same always.
    let mut any = move || { n = n.wrapping_mul(1_664_525).wrapping_add(1_013_904_223); let x = n ^ (n >> 15); f64::from(x.wrapping_mul(0x2c1b_3c6d) >> 8) / f64::from(1u32 << 23) - 1. };
    // One wide fold, and beside it narrow ones that run nearly as it does.
    let mut lay = |on: usize, k: f64, from: [f64; 2], way: [f64; 2], long: f64, bend: f64, wide: [f64; 2], high: f64, grows: bool| {
        let deg = any() * 0.14;
        let (s, c) = deg.sin_cos();
        let l = way[0].hypot(way[1]);
        let way = [(way[0] * c - way[1] * s) / l, (way[0] * s + way[1] * c) / l];
        let from = [(from[0] + any() * 0.012) * k, from[1] + any() * 0.010 * k];
        // Of a trunk the cloth is wide and free, and has more to spare than round a leg.
        let free = on == TRUNK && !grows && !apron;
        let (long, high) = (long * k * (1. + any() * 0.22) * if free { 1.25 } else { 1. }, high * k * (1. + any() * 0.3) * if free { 1.75 } else if grows || apron { 1.5 } else { 2.2 });
        let lean = if any() > 0. { 1. } else { -1. };
        o.push(Crease { on, from, way, long, bend: bend + any() * 0.05, wide: wide.map(|w| w * k), high, lean, grows, fine: false });
        for i in 0..3 {
            let (s, c) = (any() * 0.45).sin_cos();
            let off = (any() * 1.3 + (f64::from(i) - 1.) * 1.1) * wide[1] * k;
            let from = [from[0] - way[1] * off + way[0] * long * 0.25 * (1. + any()), from[1] + way[0] * off + way[1] * long * 0.25 * (1. + any())];
            o.push(Crease { on, from, way: [way[0] * c - way[1] * s, way[0] * s + way[1] * c], long: long * (0.55 + 0.25 * any()), bend: any() * 0.09, wide: [0.0075 * k, 0.0105 * k], high: 0.0019 * k * (1. + 0.45 * any()), lean, grows: false, fine: true });
        }
    };
    if let (Some([waist, top]), true) = (trunk, apron) {
        let k = top / 1.45;
        let w = waist;
        for s in [1., -1.] {
            lay(TRUNK, k, [s * 0.095, top - 0.10 * k], [-s * 0.75, -1.], 0.17, 0.05, [0.012, 0.024], 0.0070, false);
            lay(TRUNK, k, [s * 0.150, w + 0.075 * k], [-s, -0.22], 0.14, 0.09, [0.012, 0.019], 0.0065, false);
            lay(TRUNK, k, [s * 0.165, w - 0.045 * k], [-s, -0.75], 0.20, 0.07, [0.014, 0.026], 0.0080, false);
            lay(TRUNK, k, [s * 0.190, w - 0.120 * k], [-s, -0.35], 0.21, 0.08, [0.014, 0.024], 0.0075, false);
        }
        lay(TRUNK, k, [-0.10, w + 0.035 * k], [1., 0.05], 0.18, -0.08, [0.012, 0.018], 0.0065, false);
        for (r, z) in [(-0.17, 0.10), (-0.05, 0.16), (0.07, 0.09), (0.18, 0.14)] { lay(TRUNK, k, [r, w - z * k], [0.05, -1.], 0.42, 0.03, [0.018, 0.040], 0.018, true) }
        return o;
    }
    if let Some([waist, top]) = trunk {
        let k = top / 1.45;
        let side = std::f64::consts::FRAC_PI_2 * 0.17;
        let w = waist;
        for s in [1., -1.] {
            let arm = |r: f64, down: f64| [s * (side + r), top - down * k];
            // From under each arm over the chest and the back.
            lay(TRUNK, k, arm(-0.035, 0.125), [-s, 0.12], 0.13, -0.05, [0.013, 0.024], 0.0080, false);
            lay(TRUNK, k, arm(-0.030, 0.155), [-s, -0.55], 0.19, 0.06, [0.013, 0.028], 0.0105, false);
            lay(TRUNK, k, arm(-0.020, 0.185), [-s * 0.7, -1.], 0.22, 0.05, [0.014, 0.030], 0.0095, false);
            lay(TRUNK, k, arm(0.035, 0.130), [s, -0.15], 0.15, 0.05, [0.013, 0.026], 0.0090, false);
            lay(TRUNK, k, arm(0.030, 0.165), [s, -0.8], 0.24, -0.06, [0.014, 0.032], 0.0110, false);
            lay(TRUNK, k, arm(0.005, 0.200), [s * 0.12, -1.], 0.18, 0.04, [0.013, 0.026], 0.0085, false);
            // Where the side sinks on itself over the waist, each lower at its front end.
            lay(TRUNK, k, [s * (side + 0.045), w + 0.085 * k], [-s, -0.30], 0.15, 0.10, [0.013, 0.018], 0.0085, false);
            lay(TRUNK, k, [s * (side + 0.070), w + 0.035 * k], [-s, -0.12], 0.19, 0.09, [0.014, 0.019], 0.0100, false);
            // The lowest lies over the hips, where a shirt ends and has less to sink.
            let (z, h) = if ends[1] > 0.3 { (-0.010, 0.0080) } else { (0.005, 0.0055) };
            lay(TRUNK, k, [s * (side + 0.020), w + z * k], [-s, 0.18], 0.14, 0.08, [0.013, 0.018], h, false);
            // In the small of the back.
            lay(TRUNK, k, [s * (side * 2. - 0.02), w + 0.060 * k], [-s, 0.22], 0.15, -0.10, [0.013, 0.020], 0.0085, false);
        }
        lay(TRUNK, k, [side * 2. - 0.07, w + 0.020 * k], [1., 0.05], 0.15, -0.12, [0.014, 0.020], 0.0090, false);
        // From the hips it hangs in waves, deeper and wider to its hem; what ends there, as a shirt does, hardly.
        let hangs = 0.10 + 0.90 * ease(ends[1] / 0.4);
        for i in 0..12 {
            let r = (f64::from(i) + 0.5) / 12. * 4. * side - 2. * side;
            lay(TRUNK, k, [r, w - 0.07 * k], [0., -1.], 0.60, 0.02, [0.020, 0.042], 0.022 * hangs, true);
        }
    }
    for (i, (l, leg)) in limbs.iter().enumerate() {
        let (up, all) = (len(sub(l[1], l[0])), len(sub(l[1], l[0])) + len(sub(l[2], l[1])));
        let k = all / if *leg { 0.85 } else { 0.55 };
        let quarter = std::f64::consts::FRAC_PI_2 * if *leg { 0.081 } else { 0.047 };
        if *leg {
            // From the fork they run out over the thigh, and under the seat to its back.
            lay(i, k, [-quarter * 0.85, 0.075 * k], [1., -0.45], 0.13, 0.05, [0.010, 0.019], 0.0070, false);
            lay(i, k, [-quarter * 0.90, 0.095 * k], [1., 0.10], 0.15, 0.06, [0.010, 0.021], 0.0085, false);
            lay(i, k, [-quarter * 0.90, 0.120 * k], [1., 0.75], 0.16, 0.05, [0.010, 0.022], 0.0075, false);
            lay(i, k, [-quarter * 1.15, 0.115 * k], [-1., -0.15], 0.14, -0.07, [0.011, 0.020], 0.0050, false);
            lay(i, k, [-quarter * 1.15, 0.150 * k], [-1., 0.45], 0.15, -0.05, [0.011, 0.022], 0.0050, false);
            lay(i, k, [quarter * 0.9, 0.120 * k], [-0.55, 1.], 0.24, 0.05, [0.014, 0.026], 0.0055, false);
            // Behind the knee they lie across, and from its sides they are drawn to its front.
            for (z, h) in [(-0.045, 0.0075), (-0.005, 0.0105), (0.035, 0.0085)] { lay(i, k, [quarter * 1.25, up + z * k], [1., 0.12], 0.155, 0.10, [0.011, 0.015], h, false) }
            lay(i, k, [quarter * 1.1, up + 0.030 * k], [-1., 0.40], 0.13, 0.08, [0.011, 0.018], 0.0075, false);
            lay(i, k, [-quarter * 1.1, up + 0.045 * k], [1., 0.30], 0.12, 0.08, [0.011, 0.018], 0.0070, false);
            lay(i, k, [quarter * 1.1, up - 0.030 * k], [-1., -0.75], 0.13, 0.05, [0.011, 0.019], 0.0060, false);
            // Down the thigh and the shin it is drawn from one side to the other, long and shallow, as the limb turns in it.
            lay(i, k, [quarter * 0.75, 0.190 * k], [-0.42, 1.], 0.21, 0.05, [0.015, 0.027], 0.0085, false);
            lay(i, k, [-quarter * 0.35, 0.170 * k], [0.30, 1.], 0.19, -0.05, [0.014, 0.025], 0.0075, false);
            lay(i, k, [quarter * 1.55, 0.170 * k], [-0.15, 1.], 0.22, 0.04, [0.015, 0.027], 0.0085, false);
            lay(i, k, [-quarter * 1.55, 0.200 * k], [0.12, 1.], 0.20, 0.04, [0.014, 0.025], 0.0075, false);
            lay(i, k, [quarter * 0.55, up + 0.080 * k], [-0.32, 1.], 0.25, 0.05, [0.014, 0.027], 0.0095, false);
            lay(i, k, [-quarter * 0.60, up + 0.100 * k], [0.34, 1.], 0.23, 0.06, [0.014, 0.025], 0.0085, false);
            lay(i, k, [-quarter * 1.50, up + 0.090 * k], [-0.25, 1.], 0.23, -0.05, [0.014, 0.027], 0.0085, false);
            lay(i, k, [quarter * 1.4, up + 0.110 * k], [0.25, 1.], 0.20, 0.06, [0.013, 0.022], 0.0060, false);
        } else {
            for z in [-0.03, 0., 0.03] { lay(i, k, [-quarter * 0.4, up + z * k], [1., 0.25], 0.10, 0.10, [0.010, 0.014], 0.0060, false) }
            for z in [0.03, 0.06, 0.10] { lay(i, k, [-quarter, z * k], [0.7, 1.], 0.10, 0.05, [0.010, 0.016], 0.0060, false) }
        }
        // Over the shoe and over the cuff it is a stack.
        if ends[usize::from(*leg)] > 0.8 {
            for (j, z) in [0.015, 0.045, 0.080, 0.120, 0.165].into_iter().enumerate() {
                let s = if j % 2 == 0 { 1. } else { -1. };
                lay(i, k, [quarter * (1.3 * f64::from(j as u32) - 1.9), all - z * k], [s, 0.22 * s], 0.17, 0.08, [0.011, 0.016], 0.0095 * (1. - z * 2.6), false);
            }
        }
    }
    o
}

/// How wide and round the folds of a cloth are, by how it bends: 1 for linen.
pub fn heavy(bend: f64) -> f64 { (bend / 4e-5).powf(1. / 6.).clamp(0.7, 1.4) }

fn bump(t: f64, at: f64, wide: f64) -> f64 { let x = (t - at) / wide; (-x * x).exp() }

/// -1 to 1, slowly from place to place.
fn noise(p: V, size: f64, seed: u32) -> f64 {
    crate::tex::noise::smooth(p.map(|x| (x / size) as f32), seed, [0; 3]) as f64
}

impl Slack {
    pub fn new(arms: &[[V; 3]], legs: &[[V; 3]], ends: [f64; 2], trunk: Option<[f64; 2]>, folds: f64) -> Slack {
        let limbs: Vec<([V; 3], bool)> = arms.iter().map(|l| (*l, false)).chain(legs.iter().map(|l| (*l, true))).collect();
        let creases = creases(&limbs, trunk, ends, false, 5);
        Slack { limbs, ends, trunk, folds, seed: 5, apron: false, creases }
    }

    /// As it was, from what is kept of it: its folds are laid out anew.
    pub fn again(kept: &serde_json::Value) -> Option<Slack> {
        let s: Slack = serde_json::from_value(kept.clone()).ok()?;
        Some(Slack { creases: creases(&s.limbs, s.trunk, s.ends, s.apron, s.seed), ..s })
    }

    /// Of what is tied on in front of the trunk, from its waist to the shoulders.
    pub fn apron(waist: f64, top: f64, folds: f64) -> Slack {
        let trunk = Some([waist, top]);
        Slack { limbs: Vec::new(), ends: [0.; 2], trunk, folds, seed: 9, apron: true, creases: creases(&[], trunk, [0.; 2], true, 9) }
    }

    /// Whether its sleeves end in the air: with no cuff on a wrist to stack on they fell smooth, and get their folds as a trunk does.
    pub fn short(&self) -> bool { (0.25..0.8).contains(&self.ends[0]) }

    /// Whether it says how much longer the cloth is cut, too.
    pub fn cut(&self) -> bool { !self.limbs.is_empty() }

    /// Which way a point falls. A sleeve falls along its arm, as it does when that hangs, which is how
    /// it is seen most: with the arms held off, as a body is made, all of it would hang under them and
    /// draw the armholes down to the elbows.
    pub fn pull(&self, p: V, arm: bool) -> V {
        const DOWN: V = [0., 0., -1.];
        if !arm { return DOWN }
        let near = self.limbs.iter().filter(|l| !l.1).map(|(l, _)| { let (t, q) = super::fit::along(l, p); (len(sub(p, q)), t, l) }).min_by(|a, b| a.0.total_cmp(&b.0));
        let Some((_, t, l)) = near else { return DOWN };
        let k = ((t - 0.42) / 0.2).clamp(0., 1.);
        let axis = add(mul(unit(sub(l[1], l[0])), 1. - k), mul(unit(sub(l[2], l[1])), k));
        let s = (t / 0.16).clamp(0., 1.);
        unit(add(mul(DOWN, 1. - s), mul(axis, s)))
    }

    /// How far out a place stands in a fold, metres, less than 0 in the hollow beside one. What cloth has to spare falls straight
    /// where nothing under it holds it up, and what lies on a thigh is drawn smooth by its own weight: there no folds come of
    /// themselves, and they are laid in where they start on real clothes. `heavy`: how wide and round they are, 1 for linen;
    /// `fine`: the narrow ones between them, for the picture the light falls on; `arm`: it is of a sleeve, whose wide ones fell where it is long.
    pub fn stands(&self, p: V, heavy: f64, arm: bool, fine: bool) -> f64 {
        if self.folds <= 0. || arm && !fine && !self.short() { return 0. }
        let mut ends = 1.;
        let (on, at, round) = match (self.trunk, arm) {
            (Some([_, top]), false) if !self.limbs.iter().any(|l| l.1 && p[2] < l.0[0][2] - 0.08) => { let r = 0.17 * top / 1.45; (TRUNK, [(p[0] / 1.35).atan2(-p[1]) * r, p[2]], r) }
            _ => {
                let near = self.limbs.iter().enumerate().filter(|(_, l)| l.1 != arm).map(|(i, (l, _))| { let (t, q) = super::fit::along(l, p); (len(sub(p, q)), t, q, i) }).min_by(|a, b| a.0.total_cmp(&b.0));
                let Some((_, t, q, i)) = near else { return 0. };
                let (l, leg) = &self.limbs[i];
                let end = self.ends[usize::from(*leg)];
                let free = if end < 0.8 { ease((end - 0.06 - t) / 0.12) } else { 1. };
                if free <= 0. { return 0. }
                let v = sub(p, q);
                let long = len(sub(l[1], l[0])) + len(sub(l[2], l[1]));
                let r = long * if *leg { 0.095 } else { 0.085 };
                // 0 is in front and more is outward, on either side. An arm is held off, so its outer side is its upper.
                let out = if *leg { v[0] * l[1][0].signum() } else { v[2] };
                // Over the hips other cloth lies on it, and in an armpit the arm that comes down has no room for a wide one.
                ends = free * if *leg { ease((t * long / r * 0.081 - 0.02) / 0.10) } else if !fine { ease((t - 0.32) / 0.12) } else { 1. };
                (i, [out.atan2(-v[1]) * r, t * long], r)
            }
        };
        let whole = std::f64::consts::TAU * round;
        let (mut up, mut down) = (0f64, 0f64);
        for (i, c) in self.creases.iter().enumerate().filter(|(_, c)| c.on == on && c.fine == fine) {
            // Thick cloth has fewer of them.
            if heavy > 1.12 && i / 4 % 5 == 3 { continue }
            let mut v = [at[0] - c.from[0], at[1] - c.from[1]];
            if v[0] > whole / 2. { v[0] -= whole } else if v[0] < -whole / 2. { v[0] += whole }
            let s = (v[0] * c.way[0] + v[1] * c.way[1]) / c.long;
            if !(0. ..1.6).contains(&s) || s > 1. && !c.grows { continue }
            let wide = (c.wide[0] + (c.wide[1] - c.wide[0]) * s) * heavy;
            let x = (v[1] * c.way[0] - v[0] * c.way[1] - c.bend * c.long * 4. * s * (1. - s).max(-0.2)) / wide * c.lean;
            if x.abs() > 2.2 { continue }
            // An open front hangs straight by its edges.
            let much = c.high * if c.grows { s * (2. - s).min(1.1) * ease((at[0].abs() - 0.035) / 0.07) } else { ease(s / 0.22) * ease((1. - s) / 0.65) };
            // Steep on the one side, where it lies over a hollow, and long on the other.
            let of = |x: f64| { let y = 1. - x * x; if y > 0. { y * y } else { 0. } };
            up += (much * of(if x < 0. { x / 0.55 } else { x / 1.25 })).powi(3);
            down = down.max(much * 0.4 * of((x + 0.95) / 0.7));
        }
        let much = match self.trunk { Some([_, top]) if on == TRUNK => ease((top - 0.035 * top / 1.45 - p[2]) / (0.06 * top / 1.45)), _ => 1. }; // a collar lies on what is under it
        (up.cbrt() - down) * much * ends * self.folds.min(1.4).sqrt() * heavy.sqrt()
    }

    /// How much longer a side is cut than it is on the body. Cloth pulled out one way lies in folds
    /// across that way, so each place has ways it is longer in, and by how much.
    pub fn side(&self, a: V, b: V, arm: bool) -> f64 {
        let (e, p) = (sub(b, a), mul(add(a, b), 0.5));
        let l = len(e).max(1e-12);
        let near = self.limbs.iter().filter(|l| l.1 || arm).map(|(l, leg)| { let (t, q) = super::fit::along(l, p); (len(sub(p, q)), t, q, l, *leg) }).min_by(|a, b| a.0.total_cmp(&b.0));
        let mut ways: [(V, f64); 5] = [([0.; 3], 0.); 5];
        match near {
            Some((_, t, q, l, leg)) => {
                let (up, low) = (sub(l[1], l[0]), sub(l[2], l[1]));
                let knee = len(up) / (len(up) + len(low));
                let axis = unit(if t < knee { up } else { low });
                let ring = unit(cross(axis, sub(p, q)));
                let own = self.seed + if l[1][0] > 0. { 40 } else { 80 };
                let mirror = if l[1][0] > 0. { 1. } else { -1. };
                let slant = |deg: f64| { let (s, c) = deg.to_radians().sin_cos(); add(mul(axis, c), mul(ring, s)) };
                // Here more, there less, and in patches that lean one way and the other.
                let more = |k: u32| (0.7 + 0.9 * noise(p, 0.10, own + k)).max(0.15);
                let lean = |size: f64, k: u32| (noise(p, size, own + k) * 2.6).clamp(-1., 1.);
                // Folds lie on what holds them up. A short sleeve ends in the air, and hangs smooth.
                let end = self.ends[usize::from(leg)];
                let free = if end > 0.8 { 1. } else { ((end - t) / 0.2).clamp(0., 1.) * (end * 1.2).min(1.) };
                if leg {
                    // From the fork they run out over the thigh.
                    let fork = add(l[0], [-l[0][0] * 0.8, 0., -0.07]);
                    let far = sub(p, fork);
                    ways[0] = (axis, 0.02);
                    ways[1] = (unit(cross(sub(p, q), far)), 0.22 * bump(len(far), 0.06, 0.12) * more(1));
                    ways[2] = (slant(38. * lean(0.09, 2)), 0.12 * bump(t, knee + 0.01, 0.08) * more(3));
                    ways[3] = (slant(24. * lean(0.10, 4)), 0.05 * bump(t, 0.90, 0.10) * more(5));
                    ways[4] = (slant(-55. * mirror), 0.10 * bump(t, 0.28, 0.16) * more(6));
                } else {
                    ways[0] = (axis, 0.03);
                    ways[1] = (slant(40. * mirror), 0.20 * bump(t, 0.2, 0.15) * more(1));
                    ways[2] = (slant(40. * lean(0.08, 2)), 0.20 * bump(t, knee, 0.10) * more(3));
                    ways[3] = (slant(24. * lean(0.09, 4)), 0.17 * bump(t, 0.95, 0.12) * more(5));
                    ways[4] = (ring, 0.02);
                }
                ways.iter_mut().for_each(|w| w.1 *= free);
            }
            None => {
                let Some([waist, top]) = self.trunk else { return 1. };
                let t = (p[2] - waist) / (top - waist).max(0.1);
                let out = [p[0], p[1], 0.];
                let ring = unit(cross([0., 0., 1.], out));
                let more = |k: u32| (0.7 + 0.9 * noise(p, 0.13, self.seed + k)).max(0.15);
                // From under the arms they run to the waist; over that the cloth stands in folds that go up from it.
                let side = [p[0].signum() * 0.19 * (top / 1.45), p[1] * 0.5, top - 0.14];
                let far = sub(p, side);
                let drawn = if self.ends[0] > 0.8 { 1. } else { 0.5 };
                ways[0] = (unit(cross(out, far)), 0.28 * drawn * bump(len(far), 0.08, 0.13) * more(1));
                ways[1] = (ring, 0.18 * bump(t, 0.02, 0.22) * more(2));
                ways[2] = ([0., 0., 1.], 0.13 * bump(t, 0.05, 0.22) * more(3));
            }
        }
        let grown: f64 = ways.iter().map(|(way, by)| { let x = dot(e, *way); let k = 1. + by * self.folds; (k * k - 1.) * x * x }).sum();
        (l * l + grown).max(l * l * 0.25).sqrt() / l
    }
}
