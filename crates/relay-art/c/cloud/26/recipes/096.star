# 96. Magic effects: a fireball, a healing circle, a lightning strike
effect("Fireball", "orb", size=.5, color="fire", mood="wild")
effect("Heal", "ring", size=2, color="nature")
effect("Bolt", "lightning", at=[0, 0, 4], to=[0, 0, 0], strike=True, color="storm")
render("r", of="Fireball", light="none", background="#050304", size=[600, 600])
render("heal", of="Heal", light="none", background="#050304", floor="#2c2824", size=[600, 600])
render("bolt", of="Bolt", light="none", background="#050304", floor="#2c2824", size=[600, 800])
