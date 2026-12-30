# a painted cupboard door: flowers by brush, a worn knob
a = Asset("SM_Cupboard")
a.box((.5, .03, .9), at=(0, 0, .45), mat="Board", bev=.004)
a.box((.5, .02, .09), at=(0, -.025, .045), mat="Rail", bev=.004)
a.box((.5, .02, .09), at=(0, -.025, .855), mat="Rail", bev=.004)
a.box((.08, .02, .72), at=(-.21, -.025, .45), mat="Rail", bev=.004)
a.box((.08, .02, .72), at=(.21, -.025, .45), mat="Rail", bev=.004)
a.lathe([(0, 0), (.012, 0), (.012, .012), (.02, .02), (.022, .03), (.016, .038), (0, .04)], "Knob", at=(.21, -.035, .47), rot=(90, 0, 0), seg=32)
a.used((.21, -.04, .47), .07)
S = tex.strokes
def leaf(x, z, dx, dz, w=.03):
    return [(x, -.015, z), (x + dx * .5 - dz * .12, -.015, z + dz * .5 + dx * .12), (x + dx, -.015, z + dz)]
stem = [(0, -.015, .14), (.02, -.015, .3), (-.015, -.015, .45), (.0, -.015, .62)]
leaves = [leaf(.015, .24, .09, .05), leaf(.015, .28, -.08, .07), leaf(-.005, .38, .10, .06), leaf(-.01, .43, -.09, .05), leaf(-.01, .5, .07, .06)]
R, r = .07, .022
petals = [[(r * cos(t * 45), -.015, .66 + r * sin(t * 45)), (R * cos(t * 45), -.015, .66 + R * sin(t * 45))] for t in range(8)]
milk = tex.mat(tex.layer(color=tex.ramp(tex.noise("fbm", .3, rough=.6), ["#3d5a58", "#486863"]), rough=.6, metal=0))
wood = tex.like("wood", kind="oak", wear=.4, boards=0)
worn = tex.max(tex.cause("edges", much=.6), tex.cause("hands", much=.7))
def coat(m): return m.where((tex.noise("fbm", .04, rough=.7, warp=.3) - worn).step(.0, .08), thick=.0002)
flower = [
  tex.paint(S(stem, wide=[.004, .008, .006, .004], hair=.4), "#2b4a2a", thick=.0002),
  tex.paint(S(leaves, wide=[.002, .026, .02, .001], hair=.7, uneven=.5), ["#3f6a33", "#7d9a48"], thick=.0003, wet=.4),
  tex.paint(S(petals, wide=[.01, .04, .034, .012], hair=.75, uneven=.4), ["#b5402c", "#d8694a"], thick=.0004, wet=.3),
  tex.paint(S(petals, wide=[.002, .012, .003], hair=.9, lasts=.5), "#f0d8b8", thick=.0002, wet=.3),
  tex.paint(S(on=tex.ball((0, -.015, .66), .022).step(1.05, .95), wide=.006, long=.006, every=.005), ["#d9a92e", "#8a5a1c"], thick=.0006),
]
grime = tex.layer(color="#2a1f14", rough=.5, metal=0, mask=tex.cause("hands", much=.6) * .5)
a.texture({
  "Board": wood.add(coat(milk.add(flower)), tex.layer(color="#241a10", rough=.9, metal=0, mask=tex.cause("joints") * .7)),
  "Rail": wood.add(coat(tex.mat(tex.layer(color="#c9b98c", rough=.6, metal=0), tex.paint(S([[(-.24, -.035, .045), (.24, -.035, .045)], [(-.24, -.035, .855), (.24, -.035, .855)]], wide=.012, uneven=.5), "#8a3a28"))), grime),
  "Knob": tex.like("brass", wear=.3).add(tex.layer(color="#3a2c14", rough=.8, metal=0, mask=(1 - tex.cause("hands", much=.8)) * .7 * tex.cause("hollow", much=.9))),
}, size=2048)
a.done()
