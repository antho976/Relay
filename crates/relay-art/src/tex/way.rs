//! Lines of a recipe laid on a model's surface: a seam, an inlay, a band of ornament. Each is
//! written as points near the surface, or as places inside a body and the way to look out of it
//! from there, which finds the same line of a chest on a thin body and a stout one.

use super::field::Batch;
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{add, cross, dot, len, lerp, mul, sub, unit, V3};
use serde::Serialize;

type P3 = [f64; 3];

/// Under what lies over it, a line is looked for this far, in metres: a suit under a cape.
const UNDER: f32 = 0.06;
/// Layers of one thing nearer than this to each other are one: the outer of them wears the line.
const LAYERS: f32 = 0.02;
/// The cosine of the turn from which on a corner is meant.
const SHARP: f32 = 0.62;

#[derive(Debug, Clone, Copy, PartialEq, Serialize)]
#[serde(untagged)]
pub enum On {
    /// The nearest of the surface to it.
    Near(P3),
    /// What is met from there on the way out.
    Out(P3, P3),
}

/// One line or several, each by itself.
#[derive(Debug, Clone, Default, PartialEq, Serialize)]
#[serde(transparent)]
pub struct Way(pub Vec<Vec<On>>);

impl From<&[P3]> for Way {
    fn from(p: &[P3]) -> Way {
        Way(vec![p.iter().map(|p| On::Near(*p)).collect()])
    }
}

/// What a line is laid on: all there is, and the part of it that wears the line.
pub struct Ground<'a> {
    pub all: &'a Bvh,
    /// None: all of it does.
    pub own: Option<&'a Bvh>,
}

impl Ground<'_> {
    fn far(&self) -> f32 {
        let (lo, hi) = self.all.bounds();
        len(sub(hi, lo))
    }

    fn near(&self, p: V3) -> Option<(V3, V3)> {
        let faced = |b: &Bvh, t: u32| { let [x, y, z] = b.triangles()[t as usize]; unit(cross(sub(y, x), sub(z, x))) };
        let (lo, _) = self.all.bounds();
        let (_, q, t) = self.all.nearest(p, self.far() * 2. + len(sub(p, lo)))?;
        match self.own {
            None => Some((q, faced(self.all, t))),
            Some(own) => own.nearest(q, UNDER).map(|(_, q, t)| (q, faced(own, t))),
        }
    }

    /// Where it comes out, which way the surface faces there, and how far that was.
    fn out(&self, o: V3, d: V3) -> Option<(V3, V3, f32)> {
        // A ray exactly on an edge can slip between its two faces, and the middle of a body is all edges.
        self.through(o, d).or_else(|| self.through(add(o, [3e-4, 2e-4, 3e-4]), d))
    }

    fn through(&self, o: V3, d: V3) -> Option<(V3, V3, f32)> {
        let b = self.own.unwrap_or(self.all);
        let (mut from, mut met, far) = (0f32, None::<(f32, V3)>, self.far());
        loop {
            let most = met.map_or(far, |(t, _)| LAYERS - (from - t));
            let Some(h) = b.ray(add(o, mul(d, from)), d, most) else { break };
            let [x, y, z] = b.triangles()[h.tri as usize];
            let n = unit(cross(sub(y, x), sub(z, x)));
            from += h.t + 1e-5;
            // Going out of it, not into the next thing.
            if dot(n, d) > 0. { met = Some((from, n)) }
        }
        met.map(|(t, n)| (add(o, mul(d, t)), n, t))
    }
}

/// A line of the recipe laid on the surface.
pub struct Laid {
    way: Way,
    segs: Vec<Seg>,
    /// How much of it found nothing to lie on, 0 to 1.
    pub lost: f32,
    /// It runs through the inside of a thin thing, where the nearest of the surface is now one side of it, now the other.
    pub inside: bool,
}

struct Seg {
    a: V3,
    b: V3,
    n: V3,
    from: f32,
    long: f32,
}

impl Laid {
    /// Walked in small steps, each put on the surface; then eased, since from a little way off the
    /// nearest place jumps from fold to fold. Where there is nothing to lie on the line is broken.
    pub fn new(way: &Way, on: &Ground) -> Laid {
        let step = (on.far() * 0.005).max(0.002);
        let narrow = |p: P3| p.map(|x| x as f32);
        let (mut from, mut segs, mut all, mut lost, mut inside) = (0f32, Vec::new(), 0usize, 0usize, false);
        for strand in &way.0 {
            let mut at: Vec<Option<(V3, V3)>> = Vec::new();
            let put = |o: &On| match o { On::Near(p) => on.near(narrow(*p)), On::Out(p, d) => on.out(narrow(*p), unit(narrow(*d))).map(|(p, n, _)| (p, n)) };
            // How far out each was found: a ring round an arm that meets the chest is off the arm there.
            let mut reach: Vec<f32> = Vec::new();
            let mut looked: Vec<(usize, f32)> = Vec::new();
            let mut told: Vec<usize> = Vec::new();
            for w in strand.windows(2) {
                let ends = [put(&w[0]), put(&w[1])];
                let apart = match (&w[0], &w[1], ends) {
                    (On::Near(a), On::Near(b), _) => len(sub(narrow(*b), narrow(*a))),
                    (.., [Some(a), Some(b)]) => len(sub(b.0, a.0)),
                    (On::Out(a, _) | On::Near(a), On::Out(b, _) | On::Near(b), _) => len(sub(narrow(*b), narrow(*a))),
                };
                let n = (apart / step).ceil().clamp(1., 400.) as usize;
                if told.is_empty() { told.push(0) }
                told.push(told[told.len() - 1] + n);
                for i in usize::from(!at.is_empty())..=n {
                    let t = i as f32 / n as f32;
                    at.push(match (&w[0], &w[1]) {
                        (On::Out(a, da), On::Out(b, db)) => on.out(lerp(narrow(*a), narrow(*b), t), unit(lerp(unit(narrow(*da)), unit(narrow(*db)), t))).map(|(p, n, far)| { looked.push((at.len(), far)); reach.push(far); (p, n) }),
                        (On::Near(a), On::Near(b)) => on.near(lerp(narrow(*a), narrow(*b), t)),
                        _ => ends[0].zip(ends[1]).and_then(|(a, b)| on.near(lerp(a.0, b.0, t))),
                    });
                }
            }
            if !reach.is_empty() {
                let k = reach.len() / 2;
                let usual = *reach.select_nth_unstable_by(k, f32::total_cmp).1;
                looked.iter().filter(|l| l.1 > usual * 3.).for_each(|l| at[l.0] = None);
            }
            let near = strand.iter().all(|o| matches!(o, On::Near(_)));
            inside |= near && at.windows(2).any(|w| w[0].zip(w[1]).is_some_and(|(a, b)| dot(a.1, b.1) < -0.5 && len(sub(a.0, b.0)) > 1e-4));
            all += at.len();
            lost += at.iter().filter(|p| p.is_none()).count();
            // One that comes back to where it began is a ring.
            let round = at.len() > 8 && at[0].zip(at[at.len() - 1]).is_some_and(|(a, b)| len(sub(a.0, b.0)) < step * 0.5);
            // Where its own places turn sharply, the tip of a thorn, it stays sharp.
            let mut sharp = vec![false; at.len()];
            let turns = |i: usize, j: usize, k: usize| match (at[i], at[j], at[k]) { (Some(a), Some(b), Some(c)) => dot(unit(sub(b.0, a.0)), unit(sub(c.0, b.0))) < SHARP, _ => false };
            told.windows(3).for_each(|w| sharp[w[1]] = turns(w[0], w[1], w[2]));
            if round && told.len() > 3 && turns(told[told.len() - 2], 0, told[1]) { (sharp[0], sharp[at.len() - 1]) = (true, true) }
            let mut first = 0;
            for run in at.split(|p| p.is_none()) {
                let sharp = &sharp[first..first + run.len()];
                first += run.len() + 1;
                let mut at: Vec<(V3, V3)> = run.iter().flatten().copied().collect();
                let ring = round && at.len() == run.len() && lost == 0;
                for _ in 0..3 {
                    for _ in 0..4 {
                        let had = at.clone();
                        for i in 1..at.len().saturating_sub(1) {
                            if sharp[i] { continue }
                            at[i].0 = add(mul(had[i].0, 0.5), mul(add(had[i - 1].0, had[i + 1].0), 0.25));
                        }
                        if let (true, n) = (ring && !sharp[0], had.len()) {
                            at[0].0 = add(mul(had[0].0, 0.5), mul(add(had[n - 2].0, had[1].0), 0.25));
                            at[n - 1].0 = at[0].0;
                        }
                    }
                    at.iter_mut().for_each(|p| if let Some(q) = on.near(p.0) { *p = q });
                }
                segs.extend(at.windows(2).filter_map(|w| {
                    let long = len(sub(w[1].0, w[0].0));
                    let s = Seg { a: w[0].0, b: w[1].0, n: unit(add(w[0].1, w[1].1)), from, long };
                    from += long;
                    (long > 1e-7).then_some(s)
                }));
            }
        }
        Laid { way: way.clone(), segs, lost: if all == 0 { 1. } else { lost as f32 / all as f32 }, inside }
    }

    /// Metres from its start to its end.
    pub fn long(&self) -> f32 {
        self.segs.last().map_or(0., |s| s.from + s.long)
    }

    pub fn is(&self, way: &Way) -> bool {
        self.way == *way
    }

    /// Off it, along it, and its side: for each place, from the segments that can be nearest any of a few beside it.
    pub(super) fn at(&self, b: &Batch) -> Vec<[f32; 3]> {
        const FEW: usize = 16;
        /// Farther from a line than this is only far.
        const FAR: f32 = 1.;
        /// As if it were this much farther: a line on what faces away.
        const ROUND: f32 = 0.06;
        let off = |s: &Seg, p: V3| {
            let e = sub(s.b, s.a);
            let t = (dot(sub(p, s.a), e) / (s.long * s.long)).clamp(0., 1.);
            let d = sub(p, add(s.a, mul(e, t)));
            (dot(d, d), t)
        };
        let round = |p: &[V3]| {
            let mid = mul(p.iter().fold([0.; 3], |s, p| add(s, *p)), 1. / p.len().max(1) as f32);
            (mid, p.iter().map(|p| len(sub(*p, mid))).fold(0., f32::max))
        };
        let (mut far, mut some, mut few_far): (Vec<f32>, Vec<&Seg>, Vec<f32>) = Default::default();
        // Those that can be nearest any of the whole batch, and of them those of a few places.
        let (mid, wide) = round(&b.p);
        far.extend(self.segs.iter().map(|s| off(s, mid).0));
        let near = far.iter().copied().fold(f32::MAX, f32::min).sqrt() + 4. * wide + 1e-4;
        let those: Vec<&Seg> = self.segs.iter().zip(&far).filter(|(_, d)| **d <= near * near).map(|x| x.0).collect();
        let mut out = Vec::with_capacity(b.p.len());
        for (k, few) in b.p.chunks(FEW).enumerate() {
            let (mid, round) = round(few);
            few_far.clear();
            few_far.extend(those.iter().map(|s| off(s, mid).0));
            let near = few_far.iter().copied().fold(f32::MAX, f32::min).sqrt() + 2. * round + 1e-4;
            some.clear();
            some.extend(those.iter().zip(&few_far).filter(|(_, d)| **d <= near * near).map(|x| *x.0));
            let mut wide: Vec<&Seg> = Vec::new();
            for (i, p) in few.iter().enumerate() {
                let n = b.n[k * FEW + i];
                let pick = |of: &[&Seg]| {
                    let mut best = (FAR * FAR, 0f32, None::<usize>, 0f32, false);
                    for (k, s) in of.iter().enumerate() {
                        let (mut d, t) = off(s, *p);
                        // The far side of a thin thing is not beside the line, however near: only farther round.
                        let behind = dot(s.n, n) < -0.2;
                        if behind { d = (d.sqrt() + ROUND).powi(2) }
                        // Past a corner both of its sides are as near: the one it lies more squarely beside says which side it is on.
                        let tie = best.0 * 1e-4 + 1e-12;
                        if d > best.0 + tie { continue }
                        let e = sub(*p, add(s.a, mul(sub(s.b, s.a), t)));
                        let q = dot(cross(sub(s.b, s.a), s.n), e).abs() / (s.long * len(e)).max(1e-12);
                        if d < best.0 - tie || q > best.3 { best = (d, s.from + t * s.long, Some(k), q, behind) }
                    }
                    best
                };
                let mut best = pick(&some);
                let mut of = &some;
                if best.4 || best.2.is_none() {
                    if wide.is_empty() {
                        let near = self.segs.iter().map(|s| off(s, mid).0).fold(f32::MAX, f32::min).sqrt() + 2. * round + ROUND + 1e-4;
                        wide.extend(self.segs.iter().filter(|s| off(s, mid).0 <= near * near));
                    }
                    best = pick(&wide);
                    of = &wide;
                }
                let side = best.2.map(|k| of[k]).map_or(1., |s| dot(cross(sub(s.b, s.a), s.n), sub(*p, s.a)));
                out.push([best.0.sqrt(), best.1, if side < 0. { -1. } else { 1. }]);
            }
        }
        out
    }
}

/// How the grain lies on each piece of a layout: the cosine and sine of its turn on the piece as it is unrolled, and which
/// place of a pattern the piece begins at. It goes along the part, as wood grows and cloth is cut; on a cap, which that way
/// comes out of on every side, along one of the others.
pub fn turns(m: &relay_mesh::Mesh, layout: &super::uv::Layout, frames: &[super::field::Frame], planks: &super::planks::Planks) -> Vec<[f32; 4]> {
    let count = layout.piece.iter().filter(|p| **p != u32::MAX).max().map_or(0, |p| *p as usize + 1);
    let part = m.u32s("part");
    let mut sums = vec![([[0f64; 2]; 3], 0f64); count];
    for f in (0..m.faces()).filter(|f| layout.piece[*f] != u32::MAX) {
        let sum = &mut sums[layout.piece[f] as usize];
        let v = m.face_verts(f);
        let [a, b, c] = [0, 1, 2].map(|k| m.positions[v[k] as usize]);
        let (e, g) = (sub(b, a), sub(c, a));
        let n = unit(cross(e, g));
        let axes = match planks.get(f as u32) {
            Some(p) => { let x = p.axes_at(mul(add(add(a, b), c), 1. / 3.)); if p.along(n) == p.axes[1] { [x[1], x[2], x[0]] } else { x } }
            None => match frames.get(part.map_or(0, |p| p[f] as usize)) { Some(f) => f.axes, None => continue },
        };
        let uv = [0, 1, 2].map(|k| layout.flat[f * 3 + k]);
        let (d, h) = ([uv[1][0] - uv[0][0], uv[1][1] - uv[0][1]], [uv[2][0] - uv[0][0], uv[2][1] - uv[0][1]]);
        let (ee, eg, gg) = (dot(e, e), dot(e, g), dot(g, g));
        let (det, area) = (ee * gg - eg * eg, m.face_area(f) as f64);
        if det <= 1e-20 { continue }
        sum.1 += area;
        for (axis, sum) in axes.iter().zip(&mut sum.0) {
            let (ea, ga) = (dot(e, *axis), dot(g, *axis));
            let (p, q) = ((ea * gg - ga * eg) / det, (ga * ee - ea * eg) / det);
            let (x, y) = ((p * d[0] + q * h[0]) as f64, (p * d[1] + q * h[1]) as f64);
            let l = x * x + y * y;
            if l < 1e-18 { continue }
            // Twice the angle: a way and its opposite are one grain.
            let w = area * (1. - dot(n, *axis).powi(2) as f64).max(0.);
            sum[0] += w * (x * x - y * y) / l;
            sum[1] += w * 2. * x * y / l;
        }
    }
    sums.iter().enumerate().map(|(i, (t, area))| {
        let long = |t: &[f64; 2]| t[0].hypot(t[1]) / area.max(1e-20);
        let best = if long(&t[0]) > 0.45 { Some(&t[0]) } else { t.iter().max_by(|a, b| long(a).total_cmp(&long(b))).filter(|t| long(t) > 0.1) };
        let (s, c) = best.map_or(0., |t| 0.5 * t[1].atan2(t[0])).sin_cos();
        let from = |k| super::noise::unit(super::noise::hash(i as i32, k, 13, 5)) * 5.;
        [c as f32, s as f32, from(1), from(2)]
    }).collect()
}
