# Bosses

A boss is an exam in what the game has taught, with a face. Tags as in `SKILL.md`. Needs `dodge-and-stamina.md` and `enemies.md` 7. Not built by us yet: numbers without another tag are [judgement].

## 1. Before anything is modelled
1. **One sentence**: which thing the player has learned does he test? "You can wait." "You can fight looking up." A boss that tests nothing is an enemy with more health.
2. **The table of attacks**, as data. This is the fight. Model, voice and music come after the table has been won with grey boxes.
3. Run `python3 -B scripts/dodge_check.py boss.json` on the table, then the grey fight, then the rest.

| Attack | Tell | Hurts | Where it doesn't hurt | What he does in it | Open after |
|---|---|---|---|---|---|
| Wide cut | 0.9 s, blade far behind him | 0.1 s | through it, or inside under the arm | the plain one, half of all | 1.0 s |
| Two cuts and a slam | 0.8 s, then 0.4 and 0.9 s of pause | 0.1 / 0.1 / 0.15 s | left, left, back | teaches not to hit too early | 1.5 s |
| Charge | 1.2 s, scrapes the ground | while he runs | to the side, late | breaks the distance | 2.0 s, hits the wall |
| Fire on the ground | 1.2 s, breathes in | 2 s | three dry places | moves him, no damage if he moves | none |

Double Fine built the bosses of Psychonauts 2 in the same way: each manoeuvre is a tell, an attack and a recovery, and these are put together into strings. They did it to be fast. [practice, Rebecca Vessal, GDC 2023, read in a summary]

## 2. The numbers
| | Start | Why |
|---|---|---|
| Different attacks | 3 in the first phase, 2 new ones in the second | more can't be learned in ten tries |
| Tell, plain / heavy | 0.8 to 1.0 / 1.2 to 1.5 s | a new player needs 0.45 to react and 0.13 until he sees it |
| Hurts | 0.1 s | leaves 217 ms for the press |
| Pause inside a string | at least 0.6 s from hit to hit | his dodge takes 0.6. With 0.5 s he can only do it by heart |
| Open after a string | 1.0 to 2.0 s | his blow takes 0.45: two or three. Under 0.45 he can never win anything |
| Opening against attack | 1 s open for 2 to 3 s of danger | |
| Length, when it goes well | 2 to 4 minutes | he should have lived through everything twice |
| Tries until it is won | 3 to 10 | write down yours |
| From death to the next try | under 10 s, no talk, no door | the way back is not part of the exam |

Health follows from that and isn't chosen: blows that fit into an opening, times the openings in 3 minutes, times the damage of a blow.

## 3. Fair
Afterwards he has to be able to say what he did wrong. The test: look at the last 3 seconds before every death. Can you see in them what he should have done? If not, the attack is at fault.

- **Each tell has its own outline.** Two attacks that begin the same way are one attack and a coin. Put the first frames of all tells next to each other in one picture, black on white.
- The tell **changes speed, never the rule**: a late blow is fine if the body shows that it is held back.
- He stops turning after the player 0.2 to 0.35 s before the hit.
- Nothing hurts that can't be seen: not through the camera, not from behind a pillar, not from his feet when the picture shows his knees. Big bosses fight with their hands, where the camera is.
- No damage from touching his body, unless it burns and looks like it.
- A blow that kills from full health needs the longest tell of all and comes at most once a minute.
- Chance picks the next attack, but never the same one three times, and never the two that can't follow each other. Write the ones that may follow into the table.
- His rest is real: no damage, no turning, a sound of its own.

## 4. Phases
- A phase **changes the question**, not only the speed. What he learned stays true and gets one new end: the string he knows has a fourth blow now.
- The change is the safest moment of the fight. Nobody hits, 2 to 4 s, he may heal.
- Never more than 3. The last one is the shortest.
- Keep one attack from the first minute to the last, so that he can feel how much better he has become.

## 5. The place
- Flat and at least three dodges wide in every direction (12 m), more for a charge. Nothing a heel catches on. Pillars only if they do something: stop a charge, break.
- The camera decides the size of the boss: at 5 m he has to fit into the picture with his weapon over his head. Try that on day one. For a giant pull the arm out and aim a little above the player.
- The edge is a wall he slides along and not a corner he gets stuck in.
- One landmark, so that he knows where he is when the camera has turned around.

## 6. Coming in and going out
- 5 to 15 s, seen **once**. After the first death the fight begins when he steps in. Control stays with him as long as possible; the boss may be doing something when he comes.
- Let the entrance show the most important attack from a safe distance.
- The end is a moment without anything to do: sound goes, light changes, then the reward. Story goes here and not before (`unreal-narrative`, `reference/story-in-things.md`).

## 7. Prove it
1. `dodge_check.py`: every hit has at least 100 ms for the press, an "okay" player gets through every string, a blow fits into every opening.
2. **Three robots** (`testing-without-hands.md`), twenty fights each. One that only dodges: survives 3 minutes, so every attack can be avoided at all. One that dodges at the tell plus 0.35 s and hits in the openings: wins about half. One that only hits: dies, or your tells don't matter.
3. From the log of each fight: deaths for each attack. One attack with more than a third of them is too hard or can't be read. One with none is decoration.
4. `ue_film` of one whole fight. A still of every tell, the last pictures before every death.
5. Then a person, ten tries, one question after each death: "what was that?" Compare with the log.

## 8. Building it
A StateTree or plain C++ states with the table as a Data Asset (`statetree.md`, `behavior-tree.md`). Each attack is a montage with windows as notifies: tell, hurts, open. Read the windows back from the montage in a test and compare them with the table, or the two drift apart.

| You see | It is |
|---|---|
| Everybody stands behind him and hits | He has nothing for behind. A kick back with a long tell, or he jumps away |
| Everybody runs and shoots from far | One attack that closes the distance, and one that only hurts those far away |
| "He has too much health" | Too few openings. Count them in the film |
| "Random" | Two tells look alike, or the pause in the string is shorter than a dodge |
| He turns round on the spot like a tank | Turn with steps, at most 180 degrees a second, and not during the hit |
| The fight is won and nobody cheers | The last blow looks like every other one |
