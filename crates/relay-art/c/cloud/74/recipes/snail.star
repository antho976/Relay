# 1. A snail whose shell is a chapel.
n = tex.noise
turns, k = 3.0, 1.9
def s_at(a): return pow(k, a / 360.0)
smax = s_at(turns * 360)
R, H = .29, .52
path_pts = []
for i in range(int(turns * 24) + 1):
    a = i * 15.0
    s = s_at(a) / smax
    path_pts.append((R * s * cos(radians(a)), R * s * sin(radians(a)), H * (1 - s)))
shell = solid.sweep(path.circle(.200, n=28), path_pts, scale=lambda t: (1 + t * (smax - 1)) / smax, up=(0, 0, 1))
shell = shell.add(solid.cyl(.02, .14, r2=.012, at=(0, 0, H), seg=20))
# buttresses and lancet windows round the last whorl
def lancet(w, h, t):
    o = [(-w, 0), (w, 0), (w, h * .55)] + [(w - 2 * w * (1 - cos(radians(b))), h * .55 + 2 * w * sin(radians(b)) * .87) for b in range(10, 61, 10)]
    o += [(-x, y) for x, y in o[:1:-1]][1:]
    return solid.sheet(o, [], t)
c = solid.clay(fine=.004).meld(shell, join=0)
win, frames = [], []
for i in range(9):
    a = 360.0 * turns - 40 - i * 34
    s = s_at(a) / smax
    r = (R + .200) * s
    at = (r * cos(radians(a)), r * sin(radians(a)), H * (1 - s) - .07 * s)
    f = lancet(.036 * s, .15 * s, .10 * s).move(at=(0, 0, -.05 * s)).move(rot=(90, 0, a + 90)).move(at=at)
    g = lancet(.05 * s, .185 * s, .05 * s).move(at=(0, -.016 * s, -.035 * s)).move(rot=(90, 0, a + 90)).move(at=at)
    win.append(f); frames.append(g)
for g in frames: c = c.meld(g, join=.004)
for f in win: c = c.meld(f, cut=True, join=0)
a = Asset("SM_SnailChapel")
a.add(c.move(at=(0, .05, .27)), "Stone")
# steeple
sp = solid.cyl(.075, .16, at=(0, 0, .08), seg=8).join(solid.cyl(.092, .22, r2=.002, at=(0, 0, .27), seg=8))
sp = sp.cut(*[lancet(.014, .08, .3).move(rot=(90, 0, q)).move(at=(0, 0, .05)) for q in (22.5, 112.5)])
a.add(sp.weather("stone", age=.4).move(at=(0, .05, .80)), "Stone")
a.add(solid.box((.008, .008, .08), at=(0, 0, .04)).join(solid.box((.046, .008, .008), at=(0, 0, .05))).move(at=(0, .05, 1.17)), "Gold")
# snail
b = solid.clay(fine=.004)
b = b.limb([(0, .62, .012, .03, .02), (0, .35, .05, .10, .05), (0, 0, .07, .17, .075), (0, -.35, .075, .15, .08), (0, -.56, .13, .10, .09), (0, -.66, .20, .07, .07)])
b = b.ball((0, -.69, .23), (.075, .08, .07), join=.05)
b = b.limb([(.035, -.70, .27, .020), (.060, -.75, .33, .014), (.075, -.785, .39, .0125), (.085, -.80, .445, .012)], both=True, join=.02).ball((.086, -.802, .455), .019, both=True, join=.004, mark="eye")
b = b.limb([(.03, -.75, .21, .014), (.055, -.82, .20, .009)], both=True, join=.01)
b = b.flap([(.17, .3, .01), (.21, 0, .008), (.19, -.35, .01), (.06, -.6, .02), (-.06, -.6, .02), (-.19, -.35, .01), (-.21, 0, .008), (-.17, .3, .01), (0, .72, .006)], .016, join=.03)
b = b.strokes((.008, .02), (.002, .006), (.02, .06), n=2600, along=(0, 1, 0), spread=35, spare="eye", seed=3)
a.add(b, "Snail")
a.add(solid.ball((.20, .26, .12), at=(0, .04, .13)), "Snail")
a.texture({"Stone": tex.like("limestone", moss=.25, dirt=.5), "Gold": tex.like("gold"),
  "Snail": [tex.layer(color=tex.ramp(n("fbm", .12, rough=.6, warp=.3) * .7 + n("fbm", .012, rough=.7, seed=2) * .4 - .05, ["#5a4630", "#8d7450", "#c3a878"]), rough=.32),
            tex.layer(color="#2e2217", rough=.4, mask=tex.cavity(.008) * .8), tex.layer(color="#15100b", rough=.05, mask=tex.mark("eye") * tex.stamp((.088, -.822, .458), .020, "disc", dir=(0, 1, 0), both=True))]}, size=2048).done()
render("pic", of="SM_SnailChapel", light="product", size=[1000, 800], floor={"color": "#75736c", "z": 0}, camera={"turn": -52, "tilt": 12})
