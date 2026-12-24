# A street of an old town at night, in the rain: its kerb, gutters, goods, ropes and the houses at its end come by themselves.
tex.cover("Street", "cobbles")
land = Asset("SM_Land")
land.add(world.terrain(160, 1, "hills", seed=3), "Street")
land.done()
def house(k, kind, front):
    a = Asset("SM_House%d" % k)
    a.add(world.house(kind, seed=k, front=front, lit=.5, shop=k == 1))
    a.done()
    return a
homes = [house(1, "timber", "gable"), house(2, "stone", "eaves"), house(3, "brick", "gable"), house(4, "plaster", "eaves")]
p = world.place(land, eye=(0, -4), look=(1, 40), up=1.6, lens=26)
p.sky("night")
p.rain(.8)
p.row(homes, [(0, -12), (1, 14), (4, 50)], wide=7)
render("street", size=(1280, 720), effects=[{"kind": "rain"}])
