# Someone takes a cup from a table: what a clip holds of a scene, for `kept` of c/fig/test.c.
# ---
m = Figure("SK_Host")
m.human(masc=.2, tris=4000)
m.eyes()
m.done()
table = solid.box((1.1, .5, .04), at=(0, -.62, .78))
c = m.clip("Cup")
c.scene({"table": table, "cup": solid.lathe([(0, 0), (.036, 0), (.038, .095), (.034, .095), (.032, .006), (0, .006)], at=(-.14, -.55, .80))})
c.grip("hand_r", "cup", start=.8, end=2.4, to=[(1.5, (-.05, -.42, 1.2)), (2.2, (.05, -.55, .848))])
