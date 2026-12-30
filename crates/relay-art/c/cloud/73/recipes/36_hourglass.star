# An hourglass filled with tiny gears
a = Asset("SM_GearHourglass")
R = Rng("gears")
Z0, ZN, Z1 = .030, .125, .220
def rin(z):
    # the inside of the glass at height z
    t = abs(z - ZN) / (Z1 - ZN)
    s = min(1, max(0, t))
    bell = sin(pi / 2 * min(1, s * 1.55))
    return .0042 + .0338 * pow(bell, 1.7) * (1 if s < .80 else sqrt(max(.10, 1 - pow((s - .80) / .235, 2))))
zs = [Z0 + (Z1 - Z0) * k / 60 for k in range(61)]
glass = [(rin(z) + .0016, z) for z in zs] + [(rin(z), z) for z in reversed(zs)]
a.add(solid.lathe(glass + [glass[0]], seg=72), "Glass")
# two plates and three turned posts
def plate(z, up):
    s = 1 if up else -1
    p = [(0, 0), (.0560, 0), (.0585, .0025), (.0585, .0065), (.0550, .0100), (.0480, .0115), (.0465, .0150), (.0440, .0165), (0, .0165)]
    a.add(solid.lathe(p, seg=96), "Walnut", at=(0, 0, z), rot=(0, 0, 0) if up else (180, 0, 0))
plate(.0, True)
plate(.250, False)
for z in (.0195, .2305):
    a.lathe([(.0385, -.0040), (.0425, -.0040), (.0430, 0), (.0425, .0040), (.0385, .0040), (.0385, -.0040)], "Brass", at=(0, 0, z), seg=96)
for k in range(3):
    t = radians(120 * k + 30)
    post = [(0, 0), (.0062, 0), (.0062, .004), (.0040, .007), (.0052, .012), (.0060, .020), (.0044, .034), (.0034, .060), (.0040, .092), (.0066, .100), (.0066, .110), (.0066, .118)]
    full = post + [(r, .220 - z) for (r, z) in reversed(post[:-1])]
    a.add(solid.lathe(full, seg=48), "Walnut", at=(.0505 * cos(t), .0505 * sin(t), .015))
    a.add(solid.cyl(.0072, .004, seg=32, at=(.0505 * cos(t), .0505 * sin(t), .125)).bevel(.0008), "Brass")
# the gears: four kinds, 3 to 7 mm across
def g(teeth, mod, th, spokes):
    w = solid.gear(teeth, mod, th, hole=teeth * mod * .13)
    if spokes:
        for k in range(spokes):
            w = w.cut(solid.cyl(teeth * mod * .11, 1, seg=10, at=(teeth * mod * .27 * cos(2 * pi * k / spokes), teeth * mod * .27 * sin(2 * pi * k / spokes), 0)))
    return w
G = [g(12, .00030, .0009, 0), g(16, .00032, .0008, 4), g(20, .00032, .0007, 5), g(10, .00036, .0014, 0)]
G = [x.fewer(tris=n) for (x, n) in zip(G, [300, 420, 560, 260])]
MAT = ["Brass", "Steel", "Copper", "Brass"]
# they are poured, as plain discs of the same size, onto a dark core that fills what nobody sees
D = [solid.cyl(t * m / 2 + m, h, at=(0, 0, h / 2), seg=10) for (t, m, h) in [(12, .00030, .0009), (16, .00032, .0008), (20, .00032, .0007), (10, .00036, .0014)]]
def pour(n, cup, core, seed):
    a.add(core, "Core")
    for i, m in physics.pile(D, n=n, on=cup.add(core), wide=.040, seed=seed):
        a.add(G[i], MAT[i], m=m)
low = [Z0 + .0012 + .001 * k for k in range(46)]
pour(255, solid.lathe([(0, low[0])] + [(rin(z) - .0002, z) for z in low], wall=-.002, seg=48),
    solid.lathe([(0, Z0 + .001), (.024, Z0 + .001), (.022, Z0 + .005), (.012, Z0 + .011), (0, Z0 + .014)], seg=48), 5)
high = [ZN + .004 + .001 * k for k in range(66)]
pour(150, solid.lathe([(0, high[0])] + [(rin(z) - .0002, z) for z in high], wall=-.002, seg=48),
    solid.lathe([(0, ZN + .008)] + [(max(.0008, rin(z) - .0040), z) for z in [ZN + .009, ZN + .014, ZN + .020, ZN + .026]] + [(0, ZN + .024)], seg=48), 6)
# the thread of falling ones
for k in range(16):
    z = ZN - .002 - .044 * pow(k / 16, 1.4)
    i = [0, 3][k % 2]
    a.add(G[i], MAT[i], at=(R.uniform(-.0012, .0012), R.uniform(-.0012, .0012), z), rot=(R.uniform(0, 180), R.uniform(0, 180), 0))
a.texture(alike=True, mats={"Walnut": tex.like("mahogany", wear=.4, dirt=.4), "Brass": tex.like("brass", wear=.35, dirt=.35, age=.3), "Steel": tex.like("steel", wear=.3), "Copper": tex.like("copper", wear=.3, age=.2),
    "Core": tex.like("brass", color="#3a2c18", wear=0, dirt=.9)}, size=2048)
a.done()
material("Glass", like="glass")
render("hourglass", of="SM_GearHourglass", light="product", floor="#7d7a75", size=(800, 1000), camera=[{"name": "whole", "turn": 20, "tilt": 8}, {"name": "near", "turn": 20, "tilt": 18, "on": (0, 0, .058), "near": .036}])
