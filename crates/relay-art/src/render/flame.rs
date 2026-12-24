//! Fire as a light: how much burns in each place of it, so that a path aims for where it burns and a wall right
//! beside a flame is lit by that flame's own shape.
//!
//! Its places are few (some thirty up its height, each with the mean of what burns there) and lie in [`PARTS`]
//! parts that give as much each. From a point a part is chosen by what it could give there, then a place in it by
//! what it gives, then a point in the place. Near by, where one point of a fire is nearly all there is to see, that
//! is a poor way; there what a path finds by itself along its line through the fire counts ([`super::volume`]),
//! and the two share by the chance each had.

use super::light::Aim;
use relay_mesh::math::{add, dot, len, mul, sub, V3};

pub const PARTS: usize = 8;

#[derive(Debug, Clone, Copy)]
struct Part {
    at: V3,
    r2: f32,
    /// What it gives each way.
    gives: f32,
    /// Its places among all of them.
    from: usize,
    to: usize,
}

#[derive(Debug, Clone, Copy)]
struct Place {
    lo: V3,
    /// What a metre of it gives.
    glow: V3,
    /// What its part gives up to here, of all it does.
    sum: f32,
}

#[derive(Debug)]
pub struct Flame {
    lo: V3,
    /// How wide a place is.
    pub wide: f32,
    n: [usize; 3],
    places: Vec<Place>,
    parts: Vec<Part>,
    /// Of each place of its box, the chance of a point there once its part is chosen, and that part.
    odds: Vec<(f32, u8)>,
    /// How far through it a way goes, about.
    pub deep: f32,
    pub glow: V3,
    /// Metres, squared, nearer than which it lights hardly more: 0 as it is. For a flame that is shown darker than it
    /// lights, or what stands in it would be white.
    pub soft: f32,
}

#[inline]
fn lum(c: V3) -> f32 {
    c[0] * 0.2126 + c[1] * 0.7152 + c[2] * 0.0722
}

impl Flame {
    /// `burns`: what a metre of each place of a box gives, `n` places of `wide` a side from `lo` on.
    pub fn new(lo: V3, wide: f32, n: [usize; 3], burns: &[V3]) -> Option<Flame> {
        let at = |i: usize| -> V3 { let q = [i % n[0], i / n[0] % n[1], i / (n[0] * n[1])]; std::array::from_fn(|k| lo[k] + q[k] as f32 * wide) };
        let all: f64 = burns.iter().map(|b| lum(*b) as f64).sum();
        // What hardly burns is left out: no path would aim there once in all its samples.
        let least = (all / burns.len().max(1) as f64 * 1e-4) as f32;
        let mut some: Vec<(usize, V3)> = burns.iter().copied().enumerate().filter(|(_, b)| lum(*b) > least).collect();
        if some.is_empty() {
            return None;
        }
        // Halved where it is longest, so that each half gives as much, three times over.
        let mut cuts = vec![0, some.len()];
        while cuts.len() <= PARTS {
            let mut next = vec![0];
            for c in cuts.windows(2) {
                let part = &mut some[c[0]..c[1]];
                if part.len() > 1 {
                    let ends = part.iter().fold(([f32::MAX; 3], [f32::MIN; 3]), |(a, b), p| { let q = at(p.0); (std::array::from_fn(|k| a[k].min(q[k])), std::array::from_fn(|k| b[k].max(q[k]))) });
                    let k = (0..3).max_by(|a, b| (ends.1[*a] - ends.0[*a]).total_cmp(&(ends.1[*b] - ends.0[*b]))).unwrap_or(2);
                    part.sort_by(|a, b| at(a.0)[k].total_cmp(&at(b.0)[k]).then(a.0.cmp(&b.0)));
                    let half = part.iter().map(|p| lum(p.1) as f64).sum::<f64>() / 2.;
                    let mut sum = 0f64;
                    let i = part.iter().position(|p| { sum += lum(p.1) as f64; sum >= half }).unwrap_or(0);
                    next.push(c[0] + (i + 1).min(part.len() - 1));
                }
                next.push(c[1]);
            }
            if next.len() == cuts.len() {
                break;
            }
            cuts = next;
        }
        let room = wide * wide * wide;
        let mut odds = vec![(0f32, 0u8); burns.len()];
        let (mut places, mut parts) = (Vec::with_capacity(some.len()), Vec::new());
        for (k, c) in cuts.windows(2).enumerate() {
            let part = &some[c[0]..c[1]];
            let gives: f64 = part.iter().map(|p| lum(p.1) as f64).sum();
            let mid: V3 = std::array::from_fn(|a| (part.iter().map(|p| (at(p.0)[a] + wide / 2.) as f64 * lum(p.1) as f64).sum::<f64>() / gives) as f32);
            let r2 = part.iter().map(|p| { let d = sub(add(at(p.0), [wide / 2.; 3]), mid); dot(d, d) as f64 * lum(p.1) as f64 }).sum::<f64>() / gives;
            let mut sum = 0f64;
            for (i, glow) in part {
                sum += lum(*glow) as f64;
                odds[*i] = ((lum(*glow) as f64 / gives) as f32 / room, k as u8);
                places.push(Place { lo: at(*i), glow: *glow, sum: (sum / gives) as f32 });
            }
            parts.push(Part { at: mid, r2: r2 as f32 + wide * wide * 0.25, gives: gives as f32 * room, from: c[0], to: c[1] });
        }
        let deep = parts.iter().map(|p| p.r2.sqrt()).sum::<f32>() / parts.len() as f32 * 2.;
        let glow = mul(places.iter().fold([0.; 3], |a, p| add(a, p.glow)), room);
        Some(Flame { lo, wide, n, places, parts, odds, deep, glow, soft: 0. })
    }

    /// All of it as numbers one after another, as the graphics card reads it (`gpu/wgsl/air.wgsl`).
    #[cfg(feature = "gpu")]
    pub(super) fn words(&self) -> Vec<u32> {
        let f = |v: &[f32]| v.iter().map(|x| x.to_bits()).collect::<Vec<u32>>();
        let mut o = f(&[self.lo[0], self.lo[1], self.lo[2], self.wide]);
        o.extend(self.n.map(|n| n as u32));
        let odds = 12 + 8 * self.parts.len() as u32;
        o.extend([self.deep.to_bits(), self.parts.len() as u32, odds, odds + 2 * self.odds.len() as u32, self.soft.to_bits()]);
        for p in &self.parts {
            o.extend(f(&[p.at[0], p.at[1], p.at[2], p.r2, p.gives]));
            o.extend([p.from as u32, p.to as u32, 0]);
        }
        self.odds.iter().for_each(|(x, part)| o.extend([x.to_bits(), *part as u32]));
        self.places.iter().for_each(|p| o.extend(f(&[p.lo[0], p.lo[1], p.lo[2], p.glow[0], p.glow[1], p.glow[2], p.sum])));
        o
    }

    pub fn bytes(&self) -> usize {
        self.odds.len() * 8 + self.places.len() * std::mem::size_of::<Place>()
    }

    /// How much light it can give a place, that faces `n`, or every way.
    pub fn worth(&self, p: V3, n: Option<V3>) -> f32 {
        self.parts.iter().map(|part| {
            let to = sub(part.at, p);
            let d2 = dot(to, to);
            part.gives / (d2 + part.r2) * n.map_or(1., |n| ((dot(to, n) + 2. * part.r2.sqrt()) / (d2 + part.r2).sqrt()).clamp(0., 1.))
        }).sum()
    }

    /// The chance of each of its parts being aimed for from a point.
    pub fn picks(&self, p: V3) -> [f32; PARTS] {
        let mut out = [0f32; PARTS];
        out.iter_mut().zip(&self.parts).for_each(|(o, part)| { let to = sub(part.at, p); *o = part.gives / (dot(to, to) + part.r2) });
        let all: f32 = out.iter().sum();
        out.map(|o| o / all.max(1e-30))
    }

    /// The chance of a point in it, by a cubic metre, from where its parts have those of `picks`.
    #[inline]
    pub fn chance(&self, picks: &[f32; PARTS], q: V3) -> f32 {
        let i: V3 = std::array::from_fn(|k| (q[k] - self.lo[k]) / self.wide);
        if (0..3).any(|k| !(i[k] >= 0. && i[k] < self.n[k] as f32)) {
            return 0.;
        }
        let (odds, part) = self.odds[i[0] as usize + self.n[0] * (i[1] as usize + self.n[1] * i[2] as usize)];
        picks[part as usize] * odds
    }

    /// How much of what a place so far off gives counts.
    #[inline]
    pub fn counts(&self, far: f32) -> f32 {
        if self.soft > 0. { far * far / (far * far + self.soft) } else { 1. }
    }

    pub fn aim(&self, p: V3, u: [f32; 2]) -> Option<Aim> {
        let picks = self.picks(p);
        let (mut x, mut k) = (u[0], 0);
        while k + 1 < self.parts.len() && x >= picks[k] {
            x -= picks[k];
            k += 1;
        }
        let part = &self.parts[k];
        // The part, the place in it and one way across that from the first number, by what is left of it each time.
        let x = (x / picks[k].max(1e-30)).clamp(0., 0.999_999);
        let some = &self.places[part.from..part.to];
        let i = some.partition_point(|s| s.sum <= x).min(some.len() - 1);
        let low = if i == 0 { 0. } else { some[i - 1].sum };
        let a = ((x - low) / (some[i].sum - low).max(1e-12)).clamp(0., 1.);
        let y = u[1] * 256.;
        let q = add(some[i].lo, mul([a, y.fract(), (y.floor() + 0.5) / 256.], self.wide));
        let to = sub(q, p);
        let far = len(to);
        let odds = lum(some[i].glow) / (part.gives).max(1e-30);
        (far > 1e-9).then(|| Aim { way: mul(to, 1. / far), far, glow: mul(some[i].glow, self.counts(far)), pdf: picks[k] * odds * far * far, sole: false, deep: self.deep })
    }
}
