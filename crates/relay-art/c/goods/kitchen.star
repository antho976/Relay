# ---- what one cooks in and eats from
def ware(o, color="#e9e6dc", name="porcelain"): return like(o, name, own(o, color))
def dirt_(o, color="#6a3a1a"): return [layer(color=color, rough=.35, mask=(n("fbm", .035, rough=.65, warp=.4, seed=o["seed"]) + tex.mark("in") * .2).step(.60, .72) * .8)] if is_(o, "used") else []
def plate(o, r=.130):
    k = r / .130; g = put_(new(o), turned([(x * k, z) for x, z in mm((0, 3), (62, 3), (64, 0), (72, 0), (76, 4), (100, 9), (128, 17), (130, 19), (128, 20.5), (98, 13), (76, 8.5), (0, 7.5))], 48), "Ware", ware(o) + dirt_(o))
    if o["color"] == None: put_(g, ring(.114 * k, .0009, .0163, 48, 6), "Rim", [layer(color=pick(o, ["#2f5a8a", "#8a2a26", "#4a6a3a", "#b08a3a"]), rough=.25, metal=0)])
    if is_(o, "broken"):
        one = clay(.0016).meld(g["parts"][0][0], join=0); g = new(o)
        for i in range(4): a = [0, 100, 190, 285][i]; w = [100, 90, 95, 75][i]; f = [(0, 0)] + [((.2 + .006 * (t % 2)) * cos(radians(a + w * t / 6.)), (.2 + .006 * (t % 2)) * sin(radians(a + w * t / 6.))) for t in range(7)]; m = radians(a + w / 2.); put_(g, one.keep(plate_(f, .1, at=(0, 0, -.02))).fewer(tris=350), "Ware", ware(o), at=(.016 * cos(m) * (1 + i % 2), .016 * sin(m) * (1 + i % 2), 0), rot=(0, 0, 7 * (i - 1.5)))
    return g
def bowl(o, wood=False, r=.075):
    p = mm((0, 4), (26, 4), (28, 0), (33, 0), (35, 5), (56, 20), (70, 42), (75, 62), (74, 64), (71.5, 62), (66, 42), (52, 23), (30, 9), (0, 8))
    return put_(new(o), turned([(x * r / .075, z * r / .075) for x, z in p], 48), "Ware", (like(o, "wood", o["color"], kind="oak") if wood else ware(o, "#d8d2c0")) + dirt_(o))
def stew(o):
    g = bowl(o, True, .085); r = o["rng"]; h = .058 if not is_(o, "eaten") else .026; w = .078 if h > .04 else .056
    c = clay(.0012).meld(solid.cyl(w, .006, seg=48, at=(0, 0, h)), join=0)
    for i in range(13):
        a = i * 2.399; q = (w - .014) * sqrt((i + .5) / 13.); c = c.ball((q * cos(a), q * sin(a), h + .002), (.0095 + .004 * r.random(), .008, .006), rot=(0, 0, 50 * i), join=.0010, mark=["meat", "carrot", "potato"][i % 3])
    put_(g, c.fewer(tris=900), "Stew", [layer(color=tex.ramp(n("fbm", .018, rough=.6, seed=o["seed"]), [own(o, "#4a200c"), own(o, "#743512"), "#a05a20"]), rough=.10, metal=0), layer(color=tex.ramp(n("fbm", .006), ["#3a1a10", "#6a3a26"]), rough=.4, mask=tex.mark("meat").step(.35, .6)), layer(color="#cf6a1a", rough=.25, mask=tex.mark("carrot").step(.35, .6)), layer(color="#d8b870", rough=.4, mask=tex.mark("potato").step(.35, .6)), layer(color="#4a7a2a", rough=.4, height=.0004, mask=n("grit", .005, share=.10, seed=2).step(.6, .66))] + rot_(o))
    return spoon_(o, g, at=(.045, -.012, .060), rot=(0, -38, 20)) if is_(o, "eaten", "new") else g
def spoon_(o, g, at=(0, 0, 0), rot=(0, 0, 0), wood=True):
    put_(g, clay(.0008).ball((-.075, 0, .006), (.024, .0165, .0065)).limb([(-.052, 0, .007, .0045), (.02, 0, .009, .0042), (.095, 0, .008, .0055)], join=.008).ball((-.075, 0, .0125), (.0215, .0142, .0088), cut=True, join=.0012).fewer(tris=500), "Spoon", like(o, "wood", "#a8743c", kind="oak") if wood else like(o, "silver"), at=at, rot=rot)
    return g
def cup(o, kind_="mug"):
    g = new(o); full = o["state"] in ("full", "new"); col = own(o, pick(o, ["#d9d4c6", "#6a8a9a", "#a84a34", "#3f5a48"]))
    if kind_ == "mug": put_(g, turned(mm((0, 3), (34, 3), (36, 0), (39, 1), (41, 6), (41, 88), (40, 90), (38, 88), (37.5, 8), (0, 7)), 40), "Ware", ware(o, col) + dirt_(o)); hx, hr, hz, w = .040, .0052, .046, .0375
    else: put_(g, turned(mm((0, 3), (20, 3), (22, 0), (25, 1), (38, 22), (44, 52), (45, 58), (43.5, 58), (36, 23), (22, 7), (0, 6)), 40), "Ware", ware(o, col) + dirt_(o)); hx, hr, hz, w = .038, .0032, .036, .040
    put_(g, bar([(hx - .002, 0, hz + .026), (hx + .014, 0, hz + .028), (hx + .026, 0, hz + .012), (hx + .024, 0, hz - .010), (hx + .008, 0, hz - .024), (hx - .004, 0, hz - .024)], hr, 10, bend=.009), "Ware")
    if full: put_(g, solid.cyl(w, .001, seg=40, at=(0, 0, .078 if kind_ == "mug" else .046)), "Drink", [layer(color=tex.ramp(n("fbm", .02), ["#2a1408", "#3f210e"]) if kind_ == "mug" else "#8a4a12", rough=.03, metal=0), layer(color="#8a5a30", rough=.2, mask=tex.edge(.004).step(.3, .7) * .7)])
    if kind_ != "mug": put_(g, turned(mm((0, 2), (40, 2), (42, 0), (48, 0), (72, 10), (73, 11.5), (46, 5), (0, 5)), 40, at=(0, 0, -.001)), "Ware", at=(0, 0, 0)); g["parts"] = [(s, m, (a[0], a[1], a[2] + (.004 if i < len(g["parts"]) - 1 else 0)), r) for i, (s, m, a, r) in enumerate(g["parts"])]
    if is_(o, "broken"):
        one = clay(.0012).meld(g["parts"][0][0], join=0).meld(g["parts"][1][0], join=.0005); g = new(o)
        put_(g, one.meld(plate_([(.1 * cos(i * pi / 7) * (1 if i % 2 else .55), .1 * sin(i * pi / 7) * (1 if i % 2 else .55)) for i in range(14)], .2, at=(0, .0, .055), rot=(18, 25, 0)), cut=True, join=0).fewer(tris=700), "Ware", ware(o, col))
        for i in range(4):
            f = [[(-.019, .002), (.010, 0), (.021, .017), (.002, .034), (-.012, .026)], [(-.012, .002), (.015, .006), (.004, .027)], [(-.016, .008), (.003, 0), (.017, .012), (.008, .031), (-.013, .024)], [(-.008, .004), (.009, .002), (.006, .016), (-.004, .018)]][i]; a = [25, 140, -70, 200][i]
            put_(g, clay(.0008).meld(solid.lathe(mm((38, 0), (41, 0), (41, 38), (38, 38), (38, 0)), seg=40), join=0).keep(plate_(f, .03, at=(-.040, 0, 0), rot=(90, 0, 90))).fewer(tris=160), "Ware", at=([.075, .030, .100, .062][i], [-.050, -.070, .020, .056][i], -.0366 + .0014 * (i % 2)), rot=(0, 90, a))
    return g
def goblet(o, how="wine glass"):
    g = new(o); drink = own(o, "#4a0a18"); full = is_(o, "new", "full")
    if how == "goblet":
        put_(g, turned(mm((0, 0), (30, 0), (32, 2), (30, 4), (12, 9), (6, 18), (5, 34), (9, 40), (5, 46), (6, 58), (20, 66), (32, 82), (35, 108), (34.5, 122), (33, 122), (32.5, 106), (28, 84), (16, 70), (0, 68)), 40), "Metal", like(o, "gold" if o["seed"] % 2 else "silver", o["color"]))
        for i in range(6): a = i * pi / 3; put_(g, clay(.0006).ball((.0338 * cos(a), .0338 * sin(a), .096), (.0042, .0042, .0052)).fewer(tris=80), "Gem", [layer(color=pick(o, ["#8a0f1a", "#1a4a8a", "#1f7a3a"]), rough=.05, metal=0)])
        return put_(g, solid.cyl(.0325, .001, seg=36, at=(0, 0, .108)), "Drink", [layer(color=drink, rough=.03, metal=0)]) if full else g
    if how == "wine glass": p, w = mm((0, 0), (33, 0), (34, 1), (20, 3), (5, 7), (3.4, 14), (3.2, 78), (6, 86), (22, 96), (36, 116), (39, 140), (35, 172), (32, 184), (31.3, 184), (34, 171), (37.9, 140), (35, 117), (21.5, 97.5), (0, 91)), mm((0, 91.5), (21, 98), (34.4, 117), (37.4, 136), (0, 136))
    elif how == "beer glass": p, w = mm((0, 0), (31, 0), (33, 3), (36, 90), (42, 138), (42, 150), (40.5, 150), (40.3, 138), (34, 90), (30.5, 12), (0, 10)), mm((0, 10.5), (30, 12.5), (33.6, 90), (38.4, 126), (0, 126))
    else: p, w = mm((0, 0), (32, 0), (34, 3), (39, 92), (38, 93), (37, 92), (32, 9), (0, 8)), mm((0, 8.5), (31.6, 9.5), (35.3, 62), (0, 62))
    glass(g, "Glass", "#f2f8f6", 0.4); put_(g, turned(p, 40), "Glass")
    if full:
        if how == "tumbler" and o["color"] == None: g["stuff"]["Water"] = {"glass": 1, "ior": 1.33, "depth": .4, "color": "#dcecf0", "rough": .02}; put_(g, turned(w, 36), "Water")
        else: put_(g, turned(w, 36), "Drink", [layer(color=own(o, "#c87a14") if how == "beer glass" else drink, rough=.03, metal=0)])
        if how == "beer glass": put_(g, clay(.0010).ball((0, 0, .134), (.0395, .0395, .009)).ball((.01, .006, .143), (.028, .026, .010), join=.006).ball((0, 0, .1315), (.0385, .0385, .0065)).fewer(tris=350), "Foam", [layer(color="#f6ecd6", rough=.6, metal=0, height=n("cells", .0022).step(0, .7) * .0004)])
    return g
def tankard(o):
    g = new(o); r_ = .046; wood = like(o, "wood", o["color"], kind="oak", boards=0)
    for i in range(12): a = 2 * pi * i / 12; put_(g, solid.box((.0245, .009, .128), bev=.0022, at=(0, 0, .068)), "Wood", wood, at=((r_ + .001) * sin(a), -(r_ + .001) * cos(a), 0), rot=(0, 0, degrees(a)))
    put_(g, solid.cyl(.044, .010, seg=24, at=(0, 0, .010)), "Wood")
    for z in (.022, .112): put_(g, solid.lathe([(.0495, z - .007), (.0528, z - .007), (.0528, z + .007), (.0495, z + .007), (.0495, z - .007)], seg=36), "Iron", like(o, "iron"))
    put_(g, bar([(.047, 0, .112), (.078, 0, .114), (.088, 0, .098), (.086, 0, .048), (.074, 0, .030), (.047, 0, .026)], .0068, 10, bend=.014), "Iron")
    if is_(o, "new", "full"): put_(g, clay(.0012).ball((0, 0, .128), (.043, .043, .010)).ball((.012, -.008, .137), (.026, .028, .010), join=.008).ball((-.014, .012, .136), (.022, .022, .009), join=.008).ball((.040, -.024, .126), (.010, .012, .016), join=.006).fewer(tris=500), "Foam", [layer(color="#f4e8cf", rough=.6, metal=0, height=n("cells", .0026).step(0, .7) * .0005)])
    return g
def teapot(o):
    c = clay(.0011).meld(solid.lathe(mm((0, 0), (42, 0), (44, 3), (64, 24), (72, 54), (62, 86), (40, 100), (34, 102), (0, 102)), seg=64), join=0).limb([(.060, 0, .040, .016), (.092, 0, .058, .011), (.112, 0, .092, .0078)], join=.014).ball((.117, 0, .100), (.012, .008, .006), rot=(0, -40, 0), cut=True, join=.001).limb([(-.058, 0, .082, .0065), (-.092, 0, .092, .006), (-.112, 0, .066, .006), (-.092, 0, .032, .006), (-.064, 0, .032, .0065)], join=.006)
    g = put_(new(o), c.fewer(tris=2200), "Ware", ware(o, pick(o, ["#d8d4c8", "#33566a", "#7a3a2c"])) + dirt_(o))
    return put_(g, turned(mm((0, 99), (37, 99), (39, 101), (37, 104), (22, 111), (6, 113), (5, 116), (9, 121), (8, 127), (0, 129)), 36), "Ware")
def kettle(o):
    m = like(o, "copper" if o["seed"] % 2 else "steel", o["color"], **({} if o["seed"] % 2 else {"kind": "brushed"})); g = put_(new(o), turned(mm((0, 0), (82, 0), (88, 4), (90, 14), (82, 70), (62, 104), (42, 114), (40, 117), (0, 117)), 48), "Metal", m)
    put_(g, turned(mm((0, 116), (42, 116), (43, 119), (30, 126), (0, 129)), 36), "Metal"); put_(g, turned(mm((0, 128), (5, 128), (5, 134), (12, 140), (12, 147), (0, 152)), 20), "Grip", like(o, "plastic", "#1c1a18"))
    put_(g, clay(.0012).limb([(.070, 0, .050, .018), (.106, 0, .080, .013), (.128, 0, .118, .0095)]).ball((.134, 0, .128), (.014, .010, .007), rot=(0, -35, 0), cut=True, join=.001).fewer(tris=500), "Metal")
    put_(g, bar([(-.052, 0, .108), (-.066, 0, .160), (-.040, 0, .200), (.030, 0, .200), (.058, 0, .160), (.050, 0, .110)], .0045, 10, bend=.03), "Metal"); return put_(g, bar([(-.036, 0, .200), (.028, 0, .200)], .0105, 14), "Grip")
def pot(o, deep=True, lid=True):
    m = like(o, "steel" if o["seed"] % 2 else "copper", o["color"], **({"kind": "brushed"} if o["seed"] % 2 else {})); g = new(o)
    if deep:
        put_(g, turned(mm((0, 0), (108, 0), (113, 4), (114, 128), (117, 130), (117, 132), (112, 132), (111, 8), (0, 5)), 48), "Metal", m + dirt_(o))
        for q in (1, -1): put_(g, bar([(q * .112, -.028, .104), (q * .140, -.028, .106), (q * .140, .028, .106), (q * .112, .028, .104)], .0052, 10, bend=.012), "Handle", like(o, "iron")); [put_(g, solid.ball(.0055, seg=10, at=(q * .114, y, .104)), "Metal") for y in (-.028, .028)]
        if lid and not is_(o, "open"): put_(g, turned(mm((0, 134), (116, 134), (118, 131), (120, 133), (118, 137), (70, 147), (0, 151)), 48), "Metal"); put_(g, turned(mm((0, 148), (7, 148), (6, 158), (15, 164), (15, 169), (0, 173)), 20), "Handle")
        elif is_(o, "open"): put_(g, clay(.002).meld(solid.cyl(.109, .006, seg=40, at=(0, 0, .098)), join=0).strokes((.012, .022), (-.002, .003), (.01, .02), n=60, seed=3).fewer(tris=500), "Stew", [layer(color=tex.ramp(n("fbm", .02, rough=.6), ["#6a3410", "#a8601c", "#c88a3a"]), rough=.12, metal=0)])
    else:
        put_(g, turned(mm((0, 0), (104, 0), (110, 4), (128, 44), (130, 45), (129, 47), (125, 45), (107, 7), (0, 5)), 48), "Metal", like(o, "iron") + dirt_(o)); put_(g, solid.box((.19, .020, .008), bev=.003, seg=3, at=(.215, 0, .046)).cut(solid.cyl(.0045, .03, at=(.300, 0, .046))), "Handle", like(o, "iron")); put_(g, bar([(.120, 0, .036), (.150, 0, .046)], .009, 10), "Handle")
        if is_(o, "full"): fried = egg({"state": "broken", "seed": o["seed"], "color": None, "label": None, "rng": o["rng"]}); [put_(g, s, m_, fried["paint"].get(m_), at=(x - .05, y, .005)) for x, y in ((-.035, .02), (.035, -.03)) for s, m_, a, r in fried["parts"] if m_ != "Shell"]
    return g
def jug(o, big=False):
    k = 1.0; g = put_(new(o), clay(.0014).meld(solid.lathe(mm((0, 0), (46, 0), (48, 4), (66, 44), (68, 84), (52, 136), (38, 164), (40, 190), (46, 204), (44, 206), (36, 192), (33, 164), (46, 134), (0, 120)), seg=64), join=0).ball((.050, 0, .206), (.018, .013, .010), join=.010).ball((.050, 0, .212), (.022, .008, .010), cut=True, join=.004).limb([(-.040, 0, .180, .0085), (-.082, 0, .186, .0080), (-.100, 0, .140, .0080), (-.064, 0, .078, .0095)], join=.008).fewer(tris=2400), "Ware", (ware(o, "#8a5a34", "clay") if o["seed"] % 2 else ware(o, "#c9c2ae", "ceramic")) + ([layer(color="#3a5a6a", rough=.2, mask=(n("fbm", .05, seed=o["seed"]) + tex.mark("top")).step(.7, .75))] if o["seed"] % 3 == 0 else []))
    return g
def cutlery(o, what):
    g = new(o); m = like(o, "silver" if o["seed"] % 2 else "steel", o["color"], **({} if o["seed"] % 2 else {"kind": "polished"}))
    if what == "spoon": return spoon_(o, g, wood=False)
    if what == "wooden spoon": return spoon_(o, g)
    if what == "fork":
        c = clay(.0008).limb([(-.040, 0, .009, .0115, .0022), (-.052, 0, .008, .0125, .0020), (-.056, 0, .0072, .0115, .0018)], up=(0, 0, 1)).limb([(-.036, 0, .0085, .0055, .0024), (.02, 0, .0065, .0035, .0022), (.085, 0, .0045, .0078, .0020)], join=.006, up=(0, 0, 1))
        for i in range(4): y = (i - 1.5) * .0066; c = c.limb([(-.052, y, .0078, .0019), (-.080, y, .0045, .0016), (-.098, y * .95, .0060, .0009)], join=.0010)
        return put_(g, c.fewer(tris=700), "Metal", m)
    big = what == "kitchen knife"; L = .19 if big else .12; w = .040 if big else .020
    blade = solid.loft([[(x, y0, 0), (x, y1, -.0009), (x, y1, .0009)] for x, y0, y1 in [(0, -w * .55, w * .45), (-L * .55, -w * .52, w * .44), (-L * .85, -w * .30, w * .36), (-L, w * .16, w * .22)]])
    put_(g, blade, "Blade", like(o, "steel", kind="polished"), at=(-.012, 0, .0095)); put_(g, solid.box((.115 if big else .092, .024 if big else .016, .016 if big else .010), bev=.0045, seg=3), "Grip", like(o, "wood", o["color"], kind="walnut") if big or o["seed"] % 2 == 0 else like(o, "bone"), at=(.046 if big else .034, 0, .0092))
    for i in range(3 if big else 2): put_(g, solid.cyl(.0024, .0172 if big else .0112, seg=12), "Pin", like(o, "brass"), at=(.012 + i * .032, 0, .0092))
    return g
def board_(o):
    c = solid.box((.34, .22, .020), bev=.005, seg=3, at=(0, 0, .010)).cut(solid.cyl(.011, .1, at=(.145, 0, 0)))
    g = put_(new(o), c, "Wood", like(o, "wood", o["color"], kind=pick(o, ["oak", "walnut"])) + [layer(color="#3a2412", rough=.8, mask=(n("scratches", .05, share=.5, wide=.0007, seed=o["seed"]) * (.9 if is_(o, "used", "old") else .4)).clamp(0, 1), height=-.0002)]); return g
def rolling_pin(o):
    w = like(o, "wood", o["color"], kind="oak"); g = put_(new(o), solid.cyl(.028, .24, seg=36, at=(0, 0, 0)).bevel(.004, seg=2), "Wood", w, at=(0, 0, .028), rot=(0, 90, 0))
    for q in (1, -1): put_(g, turned(mm((0, 0), (9, 0), (9, 8), (14, 30), (14, 58), (10, 72), (0, 76)), 24), "Grip", w, at=(q * .120, 0, .028), rot=(0, 90 * q, 0))
    return g
def bucket_(o): return None
def basket(o, w=.36, d=.26, h=.14, handle=True):
    g = new(o); wk = like(o, "wood", own(o, "#a87a42"), kind="oak", boards=0); rows = 11
    def at_(a, z): k = 1 + .16 * z / h; q = 1 / pow(pow(abs(cos(a)), 3.2) + pow(abs(sin(a)), 3.2), 1 / 3.2); return (w / 2. / 1.16 * k * q * cos(a), d / 2. / 1.16 * k * q * sin(a), z)
    ns = 24
    for r_ in range(rows): z = .008 + (h - .016) * r_ / (rows - 1); put_(g, solid.tube([tuple([p * (1 + (.016 if j % 2 else -.016) * (1 if r_ % 2 else -1)) if t < 2 else p for t, p in enumerate(at_(2 * pi * j / (2 * ns), z))]) for j in range(2 * ns)], .0062, seg=5, closed=True), "Wicker", wk)
    for i in range(ns): a = 2 * pi * (i + .5) / ns; put_(g, solid.tube([at_(a, .002), at_(a, h)], .0036, seg=5), "Wicker")
    put_(g, solid.tube([at_(2 * pi * j / 48, h) for j in range(48)], .0095, seg=8, closed=True), "Wicker"); put_(g, solid.tube([at_(2 * pi * j / 48 + .06, h + .008) for j in range(48)], .0058, seg=6, closed=True), "Wicker")
    put_(g, plate_([at_(2 * pi * j / 32, 0)[:2] for j in range(32)], .006), "Wicker")
    if handle: put_(g, bar([(-w * .5, 0, h * .9), (-w * .44, 0, h * 1.9), (0, 0, h * 2.35), (w * .44, 0, h * 1.9), (w * .5, 0, h * .9)], .009, 8, bend=.10), "Wicker")
    return g
B, F = ["new", "used", "old", "broken"], ["new", "empty", "used", "old"]
for name, fn, states in [("plate", plate, B), ("small plate", lambda o: plate(o, .088), B), ("bowl", bowl, ["new", "used", "old"]), ("wooden bowl", lambda o: bowl(o, True), ["new", "used", "old"]), ("stew", stew, ["new", "eaten", "rotten"]), ("mug", cup, ["new", "empty", "used", "old", "broken"]), ("teacup", lambda o: cup(o, "tea"), ["new", "empty", "used", "old"]), ("wine glass", goblet, F), ("beer glass", lambda o: goblet(o, "beer glass"), F), ("tumbler", lambda o: goblet(o, "tumbler"), F), ("goblet", lambda o: goblet(o, "goblet"), F), ("tankard", tankard, F),
        ("teapot", teapot, ["new", "used", "old"]), ("kettle", kettle, ["new", "used", "old"]), ("pot", pot, ["new", "open", "used", "old"]), ("pan", lambda o: pot(o, False), ["new", "full", "used", "old"]), ("jug", jug, ["new", "used", "old"]), ("fork", lambda o: cutlery(o, "fork"), ["new", "used", "old"]), ("spoon", lambda o: cutlery(o, "spoon"), ["new", "used", "old"]), ("wooden spoon", lambda o: cutlery(o, "wooden spoon"), ["new", "used", "old"]), ("table knife", lambda o: cutlery(o, "table knife"), ["new", "used", "old"]), ("kitchen knife", lambda o: cutlery(o, "kitchen knife"), ["new", "used", "old"]),
        ("cutting board", board_, ["new", "used", "old"]), ("rolling pin", rolling_pin, ["new", "used", "old"]), ("basket", basket, ["new", "used", "old"])]: kind(name, fn, "kitchen", states)
