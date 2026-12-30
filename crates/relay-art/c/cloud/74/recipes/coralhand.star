# 31. A coral that grew in the shape of a hand.
n = tex.noise
rng = Rng("coral")
c = solid.clay(fine=.0026)
c = c.limb([(0, 0, -.01, .055, .045), (0, 0, .06, .036, .030), (0, 0, .13, .035, .024), (.004, 0, .19, .050, .024), (.004, 0, .24, .054, .022), (.004, .0, .275, .047, .018)], up=(0, 1, 0))
F = [(-.044, .268, .32, -9, .0135), (-.014, .280, .37, -3, .0145), (.018, .280, .355, 4, .014), (.047, .264, .30, 12, .012)]
tips = []
for k, (x, z, zt, lean, r) in enumerate(F):
    L = (zt - z) * 1.75
    pts = []
    for j in range(5):
        t = j / 4.0
        pts.append((x + sin(radians(lean)) * L * t + rng.uniform(-.002, .002), -.030 * t * t - .004, z - .02 + (L + .02) * t, r * (1.05 - .25 * t + (.12 if j in (2, 4) else 0))))
    c = c.limb(pts, join=.012)
    tips.append(pts)
th = [(-.045, 0, .175, .019), (-.078, -.012, .205, .0165), (-.100, -.022, .240, .0155), (-.108, -.030, .275, .0125)]
c = c.limb(th, join=.016)
tips.append(th)
# branches growing off, and off those
b1 = path.grow([[p[:3] for p in t] for t in tips], n=11, long=curve([.030, .022, .014]), r=curve([.0068, .0052]), out=58, start=.1, end=.97, rise=.7, wild=.4, tip=.75, seed=3)
c = c.limb(b1, join=.005).limb(path.grow(b1, n=2, long=.013, r=.0046, out=55, start=.4, end=.9, rise=.6, tip=.8, seed=4), join=.004)
for i in range(18):
    q = radians(i * 20 + rng.uniform(-6, 6))
    r0 = .05
    c = c.limb([(r0 * cos(q) * .8, r0 * sin(q) * .7, .012, .013), ((r0 + .03) * cos(q), (r0 + .025) * sin(q), rng.uniform(.01, .04), .009), ((r0 + .045) * cos(q), (r0 + .035) * sin(q), rng.uniform(.03, .08), .0055)], join=.008)
c = c.strokes((.0035, .0045), (-.0014, -.0009), 0, n=9000, seed=5)
a = Asset("SM_CoralHand")
a.add(c, "Coral")
a.add(solid.ball((.13, .11, .045), at=(0, 0, .002), seg=40).rough(.012, .05, seed=2).weather("stone", age=.5), "Rock")
a.texture({"Coral": [tex.layer(color=tex.ramp(n("fbm", .06, rough=.6) * .6 + tex.axis("z").step(.0, .4) * .5, ["#a8352a", "#db5a3e", "#f3a184"]), rough=.6),
      tex.layer(color="#fbe3d2", mask=tex.proud(.010) * .7, rough=.6), tex.layer(color="#6d1c1c", mask=tex.cavity(.003) * .7)],
   "Rock": tex.like("limestone", moss=.4, damp=.4)}, size=2048).done()
render("pic", of="SM_CoralHand", light="product", size=[800, 1000], floor={"color": "#50636a", "z": -.03}, camera={"turn": 18, "tilt": 10})
