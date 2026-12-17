# Judging movement when you can't watch it

Three layers: numbers throw out what is broken, pictures show time, a person decides. None replaces the next.

## 1. Numbers

`scripts/motion_check.py` (numpy only, no editor, no graphics card) reads a clip as JSON. `export_from_editor()` in it writes one from any AnimSequence with the editor's Python. That function uses `AnimPoseExtensions` [source: AnimPose.h] and has not been run by us. The rest has run on 64 generated clips and 60 raw takes; the same formulas on about 35 recorded clips. [tested]

```
python3 scripts/motion_check.py finished.json --before raw*.json --strip strip.png
```

| Column | Meaning | What we saw [tested] |
|---|---|---|
| `still_%` | share of joints and frames under 1.5 degrees a second | walks 0 to 5; acting takes from the model 2 to 35; calm recorded idles 40 to 67; our dead clips 83 to 99 |
| `freeze_s` | longest time in which the average joint is under 2 degrees a second | raw takes 0 to 0.4 s; dead clips 4 to 8 s; calm recorded idle 3.7 |
| `hips_cm` | how far the hips wander (standard deviation, level plane) | seated raw takes 0.3 to 0.6; after nailing 0.01 to 0.08 |
| `twin_r` | do both hands speed up together | **weak sign.** A good recorded walk has 0.93. Look only when it is above 0.95 and nothing is held in both hands |
| `jerk_max`, `jerk_at` | hardest snap of a hand, and when | raw 0.4 to 3.4; a correction that snapped: 8 and 31. Recorded punches 35 to 60, so compare like with like |
| `creep_cm` | way a planted foot slides | good clips under 2; raw seated takes 5 to 10 because the feet really shuffle |
| `seam_deg` | mean joint difference between last and first frame of a loop | under 0.2 |

**Compare, don't trust limits.** The same number is right for one move and wrong for another. The two best tests are: finished against its own raw takes, and ours against a recorded clip of the same kind.

What did **not** separate good from stiff in our trial: how many principal components a clip needs, the spread of delays between the hips and other parts, and the likeness of a stretch to its own mirror in time (a normal walk is nearly its own mirror). Don't spend time there. [tested]

Checks that need no joints, only your edit list:
- **Reuse:** count how often each clip plays per scene. More than once for a gesture is a fault.
- **Time map:** list (clip time, source time). Slowest speed under 0.8, over 1.2 or below zero is a fault. A finished clip that uses less than 60% of its own length in source time is stretched thin.
- **Gesture and word:** start of the stroke minus start of the word. Between -400 and +50 ms.

Sliding in the running game is different: log the world position of both foot bones for each frame while the foot is planted. Blends and wrong play rates slide, not the clip.

## 2. Pictures that show time

**The speed strip** (`--strip`): a row per joint, a column per frame, brighter is faster. The best picture for the money, because it shows the whole clip at once. Put the finished clip on top and three raw takes below it.
- Black band: frozen. In our dead clip the top band was almost black beside three lively ones. One look was enough.
- White wall from top to bottom: everything moves in the same frames. Puppet, or a jolt at a pinned frame.
- A row that is black from end to end: a joint was overwritten.
- Good: patches of different length, starting one after the other.

**The trail:** draw the wrists, the head and the hips as dots, one per frame, onto one still from the film camera. Arcs, not corners. Dots close together at both ends and far apart in the middle. Equal gaps mean even timing. Two scripts draw it, with the stops in red:
- of a clip: `python3 -B scripts/motion_check.py clip.json --trail trail.png`, from the front and the side
- of the running game, over the film's own picture: `film_look.py trail` in `unreal-cinematics/scripts`, after `ue_film`

**The onion skin:** 5 to 8 poses in one picture, the early ones fainter. Good for jumps, turns, falls. Useless for small moves.

**The frame strip:** choose the spacing by what you look for.

| Looking for | Spacing |
|---|---|
| a snap, a blend, a touch, a key release | every frame, 8 to 12 frames around it |
| a gesture, a step, a blow | 2 to 3 frames (67 to 100 ms) |
| a piece of acting | 8 to 10 frames (about 0.3 s) |
| does the scene live? | 1 s, twelve pictures |

Cut to the person and keep the crop fixed. With a moving crop you don't see that the body is still. Write the time into each picture. Never more than 12 in one picture, or each one gets too small to judge.

**The difference picture:** the absolute difference of two frames 0.5 s apart, brightened. A person whose outline does not light up is a statue. Keep camera, grain and light still, or everything lights up.

Pictures for each kind of doubt: is it stiff → strip. Is it ugly → trail. Is it wrong → frames at the touch. Is it boring → one picture a second.

## 3. The film for the person

- **In its scene**: real camera, light, cloth, voice, the thing in the hand. A bare mannequin on grey hides the faults that matter.
- 5 to 15 s. Real speed, with sound. 30 frames a second, as the game runs.
- Side by side: raw take, old version, new version. Same moment, numbers on them. `ffmpeg -i a.mp4 -i b.mp4 -i c.mp4 -filter_complex hstack=inputs=3 out.mp4` (same height for all).
- Ask one thing: "Which one is alive?" or "At which second does it break?" Not "is it good?"
- Say what you already know is weak. Don't make the person find it.
- For what they play themselves they need a build, not a film: starting, stopping, letting go of a key, the first frames after a press.

`ue_film` makes this film from the running game, with its sound, and no window opens. In the engine `RecordViewport` and `StartViewportRecording` of the SceneCapture toolset record an MP4 [source]; we could not confirm that its encoder works on Linux. The Media toolset that reads films back (`SkimVideo`, `SampleFrames`) is Windows only [source]. On Linux cut frames with ffmpeg: `ffmpeg -ss 3.0 -i film.mp4 -frames:v 12 -vf fps=10,scale=480:-1,tile=4x3 sheet.png`.

## People and creatures are judged differently

The same tools, the same week, two verdicts. [tested]
- **A creature** made from key poses: "perfect". Weight, timing and warning carry it, and nobody knows how it should behave.
- **A person** standing alone in an empty test room, who passed every number: "almost paralyzed". He looked at nobody, one hand hung limp in the air, and nothing he did belonged to a word.

So numbers only reject. For a person who talks, before you send the film:
- [ ] the partner is there, and he looks at them when he speaks to them
- [ ] one gesture that belongs to one word. The rest of the time the hands lie on something: the table, his knee, the other hand
- [ ] no hand hangs in the air for more than a second without a reason, no wrist stays bent
- [ ] voice and face run along
- [ ] the arms are still where the raw take had them. We lifted a forearm by up to 18 cm to get it out of a coat, and the clean cloth cost us the acting. Change the cloth or the take instead

## What to report

"Finished clip: 29% still against 28% in the raw takes, no freeze, jerk 0.8 against 0.7, hand on the handle for 14 frames at under 1 cm. Looked at the strip and 12 frames at the touch. Not judged: whether it feels alive. Film is here." That is honest. "The animation looks natural now" is not.
