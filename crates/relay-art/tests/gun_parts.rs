//! Guns in parts: any body, barrel, magazine, stock and grip of any kind go together, each is made alone as it is on a
//! whole one, and what moves and what a hand holds are where they were.

use relay_art::engine::Engine;
use relay_art::forge::gun::KINDS;
use relay_art::forge::gun_mix::{JOINTS, SLOTS};
use relay_art::rig::{globals, Figure};
use relay_mesh::math::{len, sub, V3};
use relay_mesh::Mesh;
use rayon::prelude::*;
use std::collections::HashMap;
use std::sync::Arc;

fn shape(says: &str) -> Mesh {
    let src = format!("a = Asset('SM_X')\na.add(forge.gun({says}))\na.done(ao=0, collide='none')\n");
    Engine::default().build("t.star", &src, &[]).unwrap_or_else(|e| panic!("{says}: {e}")).1[0].built.finished.mesh.clone()
}

fn moves(says: &str) -> Arc<Figure> {
    let e = Engine::default();
    let mut r = e.recipe("t.star", &format!("f = Figure('SK_X')\nf.gun({says})\n")).unwrap_or_else(|e| panic!("{says}: {e}"));
    Arc::make_mut(&mut r).figures[0].texture = None;
    e.figures(None, &r, &[]).unwrap_or_else(|e| panic!("{says}: {e}")).into_iter().next().unwrap().figure
}

fn fault(text: &str) -> String { Engine::default().recipe("t.star", text).err().unwrap_or_else(|| panic!("{text} should fail")).to_string() }
fn open(m: &Mesh) -> u64 { m.weld(1e-6).report().open_edges as u64 }
fn at(f: &Figure, n: &str) -> V3 { globals(&f.joints, &f.rest())[f.joints.iter().position(|j| j.name == n).unwrap_or_else(|| panic!("no {n}"))].t }

/// How far over its line a barrel may come: what one aims with is above that, a scope that reaches out over it too.
const HIGH: f32 = 0.02365;

/// Of which kind each part is: every kind of every part once, no two beside each other the same.
fn mixes() -> Vec<[&'static str; 5]> { (0..8).map(|i| std::array::from_fn(|s| KINDS[(i + s * 3) % 8])).collect() }
fn says([body, barrel, magazine, stock, grip]: [&str; 5]) -> String { format!("'{body}', parts={{'barrel': '{barrel}', 'magazine': '{magazine}', 'stock': '{stock}', 'grip': '{grip}'}}") }

#[test]
fn every_part_keeps_to_its_side_of_its_joint() {
    // Metres past its face a tenon goes, and how far that is from the middle of the face.
    let far = [[0., 0.], [0.0093, 0.0112], [0.0112, 0.034], [0.0076, 0.0125], [0.0061, 0.0170]];
    let wrong: Vec<String> = KINDS.par_iter().flat_map_iter(|k| {
        SLOTS.iter().enumerate().filter_map(move |(i, part)| {
            let m = shape(&format!("'{k}', part='{part}'"));
            if open(&m) > 0 { return Some(format!("{k} {part} is open somewhere")) }
            let over = m.weld(1e-6).report().flipped_edges;
            if over > 0 { return Some(format!("{k} {part}: {over} edges have faces turned over against each other")) }
            if !(100..16_000).contains(&m.faces()) { return Some(format!("{k} {part}: {} triangles", m.faces())) }
            if i == 0 { return None }
            // Past its face: a barrel's is behind it, a stock's ahead of it, a magazine's and a grip's over it.
            let past = |p: &V3| match *part { "barrel" => p[1], "stock" => -p[1], _ => p[2] };
            let off = |p: &V3| if matches!(*part, "barrel" | "stock") { p[0].hypot(p[2]) } else { p[0].hypot(p[1]) };
            let over: Vec<&V3> = m.positions.iter().filter(|p| past(p) > 2e-5 && (past(p) > far[i][0] || off(p) > far[i][1])).collect();
            if *part == "barrel" { let top = m.positions.iter().map(|p| p[2]).fold(f32::MIN, f32::max); if top > HIGH { return Some(format!("{k} barrel comes {top} over its line")) } }
            let near = m.positions.iter().map(past).fold(f32::MIN, f32::max);
            (!over.is_empty() || near < 0.001).then(|| format!("{k} {part}: {} points past its face, such as {:?}; it comes to {near}", over.len(), over.first()))
        })
    }).collect();
    assert!(wrong.is_empty(), "{}", wrong.join("\n"));
}

#[test]
fn a_body_has_room_and_a_face_for_each() {
    for k in KINDS {
        let (m, f) = (shape(&format!("'{k}', part='body'")), moves(&format!("'{k}', part='body'")));
        assert!(len(at(&f, "joint_grip")) < 1e-6, "{k}: a body stands on its grip's joint");
        let j = |n: &str| at(&f, n);
        let (barrel, back, low, grip) = (j("joint_barrel"), j("joint_stock"), j("joint_magazine"), j("joint_grip"));
        let count = |on: &dyn Fn(&V3) -> bool| m.positions.iter().filter(|p| on(p)).count();
        // Nothing of it is where a part will be, and something of it is on each face.
        assert_eq!(count(&|p| p[1] < barrel[1] - 2e-5 && p[2] < barrel[2] + HIGH), 0, "{k}: past its barrel's face");
        assert_eq!(count(&|p| p[1] > back[1] + 2e-5 && p[2] < back[2] + 0.0165), 0, "{k}: past its stock's face");
        assert_eq!(count(&|p| p[2] < low[2] - 2e-5 && (p[1] - low[1]).abs() < 0.034), 0, "{k}: under its magazine's");
        assert_eq!(count(&|p| p[2] < grip[2] - 2e-5 && (p[1] - grip[1]).abs() < 0.0203), 0, "{k}: under its grip's");
        assert!(count(&|p| (p[1] - barrel[1]).abs() < 2e-5) > 8 && count(&|p| (p[1] - back[1]).abs() < 2e-5) > 8 && count(&|p| (p[2] - low[2]).abs() < 2e-5) > 8 && count(&|p| (p[2] - grip[2]).abs() < 2e-5) > 8, "{k}: a face is missing");
    }
}

/// Points by the tenth of a millimetre they are in.
fn cells(m: &Mesh, by: V3) -> HashMap<[i32; 3], u32> {
    let mut out = HashMap::new();
    for p in m.positions.iter() { *out.entry(std::array::from_fn(|k| ((p[k] + by[k]) * 1e4).round() as i32)).or_default() += 1; }
    out
}

#[test]
fn a_mixed_gun_is_its_parts_on_their_joints() {
    let wrong: Vec<String> = mixes().par_iter().flat_map_iter(|mix| {
        let whole = shape(&says(*mix));
        let body = moves(&format!("'{}', part='body'", mix[0]));
        let grip = moves(&format!("'{}', part='grip'", mix[4]));
        // The whole stands where the hand is on its grip.
        let hold = at(&grip, "grip_main");
        let mut out = Vec::new();
        if open(&whole) > 0 { out.push(format!("{mix:?} is open somewhere")) }
        if whole.faces() > 25_000 { out.push(format!("{mix:?}: {} triangles", whole.faces())) }
        let all = cells(&whole, [0.; 3]);
        let near = |c: &[i32; 3]| (-1..=1).any(|x| (-1..=1).any(|y| (-1..=1).any(|z| all.contains_key(&[c[0] + x, c[1] + y, c[2] + z]))));
        let mut faces = 0;
        for (i, part) in SLOTS.iter().enumerate() {
            let m = shape(&format!("'{}', part='{part}'", mix[i]));
            faces += m.faces();
            let to = if i == 0 { [0.; 3] } else { at(&body, JOINTS[i]) };
            let lost = cells(&m, sub(to, hold)).keys().filter(|c| !near(c)).count();
            if lost > 0 { out.push(format!("{mix:?}: {lost} points of its {part} are not where the joint puts them")) }
        }
        if faces != whole.faces() { out.push(format!("{mix:?}: {} triangles, its parts {faces}", whole.faces())) }
        out
    }).collect();
    assert!(wrong.is_empty(), "{}", wrong.join("\n"));
}

#[test]
fn what_moves_on_one_moves_on_a_mixed_one() {
    for mix in mixes() {
        let f = moves(&says(mix));
        let joint = |n: &str| f.joints.iter().position(|j| j.name == n).unwrap_or_else(|| panic!("{mix:?} has no {n}"));
        for n in ["gun", "grip_main", "grip_off", "finger", "muzzle", "eject", "aim", "magazine", "trigger"].iter().chain(&JOINTS[1..]) { joint(n); }
        assert_eq!(f.clips.iter().map(|c| c.name.as_str()).collect::<Vec<_>>(), ["Fire", "Reload", "Inspect"], "{mix:?}");
        let far = |clip: usize, n: &str| { let c = &f.clips[clip]; let j = joint(n); let rest = globals(&f.joints, &c.frames[0])[j]; c.frames.iter().map(|x| { let g = globals(&f.joints, x)[j]; len(sub(g.t, rest.t)) + (1. - (0..4).map(|k| g.r[k] * rest.r[k]).sum::<f32>().abs()) }).fold(0f32, f32::max) };
        let own: &[&str] = match mix[0] { "pistol" => &["slide", "hammer"], "revolver" => &["hammer"], "shotgun" => &["lever"], "flintlock" => &["hammer", "frizzen"], "scifi" => &["bolt", "vent"], _ => &["bolt"] };
        for n in own.iter().chain(&["trigger", "magazine"]) {
            assert!((0..3).any(|c| far(c, n) > 0.002), "{mix:?}: {n} never moves");
            assert!(f.skin.iter().any(|h| h[0].0 == joint(n) as u16 && h[0].1 > 0.99), "{mix:?}: nothing hangs on {n}");
        }
        assert!(far(1, "magazine") > 0.2 && far(0, "gun") < 1e-5 && far(1, "gun") < 1e-5, "{mix:?}");
        if mix[2] == "revolver" { assert!(far(0, "cylinder") > 0.1, "{mix:?}: its cylinder does not turn on") }
        // It comes out straight down, clear of the lip before it goes aside.
        let c = &f.clips[1];
        let m = joint("magazine");
        let from = globals(&f.joints, &c.frames[0])[m].t;
        for x in &c.frames { let d = sub(globals(&f.joints, x)[m].t, from); assert!(d[2] < -0.012 || d[0].hypot(d[1]) < 0.003, "{mix:?}: the magazine goes aside in its lip: {d:?}") }
    }
}

#[test]
fn a_part_alone_moves_as_long_as_the_body_it_goes_on() {
    let (b, m) = (moves("'sniper', part='body'"), moves("'revolver', part='magazine'"));
    let long = |f: &Figure, n: &str| f.clips.iter().find(|c| c.name == n).map(|c| c.frames.len());
    assert!(long(&b, "Reload").is_some() && long(&b, "Reload") == long(&m, "Reload"), "{:?} {:?}", long(&b, "Reload"), long(&m, "Reload"));
    assert!(m.clips.iter().any(|c| c.name == "Fire") && moves("'sniper', part='stock'").clips.is_empty());
}

#[test]
fn a_hand_has_a_mixed_one() {
    let wrong: Vec<String> = mixes().par_iter().filter_map(|mix| {
        let src = format!("g = forge.gun({}, fit=[])\nf = Figure('SK_X')\nf.human(tris=12000)\nf.socket('grip_x', 'hand_r')\nf.add(g, at='grip_x')\nf.grip('hand_r', g)\nf.grip('hand_l', g)\nf.done()\n", says(*mix));
        let f = Engine::default().recipe("t.star", &src).and_then(|r| Engine::default().figures(None, &r, &[])).unwrap_or_else(|e| panic!("{mix:?}: {e}")).into_iter().next().unwrap().figure;
        let index = f.holds[0].on.as_ref().unwrap().grip.off[1].unwrap();
        (index[0].max(index[1]) > 0.004).then(|| format!("{mix:?}: the finger is {index:?} m off the trigger"))
    }).collect();
    assert!(wrong.is_empty(), "{}", wrong.join("\n"));
}

#[test]
fn words_for_parts_are_told() {
    for (says, tells) in [
        ("forge.gun('rifle', part='zzz')", vec!["body, barrel, magazine, stock, grip", "zzz"]),
        ("forge.gun('rifle', parts={'zzz': 'smg'})", vec!["barrel, magazine, stock, grip", "zzz"]),
        ("forge.gun('rifle', parts={'barrel': 'zzz'})", vec!["pistol, revolver, rifle, shotgun, smg, sniper, flintlock, scifi", "zzz"]),
        ("forge.gun('rifle', parts={'body': 'smg'})", vec!["the body is of the gun's own kind"]),
        ("forge.gun('rifle', parts={}, part='barrel')", vec!["not both"]),
        ("forge.gun('rifle', parts='smg')", vec!["{\"barrel\": \"sniper\""]),
        ("forge.gun('rifle', parts={'barrel': 'pistol'}, barrel='octagon')", vec!["pistol's barrel takes plain, ribbed"]),
        ("forge.gun('rifle', part='stock', fit='scope')", vec!["rifle's stock"]),
        ("forge.gun('flintlock', parts={'barrel': 'rifle'}, fit='scope')", vec!["flintlock with these parts takes"]),
    ] { let e = fault(says); assert!(tells.iter().all(|t| e.contains(t)), "{says}: {e}") }
}

#[test]
fn a_part_is_the_same_each_time_and_painted() {
    let one = || { let e = Engine::default(); let r = e.recipe("t.star", "f = Figure('SK_X')\nf.gun('revolver', part='magazine', size=256, still='SM_X')\n").unwrap_or_else(|e| panic!("{e}")); let f = e.figures(None, &r, &[]).unwrap_or_else(|e| panic!("{e}")).into_iter().next().unwrap(); assert!(f.figure.maps.is_some()); relay_art::rig::glb::write(&f.figure) };
    assert!(one() == one());
}
