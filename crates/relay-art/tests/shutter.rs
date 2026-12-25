//! What goes by while the lens is open: how much of a pixel it is in is how much of the time it was
//! there, its light and its shadow are the mean of all its moments, and what stands still is as it was.

use relay_art::render::eye::View;
use relay_art::render::light::{Light, World};
use relay_art::render::material::Material;
use relay_art::render::scene::{Scene, Thing};
use relay_art::render::shoot::{develop, shoot, Film, Shot};
use relay_art::render::trace::Rules;
use relay_art::service::Service;
use relay_mesh::math::Xf;
use relay_mesh::Mesh;
use serde_json::{json, Value};
use std::path::PathBuf;

/// A flat round plate of radius `r` in the picture's plane, seen from the front.
fn plate(r: f32) -> Mesh {
    let n = 96u32;
    let mut p = vec![[0f32; 3]];
    p.extend((0..n).map(|i| { let (s, c) = (i as f32 / n as f32 * std::f32::consts::TAU).sin_cos(); [c * r, 0., s * r] }));
    Mesh::from_triangles(p, &(0..n).map(|i| [0, 1 + i, 1 + (i + 1) % n]).collect::<Vec<_>>())
}

fn slab(r: f32, z: f32) -> Mesh {
    Mesh::from_triangles(vec![[-r, -r, z], [r, -r, z], [r, r, z], [-r, r, z]], &[[0, 1, 2], [0, 2, 3]])
}

const SIZE: usize = 64;
const RULES: Rules = Rules { depth: 16, caustics: false, clamp: 1e6, world: false, behind: [0.5; 3] };

/// `things`, each with where it is at each moment, over 4 metres a side of a flat view.
fn film(things: &[(&Mesh, Material, Vec<Xf>)], lights: Vec<Light>, world: World, tilt: f32, samples: u32, clean: bool) -> Film {
    let mats: Vec<[Material; 1]> = things.iter().map(|t| [t.1.clone().ready()]).collect();
    let many = things.iter().map(|t| t.2.len()).max().unwrap();
    let list: Vec<Vec<Thing>> = (0..many).map(|k| things.iter().zip(&mats).map(|(t, m)| Thing { mesh: t.0, mats: m, xf: t.2[k.min(t.2.len() - 1)], seen: true, subject: true, many: &[] }).collect()).collect();
    let scene = Scene::over(&list.iter().map(|l| &l[..]).collect::<Vec<_>>(), 1e-6, lights, world.into(), None);
    assert_eq!(scene.moves(), many > 1);
    let size = [SIZE as u32; 2];
    let eye = View { turn: 0., tilt, flat: true, across: Some(4.), to: Some([0.; 3]), ..Default::default() }.fit(size, [[-2f32; 3], [2.; 3]].into_iter(), [0.; 3], 4.);
    let shot = Shot { size, samples, noise: 0., until: None, seed: 5, rules: RULES, exposure: 1., clean };
    if clean { develop(&scene, &eye, &shot, false) } else { shoot(&scene, &eye, &shot) }
}

fn at(x: f32, y: f32, z: f32) -> Xf {
    Xf::translate([x as f64, y as f64, z as f64])
}

#[test]
fn a_plate_that_goes_by_covers_a_pixel_as_long_as_it_is_there() {
    let (r, far) = (0.5f32, 1.5f32);
    let m = plate(r);
    let gray = Material { color: [0.5; 3], ..Default::default() };
    let still = film(&[(&m, gray.clone(), vec![Xf::IDENTITY])], vec![], World::even([1.; 3]), 0., 64, false);
    for clean in [false, true] {
        let gone = film(&[(&m, gray.clone(), vec![at(-far / 2., 0., 0.), Xf::IDENTITY, at(far / 2., 0., 0.)])], vec![], World::even([1.; 3]), 0., 256, clean);
        // As much of it in all, and as much light.
        let sum = |f: &Film| f.clear.iter().map(|c| 1. - c).sum::<f32>();
        assert!((sum(&gone) / sum(&still) - 1.).abs() < 0.005, "{} {}", sum(&gone), sum(&still));
        let light = |f: &Film| f.light.iter().map(|l| l[1]).sum::<f32>();
        assert!((light(&gone) / light(&still) - 1.).abs() < 0.01, "{} {}", light(&gone), light(&still));
        let (mut off, mut most) = (0f32, 0f32);
        for y in 0..SIZE {
            for x in 0..SIZE {
                // The share of the time a place is within the plate, over the pixel (whose edge is soft a little).
                let want = (0..81).map(|k| {
                    let soft = |k: usize| { let u: f32 = (k as f32 + 0.5) / 9.; if u < 0.5 { (2. * u).sqrt() - 1. } else { 1. - (2. - 2. * u).sqrt() } };
                    let p = [x as f32 + 0.5 + soft(k % 9), y as f32 + 0.5 + soft(k / 9)].map(|v| v / SIZE as f32 * 4. - 2.);
                    let half = (r * r - p[1] * p[1]).max(0.).sqrt();
                    ((p[0] + half).min(far / 2.) - (p[0] - half).max(-far / 2.)).max(0.) / far
                }).sum::<f32>() / 81.;
                let d = (1. - gone.clear[y * SIZE + x] - want).abs();
                (off, most) = (off + d / (SIZE * SIZE) as f32, most.max(d));
            }
        }
        assert!(off < 0.004 && most < 0.09, "clean {clean}: {off} in the mean, {most} at the worst");
    }
}

/// Lit by a lamp that goes by, and shaded by a plate that does, a floor has the mean of what it has at every moment.
#[test]
fn light_and_shadow_are_the_mean_of_all_moments() {
    let (floor, small) = (slab(3., 0.), plate(0.4));
    let white = Material { color: [0.7; 3], ..Default::default() };
    let glows = Material { color: [0.; 3], emit: [20.; 3], ..Default::default() };
    let dark = Material { color: [0.; 3], ..Default::default() };
    let way = |t: f32| [at(-1. + 2. * t, 0.3, 1.2), at(0.5, -1. + 2. * t, 0.6)];
    let make = |ts: &[f32], samples: u32| {
        let of = |k: usize| ts.iter().map(|t| way(*t)[k]).collect::<Vec<_>>();
        film(&[(&floor, white.clone(), vec![Xf::IDENTITY]), (&small, glows.clone(), of(0)), (&small, dark.clone(), of(1))], vec![], World::even([0.; 3]), 90., samples, false)
    };
    let gone = make(&[0., 0.5, 1.], 512);
    let n = 16;
    let mut mean = vec![0f32; SIZE * SIZE];
    for k in 0..n {
        make(&[(k as f32 + 0.5) / n as f32], 64).light.iter().zip(&mut mean).for_each(|(l, m)| *m += l[1] / n as f32);
    }
    // Eight places a side: what is left of the luck of either is small there.
    let block = |v: &dyn Fn(usize) -> f32, bx: usize, by: usize| (0..64).map(|i| v((by * 8 + i / 8) * SIZE + bx * 8 + i % 8)).sum::<f32>() / 64.;
    let whole = mean.iter().sum::<f32>() / mean.len() as f32;
    for i in 0..64 {
        let (a, b) = (block(&|p| gone.light[p][1], i % 8, i / 8), block(&|p| mean[p], i % 8, i / 8));
        assert!((a - b).abs() < whole * 0.04 + b * 0.05, "block {i}: {a} where the mean of its moments is {b}");
    }
    let sum = gone.light.iter().map(|l| l[1]).sum::<f32>() / gone.light.len() as f32;
    assert!((sum / whole - 1.).abs() < 0.01, "{sum} {whole}");
}

struct Tree(PathBuf, Service);

impl Tree {
    fn new(name: &str) -> Tree {
        let root = std::env::temp_dir().join(format!("relay-art-shutter-{name}-{}", std::process::id()));
        std::fs::create_dir_all(&root).unwrap();
        std::fs::write(root.join("a.star"), r#"
a = Asset("SM_Arm")
a.box((.1, .1, .1), at=(.45, 0, 0), mat="White")
a.done(ao=0)
f = Figure("SK_Cart")
f.bone("root")
f.bone("cart", "root", at=(0, 0, 0))
f.add(solid.box((.2, .2, .2), at=(0, 0, .1)), "White", bone="cart")
f.done()
f.clip("Once", 1).keys("cart", [(0, (0, 0, 0)), (1, (0, 0, 0))])
c = f.clip("Go", 1, loop=True)
for (t, x) in [(0, 0), (1, 2.4)]:
    c.key(t, "root", (0, 0, 0), at=(x, 0, 0), ease="linear")
d = f.clip("Stop", 1)
for (t, x) in [(0, 0), (1, 2.4)]:
    d.key(t, "root", (0, 0, 0), at=(x, 0, 0), ease="linear")
"#).unwrap();
        Tree(root, Service::new(Default::default()))
    }

    /// The call's answer, and its picture's bytes.
    fn draw(&self, more: Value) -> (Value, Vec<u8>) {
        let mut v = json!({"op": "render", "root": self.0, "path": "a.star", "out": "p.png", "size": 64, "samples": 64, "noise": 0, "light": "soft", "seconds": 60, "fresh": true});
        v.as_object_mut().unwrap().extend(more.as_object().unwrap().clone());
        let a = self.1.handle(&v);
        assert_eq!(a["ok"], true, "{a}");
        let b = std::fs::read(self.0.join("p.png")).unwrap();
        (a, b)
    }
}

impl Drop for Tree {
    fn drop(&mut self) {
        std::fs::remove_dir_all(&self.0).ok();
    }
}

/// How much is there, of each pixel, 0 to 1.
fn there(png: &[u8]) -> Vec<f32> {
    let mut r = png::Decoder::new(std::io::Cursor::new(png)).read_info().unwrap();
    let mut b = vec![0; r.output_buffer_size().unwrap()];
    r.next_frame(&mut b).unwrap();
    b.chunks(4).map(|p| p[3] as f32 / 255.).collect()
}

#[test]
fn without_a_shutter_or_without_going_about_nothing_changes() {
    let t = Tree::new("none");
    let plain = t.draw(json!({"of": "SM_Arm"}));
    assert_eq!(t.draw(json!({"of": "SM_Arm", "shutter": 0})).1, plain.1);
    let still = t.draw(json!({"of": "SM_Arm", "shutter": 0.5}));
    assert!(still.1 == plain.1 && still.0["notes"].to_string().contains("nothing goes about"), "{}", still.0);
    // The middle of what goes about is where a picture without a shutter has it.
    let clip = |shutter: f32| t.draw(json!({"of": [{"of": "SK_Cart", "clip": "Go", "time": 0.5}], "shutter": shutter, "camera": {"flat": true, "turn": 0, "tilt": 0, "across": 1, "to": [1.2, 0, 0.1]}}));
    let mid = |b: &[u8]| { let a = there(b); let all: f32 = a.iter().sum(); a.iter().enumerate().map(|(i, k)| (i % 64) as f32 * k).sum::<f32>() / all };
    let (a, b) = (clip(0.), clip(1.));
    assert!(a.1 != b.1 && (mid(&a.1) - mid(&b.1)).abs() < 0.3, "{} {}", mid(&a.1), mid(&b.1));
    assert!((b.0["blur_px"].as_f64().unwrap() - 2.4 / 24. * 64.).abs() < 0.3, "{}", b.0);
}

/// Once round while the lens is open: a ring, as strong all the way round.
#[test]
fn what_turns_goes_round_and_not_across() {
    let t = Tree::new("ring");
    let a = there(&t.draw(json!({"of": [{"of": "SM_Arm", "spin": [0, 0, 360. * 24. / 0.5]}], "shutter": 0.5, "samples": 256, "camera": {"flat": true, "turn": 0, "tilt": 90, "across": 1.2, "to": [0, 0, 0]}})).1);
    let on = |r: f32| (0..24).map(|k| { let (s, c) = (k as f32 / 24. * std::f32::consts::TAU).sin_cos(); a[(32. + s * r / 1.2 * 64.) as usize * 64 + (32. + c * r / 1.2 * 64.) as usize] }).collect::<Vec<f32>>();
    let ring = on(0.45);
    // A box a tenth wide on a ring that is 2.83 long.
    let want = 0.1 / (0.45 * std::f32::consts::TAU);
    assert!(ring.iter().all(|k| (k - want).abs() < 0.02), "{want}: {ring:?}");
    assert!(on(0.3).iter().chain(&on(0.56)).all(|k| *k < 0.004), "{:?}", on(0.3));
}

/// A loop goes on where it begins again; what is no loop stands still before it begins and once it ends.
#[test]
fn a_clips_ends_are_what_they_are_when_it_plays() {
    let t = Tree::new("ends");
    let shot = |clip: &str, time: f32, x: f32| there(&t.draw(json!({"of": [{"of": "SK_Cart", "clip": clip, "time": time}], "shutter": 1, "camera": {"flat": true, "turn": 0, "tilt": 0, "across": 1, "to": [x, 0, 0.1]}})).1);
    // Two tenths wide, at 2.4 metres a second for a 24th of one, over a metre of 64 pixels.
    // A pixel gathers over a tent two of them wide, as the plate above has it: most from its middle, a little from the next.
    let soft = |k: usize| { let u = (k as f32 + 0.5) / 64.; if u < 0.5 { (2. * u).sqrt() - 1. } else { 1. - (2. - 2. * u).sqrt() } };
    let want = |x: usize, way: &dyn Fn(f32) -> f32| (0..200).map(|k| {
        let mid = way((k as f32 + 0.5) / 200. - 0.5) * 0.1;
        (0..64).filter(|j| ((x as f32 + 0.5 + soft(*j)) / 64. - 0.5 - mid).abs() < 0.1).count() as f32 / 64.
    }).sum::<f32>() / 200.;
    type Way = fn(f32) -> f32;
    let cases: [(&str, f32, f32, Way); 6] = [("Go", 0.5, 1.2, |t| t), ("Go", 0., 0., |t| t), ("Go", 1., 2.4, |t| t), ("Stop", 0.5, 1.2, |t| t), ("Stop", 0., 0., |t| t.max(0.)), ("Stop", 1., 2.4, |t| t.min(0.))];
    for (clip, time, x, way) in cases {
        let a = shot(clip, time, x);
        for (i, got) in a[32 * 64..33 * 64].iter().enumerate() {
            let want = want(i, &way);
            assert!((got - want).abs() < 0.07, "{clip} at {time}, pixel {i}: {got} where {want} is right");
        }
    }
}

#[test]
fn a_camera_that_goes_about_blurs_what_stands() {
    let t = Tree::new("eye");
    let shot = |camera: Value| { let mut c = json!({"turn": 0, "tilt": 0, "from": [0, -4, 0], "to": [0, 0, 0], "lens": 100}); c.as_object_mut().unwrap().extend(camera.as_object().unwrap().clone()); there(&t.draw(json!({"of": [{"of": "SM_Arm", "at": [-0.45, 0, 0]}], "camera": {"from": c["from"], "to": c["to"], "lens": c["lens"], "pan": c["pan"], "spin": c["spin"], "speed": c["speed"]}, "shutter": 1})).1) };
    let still = shot(json!({}));
    let all = |a: &[f32]| a.iter().sum::<f32>();
    let high = |a: &[f32]| (0..64).filter(|y| a[y * 64 + 32] > 0.1).count();
    let wide = |a: &[f32]| (0..64).filter(|x| a[32 * 64 + x] > 0.1).count();
    let side = shot(json!({"pan": [120, 0]}));
    let up = shot(json!({"pan": [0, 120]}));
    let along = shot(json!({"speed": [7, 0, 0]}));
    assert!((all(&side) / all(&still) - 1.).abs() < 0.03 && (all(&up) / all(&still) - 1.).abs() < 0.03);
    assert!(wide(&side) > wide(&still) + 8 && high(&side) <= high(&still), "{} {}", wide(&side), wide(&still));
    assert!(high(&up) > high(&still) + 8 && wide(&up) <= wide(&still));
    assert!(wide(&along) > wide(&still) + 7);
    // Round what it looks at, that stays where it is.
    let round = shot(json!({"spin": 240}));
    assert!((all(&round) / all(&still) - 1.).abs() < 0.06 && wide(&round) < wide(&still) + 4, "{} {}", wide(&round), wide(&still));
}

/// A face that changes shape does so while the lens is open as well.
#[test]
fn a_face_is_blurred_as_a_body_is() {
    let t = Tree::new("face");
    std::fs::write(t.0.join("h.star"), "h = Figure(\"SK_H\")\nh.human(tris=4000)\nh.eyes()\nh.done()\nh.clip(\"Blink\", 1).face(\"blink\", [(0, 0), (.45, 0), (.55, 1), (1, 1)])\n").unwrap();
    let blur = |time: f32| t.draw(json!({"path": "h.star", "of": [{"of": "SK_H", "clip": "Blink", "time": time}], "shutter": 1, "samples": 4, "camera": {"on": "head", "near": 0.12}})).0["blur_px"].as_f64().unwrap();
    assert!(blur(0.5) > 0.5 && blur(0.2) == 0., "{} {}", blur(0.5), blur(0.2));
}

#[test]
fn as_many_threads_as_there_are_blur_the_same() {
    let t = Tree::new("threads");
    let ask = json!({"of": [{"of": "SK_Cart", "clip": "Go", "time": 1}, {"of": "SM_Arm", "spin": [500, 0, 900], "at": [2.4, 0, 0.6]}], "shutter": 0.7, "floor": "shadow", "samples": 32, "noise": 0.04});
    let one = rayon::ThreadPoolBuilder::new().num_threads(1).build().unwrap().install(|| t.draw(ask.clone()).1);
    assert!(one == t.draw(ask).1);
}

#[test]
fn a_film_is_blurred_too_and_a_thing_goes_through_it() {
    let t = Tree::new("film");
    let film = |more: Value| {
        let mut v = json!({"op": "render", "root": t.0, "path": "a.star", "out": "p.mp4", "size": 64, "samples": 8, "video": {"seconds": 0.2, "fps": 10}, "of": [{"of": "SM_Arm", "speed": [2, 0, 0]}], "fresh": true});
        v.as_object_mut().unwrap().extend(more.as_object().unwrap().clone());
        t.1.handle(&v)
    };
    let a = film(json!({"shutter": 0.5}));
    if a["ok"] != true && a["error"]["message"].as_str().is_some_and(|m| m.contains("ffmpeg")) {
        return;
    }
    // Half of a tenth of a second, at 2 metres a second.
    assert!(a["ok"] == true && a["frames"] == 2 && a["blur_px"].as_f64().unwrap() > 5., "{a}");
    assert!(film(json!({}))["blur_px"].is_null());
}

/// Smoke and motes are drawn out as what is solid is, and nothing says that all of it stands still.
#[test]
fn what_floats_is_blurred_too() {
    let t = Tree::new("floats");
    // How much of it there is, and how much it changes from row to row: it rises.
    let sharp = |b: &[u8]| -> (f64, f64) {
        let p = there(b);
        let w = 64;
        let sum = p.iter().map(|x| *x as f64).sum::<f64>();
        (sum, (w..w * w).map(|i| ((p[i] - p[i - w]) as f64).powi(2)).sum::<f64>())
    };
    let smoke = |shutter: f32| t.draw(json!({"of": [{"of": "SM_Arm", "at": [0, 0, 9]}], "camera": {"from": [0, -4, 0.7], "to": [0, 0, 0.7]}, "smoke": {"from": [0, 0, 0], "size": 1.2, "kind": "steam"}, "background": "clear", "shutter": shutter, "samples": 16}));
    let ((_, shut), (said, open)) = (smoke(0.), smoke(4.));
    let ((a, x), (b, y)) = (sharp(&shut), sharp(&open));
    assert!(a > 20. && (b / a - 1.).abs() < 0.15, "as much of it: {a} {b}");
    assert!(y < 0.97 * x, "less sharp: {x} {y}");
    assert!(!said["notes"].to_string().contains("nothing goes about"), "{said}");
    // Embers are streaks, as bright in all.
    let motes = |shutter: f32| {
        let (said, b) = t.draw(json!({"of": [{"of": "SM_Arm", "at": [0, 0, 9]}], "camera": {"from": [0, -4, 0.7], "to": [0, 0, 0.7]}, "motes": {"kind": "embers", "size": 2, "many": 40}, "light": "none", "lights": [], "background": "#000000", "bloom": 0, "shutter": shutter, "samples": 4, "size": 256}));
        // The card has them, open or shut: that they are the same as the processor's is held in `gpu.rs`.
        assert!(!said["drawn_by"].as_str().unwrap().contains("motes"), "{said}");
        let mut r = png::Decoder::new(std::io::Cursor::new(&b[..])).read_info().unwrap();
        let mut p = vec![0; r.output_buffer_size().unwrap()];
        r.next_frame(&mut p).unwrap();
        let n = p.len() / (256 * 256);
        p.chunks(n).filter(|c| c[0] > 24).count()
    };
    let (shut, open) = (motes(0.), motes(4.));
    assert!(shut > 10 && open as f32 > shut as f32 * 1.3, "{shut} {open}");
}

/// A thing that goes through smoke has it behind it in a still too, and what smokes as it goes leaves its smoke behind.
#[test]
fn smoke_stays_behind_what_carries_it() {
    let t = Tree::new("behind");
    // Where the middle of what is there is, from side to side.
    let middle = |b: &[u8]| { let p = there(b); let sum: f32 = p.iter().sum(); assert!(sum > 5., "{sum}"); p.iter().enumerate().map(|(i, x)| x * (i % 64) as f32).sum::<f32>() / sum };
    let shot = |clip: &str| middle(&t.draw(json!({"of": [{"of": "SK_Cart", "clip": clip, "time": 0.5}], "camera": {"from": [1.2, -7, 0.8], "to": [1.2, 0, 0.8]}, "smoke": {"from": "cart", "size": 1, "solid": false}, "background": "clear", "samples": 8})).1);
    // At this moment of "Stop" it is where it is in "Go"; in "Once" it has stood at the other end all the time.
    let (goes, stands) = (shot("Stop"), shot("Once"));
    let left = 32. - goes;
    assert!(left > 0.5, "its smoke trails: {goes}, and stood at {stands}");
}
