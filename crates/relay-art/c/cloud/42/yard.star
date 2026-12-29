look("lowpoly")
tex.cover("Turf", tex.like("turf"), over=[tex.over("mud", up=(.9, 1), share=.25, patch=3, metres=2)], size=1024)
ground = Asset("SM_Ground")
ground.add(world.terrain(26, .5, "hills", erode=.2, pads=[(0, 1, 7)], tris=8000), "Turf")
ground.done(collide="mesh")
house = Asset("SM_House")
house.add(world.wall("brick", length=4, height=2.6, door=True, window=(3.1, .8, .9, 1.0), gable=0), at=(-2, 1.5, 0))
house.add(world.wall("brick", length=3, height=2.6), at=(-2, 4.5, 0), rot=(0, 0, -90))
house.add(world.wall("brick", length=3, height=2.6), at=(2, 1.5, 0), rot=(0, 0, 90))
house.add(world.roof("clay", length=4.4, span=3.6, height=1.5), at=(-2.2, 3, 2.6))
house.done(collide="mesh")
oak = Asset("SM_Oak")
oak.add(world.tree("oak", height=5, seed=3))
oak.done(collide="convex")
barrel = Asset("SM_Barrel")
barrel.add(world.prop("barrel"))
barrel.texture({"Wood": tex.like("oak", wear=.4), "Iron": tex.like("iron", rust=.4)}, size=1024).done()
crate = Asset("SM_Crate")
crate.add(world.prop("crate"))
crate.texture({"Wood": tex.like("wood", kind="pine", wear=.4), "Iron": tex.like("iron", rust=.4)}, size=1024).done()
f = Figure("SK_Mara")
f.human(height=1.70, masc=.2, muscle=.55, age=30)
f.hair("bob", seed=2)
f.twist()
f.shoes("ankle", "Boot")
f.add(cloth.wear("trousers", on=f, fabric="canvas"), "Canvas")
f.add(cloth.wear("shirt", on=f, fabric="linen", sleeve=.6), "Linen")
f.texture(tex.body(f, skin="#c98f6d", hair="#5a2f1c") | {"Boot": tex.like("leather", color="#3b2618", wear=.4), "Canvas": tex.like("cloth", color="#3f5a7a"), "Linen": tex.like("cloth", color="#c8553d")}, size=2048)
f.done()
f.clip("Idle", loop=True).idle(4, stance="relaxed")
d = Figure("SK_Dog")
d.beast("dog", height=.62)
d.texture(tex.body(d, coat="fawn"), size=2048)
d.done()
d.clip("Walk", loop=True).walk(1.2)
rock = Asset("SM_Rock")
rock.add(world.rock(1.1, "boulder", seed=7), "Rock")
rock.texture({"Rock": tex.like("limestone", moss=.3)}, size=1024)
rock.done()
bush = Asset("SM_Bush")
bush.add(world.tree("bush", height=1.2, seed=1))
bush.done(collide="none")
fence = Asset("SM_Fence")
for x in range(4):
    fence.add(solid.box((.12, .12, 1.1)), "Wood", at=(x * 1.1, 0, .55))
for z in (.45, .85):
    fence.add(solid.box((3.6, .05, .13)), "Wood", at=(1.65, -.08, z))
fence.texture({"Wood": tex.like("wood", kind="weathered")}, size=1024)
fence.done()
put(ground, (0, 0, 0))
put(house, (0, 0, 0))
put(oak, (4.2, 2.2, 0))
put(barrel, (-2.6, .9, 0))
put(crate, (1.5, .9, 0), yaw=15)
put(rock, (-4.0, -.6, -.1))
put(rock, (3.0, .9, -.15), yaw=120, scale=.55)
put(bush, (-3.4, 1.6, 0))
put(bush, (2.75, 1.7, 0), yaw=70, scale=.8)
put(fence, (-6.3, 1.7, 0))
ALL = [
    {"of": "SM_Ground", "at": (0, 0, -.3)},
    {"of": "SM_House", "at": (0, 0, 0)},
    {"of": "SM_Oak", "at": (4.2, 2.2, 0)},
    {"of": "SM_Barrel", "at": (-2.6, .9, 0)},
    {"of": "SM_Crate", "at": (1.5, .9, 0), "yaw": 15},
    {"of": "SM_Rock", "at": (-4.0, -.6, -.1)},
    {"of": "SM_Rock", "at": (3.0, .9, -.15), "yaw": 120, "scale": .55},
    {"of": "SM_Bush", "at": (-3.4, 1.6, 0)},
    {"of": "SM_Bush", "at": (2.75, 1.7, 0), "yaw": 70, "scale": .8},
    {"of": "SM_Fence", "at": (-6.3, 1.7, 0)},
    {"of": "SK_Mara", "at": (.35, -.9, 0), "yaw": -12, "clip": "Idle"},
    {"of": "SK_Dog", "at": (-1.0, -1.1, 0), "yaw": 35, "clip": "Walk", "time": .3},
]
render("front", of=ALL, light="day", background="#a9cde4", camera={"from": (1.9, -7.4, 1.7), "to": (.15, .6, 1.45), "lens": 34}, size=[1200, 760])
render("side", of=ALL, light="day", background="#a9cde4", camera={"from": (-7.5, -5.2, 2.6), "to": (0, 1, 1.0), "lens": 35}, size=[1200, 760])
render("near", of=ALL, light="day", background="#a9cde4", camera={"from": (.9, -3.6, 1.35), "to": (-.25, -.6, .95), "lens": 40}, size=[1200, 760])
render("back", of=ALL, light="day", background="#a9cde4", camera={"from": (6.5, 11, 4.0), "to": (0, 1.5, 1.2), "lens": 35}, size=[1200, 760])
render("wall", of=ALL, light="day", background="#a9cde4", camera={"from": (2.3, -2.2, 1.7), "to": (1.4, 1.4, 1.4), "lens": 30}, size=[1200, 760])
render("arm", of=ALL, light="day", background="#a9cde4", camera={"from": (2.3, -1.9, 1.75), "to": (.45, -.85, 1.3), "lens": 60}, size=[800, 800])
