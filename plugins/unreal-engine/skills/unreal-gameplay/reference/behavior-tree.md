# Behaviour Trees: nodes in C++, the tree by tool

Read this before you write a task, service or decorator, or build a tree. Whether you need one at all: table "Choose a way" in `SKILL.md`. Signatures were checked in the 5.9 source, the C++ has not been compiled.

`Build.cs`: `"AIModule"`, `"GameplayTasks"`, `"NavigationSystem"`.

## 1. What makes a tree good
- Branches by importance from left to right: dead or stunned, fight, look for something, walk the round.
- The tree **decides**, C++ nodes **do**. A tree that computes is unreadable and can't be tested.
- It reacts through **observer aborts** on keys. Who has to wait for a `Wait` node to end looks asleep.

| Abort mode of a decorator | It does |
|---|---|
| `Self` | Leaves its own branch when the condition turns false |
| `LowerPriority` | Throws out what runs further right when the condition turns true |
| `Both` | Both. Right for "has a target" on the fight |

```
Selector
  [has TargetActor, Both]          Sequence: fight       service: distance and turn, every 0.2 s
     [InReach, Both]               AskTurn -> Strike -> Wait 0.4
                                   MoveTo TargetActor
  [has LastKnownLocation, LowerPriority]  Sequence: search
                                   MoveTo -> LookAround 3 s -> clear the key
                                   Sequence: round: FindPatrolPoint -> MoveTo -> Wait 2 (+-1)
```

## 2. Key names in one place
```cpp
namespace FoeKeys
{
	inline const FName TargetActor(TEXT("TargetActor"));               // Object, base class Actor
	inline const FName LastKnownLocation(TEXT("LastKnownLocation"));   // Vector
	inline const FName PatrolPoint(TEXT("PatrolPoint"));               // Vector
	inline const FName InReach(TEXT("InReach"));                       // Bool
}
```
A wrong name or a wrong type fails without a message: `SetValue` returns false and the `SetValueAs...` functions throw that away [source]. Check all names once in `OnPossess`.

```cpp
void AFoeController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);
	if (Tree && RunBehaviorTree(Tree))                                 // also makes the blackboard
		for (const FName& K : { FoeKeys::TargetActor, FoeKeys::LastKnownLocation, FoeKeys::PatrolPoint, FoeKeys::InReach })
			ensureMsgf(GetBlackboardComponent()->GetKeyID(K) != FBlackboard::InvalidKey, TEXT("no key %s"), *K.ToString());
}
```

## 3. A task that ends at once
```cpp
UCLASS()
class UBTTask_FindPatrolPoint : public UBTTask_BlackboardBase
{
	GENERATED_BODY()
public:
	UBTTask_FindPatrolPoint()
	{
		NodeName = TEXT("Find Patrol Point");
		BlackboardKey.AddVectorFilter(this, GET_MEMBER_NAME_CHECKED(UBTTask_FindPatrolPoint, BlackboardKey));   // only vectors in the list
	}
	virtual EBTNodeResult::Type ExecuteTask(UBehaviorTreeComponent& Owner, uint8* Memory) override
	{
		const APawn* Pawn = Owner.GetAIOwner() ? Owner.GetAIOwner()->GetPawn() : nullptr;
		UNavigationSystemV1* Nav = FNavigationSystem::GetCurrent<UNavigationSystemV1>(GetWorld());
		FNavLocation Spot;
		if (!Pawn || !Nav || !Nav->GetRandomReachablePointInRadius(Pawn->GetActorLocation(), Radius, Spot)) return EBTNodeResult::Failed;
		Owner.GetBlackboardComponent()->SetValueAsVector(GetSelectedBlackboardKey(), Spot.Location);
		return EBTNodeResult::Succeeded;
	}
protected:
	UPROPERTY(EditAnywhere, Category = "Patrol", meta = (ClampMin = "100")) float Radius = 1500.f;
};
```

## 4. A task that takes time
One node object serves **all** enemies that use the tree. What belongs to one enemy goes into node memory, never into a member. Keep plain data there; anything with a constructor needs `InitializeMemory` and `CleanupMemory`.
```cpp
struct FStrikeMemory { float Left = 0.f; };

UBTTask_Strike::UBTTask_Strike() { NodeName = TEXT("Strike"); INIT_TASK_NODE_NOTIFY_FLAGS(); }          // sees for itself that TickTask exists
uint16 UBTTask_Strike::GetInstanceMemorySize() const { return sizeof(FStrikeMemory); }

EBTNodeResult::Type UBTTask_Strike::ExecuteTask(UBehaviorTreeComponent& Owner, uint8* Memory)
{
	UAnimInstance* Anim = AnimOf(Owner);
	const float Length = Anim && Montage ? Anim->Montage_Play(Montage) : 0.f;
	if (Length <= 0.f) return EBTNodeResult::Failed;
	CastInstanceNodeMemory<FStrikeMemory>(Memory)->Left = Length;
	return EBTNodeResult::InProgress;
}
void UBTTask_Strike::TickTask(UBehaviorTreeComponent& Owner, uint8* Memory, float Dt)
{
	FStrikeMemory* M = CastInstanceNodeMemory<FStrikeMemory>(Memory);
	UAnimInstance* Anim = AnimOf(Owner);
	if ((M->Left -= Dt) <= 0.f || !Anim || !Anim->Montage_IsPlaying(Montage)) FinishLatentTask(Owner, EBTNodeResult::Succeeded);
}
EBTNodeResult::Type UBTTask_Strike::AbortTask(UBehaviorTreeComponent& Owner, uint8* Memory)
{
	if (UAnimInstance* Anim = AnimOf(Owner)) Anim->Montage_Stop(0.2f, Montage);
	return EBTNodeResult::Aborted;
}
```
- Every way through `InProgress` ends in `FinishLatentTask`. Forget one and he stands there for good.
- `AbortTask` cleans up: clip, movement, the turn to strike. If it answers `InProgress`, `FinishLatentAbort` has to follow.
- The turn system is in `enemies.md` 6. A task `AskTurn` that fails sends him to the next branch: circle, threaten. Give the turn back in the end, in the abort, **and** when he dies.

## 5. A service that keeps a key fresh
```cpp
UBTService_Reach::UBTService_Reach()
{
	NodeName = TEXT("Reach");
	Interval = 0.2f; RandomDeviation = 0.05f;                          // so that not all think in the same frame
	TargetKey.AddObjectFilter(this, GET_MEMBER_NAME_CHECKED(UBTService_Reach, TargetKey), AActor::StaticClass());
	ReachKey.AddBoolFilter(this, GET_MEMBER_NAME_CHECKED(UBTService_Reach, ReachKey));
}
void UBTService_Reach::InitializeFromAsset(UBehaviorTree& Asset)
{
	Super::InitializeFromAsset(Asset);
	if (const UBlackboardData* Data = GetBlackboardAsset())            // your own selectors are not resolved for you
	{
		TargetKey.ResolveSelectedKey(*Data);
		ReachKey.ResolveSelectedKey(*Data);
	}
}
void UBTService_Reach::TickNode(UBehaviorTreeComponent& Owner, uint8* Memory, float Dt)
{
	Super::TickNode(Owner, Memory, Dt);
	UBlackboardComponent* BB = Owner.GetBlackboardComponent();
	const AActor* T = Cast<AActor>(BB->GetValueAsObject(TargetKey.SelectedKeyName));
	const APawn* P = Owner.GetAIOwner()->GetPawn();
	const bool bWas = BB->GetValueAsBool(ReachKey.SelectedKeyName);
	const float Limit = bWas ? Leave : Enter;                          // 220 and 150 cm: two limits, or he changes his mind every step
	BB->SetValueAsBool(ReachKey.SelectedKeyName, T && P && FVector::Dist2D(T->GetActorLocation(), P->GetActorLocation()) <= Limit);
}
```

## 6. Decorators
Use the ready one on a key that a service or a sense writes. Own ones override `CalculateRawConditionValue(UBehaviorTreeComponent&, uint8*) const`. That is asked when the branch is entered and **not again** by itself. To react, tick the decorator and call `ConditionalFlowAbort(Owner, EBTDecoratorAbortRequest::ConditionResultChanged)`.

## 7. Building the tree without a person
The engine's `AIModuleToolset` (experimental, through the editor's own MCP server, see `unreal-pipeline`) makes the whole asset. Not tried here. [source]

1. `CreateBlackboardData` in a folder, then `AddBlackboardKey` for each key with its type class, for example `/Script/AIModule.BlackboardKeyType_Vector`. For an object key also `BlackboardEditingSubsystem.SetObjectKeyBaseClass`.
2. `CreateBehaviorTree`, `SetBlackboard`.
3. `AddRootComposite` (`/Script/AIModule.BTComposite_Selector`), then `AddComposite` and `AddTask` with the **graph node** they should hang under, and an index from left to right.
4. `AddDecorator`, `AddService` on a graph node.
5. Settings live on what `GetNodeInstance` returns. Keys: `SetNodeBlackboardKey(Node, "BlackboardKey", "TargetActor")`, never the fields of the selector: the number behind the name would stay old. Rest: `ObjectToolset.SetProperties` with `FlowAbortMode`, `Interval`, `WaitTime`.
6. On the blackboard decorator set the **key first**, then `BasicOperation` (`Set` or `NotSet`), because the test that really runs is worked out when the operation changes and needs the key's type.
7. Read it back with `GetChildGraphNodes` and `GetDecoratorGraphNodes`, save, and look at the log of one enemy.

Blackboards also work from plain Python through `ue_python`:
```python
import unreal
tools = unreal.AssetToolsHelpers.get_asset_tools()
with unreal.ScopedEditorTransaction("Foe blackboard"):
    bb = tools.create_asset("BB_Foe", "/Game/AI", unreal.BlackboardData, unreal.BlackboardDataFactory())
    bt = tools.create_asset("BT_Foe", "/Game/AI", unreal.BehaviorTree, unreal.BehaviorTreeFactory())
    keys = unreal.BlackboardEditingSubsystem
    keys.add_key(bb, "TargetActor", unreal.BlackboardKeyType_Object)
    keys.set_object_key_base_class(bb, "TargetActor", unreal.Actor.static_class())   # the key type's own field is not open to scripts
    keys.add_key(bb, "LastKnownLocation", unreal.BlackboardKeyType_Vector)
    keys.add_key(bb, "PatrolPoint", unreal.BlackboardKeyType_Vector)
    keys.add_key(bb, "InReach", unreal.BlackboardKeyType_Bool)
unreal.EditorAssetLibrary.save_loaded_asset(bb)
unreal.EditorAssetLibrary.save_loaded_asset(bt)
[str(k.get_editor_property("name")) for k in keys.get_keys(bb)]
```
The nodes of the tree have no Python functions of their own: use the toolset.

**By hand**, if the toolset fails: open the blackboard, New Key for each; open the tree, Details, Blackboard Asset; drag from the root, add the nodes of the plan above, right click for decorators and services.
