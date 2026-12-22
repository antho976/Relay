//! `ue_model {art}` whole, as an agent calls it: the built CLI's `unreal-mcp`, relay-art's own export and a real
//! editor over Remote Control, without a window, in a project of its own. What it leaves is to be looked at.
//!
//! `RELAY_UE_ENGINE=/path/to/UE_5.9.0 RELAY_UE_SCRATCH=<empty folder> cargo test -p relay-cli --test unreal_real -- --ignored --nocapture`
//! with a relay-art on the PATH. A minute or two, most of it the exports and the first shaders.

use serde_json::{json, Value};
use std::io::{BufRead, BufReader, Write};
use std::path::{Path, PathBuf};
use std::process::{Child, ChildStdin, ChildStdout, Command, Stdio};

/// Stone to be seen close, painted, dense enough to be Nanite's.
const BLOCK: &str = r#"a = Asset("SM_Block")
a.add(solid.box((1, .5, .5)).weather("stone", age=.6, seed=5), "Stone")
a.texture({"Stone": tex.like("limestone", seed=1, age=.75, moss=.5)}).done()
"#;
/// Somebody in a robe that swings, who kneels: shapes that push the cloth out, half a hundred bones of it, and a
/// shape so large that a picture tells whether a clip moves it.
const MONK: &str = r##"f = Figure("SK_Monk")
f.human(masc=.8, weight=.6, tris=16000)
f.face("blink")
f.face("tall", [("head", .3, (0, 0, .5))])
f.twist()
f.add(cloth.wear("trousers", on=f), "Wool")
f.add(cloth.wear("dress", on=f), "Robe", swing=True)
f.texture(dict(tex.body(f), Robe=tex.like("cloth", color="#5a3b22"), Wool=tex.like("cloth", color="#2c2c30")), size=1024)
f.done(lods=[.4])
c = f.clip("Kneel")
c.go("kneel", hold=.5)
c.go("stand")
c.face("blink", [(0, 0), (.2, 1), (.4, 0)])
s = f.clip("Stretch", 1)
s.pose(0, {"head": (0, 0, 0)})
s.pose(1, {"head": (0, 0, 0)})
s.face("tall", [(0, 0), (1, 1)])
"##;
/// A crate whose picture repeats and lies beside the model, with a sparser version.
const CRATE: &str = r##"tex.tile("T_Oak", tex.like("wood", color="#7a5230"), size=512)
a = Asset("SM_Crate")
a.box((.5, .5, .5), at=(0, 0, .25), mat="Oak", bev=.01)
a.done(collide="hull", lods=[.5])
"##;
/// A clip more, in front of the others by the alphabet.
const BOW: &str = "b = f.clip(\"Bow\", .5)\nb.pose(0, {\"spine_03\": (0, 0, 0)})\nb.pose(.5, {\"spine_03\": (40, 0, 0)})\n";
const STAGE: &str = r#"import unreal
unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).new_level("/Game/Maps/Stage")
A = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
sun = A.spawn_actor_from_class(unreal.DirectionalLight, unreal.Vector(0, 0, 500), unreal.Rotator(pitch=-42, yaw=-125, roll=0))
A.spawn_actor_from_class(unreal.SkyAtmosphere, unreal.Vector(0, 0, 0))
sky = A.spawn_actor_from_class(unreal.SkyLight, unreal.Vector(0, 0, 300)).light_component
sky.set_editor_property("real_time_capture", True)
floor = A.spawn_actor_from_object(unreal.load_asset("/Engine/BasicShapes/Plane"), unreal.Vector(0, 0, 0))
floor.set_actor_scale3d(unreal.Vector(20, 20, 1))
block = A.spawn_actor_from_object(unreal.load_asset("/Game/Stone/SM_Block"), unreal.Vector(0, 0, 26))
block.set_actor_label("Block")
A.spawn_actor_from_object(unreal.load_asset("/Game/Props/SM_Crate"), unreal.Vector(-20, 110, 0)).set_actor_label("Crate")
unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).save_current_level()
"#;
/// What the parent material came to: a material that did not compile draws the engine's checker and says so here.
const MATERIAL: &str = r#"import unreal
m = unreal.load_asset("/Game/Relay/M_Art")
s = unreal.MaterialEditingLibrary.get_statistics(m)
n = unreal.load_asset("/Game/Stone/SM_Block").get_editor_property("nanite_settings")
{"pixel": s.num_pixel_shader_instructions, "samples": s.num_pixel_texture_samples, "nanite": n.get_editor_property("enabled"), "fallback": n.get_editor_property("fallback_percent_triangles"),
 "drawn": unreal.load_asset("/Game/Stone/SM_Block").get_num_triangles(0), "file": unreal.load_asset("/Game/Stone/SM_Block").get_static_mesh_description(0).get_triangle_count()}
"#;

const CRATES: &str = r#"import unreal
mi = unreal.load_asset("/Game/Props/MI_Oak")
E = unreal.MaterialEditingLibrary
[unreal.load_asset("/Game/Props/SM_Crate").get_num_lods()] + [[n, unreal.load_asset("/Game/Props/" + n).get_editor_property("srgb")] for n in ("T_Oak_BC", "T_Oak_N", "T_Oak_ORM")] + [E.get_material_instance_texture_parameter_value(mi, n).get_name() for n in ("BaseColorMap", "NormalMap", "ORMMap")] + [unreal.load_asset(p).get_editor_property("flip_green_channel") for p in ("/Game/Props/T_Oak_N", "/Game/Stone/T_Block_N")]
"#;

struct Agent { child: Child, to: ChildStdin, from: BufReader<ChildStdout> }

impl Agent {
    fn call(&mut self, tool: &str, args: Value) -> Value {
        let started = std::time::Instant::now();
        writeln!(self.to, "{}", json!({"jsonrpc": "2.0", "id": 1, "method": "tools/call", "params": {"name": tool, "arguments": args}})).unwrap();
        let mut line = String::new();
        self.from.read_line(&mut line).unwrap();
        let reply: Value = serde_json::from_str(&line).unwrap();
        let text = reply["result"]["content"][0]["text"].as_str().unwrap_or_else(|| panic!("{reply}"));
        println!("\n{tool} {} ({:.1} s)\n{text}", args.to_string().chars().take(160).collect::<String>(), started.elapsed().as_secs_f64());
        serde_json::from_str(text).unwrap_or_else(|_| json!(text))
    }
}

impl Drop for Agent {
    fn drop(&mut self) {
        let _ = self.call("ue_editor", json!({"action": "quit", "save": false, "force": true}));
        let _ = self.child.kill();
        let _ = self.child.wait();
    }
}

fn strings(of: &Value) -> Vec<&str> { of.as_array().into_iter().flatten().filter_map(Value::as_str).collect() }

#[test]
#[ignore]
fn a_recipe_comes_into_a_real_editor_and_again() {
    let engine = std::env::var("RELAY_UE_ENGINE").expect("RELAY_UE_ENGINE names the engine's folder");
    let root = PathBuf::from(std::env::var_os("RELAY_UE_SCRATCH").expect("RELAY_UE_SCRATCH is an empty folder")).canonicalize().unwrap();
    assert!(std::fs::read_dir(&root).unwrap().next().is_none(), "{} is not empty", root.display());
    let write = |file: &str, text: &str| { let path = root.join(file); std::fs::create_dir_all(path.parent().unwrap()).unwrap(); std::fs::write(path, text).unwrap(); };
    let plugins = ["PythonScriptPlugin", "EditorScriptingUtilities", "SequencerScripting", "RemoteControl"].map(|name| json!({"Name": name, "Enabled": true}));
    write("Whole.uproject", &json!({"FileVersion": 3, "Plugins": plugins}).to_string());
    std::fs::create_dir_all(root.join("Content")).unwrap();
    write("Art/block.star", BLOCK);
    write("Art/monk.star", MONK);
    write("Art/crate.star", CRATE);
    let mut child = Command::new(env!("CARGO_BIN_EXE_relay")).arg("unreal-mcp").current_dir(&root)
        .env("UE_ROOT", engine).env("UE_PROJECT", root.join("Whole.uproject")).env_remove("RELAY_SESSION").env_remove("RELAY_WORKTREE").env_remove("UE_REMOTE_CONTROL_URL")
        .stdin(Stdio::piped()).stdout(Stdio::piped()).spawn().unwrap();
    let mut agent = Agent { to: child.stdin.take().unwrap(), from: BufReader::new(child.stdout.take().unwrap()), child };
    let up = agent.call("ue_editor", json!({"action": "launch"}));
    assert_eq!(up["reachable"], true, "{up}");

    let block = agent.call("ue_model", json!({"art": "Art/block.star", "into": "/Game/Stone"}));
    assert!(block["ok"] == true && strings(&block["new"]).contains(&"SM_Block"), "{block}");
    let monk = agent.call("ue_model", json!({"art": "Art/monk.star", "into": "/Game/Monk"}));
    assert!(monk["ok"] == true && strings(&monk["new"]).contains(&"A_Monk_Stretch"), "{monk}");
    assert!(monk["checked"]["SK_Monk"]["bones"].as_u64() > Some(100) && monk["checked"]["SK_Monk"]["faces"].as_u64() > Some(2), "{monk}");
    let crate_ = agent.call("ue_model", json!({"art": "Art/crate.star", "into": "/Game/Props"}));
    assert!(crate_["ok"] == true && ["SM_Crate", "MI_Oak", "T_Oak_BC", "T_Oak_N", "T_Oak_ORM"].iter().all(|name| strings(&crate_["new"]).contains(name)), "{crate_}");
    // Green points down in a picture relay-art writes for Unreal, and up in one inside a .glb, which is turned round.
    let told = agent.call("ue_python", json!({"code": CRATES}));
    assert_eq!(told["result"], "[2, ['T_Oak_BC', True], ['T_Oak_N', False], ['T_Oak_ORM', False], 'T_Oak_BC', 'T_Oak_N', 'T_Oak_ORM', False, True]", "{told}");
    let kneel = agent.call("ue_python", json!({"code": "import unreal\n[str(n) for n in unreal.AnimationLibrary.get_animation_curve_names(unreal.load_asset('/Game/Monk/A_Monk_Kneel'), unreal.RawCurveTrackTypes.RCT_FLOAT)]"}));
    assert!(kneel.to_string().contains("fold_01"), "{kneel}");

    agent.call("ue_python", json!({"code": STAGE}));
    let material = agent.call("ue_python", json!({"code": MATERIAL}));
    assert!(material.to_string().contains("'nanite': True"), "{material}");
    // The block close, as it is drawn and by its fallback, and the monk.
    let shot = |agent: &mut Agent, camera: Value| agent.call("ue_screenshot", json!({"camera": camera, "width": 1280, "height": 800, "fov": 40}));
    let near = json!({"location": [-95, -150, 95], "rotation": [-22, 57, 0]});
    shot(&mut agent, near.clone());
    agent.call("ue_python", json!({"console": "r.Nanite 0"}));
    shot(&mut agent, near);
    agent.call("ue_python", json!({"console": "r.Nanite 1"}));
    for (clip, times) in [("A_Monk_Stretch", json!([0, 1])), ("A_Monk_Kneel", json!([0, 1.6, 2.6]))] {
        agent.call("ue_anim", json!({"images": true, "mesh": "/Game/Monk/SK_Monk", "animation": format!("/Game/Monk/{clip}"), "times": times, "views": ["front", "right"], "width": 640, "height": 800}));
    }
    let log = std::fs::read_to_string(root.join("Saved/Logs/Whole.log")).unwrap_or_default();
    let bad: Vec<&str> = log.lines().filter(|line| line.contains("M_Art") && (line.contains("Failed to compile") || line.contains("Error"))).collect();
    assert!(bad.is_empty(), "{bad:#?}");

    // The recipe with a clip more: all the rest stays what it is.
    write("Art/monk.star", &format!("{MONK}{BOW}"));
    let again = agent.call("ue_model", json!({"art": "Art/monk.star"}));
    assert_eq!((&again["ok"], &again["new"]), (&json!(true), &json!(["A_Monk_Bow"])), "{again}");
    let same = agent.call("ue_model", json!({"art": "Art/block.star"}));
    assert!(same["ok"] == true && same["saved"] == 0 && same["holds"]["in the open level"] == 1, "{same}");
    // Another colour of wood; and the crate was moved to another folder meanwhile, by somebody in the editor.
    let moved = agent.call("ue_python", json!({"code": "import unreal\nunreal.EditorAssetLibrary.rename_asset('/Game/Props/SM_Crate', '/Game/Old/SM_Crate')"}));
    assert_eq!(moved["result"], "True", "{moved}");
    write("Art/crate.star", &CRATE.replace("#7a5230", "#30517a").replace("(.5, .5, .5)", "(.5, .5, .6)").replace(".25)", ".3)"));
    let blue = agent.call("ue_model", json!({"art": "Art/crate.star"}));
    assert!(blue["ok"] == true && blue["new"].is_null() && ["SM_Crate", "T_Oak_BC"].iter().all(|name| strings(&blue["renewed"]).contains(name)), "{blue}");
    shot(&mut agent, json!({"location": [-300, 0, 160], "rotation": [-20, 20, 0]}));
    let pictures = Path::new(&root).join("Saved/Relay");
    println!("\npictures under {}", pictures.display());
}
