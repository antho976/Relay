# ---- a mammoth
c = solid.clay()
c = c.limb([(0, 1.45, 1.75, .55), (0, .9, 1.95, .8), (0, 0, 2.05, .92), (0, -.7, 2.2, .85), (0, -1.35, 2.5, .55)])
c = c.ball((0, -.55, 2.75), (.5, .6, .55), join=.4).ball((0, -1.5, 2.75), (.45, .5, .6), join=.2).ball((0, -1.5, 3.12), (.3, .32, .3), join=.2)
for x in (-.48, .48):
    c = c.limb([(x, -.75, 1.9, .42), (x, -.8, 1.1, .3), (x, -.8, .5, .26), (x, -.82, .02, .33)], join=.15)
    c = c.limb([(x, 1.2, 1.8, .48), (x, 1.1, 1.1, .32), (x, 1.25, .55, .25), (x, 1.2, .02, .32)], join=.15)
    c = c.ball((x * .95, -1.25, 2.6), (.08, .22, .26), join=.05)
c = c.limb([(0, -1.85, 2.45, .3), (0, -2.12, 1.9, .22), (0, -2.2, 1.3, .16), (0, -2.15, .8, .12), (0, -1.95, .5, .1), (0, -1.75, .52, .08)], join=.12)
material("Hide", color="#3a2213", rough=.9)
material("Ivory", color="#d9c8a0", rough=.35)
m = Asset("SM_Mammoth")
m.add(c.fewer(16000), "Hide")
for x in (-1, 1):
    m.add(solid.tube(path.spline([(.24 * x, -1.85, 2.05), (.5 * x, -2.2, 1.45), (.72 * x, -2.8, 1.1), (.62 * x, -3.35, 1.35), (.3 * x, -3.5, 1.8)], 20), lambda t: .085 - .074 * t), "Ivory")
head = tex.toward((0, -2.0, 0), (0, -1.0, 0))
low = tex.toward((0, 0, 2.7), (0, 0, 1.4))
feet = tex.toward((0, 0, .2), (0, 0, .8))
m.add(c.comb("fur", length=.05 + (.13 + .5 * low * head) * feet, tris=60000, color="#5a3418", tip="#8a5a30", clump=.6, uneven=.35, fall=.6, seed=3), "Fur")
m.done()

# ---- a rug: a pile with a border of another colour, and a fringe
r = Asset("SM_Rug")
base = solid.box((1.8, 1.1, .008)).move((0, 0, .004))
r.add(base, "Weave")
edge = tex.toward((.72, 0, 0), (.74, 0, 0)) + tex.toward((-.72, 0, 0), (-.74, 0, 0)) + tex.toward((0, .37, 0), (0, .39, 0)) + tex.toward((0, -.37, 0), (0, -.39, 0))
r.add(base.comb("wool", .014, how="shells", side="top", curl=0, clump=.2, color="#7d1f1c", other="#d9c39a", mix=edge, tris=60000), "Pile")
for x in (-1, 1):
    r.add(solid.box((.004, 1.08, .004)).move((x * .9, 0, .005)).comb("hair", .07, how="strands", n=700, lock=.012, side=(x, 0, 0), way=(x, 0, 0), lift=88, fall=.35, frizz=.03, clump=.55, wide=.0018, color="#d9c39a", tris=30000), "Fringe")
r.done()

# ---- a helmet with a crest
h = Asset("SM_Helmet")
dome = solid.lathe([(.108, 0), (.115, .05), (.113, .1), (.095, .16), (.06, .195), (0, .21)], seg=64)
h.add(dome, "Bronze")
arc = path.spline([(0, -.118, .1), (0, -.1, .175), (0, -.04, .222), (0, .03, .225), (0, .09, .19), (0, .125, .12), (0, .135, .04)], 40)
h.add(solid.tube(arc, .009), "Brass")
# Horsehair stands up out of a ribbon that follows the ridge.
def ribbon(u, v):
    k = v * (len(arc) - 1); i = min(int(k), len(arc) - 2); f = k - i; a, b = arc[i], arc[i + 1]
    return ((u - .5) * .016, a[1] + (b[1] - a[1]) * f, a[2] + (b[2] - a[2]) * f)
h.add(solid.surface(ribbon, 4, 60).comb("bristle", .085, n=6500, wide=.0011, lock=.007, clump=-.1, lift=84, stiff=.97, uneven=.06, way=(0, .6, .2), color="#9c1512", root="#4a0806", tip="#d23a24", tris=60000), "Crest")
h.done()

# ---- a brush
b = Asset("SM_Brush")
b.add(solid.box((.22, .055, .022), bev=.009).move((0, 0, .046)), "Oak")
b.add(solid.cyl(.0026, .003).comb("bristle", .036, n=36, side="bottom", clump=-.6, lock=.02, wide=.0006, color="#d3b67c", tris=1300).array((14, 4, 1), step=(.0135, .0125, 1)).move((-.088, -.01875, .036)), "Bristle")
b.done()
