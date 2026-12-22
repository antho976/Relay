# Dodge and stamina

Tags as in `SKILL.md`. The component at the end was compiled with 5.9 and passed its test: 366 cm of 350 (it ends on a whole frame), protected at 0.25 s, open at 0.35 s, five dodges in 3 s and then empty. [tested] Nobody has played with these numbers yet.

## 1. What a dodge is
Five times, and each one is a decision:

| | Start | Why |
|---|---|---|
| From the press until nothing hurts him | 0 | He pressed in time, so it counts. A dodge that protects late punishes the one who waited well |
| Protected | 0.30 s | See the table below |
| Moves | 350 cm in 0.35 s | Far enough to leave a swing, near enough to hit back |
| Open, and can't act | from 0.30 to 0.60 s | The price. Without it he only rolls |
| Next press remembered | from 0.35 s on | `FPressBuffer` in `feel.md` 4 |

All [judgement]. For comparison: a quick step in Elden Ring protects for 15 frames of 30, so 0.5 s [practice, players' wiki]. Remnant 2 makes three dodges out of one by weight: up to 25 fast and cheap, up to 50 normal and 25% dearer, up to 75 slow and 50% dearer, above that he flops on his belly. A patch later gave light armour two more protected frames and the others one. [practice, guides] Even there two frames were worth a patch.

**How much time does that give the player?** The press works in a window, and the window is the protected time minus the time the blow hurts. Counted in frames at 60 fps with `scripts/dodge_check.py`:

| Protected | Blow hurts 0.07 s | 0.10 | 0.15 | 0.20 | 0.30 |
|---|---|---|---|---|---|
| 0.20 s | 150 ms | 117 | 67 | 17 | never |
| 0.25 s | 200 ms | 167 | 117 | 67 | never |
| **0.30 s** | 250 ms | 217 | 167 | 117 | 17 |
| 0.40 s | 350 ms | 317 | 267 | 217 | 117 |

- Under 100 ms is a trick for experts. 170 to 250 ms is hard and fair. [judgement]
- So **the length of the hitting frames is your difficulty**, as much as the tell. Keep them at 0.1 s. A blow that hurts for 0.3 s can't be dodged through, only left. Say so with its shape: fire, a spinning chain, a shock wave to jump over.
- At 30 fps every number here is cut into pieces of 33 ms. Test the blow against the sweep of this frame and not only at its start.

## 2. Rules
1. **Direction is the stick at the press**, not where he looks. No stick: straight back.
2. **The dodge breaks off his own attack** until the weapon starts to hurt, and again after it hurt. In between he stands by his decision. Write it as a table in data: which state may be left by which press, from when on.
3. **A press during the dodge is kept**, a press during being hit isn't: the panic roll comes out after the blow and into the next one.
4. He can roll off an edge or he can't, but the same everywhere.
5. Tell him **why** he was not hit: cloth whips, a breath, the blow goes by loudly. The same blow must not look like a miss of the enemy.
6. Enemies turn after him until 0.2 s before the hit (`enemies.md` 7). Turning into the hit makes the dodge a lie.
7. Give him the second answer too. A shield, a parry or a step for those who can't time a roll.

## 3. Stamina
It is there so that he chooses: hit once more, or keep one dodge. If he never runs empty it is decoration. If he always does, it is a brake.

| | Start | |
|---|---|---|
| All of it | 100 | |
| Dodge | 25 | four or five in a row and then nothing |
| Light blow / heavy blow | 15 / 30 | |
| Sprint | 12 a second | free while nobody fights |
| Comes back | 45 a second, 0.6 s after the last use | full in under 3 s |

[judgement]. The rules matter more than the numbers:
- **One point is enough.** Whoever has any left may act, and it goes below zero. A press that does nothing because 2 points were missing feels broken. The price comes afterwards: he waits longer.
- It comes back at once when the fight is over.
- Empty is heard and seen on **him**: breath, shoulders, the blade drops. The bar is for those who look.
- Enemies have it as well, or something like it: after a string they breathe. That is his opening (`bosses.md`).
- Budget: `dodge_check.py` says what dodging a whole string costs. Over 75 and he has nothing left to hit with.

## 4. In C++
```cpp
// DodgeComponent.h
UCLASS(ClassGroup = Combat, meta = (BlueprintSpawnableComponent))
class UDodgeComponent : public UActorComponent
{
	GENERATED_BODY()
public:
	UDodgeComponent() { PrimaryComponentTick.bCanEverTick = true; }

	UPROPERTY(EditAnywhere, Category = Dodge) float Distance = 350.f, MoveTime = 0.35f, Whole = 0.60f, Cost = 25.f;
	UPROPERTY(EditAnywhere, Category = Dodge) float ProtectFrom = 0.f, ProtectFor = 0.30f;         // s after the press
	UPROPERTY(EditAnywhere, Category = Stamina) float Most = 100.f, BackPerSecond = 45.f, BackAfter = 0.6f;
	UPROPERTY(BlueprintAssignable) FOnDodge OnDodge;       // clip, cloth, dust, sound
	UPROPERTY(BlueprintAssignable) FOnDodge OnSaved;       // a blow went through him: tell him so

	bool TryDodge(FVector Way);                            // ask every frame while the press is remembered
	bool Spend(float Amount);                              // every swing and sprint asks here
	bool IsBusy() const { return Since() < Whole; }
	bool IsProtected() const { return Since() >= ProtectFrom && Since() < ProtectFrom + ProtectFor; }
	bool Saves();                                          // in TakeDamage: if (Dodge->Saves()) return 0.f;
	virtual void TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Fn) override;
private:
	double Since() const { return GetWorld()->GetTimeSeconds() - Pressed; }
	double Pressed = -100., Spent = -100.;
	float Left = 100.f;
};
```
```cpp
bool UDodgeComponent::Spend(float Amount)
{
	if (Left <= 0.f) return false;                 // one point is enough, and it may go below zero
	Left -= Amount;
	Spent = GetWorld()->GetTimeSeconds();
	return true;
}
bool UDodgeComponent::TryDodge(FVector Way)
{
	ACharacter* Who = Cast<ACharacter>(GetOwner());
	if (!Who || IsBusy() || !Who->GetCharacterMovement()->IsMovingOnGround() || !Spend(Cost)) return false;
	Way.Z = 0.;
	Way = Way.IsNearlyZero() ? -Who->GetActorForwardVector() : Way.GetSafeNormal();
	Pressed = GetWorld()->GetTimeSeconds();

	// Code moves him, the clip plays in place: the distance is a number in data, not a property of the clip.
	TSharedPtr<FRootMotionSource_ConstantForce> Push = MakeShared<FRootMotionSource_ConstantForce>();
	Push->InstanceName = TEXT("Dodge");
	Push->AccumulateMode = ERootMotionAccumulateMode::Override;
	Push->Settings.SetFlag(ERootMotionSourceSettingsFlags::IgnoreZAccumulate);   // he still falls off an edge
	Push->Priority = 5;
	Push->Force = Way * (Distance / MoveTime);     // a velocity, whatever the name says
	Push->Duration = MoveTime;
	Push->FinishVelocityParams.Mode = ERootMotionFinishVelocityMode::ClampVelocity;
	Push->FinishVelocityParams.ClampVelocity = Who->GetCharacterMovement()->MaxWalkSpeed;
	Who->GetCharacterMovement()->ApplyRootMotionSource(Push);
	OnDodge.Broadcast();
	return true;
}
bool UDodgeComponent::Saves()
{
	if (!IsProtected()) return false;
	OnSaved.Broadcast();
	return true;
}
void UDodgeComponent::TickComponent(float Dt, ELevelTick Type, FActorComponentTickFunction* Fn)
{
	Super::TickComponent(Dt, Type, Fn);
	if (!IsBusy() && GetWorld()->GetTimeSeconds() - Spent >= BackAfter) Left = FMath::Min(Most, Left + BackPerSecond * Dt);
}
```
`FOnDodge` is `DECLARE_DYNAMIC_MULTICAST_DELEGATE(FOnDodge);`. `UPROPERTY` with several names in one line compiles for plain numbers; give each its own line when it needs its own comment in the editor.

With `unreal-gas` instead: the dodge is an ability with a cost effect, the protection a tag (`State.Protected`) given for its time by an effect with a duration, and the damage calculation asks for the tag. `UAbilityTask_ApplyRootMotionConstantForce` moves him and is predicted. [source]
Several players: the player's own machine has to decide whether he was protected, and the server checks it loosely. Otherwise everybody with a slow line gets hit in the middle of a good dodge (`unreal-multiplayer`).

## 5. Prove it
- [ ] `dodge_check.py` on the real numbers of every enemy: nothing that can't be dodged, unless you meant it.
- [ ] A test moves him for 0.35 s in a small world: distance, protected at 0.25 s, open at 0.35 s. Such a world ticks nobody until `GetWorldSettings()->NotifyBeginPlay()`, and a character without a controller needs `bRunPhysicsWithNoController` and `SetDefaultMovementMode()`. [tested]
- [ ] A robot that presses at the tell plus 0.35 s gets through every attack, ten times out of ten. One that presses at random doesn't.
- [ ] The log has a line for each saved blow, so you can tell a dodge from a miss.
- [ ] A still of the frame in which he was saved: can one see why?
- [ ] The person's one question: "when you got hit, did you know what you did wrong?"
