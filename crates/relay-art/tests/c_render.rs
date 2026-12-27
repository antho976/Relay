//! The picture maker in C (`c/render`) beside `src/render`: bit for bit.
//! How long a picture takes: `c/against.sh render speed --ignored --nocapture`.

#[path = "c_render/c.rs"]
#[macro_use]
mod c;
#[path = "c_render/parts.rs"]
mod parts;

fn run(what: &str, f: fn()) { f(); println!("{what}: {} numbers held against each other", c::held()) }

#[test] fn eyes_and_the_numbers_of_a_path() { run("eyes", parts::eyes) }
#[test] fn what_light_does_at_a_surface() { run("surfaces", parts::surfaces) }
#[test] fn each_light() { run("lights", parts::lights) }
#[test] fn the_world_all_round() { run("worlds", parts::worlds) }
#[test] fn many_lamps() { run("lamps", parts::lamps) }
#[test] fn what_things_are_made_of() { run("materials", parts::materials) }
#[test] fn light_in_files() { run("files", parts::files) }
#[path = "c_render/scenes.rs"]
mod scenes;
#[test] fn made_up_scenes() { run("made-up scenes", || scenes::made_up(0, 60)) }
#[test] fn a_picture_by_bands() { run("bands", scenes::bands) }

// ------------------------------------------------------------------ as they are asked for
#[path = "c_render/asked.rs"]
mod asked;
#[allow(unused_imports)]
use relay_art::*;
#[path = "../src/render"]
#[allow(dead_code, unused_imports)]
mod render {
    pub use relay_art::render::*;
    pub mod scene { pub use crate::scenes::Both as Scene; pub use relay_art::render::scene::{cast, Catch, Thing}; }
    pub mod shoot { pub use crate::asked::develop; pub use relay_art::render::shoot::{Film, Print, Shot, Tone}; }
    pub mod draw;
    pub mod calls;
    pub mod around;
    pub mod shaped;
}
mod service {
    pub use relay_art::service::{fail, inside, write_atomic};
    pub struct Service(pub relay_art::service::Service);
    impl Service { pub fn read_recipe(root: &std::path::Path, rel: &str) -> Result<(std::path::PathBuf, String), serde_json::Value> { relay_art::service::Service::read_recipe(root, rel) } }
    impl std::ops::Deref for Service { type Target = relay_art::service::Service; fn deref(&self) -> &Self::Target { &self.0 } }
}
fn asked_for(what: &str, f: fn()) { f(); println!("{what}: {} numbers held against each other", c::held_by_all()) }
#[test] fn pictures_by_every_light_and_mood() { asked_for("moods", asked::moods) }
#[test] fn pictures_under_every_sky() { asked_for("skies", asked::skies) }
#[test] fn pictures_with_every_effect() { asked_for("effects", asked::effects) }
#[test] fn pictures_of_the_recipes() { asked_for("recipes", asked::recipes) }
#[path = "c_render/moods.rs"]
mod moods;
#[test] fn the_air_and_the_last_touch() { run("moods", moods::moods) }
#[path = "c_render/skies.rs"]
mod skies;
#[test] fn weather_of_every_kind() { run("weather", skies::skies) }
#[test] #[ignore] fn speed() { scenes::speed(); skies::speed(); hairs::speed() }
#[test] fn the_air_of_a_wide_view() { run("wide views", skies::wide) }
#[path = "c_render/hairs.rs"]
mod hairs;
#[test] fn hair_by_the_strand() { run("hair", hairs::hairs) }
#[path = "c_render/covers.rs"]
mod covers;
#[test] fn covers_on_a_surface() { run("covers", covers::covers) }
#[test] fn skies_told_to_an_engine() { run("skies told", skies::aloft) }
#[path = "c_render/rests.rs"]
mod rests;
#[test] fn things_put_down_and_times_told() { run("put down", rests::rests) }
#[test] fn fine_tiles_of_a_material() { run("fine tiles", covers::grains) }
