# A figure of little with a set of moves, whose list lies on the shelf with it.
# ---
f = Figure("SK_Moved")
f.skeleton("biped", fingers=False)
f.cap("pelvis", "spine_03", .12, .13)
f.cap("spine_03", "head", .09, .08)
f.cap("thigh_l", "calf_l", .07, .05)
f.cap("calf_l", "foot_l", .05, .04)
f.grow(.03, tris=600)
f.done()
f.moves(only=["turn"], walk=1.3, name="M_")
