# Naming conventions

The project's own convention wins. Look at a few classes and assets (`ue_search_assets` with `package_paths`) and copy them. C++ prefixes are enforced by UHT for reflected types. Asset prefixes are a habit, the engine doesn't check them [practice].

## C++

A wrong prefix stops the build: `Class 'X' has an invalid Unreal prefix, expecting 'Y'` [source].

| Prefix | Used for | Example |
|---|---|---|
| `A` | Subclasses of `AActor` | `AMyCharacter` |
| `U` | Every other `UObject`: components, subsystems, data assets, widgets | `UHealthComponent` |
| `F` | Structs, plain classes, delegate types | `FItemStats` |
| `E` | Enums | `EItemRarity` |
| `I` | The `I` half of an interface | `IInteractable` with `UInteractable` |
| `T` | Templates | `TArray` |
| `S` | Slate widgets | `SMyPanel` |

- PascalCase everywhere, no underscores in types. Bools start with `b`: `bIsDead`. The editor and Python drop the `b`.
- File name is the main type without its prefix: `AMyCharacter` is in `MyCharacter.h`. Two headers with the same name are an error, also in different folders [source].
- Log categories `LogMyGame`. Delegate types `FOnHealthChangedSignature`. Functions that return bool ask: `IsVisible()`, `HasAmmo()`.

### Names that clash [tested]

Short names broke our builds again and again: `Turn`, `Now`, `Speed`, `Shoulder`. Three reasons:
- **Members of a base class.** `AActor` alone has many. A local, parameter or property called `Instigator`, `Owner`, `Role`, `Tags` or `Children` hides one, and shadowing is an error. UHT also refuses `UFUNCTION` parameters with the name of a member.
- **Unity builds.** Several `.cpp` files are compiled as one. Two `static` helpers or constants with the same name in different files suddenly meet, sometimes only after an unrelated file was added.
- **Macros.** `check`, `verify` and `ensure` can't be function names.

So: say what the thing belongs to (`DoorTurnDegrees`, `ShotSpeed`, `SceneNowSeconds`), and put file-local helpers into a namespace named after the file.

## Asset name pattern

`Prefix_Name_Variant_Suffix`: `SM_Rock_02`, `T_Rock_02_N`, `MI_Rock_Mossy`. No spaces, hyphens or unicode.

## Asset prefixes

| Asset type | Prefix | Python class |
|---|---|---|
| Level | `L_` or `Lvl_` (the 5.9 templates use `Lvl_`) | `World` |
| Level Sequence | `LS_` | `LevelSequence` |
| Blueprint (Actor, generic) | `BP_` | `Blueprint` |
| Blueprint Component | `BP_` or `BPC_` | `Blueprint` |
| Blueprint Function Library | `BPFL_` | `Blueprint` |
| Blueprint Macro Library | `BPML_` | `Blueprint` |
| Blueprint Interface | `BPI_` | `Blueprint` |
| Enum (user defined) | `E_` | `UserDefinedEnum` |
| Structure (user defined) | `F_` or `S_` | `UserDefinedStruct` |
| Widget Blueprint | `WBP_` (sometimes `W_`) | `WidgetBlueprint` |
| Editor Utility Widget | `EUW_` | `EditorUtilityWidgetBlueprint` |
| Editor Utility Blueprint | `EUB_` | `EditorUtilityBlueprint` |
| Data Asset | `DA_` | subclass of `DataAsset` / `PrimaryDataAsset` |
| Data Table | `DT_` | `DataTable` |
| Curve Table | `CT_` | `CurveTable` |
| Curve (float/vector/color) | `Curve_` or `C_` | `CurveFloat`, `CurveVector`, `CurveLinearColor` |
| Static Mesh | `SM_` | `StaticMesh` |
| Skeletal Mesh | `SK_` (sometimes `SKM_`) | `SkeletalMesh` |
| Skeleton | `SKEL_` | `Skeleton` |
| Physics Asset | `PHYS_` (sometimes `PA_`) | `PhysicsAsset` |
| Animation Sequence | `A_` or `AS_` | `AnimSequence` |
| Animation Montage | `AM_` | `AnimMontage` |
| Animation Blueprint | `ABP_` | `AnimBlueprint` |
| Blend Space | `BS_` | `BlendSpace` |
| Blend Space 1D | `BS_` | `BlendSpace1D` |
| Aim Offset | `AO_` | `AimOffsetBlendSpace` |
| Control Rig | `CR_` | `ControlRigBlueprint` |
| IK Rig / IK Retargeter | `IK_` / `RTG_` | `IKRigDefinition` / `IKRetargeter` |
| Material | `M_` | `Material` |
| Material Instance | `MI_` | `MaterialInstanceConstant` |
| Material Function | `MF_` | `MaterialFunction` |
| Material Parameter Collection | `MPC_` | `MaterialParameterCollection` |
| Post Process Material | `PP_` or `M_..._PP` | `Material` |
| Physical Material | `PM_` | `PhysicalMaterial` |
| Texture | `T_` | `Texture2D` |
| Texture Cube | `TC_` or `HDR_` | `TextureCube` |
| Render Target | `RT_` | `TextureRenderTarget2D` |
| Niagara System | `NS_` | `NiagaraSystem` |
| Niagara Emitter | `NE_` | `NiagaraEmitter` |
| Sound Wave | `A_` or `SW_` | `SoundWave` |
| Sound Cue | `SC_` (Epic: `A_..._Cue`) | `SoundCue` |
| MetaSound Source | `MS_` or `MSS_` | `MetaSoundSource` |
| Sound Attenuation | `ATT_` | `SoundAttenuation` |
| Sound Class / Mix | `SCL_` / `Mix_` | `SoundClass` / `SoundMix` |
| Input Action | `IA_` | `InputAction` |
| Input Mapping Context | `IMC_` | `InputMappingContext` |
| Behavior Tree | `BT_` | `BehaviorTree` |
| Blackboard | `BB_` | `BlackboardData` |
| BT Task / Service / Decorator (Blueprint) | `BTTask_` / `BTService_` / `BTDecorator_` | `Blueprint` |
| Environment Query | `EQS_` | `EnvQuery` |
| State Tree | `ST_` | `StateTree` |
| Gameplay Ability / Effect / Cue (GAS) | `GA_` / `GE_` / `GC_` | `Blueprint` |
| Font | `Font_` | `Font` |
| Media Player / Source | `MP_` / `FMS_` | `MediaPlayer` / `FileMediaSource` |
| Camera Shake | `CS_` | `Blueprint` |
| Foliage Type | `FT_` | `FoliageType_InstancedStaticMesh` |
| Landscape Layer Info | `LL_` | `LandscapeLayerInfoObject` |
| PCG Graph | `PCG_` | `PCGGraph` |

Filter by class, not by prefix: prefixes can be wrong.

## Texture suffixes

| Suffix | Content |
|---|---|
| `_D` or `_BC` | Diffuse / Base Color |
| `_N` | Normal |
| `_R` | Roughness |
| `_M` | Metallic |
| `_AO` | Ambient occlusion |
| `_E` | Emissive |
| `_H` | Height / displacement |
| `_A` | Alpha / opacity |
| `_ORM` | Packed Occlusion (R), Roughness (G), Metallic (B) |
| `_Mask` | Generic mask |

Normal maps need the `Normalmap` compression setting. Masks, roughness and `_ORM` need sRGB off. Check both after every import.

## Folders

```
Content/<ProjectName>/
  Characters/<Name>/   mesh, skeleton, animations, materials, textures together
  Environment/  Maps/  UI/
  Input/               IA_*, IMC_*
  Data/                DA_*, DT_*
  Audio/  VFX/
```
- Group by feature, not by asset type. Nothing directly in `/Game/`.
- Bought packs stay in their own folder with their own names. Renaming them leaves redirectors everywhere.
- `Content/Developers/<User>/` is for experiments. Nothing that ships may refer to it.

## Actors in levels

The *label* in the Outliner can be changed freely and is missing in the packaged game. The object *name* (`BP_Door_C_2`) is what paths use and changes when the actor is placed again. Find actors at runtime with tags (`ActorHasTag`), a reference, or a subsystem they register with.
