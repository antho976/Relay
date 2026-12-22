//! Patterns by code: noise in space, so it runs unbroken over every seam, and cloth, bricks and
//! scratches on the flat pieces. Each is a plain function of a place and a seed: the same on any
//! machine, with no table to load.

use relay_mesh::math::V3;

/// How many steps of a pattern go into a tile each way, for one that must meet itself; 0 for one that need not.
pub type Wrap = [i32; 3];

#[inline]
fn mix(mut h: u32) -> u32 {
    h ^= h >> 15;
    h = h.wrapping_mul(0x2c1b_3c6d);
    h ^= h >> 12;
    h = h.wrapping_mul(0x297a_2d39);
    h ^ (h >> 15)
}

#[inline]
pub fn hash(x: i32, y: i32, z: i32, seed: u32) -> u32 {
    mix((x as u32).wrapping_mul(0x8da6_b343) ^ (y as u32).wrapping_mul(0xd816_3841) ^ (z as u32).wrapping_mul(0xcb1a_b31f) ^ seed.wrapping_mul(0x9e37_79b9))
}

/// 0 to 1.
#[inline]
pub fn unit(h: u32) -> f32 {
    (h >> 8) as f32 / (1 << 24) as f32
}

#[inline]
fn round(x: i32, n: i32) -> i32 {
    if n > 0 { x.rem_euclid(n) } else { x }
}

#[inline]
fn floor(x: f32) -> (i32, f32) {
    // Without a call: not every processor this runs on rounds down in one step.
    let i = x as i32;
    let i = i - i32::from((i as f32) > x);
    (i, x - i as f32)
}

/// Smooth noise, about -1 to 1 (Perlin's, with his twelve directions).
#[inline]
pub fn smooth(p: V3, seed: u32, wrap: Wrap) -> f32 {
    let ((xi, x), (yi, y), (zi, z)) = (floor(p[0]), floor(p[1]), floor(p[2]));
    let fade = |t: f32| t * t * t * (t * (t * 6. - 15.) + 10.);
    let (u, v, w) = (fade(x), fade(y), fade(z));
    let at = |i: i32, j: i32, k: i32| -> f32 {
        let h = hash(round(xi + i, wrap[0]), round(yi + j, wrap[1]), round(zi + k, wrap[2]), seed) & 15;
        let (x, y, z) = (x - i as f32, y - j as f32, z - k as f32);
        let a = if h < 8 { x } else { y };
        let b = if h < 4 { y } else if h == 12 || h == 14 { x } else { z };
        (if h & 1 == 0 { a } else { -a }) + (if h & 2 == 0 { b } else { -b })
    };
    let l = |a: f32, b: f32, t: f32| a + (b - a) * t;
    let plane = |k: i32| l(l(at(0, 0, k), at(1, 0, k), u), l(at(0, 1, k), at(1, 1, k), u), v);
    l(plane(0), plane(1), w)
}

/// How many places [`smooth_all`] works out side by side.
pub const LANES: usize = 8;
type Lanes = [f32; LANES];

/// [`smooth`] at several places at once: the same numbers, by loops a compiler lays out side by side.
#[inline]
fn smooth_all(p: &[Lanes; 3], seed: u32, wrap: Wrap) -> Lanes {
    // On each axis: how far into its step, eased, and what each end of the step adds to the hash.
    let (mut t, mut ease, mut ends) = ([[0f32; LANES]; 3], [[0f32; LANES]; 3], [[[0u32; LANES]; 2]; 3]);
    for k in 0..3 {
        let by = [0x8da6_b343u32, 0xd816_3841, 0xcb1a_b31f][k];
        let mut at = [0i32; LANES];
        for l in 0..LANES {
            let (i, f) = floor(p[k][l]);
            (at[l], t[k][l], ease[k][l]) = (i, f, f * f * f * (f * (f * 6. - 15.) + 10.));
        }
        if wrap[k] > 0 {
            for (end, ends) in ends[k].iter_mut().enumerate() {
                for l in 0..LANES {
                    ends[l] = (round(at[l] + end as i32, wrap[k]) as u32).wrapping_mul(by);
                }
            }
        } else {
            // (a + 1) b is a b + b, wrapping: one multiply where there were two.
            for l in 0..LANES {
                ends[k][0][l] = (at[l] as u32).wrapping_mul(by);
                ends[k][1][l] = ends[k][0][l].wrapping_add(by);
            }
        }
    }
    let seed = seed.wrapping_mul(0x9e37_79b9);
    let mut g = [[0f32; LANES]; 8];
    for (c, g) in g.iter_mut().enumerate() {
        let (i, j, k) = (c & 1, c >> 1 & 1, c >> 2);
        for l in 0..LANES {
            let h = mix(ends[0][i][l] ^ ends[1][j][l] ^ ends[2][k][l] ^ seed) & 15;
            let (x, y, z) = (t[0][l] - i as f32, t[1][l] - j as f32, t[2][l] - k as f32);
            let a = if h < 8 { x } else { y };
            let b = if h < 4 { y } else if h == 12 || h == 14 { x } else { z };
            // The sign's own bit, from the hash's lowest two.
            g[l] = f32::from_bits(a.to_bits() ^ (h & 1) << 31) + f32::from_bits(b.to_bits() ^ (h & 2) << 30);
        }
    }
    std::array::from_fn(|l| {
        let m = |a: f32, b: f32, t: f32| a + (b - a) * t;
        let (u, v, w) = (ease[0][l], ease[1][l], ease[2][l]);
        m(m(m(g[0][l], g[1][l], u), m(g[2][l], g[3][l], u), v), m(m(g[4][l], g[5][l], u), m(g[6][l], g[7][l], u), v), w)
    })
}

/// Smooth noise over itself, each layer half the size and strength of the one before; -1 to 1.
/// `place` tells where each of `out` is.
pub fn fbm(place: impl Fn(usize) -> V3, octaves: u32, seed: u32, wrap: Wrap, out: &mut [f32]) {
    for (c, out) in out.chunks_mut(LANES).enumerate() {
        let mut p = [[0f32; LANES]; 3];
        (0..out.len()).for_each(|l| {
            let q = place(c * LANES + l);
            (p[0][l], p[1][l], p[2][l]) = (q[0], q[1], q[2]);
        });
        let (mut sum, mut all, mut by, mut size, mut wrap) = ([0f32; LANES], 0f32, 1f32, 1f32, wrap);
        for i in 0..octaves.max(1) {
            let n = smooth_all(&p.map(|p| p.map(|x| x * size)), seed.wrapping_add(i * 131), wrap);
            sum.iter_mut().zip(n).for_each(|(s, n)| *s += by * n);
            all += by;
            by *= 0.5;
            size *= 2.;
            wrap = wrap.map(|w| w * 2);
        }
        // Layers seldom peak together: made as strong as one.
        out.iter_mut().zip(sum).for_each(|(o, s)| *o = s / all * 1.5);
    }
}

/// The nearest scattered point, the second, and a number of the nearest's own.
#[inline]
pub fn cells(p: V3, seed: u32, wrap: Wrap) -> (f32, f32, u32) {
    let ((xi, x), (yi, y), (zi, z)) = (floor(p[0]), floor(p[1]), floor(p[2]));
    let (mut a, mut b, mut id) = (9f32, 9f32, 0);
    for k in -1..=1 {
        for j in -1..=1 {
            for i in -1..=1 {
                let h = hash(round(xi + i, wrap[0]), round(yi + j, wrap[1]), round(zi + k, wrap[2]), seed);
                let (hx, hy, hz) = ((h & 1023) as f32 / 1023., (h >> 10 & 1023) as f32 / 1023., (h >> 20 & 1023) as f32 / 1023.);
                let d = (i as f32 + 0.1 + 0.8 * hx - x).powi(2) + (j as f32 + 0.1 + 0.8 * hy - y).powi(2) + (k as f32 + 0.1 + 0.8 * hz - z).powi(2);
                if d < a {
                    (a, b, id) = (d, a, h);
                } else if d < b {
                    b = d;
                }
            }
        }
    }
    (a.sqrt(), b.sqrt(), mix(id))
}

/// Round spots strewn about, `share` of the places holding one: 1 in a spot, softly 0 outside.
#[inline]
pub fn spots(p: V3, share: f32, seed: u32, wrap: Wrap) -> f32 {
    let ((xi, x), (yi, y), (zi, z)) = (floor(p[0]), floor(p[1]), floor(p[2]));
    let mut most = 0f32;
    for k in -1..=1 {
        for j in -1..=1 {
            for i in -1..=1 {
                let h = hash(round(xi + i, wrap[0]), round(yi + j, wrap[1]), round(zi + k, wrap[2]), seed);
                if unit(mix(h ^ 0x55)) >= share {
                    continue;
                }
                let r = 0.15 + 0.35 * unit(mix(h ^ 0xaa)).powi(2);
                let (hx, hy, hz) = ((h & 1023) as f32 / 1023., (h >> 10 & 1023) as f32 / 1023., (h >> 20 & 1023) as f32 / 1023.);
                let d = ((i as f32 + hx - x).powi(2) + (j as f32 + hy - y).powi(2) + (k as f32 + hz - z).powi(2)).sqrt();
                most = most.max(((r - d) / (r * 0.4)).clamp(0., 1.));
            }
        }
    }
    most
}

/// Fine lines strewn over a flat piece, one or none a cell: 1 in the middle of one. `wide` is in cells.
#[inline]
pub fn scratches(p: [f32; 2], wide: f32, share: f32, seed: u32, wrap: Wrap) -> f32 {
    let ((xi, x), (yi, y)) = (floor(p[0]), floor(p[1]));
    let mut most = 0f32;
    for j in -1..=1 {
        for i in -1..=1 {
            let h = hash(round(xi + i, wrap[0]), round(yi + j, wrap[1]), 0, seed);
            if unit(h) >= share {
                continue;
            }
            let r = |k: u32| unit(mix(h.wrapping_add(k.wrapping_mul(0x9e37_79b9))));
            let (cx, cy, way, half) = (i as f32 + r(1), j as f32 + r(2), r(3) * std::f32::consts::PI, 0.15 + 0.6 * r(4) * r(4));
            let (s, c) = way.sin_cos();
            let (dx, dy) = (x - cx, y - cy);
            let along = dx * c + dy * s;
            // Not quite straight, and thin at both ends.
            let across = -dx * s + dy * c + (r(5) - 0.5) * 0.5 * along * along;
            let t = along.abs() / half;
            if t < 1. {
                let w = wide * (1. - t * t) * (0.5 + r(6));
                most = most.max((1. - across.abs() / w.max(1e-6)).clamp(0., 1.) * (0.35 + 0.65 * r(7)));
            }
        }
    }
    most
}

/// Threads over and under each other: how high the one on top stands (0 to 1), and whether it is
/// the one that runs up. `over`: how many threads each passes over; one for plain cloth, two or
/// more for a twill's slanted ribs.
#[inline]
pub fn weave(p: [f32; 2], over: i32) -> (f32, bool) {
    let ((i, x), (j, y)) = (floor(p[0]), floor(p[1]));
    let n = over + 1;
    let up = if over <= 1 { (i + j).rem_euclid(2) == 0 } else { (i + j).rem_euclid(n) != 0 };
    // Across the thread it is round; along it, it dives under at the ends of its run.
    let (across, along, place) = if up { (x, y, (i + j).rem_euclid(n)) } else { (y, x, 0) };
    let run = if up && over > 1 { over as f32 } else { 1. };
    let t = if run > 1. { (place as f32 - 1. + along) / run } else { along };
    let bulge = (1. - (2. * across - 1.).powi(2)).max(0.).sqrt();
    let arch = (std::f32::consts::PI * t.clamp(0., 1.)).sin().max(0.).sqrt();
    (bulge * (0.35 + 0.65 * arch), up)
}

/// Knitting seen from its right side: rows of Vs. How high the yarn stands, 0 to 1.
#[inline]
pub fn knit(p: [f32; 2]) -> f32 {
    let (_, x) = floor(p[0]);
    let half = (x * 2. - 1.).abs();
    let (_, y) = floor(p[1] - half * 0.75);
    let across = 1. - (2. * half - 1.).powi(2);
    let along = 1. - (2. * y - 1.).powi(2);
    across.max(0.).sqrt() * along.max(0.).sqrt()
}

/// A wall of bricks, planks or tiles: how far inside one a place is (in cells' heights, 0 in the
/// joint's middle), and a number of its own. `shift`: how far every other row is moved along.
#[inline]
pub fn bricks(p: [f32; 2], long: f32, shift: f32, seed: u32, wrap: Wrap) -> (f32, u32) {
    let (row, y) = floor(p[1]);
    let row_in = round(row, wrap[1]);
    // A whole tile holds as many long ones a row whatever the shift.
    let by = if shift < 0. { unit(hash(row_in, 7, 1, seed)) } else { shift * (row_in.rem_euclid(2)) as f32 };
    let (col, x) = floor(p[0] / long + by);
    let id = hash(round(col, wrap[0]), row_in, 3, seed);
    (((x.min(1. - x)) * long).min(y.min(1. - y)), id)
}

/// A log cut lengthways: `p` along it and across. How dark the ring here is, 0 to 1.
#[inline]
pub fn wood(p: V3, ring: f32, wild: f32, seed: u32) -> f32 {
    // Where the tree's middle was, seen from this piece of it: outside it, as for most boards.
    let (a, r) = (unit(hash(1, 2, 3, seed)) * std::f32::consts::TAU, ring * (7. + 6. * unit(hash(4, 5, 6, seed))));
    let bend = |k: u32| smooth([p[0] / (ring * 60.), p[1] / (ring * 14.), p[2] / (ring * 14.)], seed ^ k, [0; 3]) * ring * 3.5 * wild;
    let (y, z) = (p[1] - a.cos() * r + bend(11), p[2] - a.sin() * r + bend(29));
    let t = y.hypot(z) / ring + 0.35 * wild * smooth([p[0] / (ring * 9.), p[1] / (ring * 1.5), p[2] / (ring * 1.5)], seed ^ 3, [0; 3]);
    let (n, f) = floor(t);
    // Slowly darker through the year, then all at once light again; no two years alike.
    let year = 0.55 + 0.45 * unit(hash(n, 9, 9, seed));
    f * f * f.sqrt() * (1. - ((f - 0.93) / 0.07).clamp(0., 1.)) * year
}

#[cfg(test)]
mod tests {
    use super::*;

    fn one(p: V3, octaves: u32, seed: u32, wrap: Wrap) -> f32 {
        let mut out = [0.];
        fbm(|_| p, octaves, seed, wrap, &mut out);
        out[0]
    }

    #[test]
    fn many_at_once_are_as_one_by_one() {
        let place = |i: usize| [i as f32 * 0.37 - 5., i as f32 * -0.21 + 1., i as f32 * 0.11];
        for w in [[0; 3], [4, 6, 0]] {
            let mut out = [0.; 61];
            fbm(place, 1, 5, w, &mut out);
            out.iter().enumerate().for_each(|(i, o)| assert_eq!(*o, smooth(place(i), 5, w) * 1.5));
        }
    }

    #[test]
    fn noise_keeps_its_range_and_meets_itself() {
        let (mut lo, mut hi) = (9f32, -9f32);
        for i in 0..20_000 {
            let p = [i as f32 * 0.137, i as f32 * 0.071, i as f32 * 0.019];
            let n = one(p, 4, 7, [0; 3]);
            (lo, hi) = (lo.min(n), hi.max(n));
        }
        assert!(lo > -1.3 && lo < -0.5 && hi < 1.3 && hi > 0.5, "{lo} {hi}");
        for i in 0..200 {
            let (y, w) = (i as f32 * 0.13, [4, 6, 0]);
            assert!((one([0.3, y, 0.], 3, 1, w) - one([4.3, y, 0.], 3, 1, w)).abs() < 1e-3);
            assert!((cells([0.2, y, 0.5], 1, w).0 - cells([4.2, y, 0.5], 1, w).0).abs() < 1e-3);
            assert!((scratches([0.4, y], 0.05, 0.9, 2, w) - scratches([0.4, y + 6.], 0.05, 0.9, 2, w)).abs() < 1e-3);
        }
    }
}
