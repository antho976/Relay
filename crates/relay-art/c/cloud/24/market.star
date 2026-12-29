# A market stall under a striped awning: fruit and roots in slat crates on a sloping deck, baskets and sacks at its foot, a hanging scale, a sign.
n = tex.noise
WOOD = tex.like("wood", kind="pine", color="#a07d52", wear=.5, dirt=.5, age=.5)
PAINT = tex.like("paint", under="wood", color="#2f5a4a", wear=.35, dirt=.45, age=.4)
IRON = tex.like("iron", rust=.25, wear=.4)
R = Rng("market")
TILT = 17.0
CT, ST = math.cos(math.radians(TILT)), math.sin(math.radians(TILT))
F0 = (-.10, .80)                                  # the deck's front edge: y, z
def deck(x, u, up=.028):                          # a place on the sloping deck
    return (x, F0[0] + u * CT - up * ST, F0[1] + u * ST + up * CT)

# ---- the stall's frame
f = Asset("SM_StallFrame")
def post(x, y, h):
    f.add(solid.box((.075, .075, h), at=(x, y, h / 2), bev=.005).weather("wood", grain="z", age=.45, seed=int(50 + 9 * x + 5 * y)), "Paint")
for x in (-1.42, 1.42):
    post(x, -.06, 2.16); post(x, 1.16, 2.58)
    a, b = (x, -.06, 2.12), (x, 1.16, 2.54)
    f.add(solid.sweep("square", [(x, -.85, 1.985), (x, 1.19, 2.58)], size=(.05, .07)), "Paint")
    f.add(solid.sweep("square", [(x, -.06, .74), (x, 1.16, 1.10)], size=(.05, .08)), "Paint")
    f.add(solid.sweep("square", [(x, -.06, .16), (x, 1.16, .16)], size=(.05, .08)), "Paint")
    f.add(solid.sweep("square", [(x, -.05, 1.62), (x, -.52, 2.07)], size=(.035, .045)), "Paint")
for x in (-.71, 0, .71):
    f.add(solid.sweep("square", [(x, -.85, 1.985), (x, 1.19, 2.58)], size=(.035, .05)), "Paint")
for (y, z) in ((-.06, 2.17), (1.16, 2.52), (-.84, 1.975)):
    f.add(solid.box((2.95, .05, .06), at=(0, y, z), bev=.004).weather("wood", grain="x", age=.4, seed=int(40 + 10 * y)), "Paint")
for i in range(8):
    f.add(solid.box((2.92, .118, .022), bev=.003).weather("wood", grain="x", age=.5, seed=10 + i).move(rot=(TILT, 0, 0)).move(at=deck(0, .07 + .122 * i, .011)), "Wood")
f.add(solid.box((2.98, .024, .10), bev=.004).weather("wood", grain="x", age=.4, seed=30).move(rot=(TILT, 0, 0)).move(at=deck(0, -.005, .035)), "Paint")
for i in range(15):                               # the front, of upright boards
    f.add(solid.box((.186, .020, .62), at=(-1.33 + .19 * i, -.085, .47), bev=.003).weather("wood", grain="z", age=.5, seed=60 + i), "Paint")
for z in (.24, .70):
    f.add(solid.box((2.85, .03, .07), at=(0, -.06, z), bev=.003), "Wood")
f.texture({"Paint": PAINT, "Wood": WOOD}, size=4096)
f.done(collide="convex", tris=70000)
put("SM_StallFrame", at=(0, 0, 0))

# ---- the awning: hangs a little between its rafters, a scalloped edge in front
aw = Asset("SM_Awning")
AWX = 3.06
def cloth(u, v):
    x = (u - .5) * AWX
    bay = abs(math.sin(math.pi * 4 * min(1, max(0, (x + 1.42) / 2.84))))
    if v < .84:
        t = v / .84
        y, z = 1.27 - 2.16 * t, 2.665 - .628 * t
        z -= .040 * bay * math.sin(math.pi * t) + .006 * bay * math.sin(9 * t + 3 * u)
        return (x, y, z)
    t = (v - .84) / .16
    drop = .16 + .055 * math.sqrt(abs(math.sin(math.pi * 12 * u)))
    return (x, -.89 - .014 * math.sin(2 * math.pi * 12 * u + 1) * t - .012 * math.sin(math.pi * t), 2.037 - drop * t)
aw.add(solid.surface(cloth, nu=192, nv=64).thicken(.0022), "Canvas")
stripe = (tex.axis("x") + 10.0).wave(.51).step(.48, .52)
aw.texture({"Canvas": tex.like("canvas", color="#e6dcc3", dirt=.35, wear=.3, age=.4).add(tex.layer(color=tex.ramp(n("fbm", .5, rough=.6), ["#7d2a22", "#94382c"]), mask=stripe))}, size=4096)
aw.done(collide="none")
material("Canvas", sheer=.10)
put("SM_Awning", at=(0, 0, 0))

# ---- slat crates, and what lies in them
CW, CD, CH = .50, .40, .15
def crate():
    b = []
    for (y) in (-CD / 2, CD / 2):
        for z in (.035, .108):
            b.append(solid.box((CW, .009, .062), at=(0, y, z), bev=.0015))
    for x in (-CW / 2 + .006, CW / 2 - .006):
        for z in (.035, .108):
            b.append(solid.box((.010, CD - .01, .062), at=(x, 0, z), bev=.0015))
    for x in (-1, 1):
        for y in (-1, 1):
            b.append(solid.box((.026, .026, CH), at=(x * (CW / 2 - .024), y * (CD / 2 - .018), CH / 2), bev=.002))
    for i in range(5):
        b.append(solid.box((CW - .01, .066, .007), at=(0, -.155 + .0775 * i, .006), bev=.001))
    s = b[0]
    return s.add(*b[1:])
def heap(one, r, seed, w=CW - .05, d=CD - .04, layers=2, base=.012, any=True):
    q = Rng("heap%d" % seed)
    out = []
    for k in range(layers):
        step = r * 2.02
        nx, ny = int((w - step * .5 * (k % 2)) / step), int((d - step * .4 * (k % 2)) / (step * .88))
        for j in range(ny):
            for i in range(nx - (j + k) % 2):
                x = (i - (nx - 1 - (j + k) % 2) / 2) * step + q.uniform(-.06, .06) * r
                y = (j - (ny - 1) / 2) * step * .88 + q.uniform(-.06, .06) * r
                if k == layers - 1 and (abs(x) > w * .40 or abs(y) > d * .38):
                    continue
                rot = (q.uniform(-50, 50), q.uniform(-50, 50), q.uniform(0, 360)) if any else (0, 0, q.uniform(0, 360))
                out.append(one[len(out) % len(one)].move(rot=rot, scale=q.uniform(.92, 1.06)).move(at=(x, y, base + r + k * r * 1.55)))
    return out[0].add(*out[1:])
def apple(r, k=0):
    p = [(0, -.72), (.12, -.80), (.34, -.86), (.62, -.68), (.90, -.22), (1.0, .18), (.92, .56), (.66, .82), (.36, .84), (.14, .68), (0, .52)]
    return solid.lathe([(a * r, b * r) for (a, b, _) in path.spline(p, 30)], seg=32)
def stem(r, h=.5):
    return solid.tube([(0, 0, .35 * r), (.05 * r, 0, .9 * r), (.16 * r, 0, (.9 + h) * r)], .05 * r, seg=8)
def pear(r):
    p = [(0, -.92), (.16, -1.0), (.55, -.92), (.92, -.45), (.96, .0), (.72, .52), (.46, .98), (.36, 1.3), (.2, 1.46), (0, 1.40)]
    return solid.lathe([(a * r, b * r) for (a, b, _) in path.spline(p, 30)], seg=32).bend(12, axis="z") if False else solid.lathe([(a * r, b * r) for (a, b, _) in path.spline(p, 30)], seg=32)
def lemon(r):
    p = [(0, -1.42), (.12, -1.38), (.30, -1.16), (.78, -.66), (.98, 0), (.78, .66), (.34, 1.14), (.16, 1.36), (0, 1.40)]
    return solid.lathe([(a * r, b * r) for (a, b, _) in path.spline(p, 30)], seg=32)
def orange(r):
    return solid.lathe([(0, -.93 * r)] + [(r * math.cos(math.radians(a)), .95 * r * math.sin(math.radians(a))) for a in range(-80, 85, 10)] + [(.05 * r, .90 * r), (0, .88 * r)], seg=32)
def tomato(r):
    def sh(u, v):
        a, b = 2 * math.pi * u, math.pi * (v - .5)
        k = 1 + .07 * math.cos(5 * a) * math.pow(math.cos(b), .5 if math.cos(b) > 0 else 1)
        return (r * k * math.cos(b) * math.cos(a), r * k * math.cos(b) * math.sin(a), r * .78 * math.sin(b) - .10 * r * math.pow(max(0, math.sin(b)), 8))
    return solid.surface(sh, nu=40, nv=18, close_u=True)
FRUITS = {
    "Apples": (apple(.038), .038, 2, tex.like("skin", color="#a3201c", rough=.32), "#d9a441", True),
    "Greens": (apple(.036), .036, 2, tex.like("skin", color="#7f9e2c", rough=.32), "#b9bf55", True),
    "Oranges": (orange(.040), .040, 2, tex.like("skin", color="#d9680f", rough=.45), "#e58a22", True),
    "Lemons": (lemon(.029), .032, 2, tex.like("skin", color="#e3b81c", rough=.42), "#d6c83c", True),
    "Pears": (pear(.036), .038, 2, tex.like("skin", color="#a8a236", rough=.42), "#a9793a", True),
    "Tomatoes": (tomato(.040), .038, 2, tex.like("skin", color="#b8200f", rough=.25), "#cc4a1a", False),
}
def crate_of(name):
    (one, r, layers, stuff, blush, anyway) = FRUITS[name]
    a = Asset("SM_Crate" + name)
    a.add(crate(), "Wood")
    a.add(heap([one], r, len(name), layers=layers, any=anyway), "Fruit")
    if name in ("Apples", "Greens", "Pears"):
        a.add(heap([stem(r, .5) if name != "Pears" else stem(r, .5).move(at=(0, 0, .85 * r))], r, len(name), layers=layers, any=anyway), "Stem")
    fruit = [tex.layer(color=stuff, rough=.4)] if False else stuff.add(
        tex.layer(color=blush, mask=(n("fbm", .05, rough=.55, seed=3) + tex.part() * .5 - .25).step(.50, .80) * .75),
        tex.layer(color="#4b3a1e", mask=n("spots", .006, seed=4).step(.80, .92) * .35))
    a.texture({"Wood": WOOD, "Fruit": fruit, "Stem": tex.like("bark", color="#4a3823")}, size=2048)
    a.done(collide="box")
for k in FRUITS:
    crate_of(k)

# roots and greens: carrots in bunches, cabbages, a pumpkin
def carrot(k):
    q = Rng("c%d" % k)
    l = q.uniform(.15, .20)
    return solid.lathe([(0, 0), (.0035, .004), (.006, l * .25), (.011, l * .62), (.0165, l * .93), (.014, l * .99), (.004, l * 1.0), (0, l * .985)], seg=24).rough(.0010, .012, seed=k)
ca = Asset("SM_CrateCarrots")
ca.add(crate(), "Wood")
q = Rng("carrots")
cs, tops = [], []
for j in range(3):
    for i in range(13):
        at = (-.205 + .034 * i + .008 * (j % 2), -.02 + q.uniform(-.02, .02), .035 + .031 * j)
        c = carrot(i + 13 * j).move(rot=(90 + q.uniform(-4, 4), q.uniform(-20, 20), q.uniform(-7, 7))).move(at=(at[0], at[1] + .02, at[2]))
        cs.append(c)
        for s in range(4):
            w = q.uniform(-.03, .03)
            tops.append(solid.tube(path.spline([(at[0], at[1] - .16, at[2]), (at[0] + w * .4, at[1] - .20, at[2] + .02), (at[0] + w, at[1] - .25 - .02 * s, at[2] + q.uniform(-.01, .03))], 8), lambda t: .0022 * (1 - .6 * t), seg=6))
ca.add(cs[0].add(*cs[1:]).move(rot=(0, 0, 180)).move(at=(0, -.04, .0)), "Root")
ca.add(tops[0].add(*tops[1:]).move(rot=(0, 0, 180)).move(at=(0, -.04, .0)), "Green")
ca.texture({"Wood": WOOD, "Root": tex.like("skin", color="#c9590f", rough=.5).add(tex.layer(color="#7a4a1e", mask=n("fbm", .02, rough=.7).step(.6, .75) * .4)), "Green": tex.like("leaf", color="#4f7a26")}, size=2048)
ca.done(collide="box")

def leafy(r, seed):                               # a cabbage: a tight head, leaves about it, each curling out at its rim
    q = Rng("cab%d" % seed)
    parts = [solid.ball(r * .74, at=(0, 0, r * .74), seg=48).rough(.004, .05, seed=seed)]
    for i in range(11):
        a0, k, tip = 137.5 * i, .80 + .030 * i, q.uniform(.0, .10)
        def leaf(u, v):
            a = (u - .5) * (1.75 + .02 * i) * math.sin(math.pi * (.14 + .78 * v))
            b = -.5 * math.pi + math.pi * (.10 + (.72 - .025 * i) * v)
            rr_ = r * (k + (.10 + .022 * i) * v * v * v) * (1 + .018 * math.sin(16 * u + i) * v)
            return (rr_ * math.cos(b) * math.cos(a), rr_ * math.cos(b) * math.sin(a), r * .76 + rr_ * .92 * math.sin(b))
        parts.append(solid.surface(leaf, nu=22, nv=20).thicken(.0018).move(rot=(0, 0, a0)))
    return parts[0], parts[1].add(*parts[2:])
cb = Asset("SM_Cabbage")
(h1, l1) = leafy(.095, 1)
cb.add(h1, "Heart"); cb.add(l1, "Leaf")
vein = n("veins", .035, warp=.4, seed=2).step(.80, .96)
cb.texture({"Heart": tex.like("leaf", color="#a9bf72"), "Leaf": tex.like("leaf", color="#6f9a4a").add(tex.layer(color="#cdd9a4", mask=vein * .7))}, size=2048)
cb.done(collide="hull")

pk = Asset("SM_Pumpkin")
def gourd(u, v):
    a, b = 2 * math.pi * u, math.pi * (v - .5)
    k = 1 - .10 * math.pow(abs(math.cos(6 * a)), 6) * math.cos(b)
    s = .165 * k * math.cos(b)
    return (s * math.cos(a), s * math.sin(a), .115 + .115 * math.sin(b) - .030 * math.pow(max(0, math.sin(b)), 10) + .012 * math.pow(max(0, -math.sin(b)), 10))
pk.add(solid.surface(gourd, nu=144, nv=48, close_u=True), "Rind")
pk.add(solid.sweep("star" if False else "hexagon", path.spline([(0, 0, .19), (.004, 0, .225), (.020, .006, .255), (.045, .010, .270)], 16), size=(.034, .034), scale=lambda t: 1.15 - .45 * t), "Stem")
pk.texture({"Rind": tex.like("skin", color="#c4620f", rough=.45).add(tex.layer(color="#8a5a1c", mask=tex.cavity(.02) * .6), tex.layer(color="#d99a3c", mask=n("fbm", .04, rough=.7).step(.58, .72) * .4)), "Stem": tex.like("bark", color="#6d6a3a")}, size=1024)
pk.done()

# ---- crates on the deck, two rows
row0 = ["Apples", "Lemons", "Tomatoes", "Carrots", "Oranges"]
row1 = ["Oranges", "Pears", "Greens", "Apples", "Lemons"]
for (u, row) in ((.235, row0), (.665, row1)):
    for (i, k) in enumerate(row):
        put("SM_Crate" + k, at=deck(-1.12 + .56 * i, u, .0225), rot=(TILT, 0, 0))

# price slates, each on a stick in its crate
def price(i, words):
    s = Asset("SM_Price%d" % i)
    s.add(solid.box((.115, .005, .078), at=(0, 0, .13), bev=.001), "Slate")
    for z in (.093, .167):
        s.add(solid.box((.125, .009, .010), at=(0, 0, z), bev=.001), "Wood")
    s.add(solid.box((.010, .006, .13), at=(0, .005, .065), bev=.001), "Wood")
    s.add(solid.text(words, size=.040, t=.0008, font="sans", mid=True).move(rot=(90, 0, 0)).move(at=(0, -.0026, .130)), "Chalk")
    s.texture({"Slate": tex.like("slate", color="#23272a", dirt=.4), "Wood": WOOD, "Chalk": tex.like("plaster", color="#e8e6dc")}, size=512)
    s.done(collide="none")
for (i, w) in enumerate(["1.80", "2.40", "3.20", "0.90", "2.10"]):
    price(i, w)
    x, y, z = deck(-1.12 + .56 * i + .13, .37, .10)
    put("SM_Price%d" % i, at=(x, y, z), rot=(-6, 0, R.uniform(-9, 9)))

# ---- hanging scale at the right, onions in a plait at the left, a lantern
sl = Asset("SM_Scale")
sl.add(solid.tube(path.arc(.018, -60, 220) if False else [(0, 0, 0), (0, 0, -.07)], .004, seg=16), "Iron")
sl.add(solid.cyl(.105, .05, at=(0, 0, -.17), rot=(90, 0, 0), seg=96).bevel(.006), "Case")
sl.add(forge.dial(.092, "KG", scale=(0, 10, 1), reads=3).move(at=(0, -.026, -.17)))
sl.add(solid.tube([(0, 0, -.27), (0, 0, -.33)], .005, seg=16), "Iron")
sl.add(solid.tube(path.circle(.150), .004, seg=16, closed=True).move(at=(0, 0, -.62)), "Iron")
for i in range(3):
    a = math.radians(120 * i + 30)
    sl.add(solid.chain([(0, 0, -.325), (.150 * math.cos(a), .150 * math.sin(a), -.62)], .0016), "Iron")
sl.add(solid.lathe([(0, -.70), (.06, -.695), (.12, -.665), (.152, -.622), (.156, -.622), (.123, -.668), (.06, -.699), (0, -.704)], seg=96), "Pan")
sl.texture({"Iron": IRON, "Case": tex.like("paint", under="steel", color="#a9b8b0", wear=.4), "Face": tex.like("paint", color="#efe9d8", wear=0, dirt=.15), "Ink": tex.like("paint", color="#1b1b1b", wear=0), "Needle": tex.like("paint", color="#a5281d", wear=0), "Pan": tex.like("brass", wear=.5, dirt=.4)}, size=2048)
sl.done(collide="none")
put("SM_Scale", at=(1.02, -.80, 1.95), rot=(0, 0, -18))

on = Asset("SM_OnionPlait")
q = Rng("onion")
on.add(solid.braid([(0, 0, 0), (0, 0, -.30), (.004, 0, -.62)], r=.013), "Straw")
bulb = solid.lathe([(0, -.034), (.012, -.036), (.032, -.022), (.040, .002), (.032, .024), (.014, .038), (.006, .055), (.004, .075), (0, .075)], seg=32)
bs = []
for i in range(20):
    a = 137.5 * i
    z = -.12 - .026 * i
    bs.append(bulb.move(rot=(-62, 0, 0), scale=q.uniform(.85, 1.08)).move(at=(0, -.044, 0)).move(rot=(0, 0, a)).move(at=(0, 0, z)))
on.add(bs[0].add(*bs[1:]), "Onion")
on.texture({"Straw": tex.like("rope", color="#b79a5c"), "Onion": tex.like("paper", color="#9a5626", rough=.38).add(tex.layer(color="#5e2a12", mask=n("fibres", .02).step(.45, .8) * .6), tex.layer(color="#cfa568", mask=n("fbm", .04, seed=6).step(.6, .75) * .5))}, size=2048)
on.done(collide="none")
put("SM_OnionPlait", at=(-1.20, -.80, 1.95)); put("SM_OnionPlait", at=(-.97, -.80, 1.95), yaw=120)

# ---- the sign on the front beam
sg = Asset("SM_StallSign")
sg.add(solid.box((1.30, .022, .20), bev=.004).weather("wood", grain="x", age=.35, seed=3), "Board")
sg.add(solid.text("FRUIT & ROOTS", size=.100, t=.004, font="serif", mid=True).move(rot=(90, 0, 0)).move(at=(0, -.0105, 0)), "Letter")
sg.texture({"Board": tex.like("paint", under="wood", color="#e2d3a8", wear=.3, dirt=.4), "Letter": tex.like("paint", color="#7b221b", wear=.1)}, size=2048)
sg.done(collide="none")
put("SM_StallSign", at=(0, -.105, .52))

# ---- at its foot: baskets, sacks, pumpkins, an empty crate, a barrel
bk = Asset("SM_Basket")
BH, N = .26, 26
def br(z):
    return .165 + .055 * z / BH
rows = 14
for k in range(rows):
    z = .012 + (BH - .02) * k / (rows - 1)
    pts = []
    for i in range(N * 6):
        a = 2 * math.pi * i / (N * 6)
        pts.append(((br(z) + .0065 * math.cos(N * a / 1 * .5 * 2 * .5 + math.pi * k)) * math.cos(a), (br(z) + .0065 * math.cos(N * a * .5 + math.pi * k)) * math.sin(a), z))
    bk.add(solid.tube(pts, .0088, seg=8, closed=True), "Wicker")
for i in range(N):
    a = 2 * math.pi * i / N
    bk.add(solid.tube([(br(0) * math.cos(a), br(0) * math.sin(a), .0), (br(BH) * math.cos(a), br(BH) * math.sin(a), BH + .005)], .0055, seg=8), "Wicker")
bk.add(solid.cyl(.165, .014, at=(0, 0, .010), seg=64), "Wicker")
bk.add(solid.rope(path.circle(br(BH)), r=.014, strands=3).move(at=(0, 0, BH + .008)), "Wicker")
for s in (-1, 1):
    bk.add(solid.rope(path.spline([(s * br(BH), -.07, BH), (s * (br(BH) + .010), -.05, BH + .07), (s * (br(BH) + .014), 0, BH + .10), (s * (br(BH) + .010), .05, BH + .07), (s * br(BH), .07, BH)], 24), r=.010), "Wicker")
bk.texture({"Wicker": tex.like("wood", kind="weathered", color="#a87f45", wear=.4, dirt=.5)}, size=2048)
bk.done(collide="convex")
def basket(x, y, what, count, r, up, yaw):
    put("SM_Basket", at=(x, y, 0), yaw=yaw)
basket(-1.05, -.52, None, 0, 0, 0, 20)
for (i, (x, y, z, w)) in enumerate([(-1.13, -.50, .13, 0), (-.97, -.58, .14, 80), (-1.00, -.43, .15, 200), (-1.06, -.53, .275, 300)]):
    put("SM_Cabbage", at=(x, y, z), yaw=w, rot=(6 * (i - 1), 8 * (i - 2), w))
for (x, y, w) in ((.62, -.50, 0), (.98, -.42, 70), (.80, -.78, 140)):
    put("SM_Pumpkin", at=(x, y, 0), yaw=w)
put("SM_Pumpkin", at=(.80, -.53, .205), rot=(5, 8, 200))
sk = Asset("SM_Sack")
sk.add(world.prop("sack", .62, seed=2))
sk.done()
put("SM_Sack", at=(-1.78, -.10, 0), yaw=15); put("SM_Sack", at=(-1.72, .46, 0), yaw=100)
ba = Asset("SM_Barrel")
ba.add(world.prop("barrel", .85, age=.4, seed=2))
ba.texture({"Wood": tex.like("oak", wear=.4, dirt=.5), "Iron": IRON}, size=2048)
ba.done()
put("SM_Barrel", at=(1.90, .10, 0))
put("SM_CrateGreens", at=(1.90, .10, .855), yaw=20)

# ---- the square: cobbles, and houses behind
tex.cover("TBrick", "old brick"); tex.cover("TStone", "masonry"); tex.cover("TClay", "old tiles"); tex.cover("TBeams", "old beams")
tex.cover("TPlaster", "old plaster"); tex.cover("TWood", "old wood"); tex.cover("TMortar", "old plaster")
sq = Asset("SM_Square")
sq.box((40, 40, .10), at=(0, 6, -.055), mat="Street")
sq.done(collide="box")
tex.cover("Street", "cobbles", size=2048)
put("SM_Square", at=(0, 0, 0))
for (i, (kind, x, w, st)) in enumerate([("timber", -5.6, 5.6, 3), ("plaster", .2, 5.8, 3), ("stone", 6.2, 6.0, 3), ("timber", 12.2, 5.6, 3), ("plaster", -11.6, 6.0, 3)]):
    t = Asset("SM_House%d" % i)
    t.add(world.house(kind, width=w, depth=8, storeys=st, seed=20 + i, front="gable" if i % 2 else "eaves"), mats={"Brick": "TBrick", "Stone": "TStone", "Clay": "TClay", "Beams": "TBeams", "Wood": "TWood", "Mortar": "TMortar"} | ({} if kind in ("stone", "brick") else {"Plaster": "TPlaster"}))
    t.done(collide="none")
    put("SM_House%d" % i, at=(x, 5.75, 0))

render("market", sky={"kind": "cumulus", "sun": [-140, 38], "ranges": 0}, camera={"from": (-1.55, -4.3, 1.62), "to": (.02, .1, 1.18), "lens": 36, "fstop": 5.6}, size=[1600, 1200])
