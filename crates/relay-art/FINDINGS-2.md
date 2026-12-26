# What a stranger ran into, second round: 60 harder subjects made from `relay-art spec` alone

26 December 2026, `art-duet` at 8b09f2742, release build, 4 processor cores, no graphics card.
I read the 37 `spec` topics and nothing else: not `docs/ART.md`, not the source, not the tests. No code was changed.
The first round is `FINDINGS.md` beside this file.

## In short

- **15 of 60** came out usable as they were. **37** showed the right subject with something a player or an
  importer would trip over. **8** were not usable: centaur, mermaid, owl, elephant, kimono, rice terraces, tornado, a rider on a jumping horse.
- **The first round had 29 of 60, 26 and 5.** The two counts are not like for like. These subjects were picked to be harder: two bodies in one,
  a figure on a horse, cloth over cloth over armour, three clips a figure. The checks are stricter too.
  Round one's own wolf and dragon, both strong then, are refused by `export` now (1).
- **Nothing crashed.** 26 of the 60 end with a failing check, which stops `export` (16 last time). In 18 of those 26 a stock piece or a
  stock move is among what fails, not only what I shaped.
- **Places, buildings, props and effects are where it is strong: 13 of the 15 usable ones.** People and beasts are where it is weak:
  of 33 subjects that are people or beasts, 2 were usable as they came.
- About 30 of the 60 stopped with an error on the first try. The messages are good, as before: most name the line and list the valid words.
- Of the first round's 40 faults, **17 are gone, 5 are half gone and 18 are still there**. The table is near the end.

| # | Fault | New or old | Who is hit first |
|---|---|---|---|
| 1 | Stock beasts fail their own check, so none that bites, howls or roars can be exported | new | creatures |
| 2 | Copies that cross each other vanish in `join()` and `cut()`, in silence | new | vehicles, props |
| 3 | Stock shirt over stock trousers fails nearly every clip | old 4 | all characters |
| 4 | A robe torn into a 30 m spike by `go("sit")` | new | characters |
| 5 | Five of the eight stock swords are pinched, and the guard goes through the hand | old 9 | weapons |
| 6 | Human and beast cannot be joined, and no figure can ride, carry or fight another | new | characters |
| 7 | `gesture("reload")` does not reload | new | guns |
| 8 | `go("belly")` with a rifle puts both arms in the floor | new | guns |
| 9 | Stock armour breaks in stock moves | new | characters |
| 10 | A stock greatsword goes into the body in the stock two-handed blows | new | weapons |
| 11 | The colour given to `hair()` is ignored | old 7 | characters |
| 12 | Horns take the paint off the head | old 6 | characters |
| 13 | `groom()` refuses after minutes, and the way out it names is refused too | new | characters, creatures |
| 14 | A staff or crook is held upside down | new | weapons |
| 15 | Grown limbs and hung parts that float are said on one figure and not on another | old 27 | creatures, robots |
| 16 | Characters are never held to the triangle budget (596,496) | old 2 | all characters |
| 17 | A mistake in a clip is told only after the whole body is built | old 38 | all characters |
| 18 | `seconds=` is not kept: 10 asked, 73 taken | old 15 | all |
| 19 | The daemon holds 10 GB and `stats` says nothing is held | old 16 | memory |
| 20 | A build goes on after its caller has quit | old 17 | memory |
| 21 | In a long session the same step takes 5 to 20 times as long, and a healthy `plan=` is called a loop | new | all |
| 22 | `horn()`, `maw()` and `crust()` say "needs a body" about a beast that has one | new | creatures |
| 23 | A figure cannot be put in a place, and `of=` drops the place | new | landscapes |
| 24 | The camera the spec shows for places is refused in a recipe | new | landscapes |
| 25 | Two robot moves in one clip lie on top of each other | new | robots |
| 26 | `weather()` eats holes through thin stone | new | props |
| 27 | A picture inked on a jacket's back is tilted | new | clothes |
| 28 | Holes in a hand near a swinging coat, now told, still there | old 8 | characters |
| 29 | Things laid over loose cloth or a thick suit sink into it | old 23 | clothes |
| 30 | Fur grows through plates, and nothing fits a horse | new | creatures |
| 31 | Coloured glass turns clear when the skin is thinned | old 18 | creatures |
| 32 | Whole families still have no word | old 21 | all |
| 33 | A stepped `plan=` comes out as soft ripples | new | landscapes |
| 34 | A treehouse of stock parts fails the budget that trees and houses are let off | new | buildings |
| 35 | Trousers are very wide and go over riding boots | old 34 | characters |
| 36 | Six places where the spec and the tool differ | new | all |
| 37 | Room pieces start at a corner, and it is not said | new | rooms |
| 38 | Swords are strangers to the rest of the weapons | new | weapons |
| 39 | Two of three notes about hidden water were wrong | new | landscapes |
| 40 | Slow steps | old 37 | all |

"Old 4" is number 4 of the first round.

## 1. Stock beasts fail their own check
```
f = Figure("SK_Wolf")
f.beast("wolf")
f.done()
f.clip("Bite").strike("bite")
```
**Expected:** passes; nothing here is mine. **Came out:** error "one sees into Mouth, its wrong side out or a hole in it, 181 cm2, near jaw", and `export` writes nothing.
The same for dog, cat, horse, deer, boar and bear, from 31 to 255 cm2. A bare dragon, raptor or wyvern with no clip at all fails at the tip of its tail
("one sees into Skin ... near tail_08, standing"), and a rat's ears tear in its walk and idle.
Round one's own wolf and dragon recipes, which I called strong then, now end with three and four such errors.
In the pictures the wolf's open mouth looks whole and right, close up too. So either the check is wrong about mouths, or the inside of the mouth faces the wrong way, which the tool's own
picture, drawing both sides, would not show but a game would. I could not tell which from outside.

## 2. Copies that cross each other vanish in `join()` and `cut()`
```
bar = solid.box((.06, .06, 1.9))
rim = solid.cyl(.75, .12, rot=(0, 90, 0), seg=64)
a = Asset("SM_Wheel")
a.add(rim.join(bar.around(3, axis="x")), "Red")
a.done()
```
**Expected:** a wheel with three bars through it. **Came out:** one bar, `ok: true`, no word. With `.around(4)` or `.around(6)` all are gone, and
`box.cut(bar.add(bar.move(rot=(90, 0, 0))))` leaves the box as good as whole (12 triangles, 130 when done right).
One by one works: `rim.join(bar, bar2, bar3)`. It took every spoke out of my locomotive's wheels, and I saw it only in the picture.

## 3. Stock shirt over stock trousers fails nearly every clip
```
f = Figure("SK_Clothed")
f.human()
f.add(cloth.wear("trousers", on=f), "Trousers")
f.add(cloth.wear("shirt", on=f), "Shirt")
f.done()
f.clip("Walk").walk(1.4)
```
**Expected:** passes. **Came out:** "Trousers comes through Shirt by 4 mm at 1 s" (8.3 mm in round one) and "calf_l jumps 13 degrees in one frame at 0.03 s".
Aiming a rifle tears the shirt by 30 mm, a sword attack leaves 44 cm2 of hole, a crouched walk 55 mm. Jackets and coats do the same.
It stopped the biker, both duellists, the trooper, the diver, the sniper and the ball gown.

## 4. A robe torn into a 30 m spike by `go("sit")`
```
f = Figure("SK_X")
f.human(weight=1.5, tris=8000)
f.add(cloth.wear("dress", on=f, fabric="silk", sleeve=.9, leg=.7, tris=5000), "Robe")
f.done()
c = f.clip("Sit")
c.scene({"seat": solid.box((.7, .6, .47), at=(0, .45, .235))})
c.go("sit")
```
**Expected:** a dressed person sits down. **Came out:** the skin 37 mm through the dress and a hole of 75 cm2. My king, with a heavier robe down to the floor and a throne,
got "drawn out 3076 times": a blade of cloth 30.6 m long out of the picture, seven failing checks, and the clip took more than 245 s to make.

## 5. Five of the eight stock swords are pinched
```
f = Figure("SK_Grip")
f.human()
f.socket("grip_r", "hand_r")
f.add(forge.sword("longsword"), at="grip_r")
f.grip("hand_r")
f.done()
```
**Expected:** a fist round the handle. **Came out:** the same as in round one: `pinch, 62 x 24 mm thick`, straight fingers, and an arm of the guard out through the back of the hand.
Arming, longsword, falchion, sabre and dagger are pinched; greatsword, rapier and seax are held with a fist ("power"). Only the dagger gets a warning.
The kits of `spec weapons` are held well with `forge.hold()`, which refuses a sword (38).

## 6. Human and beast cannot be joined, and no figure can use another
```
f = Figure("SK_Centaur")
f.beast("horse")
f.human()
f.done()
```
**Expected:** some way to a centaur, or a word that there is none. **Came out:** refused, as is `human(without=["legs"])`. So I grew one from
bones, and its arms and forelegs hung clear of its body (15). A mermaid from `human()` and `f.cap(.., mat="Tail")` has a web between the legs and patches of shorts over the tail,
"drawn out to 76 times its length". In the same way there is no riding pose (`go("sit")` refuses a seat 1.2 m high), no figure at another's hand or back, and two people cannot be
played against each other: my duel is two clips started together and hoped for. Five of my 60 subjects needed this.

## 7. `gesture("reload")` does not reload
```
f = Figure("SK_X")
f.human(tris=8000)
r = forge.gun("rifle")
f.socket("grip_r", "hand_r"); f.add(r, at="grip_r"); f.grip("hand_r", r); f.grip("hand_l", r)
f.done()
f.clip("Reload").gesture("reload", stance="aim")
```
**Expected:** the left hand takes the magazine out and puts one in. **Came out:** the rifle tips and comes back. The hand never leaves the foregrip and the magazine never moves; the check says
only "Rubber goes 4.0 cm into the body". The gun has a Reload clip of its own; nothing in the spec says how to play the two together.

## 8. `go("belly")` with a rifle puts both arms in the floor
The recipe of 7 with `f.clip("Prone").go("belly")`.
**Expected:** a soldier crawls with the rifle. **Came out:** ten errors: hand_l 23.5 cm into the floor, hand_r 14.8, both elbows 16 to 18, the gun 9.5 cm into the chest, "lowerarm_l jumps 84 degrees in one frame",
and "it would fall". Bare hands pass.

## 9. Stock armour breaks in stock moves
```
f = Figure("SK_X")
f.human()
f.armor("arms", "Plate")
f.done()
f.clip("Block").block("high", hold=1)
```
**Expected:** passes. **Came out:** five errors, one of them in a plain idle: "vambrace_l shows through gauntlet_l, 12 cm2",
"Skin comes through pauldron_r by 31.7 mm", "Head comes through pauldron_r by 28.3 mm".
On my warden the shoulder plates let 55 mm of suit through and the head goes 35 mm into a shoulder plate. `armor("torso")` alone, with `idle(4)`, fails twice: "Skin comes through gorget by 14.1 mm", and its belt, "both ends stop in the air".

## 10. A stock greatsword goes into the body
```
f = Figure("SK_X")
f.human(tris=8000)
s = forge.sword("greatsword")
f.socket("grip_r", "hand_r"); f.add(s, at="grip_r"); f.grip("hand_r"); f.grip("hand_l", "grip_r")
f.done()
f.clip("Guard", loop=True).idle(4, stance="two_handed")
f.clip("Over").strike("overhead", start="Guard")
f.clip("Slash").strike("slash", start="Guard")
```
**Expected:** passes; this is what the two are for. **Came out:** both blows fail, "what hand_r holds goes 6 to 8 cm into the body", near the neck.

## 11. The colour given to `hair()` is ignored
```
f = Figure("SK_X")
f.human(tris=8000)
f.hair("long", "red")
f.texture(tex.body(f), size=512)
f.done()
```
**Expected:** red. **Came out:** dark brown, as in round one. "platinum", "blonde" and "grey" too. It hit the angel, the mermaid, the king and the countess. `groom()` keeps its colour: a white beard is white.

## 12. Horns take the paint off the head
Number 6 of the first round, unchanged: `f.horn("temples", "horn")` with `tex.body(f)` gives a pale head like china on a painted body, and no finding.

## 13. `groom()` refuses after minutes, and its way out is refused too
```
f = Figure("SK_X")
f.human(tris=8000)
f.add(cloth.wear("cowl", on=f, hood="up", sleeve=.7), "Net")
f.groom("fur", "#6b6a3a", on="Net", length=.11, clump=.8, stand=.2)
f.done()
```
**Expected:** a shaggy cloak, or a refusal with a number that works. **Came out:** 1.85 million strands, over the limit of 400,000, "thick=0.20". With .20 it is refused again (829,228, "thick=0.46"), and
with .46 again (1.15 million). `thick=.03` gives 556,263. I found no value that passes, so a ghillie suit cannot be made. In a full character the refusal came after 210 s, on the griffin after 275 s.

## 14. A staff or crook is held upside down
```
f = Figure("SK_X")
f.human(tris=8000)
forge.hold(f, forge.staff("crook", long=1.6), both=False)
f.done()
f.clip("Walk", loop=True).walk(1.2)
```
**Expected:** the crook over the shoulder, the foot at the ground. **Came out:** the crook drags at the ground and the foot is in the air. No finding. My lancer's lance points backwards in the gallop in the same way.

## 15. What floats is told on one figure and not on another
My centaur (`recipes/a01`): both arms and both forelegs, grown with `f.cap()`, hang clear of the body, and the head is not there at all. **Expected:** the warning "a piece hangs in the air", which my
locomotive did get for its axles. **Came out:** `ok: true`, no finding, exported. The scorpion's tail plates and a cage half a metre above an elephant's back pass in the same silence.
And when a loose bit of skin is left out, the warning still says "see to it where the file was made" and does not name the part.
Parts that go through each other are not told either: a rifle's muzzle out of the side of its case, masts through a bottle.

## 16. Characters are never held to the triangle budget
The spec's own knight has 596,496 triangles (595,472 in round one) and no word on it. My lancer has 594,697, the winged angel 573,241, the ball gown 488,580. An Asset is stopped at 120,000.

## 17. A mistake in a clip is told only after the whole body is built
```
f.clip("Sit", 2).go("sit")
```
on a dressed figure. **Expected:** the error at once, since the clip is too short whatever the body is. **Came out:** the same good message, after 236 s for my king and 330 s for the sniper. One mistake is told per run, so the
next one costs as long again. Number 38 of the first round is unchanged as well.

## 18. `seconds=` is not kept
Number 15 of the first round (an explosion, `seconds=10`): 73 s, 74 then. The answer now says where it went: "13 setting up, 59 drawing". My chess set's close-up with `seconds=40` was still
drawing after 229 s when I stopped it, and the witch's cellar with 40 took more than 120. A swamp with 60 took 83. Most others keep to 42 to 50 of 40.

## 19. The daemon holds 10 GB and `stats` says nothing is held
After 87 minutes and 45 subjects: `memory_mb` 10,050, `parts` and `assets` both 0 entries, 0 bytes. **Expected:** what it holds is counted and let go. The machine has 16 GB. Only stopping the daemon gives it back.
A fresh one is at 1.8 GB after one man in armour and at 3.4 GB after the last 14 subjects.

## 20. A build goes on after its caller has quit
`timeout 3 relay-art build clothed.star` (the recipe of 3): the client is gone after 3 s, and the daemon still used 2 of the 4 cores 25 s later. The first round measured 40 s.
**Expected:** it stops, or a word to stop it.

## 21. In a long session the same step takes 5 to 20 times as long
Seen in my first two hours with one daemon, two recipes at a time: the paint of a man in stock armour 152 s, the lancer 152 s, a griffin 275 s; one leaf of a sliding door, 400 triangles, 157 s, its twin 7.5 s.
And `world.terrain(plan=lambda ..)` stopped with "ran for over 60 s ... a loop never ends", about a function without a loop. **Expected:** about the same time each time.
**On a fresh daemon:** the man in armour 38 s, the terrain 0.9 s. I could not bring it back in a short test: two such men at once took 53 and 64 s, one beside a large picture 38 s, which is fair.
What the long session had besides is builds that went on after their caller was gone (20) and 10 GB held (19); I take those to be the cause, but have not proved it.
The 60 s limit counts the clock on the wall and not the work of the function, so any busy moment can call good code a loop.

## 22. `horn()`, `maw()` and `crust()` say "needs a body" about a beast that has one
```
f = Figure("SK_X")
f.beast("wolf")
f.horn("head:.5@0")
f.done()
```
**Expected:** a horned wolf. **Came out:** "needs a body: call it after human() ...", which is what I did with `beast()`. After any `f.cap()` it works, which nothing says. The spider refuses `cap()` and `egg()` itself ("of many pieces"),
so a scorpion or a crab must be hung on as solids. A second dragon head gets no mouth: "no skin at" it.

## 23. A figure cannot be put in a place, and `of=` drops the place
```
g = Asset("SM_G"); g.add(world.terrain(100, 5, "hills"), "Land"); g.done(tris=20000)
f = Figure("SK_X"); f.beast("wolf"); f.done(); f.clip("Idle", loop=True).idle(4)
p = world.place(g, eye=(0, -40), look=(0, 0))
p.put(f, at=(0, -30))
```
**Expected:** a wolf on a hill. **Came out:** refused, as is `put(f)`. `render(of=[place, wolf])` takes both, and then the place's eye, sky and air are gone without a word: my reef was a slab on black.

## 24. The camera the spec shows for places is refused in a recipe
`spec places` shows `{"from": (x, y), "to": (x, y), "up": 1.7}`. In `render("a", camera={"from": (0, -40), "to": (0, 0), "up": 2})` of a recipe **came out** "no option up", then "three numbers".
The same words on the command line work.

## 25. Two robot moves in one clip lie on top of each other
```
f = Figure("SK_R1"); f.robot("mech"); f.done()
c = f.clip("WalkOff"); c.robot("walk", travel=True); c.robot("shut_down")
```
**Expected:** it walks, then shuts down, or a word that the second starts at 0. **Came out:** one clip of 2.4 s (`shut_down` alone is 5 s) in which both run at once: both feet 17 cm under the floor and sliding 535 cm.
The checks catch it, but blame the feet. The humanoid does the same (82 cm of sliding, a hose that jumps 45 degrees).

## 26. `weather()` eats holes through thin stone
```
s = solid.cyl(1.6, .35, seg=72).cut(solid.cyl(1.35, .6, at=(0, 0, .14), seg=72))
a = Asset("SM_Dish"); a.add(s.weather("stone", age=.5), "Stone"); a.done()
```
**Expected:** an old stone basin. **Came out:** the floor, 1.5 cm of stone, is eaten to scraps with holes a hand to an arm wide; only the rim is left. `ok: true`, and the one finding is that it is not painted.

## 27. A picture inked on a jacket's back is tilted
```
f = Figure("SK_X")
f.human(tris=8000)
f.add(cloth.wear("jacket", on=f, fabric="leather"), "Tee")
f.ink("skull", at="spine_05:.4@180", size=.2, on="Tee", kind="paint", color="#d8d2c4")
f.texture(tex.body(f) | {"Tee": tex.like("cloth", color="#20242a")}, size=1024)
f.done()
```
**Expected:** a skull upright on the back. **Came out:** turned about 30 degrees. On a tee it is straight. On my biker, with a belt and trousers besides, it is not there at all, and nothing says so.

## 28. Holes in a hand near a swinging coat
Number 8 of the first round. It is told now, "one sees into Skin ... 8 cm2, near thumb_03_l", and stops `export`. **Expected:** whole hands. So the stock coat with the stock idle cannot be exported.

## 29. Things laid over loose cloth or a thick suit sink into it
Number 23 of the first round (red piping on a 3 cm suit) is unchanged: no red, no finding. New in the same family: `cloth.band("spine_02", h=.26, on=f)`, a wide sash, over a loose `cloth.wear("dress")`
shows as rags, and `f.panel()` over that dress is hidden. That is why my kimono is not one.

## 30. Fur grows through plates, and nothing fits a horse
A horse with `f.panel()` or solid plates on neck, chest and rump: its coat grows through all of them, and nothing says to shave under them. The chest plate lets the foreleg 60 mm through in the stock gallop. There is no `armor()` for a beast.
**Expected:** hair hidden by what lies on it, as skin is.

## 31. Coloured glass turns clear when the skin is thinned
Number 18 of the first round, unchanged. The green slime is clear as water with `tris=6000`.

## 32. Whole families still have no word
Much of last time's list is there now: birds, fish, spider, skeleton, furniture, bow, axe, shield, wheels. Missing, met in these 60:
- creatures: owl (an owl made from "bird" is a parrot), elephant, crab, scorpion, bat, an angler's toothed mouth
- clothes: kimono or anything that wraps over, robe with a train, tutu (`cloth.skirt(along="hips")` splits front and back in an arabesque), cocked hat, ghillie suit
- places: under water (clouds stand in the sea), coral, terraces, room light from candles (a dozen in a cellar light nothing)
- effects: a funnel or anything that spins, so no tornado; waves on a sea in a storm
- things: a clock face (`forge.dial` is a gauge from 0 to 12 over 270 degrees), paper, cork; `Cork` and `Paper` are names the tool gives its own materials, and `tex.like()` knows neither

## 33. A stepped `plan=` comes out as soft ripples
```
g = Asset("SM_G")
g.add(world.terrain(260, 70, "hills", seed=9, plan=lambda u, v: math.floor((.1 + .9 * v) * 14) / 14), "Land")
g.done(tris=300000)
```
**Expected:** 14 terraces. **Came out:** soft waves with no level ground on them and no edge, and no word that a plan is smoothed. With a view from the ground my rice terraces were a plain hill.

## 34. A treehouse of stock parts fails the budget that trees and houses are let off
A deck, two stock walls and `world.roof("shingle")`: 138,000 triangles, "over the 120,000 budget", not exported. The tree it stands in has 428,000 and passes, a stock house 240,158.
**Expected:** the same parts count the same.

## 35. Trousers are very wide and go over riding boots
Number 34 of the first round, unchanged. `fit="slim"` is still an ordinary cut. Seen on the pirate, the biker and the rider.

## 36. Six places where the spec and the tool differ
- `tex.engrave`: the spec names `family` first, the first argument is `fill`, so `tex.engrave("sun")` is refused.
- Skeleton: `spec life` says what is made for a `human()` hangs on it; `f.armor()` says "no skin hangs on spine, pelvis, clavicle".
- `cloth.wear("tshirt", sleeve=.05)`: the error speaks of "the hem cut", and if armour follows it blames the armour's line. `.15` works, and so does `0`.
- The spider's belly is `abdomen_01`; `spec robots` says `abdomen`.
- `world.tree(lean=)` wants a pair of numbers and `gems=` on a hat only True or False; neither is said.
- `f.bone(at=)` counts from the origin and `f.socket(at=)` from its bone. Still unsaid (number 22 of the first round).

## 37. Room pieces start at a corner, and it is not said
`a.add(room.floor(...))` beside things placed round the middle leaves half of them off the floor. **Expected:** the middle, as `solid.box` has it, or a line in `spec rooms`. My garage and armoury both stand half beside their floor.

## 38. Swords are strangers to the rest of the weapons
```
forge.hold(f, forge.sword("longsword"))
```
**Expected:** held, like an axe. **Came out:** "hold() takes a weapon such as forge.axe("bearded"), not kit(Blade, Steel, Grip, Wire, Brass)". `forge.paint()` refuses swords as well. With `forge.hold()` they might lose fault 5 too.

## 39. Two of three notes about hidden water were wrong
"the ground hides SM_BogWater: up=83 sees it", said of a swamp whose water fills half the picture; the same of a sea round an island. On my oasis the same note was right and saved me a run.
**Expected:** silence when the water is in the picture.

## 40. Slow steps
Fresh daemon, quiet machine, no graphics card, unless said:

| Step | Seconds | Memory after |
|---|---|---|
| Explosion, 900 x 700, `seconds=10` | 73 | |
| Mech, idle to shut-down, three clips | 54 | |
| Humanoid robot, 4096 pictures, one clip | 47 | |
| Man in full stock armour, 2048 pictures | 38 to 44 | 1.8 GB |
| Dragon, 4096 pictures, two clips (36 in round one) | 30 | |
| Shirt and trousers, painted | 30 | |
| Bare man with rifle, crawl and reload | 30 | |
| Wolf, 2048 pictures, three clips | 26 | |
| Long coat and an idle | 24 | |
| Bare human, three clips | 5.6 | |
| Terrain with a `plan=` | 0.9 to 1.5 | |
| Five guards in five armours, built and exported | 130 | 4.3 GB |
| `weather()` on a stone rim with its paint (long session) | 144 | |
| Export of a sunken ship (long session) | 119 | 10 GB |
| King, sniper, countess, cyborg, diver, each with cloth (long session) | over 280 | 5 to 7 GB |
| Compiling the tool for release, `--bin relay-art` | about 1,080 | over 16 GB without `--bin` |

The dressed people are the ones that hurt: every change of a sleeve costs the whole body again.

## The first round's 40 faults, run again

I ran the 35 smallest recipes of the first round on this build, and the rest as words. I read that file's faults only after my 60 were judged (but see "Checked").

| First round | Now |
|---|---|
| 1 door wall is solid | **gone**: 30 hulls round the door |
| 2 characters and the budget | still there: 596,496 (16) |
| 3 `done(tris=)` on rocks | **gone**: 19,810 of 20,000 asked |
| 4 shirt over trousers | still there, 4 mm instead of 8.3 (3) |
| 5 anything hollow fails | **gone** |
| 6 horns take the paint off | still there (12) |
| 7 colour of `hair()` | still there (11) |
| 8 holes in a hand by a coat | half: it is told now, the holes are still there (28) |
| 9 a sword is pinched | still there for five of eight swords (5) |
| 10 houses and trees over the budget | **gone**: the oak has 96,352, houses pass with 240,158 |
| 11 barrel cannot be broken | **gone**: eight whole pieces |
| 12 `.bend()` on a box | **gone** |
| 13 gap in a ring | **gone** |
| 14 `.taper()` shears | **gone** |
| 15 `seconds=` | still there: 73 for 10 (18) |
| 16 memory of the daemon | still there: 10 GB, counted as 0 (19) |
| 17 build goes on after the caller quit | still there (20) |
| 18 coloured glass clear when thinned | still there (31) |
| 19 thin grown parts vanish, not named | still there, same words |
| 20 `fly("flap")` without legs | **gone** |
| 21 families with no word | half: birds, fish, spider, skeleton, furniture, bow, axe, shield are there (32) |
| 22 origin of `f.bone(at=)` unsaid | still there (36) |
| 23 piping hidden in a suit | still there (29) |
| 24 waterfall into the rock | **gone**: water to the foot |
| 25 shingle is ice blue | **gone**: brown |
| 26 jump, crawl and cheer fail | **gone**: all three pass |
| 27 floating part not reported | half: the old recipe is told, a grown limb or a cage is not (15) |
| 28 order of `greeble()` | **gone** |
| 29 `path.*` for outlines | **gone** |
| 30 five lists of stuffs | still there: `fabric="velvet"` refused; "canvas" is a cloth and no paint |
| 31 staircase between grown materials | still there |
| 32 `human("toon")` is realistic | still there, only the eyes are larger |
| 33 close-up cuts the head | **gone**: whole head, well framed |
| 34 wide trousers over boots | still there (35) |
| 35 woman's shape on a child | half: the child's dress is straighter, still drawn in at the waist |
| 36 20 m limit | **gone**: a warning, no stop |
| 37 slow steps | half: see 40 |
| 38 one mistake per run | still there (17) |
| 39 topics hidden | **gone**: the first page lists all |
| 40 shoes add unpainted materials | still there: `CreamThread`, `BlackRubber`, `Steel`, `BlackCloth` |

## What got better, seen in the 60

- **Places:** a street in the rain, an oasis, a swamp and an ice cave came out right at the first or second try. The answer says how much was strewn, what hides what and where to stand.
- **Things that move by themselves:** typewriter, pipe organ, carousel and the mech have clean parts, clean clips and good paint. The mech in particular is as good as anything I have seen from the tool.
- **Rifles in hands:** the aim, both hands and the sight line are right at once.
- **Effects** export with their pictures and their numbers.
- **Findings** are far better at telling what is wrong with cloth and skin: where, how large, at what second, seen from where. Faults 1, 3, 9 and 28 are known because of that.
- `light="noon"` now answers "did you mean `day`", and a bevel wider than its box is refused with the numbers.

## Smaller things, not ranked

- `render(camera={"on": "head"})` frames all that hangs on the head, so a diver's air hose fills the picture.
- `groom()` on "Head" of a griffin covers the eyes.
- Moving only a pirate's eyepatch turned a coat that passed into one that is "torn by 53 mm" in the same stock idle: what passes can depend on things far away.
- A stock ship at `tris=6000` has "4 edges turned over against each other" and 15 materials, so it does not export.
- `solid.mirror("x")` still moves the shape instead of adding its twin.
- Pouches and boots bring `BlackLeather`, `CreamThread` and others, unpainted (number 40 of the first round).
- `p.strew(near={"water": 0})` lays things on the ground, also under water: lily pads lie on the bottom.
- An export of a large wreck takes 119 s.

## Checked, not checked

- **Checked:** each of the 60 was built, looked at whole and close up, and put through `export`. Each recipe above was run by itself, apart from what is marked as seen in a larger subject. The first round's recipes were run on this same build.
- **I knew some things before I started.** While looking up the first round's list of subjects I saw the headings of its faults and its working notes, not the text of them. So I may have
  walked round one or two, or met them sooner than a stranger would.
- **Not checked:** nothing was opened in Unreal or Godot. No reference pictures (`match`, `trace`, `review`), no `convert`, no `film`. No graphics card, so pictures there will be faster.
- **Tests were not run**, since no code was changed. The full run on this commit is the join's own: 950 pass, 2 fail (`physics.rs`, `shoes.rs`).
- Eight of the slowest subjects had their build cut at 280 s, most of them while a picture was being made beside it, and were finished by the picture or the export that followed.
- Building the tool with plain `cargo build --release` ran out of memory at 16 GB (four programs linked at once); `--bin relay-art` works, about 18 minutes.

## The 60

Usable (u), something wrong (w), not usable (n).

Usable as they came (15): five guards in five armours, centipede, typewriter, pipe organ, birdcage with a robin, chess set, cathedral, pagoda, space station bridge, desert oasis, ice cave, swamp, neon street in the rain, portal gate, storm over a keep.

Right subject, something wrong (37): lancer on an armoured horse (14, 30), plague doctor (coat torn, 3), pirate with a parrot (3, 35), four-armed guard (the added arms stretch), king on a throne (4, 11), winged angel in plate (9, 11), cyborg (9),
ballerina (32), old monk (14), griffin (13, 22), hydra (1, 22), anglerfish (32), skeleton king (10, 36), scorpion (15, 22), crab (22, 32), bat (32), treant (skin torn in a blow), koi pond (26), ball gown (3, 11),
biker (3, 27), ghillie sniper (8, 13), diver (3), grandfather clock (32), locomotive (2), carousel (crude horses, a star afloat, 15), ship in a bottle (15), rifle in a case (15), treehouse (34), witch's cellar (18, 32),
armoury (37), sunken ship (32), garage (37), coral reef (23, 32), shield bubble under fire (9), sword duel (3, 6), rifle reload (3, 7), mech walks, fires and shuts down (25).

Not usable (8): centaur (6, 15), mermaid (6), owl (32), elephant with a howdah (15, 32), kimono (29, 32), rice terraces (33), tornado (32), horse and rider over a fence (1, 6).

