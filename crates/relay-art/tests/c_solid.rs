//! Solids in C (`c/solid`) beside `src/shapes.rs`, `solid.rs`, `hull.rs`, `sculpt/`, `burst.rs` and `spill.rs`: on what the repository's
//! recipes make and on made up ones, bit for bit. `c/against.sh solid`; how long each takes: `c/against.sh solid speed --ignored --nocapture`.

#[path = "c_solid/both.rs"]
mod both;
#[path = "c_solid/sculpted.rs"]
mod sculpted;

use both::{ask, give, hold, kind, List, Rng};
use rayon::prelude::*;
use relay_art::engine::Engine;
use relay_art::recipe::{Shape, Solid};
use relay_mesh::{Data, Domain, Mesh};
use std::collections::BTreeMap;
use std::sync::Arc;

/// Every shape of every recipe, with whose it is.
fn shapes() -> Vec<(String, Shape)> {
    let e = Engine::default();
    let mut all = vec![];
    let mut files: Vec<_> = std::fs::read_dir("recipes").unwrap().map(|f| f.unwrap().path()).filter(|p| p.extension().is_some_and(|x| x == "star")).collect();
    files.sort();
    for p in files {
        let file = p.file_name().unwrap().to_str().unwrap().to_string();
        let r = match e.recipe(&file, &std::fs::read_to_string(&p).unwrap()) { Ok(r) => r, Err(e) => { println!("{file}: {e}"); continue } };
        for a in &r.assets { for (i, p) in a.parts.iter().enumerate() { all.push((format!("{file}, {} part {i}", a.name), p.shape.clone())) } }
        for f in &r.figures { for (i, p) in f.parts.iter().enumerate() { all.push((format!("{file}, {} worn {i}", f.name), p.part.shape.clone())) } }
    }
    all
}

/// What is left to be told apart: how many of a kind were held against each other, and what went wrong, some of each.
fn tell(done: Vec<(String, Result<usize, String>)>) {
    let mut by: BTreeMap<String, (usize, usize)> = BTreeMap::new();
    let mut bad: BTreeMap<String, Vec<String>> = BTreeMap::new();
    for (name, r) in done {
        match r {
            Ok(n) => { let k = by.entry(name.split('|').next().unwrap().into()).or_default(); *k = (k.0 + 1, k.1 + n) }
            Err(e) => bad.entry(e.split(':').next().unwrap().into()).or_default().push(format!("{name}: {e}")),
        }
    }
    println!("{by:?}");
    for (k, l) in &bad { println!("== {k}: {} part", l.len()); l.iter().take(3).for_each(|e| println!("  {e}")); }
    assert!(bad.is_empty());
}

#[test]
fn what_the_recipes_ask_for() {
    // Cloth and models are the Rust's on both sides: only what is done to them is asked about.
    let files = Default::default();
    let skip = |s: &Solid| matches!(s, Solid::Sculpt(_) | Solid::File { .. } | Solid::Body(_));
    let mut all = shapes();
    println!("{} shapes", all.len());
    if let Ok(only) = std::env::var("ONLY") { all.retain(|(n, s)| n.contains(&only) || kind(s) == only) }
    all.retain(|(_, s)| !both::has(s, &skip) && !matches!(kind(s).as_str(), "Cloth" | "Model"));
    let done = all.par_iter().enumerate().map(|(i, (n, s))| (format!("{}|{n}", kind(s)), hold(s, &files, [1, 8][i % 2]))).collect();
    tell(done);
}

/// A made up basic shape.
fn basic(g: &mut Rng) -> Shape {
    let r = |g: &mut Rng, a: f64, b: f64| a + (b - a) * g.f() as f64;
    match g.next() % 7 {
        0 => Shape::Box { size: [r(g, 0.1, 2.), r(g, 0.1, 2.), r(g, 0.1, 2.)], bev: if g.next() % 2 == 0 { 0. } else { r(g, 0.001, 0.09) }, seg: 1 + g.next() % 5 },
        1 => {
            let n = 3 + g.next() % 12;
            let k = 1. / n as f64 * std::f64::consts::TAU;
            let mut outer: Vec<[f64; 2]> = (0..n).map(|i| { let (a, l) = (i as f64 * k, r(g, 0.4, 1.)); [l * a.cos(), l * a.sin()] }).collect();
            if g.next() % 2 == 0 { outer.reverse() }
            if g.next() % 3 == 0 { outer.push(outer[0]) }
            if g.next() % 3 == 0 { outer.insert(1, outer[1]) }
            let mut hole: Vec<[f64; 2]> = (0..4 + g.next() % 5).map(|i| { let a = i as f64 * 0.7; [0.1 * a.cos(), 0.1 * a.sin()] }).collect();
            if g.next() % 2 == 0 { hole.reverse() }
            Shape::Sheet { outer, holes: if g.next() % 2 == 0 { vec![hole] } else { vec![] }, t: r(g, 0.02, 0.5), bev: if g.next() % 2 == 0 { 0. } else { r(g, 0.001, 0.05) }, seg: 1 + g.next() % 4 }
        }
        2 => { let n = 2 + g.next() % 6; let mut prof: Vec<[f64; 2]> = (0..n).map(|i| [r(g, 0.1, 1.), i as f64 * 0.3]).collect(); prof.insert(0, [0., 0.]); prof.push([0., n as f64 * 0.3 - 0.3]); Shape::Lathe { prof, seg: 3 + g.next() % 30, rim: (0..g.next() % 3).collect(), inside: g.next() % 4 == 0 } }
        3 => { let n = 2 + g.next() % 7; let closed = n > 3 && g.next() % 3 == 0; Shape::Tube { pts: (0..n).map(|i| { let a = i as f64 * 0.8; [a.cos() * 2., a.sin() * 2., if closed { r(g, 0., 0.2) } else { a * 0.6 }] }).collect(), radii: (0..1 + g.next() % n).map(|_| r(g, 0.02, 0.3)).collect(), seg: 3 + g.next() % 12, cap: g.next() % 4 != 0, closed } }
        4 => { let n = 3 + g.next() % 7; let up = g.next() % 2 == 0; Shape::Loft { loops: (0..2 + g.next() % 4).map(|l| { let k = r(g, 0.3, 1.); (0..n).map(|i| { let a = i as f64 / n as f64 * std::f64::consts::TAU; [k * a.cos(), if up { k * a.sin() } else { -k * a.sin() }, l as f64 * 0.4] }).collect() }).collect(), cap: [g.next() % 5 != 0, g.next() % 5 != 0], wear: (0..g.next() % 3).collect() } }
        5 => { let m = both::mesh::sphere(2 + g.next() % 9, 0.7).triangulate(); let uvs = (g.next() % 2 == 0).then(|| m.positions.iter().map(|p| [p[0], p[2]]).collect()); Shape::Mesh { positions: m.positions.to_vec(), tris: m.tris().collect(), uvs } }
        _ => { let mut g = Rng(g.next()); let m = both::mesh::soup(1 + g.next() as usize % 30, g.next(), 0.5); Shape::Mesh { positions: m.positions.to_vec(), tris: m.tris().collect(), uvs: None } }
    }
}
fn solid(s: Solid) -> Shape { Shape::Solid(Box::new(s)) }
/// A step that cuts nothing, on a shape.
fn step(g: &mut Rng, of: Shape) -> Shape {
    let r = |g: &mut Rng, a: f64, b: f64| a + (b - a) * g.f() as f64;
    let axis = (g.next() % 3) as u8;
    solid(match g.next() % 9 {
        0 => Solid::Moved { of, xf: both::turned(g) },
        1 => Solid::Thicken { of, t: r(g, -0.1, 0.1) },
        2 => Solid::Smooth { of, steps: g.next() % 4, sharp: r(g, 20., 200.) },
        3 => Solid::Fewer { of, tris: g.next() % 60, error: 0. },
        4 => Solid::Fewer { of, tris: 0, error: r(g, 0.0001, 0.2) },
        5 => Solid::Dense { of, edge: r(g, 0.08, 1.) },
        6 | 7 => Solid::Warp { of, how: ["bend", "twist", "taper"][g.next() as usize % 3].into(), amount: r(g, 0.3, 200.), axis, from: (g.next() % 2 == 0).then(|| r(g, -0.3, 0.1)), to: (g.next() % 2 == 0).then(|| r(g, 0.05, 0.6)) },
        _ => Solid::Rough { of, amount: r(g, 0.001, 0.2), size: r(g, 0.05, 1.), seed: g.next() as u64 },
    })
}

#[test]
fn made_up_steps() {
    let files = Default::default();
    let done = (0..6000u32).into_par_iter().map(|i| {
        let mut g = Rng(i.wrapping_mul(2_654_435_761));
        let mut s = basic(&mut g);
        for _ in 0..g.next() % 5 { s = step(&mut g, s) }
        (format!("{}|made up {i}", kind(&s)), hold(&s, &files, [1, 8][i as usize % 2]))
    }).collect();
    tell(done);
}

/// A mesh with what a dressed one wears: a picture in pieces, stuffs, ways, marks.
fn dressed(g: &mut Rng) -> Mesh {
    let mut m = match g.next() % 4 {
        0 => both::mesh::sphere(4 + g.next() % 20, 0.7),
        1 => both::mesh::soup(1 + g.next() as usize % 200, g.next(), 0.8),
        _ => {
            let n = 6 + g.next() % 30;
            let at = |i: u32, j: u32| { let (x, y) = (i as f32 / n as f32, j as f32 / n as f32); [x, y, 0.05 * (x * 9.).sin() * (y * 7.).cos()] };
            let p = (0..=n).flat_map(|j| (0..=n).map(move |i| at(i, j))).collect();
            let t: Vec<[u32; 3]> = (0..n * n).flat_map(|k| { let a = k / n * (n + 1) + k % n; [[a, a + 1, a + n + 2], [a, a + n + 2, a + n + 1]] }).collect();
            Mesh::from_triangles(p, &t)
        }
    };
    let (points, faces) = (m.vertices(), m.faces());
    let cuts = 1 + g.next() % 4;
    let uv = (0..faces).flat_map(|f| { let v = m.face_verts(f).to_vec(); let c = v.iter().fold(0f32, |s, i| s + m.positions[*i as usize][0]) / v.len() as f32; let k = ((c + 1.) * cuts as f32) as u32 as f32 * 0.7; let m = &m; v.into_iter().map(move |i| { let p = m.positions[i as usize]; [p[0] * 0.3 + k, p[1]] }).collect::<Vec<_>>() }).collect();
    if g.next() % 8 != 0 { m.set_layer("uv", Domain::Corner, Data::V2(Arc::new(uv))) }
    if g.next() % 2 == 0 { m.set_layer("mat", Domain::Face, Data::U32(Arc::new((0..faces).map(|f| (f * 3 / faces.max(1)) as u32).collect()))) }
    if g.next() % 2 == 0 { m.set_layer("inner", Domain::Face, Data::F32(Arc::new((0..faces).map(|f| (f % 7 == 0) as u32 as f32).collect()))) }
    if g.next() % 3 == 0 { let by = [Domain::Point, Domain::Face, Domain::Corner][g.next() as usize % 3]; let n = match by { Domain::Point => points, Domain::Face => faces, _ => m.corners() }; m.set_layer("normal", by, Data::V3(Arc::new((0..n).map(|i| { let a = i as f32 * 0.3; [a.sin(), a.cos(), 0.] }).collect()))) }
    for k in ["mark:edge", "mark:low"] { if g.next() % 2 == 0 { let v = (0..points).map(|_| g.f()).collect(); m.set_layer(k, Domain::Point, Data::F32(Arc::new(v))) } }
    m
}

#[test]
fn thinned_in_every_way() {
    use relay_art::solid as r;
    let done = (0..4000u32).into_par_iter().map(|i| {
        let mut g = Rng(i.wrapping_mul(2_654_435_761));
        let m = dressed(&mut g);
        let k = give(&m);
        let (tris, error, t) = (g.next() as usize % (m.faces() * 2 + 2), g.f() * 0.1, [1, 8][i as usize % 2]);
        let which: Vec<u8> = (0..m.corners()).map(|_| (g.next() % 3 != 0) as u8).collect();
        let many = m.triangulate().vertices();
        let poses: Vec<Vec<[f32; 3]>> = (0..1 + g.next() % 12).map(|_| { let by = g.f(); m.positions.iter().take(many).map(|p| [p[0], p[1] * (1. - by), p[2] + (p[0] * 20.).sin() * by * 0.2]).collect() }).collect();
        let lists: Vec<List<[f32; 3]>> = poses.iter().map(|p| List::of(p)).collect();
        let (what, x) = match i % 8 {
            0 => ("fewer", unsafe { ask(|a, o| both::solid_fewer(a, &k.m, tris, error, o), &r::fewer(&m, tris, error)) }),
            1 => ("sewn", unsafe { ask(|a, o| both::solid_fewer_sewn(a, &k.m, tris, o), &r::fewer_sewn(&m, tris)) }),
            2 => ("posed", unsafe { ask(|a, o| both::solid_fewer_posed(a, &k.m, tris, lists.as_ptr(), lists.len(), i % 16 == 2, o), &r::fewer_posed(&m, tris, &poses, i % 16 == 2)) }),
            3 => ("flat", unsafe { ask(|a, o| both::solid_fewer_flat(a, &k.m, tris, o), &r::fewer_flat(&m, tris)) }),
            4 => ("turned", unsafe { ask(|a, o| both::solid_fewer_turned(a, &k.m, error, o), &r::fewer_turned(&m, error)) }),
            5 => ("of", unsafe { ask(|a, o| both::solid_fewer_of(a, &k.m, List::of(&which), error, o), &r::fewer_of(&m, &|f| which[f] != 0, error)) }),
            6 => { let t = m.triangulate(); let k = give(&t); ("thin", ask(|a, o| unsafe { *o = both::net_thin(a, &k.m, tris, i % 16 == 6, 8); std::ptr::null() }, &Ok(relay_art::sculpt::net::thin(&t, tris, i % 16 == 6)))) }
            _ => {
                let mut to = both::mesh::sphere(6, 0.5);
                let to_c = give(&to);
                relay_art::sculpt::net::carry(&[&m, &m], &mut to, error * 5.);
                ("carry", ask(|a, o| unsafe { *o = both::mesh_copy(a, &to_c.m); both::net_carry(a, [&k.m as *const _; 2].as_ptr(), 2, o, error * 5., t); std::ptr::null() }, &Ok(to)))
            }
        };
        (format!("{what}|{i}"), x.map_err(|e| format!("{what}: {e}")))
    }).collect();
    tell(done);
}
