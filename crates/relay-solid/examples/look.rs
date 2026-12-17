//! Draws a model with no window, to look at it and to time it:
//! `cargo run --release -p relay-solid --example look -- OUT.png [WIDTH HEIGHT] < model.json`.
//! With `LOOK_FILE` a `.glb` or `.stl` is drawn with it. `LOOK_TIMES` says what each step took.

use relay_solid::{draw, read, Camera, Mesh, Shot, Sight};
use std::time::Instant;

fn main() {
    let args: Vec<String> = std::env::args().skip(1).collect();
    let number = |i: usize, or: u32| args.get(i).and_then(|n| n.parse().ok()).unwrap_or(or);
    let (width, height) = (number(1, 800), number(2, 600));
    let model: relay_bus::design::model::Model = serde_json::from_reader(std::io::stdin()).expect("a model");
    if let Err(why) = model.check() {
        panic!("{why}");
    }
    let decode = |bytes: &[u8]| image::load_from_memory(bytes).ok().map(|i| { let i = i.to_rgba8(); (i.width(), i.height(), i.into_raw()) });
    let started = Instant::now();
    let file = std::env::var("LOOK_FILE").ok().map(|path| read(&std::fs::read(path).expect("the file"), &decode).expect("a 3D file"));
    let opened = started.elapsed();
    let mesh = Mesh::new(&model, file);
    let made = started.elapsed() - opened;
    let shot = |sight| Shot { size: [width as f32, height as f32], part: [0, 0, width, height], sight, lit: None, bgra: false };
    let first = Instant::now();
    let picture = draw(&mesh, &shot(Sight::of(&model)));
    let first = first.elapsed();
    if std::env::var_os("LOOK_TIMES").is_some() {
        println!("{} triangles, {} KiB; read {opened:.1?}, made {made:.1?}, first picture {first:.1?}", mesh.faces(), mesh.bytes() / 1024);
        for (name, flat) in [("turning", false), ("flat", true)] {
            let spent = cpu();
            let mut took: Vec<f64> = (0..60).map(|i| {
                let sight = if flat { Sight::Flat } else { Sight::Solid(Camera { turn: i as f32 * 6., tilt: 20. }) };
                let at = Instant::now();
                std::hint::black_box(draw(&mesh, &shot(sight)));
                at.elapsed().as_secs_f64() * 1e3
            }).collect();
            took.sort_by(f64::total_cmp);
            println!("{name}: {:.2} ms at the middle, {:.2} at worst; {:.2} ms of processor each", took[30], took[59], (cpu() - spent) / 60.);
        }
    }
    if let Some(out) = args.first() {
        image::save_buffer(out, &picture.pixels, picture.width, picture.height, image::ColorType::Rgba8).expect("a picture written");
    }
}

/// The processor time this process has taken, ms.
fn cpu() -> f64 {
    let stat = std::fs::read_to_string("/proc/self/schedstat").unwrap_or_default();
    let own: f64 = stat.split(' ').next().and_then(|n| n.parse().ok()).unwrap_or(0.);
    let stat = std::fs::read_to_string("/proc/self/stat").unwrap_or_default();
    let ticks: Vec<f64> = stat.rsplit(')').next().unwrap_or_default().split_whitespace().skip(11).take(2).filter_map(|n| n.parse().ok()).collect();
    ticks.iter().sum::<f64>().mul_add(10., 0.).max(own / 1e6)
}
