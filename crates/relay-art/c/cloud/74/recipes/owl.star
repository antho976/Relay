# 54. An owl with an hourglass for a belly.
n = tex.noise
c = solid.clay(fine=.0022)
c = c.limb([(0, .05, .09, .06, .05), (0, .03, .17, .092, .088), (0, .01, .27, .098, .090), (0, 0, .345, .080, .075)], up=(0, 1, 0))
c = c.ball((0, -.012, .415), (.084, .074, .070), join=.03)
# facial discs, brows, ear tufts
c = c.swell([(.036, -.012, [(.036, -.085, .418)])], both=True, taper=.2)
c = c.swell([(.010, .009, [(.004, -.09, .455), (.040, -.085, .463), (.074, -.06, .44), (.078, -.055, .40), (.045, -.08, .372), (.008, -.09, .375)])], both=True, taper=.1)
c = c.limb([(.030, -.055, .465, .016, .010), (.062, -.040, .505, .010, .007), (.082, -.026, .54, .002, .002)], both=True, join=.012, mark="tuft")
c = c.ball((.034, -.070, .418), .0205, both=True, join=.002, mark="eye")
c = c.limb([(0, -.082, .405, .010, .010), (0, -.103, .392, .007, .008), (0, -.103, .370, .0015, .002)], join=.004, mark="beak")
# the belly cut out: a niche for the glass
c = c.meld(solid.lathe([(0, .085), (.058, .085), (.066, .11), (.066, .29), (.052, .315), (0, .32)], seg=64).move(at=(0, -.072, 0)), cut=True, join=.004, mark="niche")
for s in range(3):
    d = (s - 1) * .017
    c = c.limb([(.040 + d * .6, -.03, .072, .013), (.040 + d, -.058, .056, .009), (.040 + d, -.066, .040, .006), (.040 + d, -.060, .022, .001)], both=True, join=.004, mark="beak")
body = c
c = c.tufts((.007, .011), (.0010, .0022), (.014, .024), n=5200, along=(0, .15, -1), spread=12, lift=.08, within=((-.2, -.2, .06), (.2, .2, .42)), spare=["eye", "beak", "niche"], seed=2)
c = c.strokes((.003, .005), (-.0008, .0012), (.012, .026), n=4000, along=(0, .2, -1), spread=16, spare=["eye", "beak", "niche"], seed=5)
a = Asset("SM_HourglassOwl")
a.add(c, "Owl")
def feather(L, w): return solid.strip([(0, 0, 0), (0, .002, L * .5), (0, -.002, L)], curve([(0, .2 * w), (.12, .8 * w), (.7, w), (.92, .75 * w), (1, .1 * w)]), cup=.14, fold=8, n=14, across=6)
for s in (-1, 1):
    for r, (cnt, L, w) in enumerate([(9, .205, .0135), (9, .130, .0135), (8, .078, .0130)]):
        for i in range(cnt):
            t = i / (cnt - 1.0)
            # where a ray from the side meets the body: the feather's root lies on it, its tip farther down on it too
            y, z = -.030 + .092 * t, .325 - .018 * t - .012 * (2 - r)
            root, tip = body.on((s * .4, y, z), way=(-s, 0, 0)), body.on((s * .4, min(y + .035 + .02 * t, .075), max(z - L * .8, .11)), way=(-s, 0, 0))
            lift = .004 + .0035 * r
            a.add(feather(L * (1 - .12 * t), w), "Feather", xf(root.point((0, 0, lift)), to=tip.point((0, 0, lift + .004)), up=(s, .15, 0)))
for i in range(7):
    k = i - 3
    a.add(feather(.20 - .004 * abs(k), .016), "Feather", xf((.010 * k, .088 - .002 * abs(k), .15), to=(.020 * k, .135, -.05), up=(0, 1, 0)))
g = [(.0, .118), (.044, .118), (.050, .135), (.046, .160), (.026, .188), (.0052, .203), (.026, .218), (.046, .246), (.050, .271), (.044, .288), (0, .288)]
prof = path.spline([(r, 0, z) for r, z in g[1:-1]], 60)
glass = solid.lathe([(p[0], p[2]) for p in prof], seg=64).thicken(.0016)
a.add(glass.move(at=(0, -.072, 0)), "Glass")
def rad(z):
    for p, q in zip(prof, prof[1:]):
        if z <= q[2]: return p[0] + (q[0] - p[0]) * (z - p[2]) / max(q[2] - p[2], 1e-6)
    return prof[-1][0]
low = [(0, .121)] + [(rad(.121 + i * .003) - .0032, .121 + i * .003) for i in range(8)] + [(.030, .152), (.012, .166), (0, .171)]
up = [(0, .2055)] + [(max(rad(.206 + i * .004) - .0032, .0015), .206 + i * .004) for i in range(9)] + [(.020, .232), (0, .224)]
a.add(solid.lathe(low, seg=48).move(at=(0, -.072, 0)), "Sand"); a.add(solid.lathe(up, seg=48).move(at=(0, -.072, 0)), "Sand")
a.add(solid.cyl(.0009, .040, at=(0, -.072, .187), seg=8), "Sand")
plate = solid.lathe([(0, 0), (.058, 0), (.061, .004), (.058, .010), (.050, .014), (0, .014)], seg=64)
a.add(plate.move(at=(0, -.072, .104)), "Brass"); a.add(plate.move(rot=(180, 0, 0)).move(at=(0, -.072, .302)), "Brass")
post = solid.lathe([(0, 0), (.0045, 0), (.003, .02), (.0052, .08), (.0052, .10), (.003, .16), (.0045, .176), (0, .176)], seg=16)
a.add(post.around(5, r=.054).move(rot=(0, 0, 18)).move(at=(0, -.072, .115)), "Brass")
br = solid.clay(fine=.003).limb([(-.24, .0, .015, .024), (-.05, -.03, .024, .022), (.12, -.025, .022, .024), (.26, -.05, .035, .018)]).limb([(.10, -.02, .03, .013), (.19, .03, .07, .007)], join=.015).tufts((.004, .009), (.002, .004), (.02, .06), n=900, along=(1, 0, 0), spread=12, lift=.05)
a.add(br, "Bark")
a.texture({"Owl": [tex.layer(color=tex.ramp(n("fbm", .10, rough=.6) * .5 + n("fbm", .012, rough=.7, stretch=2, seed=2) * .6 - .05, ["#4b3522", "#8a6a45", "#c9ad80"]), rough=.8),
      tex.layer(color="#2e2015", rough=.85, mask=n("spots", .018, share=.45, seed=3).step(.45, .6) * .8), tex.layer(color="#e2d2b0", mask=tex.stamp((.036, -.09, .418), .062, "disc", soft=.012, dir=(0, 1, 0), both=True) * .75),
      tex.layer(color="#2b2118", rough=.35, mask=tex.mark("beak")), tex.layer(color="#3a2a1c", mask=tex.mark("niche")),
      tex.layer(color="#e08a16", rough=.03, mask=tex.mark("eye")), tex.layer(color="#050505", rough=.02, mask=tex.mark("eye") * tex.stamp((.036, -.092, .418), .021, "disc", dir=(0, 1, 0), both=True))],
   "Feather": [tex.layer(color=tex.ramp(tex.part() * .3 + n("fbm", .012, rough=.7) * .4 + .1, ["#5a4229", "#8f6f48", "#c9ad80"]), rough=.75), tex.layer(color="#33241a", mask=tex.mark("along").wave(.25).step(.55, .8) * .8), tex.layer(color="#e6d8b6", mask=tex.mark("across").step(.82, .97) * .6)],
   "Sand": tex.layer(color=tex.ramp(n("grit", .001), ["#c79a55", "#ecc983"]), rough=.95), "Brass": tex.like("brass", wear=.4), "Bark": tex.like("bark", scale=.3, moss=.3)}, size=2048).done()
material("Glass", like="glass")
render("pic", of="SM_HourglassOwl", light="product", size=[850, 1050], floor="#777169", camera={"turn": 20, "tilt": 8})
