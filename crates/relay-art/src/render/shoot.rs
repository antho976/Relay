//! A picture from its paths: more of them where it is not yet clean, then cleaned, then given the
//! range of a screen.

use super::eye::Eye;
use super::material::to_srgb;
use super::sample::{Sampler, MOST};
use super::scene::Scene;
use super::trace::Rules;
use rayon::prelude::*;
use relay_mesh::math::{dot, mul, V3};
use std::time::Instant;

const TILE: usize = 16;

#[derive(Debug, Clone)]
pub struct Shot {
    pub size: [u32; 2],
    /// Most samples a pixel.
    pub samples: u32,
    /// The error at which a part of the picture is done, as a share of a screen's range.
    pub noise: f32,
    /// Stop here, done or not. A picture that stops by the clock is not the same twice.
    pub until: Option<Instant>,
    pub seed: u32,
    pub rules: Rules,
    /// What light is made larger by before it is measured for noise.
    pub exposure: f32,
    /// It is to be cleaned: a part that is one plain surface needs less, as its neighbours help it.
    pub clean: bool,
}

/// What the paths brought, a pixel each, before it is cleaned.
#[derive(Debug, Clone)]
pub struct Film {
    pub size: [usize; 2],
    pub light: Vec<V3>,
    /// The light's variance, of its mean.
    pub spread: Vec<f32>,
    pub clear: Vec<f32>,
    pub subject: Vec<f32>,
    pub shade: Vec<[f32; 2]>,
    /// The variance of how much of that gets there.
    pub doubt: Vec<f32>,
    pub color: Vec<V3>,
    pub normal: Vec<V3>,
    pub glow: Vec<V3>,
    /// How unsure the colour, the way and how much is clear are: glass shows many things at one pixel.
    pub unsure: Vec<[f32; 3]>,
    /// Samples a pixel, on average and at most.
    pub mean: f32,
    pub top: u32,
    /// The error left, of the whole and of the worst part, as a share of a screen's range.
    pub noise: f32,
    pub worst: (f32, [u32; 2]),
    /// Every part got as clean as asked before its samples or the time ran out.
    pub done: bool,
    pub late: bool,
}

#[derive(Clone, Copy, Default)]
struct Sum {
    light: V3,
    square: f32,
    clear: f32,
    subject: f32,
    shade: [f32; 2],
    color: V3,
    normal: V3,
    glow: V3,
    squares: [f32; 3],
    /// Of the floor's light: as it is squared, times as it would be, and that squared.
    shades: [f32; 3],
}

struct Tile {
    x: usize,
    y: usize,
    wide: usize,
    px: Vec<Sum>,
    n: u32,
    error: f32,
}

fn lum(c: V3) -> f32 {
    c[0] * 0.2126 + c[1] * 0.7152 + c[2] * 0.0722
}

/// How much a screen changes for a change in light, at this light.
fn seen_as(l: f32) -> f32 {
    // Past white there is nothing left to see.
    if l > 2. { 0.15 } else { 0.4545 * l.max(0.02).powf(-0.545) }
}

/// A place in a pixel and a little over its edge, most often near its middle.
fn tent(u: f32) -> f32 {
    if u < 0.5 { (2. * u).sqrt() - 1. } else { 1. - (2. - 2. * u).sqrt() }
}

impl Tile {
    fn more(&mut self, scene: &Scene, eye: &Eye, shot: &Shot, count: u32) {
        let [w, h] = shot.size.map(|s| s as f32);
        for (i, s) in self.px.iter_mut().enumerate() {
            let (x, y) = ((self.x + i % self.wide) as u32, (self.y + i / self.wide) as u32);
            for k in self.n..self.n + count {
                let mut r = Sampler::new(x, y, shot.seed, k);
                let [a, b] = r.two();
                let (o, d) = eye.ray((x as f32 + 0.5 + tent(a)) / w, (y as f32 + 0.5 + tent(b)) / h, || r.two());
                let mut got = scene.path(o, d, &shot.rules, &mut r);
                if !got.light.iter().all(|x| x.is_finite()) {
                    continue;
                }
                // Past all a screen or a halo shows, more is only a jagged edge and specks.
                let top = got.light[0].max(got.light[1]).max(got.light[2]) * shot.exposure;
                if top > 10. {
                    got.light = mul(got.light, 10. / top);
                }
                let l = lum(got.light);
                for k in 0..3 {
                    s.light[k] += got.light[k];
                    s.color[k] += got.color[k];
                    s.normal[k] += got.normal[k];
                    s.glow[k] += got.glow[k];
                }
                s.square += l * l;
                s.squares = [s.squares[0] + dot(got.color, got.color), s.squares[1] + dot(got.normal, got.normal), s.squares[2] + got.clear * got.clear];
                s.clear += got.clear;
                s.subject += got.subject;
                let [a, b] = got.shade;
                s.shade = [s.shade[0] + a, s.shade[1] + b];
                s.shades = [s.shades[0] + a * a, s.shades[1] + a * b, s.shades[2] + b * b];
            }
        }
        self.n += count;
        // The worst quarter speaks for the tile: a speck in a corner is not lost in the rest.
        let high = self.px.len() / self.wide;
        let mut part = [(0f32, 0f32); 4];
        for (i, s) in self.px.iter().enumerate() {
            let e = s.error(self.n, shot.exposure);
            let q = &mut part[(i % self.wide * 2 / self.wide) + (i / self.wide * 2 / high.max(1)).min(1) * 2];
            *q = (q.0 + e * e, q.1 + 1.);
        }
        self.error = part.iter().filter(|p| p.1 > 0.).map(|p| (p.0 / p.1).sqrt()).fold(0., f32::max);
        if shot.clean && self.px.iter().all(|s| s.plain(self.n)) {
            self.error /= 1.4;
        }
    }
}

impl Sum {
    /// Every sample met the same colour, facing the same way: no edge, no glass, nothing fine.
    fn plain(&self, n: u32) -> bool {
        let k = 1. / n as f32;
        let sure = |all: V3, squared: f32| squared * k - dot(all, all) * k * k < 2e-3;
        sure(self.color, self.squares[0]) && sure(self.normal, self.squares[1])
    }

    fn spread(&self, n: u32) -> f32 {
        let n = n.max(2) as f32;
        let m = lum(self.light) / n;
        ((self.square / n - m * m).max(0.)) / (n - 1.)
    }

    fn error(&self, n: u32, exposure: f32) -> f32 {
        let l = lum(self.light) / n.max(1) as f32 * exposure;
        let light = self.spread(n).sqrt() * exposure * seen_as(l);
        // A shadow on nothing is noise too.
        light + self.doubt().sqrt() * 0.7
    }

    /// The variance of how much of the floor's light gets there.
    fn doubt(&self) -> f32 {
        let ([a, b], [aa, ab, bb]) = (self.shade, self.shades);
        if b <= 0. {
            return 0.;
        }
        let k = a / b;
        ((aa - 2. * k * ab + k * k * bb) / (b * b)).max(0.)
    }
}

/// Follows paths until every part is as clean as asked, or its samples or the time are spent.
pub fn shoot(scene: &Scene, eye: &Eye, shot: &Shot) -> Film {
    let [w, h] = shot.size.map(|s| s as usize);
    let most = shot.samples.clamp(1, MOST);
    let mut tiles: Vec<Tile> = (0..h.div_ceil(TILE) * w.div_ceil(TILE)).map(|i| {
        let (x, y) = (i % w.div_ceil(TILE) * TILE, i / w.div_ceil(TILE) * TILE);
        let (wide, high) = (TILE.min(w - x), TILE.min(h - y));
        Tile { x, y, wide, px: vec![Sum::default(); wide * high], n: 0, error: f32::MAX }
    }).collect();
    let mut late = false;
    loop {
        // Sixteen first, for a guess at the rest; then as many as the guess says, a while at a time.
        let next = |t: &Tile| -> u32 {
            if t.n == 0 {
                return most.min(16);
            }
            if t.error <= shot.noise || t.n >= most {
                return 0;
            }
            let need = (t.n as f32 * (t.error / shot.noise.max(1e-5)).powi(2)).min(most as f32) as u32;
            need.clamp(t.n + 8, t.n * 2).div_ceil(8).saturating_mul(8).min(most) - t.n
        };
        if tiles.iter().all(|t| next(t) == 0) {
            break;
        }
        let first = tiles[0].n == 0;
        let out_of_time = || !first && shot.until.is_some_and(|u| Instant::now() >= u);
        tiles.par_iter_mut().with_max_len(1).for_each(|t| {
            let n = next(t);
            if n > 0 && !out_of_time() {
                t.more(scene, eye, shot, n);
            }
        });
        if out_of_time() {
            late = tiles.iter().any(|t| next(t) > 0);
            break;
        }
    }
    let n = w * h;
    let mut f = Film {
        size: [w, h], light: vec![[0.; 3]; n], spread: vec![0.; n], clear: vec![0.; n], subject: vec![0.; n], shade: vec![[0.; 2]; n], doubt: vec![0.; n], color: vec![[0.; 3]; n], normal: vec![[0.; 3]; n], glow: vec![[0.; 3]; n], unsure: vec![[0.; 3]; n],
        mean: 0., top: 0, noise: 0., worst: (0., [0, 0]), done: tiles.iter().all(|t| t.error <= shot.noise), late,
    };
    let (mut samples, mut error) = (0f64, 0f64);
    for t in &tiles {
        let k = 1. / t.n.max(1) as f32;
        for (i, s) in t.px.iter().enumerate() {
            let at = (t.y + i / t.wide) * w + t.x + i % t.wide;
            f.light[at] = mul(s.light, k);
            f.spread[at] = s.spread(t.n);
            f.clear[at] = s.clear * k;
            f.subject[at] = s.subject * k;
            f.shade[at] = s.shade.map(|x| x * k);
            f.doubt[at] = s.doubt();
            f.color[at] = mul(s.color, k);
            f.normal[at] = mul(s.normal, k);
            f.glow[at] = mul(s.glow, k);
            f.unsure[at] = [(s.squares[0], dot(f.color[at], f.color[at])), (s.squares[1], dot(f.normal[at], f.normal[at])), (s.squares[2], f.clear[at] * f.clear[at])].map(|(q, m)| (q * k - m).max(0.) / (t.n.max(2) - 1) as f32);
            error += (s.error(t.n, shot.exposure) as f64).powi(2);
        }
        samples += t.n as f64 * t.px.len() as f64;
        f.top = f.top.max(t.n);
        if t.error > f.worst.0 {
            f.worst = (t.error, [t.x as u32, t.y as u32]);
        }
    }
    f.mean = (samples / n as f64) as f32;
    f.noise = (error / n as f64).sqrt() as f32;
    f
}

// ------------------------------------------------------------------ cleaning

impl Film {
    /// Noise taken out by looking wider and wider round each pixel (an à-trous filter, as in
    /// Dammertz 2010 and Schied 2017): what is of the same colour, faces the same way and is no
    /// brighter than the noise there explains counts as the same surface. Colour is divided out
    /// first and put back, so pictures on surfaces stay sharp.
    pub fn clean(&mut self) {
        let [w, h] = self.size;
        let n = w * h;
        self.settle();
        // What a pixel's colour takes of the light; as much as shows of it, so an edge has none of its own.
        let base: Vec<V3> = self.color.par_iter().map(|c| c.map(|c| c.max(0.) + 0.02)).collect();
        // How bright light is once the colour is back in it: a little red on a green thing is a great
        // deal of light with the green divided out, and nothing to see.
        let bright = |q: &[f32; 5], b: V3| lum([q[0] * b[0], q[1] * b[1], q[2] * b[2]]) / lum(b);
        // Light, how much is clear, and the noise of the light.
        let mut light: Vec<[f32; 5]> = (0..n).into_par_iter().map(|i| {
            let (b, l) = (base[i], self.light[i]);
            [l[0] / b[0], l[1] / b[1], l[2] / b[2], self.clear[i], self.spread[i] / (lum(b) * lum(b))]
        }).collect();
        // One sample too bright in a hundred leaves a speck no filter believes: it is brought down to
        // the brightest it stands by, where noise explains it.
        light = (0..n).into_par_iter().map(|i| {
            let (x, y) = (i % w, i / w);
            let mut near = [0f32; 8];
            let mut k = 0;
            for dy in -1i32..=1 {
                for dx in -1i32..=1 {
                    let (qx, qy) = (x as i32 + dx, y as i32 + dy);
                    if (dx != 0 || dy != 0) && qx >= 0 && qy >= 0 && (qx as usize) < w && (qy as usize) < h {
                        let q = light[qy as usize * w + qx as usize];
                        near[k] = bright(&q, base[i]);
                        k += 1;
                    }
                }
            }
            near[..k].sort_by(f32::total_cmp);
            let p = light[i];
            let l = bright(&p, base[i]);
            let top = if k > 2 { near[k - 2] } else { l };
            if l > top * 1.2 && p[4].sqrt() > l * 0.15 {
                let s = top / l.max(1e-9);
                [p[0] * s, p[1] * s, p[2] * s, p[3], p[4] * s * s]
            } else {
                p
            }
        }).collect();
        // How much of the floor's light gets there, and the noise of that.
        let mut shade: Vec<[f32; 2]> = self.shade.iter().zip(&self.doubt).map(|(s, d)| if s[1] > 0. { [(s[0] / s[1]).clamp(0., 1.), *d] } else { [1., 0.] }).collect();
        for level in 0..5 {
            let step = 1i32 << level;
            // The noise said of one pixel is itself a guess: that of its neighbours with it.
            let near: Vec<[f32; 2]> = (0..n).into_par_iter().map(|i| {
                let (mut s, mut d, mut c) = (0., 0., 0.);
                self.round(i, 1, 1, |j, k| (s, d, c) = (s + light[j][4] * k, d + shade[j][1] * k, c + k));
                [s / c, d / c]
            }).collect();
            let done: Vec<([f32; 5], [f32; 2])> = (0..n).into_par_iter().map(|i| {
                let p = light[i];
                let lp = bright(&p, base[i]);
                let floor = self.shade[i][1] > 0.;
                let (mut sum, mut all) = ([0f32; 5], 0f32);
                let (mut dark, mut darks) = ([0f32; 2], 0f32);
                self.round(i, 2, step, |j, k| {
                    if floor && self.shade[j][1] > 0. {
                        let d = (shade[i][0] - shade[j][0]).abs() / (3. * near[i][1].min(near[j][1] * 4.).sqrt() + 0.003);
                        let s = k * (-d).exp();
                        dark = [dark[0] + shade[j][0] * s, dark[1] + shade[j][1] * s * s];
                        darks += s;
                    }
                    let q = light[j];
                    // An edge looks as noise does, but only where it is: what is sure of itself on both
                    // sides of it is left out of it.
                    let noise = near[i][0].min(near[j][0] * 2.);
                    let l = (lp - bright(&q, base[i])).abs() / (2.5 * noise.sqrt() + 1e-4 + lp * 0.004);
                    let k = k * (-(self.apart(i, j) + l)).exp();
                    (0..4).for_each(|c| sum[c] += q[c] * k);
                    sum[4] += q[4] * k * k;
                    all += k;
                });
                (if all > 0. { [sum[0] / all, sum[1] / all, sum[2] / all, sum[3] / all, sum[4] / (all * all)] } else { p }, if darks > 0. { [dark[0] / darks, dark[1] / (darks * darks)] } else { shade[i] })
            }).collect();
            for (i, (l, s)) in done.into_iter().enumerate() {
                light[i] = l;
                shade[i] = s;
            }
        }
        for i in 0..n {
            let (b, l) = (base[i], light[i]);
            self.light[i] = [l[0] * b[0], l[1] * b[1], l[2] * b[2]];
            self.clear[i] = l[3];
            if self.shade[i][1] > 0. {
                self.shade[i][0] = shade[i][0] * self.shade[i][1];
            }
        }
    }

    /// The pixels round one, `reach` each way and `step` apart, each with its part of a bell.
    fn round(&self, i: usize, reach: i32, step: i32, mut each: impl FnMut(usize, f32)) {
        const K: [f32; 3] = [0.375, 0.25, 0.0625];
        let [w, h] = self.size.map(|s| s as i32);
        let (x, y) = (i as i32 % w, i as i32 / w);
        for dy in -reach..=reach {
            for dx in -reach..=reach {
                let (qx, qy) = (x + dx * step, y + dy * step);
                if qx >= 0 && qy >= 0 && qx < w && qy < h {
                    each((qy * w + qx) as usize, K[dx.unsigned_abs() as usize] * K[dy.unsigned_abs() as usize]);
                }
            }
        }
    }

    /// How unlike two pixels are in colour, the way they face and how much shows through; as much as
    /// they may differ by luck is no difference.
    fn apart(&self, i: usize, j: usize) -> f32 {
        let far = |a: V3, b: V3| (a[0] - b[0]).powi(2) + (a[1] - b[1]).powi(2) + (a[2] - b[2]).powi(2);
        let (a, b) = (self.unsure[i], self.unsure[j]);
        let over = |d: f32, k: usize| (d - 4. * (a[k] + b[k])).max(0.);
        over(far(self.normal[i], self.normal[j]), 1) * 24. + over(far(self.color[i], self.color[j]), 0) * 60. + over((self.clear[i] - self.clear[j]).powi(2), 2) * 60.
    }

    /// In glass a pixel's colour is itself found by luck; it is evened out with those like it, or
    /// what is divided by it would keep its specks.
    fn settle(&mut self) {
        // A pixel that by luck never saw what those round it saw now and then is no surer than they
        // are. More than a straight edge's three must say so, or a solid thing by glass would lose its edge.
        self.unsure = (0..self.unsure.len()).into_par_iter().map(|i| {
            let own = self.unsure[i];
            let (mut sum, mut count) = ([0f32; 3], [0; 3]);
            self.round(i, 1, 1, |j, _| {
                for k in 0..3 {
                    if self.unsure[j][k] >= 1e-6 {
                        sum[k] += self.unsure[j][k];
                        count[k] += 1;
                    }
                }
            });
            std::array::from_fn(|k| if count[k] >= 4 { own[k].max(sum[k] / count[k] as f32) } else { own[k] })
        }).collect();
        for step in [1, 2] {
            let color: Vec<V3> = (0..self.color.len()).into_par_iter().map(|i| {
                if self.unsure[i][0] < 1e-6 {
                    return self.color[i];
                }
                let (mut sum, mut all) = ([0f32; 3], 0f32);
                self.round(i, 2, step, |j, k| {
                    // What is sure of its colour is another thing beside it.
                    let k = k * (-self.apart(i, j)).exp() * if self.unsure[j][0] < 1e-6 { 0.02 } else { 1. };
                    (0..3).for_each(|c| sum[c] += self.color[j][c] * k);
                    all += k;
                });
                mul(sum, 1. / all)
            }).collect();
            self.color = color;
        }
    }

    /// Bright places throw a halo round them: the light over white, spread over the picture.
    pub fn bloom(&mut self, by: f32, exposure: f32) {
        let [w, h] = self.size;
        let mut all = vec![[0f32; 3]; w * h];
        let over: Vec<V3> = self.light.iter().map(|l| {
            let m = l[0].max(l[1]).max(l[2]) * exposure;
            mul(*l, ((m - 1.).max(0.) / m.max(1e-6)).min(8. / m.max(1e-6)))
        }).collect();
        for share in [0.004, 0.012, 0.035, 0.08] {
            let r = (share * w.max(h) as f32).round().max(1.) as usize;
            let mut b = over.clone();
            // Three boxes one after another are as good as a bell.
            for _ in 0..3 {
                b = boxed(&b, w, h, r);
            }
            all.par_iter_mut().zip(&b).for_each(|(a, b)| (0..3).for_each(|k| a[k] += b[k] * 0.25));
        }
        self.light.par_iter_mut().zip(&all).for_each(|(l, a)| (0..3).for_each(|k| l[k] += a[k] * by));
    }
}

/// Each point the mean of those within `r`, both ways; past the edge is dark.
fn boxed(px: &[V3], w: usize, h: usize, r: usize) -> Vec<V3> {
    // Rows blurred and laid down as columns: twice over, both ways are done and it stands as it did.
    let pass = |px: &[V3], w: usize, h: usize| -> Vec<V3> {
        let rows: Vec<Vec<V3>> = (0..h).into_par_iter().map(|y| {
            let row = &px[y * w..(y + 1) * w];
            let mut sum = [0f64; 3];
            (0..r.min(w)).for_each(|x| (0..3).for_each(|k| sum[k] += row[x][k] as f64));
            (0..w).map(|x| {
                if x + r < w { (0..3).for_each(|k| sum[k] += row[x + r][k] as f64); }
                if x > r { (0..3).for_each(|k| sum[k] -= row[x - r - 1][k] as f64); }
                sum.map(|s| (s / (2 * r + 1) as f64) as f32)
            }).collect()
        }).collect();
        (0..w * h).into_par_iter().map(|i| rows[i % h][i / h]).collect()
    };
    pass(&pass(px, w, h), h, w)
}

// ------------------------------------------------------------------ to a screen

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Tone {
    /// Khronos PBR Neutral: colours as they are given, only what is over white eased in.
    Neutral,
    /// AgX: as film, bright colours go to white, shadows soft.
    Agx,
    /// ACES as games have it: more contrast.
    Aces,
    /// None: what is over white is cut.
    Plain,
}

impl Tone {
    pub fn map(self, c: V3) -> V3 {
        match self {
            Tone::Plain => c.map(|x| x.clamp(0., 1.)),
            Tone::Neutral => {
                let low = c[0].min(c[1]).min(c[2]);
                let off = if low < 0.08 { low - 6.25 * low * low } else { 0.04 };
                let c = c.map(|x| x - off);
                let top = c[0].max(c[1]).max(c[2]);
                const START: f32 = 0.8 - 0.04;
                if top < START {
                    return c.map(|x| x.max(0.));
                }
                let d = 1. - START;
                let new = 1. - d * d / (top + d - START);
                let g = 1. - 1. / (0.15 * (top - new) + 1.);
                c.map(|x| { let x = x * new / top; x + (new - x) * g })
            }
            Tone::Agx => {
                let m = |m: [[f32; 3]; 3], c: V3| -> V3 { std::array::from_fn(|r| m[r][0] * c[0] + m[r][1] * c[1] + m[r][2] * c[2]) };
                let c = m([[0.842_479, 0.0784336, 0.0792237], [0.0423303, 0.878_469, 0.0791661], [0.0423757, 0.0784336, 0.879_143]], c);
                let c = c.map(|x| {
                    let x = ((x.max(1e-10).log2() + 12.47393) / 16.5).clamp(0., 1.);
                    let (x2, x4) = (x * x, x * x * x * x);
                    15.5 * x4 * x2 - 40.14 * x4 * x + 31.96 * x4 - 6.868 * x2 * x + 0.4298 * x2 + 0.1191 * x - 0.00232
                });
                let c = m([[1.19688, -0.0980209, -0.0990297], [-0.0528969, 1.1519, -0.0989612], [-0.0529716, -0.0980435, 1.15107]], c);
                c.map(|x| x.clamp(0., 1.).powf(2.2))
            }
            Tone::Aces => {
                let m = |m: [[f32; 3]; 3], c: V3| -> V3 { std::array::from_fn(|r| m[r][0] * c[0] + m[r][1] * c[1] + m[r][2] * c[2]) };
                let c = m([[0.59719, 0.35458, 0.04823], [0.076, 0.90834, 0.01566], [0.0284, 0.13383, 0.83777]], c);
                let c = c.map(|x| (x * (x + 0.0245786) - 0.000090537) / (x * (0.983729 * x + 0.432951) + 0.238081));
                m([[1.60475, -0.53108, -0.07367], [-0.10208, 1.10813, -0.00605], [-0.00327, -0.07276, 1.07602]], c).map(|x| x.clamp(0., 1.))
            }
        }
    }
}

/// A picture as a file has it: colour not yet dimmed by how much of it is there, 0 to 1, for a screen.
#[derive(Debug, Clone)]
pub struct Print {
    pub size: [usize; 2],
    /// Linear light, times how much is there, and that.
    pub px: Vec<[f32; 4]>,
}

impl Film {
    /// `on`: a colour behind everything, as it is to look on the screen.
    pub fn print(&self, tone: Tone, exposure: f32, on: Option<V3>, shadow: f32) -> Print {
        // A soft shadow has no end; it is faded out before the picture's, which would cut it.
        let [w, h] = self.size;
        let fade = |x: usize, n: usize| {
            let t = ((x.min(n - 1 - x) as f32 + 0.5) / (n as f32 * 0.09)).min(1.);
            t * t * (3. - 2. * t)
        };
        let px = (0..self.light.len()).into_par_iter().map(|i| {
            let l = mul(self.light[i], exposure);
            let [s, u] = self.shade[i];
            let dark = if u > 0. { (1. - s / u).clamp(0., 1.) * shadow * fade(i % w, w) * fade(i / w, h) } else { 0. };
            let clear = self.clear[i].clamp(0., 1.);
            let there = (1. - clear + clear * dark).clamp(0., 1.);
            // Light with nothing behind it (a glint on clear glass, a halo) brings its own cover.
            let there = there.max(l[0].max(l[1]).max(l[2]).min(1.));
            if there < 1e-4 {
                return on.map_or([0.; 4], |c| [c[0], c[1], c[2], 1.]);
            }
            let c = mul(tone.map(mul(l, 1. / there)), there);
            match on {
                None => [c[0], c[1], c[2], there],
                Some(o) => [c[0] + o[0] * (1. - there), c[1] + o[1] * (1. - there), c[2] + o[2] * (1. - there), 1.],
            }
        }).collect();
        Print { size: self.size, px }
    }

    /// What gives light and nothing else, its own colour, for a game to add on top.
    pub fn glow(&self) -> Print {
        Print { size: self.size, px: self.glow.par_iter().zip(&self.light).map(|(g, _)| { let a = g[0].max(g[1]).max(g[2]).min(1.); [g[0], g[1], g[2], a] }).collect() }
    }
}

impl Print {
    /// Smaller, each point the mean of all it stands for.
    pub fn smaller(&self, to: [usize; 2]) -> Print {
        let [w, h] = self.size;
        let part = |i: usize, n: usize, of: usize| -> Vec<(usize, f32)> {
            let (a, b) = (i as f32 * of as f32 / n as f32, (i + 1) as f32 * of as f32 / n as f32);
            (a as usize..(b.ceil() as usize).min(of)).map(|k| (k, (b.min(k as f32 + 1.) - a.max(k as f32)).max(0.))).collect()
        };
        let cols: Vec<_> = (0..to[0]).map(|x| part(x, to[0], w)).collect();
        let px = (0..to[1]).into_par_iter().flat_map_iter(|y| {
            let rows = part(y, to[1], h);
            cols.iter().map(|c| {
                let (mut s, mut all) = ([0f32; 4], 0f32);
                for (ry, ky) in &rows {
                    for (rx, kx) in c {
                        let k = kx * ky;
                        (0..4).for_each(|i| s[i] += self.px[ry * w + rx][i] * k);
                        all += k;
                    }
                }
                s.map(|x| x / all.max(1e-9))
            }).collect::<Vec<_>>()
        }).collect();
        Print { size: to, px }
    }

    /// Copied into this one at a place.
    pub fn put(&mut self, p: &Print, x: usize, y: usize) {
        for (r, row) in p.px.chunks(p.size[0]).enumerate() {
            let at = (y + r) * self.size[0] + x;
            self.px[at..at + row.len()].copy_from_slice(row);
        }
    }

    pub fn empty(size: [usize; 2]) -> Print {
        Print { size, px: vec![[0.; 4]; size[0] * size[1]] }
    }

    fn values(&self, top: f32) -> impl IndexedParallelIterator<Item = [f32; 4]> + '_ {
        let w = self.size[0];
        self.px.par_iter().enumerate().map(move |(i, p)| {
            let a = p[3].clamp(0., 1.);
            if a <= 0. {
                return [0.; 4];
            }
            // Half a step of even unevenness, so a slow change of shade shows no bands.
            let (x, y) = ((i % w) as f32, (i / w) as f32);
            let t = (52.982_918 * (0.067_110_56 * x + 0.005_837_15 * y).fract()).fract() - 0.5;
            let c = |k: usize| (to_srgb((p[k] / a).clamp(0., 1.)) * top + if a > 0.999 || a < 0.001 { t } else { t * 0.5 } + 0.5).clamp(0., top);
            [c(0), c(1), c(2), a * top + 0.5]
        })
    }

    pub fn rgba8(&self) -> Vec<u8> {
        self.values(255.).flat_map_iter(|v| v.map(|x| x as u8)).collect()
    }

    pub fn png(&self, deep: bool) -> Vec<u8> {
        let mut out = Vec::new();
        let data: Vec<u8> = if deep { self.values(65535.).flat_map_iter(|v| v.map(|x| x as u16).into_iter().flat_map(u16::to_be_bytes)).collect() } else { self.rgba8() };
        // With nothing clear in it, no fourth channel to load.
        let solid = self.px.iter().all(|p| p[3] >= 1.);
        let step = if deep { 2 } else { 1 };
        let data: Vec<u8> = if solid { data.chunks(4 * step).flat_map(|p| p[..3 * step].iter().copied()).collect() } else { data };
        let mut e = png::Encoder::new(&mut out, self.size[0] as u32, self.size[1] as u32);
        e.set_color(if solid { png::ColorType::Rgb } else { png::ColorType::Rgba });
        e.set_depth(if deep { png::BitDepth::Sixteen } else { png::BitDepth::Eight });
        e.set_source_srgb(png::SrgbRenderingIntent::Perceptual);
        e.set_compression(png::Compression::Balanced);
        e.write_header().and_then(|mut w| w.write_image_data(&data)).expect("a picture written to memory");
        out
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_smaller_picture_has_the_same_light() {
        let mut p = Print::empty([6, 5]);
        p.px.iter_mut().enumerate().for_each(|(i, x)| *x = [i as f32 / 30., 0.2, 0., if i % 3 == 0 { 1. } else { 0.5 }]);
        let mean = |p: &Print| -> [f32; 4] { std::array::from_fn(|k| p.px.iter().map(|x| x[k]).sum::<f32>() / p.px.len() as f32) };
        let s = p.smaller([4, 2]);
        assert_eq!(s.px.len(), 8);
        for (a, b) in mean(&p).iter().zip(mean(&s)) {
            assert!((a - b).abs() < 1e-3);
        }
        let png = s.png(true);
        let mut r = png::Decoder::new(std::io::Cursor::new(&png)).read_info().unwrap();
        assert_eq!(r.info().bit_depth, png::BitDepth::Sixteen);
        let mut b = vec![0; r.output_buffer_size().unwrap()];
        r.next_frame(&mut b).unwrap();
    }

    #[test]
    fn tones_rise_and_stay_on_the_screen() {
        for t in [Tone::Neutral, Tone::Agx, Tone::Aces, Tone::Plain] {
            let mut last = -1.;
            for i in 0..60 {
                let c = t.map([0.001 * 1.2f32.powi(i); 3]);
                assert!(c.iter().all(|x| (0. ..=1.0001).contains(x)) && c[1] >= last - 1e-4, "{t:?} {c:?}");
                last = c[1];
            }
            assert!(last > 0.95, "{t:?} {last}");
        }
        // Neutral leaves a colour what it was given as.
        let c = Tone::Neutral.map([0.6, 0.3, 0.1]);
        assert!((c[0] - 0.56).abs() < 1e-3 && (c[1] - 0.26).abs() < 1e-3);
    }

    #[test]
    fn a_blur_keeps_the_light_and_spreads_it_evenly() {
        let mut p = vec![[0f32; 3]; 21 * 15];
        p[7 * 21 + 10] = [35., 0., 0.];
        let b = boxed(&p, 21, 15, 2);
        assert!((b.iter().map(|x| x[0]).sum::<f32>() - 35.).abs() < 1e-3);
        assert!((b[5 * 21 + 8][0] - 1.4).abs() < 1e-4 && (b[9 * 21 + 12][0] - 1.4).abs() < 1e-4 && b[4 * 21 + 10][0].abs() < 1e-4);
    }
}
