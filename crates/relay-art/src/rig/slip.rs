//! Lames that slide over one another do not only turn. A shoulder is flat on top and not round about its joint: a lame
//! that did no more than turn by its share would lift its one end through the plate over it. On leathers and in slots it
//! gives as well, and so it does here: in every frame it slips under the one above by the least that keeps it there.

use super::math::{axis, inv, norm, qmul, turn, Trs};
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{add, cross, dot, len, mul, sub, unit, V3};

/// How many places are kept of a lame's inner side, across and down.
pub const OVER: [usize; 2] = [29, 9];
/// And of its outer side, all of it: a lower corner that lies beside the lame above at rest swings in under it as the arm comes forward.
pub const UNDER: [usize; 2] = [19, 12];
/// How near it may come to the one above, and how far it gives, metres.
const GAP: f32 = 0.0006;
const MOST: f32 = 0.05;
/// How dear a turn is to it: as if every place were this far off its middle, metres. A lame that goes more than half round cannot be freed
/// at both its ends by moving alone.
const ARM: f32 = 0.09;
/// And how far it tips at most, radians, over what its joint has it at.
const TIPS: f32 = 0.16;

/// How a lame gives: so far, and tipped so about a place in its middle.
#[derive(Clone, Copy)]
struct Give { by: V3, tip: V3, about: V3 }

impl Give {
    fn none(&self) -> bool { len(self.by) + len(self.tip) * ARM < 5e-5 }

    /// A share of it, for a bone that stood at `from` before any.
    fn put(&self, g: &mut Trs, k: f32, from: &Trs) {
        let q = axis(unit(self.tip), len(self.tip) * k);
        let r = norm(qmul(q, g.r));
        // No further round than it tips at all.
        let gone = norm(qmul(r, inv(from.r)));
        let far = 2. * gone[3].abs().min(1.).acos();
        let q = if len(self.tip) > 1e-7 && far <= TIPS { q } else { super::math::STILL };
        let t = add(self.about, add(turn(q, sub(g.t, self.about)), mul(self.by, k)));
        let d = sub(t, from.t);
        *g = Trs { t: add(from.t, mul(d, (MOST / len(d).max(1e-9)).min(1.))), r: norm(qmul(q, g.r)), ..*g };
    }
}

/// Two lames, one under the other: the bones that carry them, the upper one's inner side and what of the lower is to stay below it, all
/// at rest; and how much of what they lack each of them gives. A shoulder's give downward, its last one free; a gorget's are held at
/// both its ends, and those between give half each; a foot's give upward, the shoe being under them, its first one free.
#[derive(Debug, Clone, PartialEq, serde::Serialize, serde::Deserialize)]
pub struct Lap {
    pub up: usize, pub low: usize, pub over: Vec<V3>, pub pts: Vec<V3>, pub give: [f32; 2],
    /// Where the two are looked at from, when that is not the joint they turn about.
    pub from: Option<V3>,
}

/// How far its rolled edge goes past the places that are kept of it, metres: a corner may not pass through that either.
const EDGE: f32 = 0.004;

/// The faces between the places kept of a lame's inner side, and `past` those at its edges.
fn sheet(over: &[V3], past: f32) -> Vec<[V3; 3]> {
    let [w, h] = [OVER[0] + 2, OVER[1] + 2];
    let at: Vec<V3> = (0..w * h).map(|k| {
        let (i, j) = ((k % w).clamp(1, w - 2) - 1, (k / w).clamp(1, h - 2) - 1);
        let p = |i: usize, j: usize| over[j * OVER[0] + i];
        let on = |edge: bool, from: V3, p: V3| if edge { mul(unit(sub(p, from)), past) } else { [0.; 3] };
        let (x, y) = (k % w, k / w);
        let q = p(i, j);
        add(q, add(on(x == 0 || x == w - 1, p(if x == 0 { 1 } else { OVER[0] - 2 }, j), q), on(y == 0 || y == h - 1, p(i, if y == 0 { 1 } else { OVER[1] - 2 }), q)))
    }).collect();
    (0..(w - 1) * (h - 1)).flat_map(|k| { let i = k / (w - 1) * w + k % (w - 1); [[i, i + 1, i + w + 1], [i, i + w + 1, i + w]] }).map(|t| t.map(|i| at[i])).collect()
}

/// The same, ready to ask.
pub struct Under<'a> {
    pub lap: &'a Lap, tree: Bvh, about: V3, gap: f32,
    /// Of places on the lower one's upper edge that lie under the other: which, where that ends over it and which way is down there, and how
    /// far it is to stay in under it.
    tucked: Vec<(usize, V3, V3, f32)>,
}

/// So far a lame stays in under the one above it, metres, where it was made to: past that one would see in between them.
const TUCKED: f32 = 0.008;

impl<'a> Under<'a> {
    /// `about`: what both turn about. None where the two do not lie so at rest.
    pub fn new(lap: &'a Lap, about: V3) -> Option<Under<'a>> {
        let [w, h] = OVER;
        if lap.over.len() != w * h || lap.pts.is_empty() { return None }
        let mut u = Under { lap, tree: Bvh::new(sheet(&lap.over, EDGE)), about: lap.from.unwrap_or(about), gap: GAP, tucked: Vec::new() };
        // What is close at rest may stay as close.
        let least = lap.pts.iter().filter_map(|p| u.room(*p)).map(|r| r.0).fold(f32::MAX, f32::min);
        if !(-0.004..1.).contains(&least) { return None }
        u.gap = GAP.min(least);
        if lap.from.is_none() && lap.pts.len() >= UNDER[0] {
            u.tucked = (0..UNDER[0]).filter_map(|i| {
                let p = lap.pts[i];
                u.room(p)?;
                let c = (0..w).min_by(|a, b| len(sub(lap.over[(h - 1) * w + a], p)).total_cmp(&len(sub(lap.over[(h - 1) * w + b], p))))?;
                let (low, up) = (lap.over[(h - 1) * w + c], lap.over[(h - 2) * w + c]);
                let down = unit(sub(low, up));
                let far = dot(sub(low, p), down);
                (far > 0.002).then_some((i, low, down, far.min(TUCKED)))
            }).collect();
        }
        Some(u)
    }

    /// How much room a place has under it, and which way is out there; none where it does not go so far.
    fn room(&self, p: V3) -> Option<(f32, V3)> {
        let d = sub(p, self.about);
        let l = len(d);
        if l < 1e-4 { return None }
        let d = mul(d, 1. / l);
        let h = self.tree.ray(self.about, d, l * 2. + 0.1)?;
        let [a, b, c] = self.tree.triangles()[h.tri as usize];
        let n = unit(cross(sub(b, a), sub(c, a)));
        let n = if dot(n, d) < 0. { mul(n, -1.) } else { n };
        Some(((h.t - l) * dot(d, n), n))
    }

    /// Of places on another plate those this lame lies over: near under its inner side, by which it is to stay over them.
    pub fn beneath(over: &[V3], from: V3, places: impl Iterator<Item = V3>) -> Vec<V3> {
        let lap = Lap { up: 0, low: 0, over: over.to_vec(), pts: vec![from], give: [1., 0.], from: None };
        let [w, h] = OVER;
        if over.len() != w * h { return Vec::new() }
        let u = Under { lap: &lap, tree: Bvh::new(sheet(over, 0.)), about: from, gap: GAP, tucked: Vec::new() };
        let all: Vec<V3> = places.filter(|p| u.room(*p).is_some_and(|r| (-0.003..0.03).contains(&r.0))).collect();
        let step = all.len().div_ceil(160).max(1);
        all.into_iter().step_by(step).collect()
    }

    /// How far what of the lower one is to stay below lies through the one above, metres: where their bones are now, and were at rest.
    pub fn lacks(&self, now: &Trs, above: &Trs, rest: [&Trs; 2]) -> f32 {
        let (go, back) = (now.then(&Trs::HERE.from(rest[0])), rest[1].then(&Trs::HERE.from(above)));
        self.lap.pts.iter().filter_map(|p| self.room(back.point(go.point(*p)))).map(|r| self.gap - r.0).fold(0., f32::max)
    }

    /// Moves the lames of one plate as far as they lack: `g` is where every bone is now, `rest` where it was.
    pub fn settle(laps: &[Under], g: &mut [Trs], rest: &[Trs]) {
        // With both its ends held, what one gives the next one takes away again: a few times over.
        let rounds = if laps.iter().any(|u| u.lap.give[0] > 0.) { 24 } else { 1 };
        let from: Vec<[Trs; 2]> = laps.iter().map(|u| [g[u.lap.up], g[u.lap.low]]).collect();
        for _ in 0..rounds {
            let mut still = true;
            for (u, from) in laps.iter().zip(&from) {
                let Lap { up, low, give, .. } = *u.lap;
                let x = u.slip(&g[low], &g[up], [&rest[low], &rest[up]]);
                if x.none() { continue }
                still = false;
                for (j, k, from) in [(up, -give[0], &from[0]), (low, give[1], &from[1])] { if k != 0. { x.put(&mut g[j], k, from) } }
            }
            if still { break }
        }
        // A plate whose last lame is free gives what is left of it to that: from the top down, each lies under the one above it.
        let own = laps.iter().position(|u| u.lap.from.is_some()).unwrap_or(laps.len());
        if own == 0 || laps[own - 1].lap.give[1] == 0. { return }
        for (u, from) in laps[..own].iter().zip(&from).filter(|(u, _)| u.lap.give[1] > 0.) {
            let Lap { up, low, .. } = *u.lap;
            for _ in 0..8 {
                let x = u.slip(&g[low], &g[up], [&rest[low], &rest[up]]);
                if x.none() { break }
                x.put(&mut g[low], 1., &from[1]);
            }
        }
    }

    /// The way the lower one would give, in the figure's axes. `now` and `above`: where its bone and that of the one over it are; `rest`: where those were.
    fn slip(&self, now: &Trs, above: &Trs, rest: [&Trs; 2]) -> Give {
        let (go, back) = (now.then(&Trs::HERE.from(rest[0])), rest[1].then(&Trs::HERE.from(above)));
        let pts: Vec<V3> = self.lap.pts.iter().map(|p| back.point(go.point(*p))).collect();
        let mid = mul(pts.iter().fold([0.; 3], |s, p| add(s, *p)), 1. / pts.len().max(1) as f32);
        let (mut x, mut w) = ([0f32; 3], [0f32; 3]);
        for _ in 0..12 {
            let q = axis(unit(w), len(w));
            let lack: Vec<(f32, V3, V3)> = pts.iter().filter_map(|p| { let r = turn(q, sub(*p, mid)); self.room(add(add(mid, r), x)).map(|(d, n)| (self.gap - d, n, cross(r, n))) })
                .chain(self.tucked.iter().map(|(i, low, down, far)| { let r = turn(q, sub(pts[*i], mid)); (far - dot(sub(*low, add(add(mid, r), x)), *down), *down, cross(r, *down)) }))
                .filter(|l| l.0 > 1e-5).collect();
            if lack.is_empty() { break }
            // The least that gives every one of them room, near enough.
            let (mut y, mut z) = ([0f32; 3], [0f32; 3]);
            for _ in 0..60 {
                let mut most = 0f32;
                for (d, n, m) in &lack {
                    let more = d + dot(*n, y) + dot(*m, z);
                    if more <= 0. { continue }
                    let k = more / (1. + dot(*m, *m) / (ARM * ARM));
                    y = sub(y, mul(*n, k));
                    z = sub(z, mul(*m, k / (ARM * ARM)));
                    most = most.max(more);
                }
                if most < 2e-5 { break }
            }
            (x, w) = (add(x, y), add(w, z));
        }
        if len(x) > MOST { x = mul(x, MOST / len(x)) }
        if len(w) > TIPS { w = mul(w, TIPS / len(w)) }
        let out = above.then(&Trs::HERE.from(rest[1]));
        let to = qmul(above.r, inv(rest[1].r));
        Give { by: turn(to, x), tip: turn(to, w), about: out.point(mid) }
    }
}
