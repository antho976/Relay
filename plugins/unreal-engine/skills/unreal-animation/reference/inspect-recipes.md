# ue_anim and ue_anim images

**Before and after a change: `films`.** Film the same seconds twice with `ue_film`, then:
```json
{"films": ["dinner", "dinner-2"]}
{"films": ["dinner", "dinner-2"], "person": "Mara", "part": "face"}
{"films": ["dinner"], "faces": true, "person": "Mara"}
```
The first says who moved, by how many cm and when, and which faults went and which came, with no picture. The second adds both faces side by side where they
differ most, or at `times`. The third gives every spoken line's curves; what a face holds through a line is among the film's findings already.
Shots are compared from their own beginning, so a line that got longer doesn't make everything after it look moved.

**After a change to a skeleton, a retarget or an importer: `clips`.** `{"clips": "/Game/Characters"}` poses every animation there and lists those that moved
since the last good state. The first call makes that state, `keep: true` renews it once the person is content. Only clips whose files changed are
posed again. A change in blending or in the Anim Blueprint isn't in the clips: compare films.

The rest of this page is for one clip. Both are tools of Relay's `unreal` server (set-up: `unreal-pipeline`). They take the same `mesh`, `animation`, `attachments` and `partner`: first numbers, then pictures. Find paths with `ue_assets find`. Names below are examples.

## Pointing at a place

| Text | Means |
|---|---|
| `hand_r` | bone or socket of the character |
| `partner:spine_03` | the same on the partner |
| `item:torch:end_a`, `end_b` | the two ends of the thing along its longest axis, `end_a` is the + end |
| `item:torch:Grip` | a socket on it |
| `item:torch:origin`, `center` | pivot, middle |

## Body alone
```json
{"mesh": "/Game/Characters/Hero/SKM_Hero", "track": ["hand_l", "hand_r", "foot_l", "foot_r", "head"]}
```

## One hand
```json
{"mesh": "/Game/Characters/Hero/SKM_Hero", "animation": "/Game/Characters/Hero/Anims/Attack", "samples": 12,
 "attachments": [{"name": "item", "mesh": "/Game/Items/SM_Torch", "socket": "hand_r_tool",
                  "grips": [{"socket": "Grip", "bone": "hand_r_palm", "tolerance": 4}]}],
 "track": ["item:item:end_a", "item:item:end_b"]}
```
Is it pointing the right way? `end_a_at_start` must lie further forward than the hand for a blade held forward.

## Two hands
```json
{"attachments": [{"name": "rifle", "mesh": "/Game/Items/SM_Rifle", "socket": "hand_r_twohand",
                  "grips": [{"socket": "Grip", "bone": "hand_r_palm"}, {"socket": "OffHand", "bone": "hand_l_palm", "tolerance": 6}]}]}
```
If only the other hand fails, the game's IK may repair it. Say so and look in the game.

## Shield, pack, hat
```json
{"attachments": [{"name": "pack", "mesh": "/Game/Items/SM_Pack", "socket": "spine_05_back"}], "body_radius": 12}
```
Distance to the part it hangs on is ignored. Read `closest_approach` for arms that pass through it while running or climbing. A shield belongs on its arm's side and in a block further forward than the chest.

## Two people
```json
{"mesh": "/Game/Characters/Hero/SKM_Hero", "animation": "/Game/Anims/Grab_A", "samples": 12,
 "partner": {"mesh": "/Game/Characters/Enemy/SKM_Enemy", "animation": "/Game/Anims/Grab_B", "location": [0, 70, 0], "yaw": 180, "time_offset": 0.0},
 "contacts": [{"a": "hand_r", "b": "partner:spine_04", "expect": "touch", "distance": 8, "window": [0.6, 1.4]},
              {"a": "head", "b": "partner:head", "expect": "apart", "distance": 15}]}
```
`location` is in the character's mesh space: for a mesh that faces +Y this is 70 cm in front. `yaw` 180: face to face. Run it again with the roles swapped.

## Reading the answer

- `passed`, then `problems` (in order of time, at most 80).
- `attachments`: side, long axis, length, where both ends are at the start.
- `closest_approach`: the worst moment for each end and each limb. Cure the deepest one first.
- `samples[i].points`: only what you listed in `track`.
- `frame`: which way the mesh faces, and how many left and right pairs were found.

Pictures: front and right are the standard views, `three_quarter` is nearest to a game camera, `top` shows turned grips. Put the times on the touches, not at equal distances. How to choose spacing for movement: `judging-motion.md`.
