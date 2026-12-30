UNIT, SIZE = .05, 1024
MATS = {"Oak": ["oak", "#7f5c3d", "#553b26", "#ad8761"], "Iron": ["steel", "#7e8186", "#54575b", "#b9bcc1"]}
HAS = ["blotch", "wear", "dark", "even", "corners", "blank"]
def make(a, fault):
    s = 12 if fault == "corners" else 80
    if fault == "blank":
        a.add(solid.cyl(.42, .03, seg=80, rot=(90, 0, 0)).bevel(.003), "Oak")
        return
    disc = solid.cyl(.4, .016, seg=s, rot=(90, 0, 0))
    a.add(disc.cut(solid.box((.004, .01, 1), at=(-.2, -.008, 0)), solid.box((.004, .01, 1), at=(0, -.008, 0)), solid.box((.004, .01, 1), at=(.2, -.008, 0))), "Oak")
    a.lathe([(.383, -.014), (.386, -.017), (.407, -.017), (.411, -.013), (.411, .013), (.407, .017), (.386, .017), (.383, .014), (.383, -.014)], "Iron", rot=(90, 0, 0), seg=s)
    a.lathe([(0, .075), (.05, .066), (.085, .035), (.095, .012), (.125, .012), (.125, .006), (0, .006)], "Iron", rot=(90, 0, 0), seg=s)
    for k in range(12):
        t = radians(30 * k + 15)
        a.add(solid.ball((.009, .006, .009), at=(.397 * cos(t), -.015, .397 * sin(t)), seg=20), "Iron")
