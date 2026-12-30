# A fire hydrant wearing a stone wig
a = Asset("SM_WiggedHydrant")
# the hydrant, cast iron, fluted barrel, three outlets
a.lathe([(0, 0), (.150, 0), (.154, .004), (.154, .022), (.148, .028), (.118, .032), (.108, .044), (.104, .060), (0, .060)], "Red", seg=96)
bar = solid.lathe([(0, .055), (.104, .055), (.100, .075), (.096, .20), (.094, .36), (.098, .40), (.110, .415), (.110, .430), (.104, .440), (.118, .470), (.126, .500), (.126, .56), (.118, .585), (0, .585)], seg=144)
flutes = solid.cyl(.0085, .26, seg=16, at=(0, 0, .225)).move(at=(.1015, 0, 0)).around(16, axis="z")
a.add(bar.cut(flutes).bevel(.002, within=[(-.2, -.2, .08), (.2, .2, .37)]), "Red")
for k in range(8):
    t = radians(45 * k + 22.5)
    a.add(solid.bolt(.0085, .020, head="hex").move(rot=(180, 0, 0)), "Iron", at=(.134 * cos(t), .134 * sin(t), .028))
a.lathe([(.110, .583), (.138, .583), (.141, .586), (.141, .600), (.138, .603), (.110, .603), (.110, .583)], "Red", seg=96)
for k in range(8):
    t = radians(45 * k)
    a.add(solid.bolt(.0075, .018, head="hex").move(rot=(180, 0, 0)), "Iron", at=(.127 * cos(t), .127 * sin(t), .602))
def outlet(turn, r, l, cap):
    m = xf((0, 0, .530), (90, 0, turn))
    a.add(solid.lathe([(0, .08), (r * 1.18, .08), (r * 1.22, .115), (r * 1.05, .128), (r, .135), (r, l - .03), (r * 1.12, l - .026), (r * 1.12, l), (0, l)], seg=72), "Red", m=m)
    k = solid.lathe([(0, l), (r * 1.24, l), (r * 1.26, l + .003), (r * 1.26, l + .026), (r * 1.15, l + .034), (r * .55, l + .040), (0, l + .042)], seg=72)
    for j in range(6):
        k = k.join(solid.box((r * .26, r * .22, .022), at=(r * 1.27 * cos(j * pi / 3), r * 1.27 * sin(j * pi / 3), l + .013), rot=(0, 0, 60 * j), bev=.0025))
    k = k.join(solid.cyl(r * .30, .030, seg=5, at=(0, 0, l + .050)).bevel(.002))
    a.add(k, "Yellow", m=m)
    p = m.point((r * .9, r * .9, l + .012))
    q = (p[0] * .70, p[1] * .70, .475)
    a.add(solid.chain(path.hang(p, q, slack=.18), .0018, how="oval").fewer(tris=5000), "Iron")
outlet(0, .058, .175, True)
outlet(90, .042, .165, True)
outlet(-90, .042, .165, True)
a.lathe([(0, .600), (.108, .600), (.106, .630), (.092, .668), (.066, .695), (.040, .705), (0, .706)], "Red", seg=96)
# the wig: marble, combed up from the brow, three rolls on each side, a queue with a bow behind
w = solid.clay(fine=.0016)
C = (0, .004, .662)
w = w.ball((0, .006, .672), (.128, .126, .086))
# swept-back crown locks: fat strands side by side from the brow over the top to the nape
R = Rng("wig")
for k in range(15):
    u = (k - 7) / 7
    x = u * .112
    h = sqrt(max(.05, 1 - u * u * .82))
    line = [(x * .98, -.112 * h - .010, .650 + .012 * h, .0115), (x * 1.02, -.108 * h - .012, .690 + .036 * h, .0150), (x, -.040, .700 + .076 * h, .0145), (x * .95, .045, .695 + .072 * h, .0140), (x * .85, .110 * h + .01, .655 + .030 * h, .0130), (x * .60, .128, .600, .0110)]
    w = w.limb([(p[0] + R.uniform(-.002, .002), p[1], p[2] + R.uniform(-.003, .003), p[3]) for p in line], join=.004, strands=5)
# rolls: spirals lying fore and aft, three to a side
def roll(x, z, r, y0, y1, s):
    global_w = solid.clay(fine=.0014)
    turns = 2.3
    n = 46
    pts = []
    for i in range(n):
        t = 2 * pi * turns * i / (n - 1)
        q = r * (1 - .66 * i / (n - 1))
        pts.append((x + s * q * sin(t), z + q * cos(t)))
    def f(u, v):
        i = u * (n - 1)
        j = min(n - 2, int(i))
        k = i - j
        px, pz = pts[j][0] + (pts[j + 1][0] - pts[j][0]) * k, pts[j][1] + (pts[j + 1][1] - pts[j][1]) * k
        bulge = 1 + .10 * sin(pi * v)
        return (x + (px - x) * bulge, y0 + (y1 - y0) * v, z + (pz - z) * bulge)
    return solid.surface(f, nu=130, nv=10).thicken(.0062)
for s in (-1, 1):
    for (x, z, r, y0, y1) in [(.128, .650, .030, -.070, .052), (.136, .598, .027, -.062, .046), (.134, .551, .024, -.052, .040)]:
        w = w.meld(roll(s * x, z, r, y0, y1, s), join=.0025)
# the queue: a tail bound with ribbon, a bow
w = w.limb([(0, .118, .640, .034), (0, .150, .600, .026), (0, .158, .560, .019)], join=.012, strands=7)
w = w.limb([(0, .158, .556, .018), (0, .168, .500, .024), (0, .166, .430, .020), (0, .160, .375, .005)], join=.004, strands=7)
for s in (-1, 1):
    w = w.flap([(0, .176, .560), (s * .030, .188, .582), (s * .058, .184, .580), (s * .062, .180, .552), (s * .034, .184, .546)], .006, bulge=[(s * .036, .197, .564)], join=.003)
    w = w.flap([(0, .178, .556), (s * .012, .186, .556), (s * .036, .186, .500), (s * .020, .184, .494), (s * .004, .184, .520)], .005, join=.003)
w = w.ball((0, .184, .560), (.013, .010, .013), join=.003)
w = w.strokes((.0018, .0035), (-.0012, .0008), (.02, .05), along=[((0, 0, .8), (0, 1, 0)), ((.12, 0, .7), (0, 1, 0)), ((-.12, 0, .7), (0, 1, 0)), ((0, .16, .5), (0, 0, 1))], spread=8, seed=3)
w = w.cut(solid.lathe([(0, .30), (.1255, .30), (.127, .56), (.1415, .583), (.1425, .604), (.110, .608), (.108, .632), (.094, .670), (.067, .697), (.040, .707), (0, .708)], seg=96))
a.add(w.chips(14, size=.010, seed=6), "Marble")
a.texture({"Red": tex.like("paint", under="iron", color="#b0281d", wear=.5, rust=.35, dirt=.45), "Yellow": tex.like("paint", under="iron", color="#d9a522", wear=.5, rust=.3, dirt=.45), "Iron": tex.like("iron", rust=.5, wear=.4),
    "Marble": tex.like("limestone", color="#d5d0c3", age=.6, dirt=.6, moss=.15)}, size=2048)
a.done(tris=90000)
render("hydrant", of="SM_WiggedHydrant", light="product", floor="#7d7a75", size=(800, 1000), camera=[{"name": "whole", "turn": 28, "tilt": 12}, {"name": "near", "turn": 38, "tilt": 10, "on": (0, 0, .64), "near": .15}, {"name": "back", "turn": 150, "tilt": 12}])
