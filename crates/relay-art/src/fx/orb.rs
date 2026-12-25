//! A burning ball: skins of dark fire with bright threads wound round them, what is white hot in its middle, tongues that
//! leave its skin, are whipped round as it turns and blown up, and flecks and threads of smoke that leave it.

use super::glow::{heat, Ball, Glow, Line, Own, Pass};
use super::noise::{luck, square, step, way, Noise, Skin};
use super::{FxAsk, Now};
use relay_mesh::math::{add, dot, len, mul, unit, V3};
use std::f32::consts::TAU;
use std::sync::Arc;

/// The skins of it: how large, how fine what is on them is, and how strong it is.
const SKINS: [(f32, f32, f32); 3] = [(0.97, 1., 0.9), (0.8, 1.25, 0.7), (0.58, 1.5, 0.7)];
/// Which of them a ray meets, and whether behind: the nearest first.
const MET: [(usize, usize); 4] = [(0, 0), (1, 0), (2, 0), (0, 1)];
/// How far from its middle its tongues begin, and how high the highest gets, in its radius.
const FROM: f32 = 0.93;
const TALL: f32 = 0.66;
/// How often a ray looks for them on its way through.
const LOOKS: u32 = 20;

/// What is on a skin of it at a place: how thick its fire is, the gaps in it, the threads on it, and how the tongues
/// that leave it are parted.
pub(super) fn boil(slow: &Noise, fast: &Noise, w: V3, shift: f32, rise: f32, wild: f32) -> [f32; 4] {
    // The air winds round it: broad bands, bent into whorls, with threads drawn out along them.
    let bent = slow.push([w[0] * 1.5 + shift, w[1] * 1.5, w[2] * 1.5 - rise]);
    let v = add(w, mul(bent, 0.42 * wild));
    let fold = fast.push([v[0] * 3.2, v[1] * 3.2 + shift, v[2] * 5.]);
    let q = add(v, mul(fold, 0.085 * wild));
    let cloud = slow.cloudy([q[0] * 1.9 + shift, q[1] * 1.9, q[2] * 3.6], 3);
    let gap = step(0.05, -0.55, fast.cloudy([q[0] * 2.3 + 4.4, q[1] * 2.3 + shift, q[2] * 6.], 2));
    // Where noise goes through nothing is a line that does not end.
    let (one, two) = (fast.at([q[0] * 2., q[1] * 2., q[2] * 4.6 + shift]), fast.at([q[0] * 4.1 + shift, q[1] * 4.1, q[2] * 9.5 + 1.]));
    let some = step(-0.5, 0.6, slow.at([v[0] * 2.3, v[1] * 2.3 + shift, v[2] * 2.3 + 2.]));
    let net = (-(one / 0.07).powi(2)).exp() * (0.25 + 0.75 * some) + 0.55 * (-(two / 0.1).powi(2)).exp() * some;
    [cloud, gap, net, 1. - (fast.at(mul(w, 4.4)) * 1.15 + 0.42 * fast.at(mul(w, 9.5))).abs()]
}

/// How much of its tongues there is at a place `q` from its middle, and how far up them that is: 0 at their foot, 1 where
/// they end. `climbs`: how often they have gone up; `licks`: how high they get.
fn tongues(slow: &Noise, fast: &Noise, q: V3, rise: f32, [climbs, licks]: [f32; 2]) -> [f32; 2] {
    let r = len(q);
    let h = r - FROM;
    if h <= 0. { return [0.; 2] }
    let d = mul(q, 1. / r);
    // Whipped round as they leave it, for it turns, and blown up.
    let ((s, c), (sn, cs)) = ((-1.5 * h).sin_cos(), (0.5 * h).sin_cos());
    let e = [d[0] * c - d[1] * s, d[0] * s + d[1] * c, d[2]];
    let e = [e[0], e[1] * cs - e[2] * sn, e[1] * sn + e[2] * cs - 0.55 * h];
    let lump = slow.at([e[0] * 1.7 + 2., e[1] * 1.7 + 5., e[2] * 1.7 - rise]);
    let tall = (0.004 + TALL * step(-0.18, 0.85, lump + 0.28 * d[2]).powf(1.4)) * licks;
    let x = h / tall.max(1e-4);
    if x >= 1.45 { return [0.; 2] }
    let e = add(e, mul(slow.push([q[0] * 2.3 + 1., q[1] * 2.3 + 2., q[2] * 2.3 + 3. - rise]), 0.42 * h));
    // Out along them all the time: before one has gone too far another has taken its place.
    let (mut sum, mut all) = (0., 0.);
    for o in [0f32, 0.5] {
        let c = (climbs + o).fract();
        let w = step(0., 1., 1. - (2. * c - 1.).abs());
        let (a, b) = (mul(e, 4.4 + h * 1.1 - c * 0.9), mul(e, 9.5 + h * 2. - c * 1.6));
        sum += w * (1. - (fast.at([a[0] + 3.3 + 7. * o, a[1], a[2]]) * 1.15 + 0.42 * fast.at([b[0], b[1] + 3.3 + 7. * o, b[2]])).abs());
        all += w;
    }
    let e = 0.4 + 0.52 * x;
    [step(e, e + 0.26, sum / all) * (1. - step(0.8, 1.45, x)), x]
}

pub fn made(n: &Now) -> Glow {
    let a = n.ask;
    let (r, seed, phase, wild) = (a.size / 2., a.seed.wrapping_mul(7919), n.phase(), a.wild);
    let at = n.mid().at[0];
    let ramp = a.ramp;
    // How wide a pixel is on it: nothing in it is thinner.
    let px = n.pixel(at) / r;
    let slow = Arc::new(Noise::new(seed, phase, n.times(0.3)));
    let fast = Arc::new(Noise::new(seed ^ 0x5a5a, phase, n.times(0.6)));
    // It turns, each skin its own way, and boils up through itself.
    let turn = TAU * phase * n.times(0.1);
    let rise = Noise::WRAP as f32 * phase * n.times(0.05);
    let skins: [Arc<Skin>; 3] = std::array::from_fn(|k| Arc::new({
        let often = SKINS[k].1;
        let shift = k as f32 * 5.3 + 3.;
        let (s, c) = (turn * [1., -1., 2.][k] + [0.3, 1.9, 3.7][k]).sin_cos();
        // Each about an axis of its own.
        let (sn, cs) = [0.35f32, -0.5, 0.9][k].sin_cos();
        Skin::of(1. / px, |q| {
            let q = [q[0] * cs - q[2] * sn, q[1], q[0] * sn + q[2] * cs];
            boil(&slow, &fast, mul([q[0] * c - q[1] * s, q[0] * s + q[1] * c, q[2]], often), shift, rise, wild)
        })
    }));
    let rims = a.rings;
    let own = slow.clone();
    let licks = [phase * n.times(0.9), wild.sqrt() * a.wisps.min(1.6).sqrt()];
    let made_of = Own { shield: false, ramp, px, wild, rise, rims, by: 1., skins: skins.to_vec(), noises: vec![slow.clone(), fast.clone()], fire: None, cells: None, licks, bed: false };
    let paint = move |p: &Pass| -> [f32; 4] {
        let mut out = [0f32; 3];
        let put = |out: &mut V3, c: V3, k: f32| (0..3).for_each(|i| out[i] += c[i] * k);
        // How much of it is looked through here.
        let deep = (1. - p.off * p.off).max(0.).sqrt();
        let mut hides = 0f32;
        // From the nearest to the farthest: what burns in front covers what is behind, so that dark stays dark.
        for (k, back) in MET {
            let (size, _, much) = SKINS[k];
            let Some(ts) = p.through(size) else { continue };
            let shows = p.shows(ts[back], 0.05);
            let on = shows * if back > 0 { 0.35 } else { much } * (1. - hides);
            if on <= 0. { continue }
            let [cloud, gap, net, _] = skins[k].at(mul(p.at(ts[back]), 1. / size));
            // Brighter where more of it is looked through.
            let base = step(-0.35, 1.05, cloud * 1.25 + 0.35 * deep - 0.3);
            let h = (0.03 + 0.3 * base + net * (0.2 + 0.62 * base)) * (1. - 0.85 * gap);
            put(&mut out, heat(&ramp, h), on);
            hides = 1. - (1. - hides) * (1. - shows * [0.75, 0.3][back] * step(0.05, 0.5, h) * (1. - 0.7 * deep.powi(6)));
        }
        let q = p.at(p.near);
        // What is white hot in its middle, ragged, through what is before it.
        if p.off < 0.95 && p.near > 0. {
            let rag = p.off * (1. + 0.45 * fast.at(add(mul(q, 5.), [0., 2., 0.])) + 0.3 * slow.at(mul(q, 3.)));
            let k = p.shows(p.near, 0.3) * (1. - 0.6 * hides);
            put(&mut out, ramp[0], k * (5. * (-(rag / 0.17).powi(2)).exp() + 0.6 * (-(rag / 0.33).powi(2)).exp()));
            put(&mut out, ramp[1], k * 0.8 * (-(p.off / 0.45).powi(2)).exp());
        }
        if p.near > 0. && p.far > p.near && (p.off - 1.).abs() < 0.3 {
            let q = mul(q, 1. / p.off);
            let shows = p.shows(p.near, 0.1);
            // Its skin seen along, here and there brighter.
            let lit = step(-0.45, 0.6, slow.at(add(mul(q, 2.1), [2., rise, 0.])) + 0.4 * fast.at(mul(q, 5.5)));
            let at = 0.955 + 0.015 * slow.at(add(mul(q, 1.4), [0., 0., -rise]));
            let wide = f32::max(0.018, px * 0.8);
            let k = if p.off < at { (-(at - p.off) / 0.06).exp() } else { (-((p.off - at) / wide).powi(2)).exp() };
            put(&mut out, heat(&ramp, 0.5), k * (0.1 + 0.75 * lit) * shows);
            // Hoops that came off it, ragged and not whole.
            for i in 1..rims {
                let (o, j) = (i as f32 * 4.7, i as f32);
                let at = 0.985 + 0.032 * j;
                if (p.off - at).abs() > (0.03 + 0.09 * j) * wild.max(1.) { continue }
                let rough = slow.at(add(mul(q, 1.1 + 0.2 * j), [o, 0., -rise])) * (0.012 + 0.05 * j) + fast.at(add(mul(q, 5.), [o, rise, 0.])) * (0.006 + 0.012 * j) + fast.at(add(mul(q, 13.), [0., o, 0.])) * 0.005 * (1. + j);
                let at = at + rough * wild.min(1.4);
                let wide = f32::max(0.005, px * 0.6);
                let line = (-((p.off - at) / wide).powi(2)).exp() * 0.005 / wide;
                let lit = step(-0.05, 0.4, slow.at(add(mul(q, 1.4), [o + 2., 0., rise]))) * (0.6 + 0.4 * fast.at(mul(q, 9.)));
                put(&mut out, heat(&ramp, 0.6), line * lit * shows / (1. + 0.5 * j));
            }
        }
        // Its tongues, all through the air it has them in.
        let far = FROM + TALL * 1.45 * licks[1];
        if let Some(ts) = p.through(far.min(2.15)).filter(|_| licks[1] > 0.01) {
            let from = ts[0].max(0.);
            let to = p.through(FROM).map_or(ts[1], |t| t[0]).min(p.far);
            let go = (to - from) / LOOKS as f32;
            let (mut sum, mut lets) = ([0f32; 3], 1f32);
            for i in 0..if go > 0. { LOOKS } else { 0 } {
                let t = from + (i as f32 + 0.5) * go;
                let [much, x] = tongues(&slow, &fast, p.at(t), rise, licks);
                if much <= 0. { continue }
                // Looked at from above there is little of one.
                let k = much * go * (1. - 0.8 * deep * deep) * p.shows(t, 0.1);
                put(&mut sum, heat(&ramp, 0.3 + 0.42 * (1. - x / 1.5).powi(2)), k * lets * 3.4);
                lets *= (-3.2 * k).exp();
            }
            out = add(mul(out, lets), sum);
            hides = 1. - (1. - hides) * lets;
        }
        // What the air round it catches, uneven as smoke is.
        if p.off > 0.9 && p.near > 0. && p.off < 2.2 {
            let c = slow.cloudy(add(mul(q, 2.), [0., 7., -rise * 2.]), 3);
            let k = (-(p.off - 0.95).max(0.) / 0.36).exp() * (1. - step(1.6, 2.2, p.off)) * step(0.9, 1., p.off);
            put(&mut out, ramp[2], k * (0.12 + 0.32 * step(-0.2, 0.9, c)) * p.shows(p.near, 0.6) * (1. - hides));
        }
        [out[0], out[1], out[2], hides.min(0.95)]
    };
    let mut g = Glow { balls: vec![Ball { at, speed: n.speed(0), r, reach: 2.2, paint: Arc::new(paint), own: Some(made_of), glows: vec![], smoky: false }], ..Default::default() };
    for k in 0..n.here.len() {
        let (mid, off) = (n.here[k].at[0], n.off(k));
        let mut lines = Vec::new();
        sparks(n, mid, r, off, &own, &mut lines);
        wisps(n, mid, r, off, &own, &mut lines);
        g.lines.push(lines);
    }
    g
}

/// Flecks that leave its skin, slow down, sway and go out.
fn sparks(n: &Now, mid: V3, r: f32, off: f32, noise: &Noise, out: &mut Vec<Line>) {
    let a = n.ask;
    let seed = a.seed ^ 0x7370;
    for i in 0..(700. * a.sparks) as u32 {
        let u = |k: u32| luck(seed, i, k);
        // Each lives a whole number of times in a loop.
        let lives = n.times(0.3 + 0.5 * u(0));
        let life = n.phase() * lives + u(1);
        let age = life.fract() + off / a.round * lives;
        // Another each time, and in swarms: few where the smoke is thin.
        let own = seed ^ (life.floor() as u32 % lives as u32).wrapping_mul(0x31);
        let from = way(own, i, 3);
        let swarm = step(-0.35, 0.5, noise.at(mul(from, 1.7)));
        if !(0. ..1.).contains(&age) || u(11) > 0.25 + swarm {
            out.push(Line { at: [mid; 2], r: [r * 0.01; 2], c: [[0.; 3]; 2], dot: true, hides: 0. });
            continue;
        }
        let (s, t) = square(from);
        let to = TAU * u(12);
        let aside = add(mul(s, to.cos()), mul(t, to.sin()));
        let at = |age: f32| -> V3 {
            let gone = 1. - (1. - age).powi(2);
            let far = 1. + (0.1 + 1.15 * u(5) * u(5)) * gone * (0.6 + 0.4 * a.wild);
            let (sn, cs) = ((0.35 + 0.9 * u(6)) * a.speed.min(2.) * age).sin_cos();
            let p = mul(add(mul(from, cs), mul(aside, sn)), far);
            [p[0], p[1], p[2] + 0.3 * age * age * (0.4 + u(7))]
        };
        // Drawn out a little along its way, as the eye keeps it.
        let (p, q) = (at(age), at((age - 0.02).max(0.)));
        let tail = mul(add(q, mul(p, -1.)), 0.2 + 1.1 * u(13).powi(4));
        let big = r * (0.0024 + 0.0062 * u(8).powi(4));
        let k = step(0., 0.08, age) * (1. - age).powf(1.2) * (0.5 + 0.5 * (TAU * (2. * age * lives + u(9))).sin());
        let c = mul(heat(&a.ramp, 0.4 + 0.6 * u(10).powi(2)), 3. * k);
        let p = add(mid, mul(p, r));
        out.push(Line { at: [p, add(p, mul(tail, r))], r: [big; 2], c: [c, mul(c, 0.4)], dot: len(tail) < 0.02, hides: 0. });
    }
}

/// Threads of smoke that part from it, are folded by the air and thin out.
fn wisps(n: &Now, mid: V3, r: f32, off: f32, noise: &Noise, out: &mut Vec<Line>) {
    let along = (n.phase() + off / n.ask.round) * n.times(0.35);
    for i in 0..(7. * n.ask.wisps).round() as u32 {
        wisp(n.ask, i, way(n.ask.seed ^ 0x7769, i, 0), (mid, r), along, noise, out);
    }
}

/// The `i`th of them, that leaves a ball of a middle and a size by the way `from`.
pub(super) fn wisp(a: &FxAsk, i: u32, from: V3, (mid, r): (V3, f32), along: f32, noise: &Noise, out: &mut Vec<Line>) {
    const LONG: usize = 30;
    let seed = a.seed ^ 0x7769;
    let u = |k: u32| luck(seed, i, k);
    let (s, t) = square(from);
    let threads = 14;
    let long = 0.7 + 1.1 * u(4);
    for j in 0..threads {
        let v = |k: u32| luck(seed ^ 0x99, i * 64 + j, k);
        // Begun close together, they are parted by what they come through.
        let (sn, cs) = (TAU * v(0)).sin_cos();
        let near = 0.1 * v(1).sqrt();
        let mut p = mul(unit(add(from, add(mul(s, cs * near), mul(t, sn * near)))), 0.9);
        let mut was: Option<(V3, V3)> = None;
        for m in 0..=LONG {
            let x = m as f32 / LONG as f32;
            let pulse = 0.4 + 0.6 * step(-0.5, 0.8, (TAU * (x * 1.1 - along + u(6) + 0.12 * v(2))).sin());
            let k = step(0.02, 0.3, x) * (1. - x).powf(1.2) * pulse * (0.4 + 0.6 * v(3));
            let c = mul(heat(&a.ramp, 0.4 * (1. - x) + 0.14), 0.62 * k);
            let there = add(mid, mul(p, r));
            if let Some((o, oc)) = was {
                out.push(Line { at: [o, there], r: [r * (0.007 + 0.02 * x); 2], c: [oc, c], dot: false, hides: 0. });
            }
            was = Some((there, c));
            // Round, out and up, with the air's own turns.
            let q = add(mul(p, 1.5), [u(7) * 9., 0., 0.]);
            let e = 0.06;
            let f = |d: V3| noise.push(add(q, d));
            let (dx, dy, dz) = (f([e, 0., 0.]), f([0., e, 0.]), f([0., 0., e]));
            let c0 = f([0.; 3]);
            let curl = mul([(dy[2] - c0[2]) - (dz[1] - c0[1]), (dz[0] - c0[0]) - (dx[2] - c0[2]), (dx[1] - c0[1]) - (dy[0] - c0[0])], 1. / e);
            let outward = unit(p);
            // First along the skin, which turns, and then away from it.
            let round = 0.75 * (1. - x);
            let push = add(add(mul(curl, 0.4 * a.wild.sqrt()), mul(outward, 0.16 + 0.2 * x)), [-outward[1] * round, outward[0] * round, 0.34 * x]);
            // It stays out of the ball.
            let into = dot(push, outward).min(0.) * step(1.25, 1., len(p));
            let go = add(push, mul(outward, -into));
            p = add(p, mul(unit(go), long / LONG as f32));
        }
    }
}
