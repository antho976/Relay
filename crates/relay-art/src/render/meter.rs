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

/// What it came to.
#[derive(Debug, Clone, Copy, Default, PartialEq)]
pub struct Look {
    /// How many stops lighter all of it is shown.
    pub stops: f32,
    /// How much more dark and bright parts are brought together ([`super::local`]): where the ground is dark and the sky over it
    /// is not, opening all of it far enough would leave the sky white.
    pub hold: f32,
}

/// How bright a sky may get by it, in stops.
const SKY: f32 = 1.;

/// How it is to be shown, going `by` (0..1) of the way.
pub fn look(f: &Film, exposure: f32, by: f32) -> Look {
    let [w, h] = f.size;
    let (nx, ny) = (w / BLOCK, h / BLOCK);
    // Of each block how light it is, how much it counts, and how much of it is things, not sky.
    let mut of: Vec<[f32; 3]> = (0..nx * ny).map(|i| {
        let (x, y) = (i % nx, i / nx);
        let (mut l, mut there) = (0., 0.);
        for k in 0..BLOCK * BLOCK {
            let at = (y * BLOCK + k / BLOCK) * w + x * BLOCK + k % BLOCK;
            let c = f.light[at];
            l += (c[0] * 0.2126 + c[1] * 0.7152 + c[2] * 0.0722).max(0.);
            there += f.subject.get(at).map_or(1., |s| s.clamp(0., 1.));
        }
        // The middle counts most, and what is low a little more than what is high.
        let (u, v) = ((x as f32 + 0.5) / nx as f32 * 2. - 1., (y as f32 + 0.5) / ny as f32 * 2. - 1.);
        let n = (BLOCK * BLOCK) as f32;
        [(l / n * exposure).max(1e-6).log2(), (1. - 0.35 * (u * u + v * v)) * (1. + 0.3 * v), there / n]
    }).collect();
    of.sort_by(|a, b| a[0].total_cmp(&b[0]));
    // Neither the darkest tenth nor what is brightest, the sun and a hole in the leaves.
    let mean = |k: &dyn Fn(&[f32; 3]) -> f32| {
        let all: f32 = of.iter().map(k).sum();
        let (mut at, mut sum, mut much) = (0., 0., 0.);
        for o in &of {
            let k = k(o);
            if at >= all * 0.10 && at < all * 0.85 { sum += o[0] * k; much += k }
            at += k;
        }
        (much > 0.).then(|| (sum / much, all))
    };
    let Some((_, all)) = mean(&|o| o[1]) else { return Look::default() };
    // One looks at what is there: half a picture of bright sky does not make a dark valley bright. With next to nothing there, at the sky.
    let ground = mean(&|o| o[1] * o[2]).filter(|g| g.1 > all * 0.12);
    let sky = mean(&|o| o[1] * (1. - o[2])).filter(|s| s.1 > all * 0.05);
    let part = if ground.is_some() { 0.8 } else { 0. };
    let Some((seen, _)) = mean(&|o| o[1] * (1. - part * (1. - o[2]))) else { return Look::default() };
    // In eighths, so that what draws it matters nothing.
    let eighths = |x: f32| (x * 8.).round() / 8.;
    let mut stops = eighths(((MIDDLE - seen) * by).clamp(-1.5, 3.));
    if let Some((s, _)) = sky.filter(|_| ground.is_some() && stops > 0.) { stops = stops.min(eighths(SKY - s).max(0.)) }
    let hold = match (ground, sky) { (Some((g, _)), Some(_)) => ((MIDDLE - g - stops - 1.5) * 0.16 * by).clamp(0., 0.3), _ => 0. };
    Look { stops, hold: (hold * 40.).round() / 40. }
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
            f.subject = (0..96 * 54).map(|i| if ((i / 96) as f32) < 54. * share { 0. } else { 1. }).collect();
            look(&f, 1., 0.5).stops
        };
        assert!(of(0.16, 0.4, 0.3).abs() < 0.3, "a day: {}", of(0.16, 0.4, 0.3));
        assert!(of(0.004, 0.5, 0.1) > 1.5, "a wood with a hole in it: {}", of(0.004, 0.5, 0.1));
        assert!(of(0.9, 0.9, 0.3) < -0.7, "snow: {}", of(0.9, 0.9, 0.3));
        assert!(of(0.00001, 0.0001, 0.3) == 3., "night stays night");
        // A dark valley under a pale sky that is half of the picture: opened as if the sky were a hole, until the sky would be white.
        assert!(of(0.004, 0.3, 0.5) > 2., "a valley in the shade: {}", of(0.004, 0.3, 0.5));
        assert!(of(0.004, 1., 0.5) == 1., "its sky is not washed out: {}", of(0.004, 1., 0.5));
    }
}
