# Relay's own `unreal` tools

The `unreal` MCP server comes with this plugin. It needs the Remote Control web server in the editor; the engine's own tools (`engine-tools.md`) do not. Use both: builds, logs, tests, play sessions and profiling here, graphs and toolsets there.

## Setup (do this once per project)

1. Run `ue_setup_check`. It reports whether `RemoteControl`, `PythonScriptPlugin` and
   `EditorScriptingUtilities` are enabled in the `.uproject` and whether the editor answers.
2. If plugins are missing, run `ue_setup_check {"fix": true}`. This edits the `.uproject`
   (a text file - show the diff to the human). The editor must be restarted to load them.
3. The Remote Control web server must be running on port 30010:
   - One-off: in the editor console (backtick key, or Window > Output Log > Cmd box) run
     `WebControl.StartServer`. `WebControl.StopServer` stops it.
   - Permanent: Edit > Project Settings > Plugins > Remote Control > enable
     **Auto Start Web Server** (the HTTP port setting there defaults to 30010).
   - A packaged or `-game` instance only starts it with the `-RCWebControlEnable` command-line flag.
4. Recent versions (5.3+ in practice) refuse remote Python unless it is allowed: Project
   Settings > Plugins > Remote Control > enable the remote Python execution option (labelled
   along the lines of "Enable Remote Python Execution"; type "Python" in the settings search
   box). Some versions have a similar switch for remote console commands. If the setting is
   saved to a `Config/*.ini`, commit that ini.
5. Run `ue_editor_status`. When it answers and reports `same_project: true`, you are live. Live
   tools refuse to act on an editor that has a different copy of the project open (typically: you
   are in a git worktree and the editor is on the main checkout) and take a shared lock so only one
   agent drives the editor at a time; a "being driven by" refusal means do offline work and retry later.

If a call is refused (HTTP 4xx, "not allowed", "remote python execution is disabled", or
connection refused), do not retry in a loop. Tell the human exactly which of steps 2-4 is
missing and what to click, then continue with offline work (C++, config) meanwhile.

## The MCP tools

Offline (editor not needed):

| Tool | Use it for | Example |
|---|---|---|
| `ue_project_info` | First call in any project: name, engine version, modules, plugins, targets | `{}` |
| `ue_setup_check` | Is the bridge usable; `fix` adds missing plugins | `{"fix": true}` |
| `ue_build` | Compile C++ (editor closed, or use Live Coding instead) | `{"target": "MyGameEditor", "configuration": "Development"}` |
| `ue_film` | Film the running game with sound, and measure everybody in it; no editor, no window | `{"map": "/Game/Maps/Scene", "from_s": 2, "to_s": 12}` |
| `ue_log` | Read `Saved/Logs/<Project>.log` after any script or build | `{"lines": 200, "filter": "Error\|Warning\|LogPython"}` |

`ue_editor_launch` with `{"offscreen": true}` starts an editor without a window that the live tools below can use.

Live (editor open, web server running):

| Tool | Use it for | Example |
|---|---|---|
| `ue_editor_status` | Reachability, which project the editor has open, who holds the editor lock | `{}` |
| `ue_python` | The workhorse: any asset/level/Blueprint/material edit or complex query | `{"code": "import unreal\nprint(unreal.SystemLibrary.get_engine_version())"}` |
| `ue_search_assets` | Find assets fast without writing Python | `{"query": "Chair", "class_names": ["StaticMesh"], "package_paths": ["/Game/Props"], "limit": 50}` |
| `ue_level_actors` | List actors in the open level (label, class, path, location) | `{"class_filter": "PointLight", "limit": 100}` |
| `ue_property` | Read or write one property on one object by path | `{"object_path": "/Game/Maps/Main.Main:PersistentLevel.PointLight_0.LightComponent0", "property": "Intensity", "value": 5000}` |
| `ue_call` | Call one UFUNCTION by path (static library functions via their CDO) | `{"object_path": "/Script/EditorScriptingUtilities.Default__EditorAssetLibrary", "function": "DoesAssetExist", "parameters": {"AssetPath": "/Game/Maps/Main"}}` |
| `ue_console` | Console commands: `stat unit`, `r.` cvars, `t.MaxFPS 60`, `WebControl.StartServer` | `{"command": "stat unit"}` |
| `ue_screenshot` | See the level: images of actors from named views, a camera, or the viewport | `{"actors": ["BP_Door_2"], "views": ["front", "top"], "isolate": true}` |
| `ue_anim_inspect` / `ue_anim_preview` | Measure and see animations, attachments and interactions (load `unreal-animation`) | see that skill |
| `ue_editor_lock` | Who drives the editor; release it when your editor work is done | `{"action": "release"}` |

Decision rules:
- Reading one property or calling one function: `ue_property` / `ue_call`. Anything with a
  loop, a condition, asset creation or saving: `ue_python`.
- Get object paths from `ue_level_actors` or `ue_search_assets`; never guess actor names -
  the actor *name* (`StaticMeshActor_12`) differs from the *label* shown in the Outliner.
- After every `ue_python` that mutates, check its returned log lines (or `ue_log` with
  `filter: "LogPython|Error"`) and print a summary from the script itself.
