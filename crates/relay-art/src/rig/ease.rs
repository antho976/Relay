//! Cloth that a pose draws out to several times its size, given back what it is short of. Bones that part
//! have a point between them go half by each and its neighbour by one: over a knee, at a fork, where a tail is
//! sat on. Real cloth would take from all round it there. So each frame's cloth is let draw together where any frame
//! of any clip has it drawn out, and what it did then is kept as a few shapes, each with an amount a frame.

use super::math::invert;
use super::{Clip, Figure, Morph};
use rayon::prelude::*;
use relay_mesh::math::{add, cross, dot, len, mul, sub, unit, V3, Xf};
use std::collections::HashMap;

/// A thread drawn out to more than this, and by so many metres, is one that parts.
const PARTS: f32 = 2.2;
const LONGER: f32 = 0.008;
/// And is let come back to this, what is within so far of it along the cloth giving way.
const GIVE: f32 = 1.45;
const WIDE: f32 = 0.16;
/// Rounds it draws together in.
const ROUNDS: usize = 160;
/// Most shapes for it, and how far off a point may be left, metres.
pub(super) const MOST: usize = 14;
const LEFT: f32 = 0.004;

/// Where each point goes in one shape; and by clip, frame and shape how much of it there is.
type Shape = Vec<(u32, V3)>;
type Amounts = Vec<Vec<Vec<f32>>>;

/// The threads of a figure's clothes where they part in its clips.
struct Cloth {
    /// The points that may give way, one for all that lie in one place, and those.
    own: Vec<u32>,
    of: Vec<Vec<u32>>,
    /// Which two (by `own`), and how long.
    ties: Vec<([u32; 2], f32)>,
    /// How much each may move: none at the edge of it.
    free: Vec<f32>,
    /// The faces at them, by all points of the figure, and which of the three is which of these; turned so that they look away from the body.
    round: Vec<([u32; 3], [Option<u32>; 3])>,
    /// How much each lies on a limb, and does not swing free of it.
    lies: Vec<f32>,
}

/// Which frames are looked at: every second one, and what is between two goes between them.
fn frames(f: &Figure) -> Vec<(usize, usize)> {
    f.clips.iter().enumerate().flat_map(|(c, clip)| (0..clip.frames.len()).filter(|i| i % 2 == 0 || i + 1 == clip.frames.len()).map(move |i| (c, i)).collect::<Vec<_>>()).collect()
}

/// How much of each shape it has already a frame has.
fn amounts(f: &Figure, c: usize, i: usize) -> &[f32] { f.clips[c].morphs.get(i).map_or(&[], |m| m) }

fn cloth(f: &Figure, all: &[(usize, usize)], k: f32) -> Option<Cloth> {
    let worn = f.mesh.u32s("worn")?;
    let rest = &f.mesh.positions;
    let tris: Vec<([u32; 3], u32)> = f.mesh.tris().zip(worn).filter(|x| *x.1 > 0).map(|(t, w)| (t, w / 2)).collect();
    // Points on the edge of a picture are there twice.
    let mut place: HashMap<(u32, [u32; 3]), u32> = HashMap::new();
    let mut one: Vec<u32> = (0..rest.len() as u32).collect();
    for (t, w) in &tris { for v in t { one[*v as usize] = *place.entry((*w, rest[*v as usize].map(f32::to_bits))).or_insert(*v) } }
    let mut ties: Vec<[u32; 2]> = tris.iter().flat_map(|(t, _)| (0..3).map(|i| { let (a, b) = (one[t[i] as usize], one[t[(i + 1) % 3] as usize]); [a.min(b), a.max(b)] })).filter(|t| t[0] != t[1]).collect();
    ties.sort_unstable();
    ties.dedup();
    let long: Vec<f32> = ties.iter().map(|t| len(sub(rest[t[0] as usize], rest[t[1] as usize]))).collect();
    let parts: Vec<bool> = all.par_iter().fold(|| vec![false; ties.len()], |mut out, (c, i)| {
        let at = f.posed(&f.clips[*c].frames[*i], amounts(f, *c, *i));
        for ((o, t), l) in out.iter_mut().zip(&ties).zip(&long) { let d = len(sub(at[t[0] as usize], at[t[1] as usize])); if d > l * PARTS && d - l > LONGER * k { *o = true } }
        out
    }).reduce(|| vec![false; ties.len()], |mut a, b| { a.iter_mut().zip(b).for_each(|(a, b)| *a |= b); a });
    if !parts.contains(&true) { return None }
    let mut near: HashMap<u32, Vec<(u32, f32)>> = HashMap::new();
    for (t, l) in ties.iter().zip(&long) { near.entry(t[0]).or_default().push((t[1], *l)); near.entry(t[1]).or_default().push((t[0], *l)) }
    let mut far: HashMap<u32, f32> = ties.iter().zip(&parts).filter(|x| *x.1).flat_map(|(t, _)| t.map(|v| (v, 0.))).collect();
    let mut todo: std::collections::VecDeque<u32> = { let mut v: Vec<u32> = far.keys().copied().collect(); v.sort_unstable(); v.into() };
    while let Some(v) = todo.pop_front() {
        let d = far[&v];
        for (n, l) in &near[&v] { if d + l < far.get(n).copied().unwrap_or(WIDE * k) - 1e-6 { far.insert(*n, d + l); todo.push_back(*n) } }
    }
    let mut own: Vec<u32> = far.keys().copied().collect();
    own.sort_unstable();
    let nth: HashMap<u32, u32> = own.iter().enumerate().map(|(i, v)| (*v, i as u32)).collect();
    let mut of: Vec<Vec<u32>> = vec![Vec::new(); own.len()];
    let mut met: Vec<u32> = tris.iter().flat_map(|t| t.0).collect();
    met.sort_unstable();
    met.dedup();
    for v in met { if let Some(i) = nth.get(&one[v as usize]) { of[*i as usize].push(v) } }
    let tris: Vec<([u32; 3], bool)> = f.mesh.tris().zip(worn).filter(|x| *x.1 > 0).map(|(t, w)| (t, !w.is_multiple_of(2))).collect();
    let ties = ties.iter().zip(&long).filter_map(|(t, l)| Some(([*nth.get(&t[0])?, *nth.get(&t[1])?], *l))).collect();
    let free = own.iter().map(|v| ((1. - far[v] / (WIDE * k)) * 4.).clamp(0., 1.)).collect();
    let swings = super::swing::added(f);
    let lies = own.iter().map(|v| 1. - f.skin[*v as usize].iter().filter(|x| swings.get(x.0 as usize) == Some(&true)).map(|x| x.1).sum::<f32>().clamp(0., 1.)).collect();
    let round = tris.iter().filter_map(|(t, inner)| {
        let at = t.map(|v| nth.get(&one[v as usize]).copied());
        at.iter().any(Option::is_some).then_some(if *inner { ([t[0], t[2], t[1]], [at[0], at[2], at[1]]) } else { (*t, at) })
    }).collect();
    Some(Cloth { own, of, ties, free, round, lies })
}

/// How each point would go for no thread of it to be drawn out so far.
fn drawn(c: &Cloth, at: &[V3]) -> Vec<V3> {
    let was: Vec<V3> = c.own.iter().map(|v| at[*v as usize]).collect();
    let mut x = was.clone();
    let mut out = vec![[0f32; 3]; x.len()];
    for (t, nth) in &c.round {
        let [a, b, e] = t.map(|v| at[v as usize]);
        let n = cross(sub(b, a), sub(e, a));
        for i in nth.iter().flatten() { out[*i as usize] = add(out[*i as usize], n) }
    }
    out.iter_mut().for_each(|n| *n = unit(*n));
    let mut by = vec![([0f32; 3], 0f32); x.len()];
    for _ in 0..ROUNDS {
        by.fill(([0.; 3], 0.));
        let mut any = false;
        for (t, l) in &c.ties {
            let [a, b] = t.map(|v| v as usize);
            let d = sub(x[a], x[b]);
            let far = dot(d, d);
            if far <= (l * GIVE).powi(2) { continue }
            any = true;
            let (wa, wb, far) = (c.free[a], c.free[b], far.sqrt());
            if wa + wb <= 0. { continue }
            let go = mul(d, (far - l * GIVE) / far / (wa + wb));
            by[a] = (sub(by[a].0, mul(go, wa)), by[a].1 + 1.);
            by[b] = (add(by[b].0, mul(go, wb)), by[b].1 + 1.);
        }
        if !any { break }
        // Two that pull at once are not given way to twice.
        x.iter_mut().zip(&by).filter(|b| b.1.1 > 0.).for_each(|(x, (d, n))| *x = add(*x, mul(*d, 1.6 / n.max(1.6))));
        // Over what is round the short way is through it: it may slide and lift, and not go in. What swings has nothing in it.
        x.iter_mut().zip(&was).zip(out.iter().zip(&c.lies)).for_each(|((x, was), (n, lies))| { let deep = dot(sub(*x, *was), *n); if deep < 0. { *x = sub(*x, mul(*n, deep * lies)) } });
    }
    x.iter().zip(&was).map(|(a, b)| sub(*a, *b)).collect()
}

/// A way in a pose as it is before the pose's transform; where that has a point go by bones that turn against each other it
/// says little, and is then not made to give more than it can.
fn before(m: &Xf, d: V3) -> V3 {
    // The least squares way, held.
    let a: [[f64; 3]; 3] = std::array::from_fn(|r| std::array::from_fn(|c| m.0[r][c]));
    let mut s = [[0f64; 4]; 3];
    for (r, row) in s.iter_mut().enumerate() { for (c, x) in row.iter_mut().enumerate().take(3) { *x = (0..3).map(|k| a[k][r] * a[k][c]).sum::<f64>() + if r == c { 0.02 } else { 0. } } }
    let b: V3 = std::array::from_fn(|r| (0..3).map(|k| a[k][r] * d[k] as f64).sum::<f64>() as f32);
    let i = invert(&Xf(s));
    std::array::from_fn(|r| (0..3).map(|c| i.0[r][c] * b[c] as f64).sum::<f64>() as f32)
}

/// The shapes that hold the clothes together, and how much of each every frame of every clip has.
/// At most `most` of them.
pub(super) fn eased(f: &Figure, most: usize) -> (Vec<Shape>, Amounts) {
    let none = || (Vec::new(), f.clips.iter().map(|c| vec![Vec::new(); c.frames.len()]).collect());
    let (all, k) = (frames(f), super::poke::size(f));
    let Some(c) = cloth(f, &all, k) else { return none() };
    let mut left: Vec<Vec<V3>> = all.par_iter().map(|(n, i)| {
        let pose = &f.clips[*n].frames[*i];
        let by = f.moves(pose);
        drawn(&c, &f.posed(pose, amounts(f, *n, *i))).into_iter().zip(&c.own).map(|(d, v)| if dot(d, d) < 1e-10 { [0.; 3] } else { before(&super::blend(&by, &f.skin[*v as usize]), d) }).collect()
    }).collect();
    let mut shapes: Vec<Shape> = Vec::new();
    let mut much: Vec<Vec<f32>> = Vec::new();
    let sum = |a: &[V3], b: &[V3]| a.iter().zip(b).map(|(a, b)| dot(*a, *b) as f64).sum::<f64>();
    while shapes.len() < most {
        // From the frame that has the most left, to the way most of them go.
        let Some((at, worst)) = left.par_iter().map(|p| p.iter().map(|d| dot(*d, *d)).fold(0., f32::max)).collect::<Vec<_>>().into_iter().enumerate().max_by(|a, b| a.1.total_cmp(&b.1).then(b.0.cmp(&a.0))) else { break };
        if worst < (LEFT * k).powi(2) { break }
        let mut shape = left[at].clone();
        let mut amount = Vec::new();
        for _ in 0..12 {
            let l = sum(&shape, &shape).max(1e-18);
            amount = left.par_iter().map(|p| sum(p, &shape) / l).collect::<Vec<f64>>();
            let l = amount.iter().map(|a| a * a).sum::<f64>().max(1e-18);
            shape = (0..shape.len()).into_par_iter().map(|v| std::array::from_fn(|i| (left.iter().zip(&amount).map(|(p, a)| p[v][i] as f64 * a).sum::<f64>() / l) as f32)).collect();
        }
        // One whole is the most any frame has of it.
        let peak = amount.iter().copied().fold(0f64, |a, b| if b.abs() > a.abs() { b } else { a });
        if peak.abs() < 1e-9 { break }
        let shape: Vec<V3> = shape.into_iter().map(|d| mul(d, peak as f32)).collect();
        let l = sum(&shape, &shape).max(1e-18);
        let a: Vec<f32> = left.par_iter().map(|p| ((sum(p, &shape) / l).clamp(-1., 1.) * 1e3).round() as f32 / 1e3).collect();
        left.par_iter_mut().zip(&a).for_each(|(p, a)| p.iter_mut().zip(&shape).for_each(|(p, s)| *p = sub(*p, mul(*s, *a))));
        let mut moves: Vec<(u32, V3)> = shape.iter().zip(&c.of).filter(|(d, _)| len(**d) > 1e-4 * k).flat_map(|(d, of)| of.iter().map(|v| (*v, *d))).collect();
        moves.sort_unstable_by_key(|m| m.0);
        shapes.push(moves);
        much.push(a);
    }
    let amounts = f.clips.iter().enumerate().map(|(n, clip)| {
        let own: Vec<(usize, usize)> = all.iter().enumerate().filter(|x| x.1.0 == n).map(|(j, x)| (x.1, j)).collect();
        (0..clip.frames.len()).map(|i| {
            let b = own.partition_point(|o| o.0 < i).min(own.len() - 1);
            let a = if own[b].0 > i { b - 1 } else { b };
            much.iter().map(|m| (m[own[a].1] + m[own[b].1]) / 2.).collect()
        }).collect()
    }).collect();
    (shapes, amounts)
}

/// What is no part of a garment's sheet goes along with where it lies on it.
pub(super) fn along(shapes: Vec<Shape>, riders: &[(u32, u32)]) -> Vec<Shape> {
    shapes.into_iter().map(|mut s| {
        let of: HashMap<u32, V3> = s.iter().copied().collect();
        s.retain(|m| riders.binary_search_by_key(&m.0, |r| r.0).is_err());
        s.extend(riders.iter().filter_map(|(v, n)| Some((*v, *of.get(n)?))));
        s.sort_unstable_by_key(|m| m.0);
        s
    }).collect()
}

/// A figure with these on it, for what is asked of it next.
pub(super) fn with(f: &Figure, shapes: &[Shape], amounts: &[Vec<Vec<f32>>]) -> Figure {
    let morphs = shapes.iter().map(|m| Morph { name: String::new(), moves: m.clone() }).collect();
    let clips = f.clips.iter().zip(amounts).map(|(c, a)| Clip { morphs: a.clone(), ..c.clone() }).collect();
    Figure { morphs, clips, ..f.clone() }
}
