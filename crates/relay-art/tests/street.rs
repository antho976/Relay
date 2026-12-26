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
    let why = e.level(None, &r).expect_err("nothing is there to lie on").to_string();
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

/// A wall in a street is dirty at its foot and under its sills, and clean where nothing made it so.
#[test]
fn a_house_shows_what_the_street_threw_at_it() {
    let r = relay_art::eval("t", "a = Asset('SM_A')\na.add(world.house('plaster', storeys=2, width=6, seed=4, lit=0))\na.done()\n").unwrap();
    let m = relay_art::build_asset(&r.assets[0]).mesh;
    let color = m.rgba8s("color").expect("what is baked into it");
    let (lo, hi) = m.bounds().unwrap();
    let green = |z: [f32; 2]| {
        let of: Vec<f32> = (0..m.corners()).filter_map(|c| { let p = m.positions[m.corner_verts[c] as usize]; (p[0] > lo[0] + 0.4 && p[0] < hi[0] - 0.4 && p[2] >= z[0] && p[2] < z[1] && m.rgba8s("color").is_some()).then(|| color[c][1] as f32 / 255.) }).collect();
        (of.iter().filter(|x| **x > 0.35).count() as f32 / of.len().max(1) as f32, of.len())
    };
    let (foot, over) = (green([0., 0.12]), green([1.4, 2.0]));
    assert!(foot.0 > 0.3 && foot.0 > over.0 * 2., "at the foot {foot:?}, between the windows {over:?}");
}

/// Setts have round heads: the light goes over one without a ridge from corner to corner.
#[test]
fn the_head_of_a_sett_has_no_ridge() {
    use relay_art::tex::noise::head;
    let at = |x: f32, y: f32| head([x, y], 1.22, 0., 3, 0);
    // Across the diagonal of a corner, where the nearer of two joints used to change at once.
    let h = 0.02;
    for i in 3..20 {
        let d = i as f32 / 50.;
        let (a, b, c) = (at(d + h, d - h), at(d, d), at(d - h, d + h));
        assert!((a + c - 2. * b).abs() < 0.05, "{d}: {a} {b} {c}");
    }
    assert!(at(0.61, 0.5) > 0.98 && at(0.003, 0.5) < 0.15);
}

/// A lamp by one word: it has glass, a light in it, and iron.
#[test]
fn a_street_lamp_is_there_by_one_word() {
    let b = made("world.prop('lamp')");
    let r = &b.report;
    assert!((2.8..5.5).contains(&r.bbox_max[2]), "{:?}", r.bbox_max);
    let of: Vec<&str> = b.finished.mats.iter().map(|m| m.as_ref()).collect();
    for m in ["Iron", "Glass", "Lamp"] { assert!(of.contains(&m), "{m} in {of:?}"); }
}

/// A street has things standing by its walls, whatever hangs over it.
#[test]
fn a_street_is_lived_in_also_where_signs_hang() {
    let src = "g = Asset('SM_G')\ng.box((160, 160, 1), at = (0, 0, -.5), mat = 'Land')\ng.done(collide = 'none')\ntex.cover('Land', 'cobbles')\nh = Asset('SM_H')\nh.add(world.house('plaster', storeys = 2, width = 6, seed = 4))\nh.done()\ns = Asset('SM_S')\ns.box((1.3, .07, .6), mat = 'Board')\ns.done()\np = world.place(g, eye = (1, -12), look = (0, 30, 2), up = 1.7)\np.row([h], [(0, -14), (0, 30)], wide = 9)\np.put(s, at = (-3.6, 1), z = 3.6)\np.put(s, at = (3.6, 6), z = 3.6)\n";
    let e = Engine::default();
    let (r, ..) = e.build("s.star", src, &[]).unwrap();
    let l = e.level(None, &r).unwrap();
    let n = l.placed.iter().filter(|p| p.mesh.contains("NearB") || p.mesh.contains("NearCr") || p.mesh.contains("NearGoods")).count();
    assert!(n >= 5, "{n}: {:?}", l.placed.iter().map(|p| &p.mesh).collect::<Vec<_>>());
}

/// A long street bends and has a gate at its end; `bend = 0` keeps it straight, and everything stands along the line that is walked.
#[test]
fn a_long_street_bends_to_a_gate() {
    let src = |bend: &str| format!("tex.cover('Land', 'cobbles')\nl = Asset('SM_L')\nl.add(world.terrain(260, 1, 'hills', plan = lambda u, v: 0), 'Land')\nl.done(tris = 20000)\nh = Asset('SM_H')\nh.add(world.house('brick', width = 6))\nh.done()\nm = Asset('SM_M')\nm.add(solid.box((.2, .2, 3)), 'Iron')\nm.done()\np = world.place(l, eye = (1, -12), look = (0, 40, 2))\np.row([h], [(0, -14), (0, 60)], wide = 9{bend})\np.row([m], [(0, -4), (0, 56)], wide = 5.6, every = 13)\n");
    let laid = |bend: &str| {
        let e = Engine::default();
        let (r, _, _) = e.build("p.star", &src(bend), &[]).unwrap_or_else(|e| panic!("{e}"));
        e.level(None, &r).unwrap()
    };
    let far = |bend: &str| laid(bend).placed.iter().filter(|p| p.mesh == "SM_M").map(|p| p.at[0].abs()).fold(0., f64::max);
    assert!(far(", bend = 0") < 3. && far("") > 7., "{} {}", far(", bend = 0"), far(""));
    let l = laid("");
    let gate = l.placed.iter().find(|p| p.mesh.starts_with("SM_NearTownGate")).expect("a gate at its end");
    assert!(gate.at[0].hypot(gate.at[1]) > 45., "{:?}", gate.at);
    // No lamp stands in a house, nor in the gate.
    for m in l.placed.iter().filter(|p| p.mesh == "SM_M") { assert!((m.at[0] - gate.at[0]).hypot(m.at[1] - gate.at[1]) > 3., "{:?}", m.at) }
}

#[test]
fn a_word_in_tubes_hangs_on_its_board() {
    let b = made("world.sign('HOTEL', width = 2, seed = 5)");
    let r = &b.report;
    assert!((1.8..2.3).contains(&(r.bbox_max[0] - r.bbox_min[0])), "{:?} {:?}", r.bbox_min, r.bbox_max);
    assert!(b.finished.mats.iter().any(|m| m == "Neon"), "{:?}", b.finished.mats);
    assert!(fault("a = Asset('SM_X')\na.add(world.sign('h#t'))\na.done()\n").contains("world.sign"), "a letter it has not is said");
}

/// A tube is thin: it is brighter than a painted letter of the same word is, and lights the street from both faces of its board, not from within it.
#[test]
fn the_tubes_of_a_sign_light_the_wall() {
    let b = made("world.sign('BAR', width = 1.3, seed = 3)");
    let glows = relay_art::gltf::glows(&b.glb);
    assert!(glows.iter().any(|g| g.0[0] > 40. && g.0[1] < 5.), "red where nothing is said: {glows:?}");
    let l = relay_art::place::out::lamps(&b.finished.mesh, &glows);
    assert!(l.len() == 2 && l.iter().all(|l| l.cd[0] > 2. && l.at[1].abs() > 0.15 && l.at[1].abs() < 0.4) && l[0].at[1] * l[1].at[1] < 0., "{l:?}");
}

#[test]
fn no_stone_of_its_walls_stands_in_a_lit_room() {
    use relay_art::world::{house::House, kit::kit};
    let mut rooms = 0;
    for (n, kind) in ["stone", "timber", "brick", "plaster"].into_iter().cycle().take(16).enumerate() {
        let h = House { kind: kind.into(), roof: "tiles".into(), front: if n % 3 == 0 { "gable" } else { "eaves" }.into(), size: [5.2 + 0.4 * (n % 5) as f64, 8., 2.8], storeys: 2, jetty: if kind == "timber" { 0.3 } else { 0. }, ridge: 3., lit: 1., shop: n % 2 == 0, age: 0.4, seed: n as u64 };
        let boxes = h.rooms();
        rooms += boxes.len();
        for (k, names, xf) in h.pieces().iter().filter(|p| p.0.what == "wall" && p.0.kind != "planks") {
            for part in 0..names.len() {
                let m = kit(k, part as u8, 0).unwrap();
                let at: Vec<[f64; 3]> = m.positions.iter().map(|p| { let q = xf.point(*p); q.map(f64::from) }).collect();
                for [lo, hi] in &boxes {
                    let n = at.iter().filter(|p| (0..3).all(|k| p[k] > lo[k] + 0.01 && p[k] < hi[k] - 0.01)).count();
                    assert!(n == 0, "{kind} {n}: {n} corners of a {} wall stand in the room {lo:?} {hi:?}", k.kind);
                }
            }
        }
    }
    assert!(rooms > 40, "{rooms}");
}
