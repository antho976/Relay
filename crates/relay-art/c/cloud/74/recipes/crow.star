# 22. A crow with a lantern in its open ribs.
n = tex.noise
c = solid.clay(fine=.0018)
c = c.limb([(0, .16, .26, .035, .03), (0, .09, .295, .064, .060), (0, .0, .33, .074, .078), (0, -.07, .385, .052, .058), (0, -.10, .435, .037, .04)], up=(0, 0, 1))
c = c.ball((0, -.115, .462), (.036, .044, .036), join=.02)
c = c.limb([(0, -.145, .460, .020, .021), (0, -.185, .455, .013, .014), (0, -.222, .440, .003, .004)], join=.01, mark="beak")
c = c.limb([(0, -.150, .447, .014, .008), (0, -.19, .438, .009, .006), (0, -.214, .432, .003, .003)], join=.004, mark="beak")
c = c.ball((.0315, -.130, .470), .0088, both=True, join=.001, mark="eye")
c = c.meld(solid.ball((.058, .075, .066), at=(0, -.035, .305), seg=40), cut=True, join=.006, mark="wound")
c = c.meld(solid.ball((.05, .06, .055), at=(0, -.085, .30), seg=40), cut=True, join=.006, mark="wound")
# legs
c = c.limb([(.035, .045, .255, .026), (.036, .035, .185, .013), (.036, .045, .165, .008)], both=True, join=.02)
c = c.limb([(.036, .045, .17, .006), (.036, .015, .012, .0052)], both=True, join=.004, mark="beak")
for d in (-28, 0, 28, 180):
    q = radians(d)
    L = .055 if d != 180 else .04
    c = c.limb([(.036, .015, .010, .006), (.036 + L * .55 * sin(q), .015 - L * .55 * cos(q), .010, .0044), (.036 + L * sin(q), .015 - L * cos(q), .007, .0038), (.036 + L * 1.25 * sin(q), .015 - L * 1.25 * cos(q), .001, .0008)], both=True, join=.002, mark="beak")
body = c
c = c.tufts((.006, .010), (.0010, .0020), (.016, .028), n=3000, along=(0, 1, -.45), spread=12, lift=.10, within=((-.2, -.14, .24), (.2, .2, .52)), spare=["eye", "beak", "wound"], seed=4)
a = Asset("SM_LanternCrow")
a.add(c, "Crow")
# feathers by hand: each a strip, laid from the shoulder back in three rows; the tail a fan
def feather(L, w): return solid.strip([(0, 0, 0), (0, -.002, L * .5), (0, .004, L)], curve([(0, .15 * w), (.15, .8 * w), (.7, w), (.93, .7 * w), (1, .1 * w)]), cup=.12, fold=8, n=16, across=6)
for s in (-1, 1):
    for r, (cnt, L, w) in enumerate([(9, .165, .0125), (8, .105, .0125), (7, .062, .012)]):
        for i in range(cnt):
            t = i / (cnt - 1.0)
            y, z = -.020 + .075 * t - .006 * r, .378 - .040 * t + .002 * r
            root, tip = body.on((s * .3, y, z), way=(-s, 0, 0)), body.on((s * .3, min(y + .09, .135), z - .055 - .02 * t), way=(-s, 0, 0))
            lift = .007 + .0035 * r
            a.add(feather(L * (1 - .10 * t), w), "Crow", xf(root.point((0, 0, lift)), to=tip.point((0, 0, lift + .003)), up=(s, 0, .55)))
for i in range(9):
    k = i - 4
    a.add(feather(.185 - .003 * abs(k), .0135), "Crow", xf((.005 * k, .130, .268 - .0012 * abs(k)), to=(.032 * k, .32, .185), up=(0, .3, 1)))
rib = solid.clay(fine=.0012)
for i in range(5):
    z = .352 - i * .019
    b = .060 - abs(i - 1.5) * .004
    y0 = -.030 + .006 * i
    rib = rib.limb([(.012, y0 + .045, z + .010, .004), (b * .85, y0 + .02, z + .006, .0042), (b * 1.05, y0 - .03, z - .004, .0040), (b * .8, y0 - .066, z - .014, .0034), (.016 + .003 * i, y0 - .078, z - .020, .0024)], both=True, join=.002)
rib = rib.limb([(0, .02, .37, .006), (0, .035, .30, .006), (0, .04, .25, .005)], join=.004)
a.add(rib, "Bone")
lan = solid.lathe([(0, 0), (.026, 0), (.026, .005), (.021, .008), (0, .008)], seg=32).join(solid.lathe([(0, .062), (.024, .062), (.022, .068), (.010, .080), (.004, .083), (0, .083)], seg=32))
lan = lan.add(solid.cyl(.0014, .056, at=(.021, 0, .035), seg=8).around(6)).add(solid.tube(path.circle(.0215, n=36), .0012, seg=8, closed=True).move(at=(0, 0, .036)))
lan = lan.add(solid.tube([(0, 0, .082), (0, 0, .098)], .0014, seg=8))
a.add(lan.move(at=(0, -.045, .262)), "Brass")
a.add(solid.lathe([(.0185, .008), (.0195, .035), (.0185, .062)], seg=32).thicken(.0006).move(at=(0, -.045, .262)), "Glass")
a.add(solid.lathe([(0, .012), (.006, .018), (.0075, .026), (.004, .040), (0, .052)], seg=20).move(at=(0, -.045, .262)), "Flame")
a.texture({"Crow": [tex.layer(color=tex.ramp(n("fbm", .03, rough=.7) * .7 + tex.part() * .4, ["#0e1016", "#1b2030", "#33405a"]), rough=.34),
     tex.layer(color="#2a2828", rough=.35, mask=tex.mark("beak")), tex.layer(color="#4a1614", rough=.4, mask=tex.mark("wound")),
     tex.layer(color="#b98a2a", rough=.05, mask=tex.mark("eye")), tex.layer(color="#050505", rough=.03, mask=tex.mark("eye") * tex.stamp((.039, -.133, .471), .010, "disc", dir=(-1, .2, 0), both=True))],
   "Bone": tex.like("bone"), "Brass": tex.like("brass", wear=.4)}, size=2048).done()
material("Glass", like="glass", color="#ffe6b8"); material("Flame", like="lamp", glow="#ffb14a", power=2)
render("pic", of="SM_LanternCrow", size=[900, 1000], floor={"color": "#4d4b4a", "z": 0}, camera={"turn": 38, "tilt": 6}, light="product", exposure=-.1)
