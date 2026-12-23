use relay_art::service::Service;
use serde_json::{json, Value};
use std::path::PathBuf;

fn worktree(tag: &str) -> PathBuf {
    let d = std::env::temp_dir().join(format!("relay-art-svc-{tag}-{}", std::process::id()));
    let _ = std::fs::remove_dir_all(&d);
    std::fs::create_dir_all(d.join("art")).unwrap();
    std::fs::write(d.join("art/home.star"), include_str!("../recipes/home.star")).unwrap();
    std::fs::write(d.join("art.toml"), include_str!("../recipes/art.toml")).unwrap();
    d.canonicalize().unwrap()
}

fn call(s: &Service, root: &std::path::Path, mut req: Value) -> Value {
    req["root"] = json!(root.to_string_lossy());
    s.handle(&req)
}

#[test]
fn paths_stay_inside_the_worktree() {
    let root = worktree("paths");
    let s = Service::new(Default::default());
    for bad in ["/etc/passwd", "../outside.star", "art/../../x.star"] {
        let a = call(&s, &root, json!({"op": "build", "recipe": bad}));
        assert_eq!(a["ok"], false, "{bad}: {a}");
    }
    let a = call(&s, &root, json!({"op": "export", "recipe": "art/home.star", "dir": "../escape"}));
    assert_eq!(a["ok"], false);
    assert!(!root.parent().unwrap().join("escape").exists());
    let a = s.handle(&json!({"op": "build", "recipe": "art/home.star", "root": "relative"}));
    assert_eq!(a["ok"], false);
}

#[test]
fn build_query_view_export() {
    let root = worktree("flow");
    let s = Service::new(Default::default());
    let a = call(&s, &root, json!({"op": "build", "recipe": "art/home.star"}));
    assert_eq!(a["ok"], true, "{a}");
    assert_eq!(a["failed"], 0, "{a}");
    assert_eq!(a["assets"].as_array().unwrap().len(), 22);
    // The room as game-test places it: nothing floats or leaves the room; the crossings it finds
    // (a lever inside the tap body, door leaves at their hinge pins) are listed for a person.
    let a = call(&s, &root, json!({"op": "query", "recipe": "art/home.star", "q": {"layout": true}}));
    assert_eq!(a["placed"], 31, "{a}");
    for f in a["findings"].as_array().unwrap() {
        assert_eq!(f["kind"], "intersecting", "{f}");
    }
    let a = call(&s, &root, json!({"op": "view", "recipe": "art/home.star", "asset": "SM_Tap", "overlay": "dirt", "size": 256}));
    assert_eq!(a["ok"], true, "{a}");
    let png = std::fs::read(root.join(a["path"].as_str().unwrap())).unwrap();
    assert_eq!(&png[1..4], b"PNG");
    assert_eq!(a["panes"].as_array().unwrap().len(), 4);
    let a = call(&s, &root, json!({"op": "export", "recipe": "art/home.star", "dir": "Content/Art", "assets": ["SM_Knob", "SM_Tap"]}));
    assert_eq!(a["ok"], true, "{a}");
    let m: Value = serde_json::from_slice(&std::fs::read(root.join("Content/Art/manifest.json")).unwrap()).unwrap();
    assert_eq!(m["assets"].as_array().unwrap().len(), 2);
    assert!(root.join("Content/Art/SM_Knob.glb").exists());
}

#[test]
fn export_writes_nothing_when_a_check_fails() {
    let root = worktree("refuse");
    std::fs::write(root.join("art/bad.star"), "a = Asset('SM_Knob')\nfor i in range(200):\n    a.lathe([(0, 0), (.02, 0), (.02, .03), (0, .03)], 'Steel', at = (i * .05, 0, 0), seg = 64)\na.done()\nb = Asset('SM_Fine')\nb.box((.1, .1, .1))\nb.done()\n").unwrap();
    let s = Service::new(Default::default());
    let a = call(&s, &root, json!({"op": "export", "recipe": "art/bad.star", "dir": "out"}));
    assert_eq!(a["ok"], false, "{a}");
    assert!(!root.join("out/SM_Fine.glb").exists(), "all or nothing");
}

#[test]
fn diff_names_what_changed() {
    let root = worktree("diff");
    let src = std::fs::read_to_string(root.join("art/home.star")).unwrap();
    std::fs::write(root.join("art/home2.star"), src.replace("a.box((.004, .034, .012), (0, 0, .026), \"Steel\", bev = .0012)", "a.box((.004, .040, .012), (0, 0, .026), \"Steel\", bev = .0012)")).unwrap();
    let s = Service::new(Default::default());
    let a = call(&s, &root, json!({"op": "diff", "a": "art/home.star", "b": "art/home2.star", "picture": true, "size": 256}));
    assert_eq!(a["ok"], true, "{a}");
    let rows = a["changed"].as_array().unwrap();
    assert_eq!(rows.len(), 1, "{a}");
    assert_eq!(rows[0]["asset"], "SM_Knob");
    assert!(a["picture"]["changed_pixels"].as_f64().unwrap() > 0.);
}

#[test]
fn mcp_lists_its_tools_and_maps_calls() {
    let t = relay_art::mcp::tools();
    assert_eq!(t.len(), 19);
    assert_eq!(relay_art::mcp::request("art_effect", &json!({"kind": "smoke"}), "/w").unwrap()["op"], "effect");
    let r = relay_art::mcp::request("art_query", &json!({"recipe": "a.star", "q": {"bbox": "SM_X"}}), "/w").unwrap();
    assert_eq!((r["op"].as_str(), r["root"].as_str()), (Some("query"), Some("/w")));
    assert!(relay_art::mcp::request("blender_render", &json!({}), "/w").is_none());
}

#[test]
fn a_name_the_recipe_does_not_have_is_an_error() {
    let root = worktree("names");
    let s = Service::new(Default::default());
    let a = call(&s, &root, json!({"op": "build", "recipe": "art/home.star", "assets": ["SM_Tapp"]}));
    assert_eq!(a["ok"], false, "{a}");
    let message = a["error"]["message"].as_str().unwrap();
    assert!(message.contains("SM_Tapp") && message.contains("SM_Tap,"), "{message}");
    let a = call(&s, &root, json!({"op": "export", "recipe": "art/home.star", "dir": "out", "assets": ["SM_Tapp"]}));
    assert_eq!(a["ok"], false, "{a}");
    assert!(!root.join("out/manifest.json").exists());
}

#[test]
fn a_partial_export_keeps_the_manifest_whole_and_a_full_one_removes_what_it_no_longer_makes() {
    let root = worktree("manifest");
    let s = Service::new(Default::default());
    let count = |root: &std::path::Path| serde_json::from_slice::<Value>(&std::fs::read(root.join("out/manifest.json")).unwrap()).unwrap()["assets"].as_array().unwrap().len();
    assert_eq!(call(&s, &root, json!({"op": "export", "recipe": "art/home.star", "dir": "out"}))["ok"], true);
    assert_eq!(count(&root), 22);
    let a = call(&s, &root, json!({"op": "export", "recipe": "art/home.star", "dir": "out", "assets": ["SM_Tap"]}));
    assert_eq!(a["ok"], true, "{a}");
    assert_eq!(count(&root), 22, "the other 21 are still there and still listed");
    // An asset renamed: its old file goes with the next whole export, and nothing else does.
    let src = std::fs::read_to_string(root.join("art/home.star")).unwrap();
    std::fs::write(root.join("art/home.star"), src.replace("\"SM_KShelf\"", "\"SM_KShelfWide\"")).unwrap();
    let a = call(&s, &root, json!({"op": "export", "recipe": "art/home.star", "dir": "out"}));
    assert_eq!(a["removed"], json!(["SM_KShelf.glb"]), "{a}");
    assert!(!root.join("out/SM_KShelf.glb").exists() && root.join("out/SM_KShelfWide.glb").exists());
    assert_eq!(count(&root), 22);
    let left: Vec<_> = std::fs::read_dir(root.join("out")).unwrap().flatten().filter(|e| e.file_name().to_string_lossy().ends_with(".tmp")).collect();
    assert!(left.is_empty());
}

#[test]
fn a_recipe_that_never_ends_is_stopped() {
    let root = worktree("loop");
    std::fs::write(root.join("art/loop.star"), "x = 0\nfor i in range(1000000000):\n    x = i\n").unwrap();
    let s = Service::new(Default::default());
    let a = call(&s, &root, json!({"op": "build", "recipe": "art/loop.star"}));
    assert_eq!(a["ok"], false, "{a}");
    assert_eq!(a["error"]["at"]["line"], 3, "{a}");
    assert!(a["error"]["message"].as_str().unwrap().contains("never ends"), "{a}");
}

#[test]
fn ping_says_which_build_answers() {
    let a = Service::new(Default::default()).handle(&json!({"op": "ping"}));
    assert_eq!(a["version"], env!("CARGO_PKG_VERSION"));
    assert_eq!(a["engine"], relay_art::cache::ENGINE_VERSION);
    assert_eq!(a["stale"], false);
}

#[test]
fn a_long_strip_is_drawn_smaller_rather_than_too_large() {
    let root = worktree("film");
    std::fs::write(root.join("art/guy.star"), "f = Figure('SK_A')\nf.human(tris=6000)\nf.clip('Walk', loop=True).walk(1.3)\n").unwrap();
    let s = Service::new(Default::default());
    let a = call(&s, &root, json!({"op": "film", "path": "art/guy.star", "clip": "Walk", "frames": 32, "size": 1024, "views": ["front", "side", "top", "back"]}));
    assert_eq!(a["ok"], true, "{a}");
    let (w, h) = (a["width"].as_u64().unwrap(), a["height"].as_u64().unwrap());
    assert!(w * h <= 8_500_000 && w.max(h) <= 8000, "{w} x {h}");
    assert!(a["size"].as_u64().unwrap() < 1024 && a["note"].is_string(), "{a}");
    let a = call(&s, &root, json!({"op": "film", "path": "art/guy.star", "clip": "Walk", "views": ["front", "side", "top", "back", "solid", "90", "45"]}));
    assert_eq!(a["ok"], false, "{a}");
}

#[test]
fn a_worktree_outside_the_sessions_write_roots_is_refused() {
    let root = worktree("roots");
    let other = worktree("roots-other");
    let s = Service::new(Default::default());
    let a = call(&s, &root, json!({"op": "export", "recipe": "art/home.star", "dir": "out", "write_roots": [other.to_string_lossy()]}));
    assert_eq!(a["ok"], false, "{a}");
    assert!(!root.join("out").exists());
    let a = call(&s, &root, json!({"op": "build", "recipe": "art/home.star", "assets": ["SM_Tap"], "write_roots": [root.parent().unwrap().to_string_lossy()]}));
    assert_eq!(a["ok"], true, "{a}");
}

/// A box with a name the checks refuse, one that is right, and a figure whose clip jumps.
const BAD: &str = "a = Asset('Crate')\na.box((.1, .1, .1))\na.done()\nb = Asset('SM_Fine')\nb.box((.1, .1, .1))\nb.done()\n\
    d = Figure('SK_D')\nd.bone('root')\nd.bone('lid', 'root', at=(0, 0, .5))\nd.add(solid.box((1, 1, .1)), 'Oak', at='lid')\nd.done()\n\
    d.clip('Open', 1).keys('lid', [(0, (0, 0, 0)), (.5, (0, 0, 0)), (.53, (0, 0, 80)), (1, (0, 0, 80))])\n";

#[test]
fn a_failing_check_is_exported_only_by_name_and_with_a_reason() {
    let root = worktree("accept");
    std::fs::write(root.join("art/bad.star"), BAD).unwrap();
    let s = Service::new(Default::default());
    let export = |more: Value| {
        let mut r = json!({"op": "export", "recipe": "art/bad.star", "dir": "out"});
        more.as_object().unwrap().iter().for_each(|(k, v)| r[k] = v.clone());
        call(&s, &root, r)
    };
    let checks = |a: &Value| a["failed"].as_array().unwrap().iter().map(|f| f["check"].as_str().unwrap().to_string()).collect::<Vec<_>>();
    let a = export(json!({}));
    assert_eq!((a["ok"].as_bool(), checks(&a)), (Some(false), vec!["jump".to_string(), "name".into()]), "{a}");
    assert!(a["failed"][0]["name"] == "SK_D" && a["failed"][0]["clip"] == "Open" && a["failed"][0]["fix"].is_string(), "{a}");
    // What waived everything says what to send instead.
    let a = export(json!({"force": true}));
    let message = a["error"]["message"].as_str().unwrap();
    assert!(a["ok"] == false && message.starts_with("force no longer") && message.contains(r#"accept=[{"check":"jump","of":"Open","why""#), "{a}");
    let jump = json!({"check": "jump", "why": "the lid is thrown open by the blast, in one frame"});
    let a = export(json!({"accept": [jump], "force": true}));
    assert_eq!(checks(&a), ["name"], "only what is left: {a}");
    assert!(!root.join("out").exists(), "all or nothing");
    let a = export(json!({"accept": [jump, {"check": "name", "why": "ok"}]}));
    assert!(a["error"]["message"].as_str().unwrap().contains("is no reason"), "{a}");
    for engine in ["godot", "unreal"] {
        let a = export(json!({"engine": engine, "accept": [jump, {"check": "name", "of": "Crate", "why": "the level's own script looks for this name"}, {"check": "poke", "why": "the lid hides what is under it"}]}));
        assert_eq!(a["ok"], true, "{a}");
        assert!(a["accepted"][0].as_str().unwrap().starts_with("SK_D Open: jump: lid jumps") && a["accept_met_nothing"].as_array().unwrap().len() == 1, "{a}");
    }
    let read = |p: &str| serde_json::from_slice::<Value>(&std::fs::read(root.join(p)).unwrap()).unwrap();
    let m = read("out/manifest.json");
    assert_eq!(m["assets"][0]["accepted"][0]["why"], "the level's own script looks for this name", "{m}");
    assert!(m["assets"][1]["accepted"].is_null() && m["figures"][0]["accepted"][0]["check"] == "jump", "{m}");
    let kept = read(relay_art::accept::RECORD);
    assert_eq!(kept["accepted"].as_array().unwrap().len(), 2, "{kept}");
    // It passes now: a later export of that model takes it off the record, and leaves the other's.
    std::fs::write(root.join("art/bad.star"), BAD.replace("(.53,", "(.9,")).unwrap();
    let a = export(json!({"assets": ["SK_D"]}));
    assert_eq!(a["accepted_before_passes_now"], json!(["SK_D Open: jump"]), "{a}");
    assert_eq!(read(relay_art::accept::RECORD)["accepted"].as_array().unwrap().len(), 1);
    std::fs::write(root.join("art/bad.star"), BAD.replace("(.53,", "(.9,").replace("'Crate'", "'SM_Crate'")).unwrap();
    let a = export(json!({"force": true}));
    assert!(a["ok"] == true && a["force"].is_string(), "nothing left to waive: {a}");
    assert!(!root.join(relay_art::accept::RECORD).exists(), "a whole export drops what the recipe no longer makes");
}

#[test]
fn a_build_says_first_what_fails_and_once_where_bodies_are_explained() {
    let root = worktree("first");
    std::fs::write(root.join("art/bad.star"), BAD).unwrap();
    let s = Service::new(Default::default());
    let build = |s: &Service| call(s, &root, json!({"op": "build", "recipe": "art/bad.star"}));
    let a = build(&s);
    let fails = a["fails"].as_array().unwrap();
    assert!(fails.len() == 2 && fails[0].as_str().unwrap().starts_with("SK_D Open: jump: "), "{a}");
    let keys: Vec<&String> = a.as_object().unwrap().keys().collect();
    assert!(keys.iter().position(|k| *k == "fails") < keys.iter().position(|k| *k == "assets"), "{keys:?}");
    assert!(a["skill"].is_null(), "no Unreal here: {a}");
    std::fs::create_dir(root.join("Game")).unwrap();
    std::fs::write(root.join("Game/G.uproject"), "{}").unwrap();
    assert!(build(&s)["skill"].as_str().unwrap().contains("unreal-animation"));
    assert!(build(&s)["skill"].is_null(), "said once");
    let s = Service::new(Default::default());
    let a = call(&s, &root, json!({"op": "build", "recipe": "art/home.star", "assets": ["SM_Tap"]}));
    assert!(a["ok"] == true && a["skill"].is_null(), "nothing moves there: {a}");
}

#[test]
fn two_recipes_share_an_export_folder() {
    let root = worktree("shared");
    let s = Service::new(Default::default());
    let box_of = |name: &str| format!("a = Asset('{name}')\na.box((.2, .2, .2), at=(0, 0, .1), mat='Wood')\na.done()\n");
    std::fs::write(root.join("art/one.star"), box_of("SM_One") + &box_of("SM_Old")).unwrap();
    std::fs::write(root.join("art/two.star"), box_of("SM_Two")).unwrap();
    let export = |r: &str| { let a = call(&s, &root, json!({"op": "export", "recipe": r, "dir": "out"})); assert_eq!(a["ok"], true, "{a}"); a };
    let listed = || -> Vec<(String, String)> {
        let m: Value = serde_json::from_slice(&std::fs::read(root.join("out/manifest.json")).unwrap()).unwrap();
        let mut l: Vec<_> = m["assets"].as_array().unwrap().iter().map(|a| (a["asset"].as_str().unwrap().to_string(), a["recipe"].as_str().or(m["recipe"].as_str()).unwrap().to_string())).collect();
        l.sort();
        l
    };
    let (one, two) = ("art/one.star".to_string(), "art/two.star".to_string());
    export("art/one.star");
    export("art/two.star");
    assert_eq!(listed(), [("SM_Old".into(), one.clone()), ("SM_One".into(), one.clone()), ("SM_Two".into(), two.clone())]);
    // Each takes away what it no longer makes, and nothing of the other's.
    std::fs::write(root.join("art/one.star"), box_of("SM_One")).unwrap();
    assert_eq!(export("art/one.star")["removed"], json!(["SM_Old.glb"]));
    assert_eq!(listed(), [("SM_One".into(), one), ("SM_Two".into(), two)]);
    assert!(root.join("out/SM_Two.glb").exists());
}

#[test]
fn a_picture_takes_things_from_other_recipes() {
    let root = worktree("across");
    let s = Service::new(Default::default());
    std::fs::write(root.join("art/room.star"), "t = Asset('SM_Table')\nt.box((1, .6, .05), at=(0, 0, .7), mat='Leather')\nt.done()\nput(t, (0, 0, 0))\nput(t, (2, 0, 0))\n").unwrap();
    std::fs::write(root.join("art/cup.star"), "c = Asset('SM_Cup')\nc.add(solid.cyl(.04, .1, at=(0, 0, .05)), 'Gold')\nc.done()\n").unwrap();
    let render = |of: Value| call(&s, &root, json!({"op": "render", "path": "art/cup.star", "of": of, "size": 64, "samples": 4}));
    let a = render(json!(["art/room.star", {"of": "art/cup.star", "figure": "SM_Cup", "at": [0, 0, 0.725]}]));
    assert_eq!(a["ok"], true, "{a}");
    let tris = |of: Value| render(of)["tris"].as_u64().unwrap();
    assert_eq!(render(json!([{"of": "SM_Cup", "yaw": 30}]))["ok"], json!(true));
    assert_eq!(a["tris"], json!(2 * tris(json!({"of": "art/room.star", "figure": "SM_Table"})) + tris(json!("SM_Cup"))), "both tables and the cup: {a}");
    // What a name was taken to mean is said as it was drawn.
    assert!(a["notes"].to_string().contains("Leather of SM_Table") && !a["notes"].to_string().contains("#c0c0c0"), "{a}");
}

#[test]
fn a_wrong_word_is_answered_with_the_right_ones() {
    let root = worktree("words");
    let s = Service::new(Default::default());
    let error = |line: &str| {
        std::fs::write(root.join("art/w.star"), format!("f = Figure('SK_A')\nf.human(tris=6000)\n{line}\n")).unwrap();
        call(&s, &root, json!({"op": "build", "recipe": "art/w.star"}))["error"].clone()
    };
    // Not nearly another word: no wrong advice, all it takes instead.
    let e = error("cloth.tabard(.5, on=f, ease=.01)");
    assert!(e["fix"].is_null() && e["message"].as_str().unwrap().contains("it takes h, w, top"), "{e}");
    let e = error("cloth.tabard(.5, on=f, fabirc='silk')");
    assert_eq!(e["fix"], "use `fabric`", "{e}");
    for (line, says) in [("tex.layer(glow=tex.noise('fbm', .01))", "mask=<that field>"), ("tex.layer(glow=['#ff7a1a', tex.noise('fbm', .01)])", "tex.ramp(field")] {
        let e = error(line);
        assert!(e["message"].as_str().unwrap().contains(says), "{e}");
    }
    // A call that is somewhere else: where.
    for (line, fix) in [
        ("a = Asset('SM_A')\na.ball(.1)", "a.add(solid.ball(..), \"Steel\")"), ("a = Asset('SM_A')\na.cylinder(.1)", "solid.cyl(..)"), ("f.walk(1.4)", "f.clip(\"Name\").walk(..)"),
        ("f.cape(1)", "cloth.cape(..)"), ("f.clip('A', 1).plate('helm', 'Steel')", "f.plate(..)"), ("ball(.1)", "use `solid.ball`"), ("f.gripp('hand_r')", "use `grip`"),
    ] {
        let e = error(line);
        assert!(e["fix"].as_str().is_some_and(|f| f.contains(fix)), "{line}: {e}");
    }
    assert!(error("f.zzzzzz()")["message"].as_str().unwrap().contains("; it has "));
    // The same place said both ways.
    assert!(error("f.add(cloth.tabard(.3, on=f, top='chest'), 'Wool')\nf.done()").is_null());
}

/// What an agent types wrong when it traces a picture is answered in words, and one place a little off the picture is still a share.
#[test]
fn a_trace_answers_odd_numbers() {
    let root = worktree("odd-trace");
    std::fs::write(root.join("art/m.star"), "f = Figure('SK_M')\nf.human(tris=4000)\nf.done()\n").unwrap();
    let s = Service::new(Default::default());
    let ask = |more: Value| { let mut q = json!({"op": "trace", "path": "art/m.star", "size": [800, 1000], "camera": {"from": [0, -4, 1], "to": [0, 0, 1], "lens": 50}}); for (k, v) in more.as_object().unwrap() { q[k] = v.clone() } call(&s, &root, q) };
    assert_eq!(ask(json!({}))["ok"], true, "{}", ask(json!({})));
    for bad in [json!({"size": [2000, 1]}), json!({"lens": 0}), json!({"lines": {"a": [[0.1, 0.1], [1e12, 0.5]]}})] { assert_eq!(ask(bad.clone())["ok"], false, "{bad}") }
    let at = |x: f64| ask(json!({"camera": null, "joints": {"head": [0.5, 0.14], "hand_l": [x, 0.5], "hand_r": [0.02, 0.5], "foot_l": [0.6, 0.93], "foot_r": [0.4, 0.93]}}));
    let (a, b) = (at(0.99), at(1.01));
    assert_eq!((&a["ok"], &b["ok"]), (&json!(true), &json!(true)), "{a} {b}");
    for k in 0..3 { let d = a["camera"]["from"][k].as_f64().unwrap() - b["camera"]["from"][k].as_f64().unwrap(); assert!(d.abs() < 1.5, "{} {}", a["camera"], b["camera"]) }
    let spot = ask(json!({"camera": null, "joints": {"head": [0.5, 0.14], "hand_l": [0.501, 0.14], "hand_r": [0.499, 0.14], "foot_l": [0.5, 0.141]}}));
    assert!(spot["error"].to_string().contains("one spot"), "{spot}");
}
