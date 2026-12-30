# A birdcage shaped like a lighthouse
a = Asset("SM_LighthouseCage")
def rad(z):
    # the tower's half width at height z: wide foot, slender waist
    return .070 + .055 * pow(max(0, 1 - (z - .05) / .42), 1.7)
Z0, Z1 = .055, .470
# rock it stands on, carved in wood
rock = solid.clay()
R = Rng("rock")
for k in range(13):
    t = k * 27.7
    q = R.uniform(.05, .125)
    rock = rock.ball((q * cos(radians(t)), q * sin(radians(t)), R.uniform(.004, .022)), (R.uniform(.035, .055), R.uniform(.035, .055), R.uniform(.018, .036)), rot=(R.uniform(-20, 20), R.uniform(-20, 20), t), join=.008)
rock = rock.keep(solid.box((1, 1, 1), at=(0, 0, .5))).weather("stone", age=.5, seed=3)
a.add(rock, "Rock")
a.lathe([(0, .036), (.142, .036), (.146, .040), (.146, .047), (.140, .052), (.130, Z0), (0, Z0)], "Wood", seg=96)
# bars follow the tower's line
N = 30
for k in range(N):
    t = radians(360 * k / N)
    if k in (22, 23, 24):  # the door
        hi = .19
        a.tube([(rad(Z0 + (Z1 - Z0) * j / 18) * cos(t), rad(Z0 + (Z1 - Z0) * j / 18) * sin(t), Z0 + (Z1 - Z0) * j / 18) for j in range(6, 19)], .0014, "Wire", seg=8)
        continue
    a.tube([(rad(Z0 + (Z1 - Z0) * j / 18) * cos(t), rad(Z0 + (Z1 - Z0) * j / 18) * sin(t), Z0 + (Z1 - Z0) * j / 18 - (.004 if j == 0 else 0)) for j in range(19)], .0014, "Wire", seg=8)
def ring(z, r, mat="Wire", dr=0):
    a.tube([((rad(z) + dr) * cos(radians(g * 5)), (rad(z) + dr) * sin(radians(g * 5)), z) for g in range(72)], r, mat, seg=8, closed=True)
# red bands of the lighthouse: woven strip between bars
for (z0, z1) in [(.155, .215), (.300, .355), (.420, .455)]:
    ring(z0, .0020, "Red", .0012)
    ring(z1, .0020, "Red", .0012)
    band = solid.surface(lambda u, v: (((rad(z0 + (z1 - z0) * v) + .0018) * cos(2 * pi * u)), ((rad(z0 + (z1 - z0) * v) + .0018) * sin(2 * pi * u)), z0 + (z1 - z0) * v), nu=96, nv=6, close_u=True).thicken(.0012)
    slots = []
    if z0 < .2:
        band = band.cut(solid.box((.06, .1, .2), at=(.0, -.12, .15)))
    for k in range(15):
        t = 360 * k / 15 + 6
        w = solid.sheet([(0, .017), (.0075, 0), (0, -.017), (-.0075, 0)], [], .1, rot=(90, 0, 90), at=(.03, 0, 0)).move(rot=(0, 0, t), at=(0, 0, (z0 + z1) / 2))
        band = band.cut(w)
    a.add(band, "Red")
for z in (.075, .125, .250):
    ring(z, .0016)
# a little door that stands open
DZ0, DZ1 = .062, .186
door = []
for k in range(5):
    x = -.0225 + k * .01125
    a.tube([(x, 0, DZ0), (x, 0, DZ1 - .006 + .008 * cos(x * 60))], .0013, "Wire", seg=8, at=(.026, -.128, 0), rot=(8, 0, 62), ) if False else None
frame = [(0, 0, 0), (.045, 0, 0), (.045, 0, .105), (.034, 0, .118), (.0225, 0, .122), (.011, 0, .118), (0, 0, .105)]
hinge = xf((.0305, -.112, DZ0), (0, 0, -62))
a.tube([hinge.point(p) for p in frame], .0018, "Brass", seg=10, closed=True)
for k in range(1, 5):
    a.tube([hinge.point((k * .009, 0, 0)), hinge.point((k * .009, 0, .120 - abs(k - 2.5) * .004))], .0012, "Wire", seg=8)
for z in (.02, .10):
    a.tube([hinge.point((0, 0, z - .006)), hinge.point((0, 0, z + .006))], .0030, "Brass", seg=14)
a.tube([(-.026 + .056 * u, -(sqrt(max(0, rad(DZ1) * rad(DZ1) - (-.026 + .056 * u) * (-.026 + .056 * u))) + .001), DZ1) for u in [0, .2, .4, .6, .8, 1]], .0018, "Brass", seg=8)
# gallery, its rail, the lamp room, the dome
a.lathe([(0, .468), (.074, .468), (.084, .476), (.098, .480), (.099, .486), (.096, .489), (0, .489)], "Wood", seg=96)
for k in range(12):
    a.add(solid.cyl(.0022, .010, seg=16), "Brass", at=(.086 * cos(radians(k * 30 + 15)), .086 * sin(radians(k * 30 + 15)), .474), rot=(0, 0, 0))
for k in range(18):
    t = radians(20 * k)
    a.lathe([(0, 0), (.0024, 0), (.0024, .003), (.0012, .006), (.0022, .015), (.0012, .024), (.0018, .029), (0, .029)], "Brass", at=(.091 * cos(t), .091 * sin(t), .488), seg=14)
for z in (.500, .517):
    a.tube([(.091 * cos(radians(g * 5)), .091 * sin(radians(g * 5)), z) for g in range(72)], .0014, "Brass", seg=8, closed=True)
a.lathe([(0, .489), (.052, .489), (.053, .497), (.050, .500), (0, .500)], "Wood", seg=72)
for k in range(12):
    t = radians(30 * k)
    a.tube([(.047 * cos(t), .047 * sin(t), .498), (.047 * cos(t), .047 * sin(t), .572)], .0018, "Brass", seg=10)
a.add(solid.cyl(.0445, .070, seg=96, at=(0, 0, .535)).thicken(-.0015) if False else solid.lathe([(.0445, .500), (.0457, .500), (.0457, .570), (.0445, .570), (.0445, .500)], seg=96), "Glass")
# the lamp is its seed cup and a candle bulb: a fresnel of rings
a.add(solid.lathe([(0, .500), (.016, .500), (.014, .508), (.010, .512), (.016, .520), (.019, .532), (.016, .546), (.010, .553), (0, .556)], seg=64), "Lamp")
for k in range(6):
    z = .515 + k * .0075
    a.lathe([(.021, z), (.026, z + .001), (.0235, z + .0055), (.021, z + .0058), (.021, z)], "Brass", seg=64)
dome = [(0, .628), (.004, .626)] 
a.add(solid.lathe([(0, .570), (.056, .570), (.060, .573), (.058, .578)] + [(.054 * cos(radians(t)), .578 + .050 * sin(radians(t))) for t in range(6, 88, 6)] + [(0, .628)], seg=96), "Red")
for k in range(12):
    t = radians(30 * k)
    a.tube([(.0547 * cos(radians(g)) * cos(t), .0547 * cos(radians(g)) * sin(t), .578 + .0507 * sin(radians(g))) for g in range(4, 87, 8)], .0012, "Brass", seg=8)
a.lathe([(0, .626), (.009, .626), (.010, .631), (.005, .636), (.008, .642), (.006, .649), (.0022, .652), (.0022, .662), (0, .662)], "Brass", seg=48)
a.tube([(.0115 * cos(radians(g * 15)), 0, .673 + .0115 * sin(radians(g * 15))) for g in range(24)], .0021, "Brass", seg=12, closed=True)
# perches and a swing, and the one who lives there: a wooden bird
for (z, t) in [(.170, 25), (.300, 110)]:
    d = (cos(radians(t)), sin(radians(t)))
    a.tube([(-d[0] * rad(z), -d[1] * rad(z), z), (d[0] * rad(z), d[1] * rad(z), z)], .0035, "Wood", seg=16)
a.tube([(-.026, 0, .245), (.026, 0, .245)], .0032, "Wood", seg=16)
for s in (-1, 1):
    a.tube([(s * .026, 0, .245), (s * .020, 0, .30), (0, 0, .468)], .0010, "Wire", seg=8)
b = solid.clay(fine=.0008).limb([(0, .040, .238, .0035), (0, .022, .254, .0085), (0, .004, .268, .0150), (0, -.008, .283, .0125), (0, -.013, .295, .0105)]).ball((0, -.015, .301), .0112, join=.006).limb([(0, -.024, .301, .0036), (0, -.034, .298, .0008)], join=.002).limb([(0, .020, .254, .0065, .003), (0, .062, .222, .0060, .0016)], join=.004)
b = b.swell([(.010, .0022, [(.012, .002, .270), (.010, .022, .256)])], both=True).draw([(.0016, -.0010, [(.012, -.002, .280), (.0135, .010, .262), (.008, .030, .250)])], both=True).ball((.0075, -.0195, .304), .0018, join=.0004, both=True)
a.add(b, "Bird")
for s in (-1, 1):
    a.tube([(s * .005, 0, .258), (s * .006, 0, .247)], .0011, "Brass", seg=8)
a.texture({"Rock": tex.like("slate", dirt=.4), "Wood": tex.like("oak", kind="weathered", wear=.4, dirt=.4) if False else tex.like("walnut", wear=.5, dirt=.5), "Wire": tex.like("paint", under="steel", color="#e8e4d6", wear=.35, rust=.35, dirt=.3),
    "Red": tex.like("paint", under="steel", color="#a3241b", wear=.45, rust=.2, dirt=.3), "Brass": tex.like("brass", wear=.45, dirt=.5, age=.5),
    "Bird": tex.like("paint", under="wood", color="#d9a92c", wear=.4, dirt=.3)}, size=2048)
a.done()
material("Glass", like="glass")
material("Lamp", glow="#ffd890", power=9)
render("birdcage", of="SM_LighthouseCage", light="product", floor="#7d7a75", size=(800, 1100), camera=[{"name": "whole", "turn": 18, "tilt": 9}, {"name": "near", "turn": 20, "tilt": 6, "on": (0, 0, .53), "near": .13}])
