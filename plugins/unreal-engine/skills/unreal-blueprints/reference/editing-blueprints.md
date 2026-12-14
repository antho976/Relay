# Editing Blueprint assets

Names checked against the 5.9 source [source]. The graph tools and the 5.9 Python functions are not tried in our test project yet.

Two ways in:
- **Engine toolsets** over the MCP server: `call_tool` with toolset `BlueprintToolsets.BlueprintDslToolset`, `BlueprintToolsets.BlueprintToolset`, `EditorToolset.ActorToolset` and so on. `describe_toolsets` gives the exact parameter names. Setup: `unreal-pipeline` `reference/engine-tools.md`.
- **Python** in the editor (`ue_python`). Many toolset functions are there as well, for example `unreal.BlueprintToolset.compile_blueprint(bp)`. The graph text functions are not, they need `call_tool`.

## Graphs as text

| `BlueprintDslToolset` | Does |
|---|---|
| `Docs()` | The whole grammar. **Call it before the first write** |
| `Read(AssetPath, Scope, bIncludePositions)` | Graph as text, plus a revision |
| `Write(AssetPath, Dsl, Scope)` | Puts in whole entries. What you leave out stays |
| `Edit(AssetPath, Edits, Revision, Scope)` | Exact replacements (`OldString`, `NewString`, `bReplaceAll`), needs the last revision |
| `FindNodeReferences(AssetPath, Query)` | The right name of a node |
| `Schema(AssetPath, NodeType)` | Its pins |
| `Diff(OldAssetPath, NewAssetPath)` | Two Blueprints compared: graphs and defaults |

An error changes nothing in the asset.

```
(event `self.OnInteracted`
  (params (InteractingActor))
  ; Door sound
  (`GameplayStatics.PlaySoundAtLocation`
    :`Sound` (`self.InteractSound`)
    :`Location` (`Actor.K2_GetActorLocation` self)))
```
- Entries: `(event ...)`, `(fn ...)`. Begin play is `self.ReceiveBeginPlay`, the construction script ``(fn `UserConstructionScript` ...)``, a component's event `self.MeshComp.OnComponentHit`, an input action `EnhancedInput|/Game/Input/IA_Move`.
- Names are the C++ names: `K2_SetActorLocation`, not "Set Actor Location". Look them up, don't guess.
- Names of the graph stand in backticks, texts in quotes, words of the language bare. A bare word as a value is a local name.
- `Scope` is empty (everything), a graph, or `Graph/Entry`.
- Delete an entry with ``(event `Foo` :!delete)``. Leaving it out keeps it.
- `(fn ...)` needs a function that exists: `BlueprintToolset.AddFunctionGraph` first. Timelines: `AddTimeline` first.
- An own-line `; text` becomes a comment box.
- Level Blueprint: the map has to be open, the path is `/Game/Maps/Arena.Arena:PersistentLevel.Arena`.

Order that works best, after Epic's own notes for agents in the `EditorToolset` plugin: read one entry, look up the nodes, write only the entry you change, compile once at the end, read it back.

`BlueprintToolset` around it: `Create`, `CreateFromActor`, `CreateMacroLibrary`, `SetParent`, `AddInterface`, `AddVariable(Blueprint, VariableName, TypeName, Options)` with types as the editor words them (`"Float"`, `"Vector Structure"`, `"Actor Object Reference"`, `"Array of Integer"`), `AddEventDispatcher`, `AddFunctionGraph`, `AddFunctionParam`, `AddEvent`, `AddComponentBoundEvent`, `AddTimeline`, `ListGraphs`, `ListFunctions`, `ListEvents`, `CompileBlueprint`.

## Python: create, set, compile, save

Needs the plugins `PythonScriptPlugin` and `EditorScriptingUtilities`, both off by default.

```python
import unreal

EAL = unreal.EditorAssetLibrary
folder, name = "/Game/MyGame/Interactables", "BP_Door"
full = f"{folder}/{name}"

if EAL.does_asset_exist(full):
    bp = EAL.load_asset(full)
else:
    factory = unreal.BlueprintFactory()
    factory.set_editor_property("parent_class", unreal.load_class(None, "/Script/MyGame.Door"))
    bp = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, unreal.Blueprint, factory)

with unreal.ScopedEditorTransaction("Set BP_Door defaults"):
    cdo = unreal.get_default_object(EAL.load_blueprint_class(full))
    cdo.set_editor_property("interaction_enabled", True)                    # C++ bInteractionEnabled
    cdo.set_editor_property("interact_sound", unreal.load_asset("/Game/Audio/SC_DoorOpen"))
    door_mesh = cdo.get_editor_property("door_mesh")                        # a component made in C++
    door_mesh.set_editor_property("static_mesh", unreal.load_asset("/Game/Env/SM_Door"))

compiled = unreal.BlueprintEditorLibrary.compile_blueprint(bp)              # bool in 5.9
EAL.save_asset(full, only_if_is_dirty=False)
(full, compiled)                                                            # last expression is the answer
```
- Names: snake_case, the leading `b` falls away, no `U`, `A`, `F` on classes. `help(unreal.X)` shows the rest.
- A parent that is a Blueprint: `EAL.load_blueprint_class("/Game/.../BP_Base")`.
- Variables made in the Blueprint can be set the same way once it was compiled.

More in `unreal.BlueprintEditorLibrary` [source]: `create_blueprint_asset_with_parent`, `reparent_blueprint`, `implement_interface`, `add_function_graph`, `add_event_override`, `add_member_variable`, `get_basic_type_by_name`, `add_event_dispatcher`, `add_timeline`, `create_node_from_reference`, `find_event_graph`, `find_graph`, `list_graphs`, `list_functions`, `list_events`, `remove_unused_variables`, `remove_unused_nodes`, `replace_variable_references`, `generated_class`. Pins: `unreal.BlueprintGraphPinLibrary` (`set_pin_value`, `try_create_connection`). Confirm with `dir()`.

## Components

```python
light = unreal.ActorToolset.add_component(bp, unreal.PointLightComponent, "DoorLight")
light.set_editor_property("intensity", 2000.0)
```
Without the toolset:
```python
sds = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
handles = sds.k2_gather_subobject_data_for_blueprint(bp)     # [0] is the actor itself, not the root component
params = unreal.AddNewSubobjectParams(parent_handle=handles[0], new_class=unreal.PointLightComponent, blueprint_context=bp)
new_handle, fail_reason = sds.add_new_subobject(params)
if not str(fail_reason):
    sds.rename_subobject(new_handle, unreal.Text("DoorLight"))
    lib = unreal.SubobjectDataBlueprintFunctionLibrary
    light = lib.get_object(lib.get_data(new_handle))
```

## Data assets and tables

```python
tools = unreal.AssetToolsHelpers.get_asset_tools()

f = unreal.DataAssetFactory()
f.set_editor_property("data_asset_class", unreal.WeaponData)
rifle = tools.create_asset("DA_Rifle", "/Game/Data/Weapons", unreal.WeaponData, f)
rifle.set_editor_property("damage", 25.0)

f = unreal.DataTableFactory()
f.set_editor_property("struct", unreal.WeaponRow.static_struct())
table = tools.create_asset("DT_Weapons", "/Game/Data", unreal.DataTable, f)
unreal.DataTableFunctionLibrary.fill_data_table_from_csv_string(table, "Name,Damage,Mesh\nRifle,25,\nShotgun,80,\n")
unreal.EditorAssetLibrary.save_loaded_assets([rifle, table], only_if_is_dirty=False)
```
- First CSV column is the row name, the headers are the C++ names. Filling **replaces** all rows.
- Also `fill_data_table_from_csv_file`, `..._json_string`, `..._json_file`, and `export_data_table_to_csv_file` to get a readable diff.
- Toolsets: `DataTableToolset` (`ImportFile`, `GetSchema`, `AddRows`, `SetRows`, `Diff`) changes single rows. `DataAssetToolset`, `CurveTableToolset`, `StringTableToolset`, `UserDefinedStructToolset`, `UserDefinedEnumToolset` do the same for their kind.
- Structs and enums belong in C++. One made in the editor can't be used from C++.
