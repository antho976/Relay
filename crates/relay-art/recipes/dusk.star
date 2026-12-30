# A tree hundreds of metres high, bent over a castle, gold in its split trunk; the sun low behind; cliffs, aqueducts and towers going off into mist.
tex.cover("Land", "alpine")
tex.cover("Rock", "cliff")
tex.cover("Stone", "masonry")
tex.cover("Carved", "carved")
tex.cover("Slate", tex.like("slate", color="#333c48"))
tex.cover("Bark", "bark")
tex.cover("Pale", tex.like("bark", kind="dead"))
material("Heart", glow="#ff9a1e", power=26)
def one(name, thing, tris=None, **how):
    a = Asset(name)
    a.add(thing, **how)
    a.done(tris=tris, collide="none")
    return a
def deep(u, v):
    # A gorge before the castle, mountains at both sides, and a ledge to stand on.
    side = abs(u - .5) * 2
    a, b = (u - .475) / .045, (v - .098) / .012
    return .03 + .55 * side * side * side + .42 / (1 + a * a * a * a + b * b * b * b) + .08 * v
land = one("SM_Land", world.terrain(2000, 330, "mountains", seed=12, tris=700000, plan=deep, pads=[(-50, -799, 11)]), mat="Land")
M = world.rock(150, "mount", seed=9)
mount = one("SM_Mount", M, mat="Rock", tris=400000)
keep = one("SM_Castle", world.castle(170, on=M, lit=.5, seed=3))
tree = one("SM_Giant", world.tree("giant", height=430, width=560, seed=6, heart=.75, lean=(150, 0), gnarl=1.2))
walls = [one("SM_Wall_%d" % s, world.rock(h, k, seed=s), mat="Rock", tris=250000) for s, h, k in [(2, 260, "wall"), (5, 230, "splinters"), (8, 280, "tower")]]
aqua = one("SM_Aqueduct", world.aqueduct(420, 110, seed=2))
watch = [one("SM_Tower_%d" % s, world.tower(h, seed=s, roof=r)) for s, h, r in [(1, 60, "battlements"), (2, 84, "spire")]]
pines = [one("SM_Spruce_%d" % s, world.tree("spruce", height=h, seed=s)) for s, h in [(4, 30), (9, 19)]]
edge = one("SM_Edge", world.rock(16, "slab", seed=8), mat="Rock", tris=80000)
roots = [one("SM_Roots_%d" % s, world.plant("rootfall", height=h, width=w, seed=s)) for s, h, w in [(1, 5, 8), (2, 3, 6)]]
old = one("SM_Old", world.tree("dead", height=8, seed=5, roots=1.4, gnarl=1.8, thick=1.5))
p = world.place(land, eye=(-50, -800), look=(-20, -100), up=2.2, lens=21)
p.sky("dusk", sun=(4, 5), air={"like": "valley", "far": 1500, "mist": 90, "thick": 420}, clouds=.6, size=1.4)
p.put(mount, at=(45, -300), sink=6)
p.put(keep, same=mount)
p.put(tree, at=(-150, -180), sink=8)
p.put(aqua, at=(330, -200), yaw=24)
p.put(aqua, at=(-420, 260), yaw=-14)
p.put(watch[0], at=(230, -240))
p.put(watch[1], at=(-310, -260))
p.put(watch[0], at=(430, 330))
for x, y, k, yaw in [(-560, 120, 0, 20), (560, 60, 1, 160), (-420, 520, 2, 0), (420, 560, 0, 30), (120, 760, 1, 0), (-160, 860, 0, 80), (700, 420, 2, 200), (-760, 460, 1, 300)]:
    p.put(walls[k], at=(x, y), yaw=yaw, sink=10)
p.put(old, x=.93, far=9.5, sink=.2)
p.strew({pines[0]: 2, pines[1]: 3}, n=14000, slope=(0, 40), clump=.85, patch=80, keep=4, scale=(.5, 1.3), far=(50, 2000), sight=keep, off={keep: 6})
mead = [one("SM_Mead_%d" % s, world.plant("meadow", height=.6, seed=s)) for s in [1, 2]]
stones = [one("SM_Stone_%d" % s, world.rock(z, k, seed=s), mat="Rock", tris=30000) for s, z, k in [(1, 1.5, "boulder"), (2, .5, "crag"), (3, 3.2, "crag")]]
web = one("SM_Roots", world.plant("roots", height=.5, width=4.5, seed=4), mats={"Bark": "Pale"})
p.strew({stones[0]: 2, stones[1]: 6, stones[2]: 1}, n=240, far=(4, 60), clump=.7, patch=8, tumble=True, sink=.35)
p.strew(web, n=60, far=(4, 40), clump=.5, patch=6, tilt=1, scale=(.5, 1.3))
p.strew({mead[0]: 1, mead[1]: 1}, per_m2=3.5, slope=(0, 45), far=(0, 90), thin=14, clump=.55, patch=4, tilt=.6, scale=(.5, 1.3))
render("dusk", size=(1600, 900))
