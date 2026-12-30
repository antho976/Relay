# Barn owl: what happened

**1. Right, and it changed what I did**
- "ERROR turned: 569 edges whose two faces look opposite ways: 289 at (0.036, -0.022, 0.309)": my winding test ran per triangle, on cards bent over the eye. Now per card. "turned" went away, "against" went from 334 to 254 faces (264 now).
- "flat: 288 triangles without area ... they make black dots and spoil tangents": poles of my tubes; taken out.
- "uv_lost: M_Body: 1800 triangles have no place in the picture": the sheets under the wings had no width in UV; given some.
- "one_sided: 9 of 3959 open sheets": M_Body made doubleSided.
- "ERROR clip: wing_hand_l is 1.2 cm inside the body at 6.93 s" and "ERROR torn": the wing shuffle made smaller, the wrist joint moved out. Still a warning: 0.5 cm left, 0.7 cm right.
- From spec: "paint laid as thousands of small marks, each with its own colour, turn and cause": every feather is painted barb by barb.

**2. Wrong, useless, costly, or not got**
- "sides: left and right are not mirror images: eyelid_l by 5.9 cm": the head is turned, as asked; nothing to mend.
- "uv_overlap 100 %", "uv_pieces: 3950 UV pieces ... Fix: fewer and larger pieces": feather cards share an atlas on purpose. It has no word for that.
- "hole: 36 holes": backs of eyeballs and hidden ends. "clip: wing_hand_l": a joint a few mm under feathers.
- `view` of a 105,000 triangle clay took 41 s, and laid out most of its 1855x4914 picture as empty ground.
- The first render, with no seconds=, took 121 s. "draft=True is a quick look" came in the answer; I used seconds=35 and never tried draft.
- Several cameras in one call: my own timeout cut it off and only the first picture was there. Afterwards one camera a call.

**3. Faults I found by looking, of which it said nothing**
- White flank feathers, then the body itself, through the closed wing (four rounds).
- Eyeball showing outside its rim; the shut lid hidden inside the bulge of the eye: the blink did nothing, and the clip check was silent.
- White spikes past the face's edge; brown neck feathers in the cheeks; throat through the turned chin; bare forehead notch; bare sheets by the wing tips; toes open at the claw; the bill too long and bare.
- A mask or count wrong by one broke my build, and I judged three pictures of the old file before I saw it (my own fault: errors hidden).

**4. Written by myself though it could have done it**
- Smooth union and meshing (clay), bones and clip (Figure, clip.aim, plant), eyes (f.eye), glTF writing. Not tried: seen in the spec. I wanted each feather fixed to its bone and the posed head as the rest pose, and thought a recipe would thin or unwrap my cards again. That is a guess, not something I tested.
- Strips for feathers: the spec's search for "feathers on my own mesh" named f.bird, forge.wing, forge.blade; the first is barred here, the others make one wing or feather, not a coat laid on my surface.

**5. Waiting**
- About 35 renders of 35 to 85 s each, and the first of 121 s.
- My own feather atlas: over 2 min alone, about 4 min when others used the computer (load 14); twice in full after the first, then I kept each feather in a file.
- In all perhaps half of the hour and three quarters.

**6. By part**
- Eyes: own spheres, rim, skin band, lid on a bone. Five tries. Wrong: rim too thick, ball outside it, lid hidden. Still: iris nearly black with little depth, no wet line, a pale ring of skin round the eye.
- Feathers: about 3,900 own cards over a field, 190 painted. About ten rounds. Wrong: like fish scales at first, too lifted, too few barbs loose. Still: breast reads as scales in hard sun; no loose down.
- Skin: feet painted by pixel (cells and scutes, normal map). Three tries. Still: toes a little like sausages, knuckles weak, no wrinkles at the joints.
- Folds: none.
- Bones and clip: 40 bones, 8 s loop (looks round, bobs, blinks, shuffles wings), feet held by own two-bone solve. Two tries. Still: wing shuffle small, jaw bone never moves, neck feathers only turn, they don't ruffle. I saw the clip as stills, not running.

**7. The three worst things**
1. Shoulders: the white and buff feathers over the front of the wing end in ragged tufts, not a soft change of colour.
2. The ruff seen from behind and the side: parallel tan stripes with visible roots, a band stuck to the head.
3. Breast and nape: feathers too even in size and tilt, so scaly from near by.

**8. What would have helped most**
- A check that names what pokes through what in the rest pose ("white feathers of the flank come through the wing at x, y, z"). It has this for bones in a clip, not for one layer of feathers under another.
