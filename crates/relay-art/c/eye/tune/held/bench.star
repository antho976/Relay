UNIT, SIZE = .06, 1024
MATS = {"Pine": ["pine", "#b08a5a", "#7d5c38", "#d8b98a"], "Iron": ["iron", "#4c4d50", "#303134", "#9a9b9e"]}
HAS = ["blotch", "wear", "dark", "even", "sharp", "twins"]
def make(a, fault):
    b = 0 if fault == "sharp" else .004
    for k in range(4):
        a.add(solid.box((1.4, .09, .03), at=(0, -.15 + k * .1, .45), bev=b), "Pine")
    for k in range(3):
        a.add(solid.box((1.4, .025, .08), at=(0, .2 + k * .02, .58 + k * .1), rot=(-10, 0, 0), bev=b), "Pine")
    for x in (-.55, .55):
        a.add(solid.box((.05, .4, .03), at=(x, 0, .42), bev=min(b, .003)), "Iron")
        a.add(solid.box((.05, .03, .42), at=(x, -.17, .21), bev=min(b, .003)), "Iron")
        a.add(solid.box((.05, .03, .85), at=(x, .235, .42), rot=(-6, 0, 0), bev=min(b, .003)), "Iron")
    if fault == "twins":
        for x in (-.4, 0, .4):
            a.add(solid.ball((.14, .1, .09), seg=40).rough(.05, .14, seed=2), "Iron", at=(x, -.02, .53))
