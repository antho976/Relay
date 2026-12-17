# AI setup: controller, senses, teams, paths, spots

Read this before you add an enemy, a companion or any character that walks by itself. What the enemy should do is in `enemies.md`. If something stands still or sees nothing, start with `ai-debugging.md`.

Names and signatures were checked in the 5.9 source. The C++ has not been compiled.

## 0. A guard who walks, without C++ [tested]
Blackboard, tree, controller, character, navmesh. For a first look at a place or a fight; the code below for anything that has to think.
```json
{"calls":[
 {"tool":"BehaviorTreeToolset.CreateBlackboardData","args":{"folderPath":"/Game/T","assetName":"BB_Guard"},"as":"bb"},
 {"tool":"BehaviorTreeToolset.AddBlackboardKey","args":{"blackboard":"$bb","keyName":"Goal","keyType":"/Script/AIModule.BlackboardKeyType_Vector"}},
 {"tool":"BehaviorTreeToolset.CreateBehaviorTree","args":{"folderPath":"/Game/T","assetName":"BT_Guard"},"as":"bt"},
 {"tool":"BehaviorTreeToolset.SetBlackboard","args":{"behaviorTree":"$bt","blackboard":"$bb"}},
 {"tool":"BehaviorTreeToolset.AddRootComposite","args":{"behaviorTree":"$bt","compositeClass":"/Script/AIModule.BTComposite_Sequence"},"as":"seq"},
 {"tool":"BehaviorTreeToolset.AddTask","args":{"parent":"$seq","taskClass":"/Script/AIModule.BTTask_MoveTo"},"as":"move"},
 {"tool":"BehaviorTreeToolset.GetNodeInstance","args":{"node":"$move"},"as":"node"},
 {"tool":"BehaviorTreeToolset.SetNodeBlackboardKey","args":{"node":"$node","selectorPropertyName":"BlackboardKey","keyName":"Goal"}},
 {"tool":"BlueprintToolset.Create","args":{"folderPath":"/Game/T","assetName":"BP_GuardAI","assetType":"/Script/AIModule.AIController"},"as":"ai"},
 {"tool":"BlueprintDslToolset.Write","args":{"assetPath":"/Game/T/BP_GuardAI","dsl":"(event `self.ReceivePossess` (params (PossessedPawn)) (`self.RunBehaviorTree` \"/Game/T/BT_Guard.BT_Guard\") (`BlackboardComponent.SetValueAsVector` :`self` (`AIBlueprintHelperLibrary.GetBlackboard` PossessedPawn) :`KeyName` \"Goal\" :`VectorValue` (600 -600 100)))"}},
 {"tool":"BlueprintToolset.CompileBlueprint","args":{"blueprint":"$ai"}},
 {"tool":"BlueprintToolset.Create","args":{"folderPath":"/Game/T","assetName":"BP_Guard","assetType":"/Script/Engine.Character"},"as":"guard"},
 {"tool":"BlueprintToolset.GetDefaultObject","args":{"blueprint":"$guard"},"as":"cdo"},
 {"tool":"ObjectToolset.SetProperties","args":{"instance":"$cdo","values":"{\"AIControllerClass\":\"/Game/T/BP_GuardAI.BP_GuardAI_C\",\"AutoPossessAI\":\"PlacedInWorldOrSpawned\"}"}},
 {"tool":"BlueprintToolset.CompileBlueprint","args":{"blueprint":"$guard"}},
 {"tool":"LevelToolset.AddToSceneFromAsset","args":{"assetPath":"/Game/T/BP_Guard","name":"Guard","xform":{"translation":[600,600,220]}}},
 {"tool":"LevelToolset.AddToSceneFromClass","args":{"actorType":"/Script/NavigationSystem.NavMeshBoundsVolume","name":"Nav","xform":{"translation":[0,0,300],"scale3D":[30,30,10]}}}]}
```
Then `ue_python console` `RebuildNavigation` (a volume placed by a script keeps the size of a small cube until then, and nobody finds a path), and proof:
```json
{"seconds":6,"track":{"y":"actor('Guard').get_actor_location().y"},"expect":[{"that":"abs(y + 600) < 80","by":6}]}
```
Before you play, ask whether there is a way at all: `NavMeshToolset.FindPath`.

## 1. First look
1. `ue_project_info`: which modules and plugins are on. C++ needs `"AIModule"`, `"GameplayTasks"`, `"NavigationSystem"`.
2. `ue_assets find` for `BehaviorTree`, `BlackboardData`, `StateTree`, `EnvQuery`. Extend what is there, don't start a second way.
3. `ue_level_actors` with `class_filter` `NavMeshBoundsVolume`, then `RecastNavMesh`. No volume, no paths.

**The shortest way to a working enemy** [judgement]: a character class with `AIControllerClass` set, a controller with states in plain C++, sight and noise of your own, `MoveToActor`. Everything below is for when that is not enough.

## 2. The pawn
```cpp
AFoe::AFoe()
{
	AIControllerClass = AFoeController::StaticClass();
	AutoPossessAI = EAutoPossessAI::PlacedInWorldOrSpawned;      // the default, PlacedInWorld, leaves spawned ones without a brain [source]
	bUseControllerRotationYaw = false;
	GetCharacterMovement()->bOrientRotationToMovement = true;    // walks where he looks
}
```
To face the player while moving sideways: `bOrientRotationToMovement = false`, `bUseControllerDesiredRotation = true`, and `SetFocus(Player)` on the controller. Undo all three when the fight ends, or he walks his round like a crab.

## 3. The controller, with Epic's senses
```cpp
AFoeController::AFoeController(const FObjectInitializer& Init)
	: Super(Init.SetDefaultSubobjectClass<UCrowdFollowingComponent>(TEXT("PathFollowingComponent")))   // walks round others; leave out for one enemy
{
	bAttachToPawn = true;                                        // queries ask the controller for its place [source: Epic's combat template]
	SetPerceptionComponent(*CreateDefaultSubobject<UAIPerceptionComponent>(TEXT("Senses")));

	Sight = CreateDefaultSubobject<UAISenseConfig_Sight>(TEXT("Sight"));
	Sight->SightRadius = 1800.f;
	Sight->LoseSightRadius = 2200.f;                             // has to be larger, or he flickers at the edge
	Sight->PeripheralVisionAngleDegrees = 60.f;                  // half the angle: this is 120 degrees in all
	Sight->DetectionByAffiliation.bDetectEnemies = true;
	Sight->SetMaxAge(6.f);                                       // 0 means never forgotten
	GetPerceptionComponent()->ConfigureSense(*Sight);

	Hearing = CreateDefaultSubobject<UAISenseConfig_Hearing>(TEXT("Hearing"));
	Hearing->HearingRange = 1500.f;
	Hearing->DetectionByAffiliation.bDetectEnemies = true;
	Hearing->DetectionByAffiliation.bDetectNeutrals = true;
	GetPerceptionComponent()->ConfigureSense(*Hearing);

	GetPerceptionComponent()->SetDominantSense(Sight->GetSenseImplementation());
	GetPerceptionComponent()->OnTargetPerceptionUpdated.AddDynamic(this, &AFoeController::OnSensed);
	SetGenericTeamId(FGenericTeamId(1));
}

void AFoeController::OnSensed(AActor* Who, FAIStimulus Stimulus)   // a UFUNCTION
{
	const bool bNow = Stimulus.WasSuccessfullySensed();            // false: just lost
	if (Stimulus.Type == UAISense::GetSenseID<UAISense_Sight>())   bNow ? StartSeeing(Who) : Lost(Who, Stimulus.StimulusLocation);
	else if (bNow && Stimulus.Type == UAISense::GetSenseID<UAISense_Hearing>()) GoAndLook(Stimulus.StimulusLocation);
}
```
Headers: `AIController.h`, `Perception/AIPerceptionComponent.h`, `Perception/AISenseConfig_Sight.h`, `.../AISenseConfig_Hearing.h`, `.../AISense_Sight.h`, `.../AISense_Hearing.h`, `Navigation/CrowdFollowingComponent.h`.

What to know [source]:
- The event comes **once** when he is seen and once when lost. A meter that fills while he sees needs its own tick that asks `GetCurrentlyPerceivedActors`.
- The shipped defaults are useless in rooms: sight 3000, lost at 3500, 90 degrees to each side, hearing 768 (`BaseGame.ini`).
- Pawns are seen without doing anything (`bAutoRegisterAllPawnsAsSources`, on for sight). Other things need a `UAIPerceptionStimuliSourceComponent`.
- Sight starts at `GetActorEyesViewPoint` and is traced on the channel `Visibility` (`DefaultSightCollisionChannel`). Glass, bushes and invisible boxes that block it, block him. Let the target decide itself with `IAISightTargetInterface`.
- All sight together gets **6 traces and 5 ms a tick** (`MaxTracesPerTick`, `MaxTimeSlicePerTick`). Many enemies or many targets: the answer comes frames later. Set it under `[/Script/AIModule.AISense_Sight]` in `DefaultGame.ini`.
- `PointOfViewBackwardOffset` with `NearClippingRadius` moves the cone back, so that he notices somebody right beside him.

Hearing needs reports:
```cpp
UAISense_Hearing::ReportNoiseEvent(GetWorld(), Where, /*Loudness*/ 1.f, /*Instigator*/ this, /*MaxRange*/ 0.f, TEXT("Step"));
```
Reach is the listener's range times the loudness, then cut at `MaxRange` times the loudness. It goes through walls. For walls and doors use the code in `enemies.md` 4. Damage: `UAISense_Damage::ReportDamageEvent`.

## 4. Who is an enemy
`bDetectEnemies` asks for teams. The standard rule: other number, enemy; same number, friend; **no interface at all, neutral**, and so invisible to him. This is the most common reason why he ignores the player.
```cpp
class AHero : public ACharacter, public IGenericTeamAgentInterface      // GenericTeamAgentInterface.h
{
	virtual FGenericTeamId GetGenericTeamId() const override { return FGenericTeamId(0); }
};
```
- It has to be on the actor that is seen, not on his controller.
- Three sides or tame animals: `FGenericTeamId::SetAttitudeSolver`, or override `GetTeamAttitudeTowards` on the controller.
- Team changed while playing: `GetPerceptionComponent()->RequestStimuliListenerUpdate()`.

## 5. Moving
- `MoveToActor` follows a moving goal by itself. Don't call it every frame. It returns `AlreadyAtGoal`, `RequestSuccessful` or `Failed`: look at it.
- End of the way: override `OnMoveCompleted(FAIRequestID, const FPathFollowingResult&)`.
- Defaults that surprise [source]: partial paths are accepted (`bAcceptPartialPaths`), so "success" can mean he stopped behind a wall; arriving counts from the edge of both capsules; `AcceptanceRadius` is 5 cm.
- Put a goal on the mesh first: `ProjectPointToNavigation`. Somewhere to wander: `GetRandomReachablePointInRadius`.

### Walking round each other
| | Good | Bad |
|---|---|---|
| Detour crowd (`UCrowdFollowingComponent`, as above, or `ADetourCrowdAIController`) | Knows the navmesh, best in groups. `SetCrowdSeparation`, `SetCrowdAvoidanceQuality` | 50 at most by default (`UCrowdManager::MaxAgents`) |
| RVO (`bUseRVOAvoidance` on the movement component) | One switch | Knows no walls: pushes others off the mesh |

Never both on one character.

## 6. The navmesh
Where the volumes go and how the map is built is in `unreal-world` and `unreal-pipeline`. Here is what matters to enemies:

| Wish | Do |
|---|---|
| See it | `show Navigation` by `ue_python console` in the game, `P` in the editor. Or ask: `NavMeshToolset` (`enemies.md` 9) |
| Rebuild it | `RebuildNavigation` by `ue_python console` in the editor |
| Doors, barricades that close a way | `UNavModifierComponent` or a shape with `bDynamicObstacle`, and runtime generation `DynamicModifiersOnly`. The default is `Static` [source] |
| Walls that fall | `Dynamic`. Costs time in the game: measure it |
| Water, light, places to avoid | Own `UNavArea` with a `DefaultCost`, or a `UNavigationQueryFilter` for each kind of enemy, given to `MoveTo` |
| Never go here | `NavArea_Null`. `NavArea_Obstacle` is only very dear (cost 1,000,000) |
| Big and small enemies | One entry each under Supported Agents: one mesh each, each costs memory |
| A huge world | `bGenerateNavigationOnlyAroundNavigationInvokers` and a `UNavigationInvokerComponent` on each one who walks. Or `bIsWorldPartitioned` on the mesh |
| Jump down, climb over | Links, `enemies.md` 9 |

```ini
; DefaultEngine.ini
[/Script/NavigationSystem.RecastNavMesh]
RuntimeGeneration=DynamicModifiersOnly
```
A mesh already saved in the map keeps its own value: change that actor too (`ObjectToolset.SetProperties`).

- A closed door that cuts the mesh makes the room behind it unreachable. Better: doors don't affect navigation, and he opens them when he stands before one. [tested]
- Agent radius at least the capsule's. Smaller, and he gets stuck in gaps his path goes through.
- Multiplayer: AI and navmesh live on the server only. Guard with `HasAuthority()`.

## 7. Choosing a spot: EQS
A query makes points, then filters and scores them. For "stand behind him", "nearest cover", "a place he can't see".
- Make it with `EnvironmentQueryToolset`: `CreateEnvironmentQuery`, `AddOption` with a generator, `AddTest`, then settings on what `GetGenerator` and `GetTestInstance` return, through `ObjectToolset.SetProperties`. By hand: Add > Artificial Intelligence > Environment Query.
- Generators: `SimpleGrid`, `PathingGrid`, `Donut`, `OnCircle`, `Cone`, `ActorsOfClass`, `CurrentLocation`, `PerceivedActors`. Tests: `Distance`, `Dot`, `Trace`, `Pathfinding`, `Overlap`, `GameplayTags`, `Project`, `Random`.
- Cost is points times tests. Cheap tests first (distance, angle), traces and paths last. Ask once in a while, never every frame. All queries share 10 ms a frame (`MaxAllowedTestingTime`) [source].
```cpp
FEnvQueryRequest Ask(FindSpot, GetPawn());                       // the pawn, not the controller: a controller has no useful place
Ask.Execute(EEnvQueryRunMode::SingleResult, FQueryFinishedSignature::CreateUObject(this, &AFoeController::OnSpot));

void AFoeController::OnSpot(TSharedPtr<FEnvQueryResult> R)
{
	if (R.IsValid() && R->IsSuccessful()) MoveToLocation(R->GetItemAsLocation(0), 50.f);
}
```
"Seen from the player" needs a context: subclass `UEnvQueryContext`, override `ProvideContext(FEnvQueryInstance&, FEnvQueryContextData&) const`, and call `UEnvQueryItemType_Actor::SetContextHelper(ContextData, Player)`.

To look at one: place an `AEQSTestingPawn` and take a picture. The scores are drawn in the editor.

## 8. Places that are used: Smart Objects
For sitting, leaning, working at a machine, hiding. The plugin `SmartObjects` is off by default. A definition asset has slots, a `USmartObjectComponent` puts it in the world, and the AI goes through `USmartObjectSubsystem` [source]:

`FindSmartObject` or `FindSmartObjects`, `MarkSlotAsClaimed` (takes a priority), walk to `GetSlotTransform`, `MarkSlotAsOccupied` (gives the behaviour), `MarkSlotAsFree`.

- Always free it: when he dies, is hit, loses the way. Or the chair is taken for ever.
- Ready-made steps: `UBTTask_FindAndUseGameplayBehaviorSmartObject` (plugin `GameplayBehaviorSmartObjects`, experimental) and the StateTree tasks in `GameplayInteractions` (experimental).
- For fewer than ten places in one map, an actor with a transform, an owner pointer and a clip is less work. [judgement]

## 9. Crowds: Mass
`MassGameplay`, `MassAI` and `MassCrowd` are experimental and off. [source] Worth it from several hundred simple walkers on. Never for enemies one fights.

## 10. What it costs
Path and tree are seldom the problem. The movement component and the animation of each enemy are. In this order:
1. `bEnableUpdateRateOptimizations` on the mesh; a slower tick for those far away (`SignificanceManager`).
2. Enemies in rooms the player can't reach yet: not spawned.
3. Services and checks every 0.2 to 0.5 s, with a spread, so that not all think in one frame.
4. Look at the real cost with `ue_profile` and `unreal-performance`. Don't guess.
