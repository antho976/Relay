# Bodies held by rows of bones (c/serpent): a tail melted into a body, a hose with a skin of its own and a cap that bends along it, two arms on one bone.
# ---
h = Figure("SK_Tail").human(height=1.5)
h.row("tail", ["pelvis@180", (0, .32, .7), (0, .7, .45)], bones=8, r=(.05, .012), melt=.05)
h.done(tris=9000)
h.clip("Curl", fps=10).serpent("curl", row="tail")
# ---
p = Figure("SK_Hose").bone("root")
p.row("hose", [(0, 0, .3), (0, -.4, .2), (.3, -.6, .1)], bones=10, r=.02, mat="Rubber", tris=600)
p.add(solid.box((.02, .3, .02), at=(0, -.2, .29)), "Steel", bone="hose_*")
p.done(tris=2000)
p.clip("Wave", fps=10, loop=True).serpent("sway", row="hose")
# ---
k = Figure("SK_Arms").bone("root")
for i in range(2): k.serpent("tentacle", name="arm_%d" % i, length=.6, parent="root", tris=900, at=(i * .4, 0, 0))
k.done(tris=4000)
k.clip("Both", fps=10).serpent("sway", row="arm_0", seconds=1.5).serpent("reach", row="arm_1", to=(.4, -.3, .3))
