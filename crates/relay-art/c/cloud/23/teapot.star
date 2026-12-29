# A blue and white teapot, painted by hand, that has been knocked about.
a = Asset("SM_Teapot")
RING = [(0, .0050), (.0300, .0050), (.0335, .0015), (.0345, .0002), (.0385, 0), (.0400, .0012), (.0405, .0060)]
BELLY = path.spline([(.0405, .0062, 0), (.0560, .0150, 0), (.0700, .0320, 0), (.0765, .0560, 0), (.0730, .0800, 0), (.0600, .1000, 0), (.0440, .1130, 0), (.0415, .1165, 0)], 60, fair=True)
RIM = [(.0412, .1185), (.0398, .1200), (.0380, .1200), (.0372, .1190), (.0372, .1140), (0, .1140)]
def rad(z):
    for i in range(len(BELLY) - 1):
        p, q = BELLY[i], BELLY[i + 1]
        if p[1] <= z and z <= q[1]:
            return p[0] + (q[0] - p[0]) * (z - p[1]) / (q[1] - p[1])
    return .041
def on(deg, z, o=0):                               # a place on the belly; 0 is the front (-Y), 90 the spout (+X)
    r = rad(z) + o
    t = math.radians(deg)
    return (r * math.sin(t), -r * math.cos(t), z)

body = solid.lathe(RING + [(p[0], p[1]) for p in BELLY[1:]] + RIM, seg=192)
sp = path.spline([(.058, 0, .0400), (.084, 0, .0500), (.1020, 0, .0740), (.1130, 0, .1000), (.1280, 0, .1215)], 40, fair=True)
spout = solid.tube(sp, lambda t: .0205 - .0135 * math.pow(t, .75) + .0012 * math.pow(t, 6), seg=64)
hole = solid.tube(path.spline([(.1080, 0, .0880), (.1130, 0, .1000), (.1280, 0, .1215), (.1330, 0, .1290)], 24), .0052, seg=48)
han = path.spline([(-.0560, 0, .1010), (-.0820, 0, .1120), (-.1080, 0, .1130), (-.1240, 0, .0960), (-.1220, 0, .0720), (-.1060, 0, .0500), (-.0860, 0, .0400), (-.0660, 0, .0370)], 60, fair=True)
handle = solid.sweep([(.0068 * math.cos(math.radians(15 * i)), .0050 * math.sin(math.radians(15 * i))) for i in range(24)], han, scale=lambda t: 1.25 - .5 * math.sin(t * pi) * (1 - .35 * t))
pot = body.blend(spout, handle, r=.007).cut(hole)
pot = pot.cut(solid.box((.03, .03, .03), at=(.1440, 0, .1330), rot=(0, -28, 0)))
pot = pot.worn(.0006).chips(5, .0042, seed=4)
a.add(pot, "Glaze", inside="Glaze")

lid = [(0, .1165), (.0365, .1165), (.0368, .1192), (.0372, .1204), (.0432, .1204), (.0442, .1212), (.0440, .1224)]
dome = path.spline([(.0438, .1226, 0), (.0380, .1262, 0), (.0260, .1318, 0), (.0130, .1356, 0), (.0062, .1375, 0), (.0048, .1400, 0), (.0056, .1425, 0), (.0098, .1462, 0), (.0112, .1505, 0), (.0085, .1552, 0), (.0025, .1580, 0), (0, .1583, 0)], 60, fair=True)
cover = solid.lathe(lid + [(p[0], p[1]) for p in dome], seg=128).worn(.0005).chips(4, .0048, seed=9)
a.add(cover, "Glaze")

# ---- the painting: cobalt under the glaze, a wash inside a drawn line
n = tex.noise
def most(fields):                                  # the most of many, by halves
    for _ in range(12):
        if len(fields) == 1: break
        fields = [tex.max(fields[i], fields[i + 1]) if i + 1 < len(fields) else fields[i] for i in range(0, len(fields), 2)]
    return fields[0]
def pod(w, k):                                     # half widths up a petal, widest at k of its height
    r = [(w * math.pow(math.sin(pi * math.pow(i / 14, k)), .85), -1 + 2 * i / 14) for i in range(1, 14)]
    return [(0, -1)] + r + [(0, 1)] + [(-x, y) for x, y in reversed(r)]
petal = pod(.46, 1.25)
fern = pod(.40, .8)
wash, line = [], []
def mark(at, size, shape, up):
    wash.append(tex.stamp(at, size * 2, shape, up))
    line.append(tex.stamp(at, size * 2, shape, up) * tex.stamp(at, size * 1.62, shape, up).invert())
def spot(deg, z, dx, dz):                          # dx metres to the right along the belly, dz up
    return on(deg + math.degrees(dx / rad(z)), z + dz)
def flower(deg, z, r, k):
    c = on(deg, z)
    for ring, count, s in ((.68, k, .34), (.34, k - 3, .26)):
        for i in range(count):
            t = 2 * pi * (i + .5 * (count % 2)) / count
            p = spot(deg, z, r * ring * math.cos(t), r * ring * math.sin(t))
            mark(p, r * s, petal, vec.sub(p, c))
    line.append(tex.stamp(c, r * .26, "disc"))
stems = []
for side in (0, 180):
    flower(side + 2, .062, .0230, 11)
    flower(side - 38, .072, .0125, 8)
    flower(side + 40, .050, .0135, 8)
    for pts in ([(-20, .056), (-30, .050), (-44, .052), (-52, .060)], [(22, .068), (32, .076), (44, .076), (54, .068)], [(-14, .044), (-26, .034), (-40, .036), (-50, .042)], [(14, .082), (22, .090), (34, .092)], [(-12, .083), (-22, .090), (-36, .089)], [(16, .044), (22, .036), (34, .032), (46, .036)]):
        way = path.spline([on(side + d, z) for d, z in pts], 14)
        stems.append(tex.line(way, "off").step(.0009, .0005))
        for i in (3, 6, 9, 12):
            p, q = way[i], way[i + 1]
            g = vec.norm(vec.sub(q, p))
            s = 1 if i % 2 else -1
            nn = vec.norm((p[0], p[1], 0))
            w = vec.mul(vec.cross(nn, g), s)
            d = vec.norm(vec.add(vec.mul(g, .8), w))
            mark(vec.add(p, vec.mul(d, .0050)), .0052, fern, d)
for i in range(24):                                # a border of hanging petals round the shoulder, another over the foot
    p = on(i * 15, .1020)
    mark(p, .0052, petal, vec.sub(on(i * 15, .0980), on(i * 15, .1040)))
for i in range(30):
    p = on(i * 12, .0195)
    mark(p, .0050, petal, vec.sub(on(i * 12, .0230), on(i * 12, .0170)))
for i in range(16):
    t = 2 * pi * i / 16
    mark((.0290 * math.cos(t), .0290 * math.sin(t), .1308), .0062, petal, (math.cos(t), math.sin(t), -.35))
z = tex.axis("z")
far = tex.axis("x") * tex.axis("x") + tex.axis("y") * tex.axis("y")  # from the middle, squared: a ring must not run out on spout and handle
def band(at, wide):
    r = (rad(at) if at < .1165 else .045) + .0015
    return (z - at).step(-wide / 2 - .0002, -wide / 2) * (z - at).step(wide / 2 + .0002, wide / 2) * far.step((r + .001) * (r + .001), r * r)
rings = [band(.1085, .0014), band(.1105, .0006), band(.0128, .0012), band(.0272, .0006), band(.0966, .0005), band(.1215, .0014), band(.1262, .0007), band(.1384, .0010)]
whole = tex.mark("broken").step(.25, .1)
hand = n("fbm", .004, rough=.7, seed=5) * .5 + n("smooth", .012, seed=6) * .5   # how full the brush was
cobalt = [
    tex.layer(color=tex.ramp(hand, ["#5f7fc0", "#89a3d4", "#a9bfe0"]), mask=most(wash) * whole * (.55 + .4 * hand)),
    tex.layer(color=tex.ramp(hand, ["#142a6a", "#1f3c8a", "#3c5da8"]), mask=tex.max(most(line), most(stems)) * whole * (.75 + .25 * hand)),
    tex.layer(color=tex.ramp(hand, ["#142a6a", "#1f3c8a", "#3c5da8"]), mask=most(rings) * whole * (.7 + .3 * hand)),
]
craze = n("cracks", .011, rough=.55, seed=3).step(.955, .985) * n("fbm", .05, seed=9).step(.42, .62) * whole
dice = Rng("crack")                               # a hairline from the rim, tea in it
split = []
split2 = []
for i in range(34):
    split.append(on(24 + .5 * i + dice.uniform(-1.3, 1.3), .1182 - .0018 * i))
for i in range(16):
    split2.append(on(31 + 1.5 * i + dice.uniform(-1.3, 1.3), .0925 - .0014 * i))
hair = tex.max(tex.line(split, "off").step(.00034, .0001), tex.line(split2, "off").step(.00026, .00005))
seep = tex.line(split, "off").step(.0035, 0) * n("fbm", .008, seed=21).step(.35, .7) * .35
tea = tex.layer(color="#a98757", mask=(tex.cavity(.004) * .5 + craze * .55) * n("fbm", .03, seed=11).step(.25, .6))
a.texture({"Glaze": tex.like("porcelain", color="#ece9df", wear=.35, dirt=.3, age=.35).add(*(cobalt + [tea, tex.layer(color="#a98757", mask=seep), tex.layer(color="#5a3f22", rough=.6, height=-.00008, mask=hair)]))}, size=2048)
a.done(tris=60000)
render("teapot", of="SM_Teapot", light="product", floor="#6f6a63", size=760, camera=[{"name": "a", "turn": 12, "tilt": 16}, {"name": "b", "turn": 60, "tilt": 28}, {"name": "c", "turn": 215, "tilt": 12}, {"name": "d", "on": [.03, -.07, .07], "near": .05, "turn": 20, "tilt": 10}])
