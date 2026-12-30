# A perfume bottle with a dragon's tail wound round it for a stopper
a = Asset("SM_DragonPerfume")
R = Rng("dragon")
# the flacon: a faceted onion of glass, thick below, perfume inside
def sect(r, z, n=8, k=.12):
    # eight flat facets with a soft edge between them
    out = []
    for j in range(n * 6):
        t = 2 * pi * j / (n * 6)
        u = (t % (2 * pi / n)) - pi / n
        q = r * (cos(pi / n) / cos(u) * (1 - k) + k)
        out.append((q * cos(t), q * sin(t), z))
    return out
OUTR = [(.022, 0), (.0235, .0012), (.0250, .006), (.0330, .020), (.0365, .034), (.0350, .046), (.0270, .058), (.0160, .066), (.0100, .071), (.0092, .078)]
P = path.spline([(r, 0, z) for (r, z) in OUTR], 40)
loops = [sect(.0205, 0)] + [sect(p[0], p[2]) for p in P]
IN = path.spline([(.0062, 0, .078), (.0066, 0, .070), (.0130, 0, .0635), (.0240, 0, .055), (.0312, 0, .045), (.0322, 0, .034), (.0285, 0, .022), (.0200, 0, .0125), (.0060, 0, .0100)], 36)
loops += [sect(.0074, .0786)] + [sect(p[0], p[2], k=.6) for p in IN]
a.loft(loops, "Glass", cap=(True, True))
lq = [p for p in reversed(IN) if p[2] < .050]
a.loft([sect(p[0] - .0002, p[2], k=.6) for p in lq], "Scent", cap=(True, True))
a.lathe([(.0093, .0745), (.0112, .0750), (.0116, .0775), (.0112, .0800), (.0060, .0805), (.0060, .0745), (.0093, .0745)], "Gold", seg=64)
# the tail: rises from the neck as the stopper, winds down round the flacon to a barbed tip
def rad(z):
    # how far out the glass is at z
    for i in range(len(P) - 1):
        if P[i][2] <= z and z <= P[i + 1][2]:
            k = (z - P[i][2]) / max(1e-6, P[i + 1][2] - P[i][2])
            return P[i][0] + (P[i + 1][0] - P[i][0]) * k
    return .0100
axis = []
# stopper: the stump of the tail stands in the neck, curls over and comes down on the shoulder
for (x, y, z, r) in [(0, 0, .074, .0056), (0, 0, .084, .0088), (.001, 0, .096, .0098), (.006, -.002, .107, .0096), (.0155, -.004, .1095, .0092), (.0225, -.003, .100, .0088), (.0235, .002, .088, .0085)]:
    axis.append((x, y, z, r))
N = 46
for k in range(N):
    u = k / (N - 1)
    z = .0790 - .0690 * u
    r = .0083 * pow(1 - u, .8) + .0014
    t = .35 + u * 2 * pi * 2.05
    q = rad(max(0, z)) + r * .86
    if k == 0:
        q = max(q, .0225)
    axis.append((q * cos(t), q * sin(t), z, r))
# smooth the way
way = path.spline([(p[0], p[1], p[2]) for p in axis], 240)
def rr_(u):
    s = u * (len(axis) - 1)
    i = min(len(axis) - 2, int(s))
    return axis[i][3] + (axis[i + 1][3] - axis[i][3]) * (s - i)
c = solid.clay(fine=.00042)
c = c.limb([(way[i][0], way[i][1], way[i][2], rr_(i / 239)) for i in range(0, 240, 3)], join=.001)
# scales: overlapping plates in rows along the outside, a crest of spines on its back
FR = []
for i in range(1, 239):
    d = vec.norm(vec.sub(way[i + 1], way[i - 1]))
    o = (way[i][0], way[i][1], 0) if i > 34 else vec.sub(way[i], (.012, 0, .096))
    o = vec.norm(vec.sub(o, vec.mul(d, vec.dot(o, d))))
    FR.append((way[i], d, o, vec.cross(d, o), rr_(i / 239)))
arc_ = 0
step = 0
last = FR[0][0]
row = 0
for (i, (p, d, o, s, r)) in enumerate(FR):
    arc_ += vec.length(vec.sub(p, last))
    last = p
    if arc_ < step:
        continue
    step = arc_ + max(.0011, r * .36)
    row += 1
    n = 9
    for j in range(n):
        t = radians(-104 + 208 * (j + .5 * (row % 2)) / (n - .5))
        nrm = vec.add(vec.mul(o, cos(t)), vec.mul(s, sin(t)))
        tan = vec.add(vec.mul(o, -sin(t)), vec.mul(s, cos(t)))
        w, l = r * .24, r * .42
        q = vec.add(p, vec.mul(nrm, r * .96))
        c = c.limb([vec.sub(q, vec.mul(d, l * .5)) + (w * .8, r * .05), vec.add(q, vec.mul(nrm, r * .060)) + (w, r * .07), vec.add(vec.add(q, vec.mul(d, l * .9)), vec.mul(nrm, r * .085)) + (w * .35, r * .04)], up=tan, join=.00015)
    if row % 2 == 0 and r > .0018:
        b = vec.add(p, vec.mul(o, r * .9))
        tip = vec.add(vec.add(b, vec.mul(o, r * .62)), vec.mul(d, r * .55))
        c = c.limb([b + (r * .20, r * .30), vec.lerp(b, tip, .55) + (r * .12, r * .20), tip + (r * .02,)], join=.0004)
# the barb: an arrowhead of horn
(p, d, o, s, r) = FR[-1]
c = c.flap([vec.add(p, vec.mul(d, -.002)), vec.add(p, vec.add(vec.mul(d, -.0035), vec.mul(s, .0062))), vec.add(p, vec.mul(d, .0125)), vec.add(p, vec.add(vec.mul(d, -.0035), vec.mul(s, -.0062)))], .0016, join=.0008)
a.add(c, "Bronze")
a.texture({"Gold": tex.like("gold", wear=.3), "Bronze": tex.like("bronze", wear=.6, dirt=.75, age=.6, rust=.35)}, size=2048)
a.done(tris=90000)
material("Glass", glass=1, ior=1.5, color="#f3f7f6", depth=.2)
material("Scent", glass=1, ior=1.36, color="#c9632a", depth=.05)
render("perfume", of="SM_DragonPerfume", light="product", floor="#6d6a66", size=(900, 1000), camera=[{"name": "whole", "turn": 24, "tilt": 10}, {"name": "near", "turn": -16, "tilt": 10, "on": (0, 0, .088), "near": .022}])
