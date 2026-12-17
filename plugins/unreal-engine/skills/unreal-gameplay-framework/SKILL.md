---
name: unreal-gameplay-framework
description: The Unreal Engine 5 Gameplay Framework - GameMode and GameState, PlayerController and PlayerState, Pawn, Character and movement, Enhanced Input, cameras, damage, spawning and actor lifecycle, trigger volumes, SaveGame, level travel and streaming, World Partition. Use when building player characters, controls, cameras, game rules, spawning, saving and loading, or switching levels.
---

# Gameplay Framework

Checked against the 5.9 source. Tags: [source] read in the engine source, [tested] seen in our test project, [practice] common practice, [judgement] our opinion. The samples were checked against the headers, not compiled.

- `reference/actor-lifecycle.md`: what runs when, for spawned, placed and streamed actors, ticking, deferred spawning. Read it before you write setup or teardown code.
- `reference/enhanced-input.md`: actions, contexts, triggers, C++, making the assets with Python, testing with key presses. Read it before you touch controls.

First: `unreal-fundamentals`, `unreal-cpp`. Near: `unreal-blueprints`, `unreal-animation` (how the character moves his body), `unreal-gameplay` (AI, design), `unreal-gas` (abilities), `unreal-multiplayer`, `unreal-ui`, `unreal-world`.

## The tools for this

Claude shows only their names until they are loaded. Load these in one go with ToolSearch: `select:mcp__unreal__ue_project_info,mcp__unreal__ue_build,mcp__unreal__ue_log,mcp__unreal__ue_play,mcp__unreal__ue_run_tests,mcp__unreal__ue_level_actors`.

| Tool | What it gives you |
|---|---|
| `ue_project_info` | engine version, modules, plugins, maps, targets. First in every task |
| `ue_build` | build the C++; `restart_editor: true` quits, builds and starts the editor again |
| `ue_log` | the editor's or game's log, filtered |
| `ue_play` | play the game: press keys, take pictures, read values while it runs |
| `ue_run_tests` | run the automation tests, without a window |
| `ue_level_actors` | what stands in the open level, and where |

## Who owns what

| Class | Exists on | Lives | Put here |
|---|---|---|---|
| `UGameInstance` | Every machine | The session, across levels | Little. Use `UGameInstanceSubsystem`s: saving, progress |
| `AGameModeBase` | Server only | One level | Rules, what gets spawned, win and lose |
| `AGameStateBase` | Everyone | One level | What all players may know: phase, score, time |
| `APlayerController` | Server and its own client | One level, or across seamless travel | Input contexts, UI, possession, camera manager |
| `APlayerState` | Everyone | The same | Name, score, team of one player |
| `APawn`, `ACharacter` | Everyone | Until it dies | Body, movement, its own input actions |
| `APlayerCameraManager` | Own client | With the controller | Final view, shakes, fades, pitch limits |

- What has to survive death doesn't belong on the pawn.
- `AGameMode` goes with `AGameState`, `AGameModeBase` with `AGameStateBase`. Mixed pairs log `Mixing AGameStateBase with AGameMode is not compatible`. Take the `Base` pair unless you want match states.

## GameMode

```cpp
AMyGameMode::AMyGameMode()
{
    DefaultPawnClass      = AMyCharacter::StaticClass();
    PlayerControllerClass = AMyPlayerController::StaticClass();
    GameStateClass        = AMyGameState::StaticClass();
}
```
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
Worth overriding: `InitGame`, `PostLogin`, `HandleStartingNewPlayer_Implementation`, `ChoosePlayerStart_Implementation`, `RestartPlayer`, `Logout`. The level needs an `APlayerStart`.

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
- Other view: `PC->SetViewTargetWithBlend(OtherActor, 0.5f)`. Shake: `PC->ClientStartCameraShake(UMyShake::StaticClass())`. Pitch limits: `PlayerCameraManager->ViewPitchMin`, `ViewPitchMax`.
- The Mover plugin, another way to move characters, is still experimental in 5.9 [source]. Stay with `ACharacter` [judgement].

## Input in short

Contexts are added by the **PlayerController** in `SetupInputComponent`, as the 5.9 templates do it. The pawn binds its actions in `SetupPlayerInputComponent`. Code: `reference/enhanced-input.md`.

Widgets are created by the controller too, guarded with `IsLocalPlayerController()`. Keep them in a `UPROPERTY`. Input modes: `SetInputMode(FInputModeGameOnly())`, `FInputModeUIOnly`, `FInputModeGameAndUI`, plus `SetShowMouseCursor`.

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

```cpp
UGameplayStatics::ApplyPointDamage(Target, 20.f, ShotDir, Hit, GetInstigatorController(), this, UDamageType::StaticClass());
UGameplayStatics::ApplyRadialDamage(this, 50.f, Origin, 300.f, UDamageType::StaticClass(), IgnoredActors, this, GetInstigatorController(), false);

float AMyCharacter::TakeDamage(float DamageAmount, FDamageEvent const& DamageEvent, AController* EventInstigator, AActor* DamageCauser)
{
    const float Applied = Super::TakeDamage(DamageAmount, DamageEvent, EventInstigator, DamageCauser);
    Health->ApplyHealthDelta(-Applied);
    return Applied;
}
```
On the server only. `SetCanBeDamaged(false)` makes someone immune, the bool itself is private. Walls stop radial damage on the Visibility channel.

## Spawning

```cpp
FActorSpawnParameters Params;
Params.Owner = this;
Params.Instigator = GetInstigator();
Params.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AdjustIfPossibleButAlwaysSpawn;
AProjectile* Shot = GetWorld()->SpawnActor<AProjectile>(ProjectileClass, SpawnTransform, Params);   // may be null

AProjectile* Prepared = GetWorld()->SpawnActorDeferred<AProjectile>(ProjectileClass, SpawnTransform, this, GetInstigator(),
    ESpawnActorCollisionHandlingMethod::AlwaysSpawn);
if (Prepared)
{
    Prepared->LaunchSpeed = 3000.f;                 // before the construction script and BeginPlay
    Prepared->FinishSpawning(SpawnTransform);
}
```
Short lives: `InitialLifeSpan` or `SetLifeSpan()`.

## SaveGame

```cpp
UCLASS()
class MYGAME_API UMySaveGame : public USaveGame
{
    GENERATED_BODY()
public:
    UPROPERTY() int32 SaveVersion = 1;
    UPROPERTY() FTransform PlayerTransform;
    UPROPERTY() TMap<FName, int32> Inventory;
    UPROPERTY() TSoftClassPtr<AActor> EquippedWeaponClass;      // paths and ids, never live pointers
};

UMySaveGame* Save = Cast<UMySaveGame>(UGameplayStatics::CreateSaveGameObject(UMySaveGame::StaticClass()));
UGameplayStatics::SaveGameToSlot(Save, TEXT("Slot0"), 0);       // UserIndex 0

UMySaveGame* Loaded = UGameplayStatics::DoesSaveGameExist(TEXT("Slot0"), 0)
    ? Cast<UMySaveGame>(UGameplayStatics::LoadGameFromSlot(TEXT("Slot0"), 0)) : nullptr;

FAsyncSaveGameToSlotDelegate OnSaved;                           // without a hitch
OnSaved.BindUObject(this, &UMySaveSubsystem::HandleSaved);      // void (const FString& Slot, const int32 UserIndex, bool bSuccess)
UGameplayStatics::AsyncSaveGameToSlot(Save, TEXT("Slot0"), 0, OnSaved);
// AsyncLoadGameFromSlot: void (const FString& Slot, const int32 UserIndex, USaveGame* Data)
```
- Only `UPROPERTY` members are saved. Write a version, handle old ones and an empty slot.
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
| A sound or montage dies in the middle | Loaded by name and held by nobody. `UPROPERTY` [tested] |
| Character is a grey checkerboard in the package | Material without "Used with Skeletal Mesh". Set the flag, save the material [tested] |
| Camera doesn't turn, or turns twice | `bUsePawnControlRotation` on both arm and camera, or on neither |
| Pawn stands there without input | Nobody possesses it: no `PlayerStart`, or a placed pawn without `AutoPossessPlayer` |
| `GetAuthGameMode()` is null | You are on a client |

## Check before you report

- [ ] In play the right pawn is possessed, and `ue_log` shows no `Accessed None`, no failed `ensure`.
- [ ] Every action was pressed **and released** by real input (`InputToolset.ApplyInput`, `ue_play`), and the result was logged.
- [ ] A trace through every new trigger volume goes through.
- [ ] Save, restart, load works, also without a file.
- [ ] Maps you travel to are in the packaging list. Changed maps and actor files are in the report.
