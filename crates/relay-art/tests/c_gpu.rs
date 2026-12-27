//! The pictures of tests/gpu.rs by the graphics card, asked of `src/render/gpu` and of the C in `c/gpu`: bit for bit. One at a time.
// extern: wgpu
extern crate relay_art as rust;
extern crate self as relay_art;
pub use rust::*;
pub mod render {
    pub use rust::render::*;
    pub mod gpu {
        pub use rust::render::gpu::{name, Done, Job, card, pipes, load, shoot, store};
        pub fn film(job: &Job) -> Result<Done, String> { crate::both::film(job) }
    }
    // The processor has no part in this: tests/gpu.rs holds the card to it, and gets here what the card drew a moment ago.
    pub mod shoot {
        pub use rust::render::shoot::*;
        pub fn develop(scene: &super::scene::Scene, eye: &super::eye::Eye, shot: &Shot, glow: bool) -> Film { if !glow { return rust::render::shoot::develop(scene, eye, shot, glow) } crate::both::LAST.lock().unwrap().clone() }
    }
    pub mod pool { pub fn fill(_: &mut super::scene::Scene, _: &super::eye::Eye, _: &super::shoot::Shot, _: relay_mesh::math::V3, _: f32) {} }
}
#[path = "c_render/c.rs"]
#[macro_use]
mod c;
#[path = "c_render/parts.rs"]
#[allow(dead_code)]
mod parts;
#[path = "c_render/scenes.rs"]
#[allow(dead_code)]
mod scenes;
#[path = "c_gpu/both.rs"]
mod both;
#[path = "gpu.rs"]
mod sets;

/// Runs last by its name: what the others held against each other.
#[test] fn zz_what_was_held() {
    use std::sync::atomic::Ordering::Relaxed;
    println!("{} pictures drawn by both, {} refused by both in the same words, {} words of their lists, {} numbers of what came of them", both::DRAWN.load(Relaxed) - both::REFUSED.load(Relaxed), both::REFUSED.load(Relaxed), both::LISTED.load(Relaxed), c::held_by_all());
}
