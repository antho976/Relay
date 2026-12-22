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
   `ue_log` with `filter` `could not be loaded|cannot open shared object|undefined symbol|dlopen failed`: nothing.
6. **A crash or `ensure` names the worktree's files**, not the main checkout's.
7. **Two at once:** `ue_build` in two worktrees at the same moment. Both end with success; note whether
   the second waited for the first (UnrealBuildTool's own lock). A build of a worktree keeps UnrealBuildTool's logs in
   the worktree's `.relay/unreal-tool/`, not in `~/.config/Epic/UnrealBuildTool`.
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
   (`seconds`); the first may be a whole build, when the file was never compiled by itself (`note` says `built`).
6. **It counts for the build:** after step 5, `ue_build {"restart_editor": true}` says `compiled: 0`.
7. **A mistake costs nothing:** take the `;` out of `PrimaryActorTick.bCanEverTick = true;`, both ways (`UE_LOG` compiles without
   one). Each names the line, and the editor is still there. Put right, `files` succeeds again in the same time.
8. **UnrealBuildTool's own start,** to see what is left to save: `cd $G; time bash ~/Applications/UE_5.9.0/Engine/Build/BatchFiles/Linux/Build.sh GameTestEditor Linux Development -Project=$G/GameTest.uproject`
   with nothing to do, and once more with `-NoUBA`.
9. Take your own lines out of `GTEnemy.cpp` again and look at `git -C $G diff`: it is as it was before.

## 3. Assets and their sources (D185)

1. **It reads real assets:** `cd $G; time relay unreal-sources | head -20`, twice. The first line says how many sources it compared,
   and how many assets recorded nothing to compare by (font faces do).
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

Sections 6 and 7 need no window, nobody playing, and no worktree that was there before. They run in `$B` of "The second run", which is built and holds the game's `dev`:
its editor closed, and with every line of that run taken out again (`git -C $B status` is clean). On another day, make and build a worktree as its step 1 does.

```fish
set G ~/dev3/game-test; set B $G/.relay/worktrees/retest-b; set D $B/Saved/Relay/Film/dinner
cd $B; python3 -c "import numpy"           # step 4 needs it; without it, leave step 4 out
```

Every call below is a call of the `relay unreal-mcp` tools from `$B`. The dinner starts by itself about a second into the game:

`ue_film {"name": "dinner", "from_s": 3, "to_s": 23, "extra_args": ["-dpcvars=gt.Scene=3,gt.Film=1,gt.PoseLog=1"]}`

The first film may take minutes while Unreal prepares its shaders. It writes `$D/`.

1. **It films:** `film.mp4` is 20 s long with sound (`ffprobe -v error -show_entries stream=codec_type,duration $D/film.mp4`),
   `notes` holds nothing about hands, things or a failed look, and `people` names `Mara` and `Lily`, not `GTPerson_…`.
2. **The findings are true:** take the first five lines. Each gives a second of the game; the film begins at 3, so for one at 7.4 s
   `ffmpeg -v error -ss 4.4 -i $D/film.mp4 -frames:v 1 /tmp/f.png`, and look: the thing is there, on the part it names, and the way
   out is right. A false one is worth more than a true one: send its line and the frame.
3. **Nothing big is missed:** a picture every half second, in one:
   `ffmpeg -v error -i $D/film.mp4 -vf "fps=2,scale=480:-1,tile=5x8" -frames:v 1 /tmp/sheet.png`. What you see there and it does not say is a
   finding for this list. How it moves is for antho's eye: keep `film.mp4`.
4. **Resting hands:** the same run wrote `$B/Saved/poses.csv`, and `python3 $B/Art/Animation/seen.py $B/Saved/poses.csv --from 3 --to 23` says how high each waiting
   wrist lies over the table. The film's own heights: `python3 -c "import json,sys,statistics as t; [print(n,b,round(t.median(x[0] for x in g if x),1)) for n,p in json.load(open(sys.argv[1]))['people'].items() for b,g in p['gap'].items() if b.startswith('hand') and any(g)]" $D/joints.json`.
   The two are within about 1 cm for a hand that waits most of the time.
5. **What the look costs:** `python3 -c "import json,sys; d=json.load(open(sys.argv[1])); print(1000*d['looked_s']/len(d['camera']), 'ms a frame')" $D/joints.json`.
   Over 10 is too much.
6. **Faces:** `people` says `face curves` for all three. None means that `get_all_curve_names` is another name in 5.9.
7. **A hand that nothing is near** is skipped, and skipping loses nothing: the same film with a wider look, no rebuild. The server reads
   `RELAY_FILM_NEAR` when it starts, so start it anew with `env RELAY_FILM_NEAR=60 relay unreal-mcp` and film as `"name": "dinner-near"`. The same `clip` lines come.

## 7. Two versions, faces, and every clip (D188)

In `$B`, as in section 6. Films `a`, `b` and `c` are this call with another `name`:

`ue_film {"name": "a", "from_s": 3, "to_s": 13, "extra_args": ["-dpcvars=gt.Scene=3,gt.Film=1"]}`

1. **The same film twice:** `a`, then `b`, nothing changed between. `ue_anim {"films": ["a", "b"]}` says `nothing by more than 0.5 cm`. If it lists people, the
   game is not the same twice: send the lines, they say how much noise a comparison must allow.
2. **A change of known size is found:** lift Mara by 3 cm, build, film `c`, compare.

   ```fish
   sed -i 's/{ Person(EGTWho::Mara), 0.0 }/{ Person(EGTWho::Mara), 3.0 }/' $B/Source/GameTest/GTScene.cpp; git -C $B diff --stat      # 1 file, 1 line
   ```
   `ue_build` with nothing else says `compiled` is not 0. Then
   `ue_anim {"films": ["a", "c"]}`: the first line is `Mara, the whole person: 3.0 cm`, nobody else is listed beyond step 1's noise, and her hands that lay on the table are among the new findings.
3. **The picture is right:** the same with `"person": "Mara", "part": "face"`. It names a picture: `a` left, `c` right, both faces whole, in the middle, at the same second.
4. **Faces:** `ue_anim {"films": ["a"], "faces": true}` has a line for each spoken line, at the seconds it is heard. For two of the `face` findings look at the frame, as in section 6, step 2.
5. **Every clip:** `git -C $B checkout -- Source`, `ue_editor launch`, then `ue_anim {"clips": "/Game/Characters"}`: note `clips` and the seconds it took. A second call says `posed_now: 0`.
   Then one clip as it was some commits ago, and a fresh editor, since the open one keeps the clip it has read:

   ```fish
   git -C $B checkout b8e571c -- Content/Characters/Mara/Anims/Acts/DinnerTalk.uasset; ls -l $B/Content/Characters/Mara/Anims/Acts/DinnerTalk.uasset    # about 620 kB, not 130 bytes
   ```
   `ue_editor quit`, `ue_editor launch` and the same `ue_anim` call: `posed_now: 1`, and `moved` names `DinnerTalk` and nothing else.
6. **Clean up:** `ue_editor quit`; `git -C $B checkout HEAD -- .`. Then the last step of the second run.

## 8. A script and its rough film (D189)

No engine for the first two.

1. **A rough film:** `relay story cut Story/dinner.story` in the game, with a script made from the lines of the dinner. It ends in seconds with a film you can play.
   If its last line says `murmurs`, `sudo pacman -S espeak-ng` gives it voices.
2. **Its takes:** with `takes: Art/Voice/takes` the lengths are those of the game. Compare the film's length with the acted scene's.
3. **The table:** add `FStoryLine` from the skill to the game's code, make a Data Table of it, `ue_assets import` with the `.csv`. The answer has no `defaults`, and `ue_assets export` gives the same words back.

## The second run

The first run (21 December 2026, Unreal 5.9.0) found seven faults. This tries what was changed for them, and what those changes could have
broken. It takes the real repository: its main checkout holds nothing, which the first run did not try. Nothing here touches a worktree that is
already there, and step 1 proves it.

```fish
set G ~/dev3/game-test; set A $G/.relay/worktrees/retest-a; set B $G/.relay/worktrees/retest-b
set R ~/dev3/RelayV4/.claude/worktrees/pctest-unreal      # as the first run left it
git -C $R fetch origin; git -C $R checkout --detach origin/claude/story-script      # holds everything
cd $R; cargo build --release -p relay-cli; fish_add_path --path --move $R/target/release
function there; for w in (git -C $G worktree list --porcelain | string replace -rf '^worktree ' ''); echo $w (git --no-optional-locks -C $w status --porcelain 2>/dev/null | md5sum) (stat -c %Y $w/Binaries/Linux/*.modules $w/Intermediate/Build 2>/dev/null); end; end
there > /tmp/there-before
```

`$F` is `Source/GameTest/GTEnemy.cpp`. The tools are asked through `relay unreal-mcp` in the worktree named.

1. **The real layout.** `git -C $G worktree add --detach $A origin/dev`, and `$B` the same.
   - `cd $A; time relay unreal-view -- bash Tools/build.sh` ends with `Result: Succeeded`. It has nothing to start from and compiles
     the whole game once, unless it says `started from the build of …`.
   - `cd $B`, one line added to `$F`, `ue_build {}`: `seeded` names `retest-a`, and `compiled` is 1.
   - `ue_editor launch` in `$B` answers, and `ue_log` with `could not be loaded|cannot open shared object|undefined symbol|dlopen failed` finds
     nothing. The library was linked for a folder that is not there.
2. **Two at once,** four rounds: a line added to `$F` in both, `ue_build {}` in both at the same moment (the editor closed). All eight succeed with
   `compiled: 1`; note the seconds of each, they say whether the second waited. A fifth round with `relay unreal-view -- bash Tools/build.sh` in `$A` beside
   `ue_build {}` in `$B`.
3. **A quick edit.** In `$B`, three times with no pause: add a line to `$F`, `ue_build {}`. Each says `compiled: 1`.
4. **One file,** with the editor of `$B` open. `ue_build {"files": ["Source/GameTest/GTEnemy.cpp"]}` each time, note `seconds`:
   - a line changed, twice: success, about 2 s;
   - the `;` taken out of `PrimaryActorTick.bCanEverTick = true;`: one error, that line, about 2 s, nothing about `USkeletalMesh`;
   - put right: success, about 2 s. Then `ue_build {"restart_editor": true}`: success;
   - a new file `Source/GameTest/Retest.cpp` with `#include "CoreMinimal.h"` in it, named in `files`: `note` starts with `built`, the editor is still the same
     process, and `ls $B/Binaries/Linux | grep -E -- '-[0-9]{4}\.so'` finds nothing. Delete the file.
5. **A crash with no window.** `checkf(false, TEXT("retest"));` in the constructor in `$F`, `ue_build {"restart_editor": true}`, then `ue_log {"crash": 0}`:
   its `error` has `retest`, and `in_your_code` names `$B`'s `GTEnemy.cpp`. Take the line out and build again.
6. **Fonts.** `cd $B; relay unreal-sources`: neither font is named, and the first line says that 2 assets recorded neither time nor content. With the
   editor open, `ue_assets` with `action: audit`, `checks: ["sources"]` says `sources_untold: 2`.
7. **Tests with no editor end when they end.** The editor closed and `pgrep -f UnrealTraceServer` empty (say so if it is not),
   `ue_run_tests {"filter": "System.Core.Math"}` in `$B`: note the seconds. Before, it waited for its half hour.
8. **The scored tasks.** `pgrep -f UnrealTraceServer` empty again, then in `$R`: `python3 bench/unreal/unreal.py setup --at ~/unreal-bench` ends by itself in about
   30 s, and `validate` says `ok` six times.
9. **Sections 6 and 7,** in `$B`, now: it is built and has the game's `dev`.
10. **Nothing else was touched.** First keep the film for antho: `cp $B/Saved/Relay/Film/dinner/film.mp4 ~/relay-dinner.mp4`. Then `git -C $G worktree remove --force $A`, `$B` too, `rm -r ~/unreal-bench`, then `there | diff /tmp/there-before -` says nothing.
