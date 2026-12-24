//! A place is looked at as an engine's camera or an eye does it: under trees it opens, on snow it closes, and not all the way,
//! so that night stays night. What it sees is measured on a small picture of the whole view: a part of it, or the same view
//! at another size, is as light as the whole.

use super::shoot::Film;

/// The longer side of the picture it is measured on, and its samples.
pub const LONG: u32 = 96;
pub const SAMPLES: u32 = 24;
/// How light a view is that is left as it is, in stops: a valley under a fair sky.
const MIDDLE: f32 = -2.6;
const BLOCK: usize = 3;

pub fn small(size: [u32; 2]) -> [u32; 2] {
    let long = size[0].max(size[1]).max(1) as f32;
    size.map(|s| ((s as f32 / long * LONG as f32).round() as u32).max(BLOCK as u32 * 2))
}

/// How many stops lighter it is to be shown, going `by` (0..1) of the way.
pub fn stops(f: &Film, exposure: f32, by: f32) -> f32 {
    let [w, h] = f.size;
    let (nx, ny) = (w / BLOCK, h / BLOCK);
    let mut of: Vec<(f32, f32)> = (0..nx * ny).map(|i| {
        let (x, y) = (i % nx, i / nx);
        let mut l = 0.;
        for k in 0..BLOCK * BLOCK {
            let c = f.light[(y * BLOCK + k / BLOCK) * w + x * BLOCK + k % BLOCK];
            l += (c[0] * 0.2126 + c[1] * 0.7152 + c[2] * 0.0722).max(0.);
        }
        // The middle counts most, and what is low a little more than the sky.
        let (u, v) = ((x as f32 + 0.5) / nx as f32 * 2. - 1., (y as f32 + 0.5) / ny as f32 * 2. - 1.);
        ((l / (BLOCK * BLOCK) as f32 * exposure).max(1e-6).log2(), (1. - 0.35 * (u * u + v * v)) * (1. + 0.3 * v))
    }).collect();
    of.sort_by(|a, b| a.0.total_cmp(&b.0));
    let all: f32 = of.iter().map(|o| o.1).sum();
    // Neither the darkest tenth nor what is brightest, the sun and a hole in the leaves.
    let (mut at, mut sum, mut much) = (0., 0., 0.);
    for (l, k) in of {
        if at >= all * 0.10 && at < all * 0.85 { sum += l * k; much += k }
        at += k;
    }
    if much <= 0. { return 0. }
    // In eighths, so that what draws it matters nothing.
    (((MIDDLE - sum / much) * by).clamp(-1.5, 3.) * 8.).round() / 8.
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_wood_is_opened_and_a_day_is_left() {
        let of = |ground: f32, sky: f32, share: f32| {
            let mut f = Film::empty(96);
            f.size = [96, 54];
            f.light = (0..96 * 54).map(|i| if ((i / 96) as f32) < 54. * share { [sky; 3] } else { [ground; 3] }).collect();
            stops(&f, 1., 0.5)
        };
        assert!(of(0.16, 0.4, 0.3).abs() < 0.3, "a day: {}", of(0.16, 0.4, 0.3));
        assert!(of(0.004, 0.5, 0.1) > 1.5, "a wood with a hole in it: {}", of(0.004, 0.5, 0.1));
        assert!(of(0.9, 0.9, 0.3) < -0.7, "snow: {}", of(0.9, 0.9, 0.3));
        assert!(of(0.00001, 0.0001, 0.3) == 3., "night stays night");
    }
}
