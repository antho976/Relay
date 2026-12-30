# 36. A bird cage grown from living thorns.
n = tex.noise
rng = Rng("thorns")
stems = []
def R(t):   # the outline: base to top
    return .16 * pow(max(sin(pi * (.16 + .84 * t)), 0), .55) * (1 if t < .9 else 1)
c = None
pieces = []
thorns = []
thorn = solid.lathe([(0, -.002), (.0042, -.001), (.0024, .005), (.0010, .012), (0, .019)], seg=7)
M = 14
for i in range(M):
    a0 = i * 360.0 / M
    w = rng.uniform(0, 6)
    pts = []
    for j in range(15):
        t = j / 14.0
        r = R(t) if t < 1 else .006
        a = radians(a0 + 26 * t * (1 if i % 2 else -1) + 5 * sin(w + 7 * t))
        pts.append((r * cos(a), r * sin(a), .03 + .40 * t))
    ln = path.spline(pts, 70)
    th = .0062 if i % 2 else .0048
    pieces.append(solid.tube(ln, lambda t: th * (1 - .55 * t) + .0006 * sin(40 * t + w), seg=10))
    for j in range(13): thorns.append((ln, .05 + j * .07, rng.uniform(-70, 70)))
for z, rr0, tilt in [(.03, .098, 0), (.17, .160, 4), (.29, .148, -5)]:
    for k in range(2):
        ring = [((rr0 + .004 * sin(5 * u / 36.0 * 2 * pi + k * 2)) * cos(2 * pi * u / 72.0), (rr0 + .004 * sin(5 * u / 72.0 * 2 * pi + k * 2)) * sin(2 * pi * u / 72.0), z + .006 * sin(6 * 2 * pi * u / 72.0 + k * pi) + tilt * .001 * cos(2 * pi * u / 72.0)) for u in range(72)]
        pieces.append(solid.tube(ring, .0042, seg=9, closed=True))
a = Asset("SM_ThornCage")
for p in pieces: a.add(p, "Stem")
def on(th, off=0):   # a thorn's place on its stem: off to the outside of the cage, or so many degrees beside that
    ln, t, beside = th
    p = path.at(ln, t).point((0, 0, 0))
    return path.at(ln, t, out=78, turn=beside, off=off, up=(p[0], p[1], .001))
for th in thorns: a.add(thorn, "Thorn", on(th))
# hook, floor of woven roots
a.add(solid.tube(path.spline([(0, 0, .42), (0, 0, .455), (.022, 0, .478), (.018, 0, .505), (-.008, 0, .508), (-.020, 0, .490)], 30), lambda t: .006 - .0035 * t, seg=10), "Stem")
for i in range(13):
    x = -.090 + i * .015
    L = sqrt(max(.099 * .099 - x * x, .0001))
    a.add(solid.tube(path.spline([(x, -L, .03), (x, -L * .4, .03 + .004 * (1 if i % 2 else -1)), (x, L * .4, .03 - .004 * (1 if i % 2 else -1)), (x, L, .03)], 14), .0032, seg=8), "Stem")
# swing, leaves, three roses
a.add(solid.tube([(-.035, 0, .20), (.035, 0, .20)], .0036, seg=10), "Stem")
for s in (-1, 1): a.add(solid.tube(path.spline([(s * .035, 0, .20), (s * .033, 0, .30), (0, 0, .425)], 16), .0014, seg=8), "Stem")
leaf = solid.strip([(0, 0, 0), (0, .002, .018), (0, -.004, .040)], curve([(0, .001), (.35, .0125), (.7, .009), (1, .0004)]), fold=18, wave=(7, .0006), n=22, across=6)
for i, th in enumerate(thorns):
    if i % 3 == 0:
        a.add(leaf, "Leaf", on((th[0], th[1], th[2] + rng.uniform(-40, 40)), off=.003))
# a rose: petals in rings, each ring wider and laid back more
def petal(L): return solid.strip([(0, 0, 0), (0, -.20 * L, .45 * L), (0, .05 * L, .95 * L)], curve([(0, .12 * L), (.35, .42 * L), (.75, .52 * L), (1, .22 * L)]), cup=.55, n=10, across=8)
for i in (9, 60, 110, 140):
    m = on(thorns[i % len(thorns)], off=.004)
    for ring, (cnt, L, out) in enumerate([(3, .013, 4), (5, .019, 20), (6, .024, 44), (6, .026, 68)]):
        for k in range(cnt): a.add(petal(L), "Petal", m.then_after(path.at([(0, 0, 0), (0, 0, .01)], 0, out=out, turn=k * 360.0 / cnt + ring * 31)))
a.texture({"Stem": [tex.layer(color=tex.ramp(n("fbm", .05, rough=.7) * .7 + n("fbm", .004, rough=.7, seed=2) * .4 - .05, ["#2f3a1b", "#55662c", "#7d6a3c"]), rough=.55, height=n("fibres", .004) * .0002), tex.layer(color="#6a2f26", rough=.5, mask=n("fbm", .03, seed=5).step(.55, .7) * .7)],
   "Thorn": tex.layer(color=tex.ramp(n("fbm", .01), ["#7a2c22", "#b0563c"]), rough=.35), "Leaf": tex.layer(color=tex.ramp(tex.part() * .6 + n("veins", .008) * .4, ["#23451c", "#4d7a2c"]), rough=.4), "Petal": tex.layer(color=tex.ramp(tex.mark("along") * .7 + tex.part() * .3, ["#5d0a1a", "#b01f38", "#e0607a"]), rough=.45)}, size=2048).done()
material("Leaf", like="foliage"); material("Petal", like="petals")
render("pic", of="SM_ThornCage", light="product", size=[850, 1100], floor={"color": "#86857e", "z": 0}, camera={"turn": 20, "tilt": 10})
