//! A mesh's surface laid out flat: cut into pieces, each unrolled with little stretch, and put
//! side by side in one square ([`super::pack`]).
//!
//! Pieces grow by joining neighbours whose faces still roll out flat together: the test is how
//! near their directions come to lying in one plane, which holds for a flat face, a cylinder and
//! a gentle dome alike. Then neighbours are tried together for real, and stay so if they unroll
//! without folding over. Edges the shading breaks at are always cut: a normal map cannot cross one.

use super::pack;
use relay_mesh::math::{add, cross, dot, len, mul, sub, unit, V3};
use relay_mesh::{EdgeKind, Edges, Mesh};
use rayon::prelude::*;
use std::cmp::Reverse;
use std::collections::{BTreeMap, BinaryHeap, HashMap, HashSet};

const NONE: u32 = u32::MAX;
type V2 = [f32; 2];

/// How a surface is laid out.
#[derive(Debug, Clone, Copy)]
pub struct Ask {
    /// Pixels a side, and between pieces.
    pub size: u32,
    pub margin: u32,
    /// For a draft: not as large as it would fit, but up to a twelfth smaller, in half the time.
    pub quick: bool,
}

/// Every corner's place in the picture (0 to 1, v up) and in the piece it was cut into.
#[derive(Debug, Clone, Default, serde::Serialize, serde::Deserialize)]
pub struct Layout {
    pub uv: Vec<V2>,
    /// The same unrolled, in metres, up the model as far as it can be: cloth is woven along it.
    pub flat: Vec<V2>,
    /// The piece of each face; `u32::MAX` for one that is not in the picture.
    pub piece: Vec<u32>,
    pub said: Said,
}

#[derive(Debug, Clone, Default, serde::Serialize, serde::Deserialize)]
pub struct Said {
    pub pieces: usize,
    /// The share of the picture that is on the model.
    pub coverage: f32,
    /// How much longer or shorter the surface is made, over all of it, and the worst of it (the
    /// 99th of a hundred): 1 is not at all.
    pub stretch: f32,
    pub worst: f32,
    /// Pixels a metre of the model.
    pub density: f32,
    /// Pixels that two places of the model share.
    pub overlaps: usize,
}

/// Faces that unroll together. `twin`: the corner across the edge that leaves each corner, both
/// counted within the piece (three a face), or none where it is cut.
#[derive(Clone)]
struct Piece {
    faces: Vec<u32>,
    twin: Vec<u32>,
}

/// A piece unrolled: its corners in metres, and how much it was stretched.
#[derive(Clone)]
struct Flat {
    piece: Piece,
    at: Vec<V2>,
    stretch: f32,
    area: f32,
}

/// Which corner lies across each corner's edge, wherever the surface goes on over it.
pub(super) fn twins(m: &Mesh, on: &[bool]) -> Vec<u32> {
    let e = Edges::new(m);
    let (n, mat, part, close) = (m.v3s("normal"), m.u32s("mat"), m.u32s("part"), m.u32s(CLOSE));
    let mut twin = vec![NONE; m.corners()];
    for i in 0..e.len() {
        if e.kind(m, i) != EdgeKind::Manifold {
            continue;
        }
        let c = e.corners_of(i);
        let (a, b) = (c[0] as usize, c[1] as usize);
        let (f, g) = (a / 3, b / 3);
        if !on[f] || !on[g] || mat.is_some_and(|m| m[f] != m[g]) || part.is_some_and(|p| p[f] != p[g]) || close.is_some_and(|c| c[f] != c[g]) {
            continue;
        }
        let next = |c: usize| c / 3 * 3 + (c + 1) % 3;
        if n.is_some_and(|n| dot(n[a], n[next(b)]) < 0.999 || dot(n[next(a)], n[b]) < 0.999) {
            continue;
        }
        (twin[a], twin[b]) = (b as u32, a as u32);
    }
    twin
}

// ------------------------------------------------------------------ cutting

/// How far a set of directions is from lying in one plane through the middle: 0 for a flat face
/// or a cylinder, a third for a ball. From the sums of area, direction and direction by direction.
#[derive(Clone, Copy, Default)]
struct Spread([f64; 7]);

impl Spread {
    fn of(n: V3, area: f32) -> Spread {
        let (n, a) = (n.map(f64::from), f64::from(area));
        Spread([a, a * n[0] * n[0], a * n[1] * n[1], a * n[2] * n[2], a * n[0] * n[1], a * n[1] * n[2], a * n[0] * n[2]])
    }

    fn with(&self, o: &Spread) -> Spread {
        Spread(std::array::from_fn(|k| self.0[k] + o.0[k]))
    }

    /// The least eigenvalue of the directions' square, by its closed form.
    fn round(&self) -> f64 {
        let [a, xx, yy, zz, xy, yz, xz] = self.0;
        if a <= 0. {
            return 0.;
        }
        let [xx, yy, zz, xy, yz, xz] = [xx, yy, zz, xy, yz, xz].map(|x| x / a);
        let q = (xx + yy + zz) / 3.;
        let off = xy * xy + yz * yz + xz * xz;
        let p = (((xx - q).powi(2) + (yy - q).powi(2) + (zz - q).powi(2) + 2. * off) / 6.).sqrt();
        if p < 1e-12 {
            return q;
        }
        let [bx, by, bz, cx, cy, cz] = [(xx - q) / p, (yy - q) / p, (zz - q) / p, xy / p, yz / p, xz / p];
        let r = (bx * (by * bz - cy * cy) - cx * (cx * bz - cy * cz) + cz * (cx * cy - by * cz)) / 2.;
        (q + 2. * p * ((r.clamp(-1., 1.).acos() + std::f64::consts::TAU) / 3.).cos()).max(0.)
    }
}

/// Past this the faces of a piece go too many ways to unroll well.
const ROUND: f64 = 0.06;
/// Two faces are in one plane when their directions are this near.
const PLANE: f32 = 0.999_99;

/// Faces of a piece joined into smaller ones, cheapest join first, up to so round.
fn grow(m: &Mesh, piece: &Piece, most: f64) -> Vec<Vec<u32>> {
    let faces = piece.faces.len();
    let raw: Vec<V3> = piece.faces.par_iter().map(|f| m.face_normal_raw(*f as usize)).collect();
    let way: Vec<V3> = raw.iter().map(|n| unit(*n)).collect();
    let mut owner: Vec<u32> = (0..faces as u32).collect();
    fn root(o: &mut [u32], mut x: u32) -> u32 {
        while o[x as usize] != x {
            o[x as usize] = o[o[x as usize] as usize];
            x = o[x as usize];
        }
        x
    }
    // Faces in one plane are one from the start.
    for (c, &t) in piece.twin.iter().enumerate() {
        if t != NONE && (c as u32) < t && dot(way[c / 3], way[t as usize / 3]) > PLANE {
            let (a, b) = (root(&mut owner, (c / 3) as u32), root(&mut owner, t / 3));
            owner[a.max(b) as usize] = a.min(b);
        }
    }
    let mut spread = vec![Spread::default(); faces];
    let mut rim = vec![0f64; faces];
    let mut near: Vec<BTreeMap<u32, f64>> = vec![BTreeMap::new(); faces];
    for f in 0..faces {
        let o = root(&mut owner, f as u32);
        spread[o as usize] = spread[o as usize].with(&Spread::of(way[f], len(raw[f])));
        let v = m.face_verts(piece.faces[f] as usize);
        for k in 0..3 {
            let t = piece.twin[f * 3 + k];
            let other = if t == NONE { NONE } else { root(&mut owner, t / 3) };
            if other != o {
                let l = f64::from(len(sub(m.positions[v[k] as usize], m.positions[v[(k + 1) % 3] as usize])));
                rim[o as usize] += l;
                if other != NONE {
                    *near[o as usize].entry(other).or_default() += l;
                }
            }
        }
    }
    let cost = |a: usize, b: usize, l: f64, spread: &[Spread], rim: &[f64]| {
        spread[a].with(&spread[b]).round() + 0.2 * most * (1. - (l / rim[a].min(rim[b]).max(1e-12)).min(1.))
    };
    let mut born = vec![0u32; faces];
    let mut heap = BinaryHeap::new();
    let key = |c: f64| (c * 1e9) as u64;
    for (a, near) in near.iter().enumerate() {
        for (&b, &l) in near {
            if (a as u32) < b {
                heap.push(Reverse((key(cost(a, b as usize, l, &spread, &rim)), a as u32, b, 0u32, 0u32)));
            }
        }
    }
    while let Some(Reverse((c, a, b, wa, wb))) = heap.pop() {
        let (i, j) = (a as usize, b as usize);
        if owner[i] != a || owner[j] != b || born[i] != wa || born[j] != wb {
            continue;
        }
        if c > key(most) {
            break;
        }
        let (keep, gone) = if near[i].len() >= near[j].len() { (i, j) } else { (j, i) };
        let shared = near[keep].get(&(gone as u32)).copied().unwrap_or(0.);
        owner[gone] = keep as u32;
        spread[keep] = spread[keep].with(&spread[gone]);
        rim[keep] = (rim[keep] + rim[gone] - 2. * shared).max(1e-9);
        born[keep] += 1;
        for (o, l) in std::mem::take(&mut near[gone]) {
            near[o as usize].remove(&(gone as u32));
            if o as usize != keep {
                *near[keep].entry(o).or_default() += l;
                *near[o as usize].entry(keep as u32).or_default() += l;
            }
        }
        for (&o, &l) in &near[keep] {
            let c = cost(keep, o as usize, l, &spread, &rim);
            if c <= most {
                let (x, y) = ((keep as u32).min(o), (keep as u32).max(o));
                heap.push(Reverse((key(c), x, y, born[x as usize], born[y as usize])));
            }
        }
    }
    let mut out: BTreeMap<u32, Vec<u32>> = BTreeMap::new();
    for f in 0..faces as u32 {
        out.entry(root(&mut owner, f)).or_default().push(piece.faces[f as usize]);
    }
    out.into_values().collect()
}

impl Piece {
    fn new(faces: Vec<u32>, twin: &[u32]) -> Piece {
        let at: HashMap<u32, u32> = faces.iter().enumerate().map(|(i, f)| (*f, i as u32)).collect();
        let twin = faces.iter().flat_map(|f| (0..3).map(move |k| f * 3 + k)).map(|c| {
            let t = twin[c as usize];
            if t == NONE { NONE } else { at.get(&(t / 3)).map_or(NONE, |i| i * 3 + t % 3) }
        }).collect();
        Piece { faces, twin }
    }

    /// Each corner's point of the piece: corners that meet over uncut edges are one.
    fn points(&self) -> (Vec<u32>, usize) {
        let n = self.twin.len();
        let mut to: Vec<u32> = (0..n as u32).collect();
        fn root(o: &mut [u32], mut x: u32) -> u32 {
            while o[x as usize] != x {
                o[x as usize] = o[o[x as usize] as usize];
                x = o[x as usize];
            }
            x
        }
        for (c, &t) in self.twin.iter().enumerate() {
            if t != NONE && (c as u32) < t {
                for (a, b) in [(c as u32, next(t)), (next(c as u32), t)] {
                    let (a, b) = (root(&mut to, a), root(&mut to, b));
                    to[a.max(b) as usize] = a.min(b);
                }
            }
        }
        let mut name = vec![NONE; n];
        let mut count = 0;
        let out = (0..n as u32).map(|c| {
            let r = root(&mut to, c) as usize;
            if name[r] == NONE {
                name[r] = count;
                count += 1;
            }
            name[r]
        }).collect();
        (out, count as usize)
    }

    /// Its rims, each a round of corners whose edges have nothing across them.
    fn rims(&self) -> Vec<Vec<u32>> {
        let mut done = vec![false; self.twin.len()];
        let mut out = Vec::new();
        for c in 0..self.twin.len() as u32 {
            if self.twin[c as usize] != NONE || done[c as usize] {
                continue;
            }
            let mut rim = Vec::new();
            let mut at = c;
            while !done[at as usize] {
                done[at as usize] = true;
                rim.push(at);
                // Round the point the edge ends at, to the next one with nothing across.
                at = next(at);
                while self.twin[at as usize] != NONE {
                    at = next(self.twin[at as usize]);
                }
            }
            out.push(rim);
        }
        out
    }

    /// The piece opened until it is one sheet with one rim, or `None` when it must be split.
    fn opened(mut self, m: &Mesh) -> Option<Piece> {
        loop {
            let (point, count) = self.points();
            let rims = self.rims();
            let edge = self.twin.iter().filter(|t| **t == NONE).count();
            let around = count as i64 - ((self.twin.len() + edge) / 2) as i64 + self.faces.len() as i64;
            if rims.is_empty() || around != 2 - rims.len() as i64 {
                return None;
            }
            if rims.len() == 1 {
                return Some(self);
            }
            // The shortest way from the first rim to another, rather along the back and underneath.
            let mut out: Vec<Vec<u32>> = vec![Vec::new(); count];
            for c in 0..self.twin.len() as u32 {
                out[point[c as usize] as usize].push(c);
            }
            let corner = |c: u32| m.positions[m.corner_verts[(self.faces[c as usize / 3] * 3 + c % 3) as usize] as usize];
            let mut goal = vec![false; count];
            rims[1..].iter().flatten().for_each(|c| goal[point[*c as usize] as usize] = true);
            let mut far = vec![f32::MAX; count];
            let mut by = vec![NONE; count];
            let mut heap = BinaryHeap::new();
            for c in &rims[0] {
                far[point[*c as usize] as usize] = 0.;
                heap.push(Reverse((0u32, point[*c as usize])));
            }
            let mut end = None;
            while let Some(Reverse((d, v))) = heap.pop() {
                if f32::from_bits(d) > far[v as usize] {
                    continue;
                }
                if goal[v as usize] {
                    end = Some(v);
                    break;
                }
                for &c in &out[v as usize] {
                    // Along the edge leaving here, and along the one that arrives.
                    for e in [c, prev(c)] {
                        let to = point[if e == c { next(c) } else { e } as usize];
                        let n = m.face_normal(self.faces[c as usize / 3] as usize);
                        let shown = 1. + 0.35 * (n[2] * 0.7 - n[1] * 0.7);
                        let d = f32::from_bits(d) + len(sub(corner(next(e)), corner(e))) * shown + 1e-9;
                        if d < far[to as usize] {
                            (far[to as usize], by[to as usize]) = (d, e);
                            heap.push(Reverse((d.to_bits(), to)));
                        }
                    }
                }
            }
            let mut at = end?;
            let mut cut = 0;
            while by[at as usize] != NONE {
                let e = by[at as usize];
                let t = self.twin[e as usize];
                if t != NONE {
                    self.twin[t as usize] = NONE;
                    self.twin[e as usize] = NONE;
                    cut += 1;
                }
                let (a, b) = (point[e as usize], point[next(e) as usize]);
                at = if a == at { b } else { a };
            }
            if cut == 0 {
                return None;
            }
        }
    }

    /// Whether a few flat sides make up most of it.
    fn sided(&self, m: &Mesh) -> bool {
        let mut sides: Vec<f32> = grow(m, self, 0.).iter().map(|s| s.iter().map(|f| m.face_area(*f as usize)).sum()).collect();
        sides.sort_unstable_by(|a, b| b.total_cmp(a));
        sides.iter().take(6).sum::<f32>() > 0.6 * sides.iter().sum::<f32>()
    }

    /// Two halves, each the faces nearer one of its two ends.
    fn halves(&self, m: &Mesh, twin: &[u32]) -> [Vec<u32>; 2] {
        let mid = |i: usize| -> V3 { mul(m.face_verts(self.faces[i] as usize).iter().fold([0.; 3], |s, v| add(s, m.positions[*v as usize])), 1. / 3.) };
        let mids: Vec<V3> = (0..self.faces.len()).map(mid).collect();
        let ways: Vec<V3> = self.faces.iter().map(|f| m.face_normal(*f as usize)).collect();
        // From before it was opened: a cut is no way round.
        let own = Piece::new(self.faces.clone(), twin);
        let walk = |from: &[usize]| -> (Vec<f32>, Vec<usize>) {
            let mut far = vec![f32::MAX; mids.len()];
            let mut of = vec![0; mids.len()];
            let mut heap = BinaryHeap::new();
            for (k, f) in from.iter().enumerate() {
                (far[*f], of[*f]) = (0., k);
                heap.push(Reverse((0u32, *f, k)));
            }
            while let Some(Reverse((d, f, k))) = heap.pop() {
                if f32::from_bits(d) > far[f] {
                    continue;
                }
                for c in 0..3 {
                    let t = own.twin[f * 3 + c];
                    if t == NONE {
                        continue;
                    }
                    let g = t as usize / 3;
                    let d = f32::from_bits(d) + len(sub(mids[f], mids[g])) * (1. + 3. * (1. - dot(ways[f], ways[g]))) + 1e-9;
                    if d < far[g] {
                        (far[g], of[g]) = (d, k);
                        heap.push(Reverse((d.to_bits(), g, k)));
                    }
                }
            }
            (far, of)
        };
        let farthest = |far: &[f32]| (0..far.len()).max_by(|a, b| far[*a].min(f32::MAX / 2.).total_cmp(&far[*b].min(f32::MAX / 2.)).then(b.cmp(a))).unwrap_or(0);
        let a = farthest(&walk(&[0]).0);
        let b = farthest(&walk(&[a]).0);
        if a == b {
            return [self.faces[..1].to_vec(), self.faces[1..].to_vec()];
        }
        let (_, of) = walk(&[a, b]);
        let side = |k: usize| self.faces.iter().zip(&of).filter(|(_, o)| **o == k).map(|(f, _)| *f).collect::<Vec<u32>>();
        [side(0), side(1)]
    }
}

fn next(c: u32) -> u32 {
    c / 3 * 3 + (c + 1) % 3
}

fn prev(c: u32) -> u32 {
    c / 3 * 3 + (c + 2) % 3
}

// ------------------------------------------------------------------ unrolling

/// The most a piece may be stretched over all of it, and the share of it that may be by more than half.
const STRETCH: (f32, f64) = (1.09, 0.03);

/// Lays an opened piece flat: unfolded face by face from its middle, then every face turned to
/// fit and the points put between them, over and over (as rigid as possible). `None` when it
/// folds over, laps itself or stretches too far.
fn unroll(m: &Mesh, piece: Piece, most: (f32, f64)) -> Option<Flat> {
    let faces = piece.faces.len();
    let (point, count) = piece.points();
    let corner = |c: usize| m.positions[m.corner_verts[piece.faces[c / 3] as usize * 3 + c % 3] as usize];
    // Each face laid flat by itself, its first corner at the origin.
    let own: Vec<[[f64; 2]; 3]> = (0..faces).map(|f| alone([0, 1, 2].map(|k| corner(f * 3 + k)))).collect();
    let area = |f: usize| own[f][1][0] * own[f][2][1] / 2.;
    let whole: f64 = (0..faces).map(area).sum();
    let tiny = whole * 1e-7 / faces as f64;
    // ---- unfolded
    let middle = mul((0..faces).fold([0.; 3], |s, f| add(s, corner(f * 3))), 1. / faces as f32);
    let start = (0..faces).filter(|f| area(*f) > tiny).min_by(|a, b| len(sub(corner(a * 3), middle)).total_cmp(&len(sub(corner(b * 3), middle)))).unwrap_or(0);
    let mut at = vec![[f64::NAN; 2]; count];
    for k in 0..3 {
        at[point[start * 3 + k] as usize] = own[start][k];
    }
    let mut seen = vec![false; faces];
    seen[start] = true;
    let mut heap = BinaryHeap::from([Reverse((0u64, start as u32))]);
    while let Some(Reverse((d, f))) = heap.pop() {
        for k in 0..3 {
            let t = piece.twin[f as usize * 3 + k];
            if t == NONE || seen[t as usize / 3] {
                continue;
            }
            let g = t as usize / 3;
            seen[g] = true;
            let (i, j) = (t as usize % 3, (t as usize % 3 + 1) % 3);
            let o = 3 - i - j;
            let (pi, pj) = (at[point[g * 3 + i] as usize], at[point[g * 3 + j] as usize]);
            let to = &mut at[point[g * 3 + o] as usize];
            if to[0].is_nan() {
                // The face's own edge onto the one already laid.
                let (qi, qj, qo) = (own[g][i], own[g][j], own[g][o]);
                let (e, w, v) = ([qj[0] - qi[0], qj[1] - qi[1]], [pj[0] - pi[0], pj[1] - pi[1]], [qo[0] - qi[0], qo[1] - qi[1]]);
                let l = (e[0] * e[0] + e[1] * e[1]).max(1e-24);
                let (c, s) = ((e[0] * w[0] + e[1] * w[1]) / l, (e[0] * w[1] - e[1] * w[0]) / l);
                *to = [pi[0] + c * v[0] - s * v[1], pi[1] + s * v[0] + c * v[1]];
            }
            let d = d + 1 + (len(sub(corner(g * 3), corner(f as usize * 3))) * 1e6) as u64;
            heap.push(Reverse((d, g as u32)));
        }
    }
    if at.iter().any(|p| !p[0].is_finite() || !p[1].is_finite()) {
        return None;
    }
    let side = whole.sqrt();
    rigid(&own, &point, &mut at, if faces <= 2 { 0 } else { 24 }, side);
    // ---- is it any good
    // Where it lies is free while it is fitted, and a piece may drift far off: brought back, or its
    // places would have no digits left for its own shape.
    if at.iter().flatten().any(|x| x.abs() > side * 64.) {
        let to = at[0];
        at.iter_mut().for_each(|p| *p = [p[0] - to[0], p[1] - to[1]]);
    }
    let (mut sum, mut bad) = (0f64, 0f64);
    for f in 0..faces {
        let u: [[f64; 2]; 3] = std::array::from_fn(|k| at[point[f * 3 + k] as usize]);
        let laid = ((u[1][0] - u[0][0]) * (u[2][1] - u[0][1]) - (u[2][0] - u[0][0]) * (u[1][1] - u[0][1])) / 2.;
        if area(f) <= tiny {
            if laid < -tiny {
                return None;
            }
            continue;
        }
        if laid <= 0. {
            return None;
        }
        let s = f64::from(pull(&own[f], &u));
        sum += s * area(f);
        bad += if s > 1.6 { area(f) } else { 0. };
    }
    let stretch = (sum / whole.max(1e-30)) as f32;
    if stretch > most.0 || bad > whole * most.1 || laps(&piece, &point, &at) {
        return None;
    }
    let at = point.iter().map(|p| at[*p as usize].map(|x| x as f32)).collect();
    Some(Flat { piece, at, stretch, area: whole as f32 })
}

/// Made as rigid as it can be: every face turned to fit and the points put between them, over and over. `own`: each face laid flat by
/// itself; `point`: which point each corner is; `side`: about how wide it all is.
fn rigid(own: &[[[f64; 2]; 3]], point: &[u32], at: &mut [[f64; 2]], rounds: usize, side: f64) {
    let (faces, count) = (own.len(), at.len());
    // Half the cotangent of each corner's angle, kept above zero so no point is pushed over its neighbours.
    let cot = |f: usize, k: usize| {
        let [a, b, c] = [k, (k + 1) % 3, (k + 2) % 3].map(|k| own[f][k]);
        let (e, g) = ([b[0] - a[0], b[1] - a[1]], [c[0] - a[0], c[1] - a[1]]);
        ((e[0] * g[0] + e[1] * g[1]) / (e[0] * g[1] - e[1] * g[0]).abs().max(1e-18)).clamp(0.02, 40.) / 2.
    };
    let weight: Vec<[f64; 3]> = (0..faces).map(|f| std::array::from_fn(|k| cot(f, (k + 2) % 3))).collect();
    // The matrix by rows: each point's neighbours, both sides of an edge as one.
    let mut pairs: Vec<(u32, u32, f64)> = Vec::with_capacity(faces * 6);
    for f in 0..faces {
        for k in 0..3 {
            let (i, j, w) = (point[f * 3 + k], point[f * 3 + (k + 1) % 3], weight[f][k]);
            pairs.extend([(i, j, w), (j, i, w)]);
        }
    }
    pairs.sort_unstable_by_key(|p| (p.0, p.1));
    let mut row = vec![0u32; count + 1];
    let (mut col, mut val): (Vec<u32>, Vec<f64>) = (Vec::new(), Vec::new());
    let mut diag = vec![0f64; count];
    let mut last = (NONE, NONE);
    for (i, j, w) in pairs {
        if (i, j) == last {
            *val.last_mut().expect("one before") += w;
        } else {
            col.push(j);
            val.push(w);
            row[i as usize + 1] += 1;
            last = (i, j);
        }
        diag[i as usize] += w;
    }
    for i in 0..count {
        row[i + 1] += row[i];
    }
    let times = |x: &[[f64; 2]], out: &mut [[f64; 2]]| {
        for i in 0..count {
            let mut s = [diag[i] * x[i][0], diag[i] * x[i][1]];
            for e in row[i] as usize..row[i + 1] as usize {
                let (j, w) = (col[e] as usize, val[e]);
                s[0] -= w * x[j][0];
                s[1] -= w * x[j][1];
            }
            out[i] = s;
        }
    };
    let mut b = vec![[0f64; 2]; count];
    let (mut r, mut z, mut p, mut ap) = (b.clone(), b.clone(), b.clone(), b.clone());
    for _ in 0..rounds {
        b.fill([0.; 2]);
        for f in 0..faces {
            let u: [[f64; 2]; 3] = std::array::from_fn(|k| at[point[f * 3 + k] as usize]);
            let (mut c, mut s) = (0., 0.);
            for k in 0..3 {
                let j = (k + 1) % 3;
                let (x, y, w) = ([own[f][k][0] - own[f][j][0], own[f][k][1] - own[f][j][1]], [u[k][0] - u[j][0], u[k][1] - u[j][1]], weight[f][k]);
                c += w * (x[0] * y[0] + x[1] * y[1]);
                s += w * (x[0] * y[1] - x[1] * y[0]);
            }
            let l = (c * c + s * s).sqrt().max(1e-30);
            let (c, s) = (c / l, s / l);
            for k in 0..3 {
                let j = (k + 1) % 3;
                let (x, w) = ([own[f][k][0] - own[f][j][0], own[f][k][1] - own[f][j][1]], weight[f][k]);
                let t = [w * (c * x[0] - s * x[1]), w * (s * x[0] + c * x[1])];
                let (i, j) = (point[f * 3 + k] as usize, point[f * 3 + j] as usize);
                (b[i][0], b[i][1], b[j][0], b[j][1]) = (b[i][0] + t[0], b[i][1] + t[1], b[j][0] - t[0], b[j][1] - t[1]);
            }
        }
        // Conjugate gradients from where the points are.
        times(at, &mut ap);
        let mut rz = [0f64; 2];
        for i in 0..count {
            for k in 0..2 {
                r[i][k] = b[i][k] - ap[i][k];
                z[i][k] = r[i][k] / diag[i].max(1e-30);
                p[i][k] = z[i][k];
                rz[k] += r[i][k] * z[i][k];
            }
        }
        let first = rz;
        let from = at.to_vec();
        for _ in 0..80 {
            if rz[0] <= first[0] * 1e-4 + 1e-24 && rz[1] <= first[1] * 1e-4 + 1e-24 {
                break;
            }
            times(&p, &mut ap);
            let mut pap = [0f64; 2];
            for i in 0..count {
                pap[0] += p[i][0] * ap[i][0];
                pap[1] += p[i][1] * ap[i][1];
            }
            let a = [0, 1].map(|k| if pap[k] > 1e-30 { rz[k] / pap[k] } else { 0. });
            let mut to = [0f64; 2];
            for i in 0..count {
                for k in 0..2 {
                    at[i][k] += a[k] * p[i][k];
                    r[i][k] -= a[k] * ap[i][k];
                    z[i][k] = r[i][k] / diag[i].max(1e-30);
                    to[k] += r[i][k] * z[i][k];
                }
            }
            let g = [0, 1].map(|k| if rz[k] > 1e-30 { to[k] / rz[k] } else { 0. });
            for i in 0..count {
                for k in 0..2 {
                    p[i][k] = z[i][k] + g[k] * p[i][k];
                }
            }
            rz = to;
        }
        let moved = at.iter().zip(&from).map(|(a, b)| (a[0] - b[0]).abs().max((a[1] - b[1]).abs())).fold(0., f64::max);
        if moved < side * 1e-3 {
            break;
        }
    }
}

/// Each face laid flat by itself, its first corner at the origin.
fn alone([a, b, c]: [V3; 3]) -> [[f64; 2]; 3] {
    let (e, g) = (sub(b, a).map(f64::from), sub(c, a).map(f64::from));
    let l = (e[0] * e[0] + e[1] * e[1] + e[2] * e[2]).sqrt().max(1e-12);
    let x = (e[0] * g[0] + e[1] * g[1] + e[2] * g[2]) / l;
    let y = ((g[0] * g[0] + g[1] * g[1] + g[2] * g[2]) - x * x).max(0.).sqrt();
    [[0., 0.], [l, 0.], [x, y]]
}

/// Whether places of a sheet laid flat lie on one another: faces turned over, or its rim across its rim.
pub fn folds(faces: &[[u32; 3]], at: &[V2]) -> bool {
    let area = |t: &[u32; 3]| { let [a, b, c] = t.map(|v| at[v as usize].map(f64::from)); (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]) };
    let (up, down) = faces.iter().map(area).fold((0f64, 0f64), |(u, d), a| (u + a.max(0.), d - a.min(0.)));
    if up.min(down) > (up + down) * 0.004 { return true }
    let mut once: HashMap<(u32, u32), (u32, u32, u32)> = HashMap::new();
    for t in faces { for k in 0..3 { let (a, b) = (t[k], t[(k + 1) % 3]); once.entry((a.min(b), a.max(b))).or_insert((a, b, 0)).2 += 1 } }
    let mut rim: Vec<(u32, u32)> = once.into_values().filter(|e| e.2 == 1).map(|e| (e.0, e.1)).collect();
    rim.sort_unstable();
    crosses(&rim, |v| at[v as usize].map(f64::from))
}

/// A sheet laid flat as it would lie, as near as it goes to how `like` has it: up is up. `None` when it will not without a cut.
pub fn flattened(pts: &[V3], faces: &[[u32; 3]], like: &[V2]) -> Option<Vec<V2>> {
    let m = Mesh::from_triangles(pts.to_vec(), faces);
    let twin = twins(&m, &vec![true; faces.len()]);
    // Beaten hollow it is stretched more than what is cut to lie flat, and an ornament forgives it.
    let piece = Piece::new((0..faces.len() as u32).collect(), &twin);
    let laid = unroll(&m, piece.clone(), (1.4, 0.4)).or_else(|| spread(&m, piece))?;
    let mut out = like.to_vec();
    laid.piece.faces.iter().enumerate().for_each(|(k, f)| (0..3).for_each(|c| out[faces[*f as usize][c] as usize] = laid.at[k * 3 + c]));
    let used: std::collections::BTreeSet<u32> = faces.iter().flatten().copied().collect();
    let turned = faces.iter().map(|t| { let [a, b, c] = t.map(|v| like[v as usize]); (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]) }).sum::<f32>() < 0.;
    let middle = |of: &[V2]| { let s = used.iter().fold([0f64; 2], |s, v| [s[0] + f64::from(of[*v as usize][0]), s[1] + f64::from(of[*v as usize][1])]); s.map(|x| x / used.len() as f64) };
    if turned { used.iter().for_each(|v| out[*v as usize][0] *= -1.) }
    let (from, to) = (middle(&out), middle(like));
    let (mut c, mut s) = (0f64, 0f64);
    let about = |p: V2, m: [f64; 2]| [f64::from(p[0]) - m[0], f64::from(p[1]) - m[1]];
    for v in &used {
        let (a, b) = (about(out[*v as usize], from), about(like[*v as usize], to));
        (c, s) = (c + a[0] * b[0] + a[1] * b[1], s + a[0] * b[1] - a[1] * b[0]);
    }
    let l = (c * c + s * s).sqrt().max(1e-30);
    let (c, s) = (c / l, s / l);
    used.iter().for_each(|v| { let p = about(out[*v as usize], from); out[*v as usize] = [(c * p[0] - s * p[1] + to[0]) as f32, (s * p[0] + c * p[1] + to[1]) as f32] });
    Some(out)
}

/// The same begun from what cannot be folded: its rim on a circle and every other place in the middle of its neighbours (Tutte), then as
/// rigid as it goes with no step so long that a face would turn over. `None` when its rim crosses itself, or it is no single sheet.
fn spread(m: &Mesh, piece: Piece) -> Option<Flat> {
    let faces = piece.faces.len();
    let (point, count) = piece.points();
    let own: Vec<[[f64; 2]; 3]> = (0..faces).map(|f| alone([0, 1, 2].map(|k| m.positions[m.corner_verts[piece.faces[f] as usize * 3 + k] as usize]))).collect();
    let whole: f64 = own.iter().map(|o| o[1][0] * o[2][1] / 2.).sum();
    // ---- its rims, the longest of them outside
    let mut on: BTreeMap<u32, (u32, f64)> = BTreeMap::new();
    for c in (0..faces * 3).filter(|c| piece.twin[*c] == NONE) {
        let (o, k) = (&own[c / 3], c % 3);
        let far = (o[(k + 1) % 3][0] - o[k][0]).hypot(o[(k + 1) % 3][1] - o[k][1]);
        if on.insert(point[c], (point[next(c as u32) as usize], far)).is_some() { return None }
    }
    let mut rims: Vec<(f64, Vec<(u32, f64)>)> = Vec::new();
    while let Some((&first, _)) = on.iter().next() {
        let (mut l, mut at, mut long) = (Vec::new(), first, 0.);
        while let Some((to, far)) = on.remove(&at) { l.push((at, long)); long += far; at = to }
        if at != first { return None }
        rims.push((long, l));
    }
    rims.sort_by(|a, b| b.0.total_cmp(&a.0));
    let (long, outer) = rims.first()?;
    // ---- all of it in the middle of its neighbours, a hole's rim too: about a point of its own
    let mut near: Vec<Vec<u32>> = vec![Vec::new(); count + rims.len() - 1];
    for c in 0..faces * 3 { let (a, b) = (point[c], point[next(c as u32) as usize]); near[a as usize].push(b); near[b as usize].push(a) }
    for (h, (_, l)) in rims[1..].iter().enumerate() { for (v, _) in l { near[*v as usize].push((count + h) as u32); near[count + h].push(*v) } }
    near.iter_mut().for_each(|n| { n.sort_unstable(); n.dedup() });
    let r = (whole / std::f64::consts::PI).sqrt();
    let mut at = vec![[0f64; 2]; near.len()];
    let mut free = vec![true; near.len()];
    for (v, d) in outer { let (s, c) = (d / long * std::f64::consts::TAU).sin_cos(); (at[*v as usize], free[*v as usize]) = ([r * c, r * s], false) }
    let lack = |x: &[[f64; 2]], k: usize, i: usize| near[i].iter().map(|j| x[*j as usize][k]).sum::<f64>() - near[i].len() as f64 * x[i][k];
    for k in 0..2 {
        // Conjugate gradients.
        let mut rest: Vec<f64> = (0..near.len()).map(|i| if free[i] { lack(&at, k, i) } else { 0. }).collect();
        let mut p: Vec<[f64; 2]> = (0..near.len()).map(|i| [rest[i] / near[i].len().max(1) as f64, 0.]).collect();
        let mut rz: f64 = rest.iter().zip(&p).map(|(r, p)| r * p[0]).sum();
        let first = rz;
        for _ in 0..4000 {
            if rz <= first * 1e-22 + 1e-300 { break }
            let ap: Vec<f64> = (0..near.len()).map(|i| if free[i] { -lack(&p, 0, i) } else { 0. }).collect();
            let a = rz / p.iter().zip(&ap).map(|(p, a)| p[0] * a).sum::<f64>().max(1e-300);
            for i in 0..near.len() { at[i][k] += a * p[i][0]; rest[i] -= a * ap[i] }
            let to: f64 = rest.iter().enumerate().map(|(i, r)| r * r / near[i].len().max(1) as f64).sum();
            for i in 0..near.len() { p[i][0] = rest[i] / near[i].len().max(1) as f64 + to / rz * p[i][0] }
            rz = to;
        }
    }
    at.truncate(count);
    // ---- as rigid as it goes
    let tiny = whole * 1e-7 / faces as f64;
    let turned = |at: &[[f64; 2]], f: usize| { let [a, b, c] = [0, 1, 2].map(|k| at[point[f * 3 + k] as usize]); (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]) };
    let real: Vec<usize> = (0..faces).filter(|f| own[*f][1][0] * own[*f][2][1] / 2. > tiny).collect();
    if real.iter().any(|f| turned(&at, *f) <= 0.) { return None }
    for _ in 0..160 {
        let mut to = at.clone();
        rigid(&own, &point, &mut to, 1, 0.);
        // How far along before the first of them has no area: it goes with the square of the step.
        let step = real.iter().map(|f| {
            let ([a, b, c], [x, y, z]) = ([0, 1, 2].map(|k| at[point[f * 3 + k] as usize]), [0, 1, 2].map(|k| { let v = point[f * 3 + k] as usize; [to[v][0] - at[v][0], to[v][1] - at[v][1]] }));
            let (e, g, d, h) = ([b[0] - a[0], b[1] - a[1]], [c[0] - a[0], c[1] - a[1]], [y[0] - x[0], y[1] - x[1]], [z[0] - x[0], z[1] - x[1]]);
            let (q, l, o) = (d[0] * h[1] - d[1] * h[0], e[0] * h[1] - e[1] * h[0] + d[0] * g[1] - d[1] * g[0], e[0] * g[1] - e[1] * g[0]);
            let under = l * l - 4. * q * o;
            if under < 0. { return f64::MAX }
            // The nearer root ahead, told so that no digits are lost.
            let w = -0.5 * (l + under.sqrt().copysign(l));
            [if q != 0. { w / q } else { f64::MAX }, if w != 0. { o / w } else { f64::MAX }].into_iter().filter(|t| *t > 0.).fold(f64::MAX, f64::min)
        }).fold(f64::MAX, f64::min);
        let k = (step * 0.8).min(1.);
        let mut most = 0f64;
        for (a, b) in at.iter_mut().zip(&to) { for x in 0..2 { let d = (b[x] - a[x]) * k; a[x] += d; most = most.max(d.abs()) } }
        if most < r * 1e-3 { break }
    }
    if laps(&piece, &point, &at) { return None }
    let at = point.iter().map(|p| at[*p as usize].map(|x| x as f32)).collect();
    Some(Flat { piece, at, stretch: 1., area: whole as f32 })
}

/// How much a face is pulled one way or squeezed the other: 1 is not at all.
fn pull(own: &[[f64; 2]; 3], u: &[[f64; 2]; 3]) -> f32 {
    let (l, x, y) = (own[1][0].max(1e-15), own[2][0], own[2][1].max(1e-15));
    let (a, c) = ((u[1][0] - u[0][0]) / l, (u[1][1] - u[0][1]) / l);
    let (b, d) = ((u[2][0] - u[0][0] - a * x) / y, (u[2][1] - u[0][1] - c * x) / y);
    let (p, q) = ((a + d).hypot(c - b), (a - d).hypot(c + b));
    let (big, small) = ((p + q) / 2., ((p - q) / 2.).abs());
    big.max(1. / small.max(1e-6)) as f32
}

/// Whether a flat piece lies over itself: its rim crosses its own rim somewhere. The two sides of a cut lie on one
/// another, and which is over which there is a matter of rounding: a crossing goes past the line by more than that.
fn laps(piece: &Piece, point: &[u32], at: &[[f64; 2]]) -> bool {
    let rim: Vec<(u32, u32)> = (0..piece.twin.len() as u32).filter(|c| piece.twin[*c as usize] == NONE).map(|c| (point[c as usize], point[next(c) as usize])).collect();
    crosses(&rim, |v| at[v as usize])
}

/// Whether any two of these lines between points cross.
fn crosses(rim: &[(u32, u32)], at: impl Fn(u32) -> [f64; 2]) -> bool {
    if rim.len() < 4 {
        return false;
    }
    let ends = |e: &(u32, u32)| (at(e.0), at(e.1));
    let (mut lo, mut hi, mut long) = ([f64::MAX; 2], [f64::MIN; 2], 0.);
    for e in rim {
        let (a, b) = ends(e);
        for k in 0..2 {
            (lo[k], hi[k]) = (lo[k].min(a[k]).min(b[k]), hi[k].max(a[k]).max(b[k]));
        }
        long += (a[0] - b[0]).hypot(a[1] - b[1]);
    }
    let cell = (long / rim.len() as f64 * 1.5).max((hi[0] - lo[0]).max(hi[1] - lo[1]) / 256.).max(1e-9);
    let mut grid: HashMap<(i32, i32), Vec<u32>> = HashMap::new();
    let hair = (hi[0] - lo[0]).max(hi[1] - lo[1]) * 2e-5;
    // How far c lies to the left of the line from a to b, and 0 when no more than a hair.
    let turn = |a: [f64; 2], b: [f64; 2], c: [f64; 2]| {
        let (x, y) = (b[0] - a[0], b[1] - a[1]);
        let far = (x * (c[1] - a[1]) - y * (c[0] - a[0])) / x.hypot(y).max(1e-30);
        if far.abs() > hair { far } else { 0. }
    };
    for (i, e) in rim.iter().enumerate() {
        let (a, b) = ends(e);
        let on = |x: f64, k: usize| ((x - lo[k]) / cell) as i32;
        for y in on(a[1].min(b[1]), 1)..=on(a[1].max(b[1]), 1) {
            for x in on(a[0].min(b[0]), 0)..=on(a[0].max(b[0]), 0) {
                let had = grid.entry((x, y)).or_default();
                for &j in had.iter() {
                    let o = rim[j as usize];
                    if o.0 == e.0 || o.0 == e.1 || o.1 == e.0 || o.1 == e.1 {
                        continue;
                    }
                    let (c, d) = ends(&o);
                    if turn(a, b, c) * turn(a, b, d) < 0. && turn(c, d, a) * turn(c, d, b) < 0. {
                        return true;
                    }
                }
                had.push(i as u32);
            }
        }
    }
    false
}

/// Unrolls a piece; one that will not is cut where it turns, or where it does not turn, in halves,
/// until each part will. `round`: how round it was let grow.
fn settle(m: &Mesh, twin: &[u32], faces: Vec<u32>, round: f64) -> Vec<Flat> {
    let piece = Piece::new(faces, twin);
    if let Some(f) = piece.clone().opened(m).and_then(|p| unroll(m, p, STRETCH)) {
        return vec![f];
    }
    if piece.faces.len() == 1 {
        // A face with no area at all: nothing to see of it, so any place does.
        return vec![Flat { at: vec![[0.; 2]; 3], piece, stretch: 1., area: 0. }];
    }
    let round = round / 4.;
    // A box is cut at its edges; a bent handle, with no side to speak of, across.
    let mut parts = if round > 1e-5 && piece.sided(m) { grow(m, &piece, round) } else { Vec::new() };
    if parts.len() < 2 {
        parts = piece.halves(m, twin).into_iter().filter(|h| !h.is_empty()).collect();
    }
    parts.into_par_iter().flat_map_iter(|p| settle(m, twin, p, round)).collect()
}

/// Neighbours tried as one, the longest shared edge for its size first, as long as any will.
fn join(m: &Mesh, twin: &[u32], mut flats: Vec<Flat>) -> Vec<Flat> {
    let mut failed: HashSet<(u32, u32)> = HashSet::new();
    let name = |f: &Flat| f.piece.faces.iter().copied().min().unwrap_or(0);
    for _ in 0..8 {
        let mut of = vec![NONE; m.faces()];
        for (i, f) in flats.iter().enumerate() {
            f.piece.faces.iter().for_each(|x| of[*x as usize] = i as u32);
        }
        let mut shared: BTreeMap<(u32, u32), f32> = BTreeMap::new();
        let mut rim = vec![0f32; flats.len()];
        for (c, &t) in twin.iter().enumerate() {
            let a = of[c / 3];
            if a == NONE {
                continue;
            }
            let b = if t == NONE { NONE } else { of[t as usize / 3] };
            if a != b {
                let l = len(sub(m.positions[m.corner_verts[c] as usize], m.positions[m.corner_verts[next(c as u32) as usize] as usize]));
                rim[a as usize] += l;
                if a < b && b != NONE {
                    *shared.entry((a, b)).or_default() += l;
                }
            }
        }
        let mut pairs: Vec<(f32, u32, u32)> = shared.into_iter().map(|((a, b), l)| (l / rim[a as usize].min(rim[b as usize]).max(1e-12), a, b)).filter(|(s, a, b)| {
            *s > 0.12 && !failed.contains(&(name(&flats[*a as usize]), name(&flats[*b as usize])))
        }).collect();
        pairs.sort_by(|x, y| y.0.total_cmp(&x.0).then((x.1, x.2).cmp(&(y.1, y.2))));
        let mut taken = vec![false; flats.len()];
        pairs.retain(|(_, a, b)| {
            let free = !taken[*a as usize] && !taken[*b as usize];
            if free {
                (taken[*a as usize], taken[*b as usize]) = (true, true);
            }
            free
        });
        let tried: Vec<Option<Flat>> = pairs.par_iter().map(|(_, a, b)| {
            let mut faces = [&flats[*a as usize].piece.faces[..], &flats[*b as usize].piece.faces[..]].concat();
            faces.sort_unstable();
            Piece::new(faces, twin).opened(m).and_then(|p| unroll(m, p, STRETCH))
        }).collect();
        let mut gone = vec![false; flats.len()];
        let mut any = false;
        for ((_, a, b), t) in pairs.iter().zip(tried) {
            match t {
                Some(t) => {
                    flats[*a as usize] = t;
                    gone[*b as usize] = true;
                    any = true;
                }
                None => {
                    failed.insert((name(&flats[*a as usize]), name(&flats[*b as usize])));
                }
            }
        }
        let mut i = 0;
        flats.retain(|_| { i += 1; !gone[i - 1] });
        if !any && pairs.is_empty() {
            break;
        }
    }
    flats
}

/// Turns a flat piece so that up the model is up in it; one that lies level has +Y up.
fn stand(m: &Mesh, f: &mut Flat) {
    let mut way = [0f32; 2];
    let mut level = [0f32; 2];
    for (i, face) in f.piece.faces.iter().enumerate() {
        let [a, b, c] = [0, 1, 2].map(|k| m.positions[m.face_verts(*face as usize)[k] as usize]);
        let [p, q, r] = [0, 1, 2].map(|k| f.at[i * 3 + k]);
        let (e, g) = (sub(b, a), sub(c, a));
        let (u, v) = ([q[0] - p[0], q[1] - p[1]], [r[0] - p[0], r[1] - p[1]]);
        // The area comes in by itself: a slope is by one side, and is multiplied by both.
        let n = cross(e, g);
        let twice = len(n);
        if twice < 1e-14 {
            continue;
        }
        for (sum, d) in [(&mut way, [0., 0., 1.]), (&mut level, [0., 1., 0.])] {
            // The part of `d` in the face, as so much of each side.
            let (x, y) = (dot(cross(d, g), n) / (twice * twice), dot(cross(e, d), n) / (twice * twice));
            sum[0] += (u[0] * x + v[0] * y) * twice;
            sum[1] += (u[1] * x + v[1] * y) * twice;
        }
    }
    let long = |v: V2| v[0].hypot(v[1]);
    let d = if long(way) > f.area * 0.3 { way } else { level };
    let l = long(d);
    let (s, c) = if l > 1e-12 { (d[0] / l, d[1] / l) } else { (0., 1.) };
    let lo = f.at.iter_mut().fold([f32::MAX; 2], |lo, p| {
        *p = [p[0] * c - p[1] * s, p[0] * s + p[1] * c];
        [lo[0].min(p[0]), lo[1].min(p[1])]
    });
    f.at.iter_mut().for_each(|p| *p = [p[0] - lo[0], p[1] - lo[1]]);
}

/// Faces whose points know where on their panel they lie ([`crate::ornament::LAID`]) are flat as they
/// are: a piece for each side of each panel. Marks in `taken` which they were.
fn known(m: &Mesh, on: &[bool], twin: &[u32], taken: &mut [bool]) -> Vec<Flat> {
    let points = match crate::ornament::LAID.map(|n| m.f32s(n)) { [Some(u), Some(w), Some(n)] => Some([u, w, n]), _ => None };
    let strips = m.v3s(crate::ornament::STRIP);
    if points.is_none() && strips.is_none() { return Vec::new() }
    // A strip's number is told from a plate's by being far up.
    const STRIPS: i32 = 1 << 20;
    let place = |f: usize, k: usize| -> (V2, i32) {
        if let Some(s) = strips.map(|s| s[f * 3 + k]).filter(|s| s[2].abs() >= 0.5) { return ([s[0], s[1]], if s[2] > 0. { STRIPS + s[2].round() as i32 } else { 2 * STRIPS - s[2].round() as i32 }) }
        let v = m.face_verts(f)[k] as usize;
        points.map_or(([0.; 2], 0), |[u, w, n]| ([u[v], w[v]], n[v].round() as i32))
    };
    // Which way round each lies, 0 for none.
    let mut side: Vec<i32> = vec![0; m.faces()];
    let mut strip = vec![0f32; m.faces()];
    for f in (0..m.faces()).filter(|f| on[*f]) {
        let at = [0, 1, 2].map(|k| place(f, k));
        if at[0].1 < 1 || at.iter().any(|a| a.1 != at[0].1) { continue }
        let [a, b, c] = at.map(|a| a.0);
        let area = (b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0]);
        side[f] = at[0].1 * if area >= 0. { 1 } else { -1 };
        if at[0].1 >= STRIPS { strip[f] = area }
    }
    // A sheet's side lies one way: a sliver in it that is turned over by a hair goes with the rest. By what hangs together, for
    // another sheet's strips have the same numbers.
    let mut round: HashMap<(u32, i32), Vec<u32>> = HashMap::new();
    for f in (0..m.faces()).filter(|f| side[*f].abs() >= STRIPS) { m.face_verts(f).iter().for_each(|v| round.entry((*v, side[f].abs())).or_default().push(f as u32)) }
    let mut seen = vec![false; m.faces()];
    for f in 0..m.faces() {
        if side[f].abs() < STRIPS || std::mem::replace(&mut seen[f], true) { continue }
        let (mut whole, mut i) = (vec![f], 0);
        while i < whole.len() {
            let f = whole[i];
            for v in m.face_verts(f) {
                for o in &round[&(*v, side[f].abs())] { if !std::mem::replace(&mut seen[*o as usize], true) { whole.push(*o as usize) } }
            }
            i += 1;
        }
        let way = if whole.iter().map(|f| strip[*f]).sum::<f32>() >= 0. { 1 } else { -1 };
        // What is folded over by more than that stays a piece of its own: on the rest of it, it would lie twice.
        let thin = whole.iter().map(|f| strip[*f].abs()).sum::<f32>() / whole.len() as f32 * 0.05;
        whole.iter().for_each(|f| if strip[*f].abs() < thin { side[*f] = side[*f].abs() * way });
    }
    // They hang together by their points, whatever creases are between them.
    let mut at: HashMap<(u32, i32), Vec<u32>> = HashMap::new();
    for f in (0..m.faces()).filter(|f| side[*f] != 0) { m.face_verts(f).iter().for_each(|v| at.entry((*v, side[f])).or_default().push(f as u32)) }
    let mut out = Vec::new();
    let mut not: Vec<u32> = Vec::new();
    for f in 0..m.faces() {
        if side[f] == 0 || taken[f] { continue }
        let (mut faces, mut todo) = (Vec::new(), vec![f]);
        taken[f] = true;
        while let Some(f) = todo.pop() {
            faces.push(f as u32);
            for v in m.face_verts(f) {
                for o in at.get(&(*v, side[f])).into_iter().flatten() {
                    if !std::mem::replace(&mut taken[*o as usize], true) { todo.push(*o as usize) }
                }
            }
        }
        faces.sort_unstable();
        let flip = side[f].signum() as f32;
        let at: Vec<V2> = faces.iter().flat_map(|f| [0, 1, 2].map(|k| { let p = place(*f as usize, k).0; [p[0] * flip, p[1]] })).collect();
        // One that lies on itself, as a strap does whose thickness few triangles go round, is laid out like anything else.
        let mut names: HashMap<[i64; 2], u32> = HashMap::new();
        let mut pts: Vec<V2> = Vec::new();
        let own: Vec<[u32; 3]> = at.as_chunks::<3>().0.iter().map(|t| [0, 1, 2].map(|k| *names.entry(t[k].map(|x| (f64::from(x) / 2e-5).round() as i64)).or_insert_with(|| { pts.push(t[k]); pts.len() as u32 - 1 }))).filter(|t| t[0] != t[1] && t[1] != t[2] && t[0] != t[2]).collect();
        if folds(&own, &pts) { not.extend(faces); continue }
        let area = faces.iter().map(|f| m.face_area(*f as usize)).sum();
        out.push(Flat { piece: Piece::new(faces, twin), at, stretch: 1., area });
    }
    not.into_iter().for_each(|f| taken[f as usize] = false);
    out
}

/// How closely a face is looked at: a layer of the mesh. [`FINER`] says how many times finer each is laid: as all else is; a
/// body's hands and feet; skin that long hair lies over; a beast's legs, whose hair is in the picture alone.
pub const CLOSE: &str = "close";
pub const FINER: [f32; 4] = [1., 2., 0.5, 1.5];
/// How much of a face is ever seen, as how many times finer it is laid: a layer that cuts no piece, for each is laid by the mean of its own.
pub const SEEN: &str = "seen";

/// Lays the faces `on` out in one square. `dense`: how many times finer each face is laid.
pub fn unwrap(m: &Mesh, on: &[bool], ask: Ask, dense: &[f32]) -> Layout {
    let mut clock = crate::now::clock("layout");
    let twin = twins(m, on);
    let mut taken = vec![false; m.faces()];
    let known = known(m, on, &twin, &mut taken);
    let all = Piece::new((0..m.faces() as u32).filter(|f| on[*f as usize] && !taken[*f as usize]).collect(), &twin);
    clock.at("known");
    let grown = grow(m, &all, ROUND);
    clock.at("grown");
    let flats: Vec<Flat> = grown.into_par_iter().flat_map_iter(|g| settle(m, &twin, g, ROUND)).collect();
    clock.at("laid flat");
    let mut flats = join(m, &twin, flats);
    clock.at("joined");
    flats.extend(known);
    let close = m.u32s(CLOSE);
    // A piece is of one material, and its faces all as fine.
    let seen = m.f32s(SEEN);
    let shown = |f: &Flat| seen.map_or(1., |s| { let (a, b) = f.piece.faces.iter().fold((0f32, 0f32), |(a, b), t| { let w = m.face_area(*t as usize); (a + w * s[*t as usize], b + w) }); if b > 0. { a / b } else { 1. } });
    let times = |f: &Flat| dense.get(f.piece.faces[0] as usize).copied().unwrap_or(1.) * close.map_or(1., |c| FINER[(c[f.piece.faces[0] as usize] as usize).min(3)]) * shown(f);
    let mut packed;
    let mut tries = 0;
    loop {
        flats.par_iter_mut().for_each(|f| stand(m, f));
        let shapes: Vec<pack::Shape> = flats.par_iter().map(|f| pack::Shape::new(&f.at, times(f))).collect();
        packed = pack::pack(&shapes, ask.size, ask.margin, ask.quick);
        clock.at("packed");
        // One long piece in a square leaves most of it empty: shorter ones fill it.
        let longest = shapes.iter().map(|s| s.long()).fold(0., f32::max);
        if tries == 4 || packed.fill > 0.5 || longest * packed.scale < 0.8 {
            break;
        }
        tries += 1;
        let had = flats.len();
        flats = flats.into_par_iter().zip(shapes).flat_map_iter(|(f, s)| {
            if s.long() < longest * 0.7 || f.piece.faces.len() < 2 || taken[f.piece.faces[0] as usize] {
                return vec![f];
            }
            f.piece.halves(m, &twin).into_iter().filter(|h| !h.is_empty()).flat_map(|h| settle(m, &twin, h, ROUND)).collect()
        }).collect();
        // None to be made shorter: it would be put as it was.
        if flats.len() == had { break }
    }
    let mut out = Layout { uv: vec![[0.; 2]; m.corners()], flat: vec![[0.; 2]; m.corners()], piece: vec![NONE; m.faces()], said: Said::default() };
    for (i, (f, put)) in flats.iter().zip(&packed.puts).enumerate() {
        let by = packed.scale * times(f);
        for (k, face) in f.piece.faces.iter().enumerate() {
            out.piece[*face as usize] = i as u32;
            for c in 0..3 {
                let p = f.at[k * 3 + c];
                out.flat[*face as usize * 3 + c] = p;
                out.uv[*face as usize * 3 + c] = put.place(p, by);
            }
        }
    }
    let area: f32 = flats.iter().map(|f| f.area).sum();
    out.said = Said { pieces: flats.len(), coverage: packed.fill, stretch: flats.iter().map(|f| f.stretch * f.area).sum::<f32>() / area.max(1e-20), density: packed.scale * ask.size as f32, ..Default::default() };
    // What says itself how it lies is as it is.
    let asked: Vec<bool> = on.iter().zip(&taken).map(|(on, t)| *on && !t).collect();
    out.said.worst = worst(m, &asked, &out.flat);
    out
}

/// The stretch that 99 of 100 parts of the surface stay under.
fn worst(m: &Mesh, on: &[bool], flat: &[V2]) -> f32 {
    let mut all: Vec<(f32, f32)> = (0..m.faces()).filter(|f| on[*f]).filter_map(|f| {
        let [a, b, c] = [0, 1, 2].map(|k| m.positions[m.corner_verts[f * 3 + k] as usize]);
        let (e, g) = (sub(b, a), sub(c, a));
        let l = len(e);
        let area = len(cross(e, g));
        let x = dot(e, g) / l.max(1e-12);
        let own = [[0., 0.], [f64::from(l), 0.], [f64::from(x), f64::from(area / l.max(1e-12))]];
        (area > 1e-12).then(|| (pull(&own, &std::array::from_fn(|k| flat[f * 3 + k].map(f64::from))), area))
    }).collect();
    all.sort_by(|a, b| b.0.total_cmp(&a.0));
    let whole: f32 = all.iter().map(|a| a.1).sum();
    let mut left = whole * 0.01;
    all.iter().find(|a| { left -= a.1; left <= 0. }).map_or(1., |a| a.0)
}

/// UVs a mesh already has, taken as they are when they lie in the square: a scan or a character
/// whose pictures are laid out by hand keeps its places.
pub fn kept(m: &Mesh, on: &[bool], size: u32) -> Result<Layout, String> {
    let uv = m.v2s("uv").ok_or("it has no UVs to keep")?;
    if let Some(c) = (0..m.corners()).find(|c| on[c / 3] && uv[*c].iter().any(|x| !(-1e-4..=1.0001).contains(x))) {
        return Err(format!("its UVs go outside the picture ({:.2}, {:.2}), so they cannot be painted on: leave uv out for new ones", uv[c][0], uv[c][1]));
    }
    // Pieces are where the UVs run on over an edge.
    let e = Edges::new(m);
    let mut owner: Vec<u32> = (0..m.faces() as u32).collect();
    fn root(o: &mut [u32], mut x: u32) -> u32 {
        while o[x as usize] != x {
            o[x as usize] = o[o[x as usize] as usize];
            x = o[x as usize];
        }
        x
    }
    let same = |a: V2, b: V2| (a[0] - b[0]).abs() < 1e-5 && (a[1] - b[1]).abs() < 1e-5;
    for i in (0..e.len()).filter(|i| e.kind(m, *i) == EdgeKind::Manifold) {
        let (a, b) = (e.corners_of(i)[0], e.corners_of(i)[1]);
        if same(uv[a as usize], uv[next(b) as usize]) && same(uv[next(a) as usize], uv[b as usize]) {
            let (a, b) = (root(&mut owner, a / 3), root(&mut owner, b / 3));
            owner[a.max(b) as usize] = a.min(b);
        }
    }
    let mut names = BTreeMap::new();
    let piece: Vec<u32> = (0..m.faces() as u32).map(|f| {
        if !on[f as usize] { return NONE; }
        let r = root(&mut owner, f);
        let n = names.len() as u32;
        *names.entry(r).or_insert(n)
    }).collect();
    let (mut laid, mut real) = (0f64, 0f64);
    for f in (0..m.faces()).filter(|f| on[*f]) {
        let [a, b, c] = [uv[f * 3], uv[f * 3 + 1], uv[f * 3 + 2]];
        laid += f64::from((b[0] - a[0]) * (c[1] - a[1]) - (b[1] - a[1]) * (c[0] - a[0])).abs() / 2.;
        real += f64::from(m.face_area(f));
    }
    let scale = (laid / real.max(1e-30)).sqrt() as f32;
    let flat: Vec<V2> = uv.iter().map(|u| u.map(|x| x / scale.max(1e-9))).collect();
    let worst = worst(m, on, &flat);
    Ok(Layout { uv: uv.to_vec(), flat, piece, said: Said { pieces: names.len(), coverage: laid as f32, stretch: 0., worst, density: scale * size as f32, overlaps: 0 } })
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_ball_is_round_and_a_pipe_is_not() {
        let way = |n: &[V3]| n.iter().fold(Spread::default(), |s, n| s.with(&Spread::of(unit(*n), 1.))).round();
        let six = [[1., 0., 0.], [-1., 0., 0.], [0., 1., 0.], [0., -1., 0.], [0., 0., 1.], [0., 0., -1.]];
        assert!((way(&six) - 1. / 3.).abs() < 1e-6);
        assert!(way(&six[..4]) < 1e-6, "round a pipe");
        assert!(way(&[[0.3, 0.2, 0.9]; 3]) < 1e-6, "a flat face");
    }
}
