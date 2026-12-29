# 62. A cauldron with green bubbling liquid and steam
a = Asset("SM_Cauldron")
a.add(solid.lathe([(0, 0), (.16, .02), (.27, .12), (.30, .26), (.26, .40), (.245, .44), (.27, .47), (.27, .485), (.235, .485), (.225, .44), (.24, .39), (.275, .26), (.245, .13), (.15, .045), (0, .03)], seg=96), "Iron", at=(0, 0, .12))
for k in range(3):
    t = radians(90 + 120 * k)
    a.add(solid.tube([(.20 * cos(t), .20 * sin(t), .20), (.24 * cos(t), .24 * sin(t), .1), (.25 * cos(t), .25 * sin(t), 0)], .022, seg=16), "Iron")
for s in [1, -1]:
    a.add(solid.tube(path.circle(.045, n=32), .009, closed=True, rot=(0, 90, 0)), "Iron", at=(.30 * s, 0, .50))
a.add(solid.cyl(.232, .02, at=(0, 0, .535), seg=96), "Brew")
r = Rng("b")
for i in range(26):
    q, d, s = r.uniform(0, 6.28), .21 * sqrt(r.random()), r.uniform(.006, .024)
    a.add(solid.ball(s, at=(d * cos(q), d * sin(q), .543), seg=24), "Brew")
a.texture({"Iron": tex.like("iron", rust=.3)}, size=2048)
a.done()
material("Brew", like="gem", color="#58d020", glow="#2fa010", power=1.2)
render("r", of="SM_Cauldron", smoke={"from": "Brew", "kind": "steam", "color": "#b8f09a"}, light="crypt", background="#15161a", floor="#2c2824", size=[900, 900], camera={"turn": -20, "tilt": 28})
