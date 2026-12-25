//! What grows and what is built from one call: sound, seeded, as large as it was asked to be, and
//! sparser far away without falling apart.

use relay_art::check::{check, Config, Severity};
use relay_art::engine::{Engine, Outcome};
use relay_art::service::Service;
use serde_json::json;
use std::sync::Arc;

fn build(src: &str) -> Vec<Outcome> {
    let (r, out, _) = Engine::default().build("w.star", src, &[]).unwrap_or_else(|e| panic!("{src}: {e}"));
    for o in &out {
        let bad: Vec<String> = check(&o.built, r.assets.iter().find(|a| a.name == o.name), Config::default().rules_for(&o.name)).findings.iter().filter(|f| f.severity == Severity::Error && f.check != "budget").map(|f| f.message.clone()).collect();
        assert!(bad.is_empty(), "{}: {bad:?}", o.name);
    }
    out
}

fn one(thing: &str, done: &str) -> Arc<relay_art::engine::Built> {
    build(&format!("a = Asset('SM_X')\na.add({thing}, **({{'mat': 'Rock'}} if type({thing}) == 'solid' else {{}}))\na.done(ao = 0, {done})\n"))[0].built.clone()
}

fn fault(thing: &str) -> String {
    Engine::default().build("w.star", &format!("a = Asset('SM_X')\na.add({thing}, 'Rock')\na.done()\n"), &[]).err().unwrap_or_else(|| panic!("{thing} should fail")).to_string()
}

fn size(b: &relay_art::engine::Built) -> [f32; 3] { std::array::from_fn(|k| b.report.bbox_max[k] - b.report.bbox_min[k]) }

#[test]
fn a_seed_is_one_thing_and_the_next_its_brother() {
    for t in ["world.rock(1.5, 'crag', seed = {})", "world.tree('birch', height = 5, seed = {})", "world.plant('fern', seed = {})", "world.wall('rubble', seed = {})", "world.prop('barrel', seed = {})", "world.terrain(200, 40, 'hills', res = 129, seed = {})"] {
        let of = |seed: u32| one(&t.replace("{}", &seed.to_string()), "collide = 'none'").glb.clone();
        // On one thread it is what it is on many.
        let alone = rayon::ThreadPoolBuilder::new().num_threads(1).build().unwrap().install(|| of(3));
        assert!(of(3) == alone, "{t}: the same bytes each time");
        assert!(of(4) != alone, "{t}: another seed is another");
    }
}

#[test]
fn every_kind_there_is_comes_out_sound() {
    let mut src = String::from("def one(n, k):\n    a = Asset('SM_' + n)\n    a.add(k)\n    a.done(ao = 0, collide = 'none')\n");
    for k in ["ashlar", "rubble", "brick", "timber", "planks", "plaster"] { for (n, o) in [("a", "door = (1.1, .9, 2), window = (3, .8, 1, 1)"), ("b", "arch = True, door = True, age = .8"), ("c", "gable = 1.5, window = True, age = .4")] { src += &format!("one('wall_{k}_{n}', world.wall('{k}', {o}))\n") } }
    for k in ["doric", "tuscan", "square", "twisted"] { src += &format!("one('col_{k}', world.column('{k}'))\none('col_{k}_old', world.column('{k}', age = .9))\n") }
    for k in ["stone", "wood", "spiral"] { src += &format!("one('st_{k}', world.stairs('{k}'))\n") }
    for k in ["slate", "shingle", "clay"] { src += &format!("one('rf_{k}', world.roof('{k}', length = 2, span = 2, age = .5))\n") }
    for k in ["flagstone", "cobble", "planks"] { src += &format!("one('fl_{k}', world.floor('{k}', length = 2))\n") }
    for k in ["picket", "rail", "iron"] { src += &format!("one('fc_{k}', world.fence('{k}', age = .6))\n") }
    for k in ["barrel", "crate", "chest", "bucket", "book", "ladder", "sack", "cart", "tent"] { src += &format!("one('p_{k}', world.prop('{k}'))\none('p_{k}_old', world.prop('{k}', age = 1, seed = 7))\n") }
    for k in ["wine", "potion", "flask", "jug"] { src += &format!("one('p_{k}', world.prop('bottle', style = '{k}'))\n") }
    for k in ["jar", "amphora", "bowl", "vase", "urn"] { src += &format!("one('p_{k}', world.prop('pot', style = '{k}'))\n") }
    for k in ["grass", "reed", "fern", "roots", "stump", "mushroom", "crystal", "flowers", "moss", "vines", "rootfall", "meadow", "litter", "log", "snag"] { src += &format!("one('g_{k}', world.plant('{k}'))\n") }
    for k in ["oak", "birch", "maple", "poplar", "willow", "pine", "spruce", "palm", "dead", "bush", "umbrella", "cloud", "giant"] { src += &format!("one('t_{k}', world.tree('{k}', height = 4))\n") }
    src += "one('goods', world.goods())\none('t_heart', world.tree('giant', height = 40, heart = .7))\n";
    src += "one('arch', world.arch())\none('arch_old', world.arch(age = .9))\n";
    let out = build(&src);
    assert!(out.len() > 70);
    for o in &out { assert!(o.built.report.triangles > 20 && o.built.report.flipped_edges == 0, "{}: {:?}", o.name, o.built.report) }
    // A tree is as high as it was asked, and with no word on triangles never more than an asset may be.
    for o in out.iter().filter(|o| o.name.starts_with("t_") && o.name != "t_heart") {
        let r = &o.built.report;
        assert!((r.bbox_max[2] - 4.).abs() < 0.32 && r.triangles <= 110_000, "{}: {:?}", o.name, r);
    }
}

#[test]
fn a_tree_has_no_more_triangles_than_are_said() {
    let tris = |more: &str| one(&format!("world.tree('oak', height = 14, seed = 2{more})"), "collide = 'none'").report.triangles;
    let (none, few, many) = (tris(""), tris(", tris = 30000"), tris(", tris = 400000"));
    assert!((60_000..=110_000).contains(&none) && (18_000..=30_000).contains(&few) && (200_000..=400_000).contains(&many), "{none} by itself, {few} of 30000, {many} of 400000");
}

#[test]
fn pieces_meet_where_they_should() {
    for k in ["ashlar", "rubble", "brick", "plaster"] {
        let s = one(&format!("world.wall('{k}', length = 3.7, height = 2.45)"), "collide = 'none'");
        assert!((size(&s)[0] - 3.7).abs() < 0.03 && s.report.bbox_min[0].abs() < 0.015 && (size(&s)[2] - 2.45).abs() < 0.03, "{k}: {:?}", s.report);
    }
    let s = one("world.stairs(height = 1.4, width = 2, run = 2.1)", "collide = 'none'");
    assert!((size(&s)[2] - 1.4).abs() < 0.02 && (s.report.bbox_max[1] - 2.1).abs() < 0.03, "{:?}", s.report);
    // A doorway can be walked through.
    let w = one("world.wall('ashlar', length = 4, height = 3, door = (2, 1, 2.1))", "collide = 'none'");
    let through = w.finished.mesh.positions.iter().any(|p| (p[0] - 2.).abs() < 0.42 && p[2] < 2.0 && p[2] > 0.1);
    assert!(!through, "something stands in the doorway");
}

#[test]
fn trees_grow_sparser_and_sway_from_the_root_up() {
    let t = one("world.tree('oak', height = 6, seed = 1)", "collide = 'convex', lods = 'auto'");
    assert_eq!(t.lods.len(), 3);
    assert!(t.lods.windows(2).all(|w| w[1].0 < w[0].0) && t.lods[2].0 * 10 < t.report.triangles, "{:?}", t.lods.iter().map(|l| l.0).collect::<Vec<_>>());
    assert!((size(&t)[2] - 6.).abs() < 0.7, "{:?}", t.report);
    // What stands still is all that stops a body: no hull reaches out to the leaves.
    let wide = t.finished.collision.iter().flat_map(|c| c.positions.iter()).map(|p| p[0].hypot(p[1])).fold(0f32, f32::max);
    assert!(!t.finished.collision.is_empty() && wide < size(&t)[0] * 0.4, "{} pieces, {wide} of {:?}", t.finished.collision.len(), size(&t));
    let Some(relay_mesh::Data::Rgba8(c)) = t.finished.mesh.layer("color").map(|l| l.data.clone()) else { panic!("no colour") };
    let sway = |low: bool| t.finished.mesh.corner_verts.iter().zip(c.iter()).filter(|(v, _)| (t.finished.mesh.positions[**v as usize][2] < 0.3) == low).map(|(_, c)| c[3]).max().unwrap();
    assert!(sway(true) < 20 && sway(false) > 150, "{} at its foot, {} in its crown", sway(true), sway(false));
}

#[test]
fn rocks_are_light_and_as_large_as_asked() {
    for k in ["boulder", "crag", "layered", "slab", "pebble", "cliff"] {
        let r = one(&format!("world.rock((2, 1.4, 1), '{k}', fine = 70)"), "collide = 'hull'");
        assert!(r.report.closed && r.report.triangles <= 18_000, "{k}: {:?}", r.report);
        let s = size(&r);
        assert!((s[0] - 2.).abs() < 0.12 && (s[2] - 1.).abs() < 0.12 && r.report.bbox_min[2].abs() < 0.02, "{k}: {s:?}");
    }
}

#[test]
fn water_runs_down_the_land_and_a_landscape_is_written() {
    let d = std::env::temp_dir().join(format!("relay-art-land-{}", std::process::id()));
    let _ = std::fs::remove_dir_all(&d);
    std::fs::create_dir_all(&d).unwrap();
    let root = d.canonicalize().unwrap();
    std::fs::write(root.join("l.star"), "a = Asset('SM_Vale')\na.add(world.terrain(400, 80, 'mountains', res = 253, name = 'Vale', pads = [(50, 30, 25)]), 'Land')\na.done(ao = 0, collide = 'none')\n").unwrap();
    let s = Service::new(Default::default());
    let a = s.handle(&json!({"op": "export", "root": root.to_string_lossy(), "recipe": "l.star", "dir": "out"}));
    assert_eq!(a["ok"], true, "{a}");
    let png = std::fs::read(root.join("out/Vale_Height.png")).unwrap();
    let mut r = png::Decoder::new(std::io::Cursor::new(&png)).read_info().unwrap();
    assert_eq!((r.info().width, r.info().height, r.info().bit_depth), (253, 253, png::BitDepth::Sixteen));
    let mut buf = vec![0; r.output_buffer_size().unwrap()];
    r.next_frame(&mut buf).unwrap();
    let h: Vec<u16> = buf.as_chunks::<2>().0.iter().map(|b| u16::from_be_bytes(*b)).collect();
    assert!(*h.iter().max().unwrap() as u32 - *h.iter().min().unwrap() as u32 > 20_000, "it uses the sixteen bits it has");
    // Few places inside it are lower than all about them: water finds its way out.
    let n = 253usize;
    let pits = (1..n - 1).flat_map(|y| (1..n - 1).map(move |x| (x, y))).filter(|(x, y)| (0..9).filter(|k| *k != 4).all(|k| h[(y + k / 3 - 1) * n + x + k % 3 - 1] > h[y * n + x])).count();
    assert!(pits * 200 < n * n, "{pits} pits");
    // The place kept to build on is level.
    let at = |x: f64, y: f64| h[((0.5 - y / 400.) * (n - 1) as f64) as usize * n + ((x / 400. + 0.5) * (n - 1) as f64) as usize] as i32;
    let alt = |x: f64, y: f64| h[((0.5 + y / 400.) * (n - 1) as f64) as usize * n + ((x / 400. + 0.5) * (n - 1) as f64) as usize] as i32;
    let level = |f: &dyn Fn(f64, f64) -> i32| [(40., 30.), (60., 30.), (50., 20.), (50., 40.)].iter().map(|p| (f(p.0, p.1) - f(50., 30.)).abs()).max().unwrap();
    assert!(level(&at).min(level(&alt)) < 700, "{} {}", level(&at), level(&alt));
    for m in ["Rock", "Soil", "Flow", "Grass"] { assert!(root.join(format!("out/Vale_{m}.png")).exists(), "{m}") }
    let _ = std::fs::remove_dir_all(&d);
}

#[test]
fn odd_input_is_answered_in_words() {
    for (bad, says) in [
        ("world.rock(1, 'bolder')", "boulder"),
        ("world.rock(0)", ""),
        ("world.rock((1, float('nan'), 1))", ""),
        ("world.tree('oka')", "oak"),
        ("world.tree('oak', height = -3)", ""),
        ("world.wall('ashlar', length = 2, door = (1.9, 1, 2))", "fit"),
        ("world.wall('ashlar', length = 2000)", "200"),
        ("world.prop('barrel', style = 'wine')", "bottle"),
        ("world.prop('barell')", "barrel"),
        ("world.terrain(100, 20, pads = [(0, 0)])", ""),
        ("world.plant('gras')", "grass"),
        ("world.stair()", "stairs"),
    ] {
        let e = fault(bad);
        assert!(e.contains(says) && !e.contains("panick"), "{bad}: {e}");
    }
    // Tiny and huge are only small and large.
    for t in ["world.wall('brick', length = .2, height = .1, thick = .05)", "world.wall('rubble', length = 45, height = 18)", "world.prop('crate', size = .01)", "world.prop('pot', size = 9)", "world.stairs(height = .05)", "world.column(height = 18)", "world.fence('iron', length = .3)", "world.floor('cobble', length = 45)", "world.roof('clay', length = 40, span = 20)"] {
        assert!(one(t, "collide = 'none'").report.triangles < 400_000, "{t}");
    }
}

#[test]
fn the_topics_example_builds() {
    let doc = relay_art::spec::topic("generators").unwrap();
    let out = build(doc.split("```\n").nth(1).unwrap().trim_end_matches("```"));
    assert!(out.len() >= 2);
}
