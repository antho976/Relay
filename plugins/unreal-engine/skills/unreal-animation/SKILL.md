---
name: unreal-animation
description: Character animation in Unreal 5.9 - acting without motion capture, locomotion, Anim Blueprints and C++ anim instances, blending, montages, notifies, IK, retargeting, things held in hands, two people touching, secondary motion, and how to judge movement from numbers and stills. Load for any body movement, weapon hold or animation asset, and whenever a character looks stiff, slides, pops, clips or T-poses.
---

# Movement that looks alive

Tags: [tested] measured in our test project (a third-person horror game, UE 5.9, Linux, 1440p at 30 fps on a 12 GB card), [source] read in the 5.9 source,
[docs] the maker's documentation or licence, [practice] published studies and practitioners, [judgement] our opinion.
Cutscenes, Sequencer and faces are in `unreal-cinematics`, engine runs and editor tools in `unreal-pipeline`, ability montages in `unreal-gas`.

## The tools for this

Claude shows only their names until they are loaded. Load these in one go with ToolSearch: `select:mcp__unreal__ue_anim_inspect,mcp__unreal__ue_anim_preview,mcp__unreal__ue_film,mcp__unreal__ue_play,mcp__unreal__ue_search_assets,mcp__unreal__ue_python,mcp__unreal__ue_blueprint_info`.

| Tool | What it gives you |
|---|---|
| `ue_anim_inspect` | measure a pose or clip: where hands, feet and held things are, grips, clipping, hands that should touch |
| `ue_anim_preview` | pictures of a clip at chosen times and from chosen sides, with the held thing on |
| `ue_film` | film the running game without a window: the film with sound, a still per shot, every joint in every frame, and a list of freezes, jumps and hands or feet inside things |
| `ue_play` | play the game: press keys, take pictures, read values while it runs |
| `ue_search_assets` | find assets by name, class or folder |
| `ue_python` | run Python in the editor: create, change and save assets |
| `ue_blueprint_info` | read a Blueprint's variables, functions and graphs; `compile: true` checks it |

For Anim Blueprint graphs, Control Rig and cloth the engine has agent tools of its own, in a running editor: `reference/engine-5.9.md`.

## Read the page you need

| You are about to | Read |
|---|---|
| make a move with a model, write sentences, choose, correct | `reference/acting-with-models.md` |
| place gestures on words, add gaze, breath, blinks, fingers | `reference/body-rules.md` |
| blend, write an Anim Blueprint or a C++ anim proxy, add swinging straps or cloth | `reference/engine-5.9.md` |
| build or repair walking, starts, stops, turns | `reference/locomotion.md` |
| write an anim instance, notify, montage call, weapon layers | `reference/animation-cpp.md` |
| create clips, blend spaces, sockets, retargets by Python | `reference/assets-and-python.md` |
| make a blow from key poses, or animate a giant or another big two-legged creature | `reference/blows-and-giants.md` |
| animate a creature on four legs, or anything with a tail | `reference/four-legs.md` |
| animate a gun in first person: grip, draw, aim, shots, reloads | `reference/guns-first-person.md` |
| close fingers on any thing, so that they lie on it and not in it | `scripts/grasp.py`, then `reference/guns-first-person.md`, "Grips" |
| put a thing in a hand, let two people touch, find clipping; symptom table | `reference/holding-and-contacts.md` |
| call `ue_anim_inspect`, `ue_anim_preview` | `reference/inspect-recipes.md` |
| say whether a move is good | `reference/judging-motion.md`, `scripts/motion_check.py` |

## What to expect

| Kind of move | What an agent reaches alone |
|---|---|
| Walk, idle, turn, look around, sit, pick up, point, shout | Good, from a text-to-motion model, if you leave the take alone |
| Two to ten seconds of wordless acting in a medium shot | Good with 10+ takes and a person who picks |
| Listening and talking at a table | Believable in medium shots. Weak in close-ups: hands and gaze give it away |
| Fingers closed on a thing | Good, solved on the skin: `scripts/grasp.py` [tested] |
| Fingers that gesture, things handed around, eating | Weak. Models give no fingers. Cut away, or hide the hands |
| Two people touching, fighting, being dragged | Weak. Make it from short moves and camera cuts, or license clips |
| A gun in first person | Good, built from the gun's path, without clips or a model: `reference/guns-first-person.md` [tested] |
| Weapon handling seen from outside, vaults | Use ready-made recorded clips. Models know nothing about the thing in the hand [tested] |

Two facts decide everything else.

**The stiffness mostly comes from you, not from the model.** In our test project the movement looked stiff to a person who watched it. We compared 26 finished
clips with the raw takes they came from: 21 were stiller than the middle raw take. The worst one, a person listening, had 34% of its joints at rest in the raw takes and
91% after our corrections, and the whole body stood frozen for 6.0 of 6 seconds instead of 0.1. [tested] We had slowed the clip, pinned hips and feet, and typed in the head.

**Left alone works.** We showed a person three pairs of films without saying which was which. The take as it was acted beat the corrected, looped clip for
talking and for picking something up. The new blow lost to the old one, because its fist never closed. [tested] One wrong hand outweighs a good body.

**You can't watch it.** Claude sees pictures. A pose can be right in every still and dead in motion. Measure, make pictures that show time, and let a person see a film. Never call a move good from stills.

## Choose a way

| You need | Use | Not when |
|---|---|---|
| Acting, gestures, body moves, walks | **Text-to-motion model.** NVIDIA Kimodo: runs on Linux with under 3 GB on the card if the text encoder sits on the CPU, and its licence allows sale [docs] | The hands must work on a thing |
| A blow, a wind-up, a big creature's attack, with nothing bought | **Key poses you write, movement between them by a pose-to-pose model** (NVIDIA MotionBricks, on the processor) | Calm acting: use a sentence |
| Weapons seen from outside, melee, vaults, deaths | Ready-made clips (Epic's for Unreal projects, Fab). Read each licence | One clip would be seen twice in a scene |
| Breath, gaze, blinking, recoil, sway, leaning into a turn | **Procedural, added on top at run time**, never baked into a clip | As the only motion of a body |
| Hand on a handle, foot on a step | The take, then IK in the last 5 to 15 cm | The hand is further away: pick another take |
| Doors, levers, props, a camera | Keys typed in code | People. Arms moved by typed keys alone were rejected every time [tested] |
| Cloth ends, straps, hair, pouches | RigidBody node (`reference/engine-5.9.md`) | A hero coat in a close-up: Chaos Cloth |

Models, licences and sentences: `reference/acting-with-models.md`.

## The steps that work

1. **Write the scene, then one long performance per person.** Not "listen", "nod", "talk" as three clips, but the whole half minute as a chain of sentences.
2. **One behaviour per sentence, two at most**, starting with "A person". [docs] "Sits on the bed, opens a small box, closes it and holds it to the chest" is four. The model drops some and hurries the rest.
3. **Pin as little as you can.** A pinned frame that the model wouldn't have passed through becomes a jolt: in our seated takes the body turned 3 to 5 times faster at each pinned frame than between them. [tested] Generate free first. Then shift the whole take so that the hips meet the chair.
4. **Make 10 to 30 takes. Sort by numbers, choose by eye.** Throw out what jolts, slides or leaves the floor. Show the best three to a person, side by side.
5. **Correct a little.** One constant offset for the whole clip is free. A change in the last 5 to 15 cm before a touch, eased over 8 to 15 frames, is fine. No pinned hips, no typed-in head, back or hands across a whole clip, no reversing, no stretching beyond about a fifth.
6. **Compare with the raw take.** If the finished clip is stiller, the correction was wrong. Go back to step 4.
7. **Add fingers, eyes, breath** on top, each on its own clock (`reference/body-rules.md`).
8. **Blend with dead blending, not cross-fades.** Put contacts after the blend (`reference/engine-5.9.md`).
9. **Film it in its scene**, with the real camera, light, voice and the thing in the hand. Measure, look, hand over the film.

## Why it looks stiff, in the order to check

1. **Nothing moves.** A held pose with a slow nod. A living body never stops: breath, weight, gaze.
2. **Hips nailed down.** The head and arms act on a frozen pelvis. In life the weight goes first, even in a chair.
3. **All parts start and stop in the same frame.** Looks like a puppet. Hips, chest, arm and hand should finish one after the other.
4. **Both arms do the same thing.** Twins. Let one lead, be lower, be late, or do nothing.
5. **Even timing.** Every move takes the same second. Mix fast moves and long rests.
6. **The same clip again.** People see the second time of a gesture. We had one talking gesture on 18 lines. [tested]
7. **The gesture misses the word.**
8. **Head turns alone**, eyes fixed in it, shoulders square.
9. **Mitten hands.** All fingers curled the same amount.
10. **Cross-fades.** Halfway between two clips the body is in a pose nobody acted, and the feet slide.

## Numbers

| | |
|---|---|
| Gesture and speech | the hand starts about 640 ms before the word it belongs to, the stroke about 190 ms before, with a huge spread (SD about 600 ms) [practice] |
| Late gestures | more than 400 ms late clearly hurts; early is harmless [practice] |
| Turning on the spot | eyes, head, chest and hips all start within about 50 ms; the first foot 120 to 200 ms later, the other 340 to 630 ms. Head ahead of the chest by 9 degrees (slow) to 21 (fast) [practice] |
| Blinks per minute | 17 at rest, 26 talking, 4.5 reading; 150 to 300 ms each [practice] |
| Breath at rest | 12 to 20 a minute, chest moves 4 to 12 mm [practice] |
| Foot slide people notice | under 21 mm in most cases, less when sideways [practice] |
| Blend | 0.2 s is normal, above 0.5 s dead blending drifts into odd poses; 1 s is too long [practice], [judgement] |
| Model clip | 10 s a sentence at most, fewer than 20 pinned frames of each kind [docs] |
| Change of tempo | within a fifth of the acted speed [tested] |

## Mistakes and how to notice them

- **You report "natural movement" because the stills look right.** Run `scripts/motion_check.py` and say what it can't tell.
- **A loop of a few good seconds.** The seam is clean and the person still looks like a machine by the third round. Loop nothing that lasts over 10 s on screen. Chain takes.
- **A tiny bit of acting, played there and back.** Our listening clip was 0.2 s of acting spread over 6 s. The check for it is the time map: slowest local speed, any backwards part.
- **Fixing a hand snaps it.** Third difference of the hand went from 2.4 to 31 cm per frame cubed in one clip. Look at `jerk_at`. [tested]
- **Feet glued by IK all the time.** Knees pop and the hips freeze. Let a foot go when it lifts.
- **Noise added to hide stiffness.** Random jitter looks like fever. Add breath and shifts of weight, not noise.
- **Tuning blend times for days.** If the clip is dead, no blend helps. Check the clip alone first.
- **Judging at the wrong size.** Look at it as big as the player sees it.
- **Works in the editor, crashes when packaged.** A Blueprint-only node in a C++ graph (`reference/engine-5.9.md`).
- **The montage does nothing.** No Slot node with that name. `Montage_Play` returns a length all the same.
- **Handing graph work to a person.** Anim graphs, blend spaces, sockets, control rigs and retargeting can all be made by script or toolset now. Only montage sections need a few lines of editor C++.

## Checklist

By a machine. The script needs Python 3 with numpy (Pillow for the picture), no editor; its first lines describe the JSON it reads, and `export_from_editor()` in it writes that from an AnimSequence:
`python3 scripts/motion_check.py finished.json --before takes*.json --strip strip.png`
- [ ] `still_%` not more than 1.3 times that of the raw takes (ignore differences under 5 points)
- [ ] `freeze_s` under 1 s for anyone awake on screen (a calm recorded idle had 3.7 s, so idles may pass after a look)
- [ ] `hips_cm` above 0.2 seated, above 0.3 standing (a calm recorded idle has 0.33); a value near 0 means you nailed them
- [ ] `jerk_max` not more than 3 times that of the raw takes; hits excepted
- [ ] `creep_cm` under 2
- [ ] a pinned frame is at most 1.5 times as fast as the rest (`pins()`)
- [ ] no clip plays twice in a scene; no part plays backwards; tempo within a fifth
- [ ] `ue_anim_inspect` passes with the real things in the hands, the partner and the touches (grip under 3 to 5 cm, no clipping)
- [ ] in the running game: planted foot under 2 cm of slide, no pop when a key is let go in any phase
- [ ] C++ builds, Anim Blueprint compiles without thread warnings, the packaged game plays it

By looking at pictures (`reference/judging-motion.md`):
- [ ] the strip shows slanted steps, no black band, no white wall
- [ ] the trail of the hand is an arc, dots far apart in the middle and close at the ends
- [ ] left and right arm differ in outline
- [ ] the frame 190 ms before the stressed word shows the hand leaving its top position
- [ ] fingers differ from each other, the thing sits in the palm in every frame

By a person, with a film at real speed and sound:
- [ ] "Would you believe someone lives in there?" If they say stiff, ask at which second.
