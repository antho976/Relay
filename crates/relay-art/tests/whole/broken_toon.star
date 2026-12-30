# A painted thing under a look with a line round it, broken: its pieces read the lists that the line had gone on in.
look("toon")
a = Asset("SM_A"); a.add(solid.box((.2, .1, .1), bev=.004), "Wood"); a.add(solid.cyl(.01, .3), "Steel"); a.texture({"Wood": tex.like("wood"), "Steel": tex.like("steel")}, size=64); a.done(shatter=shatter(3))
