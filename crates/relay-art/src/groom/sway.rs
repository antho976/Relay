//! Hair that swings: what hangs of it goes by a few lines of bones, moved through every clip by what
//! moves ropes. The guides hang on those bones, so strands and strips follow by the same weights.

use super::{ease, luck, Groom};
use crate::recipe::Swing;
use crate::rig::math::{axis, between, inv, norm, qmul, turn, Trs, Q};
use crate::rig::swing::{Chain, Kept, Said};
use crate::rig::{globals, hang_on, Clip, Figure, Hang, Joint};
use rayon::prelude::*;
use relay_mesh::math::{add, cross, dot, len, lerp, mul, sub, unit, V3};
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
    let mut tips: Vec<Vec<V3>> = Vec::new();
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
    // It is made of so many triangles and no more: spent on what hair can come to, they follow a shirt's folds, where those of a
    // whole figure lie below them and hair sinks in. Plates are left whole: one skin is laid round all of them.
    let whole = under.mesh.u32s("plate").is_some_and(|p| p.iter().any(|p| *p > 0));
    let close = (!whole).then(|| {
        let at = &under.mesh.positions;
        let near: Vec<bool> = at.par_iter().map(|p| all.iter().any(|(q, free)| len(sub(*p, *q)) < free * 0.5 + 0.12)).collect();
        let tris: Vec<[u32; 3]> = under.mesh.tris().collect();
        under.with_faces(|t| tris[t].iter().any(|v| near[*v as usize]))
    }).filter(|c| c.mesh.faces() > 0);
    let wall = crate::rig::veil::guarded(crate::rig::swing::wall(close.as_ref().unwrap_or(&under), f, false, &all, &[]), f);
    for (g, (lines, by)) in f.grooms.iter().zip(grooms) {
        let mut firsts = Vec::new();
        tips.push(lines.iter().map(|l| l.nodes[l.nodes.len() - 1]).collect());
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
    for ((g, (firsts, _)), tips) in f.grooms.iter().zip(&at).zip(&tips) { if g.style.rope <= 0. { outside(&under, &f.clips, &out.joints, &mut out.clips, firsts, tips, f.joints.len()) } }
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

/// After that a line may lie in what is worn: each bone turns out again until its end and its middle are as high over the
/// shirt or the skin as they were made, `HIGH` at most. What hangs below is moved along, as long as it was.
fn outside(wall: &Figure, body: &[Clip], joints: &[Joint], clips: &mut [Vec<Vec<Trs>>], firsts: &[First], tips: &[V3], from: usize) {
    const HIGH: f32 = 0.03;
    const FAR: f32 = 0.09;
    const DEEP: f32 = 0.20;
    if firsts.is_empty() { return }
    let home = globals(&wall.joints, &wall.rest());
    // Of each line: its first bone, how each bone stands in its holder's space at rest, and its end in its last bone's.
    let lines: Vec<(usize, usize, Vec<Trs>, V3)> = firsts.iter().zip(tips).filter_map(|((first, n), tip)| {
        let o = *first as usize - from;
        let holder = joints[o].parent?;
        let mut at: Vec<Trs> = Vec::new();
        for j in &joints[o..o + n] { at.push(at.last().map_or(j.rest, |up: &Trs| up.then(&j.rest))) }
        let end = Trs::at(*tip).from(&home[holder].then(at.last()?)).t;
        Some((o, holder, at, end))
    }).collect();
    let end = |line: &(usize, usize, Vec<Trs>, V3), k: usize| if k + 1 < line.2.len() { joints[line.0 + k + 1].rest.t } else { line.3 };
    // What can be lain on: what has nothing before it, or a shirt's lining and the skin in it would push hair inward.
    let (at, out) = (&wall.mesh.positions, crate::rig::smooth_normals(&wall.mesh));
    let mut near = super::head::Near::new(0.02);
    (0..at.len()).for_each(|v| near.put(at[v], v as u32));
    let places: Vec<V3> = lines.iter().flat_map(|l| l.2.iter().map(|b| home[l.1].then(b).t)).chain(tips.iter().copied()).collect();
    let bare: Vec<u32> = (0..at.len() as u32).into_par_iter().filter(|v| {
        let (p, n) = (at[*v as usize], out[*v as usize]);
        places.iter().any(|q| len(sub(p, *q)) < 0.25) && !near.any(p, 0.04, |o| {
            let d = sub(at[o as usize], p);
            let high = dot(d, n);
            high > 0.0008 && high < 0.04 && len(sub(d, mul(n, high))) < 0.008
        })
    }).collect();
    if bare.is_empty() { return }
    let normal: Vec<V3> = bare.iter().map(|v| out[*v as usize]).collect();
    // How high a place is over the few nearest, and which way is out.
    let high = |p: V3, at: &[V3], out: &[V3], near: &super::head::Near| -> Option<(f32, V3)> {
        let four = near.nearest::<4>(p, at, |_| true);
        if four.first().is_none_or(|x| x.0 > DEEP) { return None }
        let (mut h, mut n, mut all) = (0., [0.; 3], 0.);
        for (d, i) in four.iter().copied() { let w = 1. / (d * d + 1e-5); h += w * dot(sub(p, at[i as usize]), out[i as usize]); n = add(n, mul(out[i as usize], w)); all += w }
        // A shoulder that comes up under it may have it far inside: only what is out in the air is let be.
        (h < 0. || four[0].0 < FAR).then(|| (h / all, unit(n)))
    };
    let still: Vec<V3> = bare.iter().map(|v| at[*v as usize]).collect();
    let cells = |at: &[V3]| { let mut c = super::head::Near::new(0.03); at.iter().enumerate().for_each(|(i, p)| c.put(*p, i as u32)); c };
    let first = cells(&still);
    // Half way along each bone and at its end, as it was made; what hung in the air then lies on what comes to it, not half in it.
    let made: Vec<Vec<[f32; 2]>> = lines.iter().map(|l| (0..l.2.len()).map(|k| {
        let b = home[l.1].then(&l.2[k]);
        [0.5, 1.].map(|t| high(b.point(mul(end(l, k), t)), &still, &normal, &first).map_or(HIGH, |x| x.0.clamp(0., HIGH)))
    }).collect()).collect();
    for (clip, frames) in body.iter().zip(clips) {
        let own: Vec<usize> = lines.iter().flat_map(|l| l.0..l.0 + l.2.len()).collect();
        let fell: Vec<Vec<Q>> = frames.iter().map(|p| own.iter().map(|j| p[*j].r).collect()).collect();
        clip.frames.par_iter().zip(&mut *frames).for_each(|(body, pose)| {
            let now = globals(&wall.joints, body);
            let there = wall.points(body, &bare);
            let by = wall.moves(body);
            let out: Vec<V3> = bare.iter().zip(&normal).map(|(v, n)| {
                let m = crate::rig::blend(&by, &wall.skin[*v as usize]);
                unit(sub(m.point(add(wall.mesh.positions[*v as usize], mul(*n, 0.01))), m.point(wall.mesh.positions[*v as usize])))
            }).collect();
            let cells = cells(&there);
            for (l, made) in lines.iter().zip(&made) {
                // What hangs below one that is turned out is moved along and falls as it fell: turned with it, it would stand out in the air.
                let (mut up, mut fell) = (now[l.1], now[l.1]);
                // Which way it hung off the head: there it slides down from a shoulder that has come up right under it.
                let hung = sub(l.2[0].then(&Trs::at(end(l, 0))).t, [0.; 3]);
                let hung = turn(home[l.1].r, hung);
                let away = turn(now[l.1].r, turn(inv(home[l.1].r), unit([hung[0], hung[1], 0.])));
                for (k, made) in made.iter().enumerate() {
                    fell = fell.then(&pose[l.0 + k]);
                    let mut b = Trs { r: fell.r, ..up.then(&pose[l.0 + k]) };
                    for _ in 0..8 {
                        let to = turn(b.r, end(l, k));
                        // The one that lies deeper for its place says how far the end goes.
                        let go = [0.5, 1.].iter().zip(made).filter_map(|(t, least)| {
                            let (h, n) = high(add(b.t, mul(to, *t)), &there, &out, &cells)?;
                            (h < *least).then(|| ((least - h).min(FAR) / t, n))
                        }).max_by(|a, b| a.0.total_cmp(&b.0));
                        let Some((much, n)) = go else { break };
                        // Pushed against its own length it would stay where it is: only what goes across it turns it.
                        let (d, across) = (unit(to), |v: V3| sub(v, mul(unit(to), dot(v, unit(to)))));
                        let out = across(n);
                        let way = unit(add(out, mul(across(away), (1. - len(out) / 0.7).max(0.))));
                        b.r = norm(qmul(between(d, unit(add(to, mul(way, much)))), b.r));
                    }
                    pose[l.0 + k].r = b.from(&up).r;
                    up = b;
                }
            }
        });
        gently(frames, &own, &fell, (clip.fps * 0.1).round().max(1.) as usize, clip.looped);
    }
}

/// How far each bone was turned out goes evenly from frame to frame: a lock that comes free of a shoulder in one frame would jump,
/// and a clip that goes round would not end as it starts.
fn gently(frames: &mut [Vec<Trs>], own: &[usize], fell: &[Vec<Q>], wide: usize, round: bool) {
    let n = frames.len();
    if n < 3 { return }
    let much: Vec<Vec<Q>> = frames.iter().zip(fell).map(|(p, fell)| own.iter().zip(fell).map(|(j, was)| norm(qmul(inv(*was), p[*j].r))).collect()).collect();
    for (i, pose) in frames.iter_mut().enumerate() {
        for (k, j) in own.iter().enumerate() {
            let mid = much[if round { i % (n - 1) } else { i }][k];
            let mut sum = [0f32; 4];
            for d in -(wide as i32)..=wide as i32 {
                let at = i as i32 + d;
                let at = if round { at.rem_euclid(n as i32 - 1) } else { at.clamp(0, n as i32 - 1) } as usize;
                let (q, w) = (much[at][k], (wide as i32 + 1 - d.abs()) as f32);
                let w = if (0..4).map(|c| q[c] * mid[c]).sum::<f32>() < 0. { -w } else { w };
                (0..4).for_each(|c| sum[c] += q[c] * w);
            }
            pose[*j].r = norm(qmul(fell[i][k], norm(sum)));
        }
    }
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

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_lock_pushed_out_in_one_frame_does_not_jump_and_a_round_clip_ends_as_it_starts() {
        let still = [0., 0., 0., 1.];
        let mut frames = vec![vec![Trs::HERE]; 21];
        // Turned out far in the last frame alone, as where a hair's breadth says whether it is.
        frames[20][0].r = axis([1., 0., 0.], 0.6);
        gently(&mut frames, &[0], &vec![vec![still]; 21], 3, true);
        let apart = |a: Q, b: Q| 2. * (0..4).map(|c| a[c] * b[c]).sum::<f32>().abs().min(1.).acos();
        assert!(apart(frames[0][0].r, frames[20][0].r) < 1e-3);
        let mut frames = vec![vec![Trs::HERE]; 21];
        frames[10][0].r = axis([1., 0., 0.], 0.6);
        gently(&mut frames, &[0], &vec![vec![still]; 21], 3, true);
        let most = frames.windows(2).map(|w| apart(w[0][0].r, w[1][0].r)).fold(0., f32::max);
        assert!(most < 0.08 && most > 0.01, "{most}");
    }
}
