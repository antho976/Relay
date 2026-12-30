# Old sailor: what happened (2026-12-30, 08:14 to 09:57)

1. RIGHT, AND IT CHANGED THE WORK
- `root: the root root stands 0.23 m from the origin. Fix: put the root bone on the floor at the origin` : I lifted the whole model onto z = 0, put the root at the origin and added spine_05.
- `ERROR turned: 1870 edges whose two faces look opposite ways` : true. My code turned single triangles by their normals. I fixed it by whole mesh, and by whole leaf for the wool fluff. The place lists (`more=["turned"]`) led me to the fluff; the short finding had named only SweaterWool and CapWool.
- `hole: .. besides, its own open end below, 51.5 cm round .. on SweaterWool` : I closed the bottom with a felt disc.
- `ERROR texture_memory: 101.3 MB of pictures on the graphics card, most is 90` : I halved the two wool colour pictures.
- spec: "form far finer than what is delivered .. then baked; paint laid as thousands of small marks, each with its own colour, turn and cause" : that is how the skin was built.

2. WRONG, USELESS, OR COST TIME
- `turned` named SweaterWool and CapWool, though most of the faults were on WoolFluff lying on them. I tested the wrong mesh first.
- `what follows the file is words such as overlay=clay .. or one JSON object` : my JSON had `.05` in place of `0.05`. It did not say the JSON was bad, nor where.
- `no look wire` : I wanted the triangles drawn over the model and did not find a way.
- `near=[..]` alone looked "from [-179, -3]", from behind, at an eye in front.
- `uv_stretch`, `foot`, `in_air` (hairs in the ear), `slot`, `hole: 351` on a bust with loose hairs: read, left alone.
- `convert` and `build` were fast and did as told: 632,000 triangles thinned to 46,000 and unwrapped in 9 to 16 s.

3. FAULTS I FOUND MYSELF, NOT MENTIONED BY IT (it was mostly asked late)
- ear canal in front of the ear, bowl of the ear filled up by the head; ripples down the temple; neck showing behind the collar;
  creases curling like worms; purl ribs as flat dark stripes; the scar's paint a few mm off the skin; mouth line too thick; hair reading grey, not white.

4. WRITTEN MYSELF, THOUGH IT COULD HAVE DONE IT
- stubble, brows, lashes: `f.groom()` works on any head. I wanted the root density, scar gap and weights in my own hands. Not tried.
- eyes (`f.eyes`), clip (`f.clip`, `express`), bones: not tried; they are described mostly for its own bodies and I had my own bone names and lids.
- baking: `solid.file` + `done()` bakes, and `tex.own` takes own pictures. Its first bake had a jagged edge along the lid crease, so I used only its thinning and UVs and baked from my formula.
- knit (`tex.like("wool", weave="knit")`): not tried; I wanted 2x2 ribs that follow the mesh.

5. WAITING
- my own skin bake at 4096: 6 to 14 min, three full runs, a fourth stopped by me and a fifth killed for lack of memory at the paint step (I had started a cap bake beside it).
- my knit bake: about 5 min. Surface from the formula: about 1 min, five times.
- relay-art: view 1 to 8 s, render 15 to 50 s a picture; three calls ran past my 2 minute limit until I set `seconds`.

6. PART BY PART
- eyes: ball with a cornea in the mesh, iris painted by code, two tries. Wrong first: too blue, veins too thick. Still wrong: iris is flat paint, no depth behind the cornea; inner corners are too deep and pink.
- hair: three-sided needles, two tries. Wrong first: thin and grey. Still wrong: 104,000 triangles of it and no strips or LODs; brows look like one combed tuft; from afar it may flicker in a game.
- skin: one formula for form, plus fine height and paint per texel, four tries. Wrong: the crease lines. Still wrong: cheek creases a little like cracked mud at the closest range; no picture for light under the skin.
- folds: hand-placed strokes laid onto the surface, five tries. Wrong first: strokes lay beside the surface and made lumps. Still wrong: the two cheek hollows end in a hard arc.
- bones and clip: 21 bones, weights by formula, `WeatherEye` 7 s (turn, squint, blinks, jaw). Two tries: the first squint was too weak. Still wrong: in a full blink the outer lid corner kinks; I looked at stills only, never at the moving film, and no teeth or mouth inside.

7. THE THREE WORST THINGS
- the mouth: a dark even slit that reads as slightly open, between lips too smooth for his age (front, z 0.18 m)
- the inner eye corners: a deep pink gap beside the ball (x +-0.02, z 0.25 m)
- the brows: outer ends hang and he looks sad more than hard; hairs lie too evenly (z 0.275 m)

8. WHAT WOULD HAVE HELPED MOST
- A judging word on the face itself while it was clay: "ear hole lies in front of the ear", "mouth gap 1.5 mm wide, looks open". It measures meshes well, but I found every fault of anatomy by eye.
