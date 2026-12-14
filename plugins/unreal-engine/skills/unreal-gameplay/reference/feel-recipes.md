# Recipes: shake, rumble, flash, view, jumping

The numbers and the reasons are in `feel.md`. Here are the parts of the engine. Checked in the 5.9 source, not compiled.

Put every value in a data asset, for example `UFeelTuning : UPrimaryDataAsset`, so that one can change it without a build. Multiply shake, flash and rumble by the player's own setting; 0 switches them off.

## Camera shake
A shake is a `UCameraShakeBase` with a pattern: Perlin noise, waves, or several together, from the plugin `EngineCameras`, on by default. `UDefaultCameraShakeBase` already has the Perlin one. [source]

**In C++, no asset needed.** `Build.cs`: `"EngineCameras"`.
```cpp
#include "Shakes/DefaultCameraShakeBase.h"
#include "Shakes/PerlinNoiseCameraShakePattern.h"

UCLASS()
class UHitShake : public UDefaultCameraShakeBase
{
	GENERATED_BODY()
public:
	UHitShake(const FObjectInitializer& Init) : Super(Init)
	{
		bSingleInstance = true;                                        // a second hit starts it again instead of adding to it
		UPerlinNoiseCameraShakePattern* P = Cast<UPerlinNoiseCameraShakePattern>(GetRootShakePattern());
		P->Duration = 0.2f; P->BlendInTime = 0.02f; P->BlendOutTime = 0.12f;
		P->LocationAmplitudeMultiplier = 0.f;                          // moving the camera near walls shows the inside of them
		P->RotationAmplitudeMultiplier = 1.f;                          // starts at 0: without this line nothing shakes
		P->Pitch.Amplitude = 0.8f; P->Pitch.Frequency = 18.f;
		P->Yaw.Amplitude = 0.5f;   P->Yaw.Frequency = 14.f;
		P->Roll.Amplitude = 0.6f;  P->Roll.Frequency = 12.f;
	}
};
```
The Perlin pattern starts with moving only: its constructor sets `RotationAmplitudeMultiplier` and the field of view to 0. All other amplitudes and frequencies start at 1. [source]

As an asset, so that somebody can tune it:
```python
import unreal
factory = unreal.BlueprintFactory()
factory.set_editor_property("parent_class", unreal.DefaultCameraShakeBase)
bp = unreal.AssetToolsHelpers.get_asset_tools().create_asset("CS_Hit", "/Game/Feel", unreal.Blueprint, factory)
p = unreal.get_default_object(bp.generated_class()).get_editor_property("root_shake_pattern")
p.set_editor_property("duration", 0.2)
p.set_editor_property("location_amplitude_multiplier", 0.0)
p.set_editor_property("rotation_amplitude_multiplier", 0.6)
unreal.EditorAssetLibrary.save_loaded_asset(bp)
```
Playing it:
```cpp
PC->ClientStartCameraShake(HitShake, Strength * UserShake);                                           // this player
UGameplayStatics::PlayWorldCameraShake(this, BangShake, Where, 300.f, 2500.f, 1.f);                   // everybody near; inner and outer reach
```
At 30 fps a frequency above 15 is no longer a wave, only a jump from frame to frame. Judge a shake in a row of pictures, not in one.

## Rumble
```cpp
PC->PlayDynamicForceFeedback(0.6f, 0.08f, true, true, true, true);      // quick, from code: strength, seconds, which motors
FForceFeedbackParameters P; P.Tag = TEXT("Hit");                        // the same tag replaces instead of adding
PC->ClientPlayForceFeedback(HitRumble, P);                              // an asset with a curve: unreal.ForceFeedbackEffectFactory
```
Nobody can feel it in a test. Log every call and let the person hold the pad.

## The body lights up when hit
Custom primitive data instead of a material of its own for each body: the material reads index 0 and adds `index 0 x colour` to the emissive.
```cpp
GetMesh()->SetCustomPrimitiveDataFloat(0, 1.f);                         // back to 0 over 0.1 s in Tick
```
Right for arcade looks. In a game that wants to look real use blood, dust, cloth that moves, and the reaction of the body instead. [judgement]

## Field of view and camera
- Sprint or dash: 5 to 10 degrees more, in over 0.15 s, out over 0.3 s, along a `UCurveFloat`. [judgement] A switch in the menu: some people get sick.
- `USpringArmComponent`: `bEnableCameraLag` with `CameraLagSpeed` 10 to 14. Off while aiming.
- Looking ahead: move `SocketOffset` by a small part of the speed, slowly.

## Slow motion for everybody
`UGameplayStatics::SetGlobalTimeDilation(this, 0.2f)`. World timers run slower with it: for 0.1 s of real time at 0.2 set the timer to 0.02 s. Not for a game with several players. For one hit take `HitStop` from `feel.md` 6: only the two who touch. It isn't replicated, so start it on each machine from the hit event.

## Jumping that forgives
**Just after the edge** (coyote time). 5.9 asks `ACharacter::CanJumpWhileFalling()` before it counts the first jump as used, so one function is enough [source]:
```cpp
void AHero::OnMovementModeChanged(EMovementMode Before, uint8 BeforeCustom)
{
	Super::OnMovementModeChanged(Before, BeforeCustom);
	if (Before == MOVE_Walking && GetCharacterMovement()->IsFalling()) LeftGroundAt = GetWorld()->GetTimeSeconds();
}
bool AHero::CanJumpWhileFalling() const { return GetWorld()->GetTimeSeconds() - LeftGroundAt <= CoyoteTime; }   // 0.1 to 0.16 s
```
After a real jump the count is already 1, so it can't be used twice. In a network game the clock of the world differs between machines: keep the time in the movement component.

**Just before landing**: keep the press (`FPressBuffer` in `feel.md` 4) and call `Jump()` in `Landed`.

**Higher when held**: `JumpMaxHoldTime` 0.2 to 0.35.
**Faster down than up**: `GravityScale` larger while `Velocity.Z < 0`.
**Steering in the air**: `AirControl` 0.3 to 0.8 for a platformer, near 0 for a heavy man. [judgement]

## Is it good?
1. Switch all of this off. Is the action still clear? If not, repair the action first.
2. Switch on one layer at a time. What adds nothing goes out again.
3. Count frames from the press to the first change (`feel.md` 1).
4. With the pad, with the mouse, in a packaged build.
5. With the player's settings at 0: no shake, no flash, no rumble, and still every hit can be read.
