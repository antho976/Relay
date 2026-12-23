//! A model shown as a game would light it, for a person to look round: metal that mirrors a
//! studio, pictures, bumps and glass, the shadow it throws, its clips, and the same model as clay,
//! wires, parts or bones.
//!
//! [`Model::read`] reads a `.glb` with all its materials, and a [`Studio`] draws it from a
//! [`View`]. [`Studio::quick`] is one picture made fast, for a model that is being turned;
//! [`Studio::refine`] draws the same view again from a little beside and lit a little differently
//! each time, and [`Studio::picture`] is all of those together: smooth edges, soft shadows, and
//! dark where little light gets in. Once refined there is nothing left to do, and nothing runs.
//!
//! The rest of this crate draws a design's models, small and many; this draws one, large. They
//! share how a file is read and how its bones move.

mod fill;
mod frame;
mod light;
mod marks;
mod model;
mod scene;
#[cfg(test)]
mod tests;

pub use frame::{Backdrop, Eye, Hit, Mode, Pin, Seen, Studio, View, ENOUGH};
pub use model::{Decode, Model, Numbers, Part, Spot};

/// The steps of the grid under a model of this size, in metres.
pub fn grid_step(size: f32) -> f32 {
    marks::step(size)
}
