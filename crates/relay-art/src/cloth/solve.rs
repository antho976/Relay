//! The cloth solver: points joined by lengths and bends, moved in very small steps with one pass
//! over the constraints each (XPBD, "Small Steps in Physics Simulation", Macklin 2019). Stiffness
//! is in real units, so a fabric is its weight and how it bends and stretches. Bending is the
//! quadratic energy of Bergou 2006, the same whatever the mesh. Everything runs in one order, so
//! the same cloth always falls the same way.

use super::hit::{Near, Wall};
use rayon::prelude::*;

pub type V = [f64; 3];

#[inline(always)]
pub fn add(a: V, b: V) -> V {
    [a[0] + b[0], a[1] + b[1], a[2] + b[2]]
}
#[inline(always)]
pub fn sub(a: V, b: V) -> V {
    [a[0] - b[0], a[1] - b[1], a[2] - b[2]]
}
#[inline(always)]
pub fn mul(a: V, k: f64) -> V {
    [a[0] * k, a[1] * k, a[2] * k]
}
#[inline(always)]
pub fn dot(a: V, b: V) -> f64 {
    a[0] * b[0] + a[1] * b[1] + a[2] * b[2]
}
#[inline(always)]
pub fn cross(a: V, b: V) -> V {
    [a[1] * b[2] - a[2] * b[1], a[2] * b[0] - a[0] * b[2], a[0] * b[1] - a[1] * b[0]]
}
#[inline(always)]
pub fn len(a: V) -> f64 {
    dot(a, a).sqrt()
}
pub fn unit(a: V) -> V {
    let l = len(a);
    if l > 1e-15 { mul(a, 1. / l) } else { [0.; 3] }
}
pub fn wide(a: [f32; 3]) -> V {
    a.map(f64::from)
}
pub fn narrow(a: V) -> [f32; 3] {
    a.map(|x| x as f32)
}

/// Two points a length apart; `k` in newtons a metre.
#[derive(Clone, Copy)]
pub struct Tie {
    pub v: [u32; 2],
    pub rest: f64,
    pub k: f64,
}

/// Two triangles across an edge: the four points and their weights in how far it is bent.
#[derive(Clone, Copy)]
pub struct Bend {
    pub v: [u32; 4],
    pub w: [f64; 4],
    pub k: f64,
}

/// What there is before it moves.
#[derive(Default)]
pub struct Body {
    pub at: Vec<V>,
    pub tris: Vec<[u32; 3]>,
    pub ties: Vec<Tie>,
    pub bends: Vec<Bend>,
    pub mass: Vec<f64>,
    /// Points that stay where they are.
    pub held: Vec<bool>,
    /// Points sewn to each other: drawn together, then kept so.
    pub seams: Vec<[u32; 2]>,
    /// The air a closed one is blown up to, in cubic metres.
    pub air: Option<f64>,
    /// A point, a held one, and how far apart they may be: what hangs does not stretch, however
    /// long it is, without the many steps it takes a pull to get from one end to the other.
    pub tethers: Vec<(u32, u32, f64)>,
    /// Which way each point falls, of length 1; all of them down when empty.
    pub pull: Vec<V>,
    /// The length between points, about.
    pub step: f64,
}

pub struct Rules<'a> {
    pub walls: &'a [Wall],
    pub floor: Option<f64>,
    /// How near the middle of the cloth comes to what it lies on.
    pub gap: f64,
    /// The same between its points, less: over a round edge the way between two is a short cut.
    pub least: f64,
    /// How near two layers of it come; 0 lets it go through itself.
    pub apart: f64,
    pub friction: f64,
    pub gravity: f64,
    pub wind: V,
    /// How soon air stops it, a second.
    pub air: f64,
    /// The longest it may take, in the cloth's seconds.
    pub time: f64,
    /// Where in that it starts: past 0 for one that has already fallen, laid out as it lay.
    pub from: f64,
    /// Steps a second.
    pub rate: f64,
    /// How many times faster than what lies still it may move and be let be: 1, more for a quick look.
    pub easy: f64,
}

#[derive(Debug, Clone, Default)]
pub struct Fell {
    pub seconds: f64,
    pub steps: usize,
    /// How fast it still moves at the end, metres a second: the mean, and the fastest hundredth.
    pub speed: [f64; 2],
}

/// A point and a triangle of the cloth near each other, and the side the point is on.
#[derive(Clone, Copy, PartialEq)]
struct Pair {
    v: u32,
    t: u32,
    side: f32,
    /// How far the two will have gone together, each counted from the start, before they can touch:
    /// until then they are not looked at. 0: at once.
    safe: f32,
}

/// The nearest point of a triangle as weights of its corners.
#[inline]
pub fn weights(p: V, a: V, b: V, c: V) -> [f64; 3] {
    let (ab, ac, ap) = (sub(b, a), sub(c, a), sub(p, a));
    let (d1, d2) = (dot(ab, ap), dot(ac, ap));
    if d1 <= 0. && d2 <= 0. {
        return [1., 0., 0.];
    }
    let bp = sub(p, b);
    let (d3, d4) = (dot(ab, bp), dot(ac, bp));
    if d3 >= 0. && d4 <= d3 {
        return [0., 1., 0.];
    }
    let vc = d1 * d4 - d3 * d2;
    if vc <= 0. && d1 >= 0. && d3 <= 0. {
        let v = d1 / (d1 - d3);
        return [1. - v, v, 0.];
    }
    let cp = sub(p, c);
    let (d5, d6) = (dot(ab, cp), dot(ac, cp));
    if d6 >= 0. && d5 <= d6 {
        return [0., 0., 1.];
    }
    let vb = d5 * d2 - d1 * d6;
    if vb <= 0. && d2 >= 0. && d6 <= 0. {
        let w = d2 / (d2 - d6);
        return [1. - w, 0., w];
    }
    let va = d3 * d6 - d5 * d4;
    if va <= 0. && d4 - d3 >= 0. && d5 - d6 >= 0. {
        let w = (d4 - d3) / ((d4 - d3) + (d5 - d6));
        return [0., 1. - w, w];
    }
    let k = 1. / (va + vb + vc);
    let (v, w) = (vb * k, vc * k);
    [1. - v - w, v, w]
}

/// Which points and triangles may meet, kept up as they move: only what is near something that
/// moved is looked at again.
struct Close {
    reach: f64,
    cell: f64,
    /// How far a point may move before it is looked at again.
    most: f64,
    /// Where each point was when it last was.
    at: Vec<V>,
    /// The points next to each triangle in the cloth, one triangle's after another's, and where each
    /// begins: bending keeps those apart.
    round: Vec<u32>,
    round_at: Vec<u32>,
    /// By triangle, then by point.
    pairs: Vec<Pair>,
    from: Vec<u32>,
}

impl Close {
    fn new(n: usize, tris: &[[u32; 3]], apart: f64, step: f64) -> Close {
        let mut near: Vec<Vec<u32>> = vec![Vec::new(); n];
        for t in tris {
            for k in 0..3 {
                near[t[k] as usize].extend([t[(k + 1) % 3], t[(k + 2) % 3]]);
            }
        }
        let (mut round, mut round_at, mut r) = (Vec::with_capacity(tris.len() * 12), vec![0u32], Vec::new());
        for t in tris {
            r.clear();
            t.iter().for_each(|v| r.extend_from_slice(&near[*v as usize]));
            r.sort_unstable();
            r.dedup();
            round.extend_from_slice(&r);
            round_at.push(round.len() as u32);
        }
        // A pair is found at `reach`; it and the triangle may each have moved twice `most` since.
        Close { reach: apart + step * 0.8, cell: (step * 3.4 + apart) / 2., most: step * 0.2, at: Vec::new(), round, round_at, pairs: Vec::new(), from: vec![0; tris.len() + 1] }
    }

    fn keep_up(&mut self, at: &[V], tris: &[[u32; 3]]) {
        let first = self.at.is_empty();
        if !first && at.iter().zip(&self.at).all(|(a, b)| { let d = sub(*a, *b); dot(d, d) <= self.most * self.most }) {
            return;
        }
        // Those that soon will have too, so it is not done again at the next step.
        let moved: Vec<bool> = (0..at.len()).map(|v| first || { let d = sub(at[v], self.at[v]); dot(d, d) > self.most * self.most * 0.16 }).collect();
        if first {
            self.at = at.to_vec();
        }
        let (n, reach) = (at.len(), self.reach);
        // Counted from below everything, so cutting the fraction off rounds one way.
        let (lo, hi) = at.iter().fold(([f64::MAX; 3], [f64::MIN; 3]), |(l, h), p| (std::array::from_fn(|k| l[k].min(p[k])), std::array::from_fn(|k| h[k].max(p[k]))));
        // Cells side by side, no more of them than some for each point however far apart the points are.
        let cell = self.cell.max(((0..3).map(|k| hi[k] - lo[k] + self.cell).product::<f64>() / (n as f64 * 24. + 4096.)).cbrt());
        let size: [usize; 3] = std::array::from_fn(|k| ((hi[k] - lo[k]) / cell) as usize + 1);
        let of = |p: V| -> [usize; 3] { std::array::from_fn(|k| (((p[k] - lo[k]).max(0.) / cell) as usize).min(size[k] - 1)) };
        let key = |c: [usize; 3]| (c[0] * size[1] + c[1]) * size[2] + c[2];
        let places: Vec<u32> = at.iter().map(|p| key(of(*p)) as u32).collect();
        let mut start = vec![0u32; size[0] * size[1] * size[2] + 1];
        places.iter().for_each(|k| start[*k as usize + 1] += 1);
        (1..start.len()).for_each(|i| start[i] += start[i - 1]);
        let mut put = start.clone();
        // In the order of their cells: those one above another lie in one run.
        let mut held = vec![0u32; n];
        let mut near: [Vec<f32>; 3] = std::array::from_fn(|_| vec![0.; n]);
        for (v, k) in places.iter().enumerate() {
            let i = put[*k as usize] as usize;
            held[i] = v as u32;
            (0..3).for_each(|k| near[k][i] = (at[v][k] - lo[k]) as f32);
            put[*k as usize] += 1;
        }
        // How many of those before each have moved.
        let mut hot = vec![0u32; n + 1];
        (0..n).for_each(|i| hot[i + 1] = hot[i] + moved[held[i] as usize] as u32);
        let (old, from, round, round_at) = (&self.pairs, &self.from, &self.round, &self.round_at);
        let one = |t: usize, out: &mut Vec<Pair>, found: &mut Vec<u32>| -> u32 {
            let f = tris[t];
            let [a, b, c] = f.map(|v| at[v as usize]);
            let (l, h) = (of(std::array::from_fn(|k| a[k].min(b[k]).min(c[k]) - reach)), of(std::array::from_fn(|k| a[k].max(b[k]).max(c[k]) + reach)));
            let before = &old[from[t] as usize..from[t + 1] as usize];
            let runs = || (l[0]..=h[0]).flat_map(|x| (l[1]..=h[1]).map(move |y| (x, y))).map(|(x, y)| (start[key([x, y, l[2]])] as usize, start[key([x, y, h[2]]) + 1] as usize));
            if !f.iter().any(|v| moved[*v as usize]) && runs().all(|(i, j)| hot[i] == hot[j]) {
                out.extend_from_slice(before);
                return before.len() as u32;
            }
            let round = &round[round_at[t] as usize..round_at[t + 1] as usize];
            found.clear();
            // Most are neither in the ball round it nor in the slab along it, which is told for many at once.
            let mid = mul(add(add(a, b), c), 1. / 3.);
            let ball = [a, b, c].iter().map(|p| len(sub(*p, mid))).fold(0., f64::max) + reach;
            let up = unit(cross(sub(b, a), sub(c, a)));
            let (o, up, ball, slab) = (narrow(sub(mid, lo)), narrow(up), (ball * ball) as f32 * 1.0001, reach as f32 * 1.0001);
            const WIDE: usize = 32;
            for (i, j) in runs() {
                for i in (i..j).step_by(WIDE) {
                    let m = WIDE.min(j - i);
                    let (x, y, z) = (&near[0][i..i + m], &near[1][i..i + m], &near[2][i..i + m]);
                    let mut may = [false; WIDE];
                    for k in 0..m {
                        let (x, y, z) = (x[k] - o[0], y[k] - o[1], z[k] - o[2]);
                        may[k] = (x * x + y * y + z * z <= ball) & ((x * up[0] + y * up[1] + z * up[2]).abs() <= slab);
                    }
                    for v in (0..m).filter(|k| may[*k]).map(|k| held[i + k]) {
                        if !round.iter().fold(false, |s, r| s | (*r == v)) { found.push(v) }
                    }
                }
            }
            found.sort_unstable();
            // What was known of those found before is kept.
            let mut old = before.iter().peekable();
            for v in found.iter() {
                while old.next_if(|o| o.v < *v).is_some() {}
                out.push(old.next_if(|o| o.v == *v).copied().unwrap_or_else(|| Pair { v: *v, t: t as u32, side: if dot(sub(at[*v as usize], a), cross(sub(b, a), sub(c, a))) < 0. { -1. } else { 1. }, safe: 0. }));
            }
            found.len() as u32
        };
        let parts: Vec<(Vec<Pair>, Vec<u32>, Vec<u32>)> = (0..tris.len()).into_par_iter().with_min_len(1024).fold(|| (Vec::new(), Vec::new(), Vec::new()), |(mut o, mut n, mut f), t| { let k = one(t, &mut o, &mut f); n.push(k); (o, n, f) }).collect();
        let mut from = Vec::with_capacity(tris.len() + 1);
        from.push(0u32);
        parts.iter().flat_map(|p| &p.1).for_each(|n| from.push(from[from.len() - 1] + n));
        let pairs = parts.into_iter().map(|p| p.0).collect::<Vec<_>>().concat();
        (self.pairs, self.from) = (pairs, from);
        for (v, _) in moved.iter().enumerate().filter(|(_, m)| **m) {
            self.at[v] = at[v];
        }
    }
}

/// The layers of a cloth that has fallen, each on the side of the others it came to lie on, for whoever moves it a little after.
pub struct Layers { close: Close, apart: f64 }

impl Layers {
    pub fn new(at: &[V], tris: &[[u32; 3]], apart: f64, step: f64) -> Layers {
        let mut close = Close::new(at.len(), tris, apart, step);
        close.keep_up(at, tris);
        Layers { close, apart }
    }

    /// The sides as they are now.
    pub fn anew(&mut self, x: &[V], tris: &[[u32; 3]]) {
        self.close.at.clear();
        self.close.pairs.clear();
        self.close.from.fill(0);
        self.close.keep_up(x, tris);
    }

    /// Moves what has come too near, or through, back to its own side. How many did.
    pub fn part(&mut self, x: &mut [V], tris: &[[u32; 3]], held: &[bool]) -> usize {
        self.close.keep_up(x, tris);
        let mut n = 0;
        for p in &mut self.close.pairs {
            let (i, f) = (p.v as usize, tris[p.t as usize].map(|v| v as usize));
            let [a, q, c] = f.map(|v| x[v]);
            let g = weights(x[i], a, q, c);
            let d = sub(x[i], add(add(mul(a, g[0]), mul(q, g[1])), mul(c, g[2])));
            let (l, up) = (len(d), cross(sub(q, a), sub(c, a)));
            let side = if dot(d, up) < 0. { -1f32 } else { 1. };
            let over = g[0] > 0. && g[1] > 0. && g[2] > 0.;
            if !over { p.side = side }
            let through = side != p.side;
            if !through && l >= self.apart { continue }
            let (way, deep) = if through { (mul(unit(up), p.side as f64), self.apart + l) } else if l > 1e-9 { (mul(d, 1. / l), self.apart - l) } else { (mul(unit(up), p.side as f64), self.apart) };
            let w = |v: usize| if held[v] { 0. } else { 1. };
            let s = w(i) + (0..3).map(|j| g[j] * g[j] * w(f[j])).sum::<f64>();
            // A triangle drawn out to a line has no shares.
            if s == 0. || !(s * l).is_finite() { continue }
            n += 1;
            // One corner that may move and is hardly under the point would be thrown across the room.
            let k = deep * 0.5 / s.max(0.2);
            x[i] = add(x[i], mul(way, k * w(i)));
            for j in 0..3 { x[f[j]] = sub(x[f[j]], mul(way, k * g[j] * w(f[j]))) }
        }
        n
    }
}

/// The same in groups of which no two touch one point.
fn grouped<T>(of: Vec<T>, n: usize, points: impl Fn(&T) -> &[u32]) -> Vec<T> {
    let mut used = vec![0u64; n];
    let mut groups: Vec<Vec<T>> = Vec::new();
    for t in of {
        let taken = points(&t).iter().fold(0, |s, v| s | used[*v as usize]);
        // Past 63 groups the rest go together: only points with that many threads are in them.
        let g = (!taken).trailing_zeros().min(63) as usize;
        points(&t).iter().for_each(|v| used[*v as usize] |= 1 << g);
        while groups.len() <= g {
            groups.push(Vec::new());
        }
        groups[g].push(t);
    }
    groups.into_iter().flatten().collect()
}

/// What to do about cloth that comes apart: it was laid where it has no way out.
const ROOM: &str = "Lay it with more room (wider, higher, fewer folds), and leave step= to the tool";

/// Lets the cloth fall and settle. An error says when and where it came apart.
pub fn fall(b: &mut Body, r: &Rules) -> Result<Fell, String> {
    let n = b.at.len();
    let dt = 1. / r.rate;
    // One after another along the cloth, lengths that are all too long would push the whole of it
    // round whatever it is on; in groups that share no point none has a way it goes first. Always
    // in one order: any other ends a little elsewhere, and the cloth would shiver between the two.
    b.ties = grouped(std::mem::take(&mut b.ties), n, |t| &t.v);
    b.bends = grouped(std::mem::take(&mut b.bends), n, |t| &t.v);
    let w: Vec<f64> = (0..n).map(|i| if b.held[i] { 0. } else { 1. / b.mass[i] }).collect();
    let mut x = std::mem::take(&mut b.at);
    let mut v = vec![[0f64; 3]; n];
    let mut was = x.clone();
    let mut near: Vec<Near> = vec![Near::NEW; n * r.walls.len()];
    let mut mid: Vec<Near> = vec![Near::NEW; b.ties.len() * r.walls.len() * 3];
    // How far each point has gone since the start, step by step, and the furthest of each triangle's in each step.
    let (mut went, mut swept, mut last, mut touch) = (vec![0f32; n], vec![0f32; b.tris.len()], x.clone(), Vec::<u32>::new());
    let mut by = vec![0f32; n];
    let mut close = (r.apart > 0.).then(|| Close::new(n, &b.tris, r.apart, b.step));
    // Never further in a step than half its distance to what it lies on: nothing is jumped through.
    let fastest = 0.45 * r.gap.min(if r.apart > 0. { r.apart } else { r.gap }) / dt;
    let per = (r.rate / 30.).ceil() as usize;
    let most = ((r.time - r.from) * r.rate).ceil() as usize;
    // One laid out as it lay finds its lengths first: what is off by a hair would throw it.
    let still = if r.from > 0. { (0.02 * r.rate) as usize } else { 0 };
    let (tie_a, bend_a): (Vec<f64>, Vec<f64>) = (b.ties.iter().map(|t| 1. / (t.k * dt * dt)).collect(), b.bends.iter().map(|t| 1. / (t.k * dt * dt)).collect());
    let bend_w: Vec<f64> = b.bends.iter().map(|t| (0..4).map(|k| t.w[k] * t.w[k] * w[t.v[k] as usize]).sum()).collect();
    let mut out = Fell::default();
    let mut marked = x.clone();
    let mut calm = 0;
    let air_from = b.air.map(|_| volume(&x, &b.tris));
    let push = |p: &mut V, before: V, deep: f64, n: V, share: f64| {
        *p = add(*p, mul(n, deep * share));
        // What rubs holds back as much of the slide as the push is hard.
        let d = sub(*p, before);
        let slide = sub(d, mul(n, dot(d, n)));
        let l = len(slide);
        if l > 1e-12 {
            *p = sub(*p, mul(slide, (r.friction * deep / l).min(1.) * share));
        }
    };
    for step in 0..most {
        crate::jobs::go_on();
        let t = r.from + step as f64 * dt;
        // Calmer toward the end: what is wanted is how it lies, not how it swings.
        let late = if r.from > 0. { (t - r.from) / 0.6 } else { (t / r.time - 0.5) / 0.4 }.clamp(0., 1.);
        let slow = (-(r.air + 7. * late) * dt).exp();
        // ---- on its way
        if r.wind != [0.; 3] && step % 4 == 0 {
            // The wind pushes on what faces it, in slow gusts, more and more in the first second.
            let gust = t.min(1.) * (1. + 0.35 * (t * 2.3).sin() + 0.2 * (t * 5.1 + 1.).sin());
            for f in &b.tris {
                let [i, j, k] = f.map(|v| v as usize);
                let area2 = cross(sub(x[j], x[i]), sub(x[k], x[i]));
                let l = len(area2);
                if l < 1e-14 {
                    continue;
                }
                let n = mul(area2, 1. / l);
                let blow = sub(mul(r.wind, gust), mul(add(add(v[i], v[j]), v[k]), 1. / 3.));
                let at = dot(blow, n);
                let push = mul(n, 0.6 * 1.2 * at * at.abs() * l * 0.5 / 3. * dt * 4.);
                for i in [i, j, k] {
                    v[i] = add(v[i], mul(push, w[i]));
                }
            }
        }
        for i in 0..n {
            was[i] = x[i];
            if w[i] == 0. {
                continue;
            }
            match b.pull.get(i) { Some(way) => v[i] = add(v[i], mul(*way, r.gravity * dt)), None => v[i][2] -= r.gravity * dt }
            let mut m = mul(v[i], slow);
            let l = len(m);
            if l > fastest {
                m = mul(m, fastest / l);
            }
            x[i] = add(x[i], mul(m, dt));
        }
        // ---- lengths and bends
        let mut tie = |i: usize| {
            let t = &b.ties[i];
            let [p, q] = t.v.map(|v| v as usize);
            let s = w[p] + w[q];
            let d = sub(x[p], x[q]);
            let l = len(d);
            if s == 0. || l < 1e-12 {
                return;
            }
            let by = mul(d, (t.rest - l) / ((s + tie_a[i]) * l));
            x[p] = add(x[p], mul(by, w[p]));
            x[q] = sub(x[q], mul(by, w[q]));
        };
        (0..b.ties.len()).for_each(&mut tie);
        let mut bend = |i: usize| {
            let e = &b.bends[i];
            let s = bend_w[i];
            if s == 0. {
                return;
            }
            let mut c = [0.; 3];
            for k in 0..4 {
                c = add(c, mul(x[e.v[k] as usize], e.w[k]));
            }
            let by = mul(c, -1. / (s + bend_a[i]));
            for k in 0..4 {
                let v = e.v[k] as usize;
                x[v] = add(x[v], mul(by, e.w[k] * w[v]));
            }
        };
        (0..b.bends.len()).for_each(&mut bend);
        for &(p, h, far) in &b.tethers {
            let (p, h) = (p as usize, h as usize);
            let d = sub(x[p], x[h]);
            let l = len(d);
            if l > far {
                x[p] = add(x[h], mul(d, far / l));
            }
        }
        // ---- seams drawn together over the first half second
        for s in &b.seams {
            let [p, q] = s.map(|v| v as usize);
            let sum = w[p] + w[q];
            let d = sub(x[p], x[q]);
            let l = len(d);
            if sum == 0. || l < 1e-9 {
                continue;
            }
            let k = (l.min(1.5 * dt) / l) / sum;
            x[p] = sub(x[p], mul(d, k * w[p]));
            x[q] = add(x[q], mul(d, k * w[q]));
        }
        // ---- air
        if let (Some(full), Some(from)) = (b.air, air_from) {
            let want = from + (full - from) * (t / 0.4).min(1.);
            let c = volume(&x, &b.tris) - want;
            let mut g = vec![[0f64; 3]; n];
            for f in &b.tris {
                let [i, j, k] = f.map(|v| v as usize);
                g[i] = add(g[i], mul(cross(x[j], x[k]), 1. / 6.));
                g[j] = add(g[j], mul(cross(x[k], x[i]), 1. / 6.));
                g[k] = add(g[k], mul(cross(x[i], x[j]), 1. / 6.));
            }
            let s: f64 = g.iter().zip(&w).map(|(g, w)| dot(*g, *g) * w).sum();
            // Soft: a tenth of the way a step, and air only pushes.
            let k = (-0.1 * c / s.max(1e-30)).max(0.);
            for i in 0..n {
                x[i] = add(x[i], mul(g[i], k * w[i]));
            }
        }
        // ---- the cloth on itself
        if let Some(close) = &mut close {
            close.keep_up(&x, &b.tris);
            for (i, by) in by.iter_mut().enumerate() { *by = len(sub(x[i], last[i])) as f32 * 1.000_001; went[i] += *by }
            for (t, s) in b.tris.iter().zip(&mut swept) { *s += by[t[0] as usize].max(by[t[1] as usize]).max(by[t[2] as usize]) }
            last.clone_from(&x);
            // Which of them touch, all at once; then those are pushed apart one after another, always in
            // one order, so it comes out the same on any number of threads.
            let met = |p: &Pair, x: &[V]| {
                let i = p.v as usize;
                let f = b.tris[p.t as usize].map(|v| v as usize);
                let [a, q, c] = f.map(|v| x[v]);
                let g = weights(x[i], a, q, c);
                let d = sub(x[i], add(add(mul(a, g[0]), mul(q, g[1])), mul(c, g[2])));
                let up = cross(sub(q, a), sub(c, a));
                (i, f, [a, q, c], g, d, len(d), up, if dot(d, up) < 0. { -1f32 } else { 1. })
            };
            const MANY: usize = 4096;
            touch.clear();
            touch.par_extend(close.pairs.par_chunks_mut(MANY).enumerate().flat_map_iter(|(from, pairs)| {
                let mut out = Vec::new();
                for (k, p) in pairs.iter_mut().enumerate() {
                    let now = went[p.v as usize] + swept[p.t as usize];
                    if now < p.safe { continue }

                    let (.., g, _, l, _, side) = met(p, &x);
                    if !(g[0] > 0. && g[1] > 0. && g[2] > 0.) || p.safe > 0. {
                        // Past the triangle's edge, the point may go round to its other side; and two that
                        // could not touch since they were last looked at cannot have gone through each other.
                        p.side = side;
                    }
                    // Until they have gone the way between them; a hair less, for what the sums lose.
                    let room = if side == p.side { (l - r.apart) as f32 - 2e-5 } else { 0. };
                    p.safe = if room > 0. { now + room } else { 0. };
                    if side != p.side || l < r.apart { out.push((from * MANY + k) as u32) }
                }
                out
            }));
            for p in &touch {
                let p = &close.pairs[*p as usize];
                let (i, f, [a, q, c], g, d, l, up, side) = met(p, &x);
                // What was pushed before it may have taken it past the edge.
                let through = side != p.side && g[0] > 0. && g[1] > 0. && g[2] > 0.;
                if !through && l >= r.apart {
                    continue;
                }
                let (way, deep) = if through { (mul(unit(up), p.side as f64), r.apart + l) } else if l > 1e-9 { (mul(d, 1. / l), r.apart - l) } else { (mul(unit(up), p.side as f64), r.apart) };
                let s = w[i] + g[0] * g[0] * w[f[0]] + g[1] * g[1] * w[f[1]] + g[2] * g[2] * w[f[2]];
                if s == 0. {
                    continue;
                }
                // Not all at once: layers that press on each other share it out over a few steps.
                let k = (deep * 0.5).min(r.apart * 0.25) / s;
                // Rubbing: what slides past is slowed by a share of the push.
                let slide = sub(sub(x[i], was[i]), add(add(mul(sub(a, was[f[0]]), g[0]), mul(sub(q, was[f[1]]), g[1])), mul(sub(c, was[f[2]]), g[2])));
                let slide = sub(slide, mul(way, dot(slide, way)));
                let sl = len(slide);
                let rub = if sl > 1e-12 { mul(slide, -(0.3 * k * s / sl).min(1.) / s) } else { [0.; 3] };
                let by = add(mul(way, k), rub);
                x[i] = add(x[i], mul(by, w[i]));
                for j in 0..3 {
                    x[f[j]] = sub(x[f[j]], mul(by, g[j] * w[f[j]]));
                }
            }
        }
        // ---- on what it lies on, last, so nothing pushes it back in
        let k = r.walls.len();
        if k > 0 {
            // Halfway along each tie, half of them a step; and at its quarters where it goes over a sharp edge.
            type Hits = [Option<(f64, V)>; 3];
            let at = &near;
            let edge = |i: usize, own: &mut [Near]| -> Hits {
                let [p, q] = b.ties[i].v.map(|v| v as usize);
                let mut out: Hits = [None; 3];
                if i % 2 != step % 2 { return out }
                for (j, wall) in r.walls.iter().enumerate() {
                    let bent = matches!((at[p * k + j].way(), at[q * k + j].way()), (Some(m), Some(n)) if dot(m, n) < 0.8);
                    for (s, share) in [0.5, 0.25, 0.75].into_iter().enumerate().take(if bent { 3 } else { 1 }) {
                        let m = add(mul(x[p], 1. - share), mul(x[q], share));
                        if let Some(h) = wall.touch(m, &mut own[j * 3 + s], r.least).filter(|h| out[s].is_none_or(|o| h.0 > o.0)) {
                            out[s] = Some(h);
                        }
                    }
                }
                out
            };
            let deep: Vec<Hits> = mid.par_chunks_mut(k * 3).with_min_len(4096).enumerate().map(|(i, near)| edge(i, near)).collect();
            for (t, d) in b.ties.iter().zip(deep) {
                for (h, share) in d.into_iter().zip([0.5, 0.25, 0.75]) {
                    if let Some((deep, way)) = h {
                        for (i, g) in [(t.v[0], 1. - share), (t.v[1], share)] {
                            let i = i as usize;
                            if w[i] > 0. {
                                // Each point has about six ties that may all say so.
                                push(&mut x[i], was[i], deep, way, 0.35 * g / (g * g + (1. - g) * (1. - g)));
                            }
                        }
                    }
                }
            }
            x.par_iter_mut().zip(near.par_chunks_mut(k)).enumerate().with_min_len(2048).for_each(|(i, (p, near))| {
                if w[i] > 0. {
                    for (wall, near) in r.walls.iter().zip(near) {
                        if let Some((deep, way)) = wall.touch(*p, near, r.gap) {
                            push(p, was[i], deep, way, 1.);
                        }
                    }
                }
            });
        }
        if let Some(z) = r.floor {
            for i in 0..n {
                let deep = z + r.gap - x[i][2];
                if deep > 0. && w[i] > 0. {
                    push(&mut x[i], was[i], deep, [0., 0., 1.], 1.);
                }
            }
        }
        // ---- how fast that was
        for i in 0..n {
            v[i] = if step < still { [0.; 3] } else { mul(sub(x[i], was[i]), 1. / dt) };
        }
        // Small shivers die out: ends of a thread come to move alike.
        if step % 3 == 0 {
            for t in &b.ties {
                let [p, q] = t.v.map(|v| v as usize);
                let s = w[p] + w[q];
                if s > 0. {
                    let d = mul(sub(v[p], v[q]), (0.04 + 0.1 * late) / s);
                    v[p] = sub(v[p], mul(d, w[p]));
                    v[q] = add(v[q], mul(d, w[q]));
                }
            }
        }
        // ---- thirty times a second: is it whole, is it still
        if (step + 1) % per == 0 {
            let over = per as f64 * dt;
            let mut speeds: Vec<f64> = x.iter().zip(&marked).map(|(a, b)| len(sub(*a, *b)) / over).collect();
            marked.clone_from(&x);
            if speeds.iter().any(|s| !s.is_finite()) {
                return Err(format!("the cloth came apart after {t:.2} s: {ROOM}"));
            }
            // A side much shorter than the rest may be pulled to nearly their length for a moment: that is no tear.
            let torn = b.ties.iter().map(|t| (len(sub(x[t.v[0] as usize], x[t.v[1] as usize])) / t.rest.max(b.step * 0.4), t.v[0])).max_by(|a, b| a.0.total_cmp(&b.0));
            if let Some((by, v)) = torn.filter(|t| t.0 > 4. && b.seams.is_empty()) {
                let p = x[v as usize];
                return Err(format!("the cloth came apart after {t:.2} s: stretched {by:.1} times its length at ({:.3}, {:.3}, {:.3}). {ROOM}", p[0], p[1], p[2]));
            }
            speeds.sort_unstable_by(f64::total_cmp);
            out = Fell { seconds: t + dt, steps: step + 1, speed: [speeds.iter().sum::<f64>() / n as f64, speeds[(n - 1) * 99 / 100]] };
            calm = if out.speed[0] < 0.004 * r.easy && out.speed[1] < 0.015 * r.easy { calm + 1 } else { 0 };
            if calm >= if r.easy > 1. { 3 } else { 6 } && t > 0.7 {
                break;
            }
        }
    }
    b.at = x;
    Ok(out)
}

/// What a closed surface holds.
pub fn volume(x: &[V], tris: &[[u32; 3]]) -> f64 {
    tris.iter().map(|t| { let [a, b, c] = t.map(|v| x[v as usize]); dot(a, cross(b, c)) }).sum::<f64>() / 6.
}
