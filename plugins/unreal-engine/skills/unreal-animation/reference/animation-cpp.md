# Animation C++: instance, notifies, montages, layers

Signatures checked in 5.9 [source]. Build.cs: `"Engine"` has the anim instance, montages and notifies. Add `"AnimGraphRuntime"` for `UKismetAnimationLibrary`, `USequenceEvaluatorLibrary` and the node structs, `"AnimationLocomotionLibraryRuntime"` for distance matching, `"AnimationWarpingRuntime"`, `"MotionWarping"`, `"PoseSearch"` only when used (and the plugin in the `.uproject`).

## The rule

Read gameplay once a frame on the game thread, store it, let the graph read only what is stored. Nothing in the graph or in its node functions may touch an actor, a component or the world.

```cpp
UCLASS()
class MYGAME_API UMyAnimInstance : public UAnimInstance
{
    GENERATED_BODY()
protected:
    virtual void NativeInitializeAnimation() override;
    virtual void NativeUpdateAnimation(float DeltaSeconds) override;            // game thread: copy
    virtual void NativeThreadSafeUpdateAnimation(float DeltaSeconds) override;  // worker: work it out

    UPROPERTY(BlueprintReadOnly, Transient, Category = "Move") float Speed = 0.f;
    UPROPERTY(BlueprintReadOnly, Transient, Category = "Move") float Direction = 0.f;   // -180..180
    UPROPERTY(BlueprintReadOnly, Transient, Category = "Move") bool bWantsToMove = false;
    UPROPERTY(BlueprintReadOnly, Transient, Category = "Move") bool bFalling = false;
    UPROPERTY(BlueprintReadOnly, Transient, Category = "Aim") float AimPitch = 0.f;
    UPROPERTY(BlueprintReadOnly, Transient, Category = "Aim") float AimYaw = 0.f;
private:
    UPROPERTY(Transient) TObjectPtr<ACharacter> Body;
    FVector Velocity = FVector::ZeroVector, Acceleration = FVector::ZeroVector;
    FRotator Facing = FRotator::ZeroRotator, AimAt = FRotator::ZeroRotator;
    bool bFallingNow = false;
};
```

```cpp
#include "KismetAnimationLibrary.h"     // AnimGraphRuntime

void UMyAnimInstance::NativeInitializeAnimation()
{
    Super::NativeInitializeAnimation();
    Body = Cast<ACharacter>(TryGetPawnOwner());       // null in the editor's preview
}

void UMyAnimInstance::NativeUpdateAnimation(float DeltaSeconds)
{
    Super::NativeUpdateAnimation(DeltaSeconds);
    if (!Body) return;
    const UCharacterMovementComponent* Move = Body->GetCharacterMovement();
    Velocity = Body->GetVelocity();
    Acceleration = Move->GetCurrentAcceleration();
    Facing = Body->GetActorRotation();
    AimAt = Body->GetBaseAimRotation();
    bFallingNow = Move->IsFalling();
}

void UMyAnimInstance::NativeThreadSafeUpdateAnimation(float DeltaSeconds)
{
    Super::NativeThreadSafeUpdateAnimation(DeltaSeconds);
    Speed = Velocity.Size2D();
    bWantsToMove = Speed > 3.f && !Acceleration.IsNearlyZero();
    bFalling = bFallingNow;
    Direction = UKismetAnimationLibrary::CalculateDirection(Velocity, Facing);
    const FRotator Off = (AimAt - Facing).GetNormalized();
    AimPitch = Off.Pitch; AimYaw = Off.Yaw;
}
```

- Use **acceleration** for "wants to move" and **velocity** for speed. That is how a stop starts before the body has slowed down.
- On other players' characters acceleration is only the direction of travel with length 1 (`UpdateProxyAcceleration`), so a stop shows only in falling speed. `p.EnableCharacterAccelerationReplication 1` sends the real one; it is off by default.
- `UAnimInstance::CalculateDirection` is deprecated. Use the library above.
- An Anim Blueprint on top: give it this class as parent (`AnimBlueprintFactory` with `parent_class` and `target_skeleton`, or `SetParent` of the Blueprint toolset).
- Blueprint-only characters: override **Blueprint Thread Safe Update Animation** and read the owner through **Property Access**.

## A function bound to a graph node

```cpp
#include "SequenceEvaluatorLibrary.h"
#include "AnimDistanceMatchingLibrary.h"

UFUNCTION(BlueprintCallable, Category = "Move", meta = (BlueprintThreadSafe))
void UpdateStop(const FAnimUpdateContext& Context, const FAnimNodeReference& Node);

void UMyAnimInstance::UpdateStop(const FAnimUpdateContext& Context, const FAnimNodeReference& Node)
{
    EAnimNodeReferenceConversionResult Result;
    const FSequenceEvaluatorReference Clip = USequenceEvaluatorLibrary::ConvertToSequenceEvaluator(Node, Result);
    if (Result == EAnimNodeReferenceConversionResult::Succeeded)
        UAnimDistanceMatchingLibrary::DistanceMatchToTarget(Clip, DistanceToStop, TEXT("Distance"));
}
```
Bind it on the node: Details > Functions > On Update, or ask the AnimBlueprint toolset's `Schema` how the node spells its functions.

## Notify and notify state

```cpp
UCLASS(meta = (DisplayName = "Footstep"))
class MYGAME_API UAnimNotify_Footstep : public UAnimNotify
{
    GENERATED_BODY()
public:
    virtual void Notify(USkeletalMeshComponent* Mesh, UAnimSequenceBase* Clip, const FAnimNotifyEventReference& Event) override;
    virtual FString GetNotifyName_Implementation() const override { return TEXT("Footstep"); }
    UPROPERTY(EditAnywhere, Category = "Footstep") FName Foot = TEXT("foot_l");
};

UCLASS(meta = (DisplayName = "Hit Window"))
class MYGAME_API UAnimNotifyState_HitWindow : public UAnimNotifyState
{
    GENERATED_BODY()
public:
    virtual void NotifyBegin(USkeletalMeshComponent* Mesh, UAnimSequenceBase* Clip, float Length, const FAnimNotifyEventReference& Event) override;
    virtual void NotifyTick(USkeletalMeshComponent* Mesh, UAnimSequenceBase* Clip, float DeltaTime, const FAnimNotifyEventReference& Event) override;
    virtual void NotifyEnd(USkeletalMeshComponent* Mesh, UAnimSequenceBase* Clip, const FAnimNotifyEventReference& Event) override;
};
```

- One notify object is **shared by every character** that plays the clip. Keep nothing on it. Tell the owner through an interface or a component; the component remembers who was already hit.
- Notifies also run in the editor's preview. Check `Mesh->GetWorld()->IsGameWorld()` or the interface.
- Versions without the `Event` argument are gone.
- Don't trust `NotifyEnd` alone: clean up in the montage's end delegate too.
- Queued notifies (default) arrive after the pose was worked out. For logic that must be exact to the frame in a montage use the type **Branching Point**.
- A hit window belongs inside the fast part, not at the start of the wind-up.
- Notifies fire only where the mesh updates its pose. Off screen and on a dedicated server that depends on this option of the mesh:

| `VisibilityBasedAnimTickOption` | When not drawn |
|---|---|
| `AlwaysTickPoseAndRefreshBones` | everything. Players, anything hit by bones |
| `AlwaysTickPose` | graph and notifies, bones stay |
| `OnlyTickMontagesAndRefreshBonesWhenPlayingMontages` | montages with their bones, no graph |
| `OnlyTickMontagesWhenNotRendered` | montages and their notifies only |
| `OnlyTickPoseWhenRendered` | nothing. Never for what the rules depend on |

## Montages

```cpp
if (UAnimInstance* Anim = GetMesh()->GetAnimInstance(); Anim && Anim->Montage_Play(Attack) > 0.f)   // 0 = it didn't start
{
    FOnMontageEnded Done; Done.BindUObject(this, &AMyCharacter::OnAttackEnded);    // (UAnimMontage*, bool bInterrupted)
    Anim->Montage_SetEndDelegate(Done, Attack);
}
```

- Further: `Montage_JumpToSection`, `Montage_SetNextSection` (combos), `Montage_Stop(BlendOut, Montage)`, `Montage_IsPlaying`, `Montage_SetBlendingOutDelegate`, `Montage_GetCurrentSection`. "Montage Notify" events come through `OnPlayMontageNotifyBegin` and `OnPlayMontageNotifyEnd`.
- For a single clip skip the asset: `PlaySlotAnimationAsDynamicMontage_WithBlendSettings` with inertial blends (`engine-5.9.md`).
- Nothing plays if the graph has no **Slot** node with the slot's name. `Montage_Play` still returns a length. A Slot node in an Anim Blueprint registers its name on the skeleton when it compiles.
- Sections and slots of a montage **asset** can't be set from Python (`CompositeSections` isn't exposed, `SlotAnimTracks` is read only). Make a one-clip montage with `AnimMontageFactory.source_animation`, or add a small editor-only C++ function that calls `AddSlot` and `AddAnimCompositeSection`. By hand: Montage editor, right-click the section bar.
- Montages don't replicate. Best first: the ability task `PlayMontageAndWait` (`unreal-gas`), a replicated state whose `OnRep` plays it, a multicast.

## Layers per weapon

An Anim Layer Interface names the layers ("UpperBody_Aim"). The main graph calls them, each weapon has an Anim Blueprint that fills them:

```cpp
GetMesh()->LinkAnimClassLayers(RifleLayers);      // TSubclassOf<UAnimInstance>; UnlinkAnimClassLayers takes it off
```
Layers the weapon doesn't fill keep the main graph's version. Worth it from about three weapons with their own stance. For one pistol a slot is enough. The layer's instance reads the main one through a thread-safe getter (`GetOwningComponent()->GetAnimInstance()`).

## Root motion

- Off for walking: the movement component moves the capsule, the clip follows. On for vaults, dodges, takedowns, where the place at the end matters.
- Default mode is **Root Motion from Montages Only**. "From Everything" works without a network only.
- Moves and then snaps back: root motion is off on the sequence, or the mode doesn't take it from there.
- Aim the end at a target with Motion Warping: a `MotionWarping` notify state over the approach with a target name, then `AddOrUpdateWarpTargetFromLocationAndRotation(Name, Where, Facing)` before the montage starts. It ignores height by default (`bIgnoreZAxis`): turn that off for ledges.
