# A typewriter whose keys are teeth
R = Rng("teeth")
a = Asset("SM_ToothTypewriter")

def tooth(kind, seed):
    # crown up, roots down, some 14 mm wide; kind 0 molar, 1 incisor, 2 canine
    c = solid.clay(fine=.0005)
    if kind == 0:
        c = c.ball((0, 0, 0), (.0068, .0062, .0058))
        for (x, y) in [(-1, -1), (1, -1), (-1, 1), (1, 1)]:
            c = c.ball((x * .0034, y * .0030, .0034), (.0034, .0032, .0034), join=.0022)
            c = c.limb([(x * .003, y * .0026, -.002, .0032), (x * .0040, y * .0030, -.008, .0021), (x * .0036, y * .0026, -.0135, .0008)], join=.003)
        c = c.draw([(.0011, -.0008, [(-.0052, 0, .006), (0, .0004, .005), (.0052, 0, .006)]), (.0011, -.0008, [(0, -.0050, .006), (.0004, 0, .005), (0, .0050, .006)])])
    elif kind == 1:
        c = c.limb([(0, 0, -.004, .0046, .0040), (0, 0, .002, .0060, .0034), (0, .0006, .0068, .0062, .0016)], join=.002)
        c = c.limb([(0, 0, -.002, .0042), (.0004, 0, -.009, .0028), (0, 0, -.0145, .0010)], join=.003)
    else:
        c = c.limb([(0, 0, -.003, .0050), (0, 0, .002, .0054), (0, -.0006, .0068, .0026), (0, -.0010, .0094, .0009)], join=.002)
        c = c.limb([(0, 0, -.002, .0045), (0, .0004, -.009, .0030), (.0006, 0, -.016, .0010)], join=.003)
    return c.swell([(.004, .0005, [(R.uniform(-.004, .004), -.005, 0)]), (.003, -.0004, [(.005, R.uniform(-.003, .003), .001)])]).fewer(tris=900)

# body: a black iron shell, front low, back high, by its side outline
side = path.spline([(-.150, .028, 0), (-.152, .050, 0), (-.140, .062, 0), (-.060, .086, 0), (-.030, .108, 0), (.030, .140, 0), (.075, .146, 0), (.120, .140, 0), (.138, .110, 0), (.140, .040, 0)], 60)
out = [(p[0], p[1]) for p in side] + [(.140, .016), (-.150, .016)]
shell = solid.sheet(out, [], .300, at=(-.150, 0, 0), rot=(90, 0, 90))
well = solid.box((.244, .142, .2), at=(0, -.110, .128), rot=(20, 0, 0), bev=.012, seg=4)
basket = solid.cyl(.078, .2, seg=72, at=(0, .042, .150)).move(scale=(1.25, 1, 1), at=(0, 0, 0))
shell = shell.bevel(.007, seg=3).cut(well).cut(basket).bevel(.0015, seg=2, sharp=50)
a.add(shell, "Iron")
for (x, y) in [(-.125, -.125), (.125, -.125), (-.125, .115), (.125, .115)]:
    a.lathe([(0, 0), (.014, 0), (.015, .004), (.012, .016), (0, .016)], "Rubber", at=(x, y, 0), seg=40)

# gum: the key well's floor, pink and wet, a socket under each tooth
gum = solid.clay()
rows = [(10, -.055, .0660), (10, -.081, .0565), (9, -.107, .0470), (8, -.133, .0375)]
place = []
for (r, (n, y, z)) in enumerate(rows):
    for k in range(n):
        x = (k - (n - 1) / 2) * .0232 + (.004 if r % 2 else -.004)
        place.append((x, y, z + .0105, r))
g = solid.box((.242, .104, .016), at=(0, -.094, .0480), rot=(20, 0, 0), bev=.006, seg=3).dense(.004)
g = solid.clay(fine=.0011).meld(g, join=0)
for (x, y, z, r) in place:
    g = g.ball((x, y, z - .0065), (.0105, .0100, .0072), join=.006)
g = g.strokes((.0011, .003), (-.0004, .0005), (.003, .008), along=(1, 0, 0), spread=70, seed=3)
a.add(g, "Gum")
KINDS = [[tooth(0, 1), tooth(0, 2), tooth(0, 3)], [tooth(1, 4), tooth(1, 5)], [tooth(2, 6), tooth(2, 7)]]
LET = ["1234567890", "QWERTYUIOP", "ASDFGHJKL", "ZXCVBNM,"]
i = 0
for (r, (n, y, z)) in enumerate(rows):
    for k in range(n):
        (x, y0, z0, rr0) = place[i]
        edge = abs(k - (n - 1) / 2) / (n / 2)
        kind = 0 if edge > .55 else (2 if edge > .3 else 1)
        t = KINDS[kind][i % len(KINDS[kind])]
        gold = i in (7, 22)
        a.add(t, "Gold" if gold else ("Tooth" if i not in (13, 29) else "Bad"), at=(x, y0, z0 + .003), rot=(20 + R.uniform(-4, 4), R.uniform(-5, 5), R.uniform(-9, 9)))
        i += 1
# the space bar: one long bone
bone = solid.clay().limb([(-.066, 0, 0, .0062), (0, 0, .0012, .0052), (.066, 0, 0, .0062)]).ball((-.072, -.0045, 0), .0066, join=.004).ball((-.072, .0045, 0), .0066, join=.004).ball((.072, -.0045, 0), .0066, join=.004).ball((.072, .0045, 0), .0066, join=.004)
a.add(bone, "Tooth", at=(0, -.158, .046))
for s in (-1, 1):
    a.tube([(s * .045, -.158, .042), (s * .045, -.146, .034)], .0022, "Steel", seg=12)

# type basket: a fan of bars, each a finger bone with a tooth's head
for k in range(31):
    t = 200 + k * 140 / 30
    d = (cos(radians(t)), sin(radians(t)))
    p0, p1 = (d[0] * .088, .042 + d[1] * .070, .104), (d[0] * .030, .046 + d[1] * .022, .100)
    a.tube([p0, vec.add(vec.lerp(p0, p1, .5), (0, 0, .003)), p1], lambda u: .0013 + .0006 * abs(u - .5), "Steel", seg=8)
    a.box((.0026, .0050, .0046), at=p1, mat="Steel", bev=.0004, rot=(0, 0, t - 90))
a.add(solid.cyl(.074, .006, seg=72, at=(0, .042, .092)).move(scale=(1.22, 1, 1)), "Iron")

# carriage: platen, rails, knobs that are knuckles, a sheet of paper
CZ, CY = .172, .088
a.add(solid.cyl(.0165, .300, rot=(0, 90, 0), seg=64).bevel(.001), "Rubber", at=(0, CY, CZ))
for s in (-1, 1):
    a.add(solid.sheet(rr(.070, .040, .012), [], .006, rot=(90, 0, 90), at=(-.003, 0, 0)).bevel(.001), "Steel", at=(s * .156, CY + .006, CZ - .004))
    a.add(solid.cyl(.0145, .018, rot=(0, 90, 0), seg=48).bevel(.002).grooves(every=.004, axis="x", w=.0012, deep=.0008), "Bakelite", at=(s * .172, CY, CZ))
a.box((.330, .012, .008), at=(0, CY + .030, CZ - .026), mat="Steel", bev=.001)
a.box((.330, .012, .008), at=(0, CY - .022, CZ - .032), mat="Steel", bev=.001)
paper = solid.surface(lambda u, v: ((u - .5) * .21 + 0, CY + .0170 * cos(radians(200 - v * 150)) if v < .5 else CY + .0170 * cos(radians(125)) - (v - .5) * -.05, (CZ + .0170 * sin(radians(200 - v * 150))) if v < .5 else CZ + .0170 * sin(radians(125)) + (v - .5) * .24), nu=8, nv=40).thicken(.0003)
a.add(paper, "Paper")
# return lever: a rib
a.tube(path.spline([(-.160, CY - .01, CZ + .012), (-.185, CY - .05, CZ + .022), (-.196, CY - .095, CZ + .020), (-.190, CY - .125, CZ + .010)], 24), lambda t: .0040 - .0018 * t, "Tooth", seg=14)
# ribbon spools
for s in (-1, 1):
    a.add(solid.lathe([(0, 0), (.026, 0), (.027, .001), (.026, .002), (.010, .002), (.010, .009), (.026, .009), (.027, .010), (.026, .011), (.006, .011), (.005, .016), (0, .016)], seg=64), "Steel", at=(s * .118, .070, .1465))
    a.add(solid.cyl(.019, .0066, seg=64), "Ribbon", at=(s * .118, .070, .1521))
a.tube(path.spline([(-.099, .070, .152), (-.05, .064, .160), (0, .066, .168), (.05, .064, .160), (.099, .070, .152)], 30), .0016, "Ribbon", seg=6)
# name in gold
a.add(solid.text("MOLAR No. 32", size=.0125, t=.0008, font="serif", align="centre"), "Gold", at=(0, .1405, .128), rot=(90, 0, 180))
a.add(solid.text("Molar", size=.013, t=.0008, font="serif", align="centre"), "Gold", at=(0, -.1515, .0335), rot=(90, 0, 0))
a.texture({"Iron": tex.like("lacquer", color="#14120f", wear=.45, dirt=.5), "Rubber": tex.like("rubber", dirt=.3),
    "Gum": [tex.layer(color=tex.ramp(tex.noise("fbm", .02, rough=.7, warp=.3), ["#8e3a3c", "#c4686a", "#d98a86"]), rough=.28, height=tex.noise("fbm", .004, rough=.7) * .00015), tex.layer(color="#6d2022", mask=tex.cavity(.004) * .8)],
    "Tooth": tex.like("bone", color="#e6dcc0", wear=.3, dirt=.55, age=.5), "Bad": tex.like("bone", color="#a08a55", wear=.2, dirt=.9, age=.9), "Gold": tex.like("gold", wear=.3, dirt=.3),
    "Steel": tex.like("steel", wear=.5, dirt=.5, rust=.12), "Bakelite": tex.like("plastic", color="#1b1310", wear=.4), "Paper": tex.like("paper", color="#e9e2cf", dirt=.3), "Ribbon": tex.like("cloth", color="#17151a")}, size=2048)
a.done(tris=110000)
render("typewriter", of="SM_ToothTypewriter", light="product", floor="#7d7a75", size=(1000, 800), camera=[{"name": "whole", "turn": 24, "tilt": 26}, {"name": "near", "turn": 12, "tilt": 36, "on": (.03, -.09, .06), "near": .075}])
