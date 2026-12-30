# Fur for a game from 40 cm: what is done, what is left (branch `art-c-nearfur`, 30 Dec)

## Done
- A coat by a maker's own numbers (`f.groom(skin=)`, `comb(skin=)`) gets strips made of its own strands (`groom/bunch.c`): three kinds, WOOL
  (dense, close to the skin), GUARD (above), STRAY (few, past the outline). Every hair in the pictures is one that was grown: its cut-out, shade,
  turn; the colour lies in the points (`tint`). Normals are the body's. Ready coats (`beast(hair=)`, styles) keep the old strips.
- `tris=` is the one number (120000 unless said). LOD1 has half, LOD2 a fifth.
- `lock` by point: how wide the parts are that long hair falls into; by its length where nothing is said.
- Notes, only when something is wrong: triangles few for the coat, picture coarse for the distance, skin seen through; each with what mends it.
- `comb(skin=)` wears root and tip of its file. A combed hair's material holds two colours, so more than two hues come out as between two.
- `render/trace.c` and `walk.glsl`: the second colour of combed strips (`comb(other=)`) was drawn as if all of it were there; it is by point now.
- `fig/write.c`: pictures of a base file without names are named by what wears them; Unreal found none before, and skin and eyes were white.
- Unreal: `M_Art_Fur` has a switch `Dyed` (colour from points); the ignored test `what_a_real_editor_shows_of_a_coat` imports an export and draws it
  from given cameras without a window (`RELAY_UE_ENGINE`, `RELAY_UE_ART`, `RELAY_UE_CAMS`, `RELAY_UE_SCRATCH`; about 8 minutes, `lim -m 12G`).

## Tried without use
- Setting the texture's own "keep the cover in the small versions" in Unreal: the material already throws hairs finer than a pixel one by one.
- More `fill` on short hair, or wider strips there: rims get feathery again.

## Left, worst first
1. Hair by the strand in Unreal (`_Groom.abc`, `M_Art_Groom`) comes in and stands right, but its white chest is dark grey with bright single hairs.
   Look at the material's light through hair, the hair's width and the sky's part before the file: colours in the file are right (faces are orange).
2. Strips in Unreal: the hard steps on the long chest are gone (their beginnings lie apart now), soft darker bands stay; the short fur of face and legs
   looks like painted skin, with hair to be seen only at the outline and from the cheeks back. In our own picture of the same mesh it is fur.
   `Uneven` (0.9) and `Deep` (0.6) of `M_Art_Fur_Dyed` are the numbers to try.
3. Unreal has been seen by scene captures only: no motion, no TSR, no Lumen, no frame times, no change of LOD.
   Dither is seen there, which a game's own smoothing over time should take away; nobody has looked.
4. Strips: rims of the ears a little tufty; short white fur (muzzle, blaze) a little greyer than strands; the chest has more contrast; whiskers fainter.
   Shells for the shortest coats (muzzle, ears) were not made for own coats: narrow strips stand there.
5. `fur_long` and `fur_short_whiskers` of a base file are left out of the figure, but their six pictures are still exported.
6. Layers over each pixel at 40 cm: 12.6 triangles, 4.8 past the cut-out (95 of 100 pixels under 29 and 11.7). WOOL could lose the strips no camera
   ever sees; not tried.
7. Godot takes `tint` for strips in its code (`godot/godot.c`); an own coat has not been opened in Godot.
