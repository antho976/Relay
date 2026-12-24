//! What carries armour as its wearer moves. A plate never bends, so a lame between two bones needs a bone of
//! its own, turned by its share about the joint it covers (points hung on both would draw it together as the
//! joint bends). A plate that hangs from straps, a tasset or the lames of a fauld, turns about its upper edge:
//! down by its own weight, up as far as the leg under it needs. The bones are ordinary ones and their motion is
//! written into every clip, as twist bones' is ([`super::helpers`]).

use super::math::{axis, inv, norm, qmul, slerp, turn, Trs, STILL};
use super::{globals, moved, Clip, Figure, Joint};
use rayon::prelude::*;
use std::collections::HashMap;
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{add, cross, dot, len, mul, sub, unit, V3};

/// Where one lame turns and what it keeps clear with, in the space it was made in.
#[derive(Debug, Clone, PartialEq)]
pub struct Frame {
    /// Two places on its upper edge, and two at its sides where rivets hold it.
    pub top: [V3; 2],
    pub sides: [V3; 2],
    pub low: V3,
    /// Places over its inner side.
    pub inner: Vec<V3>,
    /// Down it at even steps: the line it stands round, its one side, its middle and its other side.
    pub rows: Vec<[V3; 4]>,
}

/// A lame that goes with two bones by a share: its bone, those two (the first carries the second), and how much of the second's turn.
#[derive(Debug, Clone, PartialEq)]
pub struct Slide { pub joint: usize, pub of: [usize; 2], pub share: f32 }

/// One lame of a plate that hangs, in the axes of its own bone.
#[derive(Debug, Clone, PartialEq)]
struct Leaf { joint: usize, axis: V3, low: V3, inner: Vec<V3>, most: f32 }

/// A plate that hangs: its lames from the first, each on the one before it.
#[derive(Debug, Clone, PartialEq)]
pub struct Hung { base: usize, leaves: Vec<Leaf> }

/// How near it lies to what is under it, metres.
const GAP: f32 = 0.002;
/// Nearer than this it would show through.
const IN: f32 = 0.0009;

/// Which joints were put in for lames: they go as their plate does, by no hand of the recipe's.
pub fn lames(f: &Figure) -> Vec<bool> {
    let mut out = vec![false; f.joints.len()];
    f.slides.iter().map(|s| s.joint).chain(f.hung.iter().flat_map(|h| h.leaves.iter().map(|l| l.joint))).filter(|j| *j < f.joints.len()).for_each(|j| out[j] = true);
    out
}

/// Puts in the bones of one plate and says what each of its lames hangs on now. `on`: the last bone of a plate that hangs which this one hangs from.
pub fn add_to(f: &mut Figure, name: &str, lames: &[Vec<(u16, f32)>], frames: &[Frame], hang: bool, on: Option<usize>) -> Vec<Vec<(u16, f32)>> {
    let g = globals(&f.joints, &f.rest());
    let first = f.joints.len();
    let many = lames.len();
    let main = |w: &[(u16, f32)]| w.iter().max_by(|a, b| a.1.total_cmp(&b.1).then(b.0.cmp(&a.0))).map_or(0, |x| x.0 as usize);
    let title = |l: usize| if many > 1 || hang { let base = name.strip_suffix("_l").map(|n| (n, "_l")).or(name.strip_suffix("_r").map(|n| (n, "_r"))).unwrap_or((name, "")); format!("{}_{:02}{}", base.0, l + 1, base.1) } else { format!("{name}_plate") };
    if hang {
        let base = on.unwrap_or_else(|| main(&lames[0]));
        let mut leaves = Vec::new();
        for (l, fr) in frames.iter().enumerate() {
            // One that goes far round turns on the rivets at its sides; one that covers a thigh on its straps.
            let wide = len(sub(fr.sides[0], fr.sides[1]));
            let round = { let mid = mul(add(fr.sides[0], fr.sides[1]), 0.5); len(sub(mul(add(fr.top[0], fr.top[1]), 0.5), mid)) };
            let by = if round > wide * 0.3 && wide > 0.2 { fr.sides } else { fr.top };
            let at = mul(add(by[0], by[1]), 0.5);
            let mut about = unit(sub(by[1], by[0]));
            // Its lower edge goes outward as it turns: away from the middle of the body.
            let out = { let c = mul(fr.inner.iter().fold([0.; 3], |s, p| add(s, *p)), 1. / fr.inner.len() as f32); let m = g[main(&lames[0])].t; let d = sub(c, m); unit([d[0], d[1], 0.]) };
            if dot(cross(about, sub(fr.low, at)), out) < 0. { about = mul(about, -1.) }
            let here = Trs::at(at);
            let up = match l { 0 => base, _ => first + l - 1 };
            let above = if up < g.len() { g[up] } else { globals(&f.joints, &f.rest())[up] };
            f.joints.push(Joint { name: title(l), parent: Some(up), rest: here.from(&above) });
            let own = |p: V3| sub(p, at);
            leaves.push(Leaf { joint: first + l, axis: about, low: own(fr.low), inner: fr.inner.iter().map(|p| own(*p)).collect(), most: if by == fr.sides { 24f32 } else if l == 0 { 100. } else { 55. }.to_radians() });
        }
        f.hung.push(Hung { base, leaves });
        return (0..many).map(|l| vec![((first + l) as u16, 1.)]).collect();
    }
    if name == "visor" {
        // It turns on its pivots, by no clip but one that says so.
        let (up, by) = (main(&lames[0]), frames[0].sides);
        f.joints.push(Joint { name: name.into(), parent: Some(up), rest: Trs::at(mul(add(by[0], by[1]), 0.5)).from(&g[up]) });
        return vec![vec![(first as u16, 1.)]];
    }
    let over = |a: usize, mut b: usize| { while let Some(p) = f.joints[b].parent { if p == a { return true } b = p } false };
    let asked: Vec<Option<([usize; 2], f32)>> = lames.iter().map(|w| {
        let mut w = w.clone();
        w.sort_by(|a, b| b.1.total_cmp(&a.1).then(a.0.cmp(&b.0)));
        let [(a, x), (b, y), ..] = w[..] else { return None };
        let (a, b) = (a as usize, b as usize);
        let share = y / (x + y);
        if share < 0.02 { return None }
        if over(a, b) { Some(([a, b], share)) } else if over(b, a) { Some(([b, a], 1. - share)) } else { None }
    }).collect();
    let mut out = Vec::new();
    for (l, (w, ask)) in lames.iter().zip(asked).enumerate() {
        out.push(match ask {
            None => vec![(main(w) as u16, 1.)],
            Some((of, share)) => {
                // About the joint the two share.
                f.joints.push(Joint { name: title(l), parent: Some(of[0]), rest: Trs::at(g[of[1]].t).from(&g[of[0]]) });
                f.slides.push(Slide { joint: f.joints.len() - 1, of, share });
                vec![((f.joints.len() - 1) as u16, 1.)]
            }
        });
    }
    out
}

/// What hangs plumb from a belt: it turns about the line it hangs along, as far out as the leg needs.
pub fn plumb(joints: &mut [Joint], joint: usize, up: usize, at: V3, side: V3, pts: &[V3]) -> Hung {
    let rest: Vec<Trs> = joints.iter().map(|j| j.rest).collect();
    let above = globals(joints, &rest)[up];
    joints[joint].rest = Trs::at(at).from(&above);
    // What of it is nearest the body, all down it.
    let y = cross([0., 0., 1.], side);
    let own: Vec<V3> = pts.iter().map(|p| sub(*p, at)).collect();
    let (lo, hi) = own.iter().fold((0f32, -0.05f32), |(a, b), p| (a.min(p[2]), b.max(p[2])));
    const BINS: usize = 24;
    let mut inner: Vec<Option<V3>> = vec![None; BINS];
    for p in own.iter().filter(|p| p[2] < -0.06) {
        let k = (((p[2] - lo) / (hi - lo).max(1e-6)) * BINS as f32) as usize;
        let to = &mut inner[k.min(BINS - 1)];
        if to.is_none_or(|q| dot(*p, y) > dot(q, y)) { *to = Some(*p) }
    }
    Hung { base: up, leaves: vec![Leaf { joint, axis: mul(side, -1.), low: [0., 0., lo.min(-0.1)], inner: inner.into_iter().flatten().collect(), most: 1.2 }] }
}

/// What a point is outside of, less than 0 when it is in it: the sides of a thigh and what is worn on it.
struct Wall {
    joint: usize,
    tree: Bvh,
    /// Which way is out at each triangle's corners and over its edges (from the first to the second, and so on).
    outs: Vec<[V3; 6]>,
}

impl Wall {
    fn new(joint: usize, tris: Vec<[V3; 3]>) -> Wall {
        // At an edge or a corner it is what all that meet there say together: one alone would call a place beside a rolled edge
        // inside it.
        let key = |p: V3| p.map(|x| (x + 0.).to_bits());
        let mut corner: HashMap<[u32; 3], V3> = HashMap::new();
        let mut edge: HashMap<[[u32; 3]; 2], V3> = HashMap::new();
        let side = |t: &[V3; 3], k: usize| { let (a, b) = (key(t[k]), key(t[(k + 1) % 3])); if a < b { [a, b] } else { [b, a] } };
        let way = |t: &[V3; 3]| unit(cross(sub(t[1], t[0]), sub(t[2], t[0])));
        for t in &tris {
            let n = way(t);
            for k in 0..3 {
                let wide = dot(unit(sub(t[(k + 1) % 3], t[k])), unit(sub(t[(k + 2) % 3], t[k]))).clamp(-1., 1.).acos();
                let c = corner.entry(key(t[k])).or_default();
                *c = add(*c, mul(n, wide));
                let e = edge.entry(side(t, k)).or_default();
                *e = add(*e, n);
            }
        }
        let outs = tris.iter().map(|t| [corner[&key(t[0])], corner[&key(t[1])], corner[&key(t[2])], edge[&side(t, 0)], edge[&side(t, 1)], edge[&side(t, 2)]]).collect();
        Wall { joint, tree: Bvh::new(tris), outs }
    }

    /// How far a point is outside of it, less than 0 in it.
    fn far(&self, q: V3) -> Option<f32> {
        let (d, on, t) = self.tree.nearest(q, 0.12)?;
        let [a, b, c] = self.tree.triangles()[t as usize];
        let n = cross(sub(b, a), sub(c, a));
        // How much of each corner is in that place: none of one is on the edge across from it.
        let l = dot(n, n).max(1e-30);
        let share = [dot(cross(sub(c, b), sub(on, b)), n) / l, dot(cross(sub(a, c), sub(on, c)), n) / l, dot(cross(sub(b, a), sub(on, a)), n) / l];
        let o = &self.outs[t as usize];
        let out = match share.map(|s| s < 1e-3) { [false, true, true] => o[0], [true, false, true] => o[1], [true, true, false] => o[2], [false, false, true] => o[3], [true, false, false] => o[4], [false, true, false] => o[5], _ => n };
        Some(if dot(sub(q, on), out) < 0. { -d } else { d })
    }
}

/// The legs, a bone at a time: what goes with each as if it were stiff.
fn walls(f: &Figure) -> Vec<Wall> {
    let own: Vec<bool> = { let mut o = vec![false; f.joints.len()]; f.hung.iter().flat_map(|h| &h.leaves).for_each(|l| o[l.joint] = true); o };
    // A helper goes for the bone it helps.
    let leg: Vec<Option<usize>> = (0..f.joints.len()).map(|j| {
        if own[j] { return None }
        let mut at = Some(j);
        while let Some(k) = at {
            if ["thigh", "calf"].iter().any(|b| moved::plain(&f.joints[k].name).strip_prefix(b).is_some_and(|r| matches!(r, "_l" | "_r"))) { return Some(k) }
            if moved::plain(&f.joints[k].name).starts_with("foot") { return None }
            at = f.joints[k].parent;
        }
        None
    }).collect();
    let (plate, swing, worn) = (f.mesh.u32s("plate"), f.mesh.u32s("swing"), f.mesh.u32s("worn"));
    let mut by: std::collections::BTreeMap<usize, Vec<[V3; 3]>> = std::collections::BTreeMap::new();
    for (t, v) in f.mesh.tris().enumerate() {
        if plate.is_some_and(|p| p[t] == u32::MAX) || swing.is_some_and(|s| s[t] > 0) || worn.is_some_and(|w| w[t] % 2 == 1) { continue }
        let Some(j) = leg[f.skin[v[0] as usize][0].0 as usize] else { continue };
        by.entry(j).or_default().push(v.map(|v| f.mesh.positions[v as usize]));
    }
    by.into_iter().map(|(joint, tris)| Wall::new(joint, tris)).collect()
}

/// How far a point is outside of the nearest of them, `to` putting it where each was at rest.
fn near(walls: &[Wall], p: V3, to: impl Fn(usize, V3) -> V3) -> f32 {
    walls.iter().enumerate().filter_map(|(i, w)| w.far(to(i, p))).fold(f32::MAX, f32::min)
}

/// Puts the bones of the armour where the body has them in every frame.
pub fn drive(f: &Figure, c: &mut Clip) {
    if f.slides.is_empty() && f.hung.is_empty() { return }
    let rest = globals(&f.joints, &f.rest());
    c.frames.par_iter_mut().for_each(|p| {
        // A clip made before they were: at rest first.
        p.extend(f.joints.iter().skip(p.len()).map(|j| j.rest));
        if f.slides.is_empty() { return }
        let g = globals(&f.joints, p);
        for s in &f.slides {
            let [a, b] = s.of;
            let by = |j: usize| norm(qmul(g[j].r, inv(rest[j].r)));
            let (da, db) = (by(a), by(b));
            let r = slerp(STILL, norm(qmul(inv(da), db)), s.share);
            let to = Trs { t: g[b].t, r: norm(qmul(qmul(da, r), rest[s.joint].r)), s: g[a].s };
            p[s.joint] = Trs { s: f.joints[s.joint].rest.s, ..to.from(&g[a]) };
        }
    });
    if f.hung.is_empty() || c.frames.is_empty() { return }
    let walls = walls(f);
    let n = c.frames.len();
    for h in &f.hung {
        // Where each bone is, and the way from there back to rest, a frame.
        let all: Vec<Vec<Trs>> = c.frames.par_iter().map(|p| globals(&f.joints, p)).collect();
        let back: Vec<Vec<Trs>> = all.par_iter().map(|g| walls.iter().map(|w| rest[w.joint].then(&Trs::HERE.from(&g[w.joint]))).collect()).collect();
        let mut above: Vec<Trs> = all.iter().map(|g| g[h.base]).collect();
        for (k, leaf) in h.leaves.iter().enumerate() {
            let own = f.joints[leaf.joint].rest;
            let clear = |i: usize, at: &Trs| -> f32 { leaf.inner.iter().map(|p| near(&walls, at.point(*p), |w, p| back[i][w].point(p))).fold(f32::MAX, f32::min) };
            // What it cannot help at rest is no reason to lift it.
            let still = leaf.inner.iter().map(|p| near(&walls, rest[leaf.joint].point(*p), |_, p| p)).fold(f32::MAX, f32::min);
            let gap = GAP.min(still - 0.0005);
            let set = |i: usize, angle: f32, off: f32| -> Trs { let g = above[i].then(&own); let out = turn(g.r, unit(cross(leaf.axis, leaf.low))); Trs { t: add(g.t, mul(out, off)), r: norm(qmul(g.r, axis(leaf.axis, angle))), ..g } };
            // One whose straps are on another that hangs falls back as far as that is lifted.
            let least = if k > 0 { -0.2f32 } else if f.hung.iter().any(|o| o.leaves.iter().any(|l| l.joint == h.base)) { -1.7 } else { -0.1 };
            let want: Vec<(f32, f32, f32)> = (0..n).into_par_iter().map(|i| {
                // Down, as it hung when it was made, however the body leans.
                let g = above[i].then(&own);
                let (ax, now) = (turn(g.r, leaf.axis), turn(g.r, leaf.low));
                // It keeps the slope it had at rest from straight down.
                let slope = { let r = rest[leaf.joint]; let l = turn(r.r, leaf.low); let a = turn(r.r, leaf.axis); let d = flat([0., 0., -1.], a); angle(d, flat(l, a), a) };
                let down = flat([0., 0., -1.], ax);
                let by = if len(down) < 0.2 { 0. } else { angle(flat(now, ax), down, ax) + slope };
                let by = by.clamp(least, leaf.most * 0.5);
                if clear(i, &set(i, by, 0.)) >= gap { return (by, 0., by) }
                // The least it can do: turn, or give a little on its straps where a corner would need it to swing far out.
                let step = 3f32.to_radians();
                let mut best: Option<(f32, f32, f32)> = None;
                for off in [0f32, 0.003, 0.006, 0.010] {
                    let dear = off * 22.;
                    let mut a = by;
                    while a < leaf.most && best.is_none_or(|b| a - by + dear < b.0) && clear(i, &set(i, a, off)) < gap { a += step }
                    if a >= leaf.most || best.is_some_and(|b| a - by + dear >= b.0) { continue }
                    if a > by {
                        let (mut lo, mut hi) = (a - step, a);
                        for _ in 0..5 { let m = (lo + hi) / 2.; if clear(i, &set(i, m, off)) < gap { lo = m } else { hi = m } }
                        a = hi;
                    }
                    if best.is_none_or(|b| a - by + dear < b.0) { best = Some((a - by + dear, a, off)) }
                }
                if let Some((_, a, off)) = best { return (a, off, by) }
                // As far as it turns is not enough (its sides only slide along what they are near): the least turn that gives about as much
                // as any. Closer than it likes is no matter; only when it would go in do its straps give.
                let all: Vec<(f32, f32)> = (0..=8).map(|q| by + (leaf.most - by) * q as f32 / 8.).map(|a| (clear(i, &set(i, a, 0.)), a)).collect();
                let top = all.iter().fold(f32::MIN, |m, x| m.max(x.0));
                let best = all.iter().find(|x| x.0 >= top.min(IN) - 0.0006).map_or(by, |x| x.1);
                let off = if clear(i, &set(i, best, 0.)) >= IN.min(gap) { 0. } else { (1..=24).map(|q| q as f32 * 0.0025).find(|o| clear(i, &set(i, best, *o)) >= IN.min(gap)).unwrap_or(0.06) };
                (best, off, by)
            }).collect();
            // It has weight: it neither leaps up nor drops at once, and is never lower than it may be.
            let round = c.looped && n > 4;
            let at = |v: &[f32], i: i64| if round { v[i.rem_euclid(n as i64 - 1) as usize] } else { v[i.clamp(0, n as i64 - 1) as usize] };
            let r = ((c.fps * 0.07).round() as i64).max(1);
            let even = |v: Vec<f32>| -> Vec<f32> {
                let wide: Vec<f32> = (0..n as i64).map(|i| (-r..=r).map(|d| at(&v, i + d)).fold(f32::MIN, f32::max)).collect();
                let one: Vec<f32> = (0..n as i64).map(|i| (-r..=r).map(|d| at(&wide, i + d)).sum::<f32>() / (2 * r + 1) as f32).collect();
                (0..n as i64).map(|i| ((-1..=1).map(|d| at(&one, i + d)).sum::<f32>() / 3.).max(v[i as usize])).collect()
            };
            let angles = even(want.iter().map(|w| w.0).collect());
            let offs = even(want.iter().map(|w| w.1).collect());
            above = (0..n).map(|i| set(i, angles[i], offs[i])).collect();
            let from: Vec<Trs> = if k == 0 { all.iter().map(|g| g[h.base]).collect() } else { c.frames.par_iter().map(|p| globals(&f.joints, p)[h.leaves[k - 1].joint]).collect() };
            c.frames.iter_mut().enumerate().for_each(|(i, p)| p[leaf.joint] = Trs { s: own.s, ..above[i].from(&from[i]) });
        }
    }
}

/// A direction without what of it goes along `a`.
fn flat(v: V3, a: V3) -> V3 { sub(v, mul(a, dot(v, a))) }

/// The turn from one direction to another about `a`.
fn angle(from: V3, to: V3, a: V3) -> f32 { dot(cross(from, to), a).atan2(dot(from, to)) }
