//! How a garment is cut, in one word: `fit="regular"`. Cloth cut to the body's own girth clings to
//! it like a stocking and stands out again below the waist. A tailor's hangs from where the body is
//! widest: a shirt from the chest, a trouser leg from the thigh, a sleeve from the arm, each as
//! wide at its end as it is meant to be. What that takes is measured on the body, clothes and all.

use super::solve::*;
use super::wear::hull;
use relay_mesh::Mesh;
use serde::Serialize;

/// What one word stands for, in metres on a person of 1.75.
#[derive(Debug, Clone, Copy, PartialEq, Serialize)]
pub struct Fit {
    /// Room round the body; at the neck and over the shoulders never more than a little.
    pub ease: f64,
    /// 1: straight down from the chest; 0: in with the waist.
    pub straight: f64,
    /// How much wider than the wrist, and than the ankle, it ends: metres from the skin.
    pub cuff: f64,
    pub hem: f64,
    /// How much more cloth there is than that way round, and along.
    pub wide: f64,
    pub long: f64,
    /// How much of the cloth to spare for folds it has: what clings has little.
    pub spare: f64,
}

pub const FITS: &[(&str, Fit)] = &[
    ("tight", Fit { ease: 0.004, straight: 0., cuff: 0.002, hem: 0.002, wide: 1., long: 1., spare: 0.2 }),
    ("slim", Fit { ease: 0.007, straight: 0.45, cuff: 0.008, hem: 0.013, wide: 1.03, long: 1.05, spare: 0.65 }),
    ("regular", Fit { ease: 0.011, straight: 0.85, cuff: 0.012, hem: 0.027, wide: 1.04, long: 1.075, spare: 1.0 }),
    ("loose", Fit { ease: 0.020, straight: 1., cuff: 0.021, hem: 0.052, wide: 1.05, long: 1.10, spare: 1.1 }),
    ("baggy", Fit { ease: 0.030, straight: 1., cuff: 0.034, hem: 0.074, wide: 1.06, long: 1.14, spare: 1.25 }),
];

pub fn named(n: &str) -> Option<Fit> {
    FITS.iter().find(|f| f.0 == n).map(|f| f.1)
}

/// Over the shoulders and at the neck cloth lies on what is under it.
const TOP: f64 = 0.007;

/// A sleeve or a leg: its middle and how wide it is, down it.
struct Limb {
    line: [V; 3],
    /// Shares of its length at which it starts and ends.
    from: f64,
    to: f64,
    /// At even steps from `from` to `to`.
    mid: Vec<V>,
    wide: Vec<f64>,
    /// The plane between two legs.
    apart: Option<f64>,
}

const STEPS: usize = 24;

/// How far along a limb the nearest of it to `p` is, a share of its length, and that place.
pub fn along(l: &[V; 3], p: V) -> (f64, V) {
    let long = [len(sub(l[1], l[0])), len(sub(l[2], l[1]))];
    let all = (long[0] + long[1]).max(1e-9);
    let at = |i: usize| {
        let d = sub(l[i + 1], l[i]);
        let t = (dot(sub(p, l[i]), d) / dot(d, d).max(1e-12)).clamp(0., 1.);
        let q = add(l[i], mul(d, t));
        (len(sub(p, q)), (if i == 0 { 0. } else { long[0] } + t * long[i]) / all, q)
    };
    let (a, b) = (at(0), at(1));
    if a.0 <= b.0 { (a.1, a.2) } else { (b.1, b.2) }
}

impl Limb {
    /// `end`: metres more than the skin where it ends. None of a limb no skin is found round.
    /// `taper`: how much sooner than evenly it narrows, 1 evenly.
    fn new(line: [V; 3], from: f64, to: f64, end: f64, taper: i32, skin: &[V], apart: Option<f64>) -> Option<Limb> {
        if to <= from + 0.02 { return None }
        let long = len(sub(line[1], line[0])) + len(sub(line[2], line[1]));
        let mut of: Vec<Vec<V>> = vec![Vec::new(); STEPS + 1];
        for p in skin {
            if apart.is_some_and(|x| (p[0] - x) * (line[1][0] - x) <= 0.) { continue }
            let (t, q) = along(&line, *p);
            if t < from - 0.02 || t > to + 0.02 || len(sub(*p, q)) > long * 0.24 { continue }
            of[(((t - from) / (to - from)).clamp(0., 1.) * STEPS as f64).round() as usize].push(sub(*p, q));
        }
        // The middle of what is there and how far out it goes, but for the few furthest: a pocket, a thumb.
        let mut found: Vec<Option<(V, f64)>> = of.iter().map(|o| {
            if o.len() < 6 { return None }
            let (lo, hi) = o.iter().fold(([f64::MAX; 3], [f64::MIN; 3]), |(l, h), p| (std::array::from_fn(|k| l[k].min(p[k])), std::array::from_fn(|k| h[k].max(p[k]))));
            let m = mul(add(lo, hi), 0.5);
            let mut r: Vec<f64> = o.iter().map(|p| len(sub(*p, m))).collect();
            r.sort_unstable_by(f64::total_cmp);
            Some((m, r[r.len() * 9 / 10]))
        }).collect();
        let first = found.iter().flatten().next().copied()?;
        found.iter_mut().fold(first, |was, f| *f.get_or_insert(was));
        let mut own: Vec<(V, f64)> = found.into_iter().flatten().collect();
        let shod = own[STEPS].1;
        // By the ankle it is the foot that is found, and its shoe: a leg as wide as that is long is a bell. It goes on as the shin does.
        if apart.is_some() && to > 0.88 {
            let last = (((0.86 - from) / (to - from)) * STEPS as f64) as usize;
            let slim = own[..=last].iter().rev().take(4).map(|o| o.1).fold(f64::MAX, f64::min);
            let mid = own[last].0;
            own[last + 1..].iter_mut().for_each(|o| *o = (mid, o.1.min(slim)));
        }
        // By the armpit it is the side of the chest that is found, and a sleeve as wide as that is a wing: no wider than an arm gets there.
        if apart.is_none() && to > 0.45 && from < 0.4 {
            let k = (((0.42 - from) / (to - from)) * STEPS as f64) as usize;
            let (mid, r) = own[k];
            own[..k].iter_mut().filter(|o| o.1 > r * 1.25).for_each(|o| *o = (mid, r * 1.25));
        }
        for _ in 0..4 {
            let was = own.clone();
            for i in 1..STEPS { own[i] = (mul(add(add(was[i - 1].0, was[i + 1].0), mul(was[i].0, 2.)), 0.25), (was[i - 1].1 + was[i + 1].1 + was[i].1 * 2.) / 4.) }
        }
        let (top, foot) = (own[0].1, own[STEPS].1 + end);
        let wide = own.iter().enumerate().map(|(i, o)| {
            let u = i as f64 / STEPS as f64;
            // Over the thigh there is cloth to step out in, however narrow it ends: with less it tears at the fork in a kneel.
            let v = ((u - 0.5) / 0.4).clamp(0., 1.);
            let foot = foot + (shod + end - foot).max(0.) * (1. - v * v * (3. - 2. * v));
            (foot + (top - foot) * (1. - u).powi(taper)).max(o.1 + if apart.is_none() { end * 0.5 * (4. * u).min(1.) } else { 0. })
        }).collect();
        Some(Limb { line, from, to, mid: own.into_iter().map(|o| o.0).collect(), wide, apart })
    }

    /// How far `p` is out of it, less than 0 inside.
    fn off(&self, p: V) -> f64 {
        let (t, q) = along(&self.line, p);
        if t <= self.from * 0.8 { return f64::MAX }
        let x = ((t - self.from) / (self.to - self.from)).clamp(0., 1.) * STEPS as f64;
        let (i, k) = ((x as usize).min(STEPS - 1), x - (x as usize).min(STEPS - 1) as f64);
        let mid = add(mul(self.mid[i], 1. - k), mul(self.mid[i + 1], k));
        // A sleeve comes out of the shoulder: begun at once as wide as it is, it stands over it in a peak.
        let head = if self.apart.is_none() { let x = ((t - self.from * 0.8) / 0.16).clamp(0., 1.); 0.3 * (1. - x * x * (3. - 2. * x)) } else { 0. };
        len(sub(sub(p, q), mid)) - (self.wide[i] * (1. - k) + self.wide[i + 1] * k) * (1. - head)
    }
}

/// Between two legs: the plane, and how high it goes, to where the body itself starts.
#[derive(Debug, Clone, Copy)]
pub struct Between {
    pub x: f64,
    pub top: f64,
}

/// Half of what is kept free between two legs in trousers. Thighs touch, and a cloth round each has to go between them.
const FREE: f64 = 0.010;

impl Between {
    /// `hips`: where the two thighs start; `faces` of the body.
    pub fn new(hips: [V; 2], faces: impl Iterator<Item = [V; 3]>) -> Option<Between> {
        let (mid, half) = (mul(add(hips[0], hips[1]), 0.5), (hips[0][0] - hips[1][0]).abs() / 2.);
        if half < 0.02 { return None }
        // The underside of the body between them: the lowest there is of what looks down.
        let top = faces.filter_map(|t| {
            let c = mul(add(add(t[0], t[1]), t[2]), 1. / 3.);
            let n = unit(cross(sub(t[1], t[0]), sub(t[2], t[0])));
            ((c[0] - mid[0]).abs() < half * 0.35 && (c[1] - mid[1]).abs() < half * 0.7 && c[2] < mid[2] && c[2] > mid[2] - half * 2.6 && n[2] < -0.6).then_some(c[2])
        }).fold(f64::MAX, f64::min);
        Some(Between { x: mid[0], top: if top < f64::MAX { top } else { mid[2] - half * 1.1 } })
    }

    /// How far a place is within what is kept free, metres; `from` where the cloth's fork is under the body.
    fn within(&self, p: V, from: f64, half: f64) -> f64 {
        let down = (self.top - from - p[2]) / 0.02;
        if down <= 0. { f64::MIN } else { half * down.min(1.) - (p[0] - self.x).abs() }
    }

    fn open(&self, p: V, d: f64, ease: f64, step: f64) -> f64 { d.max(self.within(p, ease * 0.6, step * 0.4)) }

    /// How far a place is within what is taken off a body between its legs: thighs that press on each other have one skin round both.
    pub fn slot(&self, p: V) -> f64 { self.within(p, 0., FREE) }

    /// What lies on a body moved off the middle between its legs by a little, for cloth to go between.
    pub fn clear(&self, at: &mut [[f32; 3]]) {
        for p in at { let k = self.within(wide(*p), 0., FREE); if k > 0. { p[0] += (k * (p[0] as f64 - self.x).signum()) as f32 } }
    }

    /// Whether a face goes from the one leg to the other under the body: the tail of a shirt, which goes with each of them in trousers.
    pub fn across(&self, t: [[f32; 3]; 3]) -> bool {
        let side = t.map(|p| p[0] as f64 > self.x);
        (side[0] != side[1] || side[1] != side[2]) && t.iter().all(|p| (p[2] as f64) < self.top - 0.004)
    }

    /// Such a tail slit up to the body, as wide as the two legs of what goes over it take there with their seam: `worn` tells the
    /// faces of it from the body's own.
    pub fn slit(&self, m: &Mesh, worn: &[u32]) -> Mesh {
        const WIDE: f64 = FREE * 1.6;
        let mut at = m.positions.to_vec();
        let mut tris = Vec::with_capacity(m.faces());
        let mut left: Vec<[u32; 3]> = Vec::new();
        for (t, v) in m.tris().enumerate() { if worn.get(t).is_some_and(|w| *w > 0) { left.push(v) } else { tris.push(v) } }
        while let Some(v) = left.pop() {
            let p = v.map(|v| wide(at[v as usize]));
            let (lo, hi) = (0..3).fold(([f64::MAX; 3], [f64::MIN; 3]), |(l, h), i| (std::array::from_fn(|k| l[k].min(p[i][k])), std::array::from_fn(|k| h[k].max(p[i][k]))));
            if lo[0] - self.x >= WIDE || hi[0] - self.x <= -WIDE || lo[2] >= self.top - 0.004 { tris.push(v); continue }
            let k = (0..3).max_by(|a, b| len(sub(p[(a + 1) % 3], p[*a])).total_cmp(&len(sub(p[(b + 1) % 3], p[*b])))).unwrap_or(0);
            if len(sub(p[(k + 1) % 3], p[k])) < 0.006 { continue }
            // Cut in two until it is small enough to tell.
            let mid = at.len() as u32;
            at.push(narrow(mul(add(p[k], p[(k + 1) % 3]), 0.5)));
            left.extend([[v[k], mid, v[(k + 2) % 3]], [mid, v[(k + 1) % 3], v[(k + 2) % 3]]]);
        }
        Mesh::from_triangles(at, &tris)
    }

    /// Kept on the side it is on.
    pub fn side(&self, p: &mut V, was: f64, least: f64) {
        if self.within(*p, 0., 1.) > 0. && (p[0] - self.x) * was.signum() < least { p[0] = self.x + least * was.signum() }
    }
}

/// An armhole: where a sleeve and the side of a body part, below the armpit. Without it a wide sleeve
/// and a straight side run into each other down to the elbow, like a robe's.
#[derive(Debug, Clone, Copy)]
pub struct Armhole {
    /// Where the two part, which way it goes on between them, and across it from the one to the other.
    at: V,
    down: V,
    over: V,
    long: f64,
}

/// What is kept free between the parts of a body in one garment.
#[derive(Debug, Clone, Default)]
pub struct Gaps {
    pub legs: Option<Between>,
    pub arms: Vec<Armhole>,
}

impl Armhole {
    /// `arm`: the shoulder, the elbow and the wrist; `off`: how far a place is off the body; `low`: how much lower than the armpit.
    pub fn new(arm: &[V; 3], off: &dyn Fn(V) -> f64, low: f64) -> Option<Armhole> {
        let along = unit(sub(arm[1], arm[0]));
        // An arm that hangs straight down has no room for one, and one held up needs none.
        if !(-0.93..=0.5).contains(&along[2]) { return None }
        let down = unit(add(along, [0., 0., -1.]));
        let over = unit(sub(along, [0., 0., -1.]));
        let long = len(sub(arm[1], arm[0]));
        let at = |i: usize| add(arm[0], mul(down, i as f64 * 0.004));
        let i = (5..(long / 0.004) as usize).find(|i| off(at(*i)) > low)?;
        Some(Armhole { at: at(i), down, over, long })
    }

    fn within(&self, p: V, half: f64) -> f64 {
        let d = sub(p, self.at);
        let s = dot(d, self.down);
        if s <= 0. || s > self.long || d[0].hypot(d[1]) > self.long { f64::MIN } else { half * (s / 0.02).min(1.) - dot(d, self.over).abs() }
    }
}

impl Gaps {
    /// The shell of a garment cut open between them; `d`: how far `p` is out of it.
    pub fn open(&self, p: V, d: f64, ease: f64, step: f64) -> f64 {
        let d = self.legs.map_or(d, |b| b.open(p, d, ease, step));
        self.arms.iter().fold(d, |d, a| d.max(a.within(p, step * 0.4)))
    }

    /// How much a point of the shell is smoothed: hardly in an armhole, which would sink.
    pub fn loose(&self, p: V) -> f64 { self.arms.iter().map(|a| (len(sub(p, a.at)) / 0.09).clamp(0.12, 1.)).fold(1., f64::min) }
}

/// The room a garment has round each place of a body.
pub struct Cutting {
    fit: Fit,
    limbs: Vec<Limb>,
    /// How high the shoulders are; None for what starts at the waist.
    top: Option<f64>,
    /// The way round the body from the chest down, a row each `step`.
    rows: Vec<Vec<[f64; 2]>>,
    low: f64,
    step: f64,
    /// How far along the arms and the legs it goes.
    ends: [f64; 2],
}

/// What of a body there is to measure.
pub struct Measure<'a> {
    pub arms: &'a [[V; 3]],
    pub legs: &'a [[V; 3]],
    pub sleeve: f64,
    pub leg: f64,
    /// How high the shoulders are, and where the garment ends below.
    pub top: Option<f64>,
    pub low: f64,
    /// The outside of all there is, and of it what is no arm.
    pub skin: &'a [V],
    pub trunk: &'a [V],
}

impl Cutting {
    pub fn new(fit: Fit, m: &Measure, step: f64) -> Cutting {
        let long = |l: &[V; 3]| len(sub(l[1], l[0])) + len(sub(l[2], l[1]));
        let mut limbs = Vec::new();
        // A sleeve is wide at its armhole and comes in to the elbow; of a loose shirt it goes down evenly to its cuff.
        for a in m.arms { limbs.extend(Limb::new(*a, 0.22, m.sleeve, fit.cuff * (1. + 1.5 * (1. - m.sleeve).max(0.)) * long(a) / 0.51, if fit.straight < 1. { 2 } else { 1 }, m.skin, None)) }
        let x = m.legs.iter().map(|l| l[0][0]).sum::<f64>() / m.legs.len().max(1) as f64;
        // A trouser leg is in to the knee and goes down from there nearly as wide; of a loose one it stays wide.
        for l in m.legs { limbs.extend(Limb::new(*l, 0.14, m.leg, fit.hem * long(l) / 0.835, if fit.straight < 1. { 2 } else { 1 }, m.skin, Some(x))) }
        let mut rows = Vec::new();
        if let (Some(top), true) = (m.top, fit.straight > 0.) {
            let scale = m.arms.first().map_or(1., |a| long(a) / 0.51);
            let chest = top - 0.115 * scale;
            let n = ((chest - m.low) / step).ceil().max(0.) as usize + 3;
            let mut of: Vec<Vec<[f64; 2]>> = vec![Vec::new(); n];
            for p in m.trunk { let i = ((chest - p[2]) / step).floor(); if i >= 0. && (i as usize) < n { of[i as usize].push([p[0], p[1]]) } }
            let mut have: Vec<[f64; 2]> = Vec::new();
            for own in of {
                // Drawn in a little with each row down where it is to follow the waist.
                if !have.is_empty() {
                    let c = have.iter().fold([0.; 2], |s, p| [s[0] + p[0], s[1] + p[1]]).map(|x| x / have.len() as f64);
                    let k = 1. - (1. - fit.straight) * 1.7 * step / scale;
                    have.iter_mut().for_each(|p| *p = [c[0] + (p[0] - c[0]) * k, c[1] + (p[1] - c[1]) * k]);
                }
                have.extend(own);
                have = hull(std::mem::take(&mut have));
                rows.push(have.clone());
            }
            return Cutting { fit, limbs, top: m.top, rows, low: chest, step, ends: [m.sleeve, m.leg] };
        }
        Cutting { fit, limbs, top: m.top, rows, low: 0., step, ends: [m.sleeve, m.leg] }
    }

    /// Where the sleeves part from the sides.
    pub fn armholes(&self, arms: &[[V; 3]], off: &dyn Fn(V) -> f64) -> Vec<Armhole> {
        if self.top.is_none() { return Vec::new() }
        arms.iter().filter_map(|a| Armhole::new(a, off, self.fit.ease * 0.25 + 0.007)).collect()
    }

    /// The cloth there is to spare in it.
    pub fn slack(&self, folds: f64) -> super::slack::Slack {
        let of = |leg: bool| -> Vec<[V; 3]> { self.limbs.iter().filter(|l| l.apart.is_some() == leg).map(|l| l.line).collect() };
        super::slack::Slack::new(&of(false), &of(true), self.ends, self.top.map(|t| [t - 0.42 * (t / 1.45), t]), folds * self.fit.spare)
    }

    /// Room off the body itself at a place.
    pub fn room(&self, p: V) -> f64 {
        let Some(top) = self.top else { return self.fit.ease };
        let x = ((top + 0.02 - p[2]) / 0.15).clamp(0., 1.);
        // Over a collar no less than the grid can tell from the gap behind it.
        let least = self.fit.ease.min(TOP.max(self.step * 0.95));
        least + (self.fit.ease - least) * x * x * (3. - 2. * x)
    }

    /// How far a place is out of what the cut adds to the body.
    pub fn off(&self, p: V) -> f64 {
        let mut d = self.limbs.iter().map(|l| l.off(p)).fold(f64::MAX, f64::min) - self.fit.ease * 0.6;
        let y = (self.low - p[2]) / self.step;
        if !self.rows.is_empty() && y >= 0. {
            let i = (y as usize).min(self.rows.len() - 1);
            let j = (i + 1).min(self.rows.len() - 1);
            let of = |i: usize| if self.rows[i].len() < 3 { f64::MAX } else { super::wear::from_loop([p[0], p[1]], &self.rows[i]) };
            let k = (y - i as f64).clamp(0., 1.);
            let (a, b) = (of(i), of(j));
            if a < f64::MAX && b < f64::MAX { d = d.min(a * (1. - k) + b * k - self.room(p)) }
        }
        d
    }
}
