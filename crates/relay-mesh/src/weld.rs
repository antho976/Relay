use crate::mesh::{Domain, Layer};
use crate::Mesh;
use rayon::prelude::*;
use std::sync::Arc;

impl Mesh {
    /// Joins vertices closer than `dist` into the lowest-numbered of them, as Blender's
    /// `remove_doubles`, then drops repeated corners and faces left with fewer than three.
    /// Point layers keep the kept vertex's values.
    pub fn weld(&self, dist: f32) -> Mesh {
        let n = self.vertices();
        // Cells far wider than `dist`: a vertex looks into a neighbouring cell only when it lies
        // within `dist` of that side, which almost none do.
        let near = (dist as f64).max(1e-12);
        let cell = near * 256.;
        let pos = &self.positions;
        let q = |p: [f32; 3]| -> [i64; 3] { std::array::from_fn(|k| (p[k] as f64 / cell).floor() as i64) };
        let mut keyed: Vec<([i64; 3], u32)> = (0..n as u32).into_par_iter().map(|v| (q(pos[v as usize]), v)).collect();
        keyed.par_sort_unstable();
        let d2 = dist * dist;
        // For each vertex, the lowest-numbered vertex within `dist` in its own or a neighbouring cell.
        let pairs: Vec<(u32, u32)> = keyed
            .par_iter()
            .filter_map(|&(c, v)| {
                let p = pos[v as usize];
                let mut best = v;
                let side = |k: usize| -> (i64, i64) {
                    let f = p[k] as f64 / cell - c[k] as f64;
                    (if f * cell <= near { -1 } else { 0 }, if (1. - f) * cell <= near { 1 } else { 0 })
                };
                let ((x0, x1), (y0, y1), (z0, z1)) = (side(0), side(1), side(2));
                for dx in x0..=x1 {
                    for dy in y0..=y1 {
                        for dz in z0..=z1 {
                            let k = [c[0] + dx, c[1] + dy, c[2] + dz];
                            let mut i = keyed.partition_point(|e| e.0 < k);
                            while i < keyed.len() && keyed[i].0 == k {
                                let o = keyed[i].1;
                                if o < best {
                                    let r = pos[o as usize];
                                    let d = (p[0] - r[0]).powi(2) + (p[1] - r[1]).powi(2) + (p[2] - r[2]).powi(2);
                                    if d <= d2 {
                                        best = o;
                                    }
                                }
                                i += 1;
                            }
                        }
                    }
                }
                (best != v).then_some((v, best))
            })
            .collect();
        let mut parent: Vec<u32> = (0..n as u32).collect();
        fn root(p: &mut [u32], mut x: u32) -> u32 {
            while p[x as usize] != x {
                p[x as usize] = p[p[x as usize] as usize];
                x = p[x as usize];
            }
            x
        }
        for (a, b) in pairs {
            let (ra, rb) = (root(&mut parent, a), root(&mut parent, b));
            if ra != rb {
                let (lo, hi) = if ra < rb { (ra, rb) } else { (rb, ra) };
                parent[hi as usize] = lo;
            }
        }
        let mut new_index = vec![u32::MAX; n];
        let mut kept = Vec::new();
        for v in 0..n as u32 {
            let r = root(&mut parent, v);
            if r == v {
                new_index[v as usize] = kept.len() as u32;
                kept.push(v);
            }
        }
        for v in 0..n as u32 {
            let r = root(&mut parent, v);
            new_index[v as usize] = new_index[r as usize];
        }
        self.remap(&kept, &new_index)
    }

    /// Rebuilds the mesh over the vertices `kept` (old indices), with `new_index` mapping every
    /// old vertex to its new one; repeated corners and faces of fewer than three go.
    pub(crate) fn remap(&self, kept: &[u32], new_index: &[u32]) -> Mesh {
        let mut faces_kept = Vec::with_capacity(self.faces());
        let mut corners_kept = Vec::with_capacity(self.corners());
        let mut offsets = vec![0u32];
        let mut cv = Vec::with_capacity(self.corners());
        for f in 0..self.faces() {
            let r = self.face(f);
            let start = cv.len();
            for c in r.clone() {
                let v = new_index[self.corner_verts[c] as usize];
                if cv.len() > start && cv[cv.len() - 1] == v {
                    continue;
                }
                cv.push(v);
                corners_kept.push(c as u32);
            }
            while cv.len() > start + 1 && cv[cv.len() - 1] == cv[start] {
                cv.pop();
                corners_kept.pop();
            }
            if cv.len() - start < 3 {
                cv.truncate(start);
                corners_kept.truncate(start);
                continue;
            }
            faces_kept.push(f as u32);
            offsets.push(cv.len() as u32);
        }
        let layers = self
            .layers
            .iter()
            .map(|l| {
                let index: &[u32] = match l.domain {
                    Domain::Point => kept,
                    Domain::Face => &faces_kept,
                    Domain::Corner => &corners_kept,
                };
                Layer { name: l.name.clone(), domain: l.domain, data: l.data.gather(index) }
            })
            .collect();
        Mesh {
            positions: Arc::new(kept.iter().map(|&v| self.positions[v as usize]).collect()),
            face_offsets: Arc::new(offsets),
            corner_verts: Arc::new(cv),
            layers,
        }
    }

    /// Drops vertices no face uses.
    pub fn compact(&self) -> Mesh {
        let mut used = vec![false; self.vertices()];
        for &v in self.corner_verts.iter() {
            used[v as usize] = true;
        }
        let mut new_index = vec![u32::MAX; self.vertices()];
        let mut kept = Vec::new();
        for (v, u) in used.iter().enumerate() {
            if *u {
                new_index[v] = kept.len() as u32;
                kept.push(v as u32);
            }
        }
        self.remap(&kept, &new_index)
    }
}

#[cfg(test)]
mod tests {
    use crate::report::tests::cube;
    use crate::Mesh;

    #[test]
    fn weld_joins_split_faces() {
        // Six faces of a cube, each with its own four corners, as box() builds before done().
        let c = cube([0.; 3], [1.; 3]);
        let mut split = Mesh::new();
        for f in 0..c.faces() {
            let pos: Vec<_> = c.face_verts(f).iter().map(|&v| c.positions[v as usize]).collect();
            split.append(&Mesh::from_faces(pos, &[&[0, 1, 2, 3]]));
        }
        assert_eq!(split.vertices(), 24);
        assert!(!split.report().closed);
        let w = split.weld(1e-6);
        assert_eq!(w.vertices(), 8);
        assert!(w.report().closed);
    }

    #[test]
    fn weld_drops_collapsed_faces() {
        let m = Mesh::from_faces(vec![[0.; 3], [1., 0., 0.], [1., 0., 1e-8], [0., 1., 0.]], &[&[0, 1, 2], &[0, 1, 3]]);
        let w = m.weld(1e-6);
        assert_eq!((w.vertices(), w.faces()), (3, 1));
    }
}
