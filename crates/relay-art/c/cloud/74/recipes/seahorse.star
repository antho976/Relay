# 24. A seahorse made of twisted roots.
n = tex.noise
rng = Rng("roots")
# the line of the body, side view: y forward is -, z up
core = [(0, -.02, .60), (0, .035, .585), (0, .05, .53), (0, .02, .46), (0, -.015, .39), (0, -.005, .31), (0, .035, .24), (0, .05, .17), (0, .02, .11), (0, -.035, .085), (0, -.065, .115), (0, -.05, .150), (0, -.02, .148), (0, -.015, .125)]
rad = [.030, .032, .026, .040, .060, .058, .040, .028, .021, .016, .012, .009, .007, .004]
line = path.even(path.spline(core, 200), n=90)
fat = curve(rad)
def r_at(t): return fat(t)
c = solid.clay(fine=.002)
strands = 11
for s in range(strands):
    pts = []
    ph = s * 360.0 / strands
    turns = 1.6 + .5 * rng.uniform(-1, 1)
    wob = rng.uniform(0, 6)
    for i in range(45):
        t = i / 44.0
        k = path.at(line, t, turn=ph + turns * 360 * t + 17 * sin(wob + 9 * t), off=r_at(t) * .70).point((0, 0, 0))
        pts.append(k + (max(.0022, r_at(t) * (.36 + .10 * sin(wob + 14 * t))),))
    c = c.limb(pts, join=.002, strands=5, deep=.0012)
# head and snout
c = c.limb([(0, .015, .605, .030), (0, -.04, .605, .027), (0, -.085, .585, .015), (0, -.135, .565, .011), (0, -.155, .558, .015)], join=.012, strands=6, deep=.002)
for i in range(7):
    k = i - 3
    c = c.limb([(0, .02, .625, .010), (.010 * k, .025 + .004 * abs(k), .665, .005), (.022 * k, .02 + .01 * rng.uniform(-1, 1), .70 - .006 * abs(k), .0015)], join=.006)
c = c.ball((.026, -.028, .612), .010, both=True, join=.003, mark="eye")
# rootlets off the back, and a fin of leaves
for i in range(26):
    j = 14 + i * 2
    p = line[j]
    c = c.limb([(p[0], p[1] + r_at(j / 89.0) * .7, p[2], .004), (rng.uniform(-.02, .02), p[1] + r_at(j / 89.0) + .02, p[2] + rng.uniform(-.01, .02), .0025), (rng.uniform(-.03, .03), p[1] + r_at(j / 89.0) + rng.uniform(.03, .055), p[2] + rng.uniform(-.02, .03), .0008)], join=.004)
a = Asset("SM_RootSeahorse")
a.add(c, "Root")
leaf = solid.strip([(0, 0, 0), (0, .003, .022), (0, -.004, .050)], curve([(0, .001), (.4, .017), (.75, .012), (1, .0005)]), fold=16, wave=(4, .0008), n=16, across=6)
for i in range(26):   # a fin of leaves down the back
    t = .26 + .017 * i
    a.add(leaf.move(scale=.9 + .8 * sin(pi * i / 25.0)), "Leaf", path.at(line, t, out=62 + 14 * (i % 2), turn=9 * (1 if i % 2 else -1), off=r_at(t) * .8, up=(0, 1, .001)))
for i in range(9): a.add(leaf, "Leaf", path.at([(0, .024, .635), (0, .030, .690)], i / 8.0, out=62 - 4 * i, turn=137.5 * i, off=.006))
a.texture({"Root": [tex.layer(color=tex.ramp(n("fibres", .02, stretch=6) * .6 + n("fbm", .05, rough=.7) * .5 - .05, ["#3a2616", "#6d4d2e", "#a17c50"]), rough=.75, height=n("fbm", .004, rough=.7) * .0003),
      tex.layer(color="#1d120a", rough=.9, mask=tex.cavity(.006) * .9), tex.layer(color="#d9a63a", rough=.08, mask=tex.mark("eye")), tex.layer(color="#0a0806", rough=.03, mask=tex.mark("eye") * tex.stamp((.036, -.030, .613), .010, "disc", dir=(-1, 0, 0), both=True))],
   "Leaf": tex.layer(color=tex.ramp(tex.mark("along") * .8 + n("veins", .012) * .2, ["#3f5f22", "#7d9a3a", "#c2b050"]), rough=.5)}, size=2048).done()
material("Leaf", like="foliage")
render("pic", of="SM_RootSeahorse", light="product", size=[800, 1100], floor="#74777a", camera={"turn": -65, "tilt": 6})
