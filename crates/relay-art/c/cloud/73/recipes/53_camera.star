# A camera on three crab legs
a = Asset("SM_CrabCamera")
# the camera: a wooden folding field camera, bellows, brass lens, its middle at z 1.0 of a tripod's height .30
Z = .235
a.add(solid.box((.110, .070, .010), at=(0, 0, Z), bev=.002), "Teak")
a.add(solid.box((.104, .026, .110), at=(0, .030, Z + .062), bev=.0025, seg=3).cut(solid.box((.084, .030, .088), at=(0, .018, Z + .062))), "Teak")
front = solid.box((.080, .009, .084), at=(0, -.028, Z + .050), bev=.002, seg=3).cut(solid.cyl(.022, .1, rot=(90, 0, 0), at=(0, -.028, Z + .054), seg=64))
a.add(front, "Teak")
# bellows: square rings that go in and out, front smaller than back
def bell(u, v):
    k = 18
    n = v * k
    z = abs((n % 1) - .5) * 2
    w = .034 + (.041 - .034) * v - .0045 * z
    h = .035 + (.043 - .035) * v - .0045 * z
    t = u * 4
    s = int(t) % 4
    q = (t - int(t)) * 2 - 1
    c = .82
    (x, y) = [(q, -1), (1, q), (-q, 1), (-1, -q)][s]
    # cut corners, as bellows have them
    if abs(x) > c and abs(y) > c:
        m = (abs(x) + abs(y) - (1 + c)) / 2
        x, y = x - m * (1 if x > 0 else -1), y - m * (1 if y > 0 else -1)
    return (x * w, -.024 + .044 * v, Z + .052 + .010 * v + y * h)
a.add(solid.surface(bell, nu=64, nv=108, close_u=True).thicken(.0008), "Leather")
# lens in brass, with a ring to turn, an iris, glass
lens = xf((0, -.0325, Z + .054), (90, 0, 0))
a.add(solid.lathe([(.0205, 0), (.029, 0), (.030, .0015), (.029, .004), (.0225, .0045), (.0225, .012), (.0245, .013), (.0245, .021), (.0225, .022), (.0225, .031), (.0262, .035), (.0268, .040), (.0245, .0405), (.0215, .036), (.0205, .030), (.0205, 0)], seg=112), "Brass", m=lens)
a.add(solid.cyl(.0246, .0062, seg=72, at=(0, 0, .017)).cut(solid.cyl(.0235, .1, seg=48)).cut(solid.box((.0010, .004, .02), at=(.0252, 0, .017)).around(48)), "Brass", m=lens)
a.add(solid.lathe([(0, .0310), (.008, .0302), (.015, .0278), (.0205, .024), (.0205, .021), (0, .021)], seg=96), "Glass", m=lens)
a.add(solid.cyl(.0205, .001, seg=48, at=(0, 0, .010)).cut(solid.sheet([(.0085 * cos(radians(t)), .0085 * sin(radians(t))) for t in range(0, 360, 45)], [], .1, at=(0, 0, 0))), "Black", m=lens)
a.add(solid.cyl(.0204, .001, seg=48, at=(0, 0, .002)), "Black", m=lens)
for k in range(6):
    t = radians(60 * k + 30)
    a.add(solid.bolt(.0011, .003, head="flat").move(rot=(180, 0, 0)) if False else solid.ball((.0015, .0015, .0006), seg=14), "Brass", at=lens.point((.0262 * cos(t), .0262 * sin(t), .0042)), rot=(90, 0, 0))
# knobs, rails, a leather handle, a ground glass behind
for s in (-1, 1):
    a.box((.004, .066, .006), at=(s * .046, -.002, Z + .008), mat="Brass", bev=.0006)
    a.add(solid.cyl(.0070, .007, rot=(0, 90, 0), seg=40).grooves(every=.0015, axis="x", w=.0005, deep=.0004), "Brass", at=(s * .0595, -.024, Z + .002))
    a.add(solid.sheet([(-.004, 0), (.004, 0), (.003, .052), (-.003, .052)], [], .0014, rot=(90, 0, 90)), "Brass", at=(s * .0412 - .0007, -.028, Z + .004))
a.box((.088, .003, .092), at=(0, .0445, Z + .062), mat="Frost", bev=.0006)
a.tube(path.spline([(-.030, .030, Z + .116), (-.022, .030, Z + .127), (0, .030, Z + .131), (.022, .030, Z + .127), (.030, .030, Z + .116)], 20), .0033, "Leather", seg=14)
for s in (-1, 1):
    a.add(solid.box((.010, .010, .004), bev=.001), "Brass", at=(s * .030, .030, Z + .1185))
# the crab's own shell as the tripod head
sh = solid.clay(fine=.0009).ball((0, 0, Z - .016), (.056, .044, .0135)).ball((0, -.006, Z - .012), (.050, .034, .012), join=.01)
for k in range(9):
    x = -.044 + .011 * k
    y = -.040 * sqrt(max(0, 1 - pow(x / .062, 2))) - .002
    sh = sh.limb([(x * .96, y * .92, Z - .016, .0040), (x * 1.06, y * 1.10, Z - .0155, .0008)], join=.003)
sh = sh.swell([(.012, .0022, [(-.030, -.012, Z), (-.012, .010, Z), (0, .016, Z)]), (.012, .0022, [(.030, -.012, Z), (.012, .010, Z), (0, .016, Z)]), (.006, -.0016, [(-.018, -.022, Z), (0, -.006, Z), (.018, -.022, Z)])])
R = Rng("crab")
sh = sh.push(tex.noise("spots", .004, share=.35) * .0006)
a.add(sh, "Shell")
# a leg: four segments, each a flattened, ridged, swollen piece, with pinched joints
def leg(turn, seed):
    d = (cos(radians(turn)), sin(radians(turn)), 0)
    n = (-d[1], d[0], 0)
    def p(r, z, side=0):
        return (d[0] * r + n[0] * side, d[1] * r + n[1] * side, z)
    J = [p(.038, Z - .020), p(.066, Z - .014), p(.150, Z + .030), p(.205, Z - .060), p(.232, .000)]
    c = solid.clay(fine=.0010)
    # coxa
    c = c.limb([J[0] + (.0125,), vec.lerp(J[0], J[1], .5) + (.0120,), J[1] + (.0100,)], join=.003)
    # merus: long, deep, flattened
    m = [vec.lerp(J[1], J[2], u) for u in (0, .12, .35, .65, .88, 1)]
    c = c.limb([(q[0], q[1], q[2] + .004 * sin(pi * u), r, r * .62) for (q, r, u) in zip(m, [.0070, .0110, .0145, .0140, .0115, .0085], (0, .12, .35, .65, .88, 1))], up=n, join=.002)
    # carpus and propodus
    k1 = vec.lerp(J[2], J[3], .34)
    c = c.limb([J[2] + (.0088, .0068), vec.lerp(J[2], J[3], .17) + (.0112, .0082), k1 + (.0082, .0066)], up=n, join=.002)
    c = c.limb([k1 + (.0074, .0058), vec.lerp(J[2], J[3], .62) + (.0098, .0066), J[3] + (.0066, .0052)], up=n, join=.002)
    # dactyl: a curved spike
    c = c.limb([J[3] + (.0068, .0052), vec.add(vec.lerp(J[3], J[4], .35), (d[0] * .008, d[1] * .008, 0)) + (.0060, .0048), vec.add(vec.lerp(J[3], J[4], .75), (d[0] * .006, d[1] * .006, 0)) + (.0036, .0030), J[4] + (.0008,)], up=n, join=.002)
    # spines along the upper edges
    q = Rng("leg%d" % seed)
    for (A, B, cnt, o) in [(J[1], J[2], 7, .0125), (J[2], J[3], 6, .0088)]:
        w = vec.norm(vec.cross(vec.sub(B, A), n))
        w = vec.mul(w, 1 if w[2] + .3 * (w[0] * d[0] + w[1] * d[1]) > 0 else -1)
        for j in range(cnt):
            b = vec.add(vec.lerp(A, B, (j + .8) / (cnt + .6)), vec.mul(w, o * .8))
            c = c.limb([b + (.0024,), vec.add(b, vec.add(vec.mul(w, .0075), vec.mul(vec.norm(vec.sub(B, A)), .003))) + (.0004,)], join=.0016)
    return c.push(tex.noise("spots", .0035, share=.4, seed=seed) * .0005)
def zip(a1, b1, c1):
    return [(a1[i], b1[i], c1[i]) for i in range(len(a1))]
for (k, t) in enumerate([-90, 30, 150]):
    a.add(leg(t, k + 1), "Shell")
    d = (cos(radians(t)), sin(radians(t)))
    a.add(solid.cyl(.0135, .006, seg=40).bevel(.001), "Brass", at=(d[0] * .040, d[1] * .040, Z - .0205), rot=(0, 78, t))
a.texture({"Teak": tex.like("mahogany", wear=.45, dirt=.4), "Leather": tex.like("leather", color="#33100e", wear=.35), "Brass": tex.like("brass", wear=.4, dirt=.45, age=.4), "Black": tex.layer(color="#0c0c0d", rough=.5), "Frost": tex.layer(color="#cfd6d4", rough=.6),
    "Shell": [tex.layer(color=tex.ramp(tex.noise("fbm", .03, rough=.65, warp=.3) * .7 + tex.noise("spots", .004, share=.4) * .35, ["#7a2413", "#b8411f", "#dd7a3c", "#efc08c"]), rough=.38, height=tex.noise("fbm", .002, rough=.7) * .0001), tex.layer(color="#f1d6ad", mask=tex.proud(.004) * .55), tex.layer(color="#4a1a10", mask=tex.cavity(.004) * .8)]}, size=2048)
a.done(tris=90000)
material("Glass", like="optic")
render("camera", of="SM_CrabCamera", light="product", floor="#7d7a75", size=(1000, 1000), camera=[{"name": "whole", "turn": 32, "tilt": 10}, {"name": "near", "turn": 24, "tilt": 8, "on": (0, -.02, Z + .04), "near": .075}])
