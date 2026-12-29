# 82. A spiral staircase in a tower
a = Asset("SM_Spiral")
a.add(world.stairs("spiral", height=6, width=1.1))
a.done(collide="mesh")
t = Asset("SM_TowerShell")
t.add(solid.cyl(1.75, 6.4, at=(0, 0, 3.2), seg=64).cut(solid.cyl(1.3, 7, at=(0, 0, 3.2), seg=64), solid.box((4, 2, 7), at=(0, -1.2, 3.2))), "Stone")
t.done(collide="mesh")
tex.cover("Stone", "masonry")
render("r", of=["SM_Spiral", "SM_TowerShell"], light="soft", background="#2a2c32", floor="#5a5a52", size=[700, 1100], camera={"turn": -10, "tilt": 12})
