//! Bodies grown, dressed and moved by recipes: what the skin hangs on, feet that stay where they
//! stand, clips moved to other bodies, and files that read back as they were.

mod room;

use room::Room;
use relay_art::engine::Engine;
use relay_art::rig::motion::{measure, stands, Motion};
use relay_art::rig::{globals, Clip, Figure};
use relay_art::service::Service;
use relay_mesh::math::{len, sub};
use serde_json::{json, Value};
use std::path::Path;
use std::sync::Arc;

const BODY: &str = r#"
def body(f, k = 1.0):
    f.cap("pelvis", "spine_03", .11 * k, .12 * k, melt = .04)
    f.cap("spine_03", "spine_05", .13 * k, .11 * k, melt = .04)
    f.cap("neck_01", "head", .055 * k, .05 * k)
    f.egg("head+0,-.01,.1", (.08 * k, .1 * k, .12 * k))
    f.cap("clavicle_l", "upperarm_l", .05 * k, .055 * k, both = True)
    f.cap("upperarm_l", "lowerarm_l", .05 * k, .04 * k, both = True)
    f.cap("lowerarm_l", "hand_l", .04 * k, .03 * k, both = True)
    f.egg("hand_l+.04,0,-.04", .045 * k, both = True)
    f.cap("thigh_l", "calf_l", .08 * k, .055 * k, both = True)
    f.cap("calf_l", "foot_l", .05 * k, .035 * k, both = True)
    f.cap("foot_l+0,.03,-.04", "ball_l+0,-.04,.01", .033 * k, .03 * k, both = True)
    f.grow(cell = .018, tris = 4000)
"#;

fn made(root: Option<&Path>, text: &str) -> Vec<Arc<Figure>> {
    let e = Engine::default();
    let r = e.recipe("t.star", &format!("{BODY}{text}")).unwrap_or_else(|e| panic!("{e}"));
    e.figures(root, &r, &[]).unwrap_or_else(|e| panic!("{e}")).into_iter().map(|m| m.figure).collect()
}

fn fault(text: &str) -> String {
    let e = Engine::default();
    e.recipe("t.star", text).and_then(|r| e.figures(None, &r, &[])).err().unwrap_or_else(|| panic!("should fail: {text}")).to_string()
}

fn checks(m: &Motion) -> Vec<&'static str> {
    m.findings.iter().map(|f| f.check).collect()
}

/// The most a point of a foot that touches the floor goes against the ground in a frame, and the
/// lowest any of it is: measured here from the skin itself, not by the tool's own check.
fn slip(f: &Figure, c: &Clip) -> (f32, f32) {
    let (stands, way) = stands(f, c, false);
    let at: Vec<_> = c.frames.iter().map(|p| f.posed(p, &[])).collect();
    let (mut most, mut low) = (0f32, 0f32);
    for s in &stands {
        let foot = &f.joints[s.foot].name;
        let of: Vec<usize> = f.skin.iter().enumerate().filter(|(_, h)| h[0].1 > 0.5 && [foot.as_str(), &foot.replace("foot", "ball")].contains(&f.joints[h[0].0 as usize].name.as_str())).map(|(i, _)| i).collect();
        assert!(of.len() > 10 && !s.runs.is_empty(), "{foot}: {} points, {:?}", of.len(), s.runs);
        low = at.iter().flat_map(|a| of.iter().map(|v| a[*v][2])).fold(low, f32::min);
        for &(a, b) in &s.runs {
            // The frames in which it lands and leaves are steps.
            for i in a + 1..b.saturating_sub(1) {
                let v = *of.iter().min_by(|x, y| (at[i][**x][2] + at[i + 1][**x][2]).total_cmp(&(at[i][**y][2] + at[i + 1][**y][2]))).unwrap();
                let d: Vec<f32> = (0..2).map(|k| at[i + 1][v][k] - at[i][v][k] - way[k] / c.fps).collect();
                most = most.max(d[0].hypot(d[1]));
            }
        }
    }
    (most, low)
}

#[test]
fn a_grown_body_hangs_on_its_bones() {
    let f = made(None, r#"
f = Figure("SK_One")
f.skeleton("biped", fingers = False)
f.socket("grip_r", "hand_r", at = (0, 0, -.08), rot = (90, 0, 0))
body(f)
f.wear("Shirt", ["spine_*", "clavicle", "upperarm:0.5"], out = .01)
f.add(solid.ball(.02), "Eye", "head+.03,-.1,.12", both = True)
f.add(solid.cyl(.01, .6), "Steel", at = "grip_r")
f.add(solid.cyl(.2, .06, at = (0, 0, 1.0)).thicken(.01), "Belt")
f.done(lods = [.5])
"#).remove(0);
    assert_eq!(f.skin.len(), f.mesh.vertices());
    for h in &f.skin {
        assert!((h.iter().map(|x| x.1).sum::<f32>() - 1.).abs() < 1e-4 && h.iter().filter(|x| x.1 > 0.).count() <= 4, "{h:?}");
    }
    assert!(relay_art::rig::check::check(&f).is_empty(), "{:?}", relay_art::rig::check::check(&f));
    let mat = f.mesh.u32s("mat").unwrap();
    let held = |name: &str| -> Vec<String> {
        let m = f.mats.iter().position(|x| x == name).unwrap() as u32;
        let mut v: Vec<String> = (0..f.mesh.faces()).filter(|t| mat[*t] == m).flat_map(|t| f.mesh.face_verts(t).to_vec()).map(|v| f.joints[f.skin[v as usize][0].0 as usize].name.clone()).collect();
        v.sort();
        v.dedup();
        v
    };
    assert_eq!(held("Eye"), ["head"]);
    assert_eq!(held("Steel"), ["grip_r"]);
    // The bar was made along z; the socket lays it from front to back, as a game's would lie.
    let m = f.mats.iter().position(|x| x == "Steel").unwrap() as u32;
    let bar: Vec<f32> = (0..f.mesh.faces()).filter(|t| mat[*t] == m).flat_map(|t| f.mesh.face_verts(t)).map(|v| f.mesh.positions[*v as usize][1]).collect();
    assert!((bar.iter().fold(f32::MIN, |a, y| a.max(*y)) - bar.iter().fold(f32::MAX, |a, y| a.min(*y)) - 0.6).abs() < 1e-3);
    // Clothes hang as the skin under them does, and stop where they were told to.
    let shirt = held("Shirt");
    assert!(shirt.contains(&"spine_03".into()) && shirt.contains(&"upperarm_r".into()) && !shirt.iter().any(|b| b.starts_with("lowerarm") || b.starts_with("thigh")), "{shirt:?}");
    let belt = held("Belt");
    assert!(belt.iter().all(|b| b.starts_with("spine") || b == "pelvis" || b.starts_with("thigh")), "{belt:?}");
}

#[test]
fn walks_and_runs_stand_on_their_own_soles() {
    let f = made(None, r#"
for name, kind, k in [("SK_Human", "human", 1.0), ("SK_Giant", "giant", 2.6)]:
    f = Figure(name)
    f.skeleton(kind, fingers = False)
    body(f, k)
    f.clip("Walk", loop = True).walk(1.3)
    f.clip("Run", loop = True).walk(4.5)
d = Figure("SK_Dog")
d.skeleton("quadruped")
d.cap("pelvis", "spine_03", .09, .1)
d.cap("spine_03", "head", .08, .06)
for a, b, r in [("scapula_l", "foreleg_upper_l", .05), ("foreleg_upper_l", "foreleg_lower_l", .04), ("foreleg_lower_l", "forefoot_l", .03), ("forefoot_l", "foretoe_l", .024), ("thigh_l", "calf_l", .06), ("calf_l", "foot_l", .035), ("foot_l", "ball_l", .024)]:
    d.cap(a, b, r, both = True)
d.grow(cell = .012, tris = 5000)
d.clip("Walk", loop = True).walk(.9)
d.clip("Trot", loop = True).walk(2.4)
"#);
    for f in &f {
        for c in &f.clips {
            let m = measure(f, c);
            assert!(m.findings.is_empty() && m.feet.len() == if f.name == "SK_Dog" { 4 } else { 2 }, "{} {m:?}", f.name);
            let asked = match (f.name.as_str(), c.name.as_str()) { ("SK_Dog", "Walk") => 0.9, (_, "Trot") => 2.4, (_, "Walk") => 1.3, _ => 4.5 };
            assert!((m.ground_speed.unwrap() - asked).abs() < 0.05 * asked, "{} {}: {:?}", f.name, c.name, m.ground_speed);
            // The loop meets, to the last bone.
            let ends = [0, c.frames.len() - 1].map(|i| globals(&f.joints, &c.frames[i]));
            assert!(ends[0].iter().zip(&ends[1]).all(|(a, b)| len(sub(a.t, b.t)) < 1e-3), "{} {}", f.name, c.name);
        }
    }
    let (moved, low) = slip(&f[0], &f[0].clips[0]);
    assert!(moved < 0.001 && low > -0.0015, "it slips {moved} m a frame and is {low} m under the floor");
}

#[test]
fn a_clip_moves_to_another_body() {
    let root = Room::new("figure");
    // A tall body with other names, its left where the name says right, facing the other way.
    let mut tall = (*made(None, "f = Figure('SK_Tall')\nf.skeleton('biped', height = 2.1, legs = 1.15, fingers = False)\nbody(f)\nf.clip('Walk', loop = True).walk(1.5)\nf.clip('Go').walk(1.5, travel = True)\n").remove(0)).clone();
    for j in &mut tall.joints {
        j.name = match j.name.as_str() {
            "pelvis" => "mixamorig:Hips".into(),
            n => ["upperarm:Arm", "lowerarm:ForeArm", "thigh:UpLeg", "calf:Leg", "foot:Foot", "hand:Hand", "ball:ToeBase", "clavicle:Shoulder"].iter().find_map(|p| { let (a, b) = p.split_once(':')?; let s = n.strip_prefix(a)?; Some(format!("mixamorig:{}{b}", if s == "_l" { "Right" } else { "Left" })) }).unwrap_or(n.into()),
        };
    }
    std::fs::write(root.join("tall.glb"), relay_art::rig::glb::write(&tall.turned(180., 1.))).unwrap();
    let f = made(Some(&root), "f = Figure('SK_Small')\nf.skeleton('biped', height = 1.1, legs = .7, arms = 1.3, head = 1.4, fingers = False)\nbody(f, .7)\nf.clip('Walk', loop = True).use('tall.glb', 'Walk')\nf.clip('Go').use('tall.glb', 'Go')\n").remove(0);
    let m = measure(&f, f.clip("Walk").unwrap());
    assert!(m.ok && !checks(&m).contains(&"slide"), "{m:?}");
    // Its legs are shorter, so the ground goes by as much slower.
    let legs = |f: &Figure, a: &str, b: &str, c: &str| { let g = globals(&f.joints, &f.rest()); let at = |n: &str| g[f.joint(n).unwrap()].t; len(sub(at(a), at(b))) + len(sub(at(b), at(c))) };
    let want = 1.5 * legs(&f, "thigh_l", "calf_l", "foot_l") / legs(&tall, "mixamorig:RightUpLeg", "mixamorig:RightLeg", "mixamorig:RightFoot");
    assert!((m.ground_speed.unwrap() - want).abs() < 0.06, "{:?}, wanted {want}", m.ground_speed);
    let (moved, low) = slip(&f, f.clip("Walk").unwrap());
    assert!(moved < 0.001 && low > -0.001, "{moved} {low}");
    // It does with its left what the other does with its left, whatever the names say, and goes the way it faces.
    let at = |f: &Figure, c: &str, b: &str, i: usize| globals(&f.joints, &f.clip(c).unwrap().frames[i])[f.joint(b).unwrap()].t;
    let n = tall.clip("Walk").unwrap().frames.len();
    for i in [0, n / 4, n / 2] {
        let (a, b) = (at(&tall, "Walk", "mixamorig:RightFoot", i)[1], at(&f, "Walk", "foot_l", i)[1]);
        assert!((a * want / 1.5 - b).abs() < 0.05, "frame {i}: {a} {b}");
    }
    assert!(measure(&f, f.clip("Go").unwrap()).travel[1] < -0.5);
    let e = Engine::default();
    let r = e.recipe("t.star", "f = Figure('SK_X')\nf.bone('root')\nf.bone('lid', 'root', at = (0, 0, 1))\nf.clip('A').use('tall.glb', 'Walk')\n").unwrap();
    let e = e.figures(Some(&root), &r, &[]).err().unwrap().to_string();
    assert!(e.contains("map=") && e.contains(":4:"), "{e}");
}

#[test]
fn clips_are_keyed_layered_and_reach() {
    let f = made(None, r#"
f = Figure("SK_One")
f.skeleton("biped", fingers = False)
body(f)
i = f.clip("Idle", 2, loop = True)
i.pose(0, {"upperarm_l": (0, 38, 0)}, both = True)
i.keys("spine_03", [(0, (0, 0, 0)), (1, (4, 0, 0))])
i.key(1, "pelvis", at = (0, 0, -.03)); i.key(0, "pelvis", at = (0, 0, -.01))
i.plant(["foot_l", "foot_r"])
w = f.clip("Wave", 1)
w.keys("upperarm_r", [(0, (0, -38, 0)), (.4, (0, 70, 0)), (1, (0, -38, 0))])
c = f.clip("WalkWave", loop = True)
c.walk(1.3, cycles = 2)
c.layer("Wave", ["upperarm_r"], start = .2)
f.clip("Walk", loop = True).walk(1.3, cycles = 2)
g = f.clip("Grab", 1.2)
g.use(clip = "Idle")
g.reach("hand_r", (-.2, -.35, 1.2), start = .2, end = 1, fade = .2)
g.reach("hand_l", (.2, -2, 1.2), start = .2, end = 1, fade = .2)
f.clip("Go").walk(1.3, cycles = 2, travel = True)
r = f.clip("Root")
r.use(clip = "Go")
r.root_motion()
s = f.clip("Spot")
s.use(clip = "Root")
s.in_place()
f.clip("Other", loop = True).use(clip = "Walk").mirror()
"#).remove(0);
    let at = |c: &str, b: &str, i: usize| globals(&f.joints, &f.clip(c).unwrap().frames[i])[f.joint(b).unwrap()].t;
    let end = |c: &str| f.clip(c).unwrap().frames.len() - 1;
    // Held feet do not move while the body does; both arms come down alike.
    assert!((0..=60).all(|i| len(sub(at("Idle", "foot_l", i), at("Idle", "foot_l", 0))) < 1e-3) && at("Idle", "pelvis", 0)[2] - at("Idle", "pelvis", 30)[2] > 0.015);
    let (l, r) = (at("Idle", "hand_l", 0), at("Idle", "hand_r", 0));
    assert!((l[0] + r[0]).abs() < 1e-3 && l[0] < 0.4, "{l:?} {r:?}");
    // Between keys it goes smoothly: slowest at them.
    let lean: Vec<f32> = (0..=30).map(|i| at("Idle", "head", i)[1]).collect();
    assert!((lean[1] - lean[0]).abs() < (lean[16] - lean[15]).abs() * 0.4);
    // The wave is on the arm alone, on top of the walk.
    let up = at("WalkWave", "hand_r", 18);
    assert!(up[2] > at("Walk", "hand_r", 18)[2] + 0.5, "{up:?}");
    assert!((0..=end("Walk")).all(|i| len(sub(at("WalkWave", "foot_l", i), at("Walk", "foot_l", i))) < 1e-4 && len(sub(at("WalkWave", "hand_l", i), at("Walk", "hand_l", i))) < 1e-4));
    assert!(measure(&f, f.clip("WalkWave").unwrap()).ok);
    // A hand is where it was put, and one that cannot be says so.
    assert!(len(sub(at("Grab", "hand_r", 18), [-0.2, -0.35, 1.2])) < 0.006, "{:?}", at("Grab", "hand_r", 18));
    let m = measure(&f, f.clip("Grab").unwrap());
    assert!(m.ok && m.findings.iter().any(|f| f.check == "reach" && f.message.contains("hand_l")), "{m:?}");
    // The root goes as far as the body, straight; on the spot neither goes anywhere.
    let far = at("Go", "pelvis", end("Go"))[1] - at("Go", "pelvis", 0)[1];
    assert!(far < -2. && (at("Root", "root", end("Root"))[1] - far).abs() < 1e-3 && len(sub(at("Root", "pelvis", 20), at("Go", "pelvis", 20))) < 1e-4);
    assert!((0..end("Root")).all(|i| at("Root", "root", i)[0].abs() < 0.025 && at("Root", "root", i + 1)[1] < at("Root", "root", i)[1]));
    assert!(len(at("Spot", "root", end("Spot"))) < 1e-4 && at("Spot", "pelvis", end("Spot"))[1].abs() < 0.05);
    // The other way round.
    let (a, b) = (at("Walk", "foot_l", 5), at("Other", "foot_r", 5));
    assert!((a[0] + b[0]).abs() < 1e-3 && (a[1] - b[1]).abs() < 1e-3 && (a[2] - b[2]).abs() < 1e-3);
}

#[test]
fn doors_figures_and_files() {
    let root = Room::new("figure-files");
    let s = Service::new(Default::default());
    let call = |mut r: Value| { r["root"] = json!(root.to_string_lossy()); s.handle(&r) };
    let text = format!("{BODY}{}", r#"
d = Figure("SK_Door")
d.bone("root")
d.bone("hinge", "root", at = (-.45, 0, 0))
d.add(solid.box((.9, .04, 2), at = (0, 0, 1)), "Oak", bone = "hinge")
o = d.clip("Open", 1)
o.keys("hinge", [(0, (0, 0, 0), "stop"), (.8, (0, 0, 90)), (1, (0, 0, 90))])
d.clip("Close").use(clip = "Open").reverse()
f = Figure("SK_One")
f.skeleton("biped", fingers = False)
body(f)
f.face("Smile", [("head+.03,-.1,.05", .05, (.01, 0, .01))], both = True)
f.done(lods = [.4])
c = f.clip("Walk", loop = True)
c.walk(1.3)
c.face("Smile", [(0, 0), (.4, 1)])
"#);
    std::fs::write(root.join("a.star"), &text).unwrap();
    let a = call(json!({"op": "build", "recipe": "a.star"}));
    assert!(a["ok"] == true && a["failed"] == 0 && a["figures"].as_array().unwrap().len() == 2, "{a}");
    // Asked again, nothing is made again; another clip leaves the body as it was.
    assert_eq!(call(json!({"op": "build", "recipe": "a.star"}))["figures"][1]["cached"], true);
    let a = call(json!({"op": "export", "recipe": "a.star", "dir": "out"}));
    assert_eq!(a["ok"], true, "{a}");
    let m: Value = serde_json::from_slice(&std::fs::read(root.join("out/manifest.json")).unwrap()).unwrap();
    assert!(m["figures"][1]["clips"][0]["ground_speed"].as_f64().is_some_and(|x| (x - 1.3).abs() < 0.05) && root.join("out/SK_One_LOD1.glb").exists(), "{m}");
    // What was written reads back as what was made, and the same bytes each time.
    let bytes = std::fs::read(root.join("out/SK_One.glb")).unwrap();
    let own = made(None, text.strip_prefix(BODY).unwrap()).remove(1);
    assert!(relay_art::rig::glb::write(&own) == bytes, "the same recipe, the same bytes");
    let back = Figure::read(&bytes, "SK_One").unwrap();
    assert!(back.joints.len() == own.joints.len() && back.mesh.faces() == own.mesh.faces() && back.morphs.len() == 1 && back.loose == 0);
    let (a, b) = (own.clip("Walk").unwrap(), back.clip("Walk").unwrap());
    assert_eq!(a.frames.len(), b.frames.len());
    for i in [0, 7, a.frames.len() - 1] {
        let (p, q) = (globals(&own.joints, &a.frames[i]), globals(&back.joints, &b.frames[i]));
        for (j, x) in own.joints.iter().zip(&p) {
            assert!(len(sub(x.t, q[back.joint(&j.name).unwrap()].t)) < 1e-3, "{} in frame {i}", j.name);
        }
    }
    let door = Figure::read(&std::fs::read(root.join("out/SK_Door.glb")).unwrap(), "d").unwrap();
    let open = door.posed(door.clip("Open").unwrap().frames.last().unwrap(), &[]);
    // Turned about its hinge: it stands out behind the wall, as wide as it was.
    let (lo, hi) = open.iter().fold(([9f32; 2], [-9f32; 2]), |(l, h), p| ([l[0].min(p[0]), l[1].min(p[1])], [h[0].max(p[0]), h[1].max(p[1])]));
    assert!((lo[0] + 0.47).abs() < 0.01 && (hi[0] + 0.43).abs() < 0.01 && (hi[1] - 0.9).abs() < 0.01, "{lo:?} {hi:?}");
    let a = call(json!({"op": "film", "path": "a.star", "figure": "SK_One", "clip": "Walk", "frames": 3, "size": 96}));
    assert_eq!(a["ok"], true, "{a}");
    let a = call(json!({"op": "view", "recipe": "a.star", "asset": "SK_One"}));
    assert!(a["ok"] == false && a.to_string().contains("film"), "{a}");
}

#[test]
fn what_is_wrong_is_said_with_what_would_be_right() {
    let head = "f = Figure('SK_X')\nf.skeleton('biped')\nf.cap('pelvis', 'head', .1)\n";
    for (text, says) in [
        ("f = Figure('SK_X')\nf.skeleton('bipd')\n", "did you mean \"biped\"?"),
        (&format!("{head}f.cap('thigh_l', 'calff_l', .1)\n"), "did you mean calf_l?"),
        (&format!("{head}f.wear('Shirt', ['spin'])\n"), "did you mean spine?"),
        (&format!("{head}f.wear('Shirt', ['hand_l'])\n"), "covers no skin"),
        (&format!("{head}f.clip('A').key(0, 'head', rot = (1, 0, 0))\n"), "how long"),
        (&format!("{head}f.clip('A', 1).key(2, 'head', rot = (1, 0, 0))\n"), "outside the clip"),
        (&format!("{head}f.clip('A', 1).pose(0, {{'head': (0, 0, 9)}}, both = True)\n"), "says its side"),
        (&format!("{head}f.clip('A').walk(30)\n"), "walk slower"),
        (&format!("{head}f.clip('A', 1).layer('Wave')\n"), "no clip named Wave"),
        (&format!("{head}f.clip('A', 1).face('Smile', 1)\n"), "no face shape named Smile"),
        ("f = Figure('SK_X')\nf.bone('root')\nf.wear('Shirt', ['root'])\n", "needs a body"),
        ("f = Figure('SK_X')\nf.bone('root')\nf.clip('A').walk(1)\n", "foot_l"),
        (&format!("{head}f.skeleton('biped')\n"), "already has bones"),
    ] {
        let e = fault(text);
        assert!(e.contains(says) && e.contains("t.star:"), "{e}\nwanted: {says}");
    }
}

/// What an agent copies out of `art_spec` works as it stands, with nothing to fix.
#[test]
fn the_examples_an_agent_reads_build() {
    let s = Service::new(Default::default());
    let root = Room::new("spec");
    let shown = ["start", "solids", "sculpt", "figures", "armour", "clips", "acting", "physics", "forge"];
    let (mut all, mut said_so) = (0, Vec::new());
    for topic in relay_art::spec::TOPICS.replace(" or ", ", ").split(", ").map(str::trim) {
        let text = relay_art::spec::topic(topic).unwrap();
        assert!(text.contains("```") || !shown.contains(&topic), "{topic} has no example");
        // A material named in passing is copied as an example is.
        for name in text.split("tex.like(\"").skip(1).filter_map(|t| t.split('"').next()) {
            if let Err(e) = relay_art::eval("t.star", &format!("tex.like({name:?})\n")) { said_so.push(format!("{topic}: {e}")) }
        }
        for code in text.split("```").skip(1).step_by(2) {
            all += 1;
            // A castle and a wood are minutes to build, and have tests of their own: of those the text is read.
            if !shown.contains(&topic) {
                if let Err(e) = relay_art::eval("t.star", code) { said_so.push(format!("{topic}: {e}")) }
                continue;
            }
            std::fs::write(root.join("a.star"), code).unwrap();
            let v = s.handle(&json!({"op": "build", "recipe": "a.star", "root": &*root}));
            assert_eq!(v["ok"], true, "{topic}: {v}");
            let said = v.to_string();
            assert!(!said.contains("\"severity\"") && !said.contains("\"failures\":[{"), "{topic}: {said}");
        }
    }
    assert!(said_so.is_empty(), "{said_so:#?}");
    assert!(all > 18, "{all}");
    assert!(relay_art::spec::TOPICS.replace(" or ", ", ").split(", ").all(|t| relay_art::spec::topic(t.trim()).is_some()));
}
