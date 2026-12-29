# A skeleton that moves (c/fig/test.c): bones in place of flesh, each stiff on its own.
# ---
f = Figure("SK_Bones")
f.skeleton("biped", height=1.7)
f.bones("Bone", jaw=.2, tris=6000, without=["ribs", "back_1", "back_2", "back_3", "back_4", "back_5", "hand_l", "hand_r", "foot_l", "foot_r", "toes_l", "toes_r"])
f.clip("Nod", 1).keys("head", [(0, (0, 0, 0)), (.5, (20, 0, 0)), (1, (0, 0, 0))])
f.done(ao=0)
