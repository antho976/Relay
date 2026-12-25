//! An explosion: a cloud that burns from within, by the simulation smoke is made with ([`crate::fluid`]), and what flies
//! out of it: a flash, sparks, pieces that draw smoke behind them, and dust that runs out over the ground.
//!
//! All of it goes by one clock, a second of which is as long as one of `USUAL` metres takes for it: a larger one is slower.

use super::ask::FxAsk;
use super::glow::{heat, Glow, Line};
use super::noise::{luck, step};
use super::Now;
use crate::render::mood::{SmokeAsk, Spot};
use relay_mesh::math::{add, mul, unit, V3};
use std::f32::consts::TAU;

/// As wide as this, its clock is a clock.
const USUAL: f32 = 3.;
/// When it is at its best: what a still shows.
const PRIME: f32 = 0.42;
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
pub const FILM: (usize, usize) = (8, 256);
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

fn sheet(a: &FxAsk) -> crate::effect::Ask {
    let ask = crate::effect::Ask::read(&serde_json::json!({"kind": kind(a)})).expect("one of its kinds");
    crate::effect::Ask { seed: a.seed, thick: ask.thick * a.smoke.max(0.05), ..ask }
}

/// That film, and the light that gets to it from each side, half as large.
pub fn film(a: &FxAsk) -> [Vec<u8>; 2] {
    let ask = sheet(a);
    let n = FILM.0 * FILM.0;
    // One of the usual size: the game plays that of a larger one slower.
    let whole = lasts(USUAL) * 30. * ask.pace;
    let mut steps: Vec<usize> = Vec::with_capacity(n);
    for i in 0..n {
        let s = (whole * (i as f32 / (n - 1) as f32).powf(LATER)).round() as usize;
        steps.push(s.max(steps.last().map_or(1, |l| l + 1)));
    }
    // Nothing of it is left in the last.
    crate::effect::sheet::numbers(&ask, &steps, FILM.0, FILM.1, |i| step(0., 0.5, 1. - i as f32 / (n - 1) as f32))
}

/// What a game needs to know to have one go alike: seconds, and the rest in parts of its size.
pub fn told(a: &FxAsk) -> serde_json::Value {
    let r = |x: f32| ((x as f64) * 1e4).round() / 1e4;
    let all = lasts(a.size) / a.speed.max(0.05);
    let mut v = serde_json::json!({"lasts_s": r(all), "second_s": r(slow(a)), "over": r(OVER), "falls": r(FALLS), "card": crate::effect::sheet::card(&sheet(a)).map(|x| r(x * high(a))), "film": [FILM.0, r(all), r(LATER)]});
    for (k, x) in [("many", a.many), ("smoke", a.smoke), ("dust", a.dust)] { v[k] = serde_json::json!(r(x)) }
    v["wind"] = serde_json::json!(a.wind.map(r));
    v
}

/// The second of its loop at which it is so many of its own seconds old.
pub fn when(a: &FxAsk, t: f32) -> f32 {
    ((t - PRIME) * slow(a)).rem_euclid(a.round)
}

/// What its cloud burns with, hot and less so. Of fire's own colours, no paler: a picture makes pink of a bright red.
fn fire(a: &FxAsk) -> [V3; 2] {
    let mix = |a: V3, b: V3, t: f32| -> V3 { std::array::from_fn(|k| a[k] + (b[k] - a[k]) * t) };
    if a.fiery { [[1., 0.74, 0.22], [1., 0.25, 0.013]] } else { [mix(a.ramp[0], [1.; 3], 0.12), mix(a.ramp[1], a.ramp[2], 0.35)] }
}

/// What colour its smoke is at a step of the air: soot while it burns, or the fire beside it would make milk of it, and
/// greyer as it thins out.
pub(crate) fn smoke(at: usize) -> V3 {
    let k = step(0.4, 1.1, at as f32 / (30. * crate::effect::usual("explosion").pace));
    std::array::from_fn(|i| [0.085, 0.07, 0.06][i] * (1. - k) + [0.44, 0.42, 0.40][i] * k)
}

/// Its cloud, for the picture's air. `under`: where it is when it is told no place.
pub fn cloud(a: &FxAsk, under: V3) -> SmokeAsk {
    let up = [0., 0., a.size * OVER];
    let from = match &a.at { Some(Spot::At(p)) => Spot::At(add(*p, up)), Some(Spot::Of(n, p)) => Spot::Of(n.clone(), add(*p, up)), None => Spot::At(add(under, up)) };
    let size = a.size * high(a);
    SmokeAsk {
        from, kind: kind(a).into(), size: Some(size), much: a.smoke, color: None, fire: Some(fire(a)), glow: a.glow * 2.4,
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
        dust(a, t, foot, &mut out);
        if k == n.here.len() / 2 {
            // What burns is in the cloud, which shows it; what is near is lit from the cloud's outside.
            let burns = step(0., 0.05, t) * (1. - step(0.35, 1.05, t));
            // Just out of it, or its own smoke would hide what they give.
            let (r, up) = (0.32 + 0.23 * (1. - (-12. * t).exp()), 0.24 * t);
            let c = mul({ let f = fire(a); std::array::from_fn(|i| (f[0][i] + f[1][i]) * 0.5) }, 0.45 * a.size * a.size * burns * a.smoke.min(1.) / 18.);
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
    g
}

fn sparks(a: &FxAsk, t: f32, mid: f32, put: &impl Fn(V3) -> V3, gone: &impl Fn(&mut Vec<Line>), out: &mut Vec<Line>) {
    let seed = a.seed ^ 0x7370_6b62;
    for i in 0..(190. * a.sparks).round() as u32 {
        let u = |k: u32| luck(seed, i, k);
        let life = 0.35 + 1.5 * u(3) * u(3);
        if mid > life { gone(out); continue }
        let (d, v) = (way(seed, i, 0.02), 1.0 + 3.4 * u(4) * u(4) + 0.8 * a.wild);
        // They flutter in the air they are thrown through.
        let at = |t: f32| { let p = thrown(d, v, 2.6, t.max(0.)); let s = 0.02 * a.wild * t; add(p, [s * (t * 21. + u(5) * TAU).sin(), s * (t * 17. + u(6) * TAU).sin(), 0.]) };
        let age = t / life;
        let hot = heat(&a.ramp, 1.05 - age * 0.95);
        let c = mul(hot, 7. * (1. - age).max(0.).powf(0.7) * step(0., 0.02, t) * (0.6 + 0.8 * u(7)));
        let r = a.size * (0.0011 + 0.0022 * u(8).powi(3));
        // A streak: as far as it goes in a fortieth of a second, thin behind.
        out.push(Line { at: [put(at(t)), put(at(t - 0.026))], r: [r, r * 0.4], c: [c, mul(c, 0.25)], dot: false, hides: 0. });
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

/// What it blows off the ground: a ring that runs out along it and rolls over itself, and what that leaves behind.
fn dust(a: &FxAsk, t: f32, foot: V3, out: &mut Vec<Line>) {
    let seed = a.seed ^ 0x6475_7374;
    // Many small ones: a few large ones are seen for what they are, round and soft.
    let many = (1500. * a.dust).round() as u32;
    for i in 0..many {
        let u = |k: u32| luck(seed, i, k);
        let turn = TAU * (i as f32 * 0.618_034 + 0.3 * u(1) / many as f32).fract();
        let (s, c) = turn.sin_cos();
        // It gets further some ways than others.
        let far = 1. + 0.13 * (turn * 3. + luck(seed, 1, 90) * TAU).sin() + 0.09 * (turn * 7. + luck(seed, 1, 91) * TAU).sin() + 0.05 * (u(7) - 0.5);
        let ring = i % 3 != 0;
        let tube = 0.022 + 0.055 * (1. - (-2.2 * t).exp());
        let roll = TAU * u(2) + 5. * (1. - (-1.6 * t).exp());
        let (r, z) = if ring { (front(t) * far + tube * roll.cos() * u(9).sqrt(), tube * (0.9 + roll.sin() * u(9).sqrt())) } else { (front(t) * far * (0.25 + 0.75 * u(2).sqrt()), 0.012 + 0.07 * u(4) * u(4) * (0.4 + t).min(1.6)) };
        let wide = a.size * (0.008 + 0.021 * u(3) * u(3)) * (0.65 + 1.2 * t).min(2.3);
        let there = step(0.02, 0.12, t) * (-t * if ring { 1.25 } else { 1.0 }).exp() * (0.55 + 0.6 * u(5));
        // They lie in clumps, with gaps between.
        let clump = 0.35 + 0.9 * luck(seed, (turn * 9.).floor() as u32 * 7 + (r * 9.) as u32, 92);
        let hides = (there * clump * if ring { 0.50 } else { 0.34 }).min(0.9);
        // Its upper side is lit, and what is under that is not.
        let shade = (0.62 + 0.45 * u(6) + if ring { 0.22 * roll.sin() } else { 0. }) * hides;
        out.push(Line { at: [add(foot, [r * c * a.size, r * s * a.size, z * a.size + wide * 0.3]); 2], r: [wide; 2], c: [[1.9 * shade, 1.6 * shade, 1.28 * shade]; 2], dot: true, hides });
    }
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
        assert!(smoke((0.3 * pace) as usize)[0] < 0.1 && smoke((1.3 * pace) as usize)[0] > 0.4);
        // Four times as large, it takes twice as long to be as far.
        let (a, b) = (far(&at(3., 0.3)) / 3., far(&at(12., 0.6)) / 12.);
        assert!((a - b).abs() < 0.01 && (lasts(12.) / lasts(3.) - 2.).abs() < 1e-3, "{a} {b}");
    }
}
