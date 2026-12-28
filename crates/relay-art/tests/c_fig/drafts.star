# A vest over a person who bends in two clips: `drafts` of c/fig/test.c.
# ---
f = Figure("SK_Clad")
f.human(tris=4000)
f.add(cloth.wear("vest", on=f, step=.06, time=.1), "Linen")
f.clip("Bow", .2).keys("thigh_l", [(0, (0, 0, 0)), (.1, (0, 60, 0)), (.2, (0, 0, 0))])
f.clip("Nod", .1).keys("head", [(0, (0, 0, 0)), (.1, (10, 0, 0))])
f.done(ao=0, lods=[.5])
