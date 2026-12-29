# 89. A stone circle that lights up at night
L = Asset("SM_Ground"); L.add(world.terrain(120, 5, "hills", seed=8, pads=[(0, 0, 14)]), "Land"); L.done(); tex.cover("Land", "valley")
ms = []
for i in range(3):
    a = Asset("SM_Megalith%d" % (i + 1))
    s = solid.box((1.3, .75, 3.6), at=(0, 0, 1.6), bev=.12, seg=3).rough(.10, .7, seed=i + 1).weather("stone", age=.8, seed=i + 3)
    a.add(s, "Stone")
    g = tex.stamp((0, -.45, 2.0), .7, ["star", "triangle", "diamond"][i], ring=.05, deep=.4)
    a.texture({"Stone": tex.like("granite", moss=.5, age=.7).add(tex.layer(glow="#5ae0ff", height=-.006, mask=g))}, size=2048).done(tris=12000)
    ms.append(a)
p = world.place(L, eye=(-5, -17), look=(0, 0), up=1.8, lens=30)
for k in range(11):
    t = 360 / 11 * k
    p.put(ms[k % 3], at=(8 * sin(radians(t)), -8 * cos(radians(t))), yaw=t + 180)
p.sky("night", sun=(40, 30), stars=1)
render("r", size=(1100, 650), bloom=.3, effects=[{"kind": "ring", "at": [0, 0, .3], "size": 6, "color": "frost"}])
