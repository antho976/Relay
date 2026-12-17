# Building maps by script, and checking them by machine

Tags as in `SKILL.md`. How to start the editor and its MCP server is in `unreal-pipeline`.

## One plan, four users

Keep the layout in one plain Python file, in metres, with no import of Blender or Unreal. Four scripts read it:

1. the grey version (boxes),
2. the Blender script that makes the models,
3. the Unreal script that builds the map,
4. the tests (route, items, widths).

We work this way: a wall moved in the plan moves everywhere. [tested]

```python
# plan.py: metres, x east, y north
WALLS  = [dict(a=(0, 0), b=(15, 0), h=3.35, t=0.40, holes=[dict(at=6.0, w=1.20, h=2.20, sill=0)])]
ROUTE  = [(2, 1), (6.6, 1), (6.6, -4), (12, -9)]
ITEMS  = [dict(name="medicine", at=(11.2, -8.4, 0.9))]
LAMPS  = [dict(at=(6, -3, 2.9), lm=3350, k=4000, why="36 W tube")]
```

### Rules for the map script
- **Rebuild, don't patch.** Delete what the script made, then place it again. Mark its actors with a tag. Never touch actors tagged as hand-made or as gameplay.
- Same input, same map: seed every random number.
- Put meshes in by their full path, set folder and label, set static mobility for what never moves.
- Set the collision **profile**, not only "collision enabled", which was lost on saving. [tested]
- Build the navmesh, wait until the tile count holds still, then save. [tested]
- Load the map again and count the actors. A file that saved badly looks fine until then.
- Maps and folders loaded by name from code go into the cook list.

### Level, sublevels, World Partition
For a place that takes ten minutes, use one normal map without World Partition. Binary map files can't be merged, so one agent at a time owns one.

To go from one place to the next without a black screen, load the next one while the player is in a room he can't see out of: `ULevelStreamingDynamic::LoadLevelInstanceBySoftObjectPtr`. Then:
- check that its actors got `BeginPlay` (ours did not, and doors and sounds were dead), [tested]
- put the load behind a slow door or a squeeze,
- keep `s.LevelStreamingActorsUpdateTimeLimit` (5 ms a frame by default [source, `CoreSettings.cpp`]) or lower at 60 fps,
- unload the old one. Hiding it leaves its actors ticking and its textures in memory.

Keeping several places loaded at once is fine while you build. At 12 GB it isn't a plan for a whole game.

### Instancing and PCG
Nanite already joins equal meshes, so hundreds of separate actors cost mainly game-thread and loading time. Join small repeated things (bottles, bricks, litter) in an `InstancedStaticMeshComponent`. Keep what the player touches as an actor.

PCG is on by default in 5.9 and neither beta nor experimental. Its Python and Geometry Script bridges are beta, its biome plugin experimental. [source, `.uplugin` files] 5.9 adds a node that samples the navmesh [docs]: useful to keep litter off the route. Anything you move by hand in PCG output is lost at the next generation. Change the graph, or place that thing yourself.

## Which engine toolset for which step

All of these are experimental and come with `AllToolsets`. Names are read in the source. [source] We used Python, level, capture and navmesh questions; the rest nobody here has tried.

| Step | Toolset and tools | What it can't do |
|---|---|---|
| Grey boxes | `PrimitiveToolset` AddCube, AddCylinder, AddSphere, AddCone | Doors in walls |
| Simple shapes as editable meshes | `GeometryToolset` append_box, append_cylinder, append_sphere, append_cone, append_torus, append_disc | **No booleans**, though its description promises them. Use Geometry Script through `execute_python`, or Blender |
| Place and find | `LevelToolset` AddToSceneFromAsset, FindActors (by name, class, tag, box), RemoveFromScene, SaveCurrentLevel | Many at once: use Python |
| Reuse a room, switch a state | `LevelToolset` CreateLevelInstance, CreateDataLayerAsset, AddActorsToDataLayer | Data layers without World Partition |
| Compare two maps | `LevelToolset` Diff, `ActorToolset` Diff | |
| Does a body fit here? | `LevelToolset` SweepWorld with start equal to end and a collision profile. A hit means it doesn't fit | Without a profile it sees only surfaces: a capsule inside a solid hits nothing |
| What is under this point? | `LevelToolset` TraceWorld | |
| Import and mesh settings | `StaticMeshToolset` ImportFile, GetTriangleCount, GetBounds, SetNaniteEnabled, GenerateConvexCollisions | Texel density |
| Navmesh islands | `NavMeshToolset` GetReachableArea, FindPath, ProjectPointToNavMesh, FindDistanceToWall, ListNavLinks | Building it. It only reads |
| Why is there a hole in the navmesh? | `NavMeshToolset` QueryNavOctree | |
| Scatter | `PCGToolset` CreateGraph, AddNode, ConnectNodePins, SpawnGraphInstance, WaitForGraphInstance, GetNodeDataView | Judge the result |
| Pictures | `SceneCaptureToolset` Capture(World, Camera, Mode, Options) | Same look as the game: no history between frames, no settings from the camera's own post process |
| Pictures of a problem | the same, Mode `PlayerCollision`, `LightingOnly`, `DetailLighting`, `BaseColor`, `LightComplexity`, `VisualizeGlobalDistanceField`, `VisualizeVirtualShadowMap`, `VisualizeNanite` | Texel density: no capture mode. `EditorAppToolset` SetViewportViewMode with *Required Texture Resolution*, then CaptureEditorViewport, shows where textures are too big or too small |
| A film of the viewport | `SceneCaptureToolset` StartViewportRecording | Off-screen use unproven. On Linux it needs an ffmpeg with H.264 |
| Masks and textures | `TextureGraphToolset` CreateTextureGraph, AddNode, ConnectPins, ExportTextureGraph | Warn you: changing a pin's type drops its links silently. Look at each export |
| Steam, dust, drips | `NiagaraToolsets` CreateNiagaraSystem from a template, AddModule, SetVariable, GetStackIssues | Lightweight emitters, data channels |
| Cost | `PerfToolset` TriggerGPUProfile, GetFrameTimings | Speak for the packaged game |

One of Epic's own lighting notes for agents says automatic exposure is off when no limits are set. The source says otherwise. Treat these notes as hints and check them.

## Checks

The scripts below use names from the 5.9 headers and were **not run** by us in this form. Try them on a copy. They run in the editor through `execute_python`, with the map open and play stopped. The last line is an expression, because the tool returns that.

```python
import json, math, unreal
W   = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
ALL = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
VIS = unreal.TraceTypeQuery.TRACE_TYPE_QUERY1
OFF = unreal.DrawDebugTrace.NONE
V   = unreal.Vector

def ray(a, b, ignore=()):                       # a hit, or None
    return unreal.SystemLibrary.line_trace_single(W, a, b, VIS, False, list(ignore), OFF, True)
def at(hit):  return hit.to_tuple()[5]          # impact point
```

### Can everything be reached?
```python
def reach(start, goals, slack=110):
    """goals: {name: Vector in cm}. Lists what the navmesh doesn't lead to, there and back."""
    bad = []
    for name, g in goals.items():
        for a, b, way in ((start, g, "there"), (g, start, "back")):
            p = unreal.NavigationSystemV1.find_path_to_location_synchronously(W, a, b)
            pts = list(p.path_points) if p else []
            if not pts or p.is_partial() or math.hypot(pts[-1].x - b.x, pts[-1].y - b.y) > slack:
                bad.append((name, way))
    return bad
```
**Never take the height of a thing from a person who stands there.** A capsule can stand 2 cm off the floor, and things placed by its feet float. Trace down to the surface. Then look for a gap between the thing and its shadow. [tested]

Give the floor point next to an item, not the item on its shelf. `slack` is the length of an arm. One-way drops belong on a written list.

The navmesh proves less than a body. After this, let the real character walk the route in the running game, both ways. We do this with a robot and list every point it misses by more than 110 cm. [tested] Also check doors: closed ones cut the path unless they are set up as links.

### How wide is it?
```python
def widths(points, height=100, limit=110):
    """Free width across the route every 25 cm."""
    out = []
    for a, b in zip(points, points[1:]):
        d = b - a; n = max(1, int(d.length() / 25)); side = V(-d.y, d.x, 0).normal()
        for i in range(n):
            c = a + d * (i / n) + V(0, 0, height)
            l, r = ray(c, c + side * 300), ray(c, c - side * 300)
            w = (at(l) - c).length() if l else 300
            w += (at(r) - c).length() if r else 300
            if w < limit: out.append((round(c.x), round(c.y), round(w)))
    return out
```

### What floats?
```python
def floating(gap=3):
    """Meshes whose slightly larger box touches nothing at all."""
    out = []
    for a in ALL:
        if not isinstance(a, unreal.StaticMeshActor): continue
        c, e = a.get_actor_bounds(False)
        hit = unreal.SystemLibrary.box_trace_single(W, c, c + V(0, 0, .1), e + V(gap, gap, gap),
              unreal.Rotator(), VIS, True, [a], OFF, True)
        if not hit: out.append(a.get_actor_label())
    return out
```
It misses a thing that floats beside a wall, and it accuses things that stand on objects without collision. So look at its list, and look at the pictures too.

### Lamps
```python
def lamps(points, limit=4):
    """Lamps without a shadow, and places on the route that too many shadowed lamps reach."""
    ls = [c for a in ALL for c in a.get_components_by_class(unreal.LocalLightComponent)]
    bare = [c.get_owner().get_actor_label() for c in ls if not c.get_editor_property("cast_shadows")]
    sh = [(c.get_world_location(), c.get_editor_property("attenuation_radius")) for c in ls
          if c.get_editor_property("cast_shadows")]
    busy = [(round(p.x), round(p.y), n) for p in points
            if (n := sum((q - p).length() < r for q, r in sh)) > limit]
    return dict(total=len(ls), no_shadow=bare, busy=busy)
```
It ignores cones and walls, so it counts too many. Use the `LightComplexity` picture for the truth.

### Texel density
5.9 can measure it for each triangle: `GetMeshUVDistortionMetrics` with the metric *Texel Density*, which gives texels per cm. [source, `MeshUVFunctions.h`]
```python
def density(mesh, texture=2048, tiling=1.0, scale=1.0):
    """Texels per metre: 5th, 50th and 95th percentile of the triangles. tiling: the material's own factor. scale: the actor's."""
    dm = unreal.new_object(unreal.DynamicMesh)
    unreal.GeometryScript_AssetUtils.copy_mesh_from_static_mesh_v2(
        mesh, dm, unreal.GeometryScriptCopyMeshFromAssetOptions(), unreal.GeometryScriptMeshReadLOD())
    _, metric, ok, _ = unreal.GeometryScript_UVs.get_mesh_uv_distortion_metrics(
        dm, 0, unreal.GeometryScriptMeshSelection(), unreal.GeometryScriptUVDistortionMetric.TEXEL_DENSITY, texture)
    v = sorted(x * 100 * tiling / scale for x in unreal.GeometryScript_List.convert_scalar_list_to_array(metric)
               if x >= 0 and math.isfinite(x)) if ok else []
    return [round(v[int(len(v) * q)]) for q in (.05, .5, .95)] if v else None
```
A wide gap between the first and the last number means stretching. Materials that project in world space don't use UVs, so this says nothing about them: there the density is `texture size / tile size in metres`.

### Run them
```python
start = V(200, 100, 10)
json.dumps(dict(reach=reach(start, {"exit": V(1200, -900, 10)}), floating=floating()))
```

### Also worth a check
- **Missing collision**: capture `PlayerCollision` from each route camera and put it beside the normal picture. What is missing in the first one can be walked through.
- **Holes to the outside**: from each route point, 200 rays in all directions. Those that hit nothing go to the sky. Inside a room that means a hole.
- **Lock order**: a graph search over rooms, where an edge opens only with its key. Run it over every order of visits.
- **Same shape twice**: hash of mesh and material per view, and a list of those seen more than four times.
- **Budget**: triangles, textures over 4096, lamps and particles, written to a file on each build, so that you see growth.
- **Light leaks**: switch off the lamps of one room and capture `LightingOnly`. What is still bright comes through a wall.

## Test order

Cheap first: the plan (no engine, seconds), then the map (editor, a minute), then the walk in the running game, then eight pictures, then the packaged build for speed, and last the person. Don't hand over a place that failed an earlier step.
