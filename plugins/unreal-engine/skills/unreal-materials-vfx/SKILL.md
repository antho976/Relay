---
name: unreal-materials-vfx
description: Unreal Engine 5.9 materials, textures and Niagara - domains, blend and shading models, instances and parameters, Substrate, usage flags, texture settings, dynamic materials from code, decals, post process, building material graphs and Niagara systems with Python and the engine's toolsets, spawning, scalability, shader cost. Use when creating or editing materials, shaders, textures, particles, VFX or decals, for a grey checkerboard in a package, or to cut GPU cost.
---

# Materials and VFX

Checked against the 5.9 source, not run, except where a line says [tested].
[source] = read in the engine, [judgement] = our opinion.

Materials and Niagara systems are binary, but you can build and read both. Ways, best first:

| Job | First choice | Second | By hand |
|---|---|---|---|
| Material graph | `ue_python` with `MaterialEditingLibrary`: a script can be kept in git and run again | `EditorToolset.MaterialToolset` | Material Editor |
| Material instance | the same library | `EditorToolset.MaterialInstanceToolset` | Details panel |
| Texture settings, import | Python | `EditorToolset.TextureToolset` (`ReadTexture` gives you the picture) | Texture editor |
| Procedural texture | `TextureGraphToolset` | a generated file, imported | Texture Graph editor |
| Niagara system | `NiagaraToolsets.NiagaraToolset_System` | change the user parameters of an existing system | Niagara editor |
| Parameters and spawning in the game | C++ | Blueprint | |

The toolsets are experimental and need setup: see `unreal-pipeline`, `reference/engine-tools.md`.
Nobody has tried the material and Niagara ones for us. [source]

References:
- `reference/material-python.md` before any scripted material work.
- `reference/niagara-cookbook.md` before any VFX work.

Related: `unreal-audio` (impacts need sound), `unreal-gas` (Gameplay Cues), `unreal-multiplayer`,
`unreal-performance`, `unreal-world` (light and what looks real).

## The tools for this

Claude shows only their names until they are loaded. Load these in one go with ToolSearch: `select:mcp__unreal__ue_screenshot,mcp__unreal__ue_film,mcp__unreal__ue_play,mcp__unreal__ue_search_assets,mcp__unreal__ue_python,mcp__unreal__ue_property,mcp__unreal__ue_profile,mcp__unreal__ue_asset_audit`.

| Tool | What it gives you |
|---|---|
| `ue_screenshot` | a picture from any place in the level |
| `ue_film` | film the running game without a window: the film with sound, a still per shot, every joint in every frame, and a list of freezes, jumps and hands or feet inside things |
| `ue_play` | play the game: press keys, take pictures, read values while it runs |
| `ue_search_assets` | find assets by name, class or folder |
| `ue_python` | run Python in the editor: create, change and save assets |
| `ue_property` | read or set one property of an object |
| `ue_profile` | frame, game, draw and GPU times while the game runs |
| `ue_asset_audit` | oversized textures, missing references, source files newer than their import |

For Niagara and texture graphs the engine has agent tools of its own, in a running editor: `unreal-pipeline`, `reference/engine-tools.md`.

## Usage flags: the grey checkerboard

A material works only on the kinds of mesh it was compiled for: skeletal mesh, morph targets,
Nanite, clothing, Niagara sprites, spline mesh, hair and so on.

- In the editor a missing flag is set **in memory only**. Everything looks right. The package
  then shows the grey checkerboard, because nobody saved the material. [tested]
- The packaged game logs `missing usage flag` and `Default Material will be used in game`.
  Search the log of every package for it. [source: Material.cpp]
- In a map check the same fault reads `was missing the usage flag`.

Set the flags in the script that makes the material, then save:
```python
mel, U = unreal.MaterialEditingLibrary, unreal.MaterialUsage
for usage in (U.MATUSAGE_SKELETAL_MESH, U.MATUSAGE_MORPH_TARGETS, U.MATUSAGE_NANITE):
    mel.set_base_material_usage(mat, usage, True)
mel.recompile_material(mat)
unreal.EditorAssetLibrary.save_loaded_asset(mat)
```
`set_material_usage` is deprecated. From 5.8 so is direct access to `bUsedWith...` in C++.
An instance can override a flag with `set_material_usage_override`. Each flag costs shaders, so
set the ones you need and no more.

## Substrate in 5.9

Substrate replaces the fixed shading models with slabs that can be layered. Look into
`Config/DefaultEngine.ini` before you touch a material:

- The variable `r.Substrate` is 0 by default, but **projects created in 5.7 or later get
  `r.Substrate=True` written into their config**. Older projects stay as they were. [source: GameProjectUtils.cpp]
- `r.Substrate.ProjectGBufferFormat=0` (Blendable GBuffer) is what new projects get: one closure
  per pixel, cheap. `1` (Adaptive) allows the layered looks and costs more.
- With Substrate on, the old inputs (Base Color, Roughness...) still work and are converted.
  Use slabs only for a surface that needs them: coats, fuzz, thin films.
- Switching either setting recompiles every shader of the project and can change the look. Never do
  it as a side effect of another task.

## Surface inputs: what is easy to get wrong

- Dielectric base colour stays roughly within 50 to 240 sRGB. Nothing real is pure black or white.
- Metallic is 0 or 1, in between only at edges. Specular stays 0.5.
- Roughness decides whether a surface looks real. Drive it with a texture.
- Pack AO, roughness and metallic into R, G and B: compression `Masks`, **sRGB off**.

Blend modes: `Opaque` is cheapest. `Masked` costs early depth rejection but works with Nanite.
`Translucent` is drawn over everything behind it, is not Nanite, and needs a lighting mode:
`Surface TranslucencyVolume` is cheap, `Surface ForwardShading` gives real highlights.
`Translucent - Colored Transmittance` exists only with Substrate.
**Glass that fades or smears when the camera moves** writes no velocity: turn on `output_translucent_velocity` (`bOutputTranslucentVelocity`). It cost us an hour. [tested] [source]

**Close to a first-person camera use opaque or masked with emissive.** Translucent flashes, tracers
and impact cards stack up in front of the lens and can white out the whole view. Check a burst of fire
in pictures taken with `ue_play`. [tested]

## Instances and parameters

One master material per family of surface, many instances. An instance compiles nothing unless it
changes a static switch. **Each used combination of static switches is another full set of shaders**,
and a static switch can't change at runtime.

Changing a look at runtime, cheapest first:
1. **Custom Primitive Data** for tint, damage, wetness of one object. Tick "Use Custom Primitive Data"
   on the parameter and give it an index, then `MeshComp->SetCustomPrimitiveDataFloat(Index, Value)`.
   No new material, batching stays.
2. **Dynamic instance** for textures or many values:
   ```cpp
   UPROPERTY() TObjectPtr<UMaterialInstanceDynamic> Glow;      // keep it, make it once
   Glow = Mesh->CreateDynamicMaterialInstance(0);              // slot 0
   Glow->SetScalarParameterValue(TEXT("Glow"), 5.f);           // a wrong name fails without a word
   ```
3. **Parameter collection** for the whole world (wind, wetness, time of day):
   `UKismetMaterialLibrary::SetScalarParameterValue(this, Collection, TEXT("Wetness"), 0.8f)`.
   A material can use at most two. Adding or removing a parameter recompiles every user. 5.9 allows
   1280 vectors per collection (`r.MPC.MaxVectorStorage`), four scalars in one vector. [source]

A change to a material function recompiles every material that uses it.

## Textures

| Texture | `compression_settings` | sRGB |
|---|---|---|
| Base colour | `TC_DEFAULT` (BC1/BC3), `TC_BC7` for better quality | on |
| Normal | `TC_NORMALMAP` (BC5) | off |
| Packed masks | `TC_MASKS` | off |
| One grey mask | `TC_ALPHA` (BC4). `TC_GRAYSCALE` is uncompressed | off |
| HDR | `TC_HDR_COMPRESSED` (BC6H). `TC_HDR` is uncompressed | off |
| UI | `TC_BC7`, or `TC_EDITOR_ICON` where every pixel counts | on |

- `TC_EDITOR_ICON` is called "Uncompressed (RGBA8)" in the editor now and costs a lot of memory.
- Powers of two, or there are no mips and no streaming. Shrink with Maximum Texture Size, not by importing again.
- "Texture streaming pool over budget": make textures smaller first, then look at `r.Streaming.PoolSize`.
- Virtual textures need the project setting, the flag on the texture **and** a virtual sampler type in
  the material.

## Decals

Domain `Deferred Decal`. The pins you connect are the ones it writes.
```cpp
UGameplayStatics::SpawnDecalAtLocation(this, DecalMaterial, FVector(8.f, 32.f, 32.f),
    Hit.ImpactPoint, (-Hit.ImpactNormal).Rotation(), /*LifeSpan*/ 10.f);   // X is the depth it projects along
```
Turn "Receives Decals" off on characters and moving things. Fade with `UDecalComponent::SetFadeOut`.
Cap their number: big overlapping decals are dear.

## Post-process materials

- Domain `Post Process`, read with `SceneTexture` (`PostProcessInput0`, `SceneDepth`, `CustomStencil`),
  write to Emissive.
- Blendable Location in 5.9: Scene Color Before DOF, Scene Color After DOF, Translucency After DOF,
  SSR Input, Scene Color Before Bloom, Replacing the Tonemapper, Scene Color After Tonemapping. The old
  `BL_BeforeTonemapping` and `BL_AfterTonemapping` were renamed in 5.4. [source: BlendableInterface.h]
- Outline on an object: Custom Depth-Stencil Pass = "Enabled with Stencil", then
  `SetRenderCustomDepth(true)` and `SetCustomDepthStencilValue(1)` on the mesh.
- Each one is a full-screen pass.

## Cost

- View modes: `viewmode shadercomplexity`, `viewmode quadoverdraw`. Numbers: `stat gpu`, `profilegpu`,
  `stat Niagara`.
- `MaterialEditingLibrary.get_statistics(material)` gives instruction and sampler counts of the last compile.
- 16 samplers per material: set the sampler source to "Shared: Wrap" and pack channels.
- Translucency and overdraw are most of what effects cost. Fewer, better-filled sprites. Debris is an
  opaque mesh. Particle lights and particle collision get a hard cap.
- World Position Offset on Nanite is not free: set "World Position Offset Disable Distance".

## The steps

1. `ue_search_assets` for an existing master material. An instance is nearly always enough.
2. Otherwise build one by script, with usage flags. `recompile_material` **returns the list of errors**: an
   empty list is the test.
3. Look at it: `EditorAppToolset.CaptureAssetImage` for the asset, `ue_screenshot` in its real light.
   A material that compiles can still be wrong.
4. Save, and say which assets changed.

An open Material Editor works on a copy. It doesn't show what a script changed, and saving from it
overwrites your change. Close it first. [source] Rebuilding a material while a map that uses it was open
crashed our editor: open an empty map first. [tested]

## Symptoms

| You see | Cause |
|---|---|
| Grey checkerboard in the package, fine in the editor | Usage flag not saved |
| Light on a surface looks inverted or flat | Normal map with sRGB on or default compression |
| Roughness looks washed out | Packed mask with sRGB on |
| `Sampler type is X, should be Y` | Compression was changed after the texture was put into the node |
| A parameter does nothing | Misspelled, or set on the parent and not on the dynamic instance |
| A switch has no effect at runtime | It is a static switch |
| Particles vanish at the edge of the screen | GPU emitter with bounds that are too small |
| Memory climbs, hitches | A dynamic instance per hit or per frame |
| Every shader compiles again | Substrate, virtual textures or a shared function was changed |

## Check before you finish

- [ ] `recompile_material` returned an empty list. Usage flags are set and saved.
- [ ] sRGB and compression match the table.
- [ ] Dynamic instances are kept in a `UPROPERTY` and made once.
- [ ] Each Niagara system has an Effect Type, fixed bounds on GPU emitters, and one-shots that end.
- [ ] You looked at a picture in the real light at full size, and at Shader Complexity for anything translucent.
- [ ] For a package: no `Default Material will be used` in its log.
