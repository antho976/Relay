# Niagara cookbook

Build.cs: `"Niagara"`. Headers: `NiagaraFunctionLibrary.h`, `NiagaraComponent.h`, `NiagaraSystem.h`. Signatures read in
5.9, code not compiled here.

## Building a system without the editor window

`NiagaraToolset_System` writes systems, through `ue_toolset`. Made from a template, read, changed and compiled here [tested]; modules, renderers and user variables not yet [source].

1. Look for a start: `NiagaraToolset_Assets` finds scripts and systems. Emitter templates are under
   `/Niagara/DefaultAssets/Templates/Emitters`: `SimpleSpriteBurst`, `DirectionalBurst`, `OmnidirectionalBurst`,
   `Fountain`, `StaticBeam`, `DynamicBeam`, `UpwardMeshBurst`.
2. `CreateNiagaraSystem` with `assetName`, `assetPath` `/Game/FX` and `templateSystem`
   `/Niagara/DefaultAssets/Templates/Systems/DirectionalBurst`, then `AddEmitter`, `AddModule`, `AddRenderer`, `SetStackInputData`,
   `SetRendererData`, `SetEmitterData`, `AddUserVariables`. Ask the `Get...Schema` calls for the names first.
   A value, for example 80 sparks: `SetStackInputData` with `stackInputRef` `{"system":"$s","emitterName":"DirectionalBurst",
   "scriptName":"EmitterUpdateScript","moduleName":"SpawnBurst_Instantaneous","inputNameStack":["Spawn Count"]}` and
   `inputData` `{"struct":"/Script/Niagara.NiagaraInt32","value":{"value":80}}`. `GetSystemSummary` names the emitters,
   `GetModuleInputValues` the inputs. `GetEmitterTopology` names everything and is very long.
3. `GetSystemCompileState` and `GetStackIssues`, then `ApplyStackIssueFix`. Don't go on with open issues.
4. `NiagaraToolset_Component.SetVariable` on a placed component to try values. Take pictures.

It doesn't handle Lightweight Emitters or Data Channels. Second way: an existing system with more user parameters.
By hand: Content Browser > Add > FX > Niagara System.

Rules from Epic's own guidance for agents in that plugin [source]:
- Fewer emitters first: one emitter with two renderers beats two emitters.
- CPU when unsure. GPU pays off from about 100 particles on. Light, decal and component renderers are CPU only.
- Bounds: Fixed, Programmable (works on GPU) or Dynamic (**CPU only**).
- A translucent sprite shows roughness, metallic and normal only with a directional lighting mode in its material.
- A `Dynamic Material Parameters` module is dropped without a word when the material has no matching node.
- A flipbook needs three things together: the grid size on the renderer, the SubUV module, and a material that uses it.
- GPU depth collision makes particles collide with themselves unless Partial Depth is on.
- Shifting the hue of a colour only works from a red base.

## Spawning

```cpp
UNiagaraComponent* Fx = UNiagaraFunctionLibrary::SpawnSystemAtLocation(
    this, ImpactSystem, Hit.ImpactPoint, Hit.ImpactNormal.Rotation(), FVector(1.f),
    /*bAutoDestroy*/ true, /*bAutoActivate*/ false, ENCPoolMethod::AutoRelease, /*bPreCullCheck*/ true);
if (Fx)                                             // null when culled or on a dedicated server
{
    Fx->SetVariableLinearColor(TEXT("Color"), Tint);
    Fx->Activate();                                 // values that decide how much spawns must be there before this
}

UNiagaraComponent* Flash = UNiagaraFunctionLibrary::SpawnSystemAttached(
    MuzzleSystem, WeaponMesh, TEXT("Muzzle"), FVector::ZeroVector, FRotator::ZeroRotator,
    EAttachLocation::SnapToTarget, /*bAutoDestroy*/ true);
```
Keep the system in a `UPROPERTY(EditDefaultsOnly) TObjectPtr<UNiagaraSystem>`.

| `ENCPoolMethod` | Use |
|---|---|
| `None` | rare effects |
| `AutoRelease` | frequent one-shots. Don't keep the pointer. Set **every** parameter after each spawn: a reused component has the old values |
| `ManualRelease` | you keep it and call `ReleaseToPool()`. Forgotten = leak |

Only a system that ends goes back to the pool: Emitter State "Once", or a finite loop.

A lasting effect is a `UNiagaraComponent` made in the constructor with `SetAutoActivate(false)`. `Activate(true)` resets it,
`Deactivate()` lets living particles finish, `DeactivateImmediate()` removes them now.
`OnSystemFinished` gives the component: `UFUNCTION() void OnFxDone(UNiagaraComponent* Component);`

## User parameters

`SetVariableFloat`, `Int`, `Bool`, `Vec2`, `Vec3`, `Vec4`, `Position`, `LinearColor`, `Quat`, `Object`, `Actor`, `Material`,
`StaticMesh`, `Texture`, each with the name from the User Parameters panel. The `User.` prefix may be left out.

- A wrong name or type does nothing and says nothing. `SetVariableVec3` on a Position parameter is converted for you
  in 5.9. [source: NiagaraComponent.cpp]
- Meshes: `UNiagaraFunctionLibrary::OverrideSystemUserVariableStaticMesh(Fx, TEXT("SourceMesh"), Mesh)`,
  `...SkeletalMeshComponent(Fx, TEXT("SkelMesh"), GetMesh())`.
- Arrays: `UNiagaraDataInterfaceArrayFunctionLibrary::SetNiagaraArrayVector(Fx, TEXT("Points"), Points)`, and
  `SetNiagaraArrayPosition` for world places.

## Limits and scaling

- One **Effect Type** asset per kind (impacts, ambient, weapons) on every system: cull distance, maximum instances, quality
  levels. What a culled one does is called Kill, Kill and Clear, Asleep, Asleep and Clear, or Pause in 5.9.
- `sg.EffectsQuality 0` to `4` picks the level. Look at 0 too.
- GPU emitters need fixed or programmable bounds. The asset registry tag `GPUSimsMissingFixedBounds` finds the ones that
  have none without opening them. [source: NiagaraSystem.cpp]
- `Warmup Time` for smoke and dust that should already be there when the level opens.
- Lightweight Emitters cost far less for simple sprites, and have few modules. Good for ambient dust. [judgement]
- Hundreds of impacts a second: one system that reads a Niagara Data Channel instead of a spawn each
  (`UNiagaraDataChannelLibrary`). [source]

Find systems without an Effect Type:
```python
import unreal
paths = unreal.EditorAssetLibrary.list_assets("/Game/FX", recursive=True)
systems = [a for a in map(unreal.load_asset, paths) if isinstance(a, unreal.NiagaraSystem)]
[s.get_path_name() for s in systems if not s.get_editor_property("effect_type")]
```

## Recipes

- **Impact**: `DirectionalBurst`, one burst, cone along +X in local space, because `ImpactNormal.Rotation()` points X out
  of the wall. Gravity, size and colour over life. Pick the system from the physical surface. Add a decal and a sound.
- **Muzzle flash**: burst of one to three sprites that live a few hundredths of a second, plus one light. Attach to the
  socket. Opaque or masked in first person.
- **Blade trail**: ribbon renderer on a socket, switched by the notify state "Timed Niagara Effect".
- **Beam**: `DynamicBeam` with `BeamEnd` as a Position parameter, set each tick.
- **Footsteps**: from the same trace that picks the sound (`unreal-audio`), or the notify "Play Niagara Particle Effect".
- **Smoke, fire, dust**: placed actor, Effect Type with a cull distance, fixed bounds, warmup. Few, large, soft sprites
  with a `Depth Fade`.

## Multiplayer

Effects are never replicated. Start them on each machine from an unreliable multicast, an `OnRep_` or a Gameplay Cue.
On a dedicated server the spawn functions return null. [source]

## Looking for the fault

| You see | Look at |
|---|---|
| Nothing at all | Component null (culled)? Activated? Finished before the values were set? `GetStackIssues`, `LogNiagara` |
| Gone at the edge of the screen | Bounds |
| Grey checkerboard in the package | The material's `MATUSAGE_NIAGARA_SPRITES`, `..._RIBBONS` or `..._MESH_PARTICLES` is not saved |
| Only the host sees it | Spawned in server-only code |
| The second shot has the colour of the first | Pooled component, parameter not set again |
| Frame time climbs in fights | `stat Niagara`, maximum instances, overdraw. The Niagara Debugger shows counts and why something is culled |
