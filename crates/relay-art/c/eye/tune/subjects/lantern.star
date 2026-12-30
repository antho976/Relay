UNIT, SIZE = .03, 1024
MATS = {"Iron": ["iron", "#4a4b4e", "#303134", "#9a9ca0"], "Brass": ["brass", "#a8823e", "#745825", "#e0bf78"], "Wax": ["wax", "#e0d3b0", "#b8a984", "#f5edd4"]}
HAS = ["blotch", "wear", "dark", "even", "sharp", "corners"]
def make(a, fault):
    b, s = 0 if fault == "sharp" else .0015, 9 if fault == "corners" else 40
    a.add(solid.box((.16, .16, .02), at=(0, 0, .01), bev=b), "Iron")
    a.add(solid.box((.13, .13, .012), at=(0, 0, .026), bev=b), "Brass")
    for x in (-.06, .06):
        for y in (-.06, .06):
            a.add(solid.box((.012, .012, .2), at=(x, y, .13), bev=b), "Iron")
    for z in (.08, .18):
        for t in (0, 90):
            a.add(solid.box((.12, .006, .006), at=(0, -.06, z), bev=min(b, .001)).add(solid.box((.12, .006, .006), at=(0, .06, z), bev=min(b, .001))).move(rot=(0, 0, t)), "Iron")
    a.add(solid.cyl(.03, .09, at=(0, 0, .075), seg=s), "Wax")
    a.add(solid.cyl(.1, .06, r2=.03, at=(0, 0, .262), seg=4, rot=(0, 0, 45)), "Iron")
    a.add(solid.cyl(.035, .03, at=(0, 0, .3), seg=s), "Brass")
    a.add(solid.tube(path.circle(.035, n=9 if fault == "corners" else 48), .004, seg=14, closed=True).move(rot=(90, 0, 0), at=(0, 0, .345)), "Brass")
