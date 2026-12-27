//! Models in C (`c/model`) beside `src/model`, `finish.rs`, `hollows.rs`, `round.rs`: on what the repository's recipes make and on made
//! up ones, bit for bit. `c/against.sh model`; how long each takes: `c/against.sh model speed --ignored --nocapture`.

#[path = "c_solid/both.rs"]
#[allow(dead_code)]
mod solids;
#[path = "c_solid/sculpted.rs"]
#[allow(dead_code)]
mod sculpted;
#[path = "c_model/both.rs"]
mod both;

use both::{hold, named};
use rayon::prelude::*;
use relay_art::engine::Engine;
use relay_art::model::Op;
use relay_art::recipe::{Recipe, Shape, Solid};
use std::collections::BTreeMap;

fn recipes() -> Vec<(String, std::sync::Arc<Recipe>)> {
    let e = Engine::default();
    let mut files: Vec<_> = std::fs::read_dir("recipes").unwrap().map(|f| f.unwrap().path()).filter(|p| p.extension().is_some_and(|x| x == "star")).collect();
    files.sort();
    let only = std::env::var("RECIPE").unwrap_or_default();
    files.into_iter().filter_map(|p| {
        let file = p.file_name().unwrap().to_str().unwrap().to_string();
        if !file.contains(&only) { return None }
        match e.recipe(&file, &std::fs::read_to_string(&p).unwrap()) { Ok(r) => Some((file, r)), Err(e) => { println!("{file}: {e}"); None } }
    }).collect()
}

/// What was held against each other, by kind, and what parts.
fn tell(done: Vec<(String, String, Result<usize, String>)>) {
    let mut by: BTreeMap<String, (usize, usize)> = BTreeMap::new();
    let mut bad: BTreeMap<String, Vec<String>> = BTreeMap::new();
    for (kind, name, r) in done {
        match r {
            Ok(n) => { let k = by.entry(kind).or_default(); *k = (k.0 + 1, k.1 + n) }
            Err(e) => bad.entry(kind).or_default().push(format!("{name}: {e}")),
        }
    }
    println!("{by:?}");
    for (k, l) in &bad { println!("== {k}: {} part", l.len()); l.iter().take(4).for_each(|e| println!("  {}", e.chars().take(700).collect::<String>())); }
    assert!(bad.is_empty());
}

/// Every step in a shape, the lowest first.
fn steps<'a>(s: &'a Shape, out: &mut Vec<&'a Op>) {
    for b in solids::below(s) { steps(b, out) }
    if let Shape::Solid(x) = s { if let Solid::Model(o) = &**x { out.push(o) } }
}

#[test]
fn the_recipes_steps() {
    let r = recipes();
    let only = std::env::var("ONLY").unwrap_or_default();
    let mut all: Vec<(String, &Op, &relay_art::solid::Files)> = vec![];
    let mut seen = std::collections::HashSet::new();
    let none = relay_art::solid::Files::default();
    for (file, r) in &r {
        for a in &r.assets { for (i, p) in a.parts.iter().enumerate() {
            let mut ops = vec![];
            steps(&p.shape, &mut ops);
            for o in ops { if named(o).contains(&only) && !matches!(named(o).as_str(), "Grown" | "Forged" | "Tied" | "Vehicle" | "Fasten" | "Hat") && seen.insert(format!("{o:?}")) { all.push((format!("{file}, {} part {i}", a.name), o, &none)) } }
        } }
    }
    println!("{} steps", all.len());
    let done = all.par_iter().enumerate().map(|(i, (n, o, f))| {
        let r = std::panic::catch_unwind(std::panic::AssertUnwindSafe(|| hold(o, f, [1, 8][i % 2]))).unwrap_or_else(|_| Err("the Rust fell".into()));
        (named(o), n.clone(), r.map_err(|e| format!("{e}\n    {}", format!("{o:?}").chars().take(500).collect::<String>())))
    }).collect();
    tell(done);
}

// ------------------------------------------------------------------ made up
use relay_art::model::place::Side;
use relay_art::model::{curve, form, order, place};
use relay_mesh::math::Xf;
use solids::Rng;
type D3 = [f64; 3];

fn r(g: &mut Rng, a: f64, b: f64) -> f64 { a + (b - a) * g.f() as f64 }
fn one(g: &mut Rng, n: u32) -> bool { g.next() % n == 0 }
fn name(g: &mut Rng, of: &[&str]) -> String { of[g.next() as usize % of.len()].into() }
/// A line: smooth, jagged, with points on each other, straight, folded back, or none.
fn line(g: &mut Rng) -> Vec<D3> {
    let n = 2 + g.next() % 14;
    let mut p: Vec<D3> = match g.next() % 7 {
        0 => (0..n).map(|_| [r(g, -1., 1.), r(g, -1., 1.), r(g, -1., 1.)]).collect(),
        1 => (0..n).map(|i| [i as f64 * 0.2, 0., 0.]).collect(),
        2 => (0..n).map(|i| [0., 0., i as f64 * -0.3]).collect(),
        3 => (0..n).map(|i| [[0., 0., 0.], [1., 0., 0.], [1., 1., 0.], [0., 1., 0.]][i as usize % 4]).collect(),
        _ => { let k = r(g, 0.1, 1.2); let up = r(g, -0.3, 0.3); (0..n).map(|i| { let a = i as f64 * k; [a.cos() * 1.5, a.sin() * 1.5, a * up] }).collect() }
    };
    if one(g, 5) { let q = p[0]; p.insert(0, q) }
    if one(g, 5) { let q = p[p.len() - 1]; p.push(q) }
    if one(g, 40) { p.truncate(g.next() as usize % 3) }
    p
}
/// A body, closed as a rule, to be worked on.
fn body(g: &mut Rng) -> Shape {
    let s = match g.next() % 8 {
        0..=2 => Shape::Box { size: [r(g, 0.2, 2.), r(g, 0.2, 2.), r(g, 0.2, 2.)], bev: if one(g, 2) { 0. } else { r(g, 0.001, 0.09) }, seg: 1 + g.next() % 3 },
        3 | 4 => { let n = 2 + g.next() % 6; let mut prof: Vec<[f64; 2]> = (0..n).map(|i| [r(g, 0.2, 1.), i as f64 * 0.3]).collect(); prof.insert(0, [0., 0.]); prof.push([0., n as f64 * 0.3 - 0.3]); Shape::Lathe { prof, seg: 3 + g.next() % 30, rim: vec![], inside: false } }
        5 => { let n = 3 + g.next() % 9; let outer = (0..n).map(|i| { let (a, l) = (i as f64 / n as f64 * std::f64::consts::TAU, r(g, 0.6, 1.)); [l * a.cos(), l * a.sin()] }).collect(); let hole = (0..5).map(|i| { let a = i as f64 * 1.2; [0.2 * a.cos(), 0.2 * a.sin()] }).collect(); Shape::Sheet { outer, holes: if one(g, 2) { vec![hole] } else { vec![] }, t: r(g, 0.05, 0.6), bev: 0., seg: 1 } }
        6 => { let m = solids::mesh::sphere(3 + g.next() % 8, 0.7).triangulate(); let uvs = one(g, 2).then(|| m.positions.iter().map(|p| [p[0], p[2]]).collect()); Shape::Mesh { positions: m.positions.to_vec(), tris: m.tris().collect(), uvs } }
        _ => Shape::Tube { pts: (0..5).map(|i| { let a = i as f64 * 0.5; [a.cos(), a.sin(), a * 0.4] }).collect(), radii: vec![r(g, 0.05, 0.2)], seg: 4 + g.next() % 14, cap: true, closed: false },
    };
    if one(g, 3) { Shape::Solid(Box::new(Solid::Moved { of: s, xf: solids::turned(g) })) } else { s }
}
fn loose(g: &mut Rng) -> Shape {
    let m = match g.next() % 3 { 0 => solids::mesh::soup(1 + g.next() as usize % 40, g.next(), 0.5), 1 => { let m = solids::mesh::sphere(3 + g.next() % 7, 0.7).triangulate(); let mut t: Vec<[u32; 3]> = m.tris().collect(); t.iter_mut().for_each(|t| if g.next() % 4 == 0 { t.swap(0, 1) }); t.retain(|_| g.next() % 9 != 0); relay_mesh::Mesh::from_triangles(m.positions.to_vec(), &t) }, _ => return body(g) };
    Shape::Mesh { positions: m.positions.to_vec(), tris: m.tris().collect(), uvs: None }
}
fn side(g: &mut Rng) -> Side { if one(g, 6) { Side::Way(relay_mesh::math::unit([r(g, -1., 1.) as f32, r(g, -1., 1.) as f32, 1.])) } else { Side::named(&name(g, &Side::NAMES)).unwrap() } }
fn boxed(g: &mut Rng) -> Option<[D3; 2]> { one(g, 4).then(|| [[-9., -9., -9.], [r(g, 0., 2.), 9., r(g, 0., 2.)]]) }
fn op(g: &mut Rng, kind: u32) -> Op {
    match kind {
        0 => Op::Copies { of: (0..1 + g.next() % 3).map(|_| body(g)).collect(), at: (0..g.next() % 40).map(|_| (0, solids::turned(g))).collect() },
        1 => {
            let by = match g.next() % 5 { 0 => Some(relay_art::tex::field::Field::Axis((g.next() % 3) as u8)), 1 => Some(relay_art::tex::field::Field::Ball { at: [0.; 3].into(), r: [2.; 3].into() }), _ => None };
            Op::Scatter(place::Scatter { of: (0..1 + g.next() % 3).map(|_| body(g)).collect(), on: if one(g, 4) { body(g) } else { Shape::Box { size: [r(g, 5., 30.), r(g, 5., 30.), 1.], bev: 0., seg: 1 } }, n: one(g, 2).then(|| g.next() % 300), density: one(g, 3).then(|| r(g, 0.01, 3.)), gap: one(g, 3).then(|| r(g, 0.1, 3.)), by, seed: g.next() as u64, align: r(g, 0., 1.), turn: 360., lean: if one(g, 2) { 0. } else { r(g, 0., 40.) }, scale: [0.2, r(g, 0.2, 1.)], sink: r(g, 0., 0.2), slope: [0., r(g, 10., 100.)], overlap: one(g, 3) })
        }
        2 => Op::Studs(place::Studs { of: body(g), on: body(g), side: side(g), every: r(g, 0.03, 0.4), inset: r(g, 0., 0.1), fill: one(g, 3), corners: one(g, 4), within: boxed(g) }),
        3 => {
            let path = line(g);
            let n = curve::clean(&path).len();
            let seg = 3 + g.next() as usize % 20;
            let first = curve::section(&name(g, &curve::SECTIONS), r(g, 0.02, 0.3), r(g, 0.02, 0.3), seg).unwrap();
            let sections = if one(g, 5) { (0..n).map(|i| first.iter().map(|p| [p[0] * (1. + i as f64 * 0.1), p[1]]).collect()).collect() } else { vec![first] };
            Op::Sweep(curve::Sweep { path, sections, scale: if one(g, 2) { vec![[1., r(g, 0.5, 1.5)]] } else { (0..n).map(|i| if i + 1 == n && one(g, 3) { [0., 0.] } else { [r(g, 0.2, 1.), r(g, 0.2, 1.)] }).collect() }, twist: if one(g, 2) { vec![0.] } else { (0..n).map(|_| r(g, -90., 90.)).collect() }, closed: one(g, 3), cap: [one(g, 2), one(g, 2)], up: one(g, 3).then_some([0., 0., 1.]) })
        }
        4 => Op::Rope(curve::Rope { path: line(g), r: r(g, 0.01, 0.1), strands: g.next() % 8, how: name(g, &["laid", "flat", "round"]), pitch: r(g, 0.05, 0.5), closed: one(g, 3), seg: if one(g, 2) { 0 } else { 3 + g.next() % 9 }, bound: one(g, 3) }),
        5 => { let w = r(g, 0.005, 0.03); Op::Chain(curve::Chain { path: line(g), wire: w, link: [w * r(g, 4., 9.), w * r(g, 3., 5.)], how: name(g, &["oval", "round", "square", "stud"]), turn: r(g, 0., 90.), closed: one(g, 3), seg: if one(g, 2) { 0 } else { 3 + g.next() % 9 } }) }
        6 => { let q = r(g, 0.1, 1.); Op::Thread(curve::Thread { r: q, h: r(g, 0.05, 1.), pitch: q * r(g, 0.1, 0.4), deep: q * r(g, 0.02, 0.2), seg: g.next() % 40, inside: one(g, 2) }) }
        7 => { let n = [1 + g.next() % 4, 1 + g.next() % 4, 1 + g.next() % 4]; let k = if one(g, 8) { 9. } else { 0.1 }; Op::Lattice(form::Lattice { of: body(g), n, push: (0..n[0] * n[1] * n[2]).map(|_| [r(g, -k, k) as f32, r(g, -k, k) as f32, r(g, -k, k) as f32]).collect() }) }
        8 => Op::Follow(form::Follow { of: body(g), path: line(g), axis: (g.next() % 3) as u8, closed: one(g, 3), up: one(g, 3).then_some([0., 0., 1.]), fit: !one(g, 3) }),
        9 => { let way = one(g, 2).then(|| [[0., 0., -1.], [0., 1., 0.], [0.6, 0., -0.8]][g.next() as usize % 3]); let s = if way.is_some() { 0.5 } else { 0.3 }; Op::Wrap(form::Wrap { of: Shape::Solid(Box::new(Solid::Moved { of: body(g), xf: Xf::translate([0., 0., 1.5]).then_after(&Xf::scale([s, s, 0.05])) })), on: body(g), way, off: r(g, 0., 0.02) }) }
        10 => Op::Panel(form::Panel { of: body(g), side: side(g), inset: if one(g, 4) { 0. } else { r(g, 0.01, 0.2) }, deep: if one(g, 2) { r(g, 0.005, 0.1) } else { r(g, -0.1, -0.005) }, bev: if one(g, 2) { 0. } else { r(g, 0.001, 0.02) }, within: boxed(g) }),
        11 => Op::Grooves(form::Grooves { of: body(g), axis: (g.next() % 3) as u8, at: if one(g, 3) { (0..1 + g.next() % 3).map(|_| r(g, -1., 1.)).collect() } else { vec![] }, every: (!one(g, 3)).then(|| r(g, 0.05, 1.)), w: r(g, 0.005, 0.03), deep: r(g, 0.002, 0.03) }),
        12 => Op::Greeble(form::Greeble { on: body(g), side: side(g), size: r(g, 0.05, 0.4), high: r(g, 0.01, 0.1), inset: r(g, 0., 0.05), share: r(g, 0.4, 1.), seed: g.next() as u64, within: boxed(g) }),
        13 => Op::Fuse(form::Fuse { of: (0..1 + g.next() % 3).map(|_| if one(g, 12) { loose(g) } else { body(g) }).collect(), r: if one(g, 3) { 0. } else { r(g, 0.02, 0.2) }, grow: if one(g, 2) { 0. } else { r(g, -0.05, 0.05) }, cell: one(g, 2).then(|| r(g, 0.02, 0.08)), tris: one(g, 2).then(|| g.next() % 3000) }),
        14 => Op::Halves { of: loose(g), axis: (g.next() % 3) as u8, keep: if one(g, 2) { 1 } else { -1 } },
        15 => Op::Remesh { of: loose(g), edge: if one(g, 9) { 0. } else { r(g, 0.05, 0.5) }, sharp: r(g, 10., 80.) },
        16 => Op::Mend(order::Mend { of: loose(g), weld: if one(g, 2) { 0. } else { r(g, 0., 0.05) }, loose: r(g, 0., 0.4), close: !one(g, 4) }),
        17 => Op::Fit(order::Fit { of: loose(g), size: one(g, 2).then(|| r(g, 0.1, 9.)), height: one(g, 3).then(|| r(g, 0.1, 9.)), pivot: name(g, &["base", "centre", "corner", "keep"]), up: name(g, &["z", "y", "-y", "x", "-x", "-z"]) }),
        18 => Op::Trim(order::Trim { of: loose(g), band: [r(g, 0., 0.5), r(g, 0.5, 1.)], along: (g.next() % 3) as u8 }),
        _ => Op::Flat(loose(g)),
    }
}
/// Nothing of what is said while a thing falls.
fn quiet<T>(f: impl FnOnce() -> T) -> Result<T, String> { std::panic::catch_unwind(std::panic::AssertUnwindSafe(f)).map_err(|e| e.downcast_ref::<String>().cloned().or(e.downcast_ref::<&str>().map(|s| s.to_string())).unwrap_or("fell".into())) }

#[test]
fn made_up_steps() {
    let n: u32 = std::env::var("N").ok().and_then(|n| n.parse().ok()).unwrap_or(4000);
    let only: Option<u32> = std::env::var("KIND").ok().and_then(|n| n.parse().ok());
    let seed: Option<u32> = std::env::var("SEED").ok().and_then(|n| n.parse().ok());
    let files = Default::default();
    let done = (0..n).into_par_iter().filter(|i| only.is_none_or(|k| i % 20 == k) && seed.is_none_or(|s| *i == s)).map(|i| {
        let mut g = Rng(i.wrapping_mul(2_654_435_761) | 1);
        let o = op(&mut g, i % 20);
        // The Rust falls over a chain with no path, and the C says it is too short.
        if matches!(&o, Op::Chain(c) if c.path.is_empty()) { return (named(&o), String::new(), Ok(0)) }
        let r = quiet(|| hold(&o, &files, [1, 8][(i / 20) as usize % 2])).unwrap_or_else(|e| Err(format!("fell: {e}")));
        (named(&o), format!("made up {i}"), r.map_err(|e| format!("{e}\n    {}", format!("{o:?}").chars().take(500).collect::<String>())))
    }).collect();
    tell(done);
}

/// Whole shapes of the recipes, every step of them that is there made by the C; and what is asked of a shape.
#[test]
fn whole_shapes() {
    use both::{deep, deep_makers};
    use relay_art::model;
    extern "C" { fn model_keeps_uv(s: *const solids::CShape) -> bool; fn model_own_sides(s: *const solids::CShape) -> bool; fn model_at_level(mem: *mut solids::Mem, s: *const solids::CShape, level: u8, out: *mut solids::CShape) -> bool; }
    let r = recipes();
    let files = Default::default();
    let mut all: Vec<(String, &Shape)> = r.iter().flat_map(|(f, r)| r.assets.iter().flat_map(move |a| a.parts.iter().enumerate().map(move |(i, p)| (format!("{f}, {} part {i}", a.name), &p.shape)))).collect();
    let mut seen = std::collections::HashSet::new();
    all.retain(|(_, s)| { let mut o = vec![]; steps(s, &mut o); !o.is_empty() && !solids::has(s, &|s| matches!(s, Solid::File { .. })) && seen.insert(format!("{s:?}")) });
    // What world, forge and vehicle make is the Rust's on both sides: of shapes that are only that, one in twenty.
    let mut i = 0;
    all.retain(|(_, s)| { let mut o = vec![]; steps(s, &mut o); i += 1; i % 20 == 0 || o.iter().any(|o| !matches!(o, Op::Grown(_) | Op::Forged(_) | Op::Tied(_) | Op::Vehicle(_) | Op::Fasten(_) | Op::Hat(_))) });
    println!("{} shapes", all.len());
    let done = all.par_iter().enumerate().map(|(i, (n, s))| {
        let k = deep(s);
        let mut r = (|| {
            if unsafe { model_keeps_uv(&k) } != (model::uv_of(s) == relay_art::recipe::Uv::Kept) { return Err("keeps its UVs".to_string()) }
            if unsafe { model_own_sides(&k) } != model::own_sides(s) { return Err("own sides".into()) }
            let mut mem = solids::Mem::new();
            let mut out = k;
            if unsafe { model_at_level(&mut *mem, &k, 1, &mut out) } != model::at_level(s, 1).is_some() { return Err("levels".into()) }
            Ok(0)
        })();
        let x = relay_art::shapes::shape_mesh(s, &files);
        if r.is_ok() { r = solids::ask(|mem, out| unsafe { both::shape_mesh(mem, &k, &deep_makers(&files, [1, 8][i % 2]), out) }, &x); }
        (solids::kind(s), n.clone(), r.map_err(|e| format!("{e}\n    {}", format!("{s:?}").chars().take(400).collect::<String>())))
    }).collect();
    tell(done);
}

// ------------------------------------------------------------------ letters and drawn outlines
use both::{CLetter, Flats, Fonts};
use solids::List;
extern "C" {
    fn text_written(mem: *mut solids::Mem, t: *const std::ffi::c_char, size: f64, font: *const std::ffi::c_char, spacing: f64, align: f64, wide: f64, fonts: *const Fonts, flat: *const both::Flatwork, out: *mut List<CLetter>) -> solids::Why;
    fn text_svg(mem: *mut solids::Mem, d: *const std::ffi::c_char, size: *const both::Maybe, out: *mut Flats) -> solids::Why;
    fn text_slab(mem: *mut solids::Mem, l: List<CLetter>, t: f64, bev: f64) -> solids::CShape;
    fn text_tubes(mem: *mut solids::Mem, l: List<CLetter>, r: f64, z: f64) -> solids::CShape;
}
fn flats(f: Flats) -> Vec<Vec<[f64; 2]>> { f.get().iter().map(|l| l.get().to_vec()).collect() }
fn bits(l: &[Vec<[f64; 2]>]) -> Vec<Vec<u64>> { l.iter().map(|l| l.iter().flatten().map(|x| if x.is_nan() { 1 } else { x.to_bits() }).collect()).collect() }

#[test]
fn letters() {
    use relay_art::model::text;
    let files = Default::default();
    let fonts = Fonts::new(std::fs::read("assets/fonts/serif.ttf").unwrap(), std::fs::read("assets/fonts/sans.ttf").unwrap());
    let every: Vec<char> = (32u32..0x2100).chain(0x16A0..0x16E0).filter_map(char::from_u32).collect();
    let mut asked: Vec<(String, f64, &str, f64, f64, f64)> = vec![];
    for f in ["serif", "sans", "runes"] {
        every.iter().for_each(|c| asked.push((c.to_string(), 0.1, f, 1., 0., 0.12)));
        for t in ["The Prancing Pony", "Inn", "Öl & Wein\r\nseit 1423.", "\n\na\n", "", " ", "thing, nothing ÞÐ İK\u{212A}\u{212B}", "tab\tbed", "\"q\"", "a\rb", "é\u{0301}", "字", "Straße\nQ;"] {
            let mut g = Rng(t.len() as u32 + 9);
            asked.push((t.into(), 0.2, f, 1., 0.5, 0.1));
            for _ in 0..6 { asked.push((t.into(), r(&mut g, 0.001, 9.), f, r(&mut g, 0.2, 3.), r(&mut g, 0., 1.), r(&mut g, 0.02, 0.3))) }
        }
    }
    let done = asked.par_iter().map(|(t, size, f, sp, al, w)| {
        let x = text::text(t, *size, f, *sp, *al, *w);
        let mut mem = solids::Mem::new();
        let mut out: List<CLetter> = List { p: std::ptr::null_mut(), n: 0, cap: 0 };
        let (ct, cf) = (std::ffi::CString::new(t.as_str()).unwrap(), std::ffi::CString::new(*f).unwrap());
        let why = unsafe { text_written(&mut *mem, ct.as_ptr(), *size, cf.as_ptr(), *sp, *al, *w, &fonts, &both::FLAT, &mut out) };
        let r = match (&x, solids::said(why)) {
            // Letters that only go on another, and those nobody sees, are written as they are in the C's answer, by number in the Rust's.
            (Err(a), Some(b)) => if *a == b || (a.contains("'\\u{") && t.chars().count() < 3 && a.split('\'').next() == b.split('\'').next()) { Ok(1) } else { Err(format!("\"{a}\" and \"{b}\"")) },
            (Ok(x), None) => (|| {
                let y: Vec<(Vec<[f64; 2]>, Vec<Vec<[f64; 2]>>)> = out.get().iter().map(|l| (l.outer.get().to_vec(), flats(l.holes))).collect();
                if x.len() != y.len() { return Err(format!("{} and {} letters", x.len(), y.len())) }
                let mut n = 0;
                for (a, b) in x.iter().zip(&y) { if bits(&[a.0.clone()]) != bits(&[b.0.clone()]) || bits(&a.1) != bits(&b.1) { return Err("an outline".to_string()) } n += a.0.len() * 2 + a.1.iter().map(|l| l.len() * 2).sum::<usize>(); }
                if t.chars().count() < 2 && n % 5 != 0 { return Ok(n) }
                let by = both::deep_makers(&files, 1);
                let s = relay_art::shapes::shape_mesh(&text::slab(x.clone(), size * 0.1, size * 0.01), &files);
                n += solids::ask(|mem, o| unsafe { let s = text_slab(mem, out, size * 0.1, size * 0.01); both::shape_mesh(mem, &s, &by, o) }, &s)?;
                let s = relay_art::shapes::shape_mesh(&text::tubes(x.clone(), size * 0.06, 0.02), &files);
                n += solids::ask(|mem, o| unsafe { let s = text_tubes(mem, out, size * 0.06, 0.02); both::shape_mesh(mem, &s, &by, o) }, &s)?;
                Ok(n)
            })(),
            (a, b) => Err(format!("{:?} and {b:?}", a.as_ref().map(|_| ()))),
        };
        (f.to_string(), format!("{t:?}"), r)
    }).collect();
    tell(done);
}

#[test]
fn drawn_paths() {
    use relay_art::model::text::svg;
    let mut asked: Vec<String> = ["M0 0h10v10H0z", "M0,0 10,0 10,10 0,10Z", "M-5 0a5 5 0 1 0 10 0a5 5 0 1 0-10 0", "M0 0C0 5.523 4.477 10 10 10L10 0Z", "L", "M0 0 L 1", "", "M0 0é", "M0 0 X", "z 5", "M1.5.5.5-1e1L3e 4", "M0 0A5 5 0 2 0 1 1", "\"M\\", "M0 0L1e999 0 3 3", "M 0 0 Q 1 1 2 0 T 4 0 T 6 0 S 7 7 8 0", "M12 2C6.48 2 2 6.48 2 12s4.48 10 10 10 10-4.48 10-10S17.52 2 12 2zm0 18c-4.42 0-8-3.58-8-8s3.58-8 8-8 8 3.58 8 8-3.58 8-8 8z"].iter().map(|s| s.to_string()).collect();
    for i in 0..4000u32 {
        let mut g = Rng(i * 2 + 1);
        let mut d = String::from("M0 0");
        for _ in 0..1 + g.next() % 9 {
            let c = b"MmLlHhVvCcSsQqTtAaZz"[g.next() as usize % 20] as char;
            d.push(c);
            let n = match c.to_ascii_uppercase() { 'M' | 'L' | 'T' => 2, 'H' | 'V' => 1, 'C' => 6, 'S' | 'Q' => 4, 'A' => 7, _ => 0 } * if one(&mut g, 4) { 2 } else { 1 };
            for k in 0..n { if c.to_ascii_uppercase() == 'A' && (k % 7 == 3 || k % 7 == 4) { d += [" 0", " 1"][g.next() as usize % 2] } else { d += &format!("{}{:.*}", [" ", ",", " ,"][g.next() as usize % 3], g.next() as usize % 5, r(&mut g, -9., 9.)) } }
            if one(&mut g, 60) { d.push(b"xe.\xE9,-+ "[g.next() as usize % 8] as char) }
        }
        asked.push(d);
    }
    let done = asked.iter().enumerate().map(|(i, d)| {
        let size = (i % 2 == 0).then_some(0.3);
        let x = svg(d, size);
        let mut mem = solids::Mem::new();
        let mut out: Flats = List { p: std::ptr::null_mut(), n: 0, cap: 0 };
        let c = std::ffi::CString::new(d.as_str()).unwrap();
        let why = unsafe { text_svg(&mut *mem, c.as_ptr(), &size.into(), &mut out) };
        ("path".to_string(), format!("{d:?}"), match (x, solids::said(why)) {
            (Err(a), Some(b)) => if a == b { Ok(0) } else { Err(format!("\"{a}\" and \"{b}\"")) },
            (Ok(x), None) => if bits(&x) == bits(&flats(out)) { Ok(x.iter().map(|l| l.len() * 2).sum()) } else { Err("an outline".into()) },
            (a, b) => Err(format!("{:?} and {b:?}", a.map(|_| ()))),
        })
    }).collect();
    tell(done);
}

/// Fonts with a byte or some here and there made wrong, beside the crate that reads them for the Rust.
#[test]
fn spoilt_fonts() {
    use std::ffi::c_void;
    #[derive(Default)] struct Seen(Vec<(u8, [u32; 4])>);
    impl ttf_parser::OutlineBuilder for Seen {
        fn move_to(&mut self, x: f32, y: f32) { self.0.push((0, [x.to_bits(), y.to_bits(), 0, 0])) }
        fn line_to(&mut self, x: f32, y: f32) { self.0.push((1, [x.to_bits(), y.to_bits(), 0, 0])) }
        fn quad_to(&mut self, a: f32, b: f32, x: f32, y: f32) { self.0.push((2, [a.to_bits(), b.to_bits(), x.to_bits(), y.to_bits()])) }
        fn curve_to(&mut self, _: f32, _: f32, _: f32, _: f32, _: f32, _: f32) { unreachable!() }
        fn close(&mut self) {}
    }
    extern "C" fn start(s: *mut Seen, p: [f32; 2]) { unsafe { (*s).0.push((0, [p[0].to_bits(), p[1].to_bits(), 0, 0])) } }
    extern "C" fn line(s: *mut Seen, p: [f32; 2]) { unsafe { (*s).0.push((1, [p[0].to_bits(), p[1].to_bits(), 0, 0])) } }
    extern "C" fn bend(s: *mut Seen, a: [f32; 2], p: [f32; 2]) { unsafe { (*s).0.push((2, [a[0].to_bits(), a[1].to_bits(), p[0].to_bits(), p[1].to_bits()])) } }
    #[repr(C)] struct P2([f32; 2]);
    #[repr(C)] struct Pen { of: *mut c_void, start: *const c_void, line: *const c_void, bend: *const c_void }
    extern "C" { fn font_open(p: *const u8, n: usize, out: *mut [u64; 16]) -> solids::Why; fn font_letter(f: *const [u64; 16], c: u32, out: *mut u16) -> bool; fn font_wide(f: *const [u64; 16], id: u16) -> u16; fn font_draw(f: *const [u64; 16], id: u16, pen: *const Pen); }
    let _ = P2([0.; 2]);
    let whole = [std::fs::read("assets/fonts/serif.ttf").unwrap(), std::fs::read("assets/fonts/sans.ttf").unwrap()];
    let (mut same, mut letters, mut points, mut others) = (0, 0, 0, 0);
    for i in 0..6000u32 {
        let mut g = Rng(i * 2 + 1);
        let mut b = whole[i as usize % 2].clone();
        // Most of them where the tables are told of, or in the small ones.
        for _ in 0..g.next() % 6 { let n = b.len() as u32; let at = match g.next() % 4 { 0 => g.next() % 300, 1 if i % 2 == 0 => 17848 + g.next() % 2100, 1 => 12600 + g.next() % 2100, _ => g.next() % n } as usize; b[at] = [0, 255, 128, 127, g.next() as u8][g.next() as usize % 5]; }
        if one(&mut g, 9) { let n = g.next() as usize % b.len(); b.truncate(n) }
        let x = ttf_parser::Face::parse(&b, 0);
        let mut f = [0u64; 16];
        let why = solids::said(unsafe { font_open(b.as_ptr(), b.len(), &mut f) });
        let x = match (x, why) { (Err(e), Some(w)) => { assert_eq!(e.to_string(), w, "{i}"); same += 1; continue } (Ok(x), None) => x, (a, b) => panic!("{i}: {:?} {b:?}", a.map(|_| ())) };
        // The other ways a table of letters may be laid out are not read by the C: neither font has one, until it is spoilt.
        let odd = x.raw_face().table(ttf_parser::Tag::from_bytes(b"cmap")).is_some_and(|c| { let w = |i: usize| c.get(i..i + 2).map(|b| u16::from_be_bytes([b[0], b[1]]) as usize); (0..w(2).unwrap_or(0).min(9)).any(|k| (|| w(((w(8 + k * 8)?) << 16) + w(10 + k * 8)?))().is_some_and(|f| f != 4)) });
        if odd { others += 1 }
        for c in (32u32..256).filter(|_| !odd).step_by(1 + g.next() as usize % 9).chain([0x2019, 0xFFFF, 0x1F600]) {
            let a = x.glyph_index(char::from_u32(c).unwrap()).map(|g| g.0);
            let mut o = 0;
            let b = unsafe { font_letter(&f, c, &mut o) }.then_some(o);
            assert_eq!(a, b, "{i}: letter {c}");
            letters += 1;
        }
        for id in (0..230u16).step_by(1 + g.next() as usize % 9).chain([65535]) {
            assert_eq!(x.glyph_hor_advance(ttf_parser::GlyphId(id)).unwrap_or(500), unsafe { font_wide(&f, id) }, "{i}: width of {id}");
            let (mut a, mut b) = (Seen::default(), Seen::default());
            x.outline_glyph(ttf_parser::GlyphId(id), &mut a);
            unsafe { font_draw(&f, id, &Pen { of: (&raw mut b).cast(), start: start as *const c_void, line: line as *const c_void, bend: bend as *const c_void }) };
            if a.0 != b.0 { panic!("{i}: outline of {id}: {} and {} steps, from {:?}", a.0.len(), b.0.len(), a.0.iter().zip(&b.0).position(|(a, b)| a != b)) }
            points += a.0.len();
        }
    }
    println!("{same} refused alike, {letters} letters, {points} steps of outlines, {others} with a table of another kind");
}
