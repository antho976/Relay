---
name: unreal-gameplay-framework
description: Unreal's Gameplay Framework - GameMode, GameState, PlayerController, Pawn, Character and movement, Enhanced Input, cameras, damage, spawning, SaveGame, level travel, World Partition. Load when building player characters, controls, game rules, saving or level switches.
---

# Gameplay Framework

Checked against the 5.9 source.

- `reference/actor-lifecycle.md`: what runs when, for spawned, placed and streamed actors, ticking, deferred spawning. Read it before you write setup or teardown code.
- `reference/enhanced-input.md`: actions, contexts, triggers, C++, making the assets with Python, testing with key presses. Read it before you touch controls.

Load with ToolSearch: `select:mcp__unreal__ue_play,mcp__unreal__ue_run_tests`. `ue_run_tests`: automation tests.

## Who owns what

- What has to survive death doesn't belong on the pawn.
- `AGameMode` goes with `AGameState`, `AGameModeBase` with `AGameStateBase`. Mixed pairs log `Mixing AGameStateBase with AGameMode is not compatible`. Take the `Base` pair unless you want match states.

## GameMode

To use Blueprint pawns make a data-only `BP_MyGameMode` and set the classes there. Don't write Blueprint paths into C++ (`ConstructorHelpers::FClassFinder`), they break on a rename.

```ini
; DefaultEngine.ini
[/Script/EngineSettings.GameMapsSettings]
GlobalDefaultGameMode=/Game/MyGame/Core/BP_MyGameMode.BP_MyGameMode_C
GameDefaultMap=/Game/MyGame/Maps/L_MainMenu.L_MainMenu
EditorStartupMap=/Game/MyGame/Maps/L_Test.L_Test
GameInstanceClass=/Script/MyGame.MyGameInstance
```
A map can override it in its World Settings:
```python
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
world.get_world_settings().set_editor_property("default_game_mode",
    unreal.EditorAssetLibrary.load_blueprint_class("/Game/MyGame/Core/BP_MyGameMode"))
unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).save_current_level()
```

## Character and camera

```cpp
AMyCharacter::AMyCharacter()
{
    GetCapsuleComponent()->InitCapsuleSize(42.f, 96.f);

    bUseControllerRotationYaw = false;                       // third person: he turns to where he walks
    UCharacterMovementComponent* Walking = GetCharacterMovement();
    Walking->bOrientRotationToMovement  = true;
    Walking->RotationRate               = FRotator(0.f, 500.f, 0.f);
    Walking->MaxWalkSpeed               = 500.f;
    Walking->MinAnalogWalkSpeed         = 20.f;
    Walking->BrakingDecelerationWalking = 2000.f;            // how fast he stops after the key is let go
    Walking->JumpZVelocity              = 500.f;
    Walking->AirControl                 = 0.35f;

    CameraBoom = CreateDefaultSubobject<USpringArmComponent>(TEXT("CameraBoom"));
    CameraBoom->SetupAttachment(RootComponent);
    CameraBoom->TargetArmLength = 400.f;
    CameraBoom->bUsePawnControlRotation = true;

    FollowCamera = CreateDefaultSubobject<UCameraComponent>(TEXT("FollowCamera"));
    FollowCamera->SetupAttachment(CameraBoom, USpringArmComponent::SocketName);
    FollowCamera->bUsePawnControlRotation = false;           // the arm turns already
}
```
Values are those of the 5.9 Third Person template [source], a start and not a target.
- First person: camera with `bUsePawnControlRotation = true`, `bUseControllerRotationYaw = true`, `bOrientRotationToMovement = false`.
- Mesh under the capsule: `GetMesh()->SetRelativeLocationAndRotation(FVector(0, 0, -96), FRotator(0, -90, 0))`.
- Crouch needs `GetCharacterMovement()->GetNavAgentPropertiesRef().bCanCrouch = true`, height with `SetCrouchedHalfHeight`.
- Own movement goes into a subclass of `UCharacterMovementComponent` (`OI.SetDefaultSubobjectClass<UMyMovement>(ACharacter::CharacterMovementComponentName)`), not into the character's Tick.
- What he stands on: `GetMovementBaseObject()` or `GetMovementBaseInterfaceData()`. `GetMovementBase()` and everything else there with a `UPrimitiveComponent` is deprecated since 5.8 [source].
- The Mover plugin, another way to move characters, is still experimental in 5.9 [source]. Stay with `ACharacter` [judgement].

## Input in short

Contexts are added by the **PlayerController** in `SetupInputComponent`, as the 5.9 templates do it. The pawn binds its actions in `SetupPlayerInputComponent`. Code: `reference/enhanced-input.md`.

Widgets are created by the controller too, guarded with `IsLocalPlayerController()`.

## Trigger volumes

Don't use the profile `OverlapOnlyPawn` for an invisible box. It overlaps Pawn and Vehicle and ignores Camera, but every **other** channel keeps its default, which is Block [source: BaseEngine.ini]. Line traces on Visibility or your own weapon channel stop at it: shots hit nothing, climbing finds a wall [tested].
```cpp
Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
Box->SetCollisionObjectType(ECC_WorldDynamic);
Box->SetCollisionResponseToAllChannels(ECR_Ignore);
Box->SetCollisionResponseToChannel(ECC_Pawn, ECR_Overlap);
Box->SetGenerateOverlapEvents(true);
```
The profile `Trigger` ignores Visibility, but your own trace channels still keep their default. To find a blocker: trace from the camera and log `Hit.GetActor()` and `Hit.GetComponent()`, or ask `LevelToolset.TraceWorld`.

## Damage

`UGameplayStatics::ApplyPointDamage`, `ApplyRadialDamage`, received in `TakeDamage` (take what `Super::TakeDamage` returns). On the server only. `SetCanBeDamaged(false)` makes someone immune, the bool itself is private. Walls stop radial damage on the Visibility channel.

## SaveGame

- Store paths and ids (`TSoftClassPtr`, `FName`), never live pointers. Write a version, handle old ones and an empty slot.
- Without a hitch: `AsyncSaveGameToSlot` with `FAsyncSaveGameToSlotDelegate`, `void (const FString& Slot, const int32 UserIndex, bool bSuccess)`; `AsyncLoadGameFromSlot` gives `void (const FString& Slot, const int32 UserIndex, USaveGame* Data)`.
- Any actor's state: mark fields `UPROPERTY(SaveGame)`, serialize with `FObjectAndNameAsStringProxyArchive` and `ArIsSaveGame = true` into a `TArray<uint8>`.

## Travel and streaming

- `UGameplayStatics::OpenLevelBySoftObjectPtr(this, LevelSoftPtr)` survives renames, `OpenLevel(this, FName("L_Level2"))` doesn't. Both destroy everything except the GameInstance and its subsystems.
- Multiplayer: `GetWorld()->ServerTravel(TEXT("/Game/Maps/L_Arena?listen"))`, with `bUseSeamlessTravel` on the GameMode. `APlayerState::CopyProperties` carries data over. In play-in-editor seamless travel is off until `net.AllowPIESeamlessTravel 1` [source].
- Sublevels: `UGameplayStatics::LoadStreamLevelBySoftObjectPtr`, or `ULevelStreamingDynamic::LoadLevelInstanceBySoftObjectPtr` for copies of a level at any place.
- Maps that are only opened by name are missing in the package: `+MapsToCook`, see `unreal-fundamentals`.

### World Partition

- Cells load around streaming sources, usually the player. Anything that searches all actors sees only loaded ones. What always has to exist: switch off "Is Spatially Loaded" (`bIsSpatiallyLoaded`).
- Each placed actor is its own file in `Content/__ExternalActors__/`. Moving one changes that file, not the map.
- Groups that switch on and off are Data Layers: `UDataLayerManager::GetDataLayerManager(this)->SetDataLayerRuntimeState(LayerAsset, EDataLayerRuntimeState::Activated)`. The same on `UDataLayerSubsystem` is deprecated since 5.3 [source].
- An actor whose cell was unloaded comes back new. Keep its state elsewhere.
- Building, Data Layers in the editor, HLODs: `unreal-world`, `LevelToolset`.

## What goes wrong in practice

| What you see | Why, and what to do |
|---|---|
| He goes on walking after the key is let go | The walk clip has root motion, and it moves him against the movement component. Only one of them may move him: switch root motion off in locomotion clips, or use `RootMotionFromMontagesOnly` in the Animation Blueprint [tested] |
| "Moves fine" was reported, and stopping was broken | Only the press was tested. Test **letting go**: hold the key, release it, log speed and position until he stands [tested] |
| Shots at someone in plain view do nothing | An invisible volume stops the trace, see above [tested] |
| A scene's actor ignores its first command | Its level was just streamed in, and the script came before `BeginPlay`. Check `HasActorBegunPlay()`, remember the command, run it in `BeginPlay` [tested] |

## Check before you report

- [ ] Every action was pressed **and released** by real input (`ue_play`), and the result was logged.
- [ ] A trace through every new trigger volume goes through.
- [ ] Save, restart, load works, also without a file.
- [ ] Maps you travel to are in the packaging list.
