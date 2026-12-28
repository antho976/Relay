# People in clothes, for c/fig/test.c: how much of a figure is held at once while it is made.
# ---
f = Figure("SK_Worn")
f.human(tris=4000)
f.add(cloth.wear("trousers", on=f), "Denim")
f.armor(["breastplate"], "Steel")
f.done()
