//! What a mesh leaves open, and what is shut up in it: the way through a doorway, which one hull round the whole would
//! wall up, and the hollows of closed bodies, whose walls face inward and are right to.

use relay_mesh::math::{add, cross, dot, mul, sub, unit, V3};
use relay_mesh::Mesh;
use std::collections::HashMap;

/// A body needs so much to go through: how wide and how high, and no higher a step than this.
const WIDE: f32 = 0.6;
const HIGH: f32 = 1.8;
const STEP: f32 = 0.35;
/// How finely a mesh is looked through.
const CELL: f32 = 0.05;

/// The way straight through a mesh, along x or y, that a body could go and `hull` fills: how wide and how high it is.
pub fn shut(m: &Mesh, hull: &Mesh) -> Option<[f32; 2]> {
    let (lo, hi) = m.bounds()?;
    if hi[2] - lo[2] < HIGH || (0..2).all(|k| hi[k] - lo[k] < WIDE) { return None }
    let planes: Vec<(V3, f32)> = hull.tris().filter_map(|t| {
        let [a, b, c] = t.map(|v| hull.positions[v as usize]);
        let n = unit(cross(sub(b, a), sub(c, a)));
        (dot(n, n) > 0.5).then(|| (n, dot(n, a)))
    }).collect();
    [1, 0].into_iter().filter_map(|along| {
        let across = 1 - along;
        let n = (((hi[across] - lo[across]) / CELL).ceil() as usize).clamp(1, 4000);
        let rows = (((hi[2] - lo[2]).min(STEP + HIGH * 2.) / CELL).ceil() as usize).max(1);
        // What of it is seen from the front, all of it one behind another.
        let mut full = vec![false; n * rows];
        for t in m.tris() {
            let p = t.map(|v| { let q = m.positions[v as usize]; [(q[across] - lo[across]) / CELL, (q[2] - lo[2]) / CELL] });
            let ends = |k: usize, most: usize| { let (a, b) = (p[0][k].min(p[1][k]).min(p[2][k]), p[0][k].max(p[1][k]).max(p[2][k])); ((a + 0.02).floor().max(0.) as usize, ((b - 0.02).floor().max(0.) as usize).min(most - 1)) };
            let ((x0, x1), (y0, y1)) = (ends(0, n), ends(1, rows));
            if y0 >= rows || x0 >= n { continue }
            let turn = (p[1][0] - p[0][0]) * (p[2][1] - p[0][1]) - (p[2][0] - p[0][0]) * (p[1][1] - p[0][1]);
            for y in y0..=y1 {
                for x in x0..=x1 {
                    // Clear of the cell on the outer side of any of its edges.
                    let out = turn.abs() > 1e-6 && (0..3).any(|k| {
                        let (a, b) = (p[k], p[(k + 1) % 3]);
                        let e = [(b[1] - a[1]) * turn.signum(), (a[0] - b[0]) * turn.signum()];
                        let mid = [x as f32 + 0.5 - a[0], y as f32 + 0.5 - a[1]];
                        e[0] * mid[0] + e[1] * mid[1] > (e[0].abs() + e[1].abs()) * 0.499
                    });
                    if !out { full[y * n + x] = true }
                }
            }
        }
        let filled = |x: f32, z: f32| {
            let (mut a, mut b) = (f32::MIN, f32::MAX);
            for (n, d) in &planes {
                let (slope, rest) = (n[along], d - n[across] * x - n[2] * z);
                if slope.abs() < 1e-6 { if rest < 0. { return false } } else if slope > 0. { b = b.min(rest / slope) } else { a = a.max(rest / slope) }
            }
            b - a > 0.02
        };
        let need = (HIGH / CELL).ceil() as usize;
        // How far up each column is open from a height: the widest run of columns open to a man's height is the way.
        (0..=(STEP / CELL) as usize).filter(|z| z + need <= rows).filter_map(|z| {
            let open: Vec<usize> = (0..n).map(|x| (z..rows).take_while(|y| !full[y * n + x]).count()).collect();
            let mut best: Option<[f32; 2]> = None;
            let mut from = 0;
            for x in 0..=n {
                if x < n && open[x] >= need { continue }
                let high = open[from..x].iter().copied().min().unwrap_or(0);
                let (a, b) = (lo[across] + from as f32 * CELL, lo[across] + x as f32 * CELL);
                let foot = lo[2] + z as f32 * CELL;
                // A floor no thicker than a cell is none. It is shut only where the hull is, all over a body's width and height of it.
                if b - a >= WIDE - 1e-3 {
                    let mid = (a + b) / 2.;
                    if [-0.5f32, 0.5].iter().all(|s| [0.1, HIGH].iter().all(|h| filled(mid + s * WIDE, foot + h))) && best.is_none_or(|w| w[0] < b - a) { best = Some([b - a, (high + (z == 1) as usize) as f32 * CELL]) }
                }
                from = x + 1;
            }
            best
        }).max_by(|a, b| (a[0] * a[1]).total_cmp(&(b[0] * b[1])))
    }).max_by(|a, b| (a[0] * a[1]).total_cmp(&(b[0] * b[1])))
}

/// The closed pieces of a mesh that face inward: how many of them are at fault, and how much room there is in the others,
/// which are the insides of hollow bodies: a tank's, or what a cut left that reaches no side.
pub fn hollows(m: &Mesh) -> (usize, f64) {
    let m = m.weld(1e-6);
    let tris: Vec<[u32; 3]> = m.tris().collect();
    let mut of: Vec<u32> = (0..m.vertices() as u32).collect();
    fn root(o: &mut [u32], mut x: u32) -> u32 {
        while o[x as usize] != x { o[x as usize] = o[o[x as usize] as usize]; x = o[x as usize] }
        x
    }
    for t in &tris { for k in 1..3 { let (a, b) = (root(&mut of, t[0]), root(&mut of, t[k])); of[a.max(b) as usize] = a.min(b) } }
    let mut shells: std::collections::BTreeMap<u32, Vec<u32>> = Default::default();
    for (i, t) in tris.iter().enumerate() { let r = root(&mut of, t[0]); shells.entry(r).or_default().push(i as u32) }
    let part = m.u32s("part");
    let part = |t: u32| part.map_or(0, |p| p[t as usize]);
    let mut by: HashMap<u32, Vec<u32>> = HashMap::new();
    (0..tris.len() as u32).for_each(|t| by.entry(part(t)).or_default().push(t));
    let at = |t: u32| tris[t as usize].map(|v| m.positions[v as usize]);
    let (mut bad, mut room) = (0, 0.);
    for own in shells.values() {
        let first = at(own[0])[0];
        let volume: f64 = own.iter().map(|t| { let [a, b, c] = at(*t).map(|p| sub(p, first)); dot(a, cross(b, c)) as f64 }).sum::<f64>() / 6.;
        let mut edges: HashMap<(u32, u32), i32> = HashMap::with_capacity(own.len() * 2);
        for t in own { let v = tris[*t as usize]; for k in 0..3 { let (a, b) = (v[k], v[(k + 1) % 3]); *edges.entry((a.min(b), a.max(b))).or_default() += if a < b { 1 } else { -1 } } }
        if volume >= 0. || edges.values().any(|n| *n != 0) { continue }
        // Just inside it, off the middle of its largest face, is there anything round that point, or less than nothing?
        let area = |t: u32| { let [a, b, c] = at(t); let n = cross(sub(b, a), sub(c, a)); dot(n, n) };
        let t = own.iter().copied().max_by(|a, b| area(*a).total_cmp(&area(*b)).then(b.cmp(a))).expect("a shell has a face");
        let [a, b, c] = at(t);
        let n = cross(sub(b, a), sub(c, a));
        let from = add(mul(add(add(a, b), c), 1. / 3.), mul(unit(n), dot(n, n).powf(0.25) * 1e-3));
        let near = &by[&part(t)];
        let round = |way: V3| -> i32 {
            near.iter().map(|t| {
                let [a, b, c] = at(*t);
                let (e, f) = (sub(b, a), sub(c, a));
                let p = cross(way, f);
                let d = dot(e, p);
                if d.abs() < 1e-14 { return 0 }
                let s = sub(from, a);
                let u = dot(s, p) / d;
                let q = cross(s, e);
                let v = dot(way, q) / d;
                // Out through a face that looks the way we go: we were in it.
                if u < 0. || v < 0. || u + v > 1. || dot(f, q) / d <= 0. { 0 } else if d < 0. { 1 } else { -1 }
            }).sum()
        };
        let mut votes = [[0.3631, 0.1277, 0.9229], [-0.7113, 0.6417, 0.2867], [0.1931, -0.9017, -0.3869]].map(round);
        votes.sort_unstable();
        if votes[1] < 0 { bad += 1 } else { room -= volume }
    }
    (bad, room)
}
