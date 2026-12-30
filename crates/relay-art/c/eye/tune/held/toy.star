UNIT, SIZE = .04, 1024
MATS = {"Red": ["plastic", "#b5433a", "#7d2b25", "#e08a80"], "White": ["plastic", "#d8d5cc", "#a8a59c", "#8f8c84"], "Black": ["rubber", "#2f2f31", "#1c1c1e", "#6d6d70"]}
HAS = ["blotch", "wear", "dark", "even", "sharp", "corners", "enters"]
def make(a, fault):
    b, s = 0 if fault == "sharp" else .006, 9 if fault == "corners" else 48
    a.add(solid.box((.16, .1, .16), at=(0, 0, .2), bev=b), "Red")
    a.add(solid.box((.12, .09, .1), at=(0, 0, .345), bev=b), "White")
    a.add(solid.box((.09, .006, .05), at=(0, -.05, .205), bev=min(b, .002)), "White")
    for x in (-.03, .03):
        a.add(solid.cyl(.014, .012, at=(x, -.048, .355), rot=(90, 0, 0), seg=s), "Black")
    if fault == "enters":
        for x in (-1, 1):
            a.add(solid.tube(path.spline([(x * .06, 0, .25), (x * .12, 0, .24), (x * .14, -.02, .14)], 20), .024, seg=32), "Red")
            a.add(solid.tube(path.spline([(x * .04, 0, .16), (x * .05, 0, .08), (x * .05, -.01, .0)], 20), .026, seg=32), "Red")
    else:
        for x in (-1, 1):
            a.add(solid.cyl(.03, .02, at=(x * .088, 0, .245), rot=(0, 90, 0), seg=s), "Black")
            a.add(solid.box((.035, .05, .13), at=(x * .115, 0, .2), bev=b), "White")
            a.add(solid.box((.05, .06, .1), at=(x * .045, 0, .07), bev=b), "White")
            a.add(solid.box((.06, .1, .03), at=(x * .045, -.015, .015), bev=b), "Black")
    a.add(solid.box((.1, .006, .07), at=(0, .05, .21), bev=min(b, .002)), "White")
    for k in range(3):
        a.add(solid.box((.07, .006, .008), at=(0, .054, .19 + k * .02), bev=min(b, .001)), "Black")
    a.add(solid.cyl(.004, .06, at=(0, 0, .42), seg=16), "Black")
    a.add(solid.ball(.011, at=(0, 0, .455), seg=9 if fault == "corners" else 32), "Red")
