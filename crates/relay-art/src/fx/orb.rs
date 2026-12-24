//! A burning ball: a boiling skin of bright veins with dark gaps between them, white hot where most of it is
//! looked through, thin ragged rims where the eye looks along it, and flecks and threads of smoke that leave it.

use super::glow::{heat, Ball, Glow, Line, Own, Pass};
use super::noise::{luck, square, step, way, Noise, Skin};
use super::{FxAsk, Now};
use relay_mesh::math::{add, dot, len, mul, unit, V3};
use std::f32::consts::TAU;
use std::sync::Arc;

/// The skins of it: how large, how fine what is on them is, and how strong before and behind.
const SKINS: [(f32, f32, [f32; 2]); 3] = [(0.97, 1., [0.85, 0.3]), (0.84, 1.2, [0.7, 0.2]), (0.6, 1.15, [0.7, 0.])];

/// What is on a skin of it at a place: how thick its fire is, the pits in it, the bright net between them, and how hot.
pub(super) fn boil(slow: &Noise, fast: &Noise, w: V3, shift: f32, wild: f32, px: f32) -> [f32; 4] {
    // Drawn out and folded, so that it is flames and no honeycomb.
    let bent = slow.push(mul(w, 2.));
    let fold = fast.push(add(mul(w, 6.), mul(bent, 0.8)));
    let v = add(w, add(mul(bent, 0.12 * wild), mul(fold, 0.06 * wild)));
    // Clouds of it; the pits in it and the bright net between them; and where it is hottest.
    let cloud = slow.cloudy(mul(v, 3.1), 3);
    let (pit, gap) = fast.cells(mul(v, 11.));
    let (pit2, _) = fast.cells(add(mul(v, 21.), [2.5, shift, 0.]));
    let thin = 0.1f32.max(px * 11. * 0.5);
    let net = (-(gap / thin).powi(2)).exp() * 0.1 / thin * 0.55 + 0.8 * fast.veins(mul(v, 8.5), 2).powi(6);
    let hot = slow.cloudy(add(mul(v, 6.2), [0., shift, 0.]), 3) + 0.3 * fold[0] * wild;
    [cloud, (step(0.52, 0.16, pit) * 0.95).max(step(0.44, 0.12, pit2) * 0.8), net, hot]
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
        let (s, c) = (turn * [1., -1., 2.][k]).sin_cos();
        Skin::of(1. / px, |q| {
            let q = match k { 0 => [q[0] * c - q[1] * s, q[0] * s + q[1] * c, q[2]], 1 => [q[0], q[1] * c - q[2] * s, q[1] * s + q[2] * c], _ => [q[0] * c + q[2] * s, q[1], q[2] * c - q[0] * s] };
            boil(&slow, &fast, add(mul(q, often), [shift, 0., -rise]), shift, wild, px)
        })
    }));
    let rims = a.rings;
    let own = slow.clone();
    let made_of = Own { shield: false, ramp, px, wild, rise, rims, by: 1., skins: skins.to_vec(), noises: vec![slow.clone(), fast.clone()], fire: None, cells: None };
    let paint = move |p: &Pass| -> [f32; 4] {
        let mut out = [0f32; 3];
        let put = |out: &mut V3, c: V3, k: f32| (0..3).for_each(|i| out[i] += c[i] * k);
        // How much of it is looked through here.
        let deep = (1. - p.off * p.off).max(0.).sqrt();
        let mut hides = 0f32;
        // From the nearest to the farthest: what burns in front covers what is behind, so that dark stays dark.
        for (k, back) in [(0, 0), (1, 0), (2, 0), (1, 1), (0, 1)] {
            let (size, _, much) = &SKINS[k];
            let Some(ts) = p.through(*size) else { continue };
            {
                let t = ts[back];
                let on = p.shows(t, 0.05) * much[back] * (1. - hides);
                if on <= 0. { continue }
                let [cloud, pit, net, hot] = skins[k].at(mul(p.at(t), 1. / size));
                // Brighter where more of it is looked through.
                let base = step(-0.8, 1.05, cloud * 1.15 + 0.75 * deep - 0.42);
                let h = (0.08 + base * 0.5 + net * (0.05 + 0.26 * base)) * (1. - pit * (1. - 0.4 * base * base));
                put(&mut out, heat(&ramp, h), on);
                // Ragged patches of it are white hot, and round them it is paler.
                let hot = hot + (deep * deep - 1.) * 2.6 + [0., 0.06, 0.12][k];
                let pale = step(0.15, 0.2, hot) * (1. - 0.7 * pit);
                put(&mut out, std::array::from_fn(|i| ramp[1][i] * 0.8 + ramp[0][i] * 0.4), on * pale);
                put(&mut out, ramp[0], on * step(0.3, 0.36, hot) * (1. - 0.8 * pit) * 9.);
                hides = 1. - (1. - hides) * (1. - p.shows(t, 0.05) * [0.8, 0.4][back] * step(0.1, 0.55, h));
            }
        }
        // Rims: hoops just off each other, ragged and not whole.
        if p.near > 0. && p.far > p.near && (p.off - 1.).abs() < 0.3 {
            let q = mul(p.at(p.near), 1. / p.off);
            for i in 0..rims {
                let o = i as f32 * 4.7;
                let j = i as f32;
                let at = 0.985 + 0.032 * j;
                if (p.off - at).abs() > (0.03 + 0.09 * j) * wild.max(1.) { continue }
                let rough = slow.at(add(mul(q, 1.1 + 0.2 * j), [o, 0., -rise])) * (0.012 + 0.05 * j) + fast.at(add(mul(q, 5.), [o, rise, 0.])) * (0.006 + 0.012 * j) + fast.at(add(mul(q, 13.), [0., o, 0.])) * 0.005 * (1. + j);
                let at = at + rough * wild.min(1.4);
                let thin = [0.0075, 0.005][(i > 0) as usize];
                let wide = f32::max(thin, px * 0.6);
                let line = (-((p.off - at) / wide).powi(2)).exp() * thin / wide;
                let lit = if i == 0 { 0.4 + 0.6 * step(-0.3, 0.4, slow.at(add(mul(q, 1.7), [2., rise, 0.]))) } else { step(-0.05, 0.4, slow.at(add(mul(q, 1.4), [o + 2., 0., rise]))) * (0.6 + 0.4 * fast.at(mul(q, 9.))) };
                // Inside the first a glow that ends at the line.
                let within = if i == 0 && p.off < at { (-(at - p.off) / 0.045).exp() * 0.28 } else { 0. };
                let k = lit * p.shows(p.near, 0.1) / (1. + 0.5 * j);
                put(&mut out, heat(&ramp, 0.66), line * 1.7 * k);
                put(&mut out, ramp[1], within * k);
            }
        }
        // What the air round it catches, uneven as smoke is.
        if p.off > 0.9 && p.near > 0. && p.off < 2.2 {
            let q = p.at(p.near);
            let far = p.off - 0.95;
            let c = slow.cloudy(add(mul(q, 2.6), [0., 7., -rise * 2.]), 3);
            let k = (-far / 0.33).exp() * (1. - step(1.6, 2.2, p.off)) * step(0.9, 1., p.off);
            put(&mut out, ramp[2], k * (0.14 + 0.3 * step(-0.2, 0.9, c)) * p.shows(p.near, 0.6));
        }
        [out[0], out[1], out[2], hides.min(0.95)]
    };
    let mut g = Glow { balls: vec![Ball { at, speed: n.speed(0), r, reach: 2.2, paint: Arc::new(paint), own: Some(made_of), glows: vec![] }], ..Default::default() };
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
    for i in 0..(11. * n.ask.wisps).round() as u32 {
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
        let mut p = mul(unit(add(from, add(mul(s, cs * near), mul(t, sn * near)))), 0.98);
        let mut was: Option<(V3, V3)> = None;
        for m in 0..=LONG {
            let x = m as f32 / LONG as f32;
            let pulse = 0.4 + 0.6 * step(-0.5, 0.8, (TAU * (x * 1.1 - along + u(6) + 0.12 * v(2))).sin());
            let k = step(0., 0.12, x) * (1. - x).powf(1.2) * pulse * (0.4 + 0.6 * v(3));
            let c = mul(heat(&a.ramp, 0.42 * (1. - x) + 0.16), 0.8 * k);
            let there = add(mid, mul(p, r));
            if let Some((o, oc)) = was {
                out.push(Line { at: [o, there], r: [r * (0.006 + 0.01 * x); 2], c: [oc, c], dot: false, hides: 0. });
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
            let push = add(add(mul(curl, 0.4 * a.wild.sqrt()), mul(outward, 0.28)), [0., 0., 0.3 * x]);
            // It stays out of the ball.
            let into = dot(push, outward).min(0.) * step(1.25, 1., len(p));
            let go = add(push, mul(outward, -into));
            p = add(p, mul(unit(go), long / LONG as f32));
        }
    }
}
