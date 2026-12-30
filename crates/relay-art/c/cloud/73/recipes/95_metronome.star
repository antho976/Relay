# A metronome with an axe for a pendulum
a = Asset("SM_AxeMetronome")
# the body: a steep pyramid of rosewood, front open, on a foot with a moulding
H0, H1, B0, B1 = .022, .235, .062, .022
def sq_(h, z, y=0):
    return [(-h, -h * .92 + y, z), (h, -h * .92 + y, z), (h, h * .92 + y, z), (-h, h * .92 + y, z)]
body = solid.loft([sq_(B0, H0), sq_(B1, H1)], cap=(True, True))
inn = solid.loft([sq_(B0 - .009, H0 + .040, -.006), sq_(B1 - .0065, H1 - .008, -.006)], cap=(True, True))
front = solid.loft([[(-B0 + .0105, -.12, H0 + .046), (B0 - .0105, -.12, H0 + .046), (B0 - .0105, -.01, H0 + .046), (-B0 + .0105, -.01, H0 + .046)], [(-B1 + .0060, -.12, H1 - .014), (B1 - .0060, -.12, H1 - .014), (B1 - .0060, -.004, H1 - .014), (-B1 + .0060, -.004, H1 - .014)]], cap=(True, True))
a.add(body.cut(inn).cut(front).bevel(.0014, seg=2), "Rosewood")
a.add(solid.box((.150, .140, .010), at=(0, 0, .013), bev=.003, seg=3), "Rosewood")
a.add(solid.sweep("ogee", [(-.066, -.061, .018), (.066, -.061, .018), (.066, .061, .018), (-.066, .061, .018), (-.066, -.061, .018)], size=.007), "Rosewood")
for (sx, sy) in [(-1, -1), (1, -1), (1, 1), (-1, 1)]:
    a.lathe([(0, 0), (.0075, 0), (.0095, .003), (.0085, .007), (.0060, .0085), (0, .0085)], "Brass", at=(sx * .058, sy * .053, 0), seg=40)
a.add(solid.lathe([(0, 0), (.0225, 0), (.0225, .003), (.019, .005), (.007, .008), (.004, .013), (.0052, .017), (.003, .021), (0, .022)], seg=48).move(scale=(1, .92, 1)), "Rosewood", at=(0, 0, H1 - .001))
# the scale: a brass plate with the numbers, lying back at the slope of the body
lean = degrees(atan2((B0 - B1) * .92, H1 - H0))
def back(z):
    # y of the plate at height z
    return -.006 + (B0 - (B0 - B1) * (z - H0) / (H1 - H0)) * .92 - .016
PL = xf((0, back(.075), .075), (90 - 0 + 0, 0, 0))
z0, z1 = .080, .222
a.add(solid.sheet([(-.0105, 0), (.0105, 0), (.0085, z1 - z0), (-.0085, z1 - z0)], [], .0012, rot=(90 + lean, 0, 0), bev=.0002), "Brass", at=(0, back(z0) + .0, z0))
sm = xf((0, back(z0) - .0014, z0), (90 + lean, 0, 0))
NUM = [40, 48, 56, 66, 76, 88, 104, 120, 138, 160, 184, 208]
for (k, n) in enumerate(NUM):
    y = .134 - k * .0112
    s = 1 if k % 2 else -1
    a.add(solid.text(str(n), size=.0046, t=.0002, font="serif", mid=True).move(at=(s * .0058, y, 0)), "Ink", m=sm)
    a.add(solid.box((.0050, .0004, .0002), at=(s * .0014, y - .0038, .0001)), "Ink", m=sm)
# the axe is the pendulum: haft down to the pivot, head up, swung to the right
PIV, SW = (0, -.046, .062), 17
X = xf(PIV, (0, SW, 0))
haft = solid.clay(fine=.0006).limb([(0, 0, -.030, .0028, .0022), (.0008, 0, -.018, .0036, .0026), (0, 0, 0, .0036, .0027), (-.0012, 0, .050, .0037, .0027), (.0006, 0, .110, .0038, .0028), (0, 0, .172, .0042, .0030), (0, 0, .188, .0043, .0030)], up=(1, 0, 0), join=.001)
a.add(haft, "Ash", m=X)
# the head: poll at the left, blade flaring to an edge at the right, thin to nothing
zc = .176
def head(u, v):
    # u round a section (y, z), v from the poll to the edge along x
    x = -.0135 + .0555 * v
    hh = .0090 + (.0215 * pow(max(0, (v - .30) / .70), 1.7) if v > .30 else 0)
    drop = .0050 * pow(v, 2)
    t = .0058 * (1 - pow(max(0, (v - .25) / .75), 1.15) * .985) if v > .25 else .0058
    a0 = 2 * pi * u
    cx, sx = cos(a0), sin(a0)
    q = .28
    cy = (1 if cx > 0 else -1) * pow(abs(cx), q)
    sy = (1 if sx > 0 else -1) * pow(abs(sx), q)
    edge = .0050 * (1 - pow(sy, 2)) * pow(v, 6)
    return (x + edge, t * cy, zc + hh * sy - drop)
hd = solid.loft([[head(j / 64, v / 30) for j in range(64)] for v in range(31)], cap=(True, True))
hd = hd.cut(solid.cyl(.0, .1) if False else solid.box((.0092, .0066, .1), at=(0, 0, zc), bev=.001))
a.add(hd, "AxeSteel", m=X)
a.add(solid.sheet([(-.0036, 0), (.0036, 0), (.0030, .0060), (-.0030, .0060)], [], .0012, rot=(90, 0, 0), at=(0, .0006, zc + .0065), bev=.0002), "Wedge", m=X)
# pivot, and the sliding weight, a small brass anvil at its place on the haft
a.add(solid.cyl(.0062, .010, rot=(90, 0, 0), seg=40).bevel(.001), "Brass", at=(PIV[0], PIV[1] - .001, PIV[2]))
a.tube([(PIV[0], PIV[1], PIV[2]), (0, .0, PIV[2])], .0022, "Steel", seg=16)
an = solid.sheet([(-.0085, .0040), (-.0155, .0105), (-.0085, .0110), (.0110, .0110), (.0110, .0062), (.0050, .0046), (.0036, .0020), (.0036, -.0040), (.0085, -.0066), (.0085, -.0100), (-.0085, -.0100), (-.0085, -.0066), (-.0036, -.0040), (-.0036, .0020)], [], .0105, rot=(90, 0, 0), at=(0, .00525, 0), bev=.0007)
a.add(an, "Brass", at=X.point((0, 0, .098)), rot=(0, SW, 0))
# notches in the haft, the key at the side, a chip it has knocked out of its own case
for k in range(12):
    z = .050 + k * .0092
    a.add(solid.box((.0016, .0066, .0005), at=(-.0034, 0, z)), "Ink", m=X)
a.tube([(.050, .0, .090), (.074, 0, .090)], .0024, "Brass", seg=16)
for s in (-1, 1):
    a.add(solid.sheet([(.0070 * cos(radians(t)), .0060 * sin(radians(t))) for t in range(0, 360, 12)], [[(.0036 * cos(radians(t)), .0030 * sin(radians(t))) for t in range(0, 360, 20)]], .0022, bev=.0006), "Brass", at=(.0761, s * .0064, .090), rot=(90, 0, 90))
a.add(solid.text("Allegro o la testa", size=.0052, t=.0003, font="serif", mid=True), "Gold", at=(0, -.0585, .034), rot=(90 + lean, 0, 0))
a.texture({"Rosewood": tex.like("mahogany", wear=.35, dirt=.4), "Brass": tex.like("brass", wear=.35, dirt=.4, age=.3), "Ink": tex.layer(color="#17120e", rough=.6), "Ash": tex.like("ash", wear=.4, dirt=.5), "Wedge": tex.like("oak"), "Steel": tex.like("steel"),
    "AxeSteel": tex.like("steel", kind="black", wear=.55, rust=.2).add(tex.layer(color="#c9ccd0", metal=1, rough=.22, mask=(tex.room(X.point((.036, 0, zc)), X.point((.036, 0, zc))) * 0 + tex.toward(X.point((.022, 0, zc - .004)), X.point((.042, 0, zc - .005))).step(.52, .62)))), "Gold": tex.like("gold")}, size=2048)
a.done(tris=30000)
render("metronome", of="SM_AxeMetronome", light="product", floor="#7d7a75", size=(900, 1000), camera=[{"name": "whole", "turn": -22, "tilt": 9}, {"name": "near", "turn": -12, "tilt": 6, "on": X.point((0, 0, .15)), "near": .052}])
