---
name: unreal-cinematics
description: Cutscenes, Sequencer and acted scenes in Unreal 5.9. Load before planning or changing a scene with a directed camera, a Level Sequence, people who talk, MetaHuman faces, hair or clothes, light on a face, or a hand-over between scene and player. Also load before filming a game off-screen, when the first frame after a cut is black, smeared or flickers, when skin looks like wax, and before telling the person that a scene is done.
---

# Scenes, cameras and faces

Tags: [tested] measured or seen in our test project (a horror-action opening of 4.5 minutes, 1440p at 30 fps on a 12 GB card, Linux). [source] read in the 5.9 engine source. [docs] Epic. [practice] studios, editors, studies. [judgement] our opinion, not proved.
Story, dialogue data and subtitle wording are in `unreal-narrative`. Body movement is in `unreal-animation`, rooms and general light in `unreal-world`, hair and light budgets in `unreal-performance`, starting the engine off-screen in `unreal-pipeline`.

| Read | Before |
|---|---|
| `reference/directing.md` | Writing a shot table: cuts, lenses, line, handheld, hand-over to play |
| `reference/faces-and-people.md` | Making a face talk, eyes, hair, clothes, extras |
| `reference/light-on-people.md` | Lighting a face, a hand, glass |
| `reference/cuts-and-filming.md` | Writing the camera code, filming, reviewing |
| `reference/level-sequences.md` | Building a Level Sequence, playing it from C++, skipping it |

| Script | What it answers (`python3 -B scripts/...`, `--help` says the rest) |
|---|---|
| `cutcheck.py` | which cuts begin or end on a wrong frame |
| `film_look.py` | after `ue_film`: `at` which joint of whom is at this spot in this second (a mark from `ask.review`), `trail` the path of hands and head, `clip` the movement for `motion_check.py`, `face` the face curves |
| `face_check.py` | what a face holds through a whole line, and whether a smile reaches the eyes |

## The tools for this

Claude shows only their names until they are loaded. Load these in one go with ToolSearch: `select:mcp__unreal__ue_film,mcp__unreal__ue_screenshot,mcp__unreal__ue_play,mcp__unreal__ue_anim_inspect,mcp__unreal__ue_anim_preview,mcp__unreal__ue_level_actors,mcp__unreal__ue_python`.

| Tool | What it gives you |
|---|---|
| `ue_film` | film the running game without a window: the film with sound, a still per shot, every joint in every frame, and a list of freezes, jumps and hands or feet inside things |
| `ue_screenshot` | a picture from any place in the level |
| `ue_play` | play the game: press keys, take pictures, read values while it runs |
| `ue_anim_inspect` | measure a pose or clip: where hands, feet and held things are, grips, clipping, hands that should touch |
| `ue_anim_preview` | pictures of a clip at chosen times and from chosen sides, with the held thing on |
| `ue_level_actors` | what stands in the open level, and where |
| `ue_python` | run Python in the editor: create, change and save assets |

## What good looks like

A good scene makes you watch the people, not the camera. Each shot shows one thing. Each cut has a reason: someone speaks, someone looks, something happens. Faces are lit from a place you could point at. Eyes catch a light. Somebody reacts before the next line.

**What agents reach alone.** Coverage with correct cuts, clean first frames, film-like lenses and focus, good light on a face, lips that match the voice, believable blinks and glances, subtitles on time. All of it can be checked with numbers or stills.

**What stays weak.** [tested]
- Bodies that talk. Voice, face and body are made apart, so hands don't land on words. One talking gesture stretched over 18 long lines was our worst case.
- Two people touching, and hands doing fine work in a wide shot.
- Faces made from sound get the mouth right. Brows and lids are thinner, and that hurts: too little upper-face movement makes a character more eerie when it shows fear, sadness, disgust or surprise. [practice: Tinwell, one research group]
- Rhythm. An agent can measure shot length. It can't feel it. Ask the person.

So write scenes that don't need the weak parts: two people at a table, a person who listens, hands close up, one act per shot. [judgement]

## Choose a way

| The scene | Use | Why |
|---|---|---|
| Talking, short acted beats, anything that starts or ends in play | **C++ director with a shot table** (default) | Text an agent can read, compare and repair. Line lengths set the timing. Can jump to any second. No binary file |
| One exact hand contact, a fight move, layered clips on a timeline | **Level Sequence** for that beat, started from the same code | Keys, Control Rig and the Anim Mixer live there |
| A trailer rendered slower than real time | **Level Sequence + Movie Render Graph** | Warm-up frames, many samples. It can't film a scene that only exists in code |
| Story told while the player walks | **No camera at all** | Keep control with the player. Place light, sound and people |

Both roads need the same care at a cut. Sequencer announces its own hard cuts to the renderer. Your C++ has to do it. [source: MovieSceneCameraCutGameHandler.cpp]

Faces from sound: the engine's speech-to-face model, offline, in the off-screen editor. It runs on Linux. [tested] Hair: strands on the one or two heads in close-up, cards on everyone else.

## Steps that work

**1. Write the scene as a table before any code.** One row per shot: who speaks, what we see, why we cut here, size, where the light comes from, what could go wrong. If a row has no reason to exist, delete it.

**2. Fix the line.** Draw a line through the two people. All cameras stay on one side. Her looking right means he looks left. Compute it (recipe in `reference/directing.md`).

**3. Cover a talk with few angles.** One wide, one over each shoulder, one close on each. Go closer as it gets worse, not at random. Return to the wide when someone moves.

**4. Record or generate the voice first, then time everything from it.** Cut to the speaker just before the line. Our cuts sit 0.22 s before it. [tested] Cut to the listener on the word that hurts, and let the line run on over the listener's face.

**5. Warm the next shot.** Before the cut: people in place and posed, lights on, textures streamed. On the cut: announce it, set pose and level of detail at once, put focus on the new face. Code in `reference/cuts-and-filming.md`.

**6. Light each face.** Key from a lamp that exists in the room, fill 2 to 3 stops under it, a thin edge from behind if hair melts into the dark. Then look at the full-size frame: red channel not clipped, a light in each eye. Numbers in `reference/light-on-people.md`.

**7. Give the eyes and the head something to do.** Where each person looks is a track of its own, as important as the lines. Turn eyes, then head, then shoulders.

**8. Film off-screen with sound, at fixed time step: `ue_film`.** Never judge from a capture of one viewport.

**9. Review in this order:** `python3 scripts/cutcheck.py film.mp4 strips/` (needs ffmpeg and numpy, lists cuts whose first or last frame looks wrong and writes a strip of each), one full-size frame per shot, full-size crops of faces, hands, necks and cuffs, then subtitles against voice. Then ask the person one question about feel: `ask.review` shows them the film, and they can mark a spot. `film_look.py at` turns that mark into "right hand, 4 cm from the glass".

## Numbers

| Thing | Value | Sure |
|---|---|---|
| Shot length in popular films now | about 4 s on average | [practice: Cornell] |
| Our opening, shooting and talking mixed | median 2.4 s, mean 2.8 s, 94 cuts in 266 s | [tested] |
| Horror against action, mean shot | 15.7 s against 4 s in one database. Means are skewed by long takes; a film scholar warns against using them as pace | [practice: Follows; Redfern disagrees with the measure] |
| Close shots against shots with a small face | up to 3 s shorter | [practice: Cutting and Armstrong] |
| Cuts viewers don't notice | 32% when cut on movement, 25% within a scene, 11% on a look | [practice: Smith and Henderson 2008] |
| Lens for a close-up, Super 35 sensor (24.9 mm) | 50 to 75 mm, which is 28 to 19 degrees | [judgement] |
| Sharp zone of a close-up at f/2.8 | about 12 cm, whatever the lens | computed |
| Handheld noise | three layers: 0.1-0.5, 0.8-1.5 and 3-4 Hz, mostly rotation | [docs: Unity Cinemachine] |
| Blinks per minute | talking 26, resting 17, reading 4 to 5 | [practice: Bentivoglio 1997] |
| A gesture starts before its word | by 0.2 to 0.5 s | [practice: ter Bekke, Donnellan] |
| Subtitle | at least 0.83 s, at most 7 s, 42 characters a line, 2 frames between two | [practice: Netflix] |
| Hair on a head that fills the picture | up to 16 ms at 1440p on our card | [tested] |
| Lumen light after a change | history of about 10 frames for bounce light | [source: LumenScreenProbeGather.cpp] |

## The engine's own tools for agents

5.9 ships experimental toolsets that an agent calls through the engine's MCP server. We read them and have not tried them, so all of this is [source].

- **Look:** `SceneCaptureToolset` has `CaptureEditorViewport`, `CaptureGameViewport` (1024 px by default), `Capture`, `RecordViewport`. Fine for framing. `Capture` has no frame history, so it says nothing about first frames. Recordings have no sound as far as we could see.
- **Read a film:** `MediaToolset` has `GetVideoInfo`, `SkimVideo` (12 frames, 512 px) and `SampleFrames` (8 by default, up to 30, 1024 px). On Linux it calls ffmpeg. Good for finding the place, too small to judge hands.
- **Build a sequence:** `AnimationAssistantToolset` carries agent skills for cameras, keys, bindings, Control Rig and events. `SequencerAnimMixerToolset` adds one for layered clips.
- **Render:** `MovieRenderPipelineToolset` holds two skills and no buttons. You drive it with Python.
- **People:** `MetaHumanGenerator` creates a character and sets body shape, skin tone and eye colour. No face shaping, hair or clothes.

Exact names, steps and traps are in `reference/level-sequences.md`. `ue_screenshot`, `ue_play`, `ue_log` and `ue_python` do the same jobs through the other bridge, see `unreal-pipeline`.

## Mistakes and how to notice them

| What you see | Cause | Do |
|---|---|---|
| First frame smeared or doubled | The cut was not announced. The engine's own guess needs a turn over 75 degrees or 100 m, and even then TSR keeps its history [source] | `SetGameCameraCutThisFrame()` in the same frame as the jump |
| First frame black or dark | The light came on with the cut. A light at intensity 0 is not in the scene at all [source: LightComponent.cpp] | On a quarter of a second earlier |
| **Last** frame dark | The light was faded out before the cut. We had two such frames. "Black at the cut" in the notes did not say which side [tested] | A light made for one shot goes out exactly **on** the cut, in the frame in which the camera jumps |
| First frame in the old pose, hair jumps | Clip blends in, or body and hair pick detail levels apart | Start without blend, refresh the pose, LODSync |
| Skin like wax | One colour channel is clipped. In our close-up 85% of the cheek had red at 250 or more while brightness never passed 216 of 255 [tested] | Less saturated key, less exposure |
| Dead eyes | Nothing reflects in them, or no small eye movements | A catch light, eye darts |
| Bright hair, light inside a mouth | Lamp without shadows shines through the head [tested] | Shadows on, light within its reach |
| Glass or a clear bottle disappears | Glass only shows what it reflects and bends | Something bright behind its edge, a label, liquid |
| Everyone waits for their turn to speak | Every line starts after the last one ended | Overlap, cut to listeners |
| After a skip the story is stuck | `GoToEndAndStop` fires `OnStop`, never `OnFinished` [source: MovieSceneSequencePlayer.cpp] | Bind both, run the end code once |
| A clip in Sequencer does nothing | The mesh has an Animation Blueprint without the Slot node, or the skeleton differs | Add the slot, compare skeletons |
| Camera floats like a drone | One slow layer of noise | Add the two faster layers, small |
| It looks fine on the contact sheet | Pictures too small. A bottle with a floating cap passed this way [tested] | Full size |

## Checklist

Machine:
- [ ] The film was made after a build that succeeded.
- [ ] `cutcheck.py`: every flagged cut was looked at and is an explosion, a fade, or fixed.
- [ ] All cameras of a talk are on one side of the line (dot product test).
- [ ] No cut jumps less than 30 degrees on the same person at the same size.
- [ ] Skin: under 5% of face pixels have any channel at 250 or more. [judgement: our limit]
- [ ] Subtitles appear within 2 frames of the voice and don't end just after a cut.
- [ ] Voice file, face clip and subtitle have the same length, within 0.1 s. [judgement: our limit]
- [ ] Skipping the scene leaves the game in the same state as watching it.

Eyes on a full-size picture:
- [ ] First, middle and last frame of every shot.
- [ ] A light in each eye that should look alive.
- [ ] Neck, cuffs, fingers against objects, feet on the floor.
- [ ] You can say in one sentence what each shot shows.

The person:
- [ ] Movement, fear, rhythm and voice are called done only when they have watched it.
