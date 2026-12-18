---
name: unreal-pipeline
description: Working on an Unreal project as an agent - the editor off-screen, scripting assets and maps, builds, tests, packaging, crashes and logs, git with binary assets. Load before the first editor start or build, before changing a .uasset or .umap, when something crashes or will not compile, before a commit with assets, and before reporting work as done.
---

# Working on an Unreal game without a screen

Tags: [tested] seen in our project, [source] read in the 5.9 source, [judgement] our opinion.

## The tools for this

Load them with ToolSearch: `select:mcp__unreal__ue_project_info,mcp__unreal__ue_editor,mcp__unreal__ue_build,mcp__unreal__ue_api,mcp__unreal__ue_log,mcp__unreal__ue_python,mcp__unreal__ue_toolset,mcp__unreal__ue_play`.
`ue_project_info`: engine, modules, maps; `ue_editor launch`: an editor without a window; `ue_build`: build; `files` compiles single files beside the editor; `ue_api`: what a C++ type or function takes, its include and module; `ue_log`: each error once; `ue_python`: Python in the editor; `ue_toolset`: Epic's 2,348 editor tools; `ue_play`: play with keys, clicks and checks.

The others, loaded the same way when you need them: `ue_level_actors` (what stands where; `check: true` finds faults); `ue_assets find` (find assets); `ue_assets refs` (who uses it); `ue_screenshot` (a picture from any place); `ue_film` (a film with sound, every joint, freezes and jumps); `ue_anim` (measure a pose or clip); `ue_anim images` (pictures of a clip); `ue_python console` (one command); `ue_model` (a model in the game and on Relay's Design tab, both ways); `ue_profile` (frame, game, draw and GPU times); `ue_run_tests` (automation tests); `ue_log crash` (the last crash); `ue_assets export/import` (tables to CSV and back); `ue_assets blueprint` (read many Blueprints); `ue_assets audit` (bad textures, meshes and references); `ue_editor check` (repair an editor opened by hand); `ue_editor status` (who has the editor); `ue_editor quit` (save and close it); `ue_editor release` (give it up).

## Which page to read

| You are about to | Read |
|---|---|
| Start a game from nothing, or give a Blueprint project C++ | `reference/project-from-nothing.md` (`scripts/new_project.py`) |
| Change assets or a map with a script | `reference/editor-python.md`, then copy from `python-recipes.md` or `python-level-recipes.md` |
| Make or change Blueprints, widgets, materials, effects, trees, levels with Epic's tools | `reference/engine-tools.md` |
| Choose between the `ue_*` tools, or one refuses | `reference/relay-bridge.md` |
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
| Compile | `ue_build`: `files` while you write, then `restart_editor: true` once | No Live Coding on Linux. Only a full build's `Result: Succeeded` counts |
| Change assets or maps | `ue_editor launch`, then `ue_toolset` or `ue_python` | Off-screen, and you can look at the result |
| Import many files | `UnrealEditor-Cmd ... -run=pythonscript -script=... -nullrhi` | No graphics memory. Not for anything that renders, captures or compiles shaders you need to see |
| Play or film | `ue_film`, or `UnrealEditor ... -game -RenderOffscreen` | Closer to the real game than play-in-editor, 5 to 7 GB on the card |
| Judge speed, missing assets, materials | The packaged game | Only the cook shows what was forgotten |

`ue_editor launch` needs no settings in the project, waits its turn on the machine, opens no window and gives every checkout an editor of its own. Your own launch scripts: take away `DISPLAY` and `WAYLAND_DISPLAY` (`env -u`, with `SDL_VIDEODRIVER=dummy` and `-RenderOffscreen`), so that a mistake can't open a window on the person's desktop. [tested]

5.9 has 2,348 editor tools of Epic's for agents. `ue_toolset` finds, explains and calls them in that same editor. Look there before you send a person click-by-click steps for a graph.

## The loop
1. **Look at the state before you change it**: a picture or a number you can compare with.
2. Change. Compile. Read the result line, not the last line.
3. Run the quick check: `ue_play` with `expect`, `ue_level_actors` with `check`. Then look at the real place with the real camera, at full size.
4. Run the long test (a robot plays the whole thing) when you touched code that several places use.
5. Rebase, check again if others changed code, push. Say what was tested and what was not.

Join steps with `&&`. With `;` a failed build gets filmed or pushed. Both happened. [tested]

## One machine, several sessions
- An engine takes 8 to 10 GB of memory and about 5.2 GB on the card, a close-up of people up to 6.7 GB. [tested]
- Use a queue that lets two run only when both fit. Count what the running one **will** take, not what it takes now: an idle editor grows when it loads a level.
- First come, first served, but someone who waits for more than there is must not block the line. Ours stood still for two hours.
- The tools use one port per checkout and refuse an editor with another copy of the project. A script of your own has to check the same: a session once could have saved into another one's files.
- A run of more than a few minutes from your own shell (a film, a cook, a robot playing a level) starts with `relay turn --background --expect 40m --memory 10 --gpu 6 --for "the film" -- <command>`. Claude Code ends its own background commands after a while, and a 30-minute film was killed halfway that way; this one runs outside them. It answers at once with its output file, waits for room as any turn does, and Relay tells you when it ends.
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
| You imported half a file | Another agent was still writing it. Write into a draft folder and rename when it is complete: a rename is one step, a copy isn't. `ue_assets audit` with `checks: ["sources"]` lists assets whose source file changed after the import [tested] |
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

## Before you say "done"
- [ ] The build line says `Result: Succeeded` after the last change. For a change to modules, build the game target too, not only the editor.
- [ ] The log of the run has no `Fatal error`, `Assertion failed`, `Out Of Memory`, and no new `Error` from your files.
- [ ] Movement was looked at in frames a tenth of a second apart, not only at the ends.
- [ ] Pictures of faces, hands and things he holds were looked at in full size.
- [ ] Speed was measured in the package, or you say it was not.
- [ ] `git status` shows only files you meant to change, new assets are in LFS, and a move went in together with everything that refers to it.
- [ ] Your engines are stopped and the turn is free.
- [ ] The report says what was seen working, what was only compiled, and what nobody tried.

