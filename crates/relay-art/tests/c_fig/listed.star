# Cloth in a list, on a figure that more cloth falls on, for c/fig/test.c: made on two threads it never came to an end.
# ---
f = Figure("SK_Listed")
f.bone("root")
f.bone("head", "root", (0, 0, .4))
f.cap("root", "head", .08, .07)
f.grow(.03, tris=300)
def hung(k):
    return cloth.hang(.06, along=["head+-.03,.09,%s" % (.01 * k), "head+.03,.09,%s" % (.01 * k)], on=f, w=.08, step=.03)
f.add(solid.scatter([hung(k) for k in range(4)], on=solid.box((.3, .3, .02)), n=8), "Bits", at="root", bone="root")
f.add(cloth.hang(.1, along=["head+-.03,.09,0", "head+.03,.09,0"], on=f, w=.08, step=.03), "Veil", bone="head")
f.done()
