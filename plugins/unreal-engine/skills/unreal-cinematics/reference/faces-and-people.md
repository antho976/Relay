# Faces that talk, eyes, hair, clothes, more people

Finished, dressed adult characters only. Tags as in SKILL.md.

## What runs where

| Way to get a face moving | Linux | Use it |
|---|---|---|
| Speech to face, offline, from a sound file (plugin MetaHuman, "MetaHuman Animator") | Yes, also in an editor without a screen [tested] | Default for every line |
| The same asset with `Realtime Audio` on | Yes [source] | Not for scenes. It is still an offline step, and gives no head movement [docs] |
| Solver inside the running game (plugin StreamingADA, hidden, beta) | The plugin has a runtime module and runs its models on the processor [source]. Not tried | Only for lines that don't exist before play |
| Filming a performer | | Not covered here. These skills are for work without any kind of motion capture |

MetaHuman Animator lists Win64, Linux and Mac and is not marked beta. MetaHuman Creator (plugin MetaHumanCharacter) is beta. MetaHumanCrowd is experimental. [source: .uplugin files]

## From a voice file to a face

1. Clean voice, mono or let it mix down. No room, no music. One file per line.
2. Choose the mood by hand for each line. Auto is the fallback.
3. Solve, export an animation on the face skeleton, delete the work asset.
4. Play the face clip and the sound from the same clock.

```python
# In the editor's Python. Works without a screen.
import sys, unreal
sys.path.insert(0, unreal.Paths.convert_relative_path_to_full(unreal.Paths.engine_plugins_dir())
                + "MetaHuman/MetaHumanAnimator/Content/Python")
import process_audio_performance as pap
from process_performance import process_shot

# 5.9.0: the engine's own table of moods uses names that its enum does not have (HAPPY, SAD).
M = unreal.AudioDrivenAnimationMood
NAMES = {"Auto": "AUTO_DETECT", "Neutral": "NEUTRAL", "Sad": "SADNESS", "Happy": "HAPPINESS", "Fear": "FEAR",
         "Anger": "ANGER", "Surprise": "SURPRISE", "Disgust": "DISGUST"}
pap.convert_mood = lambda m: getattr(M, NAMES[m])

def face(sound, folder, name, mood="Auto", strength=0.6, skeleton="/Game/Characters/Face/Face_Archetype_Skeleton"):
    work = pap.create_performance_asset(sound, folder, asset_name="Work", mood=mood, mood_intensity=strength,
                                        head_movement_mode="ControlRig")
    process_shot(work)
    s = unreal.MetaHumanPerformanceExportAnimationSettings()
    s.show_export_dialog, s.package_path, s.asset_name = False, folder, name
    s.target_skeleton_or_skeletal_mesh = unreal.load_asset(skeleton)
    s.enable_head_movement = True
    s.export_range = unreal.PerformanceExportRange.PROCESSING_RANGE
    anim = unreal.MetaHumanPerformanceExportUtils.export_animation_sequence(work, s)
    unreal.EditorAssetLibrary.delete_asset(folder + "/Work")
    return anim
```

We made every line of our opening this way, including the fix for the mood names. [tested]

**Moods in 5.9:** Happiness, Sadness, Disgust, Anger, Surprise, Fear, Confidence, Excitement, Boredom, Playfulness, Confusion, Neutral, AutoDetect, with a strength from 0 to 1. Strength does nothing for Neutral. [source: SpeechAnimationSolverTypes.h] The editor and Epic's page show other labels (Happy, Sad, Excited), and the helper script only knows eight of them.

How to choose [judgement]:
- Pick what the person hides, not what the words say. Fear at 0.3 under a calm line beats Anger at 1.
- 0.3 to 0.6 for normal talk in a close-up, 0.8 and up for shouting seen from far.
- One mood per line. If the mood turns inside a line, solve it twice and blend where the voice breathes.
- `MOUTH_ONLY` exists if you want to act the brows and eyes yourself. [source] Use it for the two or three lines that carry the scene.

**What sound can't give:** where the person looks, the beat before they answer, a swallow, a smile that stops. Add those as your own small curves. Keep the resting face alive under the line: we leave about 20% of the resting mood in while someone talks, so the face doesn't drop to blank when the sound ends. [tested]

Upper face matters most when the feeling is fear, sadness, disgust or surprise. Studies found faces without brow and lid movement eerier in exactly those. Anger and happiness suffered less. [practice: Tinwell 2010 and later, mostly one lab] For those lines look at the brows in a full-size still at the loudest word and at the last word. If both look the same, add a curve.

### Take the held pose out

The speech model gets the mouth right and then holds the rest. In one line it kept the brows up at 0.98 of 1 from the first word to the last, in the next at 0.8, and tilted the head 5 to 8 degrees until the line ended. That is what looks uncanny, not the mouth. [tested]

1. Measure every curve: its average and its range over the line. `python3 -B scripts/face_check.py` does it on the `joints.json` of `ue_film`, or on curves you export. It names what is held and where a smile stops at the mouth.
2. Take the line's **average** out of brows, lids and head tilt. Keep the movement around it.
3. Lower the widest mouths by up to 30%.
4. **A smile is half in the eyes.** Cheeks and lower lids follow the corners of the mouth, the inner brows must not stay up, and the lips cover more of the teeth. With that a grimace became a warm smile. [tested]

**The parts of a person have to be equally good.** We made a body livelier, and the same face looked worse than before. Improve face, eyes and body together, and show them together. [tested]

## Eyes

Make the engine's speech clip drop its own look and blink curves (`eyeLook*`, `eyeBlink*`) and drive both yourself. Otherwise two systems fight and eyes slide off the partner. [tested]

Start values that looked right in close-ups [tested], with studies beside them:

| Thing | Value | Studies |
|---|---|---|
| Blink | closes in 0.07 s, stays to 0.10, opens over 0.13 s more | |
| Time between blinks | 2.2 to 6 s, afraid 1.2 to 3 s, 18% double | 26 a minute when talking, 17 at rest, 4 to 5 reading [practice: Bentivoglio, 150 people] |
| Small eye jumps while looking at someone | every 0.35 to 1.4 s, very small | Naughty Dog adds them on top of the aim to show thought [practice] |
| Lids follow the eyes down | about 45% of the way | |

So a talker should blink about every 2.3 s on average, and a person who reads or hunts for a detail hardly at all. A long wait without a blink reads as threat. Use it once.

**Who looks at whom.** In talk people look at each other's faces about half the time (46 to 60% in two studies), in short pieces of about 2.2 s. [practice] Many look away when they start to speak and back when they finish. Studies don't all agree on that. For scenes:
- Speaker: away on the first words, back on the important word, hold at the end.
- Listener: on the speaker's face, then down or away when it hurts.
- Never both locked on each other for a whole line, unless it is a threat or love.
- Eyes jump, they don't glide. 2 to 4 frames. Head follows 0.1 to 0.2 s later and goes only part of the way, shoulders after that. [judgement] Heads that turn by formula above shoulders that don't move are one of our known faults. [tested]
- Blink on big turns of the gaze.

Cutting tip: Murch cuts just before a blink, when the thought ends. [practice]

## Voice, face and body that fit together

Made apart, they drift apart. Cheapest fixes first [judgement]:
1. List the strong words with their times (forced alignment, or the peaks of loudness).
2. Put one gesture on one strong word per line. Its stroke starts 0.2 to 0.5 s before that word. In conversation data 72% of strokes came first, by 0.45 s on average. [practice: ter Bekke and others]
3. Small nod or lift of the chest on the other strong words, 1 to 3 degrees.
4. Breathe in before a line: chest up over 0.4 s, lips part.
5. Hands rest the remaining time. Two good gestures in a minute beat a loop.

Don't stretch one gesture clip over every line. The person will see it by the third. [tested]

## Detail levels that don't jump

A MetaHuman is body, face, clothes and several hair parts, and each picks its own detail level. `ULODSyncComponent` makes them agree. Parts are `Drive`, `Passive` or `Disabled`. Among the drivers, the last one in the list wins if it can be seen. [source: LODSyncComponent.h] Epic's default is 8 levels. [docs]

- Body and face `Drive`, clothes and hair `Passive`. [tested]
- If hair or body has fewer levels than the face, map them with `CustomLODMapping`.
- Close-up: `ForcedLOD = 0` for the one or two people in the shot, set before the cut, and back to -1 after the scene.
- People at the back: force a lower level for the whole scene so it can't change in view.
- Check at the cut: strip of the first four frames, crop on the hairline.

## Hair

- **Strands** for heads in close-up. A head that fills the picture cost us up to 16 ms at 1440p. [tested] Dynamic resolution hides that by lowering sharpness, so read the resolution and not only the frame rate.
- **Cards** for everyone else. `SetUseCards(true)` per groom, or `r.HairStrands.UseCardsInsteadOfStrands 1` for all. Epic speaks of 20 to 30% better speed in typical scenes. [docs] MetaHuman hair is strands at level 0 and cards below by default. [docs]
- Cost levers named by Epic: bigger voxels (`r.HairStrands.Voxelization.VoxelSizeInPixel`, 0.3), cheaper sky light (`r.HairStrands.SkyLighting.IntegrationType 2`), no hair occlusion (`r.HairStrands.SkyAO 0`), fewer curves in the asset. [docs]
- Jagged shadow edge of hair on a face: `r.HairStrands.Voxelization.Raymarching.SteppingScale.Shadow 0.4` cleaned it for us. [tested]
- Hair gone for one frame now and then on Vulkan: 5 of 8000 frames, none with `r.RDG.AsyncCompute=0`. [tested]
- White glints along a parting stayed after we tried twelve settings. Bias, step size, sky light and shadow samples did nothing. [tested] Frame and light around it: no hard light from above and behind.
- When you teleport a person, hair that simulates resets once the jump is over `TeleportDistance`, 50 cm by default. [source: GroomAssetPhysics.h] For shorter jumps call `ResetSimulation()` on the groom.
- Short hair, tied hair, a hat or a hood saves more than any setting. [judgement]

## Clothes

- Skin pokes through cloth when both move. Hide the covered parts of the body mesh under finished clothes.
- Resizable MetaHuman outfits exist (plugin ChaosOutfitAsset, beta). The right size is picked from the body's measurements. [docs] Resizing makes a new asset in the editor, so it can't happen in the running game, and users report losing cloth simulation on export. [practice: Epic forum, 5.8]
- Test in the poses of the scene, not in the A-pose: seated, arms up, head turned 60 degrees, leaning. Look at neck, armpits, cuffs, waist and knees at full size.
- If cloth still clips in one shot, fix that shot: a scarf, a strap, another angle.

## Helmets, hoods and masks

A covered face needs no lips, no brows and no hair. Use it for everyone who isn't a main person.
- Keep the eyes visible if they must feel alive, with your own eye driver and a small light.
- A mask is a shell over the face mesh. Close it at the back and the chin: the camera will find the gap. [tested]
- Put hair away under a helmet (hide the groom) instead of hoping it doesn't poke through.
- Muffle the voice and drop the face clip. A slight head bob on loud words is enough.

## Several people from few assets

1. One finished, dressed person as the base, with clothes split into material zones.
2. Recolour by zone through material parameters, add dirt, badges, sleeves up, a bag.
3. Covered faces for most. For bare faces use other MetaHumans with cards for hair.
4. Change height by 3 to 5% on the whole actor and change the stance clip. Silhouette tells people apart before colour does.
5. Give each another start time and 5% other speed in the same idle.
6. Pin their detail level. Share one pose between body and clothes with a leader pose component.
7. Never two with the same face in one shot.

`MetaHumanGenerator`, the agent toolset, can make the base: `create`, then body shape (masculine or feminine, fat, muscle, height), skin tone and eye colour. It does not shape faces, choose hair or dress anyone. [source] For a real crowd look at MetaHumanCrowd, which is experimental and needs Mass. [source]
