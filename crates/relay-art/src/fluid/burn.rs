//! Fire that burns: air that rises through a bed of fuel, and in it, on places twice as fine, how much of what left the
//! fuel is still to burn. That runs down by the clock and not by thinning out, so a tongue ends where it is burnt up, in
//! an edge, and is torn by the same air that carries it. What a picture shows of it is worked out from there for each
//! pixel, so an edge is as sharp as the picture and not as the places.

use super::flow::{Flow, Look, Push, Stir};
use super::four::F4;
use rayon::prelude::*;
use relay_mesh::math::V3;

/// Places to a cell of the air, each way.
const FINE: usize = 2;
/// And so many of those, each way, are looked at or passed over together.
const BLOCK: usize = 8;
/// How far over a fire's foot its fuel may lie, in a tongue's thickness.
const HIGH: f32 = 3.6;
/// Steps of the air in which what leaves the fuel has gone up the fire's whole height.
pub const CLIMB: f32 = 26.;

/// A fire, in its own height.
#[derive(Debug, Clone, PartialEq)]
pub struct Burn {
    /// How far round its fuel lies, and how thick a tongue of it is.
    pub base: f32,
    pub slim: f32,
    /// Half as wide, and how high over its foot and how far under it, the room it has.
    pub side: f32,
    pub high: f32,
    pub low: f32,
    /// How much the air tears it.
    pub churn: f32,
    /// Cells of the air to its height.
    pub cells: f32,
    /// In how many steps of the air what leaves the fuel is burnt up.
    pub burns: f32,
    pub seed: u32,
}

/// What is seen of it straight from one side: how much of its core's colour, its main one and its edge's, how much it hides;
/// and how far what is seen goes in a step, in its height, to the right and up.
#[derive(Clone, Copy, Default)]
pub struct Seen {
    pub c: [f32; 4],
    pub way: [f32; 2],
}

fn ease(a: f32, b: f32, x: f32) -> f32 {
    let t = ((x - a) / (b - a)).clamp(0., 1.);
    t * t * (3. - 2. * t)
}

/// How much of what left the fuel is still to burn at a place, and a number of its own that goes along with it.
type Fuel = [f32; 2];

struct Lies<'a> {
    v: &'a [Fuel],
    n: [usize; 3],
}

impl Lies<'_> {
    /// The eight round a place (a place's middle at a half), and how far on it is from the first.
    #[inline(always)]
    fn eight(&self, p: V3) -> Option<([Fuel; 8], V3)> {
        let q: V3 = std::array::from_fn(|k| p[k] - 0.5);
        if (0..3).any(|k| !(q[k] >= 0. && q[k] < self.n[k] as f32 - 1.)) { return None }
        let i = q.map(|x| x as usize);
        let (w, s) = (self.n[0], self.n[0] * self.n[1]);
        let a = i[0] + w * i[1] + s * i[2];
        let row = |o: usize| { let c = &self.v[a + o..a + o + 2]; [c[0], c[1]] };
        let (r0, r1, r2, r3) = (row(0), row(w), row(s), row(s + w));
        Some(([r0[0], r0[1], r1[0], r1[1], r2[0], r2[1], r3[0], r3[1]], std::array::from_fn(|k| q[k] - i[k] as f32)))
    }

    #[inline(always)]
    fn mix(e: &[Fuel; 8], f: V3) -> Fuel {
        std::array::from_fn(|k| {
            let l = |a: usize, t: f32| e[a][k] + (e[a + 1][k] - e[a][k]) * t;
            let (a, b, c, d) = (l(0, f[0]), l(2, f[0]), l(4, f[0]), l(6, f[0]));
            let (a, c) = (a + (b - a) * f[1], c + (d - c) * f[1]);
            a + (c - a) * f[2]
        })
    }

    #[inline(always)]
    fn at(&self, p: V3) -> Fuel {
        self.eight(p).map_or([0.; 2], |(e, f)| Self::mix(&e, f))
    }
}

impl Burn {
    fn room(&self) -> [usize; 3] {
        let up = |x: f32, by: usize| ((x * self.cells).ceil() as usize).next_multiple_of(by);
        let side = up(self.side * 2., 16);
        [side, side, up(self.high + self.low, 16)]
    }

    /// Lets it burn and hands over a look at it from the front at each of `steps` (rising numbers): pictures of `size`, of
    /// `lo` (left, under its foot) and so wide and high.
    pub fn looks(&self, steps: &[usize], lo: [f32; 2], wide: [f32; 2], size: [usize; 2], mut each: impl FnMut(usize, Vec<Seen>)) {
        let n = self.room();
        let fine = n.map(|x| x * FINE);
        let k = FINE as f32;
        let foot = [n[0] as f32 / 2., n[1] as f32 / 2., self.low * self.cells];
        let mut air = Flow::new(n, true);
        let (stir, lots) = (Stir::new(self.seed ^ 0x6275_726e), Stir::new(self.seed ^ 0x6675_656c));
        let mut fuel = vec![[0f32; 2]; fine.iter().product()];
        let (mut there, mut next) = (fuel.clone(), fuel.clone());
        let (mut from, mut wind) = (vec![[0f32; 3]; fuel.len()], air.v.clone());
        let blocks = fine.map(|x| x.div_ceil(BLOCK));
        let mut some = vec![false; blocks.iter().product()];
        let slab = fine[0] * fine[1];
        let push = Push { rise: 0.27 * self.cells / 77., curl: 0.10 * self.churn, cool: 0.10, drag: 0.045, wind: [0.; 3] };
        let (base, slim) = (self.base * self.cells, self.slim * self.cells);
        // One no wider than a tongue or two has no parts that go out while others burn.
        let parts = ((self.base / self.slim - 1.) / 1.6).clamp(0.3, 1.);
        let last = steps.iter().copied().max().unwrap_or(0);
        let mut told = 0;
        for s in 0..=last {
            let t = s as f32;
            // Where fuel burns now: patches of it that wander, more in the middle than at the rim, some of it higher up.
            let gives = |p: V3| -> Fuel {
                let q = [p[0] - foot[0], p[1] - foot[1], p[2] - foot[2]];
                let r = q[0].hypot(q[1]) / (base + slim * 0.7);
                let f = 2.1 / slim;
                if r > 1.3 { return [0.; 2] }
                // It is no level sheet: it burns higher up here than there, and at its rim climbs what it burns on, so that a flame has roots
                // and no lower edge.
                let lies = lots.at([p[0] * f * 0.55 + 31., p[1] * f * 0.55, t * 0.008]);
                let up = q[2] / slim - r * r * (0.9 + 0.7 * lies[0]) - 0.8 * lies[1] * parts;
                if !(-1.0..=1.2).contains(&up) { return [0.; 2] }
                let g = lots.at([p[0] * f, p[1] * f, t * 0.06]);
                let h = lots.at([p[0] * f * 0.4 + 9., p[1] * f * 0.4, t * 0.035]);
                // Thick in its middle and nothing at its rim, above and below: it has no edge of its own. As thick through more
                // than the air goes in a step, or that would show in it as ribs.
                let much = 0.78 + 0.10 * (1. - parts) + (0.50 * g[0] + 0.34 * h[1]) * parts - 0.75 * r.powi(4) - 2.4 * ((up - 0.25 * g[1]).abs() - 0.36 * (1. - 0.75 * r * r).max(0.)).max(0.).powi(2);
                if much < 0.25 { return [0.; 2] }
                // Its threads come up out of the fuel as fast as it does, or they would lie across it in ribs.
                let own = lots.at([p[0] * f * 2.6 + 3., p[1] * f * 2.6, (p[2] - 2.6 * t) * 0.03]);
                [((much - 0.25) * 1.45).min(1.12), (0.5 + 0.55 * own[2] + 0.18 * own[0]).clamp(0., 1.)]
            };
            // The air as the fuel feels it: with whirls of its own, wider and stronger the higher and the faster it goes.
            wind.par_chunks_mut(n[0] * n[1]).zip(air.v.par_chunks(n[0] * n[1])).enumerate().for_each(|(z, (o, v))| for (i, (o, m)) in o.iter_mut().zip(v).enumerate() {
                let q = [(i % n[0]) as f32 + 0.5, (i / n[0]) as f32 + 0.5, z as f32 + 0.5];
                let up = ((q[2] - foot[2]) / self.cells).clamp(0., 1.2);
                let w = (m[0] * m[0] + m[1] * m[1] + m[2] * m[2]).sqrt().min(4.) * self.churn * (0.09 + 0.26 * up);
                if w < 1e-3 { *o = *m; continue }
                let f = 0.36;
                let a = stir.at([q[0] * f, q[1] * f, q[2] * f * 0.6 - t * 0.55]);
                let b = stir.at([q[0] * f * 2.2 + 5., q[1] * f * 2.2, q[2] * f * 1.5 - t * 1.1]);
                *o = [m[0] + (a[0] + 0.55 * b[0]) * w, m[1] + (a[1] + 0.55 * b[1]) * w, m[2] + (a[2] + 0.55 * b[2]) * w, 0.];
            });
            let (look, lies) = (Look::new(&wind, n), Lies { v: &fuel, n: fine });
            let goes = |p: V3| -> V3 { let m = look.at4(F4::of(&[p[0] / k, p[1] / k, p[2] / k, 0.])).to(); [m[0] * k, m[1] * k, m[2] * k] };
            let mid = |i: usize, z: usize| -> V3 { [(i % fine[0]) as f32 + 0.5, (i / fine[0]) as f32 + 0.5, z as f32 + 0.5] };
            // Only where there is fuel, or some may come to in a step, is there anything to work out.
            let near = |b: usize| -> bool {
                let q = [b % blocks[0], b / blocks[0] % blocks[1], b / (blocks[0] * blocks[1])];
                (q[2].saturating_sub(2)..(q[2] + 2).min(blocks[2])).any(|z| (q[1].saturating_sub(1)..(q[1] + 2).min(blocks[1])).any(|y| (q[0].saturating_sub(1)..(q[0] + 2).min(blocks[0])).any(|x| some[x + blocks[0] * (y + blocks[1] * z)])))
            };
            let low = [foot[2] - slim * 0.95, foot[2] + slim * HIGH].map(|z| (z * k / BLOCK as f32).max(0.) as usize);
            let on: Vec<bool> = (0..some.len()).map(|b| near(b) || (low[0]..=low[1]).contains(&(b / (blocks[0] * blocks[1])))).collect();
            let at = |i: usize, z: usize| i % fine[0] / BLOCK + blocks[0] * (i / fine[0] / BLOCK + blocks[1] * (z / BLOCK));
            // It burns down by the clock, sooner where there is little of it round.
            there.par_chunks_mut(slab).zip(from.par_chunks_mut(slab)).enumerate().for_each(|(z, (o, from))| for i in 0..slab {
                if !on[at(i, z)] { o[i] = [0.; 2]; continue }
                let p = mid(i, z);
                let v = goes(p);
                let v = goes([p[0] - v[0] * 0.5, p[1] - v[1] * 0.5, p[2] - v[2] * 0.5]);
                from[i] = [p[0] - v[0], p[1] - v[1], p[2] - v[2]];
                o[i] = lies.at(from[i]);
            });
            // There and back again, and what that loses is put back, within what was there.
            let again = Lies { v: &there, n: fine };
            next.par_chunks_mut(slab).enumerate().for_each(|(z, out)| for (i, o) in out.iter_mut().enumerate() {
                if !on[at(i, z)] { *o = [0.; 2]; continue }
                let (p, a) = (mid(i, z), z * slab + i);
                let (own, was) = (fuel[a], there[a]);
                let mut now = was;
                if own[0] > 0. || was[0] > 0. {
                    if let Some((e, _)) = lies.eight(from[a]) {
                        let v = goes(p);
                        let v = goes([p[0] + v[0] * 0.5, p[1] + v[1] * 0.5, p[2] + v[2] * 0.5]);
                        let b = again.at([p[0] + v[0], p[1] + v[1], p[2] + v[2]]);
                        for j in 0..2 {
                            let (lo, hi) = e.iter().fold((f32::MAX, f32::MIN), |(a, b), x| (a.min(x[j]), b.max(x[j])));
                            now[j] = (was[j] + (own[j] - b[j]) * 0.38).clamp(lo, hi);
                        }
                    }
                    now[0] = (now[0] - (0.75 + 0.9 * (1. - now[0]).max(0.)) / self.burns).max(0.);
                }
                let g = if (-1.3..HIGH + 0.15).contains(&((z as f32 / k - foot[2]) / slim)) { gives(p.map(|x| x / k)) } else { [0.; 2] };
                *o = if g[0] > now[0] { g } else { now };
            });
            std::mem::swap(&mut fuel, &mut next);
            some.par_iter_mut().enumerate().for_each(|(b, s)| {
                let q = [b % blocks[0], b / blocks[0] % blocks[1], b / (blocks[0] * blocks[1])].map(|x| x * BLOCK);
                *s = on[b] && (q[2]..(q[2] + BLOCK).min(fine[2])).any(|z| (q[1]..(q[1] + BLOCK).min(fine[1])).any(|y| fuel[q[0] + fine[0] * (y + fine[1] * z)..][..BLOCK.min(fine[0] - q[0])].iter().any(|f| f[0] > 0.)));
            });
            // What burns is hot, and what is hot rises.
            let burns = Lies { v: &fuel, n: fine };
            let gust = |p: V3| stir.at([p[0] * 0.13, p[1] * 0.13 + 20., p[2] * 0.13 - t * 0.12]);
            air.each(|p, c| {
                let y = burns.at(p.map(|x| x * k))[0];
                c[3] = c[3].max(ease(0., 0.35, y));
                let g = gust(p);
                (0..3).for_each(|i| c[i] += g[i] * 0.035 * self.churn);
            });
            // A draught that feeds itself would end as a jet, too quick for what it carries to be followed.
            let most = 4.4 * self.cells / 77.;
            air.each(|_, c| { let v = (c[0] * c[0] + c[1] * c[1] + c[2] * c[2]).sqrt(); if v > most * 0.7 { let k = (most * 0.7 + most * 0.3 * (1. - (-(v / most - 0.7) / 0.3).exp())) / v; (0..3).for_each(|i| c[i] *= k) } });
            air.step(&push);
            while told < steps.len() && steps[told] == s {
                each(told, self.look(&burns, &Look::new(&air.v, n), foot, lo, wide, size));
                told += 1;
            }
        }
    }

    fn look(&self, fuel: &Lies, air: &Look, foot: V3, lo: [f32; 2], wide: [f32; 2], size: [usize; 2]) -> Vec<Seen> {
        let k = FINE as f32;
        let deep = fuel.n[1];
        // How much a place hides: a tongue's thickness of it nearly all.
        let much = 8. / (self.slim * self.cells * 2.) / k;
        (0..size[0] * size[1]).into_par_iter().with_min_len(256).map(|i| {
            let (x, y) = ((i % size[0]) as f32 + 0.5, (i / size[0]) as f32 + 0.5);
            let at = [lo[0] + x / size[0] as f32 * wide[0], lo[1] + (1. - y / size[1] as f32) * wide[1]];
            let q = [(at[0] * self.cells + foot[0]) * k, (at[1] * self.cells + foot[2]) * k];
            let up = at[1];
            let (mut out, mut lets, mut all) = (Seen::default(), 1f32, 0f32);
            for j in 0..deep * 2 {
                let p = [q[0], j as f32 * 0.5 + 0.25, q[1]];
                let Some((e, f)) = fuel.eight(p) else { continue };
                if e.iter().all(|e| e[0] <= 0.) { continue }
                let [y, own] = Lies::mix(&e, f);
                let there = ease(0.02, 0.16, y) * (0.06 + 0.94 * ease(-0.4 * self.slim, 2.2 * self.slim, up + 0.35 * self.slim * (own - 0.5)));
                if there <= 0. { continue }
                // Its own threads, drawn out as it goes: hot here, dark there.
                let hot = y * (0.42 + 1.0 * own) * (1. - 0.25 * ease(0.3, 1.1, up));
                let by = there * much * (0.25 + 1.1 * hot) * 0.5;
                let some = lets * (1. - (-by).exp());
                // Deep red where it goes out, its main colour in its body, white hot where most of it still burns.
                let (a, b) = (ease(0.08, 0.40, hot), ease(0.60, 1.20, hot));
                let c = [2.6 * b * b, (0.25 + 1.55 * hot) * a * (1. - 0.55 * b), (0.30 + 0.5 * hot) * (1. - a)];
                (0..3).for_each(|k| out.c[k] += some * c[k]);
                let v = air.at4(F4::of(&[p[0] / k, p[1] / k, p[2] / k, 0.])).to();
                (out.way[0], out.way[1], all) = (out.way[0] + v[0] * some, out.way[1] + v[2] * some, all + some);
                lets *= (-by).exp();
                if lets < 4e-3 { break }
            }
            out.c[3] = 1. - lets;
            out.way = out.way.map(|v| if all > 0. { v / all / self.cells } else { 0. });
            out
        }).collect()
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn small() -> Burn { Burn { base: 0.2, slim: 1., side: 0.4, high: 0.9, low: 0.05, churn: 1., cells: 24., burns: 27., seed: 3 } }

    fn film(b: &Burn) -> Vec<Vec<Seen>> {
        let mut all = Vec::new();
        b.looks(&[60, 63], [-0.4, -0.05], [0.8, 0.95], [40, 48], |_, seen| all.push(seen));
        all
    }

    /// A fire burns, its foot is hotter than its top, nothing in it is outside what a picture holds, and it moves.
    #[test]
    fn a_fire_burns_from_its_foot_and_moves() {
        let all = film(&small());
        assert_eq!(all.len(), 2);
        for seen in &all {
            assert_eq!(seen.len(), 40 * 48);
            assert!(seen.iter().all(|s| s.c.iter().chain(&s.way).all(|v| v.is_finite()) && s.c.iter().all(|v| *v >= 0.) && s.c[3] <= 1.));
            assert!(seen.iter().any(|s| s.c[3] > 0.5), "nothing burns");
        }
        // Its tongues are taller than its bed is wide and hide as much above as below; what is white hot is at its foot.
        let half = |rows: std::ops::Range<usize>, k: usize| all[0][rows.start * 40..rows.end * 40].iter().map(|s| s.c[k]).sum::<f32>();
        let (above, below) = (half(0..24, 0), half(24..48, 0));
        assert!(below > 1.5 * above, "as hot above as below: {above} {below}");
        // It gets thinner before its picture ends.
        let (top, middle) = (half(0..6, 3), half(21..27, 3));
        assert!(top < 0.8 * middle, "cut off above: {top} {middle}");
        let apart: f32 = all[0].iter().zip(&all[1]).map(|(a, b)| (a.c[3] - b.c[3]).abs()).sum();
        assert!(apart > 1., "two moments of it are the same: {apart}");
    }

    /// The same fire on one thread as on many, or a kept film would be another machine's.
    #[test]
    fn a_fire_is_the_same_on_one_thread() {
        let one = rayon::ThreadPoolBuilder::new().num_threads(1).build().unwrap().install(|| film(&small()));
        for (a, b) in one.iter().flatten().zip(film(&small()).iter().flatten()) {
            assert_eq!((a.c, a.way), (b.c, b.way));
        }
    }
}
