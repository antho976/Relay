//! The colour paint has at a few places of a surface, told without painting it: hair that grows there is of that colour.

use super::field::{Batch, Field, Scene};
use super::paint::{colour, cover, frames};
use super::{Layer, Mat};
use rayon::prelude::*;
use relay_mesh::math::V3;
use relay_mesh::Mesh;

/// What only rays and heights tell: not known here, and a shade at most.
fn asks_round(f: &Field) -> bool {
    let mut any = false;
    f.each(&mut |x| any |= matches!(x, Field::Ao(_) | Field::Edge(_) | Field::Cavity(_) | Field::Thin(_) | Field::Proud(_) | Field::Beside { .. } | Field::Raised { .. } | Field::Sunk { .. }));
    any
}

#[allow(clippy::field_reassign_with_default)] // Some of its fields are its own.
/// A material's colour, linear, at each place whose surface faces so. `part`: the part of the model they are on.
pub fn at(mat: &Mat, m: &Mesh, part: u32, places: &[(V3, V3)]) -> Vec<V3> {
    let layers: Vec<&Layer> = mat.layers.iter().filter(|l| l.color.is_some() && !l.mask.as_ref().is_some_and(asks_round)).collect();
    let scene = Scene { frames: frames(m), ..Default::default() };
    places.par_chunks(256).flat_map_iter(|p| {
        // As fine as a hair is: every pattern shows.
        let mut b = Batch::default();
        b.px = 1e-4;
        for (i, (p, n)) in p.iter().enumerate() {
            b.p.push(*p);
            b.n.push(*n);
            b.flat.push([p[0], p[2]]);
            b.uv.push([0.5; 2]);
            b.part.push(part);
            b.at.push(i as u32);
        }
        let (mut col, mut m, mut v, mut c) = (vec![[0.21f32; 3]; p.len()], Vec::new(), Vec::new(), Vec::new());
        for l in &layers {
            let Some(paint) = &l.color else { continue };
            if !cover(l, &b, &scene, &mut m) { continue }
            colour(paint, &b, &scene, &mut v, &mut c);
            for ((o, c), m) in col.iter_mut().zip(&c).zip(&m) { *o = std::array::from_fn(|k| o[k] + (if l.multiply { o[k] * c[k] } else { c[k] } - o[k]) * m) }
        }
        col
    }).collect()
}
