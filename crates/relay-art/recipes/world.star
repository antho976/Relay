# What `world.` grows and builds from one call each: art_spec("generators") lists it all.

# The pictures every piece here wears. A tile named T_<Material> repeats over all that is of that material.
tex.tile("T_Bark", tex.like("bark"), size=1024, metres=1)
tex.tile("T_Leaves", tex.like("leaf"), size=256, metres=1)
tex.tile("T_Grass", tex.like("grass"), size=256, metres=1)
tex.tile("T_Stone", tex.like("stone", moss=.2), size=1024, metres=2)
tex.tile("T_Wood", tex.like("wood", kind="weathered"), size=1024, metres=1)

def one(name, thing, collide="hull", **o):
    a = Asset(name)
    a.add(thing, **o)
    a.done(collide=collide, lods="auto")

# Land with rivers in it, level where the house stands, for Unreal's Landscape too (`name=`).
land = Asset("SM_Valley")
land.add(world.terrain(800, height=140, kind="valley", seed=4, pads=[(60, 40, 30)], name="Valley"), "Land")
land.texture({"Land": tex.like("land", kind="temperate")}, size=2048)
land.done(collide="none")

one("SM_Oak", world.tree("oak", height=11, seed=2))
one("SM_Pine", world.tree("pine", height=16, seed=5))
one("SM_Birch", world.tree("birch", height=9, seed=3))
one("SM_Bush", world.tree("bush", height=1.4, seed=1))
for i in range(3):
    one("SM_Grass_%d" % i, world.plant("grass", height=.5, seed=i), collide="none")
one("SM_Fern", world.plant("fern", seed=2), collide="none")

# Rocks are painted: their pictures are baked from the fine stone they were thinned from.
for name, kind, size in [("SM_Boulder", "boulder", 1.6), ("SM_Crag", "crag", 2.4), ("SM_Cliff", "cliff", 9)]:
    rock = Asset(name)
    rock.add(world.rock(size, kind, seed=7), "Rock")
    rock.texture({"Rock": tex.like("limestone", moss=.25)}, size=2048 if size > 2 else 1024)
    rock.done(collide="hull" if kind != "cliff" else "convex", lods="auto")

# A cottage from pieces that meet: each starts at x = 0, so the next stands at the last one's length.
L, W, H = 6, 4.4, 2.6
house = Asset("SM_Cottage")
house.add(world.wall("timber", length=L, height=H, door=(1.6, 1, 2.05), window=(4.3, .9, 1, .95)), at=(0, -W / 2, 0))
house.add(world.wall("timber", length=L, height=H, window=True, seed=2), at=(L, W / 2, 0), rot=(0, 0, 180))
for x, turn in [(0, 90), (L, 90)]:
    house.add(world.wall("rubble", length=W, height=H, gable=2, thick=.32, seed=3 + x), at=(x, -W / 2, 0), rot=(0, 0, turn))
house.add(world.roof("shingle", length=L + .9, span=W, height=2, age=.35), at=(-.45, 0, H + .17))
house.add(world.floor("planks", length=L, width=W), at=(0, -W / 2, 0))
house.done(collide="mesh")

# What years leave of a wall, ivy on it, and a colonnade.
wall = world.wall("ashlar", length=6, height=3.6, window=(2, .9, 1.5, 1), arch=True, age=.75, seed=5)
ruin = Asset("SM_Ruin")
ruin.add(wall)
ruin.add(world.ivy(wall.solid("Mortar"), height=2.4, width=2.2, at=(4.6, -.3, 0), seed=2))
for i, age in enumerate([.2, .8, .3]):
    ruin.add(world.column("doric", height=3.4, age=age, seed=i), at=(1 + 2 * i, -2.4, 0))
ruin.done(collide="mesh")

for i in range(2):
    one("SM_Barrel_%d" % i, world.prop("barrel", seed=i, age=.2 + .5 * i))
one("SM_Chest", world.prop("chest", seed=1), collide="box")
one("SM_Crate", world.prop("crate", seed=2), collide="box")
one("SM_Potion", world.prop("bottle", style="potion", seed=3))
one("SM_Amphora", world.prop("pot", style="amphora", seed=1), collide="convex")
