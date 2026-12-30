f = Figure("SK_Trout"); f.fish("trout", size=1024); f.clip("Cruise", loop=True).swim("cruise")
v = Figure("SK_Viper"); v.serpent("viper"); v.texture(tex.body(v, coat="gaboon"), size=1024); v.clip("Slide", loop=True).serpent("slide")
a = Asset("SM_Sardines"); a.add(world.shoal("sardine", many=60, form="ball")); a.done()
o = Asset("SM_Falls"); o.add(world.falls(height=6, width=2)); o.done(collide="none")
