1. RIGHT, AND CHANGED WHAT I DID
- render: "through an opening of Chitin one sees the back of a wall, 0.048 cm2, near trunk ... give such a wall an inside". True: the seam between the
  wing cases was open to the inside. I put a dark back under it, closed the breast ahead, made the material doubleSided.
- check: "ERROR torn: one sees into Chitin ... near abdomen at (0.002, 0.024, 0.004), at 1.87 s ... seen from behind". True place, true cause: the belly
  stopped 2 mm before the tip. I drew it on to the tip. The clip then passed.
- check: "uv_stretch: stretched more than 1.35 to 1 on 54 % of the surface, up to 12 to 1". I evened the UV steps over the skin: 33 %, up to 7.4 to 1.
- check: "ERROR budget: 122844 triangles, over the 120000 budget". Fewer hairs; now 119436.
2. WRONG, USELESS, OR COST TIME; ASKED AND NOT GOT
- "hole: 249 holes" and "3507 small parts are open": nearly all are hair roots standing in the skin and UV seams. No way found to say "these are hairs".
- "uv_lost: 34506 triangles have no place in the picture": the hairs, each on one colour lane on purpose. Same for "3969 UV pieces".
- torn's Fix: "nothing was left out of it there, so hide= does not help: more room or length in what lies over it, or bend that joint less". Wrong cure:
  it was a sheet too short, in every frame, not a bent joint.
- render with clip= at top level: "render() has no option `clip`; it takes of, mats, light ..". The right form is of={"of", "clip", "time"}; the error
  could have said so.
- spec "bones on my own mesh from python" answered with solid.file and three unrelated ways (basket, skull). I did not find a page on bringing a mesh
  with my own bones and clip, so I wrote the glTF myself.
3. FAULTS I FOUND MYSELF, IT SAID NOTHING
- Head crests with torn, jagged edges, like folded paper. Chalk-coloured dust lines in every furrow. Wing cases that looked like polished wood, then
  like orange peel. The seam gap drawn far too wide (points not on the fold). Shin spines like stacked collars. Jaw teeth that ran round the jaw as ribs.
  Shield-plate (scutellum) like a button. Body too low, legs too thin. Eye like a glass bead.
- By my own numbers: claws hung 0.12 mm above the ground.
4. WRITTEN BY ME THAT IT COULD HAVE DONE
- Shade (AO) baking, normal baking, UV packing: it has them (adopt, solid.file). Not tried: my skins are functions, so I could work out every texel
  exactly, and a thinning step would have moved my rows of points.
- Bones, feet solved to the ground, clip: Figure, c.reach, c.plant exist. Not tried; I wanted rigid plates on exact frames and one file from one program.
- Hair: groom() not tried; I wanted short stiff bristles on chosen places, as stems.
  So: found, not tried, not a verdict on them.
5. WAITS
- First look, 4 views at 900 px, light "product" with a floor: 3 min 17 s. The same as draft with floor: stopped by me after 110 s.
- After that drafts without floor: about 12 to 90 s for 2 or 4 views, seven times. film: under 1 s. check: a few seconds.
- My own build was the longest: 70 to 85 s at 2048 (four times), 4 to 5 min at 4096 (three times).
6. BY SUBJECT
- Eyes: a ball with hexagon facets in the normal map and a ledge over it. 2 tries. First stood out like a bead. Still: facets show only very near,
  and the ledge looks laid on, not grown.
- Hair: 3752 three-sided stems, rooted in the skin, moving with its bone. 2 tries (first 15 triangles each, 82000 in all, far too many). Still too thin a
  coat under the breast, where the real beetle has dense golden down; some single hairs on the jaws look like straw.
- Skin and fine detail: pores, cell pattern, scratches, dust, worked out per texel at 35 texels a mm. 4 tries. Went wrong as wood grain, as leather, as
  chalk lines. Still: pores are rather alike in size.
- Folds: only the joint skin (neck, waist, jaw sockets), plain tubes with rough paint. Hardly seen, not really folded.
- Bones and clip: 61 bones, each plate stiff on one; clip Threat, 3.8 s: crouch, rear up with jaws and fore legs spread, strike, snap, settle. 1 try and
  small changes. I looked at stills of it (a strip of 8 and one time in paint), never at the moment of the snap at 1.86 s, nor at it moving.
7. THE THREE WORST THINGS
- The knees: thigh ends in a plain knob and the shin comes out of it with no real hinge. All six.
- The underside: big smooth shapes, thin hair, coxae like plain eggs. From below it is clearly the weakest side.
- The jaw roots: the jaw goes into the front of the head as a round end, with no socket rim round it.
8. ONE THING
- A look that judges form by itself: "this crest is jagged", "these spines wrap round the leg", "this reads as wood". All that made the piece better I had
  to see in pictures; its words were about holes, budgets and UVs.
