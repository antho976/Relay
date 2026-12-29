# 16. A town guard: halberd, tabard with the town's coat of arms
f = Figure("SK_Guard")
f.human(height=1.8, masc=.9, muscle=.6, face="broad")
f.shoes("ankle", "Boot")
f.wear("Mail", ["spine", "pelvis", "clavicle", "upperarm", "lowerarm", "neck", "thigh"], out=.006)
f.add(cloth.wear("trousers", on=f, fit="loose", fabric="wool"), "Hose")
f.helmet("sallet", "Plate")
f.armor("gorget", "Plate")
tab = cloth.tabard(1.05, on=f, top="chest", w=.42)
f.add(tab, "Tabard"); f.add(cloth.tabard(1.05, on=f, top="chest", back=True, w=.42), "Tabard")
h = forge.halberd("halberd")
forge.hold(f, h)
red = tex.like("wool", color="#8c1f22").add(
  tex.layer(color="#e2c34a", mask=tex.stamp((0, -.2, 1.25), .22, "shield", deep=.3)),
  tex.layer(color="#1f2d5c", mask=tex.stamp((0, -.2, 1.25), .18, "shield", deep=.3)),
  tex.layer(color="#e2c34a", mask=tex.stamp((0, -.2, 1.26), .13, "lion", deep=.3)))
f.texture(tex.body(f) | {"Boot": tex.like("leather"), "Mail": tex.like("mail"), "Hose": tex.like("wool", color="#33302b"), "Plate": tex.like("steel", wear=.4), "Strap": tex.like("leather"), "Tabard": red} | forge.paint(h), size=2048)
f.done()
f.clip("Stand", loop=True).idle(4, stance="attention")
render("r", of={"of": "SK_Guard", "clip": "Stand"}, light="hero", floor="#3b332c", background="#2a2622", size=[700, 1000])
