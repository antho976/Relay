# 95. A portal: a ring of stone with swirling energy in it
a = Asset("SM_Portal")
r = 1.6
a.add(solid.box((.72, .55, .52), bev=.04).move(at=(0, 0, r)).around(14, axis="y").move(at=(0, 0, r + .1)).weather("stone", age=.6), "Stone")
a.add(solid.box((3.2, 1.5, .3), at=(0, 0, 0), bev=.04).weather("stone"), "Stone")
a.texture({"Stone": tex.like("granite", moss=.4).add(tex.layer(glow="#7a5aff", height=-.004, mask=tex.noise("cracks", size=.4).step(.02, .006)))}, size=2048).done()
render("r", of="SM_Portal", effects=[{"kind": "ring", "at": [0, 0, 1.7], "facing": "front", "size": 2.4, "color": "arcane"}, {"kind": "orb", "at": [0, .1, 1.7], "size": 1.1, "color": "arcane"}, {"kind": "shield", "at": [0, .1, 1.7], "size": 2.2, "color": "arcane"}], light="crypt", background="#15161a", floor="#2c2824", size=[900, 900])
