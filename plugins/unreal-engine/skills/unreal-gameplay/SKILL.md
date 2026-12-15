---
name: unreal-gameplay
description: Gameplay and design in Unreal 5.9 - controls, camera, shooting, melee, dodge and stamina, bosses, perks and loot, enemies and their AI (Behavior Tree, StateTree, EQS, perception, navmesh), ammo, checkpoints, difficulty, playtests, design documents. Load for "add an enemy", "the AI does not move", "balance this", "make a boss", "make the gun feel better" or "write a design document", before tuning a number, writing a robot player or asking a person to play.
---

# Gameplay: fights, enemies, balance, when you can't play it yourself

Tags: [tested] measured in our test project, [source] read in the 5.9 source, [docs] Epic's documentation, [practice] studios, named in `reference/sources.md`, [judgement] our opinion.
Characters, Enhanced Input, saving: `unreal-gameplay-framework`. Bodies that move: `unreal-animation`. Places: `unreal-world`. Sounds: `unreal-audio`. Starting and filming the game: `unreal-pipeline`.

## The tools for this

Claude shows only their names until they are loaded. Load these in one go with ToolSearch: `select:mcp__unreal__ue_play,mcp__unreal__ue_film,mcp__unreal__ue_data_table,mcp__unreal__ue_run_tests,mcp__unreal__ue_profile,mcp__unreal__ue_console,mcp__unreal__ue_property`.

| Tool | What it gives you |
|---|---|
| `ue_play` | play the game: press keys, take pictures, read values while it runs |
| `ue_film` | film the running game without a window: the film with sound, a still per shot, every joint in every frame, and a list of freezes, jumps and hands or feet inside things |
| `ue_data_table` | a Data Table out to CSV or JSON, and back in |
| `ue_run_tests` | run the automation tests, without a window |
| `ue_profile` | frame, game, draw and GPU times while the game runs |
| `ue_console` | one console command or variable |
| `ue_property` | read or set one property of an object |

## Which page to read when
| You are asked to | Read |
|---|---|
| "Add an enemy", a companion, a patrol | `reference/ai-setup.md`, then `reference/enemies.md` |
| "The AI does not move, see, react" | `reference/ai-debugging.md` first. Change nothing before it |
| Make enemies fair, clever, frightening; noise, alarms, who strikes | `reference/enemies.md` |
| Build a Behavior Tree, write a task or service | `reference/behavior-tree.md` |
| Build a StateTree, with transitions and bindings from Python | `reference/statetree.md` |
| "Make the gun, the punch, the walking feel better" | `reference/feel.md` |
| Shake, rumble, flash, field of view, jumping, dashing, gliding | `reference/feel-recipes.md` |
| A dodge, protected frames, stamina, what may break off what | `reference/dodge-and-stamina.md` |
| A boss, or any enemy with strings of attacks | `reference/bosses.md`, after the page above |
| Weapons, perks, builds, loot, recoil patterns, damage numbers | `reference/builds-and-loot.md` |
| "Balance this", tables, CSV, prices, curves, telemetry | `reference/balancing.md` |
| Ammunition, healing, checkpoints, difficulty, the first enemy | `reference/pacing-and-supplies.md` |
| "Write a design document", a spec, plan or cut a feature, settings for everybody | `reference/design-documents.md` |
| Prove that a fight works; a robot player; ask a person | `reference/testing-without-hands.md` |
| Where a number comes from | `reference/sources.md` |

`python3 -B scripts/fight_sim.py --sweep windup 0.35 0.65 1.0` plays thousands of fights outside the engine in seconds. Plain Python, `--help` lists the rest.
`python3 -B scripts/dodge_check.py boss.json` reads a table of attacks and says which can be dodged, by whom, how long the press works, what it costs in stamina, and whether a blow fits into the opening. `--example` prints such a table.

## What good looks like
- The character moves on the frame the game reads the key, and stops when it is released.
- Every blow against the player could have been seen coming, and the player could have done something about it.
- A hit shows in five places at once: the body, the sound, the camera, the light, the enemy's next step.
- One mistake costs health, not the whole area. One shot wakes a room, not the map.
- After a peak comes quiet, and the player is never sure it will last.

**What agents reach alone:** rules that work, fair numbers, enemies that see, hear, search and give up, an economy that adds up, proof that the area can be finished.
**What stays weak:** whether aiming feels good, whether a hit feels heavy, whether it is frightening. No number here proves those. Get to a sane starting point, then give the person five minutes of play with one question.

## Choose a way

| Question | Best | Use something else when |
|---|---|---|
| Enemy brain | Plain C++ states (idle, suspicious, hunting, searching, stunned) for up to about five enemy types. Easy to read, diff and test [judgement] | Many types sharing parts: StateTree. Designers who edit graphs: Behavior Tree |
| Graph made by agents | Either. Behavior Tree and EQS through the engine's `AIModuleToolset`, a StateTree completely from Python with `ue_python` [source, not run] | By hand in the editor only if both fail |
| Senses | Your own noise and sight code | `AIPerception` is fine for sight. Its hearing is a plain radius: no walls, no doors [source] |
| Choosing a spot to stand | EQS, or 8 points around the player scored in C++ | |
| Who may attack | A token manager in one subsystem | Never let each enemy decide alone |
| Climbing and dropping | Hand-placed `ANavLinkProxy` or `UNavLinkCustomComponent` in a small area | Generated links (`bGenerateNavLinks`) in a big one: experimental, and they need `Dynamic` generation to respect walls at runtime [source] |
| Camera | `USpringArmComponent` with your own blending | `GameplayCameras` is experimental in 5.9 [source] |
| Movement | `UCharacterMovementComponent` | `Mover` is experimental [source] |
| Difficulty | Fix the resources, then bend drops and enemy pressure a little when the player is in trouble | Never change what a bullet does without showing it |

## Steps that work
1. **Write the numbers in one table in code**, one struct per enemy and weapon. Every number below should be a field, not a literal in a function.
2. **Simulate the fight before building it.** `scripts/fight_sim.py` runs thousands of fights in seconds and shows where a number has a cliff.
3. **Build it grey** with sound and reactions. Feel comes from timing, not from textures.
4. **Prove the controls** with real key presses, down and up (`reference/testing-without-hands.md`).
5. **Let two robots play it**: a loud one and a quiet one, from many starts.
6. **Give it to a person** for five minutes with one question. Change. Ask again.
7. Only then art.

## Numbers to start from
These are starting points. Sources and the reasons are in the references.

### Controls and camera
| | Start | Why |
|---|---|---|
| Input to picture at 30 fps | plan for 100 to 150 ms | 30 fps games were measured from 100 to 167 ms, one modern one 116 to 153 ms, and about 65 at 60 fps [practice] |
| Buffer for a press during another action | 0.2 to 0.3 s | Epic's combat template remembers an attack for 1.0 s and a combo press for 0.45 s [source] |
| Coyote time | 0.1 to 0.16 s | Epic's platforming template has 0.16 [source]. Only matters if the character can jump |
| Camera arm walking / aiming | 250 / 150 cm, shoulder 55 to 60 | What our test project runs with. Nobody has compared it with other values |
| Field of view walking / aiming | 75 to 80 / 60 to 65 | Same |
| Look speed while aiming | 0.5 to 0.6 of normal | Same |
| Aim to body turn | 16 as `RInterpTo` speed, 0.1 to 0.15 s | [judgement] |

A gamepad stick is a speed, a mouse is a distance. Multiply the stick by the frame time, never the mouse. Forget it and the view turns twice as fast at 60 fps as at 30.

### Hits
| | Start |
|---|---|
| Player's swing: wind-up / hits / recovers | 0.12 to 0.2 / 0.1 / 0.3 to 0.5 s [judgement] |
| Enemy's tell, light / heavy | **0.6 to 0.7 / 0.9 to 1.1 s** at 30 fps |
| Hit stop, light / heavy / kill | 33 / 66 / 100 ms: one, two, three frames at 30 fps [judgement] |
| Muzzle light | at least one whole frame, or it is never seen at 30 fps [tested] |
| Head against body | 2 to 2.5 times |
| Shots to kill a normal enemy | 2 to 3 to the body, 1 to the head |

Why tells that long: reacting takes about 0.23 s to a simple sight and 0.35 to 0.45 s for a choice [practice], plus 0.13 s until the player sees it, plus 0.2 s to step aside. Below 0.6 s only people who already know the move get away. A shorter strike is fair only if he sees the run-up or pays little.

### Enemies
| | Start |
|---|---|
| Time to notice, calm player in view | 1 to 2 s (The Last of Us), much shorter once fighting [practice] |
| Sight | wide and short plus long and narrow, not one cone [practice] |
| Hearing | along the walkable path, not through walls [practice] |
| Hearing for enemies off the screen | half, unless they are close [practice] |
| Alert passed on | **one hop**, 10 to 12 m, after 0.6 to 1.4 s |
| Striking at the same time | 1 in the first area, 2 later, never from behind the camera without a sound |
| Average time between strikes on the player | 2 to 3 s across many games [practice] |
| Lost him: stare, search, give up | about 10 s, then search. Keep the whole cycle near 30 s: 2 minutes was far too long in playtests [practice] |

### Fear and supplies
| | Start |
|---|---|
| Rounds in an area | 1.5 to 2 times what perfect body shots would need. Mikami gives that range for the first Resident Evil [practice] |
| Quiet after a peak | 30 to 45 s (Left 4 Dead) [practice] |
| At a checkpoint the player keeps | at least half the health and the rounds an average player fires in the next fight |

### Loudness
About -23 LUFS over 30 minutes or more, within 2, on speakers [practice]. A shot should sit far above speech for a moment, not all the time.

## Five rules that decide the most
1. **Round the damage.** 45 damage against 100 health leaves 10 after two hits, so the third bullet is mostly wasted. With 50 the beginner in our simulation won 70 % instead of 24 %. Check health against damage for every pair.
2. **Tune the gap between strikes and the player's grace time together.** If the gap is just above the grace, every strike counts. In the simulation a gap of 0.85 s with 0.6 s of grace was worse for the player (24 %) than no gap at all (35 %).
3. **Alerts must run out.** In our project each alarmed enemy alarmed its neighbours, who alarmed theirs. One shot woke the whole map. Only the one who saw him may call. [tested]
4. **Walls must cost more the more there are.** One trace that says "wall: times 0.6" gives the same answer for one wall and for six. [tested]
5. **A checkpoint saves a chance, not a moment.** Ours kept 3 rounds and then faced three enemies. The robot died ten times there, eight of them on the same spot. [tested]

## Mistakes, and how you notice
| You see | It is |
|---|---|
| Presses that "don't work" | Dropped during a cooldown. Buffer them. Count presses against actions in the log |
| View speed changes with the frame rate | Stick not scaled by frame time |
| The stick pulls towards straight lines | `UInputModifierResponseCurveExponential` bends each axis by itself [source]. Curve the length instead |
| Swings miss although the enemy stood in front | The direction was read at the hit, after the character had turned. Store it at the press [tested] |
| Enemies look at the player and don't see, shots hit nothing | Invisible trigger boxes block the trace. Log what the trace hit [tested] |
| Occlusion is on and nothing changes | The defaults do nothing: low-pass 20000 Hz, volume 1.0 [source] |
| An enemy hit every second never attacks | Every hit staggers. Give it a time in which it can't be staggered again |
| A fight stands still during hits | Hit stop on the whole world, or added up over several hits |
| The robot died 10 times | Probably one death, repeated. Look at place, health and rounds |
| Testers say "unfair" | Print the last three seconds before each death: was the striker on the screen, how long was the tell? |

## Tools for this area
- `ue_project_info`, `ue_search_assets`, `ue_level_actors`: what is there, before you add a second way.
- `ue_data_table`, `ue_property`, `ue_python`: numbers and assets. `ue_console`: `gdt.Toggle`, `show Navigation`, `VisLog record`.
- `ue_play`, `ue_log`, `ue_screenshot`: run it, read it, look at it. `ue_run_tests` for rules that need no map. `ue_profile` when many enemies cost time.
- The engine's own toolsets for AI, navmesh, keys, cheats, tables and recordings: table in `enemies.md` 10, how to reach them in `unreal-pipeline`.

## Before you say "done"
- [ ] Every press in the test log has an action or a reason why not. Keys were also released.
- [ ] Look speed is the same at 30 and 60 fps, within 5 %.
- [ ] No strike lands with less than the planned tell. The log shows the shortest one.
- [ ] Never more attackers at once than the tokens allow, read from the log.
- [ ] One shot in each room: the number of enemies that came is written down and wanted.
- [ ] The quiet robot and the loud robot both finish, from at least ten different starts each.
- [ ] Rounds and health left at each checkpoint are in a table, the poorest one is still winnable.
- [ ] Pictures at full size of the tell, the hit and the reaction, one frame each: each can be read without motion.
- [ ] The person played it, and their answer to your one question is written down.
- [ ] The report says what was simulated, what a robot played, and what a person felt.
