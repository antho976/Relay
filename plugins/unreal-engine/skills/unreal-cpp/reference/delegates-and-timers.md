# Delegates and timers

Checked against the 5.9 source. [source] = read there.

## Which kind

| Kind | Declare | Binds to | Blueprint |
|---|---|---|---|
| Single | `DECLARE_DELEGATE[_RetVal][_NParams]` | One function, may return a value | No |
| Multicast | `DECLARE_MULTICAST_DELEGATE[_NParams]` | Many, no return value | No |
| Thread-safe multicast | `DECLARE_TS_MULTICAST_DELEGATE[_NParams]` | Many | No |
| Dynamic single | `DECLARE_DYNAMIC_DELEGATE[_RetVal][_NParams]` | One `UFUNCTION` | As a function parameter |
| Dynamic multicast | `DECLARE_DYNAMIC_MULTICAST_DELEGATE[_NParams]` | Many `UFUNCTION`s | `UPROPERTY(BlueprintAssignable)` |

- Blueprint has to bind it: dynamic multicast. C++ only: the plain kinds, they are faster and take lambdas.
- `DECLARE_EVENT` should be treated as deprecated, its header says so. Use a multicast delegate. The `FUNC_DECLARE_*` macros are deprecated since 5.8 [source].
- `_OneParam` up to `_NineParams`. Dynamic macros take **type and name** per parameter, the others **types only**.
- The type name starts with `F`. Declare dynamic ones at file scope, above the class.

```cpp
DECLARE_DELEGATE_RetVal_OneParam(bool, FCanInteractSignature, AActor*);
DECLARE_MULTICAST_DELEGATE_TwoParams(FOnScoreChanged, AController* /*Scorer*/, int32 /*NewScore*/);
DECLARE_DYNAMIC_DELEGATE_OneParam(FOnQueryDone, bool, bSuccess);
DECLARE_DYNAMIC_MULTICAST_DELEGATE_TwoParams(FOnHealthChangedSignature, float, NewHealth, float, HealthDelta);

// in the class
FOnScoreChanged OnScoreChanged;                                   // C++ listeners

UPROPERTY(BlueprintAssignable, Category = "Health")
FOnHealthChangedSignature OnHealthChanged;                        // Blueprint too

UFUNCTION(BlueprintCallable, Category = "Query")
void RunQuery(FOnQueryDone OnDone);                               // Blueprint passes a callback
```

## Binding, plain kinds

| Single / multicast | To | When the target dies |
|---|---|---|
| `BindUObject` / `AddUObject(Obj, &UFoo::Func)` | UObject | Not called |
| `BindWeakLambda` / `AddWeakLambda(Obj, Lambda)` | Lambda tied to a UObject | Not called. **Use this for lambdas with `this`** |
| `BindSP` / `AddSP` | Object in a shared pointer | Not called |
| `BindUFunction` / `AddUFunction(Obj, FName("Func"))` | `UFUNCTION` by name | Not called |
| `BindStatic` / `AddStatic` | Free function | n/a |
| `BindRaw` / `AddRaw` | Plain C++ object | **Crash** unless you unbind |
| `BindLambda` / `AddLambda` | Lambda | **Crash** if it holds `this` |

```cpp
Callback.ExecuteIfBound(12);                       // single. Execute() on an unbound one crashes
Callback.Unbind();

FDelegateHandle Handle = Source->OnScoreChanged.AddUObject(this, &AMyHUD::HandleScore);
Source->OnScoreChanged.Broadcast(Controller, 10);
Source->OnScoreChanged.Remove(Handle);             // lambdas can only be removed by handle
Source->OnScoreChanged.RemoveAll(this);

FTimerDelegate WithPayload = FTimerDelegate::CreateUObject(this, &AMyActor::SpawnWave, WaveIndex);   // extra values at the end
```
`Broadcast` calls the listeners in **reverse** order of binding, and one that is added during the broadcast isn't called in that round [source: MulticastDelegateBase.h]. Never depend on the order.

## Binding, dynamic kinds

```cpp
UFUNCTION()                                        // required
void HandleHealthChanged(float NewHealth, float HealthDelta);

Health->OnHealthChanged.AddUniqueDynamic(this, &AMyHUD::HandleHealthChanged);   // AddDynamic twice binds twice
Health->OnHealthChanged.RemoveDynamic(this, &AMyHUD::HandleHealthChanged);

FOnQueryDone Done;
Done.BindDynamic(this, &AMyActor::HandleQueryDone);
```
- The second argument is written out as `&Class::Function`, never a variable.
- Without `UFUNCTION()` it compiles and fails while running: `Unable to bind delegate to 'X' (function might not be marked as a UFUNCTION or object may be pending kill)`.
- Bind in `BeginPlay`, `PostInitializeComponents` or a widget's `NativeConstruct`. In a constructor the binding ends up in the CDO.
- Unbind in `EndPlay` when the source lives longer than you.

## The engine's delegates

All with `AddDynamic` [source: Actor.h, PrimitiveComponent.h]:

| Delegate | Parameters |
|---|---|
| `AActor::OnActorBeginOverlap`, `OnActorEndOverlap` | `AActor* OverlappedActor, AActor* OtherActor` |
| `AActor::OnActorHit` | `AActor* SelfActor, AActor* OtherActor, FVector NormalImpulse, const FHitResult& Hit` |
| `AActor::OnDestroyed` | `AActor* DestroyedActor` |
| `AActor::OnEndPlay` | `AActor* Actor, EEndPlayReason::Type EndPlayReason` |
| `AActor::OnTakeAnyDamage` | `AActor* DamagedActor, float Damage, const UDamageType* DamageType, AController* InstigatedBy, AActor* DamageCauser` |
| `UPrimitiveComponent::OnComponentBeginOverlap` | `UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex, bool bFromSweep, const FHitResult& SweepResult` |
| `UPrimitiveComponent::OnComponentEndOverlap` | `UPrimitiveComponent* OverlappedComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, int32 OtherBodyIndex` |
| `UPrimitiveComponent::OnComponentHit` | `UPrimitiveComponent* HitComponent, AActor* OtherActor, UPrimitiveComponent* OtherComp, FVector NormalImpulse, const FHitResult& Hit` |

Plain ones, with `AddUObject` or `AddStatic`: `FWorldDelegates::OnPostWorldInitialization (UWorld*, const UWorld::InitializationValues)`, `FCoreUObjectDelegates::PostLoadMapWithWorld (UWorld*)`, editor only `FEditorDelegates::BeginPIE` and `EndPIE (bool bIsSimulating)`.

Overlaps need `SetGenerateOverlapEvents(true)` on both components and responses that fit (the trap with trigger profiles: `unreal-gameplay-framework`). Physics hits need `SetNotifyRigidBodyCollision(true)`.

## Timers

```cpp
#include "TimerManager.h"

FTimerHandle FireTimerHandle;                      // member

GetWorldTimerManager().SetTimer(FireTimerHandle, this, &AMyWeapon::FireOnce, 0.1f, /*bLoop*/ true, /*FirstDelay*/ 0.5f);

GetWorld()->GetTimerManager().SetTimer(ExplodeTimerHandle,
    FTimerDelegate::CreateWeakLambda(this, [this]() { Explode(); }), 3.f, false);

GetWorldTimerManager().SetTimerForNextTick(this, &AMyActor::DeferredInit);

FTimerManagerTimerParameters Params;               // instead of bLoop and FirstDelay
Params.bLoop = true;
Params.bMaxOncePerFrame = true;
GetWorldTimerManager().SetTimer(PollTimerHandle, this, &AMyActor::Poll, 0.02f, Params);

GetWorldTimerManager().IsTimerActive(FireTimerHandle);
GetWorldTimerManager().GetTimerRemaining(FireTimerHandle);      // -1 when there is none
GetWorldTimerManager().PauseTimer(FireTimerHandle);             // UnPauseTimer
GetWorldTimerManager().ClearTimer(FireTimerHandle);
GetWorldTimerManager().ClearAllTimersForObject(this);           // in EndPlay
```
- `GetWorldTimerManager()` is a member of `AActor`. Elsewhere `GetWorld()->GetTimerManager()`.
- A looping timer shorter than a frame fires several times in one frame to catch up, unless `bMaxOncePerFrame` is set [source].
- A rate of 0 or less clears the timer. Setting an active handle again restarts it.
- Timers stop while the game is paused and follow time dilation [source: LevelTick.cpp]. To ignore both use `FTSTicker::GetCoreTicker()`, or a tick with `bTickEvenWhenPaused`.
- A timer that has to live through a level change belongs to `GetGameInstance()->GetTimerManager()`.
- A lambda without an object (`SetTimer(Handle, [this]() {...}, ...)`) isn't weak. Use `CreateWeakLambda`.

Blueprint: Delay can't be cancelled. "Set Timer by Event" and "Set Timer by Function Name" give a handle that can.
