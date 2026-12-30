# a fish-shaped ceramic vessel: glaze runs, wax resist stripes, both= and seen=
b = solid.clay(fine=.003)
b = b.limb([(0, .16, .16, .02), (0, .08, .15, .07), (0, -.02, .15, .085), (0, -.12, .15, .06), (0, -.17, .15, .03)])
b = b.limb([(0, .16, .16, .02), (0, .21, .20, .012), (0, .23, .24, .01)], join=.02)
b = b.limb([(0, .16, .16, .02), (0, .21, .12, .012), (0, .23, .08, .01)], join=.02)
b = b.limb([(0, .05, .20, .03), (0, 0, .25, .015), (0, -.04, .235, .02)], join=.03)
b = b.limb([(0, .04, .12, .04), (0, .03, .04, .05), (0, .03, .005, .06)], join=.03)
a = Asset("SM_FishPot")
a.add(b, "Clay")
S = tex.strokes
stripes = [[(.09, y, .24 - .02 * i), (.09, y - .02, .15), (.08, y, .10)] for i, y in enumerate([.10, .06, .02, -.02, -.06])]
a.texture({"Clay": tex.mat(
  tex.layer(color=tex.ramp(tex.noise("fbm", .06, rough=.7), ["#8a5a3c", "#a06a46"]), rough=.85, metal=0),
  tex.layer(color="#3c4f58", rough=.12, metal=0, height=.0008, fill=.8, mask=(tex.axis("z") + tex.noise("fbm", .05, rough=.5) * .04).step(.05, .055)),
  tex.paint(S(on=tex.axis("z").step(.05, .07) * tex.axis("z").step(.10, .08), run=.05, wide=[.012, .008, .011], every=.022, hair=0, soft=.6, uneven=.8), "#3c4f58", rough=.12, thick=.0012),
  tex.paint(S(stripes, wide=[.004, .013, .01, .002], both=True, hair=.6, lasts=.9), tex.between([((0, .12, .15), "#d9c38a"), ((0, -.08, .15), "#e8e2d2"), ((0, 0, .08), "#b98a4a")]), rough=.25, thick=.0005, wet=.35),
  tex.paint(S(on=tex.ball((0, -.13, .15), .05).step(1.05, .95), wide=.014, long=.018, every=.012, hair=.1), ["#e3dcc8", "#c9b98c"], rough=.2, thick=.0006),
  tex.paint(S(at=[(-.05, -.135, .165)], both=True, wide=.022, long=.022, hair=.1, uneven=0), "#1a1510", rough=.1, thick=.0008),
  tex.layer(color="#4a2a18", rough=.8, metal=0, mask=tex.cause("edges", much=.8) * .8),
)}, size=2048)
a.done(tris=12000)
