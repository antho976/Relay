# A hand mirror framed by a biting eel
a = Asset("SM_EelMirror")
RX, RZ, CZ = .062, .078, .235
def el(t, k=1.0):
    return (RX * k * sin(radians(t)), CZ - RZ * k * cos(radians(t)))
def fr(t, k):
    # place, way on, way out
    p = el(t, k)
    d = vec.norm((RX * cos(radians(t)), 0, RZ * sin(radians(t))))
    return ((p[0], 0, p[1]), d, (d[2], 0, -d[0]))
a.add(solid.sheet([el(t) for t in range(0, 360, 4)], [], .006, rot=(90, 0, 0), at=(0, .005, 0)), "Back")
a.add(solid.sheet([el(t, .965) for t in range(0, 360, 4)], [], .002, rot=(90, 0, 0), at=(0, -.0005, 0)), "Glass")
# the body: thin tail in the mouth at the upper right, once round
S, E, K = 128, 470, 1.09
pts, N = [], 44
for k in range(N + 1):
    u = k / N
    (p, d, o) = fr(S + (E - S) * u, K)
    r = .0036 + .0100 * pow(min(1, u / .62), .75) + .0008 * sin(u * 9)
    pts.append((p[0], 0, p[2], r, r * 1.02))
c = solid.clay(fine=.00065).limb(pts, join=.002)
(H, D, O) = fr(E, K)
def h(along, out, side=0):
    return vec.add(vec.add(H, vec.mul(D, along)), vec.add(vec.mul(O, out), (0, side, 0)))
def b(along, out, r, r2=None, side=0):
    q = h(along, out, side)
    return (q[0], q[1], q[2], r, r2 or r)
c = c.limb([b(-.004, 0, .0140), b(.008, .0010, .0158, .0150), b(.020, .0015, .0150, .0142)], join=.005)
UP = [(.018, .0060, .0100), (.032, .0098, .0078), (.046, .0104, .0058), (.056, .0080, .0042)]
LO = [(.018, -.0065, .0085), (.030, -.0135, .0064), (.042, -.0175, .0046), (.050, -.0178, .0033)]
c = c.limb([b(x, y, r, r * 1.15) for (x, y, r) in UP], join=.004).limb([b(x, y, r, r * 1.15) for (x, y, r) in LO], join=.003)
# the gape is cut clean, so that the lips stand
gape = [(.020, .0004), (.030, .0062), (.046, .0112), (.064, .0125), (.064, -.0150), (.046, -.0138), (.030, -.0082)]
# brow, eyes, nostrils, gill
c = c.ball(h(.022, .0125, -.0085), .0056, join=.003).ball(h(.022, .0125, .0085), .0056, join=.003)
for s in (-1, 1):
    c = c.limb([b(.054, .0110, .0013, side=s * .0025), b(.059, .0135, .0010, side=s * .0035)], join=.001)
    c = c.draw([(.0018, -.0014, [h(-.004, .009, s * .012), h(-.001, .001, s * .0165), h(-.004, -.008, s * .012)]), (.0014, -.0009, [h(.026, .0040, s * .012), h(.036, .0098, s * .011), h(.048, .0128, s * .008)])])
    c = c.swell([(.006, .0012, [h(.006, .004, s * .016), h(.014, .001, s * .015)])])
# the fin, a frilled ribbon along the outer side, from behind the head to the tail
def finp(u, v):
    t = S + 60 + (E - S - 92) * u
    (p, d, o) = fr(t, K)
    r = .0036 + .0100 * pow(min(1, (t - S) / (E - S) / .62), .75)
    hh = .0125 * pow(sin(pi * min(1, .03 + u * .97)), .4)
    q = vec.add(p, vec.mul(o, r * .8 + hh * v))
    return (q[0], .0030 * v * sin(u * 125), q[2])
c = c.meld(solid.surface(finp, nu=260, nv=6).thicken(.0011), join=.0015, mark="fin")
c = c.strokes((.0008, .0014), (-.0003, .0003), (.002, .004), along=(0, 0, 1), spread=180, seed=2)
a.add(c, "Eel")
for s in (-1, 1):
    a.add(solid.ball(.0040, at=h(.0225, .0128, s * .0112), seg=32), "Eye")
    a.add(solid.ball(.0021, at=h(.0232, .0130, s * .0141), seg=24), "Pupil")
def tooth(at, way, l):
    # from `at` along `way`
    tip = vec.add(at, vec.mul(vec.norm(way), l))
    a.tube([at, vec.lerp(at, tip, .5), tip], lambda t: .0011 * (1 - .92 * t), "Tooth", seg=9)
for k in range(8):
    u = k / 7
    for s in (-1, 1):
        x = .024 + .030 * u
        tooth(h(x, .0060 + .0010 * u, s * (.0088 - .0050 * u)), vec.add(vec.mul(O, -1), vec.mul(D, -.35)), .0068 if k in (2, 5, 7) else .0048)
        x = .024 + .024 * u
        tooth(h(x, -.0085 - .0072 * u, s * (.0072 - .0042 * u)), vec.add(O, vec.mul(D, -.35)), .0060 if k in (3, 6) else .0042)
# the grip: a turned bronze stem wound with a second, thinner tail
a.lathe([(0, 0), (.006, .001), (.010, .006), (.010, .011), (.006, .016), (.0072, .030), (.0095, .060), (.0095, .090), (.0070, .118), (.0070, .126), (.0125, .131), (.0125, .136), (.008, .140), (.010, .150), (0, .150)], "Bronze", seg=64)
def gr(z):
    return .0072 + .0023 * sin(pi * min(1, max(0, (z - .030) / .088)))
wind = []
for k in range(130):
    u = k / 129
    z = .020 + .100 * u
    wind.append(((gr(z) + .0012) * cos(u * 2 * pi * 6.5), (gr(z) + .0012) * sin(u * 2 * pi * 6.5), z))
a.tube(wind, lambda t: .0010 + .0016 * sin(pi * min(1, t * .9 + .05)), "Eel", seg=12)
a.texture({"Back": tex.like("bronze", wear=.4, dirt=.6, rust=.3), "Bronze": tex.like("bronze", wear=.5, dirt=.6, rust=.25), "Glass": tex.layer(color="#dfe5e6", metal=1, rough=.03),
    "Eel": tex.like("bronze", wear=.55, dirt=.7, age=.7, rust=.35),
    "Eye": tex.like("gold", wear=.1), "Pupil": tex.like("lacquer", color="#0a0a0a"), "Tooth": tex.like("silver", wear=.3)}, size=2048)
a.done(tris=80000)
render("mirror", of="SM_EelMirror", light="product", floor="#6d6a66", size=(800, 1000), camera=[{"name": "whole", "turn": 12, "tilt": 6}, {"name": "head", "turn": 14, "tilt": 0, "on": h(.03, 0), "near": .045}])
