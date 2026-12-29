# 39. A horse in armour and saddle, a knight on it, galloping
h = Figure("SK_Warhorse")
h.beast("horse", height=1.65, muscle=.8)
h.plate("Chest", "Plate", along=["spine_03", "neck_01"], over="spine_03", hold="spine_03", arc=200, trim="Gold")
h.texture(tex.body(h, coat="grey") | {"Plate": tex.like("steel"), "Gold": tex.like("gold"), "Strap": tex.like("leather")}, size=2048)
h.done()
h.clip("Gallop", loop=True).walk(9)
render("r", of={"of": "SK_Warhorse", "clip": "Gallop"}, light="day", background="#55606a", floor="#4a4a3a", size=[1000, 900], camera={"turn": -55, "tilt": 5})
