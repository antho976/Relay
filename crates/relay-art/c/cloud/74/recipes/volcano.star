# 35. A volcano no bigger than a stool, with a rim of moss.
n = tex.noise
def hgt(r):
    k = [(0, .33), (.05, .335), (.075, .40), (.095, .435), (.115, .425), (.16, .33), (.23, .20), (.31, .10), (.40, .03), (.46, 0)]
    for (a, p), (b, q) in zip(k, k[1:]):
        if r <= b: return p + (q - p) * (r - a) / (b - a)
    return 0
prof = [(0, -.02), (.46, -.02)] + [(r / 100.0, hgt(r / 100.0)) for r in range(46, -1, -2)]
cone = solid.lathe(prof, seg=96).remesh(.008)
q = tex.noise("ridge", .16, rough=.6, seed=3, warp=.3)
cone = cone.push((n("fbm", .18, rough=.65, seed=2) - .5) * .05 + (q - .5) * .022)
gul = solid.clay(fine=.003).meld(cone, join=0)
for i in range(13):
    a = i * 27.7
    pts = []
    for j in range(6):
        r = .125 + j * .062
        b = radians(a + 7 * sin(j * 1.7 + i))
        pts.append((r * cos(b), r * sin(b), hgt(r) + .02))
    gul = gul.draw([(.020, -.013, pts)], taper=.4)
for i, a in enumerate([200, 262, 330]):
    pts = []
    for j in range(8):
        r = .085 + j * .040
        b = radians(a + 10 * sin(j * 1.1 + i))
        pts.append((r * cos(b), r * sin(b), hgt(r) + .006 - .0006 * j, .013 + .0028 * j, .008))
    gul = gul.limb(pts, up=(0, 0, 1), join=.01, mark="lava")
off = tex.line([(0, 0, 0), (0, 0, 1)], "off")
rim = tex.axis("z").step(.33, .40) * off.step(.080, .098) * n("fbm", .05, seed=8).step(.30, .45)
moss = gul.tufts((.004, .009), (.003, .006), (.010, .022), n=2400, spread=80, lift=.8, where=rim, spare="lava", mark="moss", seed=2)
a = Asset("SM_StoolVolcano")
a.add(moss, "Rock")
a.add(solid.cyl(.072, .012, at=(0, 0, .365), seg=64).remesh(.004).push((n("ridge", .04) - .4) * .008), "Lava")
crust = n("cells", .035, seed=4, warp=.3)
hot = n("cracks", .035, seed=4, warp=.3).step(.22, .06)
a.texture({"Rock": [tex.layer(color=tex.ramp(n("fbm", .12, rough=.7) * .6 + n("fbm", .010, rough=.75, seed=5) * .5 - .05, ["#211d1c", "#3d3532", "#6a5a50"]), rough=.9, height=n("fbm", .006, rough=.7) * .0008),
        tex.layer(color="#8a7a66", rough=1, mask=tex.facing((0, 0, 1)).step(.8, 1) * n("fbm", .05, seed=9).step(.45, .7) * .6),
        tex.layer(color="#17110f", rough=.7, mask=tex.mark("lava")), tex.layer(color="#ff7a1c", glow="#ff5a10", rough=.5, mask=tex.mark("lava") * hot),
        tex.layer(color=tex.ramp(n("fbm", .02, rough=.7), ["#1a260e", "#37481d", "#66703a"]), rough=.95, mask=tex.mark("moss"))],
     "Lava": [tex.layer(color="#1a0f0c", rough=.8), tex.layer(color="#ffb347", glow="#ff7a18", mask=n("cracks", .03, seed=6, warp=.3).step(.30, .05))]}, size=2048).done()
render("pic", of="SM_StoolVolcano", light="product", size=[1000, 800], floor={"color": "#6f6b66", "z": 0}, camera={"turn": 25, "tilt": 38}, bloom=.3)
