# Words after the grazer
1. RIGHT, AND IT CHANGED THE WORK
- "its skin goes through itself, 6.6 cm2, near ear_02_l": the rim of my ear curled over at its tip (my cup did not shrink with the width). I thickened it, then, when the clip still said "one sees into Grazer_Hide .. near ear_02_l", rebuilt the ear.
- "drawn out to 8 times its length, near tail_03 at (0.05, 1.06, 0.90)": rump points hung on the tail bone. Mended in my weights. Same again for belly points on a middle leg ("near spine_02 at (0.12, 0.02, 0.49)").
- "drawn out to 16 times .. near head": the jaw opened far too wide for closed lips. I made the chewing about a third as large.
- "one sees into .. near chest at (-0.01, -0.56, 0.66), at 8.87 s": the dewlap swung into the chest. I had the cut between neck and chest leaning the wrong way.
- "What judges of game art scored highest .. form far finer than what is delivered, .. then baked; .. small marks, each with its own colour, turn and cause": I worked that way.
- It refused my trial export: "accept torn: why "test" is no reason". Fair; the final export went through with nothing accepted.
2. WRONG, USELESS, OR COST TIME
- done(tris=60000) on a Figure with a solid.file sculpt gave 11992 triangles, and .fewer(tris=70000) gave 11864, with no word why. As an Asset the same call was exact.
- "SK_Grazer is a figure: texels are of an Asset": so I could not paint my own pixels on a figure, and had to go Asset, then .glb, then f.base.
- view has "no option clip": no near look at a posed place without a path-traced render. I wrote pose.py for it, got it wrong once (points shared by three materials moved three times), and lost some minutes.
- "11 edges have three faces or more" (5 at the end, at the ear root): told each time, never where all of them are; I did not mend them.
- "hole: 2 holes .. on Grazer_Eye": the open back of the eyeballs, inside the head. Not a fault.
- Spec searches such as "f.add solid no bone weights auto" or "eyes on a creature of my own" gave pointers, not an answer.
3. FAULTS IT SAID NOTHING OF (found by looking or by my own code)
- First body: sausages for brow and cheekbone, balls for shoulders; then all of it over-melted. Folds that ran in rings like a map's height lines, on flank and rump. A hard edge behind the thigh.
- Hoof nails like bowling balls; skin like dried mud, outlined plate by plate; scars as straight white dashes; leg bars like socks.
- Sail veins that were loops, not branches; a woven pattern on horn and nails (noise finer than a pixel); a crumb floating in a tear of the sail (28 triangles taken out by my code).
- Dark leg bars that had run onto the belly; pupil washed grey by a second coat of shine; beard and dewlap fringe like combs.
4. WRITTEN BY ME THOUGH IT COULD HAVE DONE IT
- Shape and paint: asked for so. The clay calls would have done much of the form.
- Weights and bone places: f.rig() finds bones and hangs the skin by itself. Not tried: jaw, lids, sail stays and three pairs of legs wanted my own say, and I did not trust it with a closed mouth or a sail.
- Strands: f.groom (mane, lashes, fur) not tried; I took it to want a head of its own kinds. Not tested, so I do not know.
- Eyes: f.eye() / f.eyes(close=True) not tried; I wanted lids shaped with the skull, and a level pupil.
- A splat viewer in numpy: clay from four sides in a few seconds, before any .glb existed.
5. WAITING (the machine was shared, load 8 to 13 on 4 cores)
- My sculpt at 4.6 mm: 2.5 to 3 min, three full times, more that I broke off. My paint, 12 million pixels: 7 to 9 min, three times: the longest wait.
- build of the sculpt 2 to 3 min, three times; texels 6 to 90 s; export about 40 s; draft renders 1 to 2 min a picture. Figure build, film, check, convert: 5 to 20 s, very good.
6. PART BY PART
- Eyes: my ball with a swollen cornea and painted iris, lids cut into the skull, a bone each for lid and eye. Two sizes, two pupils. Still: iris is painted flat, no real depth behind the cornea; the wet line is only a shiny rim.
- Hair: cards along my own paths, my own strand picture. Three tries. Still: the ear's hair stands in a row; beard thin and dark; the mane has a clear edge at its foot.
- Skin: a net of creases, pebbles, fine cross creases, each plate its own tint, as colour and height by the pixel. Three tries (mud, then leather). Still: head and body skin differ in kind, seen where the cheek meets the neck.
- Folds: moved in the sculpt, then baked. Four tries. Still: the flank folds run too much side by side, and those round the eye are rings.
- Bones and clip: 64 bones, my weights, five mendings. Clip "Graze", 10 s loop: my keys, the program's c.plant() for the feet. It passes. Still: no breath in the ribs, no step, no shift of weight worth the name; the skin of the throat bunches when the head is down.
- Not seen: the clip in colour on the last mesh (only clay film; in colour one moment, 1.95 s, on the mesh before it).
7. THE THREE WORST THINGS
- The trunk, from the side: a plain barrel, cow and goat borrowed; ribs, hip and the girdle of the middle legs hardly show.
- The sail: light does not pass through it. On the shaded side it goes flat brown; its tears are straight slots.
- The ears and the beard from near: thin strips set in rows, not hair that grows there.
8. ONE THING: a quick look (seconds, shaded, painted) at any place, in any moment of a clip, of my own mesh with my own paint, from the start. And texels of a figure, so that shape, paint and bones stay in one recipe.
