# 90. A cathedral with stained glass that throws colours on the floor
a = Asset("SM_Nave")
w = world.window(height=9, width=4.5, lights=4)
for i in range(3):
    a.add(w, at=(-6 + 6 * i, 6, 2))
a.add(solid.box((19, .8, 14), at=(0, 6.2, 7)).cut(solid.box((4.4, 3, 8.6), at=(-6, 6, 6.3)), solid.box((4.4, 3, 8.6), at=(0, 6, 6.3)), solid.box((4.4, 3, 8.6), at=(6, 6, 6.3))), "Stone")
for i in range(4):
    a.add(world.pier("pier", height=13, width=1.6), at=(-9 + 6 * i, 4.8, 0))
a.add(solid.box((19, 16, .3), at=(0, -2, -.15)), "Floor")
a.done(collide="mesh")
tex.cover("Stone", "masonry"); tex.cover("Carved", "carved"); tex.cover("Floor", "paving stone")
material("Glass", like="glass", color="#c02040")
render("r", of="SM_Nave", lights=[{"sun": [0.25, 1, .8], "angle": .5, "power": 9}], env={"top": "#5a6a8a", "horizon": "#8a94a0", "ground": "#2a2826"}, haze=.15, size=[1100, 850], camera={"from": [-3, -9, 2.2], "to": [1, 6, 5.2], "lens": 22}, exposure=1)
