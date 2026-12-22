//! Cutting faces into triangles: flat outlines with holes (for `sheet`) and any face of a mesh.

use crate::mesh::{Domain, Layer};
use crate::Mesh;
use std::sync::Arc;

/// Triangles over a flat outline: `points` are the outer loop followed by each hole's loop,
/// `holes` the index where each hole starts. Indices are into `points`.
pub fn polygon(points: &[[f64; 2]], holes: &[usize]) -> Vec<[u32; 3]> {
    let flat: Vec<f64> = points.iter().flat_map(|p| [p[0], p[1]]).collect();
    let idx = earcutr::earcut(&flat, holes, 2).unwrap_or_default();
    idx.as_chunks::<3>().0.iter().map(|t| t.map(|i| i as u32)).collect()
}

/// Twice the signed area of a loop: positive when it runs counter-clockwise.
pub fn signed_area2(points: &[[f64; 2]]) -> f64 {
    let n = points.len();
    (0..n).map(|i| {
        let (a, b) = (points[i], points[(i + 1) % n]);
        a[0] * b[1] - b[0] * a[1]
    }).sum()
}

impl Mesh {
    /// Every face cut into triangles; face layers repeat on each piece, corner layers follow
    /// their corners. Quads take the shorter diagonal unless that folds them; larger faces are
    /// cut flat on the plane they mostly lie in, so concave ones come out right.
    pub fn triangulate(&self) -> Mesh {
        let mut tri_corners: Vec<u32> = Vec::with_capacity(self.triangles() * 3);
        let mut tri_face: Vec<u32> = Vec::with_capacity(self.triangles());
        let p = &self.positions;
        let mut scratch: Vec<[f64; 2]> = Vec::new();
        for f in 0..self.faces() {
            let r = self.face(f);
            let n = r.len();
            let c0 = r.start as u32;
            let at = |c: usize| p[self.corner_verts[c] as usize];
            match n {
                0..=2 => continue,
                3 => {
                    tri_corners.extend([c0, c0 + 1, c0 + 2]);
                    tri_face.push(f as u32);
                }
                4 => {
                    let [a, b, c, d] = [at(r.start), at(r.start + 1), at(r.start + 2), at(r.start + 3)];
                    let dist = |x: [f32; 3], y: [f32; 3]| (0..3).map(|k| (x[k] - y[k]).powi(2)).sum::<f32>();
                    let normal = self.face_normal_raw(f);
                    let up = |x: [f32; 3], y: [f32; 3], z: [f32; 3]| crate::math::dot(crate::math::cross(crate::math::sub(y, x), crate::math::sub(z, x)), normal) > 0.;
                    let ac_ok = up(a, b, c) && up(a, c, d);
                    let bd_ok = up(a, b, d) && up(b, c, d);
                    let use_ac = if ac_ok && bd_ok { dist(a, c) <= dist(b, d) } else { ac_ok || !bd_ok };
                    if use_ac {
                        tri_corners.extend([c0, c0 + 1, c0 + 2, c0, c0 + 2, c0 + 3]);
                    } else {
                        tri_corners.extend([c0, c0 + 1, c0 + 3, c0 + 1, c0 + 2, c0 + 3]);
                    }
                    tri_face.extend([f as u32, f as u32]);
                }
                _ => {
                    let nrm = self.face_normal_raw(f);
                    let ax = (0..3).max_by(|&i, &j| nrm[i].abs().total_cmp(&nrm[j].abs())).unwrap_or(2);
                    let (u, v) = match ax { 0 => (1, 2), 1 => (2, 0), _ => (0, 1) };
                    scratch.clear();
                    scratch.extend(r.clone().map(|c| {
                        let q = at(c);
                        [q[u] as f64, q[v] as f64]
                    }));
                    // Seen down the axis the normal leans away from, the loop runs clockwise: flip it.
                    if nrm[ax] < 0. {
                        for s in scratch.iter_mut() {
                            s[0] = -s[0];
                        }
                    }
                    let tris = polygon(&scratch, &[]);
                    let before = tri_face.len();
                    for t in &tris {
                        let mut t = *t;
                        let area = (scratch[t[1] as usize][0] - scratch[t[0] as usize][0]) * (scratch[t[2] as usize][1] - scratch[t[0] as usize][1])
                            - (scratch[t[2] as usize][0] - scratch[t[0] as usize][0]) * (scratch[t[1] as usize][1] - scratch[t[0] as usize][1]);
                        if area < 0. {
                            t.swap(1, 2);
                        }
                        tri_corners.extend(t.map(|i| c0 + i));
                        tri_face.push(f as u32);
                    }
                    if tri_face.len() == before {
                        // Earcut gave up (a face folded onto itself): fall back to a fan.
                        for i in 1..n as u32 - 1 {
                            tri_corners.extend([c0, c0 + i, c0 + i + 1]);
                            tri_face.push(f as u32);
                        }
                    }
                }
            }
        }
        let cv: Vec<u32> = tri_corners.iter().map(|&c| self.corner_verts[c as usize]).collect();
        let offsets: Vec<u32> = (0..=tri_face.len() as u32).map(|f| f * 3).collect();
        let layers = self
            .layers
            .iter()
            .map(|l| {
                let data = match l.domain {
                    Domain::Point => l.data.clone(),
                    Domain::Face => l.data.gather(&tri_face),
                    Domain::Corner => l.data.gather(&tri_corners),
                };
                Layer { name: l.name.clone(), domain: l.domain, data }
            })
            .collect();
        Mesh { positions: self.positions.clone(), face_offsets: Arc::new(offsets), corner_verts: Arc::new(cv), layers }
    }

    /// A triangulated mesh's triangles as index triples.
    pub fn tris(&self) -> impl Iterator<Item = [u32; 3]> + '_ {
        self.corner_verts.as_chunks::<3>().0.iter().copied()
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use crate::report::tests::cube;

    #[test]
    fn square_with_hole() {
        let pts = [[0., 0.], [4., 0.], [4., 4.], [0., 4.], [1., 1.], [1., 3.], [3., 3.], [3., 1.]];
        let t = polygon(&pts, &[4]);
        assert_eq!(t.len(), 8);
        let area: f64 = t.iter().map(|t| {
            let [a, b, c] = t.map(|i| pts[i as usize]);
            ((b[0] - a[0]) * (c[1] - a[1]) - (c[0] - a[0]) * (b[1] - a[1])).abs() / 2.
        }).sum();
        assert!((area - 12.).abs() < 1e-9);
    }

    #[test]
    fn triangulated_cube_stays_closed() {
        let t = cube([0.; 3], [1.; 3]).triangulate();
        assert_eq!(t.faces(), 12);
        let r = t.report();
        assert!(r.closed && (r.volume - 1.).abs() < 1e-6);
    }

    #[test]
    fn concave_face_keeps_its_area() {
        // An L, facing -z, so the projection has to be flipped.
        let pos = vec![[0., 0., 0.], [0., 2., 0.], [1., 2., 0.], [1., 1., 0.], [2., 1., 0.], [2., 0., 0.]];
        let m = Mesh::from_faces(pos, &[&[0, 1, 2, 3, 4, 5]]);
        assert!(m.face_normal(0)[2] < 0.);
        let t = m.triangulate();
        assert_eq!(t.faces(), 4);
        let area: f32 = (0..t.faces()).map(|f| t.face_area(f)).sum();
        assert!((area - 3.).abs() < 1e-5);
        for f in 0..t.faces() {
            assert!(t.face_normal(f)[2] < 0., "every piece faces the way the face did");
        }
    }
}
