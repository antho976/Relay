# What a check says of a fault, and where: c/check/test.c. Every part goes in through one def, whose line is the same for all of them.
def put(s, mat):
    a.add(s, mat)
a = Asset("SM_Told")
put(solid.box((.0058, .0040, .098), at=(.1, 0, .05), bev=.0003).grooves(every=.0016, axis="z", w=.0008, deep=.0009), "Steel")
tube = solid.lathe([(0, .01), (.02, .01), (.02, .11), (0, .11)], seg=128)
word = solid.text("Marlow", size=.006, t=.001, mid=True).move(rot=(90, 0, 0)).move(at=(0, -.03, .06))
put(tube.cut(word.dense(.0008).wrap(tube, offset=-.0004, way=(0, 1, 0))), "Brass")
put(solid.box((.02, .02, .02), at=(.03, .03, .02)), "Wood")
put(solid.box((.02, .02, .02), at=(.05, .05, .02)), "Wood")
a.done()
