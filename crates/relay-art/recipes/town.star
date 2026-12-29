# An old town on a hill by a river: its streets and square by a seed, houses that face them, lamps, trees, signposts, and the roads that come in,
# one over a bridge of stone.
tex.cover("Grass", "valley")
land = world.terrain(300, 9, "hills", seed=5, res=513,
    streams=[{"at": [(-140, -110), (-105, -20), (-125, 60), (-110, 145)], "width": 7, "falls": 0}],
    roads=[
        {"at": (0, 0), "kind": "town", "size": 150, "style": "old", "seed": 2},
        {"at": [(-148, -60), (-90, -20), (0, 0)], "kind": "asphalt", "bridge": "stone"},
        {"at": [(140, 90), (80, 60), (0, 0)], "kind": "gravel"},
        {"at": [(-60, -128), (0, -112), (70, -122), (140, -90)], "kind": "wall"}])
ground = Asset("SM_Land")
ground.add(land, "Grass")
ground.done()
roads = Asset("SM_Roads")
roads.add(world.roads(land))
roads.done(lods="auto", collide="mesh")
river = Asset("SM_River")
river.add(world.water(land))
river.done(collide="none")
def house(k, kind, front):
    a = Asset("SM_House%d" % k)
    a.add(world.house(kind, seed=k, front=front, shop=k == 1))
    a.done(lods="auto")
    return a
homes = [house(1, "timber", "gable"), house(2, "stone", "eaves"), house(3, "brick", "gable"), house(4, "plaster", "eaves"), house(5, "timber", "eaves")]
lamp = Asset("SM_Lamp")
lamp.add(world.prop("lamp"))
lamp.done()
tree = Asset("SM_Tree")
tree.add(world.tree("oak", height=7))
tree.done(collide="none", lods="auto")
post = Asset("SM_Signpost")
post.add(world.sign("MILL|HARBOUR 3|CHURCH", post=2.7))
post.done("mesh")
p = world.place(ground, eye=(17, -15), look=(-10, 8), up=5, lens=22, wild=0)
p.sky("fair", sun=(50, 35))
p.put(roads)
p.put(river)
p.town(homes, lamps=lamp, trees=tree, signs=post)
render("square", size=(1280, 720))
render("town", camera={"from": (-95, -120, 95), "to": (0, 0, 0), "lens": 30}, size=(1280, 800))
