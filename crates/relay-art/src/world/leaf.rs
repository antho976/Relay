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

    /// An ivy's: five lobes with a round hollow between each two, a vein to the tip of each, the blade raised where two of them meet.
    pub fn ivy(&self, l: &mut Leaves) {
        // Its lobes go back past its stalk, and its picture with them.
        let put = |l: &mut Leaves, t: f64, x: f64, z: f64| { let (i, [_, v]) = self.put(l, t, x, z); (i, [((t + BEHIND) / (1. + BEHIND)) as f32, v]) };
        // No two have the same edge, nor the two halves of one.
        let odd = |k: usize, s: f64| ((self.own as f64 * 53.1 + k as f64 * 2.7 + s) * 0.618_034).fract() - 0.5;
        let mid = [(0., 0.), (0.25, 0.012), (0.50, 0.010), (0.75, 0.)].map(|(t, z)| put(l, t, 0., z));
        let tip = put(l, 1., 0., -0.02);
        for s in [1f64, -1.] {
            let edge: [(u32, [f32; 2]); 15] = std::array::from_fn(|i| {
                let (t, x, z) = [(-0.09, 0.08, 0.02), (-0.12, 0.20, 0.03), (-0.08, 0.32, 0.01), (0.00, 0.425, -0.04), (0.085, 0.365, 0.01), (0.155, 0.305, 0.045), (0.245, 0.325, 0.04), (0.36, 0.425, 0.0), (0.475, 0.505, -0.045), (0.500, 0.405, 0.0), (0.480, 0.29, 0.04), (0.500, 0.205, 0.055), (0.60, 0.185, 0.04), (0.75, 0.145, 0.015), (0.89, 0.072, -0.005)][i];
                put(l, t + 0.022 * odd(i, s), (x + 0.026 * odd(i + 20, s)) * s, z + 0.022 * odd(i + 40, s))
            });
            let (low, out) = (put(l, 0., 0.21 * s, -0.005), put(l, 0.24, 0.25 * s, 0.));
            let [b, m1, m2, m3] = mid;
            let e = edge;
            for f in [[b, e[0], e[1]], [b, e[1], low], [low, e[1], e[2]], [low, e[2], e[3]], [low, e[3], e[4]], [low, e[4], e[5]], [low, e[5], out], [b, low, out], [out, e[5], e[6]], [out, e[6], e[7]], [out, e[7], e[8]], [out, e[8], e[9]], [out, e[9], e[10]],
                [out, e[10], e[11]], [b, out, m1], [m1, out, e[11]], [m1, e[11], m2], [m2, e[11], e[12]], [m2, e[12], m3], [m3, e[12], e[13]], [m3, e[13], e[14]], [m3, e[14], tip]] {
                self.tri(l, if s < 0. { [f[0], f[2], f[1]] } else { f });
            }
        }
    }
}

/// A fern's leaf as it is: a rib with a blade along it cut into rounded lobes nearly down to the rib, each joined to the next, that grow
/// shorter to its end, all of it hanging a little.
#[allow(clippy::too_many_arguments)]
pub fn pinna(l: &mut Leaves, at: D3, dir: D3, up: D3, [long, wide]: [f64; 2], n: usize, lit: D3, wind: [f32; 2], own: f32, luck: f64) {
    let side = way(outer(dir, up));
    let droop = 0.22 + 0.30 * luck;
    let pitch = long / n as f64;
    let put = |l: &mut Leaves, t: f64, out: D3, uv: [f32; 2], tilt: f64| {
        let p = plus(plus(at, plus(times(dir, long * t), times(up, -droop * long * t * t))), out);
        let i = l.k.blown(small(p), wind[0] + (wind[1] - wind[0]) * t.clamp(0., 1.) as f32);
        l.ways.push(small(way(plus(plus(plus(up, times(dir, 2. * droop * t + tilt)), times(lit, 0.6)), times(out, 0.35 / wide)))));
        (i, uv)
    };
    let end = put(l, 1.02, [0.; 3], [1., 0.5], 0.);
    for s in [1f64, -1.] {
        let mut next = end;
        for i in (0..n).rev() {
            let t = (i as f64 + 0.35) / n as f64;
            let k = ((i as f64 * 7.3 + s * 2.1 + luck * 31.) * 0.618_034).fract();
            let w = wide * (1. - 0.80 * t.powf(1.5)) * if i == 0 { 0.8 } else { 1. } * (0.90 + 0.20 * k);
            // Out from the rib and forward, the end of each bent down, some more than others.
            let go = way(plus(times(side, s), times(dir, 0.30 + 0.40 * t)));
            let lobe = |out: f64, on: f64, z: f64| plus(plus(times(go, w * out), times(dir, pitch * on)), times(up, w * z));
            let c = put(l, t, [0.; 3], [0., 0.5], 0.);
            let e = [(0.26, -0.46, 0.05, 0.10), (0.70, -0.40, 0.05, 0.08), (1., 0.12, -0.10 - 0.18 * k, 0.5), (0.74, 0.42, 0.03, 0.92), (0.28, 0.52, 0.03, 0.90)].map(|(o, a, z, v)| put(l, t, lobe(o, a, z), [o as f32, v], (v as f64 - 0.5) * 0.9));
            for f in [[c, e[0], e[1]], [c, e[1], e[2]], [c, e[2], e[3]], [c, e[3], e[4]], [c, e[4], next]] {
                let f = if s < 0. { [f[0], f[2], f[1]] } else { f };
                l.k.tri(f.map(|x| x.0), f.map(|x| x.1));
                l.own.push(own);
            }
            next = c;
        }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    /// How many pieces the triangles are in, those that share a point being one.
    fn pieces(l: &Leaves) -> usize {
        let mut to: Vec<usize> = (0..l.k.p.len()).collect();
        fn root(to: &[usize], mut i: usize) -> usize { while to[i] != i { i = to[i] } i }
        for t in &l.k.tris { for k in 1..3 { let (a, b) = (root(&to, t[0] as usize), root(&to, t[k] as usize)); to[a] = b } }
        let mut all: Vec<usize> = l.k.tris.iter().flatten().map(|i| root(&to, *i as usize)).collect();
        all.sort_unstable();
        all.dedup();
        all.len()
    }

    #[test]
    fn a_ferns_lobes_hang_together_and_an_ivys_edge_has_round_hollows() {
        let mut l = Leaves::default();
        pinna(&mut l, [0.; 3], [1., 0., 0.], [0., 0., 1.], [0.2, 0.02], 12, [0., 0., 1.], [0., 0.1], 0.4, 0.5);
        assert_eq!(pieces(&l), 1);
        assert_eq!(l.k.tris.len(), l.own.len());
        let mut l = Leaves::default();
        Lies { at: [0.; 3], dir: [1., 0., 0.], up: [0., 0., 1.], size: [0.1, 0.1], curl: [0.; 3], lit: [0., 0., 1.], wind: [0., 0.1], own: 0.3 }.ivy(&mut l);
        assert_eq!(pieces(&l), 1);
        // No triangle is turned over: it is one blade.
        let up = |t: &[u32; 3]| { let [a, b, c] = t.map(|i| l.k.p[i as usize]); (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]) };
        let first = up(&l.k.tris[0]).signum();
        assert!(l.k.tris.iter().all(|t| up(t).signum() == first), "{:?}", l.k.tris.iter().map(up).collect::<Vec<_>>());
    }
}
