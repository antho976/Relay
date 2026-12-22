# A creature on four legs

How we made a lizard nearly 11 m long, with no bought clips and no recording: body, walk, charge, threat, bite, tail blow, being hit. Tags as in SKILL.md.
Models for people can't help here: they know one skeleton. The moves are computed from **footsteps and a few curves**, on the processor, in seconds.
The person who asked for him watched the six moves in a film and called them perfect. [tested] For a game he still lacks the moves between them: standing idle, starting, stopping, turning on the spot, backing off, dying.

## The order that worked

1. **Plan the feet first.** For each leg a list: lands at this frame, at this place, stays this long. Everything else hangs on it, and a foot that stands can't slide, because it is told where it is.
2. **Place the body** between the feet: a path, height, roll, pitch, how far hips and shoulders turn.
3. **Spread that along the spine**, so that the back bends in a curve from hips to shoulders. Then neck and head, with keys of their own.
4. **Solve each leg** to its planned foot: two bones, the elbow pointing back and out, the knee forward and out. Write down how far each leg came short. It has to be 0: a leg that doesn't reach slides.
5. **Let the tail follow** as a chain: every bone chases the one before it on a spring. Start the chain three seconds before the clip, or it unrolls on the first frame.
6. **Check on the skin, then look.**

## Gait

| | Walk | Charge |
|---|---|---|
| Time for one round | 1.6 s | 0.7 s |
| Part of it a foot is down | 68% | 44% |
| Way per round | 1.95 m | 3.45 m |
| Hips and shoulders turn | 15 and 13 degrees, against each other | 23 and 19 |

- A heavy sprawling animal moves **diagonal feet almost together**: the front foot lands just before the hind foot across from it, by 5 to 8% of the round.
- In a run the hind foot lands where the front foot of the same side just was. Ours stood on its own foot (1 cm apart). Hind feet 24 cm wider and front feet 10 cm narrower left 9 to 10 cm. Measure the gap between the skin of front and hind leg. [tested]
- The foot rolls over its toes: heel up over the last 9 frames on the ground, claws trail, toes spread before it lands. Keep the heel up on the frame the foot leaves, too. Ours dropped for that one frame and the foot jumped 60 cm. [tested]
- Turning on the spot: lift diagonal pairs one after the other. Two feet of one side in the air looks like falling.

## Moves

- **Something is heard:** head first, up and round, then the body, then straight front legs, chest up, mouth open. A small fast shiver during the hiss.
- **Bite:** weight back and the neck folded for over a second, the mouth opens on the way, shuts at the far end, then he shakes his head from side to side with the shoulders against it.
- **Being hit:** the shoulder gives way at once, the head is thrown and comes back last, two steps catch him.
- **Tail blow:** he looks over his shoulder, winds up, and the hips throw it. A tail on one soft spring all the time trailed like a wet rope: 6 m/s at the tip. **Let the spring get firmer for the blow** (from 9 to 36 in our units) and soft again after: 25 m/s, 140 degrees in under half a second. A living tail does the same. [tested]

## In the engine

- A clip that carries a creature away from its actor leaves the bounds behind. We got dark squares on his skin and his shadow stayed at home. `bounds_scale` 5 on the mesh, and for filming `r.Shadow.Virtual.Cache=0`, cured it; we set both at once. [tested]
- Keep every bone's turn against its rest pose. Then the engine's bone axes only matter in the one script that writes the tracks. Compare the ends of all chains with the plan after the import: ours were 0.00 cm off.
- Weights: wide and soft round hips and shoulders, narrow at fingers and jaw. Narrow hips tear open at the end of a stride.
- Draw a grid or stones on the floor, and put a person into at least one shot.
