# ---- bread and what is baked
def crumb(mark="cut"): return layer(color=tex.ramp(n("fbm", .004, rough=.7), ["#d9bd86", "#ecd9ae", "#f2e4c2"]), rough=.9, fill=1, height=n("cells", .0045, seed=2).step(.1, .7) * .0009, mask=tex.mark(mark).step(.4, .6))
def crust(o, dark="#6b3513", mid="#a8632a", pale="#d29a52", flour=0, size=.05):
    s = o["seed"]
    top = tex.mark("top")
    l = [layer(color=tex.ramp((top * .62 + n("fbm", size, rough=.65, warp=.3, seed=s) * .55 - .12).clamp(0, 1), [pale, mid, dark]), rough=top * -.12 + .62, metal=0, height=n("fbm", .006, rough=.72, seed=s) * .0007 + n("cells", .003, seed=s) * .0001),
         layer(color="#3d1c0a", mask=(n("fbm", size * .22, rough=.8, seed=s + 2) * (top * .8 + .2)).step(.50, .74) * .55),
         layer(color=tex.ramp(n("fbm", .004, rough=.7), ["#d8ab66", "#edd09a"]), rough=.85, height=n("fbm", .003, rough=.75) * .0009, mask=tex.mark("slash").step(.25, .6))]
    if flour > 0: l.append(layer(color="#f1e8d8", rough=1, mask=((n("fbm", .03, rough=.6, seed=s + 5) + top * .3 - tex.mark("slash") * .6 - .72 + flour * .3).step(0, .35) * n("fbm", .0022, rough=.85, seed=s + 6).step(.30, .66) * .9)))
    return l
def topped(c, h, from_=.35): return c.mark("top", tex.axis("z").step(h * from_, h * .95), fine=.0018)
def loaf(o, tin=True):
    g = new(o); r = o["rng"]
    if tin:
        c = clay(.0011).meld(solid.box((.20, .098, .07), bev=.016, seg=4, at=(0, 0, .035)), join=0)
        for i in range(3): c = c.ball(((i - 1) * .058, 0, .070), (.046, .055, .040 + .004 * r.random()), join=.014)
        h = .112
    else:
        c = clay(.0013).ball((0, 0, .046), (.098, .094, .056), join=0).ball((.0, 0, .018), (.082, .078, .022), join=.03)
        h = .102
        c = c.draw([(.008, -.0055, [(-.058, -.024, .09), (0, -.030, .102), (.058, -.022, .09)])], mark="slash").draw([(.008, -.0055, [(-.056, .028, .09), (0, .022, .102), (.056, .030, .09)])], mark="slash")
    c = c.strokes((.004, .012), (-.0006, .0007), (.006, .02), n=500, seed=o["seed"])
    if is_(o, "cut", "rotten"): c = c.meld(solid.box((.12, .2, .3), at=(.118, 0, .06)), cut=True, join=0, mark="cut")
    if is_(o, "eaten"): c = bite(bite(c, (.10, -.02, .07), (1, -.1, .3), .026), (.10, .024, .055), (1, .2, .1), .024)
    c = topped(c, h)
    put_(g, c.fewer(tris=1900), "Crust", crust(o, flour=0 if tin else .5) + [crumb(), crumb("bite")] + rot_(o))
    if is_(o, "cut"):
        for i in range(2):
            one = clay(.0011).meld(plate_([(-.046, .004), (.046, .004), (.049, .06), (.053, .076), (.040, .104), (.012, .112), (-.012, .112), (-.040, .104), (-.053, .076), (-.049, .06)], t=.011, bev=.002), join=0)
            put_(g, one.mark("cut", tex.room((-.044, .008, -1), (.044, .104, 1)).step(.001, -.002), fine=.0015).fewer(tris=500), "Slice", crust(o)[:2] + [crumb()], at=(.135 + i * .034, -.075 + .012 * i, .011 * i), rot=(0, 9 * i, 24 + 16 * i))
    return g
def baguette(o):
    c = clay(.0011).limb([(-.27, 0, .026, .012), (-.22, 0, .028, .027), (0, .004, .030, .031), (.22, 0, .028, .027), (.27, 0, .026, .012)])
    for i in range(6): c = c.draw([(.007, -.0045, [(-.235 + i * .08, -.012, .055), (-.195 + i * .08, 0, .06), (-.155 + i * .08, .012, .055)])], mark="slash", taper=.3)
    if is_(o, "eaten", "cut"): c = c.meld(solid.box((.3, .2, .2), at=(.27, 0, 0), rot=(0, 0, 20)), cut=True, join=0, mark="cut") if is_(o, "cut") else bite(bite(c, (.255, -.01, .04), (1, 0, .3), .022), (.245, .014, .03), (1, .3, 0), .018)
    return put_(new(o), topped(c, .06).fewer(tris=1800), "Crust", crust(o, flour=.25) + [crumb(), crumb("bite")] + rot_(o))
def roll(o):
    c = clay(.0009).ball((0, 0, .026), (.044, .042, .030)).ball((0, 0, .010), (.036, .034, .012), join=.012).draw([(.006, -.004, [(-.030, 0, .05), (0, .002, .056), (.030, 0, .05)])], mark="slash")
    if is_(o, "eaten"): c = bite(c, (.04, -.012, .034), (1, -.3, .2), .019)
    return put_(new(o), topped(c, .055).fewer(tris=900), "Crust", crust(o, flour=.3) + [crumb("bite")] + rot_(o))
def croissant(o):
    c = clay(.0008)
    for i in range(9):
        a = (i - 4) * .36; w = [.009, .015, .021, .026, .029, .026, .021, .015, .009][i]
        c = c.ball((.055 * sin(a), .028 - .045 * cos(a), w * .95), (w * .62, w * 1.05, w), rot=(0, 0, degrees(a)), join=.002)
    c = topped(c.strokes((.0012, .003), (-.0004, .0004), (.01, .03), n=500, along=(1, 0, 0), spread=30, seed=o["seed"]), .055, .2)
    if is_(o, "eaten"): c = bite(c, (.056, .034, .018), (1, 0, .4), .021)
    return put_(new(o), c.fewer(tris=1600), "Crust", crust(o, dark="#7a3a12", mid="#c17a30", pale="#e7bd74", size=.02) + [crumb("bite")] + rot_(o))
def pretzel(o):
    pts = m3((0, -45, 11), (28, -40, 11), (46, -12, 11), (38, 20, 11), (14, 26, 11), (-4, 4, 14), (-20, -28, 18)); q = [(-x, y, z + (.006 if y < .01 and abs(x) < .03 else 0)) for x, y, z in pts]
    c = topped(clay(.0008).limb([p + (.0105 if abs(p[1]) > .03 else .0085,) for p in pts]).limb([p + (.0085,) for p in q], join=.002), .026, .3)
    return put_(new(o), c.fewer(tris=1500), "Crust", crust(o, dark="#4c210d", mid="#8a4418", pale="#b9732f", size=.02) + rot_(o))
def doughnut(o):
    ice = own(o, pick(o, ["#d8688a", "#5a2f1a", "#f1e7d4", "#c98a3c"]))
    c = clay(.0008).meld(solid.tube([(.028 * cos(2 * pi * i / 24), .028 * sin(2 * pi * i / 24), .017) for i in range(24)], .0168, seg=16, closed=True), join=0)
    top = clay(.0008).meld(solid.tube([(.028 * cos(2 * pi * i / 24), .028 * sin(2 * pi * i / 24), .0182) for i in range(24)], .0171, seg=16, closed=True), join=0).meld(solid.box((.2, .2, .04), at=(0, 0, 0)), cut=True, join=.004)
    for i in range(11): a = i * .571; top = top.ball((.0445 * cos(a), .0445 * sin(a), .0205 - .003 * (i % 3)), (.006, .006, .008), join=.004)
    if is_(o, "eaten"): c = bite(c, (.046, 0, .018), (1, 0, 0), .021); top = bite(top, (.046, 0, .018), (1, 0, 0), .0215)
    g = put_(new(o), topped(c, .034).fewer(tris=900), "Dough", crust(o, dark="#9a5a22", mid="#c98a42", pale="#e8c486", size=.02) + [crumb("bite")] + rot_(o))
    return put_(g, top.fewer(tris=900), "Icing", [layer(color=ice, rough=.28, metal=0, height=n("fbm", .01) * .0002)] + ([layer(color=c_, rough=.4, height=.0009, mask=n("grit", .0045, seed=40 + i, share=.28).step(.60, .66)) for i, c_ in enumerate(["#f4d23c", "#3c9ad8", "#f6f2ea", "#48b85c"])] if not is_(o, "rotten") else []) + rot_(o))
def muffin(o):
    w = [((.0245 + .0085 * k + (.0012 if i % 2 else 0)) * cos(2 * pi * i / 48), (.0245 + .0085 * k + (.0012 if i % 2 else 0)) * sin(2 * pi * i / 48), .040 * k) for k in (0, 1) for i in range(48)]
    c = clay(.0009).ball((0, 0, .046), (.038, .037, .021)).ball((.008, .004, .056), (.022, .022, .014), join=.01).ball((0, 0, .032), (.030, .030, .02), join=.004).strokes((.003, .009), (-.001, .0012), (.004, .01), n=250, seed=o["seed"])
    if is_(o, "eaten"): c = bite(c, (.034, -.01, .056), (1, -.2, .3), .02)
    c = topped(c, .072, .5)
    g = put_(new(o), c.fewer(tris=1000), "Crust", crust(o, dark="#6a3512", mid="#b87530", pale="#e0b068", size=.02) + [layer(color="#2a1524", rough=.5, height=.0006, mask=n("grit", .009, seed=o["seed"], share=.25).step(.6, .66)), crumb("bite")] + rot_(o))
    return put_(g, solid.loft([w[:48], w[48:]], cap=(True, False)), "Cup", paper(o, own(o, "#e9dcc0")))
def cookie(o):
    c = clay(.0007).ball((0, 0, .006), (.036, .035, .0065)).strokes((.004, .009), (-.0008, .0010), (.004, .01), n=120, seed=o["seed"])
    for i in range(9): a = i * 2.4; c = c.ball((.026 * sqrt((i + .5) / 9.) * cos(a), .026 * sqrt((i + .5) / 9.) * sin(a), .0108), (.0042, .0036, .003), rot=(0, 0, i * 40), join=.0003, mark="chip")
    if is_(o, "eaten"): c = bite(c, (.036, 0, .007), (1, 0, 0), .017)
    return put_(new(o), topped(c, .012, .2).fewer(tris=1100), "Crust", crust(o, dark="#8a5222", mid="#c08a48", pale="#dcb376", size=.02) + [layer(color="#26120a", rough=.35, mask=tex.mark("chip").step(.4, .6)), crumb("bite")] + rot_(o))
def cake(o):
    ice, in_ = own(o, pick(o, ["#f4ece0", "#5a2c18", "#eab6c2"])), "#e2b866"
    c = clay(.0012).meld(solid.cyl(.095, .085, seg=64, at=(0, 0, .044)).bevel(.007, seg=3), join=0)
    for i in range(14): a = 2 * pi * i / 14; c = c.ball((.080 * cos(a), .080 * sin(a), .090), (.0115, .0115, .009), join=.002).ball((.080 * cos(a), .080 * sin(a), .100), .0045, join=.002)
    for i in range(20): a = 2 * pi * i / 20; c = c.ball((.095 * cos(a), .095 * sin(a), .008), (.012, .012, .009), join=.002)
    if is_(o, "eaten", "cut"):
        n_ = 1 if is_(o, "cut") else 4
        for i in range(n_): c = c.meld(plate_([(0, 0), (.2 * cos(.62), -.2 * sin(.62)), (.25, 0), (.2 * cos(.62), .2 * sin(.62))], t=.3, at=(0, 0, -.05), rot=(0, 0, -90 + i * 70)), cut=True, join=0, mark="cut")
    c = c.mark("cream", tex.axis("z").step(.0385, .0395) * tex.axis("z").step(.0475, .0465), fine=.0018)
    g = put_(new(o), c.fewer(tris=3200), "Cake", [layer(color=ice, rough=.42, metal=0, height=n("fbm", .012, rough=.6) * .0005),
        layer(color=tex.ramp(n("fbm", .003, rough=.7), ["#c89040", in_, "#f0d490"]), rough=.95, fill=1, height=n("cells", .003).step(.1, .7) * .0008, mask=tex.mark("cut").step(.4, .6)), layer(color="#f7efe2", rough=.5, height=.0004, fill=1, mask=tex.mark("cut").step(.4, .6) * tex.mark("cream").step(.4, .6))] + rot_(o))
    return put_(g, turned(mm((0, 0), (125, 0), (130, 3), (128, 4), (100, 2), (0, 2)), 48), "Board", [layer(color="#d9d6cf", rough=.35, metal=0)])
def pie(o):
    c = clay(.0011).meld(solid.lathe(mm((0, 4), (88, 4), (108, 34), (112, 38), (106, 42), (0, 46)), seg=72), join=0)
    for i in range(26): a = 2 * pi * i / 26; c = c.ball((.108 * cos(a), .108 * sin(a), .040), (.0095, .012, .0075), rot=(0, 0, degrees(a)), join=.003)
    for i in range(4): c = c.draw([(.008, -.004, [(.022 * cos(i * pi / 2 + .4), .022 * sin(i * pi / 2 + .4), .05), (.060 * cos(i * pi / 2 + .4), .060 * sin(i * pi / 2 + .4), .05)])], mark="slash")
    if is_(o, "cut", "eaten"): c = c.meld(plate_([(0, 0), (.16, -.12), (.2, 0), (.16, .12)], t=.2, at=(0, 0, .008), rot=(0, 0, -90)), cut=True, join=0, mark="cut")
    if is_(o, "eaten"): c = c.meld(plate_([(0, 0), (.16, -.12), (.2, 0), (.16, .12)], t=.2, at=(0, 0, .008), rot=(0, 0, -18)), cut=True, join=0, mark="cut")
    fill = own(o, pick(o, ["#5a1420", "#c98a2c", "#33142a"]))
    g = put_(new(o), topped(c, .05, .5).mark("in", tex.axis("z").step(.010, .012) * tex.axis("z").step(.041, .039), fine=.0018).fewer(tris=2800), "Crust", crust(o, size=.03) + [crumb(), layer(color=tex.ramp(n("cells", .012), [fill, fill, "#1c0c08"]), rough=.22, fill=1, height=n("cells", .012) * -.002, mask=tex.mark("cut").step(.4, .6) * tex.mark("in").step(.4, .6))] + rot_(o))
    return put_(g, turned(mm((0, 0), (90, 0), (114, 36), (118, 36), (118, 34), (92, -1 + 1), (92, 0), (0, 0.6)), 48), "Tin", like(o, "aluminium"))
for name, fn, states in [("loaf", loaf, ["new", "cut", "eaten", "rotten"]), ("round loaf", lambda o: loaf(o, False), ["new", "cut", "eaten", "rotten"]), ("baguette", baguette, ["new", "cut", "eaten", "rotten"]), ("roll", roll, ["new", "eaten", "rotten"]), ("croissant", croissant, ["new", "eaten", "rotten"]),
        ("pretzel", pretzel, ["new", "rotten"]), ("doughnut", doughnut, ["new", "eaten", "rotten"]), ("muffin", muffin, ["new", "eaten", "rotten"]), ("cookie", cookie, ["new", "eaten", "rotten"]), ("cake", cake, ["new", "cut", "eaten", "rotten"]), ("pie", pie, ["new", "cut", "eaten", "rotten"])]: kind(name, fn, "bakery", states)
