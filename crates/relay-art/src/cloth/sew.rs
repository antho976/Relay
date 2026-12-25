//! Cloth sewn in folds (docs/ART.md, "Dressmaking"): pleats, gathers, ruffles, flounces, tiers and
//! puffs, along a line of a body or an edge of a garment. Nothing falls here. First comes the
//! smooth sheet the folds stand on: from its line down over all that is worn there, out by its
//! flare, along the floor where it is that long. Then each row of the cloth is folded across it:
//! how much longer the cloth is than the row says how deep its folds are, as it does in the hand.
//! A row's folds are worked out in the plane, where they are known not to cross, and tiers over
//! each other are lifted by what is under them, so cloth sewn like this never goes through itself.
//! It moves as the sheet its folds stand on does ([`Ride`]), and so it does not then either.

use super::pattern::Pattern;
use super::solve::*;
use super::{Fallen, Said};
use crate::recipe::{BoneRecipe, Cut, Fall, FigureRecipe, Sewing, Shape, Spot};
use crate::rig::moved::plain;
use crate::rig::{globals, Figure};
use crate::solid::Files;
use crate::star_lines::Look;
use rayon::prelude::*;
use relay_mesh::bvh::Bvh;
use std::f64::consts::{PI, TAU};
use std::sync::Arc;

/// What cloth may do along its line, and what each is.
pub const FOLDS: &[(&str, &str)] = &[
    ("gathered", "small folds at the seam that run into fewer, deeper ones"),
    ("knife", "pressed pleats that all lie one way"),
    ("box", "pressed pleats raised in pairs"),
    ("inverted", "pressed pleats that meet at the front of the cloth"),
    ("accordion", "a narrow zigzag, open to the hem"),
    ("flounce", "flat at the seam and full at the hem, as cut from a ring"),
    ("draped", "a few soft folds"),
    ("flat", "none"),
];
pub const HEMS: &[&str] = &["straight", "points", "scallops"];
/// Points round and down the sheet the folds stand on.
const ROUND: usize = 160;
/// The most points one may have: a number that asks for more is refused.
const MOST: usize = 160_000;
/// How often rows are put between those where a fold goes through the next one.
const CLOSER: usize = 4;
/// Points of a fold from one to the next.
const PER: usize = 16;

/// What folded cloth goes along with as it moves: the smooth sheet its folds stand on, of few points.
#[derive(Debug, Clone, Default, PartialEq, serde::Serialize, serde::Deserialize)]
pub struct Ride {
    pub at: Vec<[f32; 3]>,
    pub tris: Vec<[u32; 3]>,
    /// Along its line, where it is sewn on.
    pub held: Vec<u32>,
    /// It is on an arm.
    pub arm: bool,
    /// It goes round the body or a limb.
    pub round: bool,
    /// Its points in rows: from which of `at` on, how many there are round it and down, and whether it closes.
    pub grids: Vec<(u32, [u32; 2], bool)>,
    /// Each point of the cloth: on which of them, how far round and how far down, in their steps.
    pub on: Vec<(u32, [f32; 2])>,
}

impl Ride {
    /// Which of its points each point of the cloth goes along with, and by what share. Two folds over one place of the
    /// sheet have the same, whichever way the cloth goes there, and so stay on the sides of each other they are on.
    pub fn with(&self) -> Vec<Vec<(u32, f32)>> {
        self.on.par_iter().with_min_len(512).map(|(g, at)| {
            let (base, [nu, nv], closed) = self.grids[*g as usize];
            let cols = if closed { nu } else { nu + 1 };
            // Smooth from each to the next.
            let near = |x: f32, n: u32| -> [(i64, f32); 3] { let i = x.round().clamp(0., n as f32); let t = x - i; [(i as i64 - 1, 0.5 * (0.5 - t).powi(2)), (i as i64, 0.75 - t * t), (i as i64 + 1, 0.5 * (0.5 + t).powi(2))] };
            let mut out: Vec<(u32, f32)> = Vec::with_capacity(9);
            for (j, y) in near(at[1], nv) { for (i, x) in near(at[0], nu) {
                let i = if closed { i.rem_euclid(nu as i64) } else { i.clamp(0, nu as i64) } as u32;
                let k = base + j.clamp(0, nv as i64) as u32 * cols + i;
                match out.iter_mut().find(|o| o.0 == k) { Some(o) => o.1 += x * y, None => out.push((k, x * y)) }
            } }
            out
        }).collect()
    }
}

/// A number from 0 to 1 for a seed and a place in it.
fn roll(seed: u64, i: u64) -> f64 {
    let mut z = seed.wrapping_mul(0x9e37_79b9_7f4a_7c15).wrapping_add(i.wrapping_mul(0xbf58_476d_1ce4_e5b9)).wrapping_add(0x94d0_49bb_1331_11eb);
    z = (z ^ (z >> 30)).wrapping_mul(0xbf58_476d_1ce4_e5b9);
    z = (z ^ (z >> 27)).wrapping_mul(0x94d0_49bb_1331_11eb);
    ((z ^ (z >> 31)) >> 11) as f64 / (1u64 << 53) as f64
}

fn smooth(x: f64) -> f64 { let x = x.clamp(0., 1.); x * x * (3. - 2. * x) }

fn mix(a: V, b: V, t: f64) -> V { add(a, mul(sub(b, a), t)) }

// ------------------------------------------------------------------ where it goes

/// What a piece goes round: the middle of a limb or of the body, by metres along it.
struct Axis { at: Vec<V>, way: Vec<V>, x: Vec<V>, from: f64 }

const STEP: f64 = 0.005;

impl Axis {
    /// Through `p`, its first point `from` metres along it, and on past both ends.
    fn through(p: &[V], from: f64, to: f64) -> Axis {
        let mut far = vec![0.];
        for w in p.windows(2) { far.push(far[far.len() - 1] + len(sub(w[1], w[0]))) }
        let whole = far[far.len() - 1];
        let on = |s: f64| -> V {
            let k = far.partition_point(|x| *x <= s).clamp(1, far.len() - 1);
            mix(p[k - 1], p[k], (s - far[k - 1]) / (far[k] - far[k - 1]).max(1e-9))
        };
        let n = ((to - from) / STEP).ceil().max(2.) as usize;
        // Its bends are round.
        let soft = 0.02f64.min(whole * 0.1);
        let at: Vec<V> = (0..=n).map(|i| { let s = from + i as f64 * STEP; mul((-3..=3).fold([0.; 3], |a, k| add(a, on(s + k as f64 * soft / 3.))), 1. / 7.) }).collect();
        let way: Vec<V> = (0..=n).map(|i| unit(sub(at[(i + 1).min(n)], at[i.saturating_sub(1)]))).collect();
        // Its first way across is behind, turned no more than the axis itself does.
        let flat = |v: V, w: V| unit(sub(v, mul(w, dot(v, w))));
        let mut x = vec![flat(if way[0][1].abs() > 0.9 { [0., 0., 1.] } else { [0., 1., 0.] }, way[0])];
        for w in &way[1..] { x.push(flat(x[x.len() - 1], *w)) }
        Axis { at, way, x, from }
    }

    fn on(&self, s: f64) -> (V, V, V) {
        let i = ((s - self.from) / STEP).clamp(0., (self.at.len() - 1) as f64 - 1e-9);
        let (k, t) = (i as usize, i.fract());
        (mix(self.at[k], self.at[k + 1], t), unit(mix(self.way[k], self.way[k + 1], t)), unit(mix(self.x[k], self.x[k + 1], t)))
    }

    /// The way out of it at an angle.
    fn out(&self, a: f64, s: f64) -> V {
        let (_, w, x) = self.on(s);
        add(mul(x, a.cos()), mul(cross(w, x), a.sin()))
    }

    fn put(&self, a: f64, s: f64, r: f64) -> V { add(self.on(s).0, mul(self.out(a, s), r)) }

    /// A place by it: its angle, how far along and how far off.
    fn of(&self, p: V) -> [f64; 3] {
        let k = (0..self.at.len()).min_by(|a, b| len(sub(p, self.at[*a])).total_cmp(&len(sub(p, self.at[*b])))).unwrap_or(0);
        let s = self.from + k as f64 * STEP + dot(sub(p, self.at[k]), self.way[k]);
        let (c, w, x) = self.on(s);
        let d = sub(p, c);
        let d = sub(d, mul(w, dot(d, w)));
        [dot(d, cross(w, x)).atan2(dot(d, x)), s, len(d)]
    }
}

/// Which part of a body a line is on.
#[derive(Clone, Copy, PartialEq, Debug)]
enum Part { Trunk, Neck, Arm(f64), Leg(f64) }

struct Body<'a> { f: &'a Figure, names: Vec<String>, at: Vec<V> }

impl Body<'_> {
    fn bone(&self, n: &str) -> Option<V> { self.names.iter().position(|x| x == n).map(|i| self.at[i]) }

    fn line(&self, p: Part) -> Vec<V> {
        let s = |x: f64| if x < 0. { "r" } else { "l" };
        let of = |n: &[&str], side: &str| n.iter().filter_map(|n| self.bone(&format!("{n}{side}"))).collect::<Vec<V>>();
        match p {
            Part::Trunk => of(&["pelvis", "spine_01", "spine_03", "spine_05"], ""),
            Part::Neck => of(&["neck_01", "head"], ""),
            Part::Arm(x) => of(&["upperarm_", "lowerarm_", "hand_"], s(x)),
            Part::Leg(x) => of(&["thigh_", "calf_", "foot_"], s(x)),
        }
    }

    /// What `p` is on: the bones it is nearest to.
    fn part(&self, p: V) -> Part {
        let all = [Part::Trunk, Part::Neck, Part::Arm(1.), Part::Arm(-1.), Part::Leg(1.), Part::Leg(-1.)];
        let far = |q: Part| self.line(q).windows(2).map(|w| { let e = sub(w[1], w[0]); let t = (dot(sub(p, w[0]), e) / dot(e, e).max(1e-9)).clamp(0., 1.); len(sub(p, add(w[0], mul(e, t)))) }).fold(f64::MAX, f64::min);
        all.into_iter().min_by(|a, b| far(*a).total_cmp(&far(*b))).unwrap_or(Part::Trunk)
    }

    /// What is no farther than this from the middle of the neck.
    fn throat(&self, far: f64) -> Bvh {
        let (l, m) = (self.line(Part::Neck), self.f.mesh.triangulate());
        let k = if l.len() > 1 { len(sub(l[1], l[0])) / 0.12 } else { 1. };
        let near = |p: V| l.len() < 2 || { let w = unit(sub(l[1], l[0])); let d = sub(p, l[0]); len(sub(d, mul(w, dot(d, w)))) < far * k.clamp(0.5, 2.) };
        Bvh::new(m.tris().map(|t| t.map(|v| m.positions[v as usize])).filter(|t| t.iter().all(|p| near(wide(*p)))).collect())
    }

    /// The skin of a part and all that is worn on it. Of the trunk, without the arms past the shoulder: hands
    /// hang beside the hips.
    fn skin(&self, p: Part, arms: bool) -> Bvh {
        let mut on = vec![false; self.names.len()];
        let of = |n: &str| match p {
            Part::Arm(x) | Part::Leg(x) => n.ends_with(if x < 0. { "_r" } else { "_l" }) && if matches!(p, Part::Arm(_)) { ["upperarm", "lowerarm", "hand"].iter().any(|b| n.starts_with(b)) } else { ["thigh", "calf", "foot", "ball"].iter().any(|b| n.starts_with(b)) },
            _ => ["upperarm", "lowerarm", "hand"].iter().any(|b| n.starts_with(b)),
        };
        for j in 0..on.len() { on[j] = of(&self.names[j]) || self.f.joints[j].parent.is_some_and(|p| on[p]) }
        let limb = matches!(p, Part::Arm(_) | Part::Leg(_));
        let m = self.f.mesh.triangulate();
        let near = |v: u32| -> bool {
            let s = self.f.skin[v as usize].iter().filter(|x| on[x.0 as usize]).map(|x| x.1).sum::<f32>();
            if limb { return s > 0.35 }
            if arms || s < 0.5 { return true }
            // The ball of the shoulder is the trunk's.
            let q = wide(self.f.mesh.positions[v as usize]);
            let l = self.line(Part::Arm(q[0]));
            l.len() < 2 || dot(sub(q, l[0]), unit(sub(l[1], l[0]))) < 0.06
        };
        Bvh::new(m.tris().filter(|t| t.iter().all(|v| near(*v))).map(|t| t.map(|v| m.positions[v as usize])).collect())
    }
}

/// The smooth sheet folds stand on: rows from its line on, each of points evenly along it.
struct Sheet {
    /// `rows` of `ROUND` points, and one more where it does not close.
    at: Vec<Vec<V>>,
    out: Vec<Vec<V>>,
    /// How long each row is, and how far it is from the line.
    long: Vec<f64>,
    v: Vec<f64>,
    closed: bool,
    /// Round it and then down is the wrong way round for a face that looks out.
    turned: bool,
}

impl Sheet {
    fn new(rows: Vec<(f64, Vec<V>)>, closed: bool, from: &dyn Fn(V) -> V) -> Sheet {
        let mut s = Sheet { at: Vec::new(), out: Vec::new(), long: Vec::new(), v: Vec::new(), closed, turned: false };
        for (v, p) in rows {
            let n = p.len();
            let m = if closed { n } else { n - 1 };
            let mut far = vec![0.];
            for i in 0..m { far.push(far[i] + len(sub(p[(i + 1) % n], p[i]))) }
            let whole = far[m];
            let count = if closed { ROUND } else { ROUND + 1 };
            s.at.push((0..count).map(|i| {
                let d = whole * i as f64 / ROUND as f64;
                let k = far.partition_point(|x| *x <= d).clamp(1, m);
                mix(p[k - 1], p[k % n], (d - far[k - 1]) / (far[k] - far[k - 1]).max(1e-12))
            }).collect());
            s.long.push(whole);
            s.v.push(v);
        }
        let (rows, n) = (s.at.len(), s.at[0].len());
        let col = |j: usize, i: i64| if closed { s.at[j][i.rem_euclid(n as i64) as usize] } else { s.at[j][i.clamp(0, n as i64 - 1) as usize] };
        let mut wrong = 0i64;
        s.out = (0..rows).map(|j| (0..n as i64).map(|i| {
            let (a, b) = (sub(col(j, i + 1), col(j, i - 1)), sub(col((j + 1).min(rows - 1), i), col(j.saturating_sub(1), i)));
            let o = unit(cross(a, b));
            if dot(o, sub(col(j, i), from(col(j, i)))) < 0. { wrong += 1; mul(o, -1.) } else { wrong -= 1; o }
        }).collect()).collect();
        s.turned = wrong > 0;
        // Folds beside each other stand the same way.
        for _ in 0..3 {
            let was = s.out.clone();
            for (j, row) in s.out.iter_mut().enumerate() { for i in 0..n as i64 {
                let g = |j: usize, i: i64| if closed { was[j][i.rem_euclid(n as i64) as usize] } else { was[j][i.clamp(0, n as i64 - 1) as usize] };
                let u = add(add(g(j, i - 1), g(j, i + 1)), add(g(j.saturating_sub(1), i), g((j + 1).min(rows - 1), i)));
                row[i as usize] = unit(add(mul(g(j, i), 2.), u));
            } }
        }
        s
    }

    fn row(&self, v: f64) -> (usize, f64) {
        let k = self.v.partition_point(|x| *x <= v).clamp(1, self.v.len() - 1);
        (k - 1, ((v - self.v[k - 1]) / (self.v[k] - self.v[k - 1])).clamp(0., 1.))
    }

    fn long(&self, v: f64) -> f64 { let (k, t) = self.row(v); self.long[k] + (self.long[k + 1] - self.long[k]) * t }

    /// A place on it by its share of the way round, and the way out there.
    fn on(&self, u: f64, v: f64) -> (V, V) {
        let (k, t) = self.row(v);
        let n = self.at[0].len() as i64;
        let x = if self.closed { u.rem_euclid(1.) } else { u.clamp(0., 1.) } * ROUND as f64;
        let i = (x as i64).min(ROUND as i64 - 1);
        let f = x - i as f64;
        let w = [-f.powi(3) + 2. * f * f - f, 3. * f.powi(3) - 5. * f * f + 2., -3. * f.powi(3) + 4. * f * f + f, f.powi(3) - f * f];
        let g = |of: &Vec<V>, i: i64| if self.closed { of[i.rem_euclid(n) as usize] } else if i < 0 { sub(mul(of[0], 2.), of[1]) } else if i >= n { sub(mul(of[n as usize - 1], 2.), of[n as usize - 2]) } else { of[i as usize] };
        let row = |of: &Vec<V>| (0..4).fold([0.; 3], |s, k| add(s, mul(g(of, i - 1 + k as i64), w[k] / 2.)));
        (mix(row(&self.at[k]), row(&self.at[k + 1]), t), unit(mix(row(&self.out[k]), row(&self.out[k + 1]), t)))
    }
}

/// The lines a piece is sewn on: each its looks out of the body, and whether it closes. By the names a recipe gives.
fn lines(s: &Sewing, body: &Body) -> Result<Vec<(Vec<Look>, bool)>, String> {
    let bones = body.f.joints.iter().zip(&body.names).zip(&body.at).map(|((j, n), p)| BoneRecipe { name: n.clone(), parent: j.parent.map(|p| body.names[p].clone()), at: Spot::At(*p), rot: [0.; 3], socket: false, span: Default::default() }).collect();
    let r = FigureRecipe { bones, ..Default::default() };
    named(&r, &s.along).map_err(|e| e.to_string())
}

/// The same on a recipe's own bones, where a name that is wrong is told at once.
pub fn named(r: &FigureRecipe, along: &[String]) -> anyhow::Result<Vec<(Vec<Look>, bool)>> {
    let closes = |l: &[Look]| (0..3).all(|k| (l[0][k] - l[l.len() - 1][k]).abs() < 1e-4 && (l[0][k + 3] - l[l.len() - 1][k + 3]).abs() < 1e-4);
    if let [one] = along {
        // A bone or a place on one: right round it there.
        let bone = one.split([':', '+', '@']).next().unwrap_or(one);
        let is = |n: &str| r.bones.iter().any(|b| b.name == n);
        let ring = |at: &str| -> anyhow::Result<(Vec<Look>, bool)> { Ok((crate::star_lines::ring(&crate::star_lines::place(&r.bones, &if at.contains('@') { at.to_string() } else { format!("{at}@0") }, 0)?, 0., 0.), true)) };
        // A bone there is one of on each side: both.
        if !is(bone) && is(&format!("{bone}_l")) && is(&format!("{bone}_r")) && !crate::star_lines::is_ring(one) {
            return ["l", "r"].iter().map(|s| ring(&one.replacen(bone, &format!("{bone}_{s}"), 1))).collect();
        }
        if one.contains([':', '+', '@']) || is(bone) { return Ok(vec![ring(one)?]) }
        return Ok(crate::star_lines::seams(r, along)?.into_iter().map(|l| { let c = closes(&l); (l, c) }).collect());
    }
    Ok(vec![(crate::star_panel::drawn(r, along, false, "along=")?.into_iter().map(|l| l.0).collect(), false)])
}

/// How far out of a body the outermost thing is, by angle and by how far along it.
struct Hull { r: Vec<Vec<f64>>, from: f64 }

impl Hull {
    fn new(axis: &Axis, skin: &Bvh, from: f64, to: f64, reach: f64) -> Hull {
        let n = ((to - from) / STEP).ceil().max(1.) as usize + 1;
        let r: Vec<Vec<f64>> = (0..n).into_par_iter().map(|k| {
            let s = from + k as f64 * STEP;
            let (c, ..) = axis.on(s);
            let e: Vec<V> = (0..ROUND).map(|i| axis.out(i as f64 / ROUND as f64 * TAU, s)).collect();
            let r: Vec<f64> = e.iter().map(|e| skin.ray(narrow(add(c, mul(*e, reach))), narrow(mul(*e, -1.)), reach as f32).map_or(0., |h| reach - h.t as f64)).collect();
            // Cloth goes straight over a hollow: the hull of it, as seen along the axis.
            let pts: Vec<[f64; 2]> = r.iter().enumerate().filter(|(_, r)| **r > 0.).map(|(i, r)| { let (s, c) = (i as f64 / ROUND as f64 * TAU).sin_cos(); [c * r, s * r] }).collect();
            if pts.len() < 3 { return r }
            let h = super::wear::hull(pts);
            (0..ROUND).map(|i| {
                let (s, c) = (i as f64 / ROUND as f64 * TAU).sin_cos();
                // The hull's edge that way.
                (0..h.len()).filter_map(|k| {
                    let (a, b) = (h[k], h[(k + 1) % h.len()]);
                    let (e, den) = ([b[0] - a[0], b[1] - a[1]], c * (b[1] - a[1]) - s * (b[0] - a[0]));
                    if den.abs() < 1e-12 { return None }
                    let (t, u) = ((a[0] * e[1] - a[1] * e[0]) / den, (a[0] * s - a[1] * c) / den);
                    ((-1e-9..=1. + 1e-9).contains(&u) && t > 0.).then_some(t)
                }).fold(r[i], f64::max)
            }).collect()
        }).collect();
        // What is a step on the body is a slope to cloth, and it goes over each button at some way off.
        let mut o = Hull { r, from };
        for _ in 0..3 {
            let was = o.r.clone();
            o.r = (0..n).map(|k| (0..ROUND).map(|i| {
                let g = |k: usize, i: usize| was[k][i % ROUND];
                let (up, down) = (k.saturating_sub(1), (k + 1).min(n - 1));
                g(k, i).max((g(k, i) * 2. + g(up, i) + g(down, i) + g(k, i + 1) + g(k, i + ROUND - 1)) / 6.)
            }).collect()).collect();
        }
        o
    }

    /// How far it is round it at the most, between two places along it.
    fn widest(&self, from: f64, to: f64) -> f64 {
        let k = |s: f64| ((s - self.from) / STEP).round().clamp(0., (self.r.len() - 1) as f64) as usize;
        self.r[k(from)..=k(to)].iter().map(|r| r.iter().sum::<f64>() * TAU / ROUND as f64).fold(0., f64::max)
    }

    fn at(&self, a: f64, s: f64) -> f64 {
        let (x, y) = (a.rem_euclid(TAU) / TAU * ROUND as f64, ((s - self.from) / STEP).clamp(0., (self.r.len() - 1) as f64));
        let (i, k) = (x as usize, (y as usize).min(self.r.len().saturating_sub(2)));
        let (u, t) = (x - i as f64, y - k as f64);
        let g = |k: usize, i: usize| self.r[k.min(self.r.len() - 1)][i % ROUND];
        (g(k, i) * (1. - u) + g(k, i + 1) * u) * (1. - t) + (g(k + 1, i) * (1. - u) + g(k + 1, i + 1) * u) * t
    }
}

/// A line as angle, way along and way off its axis, as many places as a row has.
fn laid(axis: &Axis, p: &[V], closed: bool) -> Vec<[f64; 3]> {
    let mut q: Vec<[f64; 3]> = p.iter().map(|p| axis.of(*p)).collect();
    if !closed {
        for i in 1..q.len() { q[i][0] += ((q[i - 1][0] - q[i][0]) / TAU).round() * TAU }
        let mut far = vec![0.];
        for w in p.windows(2) { far.push(far[far.len() - 1] + len(sub(w[1], w[0]))) }
        let whole = far[far.len() - 1];
        return (0..=ROUND).map(|i| {
            let d = whole * i as f64 / ROUND as f64;
            let k = far.partition_point(|x| *x <= d).clamp(1, far.len() - 1);
            let t = (d - far[k - 1]) / (far[k] - far[k - 1]).max(1e-12);
            std::array::from_fn(|c| q[k - 1][c] + (q[k][c] - q[k - 1][c]) * t)
        }).collect();
    }
    q.iter_mut().for_each(|q| q[0] = q[0].rem_euclid(TAU));
    q.sort_by(|a, b| a[0].total_cmp(&b[0]));
    q.dedup_by(|a, b| (a[0] - b[0]).abs() < 1e-6);
    let n = q.len();
    (0..ROUND).map(|i| {
        let a = i as f64 / ROUND as f64 * TAU;
        let k = q.partition_point(|x| x[0] <= a);
        let (l, h) = (q[(k + n - 1) % n], q[k % n]);
        let wide = (h[0] - l[0]).rem_euclid(TAU).max(1e-9);
        let t = (a - l[0]).rem_euclid(TAU) / wide;
        [a, l[1] + (h[1] - l[1]) * t, l[2] + (h[2] - l[2]) * t]
    }).collect()
}

/// Where a line lies: on the outermost of what is worn there, eased.
fn drawn(l: &[Look], closed: bool, skin: &Bvh, reach: f64) -> Vec<V> {
    let mut p: Vec<V> = l.iter().take(l.len() - usize::from(closed)).filter_map(|q| {
        let (at, d) = ([q[0], q[1], q[2]], unit([q[3], q[4], q[5]]));
        let h = skin.ray(narrow(add(at, mul(d, reach))), narrow(mul(d, -1.)), reach as f32)?;
        Some(add(at, mul(d, reach - h.t as f64)))
    }).collect();
    let n = p.len();
    if n < 4 { return p }
    for _ in 0..4 {
        let was = p.clone();
        for i in 0..n {
            if !closed && (i == 0 || i == n - 1) { continue }
            p[i] = mul(add(add(was[(i + n - 1) % n], was[(i + 1) % n]), mul(was[i], 2.)), 0.25);
        }
    }
    p
}

/// How long a tier is, how far down its line the others start, and how far the whole goes.
struct Tiers { from: Vec<f64>, long: f64 }

fn tiers(s: &Sewing) -> Tiers {
    let apart = s.h / (s.tiers as f64 + s.lap * f64::from(u8::from(s.tiers > 1)));
    let long = if s.tiers > 1 { apart * (1. + s.lap) } else { s.h };
    Tiers { from: (0..s.tiers).map(|k| apart * k as f64).collect(), long }
}

/// How much longer it is at a share of the way round: behind, where that starts, and at its one side.
fn longer(s: &Sewing, u: f64, closed: bool) -> f64 {
    let back = if closed { (0.5 + 0.5 * (u * TAU).cos()).powf(1.5) } else { 0. };
    let side = if closed { 0.5 + 0.5 * (u * TAU).sin() } else { u };
    1. + (s.train * back + s.slant.abs() * if s.slant < 0. { 1. - side } else { side }) / s.h
}

/// How much more cloth there is than goes round, at least, anywhere below its seam.
fn spare(s: &Sewing) -> f64 { match s.folds.as_str() { "gathered" => 1.75, "draped" => 1.25, "accordion" => 1.25, "knife" | "box" | "inverted" => 1.1, _ => 1. } }

/// How much cloth there is for a seam so long, to go over a body so far round.
fn cloth_for(s: &Sewing, seam: f64, body: f64) -> f64 { (seam * s.full).max(body * spare(s)) }

/// The sheet for one line.
#[allow(clippy::too_many_arguments)]
fn sheet(s: &Sewing, line: &[V], closed: bool, part: Part, body: &Body, skin: &Bvh, gap: f64, floor: Option<f64>) -> Result<Sheet, String> {
    let limb = matches!(part, Part::Arm(_) | Part::Leg(_));
    let reach = if limb { 0.3 } else { 1. };
    let most = (0..=ROUND).map(|i| longer(s, i as f64 / ROUND as f64, closed)).fold(1., f64::max);
    let (long, spread) = (s.h * most, line.iter().fold((f64::MAX, f64::MIN), |(a, b), p| (a.min(p[2]), b.max(p[2]))));
    let middle = mul(line.iter().fold([0.; 3], |a, p| add(a, *p)), 1. / line.len() as f64);
    let axis = if limb {
        let mut p = body.line(part);
        if p.len() < 2 { return Err("this limb has too few bones to go along".into()) }
        if s.up { p.reverse() }
        let whole: f64 = p.windows(2).map(|w| len(sub(w[1], w[0]))).sum();
        Axis::through(&p, -0.2, whole + long + 0.2)
    } else {
        // Straight down the middle of what it goes round.
        let c = if closed { middle } else { body.line(Part::Trunk).first().copied().unwrap_or(middle) };
        let c = [c[0], c[1], middle[2]];
        let down = [0., 0., if s.up { 1. } else { -1. }];
        let off = spread.1 - spread.0;
        Axis::through(&[c, add(c, mul(down, long + off + 1.))], -off - s.head.max(s.band) - 0.1, long + off + 0.1)
    };
    let top = laid(&axis, line, closed);
    let (lo, hi) = top.iter().fold((f64::MAX, f64::MIN), |(a, b), q| (a.min(q[1]), b.max(q[1])));
    let hull = Hull::new(&axis, skin, lo - s.head.max(s.band) - 0.02, hi + long + 0.02, reach);
    let gap = gap + s.out;
    let rows = (long / 0.006).ceil().clamp(6., 260.) as usize;
    let dv = long / rows as f64;
    // No wider at its foot than leaves cloth for folds there.
    let flare = if s.free && closed && !matches!(s.folds.as_str(), "flat" | "flounce") {
        let round = |p: &[V]| -> f64 { (0..p.len()).map(|i| len(sub(p[(i + 1) % p.len()], p[i]))).sum() };
        let seam = round(line);
        let most = cloth_for(s, seam, hull.widest(hi, hi + long)) / spare(s);
        s.flare.min((most - seam) / TAU / s.h).max(0.02)
    } else { s.flare };
    let ground = floor.filter(|_| !limb && !s.up).map(|z| -(z + gap) );
    // Down a column: which way it goes by itself, and along the body where that would take it in.
    let run = |[a, s0, r0]: [f64; 3], n: usize, dir: f64| -> Vec<[f64; 2]> {
        let mut p = [s0, r0.max(hull.at(a, s0)) + gap];
        let mut out = vec![p];
        for k in 0..n {
            let v = (k as f64 + 0.5) * dv;
            // A band lies flat.
            let lean = if dir < 0. && s.head <= 0. { 0. } else { flare.atan() + s.stand.to_radians() * if dir > 0. { (-v / (s.h * 0.45)).exp() } else { 1. } };
            let mut q = [p[0] + dv * lean.cos() * dir, p[1] + dv * lean.sin()];
            // Where the floor is, in metres along the axis.
            let most = ground.map_or(f64::MAX, |g| g + axis.on(0.).0[2]);
            if q[0] > most { q = [most.max(p[0]), 0.]; q[1] = p[1] + (dv * dv - (q[0] - p[0]).powi(2)).max(0.).sqrt() }
            else if q[1] < hull.at(a, q[0]) + gap {
                let to = |x: f64| { let at = p[0] + dv * x * dir; [at, (hull.at(a, at) + gap).max(p[1])] };
                let (mut l, mut h) = (0., 1.);
                for _ in 0..18 { let m = (l + h) / 2.; let t = to(m); if (t[0] - p[0]).hypot(t[1] - p[1]) < dv { l = m } else { h = m } }
                q = to(l);
            }
            p = q;
            out.push(p);
        }
        out
    };
    let mut cols: Vec<Vec<[f64; 2]>> = top.par_iter().map(|q| run(*q, rows, 1.)).collect();
    // Beside each other they are as far out, or nearly: a step from one to the next would be a crease.
    let m = cols.len();
    for _ in 0..16 {
        let was = cols.clone();
        for i in 0..m {
            if !closed && (i == 0 || i == m - 1) { continue }
            for k in 0..=rows { cols[i][k][1] = was[i][k][1].max((was[(i + m - 1) % m][k][1] + was[(i + 1) % m][k][1]) / 2.) }
        }
    }
    let mut all: Vec<(f64, Vec<V>)> = (0..=rows).map(|k| (k as f64 * dv, top.iter().zip(&cols).map(|(q, c)| axis.put(q[0], c[k][0], c[k][1])).collect())).collect();
    if s.head.max(s.band) > 0. {
        let n = (s.head.max(s.band) / dv).ceil().max(2.) as usize;
        let up: Vec<Vec<[f64; 2]>> = top.iter().map(|q| run(*q, n, -1.)).collect();
        for k in 1..=n { all.insert(0, (-(k as f64) * dv, top.iter().zip(&up).map(|(q, c)| axis.put(q[0], c[k][0], c[k][1])).collect())) }
    }
    Ok(Sheet::new(all, closed, &|p| { let [_, s, _] = axis.of(p); axis.on(s).0 }))
}

/// The sheet between two rings on one limb, standing off it between them.
fn puffed(s: &Sewing, [a, b]: [&[V]; 2], part: Part, body: &Body, skin: &Bvh, other: &Bvh, gap: f64) -> Result<(Sheet, f64), String> {
    let p = body.line(part);
    if p.len() < 2 || !matches!(part, Part::Arm(_) | Part::Leg(_)) { return Err("a puff goes along an arm or a leg: from one place on it to another".into()) }
    let whole: f64 = p.windows(2).map(|w| len(sub(w[1], w[0]))).sum();
    let axis = Axis::through(&p, -0.2, whole + 0.2);
    let (mut a, mut b) = (laid(&axis, a, true), laid(&axis, b, true));
    let mean = |q: &[[f64; 3]], k: usize| q.iter().map(|q| q[k]).sum::<f64>() / q.len() as f64;
    if mean(&a, 1) > mean(&b, 1) { std::mem::swap(&mut a, &mut b) }
    let apart = mean(&b, 1) - mean(&a, 1);
    if apart < 0.015 { return Err("its two ends are at the same place: to= is farther along the limb than where it starts".into()) }
    let (lo, hi) = a.iter().chain(&b).fold((f64::MAX, f64::MIN), |(l, h), q| (l.min(q[1]), h.max(q[1])));
    let hull = Hull::new(&axis, skin, lo - 0.02, hi + 0.02, 0.3);
    let gap = gap + s.out;
    // It can stand no farther off than there is cloth to go round it.
    let round = TAU * (mean(&a, 2).max(mean(&b, 2)) + gap);
    let bulge = if s.bulge > 0. { s.bulge } else { (apart * 0.42).min(0.07) }.min((round * s.full * 0.93 - round) / TAU).max(0.);
    let sag = unit([0., 0., -1.]);
    let rows = ((apart + bulge * 2.) / 0.005).ceil().clamp(12., 200.) as usize;
    let cols: Vec<Vec<V>> = (0..ROUND).into_par_iter().map(|i| {
        let (a, b) = (a[i], b[i]);
        let at = |x: f64| -> V {
            let (s, r) = (a[1] + (b[1] - a[1]) * x, a[2] + (b[2] - a[2]) * x);
            let up = (PI * x).sin().max(0.).powf(0.62);
            let r = r.max(hull.at(a[0], s)) + gap;
            // Against the body beside it, it is pressed flat.
            let (c, e) = (axis.on(s).0, axis.out(a[0], s));
            let free = other.ray(narrow(add(c, mul(e, r))), narrow(e), bulge as f32 + 0.02).map_or(bulge, |h| (h.t as f64 - 0.012).clamp(0., bulge));
            let (_, w, _) = axis.on(s);
            let low = sub(sag, mul(w, dot(sag, w)));
            add(axis.put(a[0], s, r + free * up), mul(low, bulge * 0.22 * up * (free / bulge.max(1e-9))))
        };
        // Evenly along it.
        let fine: Vec<V> = (0..=rows * 4).map(|k| at(k as f64 / (rows * 4) as f64)).collect();
        let mut far = vec![0.];
        for w in fine.windows(2) { far.push(far[far.len() - 1] + len(sub(w[1], w[0]))) }
        (0..=rows).map(|k| {
            let d = far[far.len() - 1] * k as f64 / rows as f64;
            let j = far.partition_point(|x| *x <= d).clamp(1, far.len() - 1);
            mix(fine[j - 1], fine[j], (d - far[j - 1]) / (far[j] - far[j - 1]).max(1e-12))
        }).collect()
    }).collect();
    let long = cols.iter().map(|c| c.windows(2).map(|w| len(sub(w[1], w[0]))).sum::<f64>()).sum::<f64>() / ROUND as f64;
    let rows = (0..=rows).map(|k| (long * k as f64 / rows as f64, cols.iter().map(|c| c[k]).collect())).collect();
    Ok((Sheet::new(rows, true, &|p| { let [_, s, _] = axis.of(p); axis.on(s).0 }), long))
}

// ------------------------------------------------------------------ the folds

/// Rows of folded cloth: where each of its points is along the row, a share of it, how far out of the sheet, and
/// where on the flat cloth.
struct Folded { s: Vec<Vec<f64>>, h: Vec<Vec<f64>>, w: Vec<Vec<f64>>, /** The middle of each pleat's own face, along the cloth. */ faces: Vec<f64> }

/// How a row's folds are asked for.
struct Row { v: f64, long: f64, cloth: f64, /** How much of its folds are the small ones by a seam. */ small: f64 }

/// Soft folds: the way the cloth is turned goes to and fro along it, so far that it is as long as it is. `n` of them round it.
fn waves(rows: &[Row], n: usize, uneven: f64, seed: u64, closed: bool, stops: &[f64]) -> Result<Folded, String> {
    let m = n * PER;
    // Each fold as wide as it came out, and as deep.
    let wide: Vec<f64> = (0..n).map(|i| 1. + uneven * 0.9 * (roll(seed, i as u64) - 0.5)).collect();
    let deep: Vec<f64> = (0..n).map(|i| 1. + uneven * 0.7 * (roll(seed ^ 0x51, i as u64) - 0.5)).collect();
    let lean: Vec<f64> = (0..n).map(|i| uneven * 1.1 * (roll(seed ^ 0xa3, i as u64) - 0.5)).collect();
    // How far down it is a fold at all: some of them end in the cloth.
    let ends: Vec<f64> = (0..n).map(|i| if roll(seed ^ 0x77, i as u64) < uneven * 0.3 { 0.25 } else { 1. }).collect();
    let all: f64 = wide.iter().sum();
    let mut from = vec![0.];
    wide.iter().for_each(|w| from.push(from[from.len() - 1] + w / all));
    let mut share: Vec<f64> = (0..=m).map(|j| j as f64 / m as f64).collect();
    // A corner of its hem is a point of the cloth.
    for x in stops { let k = (x * m as f64).round() as usize; if k > 0 && k < m { share[k] = *x } }
    let place: Vec<(usize, f64)> = share.iter().map(|x| { let k = from.partition_point(|f| *f <= *x).clamp(1, n); (k - 1, ((x - from[k - 1]) / (from[k] - from[k - 1])).clamp(0., 1.)) }).collect();
    let round = |of: &[f64], k: usize, t: f64| { let at = |k: i64| if closed { of[k.rem_euclid(n as i64) as usize] } else { of[k.clamp(0, n as i64 - 1) as usize] }; let x = t - 0.5; let (a, b) = if x < 0. { (at(k as i64 - 1), at(k as i64)) } else { (at(k as i64), at(k as i64 + 1)) }; a + (b - a) * smooth(x.rem_euclid(1.)) };
    let last = rows.iter().map(|r| r.v).fold(1e-9, f64::max);
    let made: Vec<Result<[Vec<f64>; 3], String>> = rows.par_iter().map(|r| {
        let w: Vec<f64> = share.iter().map(|x| x * r.cloth).collect();
        let ratio = r.long / r.cloth;
        if ratio >= 0.9995 { return Ok([share.clone(), vec![0.; m + 1], w]) }
        let x = (r.v / last).clamp(0., 1.);
        let turn: Vec<f64> = place.iter().map(|(k, t)| {
            let phase = TAU * t;
            let own = round(&deep, *k, *t) * (1. - (1. - ends[*k]) * smooth(x * 1.4));
            // Three small ones for each large one at the seam, their depths each its own.
            let kind = |i: u64| 0.75 + 0.5 * roll(seed ^ i, (*k * 3) as u64 + (t * 3.) as u64);
            own * (1. - r.small) * phase.sin() + r.small * kind(0x19) * (3. * phase).sin() + 0.35 * r.small * (1. - r.small) * (2. * phase + 1.).sin()
        }).collect();
        const T: f64 = 1.95;
        let go = |k: f64| -> Vec<f64> { turn.iter().map(|x| T * (x * k / T).tanh()).collect() };
        let step = |a: &[f64], f: fn(f64) -> f64| -> Vec<f64> { (0..m).map(|j| (f(a[j]) + f(a[j + 1])) / 2. * (share[j + 1] - share[j])).collect() };
        let (mut l, mut h) = (0., 40.);
        if step(&go(h), f64::cos).iter().sum::<f64>() > ratio { return Err(format!("{:.1} times its line's length is more cloth than folds like these take: full={:.1} at most, or pleats", 1. / ratio, 1. / step(&go(h), f64::cos).iter().sum::<f64>())) }
        for _ in 0..22 { let k = (l + h) / 2.; if step(&go(k), f64::cos).iter().sum::<f64>() > ratio { l = k } else { h = k } }
        let a = go((l + h) / 2.);
        let mut at = vec![0.];
        step(&a, f64::cos).iter().for_each(|d| at.push(at[at.len() - 1] + d));
        let mut up = vec![0.];
        step(&a, f64::sin).iter().for_each(|d| up.push(up[up.len() - 1] + d));
        // Each fold ends where it began, on the sheet.
        let foot: Vec<f64> = (0..=n).map(|k| { let j = place.iter().position(|p| p.0 == k && p.1 >= 0. || p.0 > k).unwrap_or(m); up[j] }).collect();
        let mut up: Vec<f64> = place.iter().zip(&up).map(|((k, t), u)| u - foot[*k] - (foot[k + 1] - foot[*k]) * t).collect();
        let low: Vec<f64> = (0..n).map(|k| place.iter().zip(&up).filter(|(p, _)| p.0 == k).map(|(_, u)| *u).fold(0., f64::min)).collect();
        place.iter().zip(&mut up).for_each(|((k, t), u)| { *u -= round(&low, *k, *t).min(low[*k]); });
        let whole = at[m];
        // A fold hangs over to one side.
        let s: Vec<f64> = at.iter().zip(&up).zip(&place).map(|((s, u), (k, t))| s / whole + u * round(&lean, *k, *t) * (1. - r.small) * smooth(x * 2.) * r.cloth / r.long).collect();
        Ok([s, up.iter().map(|u| u * r.cloth).collect(), w])
    }).collect();
    let mut o = Folded { s: Vec::new(), h: Vec::new(), w: Vec::new(), faces: Vec::new() };
    for r in made { let [s, h, w] = r?; o.s.push(s); o.h.push(h); o.w.push(w) }
    Ok(o)
}

/// Pressed folds. Each is a line of creases, the cloth between two of them straight: as wide a part shows as they lie
/// apart, and what is over goes back under it. Down to where they are sewn they are shut; below, each opens as far as the
/// sheet widens, which for a strip of a known length is one angle.
struct Pleats { n: usize, kind: Kind, gap: f64, /** How high the shut layers stand. */ high: f64, soft: f64 }

#[derive(Clone, Copy, PartialEq)]
enum Kind { Knife, Box, Accordion }

fn pleats(rows: &[Row], sewn: f64, p: &Pleats, uneven: f64, seed: u64) -> Folded {
    let n = p.n;
    let at_sewn = rows.iter().rev().find(|r| r.v <= sewn + 1e-9).unwrap_or(&rows[0]);
    // The strips of one pleat for a row it is shut in, that is so far from the next: what shows and what goes back; of a box also what is behind.
    let strips = |apart: f64, cloth: f64| -> [f64; 3] {
        match p.kind {
            Kind::Accordion => [cloth / 2., cloth / 2., 0.],
            Kind::Box => { let d = ((cloth - apart) / 4.).min(apart * (1. - p.gap) * 0.498); [apart * (1. - p.gap), d, apart * p.gap + 2. * d] }
            Kind::Knife => {
                // As flat as its layers let it be.
                let (mut l, mut h) = (p.high.min(cloth * 0.24), cloth / 2.);
                let f = |r: f64| ((cloth - r).powi(2) - p.high.powi(2)).max(0.).sqrt() - (r * r - p.high.powi(2)).max(0.).sqrt();
                if f(l) < apart { return [cloth - l, l, 0.] }
                for _ in 0..40 { let m = (l + h) / 2.; if f(m) > apart { l = m } else { h = m } }
                [cloth - l, l, 0.]
            }
        }
    };
    let whole = at_sewn.cloth / n as f64;
    let kept = strips(at_sewn.long / n as f64, whole);
    let last = rows.last().map_or(1., |r| r.v);
    // As many points on a strip in every row.
    let many = { let [f, b, back] = kept; if p.kind == Kind::Box { vec![f, b, back, b] } else { vec![f, b] } }.iter().map(|m| ((m / 0.008).ceil() as usize).clamp(1, 7)).collect::<Vec<_>>();
    let mut o = Folded { s: Vec::new(), h: Vec::new(), w: Vec::new(), faces: (0..n).map(|i| i as f64 * whole + kept[0] / 2.).collect() };
    for r in rows {
        let open = r.v > sewn + 1e-9;
        let [f, b, back] = if open { kept } else { strips(r.long / n as f64, whole) };
        // No two open quite alike.
        let loose = if open { ((r.v - sewn) / (last - sewn).max(1e-6)).min(1.) * uneven } else { 0. };
        let mut apart: Vec<f64> = (0..n).map(|i| 1. + loose * 0.5 * (roll(seed, i as u64) - 0.5)).collect();
        let sum: f64 = apart.iter().sum();
        apart.iter_mut().for_each(|a| *a *= r.long / sum);
        if p.kind == Kind::Box {
            let (mean, low) = (r.long / n as f64, apart.iter().copied().fold(f64::MAX, f64::min));
            let k = ((mean - back * 1.005) / (mean - low).max(1e-9)).clamp(0., 1.);
            apart.iter_mut().for_each(|a| *a = mean + (*a - mean) * k);
        }
        let (mut s, mut h, mut w) = (Vec::new(), Vec::new(), Vec::new());
        let mut from = [0., 0.];
        let mut creases: Vec<([f64; 2], f64)> = Vec::new();
        let mut next: Vec<(usize, f64)> = Vec::new();
        for apart in &apart {
            // The creases of this one, along the row and out, and how far along the cloth.
            let c: Vec<([f64; 2], f64)> = match p.kind {
                Kind::Knife | Kind::Accordion => {
                    let flat = |x: f64, h: f64| (x * x - h * h).max(0.).sqrt();
                    let least = p.high.min(b * 0.98);
                    let shut = |h: f64| flat(f, h) - flat(b, h);
                    let (hi, back) = if p.kind == Kind::Knife && *apart <= shut(b) {
                        let (mut l, mut h) = (least, b);
                        for _ in 0..40 { let m = (l + h) / 2.; if shut(m) < *apart { l = m } else { h = m } }
                        ((l + h) / 2., true)
                    } else {
                        let (mut l, mut h) = (0., b.min(f));
                        for _ in 0..40 { let m = (l + h) / 2.; if flat(f, m) + flat(b, m) > *apart { l = m } else { h = m } }
                        ((l + h) / 2., false)
                    };
                    let x = flat(f, hi);
                    vec![([0., hi], 0.), ([x, 0.], f), ([if back { x - flat(b, hi) } else { x + flat(b, hi) }, hi], f + b)]
                }
                Kind::Box => {
                    let over = (f + back - apart) / 2.;
                    let hi = (b * b - over * over).max(0.).sqrt().max(p.high.min(b * 0.98));
                    vec![([0., hi], 0.), ([f, hi], f), ([f - over, 0.], f + b), ([f - over + back, 0.], f + b + back), ([*apart, hi], f + 2. * b + back)]
                }
            };
            let k = apart / (c[c.len() - 1].0[0] - c[0].0[0]);
            creases.extend(c[..c.len() - 1].iter().map(|(q, l)| ([from[0] + q[0] * k, q[1]], from[1] + l)));
            // Two that open unlike meet at one height.
            next.push((creases.len(), c[c.len() - 1].0[1]));
            from = [from[0] + apart, from[1] + c[c.len() - 1].1];
        }
        let count = creases.len();
        next.iter().for_each(|(i, high)| creases[i % count].0[1] = *high);
        for i in 0..count {
            let round = |i: usize, turns: f64| { let (q, l) = creases[i]; ([q[0] + turns * r.long, q[1]], l + turns * from[1]) };
            let a = creases[i];
            let before = if i == 0 { round(count - 1, -1.) } else { creases[i - 1] };
            let b = if i + 1 == count { round(0, 1.) } else { creases[i + 1] };
            let ([l, m], along) = ([a.1 - before.1, b.1 - a.1], |q: ([f64; 2], f64), t: f64| [a.0[0] + (q.0[0] - a.0[0]) * t, a.0[1] + (q.0[1] - a.0[1]) * t]);
            let cut = p.soft.min(l.min(m) * 0.35);
            let (x, y) = (along(before, cut / l), along(b, cut / m));
            let mut put = |q: [f64; 2], c: f64| { s.push(q[0]); h.push(q[1]); w.push(c) };
            put(x, a.1 - cut);
            put([(x[0] + y[0]) / 4. + a.0[0] / 2., (x[1] + y[1]) / 4. + a.0[1] / 2.], a.1);
            put(y, a.1 + cut);
            // A wide strip is a little round: out where it shows. Round a hip straight ones would cut into each other.
            let (strip, own) = (i % many.len(), many[i % many.len()]);
            for j in 1..=own {
                let t = j as f64 / (own + 1) as f64;
                let t = cut / m + (1. - 2. * cut / m) * t;
                let q = along(b, t);
                let bow = if strip == 0 && open { m * 0.05 * (PI * t).sin() } else { 0. };
                put([q[0], q[1] + bow], a.1 + m * t);
            }
        }
        // The first crease again, where the last one ends.
        s.push(s[0] + r.long); h.push(h[0]); w.push(w[0] + from[1]);
        o.s.push(s.into_iter().map(|x| x / r.long).collect());
        o.h.push(h);
        o.w.push(w);
    }
    o
}

// ------------------------------------------------------------------ made

/// How cloth of this kind folds by itself: how wide a fold it takes.
fn natural(f: &Fall) -> f64 { 2.6 * (f.fabric.bend / (f.fabric.weight * 9.81)).cbrt() }

pub fn sewn(f: &Fall, files: &Files) -> Result<Fallen, String> {
    let t0 = std::time::Instant::now();
    let Cut::Sewn(s) = &f.cut else { return Err("this is no cloth sewn in folds".into()) };
    let on = f.on.first().ok_or("say who wears it: on=f, a Figure")?;
    let fig = super::wear::figure(on, files)?.ok_or("it finds its place by the body's bones: on= is a Figure")?;
    let g = globals(&fig.joints, &fig.rest());
    let body = Body { f: &fig, names: fig.joints.iter().map(|j| plain(&j.name)).collect(), at: g.iter().map(|g| wide(g.t)).collect() };
    let size = body.bone("head").map_or(1., |h| (h[2] / 1.545).clamp(0.2, 4.));
    let gap = f.gap + 0.0005;
    let mut out = Pattern::default();
    let mut ride = Ride::default();
    // ---- its lines, each as places on what is worn there
    type Line = (Vec<V>, bool, Part, Sewing, Option<Vec<V>>);
    let mut all: Vec<Line> = Vec::new();
    if let Some(edge) = &s.edge {
        let of = super::fall_of(edge).ok_or("frill() is for a garment, cloth.wear(..)")?;
        let made = super::fallen(of, files)?;
        let p = &made.pattern;
        let name = &s.along[0];
        let found: Vec<_> = p.lines.iter().filter(|l| l.0 == name && l.1.len() > 3).collect();
        if found.is_empty() { return Err(format!("this garment has no edge named {name:?}; it has {}", super::names(p))) }
        for (_, l, closed) in found {
            let on: std::collections::HashSet<u32> = l.iter().copied().collect();
            let at: Vec<V> = l.iter().map(|v| p.at[*v as usize]).collect();
            let middle = mul(at.iter().fold([0.; 3], |a, p| add(a, *p)), 1. / at.len() as f64);
            let part = body.part(middle);
            // Away from the garment.
            let away = p.tris.iter().filter(|t| t.iter().filter(|v| on.contains(v)).count() == 2).fold([0.; 3], |a, t| {
                let (e, o): (Vec<u32>, Vec<u32>) = t.iter().partition(|v| on.contains(v));
                add(a, sub(mul(add(p.at[e[0] as usize], p.at[e[1] as usize]), 0.5), p.at[o[0] as usize]))
            });
            let axis = body.line(part);
            let down = if matches!(part, Part::Trunk | Part::Neck) || axis.len() < 2 { [0., 0., -1.] } else { sub(axis[axis.len() - 1], axis[0]) };
            all.push((at, *closed, part, Sewing { up: dot(away, down) < 0., ..(**s).clone() }, None));
        }
    } else {
        for (l, closed) in lines(s, &body)? {
            let middle = mul(l.iter().fold([0.; 3], |a, p| add(a, [p[0], p[1], p[2]])), 1. / l.len() as f64);
            let part = body.part(middle);
            let reach = if matches!(part, Part::Trunk) { 1. } else { 0.3 };
            let mut skin = body.skin(part, false);
            // A strip round a neck lies on the neck, though the shoulders come as high.
            if s.folds == "flat" && s.h < 0.06 && matches!(part, Part::Neck) { skin = body.throat(0.105) }
            let p = drawn(&l, closed, &skin, reach);
            if p.len() < 4 { return Err(format!("the line it is sewn on finds nothing to lie on: {} should be on the body", s.along.join(", "))) }
            let to = match &s.to {
                None => None,
                Some(to) => {
                    let ends = lines(&Sewing { along: vec![to.clone()], ..(**s).clone() }, &body)?;
                    // On the same limb.
                    let near = |e: &(Vec<Look>, bool)| len(sub(mul(e.0.iter().fold([0.; 3], |a, p| add(a, [p[0], p[1], p[2]])), 1. / e.0.len() as f64), middle));
                    let e = ends.into_iter().filter(|e| e.1).min_by(|a, b| near(a).total_cmp(&near(b))).ok_or_else(|| format!("to={to:?} is no ring round a limb"))?;
                    Some(drawn(&e.0, true, &skin, reach))
                }
            };
            all.push((p, closed, part, (**s).clone(), to));
        }
    }
    // Under a skirt there are two legs, and round it one line.
    let rings: Vec<(V, f64)> = all.iter().map(|(l, ..)| { let c = mul(l.iter().fold([0.; 3], |a, p| add(a, *p)), 1. / l.len() as f64); (c, l.iter().map(|p| len(sub(*p, c))).sum::<f64>() / l.len() as f64) }).collect();
    let mut k = 0;
    all.retain(|(_, closed, ..)| { k += 1; let (c, r) = rings[k - 1]; !closed || !rings[..k - 1].iter().any(|(o, q)| len(sub(*o, c)) < r.min(*q) * 0.5 && (r - q).abs() < r * 0.2) });
    for (which, (line, closed, part, s, to)) in all.into_iter().enumerate() {
        let seed = f.seed.wrapping_add(which as u64 * 977);
        let arms = matches!(part, Part::Neck) && s.h < 0.5 * size;
        let skin = if s.folds == "flat" && s.h < 0.06 && matches!(part, Part::Neck) { body.throat(0.105) } else { body.skin(part, arms) };
        let mut s = s;
        let mut pressed = matches!(s.folds.as_str(), "knife" | "box" | "inverted" | "accordion");
        let sheet = match &to {
            Some(to) => {
                let other = body.skin(Part::Trunk, false);
                let (sheet, long) = puffed(&s, [&line, to], part, &body, &skin, &other, gap)?;
                (s.h, s.tiers, s.head, pressed) = (long, 1, 0., false);
                sheet
            }
            None => sheet(&s, &line, closed, part, &body, &skin, gap, f.floor)?,
        };
        let ends = to.is_some();
        let own = if s.wide > 0. { s.wide } else { let usual = match s.folds.as_str() { "knife" | "box" | "inverted" => (s.h * 0.35).clamp(0.012, 0.04), "accordion" => (s.h * 0.2).clamp(0.006, 0.014), "draped" => natural(f) * 2.2, _ => (natural(f) * (1. + s.h * 0.9)).min(s.h * 0.75 + 0.008) }; usual * size.sqrt() };
        let t = tiers(&s);
        // From the inside out: each is lifted by what of the others is under it.
        let mut lift: Vec<(f64, f64)> = Vec::new();
        let base = out.at.len();
        let mut at_uv: Vec<[f64; 2]> = Vec::new();
        // Of the tier that is being laid: rows it has besides its own, and how often it was laid again for them.
        let (mut besides, mut again): (Vec<f64>, usize) = (Vec::new(), 0);
        let mut left = s.tiers as usize;
        while left > 0 {
            let k = left - 1;
            let before = (out.at.len(), out.tris.len(), out.faces.len(), out.lines.len(), out.held.len(), lift.len());
            let from = t.from[k];
            let seed = seed.wrapping_add(k as u64 * 131);
            let line = sheet.long(from);
            // ---- its rows: close together by the seam and where pleats are let go, and as far apart as folds change below
            let mut v: Vec<f64> = Vec::new();
            if k == 0 && s.head <= 0. && s.band > 0. { v.push(-(s.band * 0.4).min(0.01)) }
            if k == 0 && s.head > 0. { let n = (s.head / 0.004).ceil().max(3.) as usize; v.extend((1..=n).rev().map(|i| -s.head * i as f64 / n as f64)) }
            let mut d = 0.;
            let least = (t.long / 7.).min(0.004);
            let sewn = if pressed { s.sewn.min(t.long * 0.9) } else { 0. };
            if sewn > 0. { let n = (sewn / 0.012).ceil() as usize; v.extend((0..n).map(|i| sewn * i as f64 / n as f64)); d = sewn; if s.band > 0. && k == 0 && n > 1 { v.push(0.0045); v.sort_by(f64::total_cmp) } }
            let mut step = least;
            while d < t.long - step * 0.6 { v.push(d); d += step; step = (step * 1.3).min(0.014).min(t.long / 6.) }
            v.push(t.long);
            if ends {
                // Held at both.
                let half: Vec<f64> = v.iter().copied().filter(|x| *x < t.long * 0.5 - least).collect();
                v = half.iter().copied().chain([t.long * 0.5]).chain(half.iter().rev().map(|x| t.long - x)).collect();
            }
            v.extend(&besides);
            v.sort_by(f64::total_cmp);
            // ---- how much cloth there is, and in how many folds
            let widest = v.iter().map(|d| sheet.long(from + d)).fold(0., f64::max);
            let mut cloth = line * s.full;
            let n;
            let row: Vec<Row>;
            let mut folded = if pressed {
                // What goes back under a box from both its sides meets behind it and no more.
                let gap = match s.folds.as_str() { "box" => (1. - (s.full - 1.) / 2. - 0.03).clamp(0., 0.5), _ => 0. };
                let apart = own / (1. - gap);
                n = ((line / apart).round() as usize).max(3);
                // Enough to go round where it is widest, with some left in the folds.
                cloth = cloth.max(widest * spare(&s));
                row = v.iter().map(|d| Row { v: *d, long: sheet.long(from + d), cloth, small: 0. }).collect();
                let kind = match s.folds.as_str() { "knife" => Kind::Knife, "accordion" => Kind::Accordion, _ => Kind::Box };
                let high = (f.gap * 2.4).clamp(0.0028, 0.012);
                if n * 18 * v.len() * s.tiers as usize > MOST { return Err(too_many(n, own, n * 18 * v.len() * s.tiers as usize)) }
                pleats(&row, sewn, &Pleats { n, kind, gap, high, soft: 0.0028 }, s.uneven, seed)
            } else {
                let flat = s.folds == "flat";
                cloth = if flat { line } else { cloth.max(line * 1.01) };
                // Cloth cut straight does not go round what is wider than it: a flared one is cut wider at its foot.
                let wide = |d: f64| { let l = sheet.long(from + d); if s.folds == "flounce" { (l * (1. + (s.full - 1.) * (d / t.long).clamp(0., 1.).powf(0.9))).max(l) } else if flat { l } else { cloth.max(l * if ends { 1.02 } else { spare(&s) }) } };
                n = (((if s.folds == "flounce" { wide(t.long) } else { cloth }) / own).round() as usize).max(if closed { 3 } else { 2 });
                if n * PER * v.len() * s.tiers as usize > MOST { return Err(too_many(n, own, n * PER * v.len() * s.tiers as usize)) }
                let near = if s.folds == "draped" { own * 0.5 } else { own * 1.1 };
                let small = |d: f64| match s.folds.as_str() { "gathered" | "draped" => { let d = if ends { d.min(t.long - d) } else { d.abs() }; (-(d / near).powi(2)).exp() * 0.92 } _ => 0. };
                row = v.iter().map(|d| Row { v: d.max(0.), long: sheet.long(from + d), cloth: wide(*d), small: small(*d) }).collect();
                let stops: Vec<f64> = if s.hem == "straight" { Vec::new() } else { (0..=s.points * 2).map(|i| (0.5 + (i as f64 - k as f64) * 0.5 / s.points as f64).rem_euclid(1.)).collect() };
                waves(&row, n, s.uneven, seed, closed, &stops)?
            };
            // Sewn flat at its seam: a fold there lies pressed, as far as its layers have room.
            for (d, h) in v.iter().zip(&mut folded.h) {
                let high = h.iter().copied().fold(0., f64::max);
                let room = if pressed { 3. * f.least.max(0.0004) * 2. + 0.0006 } else { f.least * 2. + 0.0012 }.min(high);
                // Under the tier above it, where nobody sees, they come up slowly: that one hangs over them without a step.
                let near = |d: f64| if k > 0 { smooth(d / (t.long - t.from[1]).max(0.02)) } else if s.band > 0. { smooth((d - 0.0045) / 0.0115) } else { smooth(d / 0.01) };
                let x = near(*d) * if ends { near(t.long - d) } else { 1. };
                let k = if high > 0. { room / high + (1. - room / high) * x } else { 1. };
                h.iter_mut().for_each(|h| *h *= k);
            }
            // ---- onto the sheet
            let m = folded.s[0].len();
            let cols = if closed { m - 1 } else { m };
            let first = out.at.len() as u32;
            // How much of a hem cut in points is cut away: none at a tip, one of which is in front, or between two of the tier above.
            let short = |x: f64| -> f64 {
                let y = (x - 0.5) * s.points as f64 + k as f64 * 0.5;
                let y = (y - y.round()).abs() * 2.;
                match s.hem.as_str() { "points" => y, "scallops" => 1. - (1. - y * y).max(0.).sqrt(), _ => 0. }
            };
            let clear = clear_of(f);
            // It comes out over what starts under it at a slant, and from there hangs straight down.
            let out_at = |v: f64| if closed { sheet.long(v) / TAU } else { v * 0.2 };
            let over: Vec<(f64, f64, f64)> = lift.iter().map(|(x, y)| (*x, *y, out_at(*x))).collect();
            let step = |v: f64| -> f64 { let r = out_at(v); over.iter().map(|(x, y, at)| y - (x - v).max(0.) * 0.5 - if v > *x { (r - at).max((v - x) * 0.02) } else { 0. }).fold(0., f64::max) };
            // Without a crease where it goes over a seam: the highest near by, evened out.
            let (fine, most) = (0.004, from + t.long);
            let raw: Vec<f64> = (0..=((most + 0.08) / fine) as usize + 8).map(|i| step(i as f64 * fine)).collect();
            let r = 9i64;
            let g = |v: &Vec<f64>, i: i64| v[i.clamp(0, v.len() as i64 - 1) as usize];
            let high: Vec<f64> = (0..raw.len() as i64).map(|i| (-r..=r).map(|k| g(&raw, i + k)).fold(0., f64::max)).collect();
            let even: Vec<f64> = (0..raw.len() as i64).map(|i| (-r..=r).map(|k| g(&high, i + k) * (r + 1 - k.abs()) as f64).sum::<f64>() / ((r + 1) * (r + 1)) as f64).collect();
            let up = |v: f64| -> f64 { if lift.is_empty() { return 0. } let x = (v.max(0.) / fine).min(even.len() as f64 - 1.001); let i = x as usize; even[i] + (even[i + 1] - even[i]) * (x - i as f64) };
            let mut mine: Vec<(f64, f64)> = Vec::new();
            let mut ways: Vec<V> = Vec::new();
            for (j, d) in v.iter().enumerate() {
                let high = folded.h[j].iter().copied().fold(0., f64::max);
                mine.push((from + d, high + clear + up(from + d)));
                for i in 0..cols {
                    let share = folded.w[j][i] / folded.w[j][m - 1];
                    // A hem cut in points takes its rows with it, but not what is sewn down.
                    let cut = 1. - s.deep / t.long * short(share) * smooth((d - sewn) / (t.long - sewn));
                    let u = folded.s[j][i];
                    let x = (from + if *d > 0. { d * cut } else { *d }) * if *d > 0. || from > 0. { longer(&s, u, closed) } else { 1. };
                    let (p, o) = sheet.on(u, x);
                    out.at.push(add(p, mul(o, folded.h[j][i] + up(x))));
                    ways.push(o);
                    at_uv.push([folded.w[j][i], 0.]);
                    ride.on.push((ride.grids.len() as u32, on_grid(&sheet, u, x)));
                }
            }
            lift.extend(mine);
            if s.folds == "flat" { over_all(&mut out.at[first as usize..], &ways, cols, closed, &skin, gap) }
            // ---- its triangles, and where they are on the flat cloth: each tier below the one above it
            let down = |j: usize| -> f64 { (t.long + 0.03) * (s.tiers as usize - 1 - k) as f64 + t.long - v[j] };
            let side = which as f64 * (cloth.max(widest) + 0.05);
            for j in 0..v.len() - 1 {
                for i in 0..m - 1 {
                    let id = |j: usize, i: usize| first + (j * cols + i % cols) as u32;
                    let fl = |j: usize, i: usize| [folded.w[j][i] + side, down(j) + s.deep * short(folded.w[j][i] / folded.w[j][m - 1]) * smooth((v[j] - sewn) / (t.long - sewn))];
                    let q = [(j, i), (j, i + 1), (j + 1, i + 1), (j + 1, i)];
                    let p = q.map(|(j, i)| out.at[id(j, i) as usize]);
                    let split = if len(sub(p[0], p[2])) <= len(sub(p[1], p[3])) { [[0, 1, 2], [0, 2, 3]] } else { [[0, 1, 3], [1, 2, 3]] };
                    for c in split {
                        out.tris.push(c.map(|c| id(q[c].0, q[c].1)));
                        out.flat.push(c.map(|c| fl(q[c].0, q[c].1)));
                    }
                }
            }
            // Where each pleat's own face is at the hem.
            out.faces.extend(folded.faces.iter().map(|w| [w + side, down(v.len() - 1)]));
            let line = |j: usize| (0..cols).map(|i| first + (j * cols + i) as u32).collect::<Vec<u32>>();
            let seam = v.iter().position(|d| *d >= 0.).unwrap_or(0);
            out.lines.push(("top", line(0), closed));
            out.lines.push(("hem", line(v.len() - 1), closed));
            if s.head > 0. && k == 0 { out.lines.push(("seam", line(seam), closed)) }
            if k == 0 { out.held.extend(line(seam)) }
            // No row's folds cross, but between two rows cloth is straight, and where folds run far to the side from one to the
            // next, as past the end of a shoulder, one goes through its neighbour on the way: there the rows lie closer.
            if !pressed && again <= CLOSER {
                let x: Vec<[f32; 3]> = out.at[first as usize..].iter().map(|p| narrow(*p)).collect();
                let own: Vec<[u32; 3]> = out.tris[before.1..].iter().map(|t| t.map(|v| v - first)).collect();
                let rows: std::collections::BTreeSet<usize> = super::untangle::crossed(&x, &own).into_iter().enumerate().filter(|c| c.1).map(|c| c.0 / (2 * (m - 1))).collect();
                if !rows.is_empty() {
                    // Where that does not help a row crosses itself, and it is laid as it was.
                    if again < CLOSER { besides.extend(rows.iter().map(|j| (v[*j] + v[j + 1]) / 2.)) } else { besides.clear() }
                    again += 1;
                    out.at.truncate(before.0);
                    ride.on.truncate(before.0);
                    at_uv.truncate(before.0 - base);
                    out.tris.truncate(before.1);
                    out.flat.truncate(before.1);
                    out.faces.truncate(before.2);
                    out.lines.truncate(before.3);
                    out.held.truncate(before.4);
                    lift.truncate(before.5);
                    continue;
                }
            }
            (besides, again) = (Vec::new(), 0);
            left -= 1;
        }
        // ---- the band over its seam
        if s.band > 0. {
            let high = lift.iter().filter(|x| x.0 <= 0.0045).map(|x| x.1 - clear_of(f)).fold(0., f64::max);
            let first = out.at.len() as u32;
            let v = [-s.band, -s.band * 0.75, -s.band * 0.5, -s.band * 0.25, 0.004];
            let m = ROUND + 1;
            let cols = if closed { ROUND } else { m };
            let line = sheet.long(0.);
            for d in v { for i in 0..cols {
                let u = i as f64 / ROUND as f64;
                let (p, o) = sheet.on(u, d);
                out.at.push(add(p, mul(o, 0.0005 + (high + f.least * 2.) * smooth((d + s.band) / (s.band * 0.75)))));
                ride.on.push((ride.grids.len() as u32, on_grid(&sheet, u, d)));
            } }
            let down = (t.long + 0.03) * s.tiers as f64 + 0.03;
            for j in 0..v.len() - 1 { for i in 0..m - 1 {
                let id = |j: usize, i: usize| first + (j * cols + i % cols) as u32;
                let fl = |j: usize, i: usize| [i as f64 / ROUND as f64 * line + which as f64 * (line * s.full + 0.05), down - v[j]];
                for c in [[(j, i), (j, i + 1), (j + 1, i + 1)], [(j, i), (j + 1, i + 1), (j + 1, i)]] { out.tris.push(c.map(|c| id(c.0, c.1))); out.flat.push(c.map(|c| fl(c.0, c.1))) }
            } }
            out.lines.push(("band", (0..cols as u32).map(|i| first + i).collect(), closed));
            out.lines.push(("band", (0..cols as u32).map(|i| first + (4 * cols) as u32 + i).collect(), closed));
        }
        if sheet.turned { out.tris.iter_mut().zip(&mut out.flat).filter(|(t, _)| t[0] as usize >= base).for_each(|(t, f)| { t.swap(1, 2); f.swap(1, 2) }) }
        coarse(&sheet, &mut ride, s.head <= 0.);
        ride.arm |= matches!(part, Part::Arm(_));
        ride.round |= closed;
    }
    out.held.sort_unstable();
    out.held.dedup();
    if ride.arm { out.arms = (0..out.at.len() as u32).collect() }
    out.flat.iter_mut().flatten().flatten().for_each(|x| *x = *x as f32 as f64);
    let step = out.tris.iter().map(|t| len(sub(out.at[t[0] as usize], out.at[t[1] as usize]))).fold(0., f64::max);
    let crossings = super::crossings(&out.at, &out.tris, step);
    out.ride = Some(Arc::new(ride));
    let said = Said { points: out.at.len(), seconds: 0., ms: (t0.elapsed().as_secs_f64() * 1e3).round(), settled: true, speed_mm: 0., stretch: 0., inside_mm: 0., crossings, findings: Vec::new() };
    Ok(Fallen { pattern: out, said })
}

/// A flat strip brought out over what stands up under it, the edge of a waistband, which is finer than what it was shaped on: to the
/// highest near by, evened out.
fn over_all(at: &mut [V], ways: &[V], cols: usize, closed: bool, skin: &Bvh, gap: f64) {
    const OUT: f64 = 0.03;
    let rows = at.len() / cols;
    let id = |j: i64, i: i64| (j.clamp(0, rows as i64 - 1) as usize) * cols + if closed { i.rem_euclid(cols as i64) } else { i.clamp(0, cols as i64 - 1) } as usize;
    let need: Vec<f64> = (0..at.len()).into_par_iter().with_min_len(256).map(|v| {
        let (j, i, o) = ((v / cols) as i64, (v % cols) as i64, ways[v]);
        [v, id(j - 1, i), id(j + 1, i), id(j, i - 1), id(j, i + 1)].into_iter().filter_map(|w| {
            let q = mul(add(at[v], at[w]), 0.5);
            let h = skin.ray(narrow(add(q, mul(o, OUT))), narrow(mul(o, -1.)), (OUT + gap) as f32)?;
            Some(gap - (h.t as f64 - OUT))
        }).fold(0., f64::max)
    }).collect();
    if need.iter().all(|n| *n < 1e-4) { return }
    let round = |of: &[f64], f: &dyn Fn(f64, f64) -> f64| -> Vec<f64> { (0..of.len()).map(|v| { let (j, i) = ((v / cols) as i64, (v % cols) as i64); (-2..=2).flat_map(|a| (-2..=2).map(move |b| (a, b))).map(|(a, b)| of[id(j + a, i + b)]).fold(0., f) }).collect() };
    let most = round(&need, &|a, b| a.max(b));
    let even = round(&most, &|a, b| a + b);
    for (v, p) in at.iter_mut().enumerate() { *p = add(*p, mul(ways[v], even[v] / 25.)) }
}

/// From a layer to the next.
fn clear_of(f: &Fall) -> f64 { f.gap * 2. + 0.0015 }

fn too_many(n: usize, wide: f64, points: usize) -> String {
    format!("{n} folds of {:.1} cm are {points} points, more than one cloth is made of ({MOST}): wide={:.3} or wider, or fewer tiers", wide * 100., wide * (points as f64 / MOST as f64).sqrt() * 1.05)
}

/// How many points the sheet a cloth moves by has, round it and down.
fn few(s: &Sheet) -> [usize; 2] {
    let (wide, long) = (s.long.iter().copied().fold(0., f64::max), s.v[s.v.len() - 1] - s.v[0]);
    [((wide / 0.03).round() as usize).clamp(8, 96), ((long / 0.03).round() as usize).clamp(2, 60)]
}

/// A place on a sheet in the steps of the few points it moves by.
fn on_grid(s: &Sheet, u: f64, v: f64) -> [f32; 2] {
    let [nu, nv] = few(s);
    [(if s.closed { u.rem_euclid(1.) } else { u.clamp(0., 1.) } * nu as f64) as f32, ((v - s.v[0]) / (s.v[s.v.len() - 1] - s.v[0])).clamp(0., 1.) as f32 * nv as f32]
}

fn coarse(s: &Sheet, r: &mut Ride, over: bool) {
    let [nu, nv] = few(s);
    let (cols, base) = (if s.closed { nu } else { nu + 1 }, r.at.len() as u32);
    let (from, to) = (s.v[0], s.v[s.v.len() - 1]);
    r.grids.push((base, [nu as u32, nv as u32], s.closed));
    let seam = ((0. - from) / (to - from) * nv as f64).round() as usize;
    for j in 0..=nv { for i in 0..cols {
        if j == seam || over && j < seam { r.held.push(r.at.len() as u32) }
        r.at.push(narrow(s.on(i as f64 / nu as f64, from + (to - from) * j as f64 / nv as f64).0));
    } }
    for j in 0..nv { for i in 0..nu {
        let id = |i: usize, j: usize| base + (j * cols + i % cols.max(1)) as u32;
        let id = |i: usize, j: usize| if s.closed { id(i, j) } else { base + (j * cols + i) as u32 };
        for t in [[id(i, j), id(i + 1, j), id(i, j + 1)], [id(i + 1, j), id(i + 1, j + 1), id(i, j + 1)]] { r.tris.push(if s.turned { [t[0], t[2], t[1]] } else { t }) }
    } }
}

/// What it is made on, for the shapes put on it: see [`super::Sewn`].
pub fn is(s: &Shape) -> bool { super::fall_of(s).is_some_and(|f| matches!(f.cut, Cut::Sewn(_))) }
