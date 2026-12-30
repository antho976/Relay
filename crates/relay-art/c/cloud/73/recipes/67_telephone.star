# A telephone in a block of ice
a = Asset("SM_IcePhone")
R = Rng("ice")
# the phone: a bakelite desk set, tilted as it froze
M = xf((0, 0, .058), (6, -7, 14))
body = solid.clay(fine=.0009).meld(solid.sheet([(-.075, 0), (.070, 0), (.074, .010), (.066, .030), (.040, .066), (.020, .078), (-.034, .078), (-.052, .062), (-.072, .026), (-.079, .010)], [], .130, rot=(90, 0, 90), at=(-.065, 0, 0), bev=.006, seg=4), join=0)
body = body.soften([(0, -.02, .05, .02)], by=.004)
a.add(solid.sheet([(-.075, 0), (.070, 0), (.074, .010), (.066, .030), (.040, .066), (.020, .078), (-.034, .078), (-.052, .062), (-.072, .026), (-.079, .010)], [], .130, rot=(90, 0, 90), at=(-.065, 0, 0), bev=.007, seg=5), "Black", m=M)
# dial on the slope: slope from (-.072, .026) to (-.052, .062): towards -y
D = M
dm = xf((0, -.0635, .0452), (61, 0, 0))
def on_dial(s):
    return s.move(rot=(61, 0, 0), at=(0, -.0640, .0455))
wheel = solid.cyl(.0345, .0032, seg=96, at=(0, 0, .0080)).bevel(.0008)
for k in range(10):
    t = radians(62 + 29.5 * k)
    wheel = wheel.cut(solid.cyl(.0056, .02, seg=24, at=(.0258 * cos(t), .0258 * sin(t), .008)))
a.add(on_dial(wheel), "Steel", m=M)
a.add(on_dial(solid.cyl(.0375, .0050, seg=96, at=(0, 0, .0025)).bevel(.001)), "Black", m=M)
a.add(on_dial(solid.cyl(.0350, .0006, seg=96, at=(0, 0, .0053))), "Paper", m=M)
a.add(on_dial(solid.cyl(.0145, .0030, seg=64, at=(0, 0, .0100)).bevel(.0008)), "Paper", m=M)
for k in range(10):
    t = radians(62 + 29.5 * k)
    a.add(on_dial(solid.text(str((k + 1) % 10), size=.0062, t=.0004, font="sans", mid=True).move(at=(.0258 * cos(t), .0258 * sin(t), .0056))), "Ink", m=M)
a.add(on_dial(solid.tube([(.031, -.012, .0098), (.036, -.013, .0085), (.037, -.0132, .0052)], .0011, seg=10)), "Steel", m=M)
# cradle and handset
for s in (-1, 1):
    a.add(solid.sheet([(-.022, 0), (.022, 0), (.022, .018), (.015, .024), (.010, .014), (-.010, .014), (-.015, .024), (-.022, .018)], [], .007, rot=(90, 0, 90), at=(s * .040 - .0035, -.008, .076), bev=.0018), "Black", m=M)
    a.add(solid.cyl(.0032, .012, seg=20, at=(s * .040, .006, .088)), "Steel", m=M)
hs = solid.clay(fine=.0008).limb([(-.078, -.008, .108, .0115, .0125), (-.045, -.008, .117, .0098, .0115), (0, -.008, .120, .0092, .0110), (.045, -.008, .117, .0098, .0115), (.078, -.008, .108, .0115, .0125)], join=.004)
for s in (-1, 1):
    hs = hs.meld(solid.lathe([(0, 0), (.024, 0), (.0265, .003), (.0265, .010), (.022, .018), (.012, .026), (0, .028)], seg=64), at=(s * .082, -.008, .086), rot=(0, s * -14, 0), join=.004)
a.add(hs, "Black", m=M)
for s in (-1, 1):
    cap = solid.cyl(.0235, .0024, seg=64)
    for k in range(12):
        t = radians(30 * k)
        cap = cap.cut(solid.cyl(.0014, .1, seg=10, at=(.014 * cos(t), .014 * sin(t), 0)))
    a.add(cap.move(rot=(0, s * -14, 0), at=(s * .0817, -.008, .0848)), "Black", m=M)
# the cord, curled, leaves the ice at the side and lies on the floor
c0 = [M.point(p) for p in [(-.082, .010, .092), (-.095, .030, .060), (-.070, .070, .030)]]
line = path.spline([M.point((-.090, -.006, .100)), M.point((-.105, .020, .070)), M.point((-.080, .062, .030)), M.point((-.030, .076, .020))], 60)
coil = []
n = 620
for k in range(n):
    u = k / (n - 1)
    i = min(58, int(u * 59))
    p = vec.lerp(line[i], line[i + 1], u * 59 - i)
    d = vec.norm(vec.sub(line[i + 1], line[i]))
    s = vec.norm(vec.cross(d, (.3, .2, 1)))
    b = vec.cross(s, d)
    t = u * 2 * pi * 34
    coil.append(vec.add(p, vec.add(vec.mul(s, .0052 * cos(t)), vec.mul(b, .0052 * sin(t)))))
a.tube(coil, .0014, "Black", seg=7)
a.tube(path.spline([M.point((.030, .070, .012)), (.07, .110, .020), (.13, .135, .004), (.19, .10, .0028), (.24, .13, .0028)], 50), .0026, "Black", seg=10)
# the block: sawn on four sides, melted at the edges, a broken corner, runs and a puddle
bx, by, bz = .270, .235, .245
ice = solid.box((bx, by, bz), at=(0, 0, bz / 2 + .001)).worn(.012, uneven=.8, seed=3)
ice = ice.snap((.112, -.090, .215), (1, -.8, .75), rough=.004)
ice = ice.push(tex.noise("fbm", .10, rough=.45, seed=2) * .010 - .005 + tex.noise("smooth", .035, seed=5) * .0030)
ice = ice.drips(n=9, r=.0045, long=.45, pool=.016).fewer(tris=26000)
a.add(ice, "Ice")
# bubbles: strings that rise, thick in the milky heart; long white cracks
for k in range(200):
    if k < 130:
        x, y, z = R.gauss(0, .050), R.gauss(0, .042), .030 + .19 * R.random()
    else:
        g = k // 10
        q = Rng("s%d" % g)
        x, y, z = q.uniform(-.1, .1) + R.gauss(0, .0015), q.uniform(-.08, .08) + R.gauss(0, .0015), .03 + .018 * (k % 10) + R.uniform(0, .006)
    if abs(x) > bx / 2 - .022 or abs(y) > by / 2 - .022 or z > bz - .025:
        continue
    r = R.uniform(.0005, .0016)
    a.add(solid.ball((r, r, r * R.uniform(1, 2.4)), seg=10), "Air", at=(x, y, z))
for (c, s, rot) in [((.070, .030, .150), .045, (60, 20, 0)), ((-.075, -.040, .185), .034, (20, 60, 30)), ((.02, .075, .190), .038, (80, -30, 10))]:
    def crk(u, v):
        t, q = 2 * pi * u, s * v * (.75 + .25 * sin(2 * pi * u * 3 + s * 99))
        return (q * cos(t), q * sin(t), .006 * sin(q * 90 + 2 * t) * v)
    a.add(solid.surface(crk, nu=48, nv=10, close_u=True).thicken(.0002), "Crack", at=c, rot=rot)
pud = solid.clay(fine=.0016)
for k in range(14):
    t = 2 * pi * k / 14
    pud = pud.ball((.135 * cos(t) * R.uniform(.9, 1.14), .120 * sin(t) * R.uniform(.9, 1.14), 0), (R.uniform(.025, .045), R.uniform(.025, .040), .0026), join=.012)
pud = pud.ball((0, 0, 0), (.14, .125, .0026), join=.01).keep(solid.box((1, 1, .1), at=(0, 0, .05)))
a.add(pud, "Pool")
a.texture({"Black": tex.like("lacquer", color="#121013", wear=.25, dirt=.2), "Steel": tex.like("chrome", wear=.3), "Paper": tex.layer(color="#ece6d6", rough=.5), "Ink": tex.layer(color="#1a1a1a", rough=.6)}, size=2048)
a.done(tris=60000)
material("Ice", glass=1, ior=1.31, color="#dff0f4", depth=.35, rough=.02)
material("Pool", glass=1, ior=1.33, color="#eef6f7", depth=.5)
material("Air", glass=1, ior=1.0)
material("Crack", like="veil", color="#ffffff")
render("telephone", of="SM_IcePhone", light="product", floor="#6d7478", size=(1000, 1000), camera=[{"name": "whole", "turn": 26, "tilt": 16}, {"name": "near", "turn": 8, "tilt": 14, "on": (0, -.04, .11), "near": .06}])
