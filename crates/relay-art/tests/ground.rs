//! Bodies on slopes, stairs and ladders, over walls and edges, in water and in the air: held to the
//! skin and the bones, not only to the tool's own checks, and those checks held to what is wrong.

use relay_art::check::Severity;
use relay_art::engine::Engine;
use relay_art::rig::motion::measure;
use relay_art::rig::{globals, Clip, Figure};
use std::sync::{Arc, OnceLock};

const BODY: &str = "f = Figure('SK_One')\nf.human(masc=.8, tris=7000)\nf.done()\n";

fn made(text: &str) -> Arc<Figure> {
    let e = Engine::default();
    let r = e.recipe("t.star", text).unwrap_or_else(|e| panic!("{e}"));
    e.figures(None, &r, &[]).unwrap_or_else(|e| panic!("{e}")).remove(0).figure
}

/// What a clip line on the usual body is refused with.
fn fault(line: &str) -> String {
    let e = Engine::default();
    match e.recipe("t.star", &format!("{BODY}{line}\n")) {
        Err(e) => e.to_string(),
        Ok(r) => match e.figures(None, &r, &[]) { Err(e) => e.to_string(), Ok(_) => panic!("it built: {line}") },
    }
}

fn found(f: &Figure, clip: &str) -> Vec<(bool, String)> {
    measure(f, f.clip(clip).unwrap()).findings.into_iter().map(|x| (x.severity == Severity::Error, format!("{clip}: {}: {}", x.check, x.message))).collect()
}

fn errors(f: &Figure, clip: &str) -> Vec<String> { found(f, clip).into_iter().filter(|x| x.0).map(|x| x.1).collect() }

/// Where a bone is in every frame.
fn way(f: &Figure, c: &Clip, bone: &str) -> Vec<[f32; 3]> {
    let j = f.joint(bone).unwrap();
    c.frames.iter().map(|p| globals(&f.joints, p)[j].t).collect()
}

/// One person with a clip of each kind, made once.
fn person() -> &'static Figure {
    static ONE: OnceLock<Arc<Figure>> = OnceLock::new();
    ONE.get_or_init(|| made(&format!("{BODY}{}", r#"
f.clip("Idle", loop=True).idle(3)
f.clip("Hill", loop=True).walk(1.3, slope=15)
f.clip("Down", loop=True).walk(1.3, slope=-15)
f.clip("Side", loop=True).walk(1.3, slope=(0, 15))
c = f.clip("Rubble")
c.scene({"a": solid.box((.5, .4, .12), at=(.1, -1, .06), rot=(0, 0, 20)), "b": solid.box((3, 1.2, .2), at=(0, -2.4, .1))}).walk(1.1, cycles=4, over=True)
f.clip("Stairs").stairs(4, rise=.17, tread=.29, start="Idle", stop="Idle")
f.clip("StairsDown").stairs(4, rise=.17, tread=.29, down=True, rail="l", start="Idle", stop="Idle")
f.clip("StairsUp", loop=True).stairs(rise=.17, tread=.29)
f.clip("RunUp", loop=True).stairs(by=2, speed=2.6)
f.clip("Ladder", loop=True).climb("ladder", rung=.28)
f.clip("LadderTop").climb("ladder", rungs=8, rung=.28, start="Idle", stop="Idle")
f.clip("LadderDown").climb("ladder", rungs=8, rung=.28, way="down", start="Idle", stop="Idle")
f.clip("Low").climb("mantle", high=1, start="Idle", stop="Idle")
f.clip("High").climb("mantle", high=2.3, start="Idle", stop="Idle")
p = f.clip("HangUp")
p.climb("hang", high=2.3, start="Idle").climb("pull_up", stop="Idle")
f.clip("Shimmy", loop=True).climb("shimmy")
f.clip("Drop").climb("drop", high=2.8, stop="Idle")
f.clip("Vault").climb("vault")
f.clip("Tread", loop=True).swim("tread")
f.clip("Crawl", loop=True).swim("crawl")
f.clip("Breast", loop=True).swim("breast")
f.clip("Under", loop=True).swim("under")
f.clip("Dive").swim("dive", start="Idle")
f.clip("Hover", loop=True).fly("hover")
f.clip("Fly", loop=True).fly("forward", bank=20)
f.clip("Glide", loop=True).fly("glide")
f.clip("Fall", loop=True).fly("fall")
f.clip("Spread", loop=True).fly("skydive")
f.clip("Chute", loop=True).fly("parachute")
f.clip("Off").fly("take_off", start="Idle")
f.clip("Land").fly("land", stop="Idle")
"#)))
}

#[test]
fn nothing_is_wrong_with_any_of_them() {
    let f = person();
    let all: Vec<String> = f.clips.iter().flat_map(|c| errors(f, &c.name)).collect();
    assert!(all.is_empty(), "{all:#?}");
}

#[test]
fn a_flight_is_as_high_as_its_steps_and_each_foot_is_on_one() {
    let f = person();
    for (clip, sign) in [("Stairs", 1.), ("StairsDown", -1.)] {
        let c = f.clip(clip).unwrap();
        let feet = ["foot_l", "foot_r"].map(|b| way(f, c, b));
        let last = c.frames.len() - 1;
        for w in &feet { assert!((w[last][2] - w[0][2] - sign * 4. * 0.17).abs() < 0.01, "{clip}: from {:?} to {:?}", w[0], w[last]) }
        // A foot that stands still does so a whole number of steps up.
        for w in &feet { for p in w.windows(4).filter(|p| relay_mesh::math::len(relay_mesh::math::sub(p[3], p[0])) < 1e-3) {
            let up = (p[0][2] - w[0][2]).abs() / 0.17;
            assert!((up - up.round()).abs() < 0.08, "{clip}: a foot stands {up:.2} steps up");
        } }
        // The root goes with it, for a game that moves by it.
        assert!((c.frames[last][0].t[2] - sign * 0.68).abs() < 0.02, "{:?}", c.frames[last][0].t);
    }
}

#[test]
fn a_loop_stays_on_its_spot_and_says_how_far_it_goes() {
    let f = person();
    for (clip, goes) in [("StairsUp", [0., -0.58, 0.34]), ("Ladder", [0., 0., 0.56])] {
        let c = f.clip(clip).unwrap();
        let m = measure(f, c);
        let g = m.goes.unwrap_or_else(|| panic!("{clip} goes somewhere"));
        for (a, b) in g.iter().zip(goes) { assert!((a - b).abs() < 0.005, "{clip} goes {g:?}") }
        assert!(c.frames.iter().all(|p| relay_mesh::math::len(relay_mesh::math::sub(p[0].t, c.frames[0][0].t)) < 1e-5));
    }
    // Told to, its own root does.
    let f = made(&format!("{BODY}f.clip('Up', loop=True).climb('ladder', rung=.28, travel=True)\n"));
    let c = f.clip("Up").unwrap();
    let by = c.frames[c.frames.len() - 1][0].t[2] - c.frames[0][0].t[2];
    assert!((by - 0.56).abs() < 0.005, "{by}");
    assert!(errors(&f, "Up").is_empty(), "{:?}", errors(&f, "Up"));
}

#[test]
fn a_hill_leans_the_body_and_turns_the_feet() {
    let f = person();
    // How far the head is ahead of the pelvis, on the whole.
    let lean = |clip: &str| { let c = f.clip(clip).unwrap(); let (h, p) = (way(f, c, "head"), way(f, c, "pelvis")); h.iter().zip(&p).map(|(h, p)| p[1] - h[1]).sum::<f32>() / h.len() as f32 };
    assert!(lean("Hill") > lean("Down") + 0.08, "{} up, {} down", lean("Hill"), lean("Down"));
    // Along it, the foot on the upper side stands higher by the slope.
    let c = f.clip("Side").unwrap();
    let low = |b: &str| way(f, c, b).iter().copied().min_by(|a, b| a[2].total_cmp(&b[2])).unwrap();
    let (l, r) = (low("foot_l"), low("foot_r"));
    let by = (l[2] - r[2]) / (l[0] - r[0]);
    assert!((by - 15f32.to_radians().tan()).abs() < 0.05, "{by}");
}

#[test]
fn it_goes_over_what_the_scene_holds() {
    let f = person();
    let c = f.clip("Rubble").unwrap();
    let most = ["foot_l", "foot_r"].map(|b| { let w = way(f, c, b); let first = w[0][2]; w.iter().filter(|p| (-2.7..-2.1).contains(&p[1])).map(|p| p[2] - first).fold(f32::MAX, f32::min) });
    // On the slab a foot is never lower than the slab.
    assert!(most.iter().all(|z| *z > 0.17), "{most:?}");
    assert!(way(f, c, "root").last().unwrap()[1] < -3.);
}

#[test]
fn a_climb_ends_standing_on_top_and_a_drop_on_the_floor() {
    let f = person();
    let idle = way(f, f.clip("Idle").unwrap(), "pelvis")[0][2];
    for (clip, high) in [("Low", 1.), ("High", 2.3), ("HangUp", 2.3), ("LadderTop", 8. * 0.28), ("LadderDown", -8. * 0.28), ("Drop", 0.)] {
        let c = f.clip(clip).unwrap();
        let up = way(f, c, "pelvis").last().unwrap()[2] - idle;
        assert!((up - high).abs() < 0.02, "{clip} ends {up:.2} m up, not {high}");
    }
    let events = |clip: &str, name: &str| f.clip(clip).unwrap().events.iter().filter(|e| e.name == name).count();
    assert!(events("High", "grab") == 2 && events("High", "jump") == 1 && events("Low", "jump") == 0);
    assert!(events("Vault", "grab") == 1 && events("Vault", "jump") == 1);
    assert_eq!(events("Crawl", "splash"), 2);
}

#[test]
fn acting_goes_on_up_there() {
    let f = made(&format!("{BODY}f.clip('Idle', loop=True).idle(3)\nf.clip('Wave').climb('mantle', high=1.5, start='Idle').gesture('wave')\n"));
    assert!(errors(&f, "Wave").is_empty(), "{:?}", errors(&f, "Wave"));
    let c = f.clip("Wave").unwrap();
    assert!((c.frames.last().unwrap()[0].t[2] - 1.5).abs() < 0.01);
}

#[test]
fn a_small_body_does_it_too() {
    let f = made(r#"
f = Figure("SK_Kid")
f.human(height=1.15, age=7, tris=6000)
f.done()
f.clip("Idle", loop=True).idle(3)
f.clip("Stairs").stairs(4, start="Idle", stop="Idle")
f.clip("Ladder").climb("ladder", rungs=8, start="Idle", stop="Idle")
f.clip("Mantle").climb("mantle", start="Idle", stop="Idle")
f.clip("Vault").climb("vault")
f.clip("Crawl", loop=True).swim("crawl")
"#);
    let all: Vec<String> = f.clips.iter().flat_map(|c| errors(&f, &c.name)).collect();
    assert!(all.is_empty(), "{all:#?}");
}

#[test]
fn wings_beat_and_the_body_rises_on_them() {
    let f = made(r#"
f = Figure("SK_Wing")
f.human(tris=6000)
for s, m in (("l", 1), ("r", -1)):
    f.bone("wing_01_" + s, at=(.06 * m, .12, 1.38), parent="spine_04")
    f.bone("wing_02_" + s, at=(.62 * m, .20, 1.62), parent="wing_01_" + s)
    f.bone("wing_03_" + s, at=(1.15 * m, .22, 1.45), parent="wing_02_" + s)
f.done()
f.clip("Flap", loop=True).fly("flap")
"#);
    let c = f.clip("Flap").unwrap();
    assert!(errors(&f, "Flap").is_empty(), "{:?}", errors(&f, "Flap"));
    let (tip, body) = (way(&f, c, "wing_03_l"), way(&f, c, "pelvis"));
    let z = |w: &[[f32; 3]]| w.iter().map(|p| p[2]).fold((f32::MAX, f32::MIN), |(a, b), z| (a.min(z), b.max(z)));
    assert!(z(&tip).1 - z(&tip).0 > 0.5, "{:?}", z(&tip));
    let rise = z(&body).1 - z(&body).0;
    assert!((0.02..0.4).contains(&rise), "{rise}");
}

/// The checks find what is wrong in them.
#[test]
fn a_hand_beside_its_rung_and_a_foot_in_a_step_are_found() {
    let f = made(&format!("{BODY}{}", r#"
c = f.clip("Beside", loop=True)
c.climb("ladder").key(.6, "upperarm_r", rot=(0, 0, 25))
s = f.clip("Through")
s.stairs(4).keys("thigh_l", [(1.2, (0, 0, 0)), (1.6, (-25, 0, 0)), (2, (0, 0, 0))], add=True)
"#));
    let beside = found(&f, "Beside");
    assert!(beside.iter().any(|x| x.1.contains("hand_r") && x.1.contains("beside what it holds")), "{beside:#?}");
    let through = found(&f, "Through");
    assert!(through.iter().any(|x| x.1.contains("foot_l") && x.1.contains("into stairs")), "{through:#?}");
}

#[test]
fn a_hand_with_a_sword_in_it_is_told_to_put_it_away() {
    let f = made(r#"
f = Figure("SK_Guard")
f.human(tris=6000)
f.socket("grip_r", "hand_r")
f.add(solid.cyl(.014, .2).join(solid.box((.02, .05, .85), at=(0, 0, .52))), "Steel", at="grip_r")
f.grip("hand_r")
f.done()
f.clip("Stairs").stairs(4)
f.clip("Drop").climb("drop")
"#);
    assert!(errors(&f, "Stairs").is_empty(), "{:?}", errors(&f, "Stairs"));
    let all = found(&f, "Drop");
    assert!(all.iter().any(|x| x.1.contains("hand_r, which has something in it")), "{all:#?}");
    // It has hold of the edge all the same.
    assert!(!all.iter().any(|x| x.1.contains("beside what it holds")), "{all:#?}");
}

#[test]
fn what_cannot_be_done_says_what_can() {
    for (line, says) in [
        ("f.clip('A').climb('mantle', high=3.2)", "a ladder, or start under it"),
        ("f.clip('A').climb('mantle', high=.2)", "is a step, not a ledge"),
        ("f.clip('A').climb('shimmy')", "loop=True"),
        ("f.clip('A', loop=True).climb('vault')", "without loop=True"),
        ("f.clip('A').climb('vault', high=1.6)", "climb(\"mantle\")"),
        ("f.clip('A').climb('ladder', rungs=3)", "climb(\"mantle\""),
        ("f.clip('A').climb('ladder', rung=.6)", "`rung` up to"),
        ("f.clip('A').climb('ladder', high=2)", "it takes `way`, `rungs`"),
        ("f.clip('A').climb('mantel')", "mantle"),
        ("f.clip('A').stairs(4, rise=.8)", "a lower `rise`"),
        ("f.clip('A').swim('crawl')", "loop=True"),
        ("f.clip('A', loop=True).swim('dive')", "without loop=True"),
        ("f.clip('A', loop=True).fly('flap')", "wing_01_l"),
        ("f.clip('A', loop=True).walk(1.2, slope=70)", "Steeper is climbed"),
        ("f.clip('A').walk(1.2, over=True)", "c.scene("),
        ("c = f.clip('A', loop=True)\nc.scene({'curb': solid.box((3, 1, .1), at=(0, -1, .05))}).walk(1.2, over=True)", "without loop=True"),
        ("c = f.clip('A')\nc.scene({'curb': solid.box((3, 1, .1), at=(0, -1, .05))}).walk(1.2, over='crub')", "curb"),
        ("f.clip('A', 2).stairs(4)", "give the clip no length"),
    ] {
        let e = fault(line);
        assert!(e.contains(says), "{line}\n  says {e}\n  and not {says}");
    }
}
