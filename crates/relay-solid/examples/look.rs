//! Draws a model with no window, to look at it and to time it:
//! `cargo run --release -p relay-solid --example look -- OUT.png [WIDTH HEIGHT] < model.json`.
//! With `LOOK_FILE` a `.glb` or `.stl` is drawn with it, `LOOK_CLIPS` (files with commas between)
//! the clips put into it first, and `LOOK_AT` (`clip 1.25`) when it is seen. `LOOK_TIMES` says
//! what each step took, and `LOOK_WRITE` is where the model goes as a `.glb`, its units centimetres;
//! `LOOK_JOINED` where the file goes with its clips in it.

use relay_solid::{draw, join, read, write, Camera, Mesh, Shot, Sight};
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
    let file = std::env::var("LOOK_FILE").ok().map(|path| {
        let mut bytes = std::fs::read(path).expect("the file");
        if let Ok(clips) = std::env::var("LOOK_CLIPS") {
            let clips: Vec<(String, Vec<u8>)> = clips.split(',').map(|path| (path.rsplit('/').next().unwrap_or(path).trim_end_matches(".glb").into(), std::fs::read(path).expect("a clip"))).collect();
            bytes = join(&bytes, &clips).expect("clips of this file");
            if let Ok(path) = std::env::var("LOOK_JOINED") {
                std::fs::write(path, &bytes).expect("a file written");
            }
            println!("joined: {} KiB in {:.1?}", bytes.len() / 1024, started.elapsed());
        }
        read(&bytes, &decode).expect("a 3D file")
    });
    let opened = started.elapsed();
    let mut mesh = Mesh::new(&model, file);
    let made = started.elapsed() - opened;
    let posed = std::env::var("LOOK_AT").ok().map(|at| {
        let (name, at) = at.rsplit_once(' ').expect("a clip and a time");
        let clip = mesh.clips().iter().position(|clip| clip.name == name).expect("a clip it has");
        (clip, at.parse::<f32>().expect("seconds"))
    });
    if let Ok(path) = std::env::var("LOOK_WRITE") {
        std::fs::write(path, write(&mesh, "Model", 0.01).0).expect("a file written");
    }
    let still = mesh;
    mesh = posed.map_or_else(|| still.posed(usize::MAX, 0.), |(clip, at)| still.posed(clip, at));
    let shot = |sight| Shot { size: [width as f32, height as f32], part: [0, 0, width, height], sight, lit: None, bgra: false };
    let first = Instant::now();
    let picture = draw(&mesh, &shot(Sight::of(&model)));
    let first = first.elapsed();
    if std::env::var_os("LOOK_TIMES").is_some() {
        println!("{} triangles, {} KiB; read {opened:.1?}, made {made:.1?}, first picture {first:.1?}", mesh.faces(), mesh.bytes() / 1024);
        println!("clips: {}", still.clips().iter().map(|clip| format!("{} {:.2} s", clip.name, clip.length)).collect::<Vec<_>>().join(", "));
        if let Some((clip, _)) = posed {
            let (spent, long) = (cpu(), still.clips()[clip].length);
            let (mut moved, mut took) = (Vec::new(), Vec::new());
            for i in 0..60 {
                let at = Instant::now();
                let mesh = still.posed(clip, long * i as f32 / 60.);
                moved.push(at.elapsed().as_secs_f64() * 1e3);
                std::hint::black_box(draw(&mesh, &shot(Sight::of(&model))));
                took.push(at.elapsed().as_secs_f64() * 1e3);
            }
            moved.sort_by(f64::total_cmp);
            took.sort_by(f64::total_cmp);
            println!("playing: {:.2} ms at the middle, {:.2} at worst, {:.2} of it moving; {:.2} ms of processor each", took[30], took[59], moved[30], (cpu() - spent) / 60.);
        }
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
