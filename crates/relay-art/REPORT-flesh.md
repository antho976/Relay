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

## Weaker than the target

- Pores hardly show, and lines on the face look drawn on (the face is now `art-head`'s).
- Hands and feet seen close are still the old ones.

## Not mine

- `tests/physics.rs a_heap_that_falls_hard...` fails on plain `dev` too, with the same numbers (built with
  opt-level 1).
- Changed in the head's files: one number in `head.rs` (`weight` past 1 counts as 1 for the face).

## To check in Unreal

Nothing here was run in an editor. A maw's throat and teeth are ordinary skinned triangles in the body's
own mesh; look that the inside of a throat is dark and not lit through the back.
