---
name: unreal-blueprints
description: Unreal Blueprints - what goes in C++ and what in Blueprint, Data Assets, Data and Curve Tables, creating Blueprints and reading and writing their graphs as text. Load for any Blueprint .uasset, data asset or data table.
---

# Blueprints

Checked against the 5.9 source. The graph tools are marked experimental; the recipe in the reference was built and played here.

Since 5.9 an agent can read and write Blueprint graphs as text, in the editor, with the engine's own toolsets. Nobody has to wire nodes by hand. Still put the logic into C++: you can diff it, test it and search it.

- `reference/editing-blueprints.md`: a whole door as one call, the graph language in a table, Python for Blueprints, data assets and tables. Read it before you touch a `.uasset`.

Load with ToolSearch: `select:mcp__unreal__ue_toolset,mcp__unreal__ue_play,mcp__unreal__ue_assets`. `ue_play`: play with keys, clicks and checks.
`ue_toolset` writes graphs as text: `reference/editing-blueprints.md` first.

## C++ or Blueprint

1. A **C++ base class** holds state, logic and events.
2. A **Blueprint subclass** (`BP_...`) holds meshes, sounds, effects and tuned numbers. Best is a *data-only* Blueprint: defaults, no graph.
3. C++ refers to the C++ class and spawns through a `TSubclassOf<>` property that points at the Blueprint.

## Exposing C++

`BlueprintImplementableEvent` for what only Blueprint does, `BlueprintNativeEvent` (body in `X_Implementation`) for a C++ default it may replace, `BlueprintCallable` functions, `EditDefaultsOnly, BlueprintReadOnly` for assets.
- Call `X()`, never `X_Implementation()`, or the Blueprint's version is skipped.
- An event without outputs is an event node in Blueprint, one with outputs is a function.
- C++ tells Blueprint something happened: a dynamic multicast delegate with `BlueprintAssignable`, see `unreal-cpp` `reference/delegates-and-timers.md`.

Renamed or removed members break the graphs that use them, and nobody notices until the Blueprint compiles. Add a redirect in `DefaultEngine.ini`:
```ini
[CoreRedirects]
+PropertyRedirects=(OldName="/Script/MyGame.InteractableBase.bIsOn",NewName="/Script/MyGame.InteractableBase.bInteractionEnabled")
+FunctionRedirects=(OldName="/Script/MyGame.InteractableBase.Toggle",NewName="/Script/MyGame.InteractableBase.SetInteractionEnabled")
+ClassRedirects=(OldName="/Script/MyGame.OldDoor",NewName="/Script/MyGame.Door")
```
`unreal.BlueprintEditorLibrary.replace_variable_references` changes the graphs themselves.

## Kinds, and what makes them [source]

| Kind | Made with | Notes |
|---|---|---|
| Actor, component or object class | `BlueprintToolset.Create`, Python `BlueprintFactory` | |
| Function Library, Interface | `BlueprintToolset.Create` with `BlueprintFunctionLibrary` or `Interface` | Prefer C++ for both |
| Macro Library | `BlueprintToolset.CreateMacroLibrary` | Prefer functions |
| Widget Blueprint | `WidgetBlueprintEditorSubsystem.CreateWidgetBlueprint` | Parent is a C++ `UUserWidget` with `BindWidget`, see `unreal-ui` |
| Animation Blueprint | Python `AnimBlueprintFactory` with `target_skeleton` | Graph with `AnimBlueprintDslToolset`, see `unreal-animation` |
| Level Blueprint | Exists in every map | Text tools work while the map is open. One-off scripting only |

## Choose a tool

| Job | Tool |
|---|---|
| Understand a Blueprint | `ue_assets blueprint`, or `BlueprintDslToolset.Read` for the graph |
| Write or change a graph | `BlueprintDslToolset.Write`, `Edit` |
| Functions, variables, dispatchers, interfaces, timelines, parent class | `BlueprintToolset` |
| Defaults of the class | Python on the CDO, or `ObjectToolset.SetProperties` |
| Components | C++ constructor if it's always needed, else `ActorToolset.AddComponent` |
| Compile | `BlueprintToolset.CompileBlueprint`, it fails with the compiler's messages. Or `ue_assets blueprint` with `compile: true` |
| Who uses it, before renaming or deleting | `ue_assets refs`, `AssetToolset.GetReferencers` |
| No 5.9 tools in this project | `unreal.BlueprintEditorLibrary` in Python can make nodes and events too. Only when that fails, hand over a click list |

A click list for a person names the asset, the graph, the search text in the palette, every connection by pin name, literal values, and what should happen when it works. Afterwards compile and read it back yourself.

## Data

One thing with structure is a `UDataAsset` (`DA_`), many rows of a kind a `UDataTable` (`DT_`) with its CSV or JSON next to it in the repo, values over a level or distance a curve. What the Asset Manager has to find is a `UPrimaryDataAsset` that overrides `GetPrimaryAssetId`.

Tell the Asset Manager where they are, or they can't be found and aren't packaged:
```ini
; DefaultGame.ini
[/Script/Engine.AssetManagerSettings]
+PrimaryAssetTypesToScan=(PrimaryAssetType="Weapon",AssetBaseClass=/Script/MyGame.WeaponData,bHasBlueprintClasses=False,bIsEditorOnly=False,Directories=((Path="/Game/Data/Weapons")),Rules=(Priority=-1,ChunkId=-1,bApplyRecursively=True,CookRule=AlwaysCook))
```

## Speed

- Event Tick on many actors is the usual problem. Use timers and events, or a tick interval.
- Casting to a Blueprint class loads it and everything behind it. Cast to the C++ class or use an interface. The same goes for variables typed as a Blueprint class.
- Pure nodes run once per pin that reads them. Keep an expensive result in a variable.
- The Construction Script runs on every move and every edit in the editor.

## What goes wrong in practice

| What you see | Why, and what to do |
|---|---|
| A changed C++ default has no effect | The Blueprint overrides it, and its value wins. Compare the CDO, reset it with `ObjectToolset.ResetProperties` |
| `set_editor_property` can't find `b_enabled` | Python drops the `b`: `bInteractionEnabled` is `interaction_enabled` [source] |
| `set_editor_property` refuses | The property has no `Edit...` specifier. Add `EditDefaultsOnly` in C++ |
| A Blueprint is broken but was saved | Saving doesn't compile. Compile first, read the messages |
| A script calls an event on a Blueprint in a streamed level and nothing happens | The actor hadn't had its `BeginPlay` yet. Remember the call and run it in `BeginPlay` [tested] |

Before you report: every changed Blueprint compiled and was saved, you read its graph and default values back, and `ue_log` after a run shows no `Accessed None`.
