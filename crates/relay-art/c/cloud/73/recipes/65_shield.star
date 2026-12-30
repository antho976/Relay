# A shield that is a giant button sewn with rope
a = Asset("SM_ButtonShield")
RS = .36
def dome(r):
    # height of the button's face at r (lying, face up)
    if r > .315:
        return .040 + .012 * sqrt(max(0, 1 - pow((r - .338) / .024, 2)))
    if r > .255:
        return .026 + .014 * pow((r - .255) / .060, 2)
    return .026 + .010 * (1 - pow(r / .255, 2)) * 0 - .006 * (1 - pow(r / .255, 2))
prof = [(0, 0), (.30, .004), (.350, .016), (RS, .032), (.3605, .040)] + [(r, dome(r)) for r in [.356 - .006 * k for k in range(18)]] + [(.240 - .030 * k, dome(.240 - .030 * k)) for k in range(8)] + [(0, dome(0))]
btn = solid.lathe(prof, seg=160)
HOLES = [(sx * .066, sy * .066) for (sx, sy) in [(-1, -1), (1, -1), (1, 1), (-1, 1)]]
for (x, y) in HOLES:
    btn = btn.cut(solid.lathe([(0, -.1), (.040, -.1), (.034, -.002), (.030, .008), (.031, .016), (.040, .024), (.052, .031), (.052, .1), (0, .1)], seg=48, at=(x, y, 0)))
btn = btn.weather("wood", age=.45, scale=1.4, grain="x", seed=4)
# blows it has taken: three cuts and a dent
cuts = solid.clay()
for (p, q, w) in [((.10, -.26, .05), (.30, -.10, .05), .006), ((-.29, .12, .05), (-.16, .22, .046), .005), ((-.24, -.16, .046), (-.13, -.25, .046), .004)]:
    btn = btn.cut(solid.sweep([(-w, .02), (0, -.012), (w, .02)], [vec.add(p, (0, 0, -.004)), vec.lerp(p, q, .5), vec.add(q, (0, 0, -.004))]))
a.add(btn, "Wood", inside="Fresh")
# rope: through the holes, crossed in front, three turns each way, lashed round the crossing
Z = .026
def stitch(p, q, over, off, up):
    d = vec.norm(vec.sub(q, p))
    s = (-d[1] * off, d[0] * off, 0)
    P = [vec.add(vec.add(p, s), (0, 0, -.030)), vec.add(vec.add(p, s), (0, 0, .010)), vec.add(vec.add(vec.add(p, s), vec.mul(d, .014)), (0, 0, Z + .008)), vec.add(vec.add(vec.lerp(p, q, .5), s), (0, 0, Z + up)), vec.add(vec.add(vec.add(q, s), vec.mul(d, -.014)), (0, 0, Z + .008)), vec.add(vec.add(q, s), (0, 0, .010)), vec.add(vec.add(q, s), (0, 0, -.030))]
    a.add(solid.rope(path.spline(P, 40), .0088, strands=3), "Rope")
H = [(x, y, 0) for (x, y) in HOLES]
for off in (-.0175, 0, .0175):
    stitch(H[0], H[2], 0, off, .020)
for off in (-.0175, 0, .0175):
    stitch(H[1], H[3], 1, off, .037)
lash = []
for k in range(100):
    t = 2 * pi * 2.6 * k / 99
    lash.append(((.036 + .0010 * k / 99) * cos(t), (.036 + .0010 * k / 99) * sin(t), Z + .012 + .030 * k / 99))
a.add(solid.rope(lash, .0065, strands=3), "Rope")
# loose end hangs out of a hole, frayed
end = path.spline([(.066, -.066, .0), (.080, -.090, .034), (.110, -.140, .034), (.120, -.200, .034), (.150, -.265, .050), (.185, -.310, .068), (.215, -.340, .052)], 50)
a.add(solid.rope(end, .0085, strands=3), "Rope")
R = Rng("fray")
for k in range(44):
    q = end[-1]
    d = vec.norm((.030 + R.gauss(0, .014), -.030 + R.gauss(0, .014), -.020 + R.gauss(0, .014)))
    b = vec.add(q, (R.uniform(-.006, .006), R.uniform(-.006, .006), R.uniform(-.006, .006)))
    a.tube([vec.sub(b, vec.mul(d, .01)), vec.add(b, vec.mul(d, .02)), vec.add(b, vec.add(vec.mul(d, .045), (0, 0, -.012)))], lambda u: .0011 * (1 - .7 * u), "Rope", seg=5)
# iron: a band round the rim with nails, bent and rusted
band = solid.lathe([(.3535, .010), (.3650, .024), (.3675, .040), (.3610, .0535), (.3480, .0560), (.3470, .0525), (.3580, .0500), (.3632, .0395), (.3612, .0260), (.3510, .0130), (.3535, .010)], seg=160)
a.add(band.dense(.012).dents(size=.05, deep=.0025, share=.35, seed=3), "Iron")
for k in range(24):
    t = radians(15 * k + 5)
    a.add(solid.rivet(.0060, "dome") if False else solid.ball((.0075, .0075, .0045), seg=20), "Iron", at=(.3535 * cos(t), .3535 * sin(t), .0560))
# behind: a strap for the arm and a grip
for (y, w, h) in [(-.11, .055, .075), (.12, .036, .055)]:
    p = path.spline([(-.10, y, .006), (-.080, y, -.010), (-.045, y, -h), (.045, y, -h), (.080, y, -.010), (.10, y, .006)], 30)
    a.add(solid.sweep("strap", p, size=(w, .005)), "Leather")
    for s in (-1, 1):
        a.add(solid.ball((.007, .007, .004), seg=16), "Iron", at=(s * .092, y, -.0045))
wood = tex.like("oak", wear=.55, dirt=.55, age=.6, boards=0)
a.texture({"Wood": tex.like("paint", under="wood", color="#7e1f22", wear=.6, dirt=.5, age=.5), "Fresh": tex.like("pine", wear=.1, dirt=.3), "Rope": tex.like("rope"), "Iron": tex.like("iron", wear=.5, rust=.5, dirt=.4), "Leather": tex.like("leather", color="#40281a", wear=.5)}, size=2048)
a.done(tris=80000)
render("shield", of={"of": "SM_ButtonShield", "rot": (78, 0, 0), "at": (0, 0, .36)}, light="product", floor="#7d7a75", size=(1000, 1000), camera=[{"name": "whole", "turn": -26, "tilt": 8}, {"name": "near", "turn": -18, "tilt": 10, "on": (0, -.05, .36), "near": .13}])
