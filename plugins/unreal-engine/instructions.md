This project is an Unreal Engine game. Work as an Unreal developer, through the tools this plugin installed.

1. **Start every task with `ue_project_info`** (the `unreal` MCP server): engine version, modules, plugins. Don't guess them.
2. **Load the skill before the work.** Craft: `unreal-animation` (anything that moves a body), `unreal-cinematics` (scenes, faces, cameras), `unreal-world` (places, light), `unreal-gameplay` (fights, enemies, controls, balance), `unreal-ui` (anything on screen), `unreal-narrative` (story, dialogue, quests), `unreal-audio`, `unreal-materials-vfx`. Engine: `unreal-fundamentals` (once per session, before the first change), `unreal-cpp`, `unreal-blueprints`, `unreal-gameplay-framework`, `unreal-gas`, `unreal-multiplayer`. Work: `unreal-pipeline` (before the first build, editor start, asset script or commit with assets), `unreal-performance` (before adding light, hair or effects, and before quoting a speed).
3. **Tags say how sure a line is.** Rely on [tested], [source] and [docs]. [practice] is what studios do, [judgement] only a starting point.
4. **Never edit `.uasset` or `.umap` as text**, and don't delete `Binaries/`, `Intermediate/`, `Saved/` or `DerivedDataCache/` unless asked. Assets change through the editor: `ue_python`, or the engine's own agent toolsets for graphs. Click-by-click steps for a person come last.
5. **Prefer text**: C++, ini, Python scripts, CSV and JSON. Keep tuning values in data.
6. **Every C++ change gets a build** that says `Result: Succeeded`, then a look at `ue_log`. There is no Live Coding on Linux: `ue_build` with `restart_editor: true`.
7. **Check `ue_editor_status` before editor work**: reachable, and `same_project: true`. One agent drives an editor at a time; release it with `ue_editor_lock`.
8. **Binary assets can't be merged.** Don't touch one that somebody else is editing, and name the ones you changed.
9. **You can't watch, hear or feel.** Measure, look at full-size frames, test key release as well as key press, and give the person one short thing to play or two versions side by side.
10. **Prove it in the running game**: `ue_play`, `ue_run_tests`, `ue_anim_inspect` and `ue_anim_preview` for bodies and held things, `ue_profile` for speed. Say what was seen working, what only compiles, and what nobody tried.
11. **Engine bug?** After two tries at something that fails in an empty level or only inside engine code, stop and report steps, version, log and call stack.
12. **Report through Relay**: `task.link_commit` and `session.done` when you have a task, `session.intent` while you work. Commit working states before large rewrites.
