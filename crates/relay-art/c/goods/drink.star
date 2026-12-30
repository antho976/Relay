# ---- bottles and what is in them
def dark(color, deep="#050805"): return [layer(color=tex.ramp(n("fbm", .05, rough=.4), [deep, color]), rough=.05, metal=0), layer(color="#cfd4d0", rough=.5, mask=n("scratches", .03, share=.25, wide=.0004, seed=3) * .18)]
def cork(g, r, z, h=.018): return put_(g, turned([(0, z), (r, z), (r, z + h), (r * .92, z + h + .001), (0, z + h + .001)], 18), "Cork", like(g["o"], "cork"))
def bottled(o, prof, label, level, how="green", body=0, neck=None, cap=None, liquid="#3a0a14", names=[], inks=None, kind_="wine", paper="#efe8d8", seg=36):
    # prof: from the foot's rim up the outside to the lip, mm. Dark glass is painted, clear glass is glass with what is in it.
    g = new(o); p = mm(*prof); top = p[-1]; T = .0022; k = {"green": "#1f3a1c", "brown": "#4a260c", "blue": "#12305a", "black": "#101210"}
    if how in k: put_(g, turned([(0, .004)] + p + [(top[0] - T, top[1]), (top[0] - T, top[1] - .02), (0, top[1] - .021)], seg), "Glass", dark(own(o, k[how])))
    else:
        glass(g, "Glass", how if how != "clear" else "#eef5f2", .25)
        put_(g, turned([(0, .004)] + p + [(top[0] - T, top[1] - .0004)] + [(max(r - T, .0008), z if i else z + T + .004) for i, (r, z) in list(enumerate(p))[1:-1]][::-1] + [(0, .0085)], seg), "Glass")
        if not is_(o, "empty"):
            z1 = level * .001; inner = [(max(r - T - .0004, .0006), z) for r, z in p[1:] if z > .008 and z < z1]
            # A straight side has no point between its foot and what is in it.
            if not inner: z1 = max(z1, .012); inner = [(max(max([r for r, z in p if z <= z1] + [p[0][0]]) - T - .0004, .0006), .0098)]
            r1 = inner[-1][0]
            for i in range(1, len(p)):
                if p[i - 1][1] < z1 and p[i][1] >= z1: r1 = p[i - 1][0] + (p[i][0] - p[i - 1][0]) * (z1 - p[i - 1][1]) / (p[i][1] - p[i - 1][1]) - T - .0004
            put_(g, turned([(0, .0092), (inner[0][0] * .97, .0092)] + inner + [(r1, z1), (0, z1)], seg), "Drink", [layer(color=own(o, liquid), rough=.04, metal=0)])
    if label: w, h, r, z = [v * .001 for v in label]; put_(g, wrapped((w, h), r + .0002, (0, 0, z)), "Label", printed(o, kind_, (w, h), names, inks, paper))
    return g
def wine(o):
    s = o["seed"]; white = s % 3 == 2; names = words(o, pick(o, ["CASTELROSSO", "Valdoro", "MONT GRIS", "Serrana"]), "WHITE WINE" if white else "RED WINE OF THE HILLS", pick(o, ["grapes", "castle", "sun", "ship"]))
    prof = [(28, 8), (34, 0), (37, 2), (37.5, 180), (36, 196), (28, 214), (17, 230), (14.5, 246), (14, 288), (15.6, 289), (15.6, 296), (13.8, 298), (13.6, 303)]
    g = bottled(o, prof, (98, 92, 37.6, 58), 200, "green" if not white else "#d8dfa8", liquid="#e0c86a", names=names, inks=[pick(o, ["#6a1420", "#2a2a30", "#2a4636"])], kind_="wine")
    if not is_(o, "empty", "open"): put_(g, turned(mm((14.9, 246), (15.1, 288), (16.4, 289), (16.4, 297), (14.6, 299), (14.4, 304.5), (0, 305)), 24), "Foil", like(o, "gold" if s % 2 else "lead", own(o, "#6a1420") if s % 2 == 0 else None))
    elif is_(o, "open"): cork(g, .0085, .292, .030)
    return g
def beer(o):
    names = words(o, pick(o, ["OLD MILL", "Hopfen", "BLACK DOG", "Harbour"]), pick(o, ["PALE ALE", "STOUT", "LAGER"]), pick(o, ["wheat", "hop", "anchor", "horse"]))
    g = bottled(o, [(26, 4), (29, 0), (30.5, 2), (30.5, 118), (28, 138), (17, 162), (13.6, 178), (13, 214), (14.2, 215), (14.2, 219), (13, 220), (13, 228)], (84, 66, 30.6, 34), 0, "brown", names=names, kind_="beer", seg=32)
    put_(g, solid.label((.052, .024), r=(.0150, .0138), at=(0, 0, .180)), "Neck", printed(o, "plain", (.052, .024), [names[0]], ["#f0e2bc", "#8a1c18"], "#8a1c18"))
    if not is_(o, "open", "empty"): put_(g, turned([(.0150, .2235), (.0145, .2290), (.0110, .2305), (0, .2306)], 21), "Cap", like(o, "gold" if o["seed"] % 2 else "steel"))
    return g
def flask(o):
    names = words(o, pick(o, ["GLEN ARDOW", "Kapitan", "ZIMNA"]), pick(o, ["SINGLE MALT", "DARK RUM", "VODKA"]), pick(o, ["stag", "ship", "bear"])); amber = "VODKA" not in names[1]
    g = bottled(o, [(35, 8), (39, 0), (42, 3), (42, 142), (39, 158), (22, 176), (15.5, 188), (15, 226), (16.5, 227), (16.5, 238), (15, 240)], (112, 78, 42.1, 36), 150, "clear", liquid="#a8560f" if amber else "#cfdcdc", names=names, inks=[pick(o, ["#2a2a30", "#6a1420", "#1f3f5a"])], kind_="wine")
    if not is_(o, "open", "empty"): put_(g, turned(mm((0, 238), (17.5, 238), (18, 240), (18, 254), (16, 257), (0, 257)), 24), "Cap", like(o, "plastic", "#17181a"))
    return g
def plain_bottle(o):
    how = pick(o, ["green", "brown", "blue", "clear"]); g = bottled(o, [(28, 8), (33, 0), (36, 3), (36, 104), (33, 122), (18, 142), (12, 152), (11.5, 178), (14, 179), (14, 185), (11.5, 187)], None, 90, how, liquid=pick(o, ["#5a7a2a", "#7a4a1a", "#8a1a2a"]))
    if o["label"] != None: put_(g, wrapped((.07, .05), .0362, (0, 0, .034)), "Label", printed(o, "plain", (.07, .05), words(o), ["#2a2018", "#e6dabc"], "#e6dabc"))
    return g if is_(o, "open", "empty") else cork(g, .0092, .178, .022)
def potion(o):
    col = own(o, pick(o, ["#c0202a", "#2a5ac8", "#2f9a4a", "#8a3ac0", "#d8a01c"])); g = new(o); glass(g, "Glass", "#eaf2f0", .2)
    if o["seed"] % 3 == 0: p = mm((0, 2), (20, 0), (33, 6), (42, 24), (42, 40), (33, 58), (17, 68), (11, 74), (10.5, 96), (14, 97), (14, 101), (10.5, 102)); w = mm((0, 5), (20, 4), (31.5, 9), (39.5, 25), (39.5, 40), (36, 48), (0, 48)); z = .092
    elif o["seed"] % 3 == 1: p = mm((0, 2), (34, 0), (38, 3), (36, 12), (13, 66), (11, 74), (10.5, 96), (14, 97), (14, 101), (10.5, 102)); w = mm((0, 5), (33, 4), (35, 6), (33.6, 12), (18, 48), (0, 48)); z = .092
    else: p = mm((0, 2), (22, 0), (25, 3), (25, 74), (22, 82), (12, 90), (10.5, 94), (10.5, 104), (14, 105), (14, 109), (10.5, 110)); w = mm((0, 5), (21, 4), (22.6, 6), (22.6, 66), (0, 66)); z = .100
    put_(g, turned(p + [(.0085, p[-1][1])] + [(max(r - .002, .0008), q) for r, q in p[2:-3]][::-1] + [(0, .0035)], 36), "Glass")
    if not is_(o, "empty"): put_(g, turned(w, 32), "Potion", [layer(color=tex.ramp(n("fbm", .02, rough=.6, warp=.6, seed=o["seed"]), [col, col, "#f4efe0"]), rough=.06, metal=0, glow=tex.ramp(n("fbm", .02, rough=.6, warp=.6, seed=o["seed"]), ["#000000", col]) if o["seed"] % 2 else None)] if o["seed"] % 2 else [layer(color=tex.ramp(n("fbm", .02, rough=.6, warp=.6, seed=o["seed"]), [col, col, "#f4efe0"]), rough=.06, metal=0)])
    if not is_(o, "empty", "open"): cork(g, .0083, z, .020); put_(g, ring(.0128, .0012, z - .004, 20, 6), "String", like(o, "rope"))
    if o["label"] != None: put_(g, solid.label((.030, .020), lie=False), "Label", printed(o, "tag", (.030, .020), words(o)), at=(0, -.0435 if o["seed"] % 3 == 0 else -.028, .022))
    return g
def canned(o, r, h, kind_, names, inks=None, tall=False, paper="#efe8d8", open_=None, metal="tin"):
    # A tin: beads round it, a folded rim at both ends, its label between them.
    k = r / .0365; bead = [] if tall else []
    g = new(o); lip = .0014
    if is_(o, "used"):
        c = clay(.0011).meld(solid.cyl(r, h, seg=64, at=(0, 0, h / 2)), join=0).swell([(r * .8, -r * .40, [(r * .8, -r * .6, h * .55)]), (r * .5, -r * .22, [(-r, -r * .3, h * .35)]), (r * .6, -r * .2, [(0, r, h * .7)])])
        put_(g, c.fewer(tris=700), "Tin", like(o, metal))
    body = [(0, .0028), (r - .003, .0028), (r - .0022, .0002), (r + .0008, 0), (r + .0012, .0014), (r + .0010, .0026), (r, .0034)]; up = [(r, h - .0034), (r + .0010, h - .0026), (r + .0012, h - .0014), (r + .0008, h), (r - .0022, h - .0002), (r - .003, h - .0030)]
    if is_(o, "open", "empty"): put_(g, turned(body + up[:4] + [(r - .001, h - .0004), (r - .0012, .004), (0, .0038)], 40), "Tin", like(o, metal))
    else: put_(g, turned(body + up + [(r * .80, h - .0030), (r * .78, h - .0036), (r * .60, h - .0036), (r * .58, h - .0030), (0, h - .0030)], 40), "Tin", like(o, metal))
    w = 2 * pi * (r + .0002) * .996; put_(g, wrapped((w, h - .0080), r + .0002, (0, 0, .0040)), "Label", printed(o, kind_, (w, h - .0080), names, inks, paper))
    if is_(o, "open"):
        lid = turned([(0, 0), (r * .94, 0), (r * .95, .0004), (r * .94, .0008), (0, .0008)], 32); put_(g, lid, "Tin", at=(0, r * .92, h + r * .84), rot=(72, 0, 0))
        put_(g, clay(.0011).meld(solid.cyl(r - .0016, .008, seg=40, at=(0, 0, h - .018)), join=0).strokes((.006, .012), (-.0015, .003), (.003, .01), n=70, seed=o["seed"]).fewer(tris=400), "Food", open_ or [layer(color=tex.ramp(n("fbm", .012, rough=.6), ["#7a2410", "#b0461c", "#c86a2c"]), rough=.15, metal=0)])
    return g
CANS = [("BEANS", "IN TOMATO SAUCE", "bean", "#a8211b"), ("TOMATOES", "PEELED", "tomato", "#2c6a3a"), ("SARDINES", "IN OIL", "fish", "#1f4a7a"), ("PEACHES", "IN SYRUP", "peach", "#c8761a"), ("CORN", "SWEET", "corn", "#2a7a4a"), ("SOUP", "CHICKEN", "chicken", "#b8301e"), ("PEAS", "GARDEN", "pea", "#25606a"), ("DOG FOOD", "WITH BEEF", "dog", "#7a2348"), ("PINEAPPLE", "RINGS", "pineapple", "#b8761a"), ("MUSHROOMS", "WHOLE", "mushroom", "#5a4a3a")]
def can(o, i=None, size=None):
    a, b, c, col = CANS[o["seed"] % len(CANS)] if i == None else CANS[i]; r, h = size or pick(o, [(.0365, .108), (.0365, .108), (.0425, .115), (.033, .088)])
    return canned(o, r, h, "can", words(o, a, b, c), [own(o, col)])
def flat_can(o):
    names = words(o, pick(o, ["TUNA", "SALMON", "PATE"]), pick(o, ["IN BRINE", "SMOKED", "FINE"]), "fish"); return canned(o, .0425, .034, "can", names, [own(o, pick(o, ["#1f4a7a", "#25606a", "#8a3a1c"]))])
def soda(o):
    r, h = .0330, .122; g = new(o); names = words(o, pick(o, ["ZING", "Fizzo", "NOVA", "Kick"]), pick(o, ["cola", "orange", "lemon", "energy"])); al = like(o, "aluminium")
    p = mm((0, 10), (20, 9), (24, 0), (26, 0), (33, 10)) + [(r, h - .014)] + mm((27, 118), (26.6, 120), (27.6, 121.4), (26.6, 122.4), (25, 120), (24.5, 116.5), (0, 116.5)); w = 2 * pi * r * .998
    if is_(o, "used"):
        c = clay(.0010).meld(solid.lathe(p[:-2] + mm((0, 118)), seg=72), join=0).swell([(.022, -.013, [(.024, -.022, .066)]), (.018, -.012, [(-.030, -.006, .050)]), (.016, -.010, [(0, .032, .070)])]).draw([(.004, -.003, [(-.02, -.028, .075), (.01, -.034, .058), (.03, -.012, .080)])])
        return put_(put_(g, c.fewer(tris=1100), "Can", [layer(color=own(o, pick(o, ["#c01e24", "#1c58b0", "#1f8a48", "#e07a14"])), rough=.28, metal=.6), layer(color="#c9ccce", rough=.3, metal=1, mask=tex.max(tex.edge(.0015), tex.mark("ends")).step(.3, .6))]), solid.cyl(.0255, .001, seg=28, at=(0, 0, .1185)), "Tin", al)
    put_(g, turned(p, 40), "Tin", al); put_(g, wrapped((w, h - .0245), r + .00015, (0, 0, .0104)), "Label", printed(o, "soda", (w, h - .0245), names, [o["color"]] if o["color"] else None, rough=.24, metal=.55))
    put_(g, plate_(rr(.012, .020, .005), .0009, holes=[rr(.006, .007, .003, cy=.004)]), "Tin", at=(0, .002, .1172)); put_(g, solid.ball(.0022, seg=10, at=(0, 0, .1178)), "Tin")
    if is_(o, "open", "empty"): put_(g, plate_([(.0070 * cos(i * pi / 9), .0090 * sin(i * pi / 9) - .0125) for i in range(18)], .0004), "Hole", [layer(color="#0c0a08", rough=.4, metal=0)], at=(0, 0, .1166))
    return g
def water_bottle(o):
    p = [(0, 5), (18, 4), (24, 0), (30, 6), (32, 14), (32, 30), (30.8, 33), (32, 36), (32, 60), (30.8, 63), (32, 66), (32, 118), (30.8, 121), (32, 124), (32, 140), (28, 166), (15, 188), (12.6, 192), (12.6, 200), (16, 200.5), (16, 202), (12.6, 202.5), (12.6, 210)]; g = new(o); glass(g, "Plastic", "#e6f2f8", .3, .05)
    c = own(o, "#2a78b8"); put_(g, turned(mm(*p) + [(.0112, .210), (.0112, .19), (.0308, .139), (.0308, .015), (0, .0065)], 32), "Plastic"); w = 2 * pi * .0323 * .998
    if is_(o, "new"): g["stuff"]["Water"] = {"glass": 1, "ior": 1.33, "depth": .5, "color": "#d8ecf4", "rough": .02}; put_(g, turned(mm((0, 7), (30.4, 15), (30.4, 139), (27, 164), (0, 164)), 32), "Water")
    put_(g, wrapped((w, .046), .0323, (0, 0, .069)), "Label", printed(o, "water", (w, .046), words(o, pick(o, ["ALPENQUELL", "Fontana", "GLACIER"]), "still spring water", "hill"), [c])); return put_(g, turned(mm((0, 203), (16, 203), (16.4, 204), (16.4, 217), (15.4, 218), (0, 218)), 40), "Cap", [layer(color=c, rough=.35, metal=0)]) if not is_(o, "empty") else g
def milk_bottle(o):
    g = bottled(o, [(34, 6), (38, 0), (41, 3), (41, 118), (36, 138), (22, 172), (19, 186), (19, 204), (22, 206), (22, 214), (19.5, 216)], None, 180, "clear", liquid="#f4f0e4")
    return put_(g, turned(mm((22.6, 208), (22.8, 215), (20, 218), (0, 218.5)), 28), "Foil", [layer(color=own(o, pick(o, ["#c02028", "#c9ccce", "#2a62a8"])), rough=.3, metal=1, height=n("fbm", .006) * .0004)]) if not is_(o, "open", "empty") else g
def keg(o):
    g = new(o); w = like(o, "wood", o["color"], kind="oak"); p = [(.105 + .028 * sin(pi * t / 10.), .012 + .30 * t / 10.) for t in range(11)]; tr = (0, 0, .142); rt = (90, 0, 0)
    put_(g, turned([(0, .022), (.096, .022), (.098, .010)] + p + [(.098, .314), (.096, .302), (0, .302)], 20), "Wood", w, at=(0, .162, .142), rot=rt)
    for z, r in ((.035, .1145), (.085, .1275), (.239, .1275), (.289, .1145)): put_(g, solid.lathe([(r - .002, z - .010), (r + .003, z - .010), (r + .003, z + .010), (r - .002, z + .010), (r - .002, z - .010)], seg=40), "Iron", like(o, "iron"), at=(0, .162, .142), rot=rt)
    for y in (-.09, .09): put_(g, solid.box((.23, .035, .05), bev=.004, at=(0, y, .022)).cut(solid.cyl(.137, .2, seg=48, at=(0, y, .145), rot=(90, 0, 0))), "Wood")
    put_(g, bar([(0, -.140, .066), (0, -.185, .066)], .0075, 14), "Brass", like(o, "brass")); put_(g, bar([(0, -.178, .066), (0, -.186, .050)], .0065, 12), "Brass"); put_(g, bar([(0, -.166, .068), (0, -.166, .088)], .004, 10), "Brass"); put_(g, solid.box((.036, .006, .008), bev=.002, at=(0, -.166, .090)), "Brass")
    if o["label"] != None: put_(g, solid.label((.11, .045)), "Mark", w + printed(o, "stencil", (.11, .045), words(o, "RUM", " "), bare=True), at=(0, -.1405, .150))
    return g
BO = ["new", "open", "empty"]
for name, fn, states in [("wine", wine, BO + ["old"]), ("beer", beer, BO + ["old"]), ("spirits", flask, BO), ("bottle", plain_bottle, BO + ["old"]), ("potion", potion, BO), ("soda", soda, ["new", "open", "used"]), ("water bottle", water_bottle, ["new", "empty"]), ("milk bottle", milk_bottle, BO), ("keg", keg, ["new", "used", "old"])]: kind(name, fn, "drink", states)
for name, fn, states in [("can", can, ["new", "open", "empty", "used", "old"]), ("flat can", flat_can, ["new", "open", "empty", "old"])]: kind(name, fn, "packed", states)
