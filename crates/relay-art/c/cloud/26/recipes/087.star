# 87. An elven city in the trees with bridges
land = Asset("SM_Land"); land.add(world.terrain(200, 8, "hills", seed=6), "Land"); land.done(); tex.cover("Land", "forest"); tex.cover("Bark", "mossy bark")
g = Asset("SM_Giant"); g.add(world.tree("giant", height=60, tris=200000, clear=.5)); g.done(collide="none")
def deck():
    a = Asset("SM_Deck")
    a.add(solid.cyl(6, .3, at=(0, 0, 0), seg=48).cut(solid.cyl(2.2, 1, seg=48)), "Planks")
    a.add(solid.lathe([(1.9, .15), (2.6, 3.2), (4.4, 3.6), (4.6, 3.4), (1.7, 7.5), (1.6, 7.4)], seg=48), "Roof")
    a.add(solid.cyl(.12, 3.3, at=(4.0, 0, 1.75), seg=16).around(10), "Planks")
    a.texture({"Planks": tex.like("wood", kind="ash"), "Roof": tex.like("copper", rust=.7)}, size=2048).done(collide="mesh")
    return a
d = deck()
b = Asset("SM_Bridge")
pth = path.hang((0, 0, 0), (20, 0, 0), slack=.03)
b.add(solid.box((.24, 1.4, .05), bev=.005).along(pth, every=.27), "Planks")
for y in [-.7, .7]:
    b.add(solid.rope([(p[0], y, p[2] + 1) for p in pth], .03), "Rope")
b.texture({"Planks": tex.like("wood", kind="ash"), "Rope": tex.like("rope")}, size=2048).done(collide="mesh")
p = world.place(land, eye=(-30, -45), look=(4, 0), up=16, lens=28)
for (x, y) in [(-12, 0), (12, 0), (4, 24)]:
    p.put(g, at=(x, y)); p.put(d, at=(x, y), z=16)
p.put(b, at=(-6, 0), z=16)
p.sky("dawn", sun=(60, 14), air="misty")
material("Leaves", like="foliage", color="#5a7a2a")
render("r", size=(1000, 750))
