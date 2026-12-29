# What lives in the sea: a shoal that its material moves, and one fish that stands still.
a = Asset("SM_Shoal")
a.add(world.shoal("sardine", many=12))
a.done()
b = Asset("SM_Perch")
b.add(world.fish("perch", tris=5000))
b.done()
