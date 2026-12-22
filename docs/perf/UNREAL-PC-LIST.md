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
