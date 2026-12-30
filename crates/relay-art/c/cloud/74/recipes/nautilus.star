# 90. A nautilus with a spiral garden stair in its chambers: the shell cut open in its middle plane (y = 0), the half behind.
n = tex.noise
rng = Rng("nautilus")
k = 3.0      # grows so much a turn
turns = 2.6
A = .42      # outer radius at the mouth
def ro(q): return A * pow(k, q / 360.0 - turns)      # q degrees from the middle outward
end = turns * 360
def P(r, q): return (r * cos(radians(q)), r * sin(radians(q)))   # x, z
off = 30
shell_sections = []
def outer(q, u, t):   # u: 0 on the outer rim .. 1 in to the umbilicus, half section in +y; t: inward by the wall
    r1 = ro(q) - t
    r0 = ro(q - 360) * .98
    mid, half = (r1 + r0) / 2, (r1 - r0) / 2
    w = half * 1.02 - t * .2
    g = pi * u
    r = mid + half * cos(g)
    x, z = P(r, q + off)
    return (x, w * pow(max(sin(g), 0), .9), z)
def shellf(u, v): return outer(90 + (end - 90) * u, v, 0)
sh = solid.surface(shellf, nu=190, nv=22).thicken(.0055)
a = Asset("SM_NautilusStair")
a.add(sh, "Shell")
# the septa: thin curved walls, the last chamber free
sept = []
q = 250
while_list = range(30)
qs = []
for i in while_list:
    if q < end - 130: qs.append(q)
    q += 19 + i * .28
for q in qs:
    def f(u, v, q=q):
        r1, r0 = ro(q) - .004, ro(q - 360) * .99
        r = r0 + (r1 - r0) * u
        half = (r1 - r0) / 2
        g = (r - (r0 + r1) / 2) / half
        w = half * sqrt(max(1 - g * g, 0))
        x, z = P(r, q + off - 13 * (1 - g * g) * (1 - .4 * v) + (6 if u > .5 else 0) * 0)
        return (x, w * v, z)
    a.add(solid.surface(f, nu=14, nv=8).thicken(.0022), "Septum")
# the stair: treads along the floor of the whorl, outward from the middle, rail and lamps
def floor_r(q): return ro(q) - .012
steps = []
q = 300.0
for i in range(130):
    if q > end - 6: break
    r = ro(q)
    h = (ro(q) - ro(q - 360))
    d = .13 * h / r        # tread's angle in radians
    x, z = P(r - .010 - h * .03, q + off)
    # treads stay level where the way climbs less than 50 degrees; else they stand out as rungs
    a.add(solid.box((h * .15, h * .62, h * .05), at=(0, h * .31 + .003, 0), bev=h * .008), "Marble", at=(x, 0, z), rot=(0, -(q + off + 90), 0))
    q += degrees(d) * 1.05
# gardens in the chambers: soil, tufts, small trees
leaf = solid.strip([(0, 0, 0), (0, .001, .006), (0, .0035, .0125)], curve([.0004, .0036, .0030, .0002]), fold=15, n=6, across=2)
fern = solid.strip([(0, 0, 0), (0, .004, .020), (0, .018, .034)], curve([.0008, .0045, .0035, .0003]), fold=20, wave=(6, .0005), n=14, across=4)
for i, q in enumerate(qs[3:]):
    h = ro(q) - ro(q - 360)
    # the lowest place of this chamber, as gravity has it
    best, bz = None, 99
    for s in range(3):
        qq = q + 9 + 3 * s
        for r in (ro(qq) - .010, ro(qq - 360) + .006):
            x, z = P(r, qq + off)
            if z < bz: best, bz = (x, z), z
    x, z = best
    s = h * .25
    a.add(solid.ball((s * .9, s * .8, s * .30), at=(x, s * .9, z + s * .10), seg=20).rough(s * .08, s * .4, seed=i), "Soil")
    if h > .05:
        a.add(solid.tube(path.spline([(x, s, z), (x + s * .1, s * .9, z + s * .7), (x - s * .05, s, z + s * 1.3)], 8), s * .06, seg=8), "Bark")
        for g in range(5): a.add(fern, "Leaf", path.at([(x + s * .5, s * .9, z + s * .2), (x + s * .5, s * .9, z + s * .3)], .5, out=35, turn=72 * g))
        puff = solid.ball((s * .55, s * .55, s * .45), at=(x - s * .05, s, z + s * 1.45), seg=16).rough(s * .15, s * .4, seed=i)
        a.add(leaf.scatter(puff, n=90, lean=50, seed=i), "Leaf")
    a.add(leaf.scatter(solid.ball((s * .85, s * .75, s * .30), at=(x, s * .9, z + s * .11), seg=16), n=50, lean=30, align=.3, slope=(0, 70), seed=i, scale=(.4, .9)), "Leaf")
rail = [P(ro(300 + (end - 330) * i / 60.0) - .010 - .30 * (ro(300 + (end - 330) * i / 60.0) - ro(-60 + (end - 330) * i / 60.0)), 300 + (end - 330) * i / 60.0 + off) for i in range(61)]
a.add(solid.tube([(x, .002 + .62 * (ro(300 + (end - 330) * i / 60.0) - ro(-60 + (end - 330) * i / 60.0)), z) for i, (x, z) in enumerate(rail)], lambda t: .0010 + .0022 * t, seg=8), "Brass")
# the living chamber: a gate lamp and vines hanging
for i in range(9):
    q = end - 118 + i * 12
    x, z = P(ro(q - 360) + .004, q + off)
    if z > -.05:
        L = rng.uniform(.03, .08)
        a.add(solid.tube([(x, .03, z), (x + .004, .03, z - L * .5), (x, .032, z - L)], .0009, seg=6), "Leaf")
stripe = tex.toward((0, 0, 0), (A, 0, 0)) if False else None
a.texture({"Shell": [tex.layer(color=tex.ramp(n("fbm", .06, rough=.6) * .5 + .3, ["#e9dcc4", "#f3e9d8"]), rough=.16), tex.layer(color="#a4502a", mask=(tex.noise("fbm", .10, stretch=1, warp=.8, rough=.55, seed=3).step(.50, .60)) * tex.facing((0, 1, 0)).step(-.05, .25))],
   "Septum": tex.layer(color=tex.ramp(n("fbm", .03), ["#e3d3c4", "#f4ece2"]), rough=.12), "Brass": tex.like("brass", wear=.3), "Marble": tex.like("marble"), "Soil": tex.like("earth"),
   "Bark": tex.like("bark", scale=.1), "Leaf": tex.layer(color=tex.ramp(tex.part(), ["#2f5d22", "#6d9a35"]), rough=.45)}, size=4096).done()
material("Shell", like="pearl"); material("Septum", like="pearl")
render("pic", of="SM_NautilusStair", light="product", size=[1000, 900], floor={"color": "#5a5f63"}, camera={"turn": 12, "tilt": 6})
