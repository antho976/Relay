# A diving helmet used as a flower pot
a = Asset("SM_DivingPot")
R = Rng("pot")
# the bonnet: a copper ball, open on top where the crown was sawn off, on its corselet
prof = [(.118, .140), (.121, .150), (.121, .165), (.128, .176)] + [(.150 * cos(radians(t)), .270 + .150 * sin(radians(t))) for t in range(-34, 50, 6)] + [(.0985, .384), (.099, .389), (.096, .390)] 
inner = [(.0935, .385)] + [(.1455 * cos(radians(t)), .270 + .1455 * sin(radians(t))) for t in range(50, -36, -6)] + [(.115, .176), (.114, .140)]
shell = solid.lathe(prof + inner + [prof[0]], seg=128)
# ports: front, both sides, and a small one above
PORTS = [(0, 0, .046), (90, 0, .040), (-90, 0, .040), (0, 47, .030)]
def pf(turn, up):
    # a frame on the ball: z out of it
    d = (sin(radians(turn)) * cos(radians(up)), -cos(radians(turn)) * cos(radians(up)), sin(radians(up)))
    return (d, xf((0, 0, .270), (90 - up, 0, turn)))
for (t, u, r) in PORTS:
    (d, m) = pf(t, u)
    c = solid.cyl(r, .12, seg=64, at=(0, 0, .15))
    shell = shell.cut(c.move(rot=(90 - u, 0, t), at=(0, 0, .270)))
shell = shell.dense(.012).dents(size=.045, deep=.0022, share=.35, seed=4).push(tex.noise("fbm", .02, rough=.6) * .0006 - .0003)
a.add(shell, "Copper")
for (n, (t, u, r)) in enumerate(PORTS):
    (d, m) = pf(t, u)
    z0 = sqrt(.150 * .150 - (r + .012) * (r + .012)) - .006
    ringp = [(r - .004, z0), (r + .014, z0), (r + .014, .150), (r + .010, .158), (r + .009, .166), (r + .001, .168), (r - .002, .162), (r - .004, .158), (r - .004, z0)]
    a.add(solid.lathe(ringp, seg=96), "Brass", m=m)
    a.add(solid.cyl(r - .001, .004, seg=64, at=(0, 0, .152)), "Glass", m=m)
    for k in range(8):
        h = 22.5 + 45 * k
        a.add(solid.bolt(.0028, .010, head="hex").fewer(tris=1000).move(rot=(180, 0, 0)).move(at=((r + .0118) * cos(radians(h)), (r + .0118) * sin(radians(h)), .1505)), "Brass", m=m)
    if n in (1, 2, 3):
        q = r * .33
        for k in (-1, 0, 1):
            w = sqrt(r * r - (k * q) * (k * q))
            a.tube([(k * q, -w, .164), (k * q, -w * .6, .171), (k * q, w * .6, .171), (k * q, w, .164)], .0024, "Brass", seg=10, m=m) if False else a.add(solid.tube([(k * q, -w, .163), (k * q, -w * .6, .172), (k * q, w * .6, .172), (k * q, w, .163)], .0024, seg=10, bend=.004), "Brass", m=m)
        for k in (-1, 1):
            w = sqrt(r * r - (k * q) * (k * q))
            a.add(solid.tube([(-w, k * q, .163), (-w * .6, k * q, .170), (w * .6, k * q, .170), (w, k * q, .163)], .0022, seg=10, bend=.004), "Brass", m=m)
# front port has its window swung open on a hinge, a wing nut on its rim: the plant looks out
# neck ring and corselet
a.lathe([(.112, .128), (.140, .128), (.143, .131), (.143, .140), (.139, .144), (.124, .146), (.118, .150), (.112, .150), (.112, .128)], "Brass", seg=128)
for k in range(12):
    t = radians(30 * k + 15)
    a.add(solid.bolt(.004, .012, head="hex").move(rot=(180, 0, 0)), "Brass", at=(.1335 * cos(t), .1335 * sin(t), .1435))
def cors(u, v):
    t = 2 * pi * u
    rx, ry = .125 + .085 * pow(v, .8), .125 + .035 * pow(v, .8)
    e = pow(v, 2)
    z = .134 - .030 * v - .085 * v * v + .030 * e * cos(2 * t) * -1
    return (rx * cos(t), ry * sin(t), z)
cs = solid.surface(cors, nu=128, nv=26, close_u=True).thicken(.003)
a.add(cs.dense(.01).dents(size=.04, deep=.0016, share=.3, seed=8), "Copper")
rim = [cors(k / 72, .965) for k in range(72)]
a.tube([(p[0], p[1], p[2] + .001) for p in rim], .0055, "Brass", seg=14, closed=True)
for k in range(12):
    p = cors(k / 12 + .04, .86)
    a.add(solid.cyl(.0055, .016, seg=24).bevel(.001), "Brass", at=(p[0], p[1], p[2] + .005))
    a.add(solid.box((.022, .0045, .008), bev=.0015, seg=2), "Brass", at=(p[0], p[1], p[2] + .012), rot=(0, 0, R.uniform(0, 180)))
# air elbow behind, a cock at the side
a.add(solid.tube(path.round([(0, .135, .30), (0, .185, .32), (0, .200, .37)], .02), .013, seg=32).thicken(.0022) if False else solid.tube(path.round([(0, .135, .30), (0, .185, .32), (0, .200, .37)], .02), .013, seg=32), "Brass")
a.add(solid.nut(.021, .014, sides=6), "Brass", at=(0, .195, .352), rot=(-17, 0, 0))
a.tube(path.round([(-.10, -.09, .235), (-.13, -.115, .230), (-.135, -.12, .205)], .01), .0075, "Brass", seg=24)
a.add(solid.box((.028, .005, .008), bev=.002, seg=2), "Brass", at=(-.131, -.117, .243), rot=(0, 0, 40))
# earth, and what grows in it
soil = solid.lathe([(0, .372), (.05, .374), (.092, .368), (.100, .360), (.100, .34), (0, .34)], seg=72).dense(.006).push(tex.noise("fbm", .03, rough=.7) * .012 - .004)
a.add(soil, "Soil")
def leaf(l, w, fold):
    # a leaf that starts at the origin and goes along +y, arched
    def f(u, v):
        s = sin(pi * pow(v, .75)) * w * (1 - .15 * v)
        x = (u - .5) * 2 * s
        return (x, v * l, -.9 * l * v * v * .45 + fold * abs(x) + .0012 * sin(v * 40) * abs(u - .5) * 2)
    return solid.surface(f, nu=4, nv=10).thicken(.0006)
LEAVES = [leaf(.060, .017, .45), leaf(.075, .021, .3), leaf(.050, .016, .6)]
def petal(l, w, cup):
    def f(u, v):
        s = w * pow(sin(pi * min(1, .12 + v * .80)), .7)
        x = (u - .5) * 2 * s
        return (x, l * v * cos(cup * v), l * v * sin(cup * v) * .9 + 1.8 * x * x / w * .35)
    return solid.surface(f, nu=4, nv=6).thicken(.0005)
stems = [((0, 0), (.02, -.02, .62), .0045, 1.0), ((.03, .03), (.10, .03, .55), .0036, .8), ((-.03, .02), (-.11, .0, .57), .0038, .85), ((.01, .05), (.02, .12, .53), .0034, .7), ((-.02, -.04), (-.05, -.10, .50), .0032, .65), ((.05, -.03), (.10, -.09, .49), .003, .6)]
for (n, (b, t, r, k)) in enumerate(stems):
    line = path.spline([(b[0], b[1], .365), (b[0] * 1.3 + t[0] * .1, b[1] * 1.3 + t[1] * .1, .43), (t[0] * .75, t[1] * .75, t[2] - .06), t], 24)
    a.tube(line, lambda u: r * (1 - .45 * u), "Stem", seg=12)
    # leaves up the stem
    for j in range(6):
        p = line[3 + j * 3]
        turn = j * 137 + n * 50
        a.add(LEAVES[(j + n) % 3], "Leaf", at=p, rot=(R.uniform(18, 48), 0, turn))
    # flower: a head that looks up and outward
    tilt = (degrees(atan2(hypot(t[0], t[1]), .12)))
    turn = degrees(atan2(t[1], t[0])) + 90
    fm = xf(t, (min(62, tilt), 0, turn))
    for (cnt, l, w, cup, z, off) in [(9, .040 * k, .0125 * k, .20, 0, 0), (9, .034 * k, .0115 * k, .55, .001, 20), (7, .024 * k, .0095 * k, .95, .002, 8)]:
        P = petal(l, w, cup)
        for j in range(cnt):
            a.add(P.move(at=(0, .004 * k, z)).move(rot=(R.uniform(-5, 5), 0, off + 360 * j / cnt)), "Petal", m=fm)
    a.add(solid.ball((.0095 * k, .0095 * k, .006 * k), at=(0, 0, .003 * k), seg=32).dense(.0015).push(tex.noise("cells", .002) * -.0009).fewer(tris=700), "Heart", m=fm)
# a creeper that comes out of the front window
line = path.spline([(0, -.05, .33), (.004, -.12, .29), (.010, -.168, .262), (.018, -.185, .225), (.034, -.178, .175), (.040, -.185, .13), (.058, -.200, .085), (.075, -.212, .055)], 40)
a.tube(line, lambda u: .0026 * (1 - .6 * u), "Stem", seg=10)
for j in range(14):
    p = line[12 + j * 2]
    a.add(LEAVES[j % 3].move(scale=.62 - .018 * j), "Leaf", at=p, rot=(R.uniform(-30, 5), R.uniform(-20, 20), 180 + (55 if j % 2 else -55) + R.uniform(-15, 15)))
a.texture(alike=True, mats={"Copper": tex.like("copper", wear=.5, dirt=.5, age=.7, rust=.45), "Brass": tex.like("brass", wear=.55, dirt=.55, age=.5), "Soil": tex.like("soil"),
    "Stem": tex.like("leaf", color="#5d7a34"), "Leaf": tex.like("leaf", kind="summer"),
    "Petal": [tex.layer(color="#e36a2c", rough=.55), tex.layer(color="#f7c65a", mask=tex.noise("fibres", .01) * .5)], "Heart": tex.layer(color="#4a2513", rough=.8)}, size=2048)
a.done(tris=70000)
material("Glass", like="glass")
render("diver", of="SM_DivingPot", light="product", floor="#7d7a75", size=(900, 1000), camera=[{"name": "whole", "turn": -26, "tilt": 10}, {"name": "near", "turn": -10, "tilt": 8, "on": (0, -.1, .28), "near": .11}])
