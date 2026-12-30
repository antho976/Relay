# 68. A peacock with a tail of hands.
n = tex.noise
rng = Rng("peacock")
c = solid.clay(fine=.004)
c = c.limb([(0, .22, .46, .06, .055), (0, .10, .48, .125, .115), (0, -.05, .50, .130, .130), (0, -.15, .58, .080, .085), (0, -.18, .70, .045, .048), (0, -.16, .84, .032, .035), (0, -.175, .93, .034, .038)], up=(0, 0, 1), join=.03)
c = c.ball((0, -.19, .955), (.034, .045, .034), join=.02).limb([(0, -.225, .955, .014), (0, -.258, .948, .009), (0, -.275, .938, .002)], join=.006, mark="beak")
c = c.ball((.030, -.205, .965), .0075, both=True, join=.002, mark="eye")
for i in range(5):
    k = i - 2
    c = c.limb([(0, -.18, .985, .005), (.010 * k, -.175 + .006 * abs(k), 1.035, .0045)], join=.003).ball((.012 * k, -.172 + .006 * abs(k), 1.045), .0085, join=.002)
c = c.limb([(.055, .06, .42, .055), (.060, .03, .30, .026), (.060, .06, .24, .012)], both=True, join=.03)
c = c.limb([(.060, .06, .25, .012), (.060, .01, .02, .010)], both=True, join=.006, mark="beak")
for d in (-30, 0, 30, 180):
    q = radians(d); L = .085 if d != 180 else .05
    c = c.limb([(.060, .01, .016, .011), (.060 + L * .6 * sin(q), .01 - L * .6 * cos(q), .016, .008), (.060 + L * 1.1 * sin(q), .01 - L * 1.1 * cos(q), .003, .002)], both=True, join=.004, mark="beak")
c = c.swell([(.05, .016, [(.12, -.09, .52), (.13, .04, .50), (.09, .18, .47)])], both=True)
c = c.strokes((.010, .015), (.0022, .0042), (.018, .030), n=6500, along=(0, .6, -1), spread=12, within=((-.3, -.3, .30), (.3, .3, 1.0)), spare=["eye", "beak"], seed=2)
a = Asset("SM_HandPeacock")
a.add(c, "Bird")
# one hand, palm to the front, fingers spread; built once, used as a feather's eye
def hand(spread, curl):
    h = solid.clay(fine=.0022)
    h = h.limb([(0, .004, -.05, .012, .010), (0, .002, -.01, .017, .012), (0, 0, .03, .030, .013), (0, 0, .062, .033, .012)], up=(0, 1, 0))
    for k, (x, L, r) in enumerate([(-.026, .058, .0078), (-.009, .072, .0084), (.009, .067, .0082), (.026, .050, .0072)]):
        g = radians((k - 1.5) * spread)
        P = [(x, 0, .058), (x + L * .38 * sin(g), -.10 * curl * L, .058 + L * .42 * cos(g)), (x + L * .72 * sin(g), -.35 * curl * L, .058 + L * .74 * cos(g)), (x + L * sin(g), -.70 * curl * L, .058 + L * .97 * cos(g))]
        h = h.limb([P[0] + (r,), P[1] + (r * 1.02,), P[2] + (r * .88,), P[3] + (r * .66,)], join=.006)
    h = h.limb([(.018, -.002, .012, .013), (.042, -.010, .032, .0105), (.060, -.014, .052, .0085), (.070, -.018, .070, .0066)], join=.010)
    h = h.ball((.017, -.010, .028), (.011, .008, .018), join=.008).ball((-.020, -.008, .026), (.009, .006, .018), join=.008)
    h = h.draw([(.0022, -.0010, [(-.027, -.02, .046), (.0, -.02, .040), (.026, -.02, .052)]), (.0022, -.0010, [(-.022, -.02, .034), (.004, -.02, .030), (.022, -.02, .046)])])
    return h
barb = solid.strip([(0, 0, 0), (0, .002, .03), (0, .008, .058)], curve([.0035, .004, .0008]), n=5, across=2)
kinds = [hand(13, .5), hand(8, .15), hand(16, 1.0)]
for ring, (cnt, rad0) in enumerate([(13, .50), (17, .74), (21, .99), (24, 1.22)]):
    for i in range(cnt):
        q = radians(-96 + 192.0 * (i + (.5 if ring % 2 else 0)) / cnt)
        r = rad0 * (1 - .06 * abs(sin(q)))
        ln = path.spline([(.030 * sin(q), .20, .50 + .03 * cos(q)), (r * .5 * sin(q), .36 - .02 * ring, .50 + r * .5 * cos(q)), (r * sin(q), .34 - .035 * ring, .50 + r * cos(q))], 16)
        a.add(solid.tube(ln, curve([.0080, .0065, .0055]), seg=8), "Arm")
        for t in range(9 if ring > 0 else 0):   # barbs, two by two
            for sd in (0, 180): a.add(barb, "Barb", path.at(ln, .42 + .058 * t, out=48, turn=sd, up=(cos(q), 0, -sin(q))))
        a.add(kinds[(i * 2 + ring) % 3], "Hand", xf(vec.add(ln[-1], (.045 * sin(q), 0, .045 * cos(q))), way=(sin(q), rng.uniform(-.12, .12), cos(q)), up=(0, 1, 0), turn=rng.uniform(-10, 10)))
def feather(L, w): return solid.strip([(0, 0, 0), (0, .003, L * .5), (0, -.003, L)], curve([(0, .2 * w), (.2, .9 * w), (.7, w), (1, .15 * w)]), cup=.12, fold=8, n=14, across=6)
for s in (-1, 1):
    for r, (cnt, L) in enumerate([(9, .24), (8, .15), (7, .09)]):
        for i in range(cnt):
            t = i / (cnt - 1.0)
            at = (s * (.120 + .006 * r - .012 * t), -.075 + .15 * t, .565 - .03 * t - .010 * (2 - r))
            a.add(feather(L, .018), "Wing", xf(at, to=(s * (.095 + .006 * r - .03 * t), at[1] + .17, at[2] - L * .55), up=(s, 0, .5)))
eye = tex.noise("spots", .02)
palm = tex.axis("y")
a.texture({"Bird": [tex.layer(color=tex.ramp(n("fbm", .08, rough=.6) * .4 + tex.axis("z").step(.35, .9) * .6, ["#0f4a3c", "#0d5a86", "#1b2fa0"]), rough=.32, metal=.3), tex.layer(color="#0b2a30", mask=tex.cavity(.006) * .8),
       tex.layer(color="#3a352f", rough=.5, metal=0, mask=tex.mark("beak")), tex.layer(color="#060606", rough=.03, mask=tex.mark("eye"))],
   "Barb": tex.layer(color=tex.ramp(tex.mark("along"), ["#1d6a4c", "#3f9a58", "#c7a83a"]), rough=.35, metal=.3), "Wing": [tex.layer(color=tex.ramp(tex.mark("along") * .7 + tex.part() * .3, ["#3a2c22", "#7a5a3a", "#b98a55"]), rough=.45), tex.layer(color="#1d1612", mask=tex.mark("along").wave(.2).step(.6, .8) * .7)],
   "Arm": tex.layer(color=tex.ramp(n("fbm", .05), ["#2f7a58", "#74a84a"]), rough=.4),
   "Hand": [tex.layer(color=tex.ramp(n("fbm", .02, rough=.6) * .5 + tex.part() * .4, ["#a96f52", "#c98f6d", "#e0b294"]), rough=.42), tex.layer(color="#8a4638", mask=tex.cavity(.004) * .6)]}, size=4096).done()
material("Hand", soft=.004)
render("pic", of="SM_HandPeacock", light="product", size=[1000, 950], floor={"color": "#6a6f6c", "z": 0}, camera={"turn": 14, "tilt": 6})
