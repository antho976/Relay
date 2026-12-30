UNIT, SIZE = .06, 1024
MATS = {"Oak": ["oak", "#8a6240", "#5d4028", "#bd9262"], "Iron": ["iron", "#4f5054", "#333437", "#a0a2a6"]}
HAS = ["blotch", "wear", "dark", "even", "sharp", "blank"]
def make(a, fault):
    b = 0 if fault == "sharp" else .003
    if fault == "blank":
        a.add(solid.box((.7, .4, .36), at=(0, 0, .2), bev=b), "Oak")
        a.add(solid.box((.72, .42, .1), at=(0, 0, .44), bev=b), "Oak")
        a.add(solid.box((.06, .02, .08), at=(0, -.21, .4), bev=.002), "Iron")
        return
    for z in range(3):
        for y in (-.19, .19):
            a.add(solid.box((.68, .022, .112), at=(0, y, .07 + z * .117), bev=b), "Oak")
        for x in (-.33, .33):
            a.add(solid.box((.022, .356, .112), at=(x, 0, .07 + z * .117), bev=b), "Oak")
    a.add(solid.box((.66, .36, .02), at=(0, 0, .03), bev=b), "Oak")
    for y in range(4):
        a.add(solid.box((.7, .102, .026), at=(0, -.156 + y * .104, .385), bev=b), "Oak")
    for x in (-.24, .24):
        a.add(solid.box((.045, .43, .006), at=(x, 0, .401), bev=min(b, .002)), "Iron")
        for y in (-.206, .206):
            a.add(solid.box((.045, .006, .36), at=(x, y, .19), bev=min(b, .002)), "Iron")
            for z in (.07, .19, .31):
                a.add(solid.ball(.009, at=(x, y * 1.018, z), seg=20), "Iron")
    a.add(solid.box((.09, .012, .11), at=(0, -.212, .33), bev=min(b, .003)).cut(solid.cyl(.008, .1, at=(0, -.212, .335), rot=(90, 0, 0))), "Iron")
