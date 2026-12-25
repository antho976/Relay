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
#[derive(Debug, Clone, PartialEq, Default, serde::Serialize, serde::Deserialize)]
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
#[derive(Debug, Clone, Default, serde::Serialize, serde::Deserialize)]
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
    /// How much light from round about gets to each point through the hair before it, 0 to 1; empty where all of it does.
    #[serde(default)] pub open: Vec<f32>,
    /// The vertex colour of each point, linear, and how much of its picture is there; none where all of it is, as it is.
    #[serde(default)] pub tone: Vec<[f32; 4]>,
}

/// All the hair of one material: a piece for the model and one for each of its sparser versions, and its pictures.
#[derive(Debug, Clone, serde::Serialize, serde::Deserialize)]
pub struct Cards {
    pub mat: String,
    pub lods: Vec<Piece>,
    pub maps: Arc<Maps>,
    /// Its material as a .glb says it, but for the pictures.
    #[serde(with = "crate::shelf::as_json")] pub said: serde_json::Value,
}

/// Different pictures of a lock; and of fur that is not all of one colour.
const TILES: usize = 21;
const TONED: usize = 32;
/// Pictures of a coat's strips for each number of rows of locks on them.
const PLAITED: usize = 14;
/// Fur shorter than this, in its centimetres, is layers of the skin in a game ([`super::pelt`]): strips of it are only where it is longer.
const TALL: f32 = 3.6;

/// How wide a strip of fur is so far along, beside a plain one.
fn point(v: f32) -> f32 { mix(0.80, 1.1, ease(v / 0.12)) * mix(1., 0.80, ease((v - 0.5) / 0.5)) }

/// Small locks drawn on a strip of fur, each with a point of its own: one point to a strip is a feather.
const POINTS: usize = 5;

/// Where a hair that grows so far across a strip of fur ends, as a share of the strip, and the middle of the lock it goes to.
fn pointed(seed: u32, mid: u32, root: f32) -> (f32, f32) {
    let k = (((root * 0.5 + 0.5) * POINTS as f32) as usize).min(POINTS - 1) as u32;
    let own = |i: u32| luck(seed, mid * POINTS as u32 + k, i);
    (0.58 + 0.42 * own(96), (k as f32 + 0.5 + 0.5 * (own(97) - 0.5)) / POINTS as f32 * 2. - 1. + 0.25 * (own(98) - 0.5))
}

/// What the hairs of a strip are: of the mass, some that go beside it, or short fine ones where it begins. Under the mass
/// lie a few wide full ones, so that between its strips one sees hair and not what is behind the head.
#[derive(Debug, Clone, Copy, PartialEq)]
pub(super) enum Of { Mass, Under, Loose, Short }

/// Hairs that go on one strip.
#[derive(Clone)]
pub(super) struct Lock {
    pub line: Vec<V3>,
    pub side: Vec<V3>,
    pub up: Vec<V3>,
    pub wide: Vec<f32>,
    /// Up to what share of a guide's length it goes.
    pub end: f32,
    pub streak: bool,
    /// How much of its width its hairs would cover side by side, but for how thick a usual one is.
    pub dense: f32,
    /// How much of it grows on the edge of the scalp, 0 to 1.
    pub edge: f32,
    /// The small lock in the middle of it.
    pub mid: u32,
    /// The colour of its hairs, where each has its own.
    pub tone: V3,
    pub of: Of,
    /// Out of the head, across the way it goes: what light is reckoned by, for a flat strip stands for round hair.
    pub out: Vec<V3>,
    /// What share of it lies before the middle of its roots: they do not all begin at one line.
    pub lead: f32,
    /// How much of its picture, from its beginning, it does not show: a curl is as wide on a shorter strip.
    pub skip: f32,
    /// How far its middle stands out before its two sides at each place, a share of its half width: a band wound to a curl is
    /// round across. Empty where it is flat.
    pub bulge: Vec<f32>,
}

impl Lock {
    pub fn mean(&self) -> f32 { self.wide.iter().sum::<f32>() / self.wide.len() as f32 }

    /// By what a picture suits it: hairs drawn for a strip twice as wide would be twice as thick on it.
    fn like(&self) -> V3 { [self.mean().max(1e-6).ln(), 0.7 * self.dense.max(1e-6).ln(), if self.streak { 6. } else { 0. } + 0.5 * self.before() / 0.01] }

    /// How long it is, and what of that lies before the middle of its roots, metres.
    pub fn long(&self) -> f32 { self.line.windows(2).map(|w| len(sub(w[1], w[0]))).sum() }

    fn before(&self) -> f32 { self.lead * self.long() }
}

/// Pictures of one kind of strip: the first of them, and what each was drawn for.
struct Set { of: Of, first: usize, like: Vec<V3>, lead: Vec<[f32; 2]> }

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

/// The same round its points, not from one straight to the next.
pub(super) fn curve(s: &[V3], end: f32, u: f32) -> V3 {
    let x = (u / end).clamp(0., 1.) * (s.len() - 1) as f32;
    let i = (x as usize).min(s.len() - 2);
    let t = x - i as f32;
    let [a, b, c, d] = [s[i.max(1) - 1], s[i], s[i + 1], s[(i + 2).min(s.len() - 1)]];
    std::array::from_fn(|k| b[k] + 0.5 * t * (c[k] - a[k] + t * (2. * a[k] - 5. * b[k] + 4. * c[k] - d[k] + t * (3. * (b[k] - c[k]) + d[k] - a[k]))))
}

fn flat(v: V3, n: V3) -> V3 { sub(v, mul(n, dot(v, n))) }

pub(super) fn round_all(v: &mut [V3]) {
    for _ in 0..2 { super::comb::smooth(v, 1) }
}

impl Groom {
    /// How long a hair is, as a share of its guides: its points lie evenly over that.
    fn whole(&self, i: u32) -> f32 { self.roots[i as usize].long.clamp(0.02, 1.) }

    /// Up to what share of its guides' length a hair is seen as itself: from its band on it is in a plait.
    pub(super) fn end(&self, i: u32) -> f32 {
        let r = &self.roots[i as usize];
        let own = self.whole(i);
        if self.style.rope > 0. && self.style.plait > 0. && matches!(self.style.comb, Comb::Knot(_)) {
            let t: V3 = r.w.iter().zip(r.by).fold([0.; 3], |a, (w, g)| add(a, mul(self.tie[g as usize], *w)));
            if t[0] < 1. { return own.min(t[0] + 1.0 * self.cm / t[2].max(1e-4)) }
        }
        own
    }

    fn roped(&self) -> bool { self.style.rope > 0. }

    /// Its plait hangs, and is large enough for each of its three to be a rope of its own.
    fn woven(&self) -> bool { self.style.plait > 0. && self.style.rope > 0.8 && matches!(self.style.comb, Comb::Knot(_)) }

    /// Curls too close for a strip to follow: it goes along the middle of them, and they are on its picture.
    pub(super) fn baked(&self) -> bool { self.style.curl[0] > 0. && self.style.curl[1] < 3. }

    /// How often a strip goes round with its curl.
    pub(super) fn turns(&self) -> f32 { if self.baked() { 0. } else { self.spins() } }

    fn spins(&self) -> f32 {
        let s = &self.style;
        if s.curl[0] > 0. { s.long * (1. - s.curls) / s.curl[1] } else { 0. }
    }

    /// How often a wave goes to and fro, where it is one that is seen.
    pub(super) fn waves(&self) -> f32 {
        let s = &self.style;
        if s.wave[0] >= 0.4 { s.long / s.wave[1] } else { 0. }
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

    fn of(&self, r: &super::Root) -> Of {
        let s = &self.style;
        // What hangs in the face is a few hairs by themselves.
        if s.is_scalp() && !matches!(s.comb, Comb::Rows) && self.side[r.by[0] as usize] >= super::comb::WISP { return Of::Loose }
        if !r.loose { Of::Mass } else if !s.is_scalp() || r.long * s.long > f32::min(4., 0.5 * s.long) { Of::Loose } else { Of::Short }
    }

    fn has(&self, r: &super::Root, kind: Of) -> bool { let own = self.of(r); own == kind || kind == Of::Under && own == Of::Mass }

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

    /// Which strips hairs of one kind go on: small locks that start, go and end near each other. `u32::MAX`: it has none of it.
    fn sorted(&self, p: &Posed, many: usize, kind: Of) -> Vec<u32> {
        let locks = self.lines(p);
        let n = p.n;
        let all = self.locks[1].len();
        let mut on: Vec<u32> = (0..all as u32).collect();
        let streaked = |i: usize| self.look.tint(self.seed, 0, i as u32).streaked();
        if kind != Of::Mass {
            let mut has = vec![false; all];
            self.roots.iter().filter(|r| self.has(r, kind)).for_each(|r| has[r.lock[1] as usize] = true);
            on.retain(|i| has[*i as usize]);
            if on.is_empty() { return vec![u32::MAX; all] }
        }
        // Each brow has its own, and each lid.
        let apart = matches!(self.style.comb, Comb::Brow | Comb::Lash);
        let many = many.max(if apart { 8 } else { 1 }).min(on.len().max(1));
        if self.varied && all > 5_000 { return self.beside(many) }
        if kind == Of::Mass && (self.style.curl[0] > 0. || self.waves() > 0.) && self.locks[0].len() * 3 <= many * 2 {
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
                let key = |i: u32| if self.style.curl[0] > 0. && !self.baked() { self.behind(i) } else { dot(sub(spot(i, 0.6), mid), long) };
                l.sort_by(|a, b| streaked(*a as usize).cmp(&streaked(*b as usize)).then(key(*a).total_cmp(&key(*b))).then(a.cmp(b)));
                let some = (many * l.len() / all).clamp(1, l.len());
                l.iter().enumerate().for_each(|(k, i)| of[*i as usize] = (next + k * some / l.len()) as u32);
                next += some;
            }
            return of;
        }
        let spots = [(0., 1.), (0.3, 1.), (0.6, 1.), (1., 0.7)];
        let reach = if kind == Of::Short { (4. / self.style.long).min(1.) } else { 1. };
        let what: Vec<[f32; 12]> = on.iter().map(|i| {
            let i = *i as usize;
            let mut o = [0.; 12];
            for (k, (u, w)) in spots.iter().enumerate() {
                let q = locks.lie[i * n + (u * reach * (n - 1) as f32).ceil() as usize];
                (0..3).for_each(|c| o[k * 3 + c] = q[c] / self.cm * w);
            }
            if apart { o[0] += 100. * self.side[self.locks[1][i].by[0] as usize] as f32 }
            // A streak is seen by what lies beside it: mixed with that it is gone.
            if streaked(i) { o[1] += 3. }
            o
        }).collect();
        let far = |a: &[f32; 12], b: &[f32; 12]| a.iter().zip(b).map(|(x, y)| (x - y) * (x - y)).sum::<f32>();
        // Every so many of them to begin with, as they are strewn evenly over the skin; and then each time the one
        // farthest from all there are, so that a few hairs that go their own way have a strip of their own.
        let even = (many / 2).max(1);
        let mut mids: Vec<[f32; 12]> = (0..even).map(|k| what[k * on.len() / even]).collect();
        let mut near: Vec<f32> = what.par_iter().map(|w| mids.iter().map(|m| far(w, m)).fold(f32::MAX, f32::min)).collect();
        while mids.len() < many {
            let next = near.iter().enumerate().fold((0f32, 0), |a, (i, d)| if *d > a.0 { (*d, i) } else { a }).1;
            let m = what[next];
            near.par_iter_mut().zip(&what).for_each(|(d, w)| *d = d.min(far(w, &m)));
            mids.push(m);
        }
        let mut of = vec![0u32; on.len()];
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
        let mut out = vec![u32::MAX; all];
        on.iter().zip(of).for_each(|(i, k)| out[*i as usize] = k);
        out
    }

    /// The strips a sample of its hairs of one kind lies on.
    fn laid(&self, p: &Posed, few: &Strands, of: &[u32], many: usize, kind: Of) -> Vec<Lock> {
        // So many places along a strip are looked at before it is made of as few as will do.
        let steps = (28 + (14. * self.spins() + 7. * self.waves()) as usize).min(few.n * 2);
        let mut own: Vec<Vec<u32>> = vec![Vec::new(); many];
        for (k, i) in few.which.iter().enumerate() {
            let r = &self.roots[*i as usize];
            if self.has(r, kind) { own[of[r.lock[1] as usize] as usize].push(k as u32) }
        }
        let mut count = vec![0u32; many];
        self.roots.iter().filter(|r| self.has(r, kind)).for_each(|r| count[of[r.lock[1] as usize] as usize] += 1);
        let mut mid = vec![(u32::MAX, 0u32); many];
        of.iter().enumerate().filter(|x| *x.1 != u32::MAX).for_each(|(i, k)| { let m = &mut mid[*k as usize]; if m.0 == u32::MAX { m.0 = i as u32 } m.1 += 1 });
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
            if self.baked() {
                // The middle of one whole turn at each place, and as much of one as there is near its ends.
                let turn = (self.style.curl[1] / (end * self.style.long) * (steps - 1) as f32 / 2.).round().max(1.) as usize;
                for _ in 0..2 {
                    let was = line.clone();
                    for j in 0..steps {
                        let r = turn.min(j).min(steps - 1 - j);
                        line[j] = mul(was[j - r..=j + r].iter().fold([0.; 3], |a, p| add(a, *p)), 1. / (2 * r + 1) as f32);
                    }
                }
            }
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
            // One that turns over at each wave shows its edge there: it goes by the waves, not with them.
            for _ in 0..if self.waves() > 0. { 6 } else { 1 } {
                for j in 1..steps - 1 { let s = add(mul(side[j], 2.), add(side[j - 1], side[j + 1])); side[j] = unit(flat(s, ways[j])) }
            }
            let least = if kind == Of::Mass { 0.10 } else { 0.06 } * self.cm;
            let mut wide: Vec<f32> = (0..steps).map(|j| {
                let (s, n) = there[j].iter().fold((0f32, 0f32), |a, q| (a.0 + dot(sub(*q, line[j]), side[j]).powi(2), a.1 + 1.));
                (2.0 * (s / n.max(1.)).sqrt()).max(least)
            }).collect();
            for _ in 0..2 { for j in 1..steps - 1 { wide[j] = 0.5 * wide[j] + 0.25 * (wide[j - 1] + wide[j + 1]) } }
            // A few hairs that cross and part again would make beads on a string: they do that on the picture.
            if kind == Of::Loose { let all = (wide.iter().map(|w| w * w).sum::<f32>() / steps as f32).sqrt(); wide.fill(all) }
            if self.baked() { wide.iter_mut().for_each(|w| *w *= 1.2) }
            // On the edge of the scalp hair is thin and fine: there a strip begins as a few hairs together, with skin beside them, and
            // is as wide as it gets a little farther on. All as wide as they are from the first, they are the brim of a wig.
            let fine = own.iter().map(|i| self.roots[few.which[*i as usize] as usize].wide).sum::<f32>() / own.len() as f32;
            let edge = if self.style.is_scalp() && kind != Of::Loose { 1. - ease((fine - 0.62) / 0.3) } else { 0. };
            // What fills up under the others is not there yet at all: through so few hairs one is to see the skin.
            let (edge, first, far) = if kind == Of::Under { ((3. * edge).min(1.), 0.03, 2.4) } else { (edge, 0.5, 1.8) };
            if edge > 0. {
                let mut gone = 0.;
                for j in 0..steps {
                    if j > 0 { gone += len(sub(line[j], line[j - 1])) }
                    wide[j] *= mix(1., mix(first, 1., ease(gone / (far * self.cm))), edge);
                }
            }
            let mut up: Vec<V3> = (0..steps).map(|j| { let n = cross(side[j], ways[j]); if dot(n, out(j)) < 0. { mul(n, -1.) } else { n } }).collect();
            if self.varied {
                for (j, w) in wide.iter_mut().enumerate().take(steps) { *w *= point(j as f32 / (steps - 1) as f32) }
                // Lit as the skin under it is, or every lock is a tile of a roof.
                for u in up.iter_mut().take(steps) { *u = unit(add(mul(*u, 0.22), mul(out(0), 0.78))) }
            }
            let mut round: Vec<V3> = if self.varied { up.clone() } else { (0..steps).map(|j| unit(add(flat(out(j), ways[j]), mul(up[j], 0.35)))).collect() };
            // The under layer lies closer to the head, as far as there is room.
            let deeper: Vec<V3> = if kind != Of::Under { Vec::new() } else { (0..steps).map(|j| {
                let i = ((u(j) * (p.n - 1) as f32) as usize).min(p.n - 1);
                mul(out(j), -(0.45 * p.ground[self.locks[1][mid[k].0 as usize].by[0] as usize * p.n + i][3]).clamp(0., 0.6 * self.cm))
            }).collect() };
            // Its hairs begin here and there, not all where their middle does: it reaches back to the first of them.
            let mut lead = 0.;
            let before = line.len();
            if !matches!(self.style.comb, Comb::Brow | Comb::Lash) && !self.varied {
                let along = unit(flat(ways[0], out(0)));
                let mut back: Vec<f32> = own.iter().map(|i| dot(sub(line[0], hair(*i)[0]), along)).collect();
                back.sort_by(f32::total_cmp);
                let step = line.windows(2).map(|w| len(sub(w[1], w[0]))).sum::<f32>() / (steps - 1) as f32;
                let more = ((back[back.len() * 9 / 10].clamp(0., 1.6 * self.cm) / step.max(1e-6)).round() as usize).min(steps / 3);
                if more > 0 {
                    let first = line[0];
                    line.splice(0..0, (0..more).map(|k| sub(first, mul(along, step * (more - k) as f32))));
                    for v in [&mut side, &mut up, &mut round] { let x = v[0]; v.splice(0..0, std::iter::repeat_n(x, more)); }
                    let x = wide[0];
                    wide.splice(0..0, std::iter::repeat_n(x, more));
                    lead = more as f32 / (steps + more - 1) as f32;
                }
            }
            let more = line.len() - before;
            deeper.iter().enumerate().for_each(|(j, d)| line[more + j] = add(line[more + j], *d));
            let streak = own.iter().filter(|i| self.tint(few.which[**i as usize]).streaked()).count() * 2 > own.len();
            let mean = wide.iter().sum::<f32>() / wide.len() as f32;
            let tone = if self.tones.is_empty() { [0.; 3] } else { mul(own.iter().fold([0.; 3], |a, i| add(a, self.tones[few.which[*i as usize] as usize])), 1. / own.len() as f32) };
            Lock { line, side, up, out: round, lead, wide, end, streak, tone, skip: 0., bulge: Vec::new(), of: kind, dense: count[k] as f32 * fine / mean, edge, mid: mid[k].0 }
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
        // Between two points of it by both: by the nearer one alone a lock that swings is bent to and fro.
        let at = u.clamp(0., 1.) * (self.n - 1) as f32;
        let k = (at as usize).min(self.n - 2);
        let mut w: Vec<(u16, f32)> = Vec::new();
        for (g, x) in r.by.iter().zip(r.w).filter(|x| x.1 > 0.) {
            for (o, much) in [(0, 1. - (at - k as f32)), (1, at - k as f32)] {
                for (j, y) in self.hang[*g as usize * self.n + k + o].iter().take_while(|y| y.1 > 0.) {
                    let y = x * y * much;
                    if y > 0. { match w.iter_mut().find(|z| z.0 == *j) { Some(z) => z.1 += y, None => w.push((*j, y)) } }
                }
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
        // A plait that hangs is three ropes that go over and under each other, not one with a picture of that on it.
        let thirds = self.woven();
        let made: Vec<(u32, usize, Option<f32>)> = led.into_iter().flat_map(|(id, g)| if thirds { vec![(id, g, Some(0.)), (id, g, Some(1.)), (id, g, Some(2.))] } else { vec![(id, g, None)] }).collect();
        made.par_iter().filter_map(|(id, guide, third)| {
            let own: Vec<u32> = hairs.get(id)?.iter().copied().filter(|k| third.is_none_or(|t| (luck(self.seed, few.which[*k as usize], 43) * 3.).floor() == t)).collect();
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
            let (line, up, side) = match third {
                None => (line, up, side),
                Some(t) => {
                    let line: Vec<V3> = (0..steps).map(|j| {
                        let u = from + (1. - from) * j as f32 / (steps - 1) as f32;
                        let (x, y) = s.across(far(u) / self.cm, (1. - u) * all / self.cm, 0., 0., *t, [0.; 3]);
                        add(line[j], add(mul(side[j], x * self.cm), mul(up[j], y * self.cm)))
                    }).collect();
                    let ways: Vec<V3> = (0..steps).map(|j| unit(sub(line[(j + 1).min(steps - 1)], line[j.max(1) - 1]))).collect();
                    let up: Vec<V3> = (0..steps).map(|j| unit(flat(up[j], ways[j]))).collect();
                    let side = (0..steps).map(|j| cross(up[j], ways[j])).collect();
                    (line, up, side)
                }
            };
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
            let usual = if thirds { 0.36 } else { 0.8 } * self.style.rope * self.cm;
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
    /// As it was when it had so many points, triangles and moves.
    fn back(&mut self, [at, tris, stir]: [usize; 3]) {
        self.at.truncate(at);
        self.up.truncate(at);
        self.side.truncate(at);
        self.uv.truncate(at);
        self.hang.truncate(at);
        self.tris.truncate(tris);
        self.stir.truncate(stir);
    }

    fn quad(&mut self, a: u32, b: u32, c: u32, d: u32) { self.tris.extend([[a, b, c], [a, c, d]]) }

    /// `span`: which part of the picture's width it shows.
    /// `lead`: what share of the picture lies before the middle of the roots on it, and how long that was. The roots on it come to
    /// lie where those of the strip are: else a parting is a row of steps, and hair grows out of the brow.
    #[allow(clippy::too_many_arguments)]
    fn strip(&mut self, g: &Groom, l: &Lock, spot: &Spot, span: [f32; 2], lead: [f32; 2], off: f32, most: usize) {
        let flip = span[0] > span[1];
        let n = l.line.len();
        let [lo, hi] = g.own_side(&g.locks[1][l.mid as usize]);
        let edge = |j: usize| [sub(l.line[j], mul(l.side[j], l.wide[j])), add(l.line[j], mul(l.side[j], l.wide[j]))].map(|p| [p[0].clamp(lo, hi), p[1], p[2]]);
        let mid = (l.lead * (n - 1) as f32).round() as usize;
        let start = mid - ((mid as f32 * (lead[1] / l.before().max(1e-9)).min(1.)).round() as usize).min(mid);
        let mut on: Vec<usize> = fewest(&|j| edge(j + start), n - start, off, most).into_iter().map(|j| j + start).collect();
        if mid > start && !on.contains(&mid) { on.push(mid); on.sort_unstable() }
        let from = self.at.len() as u32;
        for j in &on {
            let gone = (*j as f32 - mid as f32) / (n - 1 - mid) as f32;
            let v = if *j >= mid { lead[0] + (1. - lead[0]) * gone } else { lead[0] * (*j - start) as f32 / (mid - start) as f32 };
            let v = l.skip + (1. - l.skip) * v;
            let hang = g.hold(&g.locks[1][l.mid as usize], gone.max(0.) * l.end);
            let sides = edge(*j);
            // Three across where it is round: its middle and two sides that lie back.
            let back = l.bulge.get(*j).map_or([0.; 3], |b| mul(l.up[*j], b * l.wide[*j]));
            let across: &[(f32, V3)] = if l.bulge.is_empty() { &[(0., sides[0]), (1., sides[1])] } else { &[(0., sub(sides[0], back)), (0.5, l.line[*j]), (1., sub(sides[1], back))] };
            for (k, p) in across {
                let p = *p;
                // A coat's strip that lies along the edge of a foot goes no lower than the floor the beast stands on.
                self.at.push(if g.varied { [p[0], p[1], p[2].max(0.08 * g.cm)] } else { p });
                // Round, as the lock is that it stands for.
                self.up.push(unit(add(l.out[*j], mul(l.side[*j], (2. * k - 1.) * if g.varied { 0.45 } else { 0.3 }))));
                self.side.push(if flip { mul(l.side[*j], -1.) } else { l.side[*j] });
                self.uv.push(spot.uv(mix(span[0], span[1], *k), v));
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
        let row = if l.bulge.is_empty() { 2 } else { 3 };
        for k in 0..on.len() as u32 - 1 {
            // Its face is where its way out is.
            let j = on[k as usize];
            let way = sub(l.line[on[k as usize + 1]], l.line[j]);
            for a in (0..row - 1).map(|c| from + k * row + c) {
                if dot(cross(l.side[j], way), l.up[j]) > 0. { self.quad(a, a + 1, a + row + 1, a + row) } else { self.quad(a, a + row, a + row + 1, a + 1) }
            }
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
                let out = r.round[*j][k % sides] * if *j == n - 1 || *j == 0 && r.span[0] > 0. { 0.35 } else { 1. };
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
        // A coat's own tone; of other hair a game asks each point of a strip how deep in the hair it lies: in the red of its colour, which nothing here reads of hair.
        let toned = |c: &u32| match (self.tone.get(*c as usize), self.open.get(*c as usize)) {
            (Some(t), _) => t.map(|x| (x.clamp(0., 1.) * 255. + 0.5) as u8),
            (None, Some(o)) => [(o * 255.).round() as u8, 255, 255, 255],
            _ => [255; 4],
        };
        m.set_layer("color", Domain::Corner, Data::Rgba8(Arc::new(corners.iter().map(toned).collect())));
        // A body that had no colour of its own is white, or the hair would lose its.
        if !(self.tone.is_empty() && self.open.is_empty()) && f.mesh.rgba8s("color").is_none() { let c = f.mesh.corners(); f.mesh.set_layer("color", Domain::Corner, Data::Rgba8(Arc::new(vec![[255; 4]; c]))) }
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
pub(super) fn budget(g: &Groom) -> usize {
    let s = &g.style;
    match g.kind.as_str() {
        "brows" => 1_400,
        "lashes" => 600,
        "moustache" => 1_200,
        "goatee" => 2_000,
        "beard" => 12_000,
        "fur" => 30_000,
        "buzz" => 3_000,
        "stubble" => 3_200,
        _ if (s.curl[0] > 0. || s.wave[0] >= 0.4) && s.long > 20. => 46_000,
        _ if s.curl[0] > 0. && s.long > 8. => 40_000,
        _ if s.long > 20. => 36_000,
        _ => 24_000,
    }
}

/// Hair too short for strips of it to be told from the skin: painted there, where it is stubble, or the cap alone.
fn too_short(g: &Groom) -> bool { g.style.long < 0.45 }

/// All grooms of one material as a game has them. `lods`: shares of the triangles for sparser versions.
pub fn cards(grooms: &[&Groom], mat: &str, lods: &[f64]) -> Cards { shared(grooms, mat, 1., lods) }

/// The same with the first of them `of` its triangles, and the sparser ones shares of that.
fn shared(grooms: &[&Groom], mat: &str, of: f64, lods: &[f64]) -> Cards {
    let shares: Vec<f64> = std::iter::once(of).chain(lods.iter().map(|l| l * of)).collect();
    let tall: Vec<Option<Groom>> = grooms.iter().map(|g| g.varied.then(|| g.tall(TALL))).collect();
    let grooms: Vec<&Groom> = grooms.iter().zip(&tall).map(|(g, t)| t.as_ref().unwrap_or(g)).collect();
    struct Made { drawn: Vec<super::tress::Drawn>, lods: Vec<Vec<Lock>>, coat: Vec<Vec<super::lay::Strip>>, rows: Vec<(u32, usize, usize)>, ropes: Vec<Vec<Rope>>, sheets: Vec<Sheet>, places: Vec<(usize, usize)>, sets: Vec<Set>, tones: Vec<V3>, rope_first: usize, cap: Option<usize> }
    let made: Vec<Made> = grooms.par_iter().map(|g| {
        let mut out = Made { drawn: Vec::new(), lods: Vec::new(), coat: Vec::new(), rows: Vec::new(), ropes: Vec::new(), sheets: Vec::new(), places: Vec::new(), sets: Vec::new(), tones: Vec::new(), rope_first: 0, cap: None };
        let s = &g.style;
        let p = g.posed(None, g.points());
        let scalp = s.is_scalp() && g.cap.is_some();
        // ---- strips
        let strips = !too_short(g) && !g.locks[1].is_empty() && (!g.roped() || matches!(s.comb, Comb::Knot(_)));
        if g.kind == "stubble" && !g.locks[1].is_empty() {
            let all = g.tris.unwrap_or(budget(g) as u32) as f64;
            out.lods = shares.iter().map(|x| super::tress::shaved(g, &p, (all * x / 4.) as usize, Of::Short)).collect();
            for (d, s) in super::tress::shaven(g, (all / 4.) as usize, Of::Short) { out.drawn.push(d); out.sheets.push(s) }
        } else if strips && g.varied && g.kind == "fur" {
            let all = g.tris.map_or(budget(g) as f64, |t| t as f64 * (1. - super::pelt::LAYERED));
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
            out.sheets = picked.par_iter().map(|k| { let s = &out.coat[0][*k]; super::lay::sheet(g, &s.hairs, s.rows, g.seed.wrapping_add(*k as u32), (128, 512), rough(g)) }).collect();
        } else if strips && super::tress::is_for(g) {
            let on = super::tress::Laying::new(g, g.baked());
            // What fills up under curls that strips go round with goes straight down.
            let filled = ((g.turns() > 0. || g.waves() > 0.) && !g.baked() && scalp).then(|| super::tress::Laying::under(g));
            let on_of = |kind: Of| if kind == Of::Under { filled.as_ref().unwrap_or(&on) } else { &on };
            let plain = (2. + s.long / 5.) as f64;
            let all = g.tris.unwrap_or(budget(g) as u32) as f64;
            // Steps a strip of each kind takes, about; how many there are of it follows from its share of the triangles.
            let steps = (2. + s.long / 5. + 11. * g.turns() + 4. * g.waves() + if g.baked() { s.long / 6. } else { 0. }).min(60.) as f64;
            let brow = [(Of::Short, 1., 1.2)];
            let kinds: &[(Of, f64, f64)] = if matches!(s.comb, Comb::Brow) { &brow } else if scalp { &[(Of::Mass, 0.62, steps), (Of::Under, 0.11, if filled.is_some() { plain } else { steps }), (Of::Loose, 0.15, steps), (Of::Short, 0.12, 2.5)] } else { &[(Of::Mass, 0.66, steps), (Of::Loose, 0.07, steps), (Of::Short, 0.15, 2.5)] };
            out.lods = shares.iter().map(|x| kinds.iter().flat_map(|(kind, part, steps)| {
                let many = ((all * x * part / (2. * steps)) as usize).max(4);
                let on = on_of(*kind);
                if !scalp || matches!(kind, Of::Loose | Of::Short) { return on.few(&p, many, *kind) }
                let sides = if g.baked() { 2 } else { 1 };
                if *kind == Of::Mass && g.baked() && g.locks[0].len() * sides <= many {
                    // Each curl there is, on two strips across each other, for it is round, or on one that goes round itself; and more between them, each by itself.
                    let of: Vec<u32> = g.locks[1].iter().map(|r| r.lock[0]).collect();
                    let mut all = on.many(&p, &of, g.locks[0].len(), *kind);
                    let across: Vec<Lock> = all.iter().filter(|_| sides > 1).map(|l| Lock { side: l.up.clone(), up: l.side.iter().map(|s| mul(*s, -1.)).collect(), ..l.clone() }).collect();
                    all.extend(across);
                    all.extend(on.few(&p, many - g.locks[0].len() * sides, *kind));
                    return all;
                }
                let of = g.sorted(&p, many.min(g.locks[1].len()), *kind);
                let many = of.iter().filter(|m| **m != u32::MAX).max().map_or(0, |m| *m as usize + 1);
                on.many(&p, &of, many, *kind)
            }).collect()).collect();
            let high = if scalp { if s.long > 14. || g.baked() && s.long > 7. { 1024 } else { 512 } } else { 256 };
            let some: &[(Of, usize, (usize, usize))] = if brow.len() == kinds.len() { &[(Of::Short, 6, (64, 128))] } else if scalp { &[(Of::Mass, 14, (128, high)), (Of::Under, 3, (128, high / 2)), (Of::Loose, 6, (64, high)), (Of::Short, 10, (64, 256))] } else { &[(Of::Mass, 9, (128, high)), (Of::Loose, 3, (64, high)), (Of::Short, 10, (64, 128))] };
            for (kind, many, size) in some { for (d, s) in on_of(*kind).pictures(&out.lods[0], *kind, *many, *size) { out.drawn.push(d); out.sheets.push(s) } }
            if !scalp && brow.len() != kinds.len() {
                // Under a beard the skin is as one shaved: its tufts begin in short hair, and beside the last of them that thins out.
                for (l, x) in out.lods.iter_mut().zip(&shares) { l.extend(super::tress::shaved(g, &p, (all * x * 0.12 / 4.) as usize, Of::Under)) }
                for (d, s) in super::tress::shaven(g, (all * 0.12 / 4.) as usize, Of::Under) { out.drawn.push(d); out.sheets.push(s) }
            }
            for l in out.lods.iter_mut().flatten().filter(|_| g.baked()) {
                // Curls keep their size: a shorter strip shows less of them.
                if let Some(k) = super::tress::suits(l, &out.drawn, true, luck(g.seed, l.mid, 91)) { l.skip = (1. - l.long() / out.drawn[k].long).clamp(0., 0.8) }
            }
        } else if strips {
            let segs = (s.long / 3.2 + 8. * g.turns() + 3. * g.waves()).clamp(if g.varied { 3. } else { 2. }, 60.);
            let kinds = if scalp { vec![(Of::Mass, 1., 26), (Of::Under, 0.2, 40), (Of::Loose, 0.35, 10), (Of::Short, 0.5, 14)] } else { vec![(Of::Mass, 1., 26)] };
            // They share what triangles there are; a short one takes few.
            let all = g.tris.unwrap_or(budget(g) as u32) as f64 / kinds.iter().map(|(k, part, _)| part * if *k == Of::Short { (4. / segs as f64).min(1.) } else { 1. }).sum::<f64>();
            let count = |share: f64| ((all * share / (2. * segs as f64)) as usize).clamp(8, g.locks[1].len().max(8)).min(g.locks[1].len());
            // Of the hairs that go beside the rest, and of the short ones it begins with, are some strips too: without them
            // its outline and its edge on the skin are those of a wig.
            let few = |of: Of, each: usize| -> Strands {
                let all: Vec<u32> = (0..g.roots.len() as u32).filter(|i| g.has(&g.roots[*i as usize], of)).collect();
                g.some(&p, &all.iter().copied().step_by((all.len() / each.max(1)).max(1)).collect::<Vec<_>>())
            };
            let count = |x: f64| if g.baked() { (count(x) / 2).max(1) } else { count(x) };
            let first = count(1.);
            out.lods = shares.iter().map(|_| Vec::new()).collect();
            for (kind, part, each) in kinds {
                let some = few(kind, (first as f64 * part) as usize * each);
                let hairs = g.roots.iter().filter(|r| g.has(r, kind)).count();
                let many = |x: f64| if kind == Of::Mass { count(x) } else { (hairs / 6).min((count(x) as f64 * part) as usize) };
                if many(1.) == 0 { continue }
                let sorts: Vec<(usize, Vec<u32>)> = shares.iter().map(|x| { let of = g.sorted(&p, many(*x).max(1), kind); (of.iter().filter(|m| **m != u32::MAX).max().map_or(0, |m| *m as usize + 1), of) }).collect();
                let mut made: Vec<Vec<Lock>> = sorts.iter().map(|(n, of)| g.laid(&p, &some, of, *n, kind)).collect();
                if kind == Of::Mass && g.baked() {
                    // A curl is round: a second strip through each, across the first.
                    for l in &mut made {
                        let across: Vec<Lock> = l.iter().map(|l| Lock { side: l.up.clone(), up: l.side.iter().map(|s| mul(*s, -1.)).collect(), ..l.clone() }).collect();
                        l.extend(across);
                    }
                }
                // ---- pictures of some of them
                let size = if scalp { (128, if s.long > 14. { 1024 } else { 512 }) } else if g.varied || matches!(g.kind.as_str(), "beard" | "moustache" | "goatee") { (128, 256) } else if s.long > 1.2 { (64, 256) } else { (128, 256) }; // a brow is looked at from nearest of all
                let locks = &made[0];
                if !locks.is_empty() {
                    let tiles = if kind == Of::Short { 8 } else if kind != Of::Mass { 3 } else if scalp { TILES - if g.roped() { 4 } else { 0 } } else if !g.tones.is_empty() { TONED } else { 8 }.min(locks.len());
                    let toned = !g.tones.is_empty() && kind == Of::Mass;
                    let picked = if toned { by_tone(&locks.iter().enumerate().map(|(i, l)| (i, l.tone)).collect::<Vec<_>>(), tiles) } else { spread(&locks.iter().map(Lock::like).collect::<Vec<_>>(), tiles) };
                    if toned { out.tones = picked.iter().map(|k| locks[*k].tone).collect() }
                    out.sets.push(Set { of: kind, first: out.sheets.len(), like: picked.iter().map(|k| locks[*k].like()).collect(), lead: picked.iter().map(|k| [locks[*k].lead, locks[*k].before()]).collect() });
                    let of = &sorts[0].1;
                    let mut whole: Vec<Vec<u32>> = vec![Vec::new(); sorts[0].0];
                    for (i, r) in g.roots.iter().enumerate() { if g.has(r, kind) { whole[of[r.lock[1] as usize] as usize].push(i as u32) } }
                    out.sheets.extend(picked.par_iter().map(|k| tile(g, &locks[*k], &g.some(&p, &whole[of[locks[*k].mid as usize] as usize]), size)).collect::<Vec<_>>());
                }
                out.lods.iter_mut().zip(made).for_each(|(a, b)| a.extend(b));
            }
        }
        // ---- ropes
        if g.roped() {
            let sides = if g.woven() { 8 } else { 6 };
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
    let lods: Vec<Piece> = shares.iter().enumerate().map(|(lod, share)| {
        let mut piece = Piece::default();
        let mut first = 0;
        for (g, m) in grooms.iter().zip(&made) {
            let spot = |k: usize| &spots[first + k];
            let coarse = (1. / share.max(0.02)).sqrt() as f32;
            // Brows and lashes with fewer triangles than they usually have are of fewer strips, and each of those is plainer too.
            let plain = if matches!(g.kind.as_str(), "brows" | "lashes") { g.tris.map_or(1., |t| (budget(g) as f32 / t.max(1) as f32).max(1.)) } else { 1. };
            let off = 0.09 * g.cm * coarse * plain * if g.style.is_scalp() || g.varied { 1. } else { 0.35 };
            if let Some(locks) = m.lods.get(lod).filter(|_| !m.drawn.is_empty()) {
                let most = (g.tris.unwrap_or(budget(g) as u32) as f64 * share * 1.04) as usize;
                let mark = [piece.at.len(), piece.tris.len(), piece.stir.len()];
                // As true to their lines as there are triangles for.
                let mut off = 0.03 * g.cm * coarse;
                for turn in 0..9 {
                    for (i, l) in locks.iter().enumerate() {
                        let i = i as u32;
                        let Some(k) = super::tress::suits(l, &m.drawn, g.baked(), luck(g.seed, l.mid, 91)) else { continue };
                        let span = if luck(g.seed, i, 92) < 0.5 { [1., 0.] } else { [0., 1.] };
                        piece.strip(g, l, spot(k), span, [0., 0.], match l.of { Of::Under => 2.5 * off, Of::Loose => 0.5 * off, _ => off }, if l.of == Of::Short { 4 } else if g.turns() > 0. { 100 } else { 60 });
                    }
                    if piece.tris.len() - mark[1] <= most || turn == 8 { break }
                    piece.back(mark);
                    off *= 1.25;
                }
            } else if let Some(locks) = m.lods.get(lod) {
                for (i, l) in locks.iter().enumerate() {
                    let i = i as u32;
                    let Some(set) = m.sets.iter().find(|s| s.of == l.of) else { continue };
                    let k = if !m.tones.is_empty() { like(l.tone, &m.tones, luck(g.seed, i, 91)) } else { suits(l.like(), &set.like, luck(g.seed, i, 91)) };
                    // Of a picture drawn for a wider one it has a part, not all of it squeezed.
                    let part = if g.style.is_scalp() { (l.like()[0] - set.like[k][0]).exp().clamp(0.4, 1.) } else { 1. };
                    // On the edge of the scalp one with less hair than its picture shows less of it, and leaves the skin beside it bare.
                    let thin = mix(1., ((l.like()[1] - set.like[k][1]) / 0.7).exp().clamp(0.25, 1.), l.edge);
                    let slim = (thin < 1.).then(|| Lock { wide: l.wide.iter().map(|w| w * thin).collect(), ..l.clone() });
                    let (l, part) = (slim.as_ref().unwrap_or(l), part * thin);
                    let from = (1. - part) * luck(g.seed, i, 94);
                    let span = if luck(g.seed, i, 92) < 0.5 { [from + part, from] } else { [from, from + part] };
                    let most = match l.of {
                        Of::Short => 4,
                        _ if g.varied && g.kind == "fur" => 4,
                        _ if plain > 1. => ((12. / plain) as usize).max(3),
                        _ if lod == 0 => 12 + (14. * g.turns() + 5. * g.waves()) as usize,
                        _ => 8 + (8. * g.turns()) as usize,
                    };
                    piece.strip(g, l, spot(set.first + k), span, set.lead[k], off, most);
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
    let mut lods = lods;
    let airs: Vec<Air> = grooms.iter().filter(|g| !g.varied && !matches!(g.style.comb, Comb::Brow | Comb::Lash) && !too_short(g)).map(|g| Air::of(g)).collect();
    if !airs.is_empty() { for l in &mut lods { l.open = (0..l.at.len()).into_par_iter().map(|i| airs.iter().map(|a| a.open(l.at[i], l.up[i])).product()).collect() } }
    // How much hair there is over what its strips show of it: what is before a hair on the way of the light is reckoned by that.
    let hairs: f32 = grooms.iter().map(|g| {
        let few = (g.roots.len() / 4000).max(1);
        let s = g.strands(&g.posed(None, g.points()), few);
        let last = (s.n - 1).max(1) as f32;
        s.at.chunks_exact(s.n).zip(&s.wide).map(|(h, w)| h.windows(2).enumerate().map(|(i, p)| 2. * w * crate::render::hair::tapered((i as f32 + 0.5) / last) * len(sub(p[1], p[0]))).sum::<f32>()).sum::<f32>() * few as f32
    }).sum();
    let shown: f32 = lods[0].tris.iter().map(|t| {
        let [a, b, c] = t.map(|v| lods[0].at[v as usize]);
        let uv = t.map(|v| lods[0].uv[v as usize]);
        let there = [[1. / 3.; 3], [0.6, 0.2, 0.2], [0.2, 0.6, 0.2], [0.2, 0.2, 0.6]].iter().map(|w| whole.covers([0, 1].map(|k| (0..3).map(|i| uv[i][k] * w[i]).sum()))).sum::<f32>() / 4.;
        len(cross(sub(b, a), sub(c, a))) / 2. * there
    }).sum();
    let first = grooms.iter().find(|g| g.style.is_scalp()).unwrap_or(&grooms[0]);
    let look = &first.look;
    let r = |x: f32| (x as f64 * 1e3).round() / 1e3;
    let mut said = serde_json::json!({"name": mat, "alphaMode": "MASK", "alphaCutoff": 0.36, "doubleSided": true, "extras": {"relay": {"hair": {"wet": r(look.wet), "shine": r(look.shine), "dense": r(hairs / shown.max(1e-9)), "thin": r(first.thin()), "rough": r(rough(first)), "open": !airs.is_empty(), "coils": first.baked(), "fair": r(look.color.into_iter().fold(0., f32::max))}}}});
    // A coat lies among short hair that is the skin's own picture: a game is to light both alike.
    if grooms.iter().all(|g| g.varied && g.kind == "fur") { said["extras"]["relay"]["hair"]["coat"] = true.into(); said["extensions"] = serde_json::json!({"KHR_materials_specular": {"specularFactor": 0.2}}) }
    if let Some(p) = whole.power() {
        said["emissiveFactor"] = serde_json::json!([1., 1., 1.]);
        said["extensions"]["KHR_materials_emissive_strength"] = serde_json::json!({"emissiveStrength": r(p)});
    }
    Cards { mat: mat.into(), lods, maps: Arc::new(maps), said }
}

/// How thick hair lies in the room round a head, in cells: what light from round about has to come through.
struct Air { low: V3, cell: f32, n: [usize; 3], thick: Vec<f32>, least: f32 }

impl Air {
    fn of(g: &Groom) -> Air {
        let few = (g.roots.len() / 6000).max(1);
        let s = g.strands(&g.posed(None, g.points()), few);
        let (low, high) = s.at.iter().fold(([f32::MAX; 3], [f32::MIN; 3]), |(a, b), p| (std::array::from_fn(|k| a[k].min(p[k])), std::array::from_fn(|k: usize| b[k].max(p[k]))));
        let cell = (0.55 * g.cm).max((0..3).map(|k| high[k] - low[k]).fold(0., f32::max) / 160.);
        let n: [usize; 3] = std::array::from_fn(|k| ((high[k] - low[k]) / cell) as usize + 1);
        let mut air = Air { low, cell, n, thick: vec![0.; n[0] * n[1] * n[2]], least: if g.baked() { 0.45 } else { 0. } };
        for (h, w) in s.at.chunks_exact(s.n).zip(&s.wide) {
            for p in h.windows(2) {
                if let Some(i) = air.at(lerp(p[0], p[1], 0.5)) { air.thick[i] += 2. * w * 0.8 * len(sub(p[1], p[0])) * few as f32 / cell.powi(3) }
            }
        }
        air
    }

    fn at(&self, p: V3) -> Option<usize> {
        let c: [f32; 3] = std::array::from_fn(|k| (p[k] - self.low[k]) / self.cell);
        if (0..3).any(|k| c[k] < 0. || c[k] >= self.n[k] as f32) { return None }
        Some((c[2] as usize * self.n[1] + c[1] as usize) * self.n[0] + c[0] as usize)
    }

    /// What share of the light on the side it is seen from gets to a place: straight in, and aslant from six ways round that.
    fn open(&self, p: V3, up: V3) -> f32 {
        let x = unit(cross(up, if up[2].abs() < 0.8 { [0., 0., 1.] } else { [1., 0., 0.] }));
        let y = cross(up, x);
        let sum: f32 = (0..7).map(|k| {
            let (s, c) = (std::f32::consts::TAU * k as f32 / 6.).sin_cos();
            let d = if k == 6 { up } else { add(mul(up, 0.64), add(mul(x, 0.77 * c), mul(y, 0.77 * s))) };
            let much: f32 = (0..12).filter_map(|j| self.at(add(p, mul(d, (j as f32 + 0.9) * self.cell))).map(|i| self.thick[i])).sum::<f32>() * self.cell;
            (-0.10 * much).exp()
        }).sum();
        // Tight curls stand off each other and send the light on every way: they are never as dark within as hair that lies.
        mix(self.least, 1., (1.12 * sum / 7.).clamp(0.02, 1.))
    }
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

/// So many of some points that between them stand for all.
fn spread(of: &[V3], many: usize) -> Vec<usize> {
    let far = |a: V3, b: V3| { let d = sub(a, b); dot(d, d) };
    let near = |x: V3, m: &mut dyn Iterator<Item = V3>| m.enumerate().fold((f32::MAX, 0), |a, (i, q)| { let d = far(x, q); if d < a.0 { (d, i) } else { a } }).1;
    let mut mids: Vec<V3> = (0..many).map(|k| of[k * of.len() / many]).collect();
    for _ in 0..12 {
        let mut sum = vec![([0f32; 3], 0f32); many];
        for x in of { let k = near(*x, &mut mids.iter().copied()); sum[k] = (add(sum[k].0, *x), sum[k].1 + 1.) }
        mids.iter_mut().zip(&sum).filter(|(_, s)| s.1 > 0.).for_each(|(m, s)| *m = mul(s.0, 1. / s.1));
    }
    mids.iter().map(|m| near(*m, &mut of.iter().copied())).collect()
}

/// Which picture suits a strip: by luck one of the few that do best, so that no two beside each other are the same.
fn suits(l: V3, of: &[V3], luck: f32) -> usize {
    let mut d: Vec<(f32, usize)> = of.iter().enumerate().map(|(i, t)| (len(sub(l, *t)), i)).collect();
    d.sort_by(|a, b| a.0.total_cmp(&b.0).then(a.1.cmp(&b.1)));
    let some = d.iter().take(4).filter(|x| x.0 < d[0].0 + 0.35).count().max(1);
    d[(luck * some as f32) as usize % some].1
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
    // Where on the strip each hair begins; from there it goes on to the strip's end as the strip does.
    let first = ((l.lead * (rows - 1) as f32).round() as usize).min(rows - 2);
    let whole = l.line.windows(2).map(|w| len(sub(w[1], w[0]))).sum::<f32>();
    let along = unit(sub(l.line[1], l.line[0]));
    let begins: Vec<f32> = (0..s.which.len()).map(|k| if l.lead > 0. { (l.lead + dot(sub(s.at[k * s.n], l.line[first]), along) / whole).clamp(0., 0.5) } else { 0. }).collect();
    let v_of = |k: usize, u: f32| begins[k] + (1. - begins[k]) * u / l.end;
    let u_of = |k: usize, v: f32| (v - begins[k]) / (1. - begins[k]) * l.end;
    let depth: Vec<(f32, usize)> = {
        let mut d: Vec<(f32, usize)> = (0..s.which.len()).map(|k| {
            let end = g.end(s.which[k]);
            let q = at(&s.at[k * s.n..(k + 1) * s.n], g.whole(s.which[k]), end * 0.5);
            let j = (v_of(k, end * 0.5).min(1.) * (rows - 1) as f32) as usize;
            (dot(sub(q, l.line[j]), l.up[j]), k)
        }).collect();
        d.sort_by(|a, b| a.0.total_cmp(&b.0).then(a.1.cmp(&b.1)));
        d
    };
    // Seen from out of its strip a lock is straight and as wide as the strip, whatever way both of them go: else what lies
    // beside another strip than its own would go to and fro on it.
    let across = |k: usize, u: f32| {
        let x = v_of(k, u).clamp(0., 1.) * (rows - 1) as f32;
        let m = (x as usize).min(rows - 2);
        let t = x - m as f32;
        let q = curve(&s.at[k * s.n..(k + 1) * s.n], g.whole(s.which[k]), u);
        dot(sub(q, lerp(l.line[m], l.line[m + 1], t)), lerp(l.side[m], l.side[m + 1], t)) / mix(l.wide[m], l.wide[m + 1], t)
    };
    const ROWS: usize = 40;
    let mut lies = [[0f32, 1.]; ROWS + 1];
    for r in 0..=ROWS {
        // The curls of one, and the way a coat lies, are its picture.
        if g.baked() || g.varied || l.of == Of::Loose { continue }
        let v = r as f32 / ROWS as f32;
        let on: Vec<f32> = (0..s.which.len()).filter(|k| (0. ..=g.end(s.which[*k])).contains(&u_of(*k, v))).map(|k| across(k, u_of(k, v)).clamp(-3., 3.)).collect();
        if on.len() < 3 { if r > 0 { lies[r] = lies[r - 1] } continue }
        let mid = on.iter().sum::<f32>() / on.len() as f32;
        lies[r] = [mid, (2. * (on.iter().map(|x| (x - mid).powi(2)).sum::<f32>() / on.len() as f32).sqrt()).max(0.25)];
    }
    let lies = |v: f32| { let x = v.clamp(0., 1.) * ROWS as f32; let i = (x as usize).min(ROWS - 1); let t = ease(x - i as f32); [0, 1].map(|c| mix(lies[i][c], lies[i + 1][c], t)) };
    // A strip is no even sheet but tufts with gaps between them, each round and one before the other: that is what is seen of
    // hair from a metre away, where one hair is finer than a pixel.
    let fine = !matches!(g.style.comb, Comb::Brow | Comb::Lash) && !g.varied;
    let mass = l.of == Of::Mass && fine && !g.baked();
    let mut tufts: std::collections::BTreeMap<u32, Vec<usize>> = Default::default();
    depth.iter().for_each(|(_, k)| tufts.entry(g.roots[s.which[*k] as usize].lock[1]).or_default().push(*k));
    struct Tuft { mid: [f32; ROWS + 1], half: f32, out: f32 }
    let out_of: Vec<f32> = { let mut o = vec![0.; s.which.len()]; depth.iter().for_each(|(z, k)| o[*k] = *z); o };
    let mut of = vec![0usize; s.which.len()];
    let made: Vec<Tuft> = tufts.values().enumerate().map(|(t, own)| {
        own.iter().for_each(|k| of[*k] = t);
        let (mut mid, mut wide, mut n) = ([0f32; ROWS + 1], 0f32, 0f32);
        for r in 0..=ROWS {
            let v = r as f32 / ROWS as f32;
            let [a, b] = lies(v);
            let on: Vec<f32> = own.iter().filter(|k| (0. ..=g.end(s.which[**k])).contains(&u_of(**k, v))).map(|k| (across(*k, u_of(*k, v)) - a) / b).filter(|x| x.abs() < 2.).collect();
            if on.is_empty() { mid[r] = mid[r.max(1) - 1]; continue }
            mid[r] = on.iter().sum::<f32>() / on.len() as f32;
            on.iter().for_each(|x| (wide, n) = (wide + (x - mid[r]).powi(2), n + 1.));
        }
        Tuft { mid, half: (2. * (wide / n.max(1.)).sqrt()).max(0.05), out: own.iter().map(|k| out_of[*k]).sum::<f32>() / own.len() as f32 }
    }).collect();
    let mut order: Vec<usize> = depth.iter().map(|d| d.1).collect();
    if mass { order.sort_by(|a, b| { let z = |k: usize| mix(made[of[k]].out, out_of[k], 0.3); z(*a).total_cmp(&z(*b)).then(a.cmp(b)) }) }
    let span = |v: &mut dyn Iterator<Item = f32>| v.fold((f32::MAX, f32::MIN), |a, x| (a.0.min(x), a.1.max(x)));
    let share = |x: f32, (low, high): (f32, f32)| ((x - low) / (high - low).max(1e-9)).clamp(0., 1.);
    let (all, each) = (span(&mut out_of.iter().copied()), span(&mut made.iter().map(|t| t.out)));
    let mean = l.mean();
    out.long = whole / h / (2. * mean / (0.94 * w));
    // How far out of its strip a hair is at a place, in the strip's half widths.
    let out_at = |k: usize, u: f32| {
        let m = ((v_of(k, u).clamp(0., 1.) * (rows - 1) as f32) as usize).min(rows - 1);
        dot(sub(curve(&s.at[k * s.n..(k + 1) * s.n], g.whole(s.which[k]), u), l.line[m]), l.up[m]) / l.wide[m]
    };
    #[allow(clippy::type_complexity)]
    let mut parts: Vec<(f32, [f32; 2], [f32; 2], f32, f32, super::sheet::Ink)> = Vec::new();
    for k in &order {
        let i = s.which[*k];
        let end = g.end(i);
        let tint = g.tint(i);
        let tuft = &made[of[*k]];
        let deep = if mass && made.len() > 2 { 0.6 * share(tuft.out, each) + 0.4 * share(out_of[*k], all) } else { share(out_of[*k], all) };
        // A hair is finer than the picture is: as wide as it can show, and there as much as it covers.
        let real = if fine { 0.85 } else if g.varied { 1.9 } else { 0.9 } * if l.of == Of::Under { 2.4 } else { 1. } * s.wide[*k] / mean * w / 2.;
        let least = if g.varied { 1.1 } else { 0.6 };
        let own = g.varied.then(|| pointed(g.seed, l.mid, across(*k, 0.12 * end).clamp(-1., 1.)));
        let (half, there) = (real.max(least), (real / least).clamp(if g.varied { 0.6 } else { 0.3 }, 1.));
        let lock = g.roots[i as usize].lock[1];
        let id = (0.5 + 0.8 * (luck(g.seed, lock, 93) - 0.5) + 0.6 * (luck(g.seed, i, 93) - 0.5)).clamp(0., 1.);
        let steps = s.n * 4;
        let mut was: Option<[f32; 2]> = None;
        for j in 0..=steps {
            let u = end * j as f32 / steps as f32;
            let v = v_of(*k, u);
            if v > 1. { break }
            let [mid, broad] = lies(v);
            let mut off = (across(*k, u) - mid) / broad;
            let mut about = 0.;
            if mass && made.len() > 2 {
                let x = v * ROWS as f32;
                let r = (x as usize).min(ROWS - 1);
                let m = mix(tuft.mid[r], tuft.mid[r + 1], x - r as f32);
                about = ((off - m) / tuft.half).clamp(-1.5, 1.5);
                off = mix(off, m, mix(0.15, 0.5, v));
            }
            let (off, v) = match own { Some((e, mid)) => (mix(off, mid, 0.86 * ease(v * 1.05)), v * e * mix(0.84, 1., luck(g.seed, i, 99))), None => (off, v) };
            let now = [(0.5 + 0.47 * off) * w, v * h];
            if let Some(a) = was {
                let (color, glow) = g.look.at(tint, u);
                let thin = 1. - 0.45 * ease((u / end - 0.75) / 0.25);
                // Deep in the lock, at the edge of its tuft and at its roots little light gets.
                // Of a curl what comes to the front is lit, and what goes round behind it is not.
                let deep = if g.baked() { ease(0.5 + 0.55 * out_at(*k, u)) } else { deep };
                let light = mix(0.35, 1., deep.powf(0.7)) * (1. - 0.45 * (about * about).min(1.)) * mix(0.62, 1., ease((v - begins[*k]) * 6.)) * mix(0.7, 1., luck(g.seed, i, 95));
                // A coat is lit as its skin is.
                let light = if g.varied { mix(0.74, 1., deep.powf(0.7)) * mix(0.80, 1., ease(v * 6.)) * mix(0.72, 1., luck(g.seed, i, 95)) } else { light };
                let light = match l.of { Of::Mass => light, Of::Under => light * 0.65, _ => mix(light, 1., 0.6) };
                // For who lights it as cloth; the hair before it on the way of the light makes most of that itself.
                let color = mul(color, mix(1., light, if g.baked() { 0.5 } else { 0.15 }));
                let ink = super::sheet::Ink { color, glow, light, id, rough: rough(g), lean: 0.35 * off + 0.35 * about };
                if g.baked() { parts.push((deep, a, now, half * thin, there, ink)) } else { out.line(a, now, half * thin, there, &ink) }
            }
            was = Some(now);
            if off.abs() > 1.03 { was = None }
        }
    }
    parts.sort_by(|a, b| a.0.total_cmp(&b.0));
    parts.iter().for_each(|(_, a, b, half, there, ink)| out.line(*a, *b, *half, *there, ink));
    out.fill();
    out
}

pub(super) fn rough(g: &Groom) -> f32 {
    // A coat over a whole body shines as strips all along a back would: rough enough for none to be a film of milk.
    let own = if super::pelt::is_for(g) { 0.84 } else { 0.62 };
    (own / g.look.shine.max(0.1).powf(0.4) * (1. - 0.5 * g.look.wet)).clamp(0.15, 0.95)
}

/// A rope's skin unrolled.
fn unrolled(g: &Groom, r: &Rope, s: &Strands, size: (usize, usize)) -> Sheet {
    let mut out = Sheet::new(size);
    let (w, h) = (size.0 as f32, size.1 as f32);
    let sides = r.round[0].len();
    let n = r.line.len();
    out.long = r.line.windows(2).map(|w| len(sub(w[1], w[0]))).sum::<f32>() / h / (std::f32::consts::TAU * r.round.iter().flatten().sum::<f32>() / (n * sides) as f32 / w).max(1e-9);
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
    // Under long hair it is seen at the roots alone.
    let k = if g.style.long > 14. { 512. } else { 1024. };
    let mut out = Sheet::new((k as usize, k as usize));
    let s = g.strands(p, (g.roots.len() / 60_000).max(1));
    let far = if g.style.long < 1.5 { 9. } else { 3.6 } * g.cm;
    let full = if g.style.long < 4. { 0.62 } else { 0.4 };
    for (i, h) in s.which.iter().zip(s.at.chunks_exact(s.n)) {
        let tint = g.tint(*i);
        // A thin hair at the edge of the scalp hides next to nothing: drawn as the others are, a row of them is a painted band.
        let fine = mix(0.12, 1., ease((g.roots[*i as usize].wide - 0.6) / 0.35));
        let mut gone = 0.;
        let mut was = flat_of(c, h[0]).map(|x| x * k);
        for j in 1..s.n {
            gone += len(sub(h[j], h[j - 1]));
            let now = flat_of(c, h[j]).map(|x| x * k);
            let u = j as f32 / (s.n - 1) as f32;
            let light = mix(0.5, 0.85, luck(g.seed, *i, 94));
            out.line(was, now, 0.55, full * fine * (1. - 0.6 * ease(gone / far)), &super::sheet::Ink { color: g.look.at(tint, u * 0.6).0, glow: [0.; 3], light, id: luck(g.seed, *i, 93), rough: rough(g) * 1.3, lean: 0. });
            was = now;
            if gone > far { break }
        }
    }
    // It ends where nothing grows any more, whatever hangs over that, or its own outline would be seen on the skin.
    for t in &c.tris {
        let (at, much) = (t.map(|v| flat_of(c, c.at[v as usize]).map(|x| x * k)), t.map(|v| ease(c.much[v as usize] * 1.6)));
        out.thin(at, much);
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

/// The hair of a figure, a piece for each material of it. `most`: triangles the whole figure may have. A coat nobody gave a number takes no
/// more than half of them; other hair of which nobody said how many (brows and lashes are always told) two fifths, so that some are left for
/// what it is and wears.
pub fn all(figure: &str, on: &Figure, grooms: &[Arc<Groom>], lods: &[f64], most: Option<u32>) -> Vec<Cards> {
    let within = |g: &Arc<Groom>| -> Arc<Groom> {
        match most.map(|m| m / 2).filter(|m| super::pelt::is_for(g) && g.tris.is_none() && *m < super::pelt::USUAL) { Some(m) => Arc::new(Groom { tris: Some(m), ..(**g).clone() }), None => g.clone() }
    };
    let grooms: Vec<Arc<Groom>> = grooms.iter().map(within).collect();
    let mut mats: Vec<&str> = Vec::new();
    for g in &grooms { if !mats.contains(&g.mat.as_str()) { mats.push(&g.mat) } }
    mats.into_iter().flat_map(|m| {
        let own: Vec<&Groom> = grooms.iter().filter(|g| g.mat == m).map(|g| &**g).collect();
        let name = format!("M_{}_{m}", crate::tex::bare(figure));
        // Under the strips of a coat, and alone where it is short, the skin's own surface over itself.
        let under = own.iter().find_map(|g| super::pelt::pelt(g, on, &format!("{name}_Pelt"), lods));
        let made = cards(&own, &name, lods);
        let free = own.iter().all(|g| !super::pelt::is_for(g) && (g.tris.is_none() || matches!(g.kind.as_str(), "brows" | "lashes")));
        let made = match most.filter(|_| free).map(|m| m as usize * 2 / 5) {
            Some(n) if made.lods[0].tris.len() > n => shared(&own, &name, n as f64 / made.lods[0].tris.len() as f64, lods),
            _ => made,
        };
        under.into_iter().chain([made]).collect::<Vec<_>>()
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
