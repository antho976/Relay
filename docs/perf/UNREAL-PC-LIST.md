# To try on a PC with Unreal

What was built without an engine, in the order to try it. Commands are for Fish. Each line says what to
see; anything else is a finding for the thread that made it.

```fish
set G ~/path/to/game-test        # the main checkout
set W $G/.relay/worktrees/ue-try
set R ~/path/to/relay            # until the pull requests are merged, their last branch holds them all:
git -C $R fetch origin; git -C $R worktree add $R/../relay-unreal origin/claude/story-script
cd $R/../relay-unreal; cargo build --release -p relay-cli
fish_add_path --path --move $PWD/target/release; relay unreal-sources --help
```

Sections 1 to 4 need no window of Relay's: a Claude Code session on the PC can run them, with the tools as an MCP
server of its own (`cd $G; claude mcp add unreal -- relay unreal-mcp`, and `claude mcp remove unreal` after). Section 5 needs a
chat in Relay. Sections 1 to 3 build and start the editor; nobody plays meanwhile.

## 1. Worktrees (D183)

1. **The main checkout is built:** `cd $G; bash Tools/build.sh` ends with `Result: Succeeded`.
2. **A worktree in a second:** start a chat on a new worktree in the game's project, or by hand
   `git -C $G worktree add -b ue-try $W dev` (by hand it is slow, as before). `git -C $W status` is clean and
   `du -sh $W/Content` shows real sizes.
3. **It starts built:** `cd $W; echo "// try" >> Source/GameTest/GTEnemy.cpp; time relay unreal-view -- bash Tools/build.sh -verbose | tee /tmp/seeded.log`
   says `started from the build of …` and compiles **one** file. If it compiles all 32, keep
   `/tmp/seeded.log`: UnrealBuildTool says there why each action is outdated.
4. **The main checkout was not touched:** `cd $G; bash Tools/build.sh` has nothing to compile, and
   `git -C $G status` is as it was.
5. **Its editor starts on that build:** in a chat in the worktree, `ue_editor launch`, then
   `ue_log` with `filter` `dlopen|LoadLibrary|could not be loaded`: nothing.
6. **A crash or `ensure` names the worktree's files**, not the main checkout's.
7. **Two at once:** `ue_build` in two worktrees at the same moment. Both end with success; note whether
   the second waited for the first (UnrealBuildTool's own lock).
8. Clean up: `git -C $G worktree remove --force $W; git -C $G branch -D ue-try`.

## 2. The C++ loop (D184)

In a chat of the game's project (main checkout), or in Claude Code there. One small `.cpp` to change: `Source/GameTest/GTEnemy.cpp`.

1. **The loop:** `ue_editor launch`, change a line, `ue_build {"restart_editor": true}`, three times. Each ends with
   `success` and `timing`. Then `tail -3 $G/Saved/Relay/loop.jsonl` and note build, quit and start.
2. **No hot-reload module:** `ls $G/Binaries/Linux/ | grep -E -- '-[0-9]{4}\.so'` finds nothing, and the answer had no `warnings`.
3. **The new code runs:** the change shows in the editor (a changed `UE_LOG` line in `ue_log` is enough).
4. **The open editor doesn't mind:** `ue_log` with `filter` `HotReload|Reload|Signal|Assertion` after a build shows no
   reload and no crash between the build and the quit.
5. **One file:** change a line, `ue_build {"files": ["Source/GameTest/GTEnemy.cpp"]}`, twice. The second takes the compiler's own time
   (`seconds`); the first may ask UnrealBuildTool, which compiles the file alone for the first time.
6. **It counts for the build:** after step 5, `ue_build {"restart_editor": true}` says `compiled: 0`.
7. **A mistake costs nothing:** take a `;` out, both ways. Each names the line, and the editor is still there.
8. **UnrealBuildTool's own start,** to see what is left to save: `cd $G; time bash ~/Applications/UE_5.9.0/Engine/Build/BatchFiles/Linux/Build.sh GameTestEditor Linux Development -Project=$G/GameTest.uproject`
   with nothing to do, and once more with `-NoUBA`.
9. Take your own lines out of `GTEnemy.cpp` again and look at `git -C $G diff`: it is as it was before.

## 3. Assets and their sources (D185)

1. **It reads real assets:** `cd $G; time relay unreal-sources | head -20`, twice. The first line says how many sources it compared.
2. **The editor agrees:** `ue_assets` with `action: audit`, `checks: ["sources"]`. Its `sources_compared` plus `sources_not_here` is about the
   sum of the first line's two numbers, and the assets it names are the same. If the first line says 0, send one small imported `.uasset`.
3. **What it names is true:** take one asset it calls old and look at both files' dates.
4. **Half a file is not imported:** `cd $G; mkdir -p Saved/try; sleep 30 > Saved/try/a.fbx &`, then `ue_python` with
   `import unreal; t = unreal.AssetImportTask()`. It waits 20 s and says who writes the file. `rm -r $G/Saved/try` after.
5. **An import still works:** run one of the game's import scripts through `ue_python`: same result as ever, no `import_problems`.

## 4. The scored tasks (`bench/unreal`)

```fish
cd $R/../relay-unreal
set B bench/unreal/unreal.py
```

1. **The game builds and gets its assets:** `python3 $B setup --at ~/unreal-bench` ends with `ready in …`. No C++ of it was compiled before this;
   a compile error is a fault in `bench/unreal/fixture`.
2. **Every check is proven:** `python3 $B validate --at ~/unreal-bench` says `ok` six times. No agent, no usage. For one that says `BAD`, the three lines under it say which part.
3. **What a run would be:** `python3 $B run --at ~/unreal-bench --out ~/unreal-bench/rows.jsonl --offline` starts nothing.
4. **A pilot, only when you say so, it spends usage:** the same with `--go`, from your own terminal and not inside an agent. Three tasks, one run each.

## 5. A drawn screen as a widget (D186)

In a chat of the game's project with Relay's Design tab.

1. **Draw one:** ask for "a title screen, 1920 by 1080: a column with a play button and a quit button, a health bar top left pinned there, a gear icon top right pinned
   right". Look at it, then `ue_model {"design": "<its link>", "into": "/Game/RelayTry"}`. It ends with `saved: true`. An error names the call
   that Unreal refused: send that line.
2. **It looks like the drawing:** `differs` under 5 %, or the picture it sends says why.
3. **It is a real widget:** `ue_play` with `"input": [{"at": 1, "click": "Play"}]`, once it is on screen (`toolsets.md` has the four lines), and a wider window: the gear stays in its corner.
4. **A second time:** add a text in the widget by hand, change a colour and one word in the design, call `ue_model` with only `design`. The change is there and your text too.
5. Delete `/Game/RelayTry`.

## 6. What a film says is wrong (D187)

In a chat of the game's project, or Claude Code there. Film the dinner, as the project's film script starts it, with `ue_film`, about 20 s of it.

1. **It films as before:** `film.mp4` plays with sound, and `notes` holds nothing about hands, things or a failed look.
2. **The findings are true:** take the first five lines. Open the film at each one's second: the thing is there, on the part it names, and the way out is
   right. A false one is worth more than a true one: send its line and the frame.
3. **Nothing big is missed:** watch the film once. What you see and it does not say is a finding for this list.
4. **Resting hands:** the project's own `seen.py` over the same seconds (`gt.PoseLog=1`) gives nearly the same height of the wrist over the table.
5. **What the look costs:** `python3 -c "import json,sys; d=json.load(open(sys.argv[1])); print(d['looked_s'], len(d['camera']))" <folder>/joints.json`:
   seconds spent looking and frames. Over 10 ms a frame is too much.
6. **Faces:** `people` says `face curves` for the three. None means that `get_all_curve_names` is another name in 5.9.
7. **A hand that nothing is near** is skipped: film once with `NEAR = 60.0` in `film_record.py`. The same `clip` lines come.

## 7. Two versions, faces, and every clip (D188)

1. **The same film twice:** film the same 10 s two times with no change, then `ue_anim {"films": ["a", "b"]}`. It should say `nothing by more than 0.5 cm`. If it lists people,
   the game is not the same twice: send the lines, they say how much noise a comparison must allow.
2. **A change is found:** lower one hand by 3 cm in the game, film again, compare. That hand is the first line, with about 3 cm.
3. **The picture is right:** add `"person": "Mara", "part": "face"`: both faces whole, in the middle, at the same second.
4. **Faces:** `ue_anim {"films": ["a"], "faces": true}` has a line for each spoken line, at the seconds it is heard. The `face` findings of the film are true to your eye.
5. **Every clip:** `time` a first `ue_anim {"clips": "/Game/Characters"}`: note clips and seconds. A second call says `posed_now: 0`. Import one clip again with a
   small change: only that one is listed.

## 8. A script and its rough film (D189)

No engine for the first two.

1. **A rough film:** `relay story cut Story/dinner.story` in the game, with a script made from the lines of the dinner. It ends in seconds with a film you can play.
   If its last line says `murmurs`, `sudo pacman -S espeak-ng` gives it voices.
2. **Its takes:** with `takes: Art/Voice/takes` the lengths are those of the game. Compare the film's length with the acted scene's.
3. **The table:** add `FStoryLine` from the skill to the game's code, make a Data Table of it, `ue_assets import` with the `.csv`. The answer has no `defaults`, and `ue_assets export` gives the same words back.
