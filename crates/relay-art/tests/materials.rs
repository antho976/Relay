//! What a material is beyond its pictures is in the file, the manifest and the picture alike; nothing
//! it says makes light; and what an agent got wrong is told with what to write instead.

use relay_art::service::Service;
use serde_json::{json, Value};
use std::path::PathBuf;

struct Room(PathBuf, Service);

impl Room {
    fn new(name: &str, recipe: &str) -> Room {
        let root = std::env::temp_dir().join(format!("relay-art-stuff-{name}-{}", std::process::id()));
        std::fs::create_dir_all(&root).unwrap();
        let r = Room(root, Service::new(Default::default()));
        r.write(recipe);
        r
    }

    fn write(&self, recipe: &str) {
        std::fs::write(self.0.join("a.star"), recipe).unwrap();
    }

    fn ask(&self, op: &str, more: Value) -> Value {
        let mut v = json!({"op": op, "root": self.0});
        v.as_object_mut().unwrap().extend(more.as_object().unwrap().clone());
        self.1.handle(&v)
    }

    fn wrong(&self, line: &str) -> String {
        self.write(&format!("a = Asset(\"SM_A\")\na.box((1, 1, 1), mat=\"Veil\")\na.done()\n{line}\n"));
        let a = self.ask("build", json!({"recipe": "a.star"}));
        assert_eq!(a["ok"], false, "{line}: {a}");
        a["error"]["message"].as_str().unwrap().to_string()
    }

    fn pixels(&self, name: &str, more: Value) -> Vec<f32> {
        let mut v = json!({"path": "a.star", "out": name, "size": 64, "samples": 64, "seconds": 60, "fresh": true, "bits": 8, "tone": "plain"});
        v.as_object_mut().unwrap().extend(more.as_object().unwrap().clone());
        let a = self.ask("render", v);
        assert_eq!(a["ok"], true, "{a}");
        let mut r = png::Decoder::new(std::io::BufReader::new(std::fs::File::open(self.0.join(name)).unwrap())).read_info().unwrap();
        let mut b = vec![0; r.output_buffer_size().unwrap()];
        r.next_frame(&mut b).unwrap();
        b.iter().map(|b| *b as f32).collect()
    }
}

impl Drop for Room {
    fn drop(&mut self) {
        std::fs::remove_dir_all(&self.0).ok();
    }
}

fn doc(glb: &[u8]) -> Value {
    let n = u32::from_le_bytes([glb[12], glb[13], glb[14], glb[15]]) as usize;
    serde_json::from_slice(&glb[20..20 + n]).unwrap()
}

/// The recipe `art_spec("materials")` shows works as it stands, and all its words are in it.
#[test]
fn what_the_spec_shows_comes_out_as_said() {
    let text = relay_art::spec::topic("materials").unwrap();
    assert!(relay_art::tex::stuff::KINDS.iter().all(|k| text.contains(k)));
    let r = Room::new("spec", text.split("```").nth(1).unwrap());
    let a = r.ask("export", json!({"recipe": "a.star", "dir": "out"}));
    assert!(a["ok"] == true && a.get("warnings").is_none(), "{a}");
    let d = doc(&std::fs::read(r.0.join("out/SM_Shrine.glb")).unwrap());
    let of = |name: &str| d["materials"].as_array().unwrap().iter().find(|m| m["name"] == name).unwrap_or_else(|| panic!("no {name}: {}", d["materials"])).clone();
    // Painted ones have a set each, with their pictures; so has a flame nobody painted, which is no one colour from its foot to its tip.
    let (wax, lace, flame) = (of("M_Shrine_Candle"), of("M_Shrine_Lace"), of("M_Shrine_Flame"));
    assert!(flame["emissiveTexture"].is_object(), "{flame}");
    assert!(wax["extras"]["relay"]["soft"] == 0.014 && wax["pbrMetallicRoughness"]["baseColorTexture"].is_object(), "{wax}");
    assert!(lace["alphaMode"] == "MASK" && lace["doubleSided"] == true && lace["pbrMetallicRoughness"]["baseColorTexture"].is_object(), "{lace}");
    assert_eq!(flame["extensions"]["KHR_materials_emissive_strength"]["emissiveStrength"], json!(14.));
    assert!(of("M_Shrine").pointer("/extras/relay").is_none() && d["extensionsUsed"].as_array().unwrap().contains(&json!("KHR_materials_emissive_strength")));
    // The stone beside the lace has no holes of its own; and the file passes the check that reads it back.
    assert!(of("M_Shrine").get("alphaMode").is_none());
    let c = r.ask("check", json!({"path": "out/SM_Shrine.glb"}));
    assert!(c["ok"] == true && !c.to_string().contains("no vertex colour"), "{c}");
    let m: Value = serde_json::from_slice(&std::fs::read(r.0.join("out/manifest.json")).unwrap()).unwrap();
    let needs = &m["assets"][0]["materials"];
    assert_eq!((&needs["M_Shrine_Candle"]["shading"], &needs["M_Shrine_Candle"]["scatter_cm"], &needs["M_Shrine_Lace"]["blend"], &needs["M_Shrine_Flame"]["emissive_strength"]), (&json!("subsurface"), &json!(1.4), &json!("masked"), &json!(14.)), "{m}");
}

/// The same said of a body and of a thing that is not painted, and nothing changes where nothing is said.
#[test]
fn a_body_and_a_bare_thing_have_it_too() {
    let bare = "a = Asset(\"SM_A\")\na.box((1, 1, 1), mat=\"Veil\")\na.done()\nf = Figure(\"SK_B\")\nf.human(tris=4000)\nf.wear(\"Gown\", [\"spine\", \"thigh\"], out=.01)\n";
    let r = Room::new("body", bare);
    let out = |to: &str| { let a = r.ask("export", json!({"recipe": "a.star", "dir": to})); assert_eq!(a["ok"], true, "{a}"); ["SM_A", "SK_B"].map(|n| std::fs::read(r.0.join(format!("{to}/{n}.glb"))).unwrap()) };
    let before = out("one");
    r.write(&format!("{bare}material(\"Veil\", like=\"veil\", sheer=.5)\nmaterial(\"Gown\", like=\"velvet\", color=\"#701020\")\n"));
    let after = out("two").map(|b| doc(&b));
    let of = |d: &Value, name: &str| d["materials"].as_array().unwrap().iter().find(|m| m["name"] == name).unwrap().clone();
    let (veil, gown) = (of(&after[0], "Veil"), of(&after[1], "Gown"));
    assert!(veil["alphaMode"] == "BLEND" && veil["pbrMetallicRoughness"]["baseColorFactor"][3] == 0.5 && gown["extensions"]["KHR_materials_sheen"].is_object(), "{veil} {gown}");
    // Its colour is its own: wear in the vertex colours would darken it.
    assert!(after[0]["meshes"][0]["primitives"][0]["attributes"].get("COLOR_0").is_none());
    r.write(bare);
    assert!(out("three") == before, "what says nothing is what it was");
}

/// A lamp of glass on a chain is glass, and so is one shown to the person with its pictures beside it.
#[test]
fn what_hangs_and_what_is_shown_have_it_too() {
    let r = Room::new("hang", "a = Asset(\"SM_Lamp\")\na.add(solid.ball(.03), \"Pane\")\na.texture({\"Pane\": tex.like(\"porcelain\")}, size=256, out=\"png\")\na.done(collide=None)\nf = Figure(\"SK_A\")\nf.human(tris=4000)\nf.chain(at=\"spine_03+0,-.2,0\", holds=a, long=.2, mat=\"Wire\")\nf.done()\nmaterial(\"Pane\", like=\"glass\")\nmaterial(\"Wire\", glow=\"#ffcc88\", power=4)\n");
    let a = r.ask("export", json!({"recipe": "a.star", "dir": "out", "force": true}));
    assert_eq!(a["ok"], true, "{a}");
    let said = |d: &Value, name: &str| d["materials"].as_array().unwrap().iter().find(|m| m["name"].as_str().unwrap().contains(name)).unwrap_or_else(|| panic!("no {name}: {}", d["materials"])).clone();
    let d = doc(&std::fs::read(r.0.join("out/SK_A.glb")).unwrap());
    assert!(said(&d, "Lamp")["extensions"]["KHR_materials_transmission"].is_object(), "{}", d["materials"]);
    assert!(said(&d, "Wire")["extensions"]["KHR_materials_emissive_strength"].is_object(), "{}", d["materials"]);
    assert!(r.0.join("out/T_Lamp_BC.png").is_file());
    let a = r.ask("show", json!({"path": "a.star", "of": "SM_Lamp"}));
    assert_eq!(a["ok"], true, "{a}");
    let shown = std::fs::read_dir(r.0.join(".relay-art/viewport")).unwrap().filter_map(|e| Some(e.ok()?.path())).find(|p| p.extension().is_some_and(|x| x == "glb")).unwrap();
    assert!(said(&doc(&std::fs::read(shown).unwrap()), "Lamp")["extensions"]["KHR_materials_transmission"].is_object());
}

/// A chain of the figure's painted gold is that gold, and what `material()` says of it still wins.
#[test]
fn a_chain_is_of_the_gold_that_is_painted() {
    let recipe = "f = Figure(\"SK_A\")\nf.human(tris=4000)\nf.add(solid.ball(.03), \"Gold\", at=\"spine_04:.5@0\")\nf.chain(at=\"spine_03+0,-.2,0\", long=.2, mat=\"Gold\")\nf.texture({\"Gold\": tex.like(\"gold\", color=\"#c08020\")}, size=256)\nf.done()\n";
    let look = |more: &str| {
        let r = Room::new("chain", &format!("{recipe}{more}"));
        let a = r.ask("export", json!({"recipe": "a.star", "dir": "out", "force": true}));
        assert_eq!(a["ok"], true, "{a}");
        let d = doc(&std::fs::read(r.0.join("out/SK_A.glb")).unwrap());
        let gold = d["materials"].as_array().unwrap().iter().find(|m| m["name"] == "Gold").unwrap_or_else(|| panic!("{}", d["materials"]))["pbrMetallicRoughness"].clone();
        let c: Vec<f64> = gold["baseColorFactor"].as_array().unwrap().iter().map(|x| x.as_f64().unwrap()).collect();
        (c, gold["metallicFactor"].as_f64().unwrap_or(1.))
    };
    let (c, metal) = look("");
    // #c08020, in light: .53 .22 .014.
    assert!((c[0] - 0.53).abs() < 0.12 && (c[1] - 0.22).abs() < 0.08 && c[2] < 0.05 && metal > 0.8, "{c:?} {metal}");
    let (c, _) = look("material(\"Gold\", color=\"#0000ff\")\n");
    assert!(c[2] > 0.9 && c[0] < 0.01, "{c:?}");
}

#[test]
fn what_is_wrong_is_told_with_what_to_write() {
    let r = Room::new("glass", "a = Asset(\"SM_A\")\na.box((1, 1, 1), mat=\"Pane\")\na.texture({\"Pane\": tex.like(\"glass\")})\na.done()\n");
    // Said as a paint it is glass all the same.
    assert_eq!(r.ask("build", json!({"recipe": "a.star"}))["ok"], true);
    let r = Room::new("wrong", "");
    assert!(r.wrong("material(\"Veil\", like=\"viel\")").contains("did you mean \"veil\""));
    assert!(r.wrong("material(\"Veil\")").contains("says nothing"));
    assert!(r.wrong("material(\"Veil\", sheer=.4, glass=1)").contains("one of them"));
    assert!(r.wrong("material(\"Veil\", sheer=1.4)").contains("from 0 to 1"));
    assert!(r.wrong("material(\"Veil\", like=\"veil\")\nmaterial(\"Veil\", like=\"wax\")").contains("already"));
    r.write("a = Asset(\"SM_A\")\na.box((1, 1, 1), mat=\"Veil\")\na.done()\nmaterial(\"Viel\", like=\"veil\")\n");
    let a = r.ask("build", json!({"recipe": "a.star"}));
    assert!(a["ok"] == true && a.to_string().contains("of nothing this recipe makes") && a.to_string().contains("material(\\\"Veil\\\", ..)"), "{a}");
    // What shares a set cannot be seen through on its own.
    r.write("a = Asset(\"SM_A\")\na.box((1, 1, 1), mat=\"Veil\")\na.box((1, 1, 1), (2, 0, 0), \"Oak\")\na.texture({\"Veil\": tex.like(\"cloth\"), \"Oak\": tex.like(\"wood\")}, size=256, sets={\"All\": [\"Veil\", \"Oak\"]})\na.done()\nmaterial(\"Veil\", like=\"veil\")\n");
    let a = r.ask("build", json!({"recipe": "a.star"}));
    assert!(a["error"]["message"].as_str().unwrap().contains("set to itself"), "{a}");
}

/// White cloth, sheer or napped, is not seen in even white light; and a dark thing is seen through a veil.
#[test]
fn cloth_makes_no_light_and_shows_what_is_behind() {
    let ball = "a = Asset(\"SM_A\")\na.lathe([(0, 0), (.3, .1), (.4, .4), (.3, .7), (0, .8)], \"Veil\", seg=32)\na.done()\n";
    let r = Room::new("white", &format!("{ball}material(\"Veil\", like=\"veil\", color=\"#ffffff\", sheen=0)\n"));
    let even = json!({"env": [1, 1, 1], "background": "env", "exposure": -1});
    for (what, say) in [("sheer", "like=\"veil\", color=\"#ffffff\", sheen=0"), ("velvet", "like=\"velvet\", color=\"#ffffff\", sheen_color=\"#ffffff\"")] {
        r.write(&format!("{ball}material(\"Veil\", {say})\n"));
        let p = r.pixels("white.png", even.clone());
        let sky = p[0];
        let (mean, most) = (p.iter().sum::<f32>() / p.len() as f32, p.iter().fold(0f32, |a, x| a.max((x - sky).abs())));
        println!("{what}: {:.2} in the mean, {most} at most", mean - sky);
        assert!((mean - sky).abs() < 2. && most < 14., "{what} is {:.2} off in the mean and {most} at most, of 255", mean - sky);
    }
    let two = "a = Asset(\"SM_A\")\na.box((1, .01, 1), (0, 0, .5), \"Veil\")\na.done()\nb = Asset(\"SM_B\")\nb.box((.4, .1, 2), (.3, .4, .5), \"Black\")\nb.done()\nmaterial(\"Black\", color=\"#000000\", rough=1)\n";
    let look = |say: &str, more: Value| {
        r.write(&format!("{two}material(\"Veil\", {say})\n"));
        let mut v = json!({"of": ["SM_A", "SM_B"], "env": [1, 1, 1], "exposure": -1, "camera": {"turn": 0, "tilt": 0, "fill": 1}, "background": "env"});
        v.as_object_mut().unwrap().extend(more.as_object().unwrap().clone());
        let p = r.pixels("behind.png", v);
        // Halfway down, left of the middle and right of it, where the black post stands behind.
        let row = |x: usize| (0..8).map(|y| p[((28 + y) * 64 + x) * 3..][..3].iter().sum::<f32>() / 3.).sum::<f32>() / 8.;
        (row(18), row(46))
    };
    let (open, dark) = look("like=\"veil\", sheer=.6", json!({}));
    let (_, shut) = look("rough=.8, color=\"#ffffff\"", json!({}));
    println!("veil {open} beside the post, {dark} before it; a sheet {shut}");
    assert!(dark < open * 0.85 && dark > open * 0.2 && shut > open * 0.9, "veil {open} beside the post, {dark} before it; a sheet {shut}");
}
