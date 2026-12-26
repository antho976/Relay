//! Leaves that are looked at from near by: an outline of their own, veins that are its lowest lines with the blade
//! raised between them, curled each in its own way, and lit by how they lie.

use super::tree::Leaves;
use crate::model::curve::{outer, plus, small, times, way};
use relay_mesh::math::D3;

/// Half its outline from its stalk to its tip: how far along, how far out.
pub const HEART: &[[f64; 2]] = &[[0., 0.05], [0.05, 0.34], [0.20, 0.50], [0.42, 0.47], [0.66, 0.29], [0.86, 0.11], [1., 0.]];

/// How far behind its stalk an ivy leaf's lobes go, as a part of its length.
pub const BEHIND: f64 = 0.12;

/// How one lies: where its stalk ends, the way it points, the way its face looks, how long and how wide, how much it is
/// bent along itself, rolled across and twisted.
#[derive(Clone, Copy)]
pub struct Lies {
    pub at: D3,
    pub dir: D3,
    pub up: D3,
    pub size: [f64; 2],
    pub curl: [f64; 3],
    /// The light on it as a part of the whole plant.
    pub lit: D3,
    pub wind: [f32; 2],
    pub own: f32,
}

impl Lies {
    /// A place on it, `t` along and `x` across, `z` over its face, and how it looks there.
    fn put(&self, l: &mut Leaves, t: f64, x: f64, z: f64) -> (u32, [f32; 2]) {
        let side = way(outer(self.dir, self.up));
        let up = way(outer(side, self.dir));
        let ([long, wide], [bow, roll, twist]) = (self.size, self.curl);
        let (sn, cs) = (twist * t).sin_cos();
        let z = z * long - bow * t * t * long + roll * x * x * wide * 1.6;
        let (y, z) = (x * wide * cs, z + x * wide * sn);
        let p = plus(self.at, plus(times(self.dir, long * t), plus(times(side, y), times(up, z))));
        let n = way(plus(plus(up, times(self.dir, 1.6 * bow * t)), times(side, -(2.6 * roll * x + sn))));
        let i = l.k.blown(small(p), self.wind[0] + (self.wind[1] - self.wind[0]) * t.max(0.) as f32);
        l.ways.push(small(way(plus(times(n, 1.), times(self.lit, 0.55)))));
        (i, [t, 0.5 + x].map(|v| v.clamp(0., 1.) as f32))
    }

    /// One number for the whole leaf: wind moves it by that, and a leaf of two numbers comes apart along its veins.
    fn tri(&self, l: &mut Leaves, t: [(u32, [f32; 2]); 3]) {
        l.k.tri(t.map(|x| x.0), t.map(|x| x.1));
        l.own.push(self.own);
    }

    /// A leaf with one vein down its middle and the outline given.
    pub fn broad(&self, l: &mut Leaves, line: &[[f64; 2]]) {
        let rows: Vec<[(u32, [f32; 2]); 3]> = line.iter().map(|[t, w]| [self.put(l, *t, -w, 0.10 * w), self.put(l, *t, 0., 0.), self.put(l, *t, *w, 0.10 * w)]).collect();
        for r in rows.windows(2) {
            let ([a, b, c], [d, e, f]) = (r[0], r[1]);
            for t in [[a, e, b], [a, d, e], [b, f, c], [b, e, f]] { self.tri(l, t) }
        }
    }

    /// An ivy's: five lobes, a vein to the tip of each, the blade raised where two of them meet.
    pub fn ivy(&self, l: &mut Leaves) {
        // Its lobes go back past its stalk, and its picture with them.
        let put = |l: &mut Leaves, t: f64, x: f64, z: f64| { let (i, [_, v]) = self.put(l, t, x, z); (i, [((t + BEHIND) / (1. + BEHIND)) as f32, v]) };
        let (b, m, tip) = (put(l, 0., 0., 0.), put(l, 0.48, 0., 0.01), put(l, 1., 0., -0.02));
        for s in [1f64, -1.] {
            let v = [(-0.11, 0.16, 0.03), (-0.07, 0.31, 0.02), (0.00, 0.42, -0.04), (0.12, 0.35, 0.05), (0.26, 0.44, 0.03), (0.47, 0.51, -0.04), (0.47, 0.34, 0.03), (0.43, 0.20, 0.06), (0.62, 0.20, 0.03), (0.82, 0.09, 0.0)].map(|(t, x, z)| put(l, t, x * s, z));
            let mut f = vec![[b, v[0], v[1]], [b, v[1], v[2]], [b, v[2], v[3]], [b, v[3], v[4]], [b, v[4], v[5]], [b, v[5], v[6]], [b, v[6], v[7]], [b, v[7], m], [m, v[7], v[8]], [m, v[8], v[9]], [m, v[9], tip]];
            if s < 0. { f.iter_mut().for_each(|t| t.swap(1, 2)) }
            for t in f { self.tri(l, t) }
        }
    }
}

/// A fern's leaf as it is: a rib, small leaves in two rows along it that grow shorter to its end, all of it hanging a little.
#[allow(clippy::too_many_arguments)]
pub fn pinna(l: &mut Leaves, at: D3, dir: D3, up: D3, [long, wide]: [f64; 2], n: usize, lit: D3, wind: [f32; 2], own: f32, luck: f64) {
    let side = way(outer(dir, up));
    let droop = 0.22 + 0.30 * luck;
    let on = |t: f64| plus(at, plus(times(dir, long * t), times(up, -droop * long * t * t)));
    for i in 0..n {
        let t = (i as f64 + 0.55) / n as f64;
        let w = wide * (1. - 0.86 * t.powf(1.4)) * if i == 0 { 0.8 } else { 1. };
        let u = [wind[0] + (wind[1] - wind[0]) * t as f32, wind[1]];
        let face = way(plus(up, times(dir, 2. * droop * t)));
        for s in [1., -1.] {
            let k = ((i as f64 * 7.3 + s * 2.1 + luck * 31.) * 0.618_034).fract();
            let to = way(plus(plus(times(side, s), times(dir, 0.42 + 0.5 * t)), times(face, 0.30 * (k - 0.62))));
            l.leaf(on(t - 0.4 / n as f64), to, face, [w * (0.9 + 0.2 * k), long / n as f64 * 1.42], 0.42, false, lit, u, own, true);
        }
    }
    l.leaf(on(1. - 0.5 / n as f64), way(plus(dir, times(up, -droop * 1.6))), up, [wide * 0.34, long / n as f64], 0.2, false, lit, wind, own, true);
}
