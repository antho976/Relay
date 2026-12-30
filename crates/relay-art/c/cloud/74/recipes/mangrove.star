# 41. A mangrove that walks on stilts through a puddle.
n = tex.noise
rng = Rng("mangrove")
c = solid.clay(fine=.004)
c = c.limb([(0, .03, .62, .072), (.01, 0, .78, .066), (-.02, -.03, .98, .058), (.03, -.07, 1.18, .044)], strands=7, deep=.008)
feet = [(-.36, -.46, 1), (.30, -.20, 0), (-.24, .10, 0), (.40, .32, 0), (-.40, .52, 0), (.06, .62, 0), (.10, -.62, 2)]
for i, (x, y, lift) in enumerate(feet):
    zt = .60 + .03 * (i % 3)
    kx, ky = x * .72, y * .62 - .05
    zf = .0 if lift != 1 else .13
    knee = .54 + .05 * (i % 2)
    pts = [(x * .06, y * .06, zt + .05, .042), (kx * .55, ky * .55, zt + .02, .034), (kx, ky, knee, .028), (x * .96, y * .9, .28 + zf, .022), (x, y, zf + .02, .020)]
    if lift == 0: pts += [(x + .02, y + .01, -.03, .012)]
    c = c.limb(pts, join=.03, strands=4, deep=.003)
    if lift:   # a foot of three toes, feeling its way
        for d in (-38, 0, 38):
            q = radians(d) + atan2(x, -y)
            c = c.limb([(x, y, zf + .025, .017), (x + .055 * sin(q), y - .055 * cos(q), zf + .016, .011), (x + .105 * sin(q), y - .105 * cos(q), zf - .006 + .02 * lift % 2 * 0, .004)], join=.012)
    if i in (1, 3, 4):
        c = c.limb([(kx, ky, knee, .018), (kx * 1.25, ky * .8, .30, .013), (kx * 1.35, ky * .7, -.02, .008)], join=.014)
tips = []
for i in range(9):
    q = radians(i * 137.5)
    z0 = .92 + .035 * i
    L = .42 - .018 * i
    e = (L * cos(q) - .0, L * sin(q) - .10, z0 + .20 + .05 * (i % 3))
    m = (L * .5 * cos(q), L * .5 * sin(q) - .06, z0 + .11)
    b0 = (0, -.03 - .005 * i, z0 - .02)
    c = c.limb([b0 + (.026,), m + (.018,), e + (.007,)], join=.02)
    for j in range(4):
        u = .45 + .18 * j
        p = vec.lerp(m, e, (u - .45) / .55 if u > .45 else 0)
        g = q + (.9 if j % 2 else -.9)
        f = (p[0] + .13 * cos(g), p[1] + .13 * sin(g), p[2] + .07)
        c = c.limb([p + (.008,), f + (.004,)], join=.008)
        tips.append(f)
    tips.append(e)
    for g in path.grow([m, e], n=4, long=.17, r=.0045, out=50, start=.2, end=.95, rise=.5, seed=i):
        c = c.limb(g, join=.006)
        tips.append(g[-1][:3])
c = c.tufts((.005, .012), (.002, .005), (.03, .09), n=2600, along=(0, 0, 1), spread=12, lift=.08, seed=2)
a = Asset("SM_WalkingMangrove")
a.add(c, "Bark")
leaf = solid.strip([(0, 0, 0), (0, .004, .03), (0, .016, .082)], curve([.002, .019, .017, .001]), fold=16, n=8)
for f in tips:
    for j in range(11):
        a.add(leaf, "Leaf", xf((f[0], f[1], f[2] - .002 * j), to=(f[0] + cos(j * 2.4), f[1] + sin(j * 2.4), f[2] + .2 + .10 * j)))
# the puddle and its mud
mud = solid.ball((.95, 1.0, .05), at=(0, 0, -.052), seg=64).remesh(.012).push((n("fbm", .3, rough=.6) - .5) * .05 + (n("fbm", .05, rough=.6, seed=3) - .5) * .008)
a.add(mud, "Mud")
def shore(q): return .72 + .07 * sin(3 * q + 1) + .04 * sin(5 * q)
rings = []
for i in range(96):
    q = 2 * pi * i / 96
    rings.append((shore(q) * cos(q), shore(q) * sin(q)))
def wave(x, y):
    h = 0
    for fx, fy, lift in feet:
        if lift == 1: continue
        d = hypot(x - fx, y - fy)
        h += .0045 * sin(d * 95) / (1 + d * 16)
    return h
pts, tris = [(0, 0, .018)], []
K = 64
for k in range(1, K + 1):
    for (x, y) in rings:
        X, Y = x * k / K, y * k / K
        pts.append((X, Y, .018 + wave(X, Y)))
for i in range(96):
    tris.append((0, 1 + i, 1 + (i + 1) % 96))
    for k in range(K - 1):
        p, q, r, s = 1 + k * 96 + i, 1 + k * 96 + (i + 1) % 96, 1 + (k + 1) * 96 + (i + 1) % 96, 1 + (k + 1) * 96 + i
        tris += [(p, s, r), (p, r, q)]
a.add(solid.mesh(pts, tris), "Water")
a.texture({"Bark": tex.like("bark", scale=.35, damp=.3), "Leaf": tex.layer(color=tex.ramp(tex.part() * .5 + tex.mark("along") * .5, ["#24471d", "#4b7a2a", "#9aa83e"]), rough=.32), "Mud": tex.like("earth", damp=.7)}, size=2048).done()
material("Leaf", like="foliage"); material("Water", glass=1, ior=1.33, color="#8aa08a", depth=.5, rough=.02)
render("pic", of="SM_WalkingMangrove", light="product", size=[1000, 1100], floor={"color": "#8a8d88", "z": -.06}, camera={"turn": 38, "tilt": 10})
