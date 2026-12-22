# Actor and component lifecycle

Checked against `Actor.cpp`, `World.cpp`, `LevelActor.cpp` and `KismetCompiler.cpp` of 5.9 [source].

## What goes where

| Function | In the editor too? | Use it for |
|---|---|---|
| Constructor | Yes, also for the CDO | Defaults, `CreateDefaultSubobject`, `SetupAttachment`, tick settings. No world |
| `PostLoad()` | Yes | Repairing old data |
| `OnConstruction(const FTransform&)` | Yes, after every move and edit | Looks that depend on properties. Cheap, repeatable, spawns nothing |
| `PostInitializeComponents()` | Worlds in play | Wiring components together |
| `BeginPlay()` | No | The start of the game for this actor |
| `Tick(float)` | Only with `ShouldTickIfViewportsOnly()` | As little as possible |
| `EndPlay(EEndPlayReason::Type)` | No | Timers, delegates, saving state |
| `BeginDestroy()` | Yes | Non-UObject resources only |

## Spawned actor

1. Constructor, `PostInitProperties`.
2. Owner and Instigator, transform, native components registered (`OnRegister`), `PostActorCreated`.
3. **`SpawnActorDeferred` returns here.** Set your values, call `FinishSpawning(Transform)`.
4. Blueprint components are made, Construction Script, `OnConstruction`.
5. `PreInitializeComponents`, `InitializeComponent` on components with `bWantsInitializeComponent`, then the collision check for the spawn place, which may destroy the actor, then `PostInitializeComponents`.
6. `BeginPlay`, if the world has begun play. **`SpawnActor` returns after it.** Replicated actors on clients wait for their first properties.

Never forget `FinishSpawning`: without it there is no construction and no `BeginPlay`.

## Placed actor

- Cooked game: constructor, loading, `PostLoad`, components registered. The Construction Script does **not** run again, its saved result is used.
- Play-in-editor copies the editor's world and doesn't run it again either. A `-game` run from uncooked files does. So something that only works through `OnConstruction` at start can work there and fail in the package.
- `PreInitializeComponents`, `InitializeComponents`, `PostInitializeComponents` run for the whole level, then `BeginPlay` for all actors.
- The order of `BeginPlay` between actors isn't fixed. If A needs B, let B register with a subsystem or send a delegate.

### Streamed levels

Actors of a streamed level exist before they had `BeginPlay`: the level is added over several frames. A script that finds one and calls a function on it can be too early. The actor is then silent and dead although the call arrived [tested].
```cpp
void ASceneActor::StartAct(int32 ActIndex)
{
    if (!HasActorBegunPlay())
    {
        WaitingActIndex = ActIndex;                 // BeginPlay picks it up
        return;
    }
    PlayActNow(ActIndex);
}

void ASceneActor::BeginPlay()
{
    Super::BeginPlay();
    if (WaitingActIndex != INDEX_NONE) { PlayActNow(WaitingActIndex); WaitingActIndex = INDEX_NONE; }
}
```

## Inside BeginPlay

`Super::BeginPlay()` first starts the components, then Blueprint's Event BeginPlay. Code before it runs before the components have begun play, code after it runs after Blueprint's. Inside `BeginPlay` itself `HasActorBegunPlay()` is still false, it turns true at the end of `Super::BeginPlay()`.

## Components

Order: constructor, `OnComponentCreated`, `OnRegister`, `InitializeComponent`, `BeginPlay`, `TickComponent`, `EndPlay`, `OnUnregister`, `OnComponentDestroyed`.

```cpp
UStaticMeshComponent* Extra = NewObject<UStaticMeshComponent>(this, TEXT("ExtraMesh"));
Extra->SetupAttachment(GetRootComponent());
Extra->RegisterComponent();              // without it: invisible, no tick, no BeginPlay
AddInstanceComponent(Extra);             // only for the Details panel and for saving it in the editor
```

## The end

`Destroy()` runs `EndPlay(Destroyed)`, then Blueprint's Event Destroyed and `OnDestroyed`. Components are unregistered, the actor is marked as garbage, the memory goes at the next collection. `IsValid(Actor)` is false from then on.

| `EEndPlayReason` | When |
|---|---|
| `Destroyed` | `Destroy()`, life span over |
| `LevelTransition` | Another map |
| `EndPlayInEditor` | Play-in-editor stopped |
| `RemovedFromWorld` | Its level or cell was streamed out |
| `Quit` | The program ends |

`EndPlay` doesn't mean "died". Look at the reason before you drop loot or count a kill. `Super::EndPlay(Reason)` goes last.

## Player start

1. GameMode: `InitGame`, then per player `PreLogin`, `Login` (makes the PlayerController), `PostLogin`, `HandleStartingNewPlayer`, `RestartPlayer`.
2. `RestartPlayer`: `FindPlayerStart`, `SpawnDefaultPawnFor`, `Controller->Possess(Pawn)`.
3. `AController::OnPossess`, `APawn::PossessedBy` on the server. `APawn::NotifyControllerChanged()` on both sides. `PawnClientRestart()` on the owning client creates the input component and calls `SetupPlayerInputComponent`.

At map start the pawn is usually possessed before its `BeginPlay`, at a respawn after it, on clients at any time. Code that needs the controller belongs into `NotifyControllerChanged`, `PossessedBy` or `SetupPlayerInputComponent`, not into `BeginPlay`.

## Tick

```cpp
PrimaryActorTick.bCanEverTick = true;
PrimaryActorTick.bStartWithTickEnabled = false;      // SetActorTickEnabled(true) later
PrimaryActorTick.TickInterval = 0.2f;                // 0 = every frame
PrimaryActorTick.TickGroup = TG_PostPhysics;
```
- Groups: `TG_PrePhysics` (default), `TG_DuringPhysics`, `TG_PostPhysics` (after physics and cloth), `TG_PostUpdateWork` (last). The others are internal.
- After another actor: `AddTickPrerequisiteActor`, `AddTickPrerequisiteComponent`. Things that follow an animated hand need this, or they lag a frame behind.
- While paused: `SetTickableWhenPaused(true)`.
- `bCanEverTick = false` in C++ does **not** stop a Blueprint subclass: with a connected Event Tick the Blueprint compiler turns it on again, since `bCanBlueprintsTickByDefault` is true. Forbid it with `UCLASS(meta = (ChildCannotTick))` [source: KismetCompiler.cpp].

## In the editor

`PostEditChangeProperty(FPropertyChangedEvent&)` and `PostEditMove(bool bFinished)` inside `#if WITH_EDITOR`. `bRunConstructionScriptOnDrag = false` keeps a heavy construction script from running while the actor is dragged.

## Check

- [ ] Nothing in constructors or `OnConstruction` touches the world or spawns.
- [ ] Every override calls `Super::`.
- [ ] Commands from outside work before `BeginPlay`, or wait for it.
- [ ] `EndPlay` clears timers and delegates and looks at the reason.
