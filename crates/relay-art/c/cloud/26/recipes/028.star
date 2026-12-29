# 28. A living tree that walks
f = Figure("SK_Treant")
f.skeleton("giant", height=4.2, legs=.8, arms=1.25)
def lb(pts, up="z", strands=9):
    return solid.clay(fine=.02).limb(pts, strands=strands, deep=.25)
P = f.at
def arm(a, b, r, r2, s):
    p, q = P(a), P(b)
    f.add(solid.clay(fine=.022).limb([(p[0], p[1], p[2], r), ((p[0] + q[0]) / 2 + s * .05, (p[1] + q[1]) / 2 + s * .04, (p[2] + q[2]) / 2, (r + r2) / 2), (q[0], q[1], q[2], r2)], strands=9, deep=.3), "Bark", bone=a, both=True)
arm("upperarm_l", "lowerarm_l", .20, .15, 1); arm("lowerarm_l", "hand_l", .16, .10, -1)
arm("thigh_l", "calf_l", .30, .22, 1); arm("calf_l", "foot_l", .24, .24, -1)
f.add(solid.clay(fine=.025).limb([(0, 0, P("pelvis")[2] - .2, .42), (.03, .02, P("spine_03")[2], .48), (0, 0, P("neck_01")[2] + .2, .40), (0, 0, P("head")[2] + .5, .30)], strands=17, deep=.25).ball((0, -.38, P("head")[2] - .1), (.10, .16, .22), join=.05).ball((.17, -.34, P("head")[2] + .16), (.08, .1, .05), join=.02, cut=True, both=True).ball((0, -.36, P("head")[2] - .34), (.18, .12, .05), join=.02, cut=True), "Bark", bone="spine_04")
for k in range(5):
    a = -60 + 30 * k
    f.add(solid.clay(fine=.015).limb([(0, 0, 0, .05), (.35 * sin(radians(a)), -.35 * cos(radians(a)), -.12, .03), (.6 * sin(radians(a)), -.6 * cos(radians(a)), -.22, .012)], strands=5, deep=.3), "Bark", at="foot_l+0,0,.05", bone="foot_l", both=True)
    f.add(solid.clay(fine=.012).limb([(0, 0, 0, .04), (.18 * sin(radians(a)), -.05, -.3, .022), (.3 * sin(radians(a)), -.12, -.6, .008)], strands=5, deep=.3), "Bark", at="hand_l", bone="hand_l", both=True)
top = world.tree("oak", height=2.4, clear=.1, tris=40000, seed=5)
f.add(top, at="head+0,0,.35", bone="head", mats={"Bark": "Bark"})
f.add(solid.ball(.04), "Eye", at="head+.17,-.24,.16", bone="head", both=True)
f.texture({"Bark": tex.like("bark", kind="oak", moss=.5)}, size=2048)
material("Leaves", like="foliage", color="#4a6a22")
material("Eye", glow="#ffd24a", power=6)
f.done(tris=250000)
f.clip("Walk", loop=True).walk(1.2, style="heavy")
render("r", of={"of": "SK_Treant", "clip": "Walk", "time": .3}, light="day", background="#55606a", floor="#4a4a3a", size=[900, 1000])
