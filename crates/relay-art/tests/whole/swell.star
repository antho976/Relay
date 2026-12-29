# Where clay's places lie: depths from the upright middle plane of a thing seen a little from above, and mirror images over any plane.
def like(what, a, b, by=.0011):
    for k in range(3):
        if abs(a[k] - b[k]) > by:
            fail(what, "is at", a, "not", b)
def mid(c):
    lo, hi = c.bounds()
    return [(lo[k] + hi[k]) / 2 for k in range(3)]
def seen(**k):
    return solid.clay(unit=.001, seen="right", at=(100, 300), fine=.002, **k)
up, high = math.cos(math.radians(20)), math.sin(math.radians(20))
# "right" looks along +x: nearer is -x. 30 pixels from the middle at every height, and still under its pixel, whose height is z cos - (-x) sin.
for y in (280, 60):
    like("a depth from the middle", mid(seen(tilt=20, upright=True).ball((100, y, 30), 10)), (-.03, 0, (.001 * (300 - y) + .03 * high) / up))
like("without upright", mid(seen(tilt=20).ball((100, 60, 0), 10)), (.24 * high, 0, .24 * up))
like("without a tilt", mid(seen(upright=True).ball((100, 60, 30), 10)), (-.03, 0, .24))
# A turned head's own plane, by two places that are each other's image.
two = seen().ball((130, 100, 20), 10, both=((100, 100, 0), (100, 140, 0)))
like("a mirrored pair", mid(two), (-.02, -.03, .18))
like("its size", [two.bounds()[1][k] - two.bounds()[0][k] for k in range(3)], (.02, .02, .06))
c = seen(tilt=20, upright=True).limb([(100, 290, 0, 20), (100, 100, 0, 14)]).pull([((100, 100), (120, 100))], reach=40, both=True).soften([(100, 200, 12)], both=True)
c = c.swell([(16, 5, [(95, 260), (100, 220)]), (12, 4, [(90, 170), (110, 165)], (100, 190))], both=True, mark="vein")
lo, hi = c.bounds()
if abs(lo[0] + hi[0]) > .0015:
    fail("its two sides are not alike", lo, hi)
a = Asset("SM_Swell")
a.add(c, "Bronze")
a.texture({"Bronze": [tex.layer(color="#5a4630", metal=1, rough=.4), tex.layer(color="#80a080", mask=tex.mark("vein"))]}, size=256).done(tris=4000)
