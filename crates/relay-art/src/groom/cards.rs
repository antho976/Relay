//! Hair for a game: the strands of a groom as strips with a picture of hairs on them, ropes and plaits as tubes, and
//! a thin cap that has the roots, all on one picture with holes in it. All is made from the strands themselves: which
//! hairs share a strip, how it lies, how wide it is, and what is drawn on it.

use super::sheet::{Room, Sheet, Spot};
use super::style::Comb;
use super::{ease, luck, mix, Groom, Posed, Strands};
use crate::rig::{hang_on, Figure, Hang, Morph};
use crate::tex::{Green, Maps, Out, Said};
use rayon::prelude::*;
use relay_mesh::math::{add, cross, dot, len, lerp, mul, sub, unit, V3};
use relay_mesh::{Data, Domain, Mesh};
use std::sync::Arc;

/// Skin hair grows from, as [`super::make::grow`] had it: for the cap, how much grows at each point.
#[derive(Debug, Clone, PartialEq, Default)]
pub struct Cap {
    pub at: Vec<V3>,
    pub up: Vec<V3>,
    pub much: Vec<f32>,
    pub hang: Vec<Hang>,
    pub tris: Vec<[u32; 3]>,
    /// The middle of the head, round which it is laid flat.
    pub mid: V3,
}

/// Strips, tubes and a cap as one piece of mesh.
#[derive(Debug, Clone, Default)]
pub struct Piece {
    pub at: Vec<V3>,
    pub up: Vec<V3>,
    /// Along the picture's width.
    pub side: Vec<V3>,
    pub uv: Vec<[f32; 2]>,
    pub hang: Vec<Hang>,
    pub tris: Vec<[u32; 3]>,
    /// How far its points go with a face shape: which shape, which point.
    pub stir: Vec<(u32, u32, V3)>,
}

/// All the hair of one material: a piece for the model and one for each of its sparser versions, and its pictures.
#[derive(Debug, Clone)]
pub struct Cards {
    pub mat: String,
    pub lods: Vec<Piece>,
    pub maps: Arc<Maps>,
    /// Its material as a .glb says it, but for the pictures.
    pub said: serde_json::Value,
}

/// Different pictures of a lock; and of fur that is not all of one colour.
const TILES: usize = 15;
const TONED: usize = 32;
/// Pictures of a coat's strips for each number of rows of locks on them.
const PLAITED: usize = 14;
/// Fur shorter than this, in its centimetres, is the skin's own picture in a game: strips of it are only where it is longer.
const TALL: f32 = 2.4;

/// How wide a strip of fur is so far along, beside a plain one.
fn point(v: f32) -> f32 { mix(0.80, 1.1, ease(v / 0.12)) * mix(1., 0.80, ease((v - 0.5) / 0.5)) }

/// Small locks drawn on a strip of fur, each with a point of its own: one point to a strip is a feather.
const POINTS: usize = 5;

/// Where a hair that grows so far across a strip of fur ends, as a share of the strip, and the middle of the lock it goes to.
fn tuft(seed: u32, mid: u32, root: f32) -> (f32, f32) {
    let k = (((root * 0.5 + 0.5) * POINTS as f32) as usize).min(POINTS - 1) as u32;
    let own = |i: u32| luck(seed, mid * POINTS as u32 + k, i);
    (0.58 + 0.42 * own(96), (k as f32 + 0.5 + 0.5 * (own(97) - 0.5)) / POINTS as f32 * 2. - 1. + 0.25 * (own(98) - 0.5))
}

/// Hairs that go on one strip.
struct Lock {
    line: Vec<V3>,
    side: Vec<V3>,
    up: Vec<V3>,
    wide: Vec<f32>,
    /// Up to what share of a guide's length it goes.
    end: f32,
    streak: bool,
    dense: f32,
    /// The small lock in the middle of it.
    mid: u32,
    /// The colour of its hairs, where each has its own.
    tone: V3,
}

/// Hairs woven or twisted to one rope.
struct Rope {
    line: Vec<V3>,
    side: Vec<V3>,
    up: Vec<V3>,
    /// How far it is out at each point, all round.
    round: Vec<Vec<f32>>,
    /// Each hair's points on it: how far round, along and out.
    hairs: Vec<(u32, Vec<[f32; 3]>)>,
    guide: usize,
    span: [f32; 2],
}

/// The place of a hair at a share of its guides' length, by its own points up to its own end.
fn at(s: &[V3], end: f32, u: f32) -> V3 {
    let x = (u / end).clamp(0., 1.) * (s.len() - 1) as f32;
    let i = (x as usize).min(s.len() - 2);
    lerp(s[i], s[i + 1], x - i as f32)
}

fn flat(v: V3, n: V3) -> V3 { sub(v, mul(n, dot(v, n))) }

pub(super) fn round_all(v: &mut [V3]) {
    for _ in 0..2 { super::comb::smooth(v, 1) }
}

impl Groom {
    /// How long a hair is, as a share of its guides: its points lie evenly over that.
    fn whole(&self, i: u32) -> f32 { self.roots[i as usize].long.clamp(0.02, 1.) }

    /// Up to what share of its guides' length a hair is seen as itself: from its band on it is in a plait.
    fn end(&self, i: u32) -> f32 {
        let r = &self.roots[i as usize];
        let own = self.whole(i);
        if self.style.rope > 0. && self.style.plait > 0. && matches!(self.style.comb, Comb::Knot(_)) {
            let t: V3 = r.w.iter().zip(r.by).fold([0.; 3], |a, (w, g)| add(a, mul(self.tie[g as usize], *w)));
            if t[0] < 1. { return own.min(t[0] + 1.0 * self.cm / t[2].max(1e-4)) }
        }
        own
    }

    fn roped(&self) -> bool { self.style.rope > 0. }

    /// How often a curl goes round.
    fn turns(&self) -> f32 {
        let s = &self.style;
        if s.curl[0] > 0. { s.long * (1. - s.curls) / s.curl[1] } else { 0. }
    }

    /// Only what of it is longer than so many of its centimetres.
    fn tall(&self, least: f32) -> Groom {
        let long = |r: &super::Root| -> bool { r.w.iter().zip(r.by).map(|(w, g)| w * self.tie[g as usize][2]).sum::<f32>() >= least * self.cm };
        let keep: Vec<bool> = self.locks[1].iter().map(long).collect();
        let mut to = vec![0u32; keep.len()];
        let mut n = 0;
        for (t, k) in to.iter_mut().zip(&keep) { *t = n; n += u32::from(*k) }
        let of: Vec<bool> = self.roots.iter().map(|r| keep.get(r.lock[1] as usize) == Some(&true)).collect();
        Groom {
            locks: [self.locks[0].clone(), self.locks[1].iter().zip(&keep).filter(|x| *x.1).map(|(r, _)| super::Root { lock: [r.lock[0], to[r.lock[1] as usize]], ..*r }).collect()],
            roots: self.roots.iter().zip(&of).filter(|x| *x.1).map(|(r, _)| super::Root { lock: [r.lock[0], to[r.lock[1] as usize]], ..*r }).collect(),
            tones: self.tones.iter().zip(&of).filter(|x| *x.1).map(|x| *x.0).collect(),
            ..self.clone()
        }
    }

    /// The same for a coat all over a body: thousands of locks alike, each put with those that grow beside it.
    fn beside(&self, many: usize) -> Vec<u32> {
        let all = &self.locks[1];
        let mut mids: Vec<V3> = (0..many).map(|k| all[k * all.len() / many].at).collect();
        let (lo, hi) = all.iter().fold(([f32::MAX; 3], [f32::MIN; 3]), |(lo, hi), r| (std::array::from_fn(|k| lo[k].min(r.at[k])), std::array::from_fn(|k: usize| hi[k].max(r.at[k]))));
        let s = sub(hi, lo);
        let cell = (2. * (s[0] * s[1] + s[1] * s[2] + s[2] * s[0]) / many as f32).sqrt();
        let mut of = vec![0u32; all.len()];
        for _ in 0..3 {
            let mut near = super::head::Near::new(cell);
            mids.iter().enumerate().for_each(|(i, p)| near.put(*p, i as u32));
            of = all.par_iter().map(|r| near.nearest::<1>(r.at, &mids, |_| true).first().map_or(0, |x| x.1)).collect();
            let mut sum = vec![([0f32; 3], 0f32); many];
            for (r, k) in all.iter().zip(&of) { let s = &mut sum[*k as usize]; *s = (add(s.0, r.at), s.1 + 1.) }
            mids.iter_mut().zip(&sum).filter(|(_, s)| s.1 > 0.).for_each(|(m, s)| *m = mul(s.0, 1. / s.1));
        }
        of
    }

    /// Which strips hairs go on: small locks that start, go and end near each other.
    fn sorted(&self, p: &Posed, many: usize) -> Vec<u32> {
        let locks = self.lines(p);
        let n = p.n;
        let all = self.locks[1].len();
        // Each brow has its own, and each lid.
        let apart = matches!(self.style.comb, Comb::Brow | Comb::Lash);
        let many = many.max(if apart { 8 } else { 1 }).min(all.max(1));
        if self.varied && all > 5_000 { return self.beside(many) }
        if (self.style.curl[0] > 0. || self.style.wave[0] > 0.5) && self.locks[0].len() * 3 <= many * 2 {
            // What goes its own way round and round has strips of its own: of a curl one behind the other, else side by side.
            let mut own: Vec<Vec<u32>> = vec![Vec::new(); self.locks[0].len()];
            self.locks[1].iter().enumerate().for_each(|(i, r)| own[r.lock[0] as usize].push(i as u32));
            let (mut of, mut next) = (vec![0; all], 0);
            for mut l in own.into_iter().filter(|l| !l.is_empty()) {
                let spot = |i: u32, u: f32| locks.lie[i as usize * n + (u * (n - 1) as f32) as usize];
                let mid = mul(l.iter().fold([0.; 3], |a, i| add(a, spot(*i, 0.6))), 1. / l.len() as f32);
                // Along what it is widest.
                let mut long = [1., 0.7, 0.4];
                for _ in 0..8 { long = unit(l.iter().fold([1e-9; 3], |a, i| { let d = sub(spot(*i, 0.6), mid); add(a, mul(d, dot(d, long))) })) }
                let key = |i: u32| if self.style.curl[0] > 0. { self.behind(i) } else { dot(sub(spot(i, 0.6), mid), long) };
                l.sort_by(|a, b| key(*a).total_cmp(&key(*b)).then(a.cmp(b)));
                let some = (many * l.len() / all).clamp(1, l.len());
                l.iter().enumerate().for_each(|(k, i)| of[*i as usize] = (next + k * some / l.len()) as u32);
                next += some;
            }
            return of;
        }
        let spots = [(0., 1.), (0.3, 1.), (0.6, 1.), (1., 0.7)];
        let what: Vec<[f32; 12]> = (0..all).map(|i| {
            let mut o = [0.; 12];
            for (k, (u, w)) in spots.iter().enumerate() {
                let q = locks.lie[i * n + (u * (n - 1) as f32) as usize];
                (0..3).for_each(|c| o[k * 3 + c] = q[c] / self.cm * w);
            }
            if apart { o[0] += 100. * self.side[self.locks[1][i].by[0] as usize] as f32 }
            o
        }).collect();
        let far = |a: &[f32; 12], b: &[f32; 12]| a.iter().zip(b).map(|(x, y)| (x - y) * (x - y)).sum::<f32>();
        // Every so many of them to begin with, as they are strewn evenly over the skin; and then each time the one
        // farthest from all there are, so that a few hairs that go their own way have a strip of their own.
        let even = (many / 2).max(1);
        let mut mids: Vec<[f32; 12]> = (0..even).map(|k| what[k * all / even]).collect();
        let mut near: Vec<f32> = what.par_iter().map(|w| mids.iter().map(|m| far(w, m)).fold(f32::MAX, f32::min)).collect();
        while mids.len() < many {
            let next = near.iter().enumerate().fold((0f32, 0), |a, (i, d)| if *d > a.0 { (*d, i) } else { a }).1;
            let m = what[next];
            near.par_iter_mut().zip(&what).for_each(|(d, w)| *d = d.min(far(w, &m)));
            mids.push(m);
        }
        let mut of = vec![0u32; all];
        for _ in 0..6 {
            of = what.par_iter().map(|w| mids.iter().enumerate().map(|(k, m)| (far(w, m), k as u32)).fold((f32::MAX, 0), |a, b| if b.0 < a.0 { b } else { a }).1).collect();
            let mut sum = vec![([0f32; 12], 0f32); many];
            for (w, k) in what.iter().zip(&of) {
                let s = &mut sum[*k as usize];
                s.1 += 1.;
                (0..12).for_each(|c| s.0[c] += w[c]);
            }
            mids.iter_mut().zip(&sum).filter(|(_, s)| s.1 > 0.).for_each(|(m, s)| *m = s.0.map(|x| x / s.1));
        }
        of
    }

    /// The strips a sample of its hairs lies on.
    fn laid(&self, p: &Posed, few: &Strands, of: &[u32], many: usize) -> Vec<Lock> {
        // So many places along a strip are looked at before it is made of as few as will do.
        let steps = (28 + (14. * self.turns()) as usize).min(few.n * 2);
        let mut own: Vec<Vec<u32>> = vec![Vec::new(); many];
        for (k, i) in few.which.iter().enumerate() {
            let r = &self.roots[*i as usize];
            if !r.loose { own[of[r.lock[1] as usize] as usize].push(k as u32) }
        }
        let mut count = vec![0u32; many];
        self.roots.iter().for_each(|r| count[of[r.lock[1] as usize] as usize] += 1);
        let mut mid = vec![(u32::MAX, 0u32); many];
        of.iter().enumerate().for_each(|(i, k)| { let m = &mut mid[*k as usize]; if m.0 == u32::MAX { m.0 = i as u32 } m.1 += 1 });
        let head = self.cap.as_ref().map(|c| c.mid);
        let ends: Vec<f32> = few.which.iter().map(|i| self.end(*i)).collect();
        own.par_iter().enumerate().filter(|(_, o)| o.len() > 2).map(|(k, own)| {
            let mut e: Vec<f32> = own.iter().map(|i| ends[*i as usize]).collect();
            e.sort_by(f32::total_cmp);
            // It goes on for as long as some of its hairs do.
            let end = e[e.len() * 9 / 10];
            let hair = |i: u32| &few.at[i as usize * few.n..(i as usize + 1) * few.n];
            let u = |j: usize| end * j as f32 / (steps - 1) as f32;
            let there: Vec<Vec<V3>> = (0..steps).map(|j| own.iter().filter(|i| ends[**i as usize] >= u(j) * 0.999).map(|i| at(hair(*i), self.whole(few.which[*i as usize]), u(j))).collect()).collect();
            let mut line: Vec<V3> = (0..steps).map(|j| {
                let (s, n) = there[j].iter().fold(([0.; 3], 0.), |a, q| (add(a.0, *q), a.1 + 1.));
                mul(s, 1. / f32::max(n, 1.))
            }).collect();
            round_all(&mut line);
            let ways: Vec<V3> = (0..steps).map(|j| unit(sub(line[(j + 1).min(steps - 1)], line[j.max(1) - 1]))).collect();
            // Out of the head, and below it out from its middle line.
            let out = |j: usize| -> V3 {
                let r = &self.locks[1][mid[k].0 as usize];
                let i = ((u(j) * (p.n - 1) as f32) as usize).min(p.n - 1);
                let g = p.ground[r.by[0] as usize * p.n + i];
                let ground = [g[0], g[1], g[2]];
                let Some(m) = head else { return ground };
                let d = sub(line[j], m);
                let d = unit([d[0], d[1], d[2].max(-2. * self.cm) * if d[2] > 0. { 1. } else { 0.3 }]);
                unit(add(ground, d))
            };
            let mut side: Vec<V3> = Vec::with_capacity(steps);
            let mut was = unit(cross(ways[0], out(0)));
            for j in 0..steps {
                let t = ways[j];
                let a = unit(flat(was, t));
                let b = cross(t, a);
                // Along what its hairs are spread most, where they are more one way than the other.
                let (mut xx, mut yy, mut xy, mut n) = (0f32, 0f32, 0f32, 0f32);
                for q in &there[j] {
                    let d = sub(*q, line[j]);
                    let (x, y) = (dot(d, a), dot(d, b));
                    (xx, yy, xy, n) = (xx + x * x, yy + y * y, xy + x * y, n + 1.);
                }
                let turn = 0.5 * (2. * xy).atan2(xx - yy);
                let most = ((xx - yy).powi(2) + 4. * xy * xy).sqrt() / (xx + yy).max(1e-12);
                // Else as the head has it: laid round it.
                let round = flat(cross(t, out(j)), t);
                let want = add(mul(add(mul(a, turn.cos()), mul(b, turn.sin())), most), mul(if dot(round, a) < 0. { mul(round, -1.) } else { round }, 0.45 * (1. - most)));
                let want = if n < 3. || len(want) < 1e-3 { a } else { unit(flat(want, t)) };
                let want = if dot(want, a) < 0. { mul(want, -1.) } else { want };
                let now = unit(add(mul(a, 0.55), mul(want, 0.45)));
                side.push(now);
                was = now;
            }
            let least = 0.10 * self.cm;
            let mut wide: Vec<f32> = (0..steps).map(|j| {
                let (s, n) = there[j].iter().fold((0f32, 0f32), |a, q| (a.0 + dot(sub(*q, line[j]), side[j]).powi(2), a.1 + 1.));
                (2.0 * (s / n.max(1.)).sqrt()).max(least)
            }).collect();
            for _ in 0..2 { for j in 1..steps - 1 { wide[j] = 0.5 * wide[j] + 0.25 * (wide[j - 1] + wide[j + 1]) } }
            let mut up: Vec<V3> = (0..steps).map(|j| { let n = cross(side[j], ways[j]); if dot(n, out(j)) < 0. { mul(n, -1.) } else { n } }).collect();
            if self.varied {
                for (j, w) in wide.iter_mut().enumerate().take(steps) { *w *= point(j as f32 / (steps - 1) as f32) }
                // Lit as the skin under it is, or every lock is a tile of a roof.
                for u in up.iter_mut().take(steps) { *u = unit(add(mul(*u, 0.22), mul(out(0), 0.78))) }
            }
            let streak = own.iter().filter(|i| self.tint(few.which[**i as usize]).streaked()).count() * 2 > own.len();
            let mean = wide.iter().sum::<f32>() / steps as f32;
            let tone = if self.tones.is_empty() { [0.; 3] } else { mul(own.iter().fold([0.; 3], |a, i| add(a, self.tones[few.which[*i as usize] as usize])), 1. / own.len() as f32) };
            Lock { line, side, up, wide, end, streak, tone, dense: count[k] as f32 / mean, mid: mid[k].0 }
        }).collect()
    }

    /// How far to each side a strip may go: that of a brow or a lash stays on its side of the nose.
    fn own_side(&self, r: &super::Root) -> [f32; 2] {
        if !matches!(self.style.comb, Comb::Brow | Comb::Lash) { return [f32::MIN, f32::MAX] }
        let right = |g: usize| self.side[g] % 2 == 1;
        let (a, b) = self.guides.chunks_exact(self.n).enumerate().fold((f32::MIN, f32::MAX), |(a, b), (g, p)| if right(g) { (a.max(p[0][0]), b) } else { (a, b.min(p[0][0])) });
        if a >= b || a == f32::MIN || b == f32::MAX { return [f32::MIN, f32::MAX] }
        let (mid, room) = ((a + b) / 2., 0.05 * (b - a));
        if right(r.by[0] as usize) { [f32::MIN, mid - room] } else { [mid + room, f32::MAX] }
    }

    /// What a place on a guide hangs on.
    fn hold(&self, r: &super::Root, u: f32) -> Hang {
        let k = (u.clamp(0., 1.) * (self.n - 1) as f32).round() as usize;
        let mut w: Vec<(u16, f32)> = Vec::new();
        for (g, x) in r.by.iter().zip(r.w).filter(|x| x.1 > 0.) {
            for (j, y) in self.hang[*g as usize * self.n + k].iter().take_while(|y| y.1 > 0.) {
                match w.iter_mut().find(|z| z.0 == *j) { Some(z) => z.1 += x * y, None => w.push((*j, x * y)) }
            }
        }
        hang_on(w, 4)
    }

    /// Its ropes: dreadlocks, a plait, rows along the skull.
    fn ropes(&self, p: &Posed, few: &Strands, sides: usize) -> Vec<Rope> {
        let s = &self.style;
        let knot = matches!(s.comb, Comb::Knot(_));
        // A rope each guide; or all of one row, of one band.
        let of = |g: usize| if s.plait == 0. { g as u32 } else if knot { self.side[g] % super::comb::WISP / 10 } else { self.side[g] };
        // By the guide that is longest in it.
        let long = |g: usize| if knot { (1. - self.tie[g][0]) * self.tie[g][2] } else if s.plait > 0. { -self.tie[g][1] } else { self.tie[g][2] };
        let mut led: std::collections::BTreeMap<u32, usize> = Default::default();
        for g in (0..self.tie.len()).filter(|g| !knot || self.tie[*g][0] < 1.) {
            let l = led.entry(of(g)).or_insert(g);
            if long(g) > long(*l) { *l = g }
        }
        let mut hairs: std::collections::BTreeMap<u32, Vec<u32>> = Default::default();
        for (k, i) in few.which.iter().enumerate() {
            let r = &self.roots[*i as usize];
            if !r.loose { hairs.entry(of(r.by[0] as usize)).or_default().push(k as u32) }
        }
        let made: Vec<(u32, usize)> = led.into_iter().collect();
        made.par_iter().filter_map(|(id, guide)| {
            let own = hairs.get(id)?;
            let guide = *guide;
            let [tie, row, all] = self.tie[guide];
            let from = if knot { tie } else { 0. };
            let g = &p.at[guide * p.n..(guide + 1) * p.n];
            let far = |u: f32| (u - from) * all + row;
            let ends = [far(from), far(1.)];
            let steps = ((ends[1] - ends[0]) / (0.35 * self.cm)).clamp(8., 220.) as usize;
            let mut line: Vec<V3> = (0..steps).map(|j| at(g, 1., from + (1. - from) * j as f32 / (steps - 1) as f32)).collect();
            super::comb::smooth(&mut line, 1);
            let ways: Vec<V3> = (0..steps).map(|j| unit(sub(line[(j + 1).min(steps - 1)], line[j.max(1) - 1]))).collect();
            let up: Vec<V3> = (0..steps).map(|j| {
                let x = (from + (1. - from) * j as f32 / (steps - 1) as f32) * (p.n - 1) as f32;
                let i = (x as usize).min(p.n - 2);
                let (a, b) = (p.ground[guide * p.n + i], p.ground[guide * p.n + i + 1]);
                unit(flat(std::array::from_fn(|c| mix(a[c], b[c], x - i as f32)), ways[j]))
            }).collect();
            let side: Vec<V3> = (0..steps).map(|j| cross(up[j], ways[j])).collect();
            let mut round = vec![vec![0f32; sides]; steps];
            let hairs: Vec<(u32, Vec<[f32; 3]>)> = own.iter().map(|k| {
                let i = few.which[*k as usize];
                let r = &self.roots[i as usize];
                let end = r.long.clamp(0.02, 1.);
                let t: V3 = r.w.iter().zip(r.by).fold([0.; 3], |a, (w, g)| add(a, mul(self.tie[g as usize], *w)));
                let s = &few.at[*k as usize * few.n..(*k as usize + 1) * few.n];
                let on = s.iter().enumerate().filter_map(|(j, q)| {
                    let u = end * j as f32 / (few.n - 1) as f32;
                    let f = (u - if knot { t[0] } else { 0. }) * t[2] + t[1];
                    let v = (f - ends[0]) / (ends[1] - ends[0]);
                    if !(0. ..=1.).contains(&v) { return None }
                    let x = v * (steps - 1) as f32;
                    let i = (x as usize).min(steps - 2);
                    let w = x - i as f32;
                    let d = sub(*q, lerp(line[i], line[i + 1], w));
                    let (x, y) = (dot(d, lerp(side[i], side[i + 1], w)), dot(d, lerp(up[i], up[i + 1], w)));
                    Some([y.atan2(x) / std::f32::consts::TAU, v, x.hypot(y)])
                }).collect();
                (*k, on)
            }).collect();
            for [a, v, r] in hairs.iter().flat_map(|h| &h.1) {
                let j = (v * (steps - 1) as f32).round() as usize;
                let k = ((a * sides as f32).round() as i32).rem_euclid(sides as i32) as usize;
                if *r < 2.2 * self.style.rope * self.cm { round[j][k] = round[j][k].max(*r) }
            }
            // Where few hairs were looked at, as its neighbours have it.
            let usual = 0.8 * self.style.rope * self.cm;
            for _ in 0..2 {
                let was = round.clone();
                for j in 0..steps { for k in 0..sides {
                    let near = [was[j][(k + 1) % sides], was[j][(k + sides - 1) % sides], was[j.max(1) - 1][k], was[(j + 1).min(steps - 1)][k]];
                    let most = near.iter().sum::<f32>() / 4.;
                    round[j][k] = if was[j][k] <= 0. { most } else { 0.6 * was[j][k] + 0.4 * most };
                } }
            }
            round.iter_mut().flatten().for_each(|r| *r = (0.94 * *r).max(0.25 * usual));
            Some(Rope { line, side, up, round, hairs, guide, span: [from, 1.] })
        }).collect()
    }
}

/// As few of a line's places as keep it within `off` of itself, its ends and `most` at the utmost.
fn fewest<const K: usize>(at: &dyn Fn(usize) -> [V3; K], n: usize, off: f32, most: usize) -> Vec<usize> {
    let mut on = vec![0, n - 1];
    while on.len() < most {
        let worst = on.windows(2).flat_map(|w| {
            let (a, b) = (at(w[0]), at(w[1]));
            (w[0] + 1..w[1]).map(move |j| {
                let t = (j - w[0]) as f32 / (w[1] - w[0]) as f32;
                (j, a, b, t)
            })
        }).map(|(j, a, b, t)| { let q = at(j); ((0..K).map(|k| len(sub(q[k], lerp(a[k], b[k], t)))).fold(0., f32::max), j) }).fold((0f32, 0), |a, b| if b.0 > a.0 { b } else { a });
        if worst.0 <= off { break }
        on.push(worst.1);
        on.sort_unstable();
    }
    on
}

impl Piece {
    fn quad(&mut self, a: u32, b: u32, c: u32, d: u32) { self.tris.extend([[a, b, c], [a, c, d]]) }

    fn strip(&mut self, g: &Groom, l: &Lock, spot: &Spot, flip: bool, off: f32, most: usize) {
        let n = l.line.len();
        let [lo, hi] = g.own_side(&g.locks[1][l.mid as usize]);
        let edge = |j: usize| [sub(l.line[j], mul(l.side[j], l.wide[j])), add(l.line[j], mul(l.side[j], l.wide[j]))].map(|p| [p[0].clamp(lo, hi), p[1], p[2]]);
        let on = fewest(&edge, n, off, most);
        let from = self.at.len() as u32;
        for j in &on {
            let v = *j as f32 / (n - 1) as f32;
            let hang = g.hold(&g.locks[1][l.mid as usize], v * l.end);
            for (k, p) in edge(*j).into_iter().enumerate() {
                let x = if (k == 0) != flip { 0. } else { 1. };
                // A coat's strip that lies along the edge of a foot goes no lower than the floor the beast stands on.
                self.at.push(if g.varied { [p[0], p[1], p[2].max(0.08 * g.cm)] } else { p });
                // Round, as the lock is that it stands for.
                self.up.push(unit(add(l.up[*j], mul(l.side[*j], if k == 0 { -0.45 } else { 0.45 }))));
                self.side.push(if flip { mul(l.side[*j], -1.) } else { l.side[*j] });
                self.uv.push(spot.uv(x, v));
                self.hang.push(hang);
            }
        }
        let r = &g.locks[1][l.mid as usize];
        for (m, d) in &g.stir {
            for p in from..self.at.len() as u32 {
                let by = r.by.iter().zip(r.w).fold([0.; 3], |a, (g, w)| add(a, mul(d[*g as usize].by(r.at, self.at[p as usize]), w)));
                if by != [0.; 3] { self.stir.push((*m, p, by)) }
            }
        }
        for k in 0..on.len() as u32 - 1 {
            let a = from + k * 2;
            // Its face is where its way out is.
            let j = on[k as usize];
            let way = sub(l.line[on[k as usize + 1]], l.line[j]);
            if dot(cross(l.side[j], way), l.up[j]) > 0. { self.quad(a, a + 1, a + 3, a + 2) } else { self.quad(a, a + 2, a + 3, a + 1) }
        }
    }

    /// A strip of a coat, each of its points going with the strand it follows there.
    fn laid(&mut self, g: &Groom, s: &super::lay::Strip, spot: &Spot, flip: bool) {
        let (n, from) = (s.line.len(), self.at.len() as u32);
        for j in 0..n {
            let (lock, u) = s.of[j];
            let r = &g.locks[1][lock as usize];
            let hang = g.hold(r, u);
            for side in [-1f32, 1.] {
                let p = add(s.line[j], mul(s.side[j], side * s.wide[j]));
                // One that lies along the edge of a foot goes no lower than the floor the beast stands on.
                self.at.push([p[0], p[1], p[2].max(0.08 * g.cm)]);
                self.up.push(unit(add(s.up[j], mul(s.side[j], 0.35 * side))));
                self.side.push(if flip { mul(s.side[j], -1.) } else { s.side[j] });
                self.uv.push(spot.uv(if (side < 0.) != flip { 0. } else { 1. }, j as f32 / (n - 1) as f32));
                self.hang.push(hang);
            }
            for (m, d) in &g.stir {
                for p in from + j as u32 * 2..from + j as u32 * 2 + 2 {
                    let by = r.by.iter().zip(r.w).fold([0.; 3], |a, (g, w)| add(a, mul(d[*g as usize].by(r.at, self.at[p as usize]), w)));
                    if by != [0.; 3] { self.stir.push((*m, p, by)) }
                }
            }
        }
        for j in 0..n as u32 - 1 {
            let (a, k) = (from + j * 2, j as usize);
            if dot(cross(s.side[k], sub(s.line[k + 1], s.line[k])), s.up[k]) > 0. { self.quad(a, a + 1, a + 3, a + 2) } else { self.quad(a, a + 2, a + 3, a + 1) }
        }
    }

    fn tube(&mut self, g: &Groom, r: &Rope, spot: &Spot, off: f32, most: usize) {
        let n = r.line.len();
        let sides = r.round[0].len();
        // Its outline on six sides: a plait goes in and out.
        let edge = |j: usize| -> [V3; 6] { std::array::from_fn(|k| {
            let k = k * sides / 6;
            let a = std::f32::consts::TAU * k as f32 / sides as f32;
            add(r.line[j], mul(add(mul(r.side[j], a.cos()), mul(r.up[j], a.sin())), r.round[j][k]))
        }) };
        let on = fewest(&edge, n, off, most);
        let root = super::Root { by: [r.guide as u16; 3], w: [1., 0., 0.], ..Default::default() };
        let from = self.at.len() as u32;
        for j in &on {
            let v = *j as f32 / (n - 1) as f32;
            let hang = g.hold(&root, mix(r.span[0], r.span[1], v));
            for k in 0..=sides {
                let a = std::f32::consts::TAU * k as f32 / sides as f32;
                let d = add(mul(r.side[*j], a.cos()), mul(r.up[*j], a.sin()));
                let out = r.round[*j][k % sides] * if *j == n - 1 { 0.35 } else { 1. };
                self.at.push(add(r.line[*j], mul(d, out)));
                self.up.push(d);
                self.side.push(add(mul(r.side[*j], -a.sin()), mul(r.up[*j], a.cos())));
                self.uv.push(spot.uv(k as f32 / sides as f32, v));
                self.hang.push(hang);
            }
        }
        let row = sides as u32 + 1;
        for i in 0..on.len() as u32 - 1 { for k in 0..sides as u32 {
            let a = from + i * row + k;
            self.quad(a, a + row, a + row + 1, a + 1);
        } }
        // Which way round that is depends on how its sides were laid: outward it is to be.
        let t = self.tris.len();
        let made = 2 * sides * (on.len() - 1);
        for f in &mut self.tris[t - made..] {
            let [a, b, c] = f.map(|v| self.at[v as usize]);
            if dot(cross(sub(b, a), sub(c, a)), self.up[f[0] as usize]) < 0. { f.swap(1, 2) }
        }
    }

    fn cap(&mut self, g: &Groom, c: &Cap, spot: &Spot, high: f32) {
        let from = self.at.len() as u32;
        for i in 0..c.at.len() {
            let uv = flat_of(c, c.at[i]);
            self.at.push(add(c.at[i], mul(c.up[i], high * (0.25 + 0.75 * ease(c.much[i] * 1.4)))));
            self.up.push(c.up[i]);
            self.side.push(unit(flat([1., 0., 0.], c.up[i])));
            self.uv.push(spot.uv(uv[0], uv[1]));
            self.hang.push(c.hang[i]);
        }
        let _ = g;
        self.tris.extend(c.tris.iter().map(|t| t.map(|v| v + from)));
    }

    /// Joined to a figure as one more part of it, of the material `mat`.
    pub fn onto(&self, f: &mut Figure, mat: &str) {
        if self.tris.is_empty() { return }
        let corners: Vec<u32> = self.tris.iter().flatten().copied().collect();
        let each = |v: &[V3]| Data::V3(Arc::new(corners.iter().map(|c| v[*c as usize]).collect()));
        let n = self.tris.len();
        let slot = |names: &mut Vec<String>| names.iter().position(|m| m == mat).unwrap_or_else(|| { names.push(mat.into()); names.len() - 1 }) as u32;
        let same = |x: u32| Data::U32(Arc::new(vec![x; n]));
        let mut m = Mesh::from_triangles(self.at.clone(), &self.tris);
        m.set_layer("normal", Domain::Corner, each(&self.up));
        m.set_layer("uv", Domain::Corner, Data::V2(Arc::new(corners.iter().map(|c| self.uv[*c as usize]).collect())));
        m.set_layer("tangent", Domain::Corner, each(&self.side));
        m.set_layer("tangent_w", Domain::Corner, Data::F32(Arc::new(self.tris.iter().flat_map(|t| {
            // Which way its picture's green runs beside the other two.
            let [a, b, c] = t.map(|v| v as usize);
            let (e, g) = ((self.uv[b][0] - self.uv[a][0]) * (self.uv[c][1] - self.uv[a][1]), (self.uv[c][0] - self.uv[a][0]) * (self.uv[b][1] - self.uv[a][1]));
            [if e - g < 0. { -1. } else { 1. }; 3]
        }).collect())));
        m.set_layer("color", Domain::Corner, Data::Rgba8(Arc::new(vec![[255; 4]; n * 3])));
        m.set_layer("mat", Domain::Face, same(slot(&mut f.mats)));
        if f.mesh.u32s("mat").is_none() { let all = f.mesh.faces(); f.mesh.set_layer("mat", Domain::Face, Data::U32(Arc::new(vec![0; all]))) }
        if f.mesh.u32s("named").is_some() { m.set_layer("named", Domain::Face, same(slot(&mut f.named))) }
        let part = f.mesh.u32s("part").map(|p| p.iter().max().map_or(0, |x| x + 1).max(f.parts.len() as u32));
        if let Some(p) = part {
            m.set_layer("part", Domain::Face, same(p));
            f.parts.resize(p as usize, String::new());
            f.parts.push(mat.into());
        }
        // Layers only one side has are filled up, and what the figure did not have it does not need.
        m.layers.retain(|l| f.mesh.layer(&l.name).is_some());
        let had = f.mesh.vertices() as u32;
        for (k, p, by) in &self.stir { if let Some(m) = f.morphs.get_mut(*k as usize) { m.moves.push((p + had, *by)) } }
        f.mesh.append(&m);
        f.skin.extend(&self.hang);
    }
}

/// Where on the flat round picture of a head a place of it is: by its angle from the top, a little behind.
fn flat_of(c: &Cap, p: V3) -> [f32; 2] {
    let top = unit([0., 0.42, 1.]);
    let (x, y) = ([1., 0., 0.], cross(top, [1., 0., 0.]));
    let d = unit(sub(p, c.mid));
    let a = dot(d, top).clamp(-1., 1.).acos();
    let (u, v) = (dot(d, x), dot(d, y));
    let l = u.hypot(v).max(1e-6);
    let r = (a / 2.35).min(1.) * 0.49;
    [0.5 + r * u / l, 0.5 + r * v / l]
}

/// Triangles its strips are given, unless the recipe says.
fn budget(g: &Groom) -> usize {
    let s = &g.style;
    match g.kind.as_str() {
        "brows" => 600,
        "lashes" => 600,
        "moustache" => 1_200,
        "goatee" => 2_000,
        "beard" => 5_000,
        "fur" => 50_000,
        "buzz" => 3_000,
        _ if s.curl[0] > 0. && s.long > 20. => 30_000,
        _ if s.long > 20. => 24_000,
        _ => 16_000,
    }
}

/// Hair too short for strips of it to be told from the skin: painted there, where it is stubble, or the cap alone.
fn too_short(g: &Groom) -> bool { g.style.long < 0.45 }

/// All grooms of one material as a game has them. `lods`: shares of the triangles for sparser versions.
pub fn cards(grooms: &[&Groom], mat: &str, lods: &[f64]) -> Cards {
    let shares: Vec<f64> = std::iter::once(1.).chain(lods.iter().copied()).collect();
    let tall: Vec<Option<Groom>> = grooms.iter().map(|g| g.varied.then(|| g.tall(TALL))).collect();
    let grooms: Vec<&Groom> = grooms.iter().zip(&tall).map(|(g, t)| t.as_ref().unwrap_or(g)).collect();
    struct Made { lods: Vec<Vec<Lock>>, coat: Vec<Vec<super::lay::Strip>>, rows: Vec<(u32, usize, usize)>, ropes: Vec<Vec<Rope>>, sheets: Vec<Sheet>, places: Vec<(usize, usize)>, tones: Vec<V3>, rope_first: usize, cap: Option<usize> }
    let made: Vec<Made> = grooms.par_iter().map(|g| {
        let mut out = Made { lods: Vec::new(), coat: Vec::new(), rows: Vec::new(), ropes: Vec::new(), sheets: Vec::new(), places: Vec::new(), tones: Vec::new(), rope_first: 0, cap: None };
        let s = &g.style;
        let p = g.posed(None, g.points());
        let scalp = s.is_scalp() && g.cap.is_some();
        // ---- strips
        let strips = !too_short(g) && !g.locks[1].is_empty() && (!g.roped() || matches!(s.comb, Comb::Knot(_)));
        if strips && g.varied && g.kind == "fur" {
            let all = g.tris.unwrap_or(budget(g) as u32) as f64;
            out.coat = shares.iter().map(|x| super::lay::strips(g, &p, (all * x) as usize)).collect();
            // ---- pictures of them: for each number of rows some of every tone
            let mut picked: Vec<usize> = Vec::new();
            for rows in 1..=super::lay::ROWS {
                let of: Vec<(usize, V3)> = out.coat[0].iter().enumerate().filter(|(_, s)| s.rows == rows).map(|(i, s)| (i, s.tone)).collect();
                if of.is_empty() { continue }
                let some = by_tone(&of, PLAITED.min(of.len()));
                out.rows.push((rows, picked.len(), some.len()));
                picked.extend(some);
            }
            out.tones = picked.iter().map(|k| out.coat[0][*k].tone).collect();
            out.sheets = picked.par_iter().map(|k| { let s = &out.coat[0][*k]; super::lay::sheet(g, &s.hairs, s.rows, g.seed.wrapping_add(*k as u32), (64, 256), rough(g)) }).collect();
        } else if strips {
            let segs = (s.long / 3.2 + 8. * g.turns()).clamp(if g.varied { 3. } else { 2. }, 60.);
            let all = g.tris.unwrap_or(budget(g) as u32) as f64;
            let count = |share: f64| ((all * share / (2. * segs as f64)) as usize).clamp(8, g.locks[1].len().max(8)).min(g.locks[1].len());
            let first = count(1.);
            let few = g.strands(&p, (g.roots.len() / (first * 26)).max(1));
            let sorts: Vec<(usize, Vec<u32>)> = shares.iter().map(|x| { let of = g.sorted(&p, count(*x)); (of.iter().max().map_or(0, |m| *m as usize + 1), of) }).collect();
            out.lods = sorts.iter().map(|(n, of)| g.laid(&p, &few, of, *n)).collect();
            // ---- pictures of some of them, from the sparsest to the densest
            let size = if scalp { (192, 1024) } else if g.varied { (128, 256) } else if s.long > 1.2 { (64, 256) } else { (64, 128) };
            let locks = &out.lods[0];
            let mut order: Vec<usize> = (0..locks.len()).collect();
            order.sort_by(|a, b| locks[*a].streak.cmp(&locks[*b].streak).then(locks[*a].dense.total_cmp(&locks[*b].dense)).then(a.cmp(b)));
            let plain = order.iter().filter(|i| !locks[**i].streak).count();
            let tiles = if scalp { TILES } else if !g.tones.is_empty() { TONED } else { 8 }.min(order.len());
            let picked: Vec<usize> = if !g.tones.is_empty() { by_tone(&order.iter().map(|i| (*i, locks[*i].tone)).collect::<Vec<_>>(), tiles) } else if plain == 0 || plain == order.len() || tiles < 8 { (0..tiles).map(|t| order[(2 * t + 1) * order.len() / (2 * tiles)]).collect() } else {
                let (a, b) = (tiles * 3 / 4, tiles / 4);
                (0..a).map(|t| order[(2 * t + 1) * plain / (2 * a)]).chain((0..b).map(|t| order[plain + (2 * t + 1) * (order.len() - plain) / (2 * b)])).collect()
            };
            out.tones = picked.iter().map(|k| locks[*k].tone).collect();
            let of = &sorts[0].1;
            let mut whole: Vec<Vec<u32>> = vec![Vec::new(); sorts[0].0];
            for (i, r) in g.roots.iter().enumerate() { if !r.loose { whole[of[r.lock[1] as usize] as usize].push(i as u32) } }
            out.sheets = picked.par_iter().map(|k| {
                let l = &locks[*k];
                let own = &whole[of[l.mid as usize] as usize];
                let s = g.some(&p, own);
                tile(g, l, &s, size)
            }).collect();
        }
        // ---- ropes
        if g.roped() {
            let sides = if s.plait > 0. && s.rope > 0.8 { 10 } else { 6 };
            let few = g.strands(&p, (g.roots.len() / 60_000).max(1));
            let ropes = g.ropes(&p, &few, sides);
            out.rope_first = out.sheets.len();
            let some = ropes.len().min(if ropes.len() > 6 { 6 } else { 2 });
            let made: Vec<Sheet> = (0..some).into_par_iter().map(|t| unrolled(g, &ropes[(2 * t + 1) * ropes.len() / (2 * some)], &few, if ropes.len() > 6 { (128, 1024) } else { (256, 1024) })).collect();
            out.sheets.extend(made);
            out.ropes = vec![ropes];
        }
        // ---- the cap
        if scalp {
            out.cap = Some(out.sheets.len());
            out.sheets.push(capped(g, g.cap.as_ref().unwrap(), &p));
        }
        out.places = out.sheets.iter().map(|s| s.size).collect();
        out
    }).collect();
    // ---- one picture for all
    let sizes: Vec<(usize, usize)> = made.iter().flat_map(|m| m.places.iter().copied()).collect();
    let (side, spots) = Room::fit(&sizes);
    let mut whole = Sheet::new((side, side));
    made.iter().flat_map(|m| &m.sheets).zip(&spots).for_each(|(s, at)| whole.put(s, at));
    let files = whole.pictures();
    let maps = Maps { size: side as u32, material: mat.into(), green: Green::Unreal, out: Out::Glb, files, grain: None, said: Said { size: side as u32, pieces: sizes.len(), ..Default::default() }, others: Vec::new() };
    // ---- the mesh of each version
    let lods = shares.iter().enumerate().map(|(lod, share)| {
        let mut piece = Piece::default();
        let mut first = 0;
        for (g, m) in grooms.iter().zip(&made) {
            let spot = |k: usize| &spots[first + k];
            let coarse = (1. / share.max(0.02)).sqrt() as f32;
            // Brows and lashes with fewer triangles than they usually have are of fewer strips, and each of those is plainer too.
            let plain = if matches!(g.kind.as_str(), "brows" | "lashes") { g.tris.map_or(1., |t| (budget(g) as f32 / t.max(1) as f32).max(1.)) } else { 1. };
            let off = 0.09 * g.cm * coarse * plain * if g.style.is_scalp() || g.varied { 1. } else { 0.35 };
            if let Some(locks) = m.lods.get(lod) {
                let tiles = m.rope_first.max(if m.ropes.is_empty() { m.sheets.len() - m.cap.is_some() as usize } else { 0 });
                let streaks = locks.iter().any(|l| l.streak) && locks.iter().any(|l| !l.streak) && tiles >= 8;
                let mut order: Vec<usize> = (0..locks.len()).collect();
                order.sort_by(|a, b| locks[*a].dense.total_cmp(&locks[*b].dense).then(a.cmp(b)));
                let mut rank = vec![0; locks.len()];
                order.iter().enumerate().for_each(|(r, i)| rank[*i] = r);
                for (i, l) in locks.iter().enumerate() {
                    let (from, many) = if !streaks { (0, tiles) } else if l.streak { (tiles * 3 / 4, tiles / 4) } else { (0, tiles * 3 / 4) };
                    let i32s = if !g.tones.is_empty() { like(l.tone, &m.tones, luck(g.seed, i as u32, 91)) } else { (rank[i] as f32 / locks.len() as f32 * many as f32 + 1.6 * (luck(g.seed, i as u32, 91) - 0.5)).clamp(0., many as f32 - 1.) as usize };
                    piece.strip(g, l, spot(from + i32s), luck(g.seed, i as u32, 92) < 0.5, off, if g.varied && g.kind == "fur" { 4 } else if plain > 1. { ((12. / plain) as usize).max(3) } else if lod == 0 { 12 + (14. * g.turns()) as usize } else { 8 + (8. * g.turns()) as usize });
                }
            }
            if let Some(coat) = m.coat.get(lod) {
                for (i, s) in coat.iter().enumerate() {
                    let (_, from, many) = *m.rows.iter().min_by_key(|r| r.0.abs_diff(s.rows)).expect("a strip has a picture");
                    let k = from + like(s.tone, &m.tones[from..from + many], luck(g.seed, i as u32, 91));
                    piece.laid(g, s, spot(k), luck(g.seed, i as u32, 92) < 0.5);
                }
            }
            for ropes in &m.ropes {
                let some = m.sheets.len() - m.rope_first - m.cap.is_some() as usize;
                for (i, r) in ropes.iter().enumerate() { piece.tube(g, r, spot(m.rope_first + i % some), 0.12 * g.cm * coarse, if g.style.plait > 0. { 90 } else { 14 }) }
            }
            if let (Some(k), Some(c)) = (m.cap, &g.cap) {
                piece.cap(g, c, spot(k), 0.09 * g.cm);
                if g.style.long < 1. {
                    // Short all over: a few of it over each other are its depth.
                    for h in [0.3, 0.55] { piece.cap(g, c, spot(k), h * g.style.long * g.cm + 0.09 * g.cm) }
                }
            }
            first += m.sheets.len();
        }
        piece
    }).collect();
    let look = &grooms.iter().find(|g| g.style.is_scalp()).unwrap_or(&grooms[0]).look;
    let r = |x: f32| (x as f64 * 1e3).round() / 1e3;
    let mut said = serde_json::json!({"name": mat, "alphaMode": "MASK", "alphaCutoff": 0.36, "doubleSided": true, "extras": {"relay": {"hair": {"wet": r(look.wet), "shine": r(look.shine)}}}});
    // A coat lies among short hair that is the skin's own picture: a game is to light both alike.
    if grooms.iter().all(|g| g.varied && g.kind == "fur") { said["extras"]["relay"]["hair"]["coat"] = true.into() }
    if let Some(p) = whole.power() {
        said["emissiveFactor"] = serde_json::json!([1., 1., 1.]);
        said["extensions"] = serde_json::json!({"KHR_materials_emissive_strength": {"emissiveStrength": r(p)}});
    }
    Cards { mat: mat.into(), lods, maps: Arc::new(maps), said }
}

fn apart(a: V3, b: V3) -> f32 { let d: V3 = std::array::from_fn(|k| a[k].max(1e-3).sqrt() - b[k].max(1e-3).sqrt()); dot(d, d) }

/// So many locks that between them are of every colour there is, each the one nearest the middle of its own.
fn by_tone(of: &[(usize, V3)], many: usize) -> Vec<usize> {
    let mut mids = vec![of[0].1];
    let mut near: Vec<f32> = of.iter().map(|x| apart(x.1, mids[0])).collect();
    while mids.len() < many {
        let next = of[near.iter().enumerate().fold((-1f32, 0), |a, (i, d)| if *d > a.0 { (*d, i) } else { a }).1].1;
        near.iter_mut().zip(of).for_each(|(d, x)| *d = d.min(apart(x.1, next)));
        mids.push(next);
    }
    for _ in 0..8 {
        let mut sum = vec![([0f32; 3], 0f32); many];
        for x in of { let k = like(x.1, &mids, 1.); sum[k].0 = add(sum[k].0, x.1); sum[k].1 += 1. }
        mids.iter_mut().zip(&sum).filter(|(_, s)| s.1 > 0.).for_each(|(m, s)| *m = mul(s.0, 1. / s.1));
    }
    mids.iter().map(|m| of.iter().fold((f32::MAX, 0), |a, x| { let d = apart(x.1, *m); if d < a.0 { (d, x.0) } else { a } }).1).collect()
}

/// Which of some colours is most like one; now and then, by luck, the one next to it, so that no two locks beside each other are the same.
fn like(c: V3, of: &[V3], luck: f32) -> usize {
    let mut two = [(f32::MAX, 0); 2];
    for (i, t) in of.iter().enumerate() {
        let d = apart(c, *t);
        if d < two[0].0 { two = [(d, i), two[0]] } else if d < two[1].0 { two[1] = (d, i) }
    }
    two[usize::from(luck < 0.3 && of.len() > 1 && two[1].0 < 0.004)].1
}

/// A lock's hairs seen from out of its strip.
fn tile(g: &Groom, l: &Lock, s: &Strands, size: (usize, usize)) -> Sheet {
    let mut out = Sheet::new(size);
    let (w, h) = (size.0 as f32, size.1 as f32);
    let rows = l.line.len();
    let depth: Vec<(f32, usize)> = {
        let mut d: Vec<(f32, usize)> = (0..s.which.len()).map(|k| {
            let end = g.end(s.which[k]);
            let q = at(&s.at[k * s.n..(k + 1) * s.n], g.whole(s.which[k]), end * 0.5);
            let j = ((end * 0.5 / l.end).min(1.) * (rows - 1) as f32) as usize;
            (dot(sub(q, l.line[j]), l.up[j]), k)
        }).collect();
        d.sort_by(|a, b| a.0.total_cmp(&b.0).then(a.1.cmp(&b.1)));
        d
    };
    let (low, high) = (depth.first().map_or(0., |d| d.0), depth.last().map_or(1., |d| d.0));
    let mean = l.wide.iter().sum::<f32>() / rows as f32;
    for (z, k) in &depth {
        let i = s.which[*k];
        let end = g.end(i);
        let tint = g.tint(i);
        let deep = ((z - low) / (high - low).max(1e-9)).clamp(0., 1.);
        // A hair is finer than the picture is: as wide as it can show, and there as much as it covers.
        let real = 1.9 * s.wide[*k] / mean * w / 2.;
        let least = if g.varied { 1.1 } else { 0.6 };
        let across = |u: f32| { let j = ((u / l.end).min(1.) * (rows - 1) as f32) as usize; dot(sub(at(&s.at[*k * s.n..(*k + 1) * s.n], end, u), l.line[j]), l.side[j]) / l.wide[j] };
        let own = g.varied.then(|| tuft(g.seed, l.mid, across(0.12 * end).clamp(-1., 1.)));
        let (half, there) = (real.max(least), (real / least).clamp(0.6, 1.));
        let steps = s.n * 2;
        let mut was: Option<[f32; 2]> = None;
        for j in 0..=steps {
            let u = end * j as f32 / steps as f32;
            let v = u / l.end;
            if v > 1. { break }
            let x = v * (rows - 1) as f32;
            let m = (x as usize).min(rows - 2);
            let t = x - m as f32;
            let q = at(&s.at[*k * s.n..(*k + 1) * s.n], g.whole(i), u);
            let off = dot(sub(q, lerp(l.line[m], l.line[m + 1], t)), lerp(l.side[m], l.side[m + 1], t)) / mix(l.wide[m], l.wide[m + 1], t);
            let (off, v) = match own { Some((e, mid)) => (mix(off, mid, 0.86 * ease(v * 1.05)), v * e * mix(0.84, 1., luck(g.seed, i, 99))), None => (off, v) };
            let now = [(0.5 + 0.47 * off) * w, v * h];
            if let Some(a) = was {
                let (color, glow) = g.look.at(tint, u);
                let thin = 1. - 0.45 * ease((u / end - 0.75) / 0.25);
                // Deep in the lock, and at its roots, little light gets.
                let low = if g.varied { [0.74, 0.80] } else { [0.42, 0.62] };
                let light = mix(low[0], 1., deep.powf(0.7)) * mix(low[1], 1., ease(v * 6.)) * mix(0.72, 1., luck(g.seed, i, 95));
                let color = mul(color, mix(1., light, 0.35));
                out.line(a, now, half * thin, there, &super::sheet::Ink { color, glow, light, id: luck(g.seed, i, 93), rough: rough(g), lean: 0.35 * off });
            }
            was = Some(now);
            if off.abs() > 1.03 { was = None }
        }
    }
    out.fill();
    out
}

fn rough(g: &Groom) -> f32 { (0.62 / g.look.shine.max(0.1).powf(0.4) * (1. - 0.5 * g.look.wet)).clamp(0.15, 0.95) }

/// A rope's skin unrolled.
fn unrolled(g: &Groom, r: &Rope, s: &Strands, size: (usize, usize)) -> Sheet {
    let mut out = Sheet::new(size);
    let (w, h) = (size.0 as f32, size.1 as f32);
    let sides = r.round[0].len();
    let n = r.line.len();
    let surface = |a: f32, v: f32| {
        let (x, y) = (v * (n - 1) as f32, a.rem_euclid(1.) * sides as f32);
        let (i, k) = ((x as usize).min(n - 2), y as usize % sides);
        let row = |i: usize| mix(r.round[i][k], r.round[i][(k + 1) % sides], y.fract());
        mix(row(i), row(i + 1), x - i as f32)
    };
    // Piece by piece, the deepest first: a hair of a plait is now under and now over.
    let mut parts: Vec<(f32, u32, [f32; 3], [f32; 3])> = Vec::new();
    for (k, on) in &r.hairs {
        for p in on.windows(2) {
            let mut b = p[1];
            b[0] = p[0][0] + (b[0] - p[0][0] + 0.5).rem_euclid(1.) - 0.5;
            if (b[0] - p[0][0]).abs() > 0.2 { continue }
            let deep = 0.5 * (p[0][2] / surface(p[0][0], p[0][1]) + b[2] / surface(b[0], b[1]));
            if deep > 0.35 { parts.push((deep, s.which[*k as usize], p[0], b)) }
        }
    }
    parts.sort_by(|a, b| a.0.total_cmp(&b.0).then(a.1.cmp(&b.1)).then(a.2[1].total_cmp(&b.2[1])));
    out.ground(g.look.at(g.look.tint(g.seed, 0, 0), 0.5).0, 0.35);
    for (deep, i, a, b) in parts {
        let tint = g.tint(i);
        let u = 0.5 * (a[1] + b[1]);
        let (color, glow) = g.look.at(tint, u);
        let ink = super::sheet::Ink { color, glow, light: mix(0.18, 1., ease((deep - 0.45) / 0.6)), id: luck(g.seed, i, 93), rough: rough(g) * 1.15, lean: 0. };
        for turn in [-1., 0., 1.] {
            let q = [[(a[0] + turn) * w, a[1] * h], [(b[0] + turn) * w, b[1] * h]];
            if q[0][0].max(q[1][0]) > -2. && q[0][0].min(q[1][0]) < w + 2. { out.line(q[0], q[1], 0.75, 0.9, &ink) }
        }
    }
    out.fill();
    out
}

/// The roots of all of it, laid flat round the crown.
fn capped(g: &Groom, c: &Cap, p: &Posed) -> Sheet {
    let mut out = Sheet::new((1024, 1024));
    let s = g.strands(p, (g.roots.len() / 60_000).max(1));
    let far = if g.style.long < 1.5 { 9. } else { 3.6 } * g.cm;
    let k = 1024.;
    for (i, h) in s.which.iter().zip(s.at.chunks_exact(s.n)) {
        let tint = g.tint(*i);
        let mut gone = 0.;
        let mut was = flat_of(c, h[0]).map(|x| x * k);
        for j in 1..s.n {
            gone += len(sub(h[j], h[j - 1]));
            let now = flat_of(c, h[j]).map(|x| x * k);
            let u = j as f32 / (s.n - 1) as f32;
            let light = mix(0.5, 0.85, luck(g.seed, *i, 94));
            out.line(was, now, 0.55, 0.62 * (1. - 0.6 * ease(gone / far)), &super::sheet::Ink { color: g.look.at(tint, u * 0.6).0, glow: [0.; 3], light, id: luck(g.seed, *i, 93), rough: rough(g) * 1.3, lean: 0. });
            was = now;
            if gone > far { break }
        }
    }
    out.fill();
    out
}

impl Cards {
    /// Put on a figure and its sparser versions, with its pictures.
    pub fn onto(&self, f: &mut Figure, lods: &mut [Figure]) {
        for (f, piece) in std::iter::once(&mut *f).chain(lods.iter_mut()).zip(&self.lods) {
            let known = f.look.materials.len() == f.mats.len();
            let had = f.mats.len();
            piece.onto(f, &self.mat);
            if f.mats.len() == had { continue }
            if !known { f.look.materials = f.mats[..had].iter().map(|m| crate::gltf::plain_material(m)).collect() }
            f.look.materials.push(self.said.clone());
            f.hairy.push(self.mat.clone());
        }
        f.maps = Some(match &f.maps {
            None => self.maps.clone(),
            Some(m) => Arc::new(Maps { others: m.others.iter().cloned().chain([self.maps.clone()]).collect(), ..(**m).clone() }),
        });
    }
}

/// The hair of a figure, a piece for each material of it.
pub fn all(figure: &str, grooms: &[Arc<Groom>], lods: &[f64]) -> Vec<Cards> {
    let mut mats: Vec<&str> = Vec::new();
    for g in grooms { if !mats.contains(&g.mat.as_str()) { mats.push(&g.mat) } }
    mats.into_iter().map(|m| {
        let own: Vec<&Groom> = grooms.iter().filter(|g| g.mat == m).map(|g| &**g).collect();
        cards(&own, &format!("M_{}_{m}", crate::tex::bare(figure)), lods)
    }).filter(|c| !c.lods[0].tris.is_empty()).collect()
}

/// A mesh as it was before strips of hair were put at the end of it. Kept, it lies in the same place from one picture to
/// the next, and the graphics card has it already.
#[derive(Debug, Clone)]
pub struct Bald { mesh: Mesh, with: Arc<Vec<V3>> }

impl Bald {
    /// What `mesh` was, before `with` came of it.
    pub fn new(mesh: Mesh, with: &Mesh) -> Bald { Bald { mesh, with: with.positions.clone() } }

    /// It, if `now` is still what came of it.
    pub fn of(&self, now: &Mesh) -> Option<&Mesh> { Arc::ptr_eq(&self.with, &now.positions).then_some(&self.mesh) }
}

impl Figure {
    /// Without what stands for its strands in a game.
    pub fn in_strands(&self) -> Figure {
        if let Some(m) = self.bald.as_ref().and_then(|b| b.of(&self.mesh)) {
            let n = m.vertices();
            let morphs = self.morphs.iter().map(|m| Morph { name: m.name.clone(), moves: m.moves.iter().copied().filter(|(v, _)| (*v as usize) < n).collect() }).collect();
            return Figure { mesh: m.clone(), skin: self.skin[..n].to_vec(), morphs, maps: self.painted(), bald: None, ..self.clone() };
        }
        let off: Vec<bool> = self.mats.iter().map(|m| self.hairy.contains(m)).collect();
        let Some(mat) = self.mesh.u32s("mat").filter(|_| off.contains(&true)) else { return self.clone() };
        let mut f = self.with_faces(|t| !off[mat[t] as usize]);
        f.maps = self.painted();
        f
    }

    /// The body and what it wears, for what asks where that is.
    pub fn unhaired(&self) -> std::borrow::Cow<'_, Figure> {
        if self.hairy.is_empty() { std::borrow::Cow::Borrowed(self) } else { std::borrow::Cow::Owned(self.in_strands()) }
    }

    /// The pictures its recipe painted it with, not those of its hair.
    pub fn painted(&self) -> Option<Arc<Maps>> {
        let all = self.maps.as_ref()?;
        if self.hairy.is_empty() { return Some(all.clone()) }
        let mut own = all.all().filter(|m| !self.hairy.contains(&m.material));
        let first = own.next()?;
        Some(Arc::new(Maps { others: own.map(|m| Arc::new(Maps { others: Vec::new(), ..m.clone() })).collect(), ..first.clone() }))
    }

    /// How much hair it has, a line each: of what kind, how many strands and what leads them; and the triangles of its strips.
    pub fn hair_said(&self) -> Option<serde_json::Value> {
        if self.grooms.is_empty() { return None }
        let of: Vec<_> = self.grooms.iter().map(|g| serde_json::json!({"kind": g.kind, "strands": g.roots.len(), "guides": g.free.len()})).collect();
        let slots = self.mesh.u32s("mat").unwrap_or_default();
        let tris = slots.iter().filter(|m| self.mats.get(**m as usize).is_some_and(|m| self.hairy.contains(m))).count();
        let mb: f32 = self.maps.iter().flat_map(|m| m.all()).filter(|m| self.hairy.contains(&m.material)).map(|m| m.said.memory_mb).sum();
        Some(serde_json::json!({"of": of, "game_tris": tris, "memory_mb": (mb * 100.).round() / 100.}))
    }
}
