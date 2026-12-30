# Old fisherman: what happened (own numpy + Pillow, relay-art for looking and checking only)
1. Right, and it changed what I did
- `check`: "torn: one sees into Trousers, its wrong side out or a hole in it ... near calf_l": the legs ended above the boot's rim. I added an end that goes down into the boot (first version stuck out through the boot's front, found by eye).
- `check`: "turned: 104 edges whose two faces look opposite ways: 27 at (-0.084, -0.132, 0.766) ... on Shirt": the turned-in hem was wound the wrong way. Fixed, gone in the next check.
- render sheet: "torn: Shirt is drawn out to 22 times its length, 166 cm2, near upperarm_r": I evened the weights along the cloth and lowered the elbow; now 11 times, 53 cm2.
- `check` "min ... -0.004": boots stood 4 mm under the floor. Raised.
- spec: "form far finer than what is delivered ... paint laid as thousands of small marks, each with its own colour, turn and cause". I worked that way.
2. Wrong, useless, or cost time
- "budget: 164396 triangles, over the 120000 budget of class default" and "texture_memory: 166.7 MB ... most is 90": true numbers, a default limit; I left both as they are.
- "Fix: f.twist() before done()" for a file no recipe made: no use to me as said.
- "one sees into Trousers" still stands (6.9 cm2) after the end piece; I could not tell from the words which edge it means. I left it.
- render() "has no option `clip`": it goes inside of={..}. One wasted call; its list of options does not say where clip went.
- spec "eyes on my own head mesh", "strands on my own mesh", "bones on my own mesh" each answered with the general first page, not with a way for a mesh of one's own in code. The way in is a recipe (solid.file, f.base); I read that and went my own way.
- Asked for nothing else and refused nothing.
3. Faults I found that it had not named
- By eye: cheekbones out past the ears, nose underside striped (my rays jumped from tip to lip), eye patches wound inside out, ear with a slit through it, thin beard, stretched look of the check at the shoulders, jumper through the shirt in the clip, trousers through the shirt's tails, trouser end through the boot front, black hole at the boot's toe.
- By own code: the raised hand was about 4 cm inside the cap for the whole hold (hand points against the head's form). Neither check nor sheet said it, though it is the clip's main moment.
- By own code: the shirt's hem fell 8 cm because the skirt shape was wrong, not because the cloth stretched.
- By own code: many wrinkles were drawn off the surface and so did nothing.
4. Written by me, it could have done
- Cloth fall, baking, unwrapping, two-bone reach for legs and arm, twist bones, planting feet, hair cards, sky shading. I did not try any of these in it. Reason: one pipeline with known uv and weights by place seemed surer than handing a mesh over and getting another back. Not tried, so I can't say they are bad.
5. Waits
- Its pictures: 9 s to 255 s each, about 25 of them; near views of hair and head 50 to 130 s as drafts, one not-draft head pair 255 s. Two runs hit my own time limit while the computer was busy (load up to 17), one of them gave no picture.
- My own bake: 7.5 min at half size, 22 min at full size, once each, plus parts of it; building 45 to 105 s, about 12 times. The shirt's fall 90 s, 3 times.
6. How each was made
- Eyes: balls with a bulge, own painted iris; lids are rings of points round the opening; own two bones. 2 tries (first stared, too bright). Still: no blink, no wet edge mesh.
- Hair: about 3000 flat cards on own strand picture (beard, moustache, brows, lashes, nape). 3 tries: thin and blocky, then denser and finer, then soft at the edges. Still: brows look like a pasted brush at the inner ends; beard locks end bluntly.
- Skin: form from a distance field, wrinkles as strokes, pores and lines as height, colour by place. 3 tries. Still: spots on the hands too even; crow's feet weak.
- Folds: own cloth fall in numpy, shirt 3 runs, trousers 3 runs (first had rays hitting the other leg). Folds then deepened by code. Still: a knot of cloth at each cuff.
- Bones: 60, Unreal names, weights by place, then evened on the shirt. 2 tries.
- Clip "LookOut", 7 s, loops: breathes, shifts weight, shades his eyes, looks over the water. Movement right the first time; hand in the cap until the end, elbow too high once.
7. The three worst things
- The shirt under the raised right arm (armpit and front of the shoulder): cloth is pulled into a web.
- The inner ends of the eyebrows: grey patches rather than hairs.
- The collar: a band that runs down to a V like a shawl, no true points; the top button sits sunk where it ends.
8. The one thing
- In `check` and in the clip sheet: "hand_r is 4 cm inside the cap from 1.9 s to 4.9 s". One part of the same figure inside another, by clip, with time and depth, for a file that no recipe made.
