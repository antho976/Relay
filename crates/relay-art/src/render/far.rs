//! The air of a wide view: what is far off fades into the sky behind it, and mist lies in the low places
//! with its billows, its shadows and the sun in it.
//!
//! A picture's near haze ([`super::volume`]) hangs in a ball round its subject and is worked out with the
//! lamps it has. This one has no end and one sun, so it is worked out once, on a net of the eye's own whose
//! depths lie farther apart the farther off they are, and is then only read.

use super::eye::Eye;
use super::scene::Scene;
use super::sky::{AirAsk, Weather};
use crate::fluid::flow::{Look, Stir};
use crate::fluid::four::F4;
use rayon::prelude::*;
use relay_mesh::math::{add, dot, mul, sub, unit, V3};

pub struct Far {
    eye: Eye,
    n: [usize; 3],
    near: f32,
    far: f32,
    /// From the eye to each depth: the light sent on to it, and how much of what is there gets through.
    /// The first of all the air, the second of the mist alone: what is seen past the end of everything is the
    /// sky, which has the air before it already.
    all: Vec<[f32; 4]>,
    mist: Vec<[f32; 4]>,
}

/// What light is like that has come through leaves.
const LEAF: V3 = [0.92, 1., 0.55];

/// How uneven mist is, and what it is made of.
struct Mist {
    ask: AirAsk,
    level: f32,
    billows: f32,
    stir: Stir,
    /// Spray and mist that hang at a place: where, how far round, how much.
    spray: Vec<(V3, f32, f32)>,
}

/// What a net is worked out from: here, or by the graphics card, which does the same with its numbers.
pub struct Net {
    n: [usize; 3],
    near: f32,
    far: f32,
    /// The lowest ground there is.
    low: f32,
    mist: Mist,
    /// The sky's sun, which way it is, and the light of all the rest.
    sun: V3,
    way: V3,
    shade: V3,
    /// Of each column the sky's own edge that way, and the blue of what air is before it.
    skies: Vec<[V3; 2]>,
}

impl Net {
    #[allow(clippy::too_many_arguments)]
    /// `low` the lowest ground there is, `near` and `far` how far off the first and the last thing is.
    pub fn new(w: &Weather, ask: &AirAsk, eye: &Eye, size: [u32; 2], low: f32, [near, far]: [f32; 2], fine: f32, spray: &[(V3, f32, f32)]) -> Net {
        let across = ((size[0].min(1920) as f32 / 9.) * fine).clamp(24., 214.) as usize;
        let n = [across, (across as f32 * size[1] as f32 / size[0] as f32).ceil().clamp(12., 214.) as usize, (84. * fine).max(30.) as usize];
        let far = far.max(10.);
        let near = near.clamp(far * 1e-3, far * 0.2);
        let mist = Mist { ask: ask.clone(), level: ask.level.unwrap_or(low), billows: ask.billows.unwrap_or(ask.mist.max(4.) * 5.), stir: Stir::new(w.ask.seed ^ 0x6d69_7374), spray: spray.to_vec() };
        let skies = (0..n[0] * n[1]).into_par_iter().with_min_len(64).map(|c| {
            let d = down(eye, n, c).0;
            [w.edge(d), w.open(unit([d[0], d[1], 0.45]))]
        }).collect();
        Net { n, near, far, low, mist, sun: w.sun, way: w.way, shade: w.shade, skies }
    }

    /// Whether light falls into it in shafts: found by luck, and evened out.
    #[cfg(feature = "gpu")]
    pub(super) fn shafts(&self) -> bool {
        self.mist.ask.rays > 0.
    }

    /// Its numbers as gpu/wgsl/far.wgsl reads them, but for where its lists lie; and the lists: the whirls of its
    /// mist, its spray, and the skies of its columns.
    #[cfg(feature = "gpu")]
    #[allow(clippy::type_complexity)]
    pub(super) fn parts(&self) -> ([usize; 3], [u32; 32], &[[f32; 4]], Vec<[f32; 5]>, &[[V3; 2]]) {
        let (m, a) = (&self.mist, &self.mist.ask);
        let mut o = [0u32; 32];
        (0..3).for_each(|k| o[k] = self.n[k] as u32);
        for (o, x) in o[4..].iter_mut().zip([self.near, self.far, 1. / a.far, self.low, a.rays, a.mist, m.level, a.uneven, a.flat, a.thick, m.billows]) {
            *o = x.to_bits();
        }
        o[19] = m.spray.len() as u32;
        for (at, v) in [(16, self.way), (20, self.sun), (24, self.shade), (28, a.color.unwrap_or([1.; 3]))] {
            (0..3).for_each(|k| o[at + k] = v[k].to_bits());
        }
        (self.n, o, m.stir.cells(), m.spray.iter().map(|(c, r, much)| [c[0], c[1], c[2], *r, *much]).collect(), &self.skies)
    }
}

/// Which way a column of a net goes and how much farther it is along it than along the view, and how far aside it is for
/// a flat eye.
fn down(eye: &Eye, n: [usize; 3], c: usize) -> (V3, f32, [f32; 2]) {
    let (sx, sy) = eye.slope(((c % n[0]) as f32 + 0.5) / n[0] as f32, ((c / n[0]) as f32 + 0.5) / n[1] as f32);
    let slant = if eye.flat { 1. } else { (1. + sx * sx + sy * sy).sqrt() };
    let d = if eye.flat { mul(eye.back, -1.) } else { unit(add(mul(eye.back, -1.), add(mul(eye.right, sx), mul(eye.up, sy)))) };
    (d, slant, [sx, sy])
}

impl Mist {
    /// What a metre of it stops at a place.
    fn at(&self, p: V3) -> f32 {
        self.low(p) + self.spray(p)
    }

    fn spray(&self, p: V3) -> f32 {
        let mut sum = 0.;
        for (c, r, much) in &self.spray {
            let d = sub(p, *c);
            // Spray rises: higher than it goes down, and thinner there. A bank of mist as wide as a field lies on it.
            let e = [d[0], d[1], d[2] * if d[2] > 0. { 0.8 + 3.2 * crate::sculpt::grid::smoothstep(8., 60., *r) } else { 1.6 }];
            let q = dot(e, e) / (r * r);
            if q >= 1. { continue }
            let k = 3.4 / r;
            let a = self.stir.at([p[0] * k, p[1] * k, p[2] * k * 0.8]);
            let b = self.stir.at([p[0] * k * 2.6 + a[0] * 0.5, p[1] * k * 2.6 + 4.1, p[2] * k * 2.2]);
            let t = ((1. - q) * (1. - q) + 0.42 * a[2] + 0.28 * b[0] - 0.12).max(0.) * (1. - q);
            sum += much * t * 1.6 / r;
        }
        sum
    }

    fn low(&self, p: V3) -> f32 {
        if self.ask.mist <= 0. { return 0. }
        let up = p[2] - self.level;
        if up > self.ask.mist * 6. { return 0. }
        let k = 3.2 / self.billows;
        let q = [p[0] * k, p[1] * k, p[2] * k * 1.6];
        let a = self.stir.at(q);
        let b = self.stir.at([q[0] * 2.3 + a[0] * 0.6 + 5.2, q[1] * 2.3 + a[1] * 0.6, q[2] * 2.3]);
        let c = self.stir.at([q[0] * 5.1 + b[0] * 0.5, q[1] * 5.1 + b[1] * 0.5 + 3.1, q[2] * 5.1]);
        let wave = a[2] * 0.6 + b[0] * 0.42 + c[1] * 0.2;
        // Its top rises and falls; one that lies flat has a top like water, the other thins out upward.
        let top = self.ask.mist * (1. + self.ask.uneven * wave * (0.9 - 0.6 * self.ask.flat));
        let soft = (-(up / top.max(0.1)).max(0.) * std::f32::consts::LN_2 * 1.6).exp();
        let edge = (self.ask.mist * 0.22).max(0.5);
        let level = crate::sculpt::grid::smoothstep(edge, -edge, up - top);
        let thick = soft + (level - soft) * self.ask.flat;
        // Over it hang sheets of it, one above another, torn and thin: cold air lies in layers.
        let l = self.stir.at([q[0] * 0.55 + 9.3, q[1] * 0.55, 2.7]);
        let mut sheets = 0.;
        for (j, high) in [1.8f32, 3.1, 4.6].into_iter().enumerate() {
            let t = (up / self.ask.mist - high - 0.45 * l[(j + 1) % 3] - 0.10 * b[j]) / (0.10 + 0.03 * high);
            sheets += (-t * t).exp() * crate::sculpt::grid::smoothstep(-0.10, 0.45, l[j] + 0.30 * a[j]);
        }
        let thick = thick + sheets * 0.8 * self.ask.uneven * (1. - self.ask.flat);
        // Two thirds are hidden in as far as one sees.
        // It gathers in banks, and between two the ground lies open: a film of one thickness has no place and no size.
        let g = self.stir.at([q[0] * 0.31 + 2.1, q[1] * 0.31 + 7.7, 1.3]);
        let bank = 0.10 + 1.75 * crate::sculpt::grid::smoothstep(-0.30, 0.42, g[0] + 0.35 * a[1]);
        let thick = thick * (1. + self.ask.uneven * (1. - self.ask.flat) * (bank - 1.));
        thick * (1. + self.ask.uneven * (1. - self.ask.flat * 0.6) * (b[1] * 0.8 + c[0] * 0.4)).max(0.05) / self.ask.thick
    }
}

impl Far {
    #[allow(clippy::too_many_arguments)]
    /// `low` the lowest ground there is, `near` and `far` how far off the first and the last thing is.
    pub fn new(scene: &Scene, w: &Weather, ask: &AirAsk, eye: &Eye, size: [u32; 2], low: f32, [near, far]: [f32; 2], fine: f32, spray: &[(V3, f32, f32)]) -> Far {
        let Net { n, near, far, mist, skies, .. } = Net::new(w, ask, eye, size, low, [near, far], fine, spray);
        let mut f = Far { eye: eye.clone(), n, near, far, all: Vec::new(), mist: Vec::new() };
        let clean = 1. / ask.far;
        let tint = ask.color.unwrap_or([1.; 3]);
        type Row = Vec<[f32; 4]>;
        let cols: Vec<(Row, Row)> = (0..n[0] * n[1]).into_par_iter().with_min_len(8).map(|c| {
            let (d, slant, [sx, sy]) = down(eye, n, c);
            let from = if eye.flat { add(eye.at, add(mul(eye.right, sx), mul(eye.up, sy))) } else { eye.at };
            let cos = dot(d, w.way);
            let [edge, blue] = skies[c];
            // Mist throws most of what comes on ahead, and is seen by light from every side besides.
            let ahead = 0.55 * hg(0.72, cos) + 0.45 * hg(0.0, cos);
            // What comes into the shade of a hill has been thrown about before: it has no way it goes, and none of the glow round the sun.
            let round = hg(0.0, cos);
            let (mut a, mut b) = (Vec::with_capacity(n[2] + 1), Vec::with_capacity(n[2] + 1));
            let (mut la, mut ta, mut lb, mut tb) = ([0f32; 3], [1f32; 3], [0f32; 3], 1f32);
            a.push([0., 0., 0., 1.]);
            b.push([0., 0., 0., 1.]);
            let mut lit = 1f32;
            // How much of the sky each place sees: one look up a place, another way each time, and what was found before it.
            let (cx, cy) = ((c % n[0]) as f32, (c / n[0]) as f32);
            let up = |p: V3, z: f32| -> f32 {
                let a = std::f32::consts::TAU * (cx * 0.381_966 + cy * 0.245_122_3 + z * 0.618_034).fract();
                let h = 0.45 + 0.5 * (cx * 0.569_840_3 + cy * 0.754_877_7 + z * 0.414_213_6).fract();
                let r = (1. - h * h).sqrt();
                scene.passes(p, [a.cos() * r, a.sin() * r, h], f32::MAX, 0., |_| false) as u32 as f32
            };
            let mut open = if ask.rays > 0. { (0..4).map(|k| up(from, k as f32 + 0.5)).sum::<f32>() / 4. } else { 1. };
            for z in 0..n[2] {
                let (t0, t1) = (f.deep(z as f32), f.deep(z as f32 + 1.));
                let u = 0.15 + 0.7 * ((c % n[0]) as f32 * 0.754_877_7 + (c / n[0]) as f32 * 0.569_840_3 + z as f32 * 0.618_034).fract();
                let go = (t1 - t0) * slant;
                // Light is looked for anywhere in a step, or shafts would have steps; what hangs there is taken in its middle, or it would be in dots.
                let p = add(from, mul(d, (t0 + (t1 - t0) * u) * slant));
                if ask.rays > 0. {
                    let sun = if w.way[2] <= 0. { 0. } else { scene.passes(p, w.way, f32::MAX, 0., |_| false) as u32 as f32 };
                    // One look a place is rough: what was found before it counts too.
                    lit = lit * 0.45 + sun * 0.55;
                    open = open * 0.75 + up(p, z as f32) * 0.25;
                }
                let sky = 1. - ask.rays * (1. - open);
                let sun = 1. - ask.rays * (1. - lit);
                let t = (t0 + t1) / 2. * slant;
                let p = add(from, mul(d, t));
                // Clean air is thinner higher up, as slowly as hills are high.
                let c0 = clean * (-(p[2] - low).max(0.) / 1400.).exp();
                let m = mist.at(p);
                let deep = 1. - (-t * clean).exp();
                // Near by it is blue, far off it is the sky's own edge.
                let some: V3 = std::array::from_fn(|k| (blue[k] * (1. - deep * lit) + edge[k] * deep * lit) * (0.42 + 0.58 * sun) * (0.25 + 0.75 * sky));
                // Under leaves it has what comes through them and off the ground.
                let whole: V3 = std::array::from_fn(|k| (w.sun[k] * ((lit * ahead + (sun - lit) * round) * 0.92 + (1. - sky) * 0.012 * LEAF[k]) + w.shade[k] * (0.86 * sky + 0.17 * (1. - sky) * LEAF[k])) * tint[k]);
                const BY: V3 = [0.78, 1., 1.42];
                for k in 0..3 {
                    let e = c0 * BY[k] + m;
                    let gone = 1. - (-e * go).exp();
                    la[k] += ta[k] * gone * (some[k] * c0 * BY[k] + whole[k] * m) / e.max(1e-12);
                    ta[k] *= 1. - gone;
                    let gone = 1. - (-m * go).exp();
                    lb[k] += tb * gone * whole[k];
                }
                tb *= (-m * go).exp();
                a.push([la[0], la[1], la[2], (ta[0] * ta[1] * ta[2]).cbrt()]);
                b.push([lb[0], lb[1], lb[2], tb]);
            }
            (a, b)
        }).collect();
        let w0 = n[0] * n[1];
        f.all = (0..w0 * (n[2] + 1)).into_par_iter().map(|i| cols[i % w0].0[i / w0]).collect();
        f.mist = (0..w0 * (n[2] + 1)).into_par_iter().map(|i| cols[i % w0].1[i / w0]).collect();
        if ask.rays > 0. { [&mut f.all, &mut f.mist].into_iter().for_each(|v| evened(v, [n[0], n[1]])) }
        f
    }

    /// How far off along the view a depth of the net is.
    fn deep(&self, z: f32) -> f32 {
        let u = z / self.n[2] as f32;
        // Even steps near by, then each so many times the last.
        let k = (self.far / self.near).ln();
        self.near * ((u * k).exp() - 1.) + self.near * u
    }

    fn at(&self, deep: f32) -> f32 {
        // The way back, by halves: it only rises.
        let (mut a, mut b) = (0f32, self.n[2] as f32);
        for _ in 0..12 {
            let m = (a + b) / 2.;
            if self.deep(m) < deep { a = m } else { b = m }
        }
        (a + b) / 2.
    }

    /// Along the eye's ray to what it met `far` on (or to the end of all things): how much gets through, and
    /// the light the air adds.
    pub fn along(&self, o: V3, d: V3, far: f32) -> (f32, V3) {
        let end = far >= self.far * 50.;
        let n = [self.n[0], self.n[1], self.n[2] + 1];
        let sum = |p: V3, z: f32| {
            let [x, y] = self.eye.see(p);
            Look::new(if end { &self.mist } else { &self.all }, n).at4(F4::of(&[x * n[0] as f32, y * n[1] as f32, z + 0.5, 0.])).to()
        };
        let deep = |p: V3| -dot(sub(p, self.eye.at), self.eye.back);
        let p = add(o, mul(d, if end { self.far } else { far }));
        let v = sum(p, if end { self.n[2] as f32 } else { self.at(deep(p)) });
        // One that has come through a leaf or a pane has had what is before that already.
        let from = deep(o);
        let had = if from > self.near * 0.5 { sum(o, self.at(from)) } else { [0., 0., 0., 1.] };
        let k = had[3].max(1e-4);
        ((v[3] / k).clamp(0., 1.), std::array::from_fn(|i| ((v[i] - had[i]) / k).max(0.)))
    }

    pub fn bytes(&self) -> usize {
        self.all.len() * 32
    }
}

/// Each place of a net with those beside it at its depth: what luck there was in one column's looks goes.
fn evened(v: &mut Vec<[f32; 4]>, [w, h]: [usize; 2]) {
    let mut old = v.clone();
    for (by, n) in [(1, w), (w, h), (1, w), (w, h)] {
        std::mem::swap(v, &mut old);
        v.par_iter_mut().with_min_len(4096).enumerate().for_each(|(i, o)| {
            let q = i / by % n;
            let (a, b) = (if q > 0 { i - by } else { i }, if q + 1 < n { i + by } else { i });
            *o = std::array::from_fn(|k| old[i][k] * 0.5 + (old[a][k] + old[b][k]) * 0.25);
        });
    }
}

fn hg(g: f32, cos: f32) -> f32 {
    let d = (1. + g * g - 2. * g * cos).max(1e-4);
    (1. - g * g) / (4. * std::f32::consts::PI * d * d.sqrt())
}
