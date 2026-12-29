# What the first fisherman was: loose trousers on braces stuffed into tall boots.
f = Figure("SK_T2")
f.human(height=1.72, masc=.95, muscle=.45, weight=.55, age=70, seed=3, face="old, gaunt, big nose, hooded eyes, deep-set eyes, thin lips")
f.twist(fingers=True)
f.shoes("riding", "Rubber", high=.8, loose=.012, cuff=.07, heel=.02, straps=0)
f.add(cloth.wear("shirt", on=f, fabric="knit", fit="loose", plain=True, sleeve="long"), "Jersey")
f.add(cloth.wear("trousers", on=f, fabric="canvas", fit="loose", braces=True), "Oilskin")
f.done(lods=[])
f.clip("Idle", loop=True).idle(2)
