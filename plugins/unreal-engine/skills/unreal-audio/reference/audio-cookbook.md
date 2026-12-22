# Audio cookbook

Signatures read in 5.9. Only the recording has been run.

## Play

```cpp
#include "Kismet/GameplayStatics.h"
#include "Components/AudioComponent.h"

// once, in the world: location, rotation, volume, pitch, start time, attenuation, concurrency, owner, parameters
UGameplayStatics::PlaySoundAtLocation(this, ImpactSound, Hit.ImpactPoint, FRotator::ZeroRotator,
    1.f, 1.f, 0.f, ImpactAttenuation, ImpactConcurrency, GetOwner(), Params);
UGameplayStatics::PlaySound2D(this, ClickSound);

// when you want to stop, fade or steer it
UAudioComponent* Loop = UGameplayStatics::SpawnSoundAttached(EngineLoop, GetMesh(), TEXT("Exhaust"));
if (Loop) Loop->SetFloatParameter(TEXT("RPM"), Rpm);
```
- Only `PlaySoundAtLocation` takes a `UInitialActiveSoundParams*`, as its last argument. `PlaySound2D` **doesn't**: use
  `SpawnSound2D` and set the parameters on the component. Fill it with `Params->AudioParams.Add(FAudioParameter(TEXT("Surface"), 2));`.
- For "Limit to Owner" to work, pass the owner.
- Component: `SetSound`, then parameters, then `Play()`. `FadeIn(1.f)`, `FadeOut(0.5f, 0.f)`, `SetVolumeMultiplier`, `SetTriggerParameter`,
  `SetBoolParameter`, `SetIntParameter`, `SetWaveParameter`, `OnAudioFinished`.
- In a constructor: `CreateDefaultSubobject<UAudioComponent>`, `bAutoActivate = false`.
- Skip all of it on a dedicated server.

## Set up many waves

```python
import unreal
cls = unreal.load_asset("/Game/Audio/Classes/SC_SFX")
att = unreal.load_asset("/Game/Audio/Attenuation/ATT_Footsteps")
rows = []
for p in unreal.EditorAssetLibrary.list_assets("/Game/Audio/SFX/Footsteps", recursive=True):
    w = unreal.load_asset(p)
    if not isinstance(w, unreal.SoundWave): continue
    w.set_editor_property("sound_class_object", cls)
    w.set_editor_property("attenuation_settings", att)
    w.set_editor_property("virtualization_mode", unreal.VirtualizationMode.DISABLED)   # one-shots
    unreal.EditorAssetLibrary.save_loaded_asset(w)
    rows.append((w.get_name(), round(w.get_editor_property("duration"), 2), w.get_editor_property("num_channels")))
rows      # more than 1 channel on a world sound is a fault
```
Import with `unreal.AssetImportTask`, as in `unreal-materials-vfx`, `reference/material-python.md`.

## Footsteps by surface

```cpp
UCLASS(meta = (DisplayName = "Footstep"))
class MYGAME_API UAnimNotify_Footstep : public UAnimNotify
{
    GENERATED_BODY()
public:
    virtual void Notify(USkeletalMeshComponent* Mesh, UAnimSequenceBase* Anim, const FAnimNotifyEventReference& Ref) override;
    UPROPERTY(EditAnywhere) FName FootSocket = TEXT("foot_l");
    UPROPERTY(EditAnywhere) TMap<TEnumAsByte<EPhysicalSurface>, TObjectPtr<USoundBase>> Surfaces;
    UPROPERTY(EditAnywhere) TObjectPtr<USoundBase> DefaultSound;
    UPROPERTY(EditAnywhere) TObjectPtr<USoundAttenuation> Attenuation;
    UPROPERTY(EditAnywhere) TObjectPtr<USoundConcurrency> Concurrency;
};

void UAnimNotify_Footstep::Notify(USkeletalMeshComponent* Mesh, UAnimSequenceBase* Anim, const FAnimNotifyEventReference& Ref)
{
    Super::Notify(Mesh, Anim, Ref);
    UWorld* World = Mesh ? Mesh->GetWorld() : nullptr;
    if (!World || World->GetNetMode() == NM_DedicatedServer) return;

    const FVector Foot = Mesh->GetSocketLocation(FootSocket);
    FCollisionQueryParams Query(SCENE_QUERY_STAT(Footstep), false, Mesh->GetOwner());
    Query.bReturnPhysicalMaterial = true;                                    // or every floor is the default surface
    FHitResult Hit;
    USoundBase* Sound = DefaultSound;
    if (World->LineTraceSingleByChannel(Hit, Foot + FVector(0, 0, 20), Foot - FVector(0, 0, 40), ECC_Visibility, Query))
    {
        if (const TObjectPtr<USoundBase>* Found = Surfaces.Find(UPhysicalMaterial::DetermineSurfaceType(Hit.PhysMaterial.Get())))
            Sound = *Found;
    }
    if (Sound) UGameplayStatics::PlaySoundAtLocation(World, Sound, Foot, FRotator::ZeroRotator, 1.f, 1.f, 0.f,
                                                     Attenuation, Concurrency, Mesh->GetOwner());
}
```
Build.cs: `PhysicsCore`. Header: `PhysicalMaterials/PhysicalMaterial.h`. The surface comes from the physical material of the render
material, or from the one on the collision body. Steps double in a blend space when every clip
fires: set its Notify Trigger Mode to Highest Weighted Animation.
A plain sound needs no class: the built-in notify "Play Sound" has Follow and Attach Name.

## Sliders with Audio Modulation

Plugin on, Build.cs `AudioModulation`. One Control Bus per slider with the parameter Volume, each set as volume modulation on its
Sound Class or submix.
```cpp
#include "AudioModulationStatics.h"
UAudioModulationStatics::SetGlobalBusMixValue(this, MusicBus, Slider01, 0.05f);      // enough for a settings slider

UAudioModulationStatics::ActivateBusMix(this, PauseMix);                             // mix states: pause, combat, voice
UAudioModulationStatics::DeactivateBusMix(this, PauseMix);
```
`SetGlobalBusMixValue` is meant for buses that are always on. For the rest use a mix, or the bus never goes back. Save the slider values
yourself and set them again at the start.

## Music on the beat

`UQuartzSubsystem` (`Quartz/QuartzSubsystem.h`, module AudioMixer): `CreateNewClock(this, Name, FQuartzClockSettings)`, on the handle
`SetBeatsPerMinute(this, Boundary, Delegate, Handle, 96.f)` and `StartClock(this, Handle)`, then
`AudioComponent->PlayQuantized(this, Handle, Boundary, Delegate)`. `SubscribeToQuantizationEvent` gives you bars and beats for gameplay.
The handle is passed as a reference to a pointer: keep it in a `UPROPERTY`.

## Record what the game plays

For a film of the game, or to measure the mix without ears:
```cpp
#include "AudioMixerBlueprintLibrary.h"                        // Build.cs: AudioMixer
UAudioMixerBlueprintLibrary::StartRecordingOutput(this, /*ExpectedDuration*/ 120.f);          // the whole mix
// ... later
UAudioMixerBlueprintLibrary::StopRecordingOutputToAnyPath(this, EAudioRecordingExportType::WavFile,
    TEXT("take"), FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("Film")));
```
- Run with `-usefixedtimestep -fps=30` and off-screen. Pictures and sound then go by the same clock, and the film stays in step. [tested]
- **Don't use `-benchmark`** for it: that run wrote no sound file. [tested]
- `StopRecordingOutput` (the Blueprint one) writes only into `Saved/BouncedWavFiles`. The C++ `...ToAnyPath` takes any path. [source]
- The file is written in the background: wait some seconds before you quit.
- 5.9 also has `-DeterministicAudio`: offline, a fixed amount of sound per frame, made for repeatable recordings. Not tried by us.
  `GetAudioDeviceRenderMode` says which mode runs. [source: AudioMixerBlueprintLibrary.h]
- "The recorded output is silent" in the log: window without focus, or the game did not tick.

Measure it:
```sh
ffmpeg -hide_banner -i take.wav -af "volumedetect,silencedetect=noise=-45dB:d=0.3" -f null - 2>&1 | grep -E "mean_volume|max_volume|silence_"
```
`silence_end` gives the times where a sound really starts. Compare them with the times your code logged for lines and subtitles.
