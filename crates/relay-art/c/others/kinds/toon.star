look("toon", palette="autumn")
a = Asset("SM_Barrel"); a.add(world.prop("barrel")); a.done(lods="auto")
f = Figure("SK_Toon"); f.human(); f.add(cloth.wear("shirt", on=f), "Linen"); f.add(cloth.wear("trousers", on=f), "Wool"); f.hair("bob"); f.done(); f.clip("Walk", loop=True).walk(1.4)
