# Clips, skeletons, retargeting: by script

Binary assets, but nearly all of it can be done from the editor's Python (`ue_python`). Function names checked in 5.9 [source]; only the first recipe has run in our test project [tested]. Run `help(unreal.<Class>)` when a name is refused, and try one asset before a hundred.

## What belongs to what

- A clip belongs to a **skeleton**. Meshes with the same bone tree can share one. Others: retarget, or name them compatible in the skeleton's settings.
- Sockets, slot names, virtual bones, sync marker and curve names live on the skeleton. A socket may also sit on one mesh only.
- **Different proportions on one skeleton** need to be said: the clip's `retarget_source_asset` = the mesh it was made on. Without it the engine takes the clip for one of the standard body and scales it a second time: hands miss by centimetres. [tested]

## Write a clip without FBX

No axes, no scale, no import options to guess. The way for clips made by a model or by code. [tested]

```python
import unreal
def write_clip(path, mesh, fps, tracks, root_motion=False):
    """tracks: {bone: ([positions], [quaternions x y z w])} relative to the parent, cm; n + 1 keys for n frames."""
    folder, name = path.rsplit("/", 1); skeleton = mesh.get_editor_property("skeleton")
    if unreal.EditorAssetLibrary.does_asset_exist(path): seq = unreal.load_asset(path)          # keep the asset, references stay alive
    else:
        f = unreal.AnimSequenceFactory(); f.set_editor_property("target_skeleton", skeleton); f.set_editor_property("preview_skeletal_mesh", mesh)
        seq = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, unreal.AnimSequence, f)
    n = max(len(q) for _, q in tracks.values()) - 1; c = seq.get_editor_property("controller"); c.open_bracket("Write clip", False)
    try:
        c.remove_all_bone_tracks(False); c.set_frame_rate(unreal.FrameRate(fps, 1), False); c.set_number_of_frames(unreal.FrameNumber(n), False)
        for bone, (p, q) in tracks.items():
            p = [unreal.Vector(*x) for x in p]; q = [unreal.Quat(*x) for x in q]; p = p * (n + 1) if len(p) == 1 else p; q = q * (n + 1) if len(q) == 1 else q
            assert c.add_bone_curve(bone, False) and c.set_bone_track_keys(bone, p, q, [unreal.Vector(1, 1, 1)] * (n + 1), False), bone
    finally: c.close_bracket(False)
    seq.set_editor_property("retarget_source_asset", mesh); unreal.AnimationLibrary.set_root_motion_enabled(seq, root_motion)
    unreal.EditorAssetLibrary.save_loaded_asset(seq); return seq
```
Read it back: `unreal.AnimPoseExtensions.get_anim_pose_at_frame(seq, i, options)` with `optional_skeletal_mesh` set, then `get_bone_pose(pose, "hand_r", unreal.AnimPoseSpaces.WORLD)`. Compare with what you sent. Over 0.5 cm: wrong mesh, wrong parent space or a missing bone.

FBX goes through Interchange by default (`Interchange.FeatureFlags.Import.FBX`), which may ignore options set on `FbxImportUI`. Import one file, measure, then the rest. `SkeletalMeshToolset.ImportFile` brings in meshes.

A glb comes in with `ue_model {art, into}`, the second time too: any other way leaves the old clips, or puts one clip's movement into another (`unreal-pipeline`, `reference/editor-python.md`).

## Blend spaces

No more dragging samples by hand: `BlendSpaceScriptingLibrary` and `BlendSpaceController` are in the engine.

```python
f = unreal.BlendSpaceFactory1D(); f.set_editor_property("target_skeleton", skeleton)            # 2D: BlendSpaceFactoryNew, unreal.BlendSpace
bs = unreal.AssetToolsHelpers.get_asset_tools().create_asset("BS_Walk", "/Game/Anims", unreal.BlendSpace1D, f)
axis = unreal.BlendParameter(); [axis.set_editor_property(k, v) for k, v in dict(display_name="Speed", min=0.0, max=400.0, grid_num=4).items()]
def sample(clip, x, y=0.0):
    s = unreal.BlendSample(); s.set_editor_property("animation", unreal.load_asset(clip)); s.set_editor_property("sample_value", unreal.Vector(x, y, 0)); return s
assert unreal.BlendSpaceScriptingLibrary.setup(bs, [axis], [sample("/Game/Anims/Idle", 0), sample("/Game/Anims/Walk", 165), sample("/Game/Anims/Jog", 350)]) == 3
unreal.EditorAssetLibrary.save_loaded_asset(bs)
```
Put each clip at **its own** speed. Direction runs -180 to 180 with the backward clip at both ends, or with wrapping on. Feet stay in step only with sync markers or equal cycles.

## Notifies, curves, settings

`unreal.AnimationLibrary`: `add_animation_notify_track`, `add_animation_notify_event(seq, track, time, class)`, `add_animation_notify_state_event(seq, track, start, length, class)`, `remove_animation_notify_events_by_track`, `get_animation_notify_events`, `add_animation_sync_marker`, `add_curve`, `add_float_curve_keys`, `set_rate_scale`, `set_root_motion_enabled`, `set_additive_animation_type`, `set_additive_base_pose_type`, `set_bone_compression_settings`, `get_sequence_length`. A C++ notify class: `unreal.load_class(None, "/Script/MyGame.AnimNotify_Footstep")`.

All clips of one skeleton:
```python
flt = unreal.ARFilter(class_paths=[unreal.TopLevelAssetPath("/Script/Engine", "AnimSequence")], package_paths=["/Game/Characters"], recursive_paths=True)
clips = [a.get_asset() for a in unreal.AssetRegistryHelpers.get_asset_registry().get_assets(flt) if "SK_Hero" in str(a.get_tag_value("Skeleton"))]
```

## Sockets

```python
smes = unreal.get_editor_subsystem(unreal.SkeletalMeshEditorSubsystem); mesh = unreal.load_asset("/Game/Characters/Hero/SKM_Hero")
for s in smes.list_sockets(mesh): print(s)
smes.add_socket(mesh, "hand_r_palm", "hand_r", unreal.Transform(location=[8, -2, 3]), False)     # last: True puts it on the skeleton, for every mesh
print(smes.get_socket_properties(mesh, "hand_r_palm"))                                         # set_socket_properties takes the same text form back
unreal.EditorAssetLibrary.save_loaded_asset(mesh)
```
The same as tools: `SkeletalMeshToolset` with `AddSocket`, `SetSocketTransform`, `GetSocketNames`, `RemoveSocket`. By hand: Skeleton editor > right-click the bone > Add Socket.

## Retarget

```python
at = unreal.AssetToolsHelpers.get_asset_tools(); d = "/Game/Retarget"
a = at.create_asset("IK_From", d, unreal.IKRigDefinition, unreal.IKRigDefinitionFactory()); b = at.create_asset("IK_To", d, unreal.IKRigDefinition, unreal.IKRigDefinitionFactory())
r = at.create_asset("RTG_From_To", d, unreal.IKRetargeter, unreal.IKRetargetFactory())
unreal.IKRetargetBatchOperation.auto_generate_retarget_assets(source_mesh, target_mesh, a, b, r)     # experimental: chains, mapping, pose
i = unreal.IKRetargetBatchOperationInputs()
for k, v in dict(assets_to_retarget=asset_datas, source_mesh=source_mesh, target_mesh=target_mesh, ik_retarget_asset=r, suffix="_Hero", target_path="/Game/Characters/Hero/Anims").items(): i.set_editor_property(k, v)
for x in unreal.IKRetargetBatchOperation.run_batch_retarget_with_results(i): print(x.get_editor_property("status"), x.get_editor_property("reason"))
```
- The automatic set-up leaves the **IK pass off**. Feet and hands then land where the proportions put them. Turn it on with `IKRetargeterController.set_retarget_op_enabled` when feet slide or hands miss.
- The retargeter is a stack of ops. `IKRetargeterController.get_controller(r)`: `add_default_ops`, `auto_map_chains`, `set_source_chain`, `auto_align_all_bones`, `snap_bone_to_ground`, `validate_retargeter`. Chains: `IKRigController`.
- Both retarget poses must match. A-pose against T-pose gives arms that float off or sink into the body.
- `DuplicateAndRetarget` is deprecated since 5.8.

## Memory and time

- Compression: the ACL codec is the default. Change it only when you see fingers or contacts drift.
- `bEnableUpdateRateOptimizations` on the mesh lets far characters skip updates. `OnlyTickPoseWhenRendered` for people without effect on the rules.
- Crowds: AnimationBudgetAllocator plugin, `USkeletalMeshComponentBudgeted`, `a.Budget.Enabled 1`.
- A body in parts: `SetLeaderPoseComponent` on the parts instead of one graph each.
- Look: `stat anim`, `showdebug animation`, a trace with the `animation` channel (`unreal-performance`).
