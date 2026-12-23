//! Meshes put in order for a game: halves mirrored and welded, triangles made even, holes closed and
//! loose bits dropped, a file's size and pivot set right, faces laid on a trim sheet, and collision
//! in few convex pieces.

use crate::recipe::Shape;
use rayon::prelude::*;
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{add, cross, dot, len, lerp, mul, sub, unit, Xf, V3};
use relay_mesh::{Data, Domain, Mesh};
use serde::Serialize;
use std::collections::HashMap;
use std::sync::Arc;

type Made = Result<Mesh, String>;

/// Triangles with their UVs and wear, and nothing else but marks carried over from `of`.
fn dressed(p: Vec<V3>, tris: &[[u32; 3]], uv: Vec<[f32; 2]>, wear: Vec<f32>, of: &Mesh) -> Mesh {
    let mut m = Mesh::from_triangles(p, tris);
    m.set_layer("uv", Domain::Corner, Data::V2(Arc::new(uv)));
    m.set_layer("wear", Domain::Face, Data::F32(Arc::new(wear)));
    if crate::sculpt::net::marked(of) { crate::sculpt::net::carry(&[of], &mut m, 0.02) }
    m
}

fn layers(t: &Mesh) -> (Vec<[f32; 2]>, Vec<f32>) {
    (t.v2s("uv").map_or_else(|| vec![[0.; 2]; t.corners()], <[_]>::to_vec), t.f32s("wear").map_or_else(|| vec![0.; t.faces()], <[_]>::to_vec))
}

/// The half on one side of the plane through the origin across an axis, and its mirror image, welded.
pub fn halves(m: &Mesh, axis: usize, keep: i8) -> Made {
    let t = m.weld(1e-6).triangulate();
    let (lo, hi) = t.bounds().ok_or("nothing to mirror")?;
    let near = len(sub(hi, lo)) * 1e-5;
    let (uv, wear) = layers(&t);
    let side = f32::from(keep);
    let mut p: Vec<V3> = t.positions.iter().map(|q| { let mut q = *q; if q[axis].abs() < near { q[axis] = 0. } q }).collect();
    let mut made: HashMap<(u32, u32), u32> = HashMap::new();
    let (mut tris, mut u, mut w): (Vec<[u32; 3]>, Vec<[f32; 2]>, Vec<f32>) = Default::default();
    for f in 0..t.faces() {
        let v: [u32; 3] = std::array::from_fn(|k| t.face_verts(f)[k]);
        let d = v.map(|v| p[v as usize][axis] * side);
        // On the plane or past it: no part of the half, nor its wall.
        if d.iter().all(|d| *d <= 0.) { continue }
        let mut poly: Vec<(u32, [f32; 2])> = Vec::with_capacity(4);
        for k in 0..3 {
            let l = (k + 1) % 3;
            if d[k] >= 0. { poly.push((v[k], uv[f * 3 + k])) }
            if (d[k] > 0. && d[l] < 0.) || (d[k] < 0. && d[l] > 0.) {
                let s = d[k] / (d[k] - d[l]);
                let id = *made.entry((v[k].min(v[l]), v[k].max(v[l]))).or_insert_with(|| {
                    let (a, b) = (v[k].min(v[l]), v[k].max(v[l]));
                    let (x, y) = (p[a as usize], p[b as usize]);
                    let mut q = lerp(x, y, x[axis] / (x[axis] - y[axis]));
                    q[axis] = 0.;
                    p.push(q);
                    p.len() as u32 - 1
                });
                let (a, b) = (uv[f * 3 + k], uv[f * 3 + l]);
                poly.push((id, [a[0] + (b[0] - a[0]) * s, a[1] + (b[1] - a[1]) * s]));
            }
        }
        for k in 1..poly.len().saturating_sub(1) {
            tris.push([poly[0].0, poly[k].0, poly[k + 1].0]);
            u.extend([poly[0].1, poly[k].1, poly[k + 1].1]);
            w.push(wear[f]);
        }
    }
    if tris.is_empty() { return Err("mirror(weld=True) keeps the side the solid is not on; say keep=\"-\", or move() it over the middle".into()) }
    let n = p.len() as u32;
    let mut all = p.clone();
    all.extend(p.iter().map(|q| { let mut q = *q; q[axis] = -q[axis]; q }));
    let k = tris.len();
    for f in 0..k {
        let v = tris[f];
        tris.push([v[0] + n, v[2] + n, v[1] + n]);
        let c = [u[f * 3], u[f * 3 + 2], u[f * 3 + 1]];
        u.extend(c);
        w.push(w[f]);
    }
    Ok(dressed(all, &tris, u, w, m).weld(1e-6).compact())
}

// ------------------------------------------------------------------ even triangles

/// A net whose triangles are changed one at a time.
struct Work {
    p: Vec<V3>,
    tris: Vec<[u32; 3]>,
    /// The triangles round each point.
    of: Vec<Vec<u32>>,
    /// Edges to keep, by their ends in order.
    sharp: std::collections::HashSet<(u32, u32)>,
}

const GONE: [u32; 3] = [u32::MAX; 3];
fn pair(a: u32, b: u32) -> (u32, u32) { (a.min(b), a.max(b)) }

impl Work {
    fn index(&mut self) {
        self.tris.retain(|t| *t != GONE);
        self.of = vec![Vec::new(); self.p.len()];
        for (i, t) in self.tris.iter().enumerate() { t.iter().for_each(|v| self.of[*v as usize].push(i as u32)) }
    }

    fn edges(&self) -> Vec<(u32, u32)> {
        let mut e: Vec<(u32, u32)> = self.tris.iter().flat_map(|t| [pair(t[0], t[1]), pair(t[1], t[2]), pair(t[2], t[0])]).collect();
        e.par_sort_unstable();
        e.dedup();
        e
    }

    fn beside(&self, a: u32, b: u32) -> Vec<u32> {
        self.of[a as usize].iter().copied().filter(|t| self.tris[*t as usize].contains(&b)).collect()
    }

    fn round(&self, v: u32) -> Vec<u32> {
        let mut n: Vec<u32> = self.of[v as usize].iter().flat_map(|t| self.tris[*t as usize]).filter(|x| *x != v).collect();
        n.sort_unstable();
        n.dedup();
        n
    }

    fn long(&self, a: u32, b: u32) -> f32 { len(sub(self.p[a as usize], self.p[b as usize])) }

    /// How many edges to keep meet at a point.
    fn ends(&self, v: u32) -> usize { self.round(v).into_iter().filter(|n| self.sharp.contains(&pair(v, *n))).count() }

    fn split(&mut self, most: f32) {
        for _ in 0..12 {
            let long: Vec<(u32, u32)> = self.edges().into_iter().filter(|(a, b)| self.long(*a, *b) > most).collect();
            if long.is_empty() || self.tris.len() > 3_000_000 { break }
            let mut mid: HashMap<(u32, u32), u32> = HashMap::with_capacity(long.len());
            for (a, b) in long {
                self.p.push(lerp(self.p[a as usize], self.p[b as usize], 0.5));
                let m = self.p.len() as u32 - 1;
                mid.insert((a, b), m);
                if self.sharp.remove(&(a, b)) { self.sharp.insert(pair(a, m)); self.sharp.insert(pair(m, b)); }
            }
            let mut out = Vec::with_capacity(self.tris.len() * 2);
            for t in &self.tris {
                let m: [Option<u32>; 3] = std::array::from_fn(|k| mid.get(&pair(t[k], t[(k + 1) % 3])).copied());
                match m.iter().flatten().count() {
                    0 => out.push(*t),
                    1 => { let k = m.iter().position(Option::is_some).unwrap_or(0); let x = m[k].unwrap_or(0); let (a, b, c) = (t[k], t[(k + 1) % 3], t[(k + 2) % 3]); out.extend([[a, x, c], [x, b, c]]) }
                    2 => {
                        let k = m.iter().position(Option::is_none).unwrap_or(0);
                        // The whole edge is a to b; the halves are on the two that meet at c.
                        let (a, b, c) = (t[k], t[(k + 1) % 3], t[(k + 2) % 3]);
                        let (x, y) = (m[(k + 1) % 3].unwrap_or(0), m[(k + 2) % 3].unwrap_or(0));
                        out.push([x, c, y]);
                        if len(sub(self.p[a as usize], self.p[x as usize])) < len(sub(self.p[b as usize], self.p[y as usize])) { out.extend([[a, b, x], [a, x, y]]) } else { out.extend([[a, b, y], [b, x, y]]) }
                    }
                    _ => { let [x, y, z] = m.map(|m| m.unwrap_or(0)); out.extend([[t[0], x, z], [x, t[1], y], [z, y, t[2]], [x, y, z]]) }
                }
            }
            self.tris = out;
        }
        self.index();
    }

    fn normal(&self, t: [u32; 3]) -> V3 {
        let [a, b, c] = t.map(|v| self.p[v as usize]);
        cross(sub(b, a), sub(c, a))
    }

    fn collapse(&mut self, least: f32, most: f32) {
        let mut short: Vec<((u32, u32), f32)> = self.edges().into_iter().map(|e| (e, self.long(e.0, e.1))).filter(|e| e.1 < least).collect();
        short.sort_by(|a, b| a.1.total_cmp(&b.1).then(a.0.cmp(&b.0)));
        for ((a, b), _) in short {
            if self.of[a as usize].is_empty() || self.of[b as usize].is_empty() || self.long(a, b) >= least { continue }
            let both = self.beside(a, b);
            if both.len() != 2 { continue }
            let kept = self.sharp.contains(&pair(a, b));
            let (ea, eb) = (self.ends(a), self.ends(b));
            // The one that goes is the freer: a corner stays, and a point on a sharp edge moves along it alone.
            let free = |e: usize| e == 0 || (e == 2 && kept);
            let (from, to) = if free(ea) && (ea <= eb || !free(eb)) { (a, b) } else if free(eb) { (b, a) } else { continue };
            // Only the two beside it may be common neighbours, or the skin would pinch.
            let (ra, rb) = (self.round(a), self.round(b));
            if ra.iter().filter(|x| rb.binary_search(x).is_ok()).count() != 2 { continue }
            let (ef, et) = if from == a { (ea, eb) } else { (eb, ea) };
            let at = if ef == et && ef == 0 { lerp(self.p[a as usize], self.p[b as usize], 0.5) } else { self.p[to as usize] };
            let ring: Vec<u32> = if at == self.p[to as usize] { if from == a { ra } else { rb } } else { ra.iter().chain(&rb).copied().collect() };
            if ring.iter().any(|n| *n != a && *n != b && len(sub(self.p[*n as usize], at)) > most) { continue }
            // No face turns over.
            let bad = [from, to].iter().any(|v| (at != self.p[*v as usize]) && self.of[*v as usize].iter().filter(|t| !both.contains(t)).any(|t| {
                let t = self.tris[*t as usize];
                let q = t.map(|x| if x == *v { at } else { self.p[x as usize] });
                let (o, n) = (self.normal(t), cross(sub(q[1], q[0]), sub(q[2], q[0])));
                dot(unit(o), unit(n)) < 0.4
            }));
            if bad { continue }
            for t in both {
                let v = std::mem::replace(&mut self.tris[t as usize], GONE);
                v.iter().for_each(|x| self.of[*x as usize].retain(|q| *q != t));
            }
            let moved = std::mem::take(&mut self.of[from as usize]);
            for t in &moved { self.tris[*t as usize].iter_mut().filter(|x| **x == from).for_each(|x| *x = to) }
            self.of[to as usize].extend(moved);
            self.p[to as usize] = at;
            let own: Vec<(u32, u32)> = if ef > 0 { self.sharp.iter().filter(|e| e.0 == from || e.1 == from).copied().collect() } else { Vec::new() };
            for e in own { self.sharp.remove(&e); let o = if e.0 == from { e.1 } else { e.0 }; if o != to { self.sharp.insert(pair(o, to)); } }
        }
        self.index();
    }

    fn flip(&mut self) {
        for (a, b) in self.edges() {
            if self.sharp.contains(&(a, b)) { continue }
            let both = self.beside(a, b);
            let &[s, t] = &both[..] else { continue };
            let other = |t: u32| self.tris[t as usize].into_iter().find(|v| *v != a && *v != b);
            let (Some(c), Some(d)) = (other(s), other(t)) else { continue };
            if c == d || !self.beside(c, d).is_empty() { continue }
            let want = |v: u32| if self.sharp.is_empty() || self.ends(v) == 0 { 6i32 } else { 5 };
            let count = |v: u32| self.of[v as usize].len() as i32;
            let off = |x: i32| x * x;
            let was = off(count(a) - want(a)) + off(count(b) - want(b)) + off(count(c) - want(c)) + off(count(d) - want(d));
            let now = off(count(a) - 1 - want(a)) + off(count(b) - 1 - want(b)) + off(count(c) + 1 - want(c)) + off(count(d) + 1 - want(d));
            if now >= was { continue }
            // Turned as the first is: it goes a to b or b to a.
            let v = self.tris[s as usize];
            let k = v.iter().position(|x| *x == c).unwrap_or(0);
            let (p, q) = (v[(k + 1) % 3], v[(k + 2) % 3]);
            let (one, two) = ([c, p, d], [c, d, q]);
            let mean = unit(add(self.normal(v), self.normal(self.tris[t as usize])));
            let (n1, n2) = (self.normal(one), self.normal(two));
            if dot(unit(n1), mean) < 0.7 || dot(unit(n2), mean) < 0.7 { continue }
            self.tris[s as usize] = one;
            self.tris[t as usize] = two;
            self.of[q as usize].retain(|x| *x != s);
            self.of[p as usize].retain(|x| *x != t);
            self.of[d as usize].push(s);
            self.of[c as usize].push(t);
        }
    }
}

/// Triangles all of about one size, sharp edges kept where they are.
pub fn remesh(m: &Mesh, edge: f32, sharp: f32) -> Made {
    let t = m.weld(1e-6).triangulate();
    let (lo, hi) = t.bounds().ok_or("nothing to remesh")?;
    let area: f32 = (0..t.faces()).map(|f| t.face_area(f)).sum();
    let edge = if edge > 0. { edge } else { len(sub(hi, lo)) / 40. };
    let count = area / (edge * edge * 0.433);
    if count > 1.5e6 { return Err(format!("remesh({edge:.4}) comes to about {:.1} million triangles; use a longer edge", count / 1e6)) }
    let mut tris: Vec<[u32; 3]> = t.tris().filter(|t| t[0] != t[1] && t[1] != t[2] && t[2] != t[0]).collect();
    tris.sort_unstable();
    tris.dedup();
    let mut w = Work { p: t.positions.to_vec(), tris, of: Vec::new(), sharp: Default::default() };
    w.index();
    let least = sharp.to_radians().cos();
    for (a, b) in w.edges() {
        let f = w.beside(a, b);
        if f.len() != 2 || dot(unit(w.normal(w.tris[f[0] as usize])), unit(w.normal(w.tris[f[1] as usize]))) < least { w.sharp.insert((a, b)); }
    }
    // The skin and the lines to stay on.
    let skin = Bvh::of(&t);
    let lines: Vec<[V3; 2]> = { let mut s: Vec<(u32, u32)> = w.sharp.iter().copied().collect(); s.sort_unstable(); s.into_iter().map(|(a, b)| [w.p[a as usize], w.p[b as usize]]).collect() };
    let rails = Bvh::new(lines.iter().map(|[a, b]| [*a, *b, *b]).collect());
    for _ in 0..5 {
        w.split(edge * 4. / 3.);
        w.collapse(edge * 0.8, edge * 4. / 3.);
        w.flip();
        let new: Vec<V3> = (0..w.p.len() as u32).into_par_iter().map(|v| {
            let p = w.p[v as usize];
            if w.of[v as usize].is_empty() { return p }
            let round = w.round(v);
            let on: Vec<u32> = round.iter().copied().filter(|n| w.sharp.contains(&pair(v, *n))).collect();
            match on.len() {
                0 => {
                    let mid = mul(round.iter().fold([0.; 3], |s, n| add(s, w.p[*n as usize])), 1. / round.len() as f32);
                    let n = unit(w.of[v as usize].iter().fold([0.; 3], |s, t| add(s, w.normal(w.tris[*t as usize]))));
                    let d = sub(mid, p);
                    let q = add(p, mul(sub(d, mul(n, dot(d, n))), 0.8));
                    skin.nearest(q, edge * 4.).map_or(p, |h| h.1)
                }
                2 => {
                    let (a, b) = (w.p[on[0] as usize], w.p[on[1] as usize]);
                    // A bend in the line is a corner.
                    if dot(unit(sub(p, a)), unit(sub(b, p))) < 0.85 { return p }
                    rails.nearest(lerp(p, lerp(a, b, 0.5), 0.6), edge * 4.).map_or(p, |h| h.1)
                }
                _ => p,
            }
        }).collect();
        w.p = new;
    }
    let n = w.tris.len();
    let plain = Mesh::from_triangles(w.p, &w.tris).compact();
    let tris: Vec<[u32; 3]> = plain.tris().collect();
    // Its UVs, where it had any, by the place each corner came from.
    let (uv, _) = layers(&t);
    let uv = if uv.iter().all(|u| *u == [0.; 2]) { vec![[0.; 2]; n * 3] } else {
        tris.par_iter().flat_map_iter(|t| {
            let q = t.map(|v| plain.positions[v as usize]);
            let mid = mul(add(add(q[0], q[1]), q[2]), 1. / 3.);
            let f = skin.nearest(mid, f32::MAX).map_or(0, |h| h.2 as usize);
            q.map(|q| crate::solid::mix(q, skin.triangles()[f], [uv[f * 3], uv[f * 3 + 1], uv[f * 3 + 2]]))
        }).collect()
    };
    Ok(dressed(plain.positions.to_vec(), &tris, uv, vec![0.; n], m))
}

// ------------------------------------------------------------------ mending

#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Mend {
    pub of: Shape,
    /// Points nearer than this are one; 0 for what its size asks.
    pub weld: f64,
    /// Bits smaller than this share of the whole are dropped.
    pub loose: f64,
    pub close: bool,
}

pub fn mend(s: &Mend, m: &Mesh) -> Made { whole(m, s.weld, s.loose, s.close) }

fn whole(m: &Mesh, weld: f64, loose: f64, close: bool) -> Made {
    let (lo, hi) = m.bounds().ok_or("nothing to mend")?;
    let size = len(sub(hi, lo));
    let t = m.weld(if weld > 0. { weld as f32 } else { (size * 2e-5).max(1e-6) }).triangulate();
    let (uv0, wear0) = layers(&t);
    // Faces with no area, and the same face twice, go.
    let mut seen = std::collections::HashSet::new();
    let mut tris: Vec<[u32; 3]> = Vec::new();
    let mut uv: Vec<[[f32; 2]; 3]> = Vec::new();
    let mut wear: Vec<f32> = Vec::new();
    for (f, v) in t.tris().enumerate() {
        let mut k = v;
        k.sort_unstable();
        if k[0] == k[1] || k[1] == k[2] || !v.iter().all(|v| t.positions[*v as usize].iter().all(|x| x.is_finite())) || !seen.insert(k) { continue }
        tris.push(v);
        uv.push([uv0[f * 3], uv0[f * 3 + 1], uv0[f * 3 + 2]]);
        wear.push(wear0[f]);
    }
    if tris.is_empty() { return Err("nothing to mend: no face of it has an area".into()) }
    let edge_of = |tris: &[[u32; 3]]| {
        let mut e: HashMap<(u32, u32), Vec<(u32, bool)>> = HashMap::with_capacity(tris.len() * 2);
        for (f, t) in tris.iter().enumerate() { for k in 0..3 { let (a, b) = (t[k], t[(k + 1) % 3]); e.entry(pair(a, b)).or_default().push((f as u32, a < b)) } }
        e
    };
    // Each piece turned one way all over, then outward.
    let e = edge_of(&tris);
    let mut piece = vec![u32::MAX; tris.len()];
    let mut turned = vec![false; tris.len()];
    let mut pieces: Vec<Vec<u32>> = Vec::new();
    for f in 0..tris.len() as u32 {
        if piece[f as usize] != u32::MAX { continue }
        let id = pieces.len() as u32;
        let (mut todo, mut all) = (vec![f], Vec::new());
        piece[f as usize] = id;
        while let Some(g) = todo.pop() {
            all.push(g);
            let t = tris[g as usize];
            for k in 0..3 {
                let (a, b) = (t[k], t[(k + 1) % 3]);
                let beside = &e[&pair(a, b)];
                // Three and more at an edge tell nothing.
                if beside.len() != 2 { continue }
                for (h, way) in beside {
                    if piece[*h as usize] == u32::MAX {
                        piece[*h as usize] = id;
                        turned[*h as usize] = turned[g as usize] ^ (*way == (a < b));
                        todo.push(*h);
                    }
                }
            }
        }
        pieces.push(all);
    }
    let p = &t.positions;
    let volume = |all: &[u32], turned: &[bool]| all.iter().map(|f| { let [a, b, c] = tris[*f as usize].map(|v| sub(p[v as usize], lo)); let v = dot(a, cross(b, c)) as f64; if turned[*f as usize] { -v } else { v } }).sum::<f64>();
    let mut keep = vec![true; tris.len()];
    let ext = |all: &[u32]| { let (a, b) = all.iter().flat_map(|f| tris[*f as usize]).fold(([f32::MAX; 3], [f32::MIN; 3]), |(l, h), v| (std::array::from_fn(|k| l[k].min(p[v as usize][k])), std::array::from_fn(|k| h[k].max(p[v as usize][k])))); len(sub(b, a)) };
    let largest = pieces.iter().map(|x| ext(x)).fold(0., f32::max);
    for all in &pieces {
        if ext(all) < largest * loose as f32 { all.iter().for_each(|f| keep[*f as usize] = false); continue }
        if volume(all, &turned) < 0. { all.iter().for_each(|f| turned[*f as usize] = !turned[*f as usize]) }
    }
    let (mut tr, mut u, mut w): (Vec<[u32; 3]>, Vec<[f32; 2]>, Vec<f32>) = Default::default();
    for f in (0..tris.len()).filter(|f| keep[*f]) {
        let (v, c) = (tris[f], uv[f]);
        if turned[f] { tr.push([v[0], v[2], v[1]]); u.extend([c[0], c[2], c[1]]) } else { tr.push(v); u.extend(c) }
        w.push(wear[f]);
    }
    let mut p = p.to_vec();
    if close {
        // Rims of holes, each strung together and closed over.
        let have: std::collections::HashSet<(u32, u32)> = tr.iter().flat_map(|t| [(t[0], t[1]), (t[1], t[2]), (t[2], t[0])]).collect();
        let mut open: Vec<(u32, u32)> = have.iter().filter(|(a, b)| !have.contains(&(*b, *a))).map(|(a, b)| (*b, *a)).collect();
        open.sort_unstable();
        let mut next: HashMap<u32, Vec<u32>> = HashMap::new();
        open.iter().for_each(|(a, b)| next.entry(*a).or_default().push(*b));
        for (a, _) in open.clone() {
            let mut rim = Vec::new();
            let mut v = a;
            while let Some(b) = next.get_mut(&v).and_then(Vec::pop) {
                // Where a rim touches itself the loop is done.
                if let Some(k) = rim.iter().position(|x| *x == v) { let own: Vec<u32> = rim.drain(k..).collect(); fill(&own, &mut p, &mut tr) }
                rim.push(v);
                v = b;
            }
            if v == a { fill(&rim, &mut p, &mut tr) }
        }
        u.resize(tr.len() * 3, [0.; 2]);
        w.resize(tr.len(), 0.);
    }
    Ok(dressed(p, &tr, u, w, m).compact())
}

/// Closes a rim: flat over its own plane, or, where that is no use, from a point in its middle.
fn fill(rim: &[u32], p: &mut Vec<V3>, tris: &mut Vec<[u32; 3]>) {
    if rim.len() < 3 { return }
    if rim.len() == 3 { tris.push([rim[0], rim[1], rim[2]]); return }
    let mid = mul(rim.iter().fold([0.; 3], |s, v| add(s, p[*v as usize])), 1. / rim.len() as f32);
    let n = (0..rim.len()).fold([0.; 3], |s, i| add(s, cross(sub(p[rim[i] as usize], mid), sub(p[rim[(i + 1) % rim.len()] as usize], mid))));
    let up = unit(n);
    let size = rim.iter().map(|v| len(sub(p[*v as usize], mid))).fold(0., f32::max);
    if len(up) > 0.5 && rim.iter().all(|v| dot(sub(p[*v as usize], mid), up).abs() < size * 0.25) {
        let xf = super::place::standing(mid, up, 0., 1.);
        let flat: Vec<[f64; 2]> = rim.iter().map(|v| { let d = sub(p[*v as usize], mid); std::array::from_fn(|c| (0..3).map(|r| d[r] as f64 * xf.0[r][c]).sum()) }).collect();
        let new = relay_mesh::tri::polygon(&flat, &[]);
        if new.len() == rim.len() - 2 {
            tris.extend(new.iter().map(|t| {
                let [a, b, c] = t.map(|i| flat[i as usize]);
                let ccw = (b[0] - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (b[1] - a[1]) > 0.;
                let v = t.map(|i| rim[i as usize]);
                if ccw { v } else { [v[0], v[2], v[1]] }
            }));
            return;
        }
    }
    p.push(mid);
    let c = p.len() as u32 - 1;
    tris.extend((0..rim.len()).map(|i| [rim[i], rim[(i + 1) % rim.len()], c]));
}

// ------------------------------------------------------------------ size and pivot

#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Fit {
    pub of: Shape,
    /// Its largest side, or its height.
    pub size: Option<f64>,
    pub height: Option<f64>,
    /// "base", "centre", "corner" or "keep".
    pub pivot: String,
    /// Which of its axes is up: "z", "y", "-y", "x", "-x", "-z".
    pub up: String,
}

pub fn fit(s: &Fit, mut m: Mesh) -> Made {
    let turn = match s.up.as_str() { "y" => [90., 0., 0.], "-y" => [-90., 0., 0.], "x" => [0., -90., 0.], "-x" => [0., 90., 0.], "-z" => [180., 0., 0.], _ => [0.; 3] };
    m.transform(&Xf::at_rot([0.; 3], turn));
    let (lo, hi) = m.bounds().ok_or("nothing to fit")?;
    let e: [f64; 3] = std::array::from_fn(|k| (hi[k] - lo[k]) as f64);
    let by = match (s.height, s.size) { (Some(h), _) => h / e[2].max(1e-9), (_, Some(x)) => x / e.iter().cloned().fold(1e-9, f64::max), _ => 1. };
    let c: [f64; 3] = std::array::from_fn(|k| (hi[k] + lo[k]) as f64 / 2.);
    let at = match s.pivot.as_str() { "centre" => c, "corner" => lo.map(f64::from), "keep" => [0.; 3], _ => [c[0], c[1], lo[2] as f64] };
    m.transform(&Xf::scale([by; 3]).then_after(&Xf::translate(at.map(|x| -x))));
    Ok(m)
}

// ------------------------------------------------------------------ trim sheets

/// UVs that lay every flat side across one band of a trim sheet, running along an axis.
#[derive(Debug, Clone, PartialEq, Serialize)]
pub struct Trim {
    pub of: Shape,
    pub band: [f64; 2],
    pub along: u8,
}

pub fn trim(s: &Trim, m: Mesh) -> Made {
    let mut t = m.weld(1e-6).triangulate();
    let e = relay_mesh::Edges::new(&t);
    let n: Vec<V3> = (0..t.faces()).map(|f| t.face_normal(f)).collect();
    let mut own: Vec<u32> = (0..t.faces() as u32).collect();
    fn root(p: &mut [u32], mut x: u32) -> u32 { while p[x as usize] != x { p[x as usize] = p[p[x as usize] as usize]; x = p[x as usize]; } x }
    for i in 0..e.len() {
        let c = e.corners_of(i);
        if c.len() != 2 { continue }
        let (a, b) = (e.corner_face[c[0] as usize], e.corner_face[c[1] as usize]);
        if dot(n[a as usize], n[b as usize]) > 0.985 { let (a, b) = (root(&mut own, a), root(&mut own, b)); own[a.max(b) as usize] = a.min(b) }
    }
    let of: Vec<u32> = (0..t.faces() as u32).map(|f| root(&mut own, f)).collect();
    let axis: V3 = std::array::from_fn(|k| f32::from(k == s.along as usize));
    let other: V3 = std::array::from_fn(|k| f32::from(k == (s.along as usize + 1) % 3));
    // One pair of ways for a whole side, by its first face, so that it is not torn where it bends a little.
    let ways = |f: u32| { let n = n[f as usize]; let flat = |a: V3| sub(a, mul(n, dot(a, n))); let u = if len(flat(axis)) > 0.1 { unit(flat(axis)) } else { unit(flat(other)) }; (u, cross(n, u)) };
    let mut span: HashMap<u32, (f32, f32)> = HashMap::new();
    for (f, side) in of.iter().enumerate() { let (_, v) = ways(*side); for p in t.face_verts(f) { let y = dot(t.positions[*p as usize], v); let s = span.entry(*side).or_insert((f32::MAX, f32::MIN)); *s = (s.0.min(y), s.1.max(y)) } }
    let (a, b) = (s.band[0] as f32, s.band[1] as f32);
    let uv: Vec<[f32; 2]> = (0..t.faces()).flat_map(|f| {
        let (u, v) = ways(of[f]);
        let (lo, hi) = span[&of[f]];
        let k = (b - a) / (hi - lo).max(1e-6);
        t.face_verts(f).iter().map(|p| { let p = t.positions[*p as usize]; [dot(p, u) * k.abs(), a + (dot(p, v) - lo) * k] }).collect::<Vec<_>>()
    }).collect();
    t.set_layer("uv", Domain::Corner, Data::V2(Arc::new(uv)));
    Ok(t)
}

// ------------------------------------------------------------------ collision and sparser versions

/// Shares of the triangles a model needs as it gets smaller on the screen: at half, a quarter, an eighth
/// of a full view and so on, until it is a handful of pixels or of triangles.
pub fn chain(tris: usize) -> Vec<f64> {
    // A triangle under about eight pixels is lost: this many are on a screen 1080 high at full view.
    let mut out: Vec<f64> = Vec::new();
    let full = 1080. * 1080. * 0.5 / 8.;
    for k in 1..=4 {
        let screen = 0.5f64.powi(k);
        let most = full * screen * screen;
        let last = out.last().copied().unwrap_or(1.);
        let share = (most / tris as f64).min(last * 0.5).max(last * 0.2);
        if share * (tris as f64) < 60. { break }
        out.push(share);
    }
    out
}

/// How much of the screen's height each of [`chain`]'s versions is for: the model's own as it is swapped in.
pub fn screens(n: usize) -> Vec<f64> {
    (1..=n).map(|k| (0.5f64.powi(k as i32) * 1e3).round() / 1e3).collect()
}

/// A body's collision as few convex pieces: cut in two where that saves most, until they lie close.
pub fn convex(m: &Mesh, most: usize) -> Vec<Mesh> {
    use manifold_rust::{linalg::Vec3, manifold::Manifold};
    let light = if m.faces() > 1500 { crate::solid::fewer(m, 1500, 0.).unwrap_or_else(|_| m.clone()) } else { m.clone() };
    let mut shop = crate::solid::Shop::default();
    // A trunk whose boughs were left out is open where they were.
    let body = shop.body(&light, false, "it").or_else(|_| whole(m, 0., 0., true).and_then(|w| crate::solid::fewer(&w, 1500, 0.)).and_then(|w| shop.body(&w, false, "it")));
    let Ok(body) = body else { return crate::hull::pieces(m) };
    let hull = |b: &Manifold| b.convex_hull().volume();
    let points = |b: &Manifold| -> Vec<V3> { let g = b.get_mesh_gl64(-1); g.vert_properties.chunks_exact(g.num_prop as usize).map(|p| [p[0] as f32, p[1] as f32, p[2] as f32]).collect() };
    let whole = hull(&body);
    let mut parts: Vec<(Manifold, f64)> = body.decompose().into_iter().map(|b| { let e = hull(&b) - b.volume(); (b, e) }).collect();
    // Copies of small parts add nothing a body would feel.
    parts.retain(|(b, _)| hull(b) > whole * 1e-4);
    parts.sort_by(|a, b| hull(&b.0).total_cmp(&hull(&a.0)));
    parts.truncate(most);
    while parts.len() < most {
        let Some(i) = (0..parts.len()).max_by(|a, b| parts[*a].1.total_cmp(&parts[*b].1)) else { break };
        if parts[i].1 < whole * 0.012 { break }
        let b = parts[i].0.clone();
        let bb = b.bounding_box();
        let (lo, hi) = ([bb.min.x, bb.min.y, bb.min.z], [bb.max.x, bb.max.y, bb.max.z]);
        let own = points(&b);
        let tries: Vec<(usize, f64)> = (0..3).flat_map(|k| {
            // Where its corners are, and evenly.
            let mut at: Vec<f64> = own.iter().map(|p| p[k] as f64).filter(|x| *x > lo[k] + (hi[k] - lo[k]) * 0.04 && *x < hi[k] - (hi[k] - lo[k]) * 0.04).collect();
            at.sort_by(f64::total_cmp);
            at.dedup_by(|a, b| (*a - *b).abs() < (hi[k] - lo[k]) * 0.05);
            let step = (at.len() / 9).max(1);
            at.into_iter().step_by(step).chain((1..6).map(move |i| lo[k] + (hi[k] - lo[k]) * i as f64 / 6.)).map(move |x| (k, x)).collect::<Vec<_>>()
        }).collect();
        let cut = |k: usize, x: f64| b.split_by_plane(Vec3::new(f64::from(k == 0), f64::from(k == 1), f64::from(k == 2)), x);
        let best = tries.par_iter().filter_map(|(k, x)| {
            let (p, q) = cut(*k, *x);
            if p.is_empty() || q.is_empty() { return None }
            Some((hull(&p) + hull(&q), *k, *x))
        }).min_by(|a, b| a.0.total_cmp(&b.0).then(a.1.cmp(&b.1)).then(a.2.total_cmp(&b.2)));
        let Some((_, k, x)) = best else { break };
        let (p, q) = cut(k, x);
        parts.remove(i);
        parts.extend([p, q].into_iter().map(|b| { let e = hull(&b) - b.volume(); (b, e) }));
    }
    let out: Vec<Mesh> = parts.iter().filter_map(|(b, _)| crate::hull::game_hull(&points(b))).map(|(c, t)| Mesh::from_triangles(c, &t)).collect();
    if out.is_empty() { crate::hull::pieces(m) } else { out }
}

/// A capsule, or a box, round a body as it stands: "capsule" goes along its longest way.
pub fn round(m: &Mesh, how: &str) -> Option<Mesh> {
    let (lo, hi) = m.bounds()?;
    let c: V3 = std::array::from_fn(|k| (lo[k] + hi[k]) / 2.);
    let h: V3 = std::array::from_fn(|k| ((hi[k] - lo[k]) / 2.).max(1e-4));
    if how == "box" {
        let pos: Vec<V3> = (0..8).map(|i| std::array::from_fn(|k| if i >> k & 1 == 1 { hi[k].max(c[k] + 1e-4) } else { lo[k].min(c[k] - 1e-4) })).collect();
        return Some(Mesh::from_faces(pos, &[&[0, 2, 3, 1], &[4, 5, 7, 6], &[0, 1, 5, 4], &[2, 6, 7, 3], &[0, 4, 6, 2], &[1, 3, 7, 5]]).triangulate());
    }
    let a = (0..3).max_by(|a, b| h[*a].total_cmp(&h[*b])).unwrap_or(2);
    let (b, d) = ((a + 1) % 3, (a + 2) % 3);
    // As thick as it is: every point's distance from the axis.
    let r = if how == "ball" { m.positions.iter().map(|p| len(sub(*p, c))).fold(0., f32::max) } else { m.positions.iter().map(|p| (p[b] - c[b]).hypot(p[d] - c[d])).fold(0., f32::max).min(h[b].max(h[d]) * 1.1) }.max(1e-4);
    let half = if how == "ball" { 0. } else { (h[a] - r).max(0.) };
    let pts: Vec<V3> = (0..12).flat_map(|i| { let x = std::f32::consts::TAU * i as f32 / 12.; (0..4).flat_map(move |j| { let y = std::f32::consts::FRAC_PI_2 * j as f32 / 3.; [-1f32, 1.].map(|s| { let mut p = c; p[a] += s * (half + r * y.sin()); p[b] += r * y.cos() * x.cos(); p[d] += r * y.cos() * x.sin(); p }) }) }).collect();
    crate::hull::game_hull(&pts).map(|(c, t)| Mesh::from_triangles(c, &t))
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn sparser_versions_get_fewer_and_stop() {
        for n in [100, 900, 12_000, 90_000, 2_000_000] {
            let c = chain(n);
            assert!(c.windows(2).all(|w| w[1] <= w[0] * 0.51) && c.iter().all(|s| *s > 0. && *s < 1.), "{n}: {c:?}");
            assert!(c.last().is_none_or(|s| s * n as f64 >= 60.));
        }
        assert!(chain(100).is_empty() && chain(90_000).len() == 4);
    }
}
