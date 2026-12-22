# Walking, starting, stopping, turning

For a character on `UCharacterMovementComponent`. State machine and distance matching are the default; Motion Matching is at the end. Names checked in 5.9 [source].

## 1. Decide how the body turns

| Style | Movement settings | Clips you need |
|---|---|---|
| Body faces where it walks | `bOrientRotationToMovement` on, `bUseControllerRotationYaw` off, `RotationRate` yaw 300 to 500 | forward walk and jog, starts, stops |
| Body faces where you aim | `bOrientRotationToMovement` off, `bUseControllerDesiredRotation` on | forward, back, left, right, or four clips plus orientation warping |

Many third-person action games use the first and switch to the second while aiming.
`MaxWalkSpeed` (default 600 cm/s) must equal the speed the clip was made for, or stay within a fifth of it. Read the clip's speed from its root, or from the planted foot: how fast it travels back under the hips.

## 2. Clips

| | |
|---|---|
| Idle | a long loop and two or three variants |
| Walk, jog | loops on the spot, root motion off |
| Start, stop | with root motion in the source, so that a `Distance` curve can be made from it |
| Turn on the spot | 90 left, 90 right, 180 |
| Air | jump, fall loop, land |
| Aim | three to nine poses, additive in **mesh space**, base pose the aiming idle |

**Distance curve:** the Distance Curve Modifier of the AnimationLocomotionLibrary plugin reads it out of the root motion: negative is the way left to the stop, positive the way since the start. From Python (not tried by us): `m = unreal.DistanceCurveModifier(); m.on_apply(seq)`, then save. By hand: right-click the clips > Animation Modifiers.
**Sync markers and footsteps:** the Footstep Anim Events modifier (AnimationModifierLibrary plugin, on by default) finds the moments when the feet land and writes sync markers and notifies. Better than typing times.

## 3. States

| From > to | When |
|---|---|
| Idle > Start | `bWantsToMove` |
| Start > Cycle | the clip ends (automatic rule), or full speed is reached |
| Start or Cycle > Stop | not `bWantsToMove` |
| Cycle > Pivot | acceleration against velocity, dot under -0.5 |
| Stop > Idle | the clip ends |
| Stop > Start | `bWantsToMove` |
| any of those > Fall | `bFalling`, with one **state alias** instead of five arrows |
| Fall > Land > Idle or Cycle | touched down |

Rules read stored booleans, no arithmetic. Blend type **Inertialization** for all, 0.15 to 0.3 s, with a Dead Blending node after the machine. Keep attacks, reloads and gestures out of the machine: they are montages on slots.

An agent can write this graph with the AnimBlueprint toolset (`engine-5.9.md`). By hand: Anim Blueprint > My Blueprint > New State Machine, then the Transition Rules.

## 4. Order in the graph

```
Locomotion machine > Save Cached Pose "Move"
Layered Blend Per Bone (from spine_01, mesh space rotation on)
    base  < Move
    upper < Move > Slot "UpperBody"
 > Slot "DefaultSlot"
 > Orientation Warping, Stride Warping        optional
 > Dead Blending
 > aim offset, breath, gaze
 > hands by IK, feet by Foot Placement or Leg IK
 > RigidBody
 > out
```
Feet last, or nothing the IK did survives. Switch foot IK off in the air and on a chair.

## 5. Distance matching

1. Stop: a **Sequence Evaluator**, not a player. The way left comes from `UAnimCharacterMovementLibrary::PredictGroundMovementStopLocation(Velocity, bUseSeparateBrakingFriction, BrakingFriction, GroundFriction, BrakingFrictionFactor, BrakingDecelerationWalking)`: its length is `DistanceToStop`. Feed `DistanceMatchToTarget` each update. When it is 0, let time run on normally.
2. Start: `AdvanceTimeByDistanceMatching(Context, Clip, WaySinceLastUpdate, "Distance")`. Keeps the play rate between 0.75 and 1.25.
3. Pivot: `PredictGroundMovementPivotLocation(Acceleration, Velocity, GroundFriction)`, match to it, then go on as in a start.
4. Cycle: `SetPlayrateToMatchSpeed(Player, Speed)`, also 0.75 to 1.25.

Wide play rates look wrong on a body long before they slide. If the rate wants more than 1.2, add a clip.

## 6. Warping

- **Stride Warping:** `LocomotionSpeed` = real speed. Needs pelvis, IK foot root and per foot the IK foot, FK foot and thigh bones.
- **Orientation Warping:** `LocomotionAngle` = `Direction`. Needs the spine bones, IK foot root and IK feet. Half the correction goes to the body by default.
- Both, and Foot Placement, want IK foot bones (`ik_foot_root`, `ik_foot_l`, `ik_foot_r`). The mannequin has them. If yours hasn't, add virtual bones on the skeleton (`unreal.AnimationLibrary.add_virtual_bone`).
- IK foot bones must be animated. Clips made by a model or by your own export often leave them at the origin: then warping pulls the legs together. Copy the foot's motion onto them when you write the clip.
- See what they do: `a.AnimNode.StrideWarping.Debug 1`, `a.AnimNode.OrientationWarping.Debug 1`, `a.AnimNode.FootPlacement.Debug 1`, and `.Enable 0` to compare.

## 7. Turning on the spot

While aiming, the capsule turns with the camera and the feet would spin. Hold the root back by the turned angle, and when it passes about 60 to 90 degrees play a turn clip that uses it up. **Offset Root Bone** does the holding (experimental, half life 0.2 s for the turn, no limit by default: set `MaxRotationError`). It is a Blueprint-only node. In C++ keep a yaw offset and turn the pelvis by it.

## 8. Motion Matching

When: see `engine-5.9.md`. Plugins: PoseSearch, Chooser, AnimationWarping.
1. Start from Epic's Game Animation Sample for the same engine version and move its character over. Schema, databases and choosers are tuned together.
2. Trajectory: turn on `bGenerateTrajectory` on the Pose History node, or call `PoseSearchGenerateTransformTrajectory` from the library. The old character trajectory component lives in an experimental plugin: don't start with it.
3. Databases by purpose: idles, starts, loops, stops, pivots. A Chooser picks them by state.
4. Graph: Motion Matching > Pose History around it > warping > out. The node blends by itself.
5. Look at it: Rewind Debugger, Pose Search track (chosen pose and its costs); `a.MotionMatch.DrawQuery.Enable 1`, `a.MotionMatch.DrawMatch.Enable 1`.

## 9. With a network

Nothing of this replicates: each machine works it out from the replicated movement. So use only values that exist there: velocity, crouch, aim pitch. Look at a second player's screen before you call it done.

## Check

- [ ] no sliding at walk, jog and in between: log the planted foot, under 2 cm a step
- [ ] the stop ends where the capsule ends
- [ ] a tap on the key gives a small step, not a whole start
- [ ] letting go in every phase of the walk: no pop
- [ ] a turn of 180 in full run
- [ ] stairs up, down and sideways
