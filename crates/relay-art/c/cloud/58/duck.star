b = solid.clay(fine=.0022)
b = b.limb([(0, .10, .075, .055), (0, .02, .075, .075), (0, -.06, .085, .06)])
b = b.limb([(0, .10, .08, .05), (0, .165, .105, .018)])
b = b.limb([(0, -.06, .10, .045), (0, -.085, .165, .032)], join=.03)
b = b.ball((0, -.095, .19), .040, join=.02)
b = b.limb([(0, -.125, .185, .018), (0, -.165, .178, .013), (0, -.18, .176, .011)], join=.01)
a = Asset("SM_Duck")
a.add(b, "Duck")
a.box((.10, .22, .02), at=(0, .02, .01), mat="Foot", bev=.002)
whole = tex.facing((0, 0, 1)).step(-3, -2)
back = tex.ball((0, .06, .14), .1).step(1.15, .9)
head = tex.ball((0, -.10, .185), .06).step(1.2, 1.05)
bill = tex.ball((0, -.165, .178), .035).step(1.05, .95)
S = tex.strokes
a.texture({
 "Duck": tex.mat(
   tex.like("wood", kind="pine", wear=.3, boards=0),
   tex.mat(
     tex.paint(S(on=whole, wide=.013, long=.045, hair=.7), tex.between([((0, 0, .02), "#cfc4ad"), ((0, -.1, .06), "#6e3a24"), ((0, .16, .1), "#22201d"), ((0, .05, .15), "#6d6254"), ((0, .05, .05), "#b9ad97")]), thick=.0004),
     tex.paint(S(on=back, wide=.006, long=.022, hair=.8, every=.009, lasts=.8), ["#4a4036", "#8a7c68", "#5f5548"], thick=.0003),
     tex.paint(S(on=head, wide=.008, long=.02, hair=.7), tex.ramp(tex.axis("z").step(.13, .23), ["#10231c", "#1c5a3f", "#3f8f5c"]), thick=.0004),
     tex.paint(S(on=bill, wide=.006, long=.016, hair=.4), ["#b98a2a", "#d2a640"], thick=.0003),
     tex.paint(S([(-.06, -.085, .135), (0, -.13, .125), (.06, -.085, .135)], wide=[.004, .009, .008, .003], both=True), "#e9e2d0", thick=.0004),
     tex.paint(S([(-.075, -.02, .09), (-.078, .03, .10), (-.065, .08, .10)], wide=[.002, .012, .014, .002], both=True), "#274b86", thick=.0004, wet=.3),
     tex.layer(color="#0c0b0a", rough=.15, mask=tex.stamp((-.037, -.108, .197), .011)), tex.layer(color="#0c0b0a", rough=.15, mask=tex.stamp((.037, -.108, .197), .011)),
   ).where((tex.noise("fbm", .03, rough=.7) - tex.cause("edges", much=.7, scale=.5)).step(.05, .1), thick=.0002),
   tex.layer(color="#3a2a1a", rough=.7, mask=tex.cause("hollow", scale=.4) * .7)),
 "Foot": tex.mat(tex.like("wood", kind="walnut"), tex.layer(color="#d8c79a", rough=.5, metal=0, mask=tex.stamp((0, -.09, .01), .009, "star")), tex.layer(color="#120d08", rough=.9, mask=tex.cause("joints", scale=.5))),
}, size=2048)
a.done(tris=12000)
