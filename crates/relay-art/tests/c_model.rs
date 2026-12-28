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
    fn letter_written_n(mem: *mut solids::Mem, t: *const u8, all: usize, size: f64, font: *const std::ffi::c_char, spacing: f64, align: f64, wide: f64, fonts: *const Fonts, flat: *const both::Flatwork, out: *mut List<CLetter>) -> solids::Why;
    fn letter_svg_n(mem: *mut solids::Mem, d: *const u8, n: usize, size: *const both::Maybe, out: *mut Flats) -> solids::Why;
    fn letter_slab(mem: *mut solids::Mem, l: List<CLetter>, t: f64, bev: f64) -> solids::CShape;
    fn letter_tubes(mem: *mut solids::Mem, l: List<CLetter>, r: f64, z: f64) -> solids::CShape;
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
        for t in ["The Prancing Pony", "Inn", "Öl & Wein\r\nseit 1423.", "\n\na\n", "", " ", "thing, nothing ÞÐ İK\u{212A}\u{212B}", "tab\tbed", "\"q\"", "a\rb", "é\u{0301}", "字", "Straße\nQ;", "AB\0CD", "\0", "a\0h\nt\0h"] {
            let mut g = Rng(t.len() as u32 + 9);
            asked.push((t.into(), 0.2, f, 1., 0.5, 0.1));
            for _ in 0..6 { asked.push((t.into(), r(&mut g, 0.001, 9.), f, r(&mut g, 0.2, 3.), r(&mut g, 0., 1.), r(&mut g, 0.02, 0.3))) }
        }
    }
    let done = asked.par_iter().map(|(t, size, f, sp, al, w)| {
        let x = text::text(t, *size, f, *sp, *al, *w);
        let mut mem = solids::Mem::new();
        let mut out: List<CLetter> = List { p: std::ptr::null_mut(), n: 0, cap: 0 };
        let cf = std::ffi::CString::new(*f).unwrap();
        let why = unsafe { letter_written_n(&mut *mem, t.as_ptr(), t.len(), *size, cf.as_ptr(), *sp, *al, *w, &fonts, &both::FLAT, &mut out) };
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
                n += solids::ask(|mem, o| unsafe { let s = letter_slab(mem, out, size * 0.1, size * 0.01); both::shape_mesh(mem, &s, &by, o) }, &s)?;
                let s = relay_art::shapes::shape_mesh(&text::tubes(x.clone(), size * 0.06, 0.02), &files);
                n += solids::ask(|mem, o| unsafe { let s = letter_tubes(mem, out, size * 0.06, 0.02); both::shape_mesh(mem, &s, &by, o) }, &s)?;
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
    asked.extend(["M0 0 L1 0 L1 1 Z\0M", "M0 0 L1 0 L1\0 1 Z", "\0"].map(String::from));
    let done = asked.iter().enumerate().map(|(i, d)| {
        let size = (i % 2 == 0).then_some(0.3);
        let x = svg(d, size);
        let mut mem = solids::Mem::new();
        let mut out: Flats = List { p: std::ptr::null_mut(), n: 0, cap: 0 };
        let why = unsafe { letter_svg_n(&mut *mem, d.as_ptr(), d.len(), &size.into(), &mut out) };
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
        for c in (32u32..256).step_by(1 + g.next() as usize % 9).chain([0x2019, 0xFFFF, 0x1F600]).filter(|_| !odd) {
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

// ------------------------------------------------------------------ finished
use relay_art::recipe::{Collide, Done, HullBox};
use relay_mesh::{Data, Domain, Mesh};
use std::sync::Arc;

/// A mesh as a maker may leave it: marks of wind and dirt, colours of its own, soft and hard faces, points that look their own way.
fn worn(g: &mut Rng) -> Mesh {
    let files = Default::default();
    let mut all = Mesh::new();
    for _ in 0..1 + g.next() % 3 {
        let s = if one(g, 5) { loose(g) } else if one(g, 3) { let of = body(g); let with = body(g); Shape::Solid(Box::new(Solid::Mix { of, how: "cut".into(), with: vec![with] })) } else { body(g) };
        if let Ok(m) = relay_art::shapes::shape_mesh(&s, &files) { all.append(&m) }
    }
    let (n, f) = (all.vertices(), all.faces());
    let mut put = |g: &mut Rng, name: &'static str, by: Domain, often: u32, f: &mut dyn FnMut(&mut Rng) -> f32| if one(g, often) { let k = if matches!(by, Domain::Point) { n } else { all.faces() }; let v = (0..k).map(|_| f(g)).collect(); all.set_layer(name, by, Data::F32(Arc::new(v))); };
    put(g, "rand", Domain::Face, 2, &mut |g| g.f());
    put(g, "wear", Domain::Face, 3, &mut |g| g.f());
    let kinds = 1 + g.next() % 3;
    put(g, "soft", Domain::Face, 3, &mut |g| [1., 0., -1., 1.][(g.next() % (kinds + 1)) as usize]);
    put(g, "mark:wind", Domain::Point, 4, &mut |g| if g.next() % 3 == 0 { g.f() } else { 0. });
    for k in ["mark:own_r", "mark:own_g", "mark:own_b", "mark:grime"] { put(g, k, Domain::Point, 8, &mut |g| g.f() * 1.2 - 0.1); }
    if one(g, 3) { let v = (0..n).map(|_| if g.next() % 4 == 0 { [0.; 3] } else { relay_mesh::math::unit([g.f() - 0.5, g.f() - 0.5, g.f() - 0.5]) }).collect(); all.set_layer("normal", Domain::Point, Data::V3(Arc::new(v))) }
    if one(g, 2) { all.set_layer("mat", Domain::Face, Data::U32(Arc::new((0..f).map(|i| (i % 3) as u32).collect()))) }
    all
}
fn ending(g: &mut Rng) -> (Done, Vec<HullBox>) {
    let collide = match g.next() % 8 { 0 | 1 => Collide::Hull, 2 => Collide::Boxes, 3 => Collide::Mesh, 4 => Collide::Box, 5 => Collide::Ball, 6 => Collide::Capsule, _ => Collide::Convex(1 + (g.next() % 9) as u8) };
    let boxes = (0..g.next() % 3).map(|_| HullBox { size: [r(g, 0.1, 1.), r(g, 0.1, 1.), r(g, 0.1, 1.)], xf: solids::turned(g) }).collect();
    (Done { collide, ao: if one(g, 6) { 0. } else { r(g, 0.02, 0.9) }, sharp: r(g, 5., 90.), lods: vec![], shatter: None, tris: None, ..plain() }, boxes)
}
fn plain() -> Done { recipes_done() }
/// `done()` as a recipe gives it with nothing said.
fn recipes_done() -> Done {
    static ONE: std::sync::OnceLock<Done> = std::sync::OnceLock::new();
    ONE.get_or_init(|| Engine::default().recipe("a.star", "a = Asset(\"SM_A\")\na.add(solid.box((1, 1, 1)), \"Stone\")\na.done()\n").unwrap().assets[0].done.clone().unwrap()).clone()
}

#[test]
fn made_up_endings() {
    let n: u32 = std::env::var("N").ok().and_then(|n| n.parse().ok()).unwrap_or(2500);
    let seed: Option<u32> = std::env::var("SEED").ok().and_then(|n| n.parse().ok());
    let done = (0..n).into_par_iter().filter(|i| seed.is_none_or(|s| *i == s)).map(|i| {
        let mut g = Rng(i.wrapping_mul(2_654_435_761) | 1);
        let m = worn(&mut g);
        let (d, boxes) = ending(&mut g);
        let x = quiet(|| relay_art::finish::finish("SM_A", relay_art::build::Assembled { mesh: m.clone(), mats: vec![] }, &d, &boxes));
        let k = solids::give(&m);
        (format!("{:?}", d.collide).split('(').next().unwrap().to_string(), format!("made up {i}, {} faces", m.faces()), x.and_then(|x| both::finish("SM_A", &k.m, &d, &boxes, std::ptr::null_mut(), [1, 8][i as usize % 2], &x)))
    }).collect();
    tell(done);
}

/// Bodies whose pieces are as like as can be: which is cut first, and where, is told by their order alone.
#[test]
fn like_pieces() {
    let block = |x: f32, y: f32, z: f32, s: [f32; 3]| { let mut m = relay_art::shapes::shape_mesh(&Shape::Box { size: s.map(|x| x as f64), bev: 0., seg: 1 }, &Default::default()).unwrap(); m.transform(&Xf::translate([x as f64, y as f64, z as f64])); m };
    let join = |all: Vec<Mesh>| { let mut m = Mesh::new(); for a in &all { m.append(a) } m };
    let sheet = |outer: Vec<[f64; 2]>, holes: Vec<Vec<[f64; 2]>>| relay_art::shapes::shape_mesh(&Shape::Sheet { outer, holes, t: 0.25, bev: 0., seg: 1 }, &Default::default()).unwrap();
    let ring = |n: usize, r: f64| (0..n).map(|i| { let a = i as f64 / n as f64 * std::f64::consts::TAU; [r * a.cos(), r * a.sin()] }).collect::<Vec<_>>();
    let corner = |x: f32| sheet(vec![[0., 0.], [1., 0.], [1., 0.25], [0.25, 0.25], [0.25, 1.], [0., 1.]], vec![]).tap(|m| m.transform(&Xf::translate([x as f64, 0., 0.])));
    let all = vec![
        ("legs", join([(-1., -1.), (1., -1.), (1., 1.), (-1., 1.)].iter().map(|(x, y)| block(*x, *y, 0., [0.25, 0.25, 1.])).collect())),
        ("corners", join((0..5).map(|i| corner(i as f32 * 2.)).collect())),
        ("rings", join((0..3).map(|i| sheet(ring(8, 1.), vec![ring(8, 0.5)]).tap(|m| m.transform(&Xf::translate([i as f64 * 4., 0., 0.])))).collect())),
        ("cross", sheet(vec![[-0.25, -1.], [0.25, -1.], [0.25, -0.25], [1., -0.25], [1., 0.25], [0.25, 0.25], [0.25, 1.], [-0.25, 1.], [-0.25, 0.25], [-1., 0.25], [-1., -0.25], [-0.25, -0.25]], vec![])),
        ("comb", sheet((0..6).flat_map(|i| { let x = i as f64; [[x, if i == 0 { 0. } else { 0.5 }], [x, 2.], [x + 0.5, 2.], [x + 0.5, if i == 5 { 0. } else { 0.5 }]] }).rev().collect(), vec![])),
    ];
    let mut done = vec![];
    for (name, m) in &all { for most in 1..=12u8 { for threads in [1, 8] {
        let d = Done { collide: Collide::Convex(most), ao: 0., ..plain() };
        let x = relay_art::finish::finish("SM_A", relay_art::build::Assembled { mesh: m.clone(), mats: vec![] }, &d, &[]);
        let k = solids::give(m);
        done.push((name.to_string(), format!("{name}, at most {most}"), both::finish("SM_A", &k.m, &d, &[], std::ptr::null_mut(), threads, &x)));
    } } }
    tell(done);
}
trait Tap: Sized { fn tap(mut self, f: impl FnOnce(&mut Self)) -> Self { f(&mut self); self } }
impl Tap for Mesh {}

/// The way through: assets of the recipes made, joined and finished by the C, from what the recipe said to the last colour and hull.
#[test]
fn the_way_through() {
    let r = recipes();
    let files = Default::default();
    let mut seen = std::collections::HashSet::new();
    let mut all = vec![];
    for (f, r) in &r { for a in &r.assets {
        let foreign = |s: &Shape| solids::has(s, &|s| matches!(s, Solid::File { .. }));
        if a.done.is_none() || a.parts.is_empty() || a.parts.iter().any(|p| foreign(&p.shape)) || !seen.insert(format!("{:?}", a.parts)) { continue }
        all.push((f, a));
    } }
    let most: usize = std::env::var("MOST").ok().and_then(|n| n.parse().ok()).unwrap_or(90);              // MOST=400: all of them, seven minutes
    let step = (all.len() / most).max(1);
    println!("{} assets, one in {step} of them", all.len());
    // One memory of what was shut in, shared by all: it changes nothing.
    let mut home = solids::Mem::new();
    let kept = unsafe { both::hollow_open(&mut *home) } as usize;
    let done = all.par_iter().step_by(step).enumerate().map(|(i, (f, a))| {
        let threads = [1, 8][i % 2];
        let d = a.done.as_ref().unwrap();
        let mut mem = solids::Mem::new();
        let x = relay_art::build::assemble(a);
        let y = both::asset(&mut *mem, a, &files, threads);
        let r = match (x, y) {
            (Err(a), Err(b)) => if a == b { Ok(0) } else { Err(format!("\"{a}\" and \"{b}\"")) },
            (Ok(x), Ok(y)) => (|| {
                let n = solids::alike(&Ok(x.mesh.clone()), std::ptr::null(), &y).map_err(|e| format!("joined: {e}"))?;
                let x = relay_art::finish::finish(&a.name, x, d, &a.hulls);
                Ok(n + both::finish(&a.name, &y, d, &a.hulls, if i % 3 == 0 { std::ptr::null_mut() } else { kept as *mut _ }, threads, &x)?)
            })(),
            (a, b) => Err(format!("{:?} and {:?}", a.map(|_| ()), b.map(|_| ()))),
        };
        (f.to_string(), a.name.clone(), r)
    }).collect();
    unsafe { both::hollow_close(kept as *mut _) };
    tell(done);
}

// ------------------------------------------------------------------ tangents, and files made elsewhere
#[test]
fn tangents() {
    let every = recipes();
    let mut done = vec![];
    // Each recipe's finished assets by their own UVs, and made up ones by UVs that fold, mirror and vanish.
    let all: Vec<_> = every.iter().flat_map(|(f, r)| r.assets.iter().filter(|a| a.done.is_some() && !a.parts.is_empty()).step_by(9).map(move |a| (f, a))).collect();
    done.extend(all.par_iter().map(|(_, a)| {
        let d = Done { collide: Collide::No, ao: 0., ..a.done.clone().unwrap() };
        let r = quiet(|| relay_art::build::assemble(a).map(|x| relay_art::finish::finish(&a.name, x, &d, &[]))).and_then(|x| x).map_or(Ok(0), |x| x.mesh.v2s("uv").map_or(Ok(0), |uv| both::tangents(&x.mesh, uv)));
        ("recipes".to_string(), a.name.clone(), r)
    }).collect::<Vec<_>>());
    done.extend((0..2000u32).into_par_iter().map(|i| {
        let mut g = Rng(i.wrapping_mul(2_654_435_761) | 1);
        let mut m = worn(&mut g).weld([1e-6, 0.05, 0.2][i as usize % 3]).triangulate();
        m.layers.retain(|l| l.name != "normal");
        if one(&mut g, 2) { let d = Done { collide: Collide::No, ao: 0., sharp: r(&mut g, 5., 90.), ..plain() }; m = relay_art::finish::finish("a", relay_art::build::Assembled { mesh: m, mats: vec![] }, &d, &[]).mesh }
        // Some triangles that are none: two corners in one point.
        if one(&mut g, 3) { let v = Arc::make_mut(&mut m.corner_verts); for _ in 0..1 + g.next() % 5 { let f = g.next() as usize % (v.len() / 3).max(1) * 3; if f + 2 < v.len() { v[f + 1] = v[f] } } }
        let kind = g.next() % 5;
        let step = r(&mut g, 0.01, 1.) as f32;
        let uv: Vec<[f32; 2]> = (0..m.corners()).map(|c| { let p = m.positions[m.corner_verts[c] as usize]; match kind {
            0 => m.v2s("uv").map_or([p[0], p[1]], |u| u[c]),
            1 => [p[0].abs(), p[1]],                                                             // mirrored
            2 => [(p[0] / step).round() * step, (p[2] / step).round() * step],                   // many without any area
            3 => [g.f(), g.f()],
            _ => [p[0] + p[2], if p[1] > 0. { 0. } else { p[1] }],
        } }).collect();
        ("made up".to_string(), format!("made up {i}, kind {kind}, {} faces", m.faces()), quiet(|| both::tangents(&m, &uv)).and_then(|r| r))
    }).collect::<Vec<_>>());
    // Leaves of a book: many triangles on one edge, all lit alike, so that which goes with which is told by the order of its edges.
    done.extend((0..2000u32).into_par_iter().map(|i| {
        let mut g = Rng(i.wrapping_mul(2_654_435_761) | 1);
        let (mut at, mut tris) = (vec![], vec![]);
        for b in 0..1 + g.next() % 3 {
            let (x, k) = (b as f32 * 3., at.len() as u32);
            at.extend([[x, 0., 0.], [x, 0., 1.]]);
            for l in 0..1 + g.next() % 12 { at.push([x + g.f() - 0.5, g.f() + 0.1, g.f()]); let tip = if i % 3 == 0 { k + 2 } else { k + 2 + l }; let mut t = [k, k + 1, tip]; if one(&mut g, 2) { t.swap(0, 1) } t.rotate_left(g.next() as usize % 3); tris.push(t) }
        }
        for a in (1..tris.len()).rev() { tris.swap(a, g.next() as usize % (a + 1)) }
        let mut m = Mesh::from_triangles(at, &tris);
        m.set_layer("normal", Domain::Corner, Data::V3(Arc::new(vec![[0.6, 0., 0.8]; tris.len() * 3])));
        let uv: Vec<[f32; 2]> = m.corner_verts.iter().map(|v| { let p = m.positions[*v as usize]; [p[0] + p[2] * 0.3, p[1] + p[2]] }).collect();
        ("books".to_string(), format!("book {i}"), both::tangents(&m, &uv))
    }).collect::<Vec<_>>());
    // The one corner whose angle is another number when its cosine is not made an f64 first, beside a second face so that it counts.
    done.extend((0..4000u32).into_par_iter().map(|i| {
        let mut g = Rng(i.wrapping_mul(2_654_435_761) | 1);
        let x = f32::from_bits(0x3982_6222 - 4 + i % 9);
        let mut m = Mesh::from_triangles(vec![[0.; 3], [1., 0., 0.], [x, 1., 0.], [-g.f() - 0.1, g.f() - 0.5, 0.]], &[[0, 1, 2], [0, 2, 3]]);
        m.set_layer("normal", Domain::Corner, Data::V3(Arc::new(vec![[0., 0., 1.]; 6])));
        let own = [[0., 0.], [1., g.f()], [g.f() * 0.5, 1.], [-1., g.f() - 0.5]];
        let uv: Vec<[f32; 2]> = m.corner_verts.iter().map(|v| own[*v as usize]).collect();
        ("angles".to_string(), format!("angle {i}"), both::tangents(&m, &uv))
    }).collect::<Vec<_>>());
    tell(done);
}

/// Whether a surface of a .glb has a corner that is none of its own points.
fn past(f: &[u8]) -> bool {
    let long = u32::from_le_bytes(f[12..16].try_into().unwrap()) as usize;
    let doc: serde_json::Value = serde_json::from_slice(&f[20..20 + long]).unwrap();
    let bin = &f[28 + long..];
    let read = |i: &serde_json::Value| -> Option<(usize, u32)> {
        let a = &doc["accessors"][i.as_u64()? as usize];
        let v = &doc["bufferViews"][a["bufferView"].as_u64()? as usize];
        let n = match a["type"].as_str()? { "SCALAR" => 1, "VEC2" => 2, "VEC3" => 3, _ => 4 } * a["count"].as_u64()? as usize;
        let at = (v["byteOffset"].as_u64().unwrap_or(0) + a["byteOffset"].as_u64().unwrap_or(0)) as usize;
        let wide = match a["componentType"].as_u64()? { 5121 => 1, 5123 => 2, _ => 4 };
        let most = (0..n).filter_map(|k| bin.get(at + k * wide..at + (k + 1) * wide)).map(|b| match wide { 1 => b[0] as u32, 2 => u16::from_le_bytes([b[0], b[1]]) as u32, _ if a["componentType"] == 5126 => f32::from_le_bytes([b[0], b[1], b[2], b[3]]) as u32, _ => u32::from_le_bytes([b[0], b[1], b[2], b[3]]) }).max();
        Some((n, most.unwrap_or(0)))
    };
    doc["meshes"].as_array().into_iter().flatten().flat_map(|m| m["primitives"].as_array().into_iter().flatten()).any(|p| match (read(&p["attributes"]["POSITION"]), read(&p["indices"])) { (Some((n, _)), Some((_, most))) => most as usize >= n / 3, _ => false })
}

#[test]
fn files_read() {
    let n: u32 = std::env::var("N").ok().and_then(|n| n.parse().ok()).unwrap_or(20000);
    let r = recipes();
    let good: Vec<Vec<u8>> = r.iter().flat_map(|(_, r)| r.assets.iter().filter(|a| a.done.is_some() && !a.parts.is_empty()).step_by(25)).filter_map(|a| {
        let mut x = quiet(|| relay_art::build::assemble(a).map(|x| relay_art::finish::finish(&a.name, x, &Done { ao: 0., ..a.done.clone().unwrap() }, &a.hulls))).ok()?.ok()?;
        x.worn = x.mats.iter().take(1).cloned().collect();
        Some(relay_art::gltf::write_glb(&x))
    }).filter(|g| g.len() < 3_000_000).collect();
    let small: Vec<&Vec<u8>> = good.iter().filter(|g| g.len() < 200_000).collect();
    println!("{} files, {} of them small", good.len(), small.len());
    let mut done: Vec<_> = good.par_iter().map(|g| ("whole".to_string(), format!("{} bytes", g.len()), both::import(g, &relay_art::gltf::import(g, "given")))).collect();
    // A byte or some wrong, most of them where it says what is where. Where the Rust falls, the C has only to answer.
    done.extend((0..n).into_par_iter().map(|i| {
        let mut g = Rng(i.wrapping_mul(2_654_435_761) | 1);
        let mut f = small[i as usize % small.len()].clone();
        let long = u32::from_le_bytes(f[12..16].try_into().unwrap()) as usize;
        for _ in 0..1 + g.next() % 3 {
            let at = if one(&mut g, 12) { g.next() as usize % f.len() } else { 20 + g.next() as usize % long };
            match g.next() % 5 {
                0 => f[at] ^= 1 << (g.next() % 7),
                1 => { let k = f.len() - g.next() as usize % 60; f.truncate(k) }
                _ => if let Some(k) = (at..(20 + long).min(f.len())).find(|k| f[*k].is_ascii_digit()) { f[k] = b'0' + (g.next() % 10) as u8 },
            }
        }
        let x = quiet(|| relay_art::gltf::import(&f, "given"));
        let fell = x.is_err();
        // The Rust takes a corner that is past its own surface's points, for one of the next surface's or for none; the C does not.
        let r = match x { Ok(x) => both::import(&f, &x).or_else(|e| if e.ends_with("\"out of range\"") || e.ends_with("Some(\"out of range\")") { if past(&f) { Ok(0) } else { Err(e) } } else { Err(e) }), Err(_) => { let _ = both::import(&f, &Err(String::new())); Ok(0) } };
        (if fell { "spoilt, the Rust falls" } else { "spoilt" }.to_string(), format!("{i}"), r)
    }).collect::<Vec<_>>());
    tell(done);
}

/// `smoothed` of relay-solid's src/file.rs, but for its sort.
fn in_order(at: &[[f32; 3]]) -> Vec<[i16; 3]> {
    use relay_solid::{add, cross, dot, sub, unit};
    let flat: Vec<_> = at.as_chunks::<3>().0.iter().map(|p| cross(sub(p[1], p[0]), sub(p[2], p[0]))).collect();
    let ways: Vec<_> = flat.iter().map(|n| unit(*n)).collect();
    let mut order: Vec<u32> = (0..at.len() as u32).collect();
    let key = |i: u32| at[i as usize].map(f32::to_bits);
    order.sort_by_key(|i| key(*i));
    let mut out = vec![[0i16; 3]; at.len()];
    for here in order.chunk_by(|a, b| key(*a) == key(*b)) { for i in here {
        let way = ways[*i as usize / 3];
        let sum = here.iter().take(64).map(|j| *j as usize / 3).filter(|j| dot(ways[*j], way) > 0.82).fold(flat[*i as usize / 3], |sum, j| add(sum, flat[j]));
        out[*i as usize] = relay_solid::mesh::pack(if dot(sum, sum) > 0. { sum } else { way });
    } }
    out
}

#[test]
fn stl_read() {
    let done = (0..6000u32).into_par_iter().map(|i| {
        let mut g = Rng(i.wrapping_mul(2_654_435_761) | 1);
        let m = worn(&mut g).triangulate();
        let p = |c: usize| m.positions[m.corner_verts[c] as usize];
        let mut f: Vec<u8> = vec![];
        if i % 2 == 0 {
            f.extend([b' '; 80]); f.extend((m.faces() as u32).to_le_bytes());
            for t in 0..m.faces() { f.extend([0; 12]); for k in 0..3 { for x in p(t * 3 + k) { f.extend(x.to_le_bytes()) } } f.extend([0; 2]) }
        } else {
            let mut s = String::from(["solid a\n", "\u{2003}\n solid", "solid\tb\r\n"][g.next() as usize % 3]);
            for t in 0..m.faces().min(400) { s += "facet normal 0 0 0 outer loop\n"; for k in 0..3 { let [x, y, z] = p(t * 3 + k); s += &format!(" vertex {x} {y:e} {z:.4}\n") } s += "endloop endfacet\n" }
            f = s.into_bytes();
        }
        if one(&mut g, 2) { for _ in 0..1 + g.next() % 3 { let at = g.next() as usize % f.len(); match g.next() % 4 { 0 => f.truncate(at.max(1)), 1 => f[at] = b"0.-+eEinfna vx\n\xC3"[g.next() as usize % 16], 2 => f[at] ^= 1 << (g.next() % 8), _ => { f.remove(at); } } } }
        // The Rust adds up a point's faces in whatever order its unstable sort leaves them: here in that of the file, as the C does.
        let x = relay_solid::read(&f, &|_| None).map(|mut x| { x.facing = in_order(&x.at); x });
        // Read here as a .glb only what is one.
        let r = if f.starts_with(b"glTF") { Ok(0) } else { both::stl(&f, &x) };
        ((if i % 2 == 0 { "bytes" } else { "words" }).to_string(), format!("{i}"), r)
    }).collect();
    tell(done);
}

// ------------------------------------------------------------------ what is asked of it besides
#[repr(C)] #[derive(Clone, Copy)] struct CFrame { at: [f64; 3], t: [f64; 3], x: [f64; 3], y: [f64; 3], run: f64, bend: [f64; 3], much: f64 }
#[repr(C)] #[derive(Clone, Copy)] struct CSide { is: u32, way: [f32; 3] }
type L3 = List<[f64; 3]>;
type L2 = List<[f64; 2]>;
extern "C" {
    fn curve_clean(mem: *mut solids::Mem, p: L3) -> L3;
    fn curve_long(p: L3, closed: bool) -> f64;
    fn curve_even(mem: *mut solids::Mem, p: L3, n: usize, closed: bool) -> L3;
    fn curve_spline(mem: *mut solids::Mem, p: L3, closed: bool, each: usize) -> L3;
    fn curve_fair(mem: *mut solids::Mem, p: L3, closed: bool, each: usize) -> L3;
    fn curve_eased(mem: *mut solids::Mem, p: L2, sharp: f64) -> L2;
    fn curve_hang(mem: *mut solids::Mem, a: [f64; 3], b: [f64; 3], slack: f64, n: usize) -> L3;
    fn curve_helix(mem: *mut solids::Mem, r: f64, r2: f64, turns: f64, h: f64, each: usize) -> L3;
    fn curve_frames(mem: *mut solids::Mem, p: L3, closed: bool, up: *const [f64; 3]) -> List<CFrame>;
    fn curve_section(mem: *mut solids::Mem, name: *const std::ffi::c_char, w: f64, h: f64, seg: usize) -> L2;
    fn form_gear(mem: *mut solids::Mem, n: u32, m: f64, inside: bool) -> L2;
    fn form_holes(mem: *mut solids::Mem, how: *const std::ffi::c_char, w: f64, h: f64, cell: f64, wall: f64, rim: f64) -> Flats;
    fn form_rounder(mem: *mut solids::Mem, s: *const solids::CShape) -> solids::CShape;
    fn order_chain(tris: usize, share: *mut [f64; 4]) -> usize;
    fn order_screen(k: usize) -> f64;
    fn place_side(name: *const std::ffi::c_char, out: *mut CSide) -> bool;
    fn letter_middle(l: *mut List<CLetter>, size: f64);
    fn finish_rays(mem: *mut solids::Mem, from: List<[f32; 3]>, tris: List<[u32; 3]>, at: List<[f32; 3]>, n: List<[f32; 3]>, reach: f32, threads: u32) -> List<f32>;
}
#[test]
fn small_ones() {
    use both::{deep, deep_makers};
    use relay_art::model::{curve, form, order, place, text};
    let n3 = |a: &[[f64; 3]], b: L3| -> Result<usize, String> { if a.iter().flatten().map(|x| x.to_bits()).eq(b.get().iter().flatten().map(|x| x.to_bits())) { Ok(a.len() * 3) } else { Err(format!("{} and {} points", a.len(), b.n)) } };
    let n2 = |a: &[[f64; 2]], b: L2| -> Result<usize, String> { if a.iter().flatten().map(|x| x.to_bits()).eq(b.get().iter().flatten().map(|x| x.to_bits())) { Ok(a.len() * 2) } else { Err(format!("{} and {} points", a.len(), b.n)) } };
    let c = |s: &str| std::ffi::CString::new(s).unwrap();
    let mut done = vec![];
    for i in 0..3000u32 {
        let mut g = Rng(i.wrapping_mul(2_654_435_761) | 1);
        let mut mem = solids::Mem::new();
        let m: *mut solids::Mem = &mut *mem;
        let mut p: Vec<[f64; 3]> = (0..2 + g.next() % 9).map(|_| [r(&mut g, -1., 1.), r(&mut g, -1., 1.), if i % 3 == 0 { 0. } else { r(&mut g, -1., 1.) }]).collect();
        if one(&mut g, 4) { let k = g.next() as usize % p.len(); let q = p[k]; p.insert(k, q) }
        if one(&mut g, 6) { for q in &mut p { q[1] = 0.; q[2] = 0. } }
        let closed = one(&mut g, 2);
        let k = 1 + g.next() as usize % 12;
        let mut put = |what: &str, r: Result<usize, String>| done.push((what.to_string(), format!("{i}: {what} of {} points, closed {closed}, {k}", p.len()), r));
        let l = List::of(&p);
        unsafe {
            put("clean", n3(&curve::clean(&p), curve_clean(m, l)));
            put("long", if curve::length(&p, closed).to_bits() == curve_long(l, closed).to_bits() { Ok(1) } else { Err("".into()) });
            put("even", n3(&curve::even(&p, k, closed), curve_even(m, l, k, closed)));
            put("spline", n3(&curve::spline(&p, closed, k), curve_spline(m, l, closed, k)));
            put("fair", n3(&curve::fair(&p, closed, k), curve_fair(m, l, closed, k)));
            let flat: Vec<[f64; 2]> = p.iter().map(|q| [q[0], q[1]]).collect();
            let sharp = r(&mut g, 0., 170.);
            put("eased", n2(&curve::eased(&flat, sharp), curve_eased(m, List::of(&flat), sharp)));
            let slack = r(&mut g, 0.5, 2.);
            put("hang", n3(&curve::hang(p[0], p[p.len() - 1], slack, k + 1), curve_hang(m, p[0], p[p.len() - 1], slack, k + 1)));
            let [a, b, t, h] = [r(&mut g, 0.01, 1.), r(&mut g, 0.01, 1.), r(&mut g, -4., 4.), r(&mut g, -1., 1.)];
            put("helix", n3(&curve::helix(a, b, t, h, k + 3), curve_helix(m, a, b, t, h, k + 3)));
            let up = one(&mut g, 2).then_some([0.1, 0.2, 1.]);
            let (x, y) = (curve::frames(&p, closed, up), curve_frames(m, l, closed, up.as_ref().map_or(std::ptr::null(), |u| u)));
            let same = x.len() == y.n && x.iter().zip(y.get()).all(|(a, b)| [a.at, a.t, a.x, a.y, a.bend.0].iter().flatten().chain([&a.run, &a.bend.1]).map(|x| x.to_bits()).eq([b.at, b.t, b.x, b.y, b.bend].iter().flatten().chain([&b.run, &b.much]).map(|x| x.to_bits())));
            put("frames", if same { Ok(x.len() * 17) } else { Err(format!("{} and {} frames", x.len(), y.n)) });
            let name = ["round", "square", "diamond", "hexagon", "half_round", "angle", "channel", "tee", "i_beam", "rail", "blade", "strap", "ogee", "cove", "ovolo", "bead", "skirting", "crown", "architrave", "step", "gutter", "none"][i as usize % 22];
            put("section", n2(&curve::section(name, a, b, k + 1).unwrap_or_default(), curve_section(m, c(name).as_ptr(), a, b, k + 1)));
            let teeth = 4 + g.next() % 60;
            put("gear", n2(&form::gear(teeth, a * 0.1, closed), form_gear(m, teeth, a * 0.1, closed)));
            let how = ["hex", "round", "square", "slots", "diamond", "mesh", "none"][g.next() as usize % 7];
            let x = quiet(|| form::holes(how, a + 0.2, b + 0.2, 0.05 + t.abs() * 0.05, 0.01, 0.02));
            put("holes", x.and_then(|x| if bits(&x) == bits(&flats(form_holes(m, c(how).as_ptr(), a + 0.2, b + 0.2, 0.05 + t.abs() * 0.05, 0.01, 0.02))) { Ok(x.iter().map(|l| l.len()).sum()) } else { Err(how.into()) }));
            let mut share = [0.; 4];
            let tris = g.next() as usize % [100, 5000, 200_000, 9_000_000][i as usize % 4];
            let x = order::chain(tris);
            let n = order_chain(tris, &mut share);
            let screens: Vec<f64> = (1..=n).map(|k| order_screen(k)).collect();
            put("chain", if x == share[..n] && order::screens(n) == screens { Ok(n * 2) } else { Err(format!("{tris}: {x:?} and {share:?}")) });
            let mut side = CSide { is: 9, way: [0.; 3] };
            let side_name = place::Side::NAMES.get(i as usize % 13).copied().unwrap_or("left");
            let y = place_side(c(side_name).as_ptr(), &mut side);
            put("side", match (place::Side::named(side_name), y) { (None, false) => Ok(1), (Some(place::Side::Way(w)), true) if side.is == 0 && w == side.way => Ok(4), (Some(place::Side::Sides), true) if side.is == 1 => Ok(1), (Some(place::Side::All), true) if side.is == 2 => Ok(1), _ => Err(side_name.into()) });
            let letters = vec![(flat.clone(), vec![flat.clone()])];
            let mut of = both::into(m, &[CLetter { outer: both::into(m, &flat), holes: both::into(m, &[both::into(m, &flat)]) }]);
            let x = text::middle(letters, a);
            letter_middle(&mut of, a);
            put("middle", n2(&x[0].0, of.get()[0].outer).and_then(|_| n2(&x[0].1[0], of.get()[0].holes.get()[0])));
            if i % 10 == 0 {
                let s = body(&mut g);
                let files = Default::default();
                let k = deep(&s);
                let x = relay_art::shapes::shape_mesh(&form::rounder(&s), &files);
                put("rounder", solids::ask(|mem, out| { let k = form_rounder(mem, &k); both::shape_mesh(mem, &k, &deep_makers(&files, 1), out) }, &x));
                if let Ok(mesh) = relay_art::shapes::shape_mesh(&s, &files) {
                    let mesh = mesh.triangulate();
                    let tris: Vec<[u32; 3]> = mesh.corner_verts.as_chunks::<3>().0.to_vec();
                    let n = relay_art::rig::smooth_normals(&mesh);
                    let x = relay_art::finish::rays_from(&relay_mesh::bvh::Bvh::of(&mesh).wide(), &mesh.positions, &n, 0.4);
                    let y = finish_rays(m, List::of(&mesh.positions), List::of(&tris), List::of(&mesh.positions), List::of(&n), 0.4, 1 + i % 2 * 7);
                    put("rays", if x.iter().map(|x| x.to_bits()).eq(y.get().iter().map(|x| x.to_bits())) { Ok(x.len()) } else { Err("rays".into()) });
                }
            }
        }
    }
    tell(done);
}

#[test]
#[ignore = "a measurement"]
fn speed() {
    let every = recipes();
    let files = Default::default();
    let best = |n: usize, f: &mut dyn FnMut(usize)| (0..n).map(|i| { let t = std::time::Instant::now(); f(i); t.elapsed().as_secs_f64() * 1e3 }).fold(f64::MAX, f64::min);
    let mut ops: Vec<&Op> = vec![];
    // What is handed in is the Rust's on both sides, and of no use here.
    let foreign = |o: &Op| { let s = format!("{o:?}"); ["Grown(", "Forged(", "Tied(", "Vehicle(", "Fasten(", "Hat("].iter().any(|w| s.contains(w)) };
    let mut seen = std::collections::HashSet::new();
    let only = std::env::var("ONLY").unwrap_or_default();      // a kind of step, and no more than that
    for (_, r) in &every { for a in &r.assets { for p in &a.parts { let mut l = vec![]; steps(&p.shape, &mut l); for o in l { if !foreign(o) && seen.insert(format!("{o:?}")) { ops.push(o) } } } } }
    for kind in 0..20 { let mut g = Rng(77 * kind + 1); for _ in 0..12 { ops.push(Box::leak(Box::new(op(&mut g, kind)))) } }
    let mut by: BTreeMap<String, Vec<&Op>> = BTreeMap::new();
    for o in ops { by.entry(named(o)).or_default().push(o) }
    let mut meshes: Vec<(String, Mesh)> = every.iter().flat_map(|(_, r)| &r.assets).filter(|a| a.done.is_some() && !a.parts.is_empty()).step_by(6).filter_map(|a| Some((a.name.clone(), quiet(|| relay_art::build::assemble(a)).ok()?.ok()?.mesh))).filter(|m| m.1.faces() < 400_000).collect();
    meshes.sort_by_key(|m| std::cmp::Reverse(m.1.faces()));
    let mut meshes = vec![meshes[0].clone(), meshes[2].clone(), meshes[meshes.len() / 3].clone()];
    meshes.dedup_by_key(|m| m.0.clone());
    for threads in [1usize, 8] {
        let pool = rayon::ThreadPoolBuilder::new().num_threads(threads).build().unwrap();
        for (kind, l) in by.iter().filter(|(k, _)| only.is_empty() || **k == only) {
            let r = best(5, &mut |_| pool.install(|| for o in l { let _ = std::hint::black_box(quiet(|| relay_art::model::work(o, &files))); }));
            let c = best(5, &mut |_| for o in l { both::run(o, &files, threads as u32) });
            println!("{kind}, {} of them, {threads} threads: Rust {r:.1} ms, C {c:.1} ms, {:.0} %", l.len(), c / r * 100.);
        }
        for (name, m) in meshes.iter().filter(|_| only.is_empty()) {
            for (nth, what, collide) in [(1, "normals, dirt, colour", Collide::No), (2, "with a hull", Collide::Hull), (3, "in pieces", Collide::Convex(8))] {
                // Another size each time: what is shut in is remembered by the Rust, and here by neither.
                let d = Done { collide, ..plain() };
                let sized = |i: usize| { let mut m = m.clone(); m.transform(&Xf::scale([1. + i as f64 * 1e-3 + threads as f64 * 0.01 + nth as f64 * 0.1; 3])); m };
                let all: Vec<Mesh> = (0..3).map(sized).collect();
                let given: Vec<_> = all.iter().map(solids::give).collect();
                let r = best(3, &mut |i| { pool.install(|| std::hint::black_box(relay_art::finish::finish("a", relay_art::build::Assembled { mesh: all[i].clone(), mats: vec![] }, &d, &[]))); });
                let c = best(3, &mut |i| both::finish_only(&given[i].m, &d, threads as u32));
                println!("{name} finished, {what}, {} faces, {threads} threads: Rust {r:.1} ms, C {c:.1} ms, {:.0} %", m.faces(), c / r * 100.);
            }
        }
    }
    let mut m = meshes[0].1.triangulate();
    m.layers.retain(|l| l.name != "normal");
    let m = &m;
    let uv: Vec<[f32; 2]> = m.corner_verts.iter().map(|v| { let p = m.positions[*v as usize]; [p[0] + p[2], p[1]] }).collect();
    let r = best(5, &mut |_| { std::hint::black_box(relay_art::tex::bake::tangents(m, &uv)); });
    let k = solids::give(m);
    let c = best(5, &mut |_| both::tangents_only(&k.m, &uv));
    println!("tangents, {} faces: Rust {r:.1} ms, C {c:.1} ms, {:.0} %", m.faces(), c / r * 100.);
}
