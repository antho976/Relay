//! An asset's parts made into one mesh: each part built on its own thread, then joined in order.

use crate::recipe::AssetRecipe;
use crate::shapes::part_mesh;
use rayon::prelude::*;
use relay_mesh::Mesh;

/// An asset's parts joined, not yet finished: material slots by first use.
#[derive(Debug, Clone)]
pub struct Assembled {
    pub mesh: Mesh,
    pub mats: Vec<String>,
}

/// The material slots of an asset, in the order its parts first use them (as kit.py's `slot`).
pub fn slots(asset: &AssetRecipe) -> Vec<String> {
    let mut mats: Vec<String> = Vec::new();
    for p in &asset.parts {
        for m in std::iter::once(&p.mat).chain(&p.inside) {
            if !mats.contains(m) {
                mats.push(m.clone());
            }
        }
    }
    mats
}

/// The slots of a part's own faces and of those a cut made.
pub fn slot_of(mats: &[String], p: &crate::recipe::Part) -> [u32; 2] {
    let at = |n: &str| mats.iter().position(|m| m == n).unwrap_or(0) as u32;
    [at(&p.mat), at(p.inside.as_ref().unwrap_or(&p.mat))]
}

/// Each part's mesh, in order. A slot is looked up by the part's material.
pub fn part_meshes(asset: &AssetRecipe, files: &crate::solid::Files) -> Result<Vec<Mesh>, String> {
    let mats = slots(asset);
    asset
        .parts
        .par_iter()
        .enumerate()
        .map(|(i, p)| { let [s, n] = slot_of(&mats, p); part_mesh(p, &asset.name, i as u32, s, n, files) })
        .collect()
}

pub fn join<M: std::ops::Deref<Target = Mesh>>(parts: &[M]) -> Mesh {
    let mut out = Mesh::new();
    // Reserve once: appending grows each array otherwise.
    let (v, f, c) = parts.iter().fold((0, 0, 0), |(v, f, c), m| (v + m.vertices(), f + m.faces(), c + m.corners()));
    std::sync::Arc::make_mut(&mut out.positions).reserve(v);
    std::sync::Arc::make_mut(&mut out.face_offsets).reserve(f);
    std::sync::Arc::make_mut(&mut out.corner_verts).reserve(c);
    for p in parts {
        out.append(p);
    }
    out
}

pub fn assemble(asset: &AssetRecipe) -> Result<Assembled, String> {
    let parts: Vec<std::sync::Arc<Mesh>> = part_meshes(asset, &Default::default())?.into_iter().map(std::sync::Arc::new).collect();
    Ok(Assembled { mesh: join(&parts), mats: slots(asset) })
}
