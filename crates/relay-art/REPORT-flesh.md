# Report: flesh (branch `art-flesh`)

Written as the work goes; every push leaves what is here fit to merge. Times are on a 4-core cloud
machine with a half-optimised build, `convert` of the whole figure unless it says otherwise.

## Done

1. **Heavy bodies.** `f.fat()`, or `f.human(weight=1.6)`: weight goes on to 2. Rolls with creases under
   them at 18 places by name or a lobe at any `bone:share@degrees`; `much`, `sag`, `folds`. Arms keep off a
   wide trunk in every clip. 4 to 9 s for a fat man with a walk.
2. **Skin detail.** `f.skin(age=62)` and `f.skin("warts", at="back", much=.5)`: 21 kinds, 34 places by word.
   Found on the mesh, painted as height and colour: no triangles, the body is not made again. A man of 62
   painted at 4096 with light: 36 s, 32 s of it as before.
3. **Bodies that are not men.** `f.human(without="trunk")`, `f.maw("spine_03:.35@0")`, `f.eye(...)`,
   `f.horn(...)`. Two legs, an egg and a maw of thirty teeth: 10 s with pictures at 1024.

4. **Blood, wet and dirt.** `f.stain("blood", at="chest", much=.6)`: 11 kinds, any place, any material.
   Each call adds up to a second at 2048.

5. **Hands and feet of `human()`**, made again: fingers of three parts with knuckles, pads and webs, real
   nails in their folds, tendons, veins and wrist bones; five toes apart, heel pad, arch, Achilles tendon,
   ankle bones. Nothing to ask for. A body is now 40,000 triangles unless told (24,000 before): 9,600 in the
   hands, 8,100 in the feet; under 22,000 they get a smaller share. Grips: the thumb wraps with its own skin
   (within half a millimetre on 20 and 48 mm handles) and an open one stays out of the way of what comes in.

6. **Anatomy of `human()`.** Some seventy muscles and bones laid as strands under the skin: deltoid, pectoral, biceps,
   triceps, forearm, serratus, belly, back, buttock, quadriceps, hamstrings, calf; collar bone, ribs, shoulder
   blade, elbow, knee. How they show follows `muscle`, `weight`, `masc` and `age`; women have a frame of
   their own. From `size=2048` a figure's pictures are baked from a fine body unasked (`light=False` turns
   that off): 21 s for a man at 2048, 11 s without.
7. **Drawings on skin.** `f.ink("skull", at="spine_05:.4@25", size=.13)`: 12 drawings, 6 bands that close
   round a limb, 7 face paints, any SVG path, text in three fonts; tattoo, paint or raised brand. They bend
   with the skin, are mirrored by `both`, and shine by `glow`. Under a second each.

8. **Bone that grows out of skin.** `f.crust(["shoulders", "forearms", "brow"], much=.6, spikes=.5)`: cracked plates, scutes
   or knobs that run out into the skin, each stiff as the body bends; spikes grow out of the plates. Eight places with sixty
   spikes: 1.5 s, about 19,000 triangles more; baked from a finer one from `size=2048` (adds 15 s there).
   `f.horn()` takes `"brow"`, `"temples"`, `"crown"` on a head of any size, and its rings are baked on a `human()` too.
9. **Mended on the way.** A square pit on the inner side of every thigh (the other leg's muscle line); dark slits by the
   collar bones (the renderer's shadow rays started on the wrong side of a face: `render/trace.rs` and `walk.wgsl`);
   ribs like a comb on folds of fat; bakes that caught the other leg (`tex/bake.rs`); feet through closed shoes; legs that
   shared skin under the crotch; the balance check now counts a hand or knee that is down.

## Weaker than the target

- Pores hardly show, and lines on the face look drawn on (the face is now `art-head`'s).
- Hands: about 7 of 10 by my own eye. A fist seen from the thumb side leaves a hole; a grip does not
  flatten pads or whiten knuckles. Feet about 7: small jagged spots deep between toes.
- Heavy bodies: creases are whole now, their deepest ends still end a little suddenly at the armpit.

- A very muscular giant's groin comes through close trousers in a deep kneel; the check tells it.
- Crust: plates are of one make all over; it does not know a muscle's line, and its spikes are plain up close.

## Not mine

- `tests/physics.rs a_heap_that_falls_hard...` fails on plain `dev` too, with the same numbers (built with
  opt-level 1).
- Changed in the head's files: one number in `head.rs` (`weight` past 1 counts as 1 for the face).

## To check in Unreal

Nothing here was run in an editor. A maw's throat and teeth are ordinary skinned triangles in the body's
own mesh; look that the inside of a throat is dark and not lit through the back.
