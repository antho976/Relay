# Deep-sea fish with clear skin: what happened

1. **Right, and it changed the work**
- check: "loose: a piece of Inner hangs in the air, a centimetre or more from anything, near jaw at (-0.004, -0.183, 0.092)". True: my lower teeth stood over the hollow of the jaw, not on the lip. I had looked at that mouth in at least five pictures and not seen it. I wrote a search for the crest of the lip and moved both rows; the finding went away. (The same finding, two checks earlier, I read past.)
- check: "root: the root root stands 0.12 m from the origin. Fix: put the root bone on the floor at the origin". Done; the bobbing moved to the body bone.
- spec: "What judges of game art scored highest: form far finer than what is delivered ... paint laid as thousands of small marks, each with its own colour, turn and cause". I built the paint that way (pigment cells, flecks, pores, each with its own number).
- Thinning my own mesh (`solid.file` + `done(tris=)`): skull 142820 -> 20941, skin 81500 -> 36000, in seconds, with nothing visibly lost but the eye rim (see 3).
- render: "it is noisy still (0.081 where 0.04 was asked ..)" told me the grain was the picture's, not the model's.

2. **Wrong, useless, or it cost time**
- "ERROR torn: one sees into Fins, its wrong side out or a hole in it ... near pelvic_r", with "rig_ok":false. It is a fin: one double-sided sheet, meant to be seen from both sides. Material Fins has doubleSided set. It never went away, and only one of seven fins was named. I left it.
- `export` with two --accept entries for a mesh that needed neither wrote no file, and my script had not printed the answer. Leaving --accept out worked. I did not find out its words.
- `film deepsea.glb Hover_Swim` was refused although the help line reads "film <file|recipe> [clip=Walk ..]": my misreading, two calls lost, one because I had hidden its errors.
- `render .. clip=` is refused; the clip goes inside of=[{..}]. The refusal lists the options but does not say where clip belongs.
- film shows the figure as flat clay: no use for judging clear skin in motion.
- Not got: a word on whether the skin is clear enough, or how much of what is inside can be seen. That was the whole task.

3. **Faults I found by looking, of which it said nothing**
- Skin far too foggy: my paint took too much off the transmission, and roughness .17 blurred everything behind it. Three rounds (.17, .065, .034).
- Jagged, many-cornered eye rim after thinning to 36000. Covered with a modelled eyelid ring.
- Upper jaw bone sticking out at the hinge, and jaw bone looking into the throat. Clipped by the skin's own shape.
- Lower jaw bone was a full pan and not two bars; the body ended in a flat disc; red vessels poked out of the belly; veins in the skin read as handwriting.
- Stomach, liver and roe ran together into one orange patch; recoloured and given darker edges.

4. **Written myself though it could have done it**
- Surface meshing from distance fields, unwrapping, packing, normal baking, tangents, the .glb writer, bones, weights and clip. The shape and paint were to be my own Python. For baking, bones and clip I did not try its own way: I read "figures" and "clips" but my output was cut in the middle, I did not read the rest, and I trusted my own code for 26 kinds of paint in three materials. So: not tried, not "tried and bad".
- Eyes: modelled myself; I never looked up its eyes.

5. **Waiting**
- Renders: about 20 calls. 10 to 45 s for the bare meshes, 70 to 160 s a picture once the skin was clear; other work ran on the computer (load up to 12). Roughly 35 minutes in all.
- My own code: first skull over 110 s and stopped, 25 s after a lookup table. Bakes 1 to 2.5 min at half size, 7 to 8 min at full size, twice.
- Once a render and a thinning of mine stood in each other's way: some 4 minutes.

6. **Eyes, skin, folds, bones and clip**
- Eyes: lathed ball with recessed iris, painted fibres, separate clear cornea. Good at the first try; the rim round them took three (thin shell, thicker shell, ring).
- Skin: one clear shell, painted transmission, pigment cells, muscle bands, pores. Four rounds, all about clearness. Still wrong: seen from near the pigment cells are angular specks, not stars.
- Folds: only at the jaw hinge, the gill cover and the lips; faint, mostly lost under the shine.
- Hair, fur, feathers: none. Gill filaments and fin rays are real geometry, first try; the fins' skin was made fuller once.
- Bones and clip: 33 bones, one 4 s loop (Hover_Swim: swimming wave, breathing jaw and gill covers, heartbeat, fins, barbel, a glance of the eyes). Two rounds of angles. Judged from 8 clay frames and one moment in colour, never as a moving picture.

7. **The three worst things now**
- The end of the body at the tail fin: a blunt, pale block where the rays begin.
- Forehead and snout: under studio lamps the shine is hard and broken and reads as glass more than wet flesh.
- Fin edges: bare ray ends stand out as a comb of spikes, most of all on the breast fins and tail.
(Also: 192917 triangles, above the usual budget of 120000 in its checks. I chose that.)

8. **One thing that would have helped most**
- A quick true-colour look (a few seconds) through clear skin, with a number for how much of what lies behind reaches the eye. Fog was the largest fault, and each look at it cost 1.5 to 2.5 minutes.
