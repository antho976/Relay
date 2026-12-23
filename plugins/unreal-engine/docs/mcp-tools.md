# The `unreal` MCP server

`relay unreal-mcp`, over stdio. Each tool says itself what it takes; this page is what a person may want to know about how
they behave. What an agent reads instead is `skills/unreal-pipeline/reference/relay-bridge.md` and `engine-tools.md`.

The project is the `.uproject` in the agent's checkout, up to three folders deep. A failure is a tool error that says what
to do. Arguments are checked before anything runs: an unknown name or a wrong value is refused with what is taken. Long answers are cut and say so (60,000 bytes; 20,000 characters for each `ue_toolset` result).

| Job | Tools |
|---|---|
| Without an editor | `ue_project_info`, `ue_build`, `ue_api` (the engine's C++ from its headers), `ue_log`, `ue_log crash`, `ue_run_tests`, `ue_film` |
| The editor itself | `ue_editor launch`, `ue_editor quit`, `ue_editor status`, `ue_editor release`, `ue_editor check` |
| Change things | `ue_toolset` (Epic's editor tools, 5.8 and later), `ue_python`, `ue_python console`, `ue_assets export/import` |
| Find and read | `ue_assets find`, `ue_level_actors`, `ue_assets blueprint`, `ue_assets refs` |
| Show, and take from Design or Art | `ue_model` |
| Prove | `ue_play`, `ue_level_actors` with `check`, `ue_assets audit`, `ue_screenshot`, `ue_anim`, `ue_anim images`, `ue_profile` |

## Who may touch what

- **Same project.** Every live tool asks the editor which `.uproject` it has open and refuses another copy.
  `UE_ALLOW_PROJECT_MISMATCH=1` overrides this.
- **One driver.** Tools that change the editor take a lock, `Saved/Relay/editor-lock.json`, in the agent's session name. It
  frees itself after 15 idle minutes, or at once when its owner is gone.
- **A turn on the machine.** `ue_film`, `ue_editor launch` and a headless `ue_run_tests` wait until their memory and graphics
  memory fit (`machine.turns` shows the line). An editor gives its turn back when it quits. A long run from a shell
  goes through `relay turn --background --expect <time> -- <command>`, past Claude Code's limit on background commands.
- **Guardrail.** `ue_python`, `ue_python console`, `ue_play`, `ue_profile`, `ue_film`, `ue_model` with `design` or `art` and the `calls` of `ue_toolset` pass Relay's
  guardrail first and are audited. The code itself is not sandboxed: it has all of the editor's access. Cancelling a call
  drops its answer, and the Python runs on.
- **The editor is yours.** It doesn't carry the agent's `RELAY_*` environment. Only an editor with this exact `.uproject` is
  ever stopped.

## What each does that you might not expect

- **`ue_editor launch`** opens no window unless `offscreen: false`, uses a port of this checkout's own and turns the
  background throttle off.
- **`ue_editor quit`** saves first, and refuses when a package can't be saved or the editor doesn't answer. `force: true` loses the work.
- **`ue_build`** with `files` only compiles those, beside the open editor: the engine's compiler with the arguments
  UnrealBuildTool left at the last build. UnrealBuildTool itself is asked for a file it has not compiled alone, and after a change to a
  build rule or to a header with reflected types. With `restart_editor` it builds first, and quits the editor only
  when that worked. It stops this project's leftover crash reporters, never another project's, and uses
  `-NoUBA` where an agent shell's `rm` would hang Unreal's build sandbox. A failed build answers with each mistake once;
  `log` names the full text.
- **`ue_play`** presses keys through the engine's input system and clicks widgets. Its pictures show the UI, except those
  with a `width` and `height`. `outside` places a capture in the level before play and removes it afterwards, and Unreal
  leaves the level marked as changed.
- **`ue_film`** runs the game itself with a recorder in Python, needs no code in it, and writes `film.mp4`, one picture a shot,
  `joints.json`, `findings.json`, `closeups/` and `film.log` to `Saved/Relay/Film/<name>/`. Every body of an actor is followed,
  its clothes and face with it (`Scene Giant` where an actor has several). Held is what hangs on a hand and what keeps its place in a
  hand that moves, whoever moves it. `unchecked` lists what nobody looked at. `accepted_problems` repeats what `art_export` let through
  with a reason for the meshes in the film (`.relay-art/accepted.json`, matched by asset name).
- **`ue_model`** with `asset` exports the mesh with the engine's own glTF exporter (materials baked to 1024 px, up to 12
  clips of its skeleton), and keeps it as one card on the project's design "Game models": the next version takes the card's
  place. Faces that move by morph targets stand still there. With `design` it makes a model drawn in Design into a static
  mesh: one material instance (`MI_…`) for each colour, all of `/Game/Relay/M_DrawnModel`, one convex collision, its front
  at +X. The next version replaces the mesh in place. A colour, a material or a collision changed in Unreal stays; a mesh
  whose shape was edited there, or that is not from a design, is refused until `replace: true`. What was changed in Unreal
  never goes back into the drawing.
- **`ue_model`** with the `design` of a frame makes that screen a Widget Blueprint: Unreal's own boxes, buttons, progress bars and
  text, and pictures only for icons, gradients and lines. The next version changes the same asset and leaves the graph, the bindings and
  what somebody added. It answers how far Unreal's picture of it is from the drawing, with the picture only when it is far.
- **`ue_model`** with `art` brings an Art recipe (exported to `Saved/Art/<recipe>` first, with its checks and `accept`) or `.glb` files and
  pictures into the game: mesh, skeleton, a clip each (`A_Man_Take`), textures with the compression their use asks for, one material
  instance a slot, LODs, collision, sockets, face shapes, and in 5.9 a figure's own ragdoll as its Physics Asset. With `landscape: true` (or a
  material) land made with `terrain(name=)` also becomes a Landscape in the open level, heights and masks value for value. The next time each part is renewed in the asset it has, so what is placed, played or
  referred to stays; a part that did not change is left alone, a new one comes, one gone from the file is named and stays. Bones that got
  other parents are refused before anything is touched. Then it holds size, bones, each clip's length and three of its poses against the
  file, and every actor of the open level, level sequence and map that refers to it against what it was: `lost` stands first in the
  answer. With something `lost` or `wrong` nothing is saved until `save_anyway: true`. It saves what it changed and never a map.
- **`ue_run_tests`** runs a second engine without graphics unless `in_editor: true`. Join prefixes with `+`.
- **`ue_play`, `ue_run_tests` and `ue_film`** say so when the C++ is newer than what ran. A test run that crashes is an error that
  names the test, not the passes before it; a click waits up to a second for its button.
- **Assets and their sources.** `ue_project_info`, `ue_editor launch`, `ue_film` and `ue_play` say in `assets_old` which assets
  were imported from a file that has changed since. For a glb it compares the asset's own part (its clip, picture or material), once
  Relay has seen both versions of the file: a new clip does not make the textures old. `ue_project_info` says in `sources_old` where the source in this checkout is the
  older one: importing that puts an old version back. Both are read from the files, with no editor. `ue_python` with code that imports waits
  while a program still writes a file Unreal would import, and says in `import_problems` when an older file or half of one went in, or when
  assets of the same file kept their old version, as the clips do beside a mesh that was imported again.
  `ue_model {art}` brings all of a file. A script of the project's own can ask first: `relay unreal-sources Saved/HomeFbx || exit 1`.
- **`ue_assets import`** refuses a file with a column the table doesn't have: the engine would drop it and empty the column.
- **`ue_profile`** measures play in the editor, which is slower than the packaged game.
- **`ue_anim`** with `films` only reads what `ue_film` left, with no editor. Pictures it cuts lie in the second film's folder. With `clips` it keeps the
  good state in `Saved/Relay/Clips/good.json`; a worktree without one uses the main checkout's.
- **`ue_anim`** with a `mesh` reads the clip, not the Animation Blueprint, so IK at run time is not in it. **`ue_anim images`**
  puts temporary actors 500 m above the camera and removes them.
- **`ue_assets audit`** loads assets, up to `limit` a class; `sources` and the references only read the registry.
