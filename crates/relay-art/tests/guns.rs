//! Guns: each kind whole, shut and light enough, the same every time; its words, its parts that move, and what goes on it.

use relay_art::engine::{Engine, Made};
use relay_art::forge::gun::{BARRELS, DETAILS, FINISHES, FITS, GRIPS, KINDS, LENGTHS, STOCKS};
use relay_art::rig::{globals, Figure};
use relay_mesh::math::{len, sub};
use relay_mesh::Mesh;
use std::sync::Arc;

/// Its shape alone: a kit, with no pictures.
fn shape(says: &str) -> Mesh {
    let src = format!("a = Asset('SM_X')\na.add(forge.gun({says}))\na.done(ao=0, collide='none')\n");
    Engine::default().build("t.star", &src, &[]).unwrap_or_else(|e| panic!("{says}: {e}")).1[0].built.finished.mesh.clone()
}

/// One that moves, with no pictures: nothing here asks how it is painted.
fn moves(says: &str) -> Arc<Figure> { made(says).figure }

fn made(says: &str) -> Made {
    let e = Engine::default();
    let mut r = e.recipe("t.star", &format!("f = Figure('SK_X')\nf.gun({says})\n")).unwrap_or_else(|e| panic!("{says}: {e}"));
    Arc::make_mut(&mut r).figures[0].texture = None;
    e.figures(None, &r, &[]).unwrap_or_else(|e| panic!("{says}: {e}")).into_iter().next().unwrap()
}

fn fault(text: &str) -> String { Engine::default().recipe("t.star", text).err().unwrap_or_else(|| panic!("{text} should fail")).to_string() }

/// Sides with nothing on them: each solid of a gun is shut.
fn open(m: &Mesh) -> u64 { m.weld(1e-6).report().open_edges as u64 }

#[test]
fn every_kind_is_whole_light_and_the_same_each_time() {
    for k in KINDS {
        let src = format!("a = Asset('SM_X')\ng = forge.gun('{k}')\na.add(g)\na.done(ao=0)\n");
        let one = || Engine::default().build("t.star", &src, &[]).unwrap_or_else(|e| panic!("{k}: {e}")).1;
        let (a, b) = (one(), one());
        assert!(a[0].built.glb == b[0].built.glb, "{k}: the same bytes each time");
        let m = &a[0].built.finished.mesh;
        assert!((4_000..25_000).contains(&m.faces()), "{k} has {} triangles", m.faces());
        assert_eq!(open(m), 0, "{k} is open somewhere");
        // Muzzle to -Y, the hand's place at the origin, as long as such a thing is.
        let (lo, hi) = m.bounds().unwrap();
        let long = hi[1] - lo[1];
        let of = match *k { "pistol" | "revolver" => 0.15..0.32, "flintlock" => 0.25..0.5, "sniper" => 0.9..1.3, _ => 0.45..1.25 };
        assert!(of.contains(&long) && lo[1] < -0.09 && lo[2] < 0. && hi[2] > 0.03 && hi[0] - lo[0] < 0.4, "{k}: {lo:?} to {hi:?}");
    }
}

#[test]
fn a_word_makes_another_gun() {
    let size = |says: &str| shape(says).faces();
    let long = |k: &str, s: &str| { let (lo, hi) = shape(&format!("'{k}', length='{s}'")).bounds().unwrap(); hi[1] - lo[1] };
    for k in KINDS { assert!(long(k, "long") > long(k, "short") + 0.03, "{k}") }
    let (low, game, high) = (size("'pistol', detail='low'"), size("'pistol'"), size("'pistol', detail='high'"));
    assert!(low < game && game * 2 < high, "{low} {game} {high}");
}

#[test]
fn all_that_can_be_said_is_shut() {
    for s in STOCKS { for k in ["rifle", "scifi"] { let m = shape(&format!("'{k}', stock='{s}'")); assert_eq!(open(&m), 0, "{k} {s}") } }
    for b in BARRELS { let m = shape(&format!("'rifle', barrel='{b}', grip='rubber'")); assert_eq!(open(&m), 0, "{b}"); assert!(m.faces() < 25_000, "{b}: {}", m.faces()) }
    for g in GRIPS { for k in ["pistol", "shotgun"] { let m = shape(&format!("'{k}', grip='{g}'")); assert_eq!(open(&m), 0, "{k} {g}") } }
}

#[test]
fn what_goes_on_each_goes_on_it() {
    for k in KINDS {
        let bare = shape(&format!("'{k}', fit=[]"));
        for f in relay_art::forge::gun::fits(k) {
            let m = shape(&format!("'{k}', fit='{f}'"));
            assert_eq!(open(&m), 0, "{k} with {f}");
            assert!(m.faces() < 25_000, "{k} with {f}: {}", m.faces());
            assert!(m.faces() != bare.faces() || m.bounds() != bare.bounds(), "{f} is not on the {k}");
        }
    }
}

#[test]
fn a_word_it_does_not_know_is_told() {
    for (name, all) in [("kind", KINDS), ("length", LENGTHS), ("barrel", BARRELS), ("stock", STOCKS), ("grip", GRIPS), ("finish", FINISHES), ("detail", DETAILS), ("fit", FITS)] {
        let e = fault(&format!("forge.gun({name}='zzz')"));
        assert!(all.iter().all(|w| e.contains(w)) && e.contains("zzz") && e.contains("t.star:1"), "{name}: {e}");
    }
    for (says, tells) in [
        ("forge.gun('pistl')", "did you mean \"pistol\""), ("forge.gun('pistol', stock='wire')", "a pistol takes none"), ("forge.gun('revolver', fit='silencer')", "a revolver takes scope, reddot"),
        ("forge.gun('flintlock', fit=['torch'])", "nothing goes on a flintlock"), ("forge.gun('rifle', fit=['scope', 'reddot'])", "one of them"), ("forge.gun('rifle', wear='rusty')", "new, used, worn, old"),
        ("forge.gun('rifle', wear=3)", "from 0 to 1"), ("forge.gun(colour='red')", "no option"), ("forge.paint(forge.sword())", "paint() is for a gun"),
        ("f = Figure('SK_X')\nf.gun('rifle', clips=['fir'])", "fire, reload, inspect"), ("f = Figure('SK_X')\nf.gun(forge.gun('rifle'), finish='tan')", "made already"),
        ("f = Figure('SK_X')\nf.human()\nf.gun('rifle')", "hand_r"),
    ] { let e = fault(says); assert!(e.contains(tells), "{says}: {e}") }
}

#[test]
fn its_parts_move_on_their_own_bones() {
    let want: &[(&str, &[&str])] = &[
        ("pistol", &["slide", "barrel", "trigger", "hammer", "magazine"]), ("revolver", &["crane", "cylinder", "shells", "ejector", "trigger", "hammer"]), ("rifle", &["bolt", "trigger", "magazine"]), ("shotgun", &["barrel", "shells", "lever", "trigger"]),
        ("smg", &["bolt", "trigger", "magazine"]), ("sniper", &["bolt", "trigger", "magazine"]), ("flintlock", &["hammer", "frizzen", "rod", "trigger"]), ("scifi", &["bolt", "vent", "trigger", "magazine"]),
    ];
    for (k, parts) in want {
        let f = moves(&format!("'{k}'"));
        let at = |n: &str| f.joints.iter().position(|j| j.name == n).unwrap_or_else(|| panic!("{k} has no {n}"));
        for n in ["gun", "grip_main", "grip_off", "finger", "muzzle", "eject"] { at(n); }
        assert_eq!(f.clips.iter().map(|c| c.name.as_str()).collect::<Vec<_>>(), ["Fire", "Reload", "Inspect"], "{k}");
        // Each has skin of its own.
        for n in *parts { let j = at(n) as u16; assert!(f.skin.iter().any(|h| h[0].0 == j && h[0].1 > 0.99), "{k}: nothing hangs on {n}") }
        let far = |clip: usize, n: &str| { let c = &f.clips[clip]; let rest = globals(&f.joints, &c.frames[0])[at(n)]; c.frames.iter().map(|x| { let g = globals(&f.joints, x)[at(n)]; len(sub(g.t, rest.t)) + (1. - (0..4).map(|k| g.r[k] * rest.r[k]).sum::<f32>().abs()) }).fold(0f32, f32::max) };
        // In one clip or another every part goes somewhere, and the gun itself stays put but to be looked at.
        for n in *parts { assert!((0..3).any(|c| far(c, n) > 0.002), "{k}: {n} never moves") }
        assert!(far(0, "gun") < 1e-5 && far(1, "gun") < 1e-5 && far(2, "gun") > 0.05, "{k}: the gun itself");
        assert!(far(0, "trigger") > 0.002, "{k}: nobody pulls the trigger");
        // Where a clip ends it could begin again, save what turns on by a chamber.
        for c in &f.clips { let (a, b) = (globals(&f.joints, &c.frames[0]), globals(&f.joints, c.frames.last().unwrap())); for n in parts.iter().filter(|n| !matches!(**n, "cylinder" | "shells")) { assert!(len(sub(a[at(n)].t, b[at(n)].t)) < 1e-4, "{k} {}: {n} does not come home", c.name) } }
    }
}

#[test]
fn it_is_light_from_afar_and_simple_to_bump_into() {
    let src = "f = Figure('SK_X')\nf.gun('smg', still='SM_X', size=256)\n";
    let e = Engine::default();
    let b = e.build("t.star", src, &[]).unwrap_or_else(|e| panic!("{e}")).1;
    let one = &b[0].built;
    assert!(one.finished.collision.len() >= 2 && one.finished.collision.iter().map(Mesh::faces).sum::<usize>() <= 80, "{} pieces", one.finished.collision.len());
    let n = one.finished.mesh.faces();
    assert!(one.lods.len() == 2 && one.lods[0].0 < n * 6 / 10 && one.lods[1].0 < n * 3 / 10, "{n}: {:?}", one.lods.iter().map(|l| l.0).collect::<Vec<_>>());
    let m = made("'smg'");
    assert!(m.lods.len() == 2 && m.lods[1].mesh.faces() * 3 < m.figure.mesh.faces(), "{} {:?}", m.figure.mesh.faces(), m.lods.iter().map(|l| l.mesh.faces()).collect::<Vec<_>>());
}

#[test]
fn a_whole_one_takes_a_few_lines() {
    let src = "f = Figure('SK_Rifle')\nf.gun('rifle', stock='skeleton', finish='tan', fit=['reddot', 'foregrip'], wear='worn', size=256, still='SM_Rifle')\n";
    let e = Engine::default();
    let r = e.recipe("t.star", src).unwrap_or_else(|e| panic!("{e}"));
    let f = e.figures(None, &r, &[]).unwrap_or_else(|e| panic!("{e}")).into_iter().next().unwrap().figure;
    // Its paint is one material; its glass and its lit dot stay their own.
    assert!(f.maps.is_some() && f.mats.iter().any(|m| m == "Glass") && f.mats.iter().any(|m| m == "Dot") && f.mats.len() <= 4, "{:?}", f.mats);
    // The other hand is at the grip that was put on, and the sight has a place to look from.
    let at = |n: &str| globals(&f.joints, &f.clips[0].frames[0])[f.joints.iter().position(|j| j.name == n).unwrap_or_else(|| panic!("no {n}"))].t;
    assert!(at("grip_off")[1] < at("grip_main")[1] - 0.15 && at("aim")[2] > at("grip_main")[2] + 0.05, "{:?} {:?} {:?}", at("grip_off"), at("grip_main"), at("aim"));
    let kit = "g = forge.gun('pistol', grip='rubber')\na = Asset('SM_P')\na.add(g)\na.texture(forge.paint(g), size=256)\na.done()\n";
    assert!(e.build("t.star", kit, &[]).unwrap_or_else(|e| panic!("{e}")).1[0].built.finished.maps.is_some());
}

#[test]
fn it_is_painted_the_same_each_time_and_by_its_words() {
    let one = |says: &str| { let e = Engine::default(); let r = e.recipe("t.star", &format!("f = Figure('SK_X')\nf.gun('pistol', size=256, {says})\n")).unwrap_or_else(|e| panic!("{e}")); let f = e.figures(None, &r, &[]).unwrap_or_else(|e| panic!("{e}")).into_iter().next().unwrap(); relay_art::rig::glb::write(&f.figure) };
    let (a, b) = (one("seed=1"), one("seed=1"));
    assert!(a == b, "the same bytes each time");
    assert!(a != one("seed=2") && a != one("finish='gold'") && a != one("wear='old'"));
}

#[test]
fn a_hand_has_its_trigger_and_points_it_ahead() {
    for k in KINDS {
        for (one, other) in [("hand_r", "hand_l"), ("hand_l", "hand_r")] {
            let src = format!("g = forge.gun('{k}')\nf = Figure('SK_X')\nf.human(tris=12000)\nf.socket('grip_x', '{one}')\nf.add(g, at='grip_x')\nf.grip('{one}', g)\nf.grip('{other}', g)\nf.done()\n");
            let f = Engine::default().recipe("t.star", &src).and_then(|r| Engine::default().figures(None, &r, &[])).unwrap_or_else(|e| panic!("{k}: {e}")).into_iter().next().unwrap().figure;
            assert_eq!(f.holds.len(), 2, "{k} {one}");
            let index = f.holds[0].on.as_ref().unwrap().grip.off[1].unwrap();
            assert!(index[0].max(index[1]) < 0.003, "{k} {one}: the finger is {index:?} m off the trigger");
            // Every other finger is on what it holds, none closed beside it. But the last two on a stock's wrist, which slants
            // away from them, a little one at the thin end of a handle, and those of a hand round the first may stand off it.
            let (short, two) = (matches!(*k, "pistol" | "revolver"), f.holds.len() - (*k == "flintlock") as usize);
            for (n, h) in f.holds.iter().enumerate().take(two) {
                for (i, off) in h.on.as_ref().unwrap().grip.off.iter().enumerate().skip(if n == 0 { 2 } else { 1 }) {
                    let least = match (n, i, *k) { (0, 4, "shotgun") => 0.024, (0, 3, "shotgun") => 0.008, (0, 4, _) => 0.004, (1, ..) if short => 0.026, _ => 0.002 };
                    assert!(off.is_none_or(|o| o[0] < least && o[1] < 0.004), "{k} {one}: finger {i} of hand {n} is {off:?} m off what it holds");
                }
            }
            // The first hand's lower fingers go round, and do not only lie against the guard straight out.
            let d = f.holds[0].digits;
            for (i, f) in d.iter().enumerate().skip(2) { assert!(f[0] + f[2] > 100., "{k} {one}: finger {i} is only {f:?} bent") }
            // Ahead of the hand and a little across its palm, which is round the back of the handle; never away from it, but
            // on a straight stock, that a hand is laid over from above.
            let at = |n: &str| f.joints.iter().position(|j| j.name == n).unwrap();
            let hand = relay_art::rig::hand::Hand::of(&f, one, &[]).unwrap();
            // Both told from the hand's own bone, since the arm goes where the other hand can reach.
            let (rest, now) = (globals(&f.joints, &f.rest()), globals(&f.joints, &relay_art::rig::holds::standing(&f)));
            let from = |r: [f32; 4], v: [f32; 3]| relay_art::rig::math::turn([-r[0], -r[1], -r[2], r[3]], v);
            let barrel = from(now[at(one)].r, relay_art::rig::math::turn(now[at("grip_x")].r, [0., -1., 0.]));
            let palm = from(rest[at(one)].r, hand.palm);
            let aside = barrel.iter().zip(palm).map(|(a, b)| a * b).sum::<f32>().asin().to_degrees();
            let fine = if *k == "shotgun" { -40. ..-10. } else { -8. ..12. };
            assert!(fine.contains(&aside), "{k} {one}: the barrel goes {aside} degrees aside");
            // High on its grip: the root of the first finger well over the trigger, so that this comes to it nearly level.
            let g = now[at("grip_x")];
            let on = |n: &str| from(g.r, sub(now[at(&format!("{n}{}", &one[4..]))].t, g.t));
            let (root, second) = (on("index_01"), on("index_02"));
            let falls = ((second[2] - root[2]) / len(sub(second, root))).asin().to_degrees();
            assert!(*k == "shotgun" || (-8. ..20.).contains(&falls), "{k} {one}: the first finger goes {falls} degrees up to the trigger");
        }
    }
}

#[test]
fn one_who_aims_has_an_eye_behind_the_sights() {
    for (k, two) in [("rifle", true), ("sniper", true), ("shotgun", true), ("smg", true), ("pistol", true), ("flintlock", false)] {
        let other = if two { "f.grip('hand_l', g)\n" } else { "" };
        let src = format!("g = forge.gun('{k}')\nf = Figure('SK_X')\nf.human(tris=12000)\nf.socket('grip_r', 'hand_r')\nf.add(g, at='grip_r')\nf.grip('hand_r', g)\n{other}f.eyes()\nf.done()\nf.clip('Aim').stance('aim', seconds=1)\n");
        let f = Engine::default().recipe("t.star", &src).and_then(|r| Engine::default().figures(None, &r, &[])).unwrap_or_else(|e| panic!("{k}: {e}")).into_iter().next().unwrap().figure;
        let c = f.clips.iter().find(|c| c.name == "Aim").unwrap();
        let g = globals(&f.joints, &c.frames[0]);
        let at = |n: &str| g[f.joints.iter().position(|j| j.name == n).unwrap_or_else(|| panic!("no {n}"))];
        let turn = relay_art::rig::math::turn;
        let (barrel, up) = (turn(at("grip_r").r, [0., -1., 0.]), turn(at("grip_r").r, [0., 0., 1.]));
        assert!(barrel[1] < -0.998 && up[2] > 0.998, "{k}: the barrel goes {barrel:?}, its top {up:?}");
        // The eye is on the line over the sights: beside it by next to nothing, wherever along it.
        let rest = globals(&f.joints, &f.rest());
        let hand = f.joints.iter().position(|j| j.name == "hand_r").unwrap();
        let q = relay_art::rig::math::qmul(g[hand].r, relay_art::rig::math::inv(rest[hand].r));
        let sight = f.holds.iter().find_map(|h| h.on.as_ref()?.sight).unwrap();
        let off = sub(relay_mesh::math::add(g[hand].t, turn(q, sight)), at("eye_r").t);
        assert!(off[0].hypot(off[2]) < 0.012, "{k}: the sights are {off:?} m from the eye");
        if two && k != "pistol" { assert!(off[1].abs() < 0.05, "{k}: the eye is {} m from where it is to be", off[1]) }
    }
}

/// How a wrist is, in degrees, seen as a doctor does: bent back, leant to the thumb, and turned palm up from the thumb being
/// on top of the forearm; and how far the hand is from the end of the forearm, against at rest.
fn wrist(f: &Figure, g: &[relay_art::rig::math::Trs], side: &str) -> [f32; 4] {
    use relay_mesh::math::{cross, dot, mul, unit};
    let at = |g: &[relay_art::rig::math::Trs], n: &str| g[f.joints.iter().position(|j| j.name == format!("{n}_{side}")).unwrap_or_else(|| panic!("no {n}_{side}"))].t;
    let rest = globals(&f.joints, &f.rest());
    let (shoulder, elbow, hand) = (at(g, "upperarm"), at(g, "lowerarm"), at(g, "hand"));
    let (arm, ahead) = (unit(sub(hand, elbow)), unit(sub(at(g, "middle_01"), hand)));
    let across = sub(at(g, "index_01"), at(g, "pinky_01"));
    let thumb = unit(sub(across, mul(ahead, dot(across, ahead))));
    let mirror = if side == "l" { -1. } else { 1. };
    let back = mul(cross(ahead, thumb), mirror);
    let flat = |v: [f32; 3]| unit(sub(v, mul(arm, dot(v, arm))));
    let (up, thumb_) = (flat(sub(shoulder, elbow)), flat(thumb));
    let turned = dot(cross(up, thumb_), arm).atan2(dot(up, thumb_)) * mirror;
    let long = |g: &[relay_art::rig::math::Trs]| len(sub(at(g, "hand"), at(g, "lowerarm")));
    [(-dot(arm, back)).atan2(dot(arm, ahead)).to_degrees(), (-dot(arm, thumb)).clamp(-1., 1.).asin().to_degrees(), turned.to_degrees(), (long(g) - long(&rest)).abs()]
}

#[test]
fn a_wrist_goes_no_further_than_a_wrist_does() {
    use rayon::prelude::*;
    // One in the middle, one small and slight, one tall and broad; and one who shoots with the left. With the gun a game has:
    // on a coarser one the fingers may lie otherwise.
    let bodies = [("masc=0.8, muscle=0.5", "r"), ("masc=0.1, muscle=0.2, height=1.55", "r"), ("masc=1, muscle=0.9, height=1.95", "r"), ("masc=0.8, muscle=0.5", "l")];
    let all: Vec<(&str, &str, &str)> = KINDS.iter().flat_map(|k| bodies.iter().map(move |(b, s)| (*k, *b, *s))).collect();
    let wrong: Vec<String> = all.par_iter().flat_map_iter(|(k, body, own)| {
        let other = if *own == "r" { "l" } else { "r" };
        let two = if *k == "flintlock" { String::new() } else { format!("f.grip('hand_{other}', g)\n") };
        let src = format!("g = forge.gun('{k}')\nf = Figure('SK_X')\nf.human({body}, tris=6000)\nf.socket('grip', 'hand_{own}')\nf.add(g, at='grip')\nf.grip('hand_{own}', g)\n{two}f.done()\nf.clip('Aim').stance('aim', seconds=1)\n");
        let f = Engine::default().recipe("t.star", &src).and_then(|r| Engine::default().figures(None, &r, &[])).unwrap_or_else(|e| panic!("{k}: {e}")).into_iter().next().unwrap().figure;
        let g = globals(&f.joints, &f.clips.iter().find(|c| c.name == "Aim").unwrap().frames[0]);
        [*own, other].into_iter().filter(|s| s == own || !two.is_empty()).filter_map(|s| {
            let [back, thumb, up, gap] = wrist(&f, &g, s);
            // A living one goes some 70 back and forward, 20 to the thumb, 35 to 40 to the little finger, and with the forearm a
            // quarter turn and a little each way: a hold stays inside that, and the hand on the trigger bent back by little over
            // half of it, but on a straight stock, that a hand is laid over.
            let most = if s == *own && *k != "shotgun" { 40. } else { 56. };
            let fine = (-40. ..most).contains(&back) && (-38. ..15.).contains(&thumb) && (-75. ..107.).contains(&up) && gap < 0.0005;
            // Those that support a long gun go round it side by side: evenly along it, not like a claw's.
            let at = |n: &str| g[f.joints.iter().position(|j| j.name == n).unwrap()];
            let ends = ["index_03", "middle_03", "ring_03", "pinky_03"].map(|n| relay_art::rig::math::turn(relay_art::rig::math::inv(at("grip").r), at(&format!("{n}_{s}")).t)[1]);
            if s == other && !matches!(*k, "pistol" | "revolver") && ends.windows(2).any(|w| !(0.006..0.050).contains(&(w[0] - w[1]).abs())) { return Some(format!("{k}, {body}, hand_{s}: its fingers lie at {ends:?} m along the gun")) }
            (!fine).then(|| format!("{k}, {body}, hand_{s}: back {back:.0}, to the thumb {thumb:.0}, palm up {up:.0}, off its arm {:.1} mm", gap * 1000.))
        }).collect::<Vec<_>>()
    }).collect();
    assert!(wrong.is_empty(), "{}", wrong.join("\n"));
}
