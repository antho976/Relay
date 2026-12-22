# Testing a fight without hands

How to start the game off-screen and film it is in `unreal-pipeline` (`ue_play`, `ue_screenshot`, the engine's own tools). This page is about what a test proves.

## Four kinds of test

| Test | Proves | Says nothing about |
|---|---|---|
| Simulation, outside the engine | Which way a number pushes, where it tips over | Space, walls, sight, feel |
| Key test: a press and what followed | Controls work and answer in time | Whether they feel good |
| Robot player | The area can be finished, nothing blocks, what it costs | Whether it is hard, clear or frightening |
| A person, five minutes | Everything else | Rare bugs |

## 1. Simulate
`scripts/fight_sim.py` needs only Python. Three players (new, okay, good) against N enemies who arrive one after the other.
```bash
python3 scripts/fight_sim.py --sweep windup 0.35 0.5 0.65 0.8 1.0
python3 scripts/fight_sim.py --set enemies=4 --sweep attackers 1 2
python3 scripts/fight_sim.py --set damage=50 grace=1.0 --sweep gap 0 0.5 1 1.5 --csv
```
- Look for cliffs: a small step in the number, a large one in the result. Stay away from them or put them where you want them.
- The players are guesses. Replace `acc`, `headshot`, `react` and `notice` with what your logs say, first from the robot, then from the person.
- **Check every surprising result by switching one thing off.** Our first version said a beginner with 4 rounds does better than with 10. The cause was in the model: punches never missed. A second surprise, that a longer pause between strikes hurt the player, was real: it came from the grace time, and went away with `grace=0`. [tested]
- It has no cover, no retreat, no dark, no second wave. Never write "the fight is balanced" from it.

## 2. Prove the keys
`ue_play` presses at set times inside the game, samples values every frame and judges them [tested]:
```json
{"seconds":3,"from":[0,0,100,90],"input":[{"at":0.5,"key":"W","hold":1},{"at":1,"key":"SpaceBar"}],
 "track":{"speed":"pawn.get_velocity().length2d()","z":"pawn.get_actor_location().z","hp":"actor('Guard').get_editor_property('Health')"},
 "expect":[{"that":"speed > 300","by":1.2},{"that":"z > 150","by":2},{"that":"speed < 5","at":2}]}
```
It says for how many ticks each key was held, which action it maps to, and that nothing reacted when nothing did. `hold: 0` is a tap. For the answers of a robot in a fight do the presses in C++ with `PlayerController->InputKey`.

Write this table for every action, and have a test fill it in:

| Case | Expect |
|---|---|
| Tap of one frame | Does the whole action once |
| Hold and release | Stops within two frames of the release |
| Press 0.2 s before the last action ends | Happens right after it |
| Press 0.5 s before | Does not happen |
| Pressed while hit, in a menu, dead | Does not happen later |
| Two at once (aim and sprint, reload and swing) | The one you decided on wins |
| Stick full over for 2 s at 30 and at 60 fps | Same angle within 5 % |

A robot that turns the view by `SetControlRotation` never tests looking around. Put the stick through `InputKey` in one test, or a broken stick passes everything.

## 3. Robots
Build two. The **loud** one shoots what it sees, aims at the chest, steps back, swings when empty. The **quiet** one crouches, waits for backs and lockers, kills from behind, shoots only when found.

Give them human limits, or they prove nothing: 0.35 to 0.55 s before the first reaction, a turn speed, a spread around the aim point, only enemies in front of the camera, only sounds in reach.

### What a death proves
In one of our runs the loud robot died 10 times in 7 minutes and gave up. It looked like an area far too hard. The log said: [tested]
- 8 of the 10 deaths lay within 15 cm of each other, 36 seconds apart. It was **one fight, repeated**.
- It restarted every time from a checkpoint with 3 rounds, against three enemies.
- With a fixed time step and the same start, the same thing happens again. Ten repeats are one sample. The number of deaths only measured how long we let it run.
- The quiet robot finished the same area in 183 s, with 19 shots, 9 kills, no death and 58 health.

So:
- **Count first deaths, not deaths.** One try for each start, then a new start.
- Change the start: 20 runs with another random seed, 0 to 2 s of waiting, the aim spread, health from 50 to 100.
- A death proves only that this way of playing failed from this state. It can't tell "too hard" from "the robot is stupid": the robot doesn't dodge, shut doors or run.
- **No death proves more**: somebody that stupid gets through, so a person can.
- What always counts: stuck places, prompts that never came, rounds that hit something invisible, enemies that hunt and stand still, strikes with no tell.
- Compare the best tenth of the runs, not the average, when you want to know which of two areas is harder. In a study of a puzzle game the best runs of an agent matched how people did better than its average. [practice] It was another kind of game.

| Result over 20 starts | Read it as |
|---|---|
| Quiet finishes 20, loud 12 | Fine for a game where sneaking should win |
| Both finish all, health above 80 | Too easy, or the enemies don't strike. Look at strikes per minute |
| Both die in the same place | A wall in the area. Look at supplies at the checkpoint before it |
| Deaths all over | Single numbers: tell, pause, damage |
| Gave up without dying | A bug in the way |

## 4. What to write down
One line for each event, easy to search, with the time of the game:
```cpp
#define PLAYLOG(Fmt, ...) UE_LOG(LogPlay, Display, TEXT("PLAY t=%.2f " Fmt), GetWorld()->GetTimeSeconds(), ##__VA_ARGS__)
PLAYLOG("strike foe=%s tell=%.2f onscreen=%d hit=%d hp=%.0f", *Who, Tell, bSeen, bHit, Health);
```
| Event | With |
|---|---|
| press | key, action that followed or why not, frames between |
| shot | hit what, which part, distance, rounds left |
| strike | who, length of the tell, on the screen or not, hit, others striking |
| heard, saw, lost | who, what, way, how many came |
| health, rounds | at each checkpoint, pickup, death |
| death | place, the last three strikes, how long since the last save |
| nothing | 10 s without a goal coming closer: where he is and what is in front |

Twelve lines of Python make the table from it: shots hit, strikes a minute, shortest tell, most strikers at once, seconds quiet and loud, rounds and health for each checkpoint.

Also useful [source, not tried here]:
- `AutomationTestToolset`: `DiscoverTests` first, then `ListTests`, `RunTestsByFilter`, `GetTestStatus`, `GetTestResults`. Put the rules into automation tests without a map: noise way, token count, damage table, checkpoint minimum.
- `RewindDebuggerToolset` reads a recorded trace, with `ListVisualLogEntries` for what you wrote with `UE_VLOG`. Read the fight back around a death instead of adding logs and running again.
- `SceneCaptureToolset`: `RecordViewport` or `StartViewportRecording`. Take the 15 frames before a hit and look at them one by one: is the tell there, can it be read, is it hidden by his back?
- `CheatsToolset`: `CallCheat` to set up the fight at once.

## 5. Only a person can say
- whether aiming feels heavy, loose or right
- whether a hit hurts and a kill satisfies
- whether he was afraid, and when he stopped being afraid
- whether a death was his own fault
- whether he knew where to go
- whether he would play on

### How to ask in five minutes
Microsoft's playtesters changed the Age of Empires II tutorial after nearly each person: 16 people, six new versions, and the first change came after the very first. [practice] With one person it goes the same way: one question, one change, again.

1. **Start him right before the thing**, with a save and a command that jumps there. Never "play from the beginning and watch for...".
2. **One question a round**, and say nothing about what you changed.
3. Two versions beat an opinion: A and B on a key, 60 seconds each, "which one, and where in your hands did you notice?" Swap which comes first.
4. Ask what happened, not whether it was good.

| Instead of | Ask |
|---|---|
| Is the shooting good? | Which of the two guns is stronger? (They do the same damage.) |
| Is it too hard? | Who killed you? What would you do differently? If he can't say, the tell failed |
| Was it scary? | When did you last stop moving, and why? |
| Is the camera fine? | Did you ever not see what hit you? |
| Is it clear? | What do you think you should do next? Asked in the middle |
| Any feedback? | What annoyed you first? |

5. Log his run as well. "Unfair" next to "tell 0.35 s, not on the screen" needs no discussion. Where he says one thing and the log another, believe the feeling and look for another cause.
6. Write down the answer, the version and the change. Next time ask about something else: he has got used to this fight.

He knows the game by heart after a week. For the first enemy, the first five minutes and whether one finds the way, you need somebody new each time. Say so to him early.
