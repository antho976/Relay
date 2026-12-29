# 88. A dwarven hall underground: giant statues, lava
s = Asset("SM_Statue")
b = solid.form("human", pose="stand", height=9, masc=1, muscle=.9, weight=1, legs=.7)
s.add(solid.box((4.6, 3.4, 1.4), at=(0, 0, .7), bev=.1), "Stone")
s.add(b.move(at=(0, 0, 1.4)), "Statue")
s.add(solid.cyl(.16, 7, at=(0, -1.7, 4.6), seg=24).add(solid.box((2.6, .25, 1.6), at=(0, -1.7, 7.6), bev=.08)), "Statue")
s.done(tris=90000, collide="convex")
h = Asset("SM_Hall")
for x in [-9, 9]:
    for i in range(5):
        h.add(world.column("square", height=14, width=2.2), at=(x, -8 + 8 * i, 0))
h.add(solid.box((8, 46, .6), at=(0, 8, -.3)), "Floor")
h.add(solid.box((24, 46, 1), at=(0, 8, 14.6)), "Stone"); h.add(solid.box((26, 1, 16), at=(0, 31, 7)), "Stone")
h.add(solid.box((1, 46, 16), at=(-12.5, 8, 7)), "Stone"); h.add(solid.box((1, 46, 16), at=(12.5, 8, 7)), "Stone")
h.done(collide="none")
l = Asset("SM_Lava")
l.add(solid.surface(lambda u, v: (4 + 8 * u, -15 + 46 * v, -1.2), nu=8, nv=40).mirror("x"), "Lava")
l.texture({"Lava": tex.like("lava", scale=4)}, size=2048).done(collide="none")
for m, k in [("Stone", "dark masonry"), ("Statue", "dark carved"), ("Floor", "paving stone")]:
    tex.cover(m, k)
render("r", of=["SM_Hall", "SM_Lava"] + [{"of": "SM_Statue", "at": (x, y, 0), "yaw": -90 if x < 0 else 90} for x in [-6.6, 6.6] for y in [0, 16]], lights=[{"area": [-8, 8, -.9], "to": [-8, 8, 10], "size": [6, 40], "power": 9000, "color": "#ff6a1e"}, {"area": [8, 8, -.9], "to": [8, 8, 10], "size": [6, 40], "power": 9000, "color": "#ff6a1e"}], background="#0c0a0a", haze=.3, size=[1000, 800], camera={"from": [0, -13, 3], "to": [0, 20, 5.5], "lens": 24})
