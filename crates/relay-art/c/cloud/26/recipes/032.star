# 32. A griffin: eagle in front, lion behind, wings
e = solid.form("eagle", part="head", height=.8)
f = Figure("SK_Griffin")
f.beast("lion", height=1.5, wings=1, head=.6)
f.texture(tex.body(f, coat="tawny"), size=2048)
f.done()
render("r", of="SK_Griffin", light="day", background="#55606a", floor="#4a4a3a", size=[1000, 900])
