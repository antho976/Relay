UNIT, SIZE = .03, 1024
MATS = {"Glaze": ["ceramic", "#52708a", "#354b5e", "#93adc2"], "Cane": ["wood", "#a17c4e", "#71542f", "#cfae80"]}
HAS = ["blotch", "dark", "corners", "enters"]
def make(a, fault):
    s = 11 if fault == "corners" else 80
    prof = path.spline([(0, 0), (.05, 0), (.095, .05), (.09, .1), (.05, .135), (.035, .137)], 40)
    a.lathe([(max(0, p[0]), p[1]) for p in prof] + [(0, .137)], "Glaze", seg=s)
    lid = path.spline([(.045, .137), (.04, .15), (.012, .158), (.01, .165), (.016, .175), (.0, .182)], 30)
    a.lathe([(0, .137)] + [(max(0, p[0]), p[1]) for p in lid], "Cane" if fault != "enters" else "Glaze", seg=s)
    spout = solid.tube(path.spline([(.07, 0, .06), (.12, 0, .08), (.14, 0, .12), (.165, 0, .135)], 30), .014 if fault != "enters" else .022, seg=28)
    grip = solid.tube(path.spline([(-.08, 0, .115), (-.13, 0, .125), (-.145, 0, .08), (-.09, 0, .04)], 30), .008 if fault != "enters" else .013, seg=24)
    a.add(spout, "Glaze")
    a.add(grip, "Cane" if fault != "enters" else "Glaze")
