# The captain's cabin at a ship's stern: leaning planked sides with ribs, cambered deck beams, five stern lights over a locker, chart table, berth.
n = tex.noise
OAK = tex.like("oak", color="#7a5233", wear=.45, dirt=.45, age=.4)
DECK = tex.like("wood", kind="pine", color="#a07a4e", wear=.6, dirt=.5, age=.6)
MAHO = tex.like("mahogany", wear=.35, dirt=.35, age=.3)
BRASS = tex.like("brass", wear=.4, dirt=.45, age=.4)
W, D, H = 2.2, 3.9, 2.15                        # half width at the deck, depth, height at the side
def side(z):                                    # the ship's side: half width at height z
    return W + .10 * math.sin(math.pi * min(1, z / H)) - .10 * z / H
def camber(x):
    return H + .10 * (1 - (x / W) * (x / W))

# ---- hull: deck, sides, ribs, beams
dk = Asset("SM_Deck")
for i in range(20):
    x = -W - .06 + (2 * W + .12) / 20 * (i + .5)
    dk.add(solid.box(((2 * W + .12) / 20 - .004, D + .5, .05), at=(x, -D / 2 - .1, -.025), bev=.002).weather("wood", grain="y", age=.35, seed=50 + i), "Pine")
    for y in (-.35, -2.2, -3.6):
        for s in (-.06, .06):
            dk.add(solid.cyl(.007, .004, at=(x + s, y - .13 * (i % 3), .0002), seg=12), "Tar")
dk.box((2 * W + .3, D + .6, .04), at=(0, -D / 2, -.075), mat="Tar")
dk.texture({"Pine": DECK, "Tar": tex.like("rubber", color="#17130f")}, size=4096)
dk.done(collide="boxes", tris=60000)
put("SM_Deck", at=(0, 0, 0))

sd = Asset("SM_ShipSide")                       # the right one; the left is its mirror
N = 9
for i in range(N):
    z0, z1 = H * 1.03 / N * i, H * 1.03 / N * (i + 1)
    x0, x1 = side(z0), side(z1)
    tilt = math.degrees(math.atan2(x1 - x0, z1 - z0))
    sd.add(solid.box((.05, D + .4, z1 - z0 - .003), rot=(0, tilt, 0), at=((x0 + x1) / 2 + .025, -D / 2 - .05, (z0 + z1) / 2), bev=.003).weather("wood", grain="y", age=.35, seed=80 + i), "Panel")
for k in range(4):
    y = -.55 - k * 1.0
    sd.add(solid.sweep("square", [(side(z) - .045, y, z) for z in [H * 1.0 * j / 12 for j in range(13)]], size=(.13, .11)).weather("wood", grain="z", age=.4, seed=90 + k), "Oak")
    knee = solid.sheet([(0, 0), (0, -.50), (-.06, -.50)] + [(-.06 - .40 * (1 - math.cos(math.radians(9 * j))), -.50 + .42 * math.sin(math.radians(9 * j))) for j in range(1, 11)] + [(-.50, 0)], [], .10)
    sd.add(knee.move(rot=(90, 0, 0)).move(at=(side(H) - .08, y + .05, H + .01)).weather("wood", age=.4, seed=95 + k), "Oak")
sd.add(solid.box((.09, D + .4, .16), at=(side(H) - .05, -D / 2 - .05, H - .06), bev=.012), "Oak")
sd.add(solid.box((.05, D + .4, .18), at=(side(.1) - .02, -D / 2 - .05, .09), bev=.012), "Oak")
for i in range(N):
    z = H * 1.03 / N * (i + 1)
    sd.add(solid.box((.02, D + .4, .05), at=(side(z) + .062, -D / 2 - .05, z)), "Oak")
sd.texture({"Panel": tex.like("wood", kind="pine", color="#d9cba6", wear=.25, dirt=.4, age=.25), "Oak": OAK}, size=4096)
sd.done(collide="convex", tris=60000)
put("SM_ShipSide", at=(0, 0, 0))
put("SM_ShipSide", at=(0, -D - .1, 0), yaw=180)

oh = Asset("SM_DeckBeams")
for k in range(4):
    y = -.55 - k * 1.0
    oh.add(solid.sweep("square", [(x, y, camber(x) - .04) for x in [-W - .02 + (2 * W + .04) * j / 16 for j in range(17)]], size=(.15, .17)).weather("wood", grain="x", age=.45, seed=110 + k), "Oak")
for i in range(18):
    x = -W + 2 * W / 18 * (i + .5)
    oh.add(solid.box((2 * W / 18 - .004, D + .5, .04), rot=(0, math.degrees(math.atan2(.2 * x / (W * W), 1)), 0), at=(x, -D / 2 - .1, camber(x) + .075), bev=.003), "Panel")
oh.texture({"Panel": tex.like("wood", kind="pine", color="#d9cfb2", wear=.2, dirt=.35, age=.25), "Oak": OAK}, size=4096)
oh.done(collide="convex", tris=50000)
put("SM_DeckBeams", at=(0, 0, 0))

# ---- the stern: five lights with leads, pilasters, a carved frieze, a locker to sit on
sn = Asset("SM_Stern")
wall = solid.box((2 * W + .5, .10, H + .35), at=(0, .06, (H + .35) / 2 - .02))
WX = [-1.52, -.76, 0, .76, 1.52]
Z0, Z1, WW = .92, 1.72, .56
def light(x, grow, deep, y):
    w, z1 = WW / 2 + grow, Z1 + grow
    pts = [(-w, Z0 - grow), (w, Z0 - grow), (w, z1 - .10)] + [(w * math.cos(math.radians(a)), z1 - .10 + .10 * math.sin(math.radians(a))) for a in range(15, 180, 15)] + [(-w, z1 - .10)]
    return solid.sheet(pts, [], deep).move(rot=(90, 0, 0)).move(at=(x, y, 0))
for x in WX:
    wall = wall.cut(light(x, 0, .5, .3))
sn.add(wall.bevel(.004), "Panel")
for x in WX:
    sn.add(light(x, .055, .05, .035).cut(light(x, 0, .5, .3)).bevel(.008, seg=3), "Oak")
    sn.add(light(x, .004, .004, .055), "Pane")
    for i in range(1, 3):
        sn.add(solid.box((.014, .022, Z1 - Z0 + .01), at=(x - WW / 2 + WW / 3 * i, .05, (Z0 + Z1) / 2), bev=.003), "Oak")
    for j in range(1, 4):
        sn.add(solid.box((WW + .01, .020, .014), at=(x, .05, Z0 + (Z1 - Z0) / 4 * j), bev=.003), "Oak")
for x in (-1.14, -.38, .38, 1.14):
    sn.add(solid.box((.10, .05, Z1 - Z0 + .24), at=(x, -.01, (Z0 + Z1) / 2), bev=.006), "Oak")
    sn.add(forge.carving("drop", size=.30).move(at=(x, -.035, 1.42)), mats={"Wood": "Oak"})
sn.add(solid.sweep("crown", [(-W, -.0, Z1 + .16), (W, .0, Z1 + .16)], size=(.09, .10)), "Oak")
sn.add(solid.box((2 * W, .14, .045), at=(0, -.05, Z0 - .075), bev=.012, seg=3), "Oak")
# locker with panels, cushion on it
sn.add(solid.box((2 * W - .06, .46, .42), at=(0, -.23, .21)), "Oak")
sn.add(solid.box((2 * W - .04, .51, .035), at=(0, -.245, .437), bev=.010, seg=3), "Oak")
for i in range(5):
    x = -1.68 + .84 * i
    sn.add(solid.box((.70, .02, .30), at=(x, -.462, .21), bev=.004).cut(solid.box((.56, .1, .17), at=(x, -.49, .21))), "Oak")
    sn.add(forge.handle("drop", wide=.05).move(at=(x, -.458, .23)), mats={"Iron": "Brass"})
sn.texture({"Panel": tex.like("wood", kind="pine", color="#d9cba6", wear=.25, dirt=.4, age=.25), "Oak": MAHO, "Brass": BRASS}, size=4096)
material("Pane", like="glass", color="#dfe9df", depth=0)
sn.done(collide="boxes")
put("SM_Stern", at=(0, 0, 0))
cu = Asset("SM_Cushions")
for i in range(3):
    cu.add(solid.box((1.38, .44, .10), at=(-1.42 + 1.42 * i, -.235, .505), bev=.035, seg=5).remesh(.025).rough(.010, .22, seed=i), "Velvet")
cu.texture({"Velvet": tex.like("velvet", color="#6d1a1e", wear=.4, dirt=.3)}, size=2048)
cu.done()
put("SM_Cushions", at=(0, 0, 0))

# ---- chart table with its chart, dividers, ink, candle, a spyglass
tb = Asset("SM_ChartTable")
TW, TD, TH = 1.45, .85, .76
tb.add(solid.box((TW, TD, .035), at=(0, 0, TH - .0175), bev=.010, seg=3).weather("wood", grain="x", age=.3, seed=7), "Oak")
tb.add(solid.box((TW - .16, TD - .16, .11), at=(0, 0, TH - .09), bev=.004), "Oak")
for x in (-1, 1):
    for y in (-1, 1):
        tb.add(forge.column("vase", high=TH - .14, r=.045).move(at=(x * (TW / 2 - .13), y * (TD / 2 - .13), 0)), mats={"Wood": "Oak"})
    tb.add(solid.box((.05, TD - .26, .05), at=(x * (TW / 2 - .13), 0, .10), bev=.006), "Oak")
tb.add(solid.box((TW - .26, .05, .05), at=(0, 0, .10), bev=.006), "Oak")
for x in (-.30, .30):
    tb.add(solid.box((.50, .02, .085), at=(x, -TD / 2 + .078, TH - .09), bev=.005), "Oak")
    tb.add(forge.handle("drop", wide=.06).move(at=(x, -TD / 2 + .068, TH - .075)), mats={"Iron": "Brass"})
tb.texture({"Oak": MAHO, "Brass": BRASS}, size=2048)
tb.used([(-.4, -.38, TH), (.4, -.38, TH)], r=.12)
tb.done()
TX, TY = -.25, -1.75
put("SM_ChartTable", at=(TX, TY, .001), yaw=0)

ct = Asset("SM_Chart")
CW, CD = .92, .62
def sheet(u, v):
    x, y = (u - .5) * CW, (v - .5) * CD
    edge = max(0, abs(u - .5) - .38) / .12
    return (x - math.copysign(1, u - .5) * .02 * edge * edge, y, .0025 + .05 * edge * edge * (.6 + .4 * v) + .002 * math.sin(9 * u + 4 * v))
ct.add(solid.surface(sheet, nu=80, nv=30).thicken(.0008), "Chart")
land = n("fbm", .34, rough=.62, warp=.3, seed=11)
ink = "#2c2118"
rh = [tex.line([(-.12, .02, .003), (-.12 + .7 * math.cos(math.radians(22.5 * i)), .02 + .7 * math.sin(math.radians(22.5 * i)), .003)]).step(.0011, .0004) * .55 for i in range(16)]
lines = rh[0]
for r in rh[1:]:
    lines = tex.max(lines, r)
top = tex.facing((0, 0, 1)).step(.3, .6)
ct.texture({"Chart": tex.like("paper", color="#d8c193", wear=.4, dirt=.4, age=.7).add(
    tex.layer(color="#b98f55", mask=land.step(.54, .56) * .55 * top),
    tex.layer(color="#8aa39a", mask=land.step(.545, .47) * land.step(.38, .47) * .45 * top),
    tex.layer(color=ink, mask=land.step(.530, .540) * land.step(.560, .550) * top * .9),
    tex.layer(color="#7a2a1c", mask=lines * top),
    tex.layer(color=ink, mask=tex.stamp((-.12, .02, .003), .10, "star") * top),
    tex.layer(color="#a33a22", mask=tex.stamp((-.12, .02, .003), .05, "star") * top))}, size=2048)
ct.done(collide="none")
put("SM_Chart", at=(TX - .05, TY + .02, TH + .001), yaw=4)

it = Asset("SM_ChartTools")
# dividers
for s in (-1, 1):
    it.add(solid.sweep("round", [(0, 0, 0), (s * .018, -.07, 0), (s * .038, -.155, -.004)], size=(.007, .005), seg=16, scale=lambda t: 1 - .8 * t), "Brass")
it.add(solid.cyl(.008, .010, seg=32).bevel(.002), "Brass")
# inkwell and quill
it.add(solid.lathe([(0, -.006), (.030, -.006), (.032, .012), (.026, .030), (.014, .036), (.014, .044), (.017, .046), (.010, .046), (.010, .010), (0, .010)], seg=64).move(at=(.47, .22, 0)), "Glass2")
it.add(solid.lathe([(0, .010), (.0095, .010), (.0095, .028), (0, .028)], seg=32).move(at=(.47, .22, 0)), "Ink")
it.add(forge.blade("feather", .20).move(rot=(90, 0, 0)).move(at=(.47, .22, .03), rot=(-18, 24, 0)), mats={"Metal": "Feather"})
# spyglass
for (x0, x1, r) in ((0, .17, .024), (.17, .29, .020), (.29, .39, .0165)):
    it.add(solid.lathe([(0, x0), (r, x0), (r, x1), (r - .003, x1), (0, x1)], seg=64).move(rot=(0, 90, 0)).move(at=(.0, .30, .018), rot=(0, 0, -12)), "Leather" if x0 == 0 else "Brass")
    it.add(solid.lathe([(0, x1 - .012), (r + .002, x1 - .012), (r + .002, x1 + .001), (0, x1 + .001)], seg=64).move(rot=(0, 90, 0)).move(at=(.0, .30, .018), rot=(0, 0, -12)), "Brass")
material("Glass2", like="glass", color="#cfe0d8", depth=.05)
material("Ink", color="#0b0a12", rough=.2, metal=0)
it.texture({"Brass": BRASS, "Leather": tex.like("leather", color="#3b1d14", wear=.4), "Feather": tex.like("paper", color="#e9e2d2")}, size=2048)
it.done(collide="none")
put("SM_ChartTools", at=(TX + .02, TY - .02, TH + .0095), yaw=10)

cd = Asset("SM_Candlestick")
cd.add(solid.lathe([(0, 0), (.060, 0), (.062, .006), (.050, .012), (.020, .020), (.011, .035), (.015, .050), (.010, .066), (.010, .100), (.017, .112), (.014, .122), (.028, .128), (.028, .131), (.013, .132), (.013, .118), (0, .118)], seg=96), "Brass")
cd.add(solid.lathe([(0, .119), (.0125, .119), (.012, .24), (.009, .246), (0, .243)], seg=64).drips(n=8, r=.0022, pool=.0, seed=3), "Candle")
cd.add(solid.tube([(0, 0, .242), (.001, 0, .256)], .0012, seg=10), "Wick")
cd.texture({"Brass": BRASS, "Candle": tex.like("wax"), "Wick": tex.like("rope", color="#1a1512")}, size=1024)
cd.done()
put("SM_Candlestick", at=(TX - .60, TY + .28, TH + .001))

# ---- what else is in it
room.build("Chair", room.chair("medieval", "armchair", seed=3), at=(TX - 1.02, TY - .42, .001, 118))
room.build("Rug", room.rug("medieval", "woven", size=(2.3, 1.5, .012), color="#6b2a22"), at=(-.1, -1.95, .001, 0))
sc = Asset("SM_SeaChest")
sc.add(forge.chest((.85, .46, .40), lid="round", lock="padlock"))
sc.texture({"Wood": tex.like("oak", color="#5b4630", wear=.6, dirt=.5, age=.6), "Iron": tex.like("iron", rust=.3), "Brass": BRASS}, size=2048)
sc.done()
put("SM_SeaChest", at=(1.02, -3.02, .001), yaw=-80)

lp = Asset("SM_Lantern")                        # origin where it hangs
lp.add(solid.tube([(0, 0, 0), (0, 0, -.16)], .004, seg=16), "Brass")
lp.add(forge.cage(r=.075, high=.19, bars=6, rings=1).move(at=(0, 0, -.42)))
lp.add(forge.chimney("globe", r=.055, high=.13).move(at=(0, 0, -.395)))
lp.add(forge.burner(r=.028, flame=.035).move(at=(0, 0, -.41)))
lp.add(solid.lathe([(0, -.42), (.080, -.42), (.084, -.445), (.070, -.47), (.03, -.485), (0, -.485)], seg=96), "Brass")
lp.add(solid.lathe([(.020, -.17), (.03, -.175), (.085, -.225), (.088, -.232), (.080, -.232), (.02, -.19)], seg=96), "Brass")
lp.add(solid.lathe([(0, -.155), (.02, -.158), (.024, -.172), (.02, -.19), (0, -.19)], seg=64), "Brass")
lp.texture({"Brass": BRASS}, size=1024)
lp.done(collide="none")
put("SM_Lantern", at=(.18, -1.55, camber(.18) - .125), rot=(0, 4, 0))

# ---- the berth, built in on the right
bt = Asset("SM_Berth")
BL = 1.9
bt.add(solid.box((.80, BL, .50), at=(0, 0, .25)), "Oak")
for i in range(3):
    y = -BL / 2 + BL / 3 * (i + .5)
    bt.add(solid.box((.02, BL / 3 - .06, .36), at=(-.408, y, .27), bev=.005).cut(solid.box((.1, BL / 3 - .20, .22), at=(-.44, y, .27))), "Oak")
    bt.add(forge.handle("drop", wide=.06).move(rot=(0, 0, -90)).move(at=(-.402, y, .29)), mats={"Iron": "Brass"})
bt.add(solid.box((.04, BL, .20), at=(-.40, 0, .58), bev=.012, seg=3).cut(solid.cyl(.5, .3, at=(-.4, -.10, .98), rot=(0, 90, 0), seg=96)), "Oak")
for y in (-BL / 2 + .035, BL / 2 - .035):
    bt.add(solid.box((.07, .07, 1.52), at=(-.375, y, .76), bev=.008), "Oak")
bt.add(solid.box((.09, BL + .04, .12), at=(-.375, 0, 1.55), bev=.012, seg=3), "Oak")
bt.add(solid.box((.70, BL - .06, .14), at=(.02, 0, .56), bev=.045, seg=5).remesh(.025).rough(.012, .3, seed=2), "Linen")
bt.add(solid.box((.72, BL * .60, .05), at=(.0, -.33, .642), bev=.02, seg=4).remesh(.02).rough(.022, .22, seed=5), "Wool")
bt.add(solid.ball((.27, .17, .075), at=(.02, BL / 2 - .24, .675), seg=64).remesh(.018).rough(.012, .12, seed=6), "Linen")
bt.texture({"Oak": MAHO, "Linen": tex.like("linen", color="#d9cfb8", dirt=.3), "Wool": tex.like("wool", color="#2f4256", dirt=.3), "Brass": BRASS}, size=4096)
bt.done(collide="convex")
put("SM_Berth", at=(1.74, -1.62, .001))

# ---- left side: shelf of books, a sabre, a globe on its stand
room.build("Shelf", room.shelf("medieval", "wall", fill=.9, size=(1.1, .26, .7), seed=4), at=(-2.13, -1.55, 1.25, 90))
sw = Asset("SM_Sabre")
sw.add(forge.sword("sabre")); sw.done()
put("SM_Sabre", at=(-2.18, -2.55, 1.35), rot=(62, 0, 90))
gl = Asset("SM_Globe")
gl.add(solid.ball(.17, at=(0, 0, .80), seg=96), "Globe")
gl.add(solid.lathe([(.180, -.008), (.196, -.008), (.196, .008), (.180, .008)], seg=96).move(rot=(90, 0, 0)).move(rot=(0, 0, 25)).move(at=(0, 0, .80)), "Brass")
gl.add(solid.lathe([(.198, -.012), (.255, -.012), (.262, 0), (.255, .012), (.198, .012)], seg=96).move(at=(0, 0, .80)), "Oak")
for i in range(3):
    a = math.radians(120 * i + 20)
    gl.add(forge.column("vase", high=.79, r=.022).move(at=(.225 * math.cos(a), .225 * math.sin(a), 0)), mats={"Wood": "Oak"})
    gl.add(solid.tube([(.225 * math.cos(a), .225 * math.sin(a), .18), (0, 0, .18)], .012, seg=20), "Oak")
gl.add(solid.tube([(0, 0, .18), (0, 0, .61)], .014, seg=20), "Brass")
gl.texture({"Globe": tex.like("paper", color="#a9b79c", age=.6, dirt=.4).add(tex.layer(color="#b0874e", mask=n("fbm", .22, rough=.6, warp=.3, seed=4).step(.53, .55)), tex.layer(color=ink, mask=n("fbm", .22, rough=.6, warp=.3, seed=4).step(.52, .53) * n("fbm", .22, rough=.6, warp=.3, seed=4).step(.55, .54))), "Brass": BRASS, "Oak": MAHO}, size=2048)
gl.done()
put("SM_Globe", at=(-1.62, -.85, .001))

# ---- the wall behind the eye, and the sea outside
bh = Asset("SM_Bulkhead")
bh.box((5, .08, 2.8), at=(0, -D - .42, 1.2), mat="Dark")
bh.box((5, 5, .05), at=(0, -2.2, 2.55), mat="Dark")
bh.done(collide="mesh")
material("Dark", color="#3a2b1e", rough=.9, metal=0)
put("SM_Bulkhead", at=(0, 0, 0))
se = Asset("SM_Sea")
se.box((3900, 3900, .02), at=(0, 1955, -4), mat="Sea")
se.done(collide="none")
tex.water("Sea", like="sea")
put("SM_Sea", at=(0, 0, 0))

render("cabin", sky={"kind": "torn", "sun": [27, 17], "ranges": 0}, effects=[{"kind": "flame", "like": "candle", "at": "Wick"}],
       lights=[{"ball": (.21, -1.55, 1.78), "r": .03, "power": 14, "color": "#ffc48a"}],
       camera={"from": (.25, -4.15, 1.62), "to": (-.10, -.6, .98), "lens": 22}, size=[1600, 1200], exposure=.85, haze=.06)
