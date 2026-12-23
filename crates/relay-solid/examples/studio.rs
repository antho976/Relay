//! Draws a `.glb` as the v5 window's Viewport does, with no window, to look at it and to time it:
//! `cargo run --release -p relay-solid --example studio -- MODEL.glb OUT.png [key=value ...]`.
//! Keys: `size=1200x1200`, `turn`, `tilt`, `near` (1 fits it, 2 is twice as large), `at=x,y,z`,
//! `mode` (lit, clay, wire, normals, checker, parts, colour, rough, metal, bones), `clip`, `time`, `light`,
//! `back` (dark, grey, light), `grid`, `person`, `flat`, `pick` (a part's number), `rounds`
//! (0 is the quick picture), and `bench=1`, which says what each step takes.

use relay_solid::studio::{Backdrop, Eye, Mode, Model, Studio, View, ENOUGH};
use std::time::Instant;

fn main() {
    let args: Vec<String> = std::env::args().skip(1).collect();
    let said = |key: &str| args.iter().find_map(|arg| arg.strip_prefix(key).and_then(|rest| rest.strip_prefix('=')));
    let number = |key: &str, or: f32| said(key).and_then(|n| n.parse().ok()).unwrap_or(or);
    let bytes = std::fs::read(&args[0]).expect("the file");
    let decode = |bytes: &[u8]| image::load_from_memory(bytes).ok().map(|i| { let i = i.to_rgba8(); (i.width(), i.height(), i.into_raw()) });
    let started = Instant::now();
    let model = Model::read(&bytes, &decode).expect("a model");
    let read = started.elapsed();
    let (wide, high) = said("size").and_then(|s| s.split_once('x')).map_or((1200, 1200), |(w, h)| (w.parse().unwrap(), h.parse().unwrap()));
    let mut studio = Studio::new();
    let mut view = View::new(Eye { turn: 0., tilt: 0., far: 1., at: [0.; 3], flat: false });
    view.pose = said("clip").map(|name| (model.clips().iter().position(|clip| clip.name == name).expect("a clip it has"), number("time", 0.)));
    (view.grid, view.person) = (said("grid").is_some(), said("person").is_some());
    (view.eye.turn, view.eye.tilt, view.eye.flat) = (number("turn", 28.), number("tilt", 12.), said("flat").is_some());
    view.eye = studio.fit(&model, &view, wide, high);
    view.eye.far /= number("near", 1.);
    if let Some(at) = said("at") {
        at.split(',').zip(&mut view.eye.at).for_each(|(n, to)| *to = n.parse().unwrap());
    }
    view.light = view.eye.turn + number("light", 0.);
    view.mode = match said("mode").unwrap_or("lit") { "clay" => Mode::Clay, "wire" => Mode::Wire, "normals" => Mode::Normals, "checker" => Mode::Checker, "parts" => Mode::Parts, "colour" => Mode::Colour, "rough" => Mode::Rough, "metal" => Mode::Metal, "bones" => Mode::Bones, _ => Mode::Lit };
    view.backdrop = match said("back").unwrap_or("dark") { "grey" => Backdrop::Grey, "light" => Backdrop::Light, _ => Backdrop::Dark };
    view.picked = said("pick").map(|n| n.parse().unwrap());
    view.accent = [0x7C, 0xA8, 0xFF];
    let rounds = number("rounds", ENOUGH as f32) as u32;
    let at = Instant::now();
    let mut seen = studio.quick(&model, &view, wide, high);
    let first = at.elapsed();
    let at = Instant::now();
    if rounds > 0 {
        for _ in 0..rounds {
            studio.refine(&model, &view, wide, high);
        }
        seen = studio.picture(&model).expect("a picture");
    }
    let refined = at.elapsed();
    let rgba: Vec<u8> = seen.pixels.as_chunks::<4>().0.iter().flat_map(|[b, g, r, a]| [*r, *g, *b, *a]).collect();
    image::save_buffer(&args[1], &rgba, wide, high, image::ColorType::Rgba8).expect("a picture written");
    let numbers = model.numbers();
    println!("{} triangles, {} corners, {} materials, {} bones, {} parts, {} KiB; read {read:.1?}, first picture {first:.1?}, {rounds} rounds {refined:.1?}, holds {} KiB", numbers.triangles, numbers.corners, numbers.materials, numbers.bones, model.parts().len(), model.bytes() / 1024, studio.bytes() / 1024);
    if said("bench").is_some() {
        // Turned a little each time, as a person drags it.
        let spent = cpu();
        let mut took: Vec<f64> = (0..120).map(|i| {
            view.eye.turn += 3.;
            view.light = view.eye.turn;
            if let Some((clip, _)) = view.pose {
                view.pose = Some((clip, model.clips()[clip].length * i as f32 / 120.));
            }
            let at = Instant::now();
            std::hint::black_box(studio.quick(&model, &view, wide, high));
            at.elapsed().as_secs_f64() * 1e3
        }).collect();
        let spent = (cpu() - spent) / 120.;
        took.sort_by(f64::total_cmp);
        println!("quick at {wide} by {high}: {:.1} ms at best, {:.1} in the middle, {:.1} at the 95th of 100; {spent:.0} ms of processor time each", took[0], took[60], took[114]);
    }
}

/// Milliseconds of processor time this program has used.
fn cpu() -> f64 {
    let stat = std::fs::read_to_string("/proc/self/stat").unwrap_or_default();
    let words: Vec<&str> = stat.rsplit(')').next().unwrap_or_default().split_whitespace().collect();
    [11, 12].iter().map(|i| words.get(*i).and_then(|n| n.parse::<f64>().ok()).unwrap_or(0.) * 10.).sum()
}
