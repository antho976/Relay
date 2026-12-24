//! Lines of ink on a flat panel: strokes that grow thicker and thinner, drawn into a picture of how
//! far every place is from them and how high the relief stands there.

use rayon::prelude::*;

pub type P = [f32; 2];

pub fn add(a: P, b: P) -> P { [a[0] + b[0], a[1] + b[1]] }
pub fn sub(a: P, b: P) -> P { [a[0] - b[0], a[1] - b[1]] }
pub fn mul(a: P, k: f32) -> P { [a[0] * k, a[1] * k] }
pub fn dot(a: P, b: P) -> f32 { a[0] * b[0] + a[1] * b[1] }
pub fn len(a: P) -> f32 { a[0].hypot(a[1]) }
pub fn unit(a: P) -> P { let l = len(a); if l > 1e-12 { mul(a, 1. / l) } else { [1., 0.] } }
/// A quarter round to the left.
pub fn left(a: P) -> P { [-a[1], a[0]] }
pub fn way(a: f32) -> P { [a.cos(), a.sin()] }
pub fn lerp(a: P, b: P, t: f32) -> P { [a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t] }

/// A line through points, each with half its width there. One on a higher level passes over what
/// was drawn before it, with a gap beside it, as one strand of a knot does over another.
#[derive(Debug, Clone, Default)]
pub struct Stroke {
    pub at: Vec<(P, f32)>,
    pub over: bool,
}

impl Stroke {
    pub fn even(points: impl IntoIterator<Item = P>, half: f32) -> Stroke {
        Stroke { at: points.into_iter().map(|p| (p, half)).collect(), over: false }
    }

    /// Its width from `a` at its start to `b` at its end.
    pub fn taper(points: Vec<P>, a: f32, b: f32) -> Stroke {
        let n = points.len().max(2) as f32 - 1.;
        Stroke { at: points.into_iter().enumerate().map(|(i, p)| (p, a + (b - a) * i as f32 / n)).collect(), over: false }
    }

    pub fn dot(at: P, r: f32) -> Stroke {
        Stroke { at: vec![(at, r), (at, r)], over: false }
    }

    /// A leaf from its stalk to its tip, bent to one side by `bend` of its length.
    pub fn leaf(from: P, to: P, half: f32, bend: f32) -> Stroke {
        let side = mul(left(sub(to, from)), bend);
        let at = (0..=8).map(|i| {
            let t = i as f32 / 8.;
            // Widest a third of the way, and to a point.
            let w = (t.powf(0.6) * (1. - t).powf(0.9) * 2.1).min(1.);
            (add(lerp(from, to, t), mul(side, 4. * t * (1. - t))), half * w.max(0.06))
        }).collect();
        Stroke { at, over: false }
    }

    pub fn mapped(&self, f: impl Fn(P) -> P, wide: f32) -> Stroke {
        Stroke { at: self.at.iter().map(|(p, w)| (f(*p), w * wide)).collect(), over: self.over }
    }
}

/// What was drawn on a panel.
#[derive(Debug, Clone, Default)]
pub struct Drawn {
    pub lo: P,
    pub cell: f32,
    pub n: [usize; 2],
    /// Metres outside the nearest line, less than 0 inside it; no more than `reach`.
    pub off: Vec<f32>,
    /// How high the line stands: 1 on the crest of a full one, 0 beside it.
    pub crest: Vec<f32>,
    /// Metres inside of where the ground is cut down for it, less than 0 outside.
    pub ground: Vec<f32>,
    pub reach: f32,
}

/// A piece of a line: its ends, how wide it is at each, and whether it goes over what it crosses.
type Bit = (P, P, f32, f32, bool);

impl Drawn {
    pub fn new(lo: P, hi: P, cell: f32, reach: f32) -> Drawn {
        let n = [0, 1].map(|k| ((hi[k] - lo[k]) / cell).ceil().max(1.) as usize + 1);
        Drawn { lo, cell, n, off: vec![reach; n[0] * n[1]], crest: vec![0.; n[0] * n[1]], ground: vec![-reach; n[0] * n[1]], reach }
    }

    pub fn bytes(&self) -> usize {
        self.off.len() * 12
    }

    fn mix(&self, v: &[f32], p: P, out: f32) -> f32 {
        let x = (p[0] - self.lo[0]) / self.cell;
        let y = (p[1] - self.lo[1]) / self.cell;
        if !(x >= 0. && y >= 0. && x <= (self.n[0] - 1) as f32 && y <= (self.n[1] - 1) as f32) {
            return out;
        }
        let (i, j) = ((x as usize).min(self.n[0].saturating_sub(2)), (y as usize).min(self.n[1].saturating_sub(2)));
        let (fx, fy) = (x - i as f32, y - j as f32);
        let g = |i: usize, j: usize| v[j.min(self.n[1] - 1) * self.n[0] + i.min(self.n[0] - 1)];
        (g(i, j) * (1. - fx) + g(i + 1, j) * fx) * (1. - fy) + (g(i, j + 1) * (1. - fx) + g(i + 1, j + 1) * fx) * fy
    }

    pub fn off(&self, p: P) -> f32 { self.mix(&self.off, p, self.reach) }
    pub fn crest(&self, p: P) -> f32 { self.mix(&self.crest, p, 0.) }
    pub fn ground(&self, p: P) -> f32 { self.mix(&self.ground, p, -self.reach) }

    /// Draws strokes in their order. `full` is half the width of a line that stands to its full height.
    pub fn draw(&mut self, strokes: &[Stroke], full: f32, gap: f32) {
        const BAND: usize = 48;
        let (w, h, cell, lo, reach) = (self.n[0], self.n[1], self.cell, self.lo, self.reach);
        // The pieces of line that touch each band of rows, in order.
        let mut bands: Vec<Vec<Bit>> = vec![Vec::new(); h.div_ceil(BAND)];
        for s in strokes {
            for k in s.at.windows(2) {
                let ((a, ra), (b, rb)) = (k[0], k[1]);
                let far = ra.max(rb) + reach;
                let (y0, y1) = ((a[1].min(b[1]) - far - lo[1]) / cell, (a[1].max(b[1]) + far - lo[1]) / cell);
                if y1 < 0. || y0 > h as f32 || !(y0.is_finite() && y1.is_finite()) { continue }
                let (from, to) = (y0.max(0.) as usize / BAND, (y1 as usize).min(h - 1) / BAND);
                bands[from..=to].iter_mut().for_each(|x| x.push((a, b, ra, rb, s.over)));
            }
        }
        self.off.par_chunks_mut(w * BAND).zip(self.crest.par_chunks_mut(w * BAND)).zip(&bands).enumerate().for_each(|(band, ((off, crest), segs))| {
            let rows = off.len() / w;
            for (a, b, ra, rb, over) in segs {
                let far = ra.max(*rb) + reach;
                let x0 = ((a[0].min(b[0]) - far - lo[0]) / cell).max(0.) as usize;
                let x1 = (((a[0].max(b[0]) + far - lo[0]) / cell).max(0.) as usize).min(w - 1);
                let y0 = (((a[1].min(b[1]) - far - lo[1]) / cell).max(0.) as usize).max(band * BAND);
                let y1 = (((a[1].max(b[1]) + far - lo[1]) / cell).max(0.) as usize).min(band * BAND + rows - 1);
                let e = sub(*b, *a);
                let long = dot(e, e);
                for y in y0..=y1 {
                    let row = (y - band * BAND) * w;
                    for x in x0..=x1.max(x0).min(w - 1) {
                        let p = [lo[0] + x as f32 * cell, lo[1] + y as f32 * cell];
                        let d = sub(p, *a);
                        let u = if long > 1e-14 { dot(d, e) / long } else { 0. };
                        let t = u.clamp(0., 1.);
                        let r = ra + (rb - ra) * t;
                        let q = sub(d, mul(e, t));
                        let from = len(q);
                        let i = row + x;
                        if *over && (0. ..=1.).contains(&u) && from < r + gap {
                            (off[i], crest[i]) = (from - r, 0.);
                        }
                        let o = from - r;
                        if o < off[i] { off[i] = o }
                        if o < 0. {
                            let c = (1. - (from / r).powi(2)).sqrt() * (r / full).min(1.).sqrt();
                            if c > crest[i] { crest[i] = c }
                        }
                    }
                }
            }
        });
    }
}

/// Random numbers, the same each time.
pub struct Dice(u64);

impl Dice {
    pub fn new(seed: u32) -> Dice {
        Dice((seed as u64).wrapping_mul(0x9e37_79b9_7f4a_7c15) ^ 0x5851_f42d_4c95_7f2d)
    }

    pub fn roll(&mut self) -> f32 {
        self.0 = self.0.wrapping_add(0x9e37_79b9_7f4a_7c15);
        let mut z = self.0;
        z = (z ^ (z >> 30)).wrapping_mul(0xbf58_476d_1ce4_e5b9);
        z = (z ^ (z >> 27)).wrapping_mul(0x94d0_49bb_1331_11eb);
        ((z ^ (z >> 31)) >> 40) as f32 / (1u64 << 24) as f32
    }

    pub fn from(&mut self, a: f32, b: f32) -> f32 { a + (b - a) * self.roll() }
}
