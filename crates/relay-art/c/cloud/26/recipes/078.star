# 78. A medieval village: ten houses, all different
land = Asset("SM_Land")
vale = world.terrain(260, 14, "hills", seed=5, pads=[(0, 0, 55)], paths=[{"at": [(-100, -10), (0, 0), (100, 12)], "width": 5}])
land.add(vale, "Land"); land.done()
tex.cover("Land", "valley")
p = world.place(land, eye=(-38, -42), look=(0, 6), up=9, lens=30)
K = ["timber", "stone", "plaster", "timber", "timber", "brick", "stone", "timber", "plaster", "timber"]
R = ["shingle", "slate", "clay", "shingle", "shingle", "clay", "slate", "shingle", "shingle", "slate"]
hs = []
for i in range(10):
    a = Asset("SM_House%d" % (i + 1))
    a.add(world.house(K[i], width=5 + .5 * (i % 4), depth=6.5 + .6 * (i % 3), storeys=1 + (i % 2), roof=R[i], front="eaves" if i % 3 == 0 else "gable", seed=i + 1, lit=.3))
    a.done(collide="hull", tris=60000)
    hs.append(a)
pos = [(-26, 10, 5), (-15, 14, -8), (-4, 12, 4), (9, 15, 0), (22, 14, -12), (-22, -12, 175), (-8, -14, 188), (6, -12, 178), (20, -13, 170), (32, 2, 95)]
for a, (x, y, w) in zip(hs, pos):
    p.put(a, at=(x, y), yaw=w)
oak = Asset("SM_Oak"); oak.add(world.tree("oak", height=9, tris=30000)); oak.done(collide="none")
p.strew({oak: 1}, n=40, off={hs[0]: 8, hs[3]: 8, hs[7]: 8, "path": 4}, keep=7, seed=3)
p.sky("fair", sun=(120, 28))
render("r", size=(1100, 650))
