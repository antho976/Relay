use crate::math::{Xf, V3};
use std::sync::Arc;

/// What a layer's values belong to.
#[derive(Debug, Clone, Copy, PartialEq, Eq, Hash, serde::Serialize, serde::Deserialize)]
#[serde(rename_all = "lowercase")]
pub enum Domain {
    Point,
    Face,
    Corner,
}

/// A layer's values, one per element of its domain.
#[derive(Debug, Clone, PartialEq)]
pub enum Data {
    F32(Arc<Vec<f32>>),
    V2(Arc<Vec<[f32; 2]>>),
    V3(Arc<Vec<[f32; 3]>>),
    Rgba8(Arc<Vec<[u8; 4]>>),
    U32(Arc<Vec<u32>>),
}

impl Data {
    pub fn len(&self) -> usize {
        match self {
            Data::F32(v) => v.len(),
            Data::V2(v) => v.len(),
            Data::V3(v) => v.len(),
            Data::Rgba8(v) => v.len(),
            Data::U32(v) => v.len(),
        }
    }

    pub fn is_empty(&self) -> bool {
        self.len() == 0
    }

    fn empty_like(&self) -> Data {
        match self {
            Data::F32(_) => Data::F32(Arc::default()),
            Data::V2(_) => Data::V2(Arc::default()),
            Data::V3(_) => Data::V3(Arc::default()),
            Data::Rgba8(_) => Data::Rgba8(Arc::default()),
            Data::U32(_) => Data::U32(Arc::default()),
        }
    }

    /// Appends `other`'s values (same type), or `n` zeroes when `other` is `None`.
    fn extend(&mut self, other: Option<&Data>, n: usize) {
        macro_rules! go {
            ($a:expr, $variant:ident, $zero:expr) => {{
                let a = Arc::make_mut($a);
                match other {
                    Some(Data::$variant(b)) => a.extend_from_slice(b),
                    _ => a.resize(a.len() + n, $zero),
                }
            }};
        }
        match self {
            Data::F32(a) => go!(a, F32, 0.),
            Data::V2(a) => go!(a, V2, [0.; 2]),
            Data::V3(a) => go!(a, V3, [0.; 3]),
            Data::Rgba8(a) => go!(a, Rgba8, [0; 4]),
            Data::U32(a) => go!(a, U32, 0),
        }
    }

    /// The values at `index`, in that order.
    pub fn gather(&self, index: &[u32]) -> Data {
        macro_rules! g {
            ($v:expr, $variant:ident) => {
                Data::$variant(Arc::new(index.iter().map(|&i| $v[i as usize]).collect()))
            };
        }
        match self {
            Data::F32(v) => g!(v, F32),
            Data::V2(v) => g!(v, V2),
            Data::V3(v) => g!(v, V3),
            Data::Rgba8(v) => g!(v, Rgba8),
            Data::U32(v) => g!(v, U32),
        }
    }

    fn bytes(&self) -> usize {
        match self {
            Data::F32(v) => v.len() * 4,
            Data::V2(v) => v.len() * 8,
            Data::V3(v) => v.len() * 12,
            Data::Rgba8(v) => v.len() * 4,
            Data::U32(v) => v.len() * 4,
        }
    }
}

#[derive(Debug, Clone, PartialEq)]
pub struct Layer {
    pub name: String,
    pub domain: Domain,
    pub data: Data,
}

/// Faces of any size over shared vertices, with named layers. See the crate's head.
#[derive(Debug, Clone, Default, PartialEq)]
pub struct Mesh {
    pub positions: Arc<Vec<V3>>,
    /// `faces + 1` entries; the first is 0.
    pub face_offsets: Arc<Vec<u32>>,
    pub corner_verts: Arc<Vec<u32>>,
    pub layers: Vec<Layer>,
}

impl Mesh {
    pub fn new() -> Mesh {
        Mesh { face_offsets: Arc::new(vec![0]), ..Mesh::default() }
    }

    /// A mesh of the given faces, each a list of vertex indices.
    pub fn from_faces(positions: Vec<V3>, faces: &[&[u32]]) -> Mesh {
        let mut offsets = Vec::with_capacity(faces.len() + 1);
        offsets.push(0u32);
        let mut corners = Vec::new();
        for f in faces {
            corners.extend_from_slice(f);
            offsets.push(corners.len() as u32);
        }
        Mesh { positions: Arc::new(positions), face_offsets: Arc::new(offsets), corner_verts: Arc::new(corners), layers: Vec::new() }
    }

    /// A mesh of triangles.
    pub fn from_triangles(positions: Vec<V3>, tris: &[[u32; 3]]) -> Mesh {
        let corners: Vec<u32> = tris.iter().flatten().copied().collect();
        let offsets: Vec<u32> = (0..=tris.len() as u32).map(|f| f * 3).collect();
        Mesh { positions: Arc::new(positions), face_offsets: Arc::new(offsets), corner_verts: Arc::new(corners), layers: Vec::new() }
    }

    pub fn vertices(&self) -> usize {
        self.positions.len()
    }

    pub fn faces(&self) -> usize {
        self.face_offsets.len().saturating_sub(1)
    }

    pub fn corners(&self) -> usize {
        self.corner_verts.len()
    }

    /// The corner range of face `f`.
    #[inline]
    pub fn face(&self, f: usize) -> std::ops::Range<usize> {
        self.face_offsets[f] as usize..self.face_offsets[f + 1] as usize
    }

    #[inline]
    pub fn face_verts(&self, f: usize) -> &[u32] {
        &self.corner_verts[self.face(f)]
    }

    /// Triangles once every face is cut into its `n - 2`.
    pub fn triangles(&self) -> usize {
        (0..self.faces()).map(|f| self.face(f).len().saturating_sub(2)).sum()
    }

    pub fn domain_len(&self, domain: Domain) -> usize {
        match domain {
            Domain::Point => self.vertices(),
            Domain::Face => self.faces(),
            Domain::Corner => self.corners(),
        }
    }

    pub fn layer(&self, name: &str) -> Option<&Layer> {
        self.layers.iter().find(|l| l.name == name)
    }

    pub fn layer_mut(&mut self, name: &str) -> Option<&mut Layer> {
        self.layers.iter_mut().find(|l| l.name == name)
    }

    /// Sets a layer, replacing one of the same name.
    pub fn set_layer(&mut self, name: &str, domain: Domain, data: Data) {
        debug_assert_eq!(data.len(), self.domain_len(domain), "layer {name}");
        match self.layer_mut(name) {
            Some(l) => {
                l.domain = domain;
                l.data = data;
            }
            None => self.layers.push(Layer { name: name.to_string(), domain, data }),
        }
    }

    pub fn f32s(&self, name: &str) -> Option<&[f32]> {
        match &self.layer(name)?.data {
            Data::F32(v) => Some(v),
            _ => None,
        }
    }

    pub fn u32s(&self, name: &str) -> Option<&[u32]> {
        match &self.layer(name)?.data {
            Data::U32(v) => Some(v),
            _ => None,
        }
    }

    pub fn v2s(&self, name: &str) -> Option<&[[f32; 2]]> {
        match &self.layer(name)?.data {
            Data::V2(v) => Some(v),
            _ => None,
        }
    }

    pub fn v3s(&self, name: &str) -> Option<&[[f32; 3]]> {
        match &self.layer(name)?.data {
            Data::V3(v) => Some(v),
            _ => None,
        }
    }

    pub fn rgba8s(&self, name: &str) -> Option<&[[u8; 4]]> {
        match &self.layer(name)?.data {
            Data::Rgba8(v) => Some(v),
            _ => None,
        }
    }

    /// Adds `other` to this mesh. A layer one side lacks is filled with zeroes on that side.
    pub fn append(&mut self, other: &Mesh) {
        let (v0, c0) = (self.vertices(), self.corners());
        for l in &other.layers {
            if self.layer(&l.name).is_none() {
                let empty = l.data.empty_like();
                let mut data = empty;
                data.extend(None, self.domain_len(l.domain));
                self.layers.push(Layer { name: l.name.clone(), domain: l.domain, data });
            }
        }
        for l in &mut self.layers {
            let n = match l.domain {
                Domain::Point => other.vertices(),
                Domain::Face => other.faces(),
                Domain::Corner => other.corners(),
            };
            let theirs = other.layer(&l.name).filter(|o| o.domain == l.domain).map(|o| &o.data);
            l.data.extend(theirs, n);
        }
        Arc::make_mut(&mut self.positions).extend_from_slice(&other.positions);
        let offs = Arc::make_mut(&mut self.face_offsets);
        if offs.is_empty() {
            offs.push(0);
        }
        offs.extend(other.face_offsets[1..].iter().map(|&o| o + c0 as u32));
        Arc::make_mut(&mut self.corner_verts).extend(other.corner_verts.iter().map(|&v| v + v0 as u32));
    }

    /// Moves every point by `m`; faces are turned over when `m` mirrors, so they still face out.
    /// Point and corner layers named `normal` turn with it.
    pub fn transform(&mut self, m: &Xf) {
        for p in Arc::make_mut(&mut self.positions).iter_mut() {
            *p = m.point(*p);
        }
        let n = m.normal_matrix();
        for l in &mut self.layers {
            if l.name == "normal" {
                if let Data::V3(v) = &mut l.data {
                    for x in Arc::make_mut(v).iter_mut() {
                        let d = [x[0] as f64, x[1] as f64, x[2] as f64];
                        *x = crate::math::unit(std::array::from_fn(|r| (n[r][0] * d[0] + n[r][1] * d[1] + n[r][2] * d[2]) as f32));
                    }
                }
            }
        }
        if m.determinant() < 0. {
            self.flip();
        }
    }

    /// Turns every face over: the corners of each face in the other order, corner layers with them.
    pub fn flip(&mut self) {
        let mut order: Vec<u32> = Vec::with_capacity(self.corners());
        for f in 0..self.faces() {
            let r = self.face(f);
            // Keep the first corner, reverse the rest: the face's first vertex stays first.
            order.push(r.start as u32);
            order.extend((r.start + 1..r.end).rev().map(|c| c as u32));
        }
        self.corner_verts = Arc::new(order.iter().map(|&c| self.corner_verts[c as usize]).collect());
        for l in &mut self.layers {
            if l.domain == Domain::Corner {
                l.data = l.data.gather(&order);
            }
        }
    }

    /// The area-weighted normal of face `f` (Newell's method), not made one long.
    pub fn face_normal_raw(&self, f: usize) -> V3 {
        let vs = self.face_verts(f);
        let p = &self.positions;
        let mut n = [0f64; 3];
        for (i, &a) in vs.iter().enumerate() {
            let a = p[a as usize];
            let b = p[vs[(i + 1) % vs.len()] as usize];
            n[0] += (a[1] as f64 - b[1] as f64) * (a[2] as f64 + b[2] as f64);
            n[1] += (a[2] as f64 - b[2] as f64) * (a[0] as f64 + b[0] as f64);
            n[2] += (a[0] as f64 - b[0] as f64) * (a[1] as f64 + b[1] as f64);
        }
        [(n[0] * 0.5) as f32, (n[1] * 0.5) as f32, (n[2] * 0.5) as f32]
    }

    pub fn face_normal(&self, f: usize) -> V3 {
        crate::math::unit(self.face_normal_raw(f))
    }

    pub fn face_area(&self, f: usize) -> f32 {
        crate::math::len(self.face_normal_raw(f))
    }

    pub fn bounds(&self) -> Option<(V3, V3)> {
        let mut it = self.positions.iter();
        let first = *it.next()?;
        Some(it.fold((first, first), |(lo, hi), p| (std::array::from_fn(|k| lo[k].min(p[k])), std::array::from_fn(|k| hi[k].max(p[k])))))
    }

    /// Bytes held by the arrays and layers.
    pub fn bytes(&self) -> usize {
        self.positions.len() * 12 + self.face_offsets.len() * 4 + self.corner_verts.len() * 4 + self.layers.iter().map(|l| l.data.bytes()).sum::<usize>()
    }

    /// Only the faces `keep` says, with what they use; vertices no kept face uses are dropped.
    pub fn select_faces(&self, keep: impl Fn(usize) -> bool) -> Mesh {
        let faces: Vec<u32> = (0..self.faces() as u32).filter(|&f| keep(f as usize)).collect();
        let mut used = vec![u32::MAX; self.vertices()];
        let mut verts = Vec::new();
        let mut corners_from = Vec::new();
        let mut offsets = vec![0u32];
        let mut corner_verts = Vec::new();
        for &f in &faces {
            for c in self.face(f as usize) {
                let v = self.corner_verts[c] as usize;
                if used[v] == u32::MAX {
                    used[v] = verts.len() as u32;
                    verts.push(v as u32);
                }
                corner_verts.push(used[v]);
                corners_from.push(c as u32);
            }
            offsets.push(corner_verts.len() as u32);
        }
        let positions = verts.iter().map(|&v| self.positions[v as usize]).collect();
        let layers = self
            .layers
            .iter()
            .map(|l| {
                let index = match l.domain {
                    Domain::Point => &verts,
                    Domain::Face => &faces,
                    Domain::Corner => &corners_from,
                };
                Layer { name: l.name.clone(), domain: l.domain, data: l.data.gather(index) }
            })
            .collect();
        Mesh { positions: Arc::new(positions), face_offsets: Arc::new(offsets), corner_verts: Arc::new(corner_verts), layers }
    }
}

#[cfg(test)]
mod tests {
    use super::*;

    #[test]
    fn append_fills_missing_layers_and_shifts_indices() {
        let mut a = Mesh::from_triangles(vec![[0.; 3], [1., 0., 0.], [0., 1., 0.]], &[[0, 1, 2]]);
        a.set_layer("part", Domain::Face, Data::U32(Arc::new(vec![7])));
        let mut b = Mesh::from_triangles(vec![[0., 0., 1.], [1., 0., 1.], [0., 1., 1.]], &[[0, 1, 2]]);
        b.set_layer("uv", Domain::Corner, Data::V2(Arc::new(vec![[1., 2.]; 3])));
        a.append(&b);
        assert_eq!(a.faces(), 2);
        assert_eq!(a.face_verts(1), &[3, 4, 5]);
        assert_eq!(a.u32s("part").unwrap(), &[7, 0]);
        assert_eq!(a.v2s("uv").unwrap().len(), 6);
        assert_eq!(a.v2s("uv").unwrap()[0], [0., 0.]);
        assert_eq!(a.v2s("uv").unwrap()[5], [1., 2.]);
    }

    #[test]
    fn mirror_flips_faces() {
        let mut m = Mesh::from_triangles(vec![[0.; 3], [1., 0., 0.], [0., 1., 0.]], &[[0, 1, 2]]);
        assert!(m.face_normal(0)[2] > 0.);
        m.transform(&Xf::scale([-1., 1., 1.]));
        assert!(m.face_normal(0)[2] > 0., "a mirrored face still faces +z");
    }
}
