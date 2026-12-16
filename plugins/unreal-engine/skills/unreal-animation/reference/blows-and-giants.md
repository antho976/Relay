# Blows from key poses, and big creatures on two legs

How we made attacks with no bought clips and no recording. Tags as in SKILL.md.

## A blow

A sentence gives no say over where a fist lands or how long the warning lasts. Write the poses, let a pose-to-pose model move between them.

**NVIDIA MotionBricks**: code Apache-2.0, weights under NVIDIA's Open Model License (read it again before you ship) [docs]. It takes the last four poses and one to four poses to arrive at, and invents weight, steps and delays. It runs on the processor with onnxruntime, 18 to 58 frames a stretch; chain stretches for longer moves. [tested]

Six poses were enough for a whole attack: [tested]

| Pose | What it is for | At 30 a second, person |
|---|---|---|
| warn | weight goes back, the arm goes where it can be seen | 29 frames |
| hang | stays there, still drifting a little | 15 |
| step | the foot lands and the hips turn. **The arm is still behind** | 12 |
| hit | the arm arrives last | 4 to 6 |
| low, or past the middle | the weight carries on. The player's opening | 14 |
| up | back to standing, on new foot places | 41 |

- Write a pose as places (hips, feet, hands, where he looks) plus turns of hips and chest, and solve the limbs by IK. Read out which limb came up short.
- The model gives every stretch about the same pace. Retime afterwards with one smooth, monotone curve: only the blow is hurried. This is for blows only. Acting keeps its own time.
- **Fingers don't survive the model.** It has none, so the fist you wrote in the pose is gone afterwards and the idle hand comes back: an open hand, waving. Close the hand again on the finished clip, with keys: closed before the top, closed through the hit, opening late. [tested]
- **Look at the wrist.** Ours was bent by 60 degrees at the top. Above about 22 degrees we now keep a fifth of the rest, softened over two frames. [tested]
- Count degrees per frame for each hand and elbow. Over 35 in one frame, outside the hit itself, is a flip.

## A giant

A creature with two arms and two legs can keep a person's bone **names**. Then everything made for people plays on him, models included. [tested] Four legs need another way: `four-legs.md`.

1. **Skeleton:** a person's, with other lengths: ours has legs 1.7 times as long, a back of 2.5 to 2.9 and arms of 3.1 to 3.7. The head low and in front of the shoulders. Short legs, long arms and a small head say "big" more than size does.
2. **Clip:** keep the turns, take his own lengths, carry the hips by the ratio of the legs, then put the feet by IK where the person's went times that ratio, a little wider.
3. **Tempo:** slower by about the square root of the size. Twice a person's height: 1.4 to 1.45 times. Let only the fast part of a blow keep more speed, or it floats.
4. **Times to read and to use:** hang 0.7 s at the top, stay down 1 s after the hit. The person who watched it said it looks really good. [tested]
5. **Contact:** long arms miss the ground. Bring the fist there at the hit with a correction shared by hips, back, collarbone and arm, hold it while he is down.
6. **Camera:** low, behind the person he faces, and shake on the frame of the hit, gone in half a second. Without a person beside him nobody sees how big he is.

Make him grey first and get the movement liked. Skin comes after. A grey body can be grown from simple muscle shapes round the bones, joined into one surface, with the weights taken from the same shapes.

## The floor, on a big body

Checks on joints passed while the creature hovered, knelt 12 cm into the ground and dug his toes in by 14 to 25 cm. [tested] On a body this size every one of those shows.

- **Measure the skin, not the joints.** Skin the mesh in every frame and take the lowest point of each foot, shin, thigh and leaning hand. Ours at rest is 0.2 cm; we now allow 2.5 cm under. Also count the frames in which nothing of him touches the floor: in a walk or a blow that must be 0.
- **Toes** point into the ground as soon as the heel lifts. Bend the toe bone flat while the ball of the foot is near the floor.
- **A knee or shin under the floor:** raise the hips by that much, spread over about 13 frames, then solve the feet again so that they stay put.
- **A foot that drags while he gets up:** stand, one lifted step, stand. Sum up the way each foot slides while it is down; ours went from 74 to 216 cm a move to under 7.
- **Two steps never overlap.** Pushed back by a hit, both his feet were in the air for 10 frames. Give the steps their moments: one foot, then the other. Pressing the second foot down instead only turns the hover into a slide.
- **A hand that leans on the floor** is pinned to the point where it lands, from the frame it lands. Pinned earlier, it jumps.
- **Walks from a model:** count the footsteps of left and right, they must take turns. Kimodo 1.2 gives six contact columns (heel, toe, toe tip, for each foot), not four. Read as four, one foot is planted at the other one's steps and drags along; our takes went from 300 to 7 cm of slide when that was fixed. [tested]

## More moves

The same key poses made a sideways swing, a hit reaction and noticing someone. For noticing: the head comes round first, the body follows, he leans down to look, draws breath, then roars with his arms wide. A person's acted roar puts both hands beside the mouth, and arms this long then hide the face. Walks and charges came from a sentence and kept their own movement. The person who asked for him watched all six in a film and called them perfect; only the body itself still needs work. [tested]

Not solved here: fat and muscle that swing after a step, and faces.
