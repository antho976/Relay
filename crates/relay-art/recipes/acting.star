# People and a wolf that act: what each call of art_spec("acting") looks like in a recipe.
#   relay-art build crates/relay-art/recipes/acting.star
#   relay-art film crates/relay-art/recipes/acting.star '{"figure": "SK_Knight", "clip": "Combo", "frames": 10, "views": ["40"], "trails": ["grip_r.tip"]}'

# ---- a knight whose hand is closed on a sword
k = Figure("SK_Knight")
k.human(masc=.9, muscle=.6, tris=12000)
k.socket("grip_r", "hand_r")
sword = solid.cyl(.014, .2).join(solid.box((.03, .2, .03), at=(0, 0, .1))).join(solid.box((.02, .05, .85), at=(0, 0, .52)))
k.add(sword, "Steel", at="grip_r")
k.grip("hand_r")
k.eyes()
k.done()
k.locomotion(stance="sword", run=3.6)
k.clip("Combo").strike("slash", start="Idle").strike("backhand").strike("overhead").beat(stop=.06)
k.clip("Thrust").strike("thrust", at=(0, -1.2, 1.3))
k.clip("Parry").block("high", hold=.2)
k.clip("Roll").dodge("roll", way="left")
k.clip("Flinch").hurt("front", power=.6)
k.clip("Thrown").hurt("left", power=2)
k.clip("Death").fall("knees")
c = k.clip("Order", 3)
c.idle(3)
c.say("Hold the GATE! Nobody gets through.", start=.3)
c.express("anger", start=.2, end=2.4)

# ---- someone at a table: a cup taken and put down, a ball given from hand to hand
m = Figure("SK_Host")
m.human(masc=.2, tris=12000)
m.eyes()
m.done()
table = solid.box((1.1, .5, .04), at=(0, -.62, .78))
c = m.clip("Cup")
c.scene({"table": table, "cup": solid.lathe([(0, 0), (.036, 0), (.038, .095), (.034, .095), (.032, .006), (0, .006)], at=(-.14, -.55, .80))})
c.grip("hand_r", "cup", start=.8, end=2.4, to=[(1.5, (-.05, -.42, 1.2)), (2.2, (.05, -.55, .848))])
c = m.clip("Rail")
c.scene({"rail": solid.cyl(.02, 1.4, at=(-.45, -.2, 1.0), rot=(90, 0, 0))})
c.grip("hand_r", "rail", start=.8, end=1.8)
for g in ["wave", "bow", "point", "talk", "cast"]:
    m.clip(g.capitalize()).gesture(g)
for s in ["sneak", "limp", "tired", "proud"]:
    m.clip("Walk_" + s, loop=True).walk({"sneak": .9, "limp": .9, "tired": 1., "proud": 1.4}[s], style=s)
m.clip("Bored", loop=True).idle(8, stance="crossed", seed=3)

# ---- a wolf
w = Figure("SK_Wolf")
w.skeleton("quadruped", tail=5)
w.cap("pelvis", "spine_02", .10, .12, mat="Fur")
w.cap("spine_02", "neck_01", .13, .09, mat="Fur")
w.cap("neck_01", "head", .075, .065, mat="Fur")
w.cap("head", "jaw", .07, .035, mat="Fur")
w.cap("scapula_l", "foreleg_upper_l", .05, .05, mat="Fur", both=True)
w.cap("foreleg_upper_l", "foreleg_lower_l", .045, .03, mat="Fur", both=True)
w.cap("foreleg_lower_l", "forefoot_l", .028, .02, mat="Fur", both=True)
w.cap("forefoot_l", "foretoe_l", .022, .022, mat="Fur", both=True)
w.cap("thigh_l", "calf_l", .06, .035, mat="Fur", both=True)
w.cap("calf_l", "foot_l", .032, .02, mat="Fur", both=True)
w.cap("foot_l", "ball_l", .02, .022, mat="Fur", both=True)
w.cap("tail_01", "tail_05", .03, .02, mat="Fur")
w.grow(.02, tris=6000)
w.done()
w.clip("Idle", loop=True).idle(6)
for (n, speed) in [("Walk", .9), ("Trot", 2.4), ("Gallop", 6)]:
    w.clip(n, loop=True).walk(speed)
for n in ["bite", "pounce", "claw"]:
    w.clip(n.capitalize()).strike(n)
for n in ["howl", "sit", "lie", "sniff"]:
    w.clip(n.capitalize()).gesture(n)
w.clip("Death").fall()
