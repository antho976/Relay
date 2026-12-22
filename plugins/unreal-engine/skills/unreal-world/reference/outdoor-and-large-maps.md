# Outdoor light, landscape, plants and large maps

Tags as in `SKILL.md`. Read this when a place has daylight, ground that isn't built from pieces, or more map than fits in memory.

## The outdoor light set

| Actor | Settings that matter |
|---|---|
| Directional Light | Movable. *Atmosphere Sun Light* on, index 0. Source angle 0.5 is the real sun. Turning the actor is the time of day: pitch is negative while the sun is up |
| Sky Atmosphere | The defaults are the Earth. It colours the sun by its height, so keep the light itself white |
| Sky Light | Movable, *Real Time Capture* on |
| Exponential Height Fog | Density 0.01 to 0.05, falloff 0.2. Volumetric fog for beams, with the strength set on each lamp |
| Volumetric Cloud | Optional. Costs the card time, so measure it |
| Post Process Volume | One without bounds for the map, and bounded ones with a blend radius of 2 to 5 m for other exposures |

Use real units, then lamps from a data sheet fit. The default sun is 10 lux, which fits only relative light. [source, `DirectionalLightComponent.cpp`] Mixing both gives lamps that are invisible or burnt out.

Starting points for a daylight map [judgement]. Exposure for light E in lux: `EV100 ≈ log2(E / 2.5)`.

| Time | Sun pitch | Sun, lux | EV100, lowest to highest | Note |
|---|---|---|---|---|
| Noon | −60 to −80 | 100,000 | 14 to 15.5 | Hard shadows, flat shapes |
| Morning, afternoon | −25 to −40 | 100,000 | 13 to 15 | Shapes read best. First choice for play |
| Golden hour | −3 to −10 | 100,000, the atmosphere takes most of it | 10 to 13 | Warmth comes from the atmosphere |
| Overcast | −40 to −60 | 20,000 to 40,000, source angle 2 to 5 | 12 to 14 | The sky light does the work |
| Night with moon | moon −30 to −60 | 0.3 to 2, index 1 | −1 to 3 | The low end is real, the high end is readable |

By day, automatic exposure with a **narrow** range (at most 2 EV) is better than manual: the player goes in and out. The default range runs from −10 to 20 and makes it pump. [source]

A room with daylight: walls as in `lighting.md`, a bounded volume at EV100 6 to 10 that blends at the door. If it's too dark, add a lamp a person would have put there. A rect light in the window can stand in for the sky. *Skylight Leaking* at 0.05 to 0.2 is the last choice, because it greys the corners.

```python
import unreal
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
have = {a.get_class().get_name(): a for a in eas.get_all_level_actors()}

def one(cls, label, **rot):
    """The existing actor of this class, or a new one."""
    a = have.get(cls.static_class().get_name())
    if not a:
        a = eas.spawn_actor_from_class(cls, unreal.Vector(0, 0, 0), unreal.Rotator(**{**dict(roll=0, pitch=0, yaw=0), **rot}))
        a.set_actor_label(label); a.set_folder_path("Lighting")
    return a

with unreal.ScopedEditorTransaction("Outdoor light"):
    sun = one(unreal.DirectionalLight, "Sun", pitch=-35, yaw=40).get_component_by_class(unreal.DirectionalLightComponent)
    sun.set_mobility(unreal.ComponentMobility.MOVABLE)
    sun.set_editor_property("atmosphere_sun_light", True); sun.set_intensity(100000.0)
    one(unreal.SkyAtmosphere, "Sky")
    sky = one(unreal.SkyLight, "SkyLight").get_component_by_class(unreal.SkyLightComponent)
    sky.set_mobility(unreal.ComponentMobility.MOVABLE); sky.set_editor_property("real_time_capture", True)
    fog = one(unreal.ExponentialHeightFog, "Fog").get_component_by_class(unreal.ExponentialHeightFogComponent)
    fog.set_fog_density(0.02); fog.set_volumetric_fog(True)
    ppv = one(unreal.PostProcessVolume, "Exposure"); ppv.set_editor_property("unbound", True)
    s = ppv.get_editor_property("settings")
    for k, v in (("auto_exposure_min_brightness", 13.0), ("auto_exposure_max_brightness", 15.0)):   # EV100
        s.set_editor_property("override_" + k, True); s.set_editor_property(k, v)
    ppv.set_editor_property("settings", s)
```
By hand: *Window > Env. Light Mixer* adds missing parts.

## Landscape

Ground for an area of ten minutes is better modelled, with Nanite. Use a landscape from about 200 m upwards, or when roads and hills still change. [judgement]

| Vertices | Quads a section | Sections a component | Components | Size at scale 100 |
|---|---|---|---|---|
| 505 × 505 | 63 | 2 × 2 | 4 × 4 | 0.5 km |
| 1009 × 1009 | 63 | 2 × 2 | 8 × 8 | 1 km |
| 2017 × 2017 | 63 | 2 × 2 | 16 × 16 | 2 km |
| 4033 × 4033 | 63 | 2 × 2 | 32 × 32 | 4 km |
| 8129 × 8129 | 127 | 2 × 2 | 32 × 32 | 8 km |

One vertex a metre at scale 100, and about ±256 m of height at Z scale 100.

**By script.** No agent toolset for landscapes exists. [source] What does:
- With a landscape in the map: `landscape_import_heightmap_from_render_target(target, import_height_from_rg_channel, edit_layer_index)`, the same with `weightmap` for a paint layer, and `editor_apply_spline` to press a road into it. [source, `LandscapeProxy.h`] Draw the height into a render target with a material. Not tried by us.
- A new one from nothing: `ALandscape::Import` in editor C++. [source] Or a person once: mode *Landscape > Manage > New*, then scripts do the rest.
- Heightmaps are 16-bit grey PNG or RAW. Eight bits give terraces.

**Paint layers.** The names in the material's *Landscape Layer Blend* must match, and each needs a Layer Info asset, or the paint stays black. Four to eight layers a component: each costs texture reads.

**Grass** comes from a *Landscape Grass Type* and the *Landscape Grass Output* node. No collision. A *Landscape Visibility Mask* on a masked material makes holes for caves. `bEnableNanite` is off by default. [source] Landscape patches (a plugin) press a shape into the ground and move with the mesh.

## Plants and scattering

| Need | Use |
|---|---|
| Grass everywhere on a landscape | Grass type |
| Rules: by slope, away from roads, along a wall | PCG |
| A few hundred plants at known places | `InstancedFoliageActor.add_instances_and_wait(world, foliage_type, transforms)`, all in one call, because each call rebuilds the tree [source] |
| The tree he hides behind | A single actor |

The old *Procedural Foliage Spawner* still sits behind a switch in the experimental editor settings. [source] Don't start with it.

A PCG scatter graph: *Get Landscape Data* or *Surface Sampler* → filter by slope and height → *Difference* with roads and houses → *Transform Points* (turn, ±5 to 15 % size) → *Self Pruning* → *Static Mesh Spawner*. For fences and kerbs: *Get Spline Data* → *Spline Sampler*. Build it with `PCGToolset`: CreateGraph, AddNode, ConnectNodePins, SpawnGraphInstance, WaitForGraphInstance, then look at GetNodeDataView. In a large map switch on *Is Partitioned*. Generate in the editor and save, unless the world changes while playing. The engine's own notes for agents are in `Engine/Plugins/PCG/Skills`.

Wind is world position offset. It redraws shadow pages every frame and Lumen's software tracing ignores it, so limit its distance and leave it off small plants.

## Large maps

World Partition pays off when the map no longer fits in memory, or when several people or agents work in it at once: every actor becomes its own file.

- **Make one**: `LevelToolset` CreateLevel with `bWorldPartition=true`. **Convert one**, on a copy, first with the report only:
  `UnrealEditor-Cmd Game.uproject /Game/Maps/Town -run=WorldPartitionConvertCommandlet -AllowCommandletRendering -ReportOnly`
- **Where the changes go**: `Content/__ExternalActors__/` and `__ExternalObjects__/`, not the `.umap`. Commit those folders, or the map is empty for everyone else.
- **Python sees only loaded actors.** `WorldPartitionBlueprintLibrary.get_actor_descs()` lists all, with guid, label, bounds and folder. `load_actors([guid])` loads them, `pin_actors` keeps them. [source]
- **Always there**: `is_spatially_loaded = False` on managers and anything that code looks for.
- **Data layers** switch a place between two states (whole and burnt). Agents: `LevelToolset` CreateDataLayerAsset(path, bIsRuntime), AddActorsToDataLayer. [source] Data layers need a World Partition map. In the game:

```cpp
#include "WorldPartition/DataLayer/DataLayerManager.h"
if (UDataLayerManager* Layers = UDataLayerManager::GetDataLayerManager(this))
	Layers->SetDataLayerRuntimeState(BurntLayer /* const UDataLayerAsset* */, EDataLayerRuntimeState::Activated);
```
- **Distant versions (HLOD)** for what is not loaded. Old ones show old buildings on the horizon, so rebuild after big changes:
  `UnrealEditor-Cmd Game.uproject /Game/Maps/Town -run=WorldPartitionBuilderCommandlet -Builder=WorldPartitionHLODsBuilder -SetupHLODs -BuildHLODs -AllowCommandletRendering`
- **Navmesh** for such maps: the switch *IsWorldPartitionedNavMesh* and the builder `WorldPartitionNavigationDataBuilder`. [source]
- **Level Instances** repeat a room with its logic, and changing one changes all. Agents: `LevelToolset` CreateLevelInstance, EditLevelInstance, CommitLevelInstance. A *Packed Level Actor* joins static meshes for drawing. Use it when nothing in it moves.
- Don't mix World Partition with sublevels of the old kind in one map.

## When something looks wrong outside

| You see | It is | Do |
|---|---|---|
| A black sky or a black sky light | Nothing captured | Real time capture on, or `recapture_sky()` |
| Buildings lit, interiors black | The sun lets the exposure close | A bounded volume inside, and lamps |
| Shadows of trees swim | Wind redraws the shadow pages | Limit the distance of the wind |
| Old houses far away | Old HLODs | Build them again |
| Actors missing for a script | Their region isn't loaded | Load by guid first |
| Ground repeats from a hill | One tile size | Second, larger tiling, and a soft brightness change over 20 to 50 m |
