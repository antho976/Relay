# 30. A frog with a pitcher plant for a mouth.
n = tex.noise
c = solid.clay(fine=.0011)
c = c.limb([(0, .075, .032, .026, .022), (0, .045, .045, .043, .034), (0, .0, .062, .045, .036), (0, -.04, .078, .042, .030)], up=(0, 0, 1))
# head
c = c.ball((0, -.062, .088), (.044, .036, .026), join=.02)
c = c.ball((.030, -.052, .110), .0145, both=True, join=.008).ball((.034, -.056, .1125), .0108, both=True, join=.0015, mark="eye")
# hind legs folded
c = c.limb([(.028, .065, .034, .020, .020), (.066, .030, .046, .017, .020), (.074, .0, .040, .011)], both=True, join=.012)
c = c.limb([(.074, .0, .040, .011), (.076, .045, .024, .012), (.066, .085, .012, .006)], both=True, join=.006)
c = c.limb([(.066, .085, .012, .006), (.080, .050, .006, .0055), (.092, .020, .005, .005)], both=True, join=.004)
for k, (dx, dy) in enumerate([(-.010, -.030), (.006, -.038), (.022, -.034), (.032, -.018)]):
    c = c.limb([(.092, .022, .005, .004), (.092 + dx * .6, .022 + dy * .6, .004, .0024), (.092 + dx, .022 + dy, .003, .0022)], both=True, join=.003).ball((.092 + dx, .022 + dy, .003), .0036, both=True, join=.002)
# arms
c = c.limb([(.036, -.035, .060, .013), (.060, -.030, .036, .010), (.056, -.058, .008, .0065)], both=True, join=.010)
for dx, dy in [(-.014, -.014), (-.002, -.024), (.012, -.020), (.020, -.006)]:
    c = c.limb([(.056, -.060, .006, .004), (.056 + dx, -.060 + dy, .003, .0022)], both=True, join=.003).ball((.056 + dx, -.060 + dy, .003), .0036, both=True, join=.002)
c = c.swell([(.010, .0022, [(.020, -.02, .096), (.022, .03, .078), (.012, .07, .05)])], both=True)
c = c.strokes((.002, .005), (.0005, .0013), 0, n=1500, spare="eye", seed=3)
a = Asset("SM_PitcherFrog")
a.add(c, "Frog")
# the pitcher: a tube that swells out of the lips, rolls into a ribbed rim, with a lid
mouth = path.spline([(0, -.060, .085), (0, -.090, .079), (0, -.120, .076), (0, -.150, .084), (0, -.172, .103), (0, -.184, .125), (0, -.1885, .142)], 28)
wide = curve([.040, .037, .030, .029, .031, .028, .0275])
tall = curve([.019, .018, .020, .026, .029, .027, .0265])
def sect(t, less):
    m = path.at(mouth, t, up=(1, 0, 0))
    return [m.point(((tall(t) - less) * sin(2 * pi * i / 48.0), (wide(t) - less) * cos(2 * pi * i / 48.0), 0)) for i in range(48)]
tube = solid.loft([sect(i / 14.0, 0) for i in range(15)])
tube = tube.cut(solid.loft([sect(.35 + .65 * i / 9.0 , .002) for i in range(9)] + [[vec.add(p, (0, -.001, .006)) for p in sect(1, .002)]]))
a.add(tube, "Pitcher", inside="Throat")
rim = [(.0275 * cos(2 * pi * i / 90.0), -.1885 + .0265 * sin(2 * pi * i / 90.0), .141 + .006 * sin(2 * pi * i / 90.0)) for i in range(90)]
a.add(solid.tube(rim, lambda t: .0042 + .0007 * sin(2 * pi * t * 45), seg=12, closed=True), "Rim")
lid = solid.strip([(0, -.158, .147), (0, -.166, .172), (0, -.190, .184), (0, -.218, .178)], curve([(0, .005), (.25, .018), (.6, .028), (.9, .019), (1, .003)]), cup=.12, n=24, across=10, up=(0, .6, 1)).thicken(.0012)
a.add(lid, "Pitcher")
a.texture({"Frog": [tex.layer(color=tex.ramp(n("fbm", .04, rough=.65) * .8 + n("fbm", .004, seed=2) * .3 - .05, ["#2f5a1e", "#5a8a2c", "#93b548"]), rough=.22),
      tex.layer(color="#dfd9a8", rough=.3, mask=tex.facing((0, 0, -1)).step(.1, .7)), tex.layer(color="#213a16", mask=n("spots", .022, share=.4, seed=4).step(.45, .55) * tex.facing((0, 0, 1)).step(.0, .5)),
      tex.layer(color="#d99a24", rough=.04, mask=tex.mark("eye")), tex.layer(color="#080706", rough=.03, mask=tex.mark("eye") * tex.stamp((.0435, -.0615, .1135), (.0125, .0055), "disc", up=(0, 0, 1), dir=(-1, .4, 0), both=True))],
   "Pitcher": [tex.layer(color="#8fa83c", rough=.3), tex.layer(color="#7a1a22", mask=n("veins", .02, warp=.5).step(.75, .95)), tex.layer(color="#8d2330", mask=tex.axis("z").step(.095, .15) * .7)],
   "Throat": tex.layer(color="#6b1420", rough=.12), "Rim": tex.layer(color=tex.ramp(n("fbm", .01), ["#7a0f1c", "#b3283a"]), rough=.08)}, size=2048).done()
material("Frog", soft=.002); material("Pitcher", soft=.003)
render("pic", of="SM_PitcherFrog", light="product", size=[1000, 850], floor="#5d6255", camera={"turn": -42, "tilt": 16})
