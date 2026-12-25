//! Short hair in a skin's own picture. A game draws no strand on a leg or a face, so what the strands
//! show there is baked: small hairs, each lying the way and as long as the coat has it, one over the
//! next like slates, and at a place of the picture the one on top. They run over a texture's seams.

use relay_mesh::math::{add, cross, dot, len, mul, sub, unit, V3};
use rayon::prelude::*;

#[derive(Debug, Clone, Copy)]
struct Hair {
    at: V3,
    n: V3,
    /// To its tip, as long as it is.
    to: V3,
    side: V3,
    /// Half as wide as it is at its widest, how far its middle bows aside, and a number of its own.
    wide: f32,
    bow: f32,
    own: f32,
    /// How much of itself it shows: 1 where it is as fine as a hair looks, less the wider it had to be made.
    clear: f32,
}

pub struct Nap {
    hairs: Vec<Hair>,
    /// Which hairs pass each box of space: where each bucket's begin, and all of them.
    from: Vec<u32>,
    of: Vec<u32>,
    cell: f32,
}

/// So many hairs at most, whatever beast in whatever picture: on a larger one each is wider.
const MOST: f32 = 420_000.;
/// How many lie over each other at a place, by the skin each covers.
const DEEP: f32 = 3.4;
/// Wider than this, in metres, one is no hair any more but a lock, and stands out less from those beside it.
const FINE: f32 = 0.0012;
/// How long the seen end of one is at most, in its widths.
const LONG: f32 = 13.;

fn mix(mut h: u32) -> u32 {
    h = (h ^ (h >> 16)).wrapping_mul(0x7feb_352d);
    h = (h ^ (h >> 15)).wrapping_mul(0x846c_a68b);
    h ^ (h >> 16)
}

fn die(a: u32, b: u32, seed: u32) -> f32 {
    (mix(mix(a.wrapping_mul(0x9e37_79b9) ^ seed).wrapping_add(b.wrapping_mul(0x85eb_ca6b))) >> 8) as f32 / (1 << 24) as f32
}

fn bucket(c: [i32; 3], many: usize) -> usize {
    (mix(mix(mix(c[0] as u32).wrapping_add(c[1] as u32)).wrapping_add(c[2] as u32)) as usize) & (many - 1)
}

impl Nap {
    /// Over these triangles: `like` says which way hair lies at a place and how long it is, `px` how
    /// wide a pixel of the picture is on each of them, `fine` how wide the thinnest hair may be, in metres.
    pub fn over(at: &[V3], tris: &[[u32; 3]], like: &(dyn Fn(V3, V3) -> (V3, f32) + Sync), px: &[f32], fine: f32, seed: u32) -> Nap {
        let faces: Vec<([V3; 3], V3, f32)> = tris.iter().map(|v| {
            let c = v.map(|v| at[v as usize]);
            let n = cross(sub(c[1], c[0]), sub(c[2], c[0]));
            (c, unit(n), len(n) / 2.)
        }).collect();
        // Narrower than the picture can show, all of them would be one grey.
        let mut wides: Vec<f32> = (0..tris.len()).map(|t| fine.max(1.7 * px.get(t).copied().unwrap_or(0.001))).collect();
        let share = |long: f32, wide: f32| DEEP / (0.62 * wide * long.min(LONG * wide));
        let longs: Vec<f32> = faces.par_iter().map(|(c, n, _)| like(mul(add(add(c[0], c[1]), c[2]), 1. / 3.), *n).1).collect();
        for _ in 0..4 {
            let all: f32 = faces.iter().zip(&longs).zip(&wides).map(|((f, l), w)| f.2 * share(*l, *w)).sum();
            if all <= MOST { break }
            wides.iter_mut().for_each(|w| *w *= (all / MOST).sqrt() * 1.02);
        }
        let hairs: Vec<Hair> = faces.par_iter().zip(&longs).enumerate().flat_map_iter(|(t, ((c, n, area), long))| {
            let (t, wide) = (t as u32, wides[t]);
            let (want, clump) = ((area * share(*long, wide)).min(MOST), 5.5 * wide);
            let many = want as u32 + u32::from(die(t, 1, seed) < want.fract());
            (0..many).map(move |k| {
                let d = |j: u32| die(t, k * 8 + j + 2, seed.wrapping_add(311));
                let (u, v) = (d(0).sqrt(), d(1));
                let p = add(mul(c[0], 1. - u), add(mul(c[1], u * (1. - v)), mul(c[2], u * v)));
                let (way, long) = like(p, *n);
                let long = (long.min(LONG * wide) * (0.70 + 0.55 * d(2))).max(2.5 * wide);
                // Those that grow side by side run together to a point, a little.
                let box_ = p.map(|x| (x / clump).floor() as i32);
                let mid: V3 = std::array::from_fn(|k| (box_[k] as f32 + 0.25 + 0.5 * die(mix(mix(box_[0] as u32).wrapping_add(box_[1] as u32)).wrapping_add(box_[2] as u32), k as u32, seed)) * clump);
                let in_ = sub(mid, p);
                let flat = |v: V3| sub(v, mul(*n, dot(v, *n)));
                let side = cross(*n, way);
                let to = unit(flat(add(add(mul(way, long), mul(side, long * 0.34 * (d(3) - 0.5))), mul(side, 0.55 * dot(in_, side)))));
                Hair { at: p, n: *n, to: mul(to, long), side: cross(*n, to), wide: wide * (0.36 + 0.30 * d(4)), bow: long * 0.16 * (d(5) - 0.5), own: d(6), clear: (FINE / wide).clamp(0.3, 1.) }
            }).collect::<Vec<_>>()
        }).collect();
        // Each goes in every box it passes, and in those just under it: skin falls away from a straight line.
        let cell = 3.6 * wides.iter().copied().fold(1e-6, f32::max);
        let buckets = (hairs.len().max(1) * 4).next_power_of_two();
        let passes = |h: &Hair| -> ([u32; 48], usize) {
            let (mut out, mut n) = ([0u32; 48], 0);
            let steps = ((len(h.to) / (0.5 * cell)).ceil() as usize).clamp(1, 9);
            for k in 0..=steps {
                let t = k as f32 / steps as f32;
                let p = add(h.at, add(mul(h.to, t), mul(h.side, h.bow * t * t)));
                for q in [p, sub(p, mul(h.n, 0.45 * cell * t)), add(p, mul(h.side, h.wide)), sub(p, mul(h.side, h.wide))] {
                    let b = bucket(q.map(|x| (x / cell).floor() as i32), buckets) as u32;
                    if n < out.len() && !out[..n].contains(&b) { out[n] = b; n += 1 }
                }
            }
            (out, n)
        };
        let all: Vec<([u32; 48], usize)> = hairs.par_iter().map(passes).collect();
        let mut from = vec![0u32; buckets + 1];
        for (b, n) in &all { b[..*n].iter().for_each(|b| from[*b as usize + 1] += 1) }
        for k in 0..buckets { from[k + 1] += from[k] }
        let (mut next, mut of) = (from.clone(), vec![0u32; from[buckets] as usize]);
        for (i, (b, n)) in all.iter().enumerate() { b[..*n].iter().for_each(|b| { of[next[*b as usize] as usize] = i as u32; next[*b as usize] += 1 }) }
        Nap { hairs, from, of, cell }
    }

    pub fn many(&self) -> usize { self.hairs.len() }

    /// The hair on top at a place: how high it lies there (0 none, 1 the top of all), how far along
    /// it that is, its own number, and where across it, -1 to 1.
    pub fn on(&self, p: V3, n: V3) -> [f32; 4] {
        let b = bucket(p.map(|x| (x / self.cell).floor() as i32), self.from.len() - 1);
        // Between the hairs of a coat their roots show softly; where none grows on this side there is nothing.
        let (mut best, mut clear, mut coat) = ([0., 0., 0.5, 0.], 0.6, false);
        for i in &self.of[self.from[b] as usize..self.from[b + 1] as usize] {
            let h = &self.hairs[*i as usize];
            let d = sub(p, h.at);
            let long = len(h.to);
            let a = dot(d, h.to) / (long * long);
            if !(0. ..1.).contains(&a) || dot(n, h.n) < 0.25 || dot(d, h.n).abs() > 0.45 * long { continue }
            coat = true;
            let w = h.wide * (0.55 + 0.45 * (a * 4.).min(1.)) * (1. - a * a * a);
            let k = (dot(d, h.side) - h.bow * a * a) / w.max(1e-7);
            if k.abs() >= 1. { continue }
            // Its end lies over the roots of the next; which of two beside each other is on top is luck.
            let high = 0.18 + 0.44 * a + 0.38 * h.own - 0.16 * k * k;
            if high > best[0] { (best, clear) = ([high, a, h.own, k], h.clear) }
        }
        if !coat { return best }
        let like = |x: f32, all: f32| all + (x - all) * clear;
        [like(best[0], 0.72), like(best[1], 0.7), like(best[2], 0.5), best[3]]
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn short_hair_covers_the_skin_it_is_baked_in() {
        let at = [[0., 0., 0.], [0.2, 0., 0.], [0.2, 0.2, 0.], [0., 0.2, 0.]];
        let nap = |px: f32| Nap::over(&at, &[[0, 1, 2], [0, 2, 3]], &|_, _| ([0., 1., 0.], 0.012), &[px; 2], 0.0006, 3);
        let s = nap(0.0005);
        let here = |i: usize| s.on([0.03 + 0.0007 * (i % 200) as f32, 0.03 + 0.0007 * (i / 200) as f32, 0.], [0., 0., 1.]);
        let all: Vec<[f32; 4]> = (0..40_000).map(here).collect();
        // Roots alone: less than the lowest of a hair gives.
        let bare = all.iter().filter(|x| x[0] < 0.29).count();
        assert!(bare < 40_000 * 8 / 100, "{bare} of 40000 places have no hair on them");
        // It is hairs: a step across them another begins, a step along them the same goes on.
        let same = |by: [f32; 2]| (0..4000).filter(|i| { let p = [0.03 + 0.0017 * (i % 80) as f32, 0.03 + 0.0025 * (i / 80) as f32, 0.]; s.on(p, [0., 0., 1.])[2] == s.on([p[0] + by[0], p[1] + by[1], 0.], [0., 0., 1.])[2] }).count();
        assert!(same([0., 0.001]) > same([0.001, 0.]) * 2, "{} {}", same([0., 0.001]), same([0.001, 0.]));
        // On the other side of a thin ear they do not show.
        assert_eq!(s.on([0.1, 0.1, 0.], [0., 0., -1.])[0], 0.);
        // Drawn as wide as a lock they stand out less from each other, or a leg looks like bark.
        let spread = |of: &Nap| { let v: Vec<f32> = (0..4000).map(|i| of.on([0.03 + 0.0017 * (i % 80) as f32, 0.03 + 0.0025 * (i / 80) as f32, 0.], [0., 0., 1.])[2]).collect(); let m = v.iter().sum::<f32>() / 4000.; (v.iter().map(|x| (x - m) * (x - m)).sum::<f32>() / 4000.).sqrt() };
        assert!(spread(&nap(0.002)) < 0.5 * spread(&s), "{} {}", spread(&nap(0.002)), spread(&s));
        // A small picture has fewer and wider ones; none asks for more than there may be.
        assert!(nap(0.01).many() < s.many() / 20 && nap(1e-7).many() as f32 <= MOST * 1.1, "{} {}", s.many(), nap(1e-7).many());
        assert_eq!(nap(0.0005).on([0.1, 0.1, 0.], [0., 0., 1.]), s.on([0.1, 0.1, 0.], [0., 0., 1.]));
    }
}
