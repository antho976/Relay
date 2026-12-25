//! How near a place is to where the surface turns sharply outward, worked out for every pixel from the mesh itself. The
//! rays of [`super::field::Field::Edge`] are sent for half as many pixels and averaged with their neighbours, which is soft
//! enough to lose a line as thin as a worn edge; this one is as sharp as the picture.

use super::bake::Model;
use super::field::{Field, Small};
use rayon::prelude::*;
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{add, dot, len, mul, sub, unit, V3};
use relay_mesh::{EdgeKind, Edges, Mesh};
use std::collections::HashMap;

/// Outward by more than this, as a cosine, is an edge: a bevel's side is, a round barrel's next facet is not.
const TURN: f32 = 0.835;
/// Between two narrow faces less is one too, as where an edge was rounded in steps.
const SOFT: f32 = 0.95;
const NARROW: f32 = 0.0016;
/// What stands across from a place nearer than a finger is thick keeps hands and all else off it: round a hole, in a slot.
const SHUT: f32 = 0.018;
/// An edge is looked at a piece at a time, each this long at most.
const PIECE: f32 = 0.005;

type Cell = (u32, i32, i32, i32);
/// An edge: its ends, the points they are, for each face its way out and the way along it from the edge, and its part.
type Sharp = ([V3; 2], [u32; 2], [[V3; 2]; 2], u32);

/// The sharp edges of a mesh, each filed under every cell of a grid it is within `reach` of.
/// `free`: how freely each stands, 0 to 1.
struct Lines { reach: f32, ends: Vec<[V3; 2]>, free: Vec<f32>, at: HashMap<Cell, Vec<u32>> }

impl Lines {
    /// `open`: only as far as each stands free counts it, and its corners most.
    fn new(m: &Mesh, reach: f32, open: bool) -> Lines {
        let tree = open.then(|| Bvh::of(m));
        let e = Edges::new(m);
        let part = m.u32s("part");
        let normal: Vec<V3> = (0..m.faces()).map(|f| m.face_normal(f)).collect();
        let point = |c: u32| m.positions[m.corner_verts[c as usize] as usize];
        let mut found: Vec<Sharp> = Vec::new();
        for i in 0..e.len() {
            if e.kind(m, i) != EdgeKind::Manifold { continue }
            let c = e.corners_of(i);
            let (f, g) = (c[0] / 3, c[1] / 3);
            let next = |c: u32| c / 3 * 3 + (c + 1) % 3;
            let (a, b) = (point(c[0]), point(next(c[0])));
            let (nf, ng) = (normal[f as usize], normal[g as usize]);
            let turn = dot(nf, ng);
            if turn > SOFT || part.is_some_and(|p| p[f as usize] != p[g as usize]) { continue }
            // Inward when the other face's far point stands over this one.
            let far = point(next(next(c[1])));
            if dot(sub(far, a), nf) > -1e-7 { continue }
            let long = len(sub(b, a)).max(1e-9);
            let wide = |f: u32| 2. * m.face_area(f as usize) / long;
            if turn > TURN && wide(f).min(wide(g)) > NARROW { continue }
            // On each of its faces, away from it.
            let (own, near) = (point(next(next(c[0]))), mul(sub(b, a), 1. / long));
            let on = |p: V3| { let d = sub(p, a); unit(sub(d, mul(near, dot(d, near)))) };
            let v = [c[0], next(c[0])].map(|c| m.corner_verts[c as usize]);
            found.push(([a, b], v, [[nf, on(own)], [ng, on(far)]], part.map_or(0, |p| p[f as usize])));
        }
        // Where three meet or more, it is a corner.
        let mut meet: HashMap<u32, u32> = HashMap::new();
        found.iter().flat_map(|x| x.1).for_each(|v| *meet.entry(v).or_default() += 1);
        let pieces: Vec<Vec<([V3; 2], f32)>> = found.par_iter().map(|([a, b], v, sides, _)| {
            let Some(tree) = &tree else { return vec![([*a, *b], 1.)] };
            let long = len(sub(*b, *a));
            let n = (long / PIECE).ceil().max(1.) as usize;
            let along = unit(sub(*b, *a));
            let q = |k: usize| add(*a, mul(sub(*b, *a), k as f32 / n as f32));
            (0..n).filter_map(|k| {
                let mid = mul(add(q(k), q(k + 1)), 0.5);
                let seen = sides.map(|[out, on]| {
                    let from = add(mid, add(mul(on, 4e-4), mul(out, 2e-4)));
                    let ways = [out, add(out, mul(along, 0.6)), sub(out, mul(along, 0.6)), add(out, mul(on, 0.6)), sub(out, mul(on, 0.6))];
                    ways.iter().filter(|w| tree.ray(from, unit(**w), SHUT).is_none()).count() as f32 / ways.len() as f32
                });
                let free = ((seen[0].min(seen[1]) - 0.35) / 0.60).clamp(0., 1.);
                let corner = [(v[0], k as f32), (v[1], (n - 1 - k) as f32)].iter().any(|(v, off)| meet[v] > 2 && off * long / (n as f32) < PIECE * 0.9);
                (free > 0.).then_some(([q(k), q(k + 1)], free * if corner && free > 0.9 { 1. } else { 0.92 }))
            }).collect()
        }).collect();
        let (mut ends, mut free) = (Vec::new(), Vec::new());
        let mut at: HashMap<Cell, Vec<u32>> = HashMap::new();
        for (([a, b], much), p) in pieces.into_iter().zip(found.iter().map(|x| x.3)).flat_map(|(v, p)| v.into_iter().map(move |x| (x, p))) {
            let id = ends.len() as u32;
            ends.push([a, b]);
            free.push(much);
            // Every cell along it, and those beside.
            let steps = (len(sub(b, a)) / reach).ceil() as usize;
            for k in 0..=steps {
                let t = k as f32 / steps.max(1) as f32;
                let q: [i32; 3] = std::array::from_fn(|j| ((a[j] + (b[j] - a[j]) * t) / reach).floor() as i32);
                for x in -1..=1 { for y in -1..=1 { for z in -1..=1 {
                    let v = at.entry((p, q[0] + x, q[1] + y, q[2] + z)).or_default();
                    if v.last() != Some(&id) { v.push(id) }
                } } }
            }
        }
        Lines { reach, ends, free, at }
    }

    fn cell(&self, p: V3, part: u32) -> Cell {
        let q = p.map(|x| (x / self.reach).floor() as i32);
        (part, q[0], q[1], q[2])
    }

    /// 1 on an edge, 0 as far as it reaches from any.
    #[cfg(test)]
    fn near(&self, p: V3, part: u32) -> f32 {
        self.at.get(&self.cell(p, part)).map_or(0., |v| self.off(p, v))
    }

    /// The same, from what is filed under its cell.
    fn off(&self, p: V3, filed: &[u32]) -> f32 {
        let mut best = 0f32;
        for i in filed {
            let [a, b] = self.ends[*i as usize];
            let (e, g) = (sub(b, a), sub(p, a));
            let t = (dot(e, g) / dot(e, e).max(1e-18)).clamp(0., 1.);
            let d = sub(g, mul(e, t));
            let d = dot(d, d);
            if d < self.reach * self.reach { best = best.max(self.free[*i as usize] * (1. - d.sqrt() / self.reach)) }
        }
        best
    }
}

/// A picture of each `Field::Crease` and `Field::Ridge` that is asked for, as large as the one painted.
pub fn pictures(model: &Model, wanted: &[Field], faces: &[u32], side: usize) -> Vec<(Field, Small)> {
    wanted.iter().filter_map(|f| {
        let (reach, open) = match f { Field::Crease(r) => (r, false), Field::Ridge(r) => (r, true), _ => return None };
        let lines = Lines::new(model.mesh, *reach as f32, open);
        let mut v = vec![0f32; side * side];
        v.par_chunks_mut(side).enumerate().for_each(|(y, row)| {
            // Its neighbour is mostly in the same cell.
            let mut last: (Option<Cell>, &[u32]) = (None, &[]);
            for (x, out) in row.iter_mut().enumerate() {
                let face = faces[y * side + x];
                if face == u32::MAX { continue }
                let (s, _) = model.spot(face, side, x as f32 + 0.5, y as f32 + 0.5, true);
                let cell = lines.cell(s.p, s.part);
                if last.0 != Some(cell) { last = (Some(cell), lines.at.get(&cell).map_or(&[], |v| v)) }
                if !last.1.is_empty() { *out = lines.off(s.p, last.1) }
            }
        });
        // An empty pixel takes from one beside it, for what is read between two.
        let had = v.clone();
        v.par_chunks_mut(side).enumerate().for_each(|(y, row)| {
            for (x, out) in row.iter_mut().enumerate().filter(|(x, _)| faces[y * side + x] == u32::MAX) {
                let of = [(x.wrapping_sub(1), y), (x + 1, y), (x, y.wrapping_sub(1)), (x, y + 1)];
                if let Some((i, j)) = of.into_iter().find(|(i, j)| *i < side && *j < side && faces[j * side + i] != u32::MAX) { *out = had[j * side + i] }
            }
        });
        Some((f.clone(), Small { side, v }))
    }).collect()
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn a_box_is_sharp_at_its_edges_alone() {
        let m = crate::shapes::shape_mesh(&crate::recipe::Shape::Box { size: [0.02, 0.03, 0.04], bev: 0., seg: 1 }, &Default::default()).unwrap().weld(1e-7).triangulate();
        let l = Lines::new(&m, 0.002, false);
        let (lo, hi) = m.bounds().unwrap();
        let z = (lo[2] + hi[2]) / 2.;
        assert_eq!(l.ends.len(), 12);
        assert!(l.near([hi[0], hi[1], z], 0) > 0.99 && l.near([hi[0], 0., z], 0) == 0.);
        assert!((l.near([hi[0], hi[1] - 0.001, z], 0) - 0.5).abs() < 0.01);
    }
    #[test]
    fn the_edges_of_a_slot_stand_less_free_than_those_outside() {
        let one = |x: f32| { let mut m = crate::shapes::shape_mesh(&crate::recipe::Shape::Box { size: [0.02, 0.03, 0.04], bev: 0., seg: 1 }, &Default::default()).unwrap().weld(1e-7).triangulate(); let p: Vec<V3> = m.positions.iter().map(|p| [p[0] + x, p[1], p[2]]).collect(); m.positions = p.into(); m };
        // Two blocks five millimetres apart.
        let mut m = one(-0.0125);
        m.append(&one(0.0125));
        let l = Lines::new(&m, 0.002, true);
        let (_, hi) = m.bounds().unwrap();
        assert!(l.near([hi[0], hi[1], hi[2] - 0.012], 0) > 0.85);
        assert!(l.near([0.0025, hi[1], hi[2] - 0.012], 0) < 0.5);
    }
}
