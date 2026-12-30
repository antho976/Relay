UNIT, SIZE = .08, 1024
MATS = {"Paint": ["paint", "#5f7d64", "#40573f", "#9db89a"], "Pipe": ["steel", "#85888c", "#5a5d61", "#c0c3c7"]}
HAS = ["blotch", "dark", "even", "corners", "enters"]
def make(a, fault):
    s = 10 if fault == "corners" else 72
    prof = path.spline([(0, .1), (.18, .108), (.32, .15), (.36, .24), (.36, .55), (.36, .86), (.32, .95), (.18, .992), (0, 1.0)], 60)
    a.lathe([(max(0, p[0]), p[1]) for p in prof], "Paint", seg=s)
    for z in (.32, .78):
        a.lathe([(.355, z - .02), (.371, z - .02), (.375, z - .016), (.375, z + .016), (.371, z + .02), (.355, z + .02)], "Pipe", seg=s)
    for k in range(4):
        a.add(solid.cyl(.03, .16, at=(.26 * cos(radians(45 + 90 * k)), .26 * sin(radians(45 + 90 * k)), .08), seg=24), "Pipe")
    if fault == "enters":
        a.add(solid.cyl(.08, .4, at=(0, -.4, .6), rot=(90, 0, 0), seg=40), "Paint")
        a.add(solid.cyl(.06, .4, at=(.1, 0, 1.05), seg=40), "Paint")
        a.add(solid.cyl(.1, .3, at=(.38, 0, .5), rot=(0, 90, 0), seg=40), "Paint")
    else:
        a.add(solid.cyl(.05, .2, at=(0, -.42, .6), rot=(90, 0, 0), seg=36), "Pipe")
        a.add(solid.cyl(.085, .03, at=(0, -.365, .6), rot=(90, 0, 0), seg=36).bevel(.004), "Pipe")
        a.add(solid.cyl(.085, .03, at=(0, -.52, .6), rot=(90, 0, 0), seg=36).bevel(.004), "Pipe")
