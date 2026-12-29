# 42. A magic sword, runes that light up along the blade
s = forge.sword("longsword", guard="flared", pommel="lobed")
a = Asset("SM_Runesword")
a.add(s)
runes = solid.text("RUNEFIRE", size=.022, t=.002, font="runes", spacing=1.35)
b = runes.bounds()
w = b[1][0] - b[0][0]
for k in [0, 180]:
    a.add(runes.move(at=(0, 0, 0)), "Rune", at=(0, -.0032 if k == 0 else .0032, .16 + w / 2), rot=(90, -90, k))
a.texture({"Blade": tex.like("steel", kind="polished", wear=.2), "Steel": tex.like("steel", kind="polished"), "Grip": tex.like("leather", color="#1f2a4a"), "Wire": tex.like("silver"), "Brass": tex.like("silver")}, size=2048)
a.done(lods=[.4])
material("Rune", glow="#5ac8ff", power=9)
render("r", of="SM_Runesword", light="crypt", bloom=.35, background="#15161a", size=[600, 1200], camera=[{"name": "whole", "turn": 0}, {"name": "near", "on": "Rune", "near": .2}])
