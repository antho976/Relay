# One with all that is theirs alone: wings that are seen through, hair, and what it does; and one that is a prop, its wings under cases.
b = Figure("SK_Bee"); b.insect("bee", long=.3, hair=.3, tris=4000, size=512); b.done()
b.clip("Walk", loop=True, fps=10).insect("walk", slope=20)
b.clip("Dead", fps=10).insect("dead")
a = Asset("SM_Beetle"); a.add(forge.insect("beetle", long=.1, tris=4000)); a.done()
