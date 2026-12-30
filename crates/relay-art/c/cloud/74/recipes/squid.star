# 57. A squid in a bell jar with roots.
n = tex.noise
rng = Rng("squid")
c = solid.clay(fine=.0016)
c = c.limb([(0, 0, .365, .005), (0, 0, .345, .020), (0, 0, .30, .036), (0, 0, .24, .040), (0, 0, .195, .036)])
c = c.ball((0, 0, .175), (.030, .030, .024), join=.012).ball((.027, -.008, .172), .0125, both=True, join=.003, mark="eye")
c = c.flap([(.02, 0, .355), (.055, .006, .335), (.075, .010, .305), (.058, .006, .28), (.032, 0, .27)], .005, both=True, join=.01)
for i in range(8):
    q = radians(i * 45 + 22)
    w = rng.uniform(-.5, .5)
    pts = []
    for j in range(9):
        t = j / 8.0
        r = .016 + .070 * pow(t, .8) + .010 * sin(6 * t + i)
        b = q + w * t + .25 * sin(5 * t + i)
        pts.append((r * cos(b), r * sin(b), .160 - .115 * t + .030 * t * t, .0095 * (1 - .86 * t)))
    c = c.limb(pts, join=.006)
    for j in range(1, 8):
        p = pts[j]
        c = c.ball((p[0] * .93, p[1] * .93, p[2] - p[3] * .85), p[3] * .42, join=.0006, mark="sucker")
a = Asset("SM_JarSquid")
a.add(c, "Squid")
# roots under it: water plant style, down through the tentacles into gravel
r = solid.clay(fine=.0012)
for i in range(26):
    q = rng.uniform(0, 6.28)
    L = rng.uniform(.6, 1)
    p = (.012 * cos(q), .012 * sin(q), .155)
    r = r.limb([p + (.0035,), (.03 * cos(q + .4), .03 * sin(q + .4), .105, .0026), (.055 * L * cos(q + .2), .055 * L * sin(q + .2), .060, .0019), (.075 * L * cos(q + .6), .075 * L * sin(q + .6), .028, .0009)], join=.002)
for i in range(5):
    q = radians(i * 72)
    r = r.limb([(.006 * cos(q), .006 * sin(q), .362, .003), (.022 * cos(q), .022 * sin(q), .395, .0022), (.050 * cos(q), .050 * sin(q), .405, .0012)], join=.003)
a.add(r, "Root")
leaf = solid.surface(lambda u, v: (.013 * (2 * v - 1) * sin(pi * pow(u, .7)), .050 * u, .010 * sin(2.8 * u)), nu=12, nv=6).thicken(.0006)
for i in range(10):
    a.add(leaf, "Leaf", at=(.010 * cos(i * 2.4), .010 * sin(i * 2.4), .364 + .002 * i), rot=(rng.uniform(5, 55), 0, i * 137.5))
gravel = solid.scatter([solid.ball((.006, .005, .004), seg=8).rough(.002, .005, seed=i) for i in range(4)], on=solid.cyl(.108, .012, at=(0, 0, .024), seg=48), density=9000, slope=(0, 30), scale=(.5, 1.5), overlap=True)
a.add(solid.cyl(.108, .012, at=(0, 0, .022), seg=48), "Gravel"); a.add(gravel, "Gravel")
base = solid.lathe([(0, 0), (.135, 0), (.140, .006), (.136, .014), (.126, .018), (.126, .022), (.118, .022), (.118, .016), (0, .016)], seg=96)
a.add(base, "Walnut")
jar = path.spline([(.114, 0, .017), (.115, 0, .10), (.115, 0, .30), (.108, 0, .38), (.080, 0, .435), (.035, 0, .458), (.0001, 0, .462)], 70)
a.add(solid.lathe([(p[0], p[2]) for p in jar], seg=128).thicken(.0025), "Glass")
a.add(solid.lathe([(0, .460), (.008, .460), (.006, .468), (.013, .478), (.012, .488), (0, .494)], seg=48), "Glass")
a.texture({"Squid": [tex.layer(color=tex.ramp(n("fbm", .05, rough=.6) * .6 + n("fbm", .006, seed=2) * .4, ["#a54a42", "#d98a78", "#f0c4b0"]), rough=.15), tex.layer(color="#6d1f26", mask=n("spots", .006, share=.6).step(.45, .6) * .8),
       tex.layer(color="#f3dccb", mask=tex.mark("sucker"), rough=.3), tex.layer(color="#e3c46a", rough=.04, mask=tex.mark("eye")), tex.layer(color="#0b0a0c", rough=.03, mask=tex.mark("eye") * tex.max(tex.stamp((.039, -.010, .172), (.013, .005), "disc", dir=(-1, 0, 0)), tex.stamp((-.039, -.010, .172), (.013, .005), "disc", dir=(1, 0, 0))))],
   "Root": tex.layer(color=tex.ramp(n("fbm", .02), ["#8a7a55", "#d8cda8"]), rough=.6), "Leaf": tex.layer(color=tex.ramp(n("veins", .012), ["#3a6a2a", "#7aa544"]), rough=.35),
   "Gravel": tex.layer(color=tex.ramp(tex.part(), ["#5a5248", "#9a8f7c", "#c8bda4"]), rough=.8), "Walnut": tex.like("wood", kind="walnut", wear=.2)}, size=2048).done()
material("Glass", like="glass"); material("Squid", soft=.004); material("Leaf", like="foliage")
render("pic", of="SM_JarSquid", light="product", size=[800, 1100], floor="#6a625a", camera={"turn": 25, "tilt": 8})
