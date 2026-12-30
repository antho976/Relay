# 16. A pine tree growing upside down from a floating stone.
n = tex.noise
a = Asset("SM_UpsidePine")
a.add(solid.ball((.55, .48, .30), seg=40).rough(.10, .35, seed=4).weather("stone", age=.5, seed=3).move(at=(0, 0, 2.2)), "Rock")
trunk = path.spline([(0, 0, 2.0), (.02, 0, 1.6), (-.02, .01, 1.0), (.01, 0, .45), (0, 0, .10)], 30)
thick = curve([.085, .060, .044, .026, .005])
top = solid.clay(fine=.007).limb([p + (thick(i / 29.0),) for i, p in enumerate(trunk)], strands=6, deep=.006)
# roots that hold the stone, boughs that hang from it the wrong way up, twigs on them
for i in range(9):
    q = radians(i * 40)
    top = top.limb([(.03 * cos(q), .03 * sin(q), 1.86, .035), (.24 * cos(q), .22 * sin(q), 1.97, .024), (.45 * cos(q + .2), .40 * sin(q + .2), 2.09, .016), (.56 * cos(q + .35), .50 * sin(q + .35), 2.26, .006)], join=.03)
boughs = path.grow(trunk, n=96, long=curve([.62, .50, .30, .08]), r=curve([.015, .011, .004]), out=78, turn=137.5, start=.13, end=.97, rise=.45, wild=.35, seed=5)
a.add(top.limb(boughs, join=.01), "Bark")
twigs = path.grow(boughs, n=9, long=lambda t: .17 - .08 * t, r=.0028, out=46, turn=180, start=.22, end=.97, rise=.1, wild=.3, seed=6)
a.add(solid.tube(twigs, seg=5), "Bark")
# a sprig: needles round a line, once; then on each twig and each bough's end
needle = solid.strip([(0, 0, 0), (0, .001, .025), (0, .004, .048)], curve([.0011, .0012, .0002]), n=2, across=1)
sprig = needle.move(at=path.at([(0, 0, 0), (0, 0, .13)], .02, out=50))
for k in range(1, 44): sprig = sprig.add(needle.move(at=path.at([(0, 0, 0), (0, 0, .13)], k / 43.0, out=50 - k * .5, turn=137.5 * k)))
for t in twigs: a.add(sprig, "Needle", path.at(t, .05))
for t in boughs: a.add(sprig, "Needle", path.at(t, .80))
a.texture({"Rock": tex.like("granite", moss=.5), "Bark": tex.like("bark", kind="pine", scale=.4),
  "Needle": tex.layer(color=tex.ramp(tex.part() * .5 + tex.mark("along") * .5, ["#1f3a22", "#3b5f30", "#6f8f48"]), rough=.5)}, size=2048).done()
material("Needle", like="needles")
render("pic", of="SM_UpsidePine", light="product", size=[850, 1200], floor="#8b9298", camera={"turn": 25, "tilt": 4})
