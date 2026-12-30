# 97. A bulb split open with a storm in it.
n = tex.noise
rng = Rng("storm")
def bulb(k):   # one skin of the bulb, scaled, a third cut away to the front
    pr = path.spline([(.004, 0, 0), (.050, 0, .004), (.098, 0, .050), (.105, 0, .095), (.075, 0, .150), (.034, 0, .195), (.016, 0, .235), (.010, 0, .285)], 60)
    return [(p[0] * k, (p[2] - .09) * (.55 + .45 * k) + .09) for p in pr]
a = Asset("SM_BulbStorm")
for i, (k, t, w) in enumerate([(1.0, .0014, 62), (.955, .0045, 52), (.86, .0045, 42), (.765, .0045, 34)]):
    pr = bulb(k)
    m = len(pr) - 1
    def f(u, v, pr=pr, m=m, w=w, k=k, i=i):
        x = v * m
        j = min(int(x), m - 1)
        r = pr[j][0] + (pr[j + 1][0] - pr[j][0]) * (x - j)
        z = pr[j][1] + (pr[j + 1][1] - pr[j][1]) * (x - j)
        lip = sin(pi * min(max((v - .08) / .80, 0), 1))            # how wide the split is at this height
        half = w * lip + 1.0
        q = -90 + half + (360 - 2 * half) * u
        edge = min(u, 1 - u) * (360 - 2 * half)
        roll = pow(max(1 - edge / 26.0, 0), 2) * .018 * lip * (1 + .4 * i)       # the lips curl outward
        r2 = r + roll + .0016 * sin(q * .35 + i) * (1 if i == 0 else 0)
        return (r2 * cos(radians(q)), r2 * sin(radians(q)), z)
    a.add(solid.surface(f, nu=110, nv=56).thicken(t), "Skin" if i == 0 else "Flesh")
# base plate and roots
a.add(solid.lathe([(0, -.012), (.030, -.010), (.044, .0), (.040, .008), (0, .010)], seg=40).rough(.003, .012), "Plate")
for i in range(46):
    q = i * 2.4
    r = .012 + .026 * rng.random()
    L = rng.uniform(.05, .11)
    a.add(solid.tube(path.spline([(r * cos(q), r * sin(q), -.006), (r * 1.5 * cos(q), r * 1.5 * sin(q), -.03), ((r + L * .6) * cos(q + .3), (r + L * .6) * sin(q + .3), -.042), ((r + L) * cos(q + .5), (r + L) * sin(q + .5), -.046)], 12), lambda t: .0019 * (1 - .75 * t), seg=6), "Rootlet")
# the green shoot
for i in range(4):
    g = i * 90 + 30
    a.add(solid.surface(lambda u, v: (.014 * (2 * v - 1) * sin(pi * (.25 + .75 * u)), .006 + .040 * u * u, .13 * u), nu=14, nv=6).thicken(.0012), "Shoot", at=(0, 0, .245), rot=(0, 0, g))
# the storm: cloud of clay billows, a funnel, lightning, sea with waves
cl = solid.clay(fine=.0014)
for i in range(60):
    q = rng.uniform(0, 6.283)
    r = .045 * sqrt(rng.random())
    z = .112 + rng.uniform(-.006, .022) + .010 * (1 - r / .045)
    s = rng.uniform(.010, .017)
    cl = cl.ball((r * cos(q), r * sin(q), z), (s, s, s * .85), join=.002)
for i in range(150):
    q = rng.uniform(0, 6.283); r = .055 * sqrt(rng.random())
    s = rng.uniform(.004, .008)
    cl = cl.ball((r * cos(q), r * sin(q), .108 + rng.uniform(-.010, .034) * (1 - r / .07)), s, join=.0012)
fun = [(.004 * sin(i * .9), .004 * cos(i * .9) - .006, .100 - i * .0085, .013 * pow(.80, i) + .0014) for i in range(8)]
cl = cl.limb(fun, join=.008, strands=5, deep=.001)
a.add(cl, "Cloud")
def bolt(p, d, L, w, depth):
    out, pts = [], [p]
    for i in range(6):
        p = (p[0] + d[0] * L / 6 + rng.uniform(-.0035, .0035), p[1] + d[1] * L / 6 + rng.uniform(-.0035, .0035), p[2] + d[2] * L / 6)
        pts.append(p)
    out.append(solid.tube(pts, lambda t: w * (1 - .6 * t), seg=6))
    if depth:
        for j in (2, 4): out += bolt(pts[j], (rng.uniform(-.7, .7), rng.uniform(-.7, .1), -.7), L * .45, w * .55, 0)
    return out
for x, y in [(.030, -.022), (-.028, -.026), (.006, -.040)]:
    for b in bolt((x, y, .104), (rng.uniform(-.2, .2), 0, -1), .066, .0010, 1): a.add(b, "Bolt")
sea = solid.surface(lambda u, v: (.068 * u * cos(2 * pi * v), .068 * u * sin(2 * pi * v), .036 + .0040 * sin(26 * u * cos(2 * pi * v) + 5 * sin(9 * u * sin(2 * pi * v))) + .0022 * sin(60 * u * sin(2 * pi * v) + 8 * u)), nu=60, nv=90, close_u=False)
a.add(sea, "Sea")
a.texture({"Skin": [tex.layer(color=tex.ramp(n("fbm", .05, rough=.65) * .5 + n("fibres", .006) * .5, ["#7a3f1c", "#b8713a", "#dca866"]), rough=.32), tex.layer(color="#5a2a12", mask=tex.line([(0, 0, 0), (0, 0, .3)], "side").wave(.012).step(.92, 1) * .5)],
   "Flesh": [tex.layer(color=tex.ramp(tex.axis("z").step(.0, .24) + (n("fbm", .02) - .5) * .2, ["#f3efdc", "#eef0cf", "#a9c46a"]), rough=.25), tex.layer(color="#c9b8c9", mask=n("veins", .02).step(.85, .97) * .4)],
   "Plate": tex.like("bark", scale=.2), "Rootlet": tex.layer(color="#d8c8a4", rough=.7), "Shoot": tex.layer(color=tex.ramp(tex.axis("z").step(.25, .36), ["#d6e09a", "#4d8a2c"]), rough=.4),
   "Cloud": [tex.layer(color=tex.ramp(tex.axis("z").step(.09, .145) + (n("fbm", .02) - .5) * .3, ["#2d333d", "#66707d", "#c9ced4"]), rough=.95), tex.layer(color="#7d8ca0", glow="#3d5aa0", mask=n("fbm", .03, seed=5).step(.6, .75) * .4)],
   "Sea": [tex.layer(color=tex.ramp(n("fbm", .02), ["#0f2f3d", "#1f5a68"]), rough=.08), tex.layer(color="#dfe9ea", rough=.5, mask=tex.raised(.012, .0016) * n("fbm", .006, rough=.7).step(.4, .6))]}, size=2048).done()
material("Bolt", glow="#cfe0ff", power=30); material("Flesh", soft=.004)
render("pic", of="SM_BulbStorm", light="product", size=[850, 1050], floor="#5c5a55", camera={"turn": 6, "tilt": 8}, bloom=.3)
