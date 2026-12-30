# A torn sack by brushes alone, from a plain round pot of thin wall. Metres.
wall = [(0,0),(.19,0),(.22,.03),(.23,.10),(.23,.25),(.23,.40),(.23,.56),(.224,.56),(.224,.40),(.224,.25),(.224,.10),(.214,.036),(.186,.007),(0,.007)]
s = solid.lathe(wall, seg=72)
# it sags: the belly out, a dent, the neck drawn together, the rim up and down
s = s.sculpt([
  ("inflate", [(.3,-.08,.13),(.07,-.3,.12),(-.23,-.21,.14),(-.3,.12,.13),(0,.31,.12),(.27,.14,.13),(.3,-.08,.13)], .16, .045, {"taper": 0}),
  ("move", [(0,-.23,.30),(.01,-.18,.28)], .16),
  ("move", [(.17,.15,.34),(.13,.11,.31)], .14),
  ("move", [[(.23,0,.5),(.175,.02,.46)],[(-.23,.02,.5),(-.17,.0,.50)],[(0,.23,.5),(.0,.16,.47)],[(.02,-.23,.5),(.03,-.165,.44)]], .15),
  ("move", [[(.12,-.12,.55),(.14,-.15,.49)],[(-.15,-.09,.55),(-.19,-.13,.53)],[(-.09,.13,.55),(-.12,.18,.50)]], .08),
])
# folds run down from the drawn neck and out from the ground
def down(a, z0, z1, sway):
    return [(math.cos(a) * .32, math.sin(a) * .32, z0), (math.cos(a + sway) * .33, math.sin(a + sway) * .33, (z0 + z1) / 2), (math.cos(a + sway * .4) * .34, math.sin(a + sway * .4) * .34, z1)]
rng = Rng("sack")
high = [down(k * .449 + rng.uniform(-.1, .1), .46 + rng.uniform(-.03, .02), .20 + rng.uniform(-.06, .06), rng.uniform(-.2, .2)) for k in range(14)]
between = [down((k + .5) * .449 + rng.uniform(-.1, .1), .44 + rng.uniform(-.03, .02), .22 + rng.uniform(-.06, .06), rng.uniform(-.2, .2)) for k in range(14)]
low = [down(k * .57 + rng.uniform(-.2, .2), .03, .13 + rng.uniform(-.03, .06), rng.uniform(-.25, .25)) for k in range(11)]
s = s.sculpt([
  ("build", high, (.036,.02), .012, {"taper": .4}),
  ("crease", between, (.026,.014), -.009, {"taper": .5}),
  ("build", low, (.045,.03), .006, {"taper": .5}),
  ("smooth", None, .006),
])
# torn: the rim pressed down along the wall in rents, each a little deeper and narrower than the pull before; threads drawn out of the edges
rents = [(-.075, -.19, .5), (-.03, -.18, .5), (.2, .03, .5)]
for x, y, z in rents:
    for r, down_ in [(.034, .035), (.026, .035), (.018, .03)]:
        s = s.sculpt("move", [(x, y, .64), (x, y, .64 - down_)], r, fall=.25)
a = Asset("SM_Sack")
a.add(s, "Sack")
a.texture({"Sack": tex.like("canvas")})
a.done(tris=60000)
