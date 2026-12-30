# A grandfather clock with a birdhouse on top and a drawer of keys
a = Asset("SM_BirdhouseClock")
R = Rng("clock")
W, D = .42, .24
def B(size, at, mat="Oak", bev=.002, grain=None):
    if grain:
        a.box(size, at=at, mat=mat, bev=bev, grain=grain)
    else:
        a.box(size, at=at, mat=mat, bev=bev)
def frame_mould(w, d, z, kind, size, mat="Oak"):
    # a moulding round three sides and the back: closed square path
    a.add(solid.sweep(kind, [(-w / 2, -d / 2, z), (w / 2, -d / 2, z), (w / 2, d / 2, z), (-w / 2, d / 2, z), (-w / 2, -d / 2, z)], size=size), mat)
# plinth with the drawer
B((W, D, .06), (0, 0, .03))
case = solid.box((W - .02, D - .02, .36), at=(0, 0, .24), bev=.002).cut(solid.box((.30, .22, .13), at=(0, -.03, .33)))
a.add(case, "Oak")
# a sunk panel under the drawer
a.add(solid.box((.30, .012, .14), at=(0, -.111, .155), bev=.003).inset(.022, .005, side="front"), "Oak")
frame_mould(W - .02, D - .02, .42, "ogee", .022)
# the drawer, pulled out, full of keys
OUT = -.115
dw = solid.box((.294, .20, .122), at=(0, -.022 + OUT, .330)).cut(solid.box((.272, .176, .12), at=(0, -.020 + OUT, .342)))
a.add(dw, "Pine")
a.add(solid.box((.318, .014, .142), at=(0, -.128 + OUT, .330), bev=.004, seg=3), "Oak")
a.add(solid.lathe([(0, 0), (.011, 0), (.007, .006), (.006, .012), (.013, .020), (.014, .026), (.009, .031), (0, .032)], seg=48), "Brass", at=(0, -.135 + OUT, .330), rot=(90, 0, 0))
def key(kind, k):
    # lies along x, bow at the origin
    s = solid.tube([(.010, 0, 0), (.052, 0, 0)], .0022, seg=16)
    if kind == 0:
        s = s.join(solid.tube([(.0095 * cos(radians(t)), .0095 * sin(radians(t)), 0) for t in range(0, 360, 15)], .0021, seg=12, closed=True))
    elif kind == 1:
        for t in (90, 180, 270):
            s = s.join(solid.tube([(.005 + .0065 * cos(radians(t)) + .0052 * cos(radians(u)), .0065 * sin(radians(t)) + .0052 * sin(radians(u)), 0) for u in range(0, 360, 20)], .0015, seg=10, closed=True))
        s = s.join(solid.ball(.004, at=(.007, 0, 0), seg=20))
    else:
        s = s.join(solid.sheet(rr(.022, .016, .006), [arc(-.002, 0, .004, 0, 340, 16)], .0030, at=(0, 0, -.0015)))
    s = s.join(solid.lathe([(0, 0), (.0036, 0), (.0040, .0015), (.0036, .003), (0, .003)], seg=24, at=(.013, 0, 0), rot=(0, 90, 0)))
    bit = solid.box((.010, .012, .0024), at=(.046, -.007, 0)).cut(solid.box((.0018, .006, .01), at=(.0445, -.012, 0))).cut(solid.box((.0018, .005, .01), at=(.0488, -.0115, 0)))
    return s.join(bit).move(scale=k)
KEYS = [key(0, 1.0), key(1, 1.15), key(2, .9), key(0, 1.35), key(1, .8)]
# let them fall: three layers by hand, each a little higher in the middle
for n in range(64):
    lay = n // 22
    x, y = R.uniform(-.105, .105) - .02, R.uniform(-.078, .070)
    a.add(KEYS[n % 5], ["Iron", "Brass", "Iron", "Steel"][n % 4], at=(x, y - .020 + OUT, .2875 + .0062 * lay + R.uniform(0, .002)), rot=(R.uniform(-9, 9), R.uniform(-9, 9), R.uniform(0, 360)))
# one hangs over the edge on a ribbon
a.add(KEYS[3], "Brass", at=(.095, -.141 + OUT, .372), rot=(0, 88, 90))
a.tube(path.spline([(.095, -.143 + OUT, .378), (.097, -.137 + OUT, .404), (.093, -.110 + OUT, .398), (.085, -.075 + OUT, .315)], 16), .0014, "Ribbon", seg=8)
# trunk: a long case with a glazed door, pendulum and weights behind it
T0, T1, TW, TD = .43, 1.20, .30, .19
back = solid.box((TW, TD, T1 - T0), at=(0, .01, (T0 + T1) / 2), bev=.002).cut(solid.box((TW - .036, TD, T1 - T0 - .04), at=(0, -.018, (T0 + T1) / 2)))
a.add(back, "Oak")
door = solid.box((TW - .012, .020, T1 - T0 - .03), at=(0, -.092, (T0 + T1) / 2), bev=.002)
arch = [(-.092, T0 + .09), (.092, T0 + .09), (.092, T1 - .14)] + [(.092 * cos(radians(t)), T1 - .14 + .060 * sin(radians(t))) for t in range(10, 171, 10)] + [(-.092, T1 - .14)]
door = door.cut(solid.sheet(arch, [], .06, rot=(90, 0, 0), at=(0, -.06, 0)))
a.add(door.bevel(.0025, seg=2, within=[(-.1, -.2, T0 + .05), (.1, 0, T1 - .05)]), "Oak")
a.add(solid.sheet(arch, [], .0025, rot=(90, 0, 0), at=(0, -.092, 0)), "Glass")
a.tube([(0, -.028, 1.17), (0, -.028, .60)], .0030, "Brass", seg=12)
a.lathe([(0, -.006), (.030, -.0055), (.046, -.002), (.047, 0), (.046, .002), (.030, .0055), (0, .006)], "Brass", at=(0, -.028, .60), rot=(90, 0, 0), seg=96)
for (x, z) in [(-.055, .82), (.055, .70)]:
    a.add(solid.cyl(.017, .13, seg=48, at=(x, .005, z)).bevel(.003), "Brass")
    a.tube([(x, .005, z + .06), (x, .005, 1.17)], .0009, "Iron", seg=6)
for s in (-1, 1):
    a.add(solid.cyl(.013, .008, rot=(90, 0, 0), seg=32), "Brass", at=(s * -.128, -.104, .82)) if s == 1 else None
# hood: the dial in an arched case
frame_mould(TW, TD, T1 + .005, "ogee", .030)
H0, H1, HW, HD = 1.235, 1.60, .39, .225
hood = solid.box((HW, HD, H1 - H0), at=(0, 0, (H0 + H1) / 2), bev=.002).cut(solid.cyl(.142, .06, rot=(90, 0, 0), at=(0, -HD / 2, 1.42), seg=96))
a.add(hood, "Oak")
a.add(solid.cyl(.138, .004, rot=(90, 0, 0), at=(0, -HD / 2 + .024, 1.42), seg=96), "Dial")
a.lathe([(.140, 0), (.158, 0), (.160, .004), (.156, .010), (.146, .012), (.140, .006), (.140, 0)], "Brass", at=(0, -HD / 2 + .002, 1.42), rot=(90, 0, 0), seg=96)
NUM = ["XII", "I", "II", "III", "IIII", "V", "VI", "VII", "VIII", "IX", "X", "XI"]
FY = -HD / 2 + .0215
for k in range(12):
    t = radians(90 - 30 * k)
    a.add(solid.text(NUM[k], size=.022, t=.0010, font="serif", mid=True).move(rot=(0, 0, -30 * k)), "Iron", at=(.112 * cos(t), FY, 1.42 + .112 * sin(t)), rot=(90, 0, 0))
for k in range(60):
    t = radians(6 * k)
    a.add(solid.box((.0012 if k % 5 else .0026, .0010, .005)), "Iron", at=(.1305 * sin(t), FY, 1.42 + .1305 * cos(t)), rot=(0, 6 * k, 0))
def hand(l, w, turn, y):
    o = [(-w * .5, -.018), (w * .5, -.018), (w * .35, l * .55), (w * 1.7, l * .68), (w * .4, l * .82), (0, l), (-w * .4, l * .82), (-w * 1.7, l * .68), (-w * .35, l * .55)]
    a.add(solid.sheet(o, [], .0012, rot=(90, 0, 0)).move(rot=(0, turn, 0)), "Iron", at=(0, y, 1.42))
hand(.072, .006, 305, FY - .003)
hand(.108, .0045, 60, FY - .006)
a.add(solid.cyl(.007, .012, rot=(90, 0, 0), at=(0, FY - .004, 1.42), seg=32).bevel(.001), "Brass")
for s in (-1, 1):
    a.lathe([(0, 0), (.015, 0), (.015, .010), (.010, .014), (.011, .05), (.012, .16), (.010, .30), (.014, .304), (.015, .316), (0, .316)], "Oak", at=(s * (HW / 2 - .018), -HD / 2 - .008, H0 + .022), seg=40)
frame_mould(HW, HD, H1 + .002, "crown", .040)
B((HW + .055, HD + .055, .014), (0, 0, H1 + .045))
# the birdhouse: a small house of old boards with a shingled roof, a hole, a perch, a nest
Z = H1 + .052
g = [(-.105, 0), (.105, 0), (.105, .13), (0, .225), (-.105, .13)]
house = solid.sheet(g, [], .17, rot=(90, 0, 0), at=(0, .085, Z)).cut(solid.sheet([(x * .88, .012 + y * .90) for (x, y) in g], [], .146, rot=(90, 0, 0), at=(0, .073, Z)))
house = house.cut(solid.cyl(.0245, .1, rot=(90, 0, 0), at=(0, -.08, Z + .115), seg=48)).grooves(every=.030, axis="z", w=.0022, deep=.0025)
a.add(house, "Board")
for s in (-1, 1):
    for r in range(6):
        for c in range(7):
            u = .010 + r * .0275
            x, z = .125 - u * .74 - .0, Z + .118 + u * .675
            y = -.105 + c * .0345 + (.017 if r % 2 else 0)
            if y > .115:
                continue
            a.add(solid.box((.044, .033 + R.uniform(-.002, .001), .004), bev=.0008), "Shingle", at=(s * x, y, z + .004), rot=(R.uniform(-1.5, 1.5), s * (42 + 5), R.uniform(-3, 3)))
a.tube([(0, -.122, Z + .2365), (0, .122, Z + .2365)], .006, "Shingle", seg=10)
a.add(solid.cyl(.0045, .062, rot=(90, 0, 0), at=(0, -.108, Z + .075), seg=20), "Board")
for k in range(26):
    t = R.uniform(0, 360)
    p = (R.uniform(-.018, .018), -.086 + R.uniform(-.006, .004), Z + .096 + R.uniform(-.004, .012))
    a.tube([p, (p[0] + .014 * cos(radians(t)), p[1] - .010, p[2] + .012 * sin(radians(t)))], .0007, "Straw", seg=5)
a.texture({"Oak": tex.like("oak", wear=.45, dirt=.5, age=.5), "Pine": tex.like("pine", dirt=.4), "Brass": tex.like("brass", wear=.4, dirt=.5, age=.5), "Iron": tex.like("iron", wear=.4, dirt=.4), "Steel": tex.like("steel", wear=.4, rust=.3),
    "Ribbon": tex.like("silk", color="#8e1f26") if False else tex.like("cloth", color="#8e1f26"), "Board": tex.like("paint", under="wood", color="#7fa6a3", wear=.65, dirt=.5), "Shingle": tex.like("shingle"), "Straw": tex.layer(color="#c9a75a", rough=.9),
    "Dial": tex.like("porcelain", color="#ece5d0", dirt=.35)}, size=2048)
a.done()
material("Glass", like="glass")
render("clock", of="SM_BirdhouseClock", light="product", floor="#7d7a75", size=(700, 1300), camera=[{"name": "whole", "turn": -24, "tilt": 7}, {"name": "near", "turn": -14, "tilt": 42, "on": (0, -.13, .33), "near": .16}, {"name": "top", "turn": -20, "tilt": 4, "on": (0, -.05, 1.62), "near": .27}])
