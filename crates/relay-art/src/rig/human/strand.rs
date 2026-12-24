//! A muscle under the skin: a long belly that lies on what is there already, from where it begins to
//! where it ends, as wide and as proud as it is at each place on it, falling to nothing at its edges
//! with a slope. So two that lie side by side have a furrow between them, as they have on a body.

use relay_mesh::math::{add, cross, dot, lerp, mul, sub, unit, V3};

/// One place on it: on the skin, the way across it, out of the skin, half its width, how proud it is,
/// and how far under the skin the middle of the limb is.
#[derive(Debug, Clone, Copy)]
pub struct Knot {
    pub at: V3,
    pub side: V3,
    pub out: V3,
    pub wide: f32,
    pub high: f32,
    pub deep: f32,
}

#[derive(Debug, Clone)]
pub struct Strand {
    pub knots: Vec<Knot>,
    /// 1 for an edge with a crease along it, 2 for one that fades.
    pub soft: f32,
}

impl Strand {
    /// Through places on the skin, each with the way out there, its width, height and depth.
    pub fn new(line: &[(V3, V3, f32, f32, f32)], soft: f32) -> Strand {
        let n = line.len();
        let knots = (0..n).map(|i| {
            let (at, out, wide, high, deep) = line[i];
            let along = sub(line[(i + 1).min(n - 1)].0, line[i.saturating_sub(1)].0);
            Knot { at, side: unit(cross(out, along)), out, wide: wide.max(1e-4), high, deep: deep.max(1e-3) }
        }).collect();
        Strand { knots, soft }
    }

    pub fn bounds(&self) -> (V3, V3) {
        self.knots.iter().fold(([f32::MAX; 3], [f32::MIN; 3]), |(a, b), k| (std::array::from_fn(|i| a[i].min(k.at[i] - k.wide * 1.2)), std::array::from_fn(|i| b[i].max(k.at[i] + k.wide * 1.2))))
    }

    /// How far out the skin stands for it at a place.
    pub fn at(&self, p: V3) -> f32 {
        let mut best = (f32::MAX, 0usize, 0f32);
        for (i, w) in self.knots.windows(2).enumerate() {
            let d = sub(w[1].at, w[0].at);
            let t = (dot(sub(p, w[0].at), d) / dot(d, d).max(1e-12)).clamp(0., 1.);
            let v = sub(p, lerp(w[0].at, w[1].at, t));
            let far = dot(v, v);
            if far < best.0 { best = (far, i, t) }
        }
        let (_, i, t) = best;
        let (a, b) = (&self.knots[i], &self.knots[i + 1]);
        let mix = |x: f32, y: f32| x + (y - x) * t;
        let v = sub(p, lerp(a.at, b.at, t));
        let u = dot(v, unit(lerp(a.side, b.side, t))) / mix(a.wide, b.wide);
        if u.abs() >= 1. { return 0. }
        // Past either end it is gone within its own width.
        let n = self.knots.len();
        let past = if t <= 0. && i == 0 || t >= 1. && i + 2 == n { let d = unit(sub(b.at, a.at)); (dot(v, d) / mix(a.wide, b.wide)).abs().min(1.) } else { 0. };
        // Of the skin it lies under, no lower than that curves away within its width, nor far over it: the other leg
        // is right over this one's inner side.
        let (up, wide) = (dot(v, unit(lerp(a.out, b.out, t))), mix(a.wide, b.wide));
        let low = (-up / (wide * (0.55 + 0.5 * wide / mix(a.deep, b.deep))) - 0.6) / 0.8;
        let over = (up / (1.2 * wide + 2. * mix(a.high, b.high).abs()) - 0.6) / 0.8;
        let here = 1. - low.max(over).clamp(0., 1.);
        mix(a.high, b.high) * (1. - u * u).powf(self.soft) * here * (2. - here) * (1. - past * past).powf(1.5)
    }

    pub fn across(&self) -> Strand {
        let m = |v: V3| [-v[0], v[1], v[2]];
        Strand { knots: self.knots.iter().map(|k| Knot { at: m(k.at), side: m(k.side), out: m(k.out), ..*k }).collect(), soft: self.soft }
    }
}

/// Numbers told at a few places, read smoothly between them: a curve through all that never swings far past.
pub fn curve<const N: usize>(at: &[[f32; N]], x: f32) -> [f32; N] {
    let n = at.len();
    let x = x.clamp(0., 1.) * (n - 1) as f32;
    let i = (x as usize).min(n - 2);
    let t = x - i as f32;
    std::array::from_fn(|k| {
        let get = |j: i64| at[j.clamp(0, n as i64 - 1) as usize][k];
        let (a, b, c, d) = (get(i as i64 - 1), get(i as i64), get(i as i64 + 1), get(i as i64 + 2));
        b + 0.5 * t * (c - a + t * (2. * a - 5. * b + 4. * c - d + t * (3. * (b - c) + d - a)))
    })
}

/// A place `far` out from the middle of a limb.
pub fn out(from: V3, way: V3, far: f32) -> V3 { add(from, mul(way, far)) }

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn it_is_proud_in_its_middle_and_nothing_past_its_edge() {
        let line: Vec<_> = (0..5).map(|i| ([0., 0., 0.05 * i as f32], [0., -1., 0.], 0.02, 0.01, 0.05)).collect();
        let s = Strand::new(&line, 1.);
        assert!((s.at([0., 0., 0.1]) - 0.01).abs() < 1e-6);
        assert!((s.at([0.01, 0., 0.1]) - 0.0075).abs() < 1e-6);
        assert_eq!(s.at([0.021, 0., 0.1]), 0.);
        assert_eq!(s.at([0., 0.06, 0.1]), 0., "the limb's other side");
        assert!((s.across().at([-0.01, 0., 0.1]) - 0.0075).abs() < 1e-6);
    }
}
