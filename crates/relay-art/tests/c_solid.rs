//! Solids in C (`c/solid`) beside `src/shapes.rs`, `solid.rs`, `hull.rs`, `sculpt/`, `burst.rs` and `spill.rs`: on what the repository's
//! recipes make and on made up ones, bit for bit. `c/against.sh solid`; how long each takes: `c/against.sh solid speed --ignored --nocapture`.

#[path = "c_solid/both.rs"]
mod both;
#[path = "c_solid/rest.rs"]
mod rest;
#[path = "c_solid/shop.rs"]
mod shop;
#[path = "c_solid/sculpted.rs"]
mod sculpted;

use both::{ask, give, hold, kind, List, Rng};
use rayon::prelude::*;
use relay_art::engine::Engine;
use relay_art::recipe::{Sculpt, Shape, Solid, Step};
use relay_art::tex::field::Field;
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
    let skip = |s: &Solid| matches!(s, Solid::File { .. } | Solid::Body(_));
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

/// A made up closed thing somewhere about the middle, now and then one that is not closed or lies in itself, and now and then on whole
/// numbers, where faces and edges of two fall on each other.
fn closed(g: &mut Rng) -> Shape {
    let r = |g: &mut Rng, a: f64, b: f64| a + (b - a) * g.f() as f64;
    let s = match g.next() % 8 {
        0..=2 => { let k = |g: &mut Rng| (1 + g.next() % 4) as f64 * 0.25; Shape::Box { size: [k(g), k(g), k(g)], bev: 0., seg: 1 } }
        3 => Shape::Box { size: [r(g, 0.1, 2.), r(g, 0.1, 2.), r(g, 0.1, 2.)], bev: r(g, 0.01, 0.05), seg: 2 },
        4 => { let n = 3 + g.next() % 14; Shape::Lathe { prof: vec![[0., 0.], [0.5, 0.], [r(g, 0.1, 0.8), 0.5], [0.25, 1.], [0., 1.]], seg: n, rim: vec![], inside: false } }
        5 => { let m = both::mesh::sphere(3 + g.next() % 9, 0.7).triangulate(); Shape::Mesh { positions: m.positions.to_vec(), tris: m.tris().collect(), uvs: None } }
        _ => basic(g),
    };
    let xf = match g.next() % 5 {
        0 => return s,
        1..=2 => relay_mesh::math::Xf::translate([0; 3].map(|_| (g.next() % 5) as f64 * 0.25 - 0.5)),
        3 => relay_mesh::math::Xf::at_rot([0; 3].map(|_| (g.next() % 5) as f64 * 0.25 - 0.5), [0., 0., (g.next() % 8) as f64 * 45.]),
        _ => both::turned(g),
    };
    solid(Solid::Moved { of: s, xf })
}

#[test]
fn made_up_cuts() {
    let files = Default::default();
    let n = std::env::var("MANY").ok().and_then(|n| n.parse().ok()).unwrap_or(3000u32);
    let done = (0..n).into_par_iter().map(|i| {
        let mut g = Rng(i.wrapping_mul(2_654_435_761) ^ 77);
        let of = closed(&mut g);
        let with = (0..1 + g.next() % 4).map(|_| closed(&mut g)).collect();
        let mut s = solid(Solid::Mix { of, how: ["cut", "join", "keep"][g.next() as usize % 3].into(), with });
        if g.next() % 4 == 0 { s = solid(Solid::Mix { of: s, how: ["cut", "join"][g.next() as usize % 2].into(), with: vec![closed(&mut g)] }) }
        if g.next() % 6 == 0 { s = solid(Solid::Bevel { of: s, r: 0.01 + 0.03 * g.f() as f64, seg: 1 + g.next() % 3, sharp: 30., within: None }) }
        let x = std::panic::catch_unwind(|| hold(&s, &files, [1, 8][i as usize % 2]));
        (format!("{}|made up {i}", kind(&s)), x.unwrap_or_else(|_| Err("panic: the Rust's".into())))
    }).collect();
    tell(done);
}

#[test]
fn bodies_in_a_shop() {
    let files = Default::default();
    let n = std::env::var("MANY").ok().and_then(|n| n.parse().ok()).unwrap_or(1500u32);
    let done = (0..n).into_par_iter().map(|i| {
        let mut g = Rng(i.wrapping_mul(2_654_435_761) ^ 991);
        let of: Vec<Mesh> = (0..2 + g.next() % 3).filter_map(|_| {
            let mut m = relay_art::shapes::shape_mesh(&closed(&mut g), &files).ok()?;
            match g.next() % 12 {
                0 => m = shop::heap(&mut g),
                1 => { let o = relay_art::shapes::shape_mesh(&closed(&mut g), &files).ok()?; m = m.triangulate(); m.append(&o.triangulate()) }   // two in one mesh, that may touch
                2 => { let f = g.next() as usize % m.faces(); let t: Vec<[u32; 3]> = m.triangulate().tris().enumerate().filter(|(k, _)| *k != f).map(|(_, t)| t).collect(); m = Mesh::from_triangles(m.positions.to_vec(), &t) }
                _ => {}
            }
            Some(m)
        }).collect();
        let x = std::panic::catch_unwind(move || shop::made(&mut g, &of));
        (format!("shop|{i}"), x.unwrap_or_else(|_| Err("panic: the Rust's".into())))
    }).collect();
    tell(done);
}

fn many(n: u32) -> u32 { std::env::var("MANY").ok().and_then(|n| n.parse().ok()).unwrap_or(n) }
fn safe(f: impl FnOnce() -> Result<usize, String>) -> Result<usize, String> {
    std::panic::catch_unwind(std::panic::AssertUnwindSafe(f)).unwrap_or_else(|_| Err("panic: the Rust's".into())) }

#[test]
fn hulls_of_points() {
    tell((0..many(200)).into_par_iter().map(|i| { let mut g = Rng(i.wrapping_mul(2_654_435_761) ^ 5); let p = rest::points(&mut g); { let t = std::time::Instant::now(); let x = safe(|| rest::hulls(&p)); if t.elapsed().as_secs_f32() > 2. { println!("{i}: {} points, {:?}", p.len(), t.elapsed()) } (format!("hulls|{i}"), x) } }).collect());
}

/// Several closed things as one mesh, each its own part.
fn assembled(g: &mut Rng) -> Vec<Arc<Mesh>> {
    let files = Default::default();
    (0..1 + g.next() % 4).filter_map(|k| {
        let mut m = relay_art::shapes::shape_mesh(&closed(g), &files).ok()?.triangulate();
        let n = m.faces();
        m.set_layer("mat", Domain::Face, Data::U32(Arc::new((0..n).map(|f| (f % 3) as u32).collect())));
        m.set_layer("part", Domain::Face, Data::U32(Arc::new(vec![k; n])));
        m.set_layer("rand", Domain::Face, Data::F32(Arc::new(vec![g.f(); n])));
        Some(Arc::new(m))
    }).collect()
}

#[test]
fn broken_blown_up_and_spilled() {
    use relay_art::{burst::Torn, spill::Spill};
    tell((0..many(1500)).into_par_iter().map(|i| {
        let mut g = Rng(i.wrapping_mul(2_654_435_761) ^ 31);
        let of = assembled(&mut g);
        let all = relay_art::build::join(&of);
        let t = [1, 8][i as usize / 4 % 2];
        let r = |g: &mut Rng, a: f64, b: f64| a + (b - a) * g.f() as f64;
        let (what, x) = match i % 4 {
            0 => ("pieces", safe(|| rest::pieces(&all, t))),
            1 => { let along = [r(&mut g, 0.3, 3.), 1., r(&mut g, 0.3, 3.)]; let (n, s) = (g.next() as usize % 12, g.next() as u64); ("shatter", safe(|| rest::shatter(&of, n, s, along, t))) }
            2 => { let how = Torn { open: r(&mut g, 0., 170.), petals: g.next() % 9, start: r(&mut g, 0., 1.), seed: g.next(), piece: [0, 0, 1, 2, 3, 7][g.next() as usize % 6] }; ("burst", safe(|| rest::burst(&all, how, t))) }
            _ => {
                let Some((lo, hi)) = all.bounds() else { return ("none".into(), Ok(0)) };
                let at = std::array::from_fn(|k| if k == 2 { hi[2] as f64 + 0.01 } else { lo[k] as f64 + (hi[k] - lo[k]) as f64 * r(&mut g, 0.2, 0.8) });
                let how = Spill { at, runs: g.next() % 6, wide: r(&mut g, 0.004, 0.08), long: r(&mut g, 0.05, 3.), pool: if g.next() % 3 == 0 { 0. } else { r(&mut g, 0.5, 2.) }, seed: g.next() };
                ("spill", safe(|| rest::spill(&all, how, t)))
            }
        };
        (format!("{what}|{i}"), x.map_err(|e| format!("{what} {e}")))
    }).collect());
}

/// Any sculpting: one step or a few, coarse enough to try many.
fn sculpting(g: &mut Rng) -> Shape {
    let mut of = closed(g);
    if g.next() % 5 == 0 { of = basic(g) }
    let mut steps = vec![];
    for _ in 0..1 + g.next() % 3 {
        let seed = g.next() >> 4;
        let mut r = |a: f64, b: f64| a + (b - a) * g.f() as f64;
        let maybe = |x: f64, y: f64| (y < 0.6).then_some(x);
        let (size, deep, share) = (maybe(r(0.01, 0.15), r(0., 1.)), maybe(r(0.001, 0.02), r(0., 1.)), r(0., 1.));
        let grain = [None, Some(0), Some(1), Some(2)][r(0., 3.99) as usize];
        let n = maybe(r(0., 30.), r(0., 1.)).map(|x| x as u32);
        steps.push(match r(0., 10.99) as u32 {
            0 => Step::Push { by: field(&mut r), marks: if r(0., 1.) < 0.5 { vec![("edge".into(), field(&mut r)), ("moss".into(), field(&mut r))] } else { vec![] } },
            1 => Step::Mark { name: ["moss", "broken", "low"][r(0., 2.99) as usize].into(), by: field(&mut r) },
            2 => Step::Worn { r: size, uneven: r(0., 1.), seed },
            3 => Step::Chips { n, size, seed },
            4 => Step::Snap { at: [r(-0.2, 0.2), r(-0.2, 0.2), r(-0.2, 0.2)], way: [r(-1., 1.), r(-1., 1.), r(-1., 1.)], rough: deep, grain, seed },
            5 => Step::Drips { n, r: maybe(r(0.004, 0.04), r(0., 1.)), long: r(0., 1.2), pool: if r(0., 1.) < 0.5 { 0. } else { r(0.01, 0.2) }, seed },
            6 => Step::Tooled { deep, wide: size, seed },
            7 => Step::Pits { size, deep, share, seed },
            8 => Step::Cracks { size, deep, share, grain, seed },
            9 => Step::Dents { size, deep, share, seed },
            _ => Step::Weather { what: ["stone", "wood", "metal", "clay"][r(0., 3.99) as usize].into(), age: r(0., 1.), scale: r(0.5, 2.), grain, seed },
        });
    }
    let fine = (g.next() % 4 > 0).then(|| 0.01 + 0.03 * g.f() as f64);
    solid(Solid::Sculpt(Box::new(Sculpt { of, fine, share: 1 + g.next() % 200, steps })))
}
fn field(r: &mut impl FnMut(f64, f64) -> f64) -> Field {
    let of = |x: f64| Box::new(Field::Mark(["edge", "low", "broken"][x as usize].into()));
    match r(0., 2.99) as u32 {
        0 => Field::Num(r(-0.1, 0.1)),
        1 => Field::Step { of: of(r(0., 2.99)), a: 0., b: r(0.1, 9.) },
        _ => *of(r(0., 2.99)),
    }
}
#[test]
fn made_up_sculptings() {
    let mut g = Rng(41);
    let all: Vec<Shape> = (0..many(100)).map(|_| sculpting(&mut g)).collect();
    let files = Default::default();
    // Of a body with a place that is no number, or one that is all gone before its last step, the Rust asks for a grid of one place and
    // never comes back; the C says that nothing is left. Such are left out, and there are to be few.
    let gone = std::sync::atomic::AtomicUsize::new(0);
    let whole = |s: &Shape| { let ok = both::refused(s, &files).as_deref() != Some("nothing is left of it"); if !ok { gone.fetch_add(1, std::sync::atomic::Ordering::Relaxed); } ok };
    tell(all.par_iter().enumerate().filter(|(_, s)| whole(s)).map(|(i, s)| ("sculpt".to_string(), safe(|| hold(s, &files, [1, 8][i % 2])).map_err(|e| format!("{i} {e}")))).collect());
    let gone = gone.into_inner();
    println!("{gone} left out");
    assert!(gone * 20 < all.len());
}

#[test]
fn grids_and_their_skins() {
    tell((0..many(2000)).into_par_iter().map(|i| (format!("grid|{i}"), safe(|| sculpted::grids(&mut Rng(i.wrapping_mul(2_654_435_761) ^ 3), [1, 8][i as usize % 2])))).collect());
}
#[test]
fn in_its_place_and_asked_before() {
    let e = Engine::default();
    let (mut g, mut done) = (Rng(8), vec![]);
    for (i, (name, s)) in shapes().iter().enumerate() { done.push((format!("asked|{name} {i}"), safe(|| both::asked(s)))) }
    for f in std::fs::read_dir("recipes").unwrap().map(|f| f.unwrap().path()).filter(|p| p.extension().is_some_and(|x| x == "star")) {
        let Ok(r) = e.recipe("x", &std::fs::read_to_string(&f).unwrap()) else { continue };
        for a in &r.assets { for (i, p) in a.parts.iter().enumerate() {
            let mut m = dressed(&mut g);
            let n = m.faces();
            for k in ["wear", "phase"] { if g.next() % 3 == 0 { m.set_layer(k, Domain::Face, Data::F32(Arc::new((0..n).map(|_| g.f()).collect()))) } }
            done.push((format!("placed|{}", a.name), safe(|| both::placed(&m, p, &a.name, i as u32))));
        } }
    }
    for _ in 0..many(500) { let s = sculpting(&mut g); let s = step(&mut g, s); done.push(("made up".into(), safe(|| both::asked(&s)))) }
    tell(done);
}

/// THREADS (1): of every shape of the recipes, by what is done last; a sculpted one once, the others the best of three.
#[test]
#[ignore]
fn speed() {
    let files = Default::default();
    let threads = std::env::var("THREADS").ok().and_then(|n| n.parse().ok()).unwrap_or(1u32);
    let skip = |s: &Solid| matches!(s, Solid::File { .. } | Solid::Body(_) | Solid::Cloth(_) | Solid::Model(_) | Solid::Openwork(_));
    let mut by: BTreeMap<String, (usize, [f64; 2])> = BTreeMap::new();
    rayon::ThreadPoolBuilder::new().num_threads(threads as usize).build().unwrap().install(|| for (_, s) in shapes() {
        if both::has(&s, &skip) { continue }
        let fine = both::has(&s, &|s| matches!(s, Solid::Sculpt(_)));
        let t = both::timed(&s, &files, threads, if fine { 1 } else { 3 });
        let k = by.entry(if fine { "sculpted".into() } else { kind(&s) }).or_default();
        *k = (k.0 + 1, [k.1[0] + t[0], k.1[1] + t[1]]);
    });
    for (k, (n, [a, b])) in by { println!("{k}: {n} in {:.1} ms and {:.1} ms, {:.0} %", a * 1e3, b * 1e3, b / a * 100.) }
}

#[test]
fn models_that_were_read() {
    let mut g = Rng(77);
    let mut files = relay_art::solid::Files::default();
    for k in 0..12 {
        let f = relay_art::rig::Figure { mesh: if k == 11 { Mesh::default() } else { dressed(&mut g) }, mats: ["wood", "iron", "gold"][..k % 4].iter().map(|s| s.to_string()).collect(), ..Default::default() };
        files.insert(format!("{k}.glb"), ([k as u8; 32], Arc::new(f)));
    }
    let done = (0..many(1500)).map(|_| {
        let only = [None, Some("wood"), Some("iron"), Some("none such")][g.next() as usize % 4].map(String::from);
        let mut s = solid(Solid::File { path: format!("{}.glb", g.next() % 13), only });
        if g.next() % 2 == 0 { s = step(&mut g, s) }
        ("file".to_string(), safe(|| hold(&s, &files, 1 + g.next() % 4)))
    }).collect();
    tell(done);
}
