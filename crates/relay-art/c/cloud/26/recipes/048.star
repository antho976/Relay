# 48. A crossbow that loads
x = forge.crossbow("heavy", dress="fine", bolt="bolt")
f = Figure("SK_Crossbow")
forge.rig(f, x)
f.texture(forge.paint(x), size=2048)
f.done(lods=[.4])
render("r", of=[{"of": "SK_Crossbow", "clip": "Wind", "time": 0}, {"of": "SK_Crossbow", "clip": "Wind", "time": 20, "at": (0, .9, 0)}], light="studio", background="#2a2c32", size=[1100, 900], camera={"turn": -30, "tilt": 30})
