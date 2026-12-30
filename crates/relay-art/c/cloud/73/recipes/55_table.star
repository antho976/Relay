# A table held up by a stack of teacups
a = Asset("SM_TeacupTable")
R = Rng("cups")
def cup(r, h, th):
    # a cup, its foot on z 0, its handle to +x
    o = [(0, .004 * h / .06), (r * .42, .004 * h / .06), (r * .44, 0), (r * .50, 0), (r * .50, .006 * h / .06), (r * .62, h * .16), (r * .82, h * .42), (r * .93, h * .74), (r * 1.0, h)]
    i = [(r * 1.0 - th, h * 1.004), (r * .93 - th, h * .74), (r * .82 - th, h * .43), (r * .62 - th, h * .19), (r * .42, h * .115), (0, h * .10)]
    s = solid.lathe(o + i, seg=72)
    p = path.spline([(r * .90, 0, h * .80), (r * 1.22, 0, h * .92), (r * 1.46, 0, h * .74), (r * 1.34, 0, h * .44), (r * .98, 0, h * .30), (r * .74, 0, h * .30)], 22)
    return s.join(solid.sweep("round", p, size=(r * .10, r * .16), seg=12))
def saucer(r):
    return solid.lathe([(0, .004), (r * .36, .004), (r * .38, 0), (r * .43, 0), (r * .43, .004), (r * .75, .010), (r, .020), (r * .995, .0225), (r * .74, .0135), (r * .40, .0080), (r * .30, .0085), (0, .0085)], seg=80)
CUPS = [(cup(.046, .060, .0024), .046, .060), (cup(.040, .066, .0024), .040, .066), (cup(.055, .052, .0026), .055, .052), (cup(.036, .046, .0022), .036, .046)]
SAUC = saucer(.075)
COL = ["Rose", "Blue", "Green", "Gold", "White"]
# one stack: cups and saucers, now upright, now upside down, a little off and a little askew, to height .62
z, x, y = .0, .0, .0
TOP = .640
k = 0
lean = [0, 0]
while_done = []
def next_piece(k):
    return CUPS[[0, 2, 1, 0, 3, 2, 0, 1, 2, 3, 0][k % 11]]
for k in range(40):
    if z > TOP - .055:
        break
    (c, r, h) = next_piece(k)
    x, y = x * .55 + R.uniform(-.007, .007), y * .55 + R.uniform(-.007, .007)
    turn = R.uniform(0, 360)
    mat = COL[R.randint(0, 4)]
    if k % 2 == 0:
        a.add(SAUC, COL[R.randint(0, 4)], at=(x, y, z), rot=(R.uniform(-1, 1), R.uniform(-1, 1), turn))
        z += .0085
        a.add(c, mat, at=(x, y, z), rot=(R.uniform(-1, 1), R.uniform(-1, 1), turn))
        z += h * 1.0
    else:
        # upside down on the rim below
        a.add(c, mat, at=(x, y, z + h * 1.002), rot=(180 + R.uniform(-1, 1), R.uniform(-1, 1), turn))
        z += h * 1.003
# last one: a big bowl of a cup that carries the plank
(c, r, h) = CUPS[2]
a.add(SAUC, "White", at=(x, y, z), rot=(0, 0, 40))
z += .0085
a.add(c.move(scale=1.35), "Blue", at=(x, y, z), rot=(0, 0, 200))
z += h * 1.35
# three smaller stacks lean in as feet of the bottom: a ring of six cups upside down under a tray
TZ = z
# the tray on which it all stands
# top: an old round of elm, live edge, with a crack mended by gold
edge = []
for k in range(72):
    t = 2 * pi * k / 72
    q = .33 + .012 * sin(3 * t + 1) + .008 * sin(7 * t) + R.uniform(-.002, .002)
    edge.append((q * cos(t) * 1.12, q * sin(t)))
top = solid.sheet(path.spline([(p[0], p[1], 0) for p in edge], 144, closed=True) and edge, [], .034, at=(0, 0, TZ), bev=.004, seg=3)
crack = [(-.37, .02), (-.20, .035), (-.12, .012), (.0, .028), (.09, .006), (.09, .003), (.0, .022), (-.12, .006), (-.20, .026), (-.37, .004)]
top = top.cut(solid.sheet(crack, [], .06, at=(0, 0, TZ - .01), bev=0))
a.add(top.dense(.012).push(tex.noise("fbm", .12, rough=.6, stretch=3) * .0016), "Elm")
a.add(solid.sheet(crack, [], .030, at=(0, 0, TZ + .0030), bev=0), "Kintsugi")
# at the foot: six cups in a ring, upside down, that keep it from falling, and a cast iron ring through their handles
for j in range(7):
    t = 360 * j / 7
    (c, r, h) = CUPS[(j * 2) % 4]
    q = .125
    a.add(c, COL[j % 5], at=(q * cos(radians(t)), q * sin(radians(t)), h * 1.004), rot=(180, 0, -t + 180 + R.uniform(-20, 20)))
    if j % 2 == 0:
        a.add(SAUC, COL[(j + 2) % 5], at=(q * cos(radians(t)), q * sin(radians(t)), h * 1.004 + .0225 - .0005 - .0225), rot=(0, 0, t))
        (d, r2, h2) = CUPS[(j + 1) % 4]
        a.add(d, COL[(j + 3) % 5], at=(q * cos(radians(t)), q * sin(radians(t)), h * 1.004 + .0085), rot=(0, 0, t + 70))
# on the table: the one cup still in use, a spoon in its saucer
a.add(SAUC, "Rose", at=(.17, -.10, TZ + .034), rot=(0, 0, 30))
a.add(CUPS[0][0], "Rose", at=(.17, -.10, TZ + .0425), rot=(0, 0, -30))
a.lathe([(0, .044), (.0415, .044), (.0418, .0445), (0, .0445)], "Tea", at=(.17, -.10, TZ + .0425 - .0), seg=64)
def china(colour, seed, kind):
    band = tex.layer(color="#c9a040", metal=1, rough=.25, mask=tex.rim(.0012) * .9)
    f = tex.noise("cells" if kind else "leaves", .011 if kind else .014, seed=seed)
    return tex.like("porcelain", color="#efeae0", dirt=.25).add(tex.layer(color=colour, rough=.18, mask=(f.step(.42, .36) if kind else f.step(.50, .60)) * tex.noise("fbm", .05, seed=seed).step(.42, .5)), band)
a.texture({"Rose": china("#b5414f", 1, 1), "Blue": china("#24478f", 2, 0), "Green": china("#3f7a4e", 3, 1), "Gold": tex.like("porcelain", color="#cbb98a", dirt=.3).add(tex.layer(color="#8c5a22", mask=tex.noise("cracks", .012).step(.06, .02) * .5)), "White": tex.like("porcelain", color="#ebe7dd", dirt=.35),
    "Elm": tex.like("oak", wear=.5, dirt=.45, age=.6, boards=0), "Kintsugi": tex.like("gold", wear=.2), "Tea": tex.like("lacquer", color="#5a2a0e", wear=0, dirt=0)}, size=2048)
a.done(tris=30000)
render("table", of="SM_TeacupTable", light="product", floor="#7d7a75", size=(1000, 1000), camera=[{"name": "whole", "turn": 25, "tilt": 9}, {"name": "near", "turn": 20, "tilt": 6, "on": (0, 0, .42), "near": .13}])
