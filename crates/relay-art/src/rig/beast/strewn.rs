//! Places strewn evenly over a skin, each its own size from the next: the roots of locks of hair and
//! the middles of scales. What is drawn from them runs over the seams of a texture and is the same
//! at any size of picture.

use relay_mesh::math::{add, cross, dot, len, mul, sub, unit, V3};
use std::collections::HashMap;

#[derive(Debug, Clone, Copy)]
pub struct Spot {
    pub at: V3,
    pub n: V3,
    pub way: V3,
    pub size: f32,
    /// A number of its own, 0 to 1.
    pub own: f32,
}

pub struct Strewn {
    pub spots: Vec<Spot>,
    cells: HashMap<[i32; 3], Vec<u32>>,
    cell: f32,
}

fn mix(mut h: u32) -> u32 {
    h = (h ^ (h >> 16)).wrapping_mul(0x7feb_352d);
    h = (h ^ (h >> 15)).wrapping_mul(0x846c_a68b);
    h ^ (h >> 16)
}

fn die(a: u32, b: u32, seed: u32) -> f32 {
    (mix(mix(a.wrapping_mul(0x9e37_79b9) ^ seed).wrapping_add(b.wrapping_mul(0x85eb_ca6b))) >> 8) as f32 / (1 << 24) as f32
}

/// So many tries at most, whatever sizes are asked for: a pattern of a million scales is none.
const MOST: f32 = 600_000.;

impl Strewn {
    /// Over these triangles, those of `on` alone: `like` says how large one at a place is and which way it lies.
    /// Each is found from as far off as `reach` of its sizes.
    pub fn over(at: &[V3], tris: &[[u32; 3]], on: &dyn Fn(usize) -> bool, like: &(dyn Fn(V3, V3) -> (f32, V3) + Sync), reach: f32, seed: u32) -> Strewn {
        use rayon::prelude::*;
        let of: Vec<(u32, [V3; 3], V3, f32)> = tris.iter().enumerate().filter(|(t, _)| on(*t)).map(|(t, v)| {
            let c = v.map(|v| at[v as usize]);
            let n = cross(sub(c[1], c[0]), sub(c[2], c[0]));
            (t as u32, c, unit(n), len(n) / 2.)
        }).collect();
        let sizes: Vec<f32> = of.par_iter().map(|(_, c, n, _)| like(mul(add(add(c[0], c[1]), c[2]), 1. / 3.), *n).0).collect();
        let most = sizes.iter().fold(1e-6f32, |a, b| a.max(*b));
        let all: f32 = of.iter().zip(&sizes).map(|(t, s)| t.3 / (s * s)).sum::<f32>() * PASSES as f32;
        let fewer = (MOST / all.max(1.)).min(1.);
        // Thrown one after another, and only what lands clear of the others stays.
        const PASSES: u32 = 7;
        let thrown: Vec<Vec<Spot>> = (0..PASSES).map(|pass| of.par_iter().zip(&sizes).flat_map_iter(|((t, c, n, area), s)| {
            let want = area / (s * s) * fewer;
            let many = want as u32 + u32::from(die(*t, pass * 977 + 1, seed) < want.fract());
            (0..many).map(move |k| {
                let d = |j: u32| die(*t, (pass * 4096 + k) * 5 + j, seed.wrapping_add(77));
                let (u, v) = (d(0).sqrt(), d(1));
                let p = add(mul(c[0], 1. - u), add(mul(c[1], u * (1. - v)), mul(c[2], u * v)));
                let (size, way) = like(p, *n);
                Spot { at: p, n: *n, way, size, own: d(2) }
            }).collect::<Vec<_>>()
        }).collect()).collect();
        let mut s = Strewn { spots: Vec::new(), cells: HashMap::new(), cell: most * reach };
        for x in thrown.into_iter().flatten() {
            let mut clear = true;
            s.near(x.at, |o| clear &= len(sub(o.at, x.at)) > 0.80 * x.size.min(o.size) || dot(o.n, x.n) < 0.);
            if clear {
                let c = s.key(x.at);
                s.cells.entry(c).or_default().push(s.spots.len() as u32);
                s.spots.push(x);
            }
        }
        s
    }

    fn key(&self, p: V3) -> [i32; 3] {
        p.map(|x| (x / self.cell).floor() as i32)
    }

    /// Every one that reaches a place, and some further off.
    pub fn near(&self, p: V3, mut each: impl FnMut(&Spot)) {
        let c = self.key(p);
        for k in -1..=1 {
            for j in -1..=1 {
                for i in -1..=1 {
                    if let Some(of) = self.cells.get(&[c[0] + i, c[1] + j, c[2] + k]) { of.iter().for_each(|x| each(&self.spots[*x as usize])) }
                }
            }
        }
    }
}

/// The lock that lies on top at a place: how high it stands (0 its root, 1 its tip), where in it
/// across (-1 to 1) and along (0 to 1), its own number and its size. `long` is its length in its own widths.
pub fn lock(s: &Strewn, p: V3, n: V3, long: f32) -> [f32; 5] {
    let mut best = [0., 0., 0., 0.5, 0.];
    s.near(p, |o| {
        let d = sub(p, o.at);
        if dot(n, o.n) < 0.1 || dot(d, o.n).abs() > o.size { return }
        let a = dot(d, o.way) / (o.size * long) + 0.12;
        if !(0. ..1.).contains(&a) { return }
        let side = cross(o.n, o.way);
        // Bent a little to one side, as locks are.
        let x = dot(d, side) / o.size - (o.own - 0.5) * 0.7 * a * a;
        let w = 0.78 * (1. - a.powf(2.2)).max(0.) * (0.72 + 0.28 * (a * 5.).min(1.));
        let k = x / w.max(1e-4);
        if k.abs() >= 1. { return }
        let high = (0.22 + 0.78 * a) * (0.86 + 0.14 * o.own) - 0.22 * k * k;
        if high > best[0] { best = [high, k, a, o.own, o.size] }
    });
    best
}

/// The scale at a place: how high it stands there (0 between two, 1 at its top), its own number,
/// and how far back on it that is, -1 to 1.
pub fn scale(s: &Strewn, p: V3, n: V3) -> [f32; 4] {
    let (mut a, mut b, mut own, mut back) = (9f32, 9f32, 0.5, 0.);
    s.near(p, |o| {
        if dot(n, o.n) < 0. { return }
        let d = sub(p, o.at);
        let along = dot(d, o.way);
        let across = len(sub(d, mul(o.way, along)));
        let far = (along / 1.22).hypot(across) / o.size;
        if far < a { (b, a, own, back) = (a, far, o.own, along / o.size) } else if far < b { b = far }
    });
    // Each lies over the next behind it: low where it comes out from under one, high at its free edge, a ridge along it.
    let e = ((b - a) / 0.26).clamp(0., 1.);
    [e * (2. - e) * (0.42 + 0.58 * (0.5 + 0.55 * back).clamp(0., 1.)), own, back.clamp(-1., 1.), b - a]
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn what_is_strewn_covers_a_skin_and_nowhere_twice() {
        let at = [[0., 0., 0.], [1., 0., 0.], [1., 1., 0.], [0., 1., 0.]];
        let s = Strewn::over(&at, &[[0, 1, 2], [0, 2, 3]], &|_| true, &|_, _| (0.05, [0., 1., 0.]), 2.1, 1);
        assert!((350..700).contains(&s.spots.len()), "{}", s.spots.len());
        for (i, a) in s.spots.iter().enumerate() { assert!(s.spots[..i].iter().all(|b| len(sub(a.at, b.at)) > 0.039)) }
        // Under any place there is a lock and a scale.
        let bare = (0..400).filter(|i| lock(&s, [0.1 + 0.04 * (i % 20) as f32, 0.15 + 0.04 * (i / 20) as f32, 0.], [0., 0., 1.], 2.2)[0] == 0.).count();
        assert!(bare < 8, "{bare}");
        assert!(scale(&s, [0.5, 0.5, 0.], [0., 0., 1.])[0] >= 0.);
        let again = Strewn::over(&at, &[[0, 1, 2], [0, 2, 3]], &|_| true, &|_, _| (0.05, [0., 1., 0.]), 2.1, 1);
        assert!(s.spots.iter().zip(&again.spots).all(|(a, b)| a.at == b.at));
    }
}
