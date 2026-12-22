# Guns in first person

How we made a pistol with draw, aim, shots, running and two reloads, with no bought clips, no recording and no motion model. The person who asked for it watched the film and liked it. [tested] Tags as in SKILL.md.
Seen in a film and in stills, and its main keys tried with simulated presses. Not tried: other guns, interrupted reloads, an Anim Blueprint, the packaged game, its cost. Recoil as a game rule (patterns, spread): `unreal-gameplay`, `builds-and-loot.md`.

## The order that works

A motion model knows nothing about a thing in the hand, and typed arm poses look wrong. So don't animate arms. **Animate the gun; the hands belong to the gun, and the arms follow the hands.**

1. **Solve the grips** on the real hand and the real gun: `scripts/grasp.py`, about half a minute each.
2. **Write the path of the gun** as the eye sees it: places ahead, right, up in cm from the eye, and yaw, pitch, roll.
3. **Tie each hand to what it holds** at every moment: the gun, the magazine, the slide. Between two holds it travels on a curve.
4. **Solve the arms last**, two bones, elbow where the wrist bends least.
5. **Look through his eyes** at a picture every 0.1 s, before any engine work. Judging from the side is useless here: only this one view is ever seen.
6. Put clips, curves and code into the game, film it, let a person watch it at full speed.

The gun needs its moving parts as meshes of their own: frame, slide or bolt, magazine, trigger, hammer.

## Grips

`grasp.py` moves wrist and 21 finger angles until the skin lies on the surface. Export hand and gun with its two editor functions, write a recipe, read the numbers, **look at the picture**.

- **Start with an open hand and lead the fingers round.** Pin the second segment in front of the handle and the tip on the far side. Otherwise fingers stop behind the handle or end inside it. [tested]
- Let "don't go through" cost little at first and much at the end. Costly from the start: the fingers never get round. Cheap to the end: they cut through. The script does it. [tested]
- The second hand closes over the **first hand**, not over the gun alone (`"over": ["right"]`).
- Good grips here were 0.13 to 0.40 cm deep at the worst point; skin gives that much. A fingertip several cm from its pin is stuck in a fold: a little finger 6.3 cm off was cured by pinning its second joint and starting it more open. [tested]
- Solve **every** hold of the reload: firing grip, trigger finger along the frame, support hand, magazine in the hand, palm under the magazine, thumb on the magazine button, thumb on the slide catch. Ours were nine.
- The trigger finger is on the trigger only while he may shoot. In draws, reloads and runs it lies along the frame. Nobody notices it, everybody sees it when it is wrong. [judgement]

## Numbers that were liked

Pistol, eye space, cm and degrees, drawn with a 64 degree lens: [tested]

| | Ahead, right, up | Yaw left, pitch up, roll (top to the right) |
|---|---|---|
| at the hip | 32, 7.8, -12.6 | 3.5, 1.5, -4 |
| sights | 39, 0, minus the height of the sights over the gun's origin | 0, 0, 0 |
| running | 30, 6.5, -10.5 | 42, 4, -30 |
| raised to reload | 35, 6, -2.5 | 16 to 20, 27 to 36, 30 to 42 |

| Time | |
|---|---|
| draw | 0.8 s, ready to shoot at 0.6 |
| reload with a round left / empty | 1.8 s / 2.1 s |
| into the sights, out again | 0.18 s, 0.15 s |
| ready for the next shot | 0.14 s |

Sights at 33 cm filled the picture with hands; 39 was better. If it still looks full, the next thing to try is a narrower lens for the gun. [judgement]

## A reload

It is one move of three things: **gun, magazine, hand**. Ours, with a round left:

| Second | Gun | Left hand | Sound |
|---|---|---|---|
| 0 | starts to rise and tilt | lets go at 0.09, little finger first | cloth |
| 0.15 to 0.27 | arrives up and tilted; the thumb presses the button | on its way to the belt, out of the picture | magazine out |
| 0.27 | a small jerk as the weight drops out | | |
| 0.5 to 0.8 | hangs there but **keeps drifting** | comes up with the fresh magazine | |
| 0.83 | | magazine lined up 9 cm under the handle, in its exact direction | |
| 0.96 to 1.07 | pushed up by the hand, muzzle jumps 5 degrees | the palm turns under the base and drives it home | tap, then click |
| 1.1 to 1.4 | swings back past its place and settles | goes back round the grip | hand on grip |

- **Raise and tilt the gun.** Held at the hip, the whole change happens under the picture. The well of the magazine has to be visible. [tested]
- **The magazine moves in the direction of the well, not towards a point.** From "lined up" on it belongs to the gun and has one number, its depth. Before, it belongs to the hand.
- **The gun answers every touch**: drop, tap, click, slide. Small springs of 5 to 8 Hz that go once past the middle. Without them the hand seems to work on a picture of a gun.
- Never let the gun stand still while the other hand is away.
- **Empty is another reload**, not the same with a longer end. The slide stands open from the last shot on, through the whole change, and closes at the end.
- **Close it with the thumb on the catch.** We tried nine versions of pulling the slide from above: hand and sleeve hid the gun every time. Drop the gun to half height first, so that the slide is seen running home. [tested]
- Rounds count from the click, not from the end of the clip.
- The old magazine falls for real: hide it in the gun, spawn it with the gun's speed plus 130 cm/s along the well.
- Wrists: at most 50 degrees in view. We let 76 pass for a few frames at the edge of the picture.

## A shot

In code, with springs, never a clip: no two may look the same, and they pile up when he shoots fast.

- **First straight back, then up.** The push back peaks within two or three frames, the muzzle climbs a moment later and takes longer to come down. Two springs: stiffness 900, damping 30 for the place; 420 and 20 for the turn. Kicks of 62 cm/s back, 62 up, 440 degrees/s of pitch, each 10% different, plus a bit of roll and yaw by chance. Half of it in the sights. [tested]
- Too much push back makes the gun **drop** in the picture instead of climbing, because it comes nearer to the eye. We had 135; 62 was right. [tested]
- Step springs at 240 a second whatever the frame rate.
- The view gets a small kick of its own, the hand squeezes: the last two joints of the finger by 9 and 7 degrees, the trigger by 13.
- The slide is fully back for at least one drawn frame, or at 30 fps nobody sees it.
- Light at the muzzle for one frame, then fading. Match its strength to the exposure of the place, or it is nothing or a white gun.

## Held, not bolted on

Added in this order, all in eye space, all smaller in the sights (about a fifth): lag behind the look, bob with the steps, breath on two or three clocks that never meet, a push when he starts or stops, tilt on the way to the sights. Start from the numbers in our springs and let a person set the size.
Tie the bob to the way walked, not to time, and the sound of the steps to the same number.

## In the engine

**The trick that keeps the hands on the gun.** The anim instance samples the clip, finds where the clip has the gun, works out where the gun belongs now (hip, sights, run, springs), and moves **both wrists by the same transform**. Then two-bone IK for both arms. The fingers stay as they were solved.

```cpp
// in FAnimInstanceProxy::Evaluate, after the clip; everything in component space
const FTransform EyeAt(FRotator(0, 90, 0), EyeInMesh);                 // for a body that faces +Y
const FTransform Was  = GunInHand * Place(HandR);                      // gun where the clip has it
FTransform Want = Was.GetRelativeTransform(EyeAt);                     // as the eye sees it
Want.BlendWith(Sights, Aim);  Want.BlendWith(Run, Running);
Want.SetRotation(Want.GetRotation() * Tilt.Quaternion());  Want.AddToTranslation(Shift);
const FTransform Go = Was.Inverse() * (Want * EyeAt);
for (each arm) { Goal = Place(Hand) * Go; SolveTwoBoneIK(...); Hand rotation = Goal rotation; }
```
While a clip plays in the sights or at a run, keep about half of its movement and play it around the new place.

- **Curves in the clip** drive the parts: slide, old magazine shown, new magazine (0 hidden, 1 in the hand, 2 in the well), its depth, and an event number that the code acts on when it changes. One clock for hand, part and sound.
- Attach the gun to `hand_r`, the fresh magazine to `hand_l`, both with the transforms from `grasp.py`.
- **Generate the numbers the code needs** (gun in hand, eye, hip, sights) into a file from the same script that makes the clips. Typed twice, they drift apart.

**The engine's first-person rendering** (5.x, used here in 5.9): on the camera `bEnableFirstPersonFieldOfView`, `FirstPersonFieldOfView`, `bEnableFirstPersonScale`, `FirstPersonScale` (Epic's template has 70 and 0.6; we used 64 and 0.6); on every mesh of arms and gun `SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson)`. Then the view can be 88 degrees wide without a stretched gun [tested], and a scale under 1 is meant to keep the gun out of walls [source]; we did not try it at a wall.
- What is spawned in the world at the muzzle or the port appears beside the gun, because the gun is drawn with another lens. `FMinimalViewInfo::TransformWorldToFirstPerson` maps it; by hand, multiply right and up in camera space by `tan(view/2) / tan(gun lens/2)`.
- A part that falls off is first-person for its first 0.3 s, then belongs to the world.
- Shadows of hand on gun: `r.FirstPerson.SelfShadow 1`. Such meshes throw no normal shadow into the place.
- Clothes on the arms need `SetLeaderPoseComponent` on the arms mesh, or they stay in the rest pose, out of sight: we had bare wrists. [tested]

## When something is off

| You see | It is |
|---|---|
| no flash on the very first shot | its material is not ready. Show it far too small to see for the first second |
| no flash in your stills | you took the frame after it. Pick frames by number, three in a row, before you look for a cause. We built a wrong cure on a still that was one frame late |
| a finger behind the handle, all numbers good | start more open, pin the second segment |
| gun black, or white at each shot | no light from behind him; flash light too strong for the exposure |
| hand beside the magazine in the last centimetres | the magazine is still following the hand's own way, not the well |
| it looks like a machine | the gun rests while the hand works, or it doesn't answer the touches |

## Before a person looks

- [ ] every grip seen from four sides
- [ ] no arm falls short in any frame, wrists under 50 degrees in view
- [ ] slide open after the last round, until the end of the reload
- [ ] flash, case and slide in the frame of the shot, on the first shot too
- [ ] sounds hang on the curve, not on timers
- [ ] a film at 60 frames a second, full speed first, then each reload slowly

Then ask three things: the kick, the speed of the reload, and whether the hands hold it.
