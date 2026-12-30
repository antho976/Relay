# 80. A lamprey vase with lilies.
n = tex.noise
rng = Rng("lamprey")
line = path.spline([(.13, .05, .022), (.02, .13, .022), (-.10, .06, .024), (-.09, -.07, .030), (.03, -.10, .045), (.085, -.02, .085), (.045, .035, .15), (0, .012, .22), (0, 0, .29), (0, -.004, .345)], 60)
def wd(t): return .010 + .026 * pow(t, .55) + (.012 * pow(max((t - .86) / .14, 0), 2))
N = len(line)
c = solid.clay(fine=.0018)
c = c.limb([(p[0], p[1], p[2], wd(i / (N - 1.0))) for i, p in enumerate(line) if i % 2 == 0], join=.003)
c = c.flap([(.12, .06, .04), (.05, .118, .062), (-.02, .13, .060), (-.08, .09, .045), (-.02, .125, .036), (.06, .10, .034)], .005, join=.006)
# gill holes
for i in range(7):
    p = line[int(N * .80) - i * 2]
    r = wd(.80 - i * .034)
    c = c.ball((p[0] + r * .95, p[1] - .002, p[2]), (.006, .0035, .0045), cut=True, both=False, join=.002, mark="gill")
    c = c.ball((p[0] - r * .95, p[1] - .002, p[2]), (.006, .0035, .0045), cut=True, both=False, join=.002, mark="gill")
c = c.ball((.040, -.014, .315), .0085, join=.002, mark="eye").ball((-.040, -.014, .315), .0085, join=.002, mark="eye")
# the mouth: a cup, open upward
c = c.meld(solid.lathe([(0, .20), (.012, .20), (.020, .28), (.030, .325), (.045, .372), (0, .40)], seg=48), cut=True, join=.004, mark="maw")
a = Asset("SM_LampreyVase")
a.add(c, "Lamprey")
tooth = solid.lathe([(0, -.002), (.0024, -.001), (.0014, .004), (0, .0085)], seg=8)
for ring, (z, r, cnt) in enumerate([(.353, .0405, 26), (.342, .0365, 23), (.331, .0325, 20), (.320, .0295, 17), (.309, .0270, 14)]):
    for i in range(cnt):
        g = 360.0 * (i + .5 * (ring % 2)) / cnt
        a.add(tooth, "Tooth", at=(r * cos(radians(g)), r * sin(radians(g)), z), rot=(0, -62, g))
# lilies: six petals curling back, stamens, on stems out of the maw
def petal(L, W): return solid.strip(path.spline([(0, 0, 0), (0, .10 * L, .40 * L), (0, .38 * L, .72 * L), (0, .78 * L, .72 * L), (0, .98 * L, .48 * L)], 20), curve([(0, .15 * W), (.45, W), (.8, .62 * W), (1, .03 * W)]), cup=.25, fold=10, wave=(4, .0012), n=22, across=8, up=(0, -1, .3)).thicken(.0005)
pw, pn = petal(.105, .020), petal(.105, .013)
lf = solid.strip([(0, 0, 0), (0, .006, .045), (0, .034, .085)], curve([(0, .002), (.4, .0085), (1, .0004)]), fold=18, n=12)
for i, (x, y, z, lean, turn) in enumerate([(.06, -.05, .56, 38, -40), (-.075, -.02, .52, 46, 80), (.01, .06, .62, 22, 175), (-.02, -.075, .48, 62, 20)]):
    base = (.010 * cos(i * 1.6), .010 * sin(i * 1.6), .23)
    d = vec.norm((x, y, .09))
    st = path.spline([base, (x * .25, y * .25, .36), (x * .8, y * .8, z - .05), (x, y, z)], 24)
    a.add(solid.tube(st, .0030, seg=10), "Stem")
    m = xf(st[-1], way=vec.add(vec.norm(vec.sub(st[-1], st[-4])), (0, 0, -.25)))
    for k in range(6):
        a.add((pw if k % 2 else pn).move(rot=(0, 0, k * 60)), "Petal", m)
    for k in range(6):
        g = radians(k * 60 + 30)
        s = solid.tube(path.spline([(0, 0, 0), (.006 * cos(g), .006 * sin(g), .03), (.016 * cos(g), .016 * sin(g), .058)], 8), .0007, seg=6)
        a.add(s, "Stem", m)
        a.add(solid.ball((.0018, .0048, .0018), at=(.016 * cos(g), .016 * sin(g), .058), rot=(0, 0, degrees(g)), seg=10), "Pollen", m)
    a.add(solid.tube([(0, 0, 0), (0, 0, .066)], .0011, seg=8).add(solid.ball(.0028, at=(0, 0, .067), seg=12)), "Stem", m)
    for k in range(7): a.add(lf, "Leaf", path.at(st, .28 + .09 * k, out=50, turn=137.5 * k))
a.texture({"Lamprey": [tex.layer(color=tex.ramp(n("fbm", .05, rough=.65, warp=.4) * .7 + n("fbm", .006, seed=2) * .4 - .05, ["#26302a", "#566456", "#93a08a"]), rough=.12), tex.layer(color="#1a211c", mask=n("spots", .016, share=.5, seed=5).step(.45, .6) * .7),
       tex.layer(color="#8f3a3c", rough=.10, mask=tex.mark("maw")), tex.layer(color="#3a1518", mask=tex.mark("gill")), tex.layer(color="#c9c07a", rough=.04, mask=tex.mark("eye"))],
   "Tooth": tex.layer(color="#d9a24a", rough=.25), "Stem": tex.layer(color="#6d9a45", rough=.4), "Leaf": tex.layer(color=tex.ramp(n("veins", .01), ["#33661f", "#5f9238"]), rough=.4),
   "Petal": [tex.layer(color=tex.ramp(tex.mark("along"), ["#b9cf7a", "#f3eee4", "#f3eee4"]), rough=.45), tex.layer(color="#d98aa0", mask=n("spots", .004, share=.35).step(.45, .6) * .7)], "Pollen": tex.layer(color="#a3501a", rough=.9)}, size=2048).done()
material("Petal", like="petals"); material("Leaf", like="foliage"); material("Lamprey", coat=.6, coat_rough=.08)
render("pic", of="SM_LampreyVase", light="product", size=[800, 1100], floor={"color": "#6c6a66", "z": 0}, camera={"turn": 25, "tilt": 16})
