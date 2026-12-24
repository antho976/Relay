//! What hangs in the air of a picture: haze all round the subject, and smoke, dust or fire in a place.
//!
//! Light is thrown about in it once and many times over. How much comes to each place from the lamps,
//! shadows and all, is found before the picture is drawn: as it goes on towards the eye on a fine net of
//! the picture's own ([`Net::Eye`]) and on each cloud's places, and what comes from everything else (the
//! room, and the smoke's own light thrown on and on) on coarse ones, round after round until it settles.
//! A ray of the eye then only reads along its way, so smoke costs a picture no noise at all and little time.

use super::eye::Eye;
use super::flame::{Flame, PARTS};
use super::light::{Light, Odds};
use super::sample::{ball, hash, Sampler};
use super::scene::Scene;
use super::trace::Rules;
use crate::fluid::flow::{Look, Stir};
use crate::fluid::four::F4;
use crate::fluid::{Cloud, BLOCK};
use rayon::prelude::*;
use relay_mesh::math::{add, dot, mul, sub, V3};
use std::f32::consts::PI;
use std::sync::Arc;

/// Thin air all round, in a ball about the subject that is thickest in its middle.
#[derive(Debug, Clone, PartialEq)]
pub struct Haze {
    pub mid: V3,
    pub reach: f32,
    /// How much of its light goes straight on: 0 all ways alike, 0.9 nearly all.
    pub ahead: f32,
    /// Haze everywhere, and fog that lies low.
    pub layers: Vec<Layer>,
    /// Where it begins to turn to its colour far off, the way that is, and how many metres on it has.
    pub turns: (V3, V3, f32),
}

#[derive(Debug, Clone, PartialEq)]
pub struct Layer {
    /// How much of the light a metre of it stops at its thickest.
    pub thick: f32,
    /// What it leaves of the light it throws on.
    pub color: V3,
    /// The same of what is far off, when that is another.
    pub far: Option<V3>,
    /// It lies low: from this height it is half as thick each so many metres up.
    pub low: Option<[f32; 2]>,
    /// How uneven it is, and how wide its billows are.
    pub uneven: f32,
    pub billows: f32,
    pub seed: u32,
}

/// Smoke, dust or fire, somewhere.
#[derive(Debug, Clone)]
pub struct Puff {
    pub cloud: Arc<Cloud>,
    /// Where its source is, and how high it goes in metres.
    pub at: V3,
    pub size: f32,
    /// How much of the light a metre of it stops where it is as thick as it gets.
    pub thick: f32,
    pub color: V3,
    pub ahead: f32,
    /// What burns: the colour of its middle and its edge, and how bright it is.
    pub fire: [V3; 2],
    pub glow: f32,
}

/// Even places in the world, each with some light.
#[derive(Debug, Clone, Default)]
struct Room {
    n: [usize; 3],
    lo: V3,
    per: V3,
    v: Vec<[f32; 4]>,
}

impl Room {
    fn of(lo: V3, hi: V3, long: usize, least: usize) -> Room {
        let size = sub(hi, lo).map(|x| x.max(1e-6));
        let step = size[0].max(size[1]).max(size[2]) / long as f32;
        let n = size.map(|s| ((s / step).ceil() as usize).clamp(least, long));
        Room { n, lo, per: std::array::from_fn(|k| n[k] as f32 / size[k]), v: vec![[0.; 4]; n[0] * n[1] * n[2]] }
    }

    fn place(&self, i: usize) -> V3 {
        let q = [i % self.n[0], i / self.n[0] % self.n[1], i / (self.n[0] * self.n[1])];
        std::array::from_fn(|k| self.lo[k] + (q[k] as f32 + 0.5) / self.per[k])
    }

    #[inline]
    fn at(&self, p: V3) -> V3 {
        let q = F4::of(&[(p[0] - self.lo[0]) * self.per[0], (p[1] - self.lo[1]) * self.per[1], (p[2] - self.lo[2]) * self.per[2], 0.]);
        let v = Look::new(&self.v, self.n).at4(q).to();
        [v[0], v[1], v[2]]
    }

    /// Places where nothing hangs have no light (their fourth is 0): they take it from those beside
    /// them, or the edges of a cloud would be dark.
    fn spread(&mut self) {
        for _ in 0..2 {
            let [w, hi, _] = self.n;
            let n = self.n;
            let old = self.v.clone();
            self.v.par_iter_mut().enumerate().filter(|(i, _)| old[*i][3] <= 0.).for_each(|(i, o)| {
                let mut s = [0f32; 4];
                let q = [i % w, i / w % hi, i / (w * hi)];
                for (axis, by) in [(0, 1), (1, w), (2, w * hi)] {
                    if q[axis] > 0 && old[i - by][3] > 0. { (0..4).for_each(|k| s[k] += old[i - by][k]); }
                    if q[axis] + 1 < n[axis] && old[i + by][3] > 0. { (0..4).for_each(|k| s[k] += old[i + by][k]); }
                }
                if s[3] > 0. { *o = s.map(|x| x / s[3]); }
            });
        }
    }

    /// Each with those beside it: what luck there was in it goes.
    fn evened(&mut self) {
        let [w, h, d] = self.n;
        for step in [(1, w, 1), (w, h, w), (w * h, d, w * h)] {
            let (by, n, _) = step;
            let old = self.v.clone();
            self.v.par_iter_mut().enumerate().for_each(|(i, o)| {
                let q = i / by % n;
                let (a, b) = (if q > 0 { i - by } else { i }, if q + 1 < n { i + by } else { i });
                *o = std::array::from_fn(|k| old[i][k] * 0.5 + (old[a][k] + old[b][k]) * 0.25);
            });
        }
    }
}

/// The eye's own net through the haze: columns of its picture, each in so many depths.
#[derive(Debug, Clone)]
struct Net {
    eye: Eye,
    n: [usize; 3],
    near: f32,
    far: f32,
    v: Vec<[f32; 4]>,
    /// From the eye to each depth (one more of them than places): the light the haze sends from
    /// there on to the eye, and how much of what is behind gets through.
    sums: Vec<[f32; 4]>,
}

impl Net {
    /// All that the haze sends from before `p`, and how much of what is at `p` gets through it.
    #[inline]
    fn sum(&self, p: V3) -> F4 {
        let [x, y] = self.eye.see(p);
        let deep = -dot(sub(p, self.eye.at), self.eye.back);
        let n = [self.n[0], self.n[1], self.n[2] + 1];
        let q = F4::of(&[x * n[0] as f32, y * n[1] as f32, (deep - self.near) / (self.far - self.near) * self.n[2] as f32 + 0.5, 0.]);
        Look::new(&self.sums, n).at4(q)
    }

    /// Goes down each column once for all rays that come by it.
    fn summed(&mut self, h: &Haze, stir: &Stir, rest: &Room) {
        let [w, hi, d] = self.n;
        let deep = (self.far - self.near) / d as f32;
        let of = &*self;
        let cols: Vec<Vec<[f32; 4]>> = (0..w * hi).into_par_iter().with_min_len(16).map(|c| {
            let mut out = Vec::with_capacity(d + 1);
            let (mut l, mut left) = ([0f32; 3], 1f32);
            out.push([0., 0., 0., 1.]);
            // A ray to the side goes further from one depth to the next.
            let (sx, sy) = of.eye.slope(((c % w) as f32 + 0.5) / w as f32, ((c / w) as f32 + 0.5) / hi as f32);
            let long = deep * if of.eye.flat { 1. } else { (1. + sx * sx + sy * sy).sqrt() };
            for z in 0..d {
                let i = c + w * hi * z;
                let p = of.place(i);
                let within = h.within(p);
                if within > 0. {
                    let (b, r) = (of.v[i], rest.at(p));
                    let (mut stops, mut gives) = (0f32, [0f32; 3]);
                    for y in &h.layers {
                        let s = within * y.at(p) * y.billow(stir, p);
                        let color = y.color(h, p);
                        stops += s;
                        (0..3).for_each(|k| gives[k] += s * color[k] * (b[k] + r[k]));
                    }
                    if stops > 0. {
                        let go = (-stops * long).exp();
                        (0..3).for_each(|k| l[k] += left * gives[k] * (1. - go) / stops);
                        left *= go;
                    }
                }
                out.push([l[0], l[1], l[2], left]);
            }
            out
        }).collect();
        self.sums = (0..w * hi * (d + 1)).into_par_iter().map(|i| cols[i % (w * hi)][i / (w * hi)]).collect();
    }

    fn place(&self, i: usize) -> V3 {
        let [w, h, d] = self.n;
        let (x, y, z) = (i % w, i / w % h, i / (w * h));
        let deep = self.near + (self.far - self.near) * ((z as f32 + 0.5) / d as f32);
        let (sx, sy) = self.eye.slope((x as f32 + 0.5) / w as f32, (y as f32 + 0.5) / h as f32);
        let k = if self.eye.flat { 1. } else { deep };
        add(add(self.eye.at, mul(self.eye.back, -deep)), add(mul(self.eye.right, sx * k), mul(self.eye.up, sy * k)))
    }
}

/// A cloud where it hangs, with what is known of the light in it.
struct Hung {
    puff: Puff,
    /// Half as many places each way, for shadows and what is far from the eye.
    soft: Vec<f32>,
    soft_n: [usize; 3],
    lo: V3,
    hi: V3,
    step: f32,
    /// Lamps' light as it goes on to the eye; what comes from lamps, all ways alike; and all the rest.
    eye: Room,
    lamps: Room,
    rest: Room,
    /// Which of the picture's lights its fire is, and how that is aimed for.
    fire: Option<(usize, Arc<Flame>)>,
}

/// All that hangs in a picture's air.
pub struct Air {
    haze: Option<Haze>,
    net: Option<Net>,
    lamps: Room,
    rest: Room,
    hung: Vec<Hung>,
    stir: Stir,
    ready: bool,
    /// How fine it is worked out: 1 as a picture wants it, less for a quick look.
    fine: f32,
}

/// How much light goes on from one way to another, the cosine between them given (Henyey and Greenstein),
/// with a fifth of it all ways alike.
fn ahead(g: f32, cos: f32) -> f32 {
    let d = (1. + g * g - 2. * g * cos).max(1e-4);
    (0.8 * (1. - g * g) / (d * d.sqrt()) + 0.2) / (4. * PI)
}

/// Where a ray goes in and out of a box.
fn boxed(lo: V3, hi: V3, o: V3, d: V3, far: f32) -> Option<[f32; 2]> {
    let (mut a, mut b) = (0f32, far);
    for k in 0..3 {
        if d[k].abs() < 1e-12 {
            if o[k] < lo[k] || o[k] > hi[k] {
                return None;
            }
            continue;
        }
        let (x, y) = ((lo[k] - o[k]) / d[k], (hi[k] - o[k]) / d[k]);
        (a, b) = (a.max(x.min(y)), b.min(x.max(y)));
    }
    (b > a).then_some([a, b])
}

fn balled(mid: V3, r: f32, o: V3, d: V3, far: f32) -> Option<[f32; 2]> {
    let to = sub(mid, o);
    let b = dot(to, d);
    let off = sub(to, mul(d, b));
    let h = r * r - dot(off, off);
    if h <= 0. {
        return None;
    }
    let (a, b) = ((b - h.sqrt()).max(0.), (b + h.sqrt()).min(far));
    (b > a).then_some([a, b])
}

impl Haze {
    /// How thick all of it is at a place, billows left out.
    #[inline]
    fn even(&self, p: V3) -> f32 {
        let k = self.within(p);
        if k <= 0. { 0. } else { k * self.layers.iter().map(|l| l.at(p)).sum::<f32>() }
    }

    /// How much of its colour far off it has at a place.
    #[inline]
    fn turned(&self, p: V3) -> f32 {
        let (from, way, long) = self.turns;
        let t = (dot(sub(p, from), way) / long).clamp(0., 1.);
        t * t * (3. - 2. * t)
    }

    /// How much of it there is by how far from its middle.
    #[inline]
    fn within(&self, p: V3) -> f32 {
        let q = sub(p, self.mid);
        let k = (1. - dot(q, q) / (self.reach * self.reach)).max(0.);
        k * k
    }

    /// How much of the light gets from one end to the other.
    fn lets(&self, o: V3, d: V3, far: f32) -> f32 {
        let Some([a, b]) = balled(self.mid, self.reach, o, d, far) else { return 1. };
        // Exact where it does not lie low (Gauss, five points).
        const G: [(f32, f32); 5] = [(0.046_910_077, 0.118_463_44), (0.230_765_34, 0.239_314_34), (0.5, 0.284_444_45), (0.769_234_66, 0.239_314_34), (0.953_089_9, 0.118_463_44)];
        (-(b - a) * G.iter().map(|(x, w)| self.even(add(o, mul(d, a + (b - a) * x))) * w).sum::<f32>()).exp()
    }

}

impl Layer {
    #[inline]
    fn at(&self, p: V3) -> f32 {
        self.thick * self.low.map_or(1., |[z, half]| if p[2] <= z { 1. } else { (-(p[2] - z) / half * std::f32::consts::LN_2).exp() })
    }

    /// Its colour at a place in `h`.
    #[inline]
    fn color(&self, h: &Haze, p: V3) -> V3 {
        let Some(far) = self.far else { return self.color };
        let t = h.turned(p);
        std::array::from_fn(|k| self.color[k] + (far[k] - self.color[k]) * t)
    }

    fn billow(&self, stir: &Stir, p: V3) -> f32 {
        if self.uneven <= 0. {
            return 1.;
        }
        let k = 4. / self.billows;
        let q = [p[0] * k + self.seed as f32 * 3.3, p[1] * k, p[2] * k * 1.4];
        let a = stir.at(q);
        // Folded over itself: drifts and not spots.
        let b = stir.at([q[0] * 1.9 + a[0] * 0.7 + 5.2, q[1] * 1.9 + a[1] * 0.7, q[2] * 1.9 + a[2] * 0.7]);
        let c = stir.at([q[0] * 4.3 + b[0] * 0.5, q[1] * 4.3 + b[1] * 0.5 + 3.1, q[2] * 4.3]);
        (1. + self.uneven * (a[2] * 0.75 + b[0] * 0.55 + c[1] * 0.25)).max(0.04)
    }
}

impl Hung {
    fn new(puff: Puff, fine: f32) -> Hung {
        let c = &puff.cloud;
        let to = |p: [f32; 3]| add(puff.at, mul(p, puff.size));
        let (lo, hi) = (to(c.lo), to(c.hi()));
        let n = c.n.map(|n| n.div_ceil(2));
        let soft = (0..n[0] * n[1] * n[2]).into_par_iter().with_min_len(4096).map(|i| {
            let q = [i % n[0] * 2, i / n[0] % n[1] * 2, i / (n[0] * n[1]) * 2];
            (0..8).map(|k| {
                let p = [q[0] + (k & 1), q[1] + (k >> 1 & 1), q[2] + (k >> 2)];
                if (0..3).all(|j| p[j] < c.n[j]) { c.thick[p[0] + c.n[0] * (p[1] + c.n[1] * p[2])] } else { 0. }
            }).sum::<f32>() / 8.
        }).collect();
        let long = c.n.iter().copied().max().unwrap_or(2);
        let eye = Room::of(lo, hi, ((long as f32 * 0.5 * fine) as usize).clamp(8, 160), 4);
        let coarse = Room::of(lo, hi, ((28. * fine) as usize).max(8), 4);
        Hung { soft, soft_n: n, lo, hi, step: c.step * puff.size, eye, lamps: coarse.clone(), rest: coarse, fire: None, puff }
    }

    /// In the cloud's own places.
    #[inline(always)]
    fn own(&self, p: V3) -> V3 {
        std::array::from_fn(|k| (p[k] - self.lo[k]) / self.step)
    }

    #[inline]
    fn softly(&self, p: V3) -> f32 {
        let n = self.soft_n;
        let q: V3 = std::array::from_fn(|k| (p[k] - self.lo[k]) / (self.step * 2.) - 0.5);
        if (0..3).any(|k| !(q[k] >= 0. && q[k] < n[k] as f32 - 1.)) {
            return 0.;
        }
        let i = q.map(|x| x as usize);
        let f: V3 = std::array::from_fn(|k| q[k] - i[k] as f32);
        let a = i[0] + n[0] * (i[1] + n[1] * i[2]);
        let v = &self.soft;
        let row = |o: usize| v[a + o] + (v[a + o + 1] - v[a + o]) * f[0];
        let face = |o: usize| { let (s, t) = (row(o), row(o + n[0])); s + (t - s) * f[1] };
        let (s, t) = (face(0), face(n[0] * n[1]));
        s + (t - s) * f[2]
    }

    /// Whether there is anything at all near a place, and how far on along `d` the next block begins.
    #[inline]
    fn empty(&self, p: V3, per: V3) -> Option<f32> {
        let c = &self.puff.cloud;
        let q = self.own(p).map(|x| x / BLOCK as f32);
        let i: [usize; 3] = std::array::from_fn(|k| (q[k].max(0.) as usize).min(c.wide[k] - 1));
        if c.blocks[i[0] + c.wide[0] * (i[1] + c.wide[1] * i[2])] > 1e-3 {
            return None;
        }
        let out = (0..3).map(|k| {
            let to = if per[k] >= 0. { i[k] as f32 + 1. - q[k] } else { q[k] - i[k] as f32 };
            to.max(0.) * BLOCK as f32 * self.step * per[k].abs()
        }).fold(f32::MAX, f32::min);
        Some(out.max(self.step * 0.5))
    }

    /// How much of the light gets from one end to the other.
    fn lets(&self, o: V3, d: V3, far: f32) -> f32 {
        let Some([a, b]) = boxed(self.lo, self.hi, o, d, far) else { return 1. };
        let per = d.map(|x| 1. / if x.abs() < 1e-9 { 1e-9 } else { x });
        let (mut t, mut sum) = (a, 0.);
        let (step, most) = (self.step * 3., 9. / self.puff.thick.max(1e-9));
        while t < b && sum < most {
            if let Some(on) = self.empty(add(o, mul(d, t + step * 0.01)), per) {
                t += on;
                continue;
            }
            let go = step.min(b - t);
            sum += self.softly(add(o, mul(d, t + go * 0.5))) * go;
            t += go;
        }
        (-sum * self.puff.thick).exp()
    }

    /// Its fire as a light: what burns in it, in fewer places.
    fn flame(&self) -> Option<Flame> {
        const FEW: usize = 36;
        let c = &self.puff.cloud;
        let by = c.n.iter().max()?.div_ceil(FEW);
        let n = c.n.map(|n| n.div_ceil(by));
        let burns: Vec<V3> = (0..n[2]).into_par_iter().flat_map_iter(|z| {
            let mut layer = vec![[0f32; 3]; n[0] * n[1]];
            for k in z * by..((z + 1) * by).min(c.n[2]) {
                for y in 0..c.n[1] {
                    let row = c.n[0] * (y + c.n[1] * k);
                    for x in (0..c.n[0]).filter(|x| c.thick[row + x] > 1e-3 && c.heat[row + x] > 0.1) {
                        let o = &mut layer[x / by + n[0] * (y / by)];
                        // As the eye sees it, between the middles of places too.
                        for j in 0..8 {
                            let q = [x, y, k].map(|x| x as f32 + 0.25);
                            let q = [q[0] + (j & 1) as f32 * 0.5, q[1] + (j >> 1 & 1) as f32 * 0.5, q[2] + (j >> 2) as f32 * 0.5];
                            *o = add(*o, self.burns(q, c.at(q)));
                        }
                    }
                }
            }
            layer
        }).map(|b| mul(b, 1. / (8 * by * by * by) as f32)).collect();
        Flame::new(self.lo, self.step * by as f32, n, &burns)
    }

    /// Its own light at a place, a metre of it.
    fn burns(&self, q: V3, thick: f32) -> V3 {
        let h = self.puff.cloud.hot(q);
        let hot = ((h - 0.45) / 0.5).clamp(0., 1.);
        let warm = ((h - 0.10) / 0.4).clamp(0., 1.);
        let (a, b) = (hot * hot * 1.6, warm * warm * (1. - hot * 0.5));
        let k = self.puff.glow * self.puff.thick * thick;
        std::array::from_fn(|i| (self.puff.fire[0][i] * a + self.puff.fire[1][i] * b) * k)
    }
}

/// What a ray finds in the air on its way: how much gets through, and what is added.
#[derive(Debug, Clone, Copy)]
pub struct Way {
    pub lets: f32,
    pub light: V3,
    /// What of a fire's own light a path is to count; the eye's is with the rest.
    pub fire: V3,
}

/// Who asks: the eye, a path that has met something, or the air itself while it is worked out.
#[derive(Debug, Clone, Copy, PartialEq)]
pub enum Who<'a> {
    Eye,
    Path(Fire<'a>),
    Self_,
}

/// What of the fire on its way a path counts.
#[derive(Debug, Clone, Copy, PartialEq)]
pub enum Fire<'a> {
    None,
    /// None was aimed for.
    All,
    /// Its share, by the odds of each light where it comes from and the chance it had of going this way.
    Share(&'a Odds, f32),
}

impl Air {
    pub fn new(haze: Option<Haze>, puffs: Vec<Puff>, fine: f32) -> Air {
        let seed = haze.as_ref().map_or(0, |h| h.layers.iter().fold(0, |a, l| a ^ l.seed));
        let room = haze.as_ref().map_or_else(Room::default, |h| {
            let r = [h.reach; 3];
            Room::of(sub(h.mid, r), add(h.mid, r), ((22. * fine) as usize).max(8), 4)
        });
        Air { haze, net: None, lamps: room.clone(), rest: room, hung: puffs.into_iter().map(|p| Hung::new(p, fine)).collect(), stir: Stir::new(seed ^ 0x6861_7a65), ready: false, fine }
    }

    pub fn is_empty(&self) -> bool {
        self.haze.is_none() && self.hung.is_empty()
    }

    pub fn bytes(&self) -> usize {
        let r = |r: &Room| r.v.len() * 16;
        self.net.as_ref().map_or(0, |n| n.sums.len() * 16) + r(&self.lamps) + r(&self.rest) + self.hung.iter().map(|h| h.puff.cloud.bytes() + h.fire.as_ref().map_or(0, |f| f.1.bytes()) + h.soft.len() * 4 + r(&h.eye) + r(&h.lamps) + r(&h.rest)).sum::<usize>()
    }

    /// Fire lights what is round it: put among the lights, as long as there are fewer than `most`, for paths to aim at.
    pub fn lamps(&mut self, lights: &mut Vec<Light>, most: usize) {
        for h in self.hung.iter_mut().filter(|h| h.puff.glow > 0. && !h.puff.cloud.heat.is_empty()) {
            if let Some(f) = h.flame().filter(|_| lights.len() < most) {
                let f = Arc::new(f);
                h.fire = Some((lights.len(), f.clone()));
                lights.push(Light::fire(f));
            }
        }
    }

    /// How much of a lamp's light gets from one end to the other.
    pub fn lets(&self, o: V3, d: V3, far: f32) -> f32 {
        self.haze.as_ref().map_or(1., |h| h.lets(o, d, far)) * self.hung.iter().map(|h| h.lets(o, d, far)).product::<f32>()
    }

    /// As it is with no light in it but its own.
    #[cfg(test)]
    pub fn unlit(mut self) -> Air {
        self.ready = true;
        self
    }

    pub fn ready(&self) -> bool {
        self.ready
    }

    /// Along a ray: what gets through, and the light the air sends along it. `u` shifts where it looks.
    pub fn along(&self, o: V3, d: V3, far: f32, who: Who, u: f32) -> Way {
        let mut out = Way { lets: 1., light: [0.; 3], fire: [0.; 3] };
        let haze = self.haze.as_ref().and_then(|h| Some((h, balled(h.mid, h.reach, o, d, far)?)));
        let mut spans: [Option<[f32; 2]>; 8] = [None; 8];
        let (mut t, mut end) = haze.map_or((f32::MAX, 0.), |h| (h.1[0], h.1[1]));
        let mut any = false;
        for (s, h) in spans.iter_mut().zip(&self.hung) {
            *s = boxed(h.lo, h.hi, o, d, far);
            if let Some([a, b]) = s {
                (t, end, any) = (t.min(*a), end.max(*b), true);
            }
        }
        if t >= end {
            return out;
        }
        let eye = who == Who::Eye;
        // The eye's way through the haze is known already, all of it from any place to any other.
        let net = self.net.as_ref().filter(|_| eye && haze.is_some());
        let mut known = [0., 0., 0., 1.];
        let mut from = 1f32;
        if let Some(n) = net {
            known = n.sum(add(o, mul(d, t))).to();
            from = known[3].max(1e-4);
            if !any {
                let k = n.sum(add(o, mul(d, end))).to();
                return Way { lets: (k[3] / from).min(1.), light: std::array::from_fn(|i| ((k[i] - known[i]) / from).max(0.)), fire: [0.; 3] };
            }
        }
        let mut picks = [[0f32; PARTS]; 8];
        if let Who::Path(Fire::Share(..)) = who {
            for ((q, s), h) in picks.iter_mut().zip(&spans).zip(&self.hung) {
                if let (Some(_), Some((_, f))) = (s, &h.fire) {
                    *q = f.picks(o);
                }
            }
        }
        let per = d.map(|x| 1. / if x.abs() < 1e-9 { 1e-9 } else { x });
        // Of the haze this far at a time, of a cloud a place at a time.
        let long = if net.is_some() { end - t } else { haze.map_or(end - t, |h| (h.1[1] - h.1[0]) / 6.) };
        let mut first = u;
        // How much the clouds alone let through: what the net knows has the haze's own part in it.
        let mut clouds = 1f32;
        while t < end && out.lets > 2e-3 {
            let mut go = long * if first < 1. && net.is_none() { first.max(0.05) } else { 1. };
            let mut inside = [false; 8];
            let mut near = false;
            for (k, (s, h)) in spans.iter().zip(&self.hung).enumerate() {
                let Some([a, b]) = s else { continue };
                if t < *a - 1e-6 * h.step {
                    go = go.min(a - t);
                } else if t < *b {
                    match h.empty(add(o, mul(d, t + h.step * 0.01)), per) {
                        Some(on) => go = go.min(on),
                        None => {
                            let step = h.step * if eye { 1.25 } else { 4. };
                            go = go.min(if first < 1. { step * first.max(0.05) } else { step }).min((b - t).max(h.step * 0.05));
                            (inside[k], near) = (true, true);
                        }
                    }
                }
            }
            first = 1.;
            // Never less than a number so far out can tell from none, or a ray that only just touches it stands still for good.
            let go = go.min(end - t).max(1e-7).max(t * 2.4e-7);
            let p = add(o, mul(d, t + go * 0.5));
            t += go;
            let (mut stops, mut gives, mut burns) = (0f32, [0f32; 3], [0f32; 3]);
            if let (None, Some((h, [a, b]))) = (net, haze) {
                if t - go * 0.5 >= a && t - go * 0.5 <= b {
                    let within = h.within(p);
                    if within > 0. {
                        let l = add(self.lamps.at(p), self.rest.at(p));
                        for y in &h.layers {
                            let s = within * y.at(p);
                            let color = y.color(h, p);
                            stops += s;
                            (0..3).for_each(|k| gives[k] += s * color[k] * l[k]);
                        }
                    }
                }
            }
            if near {
                for (n, h) in self.hung.iter().enumerate().take(8).filter(|(n, _)| inside[*n]) {
                    let q = h.own(p);
                    let thick = if eye { h.puff.cloud.at(q) } else { h.softly(p) };
                    if thick <= 1e-5 {
                        continue;
                    }
                    let s = thick * h.puff.thick;
                    let l = add(h.rest.at(p), if eye { h.eye.at(p) } else { h.lamps.at(p) });
                    stops += s;
                    (0..3).for_each(|k| gives[k] += s * h.puff.color[k] * l[k]);
                    if h.puff.glow > 0. {
                        match (who, &h.fire) {
                            (Who::Eye, _) => gives = add(gives, h.burns(q, thick)),
                            (Who::Path(Fire::All), _) | (Who::Path(Fire::Share(..)), None) => burns = add(burns, h.burns(q, thick)),
                            (Who::Path(Fire::Share(odds, pdf)), Some((i, f))) => {
                                // The chance of having aimed for this very place, against that of having come by it.
                                let on = t - go * 0.5;
                                let (a, b) = (odds[*i] * f.chance(&picks[n], p) * on * on, pdf / f.deep);
                                burns = add(burns, mul(h.burns(q, thick), b * b / (a * a + b * b).max(1e-30)));
                            }
                            _ => {}
                        }
                    }
                }
            }
            let left = (-stops * go).exp();
            if stops > 0. {
                let k = out.lets * (1. - left) / stops;
                (0..3).for_each(|i| out.light[i] += gives[i] * k);
                (0..3).for_each(|i| out.fire[i] += burns[i] * k);
            }
            if let Some(n) = net {
                let k = n.sum(add(o, mul(d, t))).to();
                let much = clouds * (1. + left) * 0.5 / from;
                (0..3).for_each(|i| out.light[i] += (k[i] - known[i]).max(0.) * much);
                known = k;
                clouds *= left;
                out.lets = clouds * (k[3] / from).min(1.);
            } else {
                out.lets *= left;
            }
        }
        out
    }
}

impl Scene {
    /// The light of all lamps that gets to `p` in the air: with `to`, as much of it as goes on that way
    /// (`g` of it ahead); without, all of it over all ways.
    pub fn floating(&self, p: V3, to: Option<(V3, f32)>, seed: u32, many: u32) -> V3 {
        let odds = self.lights.odds(p, None);
        let mut sum = [0f32; 3];
        for i in 0..many {
            let mut r = Sampler::new(seed, 0x6169_7221, 7, i);
            if self.moves() {
                r = r.timed();
            }
            let u = r.two();
            // Lamps are taken in turn, each as often as it is worth.
            let pick = (i as f32 + r.one()) / many as f32;
            let Some(f) = self.aim(p, &odds, pick.min(0.999_999), u, r.when) else { continue };
            let far = if f.aim.far == f32::MAX { f32::MAX } else { f.aim.far * 0.9998 };
            let k = match to { Some((to, g)) => ahead(g, -dot(f.aim.way, to)), None => 1. / (4. * PI) };
            let open = self.open(p, f.aim.way, far, false, r.when).0;
            // What the world gives a path finds as well: each has its share.
            let share = if f.aim.deep > 0. {
                // Within a fire, what is next to a place would be all it got, now and then.
                let near = 0.3 * f.aim.deep;
                f.aim.far * f.aim.far / (f.aim.far * f.aim.far + near * near)
            } else if to.is_some() || f.aim.sole { 1. } else { let (a, b) = (f.aim.pdf, 1. / (4. * PI)); a * a / (a * a + b * b) };
            (0..3).for_each(|c| sum[c] += f.aim.glow[c] * open[c] * k * share / f.aim.pdf);
        }
        mul(sum, 1. / many as f32)
    }

    /// Works out the light in the air, once for the whole picture.
    pub fn light_air(&mut self, eye: &Eye, size: [u32; 2], rules: &Rules, seed: u32) {
        let Some(air) = self.air.take() else { return };
        self.air = Some(air);
        let air = self.air.as_ref().expect("put back above");
        let fine = air.fine;
        // What the lamps give, all ways alike, and what each place sees all round it.
        let many = ((40. * fine) as u32).max(12);
        let rays = ((48. * fine) as usize).max(16);
        struct Ray { d: V3, far: f32, light: V3 }
        let solve = |room: &Room, some: &(dyn Fn(V3) -> bool + Sync), id: u32| -> (Vec<[f32; 4]>, Vec<Vec<Ray>>) {
            (0..room.v.len()).into_par_iter().with_max_len(64).map(|i| {
                let p = room.place(i);
                if !some(p) {
                    return ([0.; 4], Vec::new());
                }
                let s = hash(seed ^ hash(i as u32 ^ id));
                let l = self.floating(p, None, s, many);
                let odds = self.lights.odds(p, None);
                let mut backs = 0;
                let seen: Vec<Ray> = (0..rays).map(|k| {
                    let mut r = Sampler::new(s, 11, 3, k as u32);
                    if self.moves() {
                        r = r.timed();
                    }
                    let d = ball(r.two());
                    let (far, light, front) = self.around(p, d, &odds, rules, &mut r);
                    backs += !front as usize;
                    Ray { d, far, light }
                }).collect();
                // One within something solid is dark, and would darken the air beside it.
                if backs * 4 > rays * 3 {
                    return ([0.; 4], Vec::new());
                }
                ([l[0], l[1], l[2], 1.], seen)
            }).unzip()
        };
        let haze = air.haze.as_ref().map(|h| solve(&air.lamps, &|p| h.even(p) > 0., 1));
        let hung: Vec<_> = air.hung.iter().enumerate().map(|(k, h)| {
            // A place of the coarse net is worth something when any of its smoke is near.
            let half = h.lamps.per.map(|p| 0.75 / p);
            solve(&h.lamps, &|p| (0..27).any(|i| { let q = [i % 3, i / 3 % 3, i / 9]; h.softly(std::array::from_fn(|k| p[k] + (q[k] as f32 - 1.) * half[k])) > 1e-3 }), 2 + k as u32)
        }).collect();

        // Round and round: each place gets what the others threw on in the round before.
        let mut now = self.air.take().expect("still there");
        let mut deep = 0f32;
        if let Some(h) = &now.haze {
            deep = -h.lets(sub(h.mid, [h.reach, 0., 0.]), [1., 0., 0.], f32::MAX).max(1e-9).ln();
        }
        for h in &now.hung {
            deep = deep.max(h.puff.thick * h.puff.cloud.step * h.puff.size * 40.);
        }
        let rounds = (3. + 2. * deep).min(28.) as usize;
        if let Some((l, _)) = &haze {
            now.lamps.v = l.clone();
            now.lamps.spread();
            now.lamps.evened();
        }
        for (h, (l, _)) in now.hung.iter_mut().zip(&hung) {
            h.lamps.v = l.clone();
            h.lamps.spread();
            h.lamps.evened();
        }
        let gather = |air: &Air, room: &Room, rays: &[Vec<Ray>]| -> Vec<[f32; 4]> {
            rays.par_iter().enumerate().with_min_len(16).map(|(i, rays)| {
                let p = room.place(i);
                let mut sum = [0f32; 3];
                for r in rays {
                    let w = air.along(p, r.d, r.far, Who::Self_, 1.);
                    (0..3).for_each(|k| sum[k] += w.light[k] + w.lets * r.light[k]);
                }
                let k = 1. / rays.len().max(1) as f32;
                [sum[0] * k, sum[1] * k, sum[2] * k, if rays.is_empty() { 0. } else { 1. }]
            }).collect()
        };
        let rests = |a: &Air| -> Vec<Vec<[f32; 4]>> { std::iter::once(&a.rest).chain(a.hung.iter().map(|h| &h.rest)).map(|r| r.v.clone()).collect() };
        let mut was = [Vec::new(), Vec::new()];
        for _ in 0..rounds {
            let new = haze.as_ref().map(|(_, r)| gather(&now, &now.rest, r));
            let more: Vec<_> = now.hung.iter().zip(&hung).map(|(h, (_, r))| gather(&now, &h.rest, r)).collect();
            was = [std::mem::take(&mut was[1]), rests(&now)];
            let own = std::iter::once(&mut now.rest).zip(new).chain(now.hung.iter_mut().map(|h| &mut h.rest).zip(more));
            for (r, v) in own {
                r.v = v;
                r.spread();
                r.evened();
            }
        }
        // Each round brings the same share of what the one before it did: so all that would still come is known.
        for (k, r) in std::iter::once(&mut now.rest).chain(now.hung.iter_mut().map(|h| &mut h.rest)).enumerate() {
            let much = |a: &[[f32; 4]], b: &[[f32; 4]]| a.iter().zip(b).map(|(a, b)| ((a[0] - b[0]) + (a[1] - b[1]) + (a[2] - b[2])) as f64).sum::<f64>();
            let (Some(a), Some(b)) = (was[0].get(k), was[1].get(k)) else { continue };
            let share = (much(&r.v, b) / much(b, a).max(1e-9)).clamp(0., 0.9) as f32;
            let on = share / (1. - share);
            r.v.iter_mut().zip(b).for_each(|(v, b)| (0..3).for_each(|c| v[c] += (v[c] - b[c]).max(0.) * on));
        }
        self.air = Some(now);

        // What of the lamps goes on to the eye, finely.
        let air = self.air.as_ref().expect("put back above");
        let some = ((10. * fine) as u32).max(4);
        let to_eye = |p: V3| if eye.flat { eye.back } else { relay_mesh::math::unit(sub(eye.at, p)) };
        let net = air.haze.as_ref().and_then(|h| {
            // As deep as the ball of haze is, from the eye on.
            let mid = -dot(sub(h.mid, eye.at), eye.back);
            let (near, far) = ((mid - h.reach).max(h.reach * 1e-3), mid + h.reach);
            if far <= near {
                return None;
            }
            let long = size[0].max(size[1]) as f32;
            let across = (150. * fine).max(24.);
            let n = [(size[0] as f32 / long * across).ceil() as usize, (size[1] as f32 / long * across).ceil() as usize, (64. * fine).max(16.) as usize].map(|n| n.max(4));
            let mut net = Net { eye: eye.clone(), n, near, far, v: Vec::new(), sums: Vec::new() };
            let v = (0..n[0] * n[1] * n[2]).into_par_iter().with_max_len(1024).map(|i| {
                let p = net.place(i);
                if h.even(p) <= 0. {
                    return [0.; 4];
                }
                let l = self.floating(p, Some((to_eye(p), h.ahead)), hash(seed ^ hash(i as u32 ^ 0x6579)), some);
                [l[0], l[1], l[2], 1.]
            }).collect();
            // What luck there was in single places goes; the edge of a beam is wider than that.
            let mut room = Room { n, v, ..Default::default() };
            room.spread();
            room.evened();
            net.v = room.v;
            net.summed(h, &air.stir, &air.rest);
            net.v = Vec::new();
            Some(net)
        });
        let eyes: Vec<Vec<[f32; 4]>> = air.hung.iter().enumerate().map(|(k, h)| {
            let half = h.eye.per.map(|p| 0.6 / p);
            let mut room = Room { v: (0..h.eye.v.len()).into_par_iter().with_max_len(1024).map(|i| {
                let p = h.eye.place(i);
                if !(0..8).any(|c| h.softly([p[0] + if c & 1 == 0 { half[0] } else { -half[0] }, p[1] + if c & 2 == 0 { half[1] } else { -half[1] }, p[2] + if c & 4 == 0 { half[2] } else { -half[2] }]) > 1e-4) && h.softly(p) <= 1e-4 {
                    return [0.; 4];
                }
                let l = self.floating(p, Some((to_eye(p), h.puff.ahead)), hash(seed ^ hash(i as u32 ^ 0x7075_6666 ^ k as u32)), some);
                [l[0], l[1], l[2], 1.]
            }).collect(), ..h.eye.clone() };
            room.spread();
            room.evened();
            room.v
        }).collect();
        let air = self.air.as_mut().expect("put back above");
        air.net = net;
        for (h, v) in air.hung.iter_mut().zip(eyes) {
            h.eye.v = v;
        }
        air.ready = true;
    }
}

/// A room without its light: how many places each way, where it begins, and how many of them a metre has.
#[cfg(feature = "gpu")]
pub(super) type Places = ([usize; 3], V3, V3);

/// A cloud where it hangs, before any light is found, as the graphics card takes it ([`super::gpu`]).
#[cfg(feature = "gpu")]
pub(super) struct Bare<'a> {
    pub puff: &'a Puff,
    pub soft: (&'a [f32], [usize; 3]),
    pub ends: [V3; 2],
    pub step: f32,
    /// Its fine room, and its two coarse ones.
    pub eye: Places,
    pub coarse: Places,
    pub fire: Option<(usize, &'a Flame)>,
}

#[cfg(feature = "gpu")]
impl Air {
    pub(super) fn haze(&self) -> Option<(&Haze, Places)> {
        self.haze.as_ref().map(|h| (h, (self.lamps.n, self.lamps.lo, self.lamps.per)))
    }

    pub(super) fn clouds(&self) -> impl ExactSizeIterator<Item = Bare<'_>> {
        let places = |r: &Room| (r.n, r.lo, r.per);
        self.hung.iter().map(move |h| Bare { puff: &h.puff, soft: (&h.soft, h.soft_n), ends: [h.lo, h.hi], step: h.step, eye: places(&h.eye), coarse: places(&h.lamps), fire: h.fire.as_ref().map(|(i, f)| (*i, &**f)) })
    }

    /// The whirls its billows are of, and how fine it is worked out.
    pub(super) fn stir(&self) -> (&[[f32; 4]], f32) {
        // All there is to it, named: with more, whoever adds it has to teach the shader or have it refused (gpu/load.rs, `named`).
        let Air { haze: _, net: _, lamps: _, rest: _, hung: _, stir, ready: _, fine } = self;
        (stir.cells(), *fine)
    }

    /// How many times over its light is thrown on.
    pub(super) fn rounds(&self) -> usize {
        let haze = self.haze.as_ref().map_or(0., |h| -h.lets(sub(h.mid, [h.reach, 0., 0.]), [1., 0., 0.], f32::MAX).max(1e-9).ln());
        (3. + 2. * self.hung.iter().fold(haze, |a, h| a.max(h.puff.thick * h.puff.cloud.step * h.puff.size * 40.))).min(28.) as usize
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    /// A ray that ends a hair's breadth into the haze, some metres out: a step as short as that is none at all in a number
    /// so large, and the march stood still there for good; on the card it took the whole picture with it.
    #[test]
    fn a_ray_that_only_touches_the_haze_gets_through_it() {
        let layer = Layer { thick: 0.15, color: [0.9; 3], far: None, low: None, uneven: 0., billows: 1., seed: 1 };
        for out in [3f32, 5., 9., 30.] {
            let air = Air::new(Some(Haze { mid: [out + 4., 0., 0.], reach: 4., ahead: 0.5, layers: vec![layer.clone()], turns: ([0.; 3], [0., 1., 0.], 1.) }), Vec::new(), 0.4).unlit();
            for k in 1..8 {
                let far = f32::from_bits(out.to_bits() + k);
                let w = air.along([0.; 3], [1., 0., 0.], far, Who::Path(Fire::All), 1.);
                assert!(w.lets > 0.999 && w.lets <= 1., "{out} {k}: {}", w.lets);
            }
        }
    }
}
