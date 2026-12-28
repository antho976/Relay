//! Whole pictures in C (`c/ask/draw.c`) beside `src/render/draw.rs`: every ask drawn by both, bit for bit, and told of in the same words.
//! `ONLY=<words>` asks only those that have them. Run by `c/against.sh draw`.

#[path = "c_render/c.rs"]
#[macro_use]
#[allow(dead_code)]
mod c;
#[path = "c_render/parts.rs"]
#[allow(dead_code)]
mod parts;
#[path = "c_render/scenes.rs"]
#[allow(dead_code)]
mod scenes;
#[path = "c_render/hairs.rs"]
#[allow(dead_code)]
mod hairs;
#[path = "c_gpu/lists.rs"]
mod lists;
#[path = "c_draw/convert.rs"]
mod convert;
#[path = "c_draw/held.rs"]
mod held;
#[path = "c_draw/asked.rs"]
mod asked;
#[path = "c_draw/things.rs"]
mod things;
#[allow(unused_imports)]
use relay_art::*;
#[path = "../src/render"]
#[allow(dead_code, unused_imports)]
mod render {
    pub use relay_art::render::*;
    pub mod draw { pub use crate::held::draw; pub use relay_art::render::draw::*; }
    pub mod calls;
}
mod service {
    pub use relay_art::service::{fail, inside, write_atomic};
    pub struct Service(pub relay_art::service::Service);
    impl Service { pub fn read_recipe(root: &std::path::Path, rel: &str) -> Result<(std::path::PathBuf, String), serde_json::Value> { relay_art::service::Service::read_recipe(root, rel) } }
    impl std::ops::Deref for Service { type Target = relay_art::service::Service; fn deref(&self) -> &Self::Target { &self.0 } }
}
#[test] fn pictures_by_every_light_and_mood() { asked::moods() }
#[test] fn every_option() { asked::options() }
#[test] fn pictures_with_smoke() { asked::smokes() }
#[test] fn pictures_under_every_sky() { asked::skies() }
#[test] fn pictures_with_every_effect() { asked::effects() }
#[test] fn pictures_of_the_recipes() { asked::recipes() }
#[test] fn pictures_with_hair() { asked::hairs() }
#[test] fn things_out_of_their_files() { things::files() }
#[test] fn things_out_of_made_up_files() { things::made_up() }
