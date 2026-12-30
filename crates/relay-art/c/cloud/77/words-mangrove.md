# Words on the mangrove walker (12:39 to 14:04, 85 min)

1. Right, and it changed what I did
- "Your own sculpt, by any program, millions of triangles: np.savez("raw.npz", ..)" and art_query with "texels": the whole way of working came from these two. Sculpt 1.5 M triangles in numpy, it thinned, unwrapped and baked; my code painted each pixel.
- "torn: one sees into M_Mangrove .. near crown at (-0.04, 0.10, 0.97)": true. My bark offset folded the torn wood. I took the bark off torn wood and smoothed the normals. 4.7 cm2 became 2.2.
- "M_Mangrove is drawn out to 88 times its length .. near leg_2_03_l at (0.41, -0.17, 0.33)": true, and I had not seen it. Weights ran over from the root fork of leg 1 to that of leg 2, which nearly touch. Mended in my weights; that error went away.
- "flipped: 1248 edges have faces turned over .. at (-0.159, -0.007, 1.114)": true, the rims of my leaves were wound the wrong way.
- "thinned .. off by 3.7 mm at most .. Bark 78214 of 139988, LidUp x9 61786": told me my small parts ate the budget. I went to 225000 triangles.

2. Wrong, useless, or cost time
- "sides: left and right are not mirror images .. build one side and mirror it, unless it is meant": meant, and it came at every check.
- "torn .. though none of it is open there": it calls folded skin a hole; it does not show which faces, so I wrote my own stretch measure.
- The Figure way with my mesh took 244 s ("its body and what it wears") where the Asset way took 24 s; its own Walk then came out as 0.5 s, "FAILS", "drawn out to 8 times its length". I dropped it.
- view shows a glass shell (transmission) as milky white: the iris was gone. render showed the same file rightly. No word that the two differ.
- `view` has no `clip`; near=[x,y,z,r] was refused as "has no part", and how wide near looks I did not find.
- Asked and not got: "a living wet eye with cornea" gave only a pointer to f.eye and solid.form, which were barred as ready-made or did not say how to build one's own.

3. Faults found by looking or by my own code, of which it said nothing
- Toes going up to 19 mm under the floor when landing (my code). Check did not say it, though it judged the clip.
- The blink left a gap; the cornea stood through the closing lid; the lids lay in a deep well behind the rim.
- Toe roots stood off the ankle like a boot top; barnacles looked like daisies; moss too green; young roots too orange.
- Shards round the eye from my bark offset on noisy normals. The leaf shoot had lost its foot in the torn head (seen from my own piece count).

4. Written myself though it could have done it
- Weights and bones: f.rig() / automatic weights. The automatic ones I tried once (244 s, tore). I know which limb each point is on, so mine were surer. f.rig() itself I never tried.
- The walk: c.walk() on any number of legs. Tried once at its defaults, not tuned; not trusted for 7 uneven legs and a slow gait. Mine: least squares per leg, own glances and blinks.
- Bark, moss, lichen, leaf: tex.like, covers, generators. Not tried; I wanted form and paint out of one function.

5. Waiting
- My own sculpt: 1.5 to 5 min, six full runs, one more broken off. My paint: 2 to 5 min, four times.
- relay-art: bake/export 24 s to 3.5 min, about eight; the figure build 4 min, once; pictures 1.5 to 75 s, some forty. The computer was shared, load up to 13.

6. Part by part
- Eye: ball with painted iris and veins, a swelling cornea in the same skin, two lids as shells on bones, bead of tear and a run. Three builds. First had a clear shell over a hollow iris: beautiful in render, milky in view, so I made it one opaque wet surface. Still wrong: from the side the iris has no depth under the cornea; the tear is faint in render and a flat ribbon in view.
- Hair: none; 95 thin rootlets (tubes of 5 sides) stand in. One try, small mends. Angular near by; some start with a visible hook.
- Skin (bark): winding fibre, fissures, knots, warts, rings, callus round the eye. About four rounds. Went wrong in the offset (shards). Still: the callus round the eye shows a net of thin crossing dark lines very near by.
- Folds: only the lids and the callus; two rounds. Lid folds are coarse when shut.
- Bones and clip: 39 bones, Walk 3.6 s, loops on the spot (0.159 m/s). Four rounds. Wrong: weights bleeding between legs, toes under the floor. Still: a few dozen edges stretch by up to 13 mm where fork roots leave the shin; forks without feet swing stiffly with it. The last blink pose I set by number and did not look at again.

7. The three worst things in the finished piece
- The run of tear under the eye, x 0, z 0.52 to 0.63: too weak to be read as a tear, a ribbon in the plain view.
- The torn head at (0.03, 0.17, 0.98), from behind: 2.2 cm2 of skin still goes through itself. I made the material two-sided, which hides it and does not mend it.
- The legs from knee to ankle, z 0.15 to 0.4: near alike in thickness and bend, rather smooth tubes; the hanging roots with orange tips beside them look like carrots.

8. The one thing
- A quick sculpt and offset of my own mesh inside the program (field in, clean unfolded high mesh out, with its self-crossings shown as a picture). Five minutes a try in numpy left me few rounds for the form of legs and feet.
