UNIT, SIZE = .1, 1024
MATS = {"Stone": ["stone", "#8f8b80", "#625f57", "#bdb9ad"], "Oak": ["oak", "#866142", "#5b402a", "#b48d66"]}
HAS = ["blotch", "wear", "dark", "even", "sharp", "twins", "grain"]
def make(a, fault):
    b = 0 if fault == "sharp" else .012
    r = Rng("well")
    for z in range(4):
        for k in range(12):
            t = 30 * k + (15 if z % 2 else 0)
            brick = solid.box((.27 + r.uniform(-.01, .01), .16, .135), bev=b)
            if fault != "sharp":
                brick = brick.dense(.045).rough(.02, .12, seed=5 if fault == "twins" else z * 12 + k)
            a.add(brick, "Stone", at=(.55 * sin(radians(t)), -.55 * cos(radians(t)), .07 + z * .14), rot=(0, 0, t))
    if fault == "twins":
        for k in range(4):
            a.add(solid.ball((.2, .16, .13), seg=40).rough(.07, .2, seed=9), "Stone", at=(-.75 + k * .48, -.95, .08))
    for x in (-.5, .5):
        a.add(solid.box((.08, .08, 1.4), at=(x, 0, 1.0), bev=min(b, .006)), "Oak")
    a.add(solid.box((1.3, .07, .07), at=(0, 0, 1.68), bev=min(b, .006)), "Oak")
    for y in (-1, 1):
        for k in range(5):
            a.add(solid.box((.255, .62, .02), at=(-.54 + .27 * k, y * .24, 1.72), rot=(-y * 38, 0, 0), bev=min(b, .004)), "Oak")
