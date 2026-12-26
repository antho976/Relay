//! Finished pictures: light is neither made nor lost, what is clear is clear, the same picture is
//! the same bytes, and the call answers with what an agent acts on.

use relay_art::render::eye::View;
use relay_art::render::light::{Light, World};
use relay_art::render::material::{Laid, Material, Picture};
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
    let list: Vec<Thing> = things.iter().zip(&mats).map(|(t, m)| Thing { mesh: t.0, mats: m, xf: Xf::IDENTITY, seen: true, subject: true, many: &[] }).collect();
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
    let list: Vec<Thing> = [&paper, &solid, &glass].into_iter().zip(&mats).map(|(m, k)| Thing { mesh: m, mats: k, xf: Xf::IDENTITY, seen: true, subject: true, many: &[] }).collect();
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

/// Skin and wax are lit where light comes out of them again, once: as bright as the same colour of stone, by a lamp as by the sky.
#[test]
fn what_light_wanders_in_is_no_brighter_than_stone() {
    let b = ball();
    for (what, shine) in [("wax", 0.), ("skin", 0.04)] {
        let stone = Material { color: [0.6; 3], shine, rough: 0.5, ..Default::default() };
        let soft = Material { soft: 0.002, ..stone.clone() };
        let lamp = || vec![Light::sun([0., -1., 0.4], 2., [3.; 3])];
        for (light, lamps, world) in [("lamp", true, 0.), ("sky", false, 1.)] {
            let of = |m: &Material| { let f = film(&[(&b, m.clone())], if lamps { lamp() } else { Vec::new() }, World::even([world; 3]), None, &View::default(), true, 128); mean(&f, |i| f.subject[i] > 0.99) };
            let (hard, soft) = (of(&stone)[1], of(&soft)[1]);
            assert!((soft / hard - 1.).abs() < 0.12, "{what} by {light}: {soft} against {hard}");
        }
    }
}

/// The wall of a wrinkle in skin's picture leans far over, and is no cut for it: as much light comes out there, of every colour.
#[test]
fn a_wrinkle_in_skin_is_no_wound() {
    let mut b = ball();
    let uv: Vec<[f32; 2]> = b.tris().flatten().map(|v| { let p = b.positions[v as usize]; [0.5 + 0.4 * p[0], 0.5 + 0.4 * p[2]] }).collect();
    b.set_layer("uv", Domain::Corner, Data::V2(Arc::new(uv)));
    // Down a wall 78 degrees steep, as a picture has it.
    let px: Vec<u8> = (0..64).flat_map(|_| [128u8, 3, 154, 255]).collect();
    let mut png = Vec::new();
    let mut e = png::Encoder::new(&mut png, 8, 8);
    e.set_color(png::ColorType::Rgba);
    e.write_header().unwrap().write_image_data(&px).unwrap();
    let wall = Laid::plain(Arc::new(Picture::read(&png).unwrap()), 1.);
    let skin = Material { color: [0.8, 0.6, 0.5], soft: 0.004, shine: 0., ..Default::default() };
    let of = |m: Material| { let f = film(&[(&b, m)], Vec::new(), World::even([1.; 3]), None, &View { tilt: 0., ..Default::default() }, true, 256); mean(&f, |i| (i / 48).abs_diff(24) < 3 && (i % 48).abs_diff(24) < 3) };
    let (plain, wall) = (of(skin.clone()), of(Material { normal_map: Some((wall, 1.)), ..skin }));
    println!("in a wrinkle {wall:?}, beside it {plain:?}");
    for k in 0..3 { assert!((wall[k] / plain[k] - 1.).abs() < 0.12, "in a wrinkle {wall:?}, beside it {plain:?}") }
}

/// Skin bent at an elbow has smooth sides that lean far off its faces: what comes out there still comes out.
#[test]
fn skin_whose_smooth_side_leans_is_as_bright() {
    let b = ball();
    let mut bent = b.clone();
    let lean = |p: [f32; 3]| { let n = [p[0], p[1], p[2] + 3. * (p[0] * p[0] + p[1] * p[1] + p[2] * p[2]).sqrt()]; let l = (n[0] * n[0] + n[1] * n[1] + n[2] * n[2]).sqrt(); n.map(|x| x / l) };
    bent.set_layer("normal", Domain::Corner, Data::V3(Arc::new(b.tris().flatten().map(|v| lean(b.positions[v as usize])).collect())));
    let skin = Material { color: [0.8, 0.6, 0.5], shine: 0., ..Default::default() };
    let of = |m: &Mesh, soft: f32| { let f = film(&[(m, Material { soft, ..skin.clone() })], Vec::new(), World::even([1.; 3]), None, &View { tilt: 0., ..Default::default() }, true, 256); mean(&f, |i| (i / 48).abs_diff(24) < 3 && (i % 48).abs_diff(24) < 3) };
    let (even, leant) = (of(&b, 0.06), of(&bent, 0.06));
    println!("leaning {leant:?}, even {even:?}");
    for k in 0..3 { assert!(leant[k] / even[k] > 0.85, "leaning {leant:?}, even {even:?}") }
    // As small and as far from the middle of the world as an elbow: it is not in its own way there.
    let there = |m: &Mesh| { let mut m = m.clone(); m.positions = m.positions.iter().map(|p| [p[0] * 0.05, 0.1 + p[1] * 0.05, 1.17 + p[2] * 0.05]).collect::<Vec<_>>().into(); m };
    let (small, slight) = (of(&there(&b), 0.003), of(&there(&bent), 0.003));
    println!("there leaning {slight:?}, even {small:?}");
    for k in 0..3 { assert!(slight[k] / small[k] > 0.85, "there leaning {slight:?}, even {small:?}") }
}

/// Where a bent arm's skin lies within itself, light under the upper sheet comes out by that one, not into the flesh by the lower.
#[test]
fn skin_that_lies_within_itself_is_no_darker() {
    let b = ball();
    let n = b.positions.len() as u32;
    let skin = Material { color: [0.8, 0.6, 0.5], soft: 0.06, shine: 0., ..Default::default() };
    let of = |m: &Mesh| { let f = film(&[(m, skin.clone())], Vec::new(), World::even([1.; 3]), None, &View { tilt: 0., ..Default::default() }, true, 256); mean(&f, |i| (i / 48).abs_diff(24) < 3 && (i % 48).abs_diff(24) < 3) };
    let two = |k: f32| {
        let at: Vec<[f32; 3]> = b.positions.iter().copied().chain(b.positions.iter().map(|p| p.map(|x| x * k))).collect();
        let tris: Vec<[u32; 3]> = b.tris().chain(b.tris().map(|t| t.map(|v| v + n))).collect();
        let mut m = Mesh::from_triangles(at, &tris);
        m.set_layer("normal", Domain::Corner, Data::V3(Arc::new(tris.iter().flatten().map(|v| b.positions[(*v % n) as usize]).collect())));
        m
    };
    // The lower one 2 mm under it, and one so small that it is out of the way.
    let (near, far) = (of(&two(0.98)), of(&two(0.01)));
    println!("over another {near:?}, alone {far:?}");
    for k in 0..3 { assert!((near[k] / far[k] - 1.).abs() < 0.03, "over another {near:?}, alone {far:?}") }
}

/// One flesh in two materials, as a head and the body it sits on, is lit as one: no line runs where they meet.
#[test]
fn light_under_skin_goes_on_into_the_next_material() {
    let b = ball();
    let half = |up: bool| {
        let tris: Vec<[u32; 3]> = b.tris().filter(|t| (t.iter().map(|v| b.positions[*v as usize][2]).sum::<f32>() > 0.) == up).collect();
        let mut m = Mesh::from_triangles(b.positions.to_vec(), &tris);
        m.set_layer("normal", Domain::Corner, Data::V3(Arc::new(tris.iter().flatten().map(|v| b.positions[*v as usize]).collect())));
        m
    };
    let (up, down) = (half(true), half(false));
    let skin = Material { color: [0.8, 0.6, 0.5], soft: 0.06, shine: 0., ..Default::default() };
    let of = |things: &[(&Mesh, Material)]| { let f = film(things, Vec::new(), World::even([1.; 3]), None, &View { tilt: 0., ..Default::default() }, true, 256); mean(&f, |i| (23..25).contains(&(i / 48)) && (i % 48).abs_diff(24) < 9) };
    let (one, two) = (of(&[(&b, skin.clone())]), of(&[(&up, skin.clone()), (&down, skin.clone())]));
    for k in 0..3 { assert!((two[k] / one[k] - 1.).abs() < 0.02, "where they meet {two:?}, {one:?} on one") }
    // Two colors run into each other there, and neither side is darker than the darker of them.
    let dark = Material { color: [0.4, 0.3, 0.25], ..skin.clone() };
    let (pale, deep, both) = (of(&[(&b, skin.clone())]), of(&[(&b, dark.clone())]), of(&[(&up, skin), (&down, dark)]));
    for k in 0..3 { assert!(both[k] > deep[k] * 1.1 && both[k] < pale[k] * 0.95, "between {pale:?} and {deep:?} is {both:?}") }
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
        f.bloom(0.2, 1., 48.);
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
    let list = [Thing { mesh: &floor, mats: &m, xf: Xf::IDENTITY, seen: true, subject: true, many: &[] }, Thing { mesh: &b, mats: &k, xf: Xf::IDENTITY, seen: true, subject: true, many: &[] }];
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

#[test]
fn a_lamp_behind_a_pane_shines_in_a_wet_floor_without_specks() {
    let upright = |r: f32, y: f32, z: f32| Mesh::from_triangles(vec![[-r, y, z - r], [r, y, z - r], [r, y, z + r], [-r, y, z + r]], &[[0, 1, 2], [0, 2, 3]]);
    let (floor, lamp, pane) = (slab(9., 0.), upright(0.25, 2.2, 0.8), upright(1.5, 1.8, 1.55));
    let wet = Material { color: [0.05; 3], rough: 0.22, ..Default::default() };
    let shines = Material { color: [0.; 3], emit: [30.; 3], ..Default::default() };
    let clear = Material { glass: 1., thin: true, rough: 0., color: [1.; 3], ..Default::default() };
    let view = View { from: Some([0., -5., 1.6]), to: Some([0., 0.2, 0.]), lens: 70., ..Default::default() };
    let of = |things: &[(&Mesh, Material)]| film(things, Vec::new(), World::even([0.; 3]), None, &view, true, 64);
    let bare = of(&[(&floor, wet.clone()), (&lamp, shines.clone())]);
    let paned = of(&[(&floor, wet), (&lamp, shines), (&pane, clear)]);
    // The nearer half of the picture is floor alone.
    let near = |i: usize| i / 48 > 26;
    let (a, b) = (mean(&bare, near)[1], mean(&paned, near)[1]);
    assert!(a > 0.02 && (0.82..1.0).contains(&(b / a)), "{a} bare, {b} behind a pane");
    // How far each point is from the one beside it.
    let rough = |f: &Film| { let v: Vec<f32> = (0..48 * 48).filter(|i| near(*i) && i % 48 > 0).map(|i| (f.light[i][1] - f.light[i - 1][1]).powi(2)).collect(); (v.iter().sum::<f32>() / v.len() as f32).sqrt() };
    assert!(rough(&paned) < rough(&bare) * 1.35, "{} bare, {} behind a pane", rough(&bare), rough(&paned));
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
fn a_look_at_a_figure_says_which_clips_it_did_not_make() {
    let t = Tree::new("want", "f = Figure('SK_A')\nf.human(tris=8000)\nf.done()\nf.clip('Ease', loop=True).idle(.3)\nf.clip('Nod', .3).key(.2, 'head', (20, 0, 0))\n");
    let s = Service::new(Default::default());
    let small = |of: Value| t.call(&s, json!({"of": of, "size": 32, "samples": 1, "gpu": false, "light": "soft"}));
    let left = |v: &Value| v["not_looked_at"].as_str().unwrap_or_else(|| panic!("{v}")).split(':').next().unwrap().to_string();
    assert_eq!(left(&small(json!("SK_A"))), "clips Ease, Nod");
    assert_eq!(left(&small(json!({"of": "SK_A", "clip": "Nod", "time": 0.1}))), "clips Ease");
    // Said of a picture that was kept too.
    let kept = small(json!({"of": "SK_A", "clip": "Nod", "time": 0.1}));
    assert_eq!((left(&kept), &kept["cached"]), ("clips Ease".into(), &json!(true)));
    let one = |v: Value| s.handle(&{ let mut q = json!({"root": t.0, "path": "a.star"}); q.as_object_mut().unwrap().extend(v.as_object().unwrap().clone()); q });
    assert_eq!(left(&one(json!({"op": "rig", "clip": "Ease"}))), "clips Nod");
    assert_eq!(left(&one(json!({"op": "film", "clip": "Ease", "frames": 2, "size": 64}))), "clips Nod");
    // What is wrong is said by all there is, and a build leaves nothing out.
    let wrong = small(json!({"of": "SK_A", "clip": "Bow"}));
    assert!(wrong["error"]["message"].as_str().is_some_and(|m| m.contains("Ease, Nod")), "{wrong}");
    let all = s.handle(&json!({"op": "build", "root": t.0, "recipe": "a.star"}));
    assert!(all["not_looked_at"].is_null() && all["figures"][0]["clips"].as_array().is_some_and(|c| c.len() == 2), "{all}");
}

/// A camera on a head is level with its eyes: one at its bone looks up its nose.
#[test]
fn a_camera_on_a_head_is_level_with_its_eyes() {
    let t = Tree::new("eyes", "f = Figure('SK_A')\nf.human(tris=6000)\nf.eyes()\nf.done()\n");
    let s = Service::new(Default::default());
    for near in [0.05, 0.12] {
        let v = t.call(&s, json!({"of": {"of": "SK_A", "mats": {"Eye": "#00ff00"}}, "samples": 8, "gpu": false, "light": "soft", "size": 120, "camera": {"on": "head", "near": near, "turn": 0, "tilt": 0}}));
        assert_eq!(v["ok"], true, "{v}");
        let file = t.read(&v["path"]);
        let mut shot = png::Decoder::new(std::io::Cursor::new(&file)).read_info().unwrap();
        let mut all = vec![0; shot.output_buffer_size().unwrap()];
        let of = shot.next_frame(&mut all).unwrap();
        let wide = of.line_size / of.width as usize;
        let rows: Vec<u32> = all[..of.buffer_size()].chunks(wide).enumerate().filter(|(_, p)| p[1] > 60 && p[1] as u32 > 2 * p[0].max(p[2]) as u32).map(|(i, _)| i as u32 / of.width).collect();
        assert!(rows.len() > 12, "{} places of its eyes are seen", rows.len());
        let mid = rows.iter().sum::<u32>() as f32 / rows.len() as f32 / 120.;
        assert!((0.38..0.62).contains(&mid), "at {near} its eyes are {mid} of the way down the picture");
    }
}

/// A small picture of all of a figure waits for no larger paint than it can show; a near one and a build have all of it.
#[test]
fn a_figure_is_painted_no_larger_than_its_picture_shows() {
    let t = Tree::new("enough", "f = Figure('SK_A')\nf.human(tris=4000)\nf.texture(tex.body(f), size=2048)\nf.done()\n");
    let s = Service::new(Default::default());
    let of = |more: Value| { let mut q = json!({"of": "SK_A", "samples": 1, "gpu": false, "light": "soft"}); q.as_object_mut().unwrap().extend(more.as_object().unwrap().clone()); t.call(&s, q) };
    let said = |v: &Value| { assert_eq!(v["ok"], true, "{v}"); v["notes"].to_string().contains("painted at 1024 px here") };
    assert!(said(&of(json!({"size": 200}))));
    // Nearer, larger, and in the file: all of it, though a smaller one is kept by now.
    assert!(!said(&of(json!({"size": 200, "camera": {"on": "head"}}))));
    assert!(!said(&of(json!({"size": 1400}))));
    let built = s.handle(&json!({"op": "build", "root": t.0, "recipe": "a.star"}));
    assert_eq!(built["figures"][0]["texture"]["size"], 2048, "{built}");
    // Where the whole of it is in hand it is used, and nothing is said; a call that has not got it makes the small one.
    assert!(!said(&of(json!({"size": 210}))));
    assert!(said(&t.call(&Service::new(Default::default()), json!({"of": "SK_A", "samples": 1, "gpu": false, "light": "soft", "size": 210}))));
}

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

/// What `crop` draws is that part of the whole picture, and says so when it cannot be.
#[test]
fn a_part_of_a_picture_is_drawn_alone() {
    let t = Tree::new("crop", RECIPE);
    let s = Service::new(Default::default());
    let ask = json!({"name": "Hero", "size": 96, "sizes": [], "samples": 64, "vignette": 0.4, "background": "#808080"});
    let with = |more: Value| { let mut v = ask.clone(); v.as_object_mut().unwrap().extend(more.as_object().unwrap().clone()); t.call(&s, v) };
    let whole = with(json!({}));
    let (w, n, all) = open(&t.read(&whole["path"]));
    let part = with(json!({"crop": [24, 32, 40, 48]}));
    assert_eq!((part["ok"].as_bool(), part["width"].as_u64(), part["height"].as_u64()), (Some(true), Some(40), Some(48)), "{part}");
    assert_ne!(part["path"], whole["path"], "the whole picture is not written over");
    let (pw, pn, bit) = open(&t.read(&part["path"]));
    let off: u64 = (0..48).flat_map(|y| (0..40).map(move |x| (x, y))).map(|(x, y)| (0..3).map(|c| bit[(y * pw + x) * pn + c].abs_diff(all[((y + 32) * w + x + 24) * n + c]) as u64).sum::<u64>()).sum();
    assert!(off < 40 * 48 * 3 * 6, "{} of 255 off a pixel", off as f64 / (40. * 48. * 3.));
    // In shares of it, and finer.
    let near = with(json!({"crop": [0.25, 0.25, 0.5, 0.5], "zoom": 3}));
    assert_eq!((near["width"].as_u64(), near["height"].as_u64()), (Some(144), Some(144)), "{near}");
    for (more, says) in [(json!({"crop": [80, 0, 40, 40]}), "not inside"), (json!({"zoom": 2}), "crop=")] {
        let v = with(more);
        assert!(v["ok"] == false && v.to_string().contains(says), "{v}");
    }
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

/// A picture's channels and bytes.
fn open(b: &[u8]) -> (usize, usize, Vec<u8>) {
    let mut r = png::Decoder::new(std::io::Cursor::new(b)).read_info().unwrap();
    let mut b = vec![0; r.output_buffer_size().unwrap()];
    let i = r.next_frame(&mut b).unwrap();
    (i.width as usize, i.color_type.samples(), b)
}

/// Every kind of answer the call has, by the graphics card and by the processor: skipped where there is no such card.
#[test]
fn a_call_brings_the_same_by_the_card() {
    let t = Tree::new("card", RECIPE);
    let s = Service::new(Default::default());
    for ((what, ask), clean) in [
        ("whole", json!({"name": "Hero", "samples": 64})),
        ("part", json!({"name": "Hero", "samples": 64, "crop": [24, 32, 40, 48], "zoom": 2})),
        ("lens", json!({"name": "Hero", "samples": 64, "camera": {"lens": 50, "fstop": 0.5}})),
        ("sheet", json!({"name": "Round", "samples": 64})),
        ("sprite", json!({"name": "Round", "samples": 64, "relief": true})),
        ("petals", json!({"name": "Hero", "samples": 64, "shutter": 0.5, "effects": [{"kind": "petals", "many": 3, "loop": 4}]})),
        ("snow", json!({"name": "Hero", "samples": 64, "shutter": 0.5, "effects": [{"kind": "snow", "many": 3, "loop": 4}]})),
        ("motes", json!({"name": "Hero", "samples": 64, "shutter": 0.5, "motes": ["dust", "embers"]})),
    ].into_iter().flat_map(|a| [(a.clone(), true), (a, false)]).map(|((w, mut a), clean)| { a["denoise"] = json!(clean); ((w, a), clean) }) {
        let by = |gpu: bool| { let mut v = ask.clone(); v["gpu"] = json!(gpu); v["out"] = json!(format!("art/{what}{gpu}.png")); t.call(&s, v) };
        let (card, hand) = (by(true), by(false));
        assert!(card["ok"] == true && hand["ok"] == true, "{what}: {card} {hand}");
        assert_eq!(hand["drawn_by"], "processor", "{what}");
        if what == "whole" && card["drawn_by"] != "graphics card" {
            eprintln!("skipped: {}", card["drawn_by"]);
            return;
        }
        assert_eq!(card["drawn_by"], "graphics card", "{what}");
        for file in ["path", "glow", "normal", "depth"].into_iter().filter(|f| !hand[f].is_null()) {
            let ((_, _, a), (_, _, b)) = (open(&t.read(&card[file])), open(&t.read(&hand[file])));
            let (off, most) = a.iter().zip(&b).fold((0u64, 0), |(s, m), (a, b)| (s + a.abs_diff(*b) as u64, m.max(a.abs_diff(*b))));
            assert!(a.len() == b.len() && off as f64 <= a.len() as f64 * 0.1, "{what}, cleaned {clean}, {file}: {} of 255 off, {most} at most", off as f64 / a.len() as f64);
        }
    }
}

#[test]
fn a_sprite_brings_the_way_it_faces_and_how_near_it_is() {
    let t = Tree::new("relief", RECIPE);
    let s = Service::new(Default::default());
    let v = t.call(&s, json!({"name": "Round", "relief": true, "out": "art/r.png", "mats": {}}));
    assert_eq!(v["ok"], true, "{v}");
    let (w, _, light) = open(&t.read(&v["path"]));
    let (wn, n, normal) = open(&t.read(&v["normal"]));
    let (wd, m, depth) = open(&t.read(&v["depth"]));
    assert_eq!((w, wn, wd, n, m), (82, 82, 82, 4, 2));
    // From above, both tops face the camera, and the red one is the nearer.
    let at = |x: usize, y: usize| y * 82 + x;
    let top = &normal[at(18, 20) * 4..][..4];
    assert!(top[0].abs_diff(128) < 3 && top[1].abs_diff(128) < 3 && top[2] > 252 && top[3] == 255, "{top:?}");
    let (gold, red) = (depth[at(18, 20) * 2], depth[at(20 + 8, 20) * 2]);
    assert!(red > 250 && gold.abs_diff((0.1 / 0.12 * 255.) as u8) < 4, "{gold} {red}");
    assert_eq!((normal[at(2, 2) * 4 + 3], depth[at(2, 2) * 2 + 1]), (0, 0), "nothing there");
    // As much of it is there as of the picture (whose light has edges of its own luck).
    assert!((0..82 * 82).all(|i| light[i * 4 + 3].abs_diff(normal[i * 4 + 3]) < 90));

    // From the front and a little to a side: what faces right is red, what faces up is green, or down for Unreal.
    let ask = |green: Value| t.call(&s, json!({"of": "SM_Cup", "camera": {"turn": 0, "tilt": 45, "flat": true}, "size": 64, "sizes": [32], "samples": 4, "light": "soft", "relief": green, "bits": 16}));
    let v = ask(json!(true));
    assert_eq!(v["sizes"].as_array().unwrap().len(), 3, "{v}");
    let up = open(&t.read(&v["normal"])).2;
    let v = ask(json!("unreal"));
    let down = open(&t.read(&v["normal"])).2;
    let px = |b: &[u8], k: usize| -> Vec<f32> { b.chunks(8).filter(|p| p[6] == 255).map(|p| u16::from_be_bytes([p[k * 2], p[k * 2 + 1]]) as f32 / 65535. * 2. - 1.).collect() };
    let (g, z) = (px(&up, 1), px(&up, 2));
    let half = std::f32::consts::FRAC_1_SQRT_2;
    let share = |f: &dyn Fn(f32) -> bool| g.iter().zip(&z).filter(|(g, z)| f(**g) && (**z - half).abs() < 0.03).count() as f32 / g.len() as f32;
    assert!(share(&|g| (g - half).abs() < 0.03) > 0.2 && share(&|g| (g + half).abs() < 0.03) > 0.2, "its top and its front");
    assert!(g.iter().zip(px(&down, 1)).all(|(a, b)| (a + b).abs() < 1e-3));
    assert!(t.call(&s, json!({"of": "SM_Cup", "relief": "up"}))["error"]["message"].as_str().unwrap().contains("green"));
}

#[test]
fn a_tile_of_the_recipe_is_what_a_thing_is_made_of() {
    let t = Tree::new("tile", &format!("{RECIPE}\ntex.tile('T_Bumps', [tex.layer(color='#2040c0', rough=.4, height=tex.noise('cells', .02) * .006)], size=128, metres=.1)"));
    let s = Service::new(Default::default());
    let ask = |mat: Value| {
        let v = t.call(&s, json!({"of": "SM_Cup", "camera": {"tilt": 90, "flat": true}, "size": 48, "samples": 8, "light": "soft", "relief": true, "mats": {"Gold": mat}}));
        assert_eq!(v["ok"], true, "{v}");
        let (_, _, c) = open(&t.read(&v["path"]));
        let (_, _, n) = open(&t.read(&v["normal"]));
        let i = (0..48 * 48).filter(|i| c[i * 4 + 3] == 255 && i % 48 < 24).collect::<Vec<_>>();
        let mean = |k: usize| i.iter().map(|i| c[i * 4 + k] as f32).sum::<f32>() / i.len() as f32;
        ([mean(0), mean(2)], i.iter().map(|i| (*i, [0, 1, 2].map(|k| n[*i * 4 + k] as i32))).collect::<std::collections::HashMap<usize, [i32; 3]>>())
    };
    let (_, flat) = ask(json!({"color": "#808080"}));
    // How many of the places both show face another way than those of the plain one.
    let turned = |n: std::collections::HashMap<usize, [i32; 3]>| { let both: Vec<bool> = n.iter().filter_map(|(i, n)| flat.get(i).map(|f| (0..3).any(|k| (n[k] - f[k]).abs() > 6))).collect(); both.iter().filter(|x| **x).count() as f32 / both.len() as f32 };
    let ([r, b], rough) = ask(json!({"tile": "T_Bumps"}));
    let rough = turned(rough);
    assert!(b > r * 1.5 && rough > 0.2, "blue and bumpy: {r} {b}, {rough}");
    let ([r, b], rough) = ask(json!({"tile": "T_Bumps", "color": "#c02020"}));
    let rough = turned(rough);
    assert!(r > b * 1.5 && rough > 0.2, "a colour of its own on the same bumps: {r} {b}, {rough}");
    let v = t.call(&s, json!({"of": "SM_Cup", "mats": {"Gold": {"tile": "T_Bump"}}}));
    assert!(v["error"]["message"].as_str().unwrap().contains("did you mean \"T_Bumps\""), "{v}");
}

/// A camera told what to look at by name: a small red ball on a tall post fills the picture it is asked to.
#[test]
fn a_camera_is_put_close_on_what_it_is_told() {
    let t = Tree::new("close", "f = Figure(\"SK_A\")\nf.human(tris=4000)\nf.add(solid.ball(.03), \"Gem\", at=\"spine_04:.5@0\")\nf.done()\nmaterial(\"Gem\", color=\"#ff0000\")\n");
    let s = Service::new(Default::default());
    let red = |camera: Value| {
        let a = t.call(&s, json!({"of": "SK_A", "camera": camera, "size": 96, "samples": 16, "fresh": true, "out": "c.png", "background": "#000000", "light": "soft"}));
        assert_eq!(a["ok"], true, "{a}");
        let (w, h, b) = open(&t.read(&json!("c.png")));
        let n = b.len() / (w * h);
        b.chunks(n).filter(|p| p[0] > 60 && p[1] < p[0] / 3 && p[2] < p[0] / 3).count() as f32 / (w * h) as f32
    };
    let far = red(json!({"turn": 0, "tilt": 0}));
    assert!(far < 0.01, "{far}");
    for on in [json!({"on": "Gem"}), json!({"on": "spine_04:.5@0", "near": 0.05})] {
        let mut c = json!({"turn": 0, "tilt": 0});
        c.as_object_mut().unwrap().extend(on.as_object().unwrap().clone());
        let near = red(c);
        assert!(near > 0.2, "{on}: {near}");
    }
    let bad = |camera: Value| t.call(&s, json!({"of": "SK_A", "camera": camera, "size": 32}))["error"]["message"].as_str().unwrap().to_string();
    assert!(bad(json!({"on": "hed"})).contains("head"));
    assert!(bad(json!({"near": 0.2})).contains("`on`") && bad(json!({"on": "head", "to": [0, 0, 1]})).contains("`on`"));
}

/// A sky of either kind lights a picture: the .exr is one of those `render/exr.rs` is held to.
#[test]
fn a_sky_is_read_from_a_file() {
    let bytes = std::fs::read(concat!(env!("CARGO_MANIFEST_DIR"), "/tests/exr/piz16.exr")).unwrap();
    let sky = World::read(&bytes).unwrap();
    // Up is dark in it and down is bright (its green grows from row to row).
    let (up, down) = (sky.see([0.1, 0.2, 0.95]), sky.see([0.1, 0.2, -0.95]));
    assert!(down[1] > up[1] + 2., "{up:?} {down:?}");
    assert!(World::read(b"\x89PNG").is_err());
    let ball = film(&[(&ball(), Material { color: [1.; 3], ..Default::default() })], vec![], sky, None, &View::default(), false, 64);
    assert!(mean(&ball, |i| ball.clear[i] < 0.1).iter().all(|x| x.is_finite() && *x > 0.2));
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
