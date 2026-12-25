//! Cloth that went through itself, taken apart again. Layers pressed hard into each other slip through at an edge, and from
//! then on each is held on the wrong side of the other. What tells nothing of sides is the line along which they cut each
//! other: whatever makes that line shorter takes them apart, until there is none (Volino and Magnenat-Thalmann, "Resolving
//! surface collisions through intersection contour minimization").

use super::*;
use rayon::prelude::*;

/// An edge that goes through a triangle: its ends and how far along it, and the triangle's points and the share of each.
struct Cut2 { edge: [u32; 2], s: f64, tri: [u32; 3], g: [f64; 3], way: V }

struct Edges(Vec<([u32; 2], [u32; 2])>);

impl Edges {
    /// Each edge with the points across from it, the same twice at a border.
    fn of(tris: &[[u32; 3]]) -> Edges {
        let mut at: HashMap<[u32; 2], usize> = HashMap::with_capacity(tris.len() * 2);
        let mut out: Vec<([u32; 2], [u32; 2])> = Vec::with_capacity(tris.len() * 2);
        for t in tris { for k in 0..3 {
            let (a, b, c) = (t[k], t[(k + 1) % 3], t[(k + 2) % 3]);
            match at.get(&[a.min(b), a.max(b)]) {
                Some(i) => out[*i].1[1] = c,
                None => { at.insert([a.min(b), a.max(b)], out.len()); out.push(([a, b], [c, c])) }
            }
        } }
        Edges(out)
    }

    fn cuts(&self, x: &[V], tris: &[[u32; 3]]) -> Vec<Cut2> {
        let tree = relay_mesh::bvh::Bvh::new(tris.iter().map(|t| t.map(|v| narrow(x[v as usize]))).collect());
        self.0.par_iter().with_min_len(256).flat_map_iter(|(e, across)| {
            let (p, q) = (x[e[0] as usize], x[e[1] as usize]);
            let d = sub(q, p);
            let mut out: Vec<Cut2> = Vec::new();
            // From the middle both ways, so the triangles at the edge's ends are met last if at all.
            for (from, to) in [(0.02, 0.98), (0.98, 0.02)] {
                let Some(h) = tree.segment_hits(narrow(add(p, mul(d, from))), narrow(add(p, mul(d, to)))) else { continue };
                let t = tris[h.tri as usize];
                if t.contains(&e[0]) || t.contains(&e[1]) || out.iter().any(|c| c.tri == t) { continue }
                let s = from + (to - from) * h.t as f64;
                let [a, b, c] = t.map(|v| x[v as usize]);
                let at = add(p, mul(d, s));
                let (n, along) = (unit(cross(sub(b, a), sub(c, a))), unit(d));
                let through = dot(along, n);
                let through = if through.abs() < 0.2 { 0.2f64.copysign(through) } else { through };
                let mut way = [0.; 3];
                for (k, o) in across.iter().enumerate() {
                    if k == 1 && across[1] == across[0] { continue }
                    let own = cross(d, sub(x[*o as usize], p));
                    let line = cross(n, own);
                    if len(line) < 1e-14 { continue }
                    let line = unit(line);
                    let line = if dot(line, sub(x[*o as usize], at)) < 0. { mul(line, -1.) } else { line };
                    way = add(way, sub(line, mul(n, 2. * dot(along, line) / through)));
                }
                let g = weights(at, a, b, c);
                // Of a triangle drawn out to a line there is no telling.
                if len(way) > 1e-6 && g.iter().chain(&way).all(|x| x.is_finite()) { out.push(Cut2 { edge: *e, s, tri: t, g, way }) }
            }
            out
        }).collect()
    }
}

/// How much of a sheet cuts another part of it, or is cut by one: square metres.
pub fn through(at: &[[f32; 3]], tris: &[[u32; 3]]) -> f32 {
    use relay_mesh::math as m;
    tris.iter().zip(crossed(at, tris)).filter(|x| x.1).map(|(t, _)| { let [a, b, c] = t.map(|v| at[v as usize]); m::len(m::cross(m::sub(b, a), m::sub(c, a))) / 2. }).sum()
}

/// Which faces of a sheet cut another part of it, or are cut by one.
pub fn crossed(at: &[[f32; 3]], tris: &[[u32; 3]]) -> Vec<bool> {
    let x: Vec<V> = at.iter().map(|p| wide(*p)).collect();
    let cuts = Edges::of(tris).cuts(&x, tris);
    let sides: std::collections::HashSet<[u32; 2]> = cuts.iter().map(|c| [c.edge[0].min(c.edge[1]), c.edge[0].max(c.edge[1])]).collect();
    let cut: std::collections::HashSet<[u32; 3]> = cuts.iter().map(|c| c.tri).collect();
    tris.iter().map(|t| cut.contains(t) || (0..3).any(|k| { let (a, b) = (t[k], t[(k + 1) % 3]); sides.contains(&[a.min(b), a.max(b)]) })).collect()
}

/// Cloth kept off itself as it moves: each part of it on the side of the others it is on, and what went through taken apart again.
pub struct Kept {
    tris: Vec<[u32; 3]>,
    edges: Edges,
    layers: Layers,
    /// What is through: no side of it is known.
    lost: Vec<bool>,
    step: f64,
    /// Whether any of it came near another since it was last looked through.
    met: bool,
}

impl Kept {
    pub fn new(x: &[V], tris: Vec<[u32; 3]>, apart: f64, step: f64) -> Kept {
        Kept { edges: Edges::of(&tris), layers: Layers::new(x, &tris, apart, step), tris, lost: vec![false; x.len()], step, met: true }
    }

    /// Holds what came too near off again. Whether anything did.
    pub fn hold(&mut self, x: &mut [V]) -> bool {
        let near = self.layers.part(x, &self.tris, &self.lost) > 0;
        self.met |= near;
        near
    }

    /// A few turns of what makes the lines along which it cuts itself shorter. Whether there were any.
    pub fn part(&mut self, x: &mut [V], turns: usize) -> bool {
        if !std::mem::take(&mut self.met) { return false }
        let mut any = false;
        for _ in 0..turns {
            let cuts = self.edges.cuts(x, &self.tris);
            let had = self.lost.contains(&true);
            if cuts.is_empty() && !had { break }
            any = true;
            (self.met, self.lost) = (!cuts.is_empty(), vec![false; x.len()]);
            shorter(&cuts, x, self.step * 0.2, &[], &mut self.lost);
            self.layers.anew(x, &self.tris);
            if cuts.is_empty() { break }
        }
        any
    }
}

/// Each end of what cuts moved the way that makes the cut shorter, no further than about `far`; `held` stay, when it says so.
fn shorter(cuts: &[Cut2], x: &mut [V], far: f64, held: &[bool], loose: &mut [bool]) {
    let (mut by, mut of) = (vec![[0f64; 3]; x.len()], vec![0f64; x.len()]);
    for c in cuts {
        let l = len(c.way);
        let d = mul(c.way, far / (l * l + 0.25).sqrt() * 0.5);
        let mut go = |v: u32, d: V, k: f64| { let v = v as usize; by[v] = add(by[v], mul(d, k)); of[v] += k; loose[v] = true };
        go(c.edge[0], d, 1. - c.s);
        go(c.edge[1], d, c.s);
        for k in 0..3 { go(c.tri[k], mul(d, -1.), c.g[k]) }
    }
    // What many of them ask of one point is the mean of it.
    for v in 0..x.len() { if of[v] > 0. && !held.get(v).is_some_and(|h| *h) { x[v] = add(x[v], mul(by[v], 1. / of[v].max(0.35))) } }
}

/// Takes a cloth apart where it goes through itself, clear of its `walls`, its threads as long as they are. How many places
/// are left; as it was when none of it helped.
pub fn untangle(b: &mut Body, r: &Rules, was: usize) -> usize {
    let edges = Edges::of(&b.tris);
    let w: Vec<f64> = b.held.iter().zip(&b.mass).map(|(h, m)| if *h { 0. } else { 1. / m }).collect();
    let apart = if r.apart > 0. { r.apart } else { r.gap };
    let mut best = (was, b.at.clone());
    let mut since = 0;
    let mut round = b.at.clone();
    for turn in 0..160 {
        let cuts = edges.cuts(&b.at, &b.tris);
        if cuts.len() < best.0 { best = (cuts.len(), b.at.clone()); since = 0 } else { since += 1 }
        if cuts.is_empty() || since > 40 { break }
        // Each as far as a few of its turns take it.
        let mut loose = b.held.clone();
        round.clone_from(&b.at);
        shorter(&cuts, &mut b.at, b.step * 0.35, &b.held, &mut loose);
        // The threads take the rest of it along.
        for _ in 0..6 {
            for t in &b.ties {
                let [p, q] = t.v.map(|v| v as usize);
                let (s, d) = (w[p] + w[q], sub(b.at[p], b.at[q]));
                let l = len(d);
                if s == 0. || l < 1e-12 { continue }
                let by = mul(d, (t.rest - l) / (s * l) * 0.9);
                b.at[p] = add(b.at[p], mul(by, w[p]));
                b.at[q] = sub(b.at[q], mul(by, w[q]));
            }
        }
        // What is well apart stays so; by a cut nothing yet knows its side.
        if turn % 2 == 0 { Layers::new(&round, &b.tris, apart * 0.7, b.step).part(&mut b.at, &b.tris, &loose); }
        b.at.par_iter_mut().zip(&b.held).with_min_len(1024).filter(|(_, h)| !**h).for_each(|(p, _)| {
            for wall in r.walls { if let Some((d, _, n)) = wall.look(*p, 0.03).filter(|l| l.0 < r.gap) { *p = add(*p, mul(n, r.gap - d)) } }
            if let Some(z) = r.floor { p[2] = p[2].max(z + r.gap) }
        });
    }
    b.at = best.1;
    best.0
}
