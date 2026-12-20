use crate::Mesh;
use rayon::prelude::*;

/// How many faces meet at an edge, and whether they agree on which way it runs.
#[derive(Debug, Clone, Copy, PartialEq, Eq)]
pub enum EdgeKind {
    /// One face: a hole's rim, or the edge of an open sheet.
    Open,
    /// Two faces running it in opposite directions, as on a closed surface.
    Manifold,
    /// Two faces running it the same way: one of them is turned inside out.
    Flipped,
    /// Three or more faces.
    NonManifold,
    /// Both ends are the same vertex.
    Degenerate,
}

/// Every edge of a mesh, built once by sorting one packed `u64` key per corner.
#[derive(Debug, Clone, Default)]
pub struct Edges {
    /// The two vertices, smaller first.
    pub verts: Vec<[u32; 2]>,
    /// Edge `e`'s corners are `corners[start[e]..start[e + 1]]`.
    pub start: Vec<u32>,
    /// Corners whose outgoing edge (to the next corner of its face) is this edge.
    pub corners: Vec<u32>,
    /// The face each corner of the mesh belongs to.
    pub corner_face: Vec<u32>,
    /// The edge leaving each corner of the mesh.
    pub corner_edge: Vec<u32>,
}

#[inline]
fn key(a: u32, b: u32) -> u64 {
    let (lo, hi) = if a < b { (a, b) } else { (b, a) };
    ((lo as u64) << 32) | hi as u64
}

impl Edges {
    pub fn new(mesh: &Mesh) -> Edges {
        let faces = mesh.faces();
        let corners = mesh.corners();
        let mut corner_face = vec![0u32; corners];
        let mut next = vec![0u32; corners];
        for f in 0..faces {
            let r = mesh.face(f);
            for c in r.clone() {
                corner_face[c] = f as u32;
                next[c] = if c + 1 == r.end { r.start as u32 } else { c as u32 + 1 };
            }
        }
        let cv = &mesh.corner_verts;
        let mut keyed: Vec<(u64, u32)> = (0..corners as u32).into_par_iter().map(|c| (key(cv[c as usize], cv[next[c as usize] as usize]), c)).collect();
        if keyed.len() > 50_000 {
            keyed.par_sort_unstable();
        } else {
            keyed.sort_unstable();
        }
        let mut verts = Vec::new();
        let mut start = Vec::new();
        let mut corner_edge = vec![0u32; corners];
        let mut sorted_corners = Vec::with_capacity(corners);
        let mut last = u64::MAX;
        for (i, &(k, c)) in keyed.iter().enumerate() {
            if k != last {
                start.push(i as u32);
                verts.push([(k >> 32) as u32, k as u32]);
                last = k;
            }
            corner_edge[c as usize] = verts.len() as u32 - 1;
            sorted_corners.push(c);
        }
        start.push(keyed.len() as u32);
        Edges { verts, start, corners: sorted_corners, corner_face, corner_edge }
    }

    pub fn len(&self) -> usize {
        self.verts.len()
    }

    pub fn is_empty(&self) -> bool {
        self.verts.is_empty()
    }

    pub fn corners_of(&self, e: usize) -> &[u32] {
        &self.corners[self.start[e] as usize..self.start[e + 1] as usize]
    }

    pub fn kind(&self, mesh: &Mesh, e: usize) -> EdgeKind {
        let [a, b] = self.verts[e];
        if a == b {
            return EdgeKind::Degenerate;
        }
        let cs = self.corners_of(e);
        match cs.len() {
            1 => EdgeKind::Open,
            2 => {
                // Opposite directions when the starting vertices differ.
                let s0 = mesh.corner_verts[cs[0] as usize];
                let s1 = mesh.corner_verts[cs[1] as usize];
                if s0 != s1 { EdgeKind::Manifold } else { EdgeKind::Flipped }
            }
            _ => EdgeKind::NonManifold,
        }
    }

    /// The faces on either side of a two-sided edge.
    pub fn twin_faces(&self, e: usize) -> Option<(u32, u32)> {
        let cs = self.corners_of(e);
        (cs.len() == 2).then(|| (self.corner_face[cs[0] as usize], self.corner_face[cs[1] as usize]))
    }
}
