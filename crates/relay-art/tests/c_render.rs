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
