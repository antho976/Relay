//! Local exposure: a dark foreground under a bright sky is opened and the sky held, as an engine and an eye do it. What is
//! light and dark over a large part of the picture is brought nearer to the middle; what is fine keeps all its contrast.

use super::shoot::Film;
use relay_mesh::math::V3;
use rayon::prelude::*;

/// What the light is brought toward: a grey in the middle.
const MIDDLE: f32 = -2.474;
/// How much light one step of the net's third way is, in stops.
const STEP: f32 = 1.;
const LOW: f32 = -14.;
const STEPS: usize = 26;

fn stops(l: V3, exposure: f32) -> f32 {
    ((l[0] * 0.2126 + l[1] * 0.7152 + l[2] * 0.0722) * exposure).max(1e-6).log2().clamp(LOW, LOW + STEP * (STEPS - 1) as f32 - 0.01)
}

/// `by`: 0 not at all, 1 all that is large as light as the middle. `long`: the longer side of the whole picture.
pub fn even(f: &mut Film, by: f32, exposure: f32, long: f32) {
    let [w, h] = f.size;
    let cell = (long / 28.).max(4.);
    let (nx, ny) = ((w as f32 / cell).ceil() as usize + 2, (h as f32 / cell).ceil() as usize + 2);
    // A net over the picture and over its light: means are taken among what is near in both, so no edge has a halo.
    let mut net = vec![[0f32; 2]; nx * ny * STEPS];
    for (i, l) in f.light.iter().enumerate() {
        let there = 1. - f.clear[i].clamp(0., 1.);
        if there <= 0.01 { continue }
        let s = stops(*l, exposure);
        let (x, y, z) = (((i % w) as f32 + 0.5) / cell + 0.5, ((i / w) as f32 + 0.5) / cell + 0.5, (s - LOW) / STEP);
        let to = &mut net[(y as usize * nx + x as usize) * STEPS + (z + 0.5) as usize];
        to[0] += s * there;
        to[1] += there;
    }
    // Spread: one step each way over the picture twice, and over the light.
    for stride in [STEPS, nx * STEPS, STEPS, nx * STEPS, 1, 1] {
        let old = net.clone();
        let n = match stride { 1 => STEPS, s if s == STEPS => nx, _ => ny };
        net.par_iter_mut().enumerate().for_each(|(i, to)| {
            let at = i / stride % n;
            let (a, b) = (if at > 0 { old[i - stride] } else { [0.; 2] }, if at + 1 < n { old[i + stride] } else { [0.; 2] });
            *to = std::array::from_fn(|k| 0.25 * a[k] + 0.5 * old[i][k] + 0.25 * b[k]);
        });
    }
    f.light.par_iter_mut().enumerate().for_each(|(i, l)| {
        let s = stops(*l, exposure);
        let q = [((i % w) as f32 + 0.5) / cell, ((i / w) as f32 + 0.5) / cell, (s - LOW) / STEP];
        let at = q.map(|x| x.floor());
        let part: V3 = std::array::from_fn(|k| q[k] - at[k]);
        let mut sum = [0f32; 2];
        for k in 0..8 {
            let on = [k & 1, k >> 1 & 1, k >> 2];
            let c: [usize; 3] = std::array::from_fn(|k| at[k] as usize + on[k]);
            let Some(v) = net.get((c[1].min(ny - 1) * nx + c[0].min(nx - 1)) * STEPS + c[2].min(STEPS - 1)) else { continue };
            let share: f32 = (0..3).map(|k| if on[k] == 1 { part[k] } else { 1. - part[k] }).product();
            (0..2).for_each(|k| sum[k] += v[k] * share);
        }
        if sum[1] <= 1e-6 { return }
        // Dark is opened, and by no more than two stops; what is bright is held a little less than that.
        let off = sum[0] / sum[1] - MIDDLE;
        let to = if off < 0. { (-off * by).min(2.2) } else { -(off * by * 0.7).min(1.6) };
        *l = l.map(|x| x * to.exp2());
    });
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_dark_foreground_is_opened_and_keeps_its_grain() {
        // Sky over ground, 64 to 1, the ground in fine stripes.
        let (w, h) = (128, 96);
        let mut f = Film::empty(w);
        f.size = [w, h];
        f.light = (0..w * h).map(|i| if i / w < h / 2 { [0.8; 3] } else if i % 2 == 0 { [0.0150; 3] } else { [0.0100; 3] }).collect();
        f.clear = vec![0.; w * h];
        even(&mut f, 0.5, 1., w as f32);
        let row = |y: usize| (f.light[y * w + 60][0], f.light[y * w + 61][0]);
        let ((a, b), (near, _)) = (row(80), row(h / 2 + 1));
        assert!(a > 0.015 * 2. && a < 0.015 * 5., "opened {a}");
        assert!((a / b - 1.5).abs() < 0.06, "its stripes are as they were: {}", a / b);
        assert!((near / a - 1.).abs() < 0.08, "no halo along the edge: {near} beside {a}");
        assert!(f.light[10 * w + 60][0] < 0.8, "the sky is held");
    }
}
