# 35. A floating eye monster with small eyes on stalks
f = Figure("SK_Beholder")
f.bone("root"); f.bone("body2", "root", at=(0, 0, 1.65)); f.bone("jaw2", "body2", at=(0, 0, 1.1))
r = Rng("stalk")
for i in range(9):
    a = -80 + i * 20
    x, y = .42 * sin(radians(a)), .10 * cos(radians(a * 2))
    p = [(x, y, 1.72 + .1 * cos(radians(a))), (x * 1.35, y + .04, 1.98 + .2 * cos(radians(a))), (x * 1.75, y - .08, 2.12 + .28 * cos(radians(a)))]
    f.bone("st%d_1" % i, "body2", at=p[0]); f.bone("st%d_2" % i, "st%d_1" % i, at=p[1]); f.bone("st%d_3" % i, "st%d_2" % i, at=p[2])
    f.cap("st%d_1+0,0,-.1" % i, "st%d_2" % i, .05, .032, bone="st%d_1" % i, melt=.05)
    f.cap("st%d_2" % i, "st%d_3" % i, .032, .034, bone="st%d_2" % i, melt=.02)
    f.egg("st%d_3" % i, .055, bone="st%d_3" % i, melt=.02)
f.egg("body2+0,0,-.25", (.62, .58, .58), bone="body2")
f.grow(tris=24000)
f.maw("body2:.8@0", teeth=30, wide=.62, high=.2)
f.eye("body2:.2@0", size=.32, open=.85, sunk=.3)
for i in range(9):
    f.eye("st%d_2:1@0" % i, size=.06, open=.8)
f.texture({"Skin": tex.like("skin", color="#80505a")}, size=2048)
f.done()
c = f.clip("Hover", 4, loop=True)
render("r", of="SK_Beholder", light="crypt", background="#15161a", floor="#2c2824", size=[900, 900])
