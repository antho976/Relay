extern crate relay_art as rust;
extern crate self as relay_art;
pub use rust::*;
pub mod render {
    pub use rust::render::*;
    pub mod gpu {
        pub use rust::render::gpu::{name, Done, Job, card, pipes, load, shoot, store};
        pub fn film(job: &Job) -> Result<Done, String> { rust::render::gpu::film(job) }
    }
}
#[path = "gpu.rs"]
mod sets;
