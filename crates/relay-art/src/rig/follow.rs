//! Bones and weights that follow cloth where it was simulated: both fitted to all its points over all its clips at once (smooth
//! skinning decomposition with rigid bones: Le and Deng, 2012). And what no few bones can do, put in a few shapes its clips play.

use super::swing::turned;
use super::math::{between, qmul, turn, Trs};
use rayon::prelude::*;
use relay_mesh::math::{add, cross, dot, len, mul, sub, unit, Xf, V3};
use relay_mesh::Mesh;
use std::sync::Arc;

pub type Shares = Vec<(u16, f32)>;

/// A sheet as it was simulated: few points, where they went at each frame of each clip, and the cloth itself, each of whose points goes by some of them.
#[derive(Debug, Clone, Default, serde::Serialize, serde::Deserialize)]
pub struct Sim {
    pub rest: Vec<V3>,
    pub tris: Vec<[u32; 3]>,
    pub at: Vec<Arc<Vec<Vec<V3>>>>,
    #[serde(with = "crate::shelf::as_mesh")] pub whole: Mesh,
    pub with: Vec<Vec<(u32, f32)>>,
    /// How much of each of its points goes as simulated.
    pub new: Vec<f32>,
    pub thick: f32,
}

/// What is round each of a few points, two steps along the cloth, by which one knows how the cloth turned there.
pub struct Turns { near: Vec<Vec<u32>>, up: Vec<V3> }

fn ups(x: &[V3], tris: &[[u32; 3]]) -> Vec<V3> {
    let mut n = vec![[0f32; 3]; x.len()];
    for t in tris { let [a, b, c] = t.map(|v| x[v as usize]); let d = cross(sub(b, a), sub(c, a)); for v in t { n[*v as usize] = add(n[*v as usize], d) } }
    n.into_iter().map(unit).collect()
}

impl Turns {
    pub fn new(rest: &[V3], tris: &[[u32; 3]]) -> Turns {
        let r = super::dress::round(tris, rest.len());
        let near = (0..r.len()).map(|v| {
            let mut n: Vec<u32> = r[v].iter().copied().chain(r[v].iter().flat_map(|n| r[*n as usize].iter().copied())).filter(|n| *n as usize != v).collect();
            n.sort_unstable();
            n.dedup();
            n
        }).collect();
        Turns { near, up: ups(rest, tris) }
    }

    /// How the cloth round each point went from where it was at rest to `x`.
    pub fn at(&self, rest: &[V3], tris: &[[u32; 3]], x: &[V3]) -> Vec<Xf> {
        let up = ups(x, tris);
        (0..x.len()).into_par_iter().with_min_len(256).map(|v| {
            let Some(first) = self.near[v].first().map(|n| *n as usize) else { return Trs::at(sub(x[v], rest[v])).xf() };
            let (mut a, mut sum) = ([[0f64; 3]; 3], 0.);
            let mut put = |p: V3, q: V3, w: f32| (0..3).for_each(|r| (0..3).for_each(|c| a[r][c] += (q[r] * p[c] * w) as f64));
            for n in &self.near[v] {
                let (p, q) = (sub(rest[*n as usize], rest[v]), sub(x[*n as usize], x[v]));
                put(p, q, 1. / dot(p, p).max(1e-5));
                sum += 1.;
            }
            put(self.up[v], up[v], sum * 0.5);
            // From a turn that is near enough: its way out first, then one side of it about that.
            let q = between(self.up[v], up[v]);
            let flat = |e: V3| unit(sub(e, mul(up[v], dot(e, up[v]))));
            let r = turned(&a, qmul(between(flat(turn(q, sub(rest[first], rest[v]))), flat(sub(x[first], x[v]))), q));
            Trs { t: sub(x[v], turn(r, rest[v])), r, s: [1.; 3] }.xf()
        }).collect()
    }
}

/// Where a point goes by some of a sheet's few.
pub fn goes(p: V3, by: &[(u32, f32)], turns: &[Xf]) -> V3 {
    let sum = by.iter().map(|x| x.1).sum::<f32>().max(1e-9);
    by.iter().fold([0.; 3], |s, (k, x)| add(s, mul(turns[*k as usize].point(p), x / sum)))
}

/// A sheet to be hung on bones: its points, those round each, the bones each starts on and those it would hang on without them, how
/// much of it is new, and the new bones: what each hangs from, their middles, and which of the body's holds them all.
pub struct Fit<'a> {
    pub rest: &'a [V3],
    pub near: &'a [Vec<u32>],
    pub own: Vec<Shares>,
    pub share: &'a [f32],
    pub above: &'a [Option<usize>],
    pub middle: &'a [V3],
    pub holder: usize,
    pub body: usize,
    pub w: Vec<Shares>,
    /// The points each new bone is told by.
    on: Vec<Vec<(u32, f32)>>,
}

/// A pose the fit is made to: the body's bones, where the points are to be, and the new bones.
pub struct Pose<'a> { pub by: &'a [Xf], pub to: Vec<V3>, pub own: Vec<Trs> }

/// How many bones a point hangs on, of how many tried; how much more it is asked to be off as its neighbours are than to be near.
const MOST: usize = 8;
const TRIED: usize = 14;
const ALIKE: f64 = 4.;
/// How far the next one is for that, on a grown body.
const NEXT: f32 = 0.01;
const HOLD: f64 = 3e-5;
/// About how many points tell the bones where to go.
const TELL: usize = 9000;

impl Fit<'_> {
    #[allow(clippy::too_many_arguments)]
    pub fn new<'a>(rest: &'a [V3], near: &'a [Vec<u32>], w: Vec<Shares>, own: Vec<Shares>, share: &'a [f32], above: &'a [Option<usize>], middle: &'a [V3], (holder, body): (usize, usize)) -> Fit<'a> {
        let mut f = Fit { rest, near, own, share, above, middle, holder, body, w, on: Vec::new() };
        f.tell();
        f
    }

    fn tell(&mut self) {
        let step = (self.share.iter().filter(|s| **s > 0.).count() / TELL).max(1);
        self.on = vec![Vec::new(); self.above.len()];
        for (i, w) in self.w.iter().enumerate().step_by(step) { for (b, x) in w { if *b as usize >= self.body && *x > 1e-4 { self.on[*b as usize - self.body].push((i as u32, *x)) } } }
    }

    fn one(&self, v: usize, by: &[Xf], own: &[Trs]) -> V3 {
        self.w[v].iter().fold([0.; 3], |s, (b, k)| add(s, mul(if (*b as usize) < self.body { by[*b as usize].point(self.rest[v]) } else { own[*b as usize - self.body].point(self.rest[v]) }, *k)))
    }

    pub fn at(&self, by: &[Xf], own: &[Trs]) -> Vec<V3> { (0..self.rest.len()).into_par_iter().with_min_len(1024).map(|v| self.one(v, by, own)).collect() }

    /// The new bones moved, one after another, so that the points come nearest to where they are to be.
    pub fn bones(&self, p: &mut Pose, times: usize) {
        let mut now = vec![[0f32; 3]; self.rest.len()];
        self.on.iter().flatten().for_each(|(i, _)| if now[*i as usize] == [0.; 3] { now[*i as usize] = self.one(*i as usize, p.by, &p.own) });
        for _ in 0..times {
            for (b, on) in self.on.iter().enumerate() {
                let up = self.above[b].map_or_else(|| Trs::of(&p.by[self.holder]), |a| p.own[a]);
                if on.is_empty() { p.own[b] = up; continue }
                let was = p.own[b];
                let sum: f32 = on.iter().map(|(_, k)| k * k).sum();
                // Held a little to what it hangs from, for one with hardly any points on it.
                let hold = sum * 0.003 + 1e-3;
                let (mut p0, mut q0) = (mul(self.middle[b], hold), mul(up.point(self.middle[b]), hold));
                let goal: Vec<V3> = on.iter().map(|(i, k)| { let i = *i as usize; add(sub(p.to[i], now[i]), mul(was.point(self.rest[i]), *k)) }).collect();
                for ((i, k), g) in on.iter().zip(&goal) { (p0, q0) = (add(p0, mul(self.rest[*i as usize], k * k)), add(q0, mul(*g, *k))) }
                (p0, q0) = (mul(p0, 1. / (sum + hold)), mul(q0, 1. / (sum + hold)));
                let mut a = [[0f64; 3]; 3];
                let mut put = |p: V3, q: V3| (0..3).for_each(|r| (0..3).for_each(|c| a[r][c] += (q[r] * p[c]) as f64));
                for ((i, k), g) in on.iter().zip(&goal) { put(mul(sub(self.rest[*i as usize], p0), *k), sub(*g, mul(q0, *k))) }
                for e in [[1., 0., 0.], [0., 1., 0.], [0., 0., 1.]] { let e = mul(e, 0.06 * hold.sqrt()); put(e, turn(up.r, e)) }
                let r = turned(&a, was.r);
                let new = Trs { t: sub(q0, turn(r, p0)), r, s: [1.; 3] };
                for (i, k) in on { let i = *i as usize; now[i] = add(now[i], mul(sub(new.point(self.rest[i]), was.point(self.rest[i])), *k)) }
                p.own[b] = new;
            }
        }
    }

    /// Each point's best shares of a few bones, off as those round it are off: what is off alike keeps its folds and its distance from the next layer.
    fn weights(&self, poses: &[Pose]) -> Vec<Shares> {
        let off: Vec<Vec<V3>> = poses.par_iter().map(|p| self.at(p.by, &p.own).iter().zip(&p.to).map(|(a, b)| sub(*a, *b)).collect()).collect();
        (0..self.rest.len()).into_par_iter().with_min_len(64).map(|v| {
            if self.share[v] <= 0. { return self.own[v].clone() }
            // The nearer the next one is the more alike they go: a millimetre of hem is not to be drawn out to ten.
            let next: Vec<f32> = self.near[v].iter().map(|n| 1. / len(sub(self.rest[*n as usize], self.rest[v])).max(NEXT * 0.05)).collect();
            let sum = next.iter().sum::<f32>().max(1e-9);
            let alike = ALIKE * (sum * NEXT / next.len().max(1) as f32).clamp(1., 20.) as f64;
            let mut from: Vec<(u16, f64)> = Vec::new();
            for (b, x) in self.near[v].iter().map(|n| *n as usize).chain([v]).flat_map(|n| &self.w[n]) {
                match from.iter_mut().find(|f| f.0 == *b) { Some(f) => f.1 += *x as f64, None => from.push((*b, *x as f64)) }
            }
            from.sort_by(|a, b| b.1.total_cmp(&a.1).then(a.0.cmp(&b.0)));
            from.truncate(TRIED);
            let mut by: Vec<(f32, u16)> = self.middle.iter().enumerate().map(|(b, m)| (len(sub(*m, self.rest[v])), (self.body + b) as u16)).collect();
            by.sort_by(|a, b| a.0.total_cmp(&b.0).then(a.1.cmp(&b.1)));
            for (_, b) in by { if from.len() >= TRIED { break }; if from.iter().all(|f| f.0 != b) { from.push((b, 0.)) } }
            let best = |from: &[(u16, f64)], hold: f64| -> Vec<(u16, f64)> {
                let n = from.len();
                let mut m = vec![0f64; n * n];
                for (p, off) in poses.iter().zip(&off) {
                    let mean = self.near[v].iter().zip(&next).fold([0.; 3], |s, (n, k)| add(s, mul(off[*n as usize], k / sum)));
                    let each: Vec<V3> = from.iter().map(|(b, _)| sub(if (*b as usize) < self.body { p.by[*b as usize].point(self.rest[v]) } else { p.own[*b as usize - self.body].point(self.rest[v]) }, p.to[v])).collect();
                    let less: Vec<V3> = each.iter().map(|e| sub(*e, mean)).collect();
                    for i in 0..n { for j in 0..=i { m[i * n + j] += dot(each[i], each[j]) as f64 + alike * dot(less[i], less[j]) as f64 } }
                }
                for i in 0..n { for j in 0..i { m[j * n + i] = m[i * n + j] } }
                let s = from.iter().map(|f| f.1).sum::<f64>().max(1e-9);
                let own: Vec<f64> = from.iter().map(|f| f.1 / s).collect();
                shares(&m, &own, hold * poses.len() as f64).into_iter().zip(from).map(|(x, f)| (f.0, x)).collect()
            };
            let mut few = best(&from, HOLD);
            few.sort_by(|a, b| b.1.total_cmp(&a.1).then(a.0.cmp(&b.0)));
            few.truncate(MOST);
            let k = self.share[v];
            let mut out: Shares = best(&few, HOLD * 0.3).into_iter().filter(|x| x.1 > 1e-3).map(|(b, x)| (b, x as f32 * k)).collect();
            if k < 1. { for (b, x) in &self.own[v] { match out.iter_mut().find(|o| o.0 == *b) { Some(o) => o.1 += x * (1. - k), None => out.push((*b, x * (1. - k))) } } }
            let s: f32 = out.iter().map(|x| x.1).sum();
            out.iter_mut().for_each(|x| x.1 /= s);
            out
        }).collect()
    }

    /// Bones and weights by turns, each the best for the other.
    pub fn fit(&mut self, poses: &mut [Pose], passes: usize) {
        for pass in 0..passes {
            poses.par_iter_mut().for_each(|p| self.bones(p, if pass == 0 { 10 } else { 4 }));
            self.w = self.weights(poses);
            self.tell();
        }
    }
}

/// The shares `w`, none below nothing and 1 together, for which `w'Mw + hold |w - own|²` is least: by steps down it, each back onto what shares may be.
fn shares(m: &[f64], own: &[f64], hold: f64) -> Vec<f64> {
    let n = own.len();
    let steep = (0..n).map(|i| (0..n).map(|j| m[i * n + j].abs()).sum::<f64>()).fold(0., f64::max) + hold;
    if steep <= 0. { return own.to_vec() }
    let (mut w, mut y, mut t) = (own.to_vec(), own.to_vec(), 1f64);
    for _ in 0..120 {
        let mut next: Vec<f64> = (0..n).map(|i| y[i] - ((0..n).map(|j| m[i * n + j] * y[j]).sum::<f64>() + hold * (y[i] - own[i])) / steep).collect();
        let mut s = next.clone();
        s.sort_unstable_by(|a, b| b.total_cmp(a));
        let (mut sum, mut by) = (0., 0.);
        for (i, x) in s.iter().enumerate() { sum += x; let t = (sum - 1.) / (i + 1) as f64; if x - t > 0. { by = t } }
        next.iter_mut().for_each(|x| *x = (*x - by).max(0.));
        let u = (1. + (1. + 4. * t * t).sqrt()) / 2.;
        let most = next.iter().zip(&w).map(|(a, b)| (a - b).abs()).fold(0., f64::max);
        for i in 0..n { y[i] = next[i] + (t - 1.) / u * (next[i] - w[i]) }
        (w, t) = (next, u);
        if most < 1e-5 { break }
    }
    w
}

/// The few shapes that together are nearest to all of `moves` (one a pose, all of as many points), and how much of each every pose has, at most 1:
/// as many as leave no more than `left` on average, `most` at the most.
pub fn shapes(moves: &[Vec<V3>], left: f32, most: usize) -> (Vec<Vec<V3>>, Vec<Vec<f32>>) {
    let n = moves.len();
    let points = moves.first().map_or(0, Vec::len);
    let half: Vec<Vec<f64>> = (0..n).into_par_iter().map(|a| (0..=a).map(|b| moves[a].iter().zip(&moves[b]).map(|(x, y)| (0..3).map(|c| x[c] as f64 * y[c] as f64).sum::<f64>()).sum()).collect()).collect();
    let mut m = vec![0f64; n * n];
    for a in 0..n { for b in 0..=a { (m[a * n + b], m[b * n + a]) = (half[a][b], half[a][b]) } }
    let by = eigen(m, n);
    let mut over: f64 = by.iter().map(|x| x.0.max(0.)).sum();
    let near = (left as f64).powi(2) * (n * points) as f64;
    let (mut all, mut much) = (Vec::new(), vec![Vec::new(); n]);
    for (l, u) in by.into_iter().take(most) {
        if over <= near || l <= 1e-12 { break }
        over -= l;
        let top = u.iter().fold(0f64, |s, x| s.max(x.abs()));
        let k: Vec<f32> = u.iter().map(|x| (x * top) as f32).collect();
        all.push((0..points).into_par_iter().with_min_len(1024).map(|v| moves.iter().zip(&k).fold([0.; 3], |s, (m, k)| add(s, mul(m[v], *k)))).collect());
        much.iter_mut().zip(&u).for_each(|(o, x)| o.push((x / top) as f32));
    }
    (all, much)
}

/// A symmetric matrix's own ways and how long it is along each, the longest first.
fn eigen(mut a: Vec<f64>, n: usize) -> Vec<(f64, Vec<f64>)> {
    let mut v = vec![0f64; n * n];
    (0..n).for_each(|i| v[i * n + i] = 1.);
    let all: f64 = a.iter().map(|x| x * x).sum::<f64>().max(1e-300);
    for _ in 0..30 {
        let mut off = 0.;
        for p in 0..n { for q in p + 1..n {
            let x = a[p * n + q];
            off += x * x;
            if x * x < all * 1e-24 { continue }
            let by = (a[q * n + q] - a[p * n + p]) / (2. * x);
            let t = (if by < 0. { -1. } else { 1. }) / (by.abs() + (by * by + 1.).sqrt());
            let c = 1. / (t * t + 1.).sqrt();
            let s = t * c;
            // The matrix is as its other half: rows are changed as they lie in memory, columns after them.
            for k in 0..n { let (x, y) = (a[p * n + k], a[q * n + k]); (a[p * n + k], a[q * n + k]) = (c * x - s * y, s * x + c * y) }
            for k in 0..n { let (x, y) = (a[k * n + p], a[k * n + q]); (a[k * n + p], a[k * n + q]) = (c * x - s * y, s * x + c * y) }
            for k in 0..n { let (x, y) = (v[p * n + k], v[q * n + k]); (v[p * n + k], v[q * n + k]) = (c * x - s * y, s * x + c * y) }
        } }
        if off < all * 1e-16 { break }
    }
    let mut o: Vec<(f64, Vec<f64>)> = (0..n).map(|i| (a[i * n + i], v[i * n..(i + 1) * n].to_vec())).collect();
    o.sort_by(|a, b| b.0.total_cmp(&a.0));
    o
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn shapes_give_back_what_they_were_made_of() {
        let one = |i: usize| -> Vec<V3> { (0..50).map(|v| { let (a, b) = ((i as f32 * 0.7).sin(), (i as f32 * 0.3).cos()); [a * v as f32, b * (50 - v) as f32, a * 2.] }).collect() };
        let moves: Vec<Vec<V3>> = (0..12).map(one).collect();
        let (all, much) = shapes(&moves, 1e-4, 8);
        assert!(all.len() <= 3, "two ways of moving are {} shapes", all.len());
        for (m, k) in moves.iter().zip(&much) {
            assert!(k.iter().all(|k| k.abs() <= 1.0001), "{k:?}");
            for v in 0..50 { let got = all.iter().zip(k).fold([0.; 3], |s, (a, k)| add(s, mul(a[v], *k))); assert!(len(sub(got, m[v])) < 0.01, "{got:?} for {:?}", m[v]) }
        }
    }

    #[test]
    fn a_strip_that_bends_is_followed_by_two_bones() {
        // Forty points along a strip, the outer half of which turns about its middle.
        let rest: Vec<V3> = (0..40).map(|i| [i as f32 * 0.01, 0.01 * (i % 2) as f32, 0.]).collect();
        let near: Vec<Vec<u32>> = (0..40u32).map(|i| [i.checked_sub(1), (i < 39).then_some(i + 1)].into_iter().flatten().collect()).collect();
        let by = [Xf::IDENTITY];
        let bend = |a: f32| -> Vec<V3> { rest.iter().map(|p| if p[0] < 0.2 { *p } else { let d = p[0] - 0.2; [0.2 + d * a.cos(), p[1], d * a.sin()] }).collect() };
        let first: Vec<Shares> = rest.iter().map(|p| { let x = (p[0] / 0.4).clamp(0., 1.); vec![(1, 1. - x), (2, x)] }).collect();
        let (above, middle, share) = ([None, Some(0)], [[0.1, 0., 0.], [0.3, 0., 0.]], vec![1.; 40]);
        let mut f = Fit::new(&rest, &near, first, vec![vec![(0, 1.)]; 40], &share, &above, &middle, (0, 1));
        let mut poses: Vec<Pose> = (0..8).map(|i| Pose { by: &by, to: bend(i as f32 * 0.15), own: vec![Trs::HERE; 2] }).collect();
        f.fit(&mut poses, 12);
        poses.iter_mut().for_each(|p| f.bones(p, 10));
        let worst = poses.iter().flat_map(|p| f.at(p.by, &p.own).into_iter().zip(p.to.clone()).map(|(a, b)| len(sub(a, b)))).fold(0., f32::max);
        assert!(worst < 0.004, "{} mm off", worst * 1e3);
        assert!(f.w.iter().all(|w| (w.iter().map(|x| x.1).sum::<f32>() - 1.).abs() < 1e-3 && w.iter().all(|x| x.1 >= 0.)), "shares are shares");
    }
}
