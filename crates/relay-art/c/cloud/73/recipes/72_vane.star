# A weather vane with a frying pan and an egg
a = Asset("SM_PanVane")
# a slate ridge it stands on, a post, the four letters
a.add(solid.cyl(.0065, .432, seg=20, at=(0, 0, .216)), "Iron")
a.lathe([(0, 0), (.060, 0), (.062, .003), (.055, .008), (.022, .014), (.013, .034), (.011, .040), (0, .040)], "Iron", seg=64)
for k in range(4):
    t = radians(90 * k + 45)
    a.add(solid.bolt(.0040, .010, head="hex").move(rot=(180, 0, 0)), "Iron", at=(.047 * cos(t), .047 * sin(t), .014))
def scroll(m, k):
    pts = []
    for j in range(44):
        t = 2 * pi * 1.35 * j / 43
        q = .026 * (1 - .72 * j / 43)
        pts.append((.052 + q * sin(t) * k, 0, .052 - .026 * 1 + q * cos(t) - .0))
    return pts
for k in range(4):
    m = xf((0, 0, .200), (0, 0, 90 * k))
    a.tube([m.point((0, 0, 0)), m.point((.150, 0, 0))], .0036, "Iron", seg=12)
    s = [m.point((.010, 0, -.058)), m.point((.030, 0, -.052)), m.point((.052, 0, -.030)), m.point((.062, 0, -.004))]
    a.tube(path.spline(s, 14), .0024, "Iron", seg=10)
    a.tube([m.point((.066 + .011 * (1 - .6 * j / 24) * sin(j * .36), 0, -.013 + .011 * (1 - .6 * j / 24) * cos(j * .36))) for j in range(25)], .0020, "Iron", seg=8)
    L = "ENWS"[k]
    a.add(solid.text(L, size=.050, t=.004, font="serif", mid=True).bevel(.0006, seg=1), "Gold", at=m.point((.176, 0, 0)), rot=(90, 0, 90 * k + (0 if k in (0, 3) else 180)))
a.lathe([(0, -.012), (.012, -.012), (.016, -.004), (.016, .004), (.012, .012), (0, .012)], "Gold", at=(0, 0, .200), seg=40)
a.add(solid.ball(.021, at=(0, 0, .300), seg=48), "Gold")
# the vane turns above: an arrow whose point is a fork, its tail the pan, on edge to the wind
YAW = 24
V = xf((0, 0, .415), (0, 0, YAW))
a.lathe([(0, -.016), (.0095, -.016), (.0115, -.012), (.0115, .012), (.0095, .016), (0, .016)], "Iron", at=(0, 0, .415), seg=40)
a.tube([V.point((-.10, 0, 0)), V.point((.160, 0, 0))], .0040, "Iron", seg=14)
fork = [(0, .004), (.030, .004), (.046, .016), (.052, .020)]
o = [(.150, .0045), (.176, .0060), (.188, .0165), (.236, .0165), (.240, .0145), (.236, .0125), (.196, .0118), (.194, .0065), (.236, .0060), (.240, .0040), (.236, .0020), (.194, .0014)]
o = o + [(x, -y) for (x, y) in reversed(o)]
a.add(solid.sheet(o, [], .0032, rot=(90, 0, 0), at=(0, .0016, 0), bev=.0007), "Iron", m=V)
# the pan: seen as a disc against the sky; its face to -y, handle along the arrow
PC, PR = (-.190, 0, .012), .092
pan = solid.lathe([(0, 0), (PR * .78, 0), (PR * .84, .003), (PR, .024), (PR + .0022, .0245), (PR + .0022, .0215), (PR * .87, -.0005), (PR * .80, -.0038), (0, -.0038)], seg=128)
PF = xf(V.point(PC), (90, 0, YAW))
a.add(pan.dense(.012).dents(size=.03, deep=.0008, share=.25, seed=3), "Pan", m=PF)
h = path.spline([(PR - .002, 0, .017), (PR + .020, 0, .022), (PR + .060, 0, .018), (PR + .102, 0, .010)], 24)
a.add(solid.sweep(rr(.018, .0055, .0025), h, scale=lambda t: .85 + .35 * t).join(solid.cyl(.0060, .005, at=(PR + .016, 0, .021), seg=20)), "Pan", m=PF)
for y in (-.006, .006):
    a.add(solid.ball((.0030, .0030, .0018), at=(PR * .955, y, .0205), seg=14), "Iron", m=PF)
# the egg: white that ran, crisp at the rim, a yolk like the sun with rays in the white
def egg(u, v):
    t = 2 * pi * u
    edge = .058 + .0065 * sin(3 * t + .5) + .0042 * sin(5 * t + 2) + .0022 * sin(11 * t)
    q = edge * v
    z = .0044 * (1 - pow(v, 5)) + .0010 * sin(t * 9 + v * 6) * pow(v, 3) + .0012 * pow(v, 10) * (1 + sin(t * 23))
    return (q * cos(t) + .006, q * sin(t) - .004, max(.0004, z))
a.add(solid.surface(egg, nu=180, nv=40, close_u=True).thicken(-.0008), "White", m=PF)
yolk = solid.lathe([(0, 0), (.0205, 0), (.0215, .0020), (.0200, .0065), (.0150, .0105), (.0080, .0128), (0, .0136)], seg=64)
a.add(yolk, "Yolk", m=PF, at=(0, 0, 0)) if False else a.add(yolk.move(at=(.002, .002, .0030)), "Yolk", m=PF)
# counterweight of it all: a pepper pot on the arrow; at the top a hen that looks for her egg
hen = solid.clay(unit=.001, seen="front", at=(100, 200), fine=.0006)
hen = hen.limb([(58, 118, 0, 10, 4), (74, 142, 0, 21, 15), (98, 150, 0, 25, 19), (122, 138, 0, 20, 15), (134, 112, 0, 11, 9), (138, 96, 0, 9, 8)], join=6)
hen = hen.limb([(62, 124, 0, 7, 3), (46, 104, 0, 8, 2.5), (40, 88, 0, 3, 1.5)], join=5).limb([(66, 126, 0, 7, 3), (56, 100, 0, 7, 2.5), (54, 84, 0, 3, 1.5)], join=5)
hen = hen.limb([(145, 96, 0, 3.5), (156, 101, 0, .9)], join=2).ball((140, 92, 7.5), 1.6, join=.5, both=True)
for (x, y, r) in [(132, 85, 3.2), (138, 82, 3.6), (144, 85, 2.6)]:
    hen = hen.ball((x, y, 0), (r, r * 1.3, 1.6), join=1.5)
hen = hen.limb([(146, 104, 0, 2.2, 1.6), (146, 112, 0, 2.8, 1.6)], join=1.5)
hen = hen.swell([(13, 2.4, [(78, 136), (98, 146), (112, 150)])]).draw([(2.2, -1.3, [(80, 128), (100, 134), (118, 146)]), (2.0, -1.2, [(80, 140), (98, 148), (112, 156)]), (1.8, -1.1, [(84, 150), (98, 157), (108, 162)])])
hen = hen.limb([(92, 168, 0, 4), (92, 190, 0, 2.6)], join=3).limb([(106, 168, 0, 4), (106, 190, 0, 2.6)], join=3)
a.add(hen, "Gold", at=V.point((.050, 0, .008)), rot=(0, 0, YAW))
a.lathe([(0, 0), (.0085, 0), (.0075, .006), (.010, .012), (.008, .022), (.003, .030), (0, .040)], "Gold", at=(0, 0, .431), seg=32)
a.texture({"Iron": tex.like("iron", wear=.4, rust=.45, dirt=.3), "Gold": tex.like("gold", wear=.45, dirt=.5, age=.5), "Pan": tex.like("iron", color="#1d1c1c", wear=.4, rust=.15), 
    "White": [tex.layer(color="#f4f1e8", rough=.25), tex.layer(color="#a8672a", rough=.5, mask=tex.ball(PF.point((.006, -.004, 0)), .062).step(.80, 1.0) * tex.noise("fbm", .008, rough=.7).step(.35, .6))], "Yolk": tex.layer(color="#f0940c", rough=.14)}, size=2048)
a.done(tris=70000)
render("vane", of="SM_PanVane", light="day", floor="#8d938f", size=(900, 1000), camera=[{"name": "whole", "turn": 8, "tilt": 2}, {"name": "near", "turn": 12, "tilt": 4, "on": V.point((-.16, 0, .015)), "near": .10}])
