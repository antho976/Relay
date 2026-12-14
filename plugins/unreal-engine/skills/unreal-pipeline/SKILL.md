---
name: unreal-pipeline
description: Working on an Unreal Engine 5 project as an agent - starting the editor off-screen, scripting assets and maps, building, testing, filming, packaging, crashes and logs, git with binary assets, several sessions on one machine. Load before the first engine start or build, before any change to a .uasset or .umap, when something crashes or will not compile, before a commit with assets, and before reporting work as done.
---

# Working on an Unreal game without a screen

Tags: [tested] seen in our project, [source] read in the 5.9 source, [judgement] our opinion.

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
| Play or film | `UnrealEditor ... -game -RenderOffscreen` | Closer to the real game than play-in-editor, 5 to 7 GB on the card |
| Judge speed, missing assets, materials | The packaged game | Only the cook shows what was forgotten |

Starting the editor off-screen [tested]:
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

