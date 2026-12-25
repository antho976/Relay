# Furniture in four styles, a corner of a room from pieces of the grid, and a whole room in one call.
STYLES = ["medieval", "modern", "worn", "scifi"]

for i, s in enumerate(STYLES):
    room.build("Chair_" + s, room.chair(s), at=(i * 1.2, 0, 0, -25))
    room.build("Table_" + s, room.table(s, "side"), at=(i * 1.2 + .1, 1.1, 0))
render("Chairs", of=[{"of": "SM_Chair_" + s, "at": (i * .85, 0, 0), "yaw": -25} for i, s in enumerate(STYLES)], light="studio", size=(1600, 700))

# A corner: two walls, one with a window that opens, a floor, a cupboard whose doors stand open.
room.build("Wall", room.wall("worn", seed=2), at=[(0, 9, 0), (0, 7, 0, 90)])
room.build("WallWindow", room.wall("worn", "window"), at=(2, 9, 0))
room.build("Window", room.window("worn", open=.6), at=(2, 9, 0))
room.build("Floor", room.floor("worn"), at=[(0, 7, 0), (2, 7, 0)])
room.build("Cupboard", room.cupboard("worn", "cabinet", open=.4), at=(1, 8.7, 0))
render("Corner", light="day", camera={"from": (3.6, 5.2, 1.7), "to": (1.4, 8.6, 1.0), "lens": 28}, size=(1400, 900))

room.whole("tavern", name="Inn")
