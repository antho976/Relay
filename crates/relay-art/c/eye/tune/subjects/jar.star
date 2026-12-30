UNIT, SIZE = .035, 1024
MATS = {"Clay": ["terracotta", "#a8623f", "#7a4329", "#d29370"], "Glaze": ["ceramic", "#3f6b70", "#294b50", "#86adb0"]}
HAS = ["blotch", "dark", "corners", "enters"]
def make(a, fault):
    prof = path.spline([(0, 0), (.07, 0), (.085, .02), (.13, .12), (.125, .2), (.07, .28), (.055, .32), (.075, .35), (.07, .356), (.045, .33), (0, .32)], 60)
    a.lathe([(max(0, p[0]), p[1]) for p in prof], "Clay", seg=9 if fault == "corners" else 72)
    h = solid.tube(path.spline([(.06, 0, .31), (.12, 0, .33), (.15, 0, .26), (.118, 0, .2)], 24), .012, seg=20)
    if fault == "enters":
        a.add(h.around(2), "Clay")
        a.add(solid.tube([(0, -.1, .15), (0, -.2, .24)], .022, seg=24), "Clay")
    else:
        a.add(h.join(solid.ball((.02, .02, .008), at=(.117, 0, .2), rot=(0, 70, 0), seg=24)).around(2), "Glaze")
    a.lathe([(.131, .115), (.135, .12), (.131, .125)], "Glaze", seg=72)
