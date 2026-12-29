# 80. A market with stalls: fish, bread, cloth, weapons
def stall(n, col, goods):
    a = Asset("SM_Stall_" + n)
    for x in [-1, 1]:
        a.add(solid.box((.08, .08, 2.3), at=(x, -.55, 1.15), bev=.005), "Oak"); a.add(solid.box((.08, .08, 2.6), at=(x, .55, 1.3), bev=.005), "Oak")
    a.add(solid.box((2.2, 1.1, .05), at=(0, 0, .85), bev=.006).weather("wood", grain="x"), "Oak")
    fr = solid.box((2.1, .05, .05), at=(0, -.55, 2.28)).add(solid.box((2.1, .05, .05), at=(0, .55, 2.58)))
    a.add(fr, "Oak")
    a.add(cloth.rect(2.5, 1.7, fabric="canvas", lay=lambda u, v: (u - 1.25, v * 1.0 - .85, 2.22 + v * .27), on=[fr], floor=0), "Awning")
    for (s, m) in goods:
        a.add(s, m)
    stripes = tex.like("canvas", color=col).add(tex.layer(color="#e2dac6", mask=tex.axis("x").wave(.42).step(.48, .52)))
    a.texture({"Oak": tex.like("oak", age=.5), "Awning": stripes, "Fish": tex.like("leather", color="#8a9aa0", rough=.2), "Bread": tex.like("bread"), "Roll1": tex.like("wool", color="#8a1f2a"), "Roll2": tex.like("silk", color="#1f4a8a"), "Steel": tex.like("steel")}, size=1024)
    a.done(tris=40000)
# Goods that lie there many times are one asset each, put many times
g = Asset("SM_Fish"); g.add(solid.form("fish", height=.34).fewer(tris=1500).move(rot=(0, 90, 0)), "Fish"); g.texture({"Fish": tex.like("leather", color="#8a9aa0", rough=.2)}, size=512).done()
g = Asset("SM_Loaf"); g.add(solid.ball((.13, .07, .06), seg=32).push(tex.noise("fbm", size=.05) * .008), "Bread"); g.texture({"Bread": tex.like("bread")}, size=512).done()
F = [{"of": "SM_Fish", "at": (-.8 + .2 * i, -.2 + .3 * j, .91), "yaw": 20} for i in range(9) for j in range(2)]
B = [{"of": "SM_Loaf", "at": (2.7 - .8 + .3 * i, -.3 + .22 * j, .93)} for i in range(6) for j in range(3)]
C = [(solid.cyl(.07, .9, rot=(90, 0, 0), at=(-.8 + .2 * i, 0, .95), seg=32), "Roll%d" % (1 + i % 2)) for i in range(9)]
stall("Fish", "#1f4a6a", []); stall("Bread", "#8a4a1a", []); stall("Cloth", "#6a1f3a", C)
g = Asset("SM_StallSword"); sw = forge.sword("arming"); g.add(sw); g.texture(forge.paint(sw), size=512).done()
W = [{"of": "SM_StallSword", "at": (8.1 - .7 + .3 * i, .3, .89), "rot": (90, 0, 0)} for i in range(5)]
stall("Weapons", "#2a2a2a", [])
render("r", of=[{"of": "SM_Stall_" + n, "at": (2.7 * i, 0, 0)} for i, n in enumerate(["Fish", "Bread", "Cloth", "Weapons"])] + F + B + W, light="day", background="#7a8a9a", floor="#6a675a", size=[1300, 600], camera={"turn": -18, "tilt": 14, "fill": 1})
