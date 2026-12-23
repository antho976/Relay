//! The flat mesh every art op works on (docs/ART.md, brief S of the 3D tool report).
//!
//! A [`Mesh`] is three arrays and some layers: `positions`, `face_offsets` (face `f` owns the
//! corners `face_offsets[f]..face_offsets[f + 1]`) and `corner_verts` (the vertex at each
//! corner), the same layout Blender's own mesh has had since 4.0. UVs, vertex colours, the part
//! a face came from and anything else are named [`Layer`]s typed by [`Domain`], so an op that
//! knows nothing about UVs still carries them. Every array sits behind an `Arc`: a clone for
//! the cache or an undo shares everything until one side writes.
//!
//! Edges are not stored. [`Mesh::edges`] builds them on demand by sorting one packed `u64` key
//! per corner (bob's method, and GAME-ART's), which is cache friendly and sorts in parallel,
//! and [`Mesh::report`] reads them for the checks an agent asks before it asks for a picture.

pub mod bvh;
mod edges;
pub mod math;
mod mesh;
mod report;
pub mod tri;
mod weld;
mod winding;

pub use edges::{EdgeKind, Edges};
pub use mesh::{Data, Domain, Layer, Mesh};
pub use report::Report;
pub use winding::Winding;
