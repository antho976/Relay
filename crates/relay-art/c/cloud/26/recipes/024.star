# 24. A mimic: a chest that opens, with teeth and a tongue
body = forge.chest((.84, .5, .34), only="body")
lid = forge.chest((.84, .5, .34), only="lid")
f = Figure("SK_Mimic")
f.bone("root")
f.bone("lid", "root", at=(0, .25, .368))
t = [f.bone("tongue_%d" % i, "root" if i == 1 else "tongue_%d" % (i - 1), at=(0, .1 - .12 * (i - 1), .33)) for i in range(1, 6)]
f.add(body, bone="root")
f.add(lid, bone="lid")
r = Rng("teeth")
def tooth(l):
    return solid.sweep("round", [(0, 0, 0), (0, -.008, l * .5), (0, 0, l)], size=.032, scale=lambda t: 1.02 - t)
for i in range(13):
    x = -.37 + i * .0617
    l = r.uniform(.07, .12)
    f.add(tooth(l), "Tooth", at=(x, -.225, .355), rot=(r.uniform(-8, 8), r.uniform(-8, 8), 0), bone="root")
    f.add(tooth(l * .9), "Tooth", at=(x + .03 if i < 12 else x, -.215, .375), rot=(180 + r.uniform(-8, 8), r.uniform(-8, 8), 0), bone="lid")
f.cap("tongue_1+0,.05,0", "tongue_3", .07, .065, melt=.03, mat="Tongue", bone="tongue_1")
f.cap("tongue_3", "tongue_5", .065, .05, melt=.03, mat="Tongue", bone="tongue_3")
f.cap("tongue_5", "tongue_5+0,-.10,0", .05, .02, melt=.03, mat="Tongue", bone="tongue_5")
f.add(solid.ball(.05, seg=40), "Eye", at=(.16, .02, .47), bone="lid")
f.add(solid.ball(.05, seg=40), "Eye", at=(-.16, .02, .47), bone="lid")
f.grow(tris=5000)
f.texture({"Wood": tex.like("oak", wear=.6, dirt=.5), "Iron": tex.like("iron", rust=.3), "Brass": tex.like("brass"), "Tooth": tex.like("bone", dirt=.6), "Tongue": tex.mat(tex.layer(color=tex.ramp(tex.noise("fbm", size=.05), ["#7a1f2c", "#a8384a"]), rough=.25, height=tex.noise("cells", size=.008) * .0008)),
  "Eye": tex.mat(tex.layer(color="#d8c24a", rough=.1), tex.layer(color="#120a04", mask=tex.stamp((.16, -.03, .47), .03, "diamond", deep=.05) + tex.stamp((-.16, -.03, .47), .03, "diamond", deep=.05)))}, size=2048)
f.done()
c = f.clip("Bite", 1.6)
c.keys("lid", [(0, (0, 0, 0)), (.4, (-55, 0, 0), "stop"), (.9, (-50, 0, 0)), (1.05, (-4, 0, 0), "stop"), (1.6, (0, 0, 0))])
for i in range(1, 6):
    c.keys("tongue_%d" % i, [(0, (-60 if i == 2 else 0, 0, 0)), (.45, (22 if i > 2 else -14, 0, 0)), (.8, (18 if i > 2 else -14, 0, 10)), (1, (0, 0, 0)), (1.6, (0, 0, 0))])
render("r", of={"of": "SK_Mimic", "clip": "Bite", "time": .5}, light="crypt", floor="#3a3630", background="#15161a", size=[900, 800], camera={"turn": -28, "tilt": 14})
