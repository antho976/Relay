# Things whose farther versions the tool chose itself (lods="auto"), and an export refused: the drawer's last had no front, the tuft's was one flower.
# c/check/test.c: each has farther versions, and none of them lost most of a stuff.
room.build("Table", room.table("scifi", "side"), size=256)
a = Asset("SM_Tuft")
a.add(world.plant("flowers", height=.17, width=.55, n=30, seed=92))
a.done(collide="none", lods="auto")
