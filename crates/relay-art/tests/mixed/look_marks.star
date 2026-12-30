# The guide's own marks in a drawn game: the line round a wall stands off from it, and a mark lies on the wall.
look("toon")
wall = Asset("SM_Wall"); wall.box((6, .3, 3), at=(0, 0, 1.5), mat="Plaster"); wall.done()
ground = Asset("SM_Ground"); ground.box((8, 6, .2), at=(0, -2, -.1), mat="Asphalt"); ground.done()
put(wall, (0, 0, 0)); put(ground, (0, 0, 0))
put(tex.decal("T_Muck", "dirt", like="foot"), n=4, where="foot")
put(tex.decal("T_Help", "writing", text="KEEP OUT"), at=(0, -.15, 1.7))
put(tex.decal("T_Steps", "footprint"), along=[(-3, -2), (0, -1), (3, -2)])
