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
        if !mats.contains(&p.mat) {
            mats.push(p.mat.clone());
        }
    }
    mats
}

/// Each part's mesh, in order. A slot is looked up by the part's material.
pub fn part_meshes(asset: &AssetRecipe) -> Vec<Mesh> {
    let mats = slots(asset);
    asset
        .parts
        .par_iter()
        .enumerate()
        .map(|(i, p)| part_mesh(p, &asset.name, i as u32, mats.iter().position(|m| *m == p.mat).unwrap_or(0) as u32))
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

pub fn assemble(asset: &AssetRecipe) -> Assembled {
    let parts: Vec<std::sync::Arc<Mesh>> = part_meshes(asset).into_iter().map(std::sync::Arc::new).collect();
    Assembled { mesh: join(&parts), mats: slots(asset) }
}
