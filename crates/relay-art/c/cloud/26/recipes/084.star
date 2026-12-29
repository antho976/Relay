# 84. A wizard's tower that leans, a round window, books everywhere
a = Asset("SM_WizardTower")
k = world.tower(height=24, width=7, sides=12, roof="spire", lit=.4, seed=3)
a.add(k, rot=(0, 7, 0)); a.add(world.window(height=2.2, width=2.2, ring=True, lights=1, petals=8), at=(0, -3.6, 9), rot=(0, 7, 0))
a.done(collide="mesh")
tex.cover("Stone", "masonry"); tex.cover("Carved", "carved"); tex.cover("Slate", "old tiles")
room.build("Case", room.shelf("medieval", "bookcase", fill=1), at=None)
render("r", of="SM_WizardTower", light="day", background="#7a8a9a", floor="#4a5a3a", size=[700, 1100], camera={"turn": -20, "tilt": 6})
render("books", of="SM_Case", light="soft", background="#2a2622", floor="#4a3a2a", size=[800, 900], camera={"turn": -20, "tilt": 6})
