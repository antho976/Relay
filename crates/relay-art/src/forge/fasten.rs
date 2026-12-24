//! `forge.fasten(a, b)`: holds one part to another. It finds the faces of the first that lie on the second, goes
//! round each a little in from its edge, puts one fastener in every corner and the rest evenly between, and leaves out
//! those that would hold nothing. A band too narrow for two rows gets one down its middle.

use super::fit;
use super::join::stitches;
use super::loft::Skin;
use crate::recipe::Shape;
use relay_mesh::bvh::{closest_on_tri, Bvh};
use relay_mesh::math::{add, cross, dot, len, lerp, mul, sub, unit, V3};
use relay_mesh::Mesh;
use serde::Serialize;
use std::collections::BTreeMap;

pub const KINDS: &[&str] = &["rivets", "nails", "screws", "bolts", "roses", "studs", "stitches", "weld"];

#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Fasten {
    pub a: Shape,
    pub b: Shape,
    pub kind: String,
    /// Metres between two, the radius of a head, and how far in from the edge; 0 is what suits the part.
    pub every: f64,
    pub r: f64,
    pub inset: f64,
    /// Only here, each put on the nearest of the first part.
    pub at: Vec<[f64; 3]>,
}

/// How far apart the two may be and still be said to touch, metres.
const GAP: f32 = 0.0025;

struct Part { tris: Vec<[V3; 3]>, ways: Vec<V3>, tree: Bvh }

fn part(m: &Mesh) -> Part {
    let tris: Vec<[V3; 3]> = m.tris().map(|t| t.map(|v| m.positions[v as usize])).collect();
    Part { ways: tris.iter().map(|[a, b, c]| unit(cross(sub(*b, *a), sub(*c, *a)))).collect(), tree: Bvh::new(tris.clone()), tris }
}

/// How thick the first is there, if the second is right under it and not over it.
fn seat(a: &Part, b: &Part, p: V3, n: V3, most: f32) -> Option<f32> {
    let from = sub(p, mul(n, 2e-5));
    // One with no back (it lies on the other) is as thick as the way to what it lies on.
    let back = a.tree.ray(from, mul(n, -1.), most).map(|h| h.t);
    // From a little over it: what comes first must be the second's outer side, at its underside or somewhere in it.
    if b.tree.ray(add(p, mul(n, 1e-5)), n, 0.02).is_some_and(|h| dot(b.ways[h.tri as usize], n) > 0.) { return None }
    let h = b.tree.ray(p, mul(n, -1.), back.map_or(most * 0.4, |t| t + GAP))?;
    (dot(b.ways[h.tri as usize], n) > 0.2).then_some(back.unwrap_or(h.t))
}

/// A smooth face of it: its triangles, and the lines round it.
struct Face { tris: Vec<usize>, loops: Vec<Vec<V3>>, area: f32 }

fn faces(m: &Mesh, ways: &[V3]) -> Vec<Face> {
    let tris: Vec<[u32; 3]> = m.tris().collect();
    let mut by: BTreeMap<(u32, u32), usize> = BTreeMap::new();
    for (i, t) in tris.iter().enumerate() { for k in 0..3 { by.insert((t[k], t[(k + 1) % 3]), i); } }
    let mut of: Vec<usize> = (0..tris.len()).collect();
    fn root(o: &mut [usize], mut x: usize) -> usize { while o[x] != x { o[x] = o[o[x]]; x = o[x] } x }
    for ((a, b), i) in &by {
        let Some(j) = by.get(&(*b, *a)) else { continue };
        if dot(ways[*i], ways[*j]) > 0.965 { let (x, y) = (root(&mut of, *i), root(&mut of, *j)); of[x.max(y)] = x.min(y) }
    }
    let mut all: BTreeMap<usize, Vec<usize>> = BTreeMap::new();
    for i in 0..tris.len() { let r = root(&mut of, i); all.entry(r).or_default().push(i) }
    let at = |v: u32| m.positions[v as usize];
    all.into_values().map(|l| {
        let mut next: BTreeMap<u32, Vec<u32>> = BTreeMap::new();
        for i in &l { for k in 0..3 { let (a, b) = (tris[*i][k], tris[*i][(k + 1) % 3]); if by.get(&(b, a)).is_none_or(|j| root(&mut of, *j) != root(&mut of, *i)) { next.entry(a).or_default().push(b) } } }
        let mut loops = Vec::new();
        while let Some(first) = next.iter().find(|x| !x.1.is_empty()).map(|x| *x.0) {
            let (mut on, mut line) = (first, Vec::new());
            while let Some(b) = next.get_mut(&on).and_then(Vec::pop) { line.push(at(on)); on = b; if on == first { break } }
            if line.len() > 2 { loops.push(line) }
        }
        let area = l.iter().map(|i| { let [a, b, c] = tris[*i].map(at); len(cross(sub(b, a), sub(c, a))) / 2. }).sum();
        Face { tris: l, loops, area }
    }).collect()
}

/// A triangle halved until no side of it is longer than `fine`: the middle of each piece, and its area.
fn bits(t: [V3; 3], fine: f32, out: &mut Vec<(V3, f32)>) {
    let mut todo = vec![t];
    while let Some(t) = todo.pop() {
        let long = (0..3).max_by(|x, y| len(sub(t[(x + 1) % 3], t[*x])).total_cmp(&len(sub(t[(y + 1) % 3], t[*y])))).unwrap_or(0);
        let (p, q, c) = (t[long], t[(long + 1) % 3], t[(long + 2) % 3]);
        if len(sub(q, p)) <= fine { out.push((mul(add(add(p, q), c), 1. / 3.), len(cross(sub(q, p), sub(c, p))) / 2.)); continue }
        let m = lerp(p, q, 0.5);
        todo.extend([[p, m, c], [m, q, c]]);
    }
}

/// Places gathered with those next to them: a lath over three others lies on them in three.
fn gathered(l: &[(V3, f32)], by: f32) -> Vec<Vec<(V3, f32)>> {
    let key = |p: V3| p.map(|x| (x / by).floor() as i32);
    let mut cells: BTreeMap<[i32; 3], Vec<usize>> = BTreeMap::new();
    for (i, p) in l.iter().enumerate() { cells.entry(key(p.0)).or_default().push(i) }
    let mut used = vec![false; l.len()];
    let mut out = Vec::new();
    for first in 0..l.len() {
        if used[first] { continue }
        used[first] = true;
        let (mut todo, mut one) = (vec![first], Vec::new());
        while let Some(i) = todo.pop() {
            one.push(l[i]);
            let k = key(l[i].0);
            for (x, y, z) in (-1..=1).flat_map(|x| (-1..=1).flat_map(move |y| (-1..=1).map(move |z| (x, y, z)))) {
                for j in cells.get(&[k[0] + x, k[1] + y, k[2] + z]).into_iter().flatten() {
                    if !used[*j] && len(sub(l[*j].0, l[i].0)) <= by { used[*j] = true; todo.push(*j) }
                }
            }
        }
        out.push(one);
    }
    out
}

/// How far apart two parts are where they are nearest, or no more than GAP: 0.3 mm near. By their faces, not their
/// corners: a post through a wall and two laths across each other have no corner near the other.
fn apart(a: &Part, b: &Part) -> f32 {
    use std::{cmp::Reverse, collections::BinaryHeap};
    let (la, lb) = (a.tree.bounds(), b.tree.bounds());
    let all = (0..3).map(|k| (la.1[k].max(lb.1[k]) - la.0[k].min(lb.0[k])).powi(2)).sum::<f32>().sqrt() + 1.;
    // Halved where they come nearest, until what is left of a face is too small to come nearer than what was found.
    let (of, to) = if a.tris.len() <= b.tris.len() { (a, b) } else { (b, a) };
    let mut best = all;
    let mut todo: Vec<[V3; 3]> = of.tris.clone();
    let mut next: BinaryHeap<(Reverse<u32>, Reverse<usize>)> = BinaryHeap::new();
    let least = |t: &[V3; 3], best: &mut f32| -> Option<u32> {
        let mid = mul(add(add(t[0], t[1]), t[2]), 1. / 3.);
        let reach = t.iter().map(|p| len(sub(*p, mid))).fold(0., f32::max);
        let d = to.tree.nearest(mid, *best + reach)?.0;
        *best = best.min(d);
        (d - reach < *best - 3e-4).then_some((d - reach).max(0.).to_bits())
    };
    for (i, t) in todo.iter().enumerate() { if let Some(l) = least(t, &mut best) { next.push((Reverse(l), Reverse(i))) } }
    for _ in 0..200_000 {
        let Some((Reverse(l), Reverse(i))) = next.pop() else { break };
        if best <= GAP || f32::from_bits(l) >= best - 3e-4 { break }
        let t = todo[i];
        let long = (0..3).max_by(|x, y| len(sub(t[(x + 1) % 3], t[*x])).total_cmp(&len(sub(t[(y + 1) % 3], t[*y])))).unwrap_or(0);
        let (p, q, c) = (t[long], t[(long + 1) % 3], t[(long + 2) % 3]);
        let m = lerp(p, q, 0.5);
        for t in [[p, m, c], [m, q, c]] { if let Some(l) = least(&t, &mut best) { next.push((Reverse(l), Reverse(todo.len()))); todo.push(t) } }
    }
    best
}

/// Nearest place of a lot of triangles, and the way out there.
fn on(tree: &Bvh, ways: &[V3], p: V3, far: f32) -> Option<(V3, V3)> { tree.nearest(p, far).map(|(_, q, t)| (q, ways[t as usize])) }

pub fn make(f: &Fasten, a: &Mesh, b: &Mesh) -> Result<Mesh, String> {
    let (ma, mb) = (a.triangulate().weld(1e-6), b.triangulate().weld(1e-6));
    let (a, b) = (part(&ma), part(&mb));
    if a.tris.is_empty() || b.tris.is_empty() { return Err("fasten(): one of the two is empty".into()) }
    let (lo, hi) = ma.bounds().unwrap_or_default();
    let size = len(sub(hi, lo));
    let near = apart(&a, &b);
    if near > GAP { return Err(format!("fasten(): the first part does not lie on the second: they are {:.1} mm apart where they are nearest", near * 1000.)) }
    if f.kind == "weld" { return weld(f, &a, &b, size) }
    // ---- the faces of the first that lie on the second
    let line = f.kind == "stitches";
    let mut held: Vec<(Face, f32)> = Vec::new();
    // Where a face lies on it only here and there, those places.
    let mut some: Vec<Vec<(V3, f32)>> = Vec::new();
    let all: f32 = a.tris.iter().map(|[p, q, r]| len(cross(sub(*q, *p), sub(*r, *p))) / 2.).sum();
    let fine = (size / 40.).max((all / 6000.).sqrt());
    for f in faces(&ma, &a.ways) {
        let (mut sum, mut thick, mut lies) = (0f32, Vec::new(), Vec::new());
        for i in &f.tris {
            let mut l = Vec::new();
            bits(a.tris[*i], fine, &mut l);
            for (p, area) in l { if let Some(t) = seat(&a, &b, p, a.ways[*i], size * 0.5) { sum += area; thick.push((t, area)); lies.push((p, area)) } }
        }
        if sum < f.area * if line { 0.12 } else { 0.01 } { continue }
        some.push(if line || sum > f.area * 0.5 { Vec::new() } else { lies });
        thick.sort_by(|x, y| x.0.total_cmp(&y.0));
        let half = thick.iter().map(|t| t.1).sum::<f32>() / 2.;
        let mut far = 0.;
        let t = thick.iter().find(|t| { far += t.1; far >= half }).map_or(0.002, |t| t.0);
        held.push((f, t));
    }
    let most = held.iter().map(|h| h.0.area).fold(0f32, f32::max);
    let keep: Vec<bool> = held.iter().map(|h| h.0.area > most * 0.04).collect();
    let mut k = keep.iter();
    held.retain(|_| *k.next().unwrap_or(&false));
    let mut k = keep.iter();
    some.retain(|_| *k.next().unwrap_or(&false));
    if held.is_empty() {
        return Err("fasten(): no face of the first part lies on the second with its other side free: the first is what is laid on (a band, a hinge, a plate), the second what it is held to".into());
    }
    let thin = held.iter().map(|h| h.1).fold(f32::MAX, f32::min);
    // ---- how large, how far in, how far apart
    let wide = held.iter().map(|(f, _)| { let round: f32 = f.loops.iter().map(|l| (0..l.len()).map(|i| len(sub(l[(i + 1) % l.len()], l[i]))).sum::<f32>()).sum(); 2. * f.area / round.max(1e-6) }).fold(0f32, f32::max);
    let r = if f.r > 0. { f.r as f32 } else if line { 0.0005 } else { (thin * 1.5).clamp(0.0016, if matches!(f.kind.as_str(), "nails" | "screws") { 0.0055 } else { 0.012 }).min(wide * 0.22) };
    let inset = if f.inset > 0. { f.inset as f32 } else if line { (wide * 0.12).clamp(0.0018, 0.006) } else { (r * 2.6).max(wide * 0.16) };
    let every = if f.every > 0. { f.every as f32 } else if line { 0.0042 } else { (r * 15.).max(wide * 0.7) };
    let mut out = Skin::default();
    let kind = match f.kind.as_str() { "nails" => "square", "screws" => "slot", "bolts" => "hex", "roses" => "rose", "studs" => "flat", _ => "dome" };
    let mut put: Vec<V3> = Vec::new();
    let turned = |i: usize, x: V3, n: V3| -> V3 { let k = if kind == "slot" || kind == "square" { ((i as u32).wrapping_mul(2_654_435_769) >> 20) as f32 / 4096. * std::f32::consts::TAU } else { 0. }; let (s, c) = k.sin_cos(); add(mul(x, c), mul(cross(n, x), s)) };
    if !f.at.is_empty() {
        for p in &f.at {
            let p = p.map(|x| x as f32);
            let (q, n) = on(&a.tree, &a.ways, p, size.max(0.1)).ok_or("fasten() `at`: a place of it is far from the first part")?;
            fit::head(&mut out, q, n, turned(put.len(), side(n), n), r, kind);
            put.push(q);
        }
        return Ok(out.mesh());
    }
    let long: f32 = held.iter().flat_map(|h| &h.0.loops).map(|l| (0..l.len()).map(|i| len(sub(l[(i + 1) % l.len()], l[i]))).sum::<f32>()).sum();
    if long / every > 4000. { return Err(format!("fasten(): one every {every} m is {} of them; at most 4000: a larger every=", (long / every) as usize)) }
    // It must hold: the second right under it, all round its shank.
    let holds = |p: V3, n: V3, x: V3, y: V3| [[0f32, 0.], [0.6, 0.], [-0.6, 0.], [0., 0.6], [0., -0.6]].iter().all(|[u, v]| seat(&a, &b, add(p, add(mul(x, u * r), mul(y, v * r))), n, size * 0.5).is_some());
    for ((face, _), some) in held.iter().zip(&some) {
        let own: Vec<[V3; 3]> = face.tris.iter().map(|i| a.tris[*i]).collect();
        let ways: Vec<V3> = face.tris.iter().map(|i| a.ways[*i]).collect();
        let tree = Bvh::new(own);
        if !some.is_empty() {
            // Across another: one in the middle of each place where they meet, two from corner to corner where there is room.
            for l in gathered(some, fine * 1.7) {
                let whole: f32 = l.iter().map(|p| p.1).sum();
                let mid = mul(l.iter().fold([0.; 3], |s, p| add(s, mul(p.0, p.1))), 1. / whole);
                let Some((c, n)) = on(&tree, &ways, mid, size) else { continue };
                let (x, y) = (side(n), cross(n, side(n)));
                let (mut xx, mut xy, mut yy) = (0f32, 0f32, 0f32);
                for (p, w) in &l { let d = sub(*p, c); let (u, v) = (dot(d, x), dot(d, y)); xx += u * u * w; xy += u * v * w; yy += v * v * w }
                let turn = if (xx - yy).abs() + xy.abs() < 0.02 * (xx + yy) { 0. } else { 0.5 * (2. * xy).atan2(xx - yy) };
                let (s, k) = turn.sin_cos();
                let (x, y) = (add(mul(x, k), mul(y, s)), sub(mul(y, k), mul(x, s)));
                // Half as long and half as wide as a rectangle that lies so.
                let half = |w: V3| (3. * l.iter().map(|(p, a)| dot(sub(*p, c), w).powi(2) * a).sum::<f32>() / whole).sqrt();
                let (h, w) = (half(x), half(y));
                let many = if h < r * 5. { 1 } else { ((2. * h / every).ceil() as usize).max(2) };
                for i in 0..many {
                    let (u, v) = if many == 1 { (0., 0.) } else { (h * (1.1 * i as f32 / (many - 1) as f32 - 0.55), if w > r * 3. { w * if i % 2 == 0 { -0.45 } else { 0.45 } } else { 0. }) };
                    let Some((p, n)) = on(&tree, &ways, add(c, add(mul(x, u), mul(y, v))), 0.02) else { continue };
                    if put.iter().any(|q| len(sub(*q, p)) < r * 2.6) || !holds(p, n, x, y) { continue }
                    fit::head(&mut out, p, n, turned(put.len(), x, n), r, kind);
                    put.push(p);
                }
            }
            continue;
        }
        let sides: Vec<[V3; 3]> = face.loops.iter().flat_map(|l| (0..l.len()).map(move |i| { let q = l[(i + 1) % l.len()]; [l[i], q, q] })).collect();
        let edge = |p: V3| -> f32 { sides.iter().map(|s| len(sub(p, closest_on_tri(p, s)))).fold(f32::MAX, f32::min) };
        for l in &face.loops {
            let n = l.len();
            let round: f32 = (0..n).map(|i| len(sub(l[(i + 1) % n], l[i]))).sum();
            // A hole for a staple, or a chip: nothing goes round that.
            if !line && round < every * 1.2 && face.loops.len() > 1 { continue }
            // Cut fine, each with the way inward, and which of them are corners.
            let mut pts: Vec<(V3, V3, bool)> = Vec::new();
            let step = (round / 600.).max(0.0012);
            let way = |i: usize| unit(sub(l[(i + 1) % n], l[i % n]));
            // A corner may be cut off or rounded in a few small steps: it is where the line has turned in a short way.
            let turn = |i: usize| -> f32 { let mid = add(way(i + n - 1), way(i)); let _ = mid; dot(way(i + n - 1), way(i)).clamp(-1., 1.).acos() };
            for i in 0..n {
                let (p, q) = (l[i], l[(i + 1) % n]);
                let d = len(sub(q, p));
                let m = (d / step).ceil().max(1.) as usize;
                let Some((_, up)) = on(&tree, &ways, lerp(p, q, 0.5), 0.05) else { continue };
                let inward = unit(cross(up, way(i)));
                for k in 0..m { pts.push((lerp(p, q, k as f32 / m as f32), inward, k == 0 && turn(i) > 0.5)) }
            }
            let m = pts.len();
            if m < 3 { continue }
            // How sharp it turns within a little way of each place.
            let reach = ((inset * 0.6 / step) as usize).clamp(1, m / 6 + 1);
            let bent: Vec<f32> = (0..m).map(|i| { let (x, y) = (pts[(i + m - reach) % m].1, pts[(i + reach) % m].1); dot(x, y).clamp(-1., 1.).acos() }).collect();
            let mut corners: Vec<usize> = (0..m).filter(|i| bent[*i] > 0.6 && (0..=2 * reach).all(|k| { let j = (*i + m + k - reach) % m; bent[j] < bent[*i] - 1e-4 || (bent[j] <= bent[*i] + 1e-4 && (j >= *i || (*i + m - j) % m > reach)) })).collect();
            // A plateau has one, in its middle.
            for c in &mut corners { let mut k = 0; while k < reach && (bent[(*c + k + 1) % m] - bent[*c]).abs() < 1e-3 { k += 1 } *c = (*c + k / 2) % m }
            corners.sort_unstable();
            corners.dedup();
            // In from the edge, no farther than the middle of a narrow one.
            let inner = |i: usize| -> V3 {
                let (x, y) = (pts[(i + m - reach) % m].1, pts[(i + reach) % m].1);
                let w = add(x, y);
                let w = if len(w) < 0.3 { pts[i].1 } else { mul(unit(w), 1. / (len(w) / 2.).max(0.5)) };
                let mut best = pts[i].0;
                let mut had = 0f32;
                for k in 1..=10 {
                    let q = add(pts[i].0, mul(w, inset * k as f32 / 10.));
                    let d = edge(q);
                    if d < had * 0.999 { break }
                    (best, had) = (q, d);
                }
                // The middle between two sides, not only the last step before it.
                best
            };
            if line {
                let mut run: (Vec<V3>, Vec<V3>) = Default::default();
                let mut runs = Vec::new();
                for i in 0..=m {
                    let i = i % m;
                    let got = on(&tree, &ways, inner(i), 0.02).filter(|(p, n)| seat(&a, &b, *p, *n, size * 0.5).is_some());
                    match got { Some((p, n)) => { run.0.push(p); run.1.push(n) } None => if run.0.len() > 3 { runs.push(std::mem::take(&mut run)) } else { run = Default::default() } }
                }
                if run.0.len() > 3 { runs.push(run) }
                for (l, up) in runs { stitches(&mut out, &l, &up, every, r) }
                continue;
            }
            // Evenly from corner to corner; one with none is begun where it is nearest the front.
            let start = if corners.is_empty() { vec![(0..m).min_by(|x, y| pts[*x].0[1].total_cmp(&pts[*y].0[1]).then(pts[*x].0[2].total_cmp(&pts[*y].0[2]))).unwrap_or(0)] } else { corners };
            let mut want: Vec<(usize, bool)> = start.iter().map(|c| (*c, true)).collect();
            for (k, c) in start.iter().enumerate() {
                let to = start[(k + 1) % start.len()];
                let run = if to > *c { to - c } else { to + m - c };
                let many = ((run as f32 * round / m as f32) / every).round().max(1.) as usize;
                want.extend((1..many).map(|j| ((c + run * j / many) % m, false)));
            }
            want.sort_by_key(|w| !w.1);
            for (i, _) in want {
                let Some((p, n)) = on(&tree, &ways, inner(i), 0.02) else { continue };
                if put.iter().any(|q| len(sub(*q, p)) < (every * 0.45).max(r * 2.6)) { continue }
                let x = unit(cross(n, pts[i].1));
                if !holds(p, n, x, pts[i].1) { continue }
                fit::head(&mut out, p, n, turned(put.len(), x, n), r, kind);
                put.push(p);
            }
        }
    }
    if out.is_empty() { return Err(format!("fasten(): there is no room for {} of r={r:.4} m on what lies on the second part: a smaller r= or inset=", f.kind)) }
    Ok(out.mesh())
}

fn side(n: V3) -> V3 { unit(cross(n, if n[2].abs() < 0.9 { [0., 0., 1.] } else { [1., 0., 0.] })) }

/// Where the first comes out of the second or stands on it, all the way round, and a bead laid along that.
fn weld(f: &Fasten, a: &Part, b: &Part, size: f32) -> Result<Mesh, String> {
    const OVER: f32 = 2e-4;
    let r = if f.r > 0. { f.r as f32 } else { (size * 0.016).clamp(0.0012, 0.008) };
    // How far over the second a place is, and which way is out of it there.
    let over = |p: V3| -> Option<(f32, V3)> { b.tree.nearest(p, size * 0.25).map(|(_, q, t)| { let n = b.ways[t as usize]; let d = sub(p, q); let l = len(d); (if dot(d, n) < 0. { -l } else { l }, n) }) };
    let (lo, hi) = b.tree.bounds();
    let far = |t: &[V3; 3]| (0..3).any(|k| t.iter().all(|p| p[k] < lo[k] - 0.002) || t.iter().all(|p| p[k] > hi[k] + 0.002));
    let fine = (size / 60.).max(r);
    let mut todo: Vec<([V3; 3], usize)> = a.tris.iter().enumerate().filter(|t| !far(t.1)).map(|(i, t)| (*t, i)).collect();
    let mut lines: Vec<([V3; 2], usize)> = Vec::new();
    let mut looked = 0usize;
    while let Some((t, i)) = todo.pop() {
        looked += 1;
        if looked > 400_000 { return Err("fasten(): a weld round so fine a part is too much to follow: fewer triangles in it".into()) }
        let long = (0..3).max_by(|x, y| len(sub(t[(x + 1) % 3], t[*x])).total_cmp(&len(sub(t[(y + 1) % 3], t[*y])))).unwrap_or(0);
        let l = len(sub(t[(long + 1) % 3], t[long]));
        let mid = mul(add(add(t[0], t[1]), t[2]), 1. / 3.);
        // Nothing of the second is as near as it is long.
        if b.tree.nearest(mid, l).is_none() { continue }
        if l > fine {
            let m = lerp(t[long], t[(long + 1) % 3], 0.5);
            let c = t[(long + 2) % 3];
            let halves = [[t[long], m, c], [m, t[(long + 1) % 3], c]];
            todo.extend(halves.into_iter().filter(|t| !far(t)).map(|t| (t, i)));
            continue;
        }
        let Some(d) = t.iter().map(|p| over(*p).map(|x| x.0 - OVER)).collect::<Option<Vec<f32>>>() else { continue };
        let cut: Vec<V3> = (0..3).filter(|k| (d[*k] < 0.) != (d[(k + 1) % 3] < 0.)).map(|k| { let j = (k + 1) % 3; lerp(t[k], t[j], d[k] / (d[k] - d[j])) }).collect();
        if let [p, q] = cut[..] {
            // Only where it goes on out of it, and not where the second itself ends.
            if over(mul(add(p, q), 0.5)).is_some_and(|(_, n)| dot(n, a.ways[i]).abs() < 0.85) { lines.push(([p, q], i)) }
        }
    }
    // Joined end to end.
    let key = |p: V3| p.map(|x| (x / 2e-5).round() as i64);
    let mut ends: BTreeMap<[i64; 3], Vec<usize>> = BTreeMap::new();
    lines.retain(|l| key(l.0[0]) != key(l.0[1]));
    lines.sort_by(|x, y| key(x.0[0]).cmp(&key(y.0[0])).then(key(x.0[1]).cmp(&key(y.0[1]))));
    for (i, l) in lines.iter().enumerate() { for p in l.0 { ends.entry(key(p)).or_default().push(i) } }
    let mut used = vec![false; lines.len()];
    let mut out = Skin::default();
    // Loose ends first, then the closed ones.
    let mut order: Vec<usize> = (0..lines.len()).filter(|i| lines[*i].0.iter().any(|p| ends[&key(*p)].len() == 1)).collect();
    order.extend(0..lines.len());
    for first in order {
        if used[first] { continue }
        used[first] = true;
        let [mut p, mut q] = lines[first].0;
        if ends[&key(q)].len() == 1 { std::mem::swap(&mut p, &mut q) }
        let mut line = vec![p, q];
        let mut of = vec![lines[first].1; 2];
        while let Some(&n) = ends[&key(line[line.len() - 1])].iter().find(|n| !used[**n]) {
            used[n] = true;
            let e = lines[n].0;
            line.push(if key(e[0]) == key(line[line.len() - 1]) { e[1] } else { e[0] });
            of.push(lines[n].1);
        }
        let whole: f32 = line.windows(2).map(|w| len(sub(w[1], w[0]))).sum();
        if whole < r * 3. { continue }
        // Between the two, looking half way out of each.
        let up: Vec<V3> = line.iter().zip(&of).map(|(p, i)| unit(add(over(*p).map_or([0., 0., 1.], |x| x.1), a.ways[*i]))).collect();
        let (mut l, mut u): (Vec<V3>, Vec<V3>) = (vec![line[0]], vec![up[0]]);
        for (p, n) in line.iter().zip(&up) { if len(sub(*p, l[l.len() - 1])) > r * 0.5 { l.push(*p); u.push(*n) } }
        if key(line[0]) == key(line[line.len() - 1]) { l.push(line[0]); u.push(up[0]) }
        if l.len() > 2 { bead(&mut out, &l, &u, r) }
    }
    if out.is_empty() { return Err("fasten(): the first part comes out of the second nowhere, so there is no line to weld along: put it a little into it".into()) }
    Ok(out.mesh())
}

/// A weld: a bead laid in ripples, each over the one before it.
fn bead(m: &mut Skin, line: &[V3], up: &[V3], r: f32) {
    let n = line.len();
    let far: Vec<f32> = std::iter::once(0.).chain(line.windows(2).scan(0f32, |a, w| { *a += len(sub(w[1], w[0])); Some(*a) })).collect();
    let whole = far[n - 1];
    let pitch = r * 0.62;
    let many = ((whole / pitch * 3.).ceil() as usize).clamp(6, 9000);
    let rings: Vec<Vec<V3>> = (0..=many).map(|i| {
        let x = whole * i as f32 / many as f32;
        let k = far.partition_point(|f| *f <= x).clamp(1, n - 1);
        let u = ((x - far[k - 1]) / (far[k] - far[k - 1]).max(1e-9)).clamp(0., 1.);
        let (p, o) = (lerp(line[k - 1], line[k], u), unit(lerp(up[k - 1], up[k], u)));
        let w = unit(sub(line[k], line[k - 1]));
        let s = cross(o, w);
        // Swells and ends in a scallop.
        let ph = (x / pitch).fract();
        let r = r * (0.93 + 0.12 * (1. - ph) + 0.05 * ((x / pitch).floor() * 2.4).sin()) * ((x.min(whole - x) + r * 0.3) / (r * 1.3)).clamp(0.2, 1.);
        // Each ripple bends back at its sides.
        (0..12).map(|j| { let (b, a) = (j as f32 / 12. * std::f32::consts::TAU).sin_cos(); add(sub(p, mul(w, a * a * r * 0.45)), add(mul(s, a * r * 1.25), mul(o, b * r * 0.62))) }).collect()
    }).collect();
    m.rings(&rings, true, false, super::loft::Edge::Smooth);
    let w = |a: usize, b: usize| unit(sub(line[a], line[b]));
    m.cap(&rings[0], w(0, 1), super::loft::Edge::Smooth);
    m.cap(&rings[many], w(n - 1, n - 2), super::loft::Edge::Smooth);
}
