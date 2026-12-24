# What a stranger ran into: 60 subjects made from `relay-art spec` alone

24 December 2026, `art-join` at 9b55731, release build, 4 processor cores, no graphics card.
I read the 30 `spec` topics and nothing else: not `docs/ART.md`, not the source. No code was changed.

## In short

- **29 of 60** came out usable as they were. **26** showed the right subject with something a player or an
  importer would trip over. **5** were not usable: skeleton warrior, crow, shark, breakable barrel, toon hero.
- **Nothing crashed.** 16 of the 60 end with a failing check, which stops `export`. In 11 of those 16 the check fails
  on the tool's own stock pieces (shirt over trousers, armour over mail, houses, a barrel, a jump), not on anything I shaped.
- 24 of the 60 stopped with an error on the first try. The messages are good: nearly all name the line and list
  the valid words. The costly faults are the silent ones, so those stand first.
- **Strong:** wolf, horse, dragon, the flesh mouth, armour, castle, ruins, the street in the rain, skies, fire,
  the explosion, sculpted props. 63 of 66 ready-made moves on a bare human pass every check.

The jobs in the last column are the six of this round: rooms, vehicles, robots, weapons, memory, guns.

| # | Fault | Who is hit first |
|---|---|---|
| 1 | A wall with a door is solid in the game | rooms |
| 2 | Characters are never held to the triangle budget (595,472 in the spec's knight) | robots, all characters |
| 3 | `done(tris=)` does nothing on rocks, and says nothing | landscapes, all |
| 4 | Stock shirt over stock trousers fails the plain walk, so it cannot be exported | all characters |
| 5 | Anything hollow fails its check | rooms, vehicles, robots |
| 6 | Horns take the paint off the head | characters |
| 7 | The colour given to `hair()` is ignored | characters |
| 8 | Holes in a hand near a swinging coat | characters |
| 9 | A sword is pinched, not held, and its guard goes through the hand | weapons, guns |
| 10 | Houses and most trees fail the budget as they come, the spec's own oak too | rooms, landscapes |
| 11 | Barrel, crate, chest and bucket cannot be broken | props |
| 12 | `.bend()` on a plain box gives a straight, tilted plank | vehicles, weapons, robots |
| 13 | A ring made with `solid.tube(path.circle(r))` has a gap | vehicles, robots |
| 14 | `.taper()` on a shape that was placed first shears it | vehicles, weapons, robots |
| 15 | `seconds=` is not kept: 10 asked, 74 taken | all |
| 16 | The daemon holds gigabytes and `stats` says nothing is held | memory |
| 17 | A build goes on for 40 s after its caller has quit | memory |
| 18 | Coloured glass turns clear when the skin is thinned | creatures |
| 19 | Thin grown parts vanish, then the error blames the skeleton | robots |
| 20 | `fly("flap")` refuses a body with wings and no legs | robots, creatures |
| 21 | Whole families have no word | rooms, creatures |
| 22 | `f.bone(at=)` counts from the origin, `f.socket(at=)` from its bone, and only one is said | robots, vehicles |
| 23 | Piping laid on a thick suit is hidden inside it | clothes |
| 24 | A waterfall down a rock goes into the rock half way | landscapes |
| 25 | `roof="shingle"` is ice blue on a house and brown alone | rooms |
| 26 | Three ready-made moves fail their own check | characters |
| 27 | A part floating beside a character is not reported | robots, vehicles |
| 28 | `greeble()` takes its arguments in another order than the spec says | vehicles, robots |
| 29 | `path.*` cannot be used for outlines | all |
| 30 | The word for a material depends on where it is said | all |
| 31 | The border between two grown materials is a staircase | creatures |
| 32 | `human("toon")` is a realistic person | characters |
| 33 | A close-up `on: "head"` cuts off the top of the head | all |
| 34 | Trousers are very wide, and go over riding boots | characters |
| 35 | Clothes keep an adult woman's shape on a child and in a space suit | characters |
| 36 | What I build may be 20 m high, what the tool builds 110 m | buildings, vehicles |
| 37 | A dressed character or a crag takes 36 to 85 s | all |
| 38 | One mistake is told per run, and a mistake late in a character costs seconds | all |
| 39 | The first page of the spec hides six topics | all |
| 40 | Shoes add 2 to 4 materials that stay unpainted | characters |

## 1. A wall with a door is solid in the game
```
a = Asset("SM_DoorWall")
a.add(world.wall("ashlar", length=4, height=3, door=True))
a.done()
```
**Expected:** a doorway one can walk through, or a finding. **Came out:** `ok: true`, no finding, and in the `.glb` one hull,
`UCX_SM_DoorWall_00`, over the whole 4 x 3 m. `world.arch(2.4, 3)` and a box with a door cut in it do the same.
A roof or a spiral stair does get the finding "its one hull is solid through the 93% of it that is open", so the check exists
and lets a door through. `done("mesh")` gives an open one (30 pieces).

## 2. Characters are never held to the triangle budget
```
f = Figure("SK_Knight")
f.human(height=1.8)
f.wear("Mail", ["spine", "pelvis", "clavicle", "upperarm", "lowerarm", "neck", "thigh", "calf"], out=.004)
f.armor("full", "Plate", trim="Gold")
f.helmet("armet", "Plate", trim="Gold")
f.done()
```
**Expected:** a finding over 120,000, as an Asset gets. **Came out:** 595,472 triangles and no word on it. This is the spec's own
example. My knight with a cape and a sword has 667,567; an engineer in shirt, vest and trousers 134,422.

## 3. `done(tris=)` does nothing on rocks, and says nothing
```
a = Asset("SM_Tower")
a.add(world.rock(200, "tower"), "Rock")
a.done(tris=20000)
```
**Expected:** 20,000; the spec says "160,000 triangles, for Nanite: done(tris=) says other". **Came out:** 159,498, `ok: true`, no finding, though it
is over the 120,000 budget too. `world.rock(2, "crag")` with `tris=2000` stays at 6,000. On terrain, trees, houses and a
plain ball it does nothing either, but there a note says "nothing sculpted for done(tris=) to thin".

## 4. Stock shirt over stock trousers fails the plain walk
```
f = Figure("SK_Clothed")
f.human()
f.add(cloth.wear("trousers", on=f), "Trousers")
f.add(cloth.wear("shirt", on=f), "Shirt")
f.done()
f.clip("Walk").walk(1.4)
```
**Expected:** passes; nothing here is my own shape. **Came out:** error "Trousers comes through Shirt by 8.3 mm at 0.2 s", and `export` writes nothing.
The dwarf, zombie, ranger, swordsman and climber all stopped on it. Climbing is worse: with `climb("mantle", high=2)`
the shirt is "torn by 252.3 mm" and the trousers show a 216 cm2 tear.

## 5. Anything hollow fails its check
```
a = Asset("SM_Tank")
a.add(solid.box((1, 1, 1)).thicken(.03), "Steel")
a.done()
```
**Expected:** a hollow box; the spec says "a closed body gets walls t thick". **Came out:** failed, "1 closed pieces face inward", fix "turn the part over (inside=False on a lathe)".
There is no lathe, and an inner wall has to face inward. The same for `cyl`, `ball`, and for any cut that stays inside the body
(`box.cut(ball)` with the ball in the middle). It stopped my lighthouse and my street lamps.

## 6. Horns take the paint off the head
```
f = Figure("SK_HornHead")
f.human()
f.horn("temples", "horn")
f.texture(tex.body(f))
f.done()
```
**Expected:** the painted head with horns. **Came out:** head and neck shiny, pale and blank like china, the body painted. On an orc with green skin the head
is pink. No finding. Without the `horn()` line the head is right.

## 7. The colour given to `hair()` is ignored
```
f = Figure("SK_H1")
f.human()
f.hair("long", "white")
f.texture(tex.body(f))
f.done()
```
**Expected:** white. **Came out:** dark brown. The same with "#ffffff", "ginger", "platinum", "auburn", "red" and "salt and pepper", and without
`texture()`. The build even names the material `M_Wizard_white`. It hit 8 of my characters. Works: `tex.body(f, hair="white")`, or `root="white", tip="white"`.
With `solid=True` a blue mohawk came out white.

## 8. Holes in a hand near a swinging coat
```
f = Figure("SK_Holes")
f.human()
f.add(cloth.wear("coat", on=f, fabric="wool", lapels=True, open=.05, long=1.1), "Coat", swing=1)
f.done()
f.clip("Idle", loop=True).idle(5, stance="hips")
```
**Expected:** whole hands. **Came out:** triangles missing from the back of both hands, where one looks into the hollow arm. No finding.
Shown in the rest pose. It looks as if skin that the coat covers in every clip is cut away (the spec says hidden skin is); the hands
rest under the coat in this one. Any pose the clips do not hold, a ragdoll or a blend, would show it.

## 9. A sword is pinched, not held
```
f = Figure("SK_Grip")
f.human()
f.socket("grip_r", "hand_r")
f.add(forge.sword("longsword"), at="grip_r")
f.grip("hand_r")
f.done()
```
**Expected:** a fist round the handle. **Came out:** `hand_r on grip_r: pinch, 62 x 24 mm thick`, index finger 10.9 mm off, fingers nearly straight, and a piece
of the guard coming out through the back of the hand. The dagger does the same (104 mm thick). The origin of a sword is its guard, and
that is what gets gripped. A plain `solid.cyl(.016, 1.7)` is gripped well ("power", skin within 1.3 mm).

## 10. Houses and most trees fail the budget as they come
```
oak = Asset("SM_Oak")
oak.add(world.tree("oak", height=9, seed=3))
oak.done(collide="convex", lods="auto")
```
**Expected:** passes, it is the spec's own example. **Came out:** failed, 192,044 triangles over the 120,000 budget. Bare: oak 264,622, birch 214,448,
pine 186,078, temple 134,292, houses 134,796 to 258,216. A house with a shop has 13 materials, one over the limit. The fix offered,
`done(tris=)`, does nothing on these (3). `leaves=.3` helps a tree (88,766); I found nothing for a house.

## 11. Barrel, crate, chest and bucket cannot be broken
```
a = Asset("SM_Barrel")
a.add(world.prop("barrel"))
a.done(shatter=shatter(8))
```
**Expected:** eight pieces: these are what a game breaks. **Came out:** "a part is not closed (16 open edges ...), so it cannot be cut or joined; cap it", pointing
at the `Asset(...)` line, about a part I did not make. Pot and bottle work. A box of my own breaks, but with white insides for wood.

## 12. `.bend()` on a plain box gives a straight, tilted plank
```
a = Asset("SM_BendBox")
a.add(solid.box((1, .3, .05)).bend(90), "Wood")
a.done()
```
**Expected:** a quarter circle, or a finding. **Came out:** 12 triangles, a flat plank at a slant, `ok: true`. With `.dense(.05)` before it, it is right.
The same thing removed the two long rails of a `solid.openwork()` band when I bent it into a crown.

## 13. A ring has a gap
```
a = Asset("SM_Ring")
a.add(solid.tube(path.circle(.34), .03), "Rubber")
a.done()
```
**Expected:** a closed tyre. **Came out:** a slot one step wide, no finding. `closed=True` mends it; the spec shows that word for `a.tube` only.

## 14. `.taper()` on a shape that was placed first shears it
```
a = Asset("SM_Saddle")
a.add(solid.box((.15, .26, .05), at=(0, .18, .9)).taper(.4, axis="y"), "Leather")
a.done()
```
**Expected:** the same wedge as without `at=`, higher up. **Came out:** 57.5 cm high instead of 5: a hanging blade. It tapers towards the origin, not its own
middle, and the spec does not say so.

## 15. `seconds=` is not kept
```
effect("Boom", "explosion", size=4)
a = Asset("SM_Crate"); a.add(world.prop("crate", 1)); a.done()
put(a, (2, 0, 0))
render("Boom", of="SM_Crate", effects=["Boom"], light="night", floor="#3a3530", size=[900, 700], seconds=10)
```
**Expected:** about 10 s, noisier. **Came out:** 74 s, `stopped_by: time`, no quicker than without `seconds` (76 s). A street in the rain with `seconds=25` took
105 s. Smoke, rain and sky seem to be a floor that the limit does not count. Measured on a quiet machine.

## 16. The daemon holds gigabytes and `stats` says nothing is held
Build my dark knight in a fresh daemon, then `relay-art stats`: `memory_mb` 2,523, and `parts` and `assets` both `entries: 0, bytes: 0`. After 16 characters and
their pictures: 8,403 MB, still 0 entries. **Expected:** figures and pictures counted, and let go. One robed wizard alone holds 1,688 MB.

## 17. A build goes on after its caller has quit
`timeout 3 relay-art build engineer.star`: the client is gone after 3 s, the daemon uses all four cores for another 40 s.
**Expected:** it stops, or a word to stop it. The result is kept, so asking again is instant, but after an edit the old and the new build
fight for the processor.

## 18. Coloured glass turns clear when the skin is thinned
```
f = Figure("SK_Slime")
f.bone("root")
f.egg((0, 0, .3), (.45, .45, .3), bone="root", mat="Jelly")
f.egg((.14, -.38, .38), .07, bone="root", both=True, mat="Eye", melt=.002)
f.grow(.02, tris=6000)
f.texture({"Eye": tex.like("porcelain", color="#101010")})
f.done()
material("Jelly", glass=1, color="#46c05a", depth=.3, rough=.05)
```
**Expected:** a green slime. **Came out:** clear as water. Without `tris=6000`, or without the eyes, it is green. No finding.

## 19. Thin grown parts vanish, then the error blames the skeleton
```
f = Figure("SK_Loose")
f.bone("root")
f.egg((0, 0, .3), .3, bone="root")
f.egg((1.2, 0, .3), .03, bone="root")
f.grow(.02)
f.done()
```
**Expected:** both, or an error that names the lost one. **Came out:** the small one is gone; warning "1 loose bits of skin were left out ... see to it where the
file was made". There is no file, and it does not say which. On my skeleton warrior it took all ten fingers, and `f.grip("hand_r")` then said "hand_r has no
fingers to close: skeleton(fingers=True)", which it already had.

## 20. `fly("flap")` refuses a body with wings and no legs
```
f = Figure("SK_Wing")
f.bone("root"); f.bone("body", "root", at=(0, 0, 1))
f.bone("wing_01_l", "body", at=(.1, 0, 1)); f.bone("wing_02_l", "wing_01_l", at=(.5, 0, 1))
f.bone("wing_01_r", "body", at=(-.1, 0, 1)); f.bone("wing_02_r", "wing_01_r", at=(-.5, 0, 1))
f.egg("body", .2); f.cap("wing_01_l", "wing_02_l", .05, .03, both=True)
f.grow(.03)
f.done()
f.clip("Flap", loop=True).fly("flap")
```
**Expected:** it flaps; the spec says "for a body with bones wing_01_l, wing_02_l .. and _r". **Came out:** "act() needs a body on two legs with a thigh_l". `walk()` refuses
a spider in the same way until each foot is named.

## 21. Whole families have no word
`f.beast("bird")`, `world.prop("table")`, `cloth.wear("robe", on=f)`, `tex.like("paper")` all stop with a good list of what there is. Missing, by how often I wanted them:
- creatures: bird, fish, insect or spider, anything with six or more legs, a bare skeleton
- things: table, chair, bed, shelf, lamp, bow, axe, hammer, shield, wheel
- clothes: hat, apron with straps, robe, backpack, crown
- stuffs to paint: paper, felt, wool, velvet, glass, chrome, rubber tyre, bread, lava
- moves: dance, eat, swim for a fish, walk for more than four legs
- small sizes: `forge.handle` starts at 15 mm and `forge.dial` ends at 340 degrees, so no watch and no clock

## 22. `f.bone(at=)` counts from the origin, `f.socket(at=)` from its bone
```
f = Figure("SK_B")
f.bone("root")
f.bone("a", "root", at=(1, 0, 1))
f.bone("b", "a", at=(1, 0, 0))
f.cap("a", "b", .1, .1); f.grow(.03); f.done()
```
**Expected:** `b` one metre beyond `a`, as a socket would be. **Came out:** `b` straight under `a`. The spec says "from the bone" for sockets and nothing for bones. My kraken's
arms hung down as a bundle of sausages; spider, shark and crow were wrong too, with no finding.

## 23. Piping laid on a thick suit is hidden inside it
```
f = Figure("SK_Cord")
f.human()
f.wear("Suit", ["spine", "pelvis", "clavicle", "upperarm", "lowerarm"], out=.03)
f.cord("Red", f.ring("upperarm_l:.6", both=True), wide=.02)
f.done()
```
**Expected:** two red rings on the sleeves; "each lies on what was put on before it". **Came out:** no red anywhere, no finding. Without the `wear()` line the rings are there.

## 24. A waterfall down a rock goes into the rock half way
```
tex.cover("Cliff", "mossy cliff")
cl = world.rock(60, "wall", seed=4)
c = Asset("SM_Cliff"); c.add(cl, "Cliff"); c.done()
fl = Asset("SM_Falls"); fl.add(world.falls(on=cl, face=0, top=.9, width=8)); fl.done(collide="none")
put(c, (0, 0, 0)); put(fl, (0, 0, 0))
```
**Expected:** water to the foot of the cliff. **Came out:** it falls half the height, then is behind the stone and never comes out. No finding.

## 25. `roof="shingle"` is ice blue on a house and brown alone
```
a = Asset("SM_H")
a.add(world.house("timber", roof="shingle"))
a.done()
```
**Expected:** the brown wood that `world.roof("shingle")` has. **Came out:** pale blue. The house calls the material `Shingle`, the roof calls it `Wood`; the spec's list of names has
no `Shingle` (nor `Room` and `Curtain`, which a lit house adds), so there is nothing to tell a stranger to paint it.

## 26. Three ready-made moves fail their own check
```
f = Figure("SK_J")
f.human()
f.done()
f.clip("Jump").jump(high=.8, far=1)
```
**Expected:** passes. **Came out:** error "foot_r jumps 143 degrees in one frame at 1.03 s"; a child and a toon too. Also `go("crawl")` as a loop ("hand_r is 121 degrees off") and
`gesture("cheer")` ("lowerarm_l jumps 25 degrees"). The other 63 of 66 moves I tried on a bare body pass.

## 27. A part floating beside a character is not reported
```
f = Figure("SK_F")
f.bone("root")
f.egg((0, 0, .3), .3, bone="root"); f.grow(.03)
f.add(solid.box((.2, .2, .2), at=(2, 0, 2)), "Iron", bone="root")
f.done()
```
**Expected:** "a part floats 140 cm from everything else", which an Asset says for the same two shapes. **Came out:** no findings. My horse carried its saddle 30 cm above its back.

## 28. `greeble()` takes its arguments in another order than the spec says
```
a = Asset("SM_Plate")
a.add(solid.box((1, 1, .1)).greeble(.2, "top", .5), "Steel")
a.done()
```
**Expected:** as the spec writes it, `s.greeble(size, side, share, seed)`. **Came out:** "`side` should be a list or tuple, not float `0.5`". With `side="top", share=.5` it works. On a 3 x 8.4 m
floor it alone puts the asset over the budget (135,164).

## 29. `path.*` cannot be used for outlines
```
a = Asset("SM_Disc")
a.add(solid.sheet(path.circle(.3), [], .05), "Wood")
a.done()
```
**Expected:** a disc. **Came out:** "`outer` should have 2 numbers, has 3: (0.3, 0.0, 0.0)". The same for `lathe()` profiles and `sweep()` sections, so `spline`, `arc`, `round` and `svg` are
no use where one draws a guitar body or a bottle. Way round: `[(p[0], p[1]) for p in path.circle(.3)]`.

## 30. The word for a material depends on where it is said
```
f = Figure("SK_X"); f.human()
f.add(cloth.wear("trousers", on=f, fabric="velvet"), "T")
f.done()
```
**Expected:** velvet, which the spec has. **Came out:** "no fabric named velvet". There are five lists that overlap only in part: `tex.like()`, `material(like=)`, `fabric=`, `grain=`, `weave`. `tex.like("wool")`,
`("velvet")` and `("glass")` say "is not painted: material(...) makes it so"; wool, felt and paper have a grain but no paint. `hair()` takes "brown", `tex.like(color="brown")` does not.
Seven of my first errors were this.

## 31. The border between two grown materials is a staircase
```
f = Figure("SK_Eye")
f.bone("root")
f.egg((0, 0, .3), .3, bone="root", mat="Skin")
f.egg((.12, -.27, .35), .07, bone="root", both=True, mat="Eye", melt=.002)
f.grow(.03)
f.done()
```
**Expected:** round eyes. **Came out:** eyes with square notches, one cell of `grow()` large. Seen on slime, kraken and spider. A finer cell only makes smaller steps.

## 32. `human("toon")` is a realistic person
```
f = Figure("SK_Toon"); f.human("toon")
f.texture(tex.body(f)); f.done()
```
**Expected:** large head, simple face, simple hands. **Came out:** real skin with pores, real lips and ribs, eyes a little larger. The other kinds do look like what they are called. Faces in general are close to one
another: the same full lips and green eyes whatever words I gave.

## 33. A close-up `on: "head"` cuts off the top of the head
```
f = Figure("SK_Head"); f.human()
f.texture(tex.body(f)); f.done()
render("Face", of="SK_Head", camera={"on": "head", "near": .16, "turn": 25})
```
**Expected:** the face. **Came out:** the picture is centred under the chin, half of it is vest, and the forehead is cut. It aims at the joint, not the middle of the head.

## 34. Trousers are very wide, and go over riding boots
```
f = Figure("SK_Boots"); f.human(masc=1)
f.shoes("riding", "Boot")
f.add(cloth.wear("trousers", on=f), "Trousers")
f.done()
```
**Expected:** trousers in the boots ("trousers go into what is high"), an ordinary cut. **Came out:** wide legs to the floor, only the toes of the boots seen. `fit="regular"` looks like two sizes too large on
the engineer, dwarf and ranger; `"slim"` looks regular.

## 35. Clothes keep an adult woman's shape
```
f = Figure("SK_Kid"); f.human("child", age=8, masc=0)
f.add(cloth.wear("dress", on=f, sleeve=.4), "Dress")
f.done()
```
**Expected:** a child's straight dress. **Came out:** a narrow waist and wide hips. In the same way a space suit from `f.wear(.., out=.03, fabric="canvas")` shows the bust under 3 cm of canvas, and nothing there takes it out.

## 36. What I build may be 20 m high, what the tool builds 110 m
```
a = Asset("SM_Lighthouse")
a.add(solid.cyl(3, 21), "Paint")
a.done()
```
**Expected:** passes, or a hint how. **Came out:** failed, "class default allows 0.0005 to 20 ... check the units". `world.tower(height=40)` passes. The way round is a class in `art.toml`, which only
`spec checks` tells, not the message.

## 37. Slow steps
Fresh daemon, quiet machine, no graphics card:

| Step | Seconds |
|---|---|
| Rock 160 m, "mount", with a castle on it | 74 |
| Knight in full armour, cape, tabard, sword, walk | 85 |
| Wizard: dress, cape, long hair, beard, idle | 60 |
| Engineer: trousers, shirt, vest, boots, gloves, idle | 40 |
| Dragon, 4096 pictures, two clips | 36 |
| Explosion picture, 900 x 700 | 76 |
| Rain street picture, 1280 x 720, 25 s asked | 105 |
| A chair, a lantern, a book | 1 to 35 |
| Compiling the tool for release | about 1,200 |

`world.rock(160, "mount")` alone is some 70 of the 74 s.

## 38. One mistake is told per run
```
f = Figure("SK_X"); f.human("ogre", without=["head"])
f.maw("spine_03:.35@0", teeth=26)
f.eye("spine_05:.3@30", size=.07)
f.horn("spine_05:.8@180", "spike", many=5)
f.done()
```
**Expected:** both mistakes at once. **Came out:** the horn's (`many=` needs `to=`); mended, the next run grows the body for 4 s and only then says that the eye's place has no skin. Mending that took 4 to 12 s a guess.
My spider took four runs and the shark three.

## 39. The first page of the spec hides six topics
`relay-art spec` ends with a list of topics. **Expected:** all of them. **Came out:** `materials`, `covers`, `water`, `places`, `sky` and `effects` are not in it, and no line there says the tool makes landscapes with water, skies
or spells. I found them by asking for a topic that does not exist, whose error lists all 30.

## 40. Shoes add materials that stay unpainted
```
f = Figure("SK_S"); f.human()
f.shoes("combat", "Boot")
f.texture(tex.body(f) | {"Boot": tex.like("leather")})
f.done()
```
**Expected:** one or two materials. **Came out:** `CreamThread`, `BlackRubber`, `Steel` and `BlackCloth` stay as materials of their own, four more draw calls a character. My engineer has 7 materials, without weapon or helmet.
The finding names them and says "name it in texture()", which works, but `shoes()` could paint its own.

## Smaller things, not ranked

- `render(light="noon")` answers "did you mean `moon`?".
- `.mirror("x")` moves the shape to the other side; the pair needs `weld=True`. The spec's words read as if one gets both.
- The tool warns about its own defaults: `solid.ball(.5)` "has about 24 sides"; every house "has about 6 sides, whose corners stand out by 206.4 mm".
- `solid.box((1, 1, 1)).bevel(.8)` is taken without a word.
- With `sky="dusk"` snow turns dark red, and the `snow` effect cannot be seen against it.
- The insides of shattered wood are white unless "Fracture" is painted.
- A sheet of `Combo` made with `.then("Guard")` is half idle: `then` adds the whole other clip.

## Checked, not checked

- **Checked:** each recipe above was run by itself and its picture or numbers looked at, apart from what is marked as seen in a larger subject. Times in 15, 17 and 37 are from a quiet machine; the 8,403 MB in 16 is from a busy session.
- **Not checked:** nothing was opened in Unreal or Godot. The holes in 8 were seen in the rest pose, not in a running game. No reference pictures (`match`, `trace`, `review`), no `convert` and no `film`. No graphics card, so pictures there will be faster.
- **The repository's own checks** at 9b55731, with no change made: clippy is clean; 670 tests pass and 26 fail. 20 of the 26 are one fault:
  "attempt to add with overflow" at `src/hide/lines.rs:154`, met when a debug build paints a person's skin (in `brute`, `figure`, `flesh`, `groom`, `heads`, `human`, `ink`, `limbs`,
  `lines`, `materials`). A release build runs past it. The other six:
  - `acting::a_blade_through_a_leg_is_said`: the held blade is said to be 9.8 cm in the body, near the pelvis.
  - `ground::a_hang_is_as_long_as_it_is_told_and_a_tall_hand_is_on_the_edge`: "elbow_r is 1.2 cm into ledge".
  - `materials::what_the_spec_shows_comes_out_as_said`: the spec's text does not name every stuff there is.
  - `physics::a_heap_that_falls_hard_gains_next_to_nothing_and_comes_to_rest`: "seed 4: gained 1815 J of 58164".
  - `review::a_reference_on_a_painted_ground_gives_its_camera_and_what_is_not_like_it`.
  - `shutter::as_many_threads_as_there_are_blur_the_same`: two pictures differ. It may be this slow machine, since a picture stopped by time is not the same twice.

## The 60

Usable as they came (29): wolf, dragon, giant spider, kraken, maw brute, crown, backpack, witch hat, treasure chest, lantern, longsword and scabbard, potions, open book, campfire, chair, office desk, pocket watch, guitar, bread and
cheese, ruined temple, stone bridge, windmill, lake valley, canyon, volcano island, fire, storm mage, explosion, smashed crates.

Right subject, something wrong (26): wizard (7), orc (6), child (7, 35), engineer (7, 34), dark knight (2, 4), dwarf smith (4, 7), elf archer (7, no bow), zombie (4), samurai (plates through the neck), astronaut (23, 35), warhorse (27), slime (18),
pleated skirt (torn in a turn), detective (7, 8), cloak ranger (4, 34), bicycle (13, 14), tavern (10, 25), lighthouse (5, 36), sci-fi corridor (28), castle on a mount (1, 37), snow forest (10), street in the rain (5, 10), cliff with waterfall (24),
sword combo (4, 9), goblin who talks (7), climbing set (4).

Not usable (5): toon hero (26, 32), skeleton warrior (19), crow (20, 21), shark (21), breakable barrel (11).
