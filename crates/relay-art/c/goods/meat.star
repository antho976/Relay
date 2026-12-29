# ---- meat, fish and what is cooked
def roasted(o, cols=("#5a240c", "#8f4516", "#c07a2c"), shine=.32):
    s = o["seed"]
    return [layer(color=tex.ramp((n("fbm", .035, rough=.65, warp=.4, seed=s) * .7 + tex.mark("top") * .35 + tex.ao(.02) * -.2 + .1).clamp(0, 1), list(cols)[::-1]), rough=shine, metal=0, height=n("fbm", .005, rough=.75, seed=s) * .0005), layer(color="#2c1208", rough=.5, mask=(n("fbm", .012, rough=.8, seed=s + 1) + tex.edge(.004) * .3).step(.62, .8) * .7)]
def raw(cols=("#7a141a", "#a8262a", "#c4504a"), fat=.5): return [layer(color=tex.ramp(n("fibres", .02, rough=.7), list(cols)), rough=.28, metal=0, height=n("fibres", .004) * .0002), layer(color="#ecd8c4", rough=.4, mask=n("veins", .035, rough=.7, warp=.7).step(.90, .98) * fat)]
MEATY = lambda mark: flesh(mark, ["#b8885a", "#d8b48a", "#e6cba4"], rough=.45, high=.0008)
def bone(c, pts, r): return c.limb([p + (r,) for p in pts], join=.004, mark="bone")
BONE = lambda: layer(color=tex.ramp(n("fbm", .008), ["#d9c9a4", "#efe6cc"]), rough=.5, fill=1, mask=tex.mark("bone").step(.45, .6))
def chicken(o):
    c = clay(.0014).ball((0, .004, .060), (.062, .085, .052)).ball((0, -.052, .064), (.046, .040, .042), join=.03).ball((.026, .02, .086), (.030, .056, .024), join=.02).ball((-.026, .02, .086), (.030, .056, .024), join=.02)
    for q in (1, -1): c = c.limb([(q * .040, -.030, .055, .026), (q * .062, -.052, .058, .030), (q * .056, -.092, .062, .017), (q * .046, -.120, .066, .0095)], join=.010); c = bone(c, [(q * .046, -.116, .066), (q * .040, -.140, .068)], .0055).ball((q * .043, -.142, .068), .0085, join=.003, mark="bone").ball((q * .035, -.142, .070), .0075, join=.003, mark="bone").limb([(q * .056, .050, .070, .014), (q * .078, .020, .050, .012), (q * .070, .052, .040, .008)], join=.008)
    if is_(o, "eaten"): c = bite(bite(bite(c, (.03, .01, .108), (.2, 0, 1), .036), (.055, .045, .085), (1, .4, .4), .03), (.0, -.03, .108), (0, -.2, 1), .028)
    c = c.strokes((.003, .008), (-.0005, .0006), (.006, .012), n=500, seed=o["seed"])
    return put_(new(o), topped(c, .115).fewer(tris=2600), "Roast", roasted(o) + [MEATY("bite"), BONE()] + rot_(o))
def drumstick(o):
    c = clay(.0010).limb([(-.045, 0, .026, .017), (-.018, 0, .027, .0265), (.012, 0, .024, .019), (.034, 0, .021, .0095)]); c = bone(c, [(.030, 0, .021), (.062, 0, .020)], .0050).ball((.064, .005, .020), .0078, join=.003, mark="bone").ball((.064, -.005, .020), .0078, join=.003, mark="bone")
    if is_(o, "eaten"): c = bone(bite(bite(c, (-.030, -.012, .046), (-.3, -.4, 1), .021), (-.004, -.012, .044), (.2, -.5, 1), .017), [(-.040, 0, .026), (.03, 0, .021)], .0055)
    return put_(new(o), topped(c, .05).fewer(tris=1400), "Roast", roasted(o) + [MEATY("bite"), BONE()] + rot_(o))
def ham(o):
    c = clay(.0018).ball((-.030, 0, .078), (.095, .078, .076)).ball((.045, 0, .066), (.070, .056, .056), join=.04).limb([(.09, 0, .060, .036), (.132, 0, .056, .022)], join=.03); c = bone(c, [(.12, 0, .056), (.175, 0, .056)], .0105).ball((.178, .009, .056), .0145, join=.006, mark="bone").ball((.178, -.009, .056), .0145, join=.006, mark="bone")
    if is_(o, "cut", "eaten"): c = c.meld(solid.box((.2, .3, .3), at=(-.160, 0, .1), rot=(0, 8, 0)), cut=True, join=0, mark="cut").limb([(-.0615, 0, .080, .011), (-.030, 0, .078, .011)], join=.0005, mark="bone")
    s = o["seed"]
    for i in range(-4, 5):
        for q in (1, -1): c = c.draw([(.0045, -.0018, [(-.02 + i * .024 + q * t * .022, t * .036, .165 - abs(t) * .03) for t in (-1.6, -.8, 0, .8, 1.6)])], mark="score")
    g = put_(new(o), topped(c, .15).fewer(tris=2600), "Roast", [layer(color=tex.ramp((n("fbm", .05, rough=.6, seed=s) * .8 + tex.mark("top") * .3 - .05).clamp(0, 1), ["#d08a4a", "#a84c22", "#7a2814"]), rough=.26, metal=0), layer(color="#5a1c0c", mask=tex.mark("score").step(.2, .8) * .8),
        layer(color=tex.ramp(n("fibres", .018, rough=.7), ["#b8545a", "#cf7a78", "#dc9a92"]), rough=.3, fill=1, height=n("fbm", .006) * .0004, mask=tex.mark("cut").step(.4, .6)), layer(color="#f0dcc8", rough=.35, mask=(tex.mark("cut") * tex.edge(.009)).step(.25, .5)), BONE()] + rot_(o))
    if is_(o, "cut"):
        for i in range(2): put_(g, solid.cyl(.058, .005, seg=28).bevel(.0015), "Slice", [layer(color=tex.ramp(n("fbm", .02, rough=.7), ["#c0626a", "#da918a"]), rough=.3), layer(color="#eed8c2", rough=.35, mask=tex.edge(.006).step(.15, .4))], at=(-.165 - .02 * i, .012 * i - .02, .003 + .006 * i), rot=(3 * i, -4 * i, 0))
    return g
def steak(o):
    cooked = is_(o, "cooked", "eaten"); c = clay(.0011).flap(m3((-70, -30, 13), (-40, -52, 13), (10, -48, 13), (52, -36, 13), (74, -4, 13), (58, 30, 13), (16, 38, 13), (-20, 24, 13), (-52, 34, 13), (-78, 6, 13)), .020)
    c = c.limb(m3((-72, -27, 13, 5, 9), (-42, -49, 13, 6, 10), (10, -46, 13, 6, 10), (52, -34, 13, 5, 9), (72, -8, 13, 3, 6)), join=.004, up=(0, 0, 1), mark="fat"); c = bone(c, m3((-60, 26, 13), (-30, 4, 13), (-8, -2, 13)), .0085)
    if cooked: c = c.draw([(.0050, -.0008, [(-.075 + i * .024, -.045, .024), (-.045 + i * .024, .035, .024)]) for i in range(5)], taper=.1, mark="grill")
    if is_(o, "eaten"): c = c.meld(solid.box((.2, .2, .2), at=(.13, 0, 0), rot=(0, 0, -14)), cut=True, join=0, mark="cut")
    top = [layer(color=tex.ramp(n("fbm", .02, rough=.7, seed=o["seed"]), ["#3a180c", "#6a3218", "#8c4c26"]), rough=.36, metal=0, height=n("fbm", .004) * .0006), layer(color="#160a06", rough=.6, mask=tex.mark("grill").step(.2, .6) * .9)] if cooked else raw()
    return put_(new(o), c.fewer(tris=1300), "Meat", top + [layer(color="#d9a868" if cooked else "#f0e2cc", rough=.4, mask=tex.mark("fat").step(.4, .6)), flesh("cut", ["#a8404a", "#c86a62"], rough=.3), BONE()] + rot_(o))
def sausages(o, many=3):
    g = new(o); raw_ = not is_(o, "cooked", "eaten"); cols = ["#b0645a", "#c88274", "#d8a08e"] if raw_ else ["#c0783a", "#8a4218", "#5a230c"]
    for i in range(many):
        y = (i - (many - 1) / 2.) * .031; w = .006 * sin(i * 2.1); c = clay(.0009).limb([(-.062, y + w, .014, .008), (-.050, y + w, .014, .0135), (0, y - w, .014, .0142), (.050, y + w, .014, .0135), (.062, y + w, .014, .008)]).limb([(-.064, y + w, .014, .003), (-.071, y + w, .015, .0042)], join=.002).limb([(.064, y + w, .014, .003), (.071, y + w, .015, .0042)], join=.002)
        if is_(o, "eaten") and i == 0: c = c.meld(solid.box((.1, .1, .1), at=(.066, 0, 0), rot=(0, 0, 14)), cut=True, join=0, mark="cut")
        put_(g, c.fewer(tris=600), "Skin", [layer(color=tex.ramp(n("fbm", .022, rough=.65, seed=o["seed"]), cols), rough=.22, metal=0), layer(color="#efe0d0" if raw_ else "#2a1006", mask=n("spots" if raw_ else "fbm", .006 if raw_ else .012, share=.5, seed=4).step(.6, .85) * .5), flesh("cut", ["#a86a4a", "#cf9a78"], rough=.6)] + rot_(o))
    return g
def bacon(o):
    g = new(o)
    for i in range(3):
        y = (i - 1) * .040; w = [(-.085 + .17 * k / 12., .0055 + .0035 * sin(k * 1.35 + i * 2)) for k in range(13)]
        put_(g, solid.loft([[(x, y - .016 + .002 * sin(k + i), z), (x, y + .016 + .002 * sin(k * 1.3 + i), z), (x, y + .016 + .002 * sin(k * 1.3 + i), z + .0022), (x, y - .016 + .002 * sin(k + i), z + .0022)] for k, (x, z) in enumerate(w)]), "Bacon", [layer(color=tex.ramp(n("fbm", .016, rough=.6, stretch=(5, 1, 1), warp=.2, seed=o["seed"]).step(.32, .62), ["#e8c39a", "#c8705a", "#8c2c22"] if not is_(o, "cooked") else ["#d89a58", "#8c3a1c", "#4c1a0c"]), rough=.25, metal=0)] + rot_(o))
    return g
def fish(o):
    col = own(o, pick(o, ["#5a7486", "#4a6a4c", "#a8683c"])); s = o["seed"]; bones = is_(o, "eaten")
    c = clay(.0010).limb([(-.135, 0, .030, .006, .010), (-.115, 0, .030, .014, .022), (-.075, 0, .030, .019, .034), (-.01, 0, .030, .021, .040), (.06, 0, .030, .014, .026), (.115, 0, .030, .0055, .0105)][:3 if bones else 6], up=(0, 0, 1))
    for q in (1, -1): c = c.ball((-.112, q * .0155, .036), .0052, join=.0006, mark="eye").ball((-.112, q * .0188, .036), .0026, join=.0002, mark="pupil").swell([(.006, .0014, [(-.088, q * .02, .056), (-.080, q * .022, .036), (-.092, q * .018, .012)], (-.1, q * .02, .034))], mark="gill").flap([(-.066, q * .020, .028), (-.040, q * .034, .032), (-.032, q * .035, .020), (-.044, q * .031, .010), (-.064, q * .020, .018)], .0012, join=.002, mark="fin")
    if bones:
        c = c.limb([(-.08, 0, .030, .0035), (.02, 0, .030, .0028), (.115, 0, .030, .0022)], join=.001, mark="bone")
        for i in range(9): x = -.055 + i * .0165; h = .032 * (1 - i / 11.); c = c.limb([(x, 0, .030, .0018), (x + .010, 0, .030 + h, .0009)], join=.001, mark="bone").limb([(x, 0, .030, .0018), (x + .010, 0, .030 - h * .85, .0009)], join=.001, mark="bone")
    else: c = c.flap([(-.050, 0, .066), (-.028, 0, .092), (.020, 0, .080), (.050, 0, .058), (.02, 0, .060)], .0014, join=.003, mark="fin").flap([(.030, 0, .008), (.052, 0, -.004), (.070, 0, .014), (.05, 0, .016)], .0014, join=.003, mark="fin")
    c = c.flap([(.108, 0, .030), (.158, 0, .070), (.146, 0, .034), (.156, 0, -.008)], .0014, join=.003, mark="fin").draw([(.003, -.002, [(-.138, .004, .026), (-.128, .010, .025)]), (.003, -.002, [(-.138, -.004, .026), (-.128, -.010, .025)])])
    c = c.mark("back", tex.axis("z").step(.018, .050), fine=.002)
    return put_(new(o), c.fewer(tris=2200), "Fish", [layer(color=tex.ramp((tex.mark("back") + n("fbm", .02, seed=s) * .3 - .12).clamp(0, 1), ["#e6e4da", "#bcc4c0", col, "#2a3a3c"]), rough=.18, metal=.25, height=n("cells", .0050, seed=2).step(.0, .8) * .0005), layer(color="#2b3436", metal=0, mask=(n("spots", .008, share=.35, seed=s) * tex.mark("back")).step(.35, .6) * .7), layer(color=tex.ramp(n("ridge", .006), [col, "#d0c8a8"]), rough=.35, metal=0, mask=tex.mark("fin").step(.4, .6) * .8), layer(color="#e2c964", rough=.08, metal=0, mask=tex.mark("eye").step(.5, .7)), layer(color="#0a0a0c", rough=.05, metal=0, mask=tex.mark("pupil").step(.5, .7)), BONE()] + rot_(o), at=(0, -.030, .0235), rot=(-90, 0, 0))
def cheese(o, wheel=False):
    holes = o["seed"] % 2 == 0; col = own(o, pick(o, ["#e8b53c", "#e2a02a", "#eed27a"])); rind = pick(o, ["#a8371c", "#b8862c", "#4a3020"])
    c = clay(.0014).meld(solid.cyl(.11 if wheel else .135, .072, seg=72, at=(0, 0, .036)).bevel(.008, seg=3), join=0)
    if not wheel: c = c.meld(solid.box((.4, .2, .3), at=(.0, .1, .04)).move(rot=(0, 0, 17)), cut=True, join=0, mark="cut").meld(solid.box((.4, .2, .3), at=(.0, -.1, .04)).move(rot=(0, 0, -17)), cut=True, join=0, mark="cut")
    elif is_(o, "cut", "eaten"): c = c.meld(plate_([(0, 0), (.2, -.13), (.2, .13)], .3, at=(0, 0, -.03), rot=(0, 0, -90)), cut=True, join=0, mark="cut")
    r = o["rng"]
    if holes: 
        for i in range(12 if not wheel else 7):
            x = .035 + .085 * r.random(); z = .012 + .048 * r.random(); q = 1 if i % 2 else -1; a = radians(17) * q if not wheel else radians(-90 + 33 * q); c = c.ball((x * cos(a), x * sin(a), z), .0045 + .007 * r.random(), cut=True, join=.0006, mark="cut")
    if is_(o, "eaten") and not wheel: c = bite(c, (.022, 0, .066), (-.7, 0, .7), .022)
    g = put_(new(o), c.fewer(tris=1500), "Cheese", [layer(color=tex.ramp(n("fbm", .02, rough=.6, seed=o["seed"]), [rind, rind, "#d8a868" if rind != "#4a3020" else "#6a4a34"]), rough=.55, metal=0, height=n("fbm", .006) * .0004)] + [layer(color=tex.ramp(n("fbm", .03, rough=.6), [col, col, "#f6e4a4"]), rough=.38, fill=1, height=n("fbm", .010) * .0004, mask=tex.max(tex.mark("cut"), tex.mark("bite")).step(.4, .6))] + rot_(o), at=(-.070, 0, 0) if not wheel else (0, 0, 0))
    return g
def butter(o):
    g = put_(new(o), solid.box((.17, .085, .010), bev=.004, seg=3, at=(0, 0, .005)), "Dish", like(o, "porcelain", "#e8ebe8"))
    c = clay(.0009).meld(solid.box((.100 if not is_(o, "new") else .122, .058, .042), bev=.002, at=(.0 if is_(o, "new") else -.011, 0, .031)), join=0)
    if not is_(o, "new"): c = c.ball((.034, -.02, .056), (.018, .05, .010), cut=True, join=.001)
    return put_(g, c.fewer(tris=400), "Butter", [layer(color=tex.ramp(n("fbm", .03, seed=o["seed"]), ["#eccb5c", "#f4dd86"]), rough=.3, metal=0, height=n("fbm", .006) * .0003)] + rot_(o))
def egg_(r=.0215, col="#d8a878", at=(0, 0, 0), rot=(0, 0, 0)): return solid.lathe([(r * sin(t * pi / 14) * (1 - .10 * cos(t * pi / 14) * -1), r * 1.30 - r * 1.30 * cos(t * pi / 14) * (1.0 if t < 7 else 1.10)) for t in range(15)], seg=20, at=at, rot=rot)
def shell(o, col): return [layer(color=tex.ramp(n("fbm", .02, seed=o["seed"]), [col, col, "#f0dcc4"]), rough=.55, metal=0, height=n("spots", .0012, share=.5) * -.00005), layer(color="#8a5a34", mask=n("spots", .003, share=.12, seed=3).step(.5, .8) * .5)]
def egg(o):
    col = own(o, pick(o, ["#d49a68", "#efe6d8", "#c08050"])); g = new(o)
    if is_(o, "broken"):
        top = clay(.0006).meld(egg_(), join=0).ball((0, 0, .027), (.0200, .0200, .0262), cut=True, join=0, mark="in")
        cut_ = plate_([(.030 * cos(i * pi / 9) * (1 if i % 2 else .72), .030 * sin(i * pi / 9) * (1 if i % 2 else .72)) for i in range(18)], .05)
        put_(g, top.meld(solid.box((.1, .1, .05), at=(0, 0, .055)), cut=True, join=0).fewer(tris=600), "Shell", shell(o, col) + [layer(color="#f4ede2", rough=.35, mask=tex.mark("in").step(.4, .6))])
        put_(g, clay(.0007).flap([((.036 + .008 * sin(i * 2.2)) * cos(i * pi / 6) + .050, (.034 + .006 * sin(i * 1.7)) * sin(i * pi / 6), .0012) for i in range(12)], .0022).fewer(tris=300), "White", [layer(color="#ece4c8", rough=.05, metal=0)])
        return put_(g, clay(.0006).ball((.052, 0, .0052), (.0165, .0160, .0082)).fewer(tris=250), "Yolk", [layer(color=tex.ramp(n("fbm", .02), ["#d8860e", "#eea41c"]), rough=.08, metal=0)])
    return put_(g, egg_(rot=(0, 78, 0), at=(-.026, 0, .0215)), "Shell", shell(o, col) + rot_(o))
def eggs(o):
    g = new(o); col = own(o, "#8f8f88"); box = [layer(color=tex.ramp(n("fbm", .006, rough=.8), ["#7f8078", col, "#a5a59c"]), rough=.95, metal=0, height=n("fbm", .0022, rough=.8) * .0006)]
    c = clay(.0014).meld(solid.box((.150, .100, .040), bev=.008, seg=3, at=(0, 0, .021)), join=0)
    for i in range(6): c = c.ball(((i % 3 - 1) * .047, (i // 3 - .5) * .047, .040), (.0225, .0225, .032), cut=True, join=.002)
    for i in range(2): c = c.limb([((i - .5) * .047, 0, .018, .012), ((i - .5) * .047, 0, .048, .005)], join=.004)
    put_(g, c.fewer(tris=1400), "Pulp", box)
    for i in range(6 if is_(o, "new") else 3 if is_(o, "used") else 6): k = [0, 4, 2, 5, 1, 3][i]; put_(g, egg_(), "Shell", shell(o, "#d49a68") + rot_(o), at=((k % 3 - 1) * .047, (k // 3 - .5) * .047, .012), rot=(3 * (k % 2), 4 * (k % 3), 0))
    lid = clay(.0014).meld(solid.box((.150, .100, .036), bev=.012, seg=3), join=0).meld(solid.box((.140, .090, .036), bev=.010, seg=3, at=(0, 0, -.005)), cut=True, join=0)
    for i in range(6): lid = lid.ball(((i % 3 - 1) * .047, (i // 3 - .5) * .047, .012), (.020, .020, .010), join=.006)
    put_(g, lid.fewer(tris=1000), "Pulp", box, at=(0, .085, .078), rot=(-108, 0, 0))
    return put_(g, solid.label((.10, .03)), "Label", printed(o, "plain", (.10, .03), words(o, "FRESH EGGS", "six, large"), ["#2a5a34", "#e8d8a0"]), at=(0, -.0503, .008))
def burger(o):
    g = new(o)
    def part(c, tris, mat, paint):
        if is_(o, "eaten"): c = bite(c, (.056, -.018, .034), (1, -.4, 0), .030)
        put_(g, c.fewer(tris=tris), mat, paint)
    bun = crust(o, dark="#8a4214", mid="#c07a30", pale="#e6bd7c", size=.02)
    part(clay(.0010).ball((0, 0, .010), (.051, .051, .0105)).meld(solid.box((.2, .2, .02), at=(0, 0, .026)), cut=True, join=.001), 400, "Bun", bun + [crumb("bite")] + rot_(o))
    part(clay(.0010).ball((0, 0, .024), (.052, .052, .0095)).strokes((.003, .008), (-.0015, .0012), (.004, .01), n=260, seed=3), 700, "Patty", [layer(color=tex.ramp(n("fbm", .008, rough=.75), ["#2a120a", "#54281a", "#74402a"]), rough=.45, metal=0), flesh("bite", ["#7a4434", "#a06a54"], rough=.5)] + rot_(o))
    put_(g, clay(.0010).flap([(-.050, -.050, .0315), (.0, -.056, .0335), (.050, -.050, .0275), (.056, 0, .0335), (.050, .050, .0285), (0, .056, .0335), (-.050, .050, .0285), (-.056, 0, .0335)], .0028).fewer(tris=300), "Cheese", [layer(color=own(o, "#e8a01c"), rough=.3, metal=0)] + rot_(o))
    put_(g, clay(.0008).flap([((.055 + .005 * sin(i * 2.6)) * cos(2 * pi * i / 26), (.055 + .005 * sin(i * 2.6)) * sin(2 * pi * i / 26), .0385 + .004 * sin(i * 2.1)) for i in range(26)], .0018).fewer(tris=700), "Salad", [layer(color=tex.ramp(n("fbm", .02, rough=.6), ["#4c7a24", "#7fae3c", "#c2d884"]), rough=.35, metal=0)] + rot_(o))
    put_(g, solid.cyl(.043, .006, seg=28, at=(0, -.006, .0435)).bevel(.002), "Tomato", [layer(color=tex.ramp(n("fbm", .012), ["#b8241a", "#d8503a"]), rough=.15, metal=0)] + rot_(o))
    top = clay(.0010).ball((0, 0, .049), (.053, .053, .031)).meld(solid.box((.2, .2, .06), at=(0, 0, .0175)), cut=True, join=.001)
    if is_(o, "eaten"): top = bite(top, (.054, -.018, .056), (1, -.4, 0), .030)
    seeds = [layer(color="#f2e4bc", rough=.5, height=.0009, mask=(n("grit", .0075, share=.35, seed=o["seed"]).step(.58, .64) * tex.mark("top")).step(.5, .8))]
    return put_(g, topped(top, .08, .6).fewer(tris=700), "BunTop", bun + seeds + [crumb("bite")] + rot_(o))
def pizza(o):
    c = clay(.0014).meld(solid.cyl(.148, .010, seg=64, at=(0, 0, .006)), join=0).limb([(.143 * cos(2 * pi * i / 30), .143 * sin(2 * pi * i / 30), .011, .0105 + .0015 * sin(i * 2.3)) for i in range(31)], join=.004, mark="rim")
    r = o["rng"]; s = o["seed"]
    for i in range(11): a = i * 2.399; q = .118 * sqrt((i + .6) / 11.); c = c.ball((q * cos(a), q * sin(a), .0125), (.0185, .0185, .0022), join=.0004, mark="salami")
    for i in range(14): a = i * 2.399 + 1.1; q = .125 * sqrt((i + .3) / 14.); c = c.limb([(q * cos(a) - .006 * cos(i), q * sin(a) - .006 * sin(i), .013, .0026), (q * cos(a), q * sin(a), .0145, .0030), (q * cos(a) + .006 * cos(i + .8), q * sin(a) + .006 * sin(i + .8), .013, .0024)], join=.0003, mark="green")
    if is_(o, "cut", "eaten"):
        for i in range(1 if is_(o, "cut") else 4): c = c.meld(plate_([(0, 0), (.3 * cos(pi / 8), -.3 * sin(pi / 8)), (.3 * cos(pi / 8), .3 * sin(pi / 8))], .1, at=(0, 0, -.02), rot=(0, 0, -90 + 45 * i)), cut=True, join=0, mark="cut")
    if is_(o, "slice"): c = c.keep(plate_([(0, 0), (.3 * cos(pi / 8), -.3 * sin(pi / 8)), (.3 * cos(pi / 8), .3 * sin(pi / 8))], .1, at=(0, 0, -.02), rot=(0, 0, -90)))
    c = c.mark("top", tex.axis("z").step(.009, .012), fine=.003)
    return put_(new(o), c.fewer(tris=3600), "Pizza", [layer(color=tex.ramp(n("fbm", .02, rough=.7, seed=s), ["#c98a44", "#e6bd7c", "#f0d6a4"]), rough=.7, metal=0), layer(color=tex.ramp(n("fbm", .030, rough=.6, warp=.5, seed=s), ["#a8280e", "#c8481c", "#e8a83c", "#f0c868", "#f6dc94"]), rough=.26, height=n("fbm", .012, rough=.6, seed=s) * .0016, mask=(tex.mark("top") * (tex.mark("rim") * -1 + 1)).step(.4, .7)), layer(color="#5a280c", mask=(tex.mark("rim") * n("fbm", .012, rough=.75, seed=s + 1)).step(.5, .72) * .8),
        layer(color=tex.ramp(n("spots", .004, share=.5), ["#8c1c14", "#a8322a", "#d88a70"]), rough=.25, fill=.6, mask=tex.mark("salami").step(.35, .6)), layer(color="#3f6a1e", rough=.3, mask=tex.mark("green").step(.35, .6)), crumb()] + rot_(o), at=(0, .07, 0) if is_(o, "slice") else (0, 0, 0))
def sandwich(o):
    g = new(o); tri = [(-.055, -.045), (.055, -.045), (-.055, .055)]
    def lay(z, t, grow, mat, paint, wob=0):
        k = 1 + grow; s_ = clay(.0010).meld(plate_([(x * k, y * k) for x, y in tri], t, at=(0, 0, z)), join=0)
        if wob: s_ = s_.strokes((.008, .016), (-.0012, .0018), (.01, .02), n=60, seed=int(z * 1e5))
        if is_(o, "eaten"): s_ = bite(s_, (.044, -.036, .025), (1, -.6, 0), .026)
        put_(g, s_.fewer(tris=360), mat, paint)
    bread = [layer(color=tex.ramp(n("fbm", .004, rough=.7), ["#e0c690", "#f0e0b8", "#f6ebcc"]), rough=.9, metal=0, height=n("cells", .0045).step(.1, .7) * .0006), layer(color="#a8622a", rough=.7, mask=tex.edge(.003).step(.4, .7) * .6)] + rot_(o)
    lay(0, .012, 0, "Bread", bread); lay(.0125, .003, .05, "Salad", [layer(color=tex.ramp(n("fbm", .02), ["#5c8a2c", "#9cc05a"]), rough=.35, metal=0)] + rot_(o), 1); lay(.016, .003, .02, "Ham", [layer(color=tex.ramp(n("fbm", .02, rough=.6), ["#cf7a78", "#e2a49a"]), rough=.3, metal=0)] + rot_(o), 1); lay(.0195, .003, .04, "Cheese", [layer(color="#e8b43c", rough=.35, metal=0)] + rot_(o)); lay(.023, .012, 0, "Bread", bread)
    return g
def hotdog(o):
    c = clay(.0010)
    for q in (1, -1): c = c.limb([(-.078, q * .017, .018, .012), (-.055, q * .018, .021, .0185), (.055, q * .018, .021, .0185), (.078, q * .017, .018, .012)], join=.004)
    c = c.limb([(-.07, 0, .012, .016), (.07, 0, .012, .016)], join=.01)
    g = put_(new(o), topped(c, .04).fewer(tris=1000), "Bun", crust(o, dark="#9a5420", mid="#cb8a3c", pale="#ecca8c", size=.02) + rot_(o)); w = [(x * .001, .005 * sin(x * .19), .047 - .00001 * abs(x)) for x in range(-66, 70, 6)]
    put_(g, clay(.0009).limb([(-.088, 0, .036, .008), (-.078, 0, .036, .0135), (.078, 0, .036, .0135), (.088, 0, .036, .008)]).fewer(tris=500), "Sausage", [layer(color=tex.ramp(n("fbm", .02), ["#8a3216", "#b04c24"]), rough=.2, metal=0)] + rot_(o))
    return put_(g, bar([(x, y, .0495) for x, y, z in w], .0028, 8), "Mustard", [layer(color=own(o, "#dca018"), rough=.2, metal=0)])
def fries(o):
    g = new(o); r = o["rng"]; col = own(o, "#c2261e")
    p = [(-.040, -.012), (.040, -.012), (.040, .012), (-.040, .012)]; q = [(-.050, -.020), (.050, -.020), (.050, .020), (-.050, .020)]
    put_(g, solid.loft([[(x, y, 0) for x, y in p], [(x, y, .085 + (.02 if y > 0 else -.012 * (1 - abs(x) / .05))) for x, y in q]], cap=(True, False)).thicken(.0008), "Box", [layer(color=col, rough=.45, metal=0)])
    put_(g, solid.label((.06, .05), fn=lambda u, v: ((u - .5) * .062, -.0135 - .0062 * (.25 + v * .55), .018 + v * .05), n=(1, 1)), "Label", printed(o, "sign", (.06, .05), words(o, "potato"), ["#f6d24a"], paper=col))
    for i in range(24 if not is_(o, "eaten") else 7):
        x = -.040 + .080 * ((i * 7) % 24) / 23.; y = -.011 + .022 * ((i * 5) % 3) / 2.; L = .085 + .035 * r.random()
        put_(g, solid.box((.0085, .0085, L), bev=.0011, at=(0, 0, L / 2)), "Fry", [layer(color=tex.ramp((n("fbm", .02, seed=o["seed"]) * .8 + tex.edge(.0014) * .3).clamp(0, 1), ["#f0cc6a", "#e2ac3c", "#b8742a"]), rough=.5, metal=0, height=n("fbm", .004) * .0003)] + rot_(o), at=(x * .8, y * .7, .012 + .02 * r.random()), rot=(degrees(y * 3) * -1 + r.uniform(-5, 5), degrees(x * 4), 30 * i))
    return g
for name, fn, states in [("roast chicken", chicken, ["new", "eaten", "rotten"]), ("drumstick", drumstick, ["new", "eaten", "rotten"]), ("ham", ham, ["new", "cut", "rotten"]), ("steak", steak, ["new", "cooked", "eaten", "rotten"]), ("sausages", sausages, ["new", "cooked", "eaten", "rotten"]), ("bacon", bacon, ["new", "cooked", "rotten"]), ("fish", fish, ["new", "eaten", "rotten"]),
        ("cheese", cheese, ["new", "eaten", "rotten"]), ("cheese wheel", lambda o: cheese(o, True), ["new", "cut", "rotten"]), ("butter", butter, ["new", "used", "rotten"]), ("egg", egg, ["new", "broken", "rotten"]), ("eggs", eggs, ["new", "used", "rotten"]), ("burger", burger, ["new", "eaten", "rotten"]), ("pizza", pizza, ["new", "cut", "slice", "eaten", "rotten"]),
        ("sandwich", sandwich, ["new", "eaten", "rotten"]), ("hot dog", hotdog, ["new", "rotten"]), ("fries", fries, ["new", "eaten", "rotten"])]: kind(name, fn, "meat", states)
