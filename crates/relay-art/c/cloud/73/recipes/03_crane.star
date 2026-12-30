# A tower crane built from cutlery: forks for its mast, knives for its braces, spoons on its jib
def sq(v):
    return v * v

def neck(y):
    # height of a fork or spoon over the table, y 0 (end of the handle) to 1
    return .016 * 4 * sq(y - .55) - .006 * pow(2.718, -sq((y - .72) / .1))

def mirrored(half):
    return half + [(-x, y) for (x, y) in reversed(half)]

HANDLE = [(.0105, .0, 0), (.0095, .03, 0), (.0045, .085, 0), (.0042, .115, 0)]

def fork():
    r = [(p[0], p[1]) for p in path.spline(HANDLE + [(.012, .138, 0), (.013, .15, 0)], n=26)]
    w, g, x0 = .0040, .0033, .013
    for k in range(2):
        a = x0 - k * (w + g)
        r += [(a, .150), (a - .0006, .192), (a - w / 2, .196), (a - w + .0006, .192), (a - w, .152)]
        r += [(a - w - g / 2, .149)] if k < 1 else []
    s = solid.sheet(mirrored(r), [], .0022).dense(.006)
    return s.lattice(lambda x, y, z: (0, 0, neck(y)), n=8)

def spoon(k=1.0):
    r = [(p[0], p[1]) for p in path.spline(HANDLE + [(.0085, .130, 0), (.0195, .158, 0), (.017, .183, 0), (.006, .197, 0)], n=34)]
    s = solid.sheet(mirrored(r), [], .0020).dense(.005)
    def f(x, y, z):
        v = (y - .80) / .19
        u = (x - .5) * 2
        bowl = max(0, 1 - v * v - u * u * .9)
        return (0, 0, neck(y) - .010 * sqrt(bowl) if bowl > 0 else neck(y))
    return s.lattice(f, n=14).move(scale=k)

def knife():
    r = [(-.009, 0)] + [(p[0], p[1]) for p in path.spline([(.009, 0, 0), (.0095, .04, 0), (.007, .085, 0), (.0062, .095, 0)], n=10)]
    r += [(p[0], p[1]) for p in path.spline([(.0095, .100, 0), (.011, .15, 0), (.0085, .19, 0), (-.002, .213, 0), (-.0085, .216, 0)], n=16)]
    r += [(-.0085, .1), (-.0062, .095), (-.007, .085), (-.0095, .04)]
    blade = solid.sheet(r, [], .0022)
    grip = solid.sheet([(-.0062, .095), (-.007, .085), (-.0095, .04), (-.009, 0), (.009, 0), (.0095, .04), (.007, .085), (.0062, .095)], [], .0062, at=(0, 0, -.002)).bevel(.0016, seg=2)
    return blade.join(grip)

FORK, SPOON, KNIFE = fork().fewer(tris=1300), spoon().fewer(tris=1500), knife().fewer(tris=700)
a = Asset("SM_CutleryCrane")

# foot: a soup plate upside down, with a rim; a ladle's worth of sugar lumps for ballast
plate = solid.lathe([(0, .030), (.062, .030), (.068, .034), (.071, .034), (.073, .028), (.086, .012), (.135, .0045), (.139, .002), (.138, 0), (.134, .0008), (.084, .008), (.068, .026), (0, .026)], seg=96)
a.add(plate, "China")
R = Rng("lumps")
for k in range(9):
    t = k * 40 + R.uniform(-9, 9)
    q = .096 + R.uniform(-.006, .006)
    a.add(solid.box((.016, .016, .011), bev=.0012, at=(q * cos(radians(t)), q * sin(radians(t)), .0155), rot=(0, 0, R.uniform(0, 90))), "Sugar")

# mast: three storeys of four forks, back to back, tines hooked over the next one's handle
B, STEP = .034, .170
for s in range(3):
    for k in range(4):
        t = 45 + 90 * k
        # the fork stands up, its hollow to the outside
        m = xf((B * cos(radians(t)), B * sin(radians(t)), .034 + s * STEP), (90, 0, t + 90))
        a.add(FORK, "Silver", m=m)
    # braces: teaspoon-thin knives crossed on each side
    for k in range(4):
        t = 90 * k
        for side in (-1, 1):
            c = (cos(radians(t)), sin(radians(t)))
            a.add(KNIFE.move(at=(0, -.108, 0)).move(rot=(0, 0, side * 24)).move(scale=.62),
                  "Silver", at=(c[0] * (.031 + .004 * side), c[1] * (.031 + .004 * side), .034 + (s + .55) * STEP), rot=(90, 0, t + 90))
    # wire that binds each knot
    for k in range(4):
        t = radians(45 + 90 * k)
        z = .034 + (s + 1) * STEP + .008
        a.tube([(B * cos(t) + .0075 * cos(j * .62), B * sin(t) + .0075 * sin(j * .62), z - .010 + j * .00042) for j in range(48)], .0008, "Wire", seg=6)

TOP = .034 + 3 * STEP + .012
# slewing ring: an egg cup and a saucer
a.lathe([(0, TOP), (.050, TOP), (.053, TOP + .004), (.050, TOP + .008), (.022, TOP + .010), (.016, TOP + .022), (.020, TOP + .034), (.036, TOP + .040), (.036, TOP + .044), (0, TOP + .044)], "China", seg=64)
J = TOP + .050
# jib: two dinner knives' line below, spoons along the top, forks as lattice
for side in (-1, 1):
    for k in range(4):
        a.add(KNIFE, "Silver", at=(.04 + k * .150, side * .024, J), rot=(0, 90, 0), m=None) if False else None
        a.add(KNIFE.move(rot=(0, 0, -90)).move(rot=(90, 0, 0)), "Silver", at=(-.02 + k * .165, side * .024, J + .002))
def rung(x, z0, z1, lean):
    a.add(FORK.move(at=(0, -.098, 0)).move(scale=.40).move(rot=(90, 0, 90)).move(rot=(0, lean, 0)), "Silver", at=(x, 0, (z0 + z1) / 2))
for k in range(14):
    for side in (-1, 1):
        a.add(FORK.move(at=(0, -.098, 0)).move(scale=.42).move(rot=(90, 0, 90)).move(rot=(side * 18, 38 if k % 2 else -38, 0)), "Silver", at=(.03 + k * .046, side * .013, J + .038))
for k in range(4):
    a.add(SPOON.move(rot=(0, 0, -90)), "Silver", at=(-.02 + k * .166, 0, J + .070))
# counter jib, its weight a stack of tablespoons and a pepper mill's head
for side in (-1, 1):
    a.add(KNIFE.move(rot=(0, 0, 90)).move(rot=(90, 0, 0)), "Silver", at=(.02, side * .024, J + .002))
for k in range(7):
    a.add(SPOON.move(rot=(0, 0, 90)), "Silver", at=(.0, 0, J + .010 + k * .0042), rot=(0, 0, (k % 3 - 1) * 3))
# apex: a fork each side, tines crossed, and stays of thread
AP = J + .19
for side in (-1, 1):
    a.add(FORK.move(rot=(90, 0, 0)).move(rot=(side * -7, 0, 90)), "Silver", at=(0, side * .024, J))
a.add(solid.ball(.0065, at=(0, 0, AP + .004)), "Brass")
for (x, z) in [(.32, J + .078), (.60, J + .078), (-.17, J + .040)]:
    a.tube([(0, 0, AP + .002), (x, 0, z)], .0009, "Wire", seg=6)
# cabin: half a tea ball hung beside the mast, with a cork seat
a.add(solid.ball(.026, seg=48).thicken(.0012).cut(solid.box((.1, .1, .05), at=(0, 0, .030))), "Brass", at=(.045, -.040, J - .008))
a.add(solid.cyl(.009, .012, seg=32).bevel(.001), "Cork", at=(.045, -.040, J - .026))
# trolley and hook: a bent fork carries a teacup of nothing but a sugar lump
TX = .47
a.box((.034, .058, .008), at=(TX, 0, J - .010), mat="Brass", bev=.0012)
for x in (-.011, .011):
    a.tube([(TX + x, 0, J - .010), (TX + x * .6, 0, J - .240)], .0007, "Wire", seg=6)
a.add(solid.cyl(.010, .014, seg=40, rot=(90, 0, 0)).bevel(.0012), "Brass", at=(TX, 0, J - .246))
a.tube(path.spline([(TX, 0, J - .250), (TX, 0, J - .275), (TX + .013, 0, J - .290), (TX, 0, J - .303), (TX - .013, 0, J - .292)], 24), lambda t: .0021 - .0013 * t, "Silver", seg=10)
a.add(solid.box((.017, .017, .012), bev=.0012), "Sugar", at=(TX, 0, J - .333), rot=(0, 0, 20))
a.tube([(TX, 0, J - .303)] + [(TX + .0095 * x, 0, J - .333 + .0075 * z) for (x, z) in [(1, 1), (1, -1), (-1, -1), (-1, 1)]] + [(TX, 0, J - .303)], .0006, "Wire", seg=5)
a.texture({
    "Silver": tex.like("silver", wear=.45, dirt=.45, age=.5),
    "China": tex.like("porcelain", color="#e9e6dc", dirt=.25).add(tex.layer(color="#2f4f86", rough=.2, mask=(tex.axis("z") - .0135).step(.0016, .0009) * (tex.axis("z") - .0105).step(-.0004, .0002))),
    "Brass": tex.like("brass", wear=.5, dirt=.5), "Wire": tex.like("copper", wear=.4, age=.6),
    "Sugar": tex.like("limestone", color="#e8dcc4", age=0, dirt=.05), "Cork": tex.like("cork")}, size=2048)
a.done()
render("crane", of="SM_CutleryCrane", light="product", floor="#7d7a75", size=(900, 900), camera=[{"name": "whole", "turn": -35, "tilt": 10}, {"name": "near", "turn": -35, "tilt": 6, "on": (.05, 0, .55), "near": .22}])
