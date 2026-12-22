# To try on a PC with Unreal

What was built without an engine, in the order to try it. Commands are for Fish. Each line says what to
see; anything else is a finding for the thread that made it.

```fish
set G ~/path/to/game-test        # the main checkout
set W $G/.relay/worktrees/ue-try
```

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

## 3. Assets and their sources (D185)

1. **It reads real assets:** `cd $G; time relay unreal-sources | head -20`, twice. The first line says how many sources it compared.
2. **The editor agrees:** `ue_assets` with `action: audit`, `checks: ["sources"]`. Its `sources_compared` plus `sources_not_here` is about the
   sum of the first line's two numbers, and the assets it names are the same. If the first line says 0, send one small imported `.uasset`.
3. **What it names is true:** take one asset it calls old and look at both files' dates.
4. **Half a file is not imported:** `cd $G; mkdir -p Saved/try; sleep 30 > Saved/try/a.fbx &`, then `ue_python` with
   `import unreal; t = unreal.AssetImportTask()`. It waits 20 s and says who writes the file. `rm -r $G/Saved/try` after.
5. **An import still works:** run one of the game's import scripts through `ue_python`: same result as ever, no `import_problems`.
