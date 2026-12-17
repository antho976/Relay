# How an agent works on an Unreal game

This is the loop the plugin's instructions and skills teach. It is written for agents; it is also
what a human reviewer should expect to see.

## 1. Orient

1. `ue_project_info` — engine version, modules, targets, maps, whether the project is Blueprint-only.
2. Load `unreal-fundamentals`, then the domain skill(s) for the task.
3. Read the relevant `Source/`, `Config/` and design documents in the repository.
4. `ue_editor_launch` if the task touches assets or levels.

## 2. Decide where the change lives

| The change is… | Do it in |
| --- | --- |
| Rules, systems, data structures, performance-critical code | C++ (`unreal-cpp`) |
| Tunable numbers, content lists, dialogue, loot | Data Assets / Data Tables / Curve Tables, authored as CSV or JSON where possible |
| Wiring, one-off level logic, designer-facing behaviour | Blueprints, created and configured through `ue_python`; graphs as text through `ue_toolset` (`unreal-blueprints`) |
| Asset creation, import, placement, bulk edits | `ue_toolset`, `ue_python` (`unreal-pipeline`) |
| Engine, rendering, input, project settings | `Config/Default*.ini` |

## 3. Change in small, verifiable steps

- C++: look names up with `ue_api`, edit, `ue_build` with `files` while you write, then `restart_editor: true` once.
- Editor: one `ue_toolset` list or `ue_python` script per logical change, the script inside `unreal.ScopedEditorTransaction`,
  ending with an explicit save and a printed summary of what changed.
- Animation, attachments and character interactions: the measure-and-look loop in `unreal-animation`
  (`ue_anim_inspect` numbers, `ue_anim_preview` images) before and after each change.
- Keep the game playable after every step; prefer a greybox that works to a polished piece that
  does not.

## 4. Verify

- Build succeeds; the log has no new errors.
- Automation tests pass where the project has them (`unreal-pipeline`).
- For gameplay and UI: `ue_play` with `input` and `expect` passes; then give the person one short thing to play and what to look for.
- For levels: `ue_level_actors` with `check: true` finds nothing new.
- Say what was seen working, what only compiles, and what nobody tried.
- For animation work: `ue_anim_inspect` passes and the preview images match the design.
- For performance-sensitive work: numbers from the packaged game or `ue_profile`, and say which.

## 5. Hand over

List the text files changed, the binary assets created or modified (they need Git LFS and cannot
be merged), any editor steps left for the human, and what to playtest.
