//! What a picture is asked for with (`c/ask`) beside `src/render/ask.rs`, mood.rs and sky.rs: each ask read by both, real and made up, the
//! same or refused in the same words; the lamps and the world of each set, bit for bit. Run by `c/against.sh ask`.

#[path = "c_render/c.rs"]
#[macro_use]
#[allow(dead_code)]
mod c;
// extern: image_webp
#[path = "c_render/parts.rs"]
#[allow(dead_code)]
mod parts;
#[path = "c_ask/look.rs"]
mod look;
#[path = "c_ask/jpeg.rs"]
mod jpeg;
#[path = "c_ask/read.rs"]
mod read;

#[test] fn asks_as_they_are_read() { read::made_up() }
#[test] fn asks_of_recipes() { read::real() }
#[test] fn lamps_of_a_set() { read::sets() }
#[test] fn materials_by_name() { look::names() }
#[test] fn materials_of_files() { look::files() }
#[test] fn what_an_ask_lays_over_them() { look::onto() }
#[test] fn jpegs() { jpeg::sound() }
#[test] fn jpegs_spoilt() { jpeg::spoilt() }
