//! The graphics card draws what the processor draws: every kind of surface and light, held to each other in linear
//! light. Both follow the same paths by the same numbers, so they part only where a last digit sends one elsewhere.
//! Without a card that follows rays there is nothing to hold, and each test says so and passes.

use relay_art::render::cover::{Cover, Tile};
use relay_art::render::crowd::Twin;
use relay_art::render::far::{Far, Net};
use relay_art::render::eye::{Eye, View};
use relay_art::fx::{FxAsk, Glows, Here, Now};
use relay_art::groom::{Look, Strands};
use relay_art::render::gpu;
use relay_art::render::hair::{combed, Comb, Sheaf, Tress};
use relay_art::render::light::{Gobo, Light, Sky, Window, World};
use relay_art::render::material::{Holes, Laid, Material, Picture, Strips};
use relay_art::render::mood::{Hangs, Mote};
use relay_art::render::pool;
use relay_art::render::relief::Relief;
use relay_art::render::scene::{Catch, Scene, Thing};
use relay_art::render::shoot::{develop, Film, Print, Shot};
use relay_art::render::sky::{SkyAsk, Weather};
use relay_art::render::trace::Rules;
use relay_art::fluid::Cloud;
use relay_art::tex::grain;
use relay_art::render::volume::{Air, Haze, Layer, Puff};
use relay_art::render::water::Water;
use relay_mesh::math::{len, sub, unit, Xf, V3};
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
    /// The same things at an odd number of moments.
    moments: Vec<Vec<Thing<'a>>>,
    air: fn() -> Air,
    lights: Vec<Light>,
    world: World,
    catch: Option<Catch>,
    eye: Eye,
    shot: Shot,
    pool: bool,
}

/// What few of them have.
#[derive(Default)]
struct Also {
    hair: Option<Comb>,
    sky: Option<SkyAsk>,
    /// Effects, where each is at so many moments, and points all over what it is on.
    glows: Vec<(FxAsk, Vec<Here>, Vec<V3>)>,
}

fn shot(size: [u32; 2], samples: u32) -> Shot {
    Shot { size, samples, noise: 0., until: None, seed: 3, rules: Rules { depth: 24, caustics: false, clamp: 6., world: true, behind: [0.5; 3] }, exposure: 1., clean: false }
}

fn no_air() -> Air {
    Air::new(None, Vec::new(), 1.)
}

fn both(set: Set) -> (Film, Film) {
    beside(set, Also::default())
}

fn beside(mut set: Set, also: Also) -> (Film, Film) {
    let moments: Vec<&[Thing]> = set.moments.iter().map(|m| &m[..]).collect();
    let mut air = (set.air)();
    air.lamps(&mut set.lights, 26);
    let made: Vec<_> = also.glows.iter().map(|(ask, here, body)| Now { ask, film: ask.like.name == "campfire", time: 0.7, open: if here.len() > 1 { 0.05 } else { 0. }, here: here.clone(), body: body.clone(), eye: &set.eye, across: set.shot.size[0], exposure: 1. }.made()).collect();
    let glows = (!made.is_empty()).then(|| Glows::new(made, &set.eye, set.shot.size[0], &mut set.lights, 26));
    let world = Arc::new(set.world);
    let pool = set.pool.then_some(([0.; 3], 1.5));
    let motes = hanging(&set.eye);
    let span = [set.eye.focus - 1.5, set.eye.focus + 1.5];
    let weather = also.sky.map(|a| Weather::new(&a));
    let plate = weather.as_ref().map(|w| w.plate(&set.eye, set.shot.size));
    let (deep, spray) = ([set.eye.focus - 2., 30.], [([0.9, -0.6, -0.8], 0.8, 0.5)]);
    let net = weather.as_ref().and_then(|w| w.ask.air.as_ref().map(|a| Net::new(w, a, &set.eye, set.shot.size, -1., deep, 1., &spray)));
    let drawn = |pieces: f64| gpu::film(&gpu::Job { moments: &moments, least: 1e-5, air: &air, hair: also.hair.as_ref(), sky: plate.as_ref().map(|p| (p, net.as_ref())), glows: glows.as_ref(), lights: &set.lights, world: &world, catch: set.catch, eye: &set.eye, shot: &set.shot, pool, glow: true, motes: &motes, relief: Some(span), most: None, pieces }).unwrap_or_else(|e| panic!("the card did not draw it: {e}"));
    // Once more in small pieces, as a card that a game keeps busy gets it.
    let (card, again) = (drawn(1.), drawn(1. / 64.));
    let off = card.film.light.iter().zip(&again.film.light).filter(|(a, b)| a != b).count();
    assert!(off == 0 && card.film.clear == again.film.clear, "the card drew {off} of {} pixels otherwise the second time, by {} at most, {} rows apart, and {} as clear", again.film.light.len(),
        card.film.light.iter().zip(&again.film.light).map(|(a, b)| len(sub(*a, *b))).fold(0., f32::max), card.film.light.chunks(set.shot.size[0] as usize).zip(again.film.light.chunks(set.shot.size[0] as usize)).filter(|(a, b)| a != b).count(), if card.film.clear == again.film.clear { "all" } else { "not all" });
    let mut scene = Scene::over(&moments, 1e-5, set.lights, world, set.catch);
    scene.comb(also.hair.map(|h| h.grown(false)));
    scene.glows = glows.map(Box::new);
    scene.pixel = set.eye.pixels(set.shot.size[0]);
    if !air.is_empty() {
        scene.air = Some(Box::new(air));
        scene.light_air(&set.eye, set.shot.size, &set.shot.rules, set.shot.seed);
    }
    if let Some(mut g) = scene.glows.take() {
        g.lit(|p| scene.floating(p, Some((unit(sub(set.eye.at, p)), 0.4)), set.shot.seed, 24));
        scene.glows = Some(g);
    }
    if let Some(w) = &weather {
        scene.wide = w.ask.air.as_ref().map(|a| Far::new(&scene, w, a, &set.eye, set.shot.size, -1., deep, 1., &spray));
        scene.plate = plate;
    }
    if let Some((mid, reach)) = pool {
        pool::fill(&mut scene, &set.eye, &set.shot, mid, reach);
    }
    let mut a = (scene.notes.clone(), card.notes);
    a.0.sort();
    a.1.sort();
    assert_eq!(a.0, a.1);
    asked(&motes.iter().map(|m| scene.mote(m)).collect::<Vec<_>>(), &card.motes);
    shaped(&Relief::of(&scene, &set.eye, set.shot.size, set.shot.seed, span), &card.relief.expect("it was asked for"));
    (develop(&scene, &set.eye, &set.shot, true), card.film)
}

/// Places in the air all over the picture, nearer and farther, each other one lit by what lamps there are.
fn hanging(eye: &Eye) -> Vec<Hangs> {
    (0..300u32).map(|i| {
        let (from, way) = eye.ray((i % 20) as f32 / 19., (i / 20) as f32 / 14., || [0.5; 2]);
        let far = eye.focus * (0.5 + 0.1 * (i % 11) as f32);
        let at: V3 = std::array::from_fn(|k| from[k] + way[k] * far);
        Hangs { at, far, from, way, to: way.map(|x| -x), which: i, seed: 9, lit: i % 2 == 0 }
    }).collect()
}

/// The same motes are hidden, and those that are not hang in the same light.
fn asked(a: &[Option<Mote>], b: &[Option<Mote>]) {
    assert!(a.len() == b.len() && a.iter().any(|m| m.is_some()) && a.iter().any(|m| m.is_none()), "some are seen, and some are not");
    let other = a.iter().zip(b).filter(|(a, b)| a.is_some() != b.is_some()).count();
    let (mut all, mut off) = (1e-6, 0.);
    for (a, b) in a.iter().zip(b).filter_map(|(a, b)| Some(((*a)?, (*b)?))) {
        all += a.lets + a.light.iter().sum::<f32>();
        off += (a.lets - b.lets).abs() + (0..3).map(|k| (a.light[k] - b.light[k]).abs()).sum::<f32>();
    }
    assert!(other <= 3 && off / all < 0.003, "{other} motes are hidden by one alone, the rest is {off} of {all} off");
}

/// The same shape, looked up and not guessed: but where a ray grazes an edge there is nothing to tell them apart by.
fn shaped(a: &Relief, b: &Relief) {
    let off = |a: &Print, b: &Print| a.px.iter().zip(&b.px).flat_map(|(a, b)| (0..4).map(move |k| (a[k] - b[k]).abs())).sum::<f32>() / a.px.len() as f32;
    let (n, d) = (off(&a.normal, &b.normal), off(&a.depth, &b.depth));
    assert!(a.normal.px.iter().any(|p| p[3] > 0.) && n < 1e-3 && d < 1e-3, "its ways are {n} off and how near it is {d}");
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
        let (a, b) = both(Set { moments: vec![things], air: no_air, lights: vec![soft_box(), Light::ball([-3., -2., 2.], 0.05, [60.; 3])], world: sky(), catch: clear.then_some(Catch { z: -1., color: 0.3 }), eye: eye.part(part), shot, pool: true });
        let [mean, each, rest] = apart(what, &a, &b);
        println!("samples {} {}, noise {} {}, worst {:?} {:?}", a.mean, b.mean, a.noise, b.noise, a.worst, b.worst);
        assert!(mean < 0.002 && each < 0.02 && rest < 0.004 && (a.mean / b.mean - 1.).abs() < 0.01 && (a.noise / b.noise - 1.).abs() < 0.01, "{what}");
    }
}

/// The last millimetre of brushed brass, linen and oak, turned and laid one over another on a ball of ten centimetres; and
/// what the cleaning keeps of it.
#[test]
fn fine_grain_is_the_same() {
    if none() {
        return;
    }
    let marks: Vec<u8> = (0..64 * 64usize).flat_map(|i| {
        let (x, y) = (i % 64, i / 64);
        [[7u8, 16, 1, 0][x / 16] | 2 << 6, [16u8, 1][y / 16 % 2] | ((x / 8 % 4) as u8) << 6, (x * 3 + y) as u8, 1 + (y * 4 % 255) as u8]
    }).collect();
    let mut png = Vec::new();
    let mut e = png::Encoder::new(&mut png, 64, 64);
    e.set_color(png::ColorType::Rgba);
    e.write_header().unwrap().write_image_data(&marks).unwrap();
    let laid = Arc::new(grain::Laid::new(&png, 0.1, 1.).unwrap());
    let bump = picture(|u, v| [0.5 + 0.2 * (u * 40.).sin(), 0.5 + 0.2 * (v * 30.).cos(), 0.95, 1.]);
    let (paper, b) = (slab(0.4, -0.05), ball([0.; 3], 0.05));
    let brass = Material { color: [0.8, 0.6, 0.3], metal: 1., rough: 0.35, grain: Some((laid.clone(), 1.)), ..Default::default() };
    for (what, m, clean, across) in [
        ("grain", brass.clone(), false, 1f32), ("grain, cleaned", brass.clone(), true, 1.), ("grain on bumps", Material { normal_map: Some((Laid::plain(bump, 1.), 1.)), metal: 0., ..brass.clone() }, false, 1.),
        ("grain close by", Material { metal: 0., ..brass.clone() }, false, 0.15), ("grain from afar", brass, false, 4.),
    ] {
        let mats = [[Material { color: [0.7; 3], rough: 0.8, grain: Some((laid.clone(), 4.)), ..Default::default() }.ready()], [m.ready()]];
        let things = vec![Thing { mesh: &paper, mats: &mats[0], xf: Xf::IDENTITY, seen: true, subject: false, many: &[] }, Thing { mesh: &b, mats: &mats[1], xf: Xf::IDENTITY, seen: true, subject: true, many: &[] }];
        let eye = View { tilt: 20., ..Default::default() }.fit([160, 120], b.positions.iter().map(|p| p.map(|x| x * across.max(1.))), [0.; 3], 0.05);
        let eye = if across < 1. { eye.part([0.4, 0.3, 0.4 + across, 0.3 + across]) } else { eye };
        let shot = Shot { clean, noise: 0., ..shot([160, 120], 32) };
        let (a, b) = both(Set { moments: vec![things], air: no_air, lights: vec![soft_box()], world: sky(), catch: None, eye, shot, pool: false });
        let [mean, each, rest] = apart(what, &a, &b);
        assert!(mean < 0.001 && each < 0.004 && rest < 0.001, "{what}");
    }
}

/// Locks that fall over a head of ten centimetres, each strand a little aside of the next.
fn locks(look: &Look) -> Comb {
    let luck = |i: u32, k: u32| ((i * 7 + k).wrapping_mul(2_654_435_761) >> 8) as f32 / 16_777_216.;
    let (many, n) = (5000u32, 16);
    let mut s = Strands { n, ..Default::default() };
    for i in 0..many {
        let (z, a) = (0.2 + 0.8 * luck(i, 0), luck(i, 1) * std::f32::consts::TAU);
        let r = (1. - z * z).sqrt();
        let (out, turn) = ([r * a.cos(), r * a.sin()], luck(i, 2) * 6.);
        s.at.extend((0..n).map(|k| {
            let u = k as f32 / (n - 1) as f32;
            let (wide, wave) = (0.1 + 0.05 * u, 0.006 * u);
            [out[0] * wide + wave * (u * 14. + turn).sin(), out[1] * wide + wave * (u * 14. + turn).cos(), z * 0.1 * (1. - u) + 0.02 * u - 0.2 * u * u * luck(i, 3).max(0.5)]
        }));
        s.wide.push(3e-4);
        s.which.push(i);
    }
    let lock: Vec<u32> = (0..many).map(|i| i % 40).collect();
    Comb::new(&[Tress { strands: &s, look, tones: &[], seed: 4, lock: &lock, thin: 0.5 }], &[]).unwrap()
}

/// Strips of hair that fall over the same head.
fn strips() -> Mesh {
    let (mut at, mut tris, mut uv): (Vec<V3>, Vec<[u32; 3]>, Vec<[f32; 2]>) = Default::default();
    for i in 0..90u32 {
        let (a, off) = (i as f32 * 2.399, 0.1 + 0.0004 * (i % 30) as f32);
        let from = at.len() as u32;
        for k in 0..=4 {
            let u = k as f32 / 4.;
            let (r, z) = (off * (0.3 + 0.8 * u).min(1.), off * (0.95 - u) - 0.05 * u);
            for s in [-1., 1.] { let b = a + s * 0.12; at.push([r * b.cos(), r * b.sin(), z]) }
        }
        for k in 0..4u32 {
            let q = from + k * 2;
            for t in [[q, q + 2, q + 3], [q, q + 3, q + 1]] {
                tris.push(t);
                uv.extend(t.map(|v| [((v - from) % 2) as f32, 1. - ((v - from) / 2) as f32 / 4.]));
            }
        }
    }
    let mut m = Mesh::from_triangles(at, &tris);
    m.set_layer("uv", Domain::Corner, Data::V2(Arc::new(uv)));
    m
}

/// Strands on a head: dark and fair, with all that a strand may have of its own, under each kind of light and in haze.
#[test]
fn hair_is_the_same() {
    if none() {
        return;
    }
    let (paper, b) = (slab(0.6, -0.25), ball([0.; 3], 0.1));
    // As strips with pictures: holes between their hairs, which go to and fro on them.
    let (drawn, goes) = (picture(|u, v| [0.7 + 0.2 * v, 0.6, 0.45, if (u * 23.).sin() > -0.4 { 0.9 } else { 0.1 }]), picture(|u, v| [0.4 + 0.6 * u, 0.5, 0.5 + 0.45 * (v * 19.).sin(), 1.]));
    let of_strips = [Material { color_map: Some(Laid::plain(drawn, 1.)), orm_map: Some(Laid::plain(goes, 1.)), holes: Holes::Blend, over: 0.25, strips: Some(Strips { dense: 4., shine: 1., wet: 0., thin: 0.5, kind: None }), ..Default::default() }.ready()];
    let fall = combed(&strips(), &of_strips).unwrap();
    for (what, world) in [("strips of hair", sky()), ("strips under an even sky", World::even([0.7, 0.8, 1.]))] {
        let skin = [Material { soft: 0.004, color: [0.9, 0.6, 0.5], rough: 0.4, ..Default::default() }.ready()];
        let things = vec![Thing { mesh: &b, mats: &skin, xf: Xf::IDENTITY, seen: true, subject: true, many: &[] }, Thing { mesh: &fall, mats: &of_strips, xf: Xf::IDENTITY, seen: true, subject: true, many: &[] }];
        let eye = View { tilt: 10., ..Default::default() }.fit([120, 120], b.positions.iter().map(|p| p.map(|x| x * 1.6)), [0.; 3], 0.16);
        let hair = Comb::new(&[], &[Sheaf { mesh: &fall, xf: Xf::IDENTITY, mats: &of_strips }]);
        assert!(hair.is_some());
        let (a, b) = beside(Set { moments: vec![things], air: no_air, lights: vec![soft_box()], world, catch: None, eye, shot: shot([120, 120], 64), pool: true }, Also { hair, ..Default::default() });
        let [mean, each, rest] = apart(what, &a, &b);
        assert!(mean < 0.003 && each < 0.03 && rest < 0.004, "{what}");
    }
    let mats = [[Material { color: [0.7; 3], rough: 0.8, ..Default::default() }.ready()], [Material { soft: 0.004, color: [0.9, 0.6, 0.5], rough: 0.4, ..Default::default() }.ready()], [Material { metal: 1., rough: 0., color: [0.9; 3], ..Default::default() }.ready()]];
    let fair = Look { color: [0.5, 0.33, 0.16], said: true, root: Some([0.1, 0.06, 0.03]), tip: Some([0.8, 0.7, 0.5]), streak: Some(([0.6, 0.1, 0.1], 0.3)), gray: 0.2, glow: Some(([0.2, 0.5, 1.], 0.5)), wet: 0.3, shine: 1.4, vary: 0.5, banded: 0. };
    let coat = Look { color: [0.3, 0.22, 0.14], said: true, vary: 0.4, banded: 0.8, ..Default::default() };
    let thin = || Air::new(Some(Haze { mid: [0.; 3], reach: 0.6, ahead: 0.5, layers: vec![Layer { thick: 1., color: [0.9; 3], far: None, low: None, uneven: 0., billows: 1., seed: 1 }], turns: ([0.; 3], [0., 1., 0.], 0.3) }), Vec::new(), 0.4);
    for (what, look, world, air, of, clean) in [
        ("dark hair", Look::default(), sky(), no_air as fn() -> Air, 1, false), ("fair hair", fair.clone(), sky(), no_air, 1, false), ("a banded coat", coat, sky(), no_air, 1, false), ("hair under an even sky", fair.clone(), World::even([0.7, 0.8, 1.]), no_air, 1, false),
        ("hair in haze", fair.clone(), sky(), thin, 1, false), ("hair in a mirror", fair, sky(), no_air, 2, false), ("hair, cleaned", Look::default(), sky(), no_air, 1, true),
    ] {
        let things = vec![Thing { mesh: &paper, mats: &mats[0], xf: Xf::IDENTITY, seen: true, subject: false, many: &[] }, Thing { mesh: &b, mats: &mats[of], xf: Xf::IDENTITY, seen: true, subject: true, many: &[] }];
        let eye = View { tilt: 10., ..Default::default() }.fit([120, 120], b.positions.iter().map(|p| p.map(|x| x * 1.6)), [0.; 3], 0.16);
        let shot = Shot { clean, ..shot([120, 120], 64) };
        let (a, b) = beside(Set { moments: vec![things], air, lights: vec![soft_box()], world, catch: None, eye, shot, pool: true }, Also { hair: Some(locks(&look)), ..Default::default() });
        let [mean, each, rest] = apart(what, &a, &b);
        assert!(mean < 0.003 && each < 0.03 && rest < 0.004, "{what}");
    }
}

/// A bright thing with loose hairs before nothing at all, few samples a pixel: the cleaning evens out what is seen, and where
/// nothing is it stays nothing to the last step, however near or far the thing is. By the processor and by the card.
#[test]
fn nothing_lies_round_a_bright_thing() {
    let b = ball([0.; 3], 0.1);
    let mats = [Material { color: [0.9; 3], rough: 0.4, ..Default::default() }.ready()];
    let look = Look { color: [0.85, 0.7, 0.45], said: true, ..Default::default() };
    let things = vec![Thing { mesh: &b, mats: &mats, xf: Xf::IDENTITY, seen: true, subject: true, many: &[] }];
    let eye = View { tilt: 10., ..Default::default() }.fit([160, 160], b.positions.iter().map(|p| p.map(|x| x * 1.6)), [0.; 3], 0.16);
    let film = |clean: bool, samples: u32, card: bool| -> Film {
        let mut shot = Shot { clean, ..shot([160, 160], samples) };
        shot.rules.world = false;
        let (comb, lights, world) = (locks(&look), vec![Light::ball([-0.5, -0.9, 0.7], 0.05, [90.; 3])], Arc::new(sky()));
        if card {
            let job = gpu::Job { moments: &[&things], least: 1e-5, air: &no_air(), hair: Some(&comb), sky: None, glows: None, lights: &lights, world: &world, catch: None, eye: &eye, shot: &shot, pool: None, glow: false, motes: &[], relief: None, most: None, pieces: 1. };
            return gpu::film(&job).unwrap().film;
        }
        let mut scene = Scene::over(&[&things], 1e-5, lights, world, None);
        scene.hair = Some(Box::new(comb.grown(false)));
        scene.pixel = eye.pixels(160);
        develop(&scene, &eye, &shot, false)
    };
    for card in [false, true] {
        if card && none() { return }
        let (raw, clean) = (film(false, 16, card), film(true, 16, card));
        let empty: Vec<usize> = (0..raw.clear.len()).filter(|i| raw.clear[*i] > 1. - 1e-6 && raw.light[*i] == [0.; 3]).collect();
        let edge = (0..raw.clear.len()).filter(|i| raw.clear[*i] > 0.5 && raw.clear[*i] < 1. - 1e-6).count();
        assert!(empty.len() > 5000 && edge > 200, "{} pixels show nothing and {edge} little", empty.len());
        for on in [None, Some([0.; 3]), Some([0.2, 0.3, 0.4])] {
            let tone = relay_art::render::shoot::Tone::Neutral;
            let (a, b) = (raw.print(tone, 1., on, 0.8), clean.print(tone, 1., on, 0.8));
            let other = empty.iter().filter(|i| a.px[**i] != b.px[**i]).count();
            assert!(other == 0, "{other} of {} pixels where nothing is are not the background any more, card: {card}, on {on:?}", empty.len());
        }
    }
}

/// Light with a shape of its own: seen, seen in what mirrors, in haze and out of focus, as it goes, on nothing; and
/// what it lights.
#[test]
fn effects_are_the_same() {
    if none() {
        return;
    }
    let (paper, b) = (slab(6., -1.), ball([0.; 3], 0.6));
    let fx = |v: serde_json::Value| FxAsk::read(&v, "").unwrap();
    let stands = |at: &[V3]| vec![Here { at: at.to_vec(), past: Vec::new(), bare: false }];
    let goes = |at: &[V3], by: V3| (0..17).map(|k| Here { at: at.iter().map(|p| std::array::from_fn(|i| p[i] + by[i] * (k as f32 / 16. - 0.5))).collect(), past: Vec::new(), bare: false }).collect::<Vec<_>>();
    let near = [-0.9, -0.5, 0.1];
    let orb = || (fx(serde_json::json!({"kind": "orb", "size": 0.7, "color": "blood"})), stands(&[near]), Vec::new());
    let beam = || (fx(serde_json::json!({"kind": "beam", "size": 0.12, "color": "arcane"})), stands(&[[-1.2, -0.4, 0.9], [1.1, -0.5, -0.9]]), Vec::new());
    let flame = |v: serde_json::Value| (fx(v), stands(&[[-0.9, -0.5, -0.9]]), Vec::new());
    let skin: Vec<V3> = b.positions.iter().map(|p| p.map(|x| x * 1.02)).collect();
    let haze = || Air::new(Some(Haze { mid: [0.; 3], reach: 4., ahead: 0.5, layers: vec![Layer { thick: 0.15, color: [0.9; 3], far: None, low: None, uneven: 0., billows: 1., seed: 1 }], turns: ([0.; 3], [0., 1., 0.], 1.) }), Vec::new(), 0.4);
    let glossy = Material { color: [0.8, 0.45, 0.35], rough: 0.25, ..Default::default() };
    let mirror = Material { metal: 1., rough: 0., color: [0.9; 3], ..Default::default() };
    for (what, glows, air, m, fstop, floor, clean) in [
        ("an orb", vec![orb()], no_air as fn() -> Air, glossy.clone(), None, true, false),
        ("an orb and a beam, cleaned", vec![orb(), beam()], no_air, glossy.clone(), None, true, true),
        ("a beam and a bolt", vec![beam(), (fx(serde_json::json!({"kind": "lightning"})), stands(&[[1.2, -0.3, 1.], [0.9, -0.6, -1.]]), Vec::new())], no_air, mirror.clone(), None, true, false),
        ("an aura", vec![(fx(serde_json::json!({"kind": "aura", "size": 0.25})), stands(&[[0.; 3]]), skin)], no_air, glossy.clone(), None, true, false),
        ("a ring in haze", vec![(fx(serde_json::json!({"kind": "ring", "size": 2.})), stands(&[[0., 0., -0.9]]), Vec::new()), orb()], haze, mirror.clone(), None, true, false),
        ("out of focus", vec![orb(), beam()], no_air, mirror.clone(), Some(0.7), true, false),
        ("effects that go", vec![(fx(serde_json::json!({"kind": "orb", "size": 0.6})), goes(&[near], [0.5, 0., 0.2]), Vec::new()), (fx(serde_json::json!({"kind": "beam"})), goes(&[[-1.2, -0.4, 0.9], [1.1, -0.5, -0.9]], [0., 0., 0.3]), Vec::new())], haze, glossy.clone(), None, true, false),
        ("a shield", vec![(fx(serde_json::json!({"kind": "shield", "size": 1.8})), stands(&[[0.; 3]]), Vec::new())], no_air, glossy.clone(), None, true, false),
        ("a smooth shield", vec![(fx(serde_json::json!({"kind": "shield", "size": 1.8, "cells": 0})), stands(&[[0.; 3]]), Vec::new())], no_air, glossy.clone(), None, true, false),
        ("a candle's flame", vec![flame(serde_json::json!({"kind": "flame", "like": "candle", "size": 1.1, "smoke": 1}))], no_air, glossy.clone(), None, true, false),
        ("a torch, and a beam behind it", vec![flame(serde_json::json!({"kind": "flame", "like": "torch", "size": 1.2, "smoke": 1, "wind": [0.4, 0, 0]})), beam()], no_air, mirror.clone(), None, true, false),
        ("a torch in haze, cleaned", vec![flame(serde_json::json!({"kind": "flame", "like": "torch", "size": 0.9}))], haze, glossy.clone(), None, true, true),
        ("a campfire on its coals", vec![(fx(serde_json::json!({"kind": "flame", "like": "campfire", "size": 1.2})), stands(&[[-0.2, -0.2, -1.]]), Vec::new())], no_air, glossy.clone(), None, true, false),
        ("a flame that goes", vec![(fx(serde_json::json!({"kind": "flame", "like": "torch", "size": 0.9})), goes(&[[-0.9, -0.5, -0.9]], [0.4, 0., 0.1]), Vec::new())], no_air, glossy.clone(), None, true, false),
        ("snow", vec![(fx(serde_json::json!({"kind": "snow", "glow": 12})), stands(&[[0.; 3]]), Vec::new())], no_air, mirror.clone(), None, true, false),
        ("rain, and an orb in it", vec![(fx(serde_json::json!({"kind": "rain"})), stands(&[[0.; 3]]), Vec::new()), orb()], haze, glossy.clone(), None, true, false),
        ("dust that goes", vec![(fx(serde_json::json!({"kind": "dust", "glow": 12, "many": 3})), goes(&[[0.; 3]], [0.; 3]), Vec::new())], no_air, glossy.clone(), None, true, false),
        ("behind glass", vec![orb(), beam()], no_air, Material { glass: 1., rough: 0., color: [1.; 3], ..Default::default() }, None, true, false),
        ("an explosion's sparks, arms and dust", vec![(fx(serde_json::json!({"kind": "explosion", "size": 1.6})), stands(&[[-0.9, -0.5, -0.9]]), Vec::new())], no_air, glossy.clone(), None, true, false),
        ("a splash", vec![(fx(serde_json::json!({"kind": "splash", "size": 1.2})), stands(&[[-0.9, -0.5, -0.9]]), Vec::new())], no_air, glossy.clone(), None, true, false),
        ("effects on nothing", vec![orb(), beam()], no_air, glossy, None, false, false),
    ] {
        let mats = [[Material { color: [0.7; 3], rough: 0.8, ..Default::default() }.ready()], [m.ready()]];
        let mut things = vec![Thing { mesh: &b, mats: &mats[1], xf: Xf::translate([0.3, 0.2, 0.]), seen: true, subject: true, many: &[] }];
        if floor {
            things.insert(0, Thing { mesh: &paper, mats: &mats[0], xf: Xf::IDENTITY, seen: true, subject: false, many: &[] });
        }
        let eye = View { tilt: 12., fstop, ..Default::default() }.fit([120, 90], b.positions.iter().map(|p| p.map(|x| x * 2.4)), [0.; 3], 1.5);
        let mut shot = Shot { clean, ..shot([120, 90], 64) };
        shot.rules.world = floor;
        let (a, b) = beside(Set { moments: vec![things], air, lights: vec![Light::area([3., -3., 4.], [0.; 3], [1.5, 1.], false, [60., 55., 50.])], world: World::even([0.05, 0.06, 0.09]), catch: (!floor).then_some(Catch { z: -1., color: 0.3 }), eye, shot, pool: true }, Also { glows, ..Default::default() });
        let [mean, each, rest] = apart(what, &a, &b);
        assert!(mean < 0.003 && each < 0.015 && rest < 0.004, "{what}");
    }
}

/// Under a sky: its clouds behind and lighting, what lies between near and far, with mist, shadows in it and spray.
#[test]
fn a_sky_is_the_same() {
    if none() {
        return;
    }
    let (paper, b) = (slab(24., -1.), ball([0.; 3], 1.));
    for (what, ask, flat, clean, of) in [
        ("a clear day", serde_json::json!({"kind": "clear", "air": false}), false, false, 1),
        ("clouds and mist", serde_json::json!({"kind": "cumulus", "sun": [50, 20], "air": {"far": 25, "mist": 0.7, "thick": 3, "billows": 2, "uneven": 0.8, "rays": 0.8}}), false, false, 1),
        ("a sea of fog", serde_json::json!({"kind": "dusk", "sun": [-20, 5], "air": {"like": "sea", "far": 40, "mist": 0.9, "thick": 1, "billows": 3, "color": [1, 0.8, 0.7]}}), false, true, 1),
        ("a sky in a mirror", serde_json::json!({"kind": "dawn", "air": {"far": 20, "rays": 0.5}}), false, false, 2),
        ("a flat eye", serde_json::json!({"kind": "torn", "air": {"far": 20, "mist": 0.6, "thick": 2}}), true, false, 1),
    ] {
        let mats = [[Material { color: [0.5; 3], rough: 0.8, ..Default::default() }.ready()], [Material { color: [0.8, 0.45, 0.35], rough: 0.4, ..Default::default() }.ready()], [Material { metal: 1., rough: 0., color: [0.9; 3], ..Default::default() }.ready()]];
        let things = vec![
            Thing { mesh: &paper, mats: &mats[0], xf: Xf::IDENTITY, seen: true, subject: false, many: &[] },
            Thing { mesh: &b, mats: &mats[of], xf: Xf::IDENTITY, seen: true, subject: true, many: &[] },
            Thing { mesh: &b, mats: &mats[1], xf: Xf::translate([2.5, 6., 0.2]), seen: true, subject: true, many: &[] },
        ];
        let eye = View { tilt: 6., flat, ..Default::default() }.fit([120, 90], b.positions.iter().map(|p| p.map(|x| x * 1.5)), [0.; 3], 1.6);
        let ask = SkyAsk::read(&ask).unwrap();
        let w = Weather::new(&ask);
        let shot = Shot { clean, ..shot([120, 90], 64) };
        let (a, b) = beside(Set { moments: vec![things], air: no_air, lights: vec![w.light()], world: w.world(128), catch: None, eye, shot, pool: true }, Also { sky: Some(ask), ..Default::default() });
        let [mean, each, rest] = apart(what, &a, &b);
        assert!(mean < 0.002 && each < 0.01 && rest < 0.004, "{what}");
    }
}

/// What lies by how a surface faces, along its UVs or not, wet and streaked; leaves of two colours; and water: a pool, one
/// full of chalk, white where it breaks, and a fall.
#[test]
fn covers_leaves_and_water_are_the_same() {
    use relay_art::tex::{cover, water};
    if none() {
        return;
    }
    let square = |f: &dyn Fn(f32, f32) -> [f32; 4]| {
        let mut png = Vec::new();
        let px: Vec<u8> = (0..64 * 64).flat_map(|i| f((i % 64) as f32 / 64., (i / 64) as f32 / 64.).map(|x| (x.clamp(0., 1.) * 255.) as u8)).collect();
        let mut e = png::Encoder::new(&mut png, 64, 64);
        e.set_color(png::ColorType::Rgba);
        e.write_header().unwrap().write_image_data(&px).unwrap();
        Picture::read(&png).unwrap()
    };
    const ROUND: f32 = std::f32::consts::TAU;
    let tile = |c: V3, k: f32, holes: bool| Arc::new(Tile::with(
        &square(&|u, v| { let w = 0.7 + 0.3 * (u * ROUND * k).sin() * (v * ROUND * 3.).cos(); [c[0] * w, c[1] * w, c[2], 0.5 + 0.5 * (u * ROUND * 4.).sin() * (v * ROUND * k).cos()] }),
        Some(&square(&|u, v| [0.5 + 0.2 * (u * ROUND * k).cos(), 0.5 + 0.2 * (v * ROUND * 5.).sin(), 1., 1.])),
        Some(&square(&|u, v| [0.5 + 0.5 * (v * ROUND * k).sin(), 0.5 + 0.4 * (u * ROUND * 2.).cos(), 0., 1.])), holes));
    let (stone, moss, mud) = (tile([0.6, 0.55, 0.5], 7., false), tile([0.3, 0.45, 0.2], 11., false), tile([0.4, 0.3, 0.2], 3., false));
    let laid = |along: bool, rain: Option<f64>| {
        let coats = vec![
            cover::Coat { mean: [0.2, 0.17, 0.14, 0.6], ..cover::coat(0.7, [0., 1.]) },
            cover::Coat { mean: [0.05, 0.12, 0.03, 0.8], share: 0.7, patch: 0.5, low: 0.6, bed: 1., dry: 0.8, ..cover::coat(0.4, [0.3, 0.7]) },
            cover::Coat { mean: [0.1, 0.06, 0.03, 0.9], height: Some([-0.2, -0.7]), path: 1., ..cover::coat(0.5, [-1., -0.9]) },
        ];
        let of = cover::Cover { name: "c".into(), blocks: None, coats, along, bands: 0.5, band: 0.4, streaks: 0.6, stain: [0.05, 0.04, 0.03], uneven: 0.5, wear: 0.6, dirt: 0.7, wet: Some(-0.6), rain, seed: 3, span: Default::default() };
        Material { cover: Some(Cover::new(&of, vec![stone.clone(), moss.clone(), mud.clone()])), rough: 0.8, ..Default::default() }
    };
    let (ripples, foam, threads) = (tile([0.5; 3], 5., false), tile([0.9; 3], 3., false), tile([0.8, 0.9, 0.9], 9., true));
    let of = |murk: f64, falls: bool| water::Water { murk, metres: [0.8, 0.5], ..water::plain("w", falls, Default::default()) };
    let pool = |murk: f64| Material { glass: 1., rough: 0.02, ior: 1.33, absorb: [1.2, 0.4, 0.5], water: Some(Water::new(&of(murk, false), ripples.clone(), foam.clone())), ..Default::default() };
    let fall = Material { rough: 0.6, over: 0.5, holes: Holes::Blend, color: [0.8, 0.9, 0.9], water: Some(Water::new(&of(0., true), ripples.clone(), threads)), ..Default::default() };
    // Marks as a land has them, its water and its paths in blue and a low alpha.
    let land = |mut m: Mesh, a: u8| {
        let marks: Vec<[u8; 4]> = (0..m.corner_verts.len()).map(|i| [(i * 37 % 200) as u8, (i * 53 % 230) as u8, (i * 91 % 256) as u8, if a < 140 { (i * 29 % 128) as u8 } else { 255 }]).collect();
        m.set_layer("color", Domain::Corner, Data::Rgba8(Arc::new(marks)));
        m
    };
    let (paper, b, marked) = (slab(6., -1.), ball([0.; 3], 1.), land(ball([0.; 3], 1.), 0));
    let foamy = land(ball([0.; 3], 1.), 255);
    for (what, m, mesh, clean) in [
        ("a cover", laid(false, None), &b, false), ("a cover, cleaned", laid(false, None), &b, true), ("a cover on a land", laid(false, None), &marked, false), ("a cover along its UVs", laid(true, None), &b, false), ("a cover in the rain", laid(false, Some(0.95)), &marked, false),
        ("leaves", Material { color: [0.2, 0.5, 0.1], other: Some([0.6, 0.4, 0.05]), over: 0.5, ..Default::default() }, &foamy, false),
        ("water", pool(0.), &b, false), ("water that breaks", pool(0.), &foamy, false), ("milky water", pool(0.6), &foamy, false), ("a fall", fall, &foamy, false),
    ] {
        let mats = [[Material { color: [0.7; 3], rough: 0.8, ..Default::default() }.ready()], [m.ready()], [Material { metal: 1., rough: 0., color: [0.9; 3], ..Default::default() }.ready()]];
        let things = vec![
            Thing { mesh: &paper, mats: &mats[0], xf: Xf::IDENTITY, seen: true, subject: false, many: &[] },
            Thing { mesh, mats: &mats[1], xf: Xf::rotate(2, 40.).then_after(&Xf::scale([1., 0.8, 0.9])), seen: true, subject: true, many: &[] },
            Thing { mesh: &b, mats: &mats[2], xf: Xf::translate([1.3, 0.6, -0.4]).then_after(&Xf::scale([0.6; 3])), seen: true, subject: true, many: &[] },
        ];
        let eye = View { tilt: 20., ..Default::default() }.fit([120, 90], b.positions.iter().map(|p| p.map(|x| x * 1.2)), [0.; 3], 1.3);
        // Whether a ray meets foam or clear water is left to the last digits of where it does, which two machines do not share:
        // what water shows is the same on the whole, and pixel for pixel to the noise.
        let wet = what.contains("water");
        let shot = Shot { clean, ..shot([120, 90], if wet { 256 } else { 64 }) };
        let (a, b) = both(Set { moments: vec![things], air: no_air, lights: vec![soft_box()], world: sky(), catch: None, eye, shot, pool: true });
        let [mean, each, rest] = apart(what, &a, &b);
        assert!(mean < if wet { 0.003 } else { 0.001 } && each < if wet { 0.03 } else { 0.005 } && rest < 0.004, "{what}");
    }
}

/// One thing in ninety places, turned, stretched, leaning and tinted: solid, cut full of holes, and
/// clear; by its side one that is there once.
#[test]
fn copies_are_the_same() {
    if none() {
        return;
    }
    let dots = picture(|u, v| [0.9, 0.5 + 0.5 * (u * 30.).sin(), 0.3, if (v * 6.).fract() < 0.6 { 1. } else { 0. }]);
    let bump = picture(|u, v| [0.5 + 0.2 * (u * 40.).sin(), 0.5 + 0.2 * (v * 30.).cos(), 0.95, 1.]);
    let (paper, b) = (slab(6., -1.), ball([0.; 3], 1.));
    let red = Material { color: [0.8, 0.45, 0.35], rough: 0.4, ..Default::default() };
    let twins: Vec<Twin> = (0..90).map(|i| {
        let u = |k: f64| ((i as f64 + 0.5) * k).fract();
        let size = [0.1 + 0.1 * u(0.31), 0.1 + 0.1 * u(0.17), 0.16];
        let xf = Xf::at_rot([(u(0.754_877) - 0.5) * 3.4, (u(0.569_84) - 0.5) * 3., -0.8 + 1.2 * u(0.41)], [u(0.71) * 90., 0., u(0.618) * 360.]).then_after(&Xf::scale(size));
        let tint = [255, 160 + (i % 90) as u8, (120 + i) as u8, 255];
        if i % 3 == 0 { Twin::of(&xf) } else { Twin { tint, ..Twin::of(&xf) } }
    }).collect();
    for (what, m, clean) in [
        ("copies", Material { normal_map: Some((Laid::plain(bump, 1.), 1.)), ..red.clone() }, false), ("copies, cleaned", red.clone(), true), ("copies with holes", Material { color_map: Some(Laid::plain(dots.clone(), 1.)), holes: Holes::Cut(0.5), ..red.clone() }, false),
        ("sheer copies", Material { color_map: Some(Laid::plain(dots, 1.)), holes: Holes::Blend, ..red.clone() }, false), ("glass copies", Material { glass: 1., rough: 0., color: [0.9, 1., 0.9], ..Default::default() }, false), ("copies of a mirror", Material { metal: 1., rough: 0.05, ..red }, false),
    ] {
        let mats = [[Material { color: [0.7; 3], rough: 0.8, ..Default::default() }.ready()], [m.ready()], [Material { metal: 1., rough: 0., color: [0.9; 3], ..Default::default() }.ready()]];
        let things = vec![
            Thing { mesh: &paper, mats: &mats[0], xf: Xf::IDENTITY, seen: true, subject: false, many: &[] },
            Thing { mesh: &b, mats: &mats[1], xf: Xf::IDENTITY, seen: true, subject: true, many: &twins },
            Thing { mesh: &b, mats: &mats[2], xf: Xf::translate([0., 1.2, 0.]), seen: true, subject: true, many: &[] },
        ];
        let eye = View { tilt: 20., ..Default::default() }.fit([120, 90], b.positions.iter().map(|p| [p[0] * 1.6, p[1] * 1.4, p[2]]), [0.; 3], 1.6);
        let shot = Shot { clean, ..shot([120, 90], 64) };
        let (a, b) = both(Set { moments: vec![things], air: no_air, lights: vec![soft_box()], world: sky(), catch: None, eye, shot, pool: true });
        let [mean, each, rest] = apart(what, &a, &b);
        assert!(mean < 0.002 && each < 0.02 && rest < 0.004, "{what}");
    }
    // One that is mirrored is said to be the processor's, not drawn otherwise.
    let (mats, turned, air) = ([Material::default().ready()], [Twin::of(&Xf::scale([-0.2, 0.2, 0.2]))], no_air());
    let things = [Thing { mesh: &b, mats: &mats, xf: Xf::IDENTITY, seen: true, subject: true, many: &turned }];
    let eye = View::default().fit([40, 30], b.positions.iter().copied(), [0.; 3], 1.);
    let why = gpu::film(&gpu::Job { moments: &[&things], least: 0., air: &air, hair: None, sky: None, glows: None, lights: &[soft_box()], world: &Arc::new(sky()), catch: None, eye: &eye, shot: &shot([40, 30], 4), pool: None, glow: false, motes: &[], relief: None, most: None, pieces: 1. }).err().unwrap();
    assert!(why.contains("mirrored"), "{why}");
}

/// Haze that lies unevenly and turns to its colour far off, with fog on the floor.
fn hazy() -> Air {
    let layer = |thick: f32, low: Option<[f32; 2]>, uneven: f32| Layer { thick, color: [0.8, 0.9, 1.], far: low.is_none().then_some([1., 0.6, 0.3]), low, uneven, billows: 1.5, seed: 5 };
    Air::new(Some(Haze { mid: [0.; 3], reach: 4., ahead: 0.5, layers: vec![layer(0.08, None, 0.6), layer(0.3, Some([-1., 0.3]), 0.)], turns: ([0.; 3], [0., 1., 0.], 3.) }), Vec::new(), 0.4)
}

/// A ragged ball of smoke, that burns within or does not.
fn cloud(glow: f32) -> Puff {
    let n = [40usize, 36, 44];
    let step = 1.6 / 44.;
    let lo = [-0.5 * n[0] as f32 * step, -0.5 * n[1] as f32 * step, 0.];
    let at = |i: usize| -> [f32; 3] { [i % n[0], i / n[0] % n[1], i / (n[0] * n[1])].map(|x| x as f32 + 0.5) };
    let full = |i: usize| {
        let q = at(i);
        let p: [f32; 3] = std::array::from_fn(|k| lo[k] + q[k] * step - [0., 0., 0.75][k]);
        let r = p.iter().map(|x| x * x).sum::<f32>().sqrt() / 0.6;
        ((1. - r) * 3. + (p[0] * 23.).sin() * (p[1] * 19.).cos() * (p[2] * 17.).sin() * 0.8).clamp(0., 1.)
    };
    let all = n[0] * n[1] * n[2];
    let thick: Vec<f32> = (0..all).map(full).collect();
    let heat = if glow > 0. { thick.iter().enumerate().map(|(i, t)| (t * (1.2 - at(i)[2] / 44.)).clamp(0., 1.)).collect() } else { Vec::new() };
    let c = Cloud { n, lo, step, thick, heat, blocks: Vec::new(), wide: [0; 3], lost: false }.blocked();
    Puff { cloud: Arc::new(c), at: [0.9, -0.2, -0.9], size: 1.2, thick: 4., color: [0.9, 0.85, 0.8], ahead: 0.4, fire: [[1., 0.6, 0.2], [1., 0.2, 0.03]], glow }
}

fn smoky() -> Air {
    Air::new(None, vec![cloud(0.)], 0.4)
}
fn burning() -> Air {
    Air::new(None, vec![cloud(6.)], 0.4)
}
fn all_air() -> Air {
    let h = Haze { mid: [0.; 3], reach: 4., ahead: 0.5, layers: vec![Layer { thick: 0.1, color: [0.9; 3], far: None, low: None, uneven: 0., billows: 1., seed: 1 }], turns: ([0.; 3], [0., 1., 0.], 1.) };
    Air::new(Some(h), vec![cloud(0.), Puff { at: [-1.2, 0.3, -0.9], ..cloud(8.) }], 0.4)
}

/// Haze, fog, smoke and fire round a ball: light found in them, what they let through, and fire as a lamp.
#[test]
fn the_air_is_the_same() {
    if none() {
        return;
    }
    let (paper, b) = (slab(6., -1.), ball([-0.3, 0., -0.3], 0.7));
    let mats = [[Material { color: [0.7; 3], rough: 0.8, ..Default::default() }.ready()], [Material { color: [0.8, 0.25, 0.15], rough: 0.4, ..Default::default() }.ready()], [Material { glass: 1., rough: 0., color: [1.; 3], ..Default::default() }.ready()]];
    for (what, air, flat, floor, lamps, of) in [("haze", hazy as fn() -> Air, false, true, true, 1), ("smoke", smoky, false, true, true, 1), ("fire alone", burning, false, true, false, 1), ("all of it", all_air, false, true, true, 2), ("on nothing", all_air, false, false, true, 1), ("flat", all_air, true, true, true, 1)] {
        let mut things = vec![Thing { mesh: &b, mats: &mats[of], xf: Xf::IDENTITY, seen: true, subject: true, many: &[] }];
        if floor {
            things.insert(0, Thing { mesh: &paper, mats: &mats[0], xf: Xf::IDENTITY, seen: true, subject: false, many: &[] });
        }
        let eye = View { tilt: 12., flat, ..Default::default() }.fit([96, 72], b.positions.iter().map(|p| p.map(|x| x * 2.)), [0.; 3], 1.5);
        let mut shot = shot([96, 72], 64);
        shot.rules.world = floor;
        let lights = if lamps { vec![soft_box(), Light::spot([2., 2.5, 3.], [0.; 3], 0.03, 30., 0.4, [600.; 3])] } else { Vec::new() };
        let world = if lamps { sky() } else { World::even([0.; 3]) };
        let (a, b) = both(Set { moments: vec![things], air, lights, world, catch: (!floor).then_some(Catch { z: -1., color: 0.3 }), eye, shot, pool: true });
        let [mean, each, rest] = apart(what, &a, &b);
        assert!(mean < 0.002 && each < 0.01 && rest < 0.002, "{what}");
    }
}

/// A ball that goes by and one that turns, lit by a plate that goes about, seen by an eye that does.
#[test]
fn what_goes_about_is_the_same() {
    if none() {
        return;
    }
    let dots = picture(|u, v| [0.9, 0.5 + 0.5 * (u * 30.).sin(), 0.3, if (v * 6.).fract() < 0.6 { 1. } else { 0. }]);
    let (paper, b, plate) = (slab(6., -1.), ball([0.; 3], 0.7), slab(0.5, 0.));
    let mats = [
        [Material { color: [0.7; 3], rough: 0.8, ..Default::default() }.ready()],
        [Material { color: [0.8, 0.25, 0.15], rough: 0.3, ..Default::default() }.ready()],
        [Material { color: [1.; 3], color_map: Some(Laid::plain(dots, 1.)), holes: Holes::Cut(0.5), ..Default::default() }.ready()],
        [Material { emit: [12., 9., 6.], ..Default::default() }.ready()],
        [Material { glass: 1., rough: 0., color: [0.9, 1., 0.9], ..Default::default() }.ready()],
        [Material { soft: 0.04, color: [0.9, 0.6, 0.5], ..Default::default() }.ready()],
    ];
    for (what, second, gone) in [("one goes by", 1, false), ("cut out", 2, false), ("glass", 4, false), ("skin", 5, false), ("the eye too", 1, true)] {
        let then = |t: f64| vec![
            Thing { mesh: &paper, mats: &mats[0], xf: Xf::IDENTITY, seen: true, subject: false, many: &[] },
            Thing { mesh: &b, mats: &mats[1], xf: Xf::translate([-0.9 + 0.3 * t, 0., 0.1 * t]), seen: true, subject: true, many: &[] },
            Thing { mesh: &b, mats: &mats[second], xf: Xf::translate([0.7, 0., 0.]).then_after(&Xf::rotate(0, 40. * t)).then_after(&Xf::scale([1., 0.6, 1.])), seen: true, subject: true, many: &[] },
            Thing { mesh: &plate, mats: &mats[3], xf: Xf::translate([0.4 * t, 0.3, 1.6]).then_after(&Xf::rotate(0, 180.)), seen: true, subject: false, many: &[] },
        ];
        let mut eye = View { tilt: 20., ..Default::default() }.fit([96, 72], b.positions.iter().map(|p| [p[0] * 2., p[1], p[2]]), [0.; 3], 1.5);
        if gone {
            eye.goes = Some(relay_art::render::eye::Goes { about: [0.; 3], spin: 0.2, pan: [0.05, -0.03], shift: [0.1, 0., 0.05] });
        }
        let (a, b) = both(Set { moments: [-1., -0.5, 0., 0.5, 1.].map(then).into(), air: if gone { all_air } else { no_air }, lights: vec![soft_box()], world: sky(), catch: None, eye, shot: shot([96, 72], 64), pool: true });
        let [mean, each, rest] = apart(what, &a, &b);
        assert!(mean < 0.004 && each < 0.05 && rest < 0.004, "{what}");
    }
}

/// With little memory a picture is drawn in bands, and is the same, the processor's too, with many samples asked for at
/// once; with too little it is not drawn, and why is said.
#[test]
fn little_memory_is_enough_or_said_to_be_too_little() {
    if none() {
        return;
    }
    let (paper, b) = (slab(6., -1.), ball([0.; 3], 1.));
    let mats = [[Material { color: [0.7; 3], rough: 0.8, ..Default::default() }.ready()], [Material { metal: 1., rough: 0.2, color: [0.9, 0.7, 0.3], ..Default::default() }.ready()]];
    let things = [Thing { mesh: &paper, mats: &mats[0], xf: Xf::IDENTITY, seen: true, subject: false, many: &[] }, Thing { mesh: &b, mats: &mats[1], xf: Xf::IDENTITY, seen: true, subject: true, many: &[] }];
    let (world, air) = (Arc::new(sky()), no_air());
    let size = [300, 500];
    let eye = View { tilt: 20., ..Default::default() }.fit(size, b.positions.iter().copied(), [0.; 3], 1.);
    let shot = Shot { clean: true, noise: 0.008, ..shot(size, 256) };
    let draw = |most: Option<u64>| gpu::film(&gpu::Job { moments: &[&things], least: 0., air: &air, hair: None, sky: None, glows: None, lights: &[soft_box()], world: &world, catch: None, eye: &eye, shot: &shot, pool: Some(([0.; 3], 1.5)), glow: true, motes: &[], relief: None, most, pieces: 1. }).map(|d| (d.film, d.bytes));
    let (whole, bytes) = draw(None).unwrap();
    // As little as the smallest band takes: the cleaner reads rows above and under it, more of them since it keeps grain.
    let (some, less) = draw(Some(84 << 20)).unwrap();
    assert!(less < bytes && less <= 84 << 20, "{less} bytes of {bytes}");
    let off = whole.light.iter().zip(&some.light).filter(|(a, b)| a != b).count();
    assert!(off == 0 && whole.clear == some.clear && whole.worst == some.worst, "{off} pixels are otherwise in bands");
    let mut scene = Scene::over(&[&things], 0., vec![soft_box()], world.clone(), None);
    scene.pixel = eye.pixels(size[0]);
    pool::fill(&mut scene, &eye, &shot, [0.; 3], 1.5);
    let by_hand = develop(&scene, &eye, &shot, true);
    let [mean, each, rest] = apart("in bands", &by_hand, &some);
    assert!(mean < 0.002 && each < 0.01 && rest < 0.004 && by_hand.top == 256 && some.top == 256 && (by_hand.mean / some.mean - 1.).abs() < 0.01, "{} samples and {}", by_hand.mean, some.mean);
    let why = draw(Some(20 << 20)).err().unwrap();
    assert!(why.contains("MB"), "{why}");
    assert!(draw(None).unwrap().0.light == whole.light, "and then it is drawn as before");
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
        gpu::film(&gpu::Job { moments: &[&things], least: 0., air: &air, hair: None, sky: None, glows: None, lights: &[soft_box()], world: &world, catch: None, eye: &eye, shot: &shot, pool: Some(([0.; 3], 1.5)), glow: k == 2, motes: &[], relief: None, most: None, pieces: 1. }).unwrap_or_else(|e| panic!("{e}")).film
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
        let (a, b) = both(Set { moments: vec![things], air: no_air, lights: vec![soft_box()], world: sky(), catch: None, eye, shot: shot([64, 64], 64), pool: false });
        let [mean, each, rest] = apart(what, &a, &b);
        assert!(mean < 0.0005 && each < 0.002 && rest < 0.001, "{what}");
    }
}

/// Light that goes on under skin from one material into the next.
#[test]
fn skin_in_two_materials_is_the_same() {
    if none() {
        return;
    }
    let (paper, b) = (slab(6., -1.), ball([0.; 3], 1.));
    let half = |up: bool| {
        let tris: Vec<[u32; 3]> = b.tris().filter(|t| (t.iter().map(|v| b.positions[*v as usize][2]).sum::<f32>() > 0.) == up).collect();
        let mut m = Mesh::from_triangles(b.positions.to_vec(), &tris);
        m.set_layer("normal", Domain::Corner, Data::V3(Arc::new(tris.iter().flatten().map(|v| b.positions[*v as usize]).collect())));
        m
    };
    let (up, down) = (half(true), half(false));
    let mats = [
        [Material { color: [0.7; 3], rough: 0.8, ..Default::default() }.ready()],
        [Material { soft: 0.08, color: [0.9, 0.6, 0.5], rough: 0.4, ..Default::default() }.ready()],
        [Material { soft: 0.08, color: [0.5, 0.4, 0.3], rough: 0.6, ..Default::default() }.ready()],
    ];
    let things = [&paper, &up, &down].into_iter().zip(&mats).enumerate().map(|(i, (m, k))| Thing { mesh: m, mats: k, xf: Xf::IDENTITY, seen: true, subject: i > 0, many: &[] }).collect();
    let eye = View { tilt: 20., ..Default::default() }.fit([64, 64], b.positions.iter().copied(), [0.; 3], 1.);
    let (a, b) = both(Set { moments: vec![things], air: no_air, lights: vec![soft_box()], world: sky(), catch: None, eye, shot: shot([64, 64], 64), pool: false });
    let [mean, each, rest] = apart("skin in two materials", &a, &b);
    assert!(mean < 0.0005 && each < 0.002 && rest < 0.001);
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
            let (a, b) = both(Set { moments: vec![things], air: no_air, lights: lights.clone(), world: world(), catch: (!floor).then_some(Catch { z: -1., color: 0.3 }), eye, shot, pool: false });
            let [mean, each, rest] = apart(&name, &a, &b);
            assert!(mean < 0.0005 && each < 0.002 && rest < 0.001, "{name}");
        }
    }
}
