//! Light a body burns with: a mantle of flame that lies on it and licks upward, threads of it that part and fold,
//! and flecks. What it lies on is known by points all over the body.

use super::glow::{heat, Glow, Line, Mist};
use super::noise::{hash, luck, step, Noise};
use super::Now;
use rayon::prelude::*;
use relay_mesh::math::{add, mul, sub, unit, V3};
use std::f32::consts::TAU;

/// How far each place of a box is from what is marked in it, in places (Felzenszwalb and Huttenlocher), squared.
fn apart(mut f: Vec<f32>, n: [usize; 3]) -> Vec<f32> {
    let line = |v: &mut [f32]| {
        let n = v.len();
        let f = v.to_vec();
        let (mut at, mut z) = (vec![0usize; n], vec![0f32; n + 1]);
        let mut k = 0;
        (z[0], z[1]) = (f32::MIN, f32::MAX);
        for q in 1..n {
            loop {
                let p = at[k];
                let s = ((f[q] + (q * q) as f32) - (f[p] + (p * p) as f32)) / (2 * (q - p)) as f32;
                if s <= z[k] && k > 0 { k -= 1; continue }
                if s <= z[k] { at[0] = q; (z[0], z[1]) = (f32::MIN, f32::MAX); break }
                k += 1;
                at[k] = q;
                (z[k], z[k + 1]) = (s, f32::MAX);
                break;
            }
        }
        let mut k = 0;
        for (q, o) in v.iter_mut().enumerate() {
            while z[k + 1] < q as f32 { k += 1 }
            *o = (q as f32 - at[k] as f32).powi(2) + f[at[k]];
        }
    };
    f.par_chunks_mut(n[0]).with_min_len(64).for_each(line);
    for (axis, step) in [(1, n[0]), (2, n[0] * n[1])] {
        let across = f.len() / n[axis];
        let rows: Vec<Vec<f32>> = (0..across).into_par_iter().with_min_len(64).map(|i| {
            let from = if axis == 1 { i % n[0] + i / n[0] * n[0] * n[1] } else { i };
            let mut v: Vec<f32> = (0..n[axis]).map(|k| f[from + k * step]).collect();
            line(&mut v);
            v
        }).collect();
        for (i, v) in rows.iter().enumerate() {
            let from = if axis == 1 { i % n[0] + i / n[0] * n[0] * n[1] } else { i };
            v.iter().enumerate().for_each(|(k, x)| f[from + k * step] = *x);
        }
    }
    f
}

pub fn aura(n: &Now) -> Glow {
    let a = n.ask;
    let body: &[V3] = &n.body;
    if body.is_empty() {
        return Glow::default();
    }
    let (seed, phase) = (a.seed.wrapping_mul(7919) ^ 0xa07a, n.phase());
    let slow = Noise::new(seed, phase, n.times(0.4));
    let fast = Noise::new(seed ^ 0x33, phase, n.times(0.9));
    let (lo, hi) = body.iter().fold(([f32::MAX; 3], [f32::MIN; 3]), |b, p| (std::array::from_fn(|k| b.0[k].min(p[k])), std::array::from_fn(|k| b.1[k].max(p[k]))));
    let (size, rise) = (a.size, a.rise * a.wild.sqrt());
    let wide = size * 1.7;
    let (lo, hi) = (sub(lo, [wide; 3]), add(hi, [wide, wide, wide + size * 4.5 * rise]));
    let all = sub(hi, lo);
    // As fine as a few pixels, and no finer than there is room for.
    let mid = mul(add(lo, hi), 0.5);
    let step_ = (n.pixel(mid) * 2.2).max(size / 14.).max((all[0] * all[1] * all[2] / 5_000_000.).cbrt());
    let m: [usize; 3] = all.map(|x| (x / step_).ceil() as usize + 1);
    let mut near = vec![1e6f32; m[0] * m[1] * m[2]];
    for p in body {
        let i: [usize; 3] = std::array::from_fn(|k| (((p[k] - lo[k]) / step_ - 0.5).round().max(0.) as usize).min(m[k] - 1));
        near[i[0] + m[0] * (i[1] + m[1] * i[2])] = 0.;
    }
    let near = apart(near, m);
    let floor = m[0] * m[1];
    // From each place down to the body: what is above it is nearer than what is beside, for flame goes up.
    let mut far: Vec<f32> = near.iter().map(|d| d.sqrt() * step_).collect();
    let cost = step_ / (1. + 3.4 * rise);
    for z in 1..m[2] {
        let (below, here) = far.split_at_mut(z * floor);
        here[..floor].par_iter_mut().zip(&below[(z - 1) * floor..]).with_min_len(1024).for_each(|(h, b)| *h = h.min(b + cost));
    }
    let scroll = Noise::WRAP as f32 * phase;
    let (one, two) = (n.times(0.22), n.times(0.35));
    let often = 0.34 / size;
    let heats: Vec<f32> = far.par_iter().enumerate().with_min_len(2048).map(|(i, d)| {
        let d = d / size;
        if d > 1.7 { return 0. }
        let q = [i % m[0], i / m[0] % m[1], i / floor];
        let p: V3 = std::array::from_fn(|k| (lo[k] + (q[k] as f32 + 0.5) * step_) * often);
        let bent = slow.push([p[0] * 1.6, p[1] * 1.6, p[2] * 0.8 - scroll * one * 0.5]);
        let v = add(p, mul(bent, 0.35 * a.wild));
        // Tongues: folds of noise drawn out upward that go up.
        let tongue = fast.veins([v[0] * 2.7, v[1] * 2.7, v[2] * 0.95 - scroll * one], 2);
        let cloud = fast.cloudy([v[0] * 3.4, v[1] * 3.4, v[2] * 1.3 - scroll * two * 0.5], 2);
        let reach = 0.4 + 0.95 * step(-0.6, 0.7, cloud) * step(0.2, 0.75, tongue);
        let k = step(reach, reach * 0.12, d);
        (k * (0.22 + 1.1 * tongue.powi(3)) * (0.35 + 0.65 * step(0.05, 0.45, d)) + 0.5 * (-d / 0.12).exp()) * (0.55 + 0.45 * step(-0.5, 0.5, cloud))
    }).collect();
    let mut g = Glow { mists: vec![Mist { lo, step: step_, n: m, heat: heats, ramp: [mul(a.ramp[0], 0.8), a.ramp[1], a.ramp[2]], glow: 0.42 / size }], ..Default::default() };
    // Places on the body to leave from, the same ones whatever its pose.
    let many = body.len() as u32;
    for k in 0..n.here.len() {
        let off = n.off(k);
        let along = (phase + off / a.round) * n.times(0.5);
        let mut out = Vec::new();
        const LONG: usize = 22;
        for i in 0..(34. * a.wisps).round() as u32 {
            let u = |k: u32| luck(seed ^ 0x77, i, k);
            let root = body[(hash(seed ^ i) % many) as usize];
            let high = size * (2.5 + 5.5 * u(0)) * rise.max(0.2);
            for j in 0..5 {
                let v = |k: u32| luck(seed ^ 0x78, i * 8 + j, k);
                let mut p = add(root, mul(sub([v(0), v(1), v(2)], [0.5; 3]), size * 0.5));
                let mut was: Option<(V3, V3)> = None;
                for s in 0..=LONG {
                    let x = s as f32 / LONG as f32;
                    let run = 0.25 + 0.75 * step(-0.2, 1., (TAU * (x * 0.9 - along + u(1) + 0.1 * v(3))).sin());
                    let c = mul(heat(&a.ramp, 0.5 * (1. - x) + 0.15), 0.7 * run * step(0., 0.15, x) * (1. - x).powf(1.3));
                    if let Some((o, oc)) = was { out.push(Line { at: [o, p], r: [size * (0.03 + 0.05 * x); 2], c: [oc, c], dot: false, hides: 0. }) }
                    was = Some((p, c));
                    let q = mul(p, often * 1.6);
                    let sway = slow.push([q[0], q[1], q[2] - scroll * one * 0.5]);
                    p = add(p, mul(unit(add([sway[0] * 1.1 * a.wild, sway[1] * 1.1 * a.wild, 0.], [0., 0., 1.])), high / LONG as f32));
                }
            }
        }
        for i in 0..(220. * a.sparks) as u32 {
            let u = |k: u32| luck(seed ^ 0x79, i, k);
            let rate = n.times(0.35 + 0.5 * u(0));
            let t = phase * rate + u(1);
            let own = t.floor() as u32 % rate as u32;
            let age = t.fract() + off / a.round * rate;
            let root = body[(hash(seed ^ hash(i ^ own << 16)) % many) as usize];
            let q = mul(root, often * 2.);
            let sway = slow.push([q[0], q[1], q[2] + age]);
            let at = |age: f32| add(root, add(mul([sway[0], sway[1], 0.], size * 2. * age), [0., 0., size * (2. + 6. * u(2)) * rise.max(0.3) * age]));
            let k = step(0., 0.12, age) * (1. - age).max(0.).powf(0.8) * (0.4 + 0.6 * (0.5 + 0.5 * (TAU * (4. * age + u(3))).sin()));
            let p = at(age);
            out.push(Line { at: [p, at((age - 0.025).max(0.))], r: [size * (0.018 + 0.05 * u(4).powi(3)); 2], c: [mul(heat(&a.ramp, 0.95), 2.4 * k), mul(heat(&a.ramp, 0.7), k)], dot: true, hides: 0. });
        }
        g.lines.push(out);
    }
    g
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn how_far_apart_is_what_looking_at_all_finds() {
        let n = [13, 9, 11];
        let at: Vec<[usize; 3]> = (0..9u32).map(|i| std::array::from_fn(|k| (luck(1, i, k as u32) * n[k] as f32) as usize)).collect();
        let mut f = vec![1e6f32; n[0] * n[1] * n[2]];
        at.iter().for_each(|p| f[p[0] + n[0] * (p[1] + n[1] * p[2])] = 0.);
        let f = apart(f, n);
        for (i, d) in f.iter().enumerate() {
            let q = [i % n[0], i / n[0] % n[1], i / (n[0] * n[1])];
            let real = at.iter().map(|p| (0..3).map(|k| (p[k] as f32 - q[k] as f32).powi(2)).sum::<f32>()).fold(f32::MAX, f32::min);
            assert_eq!(*d, real, "{q:?}");
        }
    }
}
