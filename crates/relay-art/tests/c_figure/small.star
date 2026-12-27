# --- a grown one
f = Figure("SK_Worm")
f.bone("root", at=(0, 0, 0))
f.bone("a", parent="root", at=(0, 0, .3))
f.bone("b", parent="a", at=(0, 0, .8))
f.bone("c", parent="b", at=(0, .1, 1.3))
f.cap("a", "b", .12)
f.cap("b", "c", .09)
f.done()
