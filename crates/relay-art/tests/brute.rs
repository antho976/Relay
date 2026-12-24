//! The bodies like a person's that no slider reaches: an ogre, a troll, an orc.

use relay_art::engine::Engine;
use relay_art::rig::{globals, Figure};
use relay_mesh::math::{len, sub, V3};
use std::sync::Arc;

fn made(text: &str) -> Arc<Figure> {
    let e = Engine::default();
    let r = e.recipe("t.star", text).unwrap_or_else(|e| panic!("{e}"));
    e.figures(None, &r, &[]).unwrap_or_else(|e| panic!("{e}")).remove(0).figure.clone()
}

fn of(f: &Figure, mat: &str) -> Vec<V3> {
    let m = f.mats.iter().position(|m| m == mat).unwrap_or_else(|| panic!("no {mat} among {:?}", f.mats)) as u32;
    f.mesh.tris().zip(f.mesh.u32s("mat").unwrap()).filter(|x| *x.1 == m).flat_map(|x| x.0).map(|v| f.mesh.positions[v as usize]).collect()
}

fn at(f: &Figure, n: &str) -> V3 { globals(&f.joints, &f.rest())[f.joint(n).unwrap()].t }

/// Shares of its own height: how wide a head is over the brow and at the jaw, how long the forearm is
/// beside the upper arm, and how far ahead of the chest the head hangs.
fn shape(kind: &str) -> [f32; 4] {
    let f = made(&format!("f = Figure('SK_A')\nf.human('{kind}', tris=14000)\n"));
    let tall = f.mesh.positions.iter().map(|p| p[2]).fold(0f32, f32::max);
    let want = relay_art::rig::human::build::HumanRecipe::of(kind).unwrap().height as f32;
    assert!((tall / want - 1.).abs() < 0.03, "{kind} is {tall} m tall, not {want}");
    assert!(f.mesh.positions.iter().map(|p| p[2]).fold(f32::MAX, f32::min).abs() < 0.01 * want, "{kind} does not stand on the floor");
    // Where the neck's two rims miss each other, triangles span the throat.
    let far = [of(&f, "Skin"), of(&f, "Head")].iter().flat_map(|p| p.chunks(3).flat_map(|t| (0..3).map(|k| len(sub(t[k], t[(k + 1) % 3]))).collect::<Vec<_>>()).collect::<Vec<_>>()).fold(0f32, f32::max);
    assert!(far < 0.05 * tall, "{kind}: a spur {far} m long");
    let eye = of(&f, "Eye").iter().fold([0f32; 3], |a, p| [a[0].max(p[0]), a[1].min(p[1]), a[2].max(p[2])]);
    let head = of(&f, "Head");
    let wide = |lo: f32, hi: f32, ahead: f32| head.iter().filter(|p| p[2] > lo && p[2] < hi && p[1] < ahead).map(|p| p[0]).fold(0f32, f32::max);
    let chin = head.iter().filter(|p| p[1] < eye[1] + 0.02 * want).map(|p| p[2]).fold(f32::MAX, f32::min);
    let down = eye[2] - chin;
    let long = |a: &str, b: &str| len(sub(at(&f, a), at(&f, b)));
    // At the temple: before the ears, which on a troll stand wider than its skull.
    [wide(eye[2] + 0.35 * down, tall, eye[1] + 0.5 * down) / tall, wide(chin + 0.10 * down, chin + 0.45 * down, eye[1] + 0.75 * down) / tall, long("lowerarm_l", "hand_l") / long("upperarm_l", "lowerarm_l"), (at(&f, "spine_03")[1] - at(&f, "head")[1]) / tall]
}

/// A small skull over a jaw that is wider, forearms longer than a man's, a head that hangs ahead.
#[test]
fn it_is_no_man_painted_green() {
    let man = shape("human");
    for kind in ["ogre", "troll", "orc"] {
        let own = shape(kind);
        assert!(own[1] / own[0] > 1.12 * man[1] / man[0], "{kind}: the jaw beside the skull {own:?}, a man's {man:?}");
        assert!(own[2] > 1.04 * man[2], "{kind}: the forearm {own:?}, a man's {man:?}");
        assert!(own[3] > man[3] + 0.01, "{kind}: the head hangs ahead {own:?}, a man's {man:?}");
    }
}

/// Its tusks come out of the gum behind the lower lip, go with the jaw, and stand before the upper lip.
#[test]
fn tusks_grow_from_the_gum() {
    let f = made("f = Figure('SK_A')\nf.human('ogre', tris=16000)\nf.face('jaw_open')\n");
    let r = relay_art::rig::human::build::HumanRecipe::of("ogre").unwrap();
    let face = relay_art::rig::human::face(&r).unwrap();
    let tusk = of(&f, "Tusk");
    let (root, tip) = tusk.iter().fold((tusk[0], tusk[0]), |(a, b), p| (if p[2] < a[2] { *p } else { a }, if p[2] > b[2] { *p } else { b }));
    let line = face.mouth[1][2];
    assert!(root[2] < line - 0.5 * face.cm && tip[2] > line + 1.2 * face.cm, "from {root:?} to {tip:?} past the lips at {line}");
    assert!(root[1] > tip[1] + 0.5 * face.cm, "its root is behind its tip: {root:?} {tip:?}");
    assert!(root[0].abs() < face.mouth[0][0], "within the corners of the mouth");
    let m = f.mats.iter().position(|m| m == "Tusk").unwrap() as u32;
    let own: std::collections::HashSet<u32> = f.mesh.tris().zip(f.mesh.u32s("mat").unwrap()).filter(|x| *x.1 == m).flat_map(|x| x.0).collect();
    assert!(own.iter().all(|v| f.morphs[0].moves.iter().any(|(w, d)| w == v && d[2] < 0.)), "a tusk stays as the jaw opens");
}

/// Painted with nothing said each has a hide of its own colour, and stands, walks and strikes without a finding.
#[test]
fn they_move_and_are_painted() {
    for kind in ["ogre", "troll", "orc"] {
        let f = made(&format!("f = Figure('SK_A')\nf.human('{kind}', tris=9000)\nf.clip('Idle').idle()\nf.clip('Walk', loop=True).walk(1.4)\nf.texture(tex.body(f), size=128)\n"));
        assert!(f.maps.is_some(), "{kind} is not painted");
        let bad: Vec<String> = relay_art::rig::check::check(&f).into_iter().filter(|x| x.severity == relay_art::check::Severity::Error).map(|x| x.message).collect();
        assert!(bad.is_empty(), "{kind}: {bad:?}");
    }
}
