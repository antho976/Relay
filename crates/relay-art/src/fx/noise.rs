//! Noise that moves and comes round again: each corner of its lattice turns its own slope a whole number of times
//! while a loop lasts, so the last picture of a film meets the first. It repeats in space too, every [`Noise::WRAP`]
//! cells, so what is moved on by that much in a loop also meets itself.

use rayon::prelude::*;
use relay_mesh::math::{add, cross, dot, mul, unit, V3};
use std::f32::consts::TAU;

pub struct Noise {
    seed: u32,
    slopes: Vec<V3>,
    points: Vec<V3>,
}

#[inline]
pub fn hash(mut x: u32) -> u32 {
    x ^= x >> 16;
    x = x.wrapping_mul(0x7feb_352d);
    x ^= x >> 15;
    x = x.wrapping_mul(0x846c_a68b);
    x ^ (x >> 16)
}

/// The `k`th number of thing `i`, 0 to just under 1.
#[inline]
pub fn luck(seed: u32, i: u32, k: u32) -> f32 {
    (hash(seed ^ hash(i.wrapping_mul(0x9e37_79b9) ^ hash(k.wrapping_add(0x51ed_270b)))) >> 8) as f32 / 16_777_216.
}

/// A way, any as likely as any other.
pub fn way(seed: u32, i: u32, k: u32) -> V3 {
    let z = 1. - 2. * luck(seed, i, k);
    let (r, (s, c)) = ((1. - z * z).max(0.).sqrt(), (TAU * luck(seed, i, k + 1)).sin_cos());
    [r * c, r * s, z]
}

const MANY: usize = 256;

impl Noise {
    /// Its seed and its slopes, for the graphics card.
    #[cfg(feature = "gpu")]
    pub(crate) fn parts(&self) -> (u32, &[V3]) {
        (self.seed, &self.slopes)
    }

    /// Cells after which it repeats, each way.
    pub const WRAP: i32 = 16;

    /// As it is at a part (0 to 1) of its loop, in which its slopes turn `turns` times round, or twice that.
    pub fn new(seed: u32, phase: f32, turns: f32) -> Noise {
        let turns = turns.round();
        let slopes = (0..MANY as u32).map(|i| {
            let g = way(seed, i, 0);
            let (u, _) = square(g);
            let n = turns * if luck(seed, i, 2) < 0.3 { 2. } else { 1. } * if luck(seed, i, 3) < 0.5 { 1. } else { -1. };
            let (s, c) = (TAU * n * phase).sin_cos();
            add(mul(g, c), mul(u, s))
        }).collect();
        let points = (0..MANY as u32).map(|i| {
            let mid: V3 = std::array::from_fn(|k| 0.5 + (luck(seed, i, 4 + k as u32) - 0.5) * 0.5);
            let (u, v) = square(way(seed, i, 7));
            let n = turns * if luck(seed, i, 9) < 0.5 { 1. } else { -1. };
            let (s, c) = (TAU * (n * phase + luck(seed, i, 10))).sin_cos();
            add(mid, mul(add(mul(u, c), mul(v, s)), 0.24))
        }).collect();
        Noise { seed, slopes, points }
    }

    #[inline(always)]
    fn at_corner(&self, x: i32, y: i32, z: i32) -> usize {
        const M: i32 = Noise::WRAP - 1;
        let h = ((x & M) as u32).wrapping_mul(0x9e37_79b1) ^ ((y & M) as u32).wrapping_mul(0x85eb_ca77) ^ ((z & M) as u32).wrapping_mul(0xc2b2_ae3d) ^ self.seed;
        let h = (h ^ (h >> 15)).wrapping_mul(0x2c1b_3c6d);
        ((h ^ (h >> 13)) >> 7) as usize & (MANY - 1)
    }

    /// Smooth, about -1 to 1 and 0 on the whole.
    #[inline]
    pub fn at(&self, p: V3) -> f32 {
        let i = p.map(|x| x.floor());
        let f: V3 = std::array::from_fn(|k| p[k] - i[k]);
        let [x, y, z] = i.map(|x| x as i32);
        let w = f.map(|t| t * t * t * (t * (t * 6. - 15.) + 10.));
        let g = |dx: i32, dy: i32, dz: i32| {
            let s = self.slopes[self.at_corner(x + dx, y + dy, z + dz)];
            s[0] * (f[0] - dx as f32) + s[1] * (f[1] - dy as f32) + s[2] * (f[2] - dz as f32)
        };
        let row = |dy: i32, dz: i32| { let a = g(0, dy, dz); a + (g(1, dy, dz) - a) * w[0] };
        let face = |dz: i32| { let a = row(0, dz); a + (row(1, dz) - a) * w[1] };
        let a = face(0);
        (a + (face(1) - a) * w[2]) * 1.6
    }

    /// Three of them at once: a way to be pushed.
    pub fn push(&self, p: V3) -> V3 {
        [self.at(p), self.at([p[1] + 5.31, p[2] + 1.7, p[0] + 8.23]), self.at([p[2] + 2.77, p[0] + 11.13, p[1] + 6.41])]
    }

    /// Finer and finer on top of each other, each half as strong.
    pub fn cloudy(&self, p: V3, times: u32) -> f32 {
        let (mut sum, mut k, mut q) = (0., 1., p);
        for _ in 0..times {
            sum += self.at(q) * k;
            k *= 0.5;
            q = [q[0] * 2. + 3.7, q[1] * 2. + 9.1, q[2] * 2. + 1.3];
        }
        sum
    }

    /// Lines where it goes through nothing: 1 on them, falling off to both sides.
    pub fn veins(&self, p: V3, times: u32) -> f32 {
        let (mut sum, mut all, mut k, mut q) = (0., 0., 1., p);
        for _ in 0..times {
            let v = 1. - self.at(q).abs().min(1.);
            sum += v * v * v * k;
            all += k;
            k *= 0.55;
            q = [q[0] * 2. + 3.7, q[1] * 2. + 9.1, q[2] * 2. + 1.3];
        }
        sum / all
    }

    /// Cells round points strewn about: how far to the nearest, and how much farther to the next, so that this is
    /// 0 on the walls between two cells.
    pub fn cells(&self, p: V3) -> (f32, f32) {
        let i = p.map(|x| x.floor());
        let f: V3 = std::array::from_fn(|k| p[k] - i[k]);
        let [x, y, z] = i.map(|x| x as i32);
        let (mut a, mut b) = (9f32, 9f32);
        for dz in -1..=1 {
            // A whole layer that is farther off than what is found already.
            let off = |d: i32, f: f32| match d { -1 => f, 1 => 1. - f, _ => 0. };
            let z2 = off(dz, f[2]).powi(2);
            if z2 >= b { continue }
            for dy in -1..=1 {
                let y2 = z2 + off(dy, f[1]).powi(2);
                if y2 >= b { continue }
                for dx in -1..=1 {
                    if y2 + off(dx, f[0]).powi(2) >= b { continue }
                    let q = self.points[self.at_corner(x + dx, y + dy, z + dz)];
                    let d = [q[0] + dx as f32 - f[0], q[1] + dy as f32 - f[1], q[2] + dz as f32 - f[2]];
                    let d = dot(d, d);
                    if d < a { (a, b) = (d, a) } else if d < b { b = d }
                }
            }
        }
        let (a, b) = (a.sqrt(), b.sqrt());
        (a, b - a)
    }
}

/// Two ways square to one and to each other.
pub fn square(n: V3) -> (V3, V3) {
    let u = unit(cross(if n[2].abs() < 0.9 { [0., 0., 1.] } else { [1., 0., 0.] }, n));
    (u, cross(n, u))
}

/// 0 below `a`, 1 above `b`, smooth between.
#[inline]
pub fn step(a: f32, b: f32, x: f32) -> f32 {
    let t = ((x - a) / (b - a)).clamp(0., 1.);
    t * t * (3. - 2. * t)
}

/// Something worked out once for every way out from a middle, on a square folded round a ball, and read off after.
pub struct Skin {
    n: usize,
    v: Vec<[f32; 4]>,
}

impl Skin {
    /// How many points a side it has, and these.
    #[cfg(feature = "gpu")]
    pub(crate) fn parts(&self) -> (usize, &[[f32; 4]]) {
        (self.n, &self.v)
    }

    /// So fine that a ball `wide` pixels from its middle to its edge shows no steps.
    pub fn of(wide: f32, each: impl Fn(V3) -> [f32; 4] + Sync) -> Skin {
        Skin::sized((wide * 3.2).clamp(24., 860.) as usize, each)
    }

    /// So many places a side.
    pub fn sized(n: usize, each: impl Fn(V3) -> [f32; 4] + Sync) -> Skin {
        let v = (0..n * n).into_par_iter().with_min_len(256).map(|i| {
            each(Skin::way(n, i))
        }).collect();
        Skin { n, v }
    }

    /// The way out of place `i` of a square `n` a side.
    pub fn way(n: usize, i: usize) -> V3 {
        let [x, y] = [i % n, i / n].map(|k| k as f32 / (n - 1) as f32 * 2. - 1.);
        let z = 1. - x.abs() - y.abs();
        let (x, y) = if z >= 0. { (x, y) } else { ((1. - y.abs()) * 1f32.copysign(x), (1. - x.abs()) * 1f32.copysign(y)) };
        unit([x, y, z])
    }

    /// Between which four places of that square a way out is, and how far on between them.
    #[inline]
    pub fn place(n: usize, d: V3) -> ([usize; 2], [f32; 2]) {
        let k = 1. / (d[0].abs() + d[1].abs() + d[2].abs()).max(1e-12);
        let (x, y) = (d[0] * k, d[1] * k);
        let (x, y) = if d[2] >= 0. { (x, y) } else { ((1. - y.abs()) * 1f32.copysign(x), (1. - x.abs()) * 1f32.copysign(y)) };
        let m = (n - 1) as f32;
        let at = [x, y].map(|t| ((t + 1.) * 0.5 * m).clamp(0., m - 1e-3));
        (at.map(|t| t as usize), at.map(|t| t.fract()))
    }

    pub fn values(&self) -> &[[f32; 4]] {
        &self.v
    }

    #[inline]
    pub fn at(&self, d: V3) -> [f32; 4] {
        let ([i, j], [f, g]) = Skin::place(self.n, d);
        let (a, b) = (&self.v[i + self.n * j..], &self.v[i + self.n * (j + 1)..]);
        std::array::from_fn(|c| { let (p, q) = (a[0][c] + (a[1][c] - a[0][c]) * f, b[0][c] + (b[1][c] - b[0][c]) * f); p + (q - p) * g })
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn noise_comes_round_in_time_and_in_space() {
        let (a, b, half) = (Noise::new(3, 0., 2.), Noise::new(3, 1., 2.), Noise::new(3, 0.4, 2.));
        let (mut most, mut moved, mut sum) = (0f32, 0f32, 0f32);
        for i in 0..3000 {
            let p: V3 = std::array::from_fn(|k| luck(9, i, k as u32) * 40. - 12.);
            let far = p.map(|x| x + Noise::WRAP as f32);
            assert!((a.at(p) - b.at(p)).abs() < 1e-4 && (a.at(p) - a.at(far)).abs() < 1e-3, "{p:?}");
            assert!((a.cells(p).1 - b.cells(p).1).abs() < 1e-4 && (a.cells(p).0 - a.cells(far).0).abs() < 1e-3, "{p:?}");
            most = most.max(a.at(p).abs());
            moved = moved.max((a.at(p) - half.at(p)).abs());
            sum += a.at(p);
        }
        assert!((0.8..1.3).contains(&most) && moved > 0.5 && (sum / 3000.).abs() < 0.05, "{most} {moved} {sum}");
    }

    #[test]
    fn a_skin_has_no_seam() {
        let s = Skin::of(60., |d| [d[0], d[1], d[2], d[0] * d[1]]);
        for i in 0..4000 {
            let d = way(4, i, 0);
            let v = s.at(d);
            assert!((0..3).all(|k| (v[k] - d[k]).abs() < 0.02), "{d:?} {v:?}");
        }
    }

    #[test]
    fn cells_are_what_looking_at_every_point_finds() {
        let n = Noise::new(5, 0.3, 1.);
        for i in 0..400 {
            let p: V3 = std::array::from_fn(|k| luck(2, i, k as u32) * 9.);
            let c = p.map(|x| x.floor() as i32);
            let mut all: Vec<f32> = (0..125).map(|j| { let o = [j % 5 - 2, j / 5 % 5 - 2, j / 25 - 2]; let q = n.points[n.at_corner(c[0] + o[0], c[1] + o[1], c[2] + o[2])]; (0..3).map(|k| (q[k] + (c[k] + o[k]) as f32 - p[k]).powi(2)).sum::<f32>().sqrt() }).collect();
            all.sort_by(f32::total_cmp);
            let (a, b) = n.cells(p);
            assert!((a - all[0]).abs() < 1e-4 && (b - (all[1] - all[0])).abs() < 0.02, "{p:?}: {a} {b} {:?}", &all[..3]);
        }
    }
}
