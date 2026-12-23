# The `ue_*` tools: how they behave, and what to do when one refuses

Each tool's own description says what it takes. This page is what they don't say.

**No setup.** `ue_editor launch` starts an editor without a window, on a port of this checkout's own, and switches on what the tools need for that run only; nothing in the project changes. 13 to 19 s for a small project [tested]. Two checkouts can each have an editor, if the memory allows it [tested].

**A worktree starts built.** The first `ue_build`, `ue_film` or editor start there takes over the compiled code of the checkout most like it, so only the files that differ are compiled [judgement: not yet timed with the engine]. The project's own build script compiles everything again unless it runs as `relay unreal-view -- bash Tools/build.sh`.

`offscreen: false` opens a window on the person's desktop. Only when they ask for it.

**An editor the person opened by hand** needs Remote Control: `ue_editor check` says what is missing, and with `fix: true` writes it into the project (shared config: ask before you commit that). It listens on port 30010; `UE_REMOTE_CONTROL_URL` names another address.

| It says | Do |
|---|---|
| No editor answers | `ue_editor launch` |
| The editor has another copy of the project open | Launch your own here. Don't work around it: you would save into somebody else's files |
| Being driven by another session | Do offline work (C++, config, `ue_api`), then try again. The lock frees itself after 15 idle minutes, or at once when its owner is gone. Give up yours with `ue_editor release` |
| Waiting for a turn on the machine | Another engine is running and both don't fit. It starts by itself |
| Remote Python is disabled | Only in an editor opened by hand: `ue_editor check` |
| No project here | `project-from-nothing.md` |
| `assets_missing`: only Git LFS placeholders | The files never came: `git lfs install --local; git lfs pull` |
| The C++ is not built in this checkout | `ue_build` once. Unreal doesn't start on modules it has no file for |
| `code`: it ran without the newest C++ | What you just saw or tested was the old code. `ue_build`, then again |
| The editor crashed, with `in your code` | That line is yours: fix it before you start again, or the same call crashes the next one. `ue_log` with `crash: 0` has the stack |
| The editor has not answered within N s | It is still at it. Don't send it again: `ue_editor status` until it answers, then look at what was done |
| The run was cut short in a test | That test crashed. Those before it count, those after it never ran |
| `pawn`: none | The game runs with no body for the player: no PlayerStart, or something in its place. Nothing you press will do anything |
| `assets_old` | The game shows these as they were before their source changed. Import them again, unless somebody else is at them. Listed after an import: it left them out, and each has to be reimported itself (next row) |
| `import_problems`: NOT renewed | The import renewed the mesh and left its old clips, textures or materials. `ue_model {art: <the file>, into: <its folder>}` brings all of it |
| `sources_old`, or `import_problems` with an old version | The source here is older than what the asset was made from. Don't import it: get the newer file from the checkout that made it |
| Quit refused, a package can't be saved | Save it by name, or ask. `force: true` loses the work |

## Which tool
- Several steps on assets that Epic has tools for: one `ue_toolset` list. Loops, conditions, anything odd: one `ue_python` script that prints a summary.
- Before you write C++ against the engine: `ue_api` with the names. It reads the headers on disk and gives signature, include and module, with no editor. Faster and shorter than grep [tested].
- While you write C++: `ue_build` with `files: ["Source/.../Door.cpp"]` compiles only those beside the open editor. It doesn't link, so it proves nothing about the running game. Then `restart_editor: true` once [tested].
- A failed build keeps the old editor and the old game running. Don't film or test it.
- Does the level make sense: `ue_level_actors` with `check: true` finds floating, buried, doubled and empty actors, missing collision and a blocked PlayerStart [tested].
- Does the game work: `ue_play` with `expect`. One call that presses, clicks, measures and judges, without pictures. Ask for a picture only where the look is the question.
- An Art recipe or a `.glb` into the game, again after each change: `ue_model {art, into}`. Read `lost`, `wrong` and `failed` first; what is `lost` goes in your report. Materials are instances of `/Game/Relay/M_Art`, or of the parent in `material`. What the recipe's `material()` calls sheer, glass, cut, soft, coated or sheened is of `M_Art_Sheer`, `_Glass`, `_Leaf`, `_Skin` (with a profile `SSP_<name>`), `_Coat` or `_Cloth`, so don't make a veil or a glow by hand; a mesh with a sheer or glass part has no Nanite [tested in 5.8 and 5.9]; a slot the file only names gets the project's own of that name (`materials: {"Oak": "/Game/..."}` when there are several). `skeleton` puts a body on one the project has. In 5.9 a figure brings its ragdoll as its Physics Asset, and what you change in it stays; land made with `terrain(name="Vale")` becomes a Landscape in the open level with `landscape: true` or the project's material: sculpt in an edit layer above the lowest, and save the level yourself [tested in 5.9].
- A mesh or clip is done: `ue_model {asset}` shows it on Relay's Design tab with its materials and clips, 1 s for a crab of 56,134 triangles and six clips, and up to 13 s the first time many materials are baked [tested]. Do it after the materials and the clips are right: it shows the asset as it is now. `blender_to_unreal` does it by itself.
- A simple prop (furniture, crates, signs): draw it as a `<model>` in Design, where the person can turn it and change it, then `ue_model {design: "relay:design/12/stool", into: "/Game/Props"}`. Later only `{design}`. It says under `kept` what it left as somebody changed it. When it refuses because the mesh was edited, ask the person first; don't pass `replace` on your own [tested].
- `ue_log` without arguments gives each error and warning once, with its count.
- The pictures of `ue_screenshot`, `ue_play` and `ue_anim images` stay where the answer's `file` says, the last 40 calls' worth. Copy the ones a person should see to a folder of their own.
- `ue_screenshot` shows the light as the editor's viewport does (exposure and bounce light settled, shaders compiled) [tested]. Judge the mood of the game itself in `ue_play`, by the player's camera: what is set on that camera is not in a free one.
