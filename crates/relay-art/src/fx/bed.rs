//! What a fire of wood lies on: a bed of coals that glow in the cracks between them and are grey with ash on top. And what
//! it does to what stands in it and round it, whatever that is made of: wood in it is charred and glows where it is
//! hottest, stones beside it are black with soot. It is painted on what a ray meets there, so it needs no word of its own.

use super::flame::Like;
use super::glow::{heat, Ball, Own, Pass};
use super::noise::{step, Noise, Skin};
use super::Now;
use relay_mesh::math::{add, dot, sub, unit, V3};
use std::sync::Arc;

/// All of it is in a ball round the fire's foot; the coals are in the inner half of that.
const COALS: f32 = 0.5;
/// How high they are heaped, in the ball's radius, and how large one is.
const HEAP: f32 = 0.105;
const COAL: f32 = 0.088;
/// How often a ray looks for them on its way over, and how often it halves the last step.
const LOOKS: u32 = 36;
const HALVES: u32 = 5;

/// Where a place of the floor, 1 at the ball's edge, is in the table: its upper half laid flat.
#[inline]
fn flat(x: f32, y: f32) -> V3 {
    let (x, y) = (x.clamp(-1., 1.) * 0.5, y.clamp(-1., 1.) * 0.5);
    [x, y, 1. - x.abs() - y.abs()]
}

/// How high the coals are at a place of the floor, how it glows there, how much ash lies there, and how uneven all is.
fn laid(now: &Noise, still: &Noise, x: f32, y: f32) -> [f32; 4] {
    // Two sizes of them, large ones with small ones between, pushed about so that nothing is in rows.
    let bent = still.push([x * 6., y * 6., 0.3]);
    let of = |size: f32, z: f32| still.cells([(x + bent[0] * 0.05) / size, (y + bent[1] * 0.05) / size, z]);
    let ((near, wall), (near2, wall2)) = (of(COAL, 0.5), of(COAL * 0.52, 5.2));
    let fine = still.cloudy([x * 24., y * 24., 1.7], 3);
    let broad = still.cloudy([x * 3.1, y * 3.1, 4.1], 2);
    let patch = still.cloudy([x * 5.7 + 2., y * 5.7, 8.3], 2);
    let rho = x.hypot(y) / (COALS * (1. + 0.2 * broad));
    let dome = |near: f32| (1. - (near / 0.8).powi(2)).max(0.).sqrt();
    let large = step(-0.25, 0.15, patch + 0.3 * broad);
    let coal = 0.62 * dome(near2) * (1. - large) + dome(near) * large + 0.32 * still.at([x * 11., y * 11., 7.7]) + 0.22 * fine;
    let high = if rho < 1.15 { HEAP * (1. - rho * rho).max(0.).powf(0.8) + COAL * 0.6 * coal * step(1.15, 0.8, rho) - 0.05 * step(0.85, 1.15, rho) - 0.012 } else { -0.062 };
    // Deep between them it is white hot, here and there; some glow all over, under a crust that has cracked; others are
    // out. It comes and goes.
    let breath = 0.5 + 0.5 * now.cloudy([x * 4.3, y * 4.3, 2.2], 2);
    let lit = step(-0.35, 0.45, now.cloudy([x * 5.1, y * 5.1, 6.1], 2) + 0.35 * broad);
    let crack = step(0.34, 0.02, wall) * large + step(0.4, 0.03, wall2) * (1. - 0.55 * large);
    let crust = step(-0.1, 0.35, fine + 0.3 * still.at([x * 38., y * 38., 3.1]));
    let own = step(0., 0.5, still.at([x * 7.3 + 3., y * 7.3, 9.4])) * (1. - 0.8 * crust);
    let glow = ((crack * (0.3 + 0.7 * breath) + own * 0.8) * (0.25 + 0.85 * lit)).clamp(0., 1.);
    let ash = step(-0.1, 0.55, 0.8 * fine - 0.6 * lit + 0.55) * (1. - crack.min(1.));
    [high, glow, ash, 0.5 + 0.5 * still.cloudy([x * 7.3, y * 7.3, 6.5], 3)]
}

/// What a ray meets of it. `heaped`: there are coals; else only what is there is charred.
#[inline]
fn paint(p: &Pass, on: &Skin, ramp: &[V3; 3], heaped: bool) -> [f32; 4] {
    let at = |x: f32, y: f32| on.at(flat(x, y));
    let (mut out, mut lets) = ([0f32; 3], 1f32);
    if heaped {
        let per = 1. / if p.d[2].abs() < 1e-6 { 1e-6f32.copysign(p.d[2]) } else { p.d[2] };
        let (a, b) = ((-0.06 - p.o[2]) * per, (0.2 - p.o[2]) * per);
        let (mut t0, mut t1) = (a.min(b).max(0.), a.max(b).min(p.far));
        // Within a ring round it.
        let (c, h) = (p.d[0] * p.d[0] + p.d[1] * p.d[1], p.o[0] * p.d[0] + p.o[1] * p.d[1]);
        let r2 = (COALS * 1.3) * (COALS * 1.3);
        let e = h * h - c.max(1e-9) * (p.o[0] * p.o[0] + p.o[1] * p.o[1] - r2);
        if e > 0. {
            (t0, t1) = (t0.max((-h - e.sqrt()) / c.max(1e-9)), t1.min((-h + e.sqrt()) / c.max(1e-9)));
            if t1 > t0 {
                let go = (t1 - t0) / LOOKS as f32;
                for i in 1..=LOOKS {
                    let t = t0 + i as f32 * go;
                    let q = p.at(t);
                    if q[2] > at(q[0], q[1])[0] { continue }
                    let (mut x, mut y) = (t - go, t);
                    for _ in 0..HALVES {
                        let m = (x + y) / 2.;
                        let q = p.at(m);
                        if q[2] > at(q[0], q[1])[0] { x = m } else { y = m }
                    }
                    let q = p.at(y);
                    let [high, glow, ash, _] = at(q[0], q[1]);
                    const E: f32 = 0.007;
                    let n = unit([(high - at(q[0] + E, q[1])[0]) / E, (high - at(q[0], q[1] + E)[0]) / E, 1.]);
                    let rho = q[0].hypot(q[1]) / COALS;
                    let here = step(1.08, 0.86, rho);
                    // Lit by the fire over its middle.
                    let to = unit(sub([0., 0., 0.75], q));
                    let lit = dot(n, to).max(0.) * 0.85 + 0.12;
                    let grey = 0.03 + 0.42 * ash * step(0.35, 0.9, n[2]);
                    let hot = glow * step(1.15, 0.35, rho) * (1. - 0.55 * ash * n[2].max(0.));
                    let c = heat(ramp, 0.3 + 0.62 * hot);
                    (0..3).for_each(|k| out[k] = here * (grey * lit * (0.35 * ramp[1][k] + 0.3 * ramp[0][k]) + c[k] * 2.6 * hot * hot));
                    lets = 1. - here;
                    break;
                }
            }
        }
    }
    if lets > 0. && p.far < 1e20 {
        let q = p.at(p.far);
        if dot(q, q) < 1. {
            // Down a side the pattern goes on aslant, so that it is not drawn out.
            let [_, glow, ash, uneven] = at(1.3 * q[0] + 0.5 * q[2], 1.3 * q[1] + 0.8 * q[2]);
            let rho = q[0].hypot(q[1]) + 0.2 * (uneven - 0.5);
            // Wood that stands in it is black to where the flame is thin.
            let char_ = step(COALS * 1.45, COALS * 0.85, rho) * step(1.3, 0.85, q[2] + 0.3 * (uneven - 0.5)) * step(1., 0.88, dot(q, q).sqrt());
            let soot = step(1., COALS * 1.45, rho) * step(0.85, 0.2, q[2] + 0.6 * (uneven - 0.5)) * (0.75 + 0.4 * uneven).min(1.);
            let hot = glow * char_ * step(COALS * 1.3, COALS * 0.5, rho) * step(0.85, 0.15, q[2]);
            let c = heat(ramp, 0.3 + 0.55 * hot);
            let k = (1. - 0.94 * char_) * (1. - 0.96 * soot);
            // Burnt wood is grey where ash is left on it.
            let grey = 0.07 * char_ * ash;
            (0..3).for_each(|j| out[j] += lets * (c[j] * 2.2 * hot * hot + grey * ramp[1][j].max(0.3 * ramp[0][j])));
            lets *= k;
        }
    }
    [out[0], out[1], out[2], 1. - lets]
}

/// Whether coals are heaped under it, or what it burns on is only charred; none under a wick.
pub fn heaped(like: &Like) -> Option<bool> {
    (like.churn > 0.).then_some(like.sunk < 0.2)
}

/// How far out all of it goes, in the fire's height.
pub fn round(like: &Like, wide: f32) -> f32 {
    (like.base + like.slim * 0.3) * wide / COALS
}

/// It, under a flame of so much height and width whose foot is there; none under one that burns no wood.
pub fn bed(n: &Now, foot: V3, ramp: [V3; 3]) -> Option<Ball> {
    let a = n.ask;
    let heaped = heaped(&a.like).filter(|_| !n.mid().bare && a.coals > 0.)?;
    let r = round(&a.like, a.wide) * a.size;
    let px = n.pixel(foot) / r;
    let (now, still) = (Noise::new(a.seed ^ 0xbed, n.phase(), n.times(0.6)), Noise::new(a.seed ^ 0xc0a1, 0., 1.));
    // Half of the table is on this side of the floor, both ways: twice as fine as a ball would have it.
    let on = Arc::new(Skin::of(1. / px, |d| { let k = 2. / (d[0].abs() + d[1].abs() + d[2].abs()).max(1e-9); laid(&now, &still, d[0] * k, d[1] * k) }));
    let own = Own { shield: false, ramp, px, wild: 0., rise: 0., rims: heaped as u32, by: 1., skins: vec![on.clone()], noises: Vec::new(), fire: None, cells: None, licks: [0.; 2], bed: true };
    let glows = (0..24).map(|i| { let (s, c) = (i as f32 * 2.4).sin_cos(); let k = COALS * 0.8 * r * (i as f32 / 24.).sqrt(); add(foot, [c * k, s * k, HEAP * r]) }).collect();
    Some(Ball { at: foot, speed: n.speed(0), r, reach: 1., paint: Arc::new(move |p: &Pass| paint(p, &on, &ramp, heaped)), own: Some(own), glows, smoky: false })
}

#[cfg(test)]
mod tests {
    use super::super::{FxAsk, Here};
    use super::*;
    use crate::render::eye::Eye;
    use serde_json::json;

    /// What a ray straight down shows over a place so far from the middle (in the fire's height), with something solid there.
    fn over(b: &Ball, x: f32, z: f32) -> [f32; 4] {
        let o = [(x - b.at[0]) / b.r, 0., (2. - b.at[2]) / b.r];
        let d = [0., 0., -1.];
        let near = -dot(o, d);
        (b.paint)(&Pass { o, d, near, off: x.abs() / b.r, far: (2. - z) / b.r })
    }

    fn of(like: &str, more: serde_json::Value, bare: bool) -> Option<Ball> {
        let mut v = json!({"kind": "flame", "like": like, "size": 1.});
        v.as_object_mut().unwrap().extend(more.as_object().unwrap().clone());
        let ask = FxAsk::read(&v, "Fire").unwrap();
        let eye = Eye { at: [0., -4., 1.], right: [1., 0., 0.], up: [0., 0., 1.], back: [0., -1., 0.], half: [0.4, 0.4], off: [0.; 2], flat: false, lens: 0., focus: 4., goes: None };
        let n = Now { ask: &ask, time: 0.3, open: 0., here: vec![Here { at: vec![[0.; 3]], past: Vec::new(), bare }], body: Vec::new(), eye: &eye, across: 400, exposure: 1., film: false };
        bed(&n, [0.; 3], ask.ramp)
    }

    #[test]
    fn wood_in_a_fire_is_charred_and_stones_beside_it_are_black_with_soot() {
        let b = of("campfire", json!({}), false).unwrap();
        let mean = |x: f32, z: f32| (0..40).map(|i| over(&b, x + 0.002 * i as f32, z)).fold([0f32; 2], |a, c| [a[0] + c[0] / 40., a[1] + c[3] / 40.]);
        // Over its middle the coals hide the ground and glow; at its foot less; past the stones nothing is left of it.
        let (mid, foot, stone, far) = (mean(0., 0.), mean(0.24, 0.), mean(0.40, 0.1), mean(0.75, 0.));
        assert!(mid[1] > 0.98 && mid[0] > 0.1 && mid[0] > foot[0] * 1.5, "{mid:?} {foot:?}");
        assert!(stone[1] > 0.4 && stone[0] < 0.05, "{stone:?}");
        assert!(far == [0., 0.], "{far:?}");
        // What stands up through them is dark there, and higher up as it was.
        assert!(mean(0., 0.3)[1] > 0.6 && mean(0., 0.68)[1] < 0.2, "{:?} {:?}", mean(0., 0.3), mean(0., 0.68));
    }

    #[test]
    fn a_wick_and_a_hand_have_no_coals() {
        assert!(of("candle", json!({}), false).is_none() && of("campfire", json!({}), true).is_none() && of("campfire", json!({"coals": 0}), false).is_none());
        // Of a torch what it burns on is charred, and no coals are heaped on it.
        let t = of("torch", json!({}), false).unwrap();
        assert!(!t.own.as_ref().is_some_and(|o| o.rims > 0) && over(&t, 0.02, 0.05)[3] > 0.5);
    }
}
