# A key with a whole castle for its bit
a = Asset("SM_CastleKey")
# lies on its back: shaft along x, bow at the left, the castle stands up (+z) from the far end of the shaft
# shaft, turned
a.add(solid.lathe([(0, 0), (.0040, 0), (.0040, .004), (.0055, .006), (.0055, .010), (.0036, .013), (.0034, .070), (.0044, .073), (.0048, .078), (.0044, .083), (.0036, .086), (.0036, .150), (.0042, .152), (.0030, .157), (0, .158)], seg=48), "Iron", at=(0, 0, 0), rot=(0, 90, 0))
# bow: a rose window: outer ring, six petals, a quatrefoil heart
bow = solid.sheet([(.0225 * cos(radians(t)), .0225 * sin(radians(t))) for t in range(0, 360, 5)], [[(.0178 * cos(radians(t)), .0178 * sin(radians(t))) for t in range(0, 360, 6)]], .0060, at=(0, 0, -.0030), bev=.0010)
bow = bow.join(solid.sheet([(.0045 * cos(radians(t)), .0045 * sin(radians(t))) for t in range(0, 360, 12)], [], .0056, at=(0, 0, -.0028), bev=.0008))
for k in range(6):
    t = radians(60 * k)
    ringk = [(.0110 * cos(t) + .0068 * cos(radians(g)), .0110 * sin(t) + .0068 * sin(radians(g)), 0) for g in range(0, 360, 12)]
    bow = bow.join(solid.tube(ringk, .0014, seg=10, closed=True))
a.add(bow, "Iron", at=(-.0215, 0, 0), rot=(90, 0, 0))
for k in range(12):
    t = radians(30 * k + 15)
    a.add(solid.ball(.0021, seg=16), "Iron", at=(-.0215 + .0235 * cos(t), 0, .0235 * sin(t)))
# the castle, 34 mm long, on a crag that grows from the shaft
X0, X1 = .108, .148
crag = solid.clay(fine=.0004)
R = Rng("crag")
for k in range(16):
    x = X0 + (X1 - X0) * k / 15
    crag = crag.ball((x, R.uniform(-.0015, .0015), .0030 + R.uniform(0, .0015)), (R.uniform(.0030, .0042), R.uniform(.0050, .0064), R.uniform(.0040, .0058)), rot=(R.uniform(-20, 20), R.uniform(-20, 20), 0), join=.0015)
a.add(crag.weather("stone", age=.5, scale=.12, seed=4), "Rock")
G = .0072
def tower(x, y, r, h, roof, n=8):
    p = [(0, 0), (r * 1.14, 0), (r, .0020), (r, h - .0022), (r * 1.20, h - .0010), (r * 1.20, h), (r * .92, h), (r * .92, h - .0008), (0, h - .0008)]
    t = solid.lathe(p, seg=40)
    for k in range(3):
        g = radians(-90 + (k - 1) * 58)
        t = t.cut(solid.box((.0040, .0005, .0016), at=(r * cos(g), r * sin(g), h * (.42 + .16 * k)), rot=(0, 0, degrees(g))))
    a.add(t, "Stone", at=(x, y, G - .0015))
    for k in range(n):
        g = 2 * pi * k / n
        a.add(solid.box((r * .30, r * .42, .0011), bev=.0001, seg=1), "Stone", at=(x + r * 1.06 * cos(g), y + r * 1.06 * sin(g), G - .0015 + h + .0005), rot=(0, 0, degrees(g)))
    if roof:
        a.lathe([(0, 0), (r * .98, 0), (r * 1.02, .0003), (r * .56, roof * .45), (0, roof)], "Roof", at=(x, y, G - .0015 + h - .0002), seg=32)
        a.tube([(x, y, G + h + roof - .0025), (x, y, G + h + roof + .0022)], .00016, "Gold", seg=6)
        a.add(solid.sheet([(0, 0), (.0024, .0005), (0, .0011)], [], .00014, rot=(90, 0, 0), bev=0), "Gold", at=(x, y, G + h + roof + .0008))
def curtain(p, q, h, t=.0014):
    d = vec.sub(q + (0,), p + (0,))
    l = vec.length(d)
    yaw = degrees(atan2(d[1], d[0]))
    m = xf((p[0], p[1], G - .002), (0, 0, yaw))
    w = solid.box((l, t, h), at=(l / 2, 0, h / 2), bev=.0001, seg=1).grooves(every=.0011, axis="z", w=.00014, deep=.00010)
    a.add(w, "Stone", m=m)
    n = max(2, int(l / .0021))
    for k in range(n):
        a.add(solid.box((.0011, t * .5, .0011), bev=.0001, seg=1), "Stone", m=m, at=(0, 0, 0)) if False else a.add(solid.box((.0011, t * .55, .0011), bev=.0001, seg=1).move(at=(l * (k + .5) / n, -t * .25, h + .0005)), "Stone", m=m)
C = [(X0 + .004, -.0056), (X1 - .004, -.0056), (X1 - .004, .0056), (X0 + .004, .0056)]
for (i, r, h, rf) in [(0, .0026, .0130, .0062), (1, .0024, .0110, 0), (2, .0027, .0150, .0066), (3, .0022, .0120, .0055)]:
    tower(C[i][0], C[i][1], r, h, rf)
gate = X0 + .0195
curtain(C[0], (gate - .0030, -.0056), .0068)
curtain((gate + .0030, -.0056), C[1], .0068)
curtain(C[1], C[2], .0068)
curtain(C[2], C[3], .0068)
curtain(C[3], C[0], .0068)
# gatehouse with its arch and a portcullis
gh = solid.box((.0074, .0042, .0100), at=(gate, -.0056, G - .002 + .0050), bev=.0001, seg=1).cut(solid.sheet([(-.0013, 0), (.0013, 0), (.0013, .0026), (0, .0041), (-.0013, .0026)], [], .02, rot=(90, 0, 0), at=(gate, .004, G - .0004), bev=0))
a.add(gh, "Stone")
a.add(solid.grille(.0026, .0042, .0007, .00018, .0003, how="square").move(rot=(90, 0, 0)), "Iron", at=(gate, -.0062, G + .0016))
for k in range(4):
    a.add(solid.box((.0011, .0011, .0011), bev=.0001, seg=1), "Stone", at=(gate - .0031 + k * .00207, -.0071, G + .0085))
# the keep: big, square, with corner turrets and a steep roof
KX, KY = X0 + .0265, .0008
keep = solid.box((.0100, .0072, .0185), at=(KX, KY, G + .0075), bev=.0002, seg=1).grooves(every=.0014, axis="z", w=.00016, deep=.00012)
for (dx, z) in [(-.0028, .0100), (0, .0100), (.0028, .0100), (-.0015, .0145), (.0015, .0145)]:
    keep = keep.cut(solid.sheet([(-.00055, 0), (.00055, 0), (.00055, .0012), (0, .0019), (-.00055, .0012)], [], .0030, rot=(90, 0, 0), at=(KX + dx, KY - .0022, G + z - .002), bev=0))
a.add(keep, "Stone")
for (sx, sy) in [(-1, -1), (1, -1), (1, 1), (-1, 1)]:
    tower(KX + sx * .0050, KY + sy * .0036, .0014, .0215, .0048, 6)
a.loft([[(KX - .0046, KY - .0032, G + .0166), (KX + .0046, KY - .0032, G + .0166), (KX + .0046, KY + .0032, G + .0166), (KX - .0046, KY + .0032, G + .0166)], [(KX - .0026, KY - .0001, G + .0225), (KX + .0026, KY - .0001, G + .0225), (KX + .0026, KY + .0001, G + .0225), (KX - .0026, KY + .0001, G + .0225)]], "Roof")
# hall and chapel in the yard
for (x, y, l, w, h) in [(X0 + .0115, .0022, .0080, .0042, .0052), (X0 + .0345, -.0008, .0036, .0060, .0046)]:
    a.box((l, w, h), at=(x, y, G + h / 2 - .001), mat="Stone", bev=.0001)
    a.add(solid.sheet([(-w * .58, 0), (w * .58, 0), (0, w * .75)], [], l * 1.06, rot=(90, 0, 90), at=(-l * .53, 0, 0), bev=0), "Roof", at=(x, y, G + h - .001))
# the bit's wards are its foundations: three steps below the shaft
for (x, w, h) in [(X0 + .006, .0060, .0075), (X0 + .0175, .0070, .0050), (X0 + .031, .0080, .0090)]:
    a.add(solid.box((w, .0030, h), at=(x, 0, -.0025 - h / 2), bev=.0004), "Iron")
a.texture({"Iron": tex.like("iron", kind="wrought", wear=.6, rust=.3, dirt=.4) if False else tex.like("iron", wear=.6, rust=.25, dirt=.4), "Stone": tex.like("iron", color="#6e675c", wear=.65, dirt=.7, rust=.15), "Rock": tex.like("iron", color="#4d4740", wear=.5, dirt=.6, rust=.3), "Roof": tex.like("copper", rust=.8, age=.8, wear=.5), "Gold": tex.like("gold")}, size=2048)
a.done(tris=30000)
render("key", of="SM_CastleKey", light="product", floor="#8b857b", size=(1200, 800), camera=[{"name": "whole", "turn": 18, "tilt": 22}, {"name": "near", "turn": 24, "tilt": 18, "on": (X0 + .021, 0, .014), "near": .021}])
