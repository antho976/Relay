# 58. Twenty inventory icons in one style
things = [("Sword", forge.sword("arming")), ("Axe", forge.axe("bearded")), ("Mace", forge.mace("flanged")), ("Dagger", forge.dagger("rondel")), ("Bow", forge.bow("recurve")), ("Arrow", forge.arrow("broadhead")), ("Staff", forge.staff("orb")), ("Shield", forge.shield("round"))]
for n, k in things:
    a = Asset("SM_I_" + n); a.add(k)
    a.texture(forge.paint(k) if n != "Sword" else {"Blade": tex.like("steel"), "Steel": tex.like("steel"), "Grip": tex.like("leather"), "Brass": tex.like("brass")}, size=1024).done()
    render("icon_" + n, of="SM_I_" + n, light="icon", size=256, camera={"turn": 25, "tilt": 15, "roll": 40}, background="clear")
render("r", of=[{"of": "SM_I_" + n, "at": (.6 * i, 0, 0)} for i, (n, k) in enumerate(things)], light="icon", size=[1200, 700])
