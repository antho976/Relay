//! What goes about while the lens is open ([`crate::render::scene::Scene::over`]).

use crate::render::scene::Thing;
use relay_mesh::math::{len, sub};

/// Whether any point of a thing is ever `least` from where it is in the middle of the time.
pub(super) fn goes(at: &[&Thing], least: f32) -> bool {
    let mid = at[at.len() / 2];
    at.iter().any(|t| {
        let same = std::sync::Arc::ptr_eq(&t.mesh.positions, &mid.mesh.positions);
        if same && t.xf.0 == mid.xf.0 {
            return false;
        }
        t.mesh.positions.iter().zip(mid.mesh.positions.iter()).any(|(a, b)| len(sub(t.xf.point(*a), mid.xf.point(*b))) > least)
    })
}
