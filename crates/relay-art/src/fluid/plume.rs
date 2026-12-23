//! What rises from a place: points let go there and carried by the air, a million of them, so that a
//! wisp stays as thin as it was and folds over itself instead of blurring away with the air's cells.

use super::flow::{Flow, Look, Push, Stir};
use super::four::F4;
use super::Cloud;
use crate::render::sample::hash;
use rayon::prelude::*;
use serde::Serialize;
use std::sync::{Arc, Mutex};

/// How a kind of smoke is made. Lengths are cells of the air's box, times its steps.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Plume {
    pub n: [usize; 3],
    /// Places of the picture's grid in a cell.
    pub fine: usize,
    /// How wide what it comes from is, and how flat (1 a ball, 0 a disc).
    pub from: f32,
    pub tall: f32,
    /// How much of it comes from the rim rather than from all over: thin sheets.
    pub rim: f32,
    pub heat: f32,
    pub rise: f32,
    pub curl: f32,
    pub cool: f32,
    pub drag: f32,
    /// Air of the room moving: how fast, and how wide its whirls are.
    pub gust: f32,
    pub gusts: f32,
    /// Whirls finer than the cells, on the points alone: how fast, how wide, and how high up they start.
    pub stir: f32,
    pub stirs: f32,
    pub calm: f32,
    /// How far a point strays in a step, and how it grows thin: after how many steps, by half in how many.
    pub stray: f32,
    pub thins: [f32; 2],
    pub points: usize,
    /// How long it is let go; without end when 0.
    pub burst: usize,
    /// Thrown out in all ways at first, and turned round the middle.
    pub blast: f32,
    pub swells: f32,
    pub swirl: f32,
    /// Let go in so many threads round the rim, which turn; from all of it when 0.
    pub arms: u32,
    /// How unevenly it burns: tongues, some long and some short.
    pub tongues: f32,
    pub wind: [f32; 3],
    /// Steps until it stands as it will.
    pub full: usize,
    pub burns: bool,
    pub open: bool,
    pub seed: u32,
}

/// The kinds there are, for those who ask.
pub const KINDS: &[&str] = &["incense", "smoke", "steam", "chimney", "dust", "fire", "torch", "explosion", "magic"];

impl Plume {
    pub fn named(kind: &str) -> Option<Plume> {
        let wisp = Plume {
            n: [48, 48, 128], fine: 3, from: 0.8, tall: 0.3, rim: 0.85, heat: 1., rise: 0.10, curl: 0.014, cool: 0.006, drag: 0.004, gust: 0.06, gusts: 30., stir: 0.10, stirs: 9., calm: 40.,
            stray: 0.012, thins: [150., 110.], points: 1_600_000, burst: 0, blast: 0., swells: 0., swirl: 0., arms: 0, tongues: 0., wind: [0.; 3], full: 225, burns: false, open: true, seed: 1,
        };
        Some(match kind {
            // A thread that stands straight, then sways, then folds.
            "incense" => wisp,
            "smoke" => Plume { n: [64, 64, 128], from: 5., tall: 0.7, rim: 0.1, rise: 0.035, curl: 0.028, stir: 0.30, stirs: 6., calm: -4., gust: 0.06, stray: 0.05, thins: [50., 70.], points: 2_200_000, full: 200, ..wisp },
            "steam" => Plume { n: [64, 64, 96], from: 6., tall: 0.5, rim: 0.1, rise: 0.024, curl: 0.030, cool: 0.02, stir: 0.32, stirs: 6., calm: -5., gust: 0.05, stray: 0.09, thins: [45., 40.], points: 1_600_000, full: 160, ..wisp },
            "chimney" => Plume { n: [80, 64, 128], from: 5.5, tall: 0.4, rim: 0.1, rise: 0.055, curl: 0.035, stir: 0.30, stirs: 6., calm: 0., gust: 0.05, stray: 0.05, thins: [200., 200.], points: 2_600_000, full: 190, ..wisp },
            "dust" => Plume { n: [96, 80, 56], from: 7., tall: 0.4, rim: 0.2, heat: 0.7, rise: 0.02, curl: 0.05, cool: 0.03, drag: 0.03, stir: 0.55, stirs: 6., calm: -8., gust: 0.10, gusts: 14., stray: 0.09, thins: [26., 26.], points: 1_800_000, burst: 10, blast: 0.95, full: 90, tongues: 0.9, open: false, ..wisp },
            "fire" => Plume { n: [64, 64, 96], from: 9.5, tall: 0.32, rim: 0.1, heat: 1., rise: 0.13, curl: 0.055, cool: 0.04, drag: 0.02, stir: 0.50, stirs: 6., calm: -2., gust: 0.16, gusts: 14., stray: 0.03, thins: [16., 6.], points: 1_600_000, full: 100, tongues: 1.1, burns: true, open: false, ..wisp },
            "torch" => Plume { n: [48, 48, 96], from: 5., tall: 0.4, rim: 0.1, heat: 1., rise: 0.17, curl: 0.045, cool: 0.045, drag: 0.02, stir: 0.42, stirs: 5., calm: 1., gust: 0.10, gusts: 12., stray: 0.02, thins: [14., 5.], points: 1_200_000, full: 90, tongues: 0.8, burns: true, ..wisp },
            "explosion" => Plume { n: [96, 96, 96], from: 6., tall: 1., rim: 0.1, heat: 1.6, rise: 0.05, curl: 0.05, cool: 0.03, drag: 0.02, stir: 0.75, stirs: 9., calm: 0., gust: 0.06, gusts: 12., stray: 0.03, thins: [46., 22.], points: 2_400_000, burst: 7, blast: 1.6, swells: 0.8, full: 64, tongues: 0.9, burns: true, open: false, ..wisp },
            "magic" => Plume { n: [64, 64, 96], from: 17., tall: 0.05, rim: 1., heat: 0.1, rise: 0.02, curl: 0.01, cool: 0.05, drag: 0.02, stir: 0.75, stirs: 12., calm: -4., gust: 0.1, stray: 0.06, thins: [46., 22.], points: 1_600_000, swirl: 1.3, arms: 3, full: 130, burns: true, ..wisp },
            _ => return None,
        })
    }

    /// Where its source stands in the box.
    fn source(&self) -> [f32; 3] {
        let [w, h, d] = self.n.map(|n| n as f32);
        // What is blown aside starts by the side the wind comes from.
        let lean = |k: usize, n: f32| (n / 2. - (self.wind[k] * 8.).clamp(-0.32, 0.32) * n).clamp(self.from + 2., n - self.from - 2.);
        [lean(0, w), lean(1, h), if self.blast > 1. { (d * 0.24).max(self.from + 1.) } else if self.burns && !self.open {
            // Air comes to a fire from under it too, or it spreads along the floor.
            self.from * self.tall + 9.
        } else { self.from * self.tall + 2.5 }]
    }

    /// How high its box is above what it comes from, in cells: what 1 is to a [`Cloud`].
    fn high(&self) -> f32 {
        self.n[2] as f32 - self.source()[2]
    }

    /// The smoke at each of these steps, in order, made once and kept.
    pub fn at(&self, steps: &[usize]) -> Vec<Arc<Cloud>> {
        type Kept = Mutex<crate::cache::Lru<Cloud>>;
        static KEPT: std::sync::OnceLock<Kept> = std::sync::OnceLock::new();
        let kept = KEPT.get_or_init(|| Mutex::new(crate::cache::Lru::new(400 << 20)));
        let own = serde_json::to_string(self).unwrap_or_default();
        let key = |s: usize| *blake3::hash(format!("plume 1|{own}|{s}").as_bytes()).as_bytes();
        let found: Vec<Option<Arc<Cloud>>> = { let mut k = kept.lock().unwrap_or_else(|e| e.into_inner()); steps.iter().map(|s| k.get(&key(*s))).collect() };
        if let Some(all) = found.into_iter().collect::<Option<Vec<_>>>() {
            return all;
        }
        let mut out = Vec::with_capacity(steps.len());
        self.blow(steps, |i, cloud, _| {
            let c = Arc::new(cloud);
            kept.lock().unwrap_or_else(|e| e.into_inner()).put(key(steps[i]), c.clone(), c.bytes());
            out.push(c);
        });
        out
    }

    /// Lets it rise, and hands over the smoke at each of `steps` (rising numbers), with how fast its points went.
    pub fn blow(&self, steps: &[usize], mut each: impl FnMut(usize, Cloud, &Moved)) {
        let n = self.n;
        let src = self.source();
        let mut flow = Flow::new(n, self.open);
        let (gust, stir) = (Stir::new(self.seed), Stir::new(self.seed ^ 0x5bd1_e995));
        let last = steps.iter().copied().max().unwrap_or(0);
        // Points that are never seen are not let go: what is left of them at the last step is too thin.
        let long = ((self.thins[0] + self.thins[1] * 6.) * (1. + self.tongues * 0.7)) as usize;
        let lets = if self.burst > 0 { self.burst } else { (last + 1).max(1) };
        let alive = lets.min(long.max(1));
        let a_step = (self.points / alive.min(self.full).max(1)).max(1);
        let mut points: Vec<Point> = Vec::with_capacity(a_step * alive.min(last + 1));
        let push = Push { rise: self.rise, curl: self.curl, cool: self.cool, drag: self.drag, wind: self.wind };
        let mut told = 0;
        for s in 0..=last {
            let on = self.burst == 0 || s < self.burst;
            // The room's own air, slowly changing, so that nothing is quite even.
            let t = s as f32;
            let (k, r2) = (1. / self.gusts.max(1.), self.from.max(1.6));
            // It is as fast as said from the first, and kept so against what slows it.
            let part = if s == 0 { 1. } else { self.drag };
            flow.each(|p, c| {
                let g = gust.at([p[0] * k * 4. + t * 0.011, p[1] * k * 4. - t * 0.007, p[2] * k * 4. - t * 0.05]);
                for i in 0..3 {
                    c[i] += (g[i] * self.gust + if s == 0 { self.wind[i] } else { 0. }) * part;
                }
                let q = [p[0] - src[0], p[1] - src[1], p[2] - src[2]];
                let near = (1.4 - ((q[0] * q[0] + q[1] * q[1]) / (r2 * r2) + (q[2] / (r2 * self.tall.max(0.25) + 0.8)).powi(2)).sqrt()).clamp(0., 1.);
                if on && near > 0. {
                    c[3] += (self.heat - c[3]).max(0.) * near;
                    if self.blast > 0. {
                        let l = (q[0] * q[0] + q[1] * q[1] + q[2] * q[2]).sqrt().max(0.5);
                        for i in 0..3 {
                            c[i] += q[i] / l * self.blast * near * if i == 2 && self.blast < 1. { 0.2 } else { 1. };
                        }
                    }
                }
            });
            flow.swells = (on && self.swells > 0.).then_some((src, self.from, self.swells));
            flow.step(&push);
            if on {
                let first = points.len();
                points.extend((0..a_step).map(|i| self.let_go(src, (first + i) as u32, s, &stir)));
            }
            let (look, high) = (Look::new(&flow.v, n), src[2]);
            points.par_chunks_mut(8192).for_each(|part| for p in part {
                let at = F4::of(&[p.at[0], p.at[1], p.at[2], 0.]);
                // One let go within this step has only the rest of it to go: or they rise in beads.
                let part = (t + 1. - p.born).min(1.);
                let m = look.at4(at.add(look.at4(at).mul(F4::all(0.5 * part)))).to();
                // Finer whirls come in with height, and are as strong as the air there is fast.
                let up = ((p.at[2] - high - self.calm) / (self.calm + 12.)).clamp(0., 1.);
                let fast = (m[0] * m[0] + m[1] * m[1] + m[2] * m[2]).sqrt().min(1.5);
                let w = self.stir * up * (0.35 + 0.65 * fast);
                let mut go = [m[0], m[1], m[2]];
                if w > 0. {
                    let k = 4. / self.stirs;
                    let g = stir.at([p.at[0] * k, p.at[1] * k, p.at[2] * k - t * 0.06]);
                    let f = stir.at([p.at[0] * k * 2.3 + 7.1, p.at[1] * k * 2.3, p.at[2] * k * 2.3 - t * 0.1]);
                    for i in 0..3 {
                        go[i] += (g[i] + f[i] * 0.45) * w;
                    }
                }
                if self.swirl > 0. {
                    // Led round the middle and up whatever the air does, in a ring that draws in as it rises.
                    let q = [p.at[0] - src[0], p.at[1] - src[1]];
                    let r = q[0].hypot(q[1]).max(0.5);
                    let up = ((p.at[2] - high) / (n[2] as f32 * 0.8)).clamp(0., 1.);
                    let ring = self.from * (1. - 0.6 * up * (2. - up)) * (0.8 + 0.2 * (p.off[1] * 0.3 + 1.));
                    let (round, draw) = (self.swirl / r, (ring - r) * 0.06 / r);
                    go[0] += -q[1] * round + q[0] * draw;
                    go[1] += q[0] * round + q[1] * draw;
                    go[2] += self.swirl * (0.55 + 0.3 * up);
                }
                p.went = go;
                for i in 0..3 {
                    p.at[i] += go[i] * part;
                }
            });
            // Each strays by as much as its time, always the same way, so it blurs and never flickers.
            while told < steps.len() && steps[told] == s {
                each(told, self.laid(&points, s), &Moved { of: self, points: &points, step: s });
                told += 1;
            }
            // The oldest are let go of, a step's worth at a time.
            if points.len() > a_step * (alive + 64) {
                points.drain(..a_step * 64);
            }
        }
    }

    fn let_go(&self, src: [f32; 3], id: u32, step: usize, stir: &Stir) -> Point {
        let r = |k: u32| hash(id ^ hash(self.seed ^ (step as u32).wrapping_mul(0x85eb_ca6b) ^ k.wrapping_mul(0x9e37_79b9))) as f32 / u32::MAX as f32;
        let turn = if self.arms > 0 {
            let some = (r(1) * self.arms as f32).floor() + (r(20) + r(21) + r(22) - 1.5) * 0.09;
            (some / self.arms as f32 - (step as f32 + r(5)) * 0.004) * std::f32::consts::TAU
        } else { r(1) * std::f32::consts::TAU };
        let out = if r(2) < self.rim { 0.86 + 0.14 * r(3) } else { r(3).sqrt() } * self.from;
        let up = (r(4) * 2. - 1.) * self.from * self.tall * (1. - (out / self.from.max(1e-3)).powi(2) * 0.8).max(0.05).sqrt();
        // A fire or a cloud of smoke has no edge where it starts: most of it comes from the middle.
        let (out, up) = if self.rim < 0.15 && self.arms == 0 && self.burst == 0 {
            let far = (-2. * (1. - 0.94 * r(3)).ln()).sqrt() * 0.42;
            let b = (r(4) + r(15) + r(16)) * 2. / 3. - 1.;
            (far * self.from, (b * 1.5 + far * far * 0.8) * self.from * self.tall)
        } else { (out, up) };
        // Straying is as a bell: the sum of a few even ones.
        let bell = |k: u32| (r(k) + r(k + 1) + r(k + 2)) * 2. - 3.;
        let at = [src[0] + out * turn.cos(), src[1] + out * turn.sin(), src[2] + up];
        // Fuel comes in patches that wander: the more there is, the longer it burns.
        let long = if self.tongues > 0. {
            let k = 5.5 / self.from;
            let g = stir.at([at[0] * k, at[1] * k, at[2] * k + (step as f32 + r(5)) * 0.09]);
            // And there is less of it by the rim.
            (1. + self.tongues * (g[0] * 0.75 + g[1] * 0.3)).clamp(0.18, 2.4) * if self.burst == 0 { 1. - 0.7 * (out / self.from).min(1.).powi(2) } else { 1. }
        } else { 1. };
        Point { at, born: step as f32 + r(5), went: [0.; 3], off: [bell(6), bell(9), bell(12)], long }
    }

    /// How much of a point is left, and how hot it is.
    fn left(&self, p: &Point, step: usize) -> [f32; 2] {
        let age = (step as f32 + 1. - p.born).max(0.) / p.long;
        // A little is lost by each at its own time, so nothing goes out all at once.
        let old = (age - self.thins[0] * (0.7 + 0.15 * (p.off[0] + 2.).clamp(0., 4.))).max(0.) / self.thins[1].max(1.);
        // A flame comes up out of nothing.
        let new = if self.burns && self.burst == 0 { let a = (age / (self.thins[0] * 0.3)).min(1.); 0.1 + 0.9 * a * a } else { 1. };
        [(-old * 0.7).exp() * new, if self.burns { (1. - age / (self.thins[0] * 1.25 + self.thins[1] * 1.6)).clamp(0., 1.) } else { 0. }]
    }

    /// Each point laid between the eight places it is near. The points are first put in heaps by height,
    /// and each heap is laid by one thread, those next to each other never at once: so the sums are the
    /// same whichever thread is first, and no two threads want one place.
    fn laid(&self, points: &[Point], step: usize) -> Cloud {
        let k = self.fine as f32;
        let n = self.n.map(|x| x * self.fine);
        let slab = n[0] * n[1];
        const DEEP: usize = 8;
        let heaps = n[2].div_ceil(DEEP);
        struct Drop { at: u32, f: [f32; 3], much: [f32; 2] }
        let sorted: Vec<Vec<Vec<Drop>>> = points.par_chunks(1 << 16).map(|part| {
            let mut out: Vec<Vec<Drop>> = (0..heaps).map(|_| Vec::new()).collect();
            for p in part {
                let [w, h] = self.left(p, step);
                if w < 0.004 {
                    continue;
                }
                let age = (step as f32 + 1. - p.born).max(0.);
                let far = self.stray * age.sqrt() + 0.12;
                let q: [f32; 3] = std::array::from_fn(|i| (p.at[i] + p.off[i] * far) * k - 0.5);
                if (0..3).any(|i| !(q[i] >= 0. && q[i] < n[i] as f32 - 1.)) {
                    continue;
                }
                let i = q.map(|x| x as usize);
                out[i[2] / DEEP].push(Drop { at: (i[0] + n[0] * i[1] + slab * (i[2] % DEEP)) as u32, f: std::array::from_fn(|k| q[k] - i[k] as f32), much: [w, w * h] });
            }
            out
        }).collect();
        let mut both = vec![[0f32; 2]; slab * n[2]];
        for odd in [0, 1] {
            // A heap's points reach one layer into the next one's.
            let mut rest = &mut both[(odd * DEEP * slab).min(slab * n[2])..];
            let mut parts = Vec::with_capacity(heaps / 2 + 1);
            let mut z = odd;
            while z < heaps && !rest.is_empty() {
                let long = (2 * DEEP * slab).min(rest.len());
                let (own, more) = std::mem::take(&mut rest).split_at_mut(long);
                parts.push((z, own));
                (rest, z) = (more, z + 2);
            }
            parts.into_par_iter().for_each(|(z, own)| for d in sorted.iter().flat_map(|s| &s[z]) {
                let ([x, y, z], a) = (d.f, d.at as usize);
                for (w, a) in [((1. - y) * (1. - z), a), (y * (1. - z), a + n[0]), ((1. - y) * z, a + slab), (y * z, a + slab + n[0])] {
                    let o = &mut own[a..a + 2];
                    for (o, w) in o.iter_mut().zip([w * (1. - x), w * x]) {
                        o[0] += w * d.much[0];
                        o[1] += w * d.much[1];
                    }
                }
            });
        }
        drop(sorted);
        let (raw, hot): (Vec<f32>, Vec<f32>) = both.into_par_iter().map(|c| (c[0], c[1])).unzip();
        // Only the part with something in it is kept, a little air round it.
        let bounds = (0..n[2]).into_par_iter().filter_map(|z| {
            let mut b: Option<([usize; 2], [usize; 2])> = None;
            for y in 0..n[1] {
                let row = &raw[z * slab + y * n[0]..][..n[0]];
                let Some(first) = row.iter().position(|x| *x > 0.05) else { continue };
                let last = row.iter().rposition(|x| *x > 0.05).unwrap_or(first);
                let b = b.get_or_insert(([first, y], [last, y]));
                *b = ([b.0[0].min(first), b.0[1].min(y)], [b.1[0].max(last), b.1[1].max(y)]);
            }
            b.map(|(lo, hi)| ([lo[0], lo[1], z], [hi[0], hi[1], z]))
        }).reduce_with(|a, b| (std::array::from_fn(|k| a.0[k].min(b.0[k])), std::array::from_fn(|k| a.1[k].max(b.1[k]))));
        let cell = 1. / (self.high() * k);
        let src = self.source();
        let Some((lo, hi)) = bounds else {
            return Cloud { n: [2; 3], lo: [0.; 3], step: cell, thick: vec![0.; 8], heat: Vec::new(), ..Default::default() }.blocked();
        };
        let lo = lo.map(|x| x.saturating_sub(3));
        let m: [usize; 3] = std::array::from_fn(|k| (hi[k] + 4).min(n[k]) - lo[k]);
        // How thick is thick: the mean of the thickest tenth of what is there, looked at across.
        let cut = |v: &[f32]| -> Vec<f32> {
            (0..m[2]).into_par_iter().flat_map_iter(|z| (0..m[1]).flat_map(move |y| { let a = (lo[2] + z) * slab + (lo[1] + y) * n[0] + lo[0]; v[a..a + m[0]].iter().copied() })).collect()
        };
        let mut thick = softened(cut(&raw), m);
        let mut heat = if self.burns { softened(cut(&hot), m) } else { Vec::new() };
        heat.par_iter_mut().zip(&thick).for_each(|(h, t)| *h = if *t > 1e-3 { (*h / t).clamp(0., 1.) } else { 0. });
        // The box's own sides are never seen: what comes near them is gone.
        let edge = |i: usize, k: usize| {
            let (a, b) = ((i + lo[k]) as f32, n[k] as f32);
            let side = if k == 2 { if self.open || a > b * 0.5 { ((b - a) / (b * 0.22)).clamp(0., 1.) } else { 1. } } else { (a.min(b - a) / (b * 0.10)).clamp(0., 1.) };
            side * side * (3. - 2. * side)
        };
        let (ex, ey): (Vec<f32>, Vec<f32>) = ((0..m[0]).map(|x| edge(x, 0)).collect(), (0..m[1]).map(|y| edge(y, 1)).collect());
        // A point let go each step from a source this wide: as thick as the source's own column is 1.
        let one = self.full_thick();
        thick.par_chunks_mut(m[0] * m[1]).enumerate().for_each(|(z, layer)| {
            let ez = edge(z, 2) / one;
            for (i, t) in layer.iter_mut().enumerate() {
                *t *= ex[i % m[0]] * ey[i / m[0]] * ez;
            }
        });
        Cloud { n: m, lo: std::array::from_fn(|i| (lo[i] as f32 - src[i] * k) * cell), step: cell, thick, heat, ..Default::default() }.blocked()
    }

    /// How many points lie in a place where this kind is thick.
    fn full_thick(&self) -> f32 {
        let lets = if self.burst > 0 { self.burst } else { self.full };
        let a_step = self.points as f32 / lets as f32;
        // As if all of a step's stood in the source's disc, going up at half a cell a step.
        let k = self.fine as f32;
        if self.burst > 0 { self.points as f32 / (4. * (self.from * 2.6 * k).powi(3)) } else { a_step / (std::f32::consts::PI * (self.from.max(0.6) + 0.5).powi(2) * k * k * 0.6 * k) }
    }
}

/// One step of a bell each way: single points no longer show.
fn softened(v: Vec<f32>, n: [usize; 3]) -> Vec<f32> {
    let [w, h, d] = n;
    let pass = |v: &[f32], step: usize, at: &(dyn Fn(usize) -> (bool, bool) + Sync)| -> Vec<f32> {
        (0..v.len()).into_par_iter().with_min_len(8192).map(|i| {
            let (low, high) = at(i);
            v[i] * 0.5 + if low { 0. } else { v[i - step] * 0.25 } + if high { 0. } else { v[i + step] * 0.25 }
        }).collect()
    };
    let v = pass(&v, 1, &|i| (i % w == 0, i % w + 1 == w));
    let v = pass(&v, w, &|i| (i / w % h == 0, i / w % h + 1 == h));
    pass(&v, w * h, &|i| (i / (w * h) == 0, i / (w * h) + 1 == d))
}

/// A point of smoke: where it is, when it was let go, how it last went, and which way it strays.
#[derive(Debug, Clone, Copy)]
pub struct Point {
    pub at: [f32; 3],
    pub born: f32,
    pub went: [f32; 3],
    pub off: [f32; 3],
    /// How long it lasts, over the usual.
    pub long: f32,
}

/// The points at one step, for what wants to know how they move.
pub struct Moved<'a> {
    of: &'a Plume,
    points: &'a [Point],
    step: usize,
}

impl Moved<'_> {
    /// Sums over all points there still are, in whole numbers so that threads do not matter: `to` is told
    /// where one is and how fast it goes in a step, by the cloud's own measure, and how much of it is
    /// left, and says which of `n` sums it adds to.
    pub fn sums(&self, n: usize, to: impl Fn([f32; 3], [f32; 3], f32) -> Option<(usize, [i64; 3])> + Sync) -> Vec<[i64; 3]> {
        let (src, k) = (self.of.source(), 1. / self.of.high());
        self.points.par_chunks(1 << 17).map(|part| {
            let mut all = vec![[0i64; 3]; n];
            for p in part {
                let [w, _] = self.of.left(p, self.step);
                if w > 0.02 {
                    if let Some((i, v)) = to(std::array::from_fn(|i| (p.at[i] - src[i]) * k), p.went.map(|x| x * k), w) {
                        (0..3).for_each(|j| all[i][j] += v[j]);
                    }
                }
            }
            all
        }).reduce(|| vec![[0i64; 3]; n], |mut a, b| { a.iter_mut().zip(b).for_each(|(a, b)| (0..3).for_each(|k| a[k] += b[k])); a })
    }
}
