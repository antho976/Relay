# A thing that breaks to pieces, with a line of ink round it.
look("toon")
a = Asset("SM_InkedShards")
a.tube([(0, 0, 0), (.2, 0, .3)], .02, "Glass")
a.box((.4, .3, .2), (-.159, .115, .279), "Gold")
a.done(shatter=shatter(6, seed=1))
