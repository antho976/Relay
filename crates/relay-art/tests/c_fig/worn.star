# People in clothes, for c/fig/test.c: how much of a figure is held at once while it is made.
# ---
f = Figure("SK_Worn")
f.human(tris=2500)
f.add(cloth.wear("trousers", on=f), "Denim")
f.add(cloth.wear("shirt", on=f), "Linen")
f.armor(["breastplate"], "Steel")
f.done(lods=[.5])
