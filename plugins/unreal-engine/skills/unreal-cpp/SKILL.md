---
name: unreal-cpp
description: Writing Unreal C++ - UCLASS, UPROPERTY and UFUNCTION specifiers, coding standard, containers, delegates, timers, subsystems, async, smart pointers, and compile, link and UHT errors. Load whenever you create or edit .h or .cpp files.
---

# Unreal C++

Checked against the 5.9 source. Tags: [source] read in the engine source, [tested] seen in our test project, [practice] common practice, [judgement] our opinion.

Load `unreal-fundamentals` first (modules, garbage collection, CDO, paths). Then:
- `reference/specifiers.md`: every valid specifier, the useful meta keys. Read it before you write a specifier you aren't sure of.
- `reference/delegates-and-timers.md`: events, callbacks, timers, signatures of the engine's own delegates.

Elsewhere: GameMode, pawn, input, spawning in `unreal-gameplay-framework`. Exposing C++ to Blueprint in `unreal-blueprints`. Replication in `unreal-multiplayer`. Builds, packaging, tests in `unreal-pipeline`.

## The tools for this

Load them with ToolSearch: `select:mcp__unreal__ue_api,mcp__unreal__ue_build,mcp__unreal__ue_log,mcp__unreal__ue_run_tests`.
`ue_api`: what a C++ type or function takes, its include and module; `ue_build`: build; `files` compiles single files beside the editor; `ue_log`: each error once; `ue_run_tests`: automation tests; `ue_log crash`: the last crash.

## A change, step by step

1. Find the module (`ue_project_info`) and match its layout.
2. Ask `ue_api` about every engine function you aren't sure of: signature, include, module, and what replaces a deprecated one.
3. Write header and `.cpp`. New module used? Add it to `<Module>.Build.cs`.
4. `ue_build` with `files` while you write, then once with `restart_editor: true`. Only `Result: Succeeded` counts. Fix the first error first, the others often follow from it.
5. Run the thing, read `ue_log`.

## Classes
- `#include "<File>.generated.h"` last, `GENERATED_BODY()` first, `MYGAME_API` on every class another module uses, `Super::` in every lifecycle override, `bCanEverTick = false` unless it ticks.
- Component pointers are `VisibleAnywhere`, never `EditAnywhere`. `EditDefaultsOnly` is set on the Blueprint class, `EditAnywhere` per placed actor too.
- Private members shown to Blueprint need `meta = (AllowPrivateAccess = "true")`.
- `UFUNCTION(CallInEditor)` is a button in the Details panel. `UFUNCTION(meta = (PythonCallable))`: Python and agent tools call it, Blueprint doesn't see it [source].
- UHT demands a `Category` only in engine modules [source]. Write it anyway.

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
- What the player reads is `FText`, never built from an `FString`. `FName` is for identifiers and ignores case.
- `#undef LOCTEXT_NAMESPACE` at the end of the file: in a unity build it leaks into the next one.
- `TCHAR_TO_UTF8(*S)` lives until the end of the statement, don't store it.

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
In gameplay code write `if (!ensure(Ptr)) return;`: it logs a callstack once per place and goes on. A `check` takes the whole editor down, with unsaved work in it: never for data from assets or players. In Shipping `check(E)` is gone and `E` is **not** evaluated; `verify(E)` and `ensure(E)` still run it.

## Subsystems

Better than your own singleton or a fat GameInstance. `UGameInstanceSubsystem` lives across level travel, `UWorldSubsystem` (`UTickableWorldSubsystem`) one world, `ULocalPlayerSubsystem` one player, `UEditorSubsystem` is in the module `EditorSubsystem`.
- Needs another subsystem first? `Collection.InitializeDependency<UOther>();`
- A world subsystem is made for game, PIE **and editor** worlds. Game only: override `DoesSupportWorldType(const EWorldType::Type WorldType) const` [source].
- `OnWorldBeginPlay(UWorld&)` is the place for "the game starts now".
- Blueprint gets them as "Get <Name>" nodes.

## Interfaces

- With `BlueprintNativeEvent` functions, test `Target->Implements<UInteractable>()` and call `IInteractable::Execute_Interact(Target, this)`: that reaches C++ and Blueprint implementers. `Cast<IInteractable>(Obj)` finds C++ ones only.
- Don't name a parameter `Instigator`: `AActor` has a member of that name.
- Store it as `TScriptInterface<IInteractable>`. An `IInteractable*` in a `UPROPERTY` or `UFUNCTION` is a UHT error.
- C++ only: `UINTERFACE(meta = (CannotImplementInterfaceInBlueprint))` with plain virtual functions. Such an interface can't have Blueprint events.

## Threads

UObjects belong to the game thread. Compute elsewhere on copies, come back with `AsyncTask(ENamedThreads::GameThread, ...)`, and capture a `TWeakObjectPtr`, never `this`.

- New code can use `UE::Tasks::Launch(UE_SOURCE_LOCATION, Lambda)` (`Tasks/Task.h`). Loops over data: `ParallelFor`.
- A thread of your own is an `FRunnable`. Stop it with `std::atomic<bool>`: `FThreadSafeBool` is deprecated [source].
- Waiting in gameplay is a timer, not a thread.

## Build and Live Coding

- **Linux and Mac have no Live Coding.** `bWithLiveCoding` is on only for Windows x64 [source: TargetRules.cs]. While you write, `ue_build` with `files` checks single files in seconds with the editor open; to run the change, `restart_editor: true` [tested]. Put numbers you want to tune into properties or console variables, so that you don't need a build for them.
- On Windows Ctrl+Alt+F11, or `LiveCodingToolset.CompileLiveCoding`, patches function bodies in the running editor. Changed headers with `UPROPERTY`, `UFUNCTION`, `UCLASS` or another memory layout still need the full build.
- "Unable to build while Live Coding is active" means the editor is open.

## Includes

- `CoreMinimal.h`, then the headers you use. Forward declare in headers, include in the `.cpp`. Not `Engine.h`.
- The path in the `#include` starts below `Public/` or `Classes/`. `ue_api` tells it, with the module to add.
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
