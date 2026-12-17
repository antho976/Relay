# The enemy does not do what he should

Find out which link is broken before you change anything. The order is always: has he a brain, has he ground, does he know, did he decide, did he move.

## 1. From the sign to the cause

| He... | Look at, in this order |
|---|---|
| **stands still from the start** | No controller: `AutoPossessAI` left at `PlacedInWorld` and he was spawned, or `AIControllerClass` empty. Then: no mesh under him. Then: the tree never started (below). Then: the goal is not on the mesh, project it |
| **stands still after a while** | A step that never ends: `FinishLatentTask` missing. A link whose `ResumePathFollowing` never came. A stun that nobody ends. Two parts of the code that each call `StopMovement` |
| **walks on the spot, into walls** | Agent radius smaller than the capsule. Or the mesh is older than the walls: rebuild |
| **stops before the goal and says "arrived"** | A partial path. Test with `FindPath`, or turn `bAllowPartialPath` off in the request |
| **never sees the player** | The player has no team interface and only enemies are searched for. Senses sit on the pawn while the code asks the controller's. `LoseSightRadius` below `SightRadius`. A box blocks `Visibility` |
| **sees through walls** | The wall does not block `Visibility`. Common with imported meshes that have no collision |
| **sees, then looks stupid** | No pause and no sound between seeing and running (`enemies.md` 2) |
| **hears everything** | `UAISense_Hearing` knows no walls (`enemies.md` 4) |
| **changes his mind every second** | Two conditions with the same limit. Give them two limits: attack below 150 cm, stop attacking above 220 |
| **does not react to a new target** | Behaviour Tree: the decorator's abort mode is `None`, or it watches another key. StateTree: no transition on an event |
| **attacks from far away, or never** | Distance measured between centres. Capsules of 35 to 45 cm mean two who touch are 80 cm apart |
| **slides or turns in jumps** | Root motion against the movement component: `unreal-animation` |
| **is fine alone, stuck in a group** | RVO and Detour at once, or neither. More than 50 in the crowd |
| **works in the editor, not in the package** | Navmesh not saved in the map, or the tree is loaded by name and was not cooked |
| **works for the host, not for a guest** | Controllers exist on the server only. Anything the guest should see has to be replicated |

**StateTree that never starts.** `UStateTreeAIComponent` starts at its own `BeginPlay`. For a spawned enemy that is **before** he has his pawn, the log says "Could not find context actor", and nothing tries again. [source] Epic's templates switch it off and start it in `OnPossess`: code in `statetree.md`.

**Behaviour Tree that never starts.** `RunBehaviorTree` belongs into `OnPossess`, and the tree needs its blackboard.

**Key that does nothing.** A misspelt name in `SetValueAs...` fails without a word. Check once: `ensure(BB->GetKeyID(Name) != FBlackboard::InvalidKey)`.

## 2. Ask the running game
Without a screen first, with pictures second.

```cpp
// One line a second for each enemy near the player. Turn on with a console variable.
UE_LOG(LogFoe, Display, TEXT("FOE %s state=%s see=%.2f target=%s dist=%.0f move=%s path=%d vel=%.0f tok=%d"),
	*GetName(), *StateName(), Notice, *GetNameSafe(Target), Dist,
	*UEnum::GetValueAsString(GetMoveStatus()), GetPathFollowingComponent()->HasValidPath(), GetPawn()->GetVelocity().Size(), bHasTurn);
```
`state=hunting` with `vel=0` and `path=0` names the fault by itself. Read it with `ue_log` and a filter.

| Tool | How | Shows |
|---|---|---|
| Log | `ue_python console`: `log LogPathFollowing Verbose`, then `ue_log`. Also `LogNavigation`, `LogAINavigation`, `LogBehaviorTree`, `LogBlackboard`, `LogStateTree`, `LogEQS`, `LogAIPerception`, `LogNavLink`, `LogSmartObject` | Why a path failed, which branch was taken |
| Gameplay Debugger | `ue_python console`: `gdt.Toggle`, `gdt.SelectNextRow`, `gdt.EnableCategoryName Perception 1`, then `ue_screenshot` | Categories `AI`, `BehaviorTree`, `EQS`, `Navmesh`, `Perception`, `PerceptionSystem`, `SmartObject`. No keyboard needed. A person presses the apostrophe key, `'` |
| Visual Logger | `ue_python console`: `VisLog record`, play, `VisLog stop`. In the game without editor it writes a file. Write into it with `UE_VLOG(this, LogFoe, Log, TEXT("..."))`, `UE_VLOG_LOCATION`, `UE_VLOG_SEGMENT` | Every thought over time, with lines in the room. `RewindDebuggerToolset.ListVisualLogEntries` reads a recorded trace |
| StateTree trace | `statetree.startdebuggertraces`, `statetree.stopdebuggertraces` | Which states he went through, in the StateTree editor and the Rewind Debugger |
| Navmesh | `NavMeshToolset`: `FindPath`, `RaycastNavMesh`, `GetReachableArea` | Whether the way exists at all |
| Crowd | `ai.crowd.DebugSelectedActors 1`; paths, neighbours and edges are then drawn for the selected one | Who pushes whom |
| A person, in the editor | Open the Behaviour Tree or StateTree while playing and choose the enemy in the list at the top | Active branch, live values |

Command names, categories and log names: [source]. The Gameplay Debugger and the Visual Logger are not in a shipping build.

## 3. Cut the problem in half
1. Empty map, a floor, a volume, one enemy, one player. Works there? Then it is the map.
2. Give the order yourself from the console or a cheat: "go there", "hunt". Works? Then it is the senses.
3. One sense off. Then the other.
4. Only now read the tree.

## 4. Before you say "he works"
- [ ] Placed in the map **and** spawned while playing.
- [ ] Sees, loses, searches, gives up, goes home. All five in one log.
- [ ] A path from where he stands to every room he should reach, by `FindPath`.
- [ ] Three of them at once in the narrowest door.
- [ ] Killed in the middle of a strike, a climb, a conversation: turn given back, place freed, others go on.
- [ ] Checkpoint loaded while he hunts.
- [ ] 60 s of the log above with nobody on `hunting` and standing for longer than 3 s.
- [ ] Multiplayer only: the same with a guest and a dedicated server.
