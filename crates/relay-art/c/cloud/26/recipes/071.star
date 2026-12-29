# 71. Banners and flags of four factions that wave in the wind
fac = [("Lion", "#8c1f22", "#e2c34a", "lion"), ("Star", "#1f2d5c", "#dfe3ea", "eagle"), ("Cross", "#ece6da", "#a01a1a", "lily"), ("Gear", "#1f3a26", "#c9a24a", "stag")]
for i, (n, c1, c2, sh) in enumerate(fac):
    f = Figure("SK_Banner_" + n)
    f.bone("root"); f.bone("bar", "root", at=(0, 0, 2.6))
    f.add(solid.cyl(.022, 2.8, at=(0, .03, 1.4), seg=20), "Pole", bone="root")
    f.add(solid.cyl(.014, .9, rot=(0, 90, 0), at=(0, 0, 2.6), seg=16), "Pole", bone="bar")
    cl = cloth.sheet([(-.4, 0), (.4, 0), (.4, -1.3), (0, -1.65), (-.4, -1.3)], [], lay=lambda x, y: (x, -.02, 2.58 + y), pin="top", fabric="wool", wind=(0, -2, 0))
    f.add(cl, "Flag", bone="bar", swing=True)
    f.texture({"Pole": tex.like("oak"), "Flag": tex.like("wool", color=c1).add(tex.layer(color=c2, mask=tex.stamp((0, -.05, 1.95), .5, sh, deep=1)))}, size=1024)
    f.done()
    f.clip("Wave", 4, loop=True)
render("r", of=[{"of": "SK_Banner_" + x[0], "clip": "Wave", "time": 1, "at": (1.1 * i, 0, 0)} for i, x in enumerate(fac)], light="day", background="#55606a", floor="#6a675a", size=[1200, 800])
