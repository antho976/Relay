# A snow globe with a volcano inside
a = Asset("SM_VolcanoGlobe")
R = Rng("globe")
CZ, RG = .098, .055
# foot: a turned base, walnut, with a brass plate and a band
a.lathe([(0, 0), (.054, 0), (.056, .003), (.055, .010), (.049, .016), (.046, .026), (.045, .036), (.047, .042), (.0465, .047), (.041, .050), (0, .050)], "Walnut", seg=128)
a.lathe([(.0445, .0275), (.0475, .028), (.0480, .0315), (.0475, .035), (.0445, .0355), (.0445, .0275)], "Brass", seg=128)
a.add(solid.sheet(rr(.040, .010, .002), [], .0012, rot=(90, 0, 0), bev=.0003).wrap(solid.cyl(.0525, .1, seg=128), way=(0, 1, 0)) if False else solid.sheet(rr(.030, .0085, .002), [], .0030, rot=(90, 0, 0), bev=.0004), "Brass", at=(0, -.0535, .0095))
a.add(solid.text("MT. FIDGET", size=.0030, t=.0006, font="serif", mid=True), "Iron", at=(0, -.0564, .0095), rot=(90, 0, 0))
# glass: a ball with a wall, open below into the base
gl = [(RG * cos(radians(t)), CZ + RG * sin(radians(t))) for t in range(-60, 90, 3)] + [(0, CZ + RG)]
inn = [(0, CZ + RG - .0018)] + [((RG - .0018) * cos(radians(t)), CZ + (RG - .0018) * sin(radians(t))) for t in range(87, -61, -3)]
a.add(solid.lathe(gl + inn + [gl[0]], seg=160), "Glass")
# water inside, so that it draws as a full globe
a.add(solid.lathe([(0, CZ - .046)] + [((RG - .0020) * cos(radians(t)), CZ + (RG - .0020) * sin(radians(t))) for t in range(-56, 90, 4)] + [(0, CZ + RG - .0020)], seg=128), "Water")
# the island and its volcano: a height by radius, with gullies, a crater, a shore
def hgt(x, y):
    r = hypot(x, y) / .046
    t = atan2(y, x)
    cone = .058 * pow(max(0, 1 - r * .98), 1.45)
    gul = 1 - .22 * pow(abs(sin(t * 6.5 + 2.2 * sin(r * 5) + .8)), 2) * min(1, r * 3) * (1 - r * .6)
    h = cone * gul
    rim = .030 * 1.0
    if r < .17:
        h = min(h, .058 * pow(1 - .17 * .98, 1.45) * .98 - .011 * (1 - pow(r / .17, 2)))
    return h
isl = solid.surface(lambda u, v: ((.0445 * v) * cos(2 * pi * u), (.0445 * v) * sin(2 * pi * u), hgt(.0445 * v * cos(2 * pi * u), .0445 * v * sin(2 * pi * u))), nu=220, nv=90, close_u=True)
Z = .0565
a.add(isl.thicken(-.0012), "Land", at=(0, 0, Z))
# lava: from a notch in the rim down three gullies, spreading at the shore
for (t0, wob, l, w) in [(-1.35, 2.1, .95, .0020), (-1.95, 5.0, .62, .0014), (-.55, 1.0, .70, .0015), (2.0, 3.0, .8, .0018)]:
    pts = []
    for k in range(34):
        r = .0070 + (.0445 * l - .0070) * k / 33
        t = t0 + .20 * sin(k * .33 + wob) * min(1, k / 8)
        x, y = r * cos(t), r * sin(t)
        pts.append((x, y, hgt(x, y) + Z + .0002))
    a.tube(path.spline(pts, 90), lambda u: w * (.75 + .65 * u) * (1 if u < .93 else .7), "Lava", seg=12)
a.lathe([(0, 0), (.0066, 0), (.0066, .0008), (0, .0014)], "Lava", at=(0, 0, Z + .0355), seg=48)
# what it throws up: a column of smoke that billows, sparks
sm = solid.clay(fine=.0004)
p = (0, 0, Z + .040)
for k in range(26):
    u = k / 25
    r = .0030 + .0105 * pow(u, .9)
    c = (R.gauss(0, .0025) * (1 + u * 2.4) + .006 * u, R.gauss(0, .0022) * (1 + u * 2.4), Z + .039 + .0400 * u)
    q = r * (1 if u < .75 else .8)
    top = .098 + sqrt(max(0, .0505 * .0505 - c[0] * c[0] - c[1] * c[1]))
    if c[2] + q > top:
        c = (c[0], c[1], top - q)
    sm = sm.ball(c, (q * R.uniform(.85, 1.1), q * R.uniform(.85, 1.1), q * R.uniform(.75, .95)), join=.0022)
    for j in range(3):
        d = vec.norm((R.uniform(-1, 1), R.uniform(-1, 1), R.uniform(-.6, .7)))
        sm = sm.ball(vec.add(c, vec.mul(d, q * .82)), q * R.uniform(.28, .44), join=.0010)
sm = sm.keep(solid.ball(.0525, at=(0, 0, .098), seg=96))
a.add(sm, "Smoke")
for k in range(46):
    d = vec.norm((R.gauss(0, 1), R.gauss(0, 1), R.uniform(.5, 2.2)))
    q = R.uniform(.004, .022)
    a.add(solid.ball(R.uniform(.00022, .00050), seg=8), "Lava", at=(d[0] * q, d[1] * q, Z + .037 + d[2] * q - 12 * q * q))
# a village that has not noticed: seven houses, palms, a jetty
for k in range(9):
    t = -2.55 + .245 * k + R.uniform(-.05, .05)
    r = .0375 + R.uniform(-.0022, .0016)
    x, y = r * cos(t), r * sin(t)
    if min([abs(t - q) for q in (-1.35, -1.95, -.55)]) < .10:
        continue
    m = xf((x, y, Z + hgt(x, y) - .0002), (0, 0, degrees(t) + 90 + R.uniform(-20, 20)))
    s = R.uniform(.85, 1.15)
    a.add(solid.box((.0036 * s, .0028 * s, .0024 * s), at=(0, 0, .0012 * s), bev=.0001, seg=1), "Wall", m=m)
    a.add(solid.sheet([(-.0019 * s, 0), (.0019 * s, 0), (0, .0017 * s)], [], .0042 * s, rot=(90, 0, 90), at=(-.0021 * s, 0, .0023 * s), bev=0), "Roof", m=m)
for k in range(15):
    t, r = R.uniform(0, 2 * pi), R.uniform(.034, .0425)
    x, y = r * cos(t), r * sin(t)
    b = (x, y, Z + hgt(x, y) - .0003)
    tip = (x + R.uniform(-.001, .001), y + R.uniform(-.001, .001), b[2] + R.uniform(.0040, .0062))
    a.tube([b, vec.add(vec.lerp(b, tip, .5), (.0003, 0, 0)), tip], .00022, "Trunk", seg=6)
    for j in range(7):
        g = 2 * pi * j / 7 + k
        e = (tip[0] + .0021 * cos(g), tip[1] + .0021 * sin(g), tip[2] - .0009)
        a.tube([tip, vec.add(vec.lerp(tip, e, .55), (0, 0, .0006)), e], lambda u: .00030 * (1 - .8 * u), "Palm", seg=5)
# ash for snow
for k in range(170):
    d = vec.norm((R.gauss(0, 1), R.gauss(0, 1), R.gauss(0, 1)))
    q = .0500 * pow(R.random(), .33)
    x, y, z = d[0] * q, d[1] * q, CZ + d[2] * q
    if z < Z + hgt(x, y) + .001:
        continue
    a.add(solid.box((.0009, .0008, .00012)), "Ash", at=(x, y, z), rot=(R.uniform(0, 180), R.uniform(0, 180), 0))
hot = tex.ramp(tex.noise("fbm", .004, rough=.6, warp=.5), ["#7a1504", "#ff5a10", "#ffc24a"])
a.texture({"Lava": tex.layer(color="#2a1410", rough=.8, glow=tex.ramp(tex.noise("fbm", .0035, rough=.6), ["#120200", "#7a1402", "#e03c06", "#ff7a1c"])), "Walnut": tex.like("walnut", wear=.35, dirt=.3), "Brass": tex.like("brass", wear=.4, dirt=.4), "Iron": tex.layer(color="#1b130c", rough=.6),
    "Land": [tex.layer(color=tex.ramp(tex.axis("z") * 22 - 1.22 + tex.noise("fbm", .01, rough=.7) * .35, ["#c9b27a", "#5d7440", "#4a4a38", "#3a322c", "#2a2322"]), rough=.9, height=tex.noise("fbm", .003, rough=.7) * .0001), tex.layer(color="#1c1715", mask=tex.cavity(.002) * .6)],
    "Smoke": [tex.layer(color=tex.ramp(tex.axis("z") * 24 - 2.3, ["#5a4238", "#8d857e", "#cfcac2"]), rough=1)],
    "Wall": tex.layer(color="#eee6d2", rough=.8), "Roof": tex.layer(color="#a5402a", rough=.8), "Trunk": tex.layer(color="#6b4d30", rough=.9), "Palm": tex.layer(color="#3f7a35", rough=.7), "Ash": tex.layer(color="#f2f0ea", rough=.8)}, size=2048)
a.done(tris=40000)
material("Glass", like="glass")
material("Water", glass=1, ior=1.05, color="#eef7f6", depth=.5)
render("volcano", of="SM_VolcanoGlobe", light="product", floor="#7d7a75", size=(900, 1000), camera=[{"name": "whole", "turn": 10, "tilt": 10}, {"name": "near", "turn": 6, "tilt": 14, "on": (0, 0, .085), "near": .034}])
