//! Solids worked on: each result closed, of the volume it should be, and the same every time.

use relay_art::engine::Engine;
use relay_art::service::Service;
use relay_mesh::Report;
use serde_json::{json, Value};

fn made(expr: &str) -> Report {
    let e = Engine::default();
    let src = format!("a = Asset('SM_X')\na.add({expr}, 'Wood')\na.done(collide = 'mesh', ao = 0)\n");
    let (_, out, _) = e.build("t.star", &src, &[]).unwrap_or_else(|e| panic!("{expr}: {e}"));
    let again = Engine::default().build("t.star", &src, &[]).unwrap().1;
    assert!(out[0].built.glb == again[0].built.glb, "{expr}: the same bytes each time");
    out[0].built.report.clone()
}

fn fault(expr: &str) -> String {
    let src = format!("a = Asset('SM_X')\na.add({expr}, 'Wood')\na.done()\n");
    let e = Engine::default().build("t.star", &src, &[]).err().unwrap_or_else(|| panic!("{expr} should fail"));
    assert_eq!(e.at.line, 2, "{e}");
    e.to_string()
}

fn near(got: f64, want: f64, by: f64, what: &str) {
    assert!((got - want).abs() <= want.abs() * by, "{what}: {got}, wanted {want}");
}

#[test]
fn cut_join_keep() {
    let r = made("solid.box((1, 1, 1)).cut(solid.box((.5, .5, 2)))");
    assert!(r.closed && r.genus == Some(1), "{r:?}");
    near(r.volume, 0.75, 1e-4, "a hole through");
    let r = made("solid.box((1, 1, 1)).join(solid.box((1, 1, 1), at = (.5, 0, 0)))");
    assert!(r.closed && r.shells == 1);
    near(r.volume, 1.5, 1e-4, "two boxes as one");
    near(made("solid.box((1, 1, 1)).keep(solid.box((1, 1, 1), at = (.5, 0, 0)))").volume, 0.5, 1e-4, "what both hold");
    assert!(fault("solid.box((1, 1, 1)).cut(solid.box((2, 2, 2)))").contains("nothing"));
    assert!(fault("solid.surface(lambda u, v: (u, v, 0)).cut(solid.box((.1, .1, .1)))").contains("thicken"));
}

#[test]
fn bevels_anywhere() {
    // A box loses (4 - pi) / 4 r^2 a metre of edge, near enough.
    let r = made("solid.box((1, 1, 1)).bevel(.1, seg = 8)");
    assert!(r.closed && r.open_edges == 0, "{r:?}");
    near(r.volume, 1. - 12. * 0.01 * (1. - std::f64::consts::FRAC_PI_4) + 0.0011, 2e-3, "a rounded box");
    // Round a hole's rim, a closed run of edges.
    let r = made("solid.box((1, 1, .2)).cut(solid.cyl(.2, 1, seg = 48)).bevel(.03, seg = 3)");
    assert!(r.closed && r.genus == Some(1), "{r:?}");
    // An edge that ends at a wall leaves the wall whole.
    let r = made("solid.box((1, 1, .2)).join(solid.box((.2, .2, .6), at = (0, 0, .3))).bevel(.04, within = [(-.2, -.2, .09), (.2, .2, .65)])");
    assert!(r.closed);
    near(r.volume, 0.22 - 4. * (0.5 + 0.2) * 0.0016 * 0.2146, 2e-3, "a post on a slab");
    assert!(fault("solid.ball(1, seg = 64).bevel(.1)").contains("no outward edge"));
}

#[test]
fn shells_and_surfaces() {
    let r = made("solid.surface(lambda u, v: (u, v, 0), nu = 4, nv = 4).thicken(.1)");
    assert!(r.closed, "{r:?}");
    near(r.volume, 0.1, 1e-3, "a sheet made thick");
    near(made("solid.box((1, 1, 1)).thicken(.1)").volume, 1. - 0.512, 0.02, "a hollow box");
    let r = made("solid.box((1, 1, 1)).smooth(3)");
    assert!(r.closed && r.volume > 0.3 && r.volume < 0.7, "{r:?}");
    near(made("solid.box((1, 1, 1)).smooth(2, sharp = 30)").volume, 1., 1e-4, "sharp edges kept");
    // Bent a quarter round: what it held it still holds, but for the outside being longer.
    let r = made("solid.box((1, .1, .1)).dense(.05).bend(90)");
    assert!(r.closed);
    near(r.volume, 0.01, 0.01, "a bar bent");
    near(made("solid.cyl(.1, 1).taper(.5)").volume, made("solid.cyl(.1, 1, r2 = .05)").volume, 1e-3, "tapered");
    let r = made("solid.ball(1, seg = 48).fewer(tris = 300)");
    assert!(r.closed && r.triangles <= 300 && r.triangles > 150, "{r:?}");
}

#[test]
fn files_pieces_and_lods() {
    let root = std::env::temp_dir().join(format!("relay-art-solid-{}", std::process::id()));
    std::fs::create_dir_all(&root).unwrap();
    let root = root.canonicalize().unwrap();
    let s = Service::new(Default::default());
    let call = |mut r: Value| {
        r["root"] = json!(root.to_string_lossy());
        s.handle(&r)
    };
    std::fs::write(root.join("a.star"), "a = Asset('SM_Block')\na.add(solid.box((1, 1, 1), at = (0, 0, .5)), 'Clay')\na.done(shatter = shatter(6, seed = 2), lods = [.5])\n").unwrap();
    let a = call(json!({"op": "export", "recipe": "a.star", "dir": "out"}));
    assert_eq!(a["ok"], true, "{a}");
    let m: Value = serde_json::from_slice(&std::fs::read(root.join("out/manifest.json")).unwrap()).unwrap();
    let rows = m["assets"].as_array().unwrap();
    assert!(rows.len() == 7 && rows[1]["at"][2].as_f64().unwrap() > 0. && root.join("out/SM_Block_LOD1.glb").exists(), "{m}");
    // The pieces put back are the whole.
    let whole: f64 = (0..6).map(|i| relay_art::gltf::read_glb(&std::fs::read(root.join(format!("out/SM_Block_S{i:02}.glb"))).unwrap()).unwrap().weld(1e-6).report().volume).sum();
    near(whole, 1., 0.12, "the pieces together");
    // A file read back and cut, and read again only when it changes.
    std::fs::write(root.join("b.star"), "a = Asset('SM_Half')\na.add(solid.file('out/SM_Block.glb').cut(solid.box((2, 2, 1))), 'Clay')\na.done()\n").unwrap();
    let a = call(json!({"op": "query", "recipe": "b.star", "q": {"bbox": "SM_Half"}}));
    assert!((a["bbox"]["size"][2].as_f64().unwrap() - 0.5).abs() < 1e-3, "{a}");
    assert_eq!(call(json!({"op": "build", "recipe": "b.star"}))["assets"][0]["cached"], true);
    std::fs::write(root.join("a2.star"), "a = Asset('SM_Block')\na.add(solid.box((1, .5, 1), at = (0, 0, .5)), 'Clay')\na.done()\n").unwrap();
    call(json!({"op": "export", "recipe": "a2.star", "dir": "out"}));
    assert_eq!(call(json!({"op": "build", "recipe": "b.star"}))["assets"][0]["cached"], false);
    std::fs::write(root.join("c.star"), "a = Asset('SM_No')\na.add(solid.file('../x.glb'), 'Clay')\na.done()\n").unwrap();
    let a = call(json!({"op": "build", "recipe": "c.star"}));
    assert!(a["ok"] == false && a["error"]["at"]["line"] == 2, "{a}");
}

#[test]
fn godot_gets_the_names_it_acts_on() {
    let root = std::env::temp_dir().join(format!("relay-art-godot-{}", std::process::id()));
    std::fs::create_dir_all(&root).unwrap();
    let root = root.canonicalize().unwrap();
    std::fs::write(root.join("g.star"), "a = Asset('SM_B')\na.add(solid.box((1, 1, 1)), 'Clay')\na.done()\nd = Figure('SK_D')\nd.bone('root')\nd.bone('lid', 'root', at = (0, 0, .5))\nd.add(solid.box((1, 1, .1)), 'Oak', at = 'lid')\nd.done()\nfor n, l in [('Spin', True), ('Open', False)]:\n    d.clip(n, 1, loop = l).keys('lid', [(0, (0, 0, 0)), (.5, (0, 0, 20)), (1, (0, 0, 0))])\n").unwrap();
    let s = Service::new(Default::default());
    let write = |engine: &str| s.handle(&json!({"op": "export", "root": root.to_string_lossy(), "recipe": "g.star", "dir": engine, "engine": engine, "force": true}));
    let read = |file: &str| -> (Value, relay_art::rig::Figure) {
        let b = std::fs::read(root.join(file)).unwrap();
        assert_eq!(u32::from_le_bytes(b[8..12].try_into().unwrap()) as usize, b.len());
        let n = u32::from_le_bytes(b[12..16].try_into().unwrap()) as usize;
        (serde_json::from_slice(&b[20..20 + n]).unwrap(), relay_art::rig::Figure::read(&b, "x").unwrap())
    };
    for engine in ["unreal", "godot"] {
        let a = write(engine);
        assert_eq!(a["ok"], true, "{a}");
    }
    let named = |v: &Value, kind: &str| v[kind].as_array().unwrap().iter().filter_map(|x| x["name"].as_str().map(str::to_string)).collect::<Vec<_>>();
    let ((u, um), (g, gm)) = (read("unreal/SM_B.glb"), read("godot/SM_B.glb"));
    assert!(named(&u, "nodes").contains(&"UCX_SM_B_00".into()) && named(&g, "nodes").contains(&"SM_B_00-convcolonly".into()), "{g}");
    assert_eq!(um.mesh.positions[..], gm.mesh.positions[..um.mesh.vertices()], "only names changed");
    assert_eq!(named(&read("godot/SK_D.glb").0, "animations"), ["Spin-loop", "Open"]);
    assert_eq!(write("unity")["ok"], false);
    let _ = std::fs::remove_dir_all(&root);
}
