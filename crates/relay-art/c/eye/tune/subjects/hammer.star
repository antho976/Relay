UNIT, SIZE = .02, 1024
MATS = {"Steel": ["steel", "#8a8d92", "#5c5f64", "#c9ccd1"], "Walnut": ["walnut", "#6d4a30", "#46301f", "#9d7350"], "Leather": ["leather", "#4a3020", "#2e1d13", "#7a573e"]}
HAS = ["blotch", "wear", "dark", "even", "grain", "sharp", "enters"]
def make(a, fault):
    b = 0 if fault == "sharp" else .0025
    head = solid.box((.05, .13, .05), at=(0, 0, .3), bev=b)
    if fault == "enters":
        a.add(solid.ball((.04, .06, .035), at=(0, 0, .3), seg=48), "Steel")
        a.add(solid.cyl(.02, .1, at=(0, -.07, .3), rot=(90, 0, 0), seg=40), "Steel")
        a.add(solid.cyl(.014, .1, at=(0, .07, .3), rot=(90, 0, 0), seg=40), "Steel")
    else:
        a.add(head, "Steel")
        a.add(solid.box((.058, .03, .058), at=(0, -.075, .3), bev=b), "Steel")
        a.add(solid.box((.036, .03, .036), at=(0, .07, .3), bev=b), "Steel")
    a.add(solid.cyl(.017, .34, at=(0, 0, .16), seg=32).move(scale=(.8, 1.1, 1)), "Walnut")
    a.add(solid.cyl(.0175, .1, at=(0, 0, .05), seg=32).move(scale=(.86, 1.16, 1)), "Leather")
