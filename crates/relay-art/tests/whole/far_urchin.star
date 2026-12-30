# (far.star is the stand-ins of c/far.) # Sparser versions of a thing of two stuffs: c/check/test.c. Thinning took all of the spines and told nobody; now they stay, and the last, too sparse for them, is told.
a = Asset("SM_Urchin")
a.add(solid.ball(.5, seg=64), "Clay")
pts, tris = [], []
for i in range(700):
    z = 1 - 2 * (i + .5) / 700
    r, t = sqrt(max(0, 1 - z * z)), i * 137.508
    way = (r * cos(t), r * sin(t), z)
    x = vec.mul(vec.norm(vec.cross(way, (.3, .5, .81))), .006)
    y = vec.cross(way, x)
    n = len(pts)
    pts += [vec.add(vec.mul(way, .5), vec.add(vec.mul(x, cos(k * 120)), vec.mul(y, sin(k * 120)))) for k in range(3)] + [vec.mul(way, .68)]
    tris += [(n, n + 1, n + 3), (n + 1, n + 2, n + 3), (n + 2, n, n + 3), (n + 2, n + 1, n)]
a.add(solid.mesh(pts, tris), "Bone")
a.done(lods=[.3, .015])
