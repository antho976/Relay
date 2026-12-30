# A lost valley, whole: a tower of rock with a portal at its foot, karst pillars with falls down them, a broken temple,
# pools in terraces, a red umbrella tree. Each thing is one line; the place at the end puts them where they are.
# relay-art render recipes/valley.star   relay-art export recipes/valley.star out, then ue_model {art: "out", place: "/Game/Maps/Valley"}

tex.cover("Land", "valley")
tex.cover("Rock", "mossy cliff")
tex.cover("Karst", "karst")
tex.cover("Stone", "mossy masonry")
tex.cover("Carved", "mossy ruin")
tex.cover("Dark", "dark carved")
tex.cover("Bark", "mossy bark")
tex.cover("Travertine", "travertine")
tex.cover("Inlay", tex.like("slate", color="#17181a"))
tex.water("Water", like="stream")
tex.water("Pool", like="turquoise")
material("Red", like="needles", color="#8f1a12")
material("Light", glow="#2f86ff", power=14)

def one(name, thing, tris=None, solid=True, **how):
    a = Asset(name)
    a.add(thing, **how)
    a.done(tris=tris, collide="mesh" if solid else "none")
    return a

# The land, 0 to 1 of its height over the map: steep to both sides, and a knoll at its near end to look from.
def hill(u, v, x, y, wide):
    a, b = ((u - .5) * 1300 - x) / wide, ((v - .5) * 1300 - y) / wide
    return 1 / (1 + (a * a + b * b) * (a * a + b * b))

def deep(u, v):
    side = abs(u - .5) * 2
    return side * side * (1.2 - .5 * v) + .13 * v + .42 * hill(u, v, -20, -524, 60) + .09 * hill(u, v, -36, -398, 34) + .17 * hill(u, v, 62, -288, 46)

vale = world.terrain(1300, 110, "valley", seed=11, tris=700000, plan=deep, pads=[(-36, -398, 18), (10, 90, 60)],
    streams=[{"at": [(10, 20), (56, -70), (-14, -160), (26, -240), (-4, -306), (10, -374), (62, -438), (118, -510), (120, -640)], "width": 17, "falls": 8}],
    paths=[[(-140, -440), (-90, -430), (-36, -398), (-40, -300), (-64, -180), (-30, -60), (6, 40)]])
land = one("SM_Vale", vale, mat="Land")
brook = one("SM_Vale_Water", world.water(vale), solid=False)

# Rock, from the tower down to what lies in the stream.
door = world.portal(92, wall=8, open=True)
T = world.rock(360, "tower", seed=3, hollow=door)
tower = one("SM_Tower", T, mat="Rock", tris=400000)
K = [world.rock(h, "pillar", seed=s) for h, s in [(230, 5), (180, 8), (130, 14)]]
karst = [one("SM_Karst_%d" % (i + 1), k, mat="Karst", tris=220000) for i, k in enumerate(K)]
veils = [one("SM_Karst_%d_Falls" % (i + 1), world.falls(on=K[i], face=20, width=8), solid=False) for i in range(2)]
boulders = [one("SM_Boulder_%d" % (i + 1), world.rock(h, "boulder", seed=5 + i), mat="Rock", tris=t) for i, (h, t) in enumerate([(3.4, 16000), (1.6, 7000), (.7, 2500)])]

# What people left.
gate = one("SM_Portal", door, mats={"Carved": "Dark", "Stone": "Dark"})
stairs = one("SM_Stairs", world.ruin(world.stairs(height=11, width=40, run=30), gone=.12, seed=2))
temple = one("SM_Temple", world.ruin(world.temple(19), gone=.42, seed=4))
slab = one("SM_Slab", world.ruin(world.window(17, lights=4, wall=3.5), gone=.25, seed=6, rubble=0))
floor = one("SM_Paving", world.paving(30, 22))
piers = [one("SM_Pier_%d" % s, world.ruin(world.pier("pier", 11), gone=g, seed=s)) for s, g in [(1, .3), (2, .6)]]
pools = one("SM_Terraces", world.terraces(width=64, drop=17, run=56, n=80), mats={"Stone": "Travertine", "Water": "Pool"}, solid=False)

# What grows.
red = {"Leaves": "Red"}
great = one("SM_Umbrella", world.tree("umbrella", height=13, seed=2, twist=1.2, roots=1), mats=red)
small = [one("SM_Umbrella_%d" % s, world.tree("umbrella", height=h, seed=s), mats=red) for s, h in [(4, 9), (7, 6)]]
pine = one("SM_Pine", world.tree("pine", height=11, seed=3))
oak = [one("SM_Oak_%d" % s, world.tree("oak", height=h, seed=s)) for s, h in [(5, 13), (8, 9)]]
bush = one("SM_Bush", world.tree("bush", height=1.8, seed=3), solid=False)
grass = [one("SM_Grass_%d" % s, world.plant("grass", height=h, seed=s), solid=False) for s, h in [(1, .42), (2, .28)]]
fern = one("SM_Fern", world.plant("fern", seed=3), solid=False)
blue = one("SM_Flowers", world.plant("flowers", seed=1), solid=False)

p = world.place(land, eye=(-20, -507), look=(8, 60), up=4, lens=22)
p.sky("towering", sun=(58, 30), clouds=1, seed=4, warm=.15, air={"far": 3600, "mist": 24, "thick": 130, "uneven": 1, "rays": 1})
p.put(brook)
p.put(tower, at=(10, 150), sink=3)
p.put(gate, into=tower)
p.put(stairs, into=tower, at=(0, -46), sink=2)
for x, y, k, yaw, fall in [(-190, -120, 0, 0, 1), (-150, 130, 1, 40, 1), (-300, 180, 2, 100, 0), (190, -60, 1, 10, 1), (165, 210, 0, 200, 0), (330, 160, 2, 70, 0), (-330, 420, 0, 150, 0), (290, 460, 1, 260, 0), (-120, 520, 2, 20, 0), (150, 540, 2, 200, 0)]:
    p.put(karst[k], at=(x, y), yaw=yaw, sink=6)
    if fall:
        p.put(veils[k], same=karst[k])
p.put(temple, at=(-36, -398), yaw=-14)
p.put(floor, at=(-33, -420), z=.05, yaw=-14)
p.put(pools, at=(46, -356), yaw=-14, sink=1)
p.mist((-170, 190), r=130, much=.6)
p.mist((210, 230), r=150, much=.6)
p.put(slab, x=.92, far=29, rot=(-34, 12, -24), sink=3)
p.put(great, x=.08, far=24)

p.strew({pine: 3, bush: 2, small[1]: 1}, on=karst + [tower], n=5000, slope=(0, 48), off={gate: 16, stairs: 6}, clump=.4)
p.strew({oak[0]: 2, oak[1]: 3, pine: 2}, n=2600, slope=(0, 40), off={"water": 4, "path": 4, temple: 10, gate: 40, great: 40, pools: 8, slab: 12}, far=(70, 2000), keep=6, clump=.92, patch=60, sight=temple)
p.strew(piers, n=26, slope=(0, 14), off={"water": 6, temple: 12, great: 14}, far=(70, 420), clump=.6, tilt=1, sink=.6)
p.strew(small, n=900, slope=(0, 42), off={"water": 3, "path": 3, temple: 6, tower: 10, great: 14, slab: 8, pools: 6, gate: 24}, far=(60, 2000), keep=7, clump=.5, sight=temple)
p.strew(boulders, n=3600, near={"water": 14}, off={"path": 3}, clump=.4, sink=.3, tumble=True)
p.strew(bush, n=9000, slope=(0, 45), off={"water": 2, "path": 2, pools: 3, gate: 10, temple: 2}, scale=(.5, 1.7), clump=.85, patch=22)
p.strew(grass, per_m2=22, slope=(0, 46), off={"water": .4, "path": .6}, far=(0, 420), thin=18)
p.strew(fern, per_m2=.4, slope=(0, 50), off={"water": .4, "path": .6}, far=(0, 80), thin=16, clump=.7)
p.strew(blue, per_m2=.9, slope=(0, 35), off={"water": .4, "path": .4}, far=(0, 80), thin=20, clump=.85, patch=5)

render("valley", size=(1920, 1080), bloom=.2)
