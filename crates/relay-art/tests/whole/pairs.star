# Pairs of things: the first has the fault its name begins with, the second is much like it and has none: c/check/test.c.
def round(name, seg):
    a = Asset("SM_" + name)
    a.add(solid.lathe([(0, 0), (.08, 0), (.10, .03), (.105, .06), (.10, .09), (.08, .12), (0, .12)], seg=seg), "Steel")
    a.done()
# Nine sides are shaded as if they were round; six have an edge between them, and are meant.
round("coarse_Yes", 9)
round("coarse_No", 6)
# A block with its corner off: no body goes round there.
c = Asset("SM_coarse_Yes_Block")
c.add(solid.sheet([(0, 0), (1, 0), (1, .8), (.8, 1), (0, 1)], [], 1), "Steel")
c.done()
# Sides enough, and a rim that flares: a corner of its profile.
b = Asset("SM_coarse_Yes_Rim")
b.loft([[(r*cos(t*6.283185/48), r*sin(t*6.283185/48), z) for t in range(48)] for (r, z) in [(.2, 0), (.2, .3), (.23, .33), (.23, .36)]], "Steel")
b.done()
def plate(name, rivets):
    a = Asset("SM_" + name)
    a.add(solid.box((.3, .2, .05), at=(0, 0, .025)), "Oak")
    it = solid.box((.2, .1, .002), at=(0, 0, .051))
    row = [solid.ball(.004, at=(x * .06, 0, .052)) for x in (-1, 0, 1)]
    a.add(it, "Steel")
    if rivets:
        a.add(row[0].join(row[1], row[2]), "Steel")
    a.done()
# Rivets that are all one part, as long as the plate they hold.
plate("unfastened_Yes", False)
plate("unfastened_No", True)
