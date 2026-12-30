UNIT, SIZE = .09, 1024
MATS = {"Stone": ["stone", "#8d8a82", "#5f5d57", "#bbb8af"], "Soil": ["soil", "#5d4a36", "#3d3022", "#8a7358"]}
HAS = ["blotch", "dark", "twins", "even"]
def rock(s):
    return solid.ball((.2, .15, .12), seg=48).rough(.05, .22, seed=s).rough(.012, .05, seed=s + 7)
def make(a, fault):
    a.add(solid.cyl(.62, .05, at=(0, 0, 0), seg=96).rough(.02, .12, seed=3), "Soil")
    for k, p in enumerate([(-.3, -.1, .09), (.12, -.2, .08), (.32, .15, .1), (-.1, .22, .08)]):
        if fault == "twins":
            a.add(rock(5), "Stone", at=p)
        else:
            a.add(rock(5 + 13 * k), "Stone", at=p, rot=(0, 0, 77 * k))
