# A coat stand of antlers
a = Asset("SM_AntlerCoatStand")
R = Rng("antler")
# foot: crossed beams, with braces
for t in (0, 90):
    a.add(solid.box((.72, .085, .075), at=(0, 0, .0375 + (.0 if t == 0 else .0)), rot=(0, 0, t)).weather("wood", age=.45, grain="x", seed=t + 1), "Oak")
post = solid.box((.095, .095, 1.86), at=(0, 0, .07 + .93)).weather("wood", age=.5, grain="z", seed=5)
a.add(post, "Oak")
def brace(p, q, w, seed):
    l = vec.length(vec.sub(q, p))
    d = vec.norm(vec.sub(q, p))
    b = solid.box((l, w, w)).weather("wood", age=.4, grain="x", seed=seed)
    a.add(b, "Oak", at=vec.lerp(p, q, .5), rot=(0, -degrees(atan2(d[2], hypot(d[0], d[1]))), degrees(atan2(d[1], d[0]))))
for k in range(4):
    c, s = cos(pi / 2 * k), sin(pi / 2 * k)
    brace((.30 * c, .30 * s, .08), (.035 * c, .035 * s, .36), .055, 10 + k)
# the arm, with its strut
a.add(solid.box((.70, .085, .085), at=(.27, 0, 1.90)).weather("wood", age=.45, grain="x", seed=21), "Oak")
brace((.03, 0, 1.52), (.34, 0, 1.87), .06, 30)
for (x, z) in [(0, 1.90), (.03, 1.56), (.31, 1.86)]:
    for s in (-1, 1):
        a.add(solid.cyl(.011, .012, rot=(90, 0, 0), seg=16).bevel(.0015), "Peg", at=(x, s * .046, z))
# antlers: a beam that sweeps out and up, tines on its front, pearled at the burr
def antler(m, size, seed, side):
    q = Rng("a%d" % seed)
    def P(x, y, z):
        return m.point((x * size, y * size * side, z * size))
    beam = [P(0, 0, 0), P(.05, .06, .07), P(.09, .17, .20), P(.08, .24, .37), P(.03, .24, .54), P(-.02, .19, .68)]
    line = path.spline(beam, 18)
    rad = lambda t: (.0215 * (1 - .62 * t)) * size
    c = solid.clay(fine=.0016).limb([line[i] + (rad(i / 17) * q.uniform(.94, 1.06),) for i in range(18)], strands=9, join=.004)
    c = c.ball(P(0, 0, .004), (.031 * size, .031 * size, .013 * size), join=.004)
    for k in range(18):
        t = 2 * pi * k / 18
        c = c.ball(P(.030 * cos(t), .030 * sin(t), .006 + q.uniform(-.004, .004)), q.uniform(.0045, .0075) * size, join=.002)
    tines = [(1.2, (.17, .02, .10), .013), (4.2, (.19, .05, .15), .012), (8, (.17, .05, .17), .0115), (12, (.11, .07, .15), .010), (14.5, (-.05, .10, .12), .009)]
    for (i, d, r) in tines:
        b = line[int(i)]
        w = [m.point((0, 0, 0)), m.point((d[0] * size * 1.0, d[1] * size * side, d[2] * size))]
        v = vec.sub(w[1], w[0])
        n = m.point((.05 * size, 0, 0))
        c = c.limb([b + (r * size * 1.1,), vec.add(b, vec.add(vec.mul(v, .45), vec.mul(vec.sub(n, w[0]), .35))) + (r * size * .82,), vec.add(b, vec.add(v, vec.mul(vec.sub(m.point((0, 0, .03 * size)), w[0]), 1))) + (.0022 * size,)], join=.006 * size)
    return c.strokes((.0024, .004), (-.0011, .0007), (.03, .08), along=(0, 0, 1), spread=16, seed=seed).push(tex.noise("spots", .006, share=.3, seed=seed) * .0006)
for (z, turn, size, seed) in [(1.62, -90, .78, 1), (1.62, 90, .78, 2), (1.30, 180, .70, 3), (1.12, -60, .55, 4), (1.12, 60, .55, 5)]:
    base = xf((.044 * cos(radians(turn)), .044 * sin(radians(turn)), z), (0, 0, turn))
    # out of the post: x is outward for an antler, z up
    for s in (-1, 1):
        m2 = xf(base.point((0, s * .020, 0)), (0, 62, turn))
        a.add(antler(m2, size, seed * 2 + (1 if s > 0 else 0), s), "Antler")
    a.add(solid.sheet([(-.05, -.07), (.05, -.07), (.06, .02), (0, .085), (-.06, .02)], [], .018, bev=.004, seg=2).weather("wood", age=.3, seed=seed), "Shield", at=base.point((-.004, 0, 0)), rot=(90, 0, turn + 90))
a.add(antler(xf((-.02, 0, 1.94), (0, 0, 0)), .85, 40, 1), "Antler")
a.add(antler(xf((-.02, 0, 1.94), (0, 0, 0)), .85, 41, -1), "Antler")
# a hanger of horn on an iron hook, held by a rope laid over the arm
X = .54
for k in range(4):
    u = X - .025 + .017 * k
    a.add(solid.rope(path.round([(u, -.050, 1.852), (u, -.050, 1.948), (u, .050, 1.948), (u, .050, 1.852), (u + .006, -.050, 1.852)], .012), .0085, strands=3), "Rope")
a.add(solid.rope([(X, 0, 1.86), (X, .003, 1.70), (X, 0, 1.448)], .0088, strands=3), "Rope")
for z in (1.462, 1.476, 1.490):
    a.tube(path.circle(.0112, at=(X, 0, z), n=20), .0028, "Iron", seg=8, closed=True)
a.tube(path.circle(.017, at=(X, 0, 1.432), rot=(90, 0, 0), n=32), .0040, "Iron", seg=10, closed=True)
a.tube(path.spline([(X, .004, 1.418), (X, -.004, 1.400), (X, 0, 1.380), (X, .026, 1.352), (X, .024, 1.318), (X, 0, 1.302), (X, -.020, 1.312)], 40), lambda t: .0044 * (1 - .45 * t * t), "Iron", seg=10)
a.tube(path.circle(.016, at=(X, 0, 1.288), rot=(0, 90, 0), n=28), .0028, "Iron", seg=8, closed=True)
hg = solid.clay(fine=.0014).limb([(X, -.225, 1.195, .009, .011), (X, -.13, 1.242, .012, .013), (X, 0, 1.262, .014, .014), (X, .13, 1.242, .012, .013), (X, .225, 1.195, .009, .011)], strands=7)
a.add(hg, "Antler")
a.texture({"Oak": tex.like("oak", wear=.4, dirt=.6, age=.7, boards=0), "Peg": tex.like("ash", dirt=.4), "Shield": tex.like("walnut", wear=.3, dirt=.4), "Rope": tex.like("rope"), "Iron": tex.like("iron", rust=.3),
    "Antler": [tex.layer(color=tex.ramp(tex.noise("fibres", .03, rough=.6) * .6 + tex.noise("fbm", .08, rough=.6) * .4, ["#5b3d22", "#8a6a43", "#c9b186"]), rough=.55), tex.layer(color="#3a2615", mask=tex.cavity(.006) * .9), tex.layer(color="#e6d6b0", rough=.4, mask=tex.proud(.008) * .8)]}, size=2048)
a.done("mesh", tris=130000)
render("coatstand", of="SM_AntlerCoatStand", light="product", floor="#6d6a66", size=(800, 1200), camera=[{"name": "whole", "turn": -28, "tilt": 6}, {"name": "near", "turn": -30, "tilt": 4, "on": (.03, 0, 1.68), "near": .34}])
