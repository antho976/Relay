# A submarine made from a pickle jar
a = Asset("SM_PickleSub")
L0, L1 = -.085, .075
R0 = .046
# the jar, lying along x, its mouth to the front, the lid still on
jar = [(0, 0), (.030, 0), (.040, .003), (.0455, .010), (.046, .016), (.046, .130), (.0445, .140), (.038, .150), (.0365, .154), (.0365, .172)]
inn = [(.0335, .172), (.0335, .154), (.0355, .149), (.0418, .139), (.0430, .130), (.0430, .016), (.0415, .010), (.037, .006), (0, .005)]
JX = xf((-.088, 0, .075), (0, 90, 0))
a.add(solid.lathe(jar + inn, seg=128), "Glass", m=JX)
lid = solid.lathe([(0, .164), (.0352, .164), (.0385, .159), (.0398, .160), (.0398, .175), (.0385, .1775), (.0345, .1782), (.033, .1765), (0, .1765)], seg=120)
for k in range(40):
    t = 2 * pi * k / 40
    lid = lid.cut(solid.cyl(.0009, .012, seg=8, at=(.0402 * cos(t), .0402 * sin(t), .168)))
a.add(lid, "Lid", m=JX)
# label, half soaked off, with the boat's name
def lab(u, v):
    t = radians(-52 + 104 * u)
    r = .0464 + .0035 * pow(max(0, u - .80) / .2, 2) * (.4 + .6 * v)
    return (r * sin(t) * -1, -r * cos(t), -.030 + .066 * v)
a.add(solid.surface(lambda u, v: (lab(u, v)[2] - .000, lab(u, v)[1], .075 - lab(u, v)[0]), nu=40, nv=8).thicken(.0003), "Paper")
# brine up to a line, and pickles for a crew, with dill and seeds
water = solid.cyl(.0426, .128, seg=96, rot=(0, 90, 0), at=(-.012, 0, .075)).keep(solid.box((.4, .4, .1), at=(0, 0, .035 + .000)))
a.add(water, "Brine")
R = Rng("crew")
def pickle(l, r, bow, seed):
    c = solid.clay(fine=.0008).limb([(-l / 2, 0, 0, r * .62), (-l * .25, 0, bow * .7, r * .95), (0, 0, bow, r), (l * .25, 0, bow * .7, r * .93), (l / 2, 0, 0, r * .55)])
    return c.push(tex.noise("spots", .0045, share=.45, seed=seed) * .0011 + tex.noise("fbm", .012, rough=.5, seed=seed) * .0012)
for (l, r, bow, at, rot) in [(.070, .0125, .006, (-.030, -.013, .054), (0, 4, 8)), (.064, .0115, .005, (.012, .012, .053), (0, -5, -12)), (.052, .0105, -.004, (-.048, .015, .060), (8, 10, 30)), (.058, .0110, .005, (-.010, -.002, .074), (0, 24, -24))]:
    a.add(pickle(l, r, bow, int(l * 1000)), "Pickle", at=at, rot=rot)
for k in range(5):
    p = (R.uniform(-.07, .03), R.uniform(-.02, .02), .050)
    for j in range(9):
        q = vec.add(p, (R.uniform(-.012, .012), R.uniform(-.010, .010), .010 + .002 * j))
        a.tube([p, vec.add(vec.lerp(p, q, .5), (.001, 0, .001)), q], .00030, "Dill", seg=5)
# the captain at a tiny brass wheel: a pickle with a cap, seen through the glass
a.add(pickle(.036, .0085, .000, 9), "Pickle", at=(.050, 0, .086), rot=(0, 80, 0))
a.lathe([(0, 0), (.0090, 0), (.0094, .0010), (.0078, .0030), (.0092, .0060), (.0070, .0078), (0, .0080)], "Navy", at=(.052, 0, .1015), rot=(0, 10, 0), seg=40)
for s in (-1, 1):
    a.add(solid.ball(.0013, at=(.0592, s * .0030, .096), seg=16), "Paper")
    a.add(solid.ball(.0006, at=(.0604, s * .0030, .096), seg=12), "Black")
# strapping: brass bands with rivets, a keel of wood, fins from forks of tin
for x in (-.070, .020, .044):
    a.lathe([(.0461, -.004), (.0478, -.0036), (.0478, .0036), (.0461, .004), (.0461, -.004)], "Brass", at=(x, 0, .075), rot=(0, 90, 0), seg=96)
    for k in range(18):
        t = 2 * pi * k / 18
        a.add(solid.ball(.0013, seg=10), "Brass", at=(x, .0478 * cos(t), .075 + .0478 * sin(t)))
keel = solid.sheet([(-.075, .012), (.055, .012), (.070, .020), (.066, .034), (-.080, .034), (-.088, .022)], [], .012, rot=(90, 0, 0), at=(0, .006, 0)).cut(solid.cyl(.0470, .4, rot=(0, 90, 0), at=(0, 0, .075), seg=96)).bevel(.0015)
a.add(keel, "Wood")
for x in (-.05, .035):
    a.add(solid.box((.010, .090, .008), at=(x, 0, .009), bev=.0015), "Wood")
    for s in (-1, 1):
        a.add(solid.sheet([(-.004, .000), (.004, .000), (.004, .018), (-.004, .012)], [], .008, rot=(90, 0, 90), at=(-.004, 0, 0)), "Wood", at=(x, s * .036, .012), rot=(0, 0, 0))
# conning tower: a sardine tin with its lid rolled back, on a hole cut in the glass; hatch, periscope of a bent straw
def tin(z0, z1, k):
    return solid.sheet(rr(.064 * k, .036 * k, .014 * k), [rr(.064 * k - .002, .036 * k - .002, .014 * k - .001)], z1 - z0, at=(0, 0, z0), bev=0)
TX = -.012
a.add(tin(.112, .142, 1).cut(solid.cyl(.0455, .3, rot=(0, 90, 0), at=(0, 0, .075), seg=96)), "Tin", at=(TX, 0, 0))
for z in (.1405, .1300):
    a.tube([(p[0] + TX, p[1], z) for p in rr(.0645, .0365, .0142)], .0009, "Tin", seg=8, closed=True)
a.add(solid.sheet(rr(.062, .034, .013), [], .0014, at=(TX, 0, .134)), "Wood")
roll = []
for k in range(40):
    t = 2 * pi * 2.4 * k / 39
    q = .0066 - .0040 * k / 39
    roll.append((TX - .030 - q * sin(t), .1475 + .0016 + q * -cos(t)))
def rl(u, v):
    i = min(38, int(u * 39))
    k = u * 39 - i
    return (roll[i][0] + (roll[i + 1][0] - roll[i][0]) * k, -.0165 + .033 * v, roll[i][1] + (roll[i + 1][1] - roll[i][1]) * k)
a.add(solid.surface(rl, nu=90, nv=4).thicken(.0004), "Tin")
a.add(solid.tube(path.round([(TX + .012, 0, .13), (TX + .012, 0, .196), (TX + .034, 0, .205)], .006), .0034, seg=24), "Straw")
a.lathe([(0, 0), (.0040, 0), (.0046, .001), (.0046, .006), (.0040, .007), (0, .0062)], "Brass", at=(TX + .033, 0, .2046), rot=(0, 68, 0), seg=32)
a.tube([(TX - .010, .006, .13), (TX - .010, .006, .185)], .0010, "Brass", seg=10)
a.add(solid.sheet([(0, 0), (.022, -.002), (.016, .0055), (.022, .013), (0, .013)], [], .0004, rot=(90, 0, 0)), "Red", at=(TX - .010, .006, .1715), rot=(0, 0, 168))
# portholes: washers bolted onto the glass, one each side forward
for s in (-1, 1):
    m = xf((.058 - .020, s * .0465, .082), (90, 0, 0 if s < 0 else 180))
    a.add(solid.lathe([(.0085, -.001), (.0135, -.001), (.0140, .001), (.0125, .003), (.0095, .003), (.0085, .0015), (.0085, -.001)], seg=48), "Brass", m=m)
# screw and rudder at the jar's foot, driven by a clothes peg's spring
a.tube([(-.087, 0, .075), (-.108, 0, .075)], .0032, "Brass", seg=20)
for k in range(4):
    def blade(u, v):
        r = .004 + .024 * v
        w = .0090 * pow(sin(pi * min(1, .18 + .74 * v)), .8)
        t = radians(62 - 30 * v)
        s = (u - .5) * 2 * w
        c = .0014 * (1 - 4 * (u - .5) * (u - .5))
        return (-.103 + s * cos(t) + c, s * sin(t), r)
    a.add(solid.surface(blade, nu=8, nv=12).thicken(.0010).move(at=(0, 0, 0), rot=(90 * k, 0, 0)), "Brass", at=(0, 0, .075))
a.lathe([(0, 0), (.0052, .001), (.0058, .008), (.0040, .016), (0, .019)], "Brass", at=(-.097, 0, .075), rot=(0, -90, 0), seg=32)
a.add(solid.sheet([(-.094, .020), (-.120, .028), (-.126, .050), (-.120, .060), (-.114, .054), (-.112, .038), (-.090, .030)], [], .0016, rot=(90, 0, 0), at=(0, .0008, 0)).bevel(.0004), "Tin")
for s in (-1, 1):
    a.add(solid.sheet([(0, 0), (.026, .004), (.022, .026), (.004, .022)], [], .0014).bevel(.0004), "Tin", at=(-.082, s * .044, .074), rot=(0, 0, 0 if s > 0 else -90))
a.texture({"Lid": tex.like("paint", under="steel", color="#d8c04a", wear=.5, rust=.4), "Paper": tex.like("paper", color="#e9dfc2", dirt=.6, damp=.4).add(tex.layer(color="#2c5a35", mask=tex.stamp((-.012, -.0480, .080), .011, text="S.S. DILL", font="serif")), tex.layer(color="#a0301f", mask=tex.stamp((-.012, -.0480, .064), .005, text="PICKLE FLEET"))),
    "Pickle": [tex.layer(color=tex.ramp(tex.noise("fbm", .02, rough=.65, warp=.3), ["#4f5f1e", "#75852e", "#94a044"]), rough=.25), tex.layer(color="#a9b266", mask=tex.proud(.002) * .6), tex.layer(color="#39461a", mask=tex.cavity(.003) * .7)],
    "Dill": tex.layer(color="#4f7a2c", rough=.6), "Navy": tex.like("felt", color="#1d2744"), "Black": tex.layer(color="#0b0b0b", rough=.2), "Brass": tex.like("brass", wear=.45, dirt=.5, age=.5), "Wood": tex.like("oak", wear=.4, dirt=.5),
    "Tin": tex.like("tin", wear=.5, dirt=.45, rust=.3), "Straw": tex.like("plastic", color="#e9e4d8"), "Red": tex.like("cloth", color="#b3261e")}, size=2048)
a.done(tris=60000)
material("Glass", like="glass")
material("Brine", glass=1, ior=1.33, color="#c9cf7a", depth=.09)
render("submarine", of="SM_PickleSub", light="product", floor="#7d7a75", size=(1000, 900), camera=[{"name": "whole", "turn": 26, "tilt": 12}, {"name": "near", "turn": 34, "tilt": 8, "on": (.025, 0, .082), "near": .05}])
