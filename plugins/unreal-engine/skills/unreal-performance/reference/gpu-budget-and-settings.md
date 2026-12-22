# GPU: passes, settings and what they really change

Values come from `Engine/Config/BaseScalability.ini` of 5.9 unless marked otherwise. Levels: 0 low, 1 medium, 2 high, 3 epic, Cine.
Put your own choices into `Config/DefaultScalability.ini`, section by section, and copy the engine's whole section first. A value in `[SystemSettings]` beats the quality level, so the level no longer changes it. [source]

## What we know from measuring

| Measured in our test project, 1440p output unless noted | |
|---|---|
| Whole frame, small rooms and one outdoor fight | 13 to 29 ms median, always GPU bound [tested] |
| Same kind of scene at 1080p | 5 to 11 ms [tested] |
| Hair lighting, head fills the picture | up to 16 ms [tested] |
| Render targets | 2.2 to 2.3 GB at 1440p, 1.05 GB at 1080p [tested] |
| Whole card in use by the game | up to 6.7 GB [tested] |

Published numbers, with their machine. None is for an RTX 4070, so use them for proportions.

| Pass | Number | Where |
|---|---|---|
| Lumen GI and reflections | 8 ms at level 3, 4 ms at level 2; each level costs about half of the one above | Consoles, 1080p inside [docs] |
| Lumen reflections replaced by screen space | saves 1 ms | Xbox Series S [docs] |
| Lumen reflections | about 4.3 ms; 1.5 ms with two filters off | RTX 3060, 1440p, one forum post [practice] |
| MegaLights, all direct light and shadows | 5.51 ms: 4.1 on surfaces, the rest on fog and glass | PS5, 1080p, 1 sample per pixel, 941 lights, async off [docs] |
| Nanite | 2.5 ms culling and raster, 2 ms materials | PS5, about 1400p, first UE5 demo, second-hand [practice] |
| TSR | 1.5 ms effective | Fortnite on PS5 and Series X [docs] |
| Volumetric fog | 1 ms at level 2 / 3 ms at level 3 | PS4 / GTX 970 [docs] |
| MegaLights sampling in 5.9 | 10 to 15 % faster than 5.8 | Release notes [docs] |

I could not confirm: costs for hair strands, virtual shadow maps or Substrate in milliseconds from a primary source.

## Resolution

- `r.TSR.History.ScreenPercentage`: 100 on levels 0 to 2, 200 on 3 and Cine. It is the first thing to take back if you run level 3.
- Below 50 % Epic calls it extreme upscaling, meant for targets above 4K. [docs] At 1440p stay at 58 % or more, about 835 lines. [judgement]
- Dynamic resolution, a set that works at 30 fps:

```ini
[SystemSettings]
r.DynamicRes.OperationMode=2
r.DynamicRes.FrameTimeBudget=33.3
r.DynamicRes.MinScreenPercentage=58
r.DynamicRes.MaxScreenPercentage=80
```
- The engine aims at budget x (1 - `r.DynamicRes.TargetedGPUHeadRoomPercentage`), default 10 %. With 33.3 it aims at 30 ms. Don't add your own reserve on top, or you give away picture. [source]
- It waits at least 8 frames between changes and reacts after 2 frames over budget. An explosion is over before it helps. [source]
- `MaxScreenPercentage` decides how much memory is reserved. 100 at 1440p costs memory you may never use. [source]
- A playing Level Sequence can bring its own frame budget and override yours. [source] `MovieSceneSequencePlayer.cpp`
- The CSV column `DynamicResolutionPercentage` shows what it did. The column is missing when it was off.

## Lumen

| Setting | 1 | 2 | 3 | What it does |
|---|---|---|---|---|
| `r.Lumen.FinalGatherMethod` | 0 | 1 | 1 | 0 is the irradiance field: cheap, soft, made for 60 fps on weaker machines |
| `r.Lumen.ScreenProbeGather.DownsampleFactor` | - | 32 | 16 | Pixels per probe. The main GI cost |
| `r.Lumen.Reflections.DownsampleFactor` | - | 2 | 1 | Reflection resolution |
| `r.LumenScene.DirectLighting.UpdateFactor` | 128 | 64 | 32 | How fast bounced light follows a switched lamp |
| `r.LumenScene.SurfaceCache.AtlasSize` | 2048 | 3584 | 4096 | Memory and detail of off-screen light |
| `r.Lumen.TranslucencyVolume.GridPixelSize` | 128 | 64 | 32 | GI in fog and glass |

- Level 3 GI with level 2 reflections is the first step down. Rough surfaces hardly show it. [judgement]
- Flickering lights make Lumen update its scene. A fast flicker with a high update factor looks late; that is the setting, not a bug.
- **Software against hardware.** Epic calls software tracing the fastest method and still recommends hardware as the default on consoles, because the quality is higher and the code got faster. [docs] Hardware needs `r.RayTracing=1`, compute skin cache, and under 100 000 instances. The acceleration structure is rebuilt each frame and costs memory.
- `r.Lumen.HardwareRayTracing` is the only switch between the two in 5.9; the separate ones per feature are gone. [docs]
- Hit lighting (`r.Lumen.HardwareRayTracing.LightingMode`) is for real mirrors. Epic advises against it in games unless materials are trivial. [docs]
- Software tracing needs mesh distance fields and walls of real thickness. Characters are not in the distance fields, so mirrors show them only while they are on screen.

## Virtual shadow maps

| Setting | 0 | 1 | 2 | 3 | Cine |
|---|---|---|---|---|---|
| `r.Shadow.Virtual.MaxPhysicalPages` | 512 | 512 | 2048 | 4096 | 8192 |
| Memory for it | 64 MB | 64 MB | 256 MB | 512 MB | 1 GB |
| `...SMRT.RayCountLocal` | 0 | 4 | 4 | 8 | 16 |
| `...SMRT.SamplesPerRayLocal` | 2 | 2 | 4 | 4 | 8 |
| `...ResolutionLodBiasDirectional` | 0 | 0 | 0 | -1.5 | -1.5 |
| `...ResolutionLodBiasLocalMoving` | 2 | 2 | 1 | 1 | 0 |
| `...ProjectionMethodDirectional` | 1 | 1 | 0 | 0 | 0 |

Memory is ours: 128 x 128 texels x 4 bytes x 2 layers per page. [source] `VirtualShadowMapCacheManager.cpp`

Two separate bills:
1. **Filling pages** grows with what moves. A light that moves or turns throws away all its pages. A moving mesh throws away every page its bounds touch. Animated characters and swaying materials do it every frame. [docs]
2. **Reading pages** grows with pixels x lights x rays, cached or not. A big light source with soft shadows over the whole screen is the worst case. [docs]

Do this, in order:
1. Cast no shadow from small props, from fill lights and from anything that moves without being looked at.
2. Keep lamps still and flicker the brightness. A swinging lamp is one hero light per scene.
3. Tight bounds, short `AttenuationRadius`, small cone angles.
4. Cloth, cables and plants that move by material: set World Position Offset Disable Distance, and `ShadowCacheInvalidationBehavior=Rigid` where the shadow may stay still.
5. Nanite on static props. Non-Nanite meshes are much dearer in shadow pages. [docs]
6. Then the numbers: `SMRT.RayCountLocal` 8 to 4, smaller `SourceRadius`, then pages.

New in 5.9 [source]: `r.Shadow.Virtual.ProjectionResolutionScale` (0.5 is half resolution with a depth-aware upscale; not used with one pass projection or hair), `r.Shadow.Virtual.AsyncProjection`, and an experimental `r.Shadow.Virtual.DynamicRes.TimeBudgetMs` that lowers shadow resolution to hold a time.
When the pool is 85 % full the engine lowers shadow resolution by itself, up to 2 steps. [source] Shadows that turn soft in a busy fight are that.

See it: `r.Shadow.Virtual.Visualize cache` (green cached, red drawn this frame, blue static only), `r.Shadow.Virtual.Stats 1`.

## MegaLights

- Status in 5.9: the 5.8 release notes call it production ready [docs, via search results], while the tooltip in the 5.9 source and Epic's page still say experimental. [source] `RendererSettings.h` Treat it as usable, with a test per light.
- Needs hardware ray tracing. Sun and moon stay with shadow maps unless you set `r.MegaLights.DirectionalLights 1`. Tracing against the global distance field was removed in 5.9. [docs]
- The cost hangs on resolution and samples, hardly on the number of lights. The quality drops where many lights overlap. `r.MegaLights.NumSamplesPerPixel` is 2 on levels 0 and 1, then 4; `DownsampleMode` 2, and 0 only on Cine.
- Shadows come from the ray tracing copy of a mesh. For better ones lower the fallback relative error, or turn on `r.RayTracing.RayTracingProxies.ProjectEnabled`, which the engine recommends. [source]
- Masked materials cast solid shadows beyond the screen unless `r.MegaLights.HardwareRayTracing.EvaluateMaterialMode=1`, which costs extra. [source]
- Water and local fog volumes are not supported. [docs]
- Look at it: `r.MegaLights.Visualize`, and the shadow caster quality view.
- Epic's own demo used meshes to shape light and had trouble with it. Their advice: shape light with light functions and step over the fixture with the ray end bias. [docs]

Set the lamp fix from Python (untested, names from source):
```python
import unreal
for actor in unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors():
    for light in actor.get_components_by_class(unreal.LocalLightComponent):
        if actor.actor_has_tag("ShadedLamp"):
            light.set_editor_property("override_ray_end_bias", True)
            light.set_editor_property("ray_end_bias", 12.0)   # cm, a little more than bulb to shade
```

## Nanite

- Default on in 5.9: skinned meshes, masked materials, tessellation, spline meshes, programmable raster. Default off and read-only at runtime: `r.Nanite.Foliage`, `AllowVoxels`, `AllowAssemblies`, `AllowTranslucency`. [source] `NaniteResources.cpp`
- Skinned Nanite has no morph targets, so faces stay classic. [docs] Bodies and crowds can use it.
- Masked and World Position Offset materials leave the fast path. Use real holes in the mesh where the mask covers a lot of screen.
- `r.Nanite.MaxPixelsPerEdge` 1 to 2 is a cheap test: if nothing gets faster, triangles are not your problem.
- `r.Nanite.Streaming.StreamingPoolSize` is in MB and doesn't include root pages. 512 was enough for small places. [tested]

## Hair

- Cost follows screen area. Budget the closest shot and give it nothing else expensive: few lights, shallow depth of field.
- Lights on hair add up, because every light that touches strands needs its own shadow trace. One key and one rim light per close-up. [judgement]
- Useful: `r.HairStrands.Voxelization.Raymarching.SteppingScale.Shadow` (bigger steps are cheaper and coarser), `r.HairStrands.SkyAO 0` (Epic: hardly visible, can be dear), `r.HairStrands.Visibility.MSAA.SamplePerPixel` (1 on levels 0 and 1, 4 on 2 and 3, 8 on Cine).
- `r.HairStrands.Shadow.CastShadowWhenNonVisible 0` stops work for hair that is off-screen. [source]
- Set LODs on the groom: strands, then strands with fewer curves, then cards, then a mesh. `r.HairStrands.UseCardsInsteadOfStrands 1` shows what cards look like. A groom without card data then vanishes. [source]
- Buffers grow with the hair's size on screen; one studio saw gigabytes in close-ups and Epic confirmed that freed ones linger. [practice]

## Fog, smoke, glass, particles

- Volumetric fog cells: `GridPixelSize` 16 on level 2, 8 on 3, 4 on Cine, with 64, 128, 128 slices. It sits in the **shadow** level; on 0 and 1 fog is off. Level 2 cells with level 3 shadows is a good mix: 1/8 of the cells.
- A light with a shadow costs about 3 times as much in fog as one without. [docs] Give `VolumetricScatteringIntensity` above 0 to two or three lights.
- Smoke is paid per pixel and layer. Ten soft clouds filling the view cost more than a thousand sparks. Count layers with the Quad Overdraw view.
- Niagara on the GPU for many simple particles; on the CPU under a few hundred, or when the game needs events back. A GPU system has a fixed cost even when it is tiny. [judgement]
- Give every system an effect type with a scalability setup and fixed bounds. Use `ENCPoolMethod::AutoRelease` for impacts.
- Turn off systems you can't see. In our test project smoke clouds that were scaled to nothing or hidden kept simulating. [tested]

## Substrate

Off by default in the engine (`r.Substrate=0`); new projects may turn it on in their ini. Two storage formats: blendable, at about the cost of the classic path but with one shading layer, and adaptive, which costs more the more layers are on screen. [docs] Changing it recompiles every shader.

## Async compute on Vulkan

On by default. Good for speed, bad for reading passes: work overlaps and times look wrong. Test hair and particles for single missing frames when it is on: film a few thousand frames and look for outliers. If you find some, `r.RDG.AsyncCompute=0`.
