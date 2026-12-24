//! What `art_export(engine="godot")` writes, and what the real Godot makes of it: `RELAY_GODOT=/path/to/godot
//! cargo test --test godot -- --ignored` imports an export and reads every scene back, with no window.

use relay_art::service::Service;
use serde_json::{json, Value};
use std::path::{Path, PathBuf};
use std::process::Command;

const KINDS: &[&str] = relay_art::tex::stuff::KINDS;

const PROPS: &str = r##"
s = Asset("SM_Shrine")
s.box((.5, .5, .06), (0, 0, .03), "Stone")
s.lathe([(0, .06), (.05, .06), (.05, .24), (0, .25)], "Candle", seg=32)
s.lathe([(0, .25), (.01, .27), (0, .3)], "Flame", seg=16)
s.box((.4, .003, .4), (0, -.2, .28), "Net", bev=.0005)
s.box((.1, .1, .1), (.15, .1, .11), "Cushion")
s.texture({"Stone": tex.like("stone"), "Candle": tex.like("wax"), "Cushion": tex.like("cloth"),
           "Net": tex.mat(tex.layer(color="#e8e2d2", rough=.8), tex.layer(alpha=tex.noise("cells", size=.03).step(.3, .34)))}, size=256)
s.done(lods=[.5])
material("Candle", like="wax")
material("Flame", like="lamp", power=14)
material("Net", like="lace")
material("Cushion", like="velvet")
c = Asset("SM_Crate")
c.box((.6, .4, .3), (0, 0, .15), "Pine")
c.texture({"Pine": tex.like("wood")}, size=256)
c.done(lods=[.5], shatter=shatter(3))
d = Asset("SM_Safe")
d.box((.5, .5, .5), (0, 0, .25), "Iron")
d.texture({"Iron": tex.like("iron")}, size=256, out="dds")
d.done()
p = Asset("SM_Wall")
p.box((2, .2, 2), (0, 0, 1), "Brick")
p.box((.5, .5, .5), (0, 1, .25), "BlackSteel")
p.done("mesh")
tex.tile("T_Brick", tex.like("brick"), size=256, metres=2.0)
"##;

const MAN: &str = r##"
f = Figure("SK_Man")
f.human(masc=.8, tris=5000)
f.socket("grip_r", "hand_r")
f.add(solid.cyl(.014, .2), "Steel", at="grip_r")
f.shoes("combat", "Boot")
f.gloves("work", "Glove")
f.add(cloth.wear("skirt", on=f), "Wool", swing=True)
material("Wool", like="wool")
f.done(lods=[.4])
f.locomotion(run=3.6, root=True, starts=False, turns=False, jump=False)
f.clip("Combo").strike("slash", start="Idle")
"##;

/// A Godot project with nothing in it, and a worktree round it.
fn project(tag: &str) -> PathBuf {
    let d = std::env::temp_dir().join(format!("relay-art-godot-{tag}-{}", std::process::id()));
    let _ = std::fs::remove_dir_all(&d);
    std::fs::create_dir_all(d.join("game")).unwrap();
    std::fs::write(d.join("game/project.godot"), "config_version=5\n\n[application]\n\nconfig/name=\"Test\"\n").unwrap();
    let kinds: String = KINDS.chunks(12).enumerate().map(|(n, some)| {
        let boxes: String = some.iter().enumerate().map(|(i, k)| format!("a.box((.08, .08, .08), ({}, 0, .04), \"{k}\")\nmaterial(\"{k}\", like=\"{k}\")\n", i as f64 * 0.1)).collect();
        format!("a = Asset(\"SM_Kinds{n}\")\n{boxes}a.done()\n")
    }).collect();
    std::fs::write(d.join("props.star"), format!("{kinds}{PROPS}")).unwrap();
    std::fs::write(d.join("man.star"), MAN).unwrap();
    d.canonicalize().unwrap()
}

fn export(s: &Service, root: &Path, recipe: &str, more: Value) -> Value {
    let mut q = json!({"op": "export", "root": root.to_string_lossy(), "recipe": recipe, "dir": "game/art", "engine": "godot", "accept": [{"check": "slide", "why": "a test: no one looks at its feet"}, {"check": "torn", "of": "Wool", "why": "the skirt opens at the hip in a run, and is so till its swing is mended"}, {"check": "shows", "of": "Wool", "why": "the skirt opens at the hip in a run and skin shows there; what is read here is only what the export writes"}]});
    q.as_object_mut().unwrap().extend(more.as_object().unwrap().clone());
    let a = s.handle(&q);
    assert_eq!(a["ok"], true, "{a}");
    a
}

fn doc(glb: &Path) -> Value {
    let b = std::fs::read(glb).unwrap();
    assert_eq!(u32::from_le_bytes(b[8..12].try_into().unwrap()) as usize, b.len());
    serde_json::from_slice(&b[20..20 + u32::from_le_bytes(b[12..16].try_into().unwrap()) as usize]).unwrap()
}

#[test]
fn what_godot_does_not_read_is_written_beside_the_models() {
    let root = project("written");
    let s = Service::new(Default::default());
    let a = export(&s, &root, "props.star", json!({}));
    assert!(a["godot"].as_str().unwrap().starts_with("nothing to set by hand") && a["kept"].is_null(), "{a}");
    let art = root.join("game/art");
    let text = |f: &str| std::fs::read_to_string(art.join(f)).unwrap_or_else(|e| panic!("{f}: {e}"));
    let has = |f: &str, all: &[&str]| all.iter().for_each(|w| assert!(text(f).contains(w), "{f} has no {w}:\n{}", text(f)));
    has("glass.tres", &["StandardMaterial3D", "transparency = 1", "refraction_enabled = true", "refraction_scale = 0.05", "albedo_color = Color(1, 1, 1, 0.06)"]);
    has("lacquer.tres", &["clearcoat_enabled = true", "clearcoat = 1", "clearcoat_roughness = 0.03"]);
    has("velvet.tres", &["ShaderMaterial", "path=\"relay_art_cloth.gdshader\"", "shader_parameter/sheen"]);
    has("wax.tres", &["subsurf_scatter_enabled = true", "subsurf_scatter_transmittance_enabled = true"]);
    has("veil.tres", &["transparency = 1", "backlight_enabled = true", "cull_mode = 2", "0.38)"]);
    has("lace.tres", &["transparency = 2", "alpha_scissor_threshold = 0.5"]);
    has("ember.tres", &["emission_enabled = true", "emission_energy_multiplier = 6"]);
    // Painted: its pictures by their names beside it, each in the place it is read from.
    has("M_Shrine.tres", &["ORMMaterial3D", "path=\"T_Shrine_BC.png\"", "path=\"T_Shrine_ORM.png\"", "path=\"T_Shrine_N.png\"", "ao_enabled = true", "normal_enabled = true"]);
    has("M_Safe.tres", &["path=\"T_Safe_BC.dds\""]);
    has("Brick.tres", &["path=\"T_Brick_BC.png\"", "uv1_scale = Vector3(0.5, 0.5, 0.5)"]);
    // A slot with only a name is what this crate's pictures show for it.
    has("BlackSteel.tres", &["metallic = 1", "roughness = 0.38"]);
    has("SM_Shrine.glb.import", &["importer=\"scene\"", "import_script/path=\"relay_art_import.gd\""]);
    has("T_Shrine_N.png.import", &["compress/mode=2", "compress/normal_map=1"]);
    // The file names its pictures and holds none, and says what each slot wears; so do its pieces and sparser versions.
    let d = doc(&art.join("SM_Shrine.glb"));
    assert_eq!(d["images"][0], json!({"name": "T_Shrine_BC", "uri": "T_Shrine_BC.png"}), "{d}");
    assert!(d["bufferViews"].as_array().unwrap().iter().all(|v| v["byteOffset"].as_u64().unwrap() + v["byteLength"].as_u64().unwrap() <= d["buffers"][0]["byteLength"].as_u64().unwrap()));
    for f in ["SM_Crate.glb", "SM_Crate_LOD1.glb", "SM_Crate_S00.glb", "SM_Crate_S02.glb"] {
        assert_eq!(doc(&art.join(f))["extras"]["relay"]["materials"]["M_Crate"], "M_Crate.tres", "{f}");
    }
    relay_art::rig::Figure::read(&std::fs::read(art.join("SM_Shrine.glb")).unwrap(), "x").unwrap();
    // Green is up in the picture, whatever texture() said for Unreal.
    let a = s.handle(&json!({"op": "export", "root": root.to_string_lossy(), "recipe": "props.star", "dir": "unreal", "assets": ["T_Brick"]}));
    assert_eq!(a["ok"], true, "{a}");
    assert_ne!(std::fs::read(art.join("T_Brick_N.png")).unwrap(), std::fs::read(root.join("unreal/T_Brick_N.png")).unwrap());
    assert!(!root.join("unreal/relay_art_import.gd").exists() && !root.join("unreal/Brick.tres").exists());
    let _ = std::fs::remove_dir_all(&root);
}

#[test]
fn what_a_person_changed_stays() {
    let root = project("kept");
    let art = root.join("game/art");
    let write = |power: u32, wood: &str| std::fs::write(root.join("two.star"), format!("a = Asset('SM_A')\na.box((1, 1, 1), (0, 0, .5), 'Flame')\na.box((1, 1, 1), (0, 2, .5), '{wood}')\na.done()\nmaterial('Flame', like='lamp', power={power})\nmaterial('Pane', like='glass')\nb = Asset('SM_B')\nb.box((1, 1, 1), (0, 0, .5), 'Pane')\nb.done()\n")).unwrap();
    let s = Service::new(Default::default());
    write(8, "Oak");
    // A material of the project's own is there already.
    std::fs::create_dir_all(&art).unwrap();
    std::fs::write(art.join("Oak.tres"), "[gd_resource type=\"StandardMaterial3D\" format=3]\n\n[resource]\nroughness = 0.9\n").unwrap();
    let a = export(&s, &root, "two.star", json!({}));
    assert_eq!(a["kept"], json!(["Oak.tres"]), "{a}");
    let text = |f: &str| std::fs::read_to_string(art.join(f)).unwrap();
    let mine = text("Flame.tres").replace("multiplier = 8", "multiplier = 2");
    std::fs::write(art.join("Flame.tres"), &mine).unwrap();
    std::fs::write(art.join("SM_A.glb.import"), "[remap]\n\nimporter=\"scene\"\n\n[params]\n\nimport_script/path=\"\"\nmeshes/generate_lods=false\n").unwrap();
    std::fs::write(art.join("SM_B.glb.import"), "[remap]\n\nimporter=\"scene\"\n\n[params]\n\nimport_script/path=\"res://mine.gd\"\n").unwrap();
    write(20, "Gold");
    let a = export(&s, &root, "two.star", json!({}));
    assert!(a["kept"] == json!(["Flame.tres", "Oak.tres"]) && a["notes"][0].as_str().unwrap().contains("SM_B.glb has an import script of its own"), "{a}");
    assert_eq!(text("Flame.tres"), mine);
    assert!(text("SM_A.glb.import").contains("relay_art_import.gd") && text("SM_A.glb.import").contains("generate_lods=false") && text("SM_B.glb.import").contains("mine.gd"));
    // Taken back, or thrown away, it is the recipe's again.
    std::fs::remove_file(art.join("Flame.tres")).unwrap();
    let a = export(&s, &root, "two.star", json!({}));
    assert!(a["kept"].is_null() && text("Flame.tres").contains("multiplier = 20"), "{a}");
    // Another recipe's slot of the same name and not the same look goes under a name of its own.
    std::fs::write(root.join("other.star"), "c = Asset('SM_C')\nc.box((1, 1, 1), (0, 0, .5), 'Flame')\nc.done()\nmaterial('Flame', like='neon')\n").unwrap();
    export(&s, &root, "other.star", json!({}));
    assert!(text("Flame.tres").contains("multiplier = 20") && text("Flame_C.tres").contains("multiplier = 14"));
    assert_eq!(doc(&art.join("SM_C.glb"))["extras"]["relay"]["materials"]["Flame"], "Flame_C.tres");
    // What the recipe makes no more goes, with what Godot was told of it.
    std::fs::write(root.join("two.star"), "b = Asset('SM_B')\nb.box((1, 1, 1), (0, 0, .5), 'Pane')\nb.done()\n").unwrap();
    export(&s, &root, "two.star", json!({}));
    assert!(!art.join("SM_A.glb").exists() && !art.join("SM_A.glb.import").exists() && !art.join("Flame.tres").exists() && art.join("Flame_C.tres").exists() && art.join("relay_art_import.gd").exists());
    let _ = std::fs::remove_dir_all(&root);
}

#[test]
fn a_body_says_what_the_script_makes_of_it() {
    let root = project("body");
    let s = Service::new(Default::default());
    export(&s, &root, "man.star", json!({}));
    let art = root.join("game/art");
    let d = doc(&art.join("SK_Man.glb"));
    let said = &d["extras"]["relay"];
    assert!(said["root_motion"] == "root" && said["sockets"] == json!(["grip_r"]), "{said}");
    let body = |b: &str| said["ragdoll"].as_array().unwrap().iter().find(|x| x["bone"] == b).unwrap();
    // A thigh hangs: its capsule's middle is under its joint, in the bone's space with Y up.
    let thigh = body("thigh_l");
    assert!(thigh["at"][1].as_f64().unwrap() < -0.15 && thigh["capsule"][1].as_f64().unwrap() > 0.4 && thigh["joint"]["limits"][0] == json!([-20., 115.]), "{thigh}");
    assert!(body("pelvis")["joint"].is_null());
    assert!(!said["swing"]["chains"].as_array().unwrap().is_empty() && said["swing"]["body"].as_array().unwrap().iter().any(|b| b["bone"] == "calf_r"));
    // A sparser version is a skin for the same bones.
    let far = doc(&art.join("SK_Man_LOD1.glb"));
    assert!(far["extras"]["relay"]["ragdoll"].is_null() && far["extras"]["relay"]["materials"].is_object());
    let blend = std::fs::read_to_string(art.join("SK_Man_Locomotion.tres")).unwrap();
    assert!(blend.contains("AnimationNodeBlendSpace2D") && blend.contains("sync_mode = 2") && blend.contains("pos = Vector2(0, 1.4)") && blend.contains("pos = Vector2(0, 0)"), "{blend}");
    // Standing lasts 6 s and a step pair 0.9: seven walks go in a round, or a slow walk creeps.
    assert!(blend.contains("timeline_length = 6.3"), "{blend}");
    assert_eq!(blend.matches("&\"Walk_B\"").count(), 2, "straight back is one place, not two:\n{blend}");
    let import = std::fs::read_to_string(art.join("SK_Man.glb.import")).unwrap();
    assert!(import.contains("animation/fps=") && import.contains("meshes/light_baking=3"), "{import}");
    let _ = std::fs::remove_dir_all(&root);
}

/// Runs Godot in the project, with no window; what it says.
fn godot(bin: &str, project: &Path, args: &[&str]) -> String {
    let o = Command::new(bin).arg("--headless").arg("--path").arg(project).args(args).output().unwrap();
    let said = String::from_utf8_lossy(&o.stdout).into_owned() + &String::from_utf8_lossy(&o.stderr);
    assert!(!said.contains("SCRIPT ERROR") && !said.contains("Parse Error") && !said.contains("Shader compilation failed") && !said.contains("Failed loading"), "{said}");
    said
}

fn read(bin: &str, game: &Path) -> Value {
    let said = godot(bin, game, &["--fixed-fps", "60", "-s", "res://read.gd"]);
    serde_json::from_str(said.lines().find_map(|l| l.strip_prefix("READ ")).unwrap_or_else(|| panic!("{said}"))).unwrap()
}

/// The whole of it: an export into a project, the project's own import, and every scene read back and moved.
#[test]
#[ignore = "runs the Godot that RELAY_GODOT names, a minute or two"]
fn the_real_godot_has_each_model_whole() {
    let Ok(bin) = std::env::var("RELAY_GODOT") else { return eprintln!("RELAY_GODOT names no Godot: nothing was tried") };
    let root = project("real");
    let game = root.join("game");
    let s = Service::new(Default::default());
    export(&s, &root, "props.star", json!({}));
    export(&s, &root, "man.star", json!({}));
    std::fs::write(game.join("read.gd"), include_str!("godot/read.gd")).unwrap();
    godot(&bin, &game, &["--import"]);
    let out = read(&bin, &game);
    let n = |v: &Value| v.as_f64().unwrap_or_else(|| panic!("no number: {v}"));
    let near = |v: &Value, x: f64, by: f64| assert!((n(v) - x).abs() <= by, "{v} is not {x}");
    let slot = |scene: &str, name: &str| { let v = &out["scenes"][scene]["slots"][name]; assert!(v.is_object(), "{scene} has no {name}: {}", out["scenes"][scene]); v.clone() };

    // Every ready stuff, by what Godot has on the mesh.
    let kind = |k: &str| slot(&format!("SM_Kinds{}", KINDS.iter().position(|x| *x == k).unwrap() / 12), k);
    for k in KINDS {
        assert_eq!(kind(k)["file"], format!("{k}.tres"));
        assert_ne!(kind(k)["vertex_color_use_as_albedo"], true, "{k}: wear and dirt are no colour");
    }
    for k in ["glass", "frosted", "water", "ice", "gem"] {
        assert!(kind(k)["transparency"] == 1. && kind(k)["refraction_enabled"] == true && n(&kind(k)["albedo_color"][3]) < 0.8, "{k}: {}", kind(k));
    }
    assert!(n(&kind("gem")["albedo_color"][0]) > n(&kind("gem")["albedo_color"][1]) * 3., "a ruby is red: {}", kind("gem"));
    // What is as in a new material of Godot's is not told: its coat is a whole one.
    assert!(kind("lacquer")["clearcoat_enabled"] == true && kind("lacquer")["clearcoat"].is_null(), "{}", kind("lacquer"));
    near(&kind("varnish")["clearcoat_roughness"], 0.12, 1e-4);
    for k in ["silk", "satin", "velvet", "wool"] {
        assert!(kind(k)["kind"] == "ShaderMaterial" && kind(k)["shader"] == "relay_art_cloth.gdshader" && kind(k)["uniforms"] == 12., "{k}: {}", kind(k));
    }
    for (k, strength) in [("skin", 0.16), ("wax", 0.56), ("marble", 0.32), ("jade", 0.4), ("pearl", 0.12)] {
        near(&kind(k)["subsurf_scatter_strength"], strength, 1e-4);
        assert!(kind(k)["subsurf_scatter_enabled"] == true && kind(k)["subsurf_scatter_transmittance_enabled"] == true, "{k}: {}", kind(k));
    }
    assert!(kind("skin")["subsurf_scatter_skin_mode"] == true && kind("jade")["subsurf_scatter_skin_mode"].is_null());
    assert!(kind("veil")["transparency"] == 1. && kind("gauze")["transparency"] == 4. && kind("veil")["backlight_enabled"] == true && kind("veil")["cull_mode"] == 2.);
    near(&kind("veil")["albedo_color"][3], 0.38, 1e-4);
    assert!(kind("lace")["transparency"] == 2. && kind("leaf")["transparency"] == 2. && kind("leaf")["backlight_enabled"] == true);
    near(&kind("neon")["emission_energy_multiplier"], 14., 0.);

    // Pictures where they are read from, on the whole, its sparser version and its pieces; packed ones too; a tile by its metres.
    for scene in ["SM_Shrine", "SM_Shrine_LOD1"] {
        let m = slot(scene, "M_Shrine");
        assert!(m["albedo_texture"] == "T_Shrine_BC.png" && m["orm_texture"] == "T_Shrine_ORM.png" && m["normal_texture"] == "T_Shrine_N.png" && m["ao_enabled"] == true && m["normal_enabled"] == true, "{m}");
        assert!(slot(scene, "M_Shrine_Candle")["subsurf_scatter_enabled"] == true && slot(scene, "M_Shrine_Net")["transparency"] == 2.);
        assert_eq!(slot(scene, "M_Shrine_Cushion")["orm_texture"], "T_Shrine_Cushion_ORM.png");
        near(&slot(scene, "Flame")["emission_energy_multiplier"], 14., 0.);
    }
    for scene in ["SM_Crate", "SM_Crate_LOD1", "SM_Crate_S00", "SM_Crate_S01", "SM_Crate_S02"] {
        assert!(slot(scene, "M_Crate")["albedo_texture"] == "T_Crate_BC.png" && out["scenes"][scene]["root"] == scene, "{}", out["scenes"][scene]);
    }
    assert_eq!(slot("SM_Safe", "M_Safe")["normal_texture"], "T_Safe_N.dds");
    assert_eq!(slot("SM_Wall", "Brick")["uv1_scale"], json!([0.5, 0.5, 0.5]));
    near(&slot("SM_Wall", "BlackSteel")["metallic"], 1., 0.);
    for (name, s) in out["scenes"].as_object().unwrap() {
        assert_eq!(s["flat"], json!([]), "{name}: a normal map needs tangents");
        if name.starts_with("SM_") && !name.contains("_LOD") { assert!(s["nodes"].as_object().unwrap().values().any(|k| k == "ConvexPolygonShape3D"), "{name} has no collision: {}", s["nodes"]) }
    }

    // Clips, what happens in them, and the root's own way.
    let man = &out["scenes"]["SK_Man"];
    let clip = |c: &str| &man["clips"][c];
    assert!(clip("Walk")["loop"] == true && clip("Idle")["loop"] == true && clip("Combo")["loop"] == false, "{}", man["clips"]);
    assert!(clip("Walk")["markers"].as_array().unwrap().contains(&json!("footstep_foot_l")) && clip("Combo")["markers"].as_array().unwrap().contains(&json!("hit")), "{}", man["clips"]);
    assert!(clip("Combo")["calls"].as_array().unwrap().iter().any(|c| c[1] == "Events" && c[2] == "hit" && c[3] == "hand_r"), "{}", clip("Combo"));
    assert_eq!(man["root_motion"], "Skeleton3D:root");
    assert_eq!(out["heard"].as_array().unwrap().len(), 4, "two walks of two steps: {}", out["heard"]);
    near(&out["socket"], 0., 1e-4);
    for sole in ["sole", "sole_idle", "sole_far"] { near(&out[sole], 0., 1.) }
    // Asked for a pace and a way, the body goes so, with no jump where a clip begins again.
    assert!(out["tree"]["active"] == false && out["tree"]["root_motion"] == "Skeleton3D:root");
    for w in out["tree"]["went"].as_array().unwrap() {
        let (right, ahead) = (n(&w[0]), n(&w[1]));
        assert!((n(&w[2]) - right).abs() < 0.08 && (n(&w[3]) - ahead).abs() < 0.08 && n(&w[4]) < right.hypot(ahead) * 1.4 + 0.02, "asked and went, right and ahead, and fastest: {w}");
    }
    // What swings is kept out of the limbs, which lie from joint to joint.
    let swing = &out["swing"];
    assert!(swing["active"] == false && n(&swing["chains"]) >= 8. && swing["tail"] == true, "{swing}");
    for (limb, a, b) in [("thigh_l", "thigh_l", "calf_l"), ("calf_l", "calf_l", "foot_l")] {
        for (end, bone) in [(0, a), (1, b)] { for k in 0..3 { near(&swing["limbs"][limb][end][k], n(&out["bones"][bone][k]), 0.002) } }
    }

    // The ragdoll, in both of Godot's engines: off and met by nothing, bent as far as it should be and the right way
    // round, and at rest on the floor in one piece.
    let mut both = vec![out["ragdoll"].clone()];
    let mut text = std::fs::read_to_string(game.join("project.godot")).unwrap();
    text += "\n[physics]\n\n3d/physics_engine=\"Jolt Physics\"\n";
    std::fs::write(game.join("project.godot"), text).unwrap();
    both.push(read(&bin, &game)["ragdoll"].clone());
    assert_ne!(both[0]["engine"], both[1]["engine"]);
    for r in both {
        assert!(r["active"] == false && r["met_when_off"] == false && n(&r["bodies"]) >= 15. && (50. ..90.).contains(&n(&r["kilos"])), "{r}");
        for l in r["limits"].as_array().unwrap() {
            // GodotPhysics counts the second axis no further than a quarter turn.
            let far = |x: f64| if l[1] == "y" && r["engine"] != "Jolt Physics" { x.clamp(-90., 90.) } else { x };
            assert!((n(&l[2]) - far(n(&l[4]))).abs() < 6. && (n(&l[3]) - far(n(&l[5]))).abs() < 6., "{}: joint, axis, went, limits: {l}", r["engine"]);
        }
        let f = &r["fell"];
        assert!(n(&f["fastest"]) < 0.5 && n(&f["lowest"]) > -0.05 && n(&f["head"]) < 0.6 && n(&f["joints_apart"]) < 0.03, "{r}");
    }

    // What is changed there stays, and the rest is the recipe's anew.
    let flame = game.join("art/Flame.tres");
    let mine = std::fs::read_to_string(&flame).unwrap().replace("multiplier = 14", "multiplier = 3");
    std::fs::write(&flame, &mine).unwrap();
    std::fs::write(root.join("props.star"), std::fs::read_to_string(root.join("props.star")).unwrap().replace("like=\"wax\"", "like=\"jade\"").replace("power=14", "power=20")).unwrap();
    let a = export(&s, &root, "props.star", json!({}));
    assert_eq!(a["kept"], json!(["Flame.tres"]), "{a}");
    godot(&bin, &game, &["--import"]);
    let again = read(&bin, &game);
    near(&again["scenes"]["SM_Shrine"]["slots"]["Flame"]["emission_energy_multiplier"], 3., 0.);
    near(&again["scenes"]["SM_Shrine"]["slots"]["M_Shrine_Candle"]["subsurf_scatter_strength"], 0.4, 1e-4);
    let _ = std::fs::remove_dir_all(&root);
}
