# 87. A glacier cut open with a mammoth's leg in it. A block sawn out, 2.6 m wide.
n = tex.noise
rng = Rng("ice")
W, D, H = 2.6, 1.5, 2.3
body = solid.box((W, D, H), at=(0, 0, H / 2)).remesh(.05)
lump = (n("fbm", .7, rough=.6, seed=2) - .5) * .22 * tex.axis("z").step(1.7, 2.3)
body = body.push(lump).weather("stone", age=.35, seed=4)
# one front corner opened: a clean cut by the leg
a = Asset("SM_GlacierLeg")
notch = solid.box((1.5, .8, 2.6), at=(.1, -.85, 1.35)).rough(.05, .35, seed=3)
a.add(body.cut(notch), "Ice", inside="Cut")
# snow on top
snow = solid.box((W * 1.02, D * 1.03, .16), at=(0, .02, H + .02)).remesh(.05).push((n("fbm", .7, rough=.6, seed=2) - .3) * .20).smooth(1)
a.add(snow.cut(solid.box((1.6, .85, 1), at=(.1, -.87, H + .1)).rough(.05, .3, seed=5)), "Snow")
leg = solid.clay(fine=.008)
leg = leg.limb([(.10, -.18, 2.10, .30, .36), (.14, -.26, 1.62, .25, .29), (.06, -.33, 1.12, .17, .19), (.12, -.34, .70, .145, .155), (.10, -.36, .38, .16, .17), (.10, -.38, .24, .20, .21)], up=(0, -1, 0))
leg = leg.ball((.10, -.37, 1.10), (.17, .18, .16), join=.08)
for i in range(5):
    q = radians(-90 + (i - 2) * 34)
    leg = leg.ball((.10 + .17 * cos(q), -.38 + .18 * sin(q), .20), (.058, .045, .062), join=.012, mark="nail")
leg = leg.swell([(.05, -.02, [(-.1, -.6, 1.30), (.25, -.6, 1.22)]), (.04, -.016, [(-.1, -.6, .62), (.28, -.6, .58)]), (.04, -.016, [(-.1, -.6, .52), (.28, -.6, .50)])])
fur = leg.tufts((.018, .035), (.008, .018), (.12, .30), n=2600, along=(.05, 0, -1), spread=10, lift=.12, strands=5, within=((-1, -1, .42), (1, 1, 2.4)), mark="fur", seed=2)
a.add(fur, "Leg")
# hanging locks
for i in range(110):
    z = rng.uniform(.75, 2.0)
    q = radians(rng.uniform(-170, -10))
    r = .16 + .13 * max((z - .9) / 1.2, 0)
    p = (.10 + r * cos(q), -.32 + r * sin(q), z)
    L = rng.uniform(.18, .38)
    a.add(solid.tube(path.spline([p, (p[0] * 1.04 + .02 * cos(q), p[1] + .03 * sin(q), z - L * .5), (p[0] + .01 * cos(q), p[1] + .005 * sin(q), z - L)], 8), lambda t: .012 * (1 - .85 * t), seg=6), "Lock")
# ice again over half of the leg, clear; and icicles
clear = solid.box((.62, .62, 1.5), at=(.34, -.30, 1.45), bev=.05).remesh(.04).push((n("fbm", .3, rough=.6, seed=9) - .5) * .06)
a.add(clear, "Clear")
for i in range(16):
    x = -.6 + i * .092
    L = rng.uniform(.10, .42)
    a.add(solid.lathe([(0, 0), (.026, 0), (.018, -L * .4), (.008, -L * .8), (0, -L)][::-1], seg=14).rough(.004, .03, seed=i), "Clear", at=(x, -.44 + rng.uniform(-.02, .04), 2.28))
# rubble
chip = [solid.ball((.09, .07, .05), seg=10).rough(.035, .08, seed=i).cut(solid.box((1, 1, 1), at=(0, 0, -.52))) for i in range(4)]
a.add(solid.scatter(chip, on=solid.box((2.9, .8, .01), at=(0, -1.0, .005)), n=60, slope=(0, 10), scale=(.3, 1.4), align=1, seed=3), "Snow")
band = tex.axis("z") + (n("fbm", .8, rough=.5, seed=6) - .5) * .25 + tex.axis("x") * .12
ice = [tex.layer(color=tex.ramp(n("fbm", .8, rough=.65, warp=.4) * .6 + n("fbm", .06, rough=.7, seed=3) * .4, ["#7fb0c8", "#b7d6e2", "#e4f0f3"]), rough=.18),
       tex.layer(color="#3f7d9c", mask=band.wave(.31).step(.80, .98) * .55), tex.layer(color="#6b6152", rough=.6, mask=band.wave(.77).step(.93, .99) * n("fbm", .1, seed=4).step(.35, .6)),
       tex.layer(color="#f2f8fa", rough=.4, mask=n("cracks", .45, seed=5, warp=.3).step(.035, .008) * .8), tex.layer(color="#eef6f8", mask=n("spots", .02, share=.25, seed=6).step(.5, .65) * .5)]
a.texture({"Ice": ice, "Cut": ice + [tex.layer(rough=.06)], "Snow": tex.like("snow"),
   "Leg": [tex.layer(color=tex.ramp(n("fbm", .08, rough=.65), ["#3a2a22", "#6a5243"]), rough=.85, height=n("cells", .02, warp=.2) * .002), tex.layer(color=tex.ramp(n("fbm", .05, rough=.7, seed=2), ["#3b1d0f", "#7a4422", "#b0703c"]), rough=.7, mask=tex.mark("fur")), tex.layer(color="#a8977e", rough=.45, mask=tex.mark("nail"))],
   "Lock": tex.layer(color=tex.ramp(tex.part(), ["#45220f", "#8a4e26", "#b87a42"]), rough=.6)}, size=4096).done()
material("Ice", soft=.06); material("Cut", soft=.06)
material("Clear", like="ice")
render("pic", of="SM_GlacierLeg", light="day", size=[1100, 950], floor={"color": "#d3dbe0", "z": 0}, camera={"turn": 22, "tilt": 10})
