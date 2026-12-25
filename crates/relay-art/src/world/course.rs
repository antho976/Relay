//! Water and ways on the land: streams cut into it that go down in steps, pools, a lake, and paths.
//!
//! All of it is laid on the finished heights: a stream finds how high its water is all along, is given
//! its falls, and the ground is brought down (or up) to its bed and its banks. The same heights are asked
//! for by the water's own surface ([`super::water`]), so the two always meet.

use super::land::Map;
use crate::sculpt::grid::smoothstep;
use crate::tex::noise;
use relay_mesh::math::V3;
use serde::Serialize;

#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Stream {
    /// Places down its course; one alone is where it springs, and it finds its own way.
    pub at: Vec<[f64; 2]>,
    pub width: f64,
    pub depth: f64,
    /// How many falls it goes down in; its own number when nothing is said.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub falls: Option<u32>,
    /// How many stones it has: 1 is a usual lot.
    #[serde(skip_serializing_if = "crate::world::spill::usual")]
    pub stones: f64,
}

#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Pool {
    pub at: [f64; 2],
    pub r: f64,
    pub depth: f64,
}

#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Path {
    pub at: Vec<[f64; 2]>,
    pub width: f64,
}

#[derive(Debug, Clone, Default, PartialEq, Serialize)]
pub struct Marks {
    #[serde(skip_serializing_if = "Vec::is_empty")]
    pub streams: Vec<Stream>,
    #[serde(skip_serializing_if = "Vec::is_empty")]
    pub pools: Vec<Pool>,
    #[serde(skip_serializing_if = "Vec::is_empty")]
    pub paths: Vec<Path>,
    /// How high its water stands wherever the land is lower.
    #[serde(skip_serializing_if = "Option::is_none")]
    pub lake: Option<f64>,
}

impl Marks {
    pub fn none(&self) -> bool {
        self.streams.is_empty() && self.pools.is_empty() && self.paths.is_empty() && self.lake.is_none()
    }

    pub fn wet(&self) -> bool {
        !self.streams.is_empty() || !self.pools.is_empty() || self.lake.is_some()
    }
}

/// A line on the map with how high it is all along.
#[derive(Debug, Clone)]
pub struct Line {
    pub p: Vec<[f32; 2]>,
    pub z: Vec<f32>,
    pub half: Vec<f32>,
    /// Metres from one place to the next.
    pub step: f32,
    /// How far its lips run up and down stream from side to side.
    ragged: f32,
    seed: u32,
    /// Where it leaps, how high its first stretch lies and how much a stretch goes down a metre: what it is made of.
    pub leaps: Vec<Leap>,
    first: f32,
    gentle: f32,
    pub width: f32,
}

/// One leap of a stream: how far down it, over how many metres its rock goes down there, and how high it is.
#[derive(Debug, Clone, Copy)]
pub struct Leap {
    pub at: f32,
    pub run: f32,
    pub high: f32,
}

impl Line {
    pub fn long(&self) -> f32 {
        self.step * (self.p.len() - 1) as f32
    }

    pub fn spot(&self, s: f32) -> (usize, f32) {
        let x = (s / self.step).clamp(0., (self.p.len() - 1) as f32);
        let i = (x as usize).min(self.p.len() - 2);
        (i, x - i as f32)
    }

    pub fn place(&self, s: f32) -> [f32; 2] {
        let (i, t) = self.spot(s);
        std::array::from_fn(|k| self.p[i][k] + (self.p[i + 1][k] - self.p[i][k]) * t)
    }

    /// The way it goes there, a metre of it.
    pub fn way(&self, s: f32) -> [f32; 2] {
        let (a, b) = (self.place(s - self.step), self.place(s + self.step));
        let d = [b[0] - a[0], b[1] - a[1]];
        let l = d[0].hypot(d[1]).max(1e-6);
        [d[0] / l, d[1] / l]
    }

    pub fn half(&self, s: f32) -> f32 {
        let (i, t) = self.spot(s);
        self.half[i] + (self.half[i + 1] - self.half[i]) * t
    }

    pub fn high(&self, s: f32) -> f32 {
        let (i, t) = self.spot(s);
        self.z[i] + (self.z[i + 1] - self.z[i]) * t
    }

    /// The water's height at a place `s` metres down it: a lip is no straight line across.
    pub fn level(&self, p: [f32; 2], s: f32) -> f32 {
        self.high(s + self.shift(p))
    }

    /// How much farther down than it is a place counts, so that no lip is straight.
    pub fn shift(&self, p: [f32; 2]) -> f32 {
        if self.ragged <= 0. { return 0. }
        let k = 1. / (self.ragged * 1.6);
        self.ragged * (noise::smooth([p[0] * k, p[1] * k, 0.4], self.seed, [0; 3]) + 0.5 * noise::smooth([p[0] * k * 2.7, p[1] * k * 2.7, 0.9], self.seed ^ 5, [0; 3]))
    }

    pub fn ragged(&self) -> f32 {
        self.ragged
    }

    /// The place `x` metres to the left of it, `s` metres down.
    pub fn across(&self, s: f32, x: f32) -> [f32; 2] {
        let (c, d) = (self.place(s), self.way(s));
        [c[0] - d[1] * x, c[1] + d[0] * x]
    }

    /// How far past its shore its top goes, times how wide it is.
    pub fn over(&self) -> f32 {
        1.16
    }

    /// How many leaps are behind a place.
    pub fn after(&self, s: f32) -> usize {
        self.leaps.iter().filter(|l| s > l.at + l.run * 0.5).count()
    }

    /// How high its water is in the stretch after `k` leaps, as if that went on for ever.
    pub fn flat(&self, s: f32, k: usize) -> f32 {
        if self.leaps.is_empty() { return self.high(s) }
        self.first - self.gentle * s - self.leaps[..k].iter().map(|l| l.high).sum::<f32>()
    }

    /// Times its depth: next to nothing over a lip, and a hollow where it lands.
    fn deep(&self, s: f32) -> f32 {
        let (less, more) = self.leaps.iter().map(|l| { let x = (s - l.at) / self.width; if x < 0. { -0.88 * (-(x * 2.4).powi(2)).exp() } else if s < l.at + l.run * 0.6 { -0.88 } else { 0.5 * (-((x - 0.35) * 2.6).powi(2)).exp() } }).fold((0f32, 0f32), |a, b| (a.0.min(b), a.1.max(b)));
        1. + if less < -0.02 { less } else { more }
    }
}

/// Still water: its middle at its height, and how far it goes each way round.
#[derive(Debug, Clone)]
pub struct Still {
    pub at: V3,
    pub rim: Vec<f32>,
}

impl Still {
    pub fn out(&self, a: f32) -> f32 {
        let x = (a / std::f32::consts::TAU).rem_euclid(1.) * self.rim.len() as f32;
        let i = x as usize % self.rim.len();
        self.rim[i] + (self.rim[(i + 1) % self.rim.len()] - self.rim[i]) * x.fract()
    }
}

/// What was laid.
#[derive(Debug, Clone, Default)]
pub struct Laid {
    pub lines: Vec<Line>,
    pub stills: Vec<Still>,
    pub lake: Option<f32>,
    /// Where water falls to, and how far it fell.
    pub feet: Vec<(V3, f32, f32)>,
    pub stones: Vec<super::spill::Stone>,
}

/// The heights that only go down and are nowhere over the ground: water cuts through what rises in its way, it is never dammed up.
fn downward(z: &[f32]) -> Vec<f32> {
    let mut low = f32::MAX;
    z.iter().map(|x| { low = low.min(*x); low }).collect()
}

fn smoothed(v: &[f32], wide: usize) -> Vec<f32> {
    let mut v = v.to_vec();
    for _ in 0..3 {
        let mut sum = vec![0f64; v.len() + 1];
        for i in 0..v.len() { sum[i + 1] = sum[i] + v[i] as f64 }
        v = (0..v.len()).map(|i| { let w = wide.min(i).min(v.len() - 1 - i); ((sum[i + w + 1] - sum[i - w]) / (2 * w + 1) as f64) as f32 }).collect();
    }
    v
}

/// A smooth line through some places, so many metres from one to the next.
fn drawn(at: &[[f32; 2]], step: f32) -> Vec<[f32; 2]> {
    let n = at.len();
    let g = |i: isize| -> [f32; 2] {
        if i < 0 { [2. * at[0][0] - at[1][0], 2. * at[0][1] - at[1][1]] } else if i as usize >= n { [2. * at[n - 1][0] - at[n - 2][0], 2. * at[n - 1][1] - at[n - 2][1]] } else { at[i as usize] }
    };
    let mut fine = Vec::new();
    for i in 0..n as isize - 1 {
        let (a, b, c, d) = (g(i - 1), g(i), g(i + 1), g(i + 2));
        let k = ((c[0] - b[0]).hypot(c[1] - b[1]) / step * 4.).ceil().clamp(4., 4000.) as usize;
        for j in 0..k {
            let t = j as f32 / k as f32;
            fine.push(std::array::from_fn(|q| 0.5 * (2. * b[q] + (c[q] - a[q]) * t + (2. * a[q] - 5. * b[q] + 4. * c[q] - d[q]) * t * t + (3. * b[q] - 3. * c[q] + d[q] - a[q]) * t * t * t)));
        }
    }
    fine.push(at[n - 1]);
    let mut out = vec![fine[0]];
    let mut left = step;
    for w in fine.windows(2) {
        let (mut a, b) = (w[0], w[1]);
        loop {
            let l = (b[0] - a[0]).hypot(b[1] - a[1]);
            if l < left { left -= l; break }
            a = [a[0] + (b[0] - a[0]) * left / l, a[1] + (b[1] - a[1]) * left / l];
            out.push(a);
            left = step;
        }
    }
    if out.len() < 2 { out.push(at[n - 1]) }
    out
}

/// How near each place of the map is to a line, where it is near at all: metres to it, and how far down it that is.
fn nearest(m: &Map, line: &Line, reach: f32) -> Vec<(u32, f32, f32)> {
    let half = m.step * (m.n - 1) as f32 / 2.;
    let mut best: std::collections::HashMap<u32, (f32, f32)> = std::collections::HashMap::new();
    // Long bits of it at once, for each is near to the same places.
    let hop = ((reach / line.step / 3.) as usize).max(1);
    for from in (0..line.p.len() - 1).step_by(hop) {
        let to = (from + hop).min(line.p.len() - 1);
        let some = &line.p[from..=to];
        let lim = |k: usize| { let (a, b) = some.iter().fold((f32::MAX, f32::MIN), |a, p| (a.0.min(p[k]), a.1.max(p[k]))); (((a - reach + half) / m.step).floor().max(0.) as usize, ((b + reach + half) / m.step).ceil().clamp(0., (m.n - 1) as f32) as usize) };
        let ((x0, x1), (y0, y1)) = (lim(0), lim(1));
        for y in y0..=y1 {
            for x in x0..=x1 {
                let p = [x as f32 * m.step - half, y as f32 * m.step - half];
                let (mut d2, mut at) = (f32::MAX, 0f32);
                for (j, w) in some.windows(2).enumerate() {
                    let e = [w[1][0] - w[0][0], w[1][1] - w[0][1]];
                    let q = [p[0] - w[0][0], p[1] - w[0][1]];
                    let t = ((q[0] * e[0] + q[1] * e[1]) / (e[0] * e[0] + e[1] * e[1]).max(1e-12)).clamp(0., 1.);
                    let d = (q[0] - e[0] * t).powi(2) + (q[1] - e[1] * t).powi(2);
                    if d < d2 { (d2, at) = (d, (from + j) as f32 + t) }
                }
                if d2 > reach * reach { continue }
                let e = best.entry((y * m.n + x) as u32).or_insert((f32::MAX, 0.));
                if d2.sqrt() < e.0 { *e = (d2.sqrt(), at * line.step) }
            }
        }
    }
    let mut out: Vec<(u32, f32, f32)> = best.into_iter().map(|(i, (d, s))| (i, d, s)).collect();
    out.sort_unstable_by_key(|x| x.0);
    out
}

/// How high the water is down its course: level stretches with falls between them.
#[allow(clippy::type_complexity)]
fn stepped(z: &[f32], step: f32, width: f32, falls: Option<u32>, seed: u32) -> (Vec<f32>, Vec<(f32, f32)>, Vec<Leap>, [f32; 2]) {
    let n = z.len();
    let long = step * (n - 1) as f32;
    let drop = z[0] - z[n - 1];
    let most = (long / (width * 2.4)).floor();
    let ask = falls.map_or_else(|| if drop / long < 0.012 { 0. } else { (drop / (width * 0.34)).round().min(most * 2.) }, |f| (f as f32).min(most * 2.)) as usize;
    if ask == 0 || drop < width * 0.05 { return (z.to_vec(), Vec::new(), Vec::new(), [z[0], 0.]) }
    let luck = |k: usize, s: i32| noise::unit(noise::hash(k as i32, s, 7, seed));
    // Where the ground has gone down by so much, so they stand where it is steep; those that would stand in one another are one.
    let mut at: Vec<f32> = Vec::new();
    let mut i = 0;
    for k in 0..ask {
        let to = z[0] - drop * (k as f32 + 0.5 + (luck(k, 1) - 0.5) * 0.5) / ask as f32;
        while i < n - 1 && z[i] > to { i += 1 }
        let s = i as f32 * step;
        if s > width * 0.6 && s < long - width * 0.4 && at.last().is_none_or(|l| s - l > width * (0.8 + 0.9 * luck(k, 5))) { at.push(s) }
    }
    let many = at.len();
    // What it goes down between them, and the height of the ground near the end of each stretch: it lies in the land, not on it.
    let gentle = (drop / long * 0.25).min(0.02);
    let of = |s: f32| z[((s / step) as usize).min(n - 1)];
    let mid: Vec<f32> = (0..=many).map(|k| { let (a, b) = (if k == 0 { 0. } else { at[k - 1] }, if k == many { long } else { at[k] }); let q = a + (b - a) * 0.8; of(q) + gentle * q }).collect();
    let mut out = vec![0f32; n];
    let mut feet = Vec::new();
    let mut fell = 0f32;
    let mut k = 0;
    let steps: Vec<(f32, f32)> = (0..many).map(|k| (at[k], (mid[k] - mid[k + 1]).max(0.))).collect();
    // Often in two leaps with a ledge between.
    let two = |k: usize, high: f32| (luck(k, 2) < 0.55 && high > width * 0.25).then(|| (0.35 + 0.3 * luck(k, 3), width * (0.15 + 0.25 * luck(k, 4))));
    let leaps = steps.iter().enumerate().flat_map(|(k, (at, high))| {
        let run = 0.10 * high + 0.12;
        match two(k, *high) { Some((share, on)) => vec![Leap { at: *at, run, high: share * high }, Leap { at: at + run + on, run, high: (1. - share) * high }], None => vec![Leap { at: *at, run, high: *high }] }
    }).filter(|l| l.high > 1e-4).collect();
    for (i, o) in out.iter_mut().enumerate() {
        let s = i as f32 * step;
        while k < many && s > steps[k].0 + steps[k].1 * 0.6 + width { fell += steps[k].1; k += 1 }
        let mut z = mid[0] - gentle * s - fell;
        if k < many {
            let (from, high) = steps[k];
            let run = 0.10 * high + 0.12;
            let leap = |a: f32| smoothstep(a, a + run, s);
            let part = if let Some((share, on)) = two(k, high) { share * leap(from) + (1. - share) * leap(from + run + on) } else { leap(from) };
            z -= high * part;
        }
        *o = z;
    }
    for (s, h) in steps { if h > width * 0.08 { feet.push((s + 0.12 * h + 0.2, h)) } }
    (out, feet, leaps, [mid[0], gentle])
}

/// Lays all of it on the land. Says why not in words.
pub fn lay(m: &mut Map, all: &Marks, seed: u32) -> Result<(), String> {
    let n = m.n;
    let half = m.step * (n - 1) as f32 / 2.;
    let place = |i: usize| [(i % n) as f32 * m.step - half, (i / n) as f32 * m.step - half];
    let mut wet = vec![0f32; n * n];
    let mut way = vec![0f32; n * n];
    let mut out = Laid { lake: all.lake.map(|z| z as f32), ..Default::default() };
    let inside = |p: &[f64; 2], what: &str| if p.iter().all(|x| x.abs() <= half as f64) { Ok(()) } else { Err(format!("{what} at ({}, {}) is off the land, which goes {half} metres each way from its middle", p[0], p[1])) };
    let fits = |w: f64, what: &str| if w as f32 >= m.step * 2.5 { Ok(()) } else { Err(format!("{what} {w} metres wide is too narrow for land with a height each {:.2} metres: res={} or more, or a wider one", m.step, ((2.5 * 2. * half as f64 / w).ceil() as usize + 1).next_power_of_two() + 1)) };
    // ---- pools
    for (k, p) in all.pools.iter().enumerate() {
        inside(&p.at, "a pool")?;
        fits(p.r * 2., "a pool")?;
        let (r, at) = (p.r as f32, p.at.map(|x| x as f32));
        let s = seed ^ 0x9001 ^ (k as u32 * 7919);
        let rim: Vec<f32> = (0..96).map(|j| { let (y, x) = (std::f32::consts::TAU * j as f32 / 96.).sin_cos(); r * (1. + 0.16 * noise::smooth([x * 1.1, y * 1.1, 0.3], s, [0; 3]) + 0.07 * noise::smooth([x * 3.1, y * 3.1, 0.7], s, [0; 3])) }).collect();
        let still = Still { at: [at[0], at[1], 0.], rim };
        let mut round: Vec<f32> = (0..96).map(|j| { let a = std::f32::consts::TAU * j as f32 / 96.; let q = still.out(a) * 1.1; m.at((at[0] + a.cos() * q) as f64, (at[1] + a.sin() * q) as f64) }).collect();
        round.sort_unstable_by(f32::total_cmp);
        let level = round[14];
        let far = r * 2.2;
        for (i, wet) in wet.iter_mut().enumerate() {
            let q = place(i);
            let d = [q[0] - at[0], q[1] - at[1]];
            if d[0].abs() > far || d[1].abs() > far { continue }
            let l = d[0].hypot(d[1]);
            let e = l / still.out(d[1].atan2(d[0]));
            let z = &mut m.h[i];
            if e < 1. {
                *z = level - p.depth as f32 * (1. - e * e).powf(0.6);
            } else {
                let edge = level + (0.10 + 0.22 * (l - l / e)).min(0.6 + r * 0.05);
                *z = edge + (*z - edge) * smoothstep(0., 1., (e - 1.) / (0.25 + ((*z - level).abs() / r).min(0.9)));
            }
            *wet = wet.max(1. - smoothstep(0.97, 1.06 + 0.5 / r, e));
        }
        out.stills.push(Still { at: [at[0], at[1], level], ..still });
    }
    // ---- streams
    for (k, w) in all.streams.iter().enumerate() {
        w.at.iter().try_for_each(|p| inside(p, "a stream"))?;
        fits(w.width, "a stream")?;
        let width = w.width as f32;
        let s = seed ^ 0x57ea ^ (k as u32 * 7919);
        let step = (width / 14.).max(m.step * 0.35);
        let at: Vec<[f32; 2]> = if w.at.len() == 1 { own_way(m, w.at[0], width)? } else { w.at.iter().map(|p| p.map(|x| x as f32)).collect() };
        let mut p = drawn(&at, step);
        // It winds a little of itself, and more where it is told no more than where to.
        let bend = width * if w.at.len() == 1 { 0.25 } else { 0.9 };
        let wild: Vec<[f32; 2]> = (0..p.len()).map(|i| {
            let d = i as f32 * step;
            let e = (d.min(step * (p.len() - 1) as f32 - d) / (width * 2.)).min(1.);
            let f = |q: f32| bend * e * noise::smooth([d / (width * 3.2), q, 0.2], s, [0; 3]);
            [f(0.3), f(7.7)]
        }).collect();
        p.iter_mut().zip(&wild).for_each(|(p, w)| { p[0] = (p[0] + w[0]).clamp(-half, half); p[1] = (p[1] + w[1]).clamp(-half, half) });
        // How high the ground is about it: the lowest of three places across.
        let raw: Vec<f32> = (0..p.len()).map(|i| {
            let (a, b) = (p[i.saturating_sub(1)], p[(i + 1).min(p.len() - 1)]);
            let d = [b[0] - a[0], b[1] - a[1]];
            let l = d[0].hypot(d[1]).max(1e-6);
            let side = [-d[1] / l * width * 0.45, d[0] / l * width * 0.45];
            [-1f32, 0., 1.].iter().map(|k| m.at((p[i][0] + side[0] * k) as f64, (p[i][1] + side[1] * k) as f64)).fold(f32::MAX, f32::min)
        }).collect();
        let even = downward(&smoothed(&raw, (width * 0.8 / step) as usize));
        let (z, feet, leaps, [first, gentle]) = stepped(&even, step, width, w.falls, s);
        let long = step * (p.len() - 1) as f32;
        let wide: Vec<f32> = (0..p.len()).map(|i| {
            let d = i as f32 * step;
            // Narrow at a lip, wide where it falls in.
            let near = feet.iter().map(|(f, h)| { let x = (d - f) / width; (h / width).min(1.) * (0.55 * (-(x - 0.9).powi(2) * 1.6).exp() - 0.35 * (-(x + 0.35).powi(2) * 6.).exp()) }).sum::<f32>();
            let end = (d / (width * 1.5)).min(1.).sqrt().max(0.25);
            width / 2. * end * (1. + 0.35 * noise::smooth([d / (width * 1.7), 3.3, 0.6], s ^ 3, [0; 3]) + near).clamp(0.45, 2.)
        }).collect();
        let line = Line { p, z, half: wide, step, ragged: width * 0.28, seed: s ^ 9, leaps, first, gentle, width };
        let depth = w.depth as f32;
        for (i, d, at) in nearest(m, &line, width * 4.5) {
            let i = i as usize;
            let q = place(i);
            // Its shore is no line either.
            let d = (d + width * 0.10 * noise::smooth([q[0] / width * 1.9, q[1] / width * 1.9, 0.2], s ^ 21, [0; 3]) + width * 0.05 * noise::smooth([q[0] / width * 5.3, q[1] / width * 5.3, 0.2], s ^ 22, [0; 3])).max(0.);
            let e = line.half(at);
            let level = line.level(q, at);
            let z = m.h[i];
            let bed = level - depth * line.deep(at + line.shift(q)) * (1. - (d / e).powi(2)).max(0.).powf(0.7) * (0.75 + 0.5 * noise::smooth([q[0] / width * 3., q[1] / width * 3., 0.6], s ^ 23, [0; 3]).abs());
            let still = out.stills.iter().any(|p| { let v = [q[0] - p.at[0], q[1] - p.at[1]]; v[0].hypot(v[1]) < p.out(v[1].atan2(v[0])) });
            // It lays gravel down on one side and cuts the other, by turns.
            let side = { let (c, w) = (line.place(at), line.way(at)); (w[0] * (q[1] - c[1]) - w[1] * (q[0] - c[0])).signum() };
            let bar = width * (0.05 + 1.5 * (side * noise::smooth([at / (width * 3.4), 0.5, 0.7], s ^ 24, [0; 3]) - 0.08).clamp(0., 0.62));
            m.h[i] = if d < e { if still { z.min(bed) } else { bed } } else if still { z } else {
                // A shelf of gravel that hardly rises out of the water, the bank a flood has cut behind it, and what it left of the ground.
                let on = (d - e - bar).max(0.);
                let shelf = level + width * 0.015 + (d - e).min(bar) * 0.05;
                let cut = (width * 0.055).min(1.5) * (0.75 + 0.6 * noise::smooth([q[0] / width * 0.8, q[1] / width * 0.8, 0.4], s ^ 25, [0; 3]));
                let edge = shelf + cut * smoothstep(0., width * 0.10, on) + on * (0.05 + 0.10 * (on / width).min(2.));
                let run = (1.5 * (z - level).abs()).clamp(width * 0.7, width * 3.2);
                edge + (z - edge) * smoothstep(0., 1., on / run)
            };
            let splash = feet.iter().map(|(f, h)| (h * 0.7 * (1. - (at - f - 0.4 * h).abs() / (h * 1.6 + 0.5))).max(0.)).fold(0f32, f32::max);
            wet[i] = wet[i].max(1. - smoothstep(e * 0.94, e + width * 0.16 + 0.5 + splash, d)).max(0.47 * (1. - smoothstep(e + bar * 0.9, e + bar * 1.05 + width * 0.05, d)));
        }
        for (f, h) in &feet {
            let q = line.place(f + 0.2 * h);
            out.feet.push(([q[0], q[1], line.high(*f + 0.3 * h + 0.3)], *h, line.half(*f)));
        }
        debug_assert!(long > 0.);
        if w.stones > 0. { let more = super::spill::stones(&line, m, w.stones as f32, s ^ 31); out.stones.extend(more) }
        out.lines.push(line);
    }
    // ---- a lake
    if let Some(z) = out.lake {
        for (i, w) in wet.iter_mut().enumerate() { *w = w.max(1. - smoothstep(z + 0.05, z + 0.7, m.h[i])) }
    }
    // ---- paths
    for (k, w) in all.paths.iter().enumerate() {
        w.at.iter().try_for_each(|p| inside(p, "a path"))?;
        fits(w.width, "a path")?;
        let width = w.width as f32;
        let s = seed ^ 0xFA7 ^ (k as u32 * 7919);
        let step = (width / 6.).max(m.step * 0.5);
        let mut p = drawn(&w.at.iter().map(|p| p.map(|x| x as f32)).collect::<Vec<_>>(), step);
        for (i, p) in p.iter_mut().enumerate() { let d = i as f32 * step; for (q, x) in p.iter_mut().enumerate() { *x = (*x + width * 0.45 * noise::smooth([d / (width * 5.), q as f32 * 7.4, 0.2], s, [0; 3])).clamp(-half, half) } }
        let z = smoothed(&p.iter().map(|p| m.at(p[0] as f64, p[1] as f64)).collect::<Vec<_>>(), (width * 1.2 / step) as usize);
        let line = Line { half: vec![width / 2.; p.len()], p, z, step, ragged: 0., seed: s, leaps: Vec::new(), first: 0., gentle: 0., width };
        for (i, d, at) in nearest(m, &line, width * 2.) {
            let i = i as usize;
            let dry = 1. - wet[i];
            let q = place(i);
            let e = d + width * 0.14 * noise::smooth([q[0] / width * 2.2, q[1] / width * 2.2, 0.2], s ^ 1, [0; 3]);
            let on = (1. - smoothstep(width * 0.45, width * 1.6, d)) * dry;
            m.h[i] += (line.high(at) - 0.03 * width - m.h[i]) * on;
            way[i] = way[i].max((1. - smoothstep(width * 0.30, width * 0.62, e)) * dry);
        }
    }
    (m.wet, m.way, m.laid) = (wet, way, out);
    Ok(())
}

/// The way water goes from a place on, over the land as it lies.
fn own_way(m: &Map, from: [f64; 2], width: f32) -> Result<Vec<[f32; 2]>, String> {
    let (n, half) = (m.n, m.step * (m.n - 1) as f32 / 2.);
    let cell = |x: f64| (((x as f32 + half) / m.step).round().max(1.) as usize).min(n - 2);
    let to = super::land::drains(m);
    let mut i = cell(from[1]) * n + cell(from[0]);
    let mut out = vec![from.map(|x| x as f32)];
    let hop = (width * 2.2 / m.step).ceil().max(2.) as usize;
    for k in 1.. {
        let next = to[i] as usize;
        let at = |i: usize| [(i % n) as f32 * m.step - half, (i / n) as f32 * m.step - half];
        if next == i || k > n * 8 { out.push(at(i)); break }
        i = next;
        if k % hop == 0 { out.push(at(i)) }
    }
    let l: f32 = out.windows(2).map(|w| (w[1][0] - w[0][0]).hypot(w[1][1] - w[0][1])).sum();
    if l < width * 3. { return Err(format!("a stream that springs at ({}, {}) runs only {l:.0} metres to the edge of the land or a hollow: start it higher up, or say where it goes with [(x, y), (x, y), ..]", from[0], from[1])) }
    Ok(out)
}

/// How far each place of the map is from where a mark is, in metres: two sweeps over it.
pub fn off(mark: &[f32], n: usize, step: f32) -> Vec<f32> {
    let mut d: Vec<f32> = mark.iter().map(|m| if *m > 0.5 { 0. } else { 1e9 }).collect();
    let s2 = std::f32::consts::SQRT_2;
    let mut go = |x: usize, y: usize, near: [(isize, isize, f32); 4]| {
        let mut b = d[y * n + x];
        for (dx, dy, l) in near {
            let (a, c) = (x as isize + dx, y as isize + dy);
            if a >= 0 && c >= 0 && a < n as isize && c < n as isize { b = b.min(d[c as usize * n + a as usize] + l) }
        }
        d[y * n + x] = b;
    };
    for y in 0..n { for x in 0..n { go(x, y, [(-1, 0, 1.), (0, -1, 1.), (-1, -1, s2), (1, -1, s2)]) } }
    for y in (0..n).rev() { for x in (0..n).rev() { go(x, y, [(1, 0, 1.), (0, 1, 1.), (1, 1, s2), (-1, 1, s2)]) } }
    d.iter_mut().for_each(|d| *d *= step);
    d
}
