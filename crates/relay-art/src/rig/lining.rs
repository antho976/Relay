//! The inner side of cloth with a thickness. It hangs on the same bones as the outer one, a millimetre behind it; where cloth swings
//! hard it is turned further than its bones say and the lining comes out over it. A game does not draw a face from behind,
//! so there nothing of that shows, if the material has one side; pictures made here leave out what a game would.

use super::Figure;
use rayon::prelude::*;
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{add, cross, dot, len, mul, sub, unit, V3};
use relay_mesh::Mesh;

/// How far out a lining comes at most, metres.
const FAR: f32 = 0.008;

/// Whether all the cloth there is of a material has a lining: then one side of it is enough.
pub fn lined(f: &Figure, mat: &str) -> bool {
    let (Some(worn), Some(mats)) = (f.mesh.u32s("worn"), f.mesh.u32s("mat")) else { return false };
    let Some(k) = f.mats.iter().position(|m| m == mat) else { return false };
    let mut of = std::collections::BTreeMap::new();
    worn.iter().zip(mats).filter(|(w, m)| **w > 0 && **m as usize == k).for_each(|(w, _)| *of.entry(w / 2).or_insert(false) |= w % 2 == 1);
    !of.is_empty() && of.values().all(|x| *x)
}

/// The faces of a lining that are outside of their own garment where a pose has them.
pub fn out(f: &Figure, at: &[V3]) -> Vec<usize> {
    let Some(worn) = f.mesh.u32s("worn").filter(|w| w.iter().any(|w| w % 2 == 1)) else { return Vec::new() };
    let tris: Vec<[u32; 3]> = f.mesh.tris().collect();
    let way = |t: &[V3; 3]| unit(cross(sub(t[1], t[0]), sub(t[2], t[0])));
    let place = |t: usize| tris[t].map(|v| at[v as usize]);
    let mut all: Vec<usize> = (1..=worn.iter().max().map_or(0, |w| w / 2)).flat_map(|g| {
        let own: Vec<[V3; 3]> = (0..tris.len()).filter(|t| worn[*t] == g * 2).map(place).collect();
        if own.is_empty() { return Vec::new() }
        let tree = Bvh::new(own);
        (0..tris.len()).into_par_iter().with_min_len(512).filter(|t| worn[*t] == g * 2 + 1).filter(|t| {
            let p = place(*t);
            let (n, mid) = (way(&p), mul(add(add(p[0], p[1]), p[2]), 1. / 3.));
            if len(n) < 0.5 { return false }
            // Its own outer side in front of a face that looks inward: it is on the wrong side of that.
            std::iter::once(mid).chain(p.iter().map(|q| add(mul(mid, 0.1), mul(*q, 0.9)))).any(|q| tree.ray(q, n, FAR).is_some_and(|h| dot(way(&tree.triangles()[h.tri as usize]), n) < 0.))
        }).collect()
    }).collect();
    all.sort_unstable();
    all
}

/// A figure as a clip has it, without what a game would not draw of it: those faces are drawn together to nothing, so it has as
/// many of them at every moment.
pub fn posed(f: &Figure, pose: &[super::Trs], amounts: &[f32]) -> Mesh {
    let m = f.posed_mesh(pose, amounts);
    let gone = out(f, &m.positions);
    if gone.is_empty() { return m }
    let mut verts = m.corner_verts.to_vec();
    for t in gone { verts[t * 3 + 1] = verts[t * 3]; verts[t * 3 + 2] = verts[t * 3] }
    Mesh { corner_verts: std::sync::Arc::new(verts), ..m }
}
