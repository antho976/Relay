# 58. A fern that unrolls into a stair rail: five steps, the rail one great frond ending in its coil.
n = tex.noise
rng = Rng("fern")
a = Asset("SM_FernRail")
for i in range(5):
    a.add(solid.box((1.1, .30, .18), at=(0, -.30 * i + .6, .18 * (4 - i) + .09), bev=.006).join(solid.box((1.1, .29, .18 * (4 - i) + .01), at=(0, -.30 * i + .6, .09 * (4 - i)))).weather("stone", age=.45, seed=i), "Step")
x = .47
ln = [(x, .70, .72), (x, .69, 1.15), (x, .62, 1.52), (x, .40, 1.60), (x, .0, 1.36), (x, -.45, 1.08), (x, -.80, .92)]
# the coil at the low end
cy, cz, r0 = -.80, 1.16, .24
coil = []
for i in range(0, 60):
    q = radians(-90 - i * 17)
    r = r0 * pow(.978, i)
    coil.append((x - .0 , cy + r * cos(q), cz + r * sin(q)))
rail = path.even(path.spline(ln[:-1] + coil, 500), every=.02)
N = len(rail)
def thick(t): return .034 * (1 - .70 * t)
stem = solid.clay(fine=.004).limb([(p[0], p[1], p[2], thick(i / float(N)) ) for i, p in enumerate(rail) if i % 2 == 0], strands=5, deep=.003)
for i in range(5):
    q = radians(i * 72)
    stem = stem.limb([(x, .72, .80, .03), (x + .09 * cos(q), .72 + .07 * sin(q), .74, .018), (x + .16 * cos(q + .3), .72 + .12 * sin(q + .3), .715, .006)], join=.02)
stem = stem.tufts((.006, .012), (.002, .004), (.02, .05), n=900, along=(0, 0, 1), spread=30, lift=.5, within=((x - .2, .6, .7), (x + .2, .85, 1.05)), mark="scale")
a.add(stem, "Stem")
# pinnae: each a line with its leaflets two by two; shorter and more furled toward the coil
lobe = solid.strip([(0, 0, 0), (0, .002, .030), (0, .010, .062)], curve([(0, .008), (.4, .0150), (.8, .009), (1, .0006)]), fold=14, n=4, across=2).move(rot=(0, 0, 90))
def pinna(L, furl):
    ln = path.spline([(0, 0, 0), (.02 * L, 0, .5 * L), (.10 * L + .35 * furl * L, 0, L * (.98 - .35 * furl))], 12)
    p = solid.tube(ln, curve([L * .012, L * .003]), seg=6)
    for k in range(13):
        t = .06 + .072 * k
        for sd in (0, 180): p = p.add(lobe.move(scale=L / .30 * (1.02 - .85 * t)).move(at=path.at(ln, t, out=68 - 26 * t, turn=sd, up=(0, 1, 0))))
    return p
rows = [pinna(.31 * pow(1 - t, .7) + .035, max((t - .40) / .6, 0)) for t in [i / 11.0 for i in range(12)]]
for i in range(76):
    t = .10 + .87 * i / 75.0
    for sd in (0, 180):
        low, turn = min([(path.at(rail, t, out=62 - 24 * t, turn=sd + k, up=(1, 0, 0)).point((0, 0, 1))[2], sd + k) for k in (-38, 38)])
        a.add(rows[int(t * 11.99)], "Leaf", path.at(rail, t, out=62 - 24 * t, turn=turn, up=(1, 0, 0)))
a.texture({"Step": tex.like("limestone", moss=.5, damp=.2), "Stem": [tex.layer(color=tex.ramp(n("fbm", .1, rough=.6) * .7 + n("fbm", .006, seed=2) * .3, ["#3c5a22", "#78923a", "#a3a852"]), rough=.45), tex.layer(color="#6a4426", rough=.9, mask=tex.mark("scale"))],
   "Leaf": tex.layer(color=tex.ramp(tex.part() * .3 + tex.mark("along") * .6, ["#28521e", "#4f8a2c", "#9cc254"]), rough=.42)}, size=4096).done()
material("Leaf", like="fern")
render("pic", of="SM_FernRail", light="product", size=[1000, 1000], floor="#86857c", camera={"turn": -34, "tilt": 26})
