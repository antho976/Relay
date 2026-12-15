---
name: unreal-gas
description: The Gameplay Ability System in Unreal Engine 5.9 C++ - where the AbilitySystemComponent lives, init order, AttributeSets, GameplayEffects and their components, abilities and AbilityTasks, Gameplay Tags and Cues, input, prediction, the console commands and toolsets to test it. Use when adding or debugging abilities, attributes, damage, buffs, cooldowns or anything on UAbilitySystemComponent, or an ability that will not activate.
---

# Gameplay Ability System

Names and signatures were read in the 5.9 source; the code here was not compiled in 5.9. [source] = read in the engine,
[judgement] = our opinion. Epic's own short manual is in the plugin: `Engine/Plugins/Runtime/GameplayAbilities/README.md`.

- `reference/gas-setup-cpp.md`: whole setup (tags, AttributeSet, PlayerState with the ASC, character, input). Read it when you
  add GAS to a project.
- `reference/gas-abilities-effects-cpp.md`: an ability with a montage, effects in C++, a damage calculation, a cost. Read it
  before you write any of those.

Related: `unreal-multiplayer`, `unreal-gameplay-framework`, `unreal-animation` (montages, notifies), `unreal-gameplay` (what the
numbers should be).

## The tools for this

Claude shows only their names until they are loaded. Load these in one go with ToolSearch: `select:mcp__unreal__ue_build,mcp__unreal__ue_play,mcp__unreal__ue_console,mcp__unreal__ue_data_table,mcp__unreal__ue_run_tests,mcp__unreal__ue_log`.

| Tool | What it gives you |
|---|---|
| `ue_build` | build the C++; `restart_editor: true` quits, builds and starts the editor again |
| `ue_play` | play the game: press keys, take pictures, read values while it runs |
| `ue_console` | one console command or variable |
| `ue_data_table` | a Data Table out to CSV or JSON, and back in |
| `ue_run_tests` | run the automation tests, without a window |
| `ue_log` | the editor's or game's log, filtered |

## Use it or not

Use it for many abilities with costs, cooldowns and stacking effects, or for an online game that needs prediction. Don't use it
for a single-player game with a health number and five actions: a component with a few functions is faster to write, and GAS
fails without a word. Gameplay Tags work without it. [judgement]

Plugin `GameplayAbilities` on. Build.cs: `GameplayAbilities`, `GameplayTags`, `GameplayTasks`. `InitGlobalData` is called for you
since 5.3: delete the line if a tutorial gave you one.

## What changed, so old code and tutorials mislead

| Old | 5.9 |
|---|---|
| `AddReplicatedLooseGameplayTag` | Gone. `AddLooseGameplayTag(Tag, 1, EGameplayTagReplicationState::TagOnly)`. The default is still not replicated |
| `AbilityTags.AddTag` | `SetAssetTags(FGameplayTagContainer(TAG))` in the constructor, `GetAssetTags()` to read (5.5) |
| `DynamicAbilityTags` on the spec | `GetDynamicSpecSourceTags()` (5.5) |
| `NonInstanced` abilities | Deprecated in 5.5. Use `InstancedPerActor` |
| `EGameplayModOp::Additive`, `Multiplicitive`, `Division` | `AddBase`, `MultiplyAdditive`, `DivideAdditive`; new are `MultiplyCompound` and `AddFinal`. The old names still compile |
| Own `ATTRIBUTE_ACCESSORS` macro | `ATTRIBUTE_ACCESSORS_BASIC(Class, Name)` ships in `AttributeSet.h` |
| `[/Script/GameplayAbilities.AbilitySystemGlobals]` in `DefaultGame.ini` | `[/Script/GameplayAbilities.GameplayAbilitiesDeveloperSettings]` (5.5) |
| Flat properties on effects (`InheritableOwnedTagsContainer`...) | Effect components (5.3) |
| `NetUpdateFrequency = 100` | `SetNetUpdateFrequency(100.f)` (5.5) |

All [source]. Modifiers add up as `((Base + AddBase) * MultiplyAdditive / DivideAdditive * MultiplyCompound) + AddFinal`. Two
`MultiplyAdditive` of 1.5 give 2.0, two `MultiplyCompound` of 1.5 give 2.25.

## Where the component lives

| On | For | Mind |
|---|---|---|
| Character | enemies, simple games | Everything is gone with the body |
| PlayerState | players who respawn | Its default update rate is 1 a second: set 100 |

The owner of the component is the OwnerActor, the body in the world the AvatarActor. Implement `IAbilitySystemInterface` on both.
The AttributeSet is a default subobject of the **owner**, or the component never finds it.

Replication mode: `Full` for single player, `Mixed` for player characters, `Minimal` for AI. Mixed needs the owner's Owner to be the
controller: true for a PlayerState, true for a pawn after possession.

## Init order: most GAS bugs

`InitAbilityActorInfo(Owner, Avatar)` has to run **on the server and on the owning client**, after both actors exist, and again for
each new body.

| Component on | Server | Owning client |
|---|---|---|
| PlayerState | `PossessedBy` | `OnRep_PlayerState` |
| Character | `PossessedBy` | `OnRep_Controller` |

Only the server grants abilities and applies the starting effects. The PlayerState lives on after death, so check
`FindAbilitySpecFromClass` or a respawn grants everything twice.

## Attributes

- `BaseValue` is changed for good by instant and periodic effects. `CurrentValue` is base plus running modifiers.
- Damage goes into a **meta attribute** (`IncomingDamage`, not replicated). `PostGameplayEffectExecute` takes it off Health, clamps and
  notices death. That runs only on the server and only for instant and periodic effects.
- `PreAttributeChange` clamps the current value only. Clamp in `PostGameplayEffectExecute` too, or the base goes below zero.
- Replicate with `DOREPLIFETIME_CONDITION_NOTIFY(..., COND_None, REPNOTIFY_Always)` and call `GAMEPLAYATTRIBUTE_REPNOTIFY` in the
  `OnRep_`. Without both, prediction is never corrected and the UI is wrong.
- UI listens to `GetGameplayAttributeValueChangeDelegate(...)`. No polling.

## Effects

Data only. `Instant` (damage, cost), `HasDuration` (cooldown, buff), `Infinite` (aura, equipment). A period makes instant hits out of the
last two. An instant effect can't grant tags.

Components, with the names the editor shows: Grant Tags to Target Actor, Tags This Effect Has, Grant Gameplay Abilities, Require Tags to
Apply/Continue This Effect, Block Abilities with Tags, Cancel Abilities with Tags, Remove Other Effects, Immunity to Other Effects,
Chance To Apply This Effect, Apply Additional Effects, Custom Can Apply This Effect.

Make them without the human:
1. **In C++**, when agents tune the game: it can be read, compared and merged. In a constructor use `CreateDefaultSubobject` and
   `GEComponents.Add`. `AddComponent<T>()` there stops the engine with "NewObject with empty name". Sample in the reference. [source]
2. As Blueprints: `BlueprintToolset.Create` with the parent `GameplayEffect`, `GetDefaultObject`, then `ObjectToolset.SetProperties` with
   JSON; ask `GetPropertySchema` first. Not tried by us. [source]
3. By hand: Duration Policy, Magnitude, Components > +.

Magnitudes: Scalable Float, Attribute Based, Custom Calculation (can be predicted), Set By Caller (`SetSetByCallerMagnitude(Tag, Value)`).
An **execution** reads and writes many attributes, runs only on the server and only for instant or periodic effects. Use it for damage.

## Abilities

```cpp
InstancingPolicy   = EGameplayAbilityInstancingPolicy::InstancedPerActor;      // the default is InstancedPerExecution
NetExecutionPolicy = EGameplayAbilityNetExecutionPolicy::LocalPredicted;       // AI: ServerOnly
```
- `CommitAbility` takes cost and cooldown. If it says no, `EndAbility(..., true, true)` and return.
- **End the ability on every path.** A forgotten end blocks it for ever. Bind all of the montage task's delegates: completed, blend out,
  interrupted, cancelled.
- The cooldown effect must grant a `Cooldown.*` tag, or there is no cooldown.
- Play montages with `UAbilityTask_PlayMontageAndWait`, or the others don't see them. Every task needs `ReadyForActivation()`.
- Gates: `ActivationBlockedTags` (`State.Dead`), `ActivationOwnedTags`, `CancelAbilitiesWithTag`, `BlockAbilitiesWithTag`.

Input: bind `ETriggerEvent::Started` and `Completed` to `AbilityLocalInputPressed(ID)` and `...Released(ID)`. `Triggered` fires each frame.
Full code in the setup reference.

## Tags and cues

- Native tags (`UE_DECLARE_GAMEPLAY_TAG_EXTERN`, `UE_DEFINE_GAMEPLAY_TAG_COMMENT`) instead of `RequestGameplayTag("...")`: a typo then fails at
  the compiler. Others go into `Config/DefaultGameplayTags.ini`, or use `GameplayTagsToolset` (`AddTag`, `RenameTag`,
  `FindReferencersByTag`).
- Cue tags start with `GameplayCue.`. One-shots: `UGameplayCueNotify_Burst`. Loops: `AGameplayCueNotify_Looping`.
- Cues may be lost on the way. Looks and sound only, never rules.
- Say where cues are, or the engine looks through all content. Cues elsewhere are not found:
  ```ini
  [/Script/GameplayAbilities.GameplayAbilitiesDeveloperSettings]
  +GameplayCueNotifyPaths="/Game/GAS/Cues"
  ```
- `GameplayCueToolset` lists cues, makes notify assets and finds tags without one (`FindCueTagsWithoutNotifies`).

## Prediction

- Predicted: activation, cost, cooldown, tags, cues, montages, and **effects on yourself and on others**
  (`PredictTargetGameplayEffects` is on by default). [source]
- Not predicted: executions, periodic ticks, removing an effect, spawning an actor.
- So damage through an execution comes from the server anyway. Guard it with authority and let a cue give the instant answer.
- Hits found on the client go over as target data (`UAbilityTask_WaitTargetData`) and are checked on the server.

## Look inside a running game

Console, `ue_console` [source]:
- `AbilitySystem.Ability.ListGranted`, `.Grant <Class>`, `.Activate <Tag or Class>`, `.Cancel <Name>`
- `AbilitySystem.Effect.ListActive`, `.Apply <Class> [Level]`, `.Remove <Name>`. With `-Server` first it runs on the server. Compare the two.
- `AbilitySystem.IgnoreCooldowns 1`, `AbilitySystem.IgnoreCosts 1`, `AbilitySystem.DebugAttribute Health`
- `AbilitySystem.WarnCooldownEffectWithoutTags 1`, `GameplayCue.PrintGameplayCueNotifyMap`
- `showdebug abilitysystem`, pages with `AbilitySystem.Debug.NextCategory`. The Gameplay Debugger (apostrophe) has a page too.

Toolset: `AbilitySystemInspectorToolset.GetAttributeValues`, `GetActiveEffects`, `GetGrantedAbilities`, `GetActiveTags`, each for an actor in
play. That answers as data, without a picture. Log: `log LogAbilitySystem VeryVerbose`.

## An ability doesn't activate

1. Granted? `AbilitySystem.Ability.ListGranted`, on the client and on the server.
2. Actor info set **on this machine**? Log it once on both.
3. Blocked or required tags? `AbilitySystem.DebugBlockedAbilityTags`
4. Cost or cooldown? Switch both off with the commands above.
5. Still running from last time, never ended?
6. Input ID the same in the grant and in the binding?

| You see | Cause |
|---|---|
| Works on the host, not on the client | Actor info only on the server |
| Attributes always 0 or at their start | Set on the pawn, component on the PlayerState |
| Client bars a second late | PlayerState still at 1 update a second |
| Cooldown does nothing | No tag on the cooldown effect |
| Works once | `EndAbility` missing on one path |
| Other players don't see the montage | `Montage_Play` and not the task |
| A loose tag is missing on clients | Not replicated by default |

## Check before you finish

- [ ] `ue_build` passes, no `LogAbilitySystem` errors at start.
- [ ] Two players, `PIE_Client`: attributes, granted abilities and effects are right on the client (see `unreal-multiplayer`).
- [ ] The ability ends after completing, after an interrupt and after death, and works again.
- [ ] Killed and respawned once: each ability is granted once.
