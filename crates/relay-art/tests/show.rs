//! What an agent shows the person: the files the window's Viewport tab reads.

use relay_art::service::Service;
use relay_solid::studio::Model;
use serde_json::{json, Value};
use std::path::{Path, PathBuf};

const CRATE: &str = r#"
a = Asset("SM_Crate")
a.box((0.6, 0.4, 0.04), (0, 0, 0.02), "Oak")
for x in [-0.27, 0.27]:
    a.box((0.04, 0.4, 0.3), (x, 0, 0.19), "Oak")
a.box((0.1, 0.02, 0.1), (0, -0.21, 0.2), "Gold")
a.done()

b = Asset("SM_Pole")
b.box((0.1, 0.1, 2.0), (0, 0, 1.0), "BlackSteel")
b.done()
"#;

struct Tree(PathBuf, Service);

impl Tree {
    fn new(tag: &str) -> Tree {
        let d = std::env::temp_dir().join(format!("relay-art-show-{tag}-{}", std::process::id()));
        let _ = std::fs::remove_dir_all(&d);
        std::fs::create_dir_all(d.join("art")).unwrap();
        let t = Tree(d.canonicalize().unwrap(), Service::new(Default::default()));
        t.put("art/crate.star", CRATE);
        t
    }

    fn put(&self, rel: &str, text: impl AsRef<[u8]>) {
        std::fs::write(self.0.join(rel), text).unwrap();
    }

    fn call(&self, mut req: Value) -> Value {
        req["root"] = json!(self.0);
        self.1.handle(&req)
    }

    fn show(&self, mut req: Value) -> Value {
        req["op"] = json!("show");
        let a = self.call(req);
        assert_eq!(a["ok"], true, "{a}");
        a
    }

    /// Why a call was refused.
    fn refused(&self, mut req: Value) -> String {
        req["op"] = json!("show");
        let a = self.call(req);
        assert_eq!(a["ok"], false, "{a}");
        a["error"]["message"].as_str().unwrap().to_string()
    }

    fn steps(&self) -> Vec<Value> {
        let state: Value = serde_json::from_slice(&std::fs::read(self.0.join(".relay-art/viewport/state.json")).unwrap()).unwrap();
        state["steps"].as_array().unwrap().clone()
    }

    fn model(&self, file: &Value) -> Model {
        Model::read(&std::fs::read(self.0.join(".relay-art/viewport").join(file.as_str().unwrap())).unwrap(), &|_| None).unwrap()
    }
}

impl Drop for Tree {
    fn drop(&mut self) {
        let _ = std::fs::remove_dir_all(&self.0);
    }
}

fn near(a: [f32; 3], b: [f32; 3]) -> bool {
    a.iter().zip(b).all(|(a, b)| (a - b).abs() < 1e-3)
}

fn glbs(root: &Path) -> usize {
    std::fs::read_dir(root.join(".relay-art/viewport")).unwrap().flatten().filter(|e| e.path().extension().is_some_and(|x| x == "glb")).count()
}

#[test]
fn an_asset_is_shown_by_its_parts_and_their_lines() {
    let t = Tree::new("asset");
    let a = t.show(json!({"path": "./art/crate.star", "of": "SM_Crate", "note": "  Two   sides ", "turn": 20, "at": [0.1, 0.2, 0.3], "pins": [{"on": "Gold box", "text": "The lock"}, {"at": [0, 0, 0.04], "text": "Floor"}]}));
    assert_eq!((&a["shown"], &a["step"]), (&json!("SM_Crate"), &json!(1)));
    assert!(a.to_string().len() < 200, "{a}");
    let step = &t.steps()[0];
    assert_eq!((&step["note"], &step["from"]), (&json!("Two sides"), &json!({"path": "art/crate.star", "of": ["SM_Crate"]})));
    // Y up, as the file is.
    let at: Vec<f64> = step["camera"]["at"].as_array().unwrap().iter().map(|n| (n.as_f64().unwrap() * 1e3).round() / 1e3).collect();
    assert_eq!(at, [0.1, 0.3, -0.2]);
    assert_eq!(step["pins"][0]["part"], "Gold box");
    let model = t.model(&step["file"]);
    let parts: Vec<_> = model.parts().iter().map(|p| (p.name.as_str(), p.from.as_str(), p.material.as_str())).collect();
    assert_eq!(parts, [("Oak box", "line 3", "Oak"), ("Oak box 2", "line 5", "Oak"), ("Gold box", "line 6", "Gold")]);
    assert_eq!(model.bounds().1[1], 0.34);
    // Nothing of it is for git.
    assert_eq!(std::fs::read_to_string(t.0.join(".relay-art/viewport/.gitignore")).unwrap(), "*\n");
}

#[test]
fn a_recipe_is_shown_side_by_side_or_as_it_places_things() {
    let t = Tree::new("scene");
    t.show(json!({"path": "art/crate.star"}));
    let model = t.model(&t.steps()[0]["file"]);
    let names: Vec<_> = model.parts().iter().map(|p| p.name.as_str()).collect();
    assert_eq!(names, ["SM_Crate", "SM_Pole"]);
    // Apart, on one floor, and each knows where it was put.
    let (a, b) = (&model.parts()[0], &model.parts()[1]);
    assert!(a.high[0] < b.low[0] && a.low[1].abs() < 1e-4 && b.low[1].abs() < 1e-4, "{a:?} {b:?}");
    assert!(near([a.low[0] - a.put[0], a.low[1] - a.put[1], a.low[2] - a.put[2]], [-0.3, 0., -0.2]), "{a:?}");
    t.put("art/room.star", format!("{CRATE}\nput(\"SM_Pole\", (3, 1, 0))\nput(\"SM_Crate\", (0, 0, 0), rot=(0, 0, 90))\nput(\"SM_Pole\", (-3, 1, 0))\n"));
    t.show(json!({"path": "art/room.star"}));
    let model = t.model(&t.steps()[1]["file"]);
    let find = |n: &str| model.parts().iter().find(|p| p.name == n).unwrap_or_else(|| panic!("{n}: {:?}", model.parts()));
    assert!(near(find("SM_Pole").low, [2.95, 0., -1.05]) && near(find("SM_Pole 2").low, [-3.05, 0., -1.05]));
    assert!(near(find("SM_Crate").high, [0.22, 0.34, 0.3]), "{:?}", find("SM_Crate"));
    assert_eq!(find("SM_Pole 2").from, "line 15");
}

#[test]
fn what_is_shown_follows_its_recipe_and_the_same_thing_is_no_new_step() {
    let t = Tree::new("follow");
    let a = t.call(json!({"op": "build", "recipe": "art/crate.star"}));
    assert!(a.get("viewport").is_none(), "nothing is shown yet: {a}");
    t.show(json!({"path": "art/crate.star", "of": "SM_Crate"}));
    let first = t.steps()[0]["file"].clone();
    let again = t.show(json!({"path": "art/crate.star", "of": ["SM_Crate"]}));
    assert_eq!((&again["unchanged"], &again["step"]), (&json!(true), &json!(1)));
    assert_eq!(t.call(json!({"op": "build", "recipe": "art/crate.star"})).get("viewport"), None);
    // Said anew, it is the same step.
    t.show(json!({"path": "art/crate.star", "of": "SM_Crate", "note": "Look here"}));
    assert_eq!((t.steps().len(), &t.steps()[0]["note"]), (1, &json!("Look here")));
    t.put("art/crate.star", CRATE.replace("0.6, 0.4", "0.6, 0.5"));
    assert_eq!(t.call(json!({"op": "build", "recipe": "art/crate.star"}))["viewport"], "updated");
    let step = t.steps().pop().unwrap();
    assert_eq!((t.steps().len(), &step["before"], &step["note"]), (1, &first, &json!("Look here")));
    assert!(step["file"] != first);
    // One that does not build leaves what is there; so does another recipe.
    t.put("art/crate.star", "a = Asset(");
    assert_eq!(t.call(json!({"op": "build", "recipe": "art/crate.star"}))["ok"], false);
    assert_eq!(t.steps()[0], step);
    t.put("art/crate.star", CRATE.replace("Gold", "Brass"));
    let a = t.show(json!({"path": "art/crate.star", "of": "SM_Crate", "before": true}));
    assert_eq!(a["step"], 2);
    let last = t.steps().pop().unwrap();
    assert_eq!((&last["before"], &last["compare"]), (&step["file"], &json!(true)));
}

#[test]
fn only_the_last_few_stay() {
    let t = Tree::new("few");
    for i in 0..11 {
        t.put("art/crate.star", CRATE.replace("0.6, 0.4", &format!("0.6, {}", 0.4 + 0.01 * i as f32)));
        t.show(json!({"path": "art/crate.star", "of": "SM_Crate"}));
        // As if a minute had gone by.
        for e in std::fs::read_dir(t.0.join(".relay-art/viewport")).unwrap().flatten() {
            let f = std::fs::File::options().append(true).open(e.path()).unwrap();
            f.set_modified(std::time::SystemTime::now() - std::time::Duration::from_secs(100)).unwrap();
        }
    }
    let ids: Vec<u64> = t.steps().iter().map(|s| s["id"].as_u64().unwrap()).collect();
    assert_eq!(ids, (4..=11).collect::<Vec<_>>());
    // Theirs, and what the oldest was before.
    assert_eq!(glbs(&t.0), 9);
}

const DOORS: &str = r#"
def door(name, side):
    d = Figure(name)
    d.bone("root")
    d.bone("hinge", "root", at=(side, 0, 0))
    d.add(solid.box((.9, .04, 2), at=(0, 0, 1)), "Oak", bone="hinge")
    d.add(solid.ball(.04, at=(-side * .9, -.04, 1)), "Gold", bone="hinge")
    d.done()
    d.clip("Open", 1).keys("hinge", [(0, (0, 0, 0)), (1, (0, 0, 90))])
door("SK_Left", -.45)
door("SK_Right", .45)
"#;

#[test]
fn a_figure_keeps_its_bones_and_its_clips() {
    let t = Tree::new("figure");
    t.put("art/doors.star", DOORS);
    let a = t.show(json!({"path": "art/doors.star", "of": "SK_Left", "clip": "open", "pins": [{"on": "hinge", "text": "It opens"}, {"on": "Gold", "text": "The knob"}]}));
    assert!(a.get("clips").is_none(), "they were asked for by name: {a}");
    let step = t.steps().pop().unwrap();
    assert_eq!((&step["clip"], &step["pins"][1]["part"]), (&json!("Open"), &json!("Gold")));
    let model = t.model(&step["file"]);
    assert_eq!(model.parts().iter().map(|p| (p.name.as_str(), p.from.as_str())).collect::<Vec<_>>(), [("Oak", "line 6"), ("Gold", "line 7")]);
    assert_eq!(step["pins"][0]["part"], "hinge");
    let hinge = model.bone("hinge", [0., 0., 1.]).unwrap();
    // On the front of the door it carries, at its middle, though its knob has more corners than all the rest.
    assert!(hinge[0].abs() < 0.03 && (hinge[1] - 1.).abs() < 0.03 && (hinge[2] - 0.02).abs() < 1e-3, "{hinge:?}");
    assert_eq!(model.bones().collect::<Vec<_>>(), ["root", "hinge"]);
    // Two of them stand apart, and each opens in its own place.
    let a = t.show(json!({"path": "art/doors.star"}));
    assert_eq!(a["clips"], json!(["SK_Left Open", "SK_Right Open"]));
    let model = t.model(&t.steps().pop().unwrap()["file"]);
    let (l, r) = (&model.parts()[0], &model.parts()[1]);
    assert_eq!((l.name.as_str(), r.name.as_str()), ("SK_Left", "SK_Right"));
    assert!(l.high[0] < r.low[0]);
    let mut studio = relay_solid::studio::Studio::new();
    let mut view = relay_solid::studio::View::new(relay_solid::studio::Eye { turn: 0., tilt: 0., far: 5., at: [0.; 3], flat: false });
    let shut = studio.room(&model, &view);
    view.pose = Some((1, 1.));
    let open = studio.room(&model, &view);
    // The right one's hinge is on its right: open, it reaches as far back or forth as it was wide.
    assert!((shut.0[0] - open.0[0]).abs() < 1e-3 && open.1[2] - open.0[2] > 0.8, "{shut:?} {open:?}");
}

#[test]
fn a_wrong_name_says_the_right_one() {
    let t = Tree::new("names");
    let p = "art/crate.star";
    assert!(t.refused(json!({"path": p, "off": "SM_Crate"})).contains("\"of\""));
    assert!(t.refused(json!({"path": p, "of": "SM_Crat"})).contains("SM_Crate"));
    assert!(t.refused(json!({"path": p, "of": "SM_Crate", "pins": [{"on": "Gold bax", "text": "x"}]})).contains("\"Gold box\""));
    assert!(t.refused(json!({"path": p, "of": "SM_Crate", "clip": "Walk"})).contains("no clips"));
    assert!(t.refused(json!({"path": p, "overlay": "wires"})).contains("\"wire\""));
    assert!(t.refused(json!({"path": p, "at": [1, 2]})).contains("[x, y, z]"));
    assert!(t.refused(json!({"path": p, "pins": [{"text": "where?"}]})).contains("\"on\""));
    assert!(t.refused(json!({"path": p, "reference": p})).contains("not a PNG"));
    assert!(t.refused(json!({"path": p, "reference": "../ref.png"})).contains("worktree"));
    assert!(t.refused(json!({"path": "art/none.star"})).contains("art/none.star"));
    assert!(t.refused(json!({"path": "art/crate.obj"})).contains(".glb"));
    assert!(t.refused(json!({"of": "SM_Crate"})).contains("path"));
    t.put("art/none.star", "x = 1\n");
    assert!(t.refused(json!({"path": "art/none.star"})).contains("nothing to show"));
    t.put("art/bad.glb", b"glTF\x02\0\0\0");
    t.refused(json!({"path": "art/bad.glb"}));
    // A refusal shows nothing, and an odd state file is no reason to fail.
    assert!(!t.0.join(".relay-art/viewport/state.json").exists());
    std::fs::create_dir_all(t.0.join(".relay-art/viewport")).unwrap();
    t.put(".relay-art/viewport/state.json", "{\"steps\": 4}");
    t.show(json!({"path": p, "zoom": 1e300, "tilt": -400, "time": -3, "title": "x".repeat(500)}));
    let step = &t.steps()[0];
    assert!(step["title"].as_str().unwrap().chars().count() == 80 && step["camera"]["zoom"] == 200.0, "{step}");
}

#[test]
fn a_file_is_shown_with_the_look_its_names_say() {
    let t = Tree::new("file");
    let a = t.call(json!({"op": "export", "recipe": "art/crate.star", "dir": "out", "assets": ["SM_Crate"]}));
    assert_eq!(a["ok"], true, "{a}");
    t.show(json!({"path": "out/SM_Crate.glb", "reference": null}));
    let step = t.steps().pop().unwrap();
    let bytes = std::fs::read(t.0.join(".relay-art/viewport").join(step["file"].as_str().unwrap())).unwrap();
    let long = u32::from_le_bytes(bytes[12..16].try_into().unwrap()) as usize;
    let doc: Value = serde_json::from_slice(&bytes[20..20 + long]).unwrap();
    let gold = doc["materials"].as_array().unwrap().iter().find(|m| m["name"] == "Gold").unwrap();
    assert_eq!(gold["pbrMetallicRoughness"]["metallicFactor"], 1.0);
    assert!(!doc.to_string().contains("COLOR_0"), "wear and dirt are no colour");
    // Written again by an export, it is the new one.
    t.put("art/crate.star", CRATE.replace("0.6, 0.4", "0.7, 0.4"));
    assert_eq!(t.call(json!({"op": "export", "recipe": "art/crate.star", "dir": "out", "assets": ["SM_Crate"]}))["viewport"], "updated");
}
