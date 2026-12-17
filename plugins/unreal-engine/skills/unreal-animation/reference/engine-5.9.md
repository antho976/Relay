# What Unreal 5.9 adds to a clip

Read in the 5.9.0 source unless tagged otherwise. The C++ was checked against the headers, but not compiled. The state machine at the end was run.

## Who builds the graph

| Way | Good | Bad |
|---|---|---|
| **Hand-written C++ proxy** (`FAnimInstanceProxy`, `GetCustomRootNode()`) | text, diffs, no binary asset | some nodes crash in a packaged game, no live debugging, everything by hand |
| **Animation Blueprint written as text** through `ue_toolset` | every node, state machines, property access, Rewind Debugger | binary asset, experimental tool, needs a running editor |

**Best way:** a new character gets an Animation Blueprint whose parent is your C++ AnimInstance: C++ works out speed, gaze and grip, the Blueprint only blends. Keep an existing proxy that works, add dead blending to it, and move over when you want Motion Matching, offset root, or more than about three states. [judgement]

Moving over is easy: if the instance's class was made by an Animation Blueprint its graph is used, and `GetCustomRootNode()` only otherwise (`AnimInstanceProxy.cpp`, `InitializeObjects`). Members the graph reads must be `UPROPERTY(BlueprintReadOnly, Transient)`.

## Which nodes work in a C++ proxy

Some nodes keep settings as "folded" properties that only a Blueprint fills. In the editor they fall back to the member. Without editor data `GetData()` does `check(NodeData)` (`AnimNodeBase.h`): **fine in the editor, crash in the packaged game.**

| Safe in a proxy | Not in a proxy |
|---|---|
| `FAnimNode_SequencePlayer_Standalone`, `BlendSpacePlayer_Standalone`, `SequenceEvaluator_Standalone`, `Mirror_Standalone`, `BlendStack_Standalone` | the same without `_Standalone` |
| `DeadBlending`, `Inertialization`, `Slot`, `TwoWayBlend`, `LayeredBoneBlend`, `ApplyAdditive`, `ApplyMeshSpaceAdditive` | `MotionMatching` |
| `TwoBoneIK`, `LegIK`, `LookAt`, `SpringBone`, `Trail`, `AnimDynamics`, `RigidBody` (need component space around them) | `OffsetRootBone`, `OverrideRootMotion` |
| `FootPlacement`, `OrientationWarping`, `StrideWarping` (AnimationWarping plugin), pose history collector | `RandomPlayer`, `BlendListBy...`, `RefPose`, `CallFunction` |

Put **every** node into `GetCustomNodes`. Nodes that need `PreUpdate`, a dynamic reset or `OnInitializeAnimInstance` (RigidBody, DeadBlending) are registered only from there.
Component-space nodes go between `FAnimNode_ConvertLocalToComponentSpace` (`LocalPose`) and `FAnimNode_ConvertComponentToLocalSpace` (`ComponentPose`).

## Dead blending in a C++ proxy

A cross-fade shows a mix of two clips. Dead blending drops the old clip, lets its motion run on with fading speed and blends from that into the new one. The body keeps its swing, feet slide less, and only one clip is evaluated. Plain inertialization does it with a decaying offset. Take dead blending: less overshoot, and it needs only the old pose. Its weakness: long blends drift into odd poses, because each joint runs on alone. Stay at 0.15 to 0.35 s. [practice], [judgement]

```cpp
#include "Animation/AnimNode_DeadBlending.h"

struct FMyAnimProxy : public FAnimInstanceProxy
{
    virtual FAnimNode_Base* GetCustomRootNode() override { return &Contacts; }
    virtual void GetCustomNodes(TArray<FAnimNode_Base*>& Out) override { Out.Append({ &Contacts, &Smooth, &FullBody /*, the rest */ }); }

    FAnimNode_Slot FullBody;               // as before
    FAnimNode_DeadBlending Smooth;         // above everything that switches clips
    FMyContactNode Contacts;               // own node: hand and foot IK, gaze. Above the blend
};
// in the constructor
Smooth.Source.SetLinkNode(&FullBody);
Contacts.Source.SetLinkNode(&Smooth);
```

Play one-off moves with the inertial mode. The montage's weight then jumps at once and asks the node for a blend, when it starts and when it ends (`AnimMontage.cpp`):

```cpp
FMontageBlendSettings In(0.2f), Out(0.3f);
In.BlendMode = Out.BlendMode = EMontageBlendMode::Inertialization;
PlaySlotAnimationAsDynamicMontage_WithBlendSettings(Clip, TEXT("DefaultSlot"), In, Out, Rate, 1, -1.f, StartAt);
```

For changes of state (start, stop, crouch, sprint) set the blend weight to 0 or 1 at once and ask in the same update, from `PreUpdate` or your own node:

```cpp
if (bMovingNow != bWasMoving) Smooth.RequestInertialization(FInertializationRequest(0.25f, nullptr));
```

Traps:
- The standard slot node sends the request up by itself (`FAnimNode_Slot::Update_AnyThread`). A **slot you wrote yourself** does not: it must call `GetSlotInertializationRequestData` and pass it to `Context.GetMessage<UE::Anim::IInertializationRequester>()`. Without a requester above it the log has an error and the move pops.
- Requests are kept per slot **group**. An unregistered slot counts to the default group.
- **IK belongs above the blend.** Below it, a hand that holds a door handle is dragged off during every blend. The same goes for aim at a target.
- A blend space or weight that glides (walk to run) stays a glide. Inertial blends are for switches.
- Defaults: 0.25 s, old speed halves in 1 s, capped at 500 cm/s and 360 degrees a second, resets when the node becomes relevant or the mesh teleports. Switch off to compare: `a.AnimNode.DeadBlending.Enable 0`.
- Don't ask every frame. Each request starts the blend anew and the body swims.

## Starts, stops, turns and feet

1. **Own clips for start, stop and turn** with distance matching (`locomotion.md`) look better than any warping.
2. **Motion Matching** (PoseSearch, no experimental mark in 5.9): picks the frame that fits the pose and the path. Epic's sample uses more than 500 clips and has a setting to try sparse sets [docs]. We found no published minimum. With a dozen walks it just flips between the same few. Use it for the player once you have starts, stops, turns and loops for walk and jog, about 40 clips and more [judgement]. A continuing pose is favoured by only 0.01 by default (`ContinuingPoseCostBias`): raise that first when it flickers. In C++ `UPoseSearchLibrary::MotionMatch` exists, marked experimental.
3. **Foot placement** (`FAnimNode_FootPlacement`, marked experimental): plants by a speed curve per foot or by the bone speed, under 60 cm/s by default; moves the hips at most 50 cm; lets go 35 cm away. Good for stairs and slopes. Turn it off for sitting, climbing and falls.
4. **Stride and orientation warping** repair up to about 20% speed or 30 to 45 degrees of direction. [judgement] More looks like skating.
5. **Motion Warping** (plugin is beta): bends the root motion of a clip to a target: vault, door, takedown. Only for moves that use root motion. If your movement code ignores root motion, move the capsule yourself and fix the hand by IK.
6. **Full Body IK and Control Rig:** for reaches that need the back. Start from the take, solver last. A rig that makes the whole pose gives you typed-in poses again.

## Layers on top

Order in the graph: base movement → upper body and full body moves → warping → dead blending → additive breath and lean → gaze → aim → hands → feet → physics.
- Breath: an additive clip or three bones turned in your own node. Weight down while speaking or sprinting clips run.
- Lean: turn the spine up to 5 degrees into acceleration and turns, through a spring.
- Additive poses are added in mesh space for aim, local space for breath.

## Things that swing

| | When | Cost |
|---|---|---|
| **RigidBody node** | straps, holsters, coat tails with bones, hair tails. First choice | simulates only the bodies in its own small physics asset |
| SpringBone, Trail | one loose end, seen small | next to nothing |
| AnimDynamics | same as RigidBody, older. Skip | |
| KawaiiPhysics (plugin, MIT) | popular for skirts and hair | Linux not officially supported; 5.9 not confirmed. Skip on Linux |
| **Chaos Cloth** | a coat or dress seen from near | we found no official cost. One forum user reports 0.35 ms for one piece after simplifying it, others tens of ms with dense meshes. Use a coarse stand-in mesh and capsules |
| ML Deformer | muscles and tight clothes of a hero | you need many simulated poses to train on. Not for the first game |
| Physics Control, RigidBodyWithControl | hits, stumbles, dying bodies that keep their pose | plugin |

RigidBody in a proxy: set `OverridePhysicsAsset` to a small asset with only the swinging bones plus kinematic bodies for chest and thighs. In component space the body's own movement doesn't reach the straps: raise `ComponentLinearAccScale` (a vector, 0 by default) towards 1 or `SimSpaceSettings.WorldAlpha`. Draw it with `p.RigidBodyNode.DebugDraw 1`. No bones, no swing: a jacket skinned only to the spine will always be a shell.

## The engine's tools for agents

All through `ue_toolset`. [source] unless it says [tested]. The graph language is in a table in `unreal-blueprints` `reference/editing-blueprints.md`.

| Step | Tool | Can't |
|---|---|---|
| Write or read an Anim Blueprint [tested] | `AnimBlueprintDslToolset`: `Docs`, `Schema`, `Read`, `Write`, `Edit` | create an AnimGraph or layer parameters, spell custom blend graphs. **Nodes you leave out of the text are deleted**: `Read` first, `Edit` small parts. Event graph and functions go through the Blueprint toolset |
| Bones, controls and graph of a Control Rig | `AnimationAssistantToolset`, `ControlRigTools`: `create`, `import_bones_from_asset`, `add_control`, `create_node`, `connect_pins` | know what looks right |
| Keys, additive layers, baking, trails in Sequencer | its skills around `ControlRigSequencerEditorLibrary` and `SequencerAnimToolsEditorLibrary` (`PinSocketMotionTrail`, `SetTimePosingActive`) | trails need a few editor ticks before a picture shows them |
| Blend clips in a cutscene | `SequencerAnimMixerToolset`: `add_control_rig_to_layer`; the mixer has layers, masks, crossings where clips overlap | the mixer itself is experimental. Keep a plain animation track as a way back |
| Why did it blend there? | `RewindDebuggerToolset`: `OpenTraceFile`, `ListObjects`, `GetObjectProperties`, `SetScrubTime` | give bone poses or blend weights as numbers. Log those yourself |
| Physics asset for straps | `PhysicsAssetToolset`: `CreateFromMesh`, `RemoveBody`, `SetCapsule`, `AddConstraint`, `SetConstraintLimits`, `SetBodyPhysicsMode` | `CreateFromMesh` makes bodies for all bones: delete most |
| Cloth | `DataflowAgentToolset`: `ListDataflowTemplatesForAssetClass`, `CreateDataflowCompatibleAssetFromTemplate`, `AddNode`, `UpdateNode`; then `ChaosClothAssetToolset`: `CreateClothingAsset`, `AssignClothingToSection`, `GetLiveClothSimulationStats` | say how many milliseconds it costs (it counts particles). Measure with a trace |
| A film | `SceneCaptureToolset`: `RecordViewport` | `MediaToolset` reads films only on Windows |

### A state machine, from nothing to a walking body [tested]
1. `ue_python`: `f = unreal.AnimBlueprintFactory()`, `f.set_editor_property("target_skeleton", unreal.load_asset(".../SK_Mannequin"))`, then `unreal.AssetToolsHelpers.get_asset_tools().create_asset("ABP_Walk", "/Game/T", unreal.AnimBlueprint, f)`.
2. `ue_toolset`, one list: `BlueprintToolset.AddVariable` (`blueprint`, `variableName` `Speed`, `typeName` `Float`), `CompileBlueprint`, `AnimBlueprintDslToolset.Write` with the first text as `dsl`, `BlueprintDslToolset.Write` with the second, `CompileBlueprint`, `AssetToolset.SaveAsset`.
3. Set it as `anim_class` on the mesh of the character's default object, and walk with `ue_play`. Track the distance between the feet: it must change while he walks and settle when he stops. Ours read 32 cm standing, 90 walking, 32 again.

```
(animgraph `AnimGraph`
  (bind Loco (`StateMachine` :`Machine` `Locomotion`))
  (bind Output (`Root` :`Result` Loco)))
(statemachine `Locomotion` (entry `Idle`)
  (state `Idle` (bind Clip (`SequencePlayer` :`Sequence` "/Game/Anims/Idle")) (bind Out (`StateResult` :`Result` Clip)))
  (state `Walk` (bind Clip (`SequencePlayer` :`Sequence` "/Game/Anims/Walk")) (bind Out (`StateResult` :`Result` Clip)))
  (transition `Idle` `Walk` :`CrossfadeDuration` 0.2 (rule (> (`self.Speed`) 12.0)))
  (transition `Walk` `Idle` :`CrossfadeDuration` 0.2 (rule (< (`self.Speed`) 12.0))))
```
```
(event `self.BlueprintUpdateAnimation` (params (DeltaTimeX)) (set `self.Speed` (`KismetMathLibrary.VSizeXY` (`Actor.GetVelocity` :`self` (`self.GetOwningActor`)))))
```
With a C++ parent that has a `Speed`, the variable and the second text fall away. A node class of your own needs a `UAnimGraphNode_` class in an editor module before it can appear [source].

## Also in 5.9, not now

AnimGen (generative movement trained on your own clips), UAF (the new animation framework), Mover, ControlRigDynamics, ChaosClothGenerator: all marked experimental. Interesting, not a base for a game that ships.
