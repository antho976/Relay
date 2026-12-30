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
def pot(name, prof):
    a = Asset("SM_" + name)
    a.add(solid.lathe(prof, seg=24), "Steel")
    a.done(collide="none")
# A wall one point thick is open at both its ends; one that comes back to its first point is a ring.
pot("unclosed_Yes", [(.02, 0), (.03, .01), (.02, .05)])
pot("unclosed_No", [(.02, 0), (.03, .01), (.02, .05), (.018, .05), (.028, .01), (.018, 0), (.02, 0)])
def frame(name, bev):
    a = Asset("SM_" + name)
    a.add(solid.sheet([(0, 0), (.05, 0), (.05, .05), (0, .05)], [[(.001, .001), (.049, .001), (.049, .049), (.001, .049)]], .003, bev=bev), "Steel")
    a.done(collide="none")
# A rim a millimetre wide has no room for a round edge of more than half that on both its sides.
frame("bev_Yes", .0012)
frame("bev_No", .0003)
def tag(name, thin):
    a = Asset("SM_" + name)
    t = solid.sheet([(0, 0), (.06, 0), (.06, .04), (0, .04)], [], .0006).dense(.004).lattice(lambda u, v, w: (0, 0, .004 * max(u - .8, 0) * 5), n=6)
    a.add(t.fewer(error=.00004) if thin else t, "Steel")
    a.done(collide="none")
tag("dense_Yes", False)
tag("dense_No", True)
# What was knocked out of a stone is rough, and no round of few sides.
a = Asset("SM_coarse_No_Hit")
a.add(solid.box((.4, .4, .4), at=(0, 0, .2)).dents(at=[(.2, .05, .22), (-.2, -.2, .4)], size=.14, of="stone", seed=2), "Stone")
a.done(collide="none")
