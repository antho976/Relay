# Pug: what happened
1. Right, and changed what I did
- spec core: "form far finer than what is delivered, edges and hollows shaped in it, then baked". I made a 650,000 triangle form and baked it to 42,000.
- spec core: `solid.file("raw.npz")` + `a.done(tris=)`: "mended, thinned, unwrapped". Used as said, for the low mesh and its UVs only: 51 pieces, 67 % of the picture used. The best help of all.
- spec adopt: `d.mark("fine", tex.ball(..).invert())` gave the head finer triangles and pixels.
- spec figures / clips: bone names of a quadruped; which way +X, +Y, +Z turn. My names and turns follow the same scheme.
- `render`: my eyes for the whole work. The picture of a flank from near showed the cards half sunk in the skin.
- export refused my first `accept`: "why "tiny" is no reason". I wrote a true one; then "that check does not fail here", so it was not needed.
2. Wrong, useless, or cost time
- `build` said "non_manifold ... 5 edges"; `export` of the same recipe a minute later said the check does not fail. One of them is wrong.
- `spec "eyes for my own animal mesh"`, `"bones on my own mesh of a dog"`, `"bake fine mesh to low mesh"` each answered with a basket ("solid.braid, solid.rope") and a ready cat. No topic for bones on an own four-legged mesh.
- `spec adopt figures clips` works; `spec "figures more" "clips more" "hair more"` gave only one line about hair. I never found the second pages, and did not try each alone.
- `check` on cards of hair: uv_overlap 100 %, 36,000 uv_pieces, 4,516 pairs that push into each other, uv_stretch 100 %. All meant; they bury the two real ones.
- `view overlay=wire`: "no look wire". The list has "faces", which I did not try.
3. Faults I found myself, that it had not said a word about
- ears full of holes and turned the wrong way (first form); nose cut off at its sides by my eye hollow
- the empty insides of the eye sockets took a large part of the picture
- rings round the legs from too few pieces in a chain
- coat far too long for a pug: it hid all the folds
- cards laid on the fine form, not on the low mesh, so half of each was under the skin
- some cards floating in the air above the head and tail (weights that did not sum to 1). I did not run check on that file, so it may have said so.
- a ripple in the painted hair; a killed paint run (memory) that left the old small pictures in place
4. Written myself, that it could have done
- normals, hollows, paint and hair direction of every pixel: it bakes too. Not tried. My form is a formula, so I could ask it directly, and hair needs its own way to lie.
- fur: `f.groom("fur")`. Not tried on my mesh; I read it as for its own bodies and clothes, and wanted the glb to hold exactly what I saw.
- bones, weights, clip: `f.base()` and `f.clip()`. Not tried; feared it would change my materials. I did not test that fear.
- eyes: `f.eye()`: ready-made, so I made my own.
5. Waiting
- pictures with hair: about 25 to 80 s each, some 50 of them; roughly a third of the time. Four of eight views in one call would help.
- my own work: form 10 to 70 s, bake 30 to 120 s, paint 50 s (2048) or 210 to 285 s (4096). The computer was shared.
- thinning and unwrapping: 18 to 31 s, about 10 times. Fine.
6. Part by part
- Eyes: own ball with a bulge, painted threads in the iris, one opaque glossy skin. 3 tries: too orange, lids like goggles. Still: iris a little even; no wet line as a shape of its own; in profile a dark gap at the inner corner.
- Coat: painted strands drawn along a field of hair directions, plus 36,000 cards. About 9 tries, the most of all. Wrong length, then blotches, then sunk cards, then combs of shadow. Still: from very near the cards are flat tufts and the painted hair between them is softer.
- Skin and detail: nose leather with small bumps, black lids. 2 tries. The bumps were too strong at first.
- Folds: rolls laid on the skin by projection, small joins so that the creases stay sharp. 5 tries. First too shallow, neck folds lost under the coat. Still: a bit like sausages on the forehead.
- Bones and clip: 44 bones, own weights, 5 s: breath, head tilt both ways, ears, blinks, tail. Right the first time. Still: fawn streaks on the closed upper lid; legs do not shift their weight.
7. The three worst things
- the coat from very near, worst on the flank and throat (a small light patch just under the chin)
- the ears: stiff, like bent leather, with a small knob at the back where they fold
- legs and paws: soft, toes shallow, little elbow and hock; nails large
8. One thing that would have helped most
- one call that lays short fur on my own finished mesh: my direction for each point, my colours, my lengths, roots on the low mesh, and says "so many cards are under the skin". That was most of my second hour.
