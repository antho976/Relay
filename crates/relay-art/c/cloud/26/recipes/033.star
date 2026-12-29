# 33. A three-headed dog
f = Figure("SK_Cerberus")
f.beast("dog", height=1.3, muscle=.9, bulk=.8)
hd = solid.form("dog", height=1.3, part="head", muzzle=.9, broad=1.3, jaw=.4)
for s in [1, -1]:
    f.add(hd.move(rot=(0, 0, 28 * s)), "Skin2", at="neck_01+%s,-.18,.12" % (.2 * s), bone="neck_01")
f.texture(tex.body(f, coat="black") | {"Skin2": tex.like("suede", color="#1b1917")}, size=2048)
f.done()
f.clip("Idle", loop=True).idle(4)
render("r", of={"of": "SK_Cerberus", "clip": "Idle"}, light="hero", background="#2a1512", floor="#33302c", size=[1000, 900], camera={"turn": -35, "tilt": 8})
