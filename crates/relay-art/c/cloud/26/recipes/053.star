# 53. A round Viking shield and a bearded axe
s = forge.shield("round", dress="fine")
x = forge.axe("bearded", dress="ornate")
a = Asset("SM_Shield"); a.add(s); a.texture(forge.paint(s, color="#1f3a5a", second="#c9b68a", field="quarters", wear=.7), size=2048).done()
b = Asset("SM_Axe"); b.add(x); b.texture(forge.paint(x, engrave="knot", wear=.4), size=2048).done()
render("r", of=["SM_Shield", {"of": "SM_Axe", "at": (.6, 0, -.3)}], light="studio", background="#2a2c32", size=[1000, 800])
