# 15. A fish that wears its bones outside. The front looks to -Y.
n = tex.noise
c = solid.clay(fine=.0022)
c = c.limb([(0, -.30, .30, .012, .03), (0, -.24, .305, .040, .068), (0, -.12, .31, .062, .115), (0, .02, .31, .060, .118), (0, .16, .31, .040, .080), (0, .28, .315, .018, .040), (0, .33, .32, .012, .034)], up=(0, 0, 1))
c = c.swell([(.03, .006, [(.05, -.2, .33), (.05, -.17, .27)])], both=True)
c = c.strokes((.007, .012), (.0008, .0018), (.012, .02), along=(0, 1, 0), spread=6, seed=2)
a = Asset("SM_BoneFish")
a.add(c, "Flesh")
bones = solid.clay(fine=.0016)
# skull plate
bones = bones.limb([(0, -.325, .325, .014, .012), (0, -.27, .372, .024, .012), (0, -.20, .408, .022, .010), (0, -.14, .425, .012, .008)], up=(0, 0, 1))
bones = bones.limb([(.020, -.320, .285, .008), (.043, -.25, .245, .010), (.052, -.19, .235, .009), (.058, -.165, .28, .008), (.050, -.18, .345, .009), (.026, -.21, .395, .009)], both=True, join=.012)
bones = bones.limb([(.026, -.285, .345, .007), (.045, -.262, .338, .006), (.050, -.236, .315, .006), (.040, -.262, .297, .006), (.024, -.288, .305, .006), (.026, -.285, .345, .007)], both=True, join=.008)
# spine and ribs over the skin
sp = [(0, -.14, .426), (0, -.05, .434), (0, .06, .428), (0, .16, .394), (0, .26, .356), (0, .33, .345)]
even = path.even(path.spline(sp, 60), n=26)
for i, p in enumerate(even):
    r = .013 - .0002 * i
    bones = bones.ball(p, (r, r * .62, r), join=.003)
    bones = bones.limb([(0, p[1], p[2], .005), (0, p[1] + .02, p[2] + .035 - .0006 * i, .0035), (0, p[1] + .045, p[2] + .075 - .0018 * i, .0016)], join=.004)
bones = bones.limb([(p[0], p[1], p[2], .006) for p in even], join=.004)
for i in range(13):
    y = -.12 + i * .034
    t = (y + .12) / .45
    w = .066 * (1 - pow(t, 1.6) * .75) + .004
    hgt = .118 * (1 - pow(t, 1.5) * .72) + .004
    pts = []
    for q in range(8):
        ang = radians(72 - q * 20)
        pts.append((w * cos(ang) * 1.03, y + .012 * q * .8, .31 + .008 * t + hgt * sin(ang) * 1.03, .0058 - .00045 * q))
    bones = bones.limb(pts, both=True, join=.003)
# jaw with teeth
for i in range(7):
    y = -.318 + i * .010
    bones = bones.limb([(.017 + i * .003, y, .289 - i * .004, .0032), (.017 + i * .003, y - .002, .303 - i * .003, .0008)], both=True, join=.002)
# fin rays outside the web: tail
for i in range(11):
    k = (i - 5) / 5.0
    bones = bones.limb([(0, .335, .32 + k * .022, .005), (0, .40, .32 + k * .075, .0035), (0, .50 - .05 * (1 - abs(k)), .32 + k * .155, .0012)], join=.003)
for i in range(7):
    bones = bones.limb([(.058, -.13 + .004 * i, .27, .004), (.10, -.09 + .012 * i, .245 - .01 * i, .0028), (.135 - .006 * i, -.035 + .018 * i, .225 - .022 * i, .001)], both=True, join=.003)
a.add(bones, "Bone")
web = solid.clay(fine=.0022)
web = web.flap([(0, .33, .345), (0, .40, .395), (0, .485, .455), (0, .44, .36), (0, .43, .32), (0, .44, .28), (0, .485, .185), (0, .40, .245), (0, .33, .295)], .006)
web = web.flap([(0, -.13, .43), (0, -.04, .505), (0, .08, .49), (0, .22, .435), (0, .33, .36), (0, .2, .38), (0, .05, .43)], .006)
web = web.flap([(.056, -.13, .272), (.10, -.092, .245), (.130, -.038, .222), (.10, .06, .10), (.075, -.02, .20), (.056, -.106, .262)], .006, both=True)
a.add(web, "Web")
a.add(solid.ball(.019, at=(.034, -.262, .318)), "Eye"); a.add(solid.ball(.019, at=(-.034, -.262, .318)), "Eye")
a.texture({"Flesh": [tex.layer(color=tex.ramp(n("fbm", .08, rough=.65, warp=.4) * .7 + n("fbm", .01, rough=.7, seed=4) * .4 - .05, ["#5c1f22", "#93393a", "#bf6a5a"]), rough=.3),
     tex.layer(color="#2d3f55", rough=.25, mask=tex.axis("z").step(.33, .42)), tex.layer(color="#d9b9a2", rough=.3, mask=tex.axis("z").step(.25, .20))],
  "Bone": [tex.layer(color=tex.ramp(n("fbm", .03, rough=.7) * .6 + n("fbm", .004, rough=.7, seed=2) * .5 - .05, ["#b59a6e", "#dccba4", "#efe6cf"]), rough=.55), tex.layer(color="#5b4227", rough=.8, mask=tex.cavity(.004))],
  "Web": tex.layer(color=tex.ramp(n("fbm", .05), ["#7c3334", "#b8654f"]), rough=.35),
  "Eye": [tex.layer(color="#c7a13a", rough=.08), tex.layer(color="#0b0907", mask=tex.stamp((.053, -.262, .318), .019, "disc", dir=(-1, 0, 0)) + tex.stamp((-.053, -.262, .318), .019, "disc", dir=(1, 0, 0)))]}, size=2048).done()
render("pic", of="SM_BoneFish", light="product", size=[1100, 750], floor="#5d666b", camera={"turn": -62, "tilt": 8})
