# The engine's own tools for agents (5.9)

Where: `Engine/Plugins/Experimental/ModelContextProtocol` (the server) and `Engine/Plugins/Experimental/Toolsets` (the tools). All experimental. [source]

In the `.uproject`, for the editor only, so that nothing of it ends up in the game:
```json
{ "Name": "ModelContextProtocol", "Enabled": true, "TargetAllowList": [ "Editor" ] },
{ "Name": "AllToolsets", "Enabled": true, "TargetAllowList": [ "Editor" ] },
{ "Name": "PythonScriptPlugin", "Enabled": true, "TargetAllowList": [ "Editor" ] }
```
Start with `-ModelContextProtocolStartServer -ModelContextProtocolPort=8200`, talk to `http://127.0.0.1:8200/mcp`. It offers `list_toolsets`, `describe_toolsets` and `call_tool`.

| Step | Toolset | Tried here |
|---|---|---|
| Python in the editor | `editor_toolset...PythonScriptingTools.execute_python` | yes |
| Load, save, build maps | `EditorToolset.LevelToolset` | yes |
| Start and stop play | `EditorToolset.EditorAppToolset` (`StartPIE`, `StopPIE`, `IsPIERunning`) | yes |
| Press keys in play | `InputToolset.InputToolset.ApplyInput` | yes |
| Picture of the game | `SceneCaptureToolset...CaptureGameViewport` | yes |
| Navmesh questions | `NavMeshToolset...ListNavData` and path queries | yes |
| Animation Blueprint graphs from text | `AnimBlueprintToolset` | no |
| Blueprint graphs from text | `BlueprintToolset` | no |
| Frame timing, CPU, GPU | `PerfToolset` | no |
| Recorded play, frame by frame | `RewindDebuggerToolset` | no |
| Video files as pictures | `MediaToolset` | no |
| Automation tests, config, cheats, gameplay tags | `AutomationTestToolset`, `ConfigSettingsToolset`, `CheatsToolset`, `GameplayTagsToolset` | no |
| GAS, AI, physics, collision shapes, animation in Sequencer | `GASToolsets`, `AIModuleToolset`, `PhysicsToolsets`, `AnimationAssistantToolset`, `MovieRenderPipelineToolset` | no |
| Effects, PCG, sound graphs, cloth, StateTree, UI | `NiagaraToolsets`, `PCGToolset`, `MetaSoundToolset`, `ChaosClothAssetToolset`, `StateTreeToolset`, `CommonUIToolset`, `MVVMToolset` | no |

Things we learned [tested]
- `execute_python` gives back the **last expression**. End a script with one, as JSON.
- Stop play before loading or building a map.
- Opening a material while its map is open and rebuilding it crashed the editor: open an empty map first.
- In play-in-editor Python can't spawn actors. Put a camera into the map for test pictures.
- Two calls at once need two sessions of the client. One holds a key down while the other takes the picture.
- A port closed less than a minute ago may still be taken: pick the first free one out of a range that belongs to this checkout.
- Anyone on the machine can talk to the port. Keep it on 127.0.0.1.
