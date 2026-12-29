# 45. A bow whose string pulls back with an arrow on it
bow = forge.bow("longbow", dress="ornate", arrow="broadhead")
f = Figure("SK_Bow")
forge.rig(f, bow)
f.texture(forge.paint(bow, trim="silver"), size=2048)
f.done(lods=[.4])
render("r", of=[{"of": "SK_Bow", "clip": "Draw", "time": 0}, {"of": "SK_Bow", "clip": "Draw", "time": 1, "at": (1.1, 0, 0)}], light="studio", background="#2a2c32", size=[1000, 1000])
