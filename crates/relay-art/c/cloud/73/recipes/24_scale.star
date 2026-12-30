# A scale that weighs a feather against a moon
a = Asset("SM_MoonScale")
# foot and column, turned brass on marble
a.lathe([(0, 0), (.092, 0), (.095, .004), (.094, .016), (.086, .022), (0, .022)], "Marble", seg=128)
a.lathe([(0, .022), (.060, .022), (.062, .026), (.056, .031), (.030, .037), (.017, .050), (.012, .070), (.016, .078), (.0165, .083), (.012, .090), (.0085, .150), (.0075, .230), (.0095, .300), (.0145, .306), (.0145, .312), (.009, .318), (.0085, .334), (0, .334)], "Brass", seg=96)
# the beam hangs heavy to the feather's side: it is the feather that weighs more
TILT = 13
P = (0, 0, .348)
beam = xf(P, (0, -TILT, 0))
side = path.spline([(0, .013, 0), (.030, .010, 0), (.075, .012, 0), (.115, .006, 0), (.150, .005, 0)], 24)
out = [(p[0], p[1]) for p in side] + [(p[0], -p[1] * .8) for p in reversed(side)]
half = solid.sheet(out[:-1] + [(0, -.0104)], [], .006, rot=(90, 0, 0), at=(0, .003, 0))
holes = solid.sheet([(.018, -.004), (.040, -.0042), (.066, -.0048), (.066, .0068), (.040, .0056), (.018, .0068)], [], .05, rot=(90, 0, 0), at=(0, .02, 0)).join(solid.sheet([(.074, -.0048), (.100, -.0035), (.100, .0045), (.074, .0068)], [], .05, rot=(90, 0, 0), at=(0, .02, 0)))
arm = half.cut(holes).bevel(.0008)
for s in (0, 180):
    a.add(arm.move(rot=(0, 0, s)), "Brass", m=beam)
    end = beam.point((.150 if s == 0 else -.150, 0, 0))
    a.add(solid.cyl(.0062, .012, rot=(90, 0, 0), at=end, seg=32).bevel(.0012), "Brass")
a.add(solid.cyl(.0165, .013, rot=(90, 0, 0), at=P, seg=64).bevel(.002), "Brass")
a.add(solid.ball(.0055, at=(0, -.007, P[2]), seg=32), "Lapis")
for s in (-1, 1):
    a.add(solid.sheet([(-.010, 0), (.010, 0), (.007, .034), (0, .041), (-.007, .034)], [], .0022, rot=(90, 0, 0)), "Brass", at=(0, s * .0082 + .001, .322))
# pointer and its little arc
a.tube([beam.point((0, -.004, .012)), beam.point((0, -.004, .068))], lambda t: .0016 - .0013 * t, "Iron", seg=10)
arcp = [(.066 * sin(radians(t)), 0, P[2] + .066 * cos(radians(t))) for t in range(-24, 25, 4)]
a.tube(arcp, .0016, "Brass", seg=10)
for t in range(-20, 21, 5):
    a.tube([(.062 * sin(radians(t)), 0, P[2] + .062 * cos(radians(t))), (.066 * sin(radians(t)), 0, P[2] + .066 * cos(radians(t)))], .0008, "Brass", seg=6)
for s in (-1, 1):
    a.tube([(s * .0085, .008, .335), (s * .026, .004, .375), (s * .0265, 0, P[2] + .066 * cos(radians(24)))], .0014, "Brass", seg=8)
def pan(end, drop):
    c = (end[0], 0, end[2] - drop)
    for k in range(3):
        t = radians(90 + 120 * k)
        rimp = (c[0] + .052 * cos(t), .052 * sin(t), c[2] + .0085)
        a.add(solid.chain([(end[0], 0, end[2] - .010), rimp], .00065, how="oval").fewer(tris=9000), "Brass")
    a.tube([(end[0] + .004 * cos(radians(t)), 0, end[2] - .009 + .004 * sin(radians(t))) for t in range(0, 360, 20)], .0010, "Brass", seg=8, closed=True)
    a.lathe([(0, -.0006), (.025, .0010), (.045, .0056), (.0535, .0092), (.0548, .0095), (.0545, .0105), (.0530, .0104), (.045, .0070), (.025, .0024), (0, .0008)], "Brass", at=c, seg=96)
    return c
eL = beam.point((-.150, 0, 0))
eR = beam.point((.150, 0, 0))
cF, cM = (pan(eL, .165), pan(eR, .165)) if eL[2] < eR[2] else (pan(eR, .165), pan(eL, .165))
# the moon: full of craters, a hand's breadth across
moon = solid.ball(.036, seg=64).dense(.0011)
R = Rng("moon")
def on_ball(r):
    z = R.uniform(-1, 1)
    t = R.uniform(0, 2 * pi)
    q = sqrt(1 - z * z)
    return (r * q * cos(t), r * q * sin(t), r * z)
f = tex.noise("fbm", .02, rough=.6) * .0010 - .0005
low = None
for (n, lo, hi) in [(5, .007, .010), (16, .003, .006), (50, .0012, .0026)]:
    for k in range(n):
        p, r = on_ball(.036), R.uniform(lo, hi)
        bowl = tex.ball(p, r).curve([(0, -1), (.6, -.8), (.80, .2), (.86, .5), (1, 0)])
        f = f + bowl * (r * .16)
moon = moon.push(f, fine=.0005)
a.add(moon, "Moon", at=(cM[0], cM[1], cM[2] + .0362), rot=(20, 0, 30))
# the feather: a quill with a curl, vane of two sides, slits, down at its foot
def quill(t):
    return (.150 * t - .085, .012 * sin(t * 2.6), .012 + .050 * t * t)
F = xf((cF[0] + .004, cF[1], cF[2] - .004), (0, 0, 28))
a.tube([F.point(quill(k / 24)) for k in range(25)], lambda t: .0012 * (1 - .8 * t), "Quill", seg=10)
for s in (-1, 1):
    n = 74
    for k in range(n):
        t = .20 + .79 * k / (n - 1)
        w = .021 * pow(sin(pi * min(1, (t - .14) / .92)), .55) * (1 if s > 0 else .72)
        p, q = quill(t), quill(min(1.02, t + .13))
        slit = .003 * (1 if (k * 7 + (3 if s > 0 else 0)) % 23 < 2 else 0)
        e = (p[0] + (q[0] - p[0]) * .8 + slit, p[1] + s * w, p[2] + (q[2] - p[2]) * .8 + .004 * (w / .021))
        m = vec.add(vec.lerp(p, e, .5), (0, s * w * .10, .0016))
        rib = [F.point(p), F.point(m), F.point(e)]
        d = .00125
        # a barb: a thin blade as wide as the gap to the next
        a.loft([[F.point((x[0] - d * g, x[1], x[2])), F.point((x[0], x[1], x[2] + .00025 * g)), F.point((x[0] + d * g, x[1], x[2])), F.point((x[0], x[1], x[2] - .00025 * g))] for (x, g) in [(p, 1), (vec.lerp(p, m, .5), 1.05), (m, 1.05), (vec.lerp(m, e, .5), .9), (e, .25)]], "Vane")
for k in range(34):
    t = R.uniform(.10, .24)
    p = quill(t)
    v = R.uniform(0, 360)
    e = (p[0] + R.uniform(-.004, .010), p[1] + .010 * cos(radians(v)), p[2] + .003 + .006 * abs(sin(radians(v))))
    a.tube([F.point(p), F.point(vec.add(vec.lerp(p, e, .6), (0, 0, .002))), F.point(e)], .00022, "Vane", seg=4)
a.texture({"Marble": tex.like("marble", color="#23262b"), "Brass": tex.like("brass", wear=.35, dirt=.5, age=.4), "Iron": tex.like("iron"), "Lapis": tex.like("lacquer", color="#1f3f93"),
    "Moon": [tex.layer(color=tex.ramp(tex.noise("fbm", .03, rough=.65, seed=2) * .8 + tex.noise("fbm", .004, rough=.7, seed=3) * .3, ["#6d6a66", "#a9a59c", "#d8d3c6"]), rough=.9, height=tex.noise("fbm", .003, rough=.7, seed=4) * .00012),
             tex.layer(color="#5b5854", mask=tex.cavity(.003) * .8), tex.layer(color="#ece8dc", mask=tex.proud(.003) * .6)],
    "Quill": tex.layer(color="#e8dcc0", rough=.35), "Vane": tex.layer(color=tex.ramp(tex.noise("fbm", .03, rough=.6), ["#f4f1ea", "#cfd6de", "#8ea2b8"]), rough=.6)}, size=2048)
a.done(tris=60000)
render("scale", of="SM_MoonScale", light="product", floor="#55585c", size=(1000, 1000), camera=[{"name": "whole", "turn": 14, "tilt": 12}, {"name": "feather", "turn": 10, "tilt": 22, "on": (cF[0], 0, cF[2] + .02), "near": .075}, {"name": "moon", "turn": -10, "tilt": 14, "on": (cM[0], 0, cM[2] + .03), "near": .06}])
