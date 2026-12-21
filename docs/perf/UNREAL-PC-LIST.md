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
