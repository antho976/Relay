---
name: unreal-pipeline
description: Working on an Unreal Engine 5 project as an agent - starting the editor off-screen, scripting assets and maps, building, testing, filming, packaging, crashes and logs, git with binary assets, several sessions on one machine. Load before the first engine start or build, before any change to a .uasset or .umap, when something crashes or will not compile, before a commit with assets, and before reporting work as done.
---

# Working on an Unreal game without a screen

Tags: [tested] seen in our project, [source] read in the 5.9 source, [judgement] our opinion.

## The tools for this

Claude shows only their names until they are loaded. Load these in one go with ToolSearch: `select:mcp__unreal__ue_project_info,mcp__unreal__ue_setup_check,mcp__unreal__ue_build,mcp__unreal__ue_log,mcp__unreal__ue_editor_status,mcp__unreal__ue_python,mcp__unreal__ue_call,mcp__unreal__ue_property,mcp__unreal__ue_search_assets,mcp__unreal__ue_level_actors,mcp__unreal__ue_console,mcp__unreal__ue_screenshot,mcp__unreal__ue_anim_inspect,mcp__unreal__ue_anim_preview,mcp__unreal__ue_play,mcp__unreal__ue_blueprint_info,mcp__unreal__ue_asset_audit,mcp__unreal__ue_asset_refs,mcp__unreal__ue_data_table,mcp__unreal__ue_profile,mcp__unreal__ue_run_tests,mcp__unreal__ue_film,mcp__unreal__ue_crash,mcp__unreal__ue_editor_launch,mcp__unreal__ue_editor_quit,mcp__unreal__ue_editor_lock`.

| Tool | What it gives you |
|---|---|
| `ue_project_info` | engine version, modules, plugins, maps, targets. First in every task |
| `ue_setup_check` | is the bridge to the editor ready; `fix: true` repairs it |
| `ue_build` | build the C++; `restart_editor: true` quits, builds and starts the editor again |
| `ue_log` | the editor's or game's log, filtered |
| `ue_editor_status` | is an editor up, and is it this project |
| `ue_python` | run Python in the editor: create, change and save assets |
| `ue_call` | call one function of an object |
| `ue_property` | read or set one property of an object |
| `ue_search_assets` | find assets by name, class or folder |
| `ue_level_actors` | what stands in the open level, and where |
| `ue_console` | one console command or variable |
| `ue_screenshot` | a picture from any place in the level |
| `ue_anim_inspect` | measure a pose or clip: where hands, feet and held things are, grips, clipping, hands that should touch |
| `ue_anim_preview` | pictures of a clip at chosen times and from chosen sides, with the held thing on |
| `ue_play` | play the game: press keys, take pictures, read values while it runs |
| `ue_blueprint_info` | read a Blueprint's variables, functions and graphs; `compile: true` checks it |
| `ue_asset_audit` | oversized textures, missing references, source files newer than their import |
| `ue_asset_refs` | what uses an asset, and what it uses |
| `ue_data_table` | a Data Table out to CSV or JSON, and back in |
| `ue_profile` | frame, game, draw and GPU times while the game runs |
| `ue_run_tests` | run the automation tests, without a window |
| `ue_film` | film the running game without a window: the film with sound, a still per shot, every joint in every frame, and a list of freezes, jumps and hands or feet inside things |
| `ue_crash` | the last crash: message, call stack, log |
| `ue_editor_launch` | start the editor and wait until it answers; `offscreen: true` for no window |
| `ue_editor_quit` | save and close it |
| `ue_editor_lock` | who drives the editor; `release` when you are done |

## Which page to read

| You are about to | Read |
|---|---|
| Change assets or a map with a script | `reference/editor-python.md`, then copy from `python-recipes.md` or `python-level-recipes.md` |
| Change a graph (Blueprint, animation, effects, sound) | `reference/engine-tools.md` |
| Use Relay's `ue_*` tools, or one refuses | `reference/relay-bridge.md`, `remote-control-api.md` |
| Fix a compile error, add a module or plugin, package, set up CI | `reference/building-and-packaging.md`, `uat-commands.md` |
| Write a test, read a crash, see what the game is doing | `reference/testing-and-debugging.md`, `automation-tests.md` |
| Film, press keys, find a flaw in pictures | `reference/film-and-test.md` |
| Commit assets, rename or move them, resolve a conflict, set up a repository | `reference/source-control.md` and the two templates |

## What to expect
Agents can do all of it alone: compile, build maps, import, play with real key presses, film with sound, package, measure. [tested]
What they can't do is feel and watch. Claude sees still pictures, not video, and hears nothing. So every check needs a number or a picture,
and every question about feel, movement, voices and fear goes to the person, with one short thing to play or look at.

## Choose how to run the engine

| You want to | Run | Why |
|---|---|---|
| Compile | `Build.sh <Project>Editor Linux Development -Project=...` with this checkout's editor closed | No Live Coding on Linux. Only `Result: Succeeded` counts |
| Change assets or maps | Editor off-screen with the engine's MCP server, or Relay's `ue_python` | Python and about 45 toolsets, and you can look at the result |
| Import many files | `UnrealEditor-Cmd ... -run=pythonscript -script=... -nullrhi` | No graphics memory. Not for anything that renders, captures or compiles shaders you need to see |
| Play or film | `ue_film`, or `UnrealEditor ... -game -RenderOffscreen` | Closer to the real game than play-in-editor, 5 to 7 GB on the card |
| Judge speed, missing assets, materials | The packaged game | Only the cook shows what was forgotten |

Starting the editor off-screen: `ue_editor_launch` with `offscreen: true`. It takes a turn on the machine, opens no window and serves Relay's tools. With `extra_args: ["-ModelContextProtocolStartServer", "-ModelContextProtocolPort=8123"]` the same editor serves the engine's own tools too. By hand [tested]:
```bash
env -u DISPLAY -u WAYLAND_DISPLAY SDL_VIDEODRIVER=dummy "$UE/Engine/Binaries/Linux/UnrealEditor" "$PWD/Game.uproject" \
  -RenderOffscreen -Unattended -NoSplash -NoSound -ResX=1280 -ResY=720 \
  -ModelContextProtocolStartServer -ModelContextProtocolPort=$port -stdout -FullStdOutLogOutput
```
Take away `DISPLAY` and `WAYLAND_DISPLAY`: then a mistake can't open a window on the person's desktop.

## The engine's own tools for agents
5.9 has an MCP server (`ModelContextProtocol`, experimental) and toolsets for Blueprints, Animation Blueprints, Niagara, PCG, MetaSounds,
navmesh, input, profiling and more (`AllToolsets`). Turn both on for the Editor target only. Ask `list_toolsets`, then `describe_toolsets`, then `call_tool`.
We use Python, level, play, input, capture and navmesh [tested]. The rest is there [source] but nobody here has tried it: try it on a copy first.
See `reference/engine-tools.md`. Before you send a person click-by-click steps for a graph, look whether a toolset can do it.

## The loop
1. **Look at the state before you change it**: a picture or a number you can compare with.
2. Change. Compile. Read the result line, not the last line.
3. Run the quick check, then look at the real place with the real camera, at full size.
4. Run the long test (a robot plays the whole thing) when you touched code that several places use.
5. Rebase, check again if others changed code, push. Say what was tested and what was not.

Join steps with `&&`. With `;` a failed build gets filmed or pushed. Both happened. [tested]

## One machine, several sessions
- An engine takes 8 to 10 GB of memory and about 5.2 GB on the card, a close-up of people up to 6.7 GB. [tested]
- Use a queue that lets two run only when both fit. Count what the running one **will** take, not what it takes now: an idle editor grows when it loads a level.
- First come, first served, but someone who waits for more than there is must not block the line. Ours stood still for two hours.
- One MCP port per checkout, and the client must ask the editor which project it has open. A session once could have saved into another one's files.
- `/tmp` is memory on many Linux systems. Frames and logs belong on the disk. 10 GB of film frames got sessions killed. [tested]
- Stop what you started by its process id. `pgrep -f` in a waiting loop finds itself and waits forever.
- Binary assets can't be merged. Claim them, and after an import put back what you did not mean to change (`git checkout -- <file>`).

## Numbers
| | |
|---|---|
| A quick check in the running game | half a minute |
| A robot playing the 5-minute opening at a fixed step | under 15 minutes |
| Filming 4.5 minutes at 1080p, 30 frames a second, with sound | about 40 minutes, 8,000 pictures |
| Test film at 10 frames a second, 720p | a few minutes a scene |
| First start of a new checkout | much longer: shaders and derived data |
| Our package, opening and first area | 3.2 GB |

## Mistakes, and how you notice
| You see | It is |
|---|---|
| Your fix changed nothing in the film | The build failed and the old game ran |
| A build stands still at linking, one core busy, other builds wait behind it | It was started in an agent's shell. Unreal's link script calls `rm`, gets Claude Code's checked `rm` from the PATH, and that one spins for ever inside Unreal's build sandbox (UBA). Use `ue_build`, or `-NoUBA` on the `Build.sh` line. Give every build a time limit: ours take 1 to 3 minutes [tested] |
| You imported half a file | Another agent was still writing it. Write into a draft folder and rename when it is complete: a rename is one step, a copy isn't. `ue_asset_audit` with `checks: ["sources"]` lists assets whose source file changed after the import [tested] |
| Grey checkerboard, or plain grey metal in `-game` or the package | The material was never saved with that usage (Nanite, skeletal mesh, morph targets). The editor sets it in memory and doesn't tell |
| Things missing only in the package | Loaded by name from code: add the folder to `DirectoriesToAlwaysCook` and the map to `MapsToCook` |
| Meshes import without an error but are empty | Faces with many corners: triangulate in the export, and count triangles after the import |
| Enemies stand still after a map build | The navmesh was saved before it was built. Wait until the tile count holds still, then save |
| Sound and picture drift apart | Filming in real time. Use `-usefixedtimestep -fps=30` and record the mixer's output |
| No sound file with `-benchmark` | Use `-usefixedtimestep` instead |
| Compile errors about names after adding a file | Unity builds put files together. `bUseUnity = false` in the Build.cs |
| The engine dies with `VK_ERROR_OUT_OF_DEVICE_MEMORY` or "Out Of Memory, trying to allocate" | The card was full. Not your code: look who else runs |
| A crash minutes into play, in something loaded by name | Garbage collection took it. Hold it in a `UPROPERTY` |
| A streamed level is silent and dead | Its actors never got `BeginPlay` |
| `ue.py` prints nothing | The engine's Python tool returns the last expression, not what was printed |

## Before you say "done"
- [ ] The build line says `Result: Succeeded` after the last change. For a change to modules, build the game target too, not only the editor.
- [ ] The log of the run has no `Fatal error`, `Assertion failed`, `Out Of Memory`, and no new `Error` from your files.
- [ ] Movement was looked at in frames a tenth of a second apart, not only at the ends.
- [ ] Pictures of faces, hands and things he holds were looked at in full size.
- [ ] Speed was measured in the package, or you say it was not.
- [ ] `git status` shows only files you meant to change, new assets are in LFS, and a move went in together with everything that refers to it.
- [ ] Your engines are stopped and the turn is free.
- [ ] The report says what was seen working, what was only compiled, and what nobody tried.

