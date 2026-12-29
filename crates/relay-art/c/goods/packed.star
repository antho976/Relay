# ---- in boxes, jars, bags and cartons
def boxed(o, w, d, h, kind_, names, inks=None, paper="#efe8d8", inside="#b89a70", rough=.42, flaps=True, bulge=0):
    # A printed carton: one label goes round its four sides; its top and foot are in the first ink.
    g = new(o); round_ = 2 * (w + d); cr = [(-w / 2, -d / 2), (w / 2, -d / 2), (w / 2, d / 2), (-w / 2, d / 2)]
    put_(g, solid.label((round_, h), round=cr, swell=-.004 if is_(o, "used", "old") else bulge), "Label", printed(o, kind_, (round_, h), names, inks, paper, rough, fold=w / (w + d)))
    col = (inks or [None])[0] or paper
    edge = [layer(color=col, rough=rough, metal=0), layer(color="#efe6d4", rough=.8, mask=tex.edge(.0008).step(.4, .8) * (.8 if is_(o, "used", "old") else .25))]
    put_(g, solid.box((w - .0004, d - .0004, .0012), bev=0, at=(0, 0, .0006)), "Top", edge)
    if is_(o, "open", "empty") and flaps:
        put_(g, solid.box((w - .003, d - .003, h * .985)).cut(solid.box((w - .0042, d - .0042, h * 1.1), at=(0, 0, .004))), "Inside", [layer(color=inside, rough=.85, metal=0)], at=(0, 0, h * .4925))
        f = min(d, w) * .9
        put_(g, solid.box((w - .002, f, .0009)), "Top", at=(0, d / 2 + f / 2 * cos(radians(62)), h + f / 2 * sin(radians(62))), rot=(62, 0, 0))
        for q in (1, -1): put_(g, solid.box((d * .45, d - .003, .0009)), "Inside", at=(q * (w / 2 + d * .20), 0, h - d * .06), rot=(0, q * 22, 0))
    else: put_(g, solid.box((w - .0002, d - .0002, .0014), bev=.0004, at=(0, 0, h - .0004)), "Top", edge)
    return g
def cereal(o): return boxed(o, .19, .065, .28, "carton", words(o, pick(o, ["MORNING FLAKES", "HONEY HOOPS", "OAT CRUNCH", "COCO STARS"]), "with real taste", pick(o, ["sun", "bee", "wheat", "star"])), [own(o, pick(o, ["#c9302a", "#2459a0", "#2a7a44", "#d9801c", "#6a3a8a"]))])
def tea(o): return boxed(o, .12, .065, .075, "carton", words(o, pick(o, ["BLACK TEA", "GREEN LEAF", "EARL ASHBY"]), "40 bags", pick(o, ["leaf", "cup", "crown"])), [own(o, pick(o, ["#1f4a32", "#8a1c18", "#1d3a68"])), pick(o, ["#c8982c", "#d8c08a"])])
def milk(o):
    g = new(o); w, h = .070, .195; c = own(o, "#2a62a8"); names = words(o, "MILK", pick(o, ["whole", "half fat"]), "cow") if o["seed"] % 3 else words(o, "JUICE", "pressed orange", "orange")
    if o["seed"] % 3 == 0 and o["color"] == None: c = "#e07a14"
    cr = [(-w / 2, -w / 2), (w / 2, -w / 2), (w / 2, w / 2), (-w / 2, w / 2)]; board = [layer(color="#f5f4ee", rough=.45, metal=0)]
    put_(g, solid.label((4 * w, h), round=cr, swell=.0015 if is_(o, "new") else -.003), "Label", printed(o, "milk", (4 * w, h), names, [c], "#f7f6f0", .35, fold=.5)); put_(g, solid.box((w - .0004, w - .0004, .001), at=(0, 0, .0006)), "Board", board)
    t = .045; f = w / 2
    if is_(o, "open"): put_(g, solid.loft([[(-f, -f, h), (f, -f, h), (f, f, h), (-f, f, h)], [(-f, -.001, h + t), (f * .3, -.001, h + t), (f * .3, .001, h + t), (-f, .001, h + t)]], cap=(True, True)), "Board"); put_(g, plate_([(0, -.012), (.022, 0), (0, .012)], .001), "Board", at=(f * .7, 0, h + t * .9), rot=(0, -20, 0))
    else: put_(g, solid.loft([[(-f, -f, h), (f, -f, h), (f, f, h), (-f, f, h)], [(-f, -.0012, h + t), (f, -.0012, h + t), (f, .0012, h + t), (-f, .0012, h + t)]], cap=(True, True)), "Board")
    put_(g, solid.box((w if not is_(o, "open") else w * .65, .0026, .016), bev=.0004, at=(0 if not is_(o, "open") else -w * .175, 0, h + t + .008)), "Board"); put_(g, turned(mm((0, 0), (13, 0), (13, 3), (11, 4), (11, 13), (0, 14)), 20), "Cap", [layer(color=c, rough=.35, metal=0)], at=(0, -.018, h + .023), rot=(52, 0, 0))
    return g
def pouch(o, w, h, d, kind_, names, inks=None, metal=.0, rough=.25, crimp=True, back=None):
    # A bag blown up a little: two printed sides welded at top and foot, creased.
    g = new(o); s = o["seed"]; flat_ = is_(o, "empty", "used"); D = d * (.35 if flat_ else 1)
    def side(q):
        def at_(u, v):
            e = pow(max(0, sin(pi * u)), .55) * pow(max(0, sin(pi * v)), .42); cr = .0022 * sin(31 * v + 7 * u + s) * sin(9 * u + 2.3 * s) * e + (.0035 * sin(17 * u + s) * pow(abs(2 * v - 1), 3) if e > .02 else 0) + (.006 * sin(8 * v + s) * sin(6 * u) if flat_ else 0)
            wv = w * (1 - .06 * e); return ((u - .5) * wv * q, -q * (D / 2 * e + cr + .0003), v * h)
        return at_
    lab = printed(o, kind_, (w, h), names, inks, "#d8d8d8", rough, metal=metal)
    put_(g, solid.label((w, h), fn=side(1), n=(16, 20)), "Label", lab); put_(g, solid.label((w, h), fn=side(-1), n=(16, 20)), "Label")
    return g
def crisps(o):
    c = [o["color"]] if o["color"] else None
    g = pouch(o, .15, .21, .058, "crisps", words(o, pick(o, ["KRUNCH", "Tatties", "GOLDEN"]), pick(o, ["sea salt", "paprika", "cheese and onion"]), "potato"), c, metal=.35, rough=.28)
    return laid(g, .024 if is_(o, "new") else .010) if o["seed"] % 5 == 4 else g
def laid(g, z): g["parts"] = [(s.move(at=a, rot=r), m, (0, 0, z), (-90, 0, 0)) for s, m, a, r in g["parts"]]; return g
def coffee(o): return pouch(o, .095, .19, .062, "spice", words(o, pick(o, ["COFFEE", "DARK ROAST", "MOKKA"]), "ground", "cup"), [own(o, pick(o, ["#4a2412", "#1c1a18", "#8a1c18"])), pick(o, ["#d8b878", "#e8e0d0"])], rough=.35)
def chocolate(o):
    w, d, h = .155, .074, .010; g = new(o); c = own(o, pick(o, ["#5a1f1a", "#1f3f7a", "#5a2a6a", "#1f5a3a"])); names = words(o, pick(o, ["NOBLE", "Mirabel", "TROPICANTE"]), pick(o, ["milk chocolate", "dark 70 %", "with nuts"]), "chocolate"); pr = printed(o, "bar", (w, d), names, [c], c, .35)
    if is_(o, "new"): put_(g, solid.box((w, d, h - .0006), bev=.0012, at=(0, 0, h / 2)), "Wrap", [layer(color=c, rough=.35, metal=0)]); put_(g, solid.label((w - .002, d - .002), lie=True), "Label", pr, at=(0, 0, h + .0001)); return g
    choc = [layer(color=tex.ramp(n("fbm", .02), ["#2e140a", "#43200f"]), rough=.28, metal=0), layer(color="#7a4a2c", rough=.8, mask=tex.mark("bite").step(.4, .6), height=n("fbm", .003) * .0005)]; k = .55 if is_(o, "eaten") else 1
    c_ = clay(.0009).meld(solid.box((.075 + .070 * (k - .55) / .45, d - .006, h - .002), bev=.001, at=(-.030, 0, h / 2)), join=0)
    for i in range(6):
        for j in range(3): c_ = c_.meld(solid.box((.019, .0185, .003), bev=.0011, at=(-.055 + i * .0235, (j - 1) * .0225, h)), join=.0004) if -.055 + i * .0235 < (.005 if k < 1 else .075) else c_
    if k < 1: c_ = bite(c_, (.010, .008, .006), (1, 0, .2), .016)
    put_(g, c_.fewer(tris=900), "Chocolate", choc); put_(g, solid.label((w * .5, d), lie=True, back=.0004, fn=lambda u, v: (-w / 2 - .002 + u * w * .42, (v - .5) * d * 1.03, h + .0022 + .004 * sin(u * 9 + v * 3) * u), n=(10, 4)), "Label", pr)
    foil = [layer(color="#c8ccd0", rough=.25, metal=1, height=n("ridge", .012, rough=.7) * .0008)]; return put_(g, solid.surface(lambda u, v: (-w * .08 + u * .055 + .004 * sin(v * 23), (v - .5) * d * 1.12, .0015 + .009 * abs(sin(u * 5 + v * 7)) * u), nu=10, nv=12).thicken(.0003), "Foil", foil)
JAM = [("Strawberry jam", "berry", "#8a0f18"), ("Blackberry jam", "berry", "#2a0a24"), ("Honey", "bee", "#d8890f"), ("Marmalade", "orange", "#d06a10"), ("Gooseberry", "leaf", "#8a8a2a")]
def jar(o, what=None):
    s = o["seed"]; g = new(o); lid = not is_(o, "open", "empty"); a, b, c = JAM[s % len(JAM)]; c = own(o, c); name = words(o, a, "home made", b); r, h = .034, .088; pick_ = what == "pickles"
    if pick_: r, h = .042, .135; name = words(o, pick(o, ["GHERKINS", "PICKLED ONIONS", "OLIVES"]), "in vinegar", pick(o, ["leaf", "onion", "olive"]))
    glass(g, "Glass", "#eef5f2", .3); k = r / .034; v = h / .088
    p = [(x * k, z * v if z < 60 else h - .088 + z) for x, z in mm((0, 3), (27, 2), (30, 0), (33, 2), (34, 6), (34, 64), (31, 72), (28, 76), (28, 86), (27, 88))]; inn = [(max(x - .0026, .0006), z) for x, z in p[3:-1]]
    put_(g, turned(p + [(.0252 * k, h)] + inn[::-1] + [(0, .0075)], 36), "Glass"); top = h - .018 if not is_(o, "open") else h * .52
    if not is_(o, "empty"):
        q = [(0, .008), (inn[0][0] - .002, .008)] + [(x - .0004, z) for x, z in inn if z > .008 and z < top] + [(inn[1][0] - .0006 if top < h * .75 else .0255 * k, top), (0, top)]
        if pick_:
            m = [layer(color=tex.ramp(n("fbm", .012, rough=.6, seed=s) * .7 + tex.part() * .3, ["#3f5a1c", "#6f8a2c", "#93a24a"] if "ONION" not in name[0] else ["#d8cfae", "#efe8cc"]), rough=.15, metal=0, height=n("spots", .005) * .0005)]
            g["stuff"]["Brine"] = {"glass": 1, "ior": 1.33, "depth": .12, "color": "#dfe6b0", "rough": .02}; put_(g, turned(q, 32), "Brine")
            for i in range(13): a_ = i * 2.4; put_(g, clay(.0010).limb([(0, 0, -.026, .005), (.001, 0, -.012, .0095), (.002, 0, .012, .0098), (0, 0, .026, .005)]).fewer(tris=140) if "GHERK" in name[0] or o["label"] else solid.ball(.0115, seg=12), "Pickle", m, at=(.024 * cos(a_) * (1 if i % 4 else .1), .024 * sin(a_) * (1 if i % 4 else .1), .034 + (i % 3) * .034 + .0006 * i), rot=(8 * (i % 3), 12 * (i % 2), 40 * i))
        else: put_(g, turned(q, 32), "Jam", [layer(color=tex.ramp(n("fbm", .010, rough=.6, seed=s), [c, c, "#2a0608"] if b == "berry" else [c, c]), rough=.07, metal=0, height=(n("cells", .009) * .001 if b == "berry" else 0))])
    put_(g, wrapped((.074 * k, .044 * v), r + .0002, (0, 0, .013 * v)), "Label", printed(o, "jar", (.074 * k, .044 * v), name, [c] if not pick_ else ["#2f5a2a"]))
    cloth = s % 2 == 0 and not pick_ and lid
    if lid: put_(g, turned([(0, h - .002)] + [(x * k, z + h - .088) for x, z in mm((28.6, 77), (30, 77), (30.4, 78), (30.4, 90), (29, 91.5), (25, 91.5), (24, 90.8), (0, 90.8))], 40), "Lid", [layer(color=pick(o, ["#b02a22", "#c8a040", "#2f5a3a", "#e0ddd4"]), rough=.3, metal=.3)] if s % 3 else like(o, "gold"))
    return g
def spice(o):
    a, c = pick(o, [("PAPRIKA", "#a8391a"), ("CURRY", "#c8901c"), ("PEPPER", "#3a3028"), ("SAGE", "#6a7a44"), ("CINNAMON", "#8a4a1c")]); c = own(o, c); g = new(o); glass(g, "Glass", "#f0f6f4", .3)
    put_(g, turned(mm((0, 2), (19, 0), (21, 2), (21, 70), (18, 76), (18, 84), (16.4, 84), (16.4, 75), (19, 69), (19, 4), (0, 4)), 28), "Glass"); lv = .066 if is_(o, "new") else .026
    if not is_(o, "empty"): put_(g, turned([(0, .0045), (.0186, .0045), (.0186, lv), (0, lv + .002)], 28), "Spice", [layer(color=tex.ramp(n("grit", .0022, share=.7), [c, "#2a1a10", c]), rough=1, metal=0, height=n("fbm", .0016, rough=.8) * .0005)])
    put_(g, wrapped((.052, .038), .0212, (0, 0, .018)), "Label", printed(o, "spice", (.052, .038), words(o, a, "ground", "leaf"), [c])); return put_(g, turned(mm((0, 83), (17.5, 74 + 3), (19.6, 77), (19.8, 78), (19.8, 94), (18.6, 95.4), (0, 95.4)), 30), "Lid", [layer(color=pick(o, ["#1c1b1a", "#b01c18", "#c8a040"]), rough=.35, metal=0)]) if not is_(o, "open") else g
def sack(o):
    s = o["seed"]; op = is_(o, "open"); slack = 1 if not is_(o, "used") else .72; w, d = .195, .135
    prof = [(0, .62), (.02, .90), (.06, 1.0), (.16, 1.06), (.28, 1.02), (.38, .93), (.45, .80), (.50, .60)] if not op else [(0, .62), (.02, .90), (.06, 1.0), (.16, 1.06), (.28, 1.02), (.38, .92), (.46, .84), (.50, .82)]
    def wide_(z):
        for i in range(1, len(prof)):
            if z <= prof[i][0]: t_ = (z - prof[i - 1][0]) / (prof[i][0] - prof[i - 1][0]); t_ = t_ * t_ * (3 - 2 * t_) * .5 + t_ * .5; return prof[i - 1][1] + (prof[i][1] - prof[i - 1][1]) * t_
        return prof[-1][1]
    def skin_(a, z, off=0):
        k = wide_(z) * (1 + .030 * sin(3 * a + s) * sin(9 * z + s * .7) + .022 * sin(5 * a + 2 * s) * sin(17 * z + 1)); q = pow(pow(abs(cos(a)), 2.5) + pow(abs(sin(a)), 2.5), -1 / 2.5); return ((w * k * q + off) * cos(a), (d * k * q + off) * sin(a), z * slack)
    rows = [i * .025 for i in range(21)]; c = clay(.0034).meld(solid.loft([[skin_(2 * pi * i / 64, z) for i in range(64)] for z in rows], cap=(True, True)), join=0)
    H = .50 * slack
    if op: c = c.limb([(w * .84 * cos(t_ * pi / 12), d * .84 * sin(t_ * pi / 12), H + .010 + .009 * sin(t_ * 1.7 + s), .021 + .003 * sin(t_ * 2.9)) for t_ in range(25)], join=.018).ball((0, 0, H + .03), (w * .80, d * .80, .085), cut=True, join=.010)
    else:
        c = c.limb([(0, 0, H - .035, .090), (0, 0, H + .018, .040), (0, 0, H + .042, .031), (0, 0, H + .062, .040, .034)], join=.05)
        for i in range(9): a = 2 * pi * i / 9 + .2 * sin(i * 3.); L = .055 + .02 * sin(i * 2.2 + s); c = c.flap([(.020 * cos(a - .5), .020 * sin(a - .5), H + .045), (L * cos(a - .32), L * sin(a - .32), H + .105), (L * 1.15 * cos(a), L * 1.15 * sin(a), H + .122), (L * cos(a + .32), L * sin(a + .32), H + .108), (.020 * cos(a + .5), .020 * sin(a + .5), H + .045)], .007, join=.010)
        for i in range(14): a = 2 * pi * i / 14; c = c.draw([(.012, -.0065, [(.034 * cos(a), .032 * sin(a), H + .036), (w * .55 * cos(a), d * .55 * sin(a), H - .02), skin_(a + .12, .36)])], taper=.5)
    c = c.draw([(.016, -.0055, [skin_(-pi / 2 + (t_ - 2) * .42 + i, .04 + .055 * j + .012 * sin(t_ + j)) for t_ in range(5)]) for i in (pi * .5, pi * 1.02, pi * 1.5) for j in range(5)], taper=.8)
    jute = [layer(color=tex.ramp(n("fbm", .07, rough=.6, seed=s) * .55 + n("weave", .0105) * .45, ["#6f562f", own(o, "#a48552"), "#cdb486"]), rough=.95, metal=0, height=n("weave", .0105) * .0016, grain="canvas"), layer(color="#3f3019", mask=(n("fbm", .05, rough=.7, seed=s + 2) + tex.ao(.05) * -.4).step(.40, .75) * (.7 if is_(o, "old", "used") else .35))]
    grain = own(o, pick(o, ["#d8b468", "#efe4cc", "#8a5a30"])); names = words(o, pick(o, ["FLOUR", "BARLEY", "SUGAR", "SALT", "COFFEE"]), pick(o, ["MILLER AND SONS", "GRAIN HALL", "EAST QUAY"]), "wheat")
    g = put_(new(o), c.fewer(tris=2600), "Jute", jute)
    if op: put_(g, clay(.003).ball((0, 0, H - .035), (w * .80, d * .80, .034)).strokes((.01, .02), (-.003, .004), (.01, .03), n=80, seed=s).fewer(tris=300), "Grain", [layer(color=tex.ramp(n("grit", .006, share=.8), [grain, "#f0e0b0", grain]), rough=.9, metal=0, height=n("cells", .005) * -.002)])
    else:
        for k in range(3): put_(g, solid.tube([(.0375 * cos(t_ * pi / 8), .0355 * sin(t_ * pi / 8), H + .030 + k * .0085 + .0015 * sin(t_ + k)) for t_ in range(16)], .0052, seg=7, closed=True), "Rope", like(o, "rope"))
    ls = (.19, .21); ink = pick(o, ["#2f4a6a", "#6a2418", "#2a2420"])
    return put_(g, solid.label(ls, fn=lambda u, v: skin_(-pi / 2 + (u - .5) * 1.02, .085 + v * .21, .0042), n=(18, 16), back=.0016), "Print", [layer(color=tex.ramp(n("fbm", .05, rough=.7, seed=s + 5), ["#b8a680", "#dccfae", "#e6dcc0"]), rough=.95, metal=0, height=n("weave", .0060) * .0008, grain="linen")] + printed(o, "sack", ls, names, [ink], bare=True, rough=.95))
def flour_bag(o): return boxed(o, .095, .062, .165, "carton", words(o, pick(o, ["FLOUR", "SUGAR", "RICE"]), "one kilo", "wheat"), [own(o, pick(o, ["#e9dfc6", "#c8a878"])), pick(o, ["#2f5a8a", "#8a2a26"])], rough=.75, bulge=.004)
def crate(o, w=.52, d=.34, h=.26, slats=3):
    g = new(o); wood = like(o, "wood", o["color"], kind=pick(o, ["pine", "oak"]), more=.15, boards=0); t = .012; sh = (h - .02) / slats; r = o["rng"]
    for i in range(slats):
        z = .012 + sh * (i + .5)
        for q in (1, -1): put_(g, solid.box((w, t, sh * .82), bev=.0015), "Wood", wood, at=(0, q * (d / 2 - t / 2), z), rot=(0, r.uniform(-.4, .4), 0)); put_(g, solid.box((t, d - 2 * t, sh * .82), bev=.0015), "Wood", at=(q * (w / 2 - t / 2 - .001), 0, z))
    for x in (-1, 1):
        for y in (-1, 1): put_(g, solid.box((.032, .022, h - .002), bev=.002), "Wood", at=(x * (w / 2 - t - .015), y * (d / 2 - t - .010), h / 2))
    for i in range(4): put_(g, solid.box((w - 2 * t, (d - .03) / 4 * .9, .010), bev=.001), "Wood", at=(0, (i - 1.5) * (d - .03) / 4, .007))
    for x in (-1, 1):
        for i in range(slats):
            for y in (-1, 1): put_(g, solid.ball((.0032, .0016, .0032), seg=8), "Nail", like(o, "iron"), at=(x * (w / 2 - t - .015), y * (d / 2 + .0002), .012 + sh * (i + .5)))
    # The print goes over a whole slat, so that no edge of it is seen.
    if o["label"] != None or o["seed"] % 2: put_(g, solid.label((w - .003, sh * .82 - .003)), "Print", wood + printed(o, "stencil", (w - .003, sh * .82 - .003), words(o, pick(o, ["PORT 7", "FARM", "EAST"]), " "), bare=True, rough=.8), at=(0, -d / 2 - .0003, .0135 + sh * 1.5 - sh * .41))
    return g
def parcel(o): return parcel_(o, .30, .22, .16)
def parcel_(o, w, d, h):
    g = new(o); col = own(o, "#a8804e"); card = [layer(color=tex.ramp(n("fbm", .05, rough=.6, seed=o["seed"]), [col, col, "#b88f5c"]), rough=.8, metal=0, height=n("fibres", .004) * .00008), layer(color="#d0b088", rough=.9, mask=tex.edge(.002).step(.3, .7) * (.9 if is_(o, "used", "old") else .4))]
    cr = [(-w / 2, -d / 2), (w / 2, -d / 2), (w / 2, d / 2), (-w / 2, d / 2)]
    if is_(o, "open"): put_(g, solid.box((w, d, h), bev=.002, at=(0, 0, h / 2)).cut(solid.box((w - .008, d - .008, h), at=(0, 0, h / 2 + .004))), "Card", card); [put_(g, solid.box((w, d / 2, .003), bev=.0006), "Card", at=(0, q * (d / 2 + d * .22), h - d * .10), rot=(-q * 26, 0, 0)) for q in (1, -1)]; [put_(g, solid.box((.11, d, .003), bev=.0006), "Card", at=(q * (w / 2 + .046), 0, h - .030), rot=(0, q * 34, 0)) for q in (1, -1)]
    else: put_(g, solid.box((w, d, h), bev=.0025, seg=2, at=(0, 0, h / 2)), "Card", card); put_(g, solid.box((.048, d + .0008, h + .0008), bev=.0025, seg=2, at=(0, 0, h / 2)), "Tape", [layer(color="#c39c68", rough=.22, metal=0, height=n("fbm", .02) * .0001)])
    put_(g, solid.label((.12, .075), lie=not is_(o, "open")), "Label", printed(o, "envelope", (.12, .075), paper="#f0ead8"), at=(-w * .24, -d * .2, h + .0012) if not is_(o, "open") else (-w * .2, -d / 2 - .0006, h * .3), rot=(0, 0, 4) if not is_(o, "open") else (0, 0, 0))
    return put_(g, solid.label((.09, .03)), "Mark", card + printed(o, "plain", (.09, .03), words(o, "FRAGILE"), ["#a8281c", col], col, .8), at=(w * .22, -d / 2 - .0005, h * .25))
def soap(o):
    c = own(o, pick(o, ["#d87a94", "#5a9ab8", "#7aa85a", "#e8dcb8"]))
    if is_(o, "new"): return boxed(o, .088, .032, .058, "soap", words(o, pick(o, ["Rosaline", "Lavanda", "MARINE"]), "fine soap"), [c], c, rough=.35)
    return put_(new(o), clay(.0008).meld(solid.box((.082, .052, .026), bev=.011, seg=4, at=(0, 0, .013)), join=0).ball((0, 0, .058), (.05, .034, .036), cut=True, join=.006).fewer(tris=500), "Soap", [layer(color=tex.ramp(n("fbm", .03), [c, c, "#f2ece0"]), rough=.2, metal=0)])
def detergent(o):
    c = own(o, pick(o, ["#2459a0", "#2a7a44", "#d9801c", "#c03a70"])); g = new(o); names = words(o, pick(o, ["BRILLO", "Klaro", "WHITE WAVE"]), "washes all", "bubble")
    put_(g, solid.loft([[(x * a, y * b, z) for x, y in rr(.13, .07, .028, 6)] for a, b, z in ((.94, .92, 0), (1, 1, .006), (1, 1, .15), (.86, .92, .20), (.40, .62, .232), (.34, .58, .236))], cap=(True, True)), "Plastic", [layer(color=c, rough=.28, metal=0)])
    put_(g, turned(mm((0, 0), (19, 0), (19.5, 1), (18, 34), (16, 36), (0, 36)), 32), "Cap", [layer(color="#e8e6e0", rough=.35, metal=0)], at=(0, 0, .236)); return put_(g, solid.label((.10, .115), fn=lambda u, v: ((u - .5) * .094, -.0353, .022 + v * .115), n=(1, 1)), "Label", printed(o, "carton", (.10, .115), names, [c], c, .35))
def matches(o):
    w, d, h = .053, .036, .014; g = new(o); op = .020 if not is_(o, "new") else 0
    put_(g, solid.box((w, d, h), at=(0, 0, h / 2)).cut(solid.box((w * 1.1, d - .0012, h - .0012), at=(0, 0, h / 2))), "Sleeve", [layer(color=own(o, "#b8923c"), rough=.7, metal=0)]); put_(g, solid.label((w - .001, d - .001), lie=True), "Label", printed(o, "matches", (w, d), words(o, "THREE SAILS", "SAFETY MATCHES")), at=(0, 0, h + .0001))
    [put_(g, solid.box((w, .0003, h * .8), at=(0, q * d / 2, h / 2)), "Strike", [layer(color="#4a2a24", rough=1, metal=0, height=n("grit", .001) * .0002)]) for q in (1, -1)]
    put_(g, solid.box((w, d - .0014, h - .0016), at=(op, 0, h / 2)).cut(solid.box((w - .0014, d - .0028, h), at=(op, 0, h / 2 + .001))), "Tray", [layer(color="#d8c9a4", rough=.8, metal=0)])
    for i in range(12 if not is_(o, "empty") else 1): y = (i - 5.5) * .0026; put_(g, solid.box((.043, .0020, .0020)), "Stick", [layer(color="#dcc08a", rough=.8, metal=0)], at=(op, y, .0055 + .0021 * (i % 3))); put_(g, solid.ball((.0024, .0016, .0016), seg=8), "Head", [layer(color="#a8241c", rough=.7, metal=0)], at=(op + .021, y, .0055 + .0021 * (i % 3)))
    return g
def tissue(o):
    g = new(o); used = is_(o, "used", "empty"); r = .054 if not used else .030; z = .10
    p = [layer(color="#f0eee8", rough=1, metal=0, height=n("fbm", .004, rough=.7) * .0004)]
    if not is_(o, "empty"): put_(g, solid.lathe([(.0212, 0), (r, .0005), (r + .001, .002), (r + .001, z - .002), (r, z), (.0212, z), (.0212, 0)], seg=40), "Paper", p); put_(g, solid.surface(lambda u, v: (r + .0014 + .006 * u * u, -.045 * u, .001 + v * (z - .002)), nu=5, nv=1).thicken(.0004), "Paper")
    return put_(g, solid.lathe([(.0195, 0), (.021, 0), (.021, z), (.0195, z), (.0195, 0)], seg=28), "Card", [layer(color="#a8865a", rough=.9, metal=0)])
P_ = ["new", "open", "empty", "old"]
for name, fn, states in [("cereal", cereal, P_), ("tea", tea, P_), ("milk", milk, ["new", "open"]), ("crisps", crisps, ["new", "empty"]), ("coffee", coffee, ["new"]), ("chocolate", chocolate, ["new", "open", "eaten"]), ("jam", jar, ["new", "open", "empty"]), ("pickles", lambda o: jar(o, "pickles"), ["new", "open", "empty"]), ("spice", spice, ["new", "used", "open", "empty"]), ("sack", sack, ["new", "open", "used", "old"]), ("flour", flour_bag, ["new", "old"]),
        ("crate", crate, ["new", "used", "old"]), ("parcel", parcel, ["new", "open", "used", "old"]), ("soap", soap, ["new", "used"]), ("detergent", detergent, ["new", "used"]), ("matches", matches, ["new", "open", "empty"]), ("toilet roll", tissue, ["new", "used", "empty"])]: kind(name, fn, "packed", states)
