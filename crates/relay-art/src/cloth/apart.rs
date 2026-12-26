//! Cloth that cannot go through itself. A step is taken as the solver asks for it, but no further than up to the first touch: of
//! each point and face, and each two edges, that are near each other when the step begins, a plane between the two is never
//! crossed by either, all the way there (Chen and others, "Offset Geometric Contact", 2025, and its half spaces, "Divide and
//! Truncate"). What is on its own side of such a plane before and after is so at every moment between, so cloth that starts clear of
//! itself is clear of itself for good, however hard it is pressed, and no point need remember which side it is on.

use super::solve::*;
use rayon::prelude::*;

/// Two parts of a cloth come no nearer than this, whatever presses them.
const LEAST: f64 = 1e-4;
/// Fewer than this are looked at on one thread.
const MANY: usize = 4096;

/// A point and a face, or an edge and another: `a` its first one or two points, `b` the rest; the last doubled where there are fewer.
#[derive(Clone, Copy, Debug)]
struct Pair {
    v: [u32; 4],
    /// Of a point and a face; of two edges otherwise.
    face: bool,
    /// They hang together by a thread: they do not go through each other, but nothing pushes them apart.
    near: bool,
    /// The way the two will have gone together before they can be as near as the push reaches: until then they are not looked at.
    safe: f64,
    /// Which two it is of: how far each has gone is kept for a point, a face and an edge.
    of: [u32; 2],
}

/// Where two such are nearest: how far apart, the way from the second to the first, and the share of each point.
#[derive(Clone, Copy)]
struct Meet { d: f64, n: V, g: [f64; 4] }

impl Pair {
    fn meet(&self, x: &[V]) -> Meet {
        let p = self.v.map(|v| x[v as usize]);
        let (g, d) = if self.face {
            let g = weights(p[0], p[1], p[2], p[3]);
            ([1., g[0], g[1], g[2]], sub(p[0], add(add(mul(p[1], g[0]), mul(p[2], g[1])), mul(p[3], g[2]))))
        } else {
            let (s, t) = between(p[0], p[1], p[2], p[3]);
            ([1. - s, s, 1. - t, t], sub(add(p[0], mul(sub(p[1], p[0]), s)), add(p[2], mul(sub(p[3], p[2]), t))))
        };
        let l = len(d);
        Meet { d: l, n: if l > 1e-12 { mul(d, 1. / l) } else { [0.; 3] }, g }
    }
    /// How many of its points are of the first.
    fn first(&self) -> usize { if self.face { 1 } else { 2 } }
}

/// Where two lines from `p` to `q` and from `r` to `s` are nearest, as shares of the way along each.
fn between(p: V, q: V, r: V, s: V) -> (f64, f64) {
    let (d1, d2, w) = (sub(q, p), sub(s, r), sub(p, r));
    let (a, e, f) = (dot(d1, d1), dot(d2, d2), dot(d2, w));
    if a < 1e-24 && e < 1e-24 { return (0., 0.) }
    if a < 1e-24 { return (0., (f / e).clamp(0., 1.)) }
    let c = dot(d1, w);
    if e < 1e-24 { return ((-c / a).clamp(0., 1.), 0.) }
    let b = dot(d1, d2);
    let den = a * e - b * b;
    let at = if den > 1e-14 * a * e { ((b * f - c * e) / den).clamp(0., 1.) } else { 0. };
    let t = (b * at + f) / e;
    if t < 0. { ((-c / a).clamp(0., 1.), 0.) } else if t > 1. { (((b - c) / a).clamp(0., 1.), 1.) } else { (at, t) }
}

/// An edge that goes through a face it has no point of.
#[derive(Clone, Copy, Debug)]
pub struct Through { pub edge: u32, pub tri: u32, /** How far along the edge. */ pub s: f64 }

/// The points, edges and faces of a cloth, and which of them are near each other.
pub struct Apart {
    tris: Vec<[u32; 3]>,
    edges: Vec<[u32; 2]>,
    /// Which points and edges are looked at with each face, so each two are met once.
    points_of: Vec<[u32; 3]>,
    edges_of: Vec<[u32; 3]>,
    /// The points a thread from each, in order.
    round: Vec<Vec<u32>>,
    /// Points sewn onto each other are one.
    one: Vec<u32>,
    /// How near two parts come before they are pushed apart, and how near a pair is found.
    apart: f64,
    reach: f64,
    pairs: Vec<Pair>,
    /// Where each point was from the middle of it all when they were, and how far each point, face and edge has gone since.
    at: Vec<V>,
    went: Vec<f64>,
    face_went: Vec<f64>,
    edge_went: Vec<f64>,
    met: Vec<(u32, Meet)>,
    /// Those of them that may meet before any two have gone so much more together.
    soon: (Vec<u32>, f64),
    /// The face each point and each edge is looked at with.
    of: (Vec<u32>, Vec<u32>),
}

const NONE: u32 = u32::MAX;

impl Apart {
    pub fn new(n: usize, tris: &[[u32; 3]], seams: &[[u32; 2]], apart: f64, step: f64) -> Apart {
        let mut one: Vec<u32> = (0..n as u32).collect();
        fn top(one: &mut [u32], mut v: u32) -> u32 { while one[v as usize] != v { one[v as usize] = one[one[v as usize] as usize]; v = one[v as usize] } v }
        for [a, b] in seams { let (a, b) = (top(&mut one, *a), top(&mut one, *b)); one[a.max(b) as usize] = a.min(b) }
        for v in 0..n as u32 { one[v as usize] = top(&mut one, v) }
        let mut index: std::collections::HashMap<[u32; 2], u32> = std::collections::HashMap::with_capacity(tris.len() * 3 / 2);
        let (mut edges, mut points_of, mut edges_of) = (Vec::with_capacity(tris.len() * 3 / 2), vec![[NONE; 3]; tris.len()], vec![[NONE; 3]; tris.len()]);
        let mut had = vec![false; n];
        let mut round = vec![Vec::new(); n];
        for (t, v) in tris.iter().enumerate() {
            for k in 0..3 {
                let (a, b) = (v[k], v[(k + 1) % 3]);
                if !std::mem::replace(&mut had[a as usize], true) { points_of[t][k] = a }
                index.entry([a.min(b), a.max(b)]).or_insert_with(|| { edges_of[t][k] = edges.len() as u32; edges.push([a, b]); edges.len() as u32 - 1 });
                let (a, b) = (one[a as usize], one[b as usize]);
                round[a as usize].push(b);
                round[b as usize].push(a);
            }
        }
        round.iter_mut().for_each(|r| { r.sort_unstable(); r.dedup() });
        let mut of = (vec![0; n], vec![0; edges.len()]);
        for t in 0..tris.len() { for k in 0..3 { if points_of[t][k] != NONE { of.0[points_of[t][k] as usize] = t as u32 }
        if edges_of[t][k] != NONE { of.1[edges_of[t][k] as usize] = t as u32 } } }
        Apart { of, edge_went: vec![0.; edges.len()], face_went: vec![0.; tris.len()], went: vec![0.; n], at: Vec::new(), pairs: Vec::new(), met: Vec::new(), soon: (Vec::new(), 0.), tris: tris.to_vec(), edges, points_of, edges_of, round, one, apart, reach: apart + step * 0.6 }
    }

    /// Every two faces nearer than `reach` by their boxes, given to `one` with what it is to put its own in; in one order. Of `some`
    /// only, those with one of them.
    fn near<T: Send>(&self, x: &[V], reach: f64, some: Option<&[bool]>, one: impl Fn(usize, usize, &mut Vec<T>) + Sync) -> Vec<T> {
        let half = reach * 0.5;
        let boxes: Vec<(V, V)> = self.tris.par_iter().with_min_len(MANY).map(|t| {
            let p = t.map(|v| x[v as usize]);
            (std::array::from_fn(|k| p[0][k].min(p[1][k]).min(p[2][k]) - half), std::array::from_fn(|k| p[0][k].max(p[1][k]).max(p[2][k]) + half))
        }).collect();
        if boxes.is_empty() { return Vec::new() }
        let (lo, hi) = boxes.iter().fold(([f64::MAX; 3], [f64::MIN; 3]), |(l, h), b| (std::array::from_fn(|k| l[k].min(b.0[k])), std::array::from_fn(|k| h[k].max(b.1[k]))));
        // Cells about as wide as a face with its reach, and no more of them than some for each face.
        let mean = boxes.iter().map(|b| (0..3).map(|k| b.1[k] - b.0[k]).fold(0., f64::max)).sum::<f64>() / boxes.len() as f64;
        let cell = (mean * 1.1).max(((0..3).map(|k| hi[k] - lo[k] + 1e-6).product::<f64>() / (boxes.len() as f64 * 24. + 4096.)).cbrt());
        let size: [usize; 3] = std::array::from_fn(|k| ((hi[k] - lo[k]) / cell) as usize + 1);
        let of = |p: V| -> [usize; 3] { std::array::from_fn(|k| (((p[k] - lo[k]) / cell).max(0.) as usize).min(size[k] - 1)) };
        let cells = |b: &(V, V)| { let (l, h) = (of(b.0), of(b.1)); (l[0]..=h[0]).flat_map(move |i| (l[1]..=h[1]).flat_map(move |j| (l[2]..=h[2]).map(move |k| (i * size[1] + j) * size[2] + k))) };
        let mut start = vec![0u32; size.iter().product::<usize>() + 1];
        boxes.iter().for_each(|b| cells(b).for_each(|c| start[c + 1] += 1));
        (1..start.len()).for_each(|i| start[i] += start[i - 1]);
        let mut put = start.clone();
        let mut held = vec![0u32; start[start.len() - 1] as usize];
        boxes.iter().enumerate().for_each(|(t, b)| cells(b).for_each(|c| { held[put[c] as usize] = t as u32; put[c] += 1 }));
        let used: Vec<u32> = (0..start.len() - 1).filter(|c| start[c + 1] > start[*c] + 1).map(|c| c as u32).collect();
        used.par_chunks(256).flat_map_iter(|used| {
            let mut out = Vec::new();
            for c in used {
                let c = *c as usize;
                let own = &held[start[c] as usize..start[c + 1] as usize];
                if some.is_some_and(|some| !own.iter().any(|t| some[*t as usize])) { continue }
                for (i, s) in own.iter().enumerate() { for t in &own[i + 1..] {
                    if some.is_some_and(|some| !some[*s as usize] && !some[*t as usize]) { continue }
                    let (a, b) = (&boxes[*s as usize], &boxes[*t as usize]);
                    if (0..3).any(|k| a.0[k] > b.1[k] || b.0[k] > a.1[k]) { continue }
                    // Of all the cells both are in, only the first.
                    let l = of(std::array::from_fn(|k| a.0[k].max(b.0[k])));
                    if (l[0] * size[1] + l[1]) * size[2] + l[2] != c { continue }
                    one(*s as usize, *t as usize, &mut out);
                } }
            }
            out
        }).collect()
    }

    /// The pairs near each other as the cloth lies now; those of `some` faces only, the others are as they were.
    fn look(&mut self, x: &[V], some: Option<&[bool]>) {
        let reach = self.reach;
        let same = |a: u32, b: u32| self.one[a as usize] == self.one[b as usize];
        let by = |a: &[u32], b: &[u32]| a.iter().any(|a| b.iter().any(|b| self.round[self.one[*a as usize] as usize].binary_search(&self.one[*b as usize]).is_ok()));
        // By their boxes alone most are too far.
        type Room = (V, V);
        let round = |v: &[u32]| -> Room { v[1..].iter().map(|v| x[*v as usize]).fold((x[v[0] as usize], x[v[0] as usize]), |(l, h), p| (std::array::from_fn(|k| l[k].min(p[k])), std::array::from_fn(|k| h[k].max(p[k])))) };
        let of_edges: Vec<Room> = self.edges.par_iter().with_min_len(MANY).map(|e| round(e)).collect();
        let off = |a: &Room, b: &Room| (0..3).any(|k| a.0[k] - b.1[k] >= reach || b.0[k] - a.1[k] >= reach);
        let gone = |p: &Pair| if some.is_none() { 0. } else { self.gone(p) };
        let found = self.near(x, reach, some, |s, t, out| {
            for (s, t) in [(s, t), (t, s)] {
                if self.points_of[s] == [NONE; 3] { continue }
                let (f, room) = (self.tris[t], round(&self.tris[t]));
                for v in self.points_of[s] {
                    if v == NONE || off(&(x[v as usize], x[v as usize]), &room) || f.iter().any(|w| same(*w, v)) { continue }
                    let p = Pair { v: [v, f[0], f[1], f[2]], face: true, near: false, safe: 0., of: [v, t as u32] };
                    let d = p.meet(x).d;
                    if d < reach { out.push(Pair { near: by(&[v], &f), safe: gone(&p) + d - self.apart, ..p }) }
                }
            }
            for e in self.edges_of[s] { for o in self.edges_of[t] {
                if e == NONE || o == NONE || off(&of_edges[e as usize], &of_edges[o as usize]) { continue }
                let (a, b) = (self.edges[e as usize], self.edges[o as usize]);
                if a.iter().any(|a| b.iter().any(|b| same(*a, *b))) { continue }
                let p = Pair { v: [a[0], a[1], b[0], b[1]], face: false, near: false, safe: 0., of: [e, o] };
                let d = p.meet(x).d;
                if d < reach { out.push(Pair { near: by(&a, &b), safe: gone(&p) + d - self.apart, ..p }) }
            } }
        });
        let whole = mean(x);
        self.soon.1 = 0.;
        let Some(some) = some else {
            self.pairs = found;
            self.at = x.iter().map(|p| sub(*p, whole)).collect();
            [&mut self.went, &mut self.face_went, &mut self.edge_went].into_iter().for_each(|w| w.fill(0.));
            return;
        };
        let of = &self.of;
        self.pairs.retain(|p| if p.face { !some[of.0[p.of[0] as usize] as usize] && !some[p.of[1] as usize] } else { !p.of.iter().any(|e| some[of.1[*e as usize] as usize]) });
        self.pairs.extend(found);
        for (_, v) in some.iter().zip(&self.tris).filter(|x| *x.0) { v.iter().for_each(|v| self.at[*v as usize] = sub(x[*v as usize], whole)) }
    }

    /// How far the two of a pair have gone together since all were looked at.
    fn gone(&self, p: &Pair) -> f64 { if p.face { self.went[p.of[0] as usize] + self.face_went[p.of[1] as usize] } else { self.edge_went[p.of[0] as usize] + self.edge_went[p.of[1] as usize] } }

    /// Sees which parts are near each other where a step begins.
    pub fn start(&mut self, x: &[V]) {
        // All of it that goes one way together parts nothing. One part may have been looked at after another had gone as far as it
        // may: three times that is what there is between where a pair is found and where it is pushed.
        let most = (self.reach - self.apart) * 0.333;
        let whole = mean(x);
        let far = |v: usize| { let d = sub(sub(x[v], whole), self.at[v]); dot(d, d) };
        if self.at.len() != x.len() { self.look(x, None) } else if (0..x.len()).any(|v| far(v) > most * most) {
            let old: Vec<bool> = (0..x.len()).map(|v| far(v) > most * most * 0.25).collect();
            let some: Vec<bool> = self.tris.iter().map(|t| t.iter().any(|v| old[*v as usize])).collect();
            let few = some.iter().filter(|s| **s).count() < some.len() / 2;
            self.look(x, few.then_some(&some));
        }
        let apart = self.apart;
        if self.soon.1 <= 0. {
            self.soon.1 = (self.reach - apart) * 0.07;
            self.soon.0 = self.pairs.par_iter().enumerate().with_min_len(MANY * 4).filter(|(_, p)| p.safe - self.gone(p) <= self.soon.1).map(|(i, _)| i as u32).collect();
        }
        let found: Vec<(u32, f64, Meet)> = self.soon.0.par_iter().with_min_len(MANY).filter_map(|i| {
            let p = &self.pairs[*i as usize];
            let now = self.gone(p);
            if now < p.safe { return None }
            let m = p.meet(x);
            Some((*i, now + m.d - apart, m))
        }).collect();
        self.met.clear();
        for (i, safe, m) in found {
            self.pairs[i as usize].safe = safe;
            if m.d < apart { self.met.push((i, m)) }
        }
    }

    /// The furthest any point goes in one step: what is not near by then is not met.
    pub fn most(&self) -> f64 { self.apart * 0.45 }

    /// Pushes what is too near apart, one pair after another in one order: `w` how light each point is, `was` where the step began.
    pub fn push(&self, was: &[V], x: &mut [V], w: &[f64], rub: f64) {
        for (i, _) in &self.met {
            let p = &self.pairs[*i as usize];
            if p.near { continue }
            let m = p.meet(x);
            if m.d >= self.apart || m.d < 1e-12 { continue }
            let k = p.first();
            let sign = |i: usize| if i < k { 1. } else { -1. };
            let all: f64 = (0..4).map(|i| m.g[i] * m.g[i] * w[p.v[i] as usize]).sum();
            if all < 1e-12 { continue }
            // Not all at once: layers that press on each other share it out over a few steps.
            let much = ((self.apart - m.d) * 0.5).min(self.apart * 0.25) / all;
            // What slides past is slowed by a share of the push.
            let slide = (0..4).fold([0.; 3], |s, i| { let v = p.v[i] as usize; add(s, mul(sub(x[v], was[v]), m.g[i] * sign(i))) });
            let slide = sub(slide, mul(m.n, dot(slide, m.n)));
            let l = len(slide);
            let by = add(mul(m.n, much), if l > 1e-12 { mul(slide, -(rub * much * all / l).min(1.) / all) } else { [0.; 3] });
            for i in 0..4 { let v = p.v[i] as usize; x[v] = add(x[v], mul(by, m.g[i] * sign(i) * w[v])) }
        }
    }

    /// Cuts the step from `was` to `x` back to where nothing touches. How many points it held back.
    pub fn stop(&mut self, was: &[V], x: &mut [V]) -> usize {
        let most = self.most();
        x.par_iter_mut().zip(was).with_min_len(MANY).for_each(|(x, was)| { let d = sub(*x, *was); let l = len(d); if l > most { *x = add(*was, mul(d, most / l)) } });
        let mut share = vec![1f64; x.len()];
        for (i, m) in &self.met {
            let p = &self.pairs[*i as usize];
            let k = p.first();
            // How far each point is from the plane at its own part's nearest place, away from the other: when the step begins and as asked.
            let near = |i: usize, x: &[V]| -> f64 {
                let from = if i < k { 0..k } else { k..4 };
                let c = from.fold([0.; 3], |s, j| add(s, mul(was[p.v[j] as usize], m.g[j])));
                dot(sub(x[p.v[i] as usize], c), m.n) * if i < k { 1. } else { -1. }
            };
            let to: [f64; 4] = std::array::from_fn(|i| near(i, x));
            let past = |r: std::ops::Range<usize>| r.map(|i| -to[i]).fold(0., f64::max);
            let (a, b) = (past(0..k), past(k..4));
            let room = m.d - m.d.min(LEAST);
            if a + b <= room { continue }
            for i in 0..4 {
                let may = room * if i < k { a } else { b } / (a + b);
                if -to[i] <= may { continue }
                let from = near(i, was).max(0.);
                let s = &mut share[p.v[i] as usize];
                *s = s.min(((from + may) / (from - to[i])).clamp(0., 1.));
            }
        }
        let mut n = 0;
        for ((x, was), s) in x.iter_mut().zip(was).zip(&share) { if *s < 1. { *x = add(*was, mul(sub(*x, *was), *s)); n += 1 } }
        // ---- how far each has gone, but for what all of it did
        let m = middle(x, was);
        let by: Vec<f64> = x.iter().zip(was).map(|(x, was)| len(sub(sub(*x, *was), m)) * 1.000_001).collect();
        self.soon.1 -= by.iter().fold(0., |a: f64, b| a.max(*b)) * 2.;
        self.went.iter_mut().zip(&by).for_each(|(w, b)| *w += b);
        self.face_went.iter_mut().zip(&self.tris).for_each(|(w, t)| *w += by[t[0] as usize].max(by[t[1] as usize]).max(by[t[2] as usize]));
        self.edge_went.iter_mut().zip(&self.edges).for_each(|(w, e)| *w += by[e[0] as usize].max(by[e[1] as usize]));
        n
    }

    /// Takes the cloth from `x` as far towards `to` as it goes without going through itself, in `times` steps at the most.
    pub fn go(&mut self, x: &mut Vec<V>, to: &[V], times: usize) {
        for _ in 0..times {
            self.start(x);
            let mut next = to.to_vec();
            self.stop(x, &mut next);
            let far = next.iter().zip(&*x).map(|(a, b)| { let d = sub(*a, *b); dot(d, d) }).fold(0., f64::max);
            let there = next == to;
            *x = next;
            if there || far < 1e-12 { break }
        }
    }

    pub fn edges(&self) -> &[[u32; 2]] { &self.edges }

    /// Smooths a cloth where it goes through itself, wider the longer it takes: what is folded over within a few threads lies flat
    /// again. How often it goes through itself then; if that is no less, it is left as it was.
    pub fn flat(&self, x: &mut Vec<V>, held: &[bool]) -> usize {
        let mut cuts = self.through(x);
        let (was, count) = (x.clone(), cuts.len());
        let mut wide = vec![0u8; x.len()];
        for turn in 0..60u8 {
            if cuts.is_empty() { return 0 }
            for c in &cuts { for v in self.edges[c.edge as usize].iter().chain(&self.tris[c.tri as usize]) { wide[*v as usize] = wide[*v as usize].max(2 + turn / 6) } }
            // As many threads round about as it says.
            let mut near = wide.clone();
            for _ in 0..near.iter().max().copied().unwrap_or(0) {
                let last = near.clone();
                for [a, b] in &self.edges { let (a, b) = (*a as usize, *b as usize); near[a] = near[a].max(last[b].saturating_sub(1)); near[b] = near[b].max(last[a].saturating_sub(1)) }
            }
            for _ in 0..3 {
                let (mut sum, mut n) = (vec![[0.; 3]; x.len()], vec![0.; x.len()]);
                for [a, b] in &self.edges { let (a, b) = (*a as usize, *b as usize); if near[a] > 0 || near[b] > 0 { sum[a] = add(sum[a], x[b]); sum[b] = add(sum[b], x[a]); n[a] += 1.; n[b] += 1. } }
                for v in 0..x.len() { if near[v] > 0 && n[v] > 0. && !held.get(v).is_some_and(|h| *h) && self.one[v] as usize == v { x[v] = add(mul(x[v], 0.5), mul(sum[v], 0.5 / n[v])) } }
                for v in 0..x.len() { let o = self.one[v] as usize; if o != v && near[v] > 0 { x[v] = x[o] } }
            }
            cuts = self.through(x);
        }
        if cuts.len() >= count { *x = was; return count }
        cuts.len()
    }

    /// Every edge that goes through a face.
    pub fn through(&self, x: &[V]) -> Vec<Through> {
        let same = |a: u32, b: u32| self.one[a as usize] == self.one[b as usize];
        self.near(x, 0., None, |s, t, out| {
            for (s, t) in [(s, t), (t, s)] {
                let f = self.tris[t];
                for e in self.edges_of[s] {
                    if e == NONE { continue }
                    let v = self.edges[e as usize];
                    if f.iter().any(|w| same(*w, v[0]) || same(*w, v[1])) { continue }
                    if let Some(s) = pierces(v.map(|v| x[v as usize]), f.map(|v| x[v as usize])) { out.push(Through { edge: e, tri: t as u32, s }) }
                }
            }
        })
    }
}

fn mean(x: &[V]) -> V { mul(x.iter().fold([0.; 3], |s, p| add(s, *p)), 1. / x.len().max(1) as f64) }

/// How all of it went, on the whole.
pub fn middle(x: &[V], was: &[V]) -> V { let n = x.len().max(1) as f64; mul(x.iter().zip(was).fold([0.; 3], |s, (a, b)| add(s, sub(*a, *b))), 1. / n) }

/// Where along it a line goes through a triangle.
pub fn pierces([p, q]: [V; 2], [a, b, c]: [V; 3]) -> Option<f64> {
    let n = cross(sub(b, a), sub(c, a));
    let (h, k) = (dot(sub(p, a), n), dot(sub(q, a), n));
    if h * k >= 0. { return None }
    let s = h / (h - k);
    let at = add(p, mul(sub(q, p), s));
    [(a, b), (b, c), (c, a)].iter().all(|(a, b)| dot(cross(sub(*b, *a), sub(at, *a)), n) >= 0.).then_some(s)
}

#[cfg(test)]
mod tests {
    use super::*;

    /// A square of so many cells a side, `z` high.
    fn square(n: usize, wide: f64, z: f64, from: u32) -> (Vec<V>, Vec<[u32; 3]>) {
        let at = (0..=n).flat_map(|j| (0..=n).map(move |i| [(i as f64 / n as f64 - 0.5) * wide, (j as f64 / n as f64 - 0.5) * wide, z])).collect();
        let id = |i: usize, j: usize| from + (j * (n + 1) + i) as u32;
        (at, (0..n).flat_map(|j| (0..n).flat_map(move |i| [[id(i, j), id(i + 1, j), id(i + 1, j + 1)], [id(i, j), id(i + 1, j + 1), id(i, j + 1)]])).collect())
    }

    #[test]
    fn two_lines_are_nearest_where_a_fine_search_finds_them() {
        let mut s = 7u32;
        let mut r = || { s = s.wrapping_mul(1_664_525).wrapping_add(1_013_904_223); (s >> 8) as f64 / (1u32 << 24) as f64 };
        for _ in 0..400 {
            let p: [V; 4] = std::array::from_fn(|_| [r(), r(), r()]);
            let far = |s: f64, t: f64| len(sub(add(p[0], mul(sub(p[1], p[0]), s)), add(p[2], mul(sub(p[3], p[2]), t))));
            let (s, t) = between(p[0], p[1], p[2], p[3]);
            let best = (0..=60).flat_map(|i| (0..=60).map(move |j| (i as f64 / 60., j as f64 / 60.))).map(|(s, t)| far(s, t)).fold(f64::MAX, f64::min);
            assert!(far(s, t) <= best + 1e-9, "{} against {best}", far(s, t));
        }
    }

    #[test]
    fn a_cloth_driven_through_another_stops_at_it_whichever_way_it_goes() {
        // The upper one's grid lies turned over the lower one's, so edges meet edges and not points faces.
        let (mut at, mut tris) = square(9, 0.1, 0., 0);
        let (upper, more) = square(7, 0.09, 0.004, at.len() as u32);
        let lower = at.len();
        at.extend(upper.iter().map(|p| { let (s, c) = 0.5f64.sin_cos(); [p[0] * c - p[1] * s, p[0] * s + p[1] * c, p[2]] }));
        tris.extend(more);
        let mut a = Apart::new(at.len(), &tris, &[], 0.003, 0.012);
        assert!(a.through(&at).is_empty());
        for way in [[0., 0., -0.05], [0.03, 0.01, -0.03], [-0.02, 0.05, -0.01]] {
            let to: Vec<V> = at.iter().enumerate().map(|(i, p)| if i < lower { *p } else { add(*p, way) }).collect();
            let mut x = at.clone();
            a.go(&mut x, &to, 200);
            let (top, under) = (x[lower..].iter().map(|p| p[2]).fold(f64::MAX, f64::min), x[..lower].iter().map(|p| p[2]).fold(f64::MIN, f64::max));
            // One that goes sideways too may hang down past the other's edge.
            assert!(a.through(&x).is_empty() && (way[0] != 0. || top > under), "{top} is under {under}");
        }
        // And one that is crumpled at random, over and over.
        let mut s = 3u32;
        let mut r = || { s = s.wrapping_mul(1_664_525).wrapping_add(1_013_904_223); (s >> 8) as f64 / (1u32 << 24) as f64 - 0.5 };
        let mut x = at.clone();
        for _ in 0..60 {
            let to: Vec<V> = x.iter().map(|p| [p[0] * 0.93 + r() * 0.006, p[1] * 0.93 + r() * 0.006, p[2] * 0.9 + r() * 0.006]).collect();
            a.go(&mut x, &to, 4);
            assert!(a.through(&x).is_empty());
        }
    }
}
