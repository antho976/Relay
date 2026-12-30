# 40. A walrus with candles for tusks.
n = tex.noise
c = solid.clay(fine=.006)
c = c.limb([(0, 1.05, .10, .10, .06), (0, .80, .20, .24, .19), (0, .35, .33, .37, .33), (0, -.10, .42, .40, .40), (0, -.42, .62, .31, .33), (0, -.58, .84, .22, .23)], up=(0, 0, 1))
c = c.ball((0, -.68, .97), (.18, .19, .165), join=.12)
c = c.ball((.075, -.835, .905), (.095, .085, .080), both=True, join=.04, mark="lip")
c = c.ball((0, -.875, .965), (.05, .035, .03), join=.03).ball((0, -.80, .815), (.075, .06, .035), join=.02)
c = c.ball((.018, -.905, .972), (.010, .012, .007), both=True, cut=True, join=.003)
c = c.ball((.120, -.805, 1.040), .024, both=True, join=.002, mark="eye")
c = c.swell([(.030, .012, [(.085, -.80, 1.095), (.145, -.76, 1.085)])], both=True)
# flippers
c = c.flap([(.30, -.28, .30), (.42, -.42, .10), (.66, -.52, .03), (.74, -.44, .02), (.72, -.34, .02), (.62, -.24, .03), (.44, -.14, .10), (.32, -.08, .26)], .075, both=True, join=.06)
c = c.flap([(.05, .98, .09), (.22, 1.20, .05), (.32, 1.42, .03), (.20, 1.45, .03), (.08, 1.42, .03), (.03, 1.2, .06)], .055, both=True, join=.05)
for i in range(4):
    c = c.draw([(.016, -.010, [(.46 + .02 * i, -.36 + .045 * i, .10), (.70, -.47 + .045 * i, .05)])], both=True)
# folds of the neck and flanks
for i in range(6):
    y = -.52 + i * .095
    c = c.swell([(.045, -.022, [(.0, y - .02, 1.1 - i * .035), (.24, y - .05, .80 - .02 * i), (.36, y - .12, .52 - .03 * i), (.28, y - .22, .22)])], both=True, taper=.5)
for i in range(5):
    y = .10 + i * .16
    c = c.swell([(.05, -.014, [(.10, y, .75 - i * .07), (.33, y + .03, .45 - i * .05), (.30, y - .05, .16)])], both=True, taper=.6)
c = c.strokes((.010, .022), (-.0035, .0035), (.04, .16), n=5000, along=(.2, 0, -1), spread=40, spare="eye", seed=3)
a = Asset("SM_CandleWalrus")
a.add(c, "Hide")
def candle(L, r, seed):
    b = solid.lathe([(0, 0), (r * .92, 0), (r, L * .3), (r * 1.02, L - .008), (r * .94, L), (r * .8, L - .006), (r * .5, L - .014), (0, L - .016)], seg=64)
    return b.worn(.003, seed=seed).drips(n=13, r=r * .16, long=.7, seed=seed)
for s in (-1, 1):
    m = xf((s * .075, -.865, .60), (6, 0, 0))
    a.add(candle(.29, .036, 3 + s), "Wax", at=(s * .078, -.885, .575), rot=(4, s * 3, 0))
    # the tusk hangs, the flame stands: a wick out of its foot that turns up
    a.add(solid.tube(path.spline([(s * .078, -.888, .59), (s * .080, -.895, .552), (s * .084, -.945, .535), (s * .086, -.972, .560)], 14), .0050, seg=10), "Wick")
    a.add(solid.lathe([(0, 0), (.012, .014), (.0165, .034), (.009, .066), (0, .105)], seg=20).move(at=(s * .086, -.973, .553)), "Flame")
for i in range(46):
    q = i * 2.4
    x = .05 + .06 * (.5 + .5 * sin(q))
    z = .87 + .055 * cos(q * 1.7)
    for s in (-1, 1):
        a.add(solid.tube(path.spline([(s * x, -.89, z), (s * (x + .03), -.945, z - .02), (s * (x + .05), -.965, z - .085)], 8), lambda t: .0030 - .0022 * t, seg=6), "Whisker")
a.texture({"Hide": [tex.layer(color=tex.ramp(n("fbm", .35, rough=.65, warp=.3) * .6 + n("fbm", .02, rough=.75, seed=2) * .5 - .05, ["#4a3226", "#805a45", "#b08a70"]), rough=.6, height=n("cells", .012, warp=.2) * .0015),
       tex.layer(color="#2b1a13", rough=.7, mask=tex.cavity(.02) * .8), tex.layer(color="#c79c84", mask=tex.mark("lip") * .6), tex.layer(color="#4a2a14", rough=.04, mask=tex.mark("eye")), tex.layer(color="#050404", rough=.03, mask=tex.mark("eye") * tex.stamp((.137, -.818, 1.042), .026, "disc", dir=(-.8, .6, 0), both=True))],
    "Wax": tex.like("wax"), "Wick": tex.layer(color="#15100c", rough=.9), "Whisker": tex.layer(color="#d8cba8", rough=.4)}, size=2048).done()
material("Flame", like="lamp", power=6)
render("pic", of="SM_CandleWalrus", light="product", size=[1100, 850], floor={"color": "#6d777d", "z": 0}, camera={"turn": 38, "tilt": 9}, exposure=-.2)
