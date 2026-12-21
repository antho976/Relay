//! Numbers for the paths: each pair of choices along a path takes its own scrambled Sobol sequence
//! (Burley, "Practical Hash-based Owen Scrambling"), so a pixel's samples are spread evenly in every
//! pair and a picture gets clean sooner than with random numbers. Seeded by pixel: the same picture
//! every time, however the work was shared between threads.

use std::f32::consts::TAU;

/// Most samples a pixel can take: the sequence repeats after them.
pub const MOST: u32 = 1 << 14;

#[derive(Clone, Copy)]
pub struct Sampler {
    seed: u32,
    index: u32,
    pair: u32,
}

pub fn hash(mut x: u32) -> u32 {
    x ^= x >> 16;
    x = x.wrapping_mul(0x7feb_352d);
    x ^= x >> 15;
    x = x.wrapping_mul(0x846c_a68b);
    x ^ (x >> 16)
}

/// Owen's scrambling of a number whose bits are turned round.
fn scramble(mut x: u32, seed: u32) -> u32 {
    x = x.wrapping_add(seed);
    x ^= x.wrapping_mul(0x6c50_b47c);
    x ^= x.wrapping_mul(0xb82f_1e52);
    x ^= x.wrapping_mul(0xc7af_e638);
    x ^ x.wrapping_mul(0x8d22_f6e6)
}

/// Sobol's second dimension; the first is the index with its bits turned round.
fn second(mut i: u32) -> u32 {
    let (mut v, mut out) = (1u32 << 31, 0);
    while i != 0 {
        if i & 1 == 1 {
            out ^= v;
        }
        i >>= 1;
        v ^= v >> 1;
    }
    out
}

/// A number from 0 to just under 1.
fn unit(x: u32) -> f32 {
    (x >> 8) as f32 * (1. / 16_777_216.)
}

impl Sampler {
    pub fn new(x: u32, y: u32, seed: u32, index: u32) -> Sampler {
        Sampler { seed: hash(x ^ hash(y ^ hash(seed))), index, pair: 0 }
    }

    pub fn two(&mut self) -> [f32; 2] {
        self.pair += 1;
        let s = hash(self.seed ^ self.pair.wrapping_mul(0x9e37_79b9));
        let i = scramble(self.index.reverse_bits(), s).reverse_bits() & (MOST - 1);
        // A turned index is the first dimension; the scramble works on turned bits too.
        let x = scramble(i, hash(s ^ 0x51ab_c04d)).reverse_bits();
        let y = scramble(second(i).reverse_bits(), hash(s ^ 0xa3c5_9ac3)).reverse_bits();
        [unit(x), unit(y)]
    }

    pub fn one(&mut self) -> f32 {
        self.two()[0]
    }
}

/// A point of the unit disc, evenly.
pub fn disc([a, b]: [f32; 2]) -> [f32; 2] {
    let (r, (sin, cos)) = (a.sqrt(), (b * TAU).sin_cos());
    [r * cos, r * sin]
}

/// A way out from a flat surface, as much as each is worth to a matte one.
pub fn cosine(u: [f32; 2]) -> [f32; 3] {
    let [x, y] = disc(u);
    [x, y, (1. - x * x - y * y).max(0.).sqrt()]
}

pub fn ball([a, b]: [f32; 2]) -> [f32; 3] {
    let z = 1. - 2. * a;
    let (r, (sin, cos)) = ((1. - z * z).max(0.).sqrt(), (b * TAU).sin_cos());
    [r * cos, r * sin, z]
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_pixels_samples_are_spread_evenly_in_every_pair() {
        // Sixteen samples put one in each square of 4 by 4, in any pair, from any power of two on.
        for (pixel, start) in [(0, 0), (7, 0), (3, 16), (991, 240)] {
            for pair in 0..12 {
                let mut hit = [0; 16];
                for i in start..start + 16 {
                    let mut s = Sampler::new(pixel, 5, 1, i);
                    let mut u = [0.; 2];
                    (0..=pair).for_each(|_| u = s.two());
                    assert!(u.iter().all(|x| (0. ..1.).contains(x)));
                    hit[(u[0] * 4.) as usize * 4 + (u[1] * 4.) as usize] += 1;
                }
                assert_eq!(hit, [1; 16], "pixel {pixel} pair {pair}");
            }
        }
        assert_ne!(Sampler::new(1, 2, 0, 0).two(), Sampler::new(2, 1, 0, 0).two());
    }
}
