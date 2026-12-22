# What CI writes out and runs the Khronos glTF validator on (.github/workflows/relay-art.yml), with
# home.star and textures.star: a figure with bones, helpers and a clip, a painted body, and an asset
# with a sparser version and broken pieces.
f = Figure("SK_Walker")
f.human(tris=6000)
f.twist()
f.clip("Walk", loop=True).walk(1.3)
tex.body(f)

a = Asset("SM_Jug")
a.lathe([(0, 0), (.08, 0), (.09, .1), (.05, .2), (0, .2)], "Clay")
a.done(lods=[.5], shatter=shatter(6))
