# 36. A phoenix
c = solid.clay().meld(solid.form("eagle", pose="open", height=1.1, tail=1.8), join=0)
a = Asset("SM_Phoenix")
a.add(c, "Fire")
n = tex.noise
a.texture({"Fire": tex.mat(tex.layer(color=tex.ramp(n("fbm", .2, rough=.7), ["#5a1206", "#c8420c", "#f0a020"]), rough=.6), tex.layer(glow=tex.ramp(n("fbm", .15, warp=.5), ["#000000", "#a02a04", "#ffb030"])))}, size=2048).done()
render("r", of="SM_Phoenix", effects=[{"kind": "aura", "color": "fire", "size": .1, "rise": 2}], light="hero", background="#15161a", size=[1000, 800], motes="embers")
