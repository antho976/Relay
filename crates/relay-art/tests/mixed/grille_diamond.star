# Gratings with their holes on their points, in rows.
for i, (w, h, cell) in enumerate([(.588, .776, .069), (.4, .3, .05), (.9, .35, .04)]):
    a = Asset("SM_Grate%d" % i); a.add(solid.grille(w, h, cell, how="diamond"), "Steel"); a.done()
