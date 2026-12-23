//! What a body is made of for its contacts: convex pieces (hulls, balls and capsules, which are
//! a point and a line with a round skin) and, for what never moves, a model's own triangles.

use super::m::*;
use rayon::prelude::*;

/// One flat side: its way out, how far along it, and its corners in turn.
#[derive(Debug, Clone)]
pub struct Side {
    pub n: V,
    pub d: f64,
    pub ring: Vec<u16>,
}

/// A convex piece: one point is a ball, two are a capsule, three a triangle, more a hull.
#[derive(Debug, Clone, Default)]
pub struct Convex {
    pub p: Vec<V>,
    pub sides: Vec<Side>,
    /// How thick its round skin is.
    pub r: f64,
    /// Its middle and how far it reaches from there, the skin counted.
    pub middle: V,
    pub reach: f64,
    /// For each corner those along its edges, and the sides that meet there; empty when there are few.
    near: Vec<Vec<u16>>,
    meets: Vec<Vec<u16>>,
    pub lo: V,
    pub hi: V,
}

/// More corners than this are searched along the edges.
const FEW: usize = 20;
/// Most corners one hull keeps.
const MOST: usize = 500;

impl Convex {
    fn measured(mut self) -> Convex {
        let (lo, hi) = bounds(self.p.iter().copied());
        self.middle = mul(add(lo, hi), 0.5);
        self.reach = self.p.iter().map(|q| len(sub(*q, self.middle))).fold(0., f64::max) + self.r;
        (self.lo, self.hi) = (lo.map(|x| x - self.r), hi.map(|x| x + self.r));
        self
    }

    pub fn ball(at: V, r: f64) -> Convex { Convex { p: vec![at], r, ..Default::default() }.measured() }

    pub fn capsule(a: V, b: V, r: f64) -> Convex {
        if len(sub(a, b)) < 1e-9 { return Convex::ball(a, r) }
        Convex { p: vec![a, b], r, ..Default::default() }.measured()
    }

    pub fn block(lo: V, hi: V) -> Convex {
        let p: Vec<V> = (0..8).map(|i| [if i & 1 > 0 { hi[0] } else { lo[0] }, if i & 2 > 0 { hi[1] } else { lo[1] }, if i & 4 > 0 { hi[2] } else { lo[2] }]).collect();
        const S: [([u16; 4], usize, f64); 6] = [([0, 4, 6, 2], 0, -1.), ([1, 3, 7, 5], 0, 1.), ([0, 1, 5, 4], 1, -1.), ([2, 6, 7, 3], 1, 1.), ([0, 2, 3, 1], 2, -1.), ([4, 5, 7, 6], 2, 1.)];
        let sides = S.iter().map(|(ring, k, s)| { let mut n = O; n[*k] = *s; Side { n, d: dot(n, p[ring[0] as usize]), ring: ring.to_vec() } }).collect();
        Convex { p, sides, ..Default::default() }.joined()
    }

    /// The hull of points. Flat ones become a slab a hair thick; none for no points.
    pub fn hull(points: &[V]) -> Option<Convex> {
        let points: Vec<V> = points.iter().copied().filter(|p| p.iter().all(|x| x.is_finite())).collect();
        let first = *points.first()?;
        let (lo, hi) = bounds(points.iter().copied());
        let size = len(sub(hi, lo));
        if size < 1e-9 { return Some(Convex::ball(first, 1e-4)) }
        // Near its middle, or what is far from the world's own loses its digits.
        let c = mul(add(lo, hi), 0.5);
        let mut near: Vec<[f32; 3]> = points.iter().map(|p| thin(sub(*p, c))).collect();
        near.sort_unstable_by(|a, b| a[0].total_cmp(&b[0]).then(a[1].total_cmp(&b[1])).then(a[2].total_cmp(&b[2])));
        near.dedup();
        let n = flat(&near.iter().map(|p| wide(*p)).collect::<Vec<_>>());
        let thick = n.map(|n| { let (a, b) = span(near.iter().map(|p| wide(*p)), n); b - a });
        if let (Some(n), true) = (n, thick.is_none_or(|t| t < size * 1e-3 && t < 1e-3)) {
            let h = 0.0005f64.max(size * 1e-5);
            near = near.iter().flat_map(|p| [thin(mad(wide(*p), n, h)), thin(mad(wide(*p), n, -h))]).collect();
        }
        let (mut p, mut t) = match crate::hull::sound_hull(&near) {
            Some(h) => h,
            // A line of points, or a sliver.
            None => {
                let far = |q: V| near.iter().map(|p| wide(*p)).max_by(|a, b| len(sub(*a, q)).total_cmp(&len(sub(*b, q)))).unwrap_or(O);
                let a = far(O);
                return Some(Convex::capsule(add(a, c), add(far(a), c), 0.0005));
            }
        };
        let mut apart = size * 0.004;
        let all = (p.len() > MOST).then(|| p.clone());
        while p.len() > MOST {
            let mut keep: Vec<[f32; 3]> = Vec::new();
            for q in &p { if keep.iter().all(|k| len(sub(wide(*k), wide(*q))) > apart) { keep.push(*q) } }
            let Some(h) = crate::hull::sound_hull(&keep) else { break };
            (p, t) = h;
            apart *= 1.3;
        }
        // Fewer corners are a smaller hull: grown by half of what it lost, it is neither in nor off.
        let grown = all.map_or(1., |all| {
            let lost = t.iter().map(|t| { let q = t.map(|v| wide(p[v as usize])); let n = unit(cross(sub(q[1], q[0]), sub(q[2], q[0]))); let d = dot(n, q[0]); (all.iter().map(|x| dot(n, wide(*x))).fold(d, f64::max) - d) / d.abs().max(size * 0.05) }).fold(0., f64::max);
            1. + (lost / 2.).min(0.05)
        });
        let p: Vec<V> = p.into_iter().map(|q| add(mul(wide(q), grown), c)).collect();
        let sides = merged(&p, &t, size);
        Some(Convex { p, sides, ..Default::default() }.joined())
    }

    pub fn triangle(t: [V; 3]) -> Convex {
        let n = unit(cross(sub(t[1], t[0]), sub(t[2], t[0])));
        let d = dot(n, t[0]);
        Convex { p: t.to_vec(), sides: vec![Side { n, d, ring: vec![0, 1, 2] }, Side { n: mul(n, -1.), d: -d, ring: vec![0, 2, 1] }], ..Default::default() }.measured()
    }

    fn joined(mut self) -> Convex {
        let n = self.p.len();
        let mut meets = vec![Vec::new(); n];
        for (i, s) in self.sides.iter().enumerate() { s.ring.iter().for_each(|v| meets[*v as usize].push(i as u16)) }
        if n > FEW {
            let mut near = vec![Vec::new(); n];
            for s in &self.sides {
                for (i, a) in s.ring.iter().enumerate() {
                    let b = s.ring[(i + 1) % s.ring.len()];
                    near[*a as usize].push(b);
                    near[b as usize].push(*a);
                }
            }
            near.iter_mut().for_each(|l: &mut Vec<u16>| { l.sort_unstable(); l.dedup() });
            // A corner on no side's ring lies on a flat side: another serves as well, and none leads from it.
            if near.iter().all(|l| l.len() >= 2) { self.near = near }
        }
        self.meets = meets;
        self.measured()
    }

    /// The corner farthest along `d`, looked for from `from`.
    #[inline]
    pub fn far(&self, d: V, from: usize) -> usize {
        if self.near.is_empty() {
            let (mut best, mut at) = (f64::MIN, 0);
            for (i, p) in self.p.iter().enumerate() {
                let x = dot(*p, d);
                if x > best { (best, at) = (x, i) }
            }
            return at;
        }
        let mut at = from.min(self.p.len() - 1);
        let mut best = dot(self.p[at], d);
        loop {
            let was = at;
            for &j in &self.near[was] {
                let x = dot(self.p[j as usize], d);
                if x > best { (best, at) = (x, j as usize) }
            }
            if at == was { return at }
        }
    }

    /// The side that looks along `d` most.
    pub fn side(&self, d: V) -> Option<&Side> {
        let of = |i: &Side| dot(i.n, d);
        if self.sides.len() > 24 {
            let at = self.far(d, 0);
            // Those at the farthest corner, and those of the corners next to it for one that lies along `d`.
            let one = self.meets[at].iter().map(|s| &self.sides[*s as usize]).max_by(|a, b| of(a).total_cmp(&of(b)));
            if one.is_some_and(|s| of(s) > 0.8) { return one }
        }
        self.sides.iter().max_by(|a, b| of(a).total_cmp(&of(b)))
    }

    /// The same piece moved and turned.
    pub fn moved(&self, by: &Pose) -> Convex {
        let m = mat(by.q);
        let put = |p: V| add(on(&m, p), by.x);
        let mut c = self.clone();
        c.p.iter_mut().for_each(|p| *p = put(*p));
        c.sides.iter_mut().for_each(|s| { s.n = on(&m, s.n); s.d = dot(s.n, c.p[s.ring[0] as usize]) });
        c.measured()
    }

    pub fn volume(&self) -> f64 {
        match self.p.len() {
            1 => 4. / 3. * std::f64::consts::PI * self.r.powi(3),
            2 => std::f64::consts::PI * self.r * self.r * (4. / 3. * self.r + len(sub(self.p[0], self.p[1]))),
            _ => self.fans().map(|[a, b, c]| dot(sub(a, self.middle), cross(sub(b, self.middle), sub(c, self.middle)))).sum::<f64>() / 6.,
        }
    }

    /// Its surface as triangles; none for a ball or a capsule.
    pub fn fans(&self) -> impl Iterator<Item = [V; 3]> + '_ {
        self.sides.iter().flat_map(move |s| (1..s.ring.len().max(1) - 1).map(move |i| [s.ring[0], s.ring[i], s.ring[i + 1]].map(|v| self.p[v as usize])))
    }

    /// Whether a point is in it, `by` or more under its surface.
    pub fn holds(&self, p: V, by: f64) -> bool {
        match self.p.len() {
            1 => len(sub(p, self.p[0])) <= self.r - by,
            2 => len(sub(p, on_line(p, self.p[0], self.p[1]))) <= self.r - by,
            _ => self.sides.iter().all(|s| dot(s.n, p) - s.d <= self.r - by),
        }
    }

    /// How much of it is under `z` in a world it stands in so, and the middle of that.
    pub fn under(&self, m: &M, x: V, z: f64) -> (f64, V) {
        let c = add(on(m, self.middle), x);
        if c[2] - self.reach >= z { return (0., c) }
        if self.p.len() < 3 {
            // A ball's cap; a capsule as the balls along it.
            let whole = self.volume();
            let mut sum = (0., O);
            for k in 0..8 {
                let q = add(on(m, lerp(self.p[0], *self.p.last().unwrap_or(&O), if self.p.len() == 1 { 0. } else { (k as f64 + 0.5) / 8. })), x);
                let h = ((z - q[2] + self.r) / (2. * self.r)).clamp(0., 1.);
                let v = h * h * (3. - 2. * h) * whole / 8.;
                sum.0 += v;
                sum.1 = mad(sum.1, [q[0], q[1], q[2].min(z) - (1. - h) * self.r * 0.4], v);
            }
            return if sum.0 > 0. { (sum.0, mul(sum.1, 1. / sum.0)) } else { (0., c) };
        }
        // Tetrahedra to a point on the water, so its own cut face counts for nothing.
        let o = [c[0], c[1], z];
        let (mut v, mut at) = (0., O);
        let mut take = |t: [V; 3]| {
            let k = dot(sub(t[0], o), cross(sub(t[1], o), sub(t[2], o))) / 6.;
            v += k;
            at = mad(at, add(add(add(t[0], t[1]), t[2]), o), k / 4.);
        };
        for t in self.fans() {
            let t = t.map(|p| add(on(m, p), x));
            let low: Vec<usize> = (0..3).filter(|i| t[*i][2] <= z).collect();
            let cut = |a: V, b: V| lerp(a, b, ((z - a[2]) / (b[2] - a[2])).clamp(0., 1.));
            match low.len() {
                3 => take(t),
                1 => { let i = low[0]; let (a, b, c) = (t[i], t[(i + 1) % 3], t[(i + 2) % 3]); take([a, cut(a, b), cut(a, c)]) }
                2 => {
                    let i = (0..3).find(|i| !low.contains(i)).unwrap_or(0);
                    let (a, b, c) = (t[i], t[(i + 1) % 3], t[(i + 2) % 3]);
                    let (ab, ac) = (cut(a, b), cut(a, c));
                    take([ab, b, c]);
                    take([ab, c, ac]);
                }
                _ => {}
            }
        }
        if v > 1e-15 { (v, mul(at, 1. / v)) } else { (0., c) }
    }
}

pub fn on_line(p: V, a: V, b: V) -> V {
    let d = sub(b, a);
    lerp(a, b, (dot(sub(p, a), d) / dot(d, d).max(1e-300)).clamp(0., 1.))
}

pub fn bounds(p: impl Iterator<Item = V>) -> (V, V) {
    p.fold(([f64::MAX; 3], [f64::MIN; 3]), |(l, h), q| (std::array::from_fn(|k| l[k].min(q[k])), std::array::from_fn(|k| h[k].max(q[k]))))
}

fn span(p: impl Iterator<Item = V>, n: V) -> (f64, f64) {
    p.fold((f64::MAX, f64::MIN), |(a, b), q| { let x = dot(q, n); (a.min(x), b.max(x)) })
}

/// The way out of the plane points lie in, or nearly.
fn flat(p: &[V]) -> Option<V> {
    let a = *p.first()?;
    let b = *p.iter().max_by(|x, y| len(sub(**x, a)).total_cmp(&len(sub(**y, a))))?;
    let c = *p.iter().max_by(|x, y| len(cross(sub(**x, a), sub(b, a))).total_cmp(&len(cross(sub(**y, a), sub(b, a)))))?;
    let n = cross(sub(b, a), sub(c, a));
    (len(n) > 1e-12).then(|| unit(n))
}

/// A hull's triangles that lie in one plane made one side.
fn merged(p: &[V], t: &[[u32; 3]], size: f64) -> Vec<Side> {
    let plane = |t: &[u32; 3]| {
        let q = t.map(|v| p[v as usize]);
        let n = cross(sub(q[1], q[0]), sub(q[2], q[0]));
        (unit(n), len(n) / 2.)
    };
    let planes: Vec<(V, f64)> = t.iter().map(plane).collect();
    let mut over = std::collections::HashMap::new();
    for (i, t) in t.iter().enumerate() { (0..3).for_each(|k| { over.insert((t[k], t[(k + 1) % 3]), i); }) }
    // Largest first, each taking its flat neighbours.
    let mut order: Vec<usize> = (0..t.len()).collect();
    order.sort_by(|a, b| planes[*b].1.total_cmp(&planes[*a].1).then(a.cmp(b)));
    let mut of = vec![usize::MAX; t.len()];
    let mut out = Vec::new();
    let off = size * 2e-5;
    for s in order {
        if of[s] != usize::MAX { continue }
        let (n, _) = planes[s];
        let d = dot(n, p[t[s][0] as usize]);
        let id = out.len();
        let mut stack = vec![s];
        of[s] = id;
        let mut all = Vec::new();
        while let Some(i) = stack.pop() {
            all.push(i);
            for k in 0..3 {
                let Some(&j) = over.get(&(t[i][(k + 1) % 3], t[i][k])) else { continue };
                if of[j] == usize::MAX && t[j].iter().all(|v| (dot(n, p[*v as usize]) - d).abs() < off) && (planes[j].1 < size * size * 1e-9 || dot(planes[j].0, n) > 0.999) {
                    of[j] = id;
                    stack.push(j);
                }
            }
        }
        // Round its edge, from corner to corner.
        let mut next: std::collections::BTreeMap<u32, u32> = Default::default();
        for i in &all {
            for k in 0..3 {
                let e = (t[*i][k], t[*i][(k + 1) % 3]);
                if over.get(&(e.1, e.0)).is_none_or(|j| of[*j] != id) { next.insert(e.0, e.1); }
            }
        }
        let mut ring = Vec::new();
        if let Some((&first, _)) = next.iter().next() {
            let mut at = first;
            while let Some(b) = next.remove(&at) {
                ring.push(at as u16);
                at = b;
                if at == first { break }
            }
        }
        if ring.len() < 3 { ring = t[s].map(|v| v as u16).to_vec() }
        out.push(Side { n, d, ring });
    }
    out
}

// --------------------------------------------------------------------- a model as convex pieces

/// Most pieces one asset becomes.
const PIECES: usize = 40;

type Tri = [V; 3];

/// Rough hull volume from the points farthest in a fixed set of ways: what a cut is judged by.
fn rough(t: &[Tri]) -> f64 {
    if t.is_empty() { return 0. }
    let mut far = [(f64::MIN, O); 26];
    let mut n = 0;
    for i in 0..27 {
        if i == 13 { continue }
        let d = unit([(i % 3) as f64 - 1., (i / 3 % 3) as f64 - 1., (i / 9) as f64 - 1.]);
        for p in t.iter().flatten() {
            let x = dot(*p, d);
            if x > far[n].0 { far[n] = (x, *p) }
        }
        n += 1;
    }
    let c = far[0].1;
    crate::hull::convex_hull(&far.map(|f| thin(sub(f.1, c)))).map_or(0., |(p, t)| t.iter().map(|t| { let q = t.map(|v| wide(p[v as usize])); dot(q[0], cross(q[1], q[2])) }).sum::<f64>() / 6.)
}

fn cut(t: &[Tri], k: usize, x: f64) -> [Vec<Tri>; 2] {
    let mut out = [Vec::new(), Vec::new()];
    for q in t {
        let (a, b) = q.iter().fold((f64::MAX, f64::MIN), |(a, b), p| (a.min(p[k]), b.max(p[k])));
        if b <= x { out[0].push(*q); continue }
        if a >= x { out[1].push(*q); continue }
        for (side, keep) in out.iter_mut().zip([-1f64, 1.]) {
            let mut poly: Vec<V> = Vec::with_capacity(4);
            for i in 0..3 {
                let (p, r) = (q[i], q[(i + 1) % 3]);
                let (dp, dr) = ((p[k] - x) * keep, (r[k] - x) * keep);
                if dp >= 0. { poly.push(p) }
                if dp * dr < 0. { let mut c = lerp(p, r, dp / (dp - dr)); c[k] = x; poly.push(c) }
            }
            (1..poly.len().max(1) - 1).for_each(|i| side.push([poly[0], poly[i], poly[i + 1]]));
        }
    }
    out
}

/// Where a cut may do some good: through the corners most of it has, and evenly between.
fn places(t: &[Tri], k: usize) -> Vec<f64> {
    let (lo, hi) = t.iter().flatten().fold((f64::MAX, f64::MIN), |(a, b), p| (a.min(p[k]), b.max(p[k])));
    let long = hi - lo;
    if long < 1e-6 { return Vec::new() }
    let mut count: std::collections::BTreeMap<i64, (u32, f64)> = Default::default();
    for p in t.iter().flatten() {
        let e = count.entry(((p[k] - lo) / long * 400.).round() as i64).or_insert((0, p[k]));
        e.0 += 1;
    }
    let mut at: Vec<(u32, f64)> = count.into_values().filter(|(_, x)| *x > lo + long * 0.02 && *x < hi - long * 0.02).collect();
    at.sort_by(|a, b| b.0.cmp(&a.0).then(a.1.total_cmp(&b.1)));
    at.truncate(6);
    at.into_iter().map(|a| a.1).chain((1..6).map(|i| lo + long * i as f64 / 6.)).collect()
}

/// The best cut of a piece: how much hull it does away with, and its halves.
fn best(t: &[Tri], own: f64) -> Option<(f64, [Vec<Tri>; 2])> {
    let ways: Vec<(usize, f64)> = (0..3).flat_map(|k| places(t, k).into_iter().map(move |x| (k, x))).collect();
    let gains: Vec<f64> = ways.par_iter().map(|(k, x)| { let [a, b] = cut(t, *k, *x); own - rough(&a) - rough(&b) }).collect();
    let i = (0..ways.len()).max_by(|a, b| gains[*a].total_cmp(&gains[*b]).then(b.cmp(a)))?;
    (gains[i] > 0.).then(|| (gains[i], cut(t, ways[i].0, ways[i].1)))
}

/// Triangles as convex pieces: each joined lump its own hull where it is nearly convex, cut where
/// it is not; what is small sits in the hull of what it sits on. `most`: pieces at most.
pub fn pieces(lumps: Vec<Vec<Tri>>, most: usize) -> Vec<Convex> {
    let most = most.clamp(1, PIECES);
    let (lo, hi) = bounds(lumps.iter().flatten().flatten().copied());
    let size = len(sub(hi, lo));
    if !size.is_finite() || size <= 0. { return Vec::new() }
    let mut own: Vec<(f64, V, V, Vec<Tri>)> = lumps.into_iter().filter(|t| !t.is_empty()).map(|t| { let (a, b) = bounds(t.iter().flatten().copied()); (len(sub(b, a)), a, b, t) }).collect();
    own.sort_by(|a, b| b.0.total_cmp(&a.0));
    // A rivet, a knob, a carved leaf: in the hull of the smallest larger lump it touches.
    let mut big: Vec<(f64, V, V, Vec<Tri>)> = Vec::new();
    let many = own.len() > most;
    for l in own {
        let small = l.0 < size * if many { 0.25 } else { 0.06 };
        let host = big.iter().enumerate().filter(|(_, b)| l.0 < b.0 * 0.35 && (0..3).all(|k| l.1[k] < b.2[k] + size * 0.004 && l.2[k] > b.1[k] - size * 0.004)).min_by(|a, b| a.1.0.total_cmp(&b.1.0)).map(|b| b.0);
        match host.filter(|_| small) { Some(h) => big[h].3.extend(l.3), None => big.push(l) }
    }
    // Still too many: the least of them each go with the nearest.
    while big.len() > most {
        let l = big.pop().expect("more than one");
        let c = mul(add(l.1, l.2), 0.5);
        let near = (0..big.len()).min_by(|a, b| { let d = |i: usize| len(sub(c, mul(add(big[i].1, big[i].2), 0.5))); d(*a).total_cmp(&d(*b)) }).unwrap_or(0);
        big[near].3.extend(l.3);
        (big[near].1, big[near].2) = bounds(big[near].3.iter().flatten().copied());
    }
    let mut left: Vec<(f64, Vec<Tri>, bool)> = big.into_iter().map(|l| (rough(&l.3), l.3, false)).collect();
    let all: f64 = left.iter().map(|l| l.0).sum();
    // A closed lump that fills its hull is done; the rest are cut, the most hollow first.
    for l in &mut left {
        let inside = l.1.iter().map(|[a, b, c]| dot(*a, cross(*b, *c))).sum::<f64>() / 6.;
        l.2 = l.0 <= 1e-12 || inside >= 0.955 * l.0 && inside <= 1.1 * l.0;
    }
    let mut cuts: Vec<Option<(f64, [Vec<Tri>; 2])>> = left.iter().map(|l| if l.2 { None } else { best(&l.1, l.0) }).collect();
    while left.len() < most {
        let Some(i) = (0..left.len()).filter(|i| cuts[*i].is_some()).max_by(|a, b| { let g = |i: usize| cuts[i].as_ref().map_or(0., |c| c.0); g(*a).total_cmp(&g(*b)).then(b.cmp(a)) }) else { break };
        let (gain, halves) = cuts[i].take().expect("some");
        if gain < all * 0.004 || gain < left[i].0 * 0.02 { continue }
        let [a, b] = halves;
        for (n, t) in [a, b].into_iter().enumerate() {
            let v = rough(&t);
            let c = best(&t, v);
            if n == 0 { left[i] = (v, t, false); cuts[i] = c } else { left.push((v, t, false)); cuts.push(c) }
        }
    }
    let mut out: Vec<Convex> = left.par_iter().filter_map(|(_, t, _)| Convex::hull(&t.iter().flatten().copied().collect::<Vec<_>>())).collect();
    // One wholly in another meets nothing.
    let gone: Vec<bool> = (0..out.len()).map(|i| (0..out.len()).any(|j| j != i && (out[j].volume(), j) > (out[i].volume(), i) && out[j].p.len() > 2 && out[i].p.iter().all(|p| out[j].holds(*p, 0.)))).collect();
    let mut i = 0;
    out.retain(|_| { i += 1; !gone[i - 1] });
    out
}

/// A mesh's joined lumps, those of one part apart from another's.
pub fn lumps(tris: &[[u32; 3]], part: Option<&[u32]>, p: &[[f32; 3]]) -> Vec<Vec<usize>> {
    // Points at one place are one, whatever the mesh calls them.
    let mut at: std::collections::HashMap<[u32; 4], u32> = Default::default();
    let id: Vec<[u32; 3]> = tris.iter().enumerate().map(|(i, t)| t.map(|v| { let q = p[v as usize].map(|x| ((x * 1e5).round() as i32) as u32); let n = at.len() as u32; *at.entry([q[0], q[1], q[2], part.map_or(0, |p| p[i])]).or_insert(n) })).collect();
    let mut up: Vec<u32> = (0..at.len() as u32).collect();
    fn root(up: &mut [u32], mut i: u32) -> u32 {
        while up[i as usize] != i { up[i as usize] = up[up[i as usize] as usize]; i = up[i as usize] }
        i
    }
    for t in &id {
        for k in 1..3 {
            let (a, b) = (root(&mut up, t[0]), root(&mut up, t[k]));
            if a != b { up[a.max(b) as usize] = a.min(b) }
        }
    }
    let mut which: std::collections::HashMap<u32, usize> = Default::default();
    let mut out: Vec<Vec<usize>> = Vec::new();
    for (i, t) in id.iter().enumerate() {
        let r = root(&mut up, t[0]);
        let n = *which.entry(r).or_insert_with(|| { out.push(Vec::new()); out.len() - 1 });
        out[n].push(i);
    }
    out
}

// ------------------------------------------------------------------------- triangles that stay

/// A model's own triangles, for what never moves: met from outside only, and never at an edge that
/// is flat or folds inward.
#[derive(Debug, Default)]
pub struct Ground {
    pub tris: Vec<Convex>,
    /// Over each edge the way out of the triangle there, where it bends outward.
    over: Vec<[Option<V>; 3]>,
    nodes: Vec<Node>,
    order: Vec<u32>,
    pub lo: V,
    pub hi: V,
}

#[derive(Debug, Clone, Copy)]
struct Node { lo: V, hi: V, from: u32, count: u32 }

impl Ground {
    pub fn new(t: &[Tri]) -> Ground {
        let t: Vec<Tri> = t.iter().copied().filter(|t| t.iter().flatten().all(|x| x.is_finite()) && len(cross(sub(t[1], t[0]), sub(t[2], t[0]))) > 1e-14).collect();
        if t.is_empty() { return Ground::default() }
        let key = |p: V| p.map(|x| (x * 1e5).round() as i64);
        let mut edges: std::collections::HashMap<([i64; 3], [i64; 3]), usize> = Default::default();
        for (i, q) in t.iter().enumerate() { (0..3).for_each(|k| { edges.insert((key(q[k]), key(q[(k + 1) % 3])), i); }) }
        let tris: Vec<Convex> = t.par_iter().map(|t| Convex::triangle(*t)).collect();
        let over = t.iter().enumerate().map(|(i, q)| std::array::from_fn(|k| {
            let (a, b) = (q[k], q[(k + 1) % 3]);
            let n = tris[i].sides[0].n;
            let Some(&j) = edges.get(&(key(b), key(a))) else {
                // An open edge may be met from anywhere round it.
                return Some(unit(cross(sub(b, a), n)));
            };
            let o = tris[j].sides[0].n;
            // The other triangle lies under this one's plane: the edge sticks out.
            (dot(cross(n, o), sub(b, a)) > 1e-3 * len(sub(b, a))).then_some(o)
        })).collect();
        let mut g = Ground { over, order: (0..t.len() as u32).collect(), ..Default::default() };
        let c: Vec<V> = t.iter().map(|t| mul(add(add(t[0], t[1]), t[2]), 1. / 3.)).collect();
        g.tris = tris;
        g.split(0, t.len(), &c);
        (g.lo, g.hi) = (g.nodes[0].lo, g.nodes[0].hi);
        g
    }

    fn split(&mut self, from: usize, to: usize, c: &[V]) -> usize {
        let (lo, hi) = self.order[from..to].iter().fold(([f64::MAX; 3], [f64::MIN; 3]), |(l, h), i| { let t = &self.tris[*i as usize]; (std::array::from_fn(|k| l[k].min(t.lo[k])), std::array::from_fn(|k| h[k].max(t.hi[k]))) });
        let at = self.nodes.len();
        self.nodes.push(Node { lo, hi, from: from as u32, count: (to - from) as u32 });
        if to - from <= 4 { return at }
        let k = (0..3).max_by(|a, b| (hi[*a] - lo[*a]).total_cmp(&(hi[*b] - lo[*b]))).unwrap_or(0);
        self.order[from..to].sort_by(|a, b| c[*a as usize][k].total_cmp(&c[*b as usize][k]).then(a.cmp(b)));
        let mid = (from + to) / 2;
        self.split(from, mid, c);
        let right = self.split(mid, to, c);
        // The left half follows its parent; where the right one is, is kept in its place.
        self.nodes[at].from = right as u32;
        self.nodes[at].count = 0;
        at
    }

    /// The triangles whose box meets another.
    pub fn near(&self, lo: V, hi: V, mut f: impl FnMut(usize)) {
        if self.nodes.is_empty() { return }
        let mut stack = vec![0usize];
        while let Some(i) = stack.pop() {
            let n = &self.nodes[i];
            if (0..3).any(|k| n.lo[k] > hi[k] || n.hi[k] < lo[k]) { continue }
            if n.count > 0 {
                for t in &self.order[n.from as usize..(n.from + n.count) as usize] {
                    let c = &self.tris[*t as usize];
                    if (0..3).all(|k| c.lo[k] <= hi[k] && c.hi[k] >= lo[k]) { f(*t as usize) }
                }
            } else {
                stack.push(n.from as usize);
                stack.push(i + 1);
            }
        }
    }

    /// Whether triangle `t` is truly met at `at` along `n` (out of it): not at an edge its
    /// neighbour covers.
    pub fn meets(&self, t: usize, at: V, n: V) -> bool {
        let c = &self.tris[t];
        let own = c.sides[0].n;
        let d = dot(n, own);
        if d > 0.9995 { return true }
        if d < -0.05 { return false }
        let size = c.reach * 1e-3 + 1e-6;
        // The edge it is at, or both of a corner's.
        (0..3).filter(|k| { let (a, b) = (c.p[*k], c.p[(*k + 1) % 3]); len(sub(at, on_line(at, a, b))) < size }).any(|k| {
            let Some(o) = self.over[t][k] else { return false };
            let along = unit(sub(c.p[(k + 1) % 3], c.p[k]));
            // Between the two ways out, seen along the edge.
            let flat = |v: V| unit(sub(v, mul(along, dot(v, along))));
            let (n, own, o) = (flat(n), flat(own), flat(o));
            dot(cross(own, n), along) >= -0.02 && dot(cross(n, o), along) >= -0.02
        })
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    fn soup(c: &Convex) -> Vec<Tri> { c.fans().collect() }

    #[test]
    fn a_hull_has_flat_sides_and_its_own_volume() {
        let b = Convex::block([-1., -0.5, 0.], [1., 0.5, 3.]);
        assert!((b.volume() - 6.).abs() < 1e-9);
        let h = Convex::hull(&b.p).unwrap();
        assert_eq!((h.p.len(), h.sides.len()), (8, 6), "{h:?}");
        assert!((h.volume() - 6.).abs() < 1e-5);
        assert!(h.sides.iter().all(|s| s.ring.len() == 4));
        for (n, p) in [(1usize, vec![O]), (2, vec![O, [1., 0., 0.], [0.5, 0., 0.]]), (8, vec![O, [1., 0., 0.], [1., 1., 0.], [0., 1., 0.]])] {
            assert_eq!(Convex::hull(&p).unwrap().p.len(), n);
        }
        assert!(Convex::hull(&[]).is_none() && Convex::hull(&[[f64::NAN; 3]]).is_none());
        let (v, at) = b.under(&ONE, O, 1.);
        assert!((v - 2.).abs() < 1e-9 && len(sub(at, [0., 0., 0.5])) < 1e-9, "{v} {at:?}");
    }

    #[test]
    fn a_round_hull_finds_its_farthest_corner_along_its_edges() {
        let mut d = Dice(1);
        let p: Vec<V> = (0..200).map(|_| turn(d.turn(), [0., 0., 1.])).collect();
        let h = Convex::hull(&p).unwrap();
        assert!(!h.near.is_empty());
        for _ in 0..500 {
            let w = turn(d.turn(), [0., 0., 1.]);
            let far = h.p.iter().map(|p| dot(*p, w)).fold(f64::MIN, f64::max);
            assert!((dot(h.p[h.far(w, 3)], w) - far).abs() < 1e-12);
        }
    }

    #[test]
    fn a_table_is_cut_where_its_legs_meet_its_top() {
        let mut t = soup(&Convex::block([-0.6, -0.4, 0.7], [0.6, 0.4, 0.75]));
        for (x, y) in [(-0.55, -0.35), (0.5, -0.35), (-0.55, 0.3), (0.5, 0.3)] { t.extend(soup(&Convex::block([x, y, 0.], [x + 0.05, y + 0.05, 0.7]))) }
        // As one lump, as a solid made of all five would be.
        let p = pieces(vec![t], 24);
        let v: f64 = p.iter().map(Convex::volume).sum();
        assert!(p.len() >= 5 && v < 0.062, "{} pieces, {v} m3 where 0.055 is", p.len());
    }
}
