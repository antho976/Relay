# A windmill whose sails are playing cards
a = Asset("SM_CardWindmill")
R = Rng("cards")
# tower: eight-sided, boards, on a drum of brick; a gallery round it
def oct_(r, z, turn=22.5):
    return [(r * cos(radians(45 * k + turn)), r * sin(radians(45 * k + turn)), z) for k in range(8)]
a.add(solid.cyl(.130, .070, r2=.124, seg=96, at=(0, 0, .035)).bevel(.002), "Brick")
a.loft([oct_(.120, .068), oct_(.114, .070), oct_(.086, .27), oct_(.078, .30), oct_(.078, .312)], "Board")
# laps of the boarding
for k in range(13):
    z = .085 + k * .0165
    r = .114 - (z - .070) * .14 + .0012
    P = oct_(r, z)
    a.loft([oct_(r + .0018, z), oct_(r + .0002, z + .0160)], "Board", cap=(False, False)) if False else a.tube(P, .0011, "Board", seg=6, closed=True)
for k in range(8):
    t = radians(45 * k + 22.5)
    a.tube([(.1155 * cos(t), .1155 * sin(t), .068), (.079 * cos(t), .079 * sin(t), .308)], .0030, "Beam", seg=8)
# door and windows, each with a frame
def opening(turn, z, w, h, mat):
    r = (.114 - (z - .070) * .14) * cos(radians(22.5)) + .0005
    m = xf((r * sin(radians(turn)), -r * cos(radians(turn)), z), (-8, 0, turn))
    a.add(solid.box((w + .010, .006, h + .010), bev=.0010).cut(solid.box((w, .02, h))), "Beam", m=m)
    a.add(solid.box((w, .003, h)), mat, m=m)
    if mat == "Dark":
        for s in (0, 1):
            a.add(solid.box((.0016, .005, h) if s else (w, .005, .0016)), "Beam", m=m)
opening(0, .115, .034, .068, "Door")
for (t, z) in [(0, .205), (45, .16), (-45, .16), (90, .21), (0, .270)]:
    opening(t, z, .018, .022, "Dark")
G = .086
a.lathe([(.108, G - .004), (.170, G - .004), (.170, G + .001), (.108, G + .001), (.108, G - .004)], "Board", seg=64)
for k in range(24):
    t = radians(15 * k)
    a.tube([(.166 * cos(t), .166 * sin(t), G), (.166 * cos(t), .166 * sin(t), G + .030)], .0016, "Beam", seg=8)
    if k % 2 == 0:
        a.tube([(.118 * cos(t), .118 * sin(t), .055), (.160 * cos(t), .160 * sin(t), G - .004)], .0022, "Beam", seg=8)
for z in (G + .016, G + .030):
    a.tube([(.166 * cos(radians(5 * g)), .166 * sin(radians(5 * g)), z) for g in range(72)], .0014, "Beam", seg=8, closed=True)
# cap: a boat turned over, thatched in shingles like scales
def capf(u, v):
    t = 2 * pi * u
    x, y = .088 * cos(t), .098 * sin(t)
    k = cos(pi / 2 * v)
    return (x * pow(k, .85), y * pow(k, .55), .312 + .080 * sin(pi / 2 * v))
cap = solid.surface(capf, nu=120, nv=30, close_u=True).thicken(.003)
a.add(cap, "Shingle")
for r in range(9):
    v = .04 + r * .098
    n = int(40 * cos(pi / 2 * v)) + 6
    for k in range(n):
        u = (k + .5 * (r % 2)) / n
        p, q = capf(u, v), capf(u, min(.999, v + .02))
        o = capf(u + .004, v)
        nrm = vec.norm(vec.cross(vec.sub(o, p), vec.sub(q, p)))
        yaw = degrees(atan2(nrm[1], nrm[0])) + 90
        lean = degrees(atan2(nrm[2], hypot(nrm[0], nrm[1])))
        a.add(solid.box((.0125, .0016, .0150), bev=.0004, seg=1), "Shingle", at=vec.add(p, vec.mul(nrm, .0012)), rot=(-lean + 6, 0, yaw))
a.lathe([(0, 0), (.004, 0), (.005, .004), (.003, .010), (.004, .016), (0, .022)], "Brass", at=(0, 0, .391), seg=24)
# windshaft and sails: four arms, on each a fan of cards, their corners pinned by brass tacks
HUB = (0, -.128, .340)
a.tube([(0, -.02, .346), HUB], .0085, "Beam", seg=16)
a.add(solid.cyl(.0135, .020, rot=(90, 0, 0), seg=32).bevel(.002), "Iron", at=HUB)
a.lathe([(0, 0), (.009, 0), (.008, .006), (0, .010)], "Brass", at=(HUB[0], HUB[1] - .010, HUB[2]), rot=(90, 0, 0), seg=32)
CW, CH = .0360, .0500
SPIN = 17
FACES = [("A", 0), ("K", 1), ("7", 2), ("Q", 3)]
cards = []
for arm in range(4):
    m = xf(HUB, (0, SPIN + 90 * arm, 0))
    a.add(solid.sheet([(-.0034, 0), (.0034, 0), (.0022, .225), (-.0022, .225)], [], .005, rot=(90, 0, 0), at=(0, -.0045 + .0025, 0), bev=.0006), "Beam", m=m)
    for c in range(4):
        z = .046 + c * .0505
        # a card, bent by the wind, turned a little on the arm as a sail is
        def cf(u, v):
            x = (u - 0) * CW * 1.05
            return (x + .0015, -.0060 - .0100 * u * u + .0022 * sin(pi * v) , z - CH / 2 * .98 + CH * .98 * v)
        s = solid.surface(cf, nu=10, nv=10).thicken(.0005)
        a.add(s, "Card%d" % ((arm + c) % 4), m=m)
        for (u, v) in [(.05, .06), (.05, .94)]:
            p = cf(u, v)
            a.add(solid.ball((.0014, .0008, .0014), seg=12), "Brass", m=m, at=(0, 0, 0)) if False else a.add(solid.ball((.0014, .0008, .0014), seg=12, at=(p[0], p[1] - .0004, p[2])), "Brass", m=m)
        a.add(solid.box((CW * 1.02, .0022, .0022), at=(CW * .5, -.0030, z + CH * .5), bev=.0003), "Beam", m=m)
        cards.append((m, z))
    a.add(solid.box((CW * 1.02, .0022, .0022), at=(CW * .5, -.0030, .046 - CH * .5), bev=.0003), "Beam", m=m)
    a.tube([m.point((CW * 1.0, -.0030, .021)), m.point((CW * 1.0, -.0030, .225))], .0012, "Beam", seg=8)
# tail pole and wheel at the back
a.tube([(0, .08, .33), (0, .20, .125), (0, .235, .012)], .0042, "Beam", seg=12)
a.add(solid.cyl(.022, .006, rot=(0, 90, 0), seg=40).cut(solid.cyl(.005, .1, rot=(0, 90, 0), at=(0, .011, 0), seg=16).around(5, axis="x")).bevel(.0008), "Beam", at=(0, .235, .022))
# paint of the cards: pips as stamps on each card's face
def face(n):
    base = tex.layer(color="#f3efe4", rough=.4)
    red, blk = "#b3161c", "#17161a"
    L = [base]
    shape = ["heart", "diamond", "club", "spade"][n]
    for arm in range(4):
        for c in range(4):
            if (arm + c) % 4 != n:
                continue
            (m, z) = cards[arm * 4 + c]
            mid = m.point((CW * .52 + .0015, -.0085, z))
            up = vec.sub(m.point((0, 0, 1)), m.point((0, 0, 0)))
            col = red if n < 2 else blk
            lt = FACES[n][0]
            L.append(tex.layer(color=col, mask=tex.stamp(mid, .021, "heart" if n in (0, 3) else ("diamond" if n == 1 else "lily"), up=up if n != 3 else vec.mul(up, -1), dir=(0, 1, 0))))
            for (dx, dz, s) in [(-.0125, .0175, 1), (.0125, -.0175, -1)]:
                q = m.point((CW * .52 + .0015 + dx, -.0085, z + dz))
                L.append(tex.layer(color=col, mask=tex.stamp(q, .0080, text=lt, font="serif", up=vec.mul(up, s), dir=(0, 1, 0))))
    return L
a.texture({"Brick": tex.like("brick", scale=.22, dirt=.4), "Board": tex.like("paint", under="wood", color="#dcd6c6", wear=.5, dirt=.5), "Beam": tex.like("oak", wear=.4, dirt=.5), "Door": tex.like("paint", under="wood", color="#2f5a4a", wear=.5), "Dark": tex.layer(color="#14181c", rough=.15), "Shingle": tex.like("shingle"), "Iron": tex.like("iron", rust=.3), "Brass": tex.like("brass"),
    "Card0": face(0), "Card1": face(1), "Card2": face(2), "Card3": face(3)}, size=2048, dense={"Card0": 2, "Card1": 2, "Card2": 2, "Card3": 2})
a.done()
render("windmill", of="SM_CardWindmill", light="product", floor="#7d7a75", size=(900, 1000), camera=[{"name": "whole", "turn": -24, "tilt": 8}, {"name": "near", "turn": -10, "tilt": 0, "on": (0, -.12, .36), "near": .12}])
