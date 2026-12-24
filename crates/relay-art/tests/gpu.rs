//! The graphics card draws what the processor draws: every kind of surface and light, held to each other in linear
//! light. Both follow the same paths by the same numbers, so they part only where a last digit sends one elsewhere.
//! Without a card that follows rays there is nothing to hold, and each test says so and passes.

use relay_art::render::eye::{Eye, View};
use relay_art::render::gpu;
use relay_art::render::light::{Gobo, Light, Sky, Window, World};
use relay_art::render::material::{Holes, Laid, Material, Picture};
use relay_art::render::pool;
use relay_art::render::scene::{Catch, Scene, Thing};
use relay_art::render::shoot::{develop, Film, Shot};
use relay_art::render::trace::Rules;
use relay_art::render::volume::Air;
use relay_mesh::math::{Xf, V3};
use relay_mesh::{Data, Domain, Mesh};
use std::sync::Arc;

/// A smooth ball with UVs and a little wear and dirt painted on it.
fn ball(at: V3, r: f32) -> Mesh {
    let (n, m) = (24u32, 48u32);
    let way = |i: u32, j: u32| -> V3 {
        let (a, b) = (i as f32 / n as f32 * std::f32::consts::PI, j as f32 / m as f32 * std::f32::consts::TAU);
        [a.sin() * b.cos(), a.sin() * b.sin(), -a.cos()]
    };
    let mut ways = vec![[0., 0., -1.]];
    ways.extend((1..n).flat_map(|i| (0..m).map(move |j| way(i, j))));
    ways.push([0., 0., 1.]);
    let id = |i: u32, j: u32| if i == 0 { 0 } else if i == n { (n - 1) * m + 1 } else { 1 + (i - 1) * m + j % m };
    let (mut tris, mut uv): (Vec<[u32; 3]>, Vec<[f32; 2]>) = Default::default();
    for (i, j) in (0..n).flat_map(|i| (0..m).map(move |j| (i, j))) {
        for t in [[(i, j), (i, j + 1), (i + 1, j + 1)], [(i, j), (i + 1, j + 1), (i + 1, j)]] {
            let k = t.map(|(i, j)| id(i, j));
            if k[0] != k[1] && k[1] != k[2] && k[0] != k[2] {
                tris.push(k);
                uv.extend(t.map(|(i, j)| [j as f32 / m as f32 * 3., i as f32 / n as f32 * 2.]));
            }
        }
    }
    let corner = |f: &dyn Fn(u32) -> V3| -> Vec<V3> { tris.iter().flatten().map(|v| f(*v)).collect() };
    let normals = corner(&|v| ways[v as usize]);
    let paint: Vec<[u8; 4]> = normals.iter().map(|n| [((n[2] * 9.).sin().max(0.) * 255.) as u8, ((n[0] * 7.).sin().max(0.) * 200.) as u8, 0, 255]).collect();
    let mut b = Mesh::from_triangles(ways.iter().map(|w| std::array::from_fn(|k| w[k] * r + at[k])).collect(), &tris);
    b.set_layer("normal", Domain::Corner, Data::V3(Arc::new(normals)));
    b.set_layer("uv", Domain::Corner, Data::V2(Arc::new(uv)));
    b.set_layer("color", Domain::Corner, Data::Rgba8(Arc::new(paint)));
    b
}

fn slab(r: f32, z: f32) -> Mesh {
    let mut m = Mesh::from_triangles(vec![[-r, -r, z], [r, -r, z], [r, r, z], [-r, r, z]], &[[0, 1, 2], [0, 2, 3]]);
    m.set_layer("uv", Domain::Corner, Data::V2(Arc::new(vec![[0., 0.], [1., 0.], [1., 1.], [0., 0.], [1., 1.], [0., 1.]])));
    m
}

/// A picture with nothing in it that repeats, of so many channels: colour, or numbers a surface is read by.
fn picture(f: impl Fn(f32, f32) -> [f32; 4]) -> Arc<Picture> {
    let (w, h) = (64, 32);
    let mut png = Vec::new();
    let px: Vec<u8> = (0..w * h).flat_map(|i| f((i % w) as f32 / w as f32, (i / w) as f32 / h as f32).map(|x| (x.clamp(0., 1.) * 255.) as u8)).collect();
    let mut e = png::Encoder::new(&mut png, w, h);
    e.set_color(png::ColorType::Rgba);
    e.write_header().unwrap().write_image_data(&px).unwrap();
    Arc::new(Picture::read(&png).unwrap())
}

/// Something to draw both ways.
struct Set<'a> {
    things: Vec<Thing<'a>>,
    lights: Vec<Light>,
    world: World,
    catch: Option<Catch>,
    eye: Eye,
    shot: Shot,
    pool: bool,
}

fn shot(size: [u32; 2], samples: u32) -> Shot {
    Shot { size, samples, noise: 0., until: None, seed: 3, rules: Rules { depth: 24, caustics: false, clamp: 6., world: true, behind: [0.5; 3] }, exposure: 1., clean: false }
}

fn both(set: Set) -> (Film, Film) {
    let world = Arc::new(set.world);
    let pool = set.pool.then_some(([0.; 3], 1.5));
    let drawn = || gpu::film(&gpu::Job { moments: &[&set.things], least: 0., air: &Air::new(None, Vec::new(), 1.), lights: &set.lights, world: &world, catch: set.catch, eye: &set.eye, shot: &set.shot, pool, glow: true }).unwrap_or_else(|e| panic!("the card did not draw it: {e}"));
    let (card, again) = (drawn(), drawn());
    assert!(card.film.light == again.film.light && card.film.clear == again.film.clear, "the card drew it otherwise the second time");
    let mut scene = Scene::new(&set.things, set.lights, world, set.catch);
    if let Some((mid, reach)) = pool {
        pool::fill(&mut scene, &set.eye, &set.shot, mid, reach);
    }
    let mut a = (scene.notes.clone(), card.notes);
    a.0.sort();
    a.1.sort();
    assert_eq!(a.0, a.1);
    (develop(&scene, &set.eye, &set.shot, true), card.film)
}

fn none() -> bool {
    match gpu::name() {
        Ok(_) => false,
        Err(e) => { println!("nothing to hold: {e}"); true }
    }
}

/// How unlike two films are: of all light, the share by which their means differ and by which their pixels do.
fn apart(what: &str, a: &Film, b: &Film) -> [f32; 3] {
    let lum = |c: &V3| c[0] * 0.2126 + c[1] * 0.7152 + c[2] * 0.0722;
    let n = a.light.len() as f32;
    let all = (a.light.iter().map(lum).sum::<f32>() / n).max(1e-6);
    let mean = (b.light.iter().map(lum).sum::<f32>() / n - all).abs() / all;
    let each = a.light.iter().zip(&b.light).map(|(a, b)| (0..3).map(|k| (a[k] - b[k]).abs()).fold(0., f32::max)).sum::<f32>() / n / all;
    let rest = a.clear.iter().zip(&b.clear).map(|(a, b)| (a - b).abs()).chain(a.subject.iter().zip(&b.subject).map(|(a, b)| (a - b).abs())).chain(a.shade.iter().zip(&b.shade).map(|(a, b)| (a[0] - b[0]).abs() / a[1].max(1.))).chain(a.glow.iter().zip(&b.glow).map(|(a, b)| (a[0] - b[0]).abs())).sum::<f32>() / n;
    println!("{what:>28}: light {all:.4}, mean {:.3}% off, pixels {:.3}% off, the rest {:.4}", mean * 100., each * 100., rest);
    if let Ok(to) = std::env::var("RELAY_ART_LOOK") {
        for (n, f) in [("cpu", a), ("gpu", b)] {
            let _ = std::fs::write(format!("{to}/{}-{n}.png", what.replace(' ', "-")), f.print(relay_art::render::shoot::Tone::Neutral, 1., None, 0.8).png(false));
        }
    }
    [mean, each, rest]
}

fn sky() -> World {
    World::sky(&Sky { top: [0.2, 0.3, 0.6], horizon: [0.8, 0.7, 0.6], ground: [0.1, 0.08, 0.06], fall: 0.5, windows: vec![Window { way: [0.6, -0.6, 0.52], full: 8., end: 14., glow: [6., 5.5, 5.] }] }).turned(40., 1.2)
}

/// Paper, a painted ball, a glass one and one that glows, turned, stretched and mirrored; what is hidden still lights
/// and shades. Light shared between pixels, as many samples as each needs, and cleaned: a picture as they are drawn.
#[test]
fn a_whole_picture_is_the_same() {
    if none() {
        return;
    }
    let color = picture(|u, v| [0.3 + 0.7 * u, v, 0.4, 1.]);
    let (paper, b, hidden) = (slab(6., -1.), ball([0.; 3], 1.), slab(1., 2.5));
    let mats = [
        [Material { color: [0.7; 3], rough: 0.8, ..Default::default() }.ready()],
        [Material { color: [1.; 3], color_map: Some(Laid::plain(color, 2.)), coat: 0.5, rough: 0.6, ..Default::default() }.ready()],
        [Material { glass: 1., rough: 0., color: [0.9, 0.95, 1.], ..Default::default() }.ready()],
        [Material { emit: [4., 2., 1.], ..Default::default() }.ready()],
        [Material { soft: 0.03, color: [0.9, 0.6, 0.5], rough: 0.4, ..Default::default() }.ready()],
    ];
    let at = |at: [f64; 3], turn: f64, size: [f64; 3]| Xf::translate(at).then_after(&Xf::rotate(0, turn)).then_after(&Xf::rotate(2, turn * 1.7)).then_after(&Xf::scale(size));
    let things = || vec![
        Thing { mesh: &paper, mats: &mats[0], xf: Xf::IDENTITY, seen: true, subject: false, many: &[] },
        Thing { mesh: &b, mats: &mats[1], xf: at([-0.9, 0.2, -0.2], 30., [0.8, 0.6, 0.7]), seen: true, subject: true, many: &[] },
        Thing { mesh: &b, mats: &mats[2], xf: at([0.9, -0.5, -0.4], 0., [0.6; 3]), seen: true, subject: true, many: &[] },
        Thing { mesh: &b, mats: &mats[3], xf: at([0.2, -1.1, -0.8], 10., [0.2, 0.2, 0.1]), seen: true, subject: true, many: &[] },
        Thing { mesh: &b, mats: &mats[4], xf: at([0.4, 0.8, -0.3], 20., [-0.7, 0.7, 0.7]), seen: true, subject: true, many: &[] },
        Thing { mesh: &hidden, mats: &mats[0], xf: Xf::IDENTITY, seen: false, subject: false, many: &[] },
    ];
    let eye = View { tilt: 20., fstop: Some(2.), ..Default::default() }.fit([200, 150], b.positions.iter().map(|p| [p[0] * 1.6, p[1] * 1.6, p[2]]), [0.; 3], 1.6);
    for (what, clean, clear, part) in [("noisy", false, false, [0., 0., 1., 1.]), ("clean", true, false, [0., 0., 1., 1.]), ("on nothing", true, true, [0., 0., 1., 1.]), ("a part", true, false, [0.4, 0.3, 0.9, 0.8])] {
        let mut shot = Shot { clean, noise: 0.02, ..shot([200, 150], 256) };
        shot.rules.world = !clear;
        let things = if clear { things().split_off(1) } else { things() };
        let (a, b) = both(Set { things, lights: vec![soft_box(), Light::ball([-3., -2., 2.], 0.05, [60.; 3])], world: sky(), catch: clear.then_some(Catch { z: -1., color: 0.3 }), eye: eye.part(part), shot, pool: true });
        let [mean, each, rest] = apart(what, &a, &b);
        println!("samples {} {}, noise {} {}, worst {:?} {:?}", a.mean, b.mean, a.noise, b.noise, a.worst, b.worst);
        assert!(mean < 0.002 && each < 0.02 && rest < 0.004 && (a.mean / b.mean - 1.).abs() < 0.01 && (a.noise / b.noise - 1.).abs() < 0.01, "{what}");
    }
}

/// Neither what was drawn before nor how large it was shows in a picture.
#[test]
fn the_same_picture_is_the_same_whatever_came_before() {
    if none() {
        return;
    }
    let (paper, b) = (slab(6., -1.), ball([0.; 3], 1.));
    let mats = [[Material { color: [0.7; 3], rough: 0.8, ..Default::default() }.ready()], [Material { glass: 1., rough: 0.1, color: [0.9, 0.95, 1.], ..Default::default() }.ready()], [Material { emit: [4., 2., 1.], metal: 1., ..Default::default() }.ready()]];
    let world = Arc::new(sky());
    let air = Air::new(None, Vec::new(), 1.);
    let draw = |k: usize, size: [u32; 2], clean: bool| {
        let things = [Thing { mesh: &paper, mats: &mats[0], xf: Xf::IDENTITY, seen: true, subject: false, many: &[] }, Thing { mesh: &b, mats: &mats[k], xf: Xf::IDENTITY, seen: true, subject: true, many: &[] }];
        let eye = View { tilt: 20., ..Default::default() }.fit(size, b.positions.iter().copied(), [0.; 3], 1.);
        let shot = Shot { clean, noise: 0.02, ..shot(size, 128) };
        gpu::film(&gpu::Job { moments: &[&things], least: 0., air: &air, lights: &[soft_box()], world: &world, catch: None, eye: &eye, shot: &shot, pool: Some(([0.; 3], 1.5)), glow: k == 2 }).unwrap_or_else(|e| panic!("{e}")).film
    };
    for clean in [true, false] {
        let first = draw(1, [96, 64], clean);
        for (k, size, how) in [(2, [96, 64], true), (0, [200, 133], true), (2, [40, 40], false), (1, [96, 64], !clean)] {
            draw(k, size, how);
            let again = draw(1, [96, 64], clean);
            let off = first.light.iter().zip(&again.light).filter(|(a, b)| a != b).count();
            assert!(off == 0 && first.clear == again.clear && first.shade == again.shade && first.subject == again.subject, "{off} pixels otherwise after {k} at {size:?}, clean {clean}");
        }
    }
}

fn soft_box() -> Light {
    Light::area([3., -3., 4.], [0.; 3], [1.5, 1.], false, [500., 480., 440.])
}

/// Each surface on a ball that stands on paper, by a soft box and a sky.
#[test]
fn each_surface_is_the_same() {
    if none() {
        return;
    }
    let color = picture(|u, v| [u, v, 0.5 + 0.5 * (u * 20.).sin(), if (u * 3.).fract() < 0.5 { 1. } else { v }]);
    let orm = picture(|u, v| [0., 0.2 + 0.7 * v, if u > 0.5 { 1. } else { 0. }, 1.]);
    let bump = picture(|u, v| [0.5 + 0.2 * (u * 40.).sin(), 0.5 + 0.2 * (v * 30.).cos(), 0.95, 1.]);
    let laid = |p: &Arc<Picture>| Some(Laid::plain(p.clone(), 1.));
    let red = Material { color: [0.8, 0.25, 0.15], ..Default::default() };
    for (what, m) in [
        ("matte", Material { shine: 0., rough: 1., ..red.clone() }),
        ("plastic", Material { rough: 0.35, ..red.clone() }),
        ("metal", Material { metal: 1., rough: 0.4, ..red.clone() }),
        ("mirror", Material { metal: 1., rough: 0., ..red.clone() }),
        ("coat", Material { coat: 1., coat_rough: 0.1, metal: 0.6, rough: 0.6, ..red.clone() }),
        ("sheen", Material { sheen: [0.7, 0.8, 1.], rough: 0.9, ..red.clone() }),
        ("worn and dirty", Material { wear: Some([0.9, 0.9, 0.8]), dirt: Some([0.05, 0.04, 0.03]), metal: 1., rough: 0.3, ..red.clone() }),
        ("stained", Material { tint: true, color: [1.; 3], ..red.clone() }),
        ("painted", Material { color: [1.; 3], color_map: laid(&color), orm_map: laid(&orm), metal: 1., rough: 1., ..red.clone() }),
        ("bumpy", Material { normal_map: laid(&bump).map(|l| (l, 1.)), rough: 0.3, ..red.clone() }),
        ("glowing", Material { emit: [2., 1.2, 0.4], ..red.clone() }),
        ("glowing by a picture", Material { emit: [3.; 3], emit_map: laid(&color), ..red.clone() }),
        ("cut out", Material { color: [1.; 3], color_map: laid(&color), holes: Holes::Cut(0.7), ..red.clone() }),
        ("half there", Material { alpha: 0.6, holes: Holes::Blend, ..red.clone() }),
        ("cloth", Material { alpha: 0.5, holes: Holes::Blend, over: 0.5, rough: 0.9, ..red.clone() }),
        ("skin", Material { soft: 0.05, rough: 0.45, ..red.clone() }),
        ("clear glass", Material { glass: 1., rough: 0., color: [0.9, 1., 0.9], absorb: [0.6, 0.1, 0.2], ..red.clone() }),
        ("frosted glass", Material { glass: 1., rough: 0.35, color: [1.; 3], ..red.clone() }),
        ("a pane", Material { glass: 1., thin: true, rough: 0., color: [0.7, 0.9, 1.], ..red.clone() }),
        ("half glass", Material { glass: 0.5, rough: 0.2, ..red.clone() }),
    ] {
        let (paper, b) = (slab(6., -1.), ball([0.; 3], 1.));
        let mats = [[Material { color: [0.7; 3], rough: 0.8, ..Default::default() }.ready()], [m.ready()]];
        let things = vec![Thing { mesh: &paper, mats: &mats[0], xf: Xf::IDENTITY, seen: true, subject: false, many: &[] }, Thing { mesh: &b, mats: &mats[1], xf: Xf::IDENTITY, seen: true, subject: true, many: &[] }];
        let eye = View { tilt: 20., fstop: None, ..Default::default() }.fit([64, 64], b.positions.iter().copied(), [0.; 3], 1.);
        let (a, b) = both(Set { things, lights: vec![soft_box()], world: sky(), catch: None, eye, shot: shot([64, 64], 64), pool: false });
        let [mean, each, rest] = apart(what, &a, &b);
        assert!(mean < 0.0005 && each < 0.002 && rest < 0.001, "{what}");
    }
}

/// Each light on a ball and on nothing but its shadow.
#[test]
fn each_light_is_the_same() {
    if none() {
        return;
    }
    let spot = |g: Gobo| Light::spot([2., -2.5, 3.], [0.; 3], 0.03, 40., 0.4, [900.; 3]).through(g);
    let seen = |l: Light| Light { seen: true, ..l };
    let dark = || World::even([0.; 3]);
    type Lit<'a> = (&'a str, Vec<Light>, Box<dyn Fn() -> World>);
    let some: Vec<Lit> = vec![
        ("a box", vec![soft_box()], Box::new(dark)),
        ("a disc", vec![Light::area([-2., -3., 2.], [0.; 3], [1.2; 2], true, [300.; 3])], Box::new(dark)),
        ("a small ball", vec![Light::ball([-3., -2., 2.], 0.02, [200.; 3])], Box::new(dark)),
        ("a ball in sight", vec![seen(Light::ball([0.9, -0.6, 0.9], 0.2, [60.; 3]))], Box::new(|| World::even([0.05; 3]))),
        ("a spot", vec![spot(Gobo::None)], Box::new(dark)),
        ("a window", vec![spot(Gobo::Window)], Box::new(dark)),
        ("slats", vec![spot(Gobo::Slats)], Box::new(dark)),
        ("leaves", vec![spot(Gobo::Leaves)], Box::new(dark)),
        ("rays", vec![spot(Gobo::Rays)], Box::new(dark)),
        ("a sun", vec![Light::sun([0.5, -0.6, 0.7], 0.5, [3.; 3])], Box::new(|| World::even([0.02; 3]))),
        ("an even world", vec![], Box::new(|| World::even([0.8, 0.9, 1.]))),
        ("a sky", vec![], Box::new(sky)),
        ("many", vec![soft_box(), spot(Gobo::None), Light::ball([-3., -2., 2.], 0.1, [60.; 3]), Light::sun([-0.5, -0.6, 0.7], 2., [1.; 3])], Box::new(sky)),
    ];
    for (what, lights, world) in some {
        for (floor, name) in [(true, what.to_string()), (false, format!("{what}, shadow"))] {
            let (paper, b) = (slab(6., -1.), ball([0.; 3], 1.));
            let mats = [[Material { color: [0.7; 3], rough: 0.8, ..Default::default() }.ready()], [Material { color: [0.2, 0.5, 0.8], rough: 0.3, ..Default::default() }.ready()]];
            let mut things = vec![Thing { mesh: &b, mats: &mats[1], xf: Xf::IDENTITY, seen: true, subject: true, many: &[] }];
            if floor {
                things.push(Thing { mesh: &paper, mats: &mats[0], xf: Xf::IDENTITY, seen: true, subject: false, many: &[] });
            }
            let eye = View { tilt: 25., ..Default::default() }.fit([64, 64], b.positions.iter().copied(), [0.; 3], 1.);
            let mut shot = shot([64, 64], 64);
            shot.rules.world = floor;
            let (a, b) = both(Set { things, lights: lights.clone(), world: world(), catch: (!floor).then_some(Catch { z: -1., color: 0.3 }), eye, shot, pool: false });
            let [mean, each, rest] = apart(&name, &a, &b);
            assert!(mean < 0.0005 && each < 0.002 && rest < 0.001, "{name}");
        }
    }
}
