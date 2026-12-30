# 96. A six-legged elk with moss saddles.
n = tex.noise
rng = Rng("elk")
c = solid.clay(fine=.006)
# long body, neck, head (looks to -Y)
c = c.limb([(0, 1.12, 1.30, .17, .19), (0, .85, 1.34, .27, .30), (0, .35, 1.30, .28, .33), (0, -.20, 1.32, .27, .33), (0, -.72, 1.38, .27, .36), (0, -1.0, 1.50, .19, .28)], up=(0, 0, 1))
c = c.limb([(0, -.90, 1.52, .17, .27), (0, -1.12, 1.78, .125, .19), (0, -1.26, 2.02, .10, .14)], up=(0, -1, 0), join=.12)
c = c.limb([(0, -1.24, 2.06, .105, .115), (0, -1.42, 2.02, .088, .10), (0, -1.62, 1.93, .060, .072), (0, -1.75, 1.87, .056, .060)], up=(0, 0, 1), join=.05)
c = c.ball((.020, -1.79, 1.885), (.014, .016, .010), both=True, cut=True, join=.004)
c = c.draw([(.010, -.007, [(.0, -1.80, 1.84), (.052, -1.72, 1.84), (.062, -1.60, 1.88)])], both=True)
c = c.ball((.090, -1.37, 2.075), .021, both=True, join=.006, mark="eye")
c = c.swell([(.03, .010, [(.07, -1.42, 2.11), (.10, -1.33, 2.10)])], both=True)
c = c.flap([(.08, -1.20, 2.12), (.16, -1.17, 2.16), (.25, -1.14, 2.17), (.18, -1.15, 2.10), (.09, -1.19, 2.07)], .022, both=True, join=.02)
c = c.limb([(0, 1.28, 1.36, .035), (0, 1.40, 1.26, .035), (0, 1.42, 1.17, .012)], join=.05)
def leg(c, x, y, front, swing):
    if front: P = [(x * .75, y, 1.28, .13, .19), (x, y - .02, .98, .080, .105), (x, y + swing * .4, .66, .054, .060), (x, y + swing * .75, .36, .036, .040), (x, y + swing, .12, .042, .046)]
    else: P = [(x * .72, y, 1.30, .15, .23), (x, y - .06, .98, .098, .14), (x, y + .12 + swing * .3, .66, .052, .066), (x, y + .08 + swing * .7, .36, .036, .042), (x, y + .03 + swing, .12, .042, .046)]
    c = c.limb(P, up=(0, -1, 0), join=.07)
    fy = P[-1][1]
    for s in (-1, 1):
        c = c.limb([(x + s * .020, fy - .005, .12, .028, .038), (x + s * .028, fy - .045, .03, .036, .052), (x + s * .028, fy - .055, .0, .040, .060)], up=(0, -1, 0), join=.008, mark="hoof")
    return c
for (y, front, sl, sr) in [(-.72, True, -.10, .10), (.10, True, .12, -.10), (.92, False, -.10, .12)]:
    c = leg(c, .17, y, front, sl)
    c = leg(c, -.17, y, front, sr)
c = c.swell([(.10, .018, [(.25, -.80, 1.5), (.26, -.65, 1.2)]), (.10, .016, [(.25, .95, 1.5), (.25, .80, 1.2)]), (.08, -.012, [(.28, .45, 1.45), (.28, .5, 1.1)])], both=True)
# antlers
def tine(c, pts, both=True): return c.limb(pts, both=both, join=.012, strands=4, deep=.003, mark="antler")
B = [(.055, -1.24, 2.14, .034), (.16, -1.12, 2.34, .030), (.34, -.92, 2.58, .027), (.47, -.80, 2.86, .023), (.50, -.88, 3.12, .014), (.46, -1.0, 3.26, .004)]
c = tine(c, B)
for p, e, m in [((.075, -1.22, 2.18), (.20, -1.62, 2.44), (.14, -1.48, 2.26)), ((.13, -1.15, 2.30), (.36, -1.50, 2.56), (.26, -1.36, 2.38)), ((.30, -.97, 2.53), (.56, -1.26, 2.78), (.46, -1.16, 2.60)), ((.42, -.84, 2.74), (.70, -.92, 3.05), (.60, -.88, 2.86)), ((.48, -.82, 2.95), (.62, -.62, 3.22), (.58, -.70, 3.06))]:
    c = tine(c, [p + (.022,), m + (.017,), e + (.003,)])
c = c.strokes((.012, .018), (-.003, .0035), (.04, .09), n=9000, along=[((0, -1.7, 1.9), (0, .8, .3)), ((0, -1.1, 1.7), (0, .4, -1)), ((0, 0, 1.4), (0, 1, -.3)), ((0, 0, .5), (0, 0, -1))], spread=14, seed=2)
c = c.tufts((.014, .024), (.006, .014), (.09, .17), n=700, along=(0, .25, -1), spread=14, lift=.2, strands=4, within=((-.22, -1.4, 1.35), (.22, -.9, 1.95)), mark="mane", seed=3)
a = Asset("SM_MossElk")
a.add(c, "Elk")
# moss saddles: two, between the pairs of legs, with fringe, small plants and a girth of root
def saddle(y0, seed):
    s = solid.surface(lambda u, v: ((.30 + .015 * sin(9 * v)) * sin((u - .5) * 3.5), y0 + (v - .5) * (.50 + .06 * cos((u - .5) * 6)), 1.32 + .355 * cos((u - .5) * 3.5)), nu=40, nv=24)
    return s
for i, y0 in enumerate((-.30, .50)):
    s = saddle(y0, i)
    pad = solid.clay(fine=.006).meld(s.thicken(-.035), join=0).tufts((.012, .022), (.010, .022), (.02, .05), n=5200, spread=80, lift=.8, seed=i, mark="moss")
    a.add(pad, "Moss")
    a.add(solid.rope([( .315 * sin(radians(q)), y0, 1.31 + .375 * cos(radians(q))) for q in range(92, 270, 8)], .016, strands=3), "Root")
    frond = solid.surface(lambda u, v: (.010 * (2 * v - 1) * sin(pi * (.1 + .9 * u)), .05 * u * u, .13 * u - .05 * u * u), nu=7, nv=3)
    a.add(frond.scatter(s, n=130, lean=35, align=.4, slope=(0, 60), seed=i, scale=(.5, 1.3)), "Frond")
    cap = solid.lathe([(0, 0), (.007, 0), (.006, .03), (.022, .030), (.026, .034), (.018, .048), (0, .054)], seg=16)
    a.add(cap.scatter(s, n=16, gap=.05, align=.3, lean=12, slope=(0, 45), seed=i + 4, scale=(.6, 1.5)), "Cap")
a.texture({"Elk": [tex.layer(color=tex.ramp(n("fbm", .25, rough=.65, warp=.3) * .6 + n("fbm", .02, rough=.7, seed=2) * .5 - .05, ["#5a3b22", "#8a6238", "#b58d5c"]), rough=.8),
       tex.layer(color="#3a2415", rough=.85, mask=tex.max(tex.axis("y").step(-.85, -1.15) * tex.axis("z").step(1.2, 1.4), tex.axis("z").step(.75, .45)) * .8), tex.layer(color="#cbb488", mask=tex.axis("y").step(1.12, 1.25) * .8),
       tex.layer(color="#2a1a10", mask=tex.mark("mane") * .6), tex.layer(color=tex.ramp(n("fbm", .05), ["#6d553a", "#cbb48c"]), rough=.55, mask=tex.mark("antler")), tex.layer(color="#1c1611", rough=.4, mask=tex.mark("hoof")),
       tex.layer(color="#120c08", rough=.04, mask=tex.mark("eye"))],
   "Moss": tex.layer(color=tex.ramp(n("fbm", .10, rough=.7) * .6 + n("fbm", .012, seed=3) * .4, ["#24380f", "#4d6b1e", "#8a9a3a"]), rough=.95), "Root": tex.like("bark", scale=.2), "Frond": tex.layer(color=tex.ramp(tex.part(), ["#3d6b22", "#8fb04a"]), rough=.5),
   "Cap": [tex.layer(color="#d8cbb0", rough=.6), tex.layer(color="#a83a20", rough=.35, mask=tex.facing((0, 0, 1)).step(.0, .2))]}, size=4096).done()
material("Frond", like="foliage")
render("pic", of="SM_MossElk", light="product", size=[1100, 1000], floor={"color": "#7d8078", "z": 0}, camera={"turn": -58, "tilt": 6})
