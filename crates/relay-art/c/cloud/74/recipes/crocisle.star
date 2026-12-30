# 45. An island that is the back of a crocodile. About 9 m long, in still water.
n = tex.noise
rng = Rng("croc")
c = solid.clay(fine=.02)
c = c.limb([(0, 4.6, -.10, .10, .10), (.35, 3.6, -.05, .28, .24), (.30, 2.4, .02, .55, .42), (0, 1.0, .10, 1.05, .62), (0, -.4, .12, 1.20, .70), (0, -1.6, .08, .95, .58), (0, -2.4, .08, .72, .45)], up=(0, 0, 1))
# head
c = c.limb([(0, -2.5, .10, .62, .40), (0, -3.1, .14, .60, .32), (0, -3.7, .08, .42, .22), (0, -4.5, .05, .32, .17), (0, -5.0, .05, .34, .17)], up=(0, 0, 1), join=.2)
c = c.ball((.30, -3.05, .46), (.17, .22, .14), both=True, join=.08).ball((.385, -3.09, .49), .085, both=True, join=.01, mark="eye")
c = c.ball((.12, -5.02, .20), (.10, .13, .07), both=True, join=.05).ball((.12, -5.06, .27), (.035, .05, .03), both=True, cut=True, join=.01)
c = c.swell([(.07, .05, [(.32, -3.3, .40), (.22, -4.0, .24), (.16, -4.8, .2)])], both=True)
for i in range(13):
    y = -3.35 - i * .125
    w = .50 - .016 * i if y > -4.2 else .33
    c = c.limb([(w, y, .03, .035), (w + .03, y, -.10, .008)], both=True, join=.01, mark="tooth")
# scutes: rows of keeled plates
for row in range(3):
    for i in range(34):
        y = -2.1 + i * .19
        half = 1.0 if y < 1.5 else max(1.0 - (y - 1.5) * .30, .12)
        x = (.16 + row * .30) * half
        if row == 2 and i % 2: continue
        at = None
        c = c.swell([(.075, .055 if y < 3 else .035, [(x, y - .06, 1.2), (x, y + .07, 1.2)])], both=True, taper=.6)
for i in range(16):
    y = 1.7 + i * .17
    x0 = .34 if y < 3.6 else .34 - (y - 3.6) * .3
    c = c.limb([(x0 + .10, y, .33 - (y - 1.7) * .09, .06, .025), (x0 + .13, y + .09, .56 - (y - 1.7) * .09, .012, .008)], up=(1, 0, 0), join=.05)
    c = c.limb([(x0 - .16, y, .33 - (y - 1.7) * .09, .06, .025), (x0 - .19, y + .09, .56 - (y - 1.7) * .09, .012, .008)], up=(1, 0, 0), join=.05)
c = c.strokes((.05, .10), (-.012, -.004), (.05, .12), along=(1, 0, 0), spread=25, spare=["eye", "tooth"], seed=6)
a = Asset("SM_CrocodileIsle")
a.add(c, "Hide")
soil = solid.ball((.86, 1.55, .30), at=(0, .15, .72), seg=64).dense(.05).push((n("fbm", .6, rough=.65, seed=4) - .5) * .22)
a.add(soil, "Grass")
for i, (x, y, s) in enumerate([(-.4, 1.0, .34), (.5, -.7, .26), (.55, .6, .2), (-.6, -.5, .18)]):
    a.add(solid.ball((s, s * .8, s * .7), at=(x, y, .86), seg=24).rough(.10, .3, seed=i).weather("stone", age=.5, seed=i), "Rock")
t = solid.clay(fine=.012).limb([(0, 0, 0, .12), (.10, .05, .5, .075), (-.05, .02, 1.05, .06), (.22, -.10, 1.55, .035)], strands=5, deep=.01)
for q in range(6):
    b = radians(q * 60)
    t = t.limb([(0, 0, .08, .06), (.22 * cos(b), .22 * sin(b), .02, .035), (.36 * cos(b + .2), .36 * sin(b + .2), -.08, .012)], join=.06)
crowns = [(.25, -.12, 1.68, .42), (-.30, .10, 1.38, .33), (.52, .12, 1.36, .28), (0, .35, 1.55, .3)]
for x, y, z, r in crowns:
    t = t.limb([(.0, .02, 1.0, .04), (x * .6, y * .6, z - .25, .026), (x, y, z, .012)], join=.04)
a.add(t.move(at=(.05, .3, .92)), "Bark")
leaf = solid.strip([(0, 0, 0), (0, .02, .05), (0, .01, .11)], curve([.004, .034, .028, .001]), fold=15, n=5, across=2)
for k, (x, y, z, r) in enumerate(crowns):
    puff = solid.ball((r, r, r * .55), at=(x + .05, y + .3, z + .95), seg=24).rough(r * .25, r * .8, seed=k)
    a.add(leaf.scatter(puff, density=430 * .5, lean=45, seed=k, align=.6), "Leaf")
blade = solid.strip([(0, 0, 0), (0, .012, .08), (0, .05, .16)], curve([.010, .008, .0006]), n=4, across=1)
a.add(blade.scatter(soil, density=520, lean=22, seed=8, align=.3, slope=(0, 70), scale=(.6, 1.5)), "Blade")
# a hut would be too much: a small shrine stone and a landing of planks
for i in range(6):
    a.add(solid.box((.13, .7, .025), at=(1.05 + i * .145, -.15, .40 - .004 * i), rot=(0, 1, rng.uniform(-3, 3)), bev=.004).dense(.05).weather("wood", grain="y", seed=i), "Plank")
for x in (1.15, 1.75):
    for y in (-.45, .15): a.add(solid.cyl(.04, .9, at=(x, y, .1), seg=16), "Plank")
sea = solid.surface(lambda u, v: (2.5 * (2 * u - 1), 5.7 * (2 * v - 1), .10 + .012 * sin(9 * u + 4 * v) + .010 * sin(23 * v - 9 * u) + .006 * sin(41 * u + 17 * v)), nu=90, nv=100)
a.add(sea, "Water")
a.texture({"Hide": [tex.layer(color=tex.ramp(n("fbm", .9, rough=.65, warp=.3) * .6 + n("fbm", .05, rough=.75, seed=2) * .5 - .05, ["#2b2f1c", "#565a34", "#8a8452"]), rough=.55, height=n("cells", .06, warp=.15) * .006),
      tex.layer(color="#1b1c10", rough=.6, mask=tex.cavity(.05)), tex.layer(color="#48591f", rough=.9, mask=tex.facing((0, 0, 1)).step(.5, .95) * n("fbm", .5, seed=8).step(.45, .65)),
      tex.layer(color="#e4d7ab", rough=.35, mask=tex.mark("tooth")), tex.layer(color="#c99a1e", rough=.05, mask=tex.mark("eye")), tex.layer(color="#060503", rough=.03, mask=tex.mark("eye") * tex.stamp((.465, -3.11, .50), (.10, .025), "disc", dir=(-1, 0, 0), up=(0, 1, 0), both=True))],
   "Grass": tex.layer(color=tex.ramp(n("fbm", .4, rough=.7) * .7 + n("fbm", .02, seed=3) * .3, ["#33431c", "#5c6f2c", "#7d6b42"]), rough=.95), "Rock": tex.like("granite", moss=.5), "Bark": tex.like("bark", scale=.6),
   "Leaf": tex.layer(color=tex.ramp(tex.part() * .5 + n("fbm", .3) * .5, ["#2c4a1c", "#5b8230"]), rough=.45), "Blade": tex.layer(color=tex.ramp(n("fbm", .3), ["#46611f", "#8fa544"]), rough=.6), "Plank": tex.like("wood", kind="weathered", age=.7)}, size=4096).done()
material("Water", glass=1, ior=1.33, color="#4e7468", depth=.8, rough=.03); material("Leaf", like="foliage"); material("Blade", like="foliage")
render("pic", of="SM_CrocodileIsle", light="day", size=[1200, 750], exposure=.5, floor={"color": "#33483f", "z": .05}, camera={"turn": 52, "tilt": 20})
