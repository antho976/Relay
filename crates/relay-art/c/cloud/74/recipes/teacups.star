# 6. A tree that grows teacups.
n = tex.noise
rng = Rng("tea")
c = solid.clay(fine=.004)
trunk = [(0, 0, -.02, .15), (.02, 0, .12, .095), (-.03, .01, .40, .075), (.03, 0, .72, .062), (0, .02, 1.0, .055)]
c = c.limb(trunk, strands=7, deep=.012)
for i in range(6):
    a = radians(i * 60 + 17)
    c = c.limb([(.05 * cos(a), .05 * sin(a), .10, .045), (.17 * cos(a), .17 * sin(a), .03, .034), (.33 * cos(a + .2), .33 * sin(a + .2), -.02, .012)], join=.04)
tips = []
for i in range(7):
    a = radians(i * 137.5)
    z0 = .62 + .055 * i
    L = .50 - .028 * i
    p1 = (L * .45 * cos(a), L * .45 * sin(a), z0 + .16)
    p2 = (L * cos(a + .25), L * sin(a + .25), z0 + .30 + .03 * (i % 3))
    c = c.limb([(0, .01, z0, .038), (p1[0], p1[1], p1[2], .026), (p2[0], p2[1], p2[2], .011)], join=.03)
    for j in range(3):
        b = a + .25 + (j - 1) * .8
        e = (p2[0] + .14 * cos(b), p2[1] + .14 * sin(b), p2[2] + rng.uniform(-.02, .10))
        c = c.limb([(p1[0] + (p2[0] - p1[0]) * (.55 + .2 * j), p1[1] + (p2[1] - p1[1]) * (.55 + .2 * j), p1[2] + (p2[2] - p1[2]) * (.55 + .2 * j), .011), (e[0], e[1], e[2], .006)], join=.01)
        tips.append((e, b))
c = c.tufts((.006, .014), (.002, .006), (.03, .08), n=1400, along=(0, 0, 1), spread=14, lift=.1)
a = Asset("SM_TeacupTree")
a.add(c, "Bark")
prof = [(0, 0), (.019, 0), (.020, .004), (.017, .006), (.028, .014), (.036, .028), (.040, .046), (.043, .050), (.0405, .050), (.0375, .045), (.0335, .029), (.026, .017), (0, .012)]
cup = solid.lathe(prof, seg=36)
h = solid.sweep(path.circle(.0035, n=10), path.spline([(.036, 0, .038), (.056, 0, .042), (.060, 0, .026), (.044, 0, .016), (.031, 0, .018)], 20))
cup = cup.join(h)
tea = solid.cyl(.0365, .001, at=(0, 0, .040), seg=32)
saucer = solid.lathe([(0, .0), (.022, 0), (.03, .003), (.055, .010), (.056, .012), (.03, .006), (0, .004)], seg=36)
leaf = solid.strip([(0, 0, 0), (0, .004, .03), (0, -.004, .062)], curve([(0, .001), (.35, .0155), (.75, .011), (1, .0005)]), fold=18, wave=(5, .0008), n=16, across=6)
for i, (e, b) in enumerate(tips):
    up = i % 4 != 3
    r = (rng.uniform(-14, 14), rng.uniform(-14, 14), rng.uniform(0, 360)) if up else (180 + rng.uniform(-20, 20), rng.uniform(-14, 14), rng.uniform(0, 360))
    at = (e[0], e[1], e[2] + (.002 if up else -.002))
    a.add(cup, "China%d" % (i % 3), at=at, rot=r)
    if up: a.add(tea, "Tea", at=at, rot=r)
    for j in range(5):
        a.add(leaf, "Leaf", path.at([vec.sub(e, (.05 * cos(b), .05 * sin(b), .02)), e], .3 + .15 * j, out=58, turn=137.5 * j, off=.004))
for i in range(4):
    a.add(saucer, "China%d" % (i % 3), at=(.42 * cos(i * 1.9 + .4), .42 * sin(i * 1.9 + .4), .0065 + .0), rot=(0, 0, 0))
petal = n("spots", .016, share=.55)
def china(col, seed):
    return [tex.layer(color="#ece8dd", rough=.12), tex.layer(color=col, mask=n("spots", .016, share=.55, seed=seed).step(.45, .6)), tex.layer(color="#c8a24a", metal=1, rough=.2, mask=tex.edge(.0025))]
a.texture({"Bark": tex.like("bark", scale=.3, moss=.35), "China0": china("#2f5a9a", 1), "China1": china("#a8485a", 2), "China2": china("#3f7d5c", 3),
  "Tea": tex.layer(color="#6b3412", rough=.04), "Leaf": tex.layer(color=tex.ramp(tex.mark("along") * .6 + tex.part() * .4, ["#35521c", "#6f8c38", "#a8ac48"]), rough=.45)}, size=2048).done()
material("China0", like="porcelain"); material("Leaf", like="foliage")
render("pic", of="SM_TeacupTree", light="product", size=[1000, 1000], floor={"color": "#6d7068", "z": .006}, camera={"turn": 25, "tilt": 12})
