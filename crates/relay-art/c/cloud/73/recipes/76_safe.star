# A safe with a porthole door and a hay stuffing coming out
a = Asset("SM_HaySafe")
R = Rng("hay")
W, D, HH = .46, .40, .52
Z0 = .045
# the box of plate, thick walls, open in front by a round hole
box = solid.box((W, D, HH), at=(0, 0, Z0 + HH / 2), bev=.010, seg=3)
cav = solid.box((W - .09, D - .07, HH - .09), at=(0, -.005, Z0 + HH / 2), bev=.004)
CZ = Z0 + HH / 2
FY = -D / 2
hole = solid.cyl(.150, .12, rot=(90, 0, 0), at=(0, FY, CZ), seg=96)
box = box.cut(cav).cut(hole)
a.add(box.dense(.03).dents(size=.10, deep=.0016, share=.2, seed=2), "Green", ) if False else a.add(box.bevel(.003, within=[(-.17, -.3, CZ - .17), (.17, -.15, CZ + .17)]), "Green")
for (sx, sy) in [(-1, -1), (1, -1), (-1, 1), (1, 1)]:
    a.lathe([(0, 0), (.030, 0), (.032, .004), (.026, .012), (.020, .018), (.024, .030), (.034, .040), (.034, .047), (0, .047)], "Iron", at=(sx * (W / 2 - .045), sy * (D / 2 - .045), 0), seg=48)
# riveted straps over the edges
for z in (Z0 + .035, Z0 + HH - .035):
    a.add(solid.box((W + .008, .005, .040), at=(0, FY - .0015, z), bev=.0012), "Iron")
    for k in range(9):
        a.add(solid.ball((.0065, .0042, .0065), seg=18), "Iron", at=(-.20 + .05 * k, FY - .004, z))
# the frame of the porthole: brass ring with bolts, a hinge at the left, dogs round it
F = xf((0, FY, CZ), (90, 0, 0))
a.add(solid.lathe([(.146, -.030), (.150, .000), (.190, .000), (.193, .004), (.191, .012), (.180, .016), (.158, .016), (.152, .010), (.146, .008), (.146, -.030)], seg=128), "Brass", m=F)
for k in range(16):
    t = radians(22.5 * k + 11)
    a.add(solid.bolt(.0050, .014, head="hex").move(rot=(180, 0, 0), at=(.1855 * cos(t), .1855 * sin(t), .013)), "Brass", m=F)
# the door: a ship's porthole, swung open to the left, thick glass in it
OPEN = 112
HX, HY = -.192, FY - .022
DM = xf((HX, HY, CZ), (0, 0, -OPEN))
def dp(x, y, z):
    return DM.point((x, y, z))
dr = solid.lathe([(.118, -.012), (.172, -.012), (.176, -.008), (.176, .008), (.170, .014), (.150, .018), (.128, .018), (.120, .012), (.118, .006), (.118, -.012)], seg=128).move(rot=(90, 0, 0), at=(.192, 0, 0))
a.add(dr, "Brass", m=DM)
gl = solid.lathe([(0, -.006), (.121, -.006), (.121, .004), (.10, .0065), (0, .009)], seg=112).move(rot=(90, 0, 0), at=(.192, 0, 0))
a.add(gl, "Glass", m=DM)
for z in (-.055, .055):
    a.add(solid.cyl(.0105, .040, seg=32, at=(0, 0, z)).bevel(.0015), "Brass", m=DM)
    a.add(solid.box((.050, .012, .026), at=(.024, 0, z), bev=.002), "Brass", m=DM)
    a.box((.030, .020, .026), at=(HX + .010, HY + .014, CZ + z), mat="Brass", bev=.002)
a.add(solid.cyl(.0052, .165, seg=20), "Steel", at=(HX, HY, CZ))
# on the door: dial, and a wheel of five spokes
W1 = xf(dp(.192 + .147, -.018, 0), (90, 0, -OPEN))
a.add(solid.cyl(.0155, .010, seg=64, at=(0, 0, .005)).bevel(.0012), "Steel", m=W1)
a.add(solid.cyl(.010, .012, seg=48, at=(0, 0, .015)).grooves(every=.002, axis="z", w=.0006, deep=.0005), "Brass", m=W1)
W2 = xf(dp(.192, -.018, -.147), (90, 0, -OPEN))
a.add(solid.tube([(.030 * cos(radians(12 * k)), .030 * sin(radians(12 * k)), .018) for k in range(30)], .0036, seg=14, closed=True), "Brass", m=W2)
for k in range(5):
    t = radians(72 * k + 18)
    a.add(solid.tube([(0, 0, .016), (.030 * cos(t), .030 * sin(t), .018)], .0024, seg=10).add(solid.ball(.0050, at=(.036 * cos(t), .036 * sin(t), .018), seg=18)), "Brass", m=W2)
a.add(solid.cyl(.0075, .022, seg=32, at=(0, 0, .010)).bevel(.001), "Brass", m=W2)
# locking dogs that stand out round the door's edge
for k in range(6):
    t = radians(60 * k + 30)
    a.add(solid.cyl(.0062, .020, seg=24, rot=(0, 90, 0)).move(at=(.182, 0, 0)).move(rot=(0, 0, degrees(t))).move(rot=(90, 0, 0), at=(.192, .002, 0)), "Steel", m=DM)
# the hay: a dark heart fills the opening; over it stalks, thousands seen, some hundreds made
core = solid.clay(fine=.0035).ball((0, FY + .055, CZ - .015), (.142, .080, .128)).ball((.01, FY - .015, CZ - .070), (.105, .060, .070), join=.03).ball((.02, FY - .060, CZ - .150), (.075, .045, .085), join=.04).ball((.03, FY - .095, .070), (.110, .070, .060), join=.05).ball((.04, FY - .12, .012), (.17, .100, .024), join=.05)
core = core.keep(solid.box((2, 2, 1), at=(0, 0, .5 + .0004)))
core = core.strokes((.0035, .007), (-.0030, .0030), (.05, .12), along=(.3, -.5, -1), spread=75, seed=5)
a.add(core, "HayDark")
def stalk(p, d, l, r, bend, seed):
    q = Rng("k%d" % seed)
    d = vec.norm(d)
    s = vec.norm(vec.cross(d, (q.uniform(-1, 1), q.uniform(-1, 1), q.uniform(-1, 1) + .01)))
    pts = [vec.add(vec.add(p, vec.mul(d, l * u)), vec.add(vec.mul(s, bend * l * sin(pi * u)), (0, 0, -.35 * l * u * u))) for u in (0, .3, .62, 1)]
    pts = [(x, y, max(r, z)) for (x, y, z) in pts]
    a.tube(pts, lambda t: r * (1 - .45 * t), "Hay" if seed % 3 else "Straw", seg=5)
n = 0
for k in range(1500):
    # start on the core's skin: a ray from outside inwards
    if k < 700:
        t, q = R.uniform(0, 2 * pi), .105 * sqrt(R.random())
        hit = core.on((q * cos(t), FY - .5, CZ - .020 + q * sin(t)), way=(0, 1, 0), miss=None)
    else:
        hit = core.on((.04 + R.uniform(-.13, .13), FY - .10 + R.uniform(-.06, .02), .30), way=(0, 0, -1), miss=None) if k % 5 else core.on((.03 + R.uniform(-.09, .09), FY - .5, R.uniform(.008, .05)), way=(0, 1, 0), miss=None)
    if not hit or hit.at[1] > FY + .03 or hit.at[2] > CZ + .14:
        continue
    down = (R.gauss(0, .8), -.35 + R.gauss(0, .45), -.8 + R.gauss(0, .55)) if k < 700 else (R.gauss(.2, .9), R.gauss(-.4, .8), R.gauss(-.05, .25))
    stalk(vec.sub(hit.at, vec.mul(vec.norm(down), .012)), down, R.uniform(.035, .105), R.uniform(.0009, .0017), R.uniform(-.16, .16), k)
# a few ears and dry flowers, and a gold coin or two that lay in it
for k in range(12):
    t = R.uniform(-.9, .9)
    b = (.05 + .16 * t, FY - .13 + R.uniform(-.06, .05), .038 + R.uniform(0, .02))
    d = vec.norm((R.uniform(-1, 1), R.uniform(-1, .3), .25))
    for j in range(9):
        p = vec.add(b, vec.mul(d, .0036 * j))
        s = vec.norm(vec.cross(d, (0, 0, 1)))
        a.tube([p, vec.add(p, vec.add(vec.mul(d, .006), vec.mul(s, .0032 * (1 if j % 2 else -1))))], lambda u: .0019 * sin(pi * min(1, .25 + .75 * u)) + .0002, "Straw", seg=6)
for (x, y, rx, ry) in [(.17, FY - .20, 8, 4), (-.09, FY - .22, -6, 12), (.11, FY - .235, 0, 0)]:
    a.add(solid.lathe([(0, 0), (.0130, 0), (.0142, .0004), (.0142, .0021), (.0130, .0025), (.0122, .0020), (0, .0020)], seg=64), "Gold", at=(x, y, .004 if rx else .0003), rot=(rx, ry, 0))
a.texture({"Green": tex.like("paint", under="steel", color="#2f4638", wear=.5, rust=.35, dirt=.45), "Iron": tex.like("iron", wear=.5, rust=.3), "Brass": tex.like("brass", wear=.45, dirt=.55, age=.6), "Steel": tex.like("steel", wear=.4, rust=.15), "Gold": tex.like("gold"),
    "Hay": tex.layer(color=tex.ramp(tex.part(), ["#8d7434", "#b8984a", "#c9ae62", "#9a8f4a"]), rough=.75), "Straw": tex.layer(color=tex.ramp(tex.part(), ["#c9ab58", "#e0c67c", "#b7954a"]), rough=.65),
    "HayDark": [tex.layer(color=tex.ramp(tex.noise("fibres", .02, rough=.6), ["#2a200d", "#54421c", "#7d6731"]), rough=.9), tex.layer(color="#2a210e", mask=tex.cavity(.006))]}, size=2048)
a.done(tris=40000)
material("Glass", like="glass")
render("safe", of="SM_HaySafe", light="product", floor="#7d7a75", size=(1000, 1000), camera=[{"name": "whole", "turn": 22, "tilt": 10}, {"name": "near", "turn": 26, "tilt": 12, "on": (.02, FY - .03, CZ - .07), "near": .13}])
