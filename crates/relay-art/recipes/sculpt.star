# Props made to be seen close, as Blender's would be: sculpted, marked where they were worked, and baked. Compare docs/ART.md, "Sculpting".

a = Asset("SM_Block")
a.add(solid.box((1, .5, .5)).weather("stone", age=.6, seed=5), "Stone")
a.texture({"Stone": tex.like("limestone", seed=1, age=.75, moss=.5)}).done()

a = Asset("SM_Slab")
a.add(solid.box((.8, .8, .2)).weather("stone", age=.5, seed=8), "Stone")
a.texture({"Stone": tex.like("limestone", seed=2)}).done()

# An altar's top, hallowed with five crosses cut in it, its upper side at z = 0.
top = solid.box((1, 2.44, .14), at=(0, 0, -.07)).weather("stone", age=.45, seed=21)
cut = tex.max(*[tex.stamp((x, y, 0), .09, "cross", up=(0, 1, 0), soft=.004) for x, y in [(0, 0), (-.34, -1.02), (.34, -1.02), (-.34, 1.02), (.34, 1.02)]])
a = Asset("SM_Mensa")
a.add(top.push(-.0045 * cut, low=cut), "Stone")
a.texture({"Stone": tex.like("limestone", seed=3)}).done()


def candle(at, h, r, seed):
    """Burnt down unevenly, run over at its lowest side, standing in what ran down."""
    x, y = at
    body = solid.lathe([(0, 0), (r * 1.04, 0), (r, h * .3), (r * .985, h - .003), (r * .93, h), (r * .82, h - .003), (r * .74, h - .012), (r * .4, h - .016), (0, h - .017)], seg=96)
    way = 2.4 * seed
    lip = solid.ball((r * .5, r * .5, .011), at=(r * math.cos(way), r * math.sin(way), h), seg=48)
    wave = (tex.noise("smooth", r * .9, seed=seed) - .5) * tex.axis("z").step(h - .02, h) * .004
    return body.cut(lip).push(wave).worn(.0016, seed=seed).drips(n=16, r=r * .14, long=.75, pool=r * .75, seed=seed).push((tex.noise("fbm", .012, seed=seed + 5) - .5) * .0007).move(at=(x, y, 0))


a = Asset("SM_Candles")
for i, (at, h, r) in enumerate([((0, 0), .205, .031), ((.092, .05), .118, .034), ((.03, -.088), .072, .037)]):
    a.add(candle(at, h, r, i + 1), "Wax")
    wick = [(at[0] + .0045 * (k / 10) * (k / 10), at[1] + .002 * k / 10, h - .021 + .0018 * k) for k in range(11)]
    a.add(solid.tube(wick, lambda t: .0014 - .0005 * t, seg=20).push(tex.axis("z").wave(.003) * .0003 + tex.noise("fbm", .002, seed=i) * .0002), "Wick")
a.texture({"Wax": tex.like("wax"), "Wick": tex.layer(color=tex.ramp(tex.noise("fbm", .003), ["#0d0a08", "#2b2320"]), rough=.95)}).done()


def ring(n, at):
    """A round of n points, at(cos, sin) giving each."""
    return [at(math.cos(2 * math.pi * i / n), math.sin(2 * math.pi * i / n)) for i in range(n)]


def along(x, points):
    """Between points (x, y), straight."""
    for (a, p), (b, q) in zip(points, points[1:]):
        if x <= b:
            return p + (q - p) * (x - a) / (b - a)
    return points[-1][1]


# A sword, its origin in the middle of the grip, the blade up +Z, its flats facing Y.
def section(z, w, t, full):
    """Two edges, hollow down the middle where `full` is over 0."""
    half = [(1, .06), (.9, .45), (.62, .82), (.40, 1), (.30, 1 - full), (0, 1 - full * 1.12)]
    right = [(w * u, t * v, z) for u, v in half]
    up = right + [(-x, y, z) for x, y, z in right[-2::-1]]
    return up + [(x, -y, z) for x, y, z in up[::-1]]


blade = solid.loft([section(.112 + t * .88, along(t, [(0, .027), (.31, .0265), (.63, .024), (.83, .0198), (.94, .0125), (.985, .0055), (1, .0009)]),
                            along(t, [(0, .0037), (.63, .0031), (.94, .0019), (1, .0006)]), .55 * along(t, [(0, 1), (.58, 1), (.68, 0), (1, 0)])) for t in [k / 48 for k in range(49)]])
sq = lambda c, p: math.copysign(math.pow(abs(c), p), c)
guard = solid.loft([ring(48, lambda c, s: (x, sq(c, .55) * w, .112 + .010 * math.pow(abs(x) / .112, 2.2) + sq(s, .55) * w * .93))
                    for x, w in [(sgn * x, w) for sgn, some in ((-1, 1), (1, -1)) for x, w in [(.112, .0085), (.109, .0115), (.105, .0118), (.098, .0095), (.092, .0099), (.089, .0082), (.067, .0070), (.03, .0088), (.019, .0122), (.012, .0150), (0, .0150)][::some]]])
core = solid.lathe([(0, -.099), (.0126, -.099), (.0146, -.04), (.0156, .02), (.0141, .1), (0, .1)], seg=64)
cord = solid.tube([(.0135 * math.cos(.25 * k), .0130 * math.sin(.25 * k), -.092 + k * .185 / 720) for k in range(721)], .0034, seg=12)
wheel = solid.lathe([(0, -.0085), (.006, -.0085), (.0095, -.0080), (.0110, -.0098), (.0125, -.0128), (.0150, -.0136), (.0195, -.0132), (.0228, -.0108), (.0252, -.0070), (.0260, 0),
                     (.0252, .0070), (.0228, .0108), (.0195, .0132), (.0150, .0136), (.0125, .0128), (.0110, .0098), (.0095, .0080), (.006, .0085), (0, .0085)], seg=96)
peen = solid.lathe([(0, -.0085), (.0045, -.008), (.0066, -.004), (.0058, .002), (0, .003)], seg=40)

s = Asset("SM_Sword")
s.add(blade.weather("metal", age=.5, seed=3), "Blade")
s.add(guard.worn(.002, uneven=.2).weather("metal", age=.8, seed=4), "Iron")
s.add(core.join(cord).worn(.0015, seed=2).push((tex.noise("fbm", .012, seed=9) - .5) * .0007), "Leather")
s.add(wheel.worn(.002, uneven=.2).weather("metal", age=.8, seed=5), "Iron", at=(0, 0, -.1235), rot=(90, 0, 0))
s.add(peen.weather("metal", age=.6, seed=6), "Iron", at=(0, 0, -.1475))
s.texture({"Blade": tex.like("steel", wear=.6, age=.6, rust=.25), "Iron": tex.like("iron", wear=.7, rust=.25), "Leather": tex.like("leather", color="#3a2114", wear=.35, scale=.5)}, size=4096).done()


# ---- three things more, each of another stuff
# A bench out of a chapel, its seat snapped at one end and a leg split.
b = Asset("SM_Bench")
plank = lambda size, seed, **o: solid.box(size).weather("wood", age=.75, seed=seed, **o)
b.add(plank((1.7, .17, .045), 1).snap((.62, 0, 0), (1, .25, .1), grain="x", rough=.07, seed=3), "Oak", at=(0, -.092, .45), rot=(0, 1.5, 0))
b.add(plank((1.7, .17, .045), 2), "Oak", at=(0, .092, .452))
b.add(plank((1.45, .035, .09), 4), "Oak", at=(0, 0, .372))
for x, k in ((-.66, 5), (.66, 6)):
    leg = solid.box((.05, .34, .425)).cut(solid.box((.2, .16, .2), at=(0, 0, -.2125)))
    b.add(leg.weather("wood", age=.8, seed=k, grain="z"), "Oak", at=(x, 0, .2125), rot=(0, 3 if x > 0 else -2, 0))
b.texture({"Oak": tex.like("wood", kind="weathered", age=.4, wear=.5)}).done()


# An iron door: a sheet on a frame, straps with rivets, a ring, all of it rusted.
d = Asset("SM_IronDoor")
d.add(solid.box((.92, .012, 1.96), at=(0, 0, .98)).push((tex.noise("smooth", .55, seed=4) - .5) * .02).weather("metal", age=.9, seed=11, scale=1.6), "Iron")
frame = solid.box((1, .04, 2.04), at=(0, 0, .98)).cut(solid.box((.84, .2, 1.86), at=(0, 0, .98)))
d.add(frame.weather("metal", age=.8, seed=12), "Iron")
for i, z in enumerate((.32, .98, 1.64)):
    strap = solid.box((.94, .012, .085), at=(0, -.024, z))
    for k in range(6):
        strap = strap.join(solid.ball((.017, .011, .017), at=(-.4 + .16 * k, -.030, z)))
    d.add(strap.weather("metal", age=.85, seed=20 + i), "Iron")
d.add(solid.cyl(.05, .014, rot=(90, 0, 0), at=(.34, -.020, 1.14), seg=64).join(solid.ball(.02, at=(.34, -.034, 1.17))).weather("metal", age=.8, seed=31), "Iron")
d.add(solid.tube([(.34 + .055 * x, -.044 - .012 * (1 - z), 1.115 + .055 * z) for x, z in ring(48, lambda c, s: (c, s))], .0075, seg=24, closed=True).weather("metal", age=.7, seed=32), "Iron")
d.texture({"Iron": tex.like("iron", rust=.75, age=.8, wear=.5)}).done()


# A clay pot, cracked, its lip knocked off on one side.
p = Asset("SM_Pot")
prof = [(0, 0), (.085, 0), (.1, .012), (.135, .07), (.158, .15), (.155, .22), (.125, .285), (.098, .315), (.092, .335), (.108, .362), (.112, .372), (.106, .378),
        (.092, .372), (.080, .338), (.086, .312), (.115, .28), (.143, .218), (.146, .15), (.123, .074), (.09, .024), (0, .02)]
pot = solid.lathe(prof, seg=128).push((tex.axis("z").wave(.011) - .5) * .0012 + (tex.noise("smooth", .2, seed=2) - .5) * .008)
pot = pot.snap((-.02, -.075, .345), (-.35, -1, .75), rough=.012, seed=8).weather("clay", age=.7, seed=6)
p.add(pot, "Clay")
p.texture({"Clay": tex.like("clay", age=.6, wear=.6)}).done()
