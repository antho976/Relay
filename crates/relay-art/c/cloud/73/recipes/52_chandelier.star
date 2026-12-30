# A chandelier of upside down wine bottles and bicycle chain
a = Asset("SM_BottleChandelier")
R = Rng("wine")
# bottle, mouth down, hung by its neck: cut off at the foot, so a bell of glass; origin at the mouth
OUT = [(.0145, 0), (.0150, .004), (.0150, .016), (.0138, .019), (.0142, .060), (.0165, .085), (.0260, .112), (.0355, .135), (.0372, .150), (.0375, .245)]
def bottle():
    inn = [(r - .0024, z) for (r, z) in OUT]
    return solid.lathe(OUT + [(.0363, .2462), (.0351, .245)] + [p for p in reversed(inn)] + [OUT[0]], seg=80)
B = bottle()
# bicycle chain: two plates a link, rollers between; links by turns inner and outer
P = .0127
def eight(w, r):
    o = []
    for t in range(-60, 241, 20):
        o.append((-r * sin(radians(t)) * -1 * 0 + P / 2 + r * cos(radians(t - 90)), r * sin(radians(t - 90))) if False else None)
    up = [(P / 2 + r * cos(radians(t)), r * sin(radians(t))) for t in range(-110, 111, 44)]
    dn = [(-P / 2 + r * cos(radians(t)), r * sin(radians(t))) for t in range(70, 291, 44)]
    return up + [(0, r * .66)] + dn + [(0, -r * .66)]
def plate(z):
    return solid.sheet(eight(0, .0041), [], .0011, at=(0, 0, z))
inner = plate(.0024).add(plate(-.0035))
outer = plate(.0037).add(plate(-.0048))
pin = solid.cyl(.0042, .0048, seg=10).add(solid.cyl(.0018, .0112, seg=6))
def bike(line, flip=False):
    # along a line; the links lie in the plane of the line's own bend, z of the plates to the side
    n = int(path.length(line) / P)
    pts = path.even(line, n + 1)
    for i in range(n):
        p, q = pts[i], pts[i + 1]
        d = vec.norm(vec.sub(q, p))
        side = vec.norm(vec.cross(d, (0, 0, 1))) if abs(d[2]) < .98 else ((0, 1, 0) if flip else (1, 0, 0))
        up = vec.cross(side, d)
        # turn that takes x to d and z to side: by angles, as nothing takes three ways
        pitch = degrees(asin(-d[2]))
        yaw = degrees(atan2(d[1], d[0]))
        c = vec.lerp(p, q, .5)
        a.add(inner if i % 2 else outer, "Chain", at=c, rot=(90, pitch, yaw))
        a.add(pin, "Steel", at=p, rot=(90, pitch, yaw))
def asin(v):
    v = max(-1, min(1, v))
    return atan2(v, sqrt(max(0, 1 - v * v)))
# the ring: a bicycle rim with its hub and spokes, bottles below it
RR, ZR = .285, .62
a.lathe([(RR - .011, ZR - .010), (RR + .008, ZR - .012), (RR + .011, ZR - .009), (RR + .007, ZR - .004), (RR + .007, ZR + .004), (RR + .011, ZR + .009), (RR + .008, ZR + .012), (RR - .011, ZR + .010), (RR - .014, ZR), (RR - .011, ZR - .010)], "Rim", seg=96)
a.lathe([(0, -.040), (.008, -.040), (.008, -.034), (.026, -.032), (.027, -.028), (.014, -.022), (.012, 0), (.014, .022), (.027, .028), (.026, .032), (.008, .034), (.008, .046), (0, .046)], "Rim", at=(0, 0, ZR), seg=64)
for k in range(32):
    t0 = radians(360 * k / 32)
    s = 1 if k % 2 else -1
    t1 = t0 + radians(42) * (1 if (k // 2) % 2 else -1)
    a.tube([(.024 * cos(t1), .024 * sin(t1), ZR + s * .029), ((RR - .012) * cos(t0), (RR - .012) * sin(t0), ZR)], .0010, "Steel", seg=6)
# three chains up to a hook, a swag of chain between every two bottles
TOP = 1.02
for k in range(3):
    t = radians(120 * k + 15)
    bike([(RR * cos(t), RR * sin(t), ZR + .012), (.014 * cos(t), .014 * sin(t), TOP)])
a.tube([(.016 * cos(radians(t)), 0, TOP + .006 + .016 * sin(radians(t))) for t in range(0, 360, 15)], .0035, "Rim", seg=14, closed=True)
N = 8
for k in range(N):
    t = radians(360 * k / N)
    u = radians(360 * (k + 1) / N)
    c = (RR * cos(t), RR * sin(t))
    # socket: a cork in the mouth with a brass cap, on a bracket of a cut cog
    a.add(B, "Glass" if k % 2 else "BrownGlass", at=(c[0], c[1], ZR - .070), rot=(180, 0, 0))
    a.add(solid.cyl(.0118, .030, r2=.0126, seg=40), "Cork", at=(c[0], c[1], ZR - .066))
    a.lathe([(0, 0), (.017, 0), (.0185, .002), (.0185, .010), (.012, .016), (.006, .020), (.006, .062), (0, .062)], "Brass", at=(c[0], c[1], ZR - .066), seg=48)
    a.add(solid.gear(22, .0021, .0030, hole=.007).cut(solid.cyl(.0045, .1, seg=16, at=(.0145, 0, 0)).around(5)), "Steel", at=(c[0], c[1], ZR - .050))
    # the lamp in it
    a.lathe([(0, 0), (.0080, 0), (.0080, .014), (.0060, .018), (0, .018)], "Brass", at=(c[0], c[1], ZR - .094), seg=32, rot=(0, 0, 0))
    a.lathe([(0, 0), (.0055, .002), (.0120, .020), (.0150, .034), (.0130, .048), (.0070, .055), (0, .057)], "Bulb", at=(c[0], c[1], ZR - .092), rot=(180, 0, 0), seg=40)
    hang = path.hang((c[0] * .985, c[1] * .985, ZR - .012), (RR * .985 * cos(u), RR * .985 * sin(u), ZR - .012), slack=.10)
    bike(hang)
# in the middle a big bottle, straight down
a.add(B.move(scale=1.30), "Glass", at=(0, 0, ZR - .080), rot=(180, 0, 0))
a.add(solid.cyl(.0155, .046, seg=40), "Cork", at=(0, 0, ZR - .074))
a.lathe([(0, 0), (.0075, .002), (.016, .026), (.020, .046), (.017, .062), (.009, .071), (0, .073)], "Bulb", at=(0, 0, ZR - .098), rot=(180, 0, 0), seg=40)
a.lathe([(0, 0), (.022, 0), (.022, .012), (.010, .020), (0, .020)], "Brass", at=(0, 0, ZR - .062), seg=48)
a.texture(alike=True, mats={"Rim": tex.like("chrome", wear=.4, dirt=.5, rust=.3), "Chain": tex.like("steel", wear=.6, dirt=.7, rust=.45), "Steel": tex.like("steel", wear=.5, dirt=.4, rust=.2), "Cork": tex.like("cork"), "Brass": tex.like("brass", wear=.4, dirt=.4)}, size=2048)
a.done()
material("Glass", glass=1, ior=1.5, color="#3f7d3a", depth=.012)
material("BrownGlass", glass=1, ior=1.5, color="#8a5a1e", depth=.012)
material("Bulb", glow="#ffce86", power=10)
render("chandelier", of="SM_BottleChandelier", light="product", background="#3a3835", floor="shadow", size=(1000, 1000), camera=[{"name": "whole", "turn": 20, "tilt": -8}, {"name": "near", "turn": 10, "tilt": 6, "on": (0, -.28, .56), "near": .13}])
