# Cloth that waves on bones, and one that light comes through.
f = Figure("SK_Flag"); f.add(solid.cyl(.03, 3.1), "Pine")
f.flag("Cloth", at=(0, 0, 3), size=(1.5, 1)); f.done()
a = Asset("SM_Curtain"); a.add(cloth.curtain(2.4, 1.8, span=1.4, folds=6), "Muslin"); a.done(collide="none")
material("Muslin", color="#e8e4da", sheer=.5)
