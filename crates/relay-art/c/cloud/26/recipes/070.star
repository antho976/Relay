# 70. A gallows and a pillory in the town square
g = Asset("SM_Gallows")
def beam(a, b, w):
    p = solid.sweep("square", [a, b], size=w).bevel(.006)
    g.add(p, "Oak")
beam((-1.1, 0, 0), (-1.1, 0, 3.6), .18); beam((-1.25, 0, 3.5), (1.1, 0, 3.5), .16); beam((-1.05, 0, 2.7), (-.35, 0, 3.45), .11)
g.add(solid.box((.24, 2, .05), bev=.004).weather("wood", grain="y").array(10, step=(.255, 0, 0)), "Oak", at=(-1.15, 0, 1.0))
for x in [-1.15, 1.15]:
    for y in [-.9, .9]:
        g.add(solid.box((.12, .12, .98), at=(x, y, .49), bev=.005), "Oak")
g.add(solid.rope([(.5, 0, 3.45), (.5, 0, 2.45)], .014), "Rope")
g.add(solid.rope(path.even(path.spline([(.5, 0, 2.45), (.36, 0, 2.25), (.38, 0, 2.02), (.5, 0, 1.94), (.62, 0, 2.02), (.64, 0, 2.25)], closed=True), 40), .014), "Rope")
g.add(solid.rope(path.helix(.028, .16, 6), .012).move(at=(.5, 0, 2.42)), "Rope")
g.add(world.stairs("wood", height=1.0, width=.8), at=(1.75, 0, 0), rot=(0, 0, 90))
g.texture({"Oak": tex.like("wood", kind="weathered"), "Wood": tex.like("wood", kind="weathered"), "Rope": tex.like("rope")}, size=2048).done()
p = Asset("SM_Pillory")
bd = solid.box((1.1, .06, .5), at=(0, 0, 1.35), bev=.006).cut(solid.cyl(.075, 1, rot=(90, 0, 0), at=(0, 0, 1.35), seg=32), solid.cyl(.04, 1, rot=(90, 0, 0), at=(-.32, 0, 1.35), seg=32), solid.cyl(.04, 1, rot=(90, 0, 0), at=(.32, 0, 1.35), seg=32), solid.box((2, 1, .004), at=(0, 0, 1.35)))
p.add(bd, "Oak"); p.add(solid.box((.14, .14, 1.6), at=(-.48, .1, .8), bev=.006).mirror("x"), "Oak")
p.texture({"Oak": tex.like("wood", kind="weathered")}, size=2048).done()
render("r", of=["SM_Gallows", {"of": "SM_Pillory", "at": (3.4, -.6, 0)}], light="day", background="#55606a", floor="#6a675a", size=[1100, 900], camera={"turn": -25, "tilt": 6})
