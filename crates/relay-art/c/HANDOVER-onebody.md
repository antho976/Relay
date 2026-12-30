DONE 12:05 30 Dec ef0eb83da

**Report.** A maker writes `o = ra.one_skin({"trunk": m, "thigh_l": m2, ..})` and has one closed skin with made joints, then `o.hold(bones, by=)` for soft weights.
It could not before: a radius by joint, by name pattern or by a function of the place; a crease kept on purpose; fingers that do not grow together; shares per part
(`share`, `mixed`, `part`) for paint; uv, mats and colours kept; dense triangles only at the joint, the rest the parts' own to the bit.

Three bodies (`~/.local/share/relay-art-lessons/non-procedural/round7/tries/onebody/three.png`: rows pushed in / `solid.blend` / `one_skin`, at rest and bent, painted):

| | pushed in | solid.blend | one_skin |
|---|---|---|---|
| dog | 43,488 triangles, .01 s | 18,460, .31 s | 38,530, .98 s |
| bird | 34,368, .01 s | 19,464, .48 s | 49,918, 1.22 s |
| hand | 24,008, 0 s | 10,504, .23 s | 19,690, .64 s |
| maker's lines, joints and weights | 17 | 24 | 1 |

Of the 17 and 24 lines nearly all are weights; the joints alone are one line each way. `check()` says the same of all three ways: nothing of the bird, the root bone's
place of the dog, the lowest point of the hand (both the bodies' own).

Run: `check.sh onebody door` all clean (42 runs, six kinds); fuzz 600 s each, `onebody` 7,052 runs and `door` 11,695, nothing found; names.sh. Not run: the other parts' tests,
`check.sh fuzz`, old recipes' bytes (no recipe code was touched, VERSION stays), Unreal. The fuzz of `onebody` is slow, 16 to 33 a second: a night of it is worth more.

C memory bugs: none in the tool. One in a test I changed (`door/test.c` read past its two files where the new job reads three), found by the address checker and mended.

# One skin over parts (`ra.one_skin`), 30 Dec

**What it is.** `onebody/`: parts of a body, each pushed into the next, become one closed skin. `union_.c` joins them exactly (the shop's boolean) and keeps of
each triangle which it came of; `even.c` makes the triangles even near a joint only; `melt.c` puts those points where the parts run into each other (a cubic
smooth minimum of the parts' own distances, faded by the way along the skin, so that nothing grows together through the air) and presses the crease in;
`onebody.c` puts it together and says of each point which parts it is of. `door/onebody.c` is the job, `Skin` in `door/relay_art.py` what a maker holds.

**Why not `solid.blend`.** Tried on three bodies: one radius for all joints swelled fingers and toes, thin edges (ears, wing tips) came out frayed, uv was all 0,
and shares, weights and paint had to be made anew. Its time was no trouble. It stays as it was: old recipes give the same bytes.

**Tried and left.** Weights by the part alone left a finger's root, sunk in the palm, sticking out when bent: `Skin._turns` hands what lies behind the bone to
the bone before. A heel is kept from that by how far it is from the joint along the skin.

**Still weak**
- Three parts that meet in one place (a dog's elbow against its trunk) leave a few sharp triangles: `onebody_unfolded` mends most, not all.
- A joint deeply bent still pinches on the inside (plain skinning); a `fold=` there helps the look, it is no muscle.
- Where a function for `r` jumps, the skin has a speck: let it run over a few millimetres.
- The crease goes along the line where the parts meet, and nowhere else.
- `mixed()` of places is off by some millimetres in a web between fingers, as no part has skin there.

**Bodies to try it on:** `~/.local/share/relay-art-lessons/non-procedural/round7/tries/onebody/` (`bodies.py`, `three.py dog|bird|hand`, `features.py`).
