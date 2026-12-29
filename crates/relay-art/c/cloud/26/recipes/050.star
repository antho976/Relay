# 50. A set of armour in pieces that go on any character
for (n, h, k) in [("Tall", 1.9, "human"), ("Dwarf", 1.32, "dwarf")]:
    f = Figure("SK_" + n)
    f.human(k, height=h, masc=.9)
    f.wear("Mail", ["spine", "pelvis", "clavicle", "upperarm", "lowerarm", "neck", "thigh", "calf"], out=.004)
    f.armor(["breastplate", "backplate"], "Plate", trim="Brass")
    f.armor(["cuisse", "greave", "poleyn"], "Plate", trim="Brass")
    f.armor(["gauntlet", "vambrace"], "Plate", trim="Brass")
    f.armor(["sabaton"], "Plate", trim="Brass")
    f.helmet("barbute", "Plate", trim="Brass")
    f.texture(tex.body(f) | {"Mail": tex.like("mail"), "Strap": tex.like("leather"), "Plate": tex.like("steel"), "Brass": tex.like("brass")}, size=2048)
    f.done()
render("r", of=["SK_Tall", {"of": "SK_Dwarf", "at": (1.2, 0, 0)}], light="hero", background="#2a2c32", floor="#33302c", size=[1000, 1000])
