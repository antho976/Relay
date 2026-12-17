---
name: unreal-cpp
description: Writing Unreal Engine 5 C++ - UCLASS/UPROPERTY/UFUNCTION specifiers, Epic's coding standard, containers and strings, delegates, timers, logging, check/ensure, subsystems, interfaces, async tasks, smart pointers, Live Coding (Windows only), and compile, link and UHT errors. Use whenever creating or editing .h/.cpp files in an Unreal project.
---

# Unreal C++

Checked against the 5.9 source. Tags: [source] read in the engine source, [tested] seen in our test project, [practice] common practice, [judgement] our opinion. The samples were checked against the headers, not compiled.

Load `unreal-fundamentals` first (modules, garbage collection, CDO, paths). Then:
- `reference/specifiers.md`: every valid specifier, the useful meta keys. Read it before you write a specifier you aren't sure of.
- `reference/delegates-and-timers.md`: events, callbacks, timers, signatures of the engine's own delegates.

Elsewhere: GameMode, pawn, input, spawning in `unreal-gameplay-framework`. Exposing C++ to Blueprint in `unreal-blueprints`. Replication in `unreal-multiplayer`. Builds, packaging, tests in `unreal-pipeline`.

## The tools for this

Claude shows only their names until they are loaded. Load these in one go with ToolSearch: `select:mcp__unreal__ue_project_info,mcp__unreal__ue_build,mcp__unreal__ue_log,mcp__unreal__ue_crash,mcp__unreal__ue_run_tests,mcp__unreal__ue_play`.

| Tool | What it gives you |
|---|---|
| `ue_project_info` | engine version, modules, plugins, maps, targets. First in every task |
| `ue_build` | build the C++; `restart_editor: true` quits, builds and starts the editor again |
| `ue_log` | the editor's or game's log, filtered |
| `ue_crash` | the last crash: message, call stack, log |
| `ue_run_tests` | run the automation tests, without a window |
| `ue_play` | play the game: press keys, take pictures, read values while it runs |

## A change, step by step

1. Find the module (`ue_project_info`) and match its layout.
2. Grep the engine header for every engine function you call. `UE_DEPRECATED(5.x, "...")` above it names the replacement.
3. Write header and `.cpp`. New module used? Add it to `<Module>.Build.cs`.
4. Close the editor, run `ue_build`. Only `Result: Succeeded` counts. Fix the first error first, the others often follow from it.
5. Start the editor, run the thing, read `ue_log`.

## Class skeleton

```cpp
// HealthComponent.h
#pragma once

#include "CoreMinimal.h"
#include "Components/ActorComponent.h"
#include "HealthComponent.generated.h"

DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnHealthChangedSignature, float, NewHealth, float, HealthDelta);

UCLASS(ClassGroup = (Combat), meta = (BlueprintSpawnableComponent))
class MYGAME_API UHealthComponent : public UActorComponent
{
    GENERATED_BODY()

public:
    UHealthComponent();

    UFUNCTION(BlueprintCallable, Category = "Health")
    void ApplyHealthDelta(float HealthDelta);

    UPROPERTY(BlueprintAssignable, Category = "Health")
    FOnHealthChangedSignature OnHealthChanged;

protected:
    virtual void BeginPlay() override;

    UPROPERTY(EditAnywhere, BlueprintReadOnly, Category = "Health", meta = (ClampMin = "1.0"))
    float MaxHealth = 100.f;

    UPROPERTY(VisibleInstanceOnly, BlueprintReadOnly, Category = "Health")
    float CurrentHealth = 0.f;
};

// HealthComponent.cpp
#include "HealthComponent.h"

UHealthComponent::UHealthComponent()
{
    PrimaryComponentTick.bCanEverTick = false;
}

void UHealthComponent::BeginPlay()
{
    Super::BeginPlay();
    CurrentHealth = MaxHealth;
}

void UHealthComponent::ApplyHealthDelta(float HealthDelta)
{
    const float OldHealth = CurrentHealth;
    CurrentHealth = FMath::Clamp(CurrentHealth + HealthDelta, 0.f, MaxHealth);
    if (CurrentHealth != OldHealth)
    {
        OnHealthChanged.Broadcast(CurrentHealth, CurrentHealth - OldHealth);
    }
}
```
- Call `Super::` in every lifecycle override.
- Tick off unless needed.
- Private members shown to Blueprint need `meta = (AllowPrivateAccess = "true")`.

| Want | Write |
|---|---|
| Set on the Blueprint class only | `UPROPERTY(EditDefaultsOnly)` |
| Set per placed actor too | `UPROPERTY(EditAnywhere)` |
| Component pointers | `UPROPERTY(VisibleAnywhere)`, never `EditAnywhere` |
| Not saved | `Transient` |
| Blueprint calls it | `UFUNCTION(BlueprintCallable)`, getters `BlueprintPure` |
| Only Blueprint implements it | `UFUNCTION(BlueprintImplementableEvent)` |
| C++ default, Blueprint may replace it | `UFUNCTION(BlueprintNativeEvent)` plus `virtual void Foo_Implementation()` |
| Button in the Details panel | `UFUNCTION(CallInEditor)` |
| Python and agent tools call it, Blueprint doesn't see it | `UFUNCTION(meta = (PythonCallable))` [source] |

UHT demands a `Category` only in engine modules [source]. Write it anyway.

## Containers

Only what differs from other languages:
- `TArray::Remove` removes **all** equal elements. `RemoveSingle` one. `RemoveAtSwap(i)` is fast and changes the order. `IndexOfByKey` gives `INDEX_NONE` when absent.
- `TMap::Find` gives a pointer or null, `FindRef` a copy or the default, `FindOrAdd` a reference that is invalid after the next add. `Add` overwrites.
- Don't add or remove in a range-for. Use `RemoveAll(Predicate)`, or an iterator with `It.RemoveCurrent()`.
- "Don't shrink" is `EAllowShrinking::No`, no longer a bool [source].
- A `UPROPERTY` can't hold a container in a container (`can not be used as a value in a TArray`). Wrap the inner one in a `USTRUCT`.
- `TMap` and `TSet` properties can't be replicated.
- Own structs as keys need `operator==` and `GetTypeHash`.

## Strings

| Type | Use |
|---|---|
| `FString` | Text you build, paths, debug output |
| `FName` | Identifiers: bones, sockets, rows, tags. Ignores case, cheap to compare |
| `FText` | Everything the player reads. Never build it from an `FString` |

```cpp
FString Line = FString::Printf(TEXT("Score: %d, Name: %s"), Score, *PlayerLabel);   // * on every FString
FName SocketId(TEXT("Muzzle"));
#define LOCTEXT_NAMESPACE "MyHUD"
FText AmmoText = FText::Format(LOCTEXT("AmmoFmt", "Ammo: {0}"), FText::AsNumber(Ammo));
#undef LOCTEXT_NAMESPACE
```
`#undef LOCTEXT_NAMESPACE` at the end of the file: in a unity build it leaks into the next one. `TCHAR_TO_UTF8(*S)` lives until the end of the statement, don't store it. `NAME_None` is tested with `IsNone()`.

## Logging

```cpp
DECLARE_LOG_CATEGORY_EXTERN(LogMyGame, Log, All);     // MyGame.h
DEFINE_LOG_CATEGORY(LogMyGame);                       // MyGame.cpp

UE_LOG(LogMyGame, Warning, TEXT("Spawned %s"), *GetNameSafe(Actor));
UE_LOGF(LogMyGame, Warning, "Spawned %ls", *GetNameSafe(Actor));             // no TEXT(), and %ls for FString
UE_LOGFMT(LogMyGame, Log, "Hit {Target} for {Damage}", GetNameSafe(Target), Damage);   // "Logging/StructuredLog.h"
```
- The engine's own code uses `UE_LOGF` in 5.9, with a plain literal instead of `TEXT()`. `UE_LOG` still works. Don't mix them: `%s` with a `TCHAR` string in `UE_LOGF` is wrong, it takes `%ls` [source: LogMacros.h].
- Conditional: `UE_CLOG(Condition, ...)`, `UE_CLOGF`.
- Verbosity: `Fatal` (crashes), `Error`, `Warning`, `Display`, `Log`, `Verbose`, `VeryVerbose`. At runtime `Log LogMyGame Verbose` in the console, for good `[Core.Log]` with `LogMyGame=Verbose` in `DefaultEngine.ini`.
- Read it with `ue_log`, `filter: "LogMyGame"`.

## Assertions

| Macro | In Shipping | When it fails |
|---|---|---|
| `check(E)`, `checkf(E, TEXT("..."), ...)` | Gone, `E` is **not** evaluated | Crash |
| `checkSlow(E)` | Debug builds only | Crash |
| `checkNoEntry()`, `unimplemented()` | Gone | Crash |
| `verify(E)`, `verifyf` | `E` still runs | Crash outside Shipping |
| `ensure(E)`, `ensureMsgf` | `E` runs, gives a bool | Logs a callstack once per place, goes on |
| `ensureAlways(E)`, `ensureAlwaysMsgf` | Runs | Logs every time |

In gameplay code write `if (!ensure(Ptr)) return;`. A `check` takes the whole editor down, with unsaved work in it. Never use `check` for data from assets or players.

## Subsystems

Singletons that the engine creates for you. Better than your own singleton or a fat GameInstance.

| Base | Lives as long as | Get it |
|---|---|---|
| `UEngineSubsystem` | The process | `GEngine->GetEngineSubsystem<T>()` |
| `UEditorSubsystem` (module `EditorSubsystem`) | The editor | `GEditor->GetEditorSubsystem<T>()` |
| `UGameInstanceSubsystem` | The session, across level travel | `GetGameInstance()->GetSubsystem<T>()` |
| `UWorldSubsystem`, `UTickableWorldSubsystem` | One world | `GetWorld()->GetSubsystem<T>()` |
| `ULocalPlayerSubsystem` | One local player | `ULocalPlayer::GetSubsystem<T>(LocalPlayer)` |

- Override `Initialize(FSubsystemCollectionBase&)` and `Deinitialize()`. Needs another subsystem first? `Collection.InitializeDependency<UOther>();`
- A world subsystem is made for game, PIE **and editor** worlds. Game only: override `DoesSupportWorldType(const EWorldType::Type WorldType) const` [source].
- `OnWorldBeginPlay(UWorld&)` is the place for "the game starts now".
- Blueprint gets them as "Get <Name>" nodes.

## Interfaces

```cpp
UINTERFACE(MinimalAPI, Blueprintable)
class UInteractable : public UInterface { GENERATED_BODY() };

class MYGAME_API IInteractable
{
    GENERATED_BODY()
public:
    UFUNCTION(BlueprintNativeEvent, BlueprintCallable, Category = "Interaction")
    void Interact(AActor* Interactor);          // not "Instigator": AActor has a member of that name
};

UCLASS()
class AMyDoor : public AActor, public IInteractable
{
    GENERATED_BODY()
public:
    virtual void Interact_Implementation(AActor* Interactor) override;
};

if (Target && Target->Implements<UInteractable>())
{
    IInteractable::Execute_Interact(Target, this);          // C++ and Blueprint implementers
}
```
- `Cast<IInteractable>(Obj)` finds C++ implementers only.
- Store it as `TScriptInterface<IInteractable>`. An `IInteractable*` in a `UPROPERTY` or `UFUNCTION` is a UHT error.
- C++ only: `UINTERFACE(meta = (CannotImplementInterfaceInBlueprint))` with plain virtual functions. Such an interface can't have Blueprint events.

## Threads

UObjects belong to the game thread. Compute elsewhere, apply here.

```cpp
#include "Async/Async.h"

TWeakObjectPtr<AMyActor> WeakThis(this);
Async(EAsyncExecution::ThreadPool, [WeakThis, Input = MoveTemp(InputCopy)]()
{
    FMyResult Result = HeavyCompute(Input);                 // no UObjects in here
    AsyncTask(ENamedThreads::GameThread, [WeakThis, Result = MoveTemp(Result)]()
    {
        if (AMyActor* Self = WeakThis.Get()) { Self->ApplyResult(Result); }
    });
});
```
- New code can use `UE::Tasks::Launch(UE_SOURCE_LOCATION, Lambda)` (`Tasks/Task.h`). Loops over data: `ParallelFor`.
- A thread of your own is an `FRunnable`. Stop it with `std::atomic<bool>`: `FThreadSafeBool` is deprecated [source].
- Waiting in gameplay is a timer, not a thread.
- `TSharedPtr`, `TUniquePtr` are for non-UObjects, and never in a `UPROPERTY`.

## Build and Live Coding

- **Linux and Mac have no Live Coding.** `bWithLiveCoding` is on only for Windows x64 [source: TargetRules.cs]. Every change there is: close the editor, `ue_build`, start again. Put numbers you want to tune into properties or console variables, so that you don't need a build for them.
- On Windows Ctrl+Alt+F11, or `LiveCodingToolset.CompileLiveCoding`, patches function bodies in the running editor. Changed headers with `UPROPERTY`, `UFUNCTION`, `UCLASS` or another memory layout still need the full build.
- "Unable to build while Live Coding is active" means the editor is open.

## Includes

- `CoreMinimal.h`, then the headers you use. Forward declare in headers, include in the `.cpp`. Not `Engine.h`.
- The path in the `#include` starts below `Public/` or `Classes/`. Find it with a grep for `class .*_API UFoo`.
- Unity builds hide missing includes. They come out when files are regrouped. To find them early set `bUseUnity = false;` in the `.Build.cs` for one build.

## Error messages [source: UHT]

| Message | Cause |
|---|---|
| `undefined symbol` (Linux), `LNK2019` (Windows) | Module missing in `.Build.cs`, `MYGAME_API` missing, or a `MinimalAPI` class whose function isn't exported |
| The same for `Foo_Implementation` or `Foo_Validate` | Declared by the macro, never written |
| `#include found after .generated.h file` | It has to be the last include |
| `Expected a GENERATED_BODY() at the start of the class` | Missing, or not first |
| `Unknown specifier 'X' found while parsing ...` | Typo, or a meta key outside of `meta = (...)` |
| `'X' cannot be defined in 'Y' as it is already defined in scope 'Z' (shadowing is not allowed)`, `declaration shadows a field` | Name clash with a member. Rename yours |
| `Two headers with the same name is not allowed.` | Also across folders |
| `BlueprintReadWrite should not be used on private members` | `AllowPrivateAccess`, or make it protected |
| `Type 'X' is not supported by blueprint.` | Often `uint32`, `uint16`, or a struct without `BlueprintType` |
| `UFunctions cannot take a TObjectPtr as a function parameter or return value.` | Use `T*` |
| `Class variables cannot be stored in TSoftObjectPtr, use TSoftClassPtr instead.` | As it says |
| `UProperties should not be wrapped by WITH_EDITOR, use WITH_EDITORONLY_DATA instead.` | As it says |
| Long template error at `AddDynamic` | Parameter types differ, compare `const` and `&` too |
| `ensure`: `Unable to bind delegate to ...` | The function has no `UFUNCTION()` |

## What goes wrong in practice

| What you see | Why, and what to do |
|---|---|
| A build breaks with a name that looks harmless: `Turn`, `Now`, `Speed`, `Shoulder` | It clashes with a member of the base class, or with a file that the unity build puts next to yours. Use longer names that say what they belong to [tested] |
| A sound loaded by name crashes the game while it plays | Only a local held it, and the garbage collector took it. Hold it in a `UPROPERTY` until it is done [tested] |
| A function called on an actor of a streamed level uses null members | The actor exists before its `BeginPlay`. Ask `HasActorBegunPlay()`, and otherwise remember the call and run it in `BeginPlay` [tested] |
| Your fix changes nothing | The build failed and the old program ran. Read the last line of the build [tested] |
| Crash some minutes after a level change | A lambda holds a raw `this`, or a UObject member lacks `UPROPERTY` |
| `GetWorld()` is null | You are in a constructor |
| `CreateDefaultSubobject` crashes | Constructor only. At runtime `NewObject` and `RegisterComponent()` |

## Check before you report

- [ ] `ue_build` succeeded, without new warnings in your files.
- [ ] Every UObject member is a `UPROPERTY` or weak on purpose.
- [ ] Lifecycle overrides call `Super::`. No runtime module depends on `UnrealEd`.
- [ ] After a run `ue_log` shows no `Ensure condition failed`, no `Error` from your code.
- [ ] You said what was only compiled and what was really tried.
