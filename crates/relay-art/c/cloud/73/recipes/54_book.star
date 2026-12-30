# A book bound in brick, half open, with stairs going down inside
a = Asset("SM_BrickBook")
R = Rng("book")
# it lies open: spine along y at x 0; two covers of brickwork, the right half of the pages is a stairwell
W, H, BASE = .30, .42, .0
ROW, LEN, GAP, TH = .024, .078, .0035, .030
def wall(x0, x1, y0, y1, z, seed, hole=None):
    # a slab of brick laid flat: rows along y
    q = Rng("wall%d" % seed)
    bed = solid.box((x1 - x0 - .006, y1 - y0 - .006, TH - .007), at=((x0 + x1) / 2, (y0 + y1) / 2, z + TH / 2), bev=.001)
    if hole:
        bed = bed.cut(solid.box((hole[1] - hole[0], hole[3] - hole[2], 1), at=((hole[0] + hole[1]) / 2, (hole[2] + hole[3]) / 2, z)))
    a.add(bed.dense(.006).push(tex.noise("fbm", .01, rough=.7) * .0012), "Mortar")
    n = int((x1 - x0) / (ROW + GAP))
    s = (x1 - x0) / n
    for i in range(n):
        y = y0 - (LEN / 2 if i % 2 else 0)
        while_ys = []
        for j in range(12):
            p0, p1 = max(y0, y + j * (LEN + GAP)), min(y1, y + j * (LEN + GAP) + LEN)
            if p1 - p0 < .012:
                continue
            cx = x0 + (i + .5) * s
            if hole and cx + ROW / 2 > hole[0] and cx - ROW / 2 < hole[1] and p1 > hole[2] and p0 < hole[3]:
                continue
            a.add(BRICKS[q.randint(0, len(BRICKS) - 1)].move(scale=(1, (p1 - p0) / LEN, 1)), "Brick", at=(x0 + (i + .5) * s, (p0 + p1) / 2, z + TH / 2 + q.uniform(-.0006, .0010)), rot=(0, q.uniform(-1.2, 1.2), q.uniform(-.8, .8)))
def brick(k):
    return solid.box((ROW, LEN, TH), bev=.0015).weather("stone", age=.45, scale=.35, seed=k).fewer(tris=700)
BRICKS = [brick(k) for k in range(5)]
X0, X1, Y0, Y1 = .075, .245, -.150, .150
wall(.028, W, -H / 2, H / 2, BASE, 1, hole=(X0 - .01, X1 + .01, Y0 - .01, Y1 + .01))
wall(-W, -.028, -H / 2, H / 2, BASE, 2)
# the spine: bricks on end, in an arc
for k in range(3):
    for j in range(5):
        a.add(BRICKS[(k + j) % 5], "Brick", at=(-.019 + .019 * k, -H / 2 + LEN / 2 + j * (LEN + GAP) + .004, BASE + TH / 2 + (-.003 if k == 1 else 0)), rot=(0, (k - 1) * -9, 0))
# iron hinges and corners
for s in (-1, 1):
    for y in (-.13, .13):
        a.add(solid.sheet([(0, -.010), (.034, -.008), (.046, -.015), (.058, 0), (.046, .015), (.034, .008), (0, .010)], [], .004).bevel(.0009), "Iron", at=(s * .010, y, BASE - .0015), rot=(0, 0, 0 if s > 0 else 180))
# left pages: a stack that curves over to the spine
def curve(x, h):
    # height of the paper x metres from the spine, stack h thick
    u = min(1, x / (W - .012))
    return TH + h * pow(sin(pi / 2 * min(1, u * 3.2)), .6) * (1 - .10 * u)
def stack(side, h):
    def f(u, v):
        return (side * (.002 + (W - .014) * u), -H / 2 + .010 + (H - .020) * v, curve((W - .012) * u, h))
    return f
SL = 34
for k in range(SL):
    h = .042 * (k + 1) / SL
    o = R.uniform(-.0012, .0012)
    f = stack(-1, h)
    a.add(solid.surface(lambda u, v: vec.add(f(u, v), (o, 0, 0)), nu=22, nv=1).thicken(.0009), "Paper")
# right pages: the same block, a well cut into it, deep below the cover: stairs of leaves
HR = .060
X0, X1, Y0, Y1 = .075, .245, -.150, .150
prof = [(.002 + (W - .014) * k / 24, curve((W - .012) * k / 24, HR)) for k in range(25)]
slab = solid.sheet(prof + [(W - .012, TH - .002), (.002, TH - .002)], [], H - .020, rot=(90, 0, 0), at=(0, H / 2 - .010, 0), bev=0)
slab = slab.cut(solid.box((X1 - X0, Y1 - Y0, .3), at=((X0 + X1) / 2, 0, TH + .1)))
a.add(slab.grooves(every=.0024, axis="z", w=.0006, deep=.0007), "Paper")
# the well goes on through the cover into the plinth the book lies on
DEEP = -.150
T = .014
for (cx, cy, sx, sy) in [((X0 + X1) / 2, Y0 - T / 2, X1 - X0 + 2 * T, T), (X0 - T / 2, 0, T, Y1 - Y0), (X1 + T / 2, 0, T, Y1 - Y0)]:
    b = solid.box((sx, sy, TH - DEEP + .002), at=(cx, cy, (TH + DEEP) / 2 + .001)).grooves(every=.0225, axis="z", w=.0024, deep=.0018)
    a.add(b.weather("stone", age=.3, scale=.4, seed=int(cx * 999 + cy * 99)), "Stone")
XM = (X0 + X1) / 2
door = [(XM - .034, DEEP + .008), (XM + .034, DEEP + .008), (XM + .034, DEEP + .070)] + [(XM + .034 * cos(radians(t)), DEEP + .070 + .034 * sin(radians(t))) for t in range(15, 166, 15)] + [(XM - .034, DEEP + .070)]
end = solid.box((X1 - X0 + 2 * T, T, TH - DEEP + .002), at=(XM, Y1 + T / 2, (TH + DEEP) / 2 + .001)).cut(solid.sheet(door, [], .1, rot=(90, 0, 0), at=(0, Y1 + .05, 0))).grooves(every=.0225, axis="z", w=.0024, deep=.0018)
a.add(end.weather("stone", age=.3, scale=.4, seed=77), "Stone")
# stones of the arch, and what shines behind it
for k in range(9):
    t = 4 + k * 21.5
    a.add(solid.box((.0125, .010, .0135), bev=.0012), "Stone", at=(XM + .0405 * cos(radians(t)), Y1 - .002, DEEP + .070 + .0405 * sin(radians(t))), rot=(0, 90 - t, 0))
a.box((.09, .002, .12), at=(XM, Y1 + T + .012, DEEP + .055), mat="Glow", bev=0)
# steps: eleven worn slabs, each a leaf's edge at the top and stone below
N = 11
TOPZ = TH + HR * .90
for k in range(N):
    u = k / N
    y0 = Y0 + (Y1 - Y0 - .055) * u
    z = TOPZ - .014 - (TOPZ - .014 - DEEP - .008) * (k + 1) / N
    d = (Y1 - Y0 - .055) / N + .010
    st = solid.box((X1 - X0 + .002, d, .020), at=(XM, y0 + d / 2, z - .010 + .009), bev=.0012)
    a.add(st.push(tex.ball((XM, y0 + d * .7, z + .009), .055).invert() * -.0035 + tex.noise("fbm", .02, rough=.7) * .0008).weather("stone", age=.45, scale=.5, seed=k + 5), "Stone")
    a.box((X1 - X0, d + .02, .04), at=(XM, y0 + d / 2 + .006, z - .024), mat="Stone", bev=.001)
a.box((X1 - X0, .075, .012), at=(XM, Y1 - .034, DEEP + .002), mat="Stone", bev=.001)
# an iron rail and two lamps
rail = [(X1 - .010, Y0 + .012, TOPZ + .030), (X1 - .010, Y1 - .070, DEEP + .085)]
a.tube([(X1 - .010, Y0 + .012, TOPZ + .012), rail[0], rail[1], (X1 - .010, Y1 - .055, DEEP + .080)], .0022, "Iron", seg=12)
for k in range(7):
    p = vec.lerp(rail[0], rail[1], .04 + k * .152)
    a.tube([p, (p[0], p[1], p[2] - .055)], .0013, "Iron", seg=8)
# the plinth
pl = solid.box((2 * W + .06, H + .06, .150), at=(0, 0, -.077), bev=.004).cut(solid.box((X1 - X0 + 2 * T - .001, Y1 - Y0 + 2 * T + .030, .4), at=(XM, .008, .055 + -.0)))
a.add(pl.weather("stone", age=.5, seed=2), "Slab")
# writing on the left page: lines, a drop letter, the plan of the stair; a ribbon goes down the steps
a.tube(path.spline([(.004, H / 2 - .004, TH + .046), (.03, .10, TH + .068), (X0 - .004, .02, TH + .063), (X0 + .016, -.02, TOPZ - .10), (X0 + .020, .05, TOPZ - .165), (X0 + .026, .10, DEEP + .012)], 40), .0016, "Ribbon", seg=6)
ink = [tex.layer(color="#2a211a", mask=tex.stamp((-.075, .130 - .0135 * k, .1), .0062, text=L, font="serif", dir=(0, 0, -1), up=(0, 1, 0)), rough=.7) for (k, L) in enumerate(["And he turned the leaf, and", "there was a stair in it, and", "it went down a long way, for", "the tale was deep. At its foot", "a lamp burned. None who went", "to read the ending came back", "up to shut the cover."])]
head = tex.layer(color="#8a1f18", mask=tex.stamp((-.150, .172, .1), .016, text="CAPUT XI", font="serif", dir=(0, 0, -1), up=(0, 1, 0)), rough=.7)
a.texture({"Brick": tex.like("brick", wear=.4, dirt=.5) if False else [tex.layer(color=tex.ramp(tex.part() * .6 + tex.noise("fbm", .02, rough=.7) * .4, ["#6d2a1c", "#94402a", "#b05a3a", "#8a4a38"]), rough=.9, height=tex.noise("fbm", .004, rough=.75) * .0002), tex.layer(color="#cdbfae", mask=tex.noise("fbm", .01, rough=.8, seed=4).step(.62, .8) * .5), tex.layer(color="#3a1d15", mask=tex.cavity(.004) * .8)],
    "Mortar": tex.like("concrete", color="#b5aa98", dirt=.5), "Iron": tex.like("iron", wear=.4, rust=.4), "Paper": tex.like("paper", color="#dfcfa4", dirt=.45, age=.5).add(head, *ink),
    "Stone": tex.like("limestone", color="#9c9384", dirt=.6, damp=.3), "Slab": tex.like("slate", dirt=.4), "Ribbon": tex.like("silk", color="#9c1c24")}, size=2048)
a.done(tris=110000)
material("Glow", glow="#ffb45a", power=9)
render("book", of="SM_BrickBook", light="product", floor="#7d7a75", size=(1000, 900), camera=[{"name": "whole", "turn": -24, "tilt": 38}, {"name": "near", "turn": -14, "tilt": 50, "on": (XM, .02, 0), "near": .13}])
