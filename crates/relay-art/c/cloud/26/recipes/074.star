# 74. Herbs and mushrooms to gather, some glow
A = [("Fern", world.plant("fern", height=.35, width=.4), {}), ("Shroom", world.plant("mushroom", height=.14, n=5), {}), ("Glowshroom", world.plant("mushroom", height=.18, n=7, seed=4), {"MushroomCap": "GlowCap", "MushroomStem": "GlowStem"}), ("Flower", world.plant("flowers", height=.3, width=.4), {}), ("Moss", world.plant("moss", width=.4), {})]
for n, k, m in A:
    a = Asset("SM_" + n); a.add(k, mats=m); a.done(collide="none")
material("Leaves", like="foliage", color="#3f6a24"); material("Petals", like="petals", color="#7a3fc0"); material("Moss", like="cushion")
material("GlowCap", glow="#30d0ff", power=3, color="#0a3a4a"); material("GlowStem", glow="#207a9a", power=.8, color="#2a5a6a")
render("r", of=[{"of": "SM_" + x[0], "at": (.5 * i, 0, 0)} for i, x in enumerate(A)], light="moon", background="#1b2030", floor="#2b2a20", size=[1200, 600])
