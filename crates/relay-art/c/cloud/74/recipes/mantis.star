# 99. A praying mantis of green blades of grass.
n = tex.noise
rng = Rng("mantis")
a = Asset("SM_GrassMantis")
def blade(pts, w, fold=20, up=(0, .1, 1)):   # a blade of grass along a line, folded in its middle, pointed at its tip
    return solid.strip(path.spline(pts, 18), curve([(0, .35 * w), (.25, .85 * w), (.55, w), (.85, .6 * w), (1, .03 * w)]), fold=fold, n=20, up=up).thicken(.0004)
def bundle(pts, r, w, cnt, twist=60):
    ln = path.spline(pts, 30)
    for i in range(cnt):
        L = [path.at(ln, t / 8.0, turn=360.0 * i / cnt + twist * t / 8.0, off=r(t / 8.0)).point((0, 0, 0)) for t in range(9)]
        a.add(blade(L, w, up=vec.sub(L[4], path.at(ln, .5).point((0, 0, 0)))), "Blade" if i % 4 else "Straw")
# abdomen, thorax, neck
bundle([(0, .115, .072), (0, .07, .078), (0, .02, .082), (0, -.02, .086)], lambda t: .0125 * pow(sin(pi * (.10 + .80 * t)), .7), .0062, 12)
bundle([(0, -.015, .086), (0, -.05, .108), (0, -.085, .140), (0, -.098, .158)], lambda t: .0052 + .002 * sin(pi * t), .0038, 8)
# wings: long blades laid roof-like over the abdomen
for s in (-1, 1):
    for i in range(5):
        a.add(blade([(s * .004, -.022, .097 - .002 * i), (s * (.012 + .002 * i), .04, .096 - .004 * i), (s * (.008 + .002 * i), .10, .084 - .004 * i), (s * .003, .145 - .006 * i, .070 - .002 * i)], .0085, fold=12, up=(s * (.5 + .12 * i), 0, 1)), "Blade")
# head: a triangle of folded blades, eyes are dew drops
hd = solid.clay(fine=.0007).ball((0, -.103, .166), (.010, .006, .007)).limb([(.004, -.105, .168, .0055), (.0135, -.106, .1725, .0040)], both=True, join=.004).limb([(0, -.106, .164, .0055), (0, -.112, .152, .0022)], join=.004)
hd = hd.strokes((.0012, .002), (.0002, .0005), (.006, .012), n=500, along=(0, -.3, -1), spread=6)
a.add(hd, "Husk")
for s in (-1, 1):
    a.add(solid.ball((.0052, .0056, .0068), at=(s * .0150, -.1075, .1735), rot=(0, s * 20, 0), seg=24), "Dew")
    a.add(blade([(s * .003, -.108, .175), (s * .012, -.125, .200), (s * .030, -.150, .218), (s * .052, -.172, .216)], .0007, fold=12), "Straw")
# raptor arms: coxa, femur with thorns, tibia folded back
def seg_(p, q, r, w, cnt): bundle([p, vec.lerp(p, q, .5), q], lambda t: r * (1 - .35 * t), w, cnt, 25)
for s, dy in ((-1, 0), (1, -.006)):
    c0, c1 = (s * .006, -.088, .140), (s * .017, -.104 + dy, .108)
    f1 = (s * .020, -.150 + dy, .140)
    t1 = (s * .016, -.128 + dy, .108)
    h1 = (s * .014, -.118 + dy, .094)
    seg_(c0, c1, .0034, .0030, 5); seg_(c1, f1, .0042, .0036, 6); seg_(f1, t1, .0024, .0022, 4)
    a.add(blade([t1, vec.lerp(t1, h1, .5), h1], .0012), "Straw")
    for i in range(7):
        p = vec.lerp(c1, f1, .25 + .10 * i)
        a.add(solid.cyl(.0008, .0060, r2=.0001, seg=6), "Straw", at=(p[0], p[1] + .0030, p[2] - .0050), rot=(150, 0, 0))
# four walking legs of single blades, knees high
for s in (-1, 1):
    for y0, ky, fy in ((-.012, -.040, -.070), (.004, .050, .095)):
        a.add(blade([(s * .006, y0, .084), (s * .028, (y0 + ky) / 2, .108), (s * .050, ky, .118)], .0024, fold=30, up=(s, 0, .5)), "Blade")
        a.add(blade([(s * .049, ky, .119), (s * .064, (ky + fy) / 2, .062), (s * .072, fy, .0015)], .0022, fold=30, up=(s, 0, .5)), "Blade")
        a.add(blade([(s * .071, fy + .001, .0035), (s * .078, fy - .008, .0006), (s * .088, fy - .015, .0004)], .0020, fold=15), "Straw")
        # a knot tied at the knee
        a.add(solid.tube(path.circle(.0024, n=16), .0008, seg=6, closed=True).move(rot=(60, 0, 20)), "Straw", at=(s * .050, ky, .118))
# ties of straw round the body
for y, z, r in ((.0, .084, .0135), (-.018, .087, .0095), (.055, .080, .0145)):
    a.add(solid.rope([(r * cos(radians(q)), y, z + r * sin(radians(q))) for q in range(0, 361, 15)], .0011, strands=2), "Straw")
vein = tex.noise("fibres", .0012, stretch=8)
a.texture({"Blade": tex.layer(color=tex.ramp(tex.part() * .35 + vein * .3 + tex.mark("along") * .4, ["#2f5a1a", "#5d8f2a", "#b3bf56"]), rough=.38, height=vein * .00008),
   "Straw": tex.layer(color=tex.ramp(tex.part() * .5 + vein * .4, ["#a98d3f", "#dcc67a"]), rough=.5), "Husk": tex.layer(color=tex.ramp(vein, ["#4f7d25", "#9dbd52"]), rough=.4)}, size=2048).done()
material("Blade", like="foliage"); material("Dew", glass=1, ior=1.33, color="#d8ecd0", depth=.02)
render("pic", of="SM_GrassMantis", light="product", size=[1050, 950], floor={"color": "#8a8474", "z": 0}, camera={"turn": -50, "tilt": 12})
