//! Patterns by code: noise in space, so it runs unbroken over every seam, and cloth, bricks and
//! scratches on the flat pieces. Each is a plain function of a place and a seed: the same on any
//! machine, with no table to load.

use relay_mesh::math::V3;

/// How many steps of a pattern go into a tile each way, for one that must meet itself; 0 for one that need not.
pub type Wrap = [i32; 3];

#[inline(always)]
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

#[inline(always)]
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
#[inline(always)]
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
            let h = (mix(ends[0][i][l] ^ ends[1][j][l] ^ ends[2][k][l] ^ seed) & 15) as i32;
            let (x, y, z) = (t[0][l] - i as f32, t[1][l] - j as f32, t[2][l] - k as f32);
            // Picked by bits and not by `if`: at a branch the compiler gives up the lanes and works them out one by one.
            let a = pick((h - 8) >> 31, x, y);
            let b = pick((h - 4) >> 31, y, f32::from_bits(pick(((h & 13 ^ 12) - 1) >> 31, x, z)));
            // The sign's own bit, from the hash's lowest two.
            g[l] = f32::from_bits(a ^ (h as u32 & 1) << 31) + f32::from_bits(b ^ (h as u32 & 2) << 30);
        }
    }
    let mut out = [0f32; LANES];
    blend(&g, &ease, &mut out);
    out
}

/// Smooth noise over itself, each layer half the size and strength of the one before; -1 to 1.
/// `place` tells where each of `out` is.
#[inline(always)]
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

// ------------------------------------------------------------------ noise with no grid in it

/// Each layer's turn on a tile, as whole numbers so that it still meets itself: about twice as
/// long each time, and never the same way as the one before.
const TURNS: [[i32; 2]; 12] = [[1, 0], [2, 1], [2, -3], [7, 4], [9, 13], [31, -9], [41, 49], [120, -45], [200, 160], [500, -110], [700, 747], [1990, 480]];

/// The most layers [`rich`] lays over each other.
pub const MOST: u32 = TURNS.len() as u32;

/// Each layer's turn in space, four of them over and over, and none along the ways boxes lie.
const WAYS: [[V3; 3]; 4] = [
    [[0.733_398, -0.514_974, -0.443_766], [0.319_900, 0.837_438, -0.443_127], [0.599_826, 0.183_028, 0.778_916]],
    [[0.822_165, -0.035_041, 0.568_169], [0.477_324, 0.586_281, -0.654_550], [-0.310_171, 0.809_350, 0.498_746]],
    [[-0.278_824, -0.838_829, 0.467_571], [0.152_213, 0.442_124, 0.883_944], [-0.948_203, 0.317_635, 0.004_406]],
    [[-0.565_291, -0.545_112, 0.619_112], [0.114_298, -0.795_058, -0.595_666], [0.816_935, -0.265_962, 0.511_744]],
];

/// How strong one layer is: the middle distance of [`smooth`] from 0.
const RMS: f32 = 0.27;

/// [`floor`] for places within four million cells, in steps a processor does eight at a time.
#[inline(always)]
fn down(x: f32) -> (i32, f32) {
    // Added to this a number has no room left for a fraction, and its last bits are the whole.
    const BIG: f32 = 12_582_912.;
    let i = (x + BIG).to_bits().wrapping_sub(BIG.to_bits()) as i32;
    let i = i - i32::from((i as f32) > x);
    (i, x - i as f32)
}

/// `a` where `m` is all ones, `b` where it is none.
#[inline(always)]
fn pick(m: i32, a: f32, b: f32) -> u32 {
    let m = m as u32;
    a.to_bits() & m | b.to_bits() & !m
}

/// What is left of `k` over whole `n`s; `by` is 1 / n. Without a division, which no processor does side by side.
#[inline(always)]
fn left(k: i32, n: i32, by: f32) -> i32 {
    let r = k.wrapping_sub(down(k as f32 * by).0.wrapping_mul(n));
    let r = r + (n & (r >> 31));
    r - (n & ((n - 1 - r) >> 31))
}

/// One layer of [`rich`] at several places at once, or `N` of them that share their grid: turned
/// and moved, so that neither the grid nor its flat places lie over another layer's. On a tile two
/// places a tile apart are one corner of the grid, whichever way that lies over it.
#[inline(always)]
fn layer<const N: usize>(p: &[Lanes; 3], k: usize, seed: u32, wrap: Wrap) -> [Lanes; N] {
    let seed = seed.wrapping_add(k as u32 * 131);
    let mut off = [0f32; 3];
    for (a, o) in off.iter_mut().enumerate() {
        *o = 0.11 + 0.78 * unit(mix(seed ^ (a as u32 + 1).wrapping_mul(0x9e37_79b9)));
    }
    let by = (1u32 << k) as f32;
    let tile = wrap[0] > 0 || wrap[1] > 0;
    let [a, b] = TURNS[k];
    let w = if tile { [[a as f32, -b as f32, 0.], [b as f32, a as f32, 0.], [0., 0., by]] } else { let w = &WAYS[k % 4]; [[w[0][0] * by, w[0][1] * by, w[0][2] * by], [w[1][0] * by, w[1][1] * by, w[1][2] * by], [w[2][0] * by, w[2][1] * by, w[2][2] * by]] };
    let (mut at, mut t, mut ease) = ([[0i32; LANES]; 3], [[0f32; LANES]; 3], [[0f32; LANES]; 3]);
    for c in 0..3 {
        for l in 0..LANES {
            let q = p[0][l] * w[c][0] + p[1][l] * w[c][1] + p[2][l] * w[c][2] + off[c];
            let (i, f) = down(q);
            at[c][l] = i;
            t[c][l] = f;
            ease[c][l] = f * f * f * (f * (f * 6. - 15.) + 10.);
        }
    }
    let all = a * a + b * b;
    let (nx, ny) = (all * wrap[0].max(1), all * wrap[1].max(1));
    let (bx, by) = (1. / nx as f32, 1. / ny as f32);
    let seed = seed.wrapping_mul(0x9e37_79b9);
    let mut g = [[[0f32; LANES]; 8]; N];
    for c in 0..4usize {
        let (i, j) = (c as i32 & 1, c as i32 >> 1);
        let mut h = [0u32; LANES];
        for l in 0..LANES {
            let (mut x, mut y) = (at[0][l] + i, at[1][l] + j);
            if tile {
                (x, y) = (left(a * x + b * y, nx, bx), left(a * y - b * x, ny, by));
            }
            h[l] = (x as u32).wrapping_mul(0x8da6_b343) ^ (y as u32).wrapping_mul(0xd816_3841) ^ seed;
        }
        for k in 0..2usize {
            let (mut n, mut d) = ([0u32; LANES], [[0f32; LANES]; 3]);
            for l in 0..LANES {
                n[l] = mix(h[l] ^ ((at[2][l] + k as i32) as u32).wrapping_mul(0xcb1a_b31f));
                (d[0][l], d[1][l], d[2][l]) = (t[0][l] - i as f32, t[1][l] - j as f32, t[2][l] - k as f32);
            }
            for (o, g) in g.iter_mut().enumerate() {
                for l in 0..LANES {
                    let n = (n[l] >> (5 * o)) as i32 & 15;
                    // The twelve ways of Perlin's: x or y, then y, x or z, each with a sign of its own.
                    let a = pick((n - 8) >> 31, d[0][l], d[1][l]);
                    let b = pick((n - 4) >> 31, d[1][l], f32::from_bits(pick(((n & 13 ^ 12) - 1) >> 31, d[0][l], d[2][l])));
                    g[c + 4 * k][l] = f32::from_bits(a ^ (n as u32 & 1) << 31) + f32::from_bits(b ^ (n as u32 & 2) << 30);
                }
            }
        }
    }
    let mut out = [[0f32; LANES]; N];
    for (o, g) in out.iter_mut().zip(&g) {
        blend(g, &ease, o);
    }
    out
}

/// Between eight corners' numbers.
#[inline(always)]
fn blend(g: &[Lanes; 8], ease: &[Lanes; 3], out: &mut Lanes) {
    for l in 0..LANES {
        let (u, v, w) = (ease[0][l], ease[1][l], ease[2][l]);
        let x = |a: usize, b: usize| g[a][l] + (g[b][l] - g[a][l]) * u;
        let (a, b, c, d) = (x(0, 1), x(2, 3), x(4, 5), x(6, 7));
        let (e, f) = (a + (b - a) * v, c + (d - c) * v);
        out[l] = e + (f - e) * w;
    }
}

/// What [`rich`] is told besides where.
#[derive(Debug, Clone, Copy)]
pub struct Rich {
    pub octaves: u32,
    /// Each layer's strength, times the one before: .5 is cloud, .7 is stone.
    pub gain: f32,
    /// How far the place itself is moved about first, in cells: what flowed, or was folded.
    pub warp: f32,
    pub seed: u32,
    /// A pixel's share of a cell: layers finer than two pixels fade out.
    pub px: f32,
}

impl Rich {
    /// A place moved about by the warp.
    #[inline(always)]
    fn moved(&self, p: &mut [Lanes; 3], wrap: Wrap) {
        if self.warp <= 0. {
            return;
        }
        let seed = self.seed ^ 0x5bd1_e995;
        let (a, b) = (layer::<3>(p, 0, seed, wrap), layer::<3>(p, 1, seed, wrap));
        for k in 0..3 {
            for l in 0..LANES {
                p[k][l] += (a[k][l] + 0.5 * b[k][l]) * self.warp;
            }
        }
    }

    /// Where each of some places is after the warp.
    #[inline(always)]
    pub fn places(&self, place: impl Fn(usize) -> V3, n: usize, wrap: Wrap) -> Vec<V3> {
        let mut out = Vec::with_capacity(n + LANES);
        for c in 0..n.div_ceil(LANES) {
            let mut p = lanes(&place, c * LANES, n);
            self.moved(&mut p, wrap);
            out.extend((0..LANES).map(|l| [p[0][l], p[1][l], p[2][l]]));
        }
        out.truncate(n);
        out
    }
}

#[inline(always)]
fn lanes(place: &impl Fn(usize) -> V3, from: usize, n: usize) -> [Lanes; 3] {
    let mut p = [[0f32; LANES]; 3];
    for (l, q) in (from..n).take(LANES).map(place).enumerate() {
        (p[0][l], p[1][l], p[2][l]) = (q[0], q[1], q[2]);
    }
    p
}

/// Smooth noise over itself down to what a pixel can show, no two layers' grids the same way. Its
/// spread is one whatever its layers: half lies over 0, a sixth over 1, one in forty over 2.
#[inline(always)]
pub fn rich(place: impl Fn(usize) -> V3, r: Rich, wrap: Wrap, out: &mut [f32]) {
    let n = out.len();
    // Layers' strengths; what is too fine to show is its own middle, 0, and does not make the rest louder.
    let by: Vec<f32> = (0..r.octaves.clamp(1, MOST)).map(|k| r.gain.powi(k as i32)).collect();
    let all = by.iter().map(|b| b * b).sum::<f32>().sqrt() * RMS;
    let by: Vec<f32> = by.iter().enumerate().map(|(k, b)| { let t = (1. / ((1u32 << k) as f32 * r.px.max(1e-9)) - 1.6).clamp(0., 1.); b * t / all }).collect();
    for (c, out) in out.chunks_mut(LANES).enumerate() {
        let mut p = lanes(&place, c * LANES, n);
        r.moved(&mut p, wrap);
        let mut sum = [0f32; LANES];
        for (k, by) in by.iter().enumerate().filter(|(_, b)| **b > 0.) {
            let [n] = layer::<1>(&p, k, r.seed, wrap);
            for l in 0..LANES {
                sum[l] += by * n[l];
            }
        }
        out.copy_from_slice(&sum[..out.len()]);
    }
}

/// Grains strewn through a stuff, of three sizes, no two the same shape or tone: 0.5 between them,
/// under it in a dark one and over it in a light. `share` of the places hold one. `px`: a pixel's share of a cell.
#[inline(always)]
pub fn grit(p: V3, share: f32, px: f32, seed: u32, wrap: Wrap) -> f32 {
    let mut out = 0f32;
    for k in 0..3u32 {
        let by = (1 << k) as f32;
        // Too small to be seen: only their middle is left, which is nothing.
        let seen = (0.5 / (px * by).max(1e-9) - 0.7).clamp(0., 1.);
        if seen <= 0. {
            break;
        }
        let seed = seed.wrapping_add(k * 977);
        let off = [1u32, 2, 3].map(|a| unit(mix(seed ^ a.wrapping_mul(0x9e37_79b9))));
        let wrap = wrap.map(|w| w << k);
        let ((xi, x), (yi, y), (zi, z)) = (floor(p[0] * by + off[0]), floor(p[1] * by + off[1]), floor(p[2] * by + off[2]));
        // None is wider than half a cell, so only the nearer eight can reach here.
        let near = |t: f32| if t < 0.5 { [-1, 0] } else { [0, 1] };
        for dk in near(z) {
            for j in near(y) {
                for i in near(x) {
                    let h = hash(round(xi + i, wrap[0]), round(yi + j, wrap[1]), round(zi + dk, wrap[2]), seed);
                    if unit(mix(h ^ 0x55)) >= share {
                        continue;
                    }
                    let u = |a: u32| unit(mix(h.wrapping_add(a.wrapping_mul(0x9e37_79b9))));
                    let d = [i as f32 + u(1) - x, j as f32 + u(2) - y, dk as f32 + u(3) - z];
                    let r = 0.16 + 0.34 * u(4) * u(5);
                    // Longer one way than another, and with a corner or two.
                    let way = { let (a, b) = (u(6) * std::f32::consts::TAU, u(7) * 2. - 1.); let s = (1. - b * b).sqrt(); [a.cos() * s, a.sin() * s, b] };
                    let along = d[0] * way[0] + d[1] * way[1] + d[2] * way[2];
                    let e = std::array::from_fn::<f32, 3, _>(|k| d[k] + way[k] * along * 0.7);
                    let round = (e[0] * e[0] + e[1] * e[1] + e[2] * e[2]).sqrt();
                    let square = e[0].abs().max(e[1].abs()).max(e[2].abs()) * 1.25;
                    let t = ((r - (round * 0.6 + square * 0.4)) / (r * 0.35).max(px * by * 0.7)).clamp(0., 1.);
                    let tone = u(8) * 2. - 1.;
                    let own = t * seen * tone.signum() * (0.3 + 0.7 * tone.abs());
                    if own.abs() > out.abs() {
                        out = own;
                    }
                }
            }
        }
    }
    0.5 + 0.5 * out
}

/// Crystals grown together: a tone for each, 0 to 1, met softly within a pixel. `px`: its share of a cell.
#[inline(always)]
pub fn crystals(p: V3, px: f32, seed: u32, wrap: Wrap) -> f32 {
    let ((xi, x), (yi, y), (zi, z)) = (floor(p[0]), floor(p[1]), floor(p[2]));
    let mut two = [(9f32, 0u32); 2];
    for k in -1..=1 {
        for j in -1..=1 {
            for i in -1..=1 {
                let h = hash(round(xi + i, wrap[0]), round(yi + j, wrap[1]), round(zi + k, wrap[2]), seed);
                let (hx, hy, hz) = ((h & 1023) as f32 / 1023., (h >> 10 & 1023) as f32 / 1023., (h >> 20 & 1023) as f32 / 1023.);
                let d = (i as f32 + 0.1 + 0.8 * hx - x).powi(2) + (j as f32 + 0.1 + 0.8 * hy - y).powi(2) + (k as f32 + 0.1 + 0.8 * hz - z).powi(2);
                if d < two[0].0 {
                    two = [(d, h), two[0]];
                } else if d < two[1].0 {
                    two[1] = (d, h);
                }
            }
        }
    }
    let [a, b] = two.map(|t| unit(mix(t.1 ^ 0x77)));
    let half = 0.5 + 0.5 * ((two[1].0.sqrt() - two[0].0.sqrt()) / px.max(1e-6)).clamp(0., 1.);
    a * half + b * (1. - half)
}

/// Chipped stone: flat faces, each with a slope and a height of its own, broken off sharp where the next begins.
/// 0 to 1, half of it over .5.
#[inline]
pub fn facets(p: V3, seed: u32, wrap: Wrap) -> f32 {
    let ((xi, x), (yi, y), (zi, z)) = (floor(p[0]), floor(p[1]), floor(p[2]));
    let part = |h: u32, k: u32| (h >> (k * 10) & 1023) as f32 / 1023.;
    // The two nearest, so that a piece breaks off along a slope and not a wall.
    let (mut a, mut b) = ((9f32, 0f32), (9f32, 0f32));
    // A cell whose points are all farther off than the two that were found is not asked: most are not.
    const NEAR_FIRST: [i32; 3] = [0, 1, -1];
    let off = |x: f32, i: i32| (i as f32 + 0.1 - x).max(x - i as f32 - 0.9).max(0.).powi(2);
    for k in NEAR_FIRST {
        for j in NEAR_FIRST {
            for i in NEAR_FIRST {
                if off(x, i) + off(y, j) + off(z, k) >= b.0 { continue }
                let h = hash(round(xi + i, wrap[0]), round(yi + j, wrap[1]), round(zi + k, wrap[2]), seed);
                let d = [x - i as f32 - 0.1 - 0.8 * part(h, 0), y - j as f32 - 0.1 - 0.8 * part(h, 1), z - k as f32 - 0.1 - 0.8 * part(h, 2)];
                let far = d[0] * d[0] + d[1] * d[1] + d[2] * d[2];
                if far >= b.0 { continue }
                let t = mix(h ^ 0x77);
                let v = (unit(mix(t ^ 0x99)) - 0.5) * 0.7 + (0..3).map(|k| (part(t, k as u32) - 0.5) * 1.1 * d[k]).sum::<f32>();
                if far < a.0 { (a, b) = ((far, v), a) } else { b = (far, v) }
            }
        }
    }
    let t = ((b.0.sqrt() - a.0.sqrt()) / 0.10).min(1.) * 0.5 + 0.5;
    (0.5 + a.1 * t + b.1 * (1. - t)).clamp(0., 1.)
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
    // None is wider than half a cell, so only the nearer eight can reach here.
    let near = |t: f32| if t < 0.5 { [-1, 0] } else { [0, 1] };
    for k in near(z) {
        for j in near(y) {
            for i in near(x) {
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

/// Fine lines strewn over a flat piece, one or none a cell: 1 in the middle of one. `wide` is in cells, and so is a pixel, `px`: a
/// line thinner than that is as wide as it and so much fainter, all along; cut off at its true width it would come out in dots.
#[inline]
pub fn scratches(p: [f32; 2], wide: f32, px: f32, share: f32, seed: u32, wrap: Wrap) -> f32 {
    let ((xi, x), (yi, y)) = (floor(p[0]), floor(p[1]));
    let mut most = 0f32;
    for j in -1..=1 {
        for i in -1..=1 {
            let h = hash(round(xi + i, wrap[0]), round(yi + j, wrap[1]), 0, seed);
            if unit(h) >= share {
                continue;
            }
            let r = |k: u32| unit(mix(h.wrapping_add(k.wrapping_mul(0x9e37_79b9))));
            let (cx, cy, way, half) = (i as f32 + r(1), j as f32 + r(2), r(3) * std::f32::consts::PI, 0.10 + 0.85 * r(4) * r(4) * r(4));
            let (s, c) = way.sin_cos();
            let (dx, dy) = (x - cx, y - cy);
            let along = dx * c + dy * s;
            // Not quite straight, begun hard and let go: broad near its one end and a hair at the other.
            let across = -dx * s + dy * c + (r(5) - 0.5) * 0.5 * along * along;
            let t = along.abs() / half;
            if t < 1. {
                let s = along / half * if r(8) < 0.5 { 1. } else { -1. };
                let w = wide * (1. - t * t) * (1. - 0.65 * s) * (0.35 + 1.1 * r(6) * r(6));
                let seen = w.max(px * 1.1).max(1e-6);
                most = most.max((1. - across.abs() / seen).clamp(0., 1.) * (w / seen).sqrt() * (0.35 + 0.65 * r(7)));
            }
        }
    }
    most
}

/// How many streaks lie side by side across a patch that was rubbed one way.
pub const STREAKS: f32 = 14.;

/// Rubbed by hand: streaks that keep one way for about a cell and go over into the next one's. They lie along the surface
/// whichever way it faces, so none ends at a seam. `place`: where the k-th place is and which way it faces; `layers`: how
/// strong each doubling of their fineness is. Round 0, like [`smooth`].
#[inline(always)]
pub fn strokes(place: impl Fn(usize) -> (V3, V3), layers: &[f32], seed: u32, wrap: Wrap, out: &mut [f32]) {
    out.fill(0.);
    let mut all = vec![0f32; out.len()];
    // Places wait here until eight can be worked out side by side; each one's sum is made in its own order whatever its neighbours are.
    let (mut at, mut of, mut had) = ([[0f32; LANES]; 3], [(0usize, 0f32); LANES], 0);
    // The middles of the cells round the one a place is in, how each is rubbed and where its own streaks begin: neighbours in a picture are nearly always in the same.
    const ROUND: usize = 27;
    let (mut home, mut mid, mut rub) = (None, [[0f32; ROUND]; 3], [([0f32; 3], 0f32); ROUND]);
    for (i, all) in all.iter_mut().enumerate() {
        let (p, n) = place(i);
        let ((xi, x), (yi, y), (zi, z)) = (floor(p[0]), floor(p[1]), floor(p[2]));
        if home != Some([xi, yi, zi]) {
            home = Some([xi, yi, zi]);
            for cell in 0..ROUND {
                let o = [cell % 3, cell / 3 % 3, cell / 9].map(|k| k as i32 - 1);
                let h = hash(round(xi + o[0], wrap[0]), round(yi + o[1], wrap[1]), round(zi + o[2], wrap[2]), seed);
                let part = |h: u32, s: usize| (h >> (s * 10) & 1023) as f32 / 1023.;
                (0..3).for_each(|k| mid[k][cell] = o[k] as f32 + 0.1 + 0.8 * part(h, k));
                let g = mix(h ^ 0x3b);
                rub[cell] = ([0, 1, 2].map(|k| part(g, k) - 0.5), (g & 0xff) as f32 * 1.37);
            }
        }
        let mut near = [0f32; ROUND];
        for (c, w) in near.iter_mut().enumerate() {
            let (a, b, c) = (x - mid[0][c], y - mid[1][c], z - mid[2][c]);
            *w = 1. - (a * a + b * b + c * c);
        }
        for (cell, w) in near.iter().enumerate().filter(|(_, w)| **w > 0.) {
            let q = [x - mid[0][cell], y - mid[1][cell], z - mid[2][cell]];
            let w = w * w;
            *all += w * w;
            let (way, own) = rub[cell];
            let t = [n[1] * way[2] - n[2] * way[1], n[2] * way[0] - n[0] * way[2], n[0] * way[1] - n[1] * way[0]];
            let l = (t[0] * t[0] + t[1] * t[1] + t[2] * t[2]).sqrt().max(1e-3);
            let t = t.map(|x| x / l);
            let s = [n[1] * t[2] - n[2] * t[1], n[2] * t[0] - n[0] * t[2], n[0] * t[1] - n[1] * t[0]];
            let on = |a: V3| q[0] * a[0] + q[1] * a[1] + q[2] * a[2];
            // Each fineness on a sheet of its own.
            let (u, v) = (on(t), on(s));
            let mut f = STREAKS;
            for (o, layer) in layers.iter().enumerate() {
                (at[0][had], at[1][had], at[2][had], of[had]) = (u * f * 0.09 + own, v * f + own, o as f32 * 7.3 + 0.4 + own, (i, w * layer));
                f *= 2.1;
                had += 1;
                if had == LANES {
                    let got = smooth_all(&at, seed, [0; 3]);
                    of.iter().zip(got).for_each(|((i, by), x)| out[*i] += by * x);
                    had = 0;
                }
            }
        }
    }
    let got = smooth_all(&at, seed, [0; 3]);
    of.iter().zip(got).take(had).for_each(|((i, by), x)| out[*i] += by * x);
    out.iter_mut().zip(all).for_each(|(x, all)| *x /= all.sqrt().max(0.12));
}

/// Fine furrows as drawn skin has them: long narrow diamonds that run the way told at each place, one apart across it and
/// `long` along it. 1 in the middle of one, 0 between, `wide` how much of the skin they take. `place`: where, which way out,
/// and which way they run, either end of it first. None is asked for where `on` says no.
pub fn furrows(on: impl Fn(usize) -> bool, place: impl Fn(usize) -> (V3, V3, V3), [long, wide]: [f32; 2], seed: u32, out: &mut [f32]) {
    // How many furrows a patch holds that keeps one middle to measure from: the way turns too little over it to be seen.
    const HOLDS: f32 = 6.;
    const ROUND: usize = 27;
    out.fill(0.);
    let mut all = vec![0f32; out.len()];
    let (mut at, mut of, mut had) = ([[0f32; LANES]; 3], [(0usize, 0f32); LANES], 0);
    let (mut home, mut mid, mut own) = (None, [[0f32; ROUND]; 3], [0f32; ROUND]);
    for i in (0..out.len()).filter(|i| on(*i)) {
        let (p, n, way) = place(i);
        let ((xi, x), (yi, y), (zi, z)) = (floor(p[0] / HOLDS), floor(p[1] / HOLDS), floor(p[2] / HOLDS));
        if home != Some([xi, yi, zi]) {
            home = Some([xi, yi, zi]);
            for cell in 0..ROUND {
                let o = [cell % 3, cell / 3 % 3, cell / 9].map(|k| k as i32 - 1);
                let h = hash(xi + o[0], yi + o[1], zi + o[2], seed);
                (0..3).for_each(|k| mid[k][cell] = o[k] as f32 + 0.1 + 0.8 * ((h >> (k * 10) & 1023) as f32 / 1023.));
                own[cell] = (mix(h ^ 0x71) & 0xff) as f32 * 1.37;
            }
        }
        let s = [n[1] * way[2] - n[2] * way[1], n[2] * way[0] - n[0] * way[2], n[0] * way[1] - n[1] * way[0]];
        for c in 0..ROUND {
            let q = [x - mid[0][c], y - mid[1][c], z - mid[2][c]];
            let w = 1. - (q[0] * q[0] + q[1] * q[1] + q[2] * q[2]);
            if w <= 0. { continue }
            let w = w * w;
            all[i] += 2. * w * w;
            let along = |a: V3| (q[0] * a[0] + q[1] * a[1] + q[2] * a[2]) * HOLDS;
            let (u, v) = (along(way) / long, along(s));
            // The same from both ends, since a way has no first one.
            for k in [1f32, -1.] {
                (at[0][had], at[1][had], at[2][had], of[had]) = (u * k + own[c], v * k + own[c] * 0.7, own[c] + 0.4, (i, w));
                had += 1;
                if had == LANES {
                    let got = smooth_all(&at, seed, [0; 3]);
                    of.iter().zip(got).for_each(|((i, by), x)| out[*i] += by * x);
                    had = 0;
                }
            }
        }
    }
    let got = smooth_all(&at, seed, [0; 3]);
    of.iter().zip(got).take(had).for_each(|((i, by), x)| out[*i] += by * x);
    // They lie where that noise goes through its middle.
    for (x, all) in out.iter_mut().zip(all) {
        *x = if all > 0. { let q = x.abs() / all.sqrt().max(0.12) / wide; (1. - q).max(0.).powi(2) } else { 0. };
    }
}

/// Leaves that fell over one another, each lying its own way: how high it is there, 0 where none lies, and a number for
/// the one on top. `wide`: its width as a share of its length.
pub fn fallen(p: [f32; 2], wide: f32, share: f32, seed: u32, wrap: Wrap) -> (f32, f32) {
    let ((xi, x), (yi, y)) = (floor(p[0]), floor(p[1]));
    let mut top = (-1f32, 0f32, 0f32);
    for j in -1..=1 {
        for i in -1..=1 {
            let cell = hash(round(xi + i, wrap[0]), round(yi + j, wrap[1]), 0, seed);
            // Two to a place: they lie in heaps, not in rows.
            for h in [cell, mix(cell ^ 0x5bd1_e995)] {
                if unit(h) >= share { continue }
                let r = |k: u32| unit(mix(h.wrapping_add(k.wrapping_mul(0x9e37_79b9))));
                if r(8) <= top.0 { continue }
                let (s, c) = (r(3) * std::f32::consts::TAU).sin_cos();
                let half = 0.30 + 0.20 * r(4);
                let (dx, dy) = (x - i as f32 - r(1), y - j as f32 - r(2));
                let along = (dx * c + dy * s) / half;
                if along.abs() >= 1. { continue }
                let across = (-dx * s + dy * c) / half + (r(5) - 0.5) * 0.5 * along * along;
                // Widest behind its middle, drawn out to a point; the edge of some goes in and out.
                let lobes = 1. - 0.42 * r(6) * r(6) * (0.5 + 0.5 * (along * 11. + r(7) * 6.).cos());
                let w = wide * (0.8 + 0.4 * r(9)) * (1. - along * along).powf(0.85) * (1. - 0.38 * along) * lobes;
                let q = across.abs() / w.max(1e-6);
                if q >= 1. { continue }
                // Hollow along its middle, where its rib is, ribs going out from that, its edge curled up.
                let rib = (1. - q * w / 0.035).max(0.) * 0.5 + (0.5 + 0.5 * ((along + q * 0.35) * 26.).cos()).powi(6) * 0.22 * (1. - q);
                top = (r(8), (0.50 + 0.38 * q * q + 0.12 * along * (r(10) - 0.5) - rib * 0.35).clamp(0.12, 1.), r(11));
            }
        }
    }
    (top.1, top.2)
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

/// Sheets of another stone through this one, as far apart as a cell: 1 in the middle of the nearest,
/// 0 half way to the next. `push`: how far they were folded here; `thick`: noise that swells them and lets them end.
/// Two lots lie a fifth of a right angle apart, so one runs into the other as veins do.
#[inline]
pub fn veins(p: V3, push: f32, thick: f32, seed: u32, tile: bool) -> f32 {
    let turn = unit(hash(3, 1, 4, seed)) * std::f32::consts::TAU;
    let (s, c) = turn.sin_cos();
    let mut most = 0f32;
    for (k, lean) in [(0i32, 0.62f32), (1, 0.98)] {
        // Slanting, never level nor upright.
        let d = [c * lean.sin(), s * lean.sin(), lean.cos()];
        // On a tile they go up by one a cell along both sides, which comes out even, and none is unlike the rest.
        let t = if tile { p[0] + p[1] * (1 - 2 * k) as f32 } else { (p[0] * d[0] + p[1] * d[1] + p[2] * d[2]) * if k == 0 { 1. } else { 0.8 } } + push + k as f32 * 0.37;
        let (sheet, x) = floor(t + 0.5);
        let own = if tile { 0.5 } else { unit(hash(sheet, k, 9, seed)) };
        let full = smooth_to((thick * if k == 0 { 0.35 } else { -0.35 } + own * 0.9 + 0.25 - k as f32 * 0.12) / 0.7);
        most = most.max((1. - (x - 0.5).abs() * 2. / (0.25 + 0.75 * full).max(0.05)).max(0.) * full.sqrt());
    }
    most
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

/// How round the head of the same brick is there: 1 in its middle, 0 at its joint.
pub fn head(p: [f32; 2], long: f32, shift: f32, seed: u32, rows: i32) -> f32 {
    let (row, y) = floor(p[1]);
    let row_in = round(row, rows);
    let by = if shift < 0. { unit(hash(row_in, 7, 1, seed)) } else { shift * (row_in.rem_euclid(2)) as f32 };
    let x = floor(p[0] / long + by).1;
    let [a, b] = [x, y].map(|t| 1. - (2. * t - 1.).powi(2));
    a.sqrt() * b.powf(0.7)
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

#[inline(always)]
fn smooth_to(t: f32) -> f32 {
    let t = t.clamp(0., 1.);
    t * t * (3. - 2. * t)
}

/// What a place of a log is: how dark its ring, whether a knot is there, and which way it was cut.
/// `p` along the log and across it; `tile`: how many metres until it is the same again, 0 for never.
/// Rings are wide and narrow by the year, wander with the noise, and bend round the knots.
/// How dark a log is so many years from its middle.
fn years(t: f32, seed: u32) -> f32 {
    let u = |a: i32, b: i32| unit(hash(a, b, 6, seed));
    let (n, f) = floor(t);
    let year = 0.5 + 0.5 * u(n, 9);
    let late = 0.72 + 0.16 * u(n, 10);
    // Pale spring wood that slowly darkens, a line of late wood, and soon pale again.
    let dark = (0.22 * f + 0.78 * smooth_to((f - late + 0.24) / 0.24)) * (1. - smooth_to((f - late) / (1. - late)));
    dark * year
}

/// The rings of one board on a sheet that comes round every `tile` metres along it: tall arches where the saw came near the
/// heart, straight lines beside them. `p` is along it and across from its middle.
pub fn sheet(p: V3, ring: f32, wild: f32, seed: u32, tile: f32) -> f32 {
    let u = |a: i32| unit(hash(a, 2, 6, seed));
    let n = |long: f32, wide: f32, k: u32| {
        let a = (tile / long).round().max(1.);
        smooth([p[0] / tile * a, p[1] / wide, k as f32 * 0.37], seed ^ (k * 977), [a as i32, 0, 0])
    };
    // How far off the heart it was sawn, and how deep under this face that lies as one goes along.
    let y = p[1] + (u(1) - 0.5) * ring * 16. + n(ring * 60., ring * 14., 1) * ring * 2.6 * wild;
    let z = ring * (3.2 + 3. * u(2)) + n(tile * 0.5, ring * 200., 2) * ring * 5.;
    years(y.hypot(z) / ring + (n(ring * 24., ring * 5., 3) * 0.42 + n(ring * 9., ring * 1.6, 4) * 0.14) * wild, seed)
}

pub fn log(p: V3, ring: f32, wild: f32, knots: f32, seed: u32, tile: f32) -> (f32, f32) {
    let u = |a: i32, b: i32| unit(hash(a, b, 6, seed));
    let mut t;
    let (mut most, mut knot) = (0f32, 0f32);
    if tile > 0. {
        // A sheet of it: straight rings that come out even, and wander by noise that does too.
        let rows = (tile / (ring * 2.2)).round().max(2.);
        let n = |long: f32, wide: f32, k: usize| {
            let (a, b) = ((tile / long).round().max(1.), (tile / wide).round().max(1.));
            let [v] = layer::<1>(&[[p[0] / tile * a; LANES], [p[1] / tile * b; LANES], [0.; LANES]], 0, seed ^ (k as u32 * 977), [a as i32, b as i32, 0]);
            v[0]
        };
        t = p[1] / tile * rows + (n(ring * 90., ring * 26., 1) * 3.6 + n(ring * 40., ring * 9., 2) * 0.7 + n(ring * 14., ring * 2., 3) * 0.16) * wild;
        // Which of the years this is has to come round as well.
        t = t.rem_euclid(rows);
    } else {
        let (a, r) = (u(1, 2) * std::f32::consts::TAU, ring * (5. + 7. * u(4, 5)));
        let bend = |k: u32, s: f32| smooth([p[0] / (ring * 55. * s), p[1] / (ring * 13. * s), p[2] / (ring * 13. * s)], seed ^ k, [0; 3]);
        let (y, z) = (p[1] - a.cos() * r + bend(11, 1.) * ring * 3.2 * wild, p[2] - a.sin() * r + bend(29, 1.) * ring * 3.2 * wild);
        // A year's line runs calm: with much small wander in it it is a crack.
        t = y.hypot(z) / ring + (0.75 * bend(3, 0.45) + 0.07 * bend(5, 0.12)) * wild;
        if knots > 0. {
            // A branch every so far up the log, straight out from its middle.
            let step = ring * 42.;
            let (i, _) = floor(p[0] / step);
            for i in i - 1..=i + 1 {
                if u(i, 21) >= knots {
                    continue;
                }
                let (way, at) = (u(i, 22) * std::f32::consts::TAU, (i as f32 + 0.2 + 0.6 * u(i, 23)) * step);
                let (c, s) = (way.cos(), way.sin());
                let far = y * c + z * s;
                if far <= 0. {
                    continue;
                }
                let r = ring * (1.1 + 1.9 * u(i, 24)) * (0.4 + 0.6 * (far / (ring * 9.)).min(1.));
                // Longer along the log than across it, as a cut through a branch that leans is.
                let d = ((p[0] - at - far * 0.25) * 0.8).hypot(z * c - y * s) / r * (1. + 0.18 * bend(41, 0.12));
                if d < 1. {
                    most = most.max(d);
                    knot = 1.;
                    t = d * (r / ring) * 1.7;
                } else {
                    t += 1.9 * (-(d - 1.) * 0.9).exp() * u(i, 25).max(0.4);
                    knot = knot.max((1. - (d - 1.) * 2.2).max(0.) * 0.6);
                }
            }
        }
    }
    (years(t, seed), if most > 0. { (1.15 - 0.35 * most).min(1.) } else { knot })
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

    fn richly(place: impl Fn(usize) -> V3, r: Rich, wrap: Wrap, n: usize) -> Vec<f32> {
        let mut out = vec![0.; n];
        rich(place, r, wrap, &mut out);
        out
    }

    #[test]
    fn rich_noise_has_one_spread_whatever_it_is_told() {
        for (octaves, gain, warp) in [(1, 0.5, 0.), (MOST, 0.5, 0.), (MOST, 0.8, 0.), (6, 0.65, 0.6)] {
            for wrap in [[0; 3], [40, 40, 0]] {
                // Over a flat side of a box, where a grid would show most.
                let v = richly(|i| [(i % 200) as f32 * 0.2, (i / 200) as f32 * 0.2, 0.], Rich { octaves, gain, warp, seed: 3, px: 1e-5 }, wrap, 40_000);
                let m = v.iter().sum::<f32>() / 4e4;
                let s = (v.iter().map(|x| (x - m).powi(2)).sum::<f32>() / 4e4).sqrt();
                assert!(m.abs() < 0.2 && (0.8..1.2).contains(&s), "{octaves} {gain} {warp} {wrap:?}: {m} {s}");
            }
        }
    }

    /// Rubbed streaks have one spread on every side of a thing, go on round a bend, and meet at the rim of a tile.
    #[test]
    fn strokes_lie_along_the_surface_and_meet_themselves() {
        let layers = [1f32, 0.6, 0.36];
        let whole = layers.iter().map(|x| x * x).sum::<f32>().sqrt();
        let one = |p: V3, n: V3, wrap: Wrap| { let mut out = [0f32]; strokes(|_| (p, n), &layers, 5, wrap, &mut out); out[0] };
        for n in [[0., 0., 1.], [0., -1., 0.], [0.6, 0., 0.8]] {
            let across: V3 = [n[2], 0., -n[0]];
            let v: Vec<f32> = (0..40_000).map(|i| {
                let (a, b) = ((i % 200) as f32 * 0.043, (i / 200) as f32 * 0.043);
                let (u, w) = if n[1] == 0. { (across, [0., 1., 0.]) } else { ([1., 0., 0.], [0., 0., 1.]) };
                one([0, 1, 2].map(|k| u[k] * a + w[k] * b), n, [0; 3]) / whole
            }).collect();
            let m = v.iter().sum::<f32>() / 4e4;
            let s = (v.iter().map(|x| (x - m).powi(2)).sum::<f32>() / 4e4).sqrt();
            assert!(m.abs() < 0.03 && (0.2..0.4).contains(&s), "{n:?}: {m} {s}");
        }
        let round = |t: f32, r: f32| one([r * t.sin(), 0.3, r * t.cos()], [t.sin(), 0., t.cos()], [0; 3]);
        assert!((0..600).all(|i| { let t = i as f32 * 0.01; (round(t, 1.) - round(t + 1e-4, 1.)).abs() < 0.03 }), "a step on a round side");
        let flat = |x: f32, y: f32| one([x, y, 0.], [0., 0., 1.], [3, 4, 0]);
        // A place is the same whoever is worked out beside it.
        let mut row = [0f32; 37];
        strokes(|i| ([i as f32 * 0.31, 0.7, 0.], [0., 0., 1.]), &layers, 5, [3, 4, 0], &mut row);
        assert!(row.iter().enumerate().all(|(i, x)| *x == flat(i as f32 * 0.31, 0.7)));
        assert!((0..200).all(|i| { let y = i as f32 * 0.02; (flat(0.2, y) - flat(3.2, y)).abs() < 0.03 && (flat(y, 0.4) - flat(y, 4.4)).abs() < 0.03 }), "a tile shows its rim");
    }

    #[test]
    fn rich_noise_meets_itself_and_fades_before_the_pixels() {
        let r = Rich { octaves: MOST, gain: 0.7, warp: 0.5, seed: 9, px: 0.002 };
        for wrap in [[1, 1, 0], [4, 6, 0], [3, 3, 0]] {
            let at = |dx: f32, dy: f32| richly(move |i| [0.3 + i as f32 * 0.011 + dx, i as f32 * 0.017 + dy, 0.], r, wrap, 400);
            let a = at(0., 0.);
            for b in [at(wrap[0] as f32, 0.), at(0., wrap[1] as f32)] {
                // The finest layer has a thousand cells a tile, so a place is only as exact as its number.
                assert!(a.iter().zip(&b).all(|(a, b)| (a - b).abs() < 0.02), "{wrap:?}");
            }
            let (g, c) = (|x: f32| grit([0.3 + x, 0.2, 0.], 0.6, 0.01, 4, wrap), |x: f32| crystals([0.3 + x, 0.2, 0.], 0.01, 4, wrap));
            assert!((g(0.) - g(wrap[0] as f32)).abs() < 1e-2 && (c(0.) - c(wrap[0] as f32)).abs() < 1e-2);
        }
        // Neighbours a pixel apart are never strangers, at any size of pixel.
        for px in [0.15f32, 0.05, 0.004] {
            let v = richly(|i| [i as f32 * px, 0.4, 0.7], Rich { px, warp: 0., gain: 0.5, ..r }, [0; 3], 4000);
            let step = (v.windows(2).map(|w| (w[1] - w[0]).powi(2)).sum::<f32>() / 4e3).sqrt();
            assert!(step < 0.6, "{px}: {step}");
        }
    }

    #[test]
    fn grit_is_grains_on_nothing() {
        let v: Vec<f32> = (0..40_000).map(|i| grit([(i % 200) as f32 * 0.1, (i / 200) as f32 * 0.1, 0.3], 0.5, 0.02, 1, [0; 3])).collect();
        let share = |f: &dyn Fn(f32) -> bool| v.iter().filter(|x| f(**x)).count() as f32 / 4e4;
        assert!(share(&|x| x == 0.5) > 0.4 && share(&|x| x < 0.4) > 0.015 && share(&|x| x > 0.6) > 0.015);
        assert!(v.iter().all(|x| (0. ..=1.).contains(x)));
        assert!((0..500).all(|i| grit([i as f32 * 0.1, 0., 0.], 0., 0.02, 1, [0; 3]) == 0.5));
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
            assert!((scratches([0.4, y], 0.05, 0.01, 0.9, 2, w) - scratches([0.4, y + 6.], 0.05, 0.01, 0.9, 2, w)).abs() < 1e-3);
        }
    }
}
