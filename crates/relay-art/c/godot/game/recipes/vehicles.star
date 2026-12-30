f = Figure("SK_Car"); f.vehicle("car", color="#8a1c1c")
g = Figure("SK_Tank"); g.vehicle("tank", state="dirty", tris=40000)
a = Asset("SM_Wreck"); a.add(forge.vehicle("car", state="wrecked", tris=30000)); a.done(collide="hull")
