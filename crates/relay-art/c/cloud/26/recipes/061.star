# 61. A quest board with notes pinned on it
a = Asset("SM_QuestBoard")
a.add(forge.boards((1.6, 1.0)), at=(0, 0, .9))
for x in [-.85, .85]:
    a.add(solid.box((.11, .11, 2.1), at=(x, .02, 1.05), bev=.006).weather("wood", grain="z"), "Post")
a.add(world.roof("shingle", length=2.1, span=.6, height=.28), at=(-1.05, .02, 2.05))
r = Rng("notes")
for i in range(11):
    w, h = r.uniform(.12, .2), r.uniform(.16, .26)
    x, z = r.uniform(-.62, .62), r.uniform(1.12, 1.72)
    n = solid.surface(lambda u, v: ((u - .5) * w, -.012 * (1 - v) * sin(3 * u + i) - .002, (v - .5) * h), nu=12, nv=12).thicken(.0006)
    a.add(n, "Note", at=(x, -.022 - .0015 * i, z), rot=(0, r.uniform(-9, 9), 0))
    a.add(solid.ball((.006, .005, .006)), "Iron", at=(x, -.024 - .0015 * i, z + h * .42))
    a.add(solid.text(r.choice(["WANTED", "QUEST", "HELP", "REWARD"]), size=.022, t=.0005, mid=True), "Ink", at=(x, -.029 - .0015 * i, z + h * .22), rot=(90, 0, 0))
ink = tex.layer(color="#2a1a10", mask=tex.axis("z").wave(.016).step(.7, .8) * tex.noise("scratches", size=.02).step(.3, .5) * .8)
a.texture({"Wood": tex.like("wood", kind="weathered"), "Post": tex.like("oak", wear=.4), "Beams": tex.like("oak"), "Iron": tex.like("iron"), "Note": tex.like("paper", color="#d8c498", age=.8).add(ink), "Shingle": tex.like("wood", kind="weathered"), "Slate": tex.like("slate")}, size=4096).done()
render("r", of="SM_QuestBoard", light="day", background="#55606a", floor="#4a4a3a", size=[1000, 1000], camera={"turn": -18, "tilt": 6})
