//! Finished pictures: light is neither made nor lost, what is clear is clear, the same picture is
//! the same bytes, and the call answers with what an agent acts on.

use relay_art::render::eye::View;
use relay_art::render::light::{Light, World};
use relay_art::render::material::Material;
use relay_art::render::scene::{Catch, Scene, Thing};
use relay_art::render::pool;
use relay_art::render::shoot::{by_bands, develop, shoot, Film, Shot, Tone};
use relay_art::render::trace::Rules;
use relay_art::service::Service;
use relay_mesh::math::{Xf, V3};
use relay_mesh::{Data, Domain, Mesh};
use serde_json::{json, Value};
use std::path::PathBuf;
use std::sync::Arc;

/// A smooth ball of radius 1 round the origin.
fn ball() -> Mesh {
    let (n, m) = (24u32, 48u32);
    let at = |i: u32, j: u32| -> V3 {
        let (a, b) = (i as f32 / n as f32 * std::f32::consts::PI, j as f32 / m as f32 * std::f32::consts::TAU);
        [a.sin() * b.cos(), a.sin() * b.sin(), -a.cos()]
    };
    let mut points = vec![[0., 0., -1.]];
    points.extend((1..n).flat_map(|i| (0..m).map(move |j| at(i, j))));
    points.push([0., 0., 1.]);
    let id = |i: u32, j: u32| if i == 0 { 0 } else if i == n { (n - 1) * m + 1 } else { 1 + (i - 1) * m + j % m };
    let tris: Vec<[u32; 3]> = (0..n).flat_map(|i| (0..m).flat_map(move |j| [[id(i, j), id(i, j + 1), id(i + 1, j + 1)], [id(i, j), id(i + 1, j + 1), id(i + 1, j)]])).filter(|t| t[0] != t[1] && t[1] != t[2] && t[0] != t[2]).collect();
    let normals = tris.iter().flatten().map(|v| points[*v as usize]).collect();
    let mut m = Mesh::from_triangles(points, &tris);
    m.set_layer("normal", Domain::Corner, Data::V3(Arc::new(normals)));
    m
}

/// A square of half-size `r` at a height, facing up.
fn slab(r: f32, z: f32) -> Mesh {
    Mesh::from_triangles(vec![[-r, -r, z], [r, -r, z], [r, r, z], [-r, r, z]], &[[0, 1, 2], [0, 2, 3]])
}

fn film(things: &[(&Mesh, Material)], lights: Vec<Light>, world: World, catch: Option<Catch>, view: &View, see_world: bool, samples: u32) -> Film {
    let mats: Vec<[Material; 1]> = things.iter().map(|t| [t.1.clone().ready()]).collect();
    let list: Vec<Thing> = things.iter().zip(&mats).map(|(t, m)| Thing { mesh: t.0, mats: m, xf: Xf::IDENTITY, seen: true, subject: true }).collect();
    let scene = Scene::new(&list, lights, world.into(), catch);
    let eye = view.fit([48, 48], things[0].0.positions.iter().copied(), [0.; 3], 1.5);
    let rules = Rules { depth: 64, caustics: false, clamp: 1e6, world: see_world, behind: [0.5; 3] };
    shoot(&scene, &eye, &Shot { size: [48, 48], samples, noise: 0., until: None, seed: 0, rules, exposure: 1., clean: false })
}

/// Paper, a white-ish ball and a glass one on it, a lamp that is small and one that is not: what a
/// product picture is made of. `shared` is whether light is shared between pixels.
fn still(size: [u32; 2], samples: u32, noise: f32, shared: bool, clean: bool, rows: Option<usize>) -> Film {
    let small = |at: V3, r: f32| { let mut m = ball(); m.positions = Arc::new(m.positions.iter().map(|p| std::array::from_fn(|k| p[k] * r + at[k])).collect()); m };
    let (paper, solid, glass) = (slab(12., -1.), small([-0.8, 0., -0.2], 0.8), small([0.9, -0.3, -0.3], 0.7));
    let mats = [
        [Material { color: [0.8; 3], rough: 0.9, ..Default::default() }.ready()],
        [Material { color: [0.8, 0.3, 0.2], rough: 0.4, ..Default::default() }.ready()],
        [Material { glass: 1., rough: 0., color: [1.; 3], ..Default::default() }.ready()],
    ];
    let list: Vec<Thing> = [&paper, &solid, &glass].into_iter().zip(&mats).map(|(m, k)| Thing { mesh: m, mats: k, xf: Xf::IDENTITY, seen: true, subject: true }).collect();
    let lights = vec![Light::area([3., -3., 4.], [0.; 3], [1.5; 2], false, [500.; 3]), Light::ball([-3., -2., 2.], 0.05, [60.; 3])];
    let mut scene = Scene::new(&list, lights, World::even([0.5; 3]).into(), None);
    let eye = View { tilt: 20., ..Default::default() }.fit(size, solid.positions.iter().chain(glass.positions.iter()).copied(), [0.; 3], 2.);
    let shot = Shot { size, samples, noise, until: None, seed: 3, rules: Rules { depth: 32, caustics: false, clamp: 6., world: true, behind: [0.5; 3] }, exposure: 1., clean };
    if shared {
        pool::fill(&mut scene, &eye, &shot, [0.; 3], 2.);
        let n = scene.pool.as_ref().unwrap().patches;
        assert!(n > 5, "{n} patches");
    }
    match rows {
        Some(r) => by_bands(&scene, &eye, &shot, true, r),
        None => develop(&scene, &eye, &shot, true),
    }
}

fn mean(f: &Film, over: impl Fn(usize) -> bool) -> V3 {
    let list: Vec<usize> = (0..f.light.len()).filter(|i| over(*i)).collect();
    assert!(!list.is_empty());
    std::array::from_fn(|k| list.iter().map(|i| f.light[*i][k]).sum::<f32>() / list.len() as f32)
}

fn close(c: V3, want: f32, by: f32, what: &str) {
    assert!(c.iter().all(|c| (c - want).abs() < by), "{what}: {c:?}, {want} wanted");
}

#[test]
fn a_white_ball_in_white_light_is_not_there() {
    let b = ball();
    let white = Material { color: [1.; 3], ..Default::default() };
    for (what, m) in [
        ("matte", Material { shine: 0., ..white.clone() }),
        ("plastic", Material { rough: 0.3, ..white.clone() }),
        ("metal", Material { metal: 1., rough: 0.5, ..white.clone() }),
        ("mirror", Material { metal: 1., rough: 0., ..white.clone() }),
        ("coated", Material { metal: 0.5, coat: 1., ..white.clone() }),
        ("glass", Material { glass: 1., rough: 0., ..white.clone() }),
        ("frosted", Material { glass: 1., rough: 0.4, ..white.clone() }),
        ("pane", Material { glass: 1., thin: true, rough: 0., ..white.clone() }),
    ] {
        // Light finds its way out of rough glass by many turns, so that one takes more paths.
        let samples = if what == "frosted" { 512 } else { 64 };
        let f = film(&[(&b, m)], Vec::new(), World::even([1.; 3]), None, &View::default(), true, samples);
        close(mean(&f, |i| f.subject[i] > 0.99), 1., 0.025, what);
        // And nowhere is there a seam, a ring or a dark edge.
        let worst = (0..f.light.len()).map(|i| (f.light[i][1] - 1.).abs()).fold(0., f32::max);
        assert!(worst < 0.25, "{what}: {worst} off at worst");
    }
    // A grey one gives back its share and no more: nothing of it sees itself.
    let grey = Material { color: [0.5; 3], shine: 0., ..Default::default() };
    let f = film(&[(&b, grey)], Vec::new(), World::even([1.; 3]), None, &View::default(), true, 64);
    close(mean(&f, |i| f.subject[i] > 0.99), 0.5, 0.01, "grey");
}

#[test]
fn lamps_give_the_light_their_numbers_say() {
    let floor = slab(1., 0.);
    let half = Material { color: [0.5; 3], shine: 0., ..Default::default() };
    let top = View { tilt: 90., flat: true, ..Default::default() };
    let near = |f: &Film| mean(f, |i| (i % 48).abs_diff(24) < 4 && (i / 48).abs_diff(24) < 4);
    let pi = std::f32::consts::PI;
    let lit = |l: Light| near(&film(&[(&floor, half.clone())], vec![l], World::even([0.; 3]), None, &top, true, 128));
    // A sun of 3 W/m2 straight down, on a half grey: 3 x 0.5 / pi.
    close(lit(Light::sun([0., 0., 1.], 2., [3.; 3])), 3. * 0.5 / pi, 0.01, "sun");
    // Slanted, by its cosine.
    close(lit(Light::sun([0., 0.866, 0.5], 1., [3.; 3])), 1.5 * 0.5 / pi, 0.01, "low sun");
    // A small ball of 100 W, 2 m up: 100 / (4 pi 2^2) a square metre there, as Blender has it, over pi.
    close(lit(Light::ball([0., 0., 2.], 0.02, [100.; 3])), 100. / (4. * pi * 4.) / pi * 0.5, 0.02, "ball");
    // A small box of 100 W gives its middle 100 / (pi 2^2).
    close(lit(Light::area([0., 0., 2.], [0.; 3], [0.05; 2], false, [100.; 3])), 100. / (pi * 4.) * 0.5 / pi, 0.05, "box");
}

#[test]
fn what_is_clear_is_clear_and_a_shadow_is_only_dark() {
    let b = ball();
    let view = View { tilt: 35., fill: 0.5, ..Default::default() };
    let sky = || World::even([0.4; 3]);
    let solid = film(&[(&b, Material::default())], vec![Light::sun([0.3, -0.2, 1.], 3., [3.; 3])], sky(), Some(Catch { z: -1., color: 0.3 }), &view, false, 32);
    let p = solid.print(Tone::Plain, 1., None, 1.);
    let at = |x: usize, y: usize| p.px[y * 48 + x];
    assert!((at(24, 24)[3] - 1.).abs() < 1e-3, "the ball is solid: {:?}", at(24, 24));
    assert!(at(1, 1)[3] < 0.02 && at(46, 1)[3] < 0.02, "nothing in the corners: {:?}", at(1, 1));
    // Somewhere under it the floor is dark and has no light of its own.
    let dark = (0..48 * 48).filter(|i| solid.subject[*i] == 0.).map(|i| p.px[i]).max_by(|a, b| a[3].total_cmp(&b[3])).unwrap();
    assert!(dark[3] > 0.4 && dark[3] < 1. && dark[0] < 1e-3, "{dark:?}");

    let red = Material { glass: 1., rough: 0., thin: true, color: [0.9, 0.2, 0.2], ..Default::default() };
    let pane = film(&[(&b, red)], Vec::new(), World::even([0.; 3]), None, &view, false, 32);
    let p = pane.print(Tone::Plain, 1., None, 1.);
    let q = p.px[24 * 48 + 24];
    // Two sides of red glass: what is behind shows by the least of its colours, and is stained.
    assert!(q[3] > 0.8 && q[3] < 0.99 && q[0] > q[1] * 3., "{q:?}");
}

#[test]
fn as_many_threads_as_there_are_draw_the_same() {
    let b = ball();
    let shiny = Material { rough: 0.3, coat: 1., ..Default::default() };
    let draw = |n: usize| rayon::ThreadPoolBuilder::new().num_threads(n).build().unwrap().install(|| {
        let mut f = film(&[(&b, shiny.clone())], vec![Light::area([3., -3., 3.], [0.; 3], [1.; 2], true, [300.; 3])], World::even([0.2; 3]), None, &View::default(), false, 24);
        (f.light, f.clear, f.shade) = f.cleaned();
        f.bloom(0.2, 1.);
        f.print(Tone::Neutral, 1., None, 1.).png(false)
    });
    assert!(draw(1) == draw(5));
    // Nor does it matter to light that is shared who found it first, or to a picture how much of it is
    // held at a time.
    let still = |n: usize, rows: Option<usize>| rayon::ThreadPoolBuilder::new().num_threads(n).build().unwrap().install(|| still([128, 200], 64, 0.05, true, true, rows).print(Tone::Neutral, 1., None, 1.).png(true));
    let one = still(1, None);
    assert!(one == still(5, None), "another number of threads");
    assert!(one == still(5, Some(16)) && one == still(3, Some(48)), "in bands");
}

#[test]
fn light_shared_between_pixels_is_neither_made_nor_lost() {
    // White things that see mostly each other, in white light, are as bright as it.
    let (floor, b) = (slab(3., -1.), ball());
    let white = || [Material { color: [1.; 3], shine: 0., ..Default::default() }.ready()];
    let (m, k) = (white(), white());
    let list = [Thing { mesh: &floor, mats: &m, xf: Xf::IDENTITY, seen: true, subject: true }, Thing { mesh: &b, mats: &k, xf: Xf::IDENTITY, seen: true, subject: true }];
    let mut scene = Scene::new(&list, Vec::new(), World::even([1.; 3]).into(), None);
    let eye = View { tilt: 30., ..Default::default() }.fit([128, 128], b.positions.iter().copied(), [0.; 3], 1.5);
    let rules = Rules { depth: 64, caustics: false, clamp: 1e6, world: true, behind: [0.5; 3] };
    let shot = Shot { size: [128, 128], samples: 32, noise: 0., until: None, seed: 0, rules, exposure: 1., clean: false };
    pool::fill(&mut scene, &eye, &shot, [0.; 3], 1.5);
    let n = scene.pool.as_ref().unwrap().patches;
    assert!(n > 20, "{n} patches");
    let f = shoot(&scene, &eye, &shot);
    close(mean(&f, |_| true), 1., 0.01, "white in white");
    // Paper, lamps and glass: the same as every path followed to its end, part by part of the picture.
    let (a, b) = (still([192, 144], 64, 0., false, false, None), still([192, 144], 64, 0., true, false, None));
    for i in 0..36 {
        let part = |f: &Film| mean(f, |p| (p % 192) / 32 + p / 192 / 24 * 6 == i);
        let (a, b) = (part(&a), part(&b));
        assert!((0..3).all(|k| (a[k] - b[k]).abs() < 0.02 + a[k] * 0.04), "part {i}: {a:?} alone, {b:?} shared");
    }
}

#[test]
fn few_samples_leave_no_specks() {
    // The usual ask for a picture against many times its samples: nothing stands out that is not there.
    let (few, many) = (still([192, 144], 256, 0.04, true, true, None), still([192, 144], 1024, 0., false, false, None));
    let shown = |f: &Film| f.print(Tone::Neutral, 1., None, 1.).rgba8();
    let (few, many) = (shown(&few), shown(&many));
    let mut off: Vec<i32> = few.iter().zip(&many).map(|(a, b)| *a as i32 - *b as i32).collect();
    let rms = (off.iter().map(|x| (x * x) as f32).sum::<f32>() / off.len() as f32).sqrt();
    off.sort();
    assert!(rms < 5., "{rms} of 255 off");
    assert!(off[off.len() - 1] < 90, "a speck {} too bright", off[off.len() - 1]);
}

#[test]
fn what_is_in_glass_is_lit() {
    // A grey ball in a glass one, by a small lamp that only a bent path would find.
    let (inner, outer) = (ball(), ball());
    let small = |m: &Mesh, r: f32| { let mut m = m.clone(); m.positions = Arc::new(m.positions.iter().map(|p| p.map(|x| x * r)).collect()); m };
    let inner = small(&inner, 0.4);
    let grey = Material { color: [0.5; 3], ..Default::default() };
    let glass = Material { glass: 1., rough: 0., color: [1.; 3], ..Default::default() };
    let lamp = || vec![Light::ball([1., -5., 4.], 0.05, [2000.; 3])];
    let view = View { from: Some([0., -8., 2.]), to: Some([0.; 3]), lens: 200., ..Default::default() };
    let middle = |f: &Film| mean(f, |i| (i % 48).abs_diff(24) < 3 && (i / 48).abs_diff(24) < 3)[1];
    let bare = middle(&film(&[(&inner, grey.clone())], lamp(), World::even([0.; 3]), None, &view, true, 64));
    let cased = middle(&film(&[(&inner, grey), (&outer, glass)], lamp(), World::even([0.; 3]), None, &view, true, 64));
    assert!(bare > 0.1 && cased > bare * 0.6 && cased < bare * 1.2, "{bare} bare, {cased} in glass");
}

// ------------------------------------------------------------------ the call

struct Tree(PathBuf);

impl Tree {
    fn new(name: &str, recipe: &str) -> Tree {
        let d = std::env::temp_dir().join(format!("relay-art-render-{name}-{}", std::process::id()));
        let _ = std::fs::remove_dir_all(&d);
        std::fs::create_dir_all(&d).unwrap();
        std::fs::write(d.join("a.star"), recipe).unwrap();
        Tree(d)
    }

    fn call(&self, s: &Service, more: Value) -> Value {
        let mut v = json!({"op": "render", "root": self.0, "path": "a.star"});
        v.as_object_mut().unwrap().extend(more.as_object().unwrap().clone());
        s.handle(&v)
    }

    fn read(&self, rel: &Value) -> Vec<u8> {
        std::fs::read(self.0.join(rel.as_str().unwrap())).unwrap()
    }
}

impl Drop for Tree {
    fn drop(&mut self) {
        let _ = std::fs::remove_dir_all(&self.0);
    }
}

const RECIPE: &str = r##"
a = Asset("SM_Cup")
a.box((.1, .1, .1), at=(0, 0, .05), mat="Gold", bev=.01)
a.box((.04, .04, .12), at=(.08, 0, .06), mat="RedPlastic", bev=.004)
a.done(ao=0)
render("Hero", of="SM_Cup", light="icon", size=96, sizes=[32], samples=16, floor="shadow")
render("Round", of="SM_Cup", light="soft", camera={"tilt": 90, "across": .4}, size=40, samples=8, glow=True, mats={"Gold": {"emit": "#ff8800", "power": 2}}, sheet={"turns": 4, "cols": 2, "gap": 2})
"##;

#[test]
fn a_recipes_picture_is_the_same_bytes_and_drawn_once() {
    let t = Tree::new("same", RECIPE);
    let s = Service::new(Default::default());
    let v = t.call(&s, json!({"name": "Hero"}));
    assert_eq!(v["ok"], true, "{v}");
    assert_eq!((v["path"].as_str(), v["width"].as_u64()), (Some(".relay-art/renders/Hero.png"), Some(96)));
    let first = t.read(&v["path"]);
    let covers = v["subject"]["covers"].as_f64().unwrap();
    assert!((20. ..75.).contains(&covers), "{v}");
    assert!(v["noise"].as_f64().unwrap() > 0. && v["samples"]["most"] == 16 && v["findings"].is_array());
    let small = png::Decoder::new(std::io::Cursor::new(t.read(&v["sizes"][0]))).read_info().unwrap();
    assert_eq!((small.info().width, small.info().color_type), (32, png::ColorType::Rgba));

    // Again: from what was kept. Drawn anew: the same.
    assert_eq!(t.call(&s, json!({"name": "Hero"}))["cached"], true);
    let again = t.call(&s, json!({"name": "Hero", "fresh": true}));
    assert!(again["cached"].is_null() && t.read(&again["path"]) == first, "the same picture twice");
    // A picture someone changed is not passed off as the one asked for; nor is another seed.
    std::fs::write(t.0.join(".relay-art/renders/Hero.png"), b"x").unwrap();
    assert!(t.call(&s, json!({"name": "Hero"}))["cached"].is_null() && t.read(&v["path"]) == first);
    assert!(t.call(&s, json!({"name": "Hero", "seed": 1}))["cached"].is_null() && t.read(&v["path"]) != first);
}

#[test]
fn a_sheet_says_where_each_picture_is() {
    let t = Tree::new("sheet", RECIPE);
    let s = Service::new(Default::default());
    let v = t.call(&s, json!({"name": "Round", "out": "art/round.png"}));
    assert_eq!(v["ok"], true, "{v}");
    assert_eq!((v["width"].as_u64(), v["height"].as_u64()), (Some(82), Some(82)));
    let j: Value = serde_json::from_slice(&t.read(&json!("art/round.json"))).unwrap();
    assert_eq!(j["cells"].as_array().unwrap().len(), 4);
    assert_eq!((j["cells"][3]["x"].as_u64(), j["cells"][3]["y"].as_u64(), j["cells"][3]["turn"].as_f64()), (Some(42), Some(42), Some(270.)));
    assert_eq!((j["image"].as_str(), j["pixels_per_metre"].as_f64()), (Some("round.png"), Some(100.)));
    // Turned with the thing: the red is right of the gold, then behind it (up, from above).
    let pic = |rel: &str| {
        let bytes = t.read(&json!(rel));
        let mut r = png::Decoder::new(std::io::Cursor::new(bytes)).read_info().unwrap();
        let mut b = vec![0; r.output_buffer_size().unwrap()];
        r.next_frame(&mut b).unwrap();
        move |x: usize, y: usize| b[(y * 82 + x) * 4 + 3]
    };
    let p = pic("art/round.png");
    assert!(p(20 + 8, 20) > 5 && p(20 - 8, 20) == 0 && p(42 + 20, 20 - 8) > 5 && p(42 + 20, 20 + 8) == 0);
    // Its light alone: where the gold is, and not where the red is.
    let g = pic("art/round.glow.png");
    assert!(g(20, 20) > 200 && g(20 + 9, 20) < 5);
}

#[test]
fn what_cannot_be_drawn_says_what_can() {
    let t = Tree::new("wrong", RECIPE);
    let s = Service::new(Default::default());
    for (ask, want) in [
        (json!({}), "Hero, Round"),
        (json!({"name": "Heros"}), "did you mean \"Hero\""),
        (json!({"of": "SM_Cap"}), "did you mean \"SM_Cup\""),
        (json!({"of": "SM_Cup", "mats": {"Golf": {"rough": 0.1}}}), "did you mean \"Gold\""),
        (json!({"of": "SM_Cup", "ligth": "icon"}), "did you mean `light`"),
        (json!({"of": "SM_Cup", "out": "../x.png"}), "worktree"),
        (json!({"of": "SM_Cup", "mats": {"Gold": {"color_map": "/etc/passwd"}}}), "worktree"),
        (json!({"of": "SM_Cup", "sheet": {"clip": "Walk"}}), "clip"),
        (json!({"of": "SM_Cup", "env": "none.hdr"}), "none.hdr"),
    ] {
        let v = t.call(&s, ask.clone());
        assert!(v["ok"] == false && v["error"]["message"].as_str().unwrap().contains(want), "{ask}: {v}");
    }
    // In a recipe, on the line that has it.
    std::fs::write(t.0.join("a.star"), "a = Asset(\"SM_A\")\na.box((1, 1, 1))\na.done()\nrender(\"X\", of=\"SM_A\", camera={\"trun\": 3})\n").unwrap();
    let v = t.call(&s, json!({}));
    assert!(v["error"]["at"]["line"] == 4 && v["error"]["message"].as_str().unwrap().contains("`turn`"), "{v}");
}

#[test]
fn what_is_painted_is_drawn_painted() {
    let root = std::env::temp_dir().join(format!("relay-art-painted-{}", std::process::id()));
    let _ = std::fs::remove_dir_all(&root);
    std::fs::create_dir_all(&root).unwrap();
    let root = root.canonicalize().unwrap();
    let paint = |out: &str| format!(".texture({{'Paper': tex.layer(color = '#e01010', rough = .9)}}, size = 256, out = '{out}')");
    std::fs::write(root.join("p.star"), format!("a = Asset('SM_A')\na.add(solid.box((1, 1, 1)), 'Paper')\na{}.done()\nb = Asset('SM_B')\nb.add(solid.box((1, 1, 1)), 'Paper')\nb{}.done()\nf = Figure('SK_F')\nf.bone('root')\nf.add(solid.box((1, 1, 1)), 'Paper', bone = 'root')\nf{}\nf.done()\n", paint("glb"), paint("png"), paint("glb"))).unwrap();
    let s = Service::new(Default::default());
    for of in ["SM_A", "SM_B", "SK_F"] {
        let a = s.handle(&json!({"op": "render", "root": root, "path": "p.star", "of": of, "light": "none", "env": "#ffffff", "camera": "front", "size": 64}));
        assert_eq!(a["ok"], true, "{of}: {a}");
        let mut p = png::Decoder::new(std::io::Cursor::new(std::fs::read(root.join(a["path"].as_str().unwrap())).unwrap())).read_info().unwrap();
        let mut px = vec![0; p.output_buffer_size().unwrap()];
        p.next_frame(&mut px).unwrap();
        let mid = &px[(32 * 64 + 32) * 4..][..4];
        assert!(mid[0] > 120 && mid[1] < 70 && mid[2] < 70 && mid[3] == 255, "{of}: {mid:?}");
    }
    let _ = std::fs::remove_dir_all(&root);
}
