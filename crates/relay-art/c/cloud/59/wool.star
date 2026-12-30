c = solid.clay().ball((0, 0, .3), (.22, .34, .22)).ball((0, -.34, .46), .13, join=.06)
for x in (-.12, .12):
    for y in (-.18, .2): c = c.limb([(x, y, .22, .06), (x, y, .02, .05)], join=.03)
material("Hide", color="#40342a", rough=.8)
w = Asset("SM_Woolly")
w.add(c, "Hide")
w.add(c.comb("wool", .04, by=tex.toward((0, 0, .1), (0, 0, .2)) * tex.toward((0, -.42, 0), (0, -.3, 0)), color="#d8ccb0"), "Fleece")
w.done(lods="auto")
