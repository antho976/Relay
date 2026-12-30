# 67: what still fails, each with the recipe that shows it

Found by `pairs/pairs.py run`, asked once more of the program as it is now. A refusal that says why is not listed. `feet=False` and the like that a recipe asked for are no fault.

## 9
SK_X Crouch_Idle: torn: one sees into Trousers, its wrong side out or a hole in it, 5.5 cm2, near calf_l at (0.20, -0.32, 0.44), at 4.47 s, and most of the time, seen from its front left ["Trousers","calf_l"].; SK_X Crouch_Walk: torn: one sees into Trousers, its wrong side out or a hole i
```python
f = Figure("SK_X")
f.skeleton("biped", height=1.8, fingers=False)
for a, b, r, r2 in [("pelvis", "spine_02", .13, .125), ("spine_02", "spine_04", .125, .14), ("spine_04", "spine_05", .14, .14), ("neck_01", "head", .06, .055)]:
    f.cap(a, b, r, r2, melt=.05)
f.egg("head+0,-.01,.1", (.08, .1, .12), melt=.03)
for a, b, r, r2 in [("clavicle_l", "upperarm_l", .06, .06), ("upperarm_l", "lowerarm_l", .05, .04), ("lowerarm_l", "hand_l", .042, .03), ("thigh_l", "calf_l", .085, .055), ("calf_l", "foot_l", .055, .036), ("foot_l+0,.02,-.05", "ball_l+0,-.05,.01", .035, .028)]:
    f.cap(a, b, r, r2, both=True, melt=.03)
f.egg("hand_l+.04,0,-.04", (.025, .045, .06), rot=(0, -45, 0), both=True)
f.grow(tris=9000)
c7 = cloth.wear("trousers", on=f, tris=3000, fabric="denim", wet=0.81)
f.add(c7, "Trousers")
f.flag("Silk", at=(0, 0.3, 2.6), size=(0.9, 0.6), on="pelvis", clip="Wave")
f.texture({"Skin": tex.like("leather"), "Silk": tex.like("silk"), "Trousers": tex.like("denim", color="#d9d4ca")}, size=1024)
f.done()
f.moves(only=["crouch", "dead"], crouch=0.45)
render("sheet", set="doll", of=["SK_X"], size=64)
```

## 22
SK_X Act: torn: one sees into Skin, its wrong side out or a hole in it, 1.6 cm2, near foreleg_upper_r at (-0.11, -0.14, 0.24), at 0.40 s, seen from its back right ["Skin","foreleg_upper_r"].
```python
f = Figure("SK_X")
f.beast("dog", tris=36000, claws=1.39)
f.texture(tex.body(f), size=1024)
f.done()
f.clip("Act").fall("side")
f.clip("Idle", loop=True).idle(2)
g = Figure("SK_Other")
g.beast("wolf", tris=12000)
g.texture(tex.body(g), size=512)
g.done()
g.clip("Walk", loop=True).walk(1.4)
```

## 23
SK_X Block: jump: lowerarm_r jumps 148 degrees in one frame at 0.58 s.
```python
look("toon", palette="noir", fps=12)
f = Figure("SK_X")
f.human(without="body", tris=4000)
held = forge.halberd("glaive")
forge.hold(f, held)
f.texture(tex.body(f) | forge.paint(held), size=512)
f.done()
f.moves()
```

## 24
SK_X Fall: torn: one sees into Skin, its wrong side out or a hole in it, 13 cm2, near spine_04 at (0.11, 0.78, 0.59), at 0.83 s, seen from its back right ["Skin","spine_04"].
```python
f = Figure("SK_X")
f.human(tris=14000, without=["arms"], masc=0.25, muscle=0.39)
f.face("pucker")
f.twist(count=2, fingers=True)
f.shoes("combat", "Boot", toe="square", straps=3)
f.texture(tex.body(f) | {"Boot": tex.like("leather", color="#3b2618")}, size=512)
f.done()
f.clip("Fall").idle(1.5).ragdoll(start=0.4, push=(0.52, 1.69, 0.3), at="spine_03", strong=0.58)
```

## 44
SK_X: torn: one sees into Leather though none of it is open there: its skin goes through itself, 24 cm2, near spine_02 at (-0.09, 0.08, 0.47), standing, seen from its right ["Leather","spine_02"].; SK_X Fall: torn: one sees into Leather, its wrong side out or a hole in it, 24
```python
f = Figure("SK_X")
f.beast("dog", tris=36000, bulk=0.48, age=0.59, ears=1.2, tail=0.58, claws=1.29, seed=7)
f.saddle("riding")
f.texture(tex.body(f) | {"Leather": tex.like("leather"), "Blanket": tex.like("wool")}, size=1024)
f.done()
f.clip("Fall").idle(1.5).ragdoll(start=0.4, push=(0.84, -0.17, 0.3), fade=0.83)
far.turning(f, sides=8, size=1024)
```

## 57
SK_X Shimmy_L: jump: calf_l jumps 14 degrees in one frame at 0.57 s.; SK_X Mantle: touch: elbow_r is 3.6 cm into ledge at 1.13 s.
```python
f = Figure("SK_X")
f.human("goblin", tris=4000, masc=0.72, weight=0.54, head=0.95, hands=0.9, seed=84)
f.groom("moustache", "brown")
f.texture(tex.body(f, hair="#3a2a20"), size=1024)
f.done()
f.clip("Act").go("sit")
f.moves(only=["climb"])
```

## 86
SK_X Act: torn: Skin is drawn out to 8 times its length, 5 cm2, near thigh_l at (0.07, 0.39, 0.53), at 1.77 s, seen from its left ["Skin","thigh_l"].
```python
f = Figure("SK_X")
f.skeleton("biped", height=1.8, fingers=False)
for a, b, r, r2 in [("pelvis", "spine_02", .13, .125), ("spine_02", "spine_04", .125, .14), ("spine_04", "spine_05", .14, .14), ("neck_01", "head", .06, .055)]:
    f.cap(a, b, r, r2, melt=.05)
f.egg("head+0,-.01,.1", (.08, .1, .12), melt=.03)
for a, b, r, r2 in [("clavicle_l", "upperarm_l", .06, .06), ("upperarm_l", "lowerarm_l", .05, .04), ("lowerarm_l", "hand_l", .042, .03), ("thigh_l", "calf_l", .085, .055), ("calf_l", "foot_l", .055, .036), ("foot_l+0,.02,-.05", "ball_l+0,-.05,.01", .035, .028)]:
    f.cap(a, b, r, r2, both=True, melt=.03)
f.egg("hand_l+.04,0,-.04", (.025, .045, .06), rot=(0, -45, 0), both=True)
f.grow(tris=9000)
f.texture({"Skin": tex.like("leather")}, size=1024)
f.done()
f.locomotion(ways=4)
f.clip("Act").go("crawl")
```

## 90
SK_X: torn: through an opening of Skin one sees the back of a wall, 4.8 cm2, near neck_01 at (-0.26, -0.39, 0.92), standing, seen from its left ["Skin","neck_01"].
```python
look("clay")
f = Figure("SK_X")
f.beast("ape", tris=36000, bulk=0.57, age=0.83, neck=1.16)
f.eye("spine_03:.9@70", size=0.062, open=0.37, both=True)
f.texture(tex.body(f), size=512)
f.done()
```

## 102
SK_X Walk: torn: M_Ink lies folded in blades, 1.7 cm2, near forefoot_l at (0.04, -0.00, 0.25), at 0.00 s, seen from its back left ["M_Ink","forefoot_l"].; SK_X Rest: ground: forefoot_r is 1.1 cm under the floor at 0.5 s.
```python
look("toon", detail=2.9)
f = Figure("SK_X")
f.base("in/wolf.glb")
f.done()
f.clip("Walk", loop=True).walk(5.4)
f.clip("Rest", loop=True).idle(4)
```

## 111
SK_Folk_01: torn: through an opening of shirt one sees the back of a wall, 3.5 cm2, near lowerarm_r at (-0.40, -0.04, 0.77), standing, seen from its right ["shirt","lowerarm_r"].; SK_Folk_02: torn: through an opening of blouse one se
```python
f = Figure("SK_X")
f.robot("humanoid", tris=32000, size=1024)
f.done()
f.clip("Hit").strike("overhead").strike("rising").strike("punch", hand="hand_l")
folk.crowd("Folk", 2, size=1024, tris=6000, people="african", moves=False, who={"boy": 1, "girl": 1})
```

## 128
SK_X Walk: slide: forefoot_r slides 3.9 cm while it stands, from 0.03 s.
```python
look("painted")
f = Figure("SK_X")
f.beast("turtle", tris=12000)
f.twist()
f.texture(tex.body(f), size=512)
f.done()
f.clip("Walk", loop=True).walk(2.13)
```

## 131
SK_X Walk: torn: Skin is drawn out to 11 times its length, 36 cm2, near upperarm_l at (0.11, -0.02, 1.00), at 0.37 s, and most of the time, seen from its back left ["Skin","upperarm_l"].
```python
f = Figure("SK_X")
f.human(tris=9000, muscle=0.53, weight=0.15, age=26, shoulders=0.98, seed=56, face="delicate, high cheekbones", height=1.62)
f.fat("back", much=0.47)
f.crust(["shoulders"], "scutes", spikes=0.14)
f.texture(tex.body(f, hair="#3a2a20"), size=512)
f.done()
f.clip("Walk", loop=True).walk(2.18, style="sneak", way="back")
```

## 134
SK_X Attack_2: torn: M_X lies folded in blades, 38 cm2, near lowerarm_r at (-0.40, 0.06, 1.43), at 0.13 s, seen from its right ["M_X","lowerarm_r"].; SK_X Attack_3: torn: M_X lies folded in blades, 45 cm2, near lowerarm_r at (-0.34, 0.12, 1.52), at 0.13 s, seen from its back right ["M_X
```python
look("retro", palette="noir", chunky=0.63)
f = Figure("SK_X")
f.human(without="body", tris=6000)
held = forge.crossbow("heavy")
forge.hold(f, held)
f.texture(tex.body(f) | forge.paint(held), size=1024)
f.done()
f.moves()
```

## 139
SK_X Fall: torn: one sees into Mouth, its wrong side out or a hole in it, 16 cm2, near jaw at (0.41, 0.43, 0.16), at 0.93 s, seen from its front right ["Mouth","jaw"].
```python
f = Figure("SK_X")
f.beast("deer", tris=20000, bulk=0.92, age=0.66)
f.add(solid.box((.1, .1, .05), at=(0, 0, .1)), "Brass", at="head")
f.texture(tex.body(f) | {"Brass": tex.like("brass")}, size=512)
f.done()
f.clip("Theirs").use("in/wolf.glb", clip="Walk")
f.clip("Fall").idle(1.5).ragdoll(start=0.4, push=(0.52, 2.46, 0.3), at="spine_03", strong=2.81, fade=1.28)
```

## 142
SK_X Pour: shows: Skin shows through gauntlet_r, 2.9 cm2 of it, near lowerarm_r at (-0.36, -0.28, 0.70), at 0.47 s, seen from its left ["gauntlet_r","Skin","lowerarm_r"].
```python
f = Figure("SK_X")
f.human("dwarf", tris=6000, age=31, shoulders=1.17, hips=1.01, arms=1.04, head=0.91, hands=1.2, face="big nose, hooked nose, tired")
c1 = cloth.wear("surcoat", on=f, tris=3000, fabric="taffeta", leg=0.59)
f.add(c1, "Surcoat", hide=False)
f.armor(["gauntlet", "couter"], "Plate")
f.texture(tex.body(f, eyes="#5d6b3f") | {"Surcoat": tex.like("cloth", color="#5a3a2a"), "Plate": tex.like("steel").add(tex.engrave(family="lily")), "Gold": tex.like("gold")}, size=512)
f.done()
g = f.clip("Pour")
g.scene({"table": solid.box((1, .5, .04), at=(0, -.62, .78)), "cup": solid.cyl(.034, .1, at=(-.14, -.55, .85))})
g.grip("hand_r", "cup", start=.8, end=2.4, to=[(1.5, (-.05, -.42, 1.2)), (2.2, (.05, -.55, .85))])
```

## 147
SK_X Fall: torn: M_Wolf lies folded in blades, 7.9 cm2, near neck_02 at (0.69, -0.28, 0.17), at 1.67 s, seen from its right ["M_Wolf","neck_02"].
```python
f = Figure("SK_X")
f.base("in/wolf.glb")
f.stain("frost", at=["face", "chest"])
f.done()
f.clip("Rest", loop=True).idle(2)
f.clip("Fall").idle(1.5).ragdoll(start=0.4, push=(0.26, 0.65, 0.3))
render("pic", of="SK_X", size=(160, 200), samples=4, light="studio", floor="#3b332c")
```

## 156
SK_X Idle: balance: its weight is 2 cm in front of its feet from 0 to 5 s: it would fall.
```python
f = Figure("SK_X")
f.bird("sparrow", tris=12000, neck=0.96, beak=0.85, crest=0.67)
f.add(solid.ball(.04, at=(0, 0, .1)), "Brass", at="head")
f.texture(tex.body(f) | {"Brass": tex.like("brass")}, size=512)
f.done()
f.clip("Glide").bird("glide", much=1.6)
f.clip("Idle").bird("idle")
render("sheet", set="doll", of=["SK_X"], size=64)
```

## 160
SK_X Strike: torn: FishSkin is drawn out to 9 times its length, 53 cm2, near gill_r at (-0.136, -0.399, 0.017), at 0.50 s, seen from its back right ["FishSkin","gill_r"].
```python
f = Figure("SK_X")
f.fish("koi", size=512, fins=1.1)
f.done()
f.clip("Fast").swim("fast")
f.clip("Strike").swim("strike", much=1.6)
put(f, (0, 0, 0), yaw=30)
```

## 165
SK_X Hit: torn: a fold of Hung goes through the next one, 694 cm2 of its inside seen, near hung_02_04 at (-0.20, -0.09, 1.30), at 1.00 s, and most of the time, seen from its front right ["Hung","hung_02_04"].
```python
f = Figure("SK_X")
f.human(tris=9000, age=68, shoulders=1.03, arms=1.03, feet=1.06, seed=28)
f.add(cloth.veil(0.77, on=f, fabric="gauze"), "Hung")
f.texture(tex.body(f) | {"Hung": tex.like("cloth", color="#7a1f1f", wear=0.86, dirt=0.61)}, size=1024)
f.done()
f.clip("Hit").strike("hook").strike("slash", hand="hand_l")
render("pic", of="SK_X", size=(160, 200), samples=4)
```

## 177
SK_X Set_Turn_L90: shows: Skin shows through Vest, 21 cm2 of it, near spine_01 at (0.07, -0.17, 1.13), at 0.90 s, seen from its back left ["Vest","Skin","spine_01"].; SK_X Set_Turn_R90: shows: Skin shows through Vest, 17 cm2 of it, near spine_01 at (-0.17, -0.08, 1.14), at 0.50 s, seen from its front left [
```python
f = Figure("SK_X")
f.human("orc", tris=6000, muscle=0.63, head=1.02)
c1 = cloth.wear("vest", on=f, tris=3000, fabric="jersey", pockets="chest")
f.add(c1, "Vest", hide=False)
f.texture(tex.body(f, skin="#e8c4a8") | {"Vest": tex.like("cloth", color="#7a1f1f", dirt=0.37)}, size=1024)
f.done()
f.moves(name="Set_", only=["turn", "crouch"], crouch=0.44)
put(f, (0, 0, 0), yaw=30)
```

## 192
SK_X Flap: torn: one sees into Plumage, its wrong side out or a hole in it, 1.2 cm2, near tertial_r at (-0.022, -0.007, 0.065), at 0.00 s, seen from its right ["Plumage","tertial_r"].
```python
look("toon")
f = Figure("SK_X")
f.bird("sparrow", tris=12000, beak=1.3)
f.texture(tex.body(f), size=512)
f.done()
f.clip("Flap").bird("flap", much=1.6)
far.turning(f, sides=8, size=1024)
render("pic", of="SK_X", size=(160, 200), samples=4, light="day")
```

## 203
SK_X: torn: through an opening of Flesh one sees the back of a wall, 5.3 cm2, near neck_02 at (-0.04, 0.05, 1.51), standing, seen from behind ["Flesh","neck_02"].
```python
f = Figure("SK_X")
f.human(tris=4000, without="legs")
f.maw("spine_02:.5@180", missing=0.13, rows=3)
f.add(solid.cyl(r=.02, h=.3), "Oak", at="spine_02:.5@180", bend=False)
held = forge.dagger("bowie")
forge.hold(f, held)
f.texture(tex.body(f) | {"Oak": tex.like("oak")} | forge.paint(held), size=1024)
f.done()
```

## 205
SK_X Attack_2: torn: one sees into M_X, its wrong side out or a hole in it, 16 cm2, near upperarm_r at (-0.16, -0.07, 1.31), at 0.42 s, seen from its right ["M_X","upperarm_r"].
```python
look("paper")
f = Figure("SK_X")
f.human(without="body", tris=9000)
held = forge.hammer("maul")
forge.hold(f, held)
f.texture(tex.body(f) | forge.paint(held), size=512)
f.done()
f.moves()
```

## 208
SK_X Idle: torn: Scales is drawn out to 18 times its length, 39 cm2, near body_01 at (-0.000, 0.475, 0.002), at 1.90 s, and most of the time, seen from its back left ["Scales","body_01"].; SK_X Rear: torn: Scales is drawn out to 14 times its length, 86 cm2, near body_10 at (-0.007, 0.211, 0.003), at 3.
```python
look("paper")
f = Figure("SK_X")
f.serpent("viper")
f.add(solid.box((.06, .06, .2)), "Brass", at="head", swing=True)
f.texture(tex.body(f) | {"Brass": tex.like("brass")}, size=512)
f.done()
f.clip("Idle").serpent("idle")
f.clip("Rear").serpent("rear")
f.clip("Sway").serpent("sway")
```

## 209
SK_X Threaten: ground: foot_1_l is 1.0 cm under the floor at 1.4 s.; SK_X Threaten: ground: foot_2_l is 1.1 cm under the floor at 0.3 s.; SK_X Threaten: ground: foot_1_r is 1.0 cm under the floor at 0.3 s.; SK_X Threaten: ground: foot_2_r is 1.1 cm under the floor at 0.97 s.; SK_X I
```python
look("toon", chunky=0.29)
f = Figure("SK_X")
f.insect("bee", size=512, hair=0.85, horn=0.59)
f.done()
f.clip("Threaten").insect("threaten")
f.clip("Idle").insect("idle")
render("pic", of={"of": "SK_X", "clip": "Threaten"}, size=(160, 200), samples=4)
far.turning(f, clip="Threaten", sides=8, frames=6, size=1024)
```

## 210
SK_X Talk: jump: eye_l jumps 21 degrees in one frame at 2.83 s (6 jumps in all).
```python
f = Figure("SK_X")
f.human(tris=14000, muscle=0.49, hips=0.96, arms=0.95, legs=0.97, hands=1.2, feet=1.08, neck=0.96, seed=94, height=2.01)
f.crust(["shoulders"], "plates", spikes=0.56)
f.eyes()
f.texture(tex.body(f), size=1024)
f.done()
f.locomotion(name="Go_", ways=4)
f.clip("Talk").idle(3).say("Who goes there?", start=.4).express("fear", start=.2, end=2)
```

## 214
SK_X: torn: through an opening of Mail one sees the back of a wall, 54 cm2, near pelvis at (0.04, -0.12, 0.96), standing, seen from its back right ["Mail","pelvis"].
```python
f = Figure("SK_X")
f.human(tris=6000)
f.bones("Bone", tris=36000, head=1.15)
f.wear("Mail", ["pelvis", "thigh"])
f.add(forge.flask(), at="pelvis@-70")
f.texture({"Bone": tex.like("bone", dirt=0.61), "Mail": tex.like("mail")}, size=512)
f.done()
```

## 222
SK_X Attack_2: jump: lowerarm_r jumps 94 degrees in one frame at 0.13 s (2 jumps in all).; SK_X Attack_3: jump: lowerarm_r jumps 96 degrees in one frame at 0.13 s.
```python
look("voxel", detail=0.84)
f = Figure("SK_X")
f.human(without="body", tris=4000)
held = forge.spear("winged")
forge.hold(f, held)
f.texture(tex.body(f) | forge.paint(held), size=512)
f.done()
f.moves()
```

## 223
SK_X Pour: jump: lowerarm_r jumps 23 degrees in one frame at 0.4 s.; SK_X Hit: jump: thigh_l jumps 33 degrees in one frame at 1.6 s.
```python
f = Figure("SK_X")
f.human(tris=9000, without=["head"], height=1.61)
f.skin("stitches", at="spine_03:.5@30", much=0.31)
f.texture(tex.body(f), size=1024)
f.done()
g = f.clip("Pour")
g.scene({"table": solid.box((1, .5, .04), at=(0, -.62, .78)), "cup": solid.cyl(.034, .1, at=(-.14, -.55, .85))})
g.grip("hand_r", "cup", start=.8, end=2.4, to=[(1.5, (-.05, -.42, 1.2)), (2.2, (.05, -.55, .85))])
f.clip("Hit").strike("slash").strike("uppercut").strike("jab", power=1.57)
```

## 226
SK_X Hit: poke: Skin comes through helmet by 19.3 mm at 0.67 s, one sees 76.3 cm2 of it, near neck_02 at (-0.07, -0.16, 2.64) ["helmet","Skin","neck_02"].
```python
f = Figure("SK_X")
f.human("troll", tris=6000, masc=0.65, weight=0.55, arms=0.91, legs=0.99, head=1.27)
f.hat("crown", "Gold", lean=-3)
f.helmet("bascinet", "Plate", rivets=1)
f.texture(tex.body(f, hair="#3a2a20") | {"Plate": tex.like("steel"), "Gold": tex.like("gold")}, size=1024)
f.done()
f.clip("Hit").strike("kick").strike("knee", power=0.43)
far.turning(f, sides=8, size=1024)
```
