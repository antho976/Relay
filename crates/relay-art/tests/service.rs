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
fn mcp_lists_eight_tools_and_maps_calls() {
    let t = relay_art::mcp::tools();
    assert_eq!(t.len(), 8);
    let r = relay_art::mcp::request("art_query", &json!({"recipe": "a.star", "q": {"bbox": "SM_X"}}), "/w").unwrap();
    assert_eq!((r["op"].as_str(), r["root"].as_str()), (Some("query"), Some("/w")));
    assert!(relay_art::mcp::request("blender_render", &json!({}), "/w").is_none());
}
