# ---- tools and what lies in a workshop
def steel(o, kind_="polished", **k): return like(o, "steel", kind=kind_, **k)
def grip(o, color): return [layer(color=color, rough=.55, metal=0, height=n("fbm", .003) * .00008), layer(color="#1a1512", rough=.7, mask=(n("fbm", .02, rough=.7, seed=o["seed"]) * (1 if is_(o, "used", "old") else .5)).step(.45, .7) * .5)]
def ash(o): return like(o, "wood", o["color"], kind="ash")
def hammer(o):
    g = new(o)
    put_(g, solid.loft([[(x, y * a, z * b) for y, z in rr(.026, .020, .008, 5)] for x, a, b in ((-.15, .95, 1.0), (-.10, 1.18, 1.25), (-.04, 1.05, 1.1), (.05, .78, .86), (.12, .80, .92), (.150, .86, .98))], cap=(True, True)), "Handle", ash(o), at=(0, 0, .0148))
    c = clay(.0008).meld(solid.cyl(.0135, .030, seg=40, at=(0, 0, 0), rot=(90, 0, 0)).bevel(.0018), at=(.134, -.050, .0148), join=0).meld(solid.cyl(.0098, .03, seg=32, rot=(90, 0, 0)), at=(.134, -.026, .0148), join=.003).meld(solid.box((.028, .040, .025), bev=.004), at=(.134, 0, .0148), join=.003)
    for q in (1, -1): c = c.limb([(.134, .016, .0148 + q * .004, .0085, .009), (.134 - .000, .040, .0148 + q * .0055, .0070, .005), (.130, .062, .0148 + q * .0068, .0060, .0030), (.118, .080, .0148 + q * .0075, .0045, .0014)], join=.002, up=(0, 0, 1))
    return put_(g, c.fewer(tris=1300), "Head", steel(o, "black" if o["seed"] % 3 == 0 else "polished"))
def mallet(o):
    g = new(o); w = ash(o); put_(g, solid.cyl(.0125, .27, seg=20, rot=(0, 90, 0)).bevel(.002), "Handle", w, at=(-.03, 0, .038)); return put_(g, solid.box((.075, .135, .075), bev=.006, seg=3), "Head", like(o, "wood", kind="oak"), at=(.105, 0, .038))
def axe(o):
    g = new(o); put_(g, solid.loft([[(x, y0 + y * a, z * b) for y, z in rr(.034, .021, .009, 5)] for x, y0, a, b in ((-.29, .012, 1.25, 1.0), (-.26, .004, 1.0, .95), (-.12, -.006, .85, .95), (.05, .004, .9, .95), (.20, .0, 1.1, 1.0), (.245, 0, 1.1, 1.0))], cap=(True, True)), "Handle", ash(o), at=(0, 0, .0165))
    c = clay(.0012).meld(solid.box((.062, .050, .032), bev=.004), at=(.215, .002, .0165), join=0).meld(solid.loft([[(.215 - b, y, .0165 - t), (.215 + b, y, .0165 - t), (.215 + b, y, .0165 + t), (.215 - b, y, .0165 + t)] for y, b, t in ((-.018, .028, .0145), (-.050, .030, .0085), (-.085, .046, .0040), (-.112, .064, .0010))], cap=(True, True)), join=.003).mark("edge", tex.axis("y").step(-.092, -.104), fine=.002)
    return put_(g, c.fewer(tris=900), "Head", steel(o, "black") + [layer(color="#c4c8ca", rough=.25, metal=1, mask=tex.mark("edge").step(.3, .6))])
def screwdriver(o):
    c = own(o, pick(o, ["#c8281c", "#e8a81c", "#2a5aa8", "#2f8a4a"])); g = new(o); hx = [(.0145 * cos(i * pi / 9) * (1 if i % 3 else .90), .0145 * sin(i * pi / 9) * (1 if i % 3 else .90)) for i in range(18)]
    put_(g, solid.loft([[(x, y * k, z * k) for y, z in hx] for x, k in ((-.105, .55), (-.100, .92), (-.085, 1.0), (-.045, 1.0), (-.022, .74), (-.012, .62), (-.004, .74), (0, .70))], cap=(True, True)), "Grip", [layer(color=c, rough=.22, metal=0), layer(color="#17181a", rough=.6, metal=0, mask=tex.cavity(.004).step(.3, .7) * .5)], at=(0, 0, .0142))
    put_(g, solid.cyl(.0032, .115, seg=14, rot=(0, 90, 0)), "Steel", steel(o), at=(.055, 0, .0142)); return put_(g, solid.loft([[(x, y, z) for y, z in ((-a, -b), (a, -b), (a, b), (-a, b))] for x, a, b in ((.110, .0028, .0028), (.120, .0040, .0022), (.128, .0036, .0007))], cap=(True, True)), "Steel", at=(0, 0, .0142))
def spanner(o):
    body = solid.box((.150, .0135, .0055), bev=.0018).join(solid.cyl(.0165, .0068, seg=32, at=(.082, 0, 0)).bevel(.0009), solid.cyl(.0140, .0068, seg=32, at=(-.082, 0, 0)).bevel(.0009))
    body = body.cut(solid.box((.030, .0135, .02), at=(.094, .004, 0), rot=(0, 0, 15)), solid.cyl(.0082, .02, seg=6, at=(-.082, 0, 0)), solid.box((.100, .0062, .002), bev=.0008, at=(0, 0, .0030)), solid.box((.100, .0062, .002), bev=.0008, at=(0, 0, -.0030)))
    return put_(new(o), body, "Steel", steel(o, "polished"), at=(0, 0, .0036))
def pliers(o):
    g = new(o); c = own(o, pick(o, ["#b8221c", "#2a5aa8", "#d8a01c"])); st = steel(o, "polished")
    for q in (1, -1):
        put_(g, clay(.0008).limb([(.006, q * -.003, .0072, .0095, .0045), (.030, q * .0042, .0072, .0068, .0042), (.056, q * .0030, .0072, .0030, .0030)], up=(0, 0, 1)).ball((0, 0, .0072), (.0115, .0115, .0048), join=.002).meld(solid.box((.1, .02, .03), at=(.052, -q * .010, .007)), cut=True, join=0).fewer(tris=350), "Steel", st, at=(0, 0, .0004 * q))
        put_(g, clay(.0009).limb([(-.004, q * .006, .0072, .0060, .0052), (-.030, q * .017, .0072, .0064, .0058), (-.070, q * .021, .0072, .0066, .0060), (-.105, q * .014, .0072, .0056, .0052)], up=(0, 0, 1)).fewer(tris=350), "Grip", [layer(color=c, rough=.45, metal=0)])
    return put_(g, solid.cyl(.0052, .0120, seg=20).bevel(.001), "Steel", at=(0, 0, .0072))
def saw(o):
    g = new(o); m = 46; T = [(-.10 + .40 * i / m, -.052 + (.0045 if i % 2 else 0)) for i in range(m + 1)]; blade = plate_(T + [(.30, -.012), (-.10, .048)], .0011); put_(g, blade, "Blade", steel(o, "brushed"), at=(0, 0, .010))
    h = solid.sheet([(-.215, -.055), (-.150, -.062), (-.085, -.050), (-.070, .0), (-.085, .052), (-.120, .066), (-.160, .060), (-.205, .070), (-.222, .050), (-.208, .020), (-.224, -.018)], holes=[[(-.185, -.030), (-.140, -.036), (-.122, -.010), (-.124, .026), (-.150, .034), (-.182, .024), (-.188, 0)]], t=.021, bev=.006, seg=3)
    put_(g, h, "Handle", like(o, "wood", o["color"], kind="mahogany")); [put_(g, solid.cyl(.0052, .0220, seg=18).bevel(.0008), "Brass", like(o, "brass"), at=(x, y, .0105)) for x, y in ((-.098, -.026), (-.096, .024))]; return g
def chisel(o):
    g = new(o); put_(g, turned(mm((0, 0), (11, 0), (13, 6), (13.5, 40), (10, 78), (8, 92), (9.5, 98), (0, 98)), 24), "Handle", ash(o), at=(-.115, 0, .0140), rot=(0, 90, 0)); put_(g, turned(mm((8.5, 0), (10, 0), (10, 9), (8.5, 9), (8.5, 0)), 24), "Brass", like(o, "brass"), at=(-.1165, 0, .0140), rot=(0, 90, 0))
    return put_(g, solid.loft([[(x, y, z) for y, z in ((-a, -b), (a, -b), (a, c_), (-a, c_))] for x, a, b, c_ in ((-.020, .0042, .0042, .0042), (0, .0050, .0038, .0038), (.018, .0100, .0026, .0022), (.108, .0100, .0026, .0018), (.120, .0100, .0026, -.0022))], cap=(True, True)), "Steel", steel(o), at=(0, 0, .0140))
def drill(o):
    c = own(o, pick(o, ["#1f7a8a", "#d8a01c", "#b8261c", "#2f7a3a"])); g = new(o); black = [layer(color="#1b1c1e", rough=.6, metal=0, height=n("fbm", .002) * .00006)]; pl = [layer(color=c, rough=.38, metal=0), layer(color="#3a3430", rough=.8, mask=(n("fbm", .02, rough=.7) + tex.cavity(.005) * .3).step(.6, .8) * (.8 if is_(o, "used", "old") else .15))]
    b = clay(.0013).meld(solid.cyl(.030, .130, seg=48, rot=(0, 90, 0)).bevel(.010, seg=3), at=(-.010, 0, .182), join=0).limb([(-.040, 0, .172, .024, .020), (-.050, 0, .110, .019, .017), (-.056, 0, .058, .021, .018)], join=.010, up=(0, 1, 0)).meld(solid.box((.098, .066, .018), bev=.006, seg=3), at=(-.040, 0, .054), join=.006)
    b = b.draw([(.003, -.0016, [(-.066, q * .024, .195 + i * .007), (-.050, q * .027, .195 + i * .007)]) for q in (1, -1) for i in range(-3, 2)], taper=.1)
    put_(g, b.fewer(tris=1800), "Body", pl); put_(g, solid.box((.114, .072, .042), bev=.006, seg=3), "Black", black, at=(-.036, 0, .0225)); put_(g, clay(.0010).limb([(-.022, 0, .150, .007), (-.026, 0, .130, .006)]).fewer(tris=120), "Black")
    put_(g, turned(mm((0, 0), (24, 0), (24, 14), (20, 16), (19, 36), (13, 46), (6, 48), (0, 48)), 28), "Black", at=(.055, 0, .182), rot=(0, 90, 0)); put_(g, solid.cyl(.0032, .055, seg=12, rot=(0, 90, 0)).twist(40, axis="x"), "Steel", steel(o), at=(.128, 0, .182))
    lab = printed(o, "plain", (.062, .020), words(o, pick(o, ["TORQ 18", "HALDOR", "BRUNA"])), ["#f4f2ec", c], c, .38)
    return put_(put_(g, solid.label((.062, .020), fn=lambda u, v: ((u - .5) * .062 - .008, -.0302 * cos((v - .5) * .68), .182 + .0302 * sin((v - .5) * .68)), n=(1, 4)), "Label", lab), solid.label((.062, .020), fn=lambda u, v: ((.5 - u) * .062 - .008, .0302 * cos((v - .5) * .68), .182 + .0302 * sin((v - .5) * .68)), n=(1, 4)), "Label")
def tape_measure(o):
    c = own(o, "#e2b21c"); g = new(o); put_(g, clay(.0009).meld(solid.sheet(rr(.066, .062, .016, 8), holes=[], t=.032, bev=.004, seg=3), rot=(90, 0, 0), at=(0, .016, .031), join=0).fewer(tris=700), "Case", [layer(color=c, rough=.4, metal=0)]); put_(g, solid.cyl(.022, .034, seg=36, rot=(90, 0, 0)).bevel(.002), "Black", [layer(color="#1b1c1e", rough=.6, metal=0)], at=(0, 0, .031))
    L = .13 if is_(o, "open") else .012; put_(g, solid.label((L, .018), lie=True, back=.0004), "Tape", printed(o, "rule", (L, .018), rough=.35), at=(.033 + L / 2, 0, .0040)); put_(g, solid.box((.0015, .019, .012)), "Steel", steel(o), at=(.033 + L, 0, .002))
    return put_(g, solid.label((.030, .012)), "Label", printed(o, "plain", (.030, .012), words(o, "5 m"), ["#f0c62a", "#1b1c1e"], "#1b1c1e"), at=(0, -.0173, .025))
def toolbox(o):
    c = own(o, pick(o, ["#a8221c", "#2a4a7a", "#2f5a3a"])); m = like(o, "paint", c, under="steel"); g = new(o); w, d, h = .42, .19, .15
    if is_(o, "open"): put_(g, solid.box((w, d, h), bev=.004, at=(0, 0, h / 2)).cut(solid.box((w - .005, d - .005, h), at=(0, 0, h / 2 + .003))), "Paint", m)
    else: put_(g, solid.box((w, d, h), bev=.004, at=(0, 0, h / 2)), "Paint", m)
    lid = solid.loft([[(x * w / 2, -d / 2 - .002, 0), (x * w / 2, -d / 2 - .002, .022), (x * w / 2, -d * .20, .056), (x * w / 2, d * .20, .056), (x * w / 2, d / 2 + .002, .022), (x * w / 2, d / 2 + .002, 0)] for x in (-1.005, 1.005)], cap=(True, True))
    if is_(o, "open"): lid = lid.cut(solid.loft([[(x * w / 2, -d / 2, -.01), (x * w / 2, -d / 2, .020), (x * w / 2, -d * .20, .054), (x * w / 2, d * .20, .054), (x * w / 2, d / 2, .020), (x * w / 2, d / 2, -.01)] for x in (-.995, .995)], cap=(True, True))); put_(g, lid.move(at=(0, -d / 2, 0)), "Paint", at=(0, d / 2, h), rot=(-104, 0, 0))
    else: put_(g, lid.bevel(.003), "Paint", at=(0, 0, h + .0005))
    if not is_(o, "open"):
        put_(g, bar([(-.075, 0, h + .056), (-.072, 0, h + .086), (.072, 0, h + .086), (.075, 0, h + .056)], .0055, 10, bend=.014), "Steel", steel(o)); put_(g, solid.cyl(.0095, .10, seg=18, rot=(0, 90, 0)).bevel(.002), "Grip", [layer(color="#1b1c1e", rough=.6, metal=0)], at=(0, 0, h + .086))
        for q in (1, -1): put_(g, solid.box((.030, .005, .044), bev=.0015), "Steel", steel(o), at=(q * .12, -d / 2 - .003, h - .004))
    else:
        tray = solid.box((w - .02, d * .46, .035), bev=.002).cut(solid.box((w * .42, d * .42, .035), at=(-w * .225, 0, .003)), solid.box((w * .42, d * .42, .035), at=(w * .225, 0, .003))); put_(g, tray, "Paint", at=(0, d * .24, h - .02))
        for i, f in enumerate((hammer, spanner, screwdriver, pliers)):
            k = f({"state": o["state"] if o["state"] != "open" else "used", "seed": o["seed"] + i, "color": None, "label": None, "rng": o["rng"]})
            for s_, m_, a_, r_ in k["parts"]: put_(g, s_.move(rot=r_).move(at=a_), "%s%d" % (m_, i), k["paint"][m_], at=[(-.02, -.040, .03), (.10, .046, h - .028), (-.10, .046, h - .028), (.12, -.045, .02)][i], rot=[(0, -8, 4), (0, 0, 6), (0, 0, -4), (0, 6, 12)][i])
    return g
def paint_tin(o):
    i = o["seed"] % 5; c = own(o, ["#2f6a8a", "#a83a2a", "#3f7a4a", "#d8b03a", "#d9d3c2"][i]); names = words(o, pick(o, ["HARBOUR", "Kolorit", "TRUECOAT"]), "gloss for wood and metal", ["SKY BLUE", "BRICK", "FERN", "CORN", "CHALK"][i]); wet = [layer(color=c, rough=.06, metal=0)]
    if not is_(o, "open"): g = canned(o, .082, .180, "paint", names, [c])
    else:
        bare = dict(o); bare["state"] = "empty"; g = canned(bare, .082, .180, "paint", names, [c]); put_(g, solid.cyl(.0805, .001, seg=40, at=(0, 0, .150)), "Wet", wet); r = o["rng"]
        for i in range(5): a = -pi / 2 + (i - 2) * .30 + r.uniform(-.08, .08); L = .03 + .07 * r.random(); put_(g, clay(.0013).limb([(.0825 * cos(a), .0825 * sin(a), .182, .006, .003), (.0838 * cos(a), .0838 * sin(a), .182 - L * .6, .0045, .0022), (.0842 * cos(a), .0842 * sin(a), .182 - L, .0060, .0030)], up=(cos(a), sin(a), 0)).fewer(tris=140), "Wet")
        put_(g, solid.lathe([(.0815, .1795), (.0835, .1800), (.0835, .1825), (.0815, .1822), (.0815, .1795)], seg=36), "Wet")
    for q in (1, -1): put_(g, solid.cyl(.0085, .004, seg=16, rot=(0, 90, 0)).bevel(.001), "Tin", at=(q * .0838, 0, .148))
    return put_(g, bar([(-.086, 0, .148), (-.088, -.040, .108), (-.050, -.088, .070), (0, -.100, .058), (.050, -.088, .070), (.088, -.040, .108), (.086, 0, .148)], .0016, 8, bend=.03), "Tin")
def brush(o):
    c = own(o, pick(o, ["#a8221c", "#c8923c", "#2a4a7a"])); g = new(o)
    put_(g, solid.loft([[(x, y * a, z * b) for y, z in rr(.050, .014, .006, 5)] for x, a, b in ((-.150, .30, .8), (-.142, .44, 1.0), (-.10, .34, .95), (-.050, .42, .95), (-.018, .92, 1.0), (.006, .98, 1.0))], cap=(True, True)).cut(solid.cyl(.0045, .05, at=(-.134, 0, 0))), "Handle", like(o, "paint", c, under="wood"), at=(0, 0, .0095))
    put_(g, solid.box((.034, .053, .0165), bev=.002), "Ferrule", like(o, "tin"), at=(.018, 0, .0095)); wet = is_(o, "used")
    return put_(g, clay(.0008).meld(solid.loft([[(x, y * a, z * b) for y, z in rr(.049, .014, .004, 5)] for x, a, b in ((.032, 1, 1), (.060, 1.04, .95), (.084, 1.0, .45), (.088, .94, .20))], cap=(True, True)), join=0).strokes((.0009, .0016), (-.0007, .0006), (.02, .05), n=900, along=(1, 0, 0), spread=4, seed=o["seed"]).fewer(tris=700), "Bristle", [layer(color=tex.ramp(n("fibres", .004, rough=.8), ["#2a1f16", "#5a4630", "#8a7050"]), rough=.7, metal=0)] + ([layer(color=pick(o, ["#2f6a8a", "#a83a2a", "#3f7a4a"]), rough=.15, mask=(n("fbm", .02, rough=.6) + .22).step(.4, .5))] if wet else []), at=(0, 0, .0095))
def jerrycan(o):
    c = own(o, pick(o, ["#4a5a34", "#a8221c", "#2a3a4a"])); w, d, h = .34, .155, .44; s = .30
    b = clay(.0030).meld(solid.sheet(rr(w, h - .03, .045, 8), holes=[], t=d, bev=.016, seg=3), rot=(90, 0, 0), at=(0, d / 2, h / 2 - .015), join=0)
    for q in (1, -1):
        for a, e in (((-.10, .07), (.10, .31)), ((.10, .07), (-.10, .31))): b = b.draw([(.022, -.010, [(a[0], q * d / 2, a[1]), ((a[0] + e[0]) / 2, q * d / 2, (a[1] + e[1]) / 2), (e[0], q * d / 2, e[1])])], taper=.15)
    g = put_(new(o), b.fewer(tris=1500), "Paint", like(o, "paint", c, under="steel"))
    for y in (-.048, 0, .048): put_(g, bar([(-.085, y, h - .034), (-.075, y, h + .010), (.055, y, h + .010), (.070, y, h - .034)], .0085, 10, bend=.018), "Paint")
    put_(g, solid.cyl(.024, .05, seg=24), "Paint", at=(.122, 0, h - .022), rot=(0, 24, 0)); put_(g, solid.cyl(.030, .014, seg=28).bevel(.003), "Steel", steel(o), at=(.133, 0, h + .004), rot=(0, 24, 0))
    return put_(g, solid.label((.11, .06)), "Mark", like(o, "paint", c, under="steel") + printed(o, "stencil", (.11, .06), words(o, "FUEL", "20 L"), ["#e6e0d0"], bare=True), at=(0, -d / 2 - .0004, .335)) if o["label"] != None else g
def oil_can(o): return canned(o, .051, .165, "oil", words(o, pick(o, ["ATLAS", "Vulkan", "NORDOIL"]), "MOTOR OIL", "gear"), [own(o, pick(o, ["#b8261c", "#1f4a7a", "#2f5a3a"])), pick(o, ["#f0c22a", "#f2ecd8"])])
def screws(o):
    names = words(o, pick(o, ["WOOD SCREWS", "NAILS", "HEX BOLTS"]), pick(o, ["4 x 40", "60 mm", "M8"]), "gear"); g = boxed(o, .11, .07, .038, "parts", names, [own(o, pick(o, ["#1f4a78", "#2f5a3a", "#a8221c"])), "#e0912a"])
    if is_(o, "open"):
        r = o["rng"]; one = solid.lathe(mm((0, 0), (3.6, 0), (3.4, 1.2), (1.5, 3), (1.4, 26), (0, 32)), seg=10)
        for i in range(22): put_(g, one, "Screw", steel(o) if o["seed"] % 2 else like(o, "brass"), at=(r.uniform(-.036, .036), r.uniform(-.020, .020), .030 + .008 * r.random()), rot=(90 + r.uniform(-10, 10), 0, r.uniform(0, 360)))
        for i in range(4): put_(g, one, "Screw", at=(.075 + .02 * i, -.05 + .02 * i, .0036), rot=(90, 0, 70 * i))
    return g
def bolts(o):
    g = new(o); m = steel(o, "polished") if o["seed"] % 2 else like(o, "iron"); hx = [(.0095 * cos(i * pi / 3), .0095 * sin(i * pi / 3)) for i in range(6)]
    bolt = plate_(hx, .0062, bev=.0008).join(solid.cyl(.0050, .034, seg=16, at=(0, 0, .022))); nut = solid.sheet(hx, holes=[[(.0051 * cos(i * pi / 8), .0051 * sin(i * pi / 8)) for i in range(16)]], t=.0075, bev=.0008)
    for i in range(3): put_(g, bolt, "Steel", m, at=([-.022, .012, .018][i], [-.012, .018, -.020][i], .0086), rot=(90, 0, [20, 105, 230][i]))
    for i in range(3): put_(g, nut, "Steel", at=([-.028, .040, .002][i], [.022, .004, -.034][i], .0), rot=(0, 0, 25 * i))
    return g
def tape(o):
    c = own(o, pick(o, ["#8f9499", "#1b1c1e", "#c8a878"])); g = put_(new(o), solid.lathe(mm((38.5, 0), (55, .3), (55.4, 1), (55.4, 47), (55, 47.7), (38.5, 48), (38.5, 0)), seg=48), "Tape", [layer(color=c, rough=.32, metal=0, height=n("weave", .0016) * .00006), layer(color="#cfd2d4", rough=.6, metal=0, mask=tex.edge(.003).step(.35, .7) * .35), layer(color="#4a4038", rough=.85, metal=0, mask=n("fbm", .03, rough=.7, seed=o["seed"]).step(.62, .8) * (.04 if is_(o, "new") else .4))]); return put_(g, solid.lathe(mm((36.5, .5), (38.6, .5), (38.6, 47.5), (36.5, 47.5), (36.5, .5)), seg=40), "Card", [layer(color="#a8865a", rough=.9, metal=0)])
def rope_(o):
    g = new(o); r, t = .135, .0085
    for k in range(4):
        for j in range(3 if k < 3 else 2): R = r - j * t * 2.05 - .004 * (k % 2); put_(g, solid.tube([(R * cos(2 * pi * i / 40 + k), R * sin(2 * pi * i / 40 + k), t + k * t * 1.72 + .0015 * sin(i * .9 + j)) for i in range(40)], t, seg=8, closed=True), "Rope", [layer(color=tex.ramp(n("fbm", .02, rough=.6) * .5 + n("fibres", .006) * .4, ["#6a5232", own(o, "#a98a58"), "#cdb486"]), rough=.95, metal=0, height=n("strokes", .010, stretch=.4, seed=2) * .0012)])
    put_(g, bar([(r * .95, .02, t), (r + .05, -.03, t), (r + .035, -.09, t), (r - .02, -.115, t), (r - .064, -.118, t)], t, 8, bend=.05), "Rope"); return put_(g, solid.tube([((r - .022) + .030 * cos(a * pi / 8), 0, .030 + .034 * sin(a * pi / 8)) for a in range(16)], .0055, seg=7, closed=True), "Rope")
def torch(o):
    c = own(o, pick(o, ["#1b1c1e", "#a8221c", "#d8a01c"])); g = new(o); rt = (0, 90, 0); z = .0215
    put_(g, turned(mm((0, 0), (14, 0), (16, 3), (16, 24), (14.5, 26), (14.5, 98), (16, 101), (20.5, 124), (21.5, 128), (21.5, 142), (19.5, 142), (19.5, 137), (0, 137)), 36), "Body", like(o, "paint", c, under="steel"), at=(-.07, 0, z), rot=rt); [put_(g, solid.lathe([(.0144, x), (.0152, x), (.0152, x + .0022), (.0144, x + .0022), (.0144, x)], seg=30), "Body", at=(-.07, 0, z), rot=rt) for x in [.034 + .0055 * i for i in range(9)]]
    put_(g, turned(mm((0, 126), (5, 126), (18.8, 139), (0, 139)), 32), "Mirror", like(o, "chrome"), at=(-.07, 0, z), rot=rt); put_(g, solid.cyl(.0055, .003, seg=16, at=(0, 0, .1385)), "Bulb", [layer(color="#f6f0d8", rough=.2, metal=0, glow="#ffe8b0" if is_(o, "new") else None)] if is_(o, "new") else [layer(color="#e8e4d4", rough=.2, metal=0)], at=(-.07, 0, z), rot=rt); return put_(g, solid.box((.016, .008, .004), bev=.0015), "Switch", [layer(color="#c8ccce", rough=.4, metal=0)], at=(.018, 0, z + .0150))
def battery(o):
    g = new(o); w = 2 * pi * .0072 * .998
    for i in range(1 if o["seed"] % 2 else 2):
        at = (0, i * .0155, .0074); rt = (0, 90, 0); put_(g, turned(mm((0, -24.6), (6, -24.6), (7.05, -24), (7.05, 24), (6, 24.4), (2.8, 24.4), (2.7, 26), (0, 26)), 28), "Steel", steel(o), at=at, rot=rt); put_(g, solid.label((w, .0466), r=.0072), "Label", printed(o, "battery", (w, .0466), words(o, pick(o, ["VOLTON", "Akkur", "DYNA"])), [own(o, pick(o, ["#b8682a", "#2a5aa8", "#a8221c"]))], rough=.25, metal=.3), at=(-.0233, at[1], at[2]), rot=(0, 90, 0))
    return g
def bulb(o):
    g = new(o); put_(g, turned(mm((0, 0), (14, 2), (25, 12), (30, 28), (28, 44), (18, 62), (13.5, 74), (13, 80), (0, 80)), 32), "Bulb", [layer(color="#f4efe2", rough=.18, metal=0, glow="#fff0cc" if is_(o, "on") else None)] if is_(o, "on") else [layer(color="#f1ede2", rough=.18, metal=0)], at=(-.05, 0, .030), rot=(0, 90, 0))
    return put_(put_(g, turned([(0, .078), (.0135, .078)] + [(.0135 - .0012 * (i % 2), .080 + i * .0020) for i in range(10)] + [(.008, .102), (0, .102)], 24), "Brass", like(o, "brass"), at=(-.05, 0, .030), rot=(0, 90, 0)), solid.cyl(.004, .004, seg=12, at=(0, 0, .103)), "Black", [layer(color="#1b1c1e", rough=.5, metal=0)], at=(-.05, 0, .030), rot=(0, 90, 0))
def spray(o):
    c = own(o, pick(o, ["#c8281c", "#2a5aa8", "#2f8a4a", "#e8b81c", "#1b1c1e"])); g = new(o); al = like(o, "aluminium"); put_(g, turned(mm((0, 1.5), (30, 1.5), (31, 0), (33, 1), (32.6, 3), (32.5, 150), (33.2, 152), (31, 155), (24, 164), (15, 169), (14, 170), (14, 174), (5, 175), (4, 180), (0, 180)), 36), "Tin", al)
    w = 2 * pi * .0327 * .998; put_(g, wrapped((w, .144), .0327, (0, 0, .0045)), "Label", printed(o, "oil", (w, .144), words(o, pick(o, ["Kolorit", "FLASH", "NEON"]), "SPRAY PAINT", "paint"), [c], rough=.25)); put_(g, solid.cyl(.0065, .013, seg=20, at=(0, 0, .185)).bevel(.0012), "Nozzle", [layer(color=c if is_(o, "used") else "#f0eee6", rough=.4, metal=0)])
    return put_(g, turned([(.0265, .164), (.0275, .164), (.0275, .205), (.0245, .208), (0, .208), (0, .207), (.024, .207), (.0265, .204), (.0265, .164)], 32), "Cap", [layer(color=c, rough=.35, metal=0)]) if is_(o, "new") else g
def gear_(o):
    k = 14; R = .046; pts = []
    for i in range(k):
        for da, r in ((-.42, .86), (-.26, 1.0), (.0, 1.0), (.16, .86)): a = 2 * pi * (i + da) / k; pts.append((R * r * cos(a), R * r * sin(a)))
    hole = [(.0085 * cos(i * pi / 12), .0085 * sin(i * pi / 12)) for i in range(24)]; cut_ = [[(.026 * cos(j * pi / 3 * 1) + .0070 * cos(i * pi / 8), .026 * sin(j * pi / 3) + .0070 * sin(i * pi / 8)) for i in range(16)] for j in range(6)]
    g = put_(new(o), solid.sheet(pts, holes=[hole] + cut_, t=.013, bev=.0009), "Metal", steel(o, "black") if o["seed"] % 2 else like(o, "brass", o["color"])); return put_(g, solid.lathe(mm((8.5, 12), (15, 12), (15, 18), (14, 19), (8.5, 19), (8.5, 12)), seg=28), "Metal")
def extinguisher(o):
    c = own(o, "#b81c16"); g = new(o); put_(g, turned(mm((0, 4), (70, 4), (72, 0), (78, 0), (80, 4), (80, 340), (74, 372), (56, 396), (30, 408), (22, 410), (22, 428), (0, 428)), 40), "Paint", like(o, "paint", c, under="steel")); w = .30
    put_(g, wrapped((w, .15), .0803, (0, 0, .13)), "Label", printed(o, "oil", (w, .15), words(o, "FIRE", "EXTINGUISHER", "flame"), ["#f2efe6", c], "#f2efe6")); put_(g, turned(mm((0, 426), (17, 426), (17, 446), (12, 450), (0, 450)), 24), "Brass", like(o, "brass")); black = [layer(color="#1b1c1e", rough=.55, metal=0)]
    put_(g, solid.box((.115, .022, .009), bev=.003), "Black", black, at=(-.040, 0, .452), rot=(0, 4, 0)); put_(g, solid.box((.125, .022, .009), bev=.003), "Black", at=(-.046, 0, .486), rot=(0, 22, 0)); put_(g, bar([(.015, 0, .440), (.060, 0, .446), (.104, 0, .410), (.110, 0, .300), (.100, 0, .180)], .0095, 12, bend=.05), "Black"); put_(g, turned(mm((0, 0), (9, 0), (19, 90), (17, 90), (8, 4), (0, 4)), 24), "Black", at=(.100, 0, .185), rot=(180, 6, 0))
    return put_(g, solid.cyl(.013, .006, seg=24, rot=(90, 0, 0)), "Steel", steel(o), at=(0, -.018, .437))
W3 = ["new", "used", "old"]
for name, fn, states in [("hammer", hammer, W3), ("mallet", mallet, W3), ("axe", axe, W3), ("screwdriver", screwdriver, W3), ("spanner", spanner, W3), ("pliers", pliers, W3), ("saw", saw, W3), ("chisel", chisel, W3), ("drill", drill, W3), ("tape measure", tape_measure, ["new", "open", "used", "old"]), ("toolbox", toolbox, ["new", "open", "used", "old"]), ("paint", paint_tin, ["new", "open", "used", "old"]), ("paintbrush", brush, W3), ("jerrycan", jerrycan, W3), ("motor oil", oil_can, ["new", "old"]), ("screws", screws, ["new", "open", "old"]), ("bolts", bolts, W3), ("tape", tape, ["new"]),
        ("rope", rope_, W3), ("torch", torch, W3), ("battery", battery, ["new", "old"]), ("light bulb", bulb, ["new", "on", "old"]), ("spray can", spray, W3), ("gear", gear_, W3), ("extinguisher", extinguisher, W3)]: kind(name, fn, "workshop", states)
