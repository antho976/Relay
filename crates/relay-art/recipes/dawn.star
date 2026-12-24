# A pale castle on a spire of rock over a sea of fog, at dawn: an aqueduct that ends in the air, cliffs of split columns behind,
# a tree whose leaves give light, slabs and autumn bushes near by.
tex.cover("Land", "alpine")
tex.cover("Rock", "cliff")
tex.cover("Columns", "cliff")
tex.cover("Stone", tex.like("masonry", color="#cfc6b6"))
tex.cover("Carved", tex.like("limestone", color="#d8cfbf"))
tex.cover("Bark", "bark")
tex.cover("Slate", tex.like("slate", color="#5d6470"))
material("Gold", like="foliage", color="#ffdf80", glow="#ffbe4a", power=1.3)
material("Autumn", like="foliage", color="#c8782c")
material("Light", glow="#ffb860", power=12)

def one(name, thing, tris=None, **how):
    a = Asset(name)
    a.add(thing, **how)
    a.done(tris=tris, collide="none")
    return a

def plan(u, v):
    # A ledge to stand on over a level floor.
    a, b = (u - .5125) / .055, (v - .069) / .013
    side = abs(u - .5) * 2
    return .55 / (1 + a * a * a * a + b * b * b * b) + .5 * side * side * side + .02

land = one("SM_Land", world.terrain(1600, 150, "hills", seed=5, tris=500000, plan=plan, pads=[(20, -688, 10)]), mat="Land")
S = world.rock(150, "mount", seed=4)
spire = one("SM_Spire", S, mat="Rock", tris=300000)
castle = one("SM_Castle", world.castle(170, on=S, seed=2, lit=.2))
aqua = one("SM_Aqueduct", world.aqueduct(260, 120, seed=2))
cliffs = [one("SM_Columns_%d" % s, world.rock(h, k, seed=s), mat="Columns", tris=250000) for s, h, k in [(2, 210, "columns"), (6, 160, "splinters")]]
glow = one("SM_GoldTree", world.tree("oak", height=75, seed=3, thick=1.4), mats={"Leaves": "Gold"})
slabs = [one("SM_Slab_%d" % s, world.rock(h, "plateau", seed=s), mat="Rock", tris=60000) for s, h in [(3, 9), (5, 6)]]
lean = one("SM_Standing", world.rock(5, "slab", seed=2), mat="Rock", tris=20000)
bush = one("SM_Bush", world.tree("bush", height=1.6, seed=2), mats={"Leaves": "Autumn"})
round = one("SM_Oak", world.tree("oak", height=16, seed=6))
grass = one("SM_Grass", world.plant("meadow", height=.5, seed=2))

p = world.place(land, eye=(20, -690), look=(10, 60), up=2.4, lens=28)
p.sky("dawn", sun=(-28, 6), air="sea", stars=.4)
p.put(spire, at=(-30, -60))
p.put(castle, same=spire)
p.put(aqua, at=(215, 10), yaw=14)
for x, y, k, yaw in [(-420, 160, 0, 0), (-300, 330, 1, 60), (420, 220, 0, 140), (300, 420, 1, 220), (-120, 520, 0, 200), (120, 600, 0, 20)]:
    p.put(cliffs[k], at=(x, y), yaw=yaw, sink=6)
p.put(glow, at=(-190, -150))
p.put(slabs[0], x=.95, far=12, sink=6)
p.put(slabs[1], x=.78, far=15, sink=4.5)
p.put(lean, x=.86, far=9, rot=(20, 10, 30), sink=1)
p.strew(round, n=1600, slope=(0, 35), clump=.5, keep=9, far=(80, 1500))
p.strew(bush, n=260, slope=(0, 45), on=slabs, clump=.6, scale=(.5, 1.4), far=(7, 90))
p.strew(grass, per_m2=3, slope=(0, 40), far=(0, 120), thin=14, clump=.5, patch=4, tilt=.6)
render("dawn", size=(1600, 900))
