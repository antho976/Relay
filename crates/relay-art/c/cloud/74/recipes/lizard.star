# 59. A three-legged lizard with a sail of leaves.
n = tex.noise
rng = Rng("lizard")
c = solid.clay(fine=.0016)
sp = [(0, .42, .012, .004), (.05, .34, .012, .008), (.045, .24, .020, .014), (0, .15, .045, .022), (0, .06, .062, .034), (0, -.03, .066, .037), (0, -.10, .072, .030), (0, -.145, .085, .024), (0, -.175, .098, .026), (0, -.215, .098, .021), (0, -.25, .090, .012)]
c = c.limb(sp, join=.01)
c = c.ball((.021, -.190, .113), .0095, both=True, join=.002, mark="eye")
c = c.swell([(.007, .0025, [(.010, -.205, .118), (.016, -.186, .126), (.018, -.170, .118)])], both=True)
c = c.draw([(.003, -.0022, [(.004, -.252, .086), (.018, -.222, .086), (.026, -.18, .088)])], both=True, taper=.2)
def leg(c, hip, knee, foot, r, toes):
    c = c.limb([hip + (r,), knee + (r * .7,), (foot[0], foot[1], .012, r * .42)], join=.012)
    for d in toes:
        q = radians(d)
        c = c.limb([(foot[0], foot[1], .010, r * .40), (foot[0] + .020 * cos(q), foot[1] + .020 * sin(q), .010, r * .26), (foot[0] + .040 * cos(q), foot[1] + .040 * sin(q), .002, r * .10)], join=.004)
    return c
c = leg(c, (.028, -.075, .062), (.075, -.055, .066), (.090, -.105, 0), .016, (-130, -100, -70, -35))
c = leg(c, (-.028, -.075, .062), (-.078, -.085, .062), (-.085, -.030, 0), .016, (-190, -160, -130, -100))
# the third leg: one strong hind leg in the middle line, set aside of the tail
c = leg(c, (-.012, .085, .055), (-.074, .105, .072), (-.060, .165, 0), .020, (60, 95, 130, 165, 20))
c = c.strokes((.0036, .0046), (.0009, .0015), 0, n=9000, spare="eye", seed=2)
a = Asset("SM_SailLizard")
a.add(c, "Skin")
# the sail: leaves on stems out of the spine, tall in the middle
back = path.spline([(0, -.125, .097), (0, -.06, .098), (0, 0, .099), (0, .06, .091), (0, .12, .070), (.01, .19, .043)], 40)
for i in range(17):
    t = i / 16.0
    L = .035 + .115 * pow(sin(pi * (.10 + .80 * t)), 1.2)
    # out of the back, leaning after the tail; its sheet lies in the line of the back, as a sail does
    m = path.at(back, t, out=88 - 34 * t, turn=180, up=(1, 0, 0) if False else None) if False else xf(path.at(back, t).point((0, 0, 0)), to=vec.add(path.at(back, t).point((0, 0, 0)), (rng.uniform(-.10, .10), -.35 + 1.0 * t, 1)), up=(1, rng.uniform(-.2, .2), 0))
    a.add(solid.strip([(0, 0, 0), (0, .004, L * .5), (0, -.004, L)], curve([(0, .05 * L), (.12, .07 * L), (.45, .27 * L), (.75, .19 * L), (1, .004 * L)]), fold=14, wave=(5, .012 * L), n=26, across=6), "Leaf", m)
    a.add(solid.tube([(0, .0004, -.004), (0, .0044, L * .5), (0, -.0036, L * .95)], curve([.0024, .0013, .0004]), seg=8), "Stem", m)
veins = tex.noise("veins", .020, warp=.2)
a.texture({"Skin": [tex.layer(color=tex.ramp(n("fbm", .05, rough=.65) * .7 + n("fbm", .005, seed=2) * .4 - .05, ["#4a3a22", "#857040", "#b9a765"]), rough=.55), tex.layer(color="#2f4a24", mask=n("spots", .03, share=.5, seed=4).step(.42, .55) * tex.facing((0, 0, 1)).step(-.2, .5)),
       tex.layer(color="#e2d6a8", mask=tex.facing((0, 0, -1)).step(.2, .8)), tex.layer(color="#241a10", mask=tex.cavity(.0025) * .7),
       tex.layer(color="#d8701c", rough=.04, mask=tex.mark("eye")), tex.layer(color="#060505", rough=.03, mask=tex.mark("eye") * tex.stamp((.030, -.191, .114), (.0040, .013), "disc", dir=(-1, 0, 0), both=True))],
   "Leaf": [tex.layer(color=tex.ramp(tex.part() * .3 + tex.mark("along") * .7, ["#2d5a1e", "#6d9a2f", "#c2a23a"]), rough=.4), tex.layer(color="#a4532a", mask=tex.mark("across").step(.78, 1) * .8), tex.layer(color="#a9c86a", mask=veins.step(.86, .97) * .6)], "Stem": tex.layer(color="#8a5a34", rough=.5)}, size=2048).done()
material("Leaf", like="foliage")
render("pic", of="SM_SailLizard", light="product", size=[1100, 750], floor={"color": "#8b8374", "z": 0}, camera={"turn": -55, "tilt": 14})
