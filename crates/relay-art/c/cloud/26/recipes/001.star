# 1. A knight in full plate whose visor opens and shuts
f = Figure("SK_Knight")
f.human(height=1.84, masc=.9, muscle=.6)
f.wear("Mail", ["spine", "pelvis", "clavicle", "upperarm", "lowerarm", "neck", "thigh", "calf"], out=.004)
f.armor("full", "Plate", trim="Gold")
f.helmet("armet", "Plate", trim="Gold")
f.texture(tex.body(f) | {"Mail": tex.like("mail"), "Strap": tex.like("leather"), "Gold": tex.like("gold"),
  "Plate": tex.like("steel", kind="polished", wear=.3).add(tex.engrave(border=["line"], size=.08, line=.0035))}, size=2048)
f.done(tris=120000)
c = f.clip("Visor", 2)
c.idle(2)
c.keys("visor", [(0, (0, 0, 0)), (.8, (-40, 0, 0), "stop"), (2, (0, 0, 0))])
render("r", of=[{"of": "SK_Knight", "clip": "Visor", "time": 0}, {"of": "SK_Knight", "clip": "Visor", "time": .8, "at": (1.1, 0, 0)}], light="hero", floor="#3b332c", background="#2a2622", size=[900, 1000])
