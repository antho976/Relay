# The `unreal` MCP server

`relay unreal-mcp`, over stdio. Each tool says itself what it takes; this page is what a person may want to know about how
they behave. What an agent reads instead is `skills/unreal-pipeline/reference/relay-bridge.md` and `engine-tools.md`.

The project is the `.uproject` in the agent's checkout, up to three folders deep. A failure is a tool error that says what
to do. Long answers are cut and say so (60,000 bytes; 20,000 characters for each `ue_toolset` result).

| Job | Tools |
|---|---|
| Without an editor | `ue_project_info`, `ue_build`, `ue_api` (the engine's C++ from its headers), `ue_log`, `ue_crash`, `ue_run_tests`, `ue_film` |
| The editor itself | `ue_editor_launch`, `ue_editor_quit`, `ue_editor_status`, `ue_editor_lock`, `ue_setup_check` |
| Change things | `ue_toolset` (Epic's editor tools, 5.8 and later), `ue_python`, `ue_console`, `ue_data_table` |
| Find and read | `ue_search_assets`, `ue_level_actors`, `ue_blueprint_info`, `ue_asset_refs` |
| Prove | `ue_play`, `ue_level_actors` with `check`, `ue_asset_audit`, `ue_screenshot`, `ue_anim_inspect`, `ue_anim_preview`, `ue_profile` |

## Who may touch what

- **Same project.** Every live tool asks the editor which `.uproject` it has open and refuses another copy.
  `UE_ALLOW_PROJECT_MISMATCH=1` overrides this.
- **One driver.** Tools that change the editor take a lock, `Saved/Relay/editor-lock.json`, in the agent's session name. It
  frees itself after 15 idle minutes, or at once when its owner is gone.
- **A turn on the machine.** `ue_film`, `ue_editor_launch` and a headless `ue_run_tests` wait until their memory and graphics
  memory fit (`machine.turns` shows the line). An editor gives its turn back when it quits.
- **Guardrail.** `ue_python`, `ue_console`, `ue_play`, `ue_profile`, `ue_film` and the `calls` of `ue_toolset` pass Relay's
  guardrail first and are audited. The code itself is not sandboxed: it has all of the editor's access. Cancelling a call
  drops its answer, and the Python runs on.
- **The editor is yours.** It doesn't carry the agent's `RELAY_*` environment. Only an editor with this exact `.uproject` is
  ever stopped.

## What each does that you might not expect

- **`ue_editor_launch`** opens no window unless `offscreen: false`, uses a port of this checkout's own and turns the
  background throttle off.
- **`ue_editor_quit`** saves first, and refuses when a package can't be saved or the editor doesn't answer. `force: true` loses the work.
- **`ue_build`** with `files` only compiles those, beside the open editor. With `restart_editor` it compiles first, and quits
  the editor only when that worked. It stops this project's leftover crash reporters, never another project's, and uses
  `-NoUBA` where an agent shell's `rm` would hang Unreal's build sandbox. A failed build answers with each mistake once;
  `log` names the full text.
- **`ue_play`** presses keys through the engine's input system and clicks widgets. Its pictures show the UI, except those
  with a `width` and `height`. `outside` places a capture in the level before play and removes it afterwards, and Unreal
  leaves the level marked as changed.
- **`ue_film`** runs the game itself with a recorder in Python, needs no code in it, and writes `film.mp4`, one picture a shot,
  `joints.json` and `film.log` to `Saved/Relay/Film/<name>/`.
- **`ue_run_tests`** runs a second engine without graphics unless `in_editor: true`. Join prefixes with `+`.
- **`ue_profile`** measures play in the editor, which is slower than the packaged game.
- **`ue_anim_inspect`** reads the clip, not the Animation Blueprint, so IK at run time is not in it. **`ue_anim_preview`**
  puts temporary actors 500 m above the camera and removes them.
- **`ue_asset_audit`** loads assets, up to `limit` a class; `sources` and the references only read the registry.
