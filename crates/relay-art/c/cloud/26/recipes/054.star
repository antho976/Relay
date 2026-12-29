# 54. A dagger that drips poison
d = forge.dagger("kris", dress="fine")
a = Asset("SM_PoisonDagger")
a.add(d.move(rot=(90, 0, 0)))
for y in [-.14, -.20, -.26]:
    a.spill("Poison", (0, y, 1), runs=2, wide=.012, long=.05, pool=.02)
a.texture(forge.paint(d), size=2048)
material("Poison", like="gem", color="#5ad02a", glow="#3aa010", power=.8)
a.done()
render("r", of="SM_PoisonDagger", light="studio", background="#22262a", size=[900, 700], camera={"turn": -50, "tilt": 45})
