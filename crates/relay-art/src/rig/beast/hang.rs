//! Which bones hold each place of a beast's skin: how far along the back or a leg it is, by the
//! shapes it is on, each joint letting go over a width that suits it.

use super::build::Plan;
use super::head::{ease, up_ear, Head};
use crate::rig::human::field::{Field, Part};
use rayon::prelude::*;
use relay_mesh::math::{dot, len, mul, sub, V3};

/// Bones one after another, and how far along them all each starts.
pub struct Chain {
    pub ids: Vec<u16>,
    at: Vec<V3>,
    far: Vec<f32>,
    /// Over how many metres each joint lets go: how far on both sides of it.
    wide: Vec<f32>,
}

impl Chain {
    /// `at` has one more place than there are bones: where the last ends.
    pub fn new(ids: Vec<u16>, at: Vec<V3>, wide: &dyn Fn(usize) -> f32) -> Chain {
        let mut far = vec![0f32];
        for w in at.windows(2) { far.push(far[far.len() - 1] + len(sub(w[1], w[0]))) }
        let wide = (0..ids.len()).map(wide).collect();
        Chain { ids, at, far, wide }
    }

    /// How far along it a place is. Where two stretches are about as near, a place between: over a
    /// width that grows with how far off the bone it is, or thick flesh folds like a flap behind a knee.
    pub fn along(&self, p: V3, soft: f32) -> f32 {
        let near: Vec<(f32, f32)> = self.at.windows(2).enumerate().map(|(i, w)| {
            let (d, e) = (sub(w[1], w[0]), sub(p, w[0]));
            let mut t = dot(e, d) / dot(d, d).max(1e-9);
            // Before the first and past the last it runs on.
            if i > 0 { t = t.max(0.) }
            if i + 2 < self.at.len() { t = t.min(1.) }
            (len(sub(e, mul(d, t))), self.far[i] + (self.far[i + 1] - self.far[i]) * t)
        }).collect();
        let least = near.iter().map(|n| n.0).fold(f32::MAX, f32::min);
        let soft = soft + 0.34 * (least - 0.03).max(0.);
        let (mut sum, mut all) = (0., 0.);
        for (d, s) in near { let w = (-(d - least) / soft).exp(); sum += w * s; all += w }
        sum / all
    }

    /// The share of each of its bones.
    pub fn shares(&self, s: f32) -> Vec<(u16, f32)> {
        let past: Vec<f32> = (0..self.ids.len()).map(|i| if i == 0 { 1. } else { ease(0.5 + (s - self.far[i]) / (2. * self.wide[i])) }).collect();
        (0..self.ids.len()).map(|i| (self.ids[i], (past[i] - past.get(i + 1).copied().unwrap_or(0.)).max(0.))).filter(|x| x.1 > 1e-4).collect()
    }
}

pub struct Bones {
    pub back: Chain,
    tail: Chain,
    fore: [Chain; 2],
    hind: [Chain; 2],
    scapula: [u16; 2],
    ear: [u16; 2],
    wing: Option<[Chain; 2]>,
    jaw: u16,
    head: u16,
}

pub fn bones(p: &Plan, names: &[String]) -> Bones {
    let all = p.bones();
    let at = |n: &str| all.iter().find(|b| b.0 == n).map_or([0.; 3], |b| b.2);
    let id = |n: &str| names.iter().position(|x| x == n).unwrap_or(0) as u16;
    let chain = |of: &[String], end: V3, wide: &dyn Fn(usize, f32) -> f32| {
        let mut on: Vec<V3> = of.iter().map(|n| at(n)).collect();
        on.push(end);
        let long: Vec<f32> = on.windows(2).map(|w| len(sub(w[1], w[0]))).collect();
        Chain::new(of.iter().map(|n| id(n)).collect(), on, &|i| wide(i, if i == 0 { long[0] } else { long[i].min(long[i - 1]) }))
    };
    let back: Vec<String> = p.back.iter().map(|b| b.0.to_string()).collect();
    let head = Head::new(p);
    let tails: Vec<String> = all.iter().filter(|b| b.0.starts_with("tail")).map(|b| b.0.clone()).collect();
    let end = p.brush.last().copied().unwrap_or(p.tail.last().map_or([0.; 3], |t| super::build::place(t[0], t[1], 0.)));
    let side = |s: &str, k: f32| {
        let of = |j: [f32; 3]| [j[2] * k, -j[0], j[1]];
        let fore: Vec<String> = if p.four() { ["foreleg_upper", "foreleg_lower", "forefoot", "foretoe"] } else { ["upperarm", "lowerarm", "hand", "middle_01"] }.iter().map(|n| format!("{n}_{s}")).collect();
        let hind: Vec<String> = ["thigh", "calf", "foot", "ball"].iter().map(|n| format!("{n}_{s}")).collect();
        // A knee bends over its own thickness, not half the leg.
        let r = |rings: &[[f32; 5]], i: usize| rings.iter().min_by(|a, b| (a[0] - i as f32).abs().total_cmp(&(b[0] - i as f32).abs())).map_or(0.04, |r| (r[3] + r[4]) / 2.);
        (chain(&fore, of(p.fore[5]), &|i, _| r(&p.fore_r, i) * 1.05), chain(&hind, of(p.hind[4]), &|i, _| r(&p.hind_r, i) * 1.05))
    };
    let ((fl, hl), (fr, hr)) = (side("l", 1.), side("r", -1.));
    Bones {
        back: chain(&back, head.p(0., 1., 0.), &|i, l| if i == p.back.len() - 1 { 0.045 } else { l * 0.55 }),
        tail: if tails.is_empty() { Chain::new(vec![id("pelvis")], vec![at("pelvis"), end], &|_| 0.1) } else { chain(&tails, end, &|_, l| l * 0.5) },
        fore: [fl, fr], hind: [hl, hr], scapula: ["l", "r"].map(|s| id(&format!("{}_{s}", if p.four() { "scapula" } else { "clavicle" }))), ear: ["l", "r"].map(|s| id(&format!("ear_{s}"))), jaw: id("jaw"), head: id("head"),
        wing: p.wing.map(|w| [("l", 1.), ("r", -1.)].map(|(s, k)| { let at = w.arm().map(|q| [q[0] * k, q[1], q[2]]); Chain::new(["wing_01", "wing_02"].map(|n| id(&format!("{n}_{s}"))).to_vec(), at.to_vec(), &|_| w.thick[1] * 1.1) })),
    }
}

impl Bones {
    /// What hangs on the tail alone.
    pub fn tail(&self, p: V3) -> Vec<(u16, f32)> {
        self.tail.shares(self.tail.along(p, 0.02))
    }
}

/// Weights by bone, each a place in the body's names.
pub fn hang(f: &Field, p: &Plan, h: &Head, b: &Bones, points: &[V3]) -> Vec<Vec<(u16, f32)>> {
    let blade: Vec<V3> = vec![super::build::place(p.fore[0][0], p.fore[0][1], 0.), super::build::place(p.fore[1][0], p.fore[1][1], 0.)];
    let (shoulder, hip) = (p.fore[1], p.hind[0]);
    let own: std::collections::BTreeSet<u16> = f.pieces.iter().filter_map(|q| match q.part { Part::Own(b) => Some(b), _ => None }).collect();
    points.par_iter().map(|at| {
        let mut out: Vec<(u16, f32)> = Vec::with_capacity(10);
        let mut give = |b: u16, w: f32| if w > 1e-4 { match out.iter_mut().find(|x| x.0 == b) { Some(x) => x.1 += w, None => out.push((b, w)) } };
        let mut left = 1f32;
        let rest = f.from_part(*at, |x| !matches!(x, Part::Own(_)));
        for q in &own {
            let d = f.from_part(*at, |x| x == Part::Own(*q));
            let w = ease((rest - d) / 0.02 + 0.2) * left;
            give(*q, w);
            left -= w;
        }
        let side = usize::from(at[0] < 0.);
        let q = [at[0].abs(), at[1], at[2]];
        let of = |x: Part| f.from_part(q, |y| y == x);
        let body = f.from_part(q, |x| matches!(x, Part::Trunk | Part::Head));
        // ---- an ear, from its root on
        let ear = of(Part::Ear);
        if ear < 0.02 {
            let w = ease((body - ear) / 0.018 + 0.35) * ease((up_ear(h, q) + 0.06) / 0.16);
            give(b.ear[side], left * w);
            left *= 1. - w;
        }
        // ---- a wing's arm, up from the back
        let arm = of(Part::Wing);
        if let Some(wing) = b.wing.as_ref().filter(|_| arm < 0.05) {
            let s = wing[0].along(q, 0.02);
            let on = ease((body.min(of(Part::Arm)) - arm) / 0.05 + 0.35) * ease(s / 0.12 + 0.35);
            for (i, w) in wing[side].shares(s) { give(i, left * on * w) }
            left *= 1. - on;
        }
        // ---- the legs: their own shapes', and as they rise into the trunk, shared with it
        let (arm, leg) = (of(Part::Arm), of(Part::Leg));
        if arm < 0.10 && arm <= leg {
            let s = b.fore[0].along(q, 0.02);
            // Down from the shoulder all of it is the leg's; over it the blade has it.
            let on = ease((body - arm) / 0.05 + 0.35) * ease((shoulder[1] + 0.05 - q[2]) / 0.13);
            for (i, w) in b.fore[side].shares(s) { give(i, left * on * w) }
            left *= 1. - on;
        } else if leg < 0.12 {
            let s = b.hind[0].along(q, 0.02);
            let on = ease((body - leg) / 0.09 + 0.45) * ease((hip[1] + 0.080 - q[2] - 0.25 * (q[1] + hip[0]).max(0.)) / 0.23);
            for (i, w) in b.hind[side].shares(s) { give(i, left * on * w) }
            left *= 1. - on;
        }
        // ---- the blade rides under the skin over the ribs
        {
            let (d, e) = (sub(blade[1], blade[0]), sub([0., q[1], q[2]], blade[0]));
            let t = (dot(e, d) / dot(d, d)).clamp(0., 1.);
            let off = len(sub(e, mul(d, t)));
            let w = if p.arms() { 0.72 * ease(1.25 - off / 0.13) * ease(q[0] / 0.05) } else { 0. };
            give(b.scapula[side], left * w);
            left *= 1. - w;
        }
        // However long the hair on it.
        let tail = of(Part::Tail);
        if tail < 0.03 + 1.2 * p.coat_at(*at, h.of_place(*at)) {
            let s = b.tail.along(*at, 0.02);
            let w = ease((body.min(leg) - tail) / 0.03 + 0.3) * ease(s / 0.05 + 0.4);
            for (i, x) in b.tail.shares(s) { give(i, left * w * x) }
            left *= 1. - w;
        }
        // ---- the back, the neck and the head
        let s = b.back.along([0., at[1], at[2]], 0.035);
        for (i, w) in b.back.shares(s) {
            if i == b.head {
                let j = h.of_jaw(*at);
                give(b.jaw, left * w * j);
                give(i, left * w * (1. - j));
            } else { give(i, left * w) }
        }
        out
    }).collect()
}

/// Thick flesh gives over all of itself, not along a line: round a haunch and a shoulder what holds a
/// place goes over into what holds its neighbours. `by`: how much of that each place takes part in.
pub fn even(hang: &mut Vec<Vec<(u16, f32)>>, tris: &[[u32; 3]], by: &[f32]) {
    let mut next: Vec<Vec<u32>> = vec![Vec::new(); hang.len()];
    for t in tris { for k in 0..3 { next[t[k] as usize].push(t[(k + 1) % 3]); next[t[(k + 1) % 3] as usize].push(t[k]) } }
    next.par_iter_mut().for_each(|n| { n.sort_unstable(); n.dedup() });
    for _ in 0..24 {
        let was = std::mem::take(hang);
        *hang = (0..was.len()).into_par_iter().map(|v| {
            if by[v] <= 0. || next[v].is_empty() { return was[v].clone() }
            let share = 0.5 * by[v] / next[v].len() as f32;
            let mut out: Vec<(u16, f32)> = was[v].iter().map(|x| (x.0, x.1 * (1. - 0.5 * by[v]))).collect();
            for n in &next[v] { for x in &was[*n as usize] { match out.iter_mut().find(|o| o.0 == x.0) { Some(o) => o.1 += x.1 * share, None => out.push((x.0, x.1 * share)) } } }
            out.retain(|x| x.1 > 5e-4);
            out
        }).collect();
    }
}
