//! A picture from its paths: more of them where it is not yet clean, then cleaned, then given the
//! range of a screen.

use super::eye::Eye;
use super::material::to_srgb;
use super::sample::{Sampler, MOST};
use super::scene::Scene;
use super::trace::{Rules, Seen};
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
#[derive(Debug, Clone, Default)]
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
    pub dull: Vec<f32>,
    /// The way hair goes there in the picture, twice as far round ([`Eye::along`]): the shorter, the less of it is hair
    /// and the less of that goes one way.
    pub hair: Vec<[f32; 2]>,
    pub glow: Vec<V3>,
    /// How unsure the colour, the way and how much is clear are: glass shows many things at one pixel.
    pub unsure: Vec<[f32; 3]>,
    /// The air's own light, and how much of what is clear it lets through. It has no noise to be cleaned.
    pub air: Vec<V3>,
    pub veil: Vec<f32>,
    /// Samples a pixel, on average and at most.
    pub mean: f32,
    pub top: u32,
    /// The error left, of the whole and of the worst part, as a share of a screen's range.
    pub noise: f32,
    pub worst: (f32, [u32; 2]),
    /// Every part got as clean as asked before its samples or the time ran out.
    pub done: bool,
    pub late: bool,
    /// Of every pixel so far: samples, error squared, and how many they are.
    sums: [f64; 3],
    /// Seconds of all threads that went on what the eye met: of each material's place in the scene, nothing first.
    pub spent: Vec<f64>,
    /// Seconds by the clock spent on paths, and on cleaning.
    pub took: [f64; 2],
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
    dull: f32,
    hair: [f32; 2],
    glow: V3,
    air: V3,
    veil: f32,
    squares: [f32; 3],
    /// Of the floor's light: as it is squared, times as it would be, and that squared.
    shades: [f32; 3],
    /// Samples taken, and asked for.
    n: u32,
    want: u32,
}

struct Tile {
    x: usize,
    y: usize,
    wide: usize,
    px: Vec<Sum>,
    error: f32,
    /// Seconds by what the eye met.
    spent: Vec<(u32, f64)>,
}

#[inline]
fn lum(c: V3) -> f32 {
    c[0] * 0.2126 + c[1] * 0.7152 + c[2] * 0.0722
}

#[inline]
fn dot4(a: [f32; 4], b: [f32; 4]) -> f32 {
    a[0] * b[0] + a[1] * b[1] + a[2] * b[2] + a[3] * b[3]
}

/// How much a screen changes for a change in light, at this light.
fn seen_as(l: f32) -> f32 {
    // Past white there is nothing left to see.
    if l > 2. { 0.15 } else { 0.4545 * l.max(0.02).powf(-0.545) }
}

/// A place in a pixel and a little over its edge, most often near its middle.
pub fn tent(u: f32) -> f32 {
    if u < 0.5 { (2. * u).sqrt() - 1. } else { 1. - (2. - 2. * u).sqrt() }
}

/// Samples every pixel gets before anything is made of them.
const FIRST: u32 = 16;
/// Of those so many however late it is: with fewer it is no picture.
const EVER: u32 = 4;
/// The same where anything goes by while the lens is open and a pixel is not all one surface; and how much it
/// counts there that what is clear of the pixel is itself found by luck.
const BLUR: u32 = 32;
const THIN: f32 = 0.3;
/// How much more noise is let pass on a plain surface that is to be cleaned.
const PLAIN: f32 = 1.6;
/// How samples grow with the noise. With 2 every pixel would end up as noisy as the next; with less
/// the worst are left a little noisier than the rest, and a whole picture's error costs far fewer.
const POWER: f32 = 1.5;
/// The noise asked for is what is left when all is done; pixels are aimed a little under it for that.
const AIM: f32 = 0.85;

/// Fewest pixels sampled together, and rows; a picture of no more than [`WHOLE`] is one band.
const BAND: usize = 250_000;
const WHOLE: usize = 1 << 20;
/// How many rows off a pixel the cleaning looks: 7 to settle colours, 4 for specks, 9 for fine work,
/// 2 + 4 + 8 + 16 + 32 going wider and one more each time for the noise there.
const MARGIN: usize = 90;

impl Tile {
    /// Every pixel gets the samples it still wants, a while at a time; then what each wants is guessed anew.
    fn more(&mut self, scene: &Scene, eye: &Eye, shot: &Shot, most: u32) {
        self.take(scene, eye, shot, most);
        self.guess(scene, eye, shot, most);
    }

    /// Every pixel gets the samples it still wants, up to so many.
    fn take(&mut self, scene: &Scene, eye: &Eye, shot: &Shot, upto: u32) {
        let ([w, h], moves) = (shot.size.map(|s| s as f32), scene.moves() || eye.goes.is_some());
        for (i, s) in self.px.iter_mut().enumerate() {
            let (x, y) = ((self.x + i % self.wide) as u32, (self.y + i / self.wide) as u32);
            let want = s.want.min(upto);
            if s.n >= want { continue }
            let (from, mut of) = (Instant::now(), 0);
            for k in s.n..want {
                let mut r = Sampler::new(x, y, shot.seed, k);
                if moves {
                    r = r.timed();
                }
                let [a, b] = r.two();
                let (px, py) = ((x as f32 + 0.5 + tent(a)) / w, (y as f32 + 0.5 + tent(b)) / h);
                let (o, d) = eye.ray_at(px, py, r.when, || r.two());
                let got = if scene.glows.is_some() && eye.lens > 0. { scene.path_by(o, d, eye.ray_at(px, py, r.when, || [0.; 2]), &shot.rules, &mut r) } else { scene.path(o, d, &shot.rules, &mut r) };
                if got.hair != [0.; 3] { let [a, b] = eye.along(got.hair, d); s.hair = [s.hair[0] + a, s.hair[1] + b] }
                of = got.of;
                s.add(got, shot.exposure);
            }
            s.n = want;
            let went = from.elapsed().as_secs_f64();
            match self.spent.iter_mut().find(|x| x.0 == of) { Some(x) => x.1 += went, None => self.spent.push((of, went)) }
        }
    }

    /// What each pixel wants now.
    fn guess(&mut self, scene: &Scene, eye: &Eye, shot: &Shot, most: u32) {
        let moves = scene.moves() || eye.goes.is_some();
        // One pixel's own guess at its noise is itself noisy: those round it have their say.
        let high = self.px.len() / self.wide;
        let own: Vec<f32> = self.px.iter().map(|s| (s.error(shot.exposure) + if moves { THIN * s.thin().sqrt() } else { 0. }).powi(2) * s.n as f32 / if shot.clean && s.plain() { PLAIN * PLAIN } else { 1. }).collect();
        // Where light comes by rarely, most pixels of a wall saw none yet and think themselves done: what
        // all the plain ones of a tile saw between them counts for each.
        let plain: Vec<bool> = self.px.iter().map(Sum::plain).collect();
        let (some, count) = own.iter().zip(&plain).filter(|p| *p.1).fold((0., 0.), |a, p| (a.0 + p.0, a.1 + 1.));
        let shared = some / f32::max(count, 1.);
        let mut left = 0f32;
        for i in 0..self.px.len() {
            let (x, y) = (i % self.wide, i / self.wide);
            let (mut sum, mut all) = (0., 0.);
            for (dx, dy, k) in [(0i32, 0i32, 4.), (-1, 0, 2.), (1, 0, 2.), (0, -1, 2.), (0, 1, 2.), (-1, -1, 1.), (1, -1, 1.), (-1, 1, 1.), (1, 1, 1.)] {
                let (qx, qy) = (x as i32 + dx, y as i32 + dy);
                if qx >= 0 && qy >= 0 && (qx as usize) < self.wide && (qy as usize) < high {
                    sum += own[qy as usize * self.wide + qx as usize] * k;
                    all += k;
                }
            }
            // The deviation of one sample, over what is let pass.
            let s = &mut self.px[i];
            let much = (sum / all).max(own[i] * 0.5).max(if plain[i] { shared } else { 0. }).sqrt() / (shot.noise * AIM).max(1e-5);
            let need = if s.n >= most { s.n } else { ((FIRST as f32 * (much / (FIRST as f32).sqrt()).powf(POWER)).min(most as f32) as u32).div_ceil(4) * 4 };
            let need = if moves && !plain[i] { need.max(BLUR.min(most)) } else { need };
            s.want = if need <= s.n { s.n } else { need.clamp(s.n + 4, s.n * 2).min(most) };
            left = left.max((s.want - s.n) as f32);
        }
        self.error = left;
    }
}

impl Sum {
    fn add(&mut self, mut got: Seen, exposure: f32) {
        if !got.light.iter().chain(&got.air).all(|x| x.is_finite()) {
            return;
        }
        // Past all a screen or a halo shows, more is only a jagged edge and specks.
        let top = got.light[0].max(got.light[1]).max(got.light[2]) * exposure;
        if top > 10. {
            got.light = mul(got.light, 10. / top);
        }
        let l = lum(got.light);
        for k in 0..3 {
            self.light[k] += got.light[k];
            self.color[k] += got.color[k];
            self.normal[k] += got.normal[k];
            self.glow[k] += got.glow[k];
            self.air[k] += got.air[k];
        }
        self.dull += got.dull;
        self.square += l * l;
        self.squares = [self.squares[0] + dot(got.color, got.color), self.squares[1] + dot(got.normal, got.normal), self.squares[2] + got.clear * got.clear];
        self.clear += got.clear;
        self.veil += got.veil;
        self.subject += got.subject;
        let [a, b] = got.shade;
        self.shade = [self.shade[0] + a, self.shade[1] + b];
        self.shades = [self.shades[0] + a * a, self.shades[1] + a * b, self.shades[2] + b * b];
    }

    /// Every sample met the same colour, facing the same way: no edge, no glass, nothing fine.
    fn plain(&self) -> bool {
        let k = 1. / self.n as f32;
        let sure = |all: V3, squared: f32| squared * k - dot(all, all) * k * k < 2e-3;
        sure(self.color, self.squares[0]) && sure(self.normal, self.squares[1])
    }

    fn spread(&self) -> f32 {
        let n = self.n.max(2) as f32;
        let m = lum(self.light) / n;
        ((self.square / n - m * m).max(0.)) / (n - 1.)
    }

    fn error(&self, exposure: f32) -> f32 {
        let l = (lum(self.light) + lum(self.air)) / self.n.max(1) as f32 * exposure;
        let light = self.spread().sqrt() * exposure * seen_as(l);
        // A shadow on nothing is noise too.
        light + self.doubt().sqrt() * 0.7
    }

    /// The variance of how much of the pixel anything is in.
    fn thin(&self) -> f32 {
        let k = 1. / self.n.max(1) as f32;
        (self.squares[2] * k - (self.clear * k).powi(2)).max(0.) / (self.n.max(2) - 1) as f32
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
    let mut f = Film::empty(shot.size[0] as usize);
    f.sample(scene, eye, shot, shot.size[1] as usize, shot.until);
    let (air, veil) = (std::mem::take(&mut f.air), std::mem::take(&mut f.veil));
    aired(&mut f.light, &mut f.clear, &air, &veil);
    f
}

/// The same and cleaned where the shot asks for it, a band of rows after another: a large picture's
/// samples and all that is only for the cleaning are never held for more than a part of it. The film
/// is what is needed to print it, with its glow if `glow`.
pub fn develop(scene: &Scene, eye: &Eye, shot: &Shot, glow: bool) -> Film {
    let [w, h] = shot.size.map(|s| s as usize);
    by_bands(scene, eye, shot, glow, if w * h <= WHOLE { h } else { BAND.div_ceil(w).max(8 * TILE) })
}

/// [`develop`], `rows` of them at a time (made up to whole tiles). How many changes nothing in the picture.
pub fn by_bands(scene: &Scene, eye: &Eye, shot: &Shot, glow: bool, rows: usize) -> Film {
    let [w, h] = shot.size.map(|s| s as usize);
    let rows = rows.max(1).next_multiple_of(TILE);
    // What is sampled and not yet done with, and the row it starts at.
    let (mut raw, mut from) = (Film::empty(w), 0);
    let mut out = Film::empty(w);
    // All at once: grown as they fill, each would be held twice over while it moves.
    out.light.reserve_exact(w * h);
    out.clear.reserve_exact(w * h);
    out.shade.reserve_exact(w * h);
    out.subject.reserve_exact(w * h);
    out.glow.reserve_exact(if glow { w * h } else { 0 });
    let mut end = 0;
    while end < h {
        let next = (end + rows).min(h);
        // Each band has its share of the time left; what one does not need, the others get.
        let until = shot.until.map(|u| {
            let now = Instant::now();
            now + u.saturating_duration_since(now).mul_f64((next - end) as f64 / (h - end) as f64)
        });
        let begun = Instant::now();
        raw.sample(scene, eye, shot, next - end, until);
        raw.took[0] += begun.elapsed().as_secs_f64();
        end = next;
        let done = out.size[1];
        let sure = if end == h { h } else if shot.clean { end.saturating_sub(MARGIN) } else { end };
        if sure <= done {
            continue;
        }
        let part = done - from..sure - from;
        let begun = Instant::now();
        let clean = shot.clean.then(|| raw.cleaned());
        raw.took[1] += begun.elapsed().as_secs_f64();
        let (light, clear, shade) = clean.as_ref().map_or((&raw.light, &raw.clear, &raw.shade), |c| (&c.0, &c.1, &c.2));
        let px = part.start * w..part.end * w;
        out.light.extend_from_slice(&light[px.clone()]);
        out.clear.extend_from_slice(&clear[px.clone()]);
        aired(&mut out.light[px.start + from * w..], &mut out.clear[px.start + from * w..], &raw.air[px.clone()], &raw.veil[px.clone()]);
        out.shade.extend_from_slice(&shade[px.clone()]);
        out.subject.extend_from_slice(&raw.subject[px.clone()]);
        if glow {
            out.glow.extend_from_slice(&raw.glow[px]);
        }
        out.size[1] = sure;
        let keep = sure.saturating_sub(MARGIN).max(from);
        raw.forget(keep - from);
        from = keep;
    }
    Film { size: out.size, light: out.light, clear: out.clear, shade: out.shade, subject: out.subject, glow: out.glow, ..raw }
}

/// The air's part put back, once the rest is clean.
fn aired(light: &mut [V3], clear: &mut [f32], air: &[V3], veil: &[f32]) {
    for (l, a) in light.iter_mut().zip(air) {
        (0..3).for_each(|k| l[k] += a[k]);
    }
    clear.iter_mut().zip(veil).for_each(|(c, v)| *c *= v);
}

impl Film {
    /// One drawn elsewhere and clean, that is only to be printed. `sums`: samples and error squared of all its pixels.
    #[cfg(feature = "gpu")]
    #[allow(clippy::too_many_arguments)]
    pub(super) fn made(size: [usize; 2], light: Vec<V3>, clear: Vec<f32>, shade: Vec<[f32; 2]>, subject: Vec<f32>, glow: Vec<V3>, sums: [f64; 2], top: u32, worst: (f32, [u32; 2]), late: bool, shot: &Shot) -> Film {
        let n = (size[0] * size[1]).max(1) as f64;
        let noise = (sums[1] / n).sqrt() as f32;
        let done = !late && (top < shot.samples.clamp(1, MOST) || noise <= shot.noise);
        Film { size, light, clear, shade, subject, glow, mean: (sums[0] / n) as f32, top, noise, worst, done, late, ..Film::empty(size[0]) }
    }

    pub(super) fn empty(wide: usize) -> Film {
        Film {
            size: [wide, 0], light: Vec::new(), spread: Vec::new(), clear: Vec::new(), subject: Vec::new(), shade: Vec::new(), doubt: Vec::new(), color: Vec::new(), normal: Vec::new(), dull: Vec::new(), hair: Vec::new(), glow: Vec::new(), unsure: Vec::new(), air: Vec::new(), veil: Vec::new(),
            mean: 0., top: 0, noise: 0., worst: (0., [0, 0]), done: true, late: false, sums: [0.; 3], spent: Vec::new(), took: [0.; 2],
        }
    }

    /// Lets go of its first rows.
    fn forget(&mut self, rows: usize) {
        let n = rows * self.size[0];
        self.light.drain(..n);
        self.spread.drain(..n);
        self.clear.drain(..n);
        self.subject.drain(..n);
        self.shade.drain(..n);
        self.doubt.drain(..n);
        self.color.drain(..n);
        self.normal.drain(..n);
        self.dull.drain(..n);
        self.hair.drain(..n);
        self.glow.drain(..n);
        self.unsure.drain(..n);
        self.air.drain(..n);
        self.veil.drain(..n);
        self.size[1] -= rows;
    }

    /// Adds the picture's next `rows` to it, sampled. How many went before is in its sums.
    fn sample(&mut self, scene: &Scene, eye: &Eye, shot: &Shot, rows: usize, until: Option<Instant>) {
        let w = self.size[0];
        let top = self.sums[2] as usize / w;
        let most = shot.samples.clamp(1, MOST);
        let across = w.div_ceil(TILE);
        let mut tiles: Vec<Tile> = (0..rows.div_ceil(TILE) * across).map(|i| {
            let (x, y) = (i % across * TILE, i / across * TILE);
            let (wide, high) = (TILE.min(w - x), TILE.min(rows - y));
            Tile { x, y: top + y, wide, px: vec![Sum { want: most.min(FIRST), ..Default::default() }; wide * high], error: 1., spent: Vec::new() }
        }).collect();
        let out_of_time = || until.is_some_and(|u| Instant::now() >= u);
        tiles.par_iter_mut().with_max_len(1).for_each(|t| {
            crate::jobs::go_on();
            t.take(scene, eye, shot, EVER);
        });
        while tiles.iter().any(|t| t.error > 0.) {
            tiles.par_iter_mut().with_max_len(1).for_each(|t| {
                if t.error > 0. && !out_of_time() {
                    crate::jobs::go_on();
                    t.more(scene, eye, shot, most);
                }
            });
            if out_of_time() {
                self.late |= tiles.iter().any(|t| t.error > 0.);
                break;
            }
        }
        let (n, old) = (rows * w, self.light.len());
        self.size[1] += rows;
        self.light.resize(old + n, [0.; 3]);
        self.spread.resize(old + n, 0.);
        self.clear.resize(old + n, 0.);
        self.subject.resize(old + n, 0.);
        self.shade.resize(old + n, [0.; 2]);
        self.doubt.resize(old + n, 0.);
        self.color.resize(old + n, [0.; 3]);
        self.normal.resize(old + n, [0.; 3]);
        self.dull.resize(old + n, 0.);
        self.hair.resize(old + n, [0.; 2]);
        self.glow.resize(old + n, [0.; 3]);
        self.unsure.resize(old + n, [0.; 3]);
        self.air.resize(old + n, [0.; 3]);
        self.veil.resize(old + n, 1.);
        for t in tiles {
            for (of, went) in &t.spent {
                if self.spent.len() <= *of as usize { self.spent.resize(*of as usize + 1, 0.) }
                self.spent[*of as usize] += went;
            }
            // The worst quarter of a tile speaks for it: a speck in a corner is not lost in the rest.
            let high = t.px.len() / t.wide;
            let mut part = [(0f32, 0f32); 4];
            for (i, s) in t.px.iter().enumerate() {
                let at = old + (t.y - top + i / t.wide) * w + t.x + i % t.wide;
                let k = 1. / s.n.max(1) as f32;
                self.light[at] = mul(s.light, k);
                self.spread[at] = s.spread();
                self.clear[at] = s.clear * k;
                self.subject[at] = s.subject * k;
                self.shade[at] = s.shade.map(|x| x * k);
                self.doubt[at] = s.doubt();
                self.color[at] = mul(s.color, k);
                self.normal[at] = mul(s.normal, k);
                self.dull[at] = s.dull * k;
                self.hair[at] = s.hair.map(|x| x * k);
                self.glow[at] = mul(s.glow, k);
                self.air[at] = mul(s.air, k);
                self.veil[at] = if s.clear > 0. { s.veil / s.clear } else { 1. };
                self.unsure[at] = [(s.squares[0], dot(self.color[at], self.color[at])), (s.squares[1], dot(self.normal[at], self.normal[at])), (s.squares[2], self.clear[at] * self.clear[at])].map(|(q, m)| (q * k - m).max(0.) / (s.n.max(2) - 1) as f32);
                let e = s.error(shot.exposure);
                let q = &mut part[(i % t.wide * 2 / t.wide) + (i / t.wide * 2 / high.max(1)).min(1) * 2];
                *q = (q.0 + e * e, q.1 + 1.);
                self.sums = [self.sums[0] + s.n as f64, self.sums[1] + (e as f64).powi(2), self.sums[2] + 1.];
                self.top = self.top.max(s.n);
            }
            let worst = part.iter().filter(|p| p.1 > 0.).map(|p| (p.0 / p.1).sqrt()).fold(0., f32::max);
            if worst > self.worst.0 {
                self.worst = (worst, [t.x as u32, t.y as u32]);
            }
        }
        self.mean = (self.sums[0] / self.sums[2]) as f32;
        self.noise = (self.sums[1] / self.sums[2]).sqrt() as f32;
        self.done = !self.late && (self.top < most || self.noise <= shot.noise);
    }
}

// ------------------------------------------------------------------ cleaning

/// A film's colours evened out where they were found by luck, and how unsure each is then.
struct Sure<'a> {
    film: &'a Film,
    color: Vec<V3>,
    unsure: Vec<[f32; 3]>,
    none: Vec<bool>,
}

impl Sure<'_> {
    /// How unlike two pixels are in colour, the way they face and how much shows through; as much as
    /// they may differ by luck is no difference.
    fn apart(&self, i: usize, j: usize) -> f32 {
        let far = |a: V3, b: V3| (a[0] - b[0]).powi(2) + (a[1] - b[1]).powi(2) + (a[2] - b[2]).powi(2);
        let (a, b, f) = (self.unsure[i], self.unsure[j], self.film);
        let over = |d: f32, k: usize| (d - 4. * (a[k] + b[k])).max(0.);
        // Hair is not like what it hangs before, nor like hair that crosses it.
        let ([c, d], [g, h]) = (f.hair[i], f.hair[j]);
        over(far(f.normal[i], f.normal[j]), 1) * 24. + over(far(self.color[i], self.color[j]), 0) * 60. + over((f.clear[i] - f.clear[j]).powi(2), 2) * 60. + ((c - g).powi(2) + (d - h).powi(2)) * 4.
    }
}

impl Film {
    /// Noise taken out by looking wider and wider round each pixel (an à-trous filter, as in
    /// Dammertz 2010 and Schied 2017): what is of the same colour, faces the same way and is no
    /// brighter than the noise there explains counts as the same surface. Colour is divided out
    /// first and put back, so pictures on surfaces stay sharp.
    /// Gives the light, how much is clear and the floor's light.
    #[allow(clippy::type_complexity)]
    pub fn cleaned(&self) -> (Vec<V3>, Vec<f32>, Vec<[f32; 2]>) {
        let [w, h] = self.size;
        let n = w * h;
        let sure = self.settle();
        let none = &sure.none;
        // What a pixel's colour takes of the light; as much as shows of it, so an edge has none of its own.
        let base: Vec<V3> = sure.color.par_iter().map(|c| c.map(|c| c.max(0.) + 0.02)).collect();
        // How bright light is once the colour is back in it: a little red on a green thing is a great
        // deal of light with the green divided out, and nothing to see.
        let bright = |q: &[f32; 5], b: V3| lum([q[0] * b[0], q[1] * b[1], q[2] * b[2]]) / lum(b);
        // Light, how much is clear, and the noise of the light.
        let mut light: Vec<[f32; 5]> = (0..n).into_par_iter().map(|i| {
            let (b, l) = (base[i], self.light[i]);
            [l[0] / b[0], l[1] / b[1], l[2] / b[2], self.clear[i], self.spread[i] / (lum(b) * lum(b))]
        }).collect();
        // One sample too bright in a hundred leaves a speck no filter believes: it is brought down to
        // the brightest it stands by, where noise explains it, and what it had over that goes to those
        // round it. Thrown away, a room lit by few such samples would come out darker than it is.
        let over: Vec<(f32, f32)> = (0..n).into_par_iter().map(|i| {
            if none[i] { return (1., 0.) }
            let (x, y) = (i % w, i / w);
            let mut near = [0f32; 8];
            let mut k = 0;
            let strand = self.strand(i);
            if let Some(way) = strand {
                // A hair is as bright as itself further on, not as the next one.
                for o in [-4, -3, -2, -1, 1, 2, 3, 4] {
                    if let Some(j) = self.on(i, way, o).filter(|j| !none[*j]) { near[k] = bright(&light[j], base[i]); k += 1 }
                }
            }
            for dy in (-1i32..=1).filter(|_| strand.is_none()) {
                for dx in -1i32..=1 {
                    let (qx, qy) = (x as i32 + dx, y as i32 + dy);
                    if (dx != 0 || dy != 0) && qx >= 0 && qy >= 0 && (qx as usize) < w && (qy as usize) < h && !none[qy as usize * w + qx as usize] {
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
                let mut all = 0.;
                self.round(i, 2, 1, |j, k| if !none[j] { all += k * (-sure.apart(i, j)).exp() });
                (top / l.max(1e-9), 1. / all)
            } else {
                (1., 0.)
            }
        }).collect();
        light = (0..n).into_par_iter().map(|i| {
            let (p, s) = (light[i], over[i].0);
            let mut out = [p[0] * s, p[1] * s, p[2] * s, p[3], p[4] * s * s];
            if none[i] { return out }
            self.round(i, 2, 1, |j, k| {
                if over[j].1 > 0. {
                    let k = k * (-sure.apart(i, j)).exp() * over[j].1 * (1. - over[j].0);
                    (0..3).for_each(|c| out[c] += light[j][c] * k);
                }
            });
            out
        }).collect();
        let work = self.graven(&sure, &light);
        light.par_iter_mut().zip(&work).for_each(|(l, w)| (0..3).for_each(|c| l[c] -= w[c]));
        // How much of the floor's light gets there, and the noise of that.
        let mut shade: Vec<[f32; 2]> = self.shade.iter().zip(&self.doubt).map(|(s, d)| if s[1] > 0. { [(s[0] / s[1]).clamp(0., 1.), *d] } else { [1., 0.] }).collect();
        for level in 0..5 {
            let step = 1i32 << level;
            // The noise said of one pixel is itself a guess: that of its neighbours with it.
            let near: Vec<[f32; 2]> = (0..n).into_par_iter().map(|i| {
                let (mut s, mut d, mut c, mut some) = (0., 0., 0., 0f32);
                self.round(i, 1, 1, |j, k| {
                    (d, c) = (d + shade[j][1] * k, c + k);
                    if !none[j] { (s, some) = (s + light[j][4] * k, some + k) }
                });
                let mut noise = s / some.max(1e-9);
                // Where few samples in a hundred bring most of the light, a pixel that had none of them takes itself for dark and sure,
                // and stays as a black speck: it is no surer than what is like it is on the whole.
                if level < 2 && !none[i] {
                    let (mut far, mut all) = (0f32, 0f32);
                    for dy in -3i32..=3 {
                        for dx in -3i32..=3 {
                            let (qx, qy) = ((i % w) as i32 + dx * 2, (i / w) as i32 + dy * 2);
                            if qx < 0 || qy < 0 || qx as usize >= w || qy as usize >= h { continue }
                            let j = qy as usize * w + qx as usize;
                            if none[j] { continue }
                            let k = (-sure.apart(i, j)).exp();
                            (far, all) = (far + light[j][4] * k, all + k);
                        }
                    }
                    noise = noise.max(0.6 * far / all.max(1e-9));
                }
                [noise, d / c]
            }).collect();
            let done: Vec<([f32; 5], [f32; 2])> = (0..n).into_par_iter().map(|i| {
                let p = light[i];
                let lp = bright(&p, base[i]);
                let floor = self.shade[i][1] > 0.;
                let (mut sum, mut all) = ([0f32; 5], 0f32);
                let (mut dark, mut darks) = ([0f32; 2], 0f32);
                let strand = self.strand(i);
                if strand.is_some() && level > 3 { return (p, shade[i]) }
                self.along(i, strand, step, |j, k| {
                    if floor && self.shade[j][1] > 0. {
                        let d = (shade[i][0] - shade[j][0]).abs() / (3. * near[i][1].min(near[j][1] * 4.).sqrt() + 0.003);
                        let s = k * (-d).exp();
                        dark = [dark[0] + shade[j][0] * s, dark[1] + shade[j][1] * s * s];
                        darks += s;
                    }
                    if none[i] || none[j] { return }
                    let q = light[j];
                    // An edge looks as noise does, but only where it is: what is sure of itself on both
                    // sides of it is left out of it.
                    let noise = near[i][0].min(near[j][0] * 2.);
                    let l = (lp - bright(&q, base[i])).abs() / (2.5 * noise.sqrt() + 1e-4 + lp.abs() * 0.004);
                    let k = k * (-(sure.apart(i, j) + l)).exp();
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
        let lit = light.par_iter().zip(&base).zip(&work).map(|((l, b), w)| std::array::from_fn(|c| (l[c] + w[c]).max(0.) * b[c])).collect();
        let shade = shade.iter().zip(&self.shade).map(|(d, s)| if s[1] > 0. { [d[0] * s[1], s[1]] } else { *s }).collect();
        (lit, light.iter().map(|l| l[3]).collect(), shade)
    }

    /// What of the light goes with fine work: scratches, pores, threads and brushed lines a pixel or a few
    /// wide, whose light no single pixel can tell from noise. How light changes with the way a place leans
    /// and how dull it is, is the same for those round it: it is found from them all at once (a line through
    /// their light, as in Bitterli 2016), taken off before the cleaning and put back after it.
    fn graven(&self, sure: &Sure, light: &[[f32; 5]]) -> Vec<V3> {
        // Sixty places in a round of nine pixels, on no lattice that threads could fall in step with.
        let near: Vec<(i32, i32)> = (1..=60).map(|k| {
            let (far, turn) = (9. * (k as f32 / 60.).sqrt(), k as f32 * 2.399_963);
            ((far * turn.cos()).round() as i32, (far * turn.sin()).round() as i32)
        }).collect();
        let [w, h] = self.size.map(|s| s as i32);
        let leans = |i: usize| { let n = self.normal[i]; [n[0], n[1], n[2], self.dull[i] * 0.5] };
        (0..light.len()).into_par_iter().map(|i| {
            let (x, y) = (i as i32 % w, i as i32 / w);
            let (own, bright) = (leans(i), light[i]);
            let dim = lum([bright[0], bright[1], bright[2]]) + 1e-6;
            // Not on an edge against nothing: how much light is there goes by how much of the thing is.
            if self.clear[i] > 0.01 || self.strand(i).is_some() { return [0.; 3] }
            // Everything from the pixel's own, so that small differences keep their digits.
            let (mut all, mut luck) = (1f32, bright[4]);
            let (mut f, mut l, mut ff, mut fl) = ([0f32; 4], [0f32; 3], [[0f32; 4]; 4], [[0f32; 3]; 4]);
            for (dx, dy) in &near {
                let (qx, qy) = (x + dx, y + dy);
                if qx < 0 || qy < 0 || qx >= w || qy >= h { continue }
                let j = (qy * w + qx) as usize;
                if self.clear[j] > 0.01 { continue }
                let k = (-sure.apart(i, j)).exp();
                if k < 0.01 { continue }
                // A lamp mirrored near by is no measure of how a place leans: what is far brighter than it has little to say.
                let much = lum([light[j][0], light[j][1], light[j][2]]) / (4. * dim).max(1e-9);
                let k = if much > 1. { k / (much * much) } else { k };
                let (g, q, q4) = (leans(j), light[j], light[j][4]);
                let (g, q): ([f32; 4], [f32; 3]) = (std::array::from_fn(|c| g[c] - own[c]), std::array::from_fn(|c| q[c] - bright[c]));
                (all, luck) = (all + k, luck + q4 * k);
                (0..3).for_each(|c| l[c] += q[c] * k);
                for a in 0..4 {
                    f[a] += g[a] * k;
                    (0..=a).for_each(|b| ff[a][b] += g[a] * g[b] * k);
                    (0..3).for_each(|c| fl[a][c] += g[a] * q[c] * k);
                }
            }
            let (f, l) = (f.map(|x| x / all), l.map(|x| x / all));
            // Nothing leans here, or too few are like it to say.
            if all < 12. || dot4(f, f) < 1e-8 { return [0.; 3] }
            for a in 0..4 {
                (0..=a).for_each(|b| ff[a][b] = ff[a][b] / all - f[a] * f[b]);
                (0..3).for_each(|c| fl[a][c] = fl[a][c] / all - f[a] * l[c]);
                // Leaning by less than this is no work of anybody's.
                ff[a][a] += 1.6e-5;
            }
            // Square root of a square, then down it and up again.
            for a in 0..4 {
                for b in 0..=a {
                    let s = ff[a][b] - (0..b).map(|k| ff[a][k] * ff[b][k]).sum::<f32>();
                    ff[a][b] = if a == b { s.max(1e-9).sqrt() } else { s / ff[b][b] };
                }
            }
            // What one pixel says of its luck is luck too: those round it have their say.
            let luck = 3. * bright[4].max(luck / all).sqrt();
            std::array::from_fn(|c| {
                let mut s = [0f32; 4];
                for a in 0..4 { s[a] = (fl[a][c] - (0..a).map(|k| ff[a][k] * s[k]).sum::<f32>()) / ff[a][a]; }
                for a in (0..4).rev() { s[a] = (s[a] - (a + 1..4).map(|k| ff[k][a] * s[k]).sum::<f32>()) / ff[a][a]; }
                // No more than the pixel itself may have by luck and what it has.
                (-dot4(s, f)).clamp(-l[c] - luck, -l[c] + luck)
            })
        }).collect()
    }

    /// Whether there is nothing at a pixel: no sample met a thing, nor any light. It has no part in the cleaning. Light given
    /// to it is a dot beside the thing, as far off as the cleaning looks, and what it gave would be missing on the edge.
    /// Its colour says nothing: a ray that met nothing brings white.
    fn none(&self, i: usize) -> bool { self.clear[i] > 1. - 1e-6 && self.light[i] == [0.; 3] }

    /// The way hair goes at a pixel that is mostly hair of one way.
    fn strand(&self, i: usize) -> Option<[f32; 2]> {
        let [a, b] = self.hair[i];
        let all = (a * a + b * b).sqrt();
        (all > 0.35).then(|| { let x = ((1. + a / all) / 2.).max(0.).sqrt(); [x, ((1. - a / all) / 2.).max(0.).sqrt().copysign(b)] })
    }

    /// The pixel so many further on along a hair.
    fn on(&self, i: usize, way: [f32; 2], by: i32) -> Option<usize> {
        let [w, h] = self.size.map(|s| s as i32);
        let off = |k: usize| (way[k] * by as f32 + 0.5).floor() as i32;
        let (x, y) = (i as i32 % w + off(0), i as i32 / w + off(1));
        (x >= 0 && y >= 0 && x < w && y < h).then(|| (y * w + x) as usize)
    }

    /// The pixels noise is evened out with: those round one, or of hair only those along it. Across it each pixel is
    /// other hairs, and a picture without them is one of felt.
    fn along(&self, i: usize, strand: Option<[f32; 2]>, step: i32, mut each: impl FnMut(usize, f32)) {
        let Some(way) = strand else { return self.round(i, 2, step, each) };
        for (o, k) in [(-2, 0.0625), (-1, 0.25), (0, 0.375), (1, 0.25), (2, 0.0625)] { if let Some(j) = self.on(i, way, o * step) { each(j, k) } }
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

    /// In glass a pixel's colour is itself found by luck; it is evened out with those like it, or
    /// what is divided by it would keep its specks.
    fn settle(&self) -> Sure<'_> {
        // A pixel that by luck never saw what those round it saw now and then is no surer than they
        // are. More than a straight edge's three must say so, or a solid thing by glass would lose its edge.
        let unsure = (0..self.unsure.len()).into_par_iter().map(|i| {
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
        let mut sure = Sure { film: self, color: self.color.clone(), unsure, none: (0..self.color.len()).into_par_iter().map(|i| self.none(i)).collect() };
        for step in [1, 2] {
            let color: Vec<V3> = (0..sure.color.len()).into_par_iter().map(|i| {
                if sure.unsure[i][0] < 1e-6 || sure.none[i] {
                    return sure.color[i];
                }
                let (mut sum, mut all) = ([0f32; 3], 0f32);
                self.round(i, 2, step, |j, k| {
                    if sure.none[j] { return }
                    // What is sure of its colour is another thing beside it.
                    let k = k * (-sure.apart(i, j)).exp() * if sure.unsure[j][0] < 1e-6 { 0.02 } else { 1. };
                    (0..3).for_each(|c| sum[c] += sure.color[j][c] * k);
                    all += k;
                });
                mul(sum, 1. / all)
            }).collect();
            sure.color = color;
        }
        sure
    }

    /// Bright places throw a halo round them: the light over white, spread over the picture.
    /// `long`: the longer side of the whole picture this is, or is a part of.
    pub fn bloom(&mut self, by: f32, exposure: f32, long: f32) {
        let [w, h] = self.size;
        let mut all = vec![[0f32; 3]; w * h];
        let over: Vec<V3> = self.light.iter().map(|l| {
            let m = l[0].max(l[1]).max(l[2]) * exposure;
            mul(*l, ((m - 1.).max(0.) / m.max(1e-6)).min(8. / m.max(1e-6)))
        }).collect();
        for share in [0.004, 0.012, 0.035, 0.08] {
            let r = (share * long).round().max(1.) as usize;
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
    // Rows blurred and laid down as columns: twice over, both ways are done and it stands as it did. Some rows at once, so
    // that what is written beside each other is read beside each other.
    const SOME: usize = 16;
    let pass = |px: &[V3], w: usize, h: usize| -> Vec<V3> {
        let rows: Vec<Vec<V3>> = px.par_chunks(w * SOME).map(|some| {
            let n = some.len() / w;
            let mut out = vec![[0f32; 3]; some.len()];
            for (y, row) in some.chunks_exact(w).enumerate().filter(|(_, row)| row.iter().any(|p| *p != [0.; 3])) {
                let mut sum = [0f64; 3];
                (0..r.min(w)).for_each(|x| (0..3).for_each(|k| sum[k] += row[x][k] as f64));
                for (x, to) in out.iter_mut().skip(y).step_by(n).enumerate() {
                    if x + r < w { (0..3).for_each(|k| sum[k] += row[x + r][k] as f64); }
                    if x > r { (0..3).for_each(|k| sum[k] -= row[x - r - 1][k] as f64); }
                    *to = sum.map(|s| (s / (2 * r + 1) as f64) as f32);
                }
            }
            out
        }).collect();
        let mut out = vec![[0f32; 3]; w * h];
        out.par_chunks_mut(h).enumerate().for_each(|(x, col)| {
            for (to, from) in col.chunks_mut(SOME).zip(&rows) {
                let n = to.len();
                to.copy_from_slice(&from[x * n..(x + 1) * n]);
            }
        });
        out
    };
    pass(&pass(px, w, h), h, w)
}

// ------------------------------------------------------------------ to a screen

#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum Tone {
    /// Khronos PBR Neutral: colours as they are given, only what is over white eased in. Its own toe takes nearly all of what
    /// the least of a colour's three has off all of them, once that is under .08: a grey cloth in half light came out navy, a brown
    /// one red. Ours takes at most .4 of it.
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
                let t = (low / 0.2).clamp(0., 1.);
                let off = 0.04 * t * (2. - t);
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
        self.png_by(deep, png::Compression::Balanced)
    }

    /// Writes DRAFT into its lower left corner, for whoever comes by it while the finished one is made.
    pub fn mark(&mut self) {
        // Each letter five rows of three.
        const WORD: [[u8; 5]; 5] = [[6, 5, 5, 5, 6], [6, 5, 6, 5, 5], [2, 5, 7, 5, 5], [7, 4, 6, 4, 4], [7, 2, 2, 2, 2]];
        let [w, h] = self.size;
        let one = (w.min(h) / 160).max(1);
        let (wide, high) = (21 * one, 7 * one);
        if w < wide || h < high { return }
        for y in 0..high {
            for x in 0..wide {
                let (r, c) = (y / one, x / one);
                let on = (1..6).contains(&r) && c > 0 && (c - 1) % 4 < 3 && WORD[(c - 1) / 4][r - 1] >> (2 - (c - 1) % 4) & 1 == 1;
                self.px[(h - high + y) * w + x] = if on { [1., 0.62, 0.1, 1.] } else { [0.02, 0.02, 0.02, 1.] };
            }
        }
    }

    /// One to be looked at now and not kept: some larger, and there several times as soon.
    pub fn png_soon(&self, deep: bool) -> Vec<u8> {
        self.png_by(deep, png::Compression::Fast)
    }

    fn png_by(&self, deep: bool, how: png::Compression) -> Vec<u8> {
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
        e.set_compression(how);
        e.write_header().and_then(|mut w| w.write_image_data(&data)).expect("a picture written to memory");
        out
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_blur_is_the_mean_of_what_is_near() {
        let (w, h) = (37usize, 21usize);
        let px: Vec<V3> = (0..w * h).map(|i| if i / w == 4 || i % 7 == 3 { [i as f32 * 0.01, 1., (i % 5) as f32] } else { [0.; 3] }).collect();
        for r in [1usize, 5, 30] {
            let got = boxed(&px, w, h, r);
            for (i, g) in got.iter().enumerate() {
                let (x, y) = (i % w, i / w);
                let near = |c: usize, n: usize| c.saturating_sub(r)..(c + r + 1).min(n);
                let sum = near(y, h).flat_map(|v| near(x, w).map(move |u| v * w + u)).fold([0f64; 3], |a, j| std::array::from_fn(|k| a[k] + px[j][k] as f64));
                let want = sum.map(|s| (s / ((2 * r + 1) * (2 * r + 1)) as f64) as f32);
                assert!((0..3).all(|k| (g[k] - want[k]).abs() < 1e-5), "{g:?} is not {want:?} at {x}, {y} with {r}");
            }
        }
    }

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
        assert!((c[0] - 0.57).abs() < 1e-3 && (c[1] - 0.27).abs() < 1e-3);
        // A dark one stays the colour it is: a bluish grey in the shade is no navy.
        let c = Tone::Neutral.map([0.020, 0.024, 0.030]);
        assert!(c[0] / c[2] > 0.5, "{c:?}");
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
