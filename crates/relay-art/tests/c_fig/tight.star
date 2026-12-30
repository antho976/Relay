# A close suit, for c/fig/test.c.
# ---
f = Figure("SK_Tight")
f.skeleton("biped", height=1.8, fingers=False)
for a, b, r, r2 in [("pelvis", "spine_02", .13, .125), ("spine_02", "spine_04", .125, .14), ("neck_01", "head", .06, .055)]:
    f.cap(a, b, r, r2, melt=.05)
for s in ["_l", "_r"]:
    f.cap("clavicle" + s, "upperarm" + s, .06, .06, melt=.03)
    f.cap("upperarm" + s, "lowerarm" + s, .05, .04, melt=.02)
    f.cap("lowerarm" + s, "hand" + s, .042, .03, melt=.02)
    f.cap("thigh" + s, "calf" + s, .08, .055, melt=.03)
    f.cap("calf" + s, "foot" + s, .055, .04, melt=.02)
f.grow(.03, tris=2500)
f.wear("Suit", ["spine", "pelvis", "clavicle", "upperarm", "lowerarm", "thigh", "calf"], out=.0015)
f.texture({"Skin": tex.like("skin"), "Suit": tex.like("latex")}, size=256)
f.done()
# ---
f = Figure("SK_Worm_Tight")
f.bone("root")
f.bone("spine_01", "root", (0, 0, .1))
f.bone("head", "spine_01", (0, 0, .4))
f.cap("spine_01", "head", .08, .07)
f.grow(.02, tris=600)
f.wear("Suit", ["spine_01"], out=.002)
f.texture({"Skin": tex.like("leather"), "Suit": tex.like("wetcloth")}, size=256)
f.done()
