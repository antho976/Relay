# What a living body does, in numbers

For layers made in code, for judging takes and for placing gestures on speech. Most numbers come from studies of real people, not from games.
"Frames" are at 30 a second, so one frame is 33 ms.

## Weight and the order of parts

- **The hips start, or at least take part.** Any reach beyond the forearm, any look over the shoulder, any start of a step moves them. If the hips are still and the hand is fast, the clip was made on a chair made of nails.
- **Turning on the spot** [practice]: in standing half turns, measured from the signal, the mean start times were

| | Eyes | Head | Chest | Hips | First foot | Second foot |
|---|---|---|---|---|---|---|
| fast | 0.55 s | 0.56 | 0.57 | 0.55 | 0.67 | 0.89 |
| slow | 0.63 s | 0.67 | 0.68 | 0.66 | 0.86 | 1.29 |

  Head, chest and hips start almost **together** (within 50 ms). What separates them is speed: the head gets ahead by 9 degrees in a slow turn, 21 in a fast one. So don't type "the chest follows 300 ms later". Let all start, and let the head be faster. The feet are late: a turn with the feet moving at once looks like a turntable.
- **Finish one after the other.** Hips settle first, then chest, upper arm, forearm, hand, fingers. Two to four frames between neighbours is the usual rule of animators [practice]; we found no study behind it. Heavy things trail longer.
- **Settle.** A part that stops dead looks mechanical. It goes 2 to 5% past its goal and comes back within 4 to 8 frames. [judgement]
- **Getting ready.** A fast everyday move starts with a small one the other way, 3 to 8 frames. For a slow one it is only the weight that shifts. An enemy's blow is different: the player has to read it, so the wind-up is long on purpose (`blows-and-giants.md`). [judgement]
- **Arcs.** Hands go along curves. A straight line between two points is the sign of blended or typed poses.
- **Standing still** is slow sway plus, now and then, a change of the standing leg. We could not confirm one number for how often. Let it come from a long take. Measured on clips: hips wander 0.3 cm (a calm recorded idle) to 3 cm (a restless one). [tested]

## Eyes, head, chest

Look at something in this order:

| Where is it? | Who moves |
|---|---|
| under 15 degrees off | eyes only |
| 15 to 45 | eyes, and the head does most of the rest |
| 45 to 90 | eyes, head, and upper back takes a fifth to a third |
| over 90 | the feet come too, or the person only glances and gives up |

The limits are common craft values [judgement]. Rules that matter more:
- The eyes get there first, the head follows within a few frames and the eyes **turn back in the head** while it arrives. A head that turns with fixed eyes is a security camera.
- Never turn the head by one formula over neck and head only. Share it: for example 10% upper back, 15 + 20% neck, 55% head. The shoulders show that the person means it. [judgement]
- People who listen look at the speaker, people who speak look away while they search for words and come back at the end of the thought. Nobody stares for 6 s.
- Between two targets there is a jump, not a glide. Move the eyes in 1 to 3 frames. Blink on large jumps.
- A smoothed follow (`FInterpTo`) starts at full speed and creeps into the goal. That is the reverse of a living start. Use a critically damped spring (`FMath::CriticallyDampedSmoothing` or `UKismetMathLibrary::FloatSpringInterp`): it starts soft. [judgement]

## Blinking and breath

- Blinks a minute: 17 at rest, 26 while talking, 4.5 while reading. A blink takes 150 to 300 ms, so 5 to 9 frames, shutting faster than opening. [practice] Spread them unevenly: random gaps from 1 to 8 s with a mean that fits, never a fixed beat.
- Someone who aims, reads or hides blinks little, and then twice.
- Breath: 12 to 20 a minute at rest, so one takes 3 to 5 s. The chest wall moves 4 to 12 mm. [practice] In is shorter than out, about 40 to 60, with a rest after out. [judgement]
- What the viewer sees is not the ribs but the **shoulders and the collar**: rotate the chest bones about 0.5 to 1 degree, lift the collarbones about 0.5 to 1 degree later, and let the head stay level against it. After a sprint 30 to 40 a minute and three to four times as much, easing down over 30 to 60 s. [judgement]
- Breath stops when someone listens for a noise. In a horror game that is the strongest use of it.
- People breathe in before they speak: start the breath 300 to 500 ms before the line. [judgement]

## Gestures on words

Three parts: getting ready (hand comes up), **stroke** (the beat), rest (hold, then back).

| | |
|---|---|
| Hand starts before the word it belongs to | 644 ms on average, 94% of gestures start before it [practice] |
| Stroke starts before that word | 193 ms on average, 60% before it, SD 616 ms [practice] |
| Beats without a meaning | the furthest point of the hand falls on the pitch peak of the stressed syllable [practice] |
| Length of a stroke | about 0.4 s, SD 0.14 [practice] |
| Seen as belonging together | within about 200 ms, in lab tests [practice] |
| When it hurts | half a second late made people remember less, and the drop was sharp beyond 400 ms. Half a second early did no harm [practice] |

So: **aim for 100 to 200 ms early, never late, and don't be exact**. A cast whose hands hit every beat on the frame looks like a puppet show.

How to do it without speech-driven models:
1. Get the time of each word from the speech tool (ElevenLabs returns character times) or from forced alignment.
2. Mark **one** word per line for a gesture, and none in half the lines. A strong line needs stillness.
3. In the take find the stroke: the fastest moment of the wrist against the chest (worked out in `check()` in the script), its start where the speed passes 20% of that top.
4. Move the **clip** against the voice until the start of the stroke lies 100 to 200 ms before the word. Start the clip earlier or the voice later. Don't stretch the clip.
5. Write the sentence so that the model makes one clear gesture, not "talks".
6. A head nod or brow on a second stressed word is enough. Not every beat needs a hand.

Voice, body and face made apart will disagree. Choose the mood word once and use it in all three: the voice direction, the sentence for the body, the face.

## Hands

Text-to-motion models leave the fingers at rest. That is half of what a viewer looks at in a conversation.
- Curl differently: the little finger most, then ring, middle, index least. Steps of about 5 to 10 degrees per joint. Spread the fingers a little. Thumb never flat against the palm. [judgement]
- Left and right hand: different poses.
- Keep a library of about ten poses (rest, loose fist, fist, pointing, flat on a table, holding a spoon, holding a cup, pistol grip, gripping an edge, spread in fear). Blend to them in 4 to 8 frames, and let the fingers **start closing before** the hand arrives and finish after.
- While the hand rests, let one finger move now and then by 3 to 8 degrees. One, not all. [judgement]
- **A resting hand lies on its heel.** Lower a hand until the first finger touches and you get a spider on its tips. Put the heel down first, the wrist joint 3 to 3.5 cm above the wood. Then the fingers: close together, bent a little more from the index to the little finger. No two hands on the table alike, and a small change every 6 to 10 s. After that the same people looked relaxed. [tested]
- **Every finger against every thing on the table, in every frame, by machine.** A person saw the hand go through a glass, we had not. `ue_film` does it in the running game (`through`). [tested]
- If it must be seen up close and won't work: put a thing in the hand, put the hand on an edge, in a pocket, behind someone, or cut.

## By kind of shot

| Shot | The viewer reads | Spend the time on |
|---|---|---|
| Wide | outline, weight, speed over the ground | feet, hips, different times for different people |
| Medium, talking | shoulders, hands, head | one long take per person, gestures on words, breath |
| Close-up | eyes, brows, breath, small moves of the head | eyes and face. The body needs only breath and slow drift |
| Over the shoulder | the back and the nape of the one in front | breath and small nods of that back. A frozen shoulder spoils the shot |
| Played by the person | reaction time | the first 100 ms: movement starts at once, the body may catch up |
| Hands on a thing | contact | avoid, shorten, or hide the fingers |
