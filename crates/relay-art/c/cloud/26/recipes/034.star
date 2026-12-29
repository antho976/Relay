# 34. A hydra with five heads that move apart from each other
f = Figure("SK_Hydra")
f.beast("dragon", height=2.2, wings=0, neck=.2, head=.1)
f.texture(tex.body(f, coat="green"), size=2048)
f.done()
render("r", of="SK_Hydra", light="hero", background="#1a1c22", floor="#33302c", size=[1000, 900])
