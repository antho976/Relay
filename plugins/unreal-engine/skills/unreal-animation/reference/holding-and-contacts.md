# Things in hands, touches, two people, clipping

Most faults here are spatial: the wrong hand, a thing turned by 90 degrees, a grip 10 cm off the palm, an arm through a chest. Reading code doesn't find them. Measure, then look. Calls and fields: `inspect-recipes.md`.

## The loop

1. **Measure the state before you touch it.** `ue_anim` with the mesh, the clip, the things held, the partner and the touches you expect.
2. **Look.** `ue_anim images` with the same arguments, front and right, at 4 to 8 times.
3. Fix **one** cause. Data first: socket, attach rule, IK target, choice of clip, timing. A new clip last.
4. Same call again, compare numbers. Stop when `passed` is true and the pictures show what was asked for.
5. Report the numbers and what you did not check.

These tools read the **clip**. The game adds blends, IK and attachments on top. So finish in the running game: `ue_play` with a view from outside (`"outside": {"views": ["right", "front"], "distance": 80}`) and a `probe` that prints the socket positions, or the engine's `CaptureGameViewport`.

## Passing marks

| | |
|---|---|
| Side of the thing | `attachments[name].side` is the side asked for. Left and right are the **character's** |
| Grip | under 3 to 5 cm from the palm in every sample, measured at a palm socket |
| Thing against the own body | `clearance_cm` 0 or more outside the gripping arm. `body_radius` 8 for slim, 12 to 15 for bulky people |
| A touch that should happen | within 5 cm in its window |
| A touch that must not | never nearer than its `distance` |
| Partner | no `partner_clipping` but where you want it |
| Feet | never over 2 cm under the floor; planted, under 2 cm from sample to sample |

## Axes

- Unreal: left-handed, Z up, X forward, Y right, centimetres.
- Characters usually face **+Y** inside their mesh, and the Character turns the mesh component by -90. Don't "repair" that with bones.
- A front view shows the right hand on the left side of the picture. Trust the tool's `side`, which comes from the `_l` and `_r` bones. If `frame.left_right_pairs_found` is 0 it can't know: track bones yourself.
- Blender is right-handed with Z up, Maya mostly Y up. A whole body or thing that arrives turned by 90 or 180, or mirrored, is repaired at export or import. Write the settings that worked into the project's notes.
- A person is about 180 units tall. Check the bounds.
- **Never mirror by negative scale.** It turns the normals inside out and breaks physics. Make a second socket.

## Check a new body once

Run `ue_anim` on the mesh without a clip: hands on their own sides, feet at height 0, head at body height. Crossed or twisted there means a bad export, and no clip will be right.

## Attaching

One convention for the whole project:
- The pivot of the thing sits **where the palm closes**, or it has a `Grip` socket there. Its long axis is always the same one, for example +X from the grip to the tip.
- A thing for two hands has an `OffHand` socket.
- Attach to a **socket at the palm**, never to the hand bone: its origin is at the wrist, 8 to 10 cm away. One socket per way of holding (`hand_r_tool`, `hand_r_twohand`).
- Give both hands a `hand_*_palm` socket for measuring.

```cpp
Item->AttachToComponent(GetMesh(), FAttachmentTransformRules::SnapToTargetNotIncludingScale, TEXT("hand_r_tool"));
```
`KeepRelative` and `KeepWorld` keep the offset the thing happened to have: the usual reason why it sits a little wrong after being picked up. The offset belongs into the socket. Move from holster to hand by the same call at a notify, when the hand is there.

**Fingers:** `scripts/grasp.py` closes them on the real skin and gives the transform for the socket (`guns-first-person.md`, "Grips"). A figure made with relay-art needs neither: `f.grip("hand_r")` in its recipe closes the hand at the source, in every clip, and `art_rig` gives the attach transform.

**Two hands:** the main hand carries, the other follows by IK to `OffHand` each frame, after all blends. Without IK it fits only in the one clip it was made for.

If you place a thing in the hand yourself instead of attaching it, do it **after** the pose of this frame is done, or it trails the hand by a frame. [tested]

## Touching the world

- The thing offers a socket, the hand goes there by two-bone IK, in and out by a curve or a window, at most 15 cm off the clip.
- Elbow: give the joint target the side where the clip has the elbow, or it flips.
- Close the fingers before the hand arrives.
- Feet that slide are a question of speed, not of IK (`locomotion.md`).
- Aim and gaze have limits: about 60 degrees for the head, then the chest, then the feet.

**Never place a thing by the feet of a person.** The capsule can stand 2 cm off the floor, and the bottle beside him floats with it. Trace down to the floor or the table top and put it there. Then look for a gap between the thing and its shadow. [tested]

## Two people

- **Distance first.** A pair of clips is made for one distance and one facing. Find it by sweeping `partner.location` and `time_offset` until the touches pass and nothing else clips. Those numbers go into the code: put both in place (snap, slide for 0.2 s, or Motion Warping) before the pair starts.
- Start both in the same frame. The blow and the reaction share one time.
- Capsules may keep them apart: ignore each other's collision for the length of the move. Don't shrink capsules.
- Check both ways round: each one's hands against the other's body.
- Generated takes don't know of each other. Keep the touch short, hide it behind a back, or cut on it.

## It goes through

| Through | Cheapest cure first |
|---|---|
| own body, by the thing | turn the socket; another socket for this move; IK target further out; additive that spreads the arms |
| own body, by the arms, because the body is bulky | additive arm spread for this body, 5 to 10 degrees at the upper arm |
| another person | distance, time offset, then IK |
| a wall | the capsule doesn't cover arms. Trace ahead and pull the arm or weapon in |
| clothes, by hands and sleeves | usually the clip: the model acted without the coat. Measure each take (`acting-with-models.md`, "Correcting") |
| clothes, by the body under them | not the clip's fault: cloth bodies, or the body under the cloth hidden |
| a stiff collar, by chin and neck | neither tying the collar to the neck bones nor pushing it out with balls inside the neck was enough [tested]. Cut the collar lower or wider, or simulate it |

## Symptoms

| You see | Usually | Proof | Cure |
|---|---|---|---|
| thing in the wrong hand | socket name, or a `_r` socket on the left hand's bone | `side`, the socket's bone | right socket |
| right hand, points backwards | long axis against the convention | `end_a_at_start` | turn the socket, not the thing |
| blade flat, handle sideways | up axis at export, or roll of the socket | views from front and top | socket or export |
| grip always the same 5 to 15 cm off | pivot not at the grip, socket at the wrist | `grips` constant | move the socket |
| grip right in one clip, off in the next | hands posed differently | `grips` per clip | IK to the thing |
| other hand beside the rifle | no IK, wrong target, weight 0 in this state | `grips` in the clip, weight in the game | IK to `OffHand` |
| wrong arm goes up | chains crossed in the retarget, mirrored export, Mirror node | reference pose | chain map |
| arms float off or sink in after retargeting | A-pose against T-pose | both retarget poses | align them |
| hands a few cm off everywhere | `retarget_source_asset` missing | read the clip back | `assets-and-python.md` |
| T-pose in the game | no anim class on the mesh, other skeleton, Anim Blueprint with errors | log | set it, compile |
| walks sideways | yaw of the mesh component | `frame.forward_axis_in_mesh_space` | -90 for +Y meshes |
| feet under the floor or above it | mesh offset against half the capsule height | `feet_height` | Z of the mesh |
| montage does nothing | no Slot node, wrong slot, something later overwrites it | `showdebug animation` | `animation-cpp.md` |
| aim offset twists the body | poses not additive in mesh space, wrong base pose | additive settings | set both |
| blow lands before or after the picture | notify outside the fast part | samples around it | move it |
| pop at the start or end | no blend, or no node that answers the inertial request | every frame around it | `engine-5.9.md` |
| heavy thing feels light | clip sped up, hips don't commit, no follow-through | length, hips | slower take, "a heavy ..." in the sentence |
