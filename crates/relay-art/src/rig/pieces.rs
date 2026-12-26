//! What a figure is put together from, looked at part by part: which of them hold its triangles, and which touch
//! nothing. An asset has long been told both; a character was told neither.

use super::Figure;
use crate::check::{Finding, Rules, Severity};
use relay_mesh::bvh::Bvh;
use relay_mesh::math::V3;

/// The name a part goes by: what the recipe called it, or the body's own.
fn named(f: &Figure, p: usize) -> Option<&str> {
    f.parts.get(p).map(String::as_str).filter(|n| !n.is_empty())
}

/// More triangles than its class may have: which of what it wears has most of them, and what makes them fewer. A warning,
/// as Nanite draws a skinned model of a million too: only who makes the game knows whether this one is drawn so.
pub fn budget(f: &Figure, rules: &Rules) -> Option<Finding> {
    let n = f.mesh.faces();
    if n <= rules.budget { return None }
    let (part, mat) = (f.mesh.u32s("part").unwrap_or_default(), f.mesh.u32s("mat").unwrap_or_default());
    let mut sum: std::collections::BTreeMap<&str, usize> = Default::default();
    for t in 0..n {
        let of = part.get(t).and_then(|p| named(f, *p as usize)).or_else(|| mat.get(t).and_then(|m| f.mats.get(*m as usize)).map(String::as_str)).unwrap_or("its skin");
        *sum.entry(of).or_default() += 1;
    }
    let mut most: Vec<(&str, usize)> = sum.into_iter().collect();
    most.sort_by_key(|(name, n)| (std::cmp::Reverse(*n), *name));
    let most: Vec<String> = most.iter().take(3).map(|(name, n)| format!("{name} {n}")).collect();
    Some(Finding {
        check: "budget",
        severity: Severity::Warning,
        message: format!("{n} triangles, over the {} budget of class {}; most are in {}", rules.budget, rules.name, most.join(", ")),
        fix: format!("f.done(tris={}) thins all of it, where that is missed least; drawn by Nanite it is well as it is: a larger budget for its class in art.toml", rules.budget),
        of: Vec::new(),
        at: None,
    })
}

/// The triangles of one part, and the box round them.
struct Piece {
    name: Option<String>,
    tris: Vec<[V3; 3]>,
    lo: V3,
    hi: V3,
}

impl Piece {
    /// No more of its points than so many, spread over all of it.
    fn points(&self, most: usize) -> impl Iterator<Item = V3> + '_ {
        self.tris.iter().step_by(self.tris.len().div_ceil(most).max(1)).flat_map(|t| [t[0], t[1], t[2]])
    }

    fn clear(&self, o: &Piece) -> f32 {
        (0..3).map(|k| (o.lo[k] - self.hi[k]).max(self.lo[k] - o.hi[k]).max(0.)).fold(0., f32::max)
    }
}

/// How far two things are apart, as well as their points tell it; 0 where one runs through the other or lies in it.
fn apart(a: (&Piece, &Bvh), b: (&Piece, &Bvh), enough: f32) -> f32 {
    let mut least = f32::MAX;
    for (p, tree) in [(a.0, b.1), (b.0, a.1)] {
        for q in p.points(4000) {
            if let Some((d, ..)) = tree.nearest(q, least) { least = least.min(d) }
            if least <= enough { return least }
        }
    }
    // A long bar through a ball, or a ball in a box: no point of the one is near the other's skin.
    for (p, tree) in [(a.0, b.1), (b.0, a.1)] {
        if p.tris.iter().step_by(p.tris.len().div_ceil(4000).max(1)).any(|t| (0..3).any(|k| tree.segment_hits(t[k], t[(k + 1) % 3]).is_some())) { return 0. }
        let (mut from, mut in_it, far) = (p.tris[0][0], false, 1e4);
        while let Some(h) = tree.ray(from, [0.0131, 0.0071, 1.], far) {
            in_it = !in_it;
            let on = h.t + 1e-4;
            from = [from[0] + 0.0131 * on, from[1] + 0.0071 * on, from[2] + on];
        }
        if in_it { return 0. }
    }
    least
}

/// The parts of a mesh by their numbers, to ask which of them touch: by their skins, not by the boxes round them. A handle in front of the
/// plates it should hang in is within their box and touches nothing.
pub struct Parts { all: Vec<Piece>, trees: Vec<Option<Bvh>> }

impl Parts {
    pub fn new(m: &relay_mesh::Mesh, part: &[u32], n: usize) -> Parts {
        let mut all: Vec<Piece> = (0..n).map(|_| Piece { name: None, tris: Vec::new(), lo: [f32::MAX; 3], hi: [f32::MIN; 3] }).collect();
        for f in 0..m.faces() {
            let v = m.face_verts(f);
            let o = &mut all[part[f] as usize];
            for k in 1..v.len() - 1 {
                let tri = [v[0], v[k], v[k + 1]].map(|v| m.positions[v as usize]);
                for q in &tri { (o.lo, o.hi) = (std::array::from_fn(|x| o.lo[x].min(q[x])), std::array::from_fn(|x| o.hi[x].max(q[x]))) }
                o.tris.push(tri);
            }
        }
        Parts { trees: all.iter().map(|_| None).collect(), all }
    }

    /// How far two of them are apart; no more is found out than that it is less than `enough`.
    pub fn gap(&mut self, a: usize, b: usize, enough: f32) -> f32 {
        let clear = self.all[a].clear(&self.all[b]);
        if clear > enough && enough > 0. || self.all[a].tris.is_empty() || self.all[b].tris.is_empty() { return clear }
        for k in [a, b] { if self.trees[k].is_none() { self.trees[k] = Some(Bvh::new(self.all[k].tris.clone())) } }
        let (Some(x), Some(y)) = (&self.trees[a], &self.trees[b]) else { return clear };
        apart((&self.all[a], x), (&self.all[b], y), enough)
    }
}

/// Parts put on a body that touch neither it nor anything that does: a saddle over a back, a box beside a person.
pub fn floating(f: &Figure) -> Vec<Finding> {
    let Some(part) = f.mesh.u32s("part") else { return Vec::new() };
    // The body, with all that nobody named: skin, eyes, claws, strips of hair. Then a piece for each thing put on.
    let empty = |name| Piece { name, tris: Vec::new(), lo: [f32::MAX; 3], hi: [f32::MIN; 3] };
    let mut all = vec![empty(None)];
    let mut place = std::collections::HashMap::new();
    for (t, c) in f.mesh.corner_verts.as_chunks::<3>().0.iter().enumerate() {
        let p = part[t] as usize;
        let k = match named(f, p) {
            None => 0,
            Some(n) => *place.entry(p).or_insert_with(|| { all.push(empty(Some(n.to_string()))); all.len() - 1 }),
        };
        let tri = c.map(|v| f.mesh.positions[v as usize]);
        let o = &mut all[k];
        for q in &tri { (o.lo, o.hi) = (std::array::from_fn(|x| o.lo[x].min(q[x])), std::array::from_fn(|x| o.hi[x].max(q[x]))) }
        o.tris.push(tri);
    }
    if all.len() < 2 { return Vec::new() }
    // With no body of its own (a machine of parts), the largest of them is what the rest is held by.
    if all[0].tris.is_empty() {
        all.remove(0);
        let size = |p: &Piece| (0..3).map(|k| (p.hi[k] - p.lo[k]).max(1e-3)).product::<f32>();
        let most = (0..all.len()).max_by(|a, b| size(&all[*a]).total_cmp(&size(&all[*b]))).unwrap_or(0);
        all.swap(0, most);
    }
    let tall = f.mesh.bounds().map_or(1., |(a, b)| (0..3).map(|k| b[k] - a[k]).fold(0., f32::max));
    // Plate stands off the skin and a strap off the plate: less than this is how things are worn.
    let near = (tall * 0.015).max(0.004);
    let mut trees: Vec<Option<Bvh>> = all.iter().map(|_| None).collect();
    fn grown<'a>(trees: &'a mut [Option<Bvh>], all: &[Piece], k: usize) -> &'a Bvh { trees[k].get_or_insert_with(|| Bvh::new(all[k].tris.clone())) }
    let mut held = vec![false; all.len()];
    let mut next = vec![0];
    held[0] = true;
    // From the body outward: what touches it, then what touches that.
    while let Some(k) = next.pop() {
        for i in (0..all.len()).filter(|i| *i != k) {
            if held[i] || all[i].clear(&all[k]) > near { continue }
            grown(&mut trees, &all, i);
            grown(&mut trees, &all, k);
            let (Some(a), Some(b)) = (&trees[i], &trees[k]) else { continue };
            if apart((&all[i], a), (&all[k], b), near) <= near {
                held[i] = true;
                next.push(i);
            }
        }
    }
    let loose: Vec<usize> = (0..all.len()).filter(|i| !held[*i]).collect();
    loose.iter().map(|&i| {
        grown(&mut trees, &all, i);
        let mut order: Vec<usize> = (0..all.len()).filter(|k| *k != i).collect();
        order.sort_by(|a, b| all[i].clear(&all[*a]).total_cmp(&all[i].clear(&all[*b])));
        let mut least = f32::MAX;
        for k in order {
            if all[i].clear(&all[k]) >= least { break }
            grown(&mut trees, &all, k);
            if let (Some(a), Some(b)) = (&trees[i], &trees[k]) { least = least.min(apart((&all[i], a), (&all[k], b), 0.)) }
        }
        let name = all[i].name.clone().unwrap_or_default();
        Finding {
            check: "floats",
            severity: Severity::Warning,
            message: format!("{name} floats {} cm from everything else of {}", (least * 1000.).round() / 10., f.name),
            fix: "move it onto what holds it (at=\"spine_03+0,-.1,.05\" is a place off a bone), or leave it if it hovers there on purpose".into(),
            of: vec![name],
            at: None,
        }
    }).collect()
}
