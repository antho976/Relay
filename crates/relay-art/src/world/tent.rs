//! A ridge tent of canvas on two poles, pitched: its cloth hangs between what holds it, drawn into folds where a rope pulls at
//! it, sewn in panels with a hem along each edge; guy ropes run from its eaves and its poles to pegs driven in aslant, and one
//! half of its door is drawn aside.

use super::kit::{Cut, Works};
use super::prop::Prop;
use crate::model::curve::{bar, frames, long, minus, outer, plus, small, spline, times, way};
use crate::tex::noise;
use relay_mesh::math::D3;
use std::f64::consts::{PI, TAU};

const CANVAS: usize = 0;
const ROPE: usize = 1;
const WOOD: usize = 2;
/// Half as thick as the cloth is drawn: enough that light finds an edge.
const HALF: f64 = 0.0016;

fn step(a: f64, b: f64, x: f64) -> f64 { let t = ((x - a) / (b - a)).clamp(0., 1.); t * t * (3. - 2. * t) }

/// Places along an edge `long` metres: evenly, and close to each other on both sides of each seam.
fn places(long: f64, every: f64, seams: &[f64]) -> Vec<f64> {
    let n = (long / every).ceil().max(2.) as usize;
    let mut v: Vec<f64> = (0..=n).map(|i| long * i as f64 / n as f64).filter(|x| *x <= 0. || *x >= long || seams.iter().all(|s| (x - s).abs() > 0.016)).collect();
    v.extend(seams.iter().flat_map(|s| [-0.0125, -0.0105, 0.0105, 0.0125].map(|d| s + d)).filter(|x| *x > 1e-3 && *x < long - 1e-3));
    v.sort_by(f64::total_cmp);
    v.dedup_by(|a, b| (*a - *b).abs() < 5e-4);
    v
}

/// A piece of cloth `us` by `vs` metres, where `at` puts each place of it. `seams`: along v, at these places of u, two thicknesses
/// lie on each other; and all round it is its hem.
fn cloth(w: &mut Works, us: &[f64], vs: &[f64], seams: &[f64], at: &dyn Fn(f64, f64) -> D3) {
    let (nu, nv) = (us.len(), vs.len());
    let (wide, high) = (us[nu - 1], vs[nv - 1]);
    let e = 2e-3;
    let mut sides: [Vec<u32>; 2] = [Vec::new(), Vec::new()];
    let k = &mut w.parts[CANVAS];
    k.soft = true;
    for v in vs { for u in us {
        let (u0, u1, v0, v1) = ((u - e).max(0.), (u + e).min(wide), (v - e).max(0.), (v + e).min(high));
        let n = way(outer(minus(at(u1, *v), at(u0, *v)), minus(at(*u, v1), at(*u, v0))));
        let edge = u.min(wide - u).min(v.min(high - v));
        let sewn = seams.iter().any(|s| (u - s).abs() < 0.0115) || edge < 0.019;
        let (p, out) = (at(*u, *v), if sewn { HALF * 2.4 } else { HALF });
        for (side, s) in sides.iter_mut().zip([1., -1.]) { side.push(k.point(small(plus(p, times(n, out * s))))) }
    } }
    let uv = |i: usize, j: usize| [us[i] as f32, vs[j] as f32];
    let id = |i: usize, j: usize| j * nu + i;
    for j in 0..nv - 1 { for i in 0..nu - 1 {
        let q = [(i, j), (i + 1, j), (i + 1, j + 1), (i, j + 1)];
        k.quad(q.map(|(i, j)| sides[0][id(i, j)]), q.map(|(i, j)| uv(i, j)));
        let q = [q[0], q[3], q[2], q[1]];
        k.quad(q.map(|(i, j)| sides[1][id(i, j)]), q.map(|(i, j)| uv(i, j)));
    } }
    // Its edge, once round.
    let mut round: Vec<(usize, usize)> = (0..nu - 1).map(|i| (i, 0)).collect();
    round.extend((0..nv - 1).map(|j| (nu - 1, j)));
    round.extend((1..nu).rev().map(|i| (i, nv - 1)));
    round.extend((1..nv).rev().map(|j| (0, j)));
    for i in 0..round.len() {
        let (a, b) = (round[i], round[(i + 1) % round.len()]);
        let (ua, ub) = (uv(a.0, a.1), uv(b.0, b.1));
        let off = |u: [f32; 2]| [u[0] + 0.003, u[1] + 0.003];
        k.quad([sides[1][id(a.0, a.1)], sides[1][id(b.0, b.1)], sides[0][id(b.0, b.1)], sides[0][id(a.0, a.1)]], [off(ua), off(ub), ub, ua]);
    }
    k.soft = false;
    w.one(CANVAS);
}

/// A rope or a pole through these places.
fn cord(w: &mut Works, part: usize, p: &[D3], r: &dyn Fn(f64) -> f64, seg: usize) {
    let f: Vec<(D3, D3, D3)> = frames(p, false, None).iter().map(|f| (f.at, f.x, f.y)).collect();
    let n = f.len();
    if n < 2 { return }
    let mut run = vec![0f32];
    for i in 1..n { run.push(run[i - 1] + long(minus(f[i].0, f[i - 1].0)) as f32) }
    w.parts[part].soft = true;
    bar(&mut w.parts[part], &f, &(0..n).map(|i| r(i as f64 / (n - 1) as f64)).collect::<Vec<_>>(), seg, &run, 0., true, false);
    w.parts[part].soft = false;
    w.one(part);
}

/// A guy rope from `from` to the ground at `to`, its runner, and the peg that holds it.
fn guy(w: &mut Works, from: D3, to: D3) {
    let near = w.level < 2;
    let line = minus(to, from);
    let far = long(line);
    let out = way([line[0], line[1], 0.]);
    // It hangs a little: a hand drew it tight and not a machine.
    let hangs = far * w.d.from(0.012, 0.03);
    let n = if near { 14 } else { 5 };
    let end = [to[0], to[1], to[2] + 0.045];
    let line = minus(end, from);
    let p: Vec<D3> = (0..=n).map(|i| { let t = i as f64 / n as f64; plus(plus(from, times(line, t)), [0., 0., -hangs * 4. * t * (1. - t)]) }).collect();
    let r = 0.0042;
    cord(w, ROPE, &p, &|_| r, if near { 8 } else { 4 });
    // The peg: driven in away from the pull, its head cut to hold the rope.
    let lean = w.d.from(0.30, 0.5);
    let up = way([out[0] * lean, out[1] * lean, 1.]);
    let side = way(outer(up, out));
    let front = outer(side, up);
    let foot = plus(to, times(up, -0.13));
    let map = move |q: D3| plus(foot, plus(plus(times(side, q[0]), times(front, q[1])), times(up, q[2])));
    let top = w.d.from(0.215, 0.25);
    w.turned(WOOD, &[[0., 0.], [0.004, 0.004], [0.0125, 0.09], [0.0135, top - 0.055], [0.0105, top - 0.05], [0.0105, top - 0.042], [0.0145, top - 0.036], [0.0150, top - 0.006], [0.0125, top], [0., top + 0.001]], if near { 12 } else { 5 }, &|_, _| 1., &map);
    if !near { return }
    // Round its neck.
    let tie = plus(foot, times(up, top - 0.046));
    let ring: Vec<D3> = (0..=16).map(|i| { let a = TAU * i as f64 / 16.; plus(tie, plus(plus(times(side, a.cos() * 0.0145), times(front, a.sin() * 0.0145)), times(up, 0.004 * a.sin()))) }).collect();
    cord(w, ROPE, &ring, &|_| r, 8);
    // And its runner: a slip of wood with the rope through it twice.
    let on = 0.24 / far;
    let c = p[(((1. - on) * n as f64) as usize).min(n)];
    let along = way(line);
    let up = way(minus([0., 0., 1.], times(along, along[2])));
    let side = outer(up, along);
    let map = move |q: D3| plus(c, plus(plus(times(along, q[0]), times(side, q[1])), times(up, q[2])));
    w.block(WOOD, [-0.034, -0.0055, -0.011], [0.034, 0.0055, 0.011], &Cut { bevel: 0.003, rough: 0.0004, bulge: 0., grain: 0, knock: 0. }, &map);
    let back: Vec<D3> = (0..=8).map(|i| { let t = i as f64 / 8.; let q = plus(minus(c, times(along, 0.024)), times(minus(tie, minus(c, times(along, 0.024))), t)); plus(q, [0., 0., 0.013 * (1. - t) - 0.05 * t * (1. - t)]) }).collect();
    cord(w, ROPE, &back, &|_| r, 8);
}

/// It: `size` across at the ground, from door to back, and to its ridge. Its door looks to -y.
pub(super) fn tent(w: &mut Works, s: &Prop) {
    let [wide, deep, high] = s.size;
    let seed = s.seed as u32;
    let slack = 0.7 + 0.9 * s.age + w.d.from(0., 0.3);
    let n = |x: f64, y: f64, k: u32| noise::smooth([x as f32, y as f32, k as f32 * 3.7], seed ^ (k * 7919), [0; 3]) as f64;
    let every = [0.045, 0.09, 0.2, 0.45][w.level.min(3) as usize];
    let half = wide / 2.;
    let eave = high * 0.24;
    let out = half * 0.94;
    let slope = out.hypot(high - eave);
    // Where ropes hold its eave, and a strip of cloth is as wide as a loom made it.
    let ties = ((deep / 0.75).round() as usize).max(2);
    let seams: Vec<f64> = { let m = (deep / 0.78).round().max(1.); (1..m as usize).map(|i| deep * i as f64 / m).collect() };
    let ridge = |u: f64| high - 0.035 * slack * high * (PI * u / deep).sin().powi(2);
    // How far a place along it is from the nearest rope, 0 to 1 half way between two.
    let between = |u: f64| { let x = u / deep * ties as f64; (x - x.round()).abs() * 2. };
    // Folds that run out from each rope and die away.
    let drawn = |u: f64, v: f64, from: f64| -> f64 {
        (0..=ties).map(|i| {
            let x = u - deep * i as f64 / ties as f64;
            let far = x.hypot(v - from);
            let turn = x.atan2((from - v).abs() + 0.02);
            0.010 * slack * step(0.015, 0.09, far) * (-far / 0.24).exp() * (turn * 6.5 + 1.7 * i as f64 + n(i as f64, turn, 3)).sin()
        }).sum()
    };
    let wall = eave - 0.015;
    let all = slope + wall;
    for e in [-1f64, 1.] {
        // From the ridge down its slope, over the eave and down its wall.
        let at = |u: f64, v: f64| -> D3 {
            let t = (v / slope).min(1.);
            let top = ridge(u);
            let down = ((v - slope) / wall).clamp(0., 1.);
            // It sags between ridge and eave, more half way between the poles, and hangs in at the eave between two ropes.
            let sag = slack * (0.045 * slope * 4. * t * (1. - t) * (0.55 + 0.45 * (PI * u / deep).sin()) + 0.018 * between(u).powi(2) * step(0.45, 1., t) * (1. - down * 0.6));
            let k = [e * (high - eave) / slope, 0., out / slope];
            let fine = 0.007 * slack * n(u * 3.1, v * 2.3 + e, 1) + 0.0025 * n(u * 9., v * 8. + e, 2);
            let mut p = [e * out * t, u - deep / 2., top + (eave - top) * t];
            let push = fine * step(0., 0.08, v) + drawn(u, v, slope) - sag;
            p = plus(p, times(k, push));
            if down > 0. {
                // Its wall is pegged at its foot where the ropes are, a little out, and lifts between.
                let lift = 0.030 * slack * between(u).powf(1.6);
                let wave = 0.012 * slack * (u * 21. + 2. * n(u * 2., e, 5)).sin() * down * (0.4 + 0.6 * between(u));
                p = [p[0] + e * ((half - out) * down.powf(0.8) + wave - 0.02 * between(u) * down), p[1], p[2] + (0.012 + lift - eave) * down];
                p[2] = p[2].max(0.004);
            }
            p
        };
        let us = places(deep, every, &seams);
        let mut vs = places(slope, every, &[]);
        vs.extend(places(wall, every.min(wall / 3.), &[]).into_iter().skip(1).map(|v| v + slope));
        // The outer side looks out: across the ridge the other way round.
        if e > 0. { cloth(w, &us, &vs, &seams, &|u, v| at(deep - u, v)) } else { cloth(w, &us, &vs, &seams, &at) }
        for i in 0..=ties {
            let u = deep * i as f64 / ties as f64;
            let p = at(u, slope);
            let far = w.d.from(0.62, 0.78) * high * 0.55;
            let aside = (i as f64 / ties as f64 - 0.5) * 0.36 + w.d.from(-0.05, 0.05);
            guy(w, p, [p[0] + e * far, p[1] + aside, 0.]);
            if w.level == 0 {
                // A loop at its foot, over a small peg.
                let q = at(u, all);
                let foot = [q[0] + e * 0.05, q[1] + w.d.from(-0.02, 0.02), 0.];
                cord(w, ROPE, &spline(&[plus(q, [0., 0., 0.012]), plus(foot, [0., 0.012, 0.022]), plus(foot, [e * 0.018, 0., 0.02]), plus(foot, [0., -0.012, 0.022]), plus(q, [0., 0.004, 0.012])], false, 5), &|_| 0.0035, 6);
                let map = move |p: D3| [foot[0] + e * (p[0] + 0.35 * p[2]), foot[1] + p[1], p[2]];
                w.turned(WOOD, &[[0., -0.08], [0.009, -0.03], [0.010, 0.030], [0.013, 0.036], [0.012, 0.05], [0., 0.052]], 10, &|_, _| 1., &map);
            }
        }
    }
    // Its ends: at the back two halves laced, at the door one hangs shut and the other is drawn aside and tied.
    let edge = |x: f64, front: bool| -> f64 { let u = if front { 0. } else { deep }; let t = (x / out).min(1.); let z = ridge(u) + (eave - ridge(u)) * t; if x > out { eave * (1. - (x - out) / (half - out)).max(0.) } else { z } };
    let m = 24usize.max((half / every) as usize);
    for (front, e) in [(false, -1f64), (false, 1.), (true, -1.), (true, 1.)] {
        let y = if front { -deep / 2. + 0.018 } else { deep / 2. - 0.018 };
        let open = front && e > 0.;
        let side = half - 0.02;
        let hang = move |u: f64, v: f64| -> D3 {
            // u from its free edge in the middle out to the side, v from its foot up, 0 to 1 of the height there.
            let x = u.min(side);
            let top = (edge(x, front) - 0.012).max(0.03);
            let z = 0.02 + (top - 0.02) * v;
            let fold = 0.018 * slack * (x * 17. + 1.5 * n(x * 3., v, 7)).sin() * (1. - v).powf(0.7) * step(0., 0.12, side - x) + 0.010 * n(x * 4., z * 3. + e, 8) * (1. - v * v);
            if !open { return [e * (x + if x < 0.02 { 0.012 } else { 0. }), y + fold * if front { 1. } else { -1. } + if e > 0. { 0.006 } else { -0.006 }, z] }
            // Gathered to a tie at two fifths of the way up: from there it falls in folds, above it fans out to the ridge.
            let tie = [side * 0.80, high * 0.36];
            let near = (-((z - tie[1]) / (high * 0.30)).powi(2)).exp();
            let below = step(tie[1] + 0.05, tie[1] - 0.25, z);
            let to = tie[0] + (x - side * 0.5) * (0.075 + 0.27 * below);
            let much = near.max(below * 0.93) * (1. - step(0.93, 1., v));
            let x1 = x + (to - x) * much;
            // Folds of every size, no two alike, that run into each other on their way down.
            let own = x * 30. + 2.6 * n(x * 2.7, z * 0.9, 9) + 1.2 * n(x * 7., z * 1.7, 10);
            let pleat = much * (0.030 * own.sin() * (0.7 + 0.6 * n(x * 5., 1., 11)) * (0.45 + 0.9 * below) + 0.018 * (x * 11. + n(z * 2., x * 2., 12)).cos());
            // No farther out than its own side of the tent is there.
            let most = { let z = z.min(ridge(0.) - 0.01); if z <= eave { half - (half - out) * z / eave } else { out * (ridge(0.) - z) / (ridge(0.) - eave) } } - 0.035;
            [x1.min(most.max(x.min(0.02))), y - 0.055 * much + fold * (1. - much) + pleat, z]
        };
        let m = if open && w.level < 2 { m * 4 } else { m };
        let us: Vec<f64> = (0..=m).map(|i| side * i as f64 / m as f64).collect();
        let rows = ((high / every) as usize).max(6);
        let vs: Vec<f64> = (0..=rows).map(|i| i as f64 / rows as f64).collect();
        // Seen from outside: to the right of the door, or at the back's left, its places run the other way.
        let turned = (e > 0.) != front;
        cloth_sized(w, &us, &vs, side, high, turned, &hang);
        if open && w.level < 2 {
            let c = [side * 0.80, y - 0.055, high * 0.36];
            let ring: Vec<D3> = (0..=20).map(|i| { let a = TAU * i as f64 / 20.; [c[0] + 0.054 * a.cos(), c[1] + 0.046 * a.sin(), c[2] + 0.010 * (a * 2.).sin()] }).collect();
            cord(w, ROPE, &ring, &|_| 0.005, 8);
            for d in [-0.03, 0.035] { cord(w, ROPE, &spline(&[[c[0] - 0.01, c[1] - 0.049, c[2]], [c[0] - 0.01 + d * 0.5, c[1] - 0.066, c[2] - 0.05], [c[0] - 0.01 + d, c[1] - 0.072, c[2] - 0.17]], false, 5), &|_| 0.0045, 7) }
        }
    }
    // Its poles, through the ridge, and the ropes that hold them up.
    for e in [-1f64, 1.] {
        let y = e * (deep / 2. - 0.06);
        let up = high + 0.075;
        let bow = [w.d.from(-0.010, 0.010), w.d.from(-0.010, 0.010)];
        let p: Vec<D3> = (0..=10).map(|i| { let t = i as f64 / 10.; let b = (PI * t).sin(); [bow[0] * b, y + bow[1] * b, -0.05 + (up + 0.05) * t] }).collect();
        cord(w, WOOD, &p, &|t| 0.024 - 0.005 * t + 0.0012 * (t * 31.).sin(), [16, 10, 6, 5][w.level.min(3) as usize]);
        let top = [0., y, high + 0.035];
        if w.level < 2 {
            for k in 0..3 { let ring: Vec<D3> = (0..=14).map(|i| { let a = TAU * i as f64 / 14.; [0.0225 * a.cos(), y + 0.0225 * a.sin(), top[2] - 0.009 + 0.0085 * k as f64 + 0.003 * a.sin()] }).collect(); cord(w, ROPE, &ring, &|_| 0.0042, 7) }
        }
        for x in [-1f64, 1.] { let aside = high * w.d.from(0.36, 0.46); let to = [x * aside, y + e * high * w.d.from(0.80, 0.95), 0.]; guy(w, plus(top, [x * 0.018, e * 0.018, 0.]), to) }
    }
}

/// A piece whose places are told in shares of its height.
fn cloth_sized(w: &mut Works, us: &[f64], vs: &[f64], wide: f64, high: f64, turned: bool, at: &dyn Fn(f64, f64) -> D3) {
    let v: Vec<f64> = vs.iter().map(|v| v * high).collect();
    if turned { cloth(w, us, &v, &[], &|u, v| at(wide - u, v / high)) } else { cloth(w, us, &v, &[], &|u, v| at(u, v / high)) }
}
