# ---- books, papers, what stands on a desk
CLOTHS = ["#6a2420", "#24405e", "#2f4a34", "#5a3a22", "#4a2a4a", "#7a6a3a", "#2a2c30", "#8a3a2a"]
TITLES = ["The Long Tide", "North of Nowhere", "A Field of Crows", "Winter Letters", "The Glass Orchard", "On Bees", "Atlas of Roads", "Bread and Stone", "Salt", "The Ninth Bell", "House of Reeds", "A Small Fire", "The Cartographer", "Night Ferry", "Old Harbours", "The Quiet Year"]
# `between` others only its spine is seen: the paper goes a finger round it, and there is more of the picture for the title.
def book_(o, g, i, at, rot, thick=None, tag="", between=False):
    r = o["rng"]; c = o["color"] if o["color"] != None and i == 0 else CLOTHS[(o["seed"] * 3 + i * 5) % len(CLOTHS)]; w = .135 + .028 * r.random(); h = w * 1.45; t = thick if thick else .016 + .022 * r.random(); b = .0022; m = "Cover%s%d" % (tag, i); old = is_(o, "old", "torn")
    f = .010 if between else w; lp = printed(o, "book" if (i + o["seed"]) % 2 else "jacket", (f * 2 + t, h), words(o, TITLES[(o["seed"] * 3 + i * 5) % len(TITLES)], pick(o, ["E. Marlow", "I. Verrin", "T. Ashdown", "R. Okafor"])), [c] if (i + o["seed"]) % 2 else [], None, .62 if (i + o["seed"]) % 2 else .3, seed=o["seed"] * 7 + i * 5, fold=f / (f + t))
    put_(g, solid.box((w - .006, t - b * 2, h - .008)), "Pages", [layer(color="#d8c49a" if old else "#ece3cb", rough=.95, metal=0, height=n("strokes", .003, stretch=30) * .00012), layer(color="#8a7348", rough=.95, metal=0, mask=(n("fbm", .02, rough=.7) + tex.edge(.004) * .3).step(.45, .8) * (.6 if old else .2))], at=at, rot=rot)
    q = t / 2; R = [(w / 2, -q), (-w / 2 + .001, -q), (-w / 2 - .0035, -q * .5), (-w / 2 - .0045, 0), (-w / 2 - .0035, q * .5), (-w / 2 + .001, q), (w / 2, q)]; In = [(w / 2, q - b), (-w / 2 + .002, q - b), (-w / 2 - .0012, 0), (-w / 2 + .002, -q + b), (w / 2, -q + b)]
    put_(g, solid.sheet(R + In, holes=[], t=h, bev=.0006).move(at=(0, 0, -h / 2)), m, [layer(color=c, rough=.62, metal=0, grain="linen")] + ([layer(color="#b8a888", rough=.9, mask=(tex.edge(.004) + n("fbm", .02, rough=.7) * .4).step(.5, .8) * .8)] if old else []), at=at, rot=rot)
    e = .0004; x1 = -w / 2 + .010 if between else w / 2 - .001; pts = [(x1, -q - e), (-w / 2 + .001, -q - e), (-w / 2 - .0036, -q * .5), (-w / 2 - .0047, 0), (-w / 2 - .0036, q * .5), (-w / 2 + .001, q + e), (x1, q + e)]
    return put_(g, solid.label((f * 2 + t, h - .001), round=[(x, -y) for x, y in pts], closed=False).move(at=(0, 0, -h / 2 + .0005)), m + "Print", lp, at=at, rot=rot)
def book(o):
    t = .028; return book_(o, new(o), 0, (0, 0, t / 2), (-90, 0, -6), t)
def books(o):
    g = new(o); r = o["rng"]; z = 0
    for i in range(4 + o["seed"] % 3): t = .016 + .022 * r.random(); book_(o, g, i, (r.uniform(-.008, .008), r.uniform(-.008, .008), z + t / 2), (-90, 0, r.uniform(-9, 9)), t); z += t
    return g
def book_row(o):
    g = new(o); r = o["rng"]; x = -.15
    for i in range(9): t = .018 + .024 * r.random(); hw = .098; book_(o, g, i, (x + t / 2, 0, .098 + .012), (0, 0, 90), t, between=0 < i and i < 8); x += t + .0006
    return g
def leaf_(o, g, name, kind_, size, z, turn=0, at=(0, 0), curl=.004, names=[], inks=[], base="#efe8d6", back=.0002, seed=0):
    w, h = size; s = o["seed"] + seed; ca, sa = cos(radians(turn)), sin(radians(turn))
    def on(u, v): x, y = (u - .5) * w, (v - .5) * h; k = pow(abs(u - .5) * 2, 3) * (1 if (u > .5) == (s % 2 == 0) else .25) * pow(abs(v - .35), 1.2) * 1.4 + .10 * sin(3 * u + s) * sin(2.4 * v + s); return (at[0] + x * ca - y * sa, at[1] + x * sa + y * ca, z + abs(k) * curl)
    return put_(g, solid.label(size, fn=on, n=(8, 10), back=back), name, printed(o, kind_, size, names, inks, base, .9, seed=s, fold=0))
def paper_look(o): return "#d9c59a" if is_(o, "old") else "#efe9da"
def page(o): return leaf_(o, new(o), "Paper", "page", (.148, .210), .0004, 8, curl=.012, names=words(o), base=paper_look(o))
def papers(o):
    g = new(o); r = o["rng"]; m = 6
    put_(g, solid.box((.206, .290, .012)), "Stack", [layer(color="#e9e2d0", rough=.95, metal=0, height=n("strokes", .0016, stretch=30) * .00012)], at=(0, 0, .006), rot=(0, 0, 2))
    for i in range(m): leaf_(o, g, "Paper%d" % (i % 3), pick(o, ["page", "letter", "receipt", "page"]) if i > 2 else ["page", "letter", "ledger"][i], (.210, .297), .0122 + i * .0006, r.uniform(-11, 11), (r.uniform(-.014, .014), r.uniform(-.014, .014)), .006 + .004 * i, base=paper_look(o), seed=i % 3)
    return g
def letter(o): g = leaf_(o, new(o), "Letter", "letter", (.17, .23), .0004, -6, curl=.020, names=words(o), base=paper_look(o)); return g
def envelope(o):
    g = new(o); put_(g, solid.box((.162, .114, .0022), bev=.0006), "Paper", like(o, "paper", paper_look(o)), at=(0, 0, .0012)); put_(g, solid.label((.162, .114), lie=True), "Envelope", printed(o, "envelope", (.162, .114), words(o), [], paper_look(o), .9), at=(0, 0, .0025))
    return g
def newspaper(o):
    g = new(o); w, h = .29, .19
    def fold_(u, v): x, y = (u - .5) * w, (v - .5) * h; return (x, y, .0128 - .0088 * pow(abs(v - .5) * 2, 10) * (1 if v < .5 else .3) - .006 * pow(abs(u - .5) * 2, 14) + .0016 * sin(4 * u + o["seed"]))
    put_(g, clay(.0018).meld(solid.sheet(rr(w - .006, h - .006, .004), holes=[], t=.0096, bev=.0046, seg=3), join=0).fewer(tris=260), "Sheets", [layer(color="#d2cab4", rough=.95, metal=0, height=n("strokes", .0018, stretch=30) * .0003)], at=(0, 0, .0004)); return put_(g, solid.label((w, h), fn=fold_, n=(10, 12), back=.0002), "Print", printed(o, "news", (w, h), words(o), [], "#c9b88c" if is_(o, "old") else "#dedacb", .95), rot=(0, 0, 0))
def magazine(o):
    g = new(o); w, h = .20, .27
    def on(u, v): return ((u - .5) * w, (v - .5) * h, .0062 + .006 * pow(u, 4) * (1 if is_(o, "old", "used") else .4))
    put_(g, solid.box((w - .002, h - .002, .005), bev=.0012), "Sheets", [layer(color="#e6e2d8", rough=.6, metal=0)], at=(0, 0, .003)); return put_(g, solid.label((w, h), fn=on, n=(8, 2), back=.0002), "Print", printed(o, "cover", (w, h), words(o, pick(o, ["WAVE", "Orbit", "FIELD", "MODE"]), pick(o, ["The winter issue", "Forty new things", "Out on the water"])), [], None, .22))
def map_(o):
    g = new(o); w, h = .42, .30; cols = 4
    def on(u, v): k = u * cols; f = k - int(k); up = f if int(k) % 2 == 0 else 1 - f; j = v * 2; g_ = abs(j - 1); return ((u - .5) * w * .99, (v - .5) * h, .0006 + .011 * up * (.75 + .25 * sin(int(k) + o["seed"])) + .003 * (1 - g_))
    return put_(g, solid.label((w, h), fn=on, n=(24, 8), back=.0002), "Map", printed(o, "map", (w, h), words(o), [], "#d8c69c" if is_(o, "old") else "#ece2c6", .9))
def blueprint_(o):
    g = new(o); w, h = .42, .30
    def on(u, v): e = max(0, (u - .72) / .28); e2 = max(0, (.20 - u) / .20); a = e * 2.6; b = e2 * 2.2; x = (min(max(u, .2), .72) - .5) * w; return (x + .045 * sin(a) - .035 * sin(b), (v - .5) * h, .0008 + .045 * (1 - cos(a)) + .035 * (1 - cos(b)))
    return put_(g, solid.label((w, h), fn=on, n=(28, 2), back=.0002), "Print", printed(o, "blueprint", (w, h), words(o), [], None, .9))
def scroll(o):
    g = new(o); old = [layer(color=tex.ramp(n("fbm", .05, rough=.65, seed=o["seed"]), ["#a88a58", "#cdb380", "#dcc898"]), rough=.95, metal=0), layer(color="#6a4a26", rough=.95, metal=0, mask=(tex.edge(.004) + n("fbm", .02, rough=.7) * .4).step(.55, .9) * .7)]; w = .20
    if not is_(o, "open"):
        pts = [((.004 + .0165 * a / 34) * cos(a * .62), (.004 + .0165 * a / 34) * sin(a * .62)) for a in range(35)]; put_(g, solid.sheet(pts + [(x * (1 - .0011 / hypot2(x, y)), y * (1 - .0011 / hypot2(x, y))) for x, y in pts[::-1]], holes=[], t=w), "Paper", old, at=(-w / 2, 0, .0206), rot=(0, 90, 0))
        c = own(o, "#7a1c18"); put_(g, solid.lathe([(.0202, -.006), (.0214, -.006), (.0214, .006), (.0202, .006), (.0202, -.006)], seg=32), "Ribbon", [layer(color=c, rough=.5, metal=0, grain="silk")], at=(0, 0, .0208), rot=(0, 90, 0)); return put_(g, clay(.0009).ball((0, -.0205, .0225), (.0105, .0030, .0105)).strokes((.002, .003), (-.0005, .0004), (.003, .006), n=30, seed=o["seed"]).fewer(tris=260), "Wax", [layer(color=c, rough=.3, metal=0)])
    L = .26; pr = printed(o, "letter", (w, L), words(o), [], None, .95, bare=True)
    def on(u, v): return ((u - .5) * w, (v - .5) * L, .0010 + .008 * pow(abs(v - .5) * 2, 6))
    put_(g, solid.label((w, L), fn=on, n=(2, 16), back=.0004), "Page", old + pr)
    for q in (1, -1): pts = [((.003 + .0085 * a / 26) * cos(a * .62), (.003 + .0085 * a / 26) * sin(a * .62)) for a in range(27)]; put_(g, solid.sheet(pts + [(x * (1 - .0009 / hypot2(x, y)), y * (1 - .0009 / hypot2(x, y))) for x, y in pts[::-1]], holes=[], t=w), "Paper", old, at=(-w / 2, q * (L / 2 + .003), .0116), rot=(0, 90, 0))
    return g
def hypot2(x, y): return max(.002, pow(x * x + y * y, .5))
def pen(o):
    c = own(o, pick(o, ["#1c2c5a", "#1b1c1e", "#7a1c20", "#1f4a34"])); g = new(o); rt = (0, 90, 12); z = .0062; gold = like(o, "brass")
    put_(g, turned(mm((0, 0), (3.4, .3), (4.6, 4), (5.6, 30), (5.9, 66), (0, 66)), 24), "Body", [layer(color=c, rough=.12, metal=0)], at=(-.07, 0, z), rot=rt); put_(g, turned(mm((0, 65), (6.1, 65), (6.1, 68), (0, 68)), 24), "Gold", gold, at=(-.07, 0, z), rot=rt); put_(g, turned(mm((0, 68), (5.6, 68), (4.3, 104), (4.0, 110), (0, 110)), 24), "Body", at=(-.07, 0, z), rot=rt)
    return put_(put_(g, clay(.0006).limb([(.038, .0229, z, .0038, .0026), (.050, .0255, z - .0005, .0030, .0010), (.0605, .0277, z - .0012, .0006)], up=(0, 0, 1)).fewer(tris=160), "Gold"), solid.box((.036, .0026, .0010), bev=.0004), "Gold", at=(-.044, .0055, z + .0066), rot=(0, 2, 12))
def pencil(o):
    c = own(o, pick(o, ["#e0a81c", "#b8261c", "#2f6a4a"])); L = .175 if is_(o, "new") else .105; hx = [(.0037 * cos(i * pi / 3), .0037 * sin(i * pi / 3)) for i in range(6)]; g = new(o); rt = (0, 90, 10); z = .0034; x0 = -L / 2; at = (x0 * cos(radians(10)), x0 * sin(radians(10)), z)
    put_(g, solid.sheet(hx, holes=[], t=L - .036), "Paint", [layer(color=c, rough=.28, metal=0), layer(color="#c8a070", rough=.8, metal=0, mask=n("fbm", .006, rough=.7, seed=o["seed"]).step(.72, .8) * (0 if is_(o, "new") else 1))], at=turn3(at, 10, .017), rot=rt); put_(g, solid.lathe([(0, L - .019), (.0037, L - .019), (.0009, L - .004), (0, L - .004)], seg=18), "Wood", like(o, "wood", kind="pine"), at=at, rot=rt); put_(g, solid.lathe([(0, L - .004), (.0010, L - .0042), (.0002, L), (0, L)], seg=12), "Lead", [layer(color="#2a2a2c", rough=.45, metal=0)], at=at, rot=rt)
    return put_(put_(g, solid.cyl(.0039, .011, seg=18), "Brass", like(o, "brass"), at=turn3(at, 10, .0125), rot=rt), solid.cyl(.0036, .008, seg=18).bevel(.0012), "Rubber", [layer(color="#c87a78", rough=.9, metal=0)], at=turn3(at, 10, .004), rot=rt)
def turn3(at, a, d): return (at[0] + d * cos(radians(a)), at[1] + d * sin(radians(a)), at[2])
def ink_(o):
    g = new(o); glass(g, "Glass", "#c8d4d0", .06, .04); put_(g, solid.sheet(rr(.052, .052, .008), holes=[rr(.045, .045, .006)], t=.036, bev=.0012), "Glass", at=(0, 0, .002)); put_(g, solid.sheet(rr(.052, .052, .008), holes=[], t=.003), "Glass"); ink = own(o, "#14163a"); put_(g, solid.sheet(rr(.0446, .0446, .006), holes=[], t=.024), "Ink", [layer(color=ink, rough=.05, metal=0)], at=(0, 0, .0032)); put_(g, turned([(.0125, 0), (.026, 0), (.024, .004), (.0145, .008), (.0145, .016), (.0165, .018), (.0165, .021), (.0125, .021), (.0125, 0)], 28), "Glass", at=(0, 0, .037))
    a = clay(.0009).flap([(.012, 0, .092), (.004, 0, .130), (.012, 0, .185), (.040, 0, .245), (.062, 0, .262), (.062, 0, .225), (.050, 0, .170), (.030, 0, .110)], .0012)
    a = a.draw([(.0010, -.00025, [(.016 + .034 * k, q * .0008, .10 + .13 * k), (.008 + .038 * k, q * .0008, .125 + .13 * k)]) for q in (1, -1) for k in [i / 14 for i in range(15)]], taper=.3); put_(g, a.fewer(tris=700), "Feather", [layer(color=tex.ramp(n("fibres", .004), ["#d8d2c2", "#f4f0e6"]), rough=.8, metal=0)]); return put_(g, bar([(0, 0, .010), (.013, 0, .090), (.028, 0, .150), (.060, 0, .258)], .0011, 8, bend=.03), "Quill", [layer(color="#e8dcc0", rough=.4, metal=0)])
def candle_(o):
    g = new(o); r = o["rng"]; H = .16 if is_(o, "new") else .085 if is_(o, "used", "lit") else .03; b = like(o, "brass") if o["seed"] % 2 else like(o, "iron"); put_(g, turned(mm((0, 0), (46, 0), (54, 6), (55, 10), (53, 10), (45, 4), (13, 4), (12, 8), (12, 22), (14, 24), (14, 26), (0, 26)), 40), "Metal", b); put_(g, solid.tube([(.050 + .017 * (1 - cos(a * pi / 6)), 0, .010 + .016 * sin(a * pi / 6)) for a in range(12)], .0030, seg=8, closed=True), "Metal")
    wax = [layer(color=own(o, "#ece2c4"), rough=.35, metal=0)]; c = clay(.0009).meld(solid.cyl(.0110, H, seg=36), at=(0, 0, .020 + H / 2), join=0)
    if not is_(o, "new"):
        c = c.ball((0, 0, .020 + H + .001), (.0085, .0085, .004), cut=True, join=.002)
        for i in range(8): a = r.uniform(0, 2 * pi); L = min(H * .95, r.uniform(.012, .06)); w = r.uniform(.0016, .0028); c = c.limb([(.0102 * cos(a), .0102 * sin(a), .020 + H - .001, w), (.0116 * cos(a), .0116 * sin(a), .020 + H - L * .5, w * .8), (.0118 * cos(a), .0118 * sin(a), .020 + H - L, w * 1.25)], join=.0015)
        c = c.ball((.002, -.001, .0265), (.019, .018, .004), join=.004)
    put_(g, c.fewer(tris=700), "Wax", wax); put_(g, bar([(0, 0, .018 + H), (.0005, 0, .024 + H), (.003, .001, .030 + H)], .0008, 6, bend=.002), "Wick", [layer(color="#1c1714", rough=.95, metal=0)])
    return put_(g, clay(.0008).limb([(.002, 0, .030 + H, .0026), (.001, 0, .037 + H, .0050), (.0008, 0, .050 + H, .0028), (.0005, 0, .062 + H, .0004)], join=.002).fewer(tris=200), "Flame", [layer(color="#ffc860", rough=1, metal=0, glow="#ffb040")]) if is_(o, "lit") else g
def lantern_(o):
    g = new(o); m = like(o, "iron") if o["color"] == None else like(o, "paint", o["color"], under="steel"); glass(g, "Glass", "#f0efe0", .05, .03)
    put_(g, turned(mm((0, 0), (58, 0), (60, 4), (60, 34), (54, 42), (40, 46), (0, 46)), 36), "Metal", m); put_(g, turned(mm((34, 46), (44, 60), (47, 84), (44, 112), (34, 128), (32.5, 128), (42, 111), (45, 84), (42, 61), (32.5, 46), (34, 46)), 32), "Glass"); put_(g, turned(mm((0, 128), (38, 128), (40, 132), (36, 140), (24, 150), (24, 162), (30, 166), (26, 172), (0, 176)), 32), "Metal")
    for q in (1, -1): put_(g, bar([(q * .056, 0, .030), (q * .066, 0, .060), (q * .064, 0, .125), (q * .036, 0, .160)], .0045, 10, bend=.02), "Metal")
    put_(g, bar([(-.066, 0, .110), (-.074, .02, .170), (-.040, .05, .225), (.040, .05, .225), (.074, .02, .170), (.066, 0, .110)], .0017, 8, bend=.03), "Metal"); put_(g, turned(mm((0, 46), (14, 46), (12, 56), (6, 60), (0, 60)), 20), "Brass", like(o, "brass")); put_(g, solid.cyl(.0055, .005, seg=20), "Cap", like(o, "brass"), at=(.048, 0, .042))
    return put_(g, clay(.0008).limb([(0, 0, .062, .0035), (0, 0, .070, .0058), (0, 0, .086, .0030), (0, 0, .098, .0004)], join=.002).fewer(tris=200), "Flame", [layer(color="#ffc860", rough=1, metal=0, glow="#ffb040")]) if not is_(o, "old", "used") else g
def desk_lamp(o):
    c = own(o, pick(o, ["#1f4a3a", "#1b1c1e", "#a8221c", "#d8a01c"])); p = like(o, "paint", c, under="steel"); st = like(o, "steel", kind="polished"); g = new(o); put_(g, turned(mm((0, 0), (78, 0), (80, 4), (76, 16), (30, 22), (12, 28), (0, 28)), 40), "Paint", p, at=(0, .06, 0)); put_(g, bar([(0, .06, .020), (-.05, .06, .22)], .0055, 10), "Steel", st); put_(g, bar([(-.05, .06, .22), (.06, .02, .40)], .0055, 10), "Steel")
    put_(g, solid.cyl(.011, .022, seg=20, rot=(90, 0, 0)).bevel(.002), "Paint", at=(-.05, .06, .22)); put_(g, turned(mm((0, 30), (14, 30), (18, 22), (26, 10), (54, -46), (60, -70), (58.4, -70), (52.5, -46), (24, 9), (0, 14)), 40), "Paint", at=(.075, .010, .375), rot=(28, -14, 0)); b = (28, -14, 0)
    return put_(g, turned(mm((0, 14), (11, 10), (12, -4), (22, -22), (20, -36), (10, -46), (0, -48)), 24), "Bulb", [layer(color="#f6efd8", rough=.25, metal=0, glow="#ffe2a8")] if not is_(o, "off", "old") else [layer(color="#ece8dc", rough=.25, metal=0)], at=(.075, .010, .375), rot=b)
def clock_(o):
    g = new(o); c = own(o, pick(o, ["#1b1c1e", "#6a1c18", "#2a4a5a"])); R = .13; m = like(o, "paint", c, under="steel") if o["seed"] % 2 else like(o, "wood", o["color"], kind="walnut"); rt = (90, 0, 0); z = .15
    put_(g, turned(mm((0, 0), (146, 0), (150, 6), (150, 26), (142, 38), (134, 38), (131, 30), (0, 30)), 56), "Case", m, at=(0, .02, z), rot=rt); put_(g, solid.label((R * 2, R * 2), disc=True), "Face", printed(o, "clock", (R * 2, R * 2), words(o), [], None if not is_(o, "old") else "#d8c8a0", .6), at=(0, -.0106, z - R)); hands_(o, g, R, (0, -.0106, z), rt)
    return dome_(g, R * 1.02, (0, -.0190, z), rt)
def dome_(g, R, at, rot): glass(g, "Glass", "#f4f8f8", .04, .02); return put_(g, turned([(0, .0045), (R * .6, .0035), (R, 0), (R, -.0008), (R * .6, .0027), (0, .0037)], 40), "Glass", at=at, rot=rot)
# Two hands at ten past ten or what the seed says, turned about where they are pinned.
def hands_(o, g, R, at, rot, mat="Hands"):
    h, m = o["seed"] * 7 % 12, o["seed"] * 23 % 60
    for a, L, w, z in ((-30 * h - .5 * m, .50, .045, .0016), (-6 * m, .78, .030, .0026)): put_(g, solid.sheet([(-w * R, -.14 * R), (w * R, -.14 * R), (w * R * .9, L * R * .8), (0, L * R), (-w * R * .9, L * R * .8)], holes=[], t=.0006).move(rot=(0, 0, a)).move(at=(0, 0, z * min(1, R / .04))), mat, [layer(color="#17181a", rough=.35, metal=0)], at=at, rot=rot)
    return put_(g, solid.cyl(R * .055, .0036 * min(1, R / .04), seg=14).move(at=(0, 0, .0018 * min(1, R / .04))), mat, at=at, rot=rot)
def alarm(o):
    g = new(o); c = own(o, pick(o, ["#a8221c", "#2a5a7a", "#1b1c1e", "#7ab0a0"])); p = like(o, "paint", c, under="steel"); st = like(o, "chrome"); z = .062; rt = (90, 0, 0)
    put_(g, turned(mm((0, -26), (38, -24), (47, -14), (50, 0), (50, 22), (48, 26), (43, 26), (42, 21), (0, 21)), 44), "Paint", p, at=(0, 0, z), rot=rt); put_(g, solid.label((.086, .086), disc=True), "Face", printed(o, "clock", (.086, .086), words(o), [], None, .6), at=(0, -.0215, z - .043)); hands_(o, g, .043, (0, -.0215, z), rt); dome_(g, .0425, (0, -.0240, z), rt)
    for q in (1, -1): put_(g, turned(mm((0, 0), (22, 0), (22.5, 2), (20, 10), (12, 16), (0, 18)), 28), "Chrome", st, at=(q * .032, 0, z + .049), rot=(0, q * 30, 0)); put_(g, solid.cyl(.0035, .018, seg=10), "Chrome", at=(q * .029, 0, z + .043), rot=(0, q * 30, 0)); put_(g, bar([(q * .028, 0, z - .036), (q * .041, -.004, .003)], .0042, 10), "Chrome")
    put_(g, bar([(0, 0, z + .046), (0, 0, z + .066)], .0022, 8), "Chrome"); put_(g, solid.box((.020, .007, .009), bev=.002), "Chrome", at=(0, 0, z + .068)); return put_(g, bar([(-.030, 0, z + .070), (-.028, 0, z + .088), (.028, 0, z + .088), (.030, 0, z + .070)], .0021, 8, bend=.012), "Chrome")
def watch(o):
    g = new(o); m = like(o, "brass") if o["seed"] % 2 else like(o, "silver"); z = .0065; put_(g, turned(mm((0, -6), (17, -5), (22.5, -1), (23, 1), (21.5, 4), (19.5, 5.4), (18.6, 3.4), (0, 3.4)), 44), "Metal", m, at=(0, 0, z)); put_(g, solid.label((.037, .037), lie=True, disc=True), "Face", printed(o, "clock", (.037, .037), words(o), [], "#efe6d0", .6), at=(0, 0, z + .0036)); hands_(o, g, .0185, (0, 0, z + .0036), (0, 0, 0)); glass(g, "Glass", "#f4f8f8", .04, .02); put_(g, turned(mm((0, 6.4), (12, 5.9), (18.8, 4.6), (18.8, 4.2), (12, 5.4), (0, 5.8)), 32), "Glass", at=(0, 0, z))
    put_(g, solid.cyl(.0032, .009, seg=16, rot=(90, 0, 0)).bevel(.0007), "Metal", at=(0, .0265, z)); put_(g, solid.tube([(.0062 * cos(a * pi / 8), .034 + .0062 * sin(a * pi / 8), z) for a in range(16)], .0011, seg=7, closed=True), "Metal"); P = [(.0, .040), (.012, .052), (.032, .050), (.046, .034), (.044, .012), (.034, -.006), (.036, -.024), (.050, -.036), (.068, -.034)]; return put_(g, solid.chain([(x, y, .0022) for x, y in P], wire=.0008, length=.0066, seg=5), "Metal")
def hourglass(o):
    g = new(o); w = like(o, "wood", o["color"], kind="mahogany"); glass(g, "Glass", "#eef6f4", .06, .02); prof = mm((6, 6), (24, 8), (30, 22), (28, 40), (14, 58), (4, 66), (3.2, 70), (4, 74), (14, 82), (28, 100), (30, 118), (24, 132), (6, 134)); put_(g, solid.lathe(prof + [(r_ - .0012, z) for r_, z in prof[::-1]] + [prof[0]], seg=32), "Glass")
    for z in (0, .134): put_(g, turned(mm((0, 0), (40, 0), (43, 2), (43, 5), (40, 7), (0, 7)), 40), "Wood", w, at=(0, 0, z - (0 if z == 0 else .001)))
    for i in range(3): a = 2 * pi * i / 3 + .5; put_(g, turned(mm((0, 5), (3.4, 5), (4.8, 20), (3, 32), (5.4, 70), (3, 108), (4.8, 120), (3.4, 135), (0, 135)), 14), "Wood", at=(.0355 * cos(a), .0355 * sin(a), 0))
    s = [layer(color=tex.ramp(n("grit", .0012, share=.9), ["#c8a468", "#e8cc94"]), rough=.95, metal=0)]; put_(g, turned(mm((0, 9.5), (22, 9.5), (28, 22), (26, 27), (12, 38), (0, 43)), 32), "Sand", s); put_(g, turned(mm((0, 74), (3, 75), (12, 83), (22, 93), (12, 90), (0, 86)), 32), "Sand"); return put_(g, solid.cyl(.0005, .036, seg=6), "Sand", at=(0, 0, .058))
def globe_(o):
    g = new(o); b = like(o, "brass"); w = like(o, "wood", o["color"], kind="walnut"); put_(g, turned(mm((0, 0), (62, 0), (66, 5), (62, 14), (30, 20), (14, 28), (10, 44), (12, 48), (0, 50)), 40), "Wood", w); R = .105; c = (0, 0, .175); t = radians(23)
    put_(g, solid.tube([(c[0] + (R + .010) * sin(a) * 1.0, 0, c[2] + (R + .010) * cos(a)) for a in [t + pi * i / 16 for i in range(17)]], .0035, seg=8), "Brass", b); put_(g, bar([(0, 0, .046), (.006, 0, c[2] - R - .010)], .0045, 10), "Brass")
    def ball_(u, v): la, lo = (v - .5) * pi * .985, (u - .5) * 2 * pi; x, y, z = R * cos(la) * sin(lo), -R * cos(la) * cos(lo), R * sin(la); return (c[0] + x * cos(t) + z * sin(t), y, c[2] - x * sin(t) + z * cos(t))
    put_(g, solid.label((2 * pi * R, pi * R), fn=ball_, n=(40, 20)), "Globe", printed(o, "globe", (2 * pi * R, pi * R), words(o), [], None if not is_(o, "old") else "#c8b080", .35)); return put_(put_(g, solid.cyl(.0045, .012, seg=14), "Brass", at=(c[0] + (R + .006) * sin(t), 0, c[2] + (R + .006) * cos(t)), rot=(0, 23, 0)), solid.cyl(.0045, .012, seg=14), "Brass", at=(c[0] - (R + .006) * sin(t), 0, c[2] - (R + .006) * cos(t)), rot=(0, 23, 0))
def compass(o):
    g = new(o); m = like(o, "brass"); put_(g, turned(mm((0, 0), (30, 0), (33, 2), (33, 12), (31, 13.5), (28.5, 13.5), (28, 9), (0, 9)), 44), "Brass", m); put_(g, solid.label((.055, .055), lie=True, disc=True), "Face", printed(o, "compass", (.055, .055), words(o), [], None, .7), at=(0, 0, .0092)); glass(g, "Glass", "#f4f8f8", .04, .02); put_(g, solid.cyl(.0286, .0010, seg=36), "Glass", at=(0, 0, .0124))
    if is_(o, "open", "new"): put_(g, turned(mm((0, 0), (31, 0), (33, 2), (33, 5), (31, 5), (30.5, 2.4), (0, 2.4)), 44), "Brass", at=(0, .0335 + .012, .0135 + .030), rot=(-112, 0, 0)); put_(g, solid.cyl(.0024, .020, seg=12, rot=(0, 90, 0)), "Brass", at=(0, .0350, .0125))
    return put_(g, solid.tube([(.0085 * cos(a * pi / 8), -.042 + .0085 * sin(a * pi / 8), .0030) for a in range(16)], .0014, seg=8, closed=True), "Brass")
def magnifier(o):
    g = new(o); put_(g, solid.lathe(mm((36, 0), (39.5, 0), (40.5, 2), (40.5, 7), (39.5, 9), (36, 9), (36, 0)), seg=48), "Brass", like(o, "brass"), at=(.05, 0, .003)); glass(g, "Glass", "#eef6f8", .05, .01); put_(g, turned(mm((0, .2), (20, 1.4), (36.6, 4), (36.6, 5), (20, 7.6), (0, 8.8)), 40), "Glass", at=(.05, 0, .003)); return put_(put_(g, solid.cyl(.0052, .016, seg=16, rot=(0, 90, 0)), "Brass", at=(.006, 0, .0082)), turned(mm((0, 0), (7, 0), (8, 4), (6, 12), (8, 40), (7.6, 78), (9, 88), (6, 95), (0, 96)), 24), "Handle", like(o, "wood", o["color"], kind="walnut") if o["seed"] % 2 else like(o, "wood", o["color"], kind="mahogany"), at=(-.001, 0, .0085), rot=(0, -90, 0))
def spectacles(o):
    g = new(o); m = [layer(color=own(o, "#1b1512"), rough=.2, metal=0)] if o["seed"] % 2 else like(o, "brass"); glass(g, "Glass", "#f2f8f8", .04, .02); r = .0225 if o["seed"] % 2 == 0 else .024; z = .024
    for q in (1, -1): R = [(q * .0335 + r * 1.06 * cos(a * pi / 14), 0, z + r * .92 * sin(a * pi / 14)) for a in range(28)]; put_(g, solid.tube(R, .0015 if o["seed"] % 2 else .0009, seg=8, closed=True), "Frame", m); put_(g, solid.sheet([(r * 1.04 * cos(a * pi / 14), r * .90 * sin(a * pi / 14)) for a in range(28)], holes=[], t=.0011).move(rot=(90, 0, 0)), "Glass", at=(q * .0335, 0, z)); put_(g, bar([(q * (.0335 + r * 1.05), 0, z + .006), (q * (.0365 + r * 1.06), .004, z + .007), (q * (.0365 + r * 1.06), .100, z + .006), (q * (.0350 + r * 1.06), .138, .0016)], .0013, 8, bend=.006), "Frame")
    return put_(g, bar([(-.0110, 0, z + .004), (0, -.001, z + .0075), (.0110, 0, z + .004)], .0012, 8, bend=.004), "Frame")
def keyboard(o):
    c = own(o, "#1d1e21" if o["seed"] % 2 else "#d8d2c2"); g = new(o); w, d = .44, .135; dark = o["color"] == None and o["seed"] % 2; put_(g, solid.box((w, d, .014), bev=.0035, seg=2), "Case", [layer(color=c, rough=.55, metal=0)], at=(0, 0, .010), rot=(3, 0, 0))
    def key_(kw): return solid.loft([[(x * a, y * a2, z) for x, y in rr(kw, .0165, .0015, 2)] for a, a2, z in ((1, 1, 0), (.86, .82, .0065), (.80, .76, .0070))], cap=(False, True))
    ks = [layer(color="#26282c" if dark else "#ece7da", rough=.5, metal=0), layer(color="#f0ede4", rough=.35, metal=0, mask=n("fbm", .02).step(.6, .9) * .12)]
    for j, row in enumerate([[1] * 15, [1.5] + [1] * 12 + [2.5], [1.8] + [1] * 11 + [2.2], [2.3] + [1] * 10 + [2.7], [1.5, 1.2, 1.2, 6.2, 1.2, 1.2, 1.2, 1.3]]):
        x = -w / 2 + .012; tot = 0
        for k in row: tot += k
        u = (w - .024) / tot
        for k in row: y = .044 - j * .0208; put_(g, key_(k * u - .0014), "Keys", ks, at=(x + k * u / 2, y, .0166 + y * .052), rot=(3, 0, 0)); x += k * u
    return g
def mouse_(o):
    c = own(o, "#1d1e21" if o["seed"] % 2 else "#dcd6c8"); k = clay(.0009).ball((0, 0, .004), (.031, .056, .034), join=0).meld(solid.box((.2, .2, .06), at=(0, 0, -.030)), cut=True, join=.002).draw([(.0012, -.0009, [(0, -.054, .012), (0, -.040, .028), (0, -.012, .038)]), (.0012, -.0009, [(-.034, -.010, .012), (-.02, -.010, .032), (0, -.010, .038), (.02, -.010, .032), (.034, -.010, .012)])], taper=.05)
    g = put_(new(o), k.fewer(tris=700), "Body", [layer(color=c, rough=.42, metal=0)]); put_(g, solid.cyl(.0085, .0075, seg=22, rot=(0, 90, 0)).bevel(.0015), "Wheel", [layer(color="#3a3c40", rough=.8, metal=0)], at=(0, -.032, .0275)); return put_(g, bar([(0, .054, .010), (0, .072, .004), (.02, .095, .0022), (.07, .110, .0022)], .0019, 8, bend=.02), "Wheel")
def laptop(o):
    g = new(o); w, d = .32, .22; al = [layer(color=own(o, "#a9adb1"), rough=.35, metal=.9)] if o["color"] == None else [layer(color=o["color"], rough=.4, metal=.3)]; put_(g, solid.sheet(rr(w, d, .012, 5), holes=[], t=.012, bev=.002, seg=2), "Case", al, at=(0, 0, .002)); dk = [layer(color="#17181a", rough=.6, metal=0)]
    if is_(o, "closed"): put_(g, solid.sheet(rr(w, d, .012, 5), holes=[], t=.007, bev=.002, seg=2), "Case", at=(0, 0, .0145)); return g
    put_(g, solid.label((w - .040, .105), lie=True), "Keys", printed(o, "keys", (w - .040, .105), words(o), [], None, .6), at=(0, .034, .0142)); put_(g, solid.sheet(rr(.10, .062, .004), holes=[], t=.0003), "Pad", [layer(color="#8f9397", rough=.3, metal=.6)], at=(0, -.066, .0140))
    lid = (0, d / 2 - .002, .0150); a = 108; ca, sa = cos(radians(a)), sin(radians(a)); put_(g, solid.sheet(rr(w, d, .012, 5), holes=[], t=.006, bev=.0015, seg=2).move(at=(0, -d / 2, -.006)), "Case", at=lid, rot=(-a, 0, 0)); on = not is_(o, "off", "old")
    return put_(g, solid.label((w - .012, d - .020), fn=lambda u, v: ((u - .5) * (w - .012), d / 2 - .002 - .0064 * sa + (.010 + v * (d - .020)) * -ca, .0150 - .0064 * ca + (.010 + v * (d - .020)) * sa), n=(1, 1)), "Screen", printed(o, "screen", (w - .012, d - .020), words(o), [], None, .12, glow=True) if on else [layer(color="#0c0d10", rough=.08, metal=0)])
def phone_(o):
    g = new(o); put_(g, solid.sheet(rr(.072, .148, .010, 5), holes=[], t=.0078, bev=.0022, seg=3), "Case", [layer(color=own(o, pick(o, ["#1b1c1e", "#c8b8a8", "#4a5a6a"])), rough=.3, metal=.6)]); return put_(g, solid.label((.0665, .1425), lie=True), "Screen", printed(o, "screen", (.0665, .1425), words(o), [], None, .06, glow=True) if is_(o, "on") else [layer(color="#0b0c0f", rough=.05, metal=0), layer(color="#c8ccd0", rough=.4, metal=0, mask=(n("cracks", .024, seed=o["seed"], warp=.004)).step(.07, .03) * (.9 if is_(o, "broken") else 0))], at=(0, 0, .0079))
def dial_phone(o):
    c = own(o, pick(o, ["#17181a", "#8a1c18", "#d8ceb4", "#2f5a4a"])); p = [layer(color=c, rough=.16, metal=0), layer(color="#6a5c48", rough=.8, metal=0, mask=n("fbm", .03, rough=.7).step(.6, .85) * (.5 if is_(o, "old") else .12))]; g = new(o)
    b = clay(.0020).meld(solid.loft([[(x, y + dy, z) for x, y in rr(w, d, r_, 5)] for w, d, r_, dy, z in ((.205, .195, .032, 0, .004), (.202, .192, .034, .001, .016), (.182, .155, .036, .018, .050), (.160, .105, .036, .040, .082), (.150, .090, .034, .045, .092))], cap=(True, True)), join=0)
    for q in (1, -1): b = b.limb([(q * .050, .046, .080, .010), (q * .054, .046, .108, .008)], join=.010).limb([(q * .054, .020, .112, .006), (q * .054, .072, .112, .006)], join=.006)
    put_(g, b.fewer(tris=1500), "Body", p); h = clay(.0014).limb([(-.092, .046, .124, .0125), (-.060, .046, .138, .0105), (0, .046, .144, .0100), (.060, .046, .138, .0105), (.092, .046, .124, .0125)], join=.004)
    for q in (1, -1): h = h.limb([(q * .092, .046, .128, .020), (q * .096, .046, .102, .0275), (q * .097, .046, .096, .0265)], join=.006)
    put_(g, h.fewer(tris=1100), "Body"); at = (0, -.050, .0520); rt = (39, 0, 0); put_(g, turned(mm((0, 0), (47, 0), (47, 4), (0, 4)), 40), "Body", at=at, rot=rt); hole = [[(.031 * cos(radians(60 - 29 * i)) + .0064 * cos(j * pi / 7), .031 * sin(radians(60 - 29 * i)) + .0064 * sin(j * pi / 7)) for j in range(14)] for i in range(10)]
    put_(g, solid.sheet([(.043 * cos(i * pi / 24), .043 * sin(i * pi / 24)) for i in range(48)], holes=hole, t=.0022, bev=.0005).move(at=(0, 0, .0068)), "Dial", like(o, "chrome"), at=at, rot=rt); put_(g, solid.cyl(.0425, .0006, seg=36).move(at=(0, 0, .0045)), "Plate", [layer(color="#efe9da", rough=.4, metal=0)], at=at, rot=rt); put_(g, solid.cyl(.0165, .001, seg=28).move(at=(0, 0, .0095)), "Plate", at=at, rot=rt)
    return put_(g, bar([(-.097, .046, .092), (-.120, .040, .040), (-.128, .010, .008), (-.118, -.030, .006), (-.100, .020, .008)], .0032, 8, bend=.02), "Body")
def radio_(o):
    g = new(o); wood_ = o["color"] == None and o["seed"] % 2; w, d, h = .30, .13, .19; m = like(o, "wood", kind="walnut") if wood_ else [layer(color=own(o, pick(o, ["#c8452c", "#4a8a86", "#e0d3b0"])), rough=.2, metal=0)]; put_(g, solid.sheet(rr(w, h, .024, 6), holes=[], t=d, bev=.006, seg=3), "Case", m, at=(0, d / 2, h / 2 + .008), rot=(90, 0, 0)); f = -d / 2
    put_(g, solid.sheet(rr(.150, .150, .012, 5), holes=[], t=.002, bev=.0008), "Cloth", [layer(color=tex.ramp(n("weave", .0030), ["#5a4426", "#c8a868"]), rough=.95, metal=0, height=n("weave", .0030) * .0008, grain="canvas")], at=(-.060, f - .0001, h / 2 + .008), rot=(90, 0, 0)); cr = like(o, "brass") if wood_ else like(o, "chrome"); [put_(g, solid.box((.146, .0022, .003), bev=.0008), "Trim", cr, at=(-.060, f - .003, h / 2 + .008 + z)) for z in (-.05, -.025, 0, .025, .05)]
    put_(g, solid.label((.092, .062)), "Dial", printed(o, "gauge", (.092, .062), words(o, "FM", "MHz"), [], "#f0dca8", .3), at=(.080, f - .0010, h * .55 + .008)); glass(g, "Glass", "#f8f4e8", .04, .02); put_(g, solid.box((.096, .0012, .066), bev=.0004), "Glass", at=(.080, f - .0028, h * .55 + .039))
    for x in (.054, .106): put_(g, turned(mm((0, 0), (15, 0), (15, 10), (13, 14), (9, 15), (0, 15)), 26), "Knob", [layer(color="#1b1512" if wood_ else "#efe6d0", rough=.25, metal=0)], at=(x, f, .052), rot=(90, 0, 0)); put_(g, solid.cyl(.0065, .002, seg=20, rot=(90, 0, 0)), "Trim", at=(x, f - .0155, .052))
    for x in (-.11, .11):
        for y in (-.04, .04): put_(g, solid.cyl(.010, .009, seg=16), "Knob", at=(x, y, .0045))
    return g
def camera_(o):
    g = new(o); st = like(o, "chrome") if o["color"] == None else like(o, "paint", o["color"], under="steel"); lt = like(o, "leather", "#1c1a19"); put_(g, solid.sheet(rr(.138, .040, .012, 5), holes=[], t=.078, bev=.002, seg=2), "Metal", st); put_(g, solid.sheet(rr(.1392, .0412, .012, 5), holes=[], t=.046), "Leather", lt, at=(0, 0, .014)); put_(g, solid.loft([[(-.030 * a, -.018, z), (.030 * a, -.018, z), (.026 * a, .016, z), (-.026 * a, .016, z)] for a, z in ((1, .078), (.92, .090), (.60, .100))], cap=(True, True)).bevel(.0015), "Metal")
    bk = [layer(color="#161719", rough=.4, metal=0)]; rt = (90, 0, 0); at = (0, -.018, .038); put_(g, turned(mm((0, 0), (31, 0), (31, 8), (29, 9), (29, 18), (30.5, 19), (30.5, 28), (28, 30), (28, 40), (26, 42), (23, 42), (20, 34), (0, 34)), 44), "Black", bk, at=at, rot=rt); [put_(g, solid.lathe(mm((29, z), (30, z), (30, z + 2), (29, z + 2), (29, z)), seg=44), "Metal", at=at, rot=rt) for z in (10, 14)]; put_(g, turned(mm((0, 38.5), (12, 37), (20.5, 34), (0, 33.5)), 32), "Lens", [layer(color="#1a1430", rough=.02, metal=.3)], at=at, rot=rt)
    for x, r_, h in ((-.050, .0100, .008), (.046, .0085, .006), (.028 + .034, .0045, .005)): put_(g, solid.cyl(r_, h, seg=22).bevel(.0009), "Metal", at=(x, 0, .078 + h / 2))
    return put_(g, solid.box((.020, .002, .010), bev=.0008), "Lens", at=(-.045, -.0205, .068))
def typewriter(o):
    g = new(o); c = own(o, pick(o, ["#1b1c1e", "#3a5a5a", "#6a2a24", "#c8bc9c"])); p = like(o, "paint", c, under="steel"); w = .30
    b = clay(.0022).meld(solid.loft([[(x * w / 2, y, z) for y, z in ((-.16, .012), (-.16, .030), (-.075, .050), (-.040, .095), (.060, .110), (.130, .100), (.140, .012))] for x in (-1, 1)], cap=(True, True)), join=0).meld(solid.box((w - .05, .110, .05), at=(0, -.112, .062), rot=(14, 0, 0)), cut=True, join=.004).meld(solid.box((.12, .030, .05), bev=.01, at=(0, -.022, .110)), cut=True, join=.006)
    put_(g, b.fewer(tris=1300), "Paint", p); ch = like(o, "chrome"); bk = [layer(color="#18191b", rough=.5, metal=0)]; k = turned(mm((0, 0), (7.2, 0), (7.6, 1.4), (7.0, 2.8), (0, 2.2)), 16); s = solid.cyl(.0016, .020, seg=6)
    for j in range(4):
        for i in range(10): x = -.115 + i * .0245 + j * .006; y = -.066 - j * .0215; z = .073 - j * .0085; put_(g, k, "Keys", [layer(color="#efe8d4", rough=.3, metal=0), layer(color="#1b1c1e", rough=.4, metal=0, mask=tex.edge(.0016).step(.3, .5))] if o["seed"] % 2 else bk, at=(x, y, z), rot=(6, 0, 0)); put_(g, s, "Chrome", ch, at=(x, y + .002, z - .010))
    put_(g, solid.box((.13, .012, .005), bev=.002), "Keys", at=(0, -.153, .044)); put_(g, solid.cyl(.017, .32, seg=26, rot=(0, 90, 0)).bevel(.001), "Black", bk, at=(0, .072, .126)); [put_(g, solid.cyl(.0135, .014, seg=22, rot=(0, 90, 0)).bevel(.002), "Black", at=(q * .173, .072, .126)) for q in (1, -1)]; put_(g, solid.box((.33, .012, .008), bev=.002), "Chrome", at=(0, .050, .118)); put_(g, bar([(-.160, .066, .132), (-.185, .050, .142), (-.200, .010, .146)], .0028, 8, bend=.01), "Chrome")
    return put_(g, solid.label((.21, .20), fn=lambda u, v: ((u - .5) * .21, .072 - .0176 * cos(min(1.4, v * 5)) + .05 * max(0, v - .28), .126 + .0176 * sin(min(1.4, v * 5)) + max(0, v - .28) * .20), n=(2, 18), back=.0002), "Paper", printed(o, "page", (.21, .20), words(o), [], paper_look(o), .9))
def frame_(o):
    g = new(o); w, h = (.15, .20) if o["seed"] % 2 else (.20, .15); t = -14; m = like(o, "wood", o["color"], kind="walnut") if o["seed"] % 3 else like(o, "brass"); k = .016; f = solid.sheet(rr(w + 2 * k, h + 2 * k, .005), holes=[rr(w, h, .004)], t=.014, bev=.003, seg=2); rt = (90 + t, 0, 0); at = (0, 0, (h / 2 + k) * cos(radians(t)) + .002); put_(g, f, "Frame", m, at=at, rot=rt); put_(g, solid.box((w + .01, h + .01, .003)), "Back", [layer(color="#6a5236", rough=.95, metal=0)], at=at, rot=rt)
    put_(g, solid.label((w, h), lie=True), "Photo", printed(o, "photo", (w, h), words(o), [], None, .3), at=place3(at, t, (0, 0, .0040)), rot=rt); return put_(g, plate_([(-.03, 0), (.03, 0), (.015, h * .75), (-.015, h * .75)], .003), "Back", at=(0, .060, .0), rot=(90 + 16, 0, 0))
def place3(at, t, d): c, s = cos(radians(90 + t)), sin(radians(90 + t)); return (at[0] + d[0], at[1] + d[1] * c - d[2] * s, at[2] + d[1] * s + d[2] * c)
def calendar_(o): g = new(o); return put_(g, solid.label((.24, .34), fn=lambda u, v: ((u - .5) * .24, -.003 - .012 * pow(1 - v, 3) * (.6 + .4 * u), v * .34), n=(4, 8), back=.0003), "Print", printed(o, "calendar", (.24, .34), words(o), [], None, .8))
def folder(o):
    g = new(o); c = own(o, pick(o, ["#c8a468", "#6a8a9a", "#a85a4a"])); p = [layer(color=c, rough=.9, metal=0, height=n("fbm", .004) * .00006), layer(color="#7a6444", rough=.9, metal=0, mask=n("fbm", .05, rough=.7, seed=o["seed"]).step(.6, .85) * .4)]; w, h = .31, .235
    put_(g, solid.sheet(rr(w, h, .006), holes=[], t=.0012), "Card", p); put_(g, solid.sheet(rr(.09, .022, .006), holes=[], t=.0012), "Card", at=(-.09, h / 2 + .006, 0)); r = o["rng"]; [leaf_(o, g, "Paper%d" % i, ["page", "receipt", "ledger"][i], (.297, .210), .0016 + i * .0012, r.uniform(-3, 3), (.012 * r.random(), r.uniform(-.006, .006)), .002, base=paper_look(o), seed=i) for i in range(3)]; put_(g, solid.label((w, h), fn=lambda u, v: ((u - .5) * w, (v - .5) * h - .003, .0062 + .010 * pow(1 - v, 2)), n=(2, 8), back=.0008), "Card")
    return put_(g, solid.label((.075, .018), lie=True), "Tag", printed(o, "plain", (.075, .018), words(o, pick(o, ["BILLS", "CASE 114", "PLANS"])), ["#1b1c1e"], "#efe8d6", .9), at=(-.09, h / 2 + .006, .0014))
def key(o):
    g = new(o); old = o["seed"] % 2 == 0
    if old:
        c = clay(.0007).limb([(-.020, 0, .0036, .0030), (.040, 0, .0036, .0026)], join=0).ball((-.018, 0, .0036), (.0040, .0040, .0040), join=.001).ball((.030, 0, .0036), (.0030, .0036, .0036), join=.001)
        for q in range(12): a, b = 2 * pi * q / 12, 2 * pi * (q + 1) / 12; f = lambda t: (-.034 + (.0135 + .002 * cos(3 * t)) * cos(t), (.0135 + .002 * cos(3 * t)) * sin(t), .0036); c = c.limb([f(a) + (.0024,), f(b) + (.0024,)], join=.0012)
        for x, L in ((.028, .012), (.036, .014)): c = c.meld(solid.box((.0050, L, .0036), at=(x, -L / 2, .0036), bev=.0005), join=.0006)
        return put_(g, c.fewer(tris=700), "Metal", like(o, "iron") if o["color"] == None else like(o, "brass"))
    T = [(.010 + .0036 * i, -.0042 + [0, .0016, .0004, .0020, .0008, .0014, 0][i]) for i in range(7)]
    return put_(put_(put_(g, solid.sheet([(-.004, .0042), (-.004, -.0042)] + T + [(.0345, 0), (.031, .0042)], holes=[], t=.0021, bev=.0003), "Metal", like(o, "brass") if o["seed"] % 3 else like(o, "steel", kind="polished"), at=(.004, 0, .001)), solid.sheet([(-.0135 + .0125 * cos(i * pi / 12), .0125 * sin(i * pi / 12)) for i in range(24)], holes=[[(-.0195 + .0026 * cos(i * pi / 8), .0026 * sin(i * pi / 8)) for i in range(16)]], t=.0024, bev=.0005), "Metal", at=(.004, 0, .0009)), solid.tube([(-.026 + .012 * cos(a * pi / 14), .010 * sin(a * pi / 14) + .004, .0014 + .0026 * (1 if cos(a * pi / 14) > .2 else 0)) for a in range(28)], .0008, seg=7, closed=True), "Ring", like(o, "steel", kind="polished"))
def scissors_(o):
    g = new(o); st = like(o, "steel", kind="polished"); c = own(o, pick(o, ["#1b1c1e", "#b8261c", "#d86a1c"])); hd = [layer(color=c, rough=.4, metal=0)]
    for q in (1, -1):
        rt = (0, 0, q * (9 if is_(o, "open") else 4)); z = .0050 + q * .0008; put_(g, solid.sheet([(-.012, -.006), (.004, -.0065), (.105, -.0004), (.106, .0004), (.060, .0052), (.004, .0066), (-.012, .006)] if q == 1 else [(-.012, -.006), (-.012, .006), (.004, .0065), (.105, .0004), (.106, -.0004), (.060, -.0052), (.004, -.0066)][::-1], holes=[], t=.0015, bev=.0004), "Steel", st, at=(0, 0, z - .0007), rot=rt)
        h = clay(.0009).limb([(-.004, q * -.001, .0050, .0052, .0032), (-.026, q * -.008, .0050, .0050, .0040)], join=.002, up=(0, 0, 1)); E = [(-.050 + .0235 * cos(a * pi / 8), q * -.0175 + .0125 * sin(a * pi / 8), .0050) for a in range(17)]; h = h.limb([p + (.0040,) for p in E], join=.002)
        put_(g, h.fewer(tris=560), "Grip", hd, at=(0, 0, q * .0002), rot=rt)
    return put_(g, solid.cyl(.0036, .0062, seg=18).bevel(.0008), "Steel", at=(0, 0, .0052))
W3 = ["new", "used", "old"]
for name, fn, states in [("book", book, W3), ("books", books, W3), ("book row", book_row, W3), ("page", page, ["new", "old"]), ("papers", papers, ["new", "old"]), ("letter", letter, ["new", "old"]), ("envelope", envelope, ["new", "old"]), ("newspaper", newspaper, ["new", "old"]), ("magazine", magazine, W3), ("map", map_, ["new", "old"]), ("blueprint", blueprint_, ["new", "old"]), ("scroll", scroll, ["new", "open"]), ("pen", pen, ["new"]), ("pencil", pencil, ["new", "used"]), ("quill", ink_, ["new"]), ("candle", candle_, ["new", "lit", "used", "old"]), ("lantern", lantern_, W3), ("desk lamp", desk_lamp, ["new", "off", "old"]), ("clock", clock_, W3), ("alarm clock", alarm, W3), ("pocket watch", watch, W3), ("hourglass", hourglass, ["new"]), ("globe", globe_, W3), ("compass", compass, W3), ("magnifier", magnifier, ["new"]), ("glasses", spectacles, ["new"]),
        ("keyboard", keyboard, ["new"]), ("mouse", mouse_, ["new"]), ("laptop", laptop, ["new", "off", "closed", "old"]), ("phone", phone_, ["new", "on", "broken"]), ("dial phone", dial_phone, W3), ("radio", radio_, W3), ("camera", camera_, W3), ("typewriter", typewriter, W3), ("photo frame", frame_, W3), ("calendar", calendar_, ["new", "old"]), ("folder", folder, ["new", "old"]), ("key", key, W3), ("scissors", scissors_, ["new", "open", "used", "old"])]: kind(name, fn, "desk", states)
