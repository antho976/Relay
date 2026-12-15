---
name: unreal-blueprints
description: Blueprints in Unreal Engine 5 - the C++/Blueprint split and exposing C++, Blueprint types, Data Assets, Data Tables and Curve Tables, creating and editing Blueprint assets, reading and writing their graphs as text with the engine's own agent tools (5.9) or Python, Blueprint performance. Use for any Blueprint .uasset, data asset or data table, or deciding what goes in C++ versus Blueprint.
---

# Blueprints

Checked against the 5.9 source. Tags: [source] read in the engine source, [tested] seen in our test project, [practice] common practice, [judgement] our opinion. The graph tools below are experimental and **we haven't tried them yet**: read their result back every time.

Since 5.9 an agent can read and write Blueprint graphs as text, in the editor, with the engine's own toolsets. Nobody has to wire nodes by hand. Still put the logic into C++: you can diff it, test it and search it.

- `reference/editing-blueprints.md`: graph text with an example, tool names, Python recipes for Blueprints, components, data assets and tables. Read it before you touch a `.uasset`.

First: `unreal-fundamentals` (paths, CDO), `unreal-cpp` (specifiers). Widgets: `unreal-ui`. Animation Blueprints: `unreal-animation`. Materials: `unreal-materials-vfx`. Turning the tools on: `unreal-pipeline` `reference/engine-tools.md`.

## The tools for this

Claude shows only their names until they are loaded. Load these in one go with ToolSearch: `select:mcp__unreal__ue_blueprint_info,mcp__unreal__ue_python,mcp__unreal__ue_call,mcp__unreal__ue_property,mcp__unreal__ue_asset_refs,mcp__unreal__ue_data_table,mcp__unreal__ue_play,mcp__unreal__ue_log`.

| Tool | What it gives you |
|---|---|
| `ue_blueprint_info` | read a Blueprint's variables, functions and graphs; `compile: true` checks it |
| `ue_python` | run Python in the editor: create, change and save assets |
| `ue_call` | call one function of an object |
| `ue_property` | read or set one property of an object |
| `ue_asset_refs` | what uses an asset, and what it uses |
| `ue_data_table` | a Data Table out to CSV or JSON, and back in |
| `ue_play` | play the game: press keys, take pictures, read values while it runs |
| `ue_log` | the editor's or game's log, filtered |

For writing graphs the engine has agent tools of its own (the Blueprint toolset), in a running editor: `unreal-pipeline`, `reference/engine-tools.md`.

## C++ or Blueprint

1. A **C++ base class** holds state, logic and events.
2. A **Blueprint subclass** (`BP_...`) holds meshes, sounds, effects and tuned numbers. Best is a *data-only* Blueprint: defaults, no graph.
3. C++ refers to the C++ class and spawns through a `TSubclassOf<>` property that points at the Blueprint.

| Goes into C++ | Goes into Blueprint |
|---|---|
| Rules, math, loops, everything per frame, networking, saving, what many assets share | Which assets, tuning per asset, one-off level scripting, widget layout and animation |

## Exposing C++

```cpp
UCLASS(Blueprintable, Abstract)
class MYGAME_API AInteractableBase : public AActor
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintCallable, Category = "Interaction")
    void SetInteractionEnabled(bool bNewEnabled);

protected:
    // no C++ body, Blueprint implements it
    UFUNCTION(BlueprintImplementableEvent, Category = "Interaction")
    void OnInteracted(AActor* InteractingActor);

    // C++ default, Blueprint may replace it and call the parent
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Interaction")
    bool CanInteract(AActor* InteractingActor) const;
    virtual bool CanInteract_Implementation(AActor* InteractingActor) const;

    UPROPERTY(EditAnywhere, BlueprintReadWrite, Category = "Interaction")
    bool bInteractionEnabled = true;

    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Interaction")
    TObjectPtr<USoundBase> InteractSound;
};
```
- Call `CanInteract(Actor)`, never `CanInteract_Implementation`, or the Blueprint's version is skipped.
- An event without outputs is an event node in Blueprint, one with outputs is a function.
- Static helpers: a `UBlueprintFunctionLibrary` with `meta = (WorldContext = "WorldContextObject")`.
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
| Widget Blueprint | Python `WidgetBlueprintFactory` | Parent is a C++ `UUserWidget` with `BindWidget`, see `unreal-ui` |
| Animation Blueprint | Python `AnimBlueprintFactory` with `target_skeleton` | Graph with `AnimBlueprintDslToolset`, see `unreal-animation` |
| Level Blueprint | Exists in every map | Text tools work while the map is open. One-off scripting only |

## Choose a tool

| Job | Tool |
|---|---|
| Understand a Blueprint | `ue_blueprint_info`, or `BlueprintDslToolset.Read` for the graph |
| Write or change a graph | `BlueprintDslToolset.Write`, `Edit` |
| Functions, variables, dispatchers, interfaces, timelines, parent class | `BlueprintToolset` |
| Defaults of the class | Python on the CDO, or `ObjectToolset.SetProperties` |
| Components | C++ constructor if it's always needed, else `ActorToolset.AddComponent` |
| Compile | `BlueprintToolset.CompileBlueprint`, it fails with the compiler's messages. Or `ue_blueprint_info` with `compile: true` |
| Who uses it, before renaming or deleting | `ue_asset_refs`, `AssetToolset.GetReferencers` |
| No 5.9 tools in this project | `unreal.BlueprintEditorLibrary` in Python can make nodes and events too. Only when that fails, hand over a click list |

A click list for a person names the asset, the graph, the search text in the palette, every connection by pin name, literal values, and what should happen when it works. Afterwards compile and read it back yourself.

## Data

| Use | For |
|---|---|
| `UDataAsset` (`DA_`) | One thing with structure: a weapon, a level's settings |
| `UPrimaryDataAsset` | The same, found and loaded by the Asset Manager through its `FPrimaryAssetId` |
| `UDataTable` (`DT_`) | Many rows of the same kind. CSV or JSON next to it in the repo makes changes readable |
| `UCurveTable` (`CT_`), `UCurveFloat` | Values over a level or a distance |

```cpp
USTRUCT(BlueprintType)
struct FWeaponRow : public FTableRowBase                       // "Engine/DataTable.h"
{
    GENERATED_BODY()
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon") float Damage = 10.f;
    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Weapon") TSoftObjectPtr<USkeletalMesh> Mesh;
};
const FWeaponRow* WeaponRow = WeaponTable->FindRow<FWeaponRow>(RowName, TEXT("WeaponLookup"));   // null when absent

UCLASS(BlueprintType)
class MYGAME_API UWeaponData : public UPrimaryDataAsset
{
    GENERATED_BODY()
public:
    UPROPERTY(EditDefaultsOnly, BlueprintReadOnly, Category = "Weapon") float Damage = 10.f;
    virtual FPrimaryAssetId GetPrimaryAssetId() const override { return FPrimaryAssetId(TEXT("Weapon"), GetFName()); }
};
```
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
- Loops over hundreds of things, `Get All Actors Of Class` per frame, building text per frame: C++.
- The Construction Script runs on every move and every edit in the editor.

## What goes wrong in practice

| What you see | Why, and what to do |
|---|---|
| A changed C++ default has no effect | The Blueprint overrides it, and its value wins. Compare the CDO, reset it with `ObjectToolset.ResetProperties` |
| `set_editor_property` can't find `b_enabled` | Python drops the `b`: `bInteractionEnabled` is `interaction_enabled` [source] |
| `set_editor_property` refuses | The property has no `Edit...` specifier. Add `EditDefaultsOnly` in C++ |
| A Blueprint is broken but was saved | Saving doesn't compile. Compile first, read the messages |
| Variables or components gone after a new parent class | The new parent doesn't have them. List them before you reparent |
| A script calls an event on a Blueprint in a streamed level and nothing happens | The actor hadn't had its `BeginPlay` yet. Remember the call and run it in `BeginPlay` [tested] |
| A sound or montage picked by name stops or crashes halfway | Nothing held the loaded object. Put it into a variable of the actor [tested] |
| Blueprint looks right in the editor, grey checkerboard in the package | The material lacks its usage flag. Set it and save the material, not only the Blueprint [tested] |
| Two Blueprints that cast to each other load slowly or fail to compile | Break the circle with a C++ base or an interface |

## Check before you report

- [ ] Every changed Blueprint compiled without errors and was saved. Paths are in the report.
- [ ] You read the graph and the CDO values back after writing them.
- [ ] It ran in play (`ue_play`), and `ue_log` shows no `Accessed None`.
- [ ] No new cast to a Blueprint class.
