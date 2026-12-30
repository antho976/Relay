# A throne of roots and radios
R = Rng("throne")
def wander(pts, r0, r1, n, wob, seed):
    # a root: a smooth line through pts, never quite straight, thick to thin
    q = Rng("w%d" % seed)
    line = path.spline(pts, n)
    out = []
    for i, p in enumerate(line):
        t = i / (n - 1)
        k = wob * sin(pi * t)
        out.append((p[0] + q.gauss(0, 1) * k, p[1] + q.gauss(0, 1) * k, p[2] + q.gauss(0, 1) * k, (r0 + (r1 - r0) * pow(t, .8)) * q.uniform(.86, 1.14)))
    return out

c = solid.clay(fine=.0035)
seed = 0
# the seat: a mat of thick roots, side by side, that run over the front edge down to the floor
for i in range(7):
    x = -.27 + i * .09
    seed += 1
    c = c.limb(wander([(x * .8, .30, .50), (x, .05, .47 + R.uniform(-.01, .015)), (x * 1.02, -.20, .47), (x * 1.08, -.30, .38), (x * 1.18 + R.uniform(-.03, .03), -.31, .18), (x * 1.5, -.42 - R.uniform(0, .10), .03), (x * 1.9, -.60 - R.uniform(0, .15), .012)], .052, .016, 16, .008, seed), join=.018)
# four legs, buttressed
for (sx, sy) in [(-1, -1), (1, -1), (-1, 1), (1, 1)]:
    for j in range(3):
        seed += 1
        s = (sx * (.30 + .02 * j), sy * .24, .48)
        c = c.limb(wander([s, (sx * (.33 + .03 * j), sy * (.26 + .02 * j), .28), (sx * (.36 + .05 * j), sy * (.29 + .04 * j), .10), (sx * (.44 + .12 * j), sy * (.36 + .13 * (2 - j)), .02), (sx * (.56 + .16 * j), sy * (.44 + .20 * (2 - j)), .008)], .062 - .008 * j, .012, 14, .008, seed), join=.02)
# arms: they rise from the front legs, fold over and grow into the back
for sx in (-1, 1):
    for j in range(3):
        seed += 1
        o = (j - 1) * .035
        c = c.limb(wander([(sx * (.31 + abs(o)), -.25, .42), (sx * (.35 + o * .4), -.29, .60), (sx * (.36 + o), -.25, .72), (sx * (.35 + o), 0, .735), (sx * (.32 + o * .6), .22, .78), (sx * .27, .32, 1.00)], .044, .030, 14, .007, seed), join=.014)
    # the arm's end curls, like a scroll
    curl = [(sx * .36, -.25 - .055 * cos(radians(a)) * (1 - a / 700), .690 + .055 * sin(radians(a)) * (1 - a / 700), .030 - a * .00004) for a in range(100, 480, 40)]
    c = c.limb(curl, join=.012)
# back: trunks that rise, cross and end in a crown of bare tips
tips = []
for i in range(9):
    seed += 1
    u = (i - 4) / 4
    top = 1.62 - .30 * u * u + R.uniform(-.06, .06)
    pts = [(u * .27, .28, .46), (u * .30 + R.uniform(-.03, .03), .33, .75), (u * .27 + (.07 if i % 2 else -.07), .36, 1.02), (u * .30, .40, 1.28), (u * .36 + R.uniform(-.04, .04), .46, top)]
    c = c.limb(wander(pts, .046, .009, 15, .009, seed), join=.016)
    # each forks once or twice near its end
    for k in range(2):
        seed += 1
        b = (pts[3][0], pts[3][1], pts[3][2] + .02 + .05 * k)
        c = c.limb(wander([b, (b[0] + R.uniform(-.09, .09), b[1] + .04, b[2] + .10), (b[0] + (u + R.uniform(-.5, .5)) * .20, b[1] + R.uniform(0, .10), b[2] + .20 + R.uniform(0, .10))], .020, .005, 9, .006, seed), join=.01)
# fine rootlets everywhere below
for i in range(46):
    seed += 1
    t = R.uniform(0, 360)
    q = (.34 * cos(radians(t)), .30 * sin(radians(t)), R.uniform(.05, .42))
    far = R.uniform(.45, .85)
    c = c.limb(wander([q, (q[0] * 1.15, q[1] * 1.15, q[2] * .55), (far * cos(radians(t + 9)), far * sin(radians(t + 9)), .008)], R.uniform(.009, .017), .004, 9, .009, seed), join=.008)
c = c.strokes((.0035, .008), (-.0022, .0016), (.03, .11), along=(0, 0, 1), spread=26, seed=4)

a = Asset("SM_RootThrone")

def radio(kind, w, h, d):
    # a set with its middle at the origin, front to -Y: [(solid, mat)]
    f = -d / 2
    out = []
    if kind == 0:   # walnut, round on top, cloth and a half-moon dial
        o = [(-w / 2, -h / 2), (w / 2, -h / 2), (w / 2, h * .12)] + [(w / 2 * cos(radians(t)), h * .12 + (h * .38) * sin(radians(t))) for t in range(10, 171, 10)] + [(-w / 2, h * .12)]
        body = solid.sheet(o, [], d, rot=(90, 0, 0), at=(0, d / 2, 0)).bevel(w * .03, seg=3)
        hole = solid.sheet([(x * .74, y * .62 + h * .10) for (x, y) in o], [], d * .1, rot=(90, 0, 0), at=(0, f + d * .05, 0))
        out.append((body.cut(hole), "Walnut"))
        out.append((solid.sheet([(x * .76, y * .64 + h * .10) for (x, y) in o], [], .002, rot=(90, 0, 0), at=(0, f + d * .045, 0)), "Cloth"))
        for k in (-1, 0, 1):
            bar = solid.box((w * .035, d * .06, h * .66), bev=w * .01, at=(k * w * .16, f + d * .02, h * .10))
            out.append((bar, "Walnut"))
        dial = (0, f - .001, -h * .33)
        for k in (-1, 0, 1):
            out.append((solid.cyl(w * .055, d * .10, rot=(90, 0, 0), at=(k * w * .27, f - d * .04, -h * .34), seg=32).bevel(.002), "Bakelite"))
    elif kind == 1:   # bakelite portable, louvres, big round dial
        body = solid.box((w, d, h), bev=min(w, h) * .13, seg=6)
        for k in range(7):
            body = body.cut(solid.box((w * .46, d * .12, h * .030), at=(-w * .20, f, h * (.27 - k * .09)), bev=.001))
        out.append((body, "Ivory"))
        out.append((solid.cyl(h * .30, d * .08, rot=(90, 0, 0), at=(w * .25, f - d * .02, 0), seg=72).bevel(.002), "Brass"))
        out.append((solid.cyl(h * .26, d * .03, rot=(90, 0, 0), at=(w * .25, f - d * .065, 0), seg=72), "Dial"))
        out.append((solid.box((h * .22, .002, .003), at=(w * .25 + h * .09, f - d * .085, 0)).move(rot=(0, 0, 0)), "Needle"))
        out.append((solid.cyl(h * .05, d * .10, rot=(90, 0, 0), at=(w * .25, f - d * .08, 0), seg=32).bevel(.001), "Brass"))
        out.append((solid.tube(path.spline([(-w * .38, 0, h * .46), (-w * .30, 0, h * .66), (w * .30, 0, h * .66), (w * .38, 0, h * .46)], 20), h * .03, seg=12), "Brass"))
    else:   # steel army set: louvre grille, switches, two dials
        body = solid.box((w, d, h), bev=.006, seg=2).cut(solid.cyl(h * .32, d * .1, rot=(90, 0, 0), at=(-w * .24, f, h * .06), seg=64))
        out.append((body, "Green"))
        out.append((solid.grille(h * .64, h * .64, h * .05, h * .014, .003, how="round").keep(solid.cyl(h * .33, 1, seg=64)).move(rot=(90, 0, 0), at=(-w * .24, f + d * .03, h * .06)), "Steel"))
        for k in range(2):
            out.append((solid.cyl(h * .16, d * .06, rot=(90, 0, 0), at=(w * .10 + k * w * .25, f - d * .02, h * .18), seg=48).bevel(.002), "Steel"))
            out.append((solid.cyl(h * .13, d * .02, rot=(90, 0, 0), at=(w * .10 + k * w * .25, f - d * .055, h * .18), seg=48), "Dial"))
            out.append((solid.box((.002, .002, h * .11), at=(w * .10 + k * w * .25 + h * .03, f - d * .068, h * .21), rot=(0, 40, 0)), "Needle"))
        for k in range(5):
            out.append((solid.cyl(h * .035, d * .05, rot=(90, 0, 0), at=(w * (.02 + k * .10), f - d * .02, -h * .18), seg=24), "Steel"))
            out.append((solid.tube([(w * (.02 + k * .10), f - d * .04, -h * .18), (w * (.02 + k * .10), f - d * .14, -h * (.18 - .05 * (1 if k % 2 else -1)))], h * .014, seg=10), "Steel"))
        out.append((solid.box((w * .98, d * .02, h * .98)).cut(solid.box((w * .9, 1, h * .9))).move(at=(0, f - .001, 0)), "Green"))
    return out

def put_radio(kind, size, at, rot, mast=None):
    for (s, mat) in radio(kind, size[0], size[1], size[2]):
        a.add(s, mat, at=at, rot=rot)
    if mast != None:
        m = xf(at, rot)
        p = m.point((size[0] * .4, size[2] * .3, size[1] * .45))
        q = (p[0] + mast[0], p[1] + mast[1], p[2] + mast[2])
        for k in range(4):
            u, v = k / 4, (k + 1) / 4
            a.tube([vec.lerp(p, q, u), vec.lerp(p, q, v)], .0042 - .0009 * k, "Steel", seg=12)
        a.add(solid.ball(.006, at=q), "Steel")

put_radio(0, (.30, .36, .17), (0, .335, 1.00), (8, 0, 0))
put_radio(1, (.24, .15, .12), (-.19, .345, .69), (6, -9, -8))
put_radio(2, (.24, .16, .13), (.18, .345, .70), (6, 7, 10), mast=(.28, .10, .62))
put_radio(1, (.20, .13, .10), (.21, .37, 1.29), (4, 14, 6), mast=(.12, .05, .36))
put_radio(2, (.21, .14, .11), (-.22, .385, 1.27), (4, -12, -8))
put_radio(2, (.34, .20, .28), (0, -.13, .27), (0, 0, 0))
put_radio(0, (.17, .21, .13), (-.47, -.30, .115), (-6, 9, -24))
put_radio(1, (.21, .13, .12), (.50, -.26, .080), (0, -8, 22))
# roots that close over the sets
g = solid.clay(fine=.002)
def grab(pts, r0, r1):
    return wander(pts, r0, r1, 15, .004, len(pts) + int(1000 * r0) + int(1000 * abs(pts[0][0])))
for pts in [[(-.24, .33, .80), (-.17, .25, .86), (-.07, .205, .885), (.06, .21, .86), (.17, .29, .82), (.23, .36, .80)],
            [(-.20, .40, 1.20), (-.15, .27, 1.17), (-.03, .215, 1.16), (.10, .25, 1.18), (.17, .36, 1.24)],
            [(-.30, .34, .60), (-.28, .27, .66), (-.24, .25, .74), (-.20, .32, .80)],
            [(.30, .35, .62), (.31, .27, .68), (.26, .245, .78), (.20, .33, .83)],
            [(.31, .40, 1.18), (.31, .31, 1.24), (.27, .30, 1.33), (.22, .37, 1.40)],
            [(-.32, .40, 1.16), (-.32, .32, 1.22), (-.28, .30, 1.31), (-.22, .38, 1.38)],
            [(-.22, -.10, .43), (-.21, -.29, .38), (-.15, -.30, .28), (-.13, -.30, .18), (-.20, -.33, .06), (-.26, -.42, .012)],
            [(.20, -.10, .43), (.20, -.29, .39), (.12, -.30, .33), (.16, -.30, .20), (.18, -.34, .05), (.15, -.46, .012)],
            [(-.40, -.20, .16), (-.43, -.32, .235), (-.50, -.40, .20), (-.55, -.40, .10), (-.56, -.44, .012)],
            [(.42, -.20, .14), (.47, -.27, .165), (.55, -.35, .13), (.57, -.38, .06), (.62, -.45, .010)]]:
    g = g.limb(grab(pts, .021, .009), join=.01)
g = g.strokes((.002, .004), (-.0014, .001), (.02, .06), along=(0, 0, 1), spread=30, seed=5)
a.add(c, "Root")
a.add(g, "Root")
a.texture(alike=True, mats={
    "Root": tex.like("bark", kind="dead", color="#6b5038", moss=.25, dirt=.5, scale=.5),
    "Walnut": tex.like("walnut", wear=.5, dirt=.5), "Cloth": tex.like("cloth", weave="plain", color="#a88f5c", dirt=.4),
    "Ivory": tex.like("bakelite", color="#d9cfae", wear=.4, dirt=.5) if False else tex.like("plastic", color="#d6cba9", wear=.4, dirt=.5),
    "Bakelite": tex.like("plastic", color="#2b1710", wear=.3), "Green": tex.like("paint", under="steel", color="#4a5338", wear=.55, rust=.3, dirt=.4),
    "Steel": tex.like("steel", wear=.5, rust=.25, dirt=.4), "Brass": tex.like("brass", wear=.4, dirt=.5, age=.6),
    "Dial": [tex.layer(color="#f0dfa6", rough=.35, glow="#ffcc66" if False else None)] if False else tex.layer(color="#ecd9a0", rough=.35), "Needle": tex.layer(color="#a3271c", rough=.5)}, size=2048)
a.done(tris=135000)
material("Dial", glow="#ffca6a", power=2.5)
render("throne", of="SM_RootThrone", light="product", floor="#6f6c66", size=(900, 1000), camera=[{"name": "whole", "turn": 28, "tilt": 8}, {"name": "near", "turn": 14, "tilt": 4, "on": (0, .3, 1.02), "near": .32}])
