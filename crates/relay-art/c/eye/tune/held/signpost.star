UNIT, SIZE = .05, 1024
MATS = {"Wood": ["pine", "#8b7c68", "#5f5344", "#b5a68f"], "Stone": ["stone", "#87857e", "#5d5b56", "#b3b1a9"]}
HAS = ["blotch", "wear", "dark", "even", "grain", "sharp", "corners"]
def make(a, fault):
    b = 0 if fault == "sharp" else .005
    a.add(solid.cyl(.05, 1.7, r2=.042, at=(0, 0, .85), seg=9 if fault == "corners" else 28), "Wood")
    for z, x, t in ((1.45, .24, 0), (1.2, -.22, 180)):
        arrow = solid.sheet([(-.3, -.075), (.24, -.075), (.33, 0), (.24, .075), (-.3, .075)], [], .026)
        arrow = arrow.move(rot=(90, 0, 0))
        a.add((arrow.bevel(b) if b else arrow).move(rot=(0, 0, t), at=(x, -.05, z)), "Wood")
    a.add(solid.cyl(.17, .14, at=(0, 0, .05), seg=9 if fault == "corners" else 40).rough(.012, .08, seed=4) if fault != "corners" else solid.cyl(.17, .14, at=(0, 0, .05), seg=9), "Stone")
