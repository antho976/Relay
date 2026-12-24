//! A street of town houses put along a line, rain on it, what lies on a forest's floor, things strewn on and by
//! others that were strewn, and what is said of a thing the ground hides.

use relay_art::engine::{Built, Engine};
use relay_art::service::Service;
use room::Room;
use serde_json::{json, Value};
use std::sync::Arc;

mod room;

fn made(call: &str) -> Arc<Built> {
    let src = format!("a = Asset('SM_X')\na.add({call})\na.done(ao = 0, collide = 'none')\n");
    Engine::default().build("s.star", &src, &[]).unwrap_or_else(|e| panic!("{call}: {e}")).1[0].built.clone()
}

fn fault(src: &str) -> String {
    Engine::default().build("s.star", src, &[]).err().unwrap_or_else(|| panic!("{src} should fail")).to_string()
}

#[test]
fn a_house_is_as_large_as_it_was_told_and_the_same_each_time() {
    for (kind, front) in [("timber", "gable"), ("stone", "eaves"), ("brick", "gable"), ("plaster", "eaves")] {
        let call = format!("world.house('{kind}', front = '{front}', width = 6, depth = 7, storeys = 3, height = 2.5, ridge = 4, lit = .5, seed = 3)");
        let b = made(&call);
        let r = &b.report;
        // Three storeys and the roof over them, a chimney at most over that; its foot is where it stands.
        assert!((11. ..15.5).contains(&r.bbox_max[2]) && r.bbox_min[2] > -0.6, "{kind}: {:?} {:?}", r.bbox_min, r.bbox_max);
        assert!((5.9..8.5).contains(&(r.bbox_max[0] - r.bbox_min[0])), "{kind}: {:?} {:?}", r.bbox_min, r.bbox_max);
        assert!((3_000..900_000).contains(&b.finished.mesh.corner_verts.len()), "{kind}: {} corners", b.finished.mesh.corner_verts.len());
        assert!(b.glb == made(&call).glb, "{kind}: the same words, the same bytes");
    }
    assert!(made("world.house(seed = 1)").glb != made("world.house(seed = 2)").glb, "every seed another");
    let of = |more: &str| fault(&format!("a = Asset('SM_X')\na.add(world.house({more}))\na.done()\n"));
    assert!(of("storeys = 90").contains("1 to 8"), "{}", of("storeys = 90"));
    assert!(of("width = 4000").contains("2.8 to 40"), "{}", of("width = 4000"));
    assert!(of("'timbr'").contains("timber"), "{}", of("'timbr'"));
    assert!(of("age = .6").contains("world.ruin"), "{}", of("age = .6"));
}

const LAND: &str = "a = Asset('SM_L')\na.box((90, 90, 1), at = (0, 0, -.5), mat = 'Land')\na.done(collide = 'none')\ndef block(n, w, d, h):\n    b = Asset(n)\n    b.box((w, d, h), at = (0, 0, h / 2), mat = 'Red')\n    b.done(collide = 'none')\n    return b\n";

#[test]
fn a_row_stands_edge_to_edge_with_its_fronts_to_the_line() {
    let src = format!("{LAND}x, y = block('SM_A', 4, 6, 5), block('SM_B', 6, 8, 5)\np = world.place(a)\np.row([x, y], [(-30, 0), (30, 0)], wide = 8)\n");
    let e = Engine::default();
    let (r, ..) = e.build("s.star", &src, &[]).unwrap();
    let l = e.level(None, &r).unwrap();
    for side in [1., -1.] {
        let mut some: Vec<(f64, f64, f64)> = l.placed.iter().filter(|p| p.at[1] * side > 0.).map(|p| {
            let (w, d) = if p.mesh == "SM_A" { (4., 6.) } else { (6., 8.) };
            // Its front is four metres from the line and looks at it.
            assert!((p.at[1].abs() - 4. - d / 2.).abs() < 1e-3, "{:?}", p.at);
            assert!((p.rot[2] - if side > 0. { 0. } else { 180. }).abs() < 1e-3, "{:?}", p.rot);
            (p.at[0], w, d)
        }).collect();
        some.sort_by(|a, b| a.0.total_cmp(&b.0));
        assert!(some.len() >= 9, "{}", some.len());
        for w in some.windows(2) {
            assert!((w[1].0 - w[0].0 - (w[0].1 + w[1].1) / 2.).abs() < 2e-3, "edge to edge: {w:?}");
            assert!(w[0].1 != w[1].1, "no two alike beside each other");
        }
    }
    let of = |line: &str| fault(&format!("{LAND}p = world.place(a)\n{line}\n"));
    assert!(of("p.row(a, [(0, 0)])").contains("two places"), "{}", of("p.row(a, [(0, 0)])"));
    assert!(of("p.row([], [(0, 0), (1, 1)])").contains("empty"), "{}", of("p.row([], [(0, 0), (1, 1)])"));
}

#[test]
fn what_is_strewn_goes_on_and_by_what_was_strewn() {
    let src = format!("{LAND}b, m, f = block('SM_B', 2, 2, 1.5), block('SM_M', .1, .1, .05), block('SM_F', .1, .1, .2)\np = world.place(a)\np.strew(b, n = 40, keep = 5, scale = (.6, 1.6))\np.strew(m, n = 800, on = [b], slope = (0, 20))\np.strew(f, n = 800, near = {{b: 1}})\np.strew(f, n = 800, off = {{b: 2}}, seed = 5)\n");
    let e = Engine::default();
    let (r, ..) = e.build("s.star", &src, &[]).unwrap();
    let l = e.level(None, &r).unwrap();
    let of = |n: &str| &l.strewn.iter().find(|s| s.mesh == n).unwrap().twins;
    let at = |t: &relay_art::render::crowd::Twin| t.xf.map(|r| r[3]);
    let blocks: Vec<([f32; 3], f32)> = of("SM_B").iter().map(|t| (at(t), (0..3).map(|r| t.xf[r][0].powi(2)).sum::<f32>().sqrt())).collect();
    assert!(blocks.len() >= 30 && of("SM_M").len() >= 700, "{} {}", blocks.len(), of("SM_M").len());
    for t in of("SM_M").iter() {
        let p = at(t);
        assert!(blocks.iter().any(|(b, k)| (p[0] - b[0]).hypot(p[1] - b[1]) < k * 1.6 && (p[2] - k * 1.5).abs() < 0.35), "on the top of one: {p:?}");
    }
    let least = |p: [f32; 3]| blocks.iter().map(|(b, k)| (p[0] - b[0]).hypot(p[1] - b[1]) / k).fold(f32::MAX, f32::min);
    // The first eight hundred are by one, the others off all.
    let (near, off) = of("SM_F").split_at(of("SM_F").len() / 2);
    assert!(near.iter().take(300).all(|t| least(at(t)) < 1.42 + 1.2 / 0.6), "by one");
    assert!(off.iter().skip(100).all(|t| least(at(t)) > 1.0 + 1.0 / 1.6), "off all");
    let src = format!("{LAND}b = block('SM_B', 2, 2, 1)\np = world.place(a)\np.strew(a, n = 5, on = [b])\n");
    let (r, ..) = e.build("t.star", &src, &[]).unwrap();
    let why = e.level(None, &r).err().expect("nothing is there to lie on").to_string();
    assert!(why.contains("SM_B, which is not there yet") && why.contains("strew() it first"), "{why}");
}

#[test]
fn what_is_strewn_keeps_off_the_eye_and_out_of_its_sight_of_a_thing() {
    let e = Engine::default();
    let of = |more: &str| {
        let src = format!("{LAND}b, t = block('SM_B', 1.4, 1.4, 3), block('SM_T', 6, 6, 9)\np = world.place(a, eye = (0, -40), look = (0, 0), up = 1.6)\np.put(t, at = (0, 20))\np.strew(b, n = 900, keep = 1.6{more})\n");
        let (r, ..) = e.build("s.star", &src, &[]).unwrap();
        e.level(None, &r).map(|l| l.strewn[0].twins.iter().map(|t| [t.xf[0][3], t.xf[1][3]]).collect::<Vec<_>>()).map_err(|e| e.to_string())
    };
    // Between the eye and the thing, in a strip as wide as half of it.
    let before = |v: &[[f32; 2]]| v.iter().filter(|p| (-39. ..14.).contains(&p[1]) && p[0].abs() < 1.5 * (p[1] + 40.) / 60.).count();
    let (some, none) = (of("").unwrap(), of(", sight = t").unwrap());
    assert!(before(&some) > 5 && before(&none) == 0, "{} {}", before(&some), before(&none));
    assert!(none.iter().filter(|p| p[1] > 24. && p[0].abs() < 3.).count() > 0, "behind it they stand as before");
    assert!(some.iter().all(|p| p[0].hypot(p[1] + 40.) > 0.9), "none stands where the eye is");
    let why = of(", sight = b").unwrap_err();
    assert!(why.contains("was not put there") && why.contains("put() it first"), "{why}");
}

fn ask(room: &std::path::Path, s: &Service, src: &str, eye: Option<Value>) -> (Vec<u8>, Value) {
    std::fs::write(room.join("p.star"), src).unwrap();
    let mut a = json!({"op": "render", "root": room, "path": "p.star", "size": [96, 54], "samples": 8, "grade": {"local": 0}});
    if let Some(eye) = eye { a["camera"] = eye }
    let a = s.handle(&a);
    assert_eq!(a["ok"], true, "{a}");
    let mut r = png::Decoder::new(std::io::Cursor::new(std::fs::read(room.join(a["path"].as_str().unwrap())).unwrap())).read_info().unwrap();
    let mut b = vec![0; r.output_buffer_size().unwrap()];
    let i = r.next_frame(&mut b).unwrap();
    (b.chunks(i.color_type.samples()).flat_map(|c| [c[0], c[1], c[2]]).collect(), a)
}

#[test]
fn rain_makes_a_street_darker_and_what_stands_there_shows_in_it() {
    let (room, s) = (Room::new("rain"), Service::new(Default::default()));
    let of = |rain: &str| format!("tex.cover('Land', 'cobbles', size = 256)\nmaterial('Red', color = '#ff2010', glow = '#ff2010', power = 4)\n{LAND}b = block('SM_B', 6, 1, 6)\np = world.place(a, eye = (0, -9), look = (0, 0), up = 1.6)\np.put(b, at = (0, 4))\np.sky('overcast', air = 'clear')\n{rain}\n");
    let ((dry, _), (wet, _)) = (ask(&room, &s, &of(""), None), ask(&room, &s, &of("p.rain(1)"), None));
    // The ground before it, and off to the side.
    let part = |px: &[u8], x: std::ops::Range<usize>, k: usize| x.clone().flat_map(|x| (38..50).map(move |y| (x, y))).map(|(x, y)| px[(y * 96 + x) * 3 + k] as f32).sum::<f32>() / (x.len() * 12) as f32;
    let down = Some(json!({"from": [0, -9, 9], "to": [0, -5, 0]}));
    // Looked down on it mirrors little of the sky, and wet stone is dark.
    let (over, under) = (ask(&room, &s, &of(""), down.clone()).0, ask(&room, &s, &of("p.rain(.4)"), down).0);
    assert!(part(&under, 0..14, 1) < part(&over, 0..14, 1) * 0.97, "darker: {} {}", part(&under, 0..14, 1), part(&over, 0..14, 1));
    let red = |px: &[u8]| (part(px, 40..56, 0) + 1.) / (part(px, 40..56, 2) + 1.);
    assert!(red(&wet) > red(&dry) * 1.15, "the red wall is seen in it: {} {}", red(&wet), red(&dry));
}

#[test]
fn a_thing_the_ground_hides_is_said_and_how_high_sees_it() {
    let (room, s) = (Room::new("hidden"), Service::new(Default::default()));
    let of = |y: f64| format!("{LAND}h = Asset('SM_H')\nh.box((90, 90, 1), at = (0, 0, -.5), mat = 'Land')\nh.box((90, 4, 6), at = (0, 0, 3), mat = 'Land')\nh.done(collide = 'none')\nb = block('SM_B', 2, 2, 3)\np = world.place(h, eye = (0, -20), look = (0, 0), up = 1.6)\np.put(b, at = (0, {y}), z = 0)\np.sky('fair')\n");
    let (_, a) = ask(&room, &s, &of(20.), None);
    let notes = a["notes"].to_string();
    assert!(notes.contains("the ground hides SM_B") && notes.contains("up=") && notes.contains("p.star:"), "{a}");
    let (_, a) = ask(&room, &s, &of(-8.), None);
    assert!(!a["notes"].to_string().contains("hides"), "one that is seen is not spoken of: {a}");
}

#[test]
fn leaves_lie_on_the_ground_and_a_log_is_whole() {
    let litter = made("world.plant('litter', seed = 2)");
    let r = &litter.report;
    assert!(r.bbox_max[2] < 0.12 && r.bbox_min[2] > -0.05 && r.bbox_max[0] < 1., "{r:?}");
    let log = made("world.plant('log', height = .5, width = 6, seed = 2)");
    let r = &log.report;
    assert!((5.6..7.).contains(&(r.bbox_max[0] - r.bbox_min[0])) && r.bbox_min[2] > -0.4 && r.bbox_max[2] < 1.6, "{r:?}");
    assert!(log.glb == made("world.plant('log', height = .5, width = 6, seed = 2)").glb);
}
