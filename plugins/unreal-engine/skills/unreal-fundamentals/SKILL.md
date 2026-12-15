---
name: unreal-fundamentals
description: Load first for any Unreal Engine 5 project - project layout, modules and targets, UObject reflection and UHT, garbage collection and object pointers, CDOs, Actors and Components, worlds, levels and asset paths, hard versus soft references, config .ini, plugins, naming and prefixes. Use at the start of any Unreal task or when unsure where something lives.
---

# Unreal Engine fundamentals

Checked against the 5.9 source. Tags: [source] read in the engine source, [tested] seen in our test project, [practice] common practice, [judgement] our opinion. Nothing here was compiled for this page unless it says [tested].

- `reference/project-layout.md`: folders, `.uproject`, `.uplugin`, `.Target.cs`, `.Build.cs`, module types, loading phases. Read it before you add a module, plugin or target.
- `reference/naming-conventions.md`: C++ and asset prefixes. Read it before you create a class or an asset.

Where to go next: `unreal-cpp` (C++), `unreal-blueprints` (Blueprint and data assets), `unreal-gameplay-framework` (GameMode, pawn, input, saving, travel), `unreal-pipeline` (editor tools for agents, Python, builds, tests, git), `unreal-animation`, `unreal-cinematics`, `unreal-gameplay` (AI, design), `unreal-gas`, `unreal-multiplayer`, `unreal-ui`, `unreal-audio`, `unreal-narrative`, `unreal-world`, `unreal-materials-vfx`, `unreal-performance`.

## The tools for this

Claude shows only their names until they are loaded. Load these in one go with ToolSearch: `select:mcp__unreal__ue_project_info,mcp__unreal__ue_setup_check,mcp__unreal__ue_editor_status,mcp__unreal__ue_editor_launch,mcp__unreal__ue_build,mcp__unreal__ue_log,mcp__unreal__ue_python,mcp__unreal__ue_search_assets,mcp__unreal__ue_asset_refs`.

| Tool | What it gives you |
|---|---|
| `ue_project_info` | engine version, modules, plugins, maps, targets. First in every task |
| `ue_setup_check` | is the bridge to the editor ready; `fix: true` repairs it |
| `ue_editor_status` | is an editor up, and is it this project |
| `ue_editor_launch` | start the editor and wait until it answers; `offscreen: true` for no window |
| `ue_build` | build the C++; `restart_editor: true` quits, builds and starts the editor again |
| `ue_log` | the editor's or game's log, filtered |
| `ue_python` | run Python in the editor: create, change and save assets |
| `ue_search_assets` | find assets by name, class or folder |
| `ue_asset_refs` | what uses an asset, and what it uses |

## First moves in an unfamiliar project

1. `ue_project_info`: name, engine version, modules, plugins, targets. `ue_setup_check` if you need the live editor.
2. Read `Source/<Module>/<Module>.Build.cs`, the `*.Target.cs` files, `Config/DefaultEngine.ini`, `Config/DefaultGame.ini`.
3. Look at existing classes and assets (`ue_search_assets`) and copy their layout and names. Don't guess paths.

## What you may edit as text

| Kind | Examples | How to change it |
|---|---|---|
| Text | `.h`, `.cpp`, `.Build.cs`, `.Target.cs`, `.uproject`, `.uplugin`, `Config/*.ini`, `.py` | Edit, then build or restart the editor |
| Binary | `.uasset`, `.umap`, everything in `__ExternalActors__/` | In the editor, see below |
| Generated | `Intermediate/`, `Binaries/`, `Saved/`, `DerivedDataCache/`, `*.generated.h`, `*.gen.cpp` | Never |

Ways to change binary assets, best first:
1. The engine's own toolsets over its MCP server (5.9, experimental) [source]. `AssetToolset` (find, duplicate, move, delete, save), `ObjectToolset` (`GetProperties`, `SetProperties`), `ActorToolset`, `LevelToolset`, `DataTableToolset`, `BlueprintDslToolset` (Blueprint graphs as text). Setup: `unreal-pipeline` `reference/engine-tools.md`.
2. Python in the editor: `ue_python`, or `ue_call` and `ue_property` for single values.
3. Clicks by a person. Only when neither of the above can do it.

Save what you changed: `unreal.EditorAssetLibrary.save_asset(path)` or `unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)`. Then list the changed assets in your report.

## Modules and targets

- A **module** is a folder with `<Name>.Build.cs`. A **target** (`<Name>.Target.cs`) is a build output: `Game`, `Editor`, `Client`, `Server`, `Program`. `ue_build` builds `<Project>Editor` unless told otherwise.
- A module has to be in the `.uproject` (`Modules`) and in a target's `ExtraModuleNames`, or be a dependency of one that is.
- "Undefined symbol" (Linux, Mac) or `LNK2019` (Windows) on an engine class means a missing module in `.Build.cs`. The module is the folder that holds the header: `Engine/Source/Runtime/<Module>/...`.
- Code that needs `UnrealEd` goes into its own module of `Type: "Editor"`. A runtime module that depends on it breaks packaging. Inside runtime modules guard with `#if WITH_EDITOR`.

## The UObject system

The Unreal Header Tool (UHT) reads the macros before the compiler and writes `<File>.generated.h`.

```cpp
#pragma once

#include "CoreMinimal.h"
#include "UObject/Object.h"
#include "MyItem.generated.h"          // the LAST include

UENUM(BlueprintType)
enum class EItemRarity : uint8 { Common, Rare, Epic };

USTRUCT(BlueprintType)
struct FItemStats
{
    GENERATED_BODY()

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Stats")
    float Weight = 1.f;
};

UCLASS(BlueprintType, Blueprintable)
class MYGAME_API UMyItem : public UObject
{
    GENERATED_BODY()

public:
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Item")
    FItemStats Stats;

    UFUNCTION(BlueprintCallable, Category = "Item")
    float GetItemValue() const;
};
```

- `MYGAME_API` is the module name in capitals plus `_API`. Without it other modules can't link to the class.
- Only `UPROPERTY` and `UFUNCTION` members are seen by Blueprint, saving, replication, the Details panel, Python and the toolsets.
- Never `new` a UObject. Use `NewObject<T>(Outer)`, `CreateDefaultSubobject<T>(Name)` (constructor only) or `World->SpawnActor<T>()`.
- A changed reflected header needs a full build with the editor closed. Live Coding can't do it, and doesn't exist on Linux and Mac at all. See `unreal-cpp`.

### Class Default Object (CDO)

Every class has one default instance, made by running the constructor at startup. New instances copy from it. Blueprint subclasses keep their changed defaults on their own CDO.
- Constructors run in the editor without a world. Set defaults and create subobjects there, nothing else.
- Read it with `GetDefault<UMyClass>()`, in Python with `unreal.get_default_object(cls)`. Changing a Blueprint's defaults from a script means changing the CDO of its generated class: `unreal-blueprints`.

### Garbage collection

The collector sees `UPROPERTY` members (also in `TArray`, `TMap`, `TSet` and in structs held by a `UPROPERTY`), the root set, `AddReferencedObjects`, `FGCObject` and `TStrongObjectPtr`. A raw `UObject*` member is invisible to it: the object gets collected and the pointer dangles.

| Pointer | Use for | Keeps alive? |
|---|---|---|
| `TObjectPtr<T>` in a `UPROPERTY` | Members in headers | Yes |
| raw `T*` | Parameters and locals. `UFUNCTION`s can't take or return `TObjectPtr` (UHT error) [source] | No |
| `TWeakObjectPtr<T>` | Objects you don't own, captures in lambdas | No, test it |
| `TSoftObjectPtr<T>`, `TSoftClassPtr<T>` | Assets that may not be loaded | No |
| `TSubclassOf<T>` | A class, loaded with its owner | Yes in a `UPROPERTY` |
| `TStrongObjectPtr<T>` | Holding a UObject from plain C++ | Yes |
| `TSharedPtr`, `TUniquePtr` | Never for UObjects | n/a |

Test with `IsValid(Ptr)`, not with `!= nullptr`: a destroyed actor is not null yet. `MarkPendingKill` is gone, the function is `MarkAsGarbage` [source].

## Actors, worlds, paths

- `UWorld` holds levels, actors, timers and subsystems. The editor world and the world in play are different objects.
- `AActor` has a place only through its `RootComponent`. `UActorComponent` has no transform, `USceneComponent` has one, `UPrimitiveComponent` renders or collides. Prefer a component over a deeper class tree.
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

A hard reference (`TObjectPtr`, `TSubclassOf`, a cast node to a Blueprint class) loads its target with the owner, and everything behind it. Use it for things that are always needed together. A soft reference stores a path and you load it yourself. Use it for large or optional things.

```cpp
UPROPERTY(EditDefaultsOnly, Category = "Visual")
TSoftObjectPtr<UStaticMesh> MeshAsset;

UPROPERTY(Transient)
TObjectPtr<UStaticMesh> LoadedMesh;          // keeps it in memory

// blocks, can hitch
UStaticMesh* Mesh = MeshAsset.LoadSynchronous();

// in the background: "Engine/AssetManager.h", "Engine/StreamableManager.h"
TSharedPtr<FStreamableHandle> LoadHandle =
    UAssetManager::GetStreamableManager().RequestAsyncLoad(
        MeshAsset.ToSoftObjectPath(),
        FStreamableDelegate::CreateWeakLambda(this, [this]() { LoadedMesh = MeshAsset.Get(); }));
```
Keep the handle in a member, or put the result into a `UPROPERTY` as above. With neither, the asset can be collected right after it was loaded. `AssetToolset.GetReferencers` and `GetDependencies`, or `ue_asset_refs`, show who holds what.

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

1. The project's own code and config.
2. The engine headers. The installed version's header is the truth for names, signatures and what is deprecated (`UE_DEPRECATED(5.x, ...)` names the replacement).
3. `help(unreal.ClassName)` in the running editor. Python names are snake_case without the type prefix, and bools lose their `b`: `bIsEnabled` is `is_enabled` [source: PyGenUtil.cpp].
4. `describe_toolsets` for what the engine's tools take.
5. `ue_log` with `filter: "Error|Warning"`.

Never invent a class, specifier or console variable. If you can't find it in the source, say so.

## What goes wrong in practice

| What you see | Why, and what to do |
|---|---|
| A sound or mesh that was loaded by name disappears or crashes while in use | Nothing held it, so the garbage collector took it. Keep it in a `UPROPERTY` until it is finished [tested] |
| Grey checkerboard in the packaged game, fine in the editor | The material lacks its usage flag (skeletal mesh, Niagara, instanced meshes...). The editor sets flags on the fly, the cooked game can't. Set the flag and save the material [tested] |
| An asset loaded by name works in the editor and is missing in the package | The cooker only follows references. Add the folder in `DefaultGame.ini`: `+DirectoriesToAlwaysCook=(Path="/Game/Folder")`, maps with `+MapsToCook=(FilePath="/Game/Maps/L_X")` under `[/Script/UnrealEd.ProjectPackagingSettings]` [tested] |
| A build that failed, and then the old program was tested | Only `Result: Succeeded` counts. Join build and test with `&&`, not `;` [tested] |
| Null world in a constructor | It runs for the CDO. Move the code to `BeginPlay` |
| A setting has no effect | You edited `Saved/Config`, or the engine's platform file overrides it (layer 4) |

## Check before you report

- [ ] `.uproject` is valid JSON, and `ue_project_info` shows the new modules and plugins.
- [ ] `ue_build` ends with `Result: Succeeded`. If it matters for the package, the Game target was built too.
- [ ] `ue_log` after the start shows no new `Error`.
- [ ] Every changed asset was saved and is listed in the report.
