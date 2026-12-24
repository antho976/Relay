//! A body's skin as points and triangles fine enough to sculpt: split until no edge is longer than
//! asked, moved along its normals with no fold left in it, thinned again for the game.

use rayon::prelude::*;
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{add, cross, dot, len, lerp, mul, sub, unit, V3};
use relay_mesh::{Data, Domain, Mesh};
use std::sync::Arc;

/// What the names of the layers that hold marks begin with.
pub const MARK: &str = "mark:";

#[derive(Clone, Default)]
pub struct Net {
    pub p: Vec<V3>,
    pub tris: Vec<[u32; 3]>,
    pub marks: Vec<(String, Vec<f32>)>,
}

/// An edge a body is sharp and stands out at: its ends, and the faces beside it.
#[derive(Clone, Copy)]
pub struct Sharp {
    pub ends: [V3; 2],
    pub n: [V3; 2],
}

/// The first of those a thing was joined with.
fn root(o: &mut [u32], mut x: u32) -> u32 {
    while o[x as usize] != x {
        o[x as usize] = o[o[x as usize] as usize];
        x = o[x as usize];
    }
    x
}

/// Each edge once with its corners (three a triangle), both sides of it next to each other.
fn edges(tris: &[[u32; 3]]) -> Vec<(u64, u32)> {
    let mut all: Vec<(u64, u32)> = (0..tris.len() as u32 * 3).into_par_iter().map(|c| {
        let t = tris[c as usize / 3];
        let (a, b) = (t[c as usize % 3], t[(c as usize + 1) % 3]);
        (((a.min(b) as u64) << 32) | a.max(b) as u64, c)
    }).collect();
    all.par_sort_unstable();
    all
}

/// A triangle with a point on some of its edges (`u32::MAX`: none) cut into those it comes to.
fn halved(p: &[V3], t: [u32; 3], m: [u32; 3]) -> impl Iterator<Item = [u32; 3]> {
    const NONE: u32 = u32::MAX;
    let mut out: [[u32; 3]; 4] = [[NONE; 3]; 4];
    match m.iter().filter(|x| **x != NONE).count() {
        0 => out[0] = t,
        1 => {
            let k = m.iter().position(|x| *x != NONE).unwrap_or(0);
            let (a, b, c) = (t[k], t[(k + 1) % 3], t[(k + 2) % 3]);
            out[0] = [a, m[k], c];
            out[1] = [m[k], b, c];
        }
        2 => {
            // The corner both halved edges meet at, and the strip left, cut the short way.
            let k = (m.iter().position(|x| *x == NONE).unwrap_or(0) + 2) % 3;
            let (a, b, c) = (t[k], t[(k + 1) % 3], t[(k + 2) % 3]);
            let (ab, ca) = (m[k], m[(k + 2) % 3]);
            out[0] = [a, ab, ca];
            let d = |x: u32, y: u32| len(sub(p[x as usize], p[y as usize]));
            (out[1], out[2]) = if d(ab, c) <= d(b, ca) { ([ab, b, c], [ab, c, ca]) } else { ([ab, b, ca], [b, c, ca]) };
        }
        _ => out = [[t[0], m[0], m[2]], [m[0], t[1], m[1]], [m[2], m[1], t[2]], m],
    }
    out.into_iter().filter(|t| t[0] != NONE)
}

impl Net {
    pub fn of(m: &Mesh) -> Net {
        let t = m.weld(1e-6).triangulate();
        Net { p: t.positions.to_vec(), tris: t.corner_verts.as_chunks::<3>().0.to_vec(), marks: Net::of_marks(&t) }
    }

    /// A mesh of triangles as it is, without its marks.
    pub fn bare(m: &Mesh) -> Net {
        Net { p: m.positions.to_vec(), tris: m.corner_verts.as_chunks::<3>().0.to_vec(), marks: Vec::new() }
    }

    /// The marks on a mesh, by name.
    pub fn of_marks(m: &Mesh) -> Vec<(String, Vec<f32>)> {
        m.layers.iter().filter_map(|l| match (&l.data, l.domain) { (Data::F32(v), Domain::Point) => Some((l.name.strip_prefix(MARK)?.to_string(), v.to_vec())), _ => None }).collect()
    }

    /// Whether every edge has one face on either side, turned the same way.
    pub fn closed(&self) -> Result<(), V3> {
        let e = edges(&self.tris);
        let mut i = 0;
        while i < e.len() {
            let j = e[i..].iter().position(|x| x.0 != e[i].0).map_or(e.len(), |k| i + k);
            // As many one way as the other: two parts that share an edge are closed too.
            let start = |c: u32| self.tris[c as usize / 3][c as usize % 3];
            let one = e[i..j].iter().filter(|x| start(x.1) == start(e[i].1)).count();
            if one * 2 != j - i {
                return Err(self.p[(e[i].0 >> 32) as usize]);
            }
            i = j;
        }
        Ok(())
    }

    pub fn bounds(&self) -> (V3, V3) {
        self.p.iter().fold(([f32::MAX; 3], [f32::MIN; 3]), |(lo, hi), p| (std::array::from_fn(|k| lo[k].min(p[k])), std::array::from_fn(|k| hi[k].max(p[k]))))
    }

    fn raw(&self, t: &[u32; 3]) -> V3 {
        let [a, b, c] = t.map(|v| self.p[v as usize]);
        mul(cross(sub(b, a), sub(c, a)), 0.5)
    }

    pub fn area(&self) -> f32 {
        self.tris.par_iter().map(|t| len(self.raw(t)) as f64).sum::<f64>() as f32
    }

    pub fn volume(&self) -> f32 {
        let o = self.p.first().copied().unwrap_or_default();
        self.tris.par_iter().map(|t| (dot(self.raw(t), sub(self.p[t[0] as usize], o)) / 3.) as f64).sum::<f64>() as f32
    }

    /// The corners round each point: where they start, and which.
    pub fn round(&self) -> (Vec<u32>, Vec<u32>) {
        let mut start = vec![0u32; self.p.len() + 1];
        self.tris.iter().flatten().for_each(|v| start[*v as usize + 1] += 1);
        for i in 1..start.len() {
            start[i] += start[i - 1];
        }
        let mut at = start.clone();
        let mut out = vec![0u32; self.tris.len() * 3];
        for (c, v) in self.tris.iter().flatten().enumerate() {
            out[at[*v as usize] as usize] = c as u32;
            at[*v as usize] += 1;
        }
        (start, out)
    }

    /// Which way each point faces: every face round it by its angle there.
    pub fn normals(&self, (start, corners): &(Vec<u32>, Vec<u32>)) -> Vec<V3> {
        (0..self.p.len()).into_par_iter().with_min_len(1024).map(|v| {
            unit(corners[start[v] as usize..start[v + 1] as usize].iter().fold([0.; 3], |s, c| {
                let (t, k) = (self.tris[*c as usize / 3], *c as usize % 3);
                let [a, b, c] = [t[k], t[(k + 1) % 3], t[(k + 2) % 3]].map(|v| self.p[v as usize]);
                let (e, f) = (sub(b, a), sub(c, a));
                let n = cross(e, f);
                let l = len(n);
                if l < 1e-20 { s } else { add(s, mul(n, l.atan2(dot(e, f)) / l)) }
            }))
        }).collect()
    }

    /// Edges sharper than `degrees` that stand out.
    pub fn sharp(&self, degrees: f32) -> Vec<Sharp> {
        let least = degrees.to_radians().cos();
        let e = edges(&self.tris);
        e.par_windows(2).filter(|w| w[0].0 == w[1].0).filter_map(|w| {
            let [f, g] = [w[0].1, w[1].1].map(|c| unit(self.raw(&self.tris[c as usize / 3])));
            if dot(f, g) > least || f == [0.; 3] || g == [0.; 3] {
                return None;
            }
            // The other face falls away from this one.
            let far = self.p[self.tris[w[1].1 as usize / 3][(w[1].1 as usize + 2) % 3] as usize];
            let ends = [(w[0].0 >> 32) as usize, (w[0].0 & 0xffff_ffff) as usize].map(|v| self.p[v]);
            (dot(sub(far, ends[0]), f) < 0.).then_some(Sharp { ends, n: [f, g] })
        }).collect()
    }

    /// Two faces of one plane share the better of their two diagonals, so that long thin ones do not come to ever thinner.
    fn turned(&mut self) {
        for _ in 0..6 {
            let e = edges(&self.tris);
            let mut busy = vec![false; self.tris.len()];
            let mut any = false;
            for w in e.windows(2).filter(|w| w[0].0 == w[1].0) {
                let [c, d] = [w[0].1 as usize, w[1].1 as usize];
                let (f, g) = (c / 3, d / 3);
                if busy[f] || busy[g] {
                    continue;
                }
                let at = |c: usize, k: usize| self.tris[c / 3][(c + k) % 3];
                let [a, b, x, y] = [at(c % 3 + f * 3, 0), at(c % 3 + f * 3, 1), at(c % 3 + f * 3, 2), at(d % 3 + g * 3, 2)];
                if at(d, 0) != b || x == y {
                    continue;
                }
                let [pa, pb, px, py] = [a, b, x, y].map(|v| self.p[v as usize]);
                // The angles across from the edge: together over half a turn, the other way is better.
                let turn = |o: V3| { let (u, v) = (sub(pa, o), sub(pb, o)); len(cross(u, v)).atan2(dot(u, v)) };
                if turn(px) + turn(py) < std::f32::consts::PI + 0.02 || dot(unit(self.raw(&self.tris[f])), unit(self.raw(&self.tris[g]))) < 0.999_95 {
                    continue;
                }
                let (n, m) = ([a, y, x], [y, b, x]);
                let was = self.raw(&self.tris[f]);
                if dot(self.raw(&n), was) <= 0. || dot(self.raw(&m), was) <= 0. {
                    continue;
                }
                (self.tris[f], self.tris[g]) = (n, m);
                (busy[f], busy[g], any) = (true, true, true);
            }
            if !any {
                return;
            }
        }
    }

    /// Every edge longer than `edge` halved, again and again, until none is.
    pub fn split(&mut self, edge: f32) {
        loop {
            let e = edges(&self.tris);
            let mut mid = vec![u32::MAX; self.tris.len() * 3];
            let mut i = 0;
            let had = self.p.len();
            let old = self.p.clone();
            let longest = |t: &[u32; 3]| (0..3).map(|k| len(sub(old[t[k] as usize], old[t[(k + 1) % 3] as usize]))).fold(0., f32::max);
            // Lines within a flat side are cut after the lines round it: a long side's diagonal halved
            // again and again would come to a crowd of faces ever thinner.
            let first = self.tris.len() < 250_000;
            let mut later = vec![false; if first { self.tris.len() * 3 } else { 0 }];
            let mut rim = vec![false; later.len() / 3];
            if first {
                let ways: Vec<V3> = self.tris.iter().map(|t| unit(self.raw(t))).collect();
                for g in e.chunk_by(|a, b| a.0 == b.0) {
                    let long = len(sub(old[(g[0].0 >> 32) as usize], old[(g[0].0 & 0xffff_ffff) as usize]));
                    let flat = matches!(g, [a, b] if dot(ways[a.1 as usize / 3], ways[b.1 as usize / 3]) > 0.999_95);
                    for x in g {
                        later[x.1 as usize] = flat;
                        rim[x.1 as usize / 3] |= !flat && long > edge && long > 0.5 * longest(&self.tris[x.1 as usize / 3]);
                    }
                }
            }
            while i < e.len() {
                let (a, b) = ((e[i].0 >> 32) as usize, (e[i].0 & 0xffff_ffff) as usize);
                let key = e[i].0;
                let long = len(sub(self.p[a], self.p[b]));
                // A long thin face is cut across before it is cut along, or it would come to a crowd of thin ones.
                let far = long > edge && e[i..].iter().take_while(|x| x.0 == key).any(|x| long > 0.8 * longest(&self.tris[x.1 as usize / 3]) || first && !later[x.1 as usize] && rim[x.1 as usize / 3])
                    && !e[i..].iter().take_while(|x| x.0 == key).any(|x| first && later[x.1 as usize] && rim[x.1 as usize / 3]);
                let new = self.p.len() as u32;
                if far {
                    self.p.push(lerp(self.p[a], self.p[b], 0.5));
                    self.marks.iter_mut().for_each(|m| m.1.push((m.1[a] + m.1[b]) / 2.));
                }
                while i < e.len() && e[i].0 == key {
                    if far { mid[e[i].1 as usize] = new }
                    i += 1;
                }
            }
            if self.p.len() == had {
                return;
            }
            let p = &self.p;
            self.tris = self.tris.par_iter().enumerate().flat_map_iter(|(f, t)| halved(p, *t, [mid[f * 3], mid[f * 3 + 1], mid[f * 3 + 2]])).collect();
            if self.tris.len() < 250_000 {
                self.turned();
            }
        }
    }

    pub fn mark(&self, name: &str) -> Option<&Vec<f32>> {
        self.marks.iter().find(|m| m.0 == name).map(|m| &m.1)
    }

    /// Writes a mark: the larger of it and what was there, or in place of that.
    pub fn write(&mut self, name: &str, v: Vec<f32>, over: bool) {
        match self.marks.iter_mut().find(|m| m.0 == name) {
            Some(m) if over => m.1 = v,
            Some(m) => m.1.iter_mut().zip(v).for_each(|(a, b)| *a = a.max(b)),
            None => self.marks.push((name.to_string(), v)),
        }
    }

    /// `h` kept from going through the other side of a thin wall.
    pub fn held(&self, normals: &[V3], h: &mut [f32]) {
        let deepest = -h.par_iter().copied().reduce(|| 0., f32::min);
        // Twice its room over its skin: how thick a body's walls are.
        if deepest > 0.3 * (2. * self.volume() / self.area().max(1e-12)) {
            let tree = Bvh::new(self.tris.par_iter().map(|t| t.map(|v| self.p[v as usize])).collect()).wide();
            h.par_iter_mut().enumerate().filter(|(_, h)| **h < -0.1 * deepest).for_each(|(v, h)| {
                let way = mul(normals[v], -1.);
                if let Some(hit) = tree.ray(add(self.p[v], mul(way, deepest * 1e-3 + 1e-6)), way, -*h * 2.6) {
                    *h = h.max(-0.4 * hit.t);
                }
            });
        }
    }

    /// Whether moving points by `h` makes a slope steeper than points moved each by itself can follow.
    pub fn steep(&self, h: &[f32]) -> bool {
        let n = self.tris.par_iter().filter(|t| (0..3).any(|k| { let (a, b) = (t[k] as usize, t[(k + 1) % 3] as usize); (h[a] - h[b]).abs() > 0.8 * len(sub(self.p[a], self.p[b])) })).count();
        n * 400 > self.tris.len()
    }

    /// Moves every point by `h` along the way it faces, never through the other side of a thin wall;
    /// where that would turn a face over the points about it go as far as their neighbours do.
    pub fn push(&mut self, normals: &[V3], round: &(Vec<u32>, Vec<u32>), mut h: Vec<f32>) {
        self.held(normals, &mut h);
        let (start, corners) = round;
        let near = |v: usize| corners[start[v] as usize..start[v + 1] as usize].iter().flat_map(|c| { let (t, k) = (self.tris[*c as usize / 3], *c as usize % 3); [t[(k + 1) % 3], t[(k + 2) % 3]] });
        let moved = |v: u32, h: &[f32]| add(self.p[v as usize], mul(normals[v as usize], h[v as usize]));
        for turn in 0..12 {
            let bad: Vec<u32> = self.tris.par_iter().filter(|t| {
                let [a, b, c] = t.map(|v| moved(v, &h));
                let n = cross(sub(b, a), sub(c, a));
                let was = self.raw(t);
                dot(n, was) < 0.05 * len(n) * len(was)
            }).flat_map_iter(|t| t.iter().copied()).collect();
            if bad.is_empty() {
                break;
            }
            let mut bad = bad;
            bad.par_sort_unstable();
            bad.dedup();
            let eased: Vec<f32> = bad.par_iter().map(|v| {
                let (n, s) = near(*v as usize).fold((0., 0.), |a, w| (a.0 + 1., a.1 + h[w as usize]));
                // At last not at all.
                if turn > 8 { h[*v as usize] * 0.3 } else { s / f32::max(n, 1.) }
            }).collect();
            bad.iter().zip(eased).for_each(|(v, x)| h[*v as usize] = x);
        }
        let to: Vec<V3> = (0..self.p.len() as u32).into_par_iter().map(|v| moved(v, &h)).collect();
        self.p = to;
    }

    /// Smoother where a mark says so.
    pub fn soften(&mut self, mark: &str, times: usize) {
        let Some(much) = self.mark(mark).cloned() else { return };
        let mut soft = Net { p: self.p.clone(), tris: self.tris.clone(), marks: Vec::new() };
        soft.eased(times);
        self.p.par_iter_mut().zip(&soft.p).zip(&much).for_each(|((p, q), m)| *p = lerp(*p, *q, *m));
    }

    /// Its small lumps gone, its large shape and size as they were: what an outline is drawn by.
    pub fn eased(&mut self, times: usize) {
        let (start, corners) = self.round();
        let was = self.p.clone();
        // Never farther than two of its own steps: a thin tip would draw in.
        let step = (self.area() / self.tris.len().max(1) as f32).sqrt() * 2.8;
        for _ in 0..times {
            for by in [0.6f32, -0.62] {
                self.p = (0..self.p.len()).into_par_iter().with_min_len(1024).map(|v| {
                    let (mut s, mut n) = ([0f32; 3], 0f32);
                    for c in &corners[start[v] as usize..start[v + 1] as usize] {
                        let t = self.tris[*c as usize / 3];
                        s = add(s, self.p[t[(*c as usize + 1) % 3] as usize]);
                        n += 1.;
                    }
                    lerp(self.p[v], mul(s, 1. / n.max(1.)), by)
                }).collect();
            }
        }
        self.p.par_iter_mut().zip(&was).for_each(|(p, w)| {
            let d = sub(*p, *w);
            let l = len(d);
            if l > step { *p = add(*w, mul(d, step / l)) }
        });
    }

    /// How many pieces it is that do not touch.
    pub fn pieces(&self) -> usize {
        let mut own: Vec<u32> = (0..self.p.len() as u32).collect();
        let mut n = 0;
        for t in &self.tris {
            for k in 1..3 {
                let (a, b) = (root(&mut own, t[0]), root(&mut own, t[k]));
                own[a.max(b) as usize] = a.min(b);
            }
        }
        let mut seen = vec![false; self.p.len()];
        for t in &self.tris {
            let r = root(&mut own, t[0]) as usize;
            n += usize::from(!seen[r]);
            seen[r] = true;
        }
        n
    }

    /// Bits smaller than a few triangles that hang on nothing go.
    pub fn drop_crumbs(&mut self, least: usize) {
        let mut own: Vec<u32> = (0..self.p.len() as u32).collect();
        for t in &self.tris {
            for k in 1..3 {
                let (a, b) = (root(&mut own, t[0]), root(&mut own, t[k]));
                own[a.max(b) as usize] = a.min(b);
            }
        }
        let mut count = vec![0usize; self.p.len()];
        let of: Vec<u32> = self.tris.iter().map(|t| { let r = root(&mut own, t[0]); count[r as usize] += 1; r }).collect();
        if !of.iter().any(|r| count[*r as usize] < least) {
            return;
        }
        let mut keep = of.iter().map(|r| count[*r as usize] >= least);
        self.tris.retain(|_| keep.next().unwrap_or(true));
        self.compact();
    }

    /// Bodies that face inward go when they have no more than so large a share of the faces: hollows shut up in it, or a fold thinning pinched off.
    pub fn drop_hollows(&mut self, share: f32) {
        let mut own: Vec<u32> = (0..self.p.len() as u32).collect();
        for t in &self.tris {
            for k in 1..3 {
                let (a, b) = (root(&mut own, t[0]), root(&mut own, t[k]));
                own[a.max(b) as usize] = a.min(b);
            }
        }
        let mut held = vec![(0usize, 0f64); self.p.len()];
        let from = self.p.first().copied().unwrap_or_default();
        let of: Vec<u32> = self.tris.iter().map(|t| {
            let r = root(&mut own, t[0]);
            let [a, b, c] = t.map(|v| sub(self.p[v as usize], from));
            let h = &mut held[r as usize];
            *h = (h.0 + 1, h.1 + dot(a, cross(b, c)) as f64);
            r
        }).collect();
        let most = (self.tris.len() as f32 * share) as usize;
        let goes = |r: u32| { let (n, v) = held[r as usize]; v < 0. && n <= most };
        if !of.iter().any(|r| goes(*r)) {
            return;
        }
        let mut keep = of.iter().map(|r| !goes(*r));
        self.tris.retain(|_| keep.next().unwrap_or(true));
        self.compact();
    }

    /// Two faces back to back on the same three points are nothing: what thinning folds up goes.
    fn unfold(&mut self) {
        loop {
            let key = |t: &[u32; 3]| { let mut k = *t; k.sort_unstable(); k };
            let mut all: Vec<([u32; 3], u32)> = self.tris.iter().enumerate().map(|(i, t)| (key(t), i as u32)).collect();
            all.par_sort_unstable();
            let mut gone = vec![false; self.tris.len()];
            for w in all.chunk_by(|a, b| a.0 == b.0).filter(|w| w.len() > 1) {
                // Two that face each other are nothing; two that face one way are each a sheet's own, and without them the sheets behind would meet turned over.
                let ahead = |t: [u32; 3]| { let k = key(&t); (0..3).any(|r| [t[r], t[(r + 1) % 3], t[(r + 2) % 3]] == k) };
                let (a, b): (Vec<u32>, Vec<u32>) = w.iter().map(|x| x.1).partition(|i| ahead(self.tris[*i as usize]));
                a.iter().zip(&b).for_each(|(a, b)| (gone[*a as usize], gone[*b as usize]) = (true, true));
            }
            if !gone.contains(&true) {
                return;
            }
            let mut g = gone.into_iter();
            self.tris.retain(|_| !g.next().unwrap_or(false));
        }
    }

    /// Where two sheets of the skin came to share an edge or a point, each gets its own, `by` apart.
    /// Whether there was any.
    fn part(&mut self, by: f32) -> bool {
        let had = self.p.len();
        let mut mids: Vec<[u32; 2]> = Vec::new();
        let e = edges(&self.tris);
        let mut own: Vec<u32> = (0..self.tris.len() as u32 * 3).collect();
        let next = |c: u32| c / 3 * 3 + (c + 1) % 3;
        let vert = |c: u32| self.tris[c as usize / 3][c as usize % 3];
        let at = |c: u32| self.p[vert(c) as usize];
        let mut join = |c: u32, d: u32| {
            for (a, b) in [(c, next(d)), (next(c), d)] {
                let (a, b) = (root(&mut own, a), root(&mut own, b));
                own[a.max(b) as usize] = a.min(b);
            }
        };
        for g in e.chunk_by(|a, b| a.0 == b.0) {
            if let [a, b] = g {
                join(a.1, b.1);
                continue;
            }
            let way = vert(g[0].1);
            let (up, down): (Vec<u32>, Vec<u32>) = g.iter().map(|x| x.1).partition(|c| vert(*c) == way);
            let mut left = down;
            for c in up {
                // The body between two faces: from one, round through the inside, to the first that comes back.
                let along = unit(sub(at(next(c)), at(c)));
                let out = |c: u32| { let d = sub(at(next(next(c))), at(c)); unit(sub(d, mul(along, dot(d, along)))) };
                let (x, y) = (out(c), mul(cross(along, out(c)), -1.));
                let turn = |d: u32| { let w = out(d); let a = dot(w, y).atan2(dot(w, x)); if a <= 0. { a + std::f32::consts::TAU } else { a } };
                let Some(k) = (0..left.len()).min_by(|a, b| turn(left[*a]).total_cmp(&turn(left[*b]))) else { break };
                let d = left.swap_remove(k);
                join(c, d);
                // Two faces that meet here and nowhere else need no more than a point of their own on the edge.
                if !left.is_empty() {
                    mids.push([c, d]);
                }
            }
        }
        let fans: Vec<u32> = (0..own.len() as u32).map(|c| root(&mut own, c)).collect();
        let mut first = vec![u32::MAX; self.p.len()];
        let mut to = std::collections::HashMap::new();
        for (c, f) in fans.iter().enumerate() {
            let v = self.tris[c / 3][c % 3] as usize;
            if first[v] == u32::MAX {
                first[v] = *f;
            } else if first[v] != *f {
                to.entry((v as u32, *f)).or_insert_with(Vec::new).push(c as u32);
            }
        }
        let mut to: Vec<_> = to.into_iter().collect();
        to.sort_unstable();
        for ((v, _), corners) in to {
            let way = unit(corners.iter().fold([0.; 3], |s, c| add(s, unit(self.raw(&self.tris[*c as usize / 3])))));
            let new = self.p.len() as u32;
            self.p.push(sub(self.p[v as usize], mul(way, by)));
            self.marks.iter_mut().for_each(|m| { let x = m.1[v as usize]; m.1.push(x) });
            corners.iter().for_each(|c| self.tris[*c as usize / 3][*c as usize % 3] = new);
        }
        if !mids.is_empty() {
            let mut mid = vec![[u32::MAX; 3]; self.tris.len()];
            for pair in mids {
                let [a, b] = [pair[0], next(pair[0])].map(|c| self.tris[c as usize / 3][c as usize % 3] as usize);
                let way = unit(pair.iter().fold([0.; 3], |s, c| add(s, unit(self.raw(&self.tris[*c as usize / 3])))));
                let new = self.p.len() as u32;
                self.p.push(sub(lerp(self.p[a], self.p[b], 0.5), mul(way, by)));
                self.marks.iter_mut().for_each(|m| { let x = (m.1[a] + m.1[b]) / 2.; m.1.push(x) });
                pair.iter().for_each(|c| mid[*c as usize / 3][*c as usize % 3] = new);
            }
            let p = &self.p;
            self.tris = self.tris.iter().zip(mid).flat_map(|(t, m)| halved(p, *t, m)).collect();
        }
        self.p.len() > had
    }

    /// Faces that still lie folded on their neighbours are eased flat.
    fn unknot(&mut self) {
        let round = self.round();
        for _ in 0..8 {
            let ways = self.normals(&round);
            let mut bad: Vec<u32> = self.tris.iter().filter(|t| { let n = unit(self.raw(t)); t.iter().any(|v| dot(n, ways[*v as usize]) < 0.12) }).flatten().copied().collect();
            bad.sort_unstable();
            bad.dedup();
            if bad.is_empty() {
                return;
            }
            let to: Vec<V3> = bad.iter().map(|v| {
                let near: Vec<V3> = round.1[round.0[*v as usize] as usize..round.0[*v as usize + 1] as usize].iter().map(|c| self.p[self.tris[*c as usize / 3][(*c as usize + 1) % 3] as usize]).collect();
                lerp(self.p[*v as usize], mul(near.iter().fold([0.; 3], |s, p| add(s, *p)), 1. / near.len().max(1) as f32), 0.6)
            }).collect();
            bad.iter().zip(to).for_each(|(v, p)| self.p[*v as usize] = p);
        }
    }

    fn compact(&mut self) {
        let mut to = vec![u32::MAX; self.p.len()];
        let mut from = Vec::new();
        for v in self.tris.iter_mut().flatten() {
            if to[*v as usize] == u32::MAX {
                to[*v as usize] = from.len() as u32;
                from.push(*v);
            }
            *v = to[*v as usize];
        }
        self.p = from.iter().map(|v| self.p[*v as usize]).collect();
        self.marks.iter_mut().for_each(|m| m.1 = from.iter().map(|v| m.1[*v as usize]).collect());
    }

    /// As a mesh with its marks, and no other layer: UVs and wear come to it once it is thinned.
    pub fn mesh(self) -> Mesh {
        let mut m = Mesh::from_triangles(self.p, &self.tris);
        for (name, v) in self.marks {
            m.set_layer(&format!("{MARK}{name}"), Domain::Point, Data::F32(Arc::new(v)));
        }
        m
    }
}

/// Whether anything was sculpted or marked on a mesh.
pub fn marked(m: &Mesh) -> bool {
    m.layers.iter().any(|l| l.name.starts_with(MARK) && l.name != crate::model::WIND)
}

/// Gives `to` the marks of the nearest places of `from`; none farther off than `near`, a share of its size.
pub fn carry(from: &[&Mesh], to: &mut Mesh, near: f32) {
    let mut names: Vec<&str> = Vec::new();
    from.iter().flat_map(|m| &m.layers).filter(|l| l.name.starts_with(MARK)).for_each(|l| if !names.contains(&l.name.as_str()) { names.push(&l.name) });
    if names.is_empty() {
        return;
    }
    let names: Vec<String> = names.into_iter().map(str::to_string).collect();
    let whole = crate::build::join(from).triangulate();
    let tree = Bvh::of(&whole);
    let (lo, hi) = tree.bounds();
    let near = len(sub(hi, lo)) * near;
    let on: Vec<Option<([u32; 3], V3)>> = to.positions.par_iter().map(|p| tree.nearest(*p, near).map(|(_, q, t)| {
        let f = t as usize * 3;
        let v = [whole.corner_verts[f], whole.corner_verts[f + 1], whole.corner_verts[f + 2]];
        (v, shares(q, v.map(|v| whole.positions[v as usize])))
    })).collect();
    for name in names {
        let v = whole.f32s(&name).unwrap_or_default();
        let got = on.iter().map(|o| o.map_or(0., |(t, s)| (0..3).map(|k| v[t[k] as usize] * s[k]).sum::<f32>())).collect();
        to.set_layer(&name, Domain::Point, Data::F32(Arc::new(got)));
    }
}

/// How much of a place on a triangle each corner has.
pub fn shares(p: V3, [a, b, c]: [V3; 3]) -> V3 {
    let n = cross(sub(b, a), sub(c, a));
    let l = dot(n, n);
    if l < 1e-30 {
        return [1., 0., 0.];
    }
    let v = (dot(cross(sub(p, a), sub(c, a)), n) / l).clamp(0., 1.);
    let w = (dot(cross(sub(b, a), sub(p, a)), n) / l).clamp(0., 1.);
    [(1. - v - w).max(0.), v, w]
}

/// How many triangles keep a sculpted body's large shape within `off` metres, within twice that, four
/// times, and so on.
pub fn needs(m: &Mesh, off: f32) -> [usize; 6] {
    let mut soft = Net::bare(m);
    soft.eased(5);
    let mut kept = m.corner_verts.to_vec();
    std::array::from_fn(|k| {
        kept = meshopt::simplify_decoder(&kept[..], &soft.p[..], 60, off * (1 << k) as f32, meshopt::SimplifyOptions::ErrorAbsolute, None);
        kept.len() / 3
    })
}

/// A sculpted body for the game: as few triangles as keep its shape within a hair of its size, and no
/// more than `most`. Points stay points it had.
pub fn thin(m: &Mesh, most: usize, exact: bool) -> Mesh {
    let two = |n: &str| m.f32s(n).is_some_and(|v| v.iter().any(|x| *x != v[0]));
    if two("inner") {
        // Two materials meet on it: the line between them is kept.
        let mut o = crate::solid::fewer(m, most, 0.).unwrap_or_else(|_| m.clone());
        let f = o.faces();
        o.set_layer("soft", Domain::Face, Data::F32(Arc::new(vec![1.; f])));
        return o;
    }
    let (lo, hi) = m.bounds().unwrap_or_default();
    let size = len(sub(hi, lo));
    // By its large shape: pits and grain are the normal map's, and would only fold the few faces there are.
    let mut soft = Net::bare(m);
    soft.eased(5);
    let run = |index: &[u32], tris: usize, error: f32, opts| meshopt::simplify_decoder(index, &soft.p[..], (tris * 3).min(index.len()), error, opts, None);
    let by = meshopt::SimplifyOptions::ErrorAbsolute;
    // How few keep within a hair of it; then so many and a few more, but spread evenly: long thin
    // ones lie badly in a picture. A game wants no more than `most` however rough it is.
    let few = if exact { most } else { (run(&m.corner_verts, (most / 12).max(200), size * 2.5e-4, by).len() / 3 * 5 / 4).min(most) };
    // Evenly down to some more than that, and the rest where they are missed least: a hole's rim and a thin
    // edge are small, and even ones alone would cut them to a few corners.
    let mut kept = run(&m.corner_verts, few * 5 / 2, f32::MAX, by | meshopt::SimplifyOptions::Regularize);
    kept = run(&kept, few, f32::MAX, by);
    let mut n = Net { p: soft.p.clone(), tris: kept.as_chunks::<3>().0.to_vec(), marks: Net::of_marks(m) };
    n.unfold();
    let mut turns = 0;
    // A corner's UV is that of any corner its point had: carried as if it were two marks.
    for k in 0..2 {
        let mut one = vec![0f32; m.vertices()];
        m.corner_verts.iter().zip(m.v2s("uv").unwrap_or_default()).for_each(|(v, u)| one[*v as usize] = u[k]);
        n.marks.push((String::new(), one));
    }
    // Parting one place may bring another beside it to light.
    while n.part((size * 4e-5).max(4e-6)) && turns < 4 {
        turns += 1;
    }
    n.compact();
    n.drop_crumbs(40);
    n.drop_hollows(0.01);
    n.unknot();
    let (v, u) = (n.marks.pop().unwrap_or_default().1, n.marks.pop().unwrap_or_default().1);
    let uv: Vec<[f32; 2]> = n.tris.iter().flatten().map(|i| [u[*i as usize], v[*i as usize]]).collect();
    let inner = m.f32s("inner").and_then(|v| v.first()).copied().unwrap_or(0.);
    let mut o = n.mesh();
    o.set_layer("uv", Domain::Corner, Data::V2(Arc::new(uv)));
    let f = o.faces();
    o.set_layer("inner", Domain::Face, Data::F32(Arc::new(vec![inner; f])));
    let worn = o.f32s("mark:edge").map_or_else(|| vec![0.; f], |e| o.corner_verts.as_chunks::<3>().0.iter().map(|t| t.iter().map(|v| e[*v as usize]).sum::<f32>() / 3.).collect());
    o.set_layer("wear", Domain::Face, Data::F32(Arc::new(worn)));
    // Its own ways are in its normal map: shaded all smooth, or the picture is cut at every knick.
    o.set_layer("soft", Domain::Face, Data::F32(Arc::new(vec![1.; f])));
    o
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn two_sheets_over_the_same_floor_keep_one_each() {
        // Two peaks that came to stand on the same three points, and a flat pair beside them that is nothing.
        let peak = |t: u32| [[0, 2, 1], [0, 1, t], [1, 2, t], [2, 0, t]];
        let mut n = Net { p: vec![[0., 0., 0.], [1., 0., 0.], [0., 1., 0.], [0.2, 0.2, 1.], [0.3, 0.3, 0.5]], tris: peak(3).into_iter().chain(peak(4)).chain([[0, 1, 3], [1, 0, 3]]).collect(), marks: Vec::new() };
        n.unfold();
        assert_eq!(n.tris.len(), 8);
        while n.part(1e-3) {}
        n.compact();
        let m = n.mesh().report();
        assert!(m.flipped_edges == 0 && m.open_edges == 0 && m.shells == 2, "{m:?}");
    }
}
