//! Light from one place to another: a beam with threads wound round its core, lightning that forks, and a stream
//! of threads and drops that goes along a path.

use super::curve::{ends, Curve};
use super::glow::{heat, Glow, Line};
use super::noise::{hash, luck, square, step, way, Noise};
use super::Now;
use relay_mesh::math::{add, dot, len, mul, sub, unit, V3};
use std::f32::consts::TAU;

/// A line through places, each with how bright it is there.
fn strand(out: &mut Vec<Line>, r: impl Fn(f32) -> f32, n: usize, at: impl Fn(f32) -> (V3, V3)) {
    let mut was: Option<(V3, V3, f32)> = None;
    for i in 0..=n {
        let s = i as f32 / n as f32;
        let ((p, c), w) = (at(s), r(s));
        if let Some((o, oc, ow)) = was {
            out.push(Line { at: [o, p], r: [ow, w], c: [oc, c], dot: false, hides: 0. });
        }
        was = Some((p, c, w));
    }
}

fn spark(out: &mut Vec<Line>, p: V3, tail: V3, r: f32, c: V3) {
    out.push(Line { at: [p, add(p, tail)], r: [r; 2], c: [c, mul(c, 0.35)], dot: true, hides: 0. });
}

/// Something that never shows, for one that has no part in this picture: each moment has as many lines as the next.
fn none(out: &mut Vec<Line>, p: V3) {
    out.push(Line { at: [p; 2], r: [1e-3; 2], c: [[0.; 3]; 2], dot: true, hides: 0. });
}

/// The way out of whatever a beam strikes: up, where it comes from above; else back along it.
fn off_it(t: V3) -> V3 {
    if t[2] < -0.35 { [0., 0., 1.] } else { mul(t, -1.) }
}

/// What it comes out of: a star, too bright to look at, with rays and a long streak across the lens.
fn star(n: &Now, at: V3, w: f32, k: f32, seed: u32, out: &mut Vec<Line>) {
    let a = n.ask;
    let (x, y) = (n.eye.right, n.eye.up);
    spark(out, at, [0.; 3], w * 1.9, mul(a.ramp[2], 0.8 * k));
    spark(out, at, [0.; 3], w * 0.85, mul(a.ramp[1], 1.2 * k));
    spark(out, at, [0.; 3], w * 0.34, mul(a.ramp[0], 8. * k));
    let mut ray = |way: f32, long: f32, thin: f32, c: V3| {
        let (s, co) = way.sin_cos();
        let d = add(mul(x, co), mul(y, s));
        let p = add(at, mul(d, w * 0.1));
        for (from, to, c0, c1) in [(0., 0.3, 1., 0.3), (0.3, 1., 0.3, 0.)] {
            out.push(Line { at: [add(p, mul(d, long * from)), add(p, mul(d, long * to))], r: [thin * (1. - 0.6 * from), thin * (1. - 0.6 * to)], c: [mul(c, c0), mul(c, c1)], dot: false, hides: 0. });
        }
    };
    let beat = Noise::new(seed ^ 0x3a, n.phase(), n.times(1.5));
    for i in 0..18 {
        let u = |j: u32| luck(seed ^ 0x5a, i, j);
        let live = (0.55 + 0.6 * beat.at([i as f32 * 3.1, 0.4, 0.])).max(0.);
        ray(TAU * (i as f32 + 0.8 * u(0)) / 18., w * (0.8 + 1.7 * u(1) * u(1)) * live, w * 0.035, mul(heat(&a.ramp, 0.75), 1.3 * k * live));
    }
    for way in [0., TAU / 2.] {
        ray(way, w * 5.5, w * 0.05, mul(heat(&a.ramp, 0.6), 0.9 * k));
    }
}

/// Where it strikes: a flash, rays, rings that go out from it, and sparks that fly and fall.
#[allow(clippy::too_many_arguments)]
fn strike(n: &Now, at: V3, up: V3, w: f32, k: f32, seed: u32, off: f32, rings: bool, out: &mut Vec<Line>) {
    let a = n.ask;
    let (x, y) = square(up);
    let p = add(at, mul(up, w * 0.12));
    spark(out, p, [0.; 3], w * 2.6, mul(a.ramp[2], 0.7 * k));
    spark(out, p, [0.; 3], w * 1.05, mul(a.ramp[1], 1.3 * k));
    spark(out, p, [0.; 3], w * 0.42, mul(a.ramp[0], 7. * k));
    // Rings along what it strikes.
    for i in 0..if rings { 3 } else { 0 } {
        let rate = n.times(0.7);
        let age = (n.phase() * rate + i as f32 / 3.).fract() + off / a.round * rate;
        let far = w * (0.35 + 2.6 * age.max(0.).powf(0.6));
        let c = mul(heat(&a.ramp, 0.62 - 0.4 * age), 0.9 * k * step(0., 0.1, age) * (1. - age).max(0.).powi(2));
        strand(out, |_| w * 0.03 * (1. + 2. * age), 40, |s| { let (sn, cs) = (s * TAU).sin_cos(); (add(add(at, mul(up, w * 0.02)), add(mul(x, cs * far), mul(y, sn * far))), c) });
    }
    // Rays that flare and are gone.
    for i in 0..14 {
        let rate = n.times(1.4 + 2. * luck(seed, i, 0));
        let t = n.phase() * rate + luck(seed, i, 1);
        let (own, age) = (hash(seed ^ (t.floor() as u32 % rate as u32) << 8), t.fract());
        let d = way(own, i, 2);
        let d = unit(add(d, mul(up, 0.9 - dot(d, up).min(0.) * 1.2)));
        let long = w * (0.7 + 2.2 * luck(own, i, 5)) * step(0., 0.3, age);
        let c = mul(heat(&a.ramp, 0.8), 1.6 * k * (1. - age).powi(2));
        out.push(Line { at: [add(p, mul(d, w * 0.1)), add(p, mul(d, long))], r: [w * 0.035, w * 0.008], c: [c, [0.; 3]], dot: false, hides: 0. });
    }
    for i in 0..(70. * a.sparks) as u32 {
        let u = |k: u32| luck(seed ^ 0x55, i, k);
        let rate = n.times(0.9 + 0.8 * u(0));
        let t = n.phase() * rate + u(1);
        let own = seed ^ (t.floor() as u32 % rate as u32).wrapping_mul(0x71);
        let age = t.fract() + off / a.round * rate;
        if !(0. ..1.).contains(&age) {
            none(out, p);
            continue;
        }
        let d = way(own, i, 3);
        let d = unit(add(d, mul(up, 1. - dot(d, up).min(0.) * 1.6)));
        // Thrown, slowed by the air, and falling.
        let far = w * (1.2 + 5.5 * u(6) * u(6));
        let fly = |g: f32| { let m = 1. - (1. - g).powi(2); let q = add(p, mul(d, far * m)); [q[0], q[1], q[2] - far * 0.55 * g * g] };
        let (q, was) = (fly(age), fly((age - 0.05).max(0.)));
        let c = mul(heat(&a.ramp, 1. - 0.6 * age), 3. * k.min(1.) * (1. - age));
        spark(out, q, sub(was, q), w * (0.012 + 0.028 * u(7) * u(7)), c);
    }
}

pub fn beam(n: &Now) -> Glow {
    let a = n.ask;
    let (w, seed, phase) = (a.size / 2., a.seed.wrapping_mul(7919) ^ 0xbea, n.phase());
    let noise = Noise::new(seed, phase, n.times(0.8));
    let fast = Noise::new(seed ^ 77, phase, n.times(2.));
    let mut g = Glow::default();
    for k in 0..n.here.len() {
        let c = Curve::new(&n.here[k].at, a.bend * 0.25);
        let off = n.off(k);
        let t = phase + off / a.round;
        let mut out = Vec::new();
        // As fine along as it needs to be for what winds round it.
        let turns = a.twist * (c.long / (a.size * 9.)).clamp(0.5, 24.);
        let fine = ((c.long / a.size * 9.) as usize).clamp(48, 420).max((turns.abs() * 18.) as usize).min(420);
        let flow = n.times(1.1) * 0.9;
        // It trembles, all of it, and more so in waves that go along it.
        let shake = 1. + 0.1 * a.wild * fast.at([3.3, 1.7, 0.5]);
        let wave = |s: f32| (0.8 + 0.2 * noise.at([s * c.long / a.size * 0.35 - Noise::WRAP as f32 * t * n.times(0.25), 0.3, 7.])) * shake;
        let sway = |s: f32| -> [f32; 2] { let q = s * c.long / a.size * 0.22; let e = ends(s, 0.12, 0.12) * a.wild; [noise.at([q, 4.1, 0.]) * 0.14 * e, noise.at([q, 0., 9.2]) * 0.14 * e] };
        let few = (fine / 5).max(24);
        let axis = |s: f32| { let [x, y] = sway(s); c.beside(s, x * w, y * w) };
        // The air it lights, its body and its core: most where it comes from.
        let thins = |s: f32| 1. - 0.45 * s;
        strand(&mut out, |_| w * 1.5, few, |s| (axis(s), mul(a.ramp[2], 0.26 * wave(s) * thins(s))));
        strand(&mut out, |_| w * 0.42, few, |s| (axis(s), mul(a.ramp[1], 0.34 * wave(s) * thins(s))));
        // Veils beside it: long faint streaks that come and go, some well off from it.
        for i in 0..(24. * a.many).round() as u32 {
            let u = |k: u32| luck(seed ^ 0x7e, i, k);
            let (rho, side, own) = (0.3 + 1.7 * u(0), u(1) * TAU, u(2) * 60.);
            let (sn, cs) = (side + TAU * phase * n.times(0.1) * if i % 2 == 0 { 1. } else { -1. }).sin_cos();
            strand(&mut out, |s| w * (0.05 + 0.13 * u(3)) * (0.6 + 0.8 * s), few, |s| {
                let q = s * c.long / a.size * 0.1;
                let lit = step(0.05, 0.75, noise.at([q - Noise::WRAP as f32 * t * n.times(0.06), own, 3.]) + 0.35);
                (c.beside(s, rho * cs * w * (0.35 + 0.65 * ends(s, 0.2, 0.1)), rho * sn * w * (0.35 + 0.65 * ends(s, 0.2, 0.1))), mul(heat(&a.ramp, 0.3 + 0.25 * u(4)), 0.75 * lit * ends(s, 0.02, 0.06) * shake * thins(s)))
            });
        }
        strand(&mut out, |s| w * 0.16 * (0.7 + 0.45 * wave(s)), fine / 2, |s| (axis(s), mul(heat(&a.ramp, 0.85), 1.4 * wave(s) * thins(s))));
        strand(&mut out, |s| w * 0.06 * (0.6 + 0.6 * wave(s)), fine / 2, |s| (axis(s), mul(a.ramp[0], 7. * wave(s) * thins(s))));
        // Threads: some that all but follow it, some wound round it, each with light running down it.
        for i in 0..(22. * a.many).round() as u32 {
            let u = |k: u32| luck(seed, i, k);
            let wound = i % 3 != 0;
            let (rho, side) = (if wound { 0.3 + 0.7 * u(0) } else { 0.15 + 0.95 * u(0) }, u(1) * TAU);
            let wind = if wound { turns * (0.7 + 0.6 * u(2)) * if i % 6 == 1 { -1. } else { 1. } } else { 0. };
            let spin = n.times(0.5 + 0.5 * u(3)) * if wind < 0. { -1. } else { 1. };
            let (often, own) = ((c.long / a.size * (0.12 + 0.16 * u(4))).max(0.6), u(5));
            let thin = w * (0.018 + 0.026 * u(6) * u(6));
            strand(&mut out, |_| thin, fine, |s| {
                let [x, y] = sway(s);
                let q = s * c.long / a.size;
                let e = ends(s, 0.06, 0.04);
                let r = rho * (0.25 + 0.75 * e) * (1. + 0.45 * a.wild * noise.at([q * 0.6, own * 9., t * 0.]) * e);
                let (sn, cs) = (side + TAU * (wind * s - spin * t)).sin_cos();
                let jig = fast.at([q * 1.4 + own * 31., own * 7., 3.]) * 0.07 * a.wild * e;
                let run = 0.5 + 0.5 * (TAU * (often * s - flow * t - own)).sin();
                let k = (0.12 + 0.88 * step(0.35, 1., run)) * (0.5 + 0.5 * u(7));
                (c.beside(s, (x + r * cs + jig) * w, (y + r * sn - jig) * w), mul(heat(&a.ramp, 0.42 + 0.5 * run * run), 1.5 * k * shake))
            });
        }
        // Flecks that go along with it.
        for i in 0..(90. * a.sparks * (c.long / (a.size * 12.)).clamp(0.5, 4.)) as u32 {
            let u = |k: u32| luck(seed ^ 0x99, i, k);
            let rate = n.times(0.5 + 0.7 * u(0));
            let s = (phase * rate + u(1)).fract() + off / a.round * rate;
            if !(0. ..1.).contains(&s) { none(&mut out, n.here[k].at[0]); continue }
            let (r, side) = (w * (0.3 + 1.5 * u(2) * u(2)), TAU * (u(3) + 0.8 * s * a.twist.signum()));
            let at = |s: f32| c.beside(s, r * (side + s * 3.).cos(), r * (side + s * 3.).sin());
            let k = ends(s, 0.1, 0.05) * (0.3 + 0.7 * (0.5 + 0.5 * (TAU * (s * 5. + u(4))).sin()));
            let p = at(s);
            spark(&mut out, p, sub(at((s - 0.012).max(0.)), p), w * (0.012 + 0.03 * u(5).powi(3)), mul(heat(&a.ramp, 0.9), 2.4 * k));
        }
        if a.source {
            let (p0, ways) = c.at(0.);
            star(n, p0, w * 1.1, shake, seed ^ 0x3c, &mut out);
            // Threads that break out where it starts, whip round and are drawn into it.
            for i in 0..(26. * a.many).round() as u32 {
                let rate = n.times(0.9 + 1.2 * luck(seed ^ 0x2d, i, 0));
                let t = phase * rate + luck(seed ^ 0x2d, i, 1);
                let (own, age) = (hash(seed ^ i << 9 ^ (t.floor() as u32 % rate as u32)), t.fract() + off / a.round * rate);
                let u = |k: u32| luck(own, 1, k);
                let out_ = add(mul(way(own, 2, 0), 1.), mul(ways[0], -0.35));
                let (d, far) = (unit(out_), w * (1. + 2.6 * u(3) * u(3)));
                let (e, _) = square(d);
                let k = step(0., 0.2, age) * step(1., 0.45, age) * (0.4 + 0.6 * u(4));
                let own_ = u(5) * 40.;
                strand(&mut out, |x| w * (0.05 - 0.032 * x), 26, |x| {
                    // Out along its way and round, and back towards the beam.
                    let b = add(mul(d, far * (TAU * 0.42 * x).sin()), mul(e, far * 0.55 * (1. - (TAU * 0.42 * x).cos()) * 0.5 * (0.4 + age)));
                    let j = fast.push([x * 2.6 + own_, own_ * 0.3, 1.]);
                    (add(add(p0, b), mul(j, far * 0.3 * x * a.wild.sqrt())), mul(heat(&a.ramp, 0.72 - 0.5 * x), 1.25 * k * (1. - x * 0.85)))
                });
            }
        }
        if a.strike {
            let (p, [t, ..]) = c.at(1.);
            strike(n, p, off_it(t), w, shake, seed ^ 0x57, off, true, &mut out);
        }
        g.lines.push(out);
    }
    g
}

/// A bolt from one place to another, as places along it: parted over and over, not in the middle, each part put aside by less,
/// and now and then by much more than the rest: it goes straight a way and turns sharply.
fn bolt(a: V3, b: V3, rough: f32, seed: u32, times: u32) -> Vec<V3> {
    let mut p = vec![a, b];
    let (x, y) = square(unit(sub(b, a)));
    for step in 0..times {
        let mut next = Vec::with_capacity(p.len() * 2);
        for (i, w) in p.windows(2).enumerate() {
            let u = |k: u32| luck(seed ^ (step << 20), i as u32, k) * 2. - 1.;
            let (at, far) = (0.5 + 0.16 * u(2), len(sub(w[1], w[0])));
            let leap = rough * far * (0.55 + 1.5 * u(3).abs().powi(4)) * (1. + 0.10 * step as f32);
            let (sn, cs) = (TAU * u(0)).sin_cos();
            next.extend([w[0], add(add(mul(w[0], 1. - at), mul(w[1], at)), add(mul(x, cs * leap), mul(y, sn * leap)))]);
        }
        next.push(p[p.len() - 1]);
        p = next;
    }
    p
}

pub fn lightning(n: &Now) -> Glow {
    let a = n.ask;
    let w = a.size / 2.;
    // So many strikes in a loop, each another; one is at its brightest as it comes and flickers out.
    let many = n.times(a.rate);
    let t = n.phase() * many;
    let (which, age) = (t.floor() as u32 % many as u32, t.fract() / many * a.round);
    let seed = hash(a.seed.wrapping_mul(7919) ^ 0xb017 ^ which.wrapping_mul(0x9e37));
    let u = |k: u32| luck(seed, 3, k);
    let beat = |from: f32, k: f32, fast: f32| if age < from { 0. } else { k * (-(age - from) * fast).exp() };
    let lit = beat(0., 1., 9.).max(beat(0.07 + 0.05 * u(0), 0.4 + 0.5 * u(1), 12.)).max(beat(0.17 + 0.08 * u(2), 0.7 * u(3), 14.)).max(beat(0., 0.3, 3.)) * (0.75 + 0.35 * u(4));
    // What it lights is lit hard, and whiter than its own sheath.
    let mut g = Glow { white: 0.45, soft: a.size * 2., ..Glow::default() };
    for k in 0..n.here.len() {
        let here = &n.here[k];
        let mut out = Vec::new();
        let c = Curve::new(&here.at, a.bend * 0.25);
        let rough = 0.17 * a.wild.powf(0.6);
        // Its stem, by way of a few places on the path it was given.
        let legs = here.at.len().saturating_sub(1).clamp(1, 8);
        let mut stem: Vec<V3> = Vec::new();
        for i in 0..legs {
            let q = bolt(c.at(i as f32 / legs as f32).0, c.at((i + 1) as f32 / legs as f32).0, rough, seed ^ i as u32, 7);
            stem.extend(&q[(i > 0) as usize..]);
        }
        let long = c.long;
        let (end, going) = (c.at(1.).0, unit(sub(c.at(1.).0, c.at(0.).0)));
        draw(&mut out, &stem, w, lit, 1., a.ramp, 0., seed);
        // Thinner ones beside it that part from it and come back: it seeks more ways than one.
        for i in 0..(3. * a.many).round() as u32 {
            let u = |k: u32| luck(seed ^ 0x51, i, k);
            let m = stem.len() - 1;
            let (from, far) = (0.75 * u(0) * u(0).sqrt(), 0.18 + 0.5 * u(1));
            let (i0, i1) = ((from * m as f32) as usize, ((from + far).min(1.) * m as f32) as usize);
            let (p0, p1) = (stem[i0], stem[i1]);
            let (x, y) = square(unit(sub(p1, p0)));
            let (sn, cs) = (TAU * u(2)).sin_cos();
            let off = len(sub(p1, p0)) * (0.06 + 0.16 * u(3)) * a.wild.sqrt();
            let by = add(mul(add(p0, p1), 0.5), add(mul(x, cs * off), mul(y, sn * off)));
            let mut way = bolt(p0, by, rough, seed ^ 0x7100 ^ i, 5);
            way.extend_from_slice(&bolt(by, p1, rough, seed ^ 0x7200 ^ i, 5)[1..]);
            draw(&mut out, &way, w * 0.8, lit * (0.35 + 0.65 * u(4)), 0.22 + 0.2 * u(5), a.ramp, 0., seed ^ i);
        }
        // Arms, and arms of arms, that go on the way it goes and die away.
        let mut todo: Vec<(Vec<V3>, f32, f32, u32)> = vec![(stem, 1., long, 0)];
        let mut next = 0;
        while let Some((of, part, long, deep)) = todo.pop() {
            let arms = [(15. * a.many).round(), (4. * a.many).round().min(8.), 1.][deep as usize] as u32;
            for i in 0..arms {
                next += 1;
                let u = |k: u32| luck(seed ^ 0xa2, next, k);
                let s = (i as f32 + 0.15 + 0.7 * u(0)) / arms as f32 * 0.92;
                let j = ((s * (of.len() - 1) as f32) as usize).min(of.len() - 2);
                let ahead = unit(sub(of[(j + 14).min(of.len() - 1)], of[j]));
                let (x, y) = square(ahead);
                let (sn, cs) = (TAU * u(1)).sin_cos();
                let lean = 0.35 + 0.6 * u(2);
                let d = unit(add(ahead, add(mul(x, cs * lean), mul(y, sn * lean))));
                let far = long * (0.04 + 0.42 * u(3).powi(3)) * if deep == 0 { 1. } else { 1.6 };
                // No arm goes on past what the bolt strikes.
                let far = far.min(dot(sub(end, of[j]), going).max(0.) / dot(d, going).max(0.05) * 0.9);
                let arm = bolt(of[j], add(of[j], mul(d, far)), rough * 1.25, seed ^ next.wrapping_mul(0x1f35), 6 - deep);
                let part = part * (0.22 + 0.3 * u(4));
                draw(&mut out, &arm, w * (0.85 - 0.2 * deep as f32), lit, part, a.ramp, 1., seed ^ next);
                if deep < 2 {
                    todo.push((arm, part, far, deep + 1));
                }
            }
        }
        if a.source {
            star(n, here.at[0], w * 1.1, lit, seed ^ 0x3c, &mut out);
        }
        if a.strike {
            let (p, [t, ..]) = c.at(1.);
            strike(n, p, off_it(t), w * 1.7, lit, seed ^ 0x57, n.off(k), false, &mut out);
        }
        g.lines.push(out);
    }
    g
}

/// One bolt: a thread too bright to look at, thin, here thicker and there thinner, in a close sheath of its colour; the air about
/// it lights up faintly along where it goes and not round each of its corners. Thinner and fainter to its end by `fades`.
#[allow(clippy::too_many_arguments)]
fn draw(out: &mut Vec<Line>, p: &[V3], w: f32, lit: f32, part: f32, ramp: [V3; 3], fades: f32, seed: u32) {
    let n = p.len() - 1;
    // How strong it is along it: in stretches, no two alike.
    let own = |i: usize| { let q = i as f32 / 9.; let (a, b) = (luck(seed, q as u32, 91), luck(seed, q as u32 + 1, 91)); 0.55 + 0.75 * (a + (b - a) * step(0., 1., q.fract())) };
    let left = |i: usize| (1. - fades * (i as f32 / n as f32)).max(0.);
    let k = |i: usize| lit * part.powf(0.7) * left(i).powf(0.7) * own(i);
    let thin = |i: usize| w * (0.018 + 0.085 * part) * (0.35 + 0.65 * left(i)) * (0.6 + 0.5 * own(i));
    for i in 0..n {
        let (a, b) = (k(i), k(i + 1));
        out.push(Line { at: [p[i], p[i + 1]], r: [thin(i), thin(i + 1)], c: [mul(ramp[0], 13. * a), mul(ramp[0], 13. * b)], dot: false, hides: 0. });
        out.push(Line { at: [p[i], p[i + 1]], r: [thin(i) * 3.2, thin(i + 1) * 3.2], c: [mul(ramp[1], 1.15 * a), mul(ramp[1], 1.15 * b)], dot: false, hides: 0. });
    }
    // What is wide is drawn along fewer places, each the middle of those round it.
    let near = |i: usize, by: usize| { let (a, b) = (i.saturating_sub(by), (i + by).min(n)); mul(p[a..=b].iter().fold([0.; 3], |s, q| add(s, *q)), 1. / (b - a + 1) as f32) };
    for (by, r, c) in [(4, 0.75, mul(ramp[1], 0.16)), (8, 2.6, mul(ramp[2], 0.15))] {
        for i in (0..n).step_by(by) {
            let j = (i + by).min(n);
            out.push(Line { at: [near(i, by / 2), near(j, by / 2)], r: [w * r * (0.25 + 0.75 * part) * (0.4 + 0.6 * left(i)), w * r * (0.25 + 0.75 * part) * (0.4 + 0.6 * left(j))], c: [mul(c, k(i)), mul(c, k(j))], dot: false, hides: 0. });
        }
    }
}

pub fn stream(n: &Now) -> Glow {
    let a = n.ask;
    let (w, seed, phase) = (a.size / 2., a.seed.wrapping_mul(7919) ^ 0x57e, n.phase());
    let noise = Noise::new(seed, phase, n.times(0.4));
    let mut g = Glow::default();
    for k in 0..n.here.len() {
        let c = Curve::new(&n.here[k].at, a.bend * 0.25);
        let off = n.off(k);
        let mut out = Vec::new();
        let slim = c.long / a.size;
        let wide = |s: f32| (0.35 + 0.65 * step(0., 0.3, s)) * (1. - 0.45 * step(0.7, 1., s));
        let e = |s: f32| ends(s, 0.1, 0.12);
        // Where a thread is that starts out `rho` from its middle, on side `side`, at a place along it.
        let turns = a.twist * (slim / 7.).clamp(0.3, 6.);
        let at = |s: f32, rho: f32, side: f32, own: f32| -> V3 {
            let q = s * slim;
            let sway = noise.push([q * 0.45, rho * 0.8 + side * 0.25, own * 0.6]);
            let (sn, cs) = (side + TAU * turns * s).sin_cos();
            let r = rho * wide(s) * (1. + 0.35 * sway[2] * a.wild);
            let more = 0.32 * a.wild * wide(s);
            c.beside(s, (r * cs + sway[0] * more) * w, (r * sn + sway[1] * more) * w)
        };
        strand(&mut out, |s| w * 0.95 * wide(s), 32, |s| (c.at(s).0, mul(a.ramp[2], 0.24 * e(s))));
        // Its body: soft strands that go over and under each other, hot where it begins.
        for i in 0..5 {
            let u = |k: u32| luck(seed ^ 0xb0d, i, k);
            let (rho, side, own) = (0.12 + 0.24 * u(0), TAU * (i as f32 + 0.6 * u(1)) / 5., u(2));
            let run = |s: f32| step(-0.55, 0.6, noise.at([s * slim * 0.5 - Noise::WRAP as f32 * phase * n.times(0.1), own * 20., 5.]));
            let hot = |s: f32| (-s * 3.2).exp();
            strand(&mut out, |s| w * (0.1 + 0.1 * u(3)) * wide(s), 90, |s| (at(s, rho, side, own), mul(heat(&a.ramp, 0.32 + 0.4 * hot(s) + 0.2 * run(s)), (0.2 + 0.4 * run(s) + 0.5 * hot(s)) * ends(s, 0.02, 0.12))));
            strand(&mut out, |s| w * 0.035 * wide(s), 90, |s| (at(s, rho * 0.8, side, own), mul(heat(&a.ramp, 0.7 + 0.3 * hot(s)), (0.25 + 1.1 * run(s) + 1.6 * hot(s)) * ends(s, 0.02, 0.1))));
        }
        // Threads as long as part of it, that go down it: bright at the head, thin at the tail.
        for i in 0..(150. * a.many).round() as u32 {
            let u = |k: u32| luck(seed, i, k);
            // Sheaves: many keep near a few.
            let sheaf = hash(seed ^ ((i % 13) * 7));
            let (rho, side) = ((0.12 + 0.85 * luck(sheaf, 0, 0) + 0.2 * (u(0) - 0.5)).abs(), TAU * luck(sheaf, 0, 1) + (u(1) - 0.5) * 0.9);
            let rate = n.times(0.28 + 0.4 * u(2));
            let long = 0.16 + 0.4 * u(3);
            let head = ((phase * rate + u(4)).fract() + off / a.round * rate) * (1. + long);
            let (from, to) = ((head - long).clamp(0., 1.), head.clamp(0., 1.));
            let fine = ((slim * long * 7.) as usize).clamp(10, 60);
            let bright = 0.35 + 0.65 * u(5) * u(5);
            let thin = w * (0.008 + 0.022 * u(6).powi(3));
            strand(&mut out, |_| thin, fine, |x| {
                let s = from + (to - from) * x;
                let on = ((s - head + long) / long).clamp(0., 1.);
                let k = if to <= from { 0. } else { on.powf(1.6) * step(0., 0.04, head - s + 0.01) * e(s) * bright };
                (at(s, rho, side, luck(sheaf, 0, 2)), mul(heat(&a.ramp, 0.25 + 0.65 * on * bright), 1.5 * k))
            });
        }
        // Drops and flecks among them.
        for i in 0..(170. * a.sparks).round() as u32 {
            let u = |k: u32| luck(seed ^ 0xd0, i, k);
            let rate = n.times(0.25 + 0.45 * u(0));
            let s = (phase * rate + u(1)).fract() + off / a.round * rate;
            if !(0. ..1.).contains(&s) { none(&mut out, n.here[k].at[0]); continue }
            let (rho, side) = (0.2 + 1.5 * u(2) * u(2), TAU * u(3));
            let p = at(s, rho, side, u(4));
            let q = at((s - 0.006 / slim.max(1.) * 6.).max(0.), rho, side, u(4));
            let k = e(s) * (0.35 + 0.65 * (0.5 + 0.5 * (TAU * (s * 4. + u(5))).sin()));
            spark(&mut out, p, mul(sub(q, p), 1.5 * u(6)), w * (0.012 + 0.04 * u(7).powi(4)), mul(heat(&a.ramp, 0.5 + 0.55 * u(8)), 3. * k));
        }
        // Motes that hang about all of it, and hardly go anywhere.
        for i in 0..(120. * a.sparks).round() as u32 {
            let u = |k: u32| luck(seed ^ 0x40e, i, k);
            let s = u(0).powf(1.3);
            let far = w * (1.2 + 6. * u(1) * u(1) * (1. - 0.5 * s));
            let sway = noise.push([u(2) * 30., u(3) * 30., u(4) * 30.]);
            let p = add(add(c.at(s).0, mul(way(seed ^ 0x40f, i, 0), far)), mul(sway, w * 0.5));
            let k = (0.5 + 0.5 * (TAU * (phase * n.times(0.3 + 0.5 * u(5)) + u(6))).sin()) * (0.25 + 0.75 * u(7) * u(7));
            spark(&mut out, p, [0.; 3], w * (0.012 + 0.03 * u(8).powi(3)), mul(heat(&a.ramp, 0.85), 1.7 * k));
        }
        if a.source {
            star(n, c.at(0.).0, w * 0.9, 1., seed ^ 0x3c, &mut out);
        }
        // Where it falls onto something it spreads out.
        let (p, [t, ..]) = c.at(1.);
        if a.strike && t[2] < -0.35 {
            strike(n, p, off_it(t), w * 0.8, 0.5, seed ^ 0x57, off, true, &mut out);
        }
        g.lines.push(out);
    }
    g
}
