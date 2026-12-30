# A splintered end beside its board: each of its faces the way its neighbours look.
a = Asset("SM_Fence"); a.add(forge.boards((1, 1), broken=.4)); a.done()
b = Asset("SM_Till"); b.add(forge.chest((.6, .4, .3), broken=.5, open=60, seed=3)); b.done()
