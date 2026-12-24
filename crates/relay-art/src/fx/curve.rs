//! A smooth way through places, with two ways across it that do not twist: what goes along something goes by it.

use super::noise::{square, step};
use relay_mesh::math::{add, cross, dot, len, mul, sub, unit, V3};

pub struct Curve {
    at: Vec<V3>,
    /// Along it, and the two across.
    ways: Vec<[V3; 3]>,
    pub long: f32,
}

impl Curve {
    /// `bend`: how far its middle hangs down, in parts of its length, of one between two places.
    pub fn new(places: &[V3], bend: f32) -> Curve {
        const FINE: usize = 160;
        let mut p: Vec<V3> = places.to_vec();
        p.dedup_by(|a, b| len(sub(*a, *b)) < 1e-6);
        if p.len() < 2 {
            let q = p.first().copied().unwrap_or([0.; 3]);
            p = vec![q, add(q, [0., 0., -1e-3])];
        }
        let straight = len(sub(p[p.len() - 1], p[0]));
        let n = p.len();
        // Through each place, its slope there that of the line between those beside it.
        let raw = |t: f32| -> V3 {
            let x = t * (n - 1) as f32;
            let i = (x as usize).min(n - 2);
            let f = x - i as f32;
            let g = |k: isize| -> V3 { let k = i as isize + k; if k < 0 { sub(mul(p[0], 2.), p[1]) } else if k as usize >= n { sub(mul(p[n - 1], 2.), p[n - 2]) } else { p[k as usize] } };
            let (a, b, c, d) = (g(-1), g(0), g(1), g(2));
            // Evenly even where some places are close and others far apart.
            let (l0, l1, l2) = (len(sub(b, a)).max(1e-6), len(sub(c, b)).max(1e-6), len(sub(d, c)).max(1e-6));
            let m1: V3 = std::array::from_fn(|k| ((b[k] - a[k]) / l0 * l1 + (c[k] - b[k]) / l1 * l0) / (l0 + l1) * l1);
            let m2: V3 = std::array::from_fn(|k| ((c[k] - b[k]) / l1 * l2 + (d[k] - c[k]) / l2 * l1) / (l1 + l2) * l1);
            let (f2, f3) = (f * f, f * f * f);
            std::array::from_fn(|k| b[k] * (2. * f3 - 3. * f2 + 1.) + m1[k] * (f3 - 2. * f2 + f) + c[k] * (3. * f2 - 2. * f3) + m2[k] * (f3 - f2))
        };
        let fine: Vec<V3> = (0..=FINE * 2).map(|i| { let t = i as f32 / (FINE * 2) as f32; let q = raw(t); [q[0], q[1], q[2] - bend * straight * 4. * t * (1. - t)] }).collect();
        // The same at even steps of its length.
        let mut sums = vec![0f32];
        for w in fine.windows(2) {
            sums.push(sums[sums.len() - 1] + len(sub(w[1], w[0])));
        }
        let long = sums[sums.len() - 1].max(1e-6);
        let at: Vec<V3> = (0..=FINE).map(|i| {
            let s = long * i as f32 / FINE as f32;
            let k = sums.partition_point(|x| *x < s).clamp(1, fine.len() - 1);
            let f = ((s - sums[k - 1]) / (sums[k] - sums[k - 1]).max(1e-12)).clamp(0., 1.);
            add(fine[k - 1], mul(sub(fine[k], fine[k - 1]), f))
        }).collect();
        let along = |i: usize| unit(sub(at[(i + 1).min(FINE)], at[i.saturating_sub(1)]));
        let mut ways = Vec::with_capacity(FINE + 1);
        let mut u = square(along(0)).0;
        for i in 0..=FINE {
            let t = along(i);
            let v = sub(u, mul(t, dot(u, t)));
            u = if len(v) > 1e-4 { unit(v) } else { square(t).0 };
            ways.push([t, u, cross(t, u)]);
        }
        Curve { at, ways, long }
    }

    /// A place on it, 0 to 1 along, and the ways there.
    #[inline]
    pub fn at(&self, s: f32) -> (V3, [V3; 3]) {
        let n = self.at.len() - 1;
        let x = s.clamp(0., 1.) * n as f32;
        let i = (x as usize).min(n - 1);
        let f = x - i as f32;
        (add(self.at[i], mul(sub(self.at[i + 1], self.at[i]), f)), self.ways[if f < 0.5 { i } else { i + 1 }])
    }

    /// `x` and `y` across from a place on it.
    #[inline]
    pub fn beside(&self, s: f32, x: f32, y: f32) -> V3 {
        let n = self.at.len() - 1;
        let t = s.clamp(0., 1.) * n as f32;
        let i = (t as usize).min(n - 1);
        let f = t - i as f32;
        let (p, w, z) = (self.at(s).0, &self.ways[i], &self.ways[i + 1]);
        std::array::from_fn(|k| p[k] + (w[1][k] + (z[1][k] - w[1][k]) * f) * x + (w[2][k] + (z[2][k] - w[2][k]) * f) * y)
    }
}

/// 0 at both ends, 1 from `a` on to `b` before the end.
#[inline]
pub fn ends(s: f32, a: f32, b: f32) -> f32 {
    step(0., a, s) * step(0., b, 1. - s)
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_curve_goes_through_its_places_at_an_even_pace() {
        let p = [[0., 0., 2.], [0.4, 0., 1.9], [1.5, 0.5, 1.], [1.5, 2.5, 0.]];
        let c = Curve::new(&p, 0.);
        for q in p {
            assert!((0..=400).map(|i| len(sub(c.at(i as f32 / 400.).0, q))).fold(9f32, f32::min) < 0.02, "{q:?}");
        }
        let steps: Vec<f32> = (0..80).map(|i| len(sub(c.at((i + 1) as f32 / 80.).0, c.at(i as f32 / 80.).0))).collect();
        assert!(steps.iter().all(|s| (s * 80. / c.long - 1.).abs() < 0.03), "{steps:?}");
        // Its ways across are square to it and turn no more than it does.
        assert!((0..80).all(|i| { let (a, b) = (c.at(i as f32 / 80.).1, c.at((i + 1) as f32 / 80.).1); dot(a[0], a[1]).abs() < 1e-3 && dot(a[1], b[1]) > 0.98 }));
        // One that hangs is lowest in its middle.
        let h = Curve::new(&[[0., 0., 1.], [2., 0., 1.]], 0.2);
        assert!((h.at(0.5).0[2] - 0.6).abs() < 0.01 && h.at(1.).0 == [2., 0., 1.]);
    }
}
