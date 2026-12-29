a = Asset("SM_Sign"); a.add(solid.box((.4, .02, .2)), "Tube"); a.add(solid.box((.1, .02, .1), at=(.4, 0, 0)), "Lamp"); a.add(solid.box((.1, .02, .1), at=(.6, 0, 0)), "Still")
material("Tube", glow="#ff3020", power=6, live="flicker", every=2, late=.5)
material("Lamp", glow="#20ff40", live=[(0, 1), (.5, 0), (2, .25)], every=3)
material("Still", glow="#20ff40"); a.done()
