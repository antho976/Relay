# Scripts for work on a map

Basics (spawning, finding, saving, loading, screenshots) are in `unreal-pipeline`, `python-level-recipes.md` and `editor-python.md`. This page has what a place needs on top. Run the snippets with `ue_python`. Names checked in the 5.9 headers, the snippets not run in this form unless tagged.

```python
import unreal
eas   = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les   = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
```

Rules:
- Stop play first. Ask before you change, change inside `unreal.ScopedEditorTransaction("...")`, then ask again.
- `unreal.Rotator(a, b, c)` is **roll, pitch, yaw**. Use the names.
- A struct (`settings`, `nanite_settings`, `body_instance`) is a copy: change it, then write it back.
- `EditorLevelLibrary` is deprecated. Use the subsystems.
- Folders: `Lighting`, `Volumes`, `Blockout`, `Environment`, `Gameplay`. Labels that a search can find.

## Read the sizes of the character
```python
cdo = unreal.get_default_object(unreal.EditorAssetLibrary.load_blueprint_class("/Game/Characters/BP_Player"))
cap, mov = cdo.get_editor_property("capsule_component"), cdo.get_editor_property("character_movement")
print(cap.get_unscaled_capsule_radius(), cap.get_unscaled_capsule_half_height(),
      {p: mov.get_editor_property(p) for p in ("max_walk_speed", "jump_z_velocity", "gravity_scale", "max_step_height", "crouched_half_height")})
```

## Put things on the ground
`LevelToolset` AddToSceneFromAsset has an option that does it for one. For many:
```python
def ground(x, y, ignore=(), top=2000.0):
    hit = unreal.SystemLibrary.line_trace_single(world, unreal.Vector(x, y, top), unreal.Vector(x, y, -2000),
        unreal.TraceTypeQuery.ECC_VISIBILITY, False, list(ignore), unreal.DrawDebugTrace.NONE, True)
    return hit.to_tuple()[5] if hit else None     # 5 is the impact point, 7 its normal

def drop(a):
    c, e = a.get_actor_bounds(False); p = ground(c.x, c.y, [a], c.z + e.z)
    if p: a.add_actor_world_offset(unreal.Vector(0, 0, p.z - (c.z - e.z)), False, False)
```
Start the trace below the ceiling, or everything lands on the roof.

## Along a line
```python
def along(spline_actor, mesh, step=250.0, folder="Environment/Fence"):
    s = spline_actor.get_component_by_class(unreal.SplineComponent); w = unreal.SplineCoordinateSpace.WORLD; n = 0
    with unreal.ScopedEditorTransaction("Along a line"):
        while n * step <= s.get_spline_length():
            r = s.get_rotation_at_distance_along_spline(n * step, w)
            a = eas.spawn_actor_from_object(mesh, s.get_location_at_distance_along_spline(n * step, w),
                                            unreal.Rotator(roll=0, pitch=0, yaw=r.yaw))
            a.set_actor_label(f"{mesh.get_name()}_{n:03d}"); a.set_folder_path(folder); n += 1
    return n
```
More than about a hundred: PCG, or one actor with an `InstancedStaticMeshComponent`.

## Still, solid, or neither
```python
with unreal.ScopedEditorTransaction("Mobility and clutter"):
    for a in eas.get_all_level_actors():
        f = str(a.get_folder_path())
        for c in a.get_components_by_class(unreal.StaticMeshComponent) if f.startswith("Environment") else []:
            if not a.actor_has_tag("Moves"): c.set_mobility(unreal.ComponentMobility.STATIC)
            if f.startswith("Environment/Clutter"):
                c.set_collision_profile_name("NoCollision")      # the profile survives saving [tested]
                c.set_editor_property("can_ever_affect_navigation", False)   # no setter in Python [tested]
```
Static is cheaper and keeps its shadow pages, even without baked light.

## Swap grey boxes for models
```python
def swap(prefix, mesh, folder):
    n = 0
    with unreal.ScopedEditorTransaction("Swap " + prefix):
        for a in eas.get_all_level_actors():
            if isinstance(a, unreal.StaticMeshActor) and a.get_actor_label().startswith(prefix):
                a.static_mesh_component.set_static_mesh(mesh); a.set_actor_scale3d(unreal.Vector(1, 1, 1))
                a.set_folder_path(folder); n += 1
    return n
```
It needs the same pivot in both: the engine's cube has it in the middle, pieces usually have it at a lower corner. `LevelToolset` ReplaceActorsWithAsset does the same for a list. With one plan file you don't swap, you build again.

## Nanite and collision for a folder of meshes
```python
sme = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem)
def prepare(folder, hulls=0):
    for p in unreal.EditorAssetLibrary.list_assets(folder, recursive=True, include_folder=False):
        m = unreal.EditorAssetLibrary.load_asset(p)
        if not isinstance(m, unreal.StaticMesh): continue
        ns = m.get_editor_property("nanite_settings")
        if not ns.get_editor_property("enabled"):
            ns.set_editor_property("enabled", True); m.set_editor_property("nanite_settings", ns)
        if sme.get_simple_collision_count(m) + sme.get_convex_collision_count(m) == 0:
            if hulls: sme.set_convex_decomposition_collisions(m, hulls, 16, 100000)     # hulls, corners, precision
            else:     sme.add_simple_collisions(m, unreal.ScriptCollisionShapeType.BOX)
        unreal.EditorAssetLibrary.save_loaded_asset(m)
```
Building many large meshes takes minutes. Do it in groups.

## Collision that a body likes

| Thing | Collision |
|---|---|
| Walls, floors, stairs | Boxes or few convex hulls. On stairs a sloping box under the steps stops the camera from jumping |
| Complex mesh | Bullets and foot placement only. *Use Complex As Simple* on ground makes feet catch on edges, and such a mesh can't be simulated |
| Edges of the place | An invisible block that stops only pawns. If it blocks every channel it also eats bullets and climbing checks [tested] |
| Trigger boxes | Ignore every channel, then overlap only `Pawn`. The ready-made *OverlapOnlyPawn* wasn't enough in our test project: shots still stopped in the air [tested] |
| Clutter under 20 cm | `NoCollision` |
| From Blender | Extra meshes called `UCX_<name>_01` (convex), `UBX_` (box), `USP_` (sphere), `UCP_` (capsule). The name after the prefix must match exactly [source] |

See it: `show Collision`, or the `PlayerCollision` capture.

## Navmesh

- `NavMeshBoundsVolume` round everything walkable, 2 m above and below. Spawned by a script it has a default brush, so scale it and check.
- Agent size: the config defaults are radius 34 and height 144, cells 25 cm in the class default, step 35. [source] The agent must be your enemy, not your player.
- Generation: *Static* when nothing changes, *DynamicModifiersOnly* when doors and barricades only switch areas, *Dynamic* when geometry moves.
- **Doors** [tested]: closed doors cut the ground in two, open ones trap people against the wall. Let doors not count for the navmesh, and let an open one give way to whoever walks into it. Enemies open it by code.
- Jumps and drops: a *Nav Link Proxy*, or automatic links (`bGenerateNavLinks`). With *DynamicModifiersOnly* automatic links can go through walls. [source]
- Keep people out: *Nav Modifier Volume* with `NavArea_Null`.
- Wait until `GetNumRemainingBuildTasks` is 0 and the tile count stops changing, then save.

## Save, and say what changed
```python
maps    = [p.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_map_packages()]
content = [p.get_name() for p in unreal.EditorLoadingAndSavingUtils.get_dirty_content_packages()]
unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
print(maps, content)
```
Look at the list first. It often contains something you never meant to touch.

## Relay's tools for this

| Tool | For |
|---|---|
| `ue_level_actors` | A quick list by class or name. `check: true` measures it: floating, buried, doubled, no mesh, blocked PlayerStart |
| `ue_screenshot` | Actors from named views: `{"actors": [...], "views": ["front", "top"], "isolate": true}` |
| `ue_play` | What it looks like from the player's height, in play |
| `ue_assets audit {path}` | Before you hunt a light or streaming fault: textures that can't stream, wrong compression, meshes without collision, dense meshes without Nanite, dead references |
| `ue_python console` | `show Navigation`, `show Collision`, `stat gpu`, `r.Nanite 0` for a comparison. Set it back afterwards |
| `ue_log` with `Error\|Warning` | After each build of the map |
