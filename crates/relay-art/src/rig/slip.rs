//! Lames that slide over one another do not only turn. A shoulder is flat on top and not round about its joint: a lame
//! that did no more than turn by its share would lift its one end through the plate over it. On leathers and in slots it
//! gives as well, and so it does here: in every frame it slips under the one above by the least that keeps it there.

use super::math::{inv, qmul, turn, Trs};
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{add, cross, dot, len, mul, sub, unit, V3};

/// How many places are kept of a lame's inner side, across and down.
pub const OVER: [usize; 2] = [29, 9];
/// And of the upper part of its outer side, that another lame may lie on.
pub const UNDER: [usize; 2] = [19, 7];
/// How near it may come to the one above, and how far it gives, metres.
const GAP: f32 = 0.0006;
const MOST: f32 = 0.05;

/// Two lames, one under the other: the bones that carry them, the upper one's inner side and what of the lower is to stay below it, all
/// at rest; and how much of what they lack each of them gives. A shoulder's give downward, its last one free; a gorget's are held at
/// both its ends, and those between give half each; a foot's give upward, the shoe being under them, its first one free.
#[derive(Debug, Clone, PartialEq, serde::Serialize, serde::Deserialize)]
pub struct Lap {
    pub up: usize, pub low: usize, pub over: Vec<V3>, pub pts: Vec<V3>, pub give: [f32; 2],
    /// Where the two are looked at from, when that is not the joint they turn about.
    pub from: Option<V3>,
}

/// The same, ready to ask.
pub struct Under<'a> { pub lap: &'a Lap, tree: Bvh, about: V3, gap: f32 }

impl<'a> Under<'a> {
    /// `about`: what both turn about. None where the two do not lie so at rest.
    pub fn new(lap: &'a Lap, about: V3) -> Option<Under<'a>> {
        let [w, h] = OVER;
        if lap.over.len() != w * h || lap.pts.is_empty() { return None }
        let tris = (0..(w - 1) * (h - 1)).flat_map(|k| { let i = k / (w - 1) * w + k % (w - 1); [[i, i + 1, i + w + 1], [i, i + w + 1, i + w]] }).map(|t| t.map(|i| lap.over[i])).collect();
        let mut u = Under { lap, tree: Bvh::new(tris), about: lap.from.unwrap_or(about), gap: GAP };
        // What is close at rest may stay as close.
        let least = lap.pts.iter().filter_map(|p| u.room(*p)).map(|r| r.0).fold(f32::MAX, f32::min);
        if !(-0.004..1.).contains(&least) { return None }
        u.gap = GAP.min(least);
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
        let tris = (0..(w - 1) * (h - 1)).flat_map(|k| { let i = k / (w - 1) * w + k % (w - 1); [[i, i + 1, i + w + 1], [i, i + w + 1, i + w]] }).map(|t| t.map(|i| over[i])).collect();
        let u = Under { lap: &lap, tree: Bvh::new(tris), about: from, gap: GAP };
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
        let from: Vec<[V3; 2]> = laps.iter().map(|u| [g[u.lap.up].t, g[u.lap.low].t]).collect();
        for _ in 0..rounds {
            let mut still = true;
            for (u, from) in laps.iter().zip(&from) {
                let Lap { up, low, give, .. } = *u.lap;
                let x = u.slip(&g[low], &g[up], [&rest[low], &rest[up]]);
                if len(x) < 5e-5 { continue }
                still = false;
                for (j, k, from) in [(up, -give[0], from[0]), (low, give[1], from[1])] {
                    if k == 0. { continue }
                    let d = sub(add(g[j].t, mul(x, k)), from);
                    g[j].t = add(from, mul(d, (MOST / len(d).max(1e-9)).min(1.)));
                }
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
                if len(x) < 5e-5 { break }
                let d = sub(add(g[low].t, x), from[1]);
                g[low].t = add(from[1], mul(d, (MOST / len(d).max(1e-9)).min(1.)));
            }
        }
    }

    /// The way the lower one would give, in the figure's axes. `now` and `above`: where its bone and that of the one over it are; `rest`: where those were.
    fn slip(&self, now: &Trs, above: &Trs, rest: [&Trs; 2]) -> V3 {
        let (go, back) = (now.then(&Trs::HERE.from(rest[0])), rest[1].then(&Trs::HERE.from(above)));
        let pts: Vec<V3> = self.lap.pts.iter().map(|p| back.point(go.point(*p))).collect();
        let mut x = [0f32; 3];
        for _ in 0..12 {
            let lack: Vec<(f32, V3)> = pts.iter().filter_map(|p| self.room(add(*p, x))).filter(|r| r.0 < self.gap - 1e-5).map(|(r, n)| (self.gap - r, n)).collect();
            if lack.is_empty() { break }
            // The least that gives every one of them room, near enough.
            let mut y = [0f32; 3];
            for _ in 0..60 {
                let mut most = 0f32;
                for (d, n) in &lack { let more = d + dot(*n, y); if more > 0. { y = sub(y, mul(*n, more)); most = most.max(more) } }
                if most < 2e-5 { break }
            }
            x = add(x, y);
        }
        let l = len(x);
        if l > MOST { x = mul(x, MOST / l) }
        turn(qmul(above.r, inv(rest[1].r)), x)
    }
}
