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
