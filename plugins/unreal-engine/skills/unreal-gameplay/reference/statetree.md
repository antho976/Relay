# StateTree: states, transitions, data, all from code

Read this before you build or change a StateTree or write a task for one. Checked in the 5.9 source; neither the C++ nor the Python has been run.

A StateTree is a state machine whose states lie in a tree. Choosing walks from the root to the first child whose enter conditions hold. Active states run tasks. **Transitions** change the state. Data flows through bindings, not through named keys, and a wrong type is an error when compiling instead of silence in the game.

**Take it when** he has clear modes (round, alarm, fight, flight, the stages of a boss), when many enemies share parts, or with Smart Objects and Mass, which use it anyway. **Take a Behaviour Tree when** "always do the most important thing that is possible now" describes him, or a project already has trees. **Take plain C++** for up to about five enemies. [judgement]

Plugins: `StateTree`, switched on by `GameplayStateTree`, which is on by default [source]. `Build.cs`: `"StateTreeModule"`, `"GameplayStateTreeModule"`, `"GameplayTags"`, `"AIModule"`.

## 1. Starting it, or it never starts
```cpp
AFoeController::AFoeController()
{
	Brain = CreateDefaultSubobject<UStateTreeAIComponent>(TEXT("Brain"));      // Components/StateTreeAIComponent.h
	Brain->SetStartLogicAutomatically(false);                                  // at BeginPlay a spawned one has no pawn yet, and it fails for good
	bAttachToPawn = true;                                                      // or queries start from the wrong place
}
void AFoeController::OnPossess(APawn* InPawn)
{
	Super::OnPossess(InPawn);
	Brain->SetStateTree(Tree);                                                 // only while it is not running
	Brain->StartLogic();
}
```
Epic's templates do the same [source]. On death: `Brain->StopLogic(TEXT("dead"))`.

## 2. The words
| Word | Means |
|---|---|
| Schema | What the tree is for. `UStateTreeAIComponentSchema` gives it the pawn **and** the controller; `UStateTreeComponentSchema` only an actor |
| Context | What the schema hands in. A property in the category `Context` is bound by its type |
| Parameters | Values from outside, set for each enemy |
| Global tasks | Run as long as the tree. The place for "who is the target, how far". Evaluators do the same in an older form |
| State | `State`, `Group` (no tasks), `Linked` (another part of the tree), `LinkedAsset` (another tree), `Subtree` |
| Choice in a state | In order (standard), at random, by highest utility, at random weighted by utility, or follow transitions |
| Tasks done | Standard `Any`: the **first** task that ends, ends the state. Set `TasksCompletion` to `All` for "walk there and then wait" in one state |
| Transition | When (`OnStateCompleted`, `OnStateSucceeded`, `OnStateFailed`, `OnEvent`, `OnTick`, `OnDelegate`), conditions, where to, priority, delay |

**The difference that surprises**: nothing is reconsidered by itself. A tree on its round does not notice a target until a transition fires. Send an event from the sense, with a transition `OnEvent` at the root. `OnTick` with a condition works too and costs every frame.

## 3. A task in C++
The struct is shared and `const`. What belongs to one enemy is in the instance data.
```cpp
USTRUCT()
struct FStrikeTaskData
{
	GENERATED_BODY()
	UPROPERTY(EditAnywhere, Category = "Context")   TObjectPtr<AAIController> Controller = nullptr;   // bound by type
	UPROPERTY(EditAnywhere, Category = "Input")     TObjectPtr<AActor> Target = nullptr;              // has to be bound
	UPROPERTY(EditAnywhere, Category = "Parameter") float Tell = 0.65f;                               // a value or a binding
	UPROPERTY(EditAnywhere, Category = "Output")    bool bHit = false;                                // others can read it
	UPROPERTY() float Left = 0.f;
};

USTRUCT(meta = (DisplayName = "Strike"))
struct FStrikeTask : public FStateTreeTaskCommonBase
{
	GENERATED_BODY()
	using FInstanceDataType = FStrikeTaskData;
	virtual const UStruct* GetInstanceDataType() const override { return FInstanceDataType::StaticStruct(); }

	virtual EStateTreeRunStatus EnterState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override
	{
		FInstanceDataType& D = Context.GetInstanceData(*this);
		AFoe* Foe = D.Controller ? Cast<AFoe>(D.Controller->GetPawn()) : nullptr;
		if (!Foe || !D.Target || !Foe->AskTurn()) return EStateTreeRunStatus::Failed;
		D.Left = Foe->StartStrike(D.Target, D.Tell);
		return EStateTreeRunStatus::Running;
	}
	virtual EStateTreeRunStatus Tick(FStateTreeExecutionContext& Context, const float Dt) const override
	{
		FInstanceDataType& D = Context.GetInstanceData(*this);
		return (D.Left -= Dt) > 0.f ? EStateTreeRunStatus::Running : EStateTreeRunStatus::Succeeded;
	}
	virtual void ExitState(FStateTreeExecutionContext& Context, const FStateTreeTransitionResult& Transition) const override
	{
		const AAIController* C = Context.GetInstanceData(*this).Controller;
		if (AFoe* Foe = C ? Cast<AFoe>(C->GetPawn()) : nullptr) Foe->EndStrike();                      // also when broken off
	}
};
```
Headers: `StateTreeTaskBase.h`, `StateTreeExecutionContext.h`.
- Walking needs no task of yours: `FStateTreeMoveToTask` (with `bTrackMovingGoal`, `AcceptableRadius`, `bAllowPartialPath`) and `FStateTreeRunEnvQueryTask` are in `GameplayStateTreeModule`.
- No `Tick` needed? Set `bShouldCallTick = false` in the constructor.
- Finishing later from a callback: take a weak context. `Context.FinishTask(*this, EStateTreeFinishTaskType::Succeeded)` is for now.
- In a Blueprint: parent `StateTreeTaskBlueprintBase`, the same category names, `Finish Task` at the end.

A **condition** derives from `FStateTreeConditionCommonBase` and has `virtual bool TestCondition(FStateTreeExecutionContext& Context) const override`. It must not change anything: it is asked many times. Distance, enum, tag, "object is valid" and random already exist (`FStateTreeCompareDistanceCondition` and others).

More to copy: Epic's `Variant_Combat/AI/CombatStateTreeUtility.h` in the third person template has `FaceActor`, `GetPlayerInfo`, `SetCharacterSpeed`, `IsInDanger`, combos and charged attacks.

## 4. Events
```cpp
Brain->SendStateTreeEvent(TAG_AI_Event_Seen, FConstStructView::Make(SeenData));       // the second part is optional
Context.SendEvent(TAG_AI_Event_Seen);                                                  // from inside a task
```
Tags in `Config/DefaultGameplayTags.ini` or with the `GameplayTagsToolset`. Events sent before `StartLogic` are lost, with a warning in the log.

## 5. A tree for an enemy
```
Root (children in order)
  Dead                      enter: is dead
  Stunned                   on completed -> Fight
  Fight      (Group)        enter: target valid          on event Lost -> Search
     Strike                 enter: in reach               on completed -> Fight
     Close in               MoveTo target                 on completed -> Fight
  Search                    MoveTo last place, look 3 s   on completed -> Round
  Round                     find point, MoveTo, wait 2 s  on completed -> Round
Root transitions:  event Seen -> Fight (high)   event Hurt -> Stunned (critical)   event Noise -> Search
Global task:       Target info (from the senses): TargetActor, Distance, LastPlace
```

## 6. Building it without a person
Everything works from Python in 5.9, also what the `StateTreeToolset` leaves out: the asset with its schema, transitions and bindings. Put it through `ue_python`. Run here: the asset, states, engine tasks, transitions, compiling and saving [tested]. Bindings, events and your own tasks are read in the source [source].

```python
import unreal
tools = unreal.AssetToolsHelpers.get_asset_tools()
factory = unreal.StateTreeFactory()
factory.set_editor_property("state_tree_schema_class",
    unreal.load_class(None, "/Script/GameplayStateTreeModule.StateTreeAIComponentSchema"))
tree = tools.create_asset("ST_Foe", "/Game/AI", unreal.StateTree, factory)

sub  = unreal.get_editor_subsystem(unreal.StateTreeEditingSubsystem)
data = sub.get_editor_data(tree)
root = data.sub_trees[0]
T, G = unreal.StateTreeTransitionTrigger, unreal.StateTreeTransitionType

def struct(path): return unreal.load_object(None, path)
def tag(name):
    t = unreal.GameplayTag(); t.import_text('(TagName="%s")' % name); return t

fight  = root.add_child_state("Fight",  unreal.StateTreeStateType.STATE)
search = root.add_child_state("Search", unreal.StateTreeStateType.STATE)
walk   = search.add_task(struct("/Script/GameplayStateTreeModule.StateTreeMoveToTask"))
strike = fight.add_task(struct("/Script/MyGame.StrikeTask"))                # the C++ name without F
info   = data.add_global_task(struct("/Script/MyGame.TargetInfoTask"))

root.add_transition(T.ON_EVENT, G.GOTO_STATE, fight, tag("AI.Event.Seen"))
fight.add_transition(T.ON_EVENT, G.GOTO_STATE, search, tag("AI.Event.Lost"))
fight.add_transition(T.ON_STATE_COMPLETED, G.GOTO_STATE, fight, unreal.GameplayTag())

# Binding: the strike's Target takes what the global task puts out
target = data.resolve_binding_path(strike, "Target")
for option in data.get_binding_options(target, True, None):
    if option.get_editor_property("path") == "TargetActor":
        data.set_binding(target, option.get_editor_property("binding_path"), None)
        break

sub.mark_as_modified(tree)
result = sub.compile_with_result(tree)
unreal.EditorAssetLibrary.save_loaded_asset(tree)
str(result)
```
- Find out first what can be bound: `data.get_bindable_properties(node_id)`, then `get_binding_options`. `add_task` returns the id you need.
- Values: `sub.get_node_instance_data(tree, id)`, change, `sub.set_node_instance_data(tree, id, value)`. Both work on an `InstancedStruct`.
- Transitions afterwards: `set_transition_delay`, `set_transition_priority`, `add_transition_condition`, all on the state, and `state.transitions` to read them.
- Something is broken after a class was renamed: `sub.repair_editor_data(tree)` says what it changed.
- **Compile after every change, and read the messages.** An uncompiled tree does not run. `sub.needs_recompile(tree)` tells.
- The `StateTreeToolset` does the states, tasks and conditions as single calls (`add_child_state`, `add_task`, `add_enter_condition`, `compile`). It reads transitions but can't add them: use the Python above.
- By hand: Add > Artificial Intelligence > State Tree, choose the schema, add states, bind with the small arrow at each `Input`.

## 7. Mistakes
| You see | It is |
|---|---|
| "Could not find context actor" | Started before he had a pawn, or the component sits on the pawn while the schema wants a controller |
| All enemies do the same at once | A value was kept in the task itself instead of the instance data |
| It jumps between states every frame | All tasks of a state end at once and "on completed" leads back. Add a short wait, or a delay on the transition |
| The waiting is cut off | `Any`: the other task ended first |
| He sees the player and walks on | No transition on the event |
| Compile error after a new schema | Bindings to the old context. Walk through all |
| Nothing in the log | `ue_python console`: `log LogStateTree Verbose`. Path of states: `statetree.startdebuggertraces` |
