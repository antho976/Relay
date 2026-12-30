# What is grown along lines: twigs, leaves, feathers on a skin, and strokes that spare an eye.
way = path.spline([(0, 0, 0), (.02, 0, .1), (0, .02, .2)], 12)
twigs = path.grow(way, n=5, long=.08, r=.006, out=60, rise=.4, seed=3)
a = Asset("SM_Grown")
a.add(solid.tube(way, curve([.01, .006, .002]), seg=8), "Bark")
a.add(solid.tube(twigs, seg=6), "Bark")
leaf = solid.strip([(0, 0, 0), (0, .002, .012), (0, .008, .024)], curve([(0, .001), (.4, .006), (1, 0)]), fold=25, cup=.1, wave=(3, .0008), n=8)
a.add(leaf.scatter(solid.tube(twigs, seg=6), n=30, along=(0, 0, 1), lift=50, seed=2), "Leaf")
for i in range(5): a.add(leaf, "Leaf", path.at(way, i / 4.0, out=40, turn=72 * i, off=.004))
c = solid.clay(fine=.0025).ball((.15, 0, .05), .05).ball((.13, -.045, .06), .010, mark="eye", join=.001)
c = c.limb([[(.15, 0, .09, .012), (.17, 0, .13, .004)], [(.15, 0, .09, .012), (.13, 0, .13, .004)]], join=.006)
c = c.strokes(.005, .003, .03, along=(0, 0, -1), n=300, spare="eye").tufts(.005, .003, .02, along=(0, 0, -1), n=40, spare=["eye"], seed=2)
a.add(c, "Skin")
ball = solid.ball(.05, at=(-.12, 0, .05), seg=24)
a.add(ball, "Skin")
a.add(leaf.scatter(ball, n=40, along=[((-.12, -.05, .05), (0, 0, -1)), ((-.12, .05, .05), (1, 0, 0))], lift=12, gap=0, seed=5), "Leaf")
a.add(solid.cyl(.004, .03, r2=.001), "Bark", xf((-.12, 0, .1), to=(-.10, 0, .2)))
a.texture({"Bark": tex.like("bark", scale=.2), "Skin": [tex.layer(color="#8a5a30", rough=.7), tex.layer(color="#101010", rough=.05, mask=tex.stamp((.13, -.054, .06), .008, "disc", both=True))],
  "Leaf": [tex.layer(color=tex.ramp(tex.mark("along"), ["#20401a", "#c0b040"]), rough=.5), tex.layer(color="#c04020", mask=tex.mark("across").step(.7, .9))]}, size=512).done()
# What the calls say of themselves, looked at: a line, a curve, a place that looks somewhere.
def near(what, a, b, by=1e-6):
    for x, y in zip(a, b):
        if abs(x - y) > by: fail(what + " is %s, not %s" % (a, b))
f = curve([0, 1, 3, 2])
near("a curve", (f(0), f(1.0 / 3), f(1), f(7)), (0, 1, 2, 2))
if max([f(i / 50.0) for i in range(51)]) > 3 or min([f(i / 50.0) for i in range(51)]) < 0: fail("a curve goes past its own points")
up = [(0, 0, 0), (0, 0, 2)]
near("its start", path.at(up, 0).point((0, 0, 0)), (0, 0, 0))
near("half way", path.at(up, .5).point((0, 0, 0)), (0, 0, 1))
near("along it", path.at(up, .5).point((0, 0, 1)), (0, 0, 2))
side = path.at(up, .5, out=90, turn=0).point((0, 0, 1)); quarter = path.at(up, .5, out=90, turn=90).point((0, 0, 1))
near("a side is level", (side[2], quarter[2], side[0] * quarter[0] + side[1] * quarter[1]), (1, 1, 0))
near("off the line", path.at(up, .5, out=90, off=.5).point((0, 0, 0)), (side[0] / 2, side[1] / 2, 1))
near("to a place", xf((0, 0, 1), to=(3, 0, 1)).point((0, 0, 1)), (1, 0, 1)); near("a way", xf((0, 0, 1), way=(0, -2, 0)).point((0, 0, 1)), (0, -1, 1))
grown = path.grow(up, n=4, long=.5, r=.01, start=.25, end=.75, wild=0, seed=1)
if len(grown) != 4: fail("4 twigs asked, %d made" % len(grown))
near("the first twig's foot", grown[0][0][:3], (0, 0, .5)); near("the last one's", grown[3][0][:3], (0, 0, 1.5))
for t in grown:
    if not (.4 < path.length([p[:3] for p in t]) and path.length([p[:3] for p in t]) < .55): fail("a twig of .5 is %s long" % path.length([p[:3] for p in t]))
# Rays at one solid and then another, by turns: each has its own answer, however often it was asked.
low, high = solid.box((1, 1, 1)), solid.box((1, 1, 3))
for i in range(3):
    near("the low one's top", low.on((.1 * i, 0, 9)).point((0, 0, 0)), (.1 * i, 0, .5)); near("the high one's top", high.on((.1 * i, 0, 9)).point((0, 0, 0)), (.1 * i, 0, 1.5))
