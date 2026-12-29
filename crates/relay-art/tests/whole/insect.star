# Two with all that is theirs alone: wings that are seen through, cases over them, hair, claws, and what they do.
b = Figure("SK_Bee"); b.insect("bee", long=.3, hair=.4, tris=5000, size=512); b.done()
b.clip("Walk", loop=True, fps=10).insect("walk", slope=20)
b.clip("Fly", loop=True, fps=10).insect("fly")
b.clip("Dead", fps=10).insect("dead")
c = Figure("SK_Crab"); c.insect("crab", long=2, tris=5000, size=512); c.done()
c.clip("Walk", loop=True, fps=10).insect("walk")
a = Asset("SM_Beetle"); a.add(forge.insect("beetle", long=.1, tris=4000)); a.done()
