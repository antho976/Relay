# Python in the editor

How to change assets and maps with scripts. Recipes to copy: `python-recipes.md` (assets) and `python-level-recipes.md` (the open level).

## Python essentials

Everything is in `import unreal`. Python runs on the editor's game thread: while a script
runs, the editor is frozen. Names are snake_case versions of the C++ names (`bCastShadow`
becomes `cast_shadow`, `KismetSystemLibrary` becomes `unreal.SystemLibrary`).

Libraries and subsystems (5.x):
- `unreal.EditorAssetLibrary` - asset CRUD by path: `does_asset_exist`, `load_asset`,
  `list_assets(dir, recursive=True, include_folder=False)`, `duplicate_asset`, `rename_asset`,
  `delete_asset`, `make_directory`, `save_asset`, `save_loaded_asset`, `save_directory`,
  `find_package_referencers_for_asset`, `load_blueprint_class`.
- `unreal.get_editor_subsystem(unreal.EditorActorSubsystem)` - level actors:
  `get_all_level_actors`, `get_selected_level_actors`, `set_selected_level_actors`,
  `spawn_actor_from_class`, `spawn_actor_from_object`, `destroy_actor`, `duplicate_actor`.
- `unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)` - `load_level`, `new_level`,
  `save_current_level`, `save_all_dirty_levels`, `is_in_play_in_editor`, `editor_request_end_play`.
- `unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)` - `get_editor_world`,
  `get_level_viewport_camera_info`, `set_level_viewport_camera_info`.
- `unreal.AssetToolsHelpers.get_asset_tools()` - `create_asset(name, package_path, class, factory)`,
  `import_asset_tasks`, `rename_assets`, `duplicate_asset`.
- Factories: `MaterialFactoryNew`, `MaterialInstanceConstantFactoryNew`, `BlueprintFactory`
  (`parent_class`), `DataTableFactory` (`struct`), `CSVImportFactory`, `FbxImportUI` (options, not a factory).
- `unreal.AssetRegistryHelpers.get_asset_registry()` - `get_assets(ARFilter)`,
  `get_assets_by_path`, `get_referencers` / `get_dependencies`. Use `class_paths=[unreal.TopLevelAssetPath("/Script/Engine", "StaticMesh")]`
  in `ARFilter` (5.1+; `class_names` is deprecated).
- `unreal.EditorUtilityLibrary.get_selected_assets()` - Content Browser selection.
- `unreal.MaterialEditingLibrary` - material graphs and material instance parameters.
- `unreal.EditorLevelLibrary` is **deprecated since 5.0**. Do not use it in new scripts; its
  functions moved to the three subsystems above.

Loading and objects:
```python
mesh = unreal.load_asset("/Game/Props/SM_Chair")            # package path or object path
cls  = unreal.load_class(None, "/Script/MyGame.MyCharacter") # native class
cdo  = unreal.get_default_object(cls)
obj  = unreal.load_object(None, "/Game/Data/DA_Sword.DA_Sword")
print(mesh.get_path_name(), mesh.get_class().get_name())
```

Properties: use `get_editor_property("name")` / `set_editor_property("name", value)` (or
`set_editor_properties({...})`). They respect edit permissions and fire PreEditChange/
PostEditChange, which marks the object dirty and records it in the active transaction.
Struct values are copies: read, modify, write back.

```python
comp = actor.static_mesh_component
comp.set_editor_property("cast_shadow", False)
loc = actor.get_actor_location(); loc.z += 100.0; actor.set_actor_location(loc, False, False)
```

Transactions, progress and logging:
```python
with unreal.ScopedEditorTransaction("Relay: align props") as trans:
    ...  # every edit in here is one Ctrl+Z for the human
with unreal.ScopedSlowTask(len(items), "Processing") as task:
    task.make_dialog(True)
    for it in items:
        if task.should_cancel():
            break
        task.enter_progress_frame(1, f"Processing {it}")
unreal.log("info"); unreal.log_warning("warn"); unreal.log_error("error")
```
`unreal.Rotator` positional order is `(roll, pitch, yaw)`. Always use keywords:
`unreal.Rotator(pitch=0.0, yaw=90.0, roll=0.0)`.

Saving (nothing is on disk until you save):
- `unreal.EditorAssetLibrary.save_asset("/Game/X/Y", only_if_is_dirty=False)`
- `unreal.EditorAssetLibrary.save_loaded_assets([a, b])` / `save_directory("/Game/X")`
- Levels: `LevelEditorSubsystem.save_current_level()` or `save_all_dirty_levels()`
- Everything dirty: `unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)`
  (maps, content). Prefer targeted saves so you know exactly which files changed.

## Discovering APIs

Never guess a function name. Check it in the live editor:
```python
import unreal
help(unreal.EditorActorSubsystem)                     # full signatures and docs
print([n for n in dir(unreal.MaterialEditingLibrary) if "instance" in n])
print(unreal.StaticMeshActor.__doc__)
print(hasattr(unreal, "BlueprintEditorLibrary"))
```
For offline lookup let the editor write its stub file: `unreal.generate_stub_file()`, then ask `unreal.is_stub_file_current()` in a later call
until it is true. [source] (The switch **Developer Mode** in the Python settings does the same at every start.) The stub is
`<Project>/Intermediate/PythonStub/unreal.py` and covers every exposed class, your own C++ types too. Grep it instead of guessing:
`grep -n "def spawn_actor_from_class" Intermediate/PythonStub/unreal.py`. It is generated and
large; never commit it. Only `UFUNCTION(BlueprintCallable)`/`BlueprintPure` functions and
`UPROPERTY` members with Blueprint or edit visibility are reachable from Python and Remote Control.

## Workflow for any editor change

1. Is an editor of **this** checkout running? `ue_editor_status`, or ask the engine's MCP server for the project path. If not, start one off-screen (SKILL.md).
2. Query first (read-only script or `ue_search_assets`/`ue_level_actors`); confirm the
   targets exist and print what will change. For destructive or bulk operations, show the
   human the list before running the mutating script.
3. Mutate inside `ScopedEditorTransaction`, with `ScopedSlowTask` for loops over more than
   a few dozen items. Keep one script per logical step so failures are easy to locate.
4. Save explicitly and print the saved package paths.
5. Check the log (`ue_log {"filter": "LogPython|Error|Warning"}`).
6. Tell the human which `.uasset`/`.umap` files changed (see `unreal-pipeline` for
   locking and committing binary files).

A script template that does all of this:
```python
import unreal
eas = unreal.EditorAssetLibrary
changed = []
with unreal.ScopedEditorTransaction("Relay: UI textures use the UI texture group"):
    paths = eas.list_assets("/Game/UI", recursive=True, include_folder=False)
    with unreal.ScopedSlowTask(len(paths), "Updating textures") as task:
        task.make_dialog(True)
        for p in paths:
            if task.should_cancel():
                break
            task.enter_progress_frame(1, p)
            a = eas.load_asset(p)
            if isinstance(a, unreal.Texture2D):
                a.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_UI)
                changed.append(a)
eas.save_loaded_assets(changed)
print(f"changed {len(changed)} assets:"); [print(" ", a.get_path_name()) for a in changed]
```

## Safety rules

- Never hand-edit `.uasset`/`.umap`. Never rename/move/delete them with the shell or git;
  use the editor so references and redirectors are handled.
- Wrap every mutation in `unreal.ScopedEditorTransaction`. Undo does not cover file
  operations (delete, rename on disk, save), so confirm those first.
- Save explicitly; unsaved changes are lost when the editor closes, and the human may be
  asked about "unsaved changes" they did not make.
- Long loops need `ScopedSlowTask` with `should_cancel()`. A script that runs for minutes
  freezes the editor and may time out the HTTP call while it keeps running.
- Do not script during Play In Editor. Check
  `unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).is_in_play_in_editor()` first;
  objects under a `UEDPIE_0_` path belong to the PIE world and vanish when play stops.
- Do not `time.sleep` or wait for async work inside one call; split into several calls.
- Do not delete assets that have referencers without showing
  `find_package_referencers_for_asset` output to the human.
- Before editing a map or asset, make sure nobody else (human or agent) has it open or
  locked (`unreal-pipeline`). One agent per map.
- The editor must be closed (or Live Coding used) when `ue_build` compiles editor modules;
  do not run Python while a build is replacing DLLs.

## When Python cannot do it

Some operations are not exposed (for example editing Blueprint graph nodes). In this order: the engine's toolsets, which write
Blueprint, Animation Blueprint, Niagara, PCG and MetaSound graphs (`engine-tools.md`); C++; a small C++ editor function library; and only then
precise steps for the person ("Content Browser > right-click `/Game/Props` > Fix Up Redirectors").
For HTTP details see `remote-control-api.md`.

## Relay tools for this work

Beyond `ue_python`, prefer the purpose-built tools: `ue_play` (runtime checks), `ue_blueprint_info`
(reading Blueprints), `ue_asset_audit` (texture/mesh/reference problems), `ue_asset_refs` (before a
rename, move or delete), `ue_data_table` (tables as CSV/JSON files), `ue_profile` (performance
numbers), `ue_run_tests` and `ue_crash`. They return structured results and handle timing (play
sessions, screenshots written a frame late) that a one-off script gets wrong.

## Known gaps and workarounds (from real sessions, UE 5.8 on Linux)

These cost hours once. Check here before debugging them again.

**Editor process and Remote Control**
- *Remote Control needs project settings.* `ue_setup_check {"fix": true}` adds the bridge
  plugins to the `.uproject` and writes `Config/DefaultRemoteControl.ini` (web server at start-up,
  remote Python, remote function calls; keys are checked against the engine's own
  `RemoteControlSettings.h`). Restart the editor afterwards. That file is shared project
  config: committed, it makes every teammate's editor serve unauthenticated remote Python on
  localhost, so commit it only with the team's agreement.
- *Quitting takes a while.* `ue_editor_quit` saves, asks the editor to quit, sends a terminate
  signal if it is still running 20 s later, and reports a `timing` breakdown (save and request,
  signal, exit, port free) so a slow step can be named. When the editor does not answer Remote
  Control, or a package cannot be saved, it refuses and leaves the editor running: ask the human.
  `force: true` terminates without saving; pass it only when they have said so.
- *The port stays held after the editor closes.* A quick relaunch then fails to bind with one log
  line, and `WebControl.StartServer` alone does nothing: run `WebControl.StopServer` first. Use
  `ue_editor_quit` and `ue_editor_launch`, which wait for the port and read the log for a failed
  bind; `ue_editor_status` explains which of the three unreachable cases you are in.
- *The editor throttles itself in the background* (a few fps), and the setting comes back on
  every start. `ue_editor_launch` starts the editor with it overridden off; `ue_play` and
  `ue_profile` also turn it off (and save it where the engine allows) and report `average_fps`;
  below 20 fps a timed test means nothing. `ue_editor_launch` also writes the setting off into
  the project's saved per-project user settings before starting the editor, so it survives
  restarts. For an editor started by hand, `ue_setup_check {"fix": true}` writes it to
  `Config/DefaultEditorPerProjectUserSettings.ini` (and the saved per-user file) and turns it off
  in the running editor.
- *Seeing the game from outside the player's camera.* Python cannot spawn into a running game;
  `ue_play` with `outside` places a capture in the level before play and moves it around the
  player at each checkpoint, showing first-person arms and guns from the side or front.
- *Play screenshots* are taken after the checkpoint's probe and matched to their own file, so
  images and probe output describe the same moment.
- *"Cancelling Open Transaction 'Remote Call Transaction Wrap'"* at play start is harmless; the
  tools no longer wrap play calls in a transaction and filter the line from play logs.
- *Isolation.* A scene capture with a show-only primitive list crashed the editor; `isolate` now
  hides nearby actors instead, and animation previews spawn 500 m above the camera, clear of the
  level, so they rarely need isolation at all.

**Python API gaps**
- *Collision set with `set_collision_enabled` is not saved*: that is a runtime call. For an
  asset, change the mesh's `body_setup` (and save the mesh); for a placed actor, change the
  component's `body_instance` struct and set it back with `set_editor_property`, then save the
  level.
- *Not exposed to Python*: montage sections, Blueprint graph nodes, `Package.set_dirty_flag`.
  For saving, `save_loaded_asset(asset, False)` saves whether or not the package is dirty (the
  common helper falls back to `EditorLoadingAndSavingUtils.save_packages`). For sections and graph
  wiring look at the engine's toolsets first (`engine-tools.md`), then at a small C++ editor function library in the
  project.
- *Actors cannot be spawned into a Play In Editor world from Python.* Place them in the level
  before `ue_play` (the play world copies the level), or spawn through a cheat or exec function
  in C++ and call it with `ue_play`'s `console`.
- *After a failed import, `EditorAssetLibrary` path functions can break for the whole session*:
  `does_asset_exist`, `save_asset` and `delete_asset` returned False for every asset until a
  restart, while `save_packages` and the Asset Registry kept working. The tools now ask the
  registry. If you see it in your own scripts, use the registry, and restart the editor when
  convenient.
- *Re-importing over an existing mesh* kept the old import settings and data; consolidating
  half-worked, and a deleted file stayed on disk until a restart. `blender_to_unreal` imports with
  `replace_existing_settings`. When a re-import still looks stale, import under a new name and
  point the references at it (`ue_asset_refs`) rather than fighting the old asset.

**Import (Blender to Unreal, UE 5.8)**
- *The Interchange FBX importer* produced empty static meshes ("Bad MeshDescription", even for a
  cube) and a translucent material as a transient instance that made the mesh unsaveable.
  `blender_to_unreal` uses the legacy importer by default (it sets
  `Interchange.FeatureFlags.Import.FBX 0` for the import and restores it), retries with the other
  importer if the first result is broken, and deletes broken results so none stay behind.
- *"Import Normals and Tangents"* on a Blender FBX gave a mesh that drew only its shadow. The
  default is "Import Normals" (tangents computed), and every import is rendered once and
  measured: `render_check.renders: false` means it does not draw.
