# mechanic_hand: words after the work
(Slip: I once printed the end of another task's output, "deepsea", by picking the newest log. I used nothing of it.)
1. Right, and it changed what I did
- rig, on the clip: "one sees into Sleeve, its wrong side out or a hole in it, 0.32 cm2, near lowerarm_r ... at 1.00 s". I closed the sleeve's inner end onto the skin. The next answer was ok: true.
- check: "3601 faces look the other way than their own normals ... on Hair". All hairs were wound the wrong way; I turned them.
- check: "uv_stretch: Sleeve ... up to 14 to 1" and "texels_uneven". The disc that shuts the sleeve got a flat chart of its own and the picture went to 2048x2048.
- spec: "paint laid as thousands of small marks, each with its own colour, turn and cause" set how the dirt was made.
2. Wrong, useless, or cost time
- "sides: bones of one side with no twin": it is one hand. "one_sided: ... Fix: make Skin doubleSided" is about the five nails, whose undersides lie in the finger. Neither needed work.
- The two "hole" lines (skin and sleeve end inside the cuff) are true but cannot be seen; left as they are.
- render refused clip= ("render() has no option `clip`") on a .glb, though spec("render") shows clip in `of` and video. I did not try the `of` form, so the clip was only looked at in clay with film, never painted.
- Asked for: "unwrap and bake my own mesh", "bones on my own mesh from my own program". Both answers were general "Way (...)" lines that pointed to other topics, no call to take a finished mesh, charts and pictures as they are.
3. Faults I found myself that it had said nothing of
- Middle and ring finger grown together in the first game mesh (my unwrap broke on it).
- A notch in the sleeve where the folds did not meet round the seam (seen in a render).
- Thumb and index nearly touching in the grip, 0.1 to 0.4 mm (my own distance check).
- Skin lines too large, like a giraffe; smears like brush stamps; worm-like lines in the palm; nails too clean; a white glint between ring and little finger. All seen in renders.
4. Written myself, that it could have done
- Unwrapping, packing, baking, weights, hairs, clip, .glb writer. Its spec says solid.file("raw.npz") is "thinned, unwrapped, its fine form and colours baked", and it has bones, fur and clips. I tried none of these. I read about them and kept to my own, since I wanted to paint every texel by its place on the hand and did not know if its charts could be had back. Not tried, so not "bad".
5. Waited for
- My own paint at 4096: about 4 to 10 minutes a time, five full runs that finished, one more lost at once to an indent error. The computer was shared (load 6 to 12).
- My mesh build: 65 to 110 s, about eight times. Relay-art itself: 1 to 10 s for view, check, rig; renders in sets of 4 to 6 took up to a few minutes under load.
6. By part
- Skin form: signed field of posed bones with profiles; four rounds of shape, then fine form as height in mm. Went wrong at finger gaps and where two fingers' skins meet.
- Skin detail: cell net on the back, ridges on the palm side, creases, pores, veins, a cut; six rounds of paint. Still wrong: the change from print ridges to back skin is too sharp in places.
- Nails: separate plates in a cut bed; three rounds. Still a dark, rather even ring round them.
- Hair: 720 thin strips of 5 triangles, two tries. Sparse and stiff at very close range.
- Folds (sleeve): a formula round the arm, two tries. They read as regular pleats, not hanging cloth.
- Bones and clip: 17 bones, Spanner_Pull, 2.4 s, starts and ends in the same pose; three tries. Wrist and knuckles seen only in clay, not close by.
- No eyes.
7. The three worst things now
- The base of the index finger, thumb side: print ridges end in a hard edge against the back skin.
- The gathered sleeve under the cuff band: folds too even, simpler than the hand.
- The web between ring and little finger: a height jump there. I hid the glint by making the grease dull; mesh smoothing and a normal-map mend did not cure it.
8. What would have made it most better
- One call that takes my mesh with my charts and pictures, and says where in the baked normal map or at chart edges the shading jumps, with the place in metres. I spent the last half hour on such a spot by guess.
Note: check and rig were run on the final file. Left standing: the two hidden holes, one_sided nails, uv_stretch on the sleeve (17 %, to 3.4 to 1), uv_overlap on 0.16 % of it.
