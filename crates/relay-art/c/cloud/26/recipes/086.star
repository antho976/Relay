# 86. A graveyard at night: tilted stones, a crypt, dead trees, fog
r = Rng("g")
st = []
for i in range(4):
    a = Asset("SM_Grave%d" % (i + 1))
    w, h = r.uniform(.5, .7), r.uniform(.8, 1.2)
    out = [(-w / 2, 0), (w / 2, 0), (w / 2, h * .75)] + [(w / 2 * cos(t * pi / 10), h * .75 + h * .25 * sin(t * pi / 10)) for t in range(1, 10)] + [(-w / 2, h * .75)]
    s = solid.sheet(out, [], .13, rot=(90, 0, 0), at=(0, .065, -.15)).cut(solid.text("R I P", size=.13, t=.03, mid=True, rot=(90, 0, 0), at=(0, -.055, h * .62))).weather("stone", age=.7, seed=i + 1)
    a.add(s, "Stone"); a.texture({"Stone": tex.like("limestone", moss=.6, age=.8)}, size=1024).done(tris=6000)
    st.append(a)
crypt = Asset("SM_Crypt")
crypt.add(world.wall("ashlar", length=3.4, height=2.8, door=True, gable=1.1)); crypt.add(world.wall("ashlar", length=4, height=2.8), at=(3.4, 0, 0), rot=(0, 0, 90)); crypt.add(world.wall("ashlar", length=4, height=2.8), at=(0, 4, 0), rot=(0, 0, -90))
crypt.add(world.roof("slate", length=4.4, span=3.6, height=1.2), at=(1.7, -.2, 2.8), rot=(0, 0, 90)); crypt.done(collide="mesh")
tex.cover("Stone2", "mossy masonry")
tr = Asset("SM_DeadTree"); tr.add(world.tree("dead", height=7)); tr.done(collide="none")
tex.cover("Bark", "dark bark"); tex.cover("Slate", "old tiles")
L = Asset("SM_Ground"); L.add(world.terrain(80, 2, "hills", seed=2), "Land"); L.done(); tex.cover("Land", "forest")
p = world.place(L, eye=(0, -15), look=(0, 8), up=1.7, lens=30)
for i in range(22):
    p.put(st[i % 4], at=(-9 + 3 * (i % 7) + r.uniform(-.5, .5), -7 + 3.2 * (i // 7)), rot=(r.uniform(-9, 9), r.uniform(-9, 9), r.uniform(-12, 12)))
p.put(crypt, at=(1, 8)); p.put(tr, at=(-7, 5)); p.put(tr, at=(9, 3), yaw=80)
p.sky("night", sun=(30, 35), stars=.6)
render("r", size=(1100, 650), fog=.6)
