//! How near a place is to where the surface turns sharply outward, worked out for every pixel from the mesh itself. The
//! rays of [`super::field::Field::Edge`] are sent for half as many pixels and averaged with their neighbours, which is soft
//! enough to lose a line as thin as a worn edge; this one is as sharp as the picture.

use super::bake::Model;
use super::field::{Field, Small};
use rayon::prelude::*;
use relay_mesh::math::{dot, len, mul, sub, V3};
use relay_mesh::{EdgeKind, Edges, Mesh};
use std::collections::HashMap;

/// Outward by more than this, as a cosine, is an edge: a bevel's side is, a round barrel's next facet is not.
const TURN: f32 = 0.835;
/// Between two narrow faces less is one too, as where an edge was rounded in steps.
const SOFT: f32 = 0.95;
const NARROW: f32 = 0.0016;

type Cell = (u32, i32, i32, i32);

/// The sharp edges of a mesh, each filed under every cell of a grid it is within `reach` of.
struct Lines { reach: f32, ends: Vec<[V3; 2]>, at: HashMap<Cell, Vec<u32>> }

impl Lines {
    fn new(m: &Mesh, reach: f32) -> Lines {
        let e = Edges::new(m);
        let part = m.u32s("part");
        let normal: Vec<V3> = (0..m.faces()).map(|f| m.face_normal(f)).collect();
        let point = |c: u32| m.positions[m.corner_verts[c as usize] as usize];
        let mut ends = Vec::new();
        let mut at: HashMap<Cell, Vec<u32>> = HashMap::new();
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
            let id = ends.len() as u32;
            ends.push([a, b]);
            // Every cell along it, and those beside.
            let steps = (long / reach).ceil() as usize;
            let p = part.map_or(0, |p| p[f as usize]);
            for k in 0..=steps {
                let t = k as f32 / steps.max(1) as f32;
                let q: [i32; 3] = std::array::from_fn(|j| ((a[j] + (b[j] - a[j]) * t) / reach).floor() as i32);
                for x in -1..=1 { for y in -1..=1 { for z in -1..=1 {
                    let v = at.entry((p, q[0] + x, q[1] + y, q[2] + z)).or_default();
                    if v.last() != Some(&id) { v.push(id) }
                } } }
            }
        }
        Lines { reach, ends, at }
    }

    /// 1 on an edge, 0 as far as it reaches from any.
    fn near(&self, p: V3, part: u32) -> f32 {
        let q = p.map(|x| (x / self.reach).floor() as i32);
        let Some(v) = self.at.get(&(part, q[0], q[1], q[2])) else { return 0. };
        let mut best = self.reach * self.reach;
        for i in v {
            let [a, b] = self.ends[*i as usize];
            let (e, g) = (sub(b, a), sub(p, a));
            let t = (dot(e, g) / dot(e, e).max(1e-18)).clamp(0., 1.);
            let d = sub(g, mul(e, t));
            best = best.min(dot(d, d));
        }
        1. - best.sqrt() / self.reach
    }
}

/// A picture of each `Field::Crease` that is asked for, as large as the one painted.
pub fn pictures(model: &Model, wanted: &[Field], faces: &[u32], side: usize) -> Vec<(Field, Small)> {
    wanted.iter().filter_map(|f| {
        let Field::Crease(reach) = f else { return None };
        let lines = Lines::new(model.mesh, *reach as f32);
        let mut v = vec![0f32; side * side];
        v.par_chunks_mut(side).enumerate().for_each(|(y, row)| {
            for (x, out) in row.iter_mut().enumerate() {
                let face = faces[y * side + x];
                if face == u32::MAX { continue }
                let (s, _) = model.spot(face, side, x as f32 + 0.5, y as f32 + 0.5, true);
                *out = lines.near(s.p, s.part);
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
        let l = Lines::new(&m, 0.002);
        let (lo, hi) = m.bounds().unwrap();
        let z = (lo[2] + hi[2]) / 2.;
        assert_eq!(l.ends.len(), 12);
        assert!(l.near([hi[0], hi[1], z], 0) > 0.99 && l.near([hi[0], 0., z], 0) == 0.);
        assert!((l.near([hi[0], hi[1] - 0.001, z], 0) - 0.5).abs() < 0.01);
    }
}
