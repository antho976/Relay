# Editing Blueprint assets

Graphs are text: `BlueprintDslToolset` through `ue_toolset`. Everything around them (assets, defaults, tables) goes through toolsets or Python. The [tested] parts ran on 5.9.0.

## A door, from nothing to proven [tested]
Panel, trigger, timeline, graph, default value, placed in the level. One call, under 2 s:

```json
{"calls":[
 {"tool":"BlueprintToolset.Create","args":{"folderPath":"/Game/T","assetName":"BP_Door","assetType":"/Script/Engine.Actor"},"as":"bp"},
 {"tool":"BlueprintToolset.AddVariable","args":{"blueprint":"$bp","variableName":"OpenYaw","typeName":"Float"}},
 {"tool":"BlueprintToolset.GetDefaultObject","args":{"blueprint":"$bp"},"as":"cdo"},
 {"tool":"PrimitiveToolset.AddCube","args":{"actor":"$cdo","name":"Panel","dimensions":[10,100,200],"localTransform":{"translation":[0,50,100]}}},
 {"tool":"ActorToolset.AddComponent","args":{"owner":"$bp","componentType":"/Script/Engine.BoxComponent","name":"Trigger"},"as":"box"},
 {"tool":"ObjectToolset.SetProperties","args":{"instance":"$box","values":"{\"BoxExtent\":{\"x\":150,\"y\":100,\"z\":100}}"}},
 {"tool":"BlueprintToolset.AddTimeline","args":{"blueprint":"$bp","graph":"/Game/T/BP_Door.BP_Door:EventGraph","name":"Swing"}},
 {"tool":"BlueprintToolset.CompileBlueprint","args":{"blueprint":"$bp"}},
 {"tool":"BlueprintDslToolset.Write","args":{"assetPath":"/Game/T/BP_Door","dsl":"(event `self.Trigger.OnComponentBeginOverlap` (params (OverlappedComponent) (OtherActor) (OtherComp) (OtherBodyIndex) (bFromSweep) (SweepResult)) (if (== OtherActor (`GameplayStatics.GetPlayerPawn` 0)) (bind (_dir _alpha) (`Timeline|Swing` :!via `PlayFromStart` (tracks :length 0.5 (float `Alpha` (0.0 0.0) (0.5 1.0))) (:`Update` (`SceneComponent.K2_SetRelativeRotation` :`self` (`self.Panel`) :`NewRotation` (`KismetMathLibrary.MakeRotator` 0.0 0.0 (* _alpha (`self.OpenYaw`)))))))))"}},
 {"tool":"BlueprintToolset.CompileBlueprint","args":{"blueprint":"$bp"}},
 {"tool":"ObjectToolset.SetProperties","args":{"instance":"$cdo","values":"{\"OpenYaw\":90}"}},
 {"tool":"AssetToolset.SaveAsset","args":{"assetPath":"/Game/T/BP_Door"}},
 {"tool":"LevelToolset.AddToSceneFromAsset","args":{"assetPath":"/Game/T/BP_Door","name":"Door","xform":{"translation":[-300,0,210]}}}]}
```
Then walk into it with `ue_play` and read the panel:
```json
{"seconds":3,"input":[{"at":0.5,"key":"S","hold":1.5}],
 "track":{"yaw":"actor('Door').get_component_by_class(unreal.StaticMeshComponent).get_editor_property('relative_rotation').yaw"},
 "expect":[{"that":"yaw == 0","at":0.4},{"that":"abs(yaw - 90) < 1","by":3}]}
```
A Blueprint that compiles is not a door that opens: the second call is the proof.

## The graph language, what you need most
`BlueprintDslToolset.Docs` has all of it, 32 KB (give `limit: 40000`). These rules cover most graphs:

| Write | Means |
|---|---|
| ``(event `self.ReceiveBeginPlay` ...)`` | An entry. Also ``(fn `Name` (params (X :type Float)) (returns ...) ...)``, whose function must exist (`AddFunctionGraph`); `self.Comp.OnComponentHit`; `EnhancedInput\|/Game/Input/IA_Move`; `Key\|F5` |
| ``(`Actor.K2_SetActorLocation` ...)`` | A call, by its C++ class and name. Look names up with `FindNodeReferences`, pins with `Schema`. Never guess |
| ``(`self.Health`)`` | Reads a variable or component. **The round brackets are needed** |
| ``(set `self.Health` 100.0)``, ``(set `PlayerController.bShowMouseCursor` pc true)`` | Writes one, here or on another object |
| `(bind hud (...))` then `hud` | Keeps a result. Only names you bound stand bare, and each is bound once per entry |
| ``:`NewRotation` value`` | One input by its pin name |
| ``:`self` target`` | The object the call acts on. Without it, the target may only come first if you give **every** input |
| `(if c a (else b))`, `(for x array ...)`, `(for i (range 5) ...)`, ``(cast `Pawn` obj (:`CastFailed` ...))`` | Flow |
| `(+ a b)`, `(> a b)`, `(and a b)`, `(not a)`, `(1 2 3)`, `"text"`, `"/Game/T/BP_X.BP_X_C"` | Values. `(.z loc)` takes a part |
| ``(`\|CreateWidget` :`Class` "/Game/T/WBP_Hud.WBP_Hud_C" :`OwningPlayer` pc)`` | Nodes that are no function start with `\|` |
| `:!delete` as an entry's only content | Deletes it. Entries you leave out stay, **but their comment boxes don't**: write one entry with ``"scope":"EventGraph/`self.ReceiveBeginPlay`"``, or use `Edit`. Then all stay, and the answer holds that entry instead of the whole graph [tested] |

`Read(assetPath, scope)` before you change a graph, with `scope` `EventGraph/self.ReceiveBeginPlay` for one entry. `Edit` replaces exact text and wants the last `revision`. An error changes nothing in the asset and names the line and the pins. A level's Blueprint: `/Game/Maps/Arena.Arena:PersistentLevel.Arena`, map open.

Anything else on a Blueprint is in `BlueprintToolset`: `SetParent`, `AddInterface`, `AddEventDispatcher`, `AddFunctionParam`, `SetVariableReplication`, `ListFunctions`. A Blueprint Interface is `Create` with `"assetType":"/Script/CoreUObject.Interface"`, then `AddFunctionGraph` on it [tested]. Types as the editor words them: `"Vector Structure"`, `"Actor Object Reference"`, `"Array of Integer"`.

## Python: create, set, compile, save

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
