# Combed hair of every kind and make, small, for the tools that watch memory: c/make/test.c. Each asset is one line.
s = solid.ball(.1, at=(0, 0, .1), seg=16)
a = Asset("SM_A"); a.add(s, "Hide"); a.add(s.comb("fur", .02, tris=1500, by=tex.facing((0, 0, 1)) + .4, lines=[(0, -.1, .1), (0, 0, .2), (0, .1, .1)], other="#c0a070"), "Fur"); a.done(lods="auto")
a = Asset("SM_B"); a.add(s.fewer(200), "Hide"); a.add(s.comb("wool", .02, tris=1500, side="top"), "Wool"); a.texture({"Hide": tex.like("leather")}, size=64); a.done(lods=[.5, .1])
a = Asset("SM_C"); a.add(s.comb("bristle", .02, n=60, tris=1000, cut=solid.box((1, 1, .1)), within=solid.box((1, 1, .23), at=(0, 0, .115))), "Bristle"); a.add(s.comb("grass", .04, n=40, tris=800).move((1, 0, 0)), "Grass"); a.done()
a = Asset("SM_D"); a.add(s.comb("hair", .2, tris=1500, into=[(0, -.1, .15), (0, -.16, .1), (0, -.14, -.05)], plait=3, tied=[.1, .9]), "Hair"); a.add(s.comb("feather", .05, tris=900, part=[(0, 0, .2), (0, .05, .18)], swirl=((0, 0, .2), 60, .1), curl=.01, turns=20).move((1, 0, 0)), "Down"); a.done(lods=[.3])
