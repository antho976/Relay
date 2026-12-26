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
        let of = match *k { "pistol" | "revolver" | "western" => 0.15..0.32, "flintlock" => 0.25..0.5, "pump" => 0.9..1.15, "sniper" => 0.9..1.3, _ => 0.45..1.25 };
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
    for g in GRIPS { for k in ["pistol", "shotgun", "pump"] { let m = shape(&format!("'{k}', grip='{g}'")); assert_eq!(open(&m), 0, "{k} {g}") } }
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
        ("pistol", &["slide", "barrel", "trigger", "hammer", "magazine"]), ("revolver", &["crane", "cylinder", "shells", "trigger", "hammer"]), ("rifle", &["bolt", "trigger", "magazine"]), ("shotgun", &["barrel", "shells", "lever", "trigger"]),
        ("smg", &["bolt", "trigger", "magazine"]), ("sniper", &["bolt", "trigger", "magazine"]), ("flintlock", &["hammer", "frizzen", "rod", "trigger"]), ("scifi", &["bolt", "vent", "trigger", "magazine"]), ("pump", &["pump", "bolt", "shell", "round", "trigger"]), ("western", &["gate", "cylinder", "rod", "trigger", "hammer"]),
    ];
    for (k, parts) in want {
        let f = moves(&format!("'{k}'"));
        let at = |n: &str| f.joints.iter().position(|j| j.name == n).unwrap_or_else(|| panic!("{k} has no {n}"));
        for n in ["gun", "grip_main", "grip_off", "muzzle", "eject"] { at(n); }
        assert_eq!(f.clips.iter().map(|c| c.name.as_str()).collect::<Vec<_>>(), ["Fire", "Reload", "Inspect"], "{k}");
        // Each has skin of its own.
        for n in *parts { let j = at(n) as u16; assert!(f.skin.iter().any(|h| h[0].0 == j && h[0].1 > 0.99), "{k}: nothing hangs on {n}") }
        let far = |clip: usize, n: &str| { let c = &f.clips[clip]; let rest = globals(&f.joints, &c.frames[0])[at(n)]; c.frames.iter().map(|x| { let g = globals(&f.joints, x)[at(n)]; len(sub(g.t, rest.t)) + (1. - (0..4).map(|k| g.r[k] * rest.r[k]).sum::<f32>().abs()) }).fold(0f32, f32::max) };
        // In one clip or another every part goes somewhere, and the gun itself stays put but to be looked at.
        for n in *parts { assert!((0..3).any(|c| far(c, n) > 0.002), "{k}: {n} never moves") }
        assert!(far(0, "gun") < 1e-5 && far(1, "gun") < 1e-5 && far(2, "gun") > 0.05, "{k}: the gun itself");
        assert!(far(0, "trigger") > 0.002, "{k}: nobody pulls the trigger");
        // And no clip has a fault that keeps it from being sent to an engine.
        for c in &f.clips { let bad: Vec<String> = relay_art::rig::motion::measure(&f, c).findings.iter().filter(|x| x.severity == relay_art::check::Severity::Error).map(|x| x.message.clone()).collect(); assert!(bad.is_empty(), "{k} {}: {bad:?}", c.name) }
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
fn a_trigger_guard_is_one_sweep() {
    use relay_art::forge::gun_bench::Bench;
    let l = [[47., -36., 2.], [46., -56., 14.], [35., -69.5, 14.], [12., -69., 16.], [-9., -52., 6.], [-12., -38., 2.]];
    let b = Bench::new("game").bow(&l);
    assert!(b[0] == l[0] && b[b.len() - 1] == l[5], "its two feet are as they were said: {b:?}");
    for w in b.windows(3) {
        let (u, v) = ([w[1][0] - w[0][0], w[1][1] - w[0][1]], [w[2][0] - w[1][0], w[2][1] - w[1][1]]);
        let turn = (u[0] * v[1] - u[1] * v[0]).atan2(u[0] * v[0] + u[1] * v[1]).abs().to_degrees();
        assert!(turn < 16., "a corner of {turn} degrees at {:?}", w[1]);
    }
}

#[test]
fn a_bolts_knob_is_not_of_the_stock() {
    let e = Engine::default();
    let r = e.recipe("t.star", "f = Figure('SK_X')\nf.gun('sniper', grip='polymer', finish='olive')\n").unwrap_or_else(|e| panic!("{e}"));
    let on: Vec<&str> = r.figures[0].parts.iter().filter(|p| p.bone.as_deref() == Some("bolt")).map(|p| p.part.mat.as_str()).collect();
    assert!(on.contains(&"Barrel") && !on.iter().any(|m| matches!(*m, "Polymer" | "Grip")), "{on:?}");
}

/// Each solid of one: what it is of, how much it is used, and its points on the bench, in millimetres.
fn solids(says: relay_art::forge::gun::Gun) -> Vec<(&'static str, &'static str, Vec<[f32; 3]>)> {
    let b = says.bench().0;
    b.pieces.iter().map(|p| (p.bone, p.mat, relay_art::shapes::shape_mesh(&p.shape, &Default::default()).unwrap().positions.iter().map(|p| p.map(|x| x * 1000.)).collect())).collect()
}

fn plain(kind: &str, barrel: &str, fit: &[&str]) -> relay_art::forge::gun::Gun {
    relay_art::forge::gun::Gun { kind: kind.into(), length: 1., barrel: barrel.into(), stock: if kind == "rifle" { "skeleton" } else { "none" }.into(), grip: if kind == "rifle" { "polymer" } else { "wood" }.into(), fit: fit.iter().map(|f| f.to_string()).collect(), detail: "game".into(), only: None, finish: "blued".into(), wear: 0.3, seed: 1 }
}

#[test]
fn a_grip_ends_where_the_frame_begins() {
    // The line both end at, as the two make it: no wood over it, wherever along the gun.
    for (kind, seam) in [("revolver", [[-37., -37.5], [-22., -41.], [-7., -48.]]), ("western", [[-33., -27.5], [-20., -33.5], [-8., -44.5]])] {
        let all = solids(plain(kind, "ribbed", &[]));
        let wood: Vec<_> = all.iter().filter(|p| p.1 == "Grip" || p.1 == "Wood").collect();
        assert_eq!(wood.len(), 2, "{kind}: a panel on each side");
        for p in wood.iter().flat_map(|w| &w.2) {
            let i = usize::from(p[0] > seam[1][0]);
            let t = ((p[0] - seam[i][0]) / (seam[i + 1][0] - seam[i][0])).clamp(0., 1.);
            assert!(p[2] < seam[i][1] + (seam[i + 1][1] - seam[i][1]) * t + 1.5, "{kind}: wood at {p:?} lies on the frame");
            // And the straps show between the two, so none of it breaks through them.
            assert!(p[1].abs() > 4., "{kind}: wood at {p:?} is where the strap is");
        }
    }
}

#[test]
fn a_western_is_not_a_magnum() {
    let low = |g| solids(g).iter().filter(|p| p.0 == "gun").flat_map(|p| p.2.clone()).filter(|p| p[0] > 135.).map(|p| p[2]).fold(f32::MAX, f32::min);
    assert!(low(plain("western", "plain", &[])) > -14.5, "nothing heavy under its barrel");
    assert!(low(plain("revolver", "plain", &[])) > -9. && low(plain("revolver", "ribbed", &[])) < -15., "a plain barrel has no lug, a ribbed one has");
    let has = |g: relay_art::forge::gun::Gun, n: &str| g.bench().0.joints.iter().any(|j| j.name == n);
    assert!(has(plain("western", "plain", &[]), "gate") && has(plain("western", "plain", &[]), "rod") && !has(plain("western", "plain", &[]), "crane"));
    // And it is found by what people call it.
    for w in ["cowboy", "single-action", "six-shooter"] { assert_eq!(shape(&format!("'{w}'")).faces(), shape("'western'").faces(), "{w}") }
}

#[test]
fn a_grip_hung_under_a_rifle_hangs_on_it() {
    let (with, bare) = (solids(plain("rifle", "plain", &["foregrip"])), solids(plain("rifle", "plain", &[])));
    let low = bare.iter().flat_map(|p| p.2.iter()).filter(|p| (250. ..310.).contains(&p[0])).map(|p| p[2]).fold(f32::MAX, f32::min);
    let new: Vec<_> = with[..].iter().filter(|p| p.1 == "Gear" && p.2.iter().all(|q| q[2] < 0.)).collect();
    assert!(!new.is_empty() && new.iter().any(|p| p.2.iter().any(|q| q[2] > low - 0.1)), "its rail does not reach {low}");
}
