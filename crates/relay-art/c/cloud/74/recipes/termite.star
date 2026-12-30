# 79. A termite mound cathedral. 3.4 m high.
n = tex.noise
rng = Rng("termite")
c = solid.clay(fine=.016)
def spire(c, x, y, h, r, z0=0):
    return c.limb([(x, y, z0 - .1, r * 1.25), (x + rng.uniform(-.03, .03), y, z0 + h * .4, r), (x + rng.uniform(-.04, .04), y, z0 + h * .75, r * .62), (x + rng.uniform(-.03, .03), y, z0 + h, r * .10)], join=.10)
# nave and choir: a long ridge
c = c.limb([(0, -.75, .55, .42, .60), (0, .2, .62, .46, .66), (0, 1.0, .55, .44, .58)], up=(0, 0, 1), join=.1)
c = c.limb([(0, -.75, 1.0, .20, .30), (0, .2, 1.15, .22, .32), (0, 1.0, 1.0, .20, .28)], up=(0, 0, 1), join=.2)
for s in (-1, 1): c = spire(c, s * .48, -.95, 2.9 + .14 * s, .30)
c = spire(c, 0, .45, 3.3, .30)
for i in range(5):
    y = -.45 + i * .38
    for s in (-1, 1):
        c = spire(c, s * (.78 + .02 * (i % 2)), y, 1.15 + .16 * (i % 2), .13)
        # flying buttress
        c = c.limb([(s * .78, y, .95, .055), (s * .60, y, 1.13, .05), (s * .34, y, 1.17, .055)], join=.05)
for i in range(4):
    q = radians(200 + i * 47)
    c = spire(c, .55 * cos(q + 1.9), 1.35 + .28 * sin(q + 1.9), 1.3, .16)
# portal: three deep arches one in another; rose window; lancets
def arch(w, h, d, y):
    o = [(-w, 0), (w, 0), (w, h * .6), (w * .62, h * .85), (0, h), (-w * .62, h * .85), (-w, h * .6)]
    return solid.sheet(o, [], d).move(rot=(90, 0, 0)).move(at=(0, y, 0))
c = c.meld(arch(.30, .95, .35, -1.06), cut=True, join=.05)
c = c.meld(arch(.20, .72, .7, -.90), cut=True, join=.03)
c = c.meld(solid.cyl(.21, .20, at=(0, -1.12, 1.32), rot=(90, 0, 0), seg=40), cut=True, join=.03)
for i in range(8):
    q = i * 45
    c = c.limb([(0, -1.06, 1.32, .022), (.22 * cos(radians(q)), -1.06, 1.32 + .22 * sin(radians(q)), .022)], join=.02)
c = c.ball((0, -1.06, 1.32), .06, join=.02)
for i in range(4):
    for s in (-1, 1):
        y = -.26 + i * .38
        c = c.meld(solid.sheet([(-.07, 0), (.07, 0), (.07, .28), (0, .40), (-.07, .28)], [], .5).move(rot=(90, 0, 90 * s)).move(at=(s * .25, y, .55)), cut=True, join=.03)
for s in (-1, 1):
    for k, z in enumerate((1.25, 1.75, 2.2)):
        c = c.meld(solid.sheet([(-.05, 0), (.05, 0), (.05, .22), (0, .30), (-.05, .22)], [], .5).move(rot=(90, 0, 0)).move(at=(s * .48, -.98, z)), cut=True, join=.025)
c = c.swell([(.10, .03, [(rng.uniform(-.8, .8), rng.uniform(-.9, 1.3), 3)]) for i in range(20)])
c = c.strokes((.04, .09), (-.008, .012), (.08, .3), along=(0, 0, -1), spread=25, seed=2)
c = c.strokes((.02, .035), (-.012, -.005), 0, n=1400, seed=5)
a = Asset("SM_TermiteCathedral")
a.add(c, "Mound")
g = solid.ball((1.9, 2.3, .12), at=(0, .15, -.06), seg=64).remesh(.05).push((n("fbm", .5, rough=.65) - .5) * .06)
a.add(g, "Earth")
blade = solid.surface(lambda u, v: (.008 * (2 * v - 1) * (1 - u), .10 * u * u, .26 * u), nu=5, nv=2)
a.add(blade.scatter(g, density=60, by=n("fbm", .7, seed=3).step(.5, .6), lean=25, seed=1, slope=(0, 40), scale=(.5, 1.5)), "Straw")
a.texture({"Mound": [tex.layer(color=tex.ramp(n("fbm", .5, rough=.65, warp=.3) * .6 + n("fbm", .03, rough=.75, seed=2) * .5 - .05, ["#6d3a20", "#a0623a", "#c98f5c"]), rough=.95, height=n("grit", .02) * .003),
      tex.layer(color="#4a2614", mask=tex.cavity(.05) * .8), tex.layer(color="#d9ab78", mask=tex.proud(.05) * .5)],
   "Earth": tex.like("earth", color="#a4683e"), "Straw": tex.layer(color=tex.ramp(tex.part(), ["#a58a45", "#d6bd74"]), rough=.7)}, size=4096).done()
render("pic", of="SM_TermiteCathedral", light="day", size=[900, 1100], floor={"color": "#8a6a4c", "z": 0}, camera={"turn": 24, "tilt": 8})
