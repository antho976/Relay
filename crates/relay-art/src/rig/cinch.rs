//! Cloth under a belt. A garment falls with nothing round it, and a belt laid round it as it hangs is a hoop: it stands off the
//! waist by all the cloth there is to spare. So where one is worn the cloth is drawn in to the waist first. What was to spare there
//! lies in small gathers that open out over and under the belt, and above it the cloth hangs over it a little.

use super::press::Layer;
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{add, cross, dot, mul, sub, V3};

/// How far over a belt and under it the cloth goes from drawn in to as it hangs, metres on a grown body.
const OVER: f32 = 0.060;
const BELOW: f32 = 0.050;
/// So far it hangs down over the belt at most.
const SAG: f32 = 0.0035;
/// Gathers are about so far apart, no nearer than so many points of the cloth, and stand off by so much at most.
const APART: f32 = 0.034;
const POINTS: f32 = 3.5;
const HIGH: f32 = 0.0045;
/// The folds a gown's skirt is gathered in: how deep, and how far down they are gone.
const PLEAT: f32 = 0.014;
const SKIRT: f32 = 0.55;
/// What stands off the waist by more than this hangs beside it and is not under the belt.
const FAR: f32 = 0.11;

/// The sheet `l` drawn in by a belt `w` wide whose middle is at `at`, on what is under it; `size` is how large the body is beside a
/// grown one, `room` what lies between the two. Whether any of it went.
///
/// `gown`: it is a dress, whose skirt is sewn to its waist in gathers that go on down it as folds.
pub fn drawn(l: &mut Layer, skin: &Bvh, at: V3, w: f32, size: f32, room: f32, gown: bool) -> bool {
    let room = room + l.thick / 2. + 0.002;
    let ease = |x: f32| { let x = x.clamp(0., 1.); x * x * (3. - 2. * x) };
    // How far out the body is that way at that height: from its middle, the first of it that faces out.
    let body = |way: V3, z: f32| -> Option<f32> {
        let (mut o, mut gone) = ([at[0], at[1], z], 0.);
        for _ in 0..6 {
            let h = skin.ray(o, way, 0.45 * size)?;
            let [a, b, c] = skin.triangles()[h.tri as usize];
            gone += h.t;
            if dot(cross(sub(b, a), sub(c, a)), way) > 0. { return Some(gone) }
            gone += 1e-4;
            o = add([at[0], at[1], z], mul(way, gone));
        }
        None
    };
    // Leather does not go into the hollows of a waist: straight from what stands out to the next.
    const N: usize = 72;
    let dir = |i: usize| { let (s, c) = (i as f32 / N as f32 * std::f32::consts::TAU).sin_cos(); [s, c, 0.] };
    let own: Vec<Option<f32>> = (0..N).map(|i| [-0.4, 0., 0.4].iter().filter_map(|k| body(dir(i), at[2] + k * w)).max_by(f32::total_cmp)).collect();
    if own.iter().filter(|r| r.is_some()).count() * 10 < N * 9 { return false }
    let own: Vec<V3> = own.iter().enumerate().filter_map(|(i, r)| r.map(|r| mul(dir(i), r))).collect();
    let taut: Vec<f32> = (0..N).map(|i| {
        let d = dir(i);
        // The far side of the hull that way: where the line from the middle leaves it.
        let mut out = 0f32;
        for (a, p) in own.iter().enumerate() { for q in &own[a..] {
            let side = |v: V3| v[0] * d[1] - v[1] * d[0];
            let (x, y) = (side(*p), side(*q));
            if x * y > 0. { continue }
            let t = if (x - y).abs() < 1e-9 { 0. } else { x / (x - y) };
            out = out.max(dot(add(mul(*p, 1. - t), mul(*q, t)), d));
        } }
        out + room
    }).collect();
    let round = |v: &[f32], turn: f32| { let x = turn.rem_euclid(1.) * N as f32; let i = x as usize; let k = x - i as f32; v[i % N] * (1. - k) + v[(i + 1) % N] * k };
    // How long the cloth's sides are there: no gather is finer than it can show.
    let (mut long, mut n) = (0f32, 0f32);
    for t in &l.tris { let [a, b] = [t[0], t[1]].map(|v| l.at[v as usize]); if (a[2] - at[2]).abs() < 0.08 * size && !l.arm[t[0] as usize] { let d = sub(a, b); long += dot(d, d).sqrt(); n += 1. } }
    if n < 8. { return false }
    let apart = (APART * size).max(long / n * POINTS);
    let mean = taut.iter().sum::<f32>() / N as f32;
    let folds = (std::f32::consts::TAU * mean / apart).round().max(6.);
    let mut any = false;
    for (v, p) in l.at.iter_mut().enumerate() {
        if l.arm[v] { continue }
        let up = p[2] - at[2];
        let far = (up.abs() - w / 2. - 0.003 * size).max(0.) / if up > 0. { OVER * size } else { BELOW * size };
        let down = if gown && up < 0. { -up - w / 2. } else { 0. };
        if far >= 1. && !(down > 0. && down < SKIRT * size) { continue }
        let flat = [p[0] - at[0], p[1] - at[1], 0.];
        let r = dot(flat, flat).sqrt();
        if r < 0.02 * size { continue }
        let way = mul(flat, 1. / r);
        let turn = way[0].atan2(way[1]) / std::f32::consts::TAU;
        let ring = round(&taut, turn);
        let to = if far > 0. { body(way, p[2]).map_or(ring, |b| ring.max(b + room)) } else { ring };
        let spare = r - to;
        if spare <= 0. || spare > FAR * size && down <= 0. { continue }
        let k = if spare > FAR * size { 0. } else { 1. - ease(far) };
        // Gathers, none two alike: as deep as what is to spare takes up.
        let a = turn * std::f32::consts::TAU;
        let wave = (a * folds + 1.9 * (a * 3. + 0.7).sin() + 0.8 * (a * 7. + 2.1).sin()).sin();
        let deep = (apart / std::f32::consts::PI * (spare / ring).sqrt()).min(HIGH * size) * (0.75 + 0.25 * (a * 5. + 1.3).sin());
        let show = ease(far / 0.22) * (1. - ease((far - 0.25) / 0.75));
        // In a skirt each is a round fold with a narrow hollow beside it, and some go further down than others.
        let hem = SKIRT * size * (0.72 + 0.28 * (a * 4. + 0.4).sin());
        let skirt = if down > 0. { PLEAT * size * ease(down / (0.05 * size)) * (1. - ease(down / hem)) * (1. - 1.6 * ((1. - wave) / 2.).powi(3)) } else { 0. };
        let now = (r + (to - r) * k + if down > 0. { skirt } else { deep * show * wave }).max(to);
        *p = [at[0] + way[0] * now, at[1] + way[1] * now, p[2] - if up > 0. { SAG * size * show * (spare / (0.012 * size)).min(1.) } else { 0. }];
        any = true;
    }
    any
}

#[cfg(test)]
mod tests {
    use super::*;

    fn tube(r: f32, z: std::ops::Range<i32>) -> Layer {
        let n = 90u32;
        let at: Vec<V3> = z.clone().flat_map(|z| (0..n).map(move |i| { let (s, c) = (i as f32 / n as f32 * std::f32::consts::TAU).sin_cos(); [r * c, r * s, z as f32 * 0.01] })).collect();
        let tris = (0..z.len() as u32 - 1).flat_map(|k| (0..n).flat_map(move |i| { let (a, b) = (k * n + i, k * n + (i + 1) % n); [[a, b, b + n], [a, b + n, a + n]] })).collect();
        Layer { arm: vec![false; at.len()], at, tris, thick: 0.001, from: f32::MIN }
    }

    /// Under the belt it lies on the waist all round, a hand's breadth off it hangs as it did, and nowhere is it in the body.
    #[test]
    fn a_belt_draws_in_what_is_under_it() {
        let skin = tube(0.13, 0..60);
        let skin = Bvh::new(skin.tris.iter().map(|t| t.map(|v| skin.at[v as usize])).collect());
        let mut l = tube(0.16, 5..55);
        assert!(drawn(&mut l, &skin, [0., 0., 0.3], 0.05, 1., 0.003, false));
        for (p, was) in l.at.iter().zip(&tube(0.16, 5..55).at) {
            let r = p[0].hypot(p[1]);
            let far = (was[2] - 0.3).abs();
            if far < 0.024 { assert!((0.133..0.139).contains(&r), "{r} at {}", p[2]) }
            if far > 0.09 { assert_eq!(p, was) }
            assert!(r > 0.133, "{r}");
        }
    }
}
