# Pairs of things: the first has the fault its name begins with, the second is much like it and has none: c/check/test.c.
def round(name, seg):
    a = Asset("SM_" + name)
    a.add(solid.lathe([(0, 0), (.08, 0), (.10, .03), (.105, .06), (.10, .09), (.08, .12), (0, .12)], seg=seg), "Steel")
    a.done()
# Nine sides are shaded as if they were round; six have an edge between them, and are meant.
round("coarse_Yes", 9)
round("coarse_No", 6)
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
# Letters that all slid off the middle of their keys, and studs that stand round theirs.
yes = Asset("SM_off_centre_Yes")
no = Asset("SM_off_centre_No")
for k in range(4):
    for a in (yes, no):
        a.box((.02, .02, .008), at=(k * .024, 0, .004), mat="Ivory")
        a.box((.024 * 4, .02, .003), at=(.036, 0, -.0014), mat="Oak") if not k else None
    yes.add(solid.text("A", size=.009, t=.0006, mid=True), "Ink", at=(k * .024 + .004, .002, .0078))
    no.add(solid.text("A", size=.009, t=.0006, mid=True), "Ink", at=(k * .024 + (.004 if k % 2 else -.004), (.002 if k < 2 else -.002), .0078))
yes.done()
no.done()
