//! The pictures of tests/gpu.rs by the graphics card, asked of `src/render/gpu` and of the C in `c/gpu`: bit for bit. One at a time.
// extern: wgpu
extern crate relay_art as rust;
extern crate self as relay_art;
pub use rust::*;
#[path = "../src/render"]
#[allow(dead_code, unused_imports)]
pub mod render {
    pub use rust::render::*;
    pub mod gpu {
        pub use rust::render::gpu::{name, CARD, Done, Job, card, pipes, load, shoot, store};
        pub fn film(job: &Job) -> Result<Done, String> { crate::both::film(job) }
    }
    // The processor has no part in this: tests/gpu.rs holds the card to it, and gets here what the card drew a moment ago.
    pub mod shoot {
        pub use rust::render::shoot::*;
        pub fn develop(scene: &super::scene::Scene, eye: &super::eye::Eye, shot: &Shot, glow: bool) -> Film {
            let last = crate::both::LAST.lock().unwrap().clone();
            if glow && last.size == shot.size.map(|s| s as usize) && crate::both::NOW.lock().unwrap().is_empty() { return last }
            crate::both::BY_HAND.fetch_add(1, std::sync::atomic::Ordering::Relaxed);
            rust::render::shoot::develop(scene, eye, shot, glow)
        }
    }
    pub mod pool { pub fn fill(_: &mut super::scene::Scene, _: &super::eye::Eye, _: &super::shoot::Shot, _: relay_mesh::math::V3, _: f32) {} }
    // As a picture is asked for: read once more, with this card in the place of the other.
    pub mod draw;
    pub mod calls;
    pub mod around;
    pub mod shaped;
}
pub mod service {
    pub use rust::service::*;
    pub struct Service(pub rust::service::Service);
    impl Service { pub fn read_recipe(root: &std::path::Path, rel: &str) -> Result<(std::path::PathBuf, String), serde_json::Value> { rust::service::Service::read_recipe(root, rel) } }
    impl std::ops::Deref for Service { type Target = rust::service::Service; fn deref(&self) -> &Self::Target { &self.0 } }
}
#[path = "c_gpu/asked.rs"]
mod asked;
#[test] fn asked_by_every_light_and_mood() { asked::moods() }
#[test] fn asked_under_every_sky() { asked::skies() }
#[test] fn asked_with_every_effect() { asked::effects() }
#[test] fn asked_of_the_recipes() { asked::recipes() }
#[test] fn asked_with_no_time_left() { asked::late() }
#[test] fn asked_for_films() { asked::films() }
#[path = "c_render/c.rs"]
#[macro_use]
mod c;
#[path = "c_render/parts.rs"]
#[allow(dead_code)]
mod parts;
#[path = "c_render/scenes.rs"]
#[allow(dead_code)]
mod scenes;
#[path = "c_gpu/made.rs"]
mod made;
#[test] fn made_up_scenes() { let n = |k, or| std::env::var(k).map_or(or, |v: String| v.parse().unwrap()); made::made_up(n("FROM", 0), n("TO", 60)) }
#[path = "c_gpu/lists.rs"]
mod lists;
#[path = "c_gpu/both.rs"]
mod both;
#[path = "gpu.rs"]
mod sets;

/// Runs last by its name: what the others held against each other.
#[test] fn zz_what_was_held() {
    use std::sync::atomic::Ordering::Relaxed;
    println!("{} pictures drawn by both, {} refused by both in the same words, {} words of their lists, {} numbers of what came of them; {} ms by the Rust and {} ms by the C; {} times other last bits of a shade or relief", both::DRAWN.load(Relaxed) - both::REFUSED.load(Relaxed), both::REFUSED.load(Relaxed), both::LISTED.load(Relaxed), c::held_by_all(), both::TOOK[0].load(Relaxed) / 1000, both::TOOK[1].load(Relaxed) / 1000, both::APART.load(Relaxed));
}
