# Shapes to begin from, coarse and joined to one another, one of them drawn on, one set on a solid, one larger than it is laid down.
b = start("body", "sea cucumber", size=.3).set(start("horn", "goat"), "eye", both=True).set(start("flower", "tulip", long=.2), "front")
a = Asset("SM_Begun")
a.add(b, "Clay").add(solid.box((.2, .2, .1), at=(.4, 0, 0)).set(start("ear"), (.4, 0, .05), size=.1), "Clay")
a.add(start("mushroom", size=.2, at=(-.3, 0, 0)).draw([(.01, -.004, [(-.3, -.05, .12), (-.27, -.05, .12)])]), "Clay")
a.done(tris=4000)
