# Epic's editor toolsets, through `ue_toolset`

5.9 ships 118 toolsets with 2,348 tools: Blueprint, Animation Blueprint, MetaSound, PCG, Niagara and StateTree graphs, widgets, materials, levels, navmesh, Sequencer, profilers. `ue_toolset` reaches all of them in the editor that `ue_editor launch` started; nothing to switch on and no second server. All are marked experimental. What has [tested] here was run on 5.9.0.

**On 5.8** `ue_toolset` works too, with other names: `MaterialTools.create_material(folder_path, asset_name)`. The recipes here are for 5.9, so start there with `query`. 5.8 has no toolset for keys or clicks, and `ue_play` then says so; its pictures have no UI [tested on 5.8.2].

## Calling them
1. `query: "walkable path between two points"` gives the likeliest signatures. `names: ["NavMeshToolset"]` lists one toolset, `names: ["NavMeshToolset.FindPath"]` explains one tool.
2. `calls: [...]` runs a list in order, in one round trip. Put the whole job in one list: create, set, compile, read back.

```json
{"calls":[
 {"tool":"MaterialToolset.CreateMaterial","args":{"folderPath":"/Game/T","assetName":"M_Base"},"as":"m"},
 {"tool":"MaterialToolset.AddExpression","args":{"materialOrFunction":"$m","expressionClass":"/Script/Engine.MaterialExpressionVectorParameter"},"as":"tint"},
 {"tool":"ObjectToolset.SetProperties","args":{"instance":"$tint","values":"{\"ParameterName\":\"Tint\",\"DefaultValue\":{\"R\":0.8,\"G\":0.1,\"B\":0.1,\"A\":1}}"}},
 {"tool":"MaterialToolset.ConnectToOutput","args":{"expression":"$tint","outputName":"","materialProperty":"MP_BaseColor"}},
 {"tool":"MaterialToolset.Recompile","args":{"materialOrFunction":"$m"}},
 {"tool":"MaterialInstanceToolset.Create","args":{"folderPath":"/Game/T","assetName":"MI_Blue","parent":"$m"},"as":"mi"},
 {"tool":"MaterialInstanceToolset.SetVectorParameter","args":{"instance":"$mi","name":"Tint","value":[0.05,0.2,0.9,1]}},
 {"tool":"EditorAppToolset.CaptureAssetImage","args":{"assetPath":"/Game/T/MI_Blue"}}]}
```
That is [tested] as it stands, picture included.

- `as` names a result. `$m` is the whole of it, `$m.widget` a field, `$q.results.0.ref` a list entry.
- A reference is an asset path (`/Game/T/M_Base`), a class (`/Script/Engine.PointLight`, `/Game/T/BP_Door.BP_Door_C`), an object path, or the label of one actor. Vectors are `[x,y,z]`.
- The list stops at the first failure and says how many were skipped. Earlier steps stay done.
- `ObjectToolset.SetProperties` and `GetProperties` reach every property of every object. `values` is JSON **as a string**. `ListProperties` first when you don't know the name.

## Where to start

| Job | Toolset | |
|---|---|---|
| Any property | `ObjectToolset` | [tested] |
| Place, move, trace, save in a level | `LevelToolset`, `ActorToolset` | [tested] |
| Blueprint graphs as text | `BlueprintDslToolset`, `BlueprintToolset`: `unreal-blueprints` | [tested] |
| Widgets, clicks, focus | `unreal-ui` `reference/toolsets.md` | [tested] |
| Materials and instances | `MaterialToolset`, `MaterialInstanceToolset` | [tested] |
| Niagara from a template | `NiagaraToolset_System`: `unreal-materials-vfx` | [tested] |
| Behavior Trees, StateTrees, navmesh | `unreal-gameplay` `reference/ai-setup.md` | [tested] |
| Data assets: input actions, anything from `UDataAsset` | `DataAssetToolset.Create`, then `SetProperties` | [tested] |
| Keys in the running game | `ue_play` with `input`; alone `InputToolset.ApplyInput` | [tested] |
| Animation Blueprint graphs | `AnimBlueprintDslToolset`, the same language: `unreal-animation` `reference/engine-5.9.md` | [tested] |
| Sound graphs, PCG | `MetaSoundAuthoringToolset`, `PCGToolset`. Read Epic's guide first, below | [source] |
| GAS, physics bodies, Control Rig, IK, Sequencer | `query` | [source] |
| Frame cost, recorded play | `StatsToolset`, `GpuProfilerToolset`, `RewindDebuggerToolset` | [source] |

## Epic's own instructions for agents
Read them when you need them; they are longer than ours and right about their own tools.
- `AgentSkillToolset.ListSkills` names 88 guides, one line each: Niagara, MetaSound, PCG, Sequencer, widgets, outdoor light, builds, trimming a package. `GetSkills` with `skillPaths` gives the text, 5 to 10 KB each [tested].
- `Engine/Extras/AgentTools/`: scripts that work without an editor, such as `ue_log_digest.py`, `ue_crash_triage.py`, `ue_trace_top.py` (an Unreal Insights trace as text) and `look/compare.py` (two pictures). `Engine/AGENTS.md` explains them [source].

## What goes wrong [tested]

| You see | Do |
|---|---|
| A tool wants a component's owner and refuses the Blueprint | Pass its default object: `BlueprintToolset.GetDefaultObject` |
| A new navmesh volume and no path | `ue_python console` `RebuildNavigation` after placing and scaling it |
| A node's data won't set (Behavior Tree) | Set it on `GetNodeInstance`, not on the graph node |
| StateTree "has no editor data" | `DataAssetToolset` makes an empty one. Make it in `ue_python` with `unreal.StateTreeFactory` |
| The editor crashes when a map is rebuilt | A material of that map was open. Load an empty map first |
| Level changes refused | Play is running. `EditorAppToolset.StopPIE` |

## Paths

| What | Path |
|---|---|
| Asset, its class, its defaults | `/Game/T/BP_Door`, `/Game/T/BP_Door.BP_Door_C`, `/Game/T/BP_Door.Default__BP_Door_C` |
| Engine or project class (no `A`, `U`, `F`) | `/Script/Engine.PointLight`, `/Script/MyGame.Door` |
| Actor, its component | `/Game/Maps/Main.Main:PersistentLevel.BP_Door_C_2`, the same plus `.Panel` |
| In the running game (gone after play) | `/Game/Maps/UEDPIE_0_Main.Main:PersistentLevel...` |
