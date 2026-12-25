//! Light on a flat place or round one: a ring with what is written in it, that turns; the trail behind what
//! moves; and a shield.

use super::glow::{heat, Ball, Glow, Line, Own, Pass, Told};
use super::noise::{hash, luck, square, step, way, Noise, Skin};
use super::{Facing, Now};
use rayon::prelude::*;
use relay_mesh::math::{add, dot, len, mul, sub, unit, V3};
use std::collections::HashMap;
use std::f32::consts::{PI, TAU};
use std::sync::Arc;

/// The strokes of a sign, from -1 to 1 across and up: a stem, and what branches off or closes on it.
fn rune(seed: u32) -> Vec<[[f32; 2]; 2]> {
    let u = |k: u32| luck(seed, 5, k);
    let pick = |k: u32, n: u32| (u(k) * n as f32) as u32;
    let mut out: Vec<[[f32; 2]; 2]> = Vec::new();
    let x = [-0.6, 0., 0.6][pick(0, 3) as usize];
    out.push([[x, -1.], [x, 1.]]);
    if u(1) < 0.4 {
        let z = if x == 0. { 0.6 } else { -x };
        out.push([[z, -1.], [z, [1., 0.2][pick(2, 2) as usize]]]);
    }
    let side = if x > 0. { -1. } else { 1. };
    for i in 0..1 + pick(3, 3) {
        let y = [-0.8, -0.35, 0.1, 0.55, 1.][pick(4 + i * 3, 5) as usize];
        let (dx, dy) = ([0.6, 1.2][pick(5 + i * 3, 2) as usize] * side, [-0.45, 0., 0.45, 0.9][pick(6 + i * 3, 4) as usize]);
        out.push([[x, y], [(x + dx).clamp(-0.8, 0.8), (y - dy).clamp(-1., 1.)]]);
        if u(20 + i) < 0.35 {
            out.push([[(x + dx).clamp(-0.8, 0.8), (y - dy).clamp(-1., 1.)], [x, (y - 2. * dy).clamp(-1., 1.)]]);
        }
    }
    if u(30) < 0.3 {
        let (cy, r) = ([-0.4, 0.4][pick(31, 2) as usize], 0.42);
        let p = [[0., cy + r], [r, cy], [0., cy - r], [-r, cy]];
        out.extend((0..4).map(|i| [p[i], p[(i + 1) % 4]]));
    }
    out
}

pub fn ring(n: &Now) -> Glow {
    Glow { lines: (0..n.here.len()).map(|k| signs(n, k, false).0).collect(), ..Default::default() }
}

/// A ring as it is at one moment, and how many of its lines come before each of its parts: its hoops, what is written
/// on it, the marks inside, the star, and what stands on it. `still`: as it is drawn, with no light running round it.
pub(super) fn signs(n: &Now, k: usize, still: bool) -> (Vec<Line>, [usize; 5]) {
    let a = n.ask;
    let (r, seed, phase) = (a.size / 2., a.seed.wrapping_mul(7919) ^ 0x71a6, n.phase());
    let noise = Noise::new(seed, phase, n.times(0.5));
    let fast = Noise::new(seed ^ 9, phase, n.times(1.5));
    let mut parts = [0; 5];
    let (mid, off) = (n.here[k].at[0], n.off(k));
    let up = match a.facing { Facing::Way(w) => w, Facing::Eye => n.to_eye(mid) };
    // Its top is up, or away from the front when it lies flat.
    let y0 = if up[2].abs() < 0.9 { [0., 0., 1.] } else { [0., 1., 0.] };
    let y = unit(sub(y0, mul(up, dot(y0, up))));
    let x = relay_mesh::math::cross(y, up);
    let t = phase + off / a.round;
    let put = |rad: f32, ang: f32, high: f32| -> V3 { let (s, c) = ang.sin_cos(); add(mid, add(add(mul(x, c * rad * r), mul(y, s * rad * r)), mul(up, high * r))) };
    // Light runs round it, and some of it always gutters.
    let sweep = |ang: f32, way: f32| { if still { return 1. } let q = (ang / TAU + t * way).rem_euclid(1.); 0.45 + 0.75 * (-(q * 3.2)).exp() + 0.2 * noise.at([ang.cos() * 1.5, ang.sin() * 1.5, way]) * a.wild };
    let mut out = Vec::new();
    let hot = |h: f32, k: f32| mul(heat(&a.ramp, h), k);
    let hoop = |out: &mut Vec<Line>, rad: f32, thin: f32, h: f32, k: f32, way: f32, rough: f32| {
        let n = 128;
        let mut was: Option<(V3, V3)> = None;
        for i in 0..=n {
            let g = TAU * i as f32 / n as f32;
            let jig = if rough > 0. && !still { rough * fast.at([g.cos() * 5., g.sin() * 5., rad * 9.]) } else { 0. };
            let (p, c) = (put(rad + jig, g, 0.), hot(h, k * sweep(g, way)));
            if let Some((o, oc)) = was { out.push(Line { at: [o, p], r: [thin * r; 2], c: [oc, c], dot: false, hides: 0. }) }
            was = Some((p, c));
        }
    };
    let (one, two) = (n.times(0.12), -n.times(0.2));
    // A soft band of light under the whole of it.
    for i in 0..64 {
        let g = |i: i32| TAU * i as f32 / 64.;
        for (rad, wide, k) in [(0.97, 0.075, 0.42), (0.8, 0.16, 0.16)] {
            out.push(Line { at: [put(rad, g(i), 0.), put(rad, g(i + 1), 0.)], r: [wide * r; 2], c: [mul(a.ramp[1], k * sweep(g(i), one)), mul(a.ramp[1], k * sweep(g(i + 1), one))], dot: false, hides: 0. });
        }
    }
    parts[0] = out.len();
    hoop(&mut out, 1., 0.0065, 0.9, 1.5, one, 0.);
    hoop(&mut out, 0.965, 0.0028, 0.7, 1., one, 0.);
    hoop(&mut out, 1.012, 0.003, 0.7, 0.8, two, 0.012 * a.wild);
    let turn = |k: f32| TAU * t * n.times(0.06) * k;
    // What is written between the first ring and the next, a sign after another.
    let inner = 0.8;
    if a.rings > 1 {
        hoop(&mut out, inner, 0.0045, 0.8, 1.2, two, 0.);
        parts[1] = out.len();
        let many = (26. * a.runes).round() as u32;
        for i in 0..many {
            let g0 = TAU * i as f32 / many as f32 + turn(1.);
            let lit = if still { 1. } else { 0.45 + 0.75 * step(-0.1, 0.6, noise.at([i as f32 * 1.7, 3.3, 0.5])) + 0.35 * sweep(g0, one) };
            for s in rune(hash(seed ^ i.wrapping_mul(0x51d7))) {
                // Written with their feet to the middle.
                let p = |q: [f32; 2]| put(0.883 + q[1] * 0.045, g0 - q[0] * (0.034f32).min(1.2 / many as f32) / 0.883, 0.);
                out.push(Line { at: [p(s[0]), p(s[1])], r: [0.0042 * r; 2], c: [hot(0.8, 1.3 * lit); 2], dot: false, hides: 0. });
            }
        }
    }
    parts[2] = out.len();
    parts[1] = if a.rings > 1 { parts[1] } else { parts[2] };
    if a.rings > 2 {
        for (i, rad) in (2..a.rings).map(|i| (i, 0.8 * 0.62f32.powi(i as i32 - 1))) {
            hoop(&mut out, rad, 0.0035, 0.75, 1., if i % 2 == 0 { one } else { two }, 0.);
            // Marks round it, long and short.
            let many = 72 / i;
            for j in 0..many {
                let g = TAU * j as f32 / many as f32 - turn(1.6 / i as f32);
                let high = if j % 6 == 0 { 0.055 } else { 0.022 };
                out.push(Line { at: [put(rad, g, 0.), put(rad + high, g, 0.)], r: [0.0024 * r; 2], c: [hot(0.65, 0.9 * sweep(g, two)); 2], dot: false, hides: 0. });
            }
        }
    }
    parts[3] = out.len();
    // A star, each of its points to one some way on, and a small ring at each.
    if a.points > 2 && a.rings > 1 {
        let (m, rad) = (a.points, inner - 0.012);
        let on = if m < 5 { 1 } else { (m - 1) / 2 };
        let turned = -turn(1.);
        for i in 0..m {
            let g = |i: u32| TAU * i as f32 / m as f32 + turned + PI / 2.;
            let (p, q) = (put(rad, g(i), 0.), put(rad, g(i + on), 0.));
            const FINE: usize = 14;
            for j in 0..FINE {
                let at = |j: usize| add(p, mul(sub(q, p), j as f32 / FINE as f32));
                let lit = |j: usize| if still { 1. } else { 0.55 + 0.6 * step(0.2, 1., (TAU * (j as f32 / FINE as f32 - t * n.times(0.5) + i as f32 * 0.37)).sin()) };
                out.push(Line { at: [at(j), at(j + 1)], r: [0.0038 * r; 2], c: [hot(0.75, 1.05 * lit(j)), hot(0.75, 1.05 * lit(j + 1))], dot: false, hides: 0. });
            }
            let small = 0.055;
            for j in 0..20 {
                let h = |j: i32| { let (s, c) = (TAU * j as f32 / 20.).sin_cos(); add(p, add(mul(x, s * small * r), mul(y, c * small * r))) };
                out.push(Line { at: [h(j), h(j + 1)], r: [0.0036 * r; 2], c: [hot(0.8, 1.2); 2], dot: false, hides: 0. });
            }
            out.push(Line { at: [p; 2], r: [0.019 * r; 2], c: [hot(1., 1.3); 2], dot: true, hides: 0. });
        }
    }
    parts[4] = out.len();
    // A curtain of light that stands on it, and motes that go up in it.
    for i in 0..96 {
        let u = |k: u32| luck(seed ^ 0xc7, i, k);
        let g = TAU * (i as f32 + u(0)) / 96. + turn(1.);
        let high = (0.1 + 0.34 * step(-0.4, 0.8, fast.at([g.cos() * 2.4, g.sin() * 2.4, t * 0.])) * (0.4 + 0.6 * u(1))) * a.wild.sqrt();
        let c = mul(a.ramp[1], 0.2 * (0.5 + 0.5 * u(2)) * sweep(g, one));
        for (h0, h1, k0, k1) in [(0., 0.35, 1., 0.6), (0.35, 1., 0.6, 0.)] {
            out.push(Line { at: [put(0.99, g, h0 * high), put(0.99, g, h1 * high)], r: [0.02 * r, 0.028 * r], c: [mul(c, k0), mul(c, k1)], dot: false, hides: 0. });
        }
    }
    for i in 0..(130. * a.sparks) as u32 {
        let u = |k: u32| luck(seed ^ 0xe0, i, k);
        let rate = n.times(0.25 + 0.45 * u(0));
        let age = (phase * rate + u(1)).fract() + off / a.round * rate;
        let g = TAU * u(2) + turn(1.) + 0.5 * age;
        let rad = if i % 4 == 0 { 0.95 * u(3).sqrt() } else { 0.9 + 0.12 * u(3) };
        let k = step(0., 0.1, age) * step(1., 0.4, age) * (0.4 + 0.6 * (0.5 + 0.5 * (TAU * (age * 5. + u(5))).sin()));
        let p = put(rad + 0.05 * fast.at([i as f32, age * 3., 0.]), g, (0.12 + 0.75 * u(4)) * age);
        out.push(Line { at: [p, add(p, mul(up, 0.012 * r * u(7)))], r: [r * (0.0025 + 0.007 * u(6).powi(3)); 2], c: [hot(0.9, 2.4 * k), hot(0.7, 1.4 * k)], dot: true, hides: 0. });
    }
    (out, parts)
}

/// What is left hanging behind something that moves: a sheet of fine threads from its near end to its far one,
/// brightest at the edge and where it has only just been.
pub fn trail(n: &Now) -> Glow {
    let a = n.ask;
    let seed = a.seed.wrapping_mul(7919) ^ 0x7a11;
    let mut g = Glow::default();
    for h in &n.here {
        let mut out = Vec::new();
        let (near, far): (Vec<V3>, Vec<V3>) = h.past.iter().map(|p| (p[0], p[p.len() - 1])).unzip();
        // How far its far end went: what stands still leaves nothing.
        let gone: f32 = far.windows(2).map(|w| len(sub(w[1], w[0]))).sum();
        let blade = len(sub(near[0], far[0])).max(1e-3);
        let there = step(0.02, 0.25, gone / blade);
        const FINE: usize = 72;
        let threads = (56. * a.many).round().max(8.) as usize;
        // Its two ends by time, not by length: they go at different speeds.
        let at = |p: &[V3], x: f32| { let t = x * (p.len() - 1) as f32; let i = (t as usize).min(p.len() - 2); let f = t - i as f32; let g = |k: isize| p[(i as isize + k).clamp(0, p.len() as isize - 1) as usize]; let (a, b, c, d) = (g(-1), g(0), g(1), g(2)); let (f2, f3) = (f * f, f * f * f); std::array::from_fn::<f32, 3, _>(|k| 0.5 * (2. * b[k] + (c[k] - a[k]) * f + (2. * a[k] - 5. * b[k] + 4. * c[k] - d[k]) * f2 + (3. * (b[k] - c[k]) + d[k] - a[k]) * f3)) };
        let size = a.size;
        // It is the cut that shines: the wind-up before it, slow or the other way, does not.
        let pace: Vec<f32> = (0..=FINE).map(|i| { let x = i as f32 / FINE as f32; len(sub(at(&far, (x + 0.02).min(1.)), at(&far, (x - 0.02).max(0.)))) }).collect();
        let top = pace.iter().take(FINE / 2).fold(1e-6f32, |m, p| m.max(*p));
        let mut cut = 1f32;
        let cut: Vec<f32> = pace.iter().enumerate().map(|(i, p)| { if i > 3 { cut = cut.min(step(0.12, 0.55, p / top)); } cut }).collect();
        // Its threads run out before the cut began, or they would all end on one line.
        let end = (cut.iter().rposition(|c| *c > 0.5).unwrap_or(FINE) as f32 / FINE as f32).max(0.15);
        for j in 0..threads {
            let u = |k: u32| luck(seed, j as u32, k);
            let v = (j as f32 + 0.5) / threads as f32;
            // Threads of a stroke of paint: each as long and as bright as it happens to be.
            let long = end * (0.35 + 0.65 * (0.75 * u(0)).max(v * v));
            let bright = (0.12 + 0.88 * u(1).powi(3)) * (0.1 + 0.9 * v.powf(1.7));
            let wide = blade * size / threads as f32 * (0.55 + 0.9 * u(2));
            let mut was: Option<(V3, V3)> = None;
            for (i, cut) in cut.iter().enumerate() {
                let x = i as f32 / FINE as f32;
                let (p, q) = (at(&near, x), at(&far, x));
                // It curls in on itself a little as it ages.
                let w = 1. - (1. - v) * size.min(1.) - 0.06 * x * x * u(3) * a.wild;
                let place = add(p, mul(sub(q, p), w));
                let k = 0.75 * cut * there * bright * (1. - x / long).max(0.).powf(1.5) * (0.75 + 0.25 * (TAU * (x * 3. * (1. + u(4)) + u(5))).sin());
                let c = mul(heat(&a.ramp, 0.95 * (1. - x / long).max(0.) * (0.45 + 0.55 * v) + 0.1), 1.05 * k);
                if let Some((o, oc)) = was { out.push(Line { at: [o, place], r: [wide; 2], c: [oc, c], dot: false, hides: 0. }) }
                was = Some((place, c));
            }
        }
        // The edge it was drawn with, and the blade's own.
        let mut was: Option<(V3, V3)> = None;
        for (i, cut) in cut.iter().enumerate() {
            let x = i as f32 / FINE as f32;
            let (p, c) = (at(&far, x), mul(a.ramp[0], 5.5 * cut * there * (1. - x / end).max(0.).powf(1.8)));
            if let Some((o, oc)) = was {
                out.push(Line { at: [o, p], r: [blade * 0.0045 * (1.3 - x); 2], c: [oc, c], dot: false, hides: 0. });
                out.push(Line { at: [o, p], r: [blade * 0.03; 2], c: [mul(a.ramp[1], 0.16 * lum(oc)), mul(a.ramp[1], 0.16 * lum(c))], dot: false, hides: 0. });
            }
            was = Some((p, c));
        }
        out.push(Line { at: [near[0], far[0]], r: [blade * 0.03; 2], c: [mul(a.ramp[1], 0.35 * there), mul(a.ramp[1], 0.9 * there)], dot: false, hides: 0. });
        for i in 0..(70. * a.sparks) as u32 {
            let u = |k: u32| luck(seed ^ 0x5b, i, k);
            let x = u(0).powf(1.4) * end;
            let (p, q) = (at(&near, x), at(&far, x));
            let v = 1. - 0.5 * u(1) * u(1);
            let on = sub(at(&far, (x - 0.02).max(0.)), at(&far, (x + 0.02).min(1.)));
            let p = add(add(p, mul(sub(q, p), v)), mul(way(seed, i, 2), blade * 0.12 * x * u(5)));
            let k = cut[(x * FINE as f32) as usize] * there * (1. - x / end).max(0.).powf(1.2) * u(6);
            out.push(Line { at: [p, sub(p, mul(on, 0.5 * u(7)))], r: [blade * (0.002 + 0.004 * u(8)); 2], c: [mul(heat(&a.ramp, 0.9), 2.4 * k), mul(heat(&a.ramp, 0.6), k)], dot: true, hides: 0. });
        }
        g.lines.push(out);
    }
    g
}

fn lum(c: V3) -> f32 {
    c[0].max(c[1]).max(c[2])
}

/// Points all over a ball, each with six beside it but twelve: what is nearest each is a six-sided cell.
fn cells(times: u32) -> Vec<V3> {
    let g = (1. + 5f32.sqrt()) / 2.;
    let mut p: Vec<V3> = [[-1., g, 0.], [1., g, 0.], [-1., -g, 0.], [1., -g, 0.], [0., -1., g], [0., 1., g], [0., -1., -g], [0., 1., -g], [g, 0., -1.], [g, 0., 1.], [-g, 0., -1.], [-g, 0., 1.]].into_iter().map(unit).collect();
    let mut f: Vec<[usize; 3]> = vec![[0, 11, 5], [0, 5, 1], [0, 1, 7], [0, 7, 10], [0, 10, 11], [1, 5, 9], [5, 11, 4], [11, 10, 2], [10, 7, 6], [7, 1, 8], [3, 9, 4], [3, 4, 2], [3, 2, 6], [3, 6, 8], [3, 8, 9], [4, 9, 5], [2, 4, 11], [6, 2, 10], [8, 6, 7], [9, 8, 1]];
    // Each side of a face cut in so many, its points pushed out onto the ball.
    let mut seen: HashMap<[i32; 3], usize> = HashMap::new();
    let (old, faces) = (std::mem::take(&mut p), std::mem::take(&mut f));
    for t in faces {
        let [a, b, c] = t.map(|i| old[i]);
        for i in 0..=times {
            for j in 0..=times - i {
                let k = times - i - j;
                let q = unit(add(add(mul(a, i as f32), mul(b, j as f32)), mul(c, k as f32)));
                let key = q.map(|x| (x * 4096.).round() as i32);
                let next = p.len();
                if *seen.entry(key).or_insert(next) == next { p.push(q) }
            }
        }
    }
    p
}

/// The cells of a ball, looked for by which box of a grid they are in.
pub(super) struct Cells {
    pub times: u32,
    wide: f32,
    points: Vec<V3>,
    grid: HashMap<[i32; 3], Vec<u32>>,
    /// The nearest three of each place of a square folded round the ball, `NEAR` a side.
    near: Vec<[u32; 3]>,
}

/// So many places a side that no three cells meet between four of them that none of the four knows.
const NEAR: usize = 320;

impl Cells {
    pub fn new(many: f32) -> Cells {
        let times = ((9. * many).round() as u32).min(24);
        let mut c = Cells { times, wide: 1.25 / times.max(1) as f32, points: if times > 0 { cells(times) } else { Vec::new() }, grid: HashMap::new(), near: Vec::new() };
        for i in 0..c.points.len() {
            c.grid.entry(c.key(c.points[i])).or_default().push(i as u32);
        }
        if times > 0 {
            c.near = (0..NEAR * NEAR).into_par_iter().with_min_len(256).map(|i| c.nearest(Skin::way(NEAR, i))).collect();
        }
        c
    }

    fn nearest(&self, q: V3) -> [u32; 3] {
        let (k, mut best) = (self.key(q), [(-2f32, 0u32); 3]);
        for d in 0..27 {
            for i in self.grid.get(&[k[0] + d % 3 - 1, k[1] + d / 3 % 3 - 1, k[2] + d / 9 - 1]).into_iter().flatten() {
                let c = dot(q, self.points[*i as usize]);
                if let Some(at) = best.iter().position(|b| c > b.0) {
                    best[at..].rotate_right(1);
                    best[at] = (c, *i);
                }
            }
        }
        best.map(|b| b.1)
    }

    fn key(&self, q: V3) -> [i32; 3] {
        q.map(|x| (x / self.wide).floor() as i32)
    }

    /// How far off the wall between two cells is, in the size of a cell, and which cell it is.
    pub fn at(&self, q: V3) -> (f32, u32) {
        let (mut best, mut next, mut who) = (-2f32, -2f32, 0u32);
        if self.times > 0 {
            let ([i, j], _) = Skin::place(NEAR, q);
            for k in [0, 1, NEAR, NEAR + 1] {
                for i in self.near[i + NEAR * j + k] {
                    let c = dot(q, self.points[i as usize]);
                    if c > best { (next, best, who) = (best, c, i) } else if c > next && i != who { next = c }
                }
            }
        }
        ((next.clamp(-1., 1.).acos() - best.clamp(-1., 1.).acos()) * self.times.max(1) as f32 * 0.9, who)
    }
}

/// A ball of cells round a place: hardly there where one looks through it, bright at its rim, where it stands on
/// something, and where something has just struck it.
pub fn shield(n: &Now) -> Glow {
    let a = n.ask;
    let (r, seed, phase) = (a.size / 2., a.seed.wrapping_mul(7919) ^ 0x5d1e, n.phase());
    let at = n.mid().at[0];
    let ramp = a.ramp;
    let px = n.pixel(at) / r;
    let slow = Arc::new(Noise::new(seed, phase, n.times(0.4)));
    let rise = Noise::WRAP as f32 * phase * n.times(0.05);
    let cells = Cells::new(a.cells);
    let times = cells.times;
    // What strikes it: rings that go out from a place and die.
    let hits: Vec<(V3, f32)> = (0..a.rings).map(|i| {
        let t = phase * n.times(0.45) + luck(seed, i, 0);
        let own = seed ^ (t.floor() as u32 % n.times(0.45) as u32) << 5;
        let d = way(own, i, 1);
        // On the side one sees, but off to one side of what stands in it and not before its face.
        let to = n.to_eye(at);
        let over = sub(d, mul(to, dot(d, to)));
        let aside = unit(add([over[0], over[1], over[2] * 0.45], mul(n.eye.right, 0.5 * (luck(own, i, 7) * 2. - 1.).signum())));
        (unit(add(mul(to, 0.62), mul(aside, 0.85))), t.fract())
    }).collect();
    let thin = 0.05f32.max(px * times as f32 * 0.55);
    // Some cells light up by themselves.
    let own: Vec<f32> = (0..cells.points.len()).map(|i| step(0.45, 0.8, slow.at([i as f32 * 0.731, i as f32 * 0.417, 2.]))).collect();
    // What has no edge is read off a table; the walls between the cells are worked out where they are looked at, sharp from anywhere.
    let skin = Arc::new(Skin::of(0.5 / px, |q| {
        let cloud = slow.cloudy([q[0] * 1.7, q[1] * 1.7, q[2] * 1.7 - rise], 3);
        let (mut hit, mut hurt) = (0f32, 0f32);
        // Slow bands that go round it and up.
        let flow = slow.cloudy([q[0] * 0.9 + 5.1, q[1] * 0.9, q[2] * 2.1 - rise * 2.], 2);
        for (h, age) in &hits {
            let far = dot(q, *h).clamp(-1., 1.).acos();
            let front = 0.12 + 1.5 * age.powf(0.7);
            let k = (1. - age).powi(2);
            hurt += (1. - age).powi(2) * (-(far / (0.22 + 0.34 * age.sqrt())).powi(2)).exp();
            hit += k * ((-((far - front) / 0.06).powi(2)).exp() + 0.45 * (-((far - front * 0.8) / 0.12).powi(2)).exp() + 1.3 * (-far * far / 0.02 / (0.3 + age)).exp() * (1. - age) * (1. - age));
        }
        [cloud, hit, flow, hurt.min(1.)]
    }));
    let told = (times > 0).then(|| Arc::new(Told { side: NEAR, near: cells.near.clone(), cells: cells.points.iter().zip(&own).map(|(p, o)| [p[0], p[1], p[2], *o]).collect() }));
    // Of what an orb has its `wild` is how wide a wall is, its `rims` how many cells there are along a side.
    let made_of = Own { shield: true, ramp, px, wild: thin, rise: 0., rims: times, by: 1., skins: vec![skin.clone()], noises: Vec::new(), fire: None, cells: told, licks: [0.; 2], bed: false };
    // All but clear where one looks straight through it: its pattern is seen at its rim and where it is struck.
    let paint = move |p: &Pass| -> [f32; 4] {
        let mut out = [0f32; 3];
        let put = |out: &mut V3, c: V3, k: f32| (0..3).for_each(|i| out[i] += c[i] * k);
        if let Some(ts) = p.through(1.) {
            let cos = (1. - p.off * p.off).max(0.).sqrt();
            let rim = (1. - cos).powi(3);
            for (back, t) in ts.into_iter().enumerate() {
                // It thins out before what it goes into, so that it ends nowhere in a line.
                let on = p.shows(t, 0.004) * [1., 0.4][back];
                if on <= 0. { continue }
                let deep = if p.far < 1e20 { p.far - t } else { 4. };
                let ends = 0.2 + 0.8 * step(0., 0.16, deep);
                let q = p.at(t);
                let [cloud, hit, flow, struck] = skin.at(q);
                let (line, cell) = if times > 0 {
                    let (edge, who) = cells.at(q);
                    ((-(edge / thin).powi(2)).exp() * 0.05 / thin + 0.2 * (-(edge / 0.2).powi(2)).exp(), own[who as usize])
                } else { (0., 0.) };
                let (c, flow) = (step(-0.7, 0.9, cloud), step(0.05, 0.6, flow));
                // How much of its pattern is seen here.
                // It clears where one looks straight in, and before what stands in it: a face is seen, not a net over it.
                let clear = step(0.08, 0.34, 1. - cos) * if back == 0 { 0.3 + 0.7 * step(0.95, 1.7, deep) } else { 1. };
                let hit = hit * (0.06 + 0.94 * clear);
                let show = (step(0.35, 0.95, 1. - cos) * (0.3 + 0.7 * c) + struck * struck * clear * (0.3 + 0.7 * c)).min(1.2) * ends;
                // Light streams up and round in it, seen the more the more slantwise one looks.
                let stream = step(0.16, 0.75, 1. - cos) * flow * (0.25 + 0.75 * c) * ends;
                let along = (1. / cos.max(0.22)).min(2.5);
                put(&mut out, ramp[2], on * stream * 0.30);
                put(&mut out, ramp[1], on * (0.002 + 0.07 * stream + (0.03 + 0.1 * cell) * show * (0.3 + c)) * along);
                put(&mut out, heat(&ramp, 0.55), on * line * show * (0.55 + 0.7 * rim + 0.35 * cell));
                put(&mut out, heat(&ramp, 0.5), on * rim * ends * (0.2 + 0.75 * c * c));
                put(&mut out, heat(&ramp, 0.8), on * hit * (0.2 + 1.3 * line));
                // Where it goes into what stands there it is brighter, in shreds.
                if deep < 3. {
                    put(&mut out, heat(&ramp, 0.7), [1., 0.4][back] * (1.3 * (-(deep / 0.014).powi(2)).exp() * c * c + 0.26 * (-(deep / 0.07).powi(2)).exp() * (0.2 + c * flow)));
                }
            }
            // Its edge, there more and there less.
            if p.near > 0. && p.far > p.near && p.off > 0.9 {
                let wide = 0.0035f32.max(px * 0.6);
                let c = step(-0.6, 0.7, skin.at(p.at(p.near))[0]);
                put(&mut out, heat(&ramp, 0.75), 0.8 * c * c * (-((p.off - 0.998) / wide).powi(2)).exp() * 0.0035 / wide);
            }
        }
        if p.near > 0. && p.far > p.near && (p.off - 1.).abs() < 0.1 {
            put(&mut out, ramp[1], 0.12 * (-(p.off - 0.998).abs() / 0.02).exp());
        }
        [out[0], out[1], out[2], 0.]
    };
    let mut g = Glow { balls: vec![Ball { at, speed: n.speed(0), r, reach: 1.1, paint: Arc::new(paint), own: Some(made_of), glows: vec![], smoky: false }], ..Default::default() };
    for k in 0..n.here.len() {
        let (mid, off) = (n.here[k].at[0], n.off(k));
        let mut lines = Vec::new();
        for i in 0..(110. * a.sparks) as u32 {
            let u = |k: u32| luck(seed ^ 0x8a, i, k);
            let rate = n.times(0.2 + 0.3 * u(0));
            let age = (phase * rate + u(1)).fract() + off / a.round * rate;
            let d = way(seed, i, 2);
            let (s, _) = square(d);
            let p = add(mid, mul(add(mul(unit(add(d, mul(s, 0.5 * age))), 1.01 + 0.06 * age * u(6)), [0., 0., 0.12 * age]), r));
            let k = step(0., 0.15, age) * step(1., 0.5, age);
            lines.push(Line { at: [p; 2], r: [r * (0.0015 + 0.003 * u(5).powi(2)); 2], c: [mul(heat(&a.ramp, 0.85), 1.8 * k); 2], dot: true, hides: 0. });
        }
        g.lines.push(lines);
    }
    g
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn the_wall_between_two_cells_is_where_it_is() {
        for many in [0.3, 1., 2.6] {
            let c = Cells::new(many);
            for i in 0..3000 {
                let q = way(5, i, 0);
                let mut all: Vec<f32> = c.points.iter().map(|p| dot(q, *p)).collect();
                all.sort_by(|a, b| b.total_cmp(a));
                let is = (all[1].clamp(-1., 1.).acos() - all[0].clamp(-1., 1.).acos()) * c.times as f32 * 0.9;
                let (edge, who) = c.at(q);
                // In the middle of a cell it does not matter which of the six round it is nearest.
                assert!((edge - is).abs() < 1e-3 || edge > 0.7 && is > 0.7, "{many} {q:?}: {edge}, and it is {is}");
                assert!((dot(q, c.points[who as usize]) - all[0]).abs() < 1e-6, "{many} {q:?}: {edge}, and it is {is}");
            }
        }
    }
}
