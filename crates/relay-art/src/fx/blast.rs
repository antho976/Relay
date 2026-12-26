//! An explosion: a cloud that burns from within, by the simulation smoke is made with ([`crate::fluid`]), and what flies
//! out of it: a flash, sparks, pieces that draw smoke behind them, and dust that runs out over the ground.
//!
//! All of it goes by one clock, a second of which is as long as one of `USUAL` metres takes for it: a larger one is slower.

use super::ask::FxAsk;
use super::char::Char;
use super::flame::{veiled, Boxes};
use super::glow::{heat, Ball, Glow, Line};
use super::noise::{luck, step, Noise};
use super::Now;
use crate::fluid::plume::balls;
use crate::render::mood::{SmokeAsk, Spot};
use rayon::prelude::*;
use relay_mesh::math::{add, mul, unit, V3};
use std::f32::consts::TAU;

/// As wide as this, its clock is a clock.
const USUAL: f32 = 3.;
/// When it is at its best: what a still shows.
const PRIME: f32 = 0.36;
/// How many cells of the air its width is, and how high over its place it goes off.
const CELLS: f32 = 50.;
const OVER: f32 = 0.13;
/// What falls has fallen so much of its size after a second.
const FALLS: f32 = 0.5 * 9.81 / USUAL;

/// How many times slower than one of the usual size.
fn slow(a: &FxAsk) -> f32 {
    (a.size / USUAL).sqrt() / a.speed.max(0.05)
}

/// Seconds until the last of it is gone.
pub fn lasts(size: f32) -> f32 {
    (3.6 * (size / USUAL).sqrt()).clamp(0.5, 30.)
}

/// For a game, its cloud as a film: pictures a side of it, and how wide each is.
pub const FILM: (usize, usize) = (8, 512);
/// How far, in a picture's width and height, what is seen may have gone by the next picture.
const GOES: f32 = 0.08;
/// They go by quickly at first: how far along its time a picture is, to this power, is where in the film it is.
const LATER: f32 = 1.4;

/// Which smoke it is: by the ground, off which it blows dust, or in the air.
fn kind(a: &FxAsk) -> &'static str {
    if a.dust > 0. { "blast" } else { "explosion" }
}

/// How high its cloud's room is, in its size.
fn high(a: &FxAsk) -> f32 {
    crate::fluid::plume::Plume::named(kind(a)).expect("one of its kinds").tall() / CELLS
}

pub(super) fn sheet(a: &FxAsk) -> crate::effect::Ask {
    let ask = crate::effect::Ask::read(&serde_json::json!({"kind": kind(a)})).expect("one of its kinds");
    crate::effect::Ask { seed: a.seed, thick: ask.thick * a.smoke.max(0.05), ..ask }
}

/// That film, the light that gets to it from each side, half as large, and how it goes, a quarter.
pub fn film(a: &FxAsk) -> [Vec<u8>; 3] {
    let ask = sheet(a);
    let n = FILM.0 * FILM.0;
    // One of the usual size: the game plays that of a larger one slower.
    let whole = lasts(USUAL) * 30. * ask.pace;
    let mut steps: Vec<usize> = Vec::with_capacity(n);
    for i in 0..n {
        let s = (whole * (i as f32 / (n - 1) as f32).powf(LATER)).round() as usize;
        steps.push(s.max(steps.last().map_or(1, |l| l + 1)));
    }
    // Nothing of it is left in the last, and nearly all of it until the pall that follows it stands (the game's own puffs).
    crate::effect::sheet::numbers(&ask, &steps, FILM.0, FILM.1, GOES, |i| step(0., 0.3, 1. - i as f32 / (n - 1) as f32))
}

/// What a game needs to know to have one go alike: seconds, and the rest in parts of its size.
pub fn told(a: &FxAsk) -> serde_json::Value {
    let r = |x: f32| ((x as f64) * 1e4).round() / 1e4;
    let all = lasts(a.size) / a.speed.max(0.05);
    let mut v = serde_json::json!({"lasts_s": r(all), "second_s": r(slow(a)), "over": r(OVER), "falls": r(FALLS), "card": crate::effect::sheet::card(&sheet(a)).map(|x| r(x * high(a))), "film": [FILM.0, r(all), r(LATER)], "goes": r(GOES)});
    for (k, x) in [("many", a.many), ("smoke", a.smoke), ("dust", a.dust)] { v[k] = serde_json::json!(r(x)) }
    v["wind"] = serde_json::json!(a.wind.map(r));
    if let Some(of) = &a.bursts { v["bursts"] = serde_json::json!(shards(of)) }
    v
}

/// What is left of a thing that bursts, by name: its torn shell, its lid, and scraps of its side.
pub fn shards(of: &str) -> Vec<String> {
    let bare = crate::tex::bare(of);
    ["Torn", "Lid", "Scrap1", "Scrap2", "Scrap3"].iter().map(|e| format!("SM_{bare}_{e}")).collect()
}

/// The small fires it leaves: as a game burns them, from a film of their own.
pub fn embers(a: &FxAsk) -> FxAsk {
    let v = serde_json::json!({"kind": "flame", "like": "campfire", "size": 0.5, "wide": 0.8, "seed": 5});
    FxAsk { ramp: if a.fiery { super::flame::TORN } else { a.ramp }, fiery: a.fiery, ..FxAsk::read(&v, &a.name).expect("a campfire") }
}

/// The second of its loop at which it is so many of its own seconds old.
pub fn when(a: &FxAsk, t: f32) -> f32 {
    ((t - PRIME) * slow(a)).rem_euclid(a.round)
}

/// What its cloud burns with, hot and less so. Of fire's own colours, no paler: a picture makes pink of a bright red.
fn fire(a: &FxAsk) -> [V3; 2] {
    let mix = |a: V3, b: V3, t: f32| -> V3 { std::array::from_fn(|k| a[k] + (b[k] - a[k]) * t) };
    if a.fiery { [[1., 0.68, 0.17], [1., 0.18, 0.007]] } else { [mix(a.ramp[0], [1.; 3], 0.12), mix(a.ramp[1], a.ramp[2], 0.35)] }
}

/// What colour its smoke is at a step of the air: soot, or the fire beside it would make milk of it, and hardly greyer as it
/// thins out: what burns fuel in the open smokes black.
pub(crate) fn smoke(at: usize) -> V3 {
    let k = step(0.4, 1.1, at as f32 / (30. * crate::effect::usual("explosion").pace));
    std::array::from_fn(|i| [0.060, 0.052, 0.046][i] * (1. - k) + [0.15, 0.142, 0.136][i] * k)
}

/// Its cloud, for the picture's air. `under`: where it is when it is told no place.
pub fn cloud(a: &FxAsk, under: V3) -> SmokeAsk {
    let up = [0., 0., a.size * OVER];
    let from = match &a.at { Some(Spot::At(p)) => Spot::At(add(*p, up)), Some(Spot::Of(n, p)) => Spot::Of(n.clone(), add(*p, up)), None => Spot::At(add(under, up)) };
    let size = a.size * high(a);
    SmokeAsk {
        from, kind: kind(a).into(), size: Some(size), much: a.smoke, color: None, fire: Some(fire(a)), glow: a.glow * 4.,
        // Its air is told in its own cells and steps.
        wind: [a.wind[0], a.wind[1]].map(|w| (w * slow(a) * 3.17 / a.size).clamp(-1., 1.)),
        time: Some(a.time + PRIME * slow(a)), seed: a.seed, solid: true, round: Some(a.round), pace: 1. / slow(a), comes: 0.,
    }
}

/// Which way the `i`th of something flies: up more than down.
fn way(seed: u32, i: u32, low: f32) -> V3 {
    let (s, c) = (TAU * luck(seed, i, 1)).sin_cos();
    let z = low + (1. - low) * luck(seed, i, 2);
    let r = (1. - z * z).max(0.).sqrt();
    [r * c, r * s, z]
}

/// Where something thrown at `v` that the air slows by `drag` is after `t`, in the size of all of it.
fn thrown(d: V3, v: f32, drag: f32, t: f32) -> V3 {
    let mut p = mul(d, v / drag * (1. - (-drag * t).exp()));
    p[2] -= FALLS * t * t;
    p
}

pub fn blast(n: &Now) -> Glow {
    let a = n.ask;
    let mid = ((n.phase() * a.round / slow(a) + PRIME) % (a.round / slow(a))).max(0.);
    let mut g = Glow { white: -0.1, soft: a.size * 0.3, ..Default::default() };
    for k in 0..n.here.len() {
        let t = (mid + n.off(k) / slow(a)).max(1e-3);
        let foot = n.here[k].at[0];
        let mut out = Vec::new();
        let put = |p: V3| add(foot, add(mul(p, a.size), [0., 0., a.size * OVER]));
        // As many at every moment: what is not there yet, or no more, is dark.
        let gone = |out: &mut Vec<Line>| out.push(Line { at: [foot; 2], r: [a.size * 1e-3; 2], c: [[0.; 3]; 2], dot: true, hides: 0. });
        let much = (1. - t / 0.16).max(0.);
        out.push(Line { at: [put([0.; 3]); 2], r: [a.size * 0.30; 2], c: [mul(a.ramp[0], 5. * much * much); 2], dot: true, hides: 0. });
        sparks(a, t, mid, &put, &gone, &mut out);
        pieces(a, t, mid, &put, &gone, &mut out);
        if k == n.here.len() / 2 { g.balls.extend(dust(a, t, foot, n.speed(0))) }
        if k == n.here.len() / 2 {
            // What burns is in the cloud, which shows it; what is near is lit from the cloud's outside.
            let burns = step(0., 0.05, t) * (1. - step(0.35, 1.05, t));
            // Just out of it, or its own smoke would hide what they give.
            let (r, up) = (0.32 + 0.23 * (1. - (-12. * t).exp()), 0.24 * t);
            let c = mul({ let f = fire(a); std::array::from_fn(|i| (f[0][i] + f[1][i]) * 0.5) }, 1.1 * a.size * a.size * burns * a.smoke.min(1.) / 18.);
            g.fires = (0..18).map(|i| {
                let z = 1. - 1.55 * (i as f32 + 0.5) / 18.;
                let (s, co) = (i as f32 * 2.399_963).sin_cos();
                // Those that would be in the ground stand on it, as far out as the cloud goes there.
                let z = (r * z).max(0.04 - OVER - up);
                let q = (r * r - z * z).max(0.).sqrt();
                (put([q * co, q * s, z + up]), c)
            }).collect();
        }
        g.lines.push(out);
    }
    // It scorches what is round it.
    let scorched = step(0.03, 0.3, mid) * a.smoke.min(1.);
    if scorched > 0. {
        let round = a.size * 0.24 * scorched.max(0.2);
        g.chars.push(Char { foot: n.mid().at[0], round, high: a.size * 0.8, block: 0.024 * (round / 0.3).powf(0.55), seed: a.seed ^ 0xc4a2, breath: 0., ramp: a.ramp, by: 0. });
    }
    g
}

fn sparks(a: &FxAsk, t: f32, mid: f32, put: &impl Fn(V3) -> V3, gone: &impl Fn(&mut Vec<Line>), out: &mut Vec<Line>) {
    let seed = a.seed ^ 0x7370_6b62;
    for i in 0..(340. * a.sparks).round() as u32 {
        let u = |k: u32| luck(seed, i, k);
        let life = 0.35 + 1.5 * u(3) * u(3);
        if mid > life { gone(out); continue }
        let (d, v) = (way(seed, i, 0.02), 1.0 + 3.4 * u(4) * u(4) + 0.8 * a.wild);
        // They flutter in the air they are thrown through.
        let at = |t: f32| {
            let mut p = thrown(d, v, 2.6, t.max(0.));
            // What comes down on the ground leaps up again, not as high.
            if a.dust > 0. && p[2] < -OVER { p[2] = -OVER + (-OVER - p[2]) * 0.35 * u(11) }
            let s = 0.02 * a.wild * t; add(p, [s * (t * 21. + u(5) * TAU).sin(), s * (t * 17. + u(6) * TAU).sin(), 0.]) };
        let age = t / life;
        // Some are white, most are orange, and all go out red.
        let hot = heat(&a.ramp, (0.42 + 0.7 * u(12) * u(12)) * (1. - age) + 0.06);
        let c = mul(hot, 13. * (1. - age).max(0.).powf(0.7) * step(0., 0.02, t) * (0.6 + 0.8 * u(7)));
        let r = a.size * (0.00045 + 0.0009 * u(8).powi(3));
        // A streak, long or short, that ends in nothing.
        let long = 0.008 + 0.055 * u(13) * u(13);
        out.push(Line { at: [put(at(t)), put(at(t - long))], r: [r, r * 0.25], c: [c, mul(c, 0.12)], dot: false, hides: 0. });
    }
}

/// Pieces of what was there, dark, each at the end of an arm of smoke.
fn pieces(a: &FxAsk, t: f32, mid: f32, put: &impl Fn(V3) -> V3, gone: &impl Fn(&mut Vec<Line>), out: &mut Vec<Line>) {
    const JOINTS: usize = 14;
    let seed = a.seed ^ 0x7069_6563;
    let many = (13. * a.many).round() as u32;
    for i in 0..many {
        let u = |k: u32| luck(seed, i, k);
        // Shared out round it, or they stand in tufts.
        let (s, c) = (TAU * (i as f32 + 0.8 * u(1)) / many as f32 * 5.).sin_cos();
        let z = 0.12 + 0.85 * u(2);
        let r = (1. - z * z).sqrt();
        let (d, v) = ([r * c, r * s, z], 1.5 + 1.5 * u(3));
        let swerve = [(u(4) - 0.5) * 0.25, (u(5) - 0.5) * 0.25, 0.];
        let at = |t: f32| add(thrown(d, v, 1.5, t.max(0.)), mul(swerve, t * t));
        let life = 0.75 + 0.6 * u(6);
        // Its smoke stays where it was let go, widens and thins out. It lets go less and less.
        let long = 0.62f32;
        for j in 0..JOINTS {
            let (near, far) = (j as f32 / JOINTS as f32, (j + 1) as f32 / JOINTS as f32);
            let (e0, e1) = (t - long * near, t - long * far);
            if mid - long * near <= 0.02 { gone(out); continue }
            let there = |e: f32| { let e = e.max(0.); (1. - e / life).max(0.).sqrt() * (1. - (t - e) / long).max(0.) };
            let wide = |e: f32| a.size * (0.009 + 0.062 * (t - e.max(0.)).max(0.).powf(0.7)) * (0.7 + 0.6 * luck(seed ^ 0x55, i, j as u32));
            let hides = (0.62 * a.smoke.min(1.5) * 0.5 * (there(e0) + there(e1))).clamp(0., 0.95);
            // What hides little gives little back.
            let grey = 0.6 * hides * (0.8 + 0.4 * luck(seed ^ 0x56, i, j as u32));
            out.push(Line { at: [put(at(e0)), put(at(e1))], r: [wide(e0), wide(e1)], c: [[grey, grey * 0.96, grey * 0.92]; 2], dot: false, hides });
        }
        let p = at(t);
        if mid > life * 1.6 { gone(out); gone(out); continue }
        let r = a.size * (0.006 + 0.009 * u(7));
        let turn = [(t * 13. + u(8) * TAU).sin(), (t * 11. + u(9) * TAU).cos(), 0.5];
        out.push(Line { at: [put(add(p, mul(unit(turn), 0.006))), put(sub3(p, mul(unit(turn), 0.006)))], r: [r, r * 0.7], c: [[0.10, 0.09, 0.08]; 2], dot: false, hides: 1. });
        // It burns on its way.
        let burns = (1. - t / life).max(0.);
        out.push(Line { at: [put(p), put(at(t - 0.05))], r: [r * 0.9, r * 0.5], c: [mul(heat(&a.ramp, 0.25 + 0.6 * burns), 3.5 * burns * burns), [0.; 3]], dot: false, hides: 0. });
    }
}

fn sub3(a: V3, b: V3) -> V3 {
    add(a, mul(b, -1.))
}

/// How far its ring of dust is after `t`, in its size.
fn front(t: f32) -> f32 {
    0.16 + 0.92 * (1. - (-2.7 * t).exp())
}

/// What it blows off the ground: a ring that runs out along it and rolls over itself, all of one piece, and the thin veil that
/// leaves behind.
fn dust(a: &FxAsk, t: f32, foot: V3, speed: V3) -> Option<Ball> {
    let there = step(0.02, 0.12, t) * (-t * 1.1).exp() * a.dust.min(3.);
    if there < 0.004 { return None }
    let seed = a.seed ^ 0x6475_7374;
    let (go, tube) = (front(t), 0.035 + 0.085 * (1. - (-2.2 * t).exp()));
    // It gets further some ways than others.
    let far = |turn: f32| 1. + 0.13 * (turn * 3. + luck(seed, 1, 90) * TAU).sin() + 0.09 * (turn * 7. + luck(seed, 1, 91) * TAU).sin();
    let out = go * 1.22 + tube * 1.7;
    let (lo, hi) = ([-out, -out, 0.], [out, out, tube * 3.1]);
    let wide = ((hi[0] - lo[0]) * (hi[1] - lo[1]) * hi[2] / 1.8e6).cbrt().max(0.004);
    let n: [usize; 3] = std::array::from_fn(|k| ((hi[k] - lo[k]) / wide).ceil() as usize + 1);
    let still = Noise::new(seed, 0., 1.);
    let mut v = vec![[0f32; 3]; n[0] * n[1] * n[2]];
    v.par_chunks_mut(n[0] * n[1]).enumerate().for_each(|(k, layer)| {
        let z = (k as f32 + 0.5) * wide;
        for (i, o) in layer.iter_mut().enumerate() {
            let (x, y) = (lo[0] + ((i % n[0]) as f32 + 0.5) * wide, lo[1] + ((i / n[0]) as f32 + 0.5) * wide);
            let (rho, turn) = (x.hypot(y), y.atan2(x));
            let on = go * far(turn);
            if rho > on + 1.7 * tube { continue }
            // Its billows go out with it and roll forward over themselves.
            let (rx, ry) = (x / rho.max(1e-4), y / rho.max(1e-4));
            let q = [rx * 11. + (rho - on) * 1.6 / tube * rx, ry * 11. + (rho - on) * 1.6 / tube * ry, (z / tube) * 1.6 + 1.3 * t];
            let b = still.push([q[0] * 0.7, q[1] * 0.7, q[2] * 0.7]);
            let q = add(q, mul(b, 0.45));
            let head = 0.6 * (1. - balls(q, seed).min(1.)) + 0.4 * (1. - balls(mul(q, 2.4), seed ^ 9).min(1.));
            // Higher here, lower there, and nowhere gone.
            let tall = tube * (0.8 + 0.55 * still.cloudy([rx * 2.3, ry * 2.3, 4.4], 2).clamp(-1., 1.));
            let ring = 1. - ((rho - on) / (1.5 * tube)).hypot((z - 0.55 * tall) / (1.25 * tall));
            let ring = step(0., 0.3, ring - 0.85 * (0.62 - head));
            let veil = step(on, on * 0.75, rho) * step(0.05, 0.35, rho) * (-z / (0.022 + 0.03 * t)).exp() * (0.55 + 0.6 * still.cloudy([x * 5., y * 5., 1.1], 3)).max(0.);
            // Its upper side is lit, and the side to the fire; what is under that and in its clefts is not.
            let lit = (0.1 + 0.5 * z / (tall * 1.6) + 0.22 * (on - rho) / tube + 2.2 * (head - 0.38)).clamp(0., 1.);
            *o = [(ring + 0.07 * veil) * there, 0.7 + 1.5 * (1. - lit), 0.];
        }
    });
    // The fire it is lit by goes out.
    let burns = 1. - step(0.35, 1.05, t);
    let warm: V3 = std::array::from_fn(|i| [0.55, 0.47, 0.38][i] * (1. - burns) + [1.7, 0.74, 0.24][i] * burns * a.glow.min(1.5));
    let dark: V3 = std::array::from_fn(|i| [0.10, 0.09, 0.08][i] * (1. - burns) + [0.05, 0.028, 0.018][i] * burns);
    Some(veiled(foot, a.size, speed, [dark, warm], 4.5 / tube.max(0.05), Boxes { lo, wide, n, v }))
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::fx::Here;
    use crate::render::eye::Eye;
    use serde_json::json;

    #[test]
    fn it_flies_out_and_is_over_and_a_large_one_is_slower() {
        let eye = Eye { at: [0., -9., 1.], right: [1., 0., 0.], up: [0., 0., 1.], back: [0., -1., 0.], half: [0.4, 0.4], off: [0.; 2], flat: false, lens: 0., focus: 4., goes: None };
        let at = |size: f32, t: f32| {
            let a = FxAsk::read(&json!({"kind": "explosion", "size": size}), "").unwrap();
            // The clock begins where a still shows it best.
            let n = Now { ask: &a, time: t - PRIME * slow(&a) + a.round, open: 0., here: vec![Here { at: vec![[0.; 3]], past: Vec::new(), bare: false }], body: Vec::new(), eye: &eye, across: 800, exposure: 1., film: false };
            blast(&n).lines.remove(0)
        };
        let seen = |l: &[Line]| l.iter().filter(|l| l.hides > 0.02 || l.c[0][0] > 0.02 && l.hides == 0.).count();
        let far = |l: &[Line]| l.iter().filter(|l| l.hides == 0. && !l.dot && l.c[0][0] > 0.1).map(|l| l.at[0][0].hypot(l.at[0][1])).fold(0f32, f32::max);
        let (early, best, late) = (at(3., 0.05), at(3., 0.42), at(3., 3.5));
        assert!(far(&early) < far(&best) && seen(&best) > 200 && seen(&late) < 12, "{} {} {} {}", far(&early), far(&best), seen(&best), seen(&late));
        assert!(early.iter().chain(&best).chain(&late).all(|l| l.at.iter().flatten().chain(&l.r).all(|x| x.is_finite()) && l.r[0] > 0.));
        let pace = 30. * crate::effect::usual("explosion").pace;
        // Soot, that greys as it thins out, and stays dark: what burns fuel smokes black, and paler was the dust of a wall.
        let (young, old) = (smoke((0.3 * pace) as usize)[0], smoke((1.3 * pace) as usize)[0]);
        assert!(young < 0.1 && old > 2. * young && old < 0.25, "{young} {old}");
        // Four times as large, it takes twice as long to be as far.
        let (a, b) = (far(&at(3., 0.3)) / 3., far(&at(12., 0.6)) / 12.);
        assert!((a - b).abs() < 0.01 && (lasts(12.) / lasts(3.) - 2.).abs() < 1e-3, "{a} {b}");
    }
}
