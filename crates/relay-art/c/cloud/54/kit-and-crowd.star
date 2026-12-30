# a kit's wall taken further by hand, among the kit's own; a crowd in front of it, with hats edited from a disc; the armchair
k = world.pieces("Keep", "station", pieces="used")
w = k.shape("Wall")
e = w.solid("KeepHull").edit().inset("front", .15, near=(1.085, 0, 1.745), name="frame")
e = e.extrude("frame", by=-.03, size=.94).extrude("last", by=.09, size=1, name="door").inset("door", .07, deep=.05, name="screen").inside("screen")
s = Asset("SM_Keep_Panel")
for m in w.mats():
    s.add(e if m == "KeepHull" else w.solid(m), m, inside="KeepLight" if m == "KeepHull" else None)
s.done(collide="hull")
k.own("Panel", s, like="Wall")
k.build(["####", "#..#", "####"], own={"Panel": [(1, 0, "n"), (2, 0, "n")]}, roof="none")

def hat(f):
    h = solid.cyl(.17, .012, seg=24).edit().inset("top", .06, name="crown").extrude("crown", by=.13, n=3, size=.75).inset("bottom", .075, name="hole").extrude("hole", by=-.11, n=2, size=.78).smooth(1)
    f.add(h.move("all", at=(0, -.01, .125), rot=(-6, 0, 0)), "Felt", at="head")
    f.texture({"Felt": "felt"}, size=512)
c = folk.crowd("Folk", 3, wear=["village", ("head", [folk.piece("edited hat", hat)])], moves=False, tris=6000)
for i, n in enumerate(c):
    put(n, (6.6 + i * 1.3, 2.7, 0), yaw=0)
