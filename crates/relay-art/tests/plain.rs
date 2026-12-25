//! The plainest line of each garment on a plain body: what an agent writes first has to hold.

use relay_art::engine::Engine;
use relay_art::rig::Figure;
use relay_mesh::bvh::Bvh;
use relay_mesh::math::{len, sub, V3};
use std::sync::Arc;

fn made(text: &str) -> Arc<Figure> {
    let e = Engine::default();
    let r = e.recipe("t.star", &format!("f = Figure('SK_One')\n{text}")).unwrap_or_else(|e| panic!("{e}"));
    e.figures(None, &r, &[]).unwrap_or_else(|e| panic!("{e}")).into_iter().next().unwrap().figure
}

/// The faces of a material.
fn of(f: &Figure, mat: &str) -> Vec<[u32; 3]> {
    let mats = f.mesh.u32s("mat").unwrap();
    f.mesh.tris().enumerate().filter(|(t, _)| f.mats[mats[*t] as usize] == mat).map(|x| x.1).collect()
}

fn points(f: &Figure, tris: &[[u32; 3]]) -> Vec<V3> {
    let mut v: Vec<u32> = tris.iter().flatten().copied().collect();
    v.sort_unstable();
    v.dedup();
    v.into_iter().map(|v| f.mesh.positions[v as usize]).collect()
}

fn mean(p: impl Iterator<Item = f32>) -> f32 { let (s, n) = p.fold((0., 0.), |s, x| (s.0 + x, s.1 + 1.)); s / f32::max(n, 1.) }

#[test]
fn a_hand_beside_a_coat_is_whole() {
    let hands = |on: &str| {
        let f = made(&format!("f.human(tris=8000)\n{on}f.done()\nf.clip('Idle', loop=True).idle(2, stance='hips')"));
        let hand: Vec<bool> = f.joints.iter().map(|j| ["thumb_", "index_", "middle_", "ring_", "pinky_"].iter().any(|n| j.name.contains(n))).collect();
        let worn = f.mesh.u32s("worn").map_or_else(|| vec![0; f.mesh.faces()], <[u32]>::to_vec);
        f.mesh.tris().enumerate().filter(|(t, v)| worn[*t] == 0 && v.iter().any(|v| f.skin[*v as usize].iter().any(|x| hand[x.0 as usize] && x.1 > 0.5))).count()
    };
    let bare = hands("");
    assert!(bare > 300);
    assert_eq!(hands("f.add(cloth.wear('coat', on=f, tris=6000, plain=True), 'Coat')\n"), bare, "faces of the fingers are gone under a coat they hang beside");
}

#[test]
fn trousers_go_into_tall_boots_whichever_was_put_on_first() {
    let far = |text: &str| {
        let f = made(&format!("f.human(tris=6000)\n{text}\nf.done()"));
        let (cloth, boot) = (points(&f, &of(&f, "Denim")), points(&f, &of(&f, "Hide")));
        let top = boot.iter().map(|p| p[2]).fold(0f32, f32::max);
        // How far from the middle of its leg each stands a hand's width under the top of the shaft.
        let mid = |v: &[V3]| { let v: Vec<V3> = v.iter().filter(|p| p[0] > 0. && (p[2] - top + 0.09).abs() < 0.02).copied().collect(); let (x, y) = (mean(v.iter().map(|p| p[0])), mean(v.iter().map(|p| p[1]))); mean(v.iter().map(|p| (p[0] - x).hypot(p[1] - y))) };
        (mid(&cloth), mid(&boot))
    };
    for text in ["f.shoes('riding', 'Hide')\nf.add(cloth.wear('trousers', on=f, tris=6000, plain=True), 'Denim')", "f.add(cloth.wear('trousers', on=f, tris=6000, plain=True), 'Denim')\nf.shoes('riding', 'Hide')"] {
        let (cloth, boot) = far(text);
        assert!(cloth < boot, "the trousers stand {cloth} m out in a shaft of {boot} m: {text}");
    }
}

#[test]
fn what_is_laid_on_a_thick_suit_is_seen_on_it() {
    let f = made("f.human(tris=6000)\nf.wear('Suit', ['spine', 'pelvis', 'clavicle', 'upperarm', 'lowerarm'], out=.03)\nf.cord('Red', f.ring('upperarm_l:.6', both=True), wide=.02)\nf.done()");
    let (suit, red) = (of(&f, "Suit"), points(&f, &of(&f, "Red")));
    let tree = Bvh::new(suit.iter().map(|t| t.map(|v| f.mesh.positions[v as usize])).collect());
    // Out from the middle of its arm nothing of the suit is over the cord's back.
    for s in [-1f32, 1.] {
        let own: Vec<V3> = red.iter().filter(|p| p[0] * s > 0.).copied().collect();
        assert!(own.len() > 40);
        let mid: V3 = std::array::from_fn(|k| mean(own.iter().map(|p| p[k])));
        let most = own.iter().map(|p| len(sub(*p, mid))).fold(0f32, f32::max);
        let clear = own.iter().filter(|p| { let d = sub(**p, mid); let l = len(d); l > most * 0.8 && tree.ray(**p, d.map(|x| x / l), 0.05).is_none() }).count();
        assert!(clear * 2 > own.len() / 2, "of {} points {clear} are outside of the suit", own.len());
    }
}

/// The errors of its clothes in its clips, and how much of the cloth goes through itself at most, square centimetres.
fn faults(f: &Figure) -> (Vec<String>, Vec<f32>) {
    let worn = f.mesh.u32s("worn").unwrap();
    let outer: Vec<[u32; 3]> = f.mesh.tris().enumerate().filter(|(t, _)| worn[*t] == 2).map(|x| x.1).collect();
    let said = f.clips.iter().flat_map(|c| relay_art::rig::motion::measure(f, c).findings.into_iter().filter(|x| ["poke", "torn"].contains(&x.check) && matches!(x.severity, relay_art::check::Severity::Error)).map(|x| format!("{}: {}", c.name, x.message))).collect();
    (said, f.clips.iter().map(|c| (0..c.frames.len()).step_by(3).map(|i| relay_art::cloth::untangle::through(&f.posed(&c.frames[i], c.morphs.get(i).map_or(&[], |m| m)), &outer) * 1e4).fold(0f32, f32::max)).collect())
}

const CLIPS: &str = "f.clip('Walk', loop=True).walk(1.35)\ns = f.clip('Sit')\ns.go('sit', on=.45, hold=1)\ns.go('stand')\nf.clip('Run', loop=True).walk(3.6)";

#[test]
fn a_plain_dress_walks_runs_and_sits() {
    for fabric in ["cotton", "wool", "silk"] {
        let f = made(&format!("f.human(masc=0, tris=12000)\nf.add(cloth.wear('dress', on=f, fabric='{fabric}'), 'Linen', swing=True)\nf.done()\n{CLIPS}"));
        let (said, through) = faults(&f);
        assert!(said.is_empty(), "{fabric}: {said:#?}");
        // Of about a square metre and a half; as it stands up from under the thighs there is more.
        assert!(through[0] < 120. && through[2] < 250., "{fabric}: {through:?} cm2 of it goes through itself");
    }
}

#[test]
fn a_shirt_over_trousers_walks_runs_and_sits() {
    let f = made(&format!("f.human(tris=16000)\nf.add(cloth.wear('trousers', on=f), 'Trousers')\nf.add(cloth.wear('shirt', on=f), 'Shirt')\nf.done()\n{CLIPS}"));
    let (said, _) = faults(&f);
    assert!(said.is_empty(), "{said:#?}");
}

/// Where a garment gapes one sees the skin deep in it, and is told so; left out under it, there is none to see.
#[test]
fn skin_in_a_gap_of_the_clothes_is_told_of() {
    let gaping = |hide: &str| {
        let f = made(&format!("f.human(tris=12000)\nf.add(cloth.wear('trousers', on=f), 'Trousers'{hide})\nf.done()\nf.clip('Idle', loop=True).idle(1)"));
        // Low on the shin, where the leg of it stands well off: a patch of a hand's breadth goes away inward in the clip.
        let worn = f.mesh.u32s("worn").unwrap();
        let shin = relay_art::rig::globals(&f.joints, &f.rest())[f.joint("calf_l").unwrap()].t;
        let mut on: Vec<u32> = (0..f.mesh.faces()).filter(|t| worn[*t] > 0).flat_map(|t| f.mesh.face_verts(t).to_vec()).filter(|v| { let p = f.mesh.positions[*v as usize]; (p[0] - shin[0]).abs() < 0.05 && (p[2] - shin[2] + 0.13).abs() < 0.06 && p[1] < shin[1] }).collect();
        on.sort_unstable();
        on.dedup();
        assert!(on.len() > 20);
        let mut f = Figure::clone(&f);
        f.morphs.push(relay_art::rig::Morph { name: "gape".into(), moves: on.into_iter().map(|v| (v, [0., 0.12, 0.])).collect() });
        let n = f.morphs.len();
        for c in &mut f.clips { c.morphs = (0..c.frames.len()).map(|_| (0..n).map(|k| f32::from(k + 1 == n)).collect()).collect() }
        relay_art::rig::broken::all(&f).1.concat().into_iter().filter(|x| x.check == "shows").map(|x| x.message).collect::<Vec<_>>()
    };
    let said = gaping(", hide=False");
    assert!(said.iter().any(|m| m.starts_with("Skin shows through Trousers")), "{said:?}");
    assert!(gaping("").is_empty());
}
