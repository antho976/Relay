# A small shrine in a wood: a stone lantern-house on a stepped base under old trees, moss, offerings, a rope, worn steps, mist.
n = tex.noise
tex.cover("Land", "forest", size=2048)
tex.cover("Bark", "mossy bark")
tex.cover("Rock", "mossy cliff")
material("Leaves", like="foliage", color="#5f7f2c")
material("Fern", like="fern")

LZ = 4.459
BASE = 3.4614                                    # where the shrine comes to stand: asked of art_query
land = Asset("SM_Ground")
land.add(world.terrain(90, 5, "hills", seed=6, erode=.4, pads=[(0, 0, 5)], paths=[{"at": [(0, -30), (1.5, -18), (-.8, -9), (0, -2.2)], "width": 1.5}]), "Land")
land.done(tris=120000, collide="none")

STONE = tex.like("granite", wear=.5, dirt=.6, age=.8, moss=.55)
WOOD = tex.like("wood", kind="weathered", wear=.5, dirt=.5, age=.8)

# ---- the shrine: two steps, a plinth, posts, a chamber with a small figure, a stone roof with upturned eaves
s = Asset("SM_Shrine")
def slab(w, d, h, z, seed, y=0):
    return solid.box((w, d, h), at=(0, y, z + h / 2)).weather("stone", age=.7, seed=seed)
s.add(slab(2.4, 2.2, .18, 0, 1), "Stone")
s.add(slab(1.9, 1.7, .18, .17, 2), "Stone")
s.add(slab(1.0, .45, .10, .0, 3, y=-1.30), "Stone")
s.add(slab(1.25, 1.10, .55, .34, 4).cut(solid.box((.80, .06, .30), at=(0, -.55, .63))), "Stone")
s.add(slab(1.45, 1.30, .10, .88, 5), "Stone")
for (x, y) in ((-.50, -.42), (.50, -.42), (-.50, .42), (.50, .42)):
    s.add(solid.box((.17, .17, .80), at=(x, y, .97 + .40)).weather("stone", age=.6, seed=int(20 + x * 4 + y * 9)), "Stone")
s.add(solid.box((.86, .10, .80), at=(0, .43, 1.37)).weather("stone", age=.5, seed=31), "Stone")
for x in (-.52, .52):
    s.add(solid.box((.09, .72, .80), at=(x, 0, 1.37)).weather("stone", age=.5, seed=32), "Stone")
s.add(slab(1.36, 1.22, .13, 1.76, 6), "Stone")
# roof: hollow-curved, its corners lifted
def eave(half, z, lift, m=8):
    out = []
    for side in range(4):
        for i in range(m):
            t = -1 + 2 * i / m
            c, q = math.cos(math.radians(90 * side)), math.sin(math.radians(90 * side))
            x, y = half * t, -half * .93
            out.append((x * c - y * q, x * q + y * c, z + lift * math.pow(abs(t), 3)))
    return out
roof = solid.loft([eave(.98, 1.88, .13), eave(1.04, 1.95, .15), eave(1.02, 2.00, .15), eave(.74, 2.12, .06), eave(.48, 2.30, .02), eave(.28, 2.52, 0), eave(.20, 2.66, 0), eave(.19, 2.70, 0)])
s.add(roof.weather("stone", age=.7, seed=8), "Stone")
s.add(solid.lathe([(0, 2.66), (.24, 2.68), (.26, 2.73), (.15, 2.78), (.12, 2.82), (.17, 2.90), (.16, 2.99), (.07, 3.08), (0, 3.15)], seg=64).weather("stone", age=.5, seed=9), "Stone")
s.texture({"Stone": STONE}, size=4096)
s.done(collide="boxes", tris=60000)
s2 = None

# ---- the seated figure in it, plain and worn
fg = Asset("SM_Idol")
body = solid.lathe([(0, 0), (.17, 0), (.19, .05), (.17, .10), (.12, .17), (.115, .24), (.12, .30), (.07, .35), (.04, .37), (0, .38)], seg=64).move(scale=(1, .78, 1))
head = solid.ball((.075, .08, .095), at=(0, -.01, .45), seg=48)
knees = solid.ball((.11, .10, .055), at=(-.12, -.07, .055), seg=32).blend(solid.ball((.11, .10, .055), at=(.12, -.07, .055), seg=32), r=.05)
hands = solid.ball((.06, .04, .03), at=(0, -.145, .115), seg=32)
arms = solid.tube(path.spline([(-.115, 0, .30), (-.165, -.04, .19), (-.06, -.14, .12)], 24), .036, seg=24).join(solid.tube(path.spline([(.115, 0, .30), (.165, -.04, .19), (.06, -.14, .12)], 24), .036, seg=24))
nose = solid.ball((.012, .02, .025), at=(0, -.088, .445))
ears = solid.ball((.012, .02, .035), at=(-.076, 0, .44)).join(solid.ball((.012, .02, .035), at=(.076, 0, .44)))
bun = solid.ball((.035, .035, .035), at=(0, .005, .545))
fg.add(body.blend(knees, head, arms, hands, nose, ears, bun, r=.018).weather("stone", age=.35, seed=4), "Stone")
fg.add(solid.lathe([(0, -.04), (.23, -.04), (.25, -.02), (.23, .004), (0, .004)], seg=64).weather("stone", age=.4, seed=5), "Stone")
fg.texture({"Stone": tex.like("sandstone", wear=.5, dirt=.5, moss=.15)}, size=2048)
fg.done()

# ---- a straw rope between the front posts, with paper folds and a small bell
rp = Asset("SM_StrawRope")
line = path.hang((-.60, -.55, 1.72), (.60, -.55, 1.72), slack=.05)
rp.add(solid.rope(line, r=.032), "Straw")
for i in range(3):
    x = -.32 + .32 * i
    z = 1.63 if i != 1 else 1.59
    zig = [(-.03, 0), (.03, 0), (.03, -.07), (.055, -.07), (.055, -.15), (.08, -.15), (.08, -.24), (.02, -.24), (.02, -.165), (-.005, -.165), (-.005, -.085), (-.03, -.085)]
    rp.add(solid.sheet(zig, [], .0012).move(rot=(90, 0, 0)).move(at=(x, -.575, z)), "Paper")
rp.texture({"Straw": tex.like("rope", color="#b89a5a"), "Paper": tex.like("paper", dirt=.25)}, size=1024)
rp.done(collide="none")

# ---- offerings: bowls, candles, fruit
of = Asset("SM_Offerings")
R = Rng("offer")
cans = [(-.30, -.30, .11), (-.23, -.36, .07), (.27, -.33, .09), (.34, -.27, .13), (.20, -.38, .05)]
for (x, y, h) in cans:
    of.add(solid.lathe([(0, 0), (.022, 0), (.0215, h * .9), (.018, h), (.008, h - .004), (0, h - .005)], seg=48).drips(n=9, r=.0028, pool=.012, seed=int(h * 100)).move(at=(x, y, 0)), "Candle")
    of.add(solid.tube([(x, y, h - .006), (x + .001, y, h + .010)], .0012, seg=10), "Wick")
of.add(solid.lathe([(0, .004), (.03, .004), (.032, 0), (.036, 0), (.036, .008), (.065, .035), (.075, .055), (.071, .056), (.060, .037), (.03, .012), (0, .010)], seg=64).move(at=(0, -.37, 0)), "Clay")
for i in range(5):
    t = i * 72
    of.add(solid.ball((.024, .024, .022), at=(.032 * math.cos(math.radians(t)) * (1 if i else 0), -.37 + .032 * math.sin(math.radians(t)) * (1 if i else 0), .040 + (.018 if i == 0 else .0)), seg=32), "Fruit")
of.texture({"Candle": tex.like("wax"), "Wick": tex.like("rope", color="#1a1512"), "Clay": tex.like("terracotta", dirt=.3), "Fruit": tex.like("skin", color="#b5561c", rough=.45)}, size=2048)
of.done(collide="none")

# ---- two stone lanterns by the path
ln = Asset("SM_StoneLantern")
def hexa(r, z):
    return [(r * math.cos(math.radians(60 * i)), r * math.sin(math.radians(60 * i)), z) for i in range(6)]
ln.add(solid.loft([hexa(.26, 0), hexa(.26, .10), hexa(.20, .16)]).weather("stone", age=.6, seed=1), "Stone")
ln.add(solid.lathe([(0, .14), (.10, .14), (.085, .35), (.10, .47), (.10, .50), (.085, .53), (.10, .75), (0, .75)], seg=48).weather("stone", age=.5, seed=2), "Stone")
ln.add(solid.loft([hexa(.12, .73), hexa(.23, .82), hexa(.23, .89)]).weather("stone", age=.5, seed=3), "Stone")
box = solid.loft([hexa(.16, .88), hexa(.16, 1.13)])
for i in range(3):
    box = box.cut(solid.box((.11, 1, .15), at=(0, 0, 1.005), rot=(0, 0, 60 * i)))
ln.add(box.weather("stone", age=.3, seed=4), "Stone")
ln.add(solid.loft([hexa(.33, 1.13), hexa(.35, 1.17), hexa(.20, 1.27), hexa(.08, 1.34)]).weather("stone", age=.6, seed=5), "Stone")
ln.add(solid.lathe([(0, 1.32), (.05, 1.33), (.075, 1.39), (.05, 1.45), (0, 1.49)], seg=48), "Stone")
ln.add(solid.lathe([(0, .885), (.034, .885), (.032, .955), (.014, .957), (0, .950)], seg=48), "Candle")
ln.add(solid.tube([(0, 0, .948), (0, 0, .966)], .0014, seg=10), "Wick")
ln.texture({"Stone": STONE, "Candle": tex.like("wax"), "Wick": tex.like("rope", color="#1a1512")}, size=2048)
ln.done()
# ---- the wood
def grown(name, kit, mats=None):
    a = Asset(name)
    a.add(kit, mats=mats or {})
    a.done(collide="none", lods=None)
    return name
OAKS = [Asset("SM_Oak%d" % i) for i in range(3)]
for (i, o) in enumerate(OAKS):
    o.add(world.tree(["oak", "maple", "oak"][i], height=[13, 11, 15][i], seed=3 + i, roots=1.2, gnarl=1.2, clear=.35, tris=60000))
    o.done(collide="none")
bush = Asset("SM_Bush"); bush.add(world.tree("bush", height=1.3, seed=8, tris=9000)); bush.done(collide="none")
fern = Asset("SM_Fern"); fern.add(world.plant("fern", height=.55, seed=2), mats={"Leaves": "Fern"}); fern.done(collide="none")
fern2 = Asset("SM_Fern2"); fern2.add(world.plant("fern", height=.38, seed=5), mats={"Leaves": "Fern"}); fern2.done(collide="none")
lit = Asset("SM_Litter"); lit.add(world.plant("litter", width=.9, seed=3), mats={"Leaves": "Fallen"}); lit.done(collide="none")
material("Fallen", like="fallen")
log = Asset("SM_Log"); log.add(world.plant("log", height=.42, width=3.2, seed=4)); log.done(collide="none")
rock = [Asset("SM_Rock%d" % i) for i in range(2)]
for (i, r) in enumerate(rock):
    r.add(world.rock(1.1 - .4 * i, "boulder", seed=5 + i), "Rock"); r.done(collide="none")
step = Asset("SM_PathStone"); step.add(world.rock((.62, .46, .16), "slab", seed=3), "Rock"); step.done(collide="none")

p = world.place(land, eye=(1.5, -7.2), look=(-.05, 0, BASE + 1.35), up=1.5, lens=33)

p.put("SM_Shrine", at=(0, 0), sink=.05)
for (nm, at) in (("SM_Idol", (0, .10, BASE + 1.018)), ("SM_StrawRope", (0, 0, BASE)), ("SM_Offerings", (0, -.12, BASE + .981))):
    p.put(nm, at=(at[0], at[1]), z=at[2])
p.put("SM_StoneLantern", at=(-1.55, -1.75), sink=.03, yaw=12)
p.put("SM_StoneLantern", at=(1.60, -1.70), sink=.03, yaw=-9)
p.put(OAKS[0], at=(-3.6, 1.6), sink=.1)
p.put(OAKS[2], at=(3.4, 3.4), sink=.1, yaw=70)
p.put(OAKS[1], at=(-1.2, 6.5), sink=.1, yaw=30)
p.put(log, at=(3.0, -1.9), yaw=-62, sink=.05)
p.put(rock[0], at=(-2.7, -1.0), sink=.25)
p.put(rock[1], at=(2.3, .4), sink=.15)
for (i, (x, y, w)) in enumerate([(0, -2.0, 5), (.12, -2.75, 80), (-.15, -3.5, 20), (-.05, -4.25, 110), (.2, -5.0, 60)]):
    p.put(step, at=(x, y), sink=.10, yaw=w)
p.strew({OAKS[0]: 2, OAKS[1]: 2, OAKS[2]: 2}, n=70, off={"SM_Shrine": 6, "path": 2.5}, keep=4.5, sink=.1, seed=3)
p.strew(bush, n=260, off={"SM_Shrine": 3.2, "path": 1.6}, clump=.5, keep=.8, seed=4)
p.strew({fern: 2, fern2: 3}, per_m2=1.1, far=(0, 28), thin=12, off={"SM_Shrine": .3, "path": .45, "SM_PathStone": .2}, clump=.55, seed=5)
p.strew(lit, per_m2=1.2, far=(0, 22), thin=10, off={"SM_Shrine": .1}, seed=6)
p.mist((0, 12), r=14, much=.5)
p.sky("fair", sun=(128, 40), air="soft", power=1.6)
render("shrine", size=[1600, 1200], exposure=.5, effects=[{"kind": "flame", "like": "candle", "at": (-1.55, -1.75, LZ)}, {"kind": "flame", "like": "candle", "at": (1.60, -1.70, LZ)},
       {"kind": "flame", "like": "candle", "at": (-.30, -.42, BASE + 1.095)}, {"kind": "flame", "like": "candle", "at": (.34, -.39, BASE + 1.115)}, {"kind": "flame", "like": "candle", "at": (-.23, -.48, BASE + 1.055)}, {"kind": "flame", "like": "candle", "at": (.27, -.45, BASE + 1.075)}],
       lights=[{"ball": (-1.55, -1.75, LZ + .03), "r": .015, "power": 5, "color": "#ffa850"}, {"ball": (1.60, -1.70, LZ + .03), "r": .015, "power": 5, "color": "#ffa850"}, {"ball": (0, -.35, BASE + 1.20), "r": .02, "power": 7, "color": "#ffa850"}])
