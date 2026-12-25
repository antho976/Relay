# The floor of an old forest: roots and stumps in moss, ferns, fallen leaves, light through the crowns.
tex.cover("Land", "forest")
tex.cover("Rock", "mossy cliff")
tex.cover("Bark", "mossy bark")
material("Fallen", like="foliage", color="#8a4d1c")
material("Wood", like="wood", color="#7a5836")
material("Fern", like="foliage", color="#4f7a24")
def one(name, thing, tris=None, **how):
    a = Asset(name)
    a.add(thing, **how)
    a.done(tris=tris, collide="none")
    return a
land = one("SM_Land", world.terrain(320, 16, "hills", seed=3, tris=900000), mat="Land")
oaks = [one("SM_Oak_%d" % s, world.tree("oak", height=h, seed=s, roots=1.2, clear=.45, gnarl=1.4)) for s, h in [(1, 24), (2, 19), (5, 27)]]
log = one("SM_Log", world.plant("log", height=.9, width=10, seed=2))
snag = one("SM_Snag", world.plant("snag", height=2.3, width=1.15, seed=4))
litter = one("SM_Litter", world.plant("litter", seed=2), mats={"Leaves": "Fallen"})
ferns = [one("SM_Fern_%d" % s, world.plant("fern", height=h, seed=s), mats={"Leaves": "Fern"}) for s, h in [(1, .75), (2, .5), (4, .95)]]
dry = one("SM_Fern_Dry", world.plant("fern", height=.45, seed=7), mats={"Leaves": "Fallen"})
moss = one("SM_Moss", world.plant("moss", height=.12, width=.6, seed=1))
shroom = one("SM_Shroom", world.plant("mushroom", height=.12, seed=3))
young = [one("SM_Young_%d" % s, world.tree(k, height=h, seed=s)) for s, k, h in [(1, "maple", 3.2), (2, "birch", 4.5), (3, "bush", 1.3)]]
stones = [one("SM_Stone_%d" % s, world.rock(z, "boulder", seed=s), mat="Rock", tris=20000) for s, z in [(1, 1.6), (2, .7), (3, 2.6)]]
grass = one("SM_Grass", world.plant("meadow", height=.3, seed=2))
p = world.place(land, eye=(0, -14), look=(3, 20), up=1.35, lens=26)
p.sky("fair", sun=(-48, 42), air="misty", warm=.6, clouds=.15)
p.put(oaks[0], x=.80, far=10)
p.put(snag, x=.36, far=8.5)
p.put(log, x=.53, far=14, yaw=64, lean=1)
p.strew({oaks[0]: 1, oaks[1]: 2, oaks[2]: 1}, n=430, keep=8, off={snag: 13}, scale=(.7, 1.15), sight=snag)
p.strew({young[0]: 2, young[1]: 1, young[2]: 3}, n=1100, clump=.7, patch=18, keep=1.5, off={snag: 4, log: 1}, scale=(.5, 1.2), sight=snag)
p.strew({stones[0]: 2, stones[1]: 4, stones[2]: 1}, n=1600, clump=.6, patch=8, tumble=True, sink=.15)
p.strew({ferns[0]: 3, ferns[1]: 3, ferns[2]: 1, dry: 1.4}, per_m2=1.3, far=(0, 90), clump=.7, patch=5, keep=.35, scale=(.5, 1.35), tilt=.5, off={snag: .5, log: .3})
p.strew(moss, per_m2=1.2, far=(0, 40), clump=.7, patch=4, on=stones, tilt=1)
p.strew(litter, per_m2=2.6, clump=.4, patch=4, far=(0, 26), tilt=1)
p.strew(shroom, n=6000, clump=.9, patch=1.2, near={snag: 1.6, log: 1.2})
p.strew(grass, per_m2=1.4, clump=.8, patch=5, far=(0, 40), thin=9)
render("floor", size=(1600, 900))
