# 46. A shield with a lion painted on it, dented and scratched
s = forge.shield("heater", dress="plain")
a = Asset("SM_Shield")
a.add(s)
lion = "M10 80 L18 60 L14 48 L22 40 L20 28 L30 20 L42 18 L50 26 L58 24 L64 34 L60 42 L66 52 L78 50 L84 40 L90 44 L86 56 L74 62 L68 74 L72 90 L62 92 L56 76 L46 70 L38 78 L40 92 L30 94 L28 78 L20 88 Z"
p = forge.paint(s, color="#7a1a1a", wear=.9, dirt=.6)
a.texture(p | {"Face": tex.like("paint", color="#7a1a1a", wear=.8).add(tex.layer(color="#d8b23a", mask=tex.stamp((0, -.05, .04), .40, "lion")))}, size=2048)
a.done()
render("r", of="SM_Shield", light="studio", background="#2a2c32", size=[900, 1000], camera={"turn": -15, "tilt": 5})
