---
name: unreal-fundamentals
description: Load first in any Unreal project - layout, modules and targets, UObjects and garbage collection, Actors and Components, levels and asset paths, hard and soft references, config, plugins, naming.
---

# Unreal Engine fundamentals

Checked against the 5.9 source.

- `reference/project-layout.md`: folders, `.uproject`, `.uplugin`, `.Target.cs`, `.Build.cs`, module types, loading phases. Read it before you add a module, plugin or target.
- `reference/naming-conventions.md`: C++ and asset prefixes. Read it before you create a class or an asset.

Load with ToolSearch: `select:mcp__unreal__ue_toolset`.

## First moves in an unfamiliar project

1. `ue_project_info`: name, engine version, modules, plugins, targets. `ue_editor check` if you need the live editor.
2. Read `Source/<Module>/<Module>.Build.cs`, the `*.Target.cs` files, `Config/DefaultEngine.ini`, `Config/DefaultGame.ini`.
3. Look at existing classes and assets (`ue_assets find`) and copy their layout and names. Don't guess paths.

## What you may edit as text

| Kind | Examples | How to change it |
|---|---|---|
| Text | `.h`, `.cpp`, `.Build.cs`, `.Target.cs`, `.uproject`, `.uplugin`, `Config/*.ini`, `.py` | Edit, then build or restart the editor |
| Binary | `.uasset`, `.umap`, everything in `__ExternalActors__/` | In the editor, see below |
| Generated | `Intermediate/`, `Binaries/`, `Saved/`, `DerivedDataCache/`, `*.generated.h`, `*.gen.cpp` | Never |

Ways to change binary assets, best first:
1. Epic's toolsets, through `ue_toolset` [tested]. `AssetToolset` (find, duplicate, move, delete, save), `ObjectToolset` (`GetProperties`, `SetProperties`), `ActorToolset`, `LevelToolset`, `DataTableToolset`, `BlueprintDslToolset` (Blueprint graphs as text). How: `unreal-pipeline` `reference/engine-tools.md`.
2. Python in the editor: `ue_python`.
3. Clicks by a person. Only when neither of the above can do it.

Save what you changed: `unreal.EditorAssetLibrary.save_asset(path)` or `unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)`. Then list the changed assets in your report.

## Modules, targets and UObjects

- `ue_build` builds `<Project>Editor` unless told otherwise. A new module has to be in the `.uproject` (`Modules`) and in a target's `ExtraModuleNames`, or be a dependency of one that is.
- "Undefined symbol" (Linux, Mac) or `LNK2019` (Windows) on an engine class means a missing module in `.Build.cs`: `ue_api` names it.
- Code that needs `UnrealEd` goes into a module of its own of `Type: "Editor"`. A runtime module that depends on it builds here and breaks packaging. Inside runtime modules guard with `#if WITH_EDITOR`.
- Only `UPROPERTY` and `UFUNCTION` members are seen by Blueprint, saving, replication, the Details panel, Python and the toolsets.
- A changed reflected header needs a full build with the editor closed. Live Coding can't do it, and doesn't exist on Linux and Mac at all. See `unreal-cpp`.
- The constructor runs for the class default object, in the editor, without a world. Changing a Blueprint's defaults from a script means changing the default object of its generated class (`unreal.get_default_object(cls)`): `unreal-blueprints`.
- Members in headers are `TObjectPtr<T>` in a `UPROPERTY`; `UFUNCTION`s can't take or return `TObjectPtr` (UHT error) [source]. `MarkPendingKill` is gone, the function is `MarkAsGarbage` [source].

## Actors, worlds, paths

- World Partition maps save one file per actor in `Content/__ExternalActors__/` and load them in cells. An actor far away may not be in memory.

| Path | Example |
|---|---|
| Package | `/Game/Characters/Hero/SK_Hero` (`/Game/` is `Content/`, `/<Plugin>/` a plugin's `Content/`) |
| Object | `/Game/Characters/Hero/SK_Hero.SK_Hero` |
| Blueprint class | `/Game/Blueprints/BP_Door.BP_Door_C` |
| Native class | `/Script/Engine.StaticMeshActor`, `/Script/MyGame.MyItem` (no `A`, `U`, `F`) |
| Actor in a level | `/Game/Maps/L_Test.L_Test:PersistentLevel.BP_Door_C_2` |

Move and rename assets only through the editor: `AssetToolset.Move`, or `unreal.EditorAssetLibrary.rename_asset`. It leaves redirectors behind, clean them with `AssetToolset.FixUpRedirectors` (by hand: Content Browser > right-click the folder > Fix Up Redirectors). `git mv` breaks every reference.

### Hard and soft references

A hard reference loads its target with the owner, and everything behind it: a cast node to a Blueprint class counts. Large or optional things are soft.

`LoadSynchronous()` blocks and can hitch. In the background: `UAssetManager::GetStreamableManager().RequestAsyncLoad(Path, Delegate)`. Keep its handle in a member, or put the result into a `UPROPERTY`: with neither, the asset can be collected right after it was loaded. `AssetToolset.GetReferencers` and `GetDependencies`, or `ue_assets refs`, show who holds what.

## Config (.ini)

Later layers win. Short version of `Core/Public/Misc/ConfigHierarchy.h` [source]:
1. `Engine/Config/Base<Type>.ini`
2. `Engine/Config/<Platform>/Base<Platform><Type>.ini`
3. `<Project>/Config/Default<Type>.ini`: **edit this one**
4. `Engine/Config/<Platform>/<Platform><Type>.ini`: the engine's platform file comes **after** your Default file
5. `<Project>/Config/<Platform>/<Platform><Type>.ini`: put a value here when layer 4 overrides yours
6. `<Project>/Saved/Config/<Platform>Editor/` or `<Platform>/`: one user's settings. Never commit, never edit

```ini
[/Script/EngineSettings.GameMapsSettings]
GameDefaultMap=/Game/Maps/L_MainMenu.L_MainMenu
EditorStartupMap=/Game/Maps/L_Test.L_Test
GlobalDefaultGameMode=/Script/MyGame.MyGameMode
```
- The section is `/Script/<Module>.<Class without prefix>`. A few classes override it: the packaging settings live in module `DeveloperToolSettings` but use `/Script/UnrealEd.ProjectPackagingSettings` [source].
- `+Key=` adds to an array unless the same entry is there, `.Key=` adds always, `-Key=` removes one, `!Key=ClearArray` empties it, `^Key=` sets it back to empty.
- `@Key=Field` names the key field of a struct array. After that `+Key=(Field="X",...)` **replaces** the entry with the same field. `BaseGame.ini` does this for `PrimaryAssetTypesToScan`, and already has an entry for maps in `/Game/Maps` [source].
- A class with `UCLASS(Config=Game)` and `UPROPERTY(Config)` members reads `[/Script/MyGame.MyClass]` from the Game files. Subclasses of `UDeveloperSettings` show up in Project Settings by themselves.
- You don't know the key? `ConfigSettingsToolset.SearchSettings`, `GetSectionPropertyValues`, `SetSectionProperties`, `SaveSection` do what the Project Settings window does [source]. By hand: change it in Edit > Project Settings and read the diff.
- Many settings are read only at startup. Restart the editor.

## Plugins

Project plugins live in `<Project>/Plugins/`, engine plugins in `Engine/Plugins/`. Turn one on in the `.uproject` (`{"Name": "X", "Enabled": true}`) or with `PluginToolset.SetPluginEnabled`, then restart the editor. If C++ uses it, add its module to `.Build.cs` too. Tools for the editor only get `"TargetAllowList": [ "Editor" ]`, so nothing of them ends up in the game.

## When unsure

1. `ue_api` with the names. It reads the installed headers, which are the truth: signature, include, module, and what is deprecated and by what.
2. `help(unreal.ClassName)` in the running editor. Python names are snake_case without the type prefix, and bools lose their `b`: `bIsEnabled` is `is_enabled` [source: PyGenUtil.cpp].
3. `ue_toolset` with `query` or `names` for what Epic's tools take.

Never invent a class, specifier or console variable. If you can't find it in the source, say so.

## What goes wrong in practice

| What you see | Why, and what to do |
|---|---|
| A sound or mesh that was loaded by name disappears or crashes while in use | Nothing held it, so the garbage collector took it. Keep it in a `UPROPERTY` until it is finished [tested] |
| Grey checkerboard in the packaged game, fine in the editor | The material lacks its usage flag (skeletal mesh, Niagara, instanced meshes...). The editor sets flags on the fly, the cooked game can't. Set the flag and save the material [tested] |
| An asset loaded by name works in the editor and is missing in the package | The cooker only follows references. Add the folder in `DefaultGame.ini`: `+DirectoriesToAlwaysCook=(Path="/Game/Folder")`, maps with `+MapsToCook=(FilePath="/Game/Maps/L_X")` under `[/Script/UnrealEd.ProjectPackagingSettings]` [tested] |
| A build that failed, and then the old program was tested | Only `Result: Succeeded` counts. Join build and test with `&&`, not `;` [tested] |
| A setting has no effect | You edited `Saved/Config`, or the engine's platform file overrides it (layer 4) |

Before you report: `ue_project_info` shows the new modules and plugins, `ue_log` after the start shows no new `Error`, and every changed asset was saved and is listed.
