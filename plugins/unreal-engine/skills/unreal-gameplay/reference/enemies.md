# Enemies: senses, noise, turns, fairness

What an enemy should do and why. How to set him up in the engine: `ai-setup.md`. When he doesn't do it: `ai-debugging.md`.

The C++ here was written against the 5.9 headers. It has not been compiled.

## 1. The rule above all others
The player has to understand what the enemy knows and wants. Bungie threw out hidden states, randomness and a fuzzy emotion system, and kept only what a player could read from posture, gaze and voice. Naughty Dog dropped features of the infected because they could not be shown. [practice]

Tougher also looks smarter. In Bungie's playtest of the same fight, 8 % called weak enemies "very intelligent", and 43 % said it of tough ones. 92 % found the tough ones "about right", only 52 % the weak ones. [practice] So before you write cleverer code, let him live long enough to show what he does.

## 2. States and their signs
| State | Comes from | Sign, always | Leaves after |
|---|---|---|---|
| Idle | | A routine you can watch: round, pause, look | |
| Suspicious | a third of the notice time, or a noise | Stops, turns the head, then the body. A sound | 4 to 8 s |
| Going to look | noise or a lost sight | Walks to the place, not to the player | place seen, then 4 s |
| Hunting | notice time full, or touched | A cry or a stare of 0.5 to 1 s **before** he runs | 6 to 10 s without sight |
| Searching | lost | Goes to the last place seen, then hiding places near it | 15 to 20 s |
| Stunned | hits | Different for each part of the body | 0.5 to 1.5 s |

Keep the whole round from alarm to quiet near 30 s. Naughty Dog's first version took almost 2 minutes and felt dead; then they cheated: once the player was 5 m from where he was believed to be, someone went to look at once. [practice]

## 3. Sight
A single cone is wrong twice: close up it misses the player next to him, far away it sees too much to the sides. Both Naughty Dog (the angle gets smaller with distance) and Ubisoft (a coffin shape plus a wide box for the edge of the eye) changed it after playtests. [practice]

| Distance | Half angle | Time to notice, standing in light |
|---|---|---|
| under 2 m | 100° | 0.3 s |
| 2 to 6 m | 65° | 0.8 s |
| 6 to 12 m | 40° | 1.5 s |
| 12 to 20 m | 20° | 2.5 s |

[judgement], inside the 1 to 2 s Naughty Dog gives for a normal enemy. Multiply the speed of noticing, not the distance: crouched 0.55, in shadow 0.35, standing still 0.8. Fill the meter while he sees, empty it slower than it fills.

- **One trace point beats many.** Naughty Dog began with rays to nearly every joint and players could not tell which cover was safe. One point won: the chest while he sneaks, the top of the head in a fight. [practice]
- Shadow has to be a number from your own light volumes. Reading brightness from the picture differs between settings.
- `AIPerception`'s sight is usable: 3000 cm, lost at 3500, half angle 90 by default (`BaseGame.ini`) [source]. Never ship those.
- A trace that hits an invisible box is the most common bug. Log the name of what it hit.

## 4. Noise
Both studios take the way a sound travels, not the straight line. Ubisoft went from area to area through doors and windows. Naughty Dog let walls swallow part of it, and made the noise of steps grow with the player's speed. [practice]

| Noise | Reach in the open |
|---|---|
| Sneaking | 1 m |
| Walking | 4 m |
| Sprinting | 11 m |
| Reload, dry click | 1.5 to 2.5 m |
| Fist, pipe | 3.5 m, 9 m |
| Pistol | 25 to 30 m, or one and a half rooms |

The first five are what our project uses. Our pistol began with 45 m in an area of 38 x 66 m, and walls only made it 27 m: every shot was heard almost everywhere. [tested] Choose the reach of a shot from the map: it should bring the next room, not the one after.

```cpp
// How far a noise has to travel to a listener, in cm. A door that is shut costs extra.
float UNoiseSubsystem::WayTo(const FVector& From, const FVector& Ear) const
{
	const float Straight = FVector::Dist(From, Ear);
	FCollisionQueryParams Q(SCENE_QUERY_STAT(Noise), false);
	if (!GetWorld()->LineTraceTestByChannel(From + FVector(0, 0, 40), Ear, ECC_GameTraceChannel3, Q)) return Straight;   // a channel only walls and shut doors block

	double Round = 0.;
	const auto Found = UNavigationSystemV1::GetPathLength(GetWorld(), From, Ear - FVector(0, 0, 90), Round);
	const float Through = Straight + 900.f * WallsBetween(From, Ear);   // each wall counts as 9 m
	return Found == ENavigationQueryResult::Success ? FMath::Min<float>(Round, Through) : Through;
}

void UNoiseSubsystem::Report(const FVector& At, float Reach, AActor* Maker)
{
	TArray<TPair<float, AFoe*>> Heard;
	for (AFoe* F : TArray<AFoe*>(Foes))                    // a copy: hearing can change the list
	{
		if (!IsValid(F) || F == Maker || FVector::DistSquared(At, F->GetActorLocation()) > FMath::Square(Reach * F->Hearing)) continue;
		float Way = WayTo(At, F->GetPawnViewLocation());
		if (!F->WasRecentlyRendered(0.2f) && Way > 600.f) Way *= 2.f;       // fairness: he can't see who hears him
		if (Way <= Reach * F->Hearing) Heard.Emplace(Way, F);
	}
	Heard.Sort([](const auto& A, const auto& B) { return A.Key < B.Key; });
	for (int32 i = 0; i < Heard.Num(); ++i)
		i < MaxComing ? Heard[i].Value->GoAndLook(At) : Heard[i].Value->LookUp(At);   // two or three come, the rest turn their heads
}
```
- `WallsBetween`: repeat the trace from each hit on, up to four times. Count thick things only.
- A noise brings them to the **noise**, not to the player. That makes bottles and shutters useful.
- Bullets that land make noise too. Let it pull idle ones, not hunting ones.
- `UAISense_Hearing` measures only the distance. It knows no walls, its default range is 768 cm, and sound arrives at once (`SpeedOfSoundSq` 0) [source].

## 5. Alarms that end
```cpp
void AFoe::StartHunt(const FVector& Where, bool bTold)
{
	if (State == EFoe::Hunting) return;
	State = EFoe::Hunting; LastSeen = Where; StareUntil = Now() + FMath::FRandRange(0.5f, 0.95f);
	if (bTold) return;                                                     // who was told tells nobody
	GetWorldTimerManager().SetTimer(CallTimer, this, &AFoe::CallOthers, AlertDelay, false);   // 0.6 to 1.4 s, stopped by his death
}
```
- He who is told knows the place he was told, not where the player is now.
- Kill or stun him before the timer ends and nobody comes. Show the timer: breath in, head back, then the cry.
- Cap it: at most three come. The rest watch the doors. A map that empties itself into one corridor is over in a minute.
- Test: one shot in every room, write down who came from where.

## 6. Turns: who may strike
Kingdoms of Amalur's published system: a budget for who may stand near the player (soldier 4, troll 8, budget 12) and a second one for strikes (budget 10). Difficulty changes only the budgets. Those without a place stand back, in front of an empty place, and so they surround him without code for it. [practice]

Enough for a small horror game:
```cpp
bool UTurnSubsystem::Ask(AFoe* Who)
{
	const double T = GetWorld()->GetTimeSeconds();
	Holders.RemoveAll([&](const FTurn& H) { return !H.Who.IsValid() || H.Who->IsDead() || H.Who->IsStunned() || T > H.Until; });
	if (Holders.Num() >= MaxTurns || T < NextTurn || Player->InGrace()) return false;
	if (!Who->WasRecentlyRendered(0.1f))                   // behind the camera: a sound first, the strike half a second later
	{
		if (T - Who->WarnedAt > 3.) { Who->WarnedAt = T; Who->Warn(); return false; }
		if (T - Who->WarnedAt < 0.5) return false;
	}
	Holders.Add({ Who, T + Who->StrikeLength() });
	return true;
}
void UTurnSubsystem::Done(AFoe* Who, bool bHitPlayer)
{
	Holders.RemoveAll([&](const FTurn& H) { return H.Who == Who; });
	NextTurn = GetWorld()->GetTimeSeconds() + (bHitPlayer ? 1.6f : 0.9f);
}
```
- A pause between strikes alone is a cooldown, not a turn: two long strikes can overlap, and a strike that failed to start still uses it up. Take the turn when the clip has really begun, and give it back on death, stun and lost reach.
- `WasRecentlyRendered` also says yes behind a thin wall or in a shadow or reflection pass. For strikes, test the angle to the camera as well.
- Waiting ones must do something: step sideways, show their teeth, go round. Standing still looks broken.
- Simulated, four enemies, 19 rounds: with two allowed near him an average player won 52 %, with one 86 %. The number near the player matters more than how many there are.

## 7. The strike
| Part | Light | Heavy |
|---|---|---|
| Tell | 0.6 to 0.7 s | 0.9 to 1.1 s |
| Stops turning towards the player | 0.2 s before the hit | 0.35 s |
| Hits | 0.1 s | 0.15 s |
| Open to an answer | 0.6 s | 1.2 s |

Simulated with three enemies, hit 25, against a beginner / an average player:
| Tell | 0.35 s | 0.5 s | 0.65 s | 0.8 s | 1.0 s |
|---|---|---|---|---|---|
| Won | 20 / 81 % | 24 / 86 % | 33 / 93 % | 55 / 100 % | 73 / 100 % |

The step is between 0.65 and 0.8 s. These percentages come from guessed players. Trust the shape, not the value.

The tell needs a silhouette you can read in a still picture at 8 m: an arm up, a body pulled back. Look at that one frame at full size. Last of Us Part II got longer and clearer tells together with its dodge [practice]: no dodge, no short tells.

## 8. Quiet help for the player
| Trick | Who | Value |
|---|---|---|
| First shot at him misses | BioShock | their AI designer says it is less simple than "always" |
| The blow that would kill leaves him alive and untouchable | BioShock | 1 to 2 s |
| The last health counts for more | Doom, Assassin's Creed | no number found |
| The last bullet hurts more | System Shock | no number found |
| Hits from outside the picture hurt less | Dead Island 2 | no number found |
| Enemies miss a step, or stay out of sight, near you | Amnesia | no number found |

Take two: the saved blow (once per checkpoint, 1.5 s) and the turns. Every trick more is one more thing that breaks when the player finds it.

## 9. Ways: navmesh and climbing
- Read it with `NavMeshToolset`: `FindPath`, `RaycastNavMesh`, `GetReachableArea`, `FindDistanceToWall`, `ListNavLinks`, `DescribeNavMesh`. After every change of the map, ask for a path from each enemy to each room. It only reads. [source]
- Hand-placed links: `ANavLinkProxy` with `OnSmartLinkReached`; play the climb, then `ResumePathFollowing`. Forget that and he stands there for good.
- Generated links: on `ARecastNavMesh`, `bGenerateNavLinks` and the list of `FNavLinkGenerationJumpConfig` (`JumpLength` 150, `JumpMaxDepth` 150, `JumpHeight` 50; the older `...JumpDownConfig` is deprecated since 5.7). `LinkProxyClass` lets you play a climb. Experimental in the header and in Epic's documentation. With `DynamicModifiersOnly`, links can go through walls after an update. [source]
- An enemy stuck for more than 0.25 s tries a vault; after 3 s he gives up and goes back to his round. Log both.
- Anything he can't reach must not be a safe place to shoot from: he leaves the line of sight and waits. Ubisoft made this a group behaviour with its own lines. [practice]

## 10. What the engine's agent tools can do here
All through `ue_toolset`, all marked experimental. A whole walking guard as one call: `ai-setup.md` 0.

| Step | Tool | Limit |
|---|---|---|
| Make a Behavior Tree [tested] | `BehaviorTreeToolset`: `CreateBehaviorTree`, `CreateBlackboardData`, `AddBlackboardKey`, `AddRootComposite`, `AddComposite`, `AddTask`, `AddDecorator`, `AddService`, `SetNodeBlackboardKey` | Your own tasks are still C++ |
| Make an EQS query [source] | `EnvironmentQueryToolset`: `CreateEnvironmentQuery`, `AddOption`, `AddTest`, `SetTestEnabled` | |
| Change a StateTree [tested] | `StateTreeToolset`: `add_sub_tree`, `add_child_state`, `add_task`, `add_enter_condition`, `set_node_instance_data`, `compile` | Asset, transitions and bindings are missing here, but plain Python has them: `statetree.md` 6 |
| Press a key [tested] | `ue_play` with `input` and `expect` | For proof, not for fighting |
| Set up a fight [source] | `CheatsToolset`: `ListCheats`, `CallCheat` | Only what your `UCheatManager` offers. Write `SpawnFoe`, `SetHealth`, `SetRounds`, `God` |
| Look back at a fight [source] | `RewindDebuggerToolset`: `OpenTraceFile`, `ListObjects`, `GetObjectProperties`, `SetScrubTime`; `ListVisualLogEntries` | Needs a recorded trace. No tool to start one was found |

How to build each of them step by step: `behavior-tree.md` 7, `statetree.md` 6. Epic's templates (`Variant_Combat`, `Variant_Shooter`) have working C++ conditions and tasks to copy: there an enemy in danger reacts after 0.35 to 0.75 s.
