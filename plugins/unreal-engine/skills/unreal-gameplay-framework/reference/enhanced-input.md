# Enhanced Input

Checked against the 5.9 source [source]. Module `"EnhancedInput"` in `.Build.cs`, plugin `EnhancedInput`. Action and axis mappings in Project Settings > Input are the old system, don't use them.

`Config/DefaultInput.ini` has to say:
```ini
[/Script/Engine.InputSettings]
DefaultPlayerInputClass=/Script/EnhancedInput.EnhancedPlayerInput
DefaultInputComponentClass=/Script/EnhancedInput.EnhancedInputComponent
```

| Piece | What it is |
|---|---|
| `UInputAction` (`IA_`) | What the player does. Value type `Boolean`, `Axis1D`, `Axis2D`, `Axis3D` |
| `UInputMappingContext` (`IMC_`) | Keys to actions, each with triggers and modifiers. One context per mode: on foot, driving, menu |
| `UEnhancedInputLocalPlayerSubsystem` | The active contexts of one player. Higher priority takes the key first |
| `UEnhancedInputComponent` | Binds actions to functions |

## Events

| `ETriggerEvent` | Fires |
|---|---|
| `Started` | Once, at the press |
| `Triggered` | When the condition is met. **Without triggers: every frame while the key is down** |
| `Ongoing` | Every frame while waiting, for example before a hold is long enough |
| `Completed` | Once, when it stops after having triggered: the release |
| `Canceled` | Let go too early |

Move and look: `Triggered`. A press: `Started`. Everything that has an end (jump, sprint, aim, block) needs `Completed` **and** `Canceled`, or it can get stuck. `Completed` doesn't come while another trigger of the same action is still ongoing.

| Trigger | Fires | Setting and default |
|---|---|---|
| Down | Every frame while held | `ActuationThreshold` 0.5 |
| Pressed, Released | Once | the same |
| Hold | After a time | `HoldTimeThreshold` 1.0 s, `bIsOneShot` |
| Hold And Release | On letting go after a time | `HoldTimeThreshold` 0.5 s |
| Tap | Let go quickly | `TapReleaseTimeThreshold` 0.2 s |
| Repeated Tap | Several taps | |
| Pulse | Again and again | `Interval` 1.0 s |
| Chorded Action | Only with another action | |

`UInputTriggerCombo` is deprecated since 5.8.

| Modifier | For |
|---|---|
| Dead Zone | Sticks. `LowerThreshold` 0.2, `UpperThreshold` 1.0, radial |
| Negate | Other direction, per axis |
| Swizzle Input Axis Values | `YXZ` puts a key onto Y |
| Scalar, Response Curve, FOV Scaling, Smooth | Feel |

WASD on one `Axis2D` action: `D` nothing, `A` Negate, `W` Swizzle, `S` Swizzle and Negate. Wrong direction? Fix it here and not in C++, or keyboard and stick disagree.

## C++

The controller adds the contexts, as in the 5.9 templates. It works for every pawn and needs no care at a respawn.

```cpp
// MyPlayerController.h: UPROPERTY(EditDefaultsOnly, Category = "Input") TArray<TObjectPtr<UInputMappingContext>> DefaultMappingContexts;
#include "EnhancedInputSubsystems.h"
#include "Engine/LocalPlayer.h"
#include "InputMappingContext.h"

void AMyPlayerController::SetupInputComponent()
{
    Super::SetupInputComponent();
    if (!IsLocalPlayerController()) { return; }
    if (UEnhancedInputLocalPlayerSubsystem* InputSubsystem = ULocalPlayer::GetSubsystem<UEnhancedInputLocalPlayerSubsystem>(GetLocalPlayer()))
    {
        for (UInputMappingContext* Context : DefaultMappingContexts)
        {
            InputSubsystem->AddMappingContext(Context, 0);
        }
    }
}
```
```cpp
// MyCharacter.cpp. Members: UPROPERTY(EditDefaultsOnly, Category = "Input") TObjectPtr<UInputAction> MoveAction; ...
#include "EnhancedInputComponent.h"
#include "InputActionValue.h"

void AMyCharacter::SetupPlayerInputComponent(UInputComponent* PlayerInputComponent)
{
    Super::SetupPlayerInputComponent(PlayerInputComponent);
    UEnhancedInputComponent* Enhanced = CastChecked<UEnhancedInputComponent>(PlayerInputComponent);   // crashes with the old input classes
    ensureMsgf(MoveAction && LookAction && JumpAction, TEXT("Input actions are not set on %s"), *GetClass()->GetName());
    Enhanced->BindAction(MoveAction, ETriggerEvent::Triggered, this, &AMyCharacter::HandleMove);
    Enhanced->BindAction(LookAction, ETriggerEvent::Triggered, this, &AMyCharacter::HandleLook);
    Enhanced->BindAction(JumpAction, ETriggerEvent::Started,   this, &ACharacter::Jump);
    Enhanced->BindAction(JumpAction, ETriggerEvent::Completed, this, &ACharacter::StopJumping);
    Enhanced->BindAction(JumpAction, ETriggerEvent::Canceled,  this, &ACharacter::StopJumping);
}

void AMyCharacter::HandleMove(const FInputActionValue& Value)
{
    const FVector2D MoveInput = Value.Get<FVector2D>();
    const FRotator YawOnly(0.f, GetControlRotation().Yaw, 0.f);
    AddMovementInput(FRotationMatrix(YawOnly).GetUnitAxis(EAxis::X), MoveInput.Y);
    AddMovementInput(FRotationMatrix(YawOnly).GetUnitAxis(EAxis::Y), MoveInput.X);
}

void AMyCharacter::HandleLook(const FInputActionValue& Value)
{
    const FVector2D LookInput = Value.Get<FVector2D>();
    AddControllerYawInput(LookInput.X);
    AddControllerPitchInput(LookInput.Y);
}
```
- Handlers may also take nothing, or `const FInputActionInstance&` for the time held. Lambdas: `BindActionValueLambda`, `BindActionInstanceLambda`.
- Unbind: `RemoveBindingByHandle(Binding.GetHandle())`, `ClearBindingsForObject(Obj)`, `ClearActionBindings()`.
- Adding a context twice is harmless by default, one `RemoveMappingContext` takes it away. A context with `RegistrationTrackingMode` set to `CountRegistrations` counts them.
- Contexts for the whole project, without code: Project Settings > Enhanced Input, `bEnableDefaultMappingContexts` and `DefaultMappingContexts`.

## Making the assets with Python

Names read in the source, the script itself wasn't run.

```python
import unreal

EAL = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
folder = "/Game/MyGame/Input"

def make(name, cls, factory):
    path = f"{folder}/{name}"
    return EAL.load_asset(path) if EAL.does_asset_exist(path) else tools.create_asset(name, folder, cls, factory)

def key(name):
    k = unreal.Key()
    k.set_editor_property("key_name", name)
    return k

ia_move = make("IA_Move", unreal.InputAction, unreal.InputAction_Factory())
ia_move.set_editor_property("value_type", unreal.InputActionValueType.AXIS2D)
ia_jump = make("IA_Jump", unreal.InputAction, unreal.InputAction_Factory())
imc = make("IMC_Default", unreal.InputMappingContext, unreal.InputMappingContext_Factory())

imc.unmap_all()
imc.map_key(ia_jump, key("SpaceBar"))
for k in ("W", "A", "S", "D"):
    imc.map_key(ia_move, key(k))

def swizzle(): return unreal.new_object(unreal.InputModifierSwizzleAxis, outer=imc)      # default order is YXZ
def negate():  return unreal.new_object(unreal.InputModifierNegate, outer=imc)
wanted = {"W": [swizzle], "S": [swizzle, negate], "A": [negate]}

data = imc.get_editor_property("default_key_mappings")                                   # 5.7+, before that "mappings" on the asset
rows = data.get_editor_property("mappings")
for i in range(len(rows)):
    row = rows[i]
    name = str(row.get_editor_property("key").get_editor_property("key_name"))
    if name in wanted:
        row.set_editor_property("modifiers", [m() for m in wanted[name]])
        rows[i] = row                                                                    # structs are copies: write them back
data.set_editor_property("mappings", rows)
imc.set_editor_property("default_key_mappings", data)
EAL.save_directory(folder, only_if_is_dirty=False, recursive=True)

[(str(r.get_editor_property("key").get_editor_property("key_name")), len(r.get_editor_property("modifiers")))
 for r in imc.get_editor_property("default_key_mappings").get_editor_property("mappings")]   # read it back
```
- `Mappings` directly on the context is deprecated since 5.7. Scripts that write there change nothing the game reads.
- Key names: `W`, `SpaceBar`, `LeftShift`, `LeftMouseButton`, `Mouse2D`, `Gamepad_Left2D`, `Gamepad_Right2D`, `Gamepad_FaceButton_Bottom`, `Gamepad_LeftTrigger`. The rest is in `EKeys`, `InputCoreTypes.h`.
- Then set the actions on the character's Blueprint and the contexts on the controller's: `unreal-blueprints`.
- By hand: open the context, unfold the key, Modifiers > +.

## Keys the player can change

Switch on `bEnableUserSettings` (Project Settings > Enhanced Input), give the action Player Mappable Key Settings with a name, then `InputSubsystem->GetUserSettings()`: `RegisterInputMappingContext(IMC)`, `MapPlayerKey(FMapPlayerKeyArgs, FailureReason)`, `ApplySettings()`, `AsyncSaveSettings()`. Profiles have string ids since 5.6, the functions with gameplay tags are deprecated. `UPlayerMappableInputConfig` is deprecated since 5.3.

## Testing

**Test letting go, not only pressing.** Our character looked right while the key was down, and went on walking afterwards [tested].

- `InputToolset.InputToolset.ApplyInput` presses, holds and lets go in play, without window focus [tested]:
  `{"request": {"entries": [{"key": {"keyName": "W"}, "value": {"x": 1, "y": 0, "z": 0}}], "durationSeconds": 1.0}}`
  The answer says per key how long it was held, which actions it reached and whether something handled it. Read position and speed one second after the end: the speed has to be zero.
- Console: `Input.+key W true` and `Input.-key W` hold and release a key, `Input.+action IA_Move X=0.0, Y=1.0` and `Input.-action IA_Move` an action.
- `showdebug enhancedinput` shows contexts, actions and values.
- UI isn't reached by `ApplyInput`. Use `SlateInspectorToolset`.

Nothing happens on a key? In this order: the context was never added for this player, the action isn't set on the Blueprint, the pawn isn't possessed, the input mode is UI only, a context with higher priority takes the key, the old input classes are still in `DefaultInput.ini`. An action that should run on fires once: bound to `Started`, or it has a `Pressed` trigger.
