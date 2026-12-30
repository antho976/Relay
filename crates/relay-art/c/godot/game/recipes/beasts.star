# Four legs with a coat, wings, and two hundred fish that their material alone moves.
f = Figure("SK_Wolf"); f.beast("wolf"); f.texture(tex.body(f), size=1024); f.done(lods=[.4])
f.clip("Idle", loop=True).idle()
f.clip("Walk", loop=True).walk(1.2)
f.clip("Bite").strike("bite")
g = Figure("SK_Crow"); g.bird("crow"); g.texture(tex.body(g, coat="hooded"), size=1024); g.done()
for act in ["idle", "walk", "flap"]: g.clip(act.title()).bird(act)
h = Asset("SM_Shoal"); h.add(world.shoal("sardine", many=200, form="ball")); h.done(collide="none")
