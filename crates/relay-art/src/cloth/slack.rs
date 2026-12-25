//! Where a garment has more cloth than the body it is on needs just now. A sleeve is cut for a bent
//! arm and a leg for a bent knee, both longer than they have to be, and what is over lies in folds:
//! a stack above the cuff, a few across the elbow, slanting ones where the limb has turned in it.
//! The cloth is cut that much longer there, and the fall makes the folds.
//! A third longer is no more than real clothes have: half of it is taken up by how they stand off the body.

use super::solve::*;

pub struct Slack {
    /// Each limb's middle, and whether it is a leg.
    limbs: Vec<([V; 3], bool)>,
    /// How far along them it goes: a sleeve and a trouser leg.
    ends: [f64; 2],
    /// How high the waist and the shoulders are, for what hangs from the shoulders.
    trunk: Option<[f64; 2]>,
    folds: f64,
    seed: u32,
}

fn bump(t: f64, at: f64, wide: f64) -> f64 { let x = (t - at) / wide; (-x * x).exp() }

/// -1 to 1, slowly from place to place.
fn noise(p: V, size: f64, seed: u32) -> f64 {
    crate::tex::noise::smooth(p.map(|x| (x / size) as f32), seed, [0; 3]) as f64
}

impl Slack {
    pub fn new(arms: &[[V; 3]], legs: &[[V; 3]], ends: [f64; 2], trunk: Option<[f64; 2]>, folds: f64) -> Slack {
        Slack { limbs: arms.iter().map(|l| (*l, false)).chain(legs.iter().map(|l| (*l, true))).collect(), ends, trunk, folds, seed: 5 }
    }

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

    /// How far out a place on the trunk stands in a fold, metres, less than 0 in the hollow beside one. Cloth that hangs from the
    /// shoulders has nothing under it to be held up by, so what it has to spare falls straight and its folds do not come of
    /// themselves: they are laid in where they start on real clothes. `heavy`: how wide and round they are, 1 for linen.
    pub fn stands(&self, p: V, heavy: f64) -> f64 {
        let Some([waist, top]) = self.trunk else { return 0. };
        let k = top / 1.45;
        let of = |n: f64, sharp: f64| { let x = (1. - n.abs() * sharp).clamp(0., 1.); x * x * (3. - 2. * x) };
        // Round the body and down it, as the cloth would lie flat, and with no seam where the way round ends; the two sides are not alike.
        let turn = p[0].atan2(-p[1]);
        let (round, on) = (turn * 0.17 * k, [turn.sin() * 0.17 * k, turn.cos() * 0.17 * k]);
        let own = self.seed + if p[0] > 0. { 140 } else { 180 };
        let both = self.seed + 220;
        let wide = 0.085 * k * heavy;
        let mut out = 0.;
        // From under each arm they run out over the chest and the back, and down to the waist, more apart the further they go.
        let side = std::f64::consts::FRAC_PI_2 * 0.17 * k * p[0].signum();
        let (x, z) = ((round - side) * -p[0].signum(), p[2] - (top - 0.15 * k));
        let far = x.hypot(z);
        let ray = x.atan2(-z);
        let ends = ((far - 0.02 * k) / (0.07 * k)).clamp(0., 1.) * (1. - ((far - 0.13 * k) / (0.17 * k)).clamp(0., 1.));
        let n = noise([ray * 0.16 * k / wide, far * 0.35 / wide, 0.], 1., own);
        out += 0.013 * ends * (of(n, 1.9) - 0.35) * if ray.abs() < 2.3 { 1. } else { 0. };
        // Over the waist it sinks a little on itself: short folds that lie across, each lower at one end.
        let t = (p[2] - waist) / k;
        let lean = 0.09 * k * noise([on[0], on[1], 0.], 0.13 * k, both + 3);
        let n = noise([on[0] / (wide * 2.4), on[1] / (wide * 2.4), (p[2] + lean) / (wide * 0.8)], 1., both + 5);
        out += 0.010 * bump(t, 0.03, 0.085) * (of(n, 2.) - 0.35);
        // Under the hips it hangs in soft waves, deeper and wider to its hem.
        let low = ((waist - 0.07 * k - p[2]) / (0.45 * k)).clamp(0., 1.);
        let n = noise([on[0] / (wide * 1.25), on[1] / (wide * 1.25), p[2] / (0.7 * k)], 1., both + 7);
        out += 0.034 * low.powf(1.3) * (of(n, 1.5) - 0.45);
        out * self.folds.min(1.3) * heavy.min(1.25) * k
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
