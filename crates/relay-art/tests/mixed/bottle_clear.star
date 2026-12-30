# A bottle of clear glass has a straight side: no point of it between the foot and what is in it.
for i in (14, 15):
    a = Asset("SM_Bottle%d" % i); a.add(room.goods("bottle", seed=i)); a.done()
room.stock("Bar", (1, .5, .4), "bar", at=(0, 0, 0), full=.75, how="heap", seed=12, size=512, lods=False)
