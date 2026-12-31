//! `relay unreal-mcp` — the Unreal Engine plugin's MCP server (D159).
//!
//! Stdio JSON-RPC, like `relay mcp`, but it never touches the Relay bus: it works on the
//! Unreal project in the agent's checkout and on the Unreal editor running beside it. Offline
//! tools read the `.uproject`, run UnrealBuildTool and tail the editor log. Live tools talk to
//! the editor's Remote Control web server (plain HTTP on localhost, port 30010 by default) and
//! run editor Python through `PythonScriptLibrary`, which is how an agent edits binary assets
//! it cannot open as text.
//!
//! Environment: `UE_PROJECT` (a `.uproject` path) overrides discovery, `UE_ROOT` names the
//! engine directory (the one holding `Engine/`), `UE_REMOTE_CONTROL_URL` the editor endpoint
//! and `UE_REMOTE_CONTROL_PASSPHRASE` its passphrase when one is required.

use crate::mcp::tool;
use anyhow::{anyhow, bail, Context, Result};
use serde_json::{json, Map, Value};
use std::io::{Read, Write};
use std::net::{TcpStream, ToSocketAddrs};
use std::path::{Path, PathBuf};
use std::process::Command;
use std::time::Duration;

const DEFAULT_REMOTE: &str = "http://127.0.0.1:30010";
const PYTHON_LIBRARY: &str = "/Script/PythonScriptPlugin.Default__PythonScriptLibrary";
/// Editor plugins the live tools depend on, by `.uproject` plugin name.
const BRIDGE_PLUGINS: [&str; 3] = ["RemoteControl", "PythonScriptPlugin", "EditorScriptingUtilities"];
/// Folders a project scan never enters: generated, cached or version-control state.
const SKIP_DIRS: [&str; 7] = ["Binaries", "Intermediate", "Saved", "DerivedDataCache", ".git", "node_modules", ".relay"];
const MAX_OUTPUT: usize = 60_000;
/// The largest reply read from the editor. A script printing in a loop over every asset is
/// refused here rather than held in memory several times over (RA-292).
const MAX_REPLY: u64 = 64 * 1024 * 1024;
/// Tools that act on the running editor. Each first checks the editor has this checkout's
/// project open: an agent in a worktree would otherwise edit assets in a different copy.
/// `ue_editor` is not one: the lock is a file, and releasing it must work when the editor
/// has crashed or been closed.
const LIVE: [&str; 16] = ["ue_python", "ue_toolset", "assets.find", "ue_level_actors", "python.console",
    "ue_screenshot", "anim.measure", "anim.clips", "anim.images", "ue_play", "assets.blueprint",
    "assets.audit", "assets.refs", "assets.table", "ue_profile", "ue_model"];
/// Live tools that change editor state, and so need the editor lock.
const MUTATING: [&str; 10] = ["ue_python", "ue_toolset", "python.console", "ue_screenshot", "anim.images",
    "ue_play", "ue_profile", "assets.table", "assets.blueprint", "ue_model"];
/// A lock nobody has used for this long is free to take.
const LOCK_IDLE: Duration = Duration::from_secs(15 * 60);
/// How often a call in flight refreshes the lock's idle clock, well inside `LOCK_IDLE`.
const LOCK_HEARTBEAT: Duration = Duration::from_secs(60);
/// Log lines a tool returns: the first half and the last half of what matched.
const MAX_LOG_LINES: usize = 300;

// Every script gets the character frame and bone naming shared with the Blender tools.
const PY_COMMON: &str = concat!(include_str!("unreal_py/common.py"), "\n", include_str!("rig_frame.py"));
const PY_PROJECT_CHECK: &str = include_str!("unreal_py/project_check.py");
const PY_CAPTURE: &str = include_str!("unreal_py/capture.py");
// The checks are shared with blender_anim_inspect (`anim_rules.py`); the script only poses the skeleton.
const PY_ANIM_INSPECT: &str = concat!(include_str!("anim_rules.py"), "\n", include_str!("unreal_py/anim_inspect.py"));
const PY_ANIM_PREVIEW: &str = include_str!("unreal_py/anim_preview.py");
const PY_ANIM_STATE: &str = include_str!("unreal_py/anim_state.py");
const PY_TOOLSET: &str = include_str!("unreal_py/toolset.py");
const PY_FIND: &str = include_str!("unreal_py/find_assets.py");
const PY_LEVEL: &str = include_str!("unreal_py/level.py");
const PY_PLAY: &str = include_str!("unreal_py/play.py");
const PY_BLUEPRINT_INFO: &str = include_str!("unreal_py/blueprint_info.py");
const PY_ASSET_AUDIT: &str = include_str!("unreal_py/asset_audit.py");
const PY_ASSET_REFS: &str = include_str!("unreal_py/asset_refs.py");
const PY_DATA_TABLE: &str = include_str!("unreal_py/data_table.py");
const PY_IMPORT_FBX: &str = include_str!("unreal_py/import_fbx.py");
const PY_PREVIEW_ASSET: &str = include_str!("unreal_py/preview_asset.py");

#[path = "unreal_model.rs"]
mod model;
pub(crate) use model::show_imported;

pub fn serve() -> Result<u8> {
    crate::mcp::serve_sync(handle, lane)
}

/// Everything that drives the editor, builds or launches it shares one editor and waits its
/// turn (the editor lock names this server's holder, so it cannot keep two of its own calls
/// apart); reading the project, the log and crash reports runs beside a long build (RA-061).
/// A film waits too: one turn on the machine at a time is this server's (`engine_turn`).
fn lane(name: &str, args: &Value) -> crate::mcp::Lane {
    let does = does(name, args).unwrap_or(name);
    let reads = matches!(does, "ue_project_info" | "ue_api" | "ue_log" | "editor.status" | "log.crash" | "anim.films")
        || does == "editor.check" && args["fix"] != true;
    if reads { crate::mcp::Lane::Parallel } else { crate::mcp::Lane::Serial }
}

/// What a call is, for the tools that are several in one: an agent pays for each tool's name and
/// schema, so what belongs together is one tool with an `action`, and here it is taken apart
/// again. The names these had until plugin 2.3 still answer, for an agent started before.
fn does<'a>(name: &'a str, args: &Value) -> Result<&'a str> {
    let action = args["action"].as_str();
    Ok(match (name, action) {
        ("ue_editor", None | Some("status")) | ("ue_editor_status", _) => "editor.status",
        ("ue_editor", Some("launch")) | ("ue_editor_launch", _) => "editor.launch",
        ("ue_editor", Some("quit")) | ("ue_editor_quit", _) => "editor.quit",
        ("ue_editor", Some("release")) | ("ue_editor_lock", _) => "editor.lock",
        ("ue_editor", Some("check")) | ("ue_setup_check", _) => "editor.check",
        ("ue_editor", Some(other)) => bail!("ue_editor: no action {other:?}; it is status, launch, quit, release or check"),
        ("ue_assets", Some("find")) | ("ue_search_assets", _) => "assets.find",
        ("ue_assets", Some("refs")) | ("ue_asset_refs", _) => "assets.refs",
        ("ue_assets", Some("audit")) | ("ue_asset_audit", _) => "assets.audit",
        ("ue_assets", Some("blueprint")) | ("ue_blueprint_info", _) => "assets.blueprint",
        ("ue_assets", Some("export" | "import")) | ("ue_data_table", _) => "assets.table",
        ("ue_assets", other) => bail!("ue_assets: no action {:?}; it is find, refs, audit, blueprint, export or import", other.unwrap_or_default()),
        ("ue_anim", _) if args["films"].is_array() => "anim.films",
        ("ue_anim", _) if args["clips"].is_string() => "anim.clips",
        ("ue_anim", _) if args["images"] == true => "anim.images",
        ("ue_anim", _) | ("ue_anim_inspect", _) => "anim.measure",
        ("ue_anim_preview", _) => "anim.images",
        ("ue_python", _) if args["console"].is_string() => "python.console",
        ("ue_console", _) => "python.console",
        ("ue_log", _) if !args["crash"].is_null() => "log.crash",
        ("ue_crash", _) => "log.crash",
        _ => name,
    })
}

const SERVER: crate::mcp::PluginServer = crate::mcp::PluginServer {
    name: "unreal",
    title: "Unreal Engine (Relay plugin)",
    instructions: "Unreal Engine for the project in this checkout. Start with ue_project_info. Without an editor: ue_api (the engine's C++), ue_build, ue_log, ue_film, ue_run_tests. For the rest ue_editor launch starts one with no window. ue_toolset reaches Epic's own editor tools, and ue_play proves that the game works. The skill unreal-pipeline says how.",
    at_hand: AT_HAND,
    tools,
    call,
};

/// What nearly every Unreal chat calls first: given whole at its start, since looking one up costs
/// a round of the model. Each is read by every chat, so these are kept short (a test holds the sum).
const AT_HAND: &[&str] = &["ue_project_info", "ue_build", "ue_api", "ue_log", "ue_editor", "ue_python"];

fn handle(message: &Value) -> Option<Value> {
    crate::mcp::plugin_reply(&SERVER, message)
}

fn tools() -> Vec<Value> {
    vec![
        tool("ue_project_info",
            "This checkout's Unreal project: engine, modules, plugins, targets, config, maps, asset counts, log path.",
            json!({}), &[], true),
        tool("ue_build",
            "Build the project's C++. files compiles only those .cpp, in seconds and beside an open editor: use it as you write. restart_editor builds, then restarts the editor on the new code (Linux has no Live Coding); a mistake leaves the editor running. A failure lists each mistake once and the include, module or plugin that is missing.",
            json!({
                "files":{"type":"array","items":{"type":"string"},"description":"Compile, don't link: Source/MyGame/Door.cpp"},
                "restart_editor":{"type":"boolean"},
                "save":{"type":"boolean","description":"Before the restart; default true"},
                "force":{"type":"boolean","description":"As in ue_editor quit"},
                "target":{"type":"string","description":"Default: the Editor target"},
                "platform":{"type":"string","description":"Linux, Win64, Mac; default this one"},
                "configuration":{"type":"string","enum":["Debug","DebugGame","Development","Test","Shipping"]},
                "timeout_s":{"type":"integer","minimum":30,"maximum":7200}
            }), &[], false),
        tool("ue_api",
            "The exact C++ of this engine and project, from the headers on disk: a type with its members, or one function or property (base classes included), with its #include, Build.cs module, plugin and deprecations. Before writing against an API you are not sure of; faster than grepping the engine.",
            json!({
                "names":{"type":"array","items":{"type":"string"},"description":"UCharacterMovementComponent, ACharacter::Jump, or SetLeaderPoseComponent alone"},
                "members":{"type":"string","description":"Regex: only these members of a type"},
                "body":{"type":"boolean","description":"Also the definition from the .cpp"}
            }), &["names"], true),
        tool("ue_log",
            "The project's log: every different error and warning once with its count, then the last lines.",
            json!({
                "filter":{"type":"string","description":"Regex: the lines that match instead"},
                "lines":{"type":"integer","minimum":1,"maximum":5000,"description":"Default 120; without filter, the plain end of the log"},
                "file":{"type":"string","description":"Another file under Saved/Logs"},
                "crash":{"type":"integer","minimum":0,"description":"A crash report's message and call stack; 0 = the latest"}
            }), &[], true),
        tool("ue_editor",
            "This checkout's own Unreal editor. launch starts it off-screen and waits until it answers. status: whether it runs, and who drives it. quit saves and closes it, and refuses when something cannot be saved. release gives up the lock that changing tools take. check: what keeps the tools from an editor the person opened.",
            json!({
                "action":{"type":"string","enum":["status","launch","quit","release","check"],"description":"Default status"},
                "timeout_s":{"type":"integer","minimum":30,"maximum":3600,"description":"launch: default 900"},
                "offscreen":{"type":"boolean","description":"launch: false opens a window on the person's screen, only when they ask"},
                "extra_args":{"type":"array","items":{"type":"string"},"description":"launch"},
                "memory_gb":{"type":"number","minimum":0.5,"maximum":512,"description":"launch: the most it takes; default what it took here before, else 6"},
                "gpu_gb":{"type":"number","minimum":0,"maximum":512,"description":"Likewise, default 5.5"},
                "save":{"type":"boolean","description":"quit: default true"},
                "force":{"type":"boolean","description":"quit: end one that does not answer, losing unsaved work. Only when the human says so"},
                "fix":{"type":"boolean","description":"check: write the plugins and settings into the project's shared files"}
            }), &[], false),
        tool("ue_python",
            "Run Python in the editor (import unreal): returns what it printed, its log lines and the last expression. Wrap asset or level changes in `with unreal.ScopedEditorTransaction(\"...\"):` and save what you change.",
            json!({
                "code":{"type":"string"},
                "console":{"type":"string","description":"Instead: a console command, e.g. r.ScreenPercentage 75"},
                "timeout_s":{"type":"integer","minimum":5,"maximum":1800,"description":"Default 120"}
            }), &[], false),
        tool("ue_toolset",
            "Epic's own editor tools (UE 5.8+: about 2300 in 118 toolsets) for Blueprint graphs as text, UMG, materials, Niagara, StateTree, behavior trees, PCG, Control Rig, MetaSound, Sequencer, GAS, levels and more. query finds tools with their signatures; names describes them; calls runs a list in order and stops at the first error. Prefer it to your own Python when a tool fits.",
            json!({
                "query":{"type":"string","description":"What you want to do, e.g. 'add state tree task'. Empty lists the toolsets"},
                "names":{"type":"array","items":{"type":"string"},"description":"Tools (BlueprintDslToolset.Write) or whole toolsets (PCGToolset) to describe"},
                "calls":{"type":"array","items":{"type":"object","properties":{
                    "tool":{"type":"string"},"args":{"type":"object","description":"By name. A ref takes an object or asset path, a vec [x,y,z], a rot [pitch,yaw,roll]; \"$name.field\" takes an earlier call's result"},
                    "as":{"type":"string","description":"Name for this result"}},"required":["tool"]}},
                "stop_on_error":{"type":"boolean","description":"Default true"},
                "limit":{"type":"integer","minimum":500,"maximum":60000,"description":"Characters kept of each result, default 20000"},
                "wait":{"type":"boolean","description":"Wait again for calls that outlasted timeout_s"},
                "timeout_s":{"type":"integer","minimum":5,"maximum":1800,"description":"Default 100"}
            }), &[], false),
        tool("ue_assets",
            "The project's assets. find: by name, class and folder. refs: what one uses and what uses it; run it before renaming, moving or deleting. audit: bad textures, meshes without collision or LODs, missing references, redirectors, changed sources, with fixes. blueprint: Blueprints as text, and compile. export, import: a Data Table to and from CSV or JSON.",
            json!({
                "action":{"type":"string","enum":["find","refs","audit","blueprint","export","import"]},
                "query":{"type":"string","description":"find: fragment of the asset's name"},
                "class_names":{"type":"array","items":{"type":"string"},"description":"find: e.g. StaticMesh, Blueprint, Material, World"},
                "path":{"type":"string","description":"refs, export, import: the asset. find, audit, blueprint: a folder, default /Game"},
                "paths":{"type":"array","items":{"type":"string"},"description":"blueprint: these Blueprints"},
                "compile":{"type":"boolean","description":"blueprint: compile them and return the compiler's lines"},
                "checks":{"type":"array","items":{"type":"string","enum":["textures","meshes","references","redirectors","sources"]},"description":"audit: only these"},
                "depth":{"type":"integer","minimum":1,"maximum":4,"description":"refs"},
                "file":{"type":"string","description":"export, import: relative to the project root, .csv or .json"},
                "limit":{"type":"integer","minimum":1,"maximum":5000}
            }), &["action"], false),
        tool("ue_level_actors",
            "The open level as rows: label, class, location, size in cm, yaw, folder. check lists what is wrong instead: things that float, sink or stand twice in one place, missing meshes and materials, a blocked PlayerStart, no light. Run it after changing a level.",
            json!({
                "check":{"type":"boolean"},
                "class_filter":{"type":"string","description":"Case-insensitive fragment of the class name"},
                "name_filter":{"type":"string","description":"Case-insensitive fragment of the actor label"},
                "selected_only":{"type":"boolean"},
                "limit":{"type":"integer","minimum":1,"maximum":5000,"description":"Default 200 rows, or 400 things checked"}
            }), &[], true),
        tool("ue_screenshot",
            "Pictures of the level: of actors, from views relative to the first one's facing; from a camera; or, with neither, from the editor's viewport. isolate hides what stands around them. coverage says how much of the picture they fill (0: not drawn).",
            json!({
                "actors":{"type":"array","items":{"type":"string"},"description":"Actor labels or paths to frame"},
                "views":{"type":"array","items":{"type":"string","enum":["front","back","left","right","top","three_quarter","three_quarter_left"]},"description":"Default front, right, three_quarter"},
                "camera":{"type":"object","properties":{"location":{"type":"array","items":{"type":"number"}},"rotation":{"type":"array","items":{"type":"number"},"description":"[pitch, yaw, roll]"}}},
                "forward":{"type":"array","items":{"type":"number"},"description":"Override the facing used for named views"},
                "isolate":{"type":"boolean"},
                "coverage":{"type":"boolean"},
                "width":{"type":"integer","minimum":64,"maximum":1920},
                "height":{"type":"integer","minimum":64,"maximum":1080},
                "fov":{"type":"number","minimum":10,"maximum":120}
            }), &[], false),
        tool("ue_anim",
            "Judge movement. films compares two films of ue_film without an editor: what moved, faults gone and new, both pictures of a face or hand side by side; one film gives its faults again, or with faces each spoken line's curves. clips lists the animations that changed since the last good state. With mesh: measure an animation, for any skeleton and held item, or see it: images gives pictures of a posed copy. Per sample time, in the character's own frame ([forward, right, up] cm): where tracked bones, sockets and items are; grip distances; clearance of items to the body and to a partner; contacts that must touch or stay apart; feet below ground. Returns problems and passed.",
            json!({
                "films":{"type":"array","items":{"type":"string"},"description":"One or two names under Saved/Relay/Film, or folders"},
                "person":{"type":"string","description":"films: only this one"},
                "part":{"type":"string","enum":["face","hands","left hand","right hand","feet","body"],"description":"films: a picture cut to it, at times or where it moved most"},
                "faces":{"type":"boolean"},
                "clips":{"type":"string","description":"A folder, /Game/Characters: all animations in it against the good state"},
                "keep":{"type":"boolean","description":"clips: this is the good state from now on"},
                "mesh":{"type":"string","description":"Skeletal mesh asset path"},
                "animation":{"type":"string","description":"Animation sequence path; omit for the reference pose"},
                "times":{"type":"array","items":{"type":"number"}},
                "samples":{"type":"integer","minimum":1,"maximum":60,"description":"Evenly spaced samples when times is omitted, default 9; 4 with images, at most 8"},
                "images":{"type":"boolean","description":"Pictures instead of numbers"},
                "views":{"type":"array","items":{"type":"string"},"description":"images: front, back, left, right, top, three_quarter; default front and right"},
                "width":{"type":"integer"},"height":{"type":"integer"},"isolate":{"type":"boolean"},"settle_ms":{"type":"integer","description":"images: wait for a pose, default 400"},
                "location":{"type":"array","items":{"type":"number"},"description":"images: where to stand it"},
                "track":{"type":"array","items":{"type":"string"},"description":"Points to report: bone or socket, partner:<bone>, item:<name>:<socket|end_a|end_b|origin|center>"},
                "attachments":{"type":"array","items":{"type":"object","properties":{
                    "name":{"type":"string"},"mesh":{"type":"string","description":"Static or skeletal mesh of the item"},
                    "socket":{"type":"string","description":"Character bone or socket it hangs from"},
                    "location":{"type":"array","items":{"type":"number"}},"rotation":{"type":"array","items":{"type":"number"},"description":"[pitch, yaw, roll] offset"},
                    "grips":{"type":"array","items":{"type":"object","properties":{"socket":{"type":"string"},"bone":{"type":"string"},"tolerance":{"type":"number"}}}}
                },"required":["name","mesh","socket"]}},
                "partner":{"type":"object","properties":{
                    "mesh":{"type":"string"},"animation":{"type":"string"},
                    "location":{"type":"array","items":{"type":"number"},"description":"In this character's mesh space, cm"},
                    "yaw":{"type":"number","description":"Degrees, default 180 (facing back)"},
                    "time_offset":{"type":"number"}
                },"required":["mesh"]},
                "contacts":{"type":"array","items":{"type":"object","properties":{
                    "a":{"type":"string"},"b":{"type":"string"},"expect":{"type":"string","enum":["touch","apart"]},
                    "distance":{"type":"number"},"window":{"type":"array","items":{"type":"number"},"description":"[start, end] seconds"}
                },"required":["a","b"]}},
                "body_radius":{"type":"number","description":"Body thickness around bones for clipping, default 8 cm"},
                "touch_distance":{"type":"number","description":"Default 5 cm"}
            }), &[], false),
        tool("ue_play",
            "Play the game in the editor and judge it: presses keys and clicks at their times (input), samples values (track), checks what should happen (expect), takes pictures and runs your Python (probe) at checkpoints, and returns all of it with the errors logged. The proof for gameplay and UI.",
            json!({
                "input":{"type":"array","items":{"type":"object","properties":{
                    "at":{"type":"number","description":"Seconds after start"},"key":{"description":"W, SpaceBar, LeftMouseButton, MouseX, Gamepad_LeftX…; a list presses them together"},
                    "action":{"type":"string","description":"An Input Action's path, instead of key"},"hold":{"type":"number","description":"Seconds; 0 = a tap"},
                    "click":{"type":"string","description":"Instead of a key: the text or name of the widget to click"},
                    "value":{"description":"For an axis: a number or [x,y,z]; default 1"}}}},
                "track":{"type":"object","additionalProperties":{"type":"string"},"description":"Name -> Python expression over world, pawn, pc, unreal, actor('label, name or class'), screen() (the texts on screen), e.g. {\"health\": \"pawn.get_editor_property('Health')\"}; default the pawn's x, y, z and speed"},
                "from":{"type":"array","items":{"type":"number"},"description":"Start the player at [x, y, z, yaw] instead of the PlayerStart"},
                "expect":{"type":"array","items":{"type":"object","properties":{
                    "that":{"type":"string","description":"Python over the tracked names, e.g. 'speed > 300'"},
                    "at":{"type":"number","description":"True at this second"},"by":{"type":"number","description":"True at some moment up to this second"},"when":{"type":"string","enum":["always"],"description":"True in every frame"}},"required":["that"]}},
                "every":{"type":"number","description":"Seconds between samples kept, default a twentieth of the session"},
                "mode":{"type":"string","enum":["pie","simulate"],"description":"Default pie"},
                "seconds":{"type":"number","minimum":1,"maximum":300,"description":"How long to play, default 5"},
                "checkpoints":{"type":"array","items":{"type":"number"},"description":"Seconds after start to screenshot and probe; default the end"},
                "screenshots":{"type":"boolean","description":"Default true, or false with expect and no checkpoints. What the player sees, UI included"},
                "width":{"type":"integer","description":"With height: a picture of this size, without any UI"},"height":{"type":"integer"},
                "console":{"type":"array","items":{"type":"string"},"description":"Console commands to run right after play starts, e.g. cheats or 'slomo 0.5'"},
                "probe":{"type":"string","description":"Python run at each checkpoint with `unreal` and `world` (the game world); print what you want to see"},
                "log_filter":{"type":"string","description":"Regex over new log lines; default errors, warnings, ensures and Blueprint runtime errors"},
                "stop":{"type":"boolean","description":"Stop at the end (default true)"},
                "stop_existing":{"type":"boolean","description":"End a session that is already running first"},
                "outside":{"type":"object","description":"Also a picture from outside the player's camera at each checkpoint, e.g. arms and guns from the side: {target: 'player' or an actor, views: [...], offset or look_at: [forward, right, up] cm, distance, fov}. An actor is shown whole unless you say from where"}
            }), &[], false),
        tool("ue_profile",
            "Measure performance in play with Unreal's CSV profiler: average, 95th percentile and worst of frame, game thread, render thread and GPU times, what costs most, and the slowest frames.",
            json!({
                "seconds":{"type":"number","minimum":2,"maximum":120,"description":"Default 10"},
                "warmup":{"type":"number","minimum":0,"maximum":60,"description":"Seconds before recording, default 3"},
                "play":{"type":"boolean","description":"Default true; false measures the editor's world"},
                "console":{"type":"array","items":{"type":"string"}}
            }), &[], false),
        tool("ue_model",
            "One model in both places, the game and Relay's Design tab, where the person turns it and plays its clips. asset shows a mesh of the game there, with its materials and clips; design makes one drawn there a static mesh of the game, or a screen drawn there (a frame) a Widget Blueprint with its layout, buttons and fonts. art brings an Art recipe or .glb files into the game whole: meshes, skeletons, every clip, textures, materials, LODs, collision, faces, ragdolls; the call for every import of them, the second too. Again after a change: the same card and the same asset get it. Answers the link for your reply.",
            json!({
                "asset":{"type":"string","description":"Static mesh, skeletal mesh or animation, /Game/Enemies/SKM_Crab"},
                "to":{"type":"string","description":"With asset: written there instead of shown, a .glb at rest to lay clothes and armour on: art/in/body.glb. Its bones, weights, UVs; clips named in clips. A MetaHuman's body is /MetaHumanCharacter/Body/IdentityTemplate/SKM_Body with that plugin on, or your own character's"},
                "clips":{"type":"array","items":{"type":"string"},"description":"Animations to take along; default its skeleton's, the 12 nearest, and none with to. [] for none"},
                "clip":{"type":"string","description":"The one it is first seen in; default its idle"},
                "design":{"type":"string","description":"Instead of asset: the link of a <model> or a <frame>, relay:design/12/stool"},
                "art":{"type":["string","array"],"items":{"type":"string"},"description":"Instead of asset: an Art recipe (exported first, with its checks), a .glb, a folder, or a list of .glb files and pictures. What is there is renewed in place, so actors, sequences and Blueprints keep it; what did not change is left alone; then size, bones, every clip's length and poses, textures and the open level are checked against the files. lost comes first in the answer: tell the person"},
                "accept":{"type":"array","items":{"type":"object"},"description":"art, a recipe: checks that may fail, as art_export takes them, [{check, of, why}]"},
                "assets":{"type":"array","items":{"type":"string"},"description":"art, a recipe: only these of it"},
                "skeleton":{"type":"string","description":"art: the skeleton its bones are of, when not its own"},
                "on":{"type":"string","description":"art, what is worn: the body in the game that wears it, the one `to` wrote. It goes on that body's skeleton; what it hides (<name>_Hides.png) is left out of a copy of the body; BP_<name> has both, the body leading; what hung(loose=) left loose swings (Chaos Cloth)"},
                "material":{"type":"string","description":"art: the project's parent for new material instances; default /Game/Relay/M_Art"},
                "materials":{"type":"object","additionalProperties":{"type":"string"},"description":"art: a slot of the file -> the project's material for it"},
                "nanite":{"type":"boolean","description":"art: for new static meshes; default from 10,000 triangles"},
                "landscape":{"type":["boolean","string"],"description":"art: land a recipe wrote for one (terrain(name=)) also as a real Landscape in the open level, or renewed there; or the project's material for it. 5.9"},
                "place":{"type":["boolean","string"],"description":"art, a recipe with a world.place(): stand it up, its copies as instances, its sky, sun, fog, water and a camera. \"/Game/Maps/Vale\": in a level of its own, made or opened, and saved. true: in the open level, which is left unsaved and keeps its own sun and sky"},
                "all":{"type":"boolean","description":"art: renew what did not change too, and put the file's own back where a person changed a ragdoll's bodies or a Landscape's lowest layer"},
                "save_anyway":{"type":"boolean","description":"art: save although a check found something wrong. Only after you looked"},
                "into":{"type":"string","description":"design, art: the folder, /Game/Props or /Game/UI. Needed the first time"},
                "name":{"type":"string","description":"design: the asset's name, default SM_ or WBP_ and its own"},
                "parent":{"type":"string","description":"design of a screen: its C++ class, /Script/MyGame.MenuWidget"},
                "unit":{"type":"string","enum":["cm","m"],"description":"design: what one unit of the drawing is, default cm"},
                "replace":{"type":"boolean","description":"design: take the place of an asset that was edited in Unreal or is not from here. Only when the person said so"}
            }), &[], false),
        tool("ue_run_tests",
            "Run automation tests: pass or fail of each, with its messages. In a second engine without a window, or in_editor in the open one.",
            json!({
                "filter":{"type":"string","description":"Test path prefix, e.g. Project. or MyGame.Inventory"},
                "in_editor":{"type":"boolean"},
                "timeout_s":{"type":"integer","minimum":30,"maximum":7200}
            }), &["filter"], false),
        tool("ue_film",
            "Film the game itself, without a window or the editor, from from_s to to_s at a fixed step: film.mp4 with sound, a picture per shot, joints.json. Names what is wrong in it, the most visible first, with second, frame, body part, cm and fix: hands, feet and held things that go through others or hang over them, hands on their fingertips, sliding feet, straight arms, jumps, bodies that stand still. Every body of an actor is followed, and what moves with a hand counts as held; unchecked says what was not looked at. closeups are full-size cuts of the worst places and of each hand that holds something: open them. since_last holds it against the film before of the same map and arguments: bodies missing or new, faults new, the biggest moves. Film rough first (fps 10), full quality once at the end. Choose the scene with map, extra_args or console. Build first.",
            json!({
                "from_s":{"type":"number","minimum":0,"description":"Second of the game at which the film starts, default 0"},
                "to_s":{"type":"number","description":"Second at which it ends; at most 180 s of film"},
                "name":{"type":"string","description":"Folder name under Saved/Relay/Film"},
                "map":{"type":"string","description":"/Game/Maps/Intro; default: the project's"},
                "extra_args":{"type":"array","items":{"type":"string"},"description":"Command line of the game, e.g. -dpcvars=my.Scene=3, which a scene can read when it begins"},
                "console":{"type":"array","items":{"type":"string"},"description":"Console commands once the scene runs"},
                "people":{"type":"array","items":{"type":"string"},"description":"Only bodies whose actor, class, component or mesh name contains one of these; default: everyone with a body"},
                "fps":{"type":"number","minimum":1,"maximum":120,"description":"Default 30"},
                "width":{"type":"integer"},"height":{"type":"integer","description":"Default 1280 x 720"},
                "sound":{"type":"boolean","description":"Default true"},
                "contacts":{"type":"boolean","description":"Look at what hands, feet and held things touch, default true"},
                "timeout_s":{"type":"integer","minimum":30,"maximum":7200,"description":"For the game, default 1800"},
                "wait_s":{"type":"integer","minimum":0,"maximum":7200,"description":"How long to wait for a turn on the machine, default 900"},
                "memory_gb":{"type":"number","minimum":0.5,"maximum":512,"description":"Memory it takes at its largest, for its turn on the machine (default what films took here before, else 6)"},"gpu_gb":{"type":"number","minimum":0,"maximum":512,"description":"Graphics memory, likewise (default 5.5)"}
            }), &["to_s"], false),
    ]
}

fn call(name: &str, args: &Value) -> Result<Value> {
    let mut answer = answer(name, args)?;
    // Code built for a worktree names its files by the main checkout's path (`unreal_seed.rs`).
    if let Some(place) = Project::find().ok().and_then(|project| crate::unreal_seed::Place::of(&project.root)) {
        place.own_paths(&mut answer);
    }
    Ok(answer)
}

fn answer(name: &str, args: &Value) -> Result<Value> {
    let does = does(name, args)?;
    // Tools that run agent-supplied code or commands meet the guardrail first (RA-077; see
    // mcp::plugin_gate for what that can and cannot cover).
    if matches!(does, "ue_python" | "python.console" | "ue_play" | "ue_profile" | "ue_film") || does == "ue_toolset" && args["calls"].is_array() {
        crate::mcp::plugin_gate(name, None, &[])?;
        // A rule written for `ue_console`, which this was, still holds.
        if does == "python.console" && name != "ue_console" {
            crate::mcp::plugin_gate("ue_console", None, &[])?;
        }
    }
    // Held, and kept fresh, until the call returns.
    let mut _hold = None;
    if LIVE.contains(&does) {
        let project = Project::find()?;
        guard_project(&project)?;
        let writes = MUTATING.contains(&does)
            && (does != "ue_toolset" || args["calls"].is_array())
            && (does != "assets.table" || args["action"] == "import")
            && (does != "assets.blueprint" || args["compile"] == true)
            && (does != "ue_model" || args["design"].is_string() || !args["art"].is_null());
        if writes {
            _hold = Some(LockHold::take(&project, &holder_id())?);
        }
    }
    match does {
        "ue_project_info" => project_info(&Project::find()?),
        "editor.check" => setup_check(&Project::find()?, args["fix"].as_bool().unwrap_or(false)),
        "ue_build" => build(&Project::find()?, args),
        "ue_api" => api(&Project::find()?, args),
        "ue_log" => log(&Project::find()?, args),
        "editor.status" => editor_status(),
        "ue_python" => {
            let code = args["code"].as_str().ok_or_else(|| anyhow!("code is required"))?;
            // An import is held to its files: read whole, and not an older one over a newer.
            let project = Project::find().ok().filter(|project| crate::unreal_sources::imports(code, &project.root));
            let before = project.as_ref().map(|project| crate::unreal_sources::before(&project.root)).transpose()?;
            let mut answer = python_answer(code, secs(args, "timeout_s", 120)).map_err(|error| {
                let said = format!("{error:#}");
                // A second run of a script that got half way makes everything before that twice.
                let half = said.starts_with("Python failed") && !said.contains("nothing of it ran") && changes(code);
                if half { anyhow!("{said}\nwhat it made or changed before that line is still there: look before running it again") } else { error }
            })?;
            if let (Some(project), Some(before)) = (&project, &before) {
                let wrong = before.after(&project.root, engine_root(project).ok().as_deref());
                if !wrong.is_empty() { answer["import_problems"] = json!(wrong); }
            }
            Ok(answer)
        }
        "ue_toolset" => toolset(&Project::find()?, args),
        "assets.find" => python_json(&script(PY_FIND, args), Duration::from_secs(120)),
        "ue_level_actors" => python_json(&script(PY_LEVEL, args), Duration::from_secs(120)),
        "python.console" => {
            let command = args["console"].as_str().or(args["command"].as_str()).ok_or_else(|| anyhow!("console is required"))?.to_string();
            console(&Project::find()?, &command)
        }
        "ue_screenshot" => {
            let project = Project::find()?;
            let dir = capture_dir(&project)?;
            let mut script_args = args.clone();
            script_args["out_dir"] = json!(dir);
            script_args["prefix"] = json!("shot");
            let result = python_json(&script(PY_CAPTURE, &script_args), Duration::from_secs(600));
            with_images(result, &dir)
        }
        "anim.films" => Ok(crate::unreal_compare::films(&Project::find()?.root, args)?),
        "anim.clips" => {
            let project = Project::find()?;
            let main = crate::unreal_seed::Place::of(&project.root).map(|place| place.primary_root());
            crate::unreal_compare::clips(&project.root, main.as_deref(), args, |ask| python_json_tx(&script(PY_ANIM_STATE, &ask), Duration::from_secs(300), false))
        }
        "anim.measure" | "anim.images" if !args["mesh"].is_string() => bail!("mesh is needed to measure or see an animation; films compares two films, clips every animation of a folder"),
        "anim.measure" => python_json(&script(PY_ANIM_INSPECT, args), Duration::from_secs(300)),
        "anim.images" => anim_preview(&Project::find()?, args),
        "ue_play" => play(&Project::find()?, args),
        "editor.launch" => launch_editor(&Project::find()?, args),
        "editor.quit" => quit_editor(&Project::find()?, args["save"].as_bool().unwrap_or(true), args["force"] == true),
        "assets.blueprint" => {
            let project = Project::find()?;
            let start = log_len(&project);
            let mut asked = args.clone();
            if asked["folder"].is_null() && asked["paths"].is_null() {
                asked["folder"] = json!(args["path"].as_str().unwrap_or("/Game"));
            }
            let mut value = python_json(&script(PY_BLUEPRINT_INFO, &asked), Duration::from_secs(600))?;
            if args["compile"] == true {
                value["compiler_log"] = json!(cap_lines(log_since(&project, start, Some(r"LogBlueprint|Error|Warning")), MAX_LOG_LINES));
            }
            Ok(value)
        }
        "assets.audit" => {
            let mut asked = args.clone();
            // A changed file whose part for the asset is the same: only the files tell, not the registry.
            asked["same_part"] = json!(Project::find().map(|project| crate::unreal_sources::check(&project.root, engine_root(&project).ok().as_deref()).same).unwrap_or_default());
            python_json(&script(PY_ASSET_AUDIT, &asked), Duration::from_secs(1800))
        }
        "assets.refs" => {
            required(args, "path")?;
            python_json(&script(PY_ASSET_REFS, args), Duration::from_secs(120))
        }
        "assets.table" => data_table(&Project::find()?, args),
        "ue_profile" => profile(&Project::find()?, args),
        "ue_model" => model::model(&Project::find()?, args),
        "ue_run_tests" => run_tests(&Project::find()?, args),
        "ue_film" => {
            let project = Project::find()?;
            let engine = engine_root(&project)?;
            built(&project, &engine)?;
            let started = std::time::SystemTime::now();
            let film = crate::unreal_film::film(&crate::unreal_film::Game { engine: &engine, uproject: &project.uproject, root: &project.root }, args);
            let mut film = film.map_err(|error| match crash_since(&project, started) {
                Some(crash) => anyhow!("the game crashed: {crash}\nue_log with crash=0 has the call stack. {error:#}"),
                None => error,
            })?;
            if let Some(note) = stale_code(&project, false) { film["code"] = json!(note); }
            if let Some(note) = placeholder_note(&project) { film["assets_missing"] = json!(note); }
            if let Some(note) = old_assets(&project) { film["assets_old"] = json!(note); }
            Ok(film)
        }
        "log.crash" => crash(&Project::find()?, args["crash"].as_u64().or(args["index"].as_u64()).unwrap_or(0) as usize),
        "editor.lock" => {
            let project = Project::find()?;
            if args["action"].as_str() == Some("release") {
                release_lock(&project, &holder_id())?;
            }
            Ok(json!({"lock": read_lock(&project), "you": holder_id()}))
        }
        other => bail!("unknown tool {other}"),
    }
}

/// A console command and what the engine printed for it, read from the log between two marks: the
/// call itself returns nothing, and "ran" was the answer to a misspelt command too.
fn console(project: &Project, command: &str) -> Result<Value> {
    let mark = format!("relay-console-{}", uuid::Uuid::new_v4().simple());
    let start = log_len(project);
    let code = format!(
        "import unreal\nworld = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)\nworld = world.get_game_world() or world.get_editor_world()\nunreal.log('{mark} begin')\nunreal.SystemLibrary.execute_console_command(world, {})\nunreal.log('{mark} end')\n",
        py_str(command));
    python(&code, Duration::from_secs(60))?;
    let stamp = regex::Regex::new(r"^\[[\d.:-]+\]\[\s*\d+\]").unwrap();
    for _ in 0..20 {
        let lines = log_since(project, start, None);
        let (begin, end) = (lines.iter().position(|l| l.ends_with(&format!("{mark} begin"))), lines.iter().position(|l| l.ends_with(&format!("{mark} end"))));
        if let (Some(begin), Some(end)) = (begin, end) {
            let said: Vec<String> = lines[begin + 1..end].iter().map(|l| stamp.replace(l, "").trim_end().to_string())
                .filter(|l| !l.is_empty() && *l != format!("Cmd: {command}")).collect();
            if said.is_empty() {
                return Ok(json!({"ran": command, "printed": null, "note": "the engine printed nothing, which is also all it does for a command or variable it does not know"}));
            }
            return Ok(json!({"ran": command, "printed": tail(&cap_lines(said, MAX_LOG_LINES).join("\n"), MAX_LOG_LINES + 1)}));
        }
        std::thread::sleep(Duration::from_millis(100));
    }
    Ok(json!({"ran": command, "note": "what it printed is in ue_log"}))
}

fn api(project: &Project, args: &Value) -> Result<Value> {
    let names: Vec<&str> = args["names"].as_array().into_iter().flatten().filter_map(Value::as_str).collect();
    anyhow::ensure!(!names.is_empty(), "names is required: types, Type::Member, or a function's name");
    let members = args["members"].as_str().map(regex::Regex::new).transpose().context("members is not a regex")?;
    let code = crate::unreal_api::Code::read(&engine_root(project)?, &project.root);
    let told: Vec<String> = names.iter().take(12).map(|name| code.tell(name, members.as_ref(), args["body"] == true).unwrap_or_else(|e| format!("{name}: {e}"))).collect();
    Ok(json!({"_text": told.join("\n\n")}))
}

/// Whether a script may have changed the level or the assets, from the calls it makes.
fn changes(code: &str) -> bool {
    ["spawn", "create_", "duplicate", "rename", "delete", "destroy", "import_", "save", "set_", "add_"].iter().any(|word| code.contains(word))
}

/// Epic's toolsets, run by `toolset.py` in the editor. A call that has to wait for the editor (play
/// starting, a compile) goes on there between frames, so this asks again until all are done.
fn toolset(project: &Project, args: &Value) -> Result<Value> {
    let run = |action: &str, extra: Value| {
        let mut ask = extra;
        ask["action"] = json!(action);
        ask["limit"] = args["limit"].clone();
        python_json_tx(&script(PY_TOOLSET, &ask), Duration::from_secs(120), false)
    };
    let started = std::time::Instant::now();
    let mut dir = None;
    let mut answer = match args["calls"].as_array() {
        Some(calls) if !calls.is_empty() => {
            let out = capture_dir(project)?;
            let id = now_secs() % 100_000;
            let asked = run("call", json!({"calls": calls, "out_dir": out, "id": id, "stop_on_error": args["stop_on_error"] != false}));
            if asked.is_err() {
                let _ = std::fs::remove_dir_all(&out);
            }
            dir = Some(out);
            asked?
        }
        _ if args["wait"] == true => run("poll", json!({}))?,
        _ if args["names"].as_array().is_some_and(|n| !n.is_empty()) => return run("describe", json!({"names": args["names"]})),
        _ => return run("find", json!({"query": args["query"]})),
    };
    let timeout = secs(args, "timeout_s", 100);
    while answer["done"] == false {
        if started.elapsed() > timeout {
            answer["next"] = json!("still running in the editor: ue_toolset with wait=true goes on waiting");
            return Ok(answer);
        }
        std::thread::sleep(Duration::from_millis(150));
        answer = run("poll", json!({}))?;
    }
    // Most calls make no picture.
    if let Some(dir) = dir {
        let _ = std::fs::remove_dir(dir);
    }
    Ok(answer)
}

/// What `import_fbx` will need, asked before the Blender export that precedes it, which can take
/// minutes (RA-588): this checkout's project, the editor open on it, and no other agent holding
/// the editor. Only advisory for the lock, which can change during the export; `import_fbx`
/// still takes it.
pub(crate) fn import_preflight() -> Result<()> {
    let project = Project::find()?;
    guard_project(&project)?;
    lock_free_for(&read_lock(&project), &holder_id())
}

/// Import an FBX into the editor's project and measure what arrived (used by the Blender
/// plugin's `blender_to_unreal`). Same project guard and editor lock as every live tool.
pub(crate) fn import_fbx(fbx: &Path, mut args: Value) -> Result<Value> {
    let project = Project::find()?;
    guard_project(&project)?;
    let _hold = LockHold::take(&project, &holder_id())?;
    if let Some(why) = crate::unreal_sources::half(fbx) { bail!("{why}. Nothing was imported"); }
    let before = crate::unreal_sources::before(&project.root)?;
    args["fbx"] = json!(fbx);
    let start = log_len(&project);
    let import_log = |project: &Project| cap_lines(log_since(project, start, Some(r"LogFbx|Interchange|Error|Warning")), MAX_LOG_LINES);
    let mut value = match python_json(&script(PY_IMPORT_FBX, &args), Duration::from_secs(900)) {
        Ok(value) => value,
        Err(error) => bail!("{error:#}\n{}", import_log(&project).join("\n")),
    };
    let wrong = before.after(&project.root, engine_root(&project).ok().as_deref());
    if !wrong.is_empty() { value["import_problems"] = json!(wrong); }
    // Does it draw? An invisible mesh (it happened: only its shadow rendered) passes every
    // size and axis check.
    let mut renders = Vec::new();
    let dir = capture_dir(&project)?;
    for (n, asset) in value["imported"].as_array().cloned().unwrap_or_default().into_iter().enumerate() {
        if !matches!(asset["class"].as_str(), Some("StaticMesh") | Some("SkeletalMesh")) {
            continue;
        }
        let shot = (|| -> Result<Value> {
            let spawned = python_json(&script(PY_PREVIEW_ASSET, &json!({"action": "spawn", "path": asset["path"]})), Duration::from_secs(60))?;
            std::thread::sleep(Duration::from_millis(300));
            python_json(&script(PY_CAPTURE, &json!({
                "actors": [spawned["actor"]], "center": spawned["center"], "radius": spawned["radius"],
                "forward": [0.0, 1.0, 0.0], "views": ["front", "three_quarter"], "coverage": true,
                "width": 320, "height": 320, "out_dir": dir, "prefix": format!("import{n}"),
            })), Duration::from_secs(120))
        })();
        let _ = python_json(&script(PY_PREVIEW_ASSET, &json!({"action": "cleanup"})), Duration::from_secs(60));
        match shot {
            Ok(shot) => {
                let files = shot["files"].as_array().cloned().unwrap_or_default();
                let coverage: Vec<Value> = files.iter().map(|x| x["coverage"].clone()).collect();
                let mut check = json!({"path": asset["path"], "coverage": coverage, "renders": renders_from_coverage(&coverage), "files": shot["files"]});
                if check["renders"].is_null() {
                    let why: Vec<Value> = files.iter().filter_map(|x| x.get("coverage_error").cloned()).collect();
                    check["not_verified"] = json!(format!("the render check could not read the captures back, so whether the mesh draws is unknown: {why:?}"));
                }
                renders.push(check);
            }
            Err(error) => renders.push(json!({"path": asset["path"], "error": format!("{error:#}")})),
        }
    }
    value["_images"] = json!(renders.iter().flat_map(|r| r["files"].as_array().cloned().unwrap_or_default())
        .map(|f| json!({"label": format!("imported: {}", f["view"].as_str().unwrap_or("")), "path": f["file"]})).collect::<Vec<_>>());
    value["render_check"] = json!(renders);
    value["import_log"] = json!(import_log(&project));
    Ok(value)
}

/// `ARGS_JSON` first, then the shared helpers, then the tool's own script.
fn script(body: &str, args: &Value) -> String {
    format!("ARGS_JSON = {}\n{PY_COMMON}\n{body}", py_str(&args.to_string()))
}

/// Whether a mesh draws, from the coverage of its views: true when any view shows it, false when
/// every view was measured and none does, null when no view could be measured. A failed read
/// is not evidence that it draws.
fn renders_from_coverage(coverage: &[Value]) -> Value {
    let known: Vec<f64> = coverage.iter().filter_map(Value::as_f64).collect();
    if known.iter().any(|c| *c > 0.002) {
        json!(true)
    } else if !known.is_empty() && known.len() == coverage.len() {
        json!(false)
    } else {
        Value::Null
    }
}

// ---------------------------------------------------------------- which editor, and who drives it

/// Refuse live tools when the editor has another project open. The common case is an agent in
/// a git worktree while the human's editor is on the main checkout: its C++ would land in one
/// copy and its asset edits in the other.
fn guard_project(project: &Project) -> Result<()> {
    if std::env::var("UE_ALLOW_PROJECT_MISMATCH").is_ok_and(|v| v == "1") {
        return Ok(());
    }
    let open = editor_project()?;
    if same_file(&open, &project.uproject) {
        return Ok(());
    }
    bail!(
        "the editor has {} open, but this agent works in {}. Changes made through the editor would land in a different copy of the project than your files. Run ue_editor launch: it starts this checkout's own editor, off-screen and on its own port, beside that one. UE_ALLOW_PROJECT_MISMATCH=1 overrides this check.",
        open.display(), project.uproject.display()
    )
}

fn editor_project() -> Result<PathBuf> {
    use std::sync::Mutex;
    static CACHE: Mutex<Option<(std::time::Instant, PathBuf)>> = Mutex::new(None);
    if let Some((at, path)) = CACHE.lock().unwrap().clone() {
        if at.elapsed() < Duration::from_secs(30) {
            return Ok(path);
        }
    }
    let result = python_json(&script(PY_PROJECT_CHECK, &json!({})), Duration::from_secs(20))?;
    let path = PathBuf::from(result["project"].as_str().ok_or_else(|| anyhow!("the editor reported no project"))?);
    *CACHE.lock().unwrap() = Some((std::time::Instant::now(), path.clone()));
    Ok(path)
}

fn same_file(a: &Path, b: &Path) -> bool {
    match (std::fs::canonicalize(a), std::fs::canonicalize(b)) {
        (Ok(a), Ok(b)) => a == b,
        _ => a == b,
    }
}

fn holder_id() -> String {
    std::env::var("RELAY_SESSION").ok().filter(|s| !s.is_empty()).unwrap_or_else(|| format!("pid {}", std::os::unix::process::parent_id()))
}

fn lock_path(project: &Project) -> PathBuf {
    project.root.join("Saved/Relay/editor-lock.json")
}

fn now_secs() -> u64 {
    std::time::SystemTime::now().duration_since(std::time::UNIX_EPOCH).map(|d| d.as_secs()).unwrap_or(0)
}

fn read_lock(project: &Project) -> Value {
    read_lock_at(&lock_path(project))
}

/// Every read-modify-write of the lock file runs holding an OS lock on a file beside it, so two
/// agents that both find the editor free cannot both take it (RA-285).
fn with_lock_file<T>(path: &Path, f: impl FnOnce() -> Result<T>) -> Result<T> {
    if let Some(parent) = path.parent() {
        std::fs::create_dir_all(parent)?;
    }
    let guard = std::fs::OpenOptions::new().create(true).truncate(false).write(true).open(path.with_extension("lock"))?;
    guard.lock()?;
    f()
}

/// Written beside it and renamed into place: a reader never sees a half-written lock as free.
fn write_lock_at(path: &Path, lock: &Value) -> Result<()> {
    let tmp = path.with_extension("json.tmp");
    std::fs::write(&tmp, lock.to_string())?;
    std::fs::rename(&tmp, path)?;
    Ok(())
}

fn read_lock_at(path: &Path) -> Value {
    let Ok(raw) = std::fs::read_to_string(path) else { return Value::Null };
    let mut lock: Value = serde_json::from_str(&raw).unwrap_or(Value::Null);
    if let Some(last) = lock["last_used"].as_u64() {
        let idle = now_secs().saturating_sub(last);
        lock["idle_s"] = json!(idle);
        // Outside Relay the holder is the program the server ran under: gone, it holds nothing.
        let gone = cfg!(target_os = "linux") && lock["holder"].as_str().and_then(|h| h.strip_prefix("pid ")).is_some_and(|pid| !Path::new("/proc").join(pid).exists());
        lock["expired"] = json!(gone || idle >= LOCK_IDLE.as_secs());
    }
    lock
}

/// One agent drives the editor at a time. The lock is a file in the project's `Saved/`, which
/// every agent sharing the checkout sees and git ignores.
fn acquire_lock(project: &Project, me: &str) -> Result<()> {
    with_lock_file(&lock_path(project), || acquire_lock_locked(project, me))
}

/// Refuses when someone other than `me` holds `lock` and it has not expired.
fn lock_free_for(lock: &Value, me: &str) -> Result<()> {
    if let Some(holder) = lock["holder"].as_str() {
        if holder != me && lock["expired"] != true {
            bail!(
                "the editor is being driven by {holder} (idle {}s). Do offline work (C++, config, data files) or wait; the lock frees itself after {} idle minutes, or when {holder} runs ue_editor release.",
                lock["idle_s"].as_u64().unwrap_or(0), LOCK_IDLE.as_secs() / 60
            );
        }
    }
    Ok(())
}

fn acquire_lock_locked(project: &Project, me: &str) -> Result<()> {
    let lock = read_lock(project);
    lock_free_for(&lock, me)?;
    let since = if lock["holder"].as_str() == Some(me) { lock["since"].as_u64().unwrap_or(now_secs()) } else { now_secs() };
    write_lock_at(&lock_path(project), &json!({"holder": me, "since": since, "last_used": now_secs()}))
}

/// Move the idle clock to now, if `me` still holds the lock. A lock released or taken over in
/// the meantime is left alone.
fn touch_lock(path: &Path, me: &str) {
    let _ = with_lock_file(path, || {
        let lock = read_lock_at(path);
        if lock["holder"].as_str() == Some(me) {
            let since = lock["since"].as_u64().unwrap_or(now_secs());
            write_lock_at(path, &json!({"holder": me, "since": since, "last_used": now_secs()}))?;
        }
        Ok(())
    });
}

/// The editor lock, held for the length of one call. The idle clock otherwise moves only when a
/// call starts, so an in-editor test run or a restart build longer than `LOCK_IDLE` would look
/// abandoned while it is still running. A thread refreshes it until the hold is dropped, and
/// the drop refreshes it once more, so idleness counts from the end of the call.
struct LockHold {
    stop: Option<std::sync::mpsc::Sender<()>>,
    beat: Option<std::thread::JoinHandle<()>>,
    path: PathBuf,
    me: String,
}

impl LockHold {
    fn take(project: &Project, me: &str) -> Result<LockHold> {
        LockHold::take_every(project, me, LOCK_HEARTBEAT)
    }

    fn take_every(project: &Project, me: &str, every: Duration) -> Result<LockHold> {
        acquire_lock(project, me)?;
        let (stop, stopped) = std::sync::mpsc::channel::<()>();
        let (path, holder) = (lock_path(project), me.to_string());
        let beat = std::thread::spawn(move || {
            while let Err(std::sync::mpsc::RecvTimeoutError::Timeout) = stopped.recv_timeout(every) {
                touch_lock(&path, &holder);
            }
        });
        Ok(LockHold { stop: Some(stop), beat: Some(beat), path: lock_path(project), me: me.to_string() })
    }
}

impl Drop for LockHold {
    fn drop(&mut self) {
        drop(self.stop.take());
        if let Some(beat) = self.beat.take() {
            let _ = beat.join();
        }
        touch_lock(&self.path, &self.me);
    }
}

fn release_lock(project: &Project, me: &str) -> Result<()> {
    with_lock_file(&lock_path(project), || {
        let lock = read_lock(project);
        match lock["holder"].as_str() {
            Some(holder) if holder != me && lock["expired"] != true => bail!("the lock belongs to {holder}, not to you"),
            Some(_) => {
                std::fs::remove_file(lock_path(project))?;
                Ok(())
            }
            None => Ok(()),
        }
    })
}

// ---------------------------------------------------------------- playing, testing, measuring

// ---------------------------------------------------------------- the editor process

/// Save (optionally), ask the editor to quit, and wait until the process has gone and the
/// Remote Control port is free again, so the next launch can bind it. An editor that cannot be
/// asked is never signalled without `force`: whatever it has not saved would go with it.
fn quit_editor(project: &Project, save: bool, force: bool) -> Result<Value> {
    let hold = LockHold::take(project, &holder_id())?;
    let result = quit_editor_locked(project, save, force);
    drop(hold);
    let _ = release_lock(project, &holder_id());
    result
}

fn quit_editor_locked(project: &Project, save: bool, force: bool) -> Result<Value> {
    let started = std::time::Instant::now();
    let round = |d: Duration| (d.as_secs_f64() * 10.0).round() / 10.0;
    let launched = launched_port(project).is_some();
    let port = crate::unreal_process::port_of(&remote_base());
    let before: Vec<u32> = crate::unreal_process::editors_for(&project.uproject).iter().map(|p| p.pid).collect();
    if before.is_empty() {
        return Ok(json!({"stopped": [], "saved": false, "port_free": crate::unreal_process::port_free(port),
            "notes": ["no editor is running this project"], "seconds": round(started.elapsed())}));
    }
    if let Some(gb) = before.iter().filter_map(|pid| crate::engine_turn::peak_gb(*pid)).max_by(f64::total_cmp) {
        crate::engine_turn::remember(&project.root, "editor", gb);
    }
    // A game thread busy loading a map or compiling misses a single short probe.
    let reachable = (0..3).any(|attempt| {
        if attempt > 0 {
            std::thread::sleep(Duration::from_secs(2));
        }
        remote("GET", "/remote/info", None, Duration::from_secs(3)).is_ok()
    });
    let mut notes = Vec::new();
    let mut saved = json!(false);
    // A lingering editor may be signalled only once it has saved and been asked to quit, or
    // when the caller accepted losing its work.
    let mut may_signal = force;
    // It answers and takes no Python, so it can be neither saved nor asked to quit.
    let deaf = force && reachable && guard_project(project).is_err_and(|error| error.to_string().contains(NO_PYTHON));
    if reachable && !deaf {
        guard_project(project)?;
        let code = if save {
            // save_dirty_packages runs without a dialog and silently skips what it cannot save
            // (an untitled map, a read-only file), so ask again what is still dirty.
            // Maps ue_play's capture camera dirtied (play.py notes the ones that were clean
            // before) are named, so a rewrite of an unchanged map can be reverted.
            "import unreal, sys\n\
             L = unreal.EditorLoadingAndSavingUtils\n\
             maps = [p.get_name() for p in list(getattr(L, 'get_dirty_map_packages', list)())]\n\
             helper = sorted(set(maps) & set(getattr(sys.modules.get('_relay_state'), 'maps_clean_before_relay', ())))\n\
             ok = L.save_dirty_packages(True, True)\n\
             dirty = [p.get_name() for p in list(getattr(L, 'get_dirty_map_packages', list)()) + list(getattr(L, 'get_dirty_content_packages', list)())]\n\
             if ok and not dirty:\n    if helper:\n        print('RELAY_HELPER_MAPS:' + ', '.join(helper))\n    unreal.SystemLibrary.quit_editor()\n    print('quitting')\n\
             else:\n    print('RELAY_UNSAVED:' + (', '.join(dirty) or 'packages the editor would not save'))\n"
        } else {
            "import unreal\nunreal.SystemLibrary.quit_editor()\nprint('quitting')\n"
        };
        match python_tx(code, Duration::from_secs(20), false) {
            Ok(result) => {
                let output = result["output"].as_str().unwrap_or("");
                if let Some(dirty) = output.lines().find_map(|l| l.trim().strip_prefix("RELAY_UNSAVED:")) {
                    bail!("the editor could not save {dirty}, so it was not asked to quit and is still running. A map that was never saved (/Temp/Untitled) needs a name first: unreal.EditorLoadingAndSavingUtils.save_map(world, '/Game/Maps/Name'). A read-only file needs checking out. save=false loses what is not saved: only when that is yours.");
                }
                if let Some(maps) = output.lines().find_map(|l| l.trim().strip_prefix("RELAY_HELPER_MAPS:")) {
                    notes.push(format!("saved {maps}, which had no unsaved changes before ue_play placed its outside-capture camera there. If nobody edited them since, the save only rewrote them: check git status and restore them if the diff is unintended."));
                }
                saved = json!(save);
                may_signal = true;
            }
            // The editor answered and the script failed before quitting: nothing is closing.
            Err(error) if format!("{error:#}").starts_with("Python failed") => {
                bail!("the quit script failed, so the editor was left running: {error:#}");
            }
            // It stops answering as it shuts down, and a long save outlasts the reply timeout.
            // Either way, wait for it rather than signal it.
            Err(error) => {
                saved = Value::Null;
                notes.push(format!("quit request: {error:#}; waiting for the editor to exit"));
            }
        }
    } else if force {
        notes.push("the editor did not answer Remote Control; terminating it as asked with force=true (unsaved changes are lost)".to_string());
    } else {
        bail!(
            "the editor (pid {before:?}) did not answer Remote Control for about 10 s, so nothing could be saved, and it was left running rather than terminated with its unsaved work. It may be busy (loading, compiling) or its web server may be down: try again shortly, check ue_editor status, or ask the human to save and close it. force=true terminates it without saving."
        );
    }
    let requested = started.elapsed();
    let deadline = std::time::Instant::now() + Duration::from_secs(90);
    let mut signalled = None;
    loop {
        // Re-read each time: a PID only stays a target while it is still this project's editor.
        let left: Vec<u32> = crate::unreal_process::editors_for(&project.uproject).iter().map(|p| p.pid).filter(|pid| before.contains(pid)).collect();
        if left.is_empty() {
            break;
        }
        if std::time::Instant::now() >= deadline {
            if may_signal {
                bail!("the editor is still running after 90 s; close it by hand");
            }
            bail!("the editor has not exited after 90 s and may still be saving; it was not signalled. Check on it, or ask the human to close it.");
        }
        // Saved and asked: an editor that lingers in shutdown gets a terminate signal (a normal
        // shutdown request) rather than a long wait. Forced and unreachable: at once.
        let lingering = !reachable || started.elapsed() > requested + Duration::from_secs(20);
        if signalled.is_none() && may_signal && lingering {
            for pid in &left {
                if crate::unreal_process::still_editor_for(*pid, &project.uproject) {
                    crate::unreal_process::kill(*pid);
                }
            }
            signalled = Some(round(started.elapsed()));
        }
        std::thread::sleep(Duration::from_millis(50));
    }
    let exited = started.elapsed();
    // The system holds a closed editor's port for about a minute. The next one this starts takes
    // another, so only a port somebody chose is worth that wait.
    let port_free = if launched && remote_override().is_none() { crate::unreal_process::port_free(port) } else { crate::unreal_process::wait_port_free(port, Duration::from_secs(90)) };
    let _ = std::fs::remove_file(editor_record(project));
    Ok(json!({
        "stopped": before, "saved": saved, "port_free": port_free, "notes": notes,
        "seconds": round(started.elapsed()),
        // Where the time went, so a slow quit can be told apart from a slow port.
        "timing": {"save_and_request_s": round(requested), "terminate_signal_at_s": signalled, "exited_at_s": round(exited), "port_free_at_s": round(started.elapsed())},
    }))
}

/// Launch the editor on this checkout's project once the port is free, then wait until Remote
/// Control answers, watching the new log for a failed bind.
fn launch_editor(project: &Project, args: &Value) -> Result<Value> {
    let running = crate::unreal_process::editors_for(&project.uproject);
    if !running.is_empty() {
        return Ok(json!({"already_running": running.iter().map(|p| p.pid).collect::<Vec<_>>(), "status": editor_status()?}));
    }
    let _hold = LockHold::take(project, &holder_id())?;
    let engine = engine_root(project)?;
    built(project, &engine)?;
    let port = match remote_override() {
        Some(url) => crate::unreal_process::port_of(&url),
        None => own_port(project)?,
    };
    let extra: Vec<String> = args["extra_args"].as_array().map(|a| a.iter().filter_map(|v| v.as_str().map(str::to_string)).collect()).unwrap_or_default();
    let mut extra = extra;
    // "Use Less CPU when in Background" comes back on every start, and a throttled editor runs
    // agent play sessions at a few frames per second. Write it off in the saved per-project user
    // settings (the editor is not running, so nothing overwrites it) and override it on the
    // command line as well.
    if args["keep_background_throttle"] != true {
        let platform_dir = if cfg!(target_os = "windows") { "WindowsEditor" } else if cfg!(target_os = "macos") { "MacEditor" } else { "LinuxEditor" };
        let ini = project.root.join("Saved/Config").join(platform_dir).join("EditorPerProjectUserSettings.ini");
        // A file it cannot read is left alone; the command line below still turns it off.
        let _ = merge_ini_file(&ini, PERF_SECTION, &[(PERF_KEY.to_string(), "False".to_string())]);
        extra.push("-ini:EditorPerProjectUserSettings:[/Script/UnrealEd.EditorPerformanceSettings]:bThrottleCPUWhenNotForeground=False".to_string());
    }
    // What the bridge needs, whatever the .uproject says, and without writing to it.
    if !extra.iter().any(|arg| arg.starts_with("-EnablePlugins=")) {
        // Epic's toolsets are off by default in 5.8 and on from 5.9.
        let toolsets = engine.join("Engine/Plugins/Experimental/Toolsets/AllToolsets").is_dir();
        extra.push(format!("-EnablePlugins={}{}", BRIDGE_PLUGINS.join(","), if toolsets { ",ToolsetRegistry,AllToolsets" } else { "" }));
    }
    extra.push(remote_control_switch(port));
    // With nobody at its windows nothing needs the editor to stop the game for them (play.py).
    if args["offscreen"] != false {
        extra.push("-ini:Engine:[ConsoleVariables]:Slate.bAllowThrottling=0".to_string());
    }
    // The log as it stood before the launch: until the new editor starts its own file, what is
    // on disk is the previous session's, and its bind failures are not this one's.
    let mark = log_mark(project);
    let timeout = Duration::from_secs(args["timeout_s"].as_u64().unwrap_or(900).clamp(30, 3600));
    let turn = crate::engine_turn::take("the Unreal editor", crate::engine_turn::Size::unreal(args, &project.root, "editor"), timeout)?;
    let started = std::time::Instant::now();
    let pid = crate::unreal_process::launch(&engine, &project.uproject, port, &extra, args["offscreen"] != false)?;
    if let Some(dir) = editor_record(project).parent() { std::fs::create_dir_all(dir)?; }
    std::fs::write(editor_record(project), json!({"pid": pid, "port": port}).to_string())?;
    // The editor outlives this server, so the turn is the editor's.
    let turn_note = turn.hand_to(pid);
    loop {
        if remote("GET", "/remote/info", None, Duration::from_secs(3)).is_ok() {
            return Ok(told(json!({"pid": pid, "reachable": true, "port": port, "seconds": started.elapsed().as_secs(), "engine": engine, "note": turn_note, "code": stale_code(project, false), "assets_missing": placeholder_note(project), "assets_old": old_assets(project)})));
        }
        // Every line since the launch that could be one, not a tail: the failure is logged
        // once, early, and later start-up logging would push it out of any window.
        let lines = log_since(project, new_session_start(project, mark), Some(BIND_PREFILTER));
        let bind = crate::unreal_process::bind_failures(&lines);
        if !bind.is_empty() {
            bail!("the editor started (pid {pid}) but its web server could not bind port {port}: {bind:?}. In the editor console run `WebControl.StopServer` then `WebControl.StartServer`.");
        }
        if crate::unreal_process::editors_for(&project.uproject).is_empty() && started.elapsed() > Duration::from_secs(20) {
            let wrong = cap_lines(log_since(project, new_session_start(project, mark), Some(r": (?:Error|Fatal):|Assertion failed|could not be loaded|Incompatible or missing")), 12);
            bail!("{}", editor_lost(project).filter(|_| wrong.is_empty()).unwrap_or_else(|| format!("the editor ended while it started:\n{}", wrong.join("\n"))));
        }
        if started.elapsed() > timeout {
            bail!("the editor (pid {pid}) did not answer on Remote Control within {} s (first starts compile shaders and can take long; raise timeout_s). Check ue_editor check.", timeout.as_secs());
        }
        // The port is asked often, which costs nothing; the log and the process list seldom.
        for _ in 0..20 {
            std::thread::sleep(Duration::from_millis(100));
            if !crate::unreal_process::port_free(port) { break; }
        }
    }
}

const NO_PYTHON: &str = "This project does not let Python in from outside";

/// `Config/DefaultRemoteControl.ini` settings the bridge needs, merged into the project's file.
/// Keys are checked against the engine's RemoteControlSettings.h when it can be found, so a
/// key an engine version does not have is reported instead of written blindly. Remote console
/// commands are not among them: ue_python's console runs its command through Python (RA-550).
const RC_SECTION: &str = "[/Script/RemoteControlCommon.RemoteControlSettings]";
const RC_KEYS: [(&str, &str); 3] = [
    ("bAutoStartWebServer", "True"),
    ("bEnableRemotePythonExecution", "True"),
    ("bAllowAnyRemoteFunctionCall", "True"),
];

/// The same settings for one editor, on its command line: the project's files stay as they are, and
/// the WebSocket server, which nothing here uses and which listens to the whole network, stays off.
fn remote_control_switch(port: u16) -> String {
    let keys = RC_KEYS.iter().map(|(k, v)| format!("{k}={v}")).chain(["bAutoStartWebSocketServer=False".to_string(), format!("RemoteControlHttpServerPort={port}")]);
    format!("-ini:RemoteControl:{}", keys.map(|key| format!("{RC_SECTION}:{key}")).collect::<Vec<_>>().join(","))
}

fn rc_header(engine: &Path) -> Option<String> {
    let direct = engine.join("Engine/Plugins/VirtualProduction/RemoteControl/Source/RemoteControlCommon/Public/RemoteControlSettings.h");
    if let Ok(text) = std::fs::read_to_string(&direct) {
        return Some(text);
    }
    fn find(dir: &Path, depth: usize) -> Option<PathBuf> {
        if depth > 7 { return None; }
        for e in std::fs::read_dir(dir).ok()?.flatten() {
            let p = e.path();
            if p.is_dir() {
                if let Some(found) = find(&p, depth + 1) { return Some(found); }
            } else if e.file_name() == "RemoteControlSettings.h" {
                return Some(p);
            }
        }
        None
    }
    find(&engine.join("Engine/Plugins"), 0).and_then(|p| std::fs::read_to_string(p).ok())
}

fn write_remote_control_ini(project: &Project) -> Result<Value> {
    let header = engine_root(project).ok().and_then(|e| rc_header(&e));
    let (keys, unknown): (Vec<_>, Vec<_>) = RC_KEYS.iter().partition(|(k, _)| header.as_ref().is_none_or(|h| h.contains(k)));
    let path = project.root.join("Config/DefaultRemoteControl.ini");
    let changed = merge_ini_file(&path, RC_SECTION, &keys.iter().map(|(k, v)| (k.to_string(), v.to_string())).collect::<Vec<_>>())?;
    Ok(json!({
        "file": path, "changed": changed,
        "written": keys.iter().map(|(k, v)| format!("{k}={v}")).collect::<Vec<_>>(),
        "not_in_this_engine": unknown.iter().map(|(k, _)| k.to_string()).collect::<Vec<_>>(),
        "checked_against_engine_source": header.is_some(),
    }))
}

/// "Use Less CPU when in Background", off. Changed only in memory (as `ue_play` does), it comes
/// back on at the next start, so it goes into the project's default per-user settings, and into
/// any saved per-user file that already holds it, since that file wins over the default.
const PERF_SECTION: &str = "[/Script/UnrealEd.EditorPerformanceSettings]";
const PERF_KEY: &str = "bThrottleCPUWhenNotForeground";

fn write_editor_settings_ini(project: &Project) -> Result<Value> {
    let keys = [(PERF_KEY.to_string(), "False".to_string())];
    let mut files = vec![project.root.join("Config/DefaultEditorPerProjectUserSettings.ini")];
    if let Ok(dirs) = std::fs::read_dir(project.root.join("Saved/Config")) {
        for dir in dirs.flatten() {
            let saved = dir.path().join("EditorPerProjectUserSettings.ini");
            if std::fs::read_to_string(&saved).is_ok_and(|t| t.lines().any(|l| l.split_once('=').is_some_and(|(k, _)| k.trim() == PERF_KEY))) {
                files.push(saved);
            }
        }
    }
    let mut changed = Vec::new();
    let mut skipped = Vec::new();
    for path in &files {
        match merge_ini_file(path, PERF_SECTION, &keys) {
            Ok(true) => changed.push(path.clone()),
            Ok(false) => {}
            Err(error) => skipped.push(format!("{error:#}")),
        }
    }
    Ok(json!({"files": files, "changed": changed, "skipped": skipped, "written": format!("{PERF_KEY}=False")}))
}

/// `merge_ini` on a file. Only a missing file counts as empty: one that cannot be read (not
/// UTF-8, no permission) is left as it is with an error rather than replaced by one section,
/// and the new text is renamed into place, so a crash never leaves it half written (RA-286).
/// Whether the file changed.
fn merge_ini_file(path: &Path, section: &str, keys: &[(String, String)]) -> Result<bool> {
    let text = match std::fs::read_to_string(path) {
        Ok(text) => text,
        Err(error) if error.kind() == std::io::ErrorKind::NotFound => String::new(),
        Err(error) => return Err(error).with_context(|| format!("reading {}; left unchanged", path.display())),
    };
    let merged = merge_ini(&text, section, keys);
    if merged == text {
        return Ok(false);
    }
    if let Some(parent) = path.parent() { std::fs::create_dir_all(parent)?; }
    let tmp = path.with_extension("ini.relay-tmp");
    std::fs::write(&tmp, &merged).with_context(|| format!("writing {}", tmp.display()))?;
    std::fs::rename(&tmp, path).with_context(|| format!("replacing {}", path.display()))?;
    Ok(true)
}

/// Set keys inside one ini section, keeping every other line and section as it was.
fn merge_ini(text: &str, section: &str, keys: &[(String, String)]) -> String {
    let mut lines: Vec<String> = text.lines().map(str::to_string).collect();
    let start = lines.iter().position(|l| l.trim() == section);
    let start = match start {
        Some(i) => i,
        None => {
            if lines.last().is_some_and(|l| !l.trim().is_empty()) { lines.push(String::new()); }
            lines.push(section.to_string());
            lines.len() - 1
        }
    };
    let end = lines.iter().enumerate().skip(start + 1).find(|(_, l)| l.trim_start().starts_with('[')).map(|(i, _)| i).unwrap_or(lines.len());
    let mut insert_at = end;
    for (key, value) in keys {
        let found = (start + 1..end).find(|i| lines[*i].split_once('=').is_some_and(|(k, _)| k.trim() == key));
        match found {
            Some(i) => lines[i] = format!("{key}={value}"),
            None => {
                // Keep the section's block together, before any trailing blank lines.
                while insert_at > start + 1 && lines[insert_at - 1].trim().is_empty() { insert_at -= 1; }
                lines.insert(insert_at, format!("{key}={value}"));
                insert_at += 1;
            }
        }
    }
    let mut out = lines.join("\n");
    out.push('\n');
    out
}

fn log_len(project: &Project) -> u64 {
    std::fs::metadata(project.log_path()).map(|m| m.len()).unwrap_or(0)
}

/// Lines that may report a failed bind; `unreal_process::bind_failures` decides.
const BIND_PREFILTER: &str = r"(?i)bind|address already in use";

/// The log file's identity and length, or None when there is none yet.
fn log_mark(project: &Project) -> Option<(u64, u64)> {
    use std::os::unix::fs::MetadataExt;
    std::fs::metadata(project.log_path()).ok().map(|m| (m.ino(), m.len()))
}

/// Where a session started after `mark` begins in the log on disk: past the old end while the
/// file is still the one marked, and at 0 once the editor has moved it aside for a new one.
fn new_session_start(project: &Project, mark: Option<(u64, u64)>) -> u64 {
    use std::os::unix::fs::MetadataExt;
    match (std::fs::metadata(project.log_path()), mark) {
        (Ok(now), Some((ino, len))) if now.ino() == ino && now.len() >= len => len,
        _ => 0,
    }
}

/// Every log line written since byte offset `start` that `filter` matches (all lines without
/// one). Callers that parse the lines get all of them; what goes back to the agent is capped
/// with `cap_lines`.
fn log_since(project: &Project, start: u64, filter: Option<&str>) -> Vec<String> {
    use std::io::Seek;
    // Only the bytes past `start`: callers poll a log that can run to hundreds of MB (RA-287).
    let Ok(mut file) = std::fs::File::open(project.log_path()) else { return Vec::new() };
    let mut bytes = Vec::new();
    if file.seek(std::io::SeekFrom::Start(start)).is_err() || file.read_to_end(&mut bytes).is_err() {
        return Vec::new();
    }
    let text = String::from_utf8_lossy(&bytes);
    let re = filter.and_then(|f| regex::Regex::new(f).ok());
    text.lines().filter(|l| re.as_ref().is_none_or(|re| re.is_match(l))).map(str::to_string).collect()
}

/// At most `max` lines: the first half (the first errors are usually the cause) and the last
/// half, with a line in between saying how many were left out.
fn cap_lines(mut lines: Vec<String>, max: usize) -> Vec<String> {
    if lines.len() <= max {
        return lines;
    }
    let head = max / 2;
    let tail = max - head;
    let omitted = lines.len() - head - tail;
    let rest = lines.split_off(lines.len() - tail);
    lines.truncate(head);
    lines.push(format!("[relay: {omitted} matching lines omitted here; narrow the filter, or read them with ue_log]"));
    lines.extend(rest);
    lines
}

fn play_step(action: &str, extra: Value) -> Result<Value> {
    let mut args = extra;
    args["action"] = json!(action);
    // Shaders that are compiled on the way hold the editor for as long as they take.
    python_json_tx(&script(PY_PLAY, &args), Duration::from_secs(900), false)
}

/// Ask the editor to start playing. Afterwards `requested` says whether a session may be running
/// because of this call, so cleanup can stop it on every path: true once the request may have
/// reached the editor (a reply lost to a timeout included), false when play.py refused before
/// asking, which it does when a session that is not this call's is already running.
fn request_play(options: Value, requested: &mut bool) -> Result<Value> {
    let result = play_step("start", options);
    *requested = match &result {
        Ok(_) => true,
        Err(error) => !error.is::<Refused>() && !format!("{error:#}").starts_with("Python failed"),
    };
    result
}

fn wait_for_play(on: bool) -> Result<()> {
    for _ in 0..120 {
        if play_step("status", json!({}))?["in_play"] == on {
            return Ok(());
        }
        std::thread::sleep(Duration::from_millis(250));
    }
    bail!("the play session did not {} within 30 s", if on { "start" } else { "stop" })
}

fn pngs_under(dir: &Path) -> Vec<PathBuf> {
    let mut out = Vec::new();
    let Ok(entries) = std::fs::read_dir(dir) else { return out };
    for entry in entries.flatten() {
        let path = entry.path();
        if path.is_dir() {
            out.extend(pngs_under(&path));
        } else if path.extension().is_some_and(|e| e.eq_ignore_ascii_case("png")) {
            out.push(path);
        }
    }
    out
}

const DEFAULT_PLAY_LOG: &str = r"Error|Warning|[Ee]nsure|Accessed None|Script Msg|LogBlueprintUserMessages|Assertion";

/// Files written under `dir` that were not in `seen`, oldest first.
fn new_pngs(dir: &Path, seen: &std::collections::HashSet<PathBuf>) -> Vec<PathBuf> {
    let mut files: Vec<(std::time::SystemTime, PathBuf)> = pngs_under(dir)
        .into_iter()
        .filter(|p| !seen.contains(p))
        .filter_map(|p| Some((std::fs::metadata(&p).ok()?.modified().ok()?, p)))
        .collect();
    files.sort();
    files.into_iter().map(|(_, p)| p).collect()
}

fn play(project: &Project, args: &Value) -> Result<Value> {
    let seconds = args["seconds"].as_f64().unwrap_or(5.0).clamp(1.0, 300.0);
    let mut checkpoints: Vec<f64> = args["checkpoints"].as_array()
        .map(|a| a.iter().filter_map(Value::as_f64).filter(|t| *t >= 0.0 && *t <= seconds).collect())
        .unwrap_or_else(|| vec![seconds]);
    checkpoints.sort_by(|a, b| a.partial_cmp(b).unwrap());
    checkpoints.truncate(12);
    // A picture costs a hitch in the game and many tokens, so a judged session takes none unasked.
    let screenshots = args["screenshots"].as_bool().unwrap_or(args["checkpoints"].is_array() || !args["expect"].is_array());
    let shots_dir = project.root.join("Saved/Screenshots");
    let mut seen: std::collections::HashSet<PathBuf> = pngs_under(&shots_dir).into_iter().collect();
    let outside = args.get("outside").filter(|o| o.is_object()).cloned();
    // Every step that can fail runs in the closure below, and what it may leave behind (a
    // capture camera in the level, a running session, a scratch folder) is undone after it on
    // every path. These say what there is to undo.
    let mut prepared = false;
    let mut requested = false;
    let mut outside_dir: Option<PathBuf> = None;
    let mut started = Value::Null;
    let mut log_start = log_len(project);
    let mark = format!("relay-play-{}", uuid::Uuid::new_v4().simple());
    let mut t0 = std::time::Instant::now();
    let mut first = None;
    let mut shots: Vec<Value> = Vec::new();
    let mut probes: Vec<Value> = Vec::new();
    let mut driving = false;
    let outcome = (|| -> Result<()> {
        if args["stop_existing"] == true {
            play_step("stop", json!({}))?;
            wait_for_play(false)?;
        }
        if outside.is_some() {
            // Placed in the level now so the game world, a copy of the level, contains it.
            // Marked first: a step that fails half way may still have placed it.
            prepared = true;
            play_step("prepare_outside", json!({}))?;
            outside_dir = Some(capture_dir(project)?);
        }
        log_start = log_len(project);
        let clicks = args["input"].as_array().is_some_and(|i| i.iter().any(|i| i["click"].is_string()));
        started = request_play(json!({"mode": args["mode"].as_str().unwrap_or("pie"), "from": args["from"], "window": clicks,
            "input": args["input"], "track": args["track"], "expect": args["expect"], "mark": mark}), &mut requested)?;
        wait_for_play(true)?;
        t0 = std::time::Instant::now();
        first = play_step("status", json!({})).ok();
        if let Some(commands) = args["console"].as_array() {
            play_step("console", json!({"commands": commands}))?;
        }
        if ["input", "track", "expect"].iter().any(|key| !args[*key].is_null()) {
            play_step("drive", json!({"input": args["input"], "track": args["track"], "expect": args["expect"], "every": args["every"].as_f64().unwrap_or(seconds / 20.0)}))?;
            driving = true;
        }
        for at in &checkpoints {
            std::thread::sleep(Duration::from_secs_f64(*at).saturating_sub(t0.elapsed()));
            // Probe first, then capture, then wait for this capture's file: a screenshot is
            // written a frame or more after the request, and pairing by order let images fall
            // one checkpoint behind the probes.
            if let Some(code) = args["probe"].as_str() {
                let before = format!("ARGS_JSON = {}\n{PY_COMMON}\nworld = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_game_world()\n", py_str("{}"));
                let out = python_tx(&format!("{before}{code}"), Duration::from_secs(60), false);
                probes.push(match out {
                    Ok(v) => json!({"at": at, "output": v["output"]}),
                    Err(e) => json!({"at": at, "error": own_lines(&format!("{e:#}"), before.lines().count())}),
                });
            }
            if screenshots {
                play_step("shot", json!({"width": args["width"], "height": args["height"], "dir": shots_dir}))?;
                // A new project's first picture waits for its shaders: 11 s on 5.8.
                let deadline = std::time::Instant::now() + Duration::from_secs(30);
                loop {
                    let fresh = new_pngs(&shots_dir, &seen);
                    if let Some(file) = fresh.first() {
                        // Give the writer a moment to finish the file.
                        std::thread::sleep(Duration::from_millis(150));
                        seen.insert(file.clone());
                        shots.push(json!({"view": format!("checkpoint {at}s"), "file": file}));
                        break;
                    }
                    if std::time::Instant::now() >= deadline {
                        shots.push(json!({"view": format!("checkpoint {at}s"), "missing": true}));
                        break;
                    }
                    std::thread::sleep(Duration::from_millis(100));
                }
            }
            if let (Some(spec), Some(dir)) = (&outside, &outside_dir) {
                let mut a = spec.clone();
                a["out_dir"] = json!(dir);
                a["prefix"] = json!(format!("outside_{at}s"));
                match play_step("outside_capture", a) {
                    Ok(v) => {
                        for f in v["files"].as_array().cloned().unwrap_or_default() {
                            shots.push(json!({"view": format!("checkpoint {at}s, {}", f["view"].as_str().unwrap_or("outside")), "file": f["file"]}));
                        }
                    }
                    Err(e) => shots.push(json!({"view": format!("checkpoint {at}s outside"), "error": format!("{e:#}")})),
                }
            }
        }
        std::thread::sleep(Duration::from_secs_f64(seconds).saturating_sub(t0.elapsed()));
        Ok(())
    })();
    let last = if requested { play_step("status", json!({})).ok() } else { None };
    // The session's length ends here: stopping and cleaning up are not frames played (RA-288).
    let played = t0.elapsed();
    let playtest = if driving { play_step("drive_report", json!({})).unwrap_or_else(|e| json!({"error": format!("{e:#}")})) } else { Value::Null };
    let stopped = if requested && args["stop"].as_bool().unwrap_or(true) {
        play_step("stop", json!({"restore_throttle": started["was_throttled"]})).and_then(|_| wait_for_play(false)).err().map(|e| format!("{e:#}"))
    } else {
        None
    };
    let cleanup_error = if prepared { play_step("cleanup_outside", json!({})).err().map(|e| format!("{e:#}")) } else { None };
    let filter = args["log_filter"].as_str().unwrap_or(DEFAULT_PLAY_LOG);
    // Harmless: Remote Control wraps calls in a transaction that play start cancels.
    // From the session's own mark: the log is written late, and lines of the call before came too.
    let mut log = log_since(project, log_start, Some(&format!("{mark}|{filter}")));
    if let Some(at) = log.iter().position(|l| l.ends_with(&mark)) { log.drain(..=at); }
    log.retain(|l| !l.contains("Remote Call Transaction Wrap") && !(args["probe"].is_string() && l.contains("LogPython: Error:")));
    let errors = log.iter().filter(|l| l.contains("Error") || l.contains("Accessed None") || l.to_lowercase().contains("ensure")).count();
    let log = cap_lines(log, MAX_LOG_LINES);
    if let Err(error) = outcome {
        if !requested && !prepared { return Err(error); }
        // What the session produced is often what explains the failure (a Blueprint error
        // that ended play, say), so it goes back with the error.
        bail!("{error:#}\n\nThe session so far: {}", told(json!({
            "playtest": playtest, "probes": probes, "screenshots": shots, "log": log, "error_lines": errors, "stop_error": stopped, "cleanup_error": cleanup_error,
        })));
    }
    // Frames per wall-clock second over the session: a throttled or overloaded editor shows
    // here before it shows as a flaky test.
    let fps = match (first.as_ref().and_then(|v| v["frame"].as_u64()), last.as_ref().and_then(|v| v["frame"].as_u64())) {
        (Some(a), Some(b)) if b > a => Some(((b - a) as f64 / played.as_secs_f64() * 10.0).round() / 10.0),
        _ => None,
    };
    let images: Vec<Value> = shots.iter().filter(|s| s["file"].is_string()).map(|s| json!({"label": s["view"], "path": s["file"]})).collect();
    Ok(told(json!({
        "mode": started["requested"],
        "pawn": first.as_ref().map(|f| if f["pawn"].is_null() { json!("none: the player has no body. The log says why (no PlayerStart, or something in the way where it starts)") } else { f["pawn"].clone() }),
        "code": stale_code(project, true),
        "assets_old": old_assets(project),
        "played_s": played.as_secs_f64().min(seconds + 5.0),
        "average_fps": fps,
        "fps_warning": if fps.is_some_and(|f| f < 20.0) { json!(if args["width"].is_null() { "Under 20 fps: timings, physics and animation in this session are not representative. Once, it may be shaders: play again. Always, ue_profile says what takes the time; in an editor the person opened, its window may be in the background (Editor Preferences > Performance > Use Less CPU when in Background)." } else { "Under 20 fps: a picture of a given width and height stops the game while it is drawn. Without them it does not." }) } else { Value::Null },
        "playtest": playtest,
        "probes": probes,
        "screenshots": shots,
        "log": log,
        "error_lines": errors,
        "stop_error": stopped,
        "cleanup_error": cleanup_error,
        "_images": images,
    })))
}

/// A traceback's line numbers as the probe's writer counts them, without the `before` lines put in
/// front of it.
fn own_lines(error: &str, before: usize) -> String {
    regex::Regex::new(r"(?m)^  line (\d+)").unwrap().replace_all(error, |c: &regex::Captures| format!("  line {}", c[1].parse::<usize>().unwrap_or(0).saturating_sub(before))).into_owned()
}

/// An answer without the fields that have nothing to say.
fn told(mut answer: Value) -> Value {
    if let Some(fields) = answer.as_object_mut() {
        fields.retain(|_, v| !v.is_null() && !v.as_array().is_some_and(Vec::is_empty));
    }
    answer
}

fn data_table(project: &Project, args: &Value) -> Result<Value> {
    let named = args["file"].as_str().is_some_and(|f| f.to_ascii_lowercase().ends_with(".json"));
    let format = args["format"].as_str().unwrap_or(if named { "json" } else { "csv" });
    required(args, "path")?;
    let file = args["file"].as_str().map(|f| {
        anyhow::ensure!(!f.contains("..") && !Path::new(f).is_absolute(), "file must be relative to the project root");
        Ok(project.root.join(f))
    }).transpose()?;
    match args["action"].as_str() {
        Some("export") => {
            let mut value = python_json(&script(PY_DATA_TABLE, &json!({"action":"export","path":args["path"],"format":format})), Duration::from_secs(120))?;
            if let Some(file) = &file {
                if let Some(parent) = file.parent() { std::fs::create_dir_all(parent)?; }
                std::fs::write(file, value["text"].as_str().unwrap_or(""))?;
                value["written"] = json!(file);
            }
            Ok(value)
        }
        Some("import") => {
            let file = file.ok_or_else(|| anyhow!("import needs file"))?;
            let text = std::fs::read_to_string(&file).with_context(|| format!("reading {}", file.display()))?;
            let start = log_len(project);
            let result = python_json(&script(PY_DATA_TABLE, &json!({"action":"import","path":args["path"],"format":format,"text":text})), Duration::from_secs(120));
            match result {
                Ok(v) => Ok(v),
                Err(e) => {
                    let said = cap_lines(log_since(project, start, Some("LogDataTable")), MAX_LOG_LINES).join("\n");
                    bail!("{e:#}{}{said}", if said.is_empty() { "" } else { "\n" })
                }
            }
        }
        _ => bail!("action must be export or import"),
    }
}

/// Averages, 95th percentiles and maxima of the timing columns of an Unreal CSV profile.
fn summarize_csv(text: &str) -> Value {
    let mut lines: Vec<&str> = text.lines().filter(|l| !l.trim().is_empty()).collect();
    // A statistic first seen during the recording adds a column, so the rows grow, and the header
    // that knows them all is written at the end, before the line that says so.
    let at_end = lines.last().is_some_and(|l| l.starts_with("[HasHeaderRowAtEnd],1"));
    if lines.last().is_some_and(|l| l.starts_with('[')) { lines.pop(); }
    let header = if at_end { lines.pop() } else { None }.or_else(|| lines.first().copied());
    let Some(header) = header else { return json!({"error":"empty profile"}) };
    let columns: Vec<&str> = header.split(',').map(str::trim).collect();
    let wanted: Vec<usize> = columns.iter().enumerate()
        .filter(|(_, c)| ["FrameTime", "GameThreadTime", "RenderThreadTime", "GPUTime", "RHIThreadTime"].contains(c) || c.starts_with("GPU/") && c.len() < 40)
        .map(|(i, _)| i).collect();
    let mut rows: Vec<Vec<f64>> = Vec::new();
    // What each thread spent its time on, and how much was drawn.
    let mut parts: Vec<(usize, f64)> = columns.iter().enumerate().filter(|(_, c)| (c.starts_with("Exclusive/GameThread/") || c.starts_with("Exclusive/RenderThread/")) && !c.ends_with("/EventWait") || matches!(**c, "RHI/DrawCalls" | "RHI/PrimitivesDrawn")).map(|(i, _)| (i, 0.0)).collect();
    let mut frames = 0.0;
    for line in lines.into_iter().skip(1) {
        let cells: Vec<&str> = line.split(',').collect();
        if cells.len() > columns.len() {
            continue;
        }
        let read = |i: &usize| cells.get(*i).map_or(Some(0.0), |cell| cell.trim().parse::<f64>().ok());
        for (i, sum) in &mut parts { *sum += read(i).unwrap_or(0.0); }
        frames += 1.0;
        let values: Option<Vec<f64>> = wanted.iter().map(read).collect();
        if let Some(values) = values { rows.push(values); }
    }
    // The frame that turns the profiler on pays for it.
    if rows.len() > 10 { rows.remove(0); }
    let mut stats = Map::new();
    for (k, i) in wanted.iter().enumerate() {
        let mut v: Vec<f64> = rows.iter().map(|r| r[k]).collect();
        // A thread the engine did not time (the render thread in the editor, on 5.9) is not at 0 ms.
        if v.iter().sum::<f64>() < 0.05 * v.len() as f64 { continue; }
        let avg = v.iter().sum::<f64>() / v.len() as f64;
        v.sort_by(|a, b| a.partial_cmp(b).unwrap());
        let p95 = v[((v.len() as f64 * 0.95) as usize).min(v.len() - 1)];
        stats.insert(columns[*i].to_string(), json!({"avg_ms": (avg * 100.0).round() / 100.0, "p95_ms": (p95 * 100.0).round() / 100.0, "max_ms": (v[v.len()-1] * 100.0).round() / 100.0}));
    }
    let frame = columns.iter().position(|c| *c == "FrameTime").and_then(|i| wanted.iter().position(|w| *w == i));
    let mut worst: Vec<(usize, f64)> = frame.map(|k| rows.iter().enumerate().map(|(n, r)| (n, r[k])).collect()).unwrap_or_default();
    worst.sort_by(|a, b| b.1.partial_cmp(&a.1).unwrap());
    let fps = stats.get("FrameTime").and_then(|f| f["avg_ms"].as_f64()).filter(|ms| *ms > 0.0).map(|ms| (1000.0 / ms * 10.0).round() / 10.0);
    let (drawn, mut costs): (Vec<_>, Vec<_>) = parts.into_iter().map(|(i, sum)| (columns[i], sum / f64::max(frames, 1.0))).partition(|(name, _)| name.starts_with("RHI/"));
    if !stats.contains_key("RenderThreadTime") {
        let busy: f64 = costs.iter().filter(|(name, _)| name.starts_with("Exclusive/RenderThread/")).map(|(_, ms)| ms).sum();
        if busy > 0.05 { stats.insert("RenderThreadTime".into(), json!({"avg_ms": (busy * 100.0).round() / 100.0})); }
    }
    costs.sort_by(|a, b| b.1.total_cmp(&a.1));
    let costs: Vec<Value> = costs.iter().take(10).filter(|(_, ms)| *ms >= 0.05).map(|(name, ms)| json!([name.trim_start_matches("Exclusive/"), (ms * 100.0).round() / 100.0])).collect();
    let drawn: Map<String, Value> = drawn.iter().map(|(name, n)| (name.trim_start_matches("RHI/").to_string(), json!(n.round()))).collect();
    json!({"frames": rows.len(), "avg_fps": fps, "stats": stats, "costs_avg_ms": costs, "per_frame": drawn,
        "worst_frames": worst.iter().take(5).map(|(n, ms)| json!({"frame": n, "ms": ms})).collect::<Vec<_>>()})
}

fn profile(project: &Project, args: &Value) -> Result<Value> {
    let seconds = args["seconds"].as_f64().unwrap_or(10.0).clamp(2.0, 120.0);
    let warmup = args["warmup"].as_f64().unwrap_or(3.0).clamp(0.0, 60.0);
    let play = args["play"].as_bool().unwrap_or(true);
    let dir = project.root.join("Saved/Profiling/CSV");
    let before: std::collections::HashSet<PathBuf> = std::fs::read_dir(&dir).map(|e| e.flatten().map(|e| e.path()).collect()).unwrap_or_default();
    // As in ue_play: the steps run in one closure, and the session and the profiler are
    // stopped after it on every path.
    let mut throttle = Value::Null;
    let mut requested = false;
    let mut recording = false;
    let run = (|| -> Result<()> {
        if play {
            throttle = request_play(json!({"mode": "pie"}), &mut requested)?["was_throttled"].clone();
            wait_for_play(true)?;
        }
        if let Some(commands) = args["console"].as_array() {
            play_step("console", json!({"commands": commands}))?;
        }
        std::thread::sleep(Duration::from_secs_f64(warmup));
        recording = true;
        play_step("console", json!({"commands": ["csvprofile start"]}))?;
        std::thread::sleep(Duration::from_secs_f64(seconds));
        play_step("console", json!({"commands": ["csvprofile stop"]}))?;
        recording = false;
        Ok(())
    })();
    if recording {
        let _ = play_step("console", json!({"commands": ["csvprofile stop"]}));
    }
    let stop_error = if requested {
        play_step("stop", json!({"restore_throttle": throttle})).and_then(|_| wait_for_play(false)).err().map(|e| format!("{e:#}"))
    } else {
        None
    };
    if let Err(error) = run {
        bail!("{error:#}{}", stop_error.map(|s| format!("\nStopping the play session also failed: {s}")).unwrap_or_default());
    }
    let mut file = None;
    for _ in 0..40 {
        file = std::fs::read_dir(&dir).ok().and_then(|e| e.flatten().map(|e| e.path())
            .filter(|p| !before.contains(p) && p.extension().is_some_and(|x| x == "csv")).max());
        if file.is_some() { break; }
        std::thread::sleep(Duration::from_millis(250));
    }
    let file = file.ok_or_else(|| anyhow!("no CSV profile appeared in {} (csvprofile needs a Development or Test build of the editor)", dir.display()))?;
    // The profiler finishes writing on a worker thread.
    std::thread::sleep(Duration::from_millis(750));
    let text = std::fs::read_to_string(&file)?;
    let mut summary = summarize_csv(&text);
    summary["file"] = json!(file);
    summary["recorded_s"] = json!(seconds);
    summary["stop_error"] = json!(stop_error);
    summary["budget_hint"] = json!("60 fps is 16.7 ms per frame, 30 fps is 33.3 ms. The largest of game thread, render thread and GPU is what limits the frame. A FrameTime of 8.3 ms is the editor's own limit of 120 fps: judge by the other times.");
    Ok(told(summary))
}

fn editor_cmd(engine: &Path) -> PathBuf {
    let bin = engine.join("Engine/Binaries");
    if cfg!(target_os = "windows") {
        bin.join("Win64/UnrealEditor-Cmd.exe")
    } else if cfg!(target_os = "macos") {
        bin.join("Mac/UnrealEditor-Cmd")
    } else {
        bin.join("Linux/UnrealEditor-Cmd")
    }
}

fn run_tests(project: &Project, args: &Value) -> Result<Value> {
    let filter = required(args, "filter")?;
    // -ExecCmds splits its commands on ',' and the automation command on ';': either would cut
    // off the Quit and leave the headless editor idling until the timeout (RA-551).
    anyhow::ensure!(!filter.contains([';', '"', ',']), "filter must be a test path prefix; separate several with '+', e.g. MyGame.A+MyGame.B");
    if args["in_editor"] == true {
        guard_project(project)?;
        // Refreshed while the tests run: a long suite must not look abandoned.
        let _hold = LockHold::take(project, &holder_id())?;
        let start = log_len(project);
        play_step("console", json!({"commands": [format!("Automation RunTests {filter}")]}))?;
        let deadline = std::time::Instant::now() + secs(args, "timeout_s", 1800);
        loop {
            // Every result line, however many tests ran.
            let lines = log_since(project, start, Some("LogAutomation"));
            if lines.iter().any(|l| l.contains("Automation Test Queue Empty") || l.contains("No automation tests matched")) {
                return tested(only_failures(test_lines(&lines)), &filter, project, true, "");
            }
            if remote("GET", "/remote/info", None, Duration::from_secs(2)).is_err() {
                if let Some(lost) = editor_lost(project) { bail!("{}{lost}", cut_short(&lines)); }
            }
            if std::time::Instant::now() > deadline {
                bail!("tests did not finish before the timeout; partial results:\n{}", cap_lines(lines, MAX_LOG_LINES).join("\n"));
            }
            std::thread::sleep(Duration::from_secs(1));
        }
    }
    let engine = engine_root(project)?;
    built(project, &engine)?;
    let cmd = editor_cmd(&engine);
    anyhow::ensure!(cmd.is_file(), "{} does not exist (build the editor, or use in_editor=true)", cmd.display());
    let report = project.root.join("Saved/Relay/TestReport").join(uuid::Uuid::new_v4().to_string());
    std::fs::create_dir_all(&report)?;
    let result = run_tests_headless(project, args, &cmd, &filter, &report);
    // Gone on every path, a timeout included.
    let _ = std::fs::remove_dir_all(&report);
    result
}

/// The editor that runs them: it draws nothing, asks nothing, and sends nobody a report of a crash.
fn tests_command(project: &Project, cmd: &Path, filter: &str, report: &Path) -> Command {
    let mut command = Command::new(cmd);
    command
        .arg(&project.uproject)
        .arg(format!("-ExecCmds=Automation RunTests {filter};Quit"))
        // A backstop: the editor exits once the queue is empty even if Quit never ran.
        .arg("-TestExit=Automation Test Queue Empty")
        .arg(format!("-ReportExportPath={}", report.display()))
        .args(["-unattended", "-nopause", "-nosplash", "-nullrhi", "-NoSound", "-stdout", "-FullStdOutLogOutput"])
        .args(crate::unreal_process::NO_REPORTS);
    crate::unreal_process::find_libraries(&mut command, &project.root);
    command
}

fn run_tests_headless(project: &Project, args: &Value, cmd: &Path, filter: &str, report: &Path) -> Result<Value> {
    let mut command = tests_command(project, cmd, filter, report);
    // Without graphics, and still the whole editor in memory.
    let _turn = crate::engine_turn::take("Unreal's automation tests", crate::engine_turn::Size { memory: 8.0, gpu: 0.0 }, Duration::from_secs(900))?;
    let (started, since) = (std::time::Instant::now(), std::time::SystemTime::now());
    let output = relay_core::proc::output_of_tree(&mut command, secs(args, "timeout_s", 1800))?
        .ok_or_else(|| anyhow!("the test run did not finish within its timeout and was stopped"))?;
    let stdout = String::from_utf8_lossy(&output.stdout);
    let index = std::fs::read_to_string(report.join("index.json")).ok()
        .and_then(|raw| serde_json::from_str::<Value>(raw.trim_start_matches('\u{feff}')).ok());
    let ran = || stdout.lines().filter(|l| l.contains("LogAutomation")).map(str::to_string).collect::<Vec<_>>();
    if index.is_none() {
        // Without its report the run never got to its end: what passed before that is not a pass.
        if let Some(crash) = crash_since(project, since) {
            bail!("{}the test run crashed: {crash}\nue_log with crash=0 has the call stack.", cut_short(&ran()));
        }
    }
    let mut value = match index {
        Some(index) => {
            let tests: Vec<Value> = index["tests"].as_array().cloned().unwrap_or_default().iter().map(|t| {
                let errors: Vec<Value> = t["entries"].as_array().cloned().unwrap_or_default().iter()
                    .filter(|e| e["event"]["type"] == "Error" || e["event"]["type"] == "Warning")
                    .map(|e| json!(format!("{}: {}", e["event"]["type"].as_str().unwrap_or(""), e["event"]["message"].as_str().unwrap_or(""))))
                    .take(20).collect();
                json!({"test": t["fullTestPath"], "state": t["state"], "messages": errors})
            }).collect();
            // Counted here: the report counts a pass with a warning as neither.
            let failed = tests.iter().filter(|t| t["state"] != "Success").count();
            only_failures(json!({"succeeded": tests.len() - failed, "failed": failed, "tests": tests}))
        }
        None => test_lines(&ran()),
    };
    value["exit_code"] = json!(output.status.code());
    value["seconds"] = json!(started.elapsed().as_secs());
    tested(value, filter, project, false, &stdout)
}

/// How far a run got that never ended.
fn cut_short(lines: &[String]) -> String {
    let started = regex::Regex::new(r"Test Started\. Name=\{([^}]*)\} Path=\{([^}]*)\}").unwrap();
    let Some(last) = lines.iter().rev().find_map(|l| started.captures(l)) else { return String::new() };
    let done = test_lines(lines);
    format!("the run was cut short in {} ({} tests passed before it, {} failed; those after it never ran): ", &last[2], done["succeeded"], done["failed"])
}

/// A run's answer, or why there is none: no test ran is not "0 failed".
fn tested(mut run: Value, filter: &str, project: &Project, live: bool, log: &str) -> Result<Value> {
    let count = |key: &str| run[key].as_u64().unwrap_or(0);
    if count("succeeded") + count("failed") == 0 {
        let wrong: Vec<&str> = log.lines().filter(|l| l.contains("Error:") && !l.contains("No automation tests matched")).take(8).collect();
        if log.contains("No automation tests matched") || live {
            bail!("no test's path starts with {filter:?}. Paths are the name given to IMPLEMENT_SIMPLE_AUTOMATION_TEST or BEGIN_DEFINE_SPEC; a test only just written needs ue_build first{}.", if live { ", and the editor started again" } else { "" });
        }
        bail!("the test run ended without running a test (exit code {}):\n{}", run["exit_code"], if wrong.is_empty() { tail(log, 20) } else { wrong.join("\n") });
    }
    if let Some(note) = stale_code(project, live) { run["code"] = json!(note); }
    Ok(told(run))
}

/// A run's failures in full, and of the tests that passed without a word only the names.
fn only_failures(mut run: Value) -> Value {
    let (quiet, told): (Vec<Value>, Vec<Value>) = run["tests"].as_array().cloned().unwrap_or_default().into_iter()
        .partition(|t| t["state"] == "Success" && t["messages"].as_array().is_none_or(|m| m.is_empty()));
    run["tests"] = json!(told);
    let names: Vec<&Value> = quiet.iter().map(|t| &t["test"]).collect();
    run["passed"] = if names.len() > 40 { json!(format!("{} tests, all without messages", names.len())) } else { json!(names) };
    run
}

/// Results from `LogAutomationController` lines: `Test Completed. Result={Success} Name={..} Path={..}`.
fn test_lines(lines: &[String]) -> Value {
    let re = regex::Regex::new(r"Result=\{(\w+)\}\s+Name=\{([^}]*)\}\s+Path=\{([^}]*)\}").unwrap();
    let tests: Vec<Value> = lines.iter().filter_map(|l| re.captures(l)).map(|c| json!({"test": &c[3], "name": &c[2], "state": &c[1]})).collect();
    let failed = tests.iter().filter(|t| t["state"] != "Success").count();
    json!({"succeeded": tests.len() - failed, "failed": failed, "tests": tests,
        "errors": lines.iter().filter(|l| l.contains("Error")).take(50).collect::<Vec<_>>()})
}

/// The project's crashes, newest first: the reports, and the logs of sessions that ended in one. An editor
/// without a window writes no report, so its log is all there is of it. `since`: only those after it.
fn crashes(project: &Project, since: Option<std::time::SystemTime>) -> Vec<(std::time::SystemTime, PathBuf, Option<Value>)> {
    let entries = |dir: &str| std::fs::read_dir(project.root.join("Saved").join(dir)).into_iter().flatten().flatten()
        .filter_map(|e| Some((e.metadata().ok()?.modified().ok()?, e.path())))
        .filter(|(at, _)| since.is_none_or(|since| *at >= since)).collect::<Vec<_>>();
    let mut found: Vec<(std::time::SystemTime, PathBuf, Option<Value>)> = entries("Crashes").into_iter().filter(|(_, path)| path.is_dir()).map(|(at, path)| (at, path, None)).collect();
    let mut logs: Vec<_> = entries("Logs").into_iter().filter(|(_, path)| path.extension().is_some_and(|x| x == "log") && path.file_name().is_some_and(|name| name.to_string_lossy().starts_with(&project.name))).collect();
    logs.sort_by_key(|log| std::cmp::Reverse(log.0));
    for (at, path) in logs.into_iter().take(12) {
        // The report of the same crash says more.
        if found.iter().any(|(other, _, log)| log.is_none() && at.duration_since(*other).or_else(|_| other.duration_since(at)).is_ok_and(|apart| apart < Duration::from_secs(90))) { continue; }
        if let Some(crash) = std::fs::read(&path).ok().and_then(|bytes| logged_crash(project, &String::from_utf8_lossy(&bytes))) { found.push((at, path, Some(crash))); }
    }
    found.sort_by_key(|c| std::cmp::Reverse(c.0));
    found
}

fn crash(project: &Project, index: usize) -> Result<Value> {
    let mut crashes = crashes(project, None);
    let of = crashes.len();
    anyhow::ensure!(of > 0, "there are no crash reports in {}, and none of the last logs ends in a crash: the editor and the game have not crashed here", project.root.join("Saved/Crashes").display());
    anyhow::ensure!(index < of, "there are {of} crashes; the newest is 0");
    let mut crash = read_crash(project, crashes.swap_remove(index));
    crash["of"] = json!(of);
    Ok(told(crash))
}

/// Stack lines without the addresses and the paths of the machine the engine was built on, and those of
/// them in the project's own modules.
fn frames<'a>(project: &Project, lines: impl Iterator<Item = &'a str>) -> (Vec<String>, Option<Vec<String>>) {
    let address = regex::Regex::new(r"^0x[0-9a-fA-F]+\s+").unwrap();
    let built_at = regex::Regex::new(r"\[[^\]]*?/(Engine/[^\]]*)\]").unwrap();
    let stack: Vec<String> = lines.map(str::trim).filter(|l| !l.is_empty())
        .map(|line| built_at.replace(&address.replace(line, ""), "[$1]").replace("/./", "/").replace("libUnrealEditor-", "").replace("UnrealEditor-", "").replace(".so!", "!").replace(".dll!", "!")).collect();
    let modules = names_with_suffix(&project.root.join("Source"), ".Build.cs", 2).into_iter().chain(names_with_suffix(&project.root.join("Plugins"), ".Build.cs", 5)).collect::<Vec<_>>();
    let yours: Vec<String> = stack.iter().filter(|line| modules.iter().any(|m| line.starts_with(&format!("{m}!")) || line.starts_with(&format!("{m} ")))).cloned().collect();
    (stack.into_iter().take(25).collect(), Some(yours).filter(|yours| !yours.is_empty()))
}

/// The crash a log ends in: its reason, said last just above the stack, and the stack.
fn logged_crash(project: &Project, text: &str) -> Option<Value> {
    let stamp = regex::Regex::new(r"^(?:\[[\d.:-]+\]\[\s*\d+\])?(?:Log\w+: )?(?:Error: |Fatal: )?(?:appError called: )?").unwrap();
    let frame = regex::Regex::new(r"^0x[0-9a-fA-F]{8,16}\s+\S+!").unwrap();
    let lines: Vec<&str> = text.lines().map(|line| &line[stamp.find(line).map_or(0, |m| m.end())..]).collect();
    let reason = |line: &str| ["Assertion failed: ", "Unhandled Exception: ", "Fatal error", "Critical error"].iter().any(|word| line.trim_start_matches(['=', ' ']).starts_with(word));
    // An `ensure` has a stack too, marked, and the session goes on.
    let at = (0..lines.len()).rev().find(|n| reason(lines[*n]) && lines[*n + 1..].iter().take(8).any(|line| frame.is_match(line)))?;
    let stack_at = at + 1 + lines[at + 1..].iter().position(|line| frame.is_match(line))?;
    let error = lines[at..stack_at].iter().map(|line| line.trim()).filter(|line| !line.is_empty()).collect::<Vec<_>>().join(" ");
    let first = lines.iter().position(|line| reason(line)).unwrap_or(at);
    let (stack, yours) = frames(project, lines[stack_at..].iter().copied().take_while(|line| frame.is_match(line)));
    Some(json!({"error": error, "in_your_code": yours, "callstack": stack, "log_before": tail(&text.lines().take(first).collect::<Vec<_>>().join("\n"), 12)}))
}

/// One crash without its repeats: the same stack stands in a report three times, with the paths of
/// the machine the engine was built on.
fn read_crash(project: &Project, (_, folder, log): (std::time::SystemTime, PathBuf, Option<Value>)) -> Value {
    if let Some(mut crash) = log {
        crash["log"] = json!(folder);
        return crash;
    }
    let context = std::fs::read_to_string(folder.join("CrashContext.runtime-xml")).unwrap_or_default();
    let field = |name: &str| -> Option<String> {
        let re = regex::Regex::new(&format!(r"(?s)<{name}>(.*?)</{name}>")).ok()?;
        re.captures(&context).map(|c| c[1].trim().replace("&lt;", "<").replace("&gt;", ">").replace("&quot;", "\"").replace("&apos;", "'").replace("&amp;", "&")).filter(|v| !v.is_empty())
    };
    let address = regex::Regex::new(r"^0x[0-9a-fA-F]+\s+").unwrap();
    let said = field("ErrorMessage").unwrap_or_default();
    let error = said.lines().take_while(|l| !address.is_match(l)).map(str::trim).filter(|l| !l.is_empty()).collect::<Vec<_>>().join(" ");
    let (stack, yours) = frames(project, field("CallStack").unwrap_or_default().lines());
    let log = std::fs::read_dir(&folder).ok().and_then(|e| e.flatten().map(|e| e.path()).find(|p| p.extension().is_some_and(|x| x == "log")));
    // The last lines before the crash writes its own stack into the log.
    let before = log.and_then(|p| std::fs::read(p).ok()).map(|bytes| {
        let text = String::from_utf8_lossy(&bytes).into_owned();
        let lines: Vec<&str> = text.lines().collect();
        let end = lines.iter().position(|l| l.contains("=== Critical error: ===") || l.contains("appError called") || l.contains("Assertion failed:")).unwrap_or(lines.len());
        tail(&lines[..end].join("\n"), 12)
    });
    json!({
        "folder": folder,
        "error": if error.is_empty() { None } else { Some(error) },
        "crash_type": field("CrashType"),
        "in_your_code": yours,
        "callstack": stack,
        "log_before": before,
    })
}

// ---------------------------------------------------------------- seeing

/// The calls whose pictures are kept: an answer names its files, and a person asks for them.
const KEPT_CAPTURES: usize = 40;

/// A folder for one call's pictures. The oldest of them go, past [`KEPT_CAPTURES`].
fn capture_dir(project: &Project) -> Result<PathBuf> {
    let all = project.root.join("Saved/Relay/Captures");
    let dir = all.join(uuid::Uuid::new_v4().to_string());
    std::fs::create_dir_all(&dir).with_context(|| format!("creating {}", dir.display()))?;
    let mut old: Vec<(std::time::SystemTime, PathBuf)> = std::fs::read_dir(&all).into_iter().flatten().flatten()
        .filter(|e| e.file_name().to_str().is_some_and(|n| uuid::Uuid::parse_str(n).is_ok()) && e.file_type().is_ok_and(|t| t.is_dir()))
        .filter(|e| e.path() != dir)
        .filter_map(|e| Some((e.metadata().ok()?.modified().ok()?, e.path()))).collect();
    old.sort();
    for (_, old) in old.iter().take((old.len() + 1).saturating_sub(KEPT_CAPTURES)) {
        let _ = std::fs::remove_dir_all(old);
    }
    Ok(dir)
}

/// Attach the PNGs a capture script wrote as `_images`, which the MCP layer turns into image
/// content. They stay where the answer says they are.
fn with_images(result: Result<Value>, dir: &Path) -> Result<Value> {
    let mut value = match result {
        Ok(value) => value,
        Err(error) => {
            let _ = std::fs::remove_dir_all(dir);
            return Err(error);
        }
    };
    let mut images = Vec::new();
    for file in value["files"].as_array().cloned().unwrap_or_default() {
        let path = PathBuf::from(file["file"].as_str().unwrap_or(""));
        // Some engine versions append the extension themselves.
        let found = [path.clone(), path.with_extension("png.png")].into_iter().find(|p| p.is_file());
        match found {
            Some(found) => images.push(json!({"label": file["view"], "path": found})),
            None => images.push(json!({"label": file["view"], "missing": path})),
        }
    }
    value["_images"] = json!(images);
    Ok(value)
}

fn anim_preview(project: &Project, args: &Value) -> Result<Value> {
    let dir = capture_dir(project)?;
    let mut base = args.clone();
    if base.get("samples").is_none() && base.get("times").is_none() {
        base["samples"] = json!(4);
    }
    let run = |action: &str, extra: Value| -> Result<Value> {
        let mut a = base.clone();
        a["action"] = json!(action);
        if let (Some(target), Some(extra)) = (a.as_object_mut(), extra.as_object()) {
            for (k, v) in extra {
                target.insert(k.clone(), v.clone());
            }
        }
        python_json(&script(PY_ANIM_PREVIEW, &a), Duration::from_secs(120))
    };
    let outcome = (|| -> Result<Value> {
        let setup = run("setup", json!({}))?;
        let times: Vec<f64> = setup["times"].as_array().cloned().unwrap_or_default().iter().filter_map(Value::as_f64).take(8).collect();
        let settle = Duration::from_millis(args["settle_ms"].as_u64().unwrap_or(400).clamp(50, 5000));
        let mut files = Vec::new();
        let mut poses = Vec::new();
        for (i, t) in times.iter().enumerate() {
            run("pose", json!({"time": t}))?;
            // The editor applies a pose on its next tick; check before taking the picture.
            let mut check = Value::Null;
            for _ in 0..8 {
                std::thread::sleep(settle);
                check = run("check", json!({"time": t}))?;
                if check["off_by_cm"].as_f64().unwrap_or(f64::MAX) <= 1.5 {
                    break;
                }
            }
            poses.push(json!({"time": t, "pose_applied": check["off_by_cm"].as_f64().unwrap_or(f64::MAX) <= 1.5, "off_by_cm": check["off_by_cm"]}));
            let capture_args = json!({
                "actors": setup["actors"], "forward": setup["forward"],
                "center": check["center"], "radius": check["radius"],
                "views": args.get("views").cloned().unwrap_or(json!(["front", "right"])),
                // The preview is spawned away from level geometry, so isolation is rarely needed.
                "isolate": args["isolate"].as_bool().unwrap_or(false),
                "width": args.get("width").cloned().unwrap_or(json!(480)),
                "height": args.get("height").cloned().unwrap_or(json!(480)),
                "out_dir": dir, "prefix": format!("t{i}_{t:.3}s"),
            });
            let shot = python_json(&script(PY_CAPTURE, &capture_args), Duration::from_secs(120))?;
            files.extend(shot["files"].as_array().cloned().unwrap_or_default());
        }
        let stale = poses.iter().any(|p| p["pose_applied"] == false);
        Ok(json!({
            "files": files,
            "poses": poses,
            "warning": if stale { json!("Some pictures show another pose than the clip has at that time (off_by_cm): the editor had not drawn the new one yet. Raise settle_ms, and trust ue_anim's numbers over these images.") } else { Value::Null },
        }))
    })();
    let cleanup = run("cleanup", json!({}));
    let mut value = with_images(outcome, &dir)?;
    if let Err(error) = cleanup {
        value["cleanup_error"] = json!(format!("{error:#}"));
    }
    Ok(value)
}

fn required(args: &Value, key: &str) -> Result<String> {
    args[key].as_str().filter(|v| !v.trim().is_empty()).map(str::to_string).ok_or_else(|| anyhow!("{key} is required"))
}

fn secs(args: &Value, key: &str, default: u64) -> Duration {
    Duration::from_secs(args[key].as_u64().unwrap_or(default).clamp(5, 7200))
}

/// A JSON string literal is also a valid Python string literal.
fn py_str(text: &str) -> String {
    serde_json::to_string(text).expect("a string serializes")
}

// ---------------------------------------------------------------- the project on disk

struct Project {
    uproject: PathBuf,
    root: PathBuf,
    name: String,
    descriptor: Value,
}

impl Project {
    fn find() -> Result<Project> {
        let uproject = match std::env::var_os("UE_PROJECT") {
            Some(path) => PathBuf::from(path),
            None => {
                let start = std::env::var_os("RELAY_WORKTREE").map(PathBuf::from)
                    .filter(|p| p.is_dir())
                    .unwrap_or(std::env::current_dir()?);
                find_uproject(&start).ok_or_else(|| anyhow!(
                    "no .uproject within three folders of {}. To make a new project: skill unreal-pipeline, reference/project-from-nothing.md. One that is elsewhere: set UE_PROJECT to its file", start.display()
                ))?
            }
        };
        let raw = std::fs::read_to_string(&uproject).with_context(|| format!("reading {}", uproject.display()))?;
        let descriptor: Value = serde_json::from_str(&raw).with_context(|| format!("parsing {}", uproject.display()))?;
        let root = uproject.parent().map(Path::to_path_buf).unwrap_or_default();
        let name = uproject.file_stem().map(|s| s.to_string_lossy().into_owned()).unwrap_or_default();
        Ok(Project { uproject, root, name, descriptor })
    }

    fn log_path(&self) -> PathBuf {
        self.root.join("Saved/Logs").join(format!("{}.log", self.name))
    }
}

fn find_uproject(start: &Path) -> Option<PathBuf> {
    search_uproject(start).or_else(|| {
        // A game repository linked into this project (`.relay/linked/<name>`, linked.rs), which
        // the search above skips with every dot folder: the first, by name, that holds one.
        let mut linked: Vec<PathBuf> = std::fs::read_dir(start.join(".relay").join("linked")).into_iter().flatten().flatten()
            .map(|entry| entry.path()).filter(|path| path.is_dir()).collect();
        linked.sort();
        linked.iter().find_map(|repo| search_uproject(repo))
    })
}

fn search_uproject(start: &Path) -> Option<PathBuf> {
    let mut level = vec![start.to_path_buf()];
    for _ in 0..=3 {
        let mut next = Vec::new();
        for dir in &level {
            let Ok(entries) = std::fs::read_dir(dir) else { continue };
            let mut entries: Vec<_> = entries.flatten().collect();
            entries.sort_by_key(|e| e.file_name());
            for entry in &entries {
                let path = entry.path();
                if path.extension().is_some_and(|e| e == "uproject") && path.is_file() {
                    return Some(path);
                }
            }
            for entry in entries {
                let name = entry.file_name().to_string_lossy().into_owned();
                if entry.path().is_dir() && !name.starts_with('.') && !SKIP_DIRS.contains(&name.as_str()) {
                    next.push(entry.path());
                }
            }
        }
        level = next;
    }
    None
}

/// The engine directory (the one holding `Engine/`) this project builds with.
fn engine_root(project: &Project) -> Result<PathBuf> {
    let association = project.descriptor["EngineAssociation"].as_str().unwrap_or("").trim().to_string();
    crate::unreal_process::engine_root(&project.uproject, &project.root, &association, &project.log_path())
}

/// The folder of the project in `start`, for a command that builds it.
pub(crate) fn project_root(start: &Path) -> Option<PathBuf> {
    find_uproject(start)?.parent().map(Path::to_path_buf)
}

/// Give a worktree the build of the checkout most like it, before anything is built or started in
/// it (`unreal_seed.rs`). The caller holds the checkout's build lock.
fn seed(project: &Project, engine: &Path) -> Option<crate::unreal_seed::Seeded> {
    let place = crate::unreal_seed::Place::of(&project.root)?;
    let of_engine = crate::unreal_process::module_manifest(&engine.join("Engine"), host_platform());
    crate::unreal_seed::seed(&place, host_platform(), of_engine["build_id"].as_str()).unwrap_or(None)
}

/// Refuse to start Unreal on C++ that was never compiled here, as in a checkout or a worktree just
/// made: without a window it ends with no word of it, and the tests with "0 failed".
fn built(project: &Project, engine: &Path) -> Result<()> {
    let modules: Vec<&str> = project.descriptor["Modules"].as_array().into_iter().flatten()
        .filter(|m| matches!(m["Type"].as_str(), Some("Runtime" | "Editor" | "Developer" | "UncookedOnly")) && m.as_object().is_some_and(|m| !m.keys().any(|k| k.ends_with("List"))))
        .filter_map(|m| m["Name"].as_str()).collect();
    if modules.is_empty() {
        return Ok(());
    }
    if !project.root.join("Binaries").exists() {
        let _building = crate::unreal_seed::BuildLock::take(&project.root)?;
        seed(project, engine);
    }
    let here = crate::unreal_process::module_manifest(&project.root, host_platform());
    let missing: Vec<&&str> = modules.iter().filter(|m| here["modules"][**m].as_str().is_none_or(|file| !project.root.join("Binaries").join(host_platform()).join(file).is_file())).collect();
    anyhow::ensure!(missing.is_empty(), "this project's C++ is not built in this checkout ({missing:?}), so Unreal cannot start on it: run ue_build first");
    let of_engine = crate::unreal_process::module_manifest(&engine.join("Engine"), host_platform());
    anyhow::ensure!(of_engine["build_id"].is_null() || here["build_id"] == of_engine["build_id"],
        "this project's C++ was built for another build of the engine ({} here, {} in {}): run ue_build first", here["build_id"], of_engine["build_id"], engine.display());
    Ok(())
}

/// When `ue_build` last found everything up to date: a file saved with the same text in it is newer
/// than the module it is in, and nothing is built again for it.
fn build_stamp(project: &Project) -> PathBuf {
    project.root.join("Saved/Relay/built")
}

/// The newest module here, and when everything was last built: that, or a later build that found nothing to do.
fn built_at(project: &Project) -> Option<(std::time::SystemTime, std::time::SystemTime)> {
    let time = |path: &Path| std::fs::metadata(path).and_then(|m| m.modified()).ok();
    let manifest = crate::unreal_process::module_manifest(&project.root, host_platform());
    let module = manifest["modules"].as_object()?.values().filter_map(|f| time(&project.root.join("Binaries").join(host_platform()).join(f.as_str()?))).max()?;
    Some((module, time(&build_stamp(project)).map_or(module, |stamp| stamp.max(module))))
}

/// C++ changed since the code that runs was built, or None: the old code was what got played or
/// tested. `live` asks about the running editor, which loaded its modules when it started.
fn stale_code(project: &Project, live: bool) -> Option<String> {
    let time = |path: &Path| std::fs::metadata(path).and_then(|m| m.modified()).ok();
    let (module, mut code) = built_at(project)?;
    let started = if live { time(&editor_record(project)).filter(|_| launched_port(project).is_some()) } else { None };
    if let Some(started) = started.filter(|started| module > *started) { code = started; }
    let mut newer: Vec<String> = Vec::new();
    let mut folders = vec![(project.root.join("Source"), 0)];
    folders.extend(std::fs::read_dir(project.root.join("Plugins")).into_iter().flatten().flatten().map(|e| (e.path().join("Source"), 0)));
    while let Some((dir, depth)) = folders.pop() {
        for entry in std::fs::read_dir(&dir).into_iter().flatten().flatten() {
            let path = entry.path();
            if path.is_dir() {
                if depth < 8 { folders.push((path, depth + 1)); }
            } else if path.extension().is_some_and(|e| e == "h" || e == "cpp" || e == "inl" || e == "cs") && time(&path).is_some_and(|t| t > code) {
                newer.push(path.strip_prefix(&project.root).unwrap_or(&path).display().to_string());
            }
        }
    }
    if newer.is_empty() {
        return None;
    }
    newer.sort();
    let (n, files) = (newer.len(), newer[..newer.len().min(3)].join(", "));
    Some(format!("this ran without the newest C++: {files}{} changed after it was built. ue_build{} brings it in", if n > 3 { format!(" and {} more", n - 3) } else { String::new() }, if live { " with restart_editor" } else { "" }))
}

pub(crate) fn host_platform() -> &'static str {
    if cfg!(target_os = "windows") { "Win64" } else if cfg!(target_os = "macos") { "Mac" } else { "Linux" }
}

fn build_script(engine: &Path) -> PathBuf {
    let batch = engine.join("Engine/Build/BatchFiles");
    if cfg!(target_os = "windows") {
        batch.join("Build.bat")
    } else if cfg!(target_os = "macos") {
        batch.join("Mac/Build.sh")
    } else {
        batch.join("Linux/Build.sh")
    }
}

fn names_with_suffix(dir: &Path, suffix: &str, depth: usize) -> Vec<String> {
    let mut out = Vec::new();
    let Ok(entries) = std::fs::read_dir(dir) else { return out };
    for entry in entries.flatten() {
        let path = entry.path();
        let name = entry.file_name().to_string_lossy().into_owned();
        if path.is_dir() && depth > 0 && !SKIP_DIRS.contains(&name.as_str()) {
            out.extend(names_with_suffix(&path, suffix, depth - 1));
        } else if let Some(stem) = name.strip_suffix(suffix) {
            out.push(stem.to_string());
        }
    }
    out.sort();
    out
}

fn project_info(project: &Project) -> Result<Value> {
    let source = project.root.join("Source");
    let targets = names_with_suffix(&source, ".Target.cs", 0);
    let modules = names_with_suffix(&source, ".Build.cs", 2);
    let plugins = names_with_suffix(&project.root.join("Plugins"), ".uplugin", 2);
    let configs = names_with_suffix(&project.root.join("Config"), ".ini", 1);
    let mut counts = Map::new();
    let mut maps = Vec::new();
    let mut seen = 0usize;
    let content = project.root.join("Content");
    count_content(&content, &content, &mut counts, &mut maps, &mut seen);
    let engine = engine_root(project);
    let sources = crate::unreal_sources::check(&project.root, engine.as_deref().ok());
    Ok(json!({
        "name": project.name,
        "uproject": project.uproject,
        "root": project.root,
        "engine_association": project.descriptor["EngineAssociation"],
        "engine_root": engine.as_ref().ok(),
        "engine_problem": engine.as_ref().err().map(|e| e.to_string()),
        "descriptor_modules": project.descriptor["Modules"],
        "descriptor_plugins": project.descriptor["Plugins"],
        "target_platforms": project.descriptor["TargetPlatforms"],
        "targets": targets,
        "cpp_modules": modules,
        "blueprint_only": targets.is_empty(),
        "project_plugins": plugins,
        "config_files": configs,
        "content_files_by_extension": counts,
        "content_files_scanned": seen,
        "assets_missing": placeholder_note(project),
        "assets_old": sources.note(&project.root),
        "sources_old": sources.warning(&project.root),
        "maps": maps,
        "log": project.log_path(),
        "log_exists": project.log_path().is_file(),
    }))
}

/// Assets that are only Git LFS pointers: the checkout got the names of its big files and not the
/// files. The editor calls each one broken.
fn placeholders(dir: &Path) -> usize {
    std::fs::read_dir(dir).into_iter().flatten().flatten().map(|entry| {
        let Ok(meta) = entry.metadata() else { return 0 };
        if meta.is_dir() { return placeholders(&entry.path()); }
        let asset = entry.path().extension().is_some_and(|ext| ext == "uasset" || ext == "umap");
        usize::from(asset && meta.len() < 1024 && std::fs::read(entry.path()).is_ok_and(|text| text.starts_with(b"version https://git-lfs")))
    }).sum()
}

/// Assets the game shows as they were before their source changed.
fn old_assets(project: &Project) -> Option<String> {
    crate::unreal_sources::check(&project.root, engine_root(project).ok().as_deref()).note(&project.root)
}

/// This folder's project, and its engine when it can be found.
pub(crate) fn project_and_engine() -> Result<(PathBuf, Option<PathBuf>)> {
    let project = Project::find()?;
    let engine = engine_root(&project).ok();
    Ok((project.root, engine))
}

fn placeholder_note(project: &Project) -> Option<String> {
    let count = placeholders(&project.root.join("Content"));
    (count > 0).then(|| format!("{count} assets here are only Git LFS placeholders, not the files: `git lfs install --local; git lfs pull` in the checkout brings them"))
}

fn count_content(base: &Path, dir: &Path, counts: &mut Map<String, Value>, maps: &mut Vec<String>, seen: &mut usize) {
    let Ok(entries) = std::fs::read_dir(dir) else { return };
    for entry in entries.flatten() {
        if *seen >= 200_000 {
            return;
        }
        let path = entry.path();
        if path.is_dir() {
            count_content(base, &path, counts, maps, seen);
            continue;
        }
        *seen += 1;
        let ext = path.extension().map(|e| e.to_string_lossy().to_lowercase()).unwrap_or_default();
        let slot = counts.entry(ext.clone()).or_insert(json!(0));
        *slot = json!(slot.as_u64().unwrap_or(0) + 1);
        if ext == "umap" && maps.len() < 200 {
            if let Ok(relative) = path.with_extension("").strip_prefix(base) {
                maps.push(format!("/Game/{}", relative.display()));
            }
        }
    }
}

fn setup_check(project: &Project, fix: bool) -> Result<Value> {
    let listed = project.descriptor["Plugins"].as_array().cloned().unwrap_or_default();
    let state = |name: &str| listed.iter().find(|p| p["Name"] == name).map(|p| p["Enabled"].as_bool().unwrap_or(false));
    let missing: Vec<&str> = BRIDGE_PLUGINS.iter().copied().filter(|name| state(name) != Some(true)).collect();
    let mut fixed = Vec::new();
    if fix && !missing.is_empty() {
        let mut descriptor = project.descriptor.clone();
        if !descriptor["Plugins"].is_array() {
            descriptor["Plugins"] = json!([]);
        }
        let plugins = descriptor["Plugins"].as_array_mut().expect("just made an array");
        for name in &missing {
            match plugins.iter_mut().find(|p| p["Name"] == *name) {
                Some(entry) => entry["Enabled"] = json!(true),
                None => plugins.push(json!({"Name": name, "Enabled": true})),
            }
            fixed.push(*name);
        }
        // Unreal writes descriptors with tabs; keeping that keeps the diff to the added lines.
        let mut out = Vec::new();
        let formatter = serde_json::ser::PrettyFormatter::with_indent(b"\t");
        let mut serializer = serde_json::Serializer::with_formatter(&mut out, formatter);
        serde::Serialize::serialize(&descriptor, &mut serializer)?;
        out.extend_from_slice(b"\n");
        std::fs::write(&project.uproject, out).with_context(|| format!("writing {}", project.uproject.display()))?;
    }
    let ini = if fix { Some(write_remote_control_ini(project)?) } else { None };
    let editor_ini = if fix { Some(write_editor_settings_ini(project)?) } else { None };
    let editor = remote("GET", "/remote/info", None, Duration::from_secs(3));
    let python_ok = match &editor {
        Ok(_) => python("print('relay-python-ok')", Duration::from_secs(20))
            .map(|v| v.to_string().contains("relay-python-ok"))
            .map_err(|e| e.to_string()),
        Err(_) => Err("editor not reachable".into()),
    };
    // The running editor's value; with fix, also switched off now, so the editor writes the
    // same value back when it quits.
    let throttled = match &python_ok {
        Ok(true) => python_json(&format!(
            "{PY_SEND}\nimport json, unreal\ns = unreal.get_default_object(unreal.EditorPerformanceSettings)\nwas = bool(s.get_editor_property('throttle_cpu_when_not_foreground'))\n{}print('RELAY_JSON:' + json.dumps(was))\n",
            if fix { "s.set_editor_property('throttle_cpu_when_not_foreground', False)\n" } else { "" }
        ), Duration::from_secs(20)).ok().and_then(|v| v.as_bool()),
        _ => None,
    };
    let mut advice = Vec::new();
    if !missing.is_empty() && fixed.is_empty() {
        advice.push(format!("Enable {} (Edit > Plugins, or run ue_editor check with fix=true) and restart the editor.", missing.join(", ")));
    }
    if !fixed.is_empty() {
        advice.push("The .uproject now lists the bridge plugins; the editor must be restarted to load them.".to_string());
    }
    if ini.as_ref().is_some_and(|i| i["changed"] == true) {
        advice.push("Config/DefaultRemoteControl.ini now enables the web server at start-up, remote Python and remote function calls; restart the editor (ue_editor quit, then ue_editor launch) to apply it. That file is shared project config: once committed, every teammate's editor serves unauthenticated remote Python on localhost. Commit it only with the team's agreement (or set a passphrase and UE_REMOTE_CONTROL_PASSPHRASE).".to_string());
    }
    if throttled == Some(true) && !fix {
        advice.push("Use Less CPU when in Background is on: the editor barely ticks while another window has focus. Run ue_editor check with fix=true to turn it off for good (it writes Config/DefaultEditorPerProjectUserSettings.ini).".to_string());
    }
    if editor.is_err() {
        advice.push("No editor answers. ue_editor launch starts one that needs none of this setup; the plugins and settings here are only for an editor a person opens by hand (then: `WebControl.StartServer` in its console, or fix=true and a restart).".to_string());
    } else if let Err(error) = &python_ok {
        advice.push(format!("Remote Python failed ({error}). Run ue_editor check with fix=true (writes Config/DefaultRemoteControl.ini) and restart the editor; make sure the Python Editor Script Plugin is enabled."));
    }
    Ok(json!({
        "uproject": project.uproject,
        "bridge_plugins": BRIDGE_PLUGINS.iter().map(|name| json!({"name": name, "enabled": state(name) == Some(true) || fixed.contains(name)})).collect::<Vec<_>>(),
        "added_to_uproject": fixed,
        "remote_control_ini": ini,
        "background_throttle": {"was_on": throttled, "ini": editor_ini},
        "remote_control_url": remote_base(),
        "editor_reachable": editor.is_ok(),
        "editor_error": editor.err().map(|e| e.to_string()),
        "remote_python": python_ok.is_ok_and(|ok| ok),
        "ready": missing.is_empty() && advice.is_empty(),
        "advice": advice,
    }))
}

fn build(project: &Project, args: &Value) -> Result<Value> {
    let engine = engine_root(project)?;
    let files: Vec<PathBuf> = args["files"].as_array().into_iter().flatten().filter_map(Value::as_str).map(|f| project.root.join(f)).collect();
    if let Some(gone) = files.iter().find(|f| !f.is_file()) { bail!("{} does not exist", gone.display()); }
    // A running editor (or a crash reporter left from one) makes UnrealBuildTool build a
    // numbered hot-reload module that the editor never loads: old code keeps running.
    let restart = args["restart_editor"] == true && files.is_empty();
    // A restart keeps the lock from the quit through the build to the relaunch: released in
    // between, another agent could launch the editor while the build tool writes its binaries.
    let _hold = if restart { Some(LockHold::take(project, &holder_id())?) } else { None };
    let script = build_script(&engine);
    anyhow::ensure!(script.is_file(), "{} does not exist", script.display());
    let targets = names_with_suffix(&project.root.join("Source"), ".Target.cs", 0);
    if targets.is_empty() && args["target"].is_null() && names_with_suffix(&project.root.join("Plugins"), ".Build.cs", 5).is_empty() {
        bail!("{} has no C++ (no Source/*.Target.cs), so there is nothing to build: it runs as it is. To give it C++, see project-from-nothing.md of the skill unreal-pipeline.", project.name);
    }
    let target = match args["target"].as_str().filter(|t| !t.is_empty()) {
        Some(target) => target.to_string(),
        None => targets.iter().find(|t| t.ends_with("Editor")).cloned().unwrap_or_else(|| format!("{}Editor", project.name)),
    };
    let platform = args["platform"].as_str().filter(|p| !p.is_empty()).unwrap_or(host_platform()).to_string();
    let configuration = args["configuration"].as_str().filter(|c| !c.is_empty()).unwrap_or("Development").to_string();
    // One build at a time in a checkout, and none while another worktree copies this one's.
    let _building = crate::unreal_seed::BuildLock::take(&project.root)?;
    let seeded = seed(project, &engine);
    let place = crate::unreal_seed::Place::of(&project.root);
    let view = place.as_ref().and_then(|place| place.view(Some(&engine)));
    let seen = |path: &Path| match (&place, &view) { (Some(place), Some(_)) => place.viewed(&path.canonicalize().unwrap_or_else(|_| path.to_path_buf())), _ => path.to_path_buf() };
    // An agent shell's checked `rm` spins for ever inside Unreal's build sandbox, where the link
    // script calls it. The check stays; the sandbox goes.
    let checked_rm = std::env::var_os("PATH").is_some_and(|path| std::env::split_paths(&path).any(|dir| dir.to_string_lossy().contains("/rm-guard/")));
    let compile = |extra: &[String]| -> Result<(std::process::ExitStatus, String)> {
        crate::unreal_seed::notice_quick_edits(&project.root, &match (&place, &view) { (Some(place), Some(_)) => place.kept(), _ => project.root.clone() });
        for again in 0.. {
            let mut command = Command::new(&script);
            command.arg(&target).arg(&platform).arg(&configuration)
                .arg(format!("-Project={}", seen(&project.uproject).display()))
                .args(["-WaitMutex", "-FromMsBuild"]).args(extra)
                .current_dir(&engine);
            if checked_rm { command.arg("-NoUBA"); }
            if let Some(view) = &view { view.enter(&mut command, None); }
            let output = relay_core::proc::output_of_tree(&mut command, secs(args, "timeout_s", 3600)).with_context(|| format!("running {}", script.display()))?;
            let Some(output) = output else {
                bail!("the build did not finish within its timeout and was stopped, with everything it started. If it stood still at linking, another build may hold the lock: look for UnrealBuildTool processes.");
            };
            let text = format!("{}{}", String::from_utf8_lossy(&output.stdout), String::from_utf8_lossy(&output.stderr));
            // Another build started in the same moment and took its log from under it, before either had
            // begun. Once past that it waits for the other one.
            if again < 5 && text.contains("Unhandled exception") && text.contains("BackupLogFile") {
                std::thread::sleep(Duration::from_millis(150 << again));
                continue;
            }
            return Ok((output.status, match (&place, &view) { (Some(place), Some(_)) => place.own_text(&text), _ => text }));
        }
        unreachable!("the last try returns")
    };
    let failed = |text: &str| -> Result<Map<String, Value>> {
        let mut told = Map::new();
        let log = project.root.join("Saved/Relay/build.log");
        if let Some(dir) = log.parent() { std::fs::create_dir_all(dir)?; }
        std::fs::write(&log, text)?;
        let said = crate::unreal_build::digest(text, &project.root, || crate::unreal_api::Code::read(&engine, &project.root));
        // Nothing that reads as an error: what it said last is all there is.
        if text.contains("Couldn't find target rules file") { told.insert("note".into(), json!(format!("there is no target {target}; this project has {}", targets.join(", ")))); }
        if said.errors.is_empty() { told.insert("tail".into(), json!(tail(text, 30))); }
        told.insert("success".into(), json!(false));
        told.insert("errors".into(), json!(said.errors));
        if !said.hints.is_empty() { told.insert("missing".into(), json!(said.hints)); }
        if said.more > 0 { told.insert("more".into(), json!(format!("{} further error lines, most of them the same mistakes seen from other files", said.more))); }
        told.insert("log".into(), json!(log));
        Ok(told)
    };
    let started = std::time::Instant::now();
    let since = |mark: std::time::Instant| (mark.elapsed().as_secs_f64() * 10.0).round() / 10.0;
    let mut timing = Map::new();
    let mut quit = Value::Null;
    let running = if restart { crate::unreal_process::editors_for(&project.uproject) } else { Vec::new() };
    // One that had no window comes back without one.
    let offscreen = running.iter().any(|editor| editor.cmdline.iter().any(|arg| arg.eq_ignore_ascii_case("-RenderOffscreen")));
    let mut done = None;
    if !running.is_empty() {
        // Everything is built while the editor still runs: a mistake does not cost the editor, and it
        // is gone only for its own restart. The libraries it runs stay its own, however they are written.
        crate::unreal_compile::set_apart(&project.root, &platform);
        let (status, text) = compile(&["-NoHotReloadFromIDE".to_string()])?;
        timing.insert("build".into(), json!(since(started)));
        if !status.success() {
            let mut told = failed(&text)?;
            told.insert("note".into(), json!("the editor was left running"));
            return Ok(Value::Object(told));
        }
        // An engine that made a hot-reload module all the same is asked again once the editor is gone.
        if crate::unreal_process::module_manifest(&project.root, &platform)["hot_reload_modules"] == json!([]) { done = Some((status, text)); }
        let mark = std::time::Instant::now();
        quit = quit_editor_locked(project, args["save"].as_bool().unwrap_or(true), args["force"] == true)?;
        timing.insert("quit".into(), json!(since(mark)));
    }
    let pre = crate::unreal_process::prebuild(&project.uproject, true);
    // Only its own target's modules are the editor's: a game or server is built beside it.
    if files.is_empty() && target.ends_with("Editor") && pre["editor_running"].as_array().is_some_and(|a| !a.is_empty()) {
        bail!(
            "the editor is running this project (pid {}). Building now makes a hot-reload module the editor may never load. Use restart_editor=true (quits the editor, builds, relaunches), or quit it with ue_editor quit first. There is no Live Coding on Linux.",
            pre["editor_running"]
        );
    }
    let mark = std::time::Instant::now();
    let mut whole = files.is_empty();
    let (worked, text) = match done {
        Some((_, text)) => (true, text),
        None => {
            let asked: Vec<(PathBuf, PathBuf)> = files.iter().map(|f| (f.clone(), seen(f))).collect();
            let (root, root_seen) = match (&place, &view) { (Some(place), Some(_)) => (place.kept(), seen(&project.root)), _ => (project.root.clone(), project.root.clone()) };
            let direct = built_at(project).filter(|_| !files.is_empty()).and_then(|(_, built)| crate::unreal_compile::compile(&crate::unreal_compile::Ask {
                engine: &engine, root: &project.root, build: &root.join("Intermediate/Build"), build_seen: &root_seen.join("Intermediate/Build"),
                view: view.as_ref(), configuration: &configuration, files: &asked, built, timeout: secs(args, "timeout_s", 3600),
            }));
            match direct {
                Some((worked, text)) => (worked, match (&place, &view) { (Some(place), Some(_)) => place.own_text(&text), _ => text }),
                // A whole build beside the editor: see `unreal_compile`. Elsewhere an open editor stops one.
                None => {
                    whole = files.is_empty() || cfg!(target_os = "linux");
                    let how = if files.is_empty() { Vec::new() } else if whole {
                        crate::unreal_compile::set_apart(&project.root, &platform);
                        vec!["-NoHotReloadFromIDE".to_string()]
                    } else { asked.iter().map(|(_, seen)| format!("-SingleFile={}", seen.display())).collect() };
                    let (status, text) = compile(&how)?;
                    (status.success(), text)
                }
            }
        }
    };
    if restart && !timing.contains_key("build") { timing.insert("build".into(), json!(since(mark))); }
    let mut told = if worked { Map::new() } else { failed(&text)? };
    if !worked && whole && !files.is_empty() && !files.iter().filter_map(|f| f.file_name()).any(|name| told["errors"].to_string().contains(&*name.to_string_lossy())) {
        told.insert("note".into(), json!("the whole project was built for this, and none of these errors is in the files you named"));
    }
    let manifest = crate::unreal_process::module_manifest(&project.root, &platform);
    let mut warnings: Vec<String> = Vec::new();
    if let Some(killed) = pre["killed_crash_reporters"].as_array().filter(|a| !a.is_empty()) {
        warnings.push(format!("stopped leftover crash reporter(s) {killed:?} that made the build tool think an editor was running"));
    }
    if let Some(others) = pre["other_crash_reporters"].as_array().filter(|a| !a.is_empty()) {
        warnings.push(format!("left crash reporter(s) {others:?} running: their command lines name no path in this project, so they may be another project's open crash dialog. If this build still made a numbered hot-reload module, close them and build again."));
    }
    if let Some(numbered) = manifest["hot_reload_modules"].as_array().filter(|a| !a.is_empty()) {
        warnings.push(format!(
            "UnrealEditor.modules points at numbered hot-reload modules {numbered:?}: the editor may run old code. Quit the editor, delete the numbered files from Binaries/{platform}, and build again."
        ));
    }
    // A failed relaunch is reported beside the build's result, not instead of it (RA-290).
    let mark = std::time::Instant::now();
    let (relaunched, relaunch_error) = if restart && worked {
        match launch_editor(project, &json!({"offscreen": offscreen})) {
            Ok(value) => (Some(value), None),
            Err(error) => (None, Some(format!("{error:#}"))),
        }
    } else {
        (None, None)
    };
    if worked && whole {
        std::fs::create_dir_all(project.root.join("Saved/Relay")).and_then(|_| std::fs::write(build_stamp(project), "")).ok();
    }
    told.insert("success".into(), json!(worked));
    told.insert("seconds".into(), json!(since(started)));
    // What a build that worked did, in a word: "[n/of] Compile …" lines.
    let compiled = text.lines().filter(|line| line.starts_with('[') && line.contains("] Compile ")).count();
    if worked && whole { told.insert("compiled".into(), json!(compiled)); }
    if restart && worked {
        timing.insert("start".into(), json!(since(mark)));
        // Kept, so that a slower loop is seen: one line a turn.
        let line = json!({"at": now_secs(), "compiled": compiled, "seconds": since(started), "timing": timing});
        let _ = std::fs::OpenOptions::new().create(true).append(true).open(project.root.join("Saved/Relay/loop.jsonl")).and_then(|mut file| writeln!(file, "{line}"));
        told.insert("timing".into(), json!(timing));
    }
    let quit_notes = json!(quit["notes"].as_array().filter(|notes| !notes.is_empty()));
    let editor = relaunched.map(|mut editor| {
        if let Some(fields) = editor.as_object_mut() { for known in ["reachable", "engine", "seconds"] { fields.remove(known); } }
        editor
    });
    for (key, value) in [("seeded", json!(seeded.map(|seeded| seeded.to_string()))), ("warnings", json!(warnings)), ("quit_notes", quit_notes), ("editor", json!(editor)), ("editor_error", json!(relaunch_error))] {
        if !value.is_null() && value != json!([]) { told.insert(key.into(), value); }
    }
    if !files.is_empty() && worked { told.insert("note".into(), json!(if whole { "built: the editor runs the old code until restart_editor" } else { "compiled, not linked: the editor runs the old code until restart_editor" })); }
    Ok(Value::Object(told))
}

fn tail(text: &str, lines: usize) -> String {
    let all: Vec<&str> = text.lines().collect();
    let mut out = all[all.len().saturating_sub(lines)..].join("\n");
    if out.len() > MAX_OUTPUT {
        let mut cut = out.len() - MAX_OUTPUT;
        while !out.is_char_boundary(cut) {
            cut += 1;
        }
        out = out[cut..].to_string();
    }
    out
}

fn log(project: &Project, args: &Value) -> Result<Value> {
    let path = match args["file"].as_str().filter(|f| !f.is_empty()) {
        Some(file) => {
            anyhow::ensure!(!file.contains("..") && !file.starts_with('/'), "file must be a name under Saved/Logs");
            project.root.join("Saved/Logs").join(file)
        }
        None => project.log_path(),
    };
    let bytes = std::fs::read(&path).with_context(|| format!("reading {} — has the editor or game run yet?", path.display()))?;
    let text = String::from_utf8_lossy(&bytes);
    let asked = args["filter"].as_str().filter(|f| !f.is_empty());
    // Unasked, what matters: what went wrong, then where the log stands now.
    let filter = regex::Regex::new(asked.unwrap_or(if args["lines"].is_null() { r": (?:Error|Fatal|Warning):|Assertion failed|Ensure condition failed|Accessed None" } else { "" })).with_context(|| format!("bad filter regex {asked:?}"))?;
    let text: Vec<&str> = text.lines().filter(|line| !line.contains("LogPython: RELAY_JSON:")).collect();
    let matching: Vec<&str> = text.iter().copied().filter(|line| filter.is_match(line)).collect();
    let folded = fold_lines(&matching);
    let lines = args["lines"].as_u64().unwrap_or(120).clamp(1, 5000) as usize;
    let mut answer = json!({"file": path, "matching_lines": matching.len()});
    if folded.len() > lines { answer["left_out"] = json!(format!("the first {} of {} different lines; raise lines or narrow filter", folded.len() - lines, folded.len())); }
    answer["lines"] = json!(tail(&folded[folded.len().saturating_sub(lines)..].join("\n"), lines));
    if asked.is_none() && args["lines"].is_null() {
        answer["last_lines"] = json!(fold_lines(&text[text.len().saturating_sub(15)..]).join("\n"));
    }
    Ok(answer)
}

/// Log lines without their time stamps, each different one once with how often it came. Lines that
/// differ only in their numbers are the same one.
fn fold_lines(lines: &[&str]) -> Vec<String> {
    let stamp = regex::Regex::new(r"^\[[\d.:-]+\]\[\s*\d+\]").unwrap();
    let number = regex::Regex::new(r"\d+").unwrap();
    let mut at: std::collections::HashMap<String, usize> = std::collections::HashMap::new();
    let mut out: Vec<(String, usize)> = Vec::new();
    for line in lines {
        let said = stamp.replace(line, "").trim_end().to_string();
        match at.entry(number.replace_all(&said, "0").into_owned()) {
            std::collections::hash_map::Entry::Occupied(seen) => out[*seen.get()].1 += 1,
            std::collections::hash_map::Entry::Vacant(new) => { new.insert(out.len()); out.push((said, 1)); }
        }
    }
    out.into_iter().map(|(line, n)| if n > 1 { format!("{line}  (×{n})") } else { line }).collect()
}

// ---------------------------------------------------------------- the running editor

/// Where this checkout's editor answers: `UE_REMOTE_CONTROL_URL`, the port `launch_editor` gave the
/// editor that is running, or Unreal's own port for an editor somebody opened by hand.
fn remote_base() -> String {
    if let Some(url) = remote_override() {
        return url;
    }
    Project::find().ok().and_then(|project| launched_port(&project)).map(|port| format!("http://127.0.0.1:{port}")).unwrap_or_else(|| DEFAULT_REMOTE.to_string())
}

fn remote_override() -> Option<String> {
    std::env::var("UE_REMOTE_CONTROL_URL").ok().filter(|v| !v.trim().is_empty())
}

fn editor_record(project: &Project) -> PathBuf {
    project.root.join("Saved/Relay/editor.json")
}

fn launched_port(project: &Project) -> Option<u16> {
    let record: Value = serde_json::from_str(&std::fs::read_to_string(editor_record(project)).ok()?).ok()?;
    let pid = record["pid"].as_u64()? as u32;
    crate::unreal_process::is_editor_pid(pid).then(|| record["port"].as_u64()).flatten().map(|port| port as u16)
}

/// A port of this checkout's own, so every checkout can have its editor open at once: told from the
/// project's path, so two launches at the same moment do not pick the same one, then the first free.
fn own_port(project: &Project) -> Result<u16> {
    let path = project.uproject.canonicalize().unwrap_or_else(|_| project.uproject.clone());
    let spread = path.to_string_lossy().bytes().fold(0x811c_9dc5_u32, |h, b| (h ^ u32::from(b)).wrapping_mul(0x0100_0193));
    let first = 30100 + (spread % 100) as u16 * 8;
    (first..first + 8).find(|port| crate::unreal_process::port_free(*port))
        .ok_or_else(|| anyhow!("no free port in {first}..{} for the editor's Remote Control server", first + 8))
}

fn editor_status() -> Result<Value> {
    match remote("GET", "/remote/info", None, Duration::from_secs(3)) {
        Ok(_) => {
            // Which project is open matters as much as whether the editor answers.
            let open = editor_project().ok();
            let ours = Project::find().ok().map(|p| p.uproject);
            let matches = match (&open, &ours) {
                (Some(open), Some(ours)) => Some(same_file(open, ours)),
                _ => None,
            };
            let lock = Project::find().map(|p| read_lock(&p)).unwrap_or(Value::Null);
            Ok(json!({"reachable": true, "url": remote_base(), "editor_project": open, "this_checkout": ours,
                "same_project": matches, "editor_lock": lock}))
        }
        Err(error) => {
            // Unreachable has three different causes with three different fixes.
            let project = Project::find().ok();
            let editors: Vec<u32> = project.as_ref().map(|p| crate::unreal_process::editors_for(&p.uproject).iter().map(|e| e.pid).collect()).unwrap_or_default();
            let port = crate::unreal_process::port_of(&remote_base());
            let port_free = crate::unreal_process::port_free(port);
            // The log on disk is the running editor's own; with no editor running it is an
            // old session's, whose bind failures say nothing about now.
            let candidates: Vec<String> = match &project {
                Some(p) if !editors.is_empty() => log_since(p, 0, Some(BIND_PREFILTER)),
                _ => Vec::new(),
            };
            let bind = crate::unreal_process::bind_failures(&candidates);
            let lost = project.as_ref().filter(|_| editors.is_empty()).and_then(editor_lost);
            let advice = if let Some(lost) = lost {
                lost
            } else if !bind.is_empty() {
                format!("The editor is running but its web server could not bind port {port} (a previous editor still held it). In the editor console run `WebControl.StopServer` and then `WebControl.StartServer` (StartServer alone does nothing), or ask the human to save and restart the editor. ue_editor quit cannot save through a server it cannot reach, so it refuses rather than terminate the editor.")
            } else if !editors.is_empty() && port_free {
                "An editor is running, but without the web server these tools talk to. Start editors with ue_editor launch, which turns it on. In one a person opened, `WebControl.StartServer` in its console starts it; ue_editor check with fix=true keeps it on.".to_string()
            } else if editors.is_empty() && !port_free {
                format!("No editor is running for this project but port {port} is still held (a closed editor releases it after a while, or another program uses it). ue_editor launch waits for it to free up.")
            } else if editors.is_empty() {
                "No editor is running for this project: start it with ue_editor launch.".to_string()
            } else {
                "Run ue_editor check for the full picture.".to_string()
            };
            Ok(json!({
                "reachable": false,
                "url": remote_base(),
                "error": format!("{error:#}"),
                "editor_processes": editors,
                "port_free": port_free,
                "bind_failures": bind,
                "advice": advice,
            }))
        }
    }
}

/// Run editor Python through `ExecutePythonCommandEx`, which returns the command's log output
/// alongside its result instead of only a success flag.
fn python(code: &str, timeout: Duration) -> Result<Value> {
    python_tx(code, timeout, true)
}

/// `transaction: false` for calls around play sessions: starting Play In Editor inside a
/// Remote Control transaction logs "Cancelling Open Transaction" on every start.
fn python_tx(code: &str, timeout: Duration, transaction: bool) -> Result<Value> {
    python_run(code, timeout, transaction).map(|(result, _)| result)
}

/// Sends on what was printed and has no line break yet. The editor's `sys.stdout` keeps the start of a
/// line until its end comes (unreal_core.py), past the call that printed it: that call's answer lacked
/// it, and it stood before the first line of the next one, whose `RELAY_JSON:` was then not found.
/// `pass` first, so that no unfinished line of a script goes on into it.
const PY_SEND: &str = "pass; [stream.flush() for stream in (__import__('sys').stdout, __import__('sys').stderr) if not getattr(stream, 'closed', True)]";

/// Runs an agent's code and returns the value of its last line too, when that is an expression:
/// run as a file, as code of several lines has to be, the engine answers "None" whatever it is.
fn python_answer(code: &str, timeout: Duration) -> Result<Value> {
    // Of this call alone: what a script prints, or its value holds, may name any other mark.
    let mark = format!("RELAY_ANSWER_{}:", &uuid::Uuid::new_v4().simple().to_string()[..12]);
    let asked = last_expression(code).and_then(|(from, to)| with_answer(code, from, to, &mark));
    let Some(asked) = asked else {
        let mut result = python(code, timeout)?;
        result.as_object_mut().map(|o| o.remove("result"));
        return Ok(result);
    };
    let (mut result, output) = python_run(&asked, timeout, true).map_err(|error| {
        let said = format!("{error:#}").replace(&format!("print({mark:?} + repr(("), "").replace(")))", "");
        anyhow!(said)
    })?;
    if let Some(at) = output.find(&mark) {
        result["output"] = json!(tail(output[..at].trim_end(), 2000));
        result["result"] = capped(json!(output[at + mark.len()..].trim_end()));
    }
    Ok(result)
}

/// `code` with its last expression, at these bytes, printed after `mark`. No line moves.
fn with_answer(code: &str, from: usize, to: usize, mark: &str) -> Option<String> {
    Some(format!("{}print({mark:?} + repr(({}))){}", code.get(..from)?, code.get(from..to)?, code.get(to..)?))
}

/// Where the last statement of `code` stands, in bytes, when it is an expression worth telling:
/// not a `print`, which tells itself. Asked of the editor's Python, the one that will run it.
fn last_expression(code: &str) -> Option<(usize, usize)> {
    let response = python_call(&as_code(&ask_last_expression(code)), Duration::from_secs(10), false).ok()?;
    expression_bytes(code, &python_output(&response))
}

fn ask_last_expression(code: &str) -> String {
    format!("{PY_SEND}\nimport ast, json\ns = json.loads({})\nb = ast.parse(s).body\nv = b[-1].value if b and isinstance(b[-1], ast.Expr) else None\n\
        if v is not None and not (isinstance(v, ast.Call) and getattr(v.func, 'id', '') == 'print'):\n    \
        print('RELAY_JSON:' + json.dumps([v.lineno, v.col_offset, v.end_lineno, v.end_col_offset]))\n", json!(json!(code).to_string()))
}

/// Python's answer, lines and columns, as bytes of `code`.
fn expression_bytes(code: &str, output: &str) -> Option<(usize, usize)> {
    let at: [usize; 4] = serde_json::from_str(relay_json(output)?).ok()?;
    let line = |n: usize| Some(code.split_inclusive('\n').take(n.checked_sub(1)?).map(str::len).sum::<usize>());
    Some((line(at[0])? + at[1], line(at[2])? + at[3]))
}

/// The engine runs a text as a file when the first `.py` in it ends a word, wherever that is: in a
/// comment, or in a path the code writes to (PythonScriptPlugin.cpp, ExecPythonCommandEx). A first
/// one that goes on keeps it code, at the cost of one line in a traceback's count.
fn as_code(code: &str) -> std::borrow::Cow<'_, str> {
    let lower = code.to_ascii_lowercase();
    let file = lower.find(".py").is_some_and(|at| lower[at + 3..].chars().next().is_none_or(char::is_whitespace)) || lower.starts_with('"');
    if file { format!("'.py_'\n{code}").into() } else { code.into() }
}

/// The engine's own reply to `code`.
fn python_call(code: &str, timeout: Duration, transaction: bool) -> Result<Value> {
    let body = json!({
        "objectPath": PYTHON_LIBRARY,
        "functionName": "ExecutePythonCommandEx",
        "parameters": {"PythonCommand": code, "ExecutionMode": "ExecuteFile", "FileExecutionScope": "Private"},
        "generateTransaction": transaction,
    });
    remote("PUT", "/remote/object/call", Some(&body), timeout)
}

/// The result `python_tx` returns, with its output cut to a readable tail, and the whole output
/// beside it: a tool's `RELAY_JSON:` line is often longer than that tail.
fn python_run(code: &str, timeout: Duration, transaction: bool) -> Result<(Value, String)> {
    let code = as_code(code);
    let sent = std::time::Instant::now();
    let response = python_call(&format!("{code}\n{PY_SEND}"), timeout, transaction).map_err(|error| why_silent(error, sent.elapsed(), timeout))?;
    let mut output = python_output(&response);
    let ok = response["ReturnValue"].as_bool().unwrap_or(false);
    if !ok {
        // It ended before its last line: the start of a line it had printed is still kept.
        let rest = python_call(PY_SEND, Duration::from_secs(10), false).map(|response| python_output(&response)).unwrap_or_default();
        if !rest.is_empty() { output = if output.is_empty() { rest } else { format!("{output}\n{rest}") }; }
    }
    let result = json!({
        "ok": ok,
        "output": tail(&output, 2000),
        "result": capped(response["CommandResult"].clone()),
    });
    if !ok {
        let said = response["CommandResult"].as_str().unwrap_or("").to_string();
        let mut error = python_error(&said, &code);
        if let Some(near) = near_names(&said) { error.push_str(&near); }
        if !output.trim().is_empty() { error.push_str(&format!("\nprinted before that:\n{}", tail(&output, 60))); }
        bail!("Python failed: {error}");
    }
    Ok((result, output))
}

/// Why a call the editor took got no answer: it is still at it, or it crashed under it. Anything
/// else stays what it was.
fn why_silent(error: anyhow::Error, waited: Duration, timeout: Duration) -> anyhow::Error {
    let late = error.chain().filter_map(|e| e.downcast_ref::<std::io::Error>()).any(|e| matches!(e.kind(), std::io::ErrorKind::WouldBlock | std::io::ErrorKind::TimedOut));
    if late && waited + Duration::from_secs(1) >= timeout {
        return anyhow!("the editor has not answered within {} s. It goes on with what it was given, and everything after waits for it, so do not send it again: ask ue_editor status until it answers, then look at what was done. For work this long give a larger timeout_s.", timeout.as_secs());
    }
    let Ok(project) = Project::find() else { return error };
    match editor_lost(&project) {
        Some(how) => anyhow!("{how}"),
        None => error,
    }
}

/// How the editor `launch_editor` started ended, when it is gone without having been asked to quit.
fn editor_lost(project: &Project) -> Option<String> {
    let record = editor_record(project);
    let (started, pid) = (std::fs::metadata(&record).ok()?.modified().ok()?, serde_json::from_str::<Value>(&std::fs::read_to_string(&record).ok()?).ok()?["pid"].as_u64()? as u32);
    // It writes its report, then goes: a moment after the connection did.
    for _ in 0..40 {
        if !crate::unreal_process::still_editor_for(pid, &project.uproject) { break; }
        if remote("GET", "/remote/info", None, Duration::from_secs(1)).is_ok() { return None; }
        std::thread::sleep(Duration::from_millis(250));
    }
    if crate::unreal_process::still_editor_for(pid, &project.uproject) { return None; }
    let again = "What was not saved is lost. ue_editor launch starts it again; if this call caused it, change the call first.";
    Some(match crash_since(project, started) {
        Some(crash) => format!("the editor crashed: {crash}\n{again} ue_log with crash=0 has the call stack."),
        None => format!("the editor has ended, without a crash report (killed, or out of memory). {again} ue_log has its last lines."),
    })
}

/// What the newest crash report since then says, and where it is in the project's own code.
fn crash_since(project: &Project, started: std::time::SystemTime) -> Option<String> {
    let crash = read_crash(project, crashes(project, Some(started)).into_iter().next()?);
    let yours = crash["in_your_code"].as_array().map(|f| format!("\nin your code: {}", f.iter().take(4).filter_map(Value::as_str).collect::<Vec<_>>().join("\n  "))).unwrap_or_default();
    let error = crash["error"].as_str().unwrap_or("no reason in its report");
    // Both of the engine's ways to say it, for the card and for the machine.
    let full = error.contains("Out Of Memory") || error.contains("OUT_OF_DEVICE_MEMORY") || error.contains("Ran out of memory");
    Some(format!("{error}{yours}{}", if full { "\nThe memory of the graphics card or the machine was full: not the project's fault. See what else runs (machine.turns), quit an editor nobody needs, then try again" } else { "" }))
}

/// The exception first, then each line of the sent code the traceback names, quoted: the engine
/// numbers the lines and does not show them.
fn python_error(traceback: &str, code: &str) -> String {
    // A syntax error comes first, with its line of code and a caret below it.
    let syntax = regex::Regex::new(r"^\s*(\w*(?:Syntax|Indentation|Tab)Error: .*?)(?: \(<string>, line (\d+)\))?\s*$").unwrap();
    if let Some(c) = traceback.lines().find(|l| !l.trim().is_empty()).and_then(|l| syntax.captures(l)) {
        let line = c.get(2).and_then(|n| n.as_str().parse::<usize>().ok());
        return match line.and_then(|n| Some((n, code.lines().nth(n.checked_sub(1)?)?))) {
            Some((n, text)) => format!("{}\n  line {n}: {}\nnothing of it ran", &c[1], text.trim()),
            None => format!("{}\nnothing of it ran", &c[1]),
        };
    }
    let what = traceback.lines().rev().find(|l| !l.trim().is_empty()).unwrap_or("no reason given").trim();
    let frame = regex::Regex::new(r#"File "<string>", line (\d+)(?:, in (.+))?"#).unwrap();
    let lines: Vec<&str> = code.lines().collect();
    let mut out = what.to_string();
    for c in frame.captures_iter(traceback) {
        let quoted = c[1].parse::<usize>().ok().and_then(|n| lines.get(n.wrapping_sub(1))).map_or("", |l| l.trim());
        let place = c.get(2).map_or("", |m| m.as_str().trim());
        out.push_str(&format!("\n  line {}{}: {quoted}", &c[1], if place.is_empty() || place == "<module>" { String::new() } else { format!(" in {place}") }));
    }
    out
}

/// The names nearest to one `unreal` does not have: the spelling differs between engine versions
/// and from the C++, and guessing again costs a round trip each time.
fn near_names(traceback: &str) -> Option<String> {
    let last = traceback.lines().rev().find(|l| !l.trim().is_empty())?;
    let missing = regex::Regex::new(r"(?:module '(unreal)'|type object '(\w+)'|'(\w+)' object) has no attribute '(\w+)'|Failed to find property '(?P<p>\w+)'.* on '(?P<o>\w+)'").unwrap();
    let c = missing.captures(last)?;
    let owner = c.get(1).or(c.get(2)).or(c.get(3)).or(c.name("o"))?.as_str();
    let name = c.get(4).or(c.name("p"))?.as_str();
    let ask = format!(
        "{PY_SEND}\nimport unreal, difflib, json\no = unreal if {owner:?} == 'unreal' else getattr(unreal, {owner:?}, None)\nnames = [n for n in dir(o) if not n.startswith('_')] if o else []\nlow = {name:?}.lower()\nnear = difflib.get_close_matches({name:?}, names, 6, 0.6) + [n for n in names if low in n.lower() or (len(n) > 5 and n.lower() in low)][:6]\nprint('RELAY_JSON:' + json.dumps(list(dict.fromkeys(near))[:8]))\n");
    let response = python_call(&ask, Duration::from_secs(10), false).ok()?;
    let near: Vec<String> = serde_json::from_str(relay_json(&python_output(&response))?).ok()?;
    Some(if near.is_empty() { format!("\n{owner} has nothing of a similar name") } else { format!("\nnear names on {owner}: {}", near.join(", ")) })
}

/// Everything an `ExecutePythonCommandEx` reply printed, in order and uncut.
fn python_output(response: &Value) -> String {
    let lines: Vec<String> = response["LogOutput"]
        .as_array()
        .map(|entries| entries.iter().map(|e| {
            let kind = e["Type"].as_str().unwrap_or("Info");
            let text = e["Output"].as_str().unwrap_or("").trim_end();
            if kind == "Info" { text.to_string() } else { format!("[{kind}] {text}") }
        }).collect())
        .unwrap_or_default();
    lines.join("\n")
}

/// The JSON of the last `RELAY_JSON:` line in a script's output. Searched line by line, since
/// one log entry can hold several lines.
fn relay_json(output: &str) -> Option<&str> {
    output.lines().rev().find_map(|line| line.trim().strip_prefix("RELAY_JSON:"))
}

/// Run a script that prints one line `RELAY_JSON:<json>` and return that JSON.
fn python_json(code: &str, timeout: Duration) -> Result<Value> {
    python_json_tx(code, timeout, true)
}

/// What a script of this bridge says it cannot do, in its own words.
#[derive(Debug)]
struct Refused(String);

impl std::fmt::Display for Refused {
    fn fmt(&self, f: &mut std::fmt::Formatter<'_>) -> std::fmt::Result {
        f.write_str(&self.0)
    }
}

impl std::error::Error for Refused {}

fn python_json_tx(code: &str, timeout: Duration, transaction: bool) -> Result<Value> {
    // Found in the whole output: cutting it first lost every result over the tail's size.
    // What a script of ours raises says all there is; its own lines mean nothing to the reader.
    let (result, output) = python_run(code, timeout, transaction).map_err(|error| {
        let said = error.to_string();
        match said.strip_prefix("Python failed: RuntimeError: ") {
            Some(why) => anyhow!(Refused(why.split("\n  line ").next().unwrap_or(why).to_string())),
            None => error,
        }
    })?;
    let line = relay_json(&output)
        .ok_or_else(|| anyhow!("the editor script printed no result:\n{}", result["output"].as_str().unwrap_or("")))?;
    Ok(serde_json::from_str(line)?)
}

/// One HTTP/1.1 request to the Remote Control server. It is plain HTTP on localhost, so a
/// small client is all this needs; the reply is JSON.
fn remote(method: &str, path: &str, body: Option<&Value>, timeout: Duration) -> Result<Value> {
    #[cfg(test)]
    if let Some(url) = tests::STAND_IN.with_borrow(Clone::clone) { return remote_at(&url, method, path, body, timeout); }
    remote_at(&remote_base(), method, path, body, timeout)
}

fn remote_at(base: &str, method: &str, path: &str, body: Option<&Value>, timeout: Duration) -> Result<Value> {
    let (host, name, port) = crate::unreal_process::remote_addr(base)
        .ok_or_else(|| anyhow!("UE_REMOTE_CONTROL_URL must be an http:// URL, got {base}"))?;
    let sockets: Vec<_> = (name.as_str(), port).to_socket_addrs().with_context(|| format!("resolving {host}"))?.collect();
    anyhow::ensure!(!sockets.is_empty(), "{host} resolves to nothing");
    // Every address in turn: `localhost` resolves to ::1 first while the editor listens on
    // 127.0.0.1 (RA-291).
    let mut connected = Err(std::io::Error::other("no address tried"));
    for socket in &sockets {
        connected = TcpStream::connect_timeout(socket, Duration::from_secs(3));
        if connected.is_ok() {
            break;
        }
    }
    let mut stream = connected
        .with_context(|| format!("no Unreal editor answers at {base}; ue_editor launch starts one, ue_editor status says what is wrong with one that runs"))?;
    stream.set_read_timeout(Some(timeout))?;
    stream.set_write_timeout(Some(Duration::from_secs(10)))?;
    let payload = body.map(serde_json::to_vec).transpose()?.unwrap_or_default();
    let mut request = format!(
        "{method} {path} HTTP/1.1\r\nHost: {host}\r\nAccept: application/json\r\nConnection: close\r\nContent-Length: {}\r\n",
        payload.len()
    );
    if body.is_some() {
        request.push_str("Content-Type: application/json\r\n");
    }
    if let Ok(passphrase) = std::env::var("UE_REMOTE_CONTROL_PASSPHRASE") {
        request.push_str(&format!("Passphrase: {passphrase}\r\n"));
    }
    request.push_str("\r\n");
    stream.write_all(request.as_bytes())?;
    stream.write_all(&payload)?;
    let mut raw = Vec::new();
    (&mut stream).take(MAX_REPLY + 1).read_to_end(&mut raw).context("reading the editor's reply (a long editor operation may need a larger timeout)")?;
    anyhow::ensure!(
        raw.len() as u64 <= MAX_REPLY,
        "the editor's reply is larger than {} MB and was not read; print less (a summary, or the first rows), or write the data to a file in the project and read that",
        MAX_REPLY / (1024 * 1024)
    );
    let (status, body) = parse_response(&raw)?;
    let text = String::from_utf8_lossy(&body).into_owned();
    let value: Value = if text.trim().is_empty() { json!({}) } else { serde_json::from_str(&text).unwrap_or(json!({"body": text})) };
    if !(200..300).contains(&status) {
        let refused = text.contains("remotely") || text.contains("Remote Python");
        let hint = if refused { format!(". {NO_PYTHON}: run ue_editor check with fix=true, show the person what it changed, and start the editor again") } else { String::new() };
        bail!("Remote Control answered HTTP {status}: {}{hint}", serde_json::to_string(&value)?);
    }
    Ok(value)
}

/// A Remote Control value passed straight back to the agent, cut to its first `MAX_OUTPUT`
/// bytes of JSON when longer: a large array or map property would fill its context (RA-292).
fn capped(value: Value) -> Value {
    let text = value.to_string();
    if text.len() <= MAX_OUTPUT {
        return value;
    }
    let mut cut = MAX_OUTPUT;
    while !text.is_char_boundary(cut) {
        cut -= 1;
    }
    json!({"truncated": true, "bytes": text.len(), "json_head": &text[..cut],
        "note": "the editor's reply was too long to return whole; read a narrower property, or use ue_python to print what you need"})
}

fn parse_response(raw: &[u8]) -> Result<(u16, Vec<u8>)> {
    let split = raw.windows(4).position(|w| w == b"\r\n\r\n").ok_or_else(|| anyhow!("malformed HTTP reply"))?;
    let head = String::from_utf8_lossy(&raw[..split]);
    let mut body = raw[split + 4..].to_vec();
    let status = head
        .lines()
        .next()
        .and_then(|line| line.split_whitespace().nth(1))
        .and_then(|code| code.parse().ok())
        .ok_or_else(|| anyhow!("malformed HTTP status line"))?;
    let chunked = head.lines().any(|line| {
        let lower = line.to_ascii_lowercase();
        lower.starts_with("transfer-encoding:") && lower.contains("chunked")
    });
    if chunked {
        body = dechunk(&body)?;
    }
    Ok((status, body))
}

fn dechunk(mut raw: &[u8]) -> Result<Vec<u8>> {
    let mut out = Vec::new();
    loop {
        let end = raw.windows(2).position(|w| w == b"\r\n").ok_or_else(|| anyhow!("malformed chunk"))?;
        let size_text = String::from_utf8_lossy(&raw[..end]);
        let size = usize::from_str_radix(size_text.split(';').next().unwrap_or("").trim(), 16)?;
        raw = &raw[end + 2..];
        if size == 0 {
            return Ok(out);
        }
        anyhow::ensure!(raw.len() >= size, "truncated chunk");
        out.extend_from_slice(&raw[..size]);
        raw = raw.get(size + 2..).unwrap_or(&[]);
    }
}

#[cfg(test)]
mod tests {
    use super::*;
    use std::net::TcpListener;
    use std::os::unix::process::ExitStatusExt;
    use std::process::Stdio;

    fn project(dir: &Path, name: &str, descriptor: Value) {
        std::fs::write(dir.join(format!("{name}.uproject")), serde_json::to_string_pretty(&descriptor).unwrap()).unwrap();
    }

    #[test]
    fn every_tool_in_the_manifest_is_served_and_nothing_else() {
        let manifest: Value = serde_json::from_str(include_str!("../../../plugins/unreal-engine/plugin.json")).unwrap();
        let declared: Vec<&str> = manifest["mcp_servers"][0]["tools"].as_array().unwrap().iter().map(|t| t.as_str().unwrap()).collect();
        let served: Vec<Value> = tools();
        let served: Vec<&str> = served.iter().map(|t| t["name"].as_str().unwrap()).collect();
        assert_eq!(declared, served);
    }

    /// Each thing a tool does is reached by its action, and by the name that did it before.
    /// Every Unreal chat reads these whole, so a sentence more in one is a sentence more in all.
    #[test]
    fn the_tools_a_chat_starts_with_stay_small() {
        let listed = handle(&json!({"jsonrpc": "2.0", "id": 1, "method": "tools/list"})).unwrap();
        let tools: Vec<&Value> = listed["result"]["tools"].as_array().unwrap().iter().filter(|tool| tool["_meta"]["anthropic/alwaysLoad"] == true).collect();
        assert_eq!(tools.iter().filter_map(|tool| tool["name"].as_str()).collect::<Vec<_>>(), AT_HAND);
        let bytes: usize = tools.iter().map(|tool| tool.to_string().len()).sum();
        assert!(bytes < 5_300, "{bytes} bytes");
    }

    #[test]
    fn merged_tools_answer_to_their_old_names_too() {
        let is = |name: &str, args: Value| does(name, &args).map(str::to_string).map_err(|e| e.to_string());
        for (tool, args, old) in [
            ("ue_editor", json!({}), "ue_editor_status"), ("ue_editor", json!({"action": "launch"}), "ue_editor_launch"), ("ue_editor", json!({"action": "quit"}), "ue_editor_quit"),
            ("ue_editor", json!({"action": "release"}), "ue_editor_lock"), ("ue_editor", json!({"action": "check"}), "ue_setup_check"),
            ("ue_assets", json!({"action": "find"}), "ue_search_assets"), ("ue_assets", json!({"action": "refs"}), "ue_asset_refs"), ("ue_assets", json!({"action": "audit"}), "ue_asset_audit"),
            ("ue_assets", json!({"action": "blueprint"}), "ue_blueprint_info"), ("ue_assets", json!({"action": "export"}), "ue_data_table"), ("ue_assets", json!({"action": "import"}), "ue_data_table"),
            ("ue_anim", json!({"mesh": "/Game/A"}), "ue_anim_inspect"), ("ue_anim", json!({"images": true}), "ue_anim_preview"),
            ("ue_python", json!({"console": "stat unit"}), "ue_console"), ("ue_log", json!({"crash": 0}), "ue_crash"),
        ] {
            let now = is(tool, args.clone()).unwrap();
            assert_eq!(now, is(old, args.clone()).unwrap(), "{tool} {args}");
            assert_ne!(now, tool, "{args}");
        }
        assert_eq!(is("ue_python", json!({"code": "1"})).unwrap(), "ue_python");
        assert_eq!(is("ue_log", json!({"filter": "x"})).unwrap(), "ue_log");
        assert!(is("ue_assets", json!({})).unwrap_err().contains("find, refs"));
        assert!(is("ue_editor", json!({"action": "restart"})).unwrap_err().contains("launch"));
    }

    #[test]
    fn initialize_and_list_speak_mcp() {
        let init = handle(&json!({"jsonrpc":"2.0","id":1,"method":"initialize","params":{"protocolVersion":"2025-06-18"}})).unwrap();
        assert_eq!(init["result"]["serverInfo"]["name"], "unreal");
        let listed = handle(&json!({"jsonrpc":"2.0","id":2,"method":"tools/list"})).unwrap();
        assert_eq!(listed["result"]["tools"].as_array().unwrap().len(), 16);
        assert!(handle(&json!({"jsonrpc":"2.0","method":"notifications/initialized"})).is_none());
        let unknown = handle(&json!({"jsonrpc":"2.0","id":3,"method":"tools/call","params":{"name":"nope"}})).unwrap();
        assert_eq!(unknown["error"]["code"], -32602);
    }

    /// A game repository linked into the project (`.relay/linked/<name>`) is found when the
    /// checkout itself holds none; one of its own always comes first.
    #[test]
    fn a_linked_game_repository_is_found() {
        let root = tempfile::tempdir().unwrap();
        let linked = root.path().join(".relay/linked/game");
        std::fs::create_dir_all(&linked).unwrap();
        project(&linked, "Linked", json!({}));
        assert_eq!(find_uproject(root.path()).unwrap(), linked.join("Linked.uproject"));
        project(root.path(), "Own", json!({}));
        assert_eq!(find_uproject(root.path()).unwrap(), root.path().join("Own.uproject"));
    }

    #[test]
    fn project_discovery_skips_generated_folders_and_reads_the_layout() {
        let root = tempfile::tempdir().unwrap();
        std::fs::create_dir_all(root.path().join("Intermediate/Stale")).unwrap();
        project(&root.path().join("Intermediate/Stale"), "Wrong", json!({}));
        let game = root.path().join("game");
        std::fs::create_dir_all(game.join("Source/Shooter")).unwrap();
        std::fs::create_dir_all(game.join("Content/Maps")).unwrap();
        std::fs::create_dir_all(game.join("Config")).unwrap();
        project(&game, "Shooter", json!({"FileVersion":3,"EngineAssociation":"5.4","Modules":[{"Name":"Shooter","Type":"Runtime"}]}));
        std::fs::write(game.join("Source/ShooterEditor.Target.cs"), "").unwrap();
        std::fs::write(game.join("Source/Shooter.Target.cs"), "").unwrap();
        std::fs::write(game.join("Source/Shooter/Shooter.Build.cs"), "").unwrap();
        std::fs::write(game.join("Content/Maps/Arena.umap"), "").unwrap();
        std::fs::write(game.join("Config/DefaultEngine.ini"), "").unwrap();
        assert_eq!(find_uproject(root.path()).unwrap(), game.join("Shooter.uproject"));

        let found = Project { uproject: game.join("Shooter.uproject"), root: game.clone(), name: "Shooter".into(), descriptor: json!({"EngineAssociation":"5.4"}) };
        let info = project_info(&found).unwrap();
        assert_eq!(info["targets"], json!(["Shooter", "ShooterEditor"]));
        assert_eq!(info["cpp_modules"], json!(["Shooter"]));
        assert_eq!(info["maps"], json!(["/Game/Maps/Arena"]));
        assert_eq!(info["config_files"], json!(["DefaultEngine"]));
        assert_eq!(info["blueprint_only"], false);
        assert_eq!(info["assets_missing"], json!(null));
        std::fs::write(game.join("Content/Maps/Arena.umap"), "version https://git-lfs.github.com/spec/v1\noid sha256:00\nsize 9\n").unwrap();
        assert!(project_info(&found).unwrap()["assets_missing"].as_str().unwrap().starts_with("1 assets here are only"));
    }

    #[test]
    fn setup_fix_adds_only_the_missing_bridge_plugins() {
        let root = tempfile::tempdir().unwrap();
        project(root.path(), "Game", json!({"FileVersion":3,"Plugins":[{"Name":"PythonScriptPlugin","Enabled":true},{"Name":"RemoteControl","Enabled":false}]}));
        let found = Project {
            uproject: root.path().join("Game.uproject"),
            root: root.path().to_path_buf(),
            name: "Game".into(),
            descriptor: serde_json::from_str(&std::fs::read_to_string(root.path().join("Game.uproject")).unwrap()).unwrap(),
        };
        // SAFETY: every test that sets this variable sets it to the same closed port, so the
        // live checks never reach a real editor whichever runs first.
        unsafe { std::env::set_var("UE_REMOTE_CONTROL_URL", CLOSED_REMOTE) };
        let report = setup_check(&found, true).unwrap();
        assert_eq!(report["added_to_uproject"], json!(["RemoteControl", "EditorScriptingUtilities"]));
        assert_eq!(report["editor_reachable"], false);
        let written: Value = serde_json::from_str(&std::fs::read_to_string(root.path().join("Game.uproject")).unwrap()).unwrap();
        let plugins = written["Plugins"].as_array().unwrap();
        assert_eq!(plugins.len(), 3);
        assert!(plugins.iter().all(|p| p["Enabled"] == true));
        assert_eq!(written["FileVersion"], 3, "other fields survive");
    }

    #[test]
    fn remote_calls_reach_a_remote_control_server_and_decode_chunked_replies() {
        let listener = TcpListener::bind("127.0.0.1:0").unwrap();
        let port = listener.local_addr().unwrap().port();
        let server = std::thread::spawn(move || {
            let (mut stream, _) = listener.accept().unwrap();
            let mut buffer = vec![0u8; 8192];
            let mut request = Vec::new();
            loop {
                let n = stream.read(&mut buffer).unwrap();
                request.extend_from_slice(&buffer[..n]);
                let text = String::from_utf8_lossy(&request);
                if let Some(split) = text.find("\r\n\r\n") {
                    let length: usize = text.lines().find_map(|l| l.strip_prefix("Content-Length: ")).unwrap().trim().parse().unwrap();
                    if request.len() >= split + 4 + length { break; }
                }
            }
            let body = r#"{"ReturnValue":true,"CommandResult":"None","LogOutput":[{"Type":"Info","Output":"RELAY_JSON:{\"count\":1}"}]}"#;
            let reply = format!("HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n{:x}\r\n{body}\r\n0\r\n\r\n", body.len());
            stream.write_all(reply.as_bytes()).unwrap();
            String::from_utf8(request).unwrap()
        });
        let url = format!("http://127.0.0.1:{port}");
        let body = json!({"objectPath": PYTHON_LIBRARY, "functionName": "ExecutePythonCommandEx", "parameters": {"PythonCommand": "print(1)"}});
        let result = remote_at(&url, "PUT", "/remote/object/call", Some(&body), Duration::from_secs(5)).unwrap();
        let request = server.join().unwrap();
        assert!(request.starts_with("PUT /remote/object/call HTTP/1.1\r\n"));
        assert!(request.contains("ExecutePythonCommandEx"));
        assert_eq!(result["ReturnValue"], true);
        assert_eq!(result["LogOutput"][0]["Output"], "RELAY_JSON:{\"count\":1}");
    }

    /// Nothing listens here, and it is above 1024 so the quit's port check can bind it.
    const CLOSED_REMOTE: &str = "http://127.0.0.1:39917";

    #[test]
    fn an_editor_that_cannot_be_asked_to_save_is_left_running() {
        let root = tempfile::tempdir().unwrap();
        let project = bare_project(root.path());
        std::fs::write(&project.uproject, "{}").unwrap();
        // A stand-in editor: any long-running binary named UnrealEditor with this project open.
        let binary = root.path().join("UnrealEditor");
        std::fs::copy("/usr/bin/tail", &binary).unwrap();
        // A test forking at the same moment can hold the fresh copy open for writing a moment.
        let mut editor = (0..50)
            .find_map(|_| match Command::new(&binary).arg("-f").arg(&project.uproject).stdout(Stdio::null()).spawn() {
                Err(e) if e.kind() == std::io::ErrorKind::ExecutableFileBusy => { std::thread::sleep(Duration::from_millis(20)); None }
                other => Some(other.unwrap()),
            })
            .expect("the stand-in editor stayed busy");
        // SAFETY: see setup_fix_adds_only_the_missing_bridge_plugins.
        unsafe { std::env::set_var("UE_REMOTE_CONTROL_URL", CLOSED_REMOTE) };
        let deadline = std::time::Instant::now() + Duration::from_secs(5);
        while crate::unreal_process::editors_for(&project.uproject).is_empty() && std::time::Instant::now() < deadline {
            std::thread::sleep(Duration::from_millis(50));
        }

        let refused = quit_editor(&project, true, false).unwrap_err().to_string();
        assert!(refused.contains("left running"), "{refused}");
        assert!(editor.try_wait().unwrap().is_none(), "the editor was signalled");
        assert!(read_lock(&project)["holder"].is_null(), "a refusal leaves the editor lock behind");
        let refused = quit_editor(&project, false, false).unwrap_err().to_string();
        assert!(refused.contains("force=true"), "{refused}");
        assert!(editor.try_wait().unwrap().is_none());

        let forced = quit_editor(&project, true, true).unwrap();
        assert_eq!(forced["stopped"], json!([editor.id()]), "{forced}");
        assert_eq!(forced["saved"], false);
        assert!(editor.wait().unwrap().signal().is_some());
    }

    #[test]
    fn the_editor_that_runs_tests_sends_no_reports() {
        let words: Vec<String> = tests_command(&bare_project(Path::new("/g")), Path::new("UnrealEditor-Cmd"), "Game", Path::new("/r")).get_args().map(|a| a.to_string_lossy().into_owned()).collect();
        assert!(words.contains(&"-unattended".to_string()) && crate::unreal_process::NO_REPORTS.iter().all(|no| words.iter().any(|w| w == no)), "{words:?}");
    }

    fn bare_project(root: &Path) -> Project {
        Project { uproject: root.join("Game.uproject"), root: root.to_path_buf(), name: "Game".into(), descriptor: json!({}) }
    }

    #[test]
    fn one_agent_drives_the_editor_at_a_time() {
        let root = tempfile::tempdir().unwrap();
        let project = bare_project(root.path());
        acquire_lock(&project, "calm-otter").unwrap();
        acquire_lock(&project, "calm-otter").expect("the holder keeps its own lock");
        let refused = acquire_lock(&project, "brisk-fox").unwrap_err().to_string();
        assert!(refused.contains("calm-otter"), "{refused}");
        // blender_to_unreal's preflight asks the same question without taking the lock.
        assert!(lock_free_for(&read_lock(&project), "brisk-fox").is_err());
        assert!(lock_free_for(&read_lock(&project), "calm-otter").is_ok());
        assert!(release_lock(&project, "brisk-fox").is_err(), "only the holder releases");
        release_lock(&project, "calm-otter").unwrap();
        acquire_lock(&project, "brisk-fox").unwrap();

        // An abandoned lock frees itself.
        std::fs::write(lock_path(&project), json!({"holder":"brisk-fox","since":1,"last_used":1}).to_string()).unwrap();
        assert_eq!(read_lock(&project)["expired"], true);
        acquire_lock(&project, "calm-otter").unwrap();
        assert_eq!(read_lock(&project)["holder"], "calm-otter");
    }

    #[test]
    fn two_agents_never_both_take_a_free_editor() {
        let root = tempfile::tempdir().unwrap();
        let project = std::sync::Arc::new(bare_project(root.path()));
        let start = std::sync::Arc::new(std::sync::Barrier::new(8));
        let agents: Vec<_> = (0..8).map(|n| {
            let (project, start) = (project.clone(), start.clone());
            std::thread::spawn(move || {
                start.wait();
                acquire_lock(&project, &format!("agent-{n}")).is_ok()
            })
        }).collect();
        let took = agents.into_iter().map(|a| a.join().unwrap()).filter(|ok| *ok).count();
        assert_eq!(took, 1, "exactly one agent holds the editor");
        assert!(read_lock(&project)["holder"].as_str().unwrap().starts_with("agent-"));
    }

    #[test]
    fn an_ini_that_cannot_be_read_is_left_as_it_was() {
        let root = tempfile::tempdir().unwrap();
        let project = bare_project(root.path());
        // Latin-1, as another tool may have saved it: not UTF-8.
        let latin1 = b"[/Script/Other]\nTitle=Caf\xe9\n".to_vec();
        let config = root.path().join("Config");
        std::fs::create_dir_all(&config).unwrap();
        std::fs::write(config.join("DefaultEditorPerProjectUserSettings.ini"), &latin1).unwrap();
        let keys = [(PERF_KEY.to_string(), "False".to_string())];
        assert!(merge_ini_file(&config.join("DefaultEditorPerProjectUserSettings.ini"), PERF_SECTION, &keys).is_err());
        let result = write_editor_settings_ini(&project).unwrap();
        assert_eq!(result["changed"], json!([]), "{result}");
        assert_eq!(result["skipped"].as_array().unwrap().len(), 1, "{result}");
        assert_eq!(std::fs::read(config.join("DefaultEditorPerProjectUserSettings.ini")).unwrap(), latin1, "the file was replaced");
        // A missing file is simply created.
        assert!(merge_ini_file(&config.join("New.ini"), PERF_SECTION, &keys).unwrap());
        assert!(!merge_ini_file(&config.join("New.ini"), PERF_SECTION, &keys).unwrap());
        assert!(!config.join("New.ini.relay-tmp").exists());
    }

    #[test]
    fn a_long_remote_value_is_cut_before_it_reaches_the_agent() {
        assert_eq!(capped(json!({"a": 1})), json!({"a": 1}));
        let long = json!({"Items": (0..20_000).map(|n| format!("é{n}")).collect::<Vec<_>>()});
        let cut = capped(long.clone());
        assert_eq!(cut["truncated"], true);
        assert_eq!(cut["bytes"], long.to_string().len());
        assert!(cut["json_head"].as_str().unwrap().len() <= MAX_OUTPUT);
    }

    #[test]
    fn a_host_name_is_tried_at_every_address_it_resolves_to() {
        let listener = TcpListener::bind("127.0.0.1:0").unwrap();
        let port = listener.local_addr().unwrap().port();
        let server = std::thread::spawn(move || {
            let (mut stream, _) = listener.accept().unwrap();
            let mut request = Vec::new();
            let mut buffer = [0u8; 4096];
            while !request.windows(4).any(|w| w == b"\r\n\r\n") {
                let n = stream.read(&mut buffer).unwrap();
                request.extend_from_slice(&buffer[..n]);
            }
            stream.write_all(b"HTTP/1.1 200 OK\r\nContent-Length: 11\r\n\r\n{\"ok\":true}").unwrap();
        });
        // `localhost` may resolve to ::1 first, where nothing listens.
        let reply = remote_at(&format!("http://localhost:{port}/"), "GET", "/remote/info", None, Duration::from_secs(5)).unwrap();
        server.join().unwrap();
        assert_eq!(reply["ok"], true);
    }

    #[test]
    fn captured_images_become_image_content_and_stay_where_the_answer_says() {
        let root = tempfile::tempdir().unwrap();
        let project = Project { uproject: root.path().join("T.uproject"), root: root.path().into(), name: "T".into(), descriptor: Value::Null };
        let dir = capture_dir(&project).unwrap();
        std::fs::write(dir.join("shot_front.png"), b"\x89PNG fake").unwrap();
        let value = with_images(Ok(json!({"files":[
            {"view":"front","file":dir.join("shot_front.png")},
            {"view":"right","file":dir.join("shot_right.png")}
        ]})), &dir).unwrap();
        let result = crate::mcp::tool_result(value, false);
        let content = result["content"].as_array().unwrap();
        let images: Vec<&Value> = content.iter().filter(|c| c["type"] == "image").collect();
        assert_eq!(images.len(), 1);
        assert_eq!(images[0]["mimeType"], "image/png");
        assert_eq!(result["structuredContent"]["images"]["shown"], json!(["front"]));
        assert!(result["structuredContent"].get("_images").is_none());
        assert!(Path::new(result["structuredContent"]["files"][0]["file"].as_str().unwrap()).is_file());

        // The newest are kept, and nothing that is not a capture is touched.
        let other = dir.parent().unwrap().join("mine");
        std::fs::create_dir(&other).unwrap();
        let long_ago = std::time::SystemTime::now() - Duration::from_secs(3600);
        std::fs::File::open(&dir).unwrap().set_modified(long_ago).unwrap();
        let made: Vec<PathBuf> = (0..KEPT_CAPTURES).map(|_| capture_dir(&project).unwrap()).collect();
        assert!(!dir.exists() && other.exists() && made.iter().all(|d| d.exists()));
    }

    #[test]
    fn scripts_carry_their_arguments_and_the_shared_helpers() {
        let code = script(PY_ANIM_INSPECT, &json!({"mesh":"/Game/It's"}));
        assert!(code.starts_with("ARGS_JSON = \"{\\\"mesh\\\":\\\"/Game/It's\\\"}\"\n"), "{}", &code[..80]);
        assert!(code.contains("def body_frame(skel):"));
        assert!(code.trim_end().ends_with("})"));
    }

    #[test]
    fn code_that_names_a_file_is_still_code() {
        assert_eq!(as_code("import unreal\nprint(1)"), "import unreal\nprint(1)");
        assert_eq!(as_code("open('a.python')"), "open('a.python')");
        for code in ["# see common.py in here\nprint(1)", "import a  # a.py", "\"\"\"x.py \"\"\"\nprint(1)"] {
            let sent = as_code(code);
            assert!(sent.starts_with("'.py_'\n") && sent.ends_with(code), "{sent}");
        }
    }

    /// The pose maths is Python that runs inside the editor; `tests/run_inspect.py` runs it
    /// against a stand-in `unreal` module. Skipped only where no python3 exists.
    #[test]
    fn animation_checks_hold_against_a_stand_in_editor() {
        python_holds("run_inspect.py");
    }

    /// The same for what a film's numbers say and for sources that changed after their import.
    #[test]
    fn film_and_source_checks_hold_without_an_engine() {
        python_holds("run_film_and_sources.py");
    }

    /// What somebody changed of a drawn model in Unreal survives its next version.
    #[test]
    fn a_drawn_models_next_version_keeps_what_was_changed_in_unreal() {
        python_holds("run_model.py");
    }

    /// The same for a screen's widget, and the game's fonts and pictures for it.
    #[test]
    fn a_drawn_screen_takes_no_widget_of_somebodys_own() {
        python_holds("run_ui.py");
    }

    /// Calling the engine's toolsets, and the playtest that presses keys and judges the game.
    #[test]
    fn the_value_of_a_last_expression_is_printed_and_no_line_moves() {
        let run = |code: &str| Command::new("python3").args(["-I", "-c", code]).output().ok().map(|o| String::from_utf8_lossy(&o.stdout).into_owned());
        if run("").is_none() { return eprintln!("python3 not found; skipping"); }
        let answer = |code: &str| {
            let (from, to) = expression_bytes(code, &run(&ask_last_expression(code)).unwrap())?;
            let asked = with_answer(code, from, to, "ANSWER:").unwrap();
            assert_eq!(asked.lines().count(), code.lines().count());
            run(&asked).unwrap().split_once("ANSWER:").map(|(_, value)| value.trim_end().to_string())
        };
        assert_eq!(answer("1 + 1").as_deref(), Some("2"));
        assert_eq!(answer("x = ['é', '☃ \\n']  # é\nprint(x); x        # the answer").as_deref(), Some("['é', '☃ \\n']"));
        assert_eq!(answer("a = 1\na, {\n  'b':\n   2}\n").as_deref(), Some("(1, {'b': 2})"));
        assert_eq!(answer("(\n  3\n)").as_deref(), Some("3"));
        for tells_nothing in ["x = 1", "print(1)", "", "for i in range(2):\n    i", "x ="] {
            assert_eq!(answer(tells_nothing), None, "{tells_nothing}");
        }
    }

    thread_local! {
        /// Where this test's stand-in editor answers.
        pub static STAND_IN: std::cell::RefCell<Option<String>> = const { std::cell::RefCell::new(None) };
    }

    /// `tests/fake_remote.py`, whose output goes the way of the engine's; ended with the test.
    struct Editor(std::process::Child);

    impl Editor {
        fn open() -> Option<Editor> {
            let script = Path::new(env!("CARGO_MANIFEST_DIR")).join("src/unreal_py/tests/fake_remote.py");
            let mut child = Command::new("python3").arg("-B").arg(script).stdout(std::process::Stdio::piped()).spawn().ok()?;
            let mut port = String::new();
            std::io::BufRead::read_line(&mut std::io::BufReader::new(child.stdout.take()?), &mut port).ok()?;
            STAND_IN.set(Some(format!("http://127.0.0.1:{}", port.trim())));
            Some(Editor(child))
        }
    }

    impl Drop for Editor {
        fn drop(&mut self) { STAND_IN.set(None); let _ = self.0.kill(); let _ = self.0.wait(); }
    }

    #[test]
    fn what_a_script_printed_is_its_own_with_or_without_a_line_break() {
        let Some(_editor) = Editor::open() else { return eprintln!("python3 not found; skipping") };
        let limit = Duration::from_secs(20);
        let run = |code: &str| python_answer(code, limit).map(|v| (v["output"].as_str().unwrap().to_string(), v["result"].as_str().map(str::to_string))).map_err(|e| format!("{e:#}"));
        let told = |output: &str, result: Option<&str>| Ok((output.to_string(), result.map(str::to_string)));
        // After each, a script of Relay's own and a value still come back, and nothing of the last one with them.
        let after = || {
            assert_eq!(python_json(&script("emit({'n': 1})", &json!({})), limit).unwrap(), json!({"n": 1}));
            assert_eq!(run("print('next')\n2 + 2"), told("next", Some("4")));
        };
        for (code, output, result) in [
            ("print('names', end='  ')", "names", None),
            ("import sys\nsys.stdout.write('a')\nx = sys.stdout.write('b')", "ab", None),
            ("import sys\nx = sys.stderr.write('odd')", "[Error] odd", None),
            ("x = 1", "", None),
            ("print('')", "", None),
            ("print('one')\nprint('two', end='')  # no break", "one\ntwo", None),
            ("print('part', end=' ')\n7", "part", Some("7")),
            ("print('RELAY_JSON:[9]', end='')", "RELAY_JSON:[9]", None),
            ("print('RELAY_ANSWER:1', end='')\n'RELAY_ANSWER:2'", "RELAY_ANSWER:1", Some("'RELAY_ANSWER:2'")),
            ("import io, contextlib\nwith contextlib.redirect_stdout(io.StringIO()) as kept: print('in', end='')\nkept.getvalue()", "", Some("'in'")),
        ] {
            assert_eq!(run(code), told(output, result), "{code}");
            after();
        }
        let failed = run("print('half', end=' ')\nraise ValueError('no')").unwrap_err();
        assert!(failed.contains("ValueError: no") && failed.contains("line 2: raise ValueError('no')") && failed.ends_with("printed before that:\nhalf"), "{failed}");
        after();
        // What an unfinished script is told stays about its own lines.
        let unfinished = run("x = 1 + \\").unwrap_err();
        assert!(unfinished.contains("nothing of it ran") && !unfinished.contains("flush"), "{unfinished}");
        // Left by something that ran between two calls, as a tick of the agent's own does.
        python_call("print('tick', end='')", limit, false).unwrap();
        after();
        python_call("print('tick', end='')", limit, false).unwrap();
        assert_eq!(near_names("AttributeError: module 'unreal' has no attribute 'Vectr'").unwrap(), "\nnear names on unreal: Vector");
    }

    #[test]
    fn toolset_calls_and_playtests_hold_without_an_engine() {
        python_holds("run_toolset_and_play.py");
    }

    #[test]
    fn each_checkout_has_an_editor_and_a_port_of_its_own() {
        let root = tempfile::tempdir().unwrap();
        let project = bare_project(root.path());
        let port = own_port(&project).unwrap();
        assert!((30100..30900).contains(&port), "{port}");
        assert!(own_port(&project).unwrap().abs_diff(port) < 8, "the same checkout stays in its own eight");
        let switch = remote_control_switch(port);
        assert!(switch.starts_with(&format!("-ini:RemoteControl:{RC_SECTION}:bAutoStartWebServer=True,{RC_SECTION}:bEnableRemotePythonExecution=True,")), "{switch}");
        assert!(switch.contains("bAutoStartWebSocketServer=False") && switch.ends_with(&format!(":RemoteControlHttpServerPort={port}")), "{switch}");
        std::fs::create_dir_all(editor_record(&project).parent().unwrap()).unwrap();
        std::fs::write(editor_record(&project), json!({"pid": std::process::id(), "port": port}).to_string()).unwrap();
        assert_eq!(launched_port(&project), None, "a process that is no editor any more has no port");
    }

    #[test]
    fn a_holder_that_is_gone_holds_nothing() {
        let root = tempfile::tempdir().unwrap();
        let project = bare_project(root.path());
        acquire_lock(&project, &format!("pid {}", std::process::id())).unwrap();
        assert_eq!(read_lock(&project)["expired"], false);
        assert!(acquire_lock(&project, "pid 1").is_err());
        write_lock_at(&lock_path(&project), &json!({"holder": "pid 4999999", "since": now_secs(), "last_used": now_secs()})).unwrap();
        acquire_lock(&project, "pid 1").unwrap();
    }

    #[test]
    fn a_log_says_each_thing_once() {
        let said = fold_lines(&["[2026.12.17-05.46.19:554][  0]LogA: Warning: took 3 ms", "[2026.12.17-05.46.19:555][ 12]LogA: Warning: took 41 ms", "LogB: Error: no"]);
        assert_eq!(said, ["LogA: Warning: took 3 ms  (×2)", "LogB: Error: no"]);
        let run = only_failures(json!({"tests": [{"test": "A", "state": "Success", "messages": []}, {"test": "B", "state": "Fail", "messages": ["Error: x"]}]}));
        assert_eq!(run, json!({"tests": [{"test": "B", "state": "Fail", "messages": ["Error: x"]}], "passed": ["A"]}));
    }

    #[test]
    fn a_failed_script_says_which_of_its_lines_failed() {
        let said = "Traceback (most recent call last):\n\n  File \"<string>\", line 4, in <module>\n\n  File \"<string>\", line 2, in go\n\nTypeError: no\n";
        assert_eq!(python_error(said, "def go():\n    boom()\n\ngo()"), "TypeError: no\n  line 4: go()\n  line 2 in go: boom()");
        assert_eq!(near_names("TypeError: no"), None);
    }

    #[test]
    fn a_script_with_a_syntax_error_says_that_nothing_ran() {
        assert_eq!(python_error("SyntaxError: '(' was never closed (<string>, line 2)\n", "a = 1\nprint(a"), "SyntaxError: '(' was never closed\n  line 2: print(a\nnothing of it ran");
        assert_eq!(own_lines("ValueError: x\n  line 12: raise\n  line 9 in f: y", 8), "ValueError: x\n  line 4: raise\n  line 1 in f: y");
    }

    #[test]
    fn a_run_that_crashed_does_not_pass() {
        let log = ["LogAutomationController: Display: Test Started. Name={A} Path={G.A}", "LogAutomationController: Display: Test Completed. Result={Success} Name={A} Path={G.A}",
            "LogAutomationController: Display: Test Started. Name={B} Path={G.B}"].map(str::to_string);
        assert!(cut_short(&log).contains("cut short in G.B (1 tests passed before it, 0 failed"), "{}", cut_short(&log));
        assert_eq!(cut_short(&log[..0]), "");

        let root = tempfile::tempdir().unwrap();
        let project = bare_project(root.path());
        let before = std::time::SystemTime::now() - Duration::from_secs(5);
        assert_eq!(crash_since(&project, before), None);
        let crash = root.path().join("Saved/Crashes/a");
        std::fs::create_dir_all(&crash).unwrap();
        std::fs::create_dir_all(root.path().join("Source/Game")).unwrap();
        std::fs::write(root.path().join("Source/Game/Game.Build.cs"), "").unwrap();
        std::fs::write(crash.join("CrashContext.runtime-xml"), "<R><ErrorMessage>signal 11</ErrorMessage><CallStack>0x01 libUnrealEditor-Game.so!AHero::Hit() [/p/Hero.cpp:9]\nUnrealEditor-Engine!UWorld::Tick()</CallStack></R>").unwrap();
        assert_eq!(crash_since(&project, before).unwrap(), "signal 11\nin your code: Game!AHero::Hit() [/p/Hero.cpp:9]");
        assert_eq!(crash_since(&project, std::time::SystemTime::now() + Duration::from_secs(60)), None, "an older crash is not this run's");
    }

    #[test]
    fn old_code_is_not_played_unsaid() {
        let root = tempfile::tempdir().unwrap();
        let mut project = bare_project(root.path());
        let engine = root.path().join("UE");
        built(&project, &engine).expect("a Blueprint project needs no build");
        project.descriptor = json!({"Modules": [{"Name": "Game", "Type": "Runtime"}]});
        assert!(built(&project, &engine).unwrap_err().to_string().contains("run ue_build first"));

        let bin = root.path().join("Binaries").join(host_platform());
        std::fs::create_dir_all(&bin).unwrap();
        std::fs::create_dir_all(root.path().join("Source/Game")).unwrap();
        std::fs::write(root.path().join("Source/Game/Hero.cpp"), "").unwrap();
        std::fs::write(bin.join("Game.so"), "").unwrap();
        std::fs::write(bin.join("UnrealEditor.modules"), json!({"BuildId": "7", "Modules": {"Game": "Game.so"}}).to_string()).unwrap();
        built(&project, &engine).unwrap();
        assert_eq!(stale_code(&project, false), None);
        let later = |path: &Path, s: u64| std::fs::File::options().write(true).open(path).unwrap().set_modified(std::time::SystemTime::now() + Duration::from_secs(s)).unwrap();
        later(&root.path().join("Source/Game/Hero.cpp"), 60);
        assert!(stale_code(&project, false).unwrap().contains("Source/Game/Hero.cpp changed after it was built"));
        std::fs::create_dir_all(root.path().join("Saved/Relay")).unwrap();
        std::fs::write(build_stamp(&project), "").unwrap();
        later(&build_stamp(&project), 120);
        assert_eq!(stale_code(&project, false), None, "a build that had nothing to do has seen it");
    }

    #[test]
    fn a_profile_whose_columns_grew_is_read_whole() {
        let s = summarize_csv(&format!("FrameTime,GameThreadTime\n90,80\n10,4\n{}FrameTime,GameThreadTime,GPUTime\n[HasHeaderRowAtEnd],1,[platform],Linux\n", "10,4,5\n".repeat(15)));
        assert_eq!(s["frames"], 16, "the first frame pays for the recording's start: {s}");
        assert_eq!((&s["stats"]["FrameTime"]["max_ms"], &s["stats"]["GPUTime"]["max_ms"]), (&json!(10.0), &json!(5.0)));
    }

    #[test]
    fn a_new_project_is_the_template_under_its_own_name() {
        python_holds("run_new_project.py");
    }

    fn python_holds(runner: &str) {
        let runner = Path::new(env!("CARGO_MANIFEST_DIR")).join("src/unreal_py/tests").join(runner);
        let Ok(output) = Command::new("python3").arg("-B").arg(&runner).output() else {
            eprintln!("python3 not found; skipping");
            return;
        };
        assert!(output.status.success(), "{}{}", String::from_utf8_lossy(&output.stdout), String::from_utf8_lossy(&output.stderr));
    }

    #[test]
    fn remote_control_settings_merge_into_the_projects_ini() {
        let keys = vec![("bEnableRemotePythonExecution".to_string(), "True".to_string()), ("bAutoStartWebServer".to_string(), "True".to_string())];
        let fresh = merge_ini("", RC_SECTION, &keys);
        assert_eq!(fresh, format!("{RC_SECTION}\nbEnableRemotePythonExecution=True\nbAutoStartWebServer=True\n"));
        let existing = format!("[Other]\nA=1\n\n{RC_SECTION}\nbEnableRemotePythonExecution=False\nRemoteControlHttpServerPort=30010\n\n[Later]\nB=2\n");
        let merged = merge_ini(&existing, RC_SECTION, &keys);
        assert!(merged.contains("bEnableRemotePythonExecution=True\n"));
        assert!(!merged.contains("=False"));
        assert!(merged.contains("RemoteControlHttpServerPort=30010\nbAutoStartWebServer=True\n\n[Later]\nB=2"), "{merged}");
        assert!(merged.starts_with("[Other]\nA=1\n"));
        assert_eq!(merge_ini(&merged, RC_SECTION, &keys), merged, "merging twice changes nothing");
    }

    #[test]
    fn the_background_throttle_stays_off_across_restarts() {
        let root = tempfile::tempdir().unwrap();
        let project = bare_project(root.path());
        let saved = root.path().join("Saved/Config/LinuxEditor");
        std::fs::create_dir_all(&saved).unwrap();
        std::fs::write(saved.join("EditorPerProjectUserSettings.ini"), format!("{PERF_SECTION}\n{PERF_KEY}=True\nbMonitorEditorPerformance=True\n")).unwrap();
        let other = root.path().join("Saved/Config/WindowsEditor");
        std::fs::create_dir_all(&other).unwrap();
        std::fs::write(other.join("EditorPerProjectUserSettings.ini"), "[Other]\nA=1\n").unwrap();
        let result = write_editor_settings_ini(&project).unwrap();
        assert_eq!(result["changed"].as_array().unwrap().len(), 2, "{result}");
        let default = std::fs::read_to_string(root.path().join("Config/DefaultEditorPerProjectUserSettings.ini")).unwrap();
        assert_eq!(default, format!("{PERF_SECTION}\n{PERF_KEY}=False\n"));
        let user = std::fs::read_to_string(saved.join("EditorPerProjectUserSettings.ini")).unwrap();
        assert!(user.contains(&format!("{PERF_KEY}=False\nbMonitorEditorPerformance=True")), "{user}");
        assert_eq!(std::fs::read_to_string(other.join("EditorPerProjectUserSettings.ini")).unwrap(), "[Other]\nA=1\n", "a file without the key is left to the default");
        assert_eq!(write_editor_settings_ini(&project).unwrap()["changed"], json!([]), "a second run changes nothing");
    }

    #[test]
    fn profiles_summarize_timing_columns_and_skip_metadata_rows() {
        let csv = "FrameTime,GameThreadTime,RenderThreadTime,GPUTime,Other\n\
                   16.0,10.0,8.0,15.0,1\n\
                   18.0,12.0,8.0,17.0,1\n\
                   40.0,30.0,9.0,20.0,1\n\
                   [HasHeaderRowAtEnd],1\n\
                   FrameTime,GameThreadTime,RenderThreadTime,GPUTime,Other\n";
        let s = summarize_csv(csv);
        assert_eq!(s["frames"], 3);
        assert_eq!(s["stats"]["FrameTime"]["max_ms"], 40.0);
        assert_eq!(s["stats"]["GameThreadTime"]["avg_ms"], 17.33);
        assert!(s["stats"].get("Other").is_none());
        assert_eq!(s["worst_frames"][0]["ms"], 40.0);
    }

    #[test]
    fn in_editor_test_results_are_read_from_the_log() {
        let lines = vec![
            "LogAutomationController: Display: Test Completed. Result={Success} Name={Adds} Path={Project.Inventory.Adds}".to_string(),
            "LogAutomationController: Error: Test Completed. Result={Fail} Name={Stacks} Path={Project.Inventory.Stacks}".to_string(),
            "LogAutomationController: Display: ...Automation Test Queue Empty 2 tests performed.".to_string(),
        ];
        let v = test_lines(&lines);
        assert_eq!(v["succeeded"], 1);
        assert_eq!(v["failed"], 1);
        assert_eq!(v["tests"][1]["test"], "Project.Inventory.Stacks");
    }

    #[test]
    fn crashes_are_read_newest_first() {
        let root = tempfile::tempdir().unwrap();
        let project = bare_project(root.path());
        let old = root.path().join("Saved/Crashes/UECC-old");
        let new = root.path().join("Saved/Crashes/UECC-new");
        std::fs::create_dir_all(&old).unwrap();
        std::thread::sleep(Duration::from_millis(20));
        std::fs::create_dir_all(&new).unwrap();
        std::fs::write(new.join("CrashContext.runtime-xml"), "<Root><ErrorMessage>Assertion failed: Health &gt; 0</ErrorMessage><CallStack>MyGame!AHero::Tick()\nUnrealEditor-Engine!AActor::Tick()</CallStack></Root>").unwrap();
        std::fs::write(new.join("Game.log"), "line 1\nFatal error\n").unwrap();
        let c = crash(&project, 0).unwrap();
        assert_eq!(c["error"], "Assertion failed: Health > 0");
        assert_eq!(c["callstack"], json!(["MyGame!AHero::Tick()", "Engine!AActor::Tick()"]));
        assert_eq!(c["of"], 2);
    }

    /// As Unreal 5.9 writes it without a window, where it makes no report.
    #[test]
    fn a_crash_that_only_the_log_has_is_read_there() {
        let root = tempfile::tempdir().unwrap();
        let project = bare_project(root.path());
        std::fs::create_dir_all(root.path().join("Source/GameTest")).unwrap();
        std::fs::write(root.path().join("Source/GameTest/GameTest.Build.cs"), "").unwrap();
        let ensure = "[2026.12.21-21.45.07:836][  0]LogOutputDevice: Error: Ensure condition failed: false  [File:/g/Source/GameTest/GTEnemy.cpp] [Line: 49] \n[2026.12.21-21.45.07:836][  0]LogOutputDevice: Error: [Callstack] 0x00007f52b7c4fa98 libUnrealEditor-GameTest.so!AGTEnemy::AGTEnemy() [/g/Source/GameTest/GTEnemy.cpp:49]\n";
        write_log(&project, ensure);
        assert!(crash(&project, 0).is_err(), "an ensure is no crash");
        let before = std::time::SystemTime::now() - Duration::from_secs(5);
        write_log(&project, &format!("{ensure}[2026.12.21-21.45.43:100][  0]LogLoad: the last thing it did\n\
            [2026.12.21-21.45.44:535][  0]LogCore: Error: appError called: Assertion failed: false [File:/g/Source/GameTest/GTEnemy.cpp] [Line: 49] \nout of doors\n\n\n\
            [2026.12.21-21.45.45:562][  0]LogCore: Assertion failed: false [File:/g/Source/GameTest/GTEnemy.cpp] [Line: 49] \nout of doors\n\n\n\
            0x00007efc57a982d7 libUnrealEditor-GameTest.so!AGTEnemy::AGTEnemy() [/g/Source/GameTest/GTEnemy.cpp:49]\n\
            0x00007efc56b17e6a libUnrealEditor-Core.so!FModuleManager::Load(FName) [/mnt/horde/++UE5/Sync/Engine/Source/Runtime/Core/Private/M.cpp:7]\n0x0000000000242bca UnrealEditor!_start(+0x29)\n\n"));
        let c = crash(&project, 0).unwrap();
        assert_eq!(c["error"], "Assertion failed: false [File:/g/Source/GameTest/GTEnemy.cpp] [Line: 49] out of doors");
        assert_eq!(c["in_your_code"], json!(["GameTest!AGTEnemy::AGTEnemy() [/g/Source/GameTest/GTEnemy.cpp:49]"]));
        assert_eq!(c["callstack"], json!(["GameTest!AGTEnemy::AGTEnemy() [/g/Source/GameTest/GTEnemy.cpp:49]", "Core!FModuleManager::Load(FName) [Engine/Source/Runtime/Core/Private/M.cpp:7]", "UnrealEditor!_start(+0x29)"]));
        assert!(c["log_before"].as_str().unwrap().ends_with("the last thing it did"), "{c}");
        assert!(crash_since(&project, before).unwrap().contains("in your code: GameTest!AGTEnemy"));
        // A report of the same crash says more, and is the one told.
        let report = root.path().join("Saved/Crashes/UECC-1");
        std::fs::create_dir_all(&report).unwrap();
        std::fs::write(report.join("CrashContext.runtime-xml"), "<Root><ErrorMessage>signal 11</ErrorMessage></Root>").unwrap();
        let c = crash(&project, 0).unwrap();
        assert_eq!((&c["error"], &c["of"]), (&json!("signal 11"), &json!(1)));
    }

    #[test]
    fn python_scripts_embed_arguments_as_literals() {
        let find = script(PY_FIND, &json!({"query":"it's \"x\"\n"}));
        let line = find.lines().find(|l| l.starts_with("ARGS_JSON")).unwrap();
        assert!(!line.contains("it's \"x\"") && line.contains("query"), "{line}");
    }

    #[test]
    fn the_editor_lock_works_without_an_editor() {
        // Releasing a lock must work after the editor has crashed, so the lock tool needs none.
        assert!(!LIVE.contains(&"editor.lock"));
        assert!(MUTATING.iter().all(|m| LIVE.contains(m)), "a mutating tool skips the project guard");
    }

    #[test]
    fn a_held_lock_stays_fresh_until_the_call_ends() {
        let root = tempfile::tempdir().unwrap();
        let project = bare_project(root.path());
        let stale = |holder: &str| std::fs::write(lock_path(&project), json!({"holder":holder,"since":1,"last_used":1}).to_string()).unwrap();
        let hold = LockHold::take_every(&project, "calm-otter", Duration::from_millis(20)).unwrap();
        // As if the call had been running for longer than LOCK_IDLE.
        stale("calm-otter");
        std::thread::sleep(Duration::from_millis(200));
        let lock = read_lock(&project);
        assert_eq!(lock["expired"], false, "{lock}");
        assert_eq!(lock["since"], 1, "the hold keeps when it was taken");
        assert!(acquire_lock(&project, "brisk-fox").is_err(), "taken over mid-call");
        drop(hold);
        assert!(read_lock(&project)["idle_s"].as_u64().unwrap() < 5, "idleness counts from the end of the call");
        // Once dropped, nothing refreshes it.
        stale("calm-otter");
        std::thread::sleep(Duration::from_millis(100));
        assert_eq!(read_lock(&project)["expired"], true);

        // A lock that changed hands is not written back.
        let hold = LockHold::take_every(&project, "calm-otter", Duration::from_millis(20)).unwrap();
        stale("brisk-fox");
        std::thread::sleep(Duration::from_millis(100));
        drop(hold);
        assert_eq!(read_lock(&project)["holder"], "brisk-fox");
        assert_eq!(read_lock(&project)["last_used"], 1);
    }

    fn write_log(project: &Project, text: &str) {
        std::fs::create_dir_all(project.log_path().parent().unwrap()).unwrap();
        std::fs::write(project.log_path(), text).unwrap();
    }

    #[test]
    fn log_lines_are_filtered_before_they_are_capped() {
        let root = tempfile::tempdir().unwrap();
        let project = bare_project(root.path());
        let mut text = String::from("LogTemp: old session\n");
        let start = text.len() as u64;
        text.push_str("LogBlueprint: Error: the first error, the cause\n");
        for n in 0..2000 {
            text.push_str(&format!("LogTemp: Display: noise {n}\nLogScript: Warning: repeated {n}\n"));
        }
        write_log(&project, &text);
        let all = log_since(&project, start, Some("Error|Warning"));
        assert_eq!(all.len(), 2001, "every match, not a tail");
        assert!(all[0].contains("the first error"));
        let capped = cap_lines(all, MAX_LOG_LINES);
        assert_eq!(capped.len(), MAX_LOG_LINES + 1);
        assert!(capped[0].contains("the first error"), "the first errors are kept");
        assert!(capped[MAX_LOG_LINES / 2].contains("1701 matching lines omitted"), "{}", capped[MAX_LOG_LINES / 2]);
        assert!(capped.last().unwrap().contains("repeated 1999"));
        assert_eq!(cap_lines(vec!["a".into()], MAX_LOG_LINES), vec!["a".to_string()]);
    }

    #[test]
    fn in_editor_results_count_every_test() {
        let root = tempfile::tempdir().unwrap();
        let project = bare_project(root.path());
        let mut text = String::new();
        for n in 0..400 {
            let result = if n == 0 { "Fail" } else { "Success" };
            text.push_str(&format!("LogAutomationController: Display: Test Started. Name={{T{n}}}\n"));
            text.push_str(&format!("LogAutomationController: Display: Test Completed. Result={{{result}}} Name={{T{n}}} Path={{Project.T{n}}}\n"));
        }
        text.push_str("LogAutomationController: Display: ...Automation Test Queue Empty 400 tests performed.\n");
        write_log(&project, &text);
        let report = test_lines(&log_since(&project, 0, Some("LogAutomation")));
        assert_eq!(report["failed"], 1, "the first test's failure is not dropped");
        assert_eq!(report["succeeded"], 399);
    }

    #[test]
    fn a_launch_reads_only_the_new_sessions_log() {
        let root = tempfile::tempdir().unwrap();
        let project = bare_project(root.path());
        let bind = "LogHttpListener: Error: HttpListener unable to bind to 127.0.0.1:30010\n";
        // The previous session failed to bind; a fresh launch must not report that.
        write_log(&project, &format!("LogInit: start\n{bind}LogExit: Exiting.\n"));
        let mark = log_mark(&project);
        let old = new_session_start(&project, mark);
        assert!(crate::unreal_process::bind_failures(&log_since(&project, old, Some(BIND_PREFILTER))).is_empty());
        // The new editor moves the old log aside and starts its own; its failure comes early
        // and is followed by far more than 300 lines of start-up.
        std::fs::rename(project.log_path(), root.path().join("Saved/Logs/Game-backup.log")).unwrap();
        let mut text = format!("LogInit: start\n{bind}");
        for n in 0..1000 {
            text.push_str(&format!("LogShaderCompilers: Display: compiling {n}\n"));
        }
        write_log(&project, &text);
        let start = new_session_start(&project, mark);
        assert_eq!(start, 0);
        assert_eq!(crate::unreal_process::bind_failures(&log_since(&project, start, Some(BIND_PREFILTER))).len(), 1);
        // A file that only grew is the same session: read past the mark.
        let grown = log_mark(&project);
        std::fs::write(project.log_path(), format!("{text}LogTemp: more\n")).unwrap();
        assert_eq!(new_session_start(&project, grown), text.len() as u64);
    }

    #[test]
    fn a_large_result_is_found_before_the_output_is_cut() {
        let rows: Vec<Value> = (0..2000).map(|n| json!({"label": format!("Actor_{n}"), "path": format!("/Game/Maps/Main.Main:PersistentLevel.StaticMeshActor_UAID_{n:040}")})).collect();
        let payload = json!({"count": rows.len(), "actors": rows}).to_string();
        assert!(payload.len() > 2 * MAX_OUTPUT);
        let response = json!({"ReturnValue": true, "LogOutput": [
            {"Type": "Info", "Output": "LogPython: starting\nsecond line\n"},
            {"Type": "Info", "Output": format!("RELAY_JSON:{payload}\n")},
            {"Type": "Warning", "Output": "a warning printed after the result"},
        ]});
        let output = python_output(&response);
        assert!(relay_json(&tail(&output, 2000)).is_none(), "the cut output has lost the result");
        let parsed: Value = serde_json::from_str(relay_json(&output).unwrap()).unwrap();
        assert_eq!(parsed["count"], 2000);
        assert_eq!(relay_json("a\nRELAY_JSON:1\nRELAY_JSON:2\n[Warning] w"), Some("2"), "the last result wins");
    }

    #[test]
    fn a_render_check_that_could_not_read_pixels_is_not_a_pass() {
        assert_eq!(renders_from_coverage(&[json!(0.0), json!(0.05)]), json!(true));
        assert_eq!(renders_from_coverage(&[json!(0.0), json!(0.001)]), json!(false));
        assert!(renders_from_coverage(&[Value::Null, Value::Null]).is_null(), "unknown, not visible");
        assert!(renders_from_coverage(&[]).is_null());
        assert!(renders_from_coverage(&[json!(0.0), Value::Null]).is_null(), "one view unmeasured");
    }
}
