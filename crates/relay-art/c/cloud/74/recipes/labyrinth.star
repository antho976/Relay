# 66. A stump whose rings are a labyrinth.
n = tex.noise
rng = Rng("maze")
R0 = .42
def edge(q): return R0 * (1 + .05 * sin(2 * q + .5) + .035 * sin(5 * q + 2) + .02 * sin(9 * q))
c = solid.clay(fine=.005)
st = solid.loft([[(edge(radians(d)) * k * cos(radians(d)), edge(radians(d)) * k * sin(radians(d)), z) for d in range(0, 360, 4)] for z, k in [(0, 1.18), (.10, 1.06), (.22, 1.0), (.40, .97)]])
c = c.meld(st, join=0)
for i in range(8):
    q = radians(i * 45 + rng.uniform(-10, 10))
    c = c.limb([(.34 * cos(q), .34 * sin(q), .20, .09), (.50 * cos(q), .50 * sin(q), .07, .075), (.72 * cos(q + .15), .72 * sin(q + .15), .0, .035), (.86 * cos(q + .3), .86 * sin(q + .3), -.04, .010)], join=.06)
side = tex.axis("z")
c = c.tufts((.012, .026), (.006, .014), (.06, .16), n=2600, along=(0, 0, 1), spread=12, lift=.10, within=((-1, -1, -.1), (1, 1, .375)), mark="bark", seed=1)
# the labyrinth: rings as walls, gates in them, spokes that close the way
walls = 7
top, dp, wd = .40, .055, .030
grooves = []
gates = [rng.uniform(0, 360) for i in range(walls + 1)]
tools = []
for k in range(walls):
    f0 = .13 + .108 * k
    pts = []
    # a groove all round but for one bar, where the way is closed
    bar = gates[k] + rng.uniform(70, 280)
    span = 360 - degrees(.050 / (R0 * f0))
    m = 24 + 10 * k
    for i in range(m + 1):
        d = radians(bar + (360 - span) / 2 + span * i / m)
        pts.append((edge(d) * f0 * cos(d), edge(d) * f0 * sin(d), 0))
    tools.append(solid.sweep([(-wd / 2, -dp), (wd / 2, -dp), (wd / 2 + .003, .02), (-wd / 2 - .003, .02)], pts, up=(0, 0, 1)).move(at=(0, 0, top)))
    # the gate outward to the next ring
    d = radians(gates[k + 1])
    f1 = f0 + .108 if k < walls - 1 else 1.1
    p, q = edge(d) * f0, edge(d) * f1
    tools.append(solid.box((q - p + .01, wd, dp + .02), at=((p + q) / 2, 0, top - dp / 2 + .01)).move(rot=(0, 0, degrees(d))))
tools.append(solid.cyl(.040, dp + .02, at=(0, 0, top - dp / 2 + .01), seg=40))
tools.append(solid.box((R0 * .13 , wd, dp + .02), at=(R0 * .065, 0, top - dp / 2 + .01)).move(rot=(0, 0, gates[0])))
c = c.cut(*tools)
a = Asset("SM_LabyrinthStump")
a.add(c, "Bark", inside="Heart")
# moss in the ways, a marble lost in it
a.add(solid.cyl(.36, .004, at=(0, 0, top - dp + .002), seg=48), "Moss")
a.add(solid.ball(.011, at=(edge(1.0) * .562 * cos(1.0), edge(1.0) * .562 * sin(1.0), top - dp + .015), seg=32), "Marble")
rr2 = tex.line([(0, 0, 0), (0, 0, 1)], "off")
a.texture({"Bark": [tex.layer(color=tex.ramp(n("fbm", .012, rough=.7) * .5 + n("fbm", .12, seed=2) * .4, ["#a97b4b", "#c99e68", "#dfbd88"]), rough=.6),
       tex.layer(color="#7a5230", mask=tex.noise("cracks", .10, seed=4, warp=.2).step(.04, .01) * .8),
       tex.layer(color=tex.ramp(n("fbm", .05, rough=.75) , ["#2e2117", "#5d4632", "#8b745a"]), rough=.9, mask=tex.mark("bark")),
       tex.layer(color="#51692a", rough=.95, mask=tex.mark("bark") * n("fbm", .2, rough=.65, seed=7).step(.55, .7))],
   "Heart": [tex.layer(color=tex.ramp(n("fibres", .01), ["#8d6238", "#c0935c"]), rough=.65), tex.layer(color="#3d2814", mask=tex.cavity(.015) * .8)],
   "Moss": tex.like("moss"), "Marble": tex.layer(color="#2f6fb0", rough=.04)}, size=2048).done()
render("pic", of="SM_LabyrinthStump", light="product", size=[1000, 850], floor={"color": "#7b7a70", "z": 0}, camera={"turn": 20, "tilt": 42})
