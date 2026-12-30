# Glass and water in cubes, beside stone in cubes.
look("voxel")
land = world.terrain(80, 9, "valley", seed=22, res=257, tris=8000, streams=[(20, 25)])
a = Asset("SM_Brook"); a.add(world.water(land)); a.done(collide="none")
room.build("Pane", room.window("medieval", "leaded"), at=None)
