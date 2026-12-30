# A spinning top made of a stack of coins
a = Asset("SM_CoinTop")
R = Rng("coins")
# standing on its tip, leaning a little, caught in its spin
LEAN = xf((0, 0, 0), (9, 5, 0))
def coin(r, t, kind):
    # a coin: rim, field, milled edge, a relief on both sides
    c = solid.lathe([(0, 0), (r * .90, 0), (r * .92, -t * .10), (r * .985, -t * .10), (r, 0), (r, t), (r * .985, t * 1.10), (r * .92, t * 1.10), (r * .90, t), (0, t)], seg=96)
    n = int(2 * pi * r / .0011)
    if kind != 1:
        c = c.cut(solid.cyl(.00030, 1, seg=6, at=(r * 1.0004, 0, 0)).around(n))
    return c
def relief(r, t, kind):
    if kind == 0:   # a laurel round a numeral
        s = solid.text("5", size=r * .9, t=t * .16, font="serif", mid=True)
        for k in range(16):
            g = radians(-60 + 300 * k / 15 - 60)
            s = s.add(solid.ball((r * .085, r * .034, t * .12), seg=14).move(rot=(0, 0, degrees(g) + 60), at=(r * .72 * cos(g), r * .72 * sin(g), 0)))
        return s
    if kind == 1:   # a square hole, four signs
        s = solid.sheet([(-r * .30, -r * .30), (r * .30, -r * .30), (r * .30, r * .30), (-r * .30, r * .30)], [[(-r * .23, -r * .23), (r * .23, -r * .23), (r * .23, r * .23), (-r * .23, r * .23)]], t * .16, bev=0)
        for k in range(4):
            g = pi / 2 * k
            s = s.add(solid.text("RUNE"[k], size=r * .30, t=t * .14, font="runes", mid=True).move(at=(r * .60 * cos(g), r * .60 * sin(g), 0)))
        return s
    s = solid.text("X", size=r * .55, t=t * .16, font="serif", mid=True)   # a star of rays
    for k in range(24):
        s = s.add(solid.box((r * .16, r * .025, t * .22), at=(r * .74, 0, 0)).move(rot=(0, 0, 15 * k)))
    return s
# the stack: r by height, small at the tip, wide in the middle, small again, each a little out of line
z = .0125
SIZES = [(.0060, 0), (.0085, 2), (.0110, 1), (.0135, 0), (.0162, 2), (.0190, 0), (.0218, 1), (.0245, 0), (.0262, 2), (.0270, 0), (.0262, 1), (.0240, 0), (.0212, 2), (.0180, 0), (.0150, 1), (.0120, 2), (.0095, 0)]
MATS = ["Copper", "Silver", "Gold", "Brass"]
top_r = 0
for (k, (r, kind)) in enumerate(SIZES):
    t = .0016 + .0012 * R.random()
    mat = MATS[[0, 3, 1, 2, 0, 1, 3, 2, 1, 0, 3, 1, 2, 0, 1, 3, 2][k]]
    off = (R.uniform(-.0005, .0005), R.uniform(-.0005, .0005), z)
    turn = R.uniform(0, 360)
    a.add(coin(r, t, kind), mat, m=LEAN, at=(0, 0, 0)) if False else a.add(coin(r, t, kind).move(rot=(0, 0, turn), at=off), mat, m=LEAN)
    # relief only where it is seen: the upper side of coins that the next leaves open
    nxt = SIZES[k + 1][0] if k + 1 < len(SIZES) else 0
    if nxt < r and k >= 9:
        a.add(relief(r, t, kind).move(rot=(0, 0, turn), at=(off[0], off[1], z + t)), mat, m=LEAN)
    prv = SIZES[k - 1][0] if k else 0
    if prv < r and k < 9:
        a.add(relief(r, t, kind).move(rot=(180, 0, turn), at=(off[0], off[1], z)), mat, m=LEAN)
    z += t + .00012
# the spindle through all: a nail; its point below, a knurled grip above
a.add(solid.lathe([(0, 0), (.0004, .0006), (.0022, .0060), (.0028, .0100), (.0030, .0125), (0, .0125)], seg=40), "Steel", m=LEAN)
a.add(solid.lathe([(0, z - .001), (.0042, z - .001), (.0046, z), (.0042, z + .0014), (.0021, z + .003), (.0019, z + .016), (.0030, z + .018), (.0034, z + .0195), (.0034, z + .0255), (.0028, z + .027), (0, z + .0275)], seg=48).cut(solid.box((.0004, .0008, .0062), at=(.0035, 0, z + .0225)).around(30)), "Steel", m=LEAN)
# a string that has just left it lies on the table; three coins that fell off
pts = []
for k in range(90):
    u = k / 89
    t = 1.2 + u * 2 * pi * 1.35
    q = .034 + .030 * u + .003 * sin(u * 23)
    pts.append((q * cos(t), q * sin(t), .0009 + .0011 * pow(max(0, sin(u * 17)), 8)))
a.add(solid.rope(pts, .0009, strands=3), "String")
for (r, kind, x, y, rot, mat) in [(.0135, 0, .050, -.012, (0, 0, 30), "Gold"), (.0110, 1, .057, .004, (0, 11, 80), "Brass"), (.0162, 2, -.052, -.028, (0, 0, 200), "Silver")]:
    t = .0018
    up = .0002 + (.0030 if rot[1] else 0)
    m = xf((x, y, up), rot)
    a.add(coin(r, t, kind), mat, m=m)
    a.add(relief(r, t, kind).move(at=(0, 0, t)), mat, m=m)
a.texture({"Copper": tex.like("copper", wear=.5, dirt=.6, age=.6, rust=.15), "Silver": tex.like("silver", wear=.4, dirt=.6, age=.5), "Gold": tex.like("gold", wear=.4, dirt=.5), "Brass": tex.like("brass", wear=.5, dirt=.6, age=.6), "Steel": tex.like("steel", wear=.5), "String": tex.like("cloth", color="#c9b48a")}, size=2048)
a.done()
render("top", of="SM_CoinTop", light="product", floor="#6d5a45", size=(1000, 900), camera=[{"name": "whole", "turn": 20, "tilt": 24}, {"name": "near", "turn": 12, "tilt": 30, "on": (0, 0, .036), "near": .024}])
