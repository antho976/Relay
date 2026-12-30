look("lowpoly")
a = Asset("SM_Lowpoly_Cart"); a.box((.8, .6, .5), at=(0, 0, .25), mat="Oak", bev=.01); a.box((.2, .2, .2), at=(.2, 0, .6), mat="RedPaint"); a.done()
f = Figure("SK_Lowpoly_Man"); f.human(masc=.7, tris=8000); f.add(cloth.wear("tshirt", on=f), "Cotton"); f.add(cloth.wear("trousers", on=f), "Denim"); f.done()
f.clip("Walk", loop=True).walk(1.4)
