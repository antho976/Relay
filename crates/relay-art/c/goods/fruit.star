# ---- fruit and vegetables
def skin(o, cols, speck=None, streak=None, rough=.32, size=.03, up=0, bumps=0):
    s = o["seed"]
    l = [layer(color=tex.ramp((n("fbm", size, rough=.6, warp=.4, seed=s) * 1.2 - .1 + (tex.mark("side") - .5) * up).clamp(0, 1), cols), rough=rough + n("fbm", .01, seed=s) * .12, metal=0, height=n("cells", .0028, seed=s) * -bumps + n("fbm", .02) * .0002)]
    if streak != None: l.append(layer(color=streak, mask=(tex.mark("streak") * n("fbm", .006, rough=.7, warp=.5, stretch=1, seed=s + 1)).step(.24, .52) * .75))
    if speck != None: l.append(layer(color=speck, mask=n("spots", .0042, share=.4, seed=s + 2).step(.45, .95) * .6))
    return l
def stem(g, pts, r=.0014, color="#4a3520"): return put_(g, bar(pts, r, 7), "Stem", [layer(color=tex.ramp(n("fbm", .004), [color, "#6e5636"]), rough=.8, height=n("fbm", .0015) * .0003)])
WHITE = ["#efe2b4", "#f7efcf", "#fbf6e0"]
def halved(c, at=(0, 0, 0), rot=(0, 0, 0)): return c.meld(solid.box((.6, .6, .6), at=(0, 0, .3)).move(rot=rot).move(at=at), cut=True, join=0, mark="cut")
def eaten_core(c, h, r, z0=0):
    # What is left when all round has been bitten off.
    for i in range(9):
        a = i * 2.4; z = z0 + h * (.32 + .36 * ((i * 5) % 9) / 8.)
        c = bite(c, (r * 1.0 * cos(a), r * 1.0 * sin(a), z), (cos(a), sin(a), 0), r * .56)
    return c
def apple(o, cols=None, pear=False):
    r = o["rng"]; s = .036 + .003 * r.random()
    cols = cols or pick(o, [["#c9a032", "#b8241c", "#7a0f14"], ["#7fa030", "#9db83a", "#c3c94e"], ["#d9b23a", "#cf5a26", "#a81f1a"]])
    if o["color"] != None: cols = [o["color"], o["color"], "#5a1512"]
    c = clay(.0008)
    if pear: c = c.ball((0, 0, s * .92), (s, s * .98, s * .92)).ball((0, 0, s * 2.05), (s * .56, s * .56, s * .78), join=s * .7); top = s * 2.82
    else:
        c = c.ball((0, 0, s * .98), (s, s, s * .94))
        for i in range(5): a = 2 * pi * i / 5 + .2; c = c.ball((s * .42 * cos(a), s * .42 * sin(a), s * .98), (s * .62, s * .62, s * .93), join=s * .3)
        c = c.swell([(s * .62, -s * .34, [(0, 0, s * 1.95)]), (s * .42, -s * .20, [(0, 0, 0)])]); top = s * 1.60
    c = c.strokes((.002, .005), (-.0002, .0002), (.01, .02), n=200, along=(0, 0, 1), seed=o["seed"], mark="streak")
    whole = True
    if is_(o, "eaten"): c = bite(bite(c, (s * .98, -s * .18, s * 1.0), (1, -.2, 0), s * .5), (s * .86, s * .42, s * 1.12), (1, .5, .1), s * .42)
    if is_(o, "core"): c = eaten_core(c, top + s * .3, s)
    if is_(o, "cut"): c = c.meld(solid.box((.2, .2, .2), at=(0, -.1, .05)), cut=True, join=0, mark="cut").ball((0, 0, s * .95), (s * .26, .004, s * .34), cut=True, join=.002, mark="pip")
    if is_(o, "rotten"): c = c.swell([(s * .7, -s * .22, [(s * .8, -s * .5, s * .9)]), (s * .5, -s * .2, [(-s * .6, -s * .7, s * 1.2)])], mark="bad")
    g = new(o); brown = ["#c49a52", "#dcbc78", "#e9d29a"] if is_(o, "core", "eaten") else WHITE
    put_(g, c.fewer(tris=1500), "Skin", skin(o, cols, speck="#e8d49a", streak="#8a1a14" if not pear else None, size=.04) + [flesh("bite", brown), flesh("cut", WHITE), layer(color="#c9ab66", rough=.5, mask=tex.mark("pip").step(.3, .7))] + rot_(o))
    return stem(g, [(0, 0, top - .006), (.001, 0, top + .006), (.005, .001, top + .016)])
def pear(o): return apple(o, pick(o, [["#8a9a34", "#b8b344", "#d3c25c"], ["#a8892e", "#c7a13c", "#9a5a28"]]), True)
def citrus(o, cols, r, long_=1.0, inside=("#e8932a", "#f6c26a"), tip=0):
    c = clay(.0008).ball((0, 0, r), (r * long_, r, r * .97))
    if tip: c = c.ball((r * long_ * 1.02, 0, r), (.008, .0065, .0065), join=.008).ball((-r * long_ * .98, 0, r), (.006, .006, .006), join=.008)
    else: c = c.swell([(.008, -.003, [(0, 0, 2 * r)])])
    if is_(o, "cut", "eaten"):
        c = c.meld(solid.box((.2, .2, .2), at=(.1, 0, .04)) if tip else solid.box((.2, .2, .2), at=(0, -.1, .04)), cut=True, join=0, mark="cut")
        k = 10
        for i in range(k):
            a = 2 * pi * i / k; u, v = cos(a), sin(a)
            w = [(r * .16, .0012), (r * .50, r * .13), (r * .74, r * .175), (r * .80, r * .12)]
            c = c.limb([(0, u * q, r + v * q, e, .0022) if tip else (u * q, 0, r + v * q, e, .0022) for q, e in w], up=(1, 0, 0) if tip else (0, 1, 0), join=.0004, mark="pulp")
    if is_(o, "rotten"): c = c.swell([(r * .8, -r * .2, [(r * .5, -r * .7, r * 1.2)])], mark="bad")
    return put_(new(o), c.fewer(tris=1700), "Skin", skin(o, cols, rough=.38, bumps=.0005) + [flesh("cut", ["#f0e2b8", "#f8f0d4"], rough=.6), layer(color=tex.ramp(n("fibres", .006), list(inside)), rough=.16, height=n("cells", .003) * .0003, mask=tex.mark("pulp").step(.35, .6))] + rot_(o), rot=(0, 0, -90 if tip and is_(o, "cut") else 0))
def orange(o): return citrus(o, [own(o, "#d9741a"), own(o, "#e88a22")], .039)
def lemon(o): return citrus(o, [own(o, "#e0b81e"), own(o, "#efd040")], .029, 1.28, ("#ecd66a", "#f6eca8"), 1)
def banana(o, many=1):
    g = new(o); s = o["seed"]
    many = 1 if is_(o, "eaten") else many
    for i in range(many):
        a = (i - (many - 1) / 2.0) * .21; R = .115
        pts = [(R * sin(t) , 0, .006 + (R - R * cos(t)) * .62 + .010, .0045 if abs(t) > .80 else .0150 + .002 * cos(t * 2)) for t in [(-.88 + 1.76 * j / 10.) for j in range(11)]]
        c = clay(.0009).limb(pts).draw([(.004, .0016, [(p[0], .011 * q, p[2] + .010 * w) for p in pts[1:-1]]) for q, w in ((1, .5), (-1, .5), (0, -1.2))])
        c = c.limb([(pts[0][0] + .003, 0, pts[0][2], .0050), (pts[0][0] - .012, 0, pts[0][2] + .012, .0045), (pts[0][0] - .020, 0, pts[0][2] + .017, .006)], join=.004, mark="tip").ball((pts[-1][0] + .001, 0, pts[-1][2] + .001), .0044, join=.002, mark="tip")
        if is_(o, "eaten"):
            c = c.meld(solid.box((.1, .1, .1), at=(.062, 0, .07), rot=(0, 25, 0)), cut=True, join=0, mark="none")
            meat = clay(.0008).limb([(p[0], p[1], p[2], p[3] * .82) for p in pts[3:8]]); g = put_(g, bite(meat, (.066, 0, .042), (1, 0, .6), .012).fewer(tris=500), "Meat", [layer(color=tex.ramp(n("fbm", .006), ["#ead9a0", "#f6ecc4"]), rough=.55, height=n("fbm", .003) * .0004)])
            for k in range(3): c = c.flap([(.020 + dx * .001, (k - 1) * .014 + dy * .001, .034 + dz * .001) for dx, dy, dz in ((0, -7, -6), (16, -9 + (k - 1) * 16, -4), (30, (k - 1) * 30, -16), (16, 9 + (k - 1) * 16, -4), (0, 7, -6))], .0016, join=.002)
        put_(g, c.fewer(tris=900), "Skin", [layer(color=tex.ramp((n("fbm", .05, rough=.5, seed=s) + tex.mark("tip") * -.8).clamp(0, 1), ["#6f7a2a", own(o, "#dcae24"), own(o, "#eec63a")]), rough=.42, metal=0),
            layer(color="#4a2a12", mask=((n("spots", .006, share=.4, seed=s) * n("fbm", .03, seed=s + 1)).step(.34, .5) * (1 if is_(o, "used", "rotten") else .45)).clamp(0, 1)), layer(color="#2a1a0c", rough=.8, mask=(tex.mark("tip") * n("fbm", .006, seed=4)).step(.35, .7)), layer(color="#efe3b8", rough=.7, mask=tex.mark("none").step(.4, .6))] + rot_(o, .8), rot=(0, 0, degrees(a)), at=(-.105 + .105 * cos(a), .105 * sin(a), .0016 * i) if many > 1 else (0, 0, 0))
    return g
def grapes(o):
    r = o["rng"]; g = new(o); balls = []; cols = pick(o, [["#2a1230", "#4a1f4a", "#6a3560"], ["#7f9a3a", "#a5b855", "#c6cc78"]]); w = [2, 4, 6, 7, 7, 6]
    k = 0 if not is_(o, "eaten") else 14
    for row_, m in enumerate(w):
        for i in range(m):
            for lay in range(2 if m > 4 else 1):
                y = (i - (m - 1) / 2.) * .0165 + .003 * r.uniform(-1, 1); x = -.052 + row_ * .0185 + .004 * r.uniform(-1, 1)
                balls.append((x, y * (.8 if lay else 1), .0092 + lay * .0135 + .002 * r.random()))
    if k: balls = [b for i, b in enumerate(balls) if i % 3 == 0]
    one = solid.ball((.0092, .0088, .0092), seg=12)
    many = one.move(at=balls[0])
    many = many.add(*[one.move(at=b, scale=.9 + .2 * r.random()) for b in balls[1:]])
    put_(g, many, "Grape", [layer(color=tex.ramp((n("fbm", .02, seed=o["seed"]) * .6 + tex.part() * .5).clamp(0, 1), cols if o["color"] == None else [o["color"], o["color"]]), rough=.24, metal=0), layer(color="#b9b4c8", rough=.8, mask=n("fbm", .008, rough=.7, seed=3).step(.45, .8) * .35)] + rot_(o))
    tw = [(-.058, 0, .012), (-.02, .002, .024), (.03, 0, .025), (.062, 0, .030), (.075, .004, .036)]
    stem(g, tw, .0016, "#5d4a22")
    if k:
        for i in range(12): p = (-.04 + i * .009, (.011 if i % 2 else -.011), .018 + .004 * (i % 3)); stem(g, [(p[0] + .006, 0, .023), p], .0009, "#5d4a22")
    return g
def strawberry(o):
    c = clay(.0006).ball((0, 0, .017), (.0145, .0145, .0125)).ball((0, 0, .0095), (.0085, .0085, .0098), join=.010)
    sd = [(i * 2.399, .004 + .020 * i / 52.) for i in range(52)]
    for a, z in sd: rr_ = .0142 * sqrt(max(0.05, 1 - ((z - .017) / .0165) * ((z - .017) / .0165))); c = c.swell([(.0015, -.0009, [(rr_ * cos(a), rr_ * sin(a), z)])], mark="seed")
    if is_(o, "eaten"): c = bite(c, (.010, -.004, .006), (1, -.3, -.5), .009)
    g = put_(new(o), c.fewer(tris=700), "Skin", [layer(color=tex.ramp(n("fbm", .012, seed=o["seed"]), ["#a3101a", "#c81f22", "#d8402c"]), rough=.26, metal=0), layer(color="#e3c04e", rough=.5, height=.0004, mask=tex.mark("seed").step(.55, .8)), flesh("bite", ["#e86a58", "#f3a08a"])] + rot_(o))
    leaf = plate_([(0, -.0016), (.007, -.003), (.0145, 0), (.007, .003), (0, .0016)], t=.0005, at=(0, 0, 0))
    for i in range(7): put_(g, leaf.bend(-34, axis="x"), "Leaf", [layer(color=tex.ramp(n("fbm", .006), ["#3f6a22", "#5f8a34"]), rough=.6)], at=(0, 0, .0288), rot=(0, 0, i * 51.4 + 4 * (i % 2)))
    return stem(g, [(0, 0, .028), (.001, 0, .034), (.004, 0, .040)], .0009, "#4f7a2c")
def cherries(o):
    g = new(o)
    for i in range(2):
        x = -.013 + i * .027; put_(g, clay(.0006).ball((0, 0, .0105), (.0118, .0112, .0105)).swell([(.006, -.0028, [(0, 0, .021)])]).fewer(tris=450), "Skin", skin(o, [own(o, "#5a0a14"), own(o, "#93101c"), own(o, "#b5202a")], rough=.12, size=.012) + rot_(o), at=(x, .004 * i, 0))
        stem(g, [(x, .004 * i, .018), (x * .8 + .004, .004, .036), (.004, .006, .056)], .0009, "#6a7a34")
    return g
def pineapple(o):
    prof = mm((0, 0), (34, 2), (47, 20), (54, 60), (53, 100), (46, 138), (33, 158), (0, 164))
    c = clay(.0016).meld(solid.lathe(prof, seg=64), join=0)
    for r_ in range(10):
        for i in range(12):
            a = 2 * pi * (i + .5 * (r_ % 2)) / 12; z = .012 + r_ * .0155; R = [.040, .047, .051, .0535, .054, .0535, .052, .049, .044, .037][r_]
            c = c.ball((R * cos(a), R * sin(a), z), (.0125, .0125, .0082), rot=(0, 0, degrees(a)), join=.0015, mark="eye").ball(((R + .0105) * cos(a), (R + .0105) * sin(a), z + .002), .0022, join=.003, mark="thorn")
    if is_(o, "cut"): c = c.meld(solid.box((.3, .3, .3), at=(0, 0, .245)), cut=True, join=0, mark="cut")
    g = put_(new(o), c.fewer(tris=4200), "Skin", [layer(color=tex.ramp(tex.mark("eye") * .7 + n("fbm", .02, seed=o["seed"]) * .4, ["#3f3216", "#a06a1e", "#c98a2a", "#8a8a30"]), rough=.55, metal=0), layer(color="#5a3a1a", rough=.8, mask=tex.mark("thorn").step(.3, .7)), flesh("cut", ["#e8c23c", "#f4dc70"], rough=.25)] + rot_(o))
    if is_(o, "cut"): return g
    lf = [layer(color=tex.ramp(n("fibres", .01, seed=2), ["#47682e", "#6f8d4a", "#93a86a"]), rough=.5)]
    for i in range(34):
        a = i * 2.399; k = i / 34.; L = .05 + .075 * (1 - abs(k - .55)); up = 20 + 62 * k
        put_(g, plate_([(0, -.007), (L * .5, -.0075), (L, 0), (L * .5, .0075), (0, .007)], t=.0012).bend(28 - 20 * k, axis="x"), "Leaf", lf, at=((.018 * (1 - k)) * cos(a), (.018 * (1 - k)) * sin(a), .160 + .012 * k), rot=(0, -up, degrees(a)))
    return g
def melon(o):
    c = clay(.0024).ball((0, 0, .105), (.135, .112, .105))
    if is_(o, "cut", "eaten"): c = c.meld(solid.box((.4, .4, .4), at=(.2, 0, .1)), cut=True, join=0, mark="cut").ball((-.02, 0, .105), (.03, .099, .092), join=0, mark="red")
    if is_(o, "cut", "eaten"): c = c.meld(solid.box((.4, .4, .4), at=(.2, 0, .1)), cut=True, join=0, mark="face")
    c = c.mark("streak", (n("fbm", .06, rough=.7, warp=.8, seed=o["seed"]) * .5 + tex.noise("ridge", .045, stretch=1, seed=o["seed"]) * .5).step(.35, .7), fine=.004).mark("heart", tex.ball((0, 0, .105), .1).step(1.0, .93), fine=.004)
    s = o["seed"]
    g = put_(new(o), c.fewer(tris=2600), "Skin", [layer(color=tex.ramp(n("fbm", .02, seed=s), ["#6f8f3a", "#86a548"]), rough=.32, metal=0), layer(color="#1f3f1c", mask=(n("ridge", .055, rough=.7, warp=.35, seed=s, stretch=(3, 1, 1))).step(.62, .80)),
        flesh("face", ["#dfe6b4", "#eef0cc"], rough=.4), layer(color=tex.ramp(n("fbm", .012, rough=.7), ["#c3262a", "#dc4a40", "#e8685a"]), rough=.24, height=n("fbm", .004) * .0008, mask=(tex.mark("face") * tex.mark("heart")).step(.35, .6)), layer(color="#1a0e0a", rough=.3, mask=(n("grit", .013, share=.12, seed=s).step(.58, .64) * tex.mark("face") * tex.mark("heart")).step(.4, .6))] + rot_(o), rot=(0, 0, -62 if is_(o, "cut", "eaten") else 0))
    return g
def pumpkin(o):
    c = clay(.0024); r = .105 + .02 * o["rng"].random()
    for i in range(11): a = 2 * pi * i / 11; c = c.ball((r * .56 * cos(a), r * .56 * sin(a), r * .72), (r * .46, r * .34, r * .72), rot=(0, 0, degrees(a)), join=.006)
    c = c.ball((0, 0, r * .70), (r * .62, r * .62, r * .58), join=.01)
    if is_(o, "carved"):
        c = c.ball((0, 0, r * .75), (r * .80, r * .80, r * .56), cut=True, join=0, mark="cut")
        tri = [(-.022, 0), (.022, 0), (0, .034)]
        for x in (-.040, .040): c = c.meld(plate_(tri, t=.2, at=(x, -.03, r * .82), rot=(90, 0, 0)), cut=True, join=0, mark="cut")
        c = c.meld(plate_([(-.066, .030), (-.05, 0), (-.030, .004), (-.024, -.012), (-.008, -.006), (.008, -.016), (.024, -.006), (.030, -.012), (.05, 0), (.066, .030), (.030, .014), (.02, .024), (.006, .010), (-.012, .012), (-.02, .024), (-.036, .012)], t=.2, at=(0, -.03, r * .38), rot=(90, 0, 0)), cut=True, join=0, mark="cut")
    g = put_(new(o), c.fewer(tris=3000), "Skin", skin(o, [own(o, "#a8480e"), own(o, "#cf6a14"), own(o, "#df8a2c")], speck="#e8b060", rough=.42, size=.06) + [flesh("cut", ["#e0912e", "#efb458"], rough=.5)] + rot_(o))
    return put_(g, clay(.0012).limb([(0, 0, r * 1.16, .018), (.004, 0, r * 1.34, .011), (.014, .004, r * 1.52, .010), (.026, .006, r * 1.60, .012)], strands=5).fewer(tris=500), "Stem", [layer(color=tex.ramp(n("fbm", .01), ["#5a5a2c", "#8a8450"]), rough=.8)])
def tomato(o):
    r = .033 + .004 * o["rng"].random(); c = clay(.0008).ball((0, 0, r * .85), (r, r, r * .82))
    for i in range(6): a = 2 * pi * i / 6; c = c.draw([(.010, -.0018, [(r * .25 * cos(a), r * .25 * sin(a), r * 1.6), (r * .8 * cos(a), r * .8 * sin(a), r * 1.2)])])
    c = c.swell([(r * .4, -r * .16, [(0, 0, r * 1.68)])])
    if is_(o, "cut"):
        c = c.meld(solid.box((.2, .2, .2), at=(0, -.1, .05)), cut=True, join=0, mark="cut")
        for i in range(4): a = pi / 4 + i * pi / 2; c = c.ball((r * .5 * cos(a), 0, r * .85 + r * .42 * sin(a)), (r * .24, .003, r * .19), cut=True, join=.001, mark="pulp")
    if is_(o, "eaten"): c = bite(c, (r * .95, -r * .3, r), (1, -.3, .2), r * .6)
    g = put_(new(o), c.fewer(tris=1300), "Skin", skin(o, [own(o, "#c8561c"), own(o, "#c2210f"), own(o, "#b0160e")], rough=.14, size=.05) + [flesh("cut", ["#d8503a", "#e88468"], rough=.25), flesh("bite", ["#d8503a", "#e88468"], rough=.2), layer(color=tex.ramp(n("grit", .004, share=.6), ["#c8501e", "#e6a03c"]), rough=.12, mask=tex.mark("pulp").step(.35, .6))] + rot_(o))
    leaf = plate_([(0, -.0014), (.010, -.0022), (.021, 0), (.010, .0022), (0, .0014)], t=.0006)
    for i in range(5): put_(g, leaf.bend(24, axis="x"), "Leaf", [layer(color=tex.ramp(n("fbm", .006), ["#365c1c", "#5c8432"]), rough=.6)], at=(0, 0, r * 1.60), rot=(0, 0, i * 72))
    return stem(g, [(0, 0, r * 1.52), (.002, 0, r * 1.68 + .004), (.006, 0, r * 1.68 + .010)], .0017, "#4f7a2c")
def potato(o):
    r = o["rng"]; c = clay(.0011).ball((0, 0, .026), (.044, .031, .026)).ball((.016 * r.uniform(-1, 1), .006, .029), (.026, .026, .024), join=.02).ball((-.022, -.004, .025), (.022, .024, .022), join=.02)
    for i in range(7): a = i * 2.4; z = .3 * sin(i * 1.7); c = c.swell([(.0045, -.0018, [(.043 * cos(a) * sqrt(1 - z * z), .031 * sin(a) * sqrt(1 - z * z), .026 + .026 * z)])], mark="eye")
    if is_(o, "cut"): c = c.meld(solid.box((.2, .2, .2), at=(.112, 0, .05), rot=(0, 0, 8)), cut=True, join=0, mark="cut")
    s = o["seed"]
    return put_(new(o), c.fewer(tris=1000), "Skin", [layer(color=tex.ramp(n("fbm", .02, rough=.7, seed=s), ["#7a5a34", own(o, "#a98350"), "#c5a26a"]), rough=.85, metal=0, height=n("fbm", .004, rough=.75) * .0004), layer(color="#4a3420", mask=n("fbm", .010, rough=.8, seed=s + 1).step(.55, .75) * .8), layer(color="#54391f", mask=tex.mark("eye").step(.3, .8) * .7), flesh("cut", ["#e8d58e", "#f2e6ae"], rough=.35)] + rot_(o))
def onion(o):
    cols = pick(o, [["#8a4a1c", "#b87430", "#d6a25c"], ["#4a1530", "#742346", "#9a4a68"], ["#d8d4c0", "#ece8d6", "#f4f1e4"]])
    c = clay(.0008).ball((0, 0, .029), (.034, .034, .029)).limb([(0, 0, .046, .017), (0, 0, .060, .006), (.002, 0, .074, .0035), (.005, .001, .082, .0045)], join=.012, mark="neck")
    for i in range(22): a = 2 * pi * i / 22; c = c.draw([(.0022, .0004 if i % 2 else -.0004, [(.010 * cos(a), .010 * sin(a), .058), (.034 * cos(a), .034 * sin(a), .029), (.012 * cos(a), .012 * sin(a), .002)])], mark="line")
    if is_(o, "cut"):
        c = c.meld(solid.box((.2, .2, .2), at=(0, -.1, .05)), cut=True, join=0, mark="cut")
        for i in range(5): q = .006 + i * .0055; c = c.draw([(.0014, -.0008, [(q * cos(t * pi / 10), 0, .029 + q * .85 * sin(t * pi / 10)) for t in range(21)])], mark="ring", taper=0)
    s = o["seed"]
    return put_(new(o), c.fewer(tris=1400), "Skin", [layer(color=tex.ramp((n("fibres", .02, seed=s) * .5 + n("fbm", .02, seed=s) * .5).clamp(0, 1), cols if o["color"] == None else [o["color"], o["color"]]), rough=.35, metal=0), layer(color=cols[0], mask=tex.mark("line").step(.3, .9) * .5), layer(color="#7a5a34", rough=.8, mask=tex.mark("neck").step(.5, .9) * .7), flesh("cut", ["#ece6d0", "#f8f5e8"], rough=.25), layer(color="#c9b8a0", mask=tex.mark("ring").step(.3, .8) * .8)] + rot_(o))
def carrot(o):
    c = clay(.0008).limb([(-.085, 0, .0045, .0016), (-.05, .001, .0075, .0065), (0, 0, .0110, .0105), (.045, 0, .0135, .0135), (.066, 0, .0135, .0130), (.074, 0, .0135, .009)])
    for i in range(26): x = -.07 + i * .0055; a = i * 2.4; w = .004 + .010 * (x + .085) / .15; c = c.draw([(.0014, -.0007, [(x, w * cos(a - .5), .012 + w * sin(a - .5)), (x, w * cos(a), .012 + w * sin(a)), (x, w * cos(a + .5), .012 + w * sin(a + .5))])], mark="line")
    if is_(o, "eaten"): c = c.meld(solid.box((.1, .1, .1), at=(-.075, 0, .02), rot=(0, 0, 12)), cut=True, join=0, mark="cut")
    g = put_(new(o), c.fewer(tris=1000), "Skin", [layer(color=tex.ramp(n("fbm", .03, seed=o["seed"]), [own(o, "#c25a14"), own(o, "#dc7420"), own(o, "#e88c34")]), rough=.5, metal=0), layer(color="#8a4a18", mask=tex.mark("line").step(.3, .9) * .7), flesh("cut", ["#e88a2c", "#f0a850"], rough=.35)] + rot_(o))
    lf = [layer(color=tex.ramp(n("fbm", .01), ["#3d6a24", "#6a9440"]), rough=.6)]
    for i in range(6):
        a = i * 1.05; put_(g, bar([(.070, 0, .0135), (.095, .006 * cos(a), .020 + .004 * sin(a)), (.135, .020 * cos(a), .022 + .012 * sin(a))], lambda t: .0014 - .0009 * t, 6), "Leaf", lf)
        for k in range(4): put_(g, plate_([(0, 0), (.007, -.006), (.016, -.004), (.02, 0), (.016, .004), (.007, .006)], t=.0004), "Leaf", lf, at=(.096 + k * .010, .007 * cos(a) + k * .0035 * cos(a), .021 + .004 * sin(a) + k * .002 * sin(a)), rot=(20 * (k % 3), 10, (55 if k % 2 else -55) + 10 * i))
    return g
def cabbage(o):
    r = .078; c = clay(.0014).ball((0, 0, .074), (r, r, .072))
    def on(a, e, k=1.0): return (r * k * cos(a) * cos(e), r * k * sin(a) * cos(e), .074 + .072 * k * sin(e))
    for i in range(7):
        a = i * 2.399; top = .55 + .5 * ((i * 3) % 7) / 7.
        rim = [on(a + 1.15 * sin(t * pi / 10), -1.1 + (top + 1.1) * (.5 - .5 * cos(t * pi / 10)) + .05 * sin(t * 2.3 + i)) for t in range(11)]
        for q in (1, -1): c = c.swell([(.013, .0034, [on(a + q * 1.15 * sin(t * pi / 10), -1.1 + (top + 1.1) * (.5 - .5 * cos(t * pi / 10)) + .05 * sin(t * 2.3 + i)) for t in range(11)], on(a, -.2))], mark="leaf")
        c = c.draw([(.0042, .0022, [on(a, -1.2 + (top + 1.0) * k / 4.) for k in range(5)])], mark="line")
        for k in range(4):
            for q in (1, -1): e = -.9 + (top + .7) * k / 4.; c = c.draw([(.0024, .0011, [on(a, e), on(a + q * .32, e + .28), on(a + q * .62, e + .42)])], mark="line")
    cols = pick(o, [["#5d8a3a", "#8fb35c", "#c3d694"], ["#3a1a3c", "#6a2f62", "#9a6a92"]])
    return put_(new(o), c.fewer(tris=2600), "Leaf", [layer(color=tex.ramp((n("fbm", .05, rough=.6, seed=o["seed"]) + tex.edge(.006) * .3).clamp(0, 1), cols), rough=.45, metal=0, height=n("cells", .010, seed=2) * -.0008), layer(color="#dfe8bc", mask=tex.mark("line").step(.2, 1) * .55)] + rot_(o))
def corn(o):
    c = clay(.0010).limb([(-.095, 0, .022, .008), (-.07, 0, .022, .018), (0, 0, .022, .0215), (.07, 0, .022, .0215), (.088, 0, .022, .016)])
    for i in range(24):
        x = -.082 + i * .0070; w = .0205 if x > -.05 else .0205 * (1 - ((x + .05) / .045) * ((x + .05) / .045) * .55)
        for j in range(12): a = 2 * pi * j / 12; c = c.ball((x, w * cos(a), .022 + w * sin(a)), (.0034, .0052, .0046), rot=(degrees(a) - 90, 0, 0), join=.0004, mark="grain")
    if is_(o, "eaten"): c = c.meld(solid.tube([(-.02, 0, .022), (.05, 0, .022)], .03).cut(solid.tube([(-.1, 0, .022), (.1, 0, .022)], .0185)), cut=True, join=0, mark="cut")
    g = put_(new(o), c.fewer(tris=2600), "Grain", [layer(color=tex.ramp((tex.mark("grain") * .6 + n("fbm", .012, seed=o["seed"]) * .5).clamp(0, 1), ["#8a6a24", own(o, "#e2ac22"), own(o, "#f2cc4c")]), rough=.25, metal=0), flesh("cut", ["#d8c088", "#e8d8a8"], rough=.8, high=.0012)] + rot_(o))
    for i in range(4): put_(g, plate_([(0, -.012), (.05, -.024), (.11, -.012), (.135, 0), (.11, .012), (.05, .024), (0, .012)], t=.0009).bend(26, axis="x"), "Husk", [layer(color=tex.ramp(n("fibres", .02), ["#7f9a4a", "#a9ba6c", "#cfd49a"]), rough=.7)], at=(.085, 0, .022), rot=(0, [4, -14, 8, -6][i], 180 + [22, -4, -26, 6][i]))
    return g
def pepper(o, chilli=False):
    col = own(o, pick(o, ["#b3141a", "#e0a81c", "#3f7a24", "#d8621a"]) if not chilli else "#b0141a"); g = new(o)
    if chilli: c = clay(.0006).limb([(-.050, .012, .006, .0012), (-.034, .003, .006, .0050), (-.010, 0, .0085, .0078), (.018, 0, .0095, .0092), (.030, 0, .0095, .0062)])
    else:
        c = clay(.0011)
        for i in range(4): a = pi / 4 + i * pi / 2; c = c.ball((.018 * cos(a), .018 * sin(a), .050), (.026, .026, .040), join=.008).ball((.014 * cos(a), .014 * sin(a), .018), (.018, .018, .018), join=.012)
        c = c.swell([(.018, -.012, [(0, 0, .090)])])
        if is_(o, "cut"): c = c.meld(solid.box((.2, .2, .2), at=(0, -.1, .05)), cut=True, join=0, mark="cut").ball((0, 0, .048), (.036, .036, .034), cut=True, join=.003, mark="hollow")
    put_(g, c.fewer(tris=1400 if not chilli else 600), "Skin", skin(o, [col, col, col], rough=.12, size=.05) + [flesh("cut", ["#ecd9a0", "#f3e8c0"], rough=.3), flesh("hollow", ["#e8c98a", "#f0dcae"], rough=.4)] + rot_(o))
    return stem(g, [(.030, 0, .0095), (.040, 0, .011), (.052, -.004, .016)], .0024, "#4c7a2a") if chilli else stem(g, [(0, 0, .076), (.002, 0, .090), (.008, 0, .100)], .0045, "#4c7a2a")
def mushroom(o):
    c = clay(.0007).limb([(0, 0, .002, .0085), (0, 0, .018, .0070), (0, 0, .030, .0080)]).ball((0, 0, .032), (.026, .026, .017), join=.002, mark="cap").meld(solid.cyl(.022, .02, at=(0, 0, .020)), cut=True, join=.001, mark="gill").limb([(0, 0, .002, .0085), (0, 0, .018, .0070), (0, 0, .032, .0080)], join=.001, mark="stalk")
    return put_(new(o), c.fewer(tris=900), "Cap", [layer(color=tex.ramp(n("fbm", .015, rough=.65, seed=o["seed"]), [own(o, "#d8cbb2"), "#efe6d4", "#f8f3e8"]), rough=.7, metal=0), layer(color="#6a4a3a", mask=(tex.mark("gill") * n("ridge", .003)).step(.2, .5)), layer(color="#a08a68", mask=n("spots", .008, share=.3, seed=3).step(.4, .8) * .5)] + rot_(o))
def cucumber(o):
    col = own(o, "#2f5a24"); c = clay(.0010).limb([(-.10, .004, .020, .008), (-.085, .002, .020, .018), (0, -.003, .021, .0215), (.08, .002, .020, .019), (.10, .004, .020, .009)])
    for i in range(9): a = 2 * pi * i / 9; c = c.draw([(.006, .0010, [(-.09, .016 * cos(a), .020 + .016 * sin(a)), (0, .021 * cos(a) - .003, .021 + .021 * sin(a)), (.09, .017 * cos(a), .020 + .017 * sin(a))])], mark="line")
    if is_(o, "cut"): c = c.meld(solid.box((.2, .2, .2), at=(.13, 0, .05)), cut=True, join=0, mark="cut")
    g = put_(new(o), c.fewer(tris=1100), "Skin", [layer(color=tex.ramp(n("fbm", .03, seed=o["seed"]), ["#1f4219", col, "#54813a"]), rough=.35, metal=0, height=n("spots", .008, share=.3).step(.5, .9) * .0005), layer(color="#8fae5c", mask=tex.mark("line").step(.4, 1) * .5), flesh("cut", ["#d0dca0", "#e8eecc"], rough=.2)] + rot_(o))
    if is_(o, "cut"):
        for i in range(4): put_(g, solid.cyl(.0200, .004, seg=28).bevel(.0004), "Slice", [layer(color=tex.ramp(n("fbm", .006), ["#cbd898", "#e6edc6"]), rough=.18), layer(color=col, rough=.35, mask=tex.edge(.0012).step(.2, .5))], at=(.058 + i * .011, .002 * (i % 2), .012 + (.006 if i == 0 else 0)), rot=(0, 62 if i < 3 else 88, 0))
    return g
def garlic(o):
    c = clay(.0007)
    for i in range(8): a = 2 * pi * i / 8; c = c.ball((.0115 * cos(a), .0115 * sin(a), .0165), (.0135, .0088, .0165), rot=(0, 0, degrees(a)), join=.003)
    c = c.limb([(0, 0, .024, .011), (0, 0, .034, .0045), (.001, 0, .048, .0028)], join=.008)
    return put_(new(o), c.fewer(tris=900), "Skin", [layer(color=tex.ramp((n("fibres", .012, seed=o["seed"]) * .6 + n("fbm", .02) * .4).clamp(0, 1), ["#d2c3ac", "#ece4d4", "#f7f3ea"]), rough=.55, metal=0), layer(color="#9a6a8a", mask=(n("fibres", .006, seed=3) * n("fbm", .02, seed=5)).step(.32, .5) * .4)] + rot_(o))
WHOLE = ["new", "cut", "rotten"]
for name, fn, states in [("apple", apple, ["new", "cut", "eaten", "core", "rotten"]), ("pear", pear, ["new", "cut", "eaten", "core", "rotten"]), ("orange", orange, WHOLE), ("lemon", lemon, WHOLE), ("banana", banana, ["new", "used", "eaten", "rotten"]), ("bananas", lambda o: banana(o, 5), ["new", "used", "rotten"]),
        ("grapes", grapes, ["new", "eaten", "rotten"]), ("strawberry", strawberry, ["new", "eaten", "rotten"]), ("cherries", cherries, ["new", "rotten"]), ("pineapple", pineapple, WHOLE), ("melon", melon, WHOLE), ("pumpkin", pumpkin, ["new", "carved", "rotten"]), ("tomato", tomato, ["new", "cut", "eaten", "rotten"]),
        ("potato", potato, WHOLE), ("onion", onion, WHOLE), ("carrot", carrot, ["new", "eaten", "rotten"]), ("cabbage", cabbage, ["new", "rotten"]), ("corn", corn, ["new", "eaten", "rotten"]), ("pepper", pepper, WHOLE), ("chilli", lambda o: pepper(o, True), ["new", "rotten"]), ("mushroom", mushroom, ["new", "rotten"]), ("cucumber", cucumber, WHOLE), ("garlic", garlic, ["new", "rotten"])]: kind(name, fn, "fruit", states)
