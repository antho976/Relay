# 94. A floating island with a waterfall that falls off the edge
a = Asset("SM_Island")
top = lambda u, v: 0
isl = solid.clay(fine=.12).limb([(0, 0, -1.2, 9.5, 7.5), (0, 0, -4, 7, 5.5), (.8, .3, -8, 3.6, 3), (1.2, .2, -12, .6, .5)], strands=13, deep=.35).cut(solid.box((40, 40, 20), at=(0, 0, 10)))
a.add(isl.rough(.5, 2.2), "Rock")
a.add(solid.cyl(8.8, .5, r2=8.2, at=(0, 0, .1), seg=64).move(scale=(1, .8, 1)).rough(.25, 2.5), "Turf")
a.done(tris=60000, collide="convex")
tex.cover("Rock", "mossy cliff"); tex.cover("Turf", "valley")
t = Asset("SM_Tree"); t.add(world.tree("oak", height=6, tris=40000)); t.done(collide="none")
f = Asset("SM_Fall"); f.add(world.falls(height=16, width=2.2)); f.done(collide="none")
render("r", of=["SM_Island", {"of": "SM_Tree", "at": (3, 1, .3)}, {"of": "SM_Tree", "at": (-4, 2.2, .3), "yaw": 60}, {"of": "SM_Fall", "at": (-1, -6.6, -15.8)}], sky="cumulus", size=[900, 1000], camera={"turn": -25, "tilt": 12})
