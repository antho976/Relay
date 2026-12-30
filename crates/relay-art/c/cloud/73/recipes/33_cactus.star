# A music box with a cactus instead of a dancer
a = Asset("SM_CactusBox")
W, D, HH = .150, .110, .062
# the box, lined with felt, its lid standing open
box = solid.box((W, D, HH), at=(0, 0, HH / 2 + .006), bev=.003, seg=3).cut(solid.box((W - .014, D - .014, HH), at=(0, 0, HH / 2 + .042), bev=.001))
a.add(box, "Wood")
for (sx, sy) in [(-1, -1), (1, -1), (-1, 1), (1, 1)]:
    a.lathe([(0, 0), (.007, 0), (.0095, .003), (.009, .007), (.006, .009), (0, .009)], "Brass", at=(sx * (W / 2 - .012), sy * (D / 2 - .012), 0), seg=40)
a.box((W - .016, D - .016, .003), at=(0, 0, .0435), mat="Felt", bev=.0008)
LID = xf((0, D / 2, HH + .0065), (-104, 0, 0))
lid = solid.box((W, D, .016), at=(0, -D / 2, .008), bev=.003, seg=3).cut(solid.box((W - .014, D - .014, .012), at=(0, -D / 2, .003), bev=.001))
a.add(lid, "Wood", m=LID)
a.add(solid.box((W - .020, D - .020, .0015), at=(0, -D / 2, .0095)), "Mirror", m=LID)
a.add(solid.sheet(rr(W - .014, D - .014, .003), [rr(W - .034, D - .034, .003)], .002, at=(0, -D / 2, .0070)).bevel(.0006), "Felt", m=LID)
# inlay on the front: a desert in two woods
for (pts, mat) in [([(-.055, 0), (.055, 0), (.055, .006), (.030, .012), (.010, .008), (-.015, .017), (-.040, .009), (-.055, .013)], "Light"),]:
    a.add(solid.sheet(pts, [], .0012, rot=(90, 0, 0)), mat, at=(0, -D / 2 + .0006, .018))
a.add(solid.cyl(.0085, .0012, rot=(90, 0, 0), seg=48), "Brass", at=(.026, -D / 2, .046))
for s in (-1, 1):
    a.add(solid.cyl(.0022, .012, rot=(0, 90, 0), seg=20), "Brass", at=(s * .045, D / 2 + .0015, HH + .006))
# the key at its side
a.tube([(W / 2 - .002, 0, .034), (W / 2 + .022, 0, .034)], .0028, "Brass", seg=20)
for s in (-1, 1):
    a.add(solid.sheet([(.0100 * cos(radians(t)), .0085 * sin(radians(t))) for t in range(0, 360, 12)], [[(.0050 * cos(radians(t)), .0042 * sin(radians(t))) for t in range(0, 360, 20)]], .0026).bevel(.0007), "Brass", at=(W / 2 + .024, s * .0092, .034), rot=(90, 0, 90))
# the works, seen in a window of the felt: drum with pins, comb, a small gear
a.add(solid.cyl(.0105, .056, rot=(0, 90, 0), at=(-.022, .026, .050), seg=64).bevel(.0008), "Brass")
R = Rng("tune")
for k in range(110):
    t = R.uniform(-10, 190)
    x = -.047 + .0028 * R.randint(0, 17)
    a.add(solid.cyl(.00045, .0018, seg=6), "Steel", at=(x, .026 + .0110 * cos(radians(t)), .050 + .0110 * sin(radians(t))), rot=(-(90 - t) if False else t - 90, 0, 0))
for k in range(18):
    x = -.047 + .0028 * k
    a.box((.0021, .012 + .0004 * k, .0009), at=(x, .0078 - .0002 * k, .0565), mat="Steel", bev=.0002)
a.box((.056, .012, .0050), at=(-.022, -.004, .0540), mat="Steel", bev=.0006)
for x in (-.042, -.022, -.002):
    a.add(solid.bolt(.0020, .004, head="round").move(rot=(180, 0, 0)), "Brass", at=(x, -.005, .0565))
a.add(solid.gear(30, .0007, .003, hole=.002), "Brass", at=(.0085, .026, .050), rot=(0, 90, 0))
# turntable, where the dancer would be
TX, TY = .036, -.010
a.lathe([(0, .044), (.0275, .044), (.0285, .046), (.0275, .049), (.0240, .050), (.0235, .054), (0, .054)], "Brass", at=(TX, TY, 0), seg=96)
# a skirt round its foot: tulle as a dancer has
def tulle(k):
    def f(u, v):
        t = 2 * pi * u
        r = .0065 + (.0235 - .003 * k) * v
        return (TX + r * cos(t), TY + r * sin(t), .0800 + .0022 * k - .0045 * v * v + .0024 * v * sin(t * (21 + 2 * k) + k))
    return solid.surface(f, nu=180, nv=6, close_u=True).thicken(.00025)
for k in range(3):
    a.add(tulle(k), "Tulle")
# the cactus: ribbed, on one leg as it were, two arms up like a dancer's
def ribbed(line, r, ribs):
    # a ribbed column along a line, closed by a round top
    P = path.spline(line, 30)
    loops = []
    for i, p in enumerate(P):
        t = i / (len(P) - 1)
        q = P[min(len(P) - 1, i + 1)] if i < len(P) - 1 else p
        o = P[max(0, i - 1)]
        d = vec.norm(vec.sub(q, o))
        side = vec.norm(vec.cross(d, (0, 1, 0)))
        up = vec.cross(side, d)
        k = r * (1 if t < .82 else sqrt(max(.0004, 1 - pow((t - .82) / .18, 2)))) * (.80 + .20 * min(1, t / .2))
        loops.append([vec.add(p, vec.add(vec.mul(side, k * (1 + .13 * cos(ribs * g)) * cos(g)), vec.mul(up, k * (1 + .13 * cos(ribs * g)) * sin(g)))) for g in [2 * pi * j / (ribs * 8) for j in range(ribs * 8)]])
    return (loops, P, r, ribs)
parts = [ribbed([(TX, TY, .053), (TX + .002, TY, .080), (TX - .001, TY, .110), (TX, TY, .146)], .0112, 12),
         ribbed([(TX - .006, TY, .098), (TX - .019, TY, .101), (TX - .024, TY, .112), (TX - .018, TY, .134), (TX - .007, TY, .158)], .0050, 8),
         ribbed([(TX + .006, TY, .104), (TX + .020, TY, .108), (TX + .026, TY, .120), (TX + .022, TY, .138), (TX + .010, TY, .157)], .0050, 8)]
for (loops, P, r, ribs) in parts:
    a.loft(loops, "Cactus")
    # spines: a star on each rib, every few millimetres
    for i in range(4, len(loops) - 2, 2):
        L, c = loops[i], P[i]
        for j in range(ribs):
            q = L[j * 8]
            n = vec.norm(vec.sub(q, c))
            for m in range(4):
                w = vec.norm(vec.add(n, (R.uniform(-.7, .7), R.uniform(-.7, .7), R.uniform(-.7, .7))))
                a.tube([q, vec.add(q, vec.mul(w, .0030))], lambda t: .00013 * (1 - .8 * t), "Spine", seg=3)
# a flower on its head, for a tiara
for (n, l, up, z) in [(8, .0085, 35, .1455), (6, .0065, 62, .1465)]:
    for k in range(n):
        t = radians(360 * k / n + (20 if n == 6 else 0))
        def pet(u, v):
            s = (u - .5) * 2 * .0026 * pow(sin(pi * min(1, .1 + .82 * v)), .7)
            q = l * v
            x, h = q * cos(radians(up) * (1 - .4 * v)), q * sin(radians(up) * (1 - .4 * v))
            return (TX + x * cos(t) - s * sin(t), TY + x * sin(t) + s * cos(t), z + h + s * s * 90)
        a.add(solid.surface(pet, nu=4, nv=7).thicken(.0002), "Petal")
a.add(solid.ball((.0022, .0022, .0026), at=(TX, TY, .148), seg=20), "Heart")
a.texture({"Wood": tex.like("walnut", wear=.4, dirt=.4), "Light": tex.like("ash"), "Felt": tex.like("felt", color="#7c1f2c", dirt=.3), "Brass": tex.like("brass", wear=.35, dirt=.4), "Steel": tex.like("steel", kind="polished"),
    "Mirror": tex.layer(color="#dfe5e6", metal=1, rough=.04),
    "Cactus": [tex.layer(color=tex.ramp(tex.noise("fbm", .02, rough=.6), ["#3f6b35", "#5d8a45", "#7aa35a"]), rough=.55, height=tex.noise("fbm", .002, rough=.6) * .0001), tex.layer(color="#a9bf7a", mask=tex.edge(.0015) * .5), tex.layer(color="#2c4a26", mask=tex.cavity(.003) * .7)],
    "Spine": tex.layer(color="#efe2b8", rough=.5), "Petal": tex.layer(color="#e2468c", rough=.45), "Heart": tex.layer(color="#f2c33a", rough=.7),
    "Tulle": tex.layer(color="#f3d9e2", rough=.7)}, size=2048)
a.done()
material("Tulle", like="veil")
render("cactus", of="SM_CactusBox", light="product", floor="#7d7a75", size=(1000, 1000), camera=[{"name": "whole", "turn": 26, "tilt": 24}, {"name": "near", "turn": 18, "tilt": 22, "on": (TX, TY, .115), "near": .05}])
