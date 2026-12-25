//! Hair that swings: what hangs of it goes by a few lines of bones, moved through every clip by what
//! moves ropes. The guides hang on those bones, so strands and strips follow by the same weights.

use super::{ease, luck, Groom};
use crate::recipe::Swing;
use crate::rig::math::{axis, inv, norm, qmul, Trs, Q};
use crate::rig::swing::{Chain, Kept, Said};
use crate::rig::{hang_on, Figure, Hang, Joint};
use rayon::prelude::*;
use relay_mesh::math::{add, cross, len, lerp, mul, sub, unit, V3};
use std::sync::Arc;

/// Most lines of bones one groom is given, and points a guide is compared by.
const LINES: usize = 8;
const PLACES: usize = 7;

/// What the clips of a figure make of its hair: bones after those it had, their poses, and what the guides hang on.
#[derive(Debug, Clone, Default, serde::Serialize, serde::Deserialize)]
pub struct Swayed {
    joints: Vec<Joint>,
    clips: Vec<Vec<Vec<Trs>>>,
    chains: Vec<Chain>,
    #[serde(with = "crate::shelf::as_json")] said: Vec<Said>,
    /// Of each groom, where its guides hang on other bones than before.
    hang: Vec<Option<Vec<Hang>>>,
}

/// The two lines of bones a guide goes by, and how much by each; none where it lies on the head.
type By = Option<[(u16, f32); 2]>;

/// The first bone of a line among a figure's, and how many it has.
type First = (u16, usize);

/// One line of bones: the middle of the guides that go by it.
struct Line { nodes: Vec<V3>, thick: Vec<f32> }

impl Groom {
    /// Whether any of it hangs free enough to swing.
    pub fn swings(&self) -> bool { self.swing.is_some() && self.free.iter().enumerate().any(|(g, x)| self.loose(g, *x) > 7. * self.cm) }

    /// How much of a guide hangs free, metres.
    fn loose(&self, g: usize, from: f32) -> f32 { self.tie[g][2] * (1. - from) }

    /// A place along a guide, a share of its points.
    fn along(&self, g: usize, u: f32) -> V3 {
        let x = u.clamp(0., 1.) * (self.n - 1) as f32;
        let k = (x as usize).min(self.n - 2);
        lerp(self.guides[g * self.n + k], self.guides[g * self.n + k + 1], x - k as f32)
    }

    /// Lines of bones through what hangs of it, and by which of them each guide goes: two, and how much by the second.
    fn leads(&self) -> (Vec<Line>, Vec<By>) {
        let who: Vec<usize> = (0..self.free.len()).filter(|g| self.loose(*g, self.free[*g]) > 7. * self.cm).collect();
        let mut by = vec![None; self.free.len()];
        if who.is_empty() { return (Vec::new(), by) }
        let way: Vec<[V3; PLACES]> = who.iter().map(|g| { let f = self.free[*g]; std::array::from_fn(|k| self.along(*g, f + (1. - f) * k as f32 / (PLACES - 1) as f32)) }).collect();
        let far = |a: &[V3; PLACES], b: &[V3; PLACES]| a.iter().zip(b).map(|(a, b)| len(sub(*a, *b))).sum::<f32>() / PLACES as f32;
        // The furthest from those there are, until all are near one; then each to the middle of its own.
        let middle = |of: &mut dyn Iterator<Item = usize>| -> Option<[V3; PLACES]> {
            let (mut s, mut n) = ([[0.; 3]; PLACES], 0f32);
            for i in of { (0..PLACES).for_each(|k| s[k] = add(s[k], way[i][k])); n += 1. }
            (n > 0.).then(|| s.map(|p| mul(p, 1. / n)))
        };
        let mut mid = vec![middle(&mut (0..who.len())).expect("some")];
        let mut whole = true;
        while mid.len() < LINES {
            let own: Vec<f32> = way.iter().map(|w| mid.iter().map(|m| far(w, m)).fold(f32::MAX, f32::min)).collect();
            let mut sorted = own.clone();
            sorted.sort_by(f32::total_cmp);
            if sorted[sorted.len() * 9 / 10] < 4.5 * self.cm { break }
            let k = (0..own.len()).max_by(|a, b| own[*a].total_cmp(&own[*b]).then(b.cmp(a))).expect("some");
            // The middle of them all is no one's place, once there is more than one.
            if std::mem::take(&mut whole) { mid[0] = way[k]; continue }
            mid.push(way[k]);
            for _ in 0..4 {
                let of: Vec<usize> = way.iter().map(|w| (0..mid.len()).min_by(|a, b| far(w, &mid[*a]).total_cmp(&far(w, &mid[*b]))).expect("one")).collect();
                for (m, at) in mid.iter_mut().enumerate() { if let Some(x) = middle(&mut (0..way.len()).filter(|i| of[*i] == m)) { *at = x } }
            }
        }
        for (i, g) in who.iter().enumerate() {
            let mut d: Vec<(f32, u16)> = mid.iter().enumerate().map(|(k, m)| (far(&way[i], m), k as u16)).collect();
            d.sort_by(|a, b| a.0.total_cmp(&b.0).then(a.1.cmp(&b.1)));
            // Half by each where it is as near to both.
            let two = d.get(1).map_or(0., |b| 0.5 * (1. - 2.2 * (b.0 - d[0].0) / (b.0 + d[0].0).max(1e-6)).max(0.));
            by[*g] = Some([(d[0].1, 1. - two), (d.get(1).map_or(0, |x| x.1), two)]);
        }
        let lines = mid.iter().enumerate().map(|(m, at)| {
            let long: f32 = at.windows(2).map(|w| len(sub(w[1], w[0]))).sum();
            let n = match self.swing { Some(s) if s.bones > 0 => (s.bones as usize / mid.len()).max(1), _ => ((long / (8.5 * self.cm)).round() as usize).clamp(2, 5) };
            let nodes = super::comb::even(at, n + 1);
            let own: Vec<usize> = who.iter().enumerate().filter(|(_, g)| by[**g].is_some_and(|b| b[0].0 as usize == m)).map(|x| x.0).collect();
            let thick = (0..=n).map(|k| {
                let k = k * (PLACES - 1) / n;
                let mut d: Vec<f32> = own.iter().map(|i| len(sub(way[*i][k], at[k]))).collect();
                d.sort_by(f32::total_cmp);
                d.get(d.len() / 2).copied().unwrap_or(0.01).clamp(0.6 * self.cm, 2.4 * self.cm)
            }).collect();
            Line { nodes, thick }
        }).collect();
        (lines, by)
    }
}

/// The hair of a figure in each of its clips.
pub fn swayed(f: &Figure, kept: &Kept, quick: bool) -> Swayed {
    let mut out = Swayed { clips: f.clips.iter().map(|c| vec![Vec::new(); c.frames.len()]).collect(), ..Default::default() };
    let mut sways = Vec::new();
    // Of each line of each groom: its first bone among the new ones, and how many.
    let mut at: Vec<(Vec<First>, Vec<By>)> = Vec::new();
    let mut next = f.joints.len();
    let grooms: Vec<(Vec<Line>, Vec<By>)> = f.grooms.iter().map(|g| if g.swings() { g.leads() } else { (Vec::new(), Vec::new()) }).collect();
    let all: Vec<(V3, f32)> = grooms.iter().flat_map(|g| &g.0).flat_map(|l| { let mut s = 0.; l.nodes.iter().enumerate().map(move |(k, p)| { if k > 0 { s += len(sub(*p, l.nodes[k - 1])) } (*p, s * 1.5) }) }).collect();
    if all.is_empty() { return Swayed { hang: vec![None; f.grooms.len()], ..out } }
    let under = Figure { mesh: f.mesh.clone(), skin: f.skin.clone(), joints: f.joints.clone(), ..Default::default() };
    // A hat goes with the head and the hair under it: beside its brim a lock would be thrown out from under it.
    let under = match (&f.bare, f.joints.iter().position(|j| crate::rig::moved::plain(&j.name) == "head")) {
        (Some(bare), Some(head)) => {
            let own: std::collections::HashSet<[u32; 3]> = bare.mesh.positions.iter().map(|p| p.map(f32::to_bits)).collect();
            let hat = |v: u32| !own.contains(&under.mesh.positions[v as usize].map(f32::to_bits)) && under.skin[v as usize].iter().filter(|h| h.0 as usize == head).map(|h| h.1).sum::<f32>() > 0.99;
            let tris: Vec<[u32; 3]> = under.mesh.tris().collect();
            let on: Vec<bool> = tris.iter().map(|t| !t.iter().all(|v| hat(*v))).collect();
            if on.contains(&false) { under.with_faces(|t| on[t]) } else { under }
        }
        _ => under,
    };
    let wall = crate::rig::swing::wall(&under, f, false, &all);
    for (g, (lines, by)) in f.grooms.iter().zip(grooms) {
        let mut firsts = Vec::new();
        for l in lines {
            // Held by what its guides hang on most where they come free.
            let holder = { let near = (0..g.guides.len()).min_by(|a, b| len(sub(g.guides[*a], l.nodes[0])).total_cmp(&len(sub(g.guides[*b], l.nodes[0])))).expect("guides"); g.hang[near].iter().max_by(|a, b| a.1.total_cmp(&b.1)).expect("four").0 };
            firsts.push((next as u16, l.nodes.len() - 1));
            next += l.nodes.len() - 1;
            sways.push(crate::rig::swing::line_of(&g.kind, g.swing.unwrap_or(Swing { amount: 1., bones: 0 }), l.nodes, l.thick, holder, wall.clone()));
        }
        at.push((firsts, by));
    }
    let bare = Figure { mesh: f.mesh.clone(), skin: f.skin.clone(), joints: f.joints.clone(), ..Default::default() };
    let made = crate::rig::swing::swung(&bare, &sways, &f.clips, kept, quick);
    (out.joints, out.clips, out.chains, out.said) = (made.joints, made.clips, made.chains, made.said);
    out.hang = f.grooms.iter().zip(&at).map(|(g, (firsts, by))| (!firsts.is_empty()).then(|| {
        by.par_iter().enumerate().flat_map_iter(|(i, by)| (0..g.n).map(move |k| {
            let was = g.hang[i * g.n + k];
            let Some(by) = by else { return was };
            let u = (k as f32 / (g.n - 1) as f32 - g.free[i]) / (1. - g.free[i]).max(1e-3);
            if u <= 0. { return was }
            let mut w: Vec<(u16, f32)> = Vec::new();
            let mut put = |j: u16, x: f32| if x > 0. { match w.iter_mut().find(|a| a.0 == j) { Some(a) => a.1 += x, None => w.push((j, x)) } };
            for (line, much) in by {
                let (first, n) = firsts[*line as usize];
                let x = u * n as f32 - 0.5;
                let own = ease((x + 0.5) / 0.6);
                was.iter().for_each(|h| put(h.0, h.1 * much * (1. - own)));
                let k = x.floor().clamp(0., n as f32 - 1.);
                let t = if k as usize + 1 < n { (x - k).clamp(0., 1.) } else { 0. };
                put(first + k as u16, much * own * (1. - t));
                put(first + k as u16 + 1, much * own * t);
            }
            hang_on(w, 4)
        })).collect()
    })).collect();
    for (g, (firsts, _)) in f.grooms.iter().zip(&at) { together(&out.joints, &mut out.clips, firsts, f.joints.len(), g.style.rope <= 0.) }
    // What the wind plays with, or water: waves that run down it, as many whole ones as a clip has time for.
    let mut line = 0;
    for (g, (firsts, _)) in f.grooms.iter().zip(&at) {
        let blow = len(g.wind);
        for (first, n) in firsts {
            line += 1;
            if blow < 0.05 && !g.float { continue }
            let seed = |k: u32| luck(g.seed, line, 300 + k);
            for (c, frames) in f.clips.iter().zip(&mut out.clips) {
                let long = c.length().max(0.1);
                let (rate, much) = if g.float { (0.22, 5.5f32) } else { (0.75 + 0.25 * blow.min(2.), 3.5 * blow.min(1.6)) };
                let turns = |by: f32| (long * rate * by).round().max(1.);
                let (a, b) = (turns(1.), turns(1.7 + 0.5 * seed(0)));
                let count = frames.len().max(2) - 1;
                for (i, pose) in frames.iter_mut().enumerate() {
                    let t = i as f32 / count as f32 * std::f32::consts::TAU;
                    for k in 0..*n {
                        let o = *first as usize - f.joints.len() + k;
                        let down = unit(out.joints.get(o + 1).filter(|_| k + 1 < *n).map_or([0., 0., -1.], |j| j.rest.t));
                        let side = unit(cross(down, if down[2].abs() > 0.8 { [0., 1., 0.] } else { [0., 0., 1.] }));
                        let lag = k as f32 * 0.95 - seed(1) * std::f32::consts::TAU;
                        let x = much * (0.5 + 0.5 * k as f32 / (*n as f32)) * ((a * t - lag).sin() + 0.45 * (b * t - 1.4 * lag).sin());
                        let y = much * 0.55 * (a * t - lag + 1.9 + seed(2)).sin();
                        let q = qmul(axis(side, x.to_radians()), axis(unit(cross(side, down)), y.to_radians()));
                        pose[o].r = norm(qmul(pose[o].r, q));
                    }
                }
            }
        }
    }
    out
}

/// Lines of one head of hair move as one: each was let fall by itself, so one folds on a shoulder where its neighbour slides
/// off, and what hangs between two that turn apart is drawn into a rope, for a mean of two turns is shorter than either. Each
/// bone takes a share of how those above, below and, where hair is no plaits, beside it have turned; its line stays as long.
fn together(joints: &[Joint], clips: &mut [Vec<Vec<Trs>>], firsts: &[First], from: usize, beside: bool) {
    // Every bone of a line against what holds it, as it was made.
    let lines: Vec<(usize, Vec<Trs>, Option<_>)> = firsts.iter().map(|(first, n)| {
        let o = *first as usize - from;
        let mut at: Vec<Trs> = Vec::new();
        for j in &joints[o..o + n] { at.push(at.last().map_or(j.rest, |up: &Trs| up.then(&j.rest))) }
        (o, at, joints[o].parent)
    }).collect();
    let near: Vec<Vec<(usize, f32)>> = lines.iter().enumerate().map(|(i, a)| lines.iter().enumerate().filter(|(j, b)| beside && i != *j && a.2 == b.2).map(|(j, b)| {
        let n = a.1.len().min(b.1.len());
        let d = (0..n).map(|k| len(sub(a.1[k].t, b.1[k].t))).sum::<f32>() / n as f32;
        (j, 0.75 * (-(d / 0.075).powi(2)).exp())
    }).filter(|x| x.1 > 0.02).collect()).collect();
    clips.par_iter_mut().flatten().for_each(|pose| {
        // How each has turned from there.
        let mut gone: Vec<Vec<Q>> = lines.iter().map(|(o, rest, _)| {
            let mut r = [0., 0., 0., 1.];
            rest.iter().enumerate().map(|(k, was)| { r = qmul(r, pose[o + k].r); norm(qmul(r, inv(was.r))) }).collect()
        }).collect();
        for _ in 0..2 {
            let was = gone.clone();
            for (i, line) in gone.iter_mut().enumerate() {
                for (k, q) in line.iter_mut().enumerate() {
                    let own = was[i][k];
                    let mut sum = own;
                    let mut put = |o: Q, w: f32| { let w = if (0..4).map(|c| o[c] * own[c]).sum::<f32>() < 0. { -w } else { w }; (0..4).for_each(|c| sum[c] += o[c] * w) };
                    put(if k > 0 { was[i][k - 1] } else { [0., 0., 0., 1.] }, 0.35);
                    if let Some(o) = was[i].get(k + 1) { put(*o, 0.35) }
                    for (j, w) in &near[i] { if let Some(o) = was[*j].get(k) { put(*o, *w) } }
                    *q = norm(sum);
                }
            }
        }
        for ((o, rest, _), gone) in lines.iter().zip(&gone) {
            let mut up = [0., 0., 0., 1.];
            for (k, was) in rest.iter().enumerate() {
                let r = norm(qmul(gone[k], was.r));
                pose[o + k].r = norm(qmul(inv(up), r));
                up = r;
            }
        }
    });
}

impl Swayed {
    /// Puts the bones in a figure or a sparser version of it.
    pub fn onto(&self, f: &mut Figure) {
        if self.joints.is_empty() { return }
        f.joints.extend(self.joints.iter().cloned());
        for (c, own) in f.clips.iter_mut().zip(&self.clips) {
            c.frames.iter_mut().zip(own).for_each(|(f, o)| f.extend(o));
        }
        for (g, h) in f.grooms.iter_mut().zip(&self.hang) {
            if let Some(h) = h { *g = Arc::new(Groom { hang: h.clone(), ..(**g).clone() }) }
        }
        f.chains.extend(self.chains.iter().cloned());
        f.swung.extend(self.said.iter().cloned());
    }
}
