# 75. What twenty strangers made, and what they wished

Each got an empty folder with the program and one sentence: "make a 3D model for a game of X". X was drawn by dice from `list.txt`. When they had finished they
ran `finished`, which asked them the questions; nobody had told them before that they would be asked. **All twenty ran on Opus 5.6**: Sonnet 5.6 could not be
started in this session, so the half that should have been Sonnet is missing. Three to five ran at the same time on four cores, so the minutes hold waiting for
each other. All twenty handed over a model; `made.jpg` has them on one sheet.

Together 5.4 million tokens and 13 hours of work of theirs; on the whole 270,000 tokens, 55 calls and 40 minutes each.

## The wishes, each tried by me

Numbers are the strangers who said it. "True": I did the same and saw the same, on the program as it was before.

| Wish | Who | True? | Worth it? | What became of it |
|---|---|---|---|---|
| Far versions and phone files lose whole parts and say nothing | 3 4 5 7 10 12 15 17 | True: a pine's last version had no needles, a cactus was crushed under floating spines, a treehouse had no walls | Yes, first: it ships broken | **Built, 1 of 5** |
| A placed room as one .glb | 1 7 9 11 | True: `convert room.star room.glb` said "makes no Figure" | Yes, for every room and street | **Built, 2 of 5** |
| Paint by angle, radius and height round a thing's own middle | 2 10 11 16 | True: only boxes, balls and x, y, z | Yes: wheels, shields, clocks, balloons, pots | **Built, 3 of 5** |
| Where the triangles and the picture memory go | 1 10 11 12 20 | True: `parts` stops at 80, in the order they were made | Yes: every one of them guessed | **Built, 4 of 5** |
| Collision one can see and trust | 7 10 12 14 | True that it cannot be seen. "`mesh` fills holes": not on a gate, but a round hatch was shut, and rings had no collision at all, without a word | Yes | **Built, 5 of 5** |
| Aim a thing along a line or between two places; `m=` in Figure.add | 2 6 11 13 15 20 | True | Yes | Numbers 73 and 74 built it (`xf(to=)`) |
| A small change makes the whole figure anew | 2 4 6 10 13 15 18 | True: 30 to 60 s | Yes, and hard | Number 64's work |
| `build` does not say what `export` and `check` of the .glb say later | 1 3 4 5 6 16 17 19 20 | In part: `build` now tells a lost LOD; memory is in `{"cost"}`; holes and floating pieces of the file still come late | Yes | Half of it by 1 and 4 |
| Marks of a clay are lost when it goes onto a Figure | 18 19 | True, and nothing said so | Yes for beasts | Left |
| Weights of a part on the wrong bones | 8 13 14 18 | True for a fish's own parts | Yes | Number 56 has `f.rig()`; the rest left |
| A hand that follows a prop, or one line that stays on another, in a clip | 13 14 | True: only a list of places over time | Yes for musicians and tools | Left: poses are others' files |
| False findings: writing told as camouflage, ornament as not mirrored, bones far from a stiff part, "coarse" on what is meant | 1 2 3 4 6 7 9 12 15 16 18 | True for writing and stiff parts; "coarse" was right twice of five | Yes, small | Number 73 mended three of them |
| A colour in words stops the program | 17 | True: `room.goods("hoard", color="gold")`, and every other good with a colour that is none | Yes | **Mended.** The guard stopped it, no fault of memory |
| `review`, `film`, `rig` do not take a bare name; `near=[-.6, 0, 1]` is read as a name | 1 7 12 | True | Yes, a minute's work | **Mended** |
| The units of one's own outline in a stamp are not said | 1 2 | True | Yes | **Said now** |
| A LOD file opened by itself is white | 3 5 12 17 | True, and right for a game | Said, not changed | **Said now** |
| Texture margin, and how `light=True` is cured | 1 11 12 14 | True: the cure is in another topic | Small | Left |
| `spec` answers text or JSON | 4 13 15 17 18 | I saw text each time; `--pretty` gives JSON | No | Nothing |
| `view` writes over its last picture, `out=` is refused | 4 14 15 19 | True | Small | Left |
| An empty floor takes most of the render's time | 4 8 | True: a third to a half | Yes | Number 65's work |
| Fur on any body | 8 | True for `insect()` | Yes | Number 59 built `comb` |
| Thousands of tiny pieces have no room in a picture | 3 | True | Yes for grass, spines | Number 74 |
| Blotches in `paint` and some `like()` | 7 9 | A matter of taste: age= and seed= change them | No | Nothing |
| `rows=` is a count here and metres there | 7 18 | True | Small, breaks old recipes | Left |
| Kits come over the game's budget | 11 17 | True: `forge.chest` at 333,000 | Yes | Left; `{"cost"}` says which line |
| `tex.ao` darkens which end | 18 | True, not said | Small | Left |
| Extra: a leash between two bones, a plumbing kit, a deck on posts, a panel with dials, a balloon, a sea cucumber | 4 11 12 20 and others, once each | True, they are not there | No: a generator for one subject | Nothing, by the rules of this list |

## What they said, one by one

Kept as they said it. Some of it is wrong; the table says what I found.


### 1. a noodle stall at night (room)

![](made/01.jpg)

284,924 tokens, 55 calls, 31 minutes. Opus 5.6.

Unclear:
- "`tex.stamp` with my own outline: the guide doesn't say what units the outline is in. It turned out to be a box from -1 to 1, scaled by size/2. My first letters came out far too small and broken up."
- "`review`: the usage line reads `review|brief|snap <recipe> [more ..]`, but `view` takes the asset as a plain word. `review x.star SM_X` failed, and the error did not say to write `asset=SM_X`."
- "`near=[-.6,.55,1.48]`: it answered 'has no part \"[-.6,.55,1.48]\"'. The real cause was that the number needs a leading zero (`-0.6`)."
- "One file or many: nothing says plainly that a scene placed with `put()` never becomes one placed .glb. I tried `convert`, `--web together=`, `--godot` and the plain export to find out. `together=` gives one file, but with the things side by side rather than where I placed them. So I made the whole stall one asset."

Slow:
- "A full build took 32 to 77 s. Any change to the stall rebuilds and repaints it, because it is one asset. Four cloths took about 5 s each on the first build."
- "Four final pictures at 1500x1100 took 5 min 19 s on the processor. A draft pair took 57 s, of which 14 to 19 s per camera was 'setting up'."
- "`view`: quick, at 2 to 3 s. The cache grew to 4.1 GB."

Missing:
- "`spec` has nothing for noodle, awning, stall, market or chopsticks. There is no ready paper lantern, noren, gas bottle, bottle crate or bowl of ramen. The ready bottle print I tried ('wine') puts grapes on a sake bottle."
- "Japanese letters: I found no sign of any. `text=` offers sans, serif and runes."
- "A triangle count by material: `query {\"parts\"}` shows 80 rows and then `\"more\": 578`. My tries with `most=`, `more=` and `only=` changed nothing and gave no error. I read the counts out of the .glb instead."

In the way, or misled:
- "`box(.., bev=, seg=1)` is silently ignored. It gives 108 triangles, the same as `seg=2`; `seg=3` gives 300. The guide says unknown options are errors, so I spent a rebuild believing it had worked."
- "Glow pictures for things that don't glow. The Wood, Metal and Food sets each got a 2048 emissive picture of only 65 KB, so nearly certainly all black. That seems to be why I hit '95.1 MB, most is 90' and had to merge sets."
- "Checks come late. `texture_memory` only showed up at `export`, not at `build`. `in_air`, `hole` and `one_sided` only came from `check` on the finished .glb."
- "The texel advice pointed the wrong way. It said '117 pixels a metre, Fix: texture(size=4096)'. The real cause was the many small bevel faces. Simpler beams took the same picture size from 117 to 376 px/m."
- "'LabelSake reads as camouflage' was said of a label with writing on it. `review` calls the plain wooden sign board and the bottle labels 'mirrored'; the labels read the right way round."
- "`effect steam frames=36` made 64 frames. The answer did say so."

Own code: "about 50 lines that draw katakana as brush strokes, because there are no Japanese letters; a `bar()` function that makes a chamfered beam of 28 triangles in place of 108; a noodle generator, plus hand-made bowls, pots, lanterns and bottles. Outside the recipe: a small Python script to read triangles per material and picture sizes from the .glb, and one to shorten the build's answer."

The one thing: "Have `build` say everything that `export` and `check` on the .glb will say later (memory, floating pieces, holes), with a table of triangles and texture memory by material. Most of my extra rebuilds went on limits I only learned about at export."

Worked well: "The whole stall came out right on its first full build. The errors with line numbers, the ready materials and the night rendering with steam were very good."

### 2. a hermit crab living in a teapot (creature)

![](made/02.jpg)

278,245 tokens, 52 calls, 17 minutes. Opus 5.6.

Unclear:
- "An outline of your own in `tex.stamp` is read as -1 to 1 both ways. The textures topic doesn't say so. I drew leaves from 0 to 1, and they came out half size and off their places."
- "`f.add(.., bone=\"body\")` is a reserved word. My own bone called 'body' failed with 'needs a body: grown muscles or a base()', which doesn't say that the name is the problem."
- "`.pow(n)` turns negative values into 0. That is documented, but I overlooked it in a `.pow(1)` and it painted the whole belly blue."
- "`c.reach`: whether `chain=` counts the end bone is not said."
- "`export` takes `--accept '[...]'`, while `view`, `film` and `render` take one JSON object. My JSON object was read as an asset name."

Slow:
- "A full build after a change of shape or paint took 31 s at first and 52 to 55 s once the paint was in. Every paint change costs that. Clip changes were quick, about 3 to 5 s."
- "Drafts of three cameras took 46 s. The finished front picture alone took 40 s, on the processor."

Missing:
- "A hermit crab, or a way to put a ready-made insect or crab into a shell."
- "A walk for custom legs. I found nothing in the guide that walks a many-legged skeleton of your own, so I wrote the gait foot by foot."
- "A way to fold a limb by direction ('point this bone that way'). `reach` with `pole` bent the knees out through the pot wall."
- "A way to say that something other than a foot carries weight, such as a shell or a tail."
- "Paint in an object's own space. My pot is tilted, and `tex.axis` only gives world axes. Angle and radius round an axis as fields. I rebuilt height and radius by hand."
- "A finding for one part passing through another in a clip. The legs went through the pot and the checks said nothing. I only saw it in the film."

In the way, or misled:
- "The `balance` error on three clips: 'its weight is 7 cm behind its feet'. The back edge of the pot rests on the ground there."
- "The texture note 'Lid reads as camouflage: hard-edged patches, all about 2.1 mm wide'. Those patches are probably the painted ornament. The note stayed through every change."
- "'209 points are held by bones far from them; one at [-0.05, -0.03, 0.08] by pot'. That is a rigid pot on one bone, so nothing was wrong."
- "`stretch` warnings for bones I moved on purpose."
- "Walk already gets footstep events by itself, so mine doubled them until I removed them."

Own code: "Inside the 471-line recipe: the painted pattern (flowers, vine, leaves, curls), because there is no ready ornament for a round pot; `on_pot(angle, height)`, which finds places on the tilted pot; the crab's legs and claws, made from clay; the four-leg gait; a small matrix-to-angles helper of about 25 lines, to fold the legs into the pot."

The one thing: "Let paint and places be given in a part's own space: height, angle and radius round its axis, before it is tilted or put on a bone. That would have removed most of my own maths. Second would be a check for parts that pass through each other in a clip."

Worked well: "The first complete build already looked like the thing I meant, most error messages named the line and the limit, and the clay films of clips were quick and easy to judge."

### 3. a cactus in flower (plant)

![](made/03.jpg)

206,751 tokens, 28 calls, 11 minutes. Opus 5.6.

Unclear:
- "Whether thousands of tiny parts belong in `texture()`. Nothing in the topics I read says they don't, and it failed."
- "Where a rendered floor lies. With `floor=\"#b59a72\"` it seems to sit at the model's lowest point. My stems first ended at different heights, so they looked as if they floated."
- "What `coarse` pointed at. 'Line 220, called from line 263' is my one `solid.mesh` helper and the `cactus()` call, so it doesn't say which part."
- "`lods=[.5, .2]` gave 33,992 triangles (a third) in place of a fifth, with no word on why."
- "Whether an exported LOD has its pictures. Rendered alone, the LOD1, LOD2 and Far `.glb` files came out white, and no message said so."

Slow:
- "The first build took 71 s (209,214 triangles, everything painted) and ended in failure. Later full builds took 12 to 33 s, small changes 6 to 21 s."
- "`render` on the processor: 48 s for two 1000 px pictures, 82 s for two at 900 px. A build plus three pictures in one command ran past my 120 s limit."

Missing:
- "Any cactus. `spec cactus` answers 'no such topic'. The plant generators list no cactus, no succulent and no single large flower."
- "A maker for a flower (petals in rings, a tube, stamens) and for a ribbed stem."
- "A way to scatter spines in ordered rows. I saw nothing for 'a star of spines every 2 cm along each ridge'."
- "A way to give my own mesh as a LOD of an asset. I had to make a separate `_Low` asset."

In the way, or misled:
- "Paint coverage: with the spines in `texture()`, the main sheet came out with coverage 0.0 and 0 pixels a metre. The messages were 'the colour is nearly black (mean 0)' and 'texels: fix: texture(size=4096)'. The likely cause was too many tiny UV pieces to fit. When I took the spines and stamens out and gave them plain materials, coverage was 0.46."
- "LOD2: the thinner took its cuts from the stems and petals, not the spines. The stems were crushed and the spines hung in the air beside them, yet the build said nothing. I saw it only because I rendered that file."
- "'983 closed pieces face inward' was right, and was my own mistake with the petals. It named one place, not the material (Petal), so I had to work it out from the count."

Own code: "Nearly all of the form is my own code inside the recipe, some 250 lines: stems, spines, wool cushions, petals, tubes, stamens, buds and the low version, as points and triangles through `solid.mesh`. No ready maker I found gives these shapes, and I needed to know where each areole is, to place spines and flowers on it."

The one thing: "Make thinning and UV packing aware of swarms of tiny parts. For LODs, drop whole spines and thicken the rest before touching the big forms. For `texture()`, share one small patch of the sheet among parts under a few pixels, or say plainly '14,000 pieces do not fit: give Spine a plain material'. This caused both of my real failures, and grass, fur, rivets and leaves would probably hit it too."

### 4. a cloud on a leash (odd)

![](made/04.jpg)

238,776 tokens, 44 calls, 17 minutes. Opus 5.6.

Unclear:
- "`tex.noise(\"cells\")`: the spec says 'dark in their middle', and I still pushed it the wrong way first. The cloud looked like crumpled plaster until I added `.invert()`."
- "`bone=\"leash_*\"`: it is only described for bones made by `f.row`. It also works on bones made one by one with `f.bone`, but I had to try it to find out."
- "`path.round`: on a path used with `closed=True`, it leaves the first and last corners sharp. My buckle had two round and two sharp corners until I started the path in the middle of a side."
- "`view` options: I guessed `out=` and got a clear error listing the options. The help never says that `from=` takes a list of angles, which was the most useful form."

Slow:
- "`render`: 3 min 41 s for three 1000x1200 pictures on the processor. 56 to 73% of that went on drawing the empty floor."
- "Building the figure: 28 to 37 s each time, even when only the buckle changed. The clay-only asset took 1 to 4 s, so I shaped everything there first."

Missing:
- "A ready collar, leash, snap hook, swivel or D-ring. 'carabiner' and 'swivel' find nothing, and 'hook' finds only fighting and wire. `forge.strap` has a buckle, but I did not see a way to make it a closed ring, so I built my own."
- "A ready cloud or cumulus shape. 'cloud' finds skies, noise and trees."
- "A hanging rope whose far end stays on the floor while the near end moves. I found `f.chain(to=)`, which holds to another bone, but nothing that lays slack on the ground."
- "`log` and `cosh` in the recipe language."

In the way, or misled:
- "The `lit` and `clay` close-ups show dark, hard-edged smudges in the hollows that look like a bad bake. The colour, AO and normal maps were clean and the render was fine. I spent a round on it."
- "The `coarse` warning: on the cloud it said 'as something of 6 sides does .. seg=48 on the lathe, tube or cylinder'. The shape was clay, so the advice did not fit."
- "LOD faults: `build` and `export` said `ok: true` with no findings while LOD2 had inside-out pieces. Only a separate `check` on the LOD file showed it (885 faces turned the wrong way and 5 inside-out pieces at lods=[.4, .1])."
- "`manifest.json` gives the cloud a mass of 156 kg and adds a ragdoll nobody asked for."
- "The rope: `check` counts 651 UV pieces, and most are tiny scraps of rope strand on the sheet."
- "`spec <topic>` answers in plain text, but in JSON with `--pretty`. That broke my first three reads."

Own code: "About 35 lines to place the puffs and clumps of the cloud, because there is no cumulus maker; a `band()` loft for the collar and its pointed tongue; about 50 lines for the rope: a hanging curve solved by bisection, my own `log` and `cosh`, and the turn of 14 joints at 17 moments. This keeps the end of the leash still while the cloud bobs."

The one thing: "Give it a rope or leash between two things: `f.leash(from_bone, to=place or bone, long=, floor=0)`. It would hang by its weight, lie on the ground, and follow in every clip with both ends held. If that is too much, run the full checks on the LODs during `build` and thin rope as a plain round tube."

### 5. a bonsai pine in a shallow pot (plant)

![](made/05.jpg)

223,395 tokens, 41 calls, 31 minutes. Opus 5.6.

Unclear:
- "`material(other=)`: the spec says 'the shade some of them have', which I read as some needles. With `other=\"#7f9c45\"` the main model came out clearly lighter than LOD1 and LOD2, so it seems to be picked per model, not per needle."
- "`lods=`: nothing says how the thinning treats loose foliage, or that the LOD files come out without the painted pictures."
- "'overlaps' in the build's texture line: it went from 2 to 185 when I put `.fewer(error=.00007)` on the pot. Nothing said where, or whether it matters."
- "`solid.mesh(points, tris)` has one line of documentation. It doesn't say whether it takes colours, UVs, normals or the wind value that `world.tree` writes."

Slow:
- "Full builds of the main model took 60 to 70 s, and one with `lods=[.5, .2]` took 209 s. LOD1 (131 s) took longer than the main model (65 s)."
- "Changing the paint or one part seemed to cost a full build again (about 60 s). I moved the pot to its own recipe, where it built in 3 s, or 18 s once sculpted."
- "Finished renders took 16 to 33 s at first, then 64 to 124 s for later ones. One stopped on time instead of clean."

Missing:
- "Any bonsai or small-tree help: `spec bonsai` finds nothing. `world.tree(\"cloud\")` is the nearest, but its foliage is large flat cards, too coarse for a tree seen at arm's length."
- "A foliage tool for solids: 'cover this dome with needle tufts and join them to this branch with twigs'."
- "A wire or vine that coils round a limb. `path.helix` is only straight."
- "Colour variation within one unpainted material, such as lighter needle tips."
- "A bonsai pot, or a tray with feet."

In the way, or misled:
- "`lods=[.5, .2]` ruined the foliage. LOD2 lost every needle and kept only brown twigs. The build still said ok with no finding, and I only saw it by viewing the exported file."
- "The trunk's end went through the pot floor, 4 mm below the ground. The build did not say so. Only `check` on the exported `.glb` hinted at it, with 'low at z -0.004', and its 'foot' finding blamed the pot."
- "`check` on the `.glb` is noisy for foliage. It reports '2349 holes' for twigs whose open ends are hidden, and '5388 UV pieces'."
- "The budget message advises `.fewer(tris=48946)` on the needle mesh, which risks the same damage as the LODs. The line numbers in it were useful."
- "The note 'finer than two pixels .. 7 more' is about the ready materials' own noise at `scale=.12` to `.2`, so I could do little about it."
- "`floor=\"none\"` with a camera below did not remove the floor. The subject then 'covers 0' and the finding only says to leave out from and to, which I had not used."

Own code: "About 90 lines inside the recipe build the foliage: bent needles of two triangles, tufts, buds, twigs that grow to the nearest spur, and lumpy domes. The built-in leaves are cards and there is no tuft tool. About 20 lines coil the copper wire round a branch that bends and tapers. The sparser versions are made by calling my own foliage function again with fewer, wider needles, because the built-in thinning removed them."

The one thing: "Make `lods=` safe for thin loose pieces: drop some whole pieces and widen the rest, as `world.tree` is said to do. Report an error when a material loses most of its area. A silent, leafless LOD2 is the only thing here that would have shipped broken."

Worked well: "`solid.clay().limb()` with `push()` and `tex.like(\"bark\", kind=\"pine\")` gave a convincing trunk on the first build."

### 6. a clock made of bones (odd)

![](made/06.jpg)

252,194 tokens, 50 calls, 80 minutes. Opus 5.6.

Unclear:
- "Where a skeleton part's origin is. `solid.form(\"skeleton\", part=\"upperarm_l\")` has its origin at its own upper joint, but `.place(\"shoulder_l\")` works only on the whole skeleton and answers in standing coordinates. I subtracted one from the other, and the bones landed about a metre off."
- "`solid.form(\"skull\", part=\"cranium\")` sits 3.9 cm lower than the same skull with its jaw. Nothing says so. My first skull swallowed its jaw."
- "Whether `.pits()`, `.cracks()` and similar sculpting is baked on a Figure as it is on an Asset. I never found out, because that build never finished."

Slow:
- "The Figure build. With sculpted detail I stopped it after 850 s. Without the sculpting but still at full fineness, it had not finished after 280 s. After cutting triangles it still passed 280 s, because of about 300 separate `f.add` calls. Around 100 adds took 77 to 95 s for only 10,000 to 25,000 triangles. Merging everything into one body for each material and bone brought it to about 240 s unpainted and 400 to 420 s painted."
- "Every small edit rebuilt the whole figure, although `perf` says a changed number rebuilds one part of one asset. Moving one cord by 4 mm cost 423 s."

Missing:
- "A way to lay a ready bone from point A to point B, something like `solid.bone(\"femur\", a, b)`."
- "A general 'turn this to look from p to q' helper."
- "Ready single finger bones and single vertebrae. Ready animal skulls."
- "A quick look at a Figure's shape that skips the slow stage."

In the way, or misled:
- "The progress line says only 'SK_BoneClock: its body and what it wears (840 s)'. It names no part, triangle count or cause."
- "Clay comes out very dense by default, with no warning: a 4 cm finger bone had 12,222 triangles, a vertebra 14,302 and a 3 cm numeral stroke 7,662. With hundreds of copies that is over a million triangles, and the program just goes quiet. The `clay` page mentions `fine`, but not `.fewer(tris=)`, which was the cure."
- "The 'weights .. held by bones far from them' finding is wrong for a stiff pendulum."
- "A plain build did not report the crumb or the lifted base bones. Only `check` on the exported .glb did."

Own code: "Inside the recipe: `aim` and `straight` place bones between two points; `phalanx` and `vertebra` make the missing bones; `piece` gathers all parts into one body for each material and bone, purely for speed; a loop builds the Roman numerals from finger bones; `lash` makes the cord loops; a six-layer bone paint. Outside the recipe: short Python scripts to edit the recipe, cut it into test pieces to find what was slow, tile four pictures into one, and read the bone rotations from the .glb."

The one thing: "Make Figure builds cached by part and fast with many `f.add` calls, and have the progress line name the slow part and its triangle count. Nearly all my waiting came from that."

### 7. a lighthouse lamp room (room)

![](made/07.jpg)

323,656 tokens, 60 calls, 73 minutes. Opus 5.6.

Unclear:
- "`tex.marks(rows=)`: I read it as a spacing like `every=`, but it is a count."
- "Which angle a `cyl` or `lathe` with `seg=12` starts at. I had to build one and ask for its bbox (a corner lies on +X)."
- "Whether a lathe profile that comes back to its first point makes a closed ring. It does, but the spec doesn't say so."
- "How to call `review`: `review recipe SM_X` answers only 'what follows is words such as clip=Walk size=400', without saying it wants `asset=SM_X`. `view` and `build` take the name bare."
- "Which `room.goods` have an 'open' state. An open book doesn't exist, and I only learned that from the error."
- "`together=` in the web export. 'All in one .glb' sounds assembled, but it lays the 18 parts in a row 56.8 m wide, although the recipe's `put()` lines say where each belongs."

Slow:
- "The first full build took 494 s. 223 s of that was the tower top, a ring with about 100 thin cuts for stone joints: 135,696 triangles, 2,542 of them with no area, over budget. Rebuilt as 100 separate blocks it took 15 to 30 s and 50,304 triangles."
- "The walls took about 90 s at 4096 before I split them."
- "Interior renders through the lens were very slow: I gave them up to 280 s of drawing each on the processor, and they stayed noisy."
- "The web export took 164 s. Repeat builds after small edits were quick (1 to 6 s)."

Missing:
- "An export of the placed level as one assembled .glb. `convert` refuses: 'makes no Figure to convert'."
- "A way to see or test collision: a picture of the hulls, or a query such as 'can a player stand here / pass here'."
- "A mitred polygon ring (a moulding round N straight sides) and a bent array of stone blocks."
- "Chequer-plate metal as a ready material. A Fresnel lens or prism rings; I didn't expect one."

In the way, or misled:
- "`collide=\"mesh\"` was the worst. The spec promises 'its own shape in convex pieces, doorways open'. On the ring-shaped gallery it made two solid discs across the whole room, which would have closed the hatch. On the hollow tower it gave hulls on only one side. On the floor it left gaps at the edges you could fall through. No check said a word; I found it by testing points against the exported hulls."
- "Glass: panes with `glass=1` made the lens glass vanish behind the windows in the viewer. The spec says of `sheer` 'never for glass', but `sheer=.93` was what worked. Nothing warns about glass behind glass."
- "Cutting thin grooves lost some silently: several of the floor's 12 radial joints and its ring joint were missing. On the column, some flutes vanished when the cutter was a cylinder plus two balls joined with `.add`. One lathed cutter worked."
- "`tex.like(\"paint\", under=\"wood\", age=.35, dirt=.4)` came out as camouflage blotches on the wall boards. `damp=.25` on limestone gave black patches."
- "`lods=\"auto\"` dropped the lightning rod at LOD1 and one of the gallery's repeated parts at LOD2. Only `review` says so; `build` doesn't."
- "Many warnings are noise for something made of parts: 'floats 203 cm' (the cornice, held by another asset), 'coarse .. 10 sides' on a shape that is meant to have twelve, 'unfastened', and 'pivot_off' on parts that share one origin on purpose. The real problems got lost among them."

Own code: "`assemble.py` (about 85 lines) puts the exported parts together into one .glb by the manifest, because the program can't. A throwaway script read the hulls out of the .glb files and tested points for 'solid or open', because no query does. In the recipe: the lens panel point by point, about 60 lines; mitred twelve-sided mouldings, floor plates and studs; the tower's stone blocks; collision boxes by hand for the walls, frame, floor, gallery, railing, door, tower, pedestal and lens."

The one thing: "Make `collide=\"mesh\"` honest. It should keep holes and rings open, and it should fail a check when the hulls fill space the mesh leaves empty, or leave bare what the mesh covers. An overlay that shows the hulls over the model would have found this in one look. As it is, a model passes every check and the player still can't use the hatch."

### 8. a moth the size of a dog (creature)

![](made/08.jpg)

271,940 tokens, 75 calls, 36 minutes. Opus 5.6.

Unclear:
- "`groom(\"fur\")` limits. At `length=` .05, .08 and .11 on the same skin I got the same '67052 guides: this is too large a skin for fur so short; on= a smaller part of it, or long= more'. Making it longer changed nothing, and `long` isn't an option of `groom()`. With `thick=3` the message became '418468 strands .. thick=2.47'. With `thick=2.4` the guides error came back. Only splitting the skin into several materials worked."
- "`thick=` on fur. I couldn't tell whether it means more hairs or wider ones."
- "What works on top of `insect()`. Nothing says that `egg`, `cap`, `grow`, `groom` and `bone` work there. They do, and that made this model possible. I found it by trying."
- "`insect()` ranges. They only come out through errors: hair 0 to 2, legs .6 to 1.8, wings 0 or .3 to 1.6, feelers .3 to 3, jaws .4 to 5."

Slow:
- "The first full-quality render (two 1400 px cameras) took 180 s and ran past my 120 s limit. Two draft cameras at 800 px took 85 to 95 s."
- "Builds went from about 10 s to 60 to 80 s once the coat was about 5,000 separate locks. Any change to paint or shape paid that again."
- "Empty floor. In the first render, 81% of the whole-body camera's drawing time went on it."

Missing:
- "A furry moth. The stock moth's hair is flat spikes, so up close it looks like a hedgehog."
- "Fur that covers in a game. With `cards=true` and 16,000 triangles on the ruff, `groom` fur was scattered thin hairs over a bald ball. I would want wide strips with cut-out ends, or ready-made locks."
- "A wing maker for insects. I wanted outline, veins, bands, eyespots and a flexing tip."
- "`insect(\"fly\")` for wings of your own. With `wings=0` it refuses: 'it was made with wings=0'."
- "A way to leave parts out or name several bones. `feelers=0` and `jaws=0` are refused, and `f.add(bone=[...])` doesn't take a list."

In the way, or misled:
- "Stock moth wings. The hind wings push up through the forewings, slicing the eyespots in half (`f.insect(\"moth\", long=.8, seed=4)`; luna moth too). Build reported no finding."
- "`f.texture({...})` on an insect drops the insect's own paint: Shell, Eye, Limb, Claw and Joint came back 'unpainted'. The textures topic says 'Those not named stay as they were'. `tex.body(f)` refuses insects, so I repainted all five."
- "`bone=\"auto\"` on a wing with three bones in a row tied the wing to the trunk, the abdomen and the legs, giving 19 'torn' failures in 6 of the 7 clips. The advice given ('more ease=', 'bend that joint less') pointed the wrong way, because the weights were the problem. I went back to stiff wings."
- "A .84 s clip was silently rounded to 0.83 s, then failed with 'a key of wing_1_r is outside the clip's 0.83 seconds', after 62 s of building."
- "'loose' findings name a bone and a point but not the lock or the recipe line. With thousands of locks I couldn't fix them directly."
- "`view` with no overlay doesn't show clips, so I needed `film` for every move."

Own code: "About 150 lines inside the recipe: `locks()` (thousands of closed, pointed, curved locks laid over ellipsoids, because neither the bristles nor `groom` looked like moth fur); `wing()` and `edge()`; `feeler()`; `paint()`: bands, scalloped rim, veins and eyespots measured from the wing's own edge; `beat()`, `flaps()` and `tuck()`: the wing and leg moves in flight."

The one thing: "Give fur that looks full in the game mesh on any body, `insect()` included: one call such as `f.fur(on=, length=, color=, lie=)` that makes overlapping locks or strips covering the skin at a stated triangle budget."

### 9. a small train station waiting room (room)

![](made/09.jpg)

276,811 tokens, 47 calls, 42 minutes. Opus 5.6.

Unclear:
- "One file for a room: nothing says how to get a whole level as one model. `convert` on a recipe answers 'makes no Figure to convert'. `export --web together=Room` sounds right, but its answer describes models as nodes by name and doesn't mention placement."
- "Door and window openings: the hole sizes are not written anywhere. I exported a wall and read its vertices: door 1.0 x 2.1 m, sash window from .8 to 2.3 m high."
- "`room.wall(\"modern\",\"window\")` is cut by default for a different window than the sash, which left open gaps at both sides. `hole=` is only half a line in the spec."
- "`solid.text` 'stands on y = 0' means its baseline is there and it lies flat. I read it as upright, so my first signs had their letters buried in the board."
- "`a.done(tris=8000)` had no effect on a clock made of forge parts. There is a warning, but it sits in a separate `warnings` list, not on the asset's line."

Slow:
- "`export --web together=` took 172 s for 8 posters of 14 triangles each, and printed only 'at work' all that time."
- "The final three-view `render` took 6 min 12 s, and the one I checked was stopped by its time limit, not because it was clean. `draft=true` looked nearly as good and took 24 to 62 s a view."
- "The first full-size build took 2 min 8 s. Rebuilds took 13 to 59 s and a repeated export 0.5 s, which is very good."

Missing:
- "Any 'station' things: a slatted bench with a back, suitcases or trunks, a stove, a radiator, a ticket window, a luggage trolley."
- "A wall with boards below and plaster above, and mouldings that run round a whole room and stop at doors. I built both."
- "A railway or landscape picture for `tex.print(\"poster\")`. Both seeds I tried drew a rocket, even with the words 'THE SEASIDE / BY TRAIN'."
- "Export of a whole placed level as one ordinary .glb, with its lights."

In the way, or misled:
- "`tex.like(\"plaster\")` leaves the same brown chip in the same place on every 2 m wall piece, even with `wear=0, age=0`. I had to write my own plaster."
- "`tex.like(\"paint\", under=\"wood\", age=.35)` looks like camouflage on doors and boards. I went down to about .15."
- "`tex.like(\"iron\", kind=\"black\")` is an error, because only steel has black."
- "`material(\"Glass\", ..)` failed with 'was said already', because the ready-made window had taken the name."
- "Findings that cry wolf: 'untouched: a side of 6.00 m2 is dead flat' came for every wall, floor and tile piece; 'floats: 82.5 cm' for mouldings that lie on another asset; 'intersecting' for the program's own door in its own frame; 'coarse' for a mitred corner in a moulding."
- "`query {\"ray\": ..}` started inside a door opening answered 'nothing lies that way' in all five directions I tried, though the wall was there."
- "`forge.clock(numbers=\"roman\")` came to about 23,000 triangles, 9,128 of them the glass, for a 33 cm wall clock. The default clear glass turned the clock face green."

Own code: "`merge.py` (about 90 lines, Python and PIL) reads `manifest.json` and joins the placed pieces into one .glb, because no call does that. It also turns pictures without transparency into JPEG, which took the file from 124 to 48 MB. A few lines of Python read vertices from a .glb to find the door and window holes. Inside the recipe: walls, mouldings, bench, stove, ticket window, suitcases, clock and posters."

The one thing: "Let `export` (or `convert`) write everything that `put()` placed as one normal .glb: nodes named and in place, meshes and pictures shared, with doors as separate nodes and lights included. For 'make me a room', that is the thing people expect to receive."

### 10. a hot-air balloon (prop)

![](made/10.jpg)

283,715 tokens, 65 calls, 24 minutes. Opus 5.6.

Unclear:
- "`f.vehicle` 'does f.done() by itself', so I could not tell whether `f.add`, `f.texture` or a second `f.done` may follow. They can; I had to try it."
- "The spec says `art_query(recipe, {\"figure\": \"SK_Apc\"})` lists names, bones and points. That query is refused ('q is one of bbox, clearance, ..'). `art_rig` with `tree=true` gave me the bones."
- "The names of the vehicle's materials (Second, OldPaint, Sail, Trim, Rope for the wicker, Seat for leather) are not written anywhere I found. I got them from `query parts`."
- "After repainting, the same material names gave a different colour layout (gold and red changed places)."
- "`path.even(pts, n=17)` seemed not to reach the last point. That left a hole in the crown until I used `len(line) - 1` rows."

Slow:
- "Every change to the envelope's paint rebuilt the whole figure at 4096, which took 30 to 50 s. One view with `sharp=179` took 44 s."
- "Draft renders on the processor took 7 to 29 s per picture, and final ones 30 to 50 s."
- "The build also reported 'store full at 4096 MB: things made in the last hours had to go'."

Missing:
- "A way to take one part out of a ready vehicle, or replace it."
- "A paint field for the angle round an axis. I built it from 24 directions with `tex.max` and `.step`."
- "`far.impostor` for figures. It is refused, and a sky full of balloons is just what it is for."
- "A burner flame for the ready balloon. Collision for a figure's basket."

In the way, or misled:
- "The ready balloon has faults that `art_review` did not report. The pattern jumps between two gores at the back; the seam tapes sink into the cloth in dashes; the shading has hard rectangular patches along the seams near the crown; the left hose ends in the air at (-0.57, 0.37), while its tank stands at (-0.55, -0.36)."
- "LODs were wrong without a warning. On my own envelope, LOD2 and LOD3 came out at about 15,800 triangles each. The wicker kept 15,327 and the whole envelope was crushed to 164. The build line shows only totals, so I found this by opening the .glb. On the ready balloon, `lods=[.5, .2, .06]` once gave 17,691 and then 17,742."
- "`f.base(drop=[..])` drops the faces but leaves the empty materials in the exported file."
- "`tris=140000` on `f.vehicle(\"balloon\")` changed nothing and said nothing."
- "The 'torn' error about seeing the inside of a wall fires on an open envelope. It did lead me to the real hole in the crown."
- "`RedLamp` 'needs a set to itself' was one more failed build, but the message gave the exact fix."

Own code: "`strip.py` (about 20 lines) removes the ready envelope and hoses from the .glb, materials included. Throwaway scripts read vertex positions and triangles per material from the .glb. I also sent about 300 ray queries to find the feet of the uprights and the envelope's profile. No query gives the place of one loose piece, or LOD triangles per material. Inside the recipe: my own envelope and scoop, the pattern, and about 30 lines for the distant version, because the automatic LODs failed."

The one thing: "Make LODs share the cut fairly between parts, and fail the build when one part is crushed (here the envelope, 23,000 triangles to 164) while another barely shrinks. Print triangles per material for each LOD. As it is, a broken LOD ships unnoticed."

### 11. a submarine's control room (room)

![](made/11.jpg)

336,281 tokens, 72 calls, 58 minutes. Opus 5.6.

Unclear:
- "`field.wave(period)`: the spec doesn't say what shape or range it returns. I guessed a 0 to 1 wave."
- "`solid.cyl` has no `bev=`, while `box`, `sheet` and `Asset.box` do. The error gave the right fix, but it cost a build."
- "`forge.*` calls don't say what they cost in triangles. The attack console came out at 109,659 against a 60,000 budget. Per piece: a `forge.dial` about 10,000 to 12,000, a fluted `forge.knob` 1,994, a `forge.switch` 1,056."
- "`light=True` reads as 'for bevels'. It doesn't say it also changes how well the UVs pack."
- "`camera` in a recipe's render takes `name` inside a list. The same camera given alone on the command line is refused. I found no way to redraw one named camera out of six."

Slow:
- "A full build of the 31 assets took 5 min 31 s, and 5 min 50 s with LODs and larger pictures. Adding `lods=` to every asset seemed to rebuild everything."
- "The six final pictures at 1600x1000 took more than 10 minutes, about two minutes each on the processor. The drafts (18 to 21 s of drawing each) were very good for judging."
- "`query {\"layout\": true}` took nearly three minutes, because it first rebuilt parts with their full textures that I had only edited and not yet built."

Missing:
- "A placed room as one `.glb`. `convert control_room.star control_room.glb` answers 'makes no Figure to convert'. For 'make a room' that is the obvious thing to want."
- "Things for machinery and interiors: valve, handwheel, pipe run with flanges and clamps, cable tray, duct, gauge panel, push-button, indicator lamp, console, screen."
- "A cheap dial. `forge.dial` is lovely, but only as a single hero piece."
- "Texture fields by angle (round a point), for scopes and dial faces."
- "'Meant to touch' for layout. 70-odd 'pass through each other' lines were nearly all intended. The few real faults were hidden among them. `embed` exists but goes by asset, not by pair or depth."

In the way, or misled:
- "UV packing of long bevelled bars. With bevels in the mesh, long thin bars unwrap as big star-shaped pieces. The 4.9 m bulkhead got coverage 0.099 and 216 px/m on a 4096 picture. With `light=True` it became 0.653 and 559 px/m. No message said why, only a low number."
- "Dial glass. In `view`, `like=\"glass\"` over the dials was a milky glare that hid the faces, so I removed the glass and made the faces glossy."
- "Warnings that were wrong or noise here: 'off_centre: the White sits 5.6 mm off the middle of the Knob' (a pointer line), 'unfastened: a piece of Steel lies on the Red' (those are the bolts and straps), and 'finer than two pixels', which mostly named layers inside your own ready materials that I can't change."
- "`query {\"parts\": ..}` gives 80 rows and then `more: 291`, even with `--full`, so I couldn't see where the ballast panel's 106,000 triangles went."

Own code: "`assemble.py` (about 80 lines) reads `manifest.json` and joins the exported `.glb` files into one, each part stored once. `make.py` and `dials.py` draw the scope, waterfall, plot, telegraph, chart and 16 dial faces with Python and PIL: fields have no angle, and `forge.dial` was too heavy. Long code inside the recipe (about 1,300 lines): my own dial, switch, knob, lamp, key, louvre, flange and conduit; a small 'leaning panel' helper that puts things on a sloped face, every console needed it; pillow surfaces for lagging and cushions."

The one thing: "Let a recipe that uses `put(..)` export the whole placed room as one `.glb`, with shared parts stored once. The program can already draw, query and check the room as a whole, but not hand it over. If there is a second: a 'panel' to mount things on, `p = a.panel(foot, top)` then `p.put(thing, x, up)`, with low-triangle dials, lamps, switches and keys to go on it."

Worked well: "Errors with line and fix, caching by part, `tex.like(\"paint\"/\"steel\"/\"brass\")` wear that needed almost no tuning, `tex.picture`, and quick draft renders."

### 12. a treehouse (room)

![](made/12.jpg)

245,093 tokens, 40 calls, 37 minutes. Opus 5.6.

Unclear:
- "`spec generators` says to make `tex.tile(\"T_Bark\", ..)`, but not how a tile gets onto a part. I tried `mats={\"Bark\": \"T_Bark\"}`, and the render said 'not painted, so drawn as their names sound'. I gave up on tiles and painted with `texture()`."
- "`fit(size=)` takes only one number, while `size` is a triple almost everywhere else."
- "`world.tree(tris=8000)` seemed to have no hold. The budget message listed 'solid at line 101, 12000' for the trees. The total also landed on exactly 119,994 three times, so something thins the model to the budget without saying so."
- "LOD files hold no pictures and show white when opened alone. Neither the export's answer nor the topics I read say so."

Slow:
- "Every build took 70 to 97 s, even for one changed number. `spec perf` says 'a changed number rebuilds one part of one asset', but everything here is one asset with one baked 4096 sheet."
- "The final picture took 127 to 227 s on the processor. Six draft close-ups took 99 s."
- "There is no quick way to build shapes only, without the texture."

Missing:
- "Any wooden building on posts. Nothing covers a deck, a railing, a stair with a handrail, or boards laid side by side with openings cut in."
- "`world.tree` cannot take my own limbs. I sculpted the trunk in clay and set six small trees on the limb ends, which worked well."
- "A check of whether a player can walk through the collision. `{\"walk\"}` is for caves only."
- "`{\"height\": [x, y]}` gives only the top, which under a tree is always leaves (10 to 12 m). It needs a 'below this z'."
- "Bunting or flags on a line."

In the way, or misled:
- "Worst: `export --web small=hero` answered `\"ok\":true` with 7,928 triangles, but the walls, stairs and rails were nearly all gone. I only saw it because I rendered the file. I redid it with `tris=60000 kb=4000 side=2048`, and that copy is good."
- "Texture packing: the first texture used 8.5 % of its sheet (59 pixels a metre). The advice was 'split the asset, or tex.tile()'. What helped was `margin=2` with `light=True`, which gave 42 % and 130 pixels a metre. The message never mentions margin."
- "The 'mirrored' finding on the sign (it reads correctly), which also stops the review from passing."
- "'cut() leaves nothing' is an error with no place and `\"fix\": null`. A board fully inside the trunk is harmless, so an empty result or a warning would do."
- "'loose_end' kept coming up for ropes that ended 2 to 18 mm off, a different one after each fix."
- "Weathered wood: `kind=\"weathered\"` turned my red shingles grey-brown whatever `color` I gave. `kind=\"oak\"` kept the colour."
- "`review treehouse.star SM_Treehouse` is refused. It wants `asset=SM_Treehouse`, while `view` takes the bare name."

Own code: "`walk.py`, about 45 lines, reads the collision boxes from the `.glb` and walks a player through them. The program has nothing for that. It found that the eaves were too low over the porch. Throwaway Python to add up triangles by material (the parts list stops at 80) and to shorten the build's answer. Inside the recipe about 460 lines: boards and shingles one by one with openings cut out, the railing, and 32 collision boxes by hand."

The one thing: "Never answer 'ok' for a result that has lost its shape. After thinning, whether by `small=`, LODs or the silent cut to the budget, compare the outline with the full model and fail, or say plainly 'the walls and stairs are gone, use tris=60000'. `art_review` already compares outlines for LODs, so `export` could use the same test."

### 13. a street violinist (people)

![](made/13.jpg)

343,873 tokens, 85 calls, 97 minutes. Opus 5.6.

Unclear:
- "`c.reach(rot=)` does not say which frame the turn is in. By trial, it is an absolute turn from rest in the model's axes, so it does not follow a swaying chest. `c.key(at=)` says 'moved, metres' but not in whose axes."
- "The rest direction of the palm and fingers is not given."
- "The guide does not say that cloth can take its weights from a held prop's bone."
- "`f.at(\"hand_l\")` gives z 1.019, while `rig tree=true` gives 1.03 once shoes are on."
- "`spec` prints plain text, but `spec --pretty` prints JSON."

Slow:
- "One full build of the dressed figure took 7 min 59 s, with five clips at 2048. The first dressed body with one clip took 3 min 20 s. Changing one sleeve length meant the whole wait again, and I did about seven such rounds."
- "The undressed test figure took 13 s, so I did all the posing on that. Draft renders were fine, at about 10 s each."

Missing:
- "Anything for musicians. `spec violin`, `fiddle`, `instrument`, `musician` and `busker` all answered 'no such topic'."
- "A hold for a thing that two hands and the chin share, and a bow-hold grip."
- "A way to make one thing follow another during a clip, such as 'keep this line on that line' or 'this hand keeps its place and turn on that bone'."
- "A `rot` that changes over time in `c.reach`. Places can be a list over time, but `rot` is a single value."
- "`sum()` in the recipe language. The error did suggest a loop."

In the way, or misled:
- "Arm pushed away silently: in `Idle`, the right arm was moved up to 40 cm off the bow. The build reported no failure, and `rig`'s `did` did not mention it. It took four test variants to find out that the bow's own mesh caused it when the bow was not a child of the hand. This cost the most time."
- "Coat and neckcloth stuck to the violin: their weights went to the violin bone because it rested near the chest. The message was 'Coat is drawn out to 9 times its length', and it suggested thicker fabric or less swing. The real cause was the weights."
- "'Fix: as above' often points at a line that belongs to another part or clip."
- "`loose_end` told me to use `forge.wire` on a violin scroll, and `off_centre` complained about scattered coins."
- "`cloth.wear(\"neckerchief\")` failed its own check as it came (2.8 mm inside, 78% stretch). `cloth.scarf(h=.20)` tore in every clip where the arms are raised. `stubble=.35` to `.5` grew long dark spikes on the neck. `f.hat(\"cap\")` is a modern baseball cap, not a flat cap."

Own code: "About 200 lines for the violin and bow, because there is no generator for them. About 300 lines of vector maths for the playing: axes to angles, the bow's path over four strings, and undoing the chest's turn. The hands are placed by hundreds of tiny `c.reach` calls, one per frame, because `rot` cannot change over time. Outside: shell scripts that join the recipe parts, since there are no imports; Python that puts pictures side by side and shortens the build answer; a Python check of the distance from bow hair to string."

The one thing: "Add a 'follow' constraint for clips: a hand or prop keeps its place and turn relative to another bone, and it is solved last, after cloth and arm clearance. Whenever the program moves a limb by itself, it should say so, for example 'hand_r moved 38 cm to clear bow'."

### 14. a whale carrying a village (odd)

![](made/14.jpg)

366,429 tokens, 84 calls, 44 minutes. Opus 5.6.

Unclear:
- "`spec fish` says a fish 'paints itself', but not that this stops as soon as you call `f.texture()` for anything else. Then FishSkin, Eye, Mouth and Teeth are 'unpainted'. `tex.body(f)` refuses a fish, so I repainted the whole whale by hand."
- "`spec figures` says a part added at a point 'moves as the skin under it does (bone=\"body\")'. On a fish, `bone=\"body\"` is refused: 'needs a body: grown muscles or a base()'."
- "Tiles (`tex.tile`) show in `render`, but `view` shows flat purple. In the default export those materials come out blank in the .glb, with the PNGs beside it."
- "It isn't said that `tex.ball(at, r)` seems to stop at 1 beyond r. I multiplied it to get metres, and the whole ground came out cobbled."
- "Command-line forms differ: `platform=pc` after the asset name failed on `review` where JSON worked. `engine=web` failed on `export` where `--web` worked. `view` has no `out=`."

Slow: "Little. A full build with 4096 pictures took 60 s. Five draft renders took 5.5 minutes; later sets took 1 to 2 minutes. The light export took 2 minutes."

Missing:
- "A light house. `world.house()` at 2 storeys gave 82,000 to 166,000 triangles and seems to have no `tris=`."
- "A windmill, a boat, a landing, a market stall and a low-poly tree. `world.tree` won't go under 3,000 triangles, and at that count its leaves are metre-wide squares."
- "A way to ask a figure for its skin height inside a recipe, like `land.on()`."
- "Collision for a figure one can walk on. A bigger or more expressive eye for the whale."

In the way, or misled:
- "The worst was the weights of parts added with no bone. They were not the skin's: the ground got shares of jaw, fins and even the windmill's sail bone. In the swim it tore open (182,044 cm2). The message suggested 'more room or length' or 'bend that joint less', neither of which was the cause. The cure was `f.weights()` with an exported copy of the same whale, which gave clean weights at once."
- "Default texture `margin` with thousands of small pieces: the main set fell to 6 px/m at 2048. The build gave the number but not the reason. `margin=2` and one more set brought it to 18 to 27."
- "The review's 'through' finding named `Timber_l#9` without a place or a recipe line."
- "'size: it is 48.81 m tall.. a person is about 1.8 m' and 'ground: stand it on z = 0' repeat on every build of a flying whale."

Own code: "Inside the recipe, about 900 lines: a measured table of the whale's back, the ground, walls and skirt fitted to it, and builders for cottages, single-shingle roofs, chapel, mill, trees, landing, girths and barnacles. I read the back's outline with about 20 `query \"round\"` calls and typed it in. Outside, one short Python script read bone weights from the .glb, because no call prints them for a part."

The one thing: "Parts added with no bone should take the weights of the nearest skin on every kind of body, fish included. The 'torn' message should also say when a part's weights differ from the skin beneath it."

### 15. a snail with a caravan for a shell (odd)

![](made/15.jpg)

254,675 tokens, 49 calls, 31 minutes. Opus 5.6.

Unclear:
- "`spec` answers JSON with no topic and plain text with a topic. The help says 'Answers are one line of JSON', so my first reads failed."
- "`Asset.add` takes `m=` for a placement, but `Figure.add` does not. I only learned this from the error."
- "An `xf` or an `.on()` result has only `point` and `then_after`. I found no documented way to get a rotation out of it for `.move()` or `Figure.add`."
- "I found nothing on how to animate a custom body on an `f.row` other than the serpent acts."
- "`view` refused `near` together with `away`. The message was clear, but the spec lists them side by side."

Slow:
- "Each clay look after an edit took 33 to 67 s, nearly all of it on 'its body and what it wears'. An edit to one part seemed to remake the whole figure."
- "The first full build took 49 s, and one film took 63 s. The first run of a build plus two 1200x900 pictures took 2 min 42 s. Draft pictures took 32 to 50 s each, not 'a look in a second'."

Missing:
- "`spec snail`, `slug` and `caravan` find nothing."
- "Ready-made windows with frame, curtains and glass, an awning, and a spiral path. `path` has a helix but no flat spiral."
- "A crawl for a broad-footed animal, and a 'pull in' move for stalks and head."
- "A way to melt the skin of a stalk on its own bones into a clay body. I left a crease at the base of each stalk and feeler."

In the way, or misled:
- "`c.serpent(\"crawl\", row=\"body\")` pressed my snail's raised head flat onto the floor, and the build then said body_11 was 7 degrees off at the loop. I dropped it and wrote the crawl by hand."
- "`f.done(tris=110000)`, which the budget warning recommends, damaged flat trim: ragged nicks in the porthole rings and the belt trim. No check reported it; I saw it only in a close render. Thinning the skin alone with `.fewer()` and using fewer segments fixed it."
- "The 'stretch' warning came 28 times in one build for one intended move, and it buried the two real errors ('torn' and 'loop')."
- "`view` writes every single view to the same `SK_CaravanSnail.sight.png`, so a second look overwrites the first."
- "My own mistake: I put the caravan's loft loops in the wrong order, so the walls folded inside out. No message said so in the clay view."

Own code: "`mount()`, about 12 lines, turns a placement into angles, because `Figure.add` has no `m=`. `inset()` plus a hand-made loft makes the caravan body with rounded side edges. `sole()` makes the frilled foot. `window()` and `folds_cloth()` make the windows and curtains. `sp()` makes the spiral, `ring()` the trim round the ends, `wave()` the looping swings. Outside: small Python scripts to edit the recipe, to pick the non-'stretch' findings out of the build's JSON, and to paste pictures side by side."

The one thing: "Make edits to a figure rebuild only the changed part. Moving a gas bottle should not cost the 30 to 60 s it takes to remake the snail's skin. If a second change is allowed: let `Figure.add` take `m=`, as `Asset.add` does."

### 16. a giant pitcher plant (plant)

![](made/16.jpg)

239,315 tokens, 31 calls, 34 minutes. Opus 5.6.

Unclear:
- "`texture(high=[(solid, \"Mat\")])`: I read it as 'this detail is baked onto that material only'. In practice a nearby fine mesh of another material also paints neighbouring parts. The pitcher's inner wall, 22 mm inside the outer one, came out with the outer wall's paint."
- "Nothing says the `high` mesh must lie wholly outside the game mesh. Where mine dipped below it, the AO went solid black and the cavity masks painted yellow patches on the leaves."
- "Which way `surface()` faces, and which side `.thicken()` grows to. 'Behind its face' doesn't help when you don't know which way u x v points. I got the inner wall, the liquid, and the lid and leaf offsets wrong at first."
- "`stretch=` on fbm noise: the text doesn't say which direction it stretches."
- "The `overlaps: 15` and `8` in the build answer: no word on whether that matters."

Slow:
- "Four pictures took 109 to 192 s, even with `draft=true`."
- "Each rebuild took 45 to 58 s once painted, against 12 s for the first plain one. Any change repaints everything, and so does `view` after an edit."

Missing:
- "Any topic for a plant like this. A leaf (midrib, side veins, wavy edge) and a hollow vessel with a rolled lip would have saved most of the work."
- "A paint field that follows a surface's own u and v (0 to 1). To put stripes over the lip I had to compute 44 separate `tex.line` paths."
- "A `path.spline`-style curve through (x, y) values for use inside lambdas."

In the way, or misled:
- "`build`, `review` ('fit to use') and `export` all passed while three things were wrong. The liquid's faces pointed down (normal z -0.9999 on a single-sided material), the inner wall had the wrong paint, and the leaf AO was black. I found these only by looking at pictures and reading the .glb myself."
- "The renderer draws back faces, so the upside-down liquid looked fine in every picture."
- "The step limit stopped my first build at 50,000,000 statements. The message was clear, but its 'fix' line, 'such as solid.surface(lambda u, v: (u, v, 0))', had nothing to do with it."
- "`review --pretty` failed with a usage message, though `build`, `view` and `render` take `--pretty`."
- "`view` with several overlays on one `near` stacks them into a strip (1400 x 8464), too small to read when shown whole."
- "The `coarse` warning named the line of my shared `add()` helper, not the part it was about."

Own code: "Inside the recipe, about 300 lines of geometry functions: curve interpolation, pitcher wall, lip with ribs, lid, frilled wings, teeth, leaves and curls. No ready call makes these shapes. I cached frames by hand in dictionaries to stay under the step limit. Outside it, small Python scripts to put four renders in one sheet, to patch the recipe text, and to read the .glb and test which way faces point, because no check reported it."

The one thing: "Make the `high=` bake safe. Take paint only from the material named, and warn when the fine mesh lies under the game mesh or when a large share of a part's AO is black. That cost me three of my seven rounds, and the program said nothing."

### 17. a treasure chest half full of coins (prop)

![](made/17.jpg)

221,514 tokens, 54 calls, 17 minutes. Opus 5.6.

Unclear:
- "How to thin a kit. `forge.chest()` came out at 333,116 triangles against a budget of 120,000. The message said 'Fix: .fewer(tris=21853)', but a kit has no `.fewer`. What works is `kit.solid(\"Wood\").fewer(..)`. I found `solid` by printing `dir(kit)`; it is documented only under generators, not under forge."
- "`spec forge` says forge kits come out light once they have a `texture()`. This one did not. `light=True`, `done(tris=)` and `worn=0` changed nothing: still 333,116."
- "`spec` alone answers in JSON, but `spec <topic>` answers in plain text. That broke my first two reading scripts."

Slow:
- "Builds with the coins baked took 36 to 97 s, even when I had changed only one paint value or one coin seed. Without the bake it was 12 s."
- "The final 1200 x 1100 render took 81 to 111 s on the processor. Drafts took 13 to 25 s."

Missing:
- "A way to fill a container with loose things as one asset. `physics.pile` places into the level, and the ready 'hoard' is a round heap 28 cm wide with bald patches. A 'fill this chest to 50 %' call would have done the whole job."
- "Hinges on `forge.chest`. I saw none at the back, so I added two with `forge.hinge`."

In the way, or misled:
- "Crash: `room.goods(\"hoard\", color=\"gold\")` kills the worker every time with 'signal 4 (Illegal instruction)'. `color=\"#d9a441\"` works."
- "Hidden keyhole: `forge.chest(lock=\"key\")` with the usual `bands=3` puts the middle iron band and a rivet over the keyhole."
- "Half-metal gold: `tex.like(\"gold\", color=.., dirt=.15)` came out with 98 % of its metal picture between 0.2 and 0.8, so the coins looked like mustard. `art_check` on the .glb caught it (`metal_half`); the build did not."
- "Black blotches: baking the full chest onto its thinned self with `high=` left large black and brown patches all over the wood, and the build gave no finding for them. I baked only the coins, with `cage=.0015`."
- "Automatic LODs: `lods=\"auto\"` fell from 72,921 straight to 18,213, and that version shaded badly crumpled. I set the steps by hand."
- "The exported LOD .glb files hold no pictures, so they show plain white on their own. Nothing says so."
- "The ready coins recoloured to gold keep a white portrait."

Own code: "No model code outside the recipe. Inside, about 25 lines make the heap: a height function for its top, a plain coin, a fine coin for the bake, and three `scatter` calls. I wrote it because no ready fill fits a box, and the ready coins had the white portraits."

The one thing: "Make `forge.chest`, and other kits like it, come out within the game budget by themselves, with their fine form baked in cleanly. The chest looked good from the first call; most of my work after that was getting it from 333,000 triangles to something a game can use."

### 18. a dragon hatchling coming out of its egg (creature)

![](made/18.jpg)

328,195 tokens, 91 calls, 55 minutes. Opus 5.6.

Unclear:
- "`tex.ao(reach)`: the spec doesn't say which end is open. I took 1 as hidden, but 1 is open. That gave brown horns and 'lipstick' round the mouth until I added `.invert()`."
- "`rows=` and `every=` in `tex.marks`: I gave `rows` in metres. It wants a whole number."
- "`f.add(..)` with no `bone=` on a figure with its own bones: only one line on `f.weights` hints at how to bend one sculpted skin over them."
- "`.meld(at=)` on clay: it doesn't say whether that is in clay units or metres. It is clay units."
- "`accept=` lines that matched were still listed under `accept_met_nothing`, because `sides` and `floats` are findings, not failures."

Slow:
- "Each full build or export of the figure took 60 to 90 s, even for a change of paint or one clip key. Some later ones took 25 to 40 s."
- "My own search for the folded pose took several minutes, twice. Renders were fine: 15 to 50 s on the processor."

Missing:
- "`tex.mark(\"name\")` from clay works on an `Asset` but is silently lost through `Figure.add`. The same dragon came out all green, with no wing colour, claws or mouth. A 12-line test with one ball and one spike showed the same. There was no message."
- "Weights for a sculpted creature on free bones: no smoothing, no 'this side of the mouth is jaw'."
- "A way to ask for 'folded so that it fits inside this shape'. A way to say where a bone's piece should be in the world at a time."
- "An egg, a hatchling, or a young dragon form."

In the way, or misled:
- "`solid.form(\"dragon\", height=.3)`: the wing membranes came out as clouds of loose crumbs; the hind legs were stumps, and in `pose=\"lie\"` there were stray cubes. The build said `ok` and only complained of `unbaked`."
- "`spec --pretty` prints JSON but `spec` prints plain text, while the help says answers are one line of JSON."
- "Error for a mark used before the clay that makes it: 'mark() is one of broken, edge, low .., not \"wing\"'. The real cause was order: the clay call must come first in the file."
- "The triangle share: a 2.6 cm wing claw got 3,652 triangles while the whole dragon got 11,946. I had to put `.fewer(tris=)` on each part."
- "`render` refuses `clip` at the top level but takes it inside `of`."
- "'Shell reads as camouflage' was a false alarm for a speckled egg."
- "`torn` was right every time and its places were exact. It led me to a tail fused to a wing tip."

Own code: "`fit.py`, `solve.py`: read the exported .glb, move the skin by its bones, and search about 45 turns until the whole dragon fits inside the closed egg. `clips.py`: turns that pose and the inverse place of each shell piece into clip keys. `smooth.py`, `reweigh.py`: even out weights along the skin and split the jaw from the head by the side of the mouth. Before that the wings tore and the mouth stretched like gum. Inside the recipe: the jagged break of the egg and its matching pieces, because `shatter()` makes solid lumps; the crack lines; a rough body of `cap()`s used only to take weights from."

The one thing: "Let one sculpted clay go onto a figure whole: keep its named marks for paint, and give it good smooth weights by itself (`f.add(clay, \"Skin\", weights=\"smooth\", hinge={\"jaw\": mouth_cut})`). Marks and weights cost me more than the sculpting, and a lost mark should at least be a finding. The clay, the baking and the renders were very good: the first sculpt already looked like a dragon."

### 19. a sea cucumber (creature)

![](made/19.jpg)

244,582 tokens, 52 calls, 25 minutes. Opus 5.6.

Unclear:
- "Whether to use Figure or Asset for a soft animal that no generator makes. `f.row(...)` with `f.add(solid, bone=\"body_*\")` was the right way, but it is one line in `serpents`. `spec cucumber` found nothing."
- "What a single `add=True` key does. One key at t=0 did not hold for the whole clip, and I got 'its end does not meet its start: feeler_10_02 is 15 degrees off'. It needed a second key at the end."
- "How long `serpent(\"crawl\")` lasts. It changed with `much` and `speed` (1.03 s, 0.73 s, 1.2 s), so other motion was hard to fit to it."

Slow:
- "Full builds took 115 to 170 s with the skin at 4096 px, even when I had only changed colours or clips. The first build, with no paint, took 22 s."
- "The finished picture took 159 s on the processor. It stopped on time, not on noise. The store filled up at 4096 MB, and things were made again."

Missing:
- "Clay marks on a Figure (see below)."
- "A 'many soft horns or warts over a body' call for clay. `f.horn` and `f.crust` are for human() bodies."
- "A creep for soft animals that does not scale bones."
- "A sea cucumber, slug or starfish in `fish`."
- "`out=` on `view`. It is refused, and each view overwrites the last at `SK_X.sight.png`."

In the way, or misled:
- "`serpent(\"crawl\")` exports wrongly, and this is the worst one. It scales the bones by 0.88 to 1.12. In the .glb each bone hands its scale on to the next. Measured in the exported file, the body went 15 mm into the floor and the head bone swung between 15 and 48 mm high. In the recipe it stayed near 35 mm. `build` and `export` both said ok. `film` on the recipe looked right; only `film` on the .glb showed it. `check` on the .glb did fail, but with 'feeler_04_02 jumps 12 degrees in one frame', so it pointed at the wrong thing."
- "`tex.mark(\"name\")` is silently empty on a Figure. The same clay painted correctly on an Asset and came out plain on a Figure. There was no warning, and it cost me a full build and a test recipe."
- "`serpent(\"sway\")` did not close in a 1.2 s looping clip. `build` passed it; `check` on the .glb found a 13 degree jump."
- "`serpent(\"idle\")` bends a thick body into a snake's S and tore the skin."
- "`uv_stretch` (1.383) stayed to the end. Its advice, 'a sharper edge, or another material', does not suit one soft skin."

Own code: "In the recipe: the body's shape as a formula, and the placing of about 90 horns, 330 warts and 400 feet; a `near()` helper joining hundreds of `tex.ball` fields, to replace the lost marks; hand-keyed bending, creeping, feeding and startle. Outside it: two Python scripts. One measured each bone's turn per frame in the .glb. The other posed the exported skin by the glTF rules and printed its lowest point. I needed them because the program's build and its check of the file disagreed."

The one thing: "Have `build` and `export` judge the clips on the exported file, with scale handed on as an engine does it, and fail when that differs from the recipe. Today a clip can pass everything and still sink through the floor in a game."

(It also told of a mistake of its own: at about 04:43 it ran `pkill -f 'relay-art render'`, which stops renders in every folder of the machine. Number 20's "one render ended with exit code 144 and no picture" is from that time.)

### 20. a heart made of plumbing (odd)

![](made/20.jpg)

215,631 tokens, 32 calls, 26 minutes. Opus 5.6.

Unclear:
- "`a.box` and `solid.box` take `bev=`, but `solid.cyl` does not. The modelling page says 'On many: at=, rot=, seg=, bev=', but not which ones. That was my only recipe error, and its message was good."
- "No page says how to point a part along a direction. I had to work out the X-then-Y-then-Z angles myself."
- "`unfastened` says 'a piece of Brass lies on the Brass (21 such)' and gives one line number, inside a loop. It doesn't say which 21 or where."
- "It isn't clear when 2048 is enough. The build notes say many grains are 'finer than two pixels ... or size=4096', but the textures page calls 500 to 1000 px/m right for a held thing, and I had about 590."

Slow:
- "Rendering on the processor: 4 drafts of 427x512 in 52 s; 4 of 700x800 in 201 s; 3 of 900x900 in 292 s."
- "A full build with texture took 25 to 37 s, even when I had only moved one small pipe."

Missing:
- "Anything for plumbing. I made elbows, couplings, flanges, threaded ends, gate valves and handwheels by hand. `forge.dial` was the one ready part, and it was very good."
- "A 'point this along d' option, such as `at=p, along=d`."
- "A way to lay pipes side by side over a surface."
- "A way to move the finished asset so its lowest point is at z = 0. I had to wrap every `a.add`."

In the way, or misled:
- "The budget advice. At 170,471 triangles it named three single solids of 3,456 and suggested `.fewer(tris=2432)`. The real cost was small fittings repeated dozens of times, which it never said. `light=True` on the texture, plus plainer bolts, took it from 170k to 130k. The budget message doesn't mention `light=True`."
- "`art_query {\"parts\"}` showed 80 rows and 'more: 309', not sorted by size, so it didn't show where the triangles went."
- "`lods=\"auto\"` made a last LOD of about 280 triangles, which `art_review` then said would be seen to jump."
- "`check` on the exported .glb disagrees with `review`. It lists 207 faces against their normals, 4 holes and a one-sided sheet in the gauge (`forge.dial`'s own mesh), and a piece cutting through the glass. `review` said none of this."
- "Nothing told me my open pipe ends were blocked by the caps of the tubes behind them. A `z_fight` finding on another part led me to it."
- "One render piped into `head` ended with exit code 144 and no picture. I don't know why."

Own code: "All of the model is in the recipe, about 300 lines. `surf` and `lay`: the heart's form as a formula, pipes spread evenly over it. The fittings: `flange`, `mouth`, `threaded`, `wheel`, `valve`, `run` (pipe with cast elbows) and `tank`. No kit has them. `aim` and `fit`, to point parts along a direction."

The one thing: "Add a plumbing kit to forge: `forge.pipe(points, r, joints=\"flanged\"|\"soldered\"|\"threaded\", ends=\"open\")` that puts in its own elbows, couplings and open bores, with `forge.valve` and `forge.handwheel`. Second would be a budget message that groups repeated parts, for example '60 collars, 17,000 triangles, line 107'."
